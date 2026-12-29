// picture-compare-test.js: tries tools/compare/picture-compare.js on pictures made for the purpose. Written 2026-12-15 for the AvP port.
//
//   node tests/compare/picture-compare-test.js
//
// The tool counts pixels, and a count that is a little wrong looks as good as one that is right, so the changes made here are small and known:
// one pixel by 7, one by 9, a block of 12 by 40. Each check looks at the exact numbers the tool says (the count, the largest difference, the
// box, the colour of the difference picture's pixels), not only its exit code. The checks:
//   - two equal pictures read zero, and a picture with ONE pixel changed reads exactly one, in the right place, in the right colour;
//   - alpha means nothing, as in the game's own compare, and RGB against RGBA compares the colours;
//   - the pictures a person would read as different are different: sizes, a missing screen, a set with no match;
//   - a PNG that is cut short, damaged, too big, packed wrongly or of a kind this tool doesn't read is refused (exit 2), never read as "no difference";
//   - the PNG reader gives back exactly the pixels a PNG holds in each of its five row filters, which the tests' own encoder makes
//     independently of the tool's.
'use strict';
const fs = require('fs');
const zlib = require('zlib');
const nodePath = require('path');
const { makeKit } = require('./compare-test-kit.js');
const common = require('../../tools/compare/compare-common.js');

const kit = makeKit('picture-compare-test');
const { check } = kit;

// ------------------------------------------------------------------------------------------------------------------------------------------
// MAKING PICTURES

// A picture of width x height pixels with bpp bytes a pixel: a smooth pattern, so that filters have something to do, with its alpha at 255
function pattern(width, height, bpp) {
  const data = Buffer.alloc(width * height * bpp);

  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const at = (y * width + x) * bpp;
      data[at] = (x * 5 + y) & 0xff;
      data[at + 1] = (x + y * 3) & 0xff;
      data[at + 2] = ((x * y) >> 2) & 0xff;

      if (bpp === 4) {
        data[at + 3] = 255;
      }
    }
  }

  return { width, height, bpp, data };
}

function copyOf(picture) {
  return { ...picture, data: Buffer.from(picture.data) };
}

function setPixel(picture, x, y, colour) {
  const at = (y * picture.width + x) * picture.bpp;

  for (let i = 0; i < colour.length; i++) {
    picture.data[at + i] = colour[i];
  }
}

function pixelOf(picture, x, y) {
  const at = (y * picture.width + x) * picture.bpp;
  return [...picture.data.subarray(at, at + 3)];
}

// A PNG file's bytes, made here and not by the tool: every row stored with the filter filters[y % filters.length] (0 to 4)
function writeRaw(picture, filters, mend) {
  const stride = picture.width * picture.bpp;
  const rows = [];

  for (let y = 0; y < picture.height; y++) {
    const type = filters[y % filters.length];
    const row = Buffer.alloc(stride + 1);
    row[0] = type;

    for (let x = 0; x < stride; x++) {
      const here = picture.data[y * stride + x];
      const left = x >= picture.bpp ? picture.data[y * stride + x - picture.bpp] : 0;
      const up = y > 0 ? picture.data[(y - 1) * stride + x] : 0;
      const upLeft = x >= picture.bpp && y > 0 ? picture.data[(y - 1) * stride + x - picture.bpp] : 0;
      let guess = 0;

      if (type === 1) {
        guess = left;
      } else if (type === 2) {
        guess = up;
      } else if (type === 3) {
        guess = Math.floor((left + up) / 2);
      } else if (type === 4) {
        const p = left + up - upLeft;
        const pa = Math.abs(p - left);
        const pb = Math.abs(p - up);
        const pc = Math.abs(p - upLeft);
        guess = pa <= pb && pa <= pc ? left : (pb <= pc ? up : upLeft);
      }

      row[x + 1] = (here - guess) & 0xff;
    }

    rows.push(row);
  }

  return Buffer.concat(rows);
}

const kStart = Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);

function chunk(kind, body, damage) {
  const out = Buffer.alloc(12 + body.length);
  out.writeUInt32BE(body.length, 0);
  out.write(kind, 4, 'latin1');
  body.copy(out, 8);
  out.writeUInt32BE((common.crc32(out, 4, 8 + body.length) ^ (damage ? 1 : 0)) >>> 0, 8 + body.length);
  return out;
}

