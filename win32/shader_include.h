// shader_include.h: which files a shader compiled from the game's shaders folder may #include, and how much it may read in all. Written
// 2026-12-18 for the AvP port (the review of AvP #477).
//
// WHY. A shader file that isn't the one the game was built with (a mod's, say) is compiled from its text (d3_func.cpp, CompileTheShader).
// Before, D3DX read it, and every file it #included, by name: no size was asked, and an #include could name any file the computer can open
// ("../../x", "C:/x", "\\server\x"). A shader that comes with a mod is hostile input (Tao 3). Now the shader and each file it includes are read
// through d3_func.cpp's ReadShaderBytes (a plain file on a disk, its size asked of the open file, at most 4 MB), and an include is first held
// to these rules:
//   - its name is a plain name inside the shaders folder: not empty, not starting with / or \ (the top of a disk, or a server), no ':' (a
//     drive, or a file's second stream), no control character, and no part (between slashes) that is empty, ends in a dot or a space ("..",
//     and what Windows would read as ".."), or is a device's name (CON, NUL, COM1 and the like);
//   - at most kMostShaderIncludesOpen included files open at once: an include inside an include inside an include... (a file that includes
//     itself would otherwise go on until D3DX's own limit, whatever that is);
//   - at most kMostShaderBytesInAll bytes in all: the shader and every file it includes, each time one shader is compiled.
// A refused include fails that shader's compile, and the log says which file and why. The game's own shaders are far inside every rule: they
// include files by a plain name, a few deep at most, and the biggest of their files is about 40 KB.
//
// ShaderIncludeReader is the rules and the counting alone. It is handed the function that reads a file, so tests/shader_include_test can try it
// without D3DX; d3_func.cpp's FileInclude hands it ReadShaderBytes and gives D3DX what it reads.

#ifndef SHADER_INCLUDE_H
#define SHADER_INCLUDE_H

#include <stddef.h>
#include <string.h>
#include <string>
#include <vector>

// The most included files open at once, one inside another
static const size_t kMostShaderIncludesOpen = 8;

// The most bytes one shader's compile reads in all, its own file and every file it includes: the same as the most one shader file may hold
static const size_t kMostShaderBytesInAll = 4 * 1024 * 1024;

// Why one part of an #include's name (a folder's name, or the file's, between slashes) isn't opened: empty when it may be.
// - An empty part: two slashes together, or one at the end.
// - A part ending in a dot or a space. Windows takes those off a name, so ".. " or "..." could be read as "..", which climbs out of the folder;
//   "." and ".." end in a dot too.
// - A device's name (CON, PRN, AUX, NUL, COM0 to COM9, LPT0 to LPT9, CONIN$, CONOUT$), with or without an ending: Windows opens the device in
//   any folder. ReadShaderBytes would refuse one, as it isn't a file on a disk, but only after opening it, and opening a device can do
//   something.
inline const char *ShaderInclude_WhyPartRefused(const char *part, size_t length)
{
	if (length == 0)
	{
		return "a folder in it has no name (two slashes together, or one at its end)";
	}

	if (part[length - 1] == '.' || part[length - 1] == ' ')
	{
		return "a part of it ends in a dot or a space, which Windows takes off (so \"..\" or \".. \" would climb out of the shaders folder)";
	}

	size_t stem = 0;

	while (stem < length && part[stem] != '.')
	{
		stem++;
	}

	char upper[8] = {};

	for (size_t i = 0; i < stem && i < 7; i++)
	{
		char const c = part[i];
		upper[i] = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
	}

	static const char *const devices[] = { "CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$" };

	for (const char *device : devices)
	{
		if (stem == strlen(device) && strcmp(upper, device) == 0)
		{
			return "it is a device's name, which Windows opens in any folder";
		}
	}

	if (stem == 4 && (strncmp(upper, "COM", 3) == 0 || strncmp(upper, "LPT", 3) == 0) && upper[3] >= '0' && upper[3] <= '9')
	{
		return "it is a device's name, which Windows opens in any folder";
	}

	return 0;
}

// Why an #include of this name isn't opened: empty when it may be. The name is the one written in the shader, as D3DX hands it on.
inline const char *ShaderInclude_WhyRefused(const char *name)
{
	if (!name || !*name)
	{
		return "it has no name";
	}

	if (name[0] == '/' || name[0] == '\\')
	{
		return "it starts at the top of a disk or names a server, and only a file in the shaders folder may be included";
	}

	const char *part = name;

	for (const char *at = name; ; at++)
	{
		unsigned char const c = (unsigned char)*at;

		if (c == 0 || c == '/' || c == '\\')
		{
			const char *const why = ShaderInclude_WhyPartRefused(part, (size_t)(at - part));

			if (why || c == 0)
			{
				return why;
			}

			part = at + 1;
			continue;
		}

		if (c == ':')
		{
			return "it names a drive or a file's second stream (':'), and only a file in the shaders folder may be included";
		}

		if (c < 32 || c == 127)
		{
			return "its name holds a control character";
		}
	}
}

// A name as the log can show it: at most 260 bytes of it, each control character shown as '?', so a hostile name can't break the log's lines
inline std::string ShaderInclude_ShownName(const char *name)
{
	if (!name)
	{
		return "(no name)";
	}

	std::string shown(name, strnlen(name, 260));

	for (size_t i = 0; i < shown.size(); i++)
	{
		unsigned char const c = (unsigned char)shown[i];

		if (c < 32 || c == 127)
		{
			shown[i] = '?';
		}
	}

	return shown;
}

// One shader's compile: the files it includes, held to the rules above. Made with the bytes of the shader's own file, which count towards the
// most in all.
class ShaderIncludeReader
{
public:
	// Reads the file of that name in the shaders folder, whole, into *bytes; false when it can't
	typedef bool (*ReadFileFunction)(const char *name, std::vector<char> *bytes);

	ShaderIncludeReader(ReadFileFunction read, size_t shaderBytes) : read(read), filesOpen(0), bytesInAll(shaderBytes) {}

	// The included file's bytes in *bytes, and true; or false, with *bytes empty and *why the line for the log
	bool Open(const char *name, std::vector<char> *bytes, std::string *why)
	{
		bytes->clear();
		const char *refused = ShaderInclude_WhyRefused(name);

		if (!refused && filesOpen >= kMostShaderIncludesOpen)
		{
			refused = "it would be one more included file open at once than a shader may have";
		}

		if (!refused && (!read || !read(name, bytes)))
		{
			refused = "it can't be read as a plain file in the shaders folder, of at most 4 MB";
		}

		if (!refused && (bytesInAll > kMostShaderBytesInAll || bytes->size() > kMostShaderBytesInAll - bytesInAll))
		{
			refused = "the shader and the files it includes would hold more bytes in all than one shader may read";
		}

		if (refused)
		{
			bytes->clear();
			*why = "The shader include " + ShaderInclude_ShownName(name) + " isn't read: " + refused;
			return false;
		}

		bytesInAll += bytes->size();
		filesOpen++;
		return true;
	}

	// An included file D3DX is done with
	void Close()
	{
		if (filesOpen > 0)
		{
			filesOpen--;
		}
	}

	size_t OpenNow() const { return filesOpen; }
	size_t BytesInAll() const { return bytesInAll; }

private:
	ReadFileFunction const read;
	size_t filesOpen;    // included files open now
	size_t bytesInAll;   // the shader's own bytes and every included file's, so far
};

#endif
