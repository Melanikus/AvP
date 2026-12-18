// shader_include.h: which files a shader compiled from the game's shaders folder may #include, and how much it may read in all. Written
// 2026-12-18 for the AvP port (the review of AvP #477).
// Modified 2026-12-18 for the AvP port (the second review of AvP #477):
//   a device's name is found with spaces before its ending ("NUL .fxh"); a name is at most kMostShaderIncludeNameBytes long; the log
//   shows every byte past the plain letters as '?', and says how long a cut name was; ShaderCompile_ShownMessage cleans D3DX's own message
//   the same way; ShaderIncludeBlocks keeps each block handed to D3DX until it comes back
// Modified 2026-12-18 for the AvP port (the review of that change on PR #482): a name with a byte above 127 is refused. Windows reads such
//   bytes in the code page the computer is set to, so COM or LPT with a raised 1, 2 or 3 (a device) can be written in bytes a rule can't
//   know in advance (0xB9 in Western European Windows, 0xA9 0xF6 in Korean, 0xC2 0xB9 in UTF-8). With every such byte refused, a device's
//   name is refused by name in every code page, before anything is opened.
//
// WHY. A shader file that isn't the one the game was built with (a mod's, say) is compiled from its text (d3_func.cpp, CompileTheShader).
// Before, D3DX read it, and every file it #included, by name: no size was asked, and an #include could name any file the computer can open
// ("../../x", "C:/x", "\\server\x"). A shader that comes with a mod is hostile input (Tao 3). Now the shader and each file it includes are read
// through d3_func.cpp's ReadShaderBytes (a plain file on a disk, its size asked of the open file, at most 4 MB), and an include is first held
// to these rules:
//   - its name is a plain name inside the shaders folder: not empty, not longer than kMostShaderIncludeNameBytes, not starting with a slash
//     or a backslash (the top of a disk, or a server), no ':' (a drive, or a file's second stream), no control character, no byte above 127
//     (outside plain ASCII: what it means depends on the computer's code page), and no part (between slashes)
//     that is empty, ends in a dot or a space ("..", and what Windows would read as ".."), or is a device's name (CON, NUL, COM1 and the
//     like);
//   - at most kMostShaderIncludesOpen included files open at once: an include inside an include inside an include... (a file that includes
//     itself would otherwise go on until D3DX's own limit, which is more than that: includes nine deep compiled before these rules);
//   - at most kMostShaderBytesInAll bytes in all: the shader and every file it includes, each time one shader is compiled.
// A refused include fails that shader's compile, and the log says which file and why. The game's own shaders are far inside every rule: they
// include files by a plain name, a few deep at most, and the biggest of their files is about 40 KB.
//
// WHAT THE RULES DON'T HOLD: how long D3DX takes to compile what it is given. They hold which files are read and how many bytes; a hostile
// shader can still keep D3DX busy for a long time, with or without includes (in the review's measure, 26 short #define lines, each naming
// the one before it twice, were still compiling after 30 seconds), and the game waits at its start while it does. That was so before
// these rules too: it is D3DX's own, and a count of includes wouldn't hold it either.
//
// ShaderIncludeReader is the rules and the counting alone. It is handed the function that reads a file, so tests/shader_include_test can try it
// without D3DX. ShaderIncludeBlocks is the memory d3_func.cpp's FileInclude hands D3DX, a block for each file the reader serves; FileInclude
// hands it ReadShaderBytes, and the test drives it through D3DX itself.

#ifndef SHADER_INCLUDE_H
#define SHADER_INCLUDE_H

#include <stddef.h>
#include <string.h>
#include <algorithm>
#include <new>
#include <string>
#include <vector>

// The most included files open at once, one inside another
static const size_t kMostShaderIncludesOpen = 8;

// The most bytes one shader's compile reads in all, its own file and every file it includes: the same as the most one shader file may hold
static const size_t kMostShaderBytesInAll = 4 * 1024 * 1024;

