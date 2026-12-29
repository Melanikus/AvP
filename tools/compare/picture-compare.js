// picture-compare.js: compares the screens two runs saved, and says how they differ. Written 2026-12-15 for the AvP port.
//
//   node tools/compare/picture-compare.js <A> <B> [--route-a <name>] [--route-b <name>] [--out <folder>] [--expect zero|report]
//
// WHAT IT'S FOR. A step that moves the drawing (the render seam, a new route to the card, later OpenGL instead of Direct3D 9) should leave the
// picture as it was. A run with -dev -renderscreenat=N (or -renderscreenevery=N) saves the finished screen of frame N as
// render-screen-f<N>-<route>.png in the "pictures" folder of its save folder, where <route> is "old" for the game's own way and "seam" for
// -rendernew. This tool takes two such sets and, for each frame both have, says what the game's own compare (avpx/renderer/direct3d9/render_compare.cpp) says of
// its lists, in the same words and the same way:
//   - how many pixels differ, out of how many; two pixels differ if any of red, green or blue differs (the fourth byte means nothing);
//   - the largest difference, in any one colour, out of 255;
//   - the box the differing pixels are in (x and y, from the left and the top, both ends counted);
//   - a difference picture: a pixel that is the same is the first picture's, at a quarter of its brightness; a pixel that differs is RED, or
//     YELLOW when it differs by 8 or less in every colour.
// It adds how far the differences go (how many pixels differ by 1-2, 3-8, 9-32, 33-128, 129-255) and the average difference over the whole
// picture, out of 255 (the words compare-pictures.ps1 uses), so that a deviation can be read as it is. And, on a line of its own, THE FAR PIXELS:
// those more than 8 apart in some colour (the red ones of the difference picture), their share of the picture, and the LARGEST PATCH of them that
// touch by a side, with its box and how many patches there are. A difference that is only a renderer's own way of rounding is small or thin (along
// edges); a fault (a pass missing, a wrong picture) is a patch with an area, and the largest patch is what tells the two apart. It judges nothing: whether a
// deviation matters is not the tool's to say. A move that is only meant to change the route (Direct3D 9 to Direct3D 9) has to read ZERO, and the
// exit code says whether it does. Direct3D 9 against OpenGL will not read zero, and the numbers are what the tool is for there.
//
// WHAT A SET (A or B) CAN BE:
//   a PNG file         one picture; A and B both have to be files
//   a folder           the folder that holds the render-screen-f<N>-<route>.png files, or a run's save folder that has a "pictures" folder
// Screens are matched by frame number. --route-a / --route-b take only the files of that route (the part after the frame in the name), which is
// how one folder holds both sets (old and seam). A frame that has more than one route in a set, with no route said, is refused, not guessed.
//
// A screen only one set has, two screens of different sizes, and a picture that can't be read are each said, and none counts as the same.
// --out <folder> writes render-compare-f<N>-screen-difference.png there for every pair that differs, and the report as picture-compare-report.txt
// and picture-compare-report.json.
//
// THE EXIT CODE. With --expect zero (what it does if you say nothing): 0 if there was at least one pair and every pair has no differing pixel,
// 1 if any pair differs, is of different sizes, or is in one set only, and 2 if a picture can't be read or there is no screen in either set. With
// --expect report the tool's exit code is 0 whenever every screen could be compared and the tool says what it found, whatever the differences are:
// for a comparison whose deviation is the answer (Direct3D 9 against OpenGL), read the numbers. At least one pair has to have been compared, and a
// screen in one set only or of another size makes it 1: that is not a deviation, it's a screen that was never compared.
'use strict';
const nodePath = require('path');
const { Refused, checkedPath, look, listDir, outFolder, writeInFolder, readPng, encodePng } = require('./compare-common.js');

const kScreenName = /^render-screen-f(\d{1,9})-([a-z0-9]{1,12})\.png$/i;
const kBins = [[1, 2], [3, 8], [9, 32], [33, 128], [129, 255]];   // how far a pixel is from the other one, in its biggest colour

// ------------------------------------------------------------------------------------------------------------------------------------------
// TWO PICTURES

