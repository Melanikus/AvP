// sun_casters.cpp: what casts the sun's shadows, built from the level's modules and sent to the card (sun_casters.h says what goes in and why the sun has a
// list of its own).
//
// WHAT IT IS FOR. The sun's shadow picture needs every wall of the level that stands still, including the modules the level's fixed buffer leaves out. This file
// walks the level's modules once, checks every number it reads from a shape (the level file is hostile), turns each drawn polygon into triangles, and puts the
// corners on the card (or keeps them in memory with a renderer other than Direct3D 9, for that renderer to send to its own: sun_pictures.h). READ FIRST: Build, then
// AddModule.

#include "sun_casters.h"
#include "static_level.h"
#include "3dc.h"
#include "module.h"
#include "strategy_def.h"
#ifdef USE_D3D9
#include "d3_func.h"
#endif
#include "logstring.h"
#include "TextureManager.h"
#include "texel_centre.h"

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <vector>

extern SCENE Global_Scene;

// A polygon's record has five places for corner numbers: four corners and the mark that ends them.
static const int kCornerPlaces = 5;
static const int kFewestCorners = 3;

// Limits, far above anything in a stock level, checked before any memory is asked for.
static const int kMostItemsInShape = 1 << 20;
static const int kMostTextureCoordinate = 1 << 24;
static const uint64_t kMostTriangles = 2000000;

// One triangle's worth of work on its way to the card
struct CasterTriangle
{
	uint32_t texture;
	bool solid;
	StaticVertex corners[3];
};

// The built list and what goes with it: the corners (on the card with Direct3D 9, else in memory), the runs of triangles that share a texture, the box of every
// corner, a number that changes each build, whether the list is ready, and whether this level has been tried.
#ifdef USE_D3D9
static IDirect3DVertexBuffer9 *cornerBuffer = 0;
#else
static std::vector<StaticVertex> cornersInMemory;   // with any other renderer: the corners, for it to send to its card
#endif
static std::vector<SunCasterRun> runs;
static float boxLow[3] = { 0.0f, 0.0f, 0.0f };
static float boxHigh[3] = { 0.0f, 0.0f, 0.0f };
static int buildNumber = 0;
static bool ready = false;
static bool triedThisLevel = false;

// What the last build counted, for its line in the log
struct CasterCounts
{
	int modulesIn;
	int modulesHidden;      // the sky, asleep, or marked not to be seen
	int modulesThatChange;  // doors, platforms, anything that morphs
	int modulesBad;         // no shape, a sprite, turned, or a shape whose counts or lists fail the checks
	int polygonsIn;
	int polygonsSolid;      // of those in: taken as solid
	int polygonsSeeThrough; // glass, glows, hidden and what the game never draws
	int polygonsBad;        // corner numbers that fail the checks
};

// The kinds of polygon the game draws as a level's walls: the three Gouraud ones. It never draws the others, so they cast no shadow
// (counted with the see-through ones)
static bool GameDrawsType(int type)
{
	return type == I_ZB_GouraudPolygon || type == I_ZB_Gouraud2dTexturedPolygon || type == I_ZB_Gouraud3dTexturedPolygon;
}

// A corner count from a polygon's record, without ever reading past the record. 0 if the record holds no end mark, too few corners, or a
// corner number outside the shape's points.
static int CountCorners(const POLYHEADER *polygon, int numPoints)
{
	int const *corners = &polygon->Poly1stPt;

	for (int place = 0; place < kCornerPlaces; place++)
	{
		if (corners[place] == kTerminationMarker)
		{
			return (place >= kFewestCorners) ? place : 0;
		}

		if (corners[place] < 0 || corners[place] >= numPoints)
		{
			return 0;
		}
	}

	return 0;
}

// Does a behaviour of this kind change its module's shape or move it? Those modules cast no shadow: see sun_casters.h.
static bool BehaviourChangesItsModule(const STRATEGYBLOCK *behaviour)
{
	switch (behaviour->I_SBtype)
	{
		case I_BehaviourProximityDoor:
		case I_BehaviourLiftDoor:
		case I_BehaviourSwitchDoor:
		case I_BehaviourPlatform:
		case I_BehaviourXenoborgMorphRoom:
			return true;

		default:
			return false;
	}
}

