// water_flow_tell.h: THE WATER'S FLOW, MEASURED: how much water passes from the ground under the sky in under the covers, against what a weir would pass.
// Written 2026-12-23 for the AvP port (the rain and snow proof of concept; water under cover).
//
// WHAT WAS SEEN: outdoors the water stood knee high, and a shaft two or three metres wide going down should have carried it away. The yard filled and the rooms under it did not, and no picture says how much water crosses a doorway. So the
// developer's probe (snow_card_draw.cpp AvPxSnowCard_TellWaterFlow) takes the card's water and its flux as they stand, and this file adds them up:
//   - how much water each sheet holds (water_under_cover.h: sheet 0 the ground under the sky, sheet 1 the ground under a cover), and the rain falling now;
//   - every pair of the table of neighbours that joins the two sheets (a way in: a doorway, a deck's edge; a fall: a stair's top): what it passes NOW, from the two
//     cells' flux (what one sends less what the other sends back), in cubic metres a second;
//   - beside it, what a WEIR one cell wide passes for the water standing over the sill between the two (the higher of the two grounds), judged by the height the
//     upper side's water REALLY has, the speed it arrives with counted (a yard that runs at its door is not still water): H is the upper side's water over the sill,
//     v the speed it arrives with (the flow of the pair behind the upper cell, in line, over the water standing at that pair; 0 when it runs away or is not there; held to
//     kAvPxFlowMostArrive), and E = H + v x v / (2 g) the energy height. y is the low side's water over the sill. The weir is FREE when y is at most two thirds of E:
//         Q = 1.705 x L x E^1.5   (metres and seconds: a broad sill, the engineers' round number; 1.7 until 2026-12-24),
//     and DROWNED otherwise: Q = L x y x sqrt(2 g (E - y)), and nothing when y is not under E. The two meet at two thirds of E. The line says which it is.
// A pair that passes far less than its weir is where the water is held; the pairs that would pass the most are listed first.
// Nothing here changes the water: it reads numbers and writes sentences. Pure: no game state, so a test reaches it (tests/water_flow_tell_test.cpp).
// Every number comes from a level or from the card (Tao 3): arrays of another length are refused, a partner that is no place of the map is counted and passed over, a
// number that is no number counts as none, and the list is held to kAvPxFlowMostTold.

#ifndef WATER_FLOW_TELL_H
#define WATER_FLOW_TELL_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)
#include "water_step.h"   // the step's own words for a pair (a wet pair, the drop that excuses it): the measure sorts by them, never by a copy of them
#include "water_taps.h"   // the taps' own sum (After) and what laying them found (Ask, Laid): the tell's lines for them name the cells the pass has

double const kAvPxFlowWeir = 1.705;      // the free weir's number, metres and seconds (a broad sill); the drowned weir meets it where the low side stands at two thirds of E
double const kAvPxFlowGravity = 9810.0;  // mm a second squared
double const kAvPxFlowMostArrive = 10000.0;   // mm a second: the fastest a way in's arriving water is counted at (the card's own ceiling for a pipe)
double const kAvPxFlowWet = 1.0;         // mm: a cell holding at least this is counted wet
double const kAvPxFlowRuns = 0.001;      // m3/s: a pair passing at least this (a litre a second) runs
double const kAvPxFlowHead = 1.0;        // mm: a pair with at least this standing over its sill has a head
int const kAvPxFlowMostTold = 12;        // pairs listed at most
long long const kAvPxFlowMostCells = 1LL << 21;   // the most cells a map has (water_under_cover.h kAvPxUnderCoverMostCells)

// A number from the card: itself, or 0 when it is no number or below 0 (a depth, an outflow)
inline double AvPxFlow_Clean(float value)
{
	return (!IsNaN(value) && value > 0.0f && value < 1.0e12f) ? (double)value : 0.0;
}

// THE CARD'S NUMBERS MADE SOUND AT THE MEASURE'S DOOR. The game is built with /fp:fast, under which a comparison with a none (or an endless number) may come out
// either way, and the pictures read back from the card can hold one (a shader's sum can make it). So each reader copies its lists once through these, and reads
// only the copies: past the door no number is a none or endless, and a plain comparison is safe by construction (avpx/engine/maths/README.md, real_numbers.h).
//   - a cell (four numbers: a ground, its share, what it holds, its height) with any of them no number is no cell: all four 0;
//   - a slot of the table that is no number is none (-1);
//   - a depth or a flow is AvPxFlow_Clean's: itself, or 0 when it is no number or under 0;
//   - any other number (a picture the drawing reads) is itself, or 0 when it is no number
inline std::vector<float> AvPxFlow_SoundCells(std::vector<float> const &cells)
{
	std::vector<float> sound(cells);

	for (size_t c = 0; c + 3u < sound.size(); c += 4u)
	{
		if (!IsRealNumber(sound[c]) || !IsRealNumber(sound[c + 1u]) || !IsRealNumber(sound[c + 2u]) || !IsRealNumber(sound[c + 3u]))
		{
			sound[c] = sound[c + 1u] = sound[c + 2u] = sound[c + 3u] = 0.0f;
		}
	}

	return sound;
}

inline std::vector<float> AvPxFlow_SoundSlots(std::vector<float> const &next)
{
	std::vector<float> sound(next);

	for (float &slot : sound)
	{
		slot = IsRealNumber(slot) ? slot : -1.0f;
	}

	return sound;
}

inline std::vector<float> AvPxFlow_SoundAmounts(std::vector<float> const &amounts)
{
	std::vector<float> sound(amounts);

	for (float &amount : sound)
	{
		amount = (float)AvPxFlow_Clean(amount);
	}

	return sound;
}

inline std::vector<float> AvPxFlow_SoundNumbers(std::vector<float> const &numbers)
{
	std::vector<float> sound(numbers);

	for (float &number : sound)
	{
		number = IsRealNumber(number) ? number : 0.0f;
	}

	return sound;
}

// What the weir's sums made of one pair, for the sentence: the upper side's speed as it was counted (held to kAvPxFlowMostArrive), the energy height E (mm), the low side's
// water over the sill y (mm), and whether the weir is free (y at most two thirds of E) or drowned
struct AvPxFlowWeirRead
{
	double arrive = 0.0, energy = 0.0, lowHead = 0.0;
	bool free = true;
};

// WHAT A WEIR PASSES between two cells side by side, m3/s, over a sill `lengthMm` long: + from A to B. Grounds are y (mm, y grows down), waters depths (mm).
// *headA, *headB: the water standing over the sill on each side, mm. arriveMms: the speed the UPPER side's water arrives with, mm a second (0 for still water; a number that
// is none, or under 0, counts as 0; more than kAvPxFlowMostArrive is held to it). read, if given: what the sums made of it
inline double AvPxFlow_Weir(double groundA, double waterA, double groundB, double waterB, double lengthMm, double arriveMms, double *headA, double *headB,
	AvPxFlowWeirRead *read = nullptr)
{
	double const sill = groundA < groundB ? groundA : groundB;   // the higher ground (the smaller y)
	double const a = fmax(sill - (groundA - waterA), 0.0), b = fmax(sill - (groundB - waterB), 0.0);

	*headA = (!IsNaN(a)) ? a : 0.0;
	*headB = (!IsNaN(b)) ? b : 0.0;

	if (read)
	{
		*read = AvPxFlowWeirRead();
	}

	double const high = fmax(*headA, *headB), low = fmin(*headA, *headB);

	if (IsNaN(high) || !(high > 0.0) || !(high < 1.0e9) || IsNaN(lengthMm) || !(lengthMm > 0.0) || !(lengthMm < 1.0e9))
	{
		return 0.0;
	}

	double const arrive = (!IsNaN(arriveMms) && arriveMms > 0.0) ? fmin(arriveMms, kAvPxFlowMostArrive) : 0.0;
	double const energy = high + arrive * arrive / (2.0 * kAvPxFlowGravity);
	bool const free = low <= energy * (2.0 / 3.0);
	double const lengthM = lengthMm * 0.001;
	double passes = 0.0;

	if (free)
	{
		passes = kAvPxFlowWeir * lengthM * pow(energy * 0.001, 1.5);
	}
	else if (low < energy)
	{
		passes = lengthM * (low * 0.001) * sqrt(2.0 * kAvPxFlowGravity * 0.001 * (energy - low) * 0.001);
	}

	if (read)
	{
		read->arrive = arrive;
		read->energy = energy;
		read->lowHead = low;
		read->free = free;
	}

	return *headA >= *headB ? passes : -passes;
}

// One pair that joins the two sheets
struct AvPxFlowPair
{
	int32_t open = -1, under = -1;   // the cell of the ground under the sky and the cell of the ground under cover (a cell's number: z x cells across + x)
	int openSheet = 0, underSheet = 0;   // and the sheet each lies on
	int side = 0;                    // the side of the open cell the pair is on (+x, -x, +z, -z)
	double groundOpen = 0.0, groundUnder = 0.0, waterOpen = 0.0, waterUnder = 0.0;   // mm
	double headOpen = 0.0, headUnder = 0.0;   // mm standing over the sill on each side
	double flow = 0.0;               // m3/s passing now, + from the open ground in under the cover
	double weir = 0.0;               // m3/s a weir one cell wide passes for those heads and the upper side's arriving speed, the same way round
	AvPxFlowWeirRead weirRead;       // the speed the upper side arrives with (mm/s), the energy height E (mm), the low side's head and free or drowned
	bool upperUnder = false;         // the upper side is the water under the cover (the low side, the one that holds a drowned weir back, is the open ground)
};