// THE FAR PIXELS' PATCHES. far: one byte a pixel, 1 where the pixel is far (more than 8 apart in some colour). Pixels that touch by a side are one
// patch: never by a corner alone, and never the last pixel of a row with the first of the next. Each far pixel is put on the stack once (it is
// marked as it is put there), so the stack never holds more than the far pixels there are, and no pixel is walked twice. Gives how many patches
// there are and the largest, its pixels and its box; of patches of one size, the first in the picture's order (rows from the top, each from the left).
// far is used up (its pixels are marked)
function patchesOf(far, width, height, count) {
  const stack = new Int32Array(Math.max(1, count));
  let patches = 0;
  let largest = null;

  for (let start = 0; start < far.length; start++) {
    if (far[start] !== 1) {
      continue;
    }

    patches++;

    let depth = 0;
    let size = 0;
    const box = { left: width, right: -1, top: height, bottom: -1 };
    const push = (i) => {
      far[i] = 2;
      stack[depth++] = i;
    };

    push(start);

    while (depth > 0) {
      const i = stack[--depth];
      const x = i % width;
      const y = (i - x) / width;

      size++;
      box.left = Math.min(box.left, x);
      box.right = Math.max(box.right, x);
      box.top = Math.min(box.top, y);
      box.bottom = Math.max(box.bottom, y);

      if (x > 0 && far[i - 1] === 1) {
        push(i - 1);
      }

      if (x + 1 < width && far[i + 1] === 1) {
        push(i + 1);
      }

      if (y > 0 && far[i - width] === 1) {
        push(i - width);
      }

      if (y + 1 < height && far[i + width] === 1) {
        push(i + width);
      }
    }

    if (!largest || size > largest.pixels) {
      largest = { pixels: size, box };
    }
  }

  return { patches, largest };
}

