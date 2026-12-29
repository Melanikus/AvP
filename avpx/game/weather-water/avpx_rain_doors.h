// avpx_rain_doors.h: AvPx's RAIN AND THE LEVEL'S DOORS (Dietrich, 2026-11-30; the owner, on Stranded's bunker: "The mid thing is open but
// it's a morph door and I want it to pass if it's open"). Rain falls through a door's opening while the door is open, and stops on the door while it
// is shut. The rule is the same for every morph door in a level: the three kinds the game's own ModuleIsADoor knows (proximity, lift and switch doors).
//
// WHAT A DOOR IS, from Stranded's bunker (its module "base" is the door: StratDoor, proximity, opening in 1.0 s and shutting in 0.5 s):
// - A door is a whole module whose shape morphs between two frames: frame 0 is the OPEN shape (OpenDoor plays the morph back to it) and the last
//   frame the SHUT one (CloseDoor plays on to it; bh_types.cpp OpenDoor, CloseDoor; morph.cpp UpdateMorphing). The bunker's iris: 60 of its 120
//   corners slide sideways, its petals' tips 1.64 m from the middle open and 15 mm shut, in a plate 0.5 m under the roof ring.
// - Only the faces that MOVE are the door. The rest of the module (the bunker's floor, walls and roof ring) is a room like any other. A face moves
//   when any of its corners is somewhere else in the shut frame than in the open one (MovingCorners, PolygonMoves).
// - How shut it is at any moment is its morph control's frame, ObMorphCurrFrame, from 0 (open) to its header's mph_maxframes - 1 (shut)
//   (ShutFraction). Every door starts shut (bh_types.cpp, the door's set-up).
//
// HOW THE RAIN USES IT (Frost's shaders/rain.vsh and d3d_render.cpp, Drake's roof map avpx_rain_roofs.h):
// - The roof map gives each cell its stop with every door open, and the stop on a shut door above it, if there is one, with that door's slot.
// - Each frame, the rain's constants carry how shut each door is (avpx_rain_doors.cpp AvPxRainDoors_Fill), one float4 a door, from c9.
// - A drop keeps falling to its stop: its fall never changes, so no drop jumps when a door moves. While its door is at least half shut, the part
//   of its fall below the shut door is not drawn (shaders/rain.vsh): the rain ends on the door, and when the door opens the drops already falling
//   below it show, as rain would.
//
// THE NUMBERS ARE HOSTILE (Tao 3): a door's frames come from the level file, and its frame number from the game and from a saved game. Every one is
// held to what it can be: a slot is 1 to kMost or none; a frame past the ends is at the end; a door whose numbers can't be real reads as shut, as
// every door starts; two frames that don't match corner for corner make no moving faces. Pure, so tests/avpx_rain_doors_test.cpp tries it at its
// edges.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

namespace AvPxRainDoors
{
	// The doors a level's rain follows, at most: one float4 of the rain's constants each, c9 to c40
	int const kMost = 32;

	// How shut a door is, from 0 (open) to 1 (shut): its frame, 0 to maxFrames - 1, as a share of the way. A door with fewer than two frames' worth
	// (a morph has 65,536 for each frame pair), or a frame that can't be real, is held to the ends; maxFrames of 1 or less reads as shut
	inline float ShutFraction(long long currFrame, long long maxFrames)
	{
		if (maxFrames <= 1)
		{
			return 1.0f;
		}

		long long const last = maxFrames - 1;
		long long const at = currFrame < 0 ? 0 : (currFrame > last ? last : currFrame);

		return (float)((double)at / (double)last);
	}

	// The slot a door number takes in the rain's constants and in a drop's corners: the door's number in the level's listing (1, 2, ...,
	// AlienWaysPolygon::door), if it is 1 to kMost; 0, no door, for any other number
	inline int Slot(long long doorNumber)
	{
		return doorNumber >= 1 && doorNumber <= kMost ? (int)doorNumber : 0;
	}