// (each number that is told for two kinds of ground: [0] the ground UNDER THE SKY, [1] the ground UNDER COVER. Which a cell is, its own share of the rain
// says (the second number of its cells' picture: nothing under cover; 1 on real ground and under nothing on a ceiling's back, both under the sky), never the
// sheet it lies on: with a sheet a floor the ground under the sky lies on several sheets)
struct AvPxFlowTotals
{
	long long grounds[2] = { 0, 0 };   // cells with a ground of each kind
	long long wet[2] = { 0, 0 };       // of them, holding kAvPxFlowWet or more
	double volume[2] = { 0.0, 0.0 };   // m3 of water on each kind
	double deepest[2] = { 0.0, 0.0 };  // mm
	double rain = 0.0;                 // m3/s the rain is made at now, on the open ground that has sky over it (a cell's share of 0 or more)
	long long rainCells = 0;           // the cells of REAL GROUND the rain is made on: open ground with a share over nothing
	long long backs = 0;               // the cells that are the BACKS OF CEILINGS: open ground whose share is under nothing (no rain is made on them; what reaches one drains)
	double backVolume = 0.0;           // m3 standing on those cells (part of volume[0])
	double backDrain = 0.0;            // m3/s the backs let through now (what drains from them): their water x (1 - what a step leaves) x their area / the step's seconds
	long long pairs = 0;               // pairs joining a ground under the sky and a ground under cover
	long long broken = 0;              // partners that are no place of the map, or whose partner back is another place (passed over)
	long long withHead = 0;            // pairs with water standing over their sill
	long long running = 0;             // pairs passing kAvPxFlowRuns or more, either way
	double flowIn = 0.0, flowOut = 0.0;   // m3/s passing now, in under the cover and out from under it
	double weirIn = 0.0, weirOut = 0.0;   // m3/s the weirs would pass, each way
	std::vector<AvPxFlowPair> most;    // the pairs whose weir or flow is the largest, the largest first, kAvPxFlowMostTold at most
	// THE FALLS OF THEIR OWN (water_under_cover.h MORE FALLS THAN A FOOT HAS SIDES; a slot written -(place + 2)): one way, never back up
	long long ownFalls = 0;            // how many the table holds
	long long ownFallsDrowned = 0;     // of them, the low cell's water stands over the high cell's GROUND: a pair there would be passing water back up
	double ownFallsHeldBack = 0.0;     // m3 standing at those feet over the high cells' grounds: the water a fall of its own cannot give back
	double ownFallsPass = 0.0;         // m3/s the falls of their own pass now
	// DEEP WATER THAT DOES NOT LIE FLAT (the yardstick for a zigzag on a pool: water_step.h): pairs standing in ONE water (the lower one's surface is over the
	// higher one's ground, so nothing but the water's own motion holds them apart), both cells kAvPxFlowPoolDeep or more deep
	long long poolPairs = 0;           // how many such pairs
	long long roughPairs = 0;          // of them, with their two surfaces more than kAvPxFlowRoughApart apart
	double roughMost = 0.0;            // mm: the most any pair's two surfaces are apart
	long long roughFast = 0;           // of the rough pairs, those whose water runs faster than kAvPxFlowTorrent of its own wave's speed: A TORRENT, not a pool. Water
	                                   // faster than its wave down a stepped bed stands apart by itself, and the step does not flatten it (water_step.h)
	// WHY THE REST STAND APART, by the step's own cases (water_step.h AvPxStep_Pair, the weighting that makes a pool lie flat), each rough pair under the FIRST
	// that holds: fast (above); then
	long long roughNotInLine = 0;      // the pair before it or the pair after it in line is no wet pair (an end, a fall, a dry cell): the weighting is never laid there
	long long roughExcused = 0;        // in line and slow, but excused by its own drop (over kAvPxStepCalmDrop) because it does not run against BOTH pairs in line
	long long roughWeighted = 0;       // in line, slow, and weighted (it runs against both pairs in line): it stands apart all the same
};

double const kAvPxFlowPoolDeep = 500.0;     // mm (ours): a pool deep enough that a step of its surface is no ripple
double const kAvPxFlowRoughApart = 100.0;   // mm (ours): two cells of one pool this far apart are not lying flat
double const kAvPxFlowTorrent = 0.5;        // (ours) of the wave's speed, the square root of gravity x the depth: water running faster than this is told as a torrent

// WHAT THE CARD HOLDS AND WAS SENT, A LIST A SHEET (water_tall.h; one sheet for a level with no cover). cells: four numbers a cell (first: 1 where the cell has
// a ground on that sheet; second: its share of the rain; fourth: its ground's y); next: the table of neighbours as the game makes it, four a cell (a place's
// number, sheet x cells + cell; under 0 for none; -(place + 2) for a fall of its own); water: each cell's water, mm; flux: what each cell sent toward +x, -x,
// +z, -z in the last step, mm of depth, four a cell
struct AvPxFlowSheets
{
	std::vector<std::vector<float> > cells, next, water, flux;
};

int const kAvPxFlowMostSheets = 8;   // ours: as the tall picture's

// (the lists are whole: one to eight sheets, each list of each sheet the map's size. next may be left out of the place's lines: withTable false)
inline bool AvPxFlow_SheetsFit(AvPxFlowSheets const &s, size_t count, bool withTable)
{
	size_t const sheets = s.cells.size();

	if (sheets < 1u || sheets > (size_t)kAvPxFlowMostSheets || s.water.size() != sheets || s.flux.size() != sheets || (withTable && s.next.size() != sheets))
	{
		return false;
	}

	for (size_t k = 0; k < sheets; k++)
	{
		if (s.cells[k].size() != count * 4u || s.water[k].size() != count || s.flux[k].size() != count * 4u || (withTable && s.next[k].size() != count * 4u))
		{
			return false;
		}
	}

	return true;
}

// THE SHEETS MADE SOUND AT THE DOOR: each list of each sheet through its own helper above (cells, the table, the water, the flow)
inline AvPxFlowSheets AvPxFlow_SoundSheets(AvPxFlowSheets const &s)
{
	AvPxFlowSheets sound;

	for (std::vector<float> const &one : s.cells) { sound.cells.push_back(AvPxFlow_SoundCells(one)); }
	for (std::vector<float> const &one : s.next) { sound.next.push_back(AvPxFlow_SoundSlots(one)); }
	for (std::vector<float> const &one : s.water) { sound.water.push_back(AvPxFlow_SoundAmounts(one)); }
	for (std::vector<float> const &one : s.flux) { sound.flux.push_back(AvPxFlow_SoundAmounts(one)); }
	return sound;
}

// (whether a cell's ground lies under cover: its share of the rain is nothing. Read past the door, where a share is always a number)
inline bool AvPxFlow_UnderCover(float share)
{
	return share >= -0.5f && share <= 0.5f;
}

// A PLACE'S OWN NUMBERS, read from the lists (a place: sheet x cells + cell; the lists are whole: AvPxFlow_SheetsFit with the table), for the measure and for the water body's budget
// beside it, so that both read a place, a partner and a partner's naming back the one way. count: the cells of a sheet
struct AvPxFlowReader
{
	AvPxFlowSheets const &s;
	size_t count, places;

	AvPxFlowReader(AvPxFlowSheets const &sheets, size_t cells) : s(sheets), count(cells), places(cells * sheets.cells.size()) {}

	bool has(size_t place) const { return s.cells[place / count][(place % count) * 4u] > 0.5f; }
	float shareOf(size_t place) const { return s.cells[place / count][(place % count) * 4u + 1u]; }
	double groundOf(size_t place) const { return (double)s.cells[place / count][(place % count) * 4u + 3u]; }
	double waterOf(size_t place) const { return AvPxFlow_Clean(s.water[place / count][place % count]); }
	double sentOf(size_t place, int side) const { return AvPxFlow_Clean(s.flux[place / count][(place % count) * 4u + (size_t)side]); }
	float slotOf(size_t place, int side) const { return s.next[place / count][(place % count) * 4u + (size_t)side]; }

	// the PARTNER a slot names (a pair, both ways): a whole place of the map; else (none, a fall of its own, a number that is no place) not one
	bool partnerOf(size_t place, int side, size_t *partner) const
	{
		float const slot = slotOf(place, side);

		if (IsNaN(slot) || !(slot >= 0.0f) || !(slot < (float)places))
		{
			return false;
		}

		*partner = (size_t)(slot + 0.5f);
		return *partner < places;
	}

	// whether the partner names the place back on its opposite side
	bool namesBack(size_t partner, int back, size_t place) const
	{
		float const named = slotOf(partner, back);

		return IsRealNumber(named) && fabs((double)named - (double)place) < 0.5;   // (a slot that is no number names nobody: told by its bits)
	}
};

