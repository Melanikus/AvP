// flood_snow_draw.cpp: draws the flood, the snow and the bridge strips of the rain and snow proof of concept on the card. Written 2026-12-22 for the AvP port.
// See flood_snow_view.h (what is read and how it becomes corners) and avpx/shaders/hlsl/floodSnow*.vsh/.psh (the look). Direct3D 9 only, for now.
//
// WHEN. Once a frame, in the frame's last drawing (d3d_render.cpp), just BEFORE the rain, after the solids, the shadows, the see-through polygons and the water:
// alpha-blended, depth tested, depth never written, no culling. The flakes and drips are drawn after this, so they fall over it.
// WHAT. Per module: the corners of its flood and of its snow, made again only when its version changes (the build-up code bumps it), kept in a buffer
// on the card; the bridge strips: all together, made again when the edges' count or flow change. The eye's own place and the clock go in as shader constants.
// SAFETY. The maps are read only; each size is checked before use (flood_snow_view.h); a card that won't make a buffer draws nothing and says so once.

#ifndef USE_D3D9
// no other renderer draws these yet (the OpenGL side comes after the proof)
#else

#include "console.h"
#include "debug_view.h"
#include "OnScreenKeyboard.h"
#include "TextureManager.h"
#include "r2base.h"
#include "Fonts.h"
#include <vector>
#include <map>
#include <unordered_set>   // the cut's mesh edges, for the torn seams' measure
#include <unordered_map>   // the kept wall feet by square, for the side snow (WallFeetKept)
#include <algorithm>
#include <climits>   // INT_MAX: AvPx water's view reach is held at it
#include <cmath>     // std::isfinite: the dusty stream's lips checked before they are used
#include <chrono>    // the snow's remake time, for the log
#include "logstring.h"
#include "render_list_cap.h"   // how many triangles and line corners one list may carry on the OpenGL renderer (its 1 MB cap)
#include "input.h"
#include "iofocus.h"
#include "RenderList.h"
#include "VertexBuffer.h"
#include "FmvCutscenes.h"
#include "menu_shape.h"   // the menus' one scale on a wide screen (MenuShape_WidthShare)
#include "surface_normals.h"
#include "shoulder_lamp.h"
#include "view_settings.h"
#include "surface_pictures.h"
#include "render_gl_surface_pictures.h"   // the surface pictures on OpenGL (any renderer but Direct3D 9: render_gl_surface_pictures.cpp, and its answers for a game with no screen in render_null_headless.cpp)
#ifndef USE_D3D9
#include "render_gl_passes.h"   // the shaders' registers, set by number (the relief drawing of the solids)
#endif
#include "shadow_gap.h"
#include "static_scene.h"
#include "shadow_shoot.h"
#include "shadow_shoot_sums.h"
#define UseLocalAssert FALSE
#include "ourasert.h"
#include <assert.h>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)
#include "menus.h"
#include "user_profile.h"
#include "menu_gfx.hpp"
#include "io.h"
#include "pheromone.h"
#include "tables.h"
#include "particle.h"
#include "avpx_data.h"   // AvPx's own water surfaces, from the level's AVPXDATA
#include "avpx_snow_balls.h"   // the snow's balls along the edges (drawn by DrawSnowBalls below)
#include "snow_tint.h"   // the snow's developer tint: each layer a colour of its own (-rendersnowtint)
#include "snow_cover.h"  // whether the stencil decides where the snow lies (-rendersnowcover=stencil)
#include "card_material.h"   // the card build-up's material: snow or water (the ground draws the field as water)
#include "water_tall.h"   // the tall picture's rows: where each sheet's first row lies (AvPxTall_FirstRow)
#include "water_column.h"   // the water falling from each source to its floor: where each column stands, its sums and its grid (AvPxWaterColumn_DrawOnCard)
#include "underwater_view.h"   // AvPxCardWater_MapOnCard: the card's water pictures, for the sink's vertex shader to read the pool's level from
#include "avpx_weather_buildup.h"   // AvPxCardWater_On: whether this level's card field is water; kAvPxEdgeDropsFrom: the hard angle's drop (the curtain is whole from it)
#include "snow_card.h"       // whether the snow builds up on the card (-rendersnowcard)
#include "snow_card_draw.h"  // the card's own pictures of the snow and its prints, read by the ground with the cut
#include "snow_stream.h"     // the dusty stream's lips (THE DUSTY STREAM below)
#include "snow_passes.h"     // each pass that can be left out for a look (-rendersnowoff), and its one log line
#include "snow_area.h"       // the cut's rims (AvPxSnowCutRims), for the measure of the depth along them
#include "height_fog.h"      // the alpha test's level red by its distance, read from the fog's readable depth
#include "device_reset_hooks.h"   // the alpha test's kept frame, let go before a device reset
#include "avpx_water_card.h"   // the sums AvPx's water on the card makes on the processor, tried by avpx_water_card_test
#include "avpx_list_room.h"    // the room AvPx's rain and waterfalls leave the rest of the frame, tried by render_list_test
#include "avpx_rain_roofs.h"   // where AvPx's rain can fall in each ticked module, a roof map made at the level's start
#include "avpx_rain_doors.h"   // how shut each of the level's doors is, for the rain
#include "avpx_rain_world.h"   // where one of AvPx's rain drops stops in the world, tried by avpx_rain_world_test
#include "avpx_water_stream.h" // the water's per-corner stream, its buffers made here on the card (added 2026-12-05 for the AvP port)
#include "avpx_rain_card.h"   // the rain's corners and the sink they are written into, for every renderer (added 2026-12-15 for the AvP port)
#include "avpx_fall_card.h"   // a waterfall sheet's numbers, handed to whichever renderer draws it (added 2026-12-15 for the AvP port)
#include "avpx_water_draw.h"  // a water surface's and tile's numbers, handed to whichever renderer draws them (added 2026-12-15 for the AvP port)
#include "platform_time.h"    // Platform_Ticks, for the rain's log lines on any system (added 2026-12-15 for the AvP port)
#include "editor_kept_marks.h" // the level editor's marks kept to the end of the frame under AvPx's lighting, tried by render_list_test (added 2026-12-06 for the AvP port)
#include "kshape.h"
#include "3dc.h"
#include "inline.h"
#include "gamedef.h"
#include "dxlog.h"
#include "d3d_hud.h"
#include "hud_layout.h"
#define HAVE_VISION_H 1
#include "lighting.h"
#include "showcmds.h"
#include "frustum.h"
#include "texel_centre.h"
#include "particle_depth.h"
#include "render_common.h"   // the corners' structs and the renderer's record, d3d, on every system (added 2026-12-15 for the AvP port)
#include "ShaderManager.h"   // the shaders (EffectManager, kNullEffectID), which d3_func.h brought in before
#include "VertexDeclaration.h"
#include "IndexBuffer.h"
#ifdef USE_D3D9
#include "d3_func.h"   // the Direct3D 9 renderer itself (Modified 2026-12-15 for the AvP port: it came in through d3d_render.h before)
#endif
#include "d3d_render.h"
#include "pixel_lights.h"
#include "sun_light.h"
#include "star_globe.h"    // StarGlobe_Draw: the level editor's views of a level with no star system (D3D_DrawBackdrop)
#include "flood_snow_view.h"
#include "flood_snow_walls.h"   // the side snow's corners (made once a level)

extern float ViewMatrix[12];                 // the camera's view of the level for this frame (kshape.cpp)
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;   // the view: where the eye is
extern int LightIntensityAtPoint(VECTORCH *pointPtr);   // kshape.cpp: the level's lights at a point, 0 to ONE_FIXED (at least the ambience)
extern int GlobalAmbience;                              // the level's ambient light, 0 to ONE_FIXED

namespace
{
	struct LayerBuffer
	{
		IDirect3DVertexBuffer9 *buffer = nullptr;
		unsigned capacity = 0;      // corners the buffer holds
		unsigned used = 0;          // corners drawn
		unsigned version = 0xFFFFFFFFu;
		unsigned madeAtFrame = 0;   // the frame it was last made, so a map that changes every frame is made again only every few
		bool made = false;
		IDirect3DIndexBuffer9 *indices = nullptr;   // the indexed ground's triangles (32-bit indices into buffer; FillIndexed); null: drawn unindexed
		unsigned indexCapacity = 0;                  // indices the index buffer holds
		unsigned indexUsed = 0;                      // indices drawn (three a triangle); 0: the layer is unindexed
	};

	struct ModuleBuffers
	{
		LayerBuffer flood;
		LayerBuffer snow;
		FloodSnow::SnowCellFloors cellFloors;   // which floors lie in each cell: the ground the snow lies on (made once per map, with the snow's corners)
		std::vector<float> light;               // the level's light at each cell's ground, 0 to 1, for the snow (MakeSnowLight)
		unsigned lightMadeAtFrame = 0;
		IDirect3DTexture9 *map = nullptr;       // the map's picture on the card, a texel a cell: red the snow's depth, green open to the sky, blue the light
		unsigned mapVersion = 0xFFFFFFFFu;      // the map's version the picture was last written from
		bool mapLightNew = false;               // the light was read again since the picture was written
		IDirect3DTexture9 *openFine = nullptr;  // the fine open mask on the card (25 cm a texel; WriteOpenFine), for the snow's edge; null: the picture's green
		bool openFineTried = false;             // written (or found unusable) once: the mask is made once per map
		IDirect3DTexture9 *openTaper = nullptr; // the taper on the card (the distance to the nearest covered place, 25 cm a texel), read when the stencil decides the cover
		LayerBuffer drapes;                     // the snow curling over this map's lips (BuildSnowDrapes), made once
		int drapesMadeForEdges = -1;            // how many edges the source had when they were made
	};

	// The level's light on the snow: for each cell of map mi, the game's own sum of the lights that reach its ground (30 cm over the floor its line landed
	// on), as a share of full light. A cell with no floor takes its brightest neighbour's (so a pool of light does not go dark at its edge), and else the
	// level's ambience. The snow casts no shadow: it only takes the light that is there.
	void MakeSnowLight(const FloodSnowSource &src, int mi, std::vector<float> *light)
	{
		const FloodSnowModuleView &m = src.modules[mi];
		const size_t cells = (size_t)m.cellsX * (size_t)m.cellsZ;
		light->assign(cells, -1.0f);

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				const int fi = m.floor[at];

				if (fi < 0 || fi >= src.floorCount)
				{
					continue;
				}

				const float x = (float)m.originX + ((float)cx + 0.5f) * (float)m.cellSize;
				const float z = (float)m.originZ + ((float)cz + 0.5f) * (float)m.cellSize;
				VECTORCH place;
				place.vx = (int)x;
				place.vy = (int)(FloodSnow::FloorPlaneY(src.floors[fi], x, z) - 300.0f);
				place.vz = (int)z;
				(*light)[at] = (float)LightIntensityAtPoint(&place) / (float)ONE_FIXED;
			}
		}

		const std::vector<float> read = *light;
		const float ambience = (float)GlobalAmbience / (float)ONE_FIXED;

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

				if (read[at] >= 0.0f)
				{
					continue;
				}

				float best = -1.0f;

				for (int dz = -1; dz <= 1; dz++)
				{
					for (int dx = -1; dx <= 1; dx++)
					{
						const int nx = cx + dx, nz = cz + dz;

						if (nx >= 0 && nz >= 0 && nx < m.cellsX && nz < m.cellsZ)
						{
							const float v = read[(size_t)nz * (size_t)m.cellsX + (size_t)nx];
							best = v > best ? v : best;
						}
					}
				}

				(*light)[at] = best >= 0.0f ? best : ambience;
			}
		}
	}

	// The map's picture on the card (the snow's pixel and vertex shaders read it bilinearly; flood_snow_view.h says why): a texel a cell, red the snow's
	// depth (0 to kSnowPictureTop, 600 mm: the build-up's kAvPxSnowDriftDepth, the deepest a drift against a wall grows), green full where the cell is
	// open to the sky with a floor (0 elsewhere, so the snow's edge ramps between cells), blue the level's light there, alpha the FLOOD's depth (0 to
	// 500 mm, kAvPxWaterFullDepth: the flood's pass reads the same picture). 16 BITS A CHANNEL (A16B16G16R16; seen as rings in the
	// snow's shading): at 8 bits the depth went in steps of 2.3 mm, which the mounds and their light turned into contour rings. A card that will not
	// make a 16-bit picture gets the 8-bit one (A8R8G8B8), read the same way. Made when missing or when the map's size changed; written whole each time
	// (a map a few hundred cells a side is a few hundred KB to a MB). False when the card would not make or lock it.
	const int kSnowPictureTop = 600;   // mm of snow at red's top (the shaders read red back x600: floodSnowGround.vsh, floodSnowSnow.psh)

	bool WriteSnowMap(LPDIRECT3DDEVICE9 device, const FloodSnowSource &src, int mi, ModuleBuffers &mb)
	{
		const FloodSnowModuleView &m = src.modules[mi];
		D3DSURFACE_DESC described;

		if (mb.map && (FAILED(mb.map->GetLevelDesc(0, &described)) || described.Width != (UINT)m.cellsX || described.Height != (UINT)m.cellsZ))
		{
			mb.map->Release();
			mb.map = nullptr;
		}

		if (!mb.map && FAILED(device->CreateTexture((UINT)m.cellsX, (UINT)m.cellsZ, 1, 0, D3DFMT_A16B16G16R16, D3DPOOL_MANAGED, &mb.map, NULL))
			&& FAILED(device->CreateTexture((UINT)m.cellsX, (UINT)m.cellsZ, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &mb.map, NULL)))
		{
			mb.map = nullptr;
			return false;
		}

		if (FAILED(mb.map->GetLevelDesc(0, &described)))
		{
			return false;
		}

		const bool sixteen = described.Format == D3DFMT_A16B16G16R16;
		const uint32_t top = sixteen ? 65535u : 255u;   // a channel's full value
		D3DLOCKED_RECT locked;

		if (FAILED(mb.map->LockRect(0, &locked, NULL, 0)) || !locked.pBits)
		{
			return false;
		}

		const bool lit = mb.light.size() == (size_t)m.cellsX * (size_t)m.cellsZ;

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			uint8_t *row = (uint8_t *)locked.pBits + (size_t)cz * (size_t)locked.Pitch;

			for (int cx = 0; cx < m.cellsX; cx++)
			{
				const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				const bool open = m.open[at] && m.floor[at] >= 0;
				uint32_t depth = (open && m.snow) ? (uint32_t)m.snow[at] * top / (uint32_t)kSnowPictureTop : 0u;   // 0 to 600 mm: a drift against a wall builds past the ground's 300
				uint32_t water = (open && m.water) ? (uint32_t)m.water[at] * top / 500u : 0u;   // the flood's depth, 0 to 500 mm (kAvPxWaterFullDepth)
				depth = depth > top ? top : depth;
				water = water > top ? top : water;
				float shareOfLight = lit ? mb.light[at] : 1.0f;
				shareOfLight = shareOfLight < 0.0f ? 0.0f : (shareOfLight > 1.0f ? 1.0f : shareOfLight);
				const uint32_t light = (uint32_t)(shareOfLight * (float)top + 0.5f);
				const uint32_t openness = open ? top : 0u;

				if (sixteen)
				{
					// A16B16G16R16: four 16-bit numbers, red first in memory, then green, blue, alpha
					uint16_t *texel = (uint16_t *)(row + (size_t)cx * 8u);
					texel[0] = (uint16_t)depth;
					texel[1] = (uint16_t)openness;
					texel[2] = (uint16_t)light;
					texel[3] = (uint16_t)water;
				}
				else
				{
					// A8R8G8B8: alpha the water, red the snow, green open, blue the light, in one 32-bit number
					((uint32_t *)row)[cx] = (water << 24) | (depth << 16) | (openness << 8) | light;
				}
			}
		}

		mb.map->UnlockRect(0);
		mb.mapVersion = m.version;
		mb.mapLightNew = false;
		return true;
	}

	std::map<int, ModuleBuffers> modules;     // by the module's place in the source's list
	LayerBuffer strips;
	LayerBuffer wallSnow;                     // the side snow on the walls and steep faces, made once a level (flood_snow_walls.h)
	const FloodSnowWallView *wallsBuiltFrom = nullptr;   // the wall list it was made from, and its length: made again only for a new one
	int wallsBuiltCount = 0;
	unsigned wallsBuiltCut = 0;                         // the cut it took its feet from (FloodSnowSource cutGroundVersion): made again for a new one
	float wallsBuiltWinding = 0.0f;                     // the ground's winding the coat's fans were turned by: made again when it changes (the cut cover switched on or off by J)
	float groundWinding = 0.0f;                         // the cut's ground's winding (FloodSnow::GroundWinding, +1 or -1), measured once for each cut made; 0: no cut's ground is on the card
	float surfaceWinding = 0.0f;                        // the one water surface's own (the same builder lays it), measured when it goes onto the card: a water level's ground pass is culled by it
	LPDIRECT3DDEVICE9 buffersDevice = nullptr;
	bool toldNoEffect = false;
	bool toldNoBuffer = false;
	bool toldSource = false;
	unsigned toldCorners = 0;   // the corners made last told
	unsigned long long cornersDrawn = 0;
	unsigned framesDrawn = 0;
	const unsigned kMakeEveryFrames = 6;   // a layer whose depths change is made again at most this often (in frames)
	const unsigned kLightEveryFrames = 30;      // the level's light on the snow is read again at most this often (lights flicker and move, slowly)
	const bool kDrawDrapes = false;   // the cornices over roof and ledge edges (BuildSnowDrapes): OFF. Separate edge pieces (the drapes, then the cornices) kept coming apart at their ends and corners; the edge is to be the ground snow itself, rounded down over its last decimetres. The cornice code stays until that is done
	double snowBuildMsMost = 0.0, snowBuildMsSum = 0.0;   // how long the snow's remakes took, for the log
	unsigned snowBuilds = 0;

	// FOOTPRINTS AND TRAILS: the build-up's trail map round the player (FloodSnowTrailView), as a picture on the card for the snow's pixel shader
	// (floodSnowSnow.psh's Prints, stage 1): a texel the change to the snow's top in mm, + 1000 (1000: none), 16 bits (L16: a card without it draws no prints, and
	// the snow as before). Written whole when the trail's version moves (512 x 512 x 2 bytes).
	IDirect3DTexture9 *trailMap = nullptr;
	unsigned trailVersion = 0xFFFFFFFFu;

	// THE SKY'S SHADOW VOLUMES on the card (snow_cover.h; the source's skyVolumes, made once at load), put there again when their version moves
	LayerBuffer skyVolumeLayer;
	unsigned skyVolumesOnCard = 0xFFFFFFFFu;
	bool toldNoStencilCover = false;   // the stencil's cover was asked for but can't be drawn (said once)

	// THE CUT'S GROUND on the card (snow_cover.h; the source's cutGround, made once at load), indexed, put there again when its version moves
	LayerBuffer cutGroundLayer;
	unsigned cutGroundOnCard = 0xFFFFFFFFu;
	// THE GROUND UNDER COVER on the card (water; the source's underGround, made with the cut's): the second sheet's ground, put there again when the cut's version moves
	LayerBuffer underGroundLayer;
	unsigned underGroundOnCard = 0xFFFFFFFFu;
	// THE ONE WATER SURFACE (flood_snow_view.h FloodSnowSource waterSurface): every floor of the level in one mesh, and beside its corners, as a second
	// stream, what each reads of the water's field (FloodSnowWaterCorner). Made on the card with the cut's ground and at its version
	LayerBuffer waterSurfaceLayer;
	unsigned surfaceFramesWaiting = 0;   // the frames the surface was made but could not be drawn yet (its pictures not the card's size), until it first draws (said then)
	IDirect3DVertexBuffer9 *waterSurfaceRecords = nullptr;
	unsigned waterSurfaceRecordsRoom = 0;   // records the buffer holds
	unsigned waterSurfaceOnCard = 0xFFFFFFFFu;
	bool toldNoCut = false;   // the cut was asked for but can't be drawn (said once)

	bool WriteTrailMap(LPDIRECT3DDEVICE9 device, const FloodSnowTrailView &trail)
	{
		// the view is checked before a byte is copied: values, a size inside the cap and a texel with a side
		if (!trail.change || trail.size <= 0 || trail.size > kFloodSnowMostTrailSize || trail.cellSize <= 0)
		{
			return false;
		}

		D3DSURFACE_DESC described;

		if (trailMap && (FAILED(trailMap->GetLevelDesc(0, &described)) || described.Width != (UINT)trail.size || described.Height != (UINT)trail.size))
		{
			trailMap->Release();
			trailMap = nullptr;
		}

		if (!trailMap && FAILED(device->CreateTexture((UINT)trail.size, (UINT)trail.size, 1, 0, D3DFMT_L16, D3DPOOL_MANAGED, &trailMap, NULL)))
		{
			trailMap = nullptr;
			return false;
		}

		if (FAILED(trailMap->GetLevelDesc(0, &described)))
		{
			return false;
		}

		D3DLOCKED_RECT locked;

		if (FAILED(trailMap->LockRect(0, &locked, NULL, 0)))
		{
			return false;
		}

		if (!locked.pBits || locked.Pitch < (INT)((size_t)trail.size * sizeof(uint16_t)))   // a row must hold a row of the trail
		{
			trailMap->UnlockRect(0);
			return false;
		}

		for (int z = 0; z < trail.size; z++)
		{
			uint8_t *row = (uint8_t *)locked.pBits + (size_t)z * (size_t)locked.Pitch;
			const uint16_t *from = trail.change + (size_t)z * (size_t)trail.size;

			memcpy(row, from, (size_t)trail.size * sizeof(uint16_t));
		}

		trailMap->UnlockRect(0);
		trailVersion = trail.version;
		return true;
	}

	// THE SNOW'S EDGE AT 25 CM: the build-up's fine open mask (each 25 cm of the map, open to the sky or not), as an 8-bit picture on the card for the
	// snow's pixel shader (floodSnowSnow.psh's Fine, stage 2). Where the sky closes along a line off the map's 1 m grid (a roof's diagonal edge), the
	// cells' own open flag made the snow's edge a staircase of 1 m teeth; read from this, the teeth are 25 cm and blended away. Written once per map.
	// A map without a mask, or a card without L8, keeps the picture's green (the 1 m edge).
	static const int kMostFineSide = 4096;   // texels: the most along either side the mask may have (a card's own limit is about there)

	// One of the map's 25 cm pictures (data: (cellsX x fine) x (cellsZ x fine) bytes, row by row) as an 8-bit picture on the card in *picture (made again).
	// The view is checked before a byte is copied: data, 1 to 8 subcells a cell, a size inside the limit. Gives back false (and *picture null) when it can't.
	bool WriteFinePicture(LPDIRECT3DDEVICE9 device, const FloodSnowModuleView &m, const uint8_t *data, IDirect3DTexture9 **picture, const char *what)
	{
		if (*picture)
		{
			(*picture)->Release();
			*picture = nullptr;
		}

		if (!data || m.fine < 1 || m.fine > 8 || m.cellsX < 1 || m.cellsZ < 1 || m.cellsX > kMostFineSide / m.fine || m.cellsZ > kMostFineSide / m.fine)
		{
			return false;
		}

		const UINT width = (UINT)(m.cellsX * m.fine);
		const UINT height = (UINT)(m.cellsZ * m.fine);

		if (FAILED(device->CreateTexture(width, height, 1, 0, D3DFMT_L8, D3DPOOL_MANAGED, picture, NULL)))
		{
			*picture = nullptr;
			LogString(std::string("AvPx snow: the card would not take ") + what + " (L8)");
			return false;
		}

		D3DLOCKED_RECT locked;

		if (FAILED((*picture)->LockRect(0, &locked, NULL, 0)) || !locked.pBits || locked.Pitch < (INT)width)
		{
			(*picture)->Release();
			*picture = nullptr;
			return false;
		}

		for (UINT z = 0; z < height; z++)
		{
			memcpy((uint8_t *)locked.pBits + (size_t)z * (size_t)locked.Pitch, data + (size_t)z * (size_t)width, (size_t)width);
		}

		(*picture)->UnlockRect(0);
		return true;
	}

	bool WriteOpenFine(LPDIRECT3DDEVICE9 device, const FloodSnowModuleView &m, ModuleBuffers &mb)
	{
		if (!WriteFinePicture(device, m, m.openFine, &mb.openFine, "the fine open mask, so the snow's edge stays at the cells' 1 m"))
		{
			return false;
		}

		const UINT width = (UINT)(m.cellsX * m.fine);
		const UINT height = (UINT)(m.cellsZ * m.fine);

		// for the log: where the mask and the cells' own open flag disagree (a subcell open in a closed cell, or closed in an open one)
		long long openInClosed = 0, closedInOpen = 0;

		if (m.open)
		{
			for (UINT z = 0; z < height; z++)
			{
				for (UINT x = 0; x < width; x++)
				{
					const bool cellOpen = m.open[(size_t)(z / (UINT)m.fine) * (size_t)m.cellsX + (size_t)(x / (UINT)m.fine)] != 0;
					const bool subOpen = m.openFine[(size_t)z * (size_t)width + (size_t)x] != 0;
					openInClosed += (subOpen && !cellOpen) ? 1 : 0;
					closedInOpen += (!subOpen && cellOpen) ? 1 : 0;
				}
			}
		}

		LogString("AvPx snow: the fine open mask is on the card (" + std::to_string(width) + " x " + std::to_string(height) + "); subcells open in a closed cell: "
			+ std::to_string(openInClosed) + ", closed in an open cell: " + std::to_string(closedInOpen));
		return true;
	}

	// Whether this card takes 32-bit indices, asked once per device (ReleaseAll forgets it): 0 not asked yet, 1 yes, -1 no (the ground is then drawn unindexed),
	// and the highest corner number it can draw (D3DCAPS9.MaxVertexIndex)
	int indices32 = 0;
	unsigned long cardMostIndex = 0;
	bool toldIndexFallback = false;

	// The card asked once (indices32, cardMostIndex above), for every pass that draws indexed: the ground and the dusty stream. A card that won't answer
	// takes no 32-bit indices and numbers no corner (0)
	void AskCardIndices(LPDIRECT3DDEVICE9 device)
	{
		if (indices32 != 0)
		{
			return;
		}

		D3DCAPS9 caps;
		bool const asked = device && SUCCEEDED(device->GetDeviceCaps(&caps));

		indices32 = asked && caps.MaxVertexIndex > 0xFFFF ? 1 : -1;
		cardMostIndex = asked ? (unsigned long)caps.MaxVertexIndex : 0;
	}

	// Whether this card's vertex shader can read a picture of 32-bit numbers (D3DFMT_R32F, the build-up's own on the card), asked once per device
	// (ReleaseAll forgets it): 0 not asked yet, 1 yes, -1 no (the ground then reads the processor's depth, as before)
	int cardVertexReads = 0;
	bool toldCardNotRead = false;

	void Release(LayerBuffer &b)
	{
		if (b.buffer)
		{
			b.buffer->Release();
		}

		if (b.indices)
		{
			b.indices->Release();
		}

		b = LayerBuffer();
	}

	void ReleaseStream();   // THE DUSTY STREAM's buffers (below)

	void ReleaseAll()
	{
		ReleaseStream();

		for (auto &m : modules)
		{
			Release(m.second.flood);
			Release(m.second.snow);
			Release(m.second.drapes);

			if (m.second.map)
			{
				m.second.map->Release();
				m.second.map = nullptr;
			}

			if (m.second.openFine)
			{
				m.second.openFine->Release();
				m.second.openFine = nullptr;
			}

			if (m.second.openTaper)
			{
				m.second.openTaper->Release();
				m.second.openTaper = nullptr;
			}
		}

		modules.clear();

		if (trailMap)
		{
			trailMap->Release();
			trailMap = nullptr;
		}

		trailVersion = 0xFFFFFFFFu;
		Release(skyVolumeLayer);
		skyVolumesOnCard = 0xFFFFFFFFu;
		Release(cutGroundLayer);
		cutGroundOnCard = 0xFFFFFFFFu;
		Release(underGroundLayer);
		underGroundOnCard = 0xFFFFFFFFu;
		Release(waterSurfaceLayer);

		if (waterSurfaceRecords)
		{
			waterSurfaceRecords->Release();
			waterSurfaceRecords = nullptr;
		}

		waterSurfaceRecordsRoom = 0;
		waterSurfaceOnCard = 0xFFFFFFFFu;
		groundWinding = 0.0f;
		surfaceWinding = 0.0f;
		Release(strips);
		Release(wallSnow);
		wallsBuiltFrom = nullptr;
		wallsBuiltCount = 0;
		wallsBuiltCut = 0;
		wallsBuiltWinding = 0.0f;
		buffersDevice = nullptr;
		indices32 = 0;   // a new device is asked again
		cardMostIndex = 0;
		cardVertexReads = 0;
	}

	// Put these corners in the layer's buffer, making the buffer bigger when it has to be
	bool Fill(LPDIRECT3DDEVICE9 device, LayerBuffer &b, const std::vector<FloodSnowCorner> &corners)
	{
		b.used = 0;
		b.indexUsed = 0;   // drawn unindexed from here on

		if (corners.empty())
		{
			b.made = true;
			return true;
		}

		if (corners.size() > (size_t)FloodSnow::kMostLayerCorners)
		{
			// far more than any real map makes: refused, and said so (not blamed on the card)
			LogString("AvPx flood and snow: a layer of " + std::to_string(corners.size()) + " corners passed the cap of " + std::to_string(FloodSnow::kMostLayerCorners) + ", so it isn't drawn");
			return false;
		}

		if (!b.buffer || b.capacity < corners.size())
		{
			if (b.buffer)
			{
				b.buffer->Release();
				b.buffer = nullptr;
			}

			unsigned const room = (unsigned)(corners.size() + corners.size() / 4 + 64);

			if (FAILED(device->CreateVertexBuffer(room * (UINT)sizeof(FloodSnowCorner), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &b.buffer, NULL)))
			{
				b.buffer = nullptr;
				b.capacity = 0;
				return false;
			}

			b.capacity = room;
		}

		void *into = nullptr;

		if (FAILED(b.buffer->Lock(0, (UINT)(corners.size() * sizeof(FloodSnowCorner)), &into, 0)) || !into)
		{
			return false;
		}

		memcpy(into, corners.data(), corners.size() * sizeof(FloodSnowCorner));
		b.buffer->Unlock();
		b.used = (unsigned)corners.size();
		b.made = true;
		return true;
	}

	// The indexed ground (FloodSnow::SnowMesh) in the layer's two buffers, each made bigger when it has to be. A card that can't take 32-bit indices, or can't number
	// this many corners, or won't make the index buffer, gets the same triangles unindexed (each corner written out per triangle: Fill, as before the index)
	bool FillIndexed(LPDIRECT3DDEVICE9 device, LayerBuffer &b, const FloodSnow::SnowMesh &mesh)
	{
		AskCardIndices(device);

		bool const fits = mesh.corners.size() <= (size_t)FloodSnow::Grid().groundVertices && mesh.indices.size() <= (size_t)FloodSnow::Grid().groundIndices
			&& mesh.indices.size() % 3 == 0 && (mesh.corners.empty() || mesh.corners.size() - 1 <= (size_t)cardMostIndex);
		bool made = false;

		if (indices32 == 1 && fits)
		{
			made = true;

			// the corners: every index must name one of them (the builder makes them so; checked again here, as nothing can catch a bad one on the card)
			for (uint32_t const index : mesh.indices)
			{
				if (index >= mesh.corners.size())
				{
					made = false;
					break;
				}
			}

			if (made && (!b.buffer || b.capacity < mesh.corners.size()))
			{
				if (b.buffer)
				{
					b.buffer->Release();
					b.buffer = nullptr;
				}

				unsigned const room = (unsigned)(mesh.corners.size() + mesh.corners.size() / 4 + 64);
				b.capacity = 0;

				if (SUCCEEDED(device->CreateVertexBuffer(room * (UINT)sizeof(FloodSnowCorner), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &b.buffer, NULL)))
				{
					b.capacity = room;
				}
				else
				{
					b.buffer = nullptr;
					made = false;
				}
			}

			if (made && (!b.indices || b.indexCapacity < mesh.indices.size()))
			{
				if (b.indices)
				{
					b.indices->Release();
					b.indices = nullptr;
				}

				unsigned const room = (unsigned)(mesh.indices.size() + mesh.indices.size() / 4 + 192);
				b.indexCapacity = 0;

				if (SUCCEEDED(device->CreateIndexBuffer(room * 4u, D3DUSAGE_WRITEONLY, D3DFMT_INDEX32, D3DPOOL_MANAGED, &b.indices, NULL)))
				{
					b.indexCapacity = room;
				}
				else
				{
					b.indices = nullptr;
					indices32 = -1;   // the card says yes but won't make one: unindexed from now on
					made = false;
				}
			}

			void *into = nullptr;

			if (made && !mesh.corners.empty())
			{
				if (SUCCEEDED(b.buffer->Lock(0, (UINT)(mesh.corners.size() * sizeof(FloodSnowCorner)), &into, 0)) && into)
				{
					memcpy(into, mesh.corners.data(), mesh.corners.size() * sizeof(FloodSnowCorner));
					b.buffer->Unlock();
				}
				else
				{
					made = false;
				}
			}

			into = nullptr;

			if (made && !mesh.indices.empty())
			{
				if (SUCCEEDED(b.indices->Lock(0, (UINT)(mesh.indices.size() * sizeof(uint32_t)), &into, 0)) && into)
				{
					memcpy(into, mesh.indices.data(), mesh.indices.size() * sizeof(uint32_t));
					b.indices->Unlock();
				}
				else
				{
					made = false;
				}
			}

			if (made)
			{
				b.used = (unsigned)mesh.corners.size();
				b.indexUsed = (unsigned)mesh.indices.size();
				b.made = true;
				return true;
			}
		}

		// THE FALLBACK: the same triangles, unindexed
		if (!toldIndexFallback)
		{
			LogString("AvPx snow: the ground is drawn unindexed (" + std::string(indices32 != 1 ? "the card takes no 32-bit indices or wouldn't make an index buffer" :
			          !fits ? "its corners or indices passed a cap" : "its buffers wouldn't take it") + ")");
			toldIndexFallback = true;
		}

		if (b.indices)
		{
			b.indices->Release();
			b.indices = nullptr;
			b.indexCapacity = 0;
		}

		// past the unindexed cap the layer is refused here, before any copy, and said so (a copy cut short to whole triangles could fall back under the cap
		// and be drawn with part of the ground missing and nothing in the log)
		if (mesh.indices.size() > (size_t)FloodSnow::kMostLayerCorners)
		{
			LogString("AvPx flood and snow: the ground's " + std::to_string(mesh.indices.size()) + " corners unindexed pass the cap of " + std::to_string(FloodSnow::kMostLayerCorners)
			          + ", so it isn't drawn");
			b.used = 0;
			b.indexUsed = 0;
			return false;
		}

		std::vector<FloodSnowCorner> flat;
		flat.reserve(mesh.indices.size());

		// whole triangles only: one with an index past the corners is left out entirely (a builder bug), counted and said
		size_t leftOut = 0;

		for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
		{
			uint32_t const i0 = mesh.indices[t], i1 = mesh.indices[t + 1], i2 = mesh.indices[t + 2];

			if (i0 >= mesh.corners.size() || i1 >= mesh.corners.size() || i2 >= mesh.corners.size())
			{
				leftOut++;
				continue;
			}

			flat.push_back(mesh.corners[i0]);
			flat.push_back(mesh.corners[i1]);
			flat.push_back(mesh.corners[i2]);
		}

		if (leftOut > 0)
		{
			LogString("AvPx flood and snow: " + std::to_string(leftOut) + " triangles of the ground named a corner that isn't there, and were left out (a builder bug)");
		}

		return Fill(device, b, flat);
	}

	// EACH PASS SAYS ONCE WHAT IT DRAWS (snow_passes.h): the first frame it draws, its triangles (-1: not counted here) and what it reads
	bool toldPass[kSnowPassCount] = {};

	void TellPassOnce(int pass, long long triangles, std::string const &reads)
	{
		if (pass < 0 || pass >= kSnowPassCount || toldPass[pass])
		{
			return;
		}

		toldPass[pass] = true;
		LogString(std::string("AvPx snow pass: ") + AvPxSnowPassName(pass) + " drawn" + (triangles >= 0 ? ": " + std::to_string(triangles) + " triangles" : "") +
			", reads " + reads + " (said once)");
	}

	// THE DEPTH ALONG THE CUT'S EDGES, MEASURED (asked: does the depth by an edge still step from one 1 m cell to the next?). Along every rim of the cut's
	// ground, every 25 cm, the processor's depth 20 cm inside the rim, read as the cut's ground reads it (its four nearest cells, the open ones only;
	// the card's own is the same, as the little map's check shows, and is never read back for this); then how much it changes from one sample to the
	// next (25 cm on) and to the one a metre on: the mean, the 95th of every 100 and the most, in mm, with where the most is. Said at the frames asked.
	void TellEdgeDepths(FloodSnowSource const &source, unsigned frame)
	{
		// (a water level has no cut's ground to measure: the one water surface is its water, and the cut's ground is the snow's)
		if (AvPxCardWater_On())
		{
			static bool toldWater = false;

			if (!toldWater)
			{
				toldWater = true;
				LogString("AvPx snow edge depths: none on a water level (the cut's ground is the snow's; the water is the one surface)");
			}

			return;
		}

		FloodSnowModuleView const *m = nullptr;

		for (int i = 0; i < source.count && i < kFloodSnowMostModules && !m; i++)
		{
			FloodSnowModuleView const &v = source.modules[i];
			m = (v.snow && v.open && v.floor && v.cellsX > 0 && v.cellsZ > 0 && v.cellSize > 0) ? &v : nullptr;   // the level's map (the cut lies on the first)
		}

		if (!m || AvPxSnowCutRims.empty())
		{
			LogString("AvPx snow edge depths: nothing to measure (no map, or the cut has no rims)");
			return;
		}

		auto depthAt = [m](float x, float z, bool *anyOpen) -> float
		{
			float const u = (x - (float)m->originX) / (float)m->cellSize - 0.5f, w = (z - (float)m->originZ) / (float)m->cellSize - 0.5f;
			float const fu = floorf(u), fw = floorf(w);
			float sum = 0.0f, weights = 0.0f;

			for (int k = 0; k < 4; k++)
			{
				int cx = (int)fu + (k & 1), cz = (int)fw + (k >> 1);
				cx = cx < 0 ? 0 : (cx >= m->cellsX ? m->cellsX - 1 : cx);
				cz = cz < 0 ? 0 : (cz >= m->cellsZ ? m->cellsZ - 1 : cz);
				size_t const at = (size_t)cz * (size_t)m->cellsX + (size_t)cx;
				float const weight = ((k & 1) ? u - fu : 1.0f - (u - fu)) * ((k >> 1) ? w - fw : 1.0f - (w - fw));

				if (m->open[at] && m->floor[at] >= 0)
				{
					sum += weight * (float)m->snow[at];
					weights += weight;
				}
			}

			*anyOpen = weights > 0.001f;
			return *anyOpen ? sum / weights : 0.0f;
		};

		std::vector<float> steps, metres;
		double depthSum = 0.0;
		long long samples = 0, noOpen = 0;
		float worstMetre = -1.0f, worstX = 0.0f, worstZ = 0.0f;
		const long long kMostSamples = 400000;

		for (FloodSnow::SnowRimSeg const &r : AvPxSnowCutRims)
		{
			float const dx = r.bx - r.ax, dz = r.bz - r.az, length = sqrtf(dx * dx + dz * dz);
			float const outLength = sqrtf(r.outX * r.outX + r.outZ * r.outZ);

			if (IsNaN(length) || !(length > 1.0f) || IsNaN(outLength) || !(outLength > 0.0f) || samples >= kMostSamples)
			{
				continue;
			}

			int const count = (int)(length / 250.0f) + 1;
			std::vector<float> along;

			for (int s = 0; s <= count && samples < kMostSamples; s++)
			{
				float const t = (float)s / (float)count;
				bool open = false;
				float const d = depthAt(r.ax + dx * t - r.outX / outLength * 200.0f, r.az + dz * t - r.outZ / outLength * 200.0f, &open);
				samples++;

				if (!open)
				{
					noOpen++;
					along.push_back(-1.0f);
					continue;
				}

				depthSum += d;
				along.push_back(d);
				size_t const n = along.size();

				if (n >= 2 && along[n - 2] >= 0.0f)
				{
					steps.push_back(fabsf(d - along[n - 2]));
				}

				if (n >= 5 && along[n - 5] >= 0.0f)
				{
					float const change = fabsf(d - along[n - 5]);
					metres.push_back(change);

					if (change > worstMetre)
					{
						worstMetre = change;
						worstX = r.ax + dx * t;
						worstZ = r.az + dz * t;
					}
				}
			}
		}

		auto spread = [](std::vector<float> &v) -> std::string
		{
			if (v.empty())
			{
				return "none";
			}

			double sum = 0.0;

			for (float x : v)
			{
				sum += x;
			}

			std::sort(v.begin(), v.end());
			return "mean " + std::to_string((int)(sum / (double)v.size() + 0.5)) + ", 95% under " + std::to_string((int)(v[(v.size() * 95) / 100] + 0.5f)) + ", most " +
				std::to_string((int)(v.back() + 0.5f));
		};

		long long const withDepth = samples - noOpen;
		LogString("AvPx snow edge depths at frame " + std::to_string(frame) + ": " + std::to_string(samples) + " samples 20 cm inside " + std::to_string(AvPxSnowCutRims.size()) +
			" rims of the cut (" + std::to_string(noOpen) + " with no open cell near); depth there mean " +
			std::to_string(withDepth > 0 ? (int)(depthSum / (double)withDepth + 0.5) : 0) + " mm; change over 25 cm: " + spread(steps) + " mm; over 1 m: " + spread(metres) +
			" mm, the most at " + std::to_string((int)worstX) + " " + std::to_string((int)worstZ));
	}

	// THE EDGE DISTANCE v ON THE CUT'S MESH, MEASURED (asked: is v right near the rims? the edge's fade and the shoulder both read it). v is each
	// corner's distance to the nearest rim or cover edge (mm), and the card interpolates it straight across each triangle. A true distance rises by at
	// most 1 mm a mm, about 1 when going straight away from the rim. Where a corner's v is too small for where it lies (in the wrong units, or measured to
	// a rim it isn't near), or a triangle has every corner near rims while its middle is far from any, the interpolated v climbs too slowly from 0 and a
	// 2 cm fade spreads over tens of cm. Once, when the mesh goes onto the card: along every triangle edge that leaves a corner at v under 1 mm, how fast v
	// rises (the mean, and how many rise under a quarter of a mm a mm over more than 5 cm); the triangles with every corner under 20 mm and more than
	// 10 cm2 (their whole face fades); and the 12 slowest such edges, with their place and both v
	void TellTornSeams(FloodSnow::SnowMesh const &mesh);   // below

	void TellEdgeDistances(FloodSnow::SnowMesh const &mesh)
	{
		struct Slow
		{
			float rate, length, ax, az, va, bx, bz, vb;
		};

		struct Faded
		{
			float area, x, z, vMost;
		};

		std::vector<Slow> slow;
		std::vector<Faded> faded;
		long long edges = 0, slowEdges = 0, wholeFade = 0, triangles = 0;
		double rateSum = 0.0;
		float vMost = 0.0f;

		for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
		{
			uint32_t const ids[3] = { mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2] };

			if (ids[0] >= mesh.corners.size() || ids[1] >= mesh.corners.size() || ids[2] >= mesh.corners.size())
			{
				continue;
			}

			triangles++;
			FloodSnowCorner const *const c[3] = { &mesh.corners[ids[0]], &mesh.corners[ids[1]], &mesh.corners[ids[2]] };
			float const area = 0.5f * fabsf((c[1]->x - c[0]->x) * (c[2]->z - c[0]->z) - (c[2]->x - c[0]->x) * (c[1]->z - c[0]->z));
			// (v as the shaders read it: a corner of the fine cut carries 4096 more, kFineFlag)
			float v[3];

			for (int k = 0; k < 3; k++)
			{
				v[k] = c[k]->v - (c[k]->v >= 2048.0f ? 4096.0f : 0.0f);
				vMost = fmaxf(vMost, v[k]);
			}

			if (v[0] < 20.0f && v[1] < 20.0f && v[2] < 20.0f && area > 1000.0f)
			{
				wholeFade++;
				faded.push_back({ area, (c[0]->x + c[1]->x + c[2]->x) / 3.0f, (c[0]->z + c[1]->z + c[2]->z) / 3.0f, fmaxf(v[0], fmaxf(v[1], v[2])) });
			}

			for (int k = 0; k < 3; k++)
			{
				for (int other = 0; other < 3; other++)
				{
					if (other == k || v[k] >= 1.0f)
					{
						continue;
					}

					float const dx = c[other]->x - c[k]->x, dz = c[other]->z - c[k]->z, length = sqrtf(dx * dx + dz * dz);

					if (length < 1.0f)
					{
						continue;
					}

					float const rate = (v[other] - v[k]) / length;
					edges++;
					rateSum += rate;

					if (rate < 0.25f && length > 50.0f)
					{
						slowEdges++;
						slow.push_back({ rate, length, c[k]->x, c[k]->z, v[k], c[other]->x, c[other]->z, v[other] });
					}
				}
			}
		}

		LogString("AvPx snow edge distance (v) on the cut's mesh: " + std::to_string(triangles) + " triangles, v up to " + std::to_string((int)vMost) + " mm; " +
			std::to_string(edges) + " edges leave a corner at v under 1 mm, v rising " + std::to_string(edges > 0 ? rateSum / (double)edges : 0.0) +
			" mm a mm on average; " + std::to_string(slowEdges) + " of them rise under 0.25 over more than 5 cm; " + std::to_string(wholeFade) +
			" triangles over 10 cm2 have every corner under 20 mm (their whole face fades)");

		// the slowest, longest first
		std::sort(slow.begin(), slow.end(), [](Slow const &a, Slow const &b) { return a.rate * 1000.0f - a.length < b.rate * 1000.0f - b.length; });

		for (size_t k = 0; k < slow.size() && k < 12; k++)
		{
			Slow const &s = slow[k];
			LogString("AvPx snow edge distance: slow edge from " + std::to_string((int)s.ax) + " " + std::to_string((int)s.az) + " (v " + std::to_string((int)s.va) + ") to " +
				std::to_string((int)s.bx) + " " + std::to_string((int)s.bz) + " (v " + std::to_string((int)s.vb) + "), " + std::to_string((int)s.length) + " mm long, rising " +
				std::to_string(s.rate) + " mm a mm");
		}

		// the 12 largest wholly faded triangles, each with the TRUE distance from its middle to the nearest rim or cover edge of the cut (any floor's: a check,
		// not the builder's own rule). A middle far from every one, with every corner's v under 20 mm, is a v that is wrong
		std::sort(faded.begin(), faded.end(), [](Faded const &a, Faded const &b) { return a.area > b.area; });

		for (size_t k = 0; k < faded.size() && k < 12; k++)
		{
			Faded const &f = faded[k];
			float nearest = 1e30f;

			for (FloodSnow::SnowRimSeg const &r : AvPxSnowCutRims)
			{
				nearest = fminf(nearest, FloodSnow::DistanceToSegment(f.x, f.z, r.ax, r.az, r.bx, r.bz));
			}

			LogString("AvPx snow edge distance: wholly faded triangle at " + std::to_string((int)f.x) + " " + std::to_string((int)f.z) + ", " + std::to_string((int)(f.area / 100.0f)) +
				" cm2, its corners' v at most " + std::to_string((int)f.vMost) + " mm, its middle " + (nearest < 1e29f ? std::to_string((int)nearest) + " mm" : std::string("far")) +
				" from the nearest rim or cover edge");
		}

		// THE PROBE (-dev -rendersnowprobe=x,z): the mesh's OUTLINE near a place, where the snow's sheet ends. An outline edge whose corners carry a v
		// well over 0 ends at the snow's full height: a hanging edge, its underside seen from below, unless a wall rises there and hides it. Each edge
		// within 6 m of the place: its two ends (x, y of the floor, z) and their v
		if (AvPxSnowProbe().set)
		{
			float const px = AvPxSnowProbe().x, pz = AvPxSnowProbe().z;
			std::unordered_map<uint64_t, int> uses;
			uses.reserve(mesh.indices.size());

			for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
			{
				for (int e = 0; e < 3; e++)
				{
					uint32_t const a = mesh.indices[t + (size_t)e], b = mesh.indices[t + (size_t)((e + 1) % 3)];
					uses[((uint64_t)(a < b ? a : b) << 32) | (uint64_t)(a < b ? b : a)]++;
				}
			}

			int told = 0, outline = 0, hanging = 0;

			for (auto const &u : uses)
			{
				uint32_t const a = (uint32_t)(u.first >> 32), b = (uint32_t)(u.first & 0xFFFFFFFFu);

				if (u.second != 1 || a >= mesh.corners.size() || b >= mesh.corners.size())
				{
					continue;
				}

				FloodSnowCorner const &ca = mesh.corners[a], &cb = mesh.corners[b];
				float const va = ca.v - (ca.v >= 2048.0f ? 4096.0f : 0.0f), vb = cb.v - (cb.v >= 2048.0f ? 4096.0f : 0.0f);
				float const mx = 0.5f * (ca.x + cb.x) - px, mz = 0.5f * (ca.z + cb.z) - pz;

				if (mx * mx + mz * mz > 6000.0f * 6000.0f)
				{
					continue;
				}

				outline++;
				hanging += (va > 100.0f && vb > 100.0f) ? 1 : 0;

				if (told < 40)
				{
					LogString("AvPx snow probe: outline edge " + std::to_string((int)ca.x) + " " + std::to_string((int)ca.y) + " " + std::to_string((int)ca.z) + " (v " +
						std::to_string((int)va) + ") to " + std::to_string((int)cb.x) + " " + std::to_string((int)cb.y) + " " + std::to_string((int)cb.z) + " (v " +
						std::to_string((int)vb) + ")");
					told++;
				}
			}

			LogString("AvPx snow probe at " + std::to_string((int)px) + " " + std::to_string((int)pz) + ": " + std::to_string(outline) + " outline edges within 6 m, " +
				std::to_string(hanging) + " of them with both ends' v over 100 mm (the sheet ends lifted there, unless a wall rises), " + std::to_string(told) + " listed");
		}

		TellTornSeams(mesh);
	}

	// THE TORN SEAMS, MEASURED (the aim: no torn seam anywhere; the slivers read as cracks). Two corners at the same place seen from
	// above (within 1 mm) and of the same ground (within 12 cm in height), but not the same corner, are a seam: two pieces (of two floors, or of one floor
	// not welded there) meeting. The snow over each is lifted by that corner's own numbers, so where they differ the sheet tears open there and its far
	// side shows. The lift's own numbers per corner are its floor's height (y), the slope's hold (u) and the shoulder (v); the depth and the spots are the
	// same at the same place. Once, at load: how many such pairs there are, how many differ in y (over 2 mm: a step left open), in the shoulder (over a
	// hundredth of the full height) and in the hold (over a hundredth), and the 20 worst (within 6 m of the probe's place when it is set), each with both
	// corners' y, v and u
	void TellTornSeams(FloodSnow::SnowMesh const &mesh)
	{
		// the mesh's own edges, so a pair the mesh joins (a skirt down a step) is no tear
		std::unordered_set<uint64_t> joined;
		joined.reserve(mesh.indices.size());

		for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
		{
			for (int e = 0; e < 3; e++)
			{
				uint32_t const a = mesh.indices[t + (size_t)e], b = mesh.indices[t + (size_t)((e + 1) % 3)];
				joined.insert(((uint64_t)(a < b ? a : b) << 32) | (uint64_t)(a < b ? b : a));
			}
		}

		auto const shoulderOf = [](float v) -> float
		{
			float const t = v / 360.0f < 0.0f ? 0.0f : (v / 360.0f > 1.0f ? 1.0f : v / 360.0f);
			return sqrtf(fmaxf(0.0f, 1.0f - (1.0f - t) * (1.0f - t)));
		};

		std::vector<std::pair<uint64_t, uint32_t>> byPlace;
		byPlace.reserve(mesh.corners.size());

		for (uint32_t i = 0; i < (uint32_t)mesh.corners.size(); i++)
		{
			int32_t const qx = (int32_t)lroundf(mesh.corners[i].x), qz = (int32_t)lroundf(mesh.corners[i].z);
			byPlace.push_back({ ((uint64_t)(uint32_t)qx << 32) | (uint64_t)(uint32_t)qz, i });
		}

		std::sort(byPlace.begin(), byPlace.end());

		struct Torn
		{
			float score;
			uint32_t a, b;
		};

		std::vector<Torn> torn;
		long long pairs = 0, steps = 0, shoulders = 0, holds = 0, tearing = 0;
		bool const probing = AvPxSnowProbe().set;
		float const px = AvPxSnowProbe().x, pz = AvPxSnowProbe().z;

		for (size_t start = 0; start < byPlace.size();)
		{
			size_t end = start + 1;

			while (end < byPlace.size() && byPlace[end].first == byPlace[start].first)
			{
				end++;
			}

			for (size_t i = start; i < end && end - start <= 16; i++)
			{
				for (size_t j = i + 1; j < end; j++)
				{
					FloodSnowCorner const &a = mesh.corners[byPlace[i].second], &b = mesh.corners[byPlace[j].second];

					if (fabsf(a.x - b.x) > 1.0f || fabsf(a.z - b.z) > 1.0f || fabsf(a.y - b.y) > 120.0f
					    || joined.count(((uint64_t)(byPlace[i].second < byPlace[j].second ? byPlace[i].second : byPlace[j].second) << 32) |
					                    (uint64_t)(byPlace[i].second < byPlace[j].second ? byPlace[j].second : byPlace[i].second)) != 0)
					{
						continue;
					}

					pairs++;
					float const va = a.v - (a.v >= 2048.0f ? 4096.0f : 0.0f), vb = b.v - (b.v >= 2048.0f ? 4096.0f : 0.0f);
					float const dy = fabsf(a.y - b.y), ds = fabsf(shoulderOf(va) - shoulderOf(vb)), du = fabsf(a.u - b.u);
					steps += dy > 2.0f ? 1 : 0;
					shoulders += ds > 0.01f ? 1 : 0;
					holds += du > 0.01f ? 1 : 0;

					// WHAT TEARS: the lift is the mound times the hold times the shoulder, so two corners lift apart by the difference of hold x shoulder (a share of
					// the full lift) plus their floors' own difference. Both on the outline (v 0: no lift) open nothing but the floors' own step
					float const liftApart = fabsf(a.u * shoulderOf(va) - b.u * shoulderOf(vb));
					tearing += (liftApart > 0.02f || (dy > 5.0f && (va > 1.0f || vb > 1.0f))) ? 1 : 0;

					bool const nearProbe = !probing || ((a.x - px) * (a.x - px) + (a.z - pz) * (a.z - pz) <= 6000.0f * 6000.0f);

					if (nearProbe && (liftApart > 0.02f || (dy > 5.0f && (va > 1.0f || vb > 1.0f))))
					{
						torn.push_back({ liftApart + dy / 1000.0f, byPlace[i].second, byPlace[j].second });
					}
				}
			}

			start = end;
		}

		LogString("AvPx snow torn seams: " + std::to_string(pairs) + " pairs of corners at one place (1 mm) on the same ground (12 cm) but not shared; " +
			std::to_string(steps) + " differ in the floor's height by over 2 mm, " + std::to_string(shoulders) + " in the shoulder by over a hundredth, " +
			std::to_string(holds) + " in the slope's hold by over a hundredth (a crack only where they lift apart); " + std::to_string(tearing) +
			" TEAR when lifted (hold x shoulder apart by over 2% of the full lift, or the floors over 5 mm apart off the outline), the worst listed below");

		std::sort(torn.begin(), torn.end(), [](Torn const &l, Torn const &r) { return l.score > r.score; });

		for (size_t k = 0; k < torn.size() && k < 20; k++)
		{
			FloodSnowCorner const &a = mesh.corners[torn[k].a], &b = mesh.corners[torn[k].b];
			LogString("AvPx snow torn seam at " + std::to_string((int)a.x) + " " + std::to_string((int)a.z) + ": y " + std::to_string((int)a.y) + " / " + std::to_string((int)b.y) +
				", v " + std::to_string((int)(a.v - (a.v >= 2048.0f ? 4096.0f : 0.0f))) + " / " + std::to_string((int)(b.v - (b.v >= 2048.0f ? 4096.0f : 0.0f))) +
				", hold " + std::to_string(a.u) + " / " + std::to_string(b.u) + ", apart " + std::to_string(torn[k].score));
		}
	}

	// ONE RANGE of an indexed layer: indexCount indices from firstIndex (the water's later sheets share one layer, a range each). Nothing is drawn for a layer that is not indexed or a range outside it
	void DrawRange(LPDIRECT3DDEVICE9 device, LayerBuffer const &b, unsigned firstIndex, unsigned indexCount)
	{
		if (!b.buffer || b.used < 3 || !b.indices || indexCount < 3 || indexCount % 3 != 0 || firstIndex > b.indexUsed || indexCount > b.indexUsed - firstIndex)
		{
			return;
		}

		if (SUCCEEDED(device->SetStreamSource(0, b.buffer, 0, sizeof(FloodSnowCorner))) && SUCCEEDED(device->SetIndices(b.indices)))
		{
			device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, b.used, firstIndex, indexCount / 3);
			cornersDrawn += indexCount;
		}
	}

	long long TrianglesOf(LayerBuffer const &b)
	{
		return !b.buffer || b.used < 3 ? 0 : (b.indices && b.indexUsed >= 3 ? (long long)(b.indexUsed / 3) : (long long)(b.used / 3));
	}

	void Draw(LPDIRECT3DDEVICE9 device, LayerBuffer const &b)
	{
		if (!b.buffer || b.used < 3)
		{
			return;
		}

		if (b.indices && b.indexUsed >= 3)
		{
			// the indexed ground: every one of its draws goes this way (the snow's, the flood's and the flood's mask)
			if (SUCCEEDED(device->SetStreamSource(0, b.buffer, 0, sizeof(FloodSnowCorner))) && SUCCEEDED(device->SetIndices(b.indices)))
			{
				device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, b.used, 0, b.indexUsed / 3);
				cornersDrawn += b.indexUsed;
			}

			return;
		}

		if (SUCCEEDED(device->SetStreamSource(0, b.buffer, 0, sizeof(FloodSnowCorner))))
		{
			device->DrawPrimitive(D3DPT_TRIANGLELIST, 0, b.used / 3);
			cornersDrawn += b.used;
		}
	}
}

