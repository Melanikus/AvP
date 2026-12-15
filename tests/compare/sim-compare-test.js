// sim-compare-test.js: tries tools/compare/sim-compare.js on logs made for the purpose. Written 2026-12-15 for the AvP port.
//
//   node tests/compare/sim-compare-test.js
//
// The tool says "same" or "different" about runs it can't check itself, so each way it can be wrong has a check here, and each check looks at
// the words the tool says, not only its exit code (a mistake on another line must not be able to hide one that isn't being checked at all):
//   - the same logs read the same, whichever way their lines end;
//   - a deliberate change shows up as different, on the right frame, in the right part, once for each of the five parts;
//   - the control (-simnudge) is seen when it should be, and a control that is not seen fails the whole comparison;
//   - a run that stopped early, has no checksums, repeats a frame, or carries a line that doesn't add up, is never "same";
//   - a whole folder of runs is lined up by level, and what is missing or twice there is said;
//   - input that is hostile (a huge line, junk, a cut line, a name that is a device or a stream) is refused or ignored, never believed.
// One check uses two lines the game itself wrote (a headless run of 2026-12-03, Leadworks_coop), to prove that the tool's idea of the sum is
// the game's: every other log here is made with the tool's own sum.
'use strict';
const fs = require('fs');
const nodePath = require('path');
const { makeKit } = require('./compare-test-kit.js');
const { simAll } = require('../../tools/compare/sim-compare.js');
const common = require('../../tools/compare/compare-common.js');

const kit = makeKit('sim-compare-test');
const { check } = kit;

// ------------------------------------------------------------------------------------------------------------------------------------------
// MAKING LOGS

// A 64-bit number made from three small ones, as 16 hex letters: no two of (part, frame, change) give the same one for these tests' purposes
function hex(part, frame, change) {
  let sum = 1469598103934665603n;

  for (const number of [part, frame, change]) {
    sum = ((sum ^ BigInt(number)) * 1099511628211n) & ((1n << 64n) - 1n);
  }

  return sum.toString(16).padStart(16, '0');
}

// One checksum line. changes says, for each part, from which frame its sums are different (as when a run goes its own way from there).
function sumLine(frame, changes, blocks, word) {
  const parts = {};
  const names = ['positions', 'health', 'behaviour', 'random'];

  names.forEach((name, number) => {
    parts[name] = hex(number, frame, changes[name] && frame >= changes[name] ? 1 : 0);
  });

  parts.blocks = String(blocks === undefined ? 62 : blocks);

  return `sim checksum: frame ${frame}${word ? ` level ${word}` : ''} all ${simAll(parts)} positions ${parts.positions} health ${parts.health} behaviour ${parts.behaviour} random ${parts.random} blocks ${parts.blocks}`;
}

// The text of a log: what the game writes around the checksum lines, and the lines every `every` frames from `first` to `last`.
//   level, asked   the level and the frames the run was asked for ("hudson: a run starts" line); level null leaves that line out
//   levelLine      write the "level: avp_rifs/..." line too (a log with no hudson line has only this one)
//   changes        { positions: 300 } etc.: from which frame a part's sums are different
//   nudge          { frame, moved }: the control's line, as the game writes it
//   word           the level word of the newer form of the line ("level W" after the frame)
//   extra          lines put in before the checksum lines
function makeLog(options) {
  const every = options.every || 30;
  const first = options.first || every;
  const last = options.last || 600;
  const lines = ['Loaded config file'];

  if (options.level && options.hudson !== false) {
    lines.push(`hudson: a run starts: level ${options.level}, ${options.asked || 600} frames, at most 1800 seconds`);
  }

  if (options.level && options.levelLine !== false) {
    lines.push(`level: avp_rifs/${options.level}.rif is 584312 bytes, MD5 896bf46cd67a7c2a68f99ae5824c43ea`);
  }

  lines.push(...(options.extra || []));

  if (!options.noChecksums) {
    lines.push(`sim checksum: -simchecksum=${every}`);
  }

  let nudgeWritten = false;

  for (let frame = first; frame <= last && !options.noChecksums; frame += every) {
    if (options.nudge && !nudgeWritten && frame >= options.nudge.frame) {
      nudgeWritten = true;
      lines.push(options.nudge.moved === false ? `sim checksum: the control found nothing to move at frame ${options.nudge.frame} (-simnudge)` :
        `sim checksum: the control moved thing 1 of the active list 1 mm along x at frame ${options.nudge.frame} (-simnudge)`);
    }

    lines.push(sumLine(frame, options.changes || {}, undefined, options.word));

    if (options.repeat && options.repeat === frame) {
      lines.push(sumLine(frame, { positions: 1 }, undefined, options.word));   // the same frame again, with other sums
    }
  }

  lines.push('Exiting game');
  return lines;
}

// A log file, in a folder of its own named name (a run's folder as run-hudson makes them, with a run.txt that says what it was started with)
function putRun(parent, name, options, runText) {
  const folder = nodePath.join(parent, name);
  fs.mkdirSync(folder, { recursive: true });
  fs.writeFileSync(nodePath.join(folder, 'avp_log.txt'), makeLog(options).join(options.crlf ? '\r\n' : '\n') + (options.crlf ? '\r\n' : '\n'), 'latin1');

  if (runText) {
    fs.writeFileSync(nodePath.join(folder, 'run.txt'), runText.join('\n') + '\n', 'latin1');
  }

  return folder;
}