// THE MEASURE. cellMm: a cell's side; stepSeconds: a step's length; rainPerStep: mm a step adds where the share is 1; backKeeps: what the back of a ceiling
// keeps of its water over one step (1: nothing drains; a number that is none counts as 1). False, and nothing measured, when a size is not the map's
inline bool AvPxFlow_Measure(int cellsX, int cellsZ, double cellMm, double stepSeconds, double rainPerStep, double backKeeps, AvPxFlowSheets const &sIn, AvPxFlowTotals *out)
{
	*out = AvPxFlowTotals();

	// (THE DOOR: the card's numbers made sound once, here: past this line none of them is a none or endless, so the plain comparisons below are safe)
	AvPxFlowSheets const s = AvPxFlow_SoundSheets(sIn);

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || IsNaN(cellMm) || !(cellMm > 0.0) || !(cellMm < 1.0e6) || IsNaN(stepSeconds) || !(stepSeconds > 0.0) || !(stepSeconds < 1.0e3))
	{
		return false;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ;

	if (!AvPxFlow_SheetsFit(s, count, true))
	{
		return false;
	}

	size_t const sheets = s.cells.size(), places = count * sheets;
	double const cellM2 = cellMm * cellMm * 1.0e-6;                 // a cell's floor, m2
	double const perStep = cellM2 * 0.001 / stepSeconds;           // mm of depth a step, as m3/s
	double const rain = (!IsNaN(rainPerStep) && rainPerStep > 0.0 && rainPerStep < 1.0e6) ? rainPerStep : 0.0;
	double const keeps = (!IsNaN(backKeeps) && backKeeps >= 0.0 && backKeeps <= 1.0) ? backKeeps : 1.0;
	std::vector<AvPxFlowPair> all;

	// a place's own numbers (a place: sheet x cells + cell)
	AvPxFlowReader const reader(s, count);
	auto has = [&](size_t place) { return reader.has(place); };
	auto shareOf = [&](size_t place) { return reader.shareOf(place); };
	auto groundOf = [&](size_t place) { return reader.groundOf(place); };
	auto waterOf = [&](size_t place) { return reader.waterOf(place); };
	auto sentOf = [&](size_t place, int side) { return reader.sentOf(place, side); };
	auto slotOf = [&](size_t place, int side) { return reader.slotOf(place, side); };
	auto partnerOf = [&](size_t place, int side, size_t *partner) { return reader.partnerOf(place, side, partner); };
	auto namesBack = [&](size_t partner, int back, size_t place) { return reader.namesBack(partner, back, place); };

	// THE SPEED THE UPPER CELL'S WATER ARRIVES WITH, mm a second: the place u is the upper side of a pair whose other side lies toward dir; the pair behind it,
	// across its far side (the neighbour toward dir ^ 1), sends in toward dir: its flow, what that neighbour sends toward u less what u sends back, over the
	// water standing at that pair (the higher surface less the higher ground). 0 when there is no such neighbour (none, no ground, a partner back that is another place),
	// when it runs away (less than nothing arrives) or when no water stands there; held to kAvPxFlowMostArrive
	auto arrival = [&](size_t u, int dir) -> double
	{
		size_t b = 0;

		if (!partnerOf(u, dir ^ 1, &b) || !has(b) || !namesBack(b, dir, u))
		{
			return 0.0;
		}

		double const groundU = groundOf(u), groundB = groundOf(b), waterU = waterOf(u), waterB = waterOf(b);
		double const sentIn = sentOf(b, dir), sentBack = sentOf(u, dir ^ 1);
		double const standing = fmax(fmin(groundU, groundB) - fmin(groundU - waterU, groundB - waterB), 0.0);
		double const net = sentIn - sentBack;

		if (IsNaN(net) || !(net > 0.0) || IsNaN(standing) || !(standing > 0.0))
		{
			return 0.0;
		}

		double const speed = net * cellMm / stepSeconds / standing;
		return (!IsNaN(speed) && speed > 0.0) ? fmin(speed, kAvPxFlowMostArrive) : 0.0;
	};

	// (the cells in the order they always were: each cell, then each of its sheets, so every sum adds in the order it always added)
	for (size_t c = 0; c < count; c++)
	{
		for (size_t sheet = 0; sheet < sheets; sheet++)
		{
			size_t const place = sheet * count + c;

			if (has(place))
			{
				int const kind = AvPxFlow_UnderCover(shareOf(place)) ? 1 : 0;
				double const water = waterOf(place);

				out->grounds[kind]++;
				out->wet[kind] += water >= kAvPxFlowWet ? 1 : 0;
				out->volume[kind] += water * 0.001 * cellM2;
				out->deepest[kind] = water > out->deepest[kind] ? water : out->deepest[kind];
				out->rain += kind == 0 ? AvPxFlow_Clean(shareOf(place)) * rain * perStep : 0.0;

				if (kind == 0)
				{
					bool const back = shareOf(place) < 0.0f;   // (a share that is no number is neither)

					out->rainCells += AvPxFlow_Clean(shareOf(place)) > 0.0 ? 1 : 0;
					out->backs += back ? 1 : 0;
					out->backVolume += back ? water * 0.001 * cellM2 : 0.0;
					out->backDrain += back ? water * 0.001 * cellM2 * (1.0 - keeps) / stepSeconds : 0.0;
				}
			}
		}

		for (size_t sheet = 0; sheet < sheets; sheet++)
		{
			size_t const place = sheet * count + c;

			if (!has(place))
			{
				continue;
			}

			// DEEP WATER THAT DOES NOT LIE FLAT: each pair once, toward +x and +z, whichever sheet the partner is on
			for (int side = 0; side < 4; side += 2)
			{
				size_t n = 0;

				if (!partnerOf(place, side, &n) || !has(n) || !namesBack(n, side ^ 1, place))
				{
					continue;
				}

				double const groundHere = groundOf(place), groundThere = groundOf(n), surfaceHere = groundHere - waterOf(place), surfaceThere = groundThere - waterOf(n);
				// one water: the lower surface (the larger y) is over the higher ground (the smaller y)
				bool const oneWater = fmax(surfaceHere, surfaceThere) < fmin(groundHere, groundThere);

				if (oneWater && waterOf(place) >= kAvPxFlowPoolDeep && waterOf(n) >= kAvPxFlowPoolDeep)
				{
					double const apart = fabs(surfaceHere - surfaceThere);

					// how fast the water runs through the pair: its net flow (mm of depth a step, a cell wide) over the water standing at the pair, the upper
					// surface over the higher ground; against the speed of a wave on water that deep
					double const standing = fmin(groundHere, groundThere) - fmin(surfaceHere, surfaceThere);
					double const speed = standing > 0.0 ? fabs(sentOf(place, side) - sentOf(n, side ^ 1)) * cellMm / stepSeconds / standing : 0.0;
					double const wave = standing > 0.0 ? sqrt(9810.0 * standing) : 0.0;   // mm a second (gravity 9810 mm/s2)

					out->poolPairs++;
					out->roughMost = apart > out->roughMost ? apart : out->roughMost;

					if (apart > kAvPxFlowRoughApart)
					{
						// THE PAIRS IN LINE, as the card's flux pass takes them: the pair across this place's other side, and the pair across the partner's far
						// side; each a wet pair or not by the step's own asking, and its flow in the last step the same way round as this pair's
						auto cellOf = [&](size_t at) { AvPxStepCell cell; cell.ground = (float)groundOf(at); cell.depth = (float)waterOf(at); cell.has = has(at); return cell; };
						size_t behind = 0, ahead = 0;
						bool const isBehind = partnerOf(place, side ^ 1, &behind) && has(behind), isAhead = partnerOf(n, side, &ahead) && has(ahead);
						bool const inLine = isBehind && isAhead && AvPxStep_WetPair(cellOf(behind), cellOf(place)) && AvPxStep_WetPair(cellOf(n), cellOf(ahead));
						double const q = sentOf(place, side) - sentOf(n, side ^ 1);
						double const before = isBehind ? sentOf(behind, side) - sentOf(place, side ^ 1) : 0.0, after = isAhead ? sentOf(n, side) - sentOf(ahead, side ^ 1) : 0.0;
						bool const against = q * before < 0.0 && q * after < 0.0;

						out->roughPairs++;

						if (speed > kAvPxFlowTorrent * wave)
						{
							out->roughFast++;
						}
						else if (!inLine)
						{
							out->roughNotInLine++;
						}
						else if (!against && apart >= (double)kAvPxStepCalmDrop)
						{
							out->roughExcused++;
						}
						else
						{
							out->roughWeighted++;
						}
					}
				}
			}

			// THE FALLS OF THEIR OWN from this place: a slot written -(place + 2)
			for (int side = 0; side < 4; side++)
			{
				float const slot = slotOf(place, side);

				if (IsNaN(slot) || !(slot <= -2.0f) || !(slot > -(float)places - 2.5f))
				{
					continue;
				}

				size_t const foot = (size_t)(-(slot + 2.0f) + 0.5f);

				if (foot >= places || !has(foot))
				{
					out->broken++;
					continue;
				}

				double const over = groundOf(place) - (groundOf(foot) - waterOf(foot));   // how far the foot's surface stands over this place's ground (y grows down)

				out->ownFalls++;
				out->ownFallsPass += sentOf(place, side) * perStep;

				if (over > 0.0)
				{
					out->ownFallsDrowned++;
					out->ownFallsHeldBack += over * 0.001 * cellM2;
				}
			}

			if (sheets < 2u || AvPxFlow_UnderCover(shareOf(place)))
			{
				continue;
			}

			// a place under the sky: its pairs with a ground under cover
			for (int side = 0; side < 4; side++)
			{
				float const slot = slotOf(place, side);

				if (IsNaN(slot) || !(slot >= 0.0f))   // none, a fall of its own, or a number that is none
				{
					continue;
				}

				if (IsNaN(slot) || !(slot < (float)places))
				{
					out->broken++;
					continue;
				}

				size_t const under = (size_t)(slot + 0.5f);
				int const back = side ^ 1;

				if (under >= places || !AvPxFlow_UnderCover(shareOf(under)))   // (a partner under the sky: no pair between the two kinds)
				{
					continue;
				}

				if (!has(under) || !namesBack(under, back, place))
				{
					out->broken++;
					continue;
				}

				AvPxFlowPair pair;
				pair.open = (int32_t)c;
				pair.openSheet = (int)sheet;
				pair.under = (int32_t)(under % count);
				pair.underSheet = (int)(under / count);
				pair.side = side;
				pair.groundOpen = groundOf(place);
				pair.groundUnder = groundOf(under);
				pair.waterOpen = waterOf(place);
				pair.waterUnder = waterOf(under);
				pair.flow = (sentOf(place, side) - sentOf(under, back)) * perStep;
				// the heads first (no speed yet), to know which side is the upper, then the speed it arrives with and the weir for that
				AvPxFlow_Weir(pair.groundOpen, pair.waterOpen, pair.groundUnder, pair.waterUnder, cellMm, 0.0, &pair.headOpen, &pair.headUnder);

				double const arrives = pair.headOpen >= pair.headUnder ? arrival(place, side) : arrival(under, side ^ 1);

				pair.weir = AvPxFlow_Weir(pair.groundOpen, pair.waterOpen, pair.groundUnder, pair.waterUnder, cellMm, arrives, &pair.headOpen, &pair.headUnder, &pair.weirRead);
				pair.upperUnder = pair.headOpen < pair.headUnder;

				out->pairs++;
				out->withHead += (pair.headOpen >= kAvPxFlowHead || pair.headUnder >= kAvPxFlowHead) ? 1 : 0;
				out->running += fabs(pair.flow) >= kAvPxFlowRuns ? 1 : 0;
				out->flowIn += pair.flow > 0.0 ? pair.flow : 0.0;
				out->flowOut += pair.flow < 0.0 ? -pair.flow : 0.0;
				out->weirIn += pair.weir > 0.0 ? pair.weir : 0.0;
				out->weirOut += pair.weir < 0.0 ? -pair.weir : 0.0;
				all.push_back(pair);
			}
		}
	}

	auto size = [](AvPxFlowPair const &p) { return fmax(fabs(p.flow), fabs(p.weir)); };

	std::stable_sort(all.begin(), all.end(), [&](AvPxFlowPair const &a, AvPxFlowPair const &b) { return size(a) > size(b); });

	if (all.size() > (size_t)kAvPxFlowMostTold)
	{
		all.resize((size_t)kAvPxFlowMostTold);
	}

	out->most = all;
	return true;
}