// The longest name an #include may give, in bytes: the longest path Windows takes without asking for long paths, less its ending zero. The
// game's own are at most 15. Windows refuses a longer name today too, but the rule shouldn't rest on how a Windows call counts a length.
static const size_t kMostShaderIncludeNameBytes = 259;
static_assert(kMostShaderIncludeNameBytes == 259, "ShaderInclude_WhyRefused's words say 259: change them with it");

// The most bytes of D3DX's own message the log shows when a shader doesn't compile. The game's own shaders' messages are a few lines.
static const size_t kMostShaderMessageBytes = 8192;

// Why one part of an #include's name (a folder's name, or the file's, between slashes) isn't opened: empty when it may be.
// - An empty part: two slashes together, or one at the end.
// - A part ending in a dot or a space. Windows takes those off a name, so ".. " or "..." could be read as "..", which climbs out of the folder;
//   "." and ".." end in a dot too.
// - A device's name (CON, PRN, AUX, NUL, COM0 to COM9, LPT0 to LPT9, CONIN$, CONOUT$), with or without an ending, and with or without spaces
//   before the ending ("NUL .fxh"): Windows opens the device in any folder (Windows 10 and older take those spaces off first). ReadShaderBytes
//   would refuse one, as it isn't a file on a disk, but only after opening it, and opening a device can do something. COM and LPT with a
//   raised 1, 2 or 3 are devices too; a raised digit is a byte above 127 in every code page, and ShaderInclude_WhyRefused refuses such a byte
//   before it looks at the part it is in.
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

	while (stem > 0 && part[stem - 1] == ' ')
	{
		stem--;   // "NUL .fxh" is NUL to Windows 10 and older: they take the spaces off before they compare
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
		if ((size_t)(at - name) > kMostShaderIncludeNameBytes)
		{
			return "its name is longer than the 259 bytes an include's name may have";   // every byte before here isn't the ending zero
		}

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

		if (c > 127)
		{
			return "its name holds a byte above 127 (outside plain ASCII), which the computer's code page could read as a device's name";
		}
	}
}

// A name as the log can show it: at most 260 bytes of it, and every byte that isn't a plain letter, digit, space or mark shown as '?': a
// control character, and every byte above 127 (in UTF-8 those make letters some viewers read as a line break, or as writing turned
// right to left), so a hostile name can't break the log's lines or how they read. A longer name says how long it was, so two long names
// never show as the same line.
inline std::string ShaderInclude_ShownName(const char *name)
{
	if (!name)
	{
		return "(no name)";
	}

	size_t const shownBytes = 260;
	std::string shown(name, strnlen(name, shownBytes));

	for (size_t i = 0; i < shown.size(); i++)
	{
		unsigned char const c = (unsigned char)shown[i];

		if (c < 32 || c >= 127)
		{
			shown[i] = '?';
		}
	}

	if (shown.size() == shownBytes && name[shownBytes] != 0)
	{
		shown += "... (" + std::to_string(strlen(name)) + " bytes in all)";   // name[260] is there: the first 260 bytes aren't its ending zero
	}

	return shown;
}

