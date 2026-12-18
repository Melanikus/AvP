// make-avpgl-vcxproj.js: makes projects/windows/AvPGL.vcxproj, the Windows program that draws with OpenGL, from AvP.vcxproj and cmake/avp_sources.cmake.
// Written 2026-12-15 for the AvP port (the proof of "Windows with OpenGL").
//
//   node tools/make-avpgl-vcxproj.js            writes projects/windows/AvPGL.vcxproj
//   node tools/make-avpgl-vcxproj.js --check    writes nothing; says whether the file in the repository is what this would write (exit 1 if not)
//
// WHY A SECOND PROJECT. AvP.vcxproj builds the game with Direct3D 9. The same game also builds on Linux with OpenGL, from the lists in
// cmake/avp_sources.cmake. The Windows program with OpenGL is those same lists, with the Windows files that have no Linux twin (the window, DirectInput,
// the time, the sound and film players) taken as they are. A project of its own leaves AvP.vcxproj, and the Direct3D program it makes, exactly as they
// were. It is made, not written by hand, so that it cannot fall behind: when AvP.vcxproj or the lists change, run this again (tests/cmake_sources_test.cpp
// fails until that is done).
//
// WHAT IT TAKES FROM AvP.vcxproj, line for line: every setting and every program it links, except
//   - USE_D3D9 is not defined and USE_NULL_RENDERER is (the game's pictures, buffers and shaders are named by render_null_handles.h, not Direct3D's own),
//   - d3d9.lib and d3dx9.lib are not linked, and opengl32.lib is (AvP.vcxproj links none: the Direct3D 9 program carries no OpenGL),
//   - the files of AVP_SOURCES_RENDERER_D3D are left out, and those of AVP_SOURCES_RENDERER_START and AVP_SOURCES_RENDERER_GL are put in (each in its place in
//     the alphabet),
//   - the output goes to <platform>\<configuration>GL\ (Win32\ReleaseGL\, x64\ReleaseGL\) and the program is AvPxGL.exe, so the two programs never write
//     over each other,
//   - the steps that compile Direct3D's shaders and copy the shader compiler are not in it,
//   - every group of settings that is not one of the configurations' own is not in it, with its comment: AvP.vcxproj has one, the group a build made by
//     hand asks for to play online, which tools/check-online-play.ps1 (rule O) lets only AvP.vcxproj have. So this program is never made to play online.
//     (Added 2026-12-18 for the AvP port: the group had been copied into this project, and rule O refused it.)
//
// WHAT IT READS AND WRITES, and nothing else: AvP.vcxproj and cmake/avp_sources.cmake, from the repository this file is in; it writes only its one project.
const fs = require('fs');
const path = require('path');

const repo = path.resolve(__dirname, '..');
const sourceProject = path.join(repo, 'projects', 'windows', 'AvP.vcxproj');
const listsFile = path.join(repo, 'cmake', 'avp_sources.cmake');
const outputProject = path.join(repo, 'projects', 'windows', 'AvPGL.vcxproj');

const checking = process.argv.includes('--check');
for (const argument of process.argv.slice(2)) {
	if (argument !== '--check') {
		throw new Error('the only word this takes is --check');
	}
}

// ---- the lists
function readLists() {
	const text = fs.readFileSync(listsFile, 'latin1').replace(/\r\n/g, '\n');
	const lists = {};
	const pattern = /^set\((AVP_SOURCES_[A-Z0-9_]+)\n([\s\S]*?)^\)/gm;
	let match;

	while ((match = pattern.exec(text)) !== null) {
		lists[match[1]] = match[2].split('\n').map((line) => line.trim()).filter((line) => line.length > 0);
	}

	return lists;
}