function say(result) {
  return result.out.split('\n').filter((line) => line !== '').slice(0, 12).join('\n');
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE SUM IS THE GAME'S

// Two lines as the game wrote them (Leadworks_coop, frames 30 and 60, run of 2026-12-03 23:59). "all" has to come out as the game made it.
const kGameLines = [
  { frame: 30, all: '8581ff6b9328ec2b', positions: '30775b21b1b530f6', health: '81805b9689598a26', behaviour: '2155fd98c254c476', random: '9ece711f592c8a49', blocks: '62' },
  { frame: 60, all: 'dc02df61fa1835cd', positions: 'b3f81251a3488b32', health: '24be46c8678f1df5', behaviour: '9705f61241f0abf6', random: 'edb9483a2ab243db', blocks: '66' }
];

for (const line of kGameLines) {
  check(`the sum of frame ${line.frame} from a log the game wrote is the game's`, simAll(line) === line.all, `${simAll(line)} against ${line.all}`);
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// TWO LOGS OF ONE LEVEL, AS FILES

{
  const folder = kit.make('files');
  const write = (name, options) => {
    const file = nodePath.join(folder, name);
    fs.writeFileSync(file, makeLog(options).join(options.crlf ? '\r\n' : '\n') + '\n', 'latin1');
    return file;
  };
  const base = { level: 'Derelict' };
  const a = write('a.txt', base);

  // the same, whichever way the lines end
  let result = kit.run('sim-compare.js', [a, write('a-crlf.txt', { ...base, crlf: true })]);
  check('the same log with Windows line ends reads SAME, exit 0', result.code === 0 && /\bSAME\b/.test(result.out) && /RESULT: SAME\./.test(result.out), say(result));
  check('20 frames compared (30 to 600)', /20 \(30-600\)/.test(result.out), say(result));

  // a change on one frame onwards, in each of the five parts in turn
  for (const part of ['positions', 'health', 'behaviour', 'random']) {
    result = kit.run('sim-compare.js', [a, write(`b-${part}.txt`, { ...base, changes: { [part]: 300 } })]);
    check(`a change in ${part} from frame 300 reads DIFFERENT at frame 300 in ${part} only`, result.code === 1 && new RegExp(`frame 300: ${part}\\s+DIFFERENT`).test(result.out), say(result));
    check(`  and 11 frames differ (300 to 600)`, /20 \(30-600\)\s+11\s/.test(result.out), say(result));
  }

  // the count of things is the fifth part
  const more = makeLog(base).map((line) => line.replace(/frame (330|360) (.*) blocks 62$/, 'frame $1 $2 blocks 63'));
  fs.writeFileSync(nodePath.join(folder, 'b-blocks.txt'), more.join('\n') + '\n', 'latin1');
  result = kit.run('sim-compare.js', [a, nodePath.join(folder, 'b-blocks.txt'), '--no-self-check']);
  check('a different count of things (frames 330 and 360) reads DIFFERENT at frame 330 in blocks', result.code === 1 && /frame 330: blocks/.test(result.out) && /20 \(30-600\)\s+2\s/.test(result.out), say(result));

  // THE CONTROL
  result = kit.run('sim-compare.js', [a, write('nudged.txt', { ...base, changes: { positions: 300 }, nudge: { frame: 300 } })]);
  check('control: a nudge at frame 300 that changes the sums from 300 reads CONTROL SEEN, exit 0', result.code === 0 && /CONTROL SEEN/.test(result.out) && /RESULT: CONTROL SEEN/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('nudged.txt', { ...base, changes: { positions: 300 }, nudge: { frame: 300 } }), a]);
  check('control: the same with the nudged run as A is seen too', result.code === 0 && /CONTROL SEEN/.test(result.out) && /A moved a creature/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, write('nudge-unseen.txt', { ...base, nudge: { frame: 300 } })]);
  check('control: a nudge that changed no sum reads CONTROL NOT SEEN, exit 1, and the RESULT is not a pass', result.code === 1 && /CONTROL NOT SEEN/.test(result.out) && /RESULT: NOT PROVEN/.test(result.out) && /can't see it/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, write('nudge-early.txt', { ...base, changes: { positions: 150 }, nudge: { frame: 300 } })]);
  check('control: runs that already differ before the nudge read CONTROL MUDDLED, exit 1', result.code === 1 && /CONTROL MUDDLED/.test(result.out) && /already differed at frame 150/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, write('nudge-nothing.txt', { ...base, changes: { positions: 300 }, nudge: { frame: 300, moved: false } })]);
  check('control: a run that found nothing to move is no control (CONTROL NOT SEEN), exit 1', result.code === 1 && /CONTROL NOT SEEN/.test(result.out) && /found nothing to move/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, write('same2.txt', base), '--require-control']);
  check('--require-control with no control in the comparison fails, exit 1, and says so', result.code === 1 && /RESULT: NOT PROVEN/.test(result.out) && /--require-control asked/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, write('same3.txt', base)]);
  check('a comparison with no control says so (a clean result then has not been shown to be readable)', /controls: none in this comparison/.test(result.out), say(result));

  // a run that stopped early is not the same
  result = kit.run('sim-compare.js', [a, write('short.txt', { ...base, last: 300 })]);
  check('a run that stopped at frame 300 reads INCOMPLETE, exit 1, with the frames it lacks counted', result.code === 1 && /INCOMPLETE/.test(result.out) && /10 frames only A has/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, write('short.txt', { ...base, last: 300 }), '--until', '300']);
  check('the same with --until 300 reads SAME, exit 0, over 10 frames', result.code === 0 && /10 \(30-300\)/.test(result.out) && /RESULT: SAME/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('short.txt', { ...base, last: 300 }), a]);
  check('a short A is the same case the other way round (frames only B has)', result.code === 1 && /10 frames only B has/.test(result.out), say(result));

  // a difference and a short run together is DIFFERENT, with the first frame
  result = kit.run('sim-compare.js', [a, write('short-and-different.txt', { ...base, last: 300, changes: { random: 90 } })]);
  check('different and short together reads DIFFERENT at the first differing frame', result.code === 1 && /frame 90: random\s+DIFFERENT/.test(result.out), say(result));

  // different steps between lines
  result = kit.run('sim-compare.js', [a, write('every10.txt', { ...base, every: 10 })]);
  check('lines every 10 frames against lines every 30 compare on the 20 frames both have, and say so', result.code === 0 && /20 \(30-600\)/.test(result.out) && /every 30 frames and B every 10/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, write('every7.txt', { ...base, every: 7, first: 7 })]);
  check('lines every 7 frames and every 30 have only frames 210 and 420 in common: those 2 are compared, and the report says how few', result.code === 0 && /2 \(210-420\)/.test(result.out) && /only the 2 frames both have were compared/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, write('every7-start.txt', { ...base, every: 7, first: 7, last: 30 })]);
  check('lines every 7 frames up to frame 30 and every 30 have no frame in common: NO-COMMON-FRAMES, exit 1, never SAME', result.code === 1 && /NO-COMMON-FRAMES/.test(result.out), say(result));

  // no checksum lines
  result = kit.run('sim-compare.js', [a, write('none.txt', { ...base, noChecksums: true })]);
  check('a log with no checksum lines reads NO-CHECKSUMS, exit 1', result.code === 1 && /NO-CHECKSUMS/.test(result.out) && /B has no checksum lines/.test(result.out), say(result));

  // a log that can't be trusted
  result = kit.run('sim-compare.js', [a, write('twice.txt', { ...base, repeat: 120 })]);
  check('a frame twice in a log with different sums reads INVALID, exit 1', result.code === 1 && /INVALID/.test(result.out) && /frame 120 is in the log twice/.test(result.out), say(result));

  const bent = makeLog(base).map((line) => line.replace(/^(sim checksum: frame 150 all )[0-9a-f]{16}/, '$10123456789abcdef'));
  fs.writeFileSync(nodePath.join(folder, 'bent.txt'), bent.join('\n') + '\n', 'latin1');
  result = kit.run('sim-compare.js', [a, nodePath.join(folder, 'bent.txt')]);
  check('a line whose "all" is not what its parts give reads INVALID, exit 1, and says which frame', result.code === 1 && /INVALID/.test(result.out) && /frame 150: "all" 0123456789abcdef/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [nodePath.join(folder, 'bent.txt'), nodePath.join(folder, 'bent.txt'), '--no-self-check']);
  check('--no-self-check lets it through, and the same log twice then reads SAME', result.code === 0 && /RESULT: SAME/.test(result.out), say(result));

  // the logs are of different levels
  result = kit.run('sim-compare.js', [a, write('other-level.txt', { level: 'Invasion' })]);
  check('two logs of different levels read INVALID and say both levels', result.code === 1 && /INVALID/.test(result.out) && /A ran Derelict and B ran Invasion/.test(result.out), say(result));

  // hostile content in a log
  const hostile = makeLog({ ...base, last: 570 });
  hostile.splice(8, 0, 'x'.repeat(70000), 'sim checksum: the control is something else', `\u00ff\u0000\u0001binary junk ${'\u00fe'.repeat(300)}`, 'sim checksums frame 31');
  fs.writeFileSync(nodePath.join(folder, 'hostile.txt'), `\xef\xbb\xbf${hostile.join('\r\n')}\r\n`, 'latin1');
  result = kit.run('sim-compare.js', [write('a570.txt', { ...base, last: 570 }), nodePath.join(folder, 'hostile.txt')]);
  check('a log with a 70,000-letter line, binary junk, other words and a byte-order mark is read: what is not a checksum line is ignored, and the sums are the same (570 is the last line of a run asked for 600)',
    result.code === 0 && /RESULT: SAME/.test(result.out) && /19 \(30-570\)/.test(result.out), say(result));

  fs.writeFileSync(nodePath.join(folder, 'cut.txt'), `${makeLog({ ...base, last: 540 }).join('\n')}\nsim checksum: frame 570 all 0123\n`, 'latin1');   // the last line is cut off
  result = kit.run('sim-compare.js', [nodePath.join(folder, 'a570.txt'), nodePath.join(folder, 'cut.txt')]);
  check('a checksum line cut off in the middle (a run that died while writing) is counted, and makes the log INVALID, exit 1; it is not dropped quietly',
    result.code === 1 && /INVALID/.test(result.out) && /1 lines start "sim checksum: frame" and are not a form this tool reads/.test(result.out) && /frame 570 all 0123/.test(result.out), say(result));

  // the same line rewritten in another form in BOTH copies (frame 300)
  const other = (log) => makeLog(log).map((line) => line.replace(/^sim checksum: frame 300 all [0-9a-f]{16} positions ([0-9a-f]{16}) .*$/, 'sim checksum: frame 300 hash=$1 (a form nobody wrote)'));
  fs.writeFileSync(nodePath.join(folder, 'form-a.txt'), other(base).join('\n') + '\n', 'latin1');
  fs.writeFileSync(nodePath.join(folder, 'form-b.txt'), other(base).join('\n') + '\n', 'latin1');
  result = kit.run('sim-compare.js', [nodePath.join(folder, 'form-a.txt'), nodePath.join(folder, 'form-b.txt')]);
  check('frame 300 written in a form no one knows, in both logs alike: INVALID, exit 1, never SAME over 18 frames', result.code === 1 && /INVALID/.test(result.out) && !/RESULT: SAME/.test(result.out) && /A: 1 lines start/.test(result.out), say(result));

  const junk = Buffer.alloc(3 * 1024 * 1024, 0x61);
  fs.writeFileSync(nodePath.join(folder, 'junk.txt'), junk);
  result = kit.run('sim-compare.js', [a, nodePath.join(folder, 'junk.txt')]);
  check('3 MB of letters with no line end is read without trouble and has no checksums', result.code === 1 && /NO-CHECKSUMS/.test(result.out), say(result));

  // a log is what it says it is
  fs.writeFileSync(nodePath.join(folder, 'picture.png'), 'not a log');
  result = kit.run('sim-compare.js', [a, nodePath.join(folder, 'picture.png')]);
  check('a .png is refused as a log, exit 2', result.code === 2 && /a log is a \.txt or \.log file/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, nodePath.join(folder, 'not-there.txt')]);
  check('a file that is not there is refused, exit 2', result.code === 2 && /not found/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [a, folder]);
  check('a file against a folder is refused, exit 2', result.code === 2 && /two log files, or two folders/.test(result.out), say(result));

  // --out
  const outPath = nodePath.join(folder, 'out');
  result = kit.run('sim-compare.js', [a, write('b-out.txt', { ...base, changes: { health: 210 } }), '--out', outPath]);
  let report = null;

  try {
    report = JSON.parse(fs.readFileSync(nodePath.join(outPath, 'sim-compare-report.json'), 'latin1'));
  } catch (error) {
    report = null;
  }

  check('--out writes the report as text and as JSON, and the JSON has the first frame', report !== null && report.rows[0].first === 210 && report.rows[0].status === 'DIFFERENT' &&
    fs.readFileSync(nodePath.join(outPath, 'sim-compare-report.txt'), 'latin1').includes('RESULT: NOT THE SAME'), say(result));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// HOW LONG A RUN IS, AND THE TWO FORMS OF THE LINE