// D3DX's own message, when a shader doesn't compile, as the log can show it. The message quotes the shader's text (an #include's name, an
// #error's words), so it is held to the same rule as a name: every byte that isn't a plain letter, digit, space or mark shown as '?', but
// its lines stay lines (a line end, "\n" or "\r\n", is kept), and past kMostShaderMessageBytes it is cut, with a line that says so. D3DX hands
// it in a buffer of a known size: at most that many bytes are read, and it ends at its first zero byte. (Added 2026-12-18 for the AvP port:
// d3_func.cpp logged it as it came, so a lone carriage return or a terminal's escape in a shader could make a viewer show a line the game
// never wrote.)
inline std::string ShaderCompile_ShownMessage(const char *text, size_t size)
{
	if (!text)
	{
		return "(no message)";
	}

	size_t length = 0;

	while (length < size && text[length] != 0)
	{
		length++;
	}

	size_t const kept = length < kMostShaderMessageBytes ? length : kMostShaderMessageBytes;
	std::string shown;
	shown.reserve(kept);

	for (size_t i = 0; i < kept; i++)
	{
		unsigned char const c = (unsigned char)text[i];
		bool const lineEnd = c == '\n' || (c == '\r' && i + 1 < length && text[i + 1] == '\n');
		shown += (lineEnd || (c >= 32 && c < 127)) ? (char)c : '?';
	}

	if (kept < length)
	{
		shown += "\n... (D3DX's message is cut here: " + std::to_string(length) + " bytes in all)";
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

// The memory d3_func.cpp's FileInclude hands D3DX for one shader's compile: a block for each included file the reader serves, holding its
// bytes and one zero after them, kept here until D3DX gives that block back. Close frees only a block handed out here, and only once; a
// block D3DX never gives back is freed when the compile's FileInclude goes. Open first writes "nothing" into D3DX's answer, so a refusal
// never leaves anything there that D3DX might give back. No exception leaves Open: running out of memory is an answer of its own, as an
// exception can't go back through D3DX, which isn't our code. Kept apart from D3DX's own types, so tests/shader_include_test can drive it
// with D3DX itself. (Added 2026-12-18 for the AvP port, the second review of AvP #477: Close freed whatever address it was handed.)
class ShaderIncludeBlocks
{
public:
	enum Answer
	{
		kServed,       // *data and *bytes hold the file
		kRefused,      // by the rules above, or it can't be read: *why is the line for the log
		kOutOfMemory   // there was no memory for it: nothing is held for it, and *why may be empty
	};

	ShaderIncludeBlocks(ShaderIncludeReader::ReadFileFunction read, size_t shaderBytes) : reader(read, shaderBytes) {}

	~ShaderIncludeBlocks()
	{
		for (char *block : blocks)
		{
			delete[] block;
		}
	}

	ShaderIncludeBlocks(const ShaderIncludeBlocks &) = delete;
	ShaderIncludeBlocks &operator=(const ShaderIncludeBlocks &) = delete;

	// D3DX asks for the included file <name>: its bytes in a block of their own in *data, and how many in *bytes
	Answer Open(const char *name, const void **data, unsigned int *bytes, std::string *why)
	{
		if (!data || !bytes || !why)
		{
			return kRefused;   // nowhere to put the answer: nothing is read
		}

		*data = nullptr;
		*bytes = 0;

		try
		{
			blocks.reserve(blocks.size() + 1);   // the room to keep the block, first: nothing after the reader's count can then fail
			std::vector<char> read;

			if (!reader.Open(name, &read, why))
			{
				return kRefused;
			}

			char *const block = new (std::nothrow) char[read.size() + 1]();

			if (!block)
			{
				reader.Close();   // counted as open, but D3DX never gets it (its bytes stay counted in the bytes in all: only stricter)
				return kOutOfMemory;
			}

			std::copy(read.begin(), read.end(), block);
			blocks.push_back(block);
			*data = block;
			*bytes = (unsigned int)read.size();   // at most kMostShaderBytesInAll, so it fits
			return kServed;
		}
		catch (const std::bad_alloc &)
		{
			return kOutOfMemory;   // thrown before the reader counted the file: nothing is held for it
		}
	}

	// D3DX is done with the block at <data>: freed if it is one handed out here and not yet given back. False, with nothing freed, if not.
	bool Close(const void *data)
	{
		for (size_t i = blocks.size(); i-- > 0; )
		{
			if (blocks[i] == data)
			{
				delete[] blocks[i];
				blocks.erase(blocks.begin() + (ptrdiff_t)i);
				reader.Close();
				return true;
			}
		}

		return false;
	}

	size_t Held() const { return blocks.size(); }   // blocks handed out and not yet given back

private:
	ShaderIncludeReader reader;
	std::vector<char *> blocks;   // every block handed out and not yet given back, each one ours to free
};

#endif
