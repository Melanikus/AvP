// See game_folder.h. Written 2026-11-30 for the AvP port: a pure decision from the exe's own path, and
// the one Windows call that acts on it.

#include "game_folder.h"

#include "os_header.h"

#include <vector>

// What this file keeps for itself, out of the names the rest of the program sees.
namespace
{
	// Whether a wide character is a slash or a backslash.
	bool IsSeparator(wchar_t c)
	{
		return c == L'\\' || c == L'/';
	}

	// The last separator in text[0, end), or npos
	size_t LastSeparator(std::wstring const &text, size_t end)
	{
		for (size_t i = end; i > 0; i--)
		{
			if (IsSeparator(text[i - 1]))
			{
				return i - 1;
			}
		}

		return std::wstring::npos;
	}

	// Absolute, as Windows writes an exe's path: a drive and its separator ("C:\"), or a network or long path's two separators ("\\server", "\\?\")
	bool IsAbsolute(std::wstring const &path)
	{
		bool const drive = path.size() >= 3 && ((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z')) && path[1] == L':' &&
			IsSeparator(path[2]);
		bool const network = path.size() >= 3 && IsSeparator(path[0]) && IsSeparator(path[1]);

#ifndef _WIN32
		// On Linux the exe's own path (from /proc/self/exe) is absolute when it starts with ONE slash, and "//" at the start is left alone as on Windows
		bool const posix = path.size() >= 2 && path[0] == L'/' && path[1] != L'/';

		return drive || network || posix;
#else
		return drive || network;
#endif
	}

	// "bin" in any capitals, and nothing else
	bool IsBin(std::wstring const &name)
	{
		return name.size() == 3 && (name[0] == L'b' || name[0] == L'B') && (name[1] == L'i' || name[1] == L'I') && (name[2] == L'n' || name[2] == L'N');
	}
}

// Decides which folder the game reads from, from the program's own path alone: when the program is in a folder named bin and the folder above holds the game's avp_rifs, that folder; otherwise it stays where it was started. A path that is cut off, empty or too long is refused.
GameFolderChoice GameFolder_Choose(wchar_t const *exePath, size_t written, size_t room, bool (*holdsTheGame)(std::wstring const &folder))
{
	GameFolderChoice choice;   // Refused, unless every step below holds

	// What Windows gave: something written, and not the whole buffer (GetModuleFileNameW fills it, cut off, when the path doesn't fit)
	if (!exePath || !holdsTheGame || written == 0 || written >= room)
	{
		return choice;
	}

	std::wstring const path(exePath, written);

	if (path.find(L'\0') != std::wstring::npos || !IsAbsolute(path))
	{
		return choice;
	}

	// The exe's own folder (the path up to its last separator), and that folder's name
	size_t const exeCut = LastSeparator(path, path.size());
	size_t const binCut = exeCut == std::wstring::npos ? std::wstring::npos : LastSeparator(path, exeCut);

	if (exeCut == std::wstring::npos)
	{
		return choice;
	}

	// An exe in a drive's own top ("C:\AvPx.exe") has no folder above its own: its folder isn't bin, so it stays (it
	// was said as "couldn't be read whole", which isn't what happened)
	if (binCut == std::wstring::npos || !IsBin(path.substr(binCut + 1, exeCut - binCut - 1)))
	{
		choice.outcome = GameFolderOutcome::NotInBin;
		return choice;
	}

	// The folder above bin. A drive's own top keeps its separator, in either form ("C:\", "\\?\C:\"): "C:" alone would be that drive's current
	// folder, and "\\?\C:" alone names the volume's device, not its top folder
	std::wstring above = path.substr(0, binCut);

	if (!above.empty() && above.back() == L':')
	{
		above += path[binCut];
	}

	if (above.size() > kGameFolderMostChars)
	{
		return choice;   // too long for Windows to switch to: refused, never cut to fit
	}

	if (!holdsTheGame(above))
	{
		choice.outcome = GameFolderOutcome::NoGameAbove;
		return choice;
	}

	choice.outcome = GameFolderOutcome::Switched;
	choice.folder = above;
	return choice;
}

// The one line the log gets for a choice: which folder the game reads from, and why.
std::string GameFolder_Words(GameFolderChoice const &choice)
{
	switch (choice.outcome)
	{
		case GameFolderOutcome::Switched:
		{
			// The folder in UTF-8, as the log is written
			int const bytes = WideCharToMultiByte(CP_UTF8, 0, choice.folder.c_str(), static_cast<int>(choice.folder.size()), nullptr, 0, nullptr, nullptr);
			std::string folder(bytes > 0 ? static_cast<size_t>(bytes) : 0, '\0');

			if (bytes > 0)
			{
				WideCharToMultiByte(CP_UTF8, 0, choice.folder.c_str(), static_cast<int>(choice.folder.size()), &folder[0], bytes, nullptr, nullptr);
			}

			return "game folder: " + folder + " (AvPx.exe is in its bin folder, and the folder above it holds the game's avp_rifs)";
		}
		case GameFolderOutcome::NotInBin:
			return "game folder: the folder it was started in (AvPx.exe isn't in a folder named bin)";
		case GameFolderOutcome::NoGameAbove:
			return "game folder: the folder it was started in (AvPx.exe is in a folder named bin, but the folder above it holds no avp_rifs)";
		case GameFolderOutcome::Refused:
			return "game folder: the folder it was started in (AvPx.exe's own path couldn't be read whole, or is too long to switch to)";
	}

	return "game folder: the folder it was started in";
}

// What this file keeps for itself, out of the names the rest of the program sees.
namespace
{
	// The words of the choice, kept for the log.
	std::string logWords;

	// Whether a folder holds the game: its avp_rifs is a folder (the disk is asked; a name past what Windows takes is no)
	bool HoldsTheGameOnDisk(std::wstring const &folder)
	{
		std::wstring rifs = folder;

		if (!rifs.empty() && !IsSeparator(rifs.back()))
		{
			rifs += L'\\';
		}

		rifs += L"avp_rifs";

		DWORD const attributes = GetFileAttributesW(rifs.c_str());

		return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
	}
}

// First thing the game does: takes the program's own path, decides, and switches the current folder when the decision says so. If Windows refuses the switch, the log says so and the game stays where it was.
void GameFolder_UseTheExesOwn()
{
	// The longest path Windows has, so a real path is never cut off; one that is, is refused (GameFolder_Choose)
	std::vector<wchar_t> path(32768, L'\0');
	DWORD const written = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
	GameFolderChoice const choice = GameFolder_Choose(path.data(), written, path.size(), HoldsTheGameOnDisk);

	if (choice.outcome == GameFolderOutcome::Switched && !SetCurrentDirectoryW(choice.folder.c_str()))
	{
		logWords = GameFolder_Words(choice) + ", but Windows wouldn't switch there (error " + std::to_string(GetLastError()) + "), so it stays in the folder it was started in";
		return;
	}

	logWords = GameFolder_Words(choice);
}

// The words the choice of folder left for the log, which is opened after the choice is made.
std::string const &GameFolder_LogWords()
{
	return logWords;
}
