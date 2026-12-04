// A test of the dedicated server's switch, -dedicatedserver (server_switch.h). Written 2026-12-04 for the AvP port.
//
// WHAT IT IS FOR
//
// A dedicated server's game runs no developer tool, and turns on only the render seam's moves that were proven to make a game that draws
// nothing play exactly as a drawn one. Both halves are the kind of rule that is easy to break later without noticing: someone adds a new
// tool that reads -dev for itself, or changes what one of the proven switches turns on in winmain.cpp and not in server_switch.cpp.
//
// WHAT IT TESTS
//   - THE LIST: the server turns on exactly the proven switches, each named here with the measure that proved it.
//   - THE FLAGS: for each of them, winmain.cpp's own block (the one a game with -dev runs) is read, and every flag it turns on is noted.
//     Then ServerSwitch_TurnOnTheProvenMoves runs, here, on flags of this test's own, and must turn on exactly those, no more, no less.
//   - NOTHING ELSE: server_switch.cpp's code names none of the test harness's switches or the controls (a fixed frame time, skipping the
//     drawing, saved screens, compares, the -render...wrong controls, the developer tools, Hudson).
//   - -DEV REFUSED: CommandLineAsksForDev (command_line_word.h) says no to -dev with the server's word, and yes without it.
//   - ONE READER: no file of the game's code (3dc, win32) but command_line_word.h has a text starting "-dev in it ("-dev", "-dev=",
//     "-dev followed by a space, ...), so every reader of -dev goes through
//     CommandLineAsksForDev, and a new developer tool that reads -dev by itself fails this test.
//   - WINMAIN: DevMode and the server's word are read as described, and the moves are turned on from there only.
//   - THE FRAME RATE: ServerSwitch_HoldToTheFrameRate, run on a clock of this test's own, holds the frames to 60 a second, makes up a
//     late frame, and starts again after a very late one; winmain.cpp turns it on in the server's block only, and calls it at the end
//     of every frame.
//
// WHAT IT DOESN'T: run the game. That the moves make a game that draws nothing play as a drawn one is what each move's own pair of runs
// proved; this checks that the server turns on those same moves.
//
// None of the game runs here but server_switch.cpp: the test reads the game's source (/FC makes __FILE__ the whole path of this file,
// which is how the source is found).
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <stdio.h>
#include <string>
#include <vector>
#include "command_line_word.h"
#include "game_clock.h"
#include "server_switch.h"

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("%s  %s\n", good ? "ok    " : "FAILED", what.c_str());
	checksFailed += good ? 0 : 1;
}

// ---- The flags server_switch.cpp turns on: the test's own, so nothing of the game is needed

bool RenderSeam_RoomsInTheTick = false;
bool RenderSeam_WaterInTheTick = false;
bool RenderSeam_LightsInTheTick = false;
bool RenderSeam_ModelsInTheTick = false;
bool RenderSeam_ParticlesInTheTick = false;
bool RenderSeam_GunInTheTick = false;
bool RenderSeam_FireInTheTick = false;
bool RenderSeam_PlayerRandom = false;
bool RenderSeam_FixedDetail = false;

static bool drawingRingOn = false;

void FastRandom_DrawingRingOn(bool on)
{
	drawingRingOn = on;
}

// The game's clock, the test's own: it moves only when the hold sleeps (by the milliseconds asked) or the test says a frame took time
static int64_t const kCountsEachSecond = 600000;   // 10000 counts a frame at 60 a second, 600 a millisecond
static int64_t clockNow = 1000000;
static int sleeps = 0;

void GameClock_Counter(int64_t *count)
{
	*count = clockNow;
}

void GameClock_CounterPerSecond(int64_t *countsPerSecond)
{
	*countsPerSecond = kCountsEachSecond;
}

void GameClock_Sleep(uint32_t milliseconds)
{
	sleeps++;
	clockNow += kCountsEachSecond / 1000 * milliseconds;
}

// Each flag by the name winmain.cpp's blocks give it. The drawing's own ring is turned on by a call there, so it has a name of its own.
static char const kDrawingRing[] = "FastRandom_DrawingRingOn(true)";

