// water_movers_list.cpp: THE MOVERS' GAME HALF (water_movers_list.h says what a mover is and what each frame hands on). Written 2026-12-29 for the AvP port.
//
// It reads the loaded level: the strategy blocks (every track object, each frame where the game has moved it) and the modules (every morph door, by its
// number, read anew each frame by avpx_rain_doors.cpp AvPxRainDoors_ShapeNowOf). Nothing is kept from frame to frame but numbers and copies, so a mover
// destroyed between two frames is simply not found in the second. It runs only in a frame of the game (game.cpp, with the build-up's step) and at a level's
// start, never after the level's modules are let go.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): every face is read as water_movers_list.h says (a bad one left out, by its reason, and said in the start's line), and the
// faces listed stop at the most the level's own listing takes (alien_ways_level.h kAlienWaysMostListed): a level's shapes and its strategy blocks bound
// them, but many track objects sharing one large shape could otherwise ask for more than memory, and more work each frame than a frame has.

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "dynblock.h"
#include "logstring.h"

#include "alien_ways_level.h"   // kAlienWaysMostListed: the most polygons the level's own listing takes
#include "avpx_rain_doors.h"    // the morph doors: which of their faces move, and their shape now
#include "avpx_weather_buildup.h" // the water's map: its cell, and the floor and the cover over a place (the movers' ground)
#include "water_movers_list.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
	int const kRecordCorners = 5;     // a polygon record's corner places, as the level's listing reads them (alien_ways_level.cpp kAlienWaysRecordCorners)
	int const kMostMoversSaid = 16;   // the movers the start's line gives a place for, at most (its counts are of all)

	// A morph door listed at the level's start: its module's number, its shapes' point count, and which of their polygons move (in the shapes' own order)
	struct ListedDoor
	{
		int module = -1;
		int points = 0;
		std::vector<bool> moving;
	};

	std::vector<ListedDoor> doors;
	size_t facesListed = 0;               // the faces counted at the start: the most the frame's lists take
	std::vector<AvPxMoverFoot> feet;      // this frame's upright faces' feet
	std::vector<AvPxMoverFace> tops;      // and its lying faces
	std::vector<AvPxMoverQuad> quads;     // and its GROUND: the quads of the faces and feet that are ground (water_movers_list.h THE MOVERS' GROUND)
	long long leftOut[kAvPxMoverReasons] = {};   // this frame's faces left out, by reason
	long long noArea = 0;                 // this frame's faces of no area (or no length seen from above), handed on as neither
	long long pastTheLists = 0;           // this frame's faces past what the lists were sized for
	bool toldPastTheLists = false;        // (said once a level)

	// A track object the game has placed: its dynamics, and its shape (not a sprite); null for anything else
	SHAPEHEADER const *TrackObjectShape(STRATEGYBLOCK const *object)
	{
		if (!object || object->I_SBtype != I_BehaviourTrackObject || !object->DynPtr || object->shapeIndex < 0)
		{
			return nullptr;
		}

		SHAPEHEADER const *const shape = GetShapeData(object->shapeIndex);

		if (!shape || !shape->items || !shape->points || !*shape->points || shape->numitems < 1 || shape->numpoints < 1
			|| (shape->shapeflags & (ShapeFlag_Sprite | ShapeFlag_SpriteR)))
		{
			return nullptr;
		}

		return shape;
	}

	// One face into this frame's lists by its kind; one left out counted by its reason; past what the lists were sized for, counted and left out
	void Take(AvPxMoverLeftOut why, const AvPxMoverFace &face)
	{
		if (why != kAvPxMoverKept)
		{
			leftOut[why]++;
			return;
		}

		AvPxMoverFaceKind const kind = AvPxMovers_KindOf(face);
		AvPxMoverFoot foot;

		if (kind == kAvPxMoverFaceNone || (kind == kAvPxMoverFaceUpright && !AvPxMovers_FootOf(face.x, face.y, face.z, face.corners, &foot)))
		{
			noArea++;
			return;
		}

		if (feet.size() + tops.size() >= facesListed)
		{
			pastTheLists++;
			return;
		}

		if (kind == kAvPxMoverFaceUpright)
		{
			feet.push_back(foot);
		}
		else
		{
			tops.push_back(face);
		}
	}

	// Every face of a shape placed in the world, into this frame's lists: for a morph, the pair's first shape's faces with their points blended to the second
	// shape's (shapeTo, blend); only the faces flagged in moving, when there are flags
	void TakeShape(SHAPEHEADER const *shape, SHAPEHEADER const *shapeTo, int blend, const AlienWaysTurn *turn, AlienWaysXYZ place, const std::vector<bool> *moving)
	{
		int const *const points = (int const *)*shape->points;
		int const *const pointsTo = shapeTo ? (int const *)*shapeTo->points : nullptr;

		for (int number = 0; number < shape->numitems; number++)
		{
			if (moving && ((size_t)number >= moving->size() || !(*moving)[(size_t)number]))
			{
				continue;
			}

			POLYHEADER const *const polygon = (const POLYHEADER *)shape->items[number];

			if (!polygon)
			{
				continue;
			}

			AvPxMoverFace face;

			Take(AvPxMovers_FaceInTheWorld(&polygon->Poly1stPt, kRecordCorners, points, pointsTo, blend, shape->numpoints, turn, place, &face), face);
		}
	}

	// THIS FRAME'S GROUND, from this frame's feet and lying faces: each one whose lowest point stands on the floor under its middle and under that floor's cover
	// (AvPxBuildUp_FloorAndCoverAt, AvPxMovers_IsGround), as quads one cell wide at least (AvPxMovers_FootAsQuad, AvPxMovers_FaceAsQuads). Only with the water's
	// one map (its cell is the band's width); never more quads than were room made for at the level's start
	void MakeQuads()
	{
		quads.clear();

		if (AvPxBuildUpModules.size() != 1 || AvPxBuildUpModules[0].cellSize <= 0)
		{
			return;
		}

		double const cell = (double)AvPxBuildUpModules[0].cellSize;
		auto const isGround = [](double x, double lowest, double z)
		{
			double floorY = 0.0, coverY = 0.0;
			bool hasCover = false;

			return AvPxBuildUp_FloorAndCoverAt(x, lowest, z, kAvPxMoverGroundFoot, &floorY, &hasCover, &coverY) && AvPxMovers_IsGround(lowest, floorY, hasCover, coverY);
		};

		for (const AvPxMoverFoot &foot : feet)
		{
			AvPxMoverQuad quad;

			if (quads.size() < quads.capacity() && isGround(0.5 * (foot.x0 + foot.x1), foot.bottom, 0.5 * (foot.z0 + foot.z1)) && AvPxMovers_FootAsQuad(foot, cell, &quad))
			{
				quads.push_back(quad);
			}
		}

		for (const AvPxMoverFace &face : tops)
		{
			double lowest = face.y[0], x = 0.0, z = 0.0;

			for (int i = 0; i < face.corners; i++)
			{
				lowest = face.y[i] > lowest ? face.y[i] : lowest;
				x += face.x[i];
				z += face.z[i];
			}

			AvPxMoverQuad made[4];
			int const count = (face.corners > 0 && isGround(x / face.corners, lowest, z / face.corners)) ? AvPxMovers_FaceAsQuads(face, cell, made) : 0;

			for (int k = 0; k < count && quads.size() < quads.capacity(); k++)
			{
				quads.push_back(made[k]);
			}
		}
	}

	// A track object's turn, from its dynamics' matrix, in the game's own order (as the level's listing turns a still object: alien_ways_level.cpp AddShape)
	AlienWaysTurn TurnOf(const MATRIXCH &m)
	{
		return AlienWaysTurn{ m.mat11, m.mat12, m.mat13, m.mat21, m.mat22, m.mat23, m.mat31, m.mat32, m.mat33 };
	}
}