// The bytes of a whole PNG file. what lets a test make it wrong in one way: header (the IHDR fields to use), raw (the picture data to pack), more (chunks to add).
function png(picture, what) {
  const spec = what || {};
  const header = Buffer.alloc(13);
  const h = spec.header || {};

  header.writeUInt32BE(h.width === undefined ? picture.width : h.width, 0);
  header.writeUInt32BE(h.height === undefined ? picture.height : h.height, 4);
  header[8] = h.depth === undefined ? 8 : h.depth;
  header[9] = h.type === undefined ? (picture.bpp === 4 ? 6 : 2) : h.type;
  header[12] = h.interlace === undefined ? 0 : h.interlace;

  const raw = spec.raw || writeRaw(picture, spec.filters || [0]);
  const parts = [kStart, chunk('IHDR', header)];

  for (const extra of spec.before || []) {
    parts.push(extra);
  }

  parts.push(chunk('IDAT', zlib.deflateSync(raw), spec.damageData));

  if (!spec.noEnd) {
    parts.push(chunk('IEND', Buffer.alloc(0)));
  }

  return Buffer.concat(parts);
}

function save(folder, name, bytes) {
  const file = nodePath.join(folder, name);
  fs.writeFileSync(file, bytes);
  return file;
}

function say(result) {
  return result.out.split('\n').filter((line) => line !== '').slice(0, 12).join('\n');
}

