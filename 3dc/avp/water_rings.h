// water_rings.h: WHEN SOMETHING MAKES RINGS ON THE WATER. A thing makes rings (and is put out, made to float, or marked as in water:
// particle.cpp, ObjectsInWater) on the frames it moves through the water's surface: from where it stood as the frame began (its PrevPosition)
// to where it is now (its Position), the ball around it (its radius) crosses the surface's height, inside the water's rectangle. The rule is
// stock's, as it was in CheckForObjectsInWater; it was moved here on 2026-12-05 for the AvP port, so tests/water_rings_test can run frames
// through it.
//
// WHERE A THING STOOD AS THE FRAME BEGAN. The dynamics keep it for everything they move: each frame, before they move a thing, its
// PrevPosition becomes its Position (dynamics.cpp, the list of what moves). A STATIC thing they leave alone. A static thing that something
// else moves kept the PrevPosition it was given when the level was made: a track object (bh_track.cpp), a binary or link switch's moving
// part (bh_binary_switch.cpp, bh_link_switch.cpp) and a fan (bh_fan.cpp), each moved by its track. From the moment its track took it away
// from its start, it was a thing that had "moved" from its start on every frame, and one whose start and place are on two sides of the water
// rang on every frame, moving or not. So each of their behaviours says when its frame begins (WaterRings_StaticFrameBegins), before
// anything moves it, as the dynamics do for what they move.
//
// A RING A METRE ON AN AVPX SURFACE (added 2026-12-05 for the AvP port). Stock makes a ring on every frame a thing moves through the surface:
// at 60 frames a second that is about 120 rings alive behind anything wading, each born 200 units wide, and as little as 190 units apart.
// Summed on an AvPx surface's fine grid (Colony draws its water every 100 units, stock's default was 500), they stood up as a jagged, stepped
// trench along the thing's way, with the rings' sum held to 256 or not (seen 2026-12-05). Worked out on that grid at 11.5 m/s, the wake's
// sharpest bend between two neighbouring squares was 128 degrees; 104 with a ring a metre alone; 24 with a ring a metre and each ring also
// faded in as it grows, from nothing at its birth to whole at 2400 units (the card's side, in the shaders), under the 36 of one lone ring
// half a second old. Neither half alone does it: this is the game's half. So on an AvPx surface a thing makes a ring:
// - on the frame its ball comes into the surface or leaves it (a splash), and
// - while it wades: when it is first seen, then each time it is kWaterRingsEvery units from its last ring, across the water (x and z).
// A slow thing rings as often per metre as a fast one, and a faster frame rate makes no more rings. Stock's own water keeps stock's rule (a
// ring every frame), as it always was.
//
// Where each thing last rang is kept in a table of kWaterRingsMostThings places, by its dynamics block. A thing not in it rings and takes a
// free place, or with none free, the place of the thing that rang longest ago: that one rings again as soon as it moves, as a new thing does.
// While no more than kWaterRingsMostThings things wade at once, a full table costs at most a ring each. With more, each pushes another out,
// and a thing pushed out rings again each time it comes back: at worst a ring a frame each, stock's own rule. A thing's place is forgotten
// when its dynamics block is freed (dynblock.cpp, DeallocateDynamicsBlock): the free list is a stack, so the next thing made is most often
// given that very block, and it rings as a new thing does. The whole table is forgotten each time a level starts (particle.cpp,
// InitialiseRainDrops).
#pragma once

#include "3dc.h"
#include "dynblock.h"

// Did this thing move through the water's surface this frame: the water at height averageY (y grows downwards) over x from minX to maxX and z
// from minZ to maxZ, the thing a ball of the given radius. False for a thing that hasn't moved this frame. The ball swept from where the frame
// began to now must cross the surface's height, and meet the rectangle in x and in z. Worked out in 64 bits, so a place at the edge of the
// numbers can't wrap round
bool WaterRings_MovedThrough(DYNAMICSBLOCK const *dynPtr, int radius, int minX, int maxX, int minZ, int maxZ, int averageY);

// A static thing's frame begins: where it stands now is where it stood as this frame began. Called by what moves a static thing, each frame,
// before it moves it (TrackObjectBehaveFun, BinarySwitchBehaveFun, LinkSwitchBehaveFun, FanBehaveFun). Does nothing to a thing that isn't
// static: the dynamics keep its PrevPosition
void WaterRings_StaticFrameBegins(DYNAMICSBLOCK *dynPtr);

// A ring a metre: how far a wading thing goes across the water between two of its rings, and how many things the table remembers
int const kWaterRingsEvery = 1000;
int const kWaterRingsMostThings = 256;

// On an AvPx surface: should this thing, which moved through the surface at height averageY this frame (WaterRings_MovedThrough), make a ring
// now. A splash, a thing not in the table, or one kWaterRingsEvery units or more from its last ring: yes, and this is its last ring now.
// Anything else: no. A null thing: yes (nothing to remember it by, so stock's rule)
bool WaterRings_RingNow(DYNAMICSBLOCK const *dynPtr, int radius, int averageY);

// Every thing's last ring forgotten (a level starts)
void WaterRings_Forget(void);

// This thing's last ring forgotten: its dynamics block is freed (DeallocateDynamicsBlock), so whatever is given the block next is a new
// thing. Every other thing's is kept. Nothing happens for a null thing, or one the table doesn't hold
void WaterRings_ForgetThing(DYNAMICSBLOCK const *dynPtr);
