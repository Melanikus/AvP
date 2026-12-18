// The test for avpx/engine/text/command_line_word.h, which reads the switches on the command line as whole words. Written 2026-11-04 by Melanikus for
// the AvP port.
// Modified 2026-11-08 by Melanikus for the AvP port:
//   finding a switch, the word after a switch, and the -l switch (LEVEL-SWITCH-1, SWITCH-WORDS-1)
// Modified 2026-12-06 for the AvP port:
//   a switch's number read whole (WholeNumbers)
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It uses no files, no graphics card
// and none of the game.

#include <stdio.h>
#include <string.h>

#include <string>

#include "command_line_word.h"

static int checksFailed = 0;

static void Check(bool good, const char *what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what);

	if (!good)
	{
		checksFailed++;
	}
}

static void Check(bool good, std::string const &what)
{
	Check(good, what.c_str());
}

static void WholeWords()
{
	Check(CommandLineHasWord("-dev", "-dev"), "the word alone");
	Check(CommandLineHasWord("-windowed -dev", "-dev"), "the word at the end");
	Check(CommandLineHasWord("-dev -windowed", "-dev"), "the word at the start");
	Check(CommandLineHasWord("-a\t-dev\t-b", "-dev"), "tabs count as spaces");

	Check(!CommandLineHasWord("", "-dev"), "an empty line has nothing on it");
	Check(!CommandLineHasWord("-windowed", "-dev"), "another switch isn't it");
	Check(!CommandLineHasWord("-developer", "-dev"), "not the start of a longer word");
	Check(!CommandLineHasWord("c:\\games-dev", "-dev"), "not the end of a longer word");
	Check(!CommandLineHasWord("c:\\games-dev\\x", "-dev"), "not the middle of a longer word");
	Check(!CommandLineHasWord("-de", "-dev"), "a line cut short isn't it, and isn't read past its end");

	Check(CommandLineHasWord("-developer c:\\games-dev -dev", "-dev"), "found after two that only look like it");

	Check(!CommandLineHasWord(0, "-dev"), "no line at all");
	Check(!CommandLineHasWord("-dev", 0), "no word at all");
	Check(!CommandLineHasWord("-dev", ""), "an empty word isn't on any line");

	// Every plain switch is read this way now (winmain.cpp)
	Check(CommandLineHasWord("-dev -w", "-w"), "-w as a word");
	Check(!CommandLineHasWord("-windowed", "-w"), "a switch starting -w isn't -w");
	Check(!CommandLineHasWord("-n arena-server", "-server"), "a level's name ending -server doesn't start a server");
}

// Where CommandLineFindSwitch says the switch is, counted from the start of the line, or -1 if it says it isn't there
static int FoundAt(const char *line, const char *name)
{
	const char *const found = CommandLineFindSwitch(line, name);
	return found ? (int)(found - line) : -1;
}

static void Switches()
{
	Check(FoundAt("-dev -shadowlights=12", "-shadowlights=") == 5, "a switch with its number after its '='");
	Check(FoundAt("-shadowlights=", "-shadowlights=") == 0, "with no number: what's after it is for the caller to check");
	Check(FoundAt("-shadowlights=1 -shadowlights=2", "-shadowlights=") == 0, "only the first one counts");
	Check(FoundAt("x-shadowlights=12", "-shadowlights=") == -1, "it has to start its word");
	Check(FoundAt("-shadowlights", "-shadowlights=") == -1, "a word that stops short of the '=' isn't it");
	Check(FoundAt("-shadow -lights=", "-shadowlights=") == -1, "and a match never runs on into the next word");

	Check(FoundAt("-w -keptsnap", "-keptsnap") == 3, "a plain switch as a word");
	Check(FoundAt("-keptsnapfar", "-keptsnap") == -1, "a plain switch isn't the start of a longer one");
	Check(FoundAt("-keptsnapfar", "-keptsnapfar") == 0, "and the longer one is itself");
	Check(FoundAt("-staticcomparedrop", "-staticcompare") == -1, "-staticcompare isn't inside -staticcomparedrop");
	Check(FoundAt("-shadowlights=12", "-shadowlights") == -1, "a plain name isn't the start of one with a number");

	Check(FoundAt(0, "-dev") == -1, "no line at all");
	Check(FoundAt("-dev", 0) == -1, "no name at all");
	Check(FoundAt("-dev", "") == -1, "an empty name isn't on any line");
}

