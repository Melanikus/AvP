// The test for avpx/game/weather-water/water_flow_tell.h: THE WATER'S FLOW, MEASURED: what passes from the ground under the sky in under the covers, against a weir.
// What must hold: a pair's flow is what the open cell sends less what the cell under cover sends back, in cubic metres a second by the cell and the step; the weir's
// figure is judged by the height the upper side's water really has (H over the HIGHER of the two grounds, and the speed it arrives with counted: E = H + v x v / 2g, the
// speed that of the pair behind the upper cell, 0 when it runs away or is not there, held to 10,000 mm/s): FREE, 1.705 x L x E^1.5, when the low side's water y stands at
// most two thirds of E; DROWNED, L x y x sqrt(2g (E - y)), otherwise, and nothing when y is not under E; nothing with no water over the sill and nothing when both stand
// level with no speed; the line says which; each sheet's water and the rain are added up; and numbers that are no map's, no place's or no number at all are refused or
// passed over (Tao 3: they come from a level and from the card). Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a
// non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "water_flow_tell.h"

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

static bool Near(double a, double b, double within)
{
	return fabs(a - b) <= within;
}

// A strip of cells along x, each with open ground at y 0; the card's arrays as they are sent and read back
struct Strip
{
	int cellsX;
	std::vector<float> cells, cells1, next, next1, water0, flux0, water1, flux1;
};

static Strip Flat(int cellsX)
{
	Strip s;
	s.cellsX = cellsX;
	size_t const count = (size_t)cellsX;
	s.cells.assign(count * 4u, 0.0f);
	s.cells1.assign(count * 4u, 0.0f);
	s.next.assign(count * 4u, -1.0f);
	s.next1.assign(count * 4u, -1.0f);
	s.water0.assign(count, 0.0f);
	s.water1.assign(count, 0.0f);
	s.flux0.assign(count * 4u, 0.0f);
	s.flux1.assign(count * 4u, 0.0f);

	for (size_t c = 0; c < count; c++)
	{
		s.cells[c * 4u] = 1.0f;       // open
		s.cells[c * 4u + 1u] = 1.0f;  // its whole share of the rain
	}

	return s;
}

// Cell c gets a ground under cover at y underY, and its open ground (the cover's top) goes up to coverY
static void Cover(Strip *s, int c, float coverY, float underY)
{
	s->cells[(size_t)c * 4u + 3u] = coverY;
	s->cells1[(size_t)c * 4u] = 1.0f;
	s->cells1[(size_t)c * 4u + 3u] = underY;
}

// The open cell a and the ground under cover of the cell beside it toward +x are a pair
static void Join(Strip *s, int a)
{
	size_t const count = (size_t)s->cellsX;
	s->next[(size_t)a * 4u] = (float)(count + (size_t)a + 1u);
	s->next1[((size_t)a + 1u) * 4u + 1u] = (float)a;
}

// The scenes here are made as two sheets by name (the ground under the sky, the ground under cover). The measure takes a list a sheet: these hand the two
// over as that (one sheet when the second's cells are empty), so every row asks the measure what it always asked
static AvPxFlowSheets SheetsOf(std::vector<float> const &cells, std::vector<float> const &cells1, std::vector<float> const &next, std::vector<float> const &next1, std::vector<float> const &water0,
	std::vector<float> const &flux0, std::vector<float> const &water1, std::vector<float> const &flux1)
{
	AvPxFlowSheets s;

	s.cells = { cells };
	s.next = { next };
	s.water = { water0 };
	s.flux = { flux0 };

	if (!cells1.empty())
	{
		s.cells.push_back(cells1);
		s.next.push_back(next1);
		s.water.push_back(water1);
		s.flux.push_back(flux1);
	}

	return s;
}

static bool MeasureTwo(int cellsX, int cellsZ, double cellMm, double stepSeconds, double rainPerStep, double backKeeps, std::vector<float> const &cells, std::vector<float> const &cells1,
	std::vector<float> const &next, std::vector<float> const &next1, std::vector<float> const &water0, std::vector<float> const &flux0, std::vector<float> const &water1, std::vector<float> const &flux1, AvPxFlowTotals *out)
{
	return AvPxFlow_Measure(cellsX, cellsZ, cellMm, stepSeconds, rainPerStep, backKeeps, SheetsOf(cells, cells1, next, next1, water0, flux0, water1, flux1), out);
}

static std::vector<std::string> PlaceLinesTwo(int px, int pz, int cellsX, int cellsZ, double cellMm, double stepSeconds, std::vector<float> const &cells, std::vector<float> const &cells1,
	std::vector<float> const &water0, std::vector<float> const &flux0, std::vector<float> const &water1, std::vector<float> const &flux1)
{
	return AvPxFlow_PlaceLines(px, pz, cellsX, cellsZ, cellMm, stepSeconds, SheetsOf(cells, cells1, std::vector<float>(), std::vector<float>(), water0, flux0, water1, flux1));
}

static std::vector<std::string> ReadLinesTwo(int px, int pz, int cellsX, int cellsZ, std::vector<float> const &read0, std::vector<float> const &read1)
{
	std::vector<std::vector<float> > reads = { read0 };

	if (!read1.empty())
	{
		reads.push_back(read1);
	}

	return AvPxFlow_ReadLines(px, pz, cellsX, cellsZ, reads);
}

static bool Measure(Strip const &s, AvPxFlowTotals *t, double rainPerStep = 0.0, double backKeeps = 1.0)
{
	return MeasureTwo(s.cellsX, 1, 1000.0, 1.0 / 60.0, rainPerStep, backKeeps, s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, t);
}

// A SCENE FOR THE WATER BODY: cellsX cells in a row, each of the given sheets with the lists the measure takes; a place is sheet x cells + cell
struct BodyScene
{
	int cellsX;
	AvPxFlowSheets s;
};

static BodyScene BodyMake(int cellsX, int sheets)
{
	BodyScene b;
	size_t const count = (size_t)cellsX;

	b.cellsX = cellsX;
	b.s.cells.assign((size_t)sheets, std::vector<float>(count * 4u, 0.0f));
	b.s.next.assign((size_t)sheets, std::vector<float>(count * 4u, -1.0f));
	b.s.water.assign((size_t)sheets, std::vector<float>(count, 0.0f));
	b.s.flux.assign((size_t)sheets, std::vector<float>(count * 4u, 0.0f));
	return b;
}

static void BodyCell(BodyScene *b, int sheet, int x, float ground, float water, float share)
{
	b->s.cells[(size_t)sheet][(size_t)x * 4u] = 1.0f;
	b->s.cells[(size_t)sheet][(size_t)x * 4u + 1u] = share;
	b->s.cells[(size_t)sheet][(size_t)x * 4u + 3u] = ground;
	b->s.water[(size_t)sheet][(size_t)x] = water;
}

// a pair, both ways: the place (sheetA, xa) names (sheetB, xb) on sideA (0 is +x, 1 is -x), and that names it back on sideA ^ 1
static void BodyPair(BodyScene *b, int sheetA, int xa, int sideA, int sheetB, int xb)
{
	size_t const count = (size_t)b->cellsX;

	b->s.next[(size_t)sheetA][(size_t)xa * 4u + (size_t)sideA] = (float)((size_t)sheetB * count + (size_t)xb);
	b->s.next[(size_t)sheetB][(size_t)xb * 4u + (size_t)(sideA ^ 1)] = (float)((size_t)sheetA * count + (size_t)xa);
}

// a fall of its own from (sheet, x) on side onto the foot (footSheet, footX): the slot written -(foot + 2)
static void BodyFall(BodyScene *b, int sheet, int x, int side, int footSheet, int footX)
{
	b->s.next[(size_t)sheet][(size_t)x * 4u + (size_t)side] = -(float)((size_t)footSheet * (size_t)b->cellsX + (size_t)footX) - 2.0f;
}

static void BodySends(BodyScene *b, int sheet, int x, int side, float mm)
{
	b->s.flux[(size_t)sheet][(size_t)x * 4u + (size_t)side] = mm;
}

static std::vector<std::string> BodyAsk(BodyScene const &b, int px, double rainPerStep = 0.0)
{
	return AvPxFlow_BodyLines(px, 0, b.cellsX, 1, 1000.0, 0.0167, rainPerStep, b.s);
}

static bool Says(std::vector<std::string> const &lines, std::string const &part)
{
	return lines.size() == 1 && lines[0].find(part) != std::string::npos;
}