{
  const folder = kit.make('length');
  const write = (name, options) => {
    const file = nodePath.join(folder, name);
    fs.writeFileSync(file, makeLog(options).join('\n') + '\n', 'latin1');
    return file;
  };
  const base = { level: 'Derelict' };

  // both runs stopped at the same frame before the end of what they were asked for
  let result = kit.run('sim-compare.js', [write('s1.txt', { ...base, last: 150 }), write('s2.txt', { ...base, last: 150 })]);
  check('both runs stopped alike at frame 150 of 600 asked: INCOMPLETE, exit 1, and it says where a whole run ends (570)',
    result.code === 1 && /INCOMPLETE/.test(result.out) && /A stopped at frame 150 of the 600 asked: a run that ran to its end has a line at frame 570/.test(result.out) && /B stopped at frame 150/.test(result.out) && !/RESULT: SAME/.test(result.out), say(result));

  // a whole run: 600 asked, a line every 30 frames, the last at 570
  result = kit.run('sim-compare.js', [write('w1.txt', { ...base, last: 570 }), write('w2.txt', { ...base, last: 570 })]);
  check('two whole runs (600 asked, the last line at 570) read SAME, exit 0', result.code === 0 && /19 \(30-570\)/.test(result.out) && /RESULT: SAME/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('w1.txt', { ...base, last: 540 }), write('w2.txt', { ...base, last: 540 })]);
  check('two runs that both ended at 540, one line short of a whole run, read INCOMPLETE, exit 1', result.code === 1 && /INCOMPLETE/.test(result.out) && /A stopped at frame 540 of the 600 asked/.test(result.out), say(result));

  // a line every frame: 390 asked ends at 389
  const every1 = { level: 'sulaco_a', every: 1, first: 1, asked: 390 };
  result = kit.run('sim-compare.js', [write('e1.txt', { ...every1, last: 389 }), write('e2.txt', { ...every1, last: 389 })]);
  check('390 asked with a line every frame: both ending at 389 read SAME', result.code === 0 && /389 \(1-389\)/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('e1.txt', { ...every1, last: 388 }), write('e2.txt', { ...every1, last: 388 })]);
  check('390 asked with a line every frame: both ending at 388 read INCOMPLETE and say 389', result.code === 1 && /INCOMPLETE/.test(result.out) && /has a line at frame 389/.test(result.out), say(result));

  // with --until, what is asked of the run is up to that frame
  result = kit.run('sim-compare.js', [write('u1.txt', { ...base, last: 300 }), write('u2.txt', { ...base, last: 300 }), '--until', '300']);
  check('--until 300 on two runs that both end at 300 reads SAME (the whole of what was asked up to 300)', result.code === 0 && /10 \(30-300\)/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('u1.txt', { ...base, last: 240 }), write('u2.txt', { ...base, last: 240 }), '--until', '300']);
  check('--until 300 on two runs that both end at 240 reads INCOMPLETE', result.code === 1 && /INCOMPLETE/.test(result.out), say(result));

  // logs that don't say how many frames were asked
  const unasked = { level: 'Derelict', hudson: false };
  result = kit.run('sim-compare.js', [write('n1.txt', { ...unasked, last: 570 }), write('n2.txt', { ...unasked, last: 570 })]);
  check('logs with no "hudson: a run starts" line: SAME for the level, but the RESULT says the length is not checked and is not a pass, exit 1',
    result.code === 1 && /RESULT: NOT PROVEN/.test(result.out) && /nothing says how many frames their runs were asked for/.test(result.out) && /--asked N says/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('n1.txt', { ...unasked, last: 570 }), write('n2.txt', { ...unasked, last: 570 }), '--asked', '600']);
  check('the same with --asked 600 reads SAME, exit 0', result.code === 0 && /RESULT: SAME/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('n1.txt', { ...unasked, last: 150 }), write('n2.txt', { ...unasked, last: 150 }), '--asked', '600']);
  check('and two logs with no hudson line that both stopped at 150 read INCOMPLETE with --asked 600', result.code === 1 && /INCOMPLETE/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('n1.txt', { ...base, last: 570 }), write('n3.txt', { ...unasked, last: 570 })]);
  check('one log with the hudson line is enough: the other is held to the same number asked', result.code === 0 && /RESULT: SAME/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('n1.txt', { ...base, last: 570 }), write('n3.txt', { ...unasked, last: 300 })]);
  check('...and one that stopped at 300 of those 600 is INCOMPLETE', result.code === 1 && /INCOMPLETE/.test(result.out) && /B stopped at frame 300 of the 600 asked/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [write('n1.txt', base), write('n2.txt', base), '--asked', '0']);
  check('--asked 0 is refused, exit 2', result.code === 2, say(result));

  // THE TWO FORMS OF THE LINE
  const old = write('old-form.txt', { level: 'Derelict', last: 570 });
  const forNew = (name, options) => write(name, { last: 570, ...options });
  result = kit.run('sim-compare.js', [old, forNew('new-form.txt', { level: 'Derelict', word: 'derelict' })]);
  check('the old form and the new form (a level word on every line) of the same run read SAME, whatever the capitals of the word', result.code === 0 && /RESULT: SAME/.test(result.out) && /19 \(30-570\)/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [old, forNew('new-differs.txt', { level: 'Derelict', word: 'Derelict', changes: { random: 330 } })]);
  check('a difference between the old form and the new form is found as before (frame 330, random)', result.code === 1 && /frame 330: random\s+DIFFERENT/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [old, forNew('new-wrong-level.txt', { level: 'Derelict', word: 'invasion' })]);
  check('a level word that disagrees with the hudson line reads INVALID and says both', result.code === 1 && /INVALID/.test(result.out) && /say level invasion, but its "hudson: a run starts" line says level Derelict/.test(result.out), say(result));

  const twoWords = makeLog({ level: 'Derelict', last: 570, word: 'derelict', hudson: false }).map((line) => line.replace(/^sim checksum: frame 90 level derelict/, 'sim checksum: frame 90 level vaults'));
  fs.writeFileSync(nodePath.join(folder, 'two-words.txt'), twoWords.join('\n') + '\n', 'latin1');
  result = kit.run('sim-compare.js', [old, nodePath.join(folder, 'two-words.txt'), '--asked', '600']);
  check('checksum lines that name two levels in one log read INVALID', result.code === 1 && /INVALID/.test(result.out) && /name more than one level: derelict, vaults/.test(result.out), say(result));

  // a folder of new-form logs with no hudson line: the level comes from the word
  const runsNew = kit.make('words-new');
  const runsOld = kit.make('words-old');
  putRun(runsNew, '2026-12-15-100001', { level: 'Genshd1', word: 'genshd1', hudson: false, levelLine: false, last: 570 });
  putRun(runsOld, '2026-12-03-100001', { level: 'genshd1', last: 570 });
  result = kit.run('sim-compare.js', [runsOld, runsNew, '--asked', '600']);
  check('a folder of new-form logs with no level line is lined up by the level word', result.code === 0 && /genshd1\s+19 \(30-570\)\s+0\s+-\s+SAME/i.test(result.out), say(result));

  // --asked on two folders of runs whose logs don't say how many frames were asked
  const bare = (name, last) => {
    const folderOfRuns = kit.make(name);
    putRun(folderOfRuns, '2026-12-03-600001', { level: 'derelict', hudson: false, last });
    return folderOfRuns;
  };
  result = kit.run('sim-compare.js', [bare('bare-a', 570), bare('bare-b', 570)]);
  check('two folders of logs with no frames-asked line and no --asked: NOT PROVEN, exit 1', result.code === 1 && /RESULT: NOT PROVEN/.test(result.out), say(result));
  result = kit.run('sim-compare.js', [bare('bare-c', 150), bare('bare-d', 150), '--asked', '600']);
  check('...and with --asked 600 two runs that both stopped at 150 read INCOMPLETE, in the folder comparison too', result.code === 1 && /INCOMPLETE/.test(result.out) && /B stopped at frame 150 of the 600 asked/.test(result.out), say(result));
  result = kit.run('sim-compare.js', [bare('bare-e', 570), bare('bare-f', 570), '--asked', '600']);
  check('...and two whole runs read SAME with --asked 600, exit 0', result.code === 0 && /RESULT: SAME/.test(result.out), say(result));

  // a line the game wrote, in the new form (a run of 2026-12-15), and its level word
  const gameLine = 'sim checksum: frame 30 level genshd1 all 7dac90f994820019 positions f6753733aa5f842d health af56ff88d595f360 behaviour 4e0fe4f684b6e435 random cf4bfc836268e030 blocks 364';
  fs.writeFileSync(nodePath.join(folder, 'game-line.log'), `${gameLine}\n`, 'latin1');
  const parsed = require('../../tools/compare/sim-compare.js').parseLog(nodePath.join(folder, 'game-line.log'), true);
  check('a checksum line the game wrote in the new form reads as one: its "all" is right, its level is genshd1', parsed.problems.length === 0 && parsed.frames.get(30).all === '7dac90f994820019' && parsed.level === 'genshd1', JSON.stringify(parsed.problems));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// THE CONTROL IS SEEN WHERE IT WAS MADE