static void WordByWord()
{
	const char *const line = "  -a\t-bb  ";
	const char *at = line;
	const char *start = 0;
	size_t length = 0;

	bool const first = CommandLineNextWord(&at, &start, &length);
	Check(first && start == line + 2 && length == 2, "the first word, after the spaces in front of it");

	bool const second = CommandLineNextWord(&at, &start, &length);
	Check(second && start == line + 5 && length == 3, "the next word, after a tab");

	Check(!CommandLineNextWord(&at, &start, &length), "and then no more, with only spaces left");
	Check(!CommandLineNextWord(&at, &start, &length), "asked again, still no more, and nothing past the end is read");

	const char *empty = "";
	Check(!CommandLineNextWord(&empty, &start, &length), "an empty line has no words");

	const char *missing = 0;
	Check(!CommandLineNextWord(&missing, &start, &length), "no line at all has no words");
	Check(!CommandLineNextWord(0, &start, &length), "nowhere to start from");

	Check(CommandLineWordIs("-n", 2, "-n"), "a word is itself");
	Check(!CommandLineWordIs("-noshadows", 10, "-n"), "a longer word isn't");
	Check(!CommandLineWordIs("-n", 2, "-N"), "capitals count");
	Check(!CommandLineWordIs("-n", 1, "-n"), "a shorter word isn't");
	Check(!CommandLineWordIs(0, 2, "-n"), "no word at all");
	Check(!CommandLineWordIs("-n", 2, 0), "nothing to compare it with");
}

// What CommandLineWordAfter gives for line, with room bytes to put the word in. word gets what it put there.
static CommandLineWordAfterAnswer After(const char *line, size_t room, std::string *word)
{
	char out[64];
	memset(out, 'z', sizeof(out)); // anything left in it that isn't an end marker shows up
	out[sizeof(out) - 1] = 0;

	const CommandLineWordAfterAnswer answer = CommandLineWordAfter(line, "-n", out, room);
	*word = out;
	return answer;
}

static void TheWordAfter()
{
	std::string word;

	Check(After("-n derelict", 64, &word) == kWordAfterFound && word == "derelict", "the word after the switch");
	Check(After("-w -n derelict -dev", 64, &word) == kWordAfterFound && word == "derelict", "with other switches either side");
	Check(After("-n \t derelict", 64, &word) == kWordAfterFound && word == "derelict", "however many spaces and tabs come between");
	Check(After("-n first -n second", 64, &word) == kWordAfterFound && word == "first", "only the first one counts, as it did with strstr");

	Check(After("-n", 64, &word) == kWordAfterNothing && word.empty(), "nothing after it, and out is left empty");
	Check(After("-dev -n   ", 64, &word) == kWordAfterNothing && word.empty(), "only spaces after it");

	Check(After("-noshadows derelict", 64, &word) == kWordAfterNoSwitch && word.empty(), "a longer switch starting -n isn't -n");
	Check(After("x-n derelict", 64, &word) == kWordAfterNoSwitch, "nor is a word ending -n");
	Check(After("-N derelict", 64, &word) == kWordAfterNoSwitch, "nor -N");
	Check(After("", 64, &word) == kWordAfterNoSwitch, "an empty line");
	Check(After(0, 64, &word) == kWordAfterNoSwitch && word.empty(), "no line at all, and out is left empty");

	// Room for four letters and the end marker
	Check(After("-n abcd", 5, &word) == kWordAfterFound && word == "abcd", "a word that just fits");
	Check(After("-n abcde", 5, &word) == kWordAfterTooLong && word.empty(), "one letter more is refused whole, not cut short, and out is left empty");
	Check(After("-n a", 0, &word) == kWordAfterTooLong, "no room at all");

	Check(CommandLineWordAfter("-n derelict", "-n", 0, 64) == kWordAfterTooLong, "nowhere to put it");
	Check(CommandLineWordAfter("-n derelict", 0, 0, 0) == kWordAfterNoSwitch, "no switch to look for");
}

