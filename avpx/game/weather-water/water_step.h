// water_step.h: THE WATER'S STEP, as plain sums: the one way the water moves. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
// The card runs it (snowCardFlux.psh holds these sums line for line), and a test runs them first (tests/water_step_test.cpp), as water_level_read.h is for
// the level's reader: a line is changed here and held by its rows before it is changed in the shader.
//
// WHY THIS STEP. What was seen: the underground flooded slowly, spreading to new cells at about a metre a second, while the outside stood full of water.
// A step that moves a SHARE OF THE SURFACE'S DROP between two cells (the card's first: a fifth of the drop a step, never more than friction lets through) does
// not know how deep the water is. A fifth of a 10 mm drop is 2 mm whether the water is a film or a metre deep: so the deeper the water, the slower it runs, and
// on a nearly level floor a knee-high flood moves at a few centimetres a second. Measured on a level with that step: 95 to 97 in 100 of the deep pairs were held
// by the share, and friction alone would have let 12 to 130 times more through. More, shorter steps do not reach it: the share's flow falls with the slope,
// friction's with its square root. So the water keeps its FLOW, as below.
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
// of the flicker that a kept share of the last step's flow once made in the deep pools. De Almeida's weighting
// (equation 41: the pair's old flow mixed with the flows of the two pairs in line with it) calms it, but laid everywhere it slows a flood's front. So it is
// laid only where the flow is slow against the speed a wave travels in that depth (ours, not the paper's), and, since 2026-12-24, where a JUMP is (below):
//     theta = 1 - calm x saturate( 1 - 2 x |q| / (h x sqrt(g h)) ),     q is taken as theta x q + (1 - theta) / 2 x (the two pairs in line)
// calm is A SECOND'S share, told for a step of a sixtieth of a second (0.1) and scaled to the step's own length. Told a step, as the paper has it, a card
// stepped four times a frame mixed four times as much a second, and the same doorway passed a tenth more water (sixteen steps: a fifth more): the one thing
// in the step that was not in metres and seconds. (The scaled share is held to 1: it would pass that only at a step of a sixth of a second, and the card's
// longest step is a sixtieth.)
// and only between cells that all hold water over each other's ground (never at an end, a fall or a dry neighbour, where it would spread a nothing inward),
// and A PAIR WITH A REAL DROP OF ITS OWN IS LEFT ALONE WHILE IT RUNS WITH THE PAIRS IN LINE (ours: the weight fades to nothing by 30 mm of drop across the
// pair). Such a pair is driven by its drop, and mixed with the slower pairs in line it loses its flow: a doorway one cell wide, where the water comes in from
// the sides, passed under half of what its head gives, and a pool kept at 200 mm ten cells from a drop under three quarters of its weir.
// A JUMP (2026-12-24, from the foot of a flooded stair, "like broken glass"): the weighting above is off from half a wave's speed up, on purpose, so nothing calmed the
// place where fast water runs into slower water, and there the water stood in steps a metre high between cells side by side. Now WATER THAT ARRIVES FASTER THAN ITS OWN
// WAVE AND IS SLOWED BY THE PAIR AHEAD is weighted whatever its own speed and drop, by AvPxStep_JumpWeight below. It is told across the span from the pair behind to the pair
// ahead (so it does not flip from tooth to tooth): a ramp of the Froude number the water arrives with (0.65 to 1.05) times a ramp of the share its speed falls by (whole at
// 3 tenths). The weighting is then the larger of the step's own and the jump's. In a steady line the three flows are equal, nothing is slowed, and the jump moves nothing there.
// BUT A PAIR THAT RUNS AGAINST BOTH THE PAIR BEFORE IT AND THE PAIR AFTER IT IN LINE IS ONE TOOTH OF A ZIGZAG, and its drop is the zigzag's own height: it
// keeps the weighting whatever its drop. Without this a zigzag over 30 mm switched off the one thing that kills it, and GREW: found on a level, at a flooded
// stair's foot, 2 to 3 m of water whose cells side by side stood up to 1.9 m apart, high and low in turn, and never settled. On 3 m of still water a metre's zigzag went to more than three metres apart within
// seconds; it is now under a tenth of a metre after five (tests/water_step_test.cpp). BOTH, not either: a crest that pours two ways (a kerb's top, the cell a
// fall lands in) runs against the pair on its other side and WITH the pair beyond, and so does a hollow filling from two sides; those are streams, and with
// "either" the crest passed a third of what it should (the same test holds it).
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
// carried flow, whole, and from half the head on it is the run's own: still water that falls half a head gains the speed a wave travels at in that head, so
// the two meet there. (It was that flow over 1 - s, s the low side's rise over half the head: a ledge then passed MORE as the pool below reached it, and a pool
// standing at its ledge pulsed: its feed rose, the cell above was drawn down, the pool sank under the ledge again, a turn every 68 steps.)
// That hold also sits on every FRONT on a level floor (wet beside dry: the low side is at the edge, s is 0): the front's flow is held to the edge's flow of the
// head behind it. A dam's breach passes 0.93 x h^1.5 where the edge's flow is 3.13, so the hold binds nothing there; it is said so that nobody is surprised
// to find a hold on a level floor.
//
// THE WATER CARRIES ITS OWN SPEED ALONG. The paper's sum leaves this out, and says so: it is written for slow floods. Without it, water that gets thinner
// along its way gets faster and pays nothing for it. Measured on a level, each pair's speed taken with the surface of the cell it runs INTO: along four cells
// of yard the surface's height and the speed's height (v x v / 2g) together stayed level, as they should (6.22 m); through a doorway 3 m wide they ROSE 90 mm
// (it passed 6.16 m3/s a metre where that height over its sill gives a weir 4.37), and in the level corridor behind it A METRE MORE within five cells (959 mm
// of water at 6.4 m/s), where in real water that sum can only fall. With the term below the same run reads 6.29 to 6.30 m along the yard, 6.28 at the door,
// 6.26 and 6.23 in the corridor (1291 mm at 3.5 m/s), and the door passes 4.64 for a weir of 4.58.
// So WHERE THE WATER GATHERS SPEED ALONG ITS WAY (the pair is faster than the pair its water comes from, the same way) the
// run's flow also loses the speed's height it gathers:
//     h x ( speed here ^2 - speed behind ^2 ) / ( 2 x cell )      a second (the gathering form of Stelling and Duinmeijer 2003, International Journal for
//                                                                 Numerical Methods in Fluids 43: gathering speed costs real water no height: a mouth, an edge)
// A pair's speed is its flow over the water standing at it, each held to the ceiling: the flow is the last step's and the water this step's, and where the
// water has since fallen away (a front's thin edge, a cell emptied, a wrong number off the card) flow over water is past any real speed, and the term takes its
// square. Along the pair's own line only: water turning a corner carries no speed round it.
// WHERE THE WATER SLOWS NOTHING IS TAKEN: the paper's own sum stands there. That is where it was never the fault (speed is made from nothing only where water
// gathers it). The same paper's form for slowing water (what goes through the far cell's middle less what comes through the near one's, each at the speed of
// the pair it comes from) was tried and is OUT: at a chute's foot into a kept pool it surged without end (the floor's water ranged 795 mm, cells ran dry
// between surges, 0.6 of the flow passed), where without it the pool stands still against the chute (tests/water_step_test.cpp holds that).
// (Before this the step held a run to "no more speed than its own drop gives"; that bound only where a flow grows along its line, and held nothing in a
// corridor, where the same flow passes every pair.)
//
// Every number comes from a level or from the card (Tao 3): a cell with no ground, no water, or a number that is none gives no flow, and nothing is divided by
// a depth that is not there. Nothing of the game is in here.