// ---- THE BALLS (avpx_snow_balls.h; asked for as "several smaller balls that would grow but instead of showing little balls we join them in the pixel shader and show one smooth
// bubbling edge as they build up and drop", in 3D) ----
//
// The build-up's ball step (avpx_weather_buildup.cpp) gives the balls along the edges. Each stretch of up to 16 balls is drawn as a box of four balls at a time (the
// pixel shader walks 12 steps through a box, so a box is kept near a metre long), with two balls of each side added so the fields join across boxes.
// floodSnowBalls.psh joins the balls' fields and lights the surface with the ground snow's light, and writes the depth. (The snow falling off a lip is the
// dusty stream, drawn after the balls, DrawStream below: no ball falls.)
// CAPS (a level is hostile input): the nearest 256 stretches of at most kAvPxSnowBallsPerStretch balls, a box at most 3 m a side, at most
// 24 balls a box; what is past a cap is left out and counted in the log.
namespace
{
	const bool kDrawBalls = true;            // the snow's balls are drawn
	const float kBallsFarthest = 40000.0f;   // mm: a stretch farther than this from the eye is not drawn
	const int kBoxGroup = 12;                // the balls of a box that set it, along a stretch: a box is about a metre when the lip has 12 balls a metre (a box holds 24 balls at most)
	const int kBoxContext = 4;               // and the balls on each side of them that only join the fields (kBoxGroup + two of these must fit the box's 24)
	const int kMostBallBoxes = 1472;         // the most boxes drawn in a frame (it was 512 with 4 balls a metre; the lip's balls are denser now): the stretches had 1536 less 64 kept for the falling clumps, and they keep those 1472 now the clumps are gone, so the edge draws as it did
	const size_t kMostDrawnStretches = 512;  // the most stretches drawn in a frame: the nearest of the level's (kAvPxSnowMostStretches)
	const float kMostBoxSide = 3000.0f;      // mm: a box larger than this on a side is left out

	struct BallBox
	{
		float low[3], high[3];
		int count;
		float balls[24][4];   // each: its drawn centre x, y, z and its radius
	};

	// Adds ball (centre x, y, z, radius r) to a box under construction (its extent grows by 1.3 radii: where the joined surface can lie, and a margin)
	// A ball with no radius yet is put in too (radius 0): it breaks the chain of neighbours, so no rope runs across a place with no snow
	void BallBoxAdd(BallBox *box, float x, float y, float z, float r, bool inExtent)
	{
		if (box->count >= 24)
		{
			return;
		}

		r = r > 0.0f ? r : 0.0f;

		box->balls[box->count][0] = x;
		box->balls[box->count][1] = y;
		box->balls[box->count][2] = z;
		box->balls[box->count][3] = r;
		box->count++;

		if (inExtent && r > 0.0f)
		{
			const float c[3] = { x, y, z };

			for (int a = 0; a < 3; a++)
			{
				box->low[a] = fminf(box->low[a], c[a] - 1.3f * r - 20.0f);
				box->high[a] = fmaxf(box->high[a], c[a] + 1.3f * r + 20.0f);
			}
		}
	}

	// A ball's radius is varied by a fifth either way from a hash of its place (to a decimetre), so the lip is uneven and the same on every run
	float BallVariety(float x, float z)
	{
		float const seed = sinf((float)(int)(x * 0.01f) * 12.9898f + (float)(int)(z * 0.01f) * 78.233f) * 43758.5453f;

		return 0.8f + 0.4f * (seed - floorf(seed));
	}

	bool BallBoxFits(const BallBox &box)
	{
		for (int a = 0; a < 3; a++)
		{
			if (!(box.high[a] - box.low[a] > 0.0f) || box.high[a] - box.low[a] > kMostBoxSide)
			{
				return false;
			}
		}

		return true;
	}

	BallBox BallBoxNew()
	{
		BallBox box = {};

		for (int a = 0; a < 3; a++)
		{
			box.low[a] = 1e30f;
			box.high[a] = -1e30f;
		}

		return box;
	}
}

