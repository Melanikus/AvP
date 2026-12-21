// check-workflow-keys.js: NO KEY TWICE IN ONE MAPPING OF A WORKFLOW. Written 2026-12-21 for the AvP port.
//
// WHY: a workflow file with the same key twice in one mapping (two top-level "env:" blocks, two "with:" in a step, two "name:" in a job) is accepted by most YAML readers (the
// last one wins) and REFUSED by GitHub: the run says "This run likely failed because of a workflow file issue" and has no jobs, so no required check ever reports and the merge is
// refused (found 2026-12-21 in the editor repository, on a pull request that added a second top-level env: to a workflow that had one already). A check that read the file with a forgiving reader passed it.
//
// This reads every workflow and every action file of .github, line by line as they are written here (a check of our own files, not a YAML reader): the keys of each mapping are
// kept by their column, a list item "- key:" starts a mapping of its own, and the text of a block scalar (run: |) is skipped. A key seen twice in the same mapping is named with
// both line numbers.
//
// Run from the repository's root: node tools/check-workflow-keys.js. It answers 0 when no file has one, 1 (and where) when one does. Shown by tools/check-workflow-keys-test.js.
'use strict';
const fs = require('fs');
const path = require('path');

const root = process.cwd();

function filesUnder(folder) {
	if (!fs.existsSync(folder)) return [];
	const found = [];
	for (const entry of fs.readdirSync(folder, { withFileTypes: true })) {
		const full = path.join(folder, entry.name);
		if (entry.isDirectory()) found.push(...filesUnder(full));
		else if (/\.ya?ml$/i.test(entry.name)) found.push(full);
	}
	return found.sort();
}

// The duplicate keys of one file's text: [{ key, line, first }]
function duplicates(text) {
	const found = [];
	const stack = [];            // the mappings open: { column, keys: Map(key -> line) }
	let skipBelow = -1;          // inside a block scalar, every line indented deeper than this is text, not keys
	const lines = text.replace(/\r\n/g, '\n').split('\n');

	for (let i = 0; i < lines.length; i++) {
		const raw = lines[i];
		if (raw.trim() === '' || /^\s*#/.test(raw)) continue;
		const indent = /^ */.exec(raw)[0].length;
		if (skipBelow >= 0) {
			if (indent > skipBelow) continue;
			skipBelow = -1;
		}

		const m = /^( *)(- +)?("[^"]*"|'[^']*'|[^\s#:'"-][^:#]*?|-[^\s:][^:#]*?):(?:\s|$)(.*)$/.exec(raw);
		if (!m) continue;
		const column = m[1].length + (m[2] ? m[2].length : 0);
		const key = m[3].replace(/^(["'])(.*)\1$/, '$2');

		if (m[2]) {
			// a list item opens a mapping of its own, at the column of its first key
			while (stack.length && stack[stack.length - 1].column >= column) stack.pop();
			stack.push({ column, keys: new Map() });
		} else {
			while (stack.length && stack[stack.length - 1].column > column) stack.pop();
			if (!stack.length || stack[stack.length - 1].column < column) stack.push({ column, keys: new Map() });
		}

		const keys = stack[stack.length - 1].keys;
		if (keys.has(key)) found.push({ key, line: i + 1, first: keys.get(key) });
		else keys.set(key, i + 1);

		// a block scalar's text (key: | or key: >, with its signs) is skipped
		if (/^\s*[|>][+-]?[0-9]*\s*(#.*)?$/.test(m[4])) skipBelow = column;
	}
	return found;
}

if (require.main === module) {
	const files = [...filesUnder(path.join(root, '.github', 'workflows')), ...filesUnder(path.join(root, '.github', 'actions'))];
	const problems = [];
	if (files.length === 0) problems.push('there are no workflows to read in .github/workflows');
	for (const file of files) {
		const where = path.relative(root, file).split(path.sep).join('/');
		for (const d of duplicates(fs.readFileSync(file, 'utf8'))) {
			problems.push(`${where}:${d.line} has the key "${d.key}" again in the same mapping (first at line ${d.first}): GitHub refuses a workflow file that does, and runs nothing`);
		}
	}
	if (problems.length > 0) {
		for (const p of problems) console.log('REFUSED: ' + p);
		process.exit(1);
	}
	console.log(`ok: ${files.length} workflow files read; no key twice in one mapping`);
}

module.exports = { duplicates };