#ifndef WATER_STEP_H
#define WATER_STEP_H

#include <math.h>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)

float const kAvPxStepGravity = 9810.0f;    // mm a second a second
float const kAvPxStepWeir = 1.70f;         // the weir's number, metres and seconds (a broad edge)
float const kAvPxStepLeast = 0.01f;        // mm: a pair with less than this standing over its higher ground passes nothing
float const kAvPxStepPast = 0.5f;          // of the upper head: the low side risen this far over the edge, the fall's hold is gone
float const kAvPxStepCalmASecond = 60.0f;  // the weighting's share is told for a step of 1 / this of a second, and scaled to the step's own length
float const kAvPxStepCalmDrop = 30.0f;     // mm (ours): a pair whose two surfaces differ by this much, running WITH the pairs in line, is driven by its drop and gets none of the weighting
float const kAvPxStepJumpFrom = 0.65f;     // (ours) the Froude number water arrives with at which a jump starts to count. From 0.5 it reached a level channel at 8.8 m2/s and left a kick there 171 to 259 mm apart; from 0.65 the channel is as it was
float const kAvPxStepJumpTo = 1.05f;       // (ours) and the one from which it counts whole: a little over the wave's own speed, so water only just fast enough is told at its full
float const kAvPxStepJumpSlowed = 0.3f;    // (ours) the share of its speed the water loses to the pair ahead at which a jump counts whole (3 tenths)
float const kAvPxStepJumpShare = 0.5f;     // (ours) the most of the weighting a jump asks for, told for a step of 1 / kAvPxStepCalmASecond of a second: half of what the pairs in line would mix in

