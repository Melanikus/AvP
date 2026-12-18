// sim-compare.js: says, level by level, whether two sets of runs gave the same simulation. Written 2026-12-15 for the AvP port.
//
//   node tools/compare/sim-compare.js <A> <B> [--out <folder>] [--until <frame>] [--pick only|newest] [--levels-file <file>]
//                                            [--has <text>] [--lacks <text>] [--a-has <text>] [--a-lacks <text>] [--b-has <text>] [--b-lacks <text>]
//                                            [--require-control] [--no-self-check]
//
// WHAT IT'S FOR. The game's simulation (what moves, what's hurt, what each creature has decided, the random numbers) should depend only on the
// level, the frame times and the input, never on which operating system or graphics library the game runs on. A run started with
//   -dev -renderheadless -renderfixedtime -simchecksum=30
// writes one line to its log every 30 frames (avpx/testing/support/sim_checksum.h): a sum of the whole world as the game's rules left it, in four parts
// (positions, health, behaviour, random) and a count of things. Two runs of one level that agree on every line have run the same simulation.
// This tool lines the lines up by level and frame, and says per level whether they're the same, and if not, the FIRST frame that isn't.
//
// WHAT A SIDE (A or B) CAN BE:
//   a log file         (avp_log.txt, or any *.log): one run. A and B both have to be files.
//   a run's folder     one that holds an avp_log.txt: one run.
//   a folder of runs   its sub-folders that hold an avp_log.txt (a Hudson "runs" folder), and its *.log files: a run each, told apart by the level
//                      each log says it ran ("hudson: a run starts: level X", or the first "level: avp_rifs/X.rif" line).
// The folders can be on either side of Windows and Linux: from Windows a Linux folder is \\wsl.localhost\<distribution>\home\..., and from Linux
// a Windows folder is /mnt/c/... Only names made of letters, digits, space and . _ - ( ) + , ' ~ $ @ # = & are read (compare-common.js says why).
// Run lines end with a line feed or a carriage return and a line feed alike, so a Windows log and a Linux log read the same.
//
// THE LINES. Two forms are read: "sim checksum: frame F all X positions P ..." (12-03), and the same with "level W" after the frame, W being the level
// the game loaded it by. A level word must agree with the hudson line's level, and with the other lines of the log. A "sim checksum: frame" line of
// no form makes the log INVALID, so half a line is never dropped quietly.
//
// WHAT IT SAYS, per level, one of:
//   SAME             every checksum line both runs have is the same, and neither is missing a line the other has
//   DIFFERENT        some line differs: it says how many, the first frame, and which parts differ there (positions, health, behaviour, random, blocks)
//   INCOMPLETE       every line both have is the same, but one run stopped early or skipped lines the other has: not a pass
//   ONLY-IN-A/B      only one side has a run of the level; MISSING: neither has it, though --levels-file lists it
//   NO-CHECKSUMS     a log without checksum lines (the run didn't ask for them, or didn't get that far): never a pass
//   NO-COMMON-FRAMES the two logs have lines, but none on the same frame
//   AMBIGUOUS        a side has more than one run of the level (--pick newest takes the newest; --has/--lacks choose by what run.txt says)
//   INVALID          a log that can't be trusted: the same frame twice with different sums, or a line whose "all" isn't what its four parts give
//                    (--no-self-check turns the second check off, for a log line of another form)
// Then the totals, and one RESULT line. The exit code is 0 only if every level is SAME (and every control was seen), 1 if any level isn't (a level
// with no checksums at all included), and 2 if there was no level to line up at all, or a side couldn't be read, or the tool couldn't finish.
//
// THE CONTROL. A comparer that says "same" has shown nothing until it has been shown to say "different" when it should. The game's -simnudge=F
// moves one creature 1 mm at frame F after that frame's rules have run. Compare a plain run of a level with one made with -simnudge (as two log
// files, or as two sets that hold the level once each): the tool then expects DIFFERENT, with the first frame at F or after it. It says
// CONTROL SEEN when that's what it finds. CONTROL NOT SEEN (the nudge changed nothing the tool can see) or CONTROL MUDDLED (the runs already
// differed before F) fail the whole comparison, because a comparer that can't see a 1 mm move proves nothing about the levels that read SAME.
// --require-control also fails a comparison that has no control in it at all.
//
// A run that stopped before the end of what it was asked for is INCOMPLETE even when the other run stopped at the same place. The frames asked
// come from the run's "hudson: a run starts: level X, N frames" line (a full run's last line is at the largest multiple of the step below N: 600
// asked, a line every 30 frames, ends at 570), or from --asked N when the logs don't say. A comparison of runs whose length can't be told is not a pass.
// --until F leaves out every frame after F on both sides (for a Linux run that is shorter than the Windows one on purpose).
// --has T / --lacks T keep only the runs of a folder whose run.txt (its "exe=" and "arguments=" lines, read as one text) holds T / doesn't; --a-has,
// --a-lacks, --b-has and --b-lacks do the same for one side only, so one folder can be both sides: --a-has -renderheadless --b-lacks -renderheadless.
// A log named on its own, and a run with no run.txt when --has or --lacks is used, are never chosen by them (the second is said in the report).
// --out <folder> writes the report as sim-compare-report.txt and sim-compare-report.json there, as well as showing it.
'use strict';
const nodePath = require('path');
const { Refused, checkedPath, look, listDir, outFolder, writeInFolder, readLines } = require('./compare-common.js');