int main()
{
	printf("the weir's figure\n");
	{
		double a = -1.0, b = -1.0;
		double const level = AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 1000.0, 0.0, &a, &b);
		Check(Near(level, 1.705 * pow(0.5, 1.5), 1e-9) && Near(a, 500.0, 1e-9) && Near(b, 0.0, 1e-9), "half a metre over a level sill a metre long, still water, the far side dry: 1.705 x 0.5^1.5 = 0.603 m3/s (the number was 1.7: 0.601), toward the dry side");
		Check(Near(AvPxFlow_Weir(0.0, 0.0, 0.0, 500.0, 1000.0, 0.0, &a, &b), -level, 1e-9), "the same the other way round is the same number with the other sign");
		Check(Near(AvPxFlow_Weir(0.0, 500.0, 0.0, 500.0, 1000.0, 0.0, &a, &b), 0.0, 1e-12), "both sides standing level over the sill, no speed: nothing passes (y is not under E)");

		AvPxFlowWeirRead read;
		double const lowFree = AvPxFlow_Weir(0.0, 500.0, 0.0, 250.0, 1000.0, 0.0, &a, &b, &read);
		Check(Near(lowFree, level, 1e-9) && read.free && Near(read.energy, 500.0, 1e-9) && Near(read.lowHead, 250.0, 1e-9), "the low side risen to half the head, still water: 250 is under two thirds of 500 (333), so it is still the free weir");
		double const drowned = AvPxFlow_Weir(0.0, 500.0, 0.0, 400.0, 1000.0, 0.0, &a, &b, &read);
		Check(drowned > 0.0 && drowned < level && !read.free && Near(drowned, 1.0 * 0.4 * sqrt(2.0 * 9.81 * 0.1), 1e-9), "the low side risen to 400 of 500, over two thirds: drowned, 0.4 x sqrt(2g x 0.1) = 0.560 m3/s, less than the free weir");
		double const atTwoThirds = AvPxFlow_Weir(0.0, 600.0, 0.0, 400.0, 1000.0, 0.0, &a, &b, &read);
		Check(read.free && Near(atTwoThirds, 1.705 * pow(0.6, 1.5), 1e-9) && Near(1.0 * 0.4 * sqrt(2.0 * 9.81 * 0.2), 1.705 * pow(0.6, 1.5), 2e-3), "at exactly two thirds the free weir and the drowned one pass the same: the two meet");

		// THE ARRIVING SPEED, a row worked by hand: the yard's water 1757.8 mm over the sill, arriving at 1852 mm/s, the low side 1554 mm over it
		double const door = AvPxFlow_Weir(0.0, 1757.8, 0.0, 1554.0, 1000.0, 1852.0, &a, &b, &read);
		Check(Near(read.energy, 1757.8 + 1852.0 * 1852.0 / 19620.0, 1e-9) && Near(read.energy, 1932.6, 0.1) && !read.free && Near(read.arrive, 1852.0, 1e-9), "the door of a yard that runs: E = 1757.8 + 1852 x 1852 / 19620 = 1932.6 mm, and 1554 is over two thirds of that (1288): drowned");
		Check(Near(door, 4.235, 0.005) && Near(door, 1.554 * sqrt(19.62 * (read.energy - 1554.0) * 0.001), 1e-9), "and it passes 1.554 x sqrt(19.62 x 0.3786) = 4.235 m3/s");
		double const sameFree = AvPxFlow_Weir(0.0, 1757.8, 0.0, 100.0, 1000.0, 1852.0, &a, &b, &read);
		Check(read.free && Near(sameFree, 4.58, 0.01) && Near(sameFree, 1.705 * pow(read.energy * 0.001, 1.5), 1e-9), "the same E with the low side far under it is the free weir: 4.58 m3/s");
		Check(Near(AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 1000.0, 0.0, &a, &b), AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 1000.0, -300.0, &a, &b), 1e-12), "a speed under 0 counts as none");
		Check(Near(AvPxFlow_Weir(0.0, 500.0, 0.0, 500.0, 1000.0, 1000.0, &a, &b, &read), 0.0, 1.0) && read.energy > 500.0 && AvPxFlow_Weir(0.0, 500.0, 0.0, 500.0, 1000.0, 1000.0, &a, &b) > 0.0, "level heads with a speed arriving: E is over them, so something passes (the speed's height)");
		AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 1000.0, 1.0e9, &a, &b, &read);
		Check(Near(read.arrive, kAvPxFlowMostArrive, 1e-9) && Near(read.energy, 500.0 + 1.0e8 / 19620.0, 1e-6), "a speed past the most is held to 10,000 mm/s");
		AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 1000.0, std::numeric_limits<double>::quiet_NaN(), &a, &b, &read);
		Check(Near(read.arrive, 0.0, 1e-12) && Near(read.energy, 500.0, 1e-9), "a speed that is no number is none");

		// a fall: the ground under cover 3 m lower (y grows down), holding 300 mm: nothing of it stands over the sill
		double const fall = AvPxFlow_Weir(0.0, 200.0, 3000.0, 300.0, 1000.0, 0.0, &a, &b);
		Check(Near(fall, 1.705 * pow(0.2, 1.5), 1e-9) && Near(a, 200.0, 1e-9) && Near(b, 0.0, 1e-9), "at a fall the sill is the high ground: 200 mm over it pass as a free weir, the pool 3 m below holds nothing back");
		Check(Near(AvPxFlow_Weir(0.0, 0.0, 3000.0, 2500.0, 1000.0, 0.0, &a, &b), 0.0, 1e-12) && Near(b, 0.0, 1e-9), "and a pool below that has not reached the high ground passes nothing up");
		Check(AvPxFlow_Weir(0.0, 0.0, 3000.0, 3400.0, 1000.0, 0.0, &a, &b) < 0.0 && Near(b, 400.0, 1e-9), "risen 400 mm over the high ground it passes back up over it");
		Check(Near(AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 2000.0, 0.0, &a, &b), 2.0 * level, 1e-9), "twice the length passes twice as much");

		float const none = std::numeric_limits<float>::quiet_NaN();
		Check(AvPxFlow_Weir(0.0, (double)none, 0.0, 0.0, 1000.0, 0.0, &a, &b) == 0.0 && a == 0.0, "a depth that is no number is no head");
		Check(AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 0.0, 0.0, &a, &b) == 0.0 && AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, -5.0, 0.0, &a, &b) == 0.0, "a sill of no length passes nothing");
	}

	printf("a way in: what a pair passes, and its weir\n");
	{
		// cell 0 the yard, cell 1 under a roof 3 m up with the room's floor level with the yard
		Strip s = Flat(3);
		Cover(&s, 1, -3000.0f, 0.0f);
		Join(&s, 0);
		s.water0[0] = 500.0f;
		s.water1[1] = 100.0f;
		s.flux0[0] = 6.0f;                 // the yard's cell sends 6 mm of depth a step toward +x
		s.flux1[1 * 4 + 1] = 1.0f;         // and the room's cell sends 1 mm back toward -x

		AvPxFlowTotals t;
		Check(Measure(s, &t), "a strip with one way in is measured");
		Check(t.pairs == 1 && t.broken == 0 && t.withHead == 1 && t.running == 1, "one pair joins the sheets, with a head, running");
		// (6 - 1) mm a step over a 1 m2 cell at 60 steps a second: 0.005 m3 x 60
		Check(Near(t.flowIn, 0.3, 1e-6) && Near(t.flowOut, 0.0, 1e-12), "it passes what one sends less what the other sends back: 5 mm a step of a square metre, 60 steps a second = 0.3 m3/s in");
		Check(t.most.size() == 1 && t.most[0].open == 0 && t.most[0].under == 1 && t.most[0].side == 0 && Near(t.most[0].headOpen, 500.0, 1e-6) && Near(t.most[0].headUnder, 100.0, 1e-6),
			"the pair is listed with its two cells, its side and the water over its sill on each side");
		Check(Near(t.weirIn, 1.705 * pow(0.5, 1.5), 1e-6) && t.most[0].weirRead.free && Near(t.most[0].weirRead.arrive, 0.0, 1e-12), "and its weir is the free weir of 500 mm (100 inside is under two thirds of it), with no speed arriving: nothing is behind it");
		Check(t.grounds[0] == 3 && t.grounds[1] == 1 && t.wet[0] == 1 && t.wet[1] == 1 && Near(t.volume[0], 0.5, 1e-6) && Near(t.volume[1], 0.1, 1e-6) && Near(t.deepest[0], 500.0, 1e-6),
			"each sheet's grounds, wet cells, water (0.5 and 0.1 m3) and deepest cell are added up");

		// the other way: the room sends more than the yard
		s.flux0[0] = 0.5f;
		s.flux1[1 * 4 + 1] = 2.5f;
		Check(Measure(s, &t) && Near(t.flowIn, 0.0, 1e-12) && Near(t.flowOut, 0.12, 1e-6), "a pair that sends more back than it gets passes OUT from under the cover: 2 mm a step = 0.12 m3/s");

		// the rain: three open cells of whole share, 0.1 mm a step
		Check(Measure(s, &t, 0.1) && Near(t.rain, 3.0 * 0.1 * 0.001 * 60.0, 1e-9) && t.rainCells == 3 && t.backs == 0, "the rain is each open cell's share times the step's rain: three cells at 0.1 mm a step = 0.018 m3/s, on three cells of real ground");

		std::vector<std::string> const lines = AvPxFlow_Lines(t, 3, 1000.0, 10000.0, -5000.0);
		Check(lines.size() == 4 && lines[0].find("rain 0.02 m3/s on 3 cells of real ground; under cover") != std::string::npos && lines[1].find("0 cells are the backs of ceilings: 0.0 m3 stand on them") != std::string::npos
			&& lines[3].find("pair at 10500 -4500 (x, z; cell 0 0) toward +x") != std::string::npos, "the sentences name the pair by the world's place of its open cell");
	}

	printf("a way in: the speed the upper side's water arrives with\n");
	{
		// cells 0 to 3 along x: open ground all of them; cell 3 also has a ground under cover and cell 2 is its open partner; cell 1 is behind cell 2 (toward -x)
		auto base = []()
		{
			Strip s = Flat(5);
			Cover(&s, 3, -3000.0f, 0.0f);
			Join(&s, 2);
			s.next[1 * 4 + 0] = 2.0f;    // the open cells 1 and 2 are neighbours
			s.next[2 * 4 + 1] = 1.0f;
			s.water0[1] = 500.0f;
			s.water0[2] = 500.0f;
			s.water1[3] = 100.0f;
			return s;
		};

		Strip s = base();
		s.flux0[1 * 4 + 0] = 10.0f;      // the cell behind sends 10 mm a step toward the upper cell, which sends none back
		AvPxFlowTotals t;
		double const energy = 500.0 + 1200.0 * 1200.0 / 19620.0;
		Check(Measure(s, &t) && t.pairs == 1 && Near(t.most[0].weirRead.arrive, 1200.0, 1e-6) && Near(t.most[0].weirRead.energy, energy, 1e-6) && t.most[0].weirRead.free,
			"the pair behind the upper cell sends 10 mm a step over the 500 mm standing there: 10 x 1000 x 60 / 500 = 1200 mm/s arriving, E = 573.4 mm, still the free weir");
		Check(Near(t.weirIn, 1.705 * pow(energy * 0.001, 1.5), 1e-6) && Near(t.most[0].headOpen, 500.0, 1e-6), "and the weir is the free weir of E, not of the 500 mm");

		std::vector<std::string> const lines = AvPxFlow_Lines(t, 5, 1000.0, 0.0, 0.0);
		bool said = false;

		for (std::string const &l : lines)
		{
			said = said || (l.find("its water stands 500 mm over the sill and arrives at 1200 mm/s: 573 mm of height; a free weir of that passes ") != std::string::npos && l.find("(+ in under the cover)") != std::string::npos);
		}

		Check(said, "the pair's line says: its water stands 500 mm over the sill and arrives at 1200 mm/s: 573 mm of height; a free weir of that passes ...");

		// the same with the low side up to 400: over two thirds of E (382), so drowned, and the line says so
		s.water1[3] = 400.0f;
		AvPxFlowTotals d;
		Check(Measure(s, &d) && !d.most[0].weirRead.free && Near(d.weirIn, 1.0 * 0.4 * sqrt(2.0 * 9.81 * (energy - 400.0) * 0.001), 1e-6), "with 400 mm inside it is drowned: 0.4 x sqrt(2g x (E - 0.4))");
		bool drownedSaid = false;

		for (std::string const &l : AvPxFlow_Lines(d, 5, 1000.0, 0.0, 0.0))
		{
			drownedSaid = drownedSaid || l.find("drowned by the 400 mm inside, it passes ") != std::string::npos;
		}

		Check(drownedSaid, "and the line says: drowned by the 400 mm inside, it passes ...");

		// no speed: the pair behind runs away, is not there, or is not a pair
		Strip away = base();
		away.flux0[1 * 4 + 0] = 10.0f;
		away.flux0[2 * 4 + 1] = 20.0f;   // the upper cell sends back more than it gets
		Check(Measure(away, &t) && Near(t.most[0].weirRead.arrive, 0.0, 1e-12) && Near(t.weirIn, 1.705 * pow(0.5, 1.5), 1e-6), "a pair behind that runs away (the upper cell sends back more) gives 0: the still-water weir");
		Strip none = base();
		none.flux0[1 * 4 + 0] = 10.0f;
		none.next[2 * 4 + 1] = -1.0f;
		Check(Measure(none, &t) && Near(t.most[0].weirRead.arrive, 0.0, 1e-12), "no neighbour behind gives 0");
		Strip other = base();
		other.flux0[1 * 4 + 0] = 10.0f;
		other.next[1 * 4 + 0] = 3.0f;    // the neighbour's partner back is another place
		Check(Measure(other, &t) && Near(t.most[0].weirRead.arrive, 0.0, 1e-12), "a neighbour whose partner back is another place gives 0");
		Strip bare = base();
		bare.flux0[1 * 4 + 0] = 10.0f;
		bare.cells[1 * 4] = 0.0f;        // the neighbour has no ground
		Check(Measure(bare, &t) && Near(t.most[0].weirRead.arrive, 0.0, 1e-12), "a neighbour with no ground gives 0");
		Strip dry = base();
		dry.flux0[1 * 4 + 0] = 10.0f;
		dry.water0[1] = 0.0f;
		dry.water0[2] = 0.0f;
		dry.water1[3] = 0.0f;
		Check(Measure(dry, &t) && Near(t.weirIn, 0.0, 1e-12) && Near(t.most.empty() ? 0.0 : t.most[0].weirRead.arrive, 0.0, 1e-12), "no water standing there gives 0 (and with no water over the sill nothing passes)");

		Strip fast = base();
		fast.flux0[1 * 4 + 0] = 1.0e6f;
		Check(Measure(fast, &t) && Near(t.most[0].weirRead.arrive, kAvPxFlowMostArrive, 1e-9) && Near(t.most[0].weirRead.energy, 500.0 + 1.0e8 / 19620.0, 1e-6), "a flow far past the card's ceiling is held to 10,000 mm/s");
		Strip nan = base();
		nan.flux0[1 * 4 + 0] = std::numeric_limits<float>::quiet_NaN();
		Check(Measure(nan, &t) && Near(t.most[0].weirRead.arrive, 0.0, 1e-12), "a flow that is no number is none");

		// the upper side under the cover: cell 4 is behind cell 3 on the second sheet
		Strip under = Flat(5);
		Cover(&under, 3, -3000.0f, 0.0f);
		Cover(&under, 4, -3000.0f, 0.0f);
		Join(&under, 2);
		under.next1[3 * 4 + 0] = (float)(5 + 4);   // the second sheet's cells 3 and 4 are neighbours
		under.next1[4 * 4 + 1] = (float)(5 + 3);
		under.water0[2] = 100.0f;
		under.water1[3] = 800.0f;
		under.water1[4] = 800.0f;
		under.flux1[4 * 4 + 1] = 10.0f;            // cell 4 sends 10 mm a step toward cell 3, the upper cell
		under.water0[2] = 700.0f;       // the open side stands 700 mm over the sill: the low side, over two thirds of E (552), so the weir is drowned, held back by the OPEN ground
		AvPxFlowTotals drowned;
		bool lowSideSaid = false;
		Check(Measure(under, &drowned) && !drowned.most[0].weirRead.free && drowned.most[0].upperUnder, "with 700 mm on the open side and 800 under the cover the upper side is under the cover and the weir is drowned");

		for (std::string const &l : AvPxFlow_Lines(drowned, 5, 1000.0, 0.0, 0.0))
		{
			lowSideSaid = lowSideSaid || l.find("drowned by the 700 mm on the low side, it passes ") != std::string::npos;
		}

		Check(lowSideSaid, "and the line says \"drowned by the 700 mm on the low side\", not inside: the water held back is the open ground's");
		under.water0[2] = 100.0f;
		Check(Measure(under, &t) && t.pairs == 1 && Near(t.most[0].weirRead.arrive, 750.0, 1e-6) && Near(t.weirOut, 1.705 * pow((800.0 + 750.0 * 750.0 / 19620.0) * 0.001, 1.5), 1e-6) && Near(t.weirIn, 0.0, 1e-12),
			"when the water under the cover is the upper side its speed counts the same, from the second sheet's cell behind it: 750 mm/s, the weir out");
	}

	printf("the rain made, the backs of ceilings and what the drain takes\n");
	{
		// cells 0 to 3 open ground; cells 1 and 2 are the backs of ceilings (a share under nothing); 100, 100, 200 and 0 mm of water; the drain leaves 0.9 of it a step
		Strip s = Flat(4);
		s.cells[1 * 4 + 1] = -1.0f;
		s.cells[2 * 4 + 1] = -1.0f;
		s.water0[0] = 100.0f;
		s.water0[1] = 100.0f;
		s.water0[2] = 200.0f;
		AvPxFlowTotals t;
		Check(Measure(s, &t, 0.1, 0.9), "a strip with two backs of ceilings is measured");
		Check(t.rainCells == 2 && Near(t.rain, 2.0 * 0.1 * 0.001 * 60.0, 1e-9), "the rain is made on the two cells of real ground only: 2 x 0.1 mm a step = 0.012 m3/s (a back's share under nothing counts as nothing)");
		Check(t.backs == 2 && Near(t.backVolume, 0.3, 1e-9) && Near(t.volume[0], 0.4, 1e-9), "two cells are the backs of ceilings and 0.3 m3 stand on them, of the 0.4 m3 under the sky (the whole first sheet stays the volume)");
		Check(Near(t.backDrain, 0.3 * 0.1 * 60.0, 1e-9), "the drain takes their water x (1 - 0.9) x the cell's area over the step's seconds: 0.3 m3 x 0.1 x 60 = 1.8 m3/s");

		std::vector<std::string> const lines = AvPxFlow_Lines(t, 4, 1000.0, 0.0, 0.0);
		Check(lines.size() >= 2 && lines[0].find("rain 0.01 m3/s on 2 cells of real ground") != std::string::npos
			&& lines[1] == "AvPx water flow: 2 cells are the backs of ceilings: 0.3 m3 stand on them (of the 0.4 m3 under the sky), and the backs let through 1.800 m3/s", "the sentences say how much rain is made and where, what stands on the backs and what the drain takes");

		// a step that drains nothing, or a number that is none, takes nothing
		Check(Measure(s, &t, 0.1, 1.0) && Near(t.backDrain, 0.0, 1e-12) && t.backs == 2, "a step that keeps all of it (1) drains nothing");
		Check(Measure(s, &t, 0.1, std::numeric_limits<double>::quiet_NaN()) && Near(t.backDrain, 0.0, 1e-12), "a keep that is no number counts as 1: nothing drains");
		Check(Measure(s, &t, 0.1, -0.5) && Near(t.backDrain, 0.0, 1e-12) && Measure(s, &t, 0.1, 1.5) && Near(t.backDrain, 0.0, 1e-12), "and one under 0 or over 1 as well");
		Check(Measure(s, &t, 0.1, 0.0) && Near(t.backDrain, 0.3 * 60.0, 1e-9), "a back that keeps nothing of a step loses all its water a step: 0.3 m3 x 60 = 18 m3/s");

		// numbers that are none
		float const none = std::numeric_limits<float>::quiet_NaN();
		Strip bad = s;
		bad.cells[0 * 4 + 1] = none;     // a share that is no number: neither rain nor a back
		bad.water0[1] = none;            // a back whose water is no number holds nothing
		bad.water0[2] = -30.0f;          // and one under 0 holds nothing
		Check(Measure(bad, &t, 0.1, 0.9) && t.rainCells == 1 && t.backs == 2 && Near(t.backVolume, 0.0, 1e-12) && Near(t.backDrain, 0.0, 1e-12) && !IsNaN(t.backDrain) && !IsNaN(t.backVolume),
			"a share, a depth and a keep that are no numbers count as nothing: no rain cell for the first, a back that holds nothing for the others, never a number that is none");

		// a level with no backs, one sheet alone
		Strip plain = Flat(3);
		plain.water0[1] = 250.0f;
		Check(Measure(plain, &t, 0.1, 0.9) && t.backs == 0 && Near(t.backVolume, 0.0, 1e-12) && Near(t.backDrain, 0.0, 1e-12) && t.rainCells == 3, "a level with no backs of ceilings has none, holds none and drains none");
	}

	printf("numbers that are no map's, no place's, no number\n");
	{
		Strip s = Flat(3);
		Cover(&s, 1, -3000.0f, 0.0f);
		Join(&s, 0);
		AvPxFlowTotals t;

		Check(!MeasureTwo(0, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t), "a map of no cells is refused");
		Check(!MeasureTwo(4, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t), "arrays of another length than the map's are refused");
		Check(!MeasureTwo(3, 1, 0.0, 1.0 / 60.0, 0.0, 1.0, s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t)
			&& !MeasureTwo(3, 1, 1000.0, 0.0, 0.0, 1.0, s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t), "a cell or a step of no size is refused");
		Check(!MeasureTwo(1 << 20, 1 << 20, 1000.0, 1.0 / 60.0, 0.0, 1.0, s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t), "a map past the most cells is refused");

		Strip bad = s;
		bad.next[0] = 1.0e9f;   // a partner far past the two sheets
		Check(Measure(bad, &t) && t.pairs == 0 && t.broken == 1, "a partner that is no place of the map is counted and passed over");
		bad = s;
		bad.next1[1 * 4 + 1] = 2.0f;   // the partner's partner back is another cell
		Check(Measure(bad, &t) && t.pairs == 0 && t.broken == 1, "a pair whose partner back is another place is counted and passed over");
		bad = s;
		bad.cells1[1 * 4] = 0.0f;      // the partner has no ground on the second sheet
		Check(Measure(bad, &t) && t.pairs == 0 && t.broken == 1, "a partner with no ground there is counted and passed over");

		float const none = std::numeric_limits<float>::quiet_NaN();
		bad = s;
		bad.next[0] = none;
		bad.water0[0] = none;
		bad.flux0[0] = none;
		bad.water0[2] = -40.0f;
		Check(Measure(bad, &t) && t.pairs == 0 && t.broken == 0 && t.volume[0] == 0.0 && !IsNaN(t.volume[0]), "a partner, a depth and an outflow that are no numbers, and a depth under 0, count as none");

		// one sheet alone: no second sheet's arrays
		std::vector<float> const empty;
		Strip one = Flat(2);
		one.water0[1] = 250.0f;
		Check(MeasureTwo(2, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, one.cells, empty, one.next, empty, one.water0, one.flux0, empty, empty, &t) && t.pairs == 0 && Near(t.volume[0], 0.25, 1e-6) && t.grounds[1] == 0,
			"a level with one sheet is measured too: its water, and no pairs");
	}

	printf("the list is held to the most, the largest first\n");
	{
		// 40 ways in side by side along x would need a field; a strip of yard and room cells in turn does it: cell 2k the yard, 2k + 1 the room
		int const ways = 20;
		Strip s = Flat(ways * 2);

		for (int k = 0; k < ways; k++)
		{
			Cover(&s, 2 * k + 1, -3000.0f, 0.0f);
			Join(&s, 2 * k);
			s.water0[(size_t)(2 * k)] = 10.0f * (float)(k + 1);   // deeper toward the end
		}

		AvPxFlowTotals t;
		Check(Measure(s, &t) && t.pairs == ways && (int)t.most.size() == kAvPxFlowMostTold, "twenty ways in are all counted and twelve are listed");
		Check(t.most[0].open == 2 * (ways - 1) && t.most[1].open == 2 * (ways - 2) && t.most[0].weir > t.most[1].weir, "the ones whose weir is the largest first");
		Check((int)AvPxFlow_Lines(t, ways * 2, 1000.0, 0.0, 0.0).size() == 3 + kAvPxFlowMostTold, "and the sentences are three for the whole (the totals, the backs of ceilings, the pairs) and one for each listed");
	}

	printf("the water at one place\n");
	{
		Strip s = Flat(3);
		Cover(&s, 1, -3000.0f, 0.0f);
		s.water1[1] = 50.0f;
		s.flux1[1 * 4] = 2.0f;   // 2 mm a step toward +x: 2 / 50 of a metre a step = 0.04 x 60 = 2400 mm/s
		std::vector<std::string> const lines = PlaceLinesTwo(1, 0, 3, 1, 1000.0, 1.0 / 60.0, s.cells, s.cells1, s.water0, s.flux0, s.water1, s.flux1);
		Check(lines.size() == 3, "a place in a strip has its own cell and the two beside it along x (the cells off the map are left out)");
		Check(!lines.empty() && lines[0].find("under the sky ground y -3000") != std::string::npos && lines[0].find("under cover ground y 0, water 50.0 mm, sent +x 2.000") != std::string::npos
			&& lines[0].find("2400 mm/s") != std::string::npos, "its own cell is said on both sheets, with what it sent and the speed that is (the net outflow over the depth)");
		Check(PlaceLinesTwo(1, 0, 4, 1, 1000.0, 1.0 / 60.0, s.cells, s.cells1, s.water0, s.flux0, s.water1, s.flux1).empty(), "arrays of another length than the map's: nothing is said");
	}

	printf("the water at one place, as numbers (hudson's waterwatch=)\n");
	{
		// a map 3 cells across and 2 along, cells of 1000 mm, its corner at (-1000, 2000). Two sheets: the first has a ground in every cell, the second only in
		// cell (1, 1); cell (2, 1) holds 4000 mm on the second sheet, where it has no ground
		AvPxFlowSheets s;
		size_t const count = 6;
		s.cells.assign(2, std::vector<float>(count * 4u, 0.0f));
		s.water.assign(2, std::vector<float>(count, 0.0f));

		for (size_t c = 0; c < count; c++)
		{
			s.cells[0][c * 4u] = 1.0f;
		}

		s.cells[1][(1 * 3 + 1) * 4u] = 1.0f;
		s.water[0][1 * 3 + 1] = 120.0f;
		s.water[1][1 * 3 + 1] = 950.5f;
		s.water[1][1 * 3 + 2] = 4000.0f;
		AvPxFlowWaterAt found;
		Check(AvPxFlow_WaterAt(500.0, 3999.0, -1000.0, 2000.0, 1000.0, 3, 2, s, &found) && found.cellX == 1 && found.cellZ == 1 && found.grounds == 2 && found.sheetOf[0] == 0
			&& found.mm[0] == 120.0 && found.sheetOf[1] == 1 && found.mm[1] == 950.5 && found.deepest == 950.5,
			"a place lies in the cell its distance from the map's corner over a cell's size gives; each sheet with a ground there gives its water, and the deepest is the most");
		Check(AvPxFlow_WaterAt(1500.0, 3500.0, -1000.0, 2000.0, 1000.0, 3, 2, s, &found) && found.cellX == 2 && found.cellZ == 1 && found.grounds == 1 && found.deepest == 0.0,
			"water on a sheet with no ground in the cell is no part of it");
		Check(!AvPxFlow_WaterAt(-1001.0, 2500.0, -1000.0, 2000.0, 1000.0, 3, 2, s, &found) && found.cellX == -1 && !AvPxFlow_WaterAt(500.0, 1999.0, -1000.0, 2000.0, 1000.0, 3, 2, s, &found)
			&& !AvPxFlow_WaterAt(2000.0, 2500.0, -1000.0, 2000.0, 1000.0, 3, 2, s, &found) && !AvPxFlow_WaterAt(500.0, 4000.0, -1000.0, 2000.0, 1000.0, 3, 2, s, &found),
			"a place before the map's corner, or at or past its far sides, is not found");
		Check(!AvPxFlow_WaterAt(500.0, 2500.0, -1000.0, 2000.0, 1000.0, 4, 2, s, &found) && !AvPxFlow_WaterAt(500.0, 2500.0, -1000.0, 2000.0, 0.0, 3, 2, s, &found)
			&& !AvPxFlow_WaterAt(std::numeric_limits<double>::quiet_NaN(), 2500.0, -1000.0, 2000.0, 1000.0, 3, 2, s, &found),
			"lists that are not the map's size, a cell of no size, or a place that is no number: nothing is found");
		AvPxFlowSheets none = s;
		none.cells[1][(1 * 3 + 1) * 4u + 2u] = std::numeric_limits<float>::quiet_NaN();
		none.water[0][1 * 3 + 1] = std::numeric_limits<float>::quiet_NaN();
		Check(AvPxFlow_WaterAt(500.0, 3500.0, -1000.0, 2000.0, 1000.0, 3, 2, none, &found) && found.grounds == 1 && found.mm[0] == 0.0 && found.deepest == 0.0,
			"a cell one of whose numbers is no number has no ground, and water that is no number is none");
	}

	printf("what the drawing reads at one place\n");
	{
		// three cells along x: the middle one's second-sheet texel is a ghost (third number 0.5) carrying 295 mm
		std::vector<float> read0(3 * 4, 0.0f), read1(3 * 4, 0.0f);
		read0[1 * 4] = 295.0f;
		read0[1 * 4 + 1] = 1.0f;
		read1[1 * 4] = 295.0f;
		read1[1 * 4 + 1] = 1.0f;
		read1[1 * 4 + 2] = 0.5f;
		read1[0 * 4] = 232.0f;
		std::vector<std::string> const lines = ReadLinesTwo(1, 0, 3, 1, read0, read1);
		Check(lines.size() == 3 && lines[0].find("under cover water 295.0 mm, a pool may stand 1.00, third number 0.50 (A GHOST)") != std::string::npos
			&& lines[0].find("under the sky water 295.0 mm") != std::string::npos && lines[2].find("under cover water 232.0 mm") != std::string::npos && lines[2].find("GHOST") == std::string::npos,
			"each cell's water, second number and third number are said for both sheets, and a third number of a half is named a ghost");
		Check(ReadLinesTwo(1, 0, 4, 1, read0, read1).empty() && ReadLinesTwo(1, 0, 0, 1, read0, read1).empty(), "arrays of another length than the map's, or no map: nothing is said");
		std::vector<float> const empty;
		Check(ReadLinesTwo(1, 0, 3, 1, read0, empty).size() == 3 && ReadLinesTwo(1, 0, 3, 1, read0, empty)[0].find("under cover") == std::string::npos, "with one sheet only the first is said");
	}

	printf("more sheets than two: a sheet a floor\n");
	{
		// three cells along x, three sheets: cell 0's ground under the sky on the first sheet (y 0), cell 1's under cover on the second (y 500), cell 2's under
		// the sky on the THIRD (y 1000); 100 mm on each. The cover's cell is a pair with each of the two
		AvPxFlowSheets s;
		size_t const count = 3;

		s.cells.assign(3, std::vector<float>(count * 4u, 0.0f));
		s.next.assign(3, std::vector<float>(count * 4u, -1.0f));
		s.water.assign(3, std::vector<float>(count, 0.0f));
		s.flux.assign(3, std::vector<float>(count * 4u, 0.0f));
		s.cells[0][0 * 4 + 0] = 1.0f; s.cells[0][0 * 4 + 1] = 1.0f; s.cells[0][0 * 4 + 3] = 0.0f;
		s.cells[1][1 * 4 + 0] = 1.0f; s.cells[1][1 * 4 + 1] = 0.0f; s.cells[1][1 * 4 + 3] = 500.0f;
		s.cells[2][2 * 4 + 0] = 1.0f; s.cells[2][2 * 4 + 1] = 1.0f; s.cells[2][2 * 4 + 3] = 1000.0f;
		s.water[0][0] = s.water[1][1] = s.water[2][2] = 100.0f;
		s.next[0][0 * 4 + 0] = 4.0f;   // the first sheet's cell 0 toward +x: place 4, the second sheet's cell 1
		s.next[1][1 * 4 + 1] = 0.0f;   // and back
		s.next[1][1 * 4 + 0] = 8.0f;   // the second sheet's cell 1 toward +x: place 8, the third sheet's cell 2
		s.next[2][2 * 4 + 1] = 4.0f;   // and back
		s.flux[0][0 * 4 + 0] = 6.0f;   // 6 mm a step in under the cover from the first sheet

		AvPxFlowTotals t3;
		bool const measured = AvPxFlow_Measure(3, 1, 1000.0, 1.0 / 60.0, 2.0, 1.0, s, &t3);

		Check(measured && t3.grounds[0] == 2 && t3.grounds[1] == 1 && Near(t3.volume[0], 0.2, 1e-9) && Near(t3.volume[1], 0.1, 1e-9) && t3.rainCells == 2,
			"the ground under the sky is told by the cell's share, not by its sheet: two of them on the first and the third sheet (0.2 m3, rain on 2 cells), one under cover (0.1 m3)");
		Check(t3.pairs == 2 && t3.broken == 0 && t3.most.size() == 2 && ((t3.most[0].openSheet == 0 && t3.most[1].openSheet == 2) || (t3.most[0].openSheet == 2 && t3.most[1].openSheet == 0))
			&& t3.most[0].underSheet == 1 && t3.most[1].underSheet == 1 && t3.most[0].under == 1, "a ground under cover is a pair with a ground under the sky on either sheet: 2 pairs, each with the sheet of its open end");
		Check(Near(t3.flowIn, 6.0 * 0.001 * 60.0, 1e-9) && t3.flowOut == 0.0, "what passes in under the cover is added from the flux as ever: 6 mm a step over a square metre is 0.36 m3/s");

		std::vector<std::string> const place = AvPxFlow_PlaceLines(1, 0, 3, 1, 1000.0, 1.0 / 60.0, s);

		Check(place.size() == 3 && place[0].find("under cover (sheet 1) ground y 500, water 100.0 mm") != std::string::npos && place[1].find("under the sky (sheet 2) ground y 1000") != std::string::npos
			&& place[2].find("under the sky (sheet 0) ground y 0") != std::string::npos, "a place's lines say each ground by its kind and, with more than two sheets, by its sheet");

		AvPxFlowSheets bare = s;
		bare.cells[1][1 * 4 + 0] = 0.0f;

		Check(AvPxFlow_PlaceLines(1, 0, 3, 1, 1000.0, 1.0 / 60.0, bare)[0].find("no ground on any sheet") != std::string::npos, "and a cell with no ground on any of them says so");

		std::vector<std::vector<float> > reads(3, std::vector<float>(count * 4u, 0.0f));
		reads[2][1 * 4] = 77.0f;
		reads[1][1 * 4 + 2] = 0.5f;

		std::vector<std::string> const read = AvPxFlow_ReadLines(1, 0, 3, 1, reads);

		Check(read.size() == 3 && read[0].find("sheet 0 water 0.0 mm") != std::string::npos && read[0].find("sheet 1 water 0.0 mm, a pool may stand 0.00, third number 0.50 (A GHOST)") != std::string::npos
			&& read[0].find("sheet 2 water 77.0 mm") != std::string::npos, "what the drawing reads is said a sheet at a time by its number, with more than two");

		AvPxFlowSheets nine = s, uneven = s, shortWater = s;
		nine.cells.assign(9, s.cells[0]); nine.next.assign(9, s.next[0]); nine.water.assign(9, s.water[0]); nine.flux.assign(9, s.flux[0]);
		uneven.next.pop_back();
		shortWater.water[2].pop_back();

		AvPxFlowTotals refused;

		Check(!AvPxFlow_Measure(3, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, nine, &refused) && !AvPxFlow_Measure(3, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, uneven, &refused)
			&& !AvPxFlow_Measure(3, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, shortWater, &refused) && !AvPxFlow_Measure(3, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, AvPxFlowSheets(), &refused)
			&& AvPxFlow_PlaceLines(1, 0, 3, 1, 1000.0, 1.0 / 60.0, shortWater).empty() && AvPxFlow_ReadLines(1, 0, 3, 1, std::vector<std::vector<float> >(9, reads[0])).empty(),
			"nine sheets, a table for fewer sheets than the cells, a list a number short, or no sheets at all: nothing is measured and nothing said");
	}

	printf("deep water that does not lie flat\n");
	{
		// five cells along x on one flat floor (y 0), each a pair with the next; a pool 2 m deep with a zigzag on it: 2000, 2300, 2000, 2050, 400 mm
		AvPxFlowSheets s;

		s.cells.assign(1, std::vector<float>(5 * 4, 0.0f));
		s.next.assign(1, std::vector<float>(5 * 4, -1.0f));
		s.water.assign(1, { 2000.0f, 2300.0f, 2000.0f, 2050.0f, 400.0f });
		s.flux.assign(1, std::vector<float>(5 * 4, 0.0f));

		for (size_t c = 0; c < 5; c++)
		{
			s.cells[0][c * 4] = 1.0f;
			s.cells[0][c * 4 + 1] = 1.0f;
			s.next[0][c * 4 + 0] = c + 1 < 5 ? (float)(c + 1) : -1.0f;
			s.next[0][c * 4 + 1] = c > 0 ? (float)(c - 1) : -1.0f;
		}

		AvPxFlowTotals pool;

		Check(AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s, &pool) && pool.poolPairs == 3 && pool.roughPairs == 2 && Near(pool.roughMost, 300.0, 1e-6),
			"a pool 2 m deep with a zigzag on it: three pairs are deep on both sides (the last cell holds 400 mm: its pair is not), two of them over 100 mm apart, the most 300 mm");

		bool said = false;

		for (std::string const &line : AvPxFlow_Lines(pool, 5, 1000.0, 0.0, 0.0))
		{
			said = said || line.find("deep water: 3 pairs of cells stand in one water, both 500 mm deep or more; 2 of them with their surfaces more than 100 mm apart, the most 300 mm") != std::string::npos;
		}

		Check(said && pool.roughFast == 0, "and the lines say it in one line; with no flow through them none is told as a torrent");
		// WHY EACH STANDS APART, by the step's own cases. The first pair (cells 0 and 1) has no cell behind it: not in line. The second (cells 1 and 2) has a
		// wet pair before it and one after it, runs slow, and its drop of 300 mm excuses it: nothing in line runs against it
		Check(pool.roughNotInLine == 1 && pool.roughExcused == 1 && pool.roughWeighted == 0 && pool.roughFast + pool.roughNotInLine + pool.roughExcused + pool.roughWeighted == pool.roughPairs,
			"of the two rough pairs, the one at the pool's end is not in line and the one inside is in line, slow and excused by its drop; every rough pair is under one case");

		// the same pool with the water running as a zigzag's does: toward cell 1 from cell 0, back toward cell 1 from cell 2, on from cell 2 to cell 3. The pair
		// of cells 1 and 2 runs against both pairs in line: weighted, and it stands apart all the same
		AvPxFlowSheets tooth = s;
		AvPxFlowTotals toothed;

		tooth.flux[0][0 * 4 + 0] = 5.0f;
		tooth.flux[0][2 * 4 + 1] = 5.0f;
		tooth.flux[0][2 * 4 + 0] = 5.0f;

		bool saidWhy = false;
		bool const measuredTooth = AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, tooth, &toothed);

		for (std::string const &line : AvPxFlow_Lines(toothed, 5, 1000.0, 0.0, 0.0))
		{
			saidWhy = saidWhy || line.find("0 of those run faster than half their own wave's speed (a torrent, not a pool); of the rest, 1 are not in line (the pair before or after is an end, a fall or dry: the step lays no weighting there), "
				"0 are in line and slow but excused by their own drop (they do not run against both pairs in line), 1 are weighted and stand apart all the same") != std::string::npos;
		}

		Check(measuredTooth && toothed.roughPairs == 2 && toothed.roughNotInLine == 1 && toothed.roughExcused == 0 && toothed.roughWeighted == 1 && saidWhy,
			"a pair running against both the pair before it and the pair after it is a zigzag's tooth: weighted, and told so; the line says the four counts");

		// against ONE pair in line only (a crest pouring two ways): excused, as the step excuses it
		AvPxFlowSheets crest = s;
		AvPxFlowTotals crested;

		crest.flux[0][0 * 4 + 0] = 5.0f;
		crest.flux[0][2 * 4 + 1] = 5.0f;
		crest.flux[0][3 * 4 + 1] = 5.0f;   // (the pair after it runs the same way as it does)

		Check(AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, crest, &crested) && crested.roughExcused == 1 && crested.roughWeighted == 0,
			"a pair running against one pair in line and with the other is no tooth: excused by its drop");

		// a dry cell in line: cell 3 emptied, so the pair of cells 1 and 2 has no wet pair after it
		AvPxFlowSheets dry = s;
		AvPxFlowTotals dried;

		dry.water[0][3] = 0.0f;

		Check(AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, dry, &dried) && dried.roughNotInLine == 2 && dried.roughExcused == 0,
			"with a dry cell after it in line the same pair is not in line: no weighting is laid there");

		// A TORRENT, NOT A POOL: the first pair (2000 and 2300 mm: 2300 mm stand at it, a wave runs 4750 mm/s on that) passing 100 mm a step is 2609 mm/s, over
		// half its wave's speed; passing 80 mm a step, 2087 mm/s, it is not
		AvPxFlowSheets fast = s, slow = s;
		AvPxFlowTotals torrent, stream;

		fast.flux[0][0 * 4 + 0] = 100.0f;
		slow.flux[0][0 * 4 + 0] = 80.0f;

		bool saidFast = false;
		bool const measuredFast = AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, fast, &torrent) && AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, slow, &stream);

		for (std::string const &line : AvPxFlow_Lines(torrent, 5, 1000.0, 0.0, 0.0))
		{
			saidFast = saidFast || line.find("the most 300 mm (a pool lies flat: these do not); 1 of those run faster than half their own wave's speed (a torrent, not a pool)") != std::string::npos;
		}

		Check(measuredFast && torrent.roughPairs == 2 && torrent.roughFast == 1 && torrent.roughNotInLine == 0 && torrent.roughExcused == 1 && stream.roughFast == 0 && stream.roughNotInLine == 1 && saidFast,
			"a rough pair whose water runs over half its wave's speed (2609 mm/s on 2.3 m) is told as a torrent, and at 2087 mm/s is not: 1 of the 2, and the line says so");

		// the same water lying flat: counted, none rough
		s.water[0] = { 2000.0f, 2000.0f, 2000.0f, 2000.0f, 2000.0f };

		Check(AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s, &pool) && pool.poolPairs == 4 && pool.roughPairs == 0 && pool.roughMost == 0.0, "the same pool lying flat: four deep pairs, none apart");

		// a fall between two pools is not a rough pool: cell 2's floor 5 m lower, each pool 1 m deep: the lower one's surface is 4 m under the upper floor
		s.water[0] = { 1000.0f, 1000.0f, 1000.0f, 1000.0f, 1000.0f };
		s.cells[0][2 * 4 + 3] = s.cells[0][3 * 4 + 3] = s.cells[0][4 * 4 + 3] = 5000.0f;

		Check(AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s, &pool) && pool.poolPairs == 3 && pool.roughPairs == 0,
			"two pools a fall apart are two waters: the pair across the fall is not counted, however far its surfaces are apart");

		// the lower pool risen over the upper floor is one water again, and its step is counted
		s.water[0] = { 1000.0f, 1000.0f, 5600.0f, 5600.0f, 5600.0f };

		Check(AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s, &pool) && pool.poolPairs == 4 && pool.roughPairs == 1 && Near(pool.roughMost, 400.0, 1e-6),
			"with the lower pool risen 600 mm over the upper floor the pair across the step stands in one water: counted, and its 400 mm apart is told");

		AvPxFlowTotals shallow;
		s.water[0] = { 100.0f, 400.0f, 100.0f, 400.0f, 100.0f };
		s.cells[0][2 * 4 + 3] = s.cells[0][3 * 4 + 3] = s.cells[0][4 * 4 + 3] = 0.0f;

		bool quiet = AvPxFlow_Measure(5, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s, &shallow) && shallow.poolPairs == 0;

		for (std::string const &line : AvPxFlow_Lines(shallow, 5, 1000.0, 0.0, 0.0))
		{
			quiet = quiet && line.find("deep water") == std::string::npos;
		}

		Check(quiet, "shallow water, however uneven, is not counted, and no line is said of it");
	}

	printf("the falls of their own\n");
	{
		// two cells on one sheet: cell 0 high (y 0), cell 1 its foot 3 m lower (y 3000). Cell 0's side toward +x is a fall of its own onto place 1: written -3
		AvPxFlowSheets s;

		s.cells.assign(1, { 1.0f, 1.0f, 10000.0f, 0.0f, 1.0f, 1.0f, 10000.0f, 3000.0f });
		s.next.assign(1, std::vector<float>(8, -1.0f));
		s.water.assign(1, { 50.0f, 100.0f });
		s.flux.assign(1, std::vector<float>(8, 0.0f));
		s.next[0][0] = -3.0f;
		s.flux[0][0] = 5.0f;   // 5 mm a step down the fall

		AvPxFlowTotals free, drowned, broken;
		bool const measured = AvPxFlow_Measure(2, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s, &free);

		Check(measured && free.ownFalls == 1 && free.ownFallsDrowned == 0 && free.ownFallsHeldBack == 0.0 && Near(free.ownFallsPass, 5.0 * 0.001 * 60.0, 1e-9) && free.broken == 0 && free.pairs == 0,
			"a side written -(place + 2) is counted as a fall of its own and what it passes is added (0.3 m3/s); its foot stands 2.9 m under the high floor: not drowned");

		std::vector<std::string> const lines = AvPxFlow_Lines(free, 2, 1000.0, 0.0, 0.0);
		bool said = false;

		for (std::string const &line : lines)
		{
			said = said || line.find("AvPx water flow: 1 falls of their own") != std::string::npos;
		}

		Check(said, "and the lines say so, in one line of their own");

		s.water[0][1] = 3500.0f;   // the pool at the foot stands 500 mm over the high floor: a pair there would be passing water back up

		Check(AvPxFlow_Measure(2, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s, &drowned) && drowned.ownFalls == 1 && drowned.ownFallsDrowned == 1 && Near(drowned.ownFallsHeldBack, 0.5, 1e-9),
			"with the foot's water 500 mm over the high floor the fall is counted drowned, and the water a fall of its own cannot give back is told: 0.5 m3 over that square metre");

		s.next[0][0] = -4.0f;        // a fall onto place 2: off this map of two places
		s.next[0][4 + 1] = -2.0f;    // and one from cell 1 onto place 0 ... whose ground is taken away
		s.cells[0][0] = 0.0f;

		Check(AvPxFlow_Measure(2, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, s, &broken) && broken.ownFalls == 0 && broken.broken == 1,
			"a fall onto a place with no ground is counted broken, not as a fall; one written from a cell with no ground of its own is not read at all");

		AvPxFlowTotals none;
		AvPxFlowSheets flat;
		flat.cells.assign(1, { 1.0f, 1.0f, 10000.0f, 0.0f, 1.0f, 1.0f, 10000.0f, 0.0f });
		flat.next.assign(1, { 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 0.0f, -1.0f, -1.0f });
		flat.water.assign(1, { 50.0f, 100.0f });
		flat.flux.assign(1, std::vector<float>(8, 0.0f));

		bool quiet = AvPxFlow_Measure(2, 1, 1000.0, 1.0 / 60.0, 0.0, 1.0, flat, &none) && none.ownFalls == 0;

		for (std::string const &line : AvPxFlow_Lines(none, 2, 1000.0, 0.0, 0.0))
		{
			quiet = quiet && line.find("falls of their own") == std::string::npos;
		}

		Check(quiet, "a map with no fall of its own says nothing of them: the lines are the ones they always were");
	}

	printf("the water body at the probe and its budget\n");
	{
		double const perStep = 1.0 * 0.001 / 0.0167;   // a cell of 1 m x 1 m: m3/s for 1 mm of depth a step

		// a pool of 3 places on sheet 2 (water 100 mm over a ground at y 0), fed through ONE pair from sheet 0 (a dry ground that sends 3 mm a step in)
		auto pool = [&](float share) {
			BodyScene b = BodyMake(6, 3);

			for (int x = 0; x < 3; x++)
			{
				BodyCell(&b, 2, x, 0.0f, 100.0f, share);
			}

			BodyPair(&b, 2, 0, 0, 2, 1);
			BodyPair(&b, 2, 1, 0, 2, 2);
			BodyCell(&b, 0, 4, -1500.0f, 0.0f, 1.0f);   // the way in: a dry ground on the first sheet, the pair to the pool's first place
			BodyPair(&b, 0, 4, 0, 2, 0);
			BodySends(&b, 0, 4, 0, 3.0f);
			return b;
		};

		std::string const inThree = AvPxFlow_Number(3.0 * perStep, 3);
		BodyScene fed = pool(0.0f);
		std::vector<std::string> const body = BodyAsk(fed, 1);

		Check(Says(body, "the water body at the probe through sheet 2 (cell 1 0): 3 places (cells a sheet 0 / 0 / 3), 0.3 m3, the deepest 100 mm; rain on it 0.000 m3/s on 0 places with a share; in through its edge " + inThree
			+ " m3/s and out 0.000 m3/s over 1 pairs; falls of their own in 0.000 and out 0.000 m3/s; net in " + inThree + " m3/s; doors are not counted") && body[0].find("lips") == std::string::npos,
			"a pool of 3 places on sheet 2 fed through one pair from sheet 0: its size, in = that pair's net, out 0, rain 0 on 0 places, no word of lips (the body has no place on the first sheet), "
			"and the doors' word all the same (a door's fall lands on the floor under its face, on whichever sheet that floor lies)");

		BodyScene shared03 = pool(0.0f);
		BodyCell(&shared03, 2, 0, 0.0f, 100.0f, 0.3f);
		std::vector<std::string> const withShare = BodyAsk(shared03, 1, 2.0);

		Check(Says(withShare, "rain on it " + AvPxFlow_Number(0.3 * 2.0 * perStep, 3) + " m3/s on 1 places with a share"), "one place given a share of 0.3 is counted, and its rain is 0.3 x the rain a step x the cell's area");

		BodyScene minusZero = pool(0.0f);
		BodyCell(&minusZero, 2, 0, 0.0f, 100.0f, -0.0f);
		std::vector<std::string> const withMinusZero = BodyAsk(minusZero, 1, 2.0);

		Check(Says(withMinusZero, "rain on it 0.000 m3/s on 1 places with a share"), "a share of -0.0 is counted as a share (by its bits) and rains nothing");

		// a fall of its own landing in the body (in), and one leaving it (out)
		BodyScene falls = pool(0.0f);

		BodyCell(&falls, 0, 5, -3000.0f, 0.0f, 1.0f);
		BodyFall(&falls, 0, 5, 2, 2, 2);        // from outside, onto the pool's third place: its send of 2 mm is IN
		BodySends(&falls, 0, 5, 2, 2.0f);
		BodyFall(&falls, 2, 0, 3, 0, 3);        // from the pool's first place onto a foot outside: its send of 1 mm is OUT
		BodyCell(&falls, 0, 3, 3000.0f, 0.0f, 1.0f);
		BodySends(&falls, 2, 0, 3, 1.0f);

		std::vector<std::string> const withFalls = BodyAsk(falls, 1);

		Check(Says(withFalls, "falls of their own in " + AvPxFlow_Number(2.0 * perStep, 3) + " and out " + AvPxFlow_Number(1.0 * perStep, 3) + " m3/s; net in " + AvPxFlow_Number(3.0 * perStep + 2.0 * perStep - 1.0 * perStep, 3) + " m3/s"),
			"a fall of its own landing in the body is IN by its send and one leaving it OUT; the net adds the edge and the falls");

		// a pair NOT in one water at the edge: a step up, both wet: the body stops there and the pair counts in the edge
		BodyScene step = BodyMake(6, 1);

		for (int x = 0; x < 3; x++)
		{
			BodyCell(&step, 0, x, 0.0f, 100.0f, 1.0f);
		}

		BodyCell(&step, 0, 3, -500.0f, 100.0f, 1.0f);   // 500 mm higher, 100 mm of water: its surface is under the pool's ground
		BodyPair(&step, 0, 0, 0, 0, 1);
		BodyPair(&step, 0, 1, 0, 0, 2);
		BodyPair(&step, 0, 2, 0, 0, 3);
		BodySends(&step, 0, 3, 1, 4.0f);   // the high cell sends 4 mm toward the pool (toward -x)

		std::vector<std::string> const stepped = BodyAsk(step, 0);

		Check(Says(stepped, "3 places (cells a sheet 3)") && Says(stepped, "in through its edge " + AvPxFlow_Number(4.0 * perStep, 3) + " m3/s and out 0.000 m3/s over 1 pairs"),
			"a step up with both ends wet is no one water: the body stops there, and the pair counts in the edge");

		BodyCell(&step, 0, 3, 0.0f, 100.0f, 1.0f);   // the same neighbour level with the pool: one water
		std::vector<std::string> const level = BodyAsk(step, 0);

		Check(Says(level, "4 places (cells a sheet 4)"), "the same neighbour on the pool's own level is one water: the body takes it in");

		// a body spanning two sheets through a way in, said once from two seeds
		BodyScene both = BodyMake(4, 3);

		BodyCell(&both, 0, 1, 0.0f, 50.0f, 1.0f);
		BodyCell(&both, 2, 1, 0.0f, 100.0f, 0.0f);
		BodyCell(&both, 2, 2, 0.0f, 100.0f, 0.0f);
		BodyPair(&both, 0, 1, 1, 2, 2);
		BodyPair(&both, 2, 1, 0, 2, 2);

		std::vector<std::string> const twoSeeds = BodyAsk(both, 1);

		Check(Says(twoSeeds, "through sheets 0 and 2 (cell 1 0): 3 places (cells a sheet 1 / 0 / 2)") && Says(twoSeeds, "lips and doors are not counted"), "a body that spans two sheets through a way in is said once, from both seeds, with the sentence of what is not counted when it reaches the first sheet");

		// a dry probe cell: no line; lists that are not the map's: none
		BodyScene dry = BodyMake(4, 2);

		BodyCell(&dry, 0, 1, 0.0f, 0.4f, 1.0f);
		Check(BodyAsk(dry, 1).empty() && BodyAsk(dry, 3).empty(), "a probe cell with no wet ground (under a millimetre, or none) has no line");

		BodyScene broken = pool(0.0f);

		broken.s.next[1].pop_back();
		Check(BodyAsk(broken, 1).empty() && AvPxFlow_BodyLines(7, 0, 6, 1, 1000.0, 0.0167, 0.0, fed.s).empty() && AvPxFlow_BodyLines(1, 0, 6, 1, 0.0, 0.0167, 0.0, fed.s).empty(), "a list of another length, a probe off the map or a cell that is no size: no line");

		// WHERE IT PASSES: two pools over one probe cell (sheet 0 at y 0, sheet 1 at y 2000, one under the other) with two known openings between them, and a third way into the lower one
		// from a dry ground that is in neither. By hand, m3/s = mm a step x perStep: the pair (sheet 0 cell 2, sheet 1 cell 3) passes 7 less 2 back = 5 down; the pair (sheet 0 cell 0,
		// sheet 1 cell 0) passes 1 up; the dry ground (sheet 0 cell 5) sends 9 into the lower pool
		BodyScene two = BodyMake(7, 2);

		for (int x = 0; x < 3; x++)
		{
			BodyCell(&two, 0, x, 0.0f, 100.0f, 1.0f);
		}

		for (int x = 0; x < 5; x++)
		{
			BodyCell(&two, 1, x, 2000.0f, 300.0f, 0.0f);
		}

		BodyPair(&two, 0, 0, 0, 0, 1);
		BodyPair(&two, 0, 1, 0, 0, 2);
		BodyPair(&two, 1, 0, 0, 1, 1);
		BodyPair(&two, 1, 1, 0, 1, 2);
		BodyPair(&two, 1, 2, 0, 1, 3);
		BodyPair(&two, 1, 3, 0, 1, 4);
		BodyPair(&two, 0, 2, 2, 1, 3);
		BodySends(&two, 0, 2, 2, 7.0f);
		BodySends(&two, 1, 3, 3, 2.0f);
		BodyPair(&two, 0, 0, 2, 1, 0);
		BodySends(&two, 1, 0, 3, 1.0f);
		BodyCell(&two, 0, 5, -500.0f, 0.0f, 1.0f);
		BodyPair(&two, 0, 5, 1, 1, 4);
		BodySends(&two, 0, 5, 1, 9.0f);

		auto waysOf = [](BodyScene const &b, int px) {
			std::vector<std::string> ways;

			AvPxFlow_BodyLines(px, 0, b.cellsX, 1, 1000.0, 0.0167, 0.0, b.s, &ways);
			return ways;
		};

		std::string const down = "AvPx water flow:   " + AvPxFlow_Number(5.0 * perStep, 3) + " m3/s from cell 2 0 sheet 0 (ground y 0, 100 mm) to cell 3 0 sheet 1 (ground y 2000, 300 mm)";
		std::string const up = "AvPx water flow:   " + AvPxFlow_Number(1.0 * perStep, 3) + " m3/s from cell 0 0 sheet 1 (ground y 2000, 300 mm) to cell 0 0 sheet 0 (ground y 0, 100 mm)";
		std::string const third = "AvPx water flow:   " + AvPxFlow_Number(9.0 * perStep, 3) + " m3/s from cell 5 0 sheet 0 (ground y -500, 0 mm) to cell 4 0 sheet 1 (ground y 2000, 300 mm)";
		std::vector<std::string> const known = {
			"AvPx water flow: the ways into the body through sheet 0, the largest first, 1 of 1:", up,
			"AvPx water flow: the ways joining the body through sheet 0 and the one through sheet 1: in all " + AvPxFlow_Number(5.0 * perStep, 3) + " m3/s to the second and " + AvPxFlow_Number(1.0 * perStep, 3)
				+ " m3/s to the first; the largest first, 2 of 2:", down, up,
			"AvPx water flow: the ways into the body through sheet 1, the largest first, 2 of 2:", third, down };

		Check(waysOf(two, 1) == known, "two pools with two known openings: each is named with both cells, sheets, grounds and its flow, their sums each way, and the third way in is the lower pool's alone");

		// a fall of its own joining them: named as one
		BodyFall(&two, 0, 1, 3, 1, 1);
		BodySends(&two, 0, 1, 3, 20.0f);

		std::vector<std::string> const fallen = waysOf(two, 1);

		Check(fallen.size() == 10 && fallen[3] == "AvPx water flow:   " + AvPxFlow_Number(20.0 * perStep, 3) + " m3/s from cell 1 0 sheet 0 (ground y 0, 100 mm) to cell 1 0 sheet 1 (ground y 2000, 300 mm), a fall of its own",
			"a fall of its own from one pool into the other joins them too, and is said to be one");

		// more ways than the list names: the largest eight, and how many there are
		BodyScene many = BodyMake(20, 2);

		for (int x = 0; x < 10; x++)
		{
			BodyCell(&many, 1, x, 0.0f, 100.0f, 0.0f);
			BodyCell(&many, 0, x, -1500.0f, 0.0f, 1.0f);
			BodyPair(&many, 0, x, 2, 1, x);
			BodySends(&many, 0, x, 2, (float)(x + 1));

			if (x > 0)
			{
				BodyPair(&many, 1, x - 1, 0, 1, x);
			}
		}

		std::vector<std::string> const eight = waysOf(many, 0);

		Check(eight.size() == 9 && eight[0] == "AvPx water flow: the ways into the body through sheet 1, the largest first, 8 of 10:" && eight[1].find("from cell 9 0 sheet 0") != std::string::npos
			&& eight[8].find("from cell 2 0 sheet 0") != std::string::npos, "of ten ways in the largest eight are named, the largest first, and the ten are counted");
		Check(waysOf(dry, 1).empty() && waysOf(broken, 1).empty(), "a dry probe or lists that are not the map's: no way is named");
	}

	printf("the sheets one by one\n");
	{
		// Two cells along x on three sheets, a cell a square metre and 60 steps a second, so a millimetre of depth a step is 0.06 m3/s. By hand:
		//   sheet 0: both cells have a ground under the sky (y 0): 100 mm on cell 0, none on cell 1;   sheet 1: cell 0 is a ground under cover (y 500), 300 mm;
		//   sheet 2: cell 1 is a ceiling's back (share -1, y 1000), 200 mm.
		//   pair A: sheet 0 cell 0 and sheet 2 cell 1: the first sends 5 mm, the other 2 mm back: 3 mm net = 0.18 m3/s from sheet 0 to sheet 2;
		//   pair B: sheet 1 cell 0 and sheet 0 cell 1: the first sends 1 mm, the other 6 mm back: 5 mm net = 0.30 m3/s from sheet 0 to sheet 1;
		//   pair C: sheet 0's two cells, 10 mm sent: both on ONE sheet, so it is told nowhere;
		//   fall D: sheet 1 cell 0 falls of its own onto sheet 0 cell 0 (4 mm: 0.24 m3/s from sheet 1 to sheet 0, one way);   fall E: sheet 0 cell 1 onto sheet 0 cell 0, 7 mm: one sheet, told nowhere.
		BodyScene b = BodyMake(2, 3);

		BodyCell(&b, 0, 0, 0.0f, 100.0f, 1.0f);
		BodyCell(&b, 0, 1, 0.0f, 0.0f, 1.0f);
		BodyCell(&b, 1, 0, 500.0f, 300.0f, 0.0f);
		BodyCell(&b, 2, 1, 1000.0f, 200.0f, -1.0f);
		BodyPair(&b, 0, 0, 0, 2, 1);
		BodySends(&b, 0, 0, 0, 5.0f);
		BodySends(&b, 2, 1, 1, 2.0f);
		BodyPair(&b, 1, 0, 0, 0, 1);
		BodySends(&b, 1, 0, 0, 1.0f);
		BodySends(&b, 0, 1, 1, 6.0f);
		BodyPair(&b, 0, 0, 2, 0, 1);
		BodySends(&b, 0, 0, 2, 10.0f);
		BodyFall(&b, 1, 0, 2, 0, 0);
		BodySends(&b, 1, 0, 2, 4.0f);
		BodyFall(&b, 0, 1, 0, 0, 0);
		BodySends(&b, 0, 1, 0, 7.0f);

		std::vector<std::string> const lines = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, b.s);

		Check(lines.size() == 8, "three sheets: a line each, a line for each way between two sheets that a pair joins (four), and the one line of what was passed over");
		Check(lines.size() == 8 && lines[0] == "AvPx water flow: sheet 0: ground at 2 places, 1 of them wet, 0.100 m3 standing on it"
			&& lines[1] == "AvPx water flow: sheet 1: ground at 1 places, 1 of them wet, 0.300 m3 standing on it"
			&& lines[2] == "AvPx water flow: sheet 2: ground at 1 places, 1 of them wet, 0.200 m3 standing on it", "each sheet says its places with a ground, the wet ones and the m3 on it: 0.1, 0.3, 0.2");
		Check(lines.size() == 8 && lines[3] == "AvPx water flow: sheet 0 -> sheet 1: 1 pairs, 0.300 m3/s; 0 falls, 0.000 m3/s" && lines[4] == "AvPx water flow: sheet 0 -> sheet 2: 1 pairs, 0.180 m3/s; 0 falls, 0.000 m3/s",
			"pair B passes 0.30 m3/s from sheet 0 to sheet 1 and pair A 0.18 m3/s from sheet 0 to sheet 2: what one sends less what the other sends back, 0.06 m3/s a millimetre");
		Check(lines.size() == 8 && lines[5] == "AvPx water flow: sheet 1 -> sheet 0: 0 pairs, 0.000 m3/s; 1 falls, 0.240 m3/s" && lines[6] == "AvPx water flow: sheet 2 -> sheet 0: 0 pairs, 0.000 m3/s; 0 falls, 0.000 m3/s",
			"and nothing passes the other way round: both are told, with none");
		Check(lines.size() == 8 && lines[7] == "AvPx water flow: between the sheets: 2 pairs and 1 falls, 0 passed over", "two pairs join different sheets (the pair on one sheet is not one of them), none passed over");

		// the other way round: pair A's first side sends nothing and the other 2 mm: 0.12 m3/s from sheet 2 to sheet 0
		BodyScene back = b;

		BodySends(&back, 0, 0, 0, 0.0f);

		std::vector<std::string> const turned = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, back.s);

		Check(turned.size() == 8 && turned[4] == "AvPx water flow: sheet 0 -> sheet 2: 0 pairs, 0.000 m3/s; 0 falls, 0.000 m3/s" && turned[6] == "AvPx water flow: sheet 2 -> sheet 0: 1 pairs, 0.120 m3/s; 0 falls, 0.000 m3/s",
			"a pair whose other side sends more passes the other way: 0.12 m3/s from sheet 2 to sheet 0, and not to sheet 2");

		// a send that is no number counts as none (the 2 mm back alone: 0.12 m3/s from sheet 2), a depth that is no number as none
		BodyScene bad = b;

		BodySends(&bad, 0, 0, 0, std::numeric_limits<float>::quiet_NaN());
		bad.s.water[0][0] = std::numeric_limits<float>::quiet_NaN();

		std::vector<std::string> const none = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, bad.s);

		Check(none.size() == 8 && none[0] == "AvPx water flow: sheet 0: ground at 2 places, 0 of them wet, 0.000 m3 standing on it" && none[6] == "AvPx water flow: sheet 2 -> sheet 0: 1 pairs, 0.120 m3/s; 0 falls, 0.000 m3/s",
			"a depth and a send that are no numbers count as none: no water on sheet 0, and the pair passes only what comes back");

		// a partner that is no place of the map is counted and passed over; its pair is gone
		BodyScene lost = b;

		lost.s.next[0][0 * 4 + 0] = 99.0f;

		std::vector<std::string> const passed = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, lost.s);

		Check(passed.size() == 6 && passed[3] == "AvPx water flow: sheet 0 -> sheet 1: 1 pairs, 0.300 m3/s; 0 falls, 0.000 m3/s" && passed[5] == "AvPx water flow: between the sheets: 1 pairs and 1 falls, 2 passed over",
			"a partner that is no place of the map is counted and passed over: one pair is left, and no way between sheets 0 and 2 is told; and place 5's slot, which place 0 no longer names back, is one-way: 2");

		// a partner that does not name the place back is passed over the same way
		BodyScene other = b;

		other.s.next[2][1 * 4 + 1] = 1.0f;   // (sheet 2 cell 1, place 5, now names place 1 on side 1; place 1's own slot on the back side is fall E, not place 5: one-way, and so is place 0's slot to place 5)
		std::vector<std::string> const named = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, other.s);

		Check(!named.empty() && named.back() == "AvPx water flow: between the sheets: 1 pairs and 1 falls, 2 passed over",
			"both one-way slots are passed over: place 0's to place 5, and place 5's to place 1, which only place 5 can see (the higher place)");

		// a one-way slot of the higher place alone: place 5's side 2 names place 2, which names place 5 on no side; nothing else changes
		BodyScene oneWay = b;

		oneWay.s.next[2][1 * 4 + 2] = 2.0f;
		std::vector<std::string> const higher = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, oneWay.s);

		Check(higher.size() == 8 && higher[7] == "AvPx water flow: between the sheets: 2 pairs and 1 falls, 1 passed over", "a higher place's slot that the lower names nowhere back is passed over too");

		// the map's size and the lists: refused, nothing said
		BodyScene shortList = b;

		shortList.s.water[1].pop_back();
		Check(AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, shortList.s).empty() && AvPxFlow_SheetLines(3, 1, 1000.0, 1.0 / 60.0, b.s).empty(), "arrays of another length than the map's: nothing is said");
		Check(AvPxFlow_SheetLines(0, 1, 1000.0, 1.0 / 60.0, b.s).empty() && AvPxFlow_SheetLines(2, 1, 0.0, 1.0 / 60.0, b.s).empty() && AvPxFlow_SheetLines(2, 1, 1000.0, 0.0, b.s).empty()
			&& AvPxFlow_SheetLines(2, 1, 1000.0, std::numeric_limits<double>::quiet_NaN(), b.s).empty() && AvPxFlow_SheetLines(1 << 20, 1 << 20, 1000.0, 1.0 / 60.0, b.s).empty(), "no cells, no cell size, no step, a step that is no number and a map past the most cells: nothing is said");

		// one sheet only: its line and the one line of what was passed over, no way between sheets
		BodyScene one = BodyMake(2, 1);

		BodyCell(&one, 0, 0, 0.0f, 100.0f, 1.0f);

		std::vector<std::string> const alone = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, one.s);

		Check(alone.size() == 2 && alone[0] == "AvPx water flow: sheet 0: ground at 1 places, 1 of them wet, 0.100 m3 standing on it" && alone[1] == "AvPx water flow: between the sheets: 0 pairs and 0 falls, 0 passed over",
			"a map of one sheet says that sheet and no way between sheets");

		// a fall onto a foot that is no place of the map (one past the last place), and one onto a place with no ground: each counted once and passed over, and no fall is told for either
		BodyScene feet = b;

		feet.s.next[2][1 * 4 + 0] = -8.0f;   // the foot is place 6 of 6 places: none
		feet.s.next[2][1 * 4 + 2] = -5.0f;   // the foot is place 3, sheet 1 cell 1: it has no ground

		std::vector<std::string> const noFeet = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, feet.s);

		Check(noFeet.size() == 8 && noFeet[5] == "AvPx water flow: sheet 1 -> sheet 0: 0 pairs, 0.000 m3/s; 1 falls, 0.240 m3/s" && noFeet[7] == "AvPx water flow: between the sheets: 2 pairs and 1 falls, 2 passed over",
			"a fall onto a place that is no place and one onto a place with no ground are counted once each and passed over; the one good fall is still told");

		// the falls of their own, on their own: a map of two sheets joined by no pair, only a fall from sheet 1 onto sheet 0 (2 mm: 0.12 m3/s), one way
		BodyScene only = BodyMake(2, 2);

		BodyCell(&only, 0, 0, 0.0f, 100.0f, 1.0f);
		BodyCell(&only, 1, 0, 500.0f, 300.0f, 0.0f);
		BodyFall(&only, 1, 0, 0, 0, 0);
		BodySends(&only, 1, 0, 0, 2.0f);

		std::vector<std::string> const fell = AvPxFlow_SheetLines(2, 1, 1000.0, 1.0 / 60.0, only.s);

		Check(fell.size() == 4 && fell[2] == "AvPx water flow: sheet 1 -> sheet 0: 0 pairs, 0.000 m3/s; 1 falls, 0.120 m3/s" && fell[3] == "AvPx water flow: between the sheets: 0 pairs and 1 falls, 0 passed over",
			"two sheets joined by a fall alone: told one way only (sheet 1 -> sheet 0: 0.12 m3/s), nothing the other way");

		// a place's own line says each sheet's share of the rain: 1 on the open ground, -1 on a ceiling's back
		std::vector<std::string> const place = AvPxFlow_PlaceLines(1, 0, 2, 1, 1000.0, 1.0 / 60.0, b.s);

		Check(!place.empty() && place[0].find("under the sky (sheet 0) ground y 0, water 0.0 mm, sent +x 7.000 -x 6.000 +z 0.000 -z 0.000 mm in the last step, 0 mm/s, share 1.00") != std::string::npos
			&& place[0].find("under the sky (sheet 2) ground y 1000, water 200.0 mm, sent +x 0.000 -x 2.000 +z 0.000 -z 0.000 mm in the last step, 600 mm/s, share -1.00") != std::string::npos,
			"a place's own line says each sheet's share of the rain after its numbers: 1.00 on the open ground of sheet 0, -1.00 on the ceiling's back of sheet 2");
	}

	printf("the taps: what each source pours, what each drain holds and took, and the balance\n");
	{
		// a strip of four cells of 1 m x 1 m, each with a ground at y 1000 that holds at most 5000 mm; a step of half a second. A made copy: no level. The table of neighbours says no cell has one
		// (a number under 0), so nothing arrives anywhere until a row has a cell send to another
		auto madeCopy = [](float w0, float w1, float w2, float w3)
		{
			AvPxFlowSheets s;
			s.cells.push_back(std::vector<float>());
			s.water.push_back(std::vector<float>());
			s.flux.push_back(std::vector<float>(16, 0.0f));
			s.next.push_back(std::vector<float>(16, -1.0f));
			float const water[4] = { w0, w1, w2, w3 };

			for (int c = 0; c < 4; c++)
			{
				s.cells[0].push_back(1.0f);      // a ground here
				s.cells[0].push_back(1.0f);      // its share of the rain
				s.cells[0].push_back(5000.0f);   // the most it holds
				s.cells[0].push_back(1000.0f);   // its ground's y
				s.water[0].push_back(water[c]);
			}

			return s;
		};

		// a cell that sent `mm` of depth toward +x (side 0) to the cell `to` in the last step
		auto sends = [](AvPxFlowSheets *s, int from, int to, float mm)
		{
			s->next[0][(size_t)from * 4u] = (float)to;
			s->flux[0][(size_t)from * 4u] = mm;
		};

		auto source = [](double x, double y, double z)
		{
			AvPxWaterTaps::Ask a;
			a.kind = AvPxWaterTaps::kSource;
			a.x = x;
			a.y = y;
			a.z = z;
			return a;
		};

		auto drain = [](double x, double y, double z)
		{
			AvPxWaterTaps::Ask a;
			a.kind = AvPxWaterTaps::kDrain;
			a.x = x;
			a.y = y;
			a.z = z;
			return a;
		};

		auto laidOn = [](std::vector<size_t> const &places, int noGround, double mmASecond)
		{
			AvPxWaterTaps::Laid l;
			l.cells = (int)places.size();
			l.places = places;
			l.noGround = noGround;
			l.mmASecond = mmASecond;
			return l;
		};

		double const step = 0.5;

		// a source on cells 0 and 1, with a third cell under its shape that has no ground: it pours 6 mm a second on each of the two, 3 mm a step, 2 x 3 mm x 1 m2 over half a second = 0.012 m3/s
		{
			AvPxFlowSheets const s = madeCopy(0.0f, 0.0f, 0.0f, 0.0f);
			AvPxFlowTotals t;
			AvPxFlowTapMemory memory;
			std::vector<AvPxWaterTaps::Ask> asked = { source(10.0, 20.0, 30.0) };
			std::vector<AvPxWaterTaps::Laid> laid = { laidOn({ 0, 1 }, 1, 6.0) };
			std::vector<std::string> const lines = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, laid, &memory);

			Check(lines.size() == 2 && lines[0] == "AvPx water flow: source 1 at 10 20 30 (x, y, z): pours 0.012 m3/s on 3 cells (6.00 mm/s each), 1 of them with no ground at or under it (those pour nothing)",
				"a source with one cell that has no ground: E 1, and it pours from the others only (2 cells x 6 mm/s x 1 m2 = 0.012 m3/s)");
			Check(lines.size() == 2 && lines[1] == "AvPx water flow: the taps: sources pour 0.012 m3/s, drains took 0.000 m3/s, so the water grows by 0.012 m3/s now; no tell before",
				"the first tell has no tell before it, and the balance is sources less drains: G = 0.012 - 0 = 0.012 m3/s");
		}

		// a source on a cell that is nearly full pours only what the cell has room for: the water the pass really puts in
		{
			AvPxFlowSheets const s = madeCopy(4999.0f, 0.0f, 0.0f, 0.0f);
			AvPxFlowTotals t;
			AvPxFlowTapMemory memory;
			std::vector<AvPxWaterTaps::Ask> asked = { source(0.0, 0.0, 0.0) };
			std::vector<AvPxWaterTaps::Laid> laid = { laidOn({ 0 }, 0, 6.0) };
			std::vector<std::string> const lines = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, laid, &memory);

			Check(!lines.empty() && lines[0].find("pours 0.002 m3/s on 1 cells (6.00 mm/s each), 0 of them") != std::string::npos,
				"a cell that has room for 1 mm of the 3 a step would add takes 1 mm: 1 mm x 1 m2 over half a second = 0.002 m3/s");
		}

		// a drain whose two cells stand ABOVE the line it leaves (it is at the floor: the line is 0) after the step: the pass took its most there, R 4 mm/s = 2 mm a step on each cell,
		// 2 x 2 mm x 1 m2 over half a second = 0.008 m3/s = M; they hold 0.200 m3
		{
			AvPxFlowSheets const s = madeCopy(0.0f, 0.0f, 100.0f, 100.0f);
			AvPxFlowTotals t;
			AvPxFlowTapMemory memory;
			std::vector<AvPxWaterTaps::Ask> asked = { drain(1.0, 1000.0, 2.0) };
			std::vector<AvPxWaterTaps::Laid> laid = { laidOn({ 2, 3 }, 0, 4.0) };
			std::vector<std::string> const lines = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, laid, &memory);

			Check(lines.size() == 2 && lines[0] == "AvPx water flow: drain 1 at 1 1000 2 (x, y, z): its 2 cells hold 0.200 m3 now; in the last step it took 0.008 m3/s; it could take 0.008 m3/s now from what stands above its line (at most 0.008 m3/s: 4.00 mm/s each)",
				"a drain whose cells still stand above its line took its most in the last step: T = M = 0.008 m3/s");
			Check(lines.size() == 2 && lines[1] == "AvPx water flow: the taps: sources pour 0.000 m3/s, drains took 0.008 m3/s, so the water grows by -0.008 m3/s now; no tell before",
				"a balance with only a drain: G = 0 - 0.008 = -0.008 m3/s");
		}

		// THE SETTLED DRAIN: a drain 100 mm above its floor (y 900 over a ground at 1000) leaves 100 mm; its cell 3 holds exactly 100 mm, AT the line, and cell 2 sent 1.5 mm to it in the last
		// step. The water the copy holds is what is left after the take, so what the copy says the NEXT step takes is nothing; what the last step took is what arrived: 1.5 mm = 0.003 m3/s
		{
			AvPxFlowSheets s = madeCopy(0.0f, 0.0f, 0.0f, 100.0f);
			AvPxFlowTotals t;
			AvPxFlowTapMemory memory;
			std::vector<AvPxWaterTaps::Ask> asked = { drain(1.0, 900.0, 2.0) };
			std::vector<AvPxWaterTaps::Laid> laid = { laidOn({ 3 }, 0, 4.0) };

			sends(&s, 2, 3, 1.5f);

			std::vector<std::string> const lines = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, laid, &memory);

			Check(lines.size() == 2 && lines[0] == "AvPx water flow: drain 1 at 1 900 2 (x, y, z): its 1 cells hold 0.100 m3 now; in the last step it took 0.003 m3/s; it could take 0.000 m3/s now from what stands above its line (at most 0.004 m3/s: 4.00 mm/s each)",
				"a settled drain whose water stands at its line took what arrived in the last step: 1.5 mm x 1 m2 over half a second = 0.003 m3/s (the water the copy holds would take nothing more)");
			Check(lines.size() == 2 && lines[1].find("drains took 0.003 m3/s, so the water grows by -0.003 m3/s now") != std::string::npos, "and the balance's D is that take");

			// the same cell with the water of the copy BELOW the line: nothing was taken, whatever arrived (the pass takes only above the line)
			AvPxFlowSheets below = madeCopy(0.0f, 0.0f, 0.0f, 50.0f);
			sends(&below, 2, 3, 1.5f);

			std::vector<std::string> const none = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, below, t, asked, laid, &memory);

			Check(!none.empty() && none[0].find("in the last step it took 0.000 m3/s") != std::string::npos, "a drain whose water stands under its line took nothing, whatever arrived");

			// what the cell itself sent on is not an arrival: it sent 1.5 mm to cell 2 and got 1.5 from it, so a net of nothing
			AvPxFlowSheets even = madeCopy(0.0f, 0.0f, 0.0f, 100.0f);
			sends(&even, 2, 3, 1.5f);
			even.next[0][3 * 4 + 1] = 2.0f;   // cell 3 sends toward -x to cell 2 the same 1.5 mm
			even.flux[0][3 * 4 + 1] = 1.5f;

			std::vector<std::string> const net = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, even, t, asked, laid, &memory);

			Check(!net.empty() && net[0].find("in the last step it took 0.000 m3/s") != std::string::npos, "the arrival is the net one: what the drain's cell sent out is taken off what came in");
		}

		// a dry drain: nothing held, nothing taken
		{
			AvPxFlowSheets const s = madeCopy(0.0f, 0.0f, 0.0f, 0.0f);
			AvPxFlowTotals t;
			AvPxFlowTapMemory memory;
			std::vector<AvPxWaterTaps::Ask> asked = { drain(1.0, 1000.0, 2.0) };
			std::vector<AvPxWaterTaps::Laid> laid = { laidOn({ 2, 3 }, 0, 4.0) };
			std::vector<std::string> const lines = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, laid, &memory);

			Check(!lines.empty() && lines[0].find("its 2 cells hold 0.000 m3 now; in the last step it took 0.000 m3/s") != std::string::npos, "a dry drain holds 0 and took 0");
		}

		// the take of a cell is held to R x the step: 5 mm arrived at a settled cell, a step takes 2 mm at most
		{
			AvPxFlowSheets s = madeCopy(0.0f, 0.0f, 0.0f, 100.0f);
			AvPxFlowTotals t;
			AvPxFlowTapMemory memory;
			std::vector<AvPxWaterTaps::Ask> asked = { drain(1.0, 900.0, 2.0) };
			std::vector<AvPxWaterTaps::Laid> laid = { laidOn({ 3 }, 0, 4.0) };

			sends(&s, 2, 3, 5.0f);

			std::vector<std::string> const lines = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, laid, &memory);

			Check(!lines.empty() && lines[0].find("in the last step it took 0.004 m3/s; it could take 0.000 m3/s now from what stands above its line (at most 0.004 m3/s") != std::string::npos, "what a drain takes in a step is held to its rate x the step: 5 mm arrived, 2 mm were taken");
		}

		// two drains on ONE settled cell (the line is 100 mm, cell 3 holds 100 mm, 1.5 mm arrived): each line alone says it took 0.003 m3/s, but the cell's water was taken once: the balance's D is 0.003
		{
			AvPxFlowSheets s = madeCopy(0.0f, 0.0f, 0.0f, 100.0f);
			AvPxFlowTotals t;
			AvPxFlowTapMemory memory;
			std::vector<AvPxWaterTaps::Ask> asked = { drain(1.0, 900.0, 2.0), drain(3.0, 900.0, 4.0) };
			std::vector<AvPxWaterTaps::Laid> laid = { laidOn({ 3 }, 0, 4.0), laidOn({ 3 }, 0, 4.0) };

			sends(&s, 2, 3, 1.5f);

			std::vector<std::string> const lines = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, laid, &memory);

			Check(lines.size() == 3 && lines[0].find("in the last step it took 0.003 m3/s") != std::string::npos && lines[1].find("in the last step it took 0.003 m3/s") != std::string::npos,
				"each drain's own line counts its own take: 0.003 m3/s each");
			Check(lines.size() == 3 && lines[2] == "AvPx water flow: the taps: sources pour 0.000 m3/s, drains took 0.003 m3/s, so the water grows by -0.003 m3/s now; 1 cells are under more than one tap: counted once, as the pass does; no tell before",
				"the balance counts the shared cell once, as the pass does: D = 0.003 m3/s, not the two lines' 0.006, and it says one cell is under more than one tap");
		}

		// the balance's arithmetic, and the line since the last tell: the first tell remembers 10.000 m3 at step 100; the second finds 10.600 m3 at step 160: 60 steps of half a second is 30 s,
		// the water grew by 0.600 m3, 0.020 m3/s; the sources pour 0.012 and the drain took 0.008, so it grows by 0.004 m3/s now
		{
			AvPxFlowSheets const s = madeCopy(0.0f, 0.0f, 100.0f, 100.0f);
			AvPxFlowTotals first, second;
			AvPxFlowTapMemory memory;
			first.volume[0] = 9.0;
			first.volume[1] = 1.0;
			second.volume[0] = 9.6;
			second.volume[1] = 1.0;
			std::vector<AvPxWaterTaps::Ask> asked = { source(10.0, 20.0, 30.0), drain(1.0, 1000.0, 2.0) };
			std::vector<AvPxWaterTaps::Laid> laid = { laidOn({ 0, 1 }, 0, 6.0), laidOn({ 2, 3 }, 0, 4.0) };
			std::vector<std::string> const one = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 7, s, first, asked, laid, &memory);
			std::vector<std::string> const two = AvPxFlow_TapLines(4, 1, 1000.0, step, 160, 7, s, second, asked, laid, &memory);

			Check(one.size() == 3 && one[2].find("so the water grows by 0.004 m3/s now; no tell before") != std::string::npos, "the first tell says no tell before, G = 0.012 - 0.008 = 0.004 m3/s");
			Check(two.size() == 3 && two[2] == "AvPx water flow: the taps: sources pour 0.012 m3/s, drains took 0.008 m3/s, so the water grows by 0.004 m3/s now; since the last tell (60 steps, 30.0 s of the water's time) the water under the sky and under cover grew by 0.600 m3, 0.020 m3/s",
				"the second tell says what the water grew by since the first: 0.600 m3 over 60 steps of 0.5 s = 0.020 m3/s");

			// another level's map (its version) or a card started again (fewer steps) is no tell before
			std::vector<std::string> const other = AvPxFlow_TapLines(4, 1, 1000.0, step, 170, 8, s, second, asked, laid, &memory);
			std::vector<std::string> const again = AvPxFlow_TapLines(4, 1, 1000.0, step, 5, 8, s, second, asked, laid, &memory);

			Check(other.size() == 3 && other[2].find("no tell before") != std::string::npos && again.size() == 3 && again[2].find("no tell before") != std::string::npos,
				"a tell on another map's version, or at fewer steps than the one before (the card started again), has no tell before it");
		}

		// no taps: no lines; lists that are no map's, a place past the map and no memory: nothing said and nothing held
		{
			AvPxFlowSheets const s = madeCopy(0.0f, 0.0f, 0.0f, 0.0f);
			AvPxFlowTotals t;
			AvPxFlowTapMemory memory;
			std::vector<AvPxWaterTaps::Ask> none;
			std::vector<AvPxWaterTaps::Laid> noLaid;
			std::vector<AvPxWaterTaps::Ask> asked = { drain(1.0, 1000.0, 2.0) };
			std::vector<AvPxWaterTaps::Laid> past = { laidOn({ 2, 400 }, 0, 4.0) };
			std::vector<AvPxWaterTaps::Laid> shortList;

			Check(AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, none, noLaid, &memory).empty(), "a level with no taps has no lines");
			Check(AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, shortList, &memory).empty() && AvPxFlow_TapLines(3, 1, 1000.0, step, 100, 1, s, t, asked, past, &memory).empty(),
				"a list of cells that is not the asked list's, or a map the sheets do not fit, says nothing");

			std::vector<std::string> const lines = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, s, t, asked, past, &memory);

			Check(!lines.empty() && lines[0].find("its 1 cells hold 0.000 m3 now") != std::string::npos, "a place past the map is passed over, and only the cell that is on it is counted");

			// a copy with no table of neighbours: the arrival is nothing, said nowhere, and the line is still told
			AvPxFlowSheets noTable = madeCopy(0.0f, 0.0f, 0.0f, 100.0f);
			noTable.next.clear();

			std::vector<AvPxWaterTaps::Ask> const atItsLine = { drain(1.0, 900.0, 2.0) };
			std::vector<std::string> const bare = AvPxFlow_TapLines(4, 1, 1000.0, step, 100, 1, noTable, t, atItsLine, std::vector<AvPxWaterTaps::Laid>{ laidOn({ 3 }, 0, 4.0) }, &memory);

			Check(!bare.empty() && bare[0].find("in the last step it took 0.000 m3/s") != std::string::npos, "a copy with no table of neighbours has no arrival: the take reads nothing");
		}
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
