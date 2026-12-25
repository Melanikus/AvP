// render_gl_fall.cpp: AvPx's waterfall sheets drawn with OpenGL. Written 2026-12-15 for the AvP port.
//
// d3d_render.cpp works out each sheet's numbers (AvPxFall_DrawOnCard) and hands them over (avpx_fall_card.h); this draws them, as the Direct3D 9 draw does: one small grid of
// 16 x 16 corners made once, a draw of it for each sheet, with shaders/glsl/avpx/waterfall.vsh.glsl and the game's stock pixel shader. The sheet is seen through by its alpha,
// its picture repeats and is read smoothly, both sides are drawn, and its depth is written so the water drawn after it cannot show over it.

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"
#include "render_math.h"
#include "renderStates.h"
#include "logstring.h"
#include "avpx_fall_card.h"
#include "render_gl_card.h"

#include <vector>

extern float ViewMatrix[12];   // the camera's view of the level for this frame (kshape.cpp)

// What the waterfall sheets keep for themselves: their program, their grid and whether the grid was tried
namespace
{
	// The one input of the sheets' grid: two floats a corner, from the start of it
	RenderGLCard::Input const kInputs[1] = { { "Grid", 2, 0 } };

	// The program that draws a sheet (waterfall.vsh.glsl with pixel.psh.glsl)
	RenderGLCard::Program program;
	// The grid every sheet is drawn from, made once
	RenderGLCard::Corners grid;
	// Whether the grid was made or tried; a refused grid is not tried again
	bool gridTried = false;

	// The grid as triangles of corners, square after square, as Direct3D 9's index buffer reads it (d3d_render.cpp CardGrid_Ready): (i, i+1, next) and (i+1, next+1, next)
	bool MakeTheGrid()
	{
		if (grid.IsMade())
		{
			return true;
		}

		if (gridTried)
		{
			return false;
		}

		gridTried = true;

		int const across = kAvPxFallGridCorners;
		int const squares = across - 1;
		std::vector<float> corners;

		corners.reserve((size_t)squares * squares * 6 * 2);

		for (int z = 0; z < squares; z++)
		{
			for (int x = 0; x < squares; x++)
			{
				float const x0 = (float)x, x1 = (float)(x + 1), z0 = (float)z, z1 = (float)(z + 1);
				float const triangle[12] = { x0, z0, x1, z0, x0, z1, x1, z0, x1, z1, x0, z1 };

				corners.insert(corners.end(), triangle, triangle + 12);
			}
		}

		if (!grid.Make(corners.data(), corners.size() * sizeof(float), 2 * sizeof(float), kInputs, 1))
		{
			LogString("AvPx waterfalls on OpenGL: OpenGL would not take the sheets' grid, so the waterfall sheets are not drawn");
			return false;
		}

		return true;
	}
}


// Draws the waterfall sheets of this frame: each sheet is the one grid placed by its own numbers. Does nothing when there are no sheets, or the program or the grid cannot be made.
void AvPxFallGL_Draw(const AvPxFallSheet *sheets, size_t count)
{
	if (!sheets || count == 0 || !RenderGLCard::Ready() || !MakeTheGrid() || !program.Make("waterfall", "pixel", kInputs, 1) || !program.Use())
	{
		return;
	}

	// The game's view and projection, as the Direct3D 9 draw gives them to its registers
	R_MATRIX down;

	R_MatrixTranspose(&down, &d3d.matProjection);
	program.SetFloat4s("WorldToView", ViewMatrix, 3);
	program.SetFloat4s("ProjectionDown", reinterpret_cast<const float *>(&down), 4);

	// As the main list drew a sheet: see-through by its alpha, both sides, and its depth written (set here, not left to what the draws before it happened to leave)
	ChangeZWriteEnable(ZWRITE_ENABLED);
	ChangeTranslucencyMode(TRANSLUCENCY_NORMAL);

	uint32_t const squares = (uint32_t)(kAvPxFallGridCorners - 1);
	static bool toldNoPicture = false;
	static bool toldFirst = false;

	for (size_t i = 0; i < count; i++)
	{
		AvPxFallSheet const &sheet = sheets[i];

		if (!RenderGLCard::BindPicture(0, (texID_t)sheet.texture, true, false))
		{
			if (!toldNoPicture)
			{
				LogString("AvPx waterfalls on OpenGL: a sheet's picture (" + std::to_string(sheet.texture) + ") is not one OpenGL has, so that sheet is not drawn (said once)");
				toldNoPicture = true;
			}

			continue;
		}

		if (!toldFirst)
		{
			LogString("AvPx waterfalls on OpenGL: the first sheet is drawn: its lip " + std::to_string(sheet.size[0]) + " long at " + std::to_string(sheet.place[2]) + ", " + std::to_string(sheet.size[1])
			          + " tall, in a grid of " + std::to_string(sheet.size[2]) + " x " + std::to_string(sheet.size[3]) + " squares, alpha " + std::to_string(sheet.colour[3]) + ", picture " + std::to_string(sheet.texture));
			toldFirst = true;
		}


		program.SetFloat4s("Place", sheet.place, 1);
		program.SetFloat4s("Size", sheet.size, 1);
		program.SetFloat4s("Picture", sheet.picture, 1);
		program.SetFloat4s("Colour", sheet.colour, 1);
		grid.DrawTriangles(0, squares * squares * 2);
	}
}
