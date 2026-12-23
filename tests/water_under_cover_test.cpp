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
#include <stdio.h>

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
		bool const made = AvPxUnderCover_Link(f.cellsX, f.cellsZ, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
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
		bool const made = AvPxUnderCover_Link(6, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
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
			bool const made = AvPxUnderCover_Link(3, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, doorway, &links);
			bool const in = Next(f, links, 0, 0, 0) == Place(f, 1, 1);
			bool const passes = stands == kAvPxUnderCoverClear || stands == kAvPxUnderCoverKerb;
			std::string const name = stands == kAvPxUnderCoverClear ? "nothing" : (stands == kAvPxUnderCoverKerb ? "something low" : (stands == kAvPxUnderCoverWall ? "a wall" : "a shut door"));
			Check(made && Sound(f, links) && in == passes, name + " at the doorway: the yard's water " + (passes ? "passes into the room" : "does not pass"));
			Check(links.stoppedByWall == (stands == kAvPxUnderCoverWall ? 1 : 0) && links.stoppedByDoor == (stands == kAvPxUnderCoverDoor ? 1 : 0)
				&& links.kerbsOver == (stands == kAvPxUnderCoverKerb ? 1 : 0), name + ": counted as that and as nothing else");
			Check(passes || Next(f, links, 0, 0, 0) == Place(f, 0, 1), name + ": a stopped way in leaves the yard its old far partner (the roof)");
			Check(asked == 2, name + ": asked about the two pairs with a ground under cover, never about open ground");
		}
	}

	printf("today's open pairs are never rerouted\n");
	{
		// a yard cell beside a low platform (900 mm up, within the limit) with a ground under it at the yard's own height
		Field f = Flat(2, 1);
		Deck(&f, 1, -900.0f, 200.0f);
		AvPxUnderCoverLinks links;
		bool const made = AvPxUnderCover_Link(2, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
		Check(made && Sound(f, links) && Next(f, links, 0, 0, 0) == Place(f, 0, 1), "the yard's partner stays the platform's top, within the limit, though the ground under it is nearer");
		Check(Next(f, links, 1, 1, 1) == kAvPxUnderCoverNone && AvPxUnderCover_Alone(links, f.has1) == 1 && links.crossPairs == 0, "the ground under the platform has no partner: counted alone");
	}

	printf("a step under cover\n");
	{
		// two cells under one roof, their floors 1.5 m apart: no pair between them
		Field f = Flat(2, 1);
		Deck(&f, 0, -6000.0f, 0.0f);
		Deck(&f, 1, -6000.0f, 1500.0f);
		AvPxUnderCoverLinks links;
		bool const made = AvPxUnderCover_Link(2, 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links);
		Check(made && Sound(f, links) && Next(f, links, 1, 0, 0) == kAvPxUnderCoverNone && links.underPastLimit == 1 && links.underPairs == 0, "floors under cover further apart than the limit are no pair, and it is counted");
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
		bool const made = AvPxUnderCover_Link(40, 30, f.open0, f.ground0, f.has1, f.ground1, 1000.0, someWalls, &links);
		Check(made && Sound(f, links), "sound: every partner is a ground that is there, beside, and looks back");
		Check(links.underPairs > 0 && links.crossPairs > 0 && links.stoppedByWall > 0 && links.stoppedByDoor > 0 && links.kerbsOver > 0 && links.openFarLost > 0,
			"and the field tried every kind of pair (each count is over 0)");

		// with the grounds under cover taken away, the same field's open pairs are today's: none lost
		Field g = f;
		g.has1.assign(g.has1.size(), 0);
		AvPxUnderCoverLinks plain;
		bool const madePlain = AvPxUnderCover_Link(40, 30, g.open0, g.ground0, g.has1, g.ground1, 1000.0, someWalls, &plain);
		Check(madePlain && plain.openPairs == links.openPairs && plain.openFarPairs == links.openFarPairs + links.openFarLost,
			"the pairs within the limit are the same with and without the cover; the far ones differ by exactly those given up");
	}

	printf("sizes that are no map's (Tao 3)\n");
	{
		Field f = Flat(3, 2);
		AvPxUnderCoverLinks links;
		links.openPairs = 7;
		Check(!AvPxUnderCover_Link(0, 2, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && links.next.empty() && links.openPairs == 0, "no cells across: refused, the table empty and the counts 0");
		Check(!AvPxUnderCover_Link(3, -1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && links.next.empty(), "fewer than no cells along: refused");
		Check(!AvPxUnderCover_Link(4, 2, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && links.next.empty(), "arrays shorter than the map: refused");
		Check(!AvPxUnderCover_Link(1 << 11, (1 << 10) + 1, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && links.next.empty(), "more cells than the most: refused before any array is read");
		Check(!AvPxUnderCover_Link(3, 2, f.open0, f.ground0, f.has1, f.ground1, 0.0, NothingBetween, &links) && !AvPxUnderCover_Link(3, 2, f.open0, f.ground0, f.has1, f.ground1, nan(""), NothingBetween, &links)
			&& !AvPxUnderCover_Link(3, 2, f.open0, f.ground0, f.has1, f.ground1, 1e12, NothingBetween, &links), "a limit of 0, of no number, or past any level: refused");
		f.ground0[1] = (float)nan("");
		Check(AvPxUnderCover_Link(3, 2, f.open0, f.ground0, f.has1, f.ground1, 1000.0, NothingBetween, &links) && Sound(f, links) && links.openPairs == 4 && links.openFarPairs == 3,
			"a height that is no number is within no limit: its cell's three pairs are far ones (the card decides them), the table still sound");
		AvPxUnderCoverLinks other;
		Check(AvPxUnderCover_Alone(other, f.has1) == 0, "counting the alone ones on a table of another size gives 0 and reads nothing");
	}

	printf("the card's step over two sheets (snow_card_draw.cpp FluxAndFall, read as text)\n");
	{
		std::string const step = Between(ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp"), "\tbool FluxAndFall(AvPxBuildUpCard const &inputs, const float *step)\n", "\n\t}\n");
		Check(!step.empty(), "the function is there to read");
		Check(OnceEachInOrder(step, { "Pass(d3d.snowCardFluxEffect, card.flux[next],", "Pass(d3d.snowCardFluxEffect, card.flux1[next],", "card.fluxNow = next;",
			"Pass(d3d.snowCardFallEffect, card.scratch,", "Pass(d3d.snowCardFallEffect, card.scratch1," }),
			"each pass once, in the order: the flux of sheet 0, the flux of sheet 1, the flux pictures' swap, the fall of sheet 0, the fall of sheet 1");
		Check(OnceEachInOrder(step, { "{ 0, card.state }, { 1, card.cells }, { 2, card.flux[last] }, { 3, card.next }, { 4, card.sheet1On ? card.state1 : nullptr }, { 5, card.sheet1On ? card.cells1 : nullptr }",
			"{ 0, card.state1 }, { 1, card.cells1 }, { 2, card.flux1[last] }, { 3, card.next1 }, { 4, card.state }, { 5, card.cells }" }),
			"each sheet's flux reads its own depth and last flux and the OTHER sheet's depth, all from before this step's falls");
		Check(OnceEachInOrder(step, { "{ 2, card.flux[next] }, { 3, card.next }, { 4, card.sheet1On ? card.flux1[next] : nullptr }", "{ 2, card.flux1[next] }, { 3, card.next1 }, { 4, card.flux[next] }" }),
			"each sheet's fall reads this step's flux of both sheets");
		Check(OnceEachInOrder(step, { "Pass(d3d.snowCardFallEffect, card.scratch1,", "card.scratch1 = card.state1;", "card.state1 = fallen;" }),
			"the second sheet's water is swapped in only after its fall, the last pass of the four");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
