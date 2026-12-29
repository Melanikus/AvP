// See avpx_rain_doors.h: the game's half of AvPx's rain and the level's doors. It reads the loaded level (its modules, their doors' morph controls
// and shapes), so the unit test reaches only the header's pure rules. Written 2026-11-30 by Melanikus (Dietrich) for the AvP port.

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "logstring.h"

#include "alien_ways_level.h"
#include "avpx_rain_doors.h"
#include "water_movers_list.h"   // AvPxMovers_MorphNow: a morph's frame pair and blend, held to its header

#include <string>
#include <vector>

extern SCENE Global_Scene;

namespace
{
	// The level's doors, in the listing's order: slot s is doors[s - 1]
	std::vector<AlienWaysLevelDoor> doors;

	// The most corners a door's frame may have: a shape past it isn't compared, so no hostile count makes this walk long
	size_t const kMostCorners = 65536;

	// A loaded polygon's record has room for 5 corners: the loader writes its corners and fills the rest of the 5 with -1 (chunk_load.cpp, where
	// item_list is filled; POLYHEADER's Poly1stPt is the first, in avpx/engine/world/shape.h). The chunk reader takes at most 4 and refuses a polygon
	// without its -1 (chunk_shape.cpp read_polygon), so a real polygon always has its -1 within the 5. One without is broken, and nothing past its 5
	// is ever read: never into the next polygon's record, nor past the last one's (as alien_ways_level.cpp kAlienWaysRecordCorners)
	int const kMostPolygonCorners = 5;

	// The module with this number in the game's module list, or none
	MODULE *ModuleNumbered(int place)
	{
		SCENEMODULE const *const scene = Global_ModulePtr ? Global_ModulePtr[Global_Scene] : 0;

		return (scene && scene->sm_marray && place >= 0 && place < ModuleArraySize) ? scene->sm_marray[place] : 0;
	}

	// The door's morph control, if this module's door block is its own: every door's set-up points its block and its module at each other
	// (bh_types.cpp, bh_lift_door.cpp, bh_switch_door.cpp), so a block that points at another module is a stale one, now another door's, and is not
	// read (as alien_ways_level.cpp AlienWaysLevel_ReadDoors)
	MORPHCTRL const *MorphOf(MODULE const *module)
	{
		STRATEGYBLOCK const *const door = module ? module->m_sbptr : 0;

		if (!door || door->SBmoptr != module)
		{
			return 0;
		}

		if (door->I_SBtype != I_BehaviourProximityDoor && door->I_SBtype != I_BehaviourLiftDoor && door->I_SBtype != I_BehaviourSwitchDoor)
		{
			return 0;
		}

		return door->SBmorphctrl;
	}
}

void AvPxRainDoors_Keep(std::vector<AlienWaysLevelDoor> const &listed)
{
	doors = listed;
}

int AvPxRainDoors_Fill(float (*constants)[4], int most)
{
	if (!constants)
	{
		return (int)doors.size();
	}

	int const slots = most < 0 ? 0 : (most > AvPxRainDoors::kMost ? AvPxRainDoors::kMost : most);

	for (int s = 0; s < slots; s++)
	{
		// a slot with no door, or a door that can't be read, is shut: every door starts shut, and rain on a door is the smaller mistake
		float shut = 1.0f;

		if ((size_t)s < doors.size())
		{
			MORPHCTRL const *const morph = MorphOf(ModuleNumbered(doors[(size_t)s].module));

			if (morph && morph->ObMorphHeader)
			{
				shut = AvPxRainDoors::ShutFraction(morph->ObMorphCurrFrame, morph->ObMorphHeader->mph_maxframes);
			}
		}

		constants[s][0] = shut;
		constants[s][1] = 0.0f;
		constants[s][2] = 0.0f;
		constants[s][3] = 0.0f;
	}

	return (int)doors.size();
}

