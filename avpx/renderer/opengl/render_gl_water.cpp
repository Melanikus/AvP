// render_gl_water.cpp: AvPx's water drawn with OpenGL. Written 2026-12-15 for the AvP port.
//
// d3d_render.cpp works out a frame of water (AvPxWater_DrawOnCard: which surfaces and tiles are in view, their waves, ripples, picture and colour) and hands the numbers
// over (avpx_water_draw.h). This draws them as the Direct3D 9 draw does: one grid of 128 x 128 corners made once, drawn tile after tile with the tile's own stream of
// per-corner numbers, by shaders/glsl/avpx/water.vsh.glsl and the game's stock pixel shader. When the lights are added per pixel it is drawn lit instead (lightWater.vsh.glsl and
// lightWater.psh.glsl: the lights that reach each tile, as the walls beside it are lit), and the sun on it is added by lightWaterSun.psh.glsl.

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"
#include "render_math.h"
#include "renderStates.h"
#include "logstring.h"
#include "avpx_water_draw.h"
#include "render_gl_card.h"

#include <vector>

extern float ViewMatrix[12];   // the camera's view of the level for this frame (kshape.cpp)

// What the water keeps for itself: its three programs (plain, lit, lit with the sun), the one this frame draws with, its one grid and the stream and wave count of the tile being drawn
namespace
{
	// water.vsh.glsl's two inputs: the corner's place in its tile (the grid) and its four numbers from the level (the stream)
	RenderGLCard::Input const kInputs[2] = { { "Grid", 2, 0 }, { "Edge", 4, 0 } };

	RenderGLCard::Program program;       // the plain water
	RenderGLCard::Program litProgram;    // the water lit per pixel
	RenderGLCard::Program sunProgram;    // the same, with the sun on it
	RenderGLCard::Program *now = &program;   // the one this frame draws with
	// Whether this frame's water is lit per pixel
	bool litNow = false;
	// The grid every tile is drawn from, with the second stream of each tile's own numbers
	RenderGLCard::GridWithStream grid;
	// Whether the grid was made or tried; a refused grid is not tried again
	bool gridTried = false;
	// How many waves the surface being drawn has (2 when the number is not one the shader takes)
	int waveCount = 2;
	// The stream of the tile being drawn; 0 when none is chosen
	uint32_t streamNow = 0;
}

// The grid of one tile: across x across corners, two floats each (x and z), and its squares' index numbers in the order the quarters want (the same two triangles a square
// as Direct3D 9's index buffer: d3d_render.cpp CardGrid_Ready)
bool AvPxWaterGL_MakeGrid(const int *squareOrder, int across)
{
	if (grid.IsMade())
	{
		return true;
	}

	if (gridTried || !squareOrder || across < 2 || across > 256 || !RenderGLCard::Ready())
	{
		return false;
	}

	gridTried = true;

	int const squares = across - 1;
	std::vector<float> corners;
	std::vector<uint16_t> indices;

	corners.reserve((size_t)across * across * 2);
	indices.reserve((size_t)squares * squares * 6);

	for (int z = 0; z < across; z++)
	{
		for (int x = 0; x < across; x++)
		{
			corners.push_back((float)x);
			corners.push_back((float)z);
		}
	}

	for (int s = 0; s < squares * squares; s++)
	{
		int const square = squareOrder[s], x = square % squares, z = square / squares;
		uint16_t const i = (uint16_t)(z * across + x), next = (uint16_t)(i + across);

		indices.push_back(i);
		indices.push_back((uint16_t)(i + 1));
		indices.push_back(next);
		indices.push_back((uint16_t)(i + 1));
		indices.push_back((uint16_t)(next + 1));
		indices.push_back(next);
	}

	if (!grid.Make(corners.data(), corners.size() / 2, indices.data(), indices.size()))
	{
		LogString("AvPx water on OpenGL: OpenGL would not take the water's grid, so AvPx's water is not drawn");
		return false;
	}

	return true;
}

// Makes a tile's stream of per-corner numbers from bytes in memory; 0 when refused (the grid is not made, or the size is not the grid's)
uint32_t AvPxWaterGL_MakeStream(const void *bytes, size_t size)
{
	return grid.MakeStream(bytes, size);
}

// Lets a tile's stream go
void AvPxWaterGL_ReleaseStream(uint32_t stream)
{
	grid.ReleaseStream(stream);
}

// True when the programs for water lit per pixel can be made
bool AvPxWaterGL_LitReady()
{
	return RenderGLCard::Ready() && litProgram.Make("lightWater", "lightWater", kInputs, 2);
}

// True when the programs for lit water with the sun on it can be made
bool AvPxWaterGL_SunReady()
{
	return RenderGLCard::Ready() && sunProgram.Make("lightWater", "lightWaterSun", kInputs, 2);
}

