// The test for avpx/game/weather-water/water_map_memory.h: THE MAP'S MEMORY, PLANNED BEFORE IT IS MADE. What must hold: the two bounds are the ones named (768 MiB
// in a 32-bit game, 4 GiB in a 64-bit one) and the build takes its own; the parts the plan gives are what a run measured the lists to hold (the types' numbers,
// to the KiB, on two levels); the default game's largest map fits with room, the widest maps at eight sheets do not, and the largest square map a 32-bit game's
// sum takes is pinned by its side, with the next side past the bound; an ask that is no map's is refused; a card that says nothing refuses nothing; the log's
// words name every part and the bound. And from the game's own text: every list of the map's, the build-up's, the under-cover pass's, the floors' and the card's
// inputs is named in the plan's file, and so is every picture the card makes, so a list or a picture added later without its part fails here; the plan is asked
// before what it plans is made, at the map, the floors, the card and the measure; and the wider map is let go each frame when someone else can be in the game.
// Written 2026-12-28 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "water_map_memory.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// a file of the repository as text, its line ends without the \r (the rows that read the game's own text)
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		for (char const letter : all.str())
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	return plain;
}

static bool IsNameLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// whether the text holds the name as a whole word
static bool NamesWord(std::string const &text, std::string const &name)
{
	for (size_t at = text.find(name); at != std::string::npos; at = text.find(name, at + 1))
	{
		bool const startsWord = at == 0 || !IsNameLetter(text[at - 1]);
		bool const endsWord = at + name.size() >= text.size() || !IsNameLetter(text[at + name.size()]);

		if (startsWord && endsWord)
		{
			return true;
		}
	}

	return false;
}

static std::string Trim(std::string const &s)
{
	size_t from = 0, to = s.size();

	while (from < to && (s[from] == ' ' || s[from] == '\t'))
	{
		from++;
	}

	while (to > from && (s[to - 1] == ' ' || s[to - 1] == '\t'))
	{
		to--;
	}

	// (nothing left but blanks: an empty text; else the length between them, never wrapped)
	if (to <= from)
	{
		return std::string();
	}

	return s.substr(from, to - from);
}

// THE LISTS A STRUCT HOLDS: every member whose type is a std::vector, read from the struct's text (from "struct <name>" to its first "};"): the names after the
// type's last '>' and before the ';', split at commas
static std::vector<std::string> ListsOf(std::string const &text, std::string const &structName)
{
	std::vector<std::string> names;
	size_t const at = text.find("struct " + structName + "\n");
	size_t const end = at == std::string::npos ? std::string::npos : text.find("};", at);

	if (end == std::string::npos)
	{
		return names;
	}

	std::istringstream lines(text.substr(at, end - at));
	std::string line;

	while (std::getline(lines, line))
	{
		size_t const type = line.find("std::vector<"), semi = line.find(';');
		size_t const comment = line.find("//");

		if (type == std::string::npos || semi == std::string::npos || (comment != std::string::npos && comment < type))
		{
			continue;
		}

		// (the names lie between the type's last '>' and the ';': a line whose ';' comes before its type, or with no '>' between them, holds no list here)
		size_t const close = semi > type ? line.rfind('>', semi) : std::string::npos;

		if (close == std::string::npos || close < type)
		{
			continue;
		}

		std::stringstream each(line.substr(close + 1, semi - (close + 1)));   // (type <= close < semi)
		std::string name;

		while (std::getline(each, name, ','))
		{
			if (!Trim(name).empty())
			{
				names.push_back(Trim(name));
			}
		}
	}

	return names;
}

