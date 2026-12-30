// card_sent_sound_test.cpp: the numbers sent to the card are looked at where they enter it (avpx/game/weather-water/card_sent_sound.h; added 2026-12-24 for the
// AvP port). A level's file is input from outside, and the card's pictures are worked out from it: a number that is NONE (no answer, such as 0 / 0), ENDLESS
// (past the largest number) or PAST WHAT THE LEVEL CAN HOLD (a ground at 1e30) must never reach a pass or the drawing, and no other cell may go on naming the
// cell that held it. The header's sums are fed each kind of such a number in each place of each list in turn, and the card's own file is read for the one way
// a picture of 32-bit numbers is sent.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "card_sent_sound.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// A 32-bit number made from its bits (so the compiler works nothing out about it)
static float FromBits(uint32_t bits)
{
	float value = 0.0f;

	memcpy(&value, &bits, sizeof value);
	return value;
}

static bool SameBits(std::vector<float> const &a, std::vector<float> const &b)
{
	return a.size() == b.size() && (a.empty() || memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}

static bool SameLists(AvPxSentLists const &a, AvPxSentLists const &b)
{
	bool same = a.cells.size() == b.cells.size() && a.next.size() == b.next.size() && a.lips.size() == b.lips.size() && SameBits(a.doors, b.doors) && a.face == b.face;

	for (size_t s = 0; same && s < a.lips.size(); s++)
	{
		same = SameBits(a.lips[s], b.lips[s]);
	}

	for (size_t s = 0; same && s < a.cells.size(); s++)
	{
		same = SameBits(a.cells[s], b.cells[s]);
	}

	for (size_t s = 0; same && s < a.next.size(); s++)
	{
		same = SameBits(a.next[s], b.next[s]);
	}

	return same;
}

// The top of the repository: /FC in this test's settings makes __FILE__ the whole path of this file
static std::filesystem::path Top()
{
	return std::filesystem::path(__FILE__).parent_path().parent_path();
}

static std::string FileText(std::filesystem::path const &path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

static size_t CountOf(std::string const &text, std::string const &what)
{
	size_t count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
	{
		count++;
	}

	return count;
}

// THE KINDS OF NUMBER THAT ARE NOT ONE: none (quiet, its sign set, the kind that signals, the smallest and the largest that can be written) and endless (both
// signs); and three that are numbers and still past anything a level holds
struct Kind
{
	char const *name;
	uint32_t bits;
};

static Kind const kinds[] = {
	{ "none", 0x7FC00000u }, { "none with its sign set", 0xFFC00000u }, { "none of the kind that signals", 0x7FA00000u }, { "none, the smallest written", 0x7F800001u },
	{ "none, the largest written", 0xFFFFFFFFu }, { "endless", 0x7F800000u }, { "endless below nothing", 0xFF800000u },
};

static float const absurd[] = { 1.0e30f, -1.0e30f, 5.0e9f };

// A SOUND MAP OF 4 BY 2 CELLS (8 a sheet), a level whose corners lie from y -34000 to -4000: every cell has a ground; each names the cells beside it on its own
// sheet, and with two sheets cell 1 of each names the other's; cell 2 is a lip's high cell over cell 6; cell 5 is a door's
static size_t const kCells = 8;

static AvPxSentLevel TheLevel(bool water, bool falls)
{
	AvPxSentLevel level;

	level.cells = kCells;
	level.leastY = -34000.0;
	level.mostY = -4000.0;
	level.water = water;
	level.mostDoors = 32;
	level.fallsOfTheirOwn = falls;
	return level;
}

static AvPxSentLists SoundMap(bool water, size_t sheets, bool falls)
{
	AvPxSentLists lists;

	for (size_t s = 0; s < sheets; s++)
	{
		std::vector<float> cells(kCells * 4u), next(kCells * 4u, -1.0f);

		for (size_t c = 0; c < kCells; c++)
		{
			size_t const x = c % 4u, z = c / 4u;

			cells[c * 4u + 0u] = 1.0f;
			cells[c * 4u + 1u] = s == 0 ? 1.0f : 0.0f;
			cells[c * 4u + 2u] = water ? 10000.0f : 300.0f;
			cells[c * 4u + 3u] = -10000.0f - 100.0f * (float)c - 3000.0f * (float)s;
			next[c * 4u + 0u] = x + 1u < 4u ? (float)(s * kCells + c + 1u) : -1.0f;
			next[c * 4u + 1u] = x > 0u ? (float)(s * kCells + c - 1u) : -1.0f;
			next[c * 4u + 2u] = z + 1u < 2u ? (float)(s * kCells + c + 4u) : -1.0f;
			next[c * 4u + 3u] = z > 0u ? (float)(s * kCells + c - 4u) : -1.0f;
		}

		if (sheets > 1u)
		{
			next[1u * 4u + 3u] = (float)((1u - s) * kCells + 1u);   // cell 1 toward -z: the other sheet's cell 1
		}

		if (falls && s == 0)
		{
			next[7u * 4u + 0u] = -(float)(3u + 2u);   // cell 7 toward +x: a fall of its own onto place 3
		}

		lists.cells.push_back(cells);
		lists.next.push_back(next);
	}

	lists.lips.assign(sheets, std::vector<float>(kCells * 4u, -1.0f));
	lists.lips[0][2u * 4u + 0u] = water ? 6.0f : 40.0f;   // cell 2 is a lip's high cell: water names its low cell, snow says what it holds
	lists.lips[0][6u * 4u + 1u] = 2.0f;                 // and cell 6 names it as a high cell that lands in it
	lists.doors.assign(kCells, 0.0f);
	lists.doors[5] = 3.0f;
	return lists;
}

// Whether any list still names the place: a lip, a partner in the table, the foot of a fall of its own
static bool Names(AvPxSentLists const &lists, bool water, bool falls, size_t place)
{
	size_t const sheets = lists.cells.size();

	for (std::vector<float> const &lips : lists.lips)
	{
		for (size_t i = 0; i < lips.size(); i++)
		{
			if ((water || i % 4u != 0u) && lips[i] == (float)place)
			{
				return true;
			}
		}
	}

	for (size_t s = 0; s < lists.next.size() && s < sheets; s++)
	{
		for (float name : lists.next[s])
		{
			if (name == (float)place || (falls && name == -(float)(place + 2u)))
			{
				return true;
			}
		}
	}

	return false;
}

static bool AllMayBeSent(AvPxSentLists const &lists)
{
	bool all = true;

	for (std::vector<float> const &list : lists.cells) { for (float v : list) { all = all && AvPxSent_MayBeSent(v); } }
	for (std::vector<float> const &list : lists.next) { for (float v : list) { all = all && AvPxSent_MayBeSent(v); } }
	for (std::vector<float> const &list : lists.lips) { for (float v : list) { all = all && AvPxSent_MayBeSent(v); } }
	for (float v : lists.doors) { all = all && AvPxSent_MayBeSent(v); }

	return all;
}

// One number of a map's lists, by which list it is in: 0 the cells of a sheet, 1 the table of a sheet, 2 the lips, 3 the doors
static float &NumberOf(AvPxSentLists &lists, int list, size_t sheet, size_t index)
{
	return list == 0 ? lists.cells[sheet][index] : list == 1 ? lists.next[sheet][index] : list == 2 ? lists.lips[sheet][index] : lists.doors[index];
}

// WHAT MUST HOLD AFTER THE LISTS WERE MADE SOUND, whatever went in: every number may be sent; a marked place has no ground and is named by nobody; the count of
// grounds is the count of marks; and a place that is not marked keeps its own cells' numbers to the bit
static bool HoldsAfter(AvPxSentLists const &before, AvPxSentLists const &after, std::vector<std::vector<uint8_t> > const &marked, AvPxSentFound const &found, bool water, bool falls)
{
	bool holds = AllMayBeSent(after) && marked.size() == after.cells.size();
	long long grounds = 0;

	for (size_t s = 0; holds && s < marked.size(); s++)
	{
		for (size_t c = 0; holds && c < kCells; c++)
		{
			if (marked[s][c])
			{
				grounds++;
				holds = after.cells[s][c * 4u] == 0.0f && !Names(after, water, falls, s * kCells + c);
			}
			else
			{
				holds = memcmp(&after.cells[s][c * 4u], &before.cells[s][c * 4u], 4u * sizeof(float)) == 0;
			}
		}
	}

	return holds && grounds == found.grounds;
}

int main()
{
	// THE GAME'S ONE BIT TEST: the guard asks real_numbers.h whether a number is one (the game is built with /fp:fast, where no comparison is promised to
	// catch a none: avpx/engine/maths/README.md), and keeps no copy of its own, so there is one test of a real number in the game and one place to mend it
	{
		std::string const guard = FileText(Top() / "avpx" / "game" / "weather-water" / "card_sent_sound.h");
		Check(guard.find("#include \"real_numbers.h\"") != std::string::npos && guard.find("0x7F800000u") == std::string::npos && guard.find("memcpy(") == std::string::npos
			&& CountOf(guard, "IsRealNumber(") == 3, "card_sent_sound.h asks real_numbers.h whether a number is one, three times, and reads no number's bits itself");
	}

	// WHAT IS A NUMBER, AND WHAT MAY BE SENT
	for (Kind const &kind : kinds)
	{
		Check(!IsRealNumber(FromBits(kind.bits)) && !AvPxSent_MayBeSent(FromBits(kind.bits)), std::string("a number that is ") + kind.name + " is not a number, and may not be sent");
	}

	uint32_t const real[] = { 0x00000000u, 0x80000000u, 0x00000001u, 0x807FFFFFu, 0x3F800000u, 0xBF800000u, 0x7F7FFFFFu, 0xFF7FFFFFu, 0x4B800000u };
	bool allReal = true;

	for (uint32_t bits : real)
	{
		allReal = allReal && IsRealNumber(FromBits(bits));
	}

	Check(allReal, "nothing, nothing with its sign set, the smallest numbers there are, 1, -1 and the largest there are, both signs, are numbers");
	Check(AvPxSent_MayBeSent(0.0f) && AvPxSent_MayBeSent(4.0e9f) && AvPxSent_MayBeSent(-4.0e9f) && AvPxSent_MayBeSent(2147483648.0f) && AvPxSent_MayBeSent(-34429.0f),
		"what may be sent: anything to 4,000,000,000 either way, which is past every 32-bit whole number a level's file holds");
	Check(!AvPxSent_MayBeSent(4.1e9f) && !AvPxSent_MayBeSent(-4.1e9f) && !AvPxSent_MayBeSent(1.0e30f) && !AvPxSent_MayBeSent(-1.0e30f) && !AvPxSent_MayBeSent(FromBits(0x7F7FFFFFu)),
		"and nothing past it: 4,100,000,000, 1e30 and the largest number there is, either sign, may not be sent though they are numbers");

	// A RANGE
	{
		AvPxSentRange const whole = { -1.0f, 29.0f, true }, any = { 0.5f, 2.0f, false };
		bool noneIn = false;

		for (Kind const &kind : kinds)
		{
			noneIn = noneIn || AvPxSent_InRange(FromBits(kind.bits), whole) || AvPxSent_InRange(FromBits(kind.bits), any);
		}

		Check(AvPxSent_InRange(-1.0f, whole) && AvPxSent_InRange(29.0f, whole) && AvPxSent_InRange(0.0f, whole) && !AvPxSent_InRange(30.0f, whole) && !AvPxSent_InRange(-2.0f, whole)
			&& !AvPxSent_InRange(3.5f, whole) && !AvPxSent_InRange(-0.5f, whole), "a range of whole numbers takes its two ends and what lies between, and nothing with a part after the point");
		Check(AvPxSent_InRange(0.5f, any) && AvPxSent_InRange(1.25f, any) && AvPxSent_InRange(2.0f, any) && !AvPxSent_InRange(0.49f, any) && !AvPxSent_InRange(2.01f, any) && !noneIn,
			"a range of any numbers takes its two ends and what lies between; a number that is none or endless is in no range");
	}

	// THE RANGES A LEVEL GIVES
	{
		AvPxSentRange cells[4], unknown[4], lunatic[4], high[4], table[4], withFalls[4], noPlaces[4], water[4], snow[4];

		AvPxSent_CellsRanges(-34000.0, -4000.0, cells);
		AvPxSent_CellsRanges(1.0, 0.0, unknown);
		AvPxSent_CellsRanges(-1.0e30, 1.0e30, lunatic);
		AvPxSent_CellsRanges(2000.0, 9000.0, high);
		AvPxSent_TableRanges(16u, false, table);
		AvPxSent_TableRanges(16u, true, withFalls);
		AvPxSent_TableRanges(0u, true, noPlaces);
		AvPxSent_LipsRanges(8u, true, water);
		AvPxSent_LipsRanges(8u, false, snow);

		Check(cells[0].least == 0.0f && cells[0].most == 1.0f && cells[0].whole && cells[1].least == -1.0f && cells[1].most == 4.0f && cells[2].least > 0.0f && cells[2].most == 100000.0f,
			"the cells: a ground is there or not (0 or 1), a share is -1 to 4, a cell holds over nothing and 100 m at most");
		Check(cells[3].least == -35000.0f && cells[3].most == 1000.0f, "a ground's y: from the level's lowest corner to its highest, a metre past each, and to 0, where a cell with no ground is laid: -35000 to 1000 for corners from -34000 to -4000");
		Check(high[3].least == -1000.0f && high[3].most == 10000.0f, "and for a level that lies all on the other side of 0 (2000 to 9000): -1000 to 10000");
		Check(unknown[3].least == -1000.0f && unknown[3].most == 1000.0f && lunatic[3].least == -1000.0f && lunatic[3].most == 1000.0f,
			"a level whose corners are not known, or are past anything a file holds, leaves a metre round 0: no ground but a cell with none");
		Check(table[0].least == -1.0f && table[3].most == 15.0f && table[2].whole && withFalls[0].least == -17.0f && withFalls[0].most == 15.0f && noPlaces[0].least == -1.0f && noPlaces[0].most == -1.0f,
			"the table of 16 places: none (-1) or place 0 to 15, whole; with falls of their own down to -17, the mark of place 15; a map of no places: none only");
		Check(water[0].least == -1.0f && water[0].most == 7.0f && water[0].whole && water[3].most == 7.0f && snow[0].most == 100000.0f && !snow[0].whole && snow[1].most == 7.0f && snow[1].whole,
			"the lips of 8 places: the three high places are none or place 0 to 7; the first number the same for water (the low place), a hold to 100 m for snow");
		Check(AvPxSent_DoorRange(32).least == 0.0f && AvPxSent_DoorRange(32).most == 32.0f && AvPxSent_DoorRange(32).whole && AvPxSent_DoorRange(-5).most == 0.0f, "a door: none (0) or 1 to the most the game keeps, whole");
	}

	// A SOUND MAP: nothing found, and not a bit of it changed
	for (int form = 0; form < 4; form++)
	{
		bool const water = (form & 1) != 0, falls = form == 3;
		size_t const sheets = form == 0 ? 1u : 2u;
		AvPxSentLists lists = SoundMap(water, sheets, falls);
		AvPxSentLists const before = lists;
		AvPxSentFound found;
		std::vector<std::vector<uint8_t> > marked;
		bool const made = AvPxSent_MakeSound(TheLevel(water, falls), &lists, &found, &marked);

		Check(made && found.numbers == 0 && found.grounds == 0 && found.names == 0 && SameLists(lists, before) && marked.size() == sheets,
			std::string("a sound map (") + (water ? "water" : "snow") + ", " + std::to_string(sheets) + (sheets == 1u ? " sheet" : " sheets") + (falls ? ", with a fall of its own" : "") + "): nothing is found and not a bit of it changes");
	}

	// EACH KIND OF BAD NUMBER IN EACH NUMBER OF EACH LIST IN TURN (7 that are none or endless, 3 that are numbers past anything a level holds): one number is
	// found, its place alone is made no cell, nobody names that place after, every other place keeps its cells to the bit, and every number may be sent
	for (int form = 0; form < 2; form++)
	{
		bool const water = form == 0;
		AvPxSentLists const sound = SoundMap(water, 2u, false);
		size_t const sizes[4] = { kCells * 4u, kCells * 4u, kCells * 4u, kCells };
		long long tries = 0, wrong = 0;

		for (int list = 0; list < 4; list++)
		{
			for (size_t sheet = 0; sheet < (list < 3 ? 2u : 1u); sheet++)
			{
				for (size_t index = 0; index < sizes[list]; index++)
				{
					for (size_t k = 0; k < 10u; k++)
					{
						AvPxSentLists lists = sound;
						AvPxSentFound found;
						std::vector<std::vector<uint8_t> > marked;
						size_t const cell = list == 3 ? index : index / 4u;

						NumberOf(lists, list, sheet, index) = k < 7u ? FromBits(kinds[k].bits) : absurd[k - 7u];

						bool const made = AvPxSent_MakeSound(TheLevel(water, false), &lists, &found, &marked);
						bool const good = made && found.numbers == 1 && found.grounds == 1 && marked.size() == 2u && marked[sheet][cell] == 1 && HoldsAfter(sound, lists, marked, found, water, false);

						tries++;
						wrong += good ? 0 : 1;
					}
				}
			}
		}

		Check(wrong == 0, std::string(water ? "water" : "snow") + ", two sheets: each of 10 bad numbers in each number of the cells, the table, the lips and the doors in turn (" + std::to_string(tries)
			+ " maps): one number found, that place alone no cell and named by nobody, the rest kept to the bit, every number fit to send; wrong in " + std::to_string(wrong));
	}

	// A NUMBER JUST INSIDE ITS RANGE STAYS, JUST OUTSIDE MAKES ITS PLACE NO CELL (two sheets: 16 places)
	{
		struct Row
		{
			int list;
			size_t sheet, index;
			float value;
			bool water, falls, bad;
			char const *what;
		};

		Row const rows[] = {
			{ 0, 0, 3u * 4u + 3u, -35000.0f, true, false, false, "a ground a metre past the level's lowest corner" }, { 0, 0, 3u * 4u + 3u, -35001.0f, true, false, true, "a ground a millimetre further" },
			{ 0, 1, 3u * 4u + 3u, 1000.0f, true, false, false, "a ground a metre past 0" }, { 0, 1, 3u * 4u + 3u, 1001.0f, true, false, true, "a ground a millimetre further" },
			{ 0, 0, 4u * 4u + 2u, 100000.0f, true, false, false, "a hold of 100 m" }, { 0, 0, 4u * 4u + 2u, 100001.0f, true, false, true, "a hold past 100 m" },
			{ 0, 0, 4u * 4u + 2u, 0.0f, false, false, true, "a hold of nothing" }, { 0, 1, 4u * 4u + 2u, -5.0f, false, false, true, "a hold under nothing" },
			{ 0, 0, 0u * 4u + 1u, 3.75f, false, false, false, "a share of 3.75, the most a drift of snow takes" }, { 0, 0, 0u * 4u + 1u, 4.0f, false, false, false, "a share of 4" },
			{ 0, 0, 0u * 4u + 1u, 4.5f, false, false, true, "a share of 4.5" },
			{ 0, 0, 0u * 4u + 1u, -1.0f, true, false, false, "a share of -1, a ceiling's back" }, { 0, 0, 0u * 4u + 1u, -1.5f, true, false, true, "a share of -1.5" },
			{ 0, 0, 7u * 4u + 0u, 0.0f, true, false, false, "no ground (0)" }, { 0, 0, 7u * 4u + 0u, 0.5f, true, false, true, "half a ground" }, { 0, 1, 7u * 4u + 0u, 2.0f, true, false, true, "two grounds" },
			{ 1, 0, 0u * 4u + 2u, 15.0f, true, false, false, "a table naming the last place, 15" }, { 1, 0, 0u * 4u + 2u, 16.0f, true, false, true, "a table naming place 16, off the map" },
			{ 1, 1, 0u * 4u + 2u, 3.5f, true, false, true, "a table naming place 3.5" }, { 1, 1, 0u * 4u + 2u, -2.0f, true, false, true, "a table's -2 where there are no falls of their own" },
			{ 1, 1, 0u * 4u + 2u, -2.0f, true, true, false, "a table's -2 where there are: a fall onto place 0" }, { 1, 0, 0u * 4u + 2u, -17.0f, true, true, false, "a fall onto the last place, -17" },
			{ 1, 0, 0u * 4u + 2u, -18.0f, true, true, true, "a fall onto a place off the map, -18" }, { 1, 0, 0u * 4u + 2u, -0.5f, true, true, true, "a table's -0.5" },
			{ 2, 0, 4u * 4u + 2u, 15.0f, true, false, false, "a lip naming the last place, 15" }, { 2, 1, 4u * 4u + 2u, 16.0f, true, false, true, "a lip naming place 16, off the map" },
			{ 2, 0, 4u * 4u + 0u, 16.0f, true, false, true, "water: a lip's low place off the map" }, { 2, 0, 4u * 4u + 0u, 5000.0f, false, false, false, "snow: a lip holding 5 m" },
			{ 2, 0, 4u * 4u + 0u, 100001.0f, false, false, true, "snow: a lip holding past 100 m" }, { 2, 0, 4u * 4u + 3u, 1.5f, false, false, true, "a lip naming cell 1.5" },
			{ 3, 0, 1u, 32.0f, true, false, false, "door 32" }, { 3, 0, 1u, 33.0f, true, false, true, "door 33" }, { 3, 0, 1u, 1.5f, true, false, true, "door 1.5" }, { 3, 0, 1u, -1.0f, true, false, true, "door -1" },
		};
		std::string wrong;
		int outside = 0, inside = 0;

		for (Row const &row : rows)
		{
			AvPxSentLists lists = SoundMap(row.water, 2u, row.falls);
			AvPxSentLists const before = lists;
			AvPxSentFound found;
			std::vector<std::vector<uint8_t> > marked;
			size_t const cell = row.list == 3 ? row.index : row.index / 4u;

			NumberOf(lists, row.list, row.sheet, row.index) = row.value;

			AvPxSentLists const given = lists;
			bool const made = AvPxSent_MakeSound(TheLevel(row.water, row.falls), &lists, &found, &marked);
			bool const good = made && marked.size() == 2u && (row.bad ? (found.numbers == 1 && found.grounds == 1 && marked[row.sheet][cell] == 1 && HoldsAfter(before, lists, marked, found, row.water, row.falls))
				: (found.numbers == 0 && found.grounds == 0 && SameLists(lists, given)));

			outside += row.bad ? 1 : 0;
			inside += row.bad ? 0 : 1;
			wrong += good ? std::string() : std::string(" [") + row.what + "]";
		}

		Check(wrong.empty(), std::to_string(inside) + " numbers at the end of their range stay as they are, and " + std::to_string(outside) + " just past it (a ground, a hold, a share, a table's and a lip's name, a door) each make their place no cell" + (wrong.empty() ? std::string() : "; wrong:" + wrong));
	}

	// NOBODY NAMES A CELL THAT IS NO CELL. The lips' pass does not ask whether the cell it sheds into has a ground: a name left standing loses water every step
	// (a high cell shedding into a cell that gathers nothing) or makes snow (a low cell landing the hold, -1, of a high cell that is not there)
	for (int form = 0; form < 2; form++)
	{
		bool const water = form == 0;
		std::string const which = water ? "water" : "snow";
		AvPxSentFound found;

		// the LOW cell, 6, is no cell: its high cell, 2, is no lip
		AvPxSentLists low = SoundMap(water, 2u, false);
		low.cells[0][6u * 4u + 3u] = FromBits(0x7FC00000u);

		Check(AvPxSent_MakeSound(TheLevel(water, false), &low, &found) && found.grounds == 1 && low.lips[0][2u * 4u] == -1.0f && low.lips[0][6u * 4u + 1u] == -1.0f && found.names >= 1,
			which + ": a lip's LOW cell made no cell: its high cell is no lip (its first number is none), so it sheds into nowhere no more; counted among the names");

		// the HIGH cell, 2, is no cell: the low cell names it no more
		AvPxSentLists high = SoundMap(water, 2u, false);
		high.cells[0][2u * 4u + 3u] = 1.0e30f;

		Check(AvPxSent_MakeSound(TheLevel(water, false), &high, &found) && found.grounds == 1 && high.lips[0][6u * 4u + 1u] == -1.0f && high.lips[0][2u * 4u] == -1.0f && found.names >= 1,
			which + ": a lip's HIGH cell made no cell: the low cell names it no more, so it lands nothing of a cell that is not there");
	}

	{
		AvPxSentFound found;
		// place 9 (the second sheet's cell 1) is no cell: cells 0 and 2 of its sheet, cell 5 under it, and the first sheet's cell 1 all named it
		AvPxSentLists table = SoundMap(true, 2u, false);
		table.cells[1][1u * 4u + 2u] = 0.0f;   // (its hold is nothing: out of its range)

		Check(AvPxSent_MakeSound(TheLevel(true, false), &table, &found) && found.grounds == 1 && found.names == 4 && table.next[1][0u * 4u + 0u] == -1.0f && table.next[1][2u * 4u + 1u] == -1.0f
			&& table.next[1][5u * 4u + 3u] == -1.0f && table.next[0][1u * 4u + 3u] == -1.0f && !Names(table, true, false, 9u),
			"a place made no cell: its four partners, on both sheets, name it no more (4 names), so the table never passes water toward it");

		// with falls of their own: place 3 is no cell, and cell 7's fall onto it (written -5) is none
		AvPxSentLists fall = SoundMap(true, 2u, true);
		fall.cells[0][3u * 4u + 3u] = FromBits(0xFF800000u);

		Check(AvPxSent_MakeSound(TheLevel(true, true), &fall, &found) && found.grounds == 1 && fall.next[0][7u * 4u + 0u] == -1.0f && !Names(fall, true, true, 3u),
			"a fall of its own onto a place made no cell is no fall: the high cell's mark is none");

		// a door: its face (the first sheet's cell 5) or the cell under it (the second sheet's) made no cell: no door; another cell: the door stays
		AvPxSentLists face = SoundMap(true, 2u, false), underIt = SoundMap(true, 2u, false), other = SoundMap(true, 2u, false);
		face.next[0][5u * 4u + 1u] = 99.0f;
		underIt.cells[1][5u * 4u + 0u] = 0.5f;
		other.cells[1][4u * 4u + 0u] = 0.5f;

		Check(AvPxSent_MakeSound(TheLevel(true, false), &face, &found) && face.doors[5] == 0.0f && AvPxSent_MakeSound(TheLevel(true, false), &underIt, &found) && underIt.doors[5] == 0.0f
			&& AvPxSent_MakeSound(TheLevel(true, false), &other, &found) && other.doors[5] == 3.0f,
			"a door whose face, or whose cell under it, is made no cell is no door (its water has nowhere to fall to); a door beside one keeps its number");
	}

	// A CELL'S FIRST FACE ON ANOTHER SHEET THAN THE FIRST (a level's own floors keep their places, and a shut door's top takes one after them): its lip, its landing and
	// its door go by that place, not by the first sheet's
	{
		AvPxSentFound found;
		std::vector<std::vector<uint8_t> > marked;
		// cells 2, 5 and 6 have their first face on the second sheet: places 10, 13 and 14. Place 10's water falls to the first sheet's cell 7, and the first sheet's cell 3's to place 14
		AvPxSentLists laid = SoundMap(true, 2u, false);
		laid.face = { 0, 0, 1, 0, 0, 1, 1, 0 };
		laid.lips.assign(2u, std::vector<float>(kCells * 4u, -1.0f));
		laid.lips[1][2u * 4u + 0u] = 7.0f;
		laid.lips[0][7u * 4u + 1u] = 10.0f;
		laid.lips[0][3u * 4u + 0u] = 14.0f;
		laid.lips[1][6u * 4u + 1u] = 3.0f;

		AvPxSentLists const whole = laid;

		// the faces read from the cells: a ground with a share is one, a floor under cover (share 0) and a place with no ground are none, and a ceiling's back is
		{
			std::vector<std::vector<float> > cells(3u, std::vector<float>(4u * 4u, 0.0f));
			cells[0][0u * 4u] = 1.0f; cells[0][0u * 4u + 1u] = 1.0f; cells[2][0u * 4u] = 1.0f; cells[2][0u * 4u + 1u] = 1.0f;   // cell 0: on two sheets, the first is taken
			cells[0][1u * 4u] = 1.0f; cells[2][1u * 4u] = 1.0f; cells[2][1u * 4u + 1u] = -1.0f;                                  // cell 1: a floor under cover, a back on the third
			cells[1][2u * 4u] = 1.0f;                                                                                             // cell 2: under cover alone
			cells[1][3u * 4u + 1u] = 1.0f;                                                                                        // cell 3: a share and no ground
			std::vector<std::vector<float> > shorter = cells;
			shorter[0].pop_back();

			Check(AvPxSent_FirstFaces(cells, 4u) == std::vector<int32_t>({ 0, 2, -1, -1 }) && AvPxSent_FirstFaces(shorter, 4u) == std::vector<int32_t>({ 2, 2, -1, -1 }) && AvPxSent_FirstFaces({}, 2u) == std::vector<int32_t>({ -1, -1 })
				&& AvPxSent_FirstFaces(cells, 4u, 2u) == std::vector<int32_t>({ 0, -1, -1, -1 }),
				"a cell's first face is read from the cells' own share of the rain, on whichever sheet it lies; none under cover; a list a number short has none");
		}

		Check(AvPxSent_MakeSound(TheLevel(true, false), &laid, &found) && found.numbers == 0 && found.names == 0 && SameLists(laid, whole),
			"lips between two sheets, both ways, and first faces on the second sheet: sound as they are, and kept to the bit");

		AvPxSentLists lowGone = whole, highGone = whole, faceGone = whole, faceKept = whole, badDoor = whole, badFace = whole, underFace = whole, shortFace = whole, noFace = whole;
		lowGone.cells[1][6u * 4u + 3u] = 1.0e30f;    // place 14, a low place on the second sheet
		highGone.cells[1][2u * 4u + 3u] = 1.0e30f;   // place 10, a high one

		Check(AvPxSent_MakeSound(TheLevel(true, false), &lowGone, &found, &marked) && marked[1][6] == 1 && lowGone.lips[0][3u * 4u] == -1.0f && lowGone.lips[1][2u * 4u] == 7.0f && !Names(lowGone, true, false, 14u),
			"a low place on the second sheet made no cell: the first sheet's lip over it is no lip, and the other lip stays");
		Check(AvPxSent_MakeSound(TheLevel(true, false), &highGone, &found, &marked) && marked[1][2] == 1 && highGone.lips[0][7u * 4u + 1u] == -1.0f && highGone.lips[1][6u * 4u + 1u] == 3.0f && !Names(highGone, true, false, 10u),
			"a high place on the second sheet made no cell: its low cell gathers from it no more, and the other lip stays");

		// (cell 5's door has its face on the second sheet: the first sheet's cell 5 made no cell leaves the door, the second's takes it)
		faceKept.cells[0][5u * 4u + 3u] = 1.0e30f;
		faceGone.cells[1][5u * 4u + 3u] = 1.0e30f;
		badDoor.doors[5] = 99.0f;
		badFace.face[4] = 2;
		underFace.face[4] = -2;
		shortFace.face.pop_back();
		noFace.face[5] = -1;

		Check(AvPxSent_MakeSound(TheLevel(true, false), &noFace, &found) && noFace.doors[5] == 0.0f && found.numbers == 0, "a door in a cell with no first face is no door");

		Check(AvPxSent_MakeSound(TheLevel(true, false), &faceKept, &found) && faceKept.doors[5] == 3.0f && AvPxSent_MakeSound(TheLevel(true, false), &faceGone, &found) && faceGone.doors[5] == 0.0f,
			"a door goes with the place of its own face: that place made no cell, no door");
		Check(AvPxSent_MakeSound(TheLevel(true, false), &badDoor, &found, &marked) && marked[1][5] == 1 && marked[0][5] == 0 && badDoor.doors[5] == 0.0f, "a door the game does not keep marks its face's own place, not the first sheet's");
		Check(!AvPxSent_MakeSound(TheLevel(true, false), &badFace, &found) && !AvPxSent_MakeSound(TheLevel(true, false), &underFace, &found) && !AvPxSent_MakeSound(TheLevel(true, false), &shortFace, &found),
			"a first face on a sheet the level has not, past or under, or a list of faces a cell short: refused");
	}

	// MANY MAPS WITH SEVERAL BAD NUMBERS AT ONCE, anywhere (4000, made by a fixed rule so every run is the same): what must hold after holds in all of them
	{
		uint32_t seed = 20261224u;
		auto next = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
		float const pool[] = { FromBits(0x7FC00000u), FromBits(0x7F800000u), FromBits(0xFF800000u), 1.0e30f, -1.0e30f, 5.0e9f, 99.0f, -7.5f, 16.0f, -40000.0f, 0.5f, 8.0f, 3.0f, 9.0f, -1.0f, 0.0f, -11.0f, 1.0f };
		long long wrong = 0, noCells = 0, names = 0;

		for (int map = 0; map < 4000; map++)
		{
			bool const water = (next() & 1u) != 0u, falls = (next() & 1u) != 0u;
			size_t const sheets = 1u + (next() & 1u);
			AvPxSentLists lists = SoundMap(water, sheets, falls);
			AvPxSentFound found;
			std::vector<std::vector<uint8_t> > marked;
			size_t const poisons = 1u + next() % 6u;

			for (size_t p = 0; p < poisons; p++)
			{
				int const list = (int)(next() % 4u);
				size_t const sheet = list < 3 ? next() % sheets : 0u, index = next() % (list == 3 ? kCells : kCells * 4u);

				NumberOf(lists, list, sheet, index) = pool[next() % (sizeof pool / sizeof pool[0])];
			}

			AvPxSentLists const given = lists;   // (as it was handed over: a number changed to another real one stays)
			bool const good = AvPxSent_MakeSound(TheLevel(water, falls), &lists, &found, &marked) && HoldsAfter(given, lists, marked, found, water, falls);

			wrong += good ? 0 : 1;
			noCells += found.grounds;
			names += found.names;
		}

		Check(wrong == 0 && noCells > 4000 && names > 1000, "4000 maps with 1 to 6 numbers changed anywhere, to a bad one or to another real one (" + std::to_string(noCells) + " places made no cell, " + std::to_string(names)
			+ " names of them made none): every number fit to send, every no cell without a ground and named by nobody, every other place's cells kept to the bit; wrong in " + std::to_string(wrong));
	}

	// LISTS THAT ARE NOT THE SIZE THE MAP SAYS: refused, and nothing changed
	{
		AvPxSentLists const sound = SoundMap(true, 2u, false);
		AvPxSentFound found;
		AvPxSentLevel const level = TheLevel(true, false);
		AvPxSentLevel noCells = level, tooMany = level;
		AvPxSentLists shortLips = sound, shortCells = sound, oneTable = sound, shortDoors = sound, noSheets = sound, nineSheets = sound, kept = sound;

		noCells.cells = 0;
		tooMany.cells = 512u * 512u + 1u;
		shortLips.lips[1].pop_back();
		shortCells.cells[1].pop_back();
		oneTable.next.pop_back();
		shortDoors.doors.pop_back();
		noSheets.cells.clear();
		nineSheets.cells.assign(9u, sound.cells[0]);
		nineSheets.next.assign(9u, sound.next[0]);
		nineSheets.lips.assign(9u, sound.lips[0]);

		AvPxSentLists const shortLipsWas = shortLips, shortCellsWas = shortCells;

		Check(!AvPxSent_MakeSound(level, &shortLips, &found) && SameLists(shortLips, shortLipsWas) && !AvPxSent_MakeSound(level, &shortCells, &found) && SameLists(shortCells, shortCellsWas)
			&& !AvPxSent_MakeSound(level, &oneTable, &found) && !AvPxSent_MakeSound(level, &shortDoors, &found) && !AvPxSent_MakeSound(level, &noSheets, &found) && !AvPxSent_MakeSound(level, &nineSheets, &found)
			&& !AvPxSent_MakeSound(noCells, &kept, &found) && !AvPxSent_MakeSound(tooMany, &kept, &found) && !AvPxSent_MakeSound(level, nullptr, &found) && !AvPxSent_MakeSound(level, &kept, nullptr) && SameLists(kept, sound),
			"a list a number short, a table for one sheet of two, no sheets, nine sheets, a map of no cells or of more than 512 by 512, nothing to work on: refused, and nothing changed");

		AvPxSentLists noTable = SoundMap(false, 1u, false);
		noTable.next.clear();
		noTable.doors.clear();

		Check(AvPxSent_MakeSound(TheLevel(false, false), &noTable, &found) && found.numbers == 0, "snow's map, with no table and no doors at all, is whole as it is");
	}

	// THE SENDER'S OWN LOOK (the map's lists come to it sound; the processor's snow and trail, sent for the check, come as they are): a cell holding a number
	// that may not be sent is laid as no cell, and counted; a marked cell too
	{
		std::vector<float> list = { 3.0f, FromBits(0x7FC00000u), 5.0f, FromBits(0xFF800000u), 9.0f, 1.0e30f, -4.0e9f };
		long long const laid = AvPxSent_LayNoCell(list.data(), 7, 1, kAvPxSentNothing, nullptr);

		Check(laid == 3 && list[0] == 3.0f && list[1] == 0.0f && list[2] == 5.0f && list[3] == 0.0f && list[4] == 9.0f && list[5] == 0.0f && list[6] == -4.0e9f,
			"with no marks given, a cell holding a number that is none, endless or past 4,000,000,000 is laid as no cell, and counted: 3 of 7");

		std::vector<float> four = { 1.0f, 2.0f, 3.0f, 4.0f, FromBits(0x7FC00000u), FromBits(0x7F800000u), 3.0f, FromBits(0xFF800000u), 5.0f, 6.0f, 7.0f, 8.0f };
		std::vector<uint8_t> const mark = { 0, 0, 1 };
		long long const laidFour = AvPxSent_LayNoCell(four.data(), 3, 4, kAvPxSentNone, mark.data());

		Check(laidFour == 2 && four[3] == 4.0f && four[4] == -1.0f && four[6] == -1.0f && four[7] == -1.0f && four[8] == -1.0f && four[11] == -1.0f,
			"three such numbers in one cell lay it once, its sound number with the rest; a marked cell is laid though every number of it is sound: 2 of 3");
	}

	// MARKING BY RANGE, AND NOTHING TO READ OR TO WRITE
	{
		std::vector<float> list = { FromBits(0x7FC00000u), 2.0f, 40.0f };
		std::vector<float> const before = list;
		std::vector<uint8_t> mark(3, 0);
		AvPxSentRange const range = { 0.0f, 10.0f, false };

		Check(AvPxSent_MarkOutside(list.data(), 3, 1, &range, mark.data()) == 2 && mark[0] == 1 && mark[1] == 0 && mark[2] == 1 && SameBits(list, before), "marking by a range of 0 to 10: a number that is none and a 40 are marked, a 2 is not, and the list is only read");

		std::vector<uint8_t> none(3, 0);

		Check(AvPxSent_MarkOutside(nullptr, 3, 1, &range, none.data()) == 0 && AvPxSent_MarkOutside(list.data(), 3, 1, nullptr, none.data()) == 0 && AvPxSent_MarkOutside(list.data(), 3, 1, &range, nullptr) == 0
			&& AvPxSent_MarkOutside(list.data(), 3, 0, &range, none.data()) == 0 && AvPxSent_MarkOutside(list.data(), 3, 5, &range, none.data()) == 0 && AvPxSent_MarkOutside(list.data(), 0, 1, &range, none.data()) == 0
			&& none[0] == 0 && none[1] == 0 && none[2] == 0, "marking with no list, no ranges, no marks, no cells, or 0 or 5 numbers a cell: nothing is marked");
		Check(AvPxSent_LayNoCell(nullptr, 2, 1, kAvPxSentNothing, nullptr) == 0 && AvPxSent_LayNoCell(list.data(), 2, 1, nullptr, nullptr) == 0 && AvPxSent_LayNoCell(list.data(), 2, 0, kAvPxSentNothing, nullptr) == 0
			&& AvPxSent_LayNoCell(list.data(), 2, 5, kAvPxSentNothing, nullptr) == 0 && AvPxSent_LayNoCell(list.data(), 0, 1, kAvPxSentNothing, nullptr) == 0 && SameBits(list, before),
			"laying with no list, no numbers for no cell, no cells, or 0 or 5 numbers a cell: nothing is written");
	}

	// A PASS'S OWN NUMBERS
	{
		float const sound[8] = { 0.25f, 0.5f, 1000.0f, 0.03f, 0.0f, 1000.0f, 1.0f / 60.0f, 3000.0f };
		bool refused = true;

		for (Kind const &kind : kinds)
		{
			for (int place = 0; place < 8; place++)
			{
				float numbers[8];

				memcpy(numbers, sound, sizeof numbers);
				numbers[place] = FromBits(kind.bits);
				refused = refused && !AvPxSent_AllNumbers(numbers, 8);
			}
		}

		Check(AvPxSent_AllNumbers(sound, 8), "a pass's eight numbers, all sound: they are all numbers");
		Check(refused, "each of the 7 kinds that are none or endless in each of the eight places in turn (56 lists): not all numbers, every time");
		Check(AvPxSent_AllNumbers(nullptr, 0) && !AvPxSent_AllNumbers(nullptr, 4) && AvPxSent_AllNumbers(sound, 0), "no numbers at all: yes; a count with no list: no");
	}

	// WHAT "NO CELL" IS: numbers themselves, inside their own ranges, and the ones the passes read as nothing there
	{
		AvPxSentRange cells[4], table[4];
		bool fit = true;

		AvPxSent_CellsRanges(-34000.0, -4000.0, cells);
		AvPxSent_TableRanges(16u, false, table);

		for (int k = 0; k < 4; k++)
		{
			fit = fit && AvPxSent_InRange(kAvPxSentNoCell[k], cells[k]) && AvPxSent_InRange(kAvPxSentNone[k], table[k]) && AvPxSent_MayBeSent(kAvPxSentNothing[k]);
		}

		Check(fit && kAvPxSentNoCell[0] == 0.0f && kAvPxSentNoCell[2] > 0.0f && kAvPxSentNone[0] == -1.0f && kAvPxSentNone[3] == -1.0f && kAvPxSentNothing[0] == 0.0f,
			"the numbers for no cell are inside the ranges themselves: no ground with a hold over 0 for the cells, -1 for the tables, 0 for the rest");
	}

	// THE CARD'S OWN FILE: one way in, and the look is on it
	std::string const card = FileText(Top() / "avpx" / "renderer" / "shared" / "snow_card_draw.cpp");
	size_t const sendAt = card.find("SentPicture Send(LPDIRECT3DDEVICE9 device, int x, int z, int numbers, const float *from, const float *noCell, long long *laid)");
	size_t const sendEnds = sendAt == std::string::npos ? std::string::npos : card.find("\n\t}", sendAt);
	std::string const send = (sendAt != std::string::npos && sendEnds != std::string::npos) ? card.substr(sendAt, sendEnds - sendAt) : std::string();
	// (THE ONE WRITE: the one place the file opens a picture to write, for a picture made whole by the sender and for a window of one already sent alike)
	size_t const layAt = card.find("bool Lay(IDirect3DTexture9 *into, RECT const *band, size_t across, size_t down, int numbers, const float *from, const float *noCell, long long *laid)");
	size_t const layEnds = layAt == std::string::npos ? std::string::npos : card.find("\n\t}", layAt);
	std::string const lay = (layAt != std::string::npos && layEnds != std::string::npos) ? card.substr(layAt, layEnds - layAt) : std::string();
	size_t const windowAt = card.find("bool SendWindow(SentPicture const &into, AvPxCardRect const &w, int numbers, std::vector<float> const &from, const float *noCell, long long *laid)");
	size_t const windowEnds = windowAt == std::string::npos ? std::string::npos : card.find("\n\t}", windowAt);
	std::string const window = (windowAt != std::string::npos && windowEnds != std::string::npos) ? card.substr(windowAt, windowEnds - windowAt) : std::string();

	Check(!send.empty() && !lay.empty() && !window.empty() && card.find("#include \"card_sent_sound.h\"") != std::string::npos,
		"SOURCE: the card's file has its one sender, its window form and the one write they both go through, each taking the numbers for no cell and a count");
	// (A SENT PICTURE IS TWO: the card's own, which every pass reads, and its copy in plain memory, the only one the processor writes. The copy is made in the sender; the card's own
	// in one place, and filled from the copy alone, by the one function that copies)
	size_t const copyAt = card.find("bool CopyToTheCard(LPDIRECT3DDEVICE9 device, SentPicture const &p, RECT const *band)");
	size_t const copyEnds = copyAt == std::string::npos ? std::string::npos : card.find("\n\t}", copyAt);
	std::string const copy = (copyAt != std::string::npos && copyEnds != std::string::npos) ? card.substr(copyAt, copyEnds - copyAt) : std::string();
	size_t const onCardAt = card.find("bool PutOnTheCard(LPDIRECT3DDEVICE9 device, SentPicture &p)");
	size_t const onCardEnds = onCardAt == std::string::npos ? std::string::npos : card.find("\n\t}", onCardAt);
	std::string const onCard = (onCardAt != std::string::npos && onCardEnds != std::string::npos) ? card.substr(onCardAt, onCardEnds - onCardAt) : std::string();

	Check(CountOf(card, "D3DPOOL_MANAGED") == 0 && CountOf(send, "D3DPOOL_SYSTEMMEM") == 1 && CountOf(card, "D3DPOOL_SYSTEMMEM, &made.kept") == 1
		&& CountOf(card, "D3DPOOL_DEFAULT, &p.onCard") == 1 && CountOf(onCard, "D3DPOOL_DEFAULT, &p.onCard") == 1,
		"SOURCE: the file makes one kind of picture to fill from the processor, in plain memory, and makes it in the sender only; the card's own beside it is made in one place");
	Check(!copy.empty() && CountOf(card, "->UpdateSurface(") == 1 && CountOf(copy, "->UpdateSurface(") == 1 && copy.find("kept.Width != own.Width || kept.Height != own.Height || kept.Format != own.Format") != std::string::npos
		&& copy.find("band->left < 0 || band->top < 0 || band->right <= band->left || band->bottom <= band->top || band->right > (LONG)own.Width || band->bottom > (LONG)own.Height") != std::string::npos,
		"SOURCE: the card's own is filled in one place, from a copy of its own size and kind, by a part that lies inside it");
	Check(CountOf(card, "LockRect(") == 2 && CountOf(lay, "into->LockRect(0, &locked, band, 0)") == 1 && CountOf(card, "D3DLOCK_READONLY") == 1,
		"SOURCE: the file opens a picture to write in one place only, the one write (its one other opening is the developer's measure, to read)");
	Check(CountOf(card, "!Lay(") == 2 && CountOf(send, "if (!Lay(made.kept, nullptr, (size_t)x, (size_t)z, numbers, from, noCell, laid) || !PutOnTheCard(device, made))") == 1
		&& CountOf(window, "!Lay(into.kept, &band, across, down, numbers, from.data() + (size_t)s * down * row, noCell, laid) || !CopyToTheCard(card.device, into, &band)") == 1,
		"SOURCE: and the sender and its window form reach a picture through it alone, each passing on its numbers for no cell and its count");

	size_t const copied = lay.find("memcpy(to, from + r * row, row * sizeof(float));");
	size_t const looked = lay.find("*laid += AvPxSent_LayNoCell(to, across, numbers, noCell, nullptr);");
	size_t const closed = lay.find("into->UnlockRect(0);");

	Check(CountOf(lay, "memcpy(") == 1 && CountOf(send, "memcpy(") == 0 && CountOf(window, "memcpy(") == 0 && copied != std::string::npos && looked != std::string::npos
		&& closed != std::string::npos && copied < looked && looked < closed,
		"SOURCE: every row the one write copies is looked at, cell by cell, before the picture is closed");
	Check(send.find("if ((numbers != 1 && numbers != 4) || x < 1 || z < 1 || !from || !noCell || !laid)") != std::string::npos, "SOURCE: the sender sends nothing without the numbers for no cell and a count, or for a picture that is not 1 or 4 numbers a cell");
	Check(lay.find("if (!into || (numbers != 1 && numbers != 4) || across < 1 || down < 1 || !from || !noCell || !laid || FAILED(into->GetLevelDesc(0, &is))") != std::string::npos
		&& lay.find("bool const fitsTheBand = band ? (band->left >= 0 && band->top >= 0 && band->right <= (LONG)is.Width && band->bottom <= (LONG)is.Height && band->right > band->left") != std::string::npos
		&& lay.find("&& band->bottom > band->top && (size_t)(band->right - band->left) == across && (size_t)(band->bottom - band->top) == down) : (across == (size_t)is.Width && down == (size_t)is.Height);") != std::string::npos
		&& lay.find("if (!fitsTheBand || FAILED(into->LockRect(0, &locked, band, 0)))") != std::string::npos
		&& window.find("if ((numbers != 1 && numbers != 4) || !into.kept || !into.onCard || !noCell || !laid || w.x0 < 0 || w.z0 < 0 || w.x1 < w.x0 || w.z1 < w.z0 || w.x1 >= card.cellsX || w.z1 >= card.cellsZ") != std::string::npos,
		"SOURCE: and neither the one write nor the window form opens a picture without them, nor the window form for a window off the map or turned round; and the one write copies only the rows and texels it opened: the band's own, inside the picture, or with none the picture's own");

	// (every place the file calls the sender: the statement up to its end names the count it adds to)
	size_t sends = 0, counted = 0;

	for (size_t at = card.find(" Send(device, "); at != std::string::npos; at = card.find(" Send(device, ", at + 1))
	{
		size_t const ends = card.find(';', at);

		sends++;
		counted += (ends != std::string::npos && card.substr(at, ends - at).find(", &laid)") != std::string::npos) ? 1 : 0;
	}

	Check(sends >= 3 && counted == sends, "SOURCE: every picture sent goes through it with its count (" + std::to_string(sends) + " places send, " + std::to_string(counted) + " with a count)");

	// (and every place the file calls the window form: the same)
	size_t windowSends = 0, windowCounted = 0;

	for (size_t at = card.find("!SendWindow("); at != std::string::npos; at = card.find("!SendWindow(", at + 1))
	{
		size_t const ends = card.find(';', at);

		windowSends++;
		windowCounted += (ends != std::string::npos && card.substr(at, ends - at).find(", &laid)") != std::string::npos) ? 1 : 0;
	}

	Check(windowSends >= 2 && windowCounted == windowSends && CountOf(card, "SendWindow(") == windowSends + 1,
		"SOURCE: every window sent goes through the window form with its count (" + std::to_string(windowSends) + " places send, " + std::to_string(windowCounted) + " with a count)");

	// AFTER A LOST DEVICE the card's own pictures are gone and the copies are not: each is put back whole from its copy before anything asks whether the map is new, so the
	// map, with every window written since, is there again without being made again; one that can't be put back makes the map again whole
	{
		size_t const hookAt = card.find("void ReleaseForReset(void *cardItself)");
		std::string const hook = hookAt == std::string::npos ? std::string() : card.substr(hookAt, card.find("\n\t}", hookAt) - hookAt);
		size_t const readyAt = card.find("bool Ready(LPDIRECT3DDEVICE9 device, AvPxBuildUpCard const &inputs)");
		size_t const backAt = readyAt == std::string::npos ? std::string::npos : card.find("PutTheSentBack(device, &allBack)", readyAt);
		size_t const anewAt = readyAt == std::string::npos ? std::string::npos : card.find("bool const anew = card.windowsFailed", readyAt);

		Check(hook.find("for (SentPicture *const p : AllSent(*c))") != std::string::npos && hook.find("p->onCard->Release();") != std::string::npos && hook.find("kept") == std::string::npos,
			"SOURCE: the lost device's hook lets go of the card's own of every sent picture, and of no copy");
		Check(backAt != std::string::npos && anewAt != std::string::npos && backAt < anewAt, "SOURCE: and the next frame puts them back from the copies before it asks whether the map is new");
		// (every sent picture the card has is in the one list the hook, the putting back and the letting go all walk: a field left out of it would be lost with the device)
		size_t const listAt = card.find("AllSent(Card &c)");
		std::string const list = listAt == std::string::npos ? std::string() : card.substr(listAt, card.find("\n\t}", listAt) - listAt);
		std::string const fields = card.substr(0, listAt == std::string::npos ? 0 : listAt);
		size_t named = 0;

		for (size_t at = fields.find("\t\tSentPicture "); at != std::string::npos; at = fields.find("\t\tSentPicture ", at + 1))
		{
			size_t const from = at + 14, to = fields.find(';', from);
			std::string const field = fields.substr(from, to - from);

			named++;
			Check(list.find("&c." + field + ",") != std::string::npos || list.find("&c." + field + " ") != std::string::npos, "SOURCE: the sent picture " + field + " is in the list of them all");
		}

		Check(named == 12, "SOURCE: the card has 12 sent pictures (" + std::to_string(named) + ")");
	}

	// THE MAP'S LISTS: made sound together, once, on copies; and from there to the end of the sending nothing reads the build-up's own lists
	{
		size_t const from = card.find("AvPxSent_MakeSound(level, &lists, &found, &noCells)");
		size_t const to = from == std::string::npos ? std::string::npos : card.find("card.inputsVersion = inputs.version;", from);
		std::string const after = (from != std::string::npos && to != std::string::npos) ? card.substr(from, to - from) : std::string();
		char const *const own[] = { "inputs.cells", "inputs.lips", "inputs.next", "inputs.doors" };
		size_t ownRead = 0;

		for (char const *list : own)
		{
			ownRead += CountOf(after, list);
		}

		// (the map's pictures are sent there by put, for a new map and for windows alike: below, which says it passes the count on)
		Check(CountOf(card, "AvPxSent_MakeSound(") == 1 && after.size() > 500u && ownRead == 0 && CountOf(after, "put(card.") >= 8,
			"SOURCE: the map's lists are made sound together once, and everything sent after is made from those copies: the build-up's own lists are read " + std::to_string(ownRead) + " times there");
		Check(card.find("level.leastY = inputs.leastY;") != std::string::npos && card.find("level.mostY = inputs.mostY;") != std::string::npos && card.find("level.mostDoors = AvPxRainDoors::kMost;") != std::string::npos
			&& card.find("level.water = inputs.water;") != std::string::npos, "SOURCE: with the level's own lowest and highest corner, its material and the game's doors for the ranges");
		Check(card.find("THE MAP'S NUMBERS HELD ") != std::string::npos, "SOURCE: and the log says how many numbers, how many grounds and how many names, when there are any");
	}

	// THE LIMITS AGAINST THE BUILD-UP'S OWN SUMS (a limit under what a real cell holds takes that cell off the card: the share's first limit did). The lines that
	// make the numbers are read here letter for letter, so whoever changes one of them meets this row and the limit beside it
	{
		std::string const sums = FileText(Top() / "avpx" / "game" / "weather-water" / "avpx_weather_buildup.cpp");
		std::string const heights = FileText(Top() / "avpx" / "game" / "weather-water" / "avpx_weather_buildup.h");
		std::string const material = FileText(Top() / "avpx" / "game" / "weather-water" / "card_material.h");
		std::string const map = FileText(Top() / "avpx" / "game" / "weather-water" / "water_map.cpp");   // (the water map's own making: the relief is made there)

		Check(sums.find("return (float)(0.5 + n);") != std::string::npos && sums.find("double const n = 0.65 * Smooth01(x, z, 4000.0) + 0.35 * Smooth01(x + 7919.0, z - 3571.0, 1500.0);") != std::string::npos
			&& sums.find("share[c] = SnowShareAt(m.originX + (cx + 0.5) * m.cellSize, m.originZ + (cz + 0.5) * m.cellSize) * (1.0f + 1.5f * boost[c]);") != std::string::npos
			&& sums.find("boost[c] = std::max(boost[c], (float)(fall * fall * (3.0 - 2.0 * fall) * lean));") != std::string::npos && kAvPxSentMostShare >= 1.5f * 2.5f,
			"SOURCE: the snow's share is 0.5 to 1.5 by its place, times 1 to 2.5 in a drift: 3.75 at most, and the share's limit is not under it");
		Check(sums.find("cap[c] = (float)(kAvPxSnowFullDepth + (kAvPxSnowDriftDepth - kAvPxSnowFullDepth) * boost[c]);") != std::string::npos && heights.find("int const kAvPxSnowDriftDepth = 600;") != std::string::npos
			&& sums.find("= waterMaterial ? (float)numbers.capMm : std::max(1.0f, snowCap[0][c]);") != std::string::npos && kAvPxSentMostHoldMm >= 600.0f && kAvPxSentLeastHoldMm <= 1.0f,
			"SOURCE: the snow's hold is 1 mm at least and a drift's 600 mm at most: inside the hold's limits");
		Check(sums.find("= waterMaterial ? AvPxCardMaterial_RainShareOf(back) : snowShare[0][c];") != std::string::npos && material.find("float const kAvPxCardShareOnABack = -1.0f;") != std::string::npos
			&& material.find("return onACeilingsBack ? kAvPxCardShareOnABack : 1.0f;") != std::string::npos && kAvPxSentLeastShare <= -1.0f,
			"SOURCE: the rain's share is 1, or -1 on a ceiling's back: inside the share's limits");
		Check(map.find("uneven[(size_t)cz * (size_t)cellsX + (size_t)cx] = (float)((n - 0.5) * 100.0);") != std::string::npos && kAvPxSentGroundMarginMm >= 50.0f + 2.0f,
			"SOURCE: a ground's unevenness is 50 mm either way: inside the ground's margin past the level's corners");
	}

	// THE LEVEL'S OWN LOWEST AND HIGHEST CORNER is taken from every polygon the map is made from, and handed to the card with its inputs
	{
		std::string const buildUp = FileText(Top() / "avpx" / "game" / "weather-water" / "avpx_weather_buildup.cpp");
		size_t const reset = buildUp.find("levelLeastY = 1;\r\n\tlevelMostY = 0;\r\n\r\n\tfor (AlienWaysPolygon const &p : polygons)");
		size_t const least = buildUp.find("levelLeastY = first ? p.y[k] : std::min<long long>(levelLeastY, p.y[k]);");
		size_t const most = buildUp.find("levelMostY = first ? p.y[k] : std::max<long long>(levelMostY, p.y[k]);");

		Check(reset != std::string::npos && least != std::string::npos && most != std::string::npos && reset < least && least < most && buildUp.find("for (int k = 0; k < p.corners && k < kAlienWaysMostCorners; k++)") != std::string::npos,
			"SOURCE: the build-up starts the two again for each level and takes them over every corner of every polygon of the level's list");
		Check(buildUp.find("card.leastY = (double)levelLeastY;") != std::string::npos && buildUp.find("card.mostY = (double)levelMostY;") != std::string::npos, "SOURCE: and the card's inputs carry them");
	}

	size_t const passAt = card.find("bool Pass(effectID_t effect, IDirect3DTexture9 *into");
	size_t const passLooks = card.find("if (registers > 0 && !AvPxSent_AllNumbers(numbers, numbers ? (size_t)registers * 4u : 0u))", passAt == std::string::npos ? 0 : passAt);
	size_t const passSends = card.find("seam.ScreenConstants(firstNumbers, numbers, registers);", passAt == std::string::npos ? 0 : passAt);

	Check(passAt != std::string::npos && passLooks != std::string::npos && passSends != std::string::npos && passLooks < passSends && CountOf(card, "seam.ScreenConstants(firstNumbers, numbers, registers);") == 1,
		"SOURCE: a pass looks at its own numbers before it sends them, and is not drawn with one that is none or endless");
	// (a pass not drawn ends the frame's steps: a later pass drawn on its own would take the last step's flows off the water a second time)
	Check(card.find("for (int k = 0; k < steps && done; k++)") != std::string::npos && card.find("done = OneStep(inputs);") != std::string::npos
		&& card.find("if (!OneStep(inputs))\r\n\t\t\t{\r\n\t\t\t\treturn false;") != std::string::npos,
		"SOURCE: and a step that was not drawn whole ends the frame's steps: nothing after it is drawn");

	// THE MAP'S PICTURES ARE SENT TALL (water_tall.h): every one goes through the tall sender, which looks once more before the places are named and passes its
	// count on to the one sender
	{
		size_t const tallAt = card.find("SentPicture SendTall(LPDIRECT3DDEVICE9 device");
		size_t const tallEnds = tallAt == std::string::npos ? std::string::npos : card.find("\n\t}", tallAt);
		std::string const tall = (tallAt != std::string::npos && tallEnds != std::string::npos) ? card.substr(tallAt, tallEnds - tallAt) : std::string();
		size_t const noCellLaid = tall.find("laid += AvPxSent_LayNoCell(tall.data(), tall.size() / numbersACell, (int)numbersACell, noCell, nullptr);");
		size_t const namedAt = tall.find("AvPxTall_NameThePlaces(");
		size_t const sentAt = tall.find("return Send(device, card.cellsX, TallRows(), (int)numbersACell, tall.data(), noCell, &laid);");

		Check(noCellLaid != std::string::npos && namedAt != std::string::npos && sentAt != std::string::npos && noCellLaid < namedAt && namedAt < sentAt && tall.find("const float *noCell, long long &laid") != std::string::npos,
			"SOURCE: the tall sender makes a cell that may not be sent no cell, and only then names the places and sends; it takes no call without the numbers for no cell and the count");

		size_t tallSends = 0, tallCounted = 0;

		for (size_t at = card.find(" SendTall(device, "); at != std::string::npos; at = card.find(" SendTall(device, ", at + 1))
		{
			size_t const ends = card.find(';', at);
			std::string const statement = card.substr(at, ends == std::string::npos ? std::string::npos : ends - at);

			tallSends++;
			tallCounted += statement.find(", laid") != std::string::npos ? 1 : 0;
		}

		// EVERY PICTURE OF THE MAP goes through put (Ready), which sends it whole by the tall sender, or its windows by the window form, giving the count to both
		size_t const putAt = card.find("auto put = [&](SentPicture const &had, unsigned listsOfIt, int border");
		size_t const putEnds = putAt == std::string::npos ? std::string::npos : card.find("\n\t\t\t};", putAt);
		std::string const put = (putAt != std::string::npos && putEnds != std::string::npos) ? card.substr(putAt, putEnds - putAt) : std::string();
		bool const putCounts = put.find("return SendTall(device, these, numbersACell, filler, names, noCell, laid, fallsToo);") != std::string::npos
			&& put.find("noCell, names, fallsToo, rect, &texels, &laid)") != std::string::npos && put.find("!SendWindow(had, rect, (int)numbersACell, texels, noCell, &laid)") != std::string::npos;

		Check(tallSends >= 3 && tallCounted == tallSends && putCounts && CountOf(card, "put(card.") >= 8,
			"SOURCE: every picture of the map sent tall gives the count (" + std::to_string(tallSends) + " places send, " + std::to_string(tallCounted) + " with it; the map's "
			+ std::to_string(CountOf(card, "put(card.")) + " pictures through put, which gives it to the tall sender and the window form" + (putCounts ? "" : ": IT DOES NOT") + ")");
	}

	// NO OTHER FILE OF THE DIRECT3D 9 RENDERER SENDS A PICTURE OF NUMBERS WITH A POINT (it is the only renderer that steps the card: snow_card_draw.cpp is left out of
	// every other). A picture made to be filled from the processor (not one to draw into) is of whole numbers there, which cannot hold a number that is none: each
	// names such a kind, or takes its kind from its caller in a file that names no kind with a point anywhere (the game's own image loaders)
	{
		int made = 0, withPoint = 0, fromCaller = 0, callerCouldPoint = 0;
		std::string where;
		char const *const folders[2] = { "direct3d9", "shared" };

		for (char const *folder : folders)
		{
			for (std::filesystem::directory_entry const &entry : std::filesystem::recursive_directory_iterator(Top() / "avpx" / "renderer" / folder))
			{
				std::string const name = entry.path().filename().string();

				if (!entry.is_regular_file() || (entry.path().extension() != ".cpp" && entry.path().extension() != ".h") || name == "snow_card_draw.cpp")
				{
					continue;
				}

				std::string const text = FileText(entry.path());
				bool const namesAPoint = text.find("16F") != std::string::npos || text.find("32F") != std::string::npos;

				for (size_t at = text.find("->CreateTexture("); at != std::string::npos; at = text.find("->CreateTexture(", at + 1))
				{
					size_t const ends = text.find(", NULL)", at);
					std::string const statement = text.substr(at, ends == std::string::npos ? std::string::npos : ends - at);

					if (statement.find("D3DUSAGE_RENDERTARGET") != std::string::npos || statement.find("D3DUSAGE_DEPTHSTENCIL") != std::string::npos)
					{
						continue;   // a picture to draw into: the card writes it, nothing is sent
					}

					made++;

					if (statement.find("16F") != std::string::npos || statement.find("32F") != std::string::npos)
					{
						withPoint++;
						where += " " + name;
					}
					else if (statement.find("D3DFMT_") == std::string::npos)
					{
						fromCaller++;
						callerCouldPoint += namesAPoint ? 1 : 0;
						where += namesAPoint ? " " + name : std::string();
					}
				}
			}
		}

		Check(made >= 10 && withPoint == 0, "SOURCE: of the " + std::to_string(made) + " other pictures the Direct3D 9 renderer makes to fill from the processor, none names a kind with a point" + (withPoint ? ":" + where : std::string()));
		Check(callerCouldPoint == 0, "SOURCE: and the " + std::to_string(fromCaller) + " of them that take their kind from their caller are in files that name no kind with a point at all" + (callerCouldPoint ? ":" + where : std::string()));
	}

	printf("\n%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
