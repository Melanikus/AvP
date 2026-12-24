// water_flow_tell.h: THE WATER'S FLOW, MEASURED: how much water passes from the ground under the sky in under the covers, against what a weir would pass.
// Written 2026-12-23 for the AvP port (the rain and snow proof of concept; water under cover).
//
// Asked about in these words, relayed: "and outdoor we would be like knee high", "we can put out thousands of galons with the say 2x2,3x2 meter shaft going
// down". The yard filled and the rooms under it did not, and no picture says how much water crosses a doorway. So the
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
//   - and THE STEP ITSELF, over every pair of cells anywhere with a tenth of a metre or more of water to send: the card's step sends the SMALLER of two amounts
//     (snowCardFlux.psh): a share of the surface's drop between the two cells (card_material.h fluxSpread, a fifth a step), and what the friction lets that depth
//     pass on that slope (Manning's speed, held to the ceiling). The share does not know how deep the water is: a fifth of a 10 mm drop is 2 mm a step whether
//     the stream is a film or a metre deep, so deep water on a gentle slope is held by the share at a speed far under the friction's. The measure counts the
//     pairs each of the two holds, and adds up what they pass now, what the share lets through and what the friction alone would.
// Nothing here changes the water: it reads numbers and writes sentences. Pure: no game state, so a test reaches it (tests/water_flow_tell_test.cpp).
// Every number comes from a level or from the card (Tao 3): arrays of another length are refused, a partner that is no place of the map is counted and passed over, a
// number that is no number counts as none, and the list is held to kAvPxFlowMostTold.

#ifndef WATER_FLOW_TELL_H
#define WATER_FLOW_TELL_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <algorithm>
#include <string>
#include <vector>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)

double const kAvPxFlowWeir = 1.705;      // the free weir's number, metres and seconds (a broad sill); the drowned weir meets it where the low side stands at two thirds of E
double const kAvPxFlowGravity = 9810.0;  // mm a second squared
double const kAvPxFlowMostArrive = 10000.0;   // mm a second: the fastest a way in's arriving water is counted at (the card's own ceiling for a pipe)
double const kAvPxFlowWet = 1.0;         // mm: a cell holding at least this is counted wet
double const kAvPxFlowRuns = 0.001;      // m3/s: a pair passing at least this (a litre a second) runs
double const kAvPxFlowHead = 1.0;        // mm: a pair with at least this standing over its sill has a head
double const kAvPxFlowDeep = 100.0;      // mm: a pair with at least this to send is counted for the step itself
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

// THE CARD'S STEP, as its table has it (card_material.h): the share of a drop a pipe gets in a step, Manning's n, the fastest a pipe sends (mm a second) and the
// most two grounds under the sky may differ for a pipe (mm)
struct AvPxFlowStep
{
	double share = 0.0, roughness = 0.0, speedCapMms = 0.0, pipeLimitMm = 0.0;
};

// What the step's two amounts are for one pair, mm of depth a step: the high end holding `water` over a ground at groundHigh sends toward the low end (its
// ground groundLow, y grows down) across a surface drop of `drop` mm. *byShare: the share of the drop; *byFriction: what the friction lets the water standing
// over the low end's ground pass. The step sends the smaller (then never more than the cell holds). *over: that water, mm
inline void AvPxFlow_StepAmounts(AvPxFlowStep const &step, double water, double groundHigh, double groundLow, double drop, double cellMm, double stepSeconds, double *byShare,
	double *byFriction, double *over)
{
	double const standsOver = fmax(water - fmax(0.0, groundHigh - groundLow), 0.0);   // (the sender's ground lower than the other's: only what stands over the other's crosses)
	double const slope = fmin(fmax(drop, 0.0) / cellMm, 1.0);
	double const speed = fmin(1000.0 * pow(standsOver * 0.001, 2.0 / 3.0) * sqrt(slope) / fmax(step.roughness, 0.001), step.speedCapMms);

	*over = standsOver;
	*byShare = fmax(step.share * drop, 0.0);
	*byFriction = standsOver * speed * stepSeconds / cellMm;
}