static void DrawSnowBalls(LPDIRECT3DDEVICE9 device, FloodSnowSource const &source, D3DXMATRIX const &down, float const *clock, float const *eye)
{
	if (!kDrawBalls || !AvPxSnowBallsDrawn() || !source.snow || d3d.ballsEffect == kNullEffectID)
	{
		return;
	}

	// the map the snow lies on (one map for the level now): its picture and where it lies
	ModuleBuffers const *picture = nullptr;
	FloodSnowModuleView const *view = nullptr;

	for (auto const &m : modules)
	{
		if (m.second.map && m.first >= 0 && m.first < source.count && source.modules[m.first].cellsX >= 1 && source.modules[m.first].cellsZ >= 1)
		{
			picture = &m.second;
			view = &source.modules[m.first];
			break;
		}
	}

	if (!picture || !view)
	{
		return;
	}

	std::vector<BallBox> boxes;
	int leftOut = 0;
	// WHY SOMETHING IS NOT DRAWN, counted (the log says them): a stretch whose list does not fit, one past the 40 m, one past the nearest 256, a box with no ball grown yet, a box too large
	int notFit = 0, farAway = 0, pastNearest = 0, noBallGrown = 0, tooLarge = 0, ballsGrown = 0, ballsInBoxes = 0, mostInABox = 0;
	float nearestDistance = 1e30f;

	for (AvPxSnowBall const &ball : AvPxSnowBalls)
	{
		ballsGrown += ball.radius > 0.0f ? 1 : 0;
	}

	// THE NEAREST STRETCHES: the level has up to kAvPxSnowMostStretches; the ones within kBallsFarthest of the eye are put in order of distance and the first
	// kMostDrawnStretches drawn (the rest are not counted as left out: they are only far)
	std::vector<std::pair<float, size_t>> near2;
	size_t const stretches = AvPxSnowStretches.size() < (size_t)kAvPxSnowMostStretches ? AvPxSnowStretches.size() : (size_t)kAvPxSnowMostStretches;

	for (size_t s = 0; s < stretches; s++)
	{
		AvPxSnowStretch const &stretch = AvPxSnowStretches[s];
		int const count = stretch.count < kAvPxSnowBallsPerStretch ? stretch.count : kAvPxSnowBallsPerStretch;

		if (stretch.firstBall < 0 || count < 1 || (size_t)stretch.firstBall + (size_t)count > AvPxSnowBalls.size())
		{
			leftOut++;
			notFit++;
			continue;
		}

		float const dx = 0.5f * (stretch.x0 + stretch.x1) - eye[0], dy = 0.5f * (stretch.y0 + stretch.y1) - eye[1], dz = 0.5f * (stretch.z0 + stretch.z1) - eye[2];
		float const distance2 = dx * dx + dy * dy + dz * dz;

		nearestDistance = distance2 < nearestDistance ? distance2 : nearestDistance;

		if (distance2 <= kBallsFarthest * kBallsFarthest)
		{
			near2.push_back(std::make_pair(distance2, s));
		}
		else
		{
			farAway++;
		}
	}

	std::sort(near2.begin(), near2.end());

	if (near2.size() > kMostDrawnStretches)
	{
		leftOut += (int)(near2.size() - kMostDrawnStretches);
		pastNearest = (int)(near2.size() - kMostDrawnStretches);
		near2.resize(kMostDrawnStretches);
	}

	for (auto const &nearest : near2)
	{
		if (boxes.size() >= (size_t)kMostBallBoxes)
		{
			break;
		}

		AvPxSnowStretch const &stretch = AvPxSnowStretches[nearest.second];
		int const count = stretch.count < kAvPxSnowBallsPerStretch ? stretch.count : kAvPxSnowBallsPerStretch;

		for (int g0 = 0; g0 < count && boxes.size() < (size_t)kMostBallBoxes; g0 += kBoxGroup)
		{
			int const g1 = g0 + kBoxGroup < count ? g0 + kBoxGroup : count;
			BallBox box = BallBoxNew();

			// the group's balls, which set the box, and kBoxContext on each side, which only join the fields
			for (int b = (g0 - kBoxContext > 0 ? g0 - kBoxContext : 0); b < (g1 + kBoxContext < count ? g1 + kBoxContext : count); b++)
			{
				AvPxSnowBall const &ball = AvPxSnowBalls[(size_t)stretch.firstBall + (size_t)b];

				// The list gives the ball's centre on the rim, at the floor. It is drawn SUNK INTO THE WEDGE the lying snow makes at the rim (thickness 0 at the rim, its full height
				// 36 cm in), so the lip grows out of the snow and not on it: its centre half a radius over the floor (y grows down) and 0.55 of its radius in from the rim, less 0.4 of
				// the lean the list gives (an overhang only where the lean is large), and its radius varied by a hash of its place (a fifth each way), so the lip is not even and is the
				// same on every run (the ball's place, to a decimetre, seeds it)
				float const variety = BallVariety(ball.x, ball.z);

				float const drawnRadius = ball.radius * variety;
				float const out = ball.lean * 0.4f - 0.55f * drawnRadius;

				// every ball of the box sets its extent, the two on each side that only join the fields too: with the group's four alone, a box ended about a ball's radius past its last
				// ball and the next began a radius before its first, leaving a gap of the rope (a dark ring) between boxes when the balls are 25 cm apart
				BallBoxAdd(&box, ball.x + ball.outX * out, ball.y - 0.5f * drawnRadius, ball.z + ball.outZ * out, drawnRadius, true);
			}

			if (box.count < 1 || !BallBoxFits(box))
			{
				leftOut += box.count < 1 ? 0 : 1;
				noBallGrown += box.count < 1 ? 1 : 0;
				tooLarge += box.count < 1 ? 0 : 1;
				continue;
			}

			ballsInBoxes += box.count;
			mostInABox = box.count > mostInABox ? box.count : mostInABox;
			boxes.push_back(box);
		}
	}

	static unsigned told = 0;

	if (told++ % 300u == 0u)
	{
		LogString("AvPx snow balls: " + std::to_string(AvPxSnowBalls.size()) + " balls (" + std::to_string(ballsGrown) + " grown) in " + std::to_string(AvPxSnowStretches.size()) + " stretches; drawn in " +
		          std::to_string(boxes.size()) + " boxes; " + std::to_string(leftOut) + " left out: " + std::to_string(notFit) +
		          " lists that did not fit, " + std::to_string(ballsInBoxes) + " balls in the stretches' boxes (at most " + std::to_string(mostInABox) + " in one, of 24; the box cap is " + std::to_string(kMostBallBoxes) + "), " + std::to_string(pastNearest) + " past the nearest " + std::to_string(kMostDrawnStretches) + ", " + std::to_string(tooLarge) + " boxes over 3 m; also " +
		          std::to_string(farAway) + " stretches over 40 m away and " + std::to_string(noBallGrown) + " boxes with no ball grown yet; the nearest stretch is " +
		          std::to_string((int)sqrtf(nearestDistance)) + " mm from the eye");

		if (!AvPxSnowStretches.empty())
		{
			AvPxSnowStretch const &first = AvPxSnowStretches[0];
			LogString("AvPx snow balls: the first stretch: balls " + std::to_string(first.firstBall) + " x " + std::to_string(first.count) + ", box " + std::to_string((int)first.x0) + " " +
			          std::to_string((int)first.y0) + " " + std::to_string((int)first.z0) + " to " + std::to_string((int)first.x1) + " " + std::to_string((int)first.y1) + " " +
			          std::to_string((int)first.z1) + "; its first ball at " + (AvPxSnowBalls.empty() ? std::string("none") : std::to_string((int)AvPxSnowBalls[0].x) + " " +
			          std::to_string((int)AvPxSnowBalls[0].y) + " " + std::to_string((int)AvPxSnowBalls[0].z) + " radius " + std::to_string((int)AvPxSnowBalls[0].radius)) + "; the eye is at " +
			          std::to_string((int)eye[0]) + " " + std::to_string((int)eye[1]) + " " + std::to_string((int)eye[2]));
		}
	}

	if (boxes.empty())
	{
		return;
	}

	// THE STATE: opaque, writing depth (the pixel shader gives it), both faces of the box (a ray may start inside it), no stencil; all put back after
	DWORD stencilWas = FALSE, cullWas = D3DCULL_NONE, samplerWas[5] = { 0, 0, 0, 0, 0 };
	DWORD const samplerWhich[5] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV };
	DWORD const samplerWanted[5] = { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP };

	device->GetRenderState(D3DRS_STENCILENABLE, &stencilWas);
	device->GetRenderState(D3DRS_CULLMODE, &cullWas);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	ChangeTranslucencyMode(TRANSLUCENCY_OFF);
	ChangeZWriteEnable(ZWRITE_ENABLED);

	for (int k = 0; k < 5; k++)
	{
		device->GetSamplerState(0, (D3DSAMPLERSTATETYPE)samplerWhich[k], &samplerWas[k]);
		device->SetSamplerState(0, (D3DSAMPLERSTATETYPE)samplerWhich[k], samplerWanted[k]);
	}

	d3d.effectSystem->SetActive(d3d.ballsEffect);
	device->SetVertexShaderConstantF(0, ViewMatrix, 3);
	device->SetVertexShaderConstantF(3, (const float *)&down, 4);
	device->SetPixelShaderConstantF(0, clock, 1);
	device->SetPixelShaderConstantF(1, eye, 1);
	device->SetPixelShaderConstantF(6, ViewMatrix, 3);
	device->SetPixelShaderConstantF(9, (const float *)&down, 4);

	float const mapPlace[4] = { (float)view->originX, (float)view->originZ, 1.0f / ((float)view->cellsX * (float)view->cellSize), 1.0f / ((float)view->cellsZ * (float)view->cellSize) };
	float const mapSize[4] = { (float)view->cellsX, (float)view->cellsZ, 1.0f / (float)view->cellsX, 1.0f / (float)view->cellsZ };
	float const tint[4] = { (AvPxSnowTint_On() || AvPxSnowAlphaTest_On()) ? 1.0f : 0.0f, AvPxSnowAlphaTest_On() ? 0.0f : 1.0f, AvPxSnowAlphaTest_On() ? 0.0f : 0.1f, AvPxSnowAlphaTest_On() ? 1.0f : 0.9f };   // magenta, as the cornice had
	device->SetPixelShaderConstantF(4, mapPlace, 1);
	device->SetPixelShaderConstantF(5, mapSize, 1);
	device->SetPixelShaderConstantF(30, tint, 1);
	device->SetTexture(0, picture->map);

	for (BallBox const &box : boxes)
	{
		float const low[4] = { box.low[0], box.low[1], box.low[2], (float)box.count };
		float const high[4] = { box.high[0], box.high[1], box.high[2], 0.0f };
		float balls[24][4] = {};

		memcpy(balls, box.balls, sizeof(float) * 4 * (size_t)box.count);
		device->SetPixelShaderConstantF(2, low, 1);
		device->SetPixelShaderConstantF(3, high, 1);
		device->SetPixelShaderConstantF(32, &balls[0][0], 24);

		// the box: eight corners, twelve triangles (made here, a frame at a time: a few boxes)
		FloodSnowCorner corners[8] = {};

		for (int c = 0; c < 8; c++)
		{
			corners[c].x = (c & 1) ? box.high[0] : box.low[0];
			corners[c].y = (c & 2) ? box.high[1] : box.low[1];
			corners[c].z = (c & 4) ? box.high[2] : box.low[2];
		}

		static const int faces[36] = { 0, 1, 3, 0, 3, 2,  4, 6, 7, 4, 7, 5,  0, 2, 6, 0, 6, 4,  1, 5, 7, 1, 7, 3,  0, 4, 5, 0, 5, 1,  2, 3, 7, 2, 7, 6 };
		FloodSnowCorner triangles[36];

		for (int c = 0; c < 36; c++)
		{
			triangles[c] = corners[faces[c]];
		}

		device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 12, triangles, sizeof(FloodSnowCorner));
	}

	device->SetTexture(0, NULL);   // the game's own record of stage 0 is NO_TEXTURE, so it matches again

	for (int k = 0; k < 5; k++)
	{
		device->SetSamplerState(0, (D3DSAMPLERSTATETYPE)samplerWhich[k], samplerWas[k]);
	}

	device->SetRenderState(D3DRS_STENCILENABLE, stencilWas);
	device->SetRenderState(D3DRS_CULLMODE, cullWas);
	ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
}

// EACH SIDE-SNOW FACE'S FOOT, KEPT OR ENDED: the cut's own answer, so the side snow's drift and the ground meet by one rule. The cut keeps the ground's
// snow at its full height against a wall's foot where it found a wall foot (snow_area.h AvPxSnowCutOutline, kind kAvPxOutlineWallFoot) at least
// FloodSnow::kWallHidesSnowFrom tall and the wall feet are kept (snow_cover.h AvPxSnowWallFoot_Keep): the very test flood_snow_view.h SetOutlineDistances
// applies to the ground's corners. A face standing on such a stretch gets 1 (its drift climbs from the ground's top, floodSnowWall.psh); every other face
// 0 (the ground's snow comes down to its floor at its foot, so no drift climbs it). A face stands on a stretch when the middle of its run along the ground
// lies within kFaceOnFoot of it, flat, and the stretch's floor lies between the face's top and a little under its lowest corner. kept: one for each wall,
// left empty when nothing can be kept (no cut, the feet ended, no wall list)
static void WallFeetKept(FloodSnowSource const *source, std::vector<unsigned char> *kept)
{
	kept->clear();

	if (!source->walls || source->wallCount < 1 || source->wallCount > kFloodSnowMostWalls || !AvPxSnowWallFoot_Keep() || AvPxSnowCutOutline.empty())
	{
		return;
	}

	kept->assign((size_t)source->wallCount, 0);
	float const kFaceOnFoot = 20.0f;    // mm (ours, 2026-12-22): a wall's polygon stands on its floor's end within a few mm; 2 cm takes the slack
	float const kUnderFoot = 50.0f;     // mm (ours): a floor's end this far under the face's lowest corner still holds it (a wall reaching a little below)
	float const kSquare = 1000.0f;      // mm: the squares the kept stretches are listed by
	float const kFarthest = 1.0e9f;     // mm: no level reaches this far (a place past it is skipped)
	auto const keyOf = [](int cx, int cz) -> uint64_t { return ((uint64_t)(uint32_t)cx << 32) | (uint64_t)(uint32_t)cz; };
	std::unordered_map<uint64_t, std::vector<size_t> > keptBy;

	for (size_t k = 0; k < AvPxSnowCutOutline.size(); k++)
	{
		AvPxSnowOutlineSeg const &s = AvPxSnowCutOutline[k];

		// (a place out past a billion mm is no level's: skipped before it is turned into a square's number, which it would overflow)
		if (s.kind != kAvPxOutlineWallFoot || IsNaN(s.wallHeight) || !(s.wallHeight >= FloodSnow::kWallHidesSnowFrom) || !IsRealNumber(s.ax) || !(std::fabs(s.ax) < kFarthest) || !IsRealNumber(s.az) || !(std::fabs(s.az) < kFarthest) ||
		    !IsRealNumber(s.bx) || !(std::fabs(s.bx) < kFarthest) || !IsRealNumber(s.bz) || !(std::fabs(s.bz) < kFarthest))
		{
			continue;
		}

		int const cx0 = (int)floorf((std::min(s.ax, s.bx) - kFaceOnFoot) / kSquare), cx1 = (int)floorf((std::max(s.ax, s.bx) + kFaceOnFoot) / kSquare);
		int const cz0 = (int)floorf((std::min(s.az, s.bz) - kFaceOnFoot) / kSquare), cz1 = (int)floorf((std::max(s.az, s.bz) + kFaceOnFoot) / kSquare);

		// a stretch over 4 km across is no wall's foot (the level's own numbers are hostile input: a bound, as SetOutlineDistances has)
		for (int cz = cz0; cz <= cz1 && (cz1 - cz0) < 4096 && (cx1 - cx0) < 4096; cz++)
		{
			for (int cx = cx0; cx <= cx1; cx++)
			{
				keptBy[keyOf(cx, cz)].push_back(k);
			}
		}
	}

	for (int w = 0; w < source->wallCount; w++)
	{
		FloodSnowWallView const &wall = source->walls[w];

		if (wall.corners < 3 || wall.corners > kFloodSnowMostCorners)
		{
			continue;
		}

		// the face's run along the ground: its corners lie on one line, flat (it is upright), so the middle of the two farthest along it; its top and its
		// lowest corner (y grows down)
		float const alongX = -(float)wall.outZ, alongZ = (float)wall.outX;
		int lowest = 0, highest = 0;
		float topY = (float)wall.y[0], footY = (float)wall.y[0];

		for (int i = 1; i < wall.corners; i++)
		{
			float const at = (float)wall.x[i] * alongX + (float)wall.z[i] * alongZ;

			if (at < (float)wall.x[lowest] * alongX + (float)wall.z[lowest] * alongZ)
			{
				lowest = i;
			}

			if (at > (float)wall.x[highest] * alongX + (float)wall.z[highest] * alongZ)
			{
				highest = i;
			}

			topY = std::min(topY, (float)wall.y[i]);
			footY = std::max(footY, (float)wall.y[i]);
		}

		float const mx = 0.5f * ((float)wall.x[lowest] + (float)wall.x[highest]), mz = 0.5f * ((float)wall.z[lowest] + (float)wall.z[highest]);

		if (!IsRealNumber(mx) || !(std::fabs(mx) < kFarthest) || !IsRealNumber(mz) || !(std::fabs(mz) < kFarthest))
		{
			continue;
		}

		auto const list = keptBy.find(keyOf((int)floorf(mx / kSquare), (int)floorf(mz / kSquare)));

		if (list == keptBy.end())
		{
			continue;
		}

		for (size_t const k : list->second)
		{
			AvPxSnowOutlineSeg const &s = AvPxSnowCutOutline[k];
			float const floorY = 0.5f * (s.ay + s.by);

			if (FloodSnow::DistanceToSegment(mx, mz, s.ax, s.az, s.bx, s.bz) <= kFaceOnFoot && floorY >= topY && floorY <= footY + kUnderFoot)
			{
				(*kept)[(size_t)w] = 1;
				break;
			}
		}
	}
}

// THE LAYERS MADE: everything the flood and the snow draw from that is missing or has changed (the ground, once a map; the light and the map picture; the
// fine open mask; the drapes; the trail picture; the side snow; the strips). Called at the level's start by AvPxFloodSnow_MakeOnCard, so the frames never
// pay for the one-time parts, and each frame by AvPxFloodSnow_DrawOnCard, which then finds them made. countUpdate: whether the time it took counts as one of
// the snow's updates in the log (a frame) or not (the level's start, which has its own line). It gives whether the trail picture (the footprints) is ready to draw
static bool MakeLayers(LPDIRECT3DDEVICE9 device, FloodSnowSource const *source, bool countUpdate)
{
	if (buffersDevice && buffersDevice != device)
	{
		ReleaseAll();
	}

	buffersDevice = device;

	// the corners of what changed
	std::vector<FloodSnowCorner> made;
	bool failed = false;

	// the floors' sum, so a cell list made for one level is never taken for another's with the same map size and as many floors (SnowCellFloors)
	unsigned const floorsSum = source->floorCount >= 0 && source->floorCount <= kFloodSnowMostFloors ? FloodSnow::FloorsSum(source->floors, source->floorCount) : 0u;

	for (int i = 0; i < source->count; i++)
	{
		FloodSnowModuleView const &m = source->modules[i];

		if (!FloodSnow::ModuleIsSound(m))
		{
			continue;
		}

		ModuleBuffers &mb = modules[i];

		// (the flood is no layer of its own any more: it is drawn on the snow's ground, from the water in the map's picture, below)

		if ((source->snow && m.snow) || (source->flood && m.water))   // the flood draws on the same ground with the same picture (its water in alpha)
		{
			// THE SNOW (flood_snow_view.h says how): the ground it lies on is made ONCE per map (the floors in the open cells and the band beside them, cut
			// to the cells, grown 5 cm); what changes as it builds is only the map's picture on the card, written again when the map's version moves or
			// the light was read again. Every pixel then reads that picture bilinearly, so the snow's edges are smooth and nothing is remade per frame.
			auto const started = std::chrono::steady_clock::now();
			bool worked = false;
			FloodSnow::SnowCellFloors &cf = mb.cellFloors;

			if (!cf.made || cf.cellsX != m.cellsX || cf.cellsZ != m.cellsZ || cf.originX != m.originX || cf.originZ != m.originZ || cf.floorCount != source->floorCount)
			{
				FloodSnow::MakeSnowCellFloors(m, source->floors, source->floorCount, &cf);
				FloodSnow::SnowMesh ground;
				FloodSnow::SnowFineStats fineStats;
				auto const groundStarted = std::chrono::steady_clock::now();
				FloodSnow::BuildSnowGround(m, source->floors, source->floorCount, cf, &ground, &fineStats);
				double const groundMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - groundStarted).count();

				LogString("AvPx snow: the ground, indexed: " + std::to_string(ground.corners.size()) + " corners (cap " + std::to_string(FloodSnow::Grid().groundVertices) + "), " +
				          std::to_string(ground.indices.size() / 3) + " triangles (" + std::to_string(ground.indices.size()) + " indices, cap " + std::to_string(FloodSnow::Grid().groundIndices) +
				          "), " + std::to_string(fineStats.weldedAway) + " copies welded away, " + std::to_string(fineStats.droppedPieces) + " pieces not made for the caps, made in " +
				          std::to_string((int)groundMs) + " ms" + (fineStats.weldMismatches ? ", " + std::to_string(fineStats.weldMismatches) + " WELD MISMATCHES (a builder bug)" : std::string())
				          + (fineStats.tJoinTriangles || fineStats.tJoinCapped ? "; the exact way's joins: " + std::to_string(fineStats.tJoinTriangles) + " triangles split for "
				             + std::to_string(fineStats.tJoinCorners) + " corners lying on their edges (no grow), " + std::to_string(fineStats.tJoinCapped) + " left for the caps" : std::string()));

				if (FloodSnow::kFineCut)
				{
					LogString("AvPx snow: the fine cut (" + std::to_string((int)FloodSnow::Grid().cell) + " mm) where the sky's edge runs and near the rims: " + std::to_string(fineStats.cutPieces) + " pieces of ground cut into " +
					          std::to_string(fineStats.madePieces) + ", " + std::to_string(fineStats.smoothPieces) + " left whole (the same open sky all round, no rim near), " +
					          std::to_string(fineStats.refusedPieces) + " left uncut for passing " + std::to_string(FloodSnow::Grid().finePieces) + " pieces" +
					          (fineStats.refusedCorners ? ", the cut's cap (" + std::to_string(FloodSnow::Grid().fineVertices) + " corners or " + std::to_string(FloodSnow::Grid().fineIndices) +
					           " indices) was reached, so the cells after it in the map's order (rows of growing z) kept 1 m pieces" : ""));
				}

				failed = !FillIndexed(device, mb.snow, ground) || failed;
				mb.snow.version = m.version;
				mb.snow.madeAtFrame = framesDrawn;
				worked = true;
			}

			if (mb.light.size() != (size_t)m.cellsX * (size_t)m.cellsZ || framesDrawn - mb.lightMadeAtFrame >= kLightEveryFrames)
			{
				MakeSnowLight(*source, i, &mb.light);
				mb.lightMadeAtFrame = framesDrawn;
				mb.mapLightNew = true;
				worked = true;
			}

			if (mb.mapVersion != m.version || mb.mapLightNew || !mb.map)
			{
				failed = !WriteSnowMap(device, *source, i, mb) || failed;
				worked = true;
			}

			// the fine open mask, once (a map without one, or a card that won't take it, keeps the picture's green for the edge)
			if (!mb.openFineTried)
			{
				mb.openFineTried = true;
				WriteOpenFine(device, m, mb);
				// and the taper beside it (the distance to the nearest covered place), read in its place when the stencil decides the cover (snow_cover.h)
				WriteFinePicture(device, m, m.openTaper, &mb.openTaper, "the taper, so the stencil's snow keeps its full height to its edge");
				worked = true;
			}

			// the drapes over this map's lips (flood_snow_view.h BuildSnowDrapes): a fixed profile, made once, sized on the card from the picture
			if (kDrawDrapes && source->snow && (!mb.drapes.made || mb.drapesMadeForEdges != source->edgeCount))
			{
				made.clear();
				int draped = 0, slopes = 0;
				FloodSnow::BuildSnowDrapes(*source, i, &made, &draped, &slopes);
				LogString("AvPx snow: drapes on " + std::to_string(draped) + " lips of map " + std::to_string(i) + "; " + std::to_string(slopes)
					+ " lips passed as slopes running on (the two floors meet there)");
				failed = !Fill(device, mb.drapes, made) || failed;
				mb.drapesMadeForEdges = source->edgeCount;
				worked = true;
			}

			// how long it took (the ground once, the light, the picture), for the log line below (a frame's only: the level's start has its own line)
			if (worked && countUpdate)
			{
				double const ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
				snowBuildMsMost = ms > snowBuildMsMost ? ms : snowBuildMsMost;
				snowBuildMsSum += ms;
				snowBuilds++;
			}
		}
	}

	// THE FOOTPRINTS: the trail map's picture, written again when its version moves (a card that can't take it draws the snow without prints)
	bool trailReady = false;

	if (source->snow && source->trail)
	{
		trailReady = trailMap && source->trail->version == trailVersion;

		if (!trailReady)
		{
			trailReady = WriteTrailMap(device, *source->trail);
		}
	}

	// THE SKY'S SHADOW VOLUMES (snow_cover.h): onto the card when the stencil decides the cover and their version moved (checked: a whole number of
	// triangles, inside the layers' cap)
	if (AvPxSnowCover_Stencil() && source->snow && source->skyVolumes && source->skyVolumeCorners >= 3 && source->skyVolumeCorners % 3 == 0
		&& source->skyVolumeCorners <= FloodSnow::kMostLayerCorners)
	{
		if (skyVolumesOnCard != source->skyVolumesVersion || !skyVolumeLayer.made)
		{
			std::vector<FloodSnowCorner> const prisms(source->skyVolumes, source->skyVolumes + source->skyVolumeCorners);
			failed = !Fill(device, skyVolumeLayer, prisms) || failed;
			skyVolumesOnCard = source->skyVolumesVersion;
		}
	}

	// THE CUT'S GROUND (snow_cover.h): onto the card, indexed, when the cut decides the cover and its version moved (checked: corners and indices inside
	// the ground's caps, a whole number of triangles; FillIndexed checks every index against the corners again)
	if (AvPxSnowCover_Cut() && source->snow && source->cutGround && source->cutGroundIndices && source->cutGroundCorners >= 3
		&& source->cutGroundCorners <= FloodSnow::Grid().groundVertices && source->cutGroundIndexCount >= 3 && source->cutGroundIndexCount % 3 == 0
		&& source->cutGroundIndexCount <= FloodSnow::Grid().groundIndices)
	{
		if (cutGroundOnCard != source->cutGroundVersion || !cutGroundLayer.made)
		{
			FloodSnow::SnowMesh mesh;
			mesh.corners.assign(source->cutGround, source->cutGround + source->cutGroundCorners);
			mesh.indices.assign(source->cutGroundIndices, source->cutGroundIndices + source->cutGroundIndexCount);
			failed = !FillIndexed(device, cutGroundLayer, mesh) || failed;
			cutGroundOnCard = source->cutGroundVersion;
			groundWinding = FloodSnow::GroundWinding(mesh.corners.data(), mesh.corners.size(), mesh.indices.data(), mesh.indices.size());
			TellEdgeDistances(mesh);
		}

		// THE GROUND UNDER COVER (water), the same way and under the same checks; with none this level the layer is let go
		bool const haveUnder = source->underGround && source->underGroundIndices && source->underGroundCorners >= 3 && source->underGroundCorners <= FloodSnow::Grid().groundVertices
			&& source->underGroundIndexCount >= 3 && source->underGroundIndexCount % 3 == 0 && source->underGroundIndexCount <= FloodSnow::Grid().groundIndices
			&& source->underSheets && source->underSheetCount >= 2;   // (and the later sheets' ranges of it: one layer holds them all, each drawn by its own)

		if (underGroundOnCard != source->cutGroundVersion || (haveUnder && !underGroundLayer.made))
		{
			if (haveUnder)
			{
				FloodSnow::SnowMesh under;
				under.corners.assign(source->underGround, source->underGround + source->underGroundCorners);
				under.indices.assign(source->underGroundIndices, source->underGroundIndices + source->underGroundIndexCount);
				failed = !FillIndexed(device, underGroundLayer, under) || failed;
			}
			else
			{
				Release(underGroundLayer);
			}

			underGroundOnCard = source->cutGroundVersion;
		}
	}
	else
	{
		groundWinding = 0.0f;   // no cut ground on the card (no cut, capped, or a water level, which has none): nothing is culled by it and no wall is turned by it
	}

	// THE ONE WATER SURFACE ON THE CARD, OF ITS OWN: on a water level, when the cut decides the cover. No cut's ground is built for water (avpx_rain_roofs_level.cpp),
	// so this is not inside the cut ground's block: the source hands the surface over whole (a record beside every corner), and its corners go to the card as any
	// ground's, its records to a buffer of their own, as many as the corners, which the draw sets as the second stream. ITS OWN TRIANGLES' WINDING culls the ground
	// pass on a water level, as the cut ground's did: the same builder lays both, so the two turn the same way (the log says it once)
	if (AvPxSnowCover_Cut() && source->snow && AvPxCardWater_On())
	{
		bool const haveSurface = source->waterSurface && source->waterSurfaceIndices && source->waterSurfaceRecords && source->waterSurfaceCorners >= 3
			&& source->waterSurfaceCorners <= FloodSnow::Grid().groundVertices && source->waterSurfaceIndexCount >= 3 && source->waterSurfaceIndexCount % 3 == 0
			&& source->waterSurfaceIndexCount <= FloodSnow::Grid().groundIndices;

		if (waterSurfaceOnCard != source->cutGroundVersion || (haveSurface && (!waterSurfaceLayer.made || !waterSurfaceRecords)))
		{
			bool surfaceMade = false;

			if (haveSurface)
			{
				FloodSnow::SnowMesh surface;
				unsigned const count = (unsigned)source->waterSurfaceCorners;

				surface.corners.assign(source->waterSurface, source->waterSurface + source->waterSurfaceCorners);
				surface.indices.assign(source->waterSurfaceIndices, source->waterSurfaceIndices + source->waterSurfaceIndexCount);
				surfaceMade = FillIndexed(device, waterSurfaceLayer, surface);
				surfaceWinding = surfaceMade ? FloodSnow::GroundWinding(surface.corners.data(), surface.corners.size(), surface.indices.data(), surface.indices.size()) : 0.0f;

				if (surfaceMade && (!waterSurfaceRecords || waterSurfaceRecordsRoom < count))
				{
					if (waterSurfaceRecords)
					{
						waterSurfaceRecords->Release();
						waterSurfaceRecords = nullptr;
					}

					unsigned const room = count + count / 4u + 64u;

					waterSurfaceRecordsRoom = 0;

					if (SUCCEEDED(device->CreateVertexBuffer(room * (UINT)sizeof(FloodSnowWaterCorner), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &waterSurfaceRecords, NULL)))
					{
						waterSurfaceRecordsRoom = room;
					}
					else
					{
						waterSurfaceRecords = nullptr;
					}
				}

				void *into = nullptr;

				if (surfaceMade && waterSurfaceRecords && waterSurfaceRecordsRoom >= count && SUCCEEDED(waterSurfaceRecords->Lock(0, count * (UINT)sizeof(FloodSnowWaterCorner), &into, 0)) && into)
				{
					memcpy(into, source->waterSurfaceRecords, (size_t)count * sizeof(FloodSnowWaterCorner));
					waterSurfaceRecords->Unlock();
				}
				else
				{
					surfaceMade = false;
				}

				failed = !surfaceMade || failed;
			}

			if (!surfaceMade)
			{
				// (none this level, or it could not be made on the card: no water is drawn, and the log says why)
				Release(waterSurfaceLayer);

				if (waterSurfaceRecords)
				{
					waterSurfaceRecords->Release();
					waterSurfaceRecords = nullptr;
				}

				waterSurfaceRecordsRoom = 0;
			}

			waterSurfaceOnCard = source->cutGroundVersion;
		}

		if (waterSurfaceLayer.made && surfaceWinding != 0.0f)
		{
			static float toldWinding = 0.0f;

			groundWinding = surfaceWinding;

			if (toldWinding != surfaceWinding)
			{
				toldWinding = surfaceWinding;
				LogString(std::string("AvPx water surface: its triangles turn ") + (surfaceWinding > 0.0f ? "+1" : "-1") + " seen from above: the ground pass on a water level is culled by them, as by the cut's ground (said when it changes)");
			}
		}
	}

	// THE SIDE SNOW's corners: made once, from the wall list (a new list, a new level: made again), and again when the cut is made anew (each face's foot
	// takes the cut's answer, WallFeetKept)
	if (source->snow && source->walls && source->wallCount > 0 &&
	    (source->walls != wallsBuiltFrom || source->wallCount != wallsBuiltCount || source->cutGroundVersion != wallsBuiltCut || wallsBuiltWinding != groundWinding || !wallSnow.made))
	{
		made.clear();
		std::vector<unsigned char> footKept;
		WallFeetKept(source, &footKept);
		int wallsTurned = 0;
		FloodSnow::WallPlaceStats placeStats;
		FloodSnow::BuildWallSnow(source->walls, source->wallCount, &footKept, &made, groundWinding, &wallsTurned, &placeStats);
		LogString("AvPx snow culling: the side snow's faces: " + std::to_string(wallsTurned) + " of " + std::to_string(source->wallCount) + " walls had their order turned so the coat's front faces out over the open side (the ground's winding " +
		          (groundWinding > 0.0f ? "+1" : (groundWinding < 0.0f ? "-1" : "unknown: no cut's ground, so none turned")) + ")");
		LogString("AvPx snow: the side snow's corner places (flood_snow_walls.h): " + std::to_string(placeStats.places) + ", " + std::to_string(placeStats.shared) + " shared by two faces or more; of those, " +
		          std::to_string(placeStats.groundsDiffered) + " where the faces had found different grounds (the widest " + std::to_string(placeStats.widestGround) + " mm apart) and " +
		          std::to_string(placeStats.windsDiffered) + " with different winds: each corner takes the lowest ground within " + std::to_string(kAvPxBuildUpStep) + " mm of its own and the faces' average wind; the shared places' grounds lie within the step at " +
		          std::to_string(placeStats.spread[0]) + ", to 1 m at " + std::to_string(placeStats.spread[1]) + ", to 3 m at " + std::to_string(placeStats.spread[2]) + ", to 10 m at " + std::to_string(placeStats.spread[3]) + ", more at " +
		          std::to_string(placeStats.spread[4]) + " (" + std::to_string(placeStats.keptApart) + " places past the step kept their faces' own grounds); " + std::to_string(placeStats.groundAbove) +
		          " corners have their ground ABOVE them (the ground 50 cm out is not the one under the corner)");

		for (int k = 0; k < FloodSnow::WallPlaceStats::kWidest && placeStats.widestApart[k] > 0; k++)
		{
			LogString("AvPx snow: the side snow's corner place " + std::to_string(k + 1) + " widest apart: (" + std::to_string(placeStats.widest[k][0]) + ", " + std::to_string(placeStats.widest[k][1]) + ", " +
			          std::to_string(placeStats.widest[k][2]) + "), its faces' grounds from y " + std::to_string(placeStats.widest[k][3]) + " to y " + std::to_string(placeStats.widest[k][4]) + " (" + std::to_string(placeStats.widestApart[k]) + " mm apart)");
		}
		failed = !Fill(device, wallSnow, made) || failed;
		wallsBuiltFrom = source->walls;
		wallsBuiltCount = source->wallCount;
		wallsBuiltCut = source->cutGroundVersion;
		wallsBuiltWinding = groundWinding;
	}

	// the strips: from the edges, whenever their number or what runs over changes (a cheap sum of both)
	if (source->flood && source->edgeCount > 0 && source->edges)
	{
		unsigned sum = (unsigned)source->edgeCount * 2654435761u;

		for (int e = 0; e < source->edgeCount && e < kFloodSnowMostEdges; e++)
		{
			sum = sum * 31u + (unsigned)(source->edges[e].flow * 7 + source->edges[e].flush);
		}

		if (strips.version != sum || !strips.made)
		{
			made.clear();
			FloodSnow::BuildStrips(source->edges, source->edgeCount, &made);
			failed = !Fill(device, strips, made) || failed;
			strips.version = sum;
		}
	}

	if (failed && !toldNoBuffer)
	{
		LogString("AvPx flood and snow: the card wouldn't make a buffer for a layer, so that layer isn't drawn");
		toldNoBuffer = true;
	}

	return trailReady;
}

// WHETHER THE CARD'S FLOOD, SNOW AND WATER CAN BE DRAWN AT ALL: there is a card, and the three effects every frame of them needs were made. They are not when a
// card refuses one of their shaders (too long for it, or a model it does not take) or a shader file is missing from the game's folder: the frame's draw then
// returns at once and says so. Whatever READS the card's water for a look of its own (the look under the water, the rain ending at the water:
// underwater_view.cpp CardWaterPictures) asks this first: the card goes on stepping its water, and a look must not come on over water that is not drawn
bool AvPxFloodSnow_CanDraw()
{
	return d3d.lpD3DDevice != nullptr && d3d.floodEffect != kNullEffectID && d3d.groundSnowEffect != kNullEffectID && d3d.stripEffect != kNullEffectID;
}

// WHETHER THE ONE WATER SURFACE CAN BE DRAWN ON THIS MACHINE: the flood can be (above), and the surface's own shaders and layout were made at the render's start
// (waterSurface.vsh/.psh: render_start.cpp). Asked by the cut before it leaves the later sheets' grounds unbuilt (avpx_rain_roofs_level.cpp AvPxSnowCut_Make): a
// folder without the surface's shaders, or a card that refuses them, draws the grounds a sheet, as before
bool AvPxWaterSurface_CanDraw()
{
	return AvPxFloodSnow_CanDraw() && d3d.waterSurfaceEffect != kNullEffectID && d3d.waterSurfaceDecl != nullptr;
}

// At the level's start, right after its build-up maps are made (game.cpp): every one-time part of the flood and the snow made then, while the level
// loads, so the first frames don't pay for it (the ground, its light and picture and the rest took 376 ms on the first frame of Stranded: a hitch you
// could see). A level with no device or no shaders yet gets them made on its first drawn frame instead, as before.
void AvPxFloodSnow_MakeOnCard()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	FloodSnowSource const *const source = FloodSnow_Source();

	if (!source || (!source->flood && !source->snow) || source->count < 0 || source->count > kFloodSnowMostModules)
	{
		return;   // a level without the flood or the snow: nothing to make
	}

	if (!device || !AvPxFloodSnow_CanDraw())
	{
		LogString("AvPx flood and snow: nothing made at the level's start (no device, or their shaders are not there); a frame makes it once they are, and says so if they never are");
		return;
	}

	auto const started = std::chrono::steady_clock::now();
	MakeLayers(device, source, false);
	double const ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
	LogString("AvPx flood and snow: made at the level's start in " + std::to_string((int)ms) + " ms (the ground, its light and picture, the masks, the side snow)");
}

// ---- THE DUSTY STREAM (added 2026-12-22 for the AvP port) ----
//
// Over each lip (snow_stream.h: where the snow is shed over an edge to the ground below) hangs a veil of dust, as thick as the snow the card sheds over that
// lip each second (snow_card_draw.h AvPxSnowCard_Shed), landing on the snow's drawn top below (floodSnowCurtain.vsh). Its corners are in ONE buffer, made
// once a level from the lips (MakeStream, MakeCurtains); each frame only the time and the card's pictures are read. Nothing is read back. Only with the card
// stepping the snow (the cut's way). In the colour test view and under the developer tint it is pure yellow (255, 255, 0) and solid, a colour no other class
// of the view has, so the stream is counted in the same picture as the rest. (It was first drawn as specks, small squares falling one by one, hard to see in a storm; the curtain was picked over them)
namespace
{
	const float kStreamWholeFlow = 5.0f;      // mm a second shed over a lip at which its stream is whole (ours, 2026-12-22)
	const float kStreamFarthest = 40000.0f;   // mm: farther than this it is not drawn (as the balls' 40 m)
	const float kStreamMostDrift = 6000.0f;   // mm: a lip's drift past this is refused (Tao 3: the list's numbers; the widest flare looked past is 3 cells)

