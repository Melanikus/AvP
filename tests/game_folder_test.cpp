// game_folder_test.cpp: WHICH FOLDER AvPx READS THE GAME FROM (avpx/engine/files/game_folder.h; the owner, 2026-11-30: "bin\ + finds the game folder").
// Written 2026-11-30 by Melanikus (Dietrich) for the AvP port. The decision is given made-up exe paths, as GetModuleFileNameW would write them,
// and a made-up list of the folders that hold the game's avp_rifs: no disk is read. RED FIRST on a stub that never switches.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "game_folder.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// The folders that hold the game, for this test: a list, matched exactly
static std::vector<std::wstring> gameFolders;

static bool HoldsTheGame(std::wstring const &folder)
{
	for (std::wstring const &g : gameFolders)
	{
		if (g == folder)
		{
			return true;
		}
	}

	return false;
}

// The decision for a path that fits a buffer of `room` characters, with the length Windows would give back
static GameFolderChoice For(std::wstring const &path, size_t room = 32768)
{
	return GameFolder_Choose(path.c_str(), path.size(), room, HoldsTheGame);
}

static bool Switched(GameFolderChoice const &c, std::wstring const &folder)
{
	return c.outcome == GameFolderOutcome::Switched && c.folder == folder;
}

static bool Stayed(GameFolderChoice const &c, GameFolderOutcome why)
{
	return c.outcome == why && c.folder.empty();
}