// One pair that joins the two sheets
struct AvPxFlowPair
{
	int32_t open = -1, under = -1;   // the cell on the first sheet and the cell on the second (a cell's number: z x cells across + x)
	int side = 0;                    // the side of the open cell the pair is on (+x, -x, +z, -z)
	double groundOpen = 0.0, groundUnder = 0.0, waterOpen = 0.0, waterUnder = 0.0;   // mm
	double headOpen = 0.0, headUnder = 0.0;   // mm standing over the sill on each side
	double flow = 0.0;               // m3/s passing now, + from the open ground in under the cover
	double weir = 0.0;               // m3/s a weir one cell wide passes for those heads and the upper side's arriving speed, the same way round
	AvPxFlowWeirRead weirRead;       // the speed the upper side arrives with (mm/s), the energy height E (mm), the low side's head and free or drowned
	bool upperUnder = false;         // the upper side is the water under the cover (the low side, the one that holds a drowned weir back, is the open ground)
};

struct AvPxFlowTotals
{
	long long grounds[2] = { 0, 0 };   // cells with a ground on each sheet
	long long wet[2] = { 0, 0 };       // of them, holding kAvPxFlowWet or more
	double volume[2] = { 0.0, 0.0 };   // m3 of water on each sheet
	double deepest[2] = { 0.0, 0.0 };  // mm
	double rain = 0.0;                 // m3/s the rain is made at now, on the open ground that has sky over it (a cell's share of 0 or more)
	long long rainCells = 0;           // the cells of REAL GROUND the rain is made on: open ground with a share over nothing
	long long backs = 0;               // the cells that are the BACKS OF CEILINGS: open ground whose share is under nothing (no rain is made on them; what reaches one drains)
	double backVolume = 0.0;           // m3 standing on those cells (part of volume[0])
	double backDrain = 0.0;            // m3/s the drain takes from them now: their water x (1 - what a step leaves) x their area / the step's seconds
	long long pairs = 0;               // pairs joining the two sheets
	long long broken = 0;              // partners that are no place of the map, or whose partner back is another place (passed over)
	long long withHead = 0;            // pairs with water standing over their sill
	long long running = 0;             // pairs passing kAvPxFlowRuns or more, either way
	double flowIn = 0.0, flowOut = 0.0;   // m3/s passing now, in under the cover and out from under it
	double weirIn = 0.0, weirOut = 0.0;   // m3/s the weirs would pass, each way
	std::vector<AvPxFlowPair> most;    // the pairs whose weir or flow is the largest, the largest first, kAvPxFlowMostTold at most
	// THE STEP ITSELF, by the sheet of the pair's sending end: pairs with kAvPxFlowDeep or more to send down a drop
	long long deepPairs[2] = { 0, 0 };     // how many
	long long heldByShare[2] = { 0, 0 };   // of them, the share of the drop is the smaller amount (the rest: the friction is)
	double deepPasses[2] = { 0.0, 0.0 };   // m3/s they pass now (from the flux)
	double deepByShare[2] = { 0.0, 0.0 };  // m3/s the share of their drops lets through
	double deepByFriction[2] = { 0.0, 0.0 };   // m3/s the friction alone would let through
};