	// THE CURTAINS (floodSnowCurtain.vsh says how they hang): over each lip that
	// streams, its SHEET in the edge's own plane (four columns along the edge, kCurtainRows rows down the fall); between two linked lips a BRIDGE (two
	// columns: MakeCurtains says how the lips link into ribbons). ONE veil along an edge: no strip across it (seen beside the sheet it stood out over the
	// ground as a second veil). Each corner carries its own place, worked out once a level (MakeCurtains), and what the shaders need to land it and draw it
	struct CurtainCorner
	{
		float start[4];   // this corner's own place against the bare ground (world mm, y down); w: its place along its chain of lips (mm)
		float fall[4];    // its column's foot (world x and z), where the landing's snow is read; the bare ground's y there; the fall's time, seconds
		float cells[4];   // the lip's high cell's place in the card's pictures (its flow); then the way the piece runs ALONG, flat (x, z, unit): a sheet's and its
		                  // its lip's edge; a bridge's, from one linked end to the other. Each piece faces square to it (floodSnowCurtain.vsh)
		float foot[4];    // the foot's v (mm) and hold; how much of the snow's lift at the foot this corner takes (0 to 1); how far through the fall's time (0 to 1)
		float look[4];    // how far down the path from its top, against the bare ground (mm); soft here (0 at a free end, 1 inside); the y of its column's top; 0
		float more[4];    // its chain's whole length (mm); 1 on a bridge; 1 where it lies on a wall's face; 0
	};

	const int kCurtainRows = 6;                                       // rows down the fall (ours: a row a face down a wall of up to four, the rest down a free fall)
	const int kCurtainMostFaces = 4;                                  // the most faces, one under another, a veil runs down (at most kCurtainRows less 2)
	const float kCurtainStandOff = 14.0f;      // mm: how far off a wall's face the veil lies (the side snow's coat lies 8 off it: flood_snow_walls.h)
	const float kCurtainWallReach = 400.0f;    // mm: a wall's top edge this near a lip's middle is the wall under that lip (ours: the edge walk leaves a lip within a step or two of its real edge)
	const float kCurtainFootOut = 50.0f;       // mm: the foot, where the landing's snow is read, lies this far out from the face's bottom (ours)
	const float kCurtainOnAFaceSoftMm = 8.0f;  // mm: the soft fade's reach where the veil lies on a face (under its stand-off, or the wall behind would fade it away)
	const float kCurtainSheetAlong[4] = { 0.0f, 0.08f, 0.92f, 1.0f };   // the sheet's columns along the edge, 0 to 1: a free end fades over its last 8 parts in 100
	const int kCurtainSheetCorners = 4 * (kCurtainRows + 1);
	const int kCurtainCornersALip = kCurtainSheetCorners;              // 28: the sheet's
	const int kCurtainIndicesALip = 6 * 3 * kCurtainRows;               // 108: two triangles a square
	const int kStreamMostCurtains = 8192;      // the most lips with a curtain (Tao 3: a level's own list is hostile input)
	const float kCurtainSoftMm = 250.0f;       // mm: the soft fade where it meets what is behind it (ours)
	const float kCurtainGrainLeast = 4.0f;     // mm: the dust's least grain, up close (ours)
	const float kCurtainGrainDoubles = 4.0f;   // how many times it may double as the eye moves away (to 64 mm; ours)
	const float kCurtainGrainPixels = 3.0f;    // a grain's size on the screen, pixels (ours: about what the grains he called well formed spanned)
	const float kCurtainDustSpeed = 1500.0f;   // mm a second: the grains' steady pace down the fall (powder at its terminal speed; ours)
	const float kCurtainRepeat[2] = { 240.0f, 1024.0f };   // the grains repeat after this many across and down (floodSnowCurtain.psh RepeatingNoise)
	const float kCurtainLinkReach = 600.0f;    // mm: two lips' ends this near across ...
	const float kCurtainLinkHeight = 300.0f;   // ... and this near in height, not facing opposite ways, may be linked: one edge going on (ours; past it no dust falls between)
	const int kCurtainBridgeCorners = 2 * (kCurtainRows + 1);   // a bridge between two linked ends: two columns ...
	const int kCurtainBridgeIndices = 6 * kCurtainRows;         // ... and a square a row

	unsigned streamVersion = 0;   // the lips' version the buffer was made for (0: never made)
	IDirect3DVertexBuffer9 *curtainCorners = nullptr;
	IDirect3DIndexBuffer9 *curtainIndices = nullptr;
	UINT curtainLips = 0;
	UINT curtainCornerCount = 0, curtainTriangles = 0;   // the curtains' and their bridges' corners and triangles
	// WHAT BECAME OF EACH LIP, for the log's list of the lips near the eye (DrawStream): one for each of snow_stream.h's lips, by its place in the list
	enum StreamLipKind : unsigned char { kStreamLipUnknown = 0, kStreamLipNotANumber, kStreamLipNoLength, kStreamLipOffMap, kStreamLipNoFall, kStreamLipNotBelow, kStreamLipNoHardAngle,
	                                     kStreamLipOnARock, kStreamLipBadDrift, kStreamLipPastCap, kStreamLipFree, kStreamLipFlush };
	std::vector<unsigned char> curtainKind;

	const char *StreamLipKindWords(unsigned char kind)
	{
		static const char *const words[] = { "not judged", "left out: a number that is no number", "left out: no length", "left out: a cell outside the map", "left out: no fall or one over 30 s",
		                                     "left out: the foot not below the edge", "no curtain: no hard angle", "no curtain: on a boulder (its sheet)", "left out: its drift", "no curtain: past the cap", "a curtain hanging free",
		                                     "a curtain down a wall's face" };
		return kind < sizeof(words) / sizeof(words[0]) ? words[kind] : "?";
	}

	void ReleaseStream()
	{
		if (curtainCorners) { curtainCorners->Release(); curtainCorners = nullptr; }
		if (curtainIndices) { curtainIndices->Release(); curtainIndices = nullptr; }
		curtainLips = 0;
		curtainCornerCount = 0;
		curtainTriangles = 0;
		streamVersion = 0;
	}

	// THE CURTAINS' BUFFER, from the lips that hold together (good, as MakeStream found them), for as many lips as the card can number (each lip at most
	// kCurtainCornersALip corners and one bridge's kCurtainBridgeCorners, numbered up to the card's highest) and kStreamMostCurtains; past that the later lips
	// get none, counted. THE RIBBONS: the lips along an edge are LINKED end to end (below), and along each chain of them the curtain hangs as one ribbon:
	// each lip's sheet, and a short BRIDGE between two linked ends, all with the same rows down the fall. At a link two free sheets and their bridge take
	// ONE way out (the two lips' ways out, summed) and one drift, so a stepped or staggered edge falls and shades as one sheet, not as panels. Each lip's
	// sheet runs down the wall under it where there is one, else hangs free (THE FALL'S SHAPE, below). Gives back what it made, for MakeStream's line
	std::string MakeCurtains(LPDIRECT3DDEVICE9 device, std::vector<AvPxSnowStreamLip> const &lips, std::vector<size_t> const &good, int cellsX, int cellsZ, bool wide,
	                         unsigned long mostIndex)
	{
		// (in 64 bits: on the 32-bit build size_t is 32, and a card's 0xFFFFFFFF + 1 would wrap to 0)
		size_t const most = (size_t)std::min((unsigned long long)kStreamMostCurtains,
		                                     ((unsigned long long)mostIndex + 1ull) / (unsigned long long)(kCurtainCornersALip + kCurtainBridgeCorners));
		size_t const count = std::min(good.size(), most);
		size_t const kNoEnd = (size_t)-1;

		// an END: lip g's start (a) is 2 g, its end (b) 2 g + 1
		auto endX = [&](size_t e) { AvPxSnowStreamLip const &l = lips[good[e / 2u]]; return (e & 1u) ? l.bx : l.ax; };
		auto endY = [&](size_t e) { AvPxSnowStreamLip const &l = lips[good[e / 2u]]; return (e & 1u) ? l.by : l.ay; };
		auto endZ = [&](size_t e) { AvPxSnowStreamLip const &l = lips[good[e / 2u]]; return (e & 1u) ? l.bz : l.az; };
		auto apart = [&](size_t e, size_t f) { float const dx = endX(f) - endX(e), dz = endZ(f) - endZ(e); return sqrtf(dx * dx + dz * dz); };

		// THE LINKS, greedy by distance: every pair of ends of two lips within kCurtainLinkReach across and kCurtainLinkHeight in height, whose ways out are
		// not opposite, is a candidate. They are taken shortest first (on a tie the lower end first), and a pair is linked when both its ends are still free:
		// as fixed as the list, and a chain A, B, C links whole. The ends are found on a grid of kCurtainLinkReach, each looking in its own square and the eight
		// round it, at most 16 others; at most 8 candidates a lip in all (Tao 3: a hostile list's crowd is held, and what was held is counted)
		struct End
		{
			long long x, z;   // its square on the grid
			size_t index;     // the end
		};

		struct Candidate
		{
			float apart;
			size_t one, other;   // one < other
		};

		auto byPlace = [](End const &p, End const &q) { return p.x != q.x ? p.x < q.x : p.z < q.z; };
		std::vector<End> ends;
		std::vector<Candidate> candidates;
		size_t heldCandidates = 0;

		ends.reserve(count * 2u);

		for (size_t e = 0; e < count * 2u; e++)
		{
			ends.push_back({ (long long)floorf(endX(e) / kCurtainLinkReach), (long long)floorf(endZ(e) / kCurtainLinkReach), e });
		}

		std::sort(ends.begin(), ends.end(), byPlace);

		for (End const &e : ends)
		{
			AvPxSnowStreamLip const &one = lips[good[e.index / 2u]];
			int compared = 0;

			for (int k = 0; k < 9 && compared < 16; k++)
			{
				End const square = { e.x + (long long)(k % 3) - 1, e.z + (long long)(k / 3) - 1, 0u };
				auto const range = std::equal_range(ends.begin(), ends.end(), square, byPlace);

				for (auto it = range.first; it != range.second && compared < 16; ++it)
				{
					if (it->index / 2u == e.index / 2u || it->index < e.index)
					{
						continue;   // its own lip; or a pair the lower end lists
					}

					compared++;
					AvPxSnowStreamLip const &other = lips[good[it->index / 2u]];
					float const across = apart(e.index, it->index);

					if (across <= kCurtainLinkReach && fabsf(endY(it->index) - endY(e.index)) <= kCurtainLinkHeight && one.outX * other.outX + one.outZ * other.outZ >= -0.5f)
					{
						if (candidates.size() < count * 8u)
						{
							candidates.push_back({ across, e.index, it->index });
						}
						else
						{
							heldCandidates++;
						}
					}
				}
			}
		}

		std::sort(candidates.begin(), candidates.end(), [](Candidate const &p, Candidate const &q)
		          { return p.apart != q.apart ? p.apart < q.apart : (p.one != q.one ? p.one < q.one : p.other < q.other); });

		std::vector<size_t> link(count * 2u, kNoEnd);

		for (Candidate const &c : candidates)
		{
			if (link[c.one] == kNoEnd && link[c.other] == kNoEnd)
			{
				link[c.one] = c.other;
				link[c.other] = c.one;
			}
		}

		// ONE WAY OUT AT A LINK: the two lips' ways out summed (never opposite: the links refuse those) and their drifts halved; a free end keeps its lip's own
		std::vector<float> endOutX(count * 2u), endOutZ(count * 2u), endDrift(count * 2u);
		size_t linkedEnds = 0;

		for (size_t e = 0; e < count * 2u; e++)
		{
			AvPxSnowStreamLip const &l = lips[good[e / 2u]];
			endOutX[e] = l.outX;
			endOutZ[e] = l.outZ;
			endDrift[e] = l.drift;

			if (link[e] != kNoEnd)
			{
				AvPxSnowStreamLip const &o = lips[good[link[e] / 2u]];
				float const sx = l.outX + o.outX, sz = l.outZ + o.outZ, length = sqrtf(sx * sx + sz * sz);

				if (length > 0.001f)
				{
					endOutX[e] = sx / length;
					endOutZ[e] = sz / length;
				}

				endDrift[e] = 0.5f * (l.drift + o.drift);
				linkedEnds++;
			}
		}

		// THE PLACE ALONG EACH CHAIN (mm), for the grains to run on across a link: walked from a free end through its lips and the bridges between them. The
		// links make each lip's chain a path or a ring; a ring (an edge all round) is walked from any of its lips, and its closing bridge carries on past the
		// end (its one seam in the grains, where the walk began). Each lip is walked once, and keeps its chain's whole length (a chain narrower than a few
		// pixels on the screen is not drawn: floodSnowCurtain.psh)
		std::vector<float> arc(count * 2u, 0.0f), chainLength(count, 0.0f);
		std::vector<unsigned char> walked(count, 0);

		struct Bridge
		{
			size_t from, to;
			float fromArc, toArc;
		};

		std::vector<Bridge> bridges;
		std::vector<size_t> chainLips;

		auto walk = [&](size_t first, size_t firstIn)
		{
			float s = 0.0f;
			size_t g = first, in = firstIn;

			chainLips.clear();

			while (!walked[g])
			{
				walked[g] = 1;
				chainLips.push_back(g);
				size_t const entry = g * 2u + in, exit = g * 2u + (1u - in);
				arc[entry] = s;
				s += apart(entry, exit);
				arc[exit] = s;

				size_t const next = link[exit];

				if (next == kNoEnd)
				{
					break;
				}

				// (a bridge at every link, even between two ends at one place: their two columns may still stand apart, each on its own wall; a bridge of
				// no width is drawn nowhere)
				float const gap = apart(exit, next);
				bridges.push_back({ exit, next, s, s + gap });
				s += gap;
				g = next / 2u;
				in = next & 1u;
			}

			for (size_t const lip : chainLips)
			{
				chainLength[lip] = s;
			}
		};

		for (size_t g = 0; g < count; g++)
		{
			if (!walked[g] && link[g * 2u] == kNoEnd)
			{
				walk(g, 0u);
			}
		}

		for (size_t g = 0; g < count; g++)
		{
			if (!walked[g] && link[g * 2u + 1u] == kNoEnd)
			{
				walk(g, 1u);
			}
		}

		for (size_t g = 0; g < count; g++)
		{
			if (!walked[g])
			{
				walk(g, 0u);   // the rings
			}
		}

		// THE FALL'S SHAPE, a lip at a time.
		// Where a face's top edge lies under the lip (the build-up's wall tops, avpx_weather_buildup.h: the listed walls', the list the stacked faces read too,
		// and the bare faces': a roof's fascia, a beam's side, which most lips hang over), the veil runs DOWN THAT FACE, kCurtainStandOff off it, and on down
		// the faces stacked under it, to the ground at the wall's foot; where the last face ends above the ground (a fascia, a beam) it falls free from that
		// face's bottom. A face that leans out over its own foot (an overhang) is not run down: off an
		// overhang, and where no wall lies under the lip, the veil hangs FREE on the fall's own path (out by the drift, down as the time squared), as before.
		// A lip is one or the other whole, by its middle, so its sheet is one flat piece on its wall.
		// The shape is a PROFILE seen along the wall's top edge: kCurtainRows + 1 points, each how far out from the edge's line and how high (against the bare
		// ground), with how far down the path it is, how far through the fall's time, how much of the snow's lift at the foot it takes (the last piece
		// shortens as the snow rises under it) and whether it lies on a face. Each column of the lip's sheet is that profile, stood at the column's own
		// place along the edge
		struct Profile
		{
			bool flush = false;                        // down a wall's face; else free
			double ax = 0, ay = 0, az = 0, bx = 0, by = 0, bz = 0;   // the wall's top edge (flush)
			double outX = 0, outZ = 0;                 // the wall's way out, flat, unit (flush)
			double middleTopY = 0;                     // the edge's y under the lip's middle
			double out[kCurtainRows + 1] = {}, y[kCurtainRows + 1] = {}, down[kCurtainRows + 1] = {}, time[kCurtainRows + 1] = {}, lift[kCurtainRows + 1] = {},
			       hug[kCurtainRows + 1] = {};
			double footY = 0;                          // the bare ground's y at the foot
		};

		size_t flushLips = 0, rockLips = 0, tailLips = 0;

		auto profileOf = [&](AvPxSnowStreamLip const &l) -> Profile
		{
			Profile p;
			double const mx = 0.5 * ((double)l.ax + (double)l.bx), my = 0.5 * ((double)l.ay + (double)l.by), mz = 0.5 * ((double)l.az + (double)l.bz);
			// the pieces of the path: straight ones down the faces under the lip (the build-up's own walk: AvPxBuildUp_WallDown), then perhaps a free fall
			static_assert(kCurtainMostFaces == kAvPxWallDownMostFaces, "the veil runs down as many faces as the build-up walks");
			AvPxBuildUpWallDown wall;

			AvPxBuildUp_WallDown(mx, my, mz, (double)l.outX, (double)l.outZ, (double)kCurtainWallReach, kAvPxWallDownStackReach, (double)kCurtainStandOff, kAvPxWallDownFootSlack, &wall);

			double pieceOut[kCurtainMostFaces + 1] = {}, pieceY[kCurtainMostFaces + 1] = {};
			int const faces = wall.faces;
			bool const reachedGround = wall.reachedGround, rock = wall.rock;
			double const groundY = wall.faces > 0 ? wall.groundY : (double)l.footY;

			for (int i = 0; i <= kCurtainMostFaces; i++)
			{
				pieceOut[i] = wall.out[i];
				pieceY[i] = wall.y[i];
			}

			p.outX = wall.outX;
			p.outZ = wall.outZ;
			p.ax = wall.ax; p.ay = wall.ay; p.az = wall.az;
			p.bx = wall.bx; p.by = wall.by; p.bz = wall.bz;
			p.middleTopY = wall.middleTopY;

			if (faces == 0)
			{
				return p;   // free: the columns work their own fall out (below)
			}

			p.flush = true;
			flushLips++;
			rockLips += rock ? 1 : 0;

			// the free fall from the last face's bottom, when it ends above the ground: to the lip's own foot's ground when that is lower, else the wall's
			bool tail = false;
			double tailToY = 0.0;

			if (!reachedGround)
			{
				tailToY = (double)l.footY > pieceY[faces] + 1.0 ? (double)l.footY : groundY;
				tail = tailToY > pieceY[faces] + 1.0;
				tailLips += tail ? 1 : 0;
			}

			p.footY = tail ? tailToY : pieceY[faces];

			// THE ROWS: with a free fall, one row a face and the rest down the fall; without, the rows shared out by the pieces' lengths (each at least one)
			double length[kCurtainMostFaces] = {};
			int rows[kCurtainMostFaces] = {};
			double facesLength = 0.0;

			for (int i = 0; i < faces; i++)
			{
				length[i] = sqrt((pieceOut[i + 1] - pieceOut[i]) * (pieceOut[i + 1] - pieceOut[i]) + (pieceY[i + 1] - pieceY[i]) * (pieceY[i + 1] - pieceY[i]));
				rows[i] = 1;
				facesLength += length[i];
			}

			int const tailRows = tail ? kCurtainRows - faces : 0;

			for (int spare = tail ? 0 : kCurtainRows - faces; spare > 0; spare--)
			{
				int longest = 0;

				for (int i = 1; i < faces; i++)
				{
					longest = length[i] / (double)rows[i] > length[longest] / (double)rows[longest] ? i : longest;
				}

				rows[longest]++;
			}

			double const whole = facesLength + (tail ? tailToY - pieceY[faces] : 0.0);
			int row = 0;
			double fallen = 0.0;

			p.out[0] = pieceOut[0];
			p.y[0] = pieceY[0];
			p.hug[0] = 1.0;

			for (int i = 0; i < faces; i++)
			{
				bool const last = !tail && i == faces - 1;   // the piece that ends on the ground: it takes the snow's lift, more toward its foot

				for (int j = 1; j <= rows[i] && row < kCurtainRows; j++)
				{
					double const share = (double)j / (double)rows[i];
					row++;
					p.out[row] = pieceOut[i] + (pieceOut[i + 1] - pieceOut[i]) * share;
					p.y[row] = pieceY[i] + (pieceY[i + 1] - pieceY[i]) * share;
					p.down[row] = fallen + length[i] * share;
					p.time[row] = whole > 0.0 ? p.down[row] / whole : 1.0;
					p.lift[row] = last ? share : 0.0;
					p.hug[row] = 1.0;
				}

				fallen += length[i];
			}

			for (int j = 1; j <= tailRows && row < kCurtainRows; j++)
			{
				double const share = (double)j / (double)tailRows;
				row++;
				p.out[row] = pieceOut[faces] + (double)kAvPxSnowStreamDrift * share;
				p.y[row] = pieceY[faces] + (tailToY - pieceY[faces]) * share * share;
				p.down[row] = fallen + (tailToY - pieceY[faces]) * share * share;
				p.time[row] = whole > 0.0 ? (fallen + (tailToY - pieceY[faces]) * share) / whole : 1.0;
				p.lift[row] = share * share;
				p.hug[row] = 0.0;
			}

			return p;
		};

		// A COLUMN of a lip's sheet: kCurtainRows + 1 corners down the fall, at the place `along` its edge (0 at its start, 1 at its end). Its place along the
		// chain and how soft it is are the caller's
		struct Column
		{
			CurtainCorner row[kCurtainRows + 1];
		};

		// a lip's high cell's place in the card's pictures (its flow). The cell was numbered on the build-up's map and is read on the view's: the same map, as
		// DrawStream holds it (the card's pictures are made at the build-up map's size, and the stream is drawn only when they are the view's size)
		auto cellOf = [&](AvPxSnowStreamLip const &l, float *u, float *v)
		{
			*u = ((float)(l.highCell % cellsX) + 0.5f) / (float)cellsX;
			*v = ((float)(l.highCell / cellsX) + 0.5f) / (float)cellsZ;
		};

		auto columnOf = [&](size_t g, Profile const &p, float along) -> Column
		{
			AvPxSnowStreamLip const &l = lips[good[g]];
			size_t const a = g * 2u, b = g * 2u + 1u;
			Column column;
			float highU = 0.0f, highV = 0.0f;
			cellOf(l, &highU, &highV);
			float const x = l.ax + (l.bx - l.ax) * along, y = l.ay + (l.by - l.ay) * along, z = l.az + (l.bz - l.az) * along;
			float const place = arc[a] + (arc[b] - arc[a]) * along;
			bool const freeEnd = (along <= 0.0f && link[a] == kNoEnd) || (along >= 1.0f && link[b] == kNoEnd);

			if (p.flush)
			{
				// on the wall: the column stands where its place on the lip lies along the wall's top edge (held to the edge's own length), its top at the
				// edge's own height there; the way the piece runs is the edge's
				double const ex = p.bx - p.ax, ez = p.bz - p.az, length2 = ex * ex + ez * ez, edgeLength = sqrt(length2);
				double const at = length2 > 0.0 ? std::max(0.0, std::min(1.0, (((double)x - p.ax) * ex + ((double)z - p.az) * ez) / length2)) : 0.0;
				double const topX = p.ax + at * ex, topZ = p.az + at * ez, raise = (p.ay + at * (p.by - p.ay)) - p.middleTopY;
				float const runX = edgeLength > 0.001 ? (float)(ex / edgeLength) : (float)-p.outZ, runZ = edgeLength > 0.001 ? (float)(ez / edgeLength) : (float)p.outX;
				double const whole = p.down[kCurtainRows] > 0.0 ? p.down[kCurtainRows] : 1.0;
				float const footX = (float)(topX + p.outX * (p.out[kCurtainRows] + (double)kCurtainFootOut)), footZ = (float)(topZ + p.outZ * (p.out[kCurtainRows] + (double)kCurtainFootOut));

				for (int r = 0; r <= kCurtainRows; r++)
				{
					// (a top edge that slopes raises or lowers the column's top with it, and the foot stays on the ground)
					float const rowY = (float)(p.y[r] + raise * (1.0 - p.down[r] / whole));
					column.row[r] = { { (float)(topX + p.outX * p.out[r]), rowY, (float)(topZ + p.outZ * p.out[r]), place }, { footX, footZ, (float)p.footY, l.fallSeconds },
					                  { highU, highV, runX, runZ }, { l.footV, l.footHold, (float)p.lift[r], (float)p.time[r] },
					                  { (float)p.down[r], freeEnd ? 0.0f : 1.0f, (float)(p.y[0] + raise), 0.0f }, { chainLength[g], 0.0f, (float)p.hug[r], 0.0f } };
				}

				return column;
			}

			// free: out by the drift and down as the time squared, from the column's own place on the lip; its way out and drift blended from its lip's two
			// ends (one at a link). The end columns take their end's own numbers as they are, so a bridge's column there is the same corners bit for bit
			float ox = along <= 0.0f ? endOutX[a] : (along >= 1.0f ? endOutX[b] : endOutX[a] + (endOutX[b] - endOutX[a]) * along);
			float oz = along <= 0.0f ? endOutZ[a] : (along >= 1.0f ? endOutZ[b] : endOutZ[a] + (endOutZ[b] - endOutZ[a]) * along);
			float const length = sqrtf(ox * ox + oz * oz);
			ox = length > 0.001f ? ox / length : l.outX;
			oz = length > 0.001f ? oz / length : l.outZ;
			float const drift = along <= 0.0f ? endDrift[a] : (along >= 1.0f ? endDrift[b] : endDrift[a] + (endDrift[b] - endDrift[a]) * along);
			float const edgeX = l.bx - l.ax, edgeZ = l.bz - l.az, edgeLength = sqrtf(edgeX * edgeX + edgeZ * edgeZ);
			float const runX = edgeLength > 0.001f ? edgeX / edgeLength : -l.outZ, runZ = edgeLength > 0.001f ? edgeZ / edgeLength : l.outX;
			float const drop = l.footY - y;

			for (int r = 0; r <= kCurtainRows; r++)
			{
				float const t = (float)r / (float)kCurtainRows;
				column.row[r] = { { x + ox * drift * t, y + drop * t * t, z + oz * drift * t, place }, { x + ox * drift, z + oz * drift, l.footY, l.fallSeconds },
				                  { highU, highV, runX, runZ }, { l.footV, l.footHold, t * t, t }, { drop * t * t, freeEnd ? 0.0f : 1.0f, y, 0.0f },
				                  { chainLength[g], 0.0f, 0.0f, 0.0f } };
			}

			return column;
		};

		// every lip's two END columns, kept: its sheet's first and last, and the bridges' (the same corners, so a link's seam is one edge, drawn once)
		std::vector<Profile> profiles(count);
		std::vector<Column> endColumn(count * 2u);

		for (size_t g = 0; g < count; g++)
		{
			profiles[g] = profileOf(lips[good[g]]);
			endColumn[g * 2u] = columnOf(g, profiles[g], 0.0f);
			endColumn[g * 2u + 1u] = columnOf(g, profiles[g], 1.0f);
			curtainKind[good[g]] = profiles[g].flush ? kStreamLipFlush : kStreamLipFree;
		}

		bool made = false;
		size_t const corners = count * (size_t)kCurtainCornersALip + bridges.size() * (size_t)kCurtainBridgeCorners;
		size_t const indexCount = count * (size_t)kCurtainIndicesALip + bridges.size() * (size_t)kCurtainBridgeIndices;

		if (count > 0 && device)
		{
			bool const buffers = SUCCEEDED(device->CreateVertexBuffer((UINT)(corners * sizeof(CurtainCorner)), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &curtainCorners, NULL))
				&& SUCCEEDED(device->CreateIndexBuffer((UINT)(indexCount * (wide ? sizeof(uint32_t) : sizeof(uint16_t))), D3DUSAGE_WRITEONLY, wide ? D3DFMT_INDEX32 : D3DFMT_INDEX16,
				                                       D3DPOOL_MANAGED, &curtainIndices, NULL));
			CurtainCorner *corner = nullptr;
			void *index = nullptr;

			if (buffers && SUCCEEDED(curtainCorners->Lock(0, 0, (void **)&corner, 0)))
			{
				if (SUCCEEDED(curtainIndices->Lock(0, 0, (void **)&index, 0)))
				{
					size_t indexAt = 0;

					// a square of two triangles, its corners numbered from the buffer's first (each at most the card's highest: the lips were cut to it, above)
					auto square = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t d)
					{
						uint32_t const six[6] = { a, b, c, a, c, d };

						for (uint32_t const n : six)
						{
							if (wide)
							{
								static_cast<uint32_t *>(index)[indexAt++] = n;
							}
							else
							{
								static_cast<uint16_t *>(index)[indexAt++] = (uint16_t)n;
							}
						}
					};

					// THE SHEETS: four columns along each lip's edge (its two end columns and one just inside each, so a free end is soft over a short way)
					for (size_t g = 0; g < count; g++)
					{
						CurtainCorner *const c = corner + g * (size_t)kCurtainCornersALip;
						uint32_t const first = (uint32_t)(g * (size_t)kCurtainCornersALip);
						Column const inner[2] = { columnOf(g, profiles[g], kCurtainSheetAlong[1]), columnOf(g, profiles[g], kCurtainSheetAlong[2]) };
						Column const *const columns[4] = { &endColumn[g * 2u], &inner[0], &inner[1], &endColumn[g * 2u + 1u] };

						for (int r = 0; r <= kCurtainRows; r++)
						{
							for (int k = 0; k < 4; k++)
							{
								c[r * 4 + k] = columns[k]->row[r];
							}
						}

						for (int r = 0; r < kCurtainRows; r++)
						{
							for (int k = 0; k < 3; k++)
							{
								uint32_t const s = first + (uint32_t)(r * 4 + k);
								square(s, s + 1u, s + 5u, s + 4u);
							}
						}
					}

					// THE BRIDGES: two columns, the two linked ends' own (the same corners as the sheets' end columns), but never soft, the way the piece
					// runs its own (from one end to the other, flat: between two staggered ends that is across the edge), and never put away for its flow (its
					// two columns read two lips' flows)
					for (size_t k = 0; k < bridges.size(); k++)
					{
						Bridge const &bridge = bridges[k];
						CurtainCorner *const c = corner + count * (size_t)kCurtainCornersALip + k * (size_t)kCurtainBridgeCorners;
						uint32_t const first = (uint32_t)(count * (size_t)kCurtainCornersALip + k * (size_t)kCurtainBridgeCorners);
						size_t const at[2] = { bridge.from, bridge.to };
						float const spanX = endColumn[bridge.to].row[0].start[0] - endColumn[bridge.from].row[0].start[0];
						float const spanZ = endColumn[bridge.to].row[0].start[2] - endColumn[bridge.from].row[0].start[2];
						float const span = sqrtf(spanX * spanX + spanZ * spanZ);
						float const runX = span > 0.001f ? spanX / span : 1.0f, runZ = span > 0.001f ? spanZ / span : 0.0f;

						for (int r = 0; r <= kCurtainRows; r++)
						{
							for (int side = 0; side < 2; side++)
							{
								CurtainCorner &own = c[r * 2 + side];
								own = endColumn[at[side]].row[r];
								own.cells[2] = runX;
								own.cells[3] = runZ;
								own.look[1] = 1.0f;
								own.more[1] = 1.0f;
							}
						}

						for (int r = 0; r < kCurtainRows; r++)
						{
							uint32_t const s = first + (uint32_t)(r * 2);
							square(s, s + 1u, s + 3u, s + 2u);
						}
					}

					curtainIndices->Unlock();
					made = indexAt == indexCount;
				}

				curtainCorners->Unlock();
			}
		}

		if (made)
		{
			curtainLips = (UINT)count;
			curtainCornerCount = (UINT)corners;
			curtainTriangles = (UINT)(indexCount / 3u);
		}
		else
		{
			if (curtainCorners) { curtainCorners->Release(); curtainCorners = nullptr; }
			if (curtainIndices) { curtainIndices->Release(); curtainIndices = nullptr; }
			curtainLips = 0;
			curtainCornerCount = 0;
			curtainTriangles = 0;
		}

