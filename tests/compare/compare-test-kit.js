// compare-test-kit.js: what sim-compare-test.js and picture-compare-test.js share. Written 2026-12-15 for the AvP port.
//
// A check is one line: a name, and whether it held. At the end the test says how many held and how many didn't, in the words the game's own
// unit tests use ("N ok, M failed"), and exits 1 if any didn't. The tests make every log and picture they need in a folder of their own
// under the machine's temporary folder, run the tools the way a person would (as programs, reading their exit code and their words), and
// remove the folder at the end. They read nothing of ours: no run folders, no private paths.
'use strict';
const fs = require('fs');
const os = require('os');
const nodePath = require('path');
const { spawnSync } = require('child_process');

const toolsFolder = nodePath.resolve(__dirname, '..', '..', 'tools', 'compare');

function makeKit(testName) {
  const kit = { passed: 0, failed: 0, folder: fs.mkdtempSync(nodePath.join(os.tmpdir(), 'compare-test-')), counter: 0 };

  // A check: name, whether it held, and what to show if it didn't
  kit.check = (name, held, detail) => {
    if (held) {
      kit.passed++;
    } else {
      kit.failed++;
      console.log(`FAILED: ${name}${detail === undefined ? '' : `\n${String(detail).split('\n').map((line) => `    ${line}`).join('\n')}`}`);
    }
  };

  // A new empty folder in the test's folder
  kit.make = (name) => {
    kit.counter++;
    const folder = nodePath.join(kit.folder, `${name}-${kit.counter}`);
    fs.mkdirSync(folder, { recursive: true });
    return folder;
  };

  // Runs one of the tools as a program. Gives { code, out } where out is everything it said.
  kit.run = (script, args) => {
    const done = spawnSync(process.execPath, [nodePath.join(toolsFolder, script), ...args], { encoding: 'latin1', timeout: 120000 });
    return { code: done.status, out: `${done.stdout || ''}${done.stderr || ''}` };
  };

  // The end: the result line, the folder removed (only the one made here), and the exit code
  kit.finish = () => {
    if (nodePath.basename(kit.folder).startsWith('compare-test-') && nodePath.dirname(kit.folder) === nodePath.resolve(os.tmpdir())) {
      fs.rmSync(kit.folder, { recursive: true, force: true });
    }

    console.log(`${testName}: ${kit.passed} ok, ${kit.failed} failed`);
    process.exitCode = kit.failed ? 1 : 0;
  };

  return kit;
}

module.exports = { makeKit, toolsFolder };
