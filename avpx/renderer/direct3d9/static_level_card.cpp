// The graphics card's side of the level's still polygons. Written 2026-11-04 for the AvP port.
// Modified 2026-11-06 for the AvP port:
//   with -dev, keeps what it sent to the card, for the NORMAL LINES view
//
// static_level.cpp makes the lists, and knows nothing about the game or the card. This hands it the level's modules, and sends what comes back to the card.
// It happens once, when a level has finished loading. The card's copies are managed, which means Direct3D keeps its own copy and puts them back after a
// device reset, so nothing here has to happen when that comes. A level restart doesn't load anything, so the lists stay right for it. They go when
// the shapes do, in ClearMemoryPool.
//
// If anything goes wrong, nothing is left behind, and every polygon goes the old way.

#include "static_level.h"
#include "static_scene.h"
#include "sun_casters.h"
#include "3dc.h"
#include "module.h"
#include "d3_func.h"
#include "logstring.h"
#include "surface_normals.h"
#include "surface_pictures.h"
#include "frame_timing.h"
#include "shadow_debug.h"
#include "TextureManager.h"

#include <stdio.h>
#include <string.h>

// ModuleNeverMoves: whether a module stays where it is for the whole level (avpx/renderer/shared/kshape.cpp).
extern bool ModuleNeverMoves(const MODULE *module);
// Global_Scene: the scene the level is in, which picks its list of modules.
extern SCENE Global_Scene;

// theLevel: what static_level.cpp made for this level: the corners, the indices, the colours and each module's runs.
static StaticLevelData theLevel;
// vertexBuffer, indexBuffer, colourBuffer: the card's managed copies of theLevel's corners, indices and baked colours; 0 until sent.
static IDirect3DVertexBuffer9 *vertexBuffer = 0;
static IDirect3DIndexBuffer9 *indexBuffer = 0;   // the indices (above)
static IDirect3DVertexBuffer9 *colourBuffer = 0;   // the baked colours (above)
// indicesAre32Bit: whether the card takes indices past 65,535, and so the indices go as 32 bits (else as 16).
static bool indicesAre32Bit = false;
// ready: true once all three are on the card; until then every polygon goes the old way.
static bool ready = false;

// RealTextureSize: a texture's real size in pixels, for static_level.cpp, which knows nothing of the card (TextureManager).
static bool RealTextureSize(uint32_t texture, uint32_t *width, uint32_t *height)
{
	return Tex_GetRealSize(texture, width, height);
}

// Which modules go in. Only what's staying where it is, and has the lists a polygon's normals come from.
static void ListModules(std::vector<StaticLevelInput> *modules)
{
	if (!Global_ModulePtr)
	{
		return;
	}

	SCENEMODULE const *scene = Global_ModulePtr[Global_Scene];

	if (!scene || !scene->sm_marray)
	{
		return;
	}

	for (int i = 0; i < ModuleArraySize; i++)
	{
		MODULE const *module = scene->sm_marray[i];

		if (!ModuleNeverMoves(module))
		{
			continue;
		}

		SHAPEHEADER const *shape = GetShapeData(module->m_mapptr->MapShape);

		if (!shape || !shape->sh_surfacepolygons || (shape->shapeflags & (ShapeFlag_Sprite | ShapeFlag_SpriteR)))
		{
			continue;
		}

		MODULEMAPBLOCK const *map = module->m_mapptr;

		// Nothing sets a module's own colours today, and they'd be a list with no length. A shape can also hold fewer colours than points: one stock module does.
		if (module->m_extraitemdata || !StaticLevel_ShapeHasItsColours(shape))
		{
			continue;
		}

		if (!StaticLevel_ModuleSitsStill(map->MapFlags, map->MapEuler.EulerX, map->MapEuler.EulerY, map->MapEuler.EulerZ))
		{
			continue;
		}

		VECTORCH const &place = module->m_mapptr->MapWorld;
		StaticLevelInput const input = { shape, { place.vx, place.vy, place.vz }, module->m_index };

		modules->push_back(input);
	}
}

// SendVertices: makes the card's list of corners and copies theLevel's corners into it; false when the card won't.
static bool SendVertices()
{
	UINT const bytes = (UINT)(theLevel.vertices.size() * sizeof(StaticVertex));
	void *memory = 0;

	if (FAILED(d3d.lpD3DDevice->CreateVertexBuffer(bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &vertexBuffer, NULL)))
	{
		vertexBuffer = 0;
		return false;
	}

	if (FAILED(vertexBuffer->Lock(0, bytes, &memory, 0)) || !memory)
	{
		return false;
	}

	memcpy(memory, &theLevel.vertices[0], bytes);
	vertexBuffer->Unlock();

	return true;
}