// Where a polygon's texture coordinates are, if every number about them passes its check. Nothing means: take the polygon as solid.
static const int *SafeCoordinates(const SHAPEHEADER *shape, const POLYHEADER *polygon, int corners, uint32_t *texture, float *recipWidth, float *recipHeight)
{
	if (polygon->PolyItemType == I_ZB_GouraudPolygon || (polygon->PolyFlags & iflag_txanim))
	{
		return 0;
	}

	uint32_t const number = (uint32_t)polygon->PolyColour & ClrTxDefn;
	uint32_t const listNumber = (uint32_t)polygon->PolyColour >> TxDefn;
	uint32_t width = 0, height = 0;

	if (!Tex_GetRealSize(number, &width, &height) || width == 0 || height == 0)
	{
		return 0;
	}

	if (!shape->sh_textures || !shape->sh_uvlistlengths || shape->sh_numuvlists <= 0 || listNumber >= (uint32_t)shape->sh_numuvlists)
	{
		return 0;
	}

	if (!shape->sh_textures[listNumber] || shape->sh_uvlistlengths[listNumber] < corners)
	{
		return 0;
	}

	int const *coordinates = shape->sh_textures[listNumber];

	for (int i = 0; i < corners * 2; i++)
	{
		if (coordinates[i] < -kMostTextureCoordinate || coordinates[i] > kMostTextureCoordinate)
		{
			return 0;
		}
	}

	*texture = number;
	*recipWidth = 1.0f / (float)width;
	*recipHeight = 1.0f / (float)height;
	return coordinates;
}

// One module's polygons, as triangles. false only when the level has more triangles than the limit.
static bool AddModule(const MODULE *module, const SHAPEHEADER *shape, std::vector<CasterTriangle> *triangles, CasterCounts *counts)
{
	VECTORCH const &place = module->m_mapptr->MapWorld;
	const VECTORCH *points = (const VECTORCH *)*shape->points;

	for (int polygonNumber = 0; polygonNumber < shape->numitems; polygonNumber++)
	{
		POLYHEADER const *polygon = (const POLYHEADER *)shape->items[polygonNumber];

		if (!polygon)
		{
			counts->polygonsBad++;
			continue;
		}

		if (!GameDrawsType(polygon->PolyItemType) || (polygon->PolyFlags & (iflag_notvis | iflag_transparent | iflag_light_corona)))
		{
			counts->polygonsSeeThrough++;
			continue;
		}

		int const corners = CountCorners(polygon, shape->numpoints);

		if (!corners)
		{
			counts->polygonsBad++;
			continue;
		}

		if ((uint64_t)triangles->size() + (uint64_t)(corners - 2) > kMostTriangles)
		{
			return false;
		}

		uint32_t texture = 0;
		float recipWidth = 0.0f, recipHeight = 0.0f;
		int const *coordinates = SafeCoordinates(shape, polygon, corners, &texture, &recipWidth, &recipHeight);
		int const *cornerNumbers = &polygon->Poly1stPt;

		StaticVertex made[kCornerPlaces];
		memset(made, 0, sizeof(made));

		for (int corner = 0; corner < corners; corner++)
		{
			VECTORCH const &point = points[cornerNumbers[corner]];

			// the same sum the game does for a module's corner: its point plus its module's place
			made[corner].x = (float)point.vx + (float)place.vx;
			made[corner].y = (float)point.vy + (float)place.vy;
			made[corner].z = (float)point.vz + (float)place.vz;
			made[corner].u = coordinates ? TexelCentre(coordinates[corner * 2 + 0], 1.0f, recipWidth) : 0.0f;
			made[corner].v = coordinates ? TexelCentre(coordinates[corner * 2 + 1], 1.0f, recipHeight) : 0.0f;
		}

		// a fan from the first corner, as the game cuts a polygon. Which way round doesn't matter: the picture is drawn two-sided
		for (int i = 1; i + 1 < corners; i++)
		{
			CasterTriangle triangle;

			triangle.texture = coordinates ? texture : 0;
			triangle.solid = !coordinates;
			triangle.corners[0] = made[0];
			triangle.corners[1] = made[i];
			triangle.corners[2] = made[i + 1];
			triangles->push_back(triangle);
		}

		counts->polygonsIn++;
		counts->polygonsSolid += coordinates ? 0 : 1;
	}

	return true;
}

