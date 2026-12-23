// The test for avpx/game/weather-water/water_flow_tell.h: THE WATER'S FLOW, MEASURED: what passes from the ground under the sky in under the covers, against a weir.
// What must hold: a pair's flow is what the open cell sends less what the cell under cover sends back, in cubic metres a second by the cell and the step; the weir's
// figure is the engineers' 1.7 x L x H^1.5 for the water over the HIGHER of the two grounds, nothing with no water over it, less when the low side has risen over the
// sill and nothing when both stand level; each sheet's water and the rain are added up; and numbers that are no map's, no place's or no number at all are refused or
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

// the card's step as its table has it for water (card_material.h): a fifth of a drop a step, n 0.025, 10 m/s at most, a pipe between grounds up to a metre apart
static AvPxFlowStep TheStep()
{
	AvPxFlowStep step;
	step.share = 0.2;
	step.roughness = 0.025;
	step.speedCapMms = 10000.0;
	step.pipeLimitMm = 1000.0;
	return step;
}

static bool Measure(Strip const &s, AvPxFlowTotals *t, double rainPerStep = 0.0)
{
	return AvPxFlow_Measure(s.cellsX, 1, 1000.0, 1.0 / 60.0, rainPerStep, TheStep(), s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, t);
}

int main()
{
	printf("the weir's figure\n");
	{
		double a = -1.0, b = -1.0;
		double const level = AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 1000.0, &a, &b);
		Check(Near(level, 1.7 * pow(0.5, 1.5), 1e-9) && Near(a, 500.0, 1e-9) && Near(b, 0.0, 1e-9), "half a metre over a level sill a metre long, the far side dry: 1.7 x 0.5^1.5 = 0.601 m3/s, toward the dry side");
		Check(Near(AvPxFlow_Weir(0.0, 0.0, 0.0, 500.0, 1000.0, &a, &b), -level, 1e-9), "the same the other way round is the same number with the other sign");
		Check(Near(AvPxFlow_Weir(0.0, 500.0, 0.0, 500.0, 1000.0, &a, &b), 0.0, 1e-12), "both sides standing level over the sill: nothing passes");

		double const drowned = AvPxFlow_Weir(0.0, 500.0, 0.0, 250.0, 1000.0, &a, &b);
		Check(drowned > 0.0 && drowned < level && Near(drowned, level * pow(1.0 - pow(0.5, 1.5), 0.385), 1e-9), "the low side risen to half the head: less than the free weir, by Villemonte's rule");

		// a fall: the ground under cover 3 m lower (y grows down), holding 300 mm: nothing of it stands over the sill
		double const fall = AvPxFlow_Weir(0.0, 200.0, 3000.0, 300.0, 1000.0, &a, &b);
		Check(Near(fall, 1.7 * pow(0.2, 1.5), 1e-9) && Near(a, 200.0, 1e-9) && Near(b, 0.0, 1e-9), "at a fall the sill is the high ground: 200 mm over it pass as a free weir, the pool 3 m below holds nothing back");
		Check(Near(AvPxFlow_Weir(0.0, 0.0, 3000.0, 2500.0, 1000.0, &a, &b), 0.0, 1e-12) && Near(b, 0.0, 1e-9), "and a pool below that has not reached the high ground passes nothing up");
		Check(AvPxFlow_Weir(0.0, 0.0, 3000.0, 3400.0, 1000.0, &a, &b) < 0.0 && Near(b, 400.0, 1e-9), "risen 400 mm over the high ground it passes back up over it");
		Check(Near(AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 2000.0, &a, &b), 2.0 * level, 1e-9), "twice the length passes twice as much");

		float const none = std::numeric_limits<float>::quiet_NaN();
		Check(AvPxFlow_Weir(0.0, (double)none, 0.0, 0.0, 1000.0, &a, &b) == 0.0 && a == 0.0, "a depth that is no number is no head");
		Check(AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, 0.0, &a, &b) == 0.0 && AvPxFlow_Weir(0.0, 500.0, 0.0, 0.0, -5.0, &a, &b) == 0.0, "a sill of no length passes nothing");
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
		Check(Near(t.weirIn, 1.7 * pow(0.5, 1.5) * pow(1.0 - pow(0.2, 1.5), 0.385), 1e-6), "and its weir is the drowned weir of 500 over 100 mm");
		Check(t.grounds[0] == 3 && t.grounds[1] == 1 && t.wet[0] == 1 && t.wet[1] == 1 && Near(t.volume[0], 0.5, 1e-6) && Near(t.volume[1], 0.1, 1e-6) && Near(t.deepest[0], 500.0, 1e-6),
			"each sheet's grounds, wet cells, water (0.5 and 0.1 m3) and deepest cell are added up");

		// the other way: the room sends more than the yard
		s.flux0[0] = 0.5f;
		s.flux1[1 * 4 + 1] = 2.5f;
		Check(Measure(s, &t) && Near(t.flowIn, 0.0, 1e-12) && Near(t.flowOut, 0.12, 1e-6), "a pair that sends more back than it gets passes OUT from under the cover: 2 mm a step = 0.12 m3/s");

		// the rain: three open cells of whole share, 0.1 mm a step
		Check(Measure(s, &t, 0.1) && Near(t.rain, 3.0 * 0.1 * 0.001 * 60.0, 1e-9), "the rain is each open cell's share times the step's rain: three cells at 0.1 mm a step = 0.018 m3/s");

		std::vector<std::string> const lines = AvPxFlow_Lines(t, 3, 1000.0, 10000.0, -5000.0);
		Check(lines.size() == 4 && lines[2].find("the step itself, under the sky: 1 pairs") != std::string::npos && lines[3].find("pair at 10500 -4500 (x, z; cell 0 0) toward +x") != std::string::npos, "the sentences name the pair by the world's place of its open cell");
	}

	printf("numbers that are no map's, no place's, no number\n");
	{
		Strip s = Flat(3);
		Cover(&s, 1, -3000.0f, 0.0f);
		Join(&s, 0);
		AvPxFlowTotals t;

		Check(!AvPxFlow_Measure(0, 1, 1000.0, 1.0 / 60.0, 0.0, TheStep(), s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t), "a map of no cells is refused");
		Check(!AvPxFlow_Measure(4, 1, 1000.0, 1.0 / 60.0, 0.0, TheStep(), s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t), "arrays of another length than the map's are refused");
		Check(!AvPxFlow_Measure(3, 1, 0.0, 1.0 / 60.0, 0.0, TheStep(), s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t)
			&& !AvPxFlow_Measure(3, 1, 1000.0, 0.0, 0.0, TheStep(), s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t), "a cell or a step of no size is refused");
		Check(!AvPxFlow_Measure(1 << 20, 1 << 20, 1000.0, 1.0 / 60.0, 0.0, TheStep(), s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t), "a map past the most cells is refused");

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
		Check(Measure(bad, &t) && t.pairs == 0 && t.broken == 0 && t.volume[0] == 0.0 && t.volume[0] == t.volume[0], "a partner, a depth and an outflow that are no numbers, and a depth under 0, count as none");

		// one sheet alone: no second sheet's arrays
		std::vector<float> const empty;
		Strip one = Flat(2);
		one.water0[1] = 250.0f;
		Check(AvPxFlow_Measure(2, 1, 1000.0, 1.0 / 60.0, 0.0, TheStep(), one.cells, empty, one.next, empty, one.water0, one.flux0, empty, empty, &t) && t.pairs == 0 && Near(t.volume[0], 0.25, 1e-6) && t.grounds[1] == 0,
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
		Check((int)AvPxFlow_Lines(t, ways * 2, 1000.0, 0.0, 0.0).size() == 3 + kAvPxFlowMostTold, "and the sentences are two for the whole, one for the step under the sky and one for each listed");
	}

	printf("the step itself: the share of the drop against the friction\n");
	{
		double byShare = 0.0, byFriction = 0.0, over = 0.0;

		// a metre of water on a slope of 1 in 100 (a 10 mm drop over a 1 m cell): the share is 2 mm a step whatever the depth; the friction would let 4 m/s through
		AvPxFlow_StepAmounts(TheStep(), 1000.0, 0.0, 10.0, 10.0, 1000.0, 1.0 / 60.0, &byShare, &byFriction, &over);
		Check(Near(byShare, 2.0, 1e-9) && Near(over, 1000.0, 1e-9), "a metre of water on 1 in 100: the share of the drop is 2 mm a step");
		Check(Near(byFriction, 1000.0 * 4000.0 / 60.0 / 1000.0, 1e-6), "and the friction would let 66.7 mm a step through (Manning's 4 m/s)");
		// as a speed: 2 mm a step of a metre of water over a 1 m cell at 60 steps a second = 120 mm/s
		Check(Near(byShare / over * 1000.0 * 60.0, 120.0, 1e-6), "so the step moves that stream at 120 mm/s where the friction's speed is 4000");

		// a 5 mm film on the same slope: the friction is the smaller (0.005^(2/3) x 0.1 / 0.025 = 0.117 m/s)
		AvPxFlow_StepAmounts(TheStep(), 5.0, 0.0, 10.0, 10.0, 1000.0, 1.0 / 60.0, &byShare, &byFriction, &over);
		Check(byFriction < byShare && Near(byFriction, 5.0 * (1000.0 * pow(0.005, 2.0 / 3.0) * 0.1 / 0.025) / 60.0 / 1000.0, 1e-9), "a 5 mm film on it is held by the friction, at 117 mm/s");
		// a sender whose ground is lower than the other's sends only what stands over the other's ground
		AvPxFlow_StepAmounts(TheStep(), 500.0, 300.0, 0.0, 50.0, 1000.0, 1.0 / 60.0, &byShare, &byFriction, &over);
		Check(Near(over, 200.0, 1e-9), "half a metre of water in a cell 300 mm lower than its neighbour has 200 mm to send over it");

		// on a strip: cell 0 holds a metre, cell 1 (10 mm lower) 990 mm less the drop: the surface drops 10 mm; the flux as the step would have written it (2 mm)
		Strip s = Flat(3);
		s.next[0] = 1.0f;
		s.next[1 * 4 + 1] = 0.0f;
		s.cells[1 * 4 + 3] = 10.0f;
		s.water0[0] = 1000.0f;
		s.water0[1] = 1000.0f;
		s.flux0[0] = 2.0f;

		AvPxFlowTotals t;
		Check(Measure(s, &t) && t.deepPairs[0] == 1 && t.heldByShare[0] == 1 && t.deepPairs[1] == 0, "a pair of open cells a metre deep on 1 in 100 is counted once, held by the share");
		Check(Near(t.deepPasses[0], 0.12, 1e-6) && Near(t.deepByShare[0], 0.12, 1e-6) && Near(t.deepByFriction[0], 4.0, 1e-4), "it passes 0.12 m3/s, all the share lets through, where the friction alone would let 4 m3/s");

		s.water0[0] = 50.0f;
		s.water0[1] = 50.0f;
		Check(Measure(s, &t) && t.deepPairs[0] == 0, "a pair with under a tenth of a metre to send is not counted for it");

		// grounds further apart than the pipe's limit under the sky, the lower one's pool far under the higher ground: no pipe (a lip's fall), not counted
		s.cells[1 * 4 + 3] = 3000.0f;
		s.water0[0] = 500.0f;
		s.water0[1] = 500.0f;
		Check(Measure(s, &t) && t.deepPairs[0] == 0, "open ground past the pipe's limit with the pool below far under it has no pipe: not counted");
		s.water0[1] = 3200.0f;
		s.water0[0] = 400.0f;
		Check(Measure(s, &t) && t.deepPairs[0] == 1, "once the pool below has drowned the step it is one pool with a pipe, and counted");

		AvPxFlowStep none;
		Check(AvPxFlow_Measure(3, 1, 1000.0, 1.0 / 60.0, 0.0, none, s.cells, s.cells1, s.next, s.next1, s.water0, s.flux0, s.water1, s.flux1, &t) && t.deepPairs[0] == 0, "with no step given that part is left out");
	}

	printf("the water at one place\n");
	{
		Strip s = Flat(3);
		Cover(&s, 1, -3000.0f, 0.0f);
		s.water1[1] = 50.0f;
		s.flux1[1 * 4] = 2.0f;   // 2 mm a step toward +x: 2 / 50 of a metre a step = 0.04 x 60 = 2400 mm/s
		std::vector<std::string> const lines = AvPxFlow_PlaceLines(1, 0, 3, 1, 1000.0, 1.0 / 60.0, s.cells, s.cells1, s.water0, s.flux0, s.water1, s.flux1);
		Check(lines.size() == 3, "a place in a strip has its own cell and the two beside it along x (the cells off the map are left out)");
		Check(!lines.empty() && lines[0].find("under the sky ground y -3000") != std::string::npos && lines[0].find("under cover ground y 0, water 50.0 mm, sent +x 2.000") != std::string::npos
			&& lines[0].find("2400 mm/s") != std::string::npos, "its own cell is said on both sheets, with what it sent and the speed that is (the net outflow over the depth)");
		Check(AvPxFlow_PlaceLines(1, 0, 4, 1, 1000.0, 1.0 / 60.0, s.cells, s.cells1, s.water0, s.flux0, s.water1, s.flux1).empty(), "arrays of another length than the map's: nothing is said");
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
		std::vector<std::string> const lines = AvPxFlow_ReadLines(1, 0, 3, 1, read0, read1);
		Check(lines.size() == 3 && lines[0].find("under cover water 295.0 mm, a pool may stand 1.00, third number 0.50 (A GHOST)") != std::string::npos
			&& lines[0].find("under the sky water 295.0 mm") != std::string::npos && lines[2].find("under cover water 232.0 mm") != std::string::npos && lines[2].find("GHOST") == std::string::npos,
			"each cell's water, second number and third number are said for both sheets, and a third number of a half is named a ghost");
		Check(AvPxFlow_ReadLines(1, 0, 4, 1, read0, read1).empty() && AvPxFlow_ReadLines(1, 0, 0, 1, read0, read1).empty(), "arrays of another length than the map's, or no map: nothing is said");
		std::vector<float> const empty;
		Check(AvPxFlow_ReadLines(1, 0, 3, 1, read0, empty).size() == 3 && AvPxFlow_ReadLines(1, 0, 3, 1, read0, empty)[0].find("under cover") == std::string::npos, "with one sheet only the first is said");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
