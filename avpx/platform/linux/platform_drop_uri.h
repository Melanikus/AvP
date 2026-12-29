// platform_drop_uri.h: turns the list of files a drag and drop hands over (X11's XDND, a "text/uri-list") into plain Linux file names, and refuses anything
// that is not one. Written 2026-12-20 for the AvP port (the editor's window takes a dropped file on Linux, as Windows' does).
//
// IT KNOWS NO X11 AND NO WINDOW: it takes text and gives text, so that a test can feed it every hostile list without a screen.
//
// THE LIST IS HOSTILE INPUT (Tao 3). Whatever program the person dragged from, and any program on the same X server, can send this text. So each name is
// checked from its letters before anything is done with it:
//   - the list is at most kDropMostListBytes long and has at most kDropMostLines lines (more is refused whole, with its words);
//   - a line starting with # is a comment (RFC 2483) and an empty line is nothing; every other line is one name;
//   - a name is "file:" and then either "//" + no host (or "localhost") + "/path", or "/path" alone (RFC 8089). A name with another host is another
//     computer's, and is refused; so is any other kind of address (http:, ftp:, smb: ...);
//   - a name has no "?" and no "#" (a query or a fragment is no part of a file's name; a real one is written %3F or %23);
//   - the path is written in %XX escapes where it needs them: a "%" not followed by two hexadecimal digits is refused, and so is every escape that makes a
//     byte below a space, 0x7f (that includes the end of a line and the end of a text, %0A and %00) or a "\\";
//   - the decoded path is well-formed UTF-8 (only the shortest way of writing a letter, no surrogate, nothing above U+10FFFF, no half or stray byte): a name that is not is refused, so the names
//     this gives are UTF-8 as platform_x11.h says, whoever reads them next;
//   - the path starts with "/" and is at most kDropMostNameBytes letters AFTER the escapes are taken out (the longest name Linux has, PATH_MAX); the
//     length is counted while it is read, so a hostile name is never read past that;
//   - names with "." or ".." parts and "//" are left as they are: the editor's own check of a full name (VideoDrop_CheckPath's Linux branch) cleans them and refuses what it does not take.
// A line that is refused leaves an EMPTY entry in its place (so that the one who reads the list still knows that a file was dropped, and how many), with
// the first refusal's words in *why.
#ifndef PLATFORM_DROP_URI_H
#define PLATFORM_DROP_URI_H

#include <stddef.h>

#include <string>
#include <vector>

size_t const kDropMostListBytes = 64 * 1024;   // the longest list taken
size_t const kDropMostLines = 256;             // the most lines read from it
size_t const kDropMostNameBytes = 4096;        // the longest file name taken, after its escapes are read (Linux's PATH_MAX)

// What the drop list reader shares: reading a hex digit and comparing letters without their case
namespace dropuri_detail
{
	// The value of a hexadecimal digit; -1 for anything else
	inline int Hex(char c)
	{
		if (c >= '0' && c <= '9')
		{
			return c - '0';
		}

		if (c >= 'a' && c <= 'f')
		{
			return 10 + (c - 'a');
		}

		if (c >= 'A' && c <= 'F')
		{
			return 10 + (c - 'A');
		}

		return -1;
	}

	// Whether the first length letters equal the lower-case word, in any case
	inline bool SameLetters(const char *a, size_t length, const char *lowerWord)
	{
		size_t at = 0;

		for (; at < length && lowerWord[at] != 0; at++)
		{
			char c = a[at];

			if (c >= 'A' && c <= 'Z')
			{
				c = (char)(c - 'A' + 'a');
			}

			if (c != lowerWord[at])
			{
				return false;
			}
		}

		return at == length && lowerWord[at] == 0;
	}