		return std::to_string(good.size()) + " with a curtain (" + std::to_string(curtainLips) + " curtains of " + std::to_string(kCurtainCornersALip) + " corners and " +
		       std::to_string(kCurtainIndicesALip / 3) + " triangles each, the most " + std::to_string(most) + ": the card numbers corners up to " + std::to_string(mostIndex) +
		       (wide ? ", 32-bit" : ", 16-bit") + " indices; " + std::to_string(good.size() - count) + " lips past that cap with none; " + std::to_string(linkedEnds) + " of " +
		       std::to_string(count * 2u) + " ends linked, " + std::to_string(bridges.size()) + " bridges between them, " + std::to_string(heldCandidates) +
		       " link candidates past the cap; " + std::to_string(flushLips) + " run down a wall's face (" + std::to_string(rockLips) + " of them a face 1 to 55 degrees off upright, " +
		       std::to_string(tailLips) + " fall free from a face that ends above the ground), the rest hang free)" + (count > 0 && !made ? "; the card wouldn't make its buffers, so no curtain" : "");
	}

	// THE STREAM'S BUFFER, from snow_stream.h's lips, each time their list is made again (a new level). Every lip that holds together gets a curtain
	// (MakeCurtains: as many as the card can number, the rest counted in the log); a lip that doesn't (a stretch of no length, a number that is no number, a
	// cell outside the map, no fall or one over 30 s, a foot not below the edge, no hard angle, a boulder at the edge, a drift that is none or too far) is left out and counted. Said once
	void MakeStream(LPDIRECT3DDEVICE9 device, int cellsX, int cellsZ)
	{
		ReleaseStream();
		streamVersion = AvPxSnowStreamLipsVersion();

		std::vector<AvPxSnowStreamLip> const &lips = AvPxSnowStreamLips();
		long long const cells = (long long)cellsX * (long long)cellsZ;
		std::vector<size_t> good;

		curtainKind.assign(lips.size(), (unsigned char)kStreamLipUnknown);
		int noLength = 0, notNumbers = 0, offMap = 0, noFall = 0, notBelow = 0, notHard = 0, onARock = 0, badDrift = 0;

		for (size_t i = 0; i < lips.size(); i++)
		{
			AvPxSnowStreamLip const &l = lips[i];
			float const numbers[13] = { l.ax, l.ay, l.az, l.bx, l.by, l.bz, l.outX, l.outZ, l.footY, l.footV, l.footHold, l.fallSeconds, l.drift };
			bool finite = true;

			for (float const n : numbers)
			{
				finite = finite && IsRealNumber(n) && fabsf(n) < 1.0e8f;
			}

			float const length = finite ? sqrtf((l.bx - l.ax) * (l.bx - l.ax) + (l.bz - l.az) * (l.bz - l.az)) : 0.0f;

			if (!finite)
			{
				notNumbers++;
				curtainKind[i] = kStreamLipNotANumber;
			}
			else if (IsNaN(length) || !(length >= 1.0f))
			{
				noLength++;
				curtainKind[i] = kStreamLipNoLength;
			}
			else if (cells <= 0 || l.highCell < 0 || l.lowCell < 0 || (long long)l.highCell >= cells || (long long)l.lowCell >= cells)
			{
				offMap++;
				curtainKind[i] = kStreamLipOffMap;
			}
			else if (IsNaN(l.fallSeconds) || !(l.fallSeconds > 0.0f && l.fallSeconds <= 30.0f))
			{
				noFall++;
				curtainKind[i] = kStreamLipNoFall;
			}
			else if (IsNaN(l.footY) || !(l.footY > 0.5f * (l.ay + l.by)))
			{
				notBelow++;
				curtainKind[i] = kStreamLipNotBelow;
			}
			else if (l.dropsAway != 1)
			{
				notHard++;   // no hard angle there (snow_stream.h): the snow moves on the card, no curtain hangs
				curtainKind[i] = kStreamLipNoHardAngle;
			}
			else if (l.onARock != 0)
			{
				onARock++;   // on a boulder (snow_stream.h NO VEIL ON A ROCK): its snow is the rock's sheet
				curtainKind[i] = kStreamLipOnARock;
			}
			else if (IsNaN(l.drift) || !(l.drift > 0.0f && l.drift <= kStreamMostDrift))
			{
				badDrift++;
				curtainKind[i] = kStreamLipBadDrift;
			}
			else
			{
				good.push_back(i);
				curtainKind[i] = kStreamLipPastCap;   // until MakeCurtains gives it a curtain
			}
		}

		// AS MANY AS THE CARD CAN NUMBER: the corners are numbered 0 to the card's highest corner number (D3DCAPS9.MaxVertexIndex, asked once with the
		// ground's), in 32-bit indices where the card takes them and 16-bit ones where it doesn't (at most 65,536 corners then). A card that numbers no
		// corner gets no stream
		AskCardIndices(device);

		bool const wide = indices32 == 1;
		unsigned long const mostIndex = wide ? cardMostIndex : std::min(cardMostIndex, 0xFFFFul);
		std::string const drawnAs = MakeCurtains(device, lips, good, cellsX, cellsZ, wide, mostIndex);

		LogString("AvPx snow stream: " + std::to_string(lips.size()) + " lips, " + drawnAs + "; left out: " + std::to_string(notNumbers) + " with a number that is no number, "
			+ std::to_string(noLength) + " of no length, " + std::to_string(offMap) + " with a cell outside the map (" + std::to_string(cellsX) + " x " + std::to_string(cellsZ) + "), "
			+ std::to_string(noFall) + " with no fall or one over 30 s, " + std::to_string(notBelow) + " with the foot not below the edge, " + std::to_string(notHard)
			+ " not on a hard angle (the floor doesn't drop away there: no curtain), " + std::to_string(onARock) + " on a boulder (its snow is the rock's sheet: no curtain), " + std::to_string(badDrift) + " with a drift that is none or over " + std::to_string((int)kStreamMostDrift) + " mm");

		// THE LONGEST FALLS THAT HAVE A STREAM (at most 6), and where they are, so a run can stand beside one and watch it: the edge's two ends, its way out
		// over the drop, the ground's y at its foot and how long the fall takes
		std::vector<size_t> byFall(good);
		std::sort(byFall.begin(), byFall.end(), [&lips](size_t a, size_t b) { return lips[a].fallSeconds > lips[b].fallSeconds; });

		for (size_t k = 0; k < byFall.size() && k < 6; k++)
		{
			AvPxSnowStreamLip const &l = lips[byFall[k]];
			float const middleY = 0.5f * (l.ay + l.by);

			LogString("AvPx snow stream: long fall " + std::to_string(k + 1) + ": " + std::to_string(l.fallSeconds) + " s, a drop of " + std::to_string((int)(l.footY - middleY)) +
			          " mm; the edge from " + std::to_string((int)l.ax) + " " + std::to_string((int)l.ay) + " " + std::to_string((int)l.az) + " to " + std::to_string((int)l.bx) + " " +
			          std::to_string((int)l.by) + " " + std::to_string((int)l.bz) + ", out " + std::to_string((int)(l.outX * 100.0f)) + "," + std::to_string((int)(l.outZ * 100.0f)) +
			          " (percent, x and z), the ground at its foot at y " + std::to_string((int)l.footY));
		}
	}

	// THE CARD'S CELLS FOR READING ITS DEPTH ON THE FLOOR'S OWN GROUND (snowPools.fxh ReadCardDepthOnGround; AvPxSnowCard_Cells): the picture when it is made, the TALL picture's size
	// (water_tall.h: the map's cells across by every sheet's rows, as the depth's is, so the shaders find a cell by the same place) and this card's vertex shader can read four 32-bit
	// numbers (asked of the card once). Otherwise null, and the shaders read the depth plain, as before; the log says why, once for each reason, and once when it is read this way
	IDirect3DTexture9 *CardCellsThatFit(LPDIRECT3DDEVICE9 device, int cellsX, int tallRows)
	{
		static int vertexReads = 0;   // 0: not asked, 1: yes, -1: no
		static bool toldNone = false, toldSize = false, toldVertex = false, toldRead = false;
		IDirect3DTexture9 *const cells = AvPxSnowCard_Cells();

		if (!cells)
		{
			if (!toldNone)
			{
				toldNone = true;
				LogString("AvPx snow: the card's depth is read plain: the card's cells picture isn't there (said once)");
			}

			return nullptr;
		}

		D3DSURFACE_DESC described;

		if (FAILED(cells->GetLevelDesc(0, &described)) || described.Width != (UINT)cellsX || described.Height != (UINT)tallRows)
		{
			if (!toldSize)
			{
				toldSize = true;
				LogString("AvPx snow: the card's depth is read plain: the card's cells picture isn't the tall picture's size, " + std::to_string(cellsX) + " x " + std::to_string(tallRows) + " (said once)");
			}

			return nullptr;
		}

		if (vertexReads == 0)
		{
			IDirect3D9 *direct3D = nullptr;
			D3DDEVICE_CREATION_PARAMETERS made;
			D3DDISPLAYMODE mode;
			bool const can = SUCCEEDED(device->GetDirect3D(&direct3D)) && direct3D && SUCCEEDED(device->GetCreationParameters(&made)) && SUCCEEDED(device->GetDisplayMode(0, &mode)) &&
			                 SUCCEEDED(direct3D->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_QUERY_VERTEXTEXTURE, D3DRTYPE_TEXTURE, D3DFMT_A32B32G32R32F));

			if (direct3D)
			{
				direct3D->Release();
			}

			vertexReads = can ? 1 : -1;
		}

		if (vertexReads < 0)
		{
			if (!toldVertex)
			{
				toldVertex = true;
				LogString("AvPx snow: the card's depth is read plain: this card's vertex shader can't read its four-number 32-bit pictures (said once)");
			}

			return nullptr;
		}

		if (!toldRead)
		{
			toldRead = true;
			LogString("AvPx snow: the card's depth is read on each place's own ground: only the cells whose ground is within 500 mm of the floor there count (snowPools.fxh kSameGround), the plain read where none is (said once)");
		}

		return cells;
	}

	// THE STREAM, drawn after the snow lying (the ground writes the depth it lands on). Its curtains blend over what is behind them, test the depth and
	// write none. clock: the ground's (the time, the sky's light)
	void DrawStream(LPDIRECT3DDEVICE9 device, FloodSnowSource const &source, D3DXMATRIX const &down, float const *camera, float const *clock)
	{
		IDirect3DTexture9 *const shed = AvPxSnowCard_Shed();
		IDirect3DTexture9 *const depth = AvPxSnowCard_Read();

		// (no stream on a water level: the one water surface draws the water's falls itself; the stream is the snow's)
		if (!shed || !depth || d3d.snowCurtainEffect == kNullEffectID || !d3d.snowCurtainDecl || !source.snow || AvPxCardWater_On())
		{
			return;
		}

		// the map the build-up steps (one for the level): its cells, the card's pictures' texels; and its picture (the curtain reads the level's light in it)
		FloodSnowModuleView const *view = nullptr;
		IDirect3DTexture9 *mapPicture = nullptr;

		for (auto const &m : modules)
		{
			if (m.second.map && m.first >= 0 && m.first < source.count && source.modules[m.first].cellsX >= 1 && source.modules[m.first].cellsZ >= 1)
			{
				view = &source.modules[m.first];
				mapPicture = m.second.map;
				break;
			}
		}

		if (!view)
		{
			return;
		}

		// the card's two pictures must be the size the ground asks before it reads the card's depth (depthFromCard): both the TALL picture's (water_tall.h: every sheet, one under the
		// other; the lips' places in the shed picture are worked out for the map and read at their place on the tall picture; the stream is the first sheet's). Else no stream, said once
		int const tallRows = AvPxSnowCard_TallRows();
		D3DSURFACE_DESC shedSize = {}, depthSize = {};
		bool const sized = tallRows >= view->cellsZ && SUCCEEDED(shed->GetLevelDesc(0, &shedSize)) && SUCCEEDED(depth->GetLevelDesc(0, &depthSize)) && shedSize.Width == (UINT)view->cellsX &&
		                   shedSize.Height == (UINT)tallRows && depthSize.Width == (UINT)view->cellsX && depthSize.Height == (UINT)tallRows;

		if (!sized)
		{
			static bool toldSize = false;

			if (!toldSize)
			{
				toldSize = true;
				LogString("AvPx snow stream: not drawn: the card's pictures are " + std::to_string(shedSize.Width) + " x " + std::to_string(shedSize.Height) + " (shed) and " +
				          std::to_string(depthSize.Width) + " x " + std::to_string(depthSize.Height) + " (depth), the map " + std::to_string(view->cellsX) + " x " + std::to_string(view->cellsZ) +
				          ", the tall picture " + std::to_string(view->cellsX) + " x " + std::to_string(tallRows));
			}

			return;
		}

		if (streamVersion != AvPxSnowStreamLipsVersion() || (streamVersion == 0 && !curtainCorners))
		{
			MakeStream(device, view->cellsX, view->cellsZ);
		}

		if (!curtainCorners || !curtainIndices || curtainLips == 0 || !d3d.snowCurtainDecl->Set())
		{
			return;
		}

		// ONCE, the 300th frame it is drawn (about five seconds in, the eye where a run stands it by then): the longest falls within kStreamFarthest of the
		// eye (at most 6), as the long falls when it was made (MakeStream), so a run can pick one it can stand beside and see
		static unsigned streamFrames = 0;

		if (++streamFrames == 300u)
		{
			std::vector<AvPxSnowStreamLip> const &lips = AvPxSnowStreamLips();
			std::vector<std::pair<float, size_t> > nearby;

			for (size_t i = 0; i < lips.size(); i++)
			{
				AvPxSnowStreamLip const &l = lips[i];
				float const mx = 0.5f * (l.ax + l.bx) - camera[0], my = 0.5f * (l.ay + l.by) - camera[1], mz = 0.5f * (l.az + l.bz) - camera[2];
				float const away = sqrtf(mx * mx + my * my + mz * mz);

				if (IsRealNumber(away) && away <= kStreamFarthest && l.fallSeconds > 0.0f && l.fallSeconds <= 30.0f)
				{
					nearby.push_back(std::make_pair(-l.fallSeconds, i));
				}
			}

			std::sort(nearby.begin(), nearby.end());
			LogString("AvPx snow stream: " + std::to_string(nearby.size()) + " lips within " + std::to_string((int)kStreamFarthest) + " mm of the eye at " + std::to_string((int)camera[0]) + " " +
			          std::to_string((int)camera[1]) + " " + std::to_string((int)camera[2]) + "; their longest falls:");

			for (size_t k = 0; k < nearby.size() && k < 6; k++)
			{
				AvPxSnowStreamLip const &l = lips[nearby[k].second];
				float const middleY = 0.5f * (l.ay + l.by);

				LogString("AvPx snow stream: near fall " + std::to_string(k + 1) + ": " + std::to_string(l.fallSeconds) + " s, a drop of " + std::to_string((int)(l.footY - middleY)) +
				          " mm; the edge from " + std::to_string((int)l.ax) + " " + std::to_string((int)l.ay) + " " + std::to_string((int)l.az) + " to " + std::to_string((int)l.bx) + " " +
				          std::to_string((int)l.by) + " " + std::to_string((int)l.bz) + ", out " + std::to_string((int)(l.outX * 100.0f)) + "," + std::to_string((int)(l.outZ * 100.0f)) +
				          " (percent, x and z), the ground at its foot at y " + std::to_string((int)l.footY) + (l.dropsAway != 1 ? "; no hard angle: no curtain" : (l.onARock != 0 ? "; a hard angle on a boulder: no curtain" : "; a hard angle: it streams")));
			}

			// and THE LIPS NEAR THE EYE (within 8 m, the nearest 24): what became of each, so a run that stands at a veil can say why a stretch of an edge has
			// one and the next has none
			std::vector<std::pair<float, size_t> > close;

			for (size_t i = 0; i < lips.size(); i++)
			{
				AvPxSnowStreamLip const &l = lips[i];
				float const mx = 0.5f * (l.ax + l.bx) - camera[0], my = 0.5f * (l.ay + l.by) - camera[1], mz = 0.5f * (l.az + l.bz) - camera[2];
				float const away = sqrtf(mx * mx + my * my + mz * mz);

				if (IsRealNumber(away) && away <= 8000.0f)
				{
					close.push_back(std::make_pair(away, i));
				}
			}

			std::sort(close.begin(), close.end());

			for (size_t k = 0; k < close.size() && k < 24; k++)
			{
				AvPxSnowStreamLip const &l = lips[close[k].second];

				LogString("AvPx snow stream: lip " + std::to_string((int)close[k].first) + " mm from the eye, the edge from " + std::to_string((int)l.ax) + " " + std::to_string((int)l.ay) + " " +
				          std::to_string((int)l.az) + " to " + std::to_string((int)l.bx) + " " + std::to_string((int)l.by) + " " + std::to_string((int)l.bz) + ", a drop of " +
				          std::to_string((int)(l.footY - 0.5f * (l.ay + l.by))) + " mm: " + (close[k].second < curtainKind.size() ? StreamLipKindWords(curtainKind[close[k].second]) : "?"));
			}
		}

		d3d.effectSystem->SetActive(d3d.snowCurtainEffect);
		device->SetVertexShaderConstantF(0, ViewMatrix, 3);
		device->SetVertexShaderConstantF(3, (const float *)&down, 4);
		device->SetVertexShaderConstantF(7, camera, 1);

		float const pools[4] = { FloodSnow::Grid().cell * 1.42f, 0.0f, 0.0f, 0.0f };   // (the ground's gate width: flood_snow_draw.cpp's ground pass, the same)
		float const curtainLook[4] = { kStreamWholeFlow, 0.0f, 0.0f, (float)kAvPxEdgeDropsFrom };   // the curtain's c13 (floodSnowCurtain.vsh): y, z unused
		float const more[4] = { FloodSnow::kLiftOffFloor, kStreamFarthest, 0.0f, 0.0f };   // (z, w: unused; each lip's own drift is in its corners)
		// where the map lies and its cells, so the vertex shader reads the card's depth at each column's own foot, the way the ground reads it
		float const mapPlace[4] = { (float)view->originX, (float)view->originZ, 1.0f / ((float)view->cellsX * (float)view->cellSize), 1.0f / ((float)view->cellsZ * (float)view->cellSize) };
		float const mapSize[4] = { (float)view->cellsX, (float)view->cellsZ, 1.0f / (float)view->cellsX, 1.0f / (float)view->cellsZ };
		float const tint[4] = { (AvPxSnowTint_On() || AvPxSnowAlphaTest_On()) ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };   // pure yellow, solid, in the tint and in the colour view
		device->SetVertexShaderConstantF(12, pools, 1);
		device->SetVertexShaderConstantF(13, curtainLook, 1);
		device->SetVertexShaderConstantF(14, more, 1);
		device->SetVertexShaderConstantF(15, mapPlace, 1);
		device->SetVertexShaderConstantF(16, mapSize, 1);
		// THE MATERIAL, for the landing (snowStream.fxh StreamLandY): with water the curtain lands on the water's own drawn top (its film or its pool's level), so it takes the
		// numbers the ground's corners take (floodSnowGround.vsh c18: water, the film's cap, the pool's depth scale)
		{
			AvPxCardMaterialNumbers const landingNumbers = AvPxCardMaterial_Numbers(AvPxCardMaterial_Now());
			float const landingMaterial[4] = { AvPxCardWater_On() ? 1.0f : 0.0f, landingNumbers.liftCap, landingNumbers.poolDepth, 0.0f };
			device->SetVertexShaderConstantF(18, landingMaterial, 1);
		}
		device->SetPixelShaderConstantF(30, tint, 1);

		// THE CURTAIN'S SOFT FADE where it meets what is behind it needs the frame's depth as a picture: the fog's (height_fog.h HeightFog_LendDepth), there only
		// with the fog or the colour test view on. While it is lent no depth buffer is set, so the curtain's pixel shader does the depth test itself. It turns a
		// depth read back into mm from the eye by the camera's own sum (d3d_render.cpp UpdateProjectionMatrix: _33 and _43, with _34 1 and _44 0); a projection
		// of another kind gets no soft fade. Without it: the card's plain depth test, and no fade. Said once each time it changes
		D3DXMATRIX const &projection = d3d.matProjection;
		bool const plainProjection = projection._34 == 1.0f && projection._44 == 0.0f && projection._13 == 0.0f && projection._23 == 0.0f && projection._43 < 0.0f;
		IDirect3DTexture9 *frameDepth = plainProjection ? HeightFog_LendDepth() : nullptr;
		D3DSURFACE_DESC frameSize = {};

		if (frameDepth && (FAILED(frameDepth->GetLevelDesc(0, &frameSize)) || frameSize.Width == 0 || frameSize.Height == 0))
		{
			HeightFog_TakeDepthBack();   // a picture of no size: given back at once, the plain depth test
			frameDepth = nullptr;
		}

		bool const softFade = frameDepth != nullptr;

		{
			static int toldSoft = -1;
			int const softNow = softFade ? 1 : 0;

			if (softNow != toldSoft)
			{
				toldSoft = softNow;
				LogString(softFade ? "AvPx snow stream: the curtain's soft fade is on (the frame's depth is read as a picture: the fog or the colour test view is on)"
				                   : std::string("AvPx snow stream: the curtain's soft fade is off, the plain depth test (") +
				                         (plainProjection ? "the frame's depth can't be read: the fog and the colour test view are off" : "the camera's projection isn't of the plain kind") + ")");
			}

			float const look[4] = { clock[0], clock[1], softFade ? 1.0f : 0.0f, kCurtainSoftMm };
			float const depthSums[4] = { projection._33, projection._43, softFade ? 1.0f / (float)frameSize.Width : 0.0f, softFade ? 1.0f / (float)frameSize.Height : 0.0f };
			// how far the grains have fallen, in grains, held under their repeat down: worked out in double, so it keeps its digits however long the game runs
			double const fallen = source.time * (double)kCurtainDustSpeed;
			// (held under the repeat down times the most doubles and one more, so every size's own fall, this over 2 to the size's doubles, repeats with no jump)
			float const grains[4] = { (float)fmod(fallen / (double)kCurtainGrainLeast, (double)kCurtainRepeat[1] * exp2((double)kCurtainGrainDoubles + 1.0)), kCurtainGrainPixels,
			                          kCurtainGrainLeast, kCurtainGrainDoubles };
			float const repeat[4] = { kCurtainRepeat[0], kCurtainRepeat[1], kCurtainOnAFaceSoftMm, 0.0f };
			device->SetPixelShaderConstantF(0, look, 1);
			device->SetPixelShaderConstantF(1, mapPlace, 1);
			device->SetPixelShaderConstantF(2, depthSums, 1);
			device->SetPixelShaderConstantF(3, grains, 1);
			device->SetPixelShaderConstantF(4, repeat, 1);
			// THE MATERIAL (card_material.h): water falls as see-through streaks in the curtain's place (floodSnowCurtain.psh), not as dust
			float const material[4] = { AvPxCardWater_On() ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };
			device->SetPixelShaderConstantF(5, material, 1);
		}

		// the card's three pictures to the vertex shader's first three samplers (the shed, the depth, the cells), by the nearest texel (32-bit numbers), held at their edges; the
		// map's picture to the pixel shader's first, blended (its blue: the level's light), and the frame's depth to its second, by the nearest texel. Put back
		// after. (The snow's pass set the game's record of stages 0 to 3 to no picture before its first draw, so stages 0 and 1 are left empty after, as it says)
		DWORD const samplers[5] = { D3DVERTEXTEXTURESAMPLER0, D3DVERTEXTEXTURESAMPLER1, D3DVERTEXTEXTURESAMPLER2, 0, 1 };
		D3DSAMPLERSTATETYPE const states[5] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV };
		DWORD const wanted[5][5] = { { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP },
		                             { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP },
		                             { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP },
		                             { D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP },
		                             { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP } };
		DWORD was[5][5];

		for (int s = 0; s < 5; s++)
		{
			for (int k = 0; k < 5; k++)
			{
				device->GetSamplerState(samplers[s], states[k], &was[s][k]);
				device->SetSamplerState(samplers[s], states[k], wanted[s][k]);
			}
		}

		// HOW IT IS DRAWN, set here and put back after (not taken from whatever the passes before left: several set these directly): blended
		// over what is behind it by its alpha, the depth tested (by the card, or by the curtain itself while the depth is lent) and none written, both
		// sides, no alpha test, stencil or colour mask in the way
		D3DRENDERSTATETYPE const drawStates[10] = { D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP, D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC,
		                                            D3DRS_CULLMODE, D3DRS_ALPHATESTENABLE, D3DRS_STENCILENABLE };
		DWORD const drawWanted[10] = { TRUE, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, D3DBLENDOP_ADD, frameDepth ? (DWORD)D3DZB_FALSE : (DWORD)D3DZB_TRUE, FALSE,
		                               D3DCMP_LESSEQUAL, D3DCULL_NONE, FALSE, FALSE };
		DWORD drawWas[10];
		DWORD colourWas = 0;

		for (int k = 0; k < 10; k++)
		{
			device->GetRenderState(drawStates[k], &drawWas[k]);
			device->SetRenderState(drawStates[k], drawWanted[k]);
		}

		device->GetRenderState(D3DRS_COLORWRITEENABLE, &colourWas);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);

		// (the cells picture, the third: the stream's landing reads the card's depth on the foot's own ground: snowStream.fxh StreamLandY)
		IDirect3DTexture9 *const cells = CardCellsThatFit(device, view->cellsX, tallRows);
		float const groundRead[4] = { cells ? 1.0f : 0.0f, 0.0f, (float)view->cellSize, 0.0f };
		// floodSnowCurtain.vsh's CardRows (c19; snowPools.fxh CardUvOf): the stream lands on the first sheet, whose rows start at 0 on the tall picture
		float const cardRows[4] = { (float)view->cellsZ, 0.0f, 1.0f / (float)tallRows, (float)tallRows };

		device->SetVertexShaderConstantF(17, groundRead, 1);
		device->SetVertexShaderConstantF(19, cardRows, 1);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER0, shed);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER1, depth);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER2, cells);
		device->SetTexture(0, mapPicture);
		device->SetTexture(1, softFade ? frameDepth : NULL);
		device->SetStreamSource(0, curtainCorners, 0, sizeof(CurtainCorner));
		device->SetIndices(curtainIndices);
		device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, curtainCornerCount, 0, curtainTriangles);
		device->SetTexture(0, NULL);
		device->SetTexture(1, NULL);
		device->SetStreamSource(0, NULL, 0, 0);   // unbound, so a release after a lost device is held by nothing
		device->SetIndices(NULL);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER0, NULL);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER1, NULL);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER2, NULL);

		if (frameDepth)
		{
			HeightFog_TakeDepthBack();   // the frame's depth buffer again, before anything else is drawn
		}

		for (int k = 0; k < 10; k++)
		{
			device->SetRenderState(drawStates[k], drawWas[k]);
		}

		device->SetRenderState(D3DRS_COLORWRITEENABLE, colourWas);

		for (int s = 0; s < 5; s++)
		{
			for (int k = 0; k < 5; k++)
			{
				device->SetSamplerState(samplers[s], states[k], was[s][k]);
			}
		}
	}
}

// THE CULL FOR THE GROUND AND THE SIDE SNOW (snow_cover.h AvPxSnowCull_Mode): with the cut, only the front of their triangles is drawn in the normal view; the colour views (the alpha test, the tint) keep
// the back faces (green) unless the mode says test. Nothing else is culled. The cut's triangles turn positive seen from above (winding +1), and a ground wound so is culled with D3DCULL_CW; a ground wound
// the other way takes D3DCULL_CCW. MEASURED, not read: the colour-view runs with D3DCULL_CCW (the value the shadow pass's front count suggested) dropped the front's pixels to about nothing at all five
// stands, and with D3DCULL_CW kept them (within 0.05% of no culling) and took the green to 0 at four; these passes' vertex shaders flip y (floodSnowGround.vsh: onList) before the projection, so its screen winding is
// the shadow pass's turned over. testflip swaps the value, for a run to tell a wrong one (the front's pixels drop at once). Says once for each pass what it set
static DWORD SnowCullValue(bool byCut, bool ground)
{
	int const mode = AvPxSnowCull_Mode();
	bool const colourView = AvPxSnowAlphaTest_On() || AvPxSnowTint_On();
	DWORD value = D3DCULL_NONE;

	if (byCut && mode != kAvPxSnowCullOff && groundWinding != 0.0f && !(colourView && mode == kAvPxSnowCullNormal))
	{
		value = groundWinding > 0.0f ? D3DCULL_CW : D3DCULL_CCW;

		if (mode == kAvPxSnowCullTestFlip)
		{
			value = value == D3DCULL_CCW ? D3DCULL_CW : D3DCULL_CCW;
		}
	}

	static DWORD told[2][2] = { { 99, 99 }, { 99, 99 } };   // [ground, side snow][normal view, colour view]: the last value said
	DWORD &seen = told[ground ? 0 : 1][colourView ? 1 : 0];

	if (seen != value)
	{
		seen = value;
		LogString(std::string("AvPx snow culling: ") + (ground ? "the ground" : "the side snow") + " in the " + (colourView ? "colour view" : "normal view") + ": " + (value == D3DCULL_NONE ? "no culling" : (value == D3DCULL_CCW ? "D3DCULL_CCW" : "D3DCULL_CW")) +
		          " (mode " + std::to_string(mode) + ", the ground's winding " + std::to_string((int)groundWinding) + ")");
	}

	return value;
}

// ---- THE FRAME BEHIND THE WATER (floodSnowSnow.psh THE FLOOR SHAKES THROUGH MOVING WATER): the frame as it stands just before the ground is drawn, copied to a
// picture the water's shader reads the floor from, a little to the side where the water moves. A picture on the card alone, in the drawing target's own size and
// format (so still water comes out the picture it was), made again when those change and let go before a device reset
namespace
{
	IDirect3DTexture9 *frameBehind = nullptr;
	bool frameBehindHookAdded = false;
	int frameBehindHolder = 0;   // what the hook is held by: only its address is used
	bool toldFrameBehind = false, toldNoFrameBehind = false;

	void LetGoOfTheFrameBehind(void *)
	{
		if (frameBehind)
		{
			frameBehind->Release();
			frameBehind = nullptr;
		}
	}

	// The drawing target as it is now, copied; its size in pixels. Null (the log says so once) when the card can't make or fill the picture: the water is then
	// blended by the card as before, with no shake
	IDirect3DTexture9 *CopyTheFrameBehind(LPDIRECT3DDEVICE9 device, UINT *width, UINT *height)
	{
		IDirect3DSurface9 *target = nullptr;
		D3DSURFACE_DESC size = {}, kept = {};

		if (FAILED(device->GetRenderTarget(0, &target)) || !target)
		{
			return nullptr;
		}

		bool done = SUCCEEDED(target->GetDesc(&size)) && size.Width > 0 && size.Height > 0;

		if (done && frameBehind && (FAILED(frameBehind->GetLevelDesc(0, &kept)) || kept.Width != size.Width || kept.Height != size.Height || kept.Format != size.Format))
		{
			LetGoOfTheFrameBehind(nullptr);
		}

		if (done && !frameBehind && FAILED(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, size.Format, D3DPOOL_DEFAULT, &frameBehind, NULL)))
		{
			frameBehind = nullptr;
		}

		if (frameBehind && !frameBehindHookAdded)
		{
			frameBehindHookAdded = DeviceReset_Add(&frameBehindHolder, LetGoOfTheFrameBehind);
		}

		// with no hook a reset would find it still held and be refused (device_reset_hooks.h), so none is kept
		if (frameBehind && !frameBehindHookAdded)
		{
			LetGoOfTheFrameBehind(nullptr);
		}

		IDirect3DSurface9 *into = nullptr;

		done = done && frameBehind && SUCCEEDED(frameBehind->GetSurfaceLevel(0, &into)) && into && SUCCEEDED(device->StretchRect(target, NULL, into, NULL, D3DTEXF_NONE));

		if (into)
		{
			into->Release();
		}

		target->Release();

		if (done && !toldFrameBehind)
		{
			toldFrameBehind = true;
			LogString("AvPx card material: the floor shakes through moving water: the frame behind the water is copied each frame (" + std::to_string(size.Width) + " x " +
			          std::to_string(size.Height) + "), and the water is laid over it in its own shader, with the sky's mirror on top (-rendercardshake=0 and -rendercardmirror=0 for neither) (said once)");
		}
		else if (!done && !toldNoFrameBehind)
		{
			toldNoFrameBehind = true;
			LogString("AvPx card material: the frame behind the water couldn't be copied, so the floor does not shake through moving water and the card blends the water as before (said once)");
		}

		*width = size.Width;
		*height = size.Height;
		return done ? frameBehind : nullptr;
	}
}