// Every module that stands still, as triangles. false only when the level has more triangles than the limit.
static bool ListTriangles(std::vector<CasterTriangle> *triangles, CasterCounts *counts)
{
	if (!Global_ModulePtr)
	{
		return true;
	}

	SCENEMODULE const *scene = Global_ModulePtr[Global_Scene];

	if (!scene || !scene->sm_marray)
	{
		return true;
	}

	for (int i = 0; i < ModuleArraySize; i++)
	{
		MODULE const *module = scene->sm_marray[i];

		if (!module || !module->m_mapptr)
		{
			continue;
		}

		MODULEMAPBLOCK const *map = module->m_mapptr;

		if ((module->m_flags & (m_flag_infinite | m_flag_dormant)) || (map->MapFlags & ObFlag_NotVis))
		{
			counts->modulesHidden++;
			continue;
		}

		if (map->MapMorphHeader || (module->m_sbptr && BehaviourChangesItsModule(module->m_sbptr)))
		{
			counts->modulesThatChange++;
			continue;
		}

		SHAPEHEADER const *shape = GetShapeData(map->MapShape);

		if (!shape || (shape->shapeflags & (ShapeFlag_Sprite | ShapeFlag_SpriteR))
			|| shape->numitems < 0 || shape->numitems > kMostItemsInShape || shape->numpoints <= 0 || shape->numpoints > maxrotpts
			|| !shape->items || !shape->points || !*shape->points
			|| !StaticLevel_ModuleSitsStill(map->MapFlags, map->MapEuler.EulerX, map->MapEuler.EulerY, map->MapEuler.EulerZ))
		{
			counts->modulesBad++;
			continue;
		}

		if (!AddModule(module, shape, triangles, counts))
		{
			return false;
		}

		counts->modulesIn++;
	}

	return true;
}

// Solid ones first, then by texture, so each texture is set once
static bool ComesBefore(const CasterTriangle &a, const CasterTriangle &b)
{
	if (a.solid != b.solid)
	{
		return a.solid;
	}

	return a.texture < b.texture;
}