long long AvPxMovers_LetGo()
{
	long long bytes = (long long)feet.capacity() * (long long)sizeof(AvPxMoverFoot) + (long long)tops.capacity() * (long long)sizeof(AvPxMoverFace)
		+ (long long)doors.capacity() * (long long)sizeof(ListedDoor);

	for (const ListedDoor &door : doors)
	{
		bytes += (long long)(door.moving.capacity() / 8);
	}

	bytes += (long long)quads.capacity() * (long long)sizeof(AvPxMoverQuad);
	std::vector<AvPxMoverFoot>().swap(feet);
	std::vector<AvPxMoverFace>().swap(tops);
	std::vector<AvPxMoverQuad>().swap(quads);
	std::vector<ListedDoor>().swap(doors);
	facesListed = 0;
	toldPastTheLists = false;
	return bytes;
}

// Every face of every listed mover placed where the game has it now, into this frame's lists. With each (the level's start), each mover's place and how many of
// its faces are upright and lying is said in it, for the start's line (at most kMostMoversSaid of them)
static void PlaceAll(std::string *each)
{
	int said = 0;
	auto const tell = [&](std::string const &what, int x, int y, int z, size_t feetBefore, size_t topsBefore)
	{
		if (each && said++ < kMostMoversSaid)
		{
			*each += std::string(each->empty() ? "" : ", ") + what + " at " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z) + ": "
				+ std::to_string(feet.size() - feetBefore) + " upright, " + std::to_string(tops.size() - topsBefore) + " lying";
		}
	};

	feet.clear();   // (their room kept: sized at the start)
	tops.clear();
	std::fill(leftOut, leftOut + kAvPxMoverReasons, 0LL);
	noArea = 0;
	pastTheLists = 0;

	if (facesListed == 0)
	{
		return;
	}

	// every track object there now, at its dynamics' place and turn
	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const object = ActiveStBlockList[i];
		SHAPEHEADER const *const shape = TrackObjectShape(object);

		if (shape)
		{
			AlienWaysTurn const turn = TurnOf(object->DynPtr->OrientMat);
			size_t const feetBefore = feet.size(), topsBefore = tops.size();

			TakeShape(shape, nullptr, 0, &turn, AlienWaysXYZ{ object->DynPtr->Position.vx, object->DynPtr->Position.vy, object->DynPtr->Position.vz }, nullptr);
			tell("a track object of " + std::to_string(shape->numitems) + " faces", object->DynPtr->Position.vx, object->DynPtr->Position.vy, object->DynPtr->Position.vz, feetBefore, topsBefore);
		}
	}

	// every listed door, at its shape now: its pair's two shapes must still be the size its moving faces were found for
	for (const ListedDoor &door : doors)
	{
		int shape1 = -1, shape2 = -1, blend = 0, x = 0, y = 0, z = 0;

		if (!AvPxRainDoors_ShapeNowOf(door.module, &shape1, &shape2, &blend, &x, &y, &z))
		{
			continue;
		}

		SHAPEHEADER const *const first = GetShapeData(shape1);
		SHAPEHEADER const *const second = GetShapeData(shape2);

		if (!first || !second || !first->items || !first->points || !*first->points || !second->points || !*second->points || first->numpoints != door.points
			|| second->numpoints != door.points || first->numitems < 0 || (size_t)first->numitems != door.moving.size())
		{
			continue;
		}

		size_t const feetBefore = feet.size(), topsBefore = tops.size();

		TakeShape(first, second, blend, nullptr, AlienWaysXYZ{ x, y, z }, &door.moving);
		tell("a morph door (module " + std::to_string(door.module) + ")", x, y, z, feetBefore, topsBefore);
	}

	MakeQuads();   // (this frame's ground, from the feet and the lying faces just placed)

	if (pastTheLists > 0 && !toldPastTheLists)
	{
		toldPastTheLists = true;
		LogString("AvPx movers: " + std::to_string(pastTheLists) + " faces this frame past the " + std::to_string(facesListed)
			+ " the lists were sized for at the level's start (a mover made since): left out, said once a level");
	}
}

