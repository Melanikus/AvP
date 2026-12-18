// Tests for the sim's checksum (avpx/testing/support/sim_checksum.h): its sum is FNV-1a as published, its numbers go in the same way on any compiler,
// each part and the count change "all", the log line is exact, and the game calls it once a frame right after the frame's rules, reads
// the world without changing it (no random number drawn, nothing written but the control's 1 mm), and only with -dev. The world itself is
// read by sim_checksum.cpp, which needs the whole game: two runs of a level compared line by line, and the control caught, are its proof.
// Written 2026-12-03 for the AvP port.
#include "sim_checksum.h"

#include <fstream>
#include <sstream>
#include <stdio.h>
#include <string.h>
#include <string>

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("%s  %s\n", good ? "ok    " : "FAILED", what.c_str());
	checksFailed += good ? 0 : 1;
}

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so everything else can be found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	// Files here may have Windows' line ends, and what's looked for is written with plain ones
	std::string text = all.str(), plain;

	for (char const c : text)
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

static bool Has(const std::string &text, const char *what)
{
	return text.find(what) != std::string::npos;
}

static size_t CountOf(const std::string &text, const char *what)
{
	size_t count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

// 1. The sum: FNV-1a, 64 bits, against its authors' published values
static void TestTheSum()
{
	Check(SimChecksum_Add(kSimChecksumStart, "", 0) == 0xcbf29ce484222325ull, "nothing added: the published starting number");
	Check(SimChecksum_Add(kSimChecksumStart, "a", 1) == 0xaf63dc4c8601ec8cull, "\"a\": FNV-1a's published sum");
	Check(SimChecksum_Add(kSimChecksumStart, "foobar", 6) == 0x85944171f73967e8ull, "\"foobar\": FNV-1a's published sum");

	uint8_t const lowestFirst[4] = { 0x04, 0x03, 0x02, 0x01 };
	uint8_t const allOnes[4] = { 0xff, 0xff, 0xff, 0xff };
	Check(SimChecksum_AddNumber(kSimChecksumStart, 0x01020304) == SimChecksum_Add(kSimChecksumStart, lowestFirst, 4),
		"a whole number goes in as its four bytes, lowest first, whatever the compiler");
	Check(SimChecksum_AddNumber(kSimChecksumStart, -1) == SimChecksum_Add(kSimChecksumStart, allOnes, 4), "and -1 as four 0xff bytes");

	uint8_t eight[8];

	for (int i = 0; i < 8; i++)
	{
		eight[i] = (uint8_t)(0x11 * (i + 1));
	}

	Check(SimChecksum_AddSum(kSimChecksumStart, 0x8877665544332211ull) == SimChecksum_Add(kSimChecksumStart, eight, 8),
		"a part's sum goes into \"all\" as its eight bytes, lowest first");
}

// 2. "all" sees every part and the count, and their order
static void TestAll()
{
	SimChecksumParts const empty = SimChecksum_Empty();
	Check(empty.positions == kSimChecksumStart && empty.health == kSimChecksumStart && empty.behaviour == kSimChecksumStart &&
		empty.random == kSimChecksumStart && empty.blocks == 0, "the parts start as the sum's starting number, with nothing counted");

	SimChecksumParts base = empty;
	base.positions = 1;
	base.health = 2;
	base.behaviour = 3;
	base.random = 4;
	base.blocks = 5;
	uint64_t const all = SimChecksum_All(base);

	SimChecksumParts changed = base;
	changed.positions ^= 1;
	bool const positionsSeen = SimChecksum_All(changed) != all;
	changed = base;
	changed.health ^= 1ull << 63;
	bool const healthSeen = SimChecksum_All(changed) != all;
	changed = base;
	changed.behaviour ^= 1;
	bool const behaviourSeen = SimChecksum_All(changed) != all;
	changed = base;
	changed.random ^= 1;
	bool const randomSeen = SimChecksum_All(changed) != all;
	changed = base;
	changed.blocks++;
	bool const countSeen = SimChecksum_All(changed) != all;
	Check(positionsSeen && healthSeen && behaviourSeen && randomSeen && countSeen, "one bit of any part, or one more thing, changes \"all\"");

	changed = base;
	changed.positions = base.health;
	changed.health = base.positions;
	Check(SimChecksum_All(changed) != all, "and two parts swapped change it too: the order counts");
	Check(SimChecksum_All(base) == all, "the same parts give the same \"all\"");
}

// 3. The log's line
static void TestTheLine()
{
	SimChecksumParts parts = SimChecksum_Empty();
	parts.positions = 0x0123456789abcdefull;
	parts.health = 1;
	parts.behaviour = 0xffffffffffffffffull;
	parts.random = 0;
	parts.blocks = 37;

	char expected[256] = { 0 };
	snprintf(expected, sizeof(expected) - 1, "sim checksum: frame 120 level genshd1 all %016llx positions 0123456789abcdef health 0000000000000001 behaviour "
		"ffffffffffffffff random 0000000000000000 blocks 37", (unsigned long long)SimChecksum_All(parts));

	char line[256] = { 0 };
	int const written = SimChecksum_Line(line, sizeof(line), 120, "genshd1", parts);
	Check(written > 0 && (size_t)written == strlen(expected) && strcmp(line, expected) == 0,
		"one line: the frame, the level, \"all\", then each part, 16 hex digits each, and the count");

	char small[40];
	memset(small, 'x', sizeof(small));
	Check(SimChecksum_Line(small, sizeof(small), 120, "genshd1", parts) == 0 && small[0] == 0, "a line that doesn't fit gives back 0, and an empty line");
	Check(SimChecksum_Line(0, 100, 120, "genshd1", parts) == 0 && SimChecksum_Line(line, 0, 120, "genshd1", parts) == 0, "nowhere to write: 0");

	// The level's word: one word whatever the name holds, the same on Windows and Linux (Modified 2026-12-15 for the AvP port)
	char word[64];
	SimChecksum_LevelWord(word, sizeof(word), "Custom\\My Map\n2.rif");
	Check(strcmp(word, "Custom/My_Map_2.rif") == 0, "the level's word: a \\ becomes /, a space or a line end becomes _");
	SimChecksum_LevelWord(word, sizeof(word), 0);
	Check(strcmp(word, "none") == 0, "no level: none");
	SimChecksum_LevelWord(word, sizeof(word), "");
	Check(strcmp(word, "none") == 0, "an empty level name: none");
	std::string const longName(200, 'a');
	SimChecksum_LevelWord(word, sizeof(word), longName.c_str());
	Check(strlen(word) == 63, "a long name is cut at 63 letters");
	SimChecksum_Line(line, sizeof(line), 30, "Custom\\My Map\n2.rif", parts);
	Check(strchr(line, '\n') == 0 && strstr(line, " level Custom/My_Map_2.rif all ") != 0, "a hostile name can't split the line");
}

// 4. The game: once a frame, right after its rules; the world read, never changed but by the control; -dev only
static void TestTheWiring()
{
	std::string const winmain = ReadSourceFile("avpx/game/main/winmain.cpp");
	std::string const reader = ReadSourceFile("avpx/testing/support/sim_checksum.cpp");
	Check(winmain.size() > 10000 && reader.size() > 1000, "the game's files are there to read");

	size_t const rules = winmain.find("\t\t\t\t\t\t\tUpdateGame();\n");
	size_t const sums = winmain.find("\t\t\t\t\t\t\tSimChecksum_Frame();\n");
	size_t const drawn = winmain.find("\t\t\t\t\t\t\tAvpShowViews();\n");
	Check(rules != std::string::npos && sums != std::string::npos && drawn != std::string::npos && rules < sums && sums < drawn &&
		CountOf(winmain, "SimChecksum_Frame();") == 1, "the main loop sums the world once a frame, after the frame's rules and before it's drawn");

	size_t const switches = winmain.find("char const *const switchName = which == 0 ? \"-simchecksum=\" : \"-simnudge=\";");
	Check(switches != std::string::npos && winmain.find("char const *const simSwitch = devNumber(switchName);", switches) != std::string::npos &&
		CountOf(winmain, "SimChecksum_Every") == 1 && CountOf(winmain, "SimChecksum_NudgeAt") == 1,
		"its two switches are read through devNumber, so only with -dev, and set nowhere else in the main file");

	Check(!Has(reader, "FastRandom()") && !Has(reader, "SeededFastRandom") && !Has(reader, "FastRandom_StartFrom") &&
		Has(reader, "FastRandom_StateBytes(randomState, sizeof(randomState))"), "it reads the random rings, and never draws from them");
	Check(CountOf(reader, " += ") == 1 && CountOf(reader, "Position.vx += 1;") == 1 &&
		!Has(reader, "Position.vx = ") && !Has(reader, "->SBDamageBlock.Health =") && !Has(reader, "BehaviourState =") &&
		!Has(reader, "behaviourState ="), "it changes nothing in the world but the control's 1 mm");
	size_t const nudge = reader.find("if (SimChecksum_NudgeAt > 0 && GlobalFrameCounter == SimChecksum_NudgeAt)");
	Check(nudge != std::string::npos && reader.find("int const nudged = NudgeOne();", nudge) != std::string::npos &&
		CountOf(reader, "NudgeOne()") == 2, "the control moves something only on its own frame, from the one place that asks");
	Check(Has(reader, "if (SimChecksum_Every <= 0)\n\t{\n\t\treturn;\n\t}"), "without -simchecksum it does nothing at all");

	std::string const project = ReadSourceFile("projects/windows/AvP.vcxproj");
	std::string const filters = ReadSourceFile("projects/windows/AvP.vcxproj.filters");
	Check(Has(project, "avpx\\testing\\support\\sim_checksum.cpp") && Has(project, "avpx\\testing\\support\\sim_checksum.h") && Has(filters, "avpx\\testing\\support\\sim_checksum.cpp") &&
		Has(filters, "avpx\\testing\\support\\sim_checksum.h"), "the game's project builds it");
}

int main()
{
	puts("1. the sum");
	TestTheSum();
	puts("2. all");
	TestAll();
	puts("3. the line");
	TestTheLine();
	puts("4. the game");
	TestTheWiring();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "All checks passed");

	return checksFailed ? 1 : 0;
}