// THE PICTURES THE CARD MAKES: at every line that makes one (MakeTarget, SendTall, or Send given the device), the name it is held by (the last word before " = ",
// without "card." or an index); where that is the loop's "*picture", the pictures the loop goes over (its "&card.<name>")
static std::vector<std::string> PicturesOf(std::string const &text, int *sites)
{
	std::vector<std::string> names, lines;
	std::istringstream all(text);
	std::string line;

	*sites = 0;

	while (std::getline(all, line))
	{
		lines.push_back(line);
	}

	for (size_t i = 0; i < lines.size(); i++)
	{
		std::string const &l = lines[i];
		size_t const call = l.find("MakeTarget(device") != std::string::npos ? l.find("MakeTarget(device") : (l.find("SendTall(device") != std::string::npos ? l.find("SendTall(device") : l.find(" Send(device"));
		size_t const equals = l.find(" = ");

		// a line that makes no picture is passed over; so is one whose " = " comes after the call, or none: the call's answer is not held by that line (SendTall's own
		// "return Send(device, ...)"), so it names no picture of the card's here. Past this, equals lies before the call, inside the line
		if (call == std::string::npos || equals == std::string::npos || equals >= call || call > l.size() || Trim(l).compare(0, 2, "//") == 0)
		{
			continue;
		}

		(*sites)++;

		std::string held = Trim(l.substr(0, equals));   // (equals < call <= the line's length)
		size_t const bracket = held.find('[');

		if (bracket != std::string::npos)
		{
			held = held.substr(0, bracket);
		}

		size_t const last = held.find_last_of(". *");

		held = last == std::string::npos ? held : held.substr(last + 1);

		if (held != "picture")
		{
			names.push_back(held);
			continue;
		}

		for (size_t back = i; back-- > 0 && back + 12 > i;)
		{
			if (lines[back].find("**picture : {") == std::string::npos)
			{
				continue;
			}

			for (size_t amp = lines[back].find("&card."); amp != std::string::npos; amp = lines[back].find("&card.", amp + 1))
			{
				size_t const from = amp + 6;   // (amp is a place in the line found by find, so from is at most its length plus 6, far from wrapping)
				size_t to = from;

				while (to < lines[back].size() && IsNameLetter(lines[back][to]))
				{
					to++;
				}

				// (the name's letters from after "&card." to the first that is no name's letter: none when the line ends there)
				if (to > from)
				{
					names.push_back(lines[back].substr(from, to - from));
				}
			}

			break;
		}
	}

	return names;
}

// a function's body in a file: from its line to the first line that is only "}"
static std::string BodyOf(std::string const &text, std::string const &head)
{
	size_t const at = text.find(head);
	size_t const end = at == std::string::npos ? std::string::npos : text.find("\n}", at);

	return end == std::string::npos ? std::string() : text.substr(at, end - at);
}