// What differs between two pictures of the same size. Colours are compared as red, green and blue; an RGBA picture's alpha is left out.
function comparePictures(a, b) {
  if (a.width !== b.width || a.height !== b.height) {
    throw new Refused(`the pictures are ${a.width} x ${a.height} and ${b.width} x ${b.height}`);
  }

  const pixels = a.width * a.height;
  const picture = Buffer.alloc(pixels * 3);
  const bins = kBins.map(() => 0);
  const far = new Uint8Array(pixels);   // (1: a far pixel, more than 8 apart in some colour; for its patches)
  const found = { pixels, differing: 0, largest: 0, box: null, drawnA: 0, drawnB: 0, bins, totalApart: 0, picture, far: 0, patches: 0, largestPatch: null };
  let left = a.width;
  let right = -1;
  let top = a.height;
  let bottom = -1;

  for (let i = 0; i < pixels; i++) {
    const at = i * a.bpp;
    const to = i * b.bpp;
    const ar = a.data[at];
    const ag = a.data[at + 1];
    const ab = a.data[at + 2];
    const br = b.data[to];
    const bg = b.data[to + 1];
    const bb = b.data[to + 2];

    found.drawnA += (ar | ag | ab) !== 0 ? 1 : 0;
    found.drawnB += (br | bg | bb) !== 0 ? 1 : 0;

    if (ar === br && ag === bg && ab === bb) {
      picture[i * 3] = ar >> 2;
      picture[i * 3 + 1] = ag >> 2;
      picture[i * 3 + 2] = ab >> 2;
      continue;
    }

    const dr = Math.abs(ar - br);
    const dg = Math.abs(ag - bg);
    const db = Math.abs(ab - bb);
    const most = Math.max(dr, dg, db);

    found.differing++;
    found.totalApart += dr + dg + db;
    found.largest = Math.max(found.largest, most);
    bins[kBins.findIndex((bin) => most <= bin[1])]++;

    // red, or yellow when no colour is more than 8 apart
    picture[i * 3] = 255;
    picture[i * 3 + 1] = most <= 8 ? 255 : 0;
    picture[i * 3 + 2] = 0;

    if (most > 8) {
      far[i] = 1;
      found.far++;
    }

    const x = i % a.width;
    const y = (i - x) / a.width;

    left = Math.min(left, x);
    right = Math.max(right, x);
    top = Math.min(top, y);
    bottom = Math.max(bottom, y);
  }

  if (found.differing > 0) {
    found.box = { left, right, top, bottom };
  }

  if (found.far > 0) {
    const patched = patchesOf(far, a.width, a.height, found.far);

    found.patches = patched.patches;
    found.largestPatch = patched.largest;
  }

  found.average = found.totalApart / (pixels * 3);
  return found;
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// A SET OF SCREENS

// The screens in a set, by frame: { frame, route, file }. A route (the "old" or "seam" in a file's name) can be asked for.
function readSet(given, route) {
  const path = checkedPath(given);
  const found = look(path);

  if (found.isFile) {
    if (!/\.png$/i.test(path)) {
      throw new Refused(`${path} isn't a .png picture`);
    }

    // Two named pictures are a pair whatever they're called, so both are put under frame 0; the route in a name only labels them
    const named = kScreenName.exec(nodePath.basename(path));
    return { path, isFile: true, screens: new Map([[0, { frame: 0, route: named ? named[2].toLowerCase() : '', file: path }]]), left: 0 };
  }

  if (!found.isDir) {
    throw new Refused(`${path} isn't a file or a folder`);
  }

  let folder = path;
  let listed = listDir(folder);

  if (!listed.names.some((name) => kScreenName.test(name))) {
    // a save folder: the pictures are in its "pictures" folder
    const inner = nodePath.join(folder, 'pictures');
    let innerFound = null;

    try {
      innerFound = look(inner);
    } catch (error) {
      innerFound = null;
    }

    if (innerFound && innerFound.isDir) {
      folder = inner;
      listed = listDir(folder);
    }
  }

  const screens = new Map();
  const many = new Map();   // frames that more than one route has

  for (const name of listed.names) {
    const named = kScreenName.exec(name);

    if (!named) {
      continue;
    }

    const screen = { frame: Number(named[1]), route: named[2].toLowerCase(), file: nodePath.join(folder, name) };

    if (route && screen.route !== route) {
      continue;
    }

    if (screens.has(screen.frame)) {
      many.set(screen.frame, [...(many.get(screen.frame) || [screens.get(screen.frame).route]), screen.route]);
      continue;
    }

    screens.set(screen.frame, screen);
  }

  if (many.size) {
    const first = [...many.entries()][0];
    throw new Refused(`${folder}: frame ${first[0]} has more than one route (${first[1].join(', ')}), and ${many.size - 1} other frames may too: say which with --route-a or --route-b`);
  }

  return { path: folder, isFile: false, screens, left: listed.left };
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE REPORT

function labelOf(setA, setB, frame) {
  const a = setA.screens.get(frame);
  const b = setB.screens.get(frame);

  return a && b && a.route && b.route && a.route !== b.route ? [a.route, b.route] : ['A', 'B'];
}

function compareSets(setA, setB, options) {
  const frames = [...new Set([...setA.screens.keys(), ...setB.screens.keys()])].sort((x, y) => x - y);
  const rows = [];

  for (const frame of frames) {
    const a = setA.screens.get(frame);
    const b = setB.screens.get(frame);
    const [nameA, nameB] = labelOf(setA, setB, frame);
    const row = { frame, status: 'SAME', names: `${nameA} vs ${nameB}`, fileA: a ? a.file : null, fileB: b ? b.file : null };

    if (!a || !b) {
      row.status = a ? 'ONLY-IN-A' : 'ONLY-IN-B';
      rows.push(row);
      continue;
    }

    let pictureA;
    let pictureB;

    try {
      pictureA = readPng(a.file);
      pictureB = readPng(b.file);
    } catch (error) {
      if (!(error instanceof Refused)) {
        throw error;
      }

      row.status = 'UNREADABLE';
      row.why = error.message;
      rows.push(row);
      continue;
    }

    if (pictureA.width !== pictureB.width || pictureA.height !== pictureB.height) {
      row.status = 'SIZES';
      row.why = `${nameA} is ${pictureA.width} x ${pictureA.height} and ${nameB} is ${pictureB.width} x ${pictureB.height}`;
      rows.push(row);
      continue;
    }

    const found = comparePictures(pictureA, pictureB);

    row.pixels = found.pixels;
    row.differing = found.differing;
    row.largest = found.largest;
    row.box = found.box;
    row.drawnA = found.drawnA;
    row.drawnB = found.drawnB;
    row.bins = found.bins;
    row.average = found.average;
    row.far = found.far;
    row.patches = found.patches;
    row.largestPatch = found.largestPatch;
    row.names = `${nameA} vs ${nameB}`;
    row.sides = [nameA, nameB];
    row.status = found.differing > 0 ? 'DIFFERENT' : 'SAME';

    if (found.differing > 0 && options.outFolder) {
      const name = `render-compare-f${frame}-screen-difference.png`;

      row.differencePicture = writeInFolder(options.outFolder, name, encodePng(pictureA.width, pictureA.height, 3, found.picture));
    }

    rows.push(row);
  }

  return rows;
}

function formatReport(setA, setB, rows, options) {
  const out = [];

  out.push(`picture compare: A = ${setA.path}${setA.isFile ? '' : ` (${setA.screens.size} screens)`}`);
  out.push(`                 B = ${setB.path}${setB.isFile ? '' : ` (${setB.screens.size} screens)`}`);

  for (const row of rows) {
    const where = setA.isFile ? 'screen' : `frame ${row.frame}, screen`;

    if (row.status === 'ONLY-IN-A' || row.status === 'ONLY-IN-B') {
      out.push(`render compare: ${where}: only ${row.status === 'ONLY-IN-A' ? 'A' : 'B'} has this screen, so it wasn't compared`);
    } else if (row.status === 'UNREADABLE') {
      out.push(`render compare: ${where}: a picture couldn't be read, so it wasn't compared: ${row.why}`);
    } else if (row.status === 'SIZES') {
      out.push(`render compare: ${where}: the pictures are different sizes (${row.why}), so it wasn't compared`);
    } else if (row.status === 'SAME') {
      out.push(`render compare: ${where} (${row.names}): 0 of ${row.pixels} pixels differ`);
    } else {
      const box = row.box;

      out.push(`render compare: ${where} (${row.names}): ${row.differing} of ${row.pixels} pixels differ, largest difference ${row.largest}, ` +
        `box x ${box.left}-${box.right} y ${box.top}-${box.bottom}; pixels drawn: ${row.sides[0]} ${row.drawnA}, ${row.sides[1]} ${row.drawnB}`);
      out.push(`  how far: ${kBins.map((bin, i) => `${bin[0]}-${bin[1]}: ${row.bins[i]}`).join(', ')}; average difference over the whole picture ${row.average.toFixed(4)} of 255`);

      if (row.far > 0) {
        const patch = row.largestPatch;

        out.push(`  far pixels (more than 8 apart in a colour): ${row.far} of ${row.pixels}, a share of ${(row.far / row.pixels).toFixed(6)}; the largest patch of them that touch ` +
          `by a side: ${patch.pixels} pixels, box x ${patch.box.left}-${patch.box.right} y ${patch.box.top}-${patch.box.bottom} (${row.patches} patches in all)`);
      } else {
        out.push(`  far pixels (more than 8 apart in a colour): 0 of ${row.pixels}; no patch`);
      }

      if (row.differencePicture) {
        out.push(`  difference picture: ${row.differencePicture}`);
      }
    }
  }

  const totals = totalsOf(rows);

  if (setA.left || setB.left) {
    out.push(`(names in the folders that aren't screens or that this tool doesn't read: A ${setA.left}, B ${setB.left})`);
  }

  if (totals.differ > 0 && !options.outFolder) {
    out.push('(no difference pictures were written: give --out <folder>)');
  }

  out.push(`screens: ${rows.length}, same ${totals.same}, different ${totals.differ}, different sizes ${totals.sizes}, in one set only ${totals.onlyOne}, unreadable ${totals.unreadable}` +
    (totals.differ ? `; the largest difference anywhere is ${totals.largest}, and ${totals.pixels} pixels differ in all` : ''));

  if (rows.length === 0) {
    out.push('RESULT: nothing to compare');
  } else if (totals.unreadable > 0) {
    out.push(`RESULT: ${totals.unreadable} pictures could not be read, so the comparison is not complete`);
  } else if (totals.same === rows.length) {
    out.push(`RESULT: ZERO. All ${rows.length} screens are the same, pixel for pixel`);
  } else if (options.expect === 'report' && totals.same + totals.differ === 0) {
    out.push('RESULT: NOTHING COMPARED. No screen is in both sets, so there is no deviation to report');
  } else if (options.expect === 'report' && totals.sizes + totals.onlyOne > 0) {
    out.push(`RESULT: NOT COMPLETE. ${totals.sizes + totals.onlyOne} of ${rows.length} screens could not be compared (in one set only ${totals.onlyOne}, different sizes ${totals.sizes}); the ${totals.same + totals.differ} that could: ${totals.differ} differ`);
  } else if (options.expect === 'report') {
    out.push(`RESULT: DEVIATION AS FOUND. ${totals.differ} of ${rows.length} screens differ (--expect report: the numbers above are the answer)`);
  } else {
    out.push(`RESULT: NOT ZERO. ${rows.length - totals.same} of ${rows.length} screens are not the same`);
  }

  return out;
}

function totalsOf(rows) {
  const count = (status) => rows.filter((row) => row.status === status).length;
  const differing = rows.filter((row) => row.status === 'DIFFERENT');

  return {
    same: count('SAME'), differ: differing.length, sizes: count('SIZES'), onlyOne: count('ONLY-IN-A') + count('ONLY-IN-B'), unreadable: count('UNREADABLE'),
    largest: differing.reduce((most, row) => Math.max(most, row.largest), 0), pixels: differing.reduce((sum, row) => sum + row.differing, 0)
  };
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE COMMAND LINE

const kUsage = 'usage: node picture-compare.js <A> <B> [--route-a <name>] [--route-b <name>] [--out <folder>] [--expect zero|report]\n' +
  '  A and B: two .png files, or two folders of render-screen-f<N>-<route>.png files';

function parseArguments(argv) {
  const options = { out: null, routeA: null, routeB: null, expect: 'zero', sets: [] };

  for (let i = 0; i < argv.length; i++) {
    const word = argv[i];
    const value = () => {
      if (i + 1 >= argv.length) {
        throw new Refused(`${word} needs a value\n${kUsage}`);
      }

      return argv[++i];
    };

    if (word === '--out') {
      options.out = value();
    } else if (word === '--route-a' || word === '--route-b') {
      const text = value().toLowerCase();

      if (!/^[a-z0-9]{1,12}$/.test(text)) {
        throw new Refused(`${word} takes a route as it is in a file name (letters and digits, like old or seam)`);
      }

      options[word === '--route-a' ? 'routeA' : 'routeB'] = text;
    } else if (word === '--expect') {
      options.expect = value();

      if (options.expect !== 'zero' && options.expect !== 'report') {
        throw new Refused('--expect takes zero or report');
      }
    } else if (word === '--help' || word === '-h') {
      throw new Refused(kUsage);
    } else if (word.startsWith('--')) {
      throw new Refused(`${word} isn't a word this tool knows\n${kUsage}`);
    } else {
      options.sets.push(word);
    }
  }

  if (options.sets.length !== 2) {
    throw new Refused(`give exactly two things to compare, A and B\n${kUsage}`);
  }

  return options;
}

// Runs the tool. Says what it found through say(line), and gives back the exit code.
function main(argv, say) {
  try {
    const options = parseArguments(argv);
    const setA = readSet(options.sets[0], options.routeA);
    const setB = readSet(options.sets[1], options.routeB);

    if (setA.isFile !== setB.isFile) {
      throw new Refused('give two .png files, or two folders: not one of each');
    }

    if (!setA.isFile && setA.path === setB.path && !(options.routeA && options.routeB && options.routeA !== options.routeB)) {
      throw new Refused('A and B are the same folder: say which route is which with --route-a and --route-b (different ones)');
    }

    options.outFolder = options.out ? outFolder(options.out) : null;

    const rows = compareSets(setA, setB, options);
    const lines = formatReport(setA, setB, rows, options);
    const totals = totalsOf(rows);

    for (const line of lines) {
      say(line);
    }

    if (options.outFolder) {
      const json = { a: setA.path, b: setB.path, expect: options.expect, rows, totals };

      writeInFolder(options.outFolder, 'picture-compare-report.txt', lines.join('\n') + '\n');
      writeInFolder(options.outFolder, 'picture-compare-report.json', JSON.stringify(json, null, 2) + '\n');
      say(`report written to ${options.outFolder}`);
    }

    if (rows.length === 0 || totals.unreadable > 0) {
      return 2;
    }

    if (options.expect === 'report') {
      // a deviation is the answer, but only for screens that were compared: one in a single set, or of another size, is no answer
      return totals.same + totals.differ > 0 && totals.sizes + totals.onlyOne === 0 ? 0 : 1;
    }

    return totals.same === rows.length ? 0 : 1;
  } catch (error) {
    // Whatever went wrong, it was not a pass: exit 2 and a line that says so, never a stack and never 0
    say(`picture-compare: ${error instanceof Refused ? error.message : `it could not finish (${error.code || error.name}: ${error.message})`}`);
    return 2;
  }
}

module.exports = { comparePictures, readSet, compareSets, main, kBins };

if (require.main === module) {
  process.exitCode = main(process.argv.slice(2), (line) => console.log(line));
}