// SendColours: the same for the corners' baked colours.
static bool SendColours()
{
	UINT const bytes = (UINT)(theLevel.colours.size() * sizeof(D3DCOLOR));
	void *memory = 0;

	if (FAILED(d3d.lpD3DDevice->CreateVertexBuffer(bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &colourBuffer, NULL)))
	{
		colourBuffer = 0;
		return false;
	}

	if (FAILED(colourBuffer->Lock(0, bytes, &memory, 0)) || !memory)
	{
		return false;
	}

	memcpy(memory, &theLevel.colours[0], bytes);
	colourBuffer->Unlock();

	return true;
}

// SendIndices: the same for the indices, as 32 bits or cut to 16 (each fits: static_level.cpp keeps them under the card's reach).
static bool SendIndices()
{
	size_t const count = theLevel.indices.size();
	UINT const bytes = (UINT)(count * (indicesAre32Bit ? sizeof(uint32_t) : sizeof(uint16_t)));
	void *memory = 0;

	if (FAILED(d3d.lpD3DDevice->CreateIndexBuffer(bytes, D3DUSAGE_WRITEONLY, indicesAre32Bit ? D3DFMT_INDEX32 : D3DFMT_INDEX16, D3DPOOL_MANAGED, &indexBuffer, NULL)))
	{
		indexBuffer = 0;
		return false;
	}

	if (FAILED(indexBuffer->Lock(0, bytes, &memory, 0)) || !memory)
	{
		return false;
	}

	if (indicesAre32Bit)
	{
		memcpy(memory, &theLevel.indices[0], bytes);
	}
	else
	{
		uint16_t *shortIndices = (uint16_t *)memory;

		for (size_t i = 0; i < count; i++)
		{
			shortIndices[i] = (uint16_t)theLevel.indices[i];
		}
	}

	indexBuffer->Unlock();

	return true;
}

// Builds the list and sends it to the card, for StaticLevel_BuildThisLevel just below.
static void BuildTheList();

// StaticLevel_BuildThisLevel: when a level has loaded, lets go of the last level's lists and, if any of the switches that use them is on,
// builds and sends this level's.
void StaticLevel_BuildThisLevel()
{
	StaticLevel_Release();

	// Off means off: with neither switch, nothing is built, and the level loads as it always has.
	extern int StaticSurfaceOn;
	extern int StaticSurfaceCompare;
	extern int StaticSceneOn;

	if (!StaticSurfaceOn && !StaticSurfaceCompare && !StaticSceneOn)
	{
		return;
	}

	BuildTheList();
}

// BuildTheList: asks the card what it can take, hands static_level.cpp the modules that never move, and sends what comes back. On any
// refusal it says why in the log, keeps nothing, and the level stays on the old route.
static void BuildTheList()
{
	char line[300] = { 0 };

	if (!d3d.lpD3DDevice || !SurfacePictures_CardCanDrawThem(d3d.lpD3DDevice))
	{
		LogString("static level: this card can't draw the surface pictures, so the level stays on the old route");
		return;
	}

	D3DCAPS9 caps;

	if (FAILED(d3d.lpD3DDevice->GetDeviceCaps(&caps)))
	{
		LogString("static level: couldn't ask what the card can do, so the level stays on the old route");
		return;
	}

	indicesAre32Bit = caps.MaxVertexIndex > 0xFFFF;

	std::vector<StaticLevelInput> modules;
	ListModules(&modules);

	StaticLevelSetup setup;
	setup.modules = modules.empty() ? 0 : &modules[0];
	setup.numModules = (int)modules.size();
	setup.moduleNumbers = ModuleArraySize;
	setup.noTexture = (uint32_t)NO_TEXTURE;

	// What the card says it can take, and not what the index format could count. Nothing can catch an index past this once it's on the card.
	uint64_t const cardReach = (uint64_t)caps.MaxVertexIndex + 1;
	uint64_t const formatReach = indicesAre32Bit ? 0xFFFFFFFFull : 0xFFFFull;

	setup.mostVerticesForOneBase = (uint32_t)((cardReach < formatReach) ? cardReach : formatReach);
	setup.mostTrianglesInOneRange = caps.MaxPrimitiveCount;
	setup.textureSize = RealTextureSize;
	setup.cornerNormal = SurfaceNormals_CornerNormal;

	if (!StaticLevel_Work(setup, &theLevel))
	{
		_snprintf(line, sizeof(line) - 1, "static level: refused at module %d, polygon %d: %s. The level stays on the old route", theLevel.refusedModule, theLevel.refusedPolygon, theLevel.refused);
		LogString(line);
		theLevel.Clear();
		return;
	}

	if (theLevel.vertices.empty() || theLevel.indices.empty())
	{
		LogString("static level: nothing to send, so the level stays on the old route");
		theLevel.Clear();
		return;
	}

	if (!SendVertices() || !SendIndices() || !SendColours())
	{
		LogString("static level: the card wouldn't take the lists, so the level stays on the old route");
		StaticLevel_Release();
		return;
	}

	_snprintf(line, sizeof(line) - 1, "static level: %d modules, %d polygons in and %d left out, %u corners, %u triangles, %u ranges, %s indices",
		theLevel.modulesIn, theLevel.polygonsIn, theLevel.polygonsLeftOut, (unsigned int)theLevel.vertices.size(), (unsigned int)(theLevel.indices.size() / 3),
		(unsigned int)theLevel.ranges.size(), indicesAre32Bit ? "32-bit" : "16-bit");
	LogString(line);

	// The card has them now, and each frame only needs the ranges. With -dev they're kept, because the NORMAL LINES view reads them: these are the very numbers the card was sent.
	extern int DevMode;

	if (!DevMode)
	{
		std::vector<StaticVertex>().swap(theLevel.vertices);
		std::vector<uint32_t>().swap(theLevel.indices);
	}
	std::vector<uint32_t>().swap(theLevel.colours);

	ready = true;
	StaticScene_StartLevel();
}

