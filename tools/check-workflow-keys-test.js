// check-workflow-keys-test.js: the test of tools/check-workflow-keys.js, on made-up workflows in a folder of its own that this makes and deletes. Written 2026-12-21 for the AvP port.
// Run from the repository's root: node tools/check-workflow-keys-test.js. It answers 0 when every check passed.
'use strict';
const fs = require('fs');
const os = require('os');
const path = require('path');
const { spawnSync } = require('child_process');

const script = path.join(__dirname, 'check-workflow-keys.js');
let failed = 0;
function check(good, what) {
	console.log('  ' + (good ? 'ok' : 'FAILED') + '  ' + what);
	if (!good) failed++;
}

function run(workflows) {
	const root = fs.mkdtempSync(path.join(os.tmpdir(), 'check-workflow-keys-test-'));
	try {
		fs.mkdirSync(path.join(root, '.github', 'workflows'), { recursive: true });
		for (const [n, t] of Object.entries(workflows)) fs.writeFileSync(path.join(root, '.github', 'workflows', n), t);
		const r = spawnSync(process.execPath, [script], { cwd: root, encoding: 'utf8' });
		return { status: r.status, said: (r.stdout || '') + (r.stderr || '') };
	} finally {
		fs.rmSync(root, { recursive: true, force: true });
	}
}

const good = ['name: Build', 'on:', '  push:', '    branches: [main]', 'permissions:', '  contents: read', 'env:', '  A: one', '  B: two', 'jobs:', '  build:', '    runs-on: x', '    env:', '      A: inside',
	'    steps:', '      - name: First', '        env:', '          A: one', '        run: |', '          env:', '          echo hello', '      - name: Second', '        env:', '          A: two', '        run: echo'].join('\n');

let r = run({ 'build.yml': good });
check(r.status === 0, 'the control: one env at the top, the same key names inside jobs and steps and in a script, pass. It said: ' + r.said.trim());

const refusals = [
	{ what: 'two env: blocks at the top of a workflow (the file GitHub refused)', text: good.replace('jobs:', 'env:\n  C: three\njobs:'), says: 'has the key "env" again' },
	{ what: 'two permissions: at the top', text: good.replace('jobs:', 'permissions:\n  contents: read\njobs:'), says: 'has the key "permissions" again' },
	{ what: 'a key twice in a job', text: good.replace('    runs-on: x', '    runs-on: x\n    runs-on: y'), says: 'has the key "runs-on" again' },
	{ what: 'a key twice in a step', text: good.replace('        env:\n          A: one', '        env:\n          A: one\n        env:\n          B: two'), says: 'has the key "env" again' },
	{ what: 'a variable twice in one env', text: good.replace('  A: one\n  B: two', '  A: one\n  B: two\n  A: three'), says: 'has the key "A" again' },
	{ what: 'a key twice in the first item of a list, written on the dash line', text: good.replace('      - name: First', '      - name: First\n        name: Again'), says: 'has the key "name" again' },
];
for (const c of refusals) {
	r = run({ 'build.yml': c.text });
	check(r.status === 1 && r.said.includes(c.says), `${c.what} is refused (it said: ${r.said.trim().split('\n')[0].slice(0, 110)})`);
}

r = run({ 'build.yml': good.replace('          echo hello', '          echo hello\n          env:\n          env:') });
check(r.status === 0, 'and the lines of a script (run: |) are not read as keys. It said: ' + r.said.trim());

r = run({});
check(r.status === 1 && r.said.includes('there are no workflows'), 'and no workflows at all is refused');

console.log(failed ? 'SOME CHECKS FAILED' : 'All checks passed');
process.exit(failed ? 1 : 0);
