// See shader_folder.h (added 2026-12-23 for the AvP port): a pure decision from the exe's own file name, and the one Windows call that asks the
// disk whether the folder is there.

#include "shader_folder.h"

#include "os_header.h"

#include <vector>

namespace
{
	std::string const kPlainFolder = "shaders/";

	size_t const kMostNameChars = 32;

	bool IsSeparator(wchar_t c)
	{
		return c == L'\\' || c == L'/';
	}

	// An ASCII letter's small form; anything else stays as it is
	wchar_t Small(wchar_t c)
	{
		return (c >= L'A' && c <= L'Z') ? static_cast<wchar_t>(c - L'A' + L'a') : c;
	}

	// Whether the text starts with the word, in any capitals (the word is in small letters)
	bool StartsWithAnyCapitals(std::wstring const &text, std::wstring const &word)
	{
		if (text.size() < word.size())
		{
			return false;
		}

		for (size_t i = 0; i < word.size(); i++)
		{
			if (Small(text[i]) != word[i])
			{
				return false;
			}
		}

		return true;
	}

	// The characters a name may hold: a to z (small only), 0 to 9 and "-"
	bool IsNameChar(wchar_t c)
	{
		return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-';
	}
}

std::string ShaderFolder_Choose(wchar_t const *exePath, size_t written, size_t room, bool (*folderExists)(std::string const &folder))
{
	// What Windows gave: something written, and not the whole buffer (GetModuleFileNameW fills it, cut off, when the path doesn't fit)
	if (!exePath || !folderExists || written == 0 || written >= room)
	{
		return kPlainFolder;
	}

	std::wstring const path(exePath, written);

	if (path.find(L'\0') != std::wstring::npos)
	{
		return kPlainFolder;
	}

	// The exe's file name: what follows the last separator
	size_t nameStart = 0;

	for (size_t i = path.size(); i > 0; i--)
	{
		if (IsSeparator(path[i - 1]))
		{
			nameStart = i;
			break;
		}
	}

	std::wstring const file = path.substr(nameStart);
	std::wstring const prefix = L"avpx-";
	std::wstring const suffix = L".exe";

	// "AvPx-", the name, ".exe": the first and last in any capitals, so the name has the characters between them
	if (file.size() < prefix.size() + 1 + suffix.size() || !StartsWithAnyCapitals(file, prefix) || !StartsWithAnyCapitals(file.substr(file.size() - suffix.size()), suffix))
	{
		return kPlainFolder;
	}

	std::wstring const wideName = file.substr(prefix.size(), file.size() - prefix.size() - suffix.size());

	if (wideName.empty() || wideName.size() > kMostNameChars)
	{
		return kPlainFolder;
	}

	std::string name;

	for (wchar_t const c : wideName)
	{
		if (!IsNameChar(c))
		{
			return kPlainFolder;   // a capital, a dot, a space or anything else: not a name this takes
		}

		name += static_cast<char>(c);
	}

	std::string const folder = "shaders-" + name;

	return folderExists(folder) ? folder + "/" : kPlainFolder;
}

namespace
{
#ifdef _WIN32
	// Whether a folder (the ASCII name Choose built) is a directory beside the game: the disk is asked
	bool FolderIsThere(std::string const &folder)
	{
		std::wstring wide;

		for (char const c : folder)
		{
			wide += static_cast<wchar_t>(static_cast<unsigned char>(c));
		}

		DWORD const attributes = GetFileAttributesW(wide.c_str());

		return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
	}

	std::string WorkOutTheFolder()
	{
		// The longest path Windows has, so a real path is never cut off; one that is, reads the plain folder (ShaderFolder_Choose)
		std::vector<wchar_t> path(32768, L'\0');
		DWORD const written = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));

		return ShaderFolder_Choose(path.data(), written, path.size(), FolderIsThere);
	}
#else
	// Not Windows: the plain folder, as before
	std::string WorkOutTheFolder()
	{
		return kPlainFolder;
	}
#endif
}

std::string const &ShaderFolder_ForThisExe()
{
	static std::string const folder = WorkOutTheFolder();   // the first call, once (a local static is made once even when two threads meet it)

	return folder;
}

std::string ShaderFolder_Words()
{
	std::string const &folder = ShaderFolder_ForThisExe();

	return folder == kPlainFolder ? "shaders from shaders/" : "shaders from " + folder + " (the exe's own name)";
}