// Builds the list for the level being played and puts its corners on the card: what SunCasters_Ready does, once a level. A level that
// fails any step says why in the log and has no sun
static void Build()
{
	std::vector<CasterTriangle> triangles;
	CasterCounts counts;

	memset(&counts, 0, sizeof(counts));

#ifdef USE_D3D9
	D3DCAPS9 caps;

	if (!d3d.lpD3DDevice || FAILED(d3d.lpD3DDevice->GetDeviceCaps(&caps)) || caps.MaxPrimitiveCount == 0)
	{
		LogString("sun casters: couldn't ask what the card can do, so this level has no sun");
		return;
	}

	uint32_t const mostInOneDraw = (uint32_t)caps.MaxPrimitiveCount;
#else
	// any other renderer is given no such limit for one draw here: a run may hold the whole list
	uint32_t const mostInOneDraw = (uint32_t)kMostTriangles;
#endif

	if (!ListTriangles(&triangles, &counts))
	{
		LogString("sun casters: the level has more triangles than the limit, so this level has no sun");
		return;
	}

	if (triangles.empty())
	{
		LogString("sun casters: no module of this level stands still, so this level has no sun");
		return;
	}

	std::stable_sort(triangles.begin(), triangles.end(), ComesBefore);

#ifdef USE_D3D9
	UINT const bytes = (UINT)(triangles.size() * 3 * sizeof(StaticVertex));
	void *memory = 0;

	if (FAILED(d3d.lpD3DDevice->CreateVertexBuffer(bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &cornerBuffer, NULL)))
	{
		cornerBuffer = 0;
		LogString("sun casters: the card wouldn't take the corners, so this level has no sun");
		return;
	}

	if (FAILED(cornerBuffer->Lock(0, bytes, &memory, 0)) || !memory)
	{
		SunCasters_Release();
		LogString("sun casters: the card wouldn't open the corners to be written, so this level has no sun");
		return;
	}

	StaticVertex *corners = (StaticVertex *)memory;
#else
	cornersInMemory.assign(triangles.size() * 3, StaticVertex());

	StaticVertex *corners = &cornersInMemory[0];
#endif

	for (size_t i = 0; i < triangles.size(); i++)
	{
		CasterTriangle const &triangle = triangles[i];

		for (int corner = 0; corner < 3; corner++)
		{
			float const at[3] = { triangle.corners[corner].x, triangle.corners[corner].y, triangle.corners[corner].z };

			corners[i * 3 + corner] = triangle.corners[corner];

			for (int axis = 0; axis < 3; axis++)
			{
				boxLow[axis] = (i == 0 && corner == 0) ? at[axis] : (at[axis] < boxLow[axis]) ? at[axis] : boxLow[axis];
				boxHigh[axis] = (i == 0 && corner == 0) ? at[axis] : (at[axis] > boxHigh[axis]) ? at[axis] : boxHigh[axis];
			}
		}

		// a new run where the texture changes, and where one run would be more triangles than the card takes in one draw
		if (runs.empty() || runs.back().solid != triangle.solid || runs.back().texture != triangle.texture || runs.back().triangles >= mostInOneDraw)
		{
			SunCasterRun const run = { triangle.texture, triangle.solid, (uint32_t)(i * 3), 0 };

			runs.push_back(run);
		}

		runs.back().triangles++;
	}

#ifdef USE_D3D9
	cornerBuffer->Unlock();
#endif

	char line[420];

	_snprintf(line, sizeof(line) - 1, "sun casters: %d modules cast (%d more change shape or move, %d are hidden or the sky, %d failed a check); "
		"%d polygons cast, %d of them as solid (%d see-through or never drawn, %d failed a check); %u triangles in %u runs",
		counts.modulesIn, counts.modulesThatChange, counts.modulesHidden, counts.modulesBad, counts.polygonsIn, counts.polygonsSolid,
		counts.polygonsSeeThrough, counts.polygonsBad, (unsigned int)triangles.size(), (unsigned int)runs.size());
	line[sizeof(line) - 1] = 0;
	LogString(line);

	buildNumber++;
	ready = true;
}

// Builds the list the first time it is asked for after a level loads (a level that fails stays without a sun); gives whether there is a list.
bool SunCasters_Ready()
{
	if (!ready && !triedThisLevel)
	{
		triedThisLevel = true;
		Build();
	}

	return ready;
}

// Lets it all go (the level's shapes go): the card's buffer, the memory, the runs. Safe to call with nothing held. The next level is tried again.
void SunCasters_Release()
{
#ifdef USE_D3D9
	if (cornerBuffer)
	{
		cornerBuffer->Release();
		cornerBuffer = 0;
	}
#else
	std::vector<StaticVertex>().swap(cornersInMemory);
#endif

	std::vector<SunCasterRun>().swap(runs);
	ready = false;
	triedThisLevel = false;
}

#ifdef USE_D3D9
// The corners on the card (Direct3D 9), or null when there is no list.
IDirect3DVertexBuffer9 *SunCasters_Corners()
{
	return ready ? cornerBuffer : 0;
}
#else
// With any other renderer: the corners in memory, for it to send to its card, and how many (three for each triangle); null and 0 when there is no list.
const StaticVertex *SunCasters_CornersInMemory(uint32_t *count)
{
	*count = ready ? (uint32_t)cornersInMemory.size() : 0;

	return (ready && !cornersInMemory.empty()) ? &cornersInMemory[0] : 0;
}
#endif

// Every run and how many (0 and null when there is no list).
const SunCasterRun *SunCasters_Runs(int *count)
{
	*count = ready ? (int)runs.size() : 0;

	return (ready && !runs.empty()) ? &runs[0] : 0;
}

// The smallest and largest x, y and z of every corner into low and high (three floats each); gives the build's number, or 0 when there is no list.
int SunCasters_Box(float *low, float *high)
{
	if (!ready)
	{
		return 0;
	}

	for (int axis = 0; axis < 3; axis++)
	{
		low[axis] = boxLow[axis];
		high[axis] = boxHigh[axis];
	}

	return buildNumber;
}