const kMostFrames = 500000;    // checksum lines in one log
const kMostLogs = 5000;        // logs on one side
const kParts = ['positions', 'health', 'behaviour', 'random', 'blocks'];
const kStatuses = ['SAME', 'DIFFERENT', 'INCOMPLETE', 'ONLY-IN-A', 'ONLY-IN-B', 'MISSING', 'NO-CHECKSUMS', 'NO-COMMON-FRAMES', 'AMBIGUOUS', 'INVALID'];

// What the game writes (avpx/testing/support/sim_checksum.h, SimChecksum_Line and SimChecksum_Frame). Each is held to the whole line, so half a line
// (a log cut off in the middle) is never taken for a checksum.
// Two forms of the checksum line: the first the game wrote on 2026-12-03, the second adds the level ("level W" after the frame, W the name the game
// loaded the level by: letters, digits and _ . - /, a \ written as /, anything else as _, at most 63 letters, "none" when there is none). "all" is the
// same in both, because the level is not in the sum. A "sim checksum: frame" line of neither form is counted and makes the log INVALID.
const kSumLine = /^sim checksum: frame (\d{1,9})(?: level ([A-Za-z0-9_./-]{1,63}))? all ([0-9a-f]{16}) positions ([0-9a-f]{16}) health ([0-9a-f]{16}) behaviour ([0-9a-f]{16}) random ([0-9a-f]{16}) blocks (\d{1,9})\s*$/;
const kEveryLine = /^sim checksum: -simchecksum=(\d{1,9})\s*$/;
const kNudgeLine = /^sim checksum: the control moved thing (\d{1,9}) of the active list 1 mm along x at frame (\d{1,9}) \(-simnudge\)\s*$/;
const kNudgeNothing = /^sim checksum: the control found nothing to move at frame (\d{1,9}) \(-simnudge\)\s*$/;
const kRunStartLine = /^hudson: a run starts: level ([A-Za-z0-9_.-]{1,100}), (\d{1,9}) frames/;
const kLevelLine = /^level: avp_rifs[\\/]([A-Za-z0-9_.-]{1,100})\.rif is \d+ bytes/i;

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE SUM, so that a line can be checked against itself. The same FNV-1a as sim_checksum.h: for each byte the sum is XORed with it and
// multiplied by 1099511628211, from 14695981039346656037, 64 bits. "all" is that over the four parts' sums (each as its eight bytes, lowest first),
// then the count of things (as four bytes, lowest first).
const kSumStart = 14695981039346656037n;
const kSumTimes = 1099511628211n;
const kSum64 = (1n << 64n) - 1n;

function sumAdd(sum, bytes) {
  for (const byte of bytes) {
    sum = ((sum ^ BigInt(byte)) * kSumTimes) & kSum64;
  }

  return sum;
}

function sumAddHex(sum, hex16) {
  const bytes = [];

  for (let i = 14; i >= 0; i -= 2) {   // the hex is the high byte first; the sum takes the low byte first
    bytes.push(parseInt(hex16.slice(i, i + 2), 16));
  }

  return sumAdd(sum, bytes);
}