void AvPxFloodSnow_DrawOnCard()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	FloodSnowSource const *const source = FloodSnow_Source();

	if (!toldSource && source)
	{
		toldSource = true;
		LogString("AvPx flood and snow: " + std::to_string(source->count) + " maps, " + std::to_string(source->floorCount) + " floors, " + std::to_string(source->edgeCount) + " edges, flood " + std::to_string((int)source->flood) + ", snow " + std::to_string((int)source->snow));

		// where each doorway's box is (its middle and its size, world mm, y down), so a test can stand by one and look (at most the first 16)
		for (int k = 0; k < source->doorBoxCount && k < 16 && source->doorBoxes; k++)
		{
			FloodSnowDoorBoxView const &b = source->doorBoxes[k];
			LogString("AvPx flood and snow: doorway " + std::to_string(k) + " at " + std::to_string((int)(0.5f * (b.x0 + b.x1))) + " " + std::to_string((int)(0.5f * (b.y0 + b.y1)))
				+ " " + std::to_string((int)(0.5f * (b.z0 + b.z1))) + ", " + std::to_string((int)fabsf(b.x1 - b.x0)) + " x " + std::to_string((int)fabsf(b.y1 - b.y0)) + " x "
				+ std::to_string((int)fabsf(b.z1 - b.z0)) + " mm");
		}
	}

	if (!device || !source || (!source->flood && !source->snow) || source->count < 0 || source->count > kFloodSnowMostModules
		|| !Global_VDB_Ptr)   // (the eye, read below: none until a level's view is made)
	{
		return;
	}

	if (!AvPxFloodSnow_CanDraw())
	{
		if (!toldNoEffect)
		{
			LogString("AvPx flood and snow: floodSnow*.vsh/.psh didn't load, so the flood and the snow aren't drawn");
			toldNoEffect = true;
		}

		return;
	}

	framesDrawn++;   // counted here, not at the end: a frame that draws nothing still counts toward when a layer is made again

	// what is missing or has changed is made (at the level's start AvPxFloodSnow_MakeOnCard made it all, so a frame normally only writes the picture again)
	bool const trailReady = MakeLayers(device, source, true);

	// what is drawn
	// the depth along the cut's edges, measured with the cut on (TellEdgeDepths): a little after the start, and once the snow has built up more
	if (AvPxSnowCover_Cut() && (framesDrawn == 900 || framesDrawn == 3600))
	{
		TellEdgeDepths(*source, framesDrawn);
	}

	if (framesDrawn == 200 || framesDrawn == 800)
	{
		FloodSnow::Turned const &t = FloodSnow::Counts();
		LogString("AvPx flood and snow: cells turned away: closed " + std::to_string(t.closed) + ", no floor " + std::to_string(t.noFloor) + ", shallow " + std::to_string(t.shallow) + ", bad floor " + std::to_string(t.badFloor) + " (a facing y of " + std::to_string(t.faceYFirst) + "), outside the cell " + std::to_string(t.tiny) + "; made " + std::to_string(t.made));
	}

	bool any = false;
	unsigned long long snowCorners = 0;

	for (auto const &m : modules)
	{
		snowCorners += m.second.snow.used;
	}

	if (snowCorners / 600u != toldCorners / 600u || (toldCorners == 0 && snowCorners > 0))
	{
		LogString("AvPx flood and snow: " + std::to_string(snowCorners) + " corners of snow on the floors now");
		toldCorners = (unsigned)snowCorners;
	}

	for (auto const &m : modules)
	{
		any = any || m.second.flood.used > 2 || m.second.snow.used > 2;
	}

	any = any || strips.used > 2 || wallSnow.used > 2;

	if (!any)
	{
		return;
	}

	// The game's view and projection, as the rain and the water get them
	device->SetVertexShaderConstantF(0, ViewMatrix, 3);
	D3DXMATRIX down;
	D3DXMatrixTranspose(&down, &d3d.matProjection);
	device->SetVertexShaderConstantF(3, (const float *)&down, 4);

	float const camera[4] = { (float)Global_VDB_Ptr->VDB_World.vx, (float)Global_VDB_Ptr->VDB_World.vy, (float)Global_VDB_Ptr->VDB_World.vz, (float)source->time };
	float const clock[4] = { (float)source->time, kAvPxWaterSkyLight, 0.0f, 0.0f };   // (the sky's light: card_material.h, the rain's too)
	float const eye[4] = { camera[0], camera[1], camera[2], 0.0f };

	device->SetVertexShaderConstantF(7, camera, 1);
	device->SetPixelShaderConstantF(0, clock, 1);
	device->SetPixelShaderConstantF(1, eye, 1);

	DWORD cull = D3DCULL_NONE;
	device->GetRenderState(D3DRS_CULLMODE, &cull);
	// THE STAGES THIS DRAWS WITH ARE FORGOTTEN, NOT "SET TO THE WHITE PICTURE". Everything below hands the card its pictures directly and leaves each stage with none.
	// R_SetTexture remembers what it last gave a stage and skips a picture it thinks is there already. These lines once said R_SetTexture(stage, NO_TEXTURE), meaning
	// "empty", but NO_TEXTURE is the WHITE picture's own name: the record then read "white is set" over a stage with nothing in it, and whatever drew next and asked
	// for white was given nothing. The rain is what draws next: its drops are white times that picture, and with none the card reads black, so the rain fell as
	// dark streaks. R_ForgetTexture says "not known", and the next to ask is truly given its picture
	// (stage 0 the map's picture, 1 the trail map, 2 the fine open mask, 3 the card's depth, 4 its cells, 5 the water's flux, 6 the bodies' waves, 7 the frame behind
	// the water)
	for (uint32_t stage = 0; stage < 8; stage++)
	{
		R_ForgetTexture(stage);
	}
	ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
	ChangeZWriteEnable(ZWRITE_DISABLED);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	bool const declared = d3d.floodSnowDecl->Set();

	if (declared)
	{
		// the snow first (it is the ground's own), then the flood over it (both on the snow's ground, with the map's picture), then the strips on the walls
		d3d.effectSystem->SetActive(d3d.groundSnowEffect);
		device->SetVertexShaderConstantF(0, ViewMatrix, 3);
		device->SetVertexShaderConstantF(3, (const float *)&down, 4);
		device->SetVertexShaderConstantF(7, camera, 1);
		device->SetPixelShaderConstantF(0, clock, 1);
		device->SetPixelShaderConstantF(1, eye, 1);

		// EACH PIXEL TAKES THE SNOW ONCE (drawn twice, it shows as brighter lines as the snow builds up). Each floor is grown a little so
		// the level's cracks are covered (flood_snow_view.h kSnowGrow), so where two floors meet both draw their see-through snow on the same pixels,
		// which would be brighter there. With the stencil buffer, the first snow drawn on a pixel marks it and any other is left out. A pixel with
		// nothing showing (alpha 0) marks nothing. Only when the depth buffer has a stencil (the game asks for D24S8); else it draws as before.
		bool stencil = false;
		IDirect3DSurface9 *depthSurface = nullptr;

		if (SUCCEEDED(device->GetDepthStencilSurface(&depthSurface)) && depthSurface)
		{
			D3DSURFACE_DESC described;

			if (SUCCEEDED(depthSurface->GetDesc(&described)))
			{
				// (INTZ: the height fog's depth buffer the card reads as a picture, height_fog_draw.cpp, which has the same 8 bits of stencil)
				stencil = described.Format == D3DFMT_D24S8 || described.Format == D3DFMT_D24FS8 || described.Format == D3DFMT_D24X4S4 || described.Format == D3DFMT_D15S1 ||
					described.Format == (D3DFORMAT)MAKEFOURCC('I', 'N', 'T', 'Z');
			}

			depthSurface->Release();
		}

		DWORD alphaTest = FALSE, alphaRef = 0, alphaFunc = D3DCMP_ALWAYS;

		if (stencil)
		{
			device->GetRenderState(D3DRS_ALPHATESTENABLE, &alphaTest);
			device->GetRenderState(D3DRS_ALPHAREF, &alphaRef);
			device->GetRenderState(D3DRS_ALPHAFUNC, &alphaFunc);
			device->Clear(0, NULL, D3DCLEAR_STENCIL, 0, 1.0f, 0);
			device->SetRenderState(D3DRS_STENCILENABLE, TRUE);
			device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			device->SetRenderState(D3DRS_STENCILREF, 0);
			device->SetRenderState(D3DRS_STENCILMASK, 0xFF);
			device->SetRenderState(D3DRS_STENCILWRITEMASK, 0xFF);
			device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCRSAT);
			device->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			device->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
			device->SetRenderState(D3DRS_ALPHAREF, 1);
			device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
		}

		// THE GROUND'S SNOW WRITES ITS DEPTH: what lies under its top is hidden by it. Without this, the side snow on a small step or seam buried under the
		// ground's snow (drawn after it, and tested only against the level) showed through it as thin bright lines. Only with the alpha test on (the stencil's
		// case above), so a bare pixel (alpha 0) writes nothing. Its depth is pushed a hair away (a bias), so what lies on its very top (a cornice going on
		// from it) still draws over it.
		DWORD biasWas = 0, slopeBiasWas = 0, zFuncWas = D3DCMP_LESSEQUAL;

		if (stencil)
		{
			device->GetRenderState(D3DRS_DEPTHBIAS, &biasWas);
			device->GetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, &slopeBiasWas);
			float const bias = 0.00002f, slopeBias = 2.0f;   // the card takes these floats' bits as its DWORD settings
			DWORD biasBits = 0, slopeBiasBits = 0;
			static_assert(sizeof(DWORD) == sizeof(float), "a render state holds a float's bits");
			memcpy(&biasBits, &bias, sizeof(biasBits));
			memcpy(&slopeBiasBits, &slopeBias, sizeof(slopeBiasBits));
			device->SetRenderState(D3DRS_DEPTHBIAS, biasBits);
			device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, slopeBiasBits);
			ChangeZWriteEnable(ZWRITE_ENABLED);

			// FOR THE GROUND THE DEPTH TAKES EACH PIXEL ONCE, NOT THE STENCIL. The stencil let the first snow drawn on a pixel take it, near or far: the ground
			// is one mesh drawn in the map's order, so where snow farther off was drawn first, a nearer mound in front of it was left out and the far snow
			// showed through it (a pale ghost of a mound with the far horizon through it). With the ground writing its depth, a depth test of "nearer only"
			// keeps the nearest snow on each pixel, and where two pieces overlap at the same depth (the cells' 5 cm overlap) the second is left out as the
			// stencil did. The stencil goes back on for the passes after the ground (they clear it first).
			device->GetRenderState(D3DRS_ZFUNC, &zFuncWas);
			device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESS);
			device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		}

		// each map's own picture, to both of the snow's shaders (the pixel shader's stage 0 and the vertex shader's first sampler), read bilinearly and
		// held at its edges; the card's sampler settings are put back after
		DWORD const samplerStates[5] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV };
		DWORD const samplerWanted[5] = { D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP };
		// (and the trail map's, stage 1, and the fine open mask's, stage 2, read the same way)
		// (and the fine open mask's again as the vertex shader's second sampler, for the fine cut's corners, read by hand from its four nearest texels: by the nearest here)
		// (and the card's own depth, the pixel shader's stage 3 and the vertex shader's third sampler: 32-bit numbers, which a card may not blend, so by the
		// nearest; every shader reads its four nearest texels by hand anyway)
		// (and the card's cells picture, the pixel shader's stage 4 and the vertex shader's fourth sampler, the same way: the card's depth is read on the floor's own ground)
		// (and the water's flux, the pixel shader's stage 5, the same way: it is read by hand from its four nearest texels)
		// (and the waves bodies make in the water, the pixel shader's stage 6: by the nearest here, and blended where the card can, set where it is bound)
		int const samplerCount = 11;
		DWORD const samplers[samplerCount] = { 0, D3DVERTEXTEXTURESAMPLER0, 1, 2, D3DVERTEXTEXTURESAMPLER1, 3, D3DVERTEXTEXTURESAMPLER2, 4, D3DVERTEXTEXTURESAMPLER3, 5, 6 };
		DWORD samplerWas[samplerCount][5];

		for (int s = 0; s < samplerCount; s++)
		{
			for (int k = 0; k < 5; k++)
			{
				device->GetSamplerState(samplers[s], (D3DSAMPLERSTATETYPE)samplerStates[k], &samplerWas[s][k]);
				device->SetSamplerState(samplers[s], (D3DSAMPLERSTATETYPE)samplerStates[k], (s >= 4 && k < 2) ? D3DTEXF_POINT : samplerWanted[k]);
			}
		}

		// THE DEVELOPER TINT (snow_tint.h), to every layer's pixel shader in c30: x 1 when on, y z w its colour (each layer sets its own below)
		float const tintOn = (AvPxSnowTint_On() || AvPxSnowAlphaTest_On()) ? 1.0f : 0.0f;
		bool const snowAlphaTest = AvPxSnowAlphaTest_On();   // the alpha test (snow_tint.h): every pass flat pure blue, its alpha unchanged
		float const groundTint[4] = { snowAlphaTest ? 2.0f : tintOn, snowAlphaTest ? 0.0f : 0.15f, snowAlphaTest ? 0.0f : 0.3f, 1.0f };   // blue (floodSnowSnow.psh makes a steep floor orange and a footprint yellow; x 2, the alpha test: pure blue everywhere)
		device->SetPixelShaderConstantF(30, groundTint, 1);
		float const groundKind[4] = { 1.0f, 0.0f, 0.0f, 0.0f };   // floodSnowSnow.psh's Kind: the ground
		device->SetPixelShaderConstantF(2, groundKind, 1);
		// floodSnowSnow.psh's Trail: the trail map's low corner in world mm, 1 / its side in mm, and 1 to read it (0: no trail, nothing read)
		float trailPlace[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		if (trailReady)
		{
			FloodSnowTrailView const &t = *source->trail;
			trailPlace[0] = (float)t.originX;
			trailPlace[1] = (float)t.originZ;
			trailPlace[2] = 1.0f / ((float)t.size * (float)t.cellSize);
			trailPlace[3] = 1.0f;
		}

		float const trailSize[4] = { trailReady ? (float)source->trail->size : 1.0f, trailReady ? 1.0f / (float)source->trail->size : 1.0f, 0.0f, 0.0f };
		device->SetPixelShaderConstantF(3, trailPlace, 1);

		// (the ground has no doorway cut: it cut a hard hole round a roof's hatch, which counts as a door, that came and went as the eye moved, the
		// nearest 8 doorways only. The side snow keeps its own, walls only.)
		device->SetPixelShaderConstantF(5, trailSize, 1);   // floodSnowSnow.psh's TrailSize: its texels, to blend the four nearest by hand
		device->SetTexture(1, trailReady ? trailMap : NULL);

		// THE STENCIL'S COVER (snow_cover.h): asked for, and possible (a depth buffer with a stencil, the volumes on the card, their effect loaded)
		bool const skyVolumesReady = skyVolumeLayer.used >= 3 && source->skyVolumes && skyVolumesOnCard == source->skyVolumesVersion;
		bool const byStencil = AvPxSnowCover_Stencil() && source->snow && stencil && skyVolumesReady && d3d.skyVolumeEffect != kNullEffectID;

		if (AvPxSnowCover_Stencil() && source->snow && !byStencil && !toldNoStencilCover)
		{
			LogString(std::string("AvPx snow: the stencil's cover was asked for, but ") + (!stencil ? "the depth buffer has no stencil" : !skyVolumesReady ?
				"the sky's shadow volumes aren't made" : "floodSnowVolume.vsh/.psh didn't load") + ", so the maps decide where the snow lies");
			toldNoStencilCover = true;
		}

		// THE CARD'S MATERIAL (card_material.h): with water the ground pass draws the one water surface, and what is snow's alone is left out below (the wall coat, the
		// balls, the old flood layer's own drawing and its strips, the stream's curtains: DrawStream)
		bool const water = AvPxCardWater_On();
		// THE CUT'S COVER (snow_cover.h): asked for, and its ground on the card for this version of it. ON A WATER LEVEL that ground is the one water surface (no cut's
		// ground is built for water), so the gate is the surface's own layer on the card for this cut
		bool const cutGroundOnTheCard = cutGroundLayer.used >= 3 && source->cutGround && cutGroundOnCard == source->cutGroundVersion;
		bool const surfaceOnTheCard = waterSurfaceLayer.made && waterSurfaceLayer.used >= 3 && source->waterSurface && waterSurfaceOnCard == source->cutGroundVersion;
		bool const byCut = AvPxSnowCover_Cut() && source->snow && (water ? surfaceOnTheCard : cutGroundOnTheCard);
		// THE FRAME BEHIND THE WATER, for the floor's shake (above): filled just before the cut's ground is drawn in the normal view; none in every other case, and
		// the card then blends as before (floodSnowSnow.psh BehindOn c13, Behind at stage 7, the eye's across and down c14 and c15)
		IDirect3DTexture9 *behind = nullptr;
		float behindOn[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		float mirrorShare = 0.0f;   // how much of the sky's mirror is laid over the floor, 0 to 1 (card_material.h mirrorPercent)
		bool const flowView = water && AvPxCardView_Flow();   // -rendercardview=flow: the water's own texture, opaque, nothing else on it
		bool const motionView = water && AvPxCardView_Mode() == kAvPxCardViewMotion;   // -rendercardview=motion, or J's WATER MOTION place: the colour view's water is its flux, flat
		bool const chevronView = water && AvPxCardView_Mode() == kAvPxCardViewChevrons;   // -rendercardview=chevrons, or J's WATER MOTION CHEVRONS place: the motion view with a chevron a cell
		bool const onPictureView = water && AvPxCardView_Mode() == kAvPxCardViewOnPicture;   // -rendercardview=onpicture, or J's WATER MOTION ON THE PICTURE place: those two laid over the water in the normal view
		bool const speedView = water && AvPxCardView_Mode() == kAvPxCardViewSpeed;   // -rendercardview=speed: the colour view's water carries its speed in the blue
		AvPxCardMaterialNumbers const materialNumbers = AvPxCardMaterial_Numbers(AvPxCardMaterial_Now());

		if (AvPxSnowCover_Cut() && source->snow && !byCut && !toldNoCut)
		{
			LogString("AvPx snow: the cut was asked for, but its ground isn't made, so the maps decide where the snow lies");
			toldNoCut = true;
		}

		// THE BUILD-UP ON THE CARD, READ BY THE CUT'S GROUND (snow_card.h). When the card steps the snow, the cut's ground takes its
		// depth and its prints from the card's own pictures (AvPxSnowCard_Read, AvPxSnowCard_Trail) and none of the processor's: the depth at the pixel
		// shader's stage 3 and the vertex shader's third sampler (FineOn.w 1), the prints at stage 1 in the card's own millimetres (TrailSize.z 1). Nothing
		// is read back from the card. Each is taken only at the size the drawing expects (the map's cells; the trails' window), and the depth only when this
		// card's vertex shader can read 32-bit numbers; else the processor's, as before, and the log says why, once. (The card's depth is already carried
		// two cells under the cover, so the snow stands full up to the cut's edge.) The processor's own build-up still runs beside it, for the little map's check.
		IDirect3DTexture9 *cardDepth = byCut ? AvPxSnowCard_Read() : nullptr;
		IDirect3DTexture9 *cardTrail = byCut ? AvPxSnowCard_Trail() : nullptr;
		UINT cardDepthX = 0, cardDepthZ = 0;
		std::string cardNotRead;

		if (cardDepth && cardVertexReads == 0)
		{
			IDirect3D9 *direct3D = nullptr;
			D3DDEVICE_CREATION_PARAMETERS made;
			D3DDISPLAYMODE mode;
			bool const can = SUCCEEDED(device->GetDirect3D(&direct3D)) && direct3D && SUCCEEDED(device->GetCreationParameters(&made)) &&
			                 SUCCEEDED(device->GetDisplayMode(0, &mode)) &&
			                 SUCCEEDED(direct3D->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_QUERY_VERTEXTEXTURE, D3DRTYPE_TEXTURE, D3DFMT_R32F));

			if (direct3D)
			{
				direct3D->Release();
			}

			cardVertexReads = can ? 1 : -1;
		}

		if (cardDepth)
		{
			D3DSURFACE_DESC described;

			if (cardVertexReads < 0)
			{
				cardNotRead = "this card's vertex shader can't read its 32-bit pictures";
				cardDepth = nullptr;
			}
			else if (FAILED(cardDepth->GetLevelDesc(0, &described)))
			{
				cardNotRead = "its depth picture couldn't be described";
				cardDepth = nullptr;
			}
			else
			{
				cardDepthX = described.Width;
				cardDepthZ = described.Height;
			}
		}

		if (cardTrail)
		{
			D3DSURFACE_DESC described;
			FloodSnowTrailView const *const t = source->trail;
			bool const fits = t && t->size > 0 && t->cellSize > 0 && SUCCEEDED(cardTrail->GetLevelDesc(0, &described)) && described.Width == (UINT)t->size &&
			                  described.Height == (UINT)t->size;

			if (fits)
			{
				// the same window as the processor's prints; z 1: the card's millimetres as they are (the processor's are offset by 1000 in 16 bits)
				float const cardTrailPlace[4] = { (float)t->originX, (float)t->originZ, 1.0f / ((float)t->size * (float)t->cellSize), 1.0f };
				float const cardTrailSize[4] = { (float)t->size, 1.0f / (float)t->size, 1.0f, 0.0f };
				device->SetPixelShaderConstantF(3, cardTrailPlace, 1);
				device->SetPixelShaderConstantF(5, cardTrailSize, 1);
				device->SetTexture(1, cardTrail);
				device->SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_POINT);   // 32-bit numbers, by the nearest (put back with the others after)
				device->SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
			}
			else
			{
				cardNotRead += std::string(cardNotRead.empty() ? "" : "; ") + "its prints' picture isn't the trails' window's size";
				cardTrail = nullptr;
			}
		}

		if (!cardNotRead.empty() && !toldCardNotRead)
		{
			LogString("AvPx snow: the cut's ground reads the processor's snow, not the card's: " + cardNotRead + " (said once)");
			toldCardNotRead = true;
		}

		static bool toldCardRead = false;

		if ((cardDepth || cardTrail) && !toldCardRead)
		{
			LogString(std::string("AvPx snow: the cut's ground reads the card's own ") + (cardDepth ? "depth" : "") + (cardDepth && cardTrail ? " and " : "") +
				(cardTrail ? "prints" : "") + ", nothing read back (said once)");
			toldCardRead = true;
		}

		// Every map's ground, once (the stencil's way draws it more than once, with the card set between): its pictures, their sizes and the cover's mode
		auto const drawGround = [&]()
		{
			device->SetRenderState(D3DRS_CULLMODE, SnowCullValue(byCut, true));

			for (auto const &m : modules)
			{
				if (!m.second.map || !source->snow || m.first < 0 || m.first >= source->count)   // a run with rain only has no snow to draw
				{
					continue;
				}

				// floodSnowGround.vsh's MapSize: the picture's texels, so it blends the four nearest by hand (a card's vertex reads may be nearest only)
				FloodSnowModuleView const &view = source->modules[m.first];

				if (view.cellsX < 1 || view.cellsZ < 1)
				{
					continue;
				}

				float const mapSize[4] = { (float)view.cellsX, (float)view.cellsZ, 1.0f / (float)view.cellsX, 1.0f / (float)view.cellsZ };
				device->SetVertexShaderConstantF(8, mapSize, 1);
				device->SetPixelShaderConstantF(4, mapSize, 1);   // floodSnowSnow.psh's MapSize: it blends the same way
				// THE TALL PICTURE (water_tall.h): the card's depth, cells and flow hold every sheet, one under the other; CardRows (floodSnowGround.vsh c20, floodSnowSnow.psh c31) says where
				// this draw's sheet is in them: the map's cells along z, the sheet's first row (0: the ground under the sky), one over the rows, the rows. With one sheet that is the map's own size
				int const cardRowsAll = AvPxSnowCard_TallRows() > 0 ? AvPxSnowCard_TallRows() : view.cellsZ;
				float const cardRows[4] = { (float)view.cellsZ, 0.0f, 1.0f / (float)cardRowsAll, (float)cardRowsAll };
				device->SetVertexShaderConstantF(20, cardRows, 1);
				device->SetPixelShaderConstantF(31, cardRows, 1);

				// floodSnowSnow.psh's FineSize and FineOn: the fine open mask's texels, and 1 to read the snow's edge from it (0: from the picture's green).
				// When the stencil or the cut decides where the snow lies (FineOn.y 1), the maps don't: with the stencil the same samplers hold the taper
				// instead, when there is one (FineOn.z 1); with the cut, nothing (the corners' exact distance v thins the snow at its edges)
				const bool fine = m.second.openFine != nullptr && view.fine >= 1;
				const bool taper = byStencil && !byCut && fine && m.second.openTaper != nullptr;
				float const fineX = fine ? (float)(view.cellsX * view.fine) : 1.0f;
				float const fineZ = fine ? (float)(view.cellsZ * view.fine) : 1.0f;
				float const fineSize[4] = { fineX, fineZ, 1.0f / fineX, 1.0f / fineZ };
				// w: 1 when the depth is the card's own (the cut, above), at this map's size
				bool const depthFromCard = byCut && cardDepth && cardDepthX == (UINT)view.cellsX && cardDepthZ == (UINT)cardRowsAll;

				if (byCut && cardDepth && !depthFromCard && !toldCardNotRead)
				{
					LogString("AvPx snow: the cut's ground reads the processor's depth, not the card's: the card's picture is " + std::to_string(cardDepthX) + " x " +
						std::to_string(cardDepthZ) + ", the tall picture " + std::to_string(view.cellsX) + " x " + std::to_string(cardRowsAll) + " (said once)");
					toldCardNotRead = true;
				}

				float const fineOn[4] = { fine ? 1.0f : 0.0f, byCut ? 2.0f : (byStencil ? 1.0f : 0.0f), taper ? 1.0f : 0.0f, depthFromCard ? 1.0f : 0.0f };   // y: 2 the cut, 1 the stencil
				device->SetTexture(3, depthFromCard ? cardDepth : NULL);
				device->SetTexture(D3DVERTEXTEXTURESAMPLER2, depthFromCard ? cardDepth : NULL);
				// the card's cells too, so its depth is read on the floor's own ground (floodSnowGround.vsh: GroundRead c13, the vertex shader's fourth sampler; floodSnowSnow.psh: c8, stage 4)
				IDirect3DTexture9 *const groundCells = depthFromCard ? CardCellsThatFit(device, view.cellsX, cardRowsAll) : nullptr;
				float const groundRead[4] = { groundCells ? 1.0f : 0.0f, FloodSnow::kLiftOffFloor, (float)view.cellSize, 0.0f };
				device->SetTexture(4, groundCells);
				device->SetTexture(D3DVERTEXTEXTURESAMPLER3, groundCells);
				device->SetVertexShaderConstantF(13, groundRead, 1);
				device->SetPixelShaderConstantF(8, groundRead, 1);
				float const material[4] = { water ? 1.0f : 0.0f, materialNumbers.liftCap, materialNumbers.poolDepth, flowView ? 1.0f : (speedView ? 2.0f : (motionView ? 3.0f : (chevronView ? 4.0f : (onPictureView ? 5.0f : 0.0f)))) };   // w: 1 the flow view, 2 the speed view, 3 the motion view, 4 the motion view with chevrons, 5 those two over the real picture   // floodSnowGround.vsh c18, floodSnowSnow.psh c9
				device->SetVertexShaderConstantF(18, material, 1);
				device->SetPixelShaderConstantF(9, material, 1);
				// the frame behind the water and the eye's two ways on the screen, in the world (the view's first two lines: across, and down), for the floor's shake
				device->SetPixelShaderConstantF(13, behindOn, 1);
				float const eyeAcross[4] = { ViewMatrix[0], ViewMatrix[1], ViewMatrix[2], mirrorShare };   // (w: the mirror's share rides with it)
				// (and for the mirror, which reads the frame where the mirrored way lands on the screen: the way the eye looks, the view's third line, and the projection's
				// two scales, across and down; floodSnowSnow.psh EyeAhead c16)
				float const eyeDown[4] = { ViewMatrix[4], ViewMatrix[5], ViewMatrix[6], d3d.matProjection._22 };
				float const eyeAhead[4] = { ViewMatrix[8], ViewMatrix[9], ViewMatrix[10], d3d.matProjection._11 };
				device->SetPixelShaderConstantF(14, eyeAcross, 1);
				device->SetPixelShaderConstantF(15, eyeDown, 1);
				device->SetPixelShaderConstantF(16, eyeAhead, 1);
				// THE LIGHTS THAT GLINT ON THE WATER (water_glints.h; floodSnowSnow.psh GlintAt c17 to c20, GlintColour c21 to c24): this frame's, as the game put them
				// forward; every register is written each time, so a light that has burnt out glints no more (all 0: no light)
				float glintAt[kAvPxWaterMostGlints][4] = {}, glintColour[kAvPxWaterMostGlints][4] = {};
				std::vector<AvPxWaterGlint> const &glints = AvPxBuildUpCardInputs.glints;

				for (size_t g = 0; water && g < glints.size() && g < (size_t)kAvPxWaterMostGlints; g++)
				{
					glintAt[g][0] = glints[g].x;
					glintAt[g][1] = glints[g].y;
					glintAt[g][2] = glints[g].z;
					glintAt[g][3] = glints[g].reach;
					glintColour[g][0] = glints[g].r;
					glintColour[g][1] = glints[g].g;
					glintColour[g][2] = glints[g].b;
				}

				device->SetPixelShaderConstantF(17, &glintAt[0][0], kAvPxWaterMostGlints);
				device->SetPixelShaderConstantF(21, &glintColour[0][0], kAvPxWaterMostGlints);
				device->SetTexture(7, behind);
				device->SetSamplerState(7, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
				device->SetSamplerState(7, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
				device->SetSamplerState(7, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
				device->SetSamplerState(7, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
				device->SetSamplerState(7, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

				// the water's flow, for the speed (floodSnowSnow.psh: Flux at stage 5, FluxLook c10): the picture the card makes of it for the drawing (snowCardFlow.psh: each
				// cell's net outflow; a ghost's from the first sheet) when it has one at the tall picture's size, else none and the water is all still
				IDirect3DTexture9 *groundFlux = (water && depthFromCard) ? AvPxSnowCard_Flow() : nullptr;
				D3DSURFACE_DESC fluxSize;

				if (groundFlux && (FAILED(groundFlux->GetLevelDesc(0, &fluxSize)) || fluxSize.Width != (UINT)view.cellsX || fluxSize.Height != (UINT)cardRowsAll))
				{
					groundFlux = nullptr;
				}

				AvPxBuildUpCard const &cardInputs = AvPxBuildUpCardInputs;
				float const fluxLook[4] = { groundFlux ? 1.0f : 0.0f, cardInputs.stepSeconds > 0.0f ? cardInputs.cellMm / cardInputs.stepSeconds : 0.0f, cardInputs.movingMms, 0.0f };   // floodSnowSnow.psh's FluxLook c10; its fourth number is not read
				device->SetTexture(5, groundFlux);
				device->SetPixelShaderConstantF(10, fluxLook, 1);
				float const fluxMore[4] = { cardInputs.sheenFromMms, cardInputs.capMm, cardInputs.shallowCover, 0.0f };   // floodSnowSnow.psh's FluxMore c11: the sheen's own floor; the most water a cell holds; the shallowest water's cover
				device->SetPixelShaderConstantF(11, fluxMore, 1);
				// the waves bodies make in the water (floodSnowSnow.psh: BodyWaves at stage 6, WavesPlace c12): the card's fine picture round the player, blended between
				// texels where the card can; none without water or before its first step
				bool wavesSmooth = false, wavesInVertex = false;
				IDirect3DTexture9 *const groundWaves = (water && depthFromCard && cardInputs.wavesSize > 0) ? AvPxSnowCard_Waves(&wavesSmooth, &wavesInVertex) : nullptr;
				float const wavesSide = (float)cardInputs.wavesSize * (float)kAvPxTrailCell;
				float const wavesPlace[4] = { (float)cardInputs.wavesOriginX, (float)cardInputs.wavesOriginZ, groundWaves && wavesSide > 0.0f ? 1.0f / wavesSide : 0.0f, groundWaves ? 1.0f / (float)cardInputs.wavesSize : 0.0f };
				device->SetTexture(6, groundWaves);
				device->SetSamplerState(6, D3DSAMP_MINFILTER, wavesSmooth ? D3DTEXF_LINEAR : D3DTEXF_POINT);
				device->SetSamplerState(6, D3DSAMP_MAGFILTER, wavesSmooth ? D3DTEXF_LINEAR : D3DTEXF_POINT);
				device->SetPixelShaderConstantF(12, wavesPlace, 1);
				// and to the ground's corners, so the water's surface itself rises and falls with them (floodSnowGround.vsh: WavesPlace c19, read on the fine mask's vertex
				// sampler, which nothing reads with the cut: bound below); none where a vertex shader can't read the picture's format
				float const wavesPlaceVertex[4] = { wavesPlace[0], wavesPlace[1], (groundWaves && wavesInVertex) ? wavesPlace[2] : 0.0f, wavesPlace[3] };
				device->SetVertexShaderConstantF(19, wavesPlaceVertex, 1);
				// and the sheet they lie on, the player's, and its first row (c24, the same for the grounds a sheet and the one water surface): a corner takes the waves when
				// it is of that sheet, or where its water stands at that sheet's water's level at its cell, the same pool through a doorway (snowPools.fxh WaterWavesHere,
				// WaterSameLevelAs); a floor over or under the player's does not rise and fall with them
				int const wavesSheetNow = AvPxSnowCard_WavesSheet(), wavesFirstRow = AvPxTall_FirstRow(view.cellsZ, AvPxSnowCard_SheetsReady(), wavesSheetNow);
				float const wavesOn[4] = { (float)wavesSheetNow, wavesFirstRow >= 0 ? (float)wavesFirstRow : 0.0f, 0.0f, 0.0f };
				device->SetVertexShaderConstantF(24, wavesOn, 1);

				if (water)
				{
					// said when it really draws (the card has stepped, so its depth is there), and if after 120 frames it still is not, why not: the first frame has no card depth yet
					static bool toldWater = false, toldWaiting = false, toldSpeed = false;

					if (speedView && depthFromCard && !toldSpeed)
					{
						toldSpeed = true;
						LogString("AvPx card material: in the speed view (-rendercardview=speed) the colour view's water blue carries the SPEED, 64 + 191 x log2(1 + mm/s) / log2(10001) with the speed held to 0..10000 mm/s, not the depth (said once)");
					}
					static int framesWaiting = 0;

					if (depthFromCard && !toldWater)
					{
						toldWater = true;
						LogString(std::string("AvPx card material: the ground draws the card's field as WATER (a flat film up to ") + std::to_string((int)materialNumbers.liftCap) + " mm, pools over " + std::to_string((int)materialNumbers.poolDepth) +
						          " mm, dark and glossy, seen through; " + (groundFlux ? "running water read from the flux" : "NO flux here: all still") + "); left out for water: the wall coat, the balls, the stream, the prints, the old flood layer's drawing and its strips (said once)");
					}
					else if (!depthFromCard && !toldWaiting && ++framesWaiting >= 120)
					{
						toldWaiting = true;
						LogString(std::string("AvPx card material: water: after 120 frames the card's depth is still not read on this map, so nothing shows: the cut's ground is ") + (byCut ? "on the card" : "NOT on the card") + ", the card's depth picture is " +
						          (cardDepth ? "there" : "NOT there") + " (" + std::to_string(cardDepthX) + " x " + std::to_string(cardDepthZ) + " texels, the map " + std::to_string(view.cellsX) + " x " + std::to_string(view.cellsZ) + ") (said once)");
					}
				}
				IDirect3DTexture9 *const finePicture = taper ? m.second.openTaper : (fine ? m.second.openFine : NULL);
				device->SetPixelShaderConstantF(6, fineSize, 1);
				device->SetPixelShaderConstantF(7, fineOn, 1);
				device->SetTexture(2, finePicture);
				device->SetVertexShaderConstantF(9, fineSize, 1);   // floodSnowGround.vsh's FineSize and FineOn, and the same picture as its second sampler
				device->SetVertexShaderConstantF(10, fineOn, 1);
				// floodSnowGround.vsh's Pools: the widest a piece of the cut can be (its grid cell's diagonal, so -rendersnowcutsize keeps it right). A corner
				// is lifted only that far inside a pool's outline, so its triangles lie inside the outline drawn at each pixel (the gate there says why)
				float const pools[4] = { FloodSnow::Grid().cell * 1.42f, 0.0f, 0.0f, 0.0f };
				device->SetVertexShaderConstantF(12, pools, 1);
				device->SetTexture(D3DVERTEXTEXTURESAMPLER1, (groundWaves && wavesInVertex) ? groundWaves : finePicture);   // (water: the waves bodies make, above)

				device->SetTexture(0, m.second.map);
				device->SetTexture(D3DVERTEXTEXTURESAMPLER0, m.second.map);

				if (!AvPxSnowPassOn(kSnowPassGround))
				{
					break;   // left out for a look (-rendersnowoff=ground)
				}

				if (water)
				{
					// ON A WATER LEVEL THE ONE SURFACE IS THE ONLY WATER. With the cut put off (a developer's view key can, while the level plays) or the surface not on the
					// card (not made, refused by a cap, or the card would not take it), no water is drawn here, and never the map's own older ground below; said once, with why
					if (!byCut)
					{
						static bool toldNoWater = false;

						if (!toldNoWater)
						{
							toldNoWater = true;
							LogString(std::string("AvPx water surface: no water is drawn: ") + (!AvPxSnowCover_Cut() ? "the cut is put off, and the one surface is the cut's"
								: (!waterSurfaceLayer.made ? "the one surface is not on the card (not made, refused by a cap, or the card would not take it)" : "the one surface is not on the card for this cut")) + " (said once)");
						}

						break;   // (no water is drawn: the cut is off, or the surface is not on the card)
					}

					// THE ONE WATER SURFACE, A WATER LEVEL'S ONLY WATER: every floor in one mesh, a record beside each corner (flood_snow_view.h), drawn by its own shaders
					// (waterSurface.vsh / .psh) when the card has what its corners read. Nothing else of the water is drawn: no cut's ground is built for it, and the frames at
					// a level's start before the surface's pictures are the card's size draw no water (counted, and said when it first draws). A corner names the places it
					// reads, so no sheet's rows are set here. The shaders keep the ground's own registers, so what this pass has sent stays as it is; three settings are the
					// surface's own (c21 the tall pictures' size and the rows a sheet, c22 the map's place, c23 the step's numbers for the water on a face), its first vertex
					// sampler is the flux, and the records are the second stream
					IDirect3DTexture9 *const surfaceFlux = depthFromCard ? AvPxSnowCard_Flux() : nullptr;
					D3DSURFACE_DESC surfaceFluxSize;
					bool const surfaceReady = surfaceFlux && groundCells && waterSurfaceLayer.made && waterSurfaceLayer.used >= 3 && waterSurfaceRecords
						&& waterSurfaceOnCard == source->cutGroundVersion && d3d.waterSurfaceEffect != kNullEffectID && d3d.waterSurfaceDecl && view.cellsX >= 1 && view.cellsZ >= 1
						&& cardRowsAll >= 1 && SUCCEEDED(surfaceFlux->GetLevelDesc(0, &surfaceFluxSize)) && surfaceFluxSize.Width == (UINT)view.cellsX
						&& surfaceFluxSize.Height == (UINT)cardRowsAll;

					if (surfaceReady && d3d.waterSurfaceDecl->Set())
					{
						float const tallSize[4] = { 1.0f / (float)view.cellsX, 1.0f / (float)cardRowsAll, (float)(view.cellsZ + 1), AvPxSnowCard_ReadCarriesSides() ? 1.0f : 0.0f };   // (the rows a sheet: the map's cells along z and the empty row; w whether the read picture carries how shut each side is: waterSurface.vsh)
						float const surfaceMapPlace[4] = { (float)view.originX, (float)view.originZ, (float)view.cellSize, 0.0f };
						float const film[4] = { cardInputs.stepSeconds, cardInputs.fluxRoughness, cardInputs.fluxSpeedCap, 0.0f };
						static bool toldSurface = false, toldWaited = false;

						d3d.effectSystem->SetActive(d3d.waterSurfaceEffect);
						device->SetVertexShaderConstantF(21, tallSize, 1);
						device->SetVertexShaderConstantF(22, surfaceMapPlace, 1);
						device->SetVertexShaderConstantF(23, film, 1);
						device->SetTexture(D3DVERTEXTEXTURESAMPLER0, surfaceFlux);

						if (SUCCEEDED(device->SetStreamSource(1, waterSurfaceRecords, 0, sizeof(FloodSnowWaterCorner))))
						{
							Draw(device, waterSurfaceLayer);
						}

						// (everything put back for what this pass draws next: no second stream, the map as the first vertex sampler, the ground's own corners and shaders)
						device->SetStreamSource(1, NULL, 0, 0);
						device->SetTexture(D3DVERTEXTEXTURESAMPLER0, m.second.map);
						d3d.floodSnowDecl->Set();
						d3d.effectSystem->SetActive(d3d.groundSnowEffect);

						if (!toldWaited)
						{
							toldWaited = true;
							LogString("AvPx water surface: first drawn after " + std::to_string(surfaceFramesWaiting) + " frames of the level in which it was made but its pictures were not yet the card's size (" +
							          "those frames drew no water; said once)");
						}

						if (!toldSurface)
						{
							toldSurface = true;
							LogString("AvPx water surface: ALL the water is drawn as ONE mesh by its own shaders (" + std::to_string(TrianglesOf(waterSurfaceLayer)) + " triangles in one draw), each corner reading the places it names; the grounds a sheet are not drawn (said once)");
						}

						TellPassOnce(kSnowPassGround, TrianglesOf(waterSurfaceLayer), "the ONE water surface: every floor of the level in one mesh, its water read at each corner from the places the corner names");
					}
					else
					{
						// (a frame at the level's start in which the one surface is made but cannot be drawn yet, its pictures not yet the card's size: no water is drawn in
						// it; counted, and said when the surface first draws, so the start's measure knows how many)
						surfaceFramesWaiting++;
					}

					break;   // (the water has no other draw)
				}

				if (byCut)
				{
					// (a developer's word draws one sheet's water alone: card_material.h AvPxCardView_OnlySheet; only with water, never the snow)
					int const onlySheet = water ? AvPxCardView_OnlySheet() : -1;

					if (onlySheet < 0 || onlySheet == 0)
					{
						Draw(device, cutGroundLayer);   // the cut's one ground for the whole level, on the level's map (the first)
					}

					// THE GROUND UNDER COVER (water under cover: water_under_cover.h), right after it and through the same shaders: the second sheet's ground with the SAME THREE
					// PICTURES (the tall picture, water_tall.h: its depth at the pixels' stage 3 and the corners' third sampler, its cells at stage 4 and the fourth, its flux at stage 5)
					// read from the SECOND SHEET's rows: CardRows.y is its first row (the map's cells along z + 1). The same place on the map names the same cell in each sheet.
					// THE BODIES' WAVES ARE THE SAME PICTURE FOR BOTH SHEETS (2026-12-23). Until now the ground under cover was drawn with no waves
					// (their place's size sent 0), so wherever the two sheets meet the open sheet's edge rose and fell with every wave and the covered sheet's stayed:
					// the surface tore along the line whenever a body moved nearby. The picture is one, laid round the player by the world's x and z, so a corner of
					// either sheet on the line reads the same rise: the stage and the two constants are left as the first sheet's draw set them. (The waves themselves
					// are still made from the first sheet's water alone: a body walking under cover makes none yet.)
					// EACH LATER SHEET, by its range of the one layer, with ITS rows of the tall picture: the sheet's first row is water_tall.h's, and it is drawn only when the card has that
					// sheet this frame (its pictures are as tall as the sheets lie) and the picture is tall enough for it
					static bool toldUnder[kAvPxTallMostSheets] = {};
					int const sheetsReady = AvPxSnowCard_SheetsReady();

					for (int sheet = 1; water && depthFromCard && underGroundLayer.made && underGroundLayer.used >= 3 && underGroundOnCard == source->cutGroundVersion && source->underSheets
						&& sheet < source->underSheetCount && sheet < kAvPxTallMostSheets; sheet++)
					{
						int const firstRow = AvPxTall_FirstRow(view.cellsZ, sheetsReady, sheet);
						FloodSnowSheetRange const range = source->underSheets[sheet];

						if (!(onlySheet < 0 || onlySheet == sheet) || range.indexCount < 3 || sheetsReady <= sheet || !groundCells || firstRow < 0 || cardRowsAll < firstRow + view.cellsZ)
						{
							continue;
						}

						float const underCardRows[4] = { (float)view.cellsZ, (float)firstRow, cardRows[2], cardRows[3] };
						IDirect3DTexture9 *const underFlux = groundFlux;
						float const underFluxLook[4] = { underFlux ? 1.0f : 0.0f, fluxLook[1], fluxLook[2], 0.0f };

						device->SetVertexShaderConstantF(20, underCardRows, 1);
						device->SetPixelShaderConstantF(31, underCardRows, 1);
						device->SetPixelShaderConstantF(10, underFluxLook, 1);
						// (the depth read's rule for a floor standing over its cell's ground: snowPools.fxh ReadCardDepthOnGround, use 2: under cover a cell's
						// other floors are laid too, and a rail's top is wet only by what stands over it)
						float const underGroundRead[4] = { 2.0f, groundRead[1], groundRead[2], groundRead[3] };
						device->SetVertexShaderConstantF(13, underGroundRead, 1);
						device->SetPixelShaderConstantF(8, underGroundRead, 1);
						DrawRange(device, underGroundLayer, range.firstIndex, range.indexCount);
						device->SetVertexShaderConstantF(13, groundRead, 1);
						device->SetPixelShaderConstantF(8, groundRead, 1);
						// (put back for whatever the ground's shader draws next with these: the first sheet's rows; the pictures are the same ones)
						device->SetVertexShaderConstantF(20, cardRows, 1);
						device->SetPixelShaderConstantF(31, cardRows, 1);
						device->SetPixelShaderConstantF(10, fluxLook, 1);

						if (!toldUnder[sheet])
						{
							toldUnder[sheet] = true;
							LogString(std::string("AvPx under cover: the ") + (sheet == 1 ? std::string("second sheet's") : "sheet number " + std::to_string(sheet + 1) + "'s") + " ground is drawn (" + std::to_string(range.indexCount / 3)
								+ " triangles), reading the tall picture's " + (sheet == 1 ? std::string("second") : "number " + std::to_string(sheet + 1)) + " sheet: its depth, cells"
								+ std::string(underFlux ? " and flux" : " (no flux: all still)") + " (said once)");
						}
					}
					TellPassOnce(kSnowPassGround, TrianglesOf(cutGroundLayer), std::string("the CUT's one mesh (each corner's exact distance to the edge); its depth from ") +
						(depthFromCard ? "the card's own picture" : "the 1 m map's open cells") + "; its prints from " + (cardTrail ? "the card's" : "the processor's trail map") +
						"; its light from the 1 m map (blue)");
					break;
				}

				Draw(device, m.second.snow);
				TellPassOnce(kSnowPassGround, TrianglesOf(m.second.snow), std::string("each map's own ground (1 m cells grown 5 cm); depth, open and light from the 1 m map") +
					(fine ? ", its edge from the 25 cm mask" : "") + (byStencil ? ", where from the stencil" : ""));
			}

			device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);   // everything after the ground is drawn uncut, as before
		};

		if (!byStencil && byCut)
		{
			// WITH THE CUT THE GROUND IS A PLAIN OPAQUE PASS (floodSnowSnow.psh says why): blending and the alpha test off, its depth written, each one put
			// back after as it was (the game's own record of them stays true)
			// NO DEPTH BIAS EITHER: the bias pushed the snow's depth back so a cornice on its top drew over it (the cornices are off), and its slope-scaled
			// part pushed a grazing front face back by up to two pixels' worth of its depth, so the sheet's back face just behind a crest or a groove's wall
			// won the depth test there: a green line one or two pixels wide. The vertex shader's pull toward the eye keeps it off the floor far away
			DWORD blendWas = TRUE, testWas = FALSE, zWriteWas = TRUE, biasWasHere = 0, slopeWasHere = 0;
			device->GetRenderState(D3DRS_ALPHABLENDENABLE, &blendWas);
			device->GetRenderState(D3DRS_ALPHATESTENABLE, &testWas);
			device->GetRenderState(D3DRS_ZWRITEENABLE, &zWriteWas);
			device->GetRenderState(D3DRS_DEPTHBIAS, &biasWasHere);
			device->GetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, &slopeWasHere);
			// WATER is seen through in the normal view (floodSnowSnow.psh gives it an alpha): its blending is on with the factors ChangeTranslucencyMode(TRANSLUCENCY_NORMAL) set at the pass's start (SRCALPHA, INVSRCALPHA); in the colour views (the alpha test, the tint)
			// it is solid like the snow. Everything else here is as the snow's: no alpha test, the depth written, no bias
			device->SetRenderState(D3DRS_ALPHABLENDENABLE, (water && !snowAlphaTest && !AvPxSnowTint_On() && !flowView) ? TRUE : FALSE);
			device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
			device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
			device->SetRenderState(D3DRS_DEPTHBIAS, 0);
			device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);

			// THE FLOOR SHAKES THROUGH MOVING WATER: where the water is seen through (the same test as its blending, above) and a shake is asked for, the frame as it
			// stands now is copied for the water's shader. The size sent is the word's pixels on a frame 1080 high, so the look is the same on any screen
			// THE SKY ON TOP (the same shader): its mirror laid over that floor; either of the two asks for the copy
			double const shakePixels = AvPxCardMaterial_Shake(AvPxCardMaterial_Now());
			double const mirrorPercent = AvPxCardMaterial_Mirror(AvPxCardMaterial_Now());

			if (water && !snowAlphaTest && !AvPxSnowTint_On() && !flowView && (shakePixels > 0.0 || mirrorPercent > 0.0))
			{
				UINT frameWidth = 0, frameHeight = 0;

				behind = CopyTheFrameBehind(device, &frameWidth, &frameHeight);

				if (behind)
				{
					behindOn[0] = 1.0f;
					behindOn[1] = 1.0f / (float)frameWidth;
					behindOn[2] = 1.0f / (float)frameHeight;
					behindOn[3] = (float)(shakePixels * (double)frameHeight / 1080.0);
					mirrorShare = (float)(mirrorPercent / 100.0);
				}
			}

			drawGround();   // the cut's ground (and with it each door's own), opaque
			device->SetTexture(7, NULL);   // (the copy is held by no stage after its draw, so a reset can let it go)
			behind = nullptr;
			behindOn[0] = 0.0f;
			mirrorShare = 0.0f;
			device->SetPixelShaderConstantF(13, behindOn, 1);   // (and the switch is off for whatever is drawn with this shader next)
			device->SetRenderState(D3DRS_ALPHABLENDENABLE, blendWas);
			device->SetRenderState(D3DRS_ALPHATESTENABLE, testWas);
			device->SetRenderState(D3DRS_ZWRITEENABLE, zWriteWas);
			device->SetRenderState(D3DRS_DEPTHBIAS, biasWasHere);
			device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, slopeWasHere);
		}
		else if (!byStencil)
		{
			drawGround();   // the maps decide where the snow lies, as before
		}
		else
		{
			// THE STENCIL DECIDES WHERE THE SNOW LIES, in three steps, each pixel exact at any polygon:
			// 1. the ground's snow writes only its depth (no colour), the nearest on each pixel;
			// 2. the sky's shadow volumes (closed prisms pushed straight down from the level's polygons) are counted into the cleared stencil where they lie
			//    behind that depth (z-fail: a prism's far side behind adds one, its near side behind takes one away), so a snow pixel inside one counts 1 or
			//    more and one outside counts 0, wherever the eye is (the toy shadows' way, d3d_render.cpp);
			// 3. the ground's snow is drawn again, in colour, only on its own depth and only where the count is 0: under the open sky.
			// With the tint on, a 4th draw shows the covered snow in purple (where the count isn't 0), so the cut can be seen.
			DWORD colourWritesWas = 0xF, stencilFuncWas = D3DCMP_EQUAL, stencilPassWas = D3DSTENCILOP_INCRSAT, stencilZFailWas = D3DSTENCILOP_KEEP;
			device->GetRenderState(D3DRS_COLORWRITEENABLE, &colourWritesWas);
			device->GetRenderState(D3DRS_STENCILFUNC, &stencilFuncWas);
			device->GetRenderState(D3DRS_STENCILPASS, &stencilPassWas);
			device->GetRenderState(D3DRS_STENCILZFAIL, &stencilZFailWas);

			// 1. depth only
			device->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
			drawGround();

			// 2. the volumes, counted (the card's colour still off, the depth only read)
			d3d.effectSystem->SetActive(d3d.skyVolumeEffect);
			device->SetVertexShaderConstantF(0, ViewMatrix, 3);
			device->SetVertexShaderConstantF(3, (const float *)&down, 4);
			device->SetVertexShaderConstantF(7, camera, 1);
			ChangeZWriteEnable(ZWRITE_DISABLED);
			device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
			device->Clear(0, NULL, D3DCLEAR_STENCIL, 0, 1.0f, 0);
			device->SetRenderState(D3DRS_STENCILENABLE, TRUE);
			device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
			device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			device->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);

			D3DCAPS9 caps;
			bool const twoSided = SUCCEEDED(device->GetDeviceCaps(&caps)) && (caps.StencilCaps & D3DSTENCILCAPS_TWOSIDED) != 0;

			if (twoSided)
			{
				// one draw: a far side (seen from behind, counter-clockwise) adds one where it's hidden, a near side takes one away
				device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
				device->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, TRUE);
				device->SetRenderState(D3DRS_CCW_STENCILFUNC, D3DCMP_ALWAYS);
				device->SetRenderState(D3DRS_CCW_STENCILFAIL, D3DSTENCILOP_KEEP);
				device->SetRenderState(D3DRS_CCW_STENCILPASS, D3DSTENCILOP_KEEP);
				device->SetRenderState(D3DRS_CCW_STENCILZFAIL, D3DSTENCILOP_INCR);
				device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_DECR);
				Draw(device, skyVolumeLayer);
				device->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, FALSE);
			}
			else
			{
				// two draws, the far sides then the near sides
				device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
				device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_INCR);
				Draw(device, skyVolumeLayer);
				device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
				device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_DECR);
				Draw(device, skyVolumeLayer);
			}

			device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

			// 3. the colour, on the ground's own depth, where the count is 0
			d3d.effectSystem->SetActive(d3d.groundSnowEffect);
			device->SetVertexShaderConstantF(0, ViewMatrix, 3);
			device->SetVertexShaderConstantF(3, (const float *)&down, 4);
			device->SetVertexShaderConstantF(7, camera, 1);
			device->SetRenderState(D3DRS_COLORWRITEENABLE, colourWritesWas);
			device->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
			device->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
			device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			device->SetRenderState(D3DRS_STENCILREF, 0);
			drawGround();

			// 4. the tint's purple on the covered snow
			if (AvPxSnowTint_On() && !AvPxSnowAlphaTest_On())
			{
				float const coveredTint[4] = { 1.0f, 0.6f, 0.2f, 1.0f };   // purple: snow the sky's shadow volumes cut away
				device->SetPixelShaderConstantF(30, coveredTint, 1);
				device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
				drawGround();
				device->SetPixelShaderConstantF(30, groundTint, 1);
			}

			// the card as the passes after the ground want it (the depth writes are put back just below)
			device->SetRenderState(D3DRS_STENCILFUNC, stencilFuncWas);
			device->SetRenderState(D3DRS_STENCILPASS, stencilPassWas);
			device->SetRenderState(D3DRS_STENCILZFAIL, stencilZFailWas);
			device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESS);
			ChangeZWriteEnable(ZWRITE_ENABLED);
		}

		// the ground's snow back to writing no depth (the passes after it draw as before), and the bias it had put back
		if (stencil)
		{
			ChangeZWriteEnable(ZWRITE_DISABLED);
			device->SetRenderState(D3DRS_DEPTHBIAS, biasWas);
			device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, slopeBiasWas);
			device->SetRenderState(D3DRS_ZFUNC, zFuncWas);
			device->SetRenderState(D3DRS_STENCILENABLE, TRUE);   // for the passes after the ground, as before (each clears it first)
		}

		// THE CORNICES (flood_snow_view.h BuildSnowDrapes): a rounded overhang of snow over the roofs' and ledges' edges, going on from the ground's own snow,
		// drawn after the ground with the same picture, by the cornice's own vertex shader (the curve and its normals) and pixel shader (the light, and the
		// ragged underside). A pass of its own: the stencil is cleared for it, as for the walls, so snow on the ground far behind a lip never cuts holes in it;
		// two cornices where lips meet still take each pixel once.
		if (kDrawDrapes && source->snow && d3d.drapeEffect != kNullEffectID)
		{
			if (stencil)
			{
				device->Clear(0, NULL, D3DCLEAR_STENCIL, 0, 1.0f, 0);
			}

			d3d.effectSystem->SetActive(d3d.drapeEffect);
			float const corniceTint[4] = { tintOn, snowAlphaTest ? 0.0f : 1.0f, snowAlphaTest ? 0.0f : 0.15f, snowAlphaTest ? 1.0f : 0.15f };   // red
			device->SetPixelShaderConstantF(30, corniceTint, 1);
			device->SetVertexShaderConstantF(0, ViewMatrix, 3);
			device->SetVertexShaderConstantF(3, (const float *)&down, 4);
			device->SetVertexShaderConstantF(7, camera, 1);
			device->SetPixelShaderConstantF(0, clock, 1);
			device->SetPixelShaderConstantF(1, eye, 1);

			// The cornice goes on from the ground's snow top and lies over it for a quarter of a metre, but the ground is a mesh of 1 m cells that rises and falls linearly
			// between its corners, while the cornice follows the snow's exact height, so the two cross each other by a few centimetres and the ground (which writes its
			// depth) cuts the cornice's back into a row of fine ticks. So the cornice is pulled a hair toward the eye (a negative bias, twice what the ground is pushed away
			// by), and wins where they cross; the card takes these floats' bits as its DWORD settings.
			DWORD cornBiasWas = 0, cornSlopeWas = 0;
			device->GetRenderState(D3DRS_DEPTHBIAS, &cornBiasWas);
			device->GetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, &cornSlopeWas);
			float const cornBias = -0.00004f, cornSlope = -4.0f;
			DWORD cornBiasBits = 0, cornSlopeBits = 0;
			memcpy(&cornBiasBits, &cornBias, sizeof(cornBiasBits));
			memcpy(&cornSlopeBits, &cornSlope, sizeof(cornSlopeBits));
			device->SetRenderState(D3DRS_DEPTHBIAS, cornBiasBits);
			device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, cornSlopeBits);

			for (auto const &m : modules)
			{
				if (!m.second.map || m.second.drapes.used < 3 || m.first < 0 || m.first >= source->count)
				{
					continue;
				}

				// floodSnowCornice.vsh's MapPlace: where this map lies, so the cornice reads the ground's snow at its own corners
				FloodSnowModuleView const &view = source->modules[m.first];

				if (view.cellSize <= 0 || view.cellsX < 1 || view.cellsZ < 1)
				{
					continue;
				}

				float const mapPlace[4] = { (float)view.originX, (float)view.originZ, 1.0f / ((float)view.cellsX * (float)view.cellSize),
					1.0f / ((float)view.cellsZ * (float)view.cellSize) };
				float const mapSize[4] = { (float)view.cellsX, (float)view.cellsZ, 1.0f / (float)view.cellsX, 1.0f / (float)view.cellsZ };
				device->SetVertexShaderConstantF(8, mapPlace, 1);
				device->SetVertexShaderConstantF(9, mapSize, 1);
				device->SetPixelShaderConstantF(4, mapSize, 1);
				device->SetTexture(0, m.second.map);
				device->SetTexture(D3DVERTEXTEXTURESAMPLER0, m.second.map);
				Draw(device, m.second.drapes);
			}

			device->SetRenderState(D3DRS_DEPTHBIAS, cornBiasWas);
			device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, cornSlopeWas);
		}

		// THE SIDE SNOW (2026-12-22): on the walls and steep faces themselves, per pixel (floodSnowWall.psh), from the snow lying in front of each in the
		// same picture, so it grows with the ground's and nothing is remade. Each pixel takes it once (the stencil, cleared again for it)
		if (source->snow && !water && d3d.wallSnowEffect != kNullEffectID && wallSnow.used > 2 && AvPxSnowPassOn(kSnowPassWalls))
		{
			if (stencil)
			{
				device->Clear(0, NULL, D3DCLEAR_STENCIL, 0, 1.0f, 0);
			}

			d3d.effectSystem->SetActive(d3d.wallSnowEffect);
			float const wallTint[4] = { snowAlphaTest ? 2.0f : tintOn, snowAlphaTest ? 0.0f : 0.1f, snowAlphaTest ? 0.0f : 0.9f, snowAlphaTest ? 1.0f : 0.1f };   // green
			device->SetPixelShaderConstantF(30, wallTint, 1);
			float const wallCut[4] = { byCut ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };   // floodSnowWall.psh's Cut: with the cut the side snow is solid, and not stepped by the 1 m map's green
			device->SetPixelShaderConstantF(21, wallCut, 1);
			device->SetVertexShaderConstantF(0, ViewMatrix, 3);
			device->SetVertexShaderConstantF(3, (const float *)&down, 4);
			device->SetVertexShaderConstantF(7, camera, 1);
			device->SetPixelShaderConstantF(0, clock, 1);
			device->SetPixelShaderConstantF(1, eye, 1);

			// THE DOORWAYS NEAREST THE EYE (up to 8): their boxes to the pixel shader (c4 on, two a box: its low corner with 1 for in use, its high
			// corner), which cuts the side snow away inside them; a box not in use has 0 there
			{
				float boxes[16][4] = {};
				int picked[8];
				int pickedCount = 0;

				for (int k = 0; k < source->doorBoxCount && source->doorBoxes; k++)
				{
					FloodSnowDoorBoxView const &b = source->doorBoxes[k];
					float const dx = 0.5f * (b.x0 + b.x1) - camera[0], dy = 0.5f * (b.y0 + b.y1) - camera[1], dz = 0.5f * (b.z0 + b.z1) - camera[2];
					float const howFar = dx * dx + dy * dy + dz * dz;
					int at = pickedCount < 8 ? pickedCount++ : -1;

					if (at < 0)
					{
						// the farthest picked one gives way to a nearer one
						int farthest = 0;
						float farthestDistance = -1.0f;

						for (int q = 0; q < 8; q++)
						{
							FloodSnowDoorBoxView const &o = source->doorBoxes[picked[q]];
							float const ox = 0.5f * (o.x0 + o.x1) - camera[0], oy = 0.5f * (o.y0 + o.y1) - camera[1], oz = 0.5f * (o.z0 + o.z1) - camera[2];
							float const od = ox * ox + oy * oy + oz * oz;

							if (od > farthestDistance)
							{
								farthestDistance = od;
								farthest = q;
							}
						}

						at = howFar < farthestDistance ? farthest : -1;
					}

					if (at >= 0)
					{
						picked[at] = k;
					}
				}

				for (int q = 0; q < pickedCount; q++)
				{
					FloodSnowDoorBoxView const &b = source->doorBoxes[picked[q]];
					boxes[2 * q][0] = b.x0;
					boxes[2 * q][1] = b.y0;
					boxes[2 * q][2] = b.z0;
					boxes[2 * q][3] = 1.0f;
					boxes[2 * q + 1][0] = b.x1;
					boxes[2 * q + 1][1] = b.y1;
					boxes[2 * q + 1][2] = b.z1;
				}

				device->SetPixelShaderConstantF(4, &boxes[0][0], 16);
			}

			// one map for the whole level: the first module's picture (the walls' places in it are that map's)
			for (auto const &m : modules)
			{
				if (!m.second.map)
				{
					continue;
				}

				// the picture's size, for the shader's own blend of the four nearest texels (c20: texels across and along, and one over each); the card
				// does not filter a 16-bit picture
				// THE SAME DEPTH AND POOLS AS THE GROUND (floodSnowWall.psh): the card's own depth when the ground reads it for this map (the same test as
				// the ground's, above), and the ground's gate width, so the side snow works out the ground's pools and top with the ground's own sums
				// (c23, MapPlace: the map's corner in the world and 1 over its width and length in mm, so the shader reads the ground at the pixel's own place,
				// the face's foot line, where the ground's corners there read it; all 0 when the map has no size, which reads its first texel)
				bool wallDepthFromCard = false;
				float wallMapPlace[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

				if (m.first >= 0 && m.first < source->count)
				{
					FloodSnowModuleView const &mv = source->modules[m.first];
					float const texels[4] = { (float)mv.cellsX, (float)mv.cellsZ, mv.cellsX > 0 ? 1.0f / mv.cellsX : 0.0f, mv.cellsZ > 0 ? 1.0f / mv.cellsZ : 0.0f };
					device->SetPixelShaderConstantF(20, texels, 1);
					int const wallRowsAll = AvPxSnowCard_TallRows() > 0 ? AvPxSnowCard_TallRows() : mv.cellsZ;
					wallDepthFromCard = byCut && cardDepth && cardDepthX == (UINT)mv.cellsX && cardDepthZ == (UINT)wallRowsAll;
					// floodSnowWall.psh's CardRows (c31, as floodSnowSnow.psh's, because c26 and c27 are the lamp's; snowPools.fxh CardUvOf): the walls read the first sheet, whose rows start at 0 on the tall picture
					float const wallCardRows[4] = { (float)mv.cellsZ, 0.0f, mv.cellsZ > 0 ? 1.0f / (float)wallRowsAll : 0.0f, (float)wallRowsAll };
					device->SetPixelShaderConstantF(31, wallCardRows, 1);

					if (mv.cellsX > 0 && mv.cellsZ > 0 && mv.cellSize > 0)
					{
						wallMapPlace[0] = (float)mv.originX;
						wallMapPlace[1] = (float)mv.originZ;
						wallMapPlace[2] = 1.0f / ((float)mv.cellsX * (float)mv.cellSize);
						wallMapPlace[3] = 1.0f / ((float)mv.cellsZ * (float)mv.cellSize);
					}
				}

				device->SetPixelShaderConstantF(23, wallMapPlace, 1);

				float const wallDepth[4] = { byCut ? 1.0f : 0.0f, wallDepthFromCard ? 1.0f : 0.0f, 0.0f, 0.0f };   // floodSnowWall.psh's Cut: x the cut, y the card's depth
				device->SetPixelShaderConstantF(21, wallDepth, 1);
				float const wallPools[4] = { FloodSnow::Grid().cell * 1.42f, 0.0f, 0.0f, 0.0f };   // floodSnowWall.psh's Pools (the ground's c12)
				device->SetPixelShaderConstantF(22, wallPools, 1);
				device->SetTexture(3, wallDepthFromCard ? cardDepth : NULL);
				// the card's cells at stage 4 (floodSnowWall.psh's GroundRead, c24): the depth at the face's foot is read on the ground of the foot's own y
				bool const wallMapKnown = m.first >= 0 && m.first < source->count;
				IDirect3DTexture9 *const wallCells = (wallDepthFromCard && wallMapKnown) ? CardCellsThatFit(device, source->modules[m.first].cellsX, AvPxSnowCard_TallRows()) : nullptr;
				float const wallGroundRead[4] = { wallCells ? 1.0f : 0.0f, 0.0f, wallMapKnown ? (float)source->modules[m.first].cellSize : 0.0f, 0.0f };
				device->SetPixelShaderConstantF(24, wallGroundRead, 1);
				float const wallPattern[4] = { AvPxSnowWallPattern_World() ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };   // floodSnowWall.psh's WallPattern (c25): 1 the world's noise, 0 the face's own (snow_cover.h; J flips it live)
				device->SetPixelShaderConstantF(25, wallPattern, 1);
				device->SetTexture(4, wallCells);
				device->SetTexture(0, m.second.map);
				device->SetTexture(D3DVERTEXTEXTURESAMPLER0, m.second.map);

				// with the cut the side snow is opaque: its pixel shader leaves out where there is no coat (clip) and the rest is drawn with blending off,
				// put back after as it was (floodSnowWall.psh says why)
				DWORD wallBlendWas = TRUE;
				device->GetRenderState(D3DRS_ALPHABLENDENABLE, &wallBlendWas);

				if (byCut)
				{
					device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
				}

				device->SetRenderState(D3DRS_CULLMODE, SnowCullValue(byCut, false));
				Draw(device, wallSnow);
				device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
				device->SetRenderState(D3DRS_ALPHABLENDENABLE, wallBlendWas);
				TellPassOnce(kSnowPassWalls, TrianglesOf(wallSnow), "the side snow's faces (flood_snow_walls.h); the ground's depth beside each from the card where the ground reads it, else the 1 m map (red), and the ground's own pools (snowPools.fxh)");
				break;
			}
		}

		// THE FLOOD (2026-12-22): the same ground and the same picture as the snow, its water in the picture's alpha. Its vertex shader lifts each corner
		// to the water's surface and its pixel shader draws the water per pixel, so nothing is remade per frame: only the picture moves. Each pixel takes
		// the water once (the stencil, cleared again for it), as the snow does
		if (source->flood && !water && AvPxSnowPassOn(kSnowPassFlood))
		{
			if (stencil)
			{
				device->Clear(0, NULL, D3DCLEAR_STENCIL, 0, 1.0f, 0);
			}

			d3d.effectSystem->SetActive(d3d.floodEffect);
			float const floodTint[4] = { tintOn, snowAlphaTest ? 0.0f : 0.1f, snowAlphaTest ? 0.0f : 0.9f, snowAlphaTest ? 1.0f : 0.9f };   // cyan
			device->SetPixelShaderConstantF(30, floodTint, 1);
			device->SetVertexShaderConstantF(0, ViewMatrix, 3);
			device->SetVertexShaderConstantF(3, (const float *)&down, 4);
			device->SetVertexShaderConstantF(7, camera, 1);
			device->SetPixelShaderConstantF(0, clock, 1);
			device->SetPixelShaderConstantF(1, eye, 1);

			for (auto const &m : modules)
			{
				if (!m.second.map)
				{
					continue;
				}

				device->SetTexture(0, m.second.map);
				device->SetTexture(D3DVERTEXTEXTURESAMPLER0, m.second.map);
				Draw(device, m.second.snow);
				TellPassOnce(kSnowPassFlood, TrianglesOf(m.second.snow), std::string("each map's own ground (1 m cells grown 5 cm") + (byCut ? ": NOT the cut's mesh" : "") +
					"); the water from the 1 m map (alpha)");
			}
		}

		device->SetTexture(0, NULL);   // the game's own record of stage 0 is NO_TEXTURE (set above), so it matches again
		device->SetTexture(D3DVERTEXTEXTURESAMPLER0, NULL);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER1, NULL);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER2, NULL);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER3, NULL);
		device->SetTexture(1, NULL);
		device->SetTexture(2, NULL);
		device->SetTexture(3, NULL);
		device->SetTexture(4, NULL);
		device->SetTexture(5, NULL);
		device->SetTexture(6, NULL);

		for (int s = 0; s < samplerCount; s++)
		{
			for (int k = 0; k < 5; k++)
			{
				device->SetSamplerState(samplers[s], (D3DSAMPLERSTATETYPE)samplerStates[k], samplerWas[s][k]);
			}
		}

		if (stencil)
		{
			device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
			device->SetRenderState(D3DRS_ALPHATESTENABLE, alphaTest);
			device->SetRenderState(D3DRS_ALPHAREF, alphaRef);
			device->SetRenderState(D3DRS_ALPHAFUNC, alphaFunc);
		}

		d3d.effectSystem->SetActive(d3d.stripEffect);
		device->SetVertexShaderConstantF(0, ViewMatrix, 3);
		device->SetVertexShaderConstantF(3, (const float *)&down, 4);
		device->SetVertexShaderConstantF(7, camera, 1);
		device->SetPixelShaderConstantF(0, clock, 1);
		device->SetPixelShaderConstantF(1, eye, 1);

		if (AvPxSnowPassOn(kSnowPassStrips) && strips.used > 2 && !water)
		{
			Draw(device, strips);
			TellPassOnce(kSnowPassStrips, TrianglesOf(strips), "the bridge strips along the build-up's edges (floodSnow.vsh, floodSnowStrip.psh)");
		}
	}

	if (AvPxSnowPassOn(kSnowPassBalls) && kDrawBalls && AvPxSnowBallsDrawn() && source->snow && !AvPxCardWater_On() && d3d.ballsEffect != kNullEffectID)
	{
		DrawSnowBalls(device, *source, down, clock, eye);
		TellPassOnce(kSnowPassBalls, -1, "(its pass ran; what it drew is in its own lines) the balls' boxes along the build-up's edge stretches (avpx_snow_balls.h)");
	}

	// THE DUSTY STREAM over the lips (above), after the snow lying it lands on (it sets how it is drawn itself, and puts it back)
	DrawStream(device, *source, down, camera, clock);

	ChangeZWriteEnable(ZWRITE_ENABLED);
	device->SetRenderState(D3DRS_CULLMODE, cull);

	if ((framesDrawn % 600u) == 1u)
	{
		LogString("AvPx flood and snow: " + std::to_string(cornersDrawn / framesDrawn) + " corners a frame so far, over " + std::to_string(framesDrawn) + " frames");
		LogString("AvPx snow: " + std::to_string(snowBuilds) + " updates so far, " + std::to_string(snowBuilds ? snowBuildMsSum / snowBuilds : 0.0) + " ms each on average, the longest " + std::to_string(snowBuildMsMost) + " ms (the ground once, the light, the map's picture)");
		snowBuildMsMost = 0.0;
	}

	// THE CELLS ROUND THE EYE, once, 15 s in (900 frames): for the dark patch seen on the bunker's roof in every run, which the roof's own polygons do not
	// explain (they cover it whole, facing up). Each cell: o open or . not, its floor (or -), its snow in mm and its light in hundredths
	if (framesDrawn == 900u && source->count > 0)
	{
		FloodSnowModuleView const &m = source->modules[0];
		int const ex = (int)floorf(((float)Global_VDB_Ptr->VDB_World.vx - (float)m.originX) / (float)m.cellSize);
		int const ez = (int)floorf(((float)Global_VDB_Ptr->VDB_World.vz - (float)m.originZ) / (float)m.cellSize);
		LogString("AvPx snow: the cells round the eye (cell " + std::to_string(ex) + ", " + std::to_string(ez) + "), each as open/floor/snow mm/light %, z rows from low to high:");
		ModuleBuffers const *mb = modules.count(0) ? &modules[0] : nullptr;

		for (int cz = ez - 3; cz <= ez + 3; cz++)
		{
			std::string line = "  z " + std::to_string(cz) + ":";

			for (int cx = ex - 3; cx <= ex + 3; cx++)
			{
				if (cx < 0 || cz < 0 || cx >= m.cellsX || cz >= m.cellsZ)
				{
					line += "  (out)";
					continue;
				}

				size_t const at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				int const light = (mb && mb->light.size() > at) ? (int)(mb->light[at] * 100.0f + 0.5f) : -1;
				line += "  " + std::string(m.open[at] ? "o" : ".") + "/" + (m.floor[at] >= 0 ? std::to_string(m.floor[at]) : std::string("-")) + "/"
				      + (m.snow ? std::to_string(m.snow[at]) : std::string("-")) + "/" + std::to_string(light);
			}

			LogString(line);
		}
	}
}