// a number as text with `places` after the point (a number that is none as 0)
inline std::string AvPxFlow_Number(double value, int places)
{
	char text[64];

	snprintf(text, sizeof(text), "%.*f", places < 0 ? 0 : (places > 6 ? 6 : places), (!IsNaN(value) && fabs(value) < 1.0e15) ? value : 0.0);
	return std::string(text);
}

// THE MEASURE AS SENTENCES, for the log. originX, originZ: the world's x and z of the map's low corner, so that each pair is said by the place to stand on
inline std::vector<std::string> AvPxFlow_Lines(AvPxFlowTotals const &t, int cellsX, double cellMm, double originX, double originZ)
{
	std::vector<std::string> lines;
	char const *const sides[4] = { "+x", "-x", "+z", "-z" };

	lines.push_back("AvPx water flow: under the sky " + AvPxFlow_Number(t.volume[0], 1) + " m3 on " + std::to_string(t.wet[0]) + " wet cells of " + std::to_string(t.grounds[0])
		+ " (the deepest " + AvPxFlow_Number(t.deepest[0], 0) + " mm), rain " + AvPxFlow_Number(t.rain, 2) + " m3/s on " + std::to_string(t.rainCells) + " cells of real ground; under cover "
		+ AvPxFlow_Number(t.volume[1], 1) + " m3 on " + std::to_string(t.wet[1]) + " wet cells of " + std::to_string(t.grounds[1]) + " (the deepest " + AvPxFlow_Number(t.deepest[1], 0) + " mm)");
	lines.push_back("AvPx water flow: " + std::to_string(t.backs) + " cells are the backs of ceilings: " + AvPxFlow_Number(t.backVolume, 1) + " m3 stand on them (of the "
		+ AvPxFlow_Number(t.volume[0], 1) + " m3 under the sky), and the backs let through " + AvPxFlow_Number(t.backDrain, 3) + " m3/s");
	lines.push_back("AvPx water flow: " + std::to_string(t.pairs) + " pairs join the two (the ways in and the falls): " + std::to_string(t.withHead) + " with water over their sill, "
		+ std::to_string(t.running) + " passing a litre a second or more; passing now " + AvPxFlow_Number(t.flowIn, 3) + " m3/s in under the cover and " + AvPxFlow_Number(t.flowOut, 3)
		+ " out; weirs one cell wide would pass " + AvPxFlow_Number(t.weirIn, 3) + " in and " + AvPxFlow_Number(t.weirOut, 3) + " out for the same water; "
		+ std::to_string(t.broken) + " partners that are no pair passed over");

	if (t.poolPairs > 0)
	{
		lines.push_back("AvPx water flow: deep water: " + std::to_string(t.poolPairs) + " pairs of cells stand in one water, both " + AvPxFlow_Number(kAvPxFlowPoolDeep, 0) + " mm deep or more; "
			+ std::to_string(t.roughPairs) + " of them with their surfaces more than " + AvPxFlow_Number(kAvPxFlowRoughApart, 0) + " mm apart, the most " + AvPxFlow_Number(t.roughMost, 0) + " mm (a pool lies flat: these do not); "
			+ std::to_string(t.roughFast) + " of those run faster than half their own wave's speed (a torrent, not a pool); of the rest, " + std::to_string(t.roughNotInLine)
			+ " are not in line (the pair before or after is an end, a fall or dry: the step lays no weighting there), " + std::to_string(t.roughExcused)
			+ " are in line and slow but excused by their own drop (they do not run against both pairs in line), " + std::to_string(t.roughWeighted) + " are weighted and stand apart all the same");
	}

	if (t.ownFalls > 0)
	{
		lines.push_back("AvPx water flow: " + std::to_string(t.ownFalls) + " falls of their own (a floor whose water falls onto a floor that has another partner on that side: one way) pass "
			+ AvPxFlow_Number(t.ownFallsPass, 3) + " m3/s now; at " + std::to_string(t.ownFallsDrowned) + " of them the water at the foot stands over the high floor, which a fall of its own cannot give back: "
			+ AvPxFlow_Number(t.ownFallsHeldBack, 2) + " m3 held back");
	}

	for (AvPxFlowPair const &p : t.most)
	{
		int const ox = cellsX > 0 ? (int)(p.open % cellsX) : 0, oz = cellsX > 0 ? (int)(p.open / cellsX) : 0;

		lines.push_back("AvPx water flow: pair at " + AvPxFlow_Number(originX + ((double)ox + 0.5) * cellMm, 0) + " " + AvPxFlow_Number(originZ + ((double)oz + 0.5) * cellMm, 0)
			+ " (x, z; cell " + std::to_string(ox) + " " + std::to_string(oz) + ") toward " + sides[p.side & 3] + ": open ground y " + AvPxFlow_Number(p.groundOpen, 0) + " holds "
			+ AvPxFlow_Number(p.waterOpen, 0) + " mm, ground under cover y " + AvPxFlow_Number(p.groundUnder, 0) + " holds " + AvPxFlow_Number(p.waterUnder, 0) + " mm; over the sill "
			+ AvPxFlow_Number(p.headOpen, 0) + " and " + AvPxFlow_Number(p.headUnder, 0) + " mm; passes " + AvPxFlow_Number(p.flow, 3) + " m3/s; its water stands "
			+ AvPxFlow_Number(fmax(p.headOpen, p.headUnder), 0) + " mm over the sill and arrives at " + AvPxFlow_Number(p.weirRead.arrive, 0) + " mm/s: "
			+ AvPxFlow_Number(p.weirRead.energy, 0) + " mm of height; "
			+ (p.weirRead.free ? "a free weir of that passes " : "drowned by the " + AvPxFlow_Number(p.weirRead.lowHead, 0) + (p.upperUnder ? " mm on the low side, it passes " : " mm inside, it passes ")) + AvPxFlow_Number(p.weir, 3)
			+ " m3/s (+ in under the cover)");
	}

	return lines;
}

// THE TAPS AT THE TELL'S OWN INSTANT, AS SENTENCES (water_taps.h): one line for each source, one for each drain, in the order the level lists them (k from 1 in each kind), and one balance line.
// Every number is taken from the copy of the card's water the tell already took (`sheets`), at "measured after N steps", and every rate is a second of THE WATER'S time (its step's seconds: with
// -rendercardclock=N that is not a real second).
//   A source: C cells (the cells that have a ground and the ones under its shape that have none), R mm/s each; P is what the pass really puts in a step over the step's seconds: for each cell that
//   pours, what the cell has room for of R x the step (AvPxWaterTaps::After, the pass's own sum), as m3/s.
//   A drain: C cells, H the water standing in them now, TOOK what the pass took in the last step, T what it could take now from what stands above its line, M the most it could take (R x its cells). The water the copy holds is what is left AFTER the take, so a
//   drain that keeps up stands exactly at the line it leaves (the cell's ground less the drain's height) and the copy holds nothing more to take: T is read from the flux copy instead, as the NET ARRIVAL
//   at the cell in the last step (what its neighbours sent to it by the table of neighbours, less what it sent out), the part of it the pass takes: TOOK. A cell standing above its line was held to R x the step
//   (it took that); a cell standing at its line took what arrived, at most R x the step; a cell standing under its line took nothing (the pass takes only above the line). AT its line means within
//   kLineTolerance of it: the water is a number of the card's own, and the pass leaves it as the sum comes out.
// WHICH CELLS: the tap's own `places`, the very list the taps' picture is made from (AvPxWaterTaps::Lay), never a second choice of cells or of floor made here.
// THE BALANCE: G = S - D, what the taps add to the water each second; V is the water under the sky and under cover now (the totals) less the last tell's, kept in `memory`; the line states both rates and
// judges nothing (they agree only when the water is steady). A tell after another map's version or at fewer steps than the one before (the card started again) has no tell before it.
// THE BALANCE counts the water as the pass does, each cell once: where taps share a cell the pass adds their rates and keeps the lower height of the drains (AvPxWaterTaps::Lay), and takes from the water after the
// sources; so S and D are the pass's own After summed over the picture's cells, not the sums of the lines above (two drains on one cell would each count the same water). The balance line says how many cells
// are under more than one tap.
// Nothing is said for a level with no taps, for a list of cells that is not the taps' list, or for sheets and a map that do not fit. A place past the map is passed over.
double const kAvPxFlowLineTolerance = 0.01;   // mm (ours): how near a drain's line a cell's water must stand to count as AT it (a float of the card at 1 m is near 0.0001 mm)

struct AvPxFlowTapMemory
{
	bool had = false;
	unsigned version = 0;     // the card's map version at the last tell
	long long steps = 0;      // the card's steps at the last tell
	double volume = 0.0;      // m3 under the sky and under cover at the last tell
};

