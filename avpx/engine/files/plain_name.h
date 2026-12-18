// plain_name.h: which file names are opened at all, on Windows, by plain_write.h's PlainRead_Open (the game's shaders are read through it) and by
// shader_include.h's ShaderInclude_WhyRefused (the files a shader may #include). One rule, written once, so that the two can never differ.
// Written 2026-12-18 for the AvP port (the review of the shader reads, AvP #488: the rule was in shader_include.h, and PlainRead_Open had only a
// part of it, so a device's name reached CreateFileA and was refused only after it was open).
//
// WHY. On Windows a name isn't always the file it seems to be, and opening some names does more than open a file:
//   - A device's name (CON, PRN, AUX, NUL, COM0 to COM9, LPT0 to LPT9, CONIN$, CONOUT$) is opened as the device, in any folder, with or without
//     an ending ("NUL.fxh") and with or without spaces before the ending ("NUL .fxh": Windows 10 and older take those spaces off first).
//     Opening a device can do something (a serial port's lines change, a terminal's input is read), so such a name is refused before anything
//     is opened, never judged after.
//   - A name that ends in a dot or a space has that taken off by Windows: "a.fxh." is "a.fxh", and ".." or ".. " is the folder above. What is
//     opened isn't what was named.
//   - A byte above 127 is read in the code page the computer is set to, so COM or LPT with a raised 1, 2 or 3 (a device) can be written in bytes
//     that a rule can't know in advance (0xB9 in Western European Windows, 0xA9 0xF6 in Korean, 0xC2 0xB9 in UTF-8). With every such byte
//     refused, a device's name is refused by name in every code page.
//   - A / or a \ leads below the folder, up out of it, or to the top of a disk or a server; a ':' to a drive or to a file's second stream. No
//     file the game reads by name lies below its folder, so a name is one file's name in the folder itself.
//   - A control character (a zero too: CreateFileA stops reading a name there) can't be part of any name the game reads.
// The game's own shader files are all plain names of letters, digits, dots and underscores, and far inside this rule.
//
// This is the Windows rule. Linux's own is in avpx/platform/linux/plain_write_posix.h (a name there is one file's name when it is not empty, not "."
// or "..", and holds no /), as a device's name or a trailing dot means nothing there.

#ifndef PLAIN_NAME_H
#define PLAIN_NAME_H

#include <stddef.h>
#include <string.h>

// Why a file name isn't opened: empty when it may be. name holds length bytes (the caller counted them: a zero among them is a control character,
// refused). The first thing wrong along the name is what is said.
inline const char *PlainName_WhyRefused(const char *name, size_t length)
{
	const char *const notInFolder = "its name isn't the name of a file in the folder itself";

	for (size_t i = 0; i < length; i++)
	{
		unsigned char const c = (unsigned char)name[i];

		if (c == '/' || c == '\\' || c == ':')
		{
			return notInFolder;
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

	if (length == 0 || (length == 1 && name[0] == '.') || (length == 2 && name[0] == '.' && name[1] == '.'))
	{
		return notInFolder;
	}

	if (name[length - 1] == '.' || name[length - 1] == ' ')
	{
		return "its name ends in a dot or a space, which Windows takes off (so what is opened isn't what was named, and \"..\" or \".. \" is the folder above)";
	}

	size_t stem = 0;

	while (stem < length && name[stem] != '.')
	{
		stem++;
	}

	while (stem > 0 && name[stem - 1] == ' ')
	{
		stem--;   // "NUL .fxh" is NUL to Windows 10 and older: they take the spaces off before they compare
	}

	char upper[8] = {};

	for (size_t i = 0; i < stem && i < 7; i++)
	{
		char const c = name[i];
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

#endif