bool AvPxRainDoors_ShapeNowOf(int place, int *shape1, int *shape2, int *blend, int *x, int *y, int *z)
{
	MODULE const *const module = ModuleNumbered(place);
	MORPHCTRL const *const morph = MorphOf(module);
	MORPHHEADER const *const header = morph ? morph->ObMorphHeader : 0;

	if (!shape1 || !shape2 || !blend || !x || !y || !z || !header || !header->mph_frames || header->mph_numframes < 1 || header->mph_numframes > 32767 || !module->m_mapptr)
	{
		return false;
	}

	int pair = 0, mix = 0;

	AvPxMovers_MorphNow(morph->ObMorphCurrFrame, header->mph_numframes, &pair, &mix);
	*shape1 = header->mph_frames[pair].mf_shape1;
	*shape2 = header->mph_frames[pair].mf_shape2;
	*blend = mix;
	*x = module->m_mapptr->MapWorld.vx;
	*y = module->m_mapptr->MapWorld.vy;
	*z = module->m_mapptr->MapWorld.vz;
	return true;
}

bool AvPxRainDoors_MovingPolygonsOf(int place, int *openShape, int *shutShape, std::vector<bool> *movingPolygons)
{
	if (!movingPolygons)
	{
		return false;
	}

	movingPolygons->clear();

	MODULE const *const module = ModuleNumbered(place);
	MORPHCTRL const *const morph = MorphOf(module);
	MORPHHEADER const *const header = morph ? morph->ObMorphHeader : 0;

	// Frame 0 is the open shape, the last frame's second the shut one (the chunk's reader keeps the count to 1 .. 32,767: chunk_shape.cpp)
	if (!header || !header->mph_frames || header->mph_numframes < 1 || header->mph_numframes > 32767)
	{
		return false;
	}

	int const open = header->mph_frames[0].mf_shape1;
	int const shut = header->mph_frames[header->mph_numframes - 1].mf_shape2;
	SHAPEHEADER const *const openFrame = GetShapeData(open);
	SHAPEHEADER const *const shutFrame = GetShapeData(shut);
	std::string why;

	if (!openFrame || !shutFrame || !openFrame->points || !*openFrame->points || !shutFrame->points || !*shutFrame->points || !shutFrame->items)
	{
		why = "its frames' shapes aren't there";
	}
	else if (openFrame->numpoints != shutFrame->numpoints || openFrame->numitems != shutFrame->numitems || openFrame->numpoints <= 0
	         || shutFrame->numitems <= 0)
	{
		why = "its two frames don't match: " + std::to_string(openFrame->numpoints) + " and " + std::to_string(shutFrame->numpoints) + " corners, "
		      + std::to_string(openFrame->numitems) + " and " + std::to_string(shutFrame->numitems) + " polygons";
	}

	std::vector<bool> movingCorners;

	if (why.empty() && !AvPxRainDoors::MovingCorners((int32_t const *)*openFrame->points, (int32_t const *)*shutFrame->points, (size_t)openFrame->numpoints,
	                                                 kMostCorners, &movingCorners))
	{
		why = "its frames have more corners than are compared (" + std::to_string(openFrame->numpoints) + ")";
	}

	if (!why.empty())
	{
		LogString("AvPx rain: door module " + std::to_string(place) + " has no moving faces: " + why);
		return false;
	}

	movingPolygons->resize((size_t)shutFrame->numitems, false);

	for (int number = 0; number < shutFrame->numitems; number++)
	{
		POLYHEADER const *const polygon = (const POLYHEADER *)shutFrame->items[number];

		if (!polygon)
		{
			continue;
		}

		// its corner numbers, up to the negative number that ends them, never more than kMostPolygonCorners
		int const *const corners = &polygon->Poly1stPt;
		int count = 0;

		while (count < kMostPolygonCorners && corners[count] >= 0)
		{
			count++;
		}

		(*movingPolygons)[(size_t)number] = AvPxRainDoors::PolygonMoves(corners, (size_t)count, movingCorners);
	}

	if (openShape)
	{
		*openShape = open;
	}

	if (shutShape)
	{
		*shutShape = shut;
	}

	return true;
}