function decodeFile(file) {
  return common.decodePng(fs.readFileSync(file), file);
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE READER GIVES BACK WHAT A PNG HOLDS

{
  for (const bpp of [3, 4]) {
    const picture = pattern(37, 23, bpp);

    for (const filters of [[0], [1], [2], [3], [4], [0, 1, 2, 3, 4], [4, 3, 2, 1, 0, 4]]) {
      let got = null;

      try {
        got = common.decodePng(png(picture, { filters }), 'made');
      } catch (error) {
        got = error.message;
      }

      check(`the reader gives back the pixels of a ${bpp === 4 ? 'RGBA' : 'RGB'} picture stored with filter(s) ${filters.join(',')}`, got && got.data && got.bpp === bpp && got.width === 37 && got.height === 23 && got.data.equals(picture.data), typeof got === 'string' ? got : 'the pixels are not the same');
    }
  }

  // the tool's own writer: what it makes, its reader (and the tests' reader of another kind) reads back
  const picture = pattern(40, 30, 3);
  const written = common.encodePng(40, 30, 3, picture.data);
  const back = common.decodePng(written, 'written');

  check('a picture the tool writes (the difference pictures) starts with the PNG signature and reads back as it was', written.subarray(0, 8).equals(kStart) && back.data.equals(picture.data) && back.width === 40 && back.height === 30, 'not the same');
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// TWO PICTURES

{
  const folder = kit.make('pairs');
  const base = pattern(64, 48, 3);
  const a = save(folder, 'a.png', png(base, { filters: [1, 2, 3, 4, 0] }));
  const out = nodePath.join(folder, 'out');

  // the same
  let result = kit.run('picture-compare.js', [a, save(folder, 'same.png', png(base, { filters: [0] }))]);
  check('two equal pictures (stored with different filters) read 0 of 3072 pixels differ, RESULT ZERO, exit 0', result.code === 0 && /0 of 3072 pixels differ/.test(result.out) && /RESULT: ZERO/.test(result.out), say(result));

  // ONE pixel, changed by 7 in one colour
  let changed = copyOf(base);
  const before = pixelOf(base, 10, 5);
  setPixel(changed, 10, 5, [(before[0] + 7) & 0xff, before[1], before[2]]);
  result = kit.run('picture-compare.js', [a, save(folder, 'one7.png', png(changed)), '--out', out]);
  check('one pixel changed by 7: exactly 1 of 3072 differs, largest 7, box x 10-10 y 5-5, exit 1', result.code === 1 && /: 1 of 3072 pixels differ, largest difference 7, box x 10-10 y 5-5;/.test(result.out), say(result));
  check('  and it says how far: one pixel in 3-8', /3-8: 1,/.test(result.out) && /1-2: 0,/.test(result.out) && /9-32: 0,/.test(result.out), say(result));

  let difference = decodeFile(nodePath.join(out, 'render-compare-f0-screen-difference.png'));
  check('  the difference picture has that pixel YELLOW (a difference of 8 or less)', JSON.stringify(pixelOf(difference, 10, 5)) === '[255,255,0]', JSON.stringify(pixelOf(difference, 10, 5)));
  const near = pixelOf(base, 11, 5);
  check('  and every pixel that is the same is the first picture\'s at a quarter of its brightness', JSON.stringify(pixelOf(difference, 11, 5)) === JSON.stringify(near.map((value) => value >> 2)) && difference.width === 64 && difference.height === 48, JSON.stringify(pixelOf(difference, 11, 5)));

  // ONE pixel changed by exactly 8 is still YELLOW, by exactly 9 RED (the game's own limit)
  changed = copyOf(base);
  const eight = pixelOf(base, 20, 20);
  setPixel(changed, 20, 20, [eight[0], eight[1], (eight[2] + 8) & 0xff]);
  result = kit.run('picture-compare.js', [a, save(folder, 'one8.png', png(changed)), '--out', out]);
  difference = decodeFile(nodePath.join(out, 'render-compare-f0-screen-difference.png'));
  check('one pixel changed by exactly 8 (in blue): largest 8, and its difference pixel is YELLOW', /largest difference 8,/.test(result.out) && JSON.stringify(pixelOf(difference, 20, 20)) === '[255,255,0]', say(result) + JSON.stringify(pixelOf(difference, 20, 20)));

  // ONE pixel changed by 9: RED
  changed = copyOf(base);
  const corner = pixelOf(base, 63, 47);
  setPixel(changed, 63, 47, [corner[0], (corner[1] + 9) & 0xff, corner[2]]);
  result = kit.run('picture-compare.js', [a, save(folder, 'one9.png', png(changed)), '--out', out]);
  check('one pixel changed by 9 in the corner: 1 differs, largest 9, box x 63-63 y 47-47', /: 1 of 3072 pixels differ, largest difference 9, box x 63-63 y 47-47;/.test(result.out), say(result));
  difference = decodeFile(nodePath.join(out, 'render-compare-f0-screen-difference.png'));
  check('  the difference picture has it RED (more than 8)', JSON.stringify(pixelOf(difference, 63, 47)) === '[255,0,0]', JSON.stringify(pixelOf(difference, 63, 47)));

  // the largest difference is the biggest in any one colour, and a pixel counts once
  changed = copyOf(base);
  const target = pixelOf(base, 3, 4);
  setPixel(changed, 3, 4, [(target[0] + 3) & 0xff, (target[1] + 20) & 0xff, (target[2] + 1) & 0xff]);
  result = kit.run('picture-compare.js', [a, save(folder, 'three-colours.png', png(changed))]);
  check('a pixel changed in all three colours (3, 20, 1) counts once, with 20 as its difference, in 9-32', /: 1 of 3072 pixels differ, largest difference 20,/.test(result.out) && /9-32: 1,/.test(result.out), say(result));
  check('  and the average over the whole picture is the sum of the three (24) over 3072 x 3', /average difference over the whole picture 0\.0026 of 255/.test(result.out), say(result));

  // a block: 4 x 3 pixels by 40
  changed = copyOf(base);

  for (let y = 20; y < 23; y++) {
    for (let x = 30; x < 34; x++) {
      const was = pixelOf(base, x, y);
      setPixel(changed, x, y, [(was[0] + 40) & 0xff, was[1], was[2]]);
    }
  }

  result = kit.run('picture-compare.js', [a, save(folder, 'block.png', png(changed)), '--out', out]);
  check('a 4 x 3 block changed by 40: 12 differ, largest 40, box x 30-33 y 20-22, all in 33-128', /: 12 of 3072 pixels differ, largest difference 40, box x 30-33 y 20-22;/.test(result.out) && /33-128: 12,/.test(result.out), say(result));
  check('  the pixels drawn are counted on each side', /pixels drawn: A \d+, B \d+/.test(result.out), say(result));
  check('  the difference picture is written under the name the game\'s compare uses, and the report with it', fs.existsSync(nodePath.join(out, 'render-compare-f0-screen-difference.png')) && fs.existsSync(nodePath.join(out, 'picture-compare-report.txt')) && fs.existsSync(nodePath.join(out, 'picture-compare-report.json')), say(result));

  // wrapping: a change of 40 on a colour near the top of its range is still 40, not 216
  changed = copyOf(base);
  setPixel(changed, 0, 0, [255, 0, 0]);
  const wrapA = copyOf(base);
  setPixel(wrapA, 0, 0, [215, 0, 0]);
  result = kit.run('picture-compare.js', [save(folder, 'wrap-a.png', png(wrapA)), save(folder, 'wrap-b.png', png(changed))]);
  check('215 against 255 in a colour is a difference of 40 (no wrapping round 256)', /largest difference 40,/.test(result.out), say(result));

  // alpha means nothing
  const rgba = pattern(64, 48, 4);
  const rgbaOther = copyOf(rgba);

  for (let i = 3; i < rgbaOther.data.length; i += 4) {
    rgbaOther.data[i] = 17;
  }

  result = kit.run('picture-compare.js', [save(folder, 'rgba-a.png', png(rgba)), save(folder, 'rgba-b.png', png(rgbaOther))]);
  check('two RGBA pictures that differ only in alpha read zero', result.code === 0 && /0 of 3072 pixels differ/.test(result.out), say(result));

  const rgb = pattern(64, 48, 3);
  result = kit.run('picture-compare.js', [save(folder, 'rgb-x.png', png(rgb)), save(folder, 'rgba-x.png', png(rgba))]);
  check('an RGB picture against an RGBA picture of the same colours reads zero', result.code === 0 && /0 of 3072 pixels differ/.test(result.out), say(result));

  // sizes
  result = kit.run('picture-compare.js', [a, save(folder, 'bigger.png', png(pattern(65, 48, 3)))]);
  check('pictures of different sizes are not compared, say both sizes, and exit 1', result.code === 1 && /different sizes \(A is 64 x 48 and B is 65 x 48\)/.test(result.out) && /different sizes 1/.test(result.out), say(result));

  // --expect report
  result = kit.run('picture-compare.js', [a, save(folder, 'one7.png', png(changed)), '--expect', 'report']);
  check('--expect report gives exit 0 with a difference, and the RESULT says it is the deviation as found', result.code === 0 && /RESULT: DEVIATION AS FOUND/.test(result.out), say(result));

  result = kit.run('picture-compare.js', [a, save(folder, 'bigger.png', png(pattern(65, 48, 3))), '--expect', 'report']);
  check('--expect report with pictures of different sizes: nothing could be compared on that screen, so exit 1 and the RESULT says so', result.code === 1 && /different sizes 1/.test(result.out) && /RESULT: NOTHING COMPARED/.test(result.out), say(result));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE FAR PIXELS AND THEIR LARGEST PATCH: the pixels more than 8 apart in some colour (the red ones of the difference picture), their share of the
// picture, and the largest patch of them that touch by a side (never by a corner alone, never from one row's end to the next row's start), with its box.
// A line of its own after "how far": every line the tool said before is as it was

{
  const folder = kit.make('patches');
  const base = pattern(64, 48, 3);
  const a = save(folder, 'a.png', png(base));
  const out = nodePath.join(folder, 'out');
  // a colour moved by "by" without wrapping round 256, so the difference is exactly "by"
  const moved = (value, by) => (value + by <= 255 ? value + by : value - by);
  const change = (picture, x, y, by) => {
    const was = pixelOf(base, x, y);
    setPixel(picture, x, y, [moved(was[0], by), was[1], was[2]]);
  };

  // two patches of known sizes, 5 x 4 and 3 x 3, and one pixel that touches the second only by its corner
  let changed = copyOf(base);

  for (let y = 5; y <= 8; y++) {
    for (let x = 5; x <= 9; x++) {
      change(changed, x, y, 40);
    }
  }

  for (let y = 30; y <= 32; y++) {
    for (let x = 30; x <= 32; x++) {
      change(changed, x, y, 40);
    }
  }

  change(changed, 33, 33, 40);
  let result = kit.run('picture-compare.js', [a, save(folder, 'two-patches.png', png(changed)), '--out', out]);
  check('two patches of 20 and 9 far pixels and one touching by a corner: 30 far, the largest patch 20 in the box x 5-9 y 5-8, 3 patches',
    /\n  far pixels \(more than 8 apart in a colour\): 30 of 3072, a share of 0\.009766; the largest patch of them that touch by a side: 20 pixels, box x 5-9 y 5-8 \(3 patches in all\)/.test(result.out), say(result));
  check('  and every line the tool said before is as it was', /: 30 of 3072 pixels differ, largest difference 40, box x 5-33 y 5-33;/.test(result.out) && /33-128: 30,/.test(result.out), say(result));

  let report = null;

  try {
    report = JSON.parse(fs.readFileSync(nodePath.join(out, 'picture-compare-report.json'), 'utf8'));
  } catch (error) {
    report = null;
  }

  const row = report && report.rows ? report.rows[0] : null;
  check('  the JSON report has the far pixels, the largest patch with its box, and the patches', row && row.far === 30 && row.patches === 3 && row.largestPatch && row.largestPatch.pixels === 20
    && JSON.stringify(row.largestPatch.box) === JSON.stringify({ left: 5, right: 9, top: 5, bottom: 8 }), JSON.stringify(row && { far: row.far, patches: row.patches, largestPatch: row.largestPatch }));

  // a field of lone speckles: every other pixel of a 20 x 20 square, each touching the others by its corners alone
  changed = copyOf(base);

  for (let y = 10; y < 30; y++) {
    for (let x = 10; x < 30; x++) {
      if ((x + y) % 2 === 0) {
        change(changed, x, y, 40);
      }
    }
  }

  result = kit.run('picture-compare.js', [a, save(folder, 'speckles.png', png(changed))]);
  check('a field of 200 speckles touching by their corners alone: no patch over 1, 200 patches', /far pixels \(more than 8 apart in a colour\): 200 of 3072, a share of 0\.065104; the largest patch of them that touch by a side: 1 pixels, box x \d+-\d+ y \d+-\d+ \(200 patches in all\)/.test(result.out), say(result));

  // the edges of the picture: the last pixel of a row and the first of the next are not side by side
  changed = copyOf(base);
  change(changed, 63, 10, 40);
  change(changed, 0, 11, 40);
  result = kit.run('picture-compare.js', [a, save(folder, 'row-ends.png', png(changed))]);
  check('a row\'s last pixel and the next row\'s first are two patches, not one', /far pixels \(more than 8 apart in a colour\): 2 of 3072, a share of 0\.000651; the largest patch of them that touch by a side: 1 pixels, box x \d+-\d+ y \d+-\d+ \(2 patches in all\)/.test(result.out), say(result));

  // and along the picture's own edges: the top row and the left column, one patch through the corner
  changed = copyOf(base);

  for (let x = 0; x < 64; x++) {
    change(changed, x, 0, 40);
  }

  for (let y = 1; y < 48; y++) {
    change(changed, 0, y, 40);
  }

  result = kit.run('picture-compare.js', [a, save(folder, 'edges.png', png(changed))]);
  check('the top row and the left column: one patch of 111 along the picture\'s edges, box x 0-63 y 0-47', /: 111 pixels, box x 0-63 y 0-47 \(1 patches in all\)/.test(result.out), say(result));

  // near pixels are no far ones: a block moved by 8 has none, and no patch
  changed = copyOf(base);

  for (let y = 40; y < 44; y++) {
    for (let x = 40; x < 44; x++) {
      change(changed, x, y, 8);
    }
  }

  result = kit.run('picture-compare.js', [a, save(folder, 'near.png', png(changed))]);
  check('a block moved by 8 (yellow, not red): 0 far pixels and no patch', /: 16 of 3072 pixels differ, largest difference 8,/.test(result.out) && /\n  far pixels \(more than 8 apart in a colour\): 0 of 3072; no patch/.test(result.out), say(result));

  // two equal pictures say no far line at all, as before
  result = kit.run('picture-compare.js', [a, save(folder, 'equal.png', png(base))]);
  check('two equal pictures: the one line they said before, and no far line', /0 of 3072 pixels differ/.test(result.out) && !/far pixels/.test(result.out), say(result));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// SETS OF SCREENS

{
  const folder = kit.make('sets');
  const one = kit.make('set-one');
  const two = kit.make('set-two');
  const base = pattern(32, 24, 3);
  const slightly = copyOf(base);
  setPixel(slightly, 1, 1, [0, 0, 0]);

  // one folder holding both routes of the same frames
  for (const frame of [60, 120, 180]) {
    save(folder, `render-screen-f${frame}-old.png`, png(base));
    save(folder, `render-screen-f${frame}-seam.png`, png(frame === 120 ? slightly : base));
  }

  let result = kit.run('picture-compare.js', [folder, folder, '--route-a', 'old', '--route-b', 'seam']);
  check('one folder with the old and the seam screens of frames 60, 120, 180: frame 120 differs (1 pixel), the others are zero, exit 1', result.code === 1 && /frame 60, screen \(old vs seam\): 0 of 768 pixels differ/.test(result.out) &&
    /frame 120, screen \(old vs seam\): 1 of 768 pixels differ/.test(result.out) && /frame 180, screen \(old vs seam\): 0 of 768 pixels differ/.test(result.out) && /screens: 3, same 2, different 1/.test(result.out), say(result));

  result = kit.run('picture-compare.js', [one, one]);
  check('the same folder as both sets with no routes said is refused, exit 2', result.code === 2 && /same folder/.test(result.out), say(result));

  result = kit.run('picture-compare.js', [folder, folder]);
  check('the same folder with both routes in it and no routes said is refused too, exit 2', result.code === 2 && /more than one route/.test(result.out), say(result));

  result = kit.run('picture-compare.js', [folder, two]);
  check('a folder with two routes of a frame and no route said is refused, exit 2, not guessed', result.code === 2 && /more than one route/.test(result.out), say(result));

  // two folders, matched by frame number
  for (const frame of [60, 120]) {
    save(one, `render-screen-f${frame}-old.png`, png(base));
  }

  for (const frame of [120, 180]) {
    save(two, `render-screen-f${frame}-seam.png`, png(base));
  }

  save(two, 'notes.txt', Buffer.from('not a screen'));
  result = kit.run('picture-compare.js', [one, two]);
  check('two folders are matched by frame: 120 compared and the same; 60 only in A and 180 only in B are said, and they are not "same": exit 1',
    result.code === 1 && /frame 60, screen: only A has this screen/.test(result.out) && /frame 180, screen: only B has this screen/.test(result.out) && /frame 120, screen \(old vs seam\): 0 of 768 pixels differ/.test(result.out) && /in one set only 2/.test(result.out), say(result));

  // a save folder with a "pictures" folder in it
  const save1 = kit.make('save-folder');
  fs.mkdirSync(nodePath.join(save1, 'pictures'));
  save(nodePath.join(save1, 'pictures'), 'render-screen-f120-old.png', png(base));
  result = kit.run('picture-compare.js', [save1, one, '--route-b', 'old']);
  check('a save folder is read through its "pictures" folder, and --route-b picks the old screens of the other folder (frame 120: zero; 60 only in B)', /frame 120, screen \(old vs old\)|frame 120, screen \(A vs B\): 0 of 768/.test(result.out) && /frame 60, screen: only B has this screen/.test(result.out), say(result));

  // two files with any names
  result = kit.run('picture-compare.js', [save(folder, 'x.png', png(base)), save(folder, 'y.png', png(base))]);
  check('two .png files with any names are one pair: zero, exit 0', result.code === 0 && /screen \(A vs B\): 0 of 768 pixels differ/.test(result.out), say(result));

  result = kit.run('picture-compare.js', [save(folder, 'x.png', png(base)), one]);
  check('a file against a folder is refused, exit 2', result.code === 2 && /two \.png files, or two folders/.test(result.out), say(result));

  // --expect report: a deviation is the answer only for screens that were compared
  const justA = kit.make('report-a');
  const justB = kit.make('report-b');
  save(justA, 'render-screen-f150-old.png', png(base));
  save(justB, 'render-screen-f300-seam.png', png(base));
  result = kit.run('picture-compare.js', [justA, justB, '--expect', 'report']);
  check('--expect report with no screen in both sets (150 only in A, 300 only in B): exit 1, and the RESULT says nothing was compared, not that no screen differs',
    result.code === 1 && /RESULT: NOTHING COMPARED/.test(result.out) && !/DEVIATION AS FOUND/.test(result.out), say(result));

  save(justA, 'render-screen-f60-old.png', png(base));
  save(justB, 'render-screen-f60-seam.png', png(slightly));
  result = kit.run('picture-compare.js', [justA, justB, '--expect', 'report']);
  check('--expect report with one screen compared (it differs) and two in one set only: exit 1, RESULT NOT COMPLETE, with what could be compared',
    result.code === 1 && /RESULT: NOT COMPLETE\. 2 of 3 screens could not be compared \(in one set only 2, different sizes 0\); the 1 that could: 1 differ/.test(result.out), say(result));

  fs.unlinkSync(nodePath.join(justA, 'render-screen-f150-old.png'));
  fs.unlinkSync(nodePath.join(justB, 'render-screen-f300-seam.png'));

  save(justA, 'render-screen-f90-old.png', png(base));
  save(justB, 'render-screen-f90-seam.png', png(pattern(33, 24, 3)));
  result = kit.run('picture-compare.js', [justA, justB, '--expect', 'report']);
  check('--expect report with a screen of another size among compared ones (nothing in one set only): exit 1, RESULT NOT COMPLETE', result.code === 1 && /RESULT: NOT COMPLETE/.test(result.out) && /different sizes 1/.test(result.out) && /in one set only 0/.test(result.out), say(result));
  fs.unlinkSync(nodePath.join(justA, 'render-screen-f90-old.png'));
  fs.unlinkSync(nodePath.join(justB, 'render-screen-f90-seam.png'));
  result = kit.run('picture-compare.js', [justA, justB, '--expect', 'report']);
  check('--expect report with every screen compared (one differs): exit 0, DEVIATION AS FOUND', result.code === 0 && /RESULT: DEVIATION AS FOUND\. 1 of 1 screens differ/.test(result.out), say(result));

  result = kit.run('picture-compare.js', [justA, justB]);
  check('--expect zero (the default) on the same sets: exit 1, RESULT NOT ZERO', result.code === 1 && /RESULT: NOT ZERO/.test(result.out), say(result));

  const emptyA = kit.make('empty-a');
  const emptyB = kit.make('empty-b');
  result = kit.run('picture-compare.js', [emptyA, emptyB]);
  check('two folders with no screens: nothing to compare, exit 2, never zero', result.code === 2 && /RESULT: nothing to compare/.test(result.out), say(result));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// HOSTILE PICTURES

{
  const folder = kit.make('hostile');
  const base = pattern(48, 32, 3);
  const good = save(folder, 'good.png', png(base));
  const whole = png(base);

  // what a bad one is made of, and what the reader should say about it
  const bad = [
    ['text, not a PNG', Buffer.from('this is not a picture at all, just words, long enough to pass the length check ....'), /isn't a PNG picture/],
    ['a PNG cut off halfway', whole.subarray(0, Math.floor(whole.length / 2)), /cut short/],
    ['a PNG with its end chunk missing', png(base, { noEnd: true }), /no end chunk|cut short/],
    ['a damaged data chunk (checksum wrong)', png(base, { damageData: true }), /checksum is wrong/],
    ['a header that says 60000 x 60000', png(base, { header: { width: 60000, height: 60000 } }), /more than is read/],
    ['a header that says 16384 x 16384 (the sides are allowed, the pixel count is not)', png(base, { header: { width: 16384, height: 16384 } }), /more than is read/],
    ['a header that says 0 x 0', png(base, { header: { width: 0, height: 0 } }), /more than is read/],
    ['16 bits to a colour', png(base, { header: { depth: 16 } }), /8-bit RGB or RGBA/],
    ['a palette picture', png(base, { header: { type: 3 } }), /8-bit RGB or RGBA/],
    ['an interlaced picture', png(base, { header: { interlace: 1 } }), /8-bit RGB or RGBA/],
    ['data for one row too few', png(base, { raw: writeRaw({ ...base, height: 31, data: base.data.subarray(0, 48 * 31 * 3) }, [0]) }), /needs/],
    ['data for one row too many', png(base, { raw: Buffer.concat([writeRaw(base, [0]), Buffer.alloc(48 * 3 + 1)]) }), /isn't|can't be unpacked|needs/],
    ['a row with a filter number that does not exist (9)', (() => { const raw = writeRaw(base, [0]); raw[(48 * 3 + 1) * 4] = 9; return png(base, { raw }); })(), /filter number \(9\)/],
    ['a packed size far beyond what the header says (50 MB of zeros): unpacking stops at the size the header gives', png(base, { raw: Buffer.alloc(50 * 1024 * 1024) }), /can't be unpacked/],
    ['an unknown chunk a reader must understand', png(base, { before: [chunk('XXXX', Buffer.from('1234'))] }), /XXXX chunk this tool doesn't read/]
  ];

  for (const [name, bytes, words] of bad) {
    let said = null;

    try {
      common.decodePng(bytes, 'bad.png');
    } catch (error) {
      said = error instanceof common.Refused ? error.message : `not a Refused: ${error.message}`;
    }

    check(`refused: ${name}`, said !== null && words.test(said), said === null ? 'it was read' : said);
  }

  // a chunk that says it is longer than the file
  const longer = Buffer.from(whole);
  longer.writeUInt32BE(0x7ffffff0, 33);   // the length of the chunk after IHDR (8 for the signature, 25 for IHDR)
  let said = null;

  try {
    common.decodePng(longer, 'bad.png');
  } catch (error) {
    said = error.message;
  }

  check('refused: a chunk whose length runs past the end of the file', said !== null && /cut short/.test(said), said);

  // an ancillary chunk (lower-case first letter) is allowed, and a palette chunk in an RGB picture too
  let withText = null;

  try {
    withText = common.decodePng(png(base, { before: [chunk('tEXt', Buffer.from('Comment\u0000hello', 'latin1')), chunk('PLTE', Buffer.from([1, 2, 3]))] }), 'made');
  } catch (error) {
    withText = error.message;
  }

  check('a picture with a text chunk and a palette chunk in it is read', withText && withText.data && withText.data.equals(base.data), typeof withText === 'string' ? withText : 'the pixels are not the same');

  // the same through the program: each one is exit 2, and no "RESULT: ZERO"
  for (const [name, bytes] of bad.slice(0, 6)) {
    const file = save(folder, 'bad.png', bytes);
    const result = kit.run('picture-compare.js', [good, file]);
    check(`through the program, ${name}: exit 2, a "couldn't be read" line, and no RESULT: ZERO`, result.code === 2 && /couldn't be read/.test(result.out) && !/RESULT: ZERO/.test(result.out), say(result));
  }

  // a bad picture in a set of good ones: the good ones are still compared, the set is not complete
  const setA = kit.make('bad-in-set-a');
  const setB = kit.make('bad-in-set-b');

  for (const frame of [60, 120]) {
    save(setA, `render-screen-f${frame}-old.png`, png(base));
    save(setB, `render-screen-f${frame}-seam.png`, frame === 120 ? Buffer.from('junk junk junk junk junk junk junk junk junk junk junk junk') : png(base));
  }

  const mixed = kit.run('picture-compare.js', [setA, setB]);
  check('a damaged screen in a set: it is said, the others are compared, exit 2, and the RESULT says the comparison is not complete',
    mixed.code === 2 && /frame 60, screen \(old vs seam\): 0 of 1536 pixels differ/.test(mixed.out) && /frame 120, screen: a picture couldn't be read/.test(mixed.out) && /not complete/.test(mixed.out), say(mixed));

  // names
  const named = kit.run('picture-compare.js', [good, nodePath.join(folder, 'good.png:stream')]);
  check('a name with a colon in it is refused, exit 2', named.code === 2, say(named));

  const wrongKind = save(folder, 'good.txt', Buffer.from('x'));
  const kind = kit.run('picture-compare.js', [good, wrongKind]);
  check('a file that is not a .png is refused, exit 2', kind.code === 2 && /isn't a \.png/.test(kind.out), say(kind));

  for (const [label, args] of [['an unknown word', ['--nope']], ['one set only', [good]], ['--route-a with a bad route', [good, good, '--route-a', 'a/b']], ['--expect with a bad word', [good, good, '--expect', 'maybe']]]) {
    const done = kit.run('picture-compare.js', args);
    check(`${label} is refused, exit 2`, done.code === 2 && /usage:|picture-compare:/.test(done.out), say(done));
  }
}

kit.finish();
