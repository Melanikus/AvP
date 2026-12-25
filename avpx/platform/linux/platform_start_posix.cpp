// platform_start_posix.cpp: how the game starts on POSIX. Written 2026-12-15 for the AvP port (proof of concept).
//
// Windows starts the game at WinMain, with its command line as one line of text. Here main joins its arguments into that one line, as Windows' own line has
// them (an argument that holds a space is put in double quotes), and calls the game's start. In winmain.cpp the start is still called WinMain; the stand-in
// windows.h makes that name AvpxGameMain on this system, so winmain.cpp does not change.

#include <windows.h>

#include <string.h>

#include <string>
#include <vector>

// The game's start as winmain.cpp names it on this system
extern int AvpxGameMain(HINSTANCE instance, HINSTANCE previous, LPTSTR commandLine, int show);

// Not built (cmake builds main_posix.cpp instead): joins the words into one line and calls the game's start
int main(int argc, char **argv)
{
	std::string line;

	for (int at = 1; at < argc; at++)
	{
		bool const quote = strchr(argv[at], ' ') != NULL;

		if (at > 1)
		{
			line += ' ';
		}

		if (quote)
		{
			line += '"';
		}

		line += argv[at];

		if (quote)
		{
			line += '"';
		}
	}

	// the game's start takes the line as writable text, as Windows gives it
	std::vector<char> text(line.begin(), line.end());

	text.push_back(0);
	return AvpxGameMain(NULL, NULL, text.data(), 0);
}