void AvPxMovers_Place()
{
	PlaceAll(nullptr);
}

const std::vector<AvPxMoverFoot> &AvPxMovers_Feet()
{
	return feet;
}

const std::vector<AvPxMoverFace> &AvPxMovers_Tops()
{
	return tops;
}

const std::vector<AvPxMoverQuad> &AvPxMovers_Quads()
{
	return quads;
}

void AvPxMovers_List()
{
	AvPxMovers_LetGo();

	size_t faces = 0;
	int trackObjects = 0;
	long long refused = 0;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const object = ActiveStBlockList[i];
		SHAPEHEADER const *const shape = TrackObjectShape(object);

		if (!shape)
		{
			continue;
		}

		if (faces + (size_t)shape->numitems > kAlienWaysMostListed)
		{
			refused += shape->numitems;
			continue;
		}

		trackObjects++;
		faces += (size_t)shape->numitems;
	}

	for (int m = 0; m < ModuleArraySize; m++)
	{
		ListedDoor door;
		int open = -1, shut = -1;

		if (!AvPxRainDoors_MovingPolygonsOf(m, &open, &shut, &door.moving))
		{
			continue;
		}

		SHAPEHEADER const *const shutShape = GetShapeData(shut);
		size_t const moving = (size_t)std::count(door.moving.begin(), door.moving.end(), true);

		if (!shutShape || moving == 0)
		{
			continue;
		}

		if (faces + moving > kAlienWaysMostListed)
		{
			refused += (long long)moving;
			continue;
		}

		door.module = m;
		door.points = shutShape->numpoints;
		faces += moving;
		doors.push_back(door);
	}

	facesListed = faces;
	feet.reserve(faces);
	tops.reserve(faces);
	quads.reserve(4 * faces);   // (a lying face is at most four quads: three of its own and its crest; a foot one)
	std::string places;

	PlaceAll(&places);   // (where they stand now, for the line's counts and each mover's)

	LogString("AvPx movers: " + std::to_string(trackObjects) + " track objects and " + std::to_string(doors.size()) + " morph doors, " + std::to_string(faces)
		+ " faces listed; where they stand now, " + std::to_string(AvPxMovers_Feet().size()) + " upright (their feet) and " + std::to_string(AvPxMovers_Tops().size()) + " lying (tops), "
		+ std::to_string(noArea) + " of no area; " + std::to_string(AvPxMovers_Quads().size()) + " quads of ground (THE MOVERS' GROUND); left out: " + std::to_string(leftOut[kAvPxMoverCornerNumberOutside]) + " with a corner number past their shape's points, "
		+ std::to_string(leftOut[kAvPxMoverTooFewCorners]) + " with fewer than three corners, " + std::to_string(leftOut[kAvPxMoverNoEnd]) + " with no end within their record, "
		+ std::to_string(leftOut[kAvPxMoverPastTheWorld]) + " with a corner past the world, and " + std::to_string(refused) + " past the " + std::to_string(kAlienWaysMostListed)
		+ " a level's listing takes" + (places.empty() ? std::string() : "; " + places) + ((size_t)trackObjects + doors.size() > (size_t)kMostMoversSaid ? ", and more" : ""));
}