inline std::vector<std::string> AvPxFlow_TapLines(int cellsX, int cellsZ, double cellMm, double stepSeconds, long long steps, unsigned mapVersion, AvPxFlowSheets const &sIn, AvPxFlowTotals const &totals,
	std::vector<AvPxWaterTaps::Ask> const &asked, std::vector<AvPxWaterTaps::Laid> const &laid, AvPxFlowTapMemory *memory)
{
	std::vector<std::string> lines;

	if (asked.empty() || laid.size() != asked.size() || !memory || cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || IsNaN(cellMm) || !(cellMm > 0.0) || !(cellMm < 1.0e6)
		|| IsNaN(stepSeconds) || !(stepSeconds > 0.0) || !(stepSeconds < 1.0e3))
	{
		return lines;
	}

	AvPxFlowSheets const s = AvPxFlow_SoundSheets(sIn);
	size_t const count = (size_t)cellsX * (size_t)cellsZ;

	if (!AvPxFlow_SheetsFit(s, count, false))
	{
		return lines;
	}

	double const cellM2 = cellMm * cellMm * 1.0e-6;             // a cell's floor, m2
	double const mmToM3PerSecond = cellM2 * 0.001 / stepSeconds;   // mm of depth in a step, as m3/s
	double const mmToM3 = cellM2 * 0.001;
	int sourceNumber = 0, drainNumber = 0;

	// THE NET ARRIVAL AT EACH PLACE in the last step, mm of depth: what the cells' sends reached it by the table of neighbours (a way: the place named; a fall of its own: -(place + 2)), less what it sent out.
	// Only worked out when the copy has the table; with none nothing arrives
	size_t const places = count * s.cells.size();
	std::vector<double> netArrival(places, 0.0);

	if (AvPxFlow_SheetsFit(s, count, true))
	{
		for (size_t place = 0; place < places; place++)
		{
			for (size_t side = 0; side < 4u; side++)
			{
				double const sent = (double)s.flux[place / count][(place % count) * 4u + side];
				float const slot = s.next[place / count][(place % count) * 4u + side];
				double to = -1.0;

				if (!(sent > 0.0))
				{
					continue;
				}

				netArrival[place] -= sent;

				if (slot >= 0.0f)
				{
					to = (double)slot + 0.5;
				}
				else if (slot <= -2.0f)
				{
					to = -(double)slot - 2.0 + 0.5;
				}

				if (to >= 0.0 && to < (double)places)
				{
					netArrival[(size_t)to] += sent;
				}
			}
		}
	}

	// what the pass TOOK of a place in the last step, mm of depth: rate (mm/s the drains on it ask, together) and lineY (the lowest drain's height, y down) as the picture holds them, and extraIn mm that the
	// sources on it put in the same step. Above the line it leaves the pass took its most; at the line, what arrived (at most its most); under the line, nothing
	auto tookAt = [&](size_t place, double rate, double lineY, double extraIn)
	{
		size_t const sheet = place / count, cell = place % count;
		double const ground = (double)s.cells[sheet][cell * 4u + 3u], water = (double)s.water[sheet][cell];
		double const over = ground - lineY;
		double const line = (over >= 0.0 && over < 1.0e30) ? over : 0.0;   // (the pass's own: a drain at or under the ground leaves nothing standing)
		double const most = std::min(std::max(rate, 0.0), AvPxWaterTaps::kTapMostMmASecond) * stepSeconds;
		double const within = std::max(kAvPxFlowLineTolerance, line * 1.0e-6);

		if (water > line + within)
		{
			return most;
		}

		if (water < line - within)
		{
			return 0.0;
		}

		return std::min(most, std::max(netArrival[place] + extraIn, 0.0));
	};

	// what each cell under a tap is asked, all the taps on it together (the picture's own numbers: a place is sheet x cells + cell)
	struct JointCell
	{
		double pours = 0.0, takes = 0.0, drainY = 0.0;   // mm a second a source adds, mm a second a drain takes at most, the drain's height (y down)
		bool drains = false;
		int taps = 0;                                    // how many taps have the cell
	};
	std::map<size_t, JointCell> joined;

	for (size_t t = 0; t < asked.size(); t++)
	{
		AvPxWaterTaps::Ask const &tap = asked[t];
		AvPxWaterTaps::Laid const &found = laid[t];
		bool const isDrain = tap.kind == AvPxWaterTaps::kDrain;
		long long counted = 0;
		double putIn = 0.0, held = 0.0, could = 0.0, took = 0.0;   // mm summed over the cells, then as m3 or m3/s

		for (size_t const place : found.places)
		{
			if (place / count >= s.cells.size())
			{
				continue;   // (a place past the map's sheets is passed over)
			}

			size_t const sheet = place / count, cell = place % count;
			double const most = (double)s.cells[sheet][cell * 4u + 2u], ground = (double)s.cells[sheet][cell * 4u + 3u], water = (double)s.water[sheet][cell];
			double const standing = AvPxWaterTaps::After(water, ground, most, 0.0, 0.0, 0.0, false, stepSeconds);   // what the cell holds, kept to what it can

			counted++;

			JointCell &joint = joined[place];   // (the picture's own cell: the rates added, the lower height of the drains kept, as Lay lays them)

			joint.taps++;

			if (isDrain)
			{
				joint.takes = std::min(joint.takes + found.mmASecond, AvPxWaterTaps::kTapMostMmASecond);
				joint.drainY = joint.drains ? std::max(joint.drainY, tap.y) : tap.y;
				joint.drains = true;
			}
			else
			{
				joint.pours = std::min(joint.pours + found.mmASecond, AvPxWaterTaps::kTapMostMmASecond);
			}

			if (isDrain)
			{
				held += water;
				could += standing - AvPxWaterTaps::After(water, ground, most, 0.0, found.mmASecond, tap.y, true, stepSeconds);
				took += tookAt(place, found.mmASecond, tap.y, 0.0);
			}
			else
			{
				putIn += AvPxWaterTaps::After(water, ground, most, found.mmASecond, 0.0, 0.0, false, stepSeconds) - standing;
			}
		}

		std::string const where = AvPxFlow_Number(tap.x, 0) + " " + AvPxFlow_Number(tap.y, 0) + " " + AvPxFlow_Number(tap.z, 0) + " (x, y, z)";

		if (isDrain)
		{
			double const most = found.mmASecond * (double)counted * cellM2 * 0.001;   // m3/s, R mm/s over its cells

			drainNumber++;
			lines.push_back("AvPx water flow: drain " + std::to_string(drainNumber) + " at " + where + ": its " + std::to_string(counted) + " cells hold " + AvPxFlow_Number(held * mmToM3, 3) + " m3 now; in the last step it took "
				+ AvPxFlow_Number(took * mmToM3PerSecond, 3) + " m3/s; it could take " + AvPxFlow_Number(could * mmToM3PerSecond, 3) + " m3/s now from what stands above its line (at most " + AvPxFlow_Number(most, 3) + " m3/s: " + AvPxFlow_Number(found.mmASecond, 2) + " mm/s each)");
		}
		else
		{
			sourceNumber++;
			lines.push_back("AvPx water flow: source " + std::to_string(sourceNumber) + " at " + where + ": pours " + AvPxFlow_Number(putIn * mmToM3PerSecond, 3) + " m3/s on " + std::to_string(counted + found.noGround)
				+ " cells (" + AvPxFlow_Number(found.mmASecond, 2) + " mm/s each), " + std::to_string(found.noGround) + " of them with no ground at or under it (those pour nothing)");
		}
	}

	// the pass's own sums over the picture: each cell once. What the sources put in, then what the drains take from the water after them
	double poured = 0.0, taken = 0.0;
	long long shared = 0;

	for (std::map<size_t, JointCell>::const_iterator it = joined.begin(); it != joined.end(); ++it)
	{
		size_t const sheet = it->first / count, cell = it->first % count;
		JointCell const &joint = it->second;
		double const most = (double)s.cells[sheet][cell * 4u + 2u], ground = (double)s.cells[sheet][cell * 4u + 3u], water = (double)s.water[sheet][cell];
		double const had = AvPxWaterTaps::After(water, ground, most, 0.0, 0.0, 0.0, false, stepSeconds);
		double const afterSources = AvPxWaterTaps::After(water, ground, most, joint.pours, 0.0, 0.0, false, stepSeconds);

		poured += (afterSources - had) * mmToM3PerSecond;
		taken += (joint.drains ? tookAt(it->first, joint.takes, joint.drainY, joint.pours * stepSeconds) : 0.0) * mmToM3PerSecond;
		shared += joint.taps > 1 ? 1 : 0;
	}

	double const volume = totals.volume[0] + totals.volume[1];	std::string balance = "AvPx water flow: the taps: sources pour " + AvPxFlow_Number(poured, 3) + " m3/s, drains took " + AvPxFlow_Number(taken, 3) + " m3/s, so the water grows by " + AvPxFlow_Number(poured - taken, 3) + " m3/s now; ";

	if (shared > 0)
	{
		balance += std::to_string(shared) + " cells are under more than one tap: counted once, as the pass does; ";
	}

	if (!memory->had || memory->version != mapVersion || steps < memory->steps)
	{
		balance += "no tell before";
	}
	else
	{
		long long const between = steps - memory->steps;
		double const seconds = (double)between * stepSeconds;

		balance += "since the last tell (" + std::to_string(between) + " steps, " + AvPxFlow_Number(seconds, 1) + " s of the water's time) the water under the sky and under cover grew by " + AvPxFlow_Number(volume - memory->volume, 3) + " m3"
			+ (seconds > 0.0 ? ", " + AvPxFlow_Number((volume - memory->volume) / seconds, 3) + " m3/s" : ", no time having passed");
	}

	lines.push_back(balance);
	memory->had = true;
	memory->version = mapVersion;
	memory->steps = steps;
	memory->volume = volume;
	return lines;
}