	// Which of a door's corners move: one flag for each corner, true where its place in the shut frame differs from its place in the open frame.
	// The corners are three numbers each (x, y, z), `corners` of them in each frame. False, with no flags, when the frames can't be compared: no
	// corners, more than `most`, or no list
	inline bool MovingCorners(int32_t const *open, int32_t const *shut, size_t corners, size_t most, std::vector<bool> *moving)
	{
		if (!moving)
		{
			return false;
		}

		moving->clear();

		if (!open || !shut || corners == 0 || corners > most)
		{
			return false;
		}

		moving->resize(corners, false);

		for (size_t c = 0; c < corners; c++)
		{
			(*moving)[c] = open[c * 3] != shut[c * 3] || open[c * 3 + 1] != shut[c * 3 + 1] || open[c * 3 + 2] != shut[c * 3 + 2];
		}

		return true;
	}

	// Whether a face moves: any of its corners (their numbers in the shape, `count` of them) moves. A corner number outside the flags makes the
	// face not a door face (it can't be checked), and so does a face with no corners
	inline bool PolygonMoves(int const *cornerNumbers, size_t count, std::vector<bool> const &moving)
	{
		if (!cornerNumbers || count == 0)
		{
			return false;
		}

		bool moves = false;

		for (size_t c = 0; c < count; c++)
		{
			int const n = cornerNumbers[c];

			if (n < 0 || (size_t)n >= moving.size())
			{
				return false;
			}

			moves = moves || moving[(size_t)n];
		}

		return moves;
	}
}

// THE GAME'S HALF (avpx_rain_doors.cpp): it reads the loaded level, so the unit test doesn't reach it.
struct AlienWaysLevelDoor;

// Keeps the level's doors, in the order of the listing the roof maps are made from (alien_ways_level.h AlienWaysLevel_List), so a door's slot is the
// number its polygons carry. Called where the roof maps are made (avpx_rain_roofs_level.cpp), so each raining level's build replaces the last
// level's list. The caller must call it before any return that ends the build early: AlienWaysLevel_List gives back an empty list when the
// level's polygons can't be listed, and keeping that empty list is what stops a list from outliving its level.
// A list that did outlive its level (Vasquez's NIT on af2eeda1) would hold another level's module places. Place p can be a real door of this level,
// whose block points back at it, so its state would be read: memory-safe (only this level's live pointers are read) and harmless, as no drop
// carries a slot without this level's roof map. What the check in AvPxRainDoors_Fill guards is a stale BLOCK (one now another module's), not a
// stale list.
void AvPxRainDoors_Keep(std::vector<AlienWaysLevelDoor> const &doors);

// Each frame: how shut each kept door is, into the rain's constants: constants[s - 1][0] for slot s, the other three numbers 0. Slots with no door,
// and a door whose block can't be trusted, read 1, shut. Writes `most` float4s (at most kMost); gives back how many doors there are
int AvPxRainDoors_Fill(float (*constants)[4], int most);

// For the roof map (Drake's AvPxRain_BuildRoofs): a door module's open and shut shapes, as numbers in the game's shape list (GetShapeData), and for
// each polygon of the shut shape, in its own order (its items), whether it moves. The module is its number in the game's module list
// (AlienWaysLevelDoor::module). False, with no flags, for a module that isn't a door the game has frames for, or whose two frames don't match
// polygon for polygon and corner for corner (logged once a level)
bool AvPxRainDoors_MovingPolygonsOf(int module, int *openShape, int *shutShape, std::vector<bool> *movingPolygons);

// For the water's movers (water_movers_list.cpp), each frame: a door module's shape NOW, as the game draws it: its morph's frame pair's two shapes (numbers in
// the game's shape list) and the blend between them (0 to 0xffff), from its frame held to its header (water_movers_list.h AvPxMovers_MorphNow), and the
// module's place in the world (its map's place, where its shape's points are counted from). The module is read anew each time by its number (no pointer is
// kept from frame to frame). False for a module that is not a door the game has frames for
bool AvPxRainDoors_ShapeNowOf(int module, int *shape1, int *shape2, int *blend, int *x, int *y, int *z);