// The step's numbers: the cell's side (mm), the step's length (s), Manning's n, the fastest water runs (mm a second), and the most of the weighting (0.1)
struct AvPxStepNumbers
{
	float cellMm, stepSeconds, roughness, speedCapMms, calm;
};

// A CELL THAT IS FULL REFUSES WHAT IS SENT TO IT (2026-12-24). A cell holds a most (the card's cap: 10 m of water). The step that adds what was sent used to
// cut a cell at its most, and what was cut was gone: the sender had already taken it off its own water. So the hold is where the sending is worked out: a
// pair sends toward a cell no more than a share of the ROOM that cell has left (its most less its water). The share is an eighth, as a cell has at most
// eight givers in a step: its four sides, three falls of their own, and the rain. Both ends of a pair read the same two cells, so both work out the same
// number, and what is not sent stays with the sender
float const kAvPxStepNoMost = 1.0e30f;    // a cell given no most: it has room for anything
float const kAvPxStepRoomShare = 0.125f;  // of the room a cell has left: the most one giver may send it in a step

// A cell: its ground (y, mm, y grows down), its water (mm), whether it is there at all, and the most it holds (mm; kAvPxStepNoMost when not said)
struct AvPxStepCell
{
	float ground, depth;
	bool has;
	float most = kAvPxStepNoMost;
};

// THE MOST ONE GIVER MAY SEND A CELL IN A STEP, mm of depth: a share of the room it has left. A most that is no number, or under nothing, is no room at all
inline float AvPxStep_Takes(AvPxStepCell cell)
{
	if (IsNaN(cell.most) || !(cell.most > 0.0f))
	{
		return 0.0f;
	}

	float const depth = (IsNaN(cell.depth) || !(cell.depth > 0.0f)) ? 0.0f : cell.depth;
	float const room = cell.most - depth;

	return room > 0.0f ? room * kAvPxStepRoomShare : 0.0f;
}