static std::map<std::string, bool *> const kFlags =
{
	{ "RenderSeam_RoomsInTheTick", &RenderSeam_RoomsInTheTick },
	{ "RenderSeam_WaterInTheTick", &RenderSeam_WaterInTheTick },
	{ "RenderSeam_LightsInTheTick", &RenderSeam_LightsInTheTick },
	{ "RenderSeam_ModelsInTheTick", &RenderSeam_ModelsInTheTick },
	{ "RenderSeam_ParticlesInTheTick", &RenderSeam_ParticlesInTheTick },
	{ "RenderSeam_GunInTheTick", &RenderSeam_GunInTheTick },
	{ "RenderSeam_FireInTheTick", &RenderSeam_FireInTheTick },
	{ "RenderSeam_PlayerRandom", &RenderSeam_PlayerRandom },
	{ "RenderSeam_FixedDetail", &RenderSeam_FixedDetail },
	{ kDrawingRing, &drawingRingOn },
};

// ---- Reading the source

// The top of the repository: the folder above tests/, from this file's own whole path
static std::filesystem::path Top()
{
	return std::filesystem::path(__FILE__).parent_path().parent_path();
}

// A file's text with its line ends as \n alone, or nothing if it can't be read
static std::string ReadFile(const std::filesystem::path &path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	std::string plain;

	for (char c : all.str())
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

static std::string ReadSourceFile(const char *name)
{
	return ReadFile(Top() / name);
}

static bool Has(const std::string &text, const std::string &what)
{
	return text.find(what) != std::string::npos;
}

static int CountOf(const std::string &text, const std::string &what)
{
	int count = 0;

	for (std::string::size_type at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

// The text with its comments taken out (// to the end of its line, and /* to */), for a check that a word is NOT in the code: a comment
// that names the word mustn't count. It doesn't know string literals, and the code it reads (server_switch.cpp) has none.
static std::string CodeOnly(const std::string &text)
{
	std::string code;
	std::string::size_type i = 0;

	while (i < text.size())
	{
		if (text.compare(i, 2, "//") == 0)
		{
			std::string::size_type const lineEnd = text.find('\n', i);
			i = lineEnd == std::string::npos ? text.size() : lineEnd;   // the line break itself is kept
		}
		else if (text.compare(i, 2, "/*") == 0)
		{
			std::string::size_type const commentEnd = text.find("*/", i + 2);
			i = commentEnd == std::string::npos ? text.size() : commentEnd + 2;
		}
		else
		{
			code += text[i];
			i++;
		}
	}

	return code;
}

// The block that follows a line of code: from the first { after it to the } that closes it, or nothing if the line isn't there once or
// the braces don't close
static std::string BlockAfter(const std::string &text, const std::string &line)
{
	std::string::size_type const at = text.find(line);

	if (at == std::string::npos || text.find(line, at + 1) != std::string::npos)
	{
		return "";
	}

	std::string::size_type const open = text.find('{', at + line.size());

	if (open == std::string::npos)
	{
		return "";
	}

	int depth = 0;

	for (std::string::size_type i = open; i < text.size(); i++)
	{
		depth += text[i] == '{' ? 1 : (text[i] == '}' ? -1 : 0);

		if (depth == 0)
		{
			return text.substr(open, i - open + 1);
		}
	}

	return "";
}

// The flags a block of winmain.cpp turns on: every "RenderSeam_<name> = true;" in it, and the drawing's ring when it calls for it
static std::set<std::string> FlagsTurnedOnIn(const std::string &block)
{
	std::set<std::string> flags;
	std::regex const set("(RenderSeam_[A-Za-z]+)\\s*=\\s*true\\s*;");

	for (std::sregex_iterator it(block.begin(), block.end(), set), end; it != end; ++it)
	{
		flags.insert((*it)[1].str());
	}

	if (std::regex_search(block, std::regex("FastRandom_DrawingRingOn\\(\\s*true\\s*\\)")))
	{
		flags.insert(kDrawingRing);
	}

	return flags;
}

static std::string Names(const std::set<std::string> &names)
{
	std::string words;

	for (const std::string &name : names)
	{
		words += (words.empty() ? "" : ", ") + name;
	}

	return words.empty() ? "none" : words;
}

// ---- The checks

// The proven switches, each with the measure that proved it: a pair of runs on one PC, drawn against not drawn, compared frame by frame
// with the sim checksum, equal with the move and parted without it (the numbers are the rows of the project's desync table)
static std::vector<std::string> const kProven =
{
	"-renderownrandom",           // rows 2b and 4
	"-renderroomsinthetick",      // row 5
	"-renderwaterinthetick",      // row 6
	"-renderlightsinthetick",     // row 7
	"-rendermodelsinthetick",     // row 12
	"-renderparticlesinthetick",  // rows 8, 11 and 13
	"-rendergunintick",           // rows 14 and 21
	"-renderfireinthetick",       // row 16
	"-renderplayerrandom",        // row 17
	"-renderfixeddetail",         // row 18
};

static void TheList()
{
	std::set<std::string> const wanted(kProven.begin(), kProven.end());
	std::set<std::string> listed;

	for (int i = 0; i < ServerSwitch_TheProvenSwitchCount; i++)
	{
		listed.insert(ServerSwitch_TheProvenSwitches[i]);
	}

	Check(ServerSwitch_TheProvenSwitchCount == (int)kProven.size(), "THE LIST: the server's list has " + std::to_string(kProven.size()) +
		" switches, as many as were proven (it has " + std::to_string(ServerSwitch_TheProvenSwitchCount) + ")");
	Check(listed == wanted, "THE LIST: and they are the proven ones, each once (listed: " + Names(listed) + ")");
	Check(std::string(ServerSwitch_Word) == "-dedicatedserver", "THE LIST: the server's word is -dedicatedserver");
	Check(std::string(ServerSwitch_Word) != "-server", "THE LIST: not -server, the 1999 game's word for hosting a game started from a lobby");
}

static void TheFlags()
{
	std::string const winmain = ReadSourceFile("3dc/avp/win95/winmain.cpp");
	Check(winmain.size() > 50000, "THE FLAGS: winmain.cpp was found and read");

	std::set<std::string> wanted;

	for (const std::string &name : kProven)
	{
		std::string const block = BlockAfter(winmain, "if (devSwitch(\"" + name + "\"))");
		std::set<std::string> const flags = FlagsTurnedOnIn(block);
		Check(!block.empty() && !flags.empty(), "THE FLAGS: winmain.cpp has one block for " + name + ", and it turns on " + Names(flags));
		wanted.insert(flags.begin(), flags.end());
	}

	for (const std::string &flag : wanted)
	{
		Check(kFlags.count(flag) == 1, "THE FLAGS: " + flag + " is one this test can watch (if not, add it to kFlags and to its flags above)");
	}

	for (const auto &flag : kFlags)
	{
		*flag.second = false;
	}

	ServerSwitch_TurnOnTheProvenMoves();

	std::set<std::string> turnedOn;

	for (const auto &flag : kFlags)
	{
		if (*flag.second)
		{
			turnedOn.insert(flag.first);
		}
	}

	Check(turnedOn == wanted, "THE FLAGS: ServerSwitch_TurnOnTheProvenMoves turns on exactly what those blocks do (" + Names(turnedOn) +
		"; the blocks: " + Names(wanted) + ")");
}

static void NothingElse()
{
	std::string const code = CodeOnly(ReadSourceFile("3dc/server_switch.cpp"));
	Check(Has(code, "ServerSwitch_TurnOnTheProvenMoves"), "NOTHING ELSE: server_switch.cpp was found and read");

	for (const char *word : { "Wrong", "SkipDrawing", "FixedTime", "DetailMinimal", "Screen", "Compare", "Draws", "DropCheck", "DropSurface",
		"DropLight", "RenderSeam_New", "HeadlessControl", "DevMode", "Hudson", "SimChecksum", "SimNudge" })
	{
		Check(!Has(code, word), std::string("NOTHING ELSE: server_switch.cpp's code names nothing with ") + word + " in it");
	}
}

static void DevRefused()
{
	Check(CommandLineAsksForDev("-dev"), "-DEV REFUSED: -dev alone asks for the developer tools");
	Check(CommandLineAsksForDev("-w -dev -hudson"), "-DEV REFUSED: and with other switches beside it");
	Check(!CommandLineAsksForDev("-dev -dedicatedserver"), "-DEV REFUSED: not with the server's word after it");
	Check(!CommandLineAsksForDev("-dedicatedserver -dev -hudson"), "-DEV REFUSED: nor before it, whatever else is asked for");
	Check(!CommandLineAsksForDev("-dedicatedserver\t-dev"), "-DEV REFUSED: tabs count as spaces");
	Check(CommandLineAsksForDev("-dev -server"), "-DEV REFUSED: the lobby's -server is another word, and refuses nothing");
	Check(CommandLineAsksForDev("-dev -dedicatedserverx"), "-DEV REFUSED: a longer word isn't the server's");
	Check(!CommandLineAsksForDev("-dedicatedserver"), "-DEV REFUSED: the server's word alone asks for nothing");
	Check(!CommandLineAsksForDev(""), "-DEV REFUSED: an empty line asks for nothing");
	Check(!CommandLineAsksForDev(0), "-DEV REFUSED: nor does no line at all");
	Check(CommandLineRefusesDev("-dedicatedserver -dev"), "-DEV REFUSED: and the refusal is known, for its log line");
	Check(!CommandLineRefusesDev("-dev"), "-DEV REFUSED: with no server's word nothing is refused");
	Check(!CommandLineRefusesDev("-dedicatedserver"), "-DEV REFUSED: nor with no -dev");
}

static void OneReader()
{
	int looked = 0;
	std::vector<std::string> readers;

	for (const char *folder : { "3dc", "win32" })
	{
		for (const auto &entry : std::filesystem::recursive_directory_iterator(Top() / folder))
		{
			std::string const extension = entry.path().extension().string();

			if (!entry.is_regular_file() || (extension != ".c" && extension != ".cpp" && extension != ".h" && extension != ".hpp" &&
				extension != ".inl"))
			{
				continue;
			}

			looked++;

			if (Has(ReadFile(entry.path()), "\"-dev"))   // the opening quote only: "-dev", "-dev=" and "-dev with a space all count
			{
				readers.push_back(std::filesystem::relative(entry.path(), Top()).generic_string());
			}
		}
	}

	std::string found;

	for (const std::string &reader : readers)
	{
		found += (found.empty() ? "" : ", ") + reader;
	}

	Check(looked > 300, "ONE READER: the game's code was found and read (" + std::to_string(looked) + " files)");
	Check(readers.size() == 1 && readers[0] == "3dc/command_line_word.h", "ONE READER: only command_line_word.h has a text starting \"-dev in it, so every "
		"reader asks CommandLineAsksForDev (found in: " + found + ")");
}

// winmain.cpp is read as it is, comments and all: it has string literals, which CodeOnly doesn't know, and none of the lines looked for
// here is in a comment
static void Winmain()
{
	std::string const winmain = ReadSourceFile("3dc/avp/win95/winmain.cpp");
	Check(Has(winmain, "DevMode = CommandLineAsksForDev(command_line) ? 1 : 0;"), "WINMAIN: DevMode is read through CommandLineAsksForDev");

	std::string const server = BlockAfter(winmain, "if (CommandLineHasWord(command_line, ServerSwitch_Word))");
	Check(Has(server, "ServerSwitch_TurnOnTheProvenMoves();"), "WINMAIN: the server's word turns on the proven moves");
	Check(Has(server, "CommandLineRefusesDev(command_line)"), "WINMAIN: and logs a refused -dev");

	// No Direct3D: the same flag -renderheadless turns on, and never its control
	std::string const headless = BlockAfter(winmain, "if (devSwitch(\"-renderheadless\"))");
	Check(Has(server, "Headless = true;") && Has(headless, "Headless = true;") && !Has(server, "HeadlessControl"),
		"WINMAIN: the server makes no Direct3D device, as -renderheadless does with -dev, and without its control");
	Check(winmain.find("DevMode = CommandLineAsksForDev") < winmain.find("if (CommandLineHasWord(command_line, ServerSwitch_Word))"),
		"WINMAIN: after DevMode is read, so the log says the tools are off before it says what's on");

	int calls = 0;

	for (const char *folder : { "3dc", "win32" })
	{
		for (const auto &entry : std::filesystem::recursive_directory_iterator(Top() / folder))
		{
			if (entry.is_regular_file() && entry.path().extension() == ".cpp")
			{
				calls += CountOf(ReadFile(entry.path()), "ServerSwitch_TurnOnTheProvenMoves();");
			}
		}
	}

	Check(calls == 1, "WINMAIN: the moves are turned on from there only (" + std::to_string(calls) + " call)");
}

static void TheFrameRate()
{
	long long const frame = kCountsEachSecond / kServerSwitchFramesPerSecond;
	Check(kServerSwitchFramesPerSecond == 60 && frame == 10000, "THE FRAME RATE: 60 frames a second");

	// The rule itself
	Check(ServerSwitch_NextFrameDue(0, 0, 100) == 100, "THE FRAME RATE: the next frame is due a frame after this one was");
	Check(ServerSwitch_NextFrameDue(100, 150, 100) == 200 && ServerSwitch_NextFrameDue(100, 300, 100) == 200,
		"THE FRAME RATE: counted from when this one was due, so a frame late by up to a frame more is made up by the next");
	Check(ServerSwitch_NextFrameDue(100, 301, 100) == 301,
		"THE FRAME RATE: later than that (a level loading) starts the count again from now, with no burst of frames to catch up");

	// The hold, on the test's clock: 60 frames that take no time of their own take a second, to within one sleep
	int64_t const start = clockNow;

	for (int i = 0; i < 60; i++)
	{
		ServerSwitch_HoldToTheFrameRate();
	}

	int64_t const second = clockNow - start;
	Check(second >= kCountsEachSecond && second < kCountsEachSecond + kCountsEachSecond / 1000,
		"THE FRAME RATE: 60 empty frames take a second, not less (" + std::to_string(second) + " counts of " + std::to_string(kCountsEachSecond) + ")");

	// A frame that took half a frame of its own: the hold waits only for the rest
	clockNow += frame / 2;
	sleeps = 0;
	ServerSwitch_HoldToTheFrameRate();
	Check(sleeps >= 8 && sleeps <= 9, "THE FRAME RATE: a frame that took half a frame waits about half a frame (" + std::to_string(sleeps) + " sleeps of a millisecond)");

	// A frame that took five frames' time: no wait, and no burst after it, as the count starts again from then
	clockNow += 5 * frame;
	sleeps = 0;
	ServerSwitch_HoldToTheFrameRate();
	Check(sleeps == 0, "THE FRAME RATE: a frame five frames long doesn't wait");
	ServerSwitch_HoldToTheFrameRate();
	Check(sleeps >= 16 && sleeps <= 17, "THE FRAME RATE: and the one after it waits a whole frame, not none (" + std::to_string(sleeps) + " sleeps)");

	// winmain.cpp: on in the server's block only, and held at the end of every frame of the game
	std::string const winmain = ReadSourceFile("3dc/avp/win95/winmain.cpp");
	std::string const server = BlockAfter(winmain, "if (CommandLineHasWord(command_line, ServerSwitch_Word))");
	Check(Has(server, "ServerSwitch_IsOn = true;"), "THE FRAME RATE: the server's block turns the hold on");
	Check(Has(server, "GameClock_FineTimer(true);"),
		"THE FRAME RATE: and the fine timer, so a 1 ms sleep is a millisecond and not Windows' ordinary step of about 16, as a Hudson run's is");
	std::string::size_type const hudsonHolds = winmain.find("Hudson_EndOfFrame();");
	std::string::size_type const serverHolds = winmain.find("if (ServerSwitch_IsOn)\n\t\t\t\t\t{\n\t\t\t\t\t\tServerSwitch_HoldToTheFrameRate();\n");
	Check(hudsonHolds != std::string::npos && serverHolds != std::string::npos && serverHolds > hudsonHolds && serverHolds - hudsonHolds < 400,
		"THE FRAME RATE: and it holds at the end of every frame of the game, right after where a Hudson run holds its own");

	int turnedOn = 0;
	int holds = 0;

	for (const char *folder : { "3dc", "win32" })
	{
		for (const auto &entry : std::filesystem::recursive_directory_iterator(Top() / folder))
		{
			if (entry.is_regular_file() && entry.path().extension() == ".cpp")
			{
				std::string const code = ReadFile(entry.path());
				turnedOn += CountOf(code, "ServerSwitch_IsOn = true;");
				holds += CountOf(code, "ServerSwitch_HoldToTheFrameRate();");
			}
		}
	}

	Check(turnedOn == 1 && holds == 1, "THE FRAME RATE: turned on in one place and held in one (" + std::to_string(turnedOn) + ", " +
		std::to_string(holds) + ")");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // every line out at once, so a test that stops still shows how far it got
	TheList();
	TheFlags();
	NothingElse();
	DevRefused();
	OneReader();
	Winmain();
	TheFrameRate();

	if (checksFailed > 0)
	{
		printf("%d check%s FAILED\n", checksFailed, checksFailed == 1 ? "" : "s");
		return 1;
	}

	printf("Every check passed\n");
	return 0;
}
