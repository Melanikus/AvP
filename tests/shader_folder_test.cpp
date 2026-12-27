// shader_folder_test.cpp: WHICH SHADERS FOLDER AN AvPx EXE READS (avpx/engine/files/shader_folder.h; added 2026-12-23 for the AvP port).
// The decision is given made-up exe paths, as GetModuleFileNameW would write them, and a made-up list of the folders that exist: no disk is read.
// RED FIRST on a stub that always gives "shaders/".
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "shader_folder.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// The folders that exist beside the game, for this test: a list, matched exactly
static std::vector<std::string> folders;

static bool Exists(std::string const &folder)
{
	for (std::string const &f : folders)
	{
		if (f == folder)
		{
			return true;
		}
	}

	return false;
}

// The decision for a path that fits a buffer of `room` characters, with the length Windows would give back
static std::string Choose(std::wstring const &path, size_t room = 32768)
{
	return ShaderFolder_Choose(path.c_str(), path.size(), room, Exists);
}

int main()
{
	folders = { "shaders-snowbuild", "shaders-waterbuild", "shaders-a-b-1" };

	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-snowbuild.exe") == "shaders-snowbuild/", "AvPx-snowbuild.exe with its folder there reads shaders-snowbuild/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-waterbuild.exe") == "shaders-waterbuild/", "AvPx-waterbuild.exe reads shaders-waterbuild/");
	Check(Choose(L"C:/Games/AvP/bin/AvPx-snowbuild.exe") == "shaders-snowbuild/", "a forward slash in the path is a separator too");
	Check(Choose(L"AvPx-snowbuild.exe") == "shaders-snowbuild/", "the file name alone, with no folder, is the same");
	Check(Choose(L"C:\\Games\\AvP\\bin\\avpx-snowbuild.EXE") == "shaders-snowbuild/", "'AvPx-' and '.exe' in any capitals still count");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AVPX-snowbuild.Exe") == "shaders-snowbuild/", "'AVPX-' and '.Exe' too");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-a-b-1.exe") == "shaders-a-b-1/", "a name of letters, digits and dashes");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-snowbuild.exe", 32768) == "shaders-snowbuild/", "a long buffer is fine when the path fits");

	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-other.exe") == "shaders/", "a name whose folder isn't there reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvP_Classic.exe") == "shaders/", "AvP_Classic.exe reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx.exe") == "shaders/", "AvPx.exe reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-.exe") == "shaders/", "AvPx-.exe (no name) reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-Snow.exe") == "shaders/", "a capital in the name reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-a.b.exe") == "shaders/", "a dot in the name reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-snow build.exe") == "shaders/", "a space in the name reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-snow_build.exe") == "shaders/", "an underscore in the name reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-snowbuild.exe.bak") == "shaders/", "a name that doesn't end in .exe reads shaders/");
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-snowbuild.com") == "shaders/", "another ending reads shaders/");

	// The name's length: 32 characters is the most
	std::string const name32(32, 'a');
	std::string const name33(33, 'a');
	folders.push_back("shaders-" + name32);
	folders.push_back("shaders-" + name33);
	Check(Choose(L"C:\\bin\\AvPx-" + std::wstring(name32.begin(), name32.end()) + L".exe") == "shaders-" + name32 + "/", "a name of 32 characters is taken");
	Check(Choose(L"C:\\bin\\AvPx-" + std::wstring(name33.begin(), name33.end()) + L".exe") == "shaders/", "a name of 33 characters reads shaders/, even with the folder there");

	// A path that Windows cut off, or gave nothing for, or that holds a NUL, reads shaders/
	std::wstring const good = L"C:\\Games\\AvP\\bin\\AvPx-snowbuild.exe";
	Check(Choose(good, good.size()) == "shaders/", "a path that filled the buffer was cut off: shaders/");
	Check(Choose(good, good.size() + 1) == "shaders-snowbuild/", "a path one short of filling the buffer is whole");
	Check(ShaderFolder_Choose(good.c_str(), 0, 32768, Exists) == "shaders/", "nothing written: shaders/");
	Check(ShaderFolder_Choose(nullptr, 5, 32768, Exists) == "shaders/", "no path: shaders/");
	Check(ShaderFolder_Choose(good.c_str(), good.size(), 32768, nullptr) == "shaders/", "no way to ask the disk: shaders/");
	std::wstring withNul = good;
	withNul[good.size() - 6] = L'\0';
	Check(Choose(withNul) == "shaders/", "a NUL inside the path: shaders/");

	// A name can't carry a separator: the file name is what follows the LAST one
	Check(Choose(L"C:\\Games\\AvP\\bin\\AvPx-snow\\build.exe") == "shaders/", "a separator inside what looks like a name: the file name is build.exe, so shaders/");
	Check(Choose(L"C:\\AvPx-snowbuild.exe\\AvP_Classic.exe") == "shaders/", "a folder named like an exe doesn't count");

	printf("%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