// THE SHEETS ONE BY ONE, AS SENTENCES. With the level's own floors a level has up to eight sheets, and AvPxFlow_Lines adds the water by KIND (under the sky, under cover),
// so it cannot say which floor holds what. These lines say it by sheet:
//   - for each sheet: the places with a ground on it, the wet ones (kAvPxFlowWet or more) and the m3 standing on it;
//   - for each pair of the table of neighbours whose two places lie on DIFFERENT sheets: what passes now, worked out as AvPxFlow_Measure works out a pair's flow (what the
//     one place sends toward the other less what the other sends back, mm of depth a step, over the step as m3/s), and added up by the two sheets in the way it runs:
//     "sheet 2 -> sheet 1: N pairs, X m3/s" is the N pairs between those two sheets that pass from sheet 2 to sheet 1 now (a pair passing exactly nothing is in neither
//     way), X their sum. Both ways are told for every two sheets a pair joins. A pair is counted once, from its lower place;
//   - the FALLS OF THEIR OWN (a slot written -(foot + 2): water goes ONE way, from the place to its foot, which can lie on another sheet) whose foot is on another
//     sheet, said beside the pairs of the same two sheets in the same line, "; F falls, Y m3/s": each fall counts, passing or not, and passes what its place sends
//     toward the foot, as the measure's ownFallsPass does. A fall onto a foot on its own sheet is not told;
//   - the pairs and the falls between sheets, and what was passed over: a partner that is no place of the map, a partner with no ground, a fall's foot that is no
//     place or has no ground (as the measure's broken), or a slot its partner does not name back (counted once: from the lower place when the partner names this place on another side, so one bad pair is one;
//     else from the place that holds the slot, which alone can see it).
// Nothing is changed: it reads numbers and writes sentences. The lists as AvPxFlow_Measure takes them, the table too; with another size nothing is said (Tao 3: they
// come from a level and the card, made sound at the door like the measure's).
inline std::vector<std::string> AvPxFlow_SheetLines(int cellsX, int cellsZ, double cellMm, double stepSeconds, AvPxFlowSheets const &sIn)
{
	std::vector<std::string> lines;

	// (THE DOOR: the card's numbers made sound once, here: past this line none of them is a none or endless, so the plain comparisons below are safe)
	AvPxFlowSheets const s = AvPxFlow_SoundSheets(sIn);

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || IsNaN(cellMm) || !(cellMm > 0.0) || !(cellMm < 1.0e6) || IsNaN(stepSeconds) || !(stepSeconds > 0.0) || !(stepSeconds < 1.0e3))
	{
		return lines;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ;

	if (!AvPxFlow_SheetsFit(s, count, true))
	{
		return lines;
	}

	size_t const sheets = s.cells.size(), places = count * sheets;
	double const cellM2 = cellMm * cellMm * 1.0e-6;                 // a cell's floor, m2
	double const perStep = cellM2 * 0.001 / stepSeconds;           // mm of depth a step, as m3/s (as the measure's)
	AvPxFlowReader const reader(s, count);
	long long grounds[kAvPxFlowMostSheets] = { 0 }, wet[kAvPxFlowMostSheets] = { 0 };
	double volume[kAvPxFlowMostSheets] = { 0.0 };
	long long joined[kAvPxFlowMostSheets][kAvPxFlowMostSheets] = { { 0 } };   // [from][to]: the pairs between the two sheets (either way they run)
	long long running[kAvPxFlowMostSheets][kAvPxFlowMostSheets] = { { 0 } };  // [from][to]: of them, those passing from the first to the second now
	double passing[kAvPxFlowMostSheets][kAvPxFlowMostSheets] = { { 0.0 } };   // [from][to]: m3/s they pass
	long long fallCount[kAvPxFlowMostSheets][kAvPxFlowMostSheets] = { { 0 } };   // [from][to]: the falls of their own from a place on the first onto a foot on the second
	double fallPassing[kAvPxFlowMostSheets][kAvPxFlowMostSheets] = { { 0.0 } };  // [from][to]: m3/s they pass
	long long between = 0, falls = 0, broken = 0;

	for (size_t place = 0; place < places; place++)
	{
		if (!reader.has(place))
		{
			continue;
		}

		size_t const sheet = place / count;
		double const water = reader.waterOf(place);

		grounds[sheet]++;
		wet[sheet] += water >= kAvPxFlowWet ? 1 : 0;
		volume[sheet] += water * 0.001 * cellM2;

		for (int side = 0; side < 4; side++)
		{
			float const slot = reader.slotOf(place, side);

			if (IsNaN(slot) || !(slot >= 0.0f))   // none, or a fall of its own: no pair (a number that is none was made -1 at the door)
			{
				// a FALL OF ITS OWN, a slot written -(foot + 2), taken as the measure takes it (the same range, the same foot)
				if (IsNaN(slot) || !(slot <= -2.0f) || !(slot > -(float)places - 2.5f))
				{
					continue;
				}

				size_t const foot = (size_t)(-(slot + 2.0f) + 0.5f);

				if (foot >= places || !reader.has(foot))
				{
					broken++;
				}
				else if (foot / count != sheet)   // (a fall onto its own sheet is told nowhere)
				{
					falls++;
					fallCount[sheet][foot / count]++;
					fallPassing[sheet][foot / count] += reader.sentOf(place, side) * perStep;
				}

				continue;
			}

			size_t partner = 0;

			if (!reader.partnerOf(place, side, &partner) || !reader.has(partner))
			{
				broken++;   // (a partner that is no place of the map, or has no ground: told from this side, since the partner never tells it)
				continue;
			}

			if (!reader.namesBack(partner, side ^ 1, place))
			{
				// a slot its partner does not name back: when the partner names this place on another side, the two slots are one bad pair, counted once from the
				// lower place; else the partner names this place nowhere, only this place can see the slot, and it is counted here, the higher place or not
				bool namedElsewhere = false;

				for (int back = 0; back < 4; back++)
				{
					namedElsewhere = namedElsewhere || (back != (side ^ 1) && reader.namesBack(partner, back, place));
				}

				broken += namedElsewhere ? (place < partner ? 1 : 0) : 1;
				continue;
			}

			size_t const other = partner / count;

			if (other == sheet || place > partner)   // (one sheet: no way between sheets; a pair is counted from its lower place)
			{
				continue;
			}

			double const flow = (reader.sentOf(place, side) - reader.sentOf(partner, side ^ 1)) * perStep;   // + from this place toward the partner

			between++;
			joined[sheet][other]++;
			joined[other][sheet]++;

			if (flow > 0.0)
			{
				running[sheet][other]++;
				passing[sheet][other] += flow;
			}
			else if (flow < 0.0)
			{
				running[other][sheet]++;
				passing[other][sheet] -= flow;
			}
		}
	}

	for (size_t sheet = 0; sheet < sheets; sheet++)
	{
		lines.push_back("AvPx water flow: sheet " + std::to_string(sheet) + ": ground at " + std::to_string(grounds[sheet]) + " places, " + std::to_string(wet[sheet]) + " of them wet, "
			+ AvPxFlow_Number(volume[sheet], 3) + " m3 standing on it");
	}

	for (size_t from = 0; from < sheets; from++)
	{
		for (size_t to = 0; to < sheets; to++)
		{
			if (from != to && (joined[from][to] > 0 || fallCount[from][to] > 0))
			{
				lines.push_back("AvPx water flow: sheet " + std::to_string(from) + " -> sheet " + std::to_string(to) + ": " + std::to_string(running[from][to]) + " pairs, "
					+ AvPxFlow_Number(passing[from][to], 3) + " m3/s; " + std::to_string(fallCount[from][to]) + " falls, " + AvPxFlow_Number(fallPassing[from][to], 3) + " m3/s");
			}
		}
	}

	lines.push_back("AvPx water flow: between the sheets: " + std::to_string(between) + " pairs and " + std::to_string(falls) + " falls, " + std::to_string(broken) + " passed over");
	return lines;
}

