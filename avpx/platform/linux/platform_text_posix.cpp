// platform_text_posix.cpp: the POSIX body of platform_text.h, Microsoft's text functions with Microsoft's answers, for the systems whose C
// library doesn't have them. Written 2026-12-15 for the AvP port (the platform interface, step 1: names). It is built by the Linux build
// only; the Windows build uses the C library's own and never sees this folder.

#include "platform_text.h"

#include <stdlib.h>
#include <vector>

// What the text calls share: a letter made small by the plain rule
namespace
{
	// A to Z become a to z; every other byte stays itself, whatever the machine's language settings say
	int LowerAscii(unsigned char c)
	{
		return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
	}
}

// Microsoft's _vsnprintf: the answers platform_text.h gives (the length when it fits; the size, with no 0, when it just fits; -1 when it does not)
int _vsnprintf(char *buffer, size_t size, const char *format, va_list arguments)
{
	// a second copy of the arguments, in case the text has to be made a second time
	va_list again;
	va_copy(again, arguments);

	const int length = vsnprintf(buffer, size, format, arguments);

	if (length < 0)
	{
		// a format the C library can't use
		va_end(again);
		return -1;
	}

	if ((size_t)length < size)
	{
		// it fitted, with its 0 after it: the same bytes and the same answer as Microsoft's
		va_end(again);
		return length;
	}

	// It didn't fit with its 0. C's vsnprintf has put a 0 in the last byte, where Microsoft's puts the text's next byte. So make the whole text
	// again, in room of its own, and copy its first size bytes, with no 0 after them.
	std::vector<char> whole((size_t)length + 1);
	vsnprintf(whole.data(), whole.size(), format, again);
	va_end(again);

	if (size > 0)
	{
		memcpy(buffer, whole.data(), size);
	}

	// exactly size long answers its length; longer answers -1
	return ((size_t)length == size) ? length : -1;
}

// Microsoft's _snprintf, through _vsnprintf
int _snprintf(char *buffer, size_t size, const char *format, ...)
{
	va_list arguments;
	va_start(arguments, format);
	const int answer = _vsnprintf(buffer, size, format, arguments);
	va_end(arguments);
	return answer;
}

// Microsoft's _snprintf_s: always ends what it wrote with a 0; stops the program for a size that cannot hold even that
int _snprintf_s(char *buffer, size_t size, size_t count, const char *format, ...)
{
	if (buffer == NULL || size == 0)
	{
		// no room even for the 0: Microsoft's C library ends the program here
		abort();
	}

	// the most bytes of text that may be written before the 0
	const size_t most = (count == _TRUNCATE || count >= size) ? size - 1 : count;

	va_list arguments;
	va_start(arguments, format);
	const int length = vsnprintf(buffer, most + 1, format, arguments);
	va_end(arguments);

	if (length < 0)
	{
		// a format the C library can't use
		buffer[0] = '\0';
		return -1;
	}

	if ((size_t)length <= most)
	{
		// it fitted, with its 0 after it
		return length;
	}

	// It was cut. vsnprintf has written the first "most" bytes and a 0, as Microsoft's does when it's allowed to cut: with _TRUNCATE, or
	// with a count smaller than the room.
	if (count == _TRUNCATE || count < size)
	{
		return -1;
	}

	// Not allowed to cut, and it didn't fit: Microsoft's C library empties the text and ends the program
	buffer[0] = '\0';
	abort();
}

// Microsoft's _stricmp: A to Z count as a to z, every other byte is itself
int _stricmp(const char *first, const char *second)
{
	const unsigned char *a = (const unsigned char *)first;
	const unsigned char *b = (const unsigned char *)second;

	for (;;)
	{
		const int ca = LowerAscii(*a++);
		const int cb = LowerAscii(*b++);

		if (ca != cb || ca == 0)
		{
			return ca - cb;
		}
	}
}

// The older name of _stricmp
int stricmp(const char *first, const char *second)
{
	return _stricmp(first, second);
}

// Microsoft's _strnicmp: the same for at most count bytes
int _strnicmp(const char *first, const char *second, size_t count)
{
	const unsigned char *a = (const unsigned char *)first;
	const unsigned char *b = (const unsigned char *)second;

	for (; count > 0; count--)
	{
		const int ca = LowerAscii(*a++);
		const int cb = LowerAscii(*b++);

		if (ca != cb || ca == 0)
		{
			return ca - cb;
		}
	}

	return 0;
}