inline float AvPxStep_Saturate(float v)
{
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// a number that is one, or 0
inline float AvPxStep_Clean(float v)
{
	return (!IsNaN(v) && v > -1.0e30f && v < 1.0e30f) ? v : 0.0f;
}

// A WAY IS AS WIDE AS ITS CLEAR LINES (2026-12-24). A pair's side may be partly closed (a wall over half of it, a post): the table gives each way a WIDTH, the
// share of its side the water has: a third, two thirds, or all of it (water_under_cover.h AvPxUnderCover_OfThreeLines). The step's sums are told for a mm of
// OPEN side, so nothing in them changes; the width stands at their two ends:
//   - what a cell SENDS through a side is the pair's flow times the width (AvPxStep_ThroughWidth);
//   - what the card KEPT of a pair is what was sent (less what came back): over the width again, it is the flow the sums take as the pair's own of the last
//     step (AvPxStep_PerOpenSide). Read as it was kept, a narrow pair would be told each step that it had run slower than it did, and it would never get up
//     to its speed (a row holds that: a third as wide must pass about a third, not a twentieth).
// Both ends of a pair hold the same width, so both still come to the same number.
// A WAY THAT NARROWS WHILE THE WATER RUNS (a door shutting across it, when a mover's cells of the map are made again). What the card kept of a pair was SENT
// through the width the pair had in the step that sent it, so it is read over THAT width: AvPxStep_PerOpenSide(kept, the width it was sent through). Read
// over this step's width, a door closing by half would tell its gap that the water had run twice as fast through it as it did, the next step would send that
// on, and the flow a mm of the gap would grow each step the door closed, to the speed's ceiling: water flung out of a shutting door by a wrong sum, not by
// any head behind it. Where nothing moves the two widths are the same number, and nothing changes.
// A width that is no number, or under nothing, is no way at all; over 1, all
inline float AvPxStep_Width(float width)
{
	return (IsNaN(width) || !(width > 0.0f)) ? 0.0f : (width < 1.0f ? width : 1.0f);
}

inline float AvPxStep_ThroughWidth(float sends, float width)
{
	return AvPxStep_Clean(sends) * AvPxStep_Width(width);
}

inline float AvPxStep_PerOpenSide(float kept, float width)
{
	float const open = AvPxStep_Width(width);

	return open > 0.0f ? AvPxStep_Clean(kept) / open : 0.0f;
}

// THROUGH A GAP A MOVER NARROWS, THE WATER SQUIRTS (2026-12-29). Water pushed through a gap by a head runs no faster than that head gives it (Torricelli:
// the root of 2 g times the drop across the gap, the brink's own law). The step's sums are told for a mm of OPEN side and send that times the width, so a
// gap that narrows already sends less water; what holds its SPEED is this: through a side a mover narrows (AvPxStep_Narrowed), a pair's flow a mm of the
// gap is held to the water standing at the pair times that speed (AvPxStep_Squirt). So a door shutting on a full room sends a thinner and thinner jet at
// the speed of the room's head, and never more water than the room holds (AvPxStep_Scale still holds every cell to its water). A side no mover narrows is
// the step as it was: the level's walls and the table's thirds are not gaps a jet leaves.
// A side is NARROWED when its width now is under the width the level's own map gives it with no mover in it (the card's widths with no mover: a mover's
// window of the map writes both). Not the width at the level's start: a door that starts shut would then never squirt as it shut again
inline bool AvPxStep_Narrowed(float widthNow, float widthWithNoMover)
{
	return AvPxStep_Width(widthNow) < AvPxStep_Width(widthWithNoMover);
}

// the flow a mm of a narrowed gap held to the water standing at it (head, mm) times the speed its drop across the gap gives (drop, mm, surface to surface):
// mm2 a second a mm of open side, either way. A head or a drop that is no number, or none, holds the flow to nothing
inline float AvPxStep_Squirt(float flow, float head, float drop)
{
	float const h = AvPxStep_Clean(head) > 0.0f ? AvPxStep_Clean(head) : 0.0f, d = AvPxStep_Clean(drop) > 0.0f ? AvPxStep_Clean(drop) : 0.0f;
	float const jet = h * sqrtf(2.0f * kAvPxStepGravity * d);
	float const f = AvPxStep_Clean(flow);

	return f > jet ? jet : (f < -jet ? -jet : f);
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
	if (IsNaN(depthMm) || !(depthMm > 0.0f) || IsNaN(dropMm) || !(dropMm > 0.0f))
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

// THE WATER STANDING AT A PAIR, mm: over the higher of its two grounds, up to the higher of its two surfaces; 0 where the pair has none (a cell that is not
// there, no water on either, a number that is none). A pair's speed is its flow over this
inline float AvPxStep_Head(AvPxStepCell me, AvPxStepCell partner)
{
	if (!me.has || !partner.has)
	{
		return 0.0f;
	}

	float const depthMe = AvPxStep_Clean(me.depth) > 0.0f ? AvPxStep_Clean(me.depth) : 0.0f, depthPartner = AvPxStep_Clean(partner.depth) > 0.0f ? AvPxStep_Clean(partner.depth) : 0.0f;
	float const bedMe = -me.ground, bedPartner = -partner.ground;
	float const head = ((bedMe + depthMe) > (bedPartner + depthPartner) ? (bedMe + depthMe) : (bedPartner + depthPartner)) - (bedMe > bedPartner ? bedMe : bedPartner);

	return (!IsNaN(head) && head > kAvPxStepLeast && (depthMe > 0.0f || depthPartner > 0.0f) && !IsNaN(bedMe) && !IsNaN(bedPartner)) ? head : 0.0f;
}

// WHAT THE CARD KEEPS OF A PAIR beside its flow, for each cell's four sides (snowCardPairs.psh): the water standing at it, with the pair's KIND as its sign:
// over 0 a wet pair, under 0 a fall, 0 neither (or next to nothing standing there). A wet pair is never a fall (its lower surface is over both grounds), so
// one number says all three. The card's flux pass reads a cell's own four and, from each partner, the partner's number for its own far side: the pair past
// the partner is the partner's to know, and both ends of a pair read the same stored number. From it the step takes: the weighting's "three wet pairs in
// line" (all three over 0), whether the pair behind or ahead is a fall (under 0), and the water standing at each (its size)
inline float AvPxStep_PairStands(AvPxStepCell a, AvPxStepCell b)
{
	float const head = AvPxStep_Head(a, b);

	return head > 0.0f ? (AvPxStep_WetPair(a, b) ? head : (AvPxStep_IsAFall(a, b) ? -head : 0.0f)) : 0.0f;
}

// a speed held to the ceiling, either way
inline float AvPxStep_HeldSpeed(float speed, AvPxStepNumbers const &n)
{
	return speed > n.speedCapMms ? n.speedCapMms : (speed < -n.speedCapMms ? -n.speedCapMms : speed);
}

// THE JUMP'S SHARE FOR A STEP OF THIS LENGTH: told for a sixtieth of a second (kAvPxStepJumpShare, 0.5) and taken to the step's length by its power, so the water is
// smoothed as much in each sixtieth of a second whatever the step (four steps of a two hundred and fortieth keep exactly half). 0 to 1; a step that is no number, or none
// long, gives 0. It depends on the step's length alone: the card's sender works it out once and sends it in a constant, and the measure calls it too (nobody writes the power twice)
inline float AvPxStep_JumpShare(float stepSeconds)
{
	if (IsNaN(stepSeconds) || !(stepSeconds > 0.0f) || !(stepSeconds < 1.0e6f))
	{
		return 0.0f;
	}

	return AvPxStep_Saturate(1.0f - powf(1.0f - kAvPxStepJumpShare, stepSeconds * kAvPxStepCalmASecond));
}

// A JUMP: water that arrives faster than its own wave and is slowed by the pair ahead is calmed whatever this pair's own speed and drop. The share of the weighting it asks
// for this step, 0 to 1 (0 where there is no jump). q, before, after: the flows (mm2 a second a mm of side) of this pair, of the pair across my other side (+ toward me) and of the
// pair past my partner (+ on away from it), + from me toward my partner as in AvPxStep_Pair; headBefore, headAfter: the water standing at those two pairs (AvPxStep_Head). The water
// ARRIVES through the pair behind it (the pair before me when q runs toward my partner, the pair after my partner when it runs toward me): its speed is that pair's flow over
// the water standing at it, its Froude number that speed over its wave's, sqrt(g x what stands there). It is SLOWED by the pair ahead: the share its speed falls by from the pair
// behind to the pair ahead (a pair ahead that runs back counts as whole). The jump is the two ramps multiplied, each held to 0 to 1. Swapping the ends changes nothing:
//     AvPxStep_JumpWeight(q, before, after, headBefore, headAfter, n) == AvPxStep_JumpWeight(-q, -after, -before, headAfter, headBefore, n)
inline float AvPxStep_JumpWeight(float q, float before, float after, float headBefore, float headAfter, AvPxStepNumbers const &n)
{
	float const way = q > 0.0f ? 1.0f : -1.0f;
	float const standsIn = AvPxStep_Clean(q > 0.0f ? headBefore : headAfter), standsOut = AvPxStep_Clean(q > 0.0f ? headAfter : headBefore);
	float const speedIn = standsIn > kAvPxStepLeast ? way * AvPxStep_Clean(q > 0.0f ? before : after) / standsIn : 0.0f;
	float const speedOut = standsOut > kAvPxStepLeast ? way * AvPxStep_Clean(q > 0.0f ? after : before) / standsOut : 0.0f;
	float const froudeIn = standsIn > kAvPxStepLeast ? speedIn / sqrtf(kAvPxStepGravity * standsIn) : 0.0f;
	float const slowed = speedIn > 0.0f ? (speedIn - speedOut) / speedIn : 0.0f;
	float const jump = q != 0.0f ? AvPxStep_Saturate((froudeIn - kAvPxStepJumpFrom) / (kAvPxStepJumpTo - kAvPxStepJumpFrom)) * AvPxStep_Saturate(slowed / kAvPxStepJumpSlowed) : 0.0f;

	return AvPxStep_JumpShare(n.stepSeconds) * jump;
}

// THE PAIR'S FLOW AFTER THIS STEP, mm of depth a step, + from me toward my partner. last: the pair's flow after the last step, the same way round (what I sent
// that way less what it sent back). lastBefore: the same for the pair across my OTHER side (+ means toward me from behind, on toward my partner); lastAfter:
// for the pair across my partner's FAR side (+ means on away from it). Both always given, 0 where there is no pair. headBefore, headAfter: the water standing
// at each of those two pairs (AvPxStep_Head), 0 where there is none: their flows over these are the speeds the water arrives and leaves with. inLine: those two pairs and this one are
// all wet pairs (AvPxStep_WetPair): only then the weighting. beforeIsAFall, afterIsAFall: whether each of those two pairs is itself a fall (AvPxStep_IsAFall): a
// stream that comes DOWN A FALL to an edge goes over at its own flow, water that comes ALONG A FLOOR adds nothing to the edge's own flow (said true where it
// is not known: then what arrives always counts). narrowed: a mover narrows this pair's side (AvPxStep_Narrowed): its flow squirts (AvPxStep_Squirt).
// Swapping the ends changes only the sign:
//     AvPxStep_Pair(me, partner, last, before, after, headBefore, headAfter, inLine, n, beforeFall, afterFall, narrowed)
//         == -AvPxStep_Pair(partner, me, -last, -after, -before, headAfter, headBefore, inLine, n, afterFall, beforeFall, narrowed)
inline float AvPxStep_Pair(AvPxStepCell me, AvPxStepCell partner, float last, float lastBefore, float lastAfter, float headBefore, float headAfter, bool inLine,
                           AvPxStepNumbers const &n, bool beforeIsAFall = true, bool afterIsAFall = true, bool narrowed = false)
{
	if (!me.has || !partner.has || IsNaN(n.cellMm) || !(n.cellMm > 0.0f) || IsNaN(n.stepSeconds) || !(n.stepSeconds > 0.0f))
	{
		return 0.0f;
	}

	float const depthMe = AvPxStep_Clean(me.depth) > 0.0f ? AvPxStep_Clean(me.depth) : 0.0f, depthPartner = AvPxStep_Clean(partner.depth) > 0.0f ? AvPxStep_Clean(partner.depth) : 0.0f;
	// heights, up: a surface is its water less its ground's y
	float const bedMe = -me.ground, bedPartner = -partner.ground;
	float const topMe = bedMe + depthMe, topPartner = bedPartner + depthPartner;
	float const ledge = bedMe > bedPartner ? bedMe : bedPartner;
	float const head = (topMe > topPartner ? topMe : topPartner) - ledge;   // the water standing over the higher ground

	if (IsNaN(head) || !(head > kAvPxStepLeast) || (depthMe <= 0.0f && depthPartner <= 0.0f) || IsNaN(bedMe) || IsNaN(bedPartner))
	{
		return 0.0f;
	}

	float const q = AvPxStep_ToFlow(AvPxStep_Clean(last), n), before = AvPxStep_ToFlow(AvPxStep_Clean(lastBefore), n), after = AvPxStep_ToFlow(AvPxStep_Clean(lastAfter), n);
	float const down = topMe > topPartner ? 1.0f : (topMe < topPartner ? -1.0f : 0.0f);   // the way the surface falls: + toward my partner; 0 when the two are level, said so to both ends
	float const low = topMe < topPartner ? topMe : topPartner;
	float const lowOver = low - ledge > 0.0f ? low - ledge : 0.0f;           // the low side's rise over the edge
	float const past = AvPxStep_Saturate(lowOver / (kAvPxStepPast * head));  // 0 at the edge, 1 from half the head over it
	float const drop = topMe > topPartner ? topMe - topPartner : topPartner - topMe;   // the pair's own drop, surface to surface
	// WHAT A FALL CARRIES: the edge's own flow (the water over the ledge at the speed a wave travels in it), or a stream that comes down a fall to the edge at
	// its own flow, whichever is more; never more than friction lets through. Water that came along a floor counts for nothing here
	float const edgeFlow = head * sqrtf(kAvPxStepGravity * head);
	float const came = down > 0.0f ? (before > 0.0f ? before : 0.0f) : (down < 0.0f ? (after < 0.0f ? -after : 0.0f) : 0.0f);   // what the pair in line behind the upper cell brings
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
		// the weighting, only where the water is slow for its depth and the three pairs in line are wet. A pair with a drop of its own is excused by it unless
		// it runs against BOTH the pair before it and the pair after it: then it is a zigzag's tooth (the top of this file)
		float const calm = AvPxStep_Saturate(n.calm * n.stepSeconds * kAvPxStepCalmASecond);   // the share for a step of this length
		bool const against = q * before < 0.0f && q * after < 0.0f;
		float const byDrop = against ? 1.0f : AvPxStep_Saturate(1.0f - drop / kAvPxStepCalmDrop);
		// the step's own weighting (slow water, none for a drop of its own) and the jump's, whichever is larger
		float const weight = calm * AvPxStep_Saturate(1.0f - 2.0f * fabsf(q) / edgeFlow) * byDrop;
		float const jumpWeight = AvPxStep_JumpWeight(q, before, after, headBefore, headAfter, n);
		float const theta = inLine ? 1.0f - (weight > jumpWeight ? weight : jumpWeight) : 1.0f;
		float const old = theta * q + (1.0f - theta) * 0.5f * (before + after);
		float const friction = 1.0f + (kAvPxStepGravity * 0.001f) * n.stepSeconds * n.roughness * n.roughness * (fabsf(q) * 1.0e-6f) / powf(head * 0.001f, 7.0f / 3.0f);

		// THE WATER CARRIES ITS OWN SPEED ALONG: where this pair is faster than the pair its water comes from, the same way, it loses the speed's height it
		// gathers; where it is slower, nothing. Each speed is a flow over the water standing at its pair, held to the ceiling
		float const standsBefore = AvPxStep_Clean(headBefore), standsAfter = AvPxStep_Clean(headAfter);
		float const speedHere = AvPxStep_HeldSpeed(q / head, n);
		float const speedBefore = standsBefore > kAvPxStepLeast ? AvPxStep_HeldSpeed(before / standsBefore, n) : 0.0f;
		float const speedAfter = standsAfter > kAvPxStepLeast ? AvPxStep_HeldSpeed(after / standsAfter, n) : 0.0f;
		float const speedFrom = q > 0.0f ? speedBefore : speedAfter;   // of the pair this pair's water comes from
		float carry = 0.0f;

		if (q != 0.0f && speedHere * speedFrom >= 0.0f && fabsf(speedHere) > fabsf(speedFrom))
		{
			carry = (q > 0.0f ? 1.0f : -1.0f) * head * (speedHere * speedHere - speedFrom * speedFrom) * n.stepSeconds / (2.0f * n.cellMm);
		}

		flow = (old - carry - kAvPxStepGravity * head * n.stepSeconds * (topPartner - topMe) / n.cellMm) / friction;

		// JUST PAST A FALL: the flow toward the low side held to what the fall itself carries, until the low side stands half the head over the edge
		if (past < 1.0f && flow * down > carried)
		{
			flow = down * carried;
		}

		float const ceiling = head * n.speedCapMms;

		flow = flow > ceiling ? ceiling : (flow < -ceiling ? -ceiling : flow);
	}

	// THROUGH A GAP A MOVER NARROWS: no faster than the head across it gives (above)
	if (narrowed)
	{
		flow = AvPxStep_Squirt(flow, head, drop);
	}

	// A FULL CELL REFUSES (above): toward my partner no more than it takes, toward me no more than I take
	float const sends = AvPxStep_Clean(AvPxStep_ToSends(flow, n));
	float const takenThere = AvPxStep_Takes(partner), takenHere = AvPxStep_Takes(me);

	return sends > 0.0f ? (sends < takenThere ? sends : takenThere) : (-sends < takenHere ? sends : -takenHere);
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