// A path of the lists as the project writes it: from projects/windows
function projectPath(listPath) {
	if (listPath.startsWith('projects/')) {
		return '..\\' + listPath.slice('projects/'.length).replace(/\//g, '\\');
	}

	return '..\\..\\' + listPath.replace(/\//g, '\\');
}

function lowerCaseOrder(a, b) {
	const x = a.toLowerCase();
	const y = b.toLowerCase();
	return x < y ? -1 : (x > y ? 1 : 0);
}

const lists = readLists();
for (const name of ['AVP_SOURCES_PORTABLE', 'AVP_SOURCES_WINDOWS_ONLY', 'AVP_SOURCES_RENDERER_D3D', 'AVP_SOURCES_RENDERER_START', 'AVP_SOURCES_RENDERER_GL']) {
	if (!lists[name] || lists[name].length === 0) {
		throw new Error('cmake/avp_sources.cmake has no list ' + name);
	}
}

// ---- the text of AvP.vcxproj, in LF while it is worked on
let text = fs.readFileSync(sourceProject, 'utf8').replace(/\r\n/g, '\n');
const hadBom = text.charCodeAt(0) === 0xFEFF;
if (hadBom) {
	text = text.slice(1);
}

function swapOnce(from, to) {
	const parts = text.split(from);
	if (parts.length !== 2) {
		throw new Error('expected exactly one of: ' + from.slice(0, 90) + ' (found ' + (parts.length - 1) + ')');
	}
	text = parts[0] + to + parts[1];
}

function swapEvery(from, to, expected) {
	const parts = text.split(from);
	if (parts.length - 1 !== expected) {
		throw new Error('expected ' + expected + ' of: ' + from.slice(0, 90) + ' (found ' + (parts.length - 1) + ')');
	}
	text = parts.join(to);
}

// the project's own name and place
swapOnce('<ProjectGuid>{4BE3644E-61B5-4F5E-ACE0-F8A0844AB003}</ProjectGuid>', '<ProjectGuid>{7C2D9A41-5B6E-4E0F-A3D8-19F4B6E0C2A7}</ProjectGuid>');
swapOnce('<RootNamespace>AvP</RootNamespace>', '<RootNamespace>AvPGL</RootNamespace>');
swapEvery('$(ProjectDir)$(Platform)\\$(Configuration)\\', '$(ProjectDir)$(Platform)\\$(Configuration)GL\\', 4);
swapOnce('<TargetName Condition="\'$(Configuration)|$(Platform)\'==\'Debug|Win32\'">debug_AvPx</TargetName>', '<TargetName Condition="\'$(Configuration)|$(Platform)\'==\'Debug|Win32\'">debug_AvPxGL</TargetName>');
// the Release settings are one group for Win32 and x64 (Condition '$(Configuration)'=='Release', since 2026-12-18)
swapOnce('<TargetName Condition="\'$(Configuration)\'==\'Release\'">AvPx</TargetName>', '<TargetName Condition="\'$(Configuration)\'==\'Release\'">AvPxGL</TargetName>');

// no Direct3D 9 in the game's own code; the names come from render_null_handles.h
swapEvery('USE_D3D9;', 'USE_NULL_RENDERER;', 2);

// no Direct3D 9 library to link
const dependencyLines = text.split('\n').filter((line) => line.includes('<AdditionalDependencies>'));
if (dependencyLines.length !== 2) {
	throw new Error('expected two AdditionalDependencies lines, found ' + dependencyLines.length);
}
swapEvery('d3d9.lib;', '', 2);
// the Direct3D 9 program carries no OpenGL (AvP.vcxproj does not link opengl32.lib), and the OpenGL program does: it takes the library in again, after shlwapi.lib
swapEvery('shlwapi.lib;', 'shlwapi.lib;opengl32.lib;', 2);
swapOnce('d3dx9d.lib;', '');
swapOnce('d3dx9.lib;', '');

// ---- the files
function removeCompileItem(path) {
	const lines = text.split('\n');
	const open = '<ClCompile Include="' + path + '"';
	const at = lines.findIndex((line) => line.trim().startsWith(open));
	if (at < 0) {
		throw new Error('AvP.vcxproj has no ClCompile ' + path);
	}

	let end = at;
	if (!lines[at].trim().endsWith('/>')) {
		while (!lines[end].trim().startsWith('</ClCompile>')) {
			end++;
		}
	}

	// a one-line comment right above an item belongs to it
	let start = at;
	if (start > 0 && /^\s*<!--.*-->\s*$/.test(lines[start - 1])) {
		start--;
	}

	lines.splice(start, end - start + 1);
	text = lines.join('\n');
}

function addCompileItem(path) {
	const lines = text.split('\n');
	if (lines.some((line) => line.trim().startsWith('<ClCompile Include="' + path + '"'))) {
		throw new Error('AvP.vcxproj already has ClCompile ' + path);
	}

	const folder = path.slice(0, path.lastIndexOf('\\') + 1);
	const same = [];
	lines.forEach((line, index) => {
		const found = /^\s*<ClCompile Include="([^"]+)"/.exec(line);
		if (found && found[1].startsWith(folder) && found[1].indexOf('\\', folder.length) < 0) {
			same.push({ index, path: found[1] });
		}
	});

	// A folder the Direct3D project has no file of (the OpenGL renderer's own folder): its files go behind the last compile unit that comes before them in
	// the alphabet, wherever that one's folder is
	if (same.length === 0) {
		lines.forEach((line, index) => {
			const found = /^\s*<ClCompile Include="([^"]+)" \/>/.exec(line);
			if (found && lowerCaseOrder(found[1], path) < 0) {
				same.push({ index, path: found[1] });
			}
		});
	}
	if (same.length === 0) {
		throw new Error('no ClCompile of the folder ' + folder + ' to put ' + path + ' beside');
	}

	const after = same.find((item) => lowerCaseOrder(item.path, path) > 0);
	const at = after ? after.index : same[same.length - 1].index + 1;
	lines.splice(at, 0, '    <ClCompile Include="' + path + '" />');
	text = lines.join('\n');
}