// THE WATER AT ONE PLACE AS SENTENCES: the cell (px, pz) and the four beside it, each sheet that has a ground there: its ground, its water, what it sent each way in
// the last step and how fast that is (the net outflow over the depth, as the drawing works out the water's speed). The lists as AvPxFlow_Measure takes them
// (the table is not read); a cell off the map is left out, and with lists of another length nothing is said. A ground is said by its own kind (under the sky,
// under cover: its share of the rain), and with more than two sheets by its sheet too. Each sheet's segment ends with that cell's SHARE of the rain (its second number: 1
// on open ground, 0 under a cover, -1 on a ceiling's back, where a water source is refused)
inline std::vector<std::string> AvPxFlow_PlaceLines(int px, int pz, int cellsX, int cellsZ, double cellMm, double stepSeconds, AvPxFlowSheets const &sIn)
{
	std::vector<std::string> lines;

	// (THE DOOR: the card's numbers made sound once, here: past this line none of them is a none or endless, so the plain comparisons below are safe)
	AvPxFlowSheets const s = AvPxFlow_SoundSheets(sIn);

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || IsNaN(cellMm) || !(cellMm > 0.0) || IsNaN(stepSeconds) || !(stepSeconds > 0.0))
	{
		return lines;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ;

	if (!AvPxFlow_SheetsFit(s, count, false))
	{
		return lines;
	}

	size_t const sheets = s.cells.size();
	int const offsets[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	char const *const where[5] = { "the place's own cell", "the cell toward +x", "the cell toward -x", "the cell toward +z", "the cell toward -z" };

	for (int k = 0; k < 5; k++)
	{
		int const x = px + offsets[k][0], z = pz + offsets[k][1];

		if (x < 0 || z < 0 || x >= cellsX || z >= cellsZ)
		{
			continue;
		}

		size_t const c = (size_t)z * (size_t)cellsX + (size_t)x;
		std::string line = std::string("AvPx water flow: ") + where[k] + " (" + std::to_string(x) + " " + std::to_string(z) + "):";
		bool any = false;

		for (size_t sheet = 0; sheet < sheets; sheet++)
		{
			std::vector<float> const &its = s.cells[sheet];
			std::vector<float> const &flux = s.flux[sheet];

			if (!(its[c * 4u] > 0.5f))
			{
				continue;
			}

			double const water = AvPxFlow_Clean(s.water[sheet][c]);
			double const sends[4] = { AvPxFlow_Clean(flux[c * 4u]), AvPxFlow_Clean(flux[c * 4u + 1u]), AvPxFlow_Clean(flux[c * 4u + 2u]), AvPxFlow_Clean(flux[c * 4u + 3u]) };
			double const alongX = sends[0] - sends[1], alongZ = sends[2] - sends[3];
			double const speed = water > 0.1 ? sqrt(alongX * alongX + alongZ * alongZ) / water * cellMm / stepSeconds : 0.0;

			line += std::string(any ? ";" : "") + (AvPxFlow_UnderCover(its[c * 4u + 1u]) ? " under cover" : " under the sky") + (sheets > 2u ? " (sheet " + std::to_string(sheet) + ")" : std::string())
				+ " ground y " + AvPxFlow_Number((double)its[c * 4u + 3u], 0) + ", water "
				+ AvPxFlow_Number(water, 1) + " mm, sent +x " + AvPxFlow_Number(sends[0], 3) + " -x " + AvPxFlow_Number(sends[1], 3) + " +z " + AvPxFlow_Number(sends[2], 3) + " -z "
				+ AvPxFlow_Number(sends[3], 3) + " mm in the last step, " + AvPxFlow_Number(speed, 0) + " mm/s, share " + AvPxFlow_Number((double)its[c * 4u + 1u], 2);
			any = true;
		}

		lines.push_back(any ? line : line + (sheets > 2u ? " no ground on any sheet" : " no ground on either sheet"));
	}

	return lines;
}

// THE WATER AT ONE PLACE, AS NUMBERS (hudson's waterwatch=, which writes them to the log and may wait on them: hudson_plan.h). The cell at world (x, z), counted
// from the map's corner as the measure counts the probe's, and on each sheet that has a ground there the water it holds, in mm, and the deepest of those. Only the
// cells and the water are read. False, with found left empty, for a place off the map, a map of no size, or lists that are not the map's. A cell with no ground on
// any sheet is found, with no sheet and the deepest 0. A cell any of whose four numbers is no number has no ground, as AvPxFlow_SoundCells makes it
struct AvPxFlowWaterAt
{
	int cellX = -1, cellZ = -1;              // the cell, counted from the map's corner
	int grounds = 0;                         // how many sheets have a ground there
	int sheetOf[kAvPxFlowMostSheets] = {};   // which sheet each of those is
	double mm[kAvPxFlowMostSheets] = {};     // and the water that sheet holds there, mm
	double deepest = 0.0;                    // the deepest of them, mm
};

inline bool AvPxFlow_WaterAt(double x, double z, double originX, double originZ, double cellMm, int cellsX, int cellsZ, AvPxFlowSheets const &s, AvPxFlowWaterAt *found)
{
	*found = AvPxFlowWaterAt();

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || !IsRealNumber(cellMm) || !(cellMm > 0.0))
	{
		return false;
	}

	double const inX = (x - originX) / cellMm, inZ = (z - originZ) / cellMm;

	if (!IsRealNumber(inX) || !IsRealNumber(inZ) || !(inX >= 0.0) || !(inZ >= 0.0) || !(inX < (double)cellsX) || !(inZ < (double)cellsZ))
	{
		return false;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ, sheets = s.cells.size();

	if (sheets < 1u || sheets > (size_t)kAvPxFlowMostSheets || s.water.size() != sheets)
	{
		return false;
	}

	for (size_t k = 0; k < sheets; k++)
	{
		if (s.cells[k].size() != count * 4u || s.water[k].size() != count)
		{
			return false;
		}
	}

	found->cellX = (int)inX;
	found->cellZ = (int)inZ;

	size_t const c = (size_t)found->cellZ * (size_t)cellsX + (size_t)found->cellX;

	for (size_t sheet = 0; sheet < sheets; sheet++)
	{
		const std::vector<float> &its = s.cells[sheet];
		bool const sound = IsRealNumber(its[c * 4u]) && IsRealNumber(its[c * 4u + 1u]) && IsRealNumber(its[c * 4u + 2u]) && IsRealNumber(its[c * 4u + 3u]);

		if (!sound || !(its[c * 4u] > 0.5f))
		{
			continue;
		}

		double const water = AvPxFlow_Clean(s.water[sheet][c]);

		found->sheetOf[found->grounds] = (int)sheet;
		found->mm[found->grounds] = water;
		found->grounds++;
		found->deepest = water > found->deepest ? water : found->deepest;
	}

	return true;
}

// ONE WAY THROUGH A BODY'S EDGE, for the list below: a pair with one place in the body and one outside it, or a fall of its own across the edge, named the way its water runs now
struct AvPxFlowWay
{
	size_t from = 0, to = 0;   // the place the water leaves and the place it comes to (sheet x cells + cell)
	double flow = 0.0;         // m3/s, over 0
	bool fall = false;         // a fall of its own; else a pair
};

size_t const kAvPxFlowMostWays = 8;   // ours: the ways a list names, the largest first

// The ways as lines of their own, the largest first, kAvPxFlowMostWays at most: how much each passes, and from which cell, sheet, ground and water to which
inline void AvPxFlow_WayLines(std::vector<AvPxFlowWay> *ways, AvPxFlowReader const &rd, int cellsX, std::vector<std::string> *lines)
{
	std::stable_sort(ways->begin(), ways->end(), [](const AvPxFlowWay &a, const AvPxFlowWay &b) { return a.flow > b.flow; });

	auto const placed = [&](size_t place) {
		size_t const c = place % rd.count;

		return "cell " + std::to_string(c % (size_t)cellsX) + " " + std::to_string(c / (size_t)cellsX) + " sheet " + std::to_string(place / rd.count) + " (ground y " + AvPxFlow_Number(rd.groundOf(place), 0)
			+ ", " + AvPxFlow_Number(rd.waterOf(place), 0) + " mm)";
	};

	for (size_t i = 0; i < ways->size() && i < kAvPxFlowMostWays; i++)
	{
		const AvPxFlowWay &way = (*ways)[i];

		lines->push_back("AvPx water flow:   " + AvPxFlow_Number(way.flow, 3) + " m3/s from " + placed(way.from) + " to " + placed(way.to) + (way.fall ? ", a fall of its own" : ""));
	}
}

// THE WATER BODY AT THE PROBE, AND ITS BUDGET: so that a pool's rise can be set against what flows into it (the question it answers, asked 2026-12-24 of a metre of water in a
// corridor: did it come in through the mouth, or was it rained on?). The body is every place reachable by pairs from a SEED, a ground of the probe's cell on any sheet
// holding kAvPxFlowWet or more, where both places of a pair hold kAvPxFlowWet or more and the pair stands in ONE WATER (the lower surface over the higher ground: the deep-water
// line's own test). A breadth-first walk, held to kAvPxFlowMostCells places; two seeds that land in one body are said once. It says, in one line a body:
//   - its size: the places, the places of each sheet, the water in m3 and the deepest;
//   - THE RAIN ON IT: the places whose share of the rain (a cell's second number) is not exactly 0, counted by the number's BITS (so a share of -0.0 counts as a share, and rains
//     nothing: a number that is no number counts as one too, and rains nothing), and the rain made on them, the sum of each share over nothing x the rain a step x the cell's floor, in m3/s;
//   - what passes THROUGH ITS EDGE by the flux (the last step's sends, as the measure reads them): for each place of the body and each side whose partner is not in it (a whole
//     pair, both ways), the net out is what the place sent less what the partner sent back; the nets under 0 add up as IN, the rest as OUT, in m3/s, over so many pairs;
//   - THE FALLS OF THEIR OWN, by one pass over every place's slots, no list of landings kept: a fall (a slot written -(foot + 2)) from a place of the body onto a foot outside is OUT
//     by its send, one from a place outside onto a foot of the body is IN by that place's send;
//   - the NET: what comes in through the edge and the falls, less what goes out, in m3/s (the rain is no part of it: it is said beside).
// WHAT IT CANNOT COUNT, said in the line: the doors, on every body (a door's fall moves the face's water to the floor under it outside the flux, and that floor lies on
// whichever sheet its part has: a body with no place on the first sheet can be fed by one), and the lips when the body has a place on the first sheet (the lips' pass
// moves water off a lip on the first sheet outside the flux): the measure holds neither list.
// ways, if given, takes WHERE that water passes, in lines of their own:
//   - for each body, the largest ways INTO it (the pairs of its edge whose net runs in, and the falls landing in it), kAvPxFlowMostWays of them, with both cells, sheets, grounds and
//     waters: a room that fills behind a shut door is fed through one of these, and a pair on the door's own cells would be a leak;
//   - for each two bodies of the probe's cell, the ways JOINING them, either way they run: the sum of all of them each way, and the largest.
// Nothing for a probe cell with no wet ground, or with lists that are not the map's. The lists as AvPxFlow_Measure takes them, the table too. rainPerStep: mm a step adds where the share is 1
inline std::vector<std::string> AvPxFlow_BodyLines(int px, int pz, int cellsX, int cellsZ, double cellMm, double stepSeconds, double rainPerStep, AvPxFlowSheets const &sIn,
	std::vector<std::string> *ways = nullptr)
{
	std::vector<std::string> lines;

	// (THE DOOR: the card's numbers made sound once, here: past this line none of them is a none or endless, so the plain comparisons below are safe)
	AvPxFlowSheets const s = AvPxFlow_SoundSheets(sIn);

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || IsNaN(cellMm) || !(cellMm > 0.0) || !(cellMm < 1.0e6) || IsNaN(stepSeconds) || !(stepSeconds > 0.0) || !(stepSeconds < 1.0e3)
		|| px < 0 || pz < 0 || px >= cellsX || pz >= cellsZ)
	{
		return lines;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ;

	if (!AvPxFlow_SheetsFit(s, count, true))
	{
		return lines;
	}

	AvPxFlowReader const rd(s, count);
	size_t const sheets = s.cells.size(), places = rd.places, cell = (size_t)pz * (size_t)cellsX + (size_t)px;
	double const cellM2 = cellMm * cellMm * 1.0e-6, perStep = cellM2 * 0.001 / stepSeconds;
	double const rain = (!IsNaN(rainPerStep) && rainPerStep > 0.0 && rainPerStep < 1.0e6) ? rainPerStep : 0.0;
	std::vector<uint8_t> inBody(places, 0);
	std::vector<std::vector<AvPxFlowWay> > acrossOf(sheets);   // for ways: what passes each body's edge, by the body's first seed

	for (size_t seedSheet = 0; seedSheet < sheets; seedSheet++)
	{
		size_t const seed = seedSheet * count + cell;

		if (!rd.has(seed) || !(rd.waterOf(seed) >= kAvPxFlowWet) || inBody[seed])
		{
			continue;
		}

		// the body, breadth first: the places in the order they were found
		std::vector<size_t> body;
		std::vector<size_t> seeds;
		bool held = false;

		uint8_t const id = (uint8_t)(seedSheet + 1u);   // (a body's mark: a place of another body is not this one's)

		body.push_back(seed);
		seeds.push_back(seedSheet);
		inBody[seed] = id;

		for (size_t at = 0; at < body.size(); at++)
		{
			size_t const place = body[at];

			for (int side = 0; side < 4; side++)
			{
				size_t n = 0;

				if (!rd.partnerOf(place, side, &n) || !rd.has(n) || !rd.namesBack(n, side ^ 1, place) || inBody[n])
				{
					continue;
				}

				double const groundHere = rd.groundOf(place), groundThere = rd.groundOf(n), surfaceHere = groundHere - rd.waterOf(place), surfaceThere = groundThere - rd.waterOf(n);
				bool const oneWater = fmax(surfaceHere, surfaceThere) < fmin(groundHere, groundThere);   // (the lower surface, the larger y, over the higher ground: the deep-water line's test)

				if (!oneWater || !(rd.waterOf(place) >= kAvPxFlowWet) || !(rd.waterOf(n) >= kAvPxFlowWet))
				{
					continue;
				}

				if ((long long)body.size() >= kAvPxFlowMostCells)
				{
					held = true;
					continue;
				}

				inBody[n] = id;
				body.push_back(n);
			}
		}

		// a later seed of this probe cell that the walk reached is the same body: said once, by the first (the other sheets' seeds are named)
		for (size_t other = seedSheet + 1; other < sheets; other++)
		{
			size_t const o = other * count + cell;

			if (inBody[o] == id && rd.has(o) && rd.waterOf(o) >= kAvPxFlowWet)
			{
				seeds.push_back(other);
			}
		}

		// its size, and the rain on it
		std::vector<long long> perSheet(sheets, 0);
		double volume = 0.0, deepest = 0.0, rainOn = 0.0;
		long long shared = 0;
		bool onFirstSheet = false;
		float const zero = 0.0f;

		for (size_t place : body)
		{
			double const water = rd.waterOf(place);
			float const share = rd.shareOf(place);

			perSheet[place / count]++;
			onFirstSheet = onFirstSheet || place / count == 0;
			volume += water * 0.001 * cellM2;
			deepest = water > deepest ? water : deepest;
			shared += memcmp(&share, &zero, sizeof share) != 0 ? 1 : 0;   // (by the bits: a share of -0.0 is a share)
			rainOn += AvPxFlow_Clean(share) * rain * perStep;
		}

		// what passes through its edge: each place's four sides whose whole pair has the partner outside
		double edgeIn = 0.0, edgeOut = 0.0;
		long long edgePairs = 0;

		for (size_t place : body)
		{
			for (int side = 0; side < 4; side++)
			{
				size_t n = 0;

				if (!rd.partnerOf(place, side, &n) || !rd.has(n) || !rd.namesBack(n, side ^ 1, place) || inBody[n] == id)
				{
					continue;
				}

				double const net = (rd.sentOf(place, side) - rd.sentOf(n, side ^ 1)) * perStep;   // out of the body, if over 0

				edgeIn += net < 0.0 ? -net : 0.0;
				edgeOut += net > 0.0 ? net : 0.0;
				edgePairs++;

				if (ways && fabs(net) > 0.0)
				{
					AvPxFlowWay way;

					way.from = net > 0.0 ? place : n;
					way.to = net > 0.0 ? n : place;
					way.flow = fabs(net);
					acrossOf[seedSheet].push_back(way);
				}
			}
		}

		// the falls of their own, one pass over every place's slots
		double fallIn = 0.0, fallOut = 0.0;

		for (size_t place = 0; place < places; place++)
		{
			if (!rd.has(place))
			{
				continue;
			}

			for (int side = 0; side < 4; side++)
			{
				float const slot = rd.slotOf(place, side);

				if (IsNaN(slot) || !(slot <= -2.0f) || !(slot > -(float)places - 2.5f))
				{
					continue;
				}

				size_t const foot = (size_t)(-(slot + 2.0f) + 0.5f);

				if (foot >= places || !rd.has(foot) || (inBody[place] == id) == (inBody[foot] == id))
				{
					continue;   // (not a whole fall, or inside the body, or wholly outside it)
				}

				double const sends = rd.sentOf(place, side) * perStep;

				fallOut += inBody[place] == id ? sends : 0.0;
				fallIn += inBody[foot] == id ? sends : 0.0;

				if (ways && sends > 0.0)
				{
					AvPxFlowWay way;

					way.from = place;
					way.to = foot;
					way.flow = sends;
					way.fall = true;
					acrossOf[seedSheet].push_back(way);
				}
			}
		}

		std::string cells;

		for (size_t k = 0; k < sheets; k++)
		{
			cells += (k ? " / " : "") + std::to_string(perSheet[k]);
		}

		std::string through = "sheet " + std::to_string(seeds[0]);

		for (size_t k = 1; k < seeds.size(); k++)
		{
			through += (k + 1 == seeds.size() ? " and " : ", ") + std::to_string(seeds[k]);
		}

		lines.push_back("AvPx water flow: the water body at the probe through " + (seeds.size() > 1 ? "sheets " + through.substr(6) : through) + " (cell " + std::to_string(px) + " " + std::to_string(pz) + "): "
			+ std::to_string(body.size()) + " places (cells a sheet " + cells + ")" + (held ? ", HELD at the most places a map has" : "") + ", " + AvPxFlow_Number(volume, 1) + " m3, the deepest " + AvPxFlow_Number(deepest, 0)
			+ " mm; rain on it " + AvPxFlow_Number(rainOn, 3) + " m3/s on " + std::to_string(shared) + " places with a share; in through its edge " + AvPxFlow_Number(edgeIn, 3) + " m3/s and out "
			+ AvPxFlow_Number(edgeOut, 3) + " m3/s over " + std::to_string(edgePairs) + " pairs; falls of their own in " + AvPxFlow_Number(fallIn, 3) + " and out " + AvPxFlow_Number(fallOut, 3)
			+ " m3/s; net in " + AvPxFlow_Number(edgeIn + fallIn - edgeOut - fallOut, 3) + " m3/s"
			+ (onFirstSheet ? "; lips and doors are not counted (the lips' pass and a door's fall move water the flux does not carry)"
				: "; doors are not counted (a door's fall moves water the flux does not carry, onto the floor under the door on any sheet)"));

		// (every place of this body is marked: a later seed in it was passed over above; one in another body is walked on its own turn)
	}

	// WHERE IT PASSES, once every body is marked
	for (size_t a = 0; ways && a < sheets; a++)
	{
		uint8_t const idA = (uint8_t)(a + 1u);
		std::vector<AvPxFlowWay> into;

		for (const AvPxFlowWay &way : acrossOf[a])
		{
			if (inBody[way.to] == idA)
			{
				into.push_back(way);
			}
		}

		if (!into.empty())
		{
			ways->push_back("AvPx water flow: the ways into the body through sheet " + std::to_string(a) + ", the largest first, " + std::to_string(std::min(into.size(), kAvPxFlowMostWays)) + " of " + std::to_string(into.size()) + ":");
			AvPxFlow_WayLines(&into, rd, cellsX, ways);
		}

		for (size_t b = a + 1; b < sheets; b++)
		{
			uint8_t const idB = (uint8_t)(b + 1u);
			std::vector<AvPxFlowWay> joining;
			double toA = 0.0, toB = 0.0;

			for (const AvPxFlowWay &way : acrossOf[a])   // (a way between the two crosses both edges: the first body's list alone holds every one, once)
			{
				if (inBody[way.from] == idB || inBody[way.to] == idB)
				{
					toA += inBody[way.to] == idA ? way.flow : 0.0;
					toB += inBody[way.to] == idB ? way.flow : 0.0;
					joining.push_back(way);
				}
			}

			if (!joining.empty())
			{
				ways->push_back("AvPx water flow: the ways joining the body through sheet " + std::to_string(a) + " and the one through sheet " + std::to_string(b) + ": in all " + AvPxFlow_Number(toB, 3) + " m3/s to the second and "
					+ AvPxFlow_Number(toA, 3) + " m3/s to the first; the largest first, " + std::to_string(std::min(joining.size(), kAvPxFlowMostWays)) + " of " + std::to_string(joining.size()) + ":");
				AvPxFlow_WayLines(&joining, rd, cellsX, ways);
			}
		}
	}

	return lines;
}

// THE PICTURES THE DRAWING READS AT ONE PLACE, AS SENTENCES (snowCardRead.psh makes them each frame): for the cell (px, pz) and the four beside it, on each
// sheet: the water the drawing reads there (carried into cells with no ground of their own), whether a pool may stand (1) or the water runs off (0), and the
// third number: 0.5 where the sheet holds A GHOST, the copy of another sheet's cell across a way in (snowPools.fxh THE JOIN OF THE WATER'S TWO SHEETS).
// reads: four numbers a cell as the card holds them, a list a sheet. A cell off the map is left out; lists of another length: nothing said. (With two sheets
// the first is said "under the sky" and the second "under cover", as they are; with more, each by its number)
inline std::vector<std::string> AvPxFlow_ReadLines(int px, int pz, int cellsX, int cellsZ, std::vector<std::vector<float> > const &readsIn)
{
	std::vector<std::string> lines;

	// (THE DOOR: the card's numbers made sound once, here: past this line none of them is a none or endless, so the plain comparisons below are safe)
	std::vector<std::vector<float> > reads;

	for (std::vector<float> const &read : readsIn)
	{
		reads.push_back(AvPxFlow_SoundNumbers(read));
	}

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || reads.empty() || reads.size() > (size_t)kAvPxFlowMostSheets)
	{
		return lines;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ;

	for (std::vector<float> const &read : reads)
	{
		if (read.size() != count * 4u)
		{
			return lines;
		}
	}

	int const offsets[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	char const *const where[5] = { "the place's own cell", "the cell toward +x", "the cell toward -x", "the cell toward +z", "the cell toward -z" };

	for (int k = 0; k < 5; k++)
	{
		int const x = px + offsets[k][0], z = pz + offsets[k][1];

		if (x < 0 || z < 0 || x >= cellsX || z >= cellsZ)
		{
			continue;
		}

		size_t const c = (size_t)z * (size_t)cellsX + (size_t)x;
		std::string line = std::string("AvPx water flow: what the drawing reads at ") + where[k] + " (" + std::to_string(x) + " " + std::to_string(z) + "):";

		for (size_t sheet = 0; sheet < reads.size(); sheet++)
		{
			std::vector<float> const &read = reads[sheet];
			float const third = read[c * 4u + 2u];
			std::string const which = reads.size() > 2u ? "sheet " + std::to_string(sheet) : std::string(sheet == 0 ? "under the sky" : "under cover");

			line += std::string(sheet == 0 ? " " : "; ") + which + " water " + AvPxFlow_Number((double)read[c * 4u], 1) + " mm, a pool may stand "
				+ AvPxFlow_Number((double)read[c * 4u + 1u], 2) + ", third number " + AvPxFlow_Number((double)third, 2) + ((third > 0.25f && third < 0.75f) ? " (A GHOST)" : "");
		}

		lines.push_back(line);
	}

	return lines;
}

#endif