	// Whether the bytes are well-formed UTF-8 (the standard's: every letter in its shortest way, no surrogate, nothing above U+10FFFF, no letter cut short)
	inline bool WellFormedUtf8(const std::string &text)
	{
		size_t at = 0;

		while (at < text.size())
		{
			unsigned char const first = (unsigned char)text[at];
			size_t more = 0;
			unsigned long code = first;

			if (first < 0x80)
			{
				at++;
				continue;
			}

			if (first >= 0xC2 && first <= 0xDF) { more = 1; code = first & 0x1F; }
			else if (first >= 0xE0 && first <= 0xEF) { more = 2; code = first & 0x0F; }
			else if (first >= 0xF0 && first <= 0xF4) { more = 3; code = first & 0x07; }
			else { return false; }   // a stray continuation byte (80 to BF), C0 or C1 (the longer way of a letter below U+0080), or F5 to FF

			if (at + more >= text.size())
			{
				return false;   // cut short by the end
			}

			for (size_t k = 1; k <= more; k++)
			{
				unsigned char const next = (unsigned char)text[at + k];

				if ((next & 0xC0) != 0x80)
				{
					return false;
				}

				code = (code << 6) | (next & 0x3F);
			}

			if ((more == 2 && code < 0x800) || (more == 3 && code < 0x10000) || (code >= 0xD800 && code <= 0xDFFF) || code > 0x10FFFF)
			{
				return false;   // not the shortest way, a surrogate, or beyond Unicode
			}

			at += more + 1;
		}

		return true;
	}

	// One name (a line without its end): the plain path in *path, or false with the words in *why
	inline bool OneName(const char *line, size_t length, std::string *path, std::string *why)
	{
		if (length < 5 || !SameLetters(line, 5, "file:"))
		{
			*why = "a dropped name that is not a file on this computer (it does not start with file:)";
			return false;
		}

		size_t at = 5;

		if (length >= at + 2 && line[at] == '/' && line[at + 1] == '/')
		{
			// a host between the // and the next /: none, or "localhost"; any other is another computer
			size_t const hostStart = at + 2;
			size_t hostEnd = hostStart;

			while (hostEnd < length && line[hostEnd] != '/')
			{
				hostEnd++;
			}

			if (hostEnd != hostStart && !SameLetters(line + hostStart, hostEnd - hostStart, "localhost"))
			{
				*why = "a dropped name on another computer (the editor never opens one)";
				return false;
			}

			at = hostEnd;
		}

		if (at >= length || line[at] != '/')
		{
			*why = "a dropped name that is not a full path (it has to start with /)";
			return false;
		}

		path->clear();

		for (; at < length; at++)
		{
			unsigned char c = (unsigned char)line[at];

			if (c == '?' || c == '#')
			{
				*why = "a dropped name with a query or a fragment in it";
				return false;
			}

			if (c == '%')
			{
				int const high = at + 1 < length ? Hex(line[at + 1]) : -1;
				int const low = at + 2 < length ? Hex(line[at + 2]) : -1;

				if (high < 0 || low < 0)
				{
					*why = "a dropped name with a broken % escape";
					return false;
				}

				c = (unsigned char)(high * 16 + low);
				at += 2;
			}

			if (c < 0x20 || c == 0x7f || c == '\\')
			{
				*why = "a dropped name with a control character or a backslash in it";
				return false;
			}

			if (path->size() >= kDropMostNameBytes)
			{
				*why = "a dropped name that is longer than the longest file name";
				return false;
			}

			path->push_back((char)c);
		}

		if (!WellFormedUtf8(*path))
		{
			*why = "a dropped name that is not written in UTF-8";
			return false;
		}

		return true;
	}
}

// The names in the list `text` (`bytes` long, not necessarily ended by a zero byte): one entry for each line that is a name, in order, the file's plain path or EMPTY
// where the line was refused. *why gets the words of the first refusal (left as it was when there was none). False, with no entries and the words, when the whole
// list is refused (too long, too many lines).
inline bool DropUri_Parse(const char *text, size_t bytes, std::vector<std::string> *names, std::string *why)
{
	names->clear();

	if (text == NULL || bytes > kDropMostListBytes)
	{
		*why = "a dropped list that is too long";
		return false;
	}

	bool refusedYet = false;
	size_t lines = 0;
	size_t at = 0;

	while (at < bytes)
	{
		size_t end = at;

		while (end < bytes && text[end] != '\n' && text[end] != '\r')
		{
			end++;
		}

		size_t const length = end - at;

		if (length > 0 && text[at] != '#')
		{
			if (++lines > kDropMostLines)
			{
				names->clear();
				*why = "a dropped list with too many names";
				return false;
			}

			std::string path, words;

			if (dropuri_detail::OneName(text + at, length, &path, &words))
			{
				names->push_back(path);
			}
			else
			{
				names->push_back(std::string());

				if (!refusedYet)
				{
					*why = words;
					refusedYet = true;
				}
			}
		}

		at = end + 1;
	}

	return true;
}

#endif
