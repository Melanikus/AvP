// water_step.h: THE WATER'S STEP WITH A FLOW THAT KEEPS GOING, as plain sums. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
// A PROOF, not yet what the card runs: the card's step is still snowCardFlux.psh's. This file is the new step's sums for a test to run first
// (tests/water_step_test.cpp), as water_level_read.h is for the level's reader; the shader is written from it, line for line, once its rows hold.
//
// WHY. Asked about in these words, relayed: "the underground is still slowly flooding (faster but not 4m/s, more like 1m/s spread to new tiles) while the
// outside is full of water".
// The card's step moves a FIFTH OF THE SURFACE'S DROP between two cells each step (never more than friction lets through). A fifth of a 10 mm drop is 2 mm
// whether the water is a film or a metre deep: so the deeper the water, the slower it runs, and on a nearly level floor a knee-high flood moves at a few
// centimetres a second. Measured on a level (water_flow_tell.h): 95 to 97 in 100 of the deep pairs were held by that share, and friction alone would have let
// 12 to 130 times more through. More, shorter steps do not reach it: the share's flow falls with the slope, friction's with its square root.
//
// THE STEP (the "local inertial" form of the shallow water equations: Bates, Horritt and Fewtrell 2010, as equation 23 of de Almeida, Bates, Freer and Souvignet
// 2012, Water Resources Research 48, W05528, whose equation 41 is the weighting below). Each PAIR of cells side by side keeps its FLOW q
// from step to step (m2/s a metre of the side between them):
//     q' = ( q - g x h x dt x the surface's slope ) / ( 1 + g x dt x n^2 x |q| / h^(7/3) )
// h is the water standing over the HIGHER of the two grounds, n Manning's roughness. Gravity pushes by the depth, so deep water gathers speed as deep water does;
// friction sits in the division, so it can never push the flow the other way. Left alone on a slope the flow ends exactly on Manning's speed for its depth.
// ON THE CARD each cell keeps what it SENT toward each side last step, and a pair's q is what one end sent less what the other sent back. A small pass before
// each step (snowCardPairs.psh) writes that for each cell's four sides, with each pair's kind (a wet pair, a fall), so the step's own pass reads five cells
// and both ends of a pair read the same stored numbers; the sums below change only their sign when the ends are swapped. (Read straight from nine cells, the
// game's shader compiler took twelve minutes over the pass.)
//
// CALM WHERE THE WATER IS SLOW FOR ITS DEPTH. Plain, the step never lets a pool lie still: water falling unevenly into one end sets a swell running, the size
// of the flicker that was taken out of the old step (in these words, relayed: "-rendercarddamp=0 ... This fixed the flicker at 1000 yes"). De Almeida's weighting
// (equation 41: the pair's old flow mixed with the flows of the two pairs in line with it) calms it, but laid everywhere it slows a flood's front. So it is
// laid only where the flow is slow against the speed a wave travels in that depth (ours, not the paper's):
//     theta = 1 - calm x saturate( 1 - 2 x |q| / (h x sqrt(g h)) ),     q is taken as theta x q + (1 - theta) / 2 x (the two pairs in line)
// and only between cells that all hold water over each other's ground (never at an end, a fall or a dry neighbour, where it would spread a nothing inward),
// and only on a pair whose own drop is next to none (a trial, ours: the weight fades to nothing by 30 mm of drop across the pair). A pair with a real drop is
// driven by it, and mixed with the slower pairs in line it loses its flow: a doorway one cell wide, where the water comes in from the sides, passed under half
// of what its head gives.
//
// A FALL IS NOT A RUN. Where the lower surface lies UNDER the higher ground (water going over an edge: a ledge, a stair's tread, a film on a slope steeper than
// it is deep), nothing downstream can hold the flow back, and the step above would speed it up without end. There the pair carries
//     THE EDGE'S OWN FLOW: the water standing over the edge going over at the speed a wave travels in it, h x sqrt(g x h) (a trial; it was the weir's
//     1.70 x h^1.5 with the same h. The weir's number goes with the POOL's head, and the water at the edge stands at two thirds of that: told by the edge's
//     own water the same flow is 3.13 x h^1.5),
//     or A STREAM THAT COMES DOWN A FALL to the edge (the pair in line behind is itself a fall: a chute), at its own flow, whichever is more; water that comes
//     along a floor never adds to the edge's flow, for it cannot reach an edge faster than that wave,
//     and never more than FRICTION lets that depth run on that drop (Manning's speed, the slope held to 1, under the ceiling),
// and keeps none of it as its own: the cell below takes it as water only. So a stair is a chute fed by the edge at its top, and a tall fall passes what a real
// edge passes (tests/water_step_test.cpp holds a kept pool beside a drop within 15 in 100 of its weir). JUST PAST A FALL (the low side risen over the edge by less than half the upper head) the run's flow toward the low side is held to that same
// carried flow over (1 - s), s the low side's rise over half the head: whole at the edge, gone by half, so the pair does not jump as a pool reaches its ledge.
// That hold also sits on every FRONT on a level floor (wet beside dry: the low side is at the edge, s is 0): the front's flow is held to the edge's flow of the
// head behind it. A dam's breach passes 0.93 x h^1.5 where the edge's flow is 3.13, so the hold binds nothing there; it is said so that nobody is surprised
// to find a hold on a level floor.
//
// A RUN GAINS NO MORE SPEED THAN ITS DROP GIVES (a trial). Left alone, a pair gathers speed step after step from its own slope until friction over ONE cell
// stops it: a doorway between two pools 150 mm apart ran at the ceiling, 10 m/s, where that head gives 1.7. So toward the low side a pair's speed is held to
//     sqrt( the speed the water arrived at ^2 + 2 g x the pair's own drop )
// the arriving speed being the flow of the pair in line behind over the upper cell's own depth. Water that arrives running keeps its speed, so a slope still
// ends on Manning's speed; water that starts from a still pool gathers speed only as it falls. WHAT IT COSTS, said: a pool KEPT full gives a level tunnel
// what its mouth can pass and no more (its weir; without the hold the step drew one and a half times that), so that tunnel's front is slower by as much.
//
// Every number comes from a level or from the card (Tao 3): a cell with no ground, no water, or a number that is none gives no flow, and nothing is divided by
// a depth that is not there. Nothing of the game is in here.

