// main_posix.cpp: the game's way in on a POSIX system (Linux, BSD, macOS). Written 2026-12-15 for the AvP port.
//
// WHAT IT DOES. A POSIX program is handed its words one by one (argv). The game reads its switches from ONE line, the way Windows hands it
// to WinMain: everything after the program's name, words split by spaces. So this joins the words into that line, the way Windows writes
// it, and runs the game (Game_Main, game_main.h), which is the same code on every system. What the game gives back is the program's exit
// code, as on Windows.
//
// THE LINE, AS WINDOWS WRITES IT: one space between words; a word that holds a space or a tab, or is empty, between double quotation
// marks. The game reads quotation marks as letters, as it always has on Windows (command_line_word.h), so such a word reaches it as it
// would there. Nothing else is changed.
//
// THE WORDS COME FROM OUTSIDE (Tao 3). Windows never hands a program a line longer than 32767 letters, and the game's readers were written
// for that, so a longer line is refused here, before the game sees any of it, with a line on stderr and exit code 2. Nothing else is
// refused here: every word is read by the game's own readers, as on Windows.

#include <stdio.h>
#include <string>
#include <vector>
#include "game_main.h"
#include "platform_sound_posix.h"

// The longest command line Windows hands a program, in letters, not counting its end
static const size_t kLongestCommandLine = 32766;

// Joins argv[1] to argv[argc - 1] into one line, as Windows writes it (above). False if the line would be longer than Windows allows.
static bool JoinTheWords(int argc, char **argv, std::string *line)
{
	line->clear();

	for (int each = 1; each < argc; each++)
	{
		const std::string word = argv[each] ? argv[each] : "";
		bool const quoted = word.empty() || word.find_first_of(" \t") != std::string::npos;

		if (each > 1)
		{
			*line += ' ';
		}

		if (quoted)
		{
			*line += '"';
		}

		*line += word;

		if (quoted)
		{
			*line += '"';
		}

		if (line->size() > kLongestCommandLine)
		{
			return false;
		}
	}

	return true;
}

// The program's start: joins the words into the one line Windows would give (refused, with exit code 2, when it is longer than Windows allows), chooses the sound system, and runs the game, whose answer is the exit code
int main(int argc, char **argv)
{
	std::string line;

	if (!JoinTheWords(argc, argv, &line))
	{
		fprintf(stderr, "AvPx: the command line is longer than the %u letters Windows allows, so the game doesn't start\n",
			(unsigned)kLongestCommandLine);
		return 2;
	}

	// What OpenAL Soft plays through is chosen before the game makes its first sound call: it cannot be changed after (platform_sound_posix.h)
	PlatformSound_ChooseDriver(line);

	// The game is handed a line it may write into, as WinMain's is
	std::vector<char> writable(line.begin(), line.end());
	writable.push_back('\0');

	return Game_Main(writable.data());
}