// ---- THE SNOW'S ALPHA TEST (snow_tint.h, -dev -rendersnowalphatest): the level red, the snow blue with its own alpha, nothing after the snow
namespace
{
	IDirect3DSurface9 *alphaTestFrame = nullptr;   // the frame right after the snow, a picture on the card alone (let go before a reset)
	bool alphaTestFrameKept = false;               // kept this frame, to be put back at its end
	int64_t alphaTestMessageUntil = 0;             // Platform_Ticks until which the put-back leaves the message's band alone (snow_tint.h); 0: not asked
	bool alphaTestHookAdded = false;
	int alphaTestHolder = 0;
	bool toldAlphaTest = false;

	void LetGoOfTheAlphaTestFrame(void *)
	{
		if (alphaTestFrame)
		{
			alphaTestFrame->Release();
			alphaTestFrame = nullptr;
		}

		alphaTestFrameKept = false;
	}
}

void AvPxSnowAlphaTest_PaintTheLevelRed()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	if (!AvPxSnowAlphaTest_On() || !device)
	{
		return;
	}

	// for the first N seconds only (-rendersnowalphatest=N), from the first frame the snow is drawn: then the normal view, in the same run
	if (AvPxSnowAlphaTest_Seconds() > 0)
	{
		static int64_t started = 0;
		int64_t const now = Platform_Ticks();
		int64_t const perSecond = Platform_TicksPerSecond();
		started = started == 0 ? now : started;

		if (perSecond > 0 && (now - started) >= (int64_t)AvPxSnowAlphaTest_Seconds() * perSecond)
		{
			AvPxSnowAlphaTest_On() = false;
			LogString("snow alpha test: off after " + std::to_string(AvPxSnowAlphaTest_Seconds()) + " s (-rendersnowalphatest=" + std::to_string(AvPxSnowAlphaTest_Seconds()) +
				"): the normal view from here, in the same run");
			return;
		}
	}

	// the colour only: the level's depth stays, so the snow is still hidden where the level is in front of it
	// red by its distance from the eye (1 near, 0.3 at 5 m and past) when the depth can be read (height_fog_draw.cpp), so the picture carries a depth
	// map; else flat red
	// (counted: a frame can miss it, the first frames of a level before its depth is ours; the log says the first miss and, at 600 frames, how many)
	static unsigned framesTried = 0, framesShaded = 0;
	bool const shaded = HeightFog_PaintTheLevelByDistance();
	framesTried++;
	framesShaded += shaded ? 1u : 0u;

	if (!shaded)
	{
		static bool toldFlat = false;

		if (!toldFlat)
		{
			LogString("snow alpha test: frame " + std::to_string(framesTried) + " of the test: the depth couldn't be read, so that frame's level is flat red (the first miss only)");
			toldFlat = true;
		}

		device->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(255, 0, 0), 1.0f, 0);
	}

	if (framesTried == 600)
	{
		LogString("snow alpha test: the level shaded by its distance on " + std::to_string(framesShaded) + " of the first 600 frames (the rest flat red)");
	}

	if (!toldAlphaTest)
	{
		LogString("snow alpha test: on (-rendersnowalphatest): the level red, every snow pass blue with its own alpha (magenta where it is see-through), "
			"nothing after the snow (fog, flakes, drips, particles, gun, HUD)");
		toldAlphaTest = true;
	}
}