{
  const folder = kit.make('control-frame');
  const write = (name, options) => {
    const file = nodePath.join(folder, name);
    fs.writeFileSync(file, makeLog(options).join('\n') + '\n', 'latin1');
    return file;
  };
  const base = { level: 'Derelict', last: 570 };
  const plain = write('plain.txt', base);

  // the nudged run is the plain run with every sum from frame 300 changed, except that frame 300's own line is the plain run's
  const nudgedLines = makeLog({ ...base, changes: { positions: 300 }, nudge: { frame: 300 } });
  const plainLines = makeLog(base);
  const at = (lines, frame) => lines.findIndex((line) => line.startsWith(`sim checksum: frame ${frame} `));
  nudgedLines[at(nudgedLines, 300)] = plainLines[at(plainLines, 300)];
  fs.writeFileSync(nodePath.join(folder, 'late.txt'), nudgedLines.join('\n') + '\n', 'latin1');

  let result = kit.run('sim-compare.js', [plain, nodePath.join(folder, 'late.txt')]);
  check('control: a nudge at frame 300 whose difference only begins at frame 330 reads CONTROL NOT SEEN, exit 1 (the game nudges before it writes the frame\'s sum)',
    result.code === 1 && /CONTROL NOT SEEN/.test(result.out) && /first difference has to be at frame 300, and it is at frame 330/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [plain, write('exact.txt', { ...base, changes: { positions: 300 }, nudge: { frame: 300 } })]);
  check('control: the same nudge with the difference at frame 300 reads CONTROL SEEN', result.code === 0 && /CONTROL SEEN/.test(result.out), say(result));

  // a nudge at a frame no line is written for: the first line at or after it
  result = kit.run('sim-compare.js', [plain, write('off-grid.txt', { ...base, changes: { positions: 330 }, nudge: { frame: 310 } })]);
  check('control: a nudge at frame 310 (no line there) is seen at the first line after it, 330', result.code === 0 && /CONTROL SEEN/.test(result.out) && /first difference is at frame 330/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [plain, write('off-grid-late.txt', { ...base, changes: { positions: 360 }, nudge: { frame: 310 } })]);
  check('control: a nudge at frame 310 whose difference begins at 360, not 330, is NOT SEEN', result.code === 1 && /CONTROL NOT SEEN/.test(result.out) && /has to be at frame 330, and it is at frame 360/.test(result.out), say(result));

  // the nudge moves a position, so the first difference has to include positions
  result = kit.run('sim-compare.js', [plain, write('health-only.txt', { ...base, changes: { health: 300 }, nudge: { frame: 300 } })]);
  check('control: a first difference at the right frame that is in health and not in positions is NOT SEEN', result.code === 1 && /CONTROL NOT SEEN/.test(result.out) && /in health and not in positions/.test(result.out), say(result));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// LINKS AND A READ THAT FAILS

{
  const runs = kit.make('links');
  const real = putRun(runs, '2026-12-03-500001', { level: 'Derelict', last: 570 });
  const linked = nodePath.join(runs, '2026-12-03-500002');
  let made = true;

  fs.mkdirSync(linked);

  try {
    fs.symlinkSync(nodePath.join(real, 'avp_log.txt'), nodePath.join(linked, 'avp_log.txt'));
  } catch (error) {
    made = false;   // some machines don't let a program make links: the checks below need one
  }

  if (made) {
    const result = kit.run('sim-compare.js', [runs, runs]);
    check('a run folder whose avp_log.txt is a link is not read, and the report says so', /2026-12-03-500002: avp_log.txt is a link, so it wasn't read/.test(result.out) && /derelict\s+19 \(30-570\)/i.test(result.out), say(result));

    const named = kit.run('sim-compare.js', [nodePath.join(linked, 'avp_log.txt'), nodePath.join(real, 'avp_log.txt')]);
    check('a link named as a log is refused, exit 2', named.code === 2 && /is a link/.test(named.out), say(named));
  }

  // a link as the avp_log.txt of a run folder: said in the report (the lstat of that one file is made to say it is a link)
  const lstatSync = fs.lstatSync;
  const toolForLinks = require('../../tools/compare/sim-compare.js');
  const linkedLog = nodePath.join(real, 'avp_log.txt');
  let side = null;

  fs.lstatSync = (file, ...rest) => {
    const found = lstatSync(file, ...rest);
    return file === linkedLog ? { isSymbolicLink: () => true, isFile: () => true, isDirectory: () => false, size: found.size, mtimeMs: found.mtimeMs } : found;
  };

  try {
    side = toolForLinks.readSide(runs, { has: { a: [], b: [] }, lacks: { a: [], b: [] }, selfCheck: true }, 'a');
  } finally {
    fs.lstatSync = lstatSync;
  }

  check('a run folder whose avp_log.txt is a link is not read, and the report says so (made by a stand-in for the link)', side.left.some((text) => /2026-12-03-500001: avp_log\.txt is a link, so it wasn't read/.test(text)) && side.runs.every((run) => run.name !== '2026-12-03-500001'), JSON.stringify(side.left));

  // a read that fails in one log of a folder: that log is left out and said, the others are compared (exit 1: its level is only on one side)
  const two = kit.make('read-fails');
  putRun(two, '2026-12-03-700001', { level: 'Derelict', last: 570 });
  putRun(two, '2026-12-03-700002', { level: 'Invasion', last: 570 });
  const readsBefore = fs.readSync;
  let calls = 0;
  const saidFails = [];
  let codeFails = null;

  fs.readSync = (...args) => {
    calls++;

    if (calls === 3) {   // the first log is read in two calls (its text, then its end); the third call is the second log's first
      const error = new Error('input/output error');
      error.code = 'EIO';
      throw error;
    }

    return readsBefore(...args);
  };

  try {
    codeFails = toolForLinks.main([two, two, '--pick', 'newest'], (line) => saidFails.push(line));
  } finally {
    fs.readSync = readsBefore;
  }

  check('a read that fails in one log of a folder: that log is said as not read (the read failed), the other level is still compared, and the exit code is 1, not a stack',
    codeFails === 1 && saidFails.join('\n').includes('the read failed at byte 0 (EIO)') && /derelict\s+19 \(30-570\)/i.test(saidFails.join('\n')), saidFails.join('\n'));

  // a read that fails part-way (a disk or share that went away): exit 2 and words, never a stack and never 0
  const tool = require('../../tools/compare/sim-compare.js');
  const log = nodePath.join(real, 'avp_log.txt');
  const readSync = fs.readSync;
  const said = [];
  let code = null;

  fs.readSync = () => {
    const error = new Error('input/output error');
    error.code = 'EIO';
    throw error;
  };

  try {
    code = tool.main([log, log], (line) => said.push(line));
  } finally {
    fs.readSync = readSync;
  }

  check('a read that fails part-way (EIO) is exit 2 with words, not a stack', code === 2 && said.join('\n').includes('EIO') && !/\n\s+at /.test(said.join('\n')), said.join('\n'));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// TWO FOLDERS OF RUNS

{
  const sideA = kit.make('runs-a');
  const sideB = kit.make('runs-b');
  const levelsFile = nodePath.join(kit.folder, 'levels.txt');

  putRun(sideA, '2026-12-03-100001', { level: 'derelict' });
  putRun(sideA, '2026-12-03-100002', { level: 'Invasion' });
  putRun(sideA, '2026-12-03-100003', { level: 'genshd1' });
  putRun(sideB, '2026-12-03-200001', { level: 'Derelict' });
  putRun(sideB, '2026-12-03-200002', { level: 'invasion', changes: { behaviour: 60 } });
  fs.writeFileSync(levelsFile, '# the levels asked for\nderelict\ninvasion\ngenshd1\nvaults\n', 'latin1');

  let result = kit.run('sim-compare.js', [sideA, sideB, '--levels-file', levelsFile]);
  check('folders are lined up by level, whatever the capitals: derelict SAME', /derelict\s+20 \(30-600\)\s+0\s+-\s+SAME/.test(result.out), say(result));
  check('  invasion DIFFERENT at frame 60 in behaviour', /Invasion\s+20 \(30-600\)\s+19\s+frame 60: behaviour\s+DIFFERENT/.test(result.out), say(result));
  check('  genshd1 only in A', /genshd1\s+-\s+-\s+-\s+ONLY-IN-A/.test(result.out), say(result));
  check('  vaults (asked for in the levels file, in neither) MISSING', /vaults\s+-\s+-\s+-\s+MISSING/.test(result.out), say(result));
  check('  the totals count one of each and the exit code is 1', /levels: 4 compared, SAME 1, DIFFERENT 1, INCOMPLETE 0, ONLY-IN-A 1, ONLY-IN-B 0, MISSING 1/.test(result.out) && result.code === 1, say(result));
  check('  and the RESULT names the earliest difference', /RESULT: NOT THE SAME\. 3 of 4 levels are not SAME; the earliest difference is Invasion at frame 60/.test(result.out), say(result));

  // two runs of one level on a side
  putRun(sideB, '2026-12-03-200003', { level: 'derelict', changes: { random: 570 } });
  result = kit.run('sim-compare.js', [sideA, sideB]);
  check('two runs of a level on one side read AMBIGUOUS, with their names, and are not guessed between', /derelict\s+-\s+-\s+-\s+AMBIGUOUS/.test(result.out) && /B has 2 \(2026-12-03-200001, 2026-12-03-200003\)/.test(result.out), say(result));

  const older = nodePath.join(sideB, '2026-12-03-200001', 'avp_log.txt');
  const newer = nodePath.join(sideB, '2026-12-03-200003', 'avp_log.txt');
  fs.utimesSync(older, new Date(2026, 11, 3, 20, 0, 1), new Date(2026, 11, 3, 20, 0, 1));
  fs.utimesSync(newer, new Date(2026, 11, 3, 20, 0, 3), new Date(2026, 11, 3, 20, 0, 3));
  result = kit.run('sim-compare.js', [sideA, sideB, '--pick', 'newest']);
  check('--pick newest takes the newest run of a level (the one that differs from frame 570: 2 frames)', /derelict\s+20 \(30-600\)\s+2\s+frame 570: random\s+DIFFERENT/.test(result.out), say(result));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// ONE FOLDER AS BOTH SIDES, CHOSEN BY WHAT THE RUN WAS STARTED WITH; AND A FLAT FOLDER OF *.log FILES (A LINUX SET)

{
  const runs = kit.make('runs-one-folder');
  const flat = kit.make('flat-logs');
  const started = (exe, words) => [`exe=${exe}`, `arguments=-dev -statusoff ${words} -hudson level=x frames=600`, 'exit=0'];

  putRun(runs, '2026-12-03-300001', { level: 'Derelict' }, started('AvPx-e2b7fbd1.exe', '-renderheadless -simchecksum=30'));
  putRun(runs, '2026-12-03-300002', { level: 'Derelict', changes: { positions: 90 } }, started('AvPx-e2b7fbd1.exe', '-simchecksum=30'));
  putRun(runs, '2026-12-03-300003', { level: 'Derelict' }, started('AvPx-other.exe', '-simchecksum=30'));

  let result = kit.run('sim-compare.js', [runs, runs, '--a-has', '-renderheadless', '--b-lacks', '-renderheadless', '--has', 'e2b7fbd1']);
  check('one folder as both sides, A the runs with -renderheadless and B those without, of one exe: DIFFERENT at frame 90', result.code === 1 && /frame 90: positions\s+DIFFERENT/.test(result.out), say(result));
  check('  the run of the other exe was left out and said so', /2026-12-03-300003: left out by --has\/--lacks/.test(result.out), say(result));

  result = kit.run('sim-compare.js', [runs, runs]);
  check('the same folder as both sides with three runs of one level is AMBIGUOUS', /AMBIGUOUS/.test(result.out), say(result));

  // a flat folder of *.log files, the way a Linux set may be kept: no run folders, no hudson line, the level only in the "level:" line
  fs.writeFileSync(nodePath.join(flat, 'derelict-linux.log'), makeLog({ level: 'derelict', hudson: false }).join('\n') + '\n', 'latin1');
  fs.writeFileSync(nodePath.join(flat, 'notes.txt'), 'not a log of the set\n', 'latin1');

  const windows = kit.make('windows-set');
  putRun(windows, '2026-12-03-400001', { level: 'Derelict' });
  result = kit.run('sim-compare.js', [windows, flat]);
  check('a folder of run folders against a flat folder of .log files lines up by level (from the "level:" line) and reads SAME', result.code === 0 && /derelict\s+20 \(30-600\)\s+0\s+-\s+SAME/i.test(result.out), say(result));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// PATHS: BOTH KINDS, FROM EITHER SIDE

{
  const win = require('path').win32;
  const posix = require('path').posix;
  const accepted = [
    [win, 'C:\\Users\\Someone\\AvP-builds-excluded\\headless-game\\runs\\2026-12-03-043223', 'C:\\Users\\Someone\\AvP-builds-excluded\\headless-game\\runs\\2026-12-03-043223'],
    [win, '\\\\wsl.localhost\\Ubuntu\\home\\someone\\runs', '\\\\wsl.localhost\\Ubuntu\\home\\someone\\runs'],
    [win, '\\\\wsl$\\Ubuntu-24.04\\home\\someone\\runs\\a (1)', '\\\\wsl$\\Ubuntu-24.04\\home\\someone\\runs\\a (1)'],
    [win, 'C:/Users/Someone/My Games/pictures', 'C:\\Users\\Someone\\My Games\\pictures'],
    [win, 'C:\\a\\b\\..\\c', 'C:\\a\\c'],
    [posix, '/mnt/c/Users/Someone/AvP-builds-excluded/runs', '/mnt/c/Users/Someone/AvP-builds-excluded/runs'],
    [posix, '/home/someone/avp-runs/2026-12-03-043223', '/home/someone/avp-runs/2026-12-03-043223'],
    [posix, '/a/b/../c', '/a/c']
  ];

  for (const [lib, given, wanted] of accepted) {
    let got = null;

    try {
      got = common.checkedPath(given, lib);
    } catch (error) {
      got = error.message;
    }

    check(`path accepted: ${given}`, got === wanted, got);
  }

  const refused = [
    [win, 'C:\\x\\a:stream'], [win, 'C:\\x\\con'], [win, 'C:\\x\\NUL.txt'], [win, 'C:\\x\\foo '], [win, 'C:\\x\\foo.'], [win, '\\\\?\\C:\\x'], [win, '\\\\.\\PhysicalDrive0'],
    [win, 'C:\\'], [win, 'C:\\a\\..\\..'], [win, 'C:\\x\\a*b'], [win, 'C:\\x\\a"b'], [win, 'C:\\x\\a|b'], [win, 'C:\\x\\a<b'], [win, '\\\\server\\share'],
    [posix, '/'], [posix, '/x/a;b'], [posix, '/x/a b`id`'], [posix, '/x/a;rm'], [posix, '/x/a\nb'], [posix, '/x/\u0000'], [posix, ''], [posix, 'x'.repeat(1025)], [posix, '/x/' + 'y'.repeat(201)]
  ];

  for (const [lib, given] of refused) {
    let said = null;

    try {
      common.checkedPath(given, lib);
    } catch (error) {
      said = error instanceof common.Refused ? error.message : `not a Refused: ${error.message}`;
    }

    check(`path refused: ${JSON.stringify(given.length > 40 ? `${given.slice(0, 20)}... (${given.length} letters)` : given)}`, said !== null && !said.startsWith('not a Refused'), said);
  }

  const noBlank = kit.run('sim-compare.js', ['', 'x']);
  check('an empty path on the command line is refused, exit 2', noBlank.code === 2, say(noBlank));

  const stream = kit.run('sim-compare.js', [nodePath.join(kit.folder, 'a.txt:evil'), nodePath.join(kit.folder, 'b.txt')]);
  check('a name with a colon in it (a Windows stream) is refused, exit 2', stream.code === 2 && /isn't a name this tool reads|isn't a drive/.test(stream.out), say(stream));

  for (const [label, args] of [['an unknown word', ['--nope']], ['one side only', ['x.txt']], ['--until with no number', ['a', 'b', '--until', 'many']], ['--pick with a wrong word', ['a', 'b', '--pick', 'last']]]) {
    const done = kit.run('sim-compare.js', args);
    check(`${label} is refused, exit 2, with the usage`, done.code === 2 && /usage:|sim-compare:/.test(done.out), say(done));
  }
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// A LONG RUN

{
  const folder = kit.make('long');
  const lines = (change) => {
    const out = ['hudson: a run starts: level Long, 200000 frames, at most 1800 seconds', 'sim checksum: -simchecksum=1'];

    for (let frame = 1; frame <= 200000; frame++) {
      out.push(`sim checksum: frame ${frame} all 00000000000000aa positions ${hex(0, frame, change && frame >= change ? 1 : 0)} health 0000000000000001 behaviour 0000000000000002 random 0000000000000003 blocks 5`);
    }

    return out.join('\n') + '\n';
  };

  fs.writeFileSync(nodePath.join(folder, 'a.log'), lines(0), 'latin1');
  fs.writeFileSync(nodePath.join(folder, 'b.log'), lines(150000), 'latin1');
  const result = kit.run('sim-compare.js', [nodePath.join(folder, 'a.log'), nodePath.join(folder, 'b.log'), '--no-self-check']);
  check('a log of 200,000 checksum lines is compared (the first difference is at frame 150000, with 50001 frames differing)', result.code === 1 && /200000 \(1-200000\)\s+50001\s+frame 150000: positions/.test(result.out), say(result));
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// READING LINES

{
  const folder = kit.make('lines');
  const file = nodePath.join(folder, 'x.txt');
  const read = (limit) => {
    const lines = [];
    common.readLines(file, (line) => lines.push(line), limit);
    return lines;
  };

  fs.writeFileSync(file, 'one\r\ntwo\nthree\r\n\r\nlast no end', 'latin1');
  check('readLines: line ends of both kinds, an empty line, and a last line with no end', JSON.stringify(read()) === JSON.stringify(['one', 'two', 'three', '', 'last no end']), JSON.stringify(read()));

  fs.writeFileSync(file, `before\n${'z'.repeat(2 * 1024 * 1024 + 5)}\nafter\n`, 'latin1');
  check('readLines: a line of 2 MB is dropped whole, the lines before and after it are kept', JSON.stringify(read()) === JSON.stringify(['before', 'after']), JSON.stringify(read()).slice(0, 80));

  fs.writeFileSync(file, `before\n${'z'.repeat(70000)}\nafter\n`, 'latin1');
  check('readLines: a line of 70,000 letters inside one block is dropped too, never handed on', JSON.stringify(read()) === JSON.stringify(['before', 'after']), JSON.stringify(read()).slice(0, 80));

  fs.writeFileSync(file, 'abcdefghijklmnop', 'latin1');
  let said = null;

  try {
    read(10);
  } catch (error) {
    said = error.message;
  }

  check('readLines: a file over the limit is refused', said !== null && /isn't read/.test(said), said);
}

kit.finish();