for (const listPath of lists.AVP_SOURCES_RENDERER_D3D) {
	removeCompileItem(projectPath(listPath));
}

for (const listPath of lists.AVP_SOURCES_RENDERER_START.concat(lists.AVP_SOURCES_RENDERER_GL)) {
	addCompileItem(projectPath(listPath));
}

// ---- the shaders of Direct3D: the files listed for the editor, and the steps that compile them and copy the shader compiler
{
	const noneStart = text.indexOf('  <ItemGroup>\n    <None Include="..\\..\\avpx\\shaders\\hlsl\\decal.psh" />');
	if (noneStart < 0) {
		throw new Error('the ItemGroup of the shader files was not found');
	}
	const noneEnd = text.indexOf('  </ItemGroup>\n', noneStart) + '  </ItemGroup>\n'.length;
	text = text.slice(0, noneStart) + text.slice(noneEnd);

	const tailStart = text.indexOf('  <!-- The game compiles its shaders every time it starts.');
	const tailEnd = text.lastIndexOf('</Project>');
	if (tailStart < 0 || tailEnd < tailStart) {
		throw new Error('the steps for the shaders were not found');
	}
	text = text.slice(0, tailStart) + '  <!-- No steps for Direct3D\'s shaders here: this program has no Direct3D (tools/make-avpgl-vcxproj.js). -->\n' + text.slice(tailEnd);
}

// ---- only the configurations' own groups of settings: a group with any other condition is left out, with the comment right above it (see the top)
{
	const lines = text.split('\n');
	// a configuration's own group starts its condition with the configuration: '$(Configuration)|$(Platform)'==... (Debug) or '$(Configuration)'==... (Release)
	const configurationGroup = '  <ItemDefinitionGroup Condition="\'$(Configuration)';
	let leftOut = 0;

	for (let at = 0; at < lines.length; at++) {
		if (!lines[at].startsWith('  <ItemDefinitionGroup') || lines[at].startsWith(configurationGroup)) {
			continue;
		}

		let end = at;
		while (end < lines.length && lines[end] !== '  </ItemDefinitionGroup>') {
			end++;
		}
		if (end === lines.length) {
			throw new Error('a group of settings never closes: ' + lines[at]);
		}

		// the comment right above it, one line or many, belongs to it
		let start = at;
		if (start > 0 && lines[start - 1].trim().endsWith('-->')) {
			start--;
			while (start > 0 && !lines[start].trim().startsWith('<!--')) {
				start--;
			}
		}

		lines.splice(start, end - start + 1);
		at = start - 1;
		leftOut++;
	}

	if (leftOut !== 1) {
		throw new Error('expected one group of settings that is not a configuration\'s own, found ' + leftOut);
	}
	text = lines.join('\n');
}

// ---- a note at the top, so nobody edits the made file by hand
swapOnce('<Project DefaultTargets="Build" ToolsVersion="Current" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">\n',
	'<Project DefaultTargets="Build" ToolsVersion="Current" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">\n' +
	'  <!-- MADE BY tools/make-avpgl-vcxproj.js from AvP.vcxproj and cmake/avp_sources.cmake. Do not edit it by hand: change those and run the tool again. It builds the\n' +
	'       Windows program that draws with OpenGL (AvPxGL.exe); AvP.vcxproj builds the one with Direct3D 9. -->\n');

const written = (hadBom ? '\uFEFF' : '') + text.replace(/\n/g, '\r\n');

if (checking) {
	let now = '';
	try {
		now = fs.readFileSync(outputProject, 'utf8');
	} catch (error) {
		now = '';
	}

	// the same text, whatever the line ends of this checkout are: a Windows checkout with core.autocrlf has Windows line ends in the file, a Linux checkout or one with
	// core.autocrlf off has plain ones, and the file is the same file (git keeps plain ones; the tool writes Windows ones). So a check that wanted the Windows ones failed on
	// every other checkout whatever the file held
	const plain = (s) => s.replace(/\r\n/g, '\n');

	if (plain(now) === plain(written)) {
		console.log('projects/windows/AvPGL.vcxproj is what the tool makes');
		process.exit(0);
	}

	console.log('projects/windows/AvPGL.vcxproj is NOT what the tool makes: run node tools/make-avpgl-vcxproj.js');
	process.exit(1);
}

fs.writeFileSync(outputProject, written, 'utf8');
console.log('wrote ' + outputProject + ' (' + (written.match(/<ClCompile Include=/g) || []).length + ' compile units)');