void AvPxSnowAlphaTest_KeepTheFrame()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	alphaTestFrameKept = false;

	if (!AvPxSnowAlphaTest_On() || !device)
	{
		return;
	}

	IDirect3DSurface9 *target = nullptr;
	D3DSURFACE_DESC size;

	if (FAILED(device->GetRenderTarget(0, &target)) || !target || FAILED(target->GetDesc(&size)))
	{
		if (target)
		{
			target->Release();
		}

		return;
	}

	D3DSURFACE_DESC kept;

	if (alphaTestFrame && (FAILED(alphaTestFrame->GetDesc(&kept)) || kept.Width != size.Width || kept.Height != size.Height || kept.Format != size.Format))
	{
		LetGoOfTheAlphaTestFrame(nullptr);
	}

	if (!alphaTestFrame && FAILED(device->CreateRenderTarget(size.Width, size.Height, size.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &alphaTestFrame, NULL)))
	{
		alphaTestFrame = nullptr;
	}

	if (alphaTestFrame && !alphaTestHookAdded)
	{
		alphaTestHookAdded = DeviceReset_Add(&alphaTestHolder, LetGoOfTheAlphaTestFrame);
	}

	// with no hook a reset would find it still held and be refused (device_reset_hooks.h), so none is kept
	if (alphaTestFrame && !alphaTestHookAdded)
	{
		LetGoOfTheAlphaTestFrame(nullptr);
	}

	alphaTestFrameKept = alphaTestFrame && SUCCEEDED(device->StretchRect(target, NULL, alphaTestFrame, NULL, D3DTEXF_NONE));
	target->Release();
}

void AvPxSnowAlphaTest_LeaveTheMessage()
{
	int64_t const perSecond = Platform_TicksPerSecond();

	alphaTestMessageUntil = perSecond > 0 ? Platform_Ticks() + (int64_t)kAvPxSnowAlphaTestNameSeconds * perSecond : 0;
}

void AvPxSnowAlphaTest_PutTheFrameBack()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	if (!alphaTestFrameKept || !alphaTestFrame || !device)
	{
		return;
	}

	alphaTestFrameKept = false;
	IDirect3DSurface9 *screen = nullptr;

	if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen)) && screen)
	{
		D3DSURFACE_DESC size, kept;

		if (SUCCEEDED(screen->GetDesc(&size)) && SUCCEEDED(alphaTestFrame->GetDesc(&kept)) && size.Width == kept.Width && size.Height == kept.Height)
		{
			// for a few seconds after the view key lands on a place of this view, everything but the message's band (snow_tint.h); a card that refuses a part of
			// a frame (a copy of a part onto its kind of screen) gets the whole frame as before, and the name is not seen: the test view comes first
			bool inParts = false;

			if (alphaTestMessageUntil != 0 && Platform_Ticks() < alphaTestMessageUntil)
			{
				long under[4];

				if (AvPxSnowAlphaTest_PartUnderTheMessage((long)size.Width, (long)size.Height, under))
				{
					RECT const part = { under[0], under[1], under[2], under[3] };

					inParts = SUCCEEDED(device->StretchRect(alphaTestFrame, &part, screen, &part, D3DTEXF_NONE));
				}
			}
			else
			{
				alphaTestMessageUntil = 0;
			}

			if (!inParts)
			{
				device->StretchRect(alphaTestFrame, NULL, screen, NULL, D3DTEXF_NONE);
			}
		}

		screen->Release();
	}
}

// THE WATER FALLING FROM EACH WATER SOURCE TO THE FLOOR IT POURS ONTO (water_column.h; added 2026-12-27), drawn right after the flood, the snow and the water: a
// round column of the game's own water (floodSnowColumn.vsh puts it there, floodSnowColumn.psh is its look): clear water, nothing painted on it.
// A look only: it takes no water and gives none. Round it, drawn here too: the rings on the water where it lands, and the spray drops where it strikes.
//   - One grid of corners, made once, drawn once for each column with that column's numbers.
//   - THE FRAME AS IT STANDS NOW is copied for it (CopyTheFrameBehind, the water's own copy, taken again: the water on the floors is in it now), because a column
//     of clear water is what is behind it, bent, with what it mirrors on top. Only on a frame that has a column. When the copy can't be had, the column is laid
//     over the frame by the card's blend instead (the shader's other way).
//   - HOW IT IS DRAWN is set here and put back after, as the stream's curtain does: blended by its alpha, the depth tested, both sides. IT WRITES ITS DEPTH:
//     the height fog that follows reads the frame's depth, and a column that wrote none was fogged as whatever stood behind it; with only the sky behind
//     it, that hid it whole (seen 2026-12-27: drawn against a wall, gone against the sky). Only its near half is drawn, so the depth written is its front.
// THE SINKS over the water drains are drawn here too, after the columns (the same grid, frame and eye: below).
// Nothing is drawn on a level with no source and no drain, with the water not on the card, or with a shaders folder that lacks the files.

// WHAT EACH PIECE ON THE WATER READS, SAID ONCE A PIECE (a developer's line, for the runs of a sheet a floor): which row of the card's tall picture its vertex shader starts
// from (c44, CardRows.y, as set for it) and the floor it stands on, so a run can tell which sheet's water a column's rings, a drain's sink and its spray lie on (a sheet's
// first row is sheet x (cells along z + 1): water_tall.h AvPxTall_FirstRow). kind: 0 the rings, 1 the sink, 2 the sink's spray; index: the column's or the sink's, from 0.
// Said once a piece a run, for the first kMostTold of each kind
static void TellTapPiece(int kind, size_t index, float firstRow, double floorY)
{
	static int const kMostTold = 64;
	static bool told[3][kMostTold] = {};
	char const *const kinds[3] = { "the rings of column", "the sink of drain", "the spray of drain" };

	if (kind < 0 || kind > 2 || index >= (size_t)kMostTold || told[kind][index])
	{
		return;
	}

	told[kind][index] = true;
	LogString(std::string("AvPx water taps: ") + kinds[kind] + " " + std::to_string((unsigned long long)index + 1) + " reads the card from row " + std::to_string((long long)firstRow) +
	          ", its floor at y " + std::to_string((long long)std::llround(floorY)));
}

void AvPxWaterColumn_DrawOnCard()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	std::vector<AvPxWaterColumn::Fall> const noFalls;
	std::vector<AvPxWaterColumn::Sink> const noSinks;
	// (a shaders folder without the column's two files draws no column, and one without the sink's draws no sink: each is told apart)
	std::vector<AvPxWaterColumn::Fall> const &falls = d3d.waterColumnEffect != kNullEffectID ? AvPxWaterColumn::Falls() : noFalls;
	std::vector<AvPxWaterColumn::Sink> const &sinks = d3d.waterSinkEffect != kNullEffectID ? AvPxWaterColumn::Sinks() : noSinks;
	FloodSnowSource const *const source = FloodSnow_Source();

	if (!device || !source || (falls.empty() && sinks.empty()) || !AvPxCardWater_On() || !Global_VDB_Ptr)
	{
		return;
	}

	static std::vector<float> grid;

	if (grid.empty())
	{
		AvPxWaterColumn::MakeGrid(&grid);
	}

	if (grid.size() < 6u || !d3d.waterDecl->Set())
	{
		return;
	}

	UINT frameWidth = 0, frameHeight = 0;
	IDirect3DTexture9 *const behind = CopyTheFrameBehind(device, &frameWidth, &frameHeight);
	float const behindOn[4] = { (behind && frameWidth > 0 && frameHeight > 0) ? 1.0f : 0.0f, frameWidth > 0 ? 1.0f / (float)frameWidth : 0.0f, frameHeight > 0 ? 1.0f / (float)frameHeight : 0.0f, 0.0f };

	device->SetVertexShaderConstantF(0, ViewMatrix, 3);

	D3DXMATRIX down;

	D3DXMatrixTranspose(&down, &d3d.matProjection);
	device->SetVertexShaderConstantF(3, (const float *)&down, 4);

	// the eye, and its three ways in the world with the projection's two scales (as the water on the floors is given them: floodSnowColumn.psh c13 to c16)
	float const eye[4] = { (float)Global_VDB_Ptr->VDB_World.vx, (float)Global_VDB_Ptr->VDB_World.vy, (float)Global_VDB_Ptr->VDB_World.vz, 0.0f };
	float const eyeAcross[4] = { ViewMatrix[0], ViewMatrix[1], ViewMatrix[2], 0.0f };
	float const eyeDown[4] = { ViewMatrix[4], ViewMatrix[5], ViewMatrix[6], d3d.matProjection._22 };
	float const eyeAhead[4] = { ViewMatrix[8], ViewMatrix[9], ViewMatrix[10], d3d.matProjection._11 };
	float const look[4] = { kAvPxWaterSkyLight, AvPxWaterColumn::kLevelLight, 0.0f, 0.0f };

	device->SetPixelShaderConstantF(0, look, 1);
	device->SetPixelShaderConstantF(2, eye, 1);
	device->SetPixelShaderConstantF(13, behindOn, 1);
	device->SetPixelShaderConstantF(14, eyeAcross, 1);
	device->SetPixelShaderConstantF(15, eyeDown, 1);
	device->SetPixelShaderConstantF(16, eyeAhead, 1);
	device->SetTexture(7, behind);
	device->SetSamplerState(7, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(7, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(7, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	device->SetSamplerState(7, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	device->SetSamplerState(7, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

	D3DRENDERSTATETYPE const drawStates[10] = { D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP, D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC,
	                                            D3DRS_CULLMODE, D3DRS_ALPHATESTENABLE, D3DRS_STENCILENABLE };
	DWORD const drawWanted[10] = { TRUE, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, D3DBLENDOP_ADD, D3DZB_TRUE, TRUE, D3DCMP_LESSEQUAL, D3DCULL_NONE, FALSE, FALSE };
	DWORD drawWas[10];

	for (int k = 0; k < 10; k++)
	{
		device->GetRenderState(drawStates[k], &drawWas[k]);
		device->SetRenderState(drawStates[k], drawWanted[k]);
	}

	// the time now, kept inside the ropes' repeat down (water_column.h kPatternDown: the pattern is the same again after it, so nothing jumps)
	double const repeatSeconds = (double)AvPxWaterColumn::kPatternDown / AvPxWaterColumn::kRopesASecond;
	float const now = (float)fmod(source->time >= 0.0 ? source->time : 0.0, repeatSeconds);

	// THE CARD'S WATER PICTURES, for the two pieces that lie on the water (the rings where a column lands, the sink over a drain): their vertex shader reads the
	// pool's own level from them, as the rain's does. Handed over once here and taken back at the end
	IDirect3DTexture9 *cardDepth = nullptr, *cardCells = nullptr;
	float cardMapPlace[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, cardMapSize[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, cardRows[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	bool const cardOn = AvPxCardWater_MapOnCard(&cardDepth, &cardCells, cardMapPlace, cardMapSize, cardRows) && cardDepth && cardCells;
	DWORD const cardSamplers[2] = { D3DVERTEXTEXTURESAMPLER0, D3DVERTEXTEXTURESAMPLER1 };
	D3DSAMPLERSTATETYPE const cardStates[5] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV };
	DWORD const cardWanted[5] = { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP };
	DWORD cardWas[2][5] = {};

	if (cardOn)
	{
		for (int s = 0; s < 2; s++)
		{
			for (int k = 0; k < 5; k++)
			{
				device->GetSamplerState(cardSamplers[s], cardStates[k], &cardWas[s][k]);
				device->SetSamplerState(cardSamplers[s], cardStates[k], cardWanted[k]);
			}
		}

		device->SetTexture(D3DVERTEXTEXTURESAMPLER0, cardDepth);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER1, cardCells);
		device->SetVertexShaderConstantF(42, cardMapPlace, 1);
		device->SetVertexShaderConstantF(43, cardMapSize, 1);
		device->SetVertexShaderConstantF(44, cardRows, 1);
	}

	// EACH PIECE READS ITS OWN TAP'S SHEET, with or without a sheet a floor: a column's rings, a drain's sink and its spray lie on the water of
	// the floor the tap's water lands on or is taken from (AvPxWaterTaps::Laid footSheet, carried into the column and the sink), not on the first sheet's. Before each such
	// piece its sheet's rows on the tall picture are set (c44, CardRows: water_tall.h AvPxTall_FirstRow, as the ground's sheets and the look under the water take theirs), and
	// *firstRow says which (TellTapPiece). A sheet the card does not hold this frame (the picture not that tall yet, or past it): that piece is not drawn, as no water of that
	// sheet is there to lie on, and the log says so once a run (TellTapPiece's line for it never comes). The same with the two sheets of the default lay (the ground under the sky and the one under cover):
	// a drain or a source under cover reads sheet 1's water
	int const sheetsOnCard = AvPxSnowCard_SheetsReady();
	static bool toldSheetMissing = false;
	auto const rowsOfSheet = [&](int sheet, int *firstRow, bool saysNotDrawn) -> bool
	{
		int const first = AvPxTall_FirstRow((int)cardRows[0], sheetsOnCard, sheet);

		if (first < 0)
		{
			// (said once a run: the piece is not drawn, so its absence alone would not say why. Only an asker that leaves its piece out says it: a column's
			// spray is drawn over the floor all the same, so its ask neither says the line nor spends the one saying)
			if (saysNotDrawn && !toldSheetMissing)
			{
				LogString("AvPx water taps: a piece on the water of sheet " + std::to_string(sheet) + " is not drawn: the card holds " + std::to_string(sheetsOnCard) +
				          " sheets this frame, " + std::to_string(source->time >= 0.0 ? source->time : 0.0) + " s into the level (said once: a moment at the start, before the card holds every sheet, reads so)");
				toldSheetMissing = true;
			}

			return false;
		}

		float const rows[4] = { cardRows[0], (float)first, cardRows[2], cardRows[3] };

		device->SetVertexShaderConstantF(44, rows, 1);
		*firstRow = first;
		return true;
	};

	// THE RINGS WHERE EACH COLUMN LANDS, drawn before the columns (a column stands in its rings): a flat piece on the pool's own level round the column's
	// middle (floodSnowSink.vsh, with the floor as the height to stand over and a pace of nothing, so the piece is there wherever a pool is), rings running
	// outward on it (floodSnowRings.psh). No depth written: it lies on the water. They are worked out from the place and the time alone, so they play wherever
	// the eye is (the waves bodies make are a picture round the player and do not reach a far column)
	bool const ringsOn = cardOn && !falls.empty() && d3d.waterRingsEffect != kNullEffectID && d3d.effectSystem->SetActive(d3d.waterRingsEffect);

	if (ringsOn)
	{
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

		for (size_t f = 0; f < falls.size(); f++)
		{
			AvPxWaterColumn::Fall const &fall = falls[f];
			int firstRow = 0;

			if (!rowsOfSheet(fall.footSheet, &firstRow, true))
			{
				continue;
			}

			TellTapPiece(0, f, (float)firstRow, fall.footY);

			double const startSpeed = AvPxWaterColumn::StartSpeed(fall.litres, fall.radius);
			double const foot = AvPxWaterColumn::FootRadius(fall.radius, startSpeed, fall.footY - fall.y);
			double const reach = AvPxWaterColumn::RingsReach(foot);
			float const ropes = (float)AvPxWaterColumn::RopesAround(foot);
			// (floodSnowSink.vsh makes the piece kSinkRim times the radius it is given, its own rim over a drain; a rate of 0 says there is no flow to be a share
			// of: the piece is whole wherever water stands round the place)
			float const place[4] = { (float)fall.footX, (float)fall.footY, (float)fall.footZ, (float)(reach / AvPxWaterColumn::kSinkRim) };
			float const flow[4] = { (float)fall.footY, now, ropes, 0.0f };
			float const ringsLook[4] = { kAvPxWaterSkyLight, AvPxWaterColumn::kLevelLight, (float)AvPxWaterColumn::RingsHeight(AvPxWaterColumn::SpeedAt(startSpeed, fall.footY - fall.y)), (float)foot };
			float const repeat[4] = { ropes, (float)AvPxWaterColumn::kPatternDown, 0.0f, 0.0f };

			device->SetVertexShaderConstantF(7, place, 1);
			device->SetVertexShaderConstantF(8, flow, 1);
			device->SetPixelShaderConstantF(0, ringsLook, 1);
			device->SetPixelShaderConstantF(1, repeat, 1);
			device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(grid.size() / 6u), grid.data(), 2u * sizeof(float));
		}

		device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);   // (the columns write theirs)
		device->SetPixelShaderConstantF(0, look, 1);
	}

	bool const columnsOn = !falls.empty() && d3d.effectSystem->SetActive(d3d.waterColumnEffect);

	for (size_t f = 0; columnsOn && f < falls.size(); f++)
	{
		AvPxWaterColumn::Fall const &fall = falls[f];
		float const ropes = (float)AvPxWaterColumn::RopesAround(fall.radius);
		// the way it runs: from its mouth to where its water lands, and the two ways its round is laid on (water_column.h Axes); a column with none is not drawn
		double run[3], along[3], across1[3], across2[3], length = 0.0;

		if (!AvPxWaterColumn::Axes(fall, run, along, across1, across2, &length))
		{
			continue;
		}

		float const runs[4] = { (float)run[0], (float)run[1], (float)run[2], (float)length };
		float const firstAcross[4] = { (float)across1[0], (float)across1[1], (float)across1[2], 0.0f }, secondAcross[4] = { (float)across2[0], (float)across2[1], (float)across2[2], 0.0f };

		device->SetVertexShaderConstantF(9, runs, 1);
		device->SetVertexShaderConstantF(10, firstAcross, 1);
		device->SetVertexShaderConstantF(11, secondAcross, 1);

		float const mouth[4] = { (float)fall.x, (float)fall.y, (float)fall.z, (float)fall.radius };
		float const falling[4] = { (float)(fall.footY - fall.y), (float)AvPxWaterColumn::StartSpeed(fall.litres, fall.radius), now, ropes };
		float const repeat[4] = { ropes, (float)AvPxWaterColumn::kPatternDown, 0.0f, 0.0f };

		device->SetVertexShaderConstantF(7, mouth, 1);
		device->SetVertexShaderConstantF(8, falling, 1);
		device->SetPixelShaderConstantF(1, repeat, 1);
		device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(grid.size() / 6u), grid.data(), 2u * sizeof(float));
	}

	// THE SINKS: the funnel in the water over each water drain (floodSnowSink.vsh lays a flat piece on the pool's own level, which it reads from the card's
	// pictures; floodSnowSink.psh finds the funnel under it). The same grid, the same frame behind and the eye's same numbers as the columns. It writes NO depth:
	// it lies on the water, whose own surface has written the depth there. The card's water pictures go to the vertex shader as the rain is given them
	bool const sinksOn = cardOn && !sinks.empty() && d3d.effectSystem->SetActive(d3d.waterSinkEffect);

	if (sinksOn)
	{
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

		device->SetPixelShaderConstantF(0, look, 1);   // (clear water: nothing is painted on a funnel)

		for (size_t s = 0; s < sinks.size(); s++)
		{
			AvPxWaterColumn::Sink const &sink = sinks[s];
			int firstRow = 0;

			if (!rowsOfSheet(sink.groundSheet, &firstRow, true))
			{
				continue;
			}

			TellTapPiece(1, s, (float)firstRow, sink.groundY);

			float const ropes = (float)AvPxWaterColumn::RopesAround(sink.radius);
			float const drain[4] = { (float)sink.x, (float)sink.y, (float)sink.z, (float)sink.radius };
			float const flow[4] = { (float)sink.groundY, now, ropes, (float)sink.litres };
			float const repeat[4] = { ropes, (float)AvPxWaterColumn::kPatternDown, 0.0f, 0.0f };

			device->SetVertexShaderConstantF(7, drain, 1);
			device->SetVertexShaderConstantF(8, flow, 1);
			device->SetPixelShaderConstantF(1, repeat, 1);
			device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(grid.size() / 6u), grid.data(), 2u * sizeof(float));
		}
	}

	// THE SPRAY WHERE EACH COLUMN STRIKES, last: every drop is moved on the card from the time alone (floodSnowSpray.vsh), so the processor only hands over the
	// same corners each frame (water_column.h MakeSpray, made once). Laid over what is behind by its see-through, the depth tested and none written. For the
	// first kSprayColumns columns. IT STANDS ON THE WATER AT THE COLUMN'S FOOT, as the rings do: its shader reads that water's level from the card's pictures, so
	// each column's spray is given its own foot's sheet (rowsOfSheet) and the floor under it. With no card's water to read (no card, or the foot's sheet not
	// held this frame) it is told so by a map size of nothing, and its drops are born over the floor. (The first spray was the game's own particles, moved one by one by the processor: 1200 of them took a frame's views from 4
	// ms to 30.)
	static std::vector<float> spray;

	if (spray.empty())
	{
		AvPxWaterColumn::MakeSpray(AvPxWaterColumn::kSprayDrops, &spray);
	}

	size_t const sprayCorners = spray.size() / (size_t)AvPxWaterColumn::kSprayCornerNumbers;
	float const sprayLook[4] = { kAvPxWaterSkyLight, AvPxWaterColumn::kLevelLight, AvPxWaterColumn::kSpraySeen, 0.0f };
	bool const sprayOn = !falls.empty() && sprayCorners >= 3u && d3d.waterSprayEffect != kNullEffectID && d3d.effectSystem->SetActive(d3d.waterSprayEffect) && d3d.rainDecl->Set();

	if (sprayOn)
	{
		float const noCard[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

		device->SetPixelShaderConstantF(0, sprayLook, 1);

		for (size_t f = 0; f < falls.size() && f < (size_t)AvPxWaterColumn::kSprayColumns; f++)
		{
			AvPxWaterColumn::Fall const &fall = falls[f];
			double const startSpeed = AvPxWaterColumn::StartSpeed(fall.litres, fall.radius);
			float const foot[4] = { (float)fall.footX, (float)fall.footY, (float)fall.footZ, (float)AvPxWaterColumn::FootRadius(fall.radius, startSpeed, fall.footY - fall.y) };
			float const thrown[4] = { (float)AvPxWaterColumn::SpeedAt(startSpeed, fall.footY - fall.y), now, (float)repeatSeconds, AvPxWaterColumn::kSprayWidth };
			float const floorUnder[4] = { (float)fall.footY, 0.0f, 0.0f, 0.0f };
			int firstRow = 0;

			// (the water this column strikes is its own foot's sheet's; a sheet the card does not hold has no water to stand on)
			if (cardOn && rowsOfSheet(fall.footSheet, &firstRow, false))
			{
				device->SetVertexShaderConstantF(43, cardMapSize, 1);
			}
			else
			{
				device->SetVertexShaderConstantF(43, noCard, 1);
			}

			device->SetVertexShaderConstantF(7, foot, 1);
			device->SetVertexShaderConstantF(8, thrown, 1);
			device->SetVertexShaderConstantF(9, floorUnder, 1);
			device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(sprayCorners / 3u), spray.data(), (UINT)AvPxWaterColumn::kSprayCornerNumbers * sizeof(float));
		}

		if (cardOn)
		{
			device->SetVertexShaderConstantF(43, cardMapSize, 1);   // (given back whole for the drains' spray below)
		}
	}

	// THE SPRAY ROUND EACH DRAIN'S MOUTH: the same corners, moved on the card by floodSnowSinkSpray.vsh, which finds the mouth's lip from the card's water
	// pictures by the funnel's own sums (floodSnowSinkState.fxh), so the processor still learns nothing of the water. The depth tested and none written. For
	// the first kSpraySinks sinks
	bool const sinkSprayOn = cardOn && !sinks.empty() && sprayCorners >= 3u && d3d.waterSinkSprayEffect != kNullEffectID && d3d.effectSystem->SetActive(d3d.waterSinkSprayEffect) && d3d.rainDecl->Set();

	if (sinkSprayOn)
	{
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetPixelShaderConstantF(0, sprayLook, 1);

		float const thrown[4] = { (float)repeatSeconds, AvPxWaterColumn::kSprayWidth, 0.0f, 0.0f };

		device->SetVertexShaderConstantF(9, thrown, 1);

		for (size_t s = 0; s < sinks.size() && s < (size_t)AvPxWaterColumn::kSpraySinks; s++)
		{
			AvPxWaterColumn::Sink const &sink = sinks[s];
			int firstRow = 0;

			if (!rowsOfSheet(sink.groundSheet, &firstRow, true))
			{
				continue;
			}

			TellTapPiece(2, s, (float)firstRow, sink.groundY);

			float const drain[4] = { (float)sink.x, (float)sink.y, (float)sink.z, (float)sink.radius };
			float const flow[4] = { (float)sink.groundY, now, 0.0f, (float)sink.litres };

			device->SetVertexShaderConstantF(7, drain, 1);
			device->SetVertexShaderConstantF(8, flow, 1);
			device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(sprayCorners / 3u), spray.data(), (UINT)AvPxWaterColumn::kSprayCornerNumbers * sizeof(float));
		}
	}

	if (cardOn)
	{
		device->SetTexture(D3DVERTEXTEXTURESAMPLER0, NULL);
		device->SetTexture(D3DVERTEXTEXTURESAMPLER1, NULL);

		for (int s = 0; s < 2; s++)
		{
			for (int k = 0; k < 5; k++)
			{
				device->SetSamplerState(cardSamplers[s], cardStates[k], cardWas[s][k]);
			}
		}
	}

	for (int k = 0; k < 10; k++)
	{
		device->SetRenderState(drawStates[k], drawWas[k]);
	}

	device->SetTexture(7, NULL);   // (the copy is held by no stage after its draw, so a reset can let it go)

	static bool told = false;

	if (!told)
	{
		told = true;
		LogString("AvPx water column: " + std::to_string(columnsOn ? falls.size() : 0u) + " drawn" + (ringsOn ? " with the rings where each lands" : " (no rings: the card's water pictures or the rings' shader are not there)") + " and " + std::to_string(sinksOn ? sinks.size() : 0u) + " sinks over the drains" + (sprayOn ? ", the spray where a column strikes as " + std::to_string(sprayCorners / 6u) + " drops moved on the card" : ", no spray") + ", " + std::to_string(grid.size() / 6u) + " triangles each" + (behind ? ", as the game's water: the frame as it stands is copied for them (bent behind, mirrored on top)"
			: ", laid over the frame by the card's blend: the frame could not be copied") + " (said once)");
	}
}

// THE LEVEL'S END (avpx_data.h): every buffer and picture the flood and the snow made on the card let go of (ReleaseAll: the maps' layers and pictures, the
// trail's picture, the sky's volumes, the cut's ground, the ground under cover, the one water surface and its records, the strips, the side snow and the dusty
// stream's curtains); the next level's start makes them again (AvPxFloodSnow_MakeOnCard). Gives back the bytes they held
long long AvPxFloodSnow_LetGo()
{
	auto const bufferBytes = [](IDirect3DVertexBuffer9 *buffer, IDirect3DIndexBuffer9 *indices)
	{
		D3DVERTEXBUFFER_DESC corners;
		D3DINDEXBUFFER_DESC triangles;

		return (buffer && SUCCEEDED(buffer->GetDesc(&corners)) ? (long long)corners.Size : 0) + (indices && SUCCEEDED(indices->GetDesc(&triangles)) ? (long long)triangles.Size : 0);
	};
	auto const layerBytes = [&bufferBytes](LayerBuffer const &layer)
	{
		return bufferBytes(layer.buffer, layer.indices);
	};
	long long bytes = 0;

	for (auto const &m : modules)
	{
		bytes += layerBytes(m.second.flood) + layerBytes(m.second.snow) + layerBytes(m.second.drapes) + AvPxCard_PictureBytes(m.second.map) + AvPxCard_PictureBytes(m.second.openFine)
			+ AvPxCard_PictureBytes(m.second.openTaper);
	}

	bytes += AvPxCard_PictureBytes(trailMap) + layerBytes(skyVolumeLayer) + layerBytes(cutGroundLayer) + layerBytes(underGroundLayer) + layerBytes(waterSurfaceLayer)
		+ bufferBytes(waterSurfaceRecords, nullptr) + layerBytes(strips) + layerBytes(wallSnow) + bufferBytes(curtainCorners, curtainIndices);
	ReleaseAll();
	return bytes;
}
#endif   // USE_D3D9