#ifndef WATER_STEP_H
#define WATER_STEP_H

#include <math.h>

float const kAvPxStepGravity = 9810.0f;    // mm a second a second
float const kAvPxStepWeir = 1.70f;         // the weir's number, metres and seconds (a broad edge)
float const kAvPxStepLeast = 0.01f;        // mm: a pair with less than this standing over its higher ground passes nothing
float const kAvPxStepPast = 0.5f;          // of the upper head: the low side risen this far over the edge, the fall's hold is gone
float const kAvPxStepCalmDrop = 30.0f;     // mm (a trial, ours): a pair whose two surfaces differ by this much is driven by its drop, and gets none of the weighting

// The step's numbers: the cell's side (mm), the step's length (s), Manning's n, the fastest water runs (mm a second), and the most of the weighting (0.1)
struct AvPxStepNumbers
{
	float cellMm, stepSeconds, roughness, speedCapMms, calm;
};

// A cell: its ground (y, mm, y grows down), its water (mm), and whether it is there at all
struct AvPxStepCell
{
	float ground, depth;
	bool has;
};

inline float AvPxStep_Saturate(float v)
{
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// a number that is one, or 0
inline float AvPxStep_Clean(float v)
{
	return (v == v && v > -1.0e30f && v < 1.0e30f) ? v : 0.0f;
}

// mm of depth a step, from mm2 a second across a cell's side, and back
inline float AvPxStep_ToSends(float flow, AvPxStepNumbers const &n)
{
	return flow * n.stepSeconds / n.cellMm;
}

inline float AvPxStep_ToFlow(float sends, AvPxStepNumbers const &n)
{
	return sends * n.cellMm / n.stepSeconds;
}

// THE FREE WEIR: what still water standing headMm over a broad edge passes, as mm2 a second a mm of edge
inline float AvPxStep_WeirFlow(float headMm)
{
	return headMm > 0.0f ? kAvPxStepWeir * 1.0e6f * powf(headMm * 0.001f, 1.5f) : 0.0f;
}

// and as mm of depth a step out of the upper cell
inline float AvPxStep_Weir(float headMm, AvPxStepNumbers const &n)
{
	return AvPxStep_ToSends(AvPxStep_WeirFlow(headMm), n);
}

// THE MOST FRICTION LETS PASS: depthMm of water running down a surface that drops dropMm over a cell, at Manning's speed (the slope held to 1) and no faster
// than the ceiling, as mm2 a second a mm of side
inline float AvPxStep_FrictionFlow(float depthMm, float dropMm, AvPxStepNumbers const &n)
{
	if (!(depthMm > 0.0f) || !(dropMm > 0.0f))
	{
		return 0.0f;
	}

	float const slope = AvPxStep_Saturate(dropMm / n.cellMm);
	float const speed = 1000.0f * powf(depthMm * 0.001f, 2.0f / 3.0f) * sqrtf(slope) / (n.roughness > 0.001f ? n.roughness : 0.001f);

	return depthMm * (speed < n.speedCapMms ? speed : n.speedCapMms);
}

inline float AvPxStep_Friction(float depthMm, float dropMm, AvPxStepNumbers const &n)
{
	return AvPxStep_ToSends(AvPxStep_FrictionFlow(depthMm, dropMm, n), n);
}

// Whether the pair is A FALL, either way round: the lower of the two surfaces lies under the higher of the two grounds
inline bool AvPxStep_IsAFall(AvPxStepCell a, AvPxStepCell b)
{
	float const surfaceA = a.ground - a.depth, surfaceB = b.ground - b.depth;   // y grows down: the lower surface is the larger y, the higher ground the smaller
	return a.has && b.has && (surfaceA > surfaceB ? surfaceA : surfaceB) > (a.ground < b.ground ? a.ground : b.ground);
}

// Whether two cells side by side both hold water over each other's ground (the weighting is laid only along three such pairs in line)
inline bool AvPxStep_WetPair(AvPxStepCell a, AvPxStepCell b)
{
	return a.has && b.has && a.depth > 0.0f && b.depth > 0.0f && a.ground - a.depth < b.ground && b.ground - b.depth < a.ground;
}

// THE KIND OF A PAIR, as the card keeps it for each cell's four sides (snowCardPairs.psh): 1 a wet pair, 2 a fall, 0 neither. A wet pair is never a fall (its
// lower surface is over both grounds), so one number says both. The card's flux pass reads a cell's own four and, from each partner, the partner's number for
// its own far side: the pair past the partner is the partner's to know, and both ends of a pair read the same stored number
inline float AvPxStep_PairKind(AvPxStepCell a, AvPxStepCell b)
{
	return AvPxStep_WetPair(a, b) ? 1.0f : (AvPxStep_IsAFall(a, b) ? 2.0f : 0.0f);
}

// THE PAIR'S FLOW AFTER THIS STEP, mm of depth a step, + from me toward my partner. last: the pair's flow after the last step, the same way round (what I sent
// that way less what it sent back). lastBefore: the same for the pair across my OTHER side (+ means toward me from behind, on toward my partner); lastAfter:
// for the pair across my partner's FAR side (+ means on away from it). Both always given, 0 where there is no pair. inLine: those two pairs and this one are
// all wet pairs (AvPxStep_WetPair): only then the weighting. beforeIsAFall, afterIsAFall: whether each of those two pairs is itself a fall (AvPxStep_IsAFall): a
// stream that comes DOWN A FALL to an edge goes over at its own flow, water that comes ALONG A FLOOR adds nothing to the edge's own flow (said true where it
// is not known: then what arrives always counts). Swapping the ends changes only the sign:
//     AvPxStep_Pair(me, partner, last, before, after, inLine, n, beforeFall, afterFall) == -AvPxStep_Pair(partner, me, -last, -after, -before, inLine, n, afterFall, beforeFall)
inline float AvPxStep_Pair(AvPxStepCell me, AvPxStepCell partner, float last, float lastBefore, float lastAfter, bool inLine, AvPxStepNumbers const &n,
                           bool beforeIsAFall = true, bool afterIsAFall = true)
{
	if (!me.has || !partner.has || !(n.cellMm > 0.0f) || !(n.stepSeconds > 0.0f))
	{
		return 0.0f;
	}

	float const depthMe = AvPxStep_Clean(me.depth) > 0.0f ? AvPxStep_Clean(me.depth) : 0.0f, depthPartner = AvPxStep_Clean(partner.depth) > 0.0f ? AvPxStep_Clean(partner.depth) : 0.0f;
	// heights, up: a surface is its water less its ground's y
	float const bedMe = -me.ground, bedPartner = -partner.ground;
	float const topMe = bedMe + depthMe, topPartner = bedPartner + depthPartner;
	float const ledge = bedMe > bedPartner ? bedMe : bedPartner;
	float const head = (topMe > topPartner ? topMe : topPartner) - ledge;   // the water standing over the higher ground

	if (!(head > kAvPxStepLeast) || (depthMe <= 0.0f && depthPartner <= 0.0f) || !(bedMe == bedMe) || !(bedPartner == bedPartner))
	{
		return 0.0f;
	}

	float const q = AvPxStep_ToFlow(AvPxStep_Clean(last), n), before = AvPxStep_ToFlow(AvPxStep_Clean(lastBefore), n), after = AvPxStep_ToFlow(AvPxStep_Clean(lastAfter), n);
	float const down = topMe >= topPartner ? 1.0f : -1.0f;                   // the way the surface falls: + toward my partner
	float const low = topMe < topPartner ? topMe : topPartner;
	float const lowOver = low - ledge > 0.0f ? low - ledge : 0.0f;           // the low side's rise over the edge
	float const past = AvPxStep_Saturate(lowOver / (kAvPxStepPast * head));  // 0 at the edge, 1 from half the head over it
	float const drop = topMe > topPartner ? topMe - topPartner : topPartner - topMe;   // the pair's own drop, surface to surface
	// WHAT A FALL CARRIES: the edge's own flow (the water over the ledge at the speed a wave travels in it), or a stream that comes down a fall to the edge at
	// its own flow, whichever is more; never more than friction lets through. Water that came along a floor counts for nothing here
	float const edgeFlow = head * sqrtf(kAvPxStepGravity * head);
	float const came = down > 0.0f ? (before > 0.0f ? before : 0.0f) : (after < 0.0f ? -after : 0.0f);   // what the pair in line behind the upper cell brings
	float const arrives = (down > 0.0f ? beforeIsAFall : afterIsAFall) ? came : 0.0f;
	float const mostOfTheTwo = edgeFlow > arrives ? edgeFlow : arrives;
	float const mostByFriction = AvPxStep_FrictionFlow(head, drop, n);
	float const carried = mostOfTheTwo < mostByFriction ? mostOfTheTwo : mostByFriction;
	float flow;

	if (low < ledge)
	{
		flow = down * carried;   // A FALL: it keeps none of its own
	}
	else
	{
		// the weighting, only where the water is slow for its depth, the three pairs in line are wet, and the pair's own drop is next to none
		float const theta = inLine ? 1.0f - n.calm * AvPxStep_Saturate(1.0f - 2.0f * fabsf(q) / edgeFlow) * AvPxStep_Saturate(1.0f - drop / kAvPxStepCalmDrop) : 1.0f;
		float const old = theta * q + (1.0f - theta) * 0.5f * (before + after);
		float const friction = 1.0f + (kAvPxStepGravity * 0.001f) * n.stepSeconds * n.roughness * n.roughness * (fabsf(q) * 1.0e-6f) / powf(head * 0.001f, 7.0f / 3.0f);

		flow = (old - kAvPxStepGravity * head * n.stepSeconds * (topPartner - topMe) / n.cellMm) / friction;

		// JUST PAST A FALL: the flow toward the low side held to what the fall carried, the hold gone by half the head
		if (past < 1.0f && flow * down > carried / (1.0f - past))
		{
			flow = down * carried / (1.0f - past);
		}

		// A RUN GAINS NO MORE SPEED THAN ITS DROP GIVES: toward the low side, no faster than sqrt( the speed it arrived at ^2 + 2 g x the pair's own drop ),
		// the arriving speed told by the upper cell's own depth
		float const upperDepth = down > 0.0f ? depthMe : depthPartner;
		float const arrivedAt = upperDepth > kAvPxStepLeast ? came / upperDepth : 0.0f;
		float const mostByItsDrop = head * sqrtf(arrivedAt * arrivedAt + 2.0f * kAvPxStepGravity * drop);

		if (flow * down > mostByItsDrop)
		{
			flow = down * mostByItsDrop;
		}

		float const ceiling = head * n.speedCapMms;

		flow = flow > ceiling ? ceiling : (flow < -ceiling ? -ceiling : flow);
	}

	return AvPxStep_Clean(AvPxStep_ToSends(flow, n));
}

// NEVER MORE THAN IT HAS: what a cell sends toward its four sides (each 0 or more, mm of depth), all scaled down together when they come to more than its water
inline void AvPxStep_Scale(float sends[4], float depth)
{
	float total = 0.0f;

	for (int k = 0; k < 4; k++)
	{
		sends[k] = AvPxStep_Clean(sends[k]) > 0.0f ? AvPxStep_Clean(sends[k]) : 0.0f;
		total += sends[k];
	}

	float const has = AvPxStep_Clean(depth) > 0.0f ? AvPxStep_Clean(depth) : 0.0f;
	float const scale = total > has ? has / total : 1.0f;

	for (int k = 0; k < 4; k++)
	{
		sends[k] *= scale;
	}
}

#endif