// whether, in the text, the first of these comes before the second (both there)
static bool Before(std::string const &text, std::string const &first, std::string const &second)
{
	size_t const a = text.find(first), b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

static AvPxMapMemoryAsk Ask(long long cellsX, long long cellsZ, int sheets)
{
	AvPxMapMemoryAsk ask;

	ask.cellsX = cellsX;
	ask.cellsZ = cellsZ;
	ask.sheets = sheets;
	ask.underCover = sheets > 1;
	ask.wavesSize = 512;
	return ask;
}

// the largest side of a square map, at two sheets, whose process sum the bound takes
static long long LargestSquare(unsigned long long bound)
{
	long long side = 0;

	for (long long s = 1; s <= kAvPxMapMostCellsAside; s++)
	{
		AvPxMapMemoryPlan const plan = AvPxMap_PlanMemory(Ask(s, s, 2));

		if (plan.known && plan.processBytes <= bound)
		{
			side = s;
		}
	}

	return side;
}

int main()
{
	printf("water_map_memory_test: the map's memory, planned before it is made\n");

	{
		Check(kAvPxMapMostProcessBytes32 == 768ull * 1024ull * 1024ull && kAvPxMapMostProcessBytes64 == 4ull * 1024ull * 1024ull * 1024ull,
			"the bounds: 768 MiB in a 32-bit game, 4 GiB in a 64-bit one");
		Check(kAvPxMapMostProcessBytes == (sizeof(void *) == 4 ? kAvPxMapMostProcessBytes32 : kAvPxMapMostProcessBytes64), "and this build takes its own");
	}

	// THE PARTS AGAINST A RUN: what the lists held, in KiB, on Breakout (665 x 819) and Invasion (257 x 260) with two sheets on the card (the developer's bytes line)
	{
		AvPxMapMemoryPlan const breakout = AvPxMap_PlanMemory(Ask(665, 819, 2)), invasion = AvPxMap_PlanMemory(Ask(257, 260, 2));

		Check(breakout.process[kAvPxMapProcessMap] / 1024u == 29784u && invasion.process[kAvPxMapProcessMap] / 1024u == 3654u, "the map's lists: 29,784 and 3,654 KiB, as the runs measured");
		Check(breakout.process[kAvPxMapProcessBuildUp] / 1024u == 14892u && invasion.process[kAvPxMapProcessBuildUp] / 1024u == 1827u, "the build-up's: 14,892 and 1,827 KiB");
		Check(breakout.process[kAvPxMapProcessUnderCover] / 1024u == 27657u && invasion.process[kAvPxMapProcessUnderCover] / 1024u == 3393u, "under cover: 27,657 and 3,393 KiB");
		Check(breakout.process[kAvPxMapProcessInputs] / 1024u == 61696u && invasion.process[kAvPxMapProcessInputs] / 1024u == 7569u, "the card's inputs at two sheets: 61,696 and 7,569 KiB");
		Check(breakout.process[kAvPxMapProcessFloors] == 0u && breakout.process[kAvPxMapProcessReadBack] == 0u, "no floors and no measure unless asked");
	}

	// THE SUMS, pinned to the bytes: a change of any part's numbers is seen here
	{
		AvPxMapMemoryPlan const largestDefault = AvPxMap_PlanMemory(Ask(512, 512, 2)), genshd1 = AvPxMap_PlanMemory(Ask(1331, 510, 2));
		AvPxMapMemoryAsk widest = Ask(2048, 1023, 8);

		widest.floors = widest.taps = true;

		AvPxMapMemoryPlan const most = AvPxMap_PlanMemory(widest);

		printf("  (the default's largest: process %llu, card %llu; Genshd1: process %llu, card %llu; 2048 x 1023 at 8: process %llu, card %llu)\n", largestDefault.processBytes,
			largestDefault.cardBytes, genshd1.processBytes, genshd1.cardBytes, most.processBytes, most.cardBytes);
		Check(largestDefault.known && largestDefault.processBytes <= kAvPxMapMostProcessBytes32 / 2u, "the default game's largest map (512 x 512, two sheets) takes under half the 32-bit bound");
		Check(largestDefault.processBytes == 202442752ull && largestDefault.cardBytes == 122793984ull, "its sums: 202,442,752 bytes in the game's memory and 122,793,984 on the card");
		Check(genshd1.known && genshd1.processBytes == 524217012ull && genshd1.processBytes <= kAvPxMapMostProcessBytes32 && genshd1.cardBytes == 304637264ull,
			"Genshd1's map with the word (1331 x 510, two sheets): 524,217,012 bytes, under the 32-bit bound; 304,637,264 on the card");
		Check(most.known && most.processBytes > kAvPxMapMostProcessBytes64, "2048 x 1023 at eight sheets with the floors and the sources passes even the 64-bit bound: refused");

		// THE 32-BIT BOUND'S EDGE: the largest square map at two sheets the sum takes, and the next side past it
		long long const edge = LargestSquare(kAvPxMapMostProcessBytes32);

		Check(edge == 1021 && AvPxMap_PlanMemory(Ask(1021, 1021, 2)).processBytes <= kAvPxMapMostProcessBytes32 && AvPxMap_PlanMemory(Ask(1022, 1022, 2)).processBytes > kAvPxMapMostProcessBytes32,
			"the 32-bit bound's edge: a square map of 1021 cells a side at two sheets fits, 1022 does not (" + std::to_string(edge) + ")");
		Check(LargestSquare(kAvPxMapMostProcessBytes64) == 1448, "and the 64-bit bound's: 1448 a side");
	}

	// AN ASK THAT IS NO MAP'S, refused (Tao 3: the map's size comes from the level)
	{
		AvPxMapMemoryAsk past = Ask(2049, 100, 2), lone = Ask(4096, 512, 1);

		lone.toTheCard = false;
		Check(!AvPxMap_PlanMemory(Ask(0, 512, 2)).known && !AvPxMap_PlanMemory(Ask(512, -1, 2)).known && !AvPxMap_PlanMemory(past).known, "no side, a side under 1, or a card's side past 2048: no plan");
		Check(!AvPxMap_PlanMemory(Ask(512, 512, 0)).known && !AvPxMap_PlanMemory(Ask(512, 512, 9)).known, "sheets outside 1 to 8: no plan");
		Check(AvPxMap_PlanMemory(lone).known && !AvPxMap_PlanMemory(Ask(4096, 513, 1)).known, "a map the card does not take may be past 2048 a side within 2^21 cells; past those, none");
		Check(!AvPxMap_ProcessFits(AvPxMap_PlanMemory(Ask(0, 0, 1))) && !AvPxMap_CardFits(AvPxMap_PlanMemory(Ask(0, 0, 1)), 1ull << 40), "and no plan fits");
	}

	// EACH SIDE HELD BEFORE THE PRODUCT, and every count held (an ask with a side or a count past 2^40 is no map's, and no product overflows)
	{
		AvPxMapMemoryAsk farNear = Ask(512, 512, 2), farPlaces = Ask(512, 512, 2);

		farNear.nearEntries = (1ll << 40) + 1;
		farPlaces.floorsPlaces = -1;
		Check(!AvPxMap_PlanMemory(Ask(1ll << 40, 1, 1)).known && !AvPxMap_PlanMemory(Ask(1, 1ll << 40, 1)).known && !AvPxMap_PlanMemory(Ask(1ll << 22, 1, 1)).known,
			"a side past the map's own bound (2^40, or 2^22 by 1) is no map's, before the two sides are multiplied");
		Check(!AvPxMap_PlanMemory(farNear).known && !AvPxMap_PlanMemory(farPlaces).known, "a count past 2^40, or under 0, is no map's");
	}

	// THE FACES NEAR EACH CELL (water_map_near.h): a cell's list, a number a place, a block of the heap for each list that holds any; in the lists-alone sum too
	{
		AvPxMapMemoryAsk stat = Ask(1138, 717, 2), alone = Ask(1138, 717, 1);

		stat.nearEntries = alone.nearEntries = 488362;   // (Stat101's own count, measured)
		alone.toTheCard = false;
		alone.underCover = false;

		unsigned long long const cells = 1138ull * 717ull;
		unsigned long long const expected = cells * (unsigned long long)sizeof(std::vector<int>) + 488362ull * 4u + 488362ull * (unsigned long long)kAvPxMemoryHeapBlock;
		AvPxMapMemoryPlan const withNear = AvPxMap_PlanMemory(stat), without = AvPxMap_PlanMemory(Ask(1138, 717, 2)), lone = AvPxMap_PlanMemory(alone);

		Check(withNear.process[kAvPxMapProcessNear] == expected && without.process[kAvPxMapProcessNear] == 0u && withNear.processBytes == without.processBytes + expected,
			"Stat101's 488,362 faces near its cells: its cells' lists, 4 B a number and a heap block a list (" + std::to_string(expected) + " B), and none when not counted");
		Check(lone.process[kAvPxMapProcessNear] == expected && lone.processBytes == lone.process[kAvPxMapProcessMap] + lone.process[kAvPxMapProcessNear] + lone.process[kAvPxMapProcessBuildUp],
			"and a map the card never takes counts them with its own lists alone");
	}

	// THE FLOORS' COUNT'S WORKING LISTS (water_map.cpp TellFloors): planned at the counts its first pass found, and none when it counted none
	{
		AvPxMapMemoryAsk working = Ask(257, 260, 1);

		working.floorsPlaces = 140000;
		working.floorsFaces = 60000;

		unsigned long long const expected = AvPxMap_FloorsWorkBytes(140000, 60000, 257ull * 260ull);
		unsigned long long const list = sizeof(std::vector<int>) + kAvPxMemoryHeapBlock;

		Check(AvPxMap_PlanMemory(working).process[kAvPxMapProcessFloorsWork] == expected && AvPxMap_PlanMemory(Ask(257, 260, 1)).process[kAvPxMapProcessFloorsWork] == 0u,
			"the working lists at the counts found (" + std::to_string(expected) + " B), and none when none were counted");
		Check(AvPxMap_FloorsWorkBytes(1, 0, 0) == sizeof(AvPxSheetsPlace) + 13u && AvPxMap_FloorsWorkBytes(0, 0, 1) == 13u + list
			&& AvPxMap_FloorsWorkBytes(0, 1, 0) == sizeof(AvPxSheetsFace) + (unsigned long long)kAvPxSheetsMostCorners * 32u + 9u + 2u * list + 16u + list,
			"a place, a cell and a face each cost what their lists hold, from the types");
	}

	// THE CARD'S FREE MEMORY: 0 is a card that said nothing
	{
		AvPxMapMemoryPlan const plan = AvPxMap_PlanMemory(Ask(512, 512, 2));

		Check(AvPxMap_CardFits(plan, 0u) && AvPxMap_CardFits(plan, plan.cardBytes) && !AvPxMap_CardFits(plan, plan.cardBytes - 1u),
			"a card that says nothing refuses nothing; one with exactly the sum takes it, one byte less does not");
	}

	// THE WORDS
	{
		AvPxMapMemoryPlan const plan = AvPxMap_PlanMemory(Ask(512, 512, 2));
		std::string const process = AvPxMap_TellProcess(plan), card = AvPxMap_TellCard(plan, 0u);
		bool named = true;

		for (int p = 0; p < kAvPxMapProcessParts; p++)
		{
			named = named && process.find(AvPxMap_ProcessPartName(p)) != std::string::npos;
		}

		for (int p = 0; p < kAvPxMapCardParts; p++)
		{
			named = named && card.find(AvPxMap_CardPartName(p)) != std::string::npos;
		}

		Check(named, "the log names every part of both sums");
		Check(process.find("against " + AvPxMap_MiB(kAvPxMapMostProcessBytes) + " MiB") != std::string::npos && card.find("what the card would not say") != std::string::npos,
			"and the bound, and a card that said nothing");
		Check(AvPxMap_MiB(0) == "0" && AvPxMap_MiB(1) == "1" && AvPxMap_MiB(1ull << 20) == "1" && AvPxMap_MiB((1ull << 20) + 1u) == "2", "MiB rounded up: a part that holds anything shows");
	}

	// FROM THE GAME'S OWN TEXT
	{
		std::string const plan = ReadSourceFile("avpx/game/weather-water/water_map_memory.h");
		std::string const buildUpH = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.h"), mapH = ReadSourceFile("avpx/game/weather-water/water_map.h");
		std::string const buildUp = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp"), map = ReadSourceFile("avpx/game/weather-water/water_map.cpp");
		std::string const draw = ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp");
		struct OfAStruct { std::string const *text; char const *name; size_t lists; };
		OfAStruct const structs[] = { { &buildUpH, "AvPxBuildUpModule", 12 }, { &buildUpH, "AvPxBuildUpCard", 11 }, { &mapH, "UnderCoverKept", 8 }, { &mapH, "FloorsKept", 8 } };

		Check(!plan.empty() && !buildUpH.empty() && !mapH.empty() && !buildUp.empty() && !map.empty() && !draw.empty(), "the files are read");

		for (OfAStruct const &s : structs)
		{
			std::vector<std::string> const lists = ListsOf(*s.text, s.name);
			std::string missing;

			for (std::string const &name : lists)
			{
				missing += NamesWord(plan, name) ? "" : " " + name;
			}

			Check(lists.size() == s.lists, std::string(s.name) + " holds " + std::to_string(s.lists) + " lists (" + std::to_string(lists.size()) + " read)");
			Check(missing.empty(), std::string("each of ") + s.name + "'s lists is named in the plan" + (missing.empty() ? "" : ": not" + missing));
		}

		bool buildUpNamed = true;

		for (char const *name : { "waterDepth", "snowDepth", "snowShare", "snowCap", "relief" })
		{
			buildUpNamed = buildUpNamed && NamesWord(buildUp, name) && NamesWord(plan, name);
		}

		Check(buildUpNamed, "the build-up's per-cell lists are in its file and named in the plan");

		int sites = 0;
		std::vector<std::string> const pictures = PicturesOf(draw, &sites);
		std::string missing;

		for (std::string const &name : pictures)
		{
			missing += NamesWord(plan, name) ? "" : " " + name;
		}

		Check(sites == 22, "the card makes its pictures at 22 places (" + std::to_string(sites) + " read): one added is seen here");
		Check(missing.empty() && !pictures.empty(), "every picture the card makes is named in the plan" + (missing.empty() ? std::string() : ": not" + missing));

		// the plan is asked before what it plans is made
		std::string const makeTheMap = BodyOf(map, "bool WaterMap::MakeTheMap(");

		std::string const tellFloors = BodyOf(map, "\tvoid TellFloors("), ready = BodyOf(draw, "\tbool Ready(LPDIRECT3DDEVICE9 device"), measure = BodyOf(draw, "bool AvPxSnowCard_TellWaterFlow(");
		std::string const step = BodyOf(buildUp, "void AvPxBuildUp_Step(double seconds)");

		Check(Before(makeTheMap, "AvPxMap_PlanMemory(", "m.groundY.assign(cells"), "the map is planned (in MakeTheMap) before its lists are made");
		size_t const madeAt = tellFloors.find("AvPxSheets_Make(");
		size_t const secondPlan = madeAt == std::string::npos ? madeAt : tellFloors.find("AvPxMap_PlanMemory(", madeAt);
		size_t const keptAt = madeAt == std::string::npos ? madeAt : tellFloors.find("floors.has.assign((size_t)made.sheets", madeAt);

		Check(Before(tellFloors, "for (int pass = 0; pass < 2; pass++)", "AvPxMap_PlanMemory(") && Before(tellFloors, "if (make)", "AvPxMap_PlanMemory(")
			&& tellFloors.find("if (!make)\n\t\t\t\t\t\t{\n\t\t\t\t\t\t\tplacesToMake++;") != std::string::npos && Before(tellFloors, "AvPxMap_PlanMemory(", "faces.assign(polygons.size()")
			&& Before(tellFloors, "AvPxMap_PlanMemory(", "places.push_back(sky)") && Before(tellFloors, "AvPxMap_PlanMemory(", "AvPxSheets_Make("),
			"the floors' count counts its places and faces in a first pass, and plans them before any is made");
		Check(secondPlan != std::string::npos && keptAt != std::string::npos && secondPlan < keptAt && tellFloors.find("ask.floorsPlaces = (long long)places.size();") != std::string::npos,
			"and plans again at the sheets made, with the lists as made, before the floors kept are made");
		Check(Before(makeTheMap, "ask.nearEntries = AvPxMapNear_Add(", "AvPxMap_PlanMemory("), "the map's plan counts the faces near each cell first");
		Check(Before(ready, "AvPxMap_PlanMemory(", "SendTall(device") && Before(ready, "AvPxMap_PlanMemory(", "lists.cells = inputs.cells") && ready.find("GetAvailableTextureMem()") != std::string::npos,
			"the card plans both sums before it copies or sends anything of the map");
		Check(ready.find("bool const cardRefuses = AvPxMapWide_Asked() && !AvPxMap_CardFits(plan, cardFree);") != std::string::npos
			&& ready.find("if (!AvPxMap_ProcessFits(plan) || cardRefuses)") != std::string::npos, "the card's own sum refuses only with the wider maps' word; the game's memory always");
		Check(Before(measure, "AvPxMap_PlanMemory(", "ReadBack(device") && measure.find("ask.readBack = true") != std::string::npos, "the measure plans its own copies before it reads one back");
		Check(Before(step, "Net_NobodyElseCanBeHere()", "StepNow(seconds)") && step.find("AvPxMapWide_Asked()") != std::string::npos,
			"each frame, before the step, a map the word took wider is let go when someone else can be in the game");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