// THE MEASURE. cells, cells1: the two sheets' cells as the card was sent them, four numbers a cell (first: 1 where the cell has a ground on that sheet; second: its
// share of the rain; fourth: its ground's y); next, next1: the table of neighbours as sent, four a cell (a place's number, sheet x cells + cell; under 0 for none);
// water0, water1: each sheet's water, mm, one a cell; flux0, flux1: what each cell sent toward +x, -x, +z, -z in the last step, mm of depth, four a cell;
// cellMm: a cell's side; stepSeconds: a step's length; rainPerStep: mm a step adds where the share is 1; backKeeps: what the back of a ceiling keeps of its water over one
// step (1: nothing drains; a number that is none counts as 1); step: the card's step, for THE STEP ITSELF (with a share of 0 that part is left out).
// A cell's share of the rain (the second number of its cells' picture) is 1 on real ground and under nothing on the back of a ceiling, where no rain is made.
// With no second sheet (cells1 empty) the first sheet's totals alone. False, and nothing measured, when a size is not the map's
inline bool AvPxFlow_Measure(int cellsX, int cellsZ, double cellMm, double stepSeconds, double rainPerStep, double backKeeps, AvPxFlowStep const &step, std::vector<float> const &cellsIn, std::vector<float> const &cells1In,
	std::vector<float> const &nextIn, std::vector<float> const &next1In, std::vector<float> const &water0In, std::vector<float> const &flux0In, std::vector<float> const &water1In,
	std::vector<float> const &flux1In, AvPxFlowTotals *out)
{
	*out = AvPxFlowTotals();

	// (THE DOOR: the card's numbers made sound once, here: past this line none of them is a none or endless, so the plain comparisons below are safe)
	std::vector<float> const cells = AvPxFlow_SoundCells(cellsIn), cells1 = AvPxFlow_SoundCells(cells1In), next = AvPxFlow_SoundSlots(nextIn), next1 = AvPxFlow_SoundSlots(next1In);
	std::vector<float> const water0 = AvPxFlow_SoundAmounts(water0In), flux0 = AvPxFlow_SoundAmounts(flux0In), water1 = AvPxFlow_SoundAmounts(water1In), flux1 = AvPxFlow_SoundAmounts(flux1In);

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || IsNaN(cellMm) || !(cellMm > 0.0) || !(cellMm < 1.0e6) || IsNaN(stepSeconds) || !(stepSeconds > 0.0) || !(stepSeconds < 1.0e3))
	{
		return false;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ;
	bool const two = !cells1.empty();

	if (cells.size() != count * 4u || water0.size() != count || flux0.size() != count * 4u || next.size() != count * 4u
		|| (two && (cells1.size() != count * 4u || next1.size() != count * 4u || water1.size() != count || flux1.size() != count * 4u)))
	{
		return false;
	}

	double const cellM2 = cellMm * cellMm * 1.0e-6;                 // a cell's floor, m2
	double const perStep = cellM2 * 0.001 / stepSeconds;           // mm of depth a step, as m3/s
	double const rain = (!IsNaN(rainPerStep) && rainPerStep > 0.0 && rainPerStep < 1.0e6) ? rainPerStep : 0.0;
	double const keeps = (!IsNaN(backKeeps) && backKeeps >= 0.0 && backKeeps <= 1.0) ? backKeeps : 1.0;
	std::vector<AvPxFlowPair> all;

	// THE SPEED THE UPPER CELL'S WATER ARRIVES WITH, mm a second: the cell u on the sheet sheetU is the upper side of a pair whose other side lies toward dir; the pair
	// behind it, across its far side (the neighbour toward dir ^ 1), sends in toward dir: its flow, what that neighbour sends toward u less what u sends back, over the
	// water standing at that pair (the higher surface less the higher ground). 0 when there is no such neighbour (none, no ground, a partner back that is another place),
	// when it runs away (less than nothing arrives) or when no water stands there; held to kAvPxFlowMostArrive
	auto arrival = [&](int sheetU, size_t u, int dir) -> double
	{
		std::vector<float> const &tableU = sheetU == 0 ? next : next1;
		float const partner = tableU[u * 4u + (size_t)(dir ^ 1)];

		if (IsNaN(partner) || !(partner >= 0.0f) || !(partner < (float)(count * (two ? 2u : 1u))))
		{
			return 0.0;
		}

		size_t const place = (size_t)(partner + 0.5f);
		int const sheetB = place >= count ? 1 : 0;
		size_t const b = place - (size_t)sheetB * count;
		std::vector<float> const &cellsB = sheetB == 0 ? cells : cells1;
		std::vector<float> const &tableB = sheetB == 0 ? next : next1;
		std::vector<float> const &cellsU = sheetU == 0 ? cells : cells1;

		if (b >= count || !(cellsB[b * 4u] > 0.5f) || !(fabs((double)tableB[b * 4u + (size_t)dir] - (double)((size_t)sheetU * count + u)) < 0.5))
		{
			return 0.0;
		}

		double const groundU = (double)cellsU[u * 4u + 3u], groundB = (double)cellsB[b * 4u + 3u];
		double const waterU = AvPxFlow_Clean(sheetU == 0 ? water0[u] : water1[u]), waterB = AvPxFlow_Clean(sheetB == 0 ? water0[b] : water1[b]);
		double const sentIn = AvPxFlow_Clean((sheetB == 0 ? flux0 : flux1)[b * 4u + (size_t)dir]);
		double const sentBack = AvPxFlow_Clean((sheetU == 0 ? flux0 : flux1)[u * 4u + (size_t)(dir ^ 1)]);
		double const standing = fmax(fmin(groundU, groundB) - fmin(groundU - waterU, groundB - waterB), 0.0);
		double const net = sentIn - sentBack;

		if (IsNaN(net) || !(net > 0.0) || IsNaN(standing) || !(standing > 0.0))
		{
			return 0.0;
		}

		double const speed = net * cellMm / stepSeconds / standing;
		return (!IsNaN(speed) && speed > 0.0) ? fmin(speed, kAvPxFlowMostArrive) : 0.0;
	};

	for (size_t c = 0; c < count; c++)
	{
		for (int sheet = 0; sheet < (two ? 2 : 1); sheet++)
		{
			std::vector<float> const &its = sheet == 0 ? cells : cells1;

			if (its[c * 4u] > 0.5f)
			{
				double const water = AvPxFlow_Clean(sheet == 0 ? water0[c] : water1[c]);

				out->grounds[sheet]++;
				out->wet[sheet] += water >= kAvPxFlowWet ? 1 : 0;
				out->volume[sheet] += water * 0.001 * cellM2;
				out->deepest[sheet] = water > out->deepest[sheet] ? water : out->deepest[sheet];
				out->rain += sheet == 0 ? AvPxFlow_Clean(its[c * 4u + 1u]) * rain * perStep : 0.0;

				if (sheet == 0)
				{
					bool const back = its[c * 4u + 1u] < 0.0f;   // (a share that is no number is neither)

					out->rainCells += AvPxFlow_Clean(its[c * 4u + 1u]) > 0.0 ? 1 : 0;
					out->backs += back ? 1 : 0;
					out->backVolume += back ? water * 0.001 * cellM2 : 0.0;
					out->backDrain += back ? water * 0.001 * cellM2 * (1.0 - keeps) / stepSeconds : 0.0;
				}
			}
		}

		// THE STEP ITSELF: each pair once, from this cell's places toward +x and +z, whichever sheet the partner is on
		for (int sheet = 0; step.share > 0.0 && sheet < (two ? 2 : 1); sheet++)
		{
			std::vector<float> const &its = sheet == 0 ? cells : cells1;
			std::vector<float> const &table = sheet == 0 ? next : next1;

			for (int side = 0; side < 4 && its[c * 4u] > 0.5f; side += 2)
			{
				float const partner = table[c * 4u + (size_t)side];

				if (IsNaN(partner) || !(partner >= 0.0f) || !(partner < (float)(count * (two ? 2u : 1u))))
				{
					continue;
				}

				size_t const place = (size_t)(partner + 0.5f);
				int const theirSheet = place >= count ? 1 : 0;
				size_t const n = place - (size_t)theirSheet * count;
				std::vector<float> const &theirs = theirSheet == 0 ? cells : cells1;
				std::vector<float> const &theirTable = theirSheet == 0 ? next : next1;
				int const back = side ^ 1;

				// (a partner with no ground, or whose partner back is another place, is no pair: the pairs between the sheets count those below)
				if (n >= count || !(theirs[n * 4u] > 0.5f) || !(fabs((double)theirTable[n * 4u + (size_t)back] - (double)((size_t)sheet * count + c)) < 0.5))
				{
					continue;
				}

				double const ground[2] = { (double)its[c * 4u + 3u], (double)theirs[n * 4u + 3u] };
				double const water[2] = { AvPxFlow_Clean(sheet == 0 ? water0[c] : water1[c]), AvPxFlow_Clean(theirSheet == 0 ? water0[n] : water1[n]) };
				double const sent[2] = { AvPxFlow_Clean((sheet == 0 ? flux0 : flux1)[c * 4u + (size_t)side]), AvPxFlow_Clean((theirSheet == 0 ? flux0 : flux1)[n * 4u + (size_t)back]) };
				int const high = (ground[0] - water[0]) <= (ground[1] - water[1]) ? 0 : 1, low = 1 - high;   // the end whose surface is the higher (the smaller y) sends
				double const drop = (ground[low] - water[low]) - (ground[high] - water[high]);
				// the pipe is there (snowCardFlux.psh): grounds within the limit, or the lower one's water over the higher ground, or an end under cover
				bool const drowned = ground[0] > ground[1] ? (ground[0] - water[0]) < ground[1] : (ground[1] - water[1]) < ground[0];
				bool const piped = fabs(ground[0] - ground[1]) <= step.pipeLimitMm || drowned || sheet == 1 || theirSheet == 1;
				double byShare = 0.0, byFriction = 0.0, over = 0.0;

				if (!piped || IsNaN(drop) || !(drop > 0.0) || !(drop < 1.0e9))
				{
					continue;
				}

				AvPxFlow_StepAmounts(step, water[high], ground[high], ground[low], drop, cellMm, stepSeconds, &byShare, &byFriction, &over);

				if (over >= kAvPxFlowDeep)
				{
					int const whose = high == 0 ? sheet : theirSheet;

					out->deepPairs[whose]++;
					out->heldByShare[whose] += byShare < byFriction ? 1 : 0;
					out->deepPasses[whose] += fmax(sent[high] - sent[low], 0.0) * perStep;
					out->deepByShare[whose] += byShare * perStep;
					out->deepByFriction[whose] += byFriction * perStep;
				}
			}
		}

		if (!two || !(cells[c * 4u] > 0.5f))
		{
			continue;
		}

		// the open cell's pairs with a ground under cover: a partner numbered from the second sheet's first place on
		for (int side = 0; side < 4; side++)
		{
			float const partner = next[c * 4u + (size_t)side];

			if (IsNaN(partner) || !(partner >= (float)count))   // none, a number that is none, or a place on the first sheet
			{
				continue;
			}

			if (IsNaN(partner) || !(partner < (float)(count * 2u)))
			{
				out->broken++;
				continue;
			}

			size_t const under = (size_t)(partner + 0.5f) - count;
			int const back = side ^ 1;

			if (under >= count || !(cells1[under * 4u] > 0.5f) || !(fabs((double)next1[under * 4u + (size_t)back] - (double)c) < 0.5))
			{
				out->broken++;
				continue;
			}

			AvPxFlowPair pair;
			pair.open = (int32_t)c;
			pair.under = (int32_t)under;
			pair.side = side;
			pair.groundOpen = (double)cells[c * 4u + 3u];
			pair.groundUnder = (double)cells1[under * 4u + 3u];
			pair.waterOpen = AvPxFlow_Clean(water0[c]);
			pair.waterUnder = AvPxFlow_Clean(water1[under]);
			pair.flow = (AvPxFlow_Clean(flux0[c * 4u + (size_t)side]) - AvPxFlow_Clean(flux1[under * 4u + (size_t)back])) * perStep;
			// the heads first (no speed yet), to know which side is the upper, then the speed it arrives with and the weir for that
			AvPxFlow_Weir(pair.groundOpen, pair.waterOpen, pair.groundUnder, pair.waterUnder, cellMm, 0.0, &pair.headOpen, &pair.headUnder);

			double const arrives = pair.headOpen >= pair.headUnder ? arrival(0, c, side) : arrival(1, under, side ^ 1);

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
		+ AvPxFlow_Number(t.volume[0], 1) + " m3 under the sky), and the drain takes " + AvPxFlow_Number(t.backDrain, 3) + " m3/s");
	lines.push_back("AvPx water flow: " + std::to_string(t.pairs) + " pairs join the two (the ways in and the falls): " + std::to_string(t.withHead) + " with water over their sill, "
		+ std::to_string(t.running) + " passing a litre a second or more; passing now " + AvPxFlow_Number(t.flowIn, 3) + " m3/s in under the cover and " + AvPxFlow_Number(t.flowOut, 3)
		+ " out; weirs one cell wide would pass " + AvPxFlow_Number(t.weirIn, 3) + " in and " + AvPxFlow_Number(t.weirOut, 3) + " out for the same water; "
		+ std::to_string(t.broken) + " partners that are no pair passed over");

	char const *const whose[2] = { "under the sky", "under cover" };

	for (int sheet = 0; sheet < 2; sheet++)
	{
		if (t.deepPairs[sheet] > 0)
		{
			lines.push_back(std::string("AvPx water flow: the step itself, ") + whose[sheet] + ": " + std::to_string(t.deepPairs[sheet]) + " pairs of cells have " + AvPxFlow_Number(kAvPxFlowDeep, 0)
				+ " mm or more to send down a drop: " + std::to_string(t.heldByShare[sheet]) + " are held by the step's share of the drop and " + std::to_string(t.deepPairs[sheet] - t.heldByShare[sheet])
				+ " by the friction; they pass " + AvPxFlow_Number(t.deepPasses[sheet], 3) + " m3/s now; the share of their drops lets " + AvPxFlow_Number(t.deepByShare[sheet], 3)
				+ " through, the friction alone would let " + AvPxFlow_Number(t.deepByFriction[sheet], 3));
		}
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

// THE WATER AT ONE PLACE AS SENTENCES: the cell (px, pz) and the four beside it, each sheet that has a ground there: its ground, its water, what it sent each way in
// the last step and how fast that is (the net outflow over the depth, as the drawing works out the water's speed). The arrays as AvPxFlow_Measure takes them; a cell
// off the map is left out, and with arrays of another length nothing is said
inline std::vector<std::string> AvPxFlow_PlaceLines(int px, int pz, int cellsX, int cellsZ, double cellMm, double stepSeconds, std::vector<float> const &cellsIn,
	std::vector<float> const &cells1In, std::vector<float> const &water0In, std::vector<float> const &flux0In, std::vector<float> const &water1In, std::vector<float> const &flux1In)
{
	std::vector<std::string> lines;

	// (THE DOOR: the card's numbers made sound once, here: past this line none of them is a none or endless, so the plain comparisons below are safe)
	std::vector<float> const cells = AvPxFlow_SoundCells(cellsIn), cells1 = AvPxFlow_SoundCells(cells1In);
	std::vector<float> const water0 = AvPxFlow_SoundAmounts(water0In), flux0 = AvPxFlow_SoundAmounts(flux0In), water1 = AvPxFlow_SoundAmounts(water1In), flux1 = AvPxFlow_SoundAmounts(flux1In);

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells || IsNaN(cellMm) || !(cellMm > 0.0) || IsNaN(stepSeconds) || !(stepSeconds > 0.0))
	{
		return lines;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ;
	bool const two = !cells1.empty();

	if (cells.size() != count * 4u || water0.size() != count || flux0.size() != count * 4u
		|| (two && (cells1.size() != count * 4u || water1.size() != count || flux1.size() != count * 4u)))
	{
		return lines;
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
		std::string line = std::string("AvPx water flow: ") + where[k] + " (" + std::to_string(x) + " " + std::to_string(z) + "):";
		bool any = false;

		for (int sheet = 0; sheet < (two ? 2 : 1); sheet++)
		{
			std::vector<float> const &its = sheet == 0 ? cells : cells1;
			std::vector<float> const &flux = sheet == 0 ? flux0 : flux1;

			if (!(its[c * 4u] > 0.5f))
			{
				continue;
			}

			double const water = AvPxFlow_Clean(sheet == 0 ? water0[c] : water1[c]);
			double const sends[4] = { AvPxFlow_Clean(flux[c * 4u]), AvPxFlow_Clean(flux[c * 4u + 1u]), AvPxFlow_Clean(flux[c * 4u + 2u]), AvPxFlow_Clean(flux[c * 4u + 3u]) };
			double const alongX = sends[0] - sends[1], alongZ = sends[2] - sends[3];
			double const speed = water > 0.1 ? sqrt(alongX * alongX + alongZ * alongZ) / water * cellMm / stepSeconds : 0.0;

			line += std::string(any ? ";" : "") + (sheet == 0 ? " under the sky" : " under cover") + " ground y " + AvPxFlow_Number((double)its[c * 4u + 3u], 0) + ", water "
				+ AvPxFlow_Number(water, 1) + " mm, sent +x " + AvPxFlow_Number(sends[0], 3) + " -x " + AvPxFlow_Number(sends[1], 3) + " +z " + AvPxFlow_Number(sends[2], 3) + " -z "
				+ AvPxFlow_Number(sends[3], 3) + " mm in the last step, " + AvPxFlow_Number(speed, 0) + " mm/s";
			any = true;
		}

		lines.push_back(any ? line : line + " no ground on either sheet");
	}

	return lines;
}

// THE PICTURES THE DRAWING READS AT ONE PLACE, AS SENTENCES (snowCardRead.psh makes them each frame): for the cell (px, pz) and the four beside it, on each
// sheet: the water the drawing reads there (carried into cells with no ground of their own), whether a pool may stand (1) or the water runs off (0), and the
// third number: 0.5 where the second sheet holds A GHOST, the copy of the first sheet's cell across a way in (snowPools.fxh THE JOIN OF THE WATER'S TWO SHEETS).
// read0, read1: four numbers a cell as the card holds them; read1 empty with one sheet. A cell off the map is left out; arrays of another length: nothing said
inline std::vector<std::string> AvPxFlow_ReadLines(int px, int pz, int cellsX, int cellsZ, std::vector<float> const &read0In, std::vector<float> const &read1In)
{
	std::vector<std::string> lines;

	// (THE DOOR: the card's numbers made sound once, here: past this line none of them is a none or endless, so the plain comparisons below are safe)
	std::vector<float> const read0 = AvPxFlow_SoundNumbers(read0In), read1 = AvPxFlow_SoundNumbers(read1In);

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > kAvPxFlowMostCells)
	{
		return lines;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ;
	bool const two = !read1.empty();

	if (read0.size() != count * 4u || (two && read1.size() != count * 4u))
	{
		return lines;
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

		for (int sheet = 0; sheet < (two ? 2 : 1); sheet++)
		{
			std::vector<float> const &read = sheet == 0 ? read0 : read1;
			float const third = read[c * 4u + 2u];

			line += std::string(sheet == 0 ? " under the sky water " : "; under cover water ") + AvPxFlow_Number((double)read[c * 4u], 1) + " mm, a pool may stand "
				+ AvPxFlow_Number((double)read[c * 4u + 1u], 2) + ", third number " + AvPxFlow_Number((double)third, 2) + ((third > 0.25f && third < 0.75f) ? " (A GHOST)" : "");
		}

		lines.push_back(line);
	}

	return lines;
}

#endif
