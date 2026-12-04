// A test of the caps on a Hudson run's log lines that another machine's messages make (3dc/avp/hudson_log_cap.h). Written 2026-12-04
// for the AvP port.
//
// WHAT IT TESTS
//   - THE CAP: HudsonLogCap_Take, run here: yes up to the count, then once the line that says so, then nothing, however long it goes on.
//   - THE LINES: hudson.cpp, read as text. Every line written in Hudson_NetSayAnNpcDied, Hudson_GhostLogThrownObject,
//     Hudson_GhostLogDeath and Hudson_GhostLogEachFrame is asked of its cap first. Hudson_GhostLogMessage writes none: it keeps
//     the message for that NPC's line each frame.
//
// WHAT IT DOESN'T: run a Hudson game with another machine.
#include <stdio.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include "hudson_log_cap.h"

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("%s  %s\n", good ? "ok    " : "FAILED", what.c_str());
	checksFailed += good ? 0 : 1;
}

// A file of the repository as text, with its line ends as \n alone (/FC makes __FILE__ this file's whole path)
static std::string ReadSource(const char *name)
{
	std::ifstream file(std::filesystem::path(__FILE__).parent_path().parent_path() / name, std::ios::binary);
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

static int CountOf(const std::string &text, const std::string &what)
{
	int count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
	{
		count++;
	}

	return count;
}

// A function's whole body, from its first line to the } that closes it at the start of a line, or nothing if it isn't there once
static std::string Body(const std::string &source, const std::string &firstLine)
{
	size_t const start = source.find("\n" + firstLine + "\n");

	if (start == std::string::npos || source.find("\n" + firstLine + "\n", start + 1) != std::string::npos)
	{
		return "";
	}

	size_t const end = source.find("\n}\n", start);
	return end == std::string::npos ? "" : source.substr(start, end + 3 - start);
}

static void TheCap()
{
	HudsonLogCap cap = { "test lines", 3, 0 };
	std::string capped;
	bool const firstThree = HudsonLogCap_Take(&cap, &capped) && capped.empty() && HudsonLogCap_Take(&cap, &capped) && capped.empty() &&
		HudsonLogCap_Take(&cap, &capped) && capped.empty();
	Check(firstThree, "THE CAP: the first 3 of a cap of 3 are written, with nothing more said");

	bool const fourth = HudsonLogCap_Take(&cap, &capped);
	Check(!fourth && capped == "hudson: test lines: 3 lines written, the most a run writes of them, so no more are",
		"THE CAP: the 4th isn't, and in its place, once, the line that says so (" + capped + ")");

	bool laterOnes = false;
	bool laterSaid = false;

	for (int i = 0; i < 1000000; i++)
	{
		laterOnes = HudsonLogCap_Take(&cap, &capped) || laterOnes;
		laterSaid = !capped.empty() || laterSaid;
	}

	Check(!laterOnes && !laterSaid && cap.said == 4, "THE CAP: a million more are neither written nor said, and its count stays at 4");

	HudsonLogCap none = { "no lines", 0, 0 };
	bool const noneFirst = HudsonLogCap_Take(&none, &capped);
	Check(!noneFirst && !capped.empty(), "THE CAP: a cap of 0 writes none, and says so the first time");
}

static void TheLines()
{
	std::string const source = ReadSource("3dc/avp/hudson.cpp");
	Check(source.size() > 100000, "THE LINES: hudson.cpp was found and read");
	Check(CountOf(source, "#include \"hudson_log_cap.h\"") == 1 && CountOf(source, "static bool HudsonLogMayWrite(HudsonLogCap *cap)") == 1,
		"THE LINES: hudson.cpp asks its caps through HudsonLogMayWrite, which writes the line that says one was reached");

	struct Writer
	{
		const char *firstLine;
		const char *cap;
		int lines;
	};

	Writer const writers[] =
	{
		{ "void Hudson_NetSayAnNpcDied(int deathCode)", "HudsonLogMayWrite(&npcDeathLines)", 1 },
		{ "void Hudson_GhostLogThrownObject(char const (&name)[SB_NAME_LENGTH], int x, int y, int z)", "HudsonLogMayWrite(&thrownLines)", 1 },
		{ "void Hudson_GhostLogDeath(int guid, int deathCode, int deathTime, int gibbFactor)", "HudsonLogMayWrite(&ghostDeathLines)", 1 },
		{ "static void Hudson_GhostLogEachFrame()", "HudsonLogMayWrite(&ghostLogLines)", 3 },
	};

	for (const Writer &w : writers)
	{
		std::string const body = Body(source, w.firstLine);
		int const written = CountOf(body, "LogString(");
		int const asked = CountOf(body, w.cap);
		Check(!body.empty() && written == w.lines && asked == w.lines, std::string("THE LINES: ") + w.firstLine + ": each of its " +
			std::to_string(w.lines) + " lines asks " + w.cap + " first (lines " + std::to_string(written) + ", asked " + std::to_string(asked) + ")");
	}

	std::string const message = Body(source, "void Hudson_GhostLogMessage(NETMESSAGE_NPCSTATE const *message)");
	Check(!message.empty() && CountOf(message, "LogString(") == 0, "THE LINES: Hudson_GhostLogMessage writes no line, it keeps the message");

	// Each cap's count, as hudson.cpp gives it
	Check(CountOf(source, "static HudsonLogCap npcDeathLines = { \"net: the NPC deaths the host says\", 500, 0 };") == 1 &&
		CountOf(source, "static HudsonLogCap thrownLines = { \"thrownlog\", 500, 0 };") == 1 &&
		CountOf(source, "static HudsonLogCap ghostDeathLines = { \"ghostlog's deaths\", (int)kGhostLogMostNpcs, 0 };") == 1 &&
		CountOf(source, "static HudsonLogCap ghostLogLines = { \"ghostlog's NPC, gone and lift lines\", 200000, 0 };") == 1,
		"THE LINES: the caps are 500 NPC deaths and 500 thrown things, as the hits' line, a death for each NPC the ghost log keeps, and "
		"200,000 of its lines each frame");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // every line out at once, so a test that stops still shows how far it got
	TheCap();
	TheLines();

	if (checksFailed > 0)
	{
		printf("%d check%s FAILED\n", checksFailed, checksFailed == 1 ? "" : "s");
		return 1;
	}

	printf("Every check passed\n");
	return 0;
}