// What "all" should be for a line's four parts and count, as the 16 hex letters the log has
function simAll(line) {
  let sum = kSumStart;

  for (const part of ['positions', 'health', 'behaviour', 'random']) {
    sum = sumAddHex(sum, line[part]);
  }

  const blocks = Number(line.blocks) >>> 0;
  sum = sumAdd(sum, [blocks & 0xff, (blocks >>> 8) & 0xff, (blocks >>> 16) & 0xff, (blocks >>> 24) & 0xff]);
  return sum.toString(16).padStart(16, '0');
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// ONE LOG

// What a log says: its level, the frames asked for, how often the checksum was asked for, the control's nudge if there was one, every
// checksum line by frame, and what's wrong with it if anything.
function parseLog(file, selfCheck) {
  const run = { file, level: null, asked: null, every: null, nudge: null, frames: new Map(), problems: [], badSums: 0, words: new Map(), unknown: 0, unknownFirst: '' };
  let firstLevelLine = null;
  let hudsonLevel = null;
  let first = true;

  readLines(file, (text) => {
    let line = text;

    if (first) {
      first = false;

      if (line.startsWith('\xef\xbb\xbf')) {
        line = line.slice(3);
      }
    }

    if (line.startsWith('sim checksum: ')) {
      const sum = kSumLine.exec(line);

      if (sum) {
        const found = { all: sum[3], positions: sum[4], health: sum[5], behaviour: sum[6], random: sum[7], blocks: String(Number(sum[8])) };
        const frame = Number(sum[1]);

        if (sum[2] && !run.words.has(sum[2].toLowerCase())) {
          run.words.set(sum[2].toLowerCase(), sum[2]);
        }
        const had = run.frames.get(frame);

        if (had) {
          if (kParts.some((part) => had[part] !== found[part]) || had.all !== found.all) {
            run.problems.push(`frame ${frame} is in the log twice with different sums`);
          }

          return;
        }

        if (run.frames.size >= kMostFrames) {
          throw new Refused(`${file} has more than ${kMostFrames} checksum lines`);
        }

        if (selfCheck && simAll(found) !== found.all) {
          run.badSums++;

          if (run.badSums <= 3) {
            run.problems.push(`frame ${frame}: "all" ${found.all} isn't what its four parts and count give (${simAll(found)})`);
          }
        }

        run.frames.set(frame, found);
        return;
      }

      if (line.startsWith('sim checksum: frame ')) {
        // it says it is a checksum line and isn't one this tool can read: half a line (a run that died while writing), or a form it doesn't know
        run.unknown++;
        run.unknownFirst = run.unknown === 1 ? line.slice(0, 100) : run.unknownFirst;
        return;
      }

      const every = kEveryLine.exec(line);

      if (every) {
        run.every = Number(every[1]);
        return;
      }

      const nudged = kNudgeLine.exec(line);

      if (nudged) {
        run.nudge = { frame: Number(nudged[2]), moved: true };
        return;
      }

      const nothing = kNudgeNothing.exec(line);

      if (nothing) {
        run.nudge = { frame: Number(nothing[1]), moved: false };
      }

      return;
    }

    if (hudsonLevel === null && line.startsWith('hudson: a run starts: ')) {
      const started = kRunStartLine.exec(line);

      if (started) {
        hudsonLevel = started[1];
        run.asked = Number(started[2]);
      }

      return;
    }

    if (firstLevelLine === null && line.startsWith('level: ')) {
      const found = kLevelLine.exec(line);

      if (found) {
        firstLevelLine = found[1];
      }
    }
  });

  const words = [...run.words.values()];

  if (run.unknown > 0) {
    run.problems.push(`${run.unknown} lines start "sim checksum: frame" and are not a form this tool reads, so they were not compared (the first: "${run.unknownFirst}")`);
  }

  if (words.length > 1) {
    run.problems.push(`its checksum lines name more than one level: ${words.slice(0, 4).join(', ')}`);
  }

  if (words.length === 1 && hudsonLevel !== null && words[0].toLowerCase() !== hudsonLevel.toLowerCase()) {
    run.problems.push(`its checksum lines say level ${words[0]}, but its "hudson: a run starts" line says level ${hudsonLevel}`);
  }

  run.level = hudsonLevel !== null ? hudsonLevel : (words.length ? words[0] : firstLevelLine);

  if (run.badSums > 3) {
    run.problems.push(`${run.badSums - 3} more lines whose "all" isn't what their parts give`);
  }

  return run;
}

// The step between a run's checksum lines: what its -simchecksum=N says, or else the largest number every frame is a multiple of
function stepOf(run) {
  if (run.every) {
    return run.every;
  }

  let step = 0;

  for (const frame of run.frames.keys()) {
    let a = step;
    let b = frame;

    while (b) {
      [a, b] = [b, a % b];
    }

    step = a;
  }

  return step;
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// TWO LOGS OF ONE LEVEL

// The largest of a list of numbers, 0 for none (Math.max(...list) fails on a list of a few hundred thousand)
function largest(list) {
  let most = 0;

  for (const number of list) {
    most = number > most ? number : most;
  }

  return most;
}

// A result with nothing found yet
function blankResult(status, notes) {
  return { status, compared: 0, differing: 0, low: 0, high: 0, first: null, firstParts: [], onlyA: 0, onlyB: 0, lastA: 0, lastB: 0, notes: notes || [], control: null };
}

// The last frame a run that ran to its end has a checksum line for, as far as the frames asked say. The game's frame loop runs frames up to
// the one before the number asked for: 600 asked with a line every 30 frames ends at 570, 390 asked with a line every frame ends at 389. It is
// the largest multiple of the step below the number asked, and no more than until, if that is asked. 0: nothing is known about it.
function lastOfAFullRun(asked, step, until) {
  if (!asked || !step) {
    return 0;
  }

  const most = until ? Math.min(asked - 1, until) : asked - 1;
  return Math.floor(most / step) * step;
}

function compareRuns(a, b, until, askedFor) {
  const inRange = (frame) => !until || frame <= until;
  const result = blankResult('SAME');
  const framesA = [...a.frames.keys()].filter(inRange);
  const framesB = [...b.frames.keys()].filter(inRange);

  result.lastA = largest(framesA);
  result.lastB = largest(framesB);

  const bad = [...a.problems.map((p) => `A: ${p}`), ...b.problems.map((p) => `B: ${p}`)];

  if (bad.length) {
    result.status = 'INVALID';
    result.notes.push(...bad);
    return result;
  }

  if (framesA.length === 0 || framesB.length === 0) {
    result.status = 'NO-CHECKSUMS';

    if (framesA.length === 0) {
      result.notes.push('A has no checksum lines (a run needs -dev -simchecksum=N, and has to get as far as frame N)');
    }

    if (framesB.length === 0) {
      result.notes.push('B has no checksum lines (a run needs -dev -simchecksum=N, and has to get as far as frame N)');
    }

    return result;
  }

  const common = framesA.filter((frame) => b.frames.has(frame)).sort((x, y) => x - y);
  // A frame one run has and the other doesn't only counts as missing if the other run asked for lines on that frame: a run that writes a line
  // every 30 frames isn't missing frame 7 of one that writes one every frame.
  const stepA = stepOf(a);
  const stepB = stepOf(b);

  result.onlyA = framesA.filter((frame) => !b.frames.has(frame) && stepB > 0 && frame % stepB === 0).length;
  result.onlyB = framesB.filter((frame) => !a.frames.has(frame) && stepA > 0 && frame % stepA === 0).length;

  if (common.length === 0) {
    result.status = 'NO-COMMON-FRAMES';
    result.notes.push(`A has lines every ${stepA} frames (${framesA.length} of them), B every ${stepB} (${framesB.length}), and none is on the same frame`);
    return result;
  }

  result.compared = common.length;
  result.low = common[0];
  result.high = common[common.length - 1];

  for (const frame of common) {
    const x = a.frames.get(frame);
    const y = b.frames.get(frame);
    const apart = kParts.filter((part) => x[part] !== y[part]);

    if (apart.length || x.all !== y.all) {
      result.differing++;

      if (result.first === null) {
        result.first = frame;
        result.firstParts = apart.length ? apart : ['all'];
      }
    }
  }

  // A run that stopped before the end of what it was asked for is not a whole run, even when the other one stopped at the same place: a level
  // that dies at the same frame on both sides (a file missing on one operating system, the same crash twice) would read SAME otherwise.
  // The frames asked come from the run's own "hudson: a run starts" line, or the other run's, or --asked.
  const asked = a.asked || b.asked || askedFor || 0;
  let stopped = false;

  for (const [side, run, last, step] of [['A', a, result.lastA, stepA], ['B', b, result.lastB, stepB]]) {
    const wanted = lastOfAFullRun(run.asked || asked, step, until);

    if (wanted > 0 && last < wanted) {
      stopped = true;
      result.notes.push(`${side} stopped at frame ${last} of the ${run.asked || asked} asked: a run that ran to its end has a line at frame ${wanted}`);
    }
  }

  if (a.asked && b.asked && a.asked !== b.asked) {
    result.notes.push(`A was asked for ${a.asked} frames and B for ${b.asked}`);
  }

  if (!asked) {
    result.lengthUnchecked = true;
    result.notes.push("how many frames were asked isn't in either log, so a run that stopped early the same way on both sides can't be told from a whole one (--asked N says)");
  }

  if (result.differing > 0) {
    result.status = 'DIFFERENT';
  } else if (result.onlyA || result.onlyB || stopped) {
    result.status = 'INCOMPLETE';
  }

  if (result.onlyA) {
    result.notes.push(`${result.onlyA} frames only A has (A's last is ${result.lastA}, B's last is ${result.lastB})`);
  }

  if (result.onlyB) {
    result.notes.push(`${result.onlyB} frames only B has (A's last is ${result.lastA}, B's last is ${result.lastB})`);
  }

  const nudged = a.nudge && !b.nudge ? a.nudge : (b.nudge && !a.nudge ? b.nudge : null);

  if (nudged) {
    // the game makes the nudge at its frame BEFORE it writes that frame's sum, so the first difference is on the first frame both have at or after it
    const after = common.find((frame) => frame >= nudged.frame);
    result.controlFrame = after === undefined ? null : after;
  }

  if (stepA !== stepB && stepA > 0 && stepB > 0) {
    result.notes.push(`A has a line every ${stepA} frames and B every ${stepB}: only the ${common.length} frames both have were compared`);
  }

  return result;
}

// If exactly one of the two runs was made with -simnudge, this comparison is the control: what it should find, and whether it did
function judgeControl(a, b, result) {
  if (!!a.nudge === !!b.nudge) {
    return null;
  }

  const side = a.nudge ? 'A' : 'B';
  const nudge = a.nudge || b.nudge;

  if (!nudge.moved) {
    return { side, frame: nudge.frame, verdict: 'NOT SEEN', why: `${side}'s run found nothing to move at frame ${nudge.frame}, so there was no control` };
  }

  if (result.status !== 'DIFFERENT') {
    return { side, frame: nudge.frame, verdict: 'NOT SEEN', why: `${side} moved a creature 1 mm at frame ${nudge.frame}, and the comparison says ${result.status}: the comparer can't see it` };
  }

  if (result.first < nudge.frame) {
    return { side, frame: nudge.frame, verdict: 'MUDDLED', why: `${side} moved a creature at frame ${nudge.frame}, but the runs already differed at frame ${result.first}` };
  }

  if (result.first !== result.controlFrame) {
    return { side, frame: nudge.frame, verdict: 'NOT SEEN', why: `${side} moved a creature 1 mm at frame ${nudge.frame}, before that frame's sum was written, so the first difference has to be at frame ${result.controlFrame}, and it is at frame ${result.first}: the comparer can't see the nudge where it was made` };
  }

  if (!result.firstParts.includes('positions')) {
    return { side, frame: nudge.frame, verdict: 'NOT SEEN', why: `${side} moved a creature 1 mm at frame ${nudge.frame}; the first difference is at frame ${result.first}, in ${result.firstParts.join(', ')} and not in positions, which is what a move changes` };
  }

  return { side, frame: nudge.frame, verdict: 'SEEN', why: `${side} moved a creature 1 mm at frame ${nudge.frame}; the first difference is at frame ${result.first}` };
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// A SIDE

function checkLogName(file) {
  const name = nodePath.basename(file);

  if (!/\.(txt|log)$/i.test(name)) {
    throw new Refused(`${file}: a log is a .txt or .log file`);
  }
}

// What run.txt (the run's own record, from run-hudson) says: its arguments, its exe. Not every run has one.
function readMeta(folder) {
  const file = nodePath.join(folder, 'run.txt');
  let found;

  try {
    found = look(file);
  } catch (error) {
    return null;
  }

  if (!found.isFile) {
    return null;
  }

  const meta = { arguments: '', exe: '' };

  try {
    readLines(file, (line) => {
      if (line.startsWith('arguments=')) {
        meta.arguments = line.slice(10, 4000);
      } else if (line.startsWith('exe=')) {
        meta.exe = line.slice(4, 200);
      }
    }, 1024 * 1024);
  } catch (error) {
    return null;
  }

  return meta;
}

// The runs a side names, each read: { name, file, mtimeMs, meta, log }, and what was left out and why
function readSide(given, options, which) {
  const path = checkedPath(given);
  const found = look(path);
  const side = { path, isFile: found.isFile, runs: [], left: [] };

  if (found.isFile) {
    checkLogName(path);
    side.runs.push({ name: nodePath.basename(path), file: path, mtimeMs: found.mtimeMs, meta: null });
  } else if (found.isDir) {
    const own = nodePath.join(path, 'avp_log.txt');
    let ownFound = null;

    try {
      ownFound = look(own);
    } catch (error) {
      ownFound = null;

      if (/ is a link/.test(error.message)) {
        side.left.push(`avp_log.txt in ${path} is a link, so it wasn't read`);
      }
    }

    if (ownFound && ownFound.isFile) {
      side.runs.push({ name: nodePath.basename(path), file: own, mtimeMs: ownFound.mtimeMs, meta: readMeta(path) });
    } else {
      const listed = listDir(path);

      if (listed.left) {
        side.left.push(`${listed.left} names in ${path} that this tool doesn't read`);
      }

      for (const name of listed.names) {
        const full = nodePath.join(path, name);
        let inner;

        try {
          inner = look(full);
        } catch (error) {
          side.left.push(`${name}: ${error.message}`);
          continue;
        }

        if (inner.isDir) {
          const log = nodePath.join(full, 'avp_log.txt');
          let logFound = null;

          try {
            logFound = look(log);
          } catch (error) {
            logFound = null;

            if (/ is a link/.test(error.message)) {
              side.left.push(`${name}: avp_log.txt is a link, so it wasn't read`);
            }
          }

          if (logFound && logFound.isFile) {
            side.runs.push({ name, file: log, mtimeMs: logFound.mtimeMs, meta: readMeta(full) });
          }
        } else if (inner.isFile && /\.log$/i.test(name)) {
          side.runs.push({ name, file: full, mtimeMs: inner.mtimeMs, meta: null });
        }

        if (side.runs.length > kMostLogs) {
          throw new Refused(`${path} holds more than ${kMostLogs} runs`);
        }
      }
    }
  } else {
    throw new Refused(`${path} isn't a file or a folder`);
  }

  // Which runs count, by what run.txt says they were started with (a log named on its own always counts)
  side.runs = side.runs.filter((run) => {
    if (found.isFile || (options.has[which].length === 0 && options.lacks[which].length === 0)) {
      return true;
    }

    if (!run.meta) {
      side.left.push(`${run.name}: no run.txt, so --has/--lacks can't be applied to it`);
      return false;
    }

    const said = `exe=${run.meta.exe} ${run.meta.arguments}`;
    const kept = options.has[which].every((text) => said.includes(text)) && options.lacks[which].every((text) => !said.includes(text));

    if (!kept) {
      side.left.push(`${run.name}: left out by --has/--lacks`);
    }

    return kept;
  });

  for (const run of side.runs) {
    try {
      run.log = parseLog(run.file, options.selfCheck);
    } catch (error) {
      if (!(error instanceof Refused)) {
        throw error;
      }

      run.log = null;
      side.left.push(`${run.name}: ${error.message}`);
    }
  }

  side.runs = side.runs.filter((run) => run.log !== null);
  return side;
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE TWO SIDES TOGETHER

function pickRun(runs, how) {
  if (how === 'newest') {
    return [...runs].sort((x, y) => (x.mtimeMs - y.mtimeMs) || (x.name < y.name ? -1 : 1)).pop();
  }

  return runs[0];
}

function compareSides(sideA, sideB, options) {
  const rows = [];
  const groups = (side) => {
    const map = new Map();

    for (const run of side.runs) {
      const key = run.log.level ? run.log.level.toLowerCase() : null;

      if (key === null) {
        side.left.push(`${run.name}: the log doesn't say which level it ran`);
        continue;
      }

      if (!map.has(key)) {
        map.set(key, { name: run.log.level, runs: [] });
      }

      map.get(key).runs.push(run);
    }

    return map;
  };

  if (sideA.isFile && sideB.isFile) {
    const a = sideA.runs[0];
    const b = sideB.runs[0];

    if (!a || !b) {
      throw new Refused('a log named on the command line could not be read: ' + [...sideA.left, ...sideB.left].join('; '));
    }

    const apart = a.log.level && b.log.level && a.log.level.toLowerCase() !== b.log.level.toLowerCase();
    const result = apart ? blankResult('INVALID', [`the logs are of different levels: A ran ${a.log.level} and B ran ${b.log.level}`]) : compareRuns(a.log, b.log, options.until, options.asked);

    return [{ level: a.log.level || b.log.level || '(the log)', ...result, control: judgeControl(a.log, b.log, result) }];
  }

  if (sideA.isFile !== sideB.isFile) {
    throw new Refused('give two log files, or two folders: not one of each');
  }

  const groupA = groups(sideA);
  const groupB = groups(sideB);
  const keys = new Set([...groupA.keys(), ...groupB.keys(), ...options.levels.map((level) => level.toLowerCase())]);

  for (const key of [...keys].sort()) {
    const inA = groupA.get(key);
    const inB = groupB.get(key);
    const name = (inA && inA.name) || (inB && inB.name) || key;

    if (!inA && !inB) {
      rows.push({ level: name, ...blankResult('MISSING', ['neither side has a run of this level']) });
      continue;
    }

    if (!inA || !inB) {
      rows.push({ level: name, ...blankResult(inA ? 'ONLY-IN-A' : 'ONLY-IN-B', [`${inA ? 'B' : 'A'} has no run of this level`]) });
      continue;
    }

    if ((inA.runs.length > 1 || inB.runs.length > 1) && options.pick === 'only') {
      const named = (side, group) => (group.runs.length > 1 ? `${side} has ${group.runs.length} (${group.runs.map((r) => r.name).join(', ')})` : null);
      rows.push({ level: name, ...blankResult('AMBIGUOUS', [[named('A', inA), named('B', inB)].filter(Boolean).join('; ') + ': --pick newest, or --has/--lacks, says which']) });
      continue;
    }

    const a = pickRun(inA.runs, options.pick);
    const b = pickRun(inB.runs, options.pick);
    const result = compareRuns(a.log, b.log, options.until, options.asked);

    rows.push({ level: name, ...result, control: judgeControl(a.log, b.log, result) });
  }

  return rows;
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE REPORT

function totalsOf(rows, options) {
  const counts = {};

  for (const status of kStatuses) {
    counts[status] = 0;
  }

  const controls = { seen: 0, notSeen: 0, muddled: 0 };

  for (const row of rows) {
    if (row.control) {
      if (row.control.verdict === 'SEEN') {
        controls.seen++;
      } else if (row.control.verdict === 'NOT SEEN') {
        controls.notSeen++;
      } else {
        controls.muddled++;
      }

      continue;
    }

    counts[row.status]++;
  }

  const real = rows.filter((row) => !row.control);
  const unchecked = real.filter((row) => row.status === 'SAME' && row.lengthUnchecked).length;
  const controlsFailed = controls.notSeen + controls.muddled > 0;
  const noControl = controls.seen + controls.notSeen + controls.muddled === 0;
  const failed = real.some((row) => row.status !== 'SAME') || controlsFailed || unchecked > 0 || (options.requireControl && noControl);

  return { counts, controls, real: real.length, failed, noControl, controlsFailed, unchecked };
}

function describe(row) {
  if (row.control) {
    return `CONTROL ${row.control.verdict}`;
  }

  return row.status;
}

function formatReport(sideA, sideB, rows, options) {
  const out = [];
  const totals = totalsOf(rows, options);
  const table = [['level', 'frames compared', 'differ', 'first difference', 'result']];

  out.push(`sim compare: A = ${sideA.path}${sideA.isFile ? '' : ` (${sideA.runs.length} runs read)`}`);
  out.push(`             B = ${sideB.path}${sideB.isFile ? '' : ` (${sideB.runs.length} runs read)`}`);

  if (options.until) {
    out.push(`             frames after ${options.until} are left out on both sides (--until)`);
  }

  for (const row of rows) {
    const range = row.compared ? `${row.compared} (${row.low}-${row.high})` : '-';
    const first = row.first === null ? '-' : `frame ${row.first}: ${row.firstParts.join(', ')}`;

    table.push([row.level, range, row.compared ? String(row.differing) : '-', first, describe(row)]);
  }

  const widths = table[0].map((_, column) => Math.max(...table.map((line) => line[column].length)));

  for (const line of table) {
    out.push(line.map((cell, column) => cell.padEnd(widths[column])).join('  ').trimEnd());
  }

  const noted = rows.filter((row) => row.notes.length || row.control);

  if (noted.length) {
    out.push('');

    for (const row of noted) {
      for (const note of row.notes) {
        out.push(`  ${row.level}: ${note}`);
      }

      if (row.control) {
        out.push(`  ${row.level}: control: ${row.control.why}`);
      }
    }
  }

  const left = [...sideA.left.map((text) => `A: ${text}`), ...sideB.left.map((text) => `B: ${text}`)];

  if (left.length) {
    out.push('');
    out.push(`not read or left out (${left.length}):`);

    for (const text of left.slice(0, 30)) {
      out.push(`  ${text}`);
    }

    if (left.length > 30) {
      out.push(`  ... and ${left.length - 30} more`);
    }
  }

  out.push('');
  out.push(`levels: ${totals.real} compared, ${kStatuses.map((status) => `${status} ${totals.counts[status]}`).join(', ')}`);

  if (totals.controls.seen + totals.controls.notSeen + totals.controls.muddled > 0) {
    out.push(`controls: ${totals.controls.seen} seen, ${totals.controls.notSeen} not seen, ${totals.controls.muddled} muddled`);
  } else {
    out.push('controls: none in this comparison (neither side was run with -simnudge), so a clean result here has not been shown to be one the comparer could have seen otherwise');
  }

  const bad = rows.filter((row) => !row.control && row.status !== 'SAME');
  const reasons = [];

  if (bad.length) {
    const different = bad.filter((row) => row.status === 'DIFFERENT').sort((x, y) => x.first - y.first);
    const earliest = different.length ? `; the earliest difference is ${different[0].level} at frame ${different[0].first}` : '';

    reasons.push(`${bad.length} of ${totals.real} levels are not SAME${earliest}`);
  }

  if (totals.unchecked > 0) {
    reasons.push(`${totals.unchecked} levels read SAME but nothing says how many frames their runs were asked for (give --asked N, or use runs with the "hudson: a run starts" line), so a run that stopped early the same way on both sides could read SAME`);
  }

  if (totals.controlsFailed) {
    reasons.push('the control was not seen clearly, and a comparer that cannot see a deliberate change proves nothing about the levels that read SAME');
  }

  if (options.requireControl && totals.noControl) {
    reasons.push('--require-control asked for a control in the comparison, and there is none');
  }

  if (rows.length === 0) {
    out.push('RESULT: nothing to compare');
  } else if (bad.length) {
    out.push(`RESULT: NOT THE SAME. ${reasons.join('; ')}`);
  } else if (reasons.length) {
    out.push(`RESULT: NOT PROVEN. ${reasons.join('; ')}`);
  } else if (totals.real === 0) {
    out.push('RESULT: CONTROL SEEN. The comparer sees the deliberate change, at the frame it was made');
  } else {
    out.push(`RESULT: SAME. All ${totals.real} levels give the same checksum on every frame both runs have${totals.controls.seen ? ', and the control was seen' : ''}`);
  }

  return out;
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE COMMAND LINE

const kUsage = 'usage: node sim-compare.js <A> <B> [--out <folder>] [--until <frame>] [--asked <frames>] [--pick only|newest] [--levels-file <file>] [--has <text>] [--lacks <text>] [--a-has <text>] [--a-lacks <text>] [--b-has <text>] [--b-lacks <text>] [--require-control] [--no-self-check]\n' +
  '  A and B: two log files, or two folders (a run\'s folder, or a folder of runs)';

function readLevelsFile(given) {
  const file = checkedPath(given);
  const levels = [];

  if (!look(file).isFile) {
    throw new Refused(`${file} isn't a file`);
  }

  readLines(file, (line) => {
    const name = line.trim();

    if (name === '' || name.startsWith('#')) {
      return;
    }

    if (!/^[A-Za-z0-9_.-]{1,100}$/.test(name)) {
      throw new Refused(`${file}: "${name.slice(0, 60)}" isn't a level name`);
    }

    levels.push(name);
  }, 1024 * 1024);

  return levels;
}

function parseArguments(argv) {
  const options = { out: null, until: 0, asked: 0, pick: 'only', levels: [], levelsFile: null, has: { a: [], b: [] }, lacks: { a: [], b: [] }, requireControl: false, selfCheck: true, sides: [] };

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
    } else if (word === '--until') {
      const text = value();

      if (!/^\d{1,9}$/.test(text) || Number(text) < 1) {
        throw new Refused('--until takes a frame number, 1 or more');
      }

      options.until = Number(text);
    } else if (word === '--asked') {
      const text = value();

      if (!/^\d{1,9}$/.test(text) || Number(text) < 1) {
        throw new Refused('--asked takes the number of frames the runs were asked for, 1 or more');
      }

      options.asked = Number(text);
    } else if (word === '--pick') {
      options.pick = value();

      if (options.pick !== 'only' && options.pick !== 'newest') {
        throw new Refused('--pick takes only or newest');
      }
    } else if (word === '--levels-file') {
      options.levelsFile = value();
    } else if (/^--(a-|b-)?(has|lacks)$/.test(word)) {
      const text = value();
      const [, side, kind] = /^--(a-|b-)?(has|lacks)$/.exec(word);

      if (text.length < 1 || text.length > 100 || /[\u0000-\u001f]/.test(text)) {
        throw new Refused(`${word} takes 1 to 100 letters, with no control characters`);
      }

      for (const which of side ? [side[0]] : ['a', 'b']) {
        (kind === 'has' ? options.has : options.lacks)[which].push(text);
      }
    } else if (word === '--require-control') {
      options.requireControl = true;
    } else if (word === '--no-self-check') {
      options.selfCheck = false;
    } else if (word === '--help' || word === '-h') {
      throw new Refused(kUsage);
    } else if (word.startsWith('--')) {
      throw new Refused(`${word} isn't a word this tool knows\n${kUsage}`);
    } else {
      options.sides.push(word);
    }
  }

  if (options.sides.length !== 2) {
    throw new Refused(`give exactly two things to compare, A and B\n${kUsage}`);
  }

  return options;
}

// Runs the tool. Says what it found through say(line), and gives back the exit code.
function main(argv, say) {
  try {
    const options = parseArguments(argv);

    if (options.levelsFile) {
      options.levels = readLevelsFile(options.levelsFile);
    }

    const sideA = readSide(options.sides[0], options, 'a');
    const sideB = readSide(options.sides[1], options, 'b');
    const rows = compareSides(sideA, sideB, options);
    const lines = formatReport(sideA, sideB, rows, options);
    const totals = totalsOf(rows, options);

    for (const line of lines) {
      say(line);
    }

    if (options.out) {
      const folder = outFolder(options.out);
      const json = { a: sideA.path, b: sideB.path, until: options.until || null, rows, totals: { levels: totals.real, counts: totals.counts, controls: totals.controls, failed: totals.failed } };

      writeInFolder(folder, 'sim-compare-report.txt', lines.join('\n') + '\n');
      writeInFolder(folder, 'sim-compare-report.json', JSON.stringify(json, null, 2) + '\n');
      say(`report written to ${folder}`);
    }

    return rows.length === 0 ? 2 : (totals.failed ? 1 : 0);
  } catch (error) {
    // Whatever went wrong, it was not a pass: a read error part-way (a disk or share that failed) is exit 2 and says so, never a stack and never 0
    say(`sim-compare: ${error instanceof Refused ? error.message : `it could not finish (${error.code || error.name}: ${error.message})`}`);
    return 2;
  }
}

module.exports = { parseLog, compareRuns, judgeControl, simAll, stepOf, readSide, compareSides, main, kStatuses };

if (require.main === module) {
  process.exitCode = main(process.argv.slice(2), (line) => console.log(line));
}