int main()
{
	std::wstring const game = L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Aliens versus Predator Classic";

	printf("THE PACKAGE'S PLACE: bin, the game one level up\n");
	gameFolders = { game };
	Check(Switched(For(game + L"\\bin\\AvPx.exe"), game), "AvPx.exe in the game's bin, avp_rifs above it: switched to the game folder");
	Check(Switched(For(game + L"\\BIN\\AvPx.exe"), game) && Switched(For(game + L"\\Bin\\AvPx.exe"), game), "bin in any capitals, as Windows' own names are");
	Check(Switched(For(L"C:\\bin\\AvPx.exe"), L"C:\\") == false, "C:\\bin with no game in C:\\ stays");
	gameFolders = { game, L"C:\\" };
	Check(Switched(For(L"C:\\bin\\AvPx.exe"), L"C:\\"), "C:\\bin with the game in the drive's own top: switched to C:\\, a folder Windows can switch to");
	gameFolders = { L"\\\\server\\share\\AvP" };
	Check(Switched(For(L"\\\\server\\share\\AvP\\bin\\AvPx.exe"), L"\\\\server\\share\\AvP"), "a network share's bin, the game above: switched");
	gameFolders = { L"D:/Games/AvP" };
	Check(Switched(For(L"D:/Games/AvP/bin/AvPx.exe"), L"D:/Games/AvP"), "forward slashes are separators too");
	// A long-path form, as Windows may write a long path (Drake's review of 0e6a7360): the folder above keeps it whole, and a drive's top in that
	// form keeps its separator too ("\\?\C:" alone names the volume's device, not its top folder)
	gameFolders = { L"\\\\?\\C:\\Games\\AvP", L"\\\\?\\C:\\" };
	Check(Switched(For(L"\\\\?\\C:\\Games\\AvP\\bin\\AvPx.exe"), L"\\\\?\\C:\\Games\\AvP"), "a \\\\?\\ path's bin, the game above: switched to the \\\\?\\ folder");
	Check(Switched(For(L"\\\\?\\C:\\bin\\AvPx.exe"), L"\\\\?\\C:\\"), "a \\\\?\\ drive's top bin: switched to \\\\?\\C:\\, with its separator");

	printf("THE TOP FOLDER, and anywhere else: it stays where it was started, as before\n");
	gameFolders = { game };
	Check(Stayed(For(game + L"\\AvPx.exe"), GameFolderOutcome::NotInBin), "AvPx.exe in the game folder itself: stays (it is already where it was started)");
	Check(Stayed(For(game + L"\\binary\\AvPx.exe"), GameFolderOutcome::NotInBin) && Stayed(For(game + L"\\mybin\\AvPx.exe"), GameFolderOutcome::NotInBin) &&
		Stayed(For(game + L"\\bin2\\AvPx.exe"), GameFolderOutcome::NotInBin), "a folder only named like bin (binary, mybin, bin2): stays");
	Check(Stayed(For(L"D:\\builds\\win32\\VS2026\\Win32\\Release\\AvPx.exe"), GameFolderOutcome::NotInBin), "a developer's build folder: stays");
	Check(Stayed(For(L"C:\\AvPx.exe"), GameFolderOutcome::NotInBin) && GameFolder_Words(For(L"C:\\AvPx.exe")).find("isn't in a folder named bin") != std::string::npos,
		"an exe at a drive's own top: its folder isn't bin, and the log says that (Drake's NIT: not \"couldn't be read whole\")");

	printf("BIN WITH NO GAME ABOVE IT: it stays\n");
	gameFolders = { game };
	Check(Stayed(For(L"D:\\Downloads\\AvPx-beta.3\\bin\\AvPx.exe"), GameFolderOutcome::NoGameAbove), "an unzipped package's bin, not in a game folder: stays");
	gameFolders = { game + L"\\bin" };
	Check(Stayed(For(game + L"\\bin\\AvPx.exe"), GameFolderOutcome::NoGameAbove), "avp_rifs in bin itself, not above it: stays (only the folder above is looked at)");

	printf("WHAT WINDOWS GAVE IS REFUSED WHEN IT CAN'T BE TRUSTED WHOLE: it stays\n");
	gameFolders = { game };
	std::wstring const exe = game + L"\\bin\\AvPx.exe";
	Check(Stayed(For(exe, exe.size()), GameFolderOutcome::Refused), "a path that filled the buffer (Windows cut it off): refused");
	Check(Stayed(GameFolder_Choose(exe.c_str(), 0, 32768, HoldsTheGame), GameFolderOutcome::Refused), "nothing written (GetModuleFileNameW failed): refused");
	Check(Stayed(GameFolder_Choose(nullptr, 10, 32768, HoldsTheGame), GameFolderOutcome::Refused) && Stayed(GameFolder_Choose(exe.c_str(), exe.size(), 32768, nullptr),
		GameFolderOutcome::Refused), "no path, or no way to look for the game: refused");
	Check(Stayed(For(L"AvPx.exe"), GameFolderOutcome::Refused) && Stayed(For(L"bin\\AvPx.exe"), GameFolderOutcome::Refused), "a path that isn't absolute: refused");

	// The over-long path: a game folder longer than Windows can switch to (SetCurrentDirectoryW's MAX_PATH less 2), with the game in it
	std::wstring longGame = L"C:\\";

	while (longGame.size() <= kGameFolderMostChars)
	{
		longGame += L"deep\\";
	}

	longGame += L"AvP";
	gameFolders = { longGame };
	Check(Stayed(For(longGame + L"\\bin\\AvPx.exe"), GameFolderOutcome::Refused), "an over-long path (a game folder of " + std::to_string(longGame.size()) +
		" characters, past " + std::to_string(kGameFolderMostChars) + "): refused, never cut to fit");
	std::wstring fits = L"C:\\";

	while (fits.size() + 5 <= kGameFolderMostChars - 3)
	{
		fits += L"deep\\";
	}

	fits += L"AvP";
	gameFolders = { fits };
	Check(fits.size() <= kGameFolderMostChars && Switched(For(fits + L"\\bin\\AvPx.exe"), fits), "a long game folder that still fits (" + std::to_string(fits.size()) +
		" characters): switched");

	printf("THE LOG'S WORDS\n");
	gameFolders = { game };
	Check(GameFolder_Words(For(exe)).find("Aliens versus Predator Classic") != std::string::npos, "switched: the log names the game folder");
	Check(!GameFolder_Words(For(game + L"\\AvPx.exe")).empty() && !GameFolder_Words(For(L"D:\\x\\bin\\AvPx.exe")).empty() &&
		!GameFolder_Words(For(exe, exe.size())).empty(), "and says why it stayed, each way");

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