// StaticLevel_Release: lets go of the card's three lists and of theLevel, and writes the level's stall and flicker reports.
void StaticLevel_Release()
{
	// the sun's own list is made from the same shapes, and goes when they do
	SunCasters_Release();

	FrameTiming_WriteStalls();   // the same moment a level ends, and this is the one place all of them pass
	Flicker_WriteReport();

	ready = false;

	if (vertexBuffer)
	{
		vertexBuffer->Release();
		vertexBuffer = 0;
	}

	if (indexBuffer)
	{
		indexBuffer->Release();
		indexBuffer = 0;
	}

	if (colourBuffer)
	{
		colourBuffer->Release();
		colourBuffer = 0;
	}

	theLevel.Clear();
}

// StaticLevel_Ready: whether this level's lists are on the card.
bool StaticLevel_Ready()
{
	return ready;
}

// StaticLevel_RangesOf: a module's runs of the fixed buffer, and in *count how many; none while the lists are not ready.
const StaticRange *StaticLevel_RangesOf(int moduleNumber, int *count)
{
	if (!ready)
	{
		*count = 0;
		return 0;
	}

	return theLevel.RangesOf(moduleNumber, count);
}

// StaticLevel_ModuleIsWhole: whether every polygon of the module is in the fixed buffer.
bool StaticLevel_ModuleIsWhole(int moduleNumber)
{
	return ready && theLevel.ModuleIsWhole(moduleNumber);
}

// StaticLevel_PolygonIsIn: whether that polygon of the module is in the fixed buffer.
bool StaticLevel_PolygonIsIn(int moduleNumber, int polygonNumber)
{
	return ready && theLevel.PolygonIsIn(moduleNumber, polygonNumber);
}

// StaticLevel_KeptVertices: the corners sent to the card, kept with -dev for the NORMAL LINES view (else none), and in *count how many.
const StaticVertex *StaticLevel_KeptVertices(size_t *count)
{
	*count = theLevel.vertices.size();
	return theLevel.vertices.empty() ? 0 : &theLevel.vertices[0];
}

// StaticLevel_KeptIndices: the same for the indices.
const uint32_t *StaticLevel_KeptIndices(size_t *count)
{
	*count = theLevel.indices.size();
	return theLevel.indices.empty() ? 0 : &theLevel.indices[0];
}

// StaticLevel_VertexBuffer, StaticLevel_ColourBuffer, StaticLevel_IndexBuffer: the card's lists, or 0 while they are not ready.
IDirect3DVertexBuffer9 *StaticLevel_VertexBuffer()
{
	return ready ? vertexBuffer : 0;
}

// The card's list of baked colours, or 0 while not ready.
IDirect3DVertexBuffer9 *StaticLevel_ColourBuffer()
{
	return ready ? colourBuffer : 0;
}

// The card's list of indices, or 0 while not ready.
IDirect3DIndexBuffer9 *StaticLevel_IndexBuffer()
{
	return ready ? indexBuffer : 0;
}

// StaticLevel_IndicesAre32Bit: whether the indices on the card are 32 bits.
bool StaticLevel_IndicesAre32Bit()
{
	return indicesAre32Bit;
}
