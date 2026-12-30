// The test for avpx/game/weather-water/water_under_cover.h: WATER UNDER COVER, the table of which cell the water passes to when a place has a ground under its roof.
// What must hold: with no ground under cover anywhere the table is today's (every open cell's partner is the open cell beside it), so "open water is not rerouted" is a test,
// not a promise; beside a bridge the yard's partner is the ground under the deck, not the deck; a wall or a shut door between stops a pair and something low does not; a ground
// under cover never takes an open pair that is within the pipe's limit; every partner's partner back is the place itself (or water would be made or lost), on a field of chance
// too; and sizes that are no map's are refused (Tao 3: they come from a level). Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a
// non-zero result if any check failed. It runs none of the game.
// It also READS the card's step (avpx/renderer/shared/snow_card_draw.cpp FluxAndFall) as text and holds the order of its passes: with two sheets, both sheets' flux must
// be worked out from the depths of the last step before either sheet's fall is written, and both falls must read the new flux of both. Out of that order a pipe between
// the sheets is read at two different moments by its two ends and water is made or lost at every way in, which no picture would show.

#include <math.h>
#include <stdint.h>   // uint32_t: a none's bits for the rows
#include <stdio.h>
#include <string.h>   // memcpy: the same

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "water_under_cover.h"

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

// One of the game's source files as text, found from this file's own place, with Windows line ends made plain. A file that can't be read is empty, and the checks on it fail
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

// The text from one piece up to another after it; empty when either is missing
static std::string Between(std::string const &text, std::string const &from, std::string const &to)
{
	std::string::size_type const a = text.find(from);
	std::string::size_type const b = a == std::string::npos ? a : text.find(to, a);

	return b == std::string::npos ? std::string() : text.substr(a, b - a);
}

// Each piece is in the text exactly once, and they come in this order
static bool OnceEachInOrder(std::string const &text, std::vector<std::string> const &pieces)
{
	std::string::size_type last = 0;

	for (std::string const &piece : pieces)
	{
		std::string::size_type const at = text.find(piece);

		if (at == std::string::npos || text.find(piece, at + 1) != std::string::npos || at < last)
		{
			return false;
		}

		last = at;
	}

	return true;
}

// A strip or a field of cells to try the rule on
struct Field
{
	int cellsX, cellsZ;
	std::vector<uint8_t> open0, has1;
	std::vector<float> ground0, ground1;
};

static Field Flat(int cellsX, int cellsZ)
{
	size_t const cells = (size_t)cellsX * (size_t)cellsZ;
	Field f = { cellsX, cellsZ, std::vector<uint8_t>(cells, 1), std::vector<uint8_t>(cells, 0), std::vector<float>(cells, 0.0f), std::vector<float>(cells, 0.0f) };
	return f;
}

// A deck over cell c: its open ground goes up to the deck (y down: less is higher) and the old ground is under cover
static void Deck(Field *f, int c, float deckY, float underY)
{
	f->ground0[(size_t)c] = deckY;
	f->has1[(size_t)c] = 1;
	f->ground1[(size_t)c] = underY;
}

static int32_t Place(Field const &f, int sheet, int c)
{
	return (int32_t)(sheet * f.cellsX * f.cellsZ + c);
}

static int32_t Next(Field const &f, AvPxUnderCoverLinks const &links, int sheet, int c, int side)
{
	return links.next[(size_t)Place(f, sheet, c) * 4u + (size_t)side];
}

static AvPxUnderCoverBetween NothingBetween(int, size_t, int, size_t)
{
	return kAvPxUnderCoverClear;
}

// Every partner's partner back is the place itself; every partner is a ground that is there, in the cell beside, on that side
static bool Sound(Field const &f, AvPxUnderCoverLinks const &links)
{
	int const cells = f.cellsX * f.cellsZ;
	int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };

	if (links.next.size() != (size_t)cells * 8u)
	{
		return false;
	}

	for (int sheet = 0; sheet < 2; sheet++)
	{
		for (int c = 0; c < cells; c++)
		{
			for (int side = 0; side < 4; side++)
			{
				int32_t const to = Next(f, links, sheet, c, side);
				bool const here = sheet == 0 ? f.open0[(size_t)c] != 0 : f.has1[(size_t)c] != 0;

				if (to == kAvPxUnderCoverNone)
				{
					continue;
				}

				if (!here || to < 0 || to >= cells * 2)
				{
					return false;
				}

				int const toSheet = to / cells, toCell = to % cells;
				int const nx = c % f.cellsX + stepX[side], nz = c / f.cellsX + stepZ[side];

				if (nx < 0 || nz < 0 || nx >= f.cellsX || nz >= f.cellsZ || toCell != nz * f.cellsX + nx)
				{
					return false;
				}

				if (!(toSheet == 0 ? f.open0[(size_t)toCell] != 0 : f.has1[(size_t)toCell] != 0))
				{
					return false;
				}

				if (Next(f, links, toSheet, toCell, AvPxUnderCover_Back(side)) != Place(f, sheet, c))
				{
					return false;
				}
			}
		}
	}

	return true;
}

// TODAY'S TWO GROUNDS THROUGH THE TABLE OVER ANY SHEETS: a field's lists as two sheets (sheet 0 the open ground, sheet 1 the ground under cover, each one part),
// handed to AvPxUnderCover_LinkFloors. On two grounds a cell it makes the very table and counts the two-ground maker made (the 4000 maps below hold that), so
// the scenes keep their answers through the one maker the game keeps
template <class Between>
static bool TwoGroundLink(int cellsX, int cellsZ, std::vector<uint8_t> const &open0, std::vector<float> const &ground0, std::vector<uint8_t> const &has1,
	std::vector<float> const &ground1, double limit, Between between, AvPxUnderCoverLinks *links)
{
	AvPxUnderCoverFloors floors;

	floors.sheets = 2;
	floors.has = { open0, has1 };
	floors.ground = { ground0, ground1 };
	floors.part = { std::vector<int32_t>(open0.size(), 0), std::vector<int32_t>(has1.size(), 1) };
	floors.sky.assign(open0.size(), -1);

	for (size_t c = 0; c < open0.size(); c++)
	{
		floors.sky[c] = open0[c] ? 0 : -1;
	}

	return AvPxUnderCover_LinkFloors(cellsX, cellsZ, floors, limit, between, links, nullptr);
}