// Starts a frame of water: chooses the plain, the lit or the sun's program, sends the game's view and projection and, for lit water, how a light looks, the lamp and the sun's numbers and pictures; sets the mixing and depth the way Direct3D 9 does. False when the grid or the program cannot be made.
bool AvPxWaterGL_Begin(const AvPxWaterLitFrame *lit)
{
	litNow = lit != 0 && AvPxWaterGL_LitReady();

	bool const sunNow = litNow && lit->sun && lit->sunShadowTexture != 0 && lit->sunSkyTexture != 0 && AvPxWaterGL_SunReady();

	now = sunNow ? &sunProgram : (litNow ? &litProgram : &program);

	if (!grid.IsMade() || !RenderGLCard::Ready() || !now->Make(litNow ? "lightWater" : "water", sunNow ? "lightWaterSun" : (litNow ? "lightWater" : "pixel"), kInputs, 2) || !now->Use())
	{
		return false;
	}

	// The game's view and projection, as the Direct3D 9 draw gives them to its registers
	R_MATRIX down;

	R_MatrixTranspose(&down, &d3d.matProjection);
	now->SetFloat4s("WorldToView", ViewMatrix, 3);
	now->SetFloat4s("ProjectionDown", reinterpret_cast<const float *>(&down), 4);

	if (litNow)
	{
		// how a light looks and the lamp's cone, the same for every tile; the lamp's aim is a tile's (below)
		now->SetFloat4s("Look", lit->look, 1);
		now->SetFloat4s("LampCone", lit->lamp, 1);
		now->SetFloat4s("LampFall", lit->lamp + 4, 1);

		if (sunNow)
		{
			// the sun's numbers, c1 to c10 of its pass: the way and the colour, the three lines to the shadow picture and its sizes, the three lines to the sky picture and its sizes
			// (avpx/game/weather-water/sun_light.h); the sky's colour for the water to mirror; and the two pictures on units 4 and 5, read point by point and held at their edges
			float const *const n = lit->sunNumbers;

			now->SetFloat4s("SunWay", n, 1);
			now->SetFloat4s("SunColour", n + 4, 1);
			now->SetFloat4s("ToPicture", n + 8, 3);
			now->SetFloat4s("PictureSizes", n + 20, 1);
			now->SetFloat4s("ToSky", n + 24, 3);
			now->SetFloat4s("Sky", n + 36, 1);
			now->SetFloat4s("SkyMirror", lit->skyMirror, 1);

			if (!RenderGLCard::BindTexture(4, lit->sunShadowTexture, false, true) || !RenderGLCard::BindTexture(5, lit->sunSkyTexture, false, true))
			{
				return false;
			}
		}
	}
	else
	{
		// the level editor's flat look is never on in the game
		float const editorLook[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		now->SetFloat4s("Editor", editorLook, 1);
	}

	// As the Direct3D 9 draw: see-through by its alpha, the picture repeating and read smoothly (below), both sides, and its depth written
	ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
	ChangeZWriteEnable(ZWRITE_ENABLED);
	streamNow = 0;
	return true;
}

// Sends one surface's numbers: its picture, how many waves it has, its height, wave directions and the wind. False when its picture cannot be bound.
bool AvPxWaterGL_Surface(const AvPxWaterSurfaceNumbers &surface)
{
	if (!RenderGLCard::BindPicture(0, (texID_t)surface.texture, true, false))
	{
		return false;
	}

	waveCount = surface.waveCount > 0 && surface.waveCount <= kAvPxWaterDrawMostWaves ? surface.waveCount : 2;
	now->SetFloat4s("Height", surface.height, 1);
	now->SetFloat4s("WaveWays", surface.ways, waveCount);
	now->SetFloat4s("Wind", surface.wind, 1);
	now->SetInt("WaveCount", waveCount);
	return true;
}

// Chooses one tile's stream and sends its numbers (waves, gusts, sides, place, reach, picture, colour) and, for lit water, the lights that reach it (held to the room the shader has), the lamp's aim and the floor's baked light. False for no stream, or lit water with no lit numbers.
bool AvPxWaterGL_Tile(uint32_t stream, const AvPxWaterTileNumbers &tile, const AvPxWaterLitTile *lit)
{
	if (!stream || (litNow && !lit))
	{
		return false;
	}

	streamNow = stream;
	now->SetFloat4s("Waves", tile.waves, waveCount);
	now->SetFloat4s("Gusts", tile.gusts, 2);
	now->SetFloat4s("SeaSides", tile.sides, 1);
	now->SetFloat4s("Tile", tile.tile, 1);
	now->SetFloat4s("Reach", tile.reach, 1);
	now->SetFloat4s("Picture", tile.picture, 1);
	now->SetFloat4s("Colour", tile.colour, 1);

	if (litNow)
	{
		// every light that reaches the tile (a count held to the room the shader has), where the lamp aims and the floor's baked light at the tile's corners
		int const lights = lit->lights < 0 ? 0 : (lit->lights > kAvPxWaterDrawMostLights ? kAvPxWaterDrawMostLights : lit->lights);

		if (lights > 0)
		{
			now->SetFloat4s("LightPlaces", lit->places, lights);
			now->SetFloat4s("LightColours", lit->colours, lights);
		}

		now->SetInt("LightCount", lights);
		now->SetFloat4s("LampAim", lit->aim, 1);
		now->SetFloat4s("FloorBase", lit->floorBase, 4);
	}

	return true;
}

// Draws squares of the chosen tile from firstSquare on, with the ripples written for them (at most 200). False when the count is not one or no tile is chosen.
bool AvPxWaterGL_Area(const float *ripples, int written, uint32_t firstSquare, uint32_t squares)
{
	if (written < 0 || written > 200 || !streamNow)
	{
		return false;
	}

	if (written)
	{
		now->SetFloat4s("Ripples", ripples, written);
	}

	now->SetInt("RippleCount", written);
	return grid.DrawIndexed(streamNow, firstSquare * 6, squares * 6);
}

// Ends the frame of water: forgets the chosen tile
void AvPxWaterGL_End()
{
	streamNow = 0;
}
