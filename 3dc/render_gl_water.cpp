// render_gl_water.cpp: AvPx's water drawn with OpenGL. Written 2026-12-15 for the AvP port.
//
// d3d_render.cpp works out a frame of water (AvPxWater_DrawOnCard: which surfaces and tiles are in view, their waves, ripples, picture and colour) and hands the numbers
// over (avpx_water_draw.h). This draws them as the Direct3D 9 draw does: one grid of 128 x 128 corners made once, drawn tile after tile with the tile's own stream of
// per-corner numbers, by shaders/glsl/avpx/water.vsh.glsl and the game's stock pixel shader. The plain water only for now: the water lit per pixel and with the sun waits for
// the light passes' pictures.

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

namespace
{
	// water.vsh.glsl's two inputs: the corner's place in its tile (the grid) and its four numbers from the level (the stream)
	RenderGLCard::Input const kInputs[2] = { { "Grid", 2, 0 }, { "Edge", 4, 0 } };

	RenderGLCard::Program program;
	RenderGLCard::GridWithStream grid;
	bool gridTried = false;
	int waveCount = 2;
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

uint32_t AvPxWaterGL_MakeStream(const void *bytes, size_t size)
{
	return grid.MakeStream(bytes, size);
}

void AvPxWaterGL_ReleaseStream(uint32_t stream)
{
	grid.ReleaseStream(stream);
}

bool AvPxWaterGL_Begin()
{
	if (!grid.IsMade() || !RenderGLCard::Ready() || !program.Make("water", "pixel", kInputs, 2) || !program.Use())
	{
		return false;
	}

	// The game's view and projection, as the Direct3D 9 draw gives them to its registers
	R_MATRIX down;

	R_MatrixTranspose(&down, &d3d.matProjection);
	program.SetFloat4s("WorldToView", ViewMatrix, 3);
	program.SetFloat4s("ProjectionDown", reinterpret_cast<const float *>(&down), 4);

	// the level editor's flat look is never on in the game
	float const editorLook[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	program.SetFloat4s("Editor", editorLook, 1);

	// As the Direct3D 9 draw: see-through by its alpha, the picture repeating and read smoothly (below), both sides, and its depth written
	ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);
	ChangeZWriteEnable(ZWRITE_ENABLED);
	streamNow = 0;
	return true;
}

bool AvPxWaterGL_Surface(const AvPxWaterSurfaceNumbers &surface)
{
	if (!RenderGLCard::BindPicture(0, (texID_t)surface.texture, true, false))
	{
		return false;
	}

	waveCount = surface.waveCount > 0 && surface.waveCount <= kAvPxWaterDrawMostWaves ? surface.waveCount : 2;
	program.SetFloat4s("Height", surface.height, 1);
	program.SetFloat4s("WaveWays", surface.ways, waveCount);
	program.SetFloat4s("Wind", surface.wind, 1);
	program.SetInt("WaveCount", waveCount);
	return true;
}

bool AvPxWaterGL_Tile(uint32_t stream, const AvPxWaterTileNumbers &tile)
{
	if (!stream)
	{
		return false;
	}

	streamNow = stream;
	program.SetFloat4s("Waves", tile.waves, waveCount);
	program.SetFloat4s("Gusts", tile.gusts, 2);
	program.SetFloat4s("SeaSides", tile.sides, 1);
	program.SetFloat4s("Tile", tile.tile, 1);
	program.SetFloat4s("Reach", tile.reach, 1);
	program.SetFloat4s("Picture", tile.picture, 1);
	program.SetFloat4s("Colour", tile.colour, 1);
	return true;
}

bool AvPxWaterGL_Area(const float *ripples, int written, uint32_t firstSquare, uint32_t squares)
{
	if (written < 0 || written > 200 || !streamNow)
	{
		return false;
	}

	if (written)
	{
		program.SetFloat4s("Ripples", ripples, written);
	}

	program.SetInt("RippleCount", written);
	return grid.DrawIndexed(streamNow, firstSquare * 6, squares * 6);
}

void AvPxWaterGL_End()
{
	streamNow = 0;
}