int main()
{
	printf("the sides\n");
	Check(AvPxUnderCover_Back(0) == 1 && AvPxUnderCover_Back(1) == 0 && AvPxUnderCover_Back(2) == 3 && AvPxUnderCover_Back(3) == 2, "+x and -x look back at each other, +z and -z too");

	printf("no ground under cover: today's table\n");
	{
		Field f = Flat(4, 3);
		f.open0[5] = 0;            // one closed cell in the middle
		f.ground0[2] = -5000.0f;   // one open cell 5 m up: a step far past the limit
		AvPxUnderCoverLinks links;
		bool const made = TwoGroundLink(f.cellsX, f.cellsZ, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
		bool today = made;
		int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };

		for (int c = 0; c < 12 && today; c++)
		{
			for (int side = 0; side < 4; side++)
			{
				int const nx = c % 4 + stepX[side], nz = c / 4 + stepZ[side];
				bool const beside = nx >= 0 && nz >= 0 && nx < 4 && nz < 3 && f.open0[(size_t)c] && f.open0[(size_t)(nz * 4 + nx)];
				today = today && Next(f, links, 0, c, side) == (beside ? Place(f, 0, nz * 4 + nx) : kAvPxUnderCoverNone) && Next(f, links, 1, c, side) == kAvPxUnderCoverNone;
			}
		}

		Check(today, "every open cell's partner on each side is the open cell beside it, near or far; a closed cell and the map's border have none; sheet 1 is empty");
		Check(Sound(f, links), "and every partner's partner back is the place itself");
		Check(links.openPairs + links.openFarPairs == 13 && links.openFarPairs == 3 && links.underPairs == 0 && links.crossPairs == 0 && links.openFarLost == 0,
			"13 pairs counted (17 in a 4 x 3 map less the closed cell's 4), 3 of them past the limit (the high cell's), none under cover");
		Check(AvPxUnderCover_Alone(links, f.has1) == 0, "no ground under cover, so none alone");
	}

	printf("a bridge over a yard\n");
	{
		// a strip of 6 cells along x: yard, yard, deck, deck, yard, yard; the deck 3 m up, the yard's ground running on under it
		Field f = Flat(6, 1);
		Deck(&f, 2, -3000.0f, 0.0f);
		Deck(&f, 3, -3000.0f, 20.0f);
		AvPxUnderCoverLinks links;
		bool const made = TwoGroundLink(6, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
		Check(made && Sound(f, links), "the table is made and sound");
		Check(Next(f, links, 0, 1, 0) == Place(f, 1, 2) && Next(f, links, 1, 2, 1) == Place(f, 0, 1), "the yard's cell beside the bridge passes to the ground UNDER the deck, and back");
		Check(Next(f, links, 1, 2, 0) == Place(f, 1, 3) && Next(f, links, 1, 3, 0) == Place(f, 0, 4), "under the deck the water passes on, and out the other side to the yard");
		Check(Next(f, links, 0, 2, 0) == Place(f, 0, 3) && Next(f, links, 0, 2, 1) == kAvPxUnderCoverNone && Next(f, links, 0, 3, 0) == kAvPxUnderCoverNone,
			"the deck's two cells are each other's; toward the yard the deck has no partner (its water leaves by its lip)");
		Check(links.openPairs == 3 && links.underPairs == 1 && links.crossPairs == 2 && links.openFarLost == 2 && links.openFarPairs == 0,
			"counted: 3 open pairs (yard, deck, yard), 1 under the deck, 2 ways in, 2 far open pairs given up to them");
		Check(AvPxUnderCover_Alone(links, f.has1) == 0, "no ground under the deck is alone");
	}

	printf("walls, doors and kerbs\n");
	{
		// yard, then a room under a roof 3 m up; what stands at the doorway is the caller's answer
		for (int stands = kAvPxUnderCoverClear; stands <= kAvPxUnderCoverDoor; stands++)
		{
			Field f = Flat(3, 1);
			Deck(&f, 1, -3000.0f, 0.0f);
			Deck(&f, 2, -3000.0f, 0.0f);
			long long asked = 0;
			auto doorway = [&](int a, size_t ca, int b, size_t cb)
			{
				asked++;
				return (a != b && ((ca == 0 && cb == 1) || (ca == 1 && cb == 0))) ? stands : (int)kAvPxUnderCoverClear;   // only between the yard and the room's first cell
			};
			AvPxUnderCoverLinks links;
			bool const made = TwoGroundLink(3, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, doorway, &links);
			bool const in = Next(f, links, 0, 0, 0) == Place(f, 1, 1);
			bool const passes = stands == kAvPxUnderCoverClear || stands == kAvPxUnderCoverKerb;
			std::string const name = stands == kAvPxUnderCoverClear ? "nothing" : (stands == kAvPxUnderCoverKerb ? "something low" : (stands == kAvPxUnderCoverWall ? "a wall" : "a shut door"));
			Check(made && Sound(f, links) && in == passes, name + " at the doorway: the yard's water " + (passes ? "passes into the room" : "does not pass"));
			Check(links.stoppedByWall == (stands == kAvPxUnderCoverWall ? 1 : 0) && links.stoppedByDoor == (stands == kAvPxUnderCoverDoor ? 1 : 0)
				&& links.kerbsOver == (stands == kAvPxUnderCoverKerb ? 1 : 0), name + ": counted as that and as nothing else");
			Check(passes || Next(f, links, 0, 0, 0) == Place(f, 0, 1), name + ": a stopped way in leaves the yard its old far partner (the roof)");
			Check(asked == (passes ? 3 : 4), name + ": every pair it would make is asked once: the way in, the room's two floors, the roof's two cells, and (the way in stopped) the yard with the roof: "
				+ std::to_string(asked));
		}
	}

	printf("an open pair within the limit comes before a nearer ground under cover\n");
	{
		// a yard cell beside a low platform (900 mm up, within the limit) with a ground under it at the yard's own height
		Field f = Flat(2, 1);
		Deck(&f, 1, -900.0f, 200.0f);
		AvPxUnderCoverLinks links;
		bool const made = TwoGroundLink(2, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
		Check(made && Sound(f, links) && Next(f, links, 0, 0, 0) == Place(f, 0, 1), "the yard's partner stays the platform's top, within the limit, though the ground under it is nearer");
		Check(Next(f, links, 1, 1, 1) == kAvPxUnderCoverNone && AvPxUnderCover_Alone(links, f.has1) == 1 && links.crossPairs == 0, "the ground under the platform has no partner: counted alone");
	}

	printf("a step under cover\n");
	{
		// two cells under one roof, their floors 1.5 m apart: a pair all the same (the card lets water down such a step: a fall), counted apart from the level pairs
		Field f = Flat(2, 1);
		Deck(&f, 0, -6000.0f, 0.0f);
		Deck(&f, 1, -6000.0f, 1500.0f);
		AvPxUnderCoverLinks links;
		bool made = TwoGroundLink(2, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
		Check(made && Sound(f, links) && Next(f, links, 1, 0, 0) == Place(f, 1, 1) && Next(f, links, 1, 1, 1) == Place(f, 1, 0) && links.underPastLimit == 1 && links.underFalls == 1 && links.underPairs == 0,
			"floors under cover further apart than the limit ARE a pair, each the other's partner: a fall, counted as one");

		auto wallThere = [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverWall; };
		made = TwoGroundLink(2, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, wallThere, &links);
		Check(made && Sound(f, links) && Next(f, links, 1, 0, 0) == kAvPxUnderCoverNone && links.underPastLimit == 1 && links.underFalls == 0 && links.stoppedByWall >= 1,
			"with a wall between them they are no pair: a fall is asked for a wall as any pair under cover is");
	}

	printf("falls between open ground and a ground under cover\n");
	{
		// IN: a yard cell beside a cell whose deck stands 2 m over the yard and whose ground under it lies 3 m below the yard (a stairwell, a sunken room)
		Field f = Flat(2, 1);
		Deck(&f, 1, f.ground0[0] - 2000.0f, f.ground0[0] + 3000.0f);
		AvPxUnderCoverLinks links;
		bool made = TwoGroundLink(2, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
		Check(made && Sound(f, links) && Next(f, links, 0, 0, 0) == Place(f, 1, 1) && Next(f, links, 1, 1, 1) == Place(f, 0, 0) && links.fallsIn == 1 && links.fallsOut == 0 && links.crossPairs == 0,
			"open ground with a ground far under it beside, under a cover 2 m over the yard: a pair, the yard's water falls in under the cover");
		Check(links.openFarLost == 1 && links.openFarPairs == 0 && Next(f, links, 0, 1, 1) == kAvPxUnderCoverNone, "the far open pair it took the yard's side from (the yard and the deck's top) is counted as given up");

		// NO HEADROOM: the same, but the neighbour's ground under the sky lies 3 m BELOW the yard (the yard's water falls onto it by its lip), with a floor 2 m under that
		Field g = Flat(2, 1);
		Deck(&g, 1, g.ground0[0] + 3000.0f, g.ground0[0] + 5000.0f);
		made = TwoGroundLink(2, 1, g.open0, g.ground0, g.has1, g.ground1, 1000.0, NothingBetween, &links);
		Check(made && Sound(g, links) && links.noHeadroom == 1 && links.fallsIn == 0 && Next(g, links, 1, 1, 1) == kAvPxUnderCoverNone && Next(g, links, 0, 0, 0) == Place(g, 0, 1) && links.openFarPairs == 1,
			"a cover that does not stand over the yard gives no way in under it: refused for headroom, counted, and the yard keeps its far pair with that cover's top");

		// and exactly at the headroom, no; just over it, yes (the cover's top further than the limit over the yard, or the two would be a pair by rule 1)
		Field h = Flat(2, 1);
		Deck(&h, 1, h.ground0[0] - 1500.0f, h.ground0[0] + 3000.0f);
		made = TwoGroundLink(2, 1, h.open0, h.ground0, h.has1, h.ground1, 1000.0, NothingBetween, &links);
		Check(made && links.fallsIn == 1 && kAvPxUnderCoverHeadroom == 500.0, "a cover 1.5 m over the yard has the headroom (over 500 mm)");

		// OUT: a ledge under a roof (its floor at the yard's old height), and beside it open ground 3 m below with nothing under it
		Field k = Flat(2, 1);
		Deck(&k, 0, k.ground0[0] - 6000.0f, k.ground0[0]);
		k.ground0[1] = k.ground1[0] + 3000.0f;
		made = TwoGroundLink(2, 1, k.open0, k.ground0, k.has1, k.ground1, 1000.0, NothingBetween, &links);
		Check(made && Sound(k, links) && Next(k, links, 1, 0, 0) == Place(k, 0, 1) && Next(k, links, 0, 1, 1) == Place(k, 1, 0) && links.fallsOut == 1 && links.fallsIn == 0 && links.noHeadroom == 0,
			"a ground under cover with open ground far below beside it: a pair, its water falls out, and no headroom is asked (the low ground is under the sky)");
		Check(links.openFarLost == 1, "and the far open pair it took the low cell's side from (the roof's top and the yard) is counted as given up: the roof still sheds by its own lip");

		auto wallUnder = [](int a, size_t, int b, size_t) { return (int)((a == 0 && b == 0) ? kAvPxUnderCoverClear : kAvPxUnderCoverWall); };
		made = TwoGroundLink(2, 1, k.open0, k.ground0, k.has1, k.ground1, 1000.0, wallUnder, &links);
		Check(made && Sound(k, links) && links.fallsOut == 0 && Next(k, links, 1, 0, 0) == kAvPxUnderCoverNone && links.openFarPairs == 1 && links.openFarLost == 0 && links.openStoppedByWall == 0,
			"with a wall between the ledge and the yard, no fall; the far open pair (the roof's top and the yard, nothing between those) is made");

		auto wallThere = [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverWall; };
		made = TwoGroundLink(2, 1, k.open0, k.ground0, k.has1, k.ground1, 1000.0, wallThere, &links);
		Check(made && Sound(k, links) && links.fallsOut == 0 && links.openFarPairs == 0 && links.openStoppedByWall == 1 && Next(k, links, 0, 0, 0) == kAvPxUnderCoverNone && Next(k, links, 0, 1, 1) == kAvPxUnderCoverNone,
			"with a wall between the roof's top and the yard too, that pair is no pair either: a wall is asked of two first faces as of any pair, counted");
	}

	printf("a field of chance\n");
	{
		// 40 x 30 cells with open ground, closed cells, decks and floors under them at fixed chance heights; a wall or a door at fixed chance places
		Field f = Flat(40, 30);
		unsigned seed = 2026u;
		auto chance = [&]()
		{
			seed = seed * 1664525u + 1013904223u;
			return (seed >> 8) & 0xFFFFu;
		};

		for (size_t c = 0; c < f.open0.size(); c++)
		{
			f.open0[c] = chance() % 10u != 0 ? 1 : 0;
			f.ground0[c] = (float)(chance() % 4000u) - 2000.0f;
			f.has1[c] = chance() % 3u == 0 ? 1 : 0;
			f.ground1[c] = f.ground0[c] + 1000.0f + (float)(chance() % 3000u);
		}

		auto someWalls = [&](int a, size_t ca, int b, size_t cb)
		{
			unsigned const mix = (unsigned)(ca * 31u + cb * 17u + (size_t)a * 3u + (size_t)b);
			return (int)(mix % 5u == 0 ? kAvPxUnderCoverWall : (mix % 7u == 0 ? kAvPxUnderCoverDoor : (mix % 11u == 0 ? kAvPxUnderCoverKerb : kAvPxUnderCoverClear)));
		};
		AvPxUnderCoverLinks links;
		bool const made = TwoGroundLink(40, 30, f.open0, f.ground0, f.has1, f.ground1, 1000.0, someWalls, &links);
		Check(made && Sound(f, links), "sound: every partner is a ground that is there, beside, and looks back");
		Check(links.underPairs > 0 && links.crossPairs > 0 && links.stoppedByWall > 0 && links.stoppedByDoor > 0 && links.kerbsOver > 0 && links.openFarLost > 0,
			"and the field tried every kind of pair (each count is over 0)");
		Check(links.underFalls > 0 && links.underFalls < links.underPastLimit && links.fallsIn > 0 && links.fallsOut > 0 && links.noHeadroom > 0,
			"and every kind of fall: steps under cover (some stopped by a wall), in from open ground, out to it, and some refused for headroom");

		// with the grounds under cover taken away, the same field's open pairs are today's: none lost
		Field g = f;
		g.has1.assign(g.has1.size(), 0);
		AvPxUnderCoverLinks plain;
		bool const madePlain = TwoGroundLink(40, 30, g.open0, g.ground0, g.has1, g.ground1, 1000.0, someWalls, &plain);
		Check(madePlain && plain.openPairs == links.openPairs
			&& plain.openFarPairs + plain.openStoppedByWall + plain.openStoppedByDoor == links.openFarPairs + links.openFarLost + links.openStoppedByWall + links.openStoppedByDoor,
			"the pairs within the limit are the same with and without the cover; the far ones (made, or stopped by a wall or a door) differ by exactly those given up");

		// NO WATER THROUGH A WALL UNDER THE SKY: every pair of two first faces in the table is one the asker called clear or low
		long long openPairsRead = 0, openThroughAWall = 0;

		for (size_t c = 0; c < f.open0.size(); c++)
		{
			for (int side = 0; side < 4; side += 2)
			{
				int32_t const to = Next(f, links, 0, (int)c, side);

				if (to >= 0 && (size_t)to < f.open0.size())   // (a place on the first sheet: here a cell's first face)
				{
					int const stands = someWalls(0, c, 0, (size_t)to);

					openPairsRead++;
					openThroughAWall += (stands == kAvPxUnderCoverWall || stands == kAvPxUnderCoverDoor) ? 1 : 0;
				}
			}
		}

		Check(openPairsRead == links.openPairs + links.openFarPairs && openPairsRead > 500 && openThroughAWall == 0 && links.openStoppedByWall > 50 && links.openStoppedByDoor > 20,
			"no pair of two first faces passes through a wall or a shut door: of " + std::to_string(openPairsRead) + " made, " + std::to_string(openThroughAWall) + " have one between; "
			+ std::to_string(links.openStoppedByWall) + " were stopped by a wall and " + std::to_string(links.openStoppedByDoor) + " by a door");

		// A PAIR THAT COULD NOT BE ASKED keeps the answer it had before walls were asked of it: two first faces pass, a pair with a floor under cover does not
		auto notAsked = [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverNotAsked; };
		auto wallUnder = [](int a, size_t, int b, size_t) { return (int)((a == 0 && b == 0) ? kAvPxUnderCoverClear : kAvPxUnderCoverWall); };
		AvPxUnderCoverLinks unasked, walled;
		bool const madeBoth = TwoGroundLink(40, 30, f.open0, f.ground0, f.has1, f.ground1, 1000.0, notAsked, &unasked) && TwoGroundLink(40, 30, f.open0, f.ground0, f.has1, f.ground1, 1000.0, wallUnder, &walled);

		Check(madeBoth && unasked.next == walled.next && unasked.openStoppedByWall == 0 && unasked.openStoppedByDoor == 0 && unasked.openPairs == walled.openPairs && unasked.openPairs > 500
			&& unasked.underPairs == 0 && unasked.crossPairs == 0 && unasked.stoppedByWall == walled.stoppedByWall && unasked.stoppedByWall > 100,
			"where nothing could be asked, the table is the one with every first-face pair clear and a wall at every pair under cover: " + std::to_string(unasked.openPairs + unasked.openFarPairs)
			+ " open pairs made, " + std::to_string(unasked.stoppedByWall) + " under cover not made");
	}

	printf("what a pair is told, of three lines across its side\n");
	{
		int const C = kAvPxUnderCoverClear, K = kAvPxUnderCoverKerb, W = kAvPxUnderCoverWall, D = kAvPxUnderCoverDoor, U = kAvPxUnderCoverNotAsked;
		auto Told = [](int middle, int one, int other, int stands, int thirds)
		{
			float width = -1.0f;
			int const told = AvPxUnderCover_OfThreeLines(middle, one, other, &width);

			return told == stands && width == (float)thirds / 3.0f;
		};

		Check(Told(C, C, C, C, 3), "three clear lines: clear, the whole side");
		Check(Told(C, W, C, C, 2) && Told(C, C, D, C, 2), "a wall or a shut door on one line beside: clear still, at two thirds of the side");
		Check(Told(C, W, D, C, 1), "clear on the middles' line alone: a third");
		Check(Told(W, C, W, C, 1) && Told(D, W, C, C, 1), "a post on the middles' line and one more line stopped: water passes by the clear line, at a third");
		Check(Told(W, C, C, C, 2) && Told(W, K, C, K, 2) && Told(W, C, K, C, 2), "the middles' line alone stopped: two thirds, told by the first clear line beside it (something low is said as low)");
		Check(Told(W, W, W, W, 0) && Told(D, W, W, D, 0) && Told(W, D, D, W, 0), "no clear line: nothing passes, and what stands is the middles' answer (a wall, or a shut door)");
		Check(Told(K, C, C, K, 3) && Told(K, W, W, K, 1), "something low on the middles' line passes as it did, at the clear lines' share");
		Check(Told(C, W, U, C, 3) && Told(C, U, U, C, 3) && Told(K, U, C, K, 3), "a line beside not asked: the middles' line alone speaks, at the whole width where it is clear");
		Check(Told(W, C, U, W, 0) && Told(D, U, C, D, 0), "and where the middles' line is stopped, a line beside not asked leaves the pair stopped, as the middles' line alone said");
		Check(Told(U, C, C, U, 3) && Told(U, W, W, U, 3) && Told(U, U, U, U, 3), "the middles' line itself not asked: not asked, whatever the lines beside say, at the whole width for a pair let pass so");
		Check(Told(99, C, C, C, 2) && Told(C, -7, 99, C, 1) && Told(-1, 5, 1000000, W, 0), "a value that is none of the five reads as a wall");

		long long wrong = 0, cases = 0;

		for (int m = 0; m < 5; m++)
		{
			for (int one = 0; one < 5; one++)
			{
				for (int other = 0; other < 5; other++)
				{
					float width = -1.0f;
					int const told = AvPxUnderCover_OfThreeLines(m, one, other, &width);
					bool const passes = told == C || told == K, stopped = told == W || told == D;

					cases++;
					wrong += ((passes && width > 0.3f && width <= 1.0f) || (stopped && width == 0.0f) || (told == U && m == U && width == 1.0f)) ? 0 : 1;
				}
			}
		}

		Check(cases == 125 && wrong == 0, "every three answers: a pair that passes has a width over 0, a stopped one has none, and not asked is said only of the middles' line: " + std::to_string(wrong) + " wrong of " + std::to_string(cases));
	}

	printf("sizes that are no map's (Tao 3)\n");
	{
		Field f = Flat(3, 2);
		AvPxUnderCoverLinks links;
		links.openPairs = 7;
		Check(!TwoGroundLink(0, 2, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && links.next.empty() && links.openPairs == 0, "no cells across: refused, the table empty and the counts 0");
		Check(!TwoGroundLink(3, -1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && links.next.empty(), "fewer than no cells along: refused");
		Check(!TwoGroundLink(4, 2, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && links.next.empty(), "arrays shorter than the map: refused");
		Check(!TwoGroundLink(1 << 11, (1 << 10) + 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && links.next.empty(), "more cells than the most: refused before any array is read");
		Check(!TwoGroundLink(3, 2, f.open0, f.ground0, f.has1, f.ground1, 0.0, NothingBetween, &links) && !TwoGroundLink(3, 2, f.open0, f.ground0, f.has1, f.ground1, nan(""), NothingBetween, &links)
			&& !TwoGroundLink(3, 2, f.open0, f.ground0, f.has1, f.ground1, 1e12, NothingBetween, &links), "a limit of 0, of no number, or past any level: refused");
		f.ground0[1] = (float)nan("");
		Check(TwoGroundLink(3, 2, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && Sound(f, links) && links.openPairs == 4 && links.openFarPairs == 3,
			"a height that is no number is within no limit: its cell's three pairs are far ones (the card decides them), the table still sound");
		AvPxUnderCoverLinks other;
		Check(AvPxUnderCover_Alone(other, f.has1) == 0, "counting the alone ones on a table of another size gives 0 and reads nothing");
	}

	printf("the card's step over every sheet (snow_card_draw.cpp FluxAndFall, read as text)\n");
	{
		std::string const step = Between(ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp"), "\tbool FluxAndFall(AvPxBuildUpCard const &inputs, const float *step)\n", "\n\t}\n");
		Check(!step.empty(), "the function is there to read");
		// (every sheet lies in the one tall picture, so each pass is one draw and no sheet's fall can come before another's flux)
		Check(OnceEachInOrder(step, { "Pass(d3d.snowCardPairsEffect, card.pairs,", "Pass(d3d.snowCardPairsEffect, card.kinds,", "Pass(d3d.snowCardFluxEffect, card.flux,", "Pass(d3d.snowCardFallEffect, card.scratch,", "return DoorsLetTheirWaterFall();" }),
			"each pass once, in the order: what each cell knows of its pairs (their flows, their kinds), the flux, the fall, and then an open door's cells let their water fall");
		Check(OnceEachInOrder(step, { "Pass(d3d.snowCardFluxEffect, card.flux, { { 0, card.state }, { 1, card.cells }, { 2, card.widths }, { 3, card.next }, { 4, card.pairs }, { 5, card.kinds }, { 6, widthsSent }, { 7, widthsNoMover } }" }),
			"the flux reads every sheet's depth, its ways' widths (this step's, and the ones the last step sent through) and its pairs' flows and kinds from the one picture of each, from before this step's fall");
		Check(OnceEachInOrder(step, { "Pass(d3d.snowCardFallEffect, card.scratch, { { 0, card.state }, { 1, card.cells }, { 2, card.flux }, { 3, card.next }, { 4, card.landings } }" }),
			"the fall reads this step's flux, every sheet's from the one picture");
		Check(step.find("card.state =") == std::string::npos && step.find("std::swap") == std::string::npos && step.find("Pass(d3d.snowCardFallEffect, card.state,") == std::string::npos
			&& ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp").find("&& Pass(d3d.snowCardLipsEffect, card.state, { { 0, card.scratch }, { 1, card.cells }, { 2, card.lips } }, 1, material, 1);") != std::string::npos,
			"no water is written here: the fall goes into the scratch picture, and only the lips' pass after it writes the water back");
		{
			std::string const whole = ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp");

			Check(whole.find("state1") == std::string::npos && whole.find("flux1[") == std::string::npos && whole.find("card.cells1") == std::string::npos && whole.find("card.next1") == std::string::npos,
				"and the card has no second set of pictures for a second sheet: one of each, tall");
		}

		std::string const doorsFall = Between(ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp"), "\tbool DoorsLetTheirWaterFall()\n", "\n\t}\n");

		Check(OnceEachInOrder(doorsFall, { "Pass(d3d.snowCardDoorsEffect, card.doorAside, { { 0, card.scratch }, { 1, card.doors }, { 2, card.cells } }", "std::swap(card.doorAside, card.scratch);" }),
			"its one draw reads the fallen water of a door's face and of the cell under it from the one picture and writes both; and the pictures change places only after it is drawn");
		{
			std::string const doors = ReadSourceFile("avpx/shaders/hlsl/snowCardDoors.psh");

			Check(OnceEachInOrder(doors, { "float falls = open * min(onTop, max(most - under, 0.0f));", "float water = open > 0.5f ? (isFace ? onTop - falls : under + falls) : mine;" }),
				"what falls is worked out once, before the pixel is asked which of the two it is: the face gives the very amount the cell under it takes");
			Check(OnceEachInOrder(doors, { "bool paired = named && (isFace || isUnder) && Same(back.g, cell.y * kNameAcross + cell.x) && Same(floor(back.r + 0.5f), door) && Same(back.b, isFace ? 2.0f : 1.0f);", "float open = (shut < 0.5f && paired) ? 1.0f : 0.0f;" }),
				"and nothing falls unless the two cells name each other, the one as the face and the other as the cell under it, with the same door");
		}
		Check(doorsFall.find("card.state") == std::string::npos && doorsFall.find("card.read") == std::string::npos, "it writes into pictures of its own: a draw that fails leaves each sheet's kept water, and what the drawing reads, as they were");
	}

	printf("a door's cell (the water on an open door's face falls to the ground under it)\n");
	{
		Check(AvPxUnderCover_DoorOfCell(true, true, 1, 32) == 1 && AvPxUnderCover_DoorOfCell(true, true, 32, 32) == 32, "a cell open to the sky on a door's face, with a ground under it: that door's cell");
		Check(AvPxUnderCover_DoorOfCell(true, false, 1, 32) == 0, "with no ground under it there is nothing to fall to: no door's cell, its water stays");
		Check(AvPxUnderCover_DoorOfCell(false, true, 1, 32) == 0, "a cell that is not open to the sky: none");
		Check(AvPxUnderCover_DoorOfCell(true, true, 0, 32) == 0, "a floor that is no door's: none");
		Check(AvPxUnderCover_DoorOfCell(true, true, 33, 32) == 0 && AvPxUnderCover_DoorOfCell(true, true, -1, 32) == 0 && AvPxUnderCover_DoorOfCell(true, true, 2147483647, 32) == 0, "a door's number past the most, or under 1: none (Tao 3: the number comes from the level)");
	}

	printf("the most a covered cell holds (its water stands no higher than the cover over it)\n");
	{
		Check(AvPxUnderCover_CapOfCovered(true, 7762.0f, 10000.0f) == 7762.0f, "a room of 7762 mm under a 10 m material cap: the cell holds 7762 mm (the water stands no higher than its cover)");
		Check(AvPxUnderCover_CapOfCovered(true, 12000.0f, 10000.0f) == 10000.0f, "a room taller than the material's cap: the material's cap");
		Check(AvPxUnderCover_CapOfCovered(false, 5000.0f, 10000.0f) == 10000.0f, "no second ground: the material's cap, whatever the room says");
		float none = 0.0f;
		uint32_t const noneBits = 0x7fc00000u;

		memcpy(&none, &noneBits, sizeof(none));
		Check(AvPxUnderCover_CapOfCovered(true, none, 10000.0f) == 10000.0f, "a room that is no number: the material's cap");
		Check(AvPxUnderCover_CapOfCovered(true, 0.0f, 10000.0f) == 1.0f && AvPxUnderCover_CapOfCovered(true, -5.0f, 10000.0f) == 1.0f && AvPxUnderCover_CapOfCovered(true, 0.4f, 10000.0f) == 1.0f,
			"a room of 0, under 0 or under a millimetre: a millimetre (a cap is never 0)");

		std::string const buildUp = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");

		Check(buildUp.find("card.cells[1][c * 4u + 2u] = AvPxUnderCover_CapOfCovered(underCover.has1[c] != 0, c < underCover.roomOver.size() ? underCover.roomOver[c] : (float)numbers.capMm, (float)numbers.capMm);") != std::string::npos,
			"the card's second sheet holds each covered cell to its room (avpx_weather_buildup.cpp)");
	}

	printf("which sheet holds the water round a place (the look under the water)\n");
	{
		// (the rule itself, case by case, is "which floor's water is round a place" below: the one rule the look asks, with its own ask)
		AvPxPlaceAsk const body = AvPxPlaceAsk_OfABody();

		Check(body.slack == 50.0 && body.underAllTakesLowest && !body.backsCount, "the ask of a body in the water: 50 mm, the ground's own unevenness and not the reader's reach; under every floor the lowest; a ceiling's back passed over");

		std::string const look = ReadSourceFile("avpx/game/weather-water/underwater_view.cpp");
		std::string const buildUp = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");

		Check(buildUp.find("int const sheetHere = AvPxBuildUp_WaterSheetAt(px, Player->ObStrategyBlock->DynPtr->Position.vy, pz, AvPxPlaceAsk_OfABody());") != std::string::npos,
			"the waves ask the sheet round the player's feet with the same ask as the eye's (one rule, one ask)");
		Check(look.find("int const eyeSheet = AvPxBuildUp_WaterSheetAt(eye[0], eye[1], eye[2], AvPxPlaceAsk_OfABody());") != std::string::npos
			&& look.find("CardWaterPictures(&cardDepth, &cardCells, cardMapPlace, cardMapSize, cardRows, eyeSheet);") != std::string::npos
			&& look.find("CardWaterPictures(depth, cells, mapPlace, mapSize, rows, 0);") != std::string::npos,
			"the look asks the sheet the eye is in with the ask of a body; the rain keeps the first sheet");

		// A LOOK ONLY OVER WATER THAT IS DRAWN: the card steps its water whether or not it can draw it (a card that refuses the ground's shaders draws none);
		// the two looks that read the card's water (under the water, the rain's end) both ask through CardWaterPictures, which asks the draw first
		std::string const draw = ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp");
		std::string::size_type const pictures = look.find("bool CardWaterPictures("), asks = look.find("if (!AvPxFloodSnow_CanDraw())", pictures), reads = look.find("AvPxSnowCard_Read()", pictures);
		Check(pictures != std::string::npos && asks != std::string::npos && reads != std::string::npos && asks < reads
			&& draw.find("return d3d.lpD3DDevice != nullptr && d3d.floodEffect != kNullEffectID && d3d.groundSnowEffect != kNullEffectID && d3d.stripEffect != kNullEffectID;") != std::string::npos
			&& draw.find("if (!AvPxFloodSnow_CanDraw())\n\t{\n\t\tif (!toldNoEffect)") != std::string::npos,
			"the card's water is read for a look only where it is drawn: the pictures' asker asks the draw before it reads them, and the frame's draw returns by the same question");
	}

	printf("a fall is carried by the flux's own sums (snowCardFlux.psh, read as text)\n");
	{
		std::string const flux = ReadSourceFile("avpx/shaders/hlsl/snowCardFlux.psh");
		std::string const pair = Between(flux, "        bool drowned = (me.ground > side.ground) ? (me.ground - me.depth) < side.ground : (side.ground - side.depth) < me.ground;\n", "\n        sends[k] = amount;");
		Check(!pair.empty(), "the pair's lines are there to read");
		Check(OnceEachInOrder(pair, { "bool underCover = UnderCover(me.share) || UnderCover(side.share);", "bool stepped = side.has > 0.5f && (abs(side.ground - me.ground) <= Weigh.w || drowned || underCover);" }),
			"a pair with an end under a cover (told by the cell's own share of the rain: none) passes water whatever the step between its grounds; open ground keeps the limit");
		Check(OnceEachInOrder(flux, { "float ledge = max(bedMe, bedPartner);", "float head = max(topMe, topPartner) - ledge;   // the water standing over the higher ground", "!(head > kStepLeast)" }),
			"and the pair passes only what stands over the HIGH ground, by the two grounds themselves and not by the limit: a flooded room pushes nothing up a tall step until its pool has risen over it");
		Check(OnceEachInOrder(flux, { "float slope = saturate(max(drop, 0.0f) / max(Step.x, 1.0f));", "/ max(Step.z, 0.001f);", "depth * min(speed, Step.w)" }), "the fall's speed is the friction's with the slope held at 1, held to the speed cap");
		Check(OnceEachInOrder(flux, { "inAll += amount;", "float scale = inAll > me.depth ? me.depth / inAll : 1.0f;", "Clean(sends[0] * scale, cap)" }), "and all four sends together are never more than the cell has, a fall's among them");
	}

	printf("the table over any sheets (AvPxUnderCover_LinkFloors): on two grounds a cell it is the older table\n");
	{
		// MAPS BY THE THOUSAND, each cell with a first face or none and a ground under it or none (always under its own first face, as the build-up finds
		// them), heights in steps that fall on both sides of the limit, a height that is no number now and then, and walls, doors and kerbs at random (told
		// by the two places alone, so both makers are told the same). The older maker and the new one must give the same table and the same counts, with
		// nothing standing between two first faces (the older maker asks no wall of those)
		unsigned seed = 20261224u;
		auto Chance = [&seed]() { seed = seed * 1664525u + 1013904223u; return (double)((seed >> 8) & 0xFFFFu) / 65536.0; };
		int maps = 0, tablesDiffer = 0, countsDiffer = 0, ghostsDiffer = 0;
		unsigned long long tablesPrint = 0xCBF29CE484222325ULL;   // (FNV-1a over every map's table, the one the game keeps: written down below)
		long long pairs = 0, across = 0, falls = 0, ghosts = 0, openMade = 0, openThroughAWall = 0, openStopped = 0;

		for (int m = 0; m < 4000; m++)
		{
			int const cellsX = 2 + (int)(Chance() * 6.0), cellsZ = 2 + (int)(Chance() * 5.0);
			size_t const cells = (size_t)cellsX * (size_t)cellsZ;
			std::vector<uint8_t> open0(cells), has1(cells);
			std::vector<float> ground0(cells), ground1(cells);
			unsigned const salt = seed;

			for (size_t c = 0; c < cells; c++)
			{
				open0[c] = Chance() < 0.8 ? 1 : 0;
				has1[c] = Chance() < 0.45 ? 1 : 0;
				ground0[c] = (float)(400.0 * floor(Chance() * 7.0));
				ground1[c] = ground0[c] + 1100.0f + (float)(400.0 * floor(Chance() * 6.0));

				if (Chance() < 0.01) { ground0[c] = (float)nan(""); }
				if (Chance() < 0.01) { ground1[c] = (float)nan(""); }
			}

			auto between = [salt](int a, size_t c, int b, size_t n)
			{
				unsigned const h = (salt + (unsigned)a * 7919u + (unsigned)c * 104729u + (unsigned)b * 1299709u + (unsigned)n * 15485863u) * 2654435761u;
				unsigned const roll = (h >> 10) % 100u;

				return (int)(roll < 15u ? kAvPxUnderCoverWall : (roll < 20u ? kAvPxUnderCoverDoor : (roll < 30u ? kAvPxUnderCoverKerb : kAvPxUnderCoverClear)));
			};

			AvPxUnderCoverLinks older, newer;
			AvPxUnderCoverFloors floors;

			floors.sheets = 2;
			floors.has = { open0, has1 };
			floors.ground = { ground0, ground1 };
			floors.part.assign(2u, std::vector<int32_t>(cells, -1));
			floors.sky.assign(cells, -1);

			for (size_t c = 0; c < cells; c++)
			{
				floors.sky[c] = open0[c] ? 0 : -1;
				floors.part[0][c] = (int32_t)(Chance() * 3.0);
				floors.part[1][c] = 3 + (int32_t)(Chance() * 3.0);
			}

			// (the older maker asks no wall of two first faces; the newer asks every pair. So the two are compared with nothing standing between two first
			// faces, and the newer one is made once more with the walls there too, for the row on what those stop)
			auto betweenUnder = [&](int a, size_t c, int b, size_t n) { return (a == 0 && b == 0) ? (int)kAvPxUnderCoverClear : between(a, c, b, n); };
			AvPxUnderCoverLinks everyPair;
			bool const both = AvPxUnderCover_Link(cellsX, cellsZ, open0, ground0, has1, ground1, 1000.0, between, &older)
				&& AvPxUnderCover_LinkFloors(cellsX, cellsZ, floors, 1000.0, betweenUnder, &newer, nullptr) && AvPxUnderCover_LinkFloors(cellsX, cellsZ, floors, 1000.0, between, &everyPair, nullptr);

			openStopped += everyPair.openStoppedByWall + everyPair.openStoppedByDoor;

			for (size_t c = 0; both && c < cells; c++)
			{
				for (int side = 0; side < 4; side += 2)
				{
					int32_t const to = everyPair.next[c * 4u + (size_t)side];

					if (to >= 0 && (size_t)to < cells)
					{
						int const stands = between(0, c, 0, (size_t)to);

						openMade++;
						openThroughAWall += (stands == kAvPxUnderCoverWall || stands == kAvPxUnderCoverDoor) ? 1 : 0;
					}
				}
			}

			maps += both ? 1 : 0;
			tablesDiffer += (both && older.next == newer.next) ? 0 : 1;
			countsDiffer += (both && older.openPairs == newer.openPairs && older.openFarPairs == newer.openFarPairs && older.underPairs == newer.underPairs && older.crossPairs == newer.crossPairs
				&& older.openFarLost == newer.openFarLost && older.stoppedByWall == newer.stoppedByWall && older.stoppedByDoor == newer.stoppedByDoor && older.kerbsOver == newer.kerbsOver
				&& older.underPastLimit == newer.underPastLimit && older.underFalls == newer.underFalls && older.fallsIn == newer.fallsIn && older.fallsOut == newer.fallsOut
				&& older.noHeadroom == newer.noHeadroom) ? 0 : 1;
			pairs += older.openPairs + older.openFarPairs + older.underPairs + older.crossPairs + older.underFalls + older.fallsIn + older.fallsOut;

			for (int32_t const to : newer.next)
			{
				for (int k = 0; k < 4; k++)
				{
					tablesPrint = (tablesPrint ^ (((uint32_t)to >> (8 * k)) & 0xFFu)) * 0x100000001B3ULL;
				}
			}

			// THE GHOSTS, as the card's read pass told them for two sheets: a cell with no ground under cover whose open ground is paired with a place of the
			// second sheet is the second sheet's copy of that open ground; the first sheet has none. The sources found for any sheets must be those
			std::vector<int32_t> sources;
			bool const found = both && AvPxUnderCover_GhostSources(cellsX, cellsZ, floors, newer.next, 1000.0, &sources);
			bool same = found && sources.size() == cells * 2u;

			for (size_t c = 0; same && c < cells; c++)
			{
				bool toTheSecond = false;

				for (int side = 0; side < 4; side++)
				{
					int32_t const to = older.next[c * 4u + (size_t)side];

					toTheSecond = toTheSecond || (to >= (int32_t)cells && to < (int32_t)(cells * 2u));
				}

				bool const ghost = !has1[c] && open0[c] && toTheSecond;

				// (and a source, where there is one, is the same cell on another sheet: the card looks only at its column)
				same = sources[c] == kAvPxUnderCoverNone && sources[cells + c] == (ghost ? (int32_t)c : kAvPxUnderCoverNone)
					&& (sources[cells + c] == kAvPxUnderCoverNone || (size_t)sources[cells + c] % cells == c);
				ghosts += ghost ? 1 : 0;
			}

			ghostsDiffer += same ? 0 : 1;
			across += older.crossPairs;
			falls += older.underFalls + older.fallsIn + older.fallsOut;
		}

		Check(maps == 4000 && tablesDiffer == 0 && countsDiffer == 0, "4000 maps of two grounds a cell (" + std::to_string(pairs) + " pairs, " + std::to_string(across) + " of them ways in, " + std::to_string(falls)
			+ " falls): the table differs on " + std::to_string(tablesDiffer) + ", a count on " + std::to_string(countsDiffer));
		Check(pairs > 40000 && across > 2000 && falls > 2000, "and the maps have what the rule is about: pairs, ways in and falls by the thousand");
		Check(openMade > 20000 && openThroughAWall == 0 && openStopped > 4000, "with a wall asked of two first faces too, on those maps: " + std::to_string(openMade) + " pairs of first faces made, "
			+ std::to_string(openThroughAWall) + " of them through a wall or a shut door; " + std::to_string(openStopped) + " stopped");
		char printed[24];
		snprintf(printed, sizeof printed, "%016llx", tablesPrint);
		Check(pairs == 89054 && across == 5819 && falls == 11423 && ghosts == 5848 && std::string(printed) == "539dcd9068e32eee",
			"and what the table over any sheets makes of them is WRITTEN DOWN, taken while the two makers agreed on every map: " + std::to_string(pairs) + " pairs, "
			+ std::to_string(across) + " ways in, " + std::to_string(falls) + " falls, " + std::to_string(ghosts) + " ghosts, the tables' fingerprint " + printed);
		Check(ghostsDiffer == 0 && ghosts > 1000, "the ghosts' sources on those maps (" + std::to_string(ghosts) + " ghosts) are the ones the card's read pass told for two sheets: they differ on " + std::to_string(ghostsDiffer) + " maps");
	}

	printf("the table over any sheets: stacks of floors\n");
	{
		// two cells side by side (a map 2 by 1); a floor is told by its sheet. NOTHING stands between unless said
		auto Stack = [](int sheets, std::vector<int32_t> sky)
		{
			AvPxUnderCoverFloors f;

			f.sheets = sheets;
			f.has.assign((size_t)sheets, std::vector<uint8_t>(2u, 0));
			f.ground.assign((size_t)sheets, std::vector<float>(2u, 0.0f));
			f.part.assign((size_t)sheets, std::vector<int32_t>(2u, -1));
			f.sky = sky;
			return f;
		};
		auto Floor = [](AvPxUnderCoverFloors &f, int sheet, int cell, float y, int part = -1)
		{
			f.has[(size_t)sheet][(size_t)cell] = 1;
			f.ground[(size_t)sheet][(size_t)cell] = y;
			f.part[(size_t)sheet][(size_t)cell] = part;
		};
		auto At = [](AvPxUnderCoverLinks const &l, int sheet, int cell, int side) { return l.next[((size_t)sheet * 2u + (size_t)cell) * 4u + (size_t)side]; };
		auto Clear = [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverClear; };
		AvPxUnderCoverLinks links;
		std::vector<int32_t> falls;
		long long stopped = 0;

		// THREE STOREYS ON BOTH SIDES, level with each other: three pairs, each naming the other back
		AvPxUnderCoverFloors storeys = Stack(3, { 0, 0 });

		for (int cell = 0; cell < 2; cell++)
		{
			Floor(storeys, 0, cell, 0.0f);
			Floor(storeys, 1, cell, 3000.0f);
			Floor(storeys, 2, cell, 6000.0f);
		}

		Check(AvPxUnderCover_LinkFloors(2, 1, storeys, 1000.0, Clear, &links, &falls) && At(links, 0, 0, 0) == 0 * 2 + 1 && At(links, 1, 0, 0) == 1 * 2 + 1 && At(links, 2, 0, 0) == 2 * 2 + 1
			&& At(links, 0, 1, 1) == 0 && At(links, 1, 1, 1) == 2 && At(links, 2, 1, 1) == 4 && links.openPairs == 1 && links.underPairs == 2 && falls.empty(),
			"three storeys beside three: each floor's partner is the floor level with it, and names it back; no fall");

		// THE SHEETS NEED NOT LINE UP: the next cell's floors are on other sheets. The nearest in height pair
		AvPxUnderCoverFloors shuffled = Stack(3, { 0, 2 });

		Floor(shuffled, 0, 0, 0.0f);
		Floor(shuffled, 1, 0, 3000.0f);
		Floor(shuffled, 2, 0, 6000.0f);
		Floor(shuffled, 2, 1, 0.0f);
		Floor(shuffled, 0, 1, 3100.0f);
		Floor(shuffled, 1, 1, 6200.0f);
		Check(AvPxUnderCover_LinkFloors(2, 1, shuffled, 1000.0, Clear, &links, &falls) && At(links, 0, 0, 0) == 2 * 2 + 1 && At(links, 1, 0, 0) == 0 * 2 + 1 && At(links, 2, 0, 0) == 1 * 2 + 1 && falls.empty(),
			"with the next cell's floors on other sheets the pairs are still by height: the first faces, then each floor with the one level with it");

		// ONE PART BEFORE THE NEARER HEIGHT: this cell's floor at 3 m is the same floor as the next cell's at 3.9 m (a ramp), though another lies at 3.2 m
		AvPxUnderCoverFloors ramp = Stack(3, { 0, 0 });

		Floor(ramp, 0, 0, 0.0f);
		Floor(ramp, 0, 1, 0.0f);
		Floor(ramp, 1, 0, 3000.0f, 7);
		Floor(ramp, 1, 1, 3200.0f, 9);
		Floor(ramp, 2, 1, 3900.0f, 7);
		Check(AvPxUnderCover_LinkFloors(2, 1, ramp, 1000.0, Clear, &links, &falls) && At(links, 1, 0, 0) == 2 * 2 + 1 && At(links, 2, 1, 1) == 1 * 2 + 0 && At(links, 1, 1, 1) == kAvPxUnderCoverNone,
			"a floor pairs with the floor of its own part beside it before a nearer floor of another part");

		// ONE PART EXCUSES THE HEIGHT, NEVER THE WALL
		auto Walled = [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverWall; };

		Check(AvPxUnderCover_LinkFloors(2, 1, ramp, 1000.0, Walled, &links, &falls) && At(links, 1, 0, 0) == kAvPxUnderCoverNone && At(links, 0, 0, 0) == kAvPxUnderCoverNone && links.stoppedByWall >= 1
			&& links.openStoppedByWall == 1 && falls.empty(),
			"with a wall between, the floors of one part are no pair, and the two first faces within the limit are none either");

		// THE ATRIUM: three floors under a roof beside an atrium open to the sky, whose floor is level with the lowest. The lowest takes the foot's one
		// side; the two galleries over it each get a FALL OF THEIR OWN onto that floor
		AvPxUnderCoverFloors atrium = Stack(4, { 0, 0 });

		Floor(atrium, 0, 0, 0.0f);
		Floor(atrium, 1, 0, 3000.0f);
		Floor(atrium, 2, 0, 6000.0f);
		Floor(atrium, 3, 0, 9000.0f);
		Floor(atrium, 0, 1, 9000.0f);
		Check(AvPxUnderCover_LinkFloors(2, 1, atrium, 1000.0, Clear, &links, &falls, &stopped) && At(links, 3, 0, 0) == 0 * 2 + 1 && At(links, 0, 1, 1) == 3 * 2 + 0 && links.crossPairs == 1
			&& At(links, 1, 0, 0) == kAvPxUnderCoverNone && At(links, 2, 0, 0) == kAvPxUnderCoverNone && At(links, 0, 0, 0) == kAvPxUnderCoverNone && links.openFarLost == 1,
			"three floors beside an atrium's one: the lowest is its partner; the galleries and the roof have none on that side in the table");
		Check(falls.size() == 4u && falls[0] == 1 * 2 + 0 && falls[1] == 0 * 2 + 1 && falls[2] == 2 * 2 + 0 && falls[3] == 0 * 2 + 1 && stopped == 0,
			"each gallery has a fall of its own onto the atrium's floor; the roof's edge has none here (two first faces are the lips' own finder's)");
		Check(AvPxUnderCover_LinkFloors(2, 1, atrium, 1000.0, Walled, &links, &falls, &stopped) && falls.empty() && stopped == 2, "a wall between stops those falls, counted: 2");

		auto NotAsked = [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverNotAsked; };

		Check(AvPxUnderCover_LinkFloors(2, 1, atrium, 1000.0, NotAsked, &links, &falls, &stopped) && falls.empty() && stopped == 2 && links.crossPairs == 0 && links.stoppedByWall >= 1,
			"where nothing could be asked, those falls and the way in are not made either: nothing passes untested where one of the two lies under cover");

		// NOTHING FALLS THROUGH A CEILING: this cell's floors at 3, 3.8 and 7 m, the next cell's at 3.8 and 7 m. The two lower pair off; the floor at 3 m has
		// no partner, and the next cell's 7 m floor lies under its 3.8 m one, which is no higher than the place: no fall
		AvPxUnderCoverFloors ceiling = Stack(4, { 0, 0 });

		Floor(ceiling, 0, 0, 0.0f);
		Floor(ceiling, 0, 1, 0.0f);
		Floor(ceiling, 1, 0, 3000.0f);
		Floor(ceiling, 2, 0, 3800.0f);
		Floor(ceiling, 3, 0, 7000.0f);
		Floor(ceiling, 1, 1, 3800.0f);
		Floor(ceiling, 2, 1, 7000.0f);
		Check(AvPxUnderCover_LinkFloors(2, 1, ceiling, 1000.0, Clear, &links, &falls) && At(links, 2, 0, 0) == 1 * 2 + 1 && At(links, 3, 0, 0) == 2 * 2 + 1 && At(links, 1, 0, 0) == kAvPxUnderCoverNone && falls.empty(),
			"a floor left without a partner does not fall onto a floor that lies under another floor no higher than itself");

		// ... and with that floor between taken away, it does (its cover is then the next cell's first face, 3 m over the place)
		ceiling.has[1][1] = 0;
		Check(AvPxUnderCover_LinkFloors(2, 1, ceiling, 1000.0, Clear, &links, &falls) && falls.size() == 4u && falls[0] == 1 * 2 + 0 && falls[1] == 2 * 2 + 1 && falls[2] == 2 * 2 + 0 && falls[3] == 2 * 2 + 1,
			"with nothing between, both floors left without a partner fall onto the floor under them next door");

		// THE GHOSTS' SOURCES ON STACKS. A way in: the yard's cell (first face, sheet 0) beside a room's floor (under cover, sheet 1): the room's sheet has
		// a ghost at the yard's cell, the yard's sheet none at the room's (the join has one side)
		{
			AvPxUnderCoverFloors wayIn = Stack(3, { 0, 2 });
			std::vector<int32_t> sources;
			AvPxUnderCoverGhostCounts ghostCounts;

			Floor(wayIn, 0, 0, 0.0f);       // the yard's cell: its first face, on sheet 0
			Floor(wayIn, 2, 1, -3000.0f);   // the next cell: a roof, its first face, on sheet 2
			Floor(wayIn, 1, 1, 100.0f);     // and the room's floor under it, on sheet 1, level with the yard
			Check(AvPxUnderCover_LinkFloors(2, 1, wayIn, 1000.0, Clear, &links, &falls) && At(links, 0, 0, 0) == 1 * 2 + 1 && AvPxUnderCover_GhostSources(2, 1, wayIn, links.next, 1000.0, &sources, &ghostCounts)
				&& sources.size() == 6u && sources[1 * 2 + 0] == 0 * 2 + 0 && sources[0 * 2 + 1] == kAvPxUnderCoverNone && sources[2 * 2 + 0] == kAvPxUnderCoverNone && ghostCounts.skyUnderCover == 1
				&& ghostCounts.underUnder == 0 && ghostCounts.skySky == 0 && ghostCounts.several == 0,
				"a way in: the room's sheet has a ghost at the yard's cell, the copy of the yard; the yard's sheet has none at the room's cell (the yard never reads the room)");

			// TWO FLOORS UNDER COVER THAT MEET ON DIFFERENT SHEETS (a corridor meeting a hall): THE SMALLER PART READS THE LARGER, whatever their sheets'
			// numbers. A map 3 by 1: the hall is two cells (part 5), the corridor one (part 6); first the hall on sheet 1 and the corridor on sheet 2
			auto MeetOf = [&](int hallSheet, int corridorSheet)
			{
				AvPxUnderCoverFloors f;

				f.sheets = 3;
				f.has.assign(3u, std::vector<uint8_t>(3u, 0));
				f.ground.assign(3u, std::vector<float>(3u, 0.0f));
				f.part.assign(3u, std::vector<int32_t>(3u, -1));
				f.sky = { 0, 0, 0 };

				for (int c = 0; c < 3; c++)
				{
					f.has[0][(size_t)c] = 1;   // a roof over all three, 5 m up
					f.ground[0][(size_t)c] = -5000.0f;
					f.part[0][(size_t)c] = 1;
				}

				f.has[(size_t)hallSheet][0] = f.has[(size_t)hallSheet][1] = 1;
				f.part[(size_t)hallSheet][0] = f.part[(size_t)hallSheet][1] = 5;
				f.has[(size_t)corridorSheet][2] = 1;
				f.part[(size_t)corridorSheet][2] = 6;
				return f;
			};
			auto At3 = [](AvPxUnderCoverLinks const &l, int sheet, int cell, int side) { return l.next[((size_t)sheet * 3u + (size_t)cell) * 4u + (size_t)side]; };
			AvPxUnderCoverFloors meet = MeetOf(1, 2);

			Check(AvPxUnderCover_LinkFloors(3, 1, meet, 1000.0, Clear, &links, &falls) && At3(links, 1, 1, 0) == 2 * 3 + 2 && AvPxUnderCover_GhostSources(3, 1, meet, links.next, 1000.0, &sources, &ghostCounts)
				&& sources[2 * 3 + 1] == 1 * 3 + 1 && sources[1 * 3 + 2] == kAvPxUnderCoverNone && ghostCounts.underUnder == 1 && ghostCounts.skyUnderCover == 0,
				"a corridor (one cell) meeting a hall (two): the corridor's sheet has the ghost, the copy of the hall's cell; the hall's sheet has none");
			meet = MeetOf(2, 1);
			Check(AvPxUnderCover_LinkFloors(3, 1, meet, 1000.0, Clear, &links, &falls) && At3(links, 2, 1, 0) == 1 * 3 + 2 && AvPxUnderCover_GhostSources(3, 1, meet, links.next, 1000.0, &sources)
				&& sources[1 * 3 + 1] == 2 * 3 + 1 && sources[2 * 3 + 2] == kAvPxUnderCoverNone,
				"and the same with the two on each other's sheets: still the corridor's sheet that reads the hall (the smaller part reads the larger, not the higher sheet the lower)");

			// WITH SEVERAL FLOORS TO COPY: a cell with no floor on sheet 3, where a floor on sheet 1 is a fall's top (its partner on sheet 3 is 4 m under
			// it) and a floor on sheet 2 lies level with that same partner. The lowest sheet's is the fall's; the one the ghost is for is the level one
			{
				AvPxUnderCoverFloors f;
				std::vector<int32_t> table(2u * 4u * 4u, kAvPxUnderCoverNone);

				f.sheets = 4;
				f.has.assign(4u, std::vector<uint8_t>(2u, 0));
				f.ground.assign(4u, std::vector<float>(2u, 0.0f));
				f.part.assign(4u, std::vector<int32_t>(2u, -1));
				f.sky = { -1, -1 };
				f.has[3][1] = 1; f.ground[3][1] = 4000.0f;    // sheet 3's floor, in the next cell
				f.has[1][0] = 1; f.ground[1][0] = 0.0f;       // this cell: a floor 4 m over it (a fall's top)
				f.has[2][0] = 1; f.ground[2][0] = 3900.0f;    // and a floor level with it
				// (the table written by hand: both name sheet 3's floor toward +x)
				table[((size_t)1 * 2u + 0u) * 4u + 0u] = 3 * 2 + 1;
				table[((size_t)2 * 2u + 0u) * 4u + 0u] = 3 * 2 + 1;
				Check(AvPxUnderCover_GhostSources(2, 1, f, table, 1000.0, &sources, &ghostCounts) && sources[3 * 2 + 0] == 2 * 2 + 0 && ghostCounts.several == 1,
					"of two floors to copy, the one level with its partner is taken before the fall's top on a lower sheet, and the cell is counted as having had several");

				// ONE TEST OF "A PARTNER": a slot that names a place of this sheet that does not lie beside on that side names no partner
				table[((size_t)2 * 2u + 0u) * 4u + 0u] = kAvPxUnderCoverNone;
				table[((size_t)2 * 2u + 0u) * 4u + 2u] = 3 * 2 + 1;   // toward +z it names the cell toward +x
				table[((size_t)1 * 2u + 0u) * 4u + 0u] = kAvPxUnderCoverNone;
				Check(AvPxUnderCover_GhostSources(2, 1, f, table, 1000.0, &sources) && sources[3 * 2 + 0] == kAvPxUnderCoverNone, "a slot that names a place which does not lie beside on that side makes no ghost");
			}

			// A FALL OF ITS OWN SHARES NO SURFACE: the atrium's galleries make no ghost
			Check(AvPxUnderCover_LinkFloors(2, 1, atrium, 1000.0, Clear, &links, &falls) && AvPxUnderCover_GhostSources(2, 1, atrium, links.next, 1000.0, &sources) && sources[0 * 2 + 0] == kAvPxUnderCoverNone
				&& sources[1 * 2 + 1] == kAvPxUnderCoverNone && sources[2 * 2 + 1] == kAvPxUnderCoverNone, "a floor that only falls onto another makes no ghost there: the galleries' sheets have none at the atrium's cell");

			// A GHOST'S GROUND IS ITS SOURCE'S: two cells, three sheets; the ghost at (sheet 2, cell 0) copies (sheet 1, cell 0), whose ground is 3000, and
			// not its cell's first face (sheet 0, the roof at -5000), which the build-up's own list holds there
			{
				std::vector<std::vector<float> > sheetsCells(3u, std::vector<float>(2u * 4u, 0.0f));
				std::vector<int32_t> named(3u * 2u, kAvPxUnderCoverNone);
				long long changed = -1;

				sheetsCells[0][0 * 4 + 3] = -5000.0f;
				sheetsCells[1][0 * 4 + 3] = 3000.0f;
				sheetsCells[2][0 * 4 + 3] = -5000.0f;   // (as written before: the first face's)
				sheetsCells[2][1 * 4 + 3] = 3100.0f;
				named[2 * 2 + 0] = 1 * 2 + 0;
				Check(AvPxUnderCover_GhostGrounds(2u, named, &sheetsCells, &changed) && sheetsCells[2][0 * 4 + 3] == 3000.0f && changed == 1 && sheetsCells[2][1 * 4 + 3] == 3100.0f && sheetsCells[0][0 * 4 + 3] == -5000.0f,
					"a ghost whose source is not its cell's first face is given the SOURCE's ground (3000, the floor it copies; not the roof's -5000); no other cell is touched");
				Check(AvPxUnderCover_GhostGrounds(2u, named, &sheetsCells, &changed) && changed == 0, "given again, nothing changes");
				named[2 * 2 + 0] = 2 * 2 + 0;
				named[0] = 99;
				sheetsCells[2][0 * 4 + 3] = 7.0f;
				Check(AvPxUnderCover_GhostGrounds(2u, named, &sheetsCells, &changed) && sheetsCells[2][0 * 4 + 3] == 7.0f && changed == 0, "a source that is the place itself, or no place of these sheets, gives nothing");

				std::vector<std::vector<float> > wrong(3u, std::vector<float>(7u, 0.0f));

				Check(!AvPxUnderCover_GhostGrounds(2u, named, &wrong) && !AvPxUnderCover_GhostGrounds(2u, named, nullptr) && !AvPxUnderCover_GhostGrounds(3u, named, &sheetsCells)
					&& !AvPxUnderCover_GhostGrounds(0u, named, &sheetsCells), "lists that are not the map's: nothing done");
			}

			std::vector<int32_t> shortTable(5u, -1), kept(3u, 7);

			Check(!AvPxUnderCover_GhostSources(3, 1, meet, shortTable, 1000.0, &kept) && kept.empty() && !AvPxUnderCover_GhostSources(3, 1, meet, links.next, 1000.0, nullptr)
				&& !AvPxUnderCover_GhostSources(0, 1, meet, links.next, 1000.0, &kept) && !AvPxUnderCover_GhostSources(3, 1, meet, links.next, 0.0, &kept), "a table of another length, nowhere to write, a map of no cells, a limit of nothing: no sources");
		}

		// what is no stack: sizes that do not agree, nine sheets, none
		AvPxUnderCoverFloors bad = Stack(2, { 0, 0 });

		bad.ground[1].resize(1u);
		Check(!AvPxUnderCover_LinkFloors(2, 1, bad, 1000.0, Clear, &links, &falls) && links.next.empty(), "a sheet's list of another length: refused, the table empty");
		bad = Stack(9, { 0, 0 });
		Check(!AvPxUnderCover_LinkFloors(2, 1, bad, 1000.0, Clear, &links, &falls) && !AvPxUnderCover_LinkFloors(2, 1, Stack(0, { 0, 0 }), 1000.0, Clear, &links, &falls)
			&& !AvPxUnderCover_LinkFloors(2, 1, Stack(2, { 0 }), 1000.0, Clear, &links, &falls), "nine sheets, none, or a sky's list of another length: refused");

		// a sky's sheet that is no sheet, or names a sheet the cell has no floor on: the cell has no first face (every floor of it is under cover)
		AvPxUnderCoverFloors noSky = Stack(2, { 7, 1 });

		Floor(noSky, 0, 0, 0.0f);
		Floor(noSky, 0, 1, 0.0f);
		Check(AvPxUnderCover_LinkFloors(2, 1, noSky, 1000.0, Clear, &links, &falls) && links.openPairs == 0 && links.underPairs == 1, "a first face named on a sheet that is none, or where the cell has no floor, is no first face: its floors pair as floors under cover");
	}

	printf("the card's lists from the floors, and the landings from the table\n");
	{
		// three cells along x, three sheets. Sheet 0: the first faces of cells 0 and 2 (the middle cell has none: nothing under the sky there). Sheet 1: a
		// gallery over cells 1 and 2 (y 2000). Sheet 2: a floor under it over cells 1 and 2 (y 5000)
		AvPxUnderCoverFloors floors;
		AvPxUnderCoverLinks links;
		size_t const count = 3;

		floors.sheets = 3;
		floors.has = { { 1, 0, 1 }, { 0, 1, 1 }, { 0, 1, 1 } };
		floors.ground = { { 100.0f, 0.0f, -3000.0f }, { 0.0f, 2000.0f, 2000.0f }, { 0.0f, 5000.0f, 5000.0f } };
		floors.part = { { 0, -1, 1 }, { -1, 2, 2 }, { -1, 3, 3 } };
		floors.sky = { 0, -1, 0 };
		links.next.assign(count * 3u * 4u, kAvPxUnderCoverNone);
		links.next[(1u * count + 1u) * 4u + 0u] = (int32_t)(1u * count + 2u);   // the gallery's two cells
		links.next[(1u * count + 2u) * 4u + 1u] = (int32_t)(1u * count + 1u);
		links.next[(2u * count + 1u) * 4u + 0u] = (int32_t)(2u * count + 2u);   // the floor's two cells
		links.next[(2u * count + 2u) * 4u + 1u] = (int32_t)(2u * count + 1u);

		std::vector<float> const firstCells = { 1.0f, 1.0f, 10000.0f, 100.0f, 0.0f, 0.0f, 10000.0f, 0.0f, 1.0f, -1.0f, 10000.0f, -3000.0f };
		// the falls of their own: the yard's cell 0 (place 0) onto the gallery's cell 1 (place 4), and the gallery's cell 1 back toward -x has none; then two
		// that cannot be written: onto a cell that is not beside (place 0 onto place 5), and from a side that has a partner (place 4 onto place 5: toward +x)
		std::vector<int32_t> const falls = { 0, 4, 0, 5, 4, 5 };
		std::vector<std::vector<float> > cells, next;
		long long marked = 0, notMarked = 0;
		bool const made = AvPxUnderCover_CardLists(3, 1, floors, links, falls, firstCells, 10000.0f, &cells, &next, &marked, &notMarked);

		Check(made && cells.size() == 3u && next.size() == 3u && cells[0] == firstCells, "the card's lists are a list a sheet, and the first sheet's cells are the build-up's own, untouched");
		Check(made && cells[1][1 * 4 + 0] == 1.0f && cells[1][1 * 4 + 1] == 0.0f && cells[1][1 * 4 + 2] == 10000.0f && cells[1][1 * 4 + 3] == 2000.0f && cells[2][2 * 4 + 3] == 5000.0f
			&& cells[1][0 * 4 + 0] == 0.0f && cells[1][0 * 4 + 3] == 100.0f && cells[2][0 * 4 + 3] == 100.0f,
			"a later sheet's cell with a floor: no share of the rain, the hold, the floor's y; with none: no ground and the first sheet's y, so a read across its edge stays on one ground");
		Check(made && next[1][1 * 4 + 0] == 5.0f && next[1][2 * 4 + 1] == 4.0f && next[2][1 * 4 + 0] == 8.0f && next[2][2 * 4 + 1] == 7.0f && next[0][2 * 4 + 1] == -1.0f,
			"the table is the maker's, as numbers: each partner's place, none as -1");
		Check(made && marked == 1 && notMarked == 2 && next[0][0 * 4 + 0] == -6.0f && next[1][1 * 4 + 0] == 5.0f,
			"a fall of its own is written -(the low place + 2) on the high place's side toward it (place 0 onto place 4: -6); one onto a cell not beside, and one on a side that has a partner, are not written, and counted");

		// THE LANDINGS from that table: place 4 is given the fall from place 0, sent on side 0
		std::vector<std::vector<float> > landings;
		long long landed = 0, dropped = 0;

		Check(AvPxUnderCover_Landings(3, 1, &next, &landings, &landed, &dropped) && landed == 1 && dropped == 0 && landings.size() == 3u && landings[1][1 * 4 + 0] == 0.0f && landings[1][1 * 4 + 1] == -1.0f
			&& landings[1][1 * 4 + 2] == -1.0f && landings[1][1 * 4 + 3] == 0.0f && landings[0][0 * 4 + 0] == -1.0f && next[0][0 * 4 + 0] == -6.0f,
			"the low place's landing names the high place and its side; every other place has none; the table is left as it was");

		// four falls onto one place: three land, the fourth is made none in the table. A map of 3 by 3 cells, two sheets: the middle cell's floor on sheet 1
		// (place 9 + 4 = 13) under the four cells round it on sheet 0
		std::vector<std::vector<float> > four(2, std::vector<float>(9 * 4, -1.0f)), fourLandings;

		four[0][3 * 4 + 0] = -15.0f;   // cell 3 (to the -x of the middle) toward +x
		four[0][5 * 4 + 1] = -15.0f;   // cell 5 toward -x
		four[0][1 * 4 + 2] = -15.0f;   // cell 1 toward +z
		four[0][7 * 4 + 3] = -15.0f;   // cell 7 toward -z

		Check(AvPxUnderCover_Landings(3, 3, &four, &fourLandings, &landed, &dropped) && landed == 3 && dropped == 1 && fourLandings[1][4 * 4 + 0] == 1.0f && fourLandings[1][4 * 4 + 1] == 3.0f
			&& fourLandings[1][4 * 4 + 2] == 5.0f && fourLandings[1][4 * 4 + 3] == 2.0f + 4.0f * 0.0f + 16.0f * 1.0f && four[0][7 * 4 + 3] == -1.0f && four[0][1 * 4 + 2] == -15.0f,
			"four falls onto one place: three land (their places and their sides, 2 + 4 x 0 + 16 x 1), and the fourth is made none in the table, so its high place does not send into nowhere");

		// falls that name nothing real are made none: a place off the map, half a place, a cell that is not on that side
		std::vector<std::vector<float> > wrong(1, std::vector<float>(3 * 4, -1.0f)), wrongLandings;

		wrong[0][0 * 4 + 0] = -7.0f;    // place 5: off a map of three places
		wrong[0][1 * 4 + 0] = -3.5f;    // place 1.5
		wrong[0][2 * 4 + 0] = -2.0f;    // place 0, which is not toward +x of cell 2
		wrong[0][0 * 4 + 1] = NAN;

		Check(AvPxUnderCover_Landings(3, 1, &wrong, &wrongLandings, &landed, &dropped) && landed == 0 && dropped == 3 && wrong[0][0] == -1.0f && wrong[0][4] == -1.0f && wrong[0][8] == -1.0f
			&& wrongLandings[0][0 * 4 + 0] == -1.0f, "a fall onto a place off the map, onto half a place, or onto a cell that is not on that side: made none, and counted; a number that is none is no fall");

		// refusals
		std::vector<std::vector<float> > shortTable(1, std::vector<float>(11, -1.0f)), none;
		AvPxUnderCoverFloors wrongFirst = floors;
		std::vector<int32_t> const odd = { 0 };

		wrongFirst.has[0][1] = 1;   // (a first face by the floors where the map has no open ground)
		wrongFirst.sky[1] = 0;

		// A FIRST FACE ON A LATER SHEET (a mover's top; the level's own floors keep their sheets): cell 0's first face is on sheet 2 now, over its yard on sheet 0
		AvPxUnderCoverFloors mover = floors;
		AvPxUnderCoverLinks noLinks = links;
		std::vector<float> topCells = firstCells;
		std::vector<std::vector<float> > withTop, withTopNext, sheetless;

		mover.has[2][0] = 1;
		mover.ground[2][0] = -1500.0f;
		mover.sky[0] = 2;
		topCells[3] = -1500.0f;

		Check(AvPxUnderCover_CardLists(3, 1, mover, noLinks, {}, topCells, 10000.0f, &withTop, &withTopNext, &marked, &notMarked) && withTop[2][0] == 1.0f && withTop[2][1] == 1.0f
			&& withTop[2][3] == -1500.0f && withTop[0][0] == 1.0f && withTop[0][1] == 0.0f && withTop[0][3] == 100.0f && withTop[0][2 * 4 + 1] == -1.0f,
			"a mover's top is the first face on a later sheet: it takes the first face's share of the rain, and the yard under it keeps its place on the first sheet, with no rain");

		// and the same top with no sheet left for it: the cell is closed in the first faces' list, and the yard under it still has its place
		mover.has[2][0] = 0;
		mover.sky[0] = -1;
		topCells[0] = 0.0f;
		Check(AvPxUnderCover_CardLists(3, 1, mover, noLinks, {}, topCells, 10000.0f, &sheetless, &withTopNext, &marked, &notMarked) && sheetless[0][0] == 1.0f && sheetless[0][1] == 0.0f
			&& sheetless[0][3] == 100.0f && sheetless[2][0] == 0.0f, "a top with no sheet left for it takes nothing from the floor under it");

		Check(!AvPxUnderCover_Landings(3, 1, &shortTable, &landings, &landed, &dropped) && landings.empty() && !AvPxUnderCover_Landings(3, 1, &none, &landings, &landed, &dropped)
			&& !AvPxUnderCover_Landings(3, 1, nullptr, &landings, &landed, &dropped), "the landings of a table that is not the map's, or of none: refused");
		Check(!AvPxUnderCover_CardLists(3, 1, wrongFirst, links, falls, firstCells, 10000.0f, &cells, &next, &marked, &notMarked) && cells.empty() && next.empty()
			&& !AvPxUnderCover_CardLists(3, 1, floors, links, odd, firstCells, 10000.0f, &cells, &next, &marked, &notMarked)
			&& !AvPxUnderCover_CardLists(3, 2, floors, links, falls, firstCells, 10000.0f, &cells, &next, &marked, &notMarked),
			"floors whose first faces are not the map's open cells, half a fall, or a map of another size: no lists are made");
		Check(AvPxUnderCover_SideToward(3, 3, 4, 5) == 0 && AvPxUnderCover_SideToward(3, 3, 4, 3) == 1 && AvPxUnderCover_SideToward(3, 3, 4, 7) == 2 && AvPxUnderCover_SideToward(3, 3, 4, 1) == 3
			&& AvPxUnderCover_SideToward(3, 3, 2, 3) == -1 && AvPxUnderCover_SideToward(3, 3, 4, 4) == -1 && AvPxUnderCover_SideToward(3, 3, 4, 9) == -1,
			"the side a cell lies on: +x, -x, +z, -z; the end of one row and the start of the next are not side by side; a cell is not beside itself");
	}

	printf("which floor's water is round a place, of a stack of floors (the one rule asked the look under the water's old way: backs counted)\n");
	{
		float const none = NAN;
		// a cell's floors, a sheet each, none a ceiling's back
		auto const stackOf = [](std::vector<float> const &ys)
		{
			AvPxCellFloors cell;

			cell.sheets = (int)ys.size();

			for (size_t s = 0; s < ys.size() && s < (size_t)kAvPxUnderCoverMostSheets; s++)
			{
				cell.y[s] = ys[s];
			}

			return cell;
		};
		AvPxPlaceAsk old;

		old.slack = 50.0;
		old.underAllTakesLowest = true;
		old.backsCount = true;

		// two grounds, as the map's two grounds give them: a roof's top at -3000 on sheet 0, a room's floor at 0 on sheet 1
		AvPxCellFloors const two = stackOf({ -3000.0f, 0.0f }), onlySky = stackOf({ 0.0f, none }), onlyUnder = stackOf({ none, 0.0f });
		AvPxPlaceAsk wide = old;

		wide.slack = 300.0;

		Check(AvPxUnderCover_SheetOfAPlace(two, -1500.0, old) == 1 && AvPxUnderCover_SheetOfAPlace(two, -3200.0, old) == 0 && AvPxUnderCover_SheetOfAPlace(two, -2960.0, old) == 0
			&& AvPxUnderCover_SheetOfAPlace(two, -2949.0, old) == 1 && AvPxUnderCover_SheetOfAPlace(two, -2950.0, old) == 0 && AvPxUnderCover_SheetOfAPlace(two, -2900.0, old) == 1
			&& AvPxUnderCover_SheetOfAPlace(two, -2900.0, wide) == 0,
			"two grounds: in the room, over the roof, 40 mm under the roof's plane (its own), the hand-over at the slack to the millimetre, a wider slack keeping a place for the roof");
		Check(AvPxUnderCover_SheetOfAPlace(onlySky, 500.0, old) == 0 && AvPxUnderCover_SheetOfAPlace(onlyUnder, -100.0, old) == 1 && AvPxUnderCover_SheetOfAPlace(onlyUnder, 900.0, old) == 1,
			"a cell of one ground only: its own, a place under it in its water (the lowest)");

		// three floors: the slab over the level (y -34430, sheet 0), the shop level (y -14424, sheet 1), the corridor (y -4379, sheet 2)
		AvPxCellFloors const three = stackOf({ -34430.0f, -14424.0f, -4379.0f });

		Check(AvPxUnderCover_SheetOfAPlace(three, -36000.0, old) == 0 && AvPxUnderCover_SheetOfAPlace(three, -20000.0, old) == 1 && AvPxUnderCover_SheetOfAPlace(three, -6000.0, old) == 2
			&& AvPxUnderCover_SheetOfAPlace(three, -4000.0, old) == 2, "three floors: an eye over the slab is in the first sheet's water, one in the shop level in the second's, one in the corridor in the third's, and one under the corridor in the lowest's");
		Check(AvPxUnderCover_SheetOfAPlace(three, -14424.0 + 50.0, old) == 1 && AvPxUnderCover_SheetOfAPlace(three, -14424.0 + 51.0, old) == 2,
			"the hand-over from one floor to the one under it is at the slack under the upper floor, to the millimetre");

		// the sheets need not lie in the order of their heights: the corridor on sheet 1 and the shop level on sheet 2
		AvPxCellFloors const mixed = stackOf({ -34430.0f, -4379.0f, -14424.0f }), gap = stackOf({ -34430.0f, none, -4379.0f, none });

		Check(AvPxUnderCover_SheetOfAPlace(mixed, -20000.0, old) == 2 && AvPxUnderCover_SheetOfAPlace(mixed, -6000.0, old) == 1 && AvPxUnderCover_SheetOfAPlace(gap, -6000.0, old) == 2
			&& AvPxUnderCover_SheetOfAPlace(gap, -40000.0, old) == 0, "the floors are taken by their heights, whatever sheets they lie on; a sheet with no floor in the cell is passed over");

		AvPxPlaceAsk noSlack = old;
		AvPxCellFloors noSheets = three, tooMany = three;

		noSlack.slack = none;
		noSheets.sheets = 0;
		tooMany.sheets = 9;

		Check(AvPxUnderCover_SheetOfAPlace(three, none, old) == -1 && AvPxUnderCover_SheetOfAPlace(three, -6000.0, noSlack) == -1 && AvPxUnderCover_SheetOfAPlace(noSheets, -6000.0, old) == -1
			&& AvPxUnderCover_SheetOfAPlace(tooMany, -6000.0, old) == -1 && AvPxUnderCover_SheetOfAPlace(stackOf({ none }), -6000.0, old) == -1,
			"a place or a slack that is no number, no sheets or more than eight, a cell with no floor at all: none (the look under the water then reads the first sheet)");
	}

	printf("the sheet of a place: one rule for every maker, each saying its own slack and choices\n");
	{
		float const none = NAN;
		// a cell's floors, a sheet each: their heights (y grows down) and which are a ceiling's back
		auto const floorsOf = [](std::vector<float> const &ys, std::vector<bool> const &backs)
		{
			AvPxCellFloors cell;

			cell.sheets = (int)ys.size();

			for (size_t s = 0; s < ys.size() && s < (size_t)kAvPxUnderCoverMostSheets; s++)
			{
				cell.y[s] = ys[s];
				cell.back[s] = s < backs.size() && backs[s];
			}

			return cell;
		};
		AvPxPlaceAsk const eye = AvPxPlaceAsk_OfABody();     // the look under the water and the waves at the player's feet ask as the game does: one ask of a body (50 mm, under every
		AvPxPlaceAsk const waves = AvPxPlaceAsk_OfABody();   // floor the lowest one's water, backs passed over)
		AvPxPlaceAsk tap;

		tap.slack = 100.0;    // a tap's landing: 100 mm (its water arrives from above), under every floor none, backs passed over

		// three floors: the slab over the level (y -34430, sheet 0), the shop level (y -14424, sheet 1), the corridor (y -4379, sheet 2)
		AvPxCellFloors const three = floorsOf({ -34430.0f, -14424.0f, -4379.0f }, {});

		Check(AvPxUnderCover_SheetOfAPlace(three, -14424.0, eye) == 1 && AvPxUnderCover_SheetOfAPlace(three, -14424.0, tap) == 1 && AvPxUnderCover_SheetOfAPlace(three, -14424.0, waves) == 1,
			"a place at its floor is in its floor's water, for every maker");
		Check(AvPxUnderCover_SheetOfAPlace(three, -14424.0 - 500.0, eye) == 1 && AvPxUnderCover_SheetOfAPlace(three, -14424.0 - 3000.0, waves) == 1 && AvPxUnderCover_SheetOfAPlace(three, -36000.0, eye) == 0,
			"a place up to 50 cm over its floor, or anywhere under the floor over it, is in its floor's water; over the highest floor, in the highest's");
		Check(AvPxUnderCover_SheetOfAPlace(three, -4379.0 - 1700.0, eye) == 2 && AvPxUnderCover_SheetOfAPlace(three, -4379.0 - 1700.0, tap) == 2,
			"a place in a room under a higher floor (an eye in the corridor, 1.7 m over its floor) is in the room's floor's water, not the floor's over it");
		Check(AvPxUnderCover_SheetOfAPlace(three, -14424.0 + 40.0, waves) == 1 && AvPxUnderCover_SheetOfAPlace(three, -14424.0 + 60.0, waves) == 2
			&& AvPxUnderCover_SheetOfAPlace(three, -14424.0 + 60.0, tap) == 1 && AvPxUnderCover_SheetOfAPlace(three, -14424.0 + 120.0, tap) == 2,
			"a sunk place is given its floor's height within the maker's own slack: 40 mm under the shop's floor is the shop's at 50 mm, 60 mm is the corridor's; the tap keeps 60 mm and lets 120 go");
		Check(AvPxUnderCover_SheetOfAPlace(three, -4379.0 + 1000.0, eye) == 2 && AvPxUnderCover_SheetOfAPlace(three, -4379.0 + 1000.0, tap) == -1 && AvPxUnderCover_SheetOfAPlace(three, -4379.0 + 1000.0, waves) == 2,
			"a place under every floor: the eye and the waves (one ask of a body) are in the lowest one's water, the tap's landing in none");

		// a roof whose top is a ceiling's back (y -3000, sheet 0) over a room (y 0, sheet 1)
		AvPxCellFloors const roof = floorsOf({ -3000.0f, 0.0f }, { true, false });
		AvPxPlaceAsk eyeCountingBacks = eye;

		eyeCountingBacks.backsCount = true;

		Check(AvPxUnderCover_SheetOfAPlace(roof, -3000.0 - 1700.0, eye) == 1 && AvPxUnderCover_SheetOfAPlace(roof, -3000.0 - 1700.0, eyeCountingBacks) == 0,
			"an eye standing on a ceiling's back: passed over, it is in the room's water under the roof (standing under it, so not under water); counted, the back's");
		Check(AvPxUnderCover_SheetOfAPlace(roof, -2990.0, eye) == 1 && AvPxUnderCover_SheetOfAPlace(roof, -2990.0, eyeCountingBacks) == 0,
			"an eye at the top of a room flooded to its ceiling, 10 mm under the roof's plane: the room's water, not the roof's back read dry (underwater_view.cpp's own case)");
		Check(AvPxUnderCover_SheetOfAPlace(floorsOf({ -3000.0f }, { true }), -4000.0, eye) == -1 && AvPxUnderCover_SheetOfAPlace(floorsOf({ -3000.0f }, { true }), -4000.0, eyeCountingBacks) == 0,
			"a cell whose only floor is a ceiling's back: passed over there is no floor, so none, even for a maker that takes the lowest");

		// the floors are taken by their heights, whatever sheet they lie on; a height that is no number is no floor
		Check(AvPxUnderCover_SheetOfAPlace(floorsOf({ -34430.0f, -4379.0f, -14424.0f }, {}), -20000.0, eye) == 2 && AvPxUnderCover_SheetOfAPlace(floorsOf({ -34430.0f, none, -4379.0f }, {}), -6000.0, eye) == 2,
			"the sheets need not lie in the order of their heights; a height that is no number is no floor");

		AvPxPlaceAsk noSlack = eye;
		AvPxCellFloors noSheets = three, tooMany = three;

		noSlack.slack = none;
		noSheets.sheets = 0;
		tooMany.sheets = kAvPxUnderCoverMostSheets + 1;

		Check(AvPxUnderCover_SheetOfAPlace(three, none, eye) == -1 && AvPxUnderCover_SheetOfAPlace(three, -6000.0, noSlack) == -1 && AvPxUnderCover_SheetOfAPlace(noSheets, -6000.0, eye) == -1
			&& AvPxUnderCover_SheetOfAPlace(tooMany, -6000.0, eye) == -1, "a place or a slack that is no number, no sheets or more than the most: none");
	}

	printf("the floors reach the card: the game's own files\n");
	{
		std::string const card = ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp"), made = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");
		std::string const map = ReadSourceFile("avpx/game/weather-water/water_map.cpp");   // (the water map's own making: the floors are counted and laid there)
		size_t const landingsAt = card.find("bool const landed = table && AvPxUnderCover_Landings(card.cellsX, card.cellsZ, &tableSent, &landingsSent, &landingsMade, &fallsDropped);");
		size_t const tableAt = card.find("card.next = landed ? put(card.next, kAvPxCardWindowNext, 0, sent(tableSent), 4u, rowNone, 15u, kAvPxSentNone, true) : (anew ? SentPicture() : card.next);");
		size_t const sentAt = card.find("card.landings = card.next ? put(card.landings, kAvPxCardWindowNext | kAvPxCardWindowLips, 1, sent(landingsSent), 4u, rowLanding, 7u, rowLanding.data(), false) : SentPicture();");

		Check(landingsAt != std::string::npos && tableAt != std::string::npos && sentAt != std::string::npos && landingsAt < tableAt && tableAt < sentAt,
			"SOURCE: the card makes the landings from the table BEFORE it sends the table (a fall with no landing is made none first), then sends both");
		Check(card.find("for (size_t s = 0; table && s < sheets && s < lists.next.size(); s++)") != std::string::npos && card.find("tableSent.push_back(lists.next[s]);") != std::string::npos,
			"SOURCE: from the sheets this card steps alone, out of the lists already made sound: a foot on a sheet it does not step is no landing");
		Check(card.find("AvPxSentRange const underIn = { 0.0f, (float)(sheets - 1u), true };") != std::string::npos
			&& card.find("if (!(lists.doors[c] >= 0.5f && lists.doors[c] <= (float)AvPxRainDoors::kMost + 0.5f) || !AvPxSent_InRange(underAsked, underIn))") != std::string::npos
			&& card.find("if (face >= sheets || under == face || noCells[face][c] != 0 || noCells[under][c] != 0)") != std::string::npos,
			"SOURCE: a door's cell under its face is named only by a sheet this card steps, never the face's own, and never when either of the two places was made no cell");
		Check(made.find("if (card.flux && !AvPxCardTwoGrounds_Asked())") != std::string::npos && made.find("if (card.flux && !laidByFloors)") != std::string::npos
			&& made.find("&& AvPxUnderCover_CardLists(m.cellsX, m.cellsZ, floorsKept.floors, floorsKept.links, floorsKept.falls, card.cells[0], (float)numbers.capMm, &byCells, &byTable, &marked, &notMarked))") != std::string::npos,
			"SOURCE: the build-up hands the card the floors on every water level, from the first sheet's cells as it laid them; with the older two grounds asked, or when they do not fit, two sheets");
		Check(map.find("sky.first = true;") != std::string::npos && map.find("AvPxSheets_Make((int)cells, faces, places, kAvPxSheetsMost, &made, true, true)") != std::string::npos,
			"SOURCE: and the floors are laid with every cell's first face on the first sheet, and the second grounds before the other floors under cover");
		Check(map.find("floorsKept.underPolygons.push_back(places[i].face);") != std::string::npos
			&& map.find("for (int k : floorsByPlace ? floorsKept.underPolygons : std::vector<int>())") != std::string::npos
			&& map.find("if (listed + listedBeside + listedByFloors >= kMostFloorsUnderCover)") != std::string::npos,
			"SOURCE: with the floors, every polygon that holds a place on a sheet after the first joins the floors the cut cuts (a third floor or deeper too), under the same most");
		Check(map.find("\t\tif (!AvPxCardTwoGrounds_Asked())\n\t\t{\n\t\t\tTellFloors(polygons, buckets, nothingUnder, firstFaceY, m, uneven, limit, has1, second, links);\n\t\t}") != std::string::npos
			&& map.find("\t\tTellFloors(polygons, buckets, nothingUnder, firstFaceY, m, uneven, limit, has1, second, links);\n\n\t\tunderCover.made") == std::string::npos,
			"SOURCE: the floors' sheets are laid and kept on every water level, unless the older two grounds are asked (-rendercardtwogrounds)");
	}

	printf("the floors are the way on every water level, the older two grounds a developer's word: the game's own files\n");
	{
		// every file that read or named the floors' word while the floors were being built
		char const *const files[] = { "avpx/game/weather-water/card_material.h", "avpx/game/main/winmain.cpp", "avpx/game/weather-water/water_map.cpp", "avpx/game/weather-water/water_map.h",
		                              "avpx/game/weather-water/avpx_weather_buildup.cpp", "avpx/game/weather-water/avpx_weather_buildup.h", "avpx/game/weather-water/flood_snow_source.cpp",
		                              "avpx/game/weather-water/water_flow_tell.h", "avpx/renderer/shared/flood_snow_draw.cpp", "avpx/renderer/shared/snow_card_draw.cpp" };
		int read = 0, oldSwitch = 0, oldWordOutsideWinmain = 0;

		for (char const *name : files)
		{
			std::string const text = ReadSourceFile(name);

			read += text.empty() ? 0 : 1;
			oldSwitch += text.find("AvPxCardFloors_Asked") != std::string::npos ? 1 : 0;
			oldWordOutsideWinmain += (std::string(name) != "avpx/game/main/winmain.cpp" && text.find("rendercardfloors") != std::string::npos) ? 1 : 0;
		}

		Check(read == (int)(sizeof(files) / sizeof(files[0])), "SOURCE: every one of the files is read");
		Check(oldSwitch == 0, "SOURCE: no file asks or names the floors' old switch (AvPxCardFloors_Asked)");
		Check(oldWordOutsideWinmain == 0, "SOURCE: no file but the start's names the old word (-rendercardfloors)");

		std::string const material = ReadSourceFile("avpx/game/weather-water/card_material.h"), start = ReadSourceFile("avpx/game/main/winmain.cpp");
		std::string const map = ReadSourceFile("avpx/game/weather-water/water_map.cpp"), made = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");
		std::string const draw = ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp");

		Check(material.find("inline bool &AvPxCardTwoGrounds_Asked()\n{\n\tstatic bool asked = false;\n\treturn asked;\n}") != std::string::npos, "SOURCE: the switch is the older two grounds', and off unless asked");
		Check(map.find("\t\tif (!AvPxCardTwoGrounds_Asked())\n\t\t{\n\t\t\tTellFloors(") != std::string::npos
			&& map.find("bool const floorsByPlace = !AvPxCardTwoGrounds_Asked() && floorsKept.made && floorsKept.fits;") != std::string::npos
			&& made.find("if (card.flux && !AvPxCardTwoGrounds_Asked())") != std::string::npos
			&& made.find("if (!waterMaterial || !cardLaidByFloors || AvPxBuildUpModules.size() != 1 || !floorsKept.made || !floorsKept.fits)") != std::string::npos
			&& made.find("if (cardLaidByFloors && floorsKept.made && sheets <= (size_t)kAvPxUnderCoverMostSheets") != std::string::npos,
			"SOURCE: each reader asks the two grounds' switch (the floors' making, the floors under cover the cut cuts, the card's lists), or what the card was laid by (the drawing's sheets, the sheet of a place)");

		// THE CARD AND THE DRAWING ARE HANDED THE SAME FLOORS: the drawing's sheets and the sheet of a place follow what the card's lists were laid by, so a card
		// not laid by the floors (its lists by the floors refused, or no flux) has two sheets and the drawing and a place read two sheets too, never the floors
		{
			// (both reset in the build-up's let-go, which every making asks first, so at the level's start; the level's end asks it too: AvPxWeather_LetGoOfTheLevel)
			size_t const letGoAt = made.find("\nlong long AvPxBuildUp_LetGo()\n{\n");
			size_t const letGoEnd = letGoAt == std::string::npos ? std::string::npos : made.find("\n}\n", letGoAt);
			size_t const startAt = letGoAt == std::string::npos ? std::string::npos : made.find("\twaterMaterial = false;   // decided again by the next making", letGoAt);
			size_t const makeAt = made.find("\nvoid AvPxBuildUp_Make()\n{\n");
			size_t const makeLetsGo = makeAt == std::string::npos ? std::string::npos : made.find("\tAvPxBuildUp_LetGo();", makeAt);
			size_t const makeAsks = makeAt == std::string::npos ? std::string::npos : made.find("\tAvPxWeatherAsk const &ask = AvPxWeather_Ask();", makeAt);
			size_t const inputsAt = made.find("\tvoid MakeCardInputs()\n\t{\n");
			size_t const inputsReset = inputsAt == std::string::npos ? std::string::npos : made.find("\t\tcardLaidByFloors = false;", inputsAt);
			size_t const listsAt = made.find("if (card.flux && !AvPxCardTwoGrounds_Asked())");
			size_t const keptAt = made.find("\t\tcardLaidByFloors = laidByFloors;");
			size_t const pairRule = made.find("if (card.flux && !laidByFloors)");
			std::string const none = "cardLaidByFloors = false;";
			size_t setsTrue = 0, assigns = 0;

			for (size_t at = made.find("cardLaidByFloors = "); at != std::string::npos; at = made.find("cardLaidByFloors = ", at + 1))
			{
				assigns++;
				setsTrue += made.compare(at, none.size(), none) == 0 ? 0 : 1;
			}

			Check(made.find("\tbool cardLaidByFloors = false;") != std::string::npos && startAt != std::string::npos && startAt < letGoEnd
				&& made.find("\tcardLaidByFloors = false;", startAt) == made.find("\n", startAt) + 1 && makeLetsGo != std::string::npos && makeAsks != std::string::npos && makeLetsGo < makeAsks,
				"SOURCE: what the card was laid by is kept for the level, and none at the level's start, beside the water's own switch (both reset in the build-up's let-go, which every making asks before anything else)");
			Check(inputsReset != std::string::npos && listsAt != std::string::npos && inputsReset < listsAt && keptAt != std::string::npos && listsAt < keptAt && pairRule != std::string::npos && keptAt < pairRule,
				"SOURCE: none again as the card's inputs are made, then set from the lists as they were laid, before anything else reads it");
			// (and a window of the map made again that cannot be used puts back what the card's lists were laid by, as they stand: AvPxBuildUp_RemakeWindow)
			size_t const windowAt = made.find("\nbool AvPxBuildUp_RemakeWindow(char const name[8], int const place[3])\n{\n");
			size_t const windowEnd = windowAt == std::string::npos ? std::string::npos : made.find("\n}\n", windowAt);
			size_t const undoAt = windowAt == std::string::npos ? std::string::npos : made.find("\t\tWaterMap::UndoWindow(keptFloorOf);", windowAt);
			size_t const putBackAt = undoAt == std::string::npos ? std::string::npos : made.find("\t\tcardLaidByFloors = laid;", undoAt);

			Check(assigns == 5 && setsTrue == 2 && putBackAt != std::string::npos && windowEnd != std::string::npos && putBackAt < windowEnd && made.find("cardLaidByFloors = laid;") == putBackAt + 2,
				"SOURCE: only the lists laid by the floors set it (its declaration, two resets and the one setting), and a window made again that cannot be used puts it back as it was");
			Check(made.find("(or none were made)") == std::string::npos && made.find("\"the level's floors were not made\"") != std::string::npos
				&& made.find("\"the level's floors do not fit this map's cells\"") != std::string::npos && made.find("\"the card's lists by the level's floors were refused (the floors made and fitting the map)\"") != std::string::npos
				&& made.find("\", so the card is handed the two grounds and no water is drawn (the one water surface is laid by the level's floors alone)\"") != std::string::npos
				&& made.find("the two sheets' split") == std::string::npos,
				"SOURCE: a card handed the two grounds says why, of three: the floors not made, not fitting, or their lists refused; and that no water is drawn then (no split of the cut is left to name)");
		}
		Check(draw.find("those frames drew the grounds a sheet") == std::string::npos && draw.find("\"those frames drew no water; said once)\"") != std::string::npos,
			"SOURCE: the one surface's waiting line says what those frames drew (no water: nothing else of it is drawn), with no switch");
		Check(draw.find("\t\t\tif (!AvPxCardWater_On() && (!cf.made || cf.cellsX != m.cellsX") != std::string::npos,
			"SOURCE: on a water level the map's own 1 m ground is not built (nothing draws it there: the one surface is the level's water)");
		Check(draw.find("\tany = any || strips.used > 2 || wallSnow.used > 2 || AvPxCardWater_On();") != std::string::npos,
			"SOURCE: and a water level still goes on to the ground pass, which draws the one surface or says once why it cannot");

		size_t const word = start.find("\t\tif (devSwitch(\"-rendercardtwogrounds\"))\n\t\t{\n\t\t\tAvPxCardTwoGrounds_Asked() = true;\n\t\t\tLogString(");
		size_t const gone = start.find("\t\tif (CommandLineFindSwitch(command_line, \"-rendercardfloors\"))\n\t\t{\n\t\t\tLogString(");
		size_t const goneEnd = gone == std::string::npos ? std::string::npos : start.find("\n\t\t}", gone);
		std::string const goneBlock = goneEnd == std::string::npos ? std::string() : start.substr(gone, goneEnd - gone);

		Check(word != std::string::npos, "SOURCE: -dev -rendercardtwogrounds turns the older two grounds on, and says so");
		Check(!goneBlock.empty() && goneBlock.find("= true") == std::string::npos && goneBlock.find("Asked()") == std::string::npos && start.find("devSwitch(\"-rendercardfloors\")") == std::string::npos,
			"SOURCE: -rendercardfloors, given, only says in the log that it is gone: it turns nothing on and refuses nothing");

		// A SNOW LEVEL MAKES NO FLOORS: they are made by TellFloors, called from the under-cover pass, which the map runs for water alone, and made again only over
		// a window of the map (WaterMap::RemakeWindow), which makes nothing where the floors were not made
		size_t const findAt = map.find("\tvoid FindUnderCover(std::vector<AlienWaysPolygon> const &polygons"), mapAt = map.find("bool WaterMap::MakeTheMap(");
		size_t const tellCall = map.find("TellFloors(polygons"), coverCall = map.find("FindUnderCover(polygons");
		size_t const windowAt = map.find("bool WaterMap::RemakeWindow("), windowCall = tellCall == std::string::npos ? std::string::npos : map.find("TellFloors(polygons", tellCall + 1);

		Check(tellCall != std::string::npos && findAt != std::string::npos && mapAt != std::string::npos && findAt < tellCall && tellCall < mapAt && windowAt != std::string::npos
			&& windowCall != std::string::npos && windowAt < windowCall && map.find("TellFloors(polygons", windowCall + 1) == std::string::npos
			&& map.find("if (!floors || AvPxBuildUpModules.size() != 1 || !floorsMaking.made)", windowAt) < windowCall,
			"SOURCE: the floors are made in one place, inside the under-cover pass, and made again only over a window of a map whose floors were made");
		Check(coverCall != std::string::npos && map.find("FindUnderCover(polygons", coverCall + 1) == std::string::npos
			&& map.find("\tif (waterMaterial && !allBuckets.empty() && !allNothingUnder.empty())\n\t{\n\t\tstd::vector<int> secondPolygon;\n\n\t\tFindUnderCover(polygons") != std::string::npos,
			"SOURCE: and the under-cover pass runs once, for a level whose card is water alone: a snow level makes no floors and keeps none");
		// (the floors' lines are said through FloorsSay: in the log when the whole map is made, and not for a window of it made again)
		Check(map.find("\tvoid FloorsSay(std::string const &line)\n\t{\n\t\tif (!floorsWindow)\n\t\t{\n\t\t\tLogString(line);") != std::string::npos
			&& map.find("FloorsSay(\"AvPx floors: the floors kept for the card and the drawing hold \"") != std::string::npos, "SOURCE: the floors' kept lists say their bytes in the log, for the cost of making them always");
		Check(map.find("not yet used") == std::string::npos && map.find("FloorsSay(\"AvPx floors: \" + std::to_string(places.size()) + \" floors of \"") != std::string::npos
			&& map.find("FloorsSay(\"AvPx floors: what each sheet holds: \"") != std::string::npos && map.find("FloorsSay(\"AvPx floors: the two grounds' \" + std::to_string(notKept)") != std::string::npos
			&& map.find("FloorsSay(\"AvPx floors: the table of neighbours over the sheets has \"") != std::string::npos,
			"SOURCE: the floors' lines say what each counts, and none says the floors are not used: they are, on every water level");
		{
			size_t const tellAt = map.find("\tvoid TellFloors("), findAt = map.find("\tvoid FindUnderCover(");
			size_t const headAt = tellAt == std::string::npos ? std::string::npos : map.rfind("\n\n", tellAt);
			std::string const tell = (headAt != std::string::npos && findAt != std::string::npos && headAt < findAt) ? map.substr(headAt, findAt - headAt) : std::string();

			Check(!tell.empty() && tell.find("NOTHING IS CHANGED BY THIS YET") == std::string::npos && tell.find("today's") == std::string::npos && tell.find("TODAY'S") == std::string::npos,
				"SOURCE: TellFloors, its words and its log say what it does on every water level, and name the two grounds as such (nothing there is 'today's')");
		}
	}

	printf("the older water, part one: the one surface is a water level's only water, and nothing is made for the grounds it replaced: the game's own files\n");
	{
		std::string const draw = ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp"), cut = ReadSourceFile("avpx/game/weather-water/avpx_rain_roofs_level.cpp");

		// THE GROUND PASS: on a water level its gate is the surface's own (its layer on the card for this cut), never the cut ground's, and inside it the surface is
		// drawn and nothing else (until its pictures are the card's size, nothing at all)
		size_t const gateAt = draw.find("bool const byCut = AvPxSnowCover_Cut() && source->snow && (water ? surfaceOnTheCard : cutGroundOnTheCard);");
		size_t const waterAt = draw.find("\t\t\t\tif (water)\n\t\t\t\t{\n\t\t\t\t\t// ON A WATER LEVEL THE ONE SURFACE IS THE ONLY WATER.");
		size_t const cutGroundAt = draw.find("Draw(device, cutGroundLayer);");
		size_t const mapGroundAt = draw.find("\t\t\t\tDraw(device, m.second.snow);");
		size_t const waterEnd = waterAt == std::string::npos ? std::string::npos : draw.find("\t\t\t\t\tbreak;   // (the water has no other draw)\n\t\t\t\t}", waterAt);
		size_t const noWaterAt = waterAt == std::string::npos ? std::string::npos : draw.find("\t\t\t\t\t\tbreak;   // (no water is drawn: the cut is off, or the surface is not on the card)", waterAt);

		Check(gateAt != std::string::npos, "SOURCE: the ground pass's gate on a water level is the one surface's layer, not the cut ground's");
		Check(waterAt != std::string::npos && waterEnd != std::string::npos && cutGroundAt != std::string::npos && mapGroundAt != std::string::npos && waterAt < waterEnd && waterEnd < cutGroundAt && waterEnd < mapGroundAt,
			"SOURCE: and on a water level the pass draws the surface, or nothing, and ends before the cut ground's draw and the map's own ground's");
		Check(noWaterAt != std::string::npos && noWaterAt < waterEnd && draw.find("LogString(std::string(\"AvPx water surface: no water is drawn: \")", waterAt) < noWaterAt,
			"SOURCE: with the cut off or the surface not on the card, a water level draws no water at all (never the map's own older ground), and says why once");
		auto const saysBeforeTheBreak = [&](char const *words) { size_t const at = waterAt == std::string::npos ? std::string::npos : draw.find(words, waterAt); return at != std::string::npos && at < noWaterAt; };

		Check(saysBeforeTheBreak("\"the cut is put off, and the one surface is the cut's\"") && saysBeforeTheBreak("\"the build-up's snow layer is off, and the one surface is drawn only with it\"")
			&& saysBeforeTheBreak("\"the one surface was not made, or was refused whole on its way to the drawing (flood_snow_source.cpp)\"")
			&& saysBeforeTheBreak("\"the one surface is refused by the drawing's own check (not whole, fewer than three corners, not a whole number of triangles, or past its caps)\"")
			&& saysBeforeTheBreak("\"the card would not take the one surface (its buffers could not be made or filled)\"") && saysBeforeTheBreak("\"the one surface is on the card for another cut\"")
			&& draw.find("not made, refused by a cap, or the card would not take it") == std::string::npos,
			"SOURCE: and the once-said reason names which cause, by what the drawing knows: the cut off, no snow layer, no surface handed over, refused by the drawing's own check, refused by the card, or on the card for another cut");
		{
			size_t const fits = draw.find("static bool WaterSurfaceFitsTheDrawing(FloodSnowSource const *source)");
			size_t const making = draw.find("\t\tbool const haveSurface = WaterSurfaceFitsTheDrawing(source);");
			size_t const saying = draw.find("bool const drawingRefuses = source->waterSurface && !WaterSurfaceFitsTheDrawing(source);");
			int calls = 0;

			for (size_t at = draw.find("WaterSurfaceFitsTheDrawing("); at != std::string::npos; at = draw.find("WaterSurfaceFitsTheDrawing(", at + 1))
			{
				calls++;
			}

			Check(fits != std::string::npos && making != std::string::npos && saying != std::string::npos && fits < making && calls == 3,
				"SOURCE: the drawing's check of the one surface is one function, asked where the surface is put on the card and where the reason is said, so the two cannot part");
		}
		Check(draw.find("\t// THE ONE WATER SURFACE ON THE CARD, OF ITS OWN") != std::string::npos && draw.find("surfaceWinding = surfaceMade ? FloodSnow::GroundWinding(surface.corners.data(), surface.corners.size(), surface.indices.data(), surface.indices.size()) : 0.0f;") != std::string::npos
			&& draw.find("\t\t\tgroundWinding = surfaceWinding;") != std::string::npos,
			"SOURCE: the surface's layer is made outside the cut ground's (none is built on a water level), and on a water level its own triangles' winding culls the pass, as the cut ground's did");
		Check(draw.find("if (!shed || !depth || d3d.snowCurtainEffect == kNullEffectID || !d3d.snowCurtainDecl || !source.snow || AvPxCardWater_On())") != std::string::npos,
			"SOURCE: the stream's curtains are not drawn on a water level (the surface draws the water's falls itself)");

		// THE MAKING: on a water level the cut's ground (its mesh, rims, skirts and outline) is not built, the stream's lips are not made, and the snow's measures
		// that read the cut's ground say there is none, not a fault
		size_t const surfaceAt = cut.find("MakeWaterSurface(view, source->floors, source->floorCount, area.walls);");
		size_t const skipAt = surfaceAt == std::string::npos ? std::string::npos : cut.find("\t\tif (waterOnTheCard)\n\t\t{\n\t\t\tcontinue;   // (the water's first sheet's ground is not built)", surfaceAt);
		size_t const groundAt = cut.find("FloodSnow::BuildSnowGround(view, source->floors, source->floorCount, cells, &mesh, &fine,");

		Check(skipAt != std::string::npos && groundAt != std::string::npos && surfaceAt < skipAt && skipAt < groundAt, "SOURCE: on a water level the cut's ground is not built: the surface is made, then the map goes on");
		Check(cut.find("LogString(\"AvPx snow stream: no lips made on a water level (the one water surface draws the water's falls)\");") != std::string::npos,
			"SOURCE: the stream's lips are not made on a water level");
		Check(cut.find("LogString(\"AvPx snow breaks: none on a water level (the cut's ground is the snow's; the water is the one surface)\");") != std::string::npos
			&& draw.find("LogString(\"AvPx snow edge depths: none on a water level (the cut's ground is the snow's; the water is the one surface)\");") != std::string::npos,
			"SOURCE: and the snow's two measures of the cut's ground say there is none on a water level, not a fault");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