static void TheLoadSwitch()
{
	Check(CommandLineLoadAsks("-l", 'a'), "-l on its own asks for aliens");
	Check(!CommandLineLoadAsks("-l", 'm'), "and nothing else");
	Check(CommandLineLoadAsks("-lmp", 'm') && CommandLineLoadAsks("-lmp", 'p'), "letters after it ask for those kinds");
	Check(!CommandLineLoadAsks("-lmp", 'a'), "and not for aliens, when it has letters");
	Check(CommandLineLoadAsks("-la -w -lq", 'a') && CommandLineLoadAsks("-la -w -lq", 'q'), "every -l counts");

	Check(!CommandLineLoadAsks("-lights", 'h') && !CommandLineLoadAsks("-lights", 't') && !CommandLineLoadAsks("-lights", 's'),
		"a longer switch starting -l, with a letter that names no kind, asks for nothing");
	Check(!CommandLineLoadAsks("-lza", 'a'), "one letter that names nothing and the whole word isn't -l");
	Check(!CommandLineLoadAsks("x-lm", 'm'), "-l inside a word isn't -l");
	Check(!CommandLineLoadAsks("-L", 'a') && !CommandLineLoadAsks("-Lm", 'm'), "nor is -L");
	Check(!CommandLineLoadAsks("-dev -w", 'a'), "a line with no -l asks for nothing");
	Check(!CommandLineLoadAsks(0, 'a'), "no line at all asks for nothing");
	Check(!CommandLineLoadAsks("-l", 0) && !CommandLineLoadAsks("-la", 0), "the end marker isn't a kind");

	for (const char *letter = kCommandLineLoadLetters; *letter; letter++)
	{
		std::string const asked = std::string("-l") + *letter;
		Check(CommandLineLoadAsks(asked.c_str(), *letter), asked + " asks for its kind");
	}

	Check(CommandLineLoadWordsNotRead("-lights -lza -w") == 2, "the words starting -l that aren't -l are counted, for the log");
	Check(CommandLineLoadWordsNotRead("-l -lmp x-lz -dev") == 0, "real -l words aren't, and nor is a word with -l inside it");
	Check(CommandLineLoadWordsNotRead(0) == 0, "no line at all has none");

	Check(CommandLineIsLoadWord("-lmp", 4), "-lmp is an -l");
	Check(!CommandLineIsLoadWord("-l\0a", 4), "an end marker inside the word isn't a letter that names a kind");
	Check(!CommandLineIsLoadWord("-", 1), "a word too short to be -l");
	Check(!CommandLineIsLoadWord("-k", 2), "-k isn't -l");
	Check(!CommandLineIsLoadWord(0, 2), "no word at all");
}

// What CommandLineWholeNumber makes of the digits: the number, or -1 when it refuses them. A refusal must also leave the number at 0.
static long NumberOf(const char *digits)
{
	long number = 12345;
	bool const read = CommandLineWholeNumber(digits, &number);

	if (!read && number != 0)
	{
		return -2;
	}

	return read ? number : -1;
}

// A switch's number, read whole (added 2026-12-06 for the AvP port: the sun's launch words read "3x" as 3 and "" as 0)
static void WholeNumbers()
{
	Check(NumberOf("3") == 3, "a number alone");
	Check(NumberOf("0") == 0, "0 is a number");
	Check(NumberOf("86400") == 86400, "a number of several digits");
	Check(NumberOf("0530") == 530, "noughts in front are only digits");
	Check(NumberOf("12 -dev") == 12, "the number ends at a space");
	Check(NumberOf("12\t-dev") == 12, "or at a tab");
	Check(NumberOf("999999999") == 999999999, "nine nines is the most");

	Check(NumberOf("") == -1, "no digit at all is refused, not read as 0");
	Check(NumberOf(" 3") == -1, "a space before the digits is refused");
	Check(NumberOf("3x") == -1, "a letter after the digits is refused, not read as 3");
	Check(NumberOf("3.5") == -1, "a fraction is refused");
	Check(NumberOf("3,5") == -1, "and so is a decimal comma");
	Check(NumberOf("-1") == -1, "a minus is refused");
	Check(NumberOf("+1") == -1, "and so is a plus");
	Check(NumberOf("x3") == -1, "a letter first is refused");
	Check(NumberOf("1000000000") == -1, "ten digits are past the most");
	Check(NumberOf("99999999999999999999999") == -1, "and a number past what a long holds is refused, not cut short");

	long number = 7;
	Check(!CommandLineWholeNumber(0, &number) && number == 0, "no digits at all");
	Check(!CommandLineWholeNumber("3", 0), "nowhere to put the number");

	// as the launch words read them, straight after the switch's name
	const char *const line = "-dev -renderair=3x -rendersunday=60";
	const char *const air = CommandLineFindSwitch(line, "-renderair=");
	const char *const day = CommandLineFindSwitch(line, "-rendersunday=");

	Check(air && !CommandLineWholeNumber(air + strlen("-renderair="), &number), "-renderair=3x on a line is refused");
	Check(day && CommandLineWholeNumber(day + strlen("-rendersunday="), &number) && number == 60, "and -rendersunday=60 after it is read");
	const char *const alone = CommandLineFindSwitch("-renderair=", "-renderair=");

	Check(alone && !CommandLineWholeNumber(alone + strlen("-renderair="), &number), "-renderair= at the end of the line is refused");
}

int main()
{
	WholeWords();
	Switches();
	WordByWord();
	TheWordAfter();
	TheLoadSwitch();
	WholeNumbers();

	if (checksFailed)
	{
		printf("FAILED: %d checks\n", checksFailed);
		return 1;
	}

	printf("all command line checks passed\n");
	return 0;
}
