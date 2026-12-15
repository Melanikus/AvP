// render_gl_map_view.cpp: A DIRECT MAP VIEW, FOR THE PROOF ONLY. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The Linux game with a window (avp_gl) draws the level it has loaded: every polygon of the level's own rooms and still objects,
// each in one flat colour, seen through the game's own camera, through the OpenGL renderer (render_gl.cpp). No pictures on the walls, no
// lights, no aliens, no weapon, no text. It is a proof that the level's own triangles reach the screen on Linux, and nothing more.
//
// IT IS NOT THE GAME'S DRAWING. The game draws a level with its own code: kshape.cpp lights and clips each polygon and puts it on a render list,
// and d3d_render.cpp draws the lists. That path is being built for Linux separately, and when it lands this file goes, whole: it takes nothing
// from the game's drawing and the game's drawing needs nothing from it.
//
// HOW IT DRAWS.
// - Once per level, when the level starts: the level's polygons are listed, already placed in the world (AlienWaysLevel_List, the same list the
//   aliens' guide reads). A polygon the game never draws (a lid on a room, say) is left out. Each polygon becomes a fan of triangles, and its
//   corners go into the game's own VertexBuffer, in the main list's layout, with the polygon's colour: green for a floor, blue for a ceiling,
//   sand for a wall, a wall darker or lighter by the way it faces, so two walls that meet can be told apart. A buffer's corner numbers are
//   16 bits, so a level with more than 65535 corners gets more than one buffer.
// - Each frame: the camera's place and turn (the view block, Global_VDB_Ptr, as view.cpp leaves it for the frame) and the game's projection
//   make one matrix, which goes into register 0 as d3d_render.cpp puts its own there, and each buffer is drawn through the render seam's OpenGL
//   renderer, with the depth test on. Then the picture is shown.
//
// WHERE IT HOOKS IN. The game says a frame's drawing is over with ThisFramesRenderingHasFinished (winmain.cpp, every frame). That name is
// d3d_render.cpp's, which isn't built on Linux yet, so this file gives it its body until it is; then this body goes with the rest of the file.
//
// THE WINDOW IS SHOWN. The renderer that draws nothing (render_null.cpp) sets Headless to true for every run, because it has no screen, and the
// Linux window (platform_window_x11_game.cpp) keeps itself hidden while Headless is true. avp_gl has a screen, so this file sets Headless back
// to false, before the game starts; the word -renderheadless still sets it to true, as on Windows, and then the window stays hidden while it is
// drawn into (that is how this view is checked with nobody watching). On Linux, Headless changes nothing but the window: a Hudson run keeps no
// picture of its own there whatever it says (hudson.cpp, NoScreen).
//
// PICTURES FOR A CHECK. With AVP_GL_MAP_PICTURES set to frame numbers (digits and commas only, at most 8, each from 1 to 1000000), the frames
// with those numbers, counted from the level's first drawn frame, are kept as pictures in the run's own folder: gl-map-view-<frame>.ppm. The
// file's name is made here from the number only; nothing else is read from the variable.
//
// NOT BUILT ANY MORE (2026-12-15): d3d_render.cpp is built on Linux now and has ThisFramesRenderingHasFinished of its own, so this file is in no list
// of cmake/avp_sources.cmake. It stays in the tree as the proof that was shown, until the game draws Colony through d3d_render.cpp; then it is deleted.

#include "3dc.h"
#include "module.h"
#include "gamedef.h"             // AvP.MainLoopRunning: a level is being played
#include "view.h"                // Global_VDB_Ptr: the camera
#include "renderer.h"
#include "render_seam.h"
#include "render_tripwire.h"     // Headless
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "platform_gl.h"
#include "alien_ways_level.h"
#include "hudson.h"               // a Hudson run reads its film frame from the picture drawn whole (Hudson_TakePictureIfDue)

#include <GL/gl.h>

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory>
#include <vector>

unsigned long RenderGL_RefusedDraws();   // render_gl.cpp: how many draws it refused, because a corner number was past its buffer

// avp_gl has a screen: see THE WINDOW IS SHOWN, above. C++ gives every variable that starts as a plain constant (render_null.cpp's
// "bool Headless = true") its value before it runs any code like this line, so this always comes after it, and before main.
static bool const theWindowIsShown = (Headless = false, true);

namespace
{
	// One corner, as the game's main list lays it out (d3_func.cpp's mainDecl): 28 bytes
	struct Corner
	{
		float x, y, z;
		uint32_t colour;      // Direct3D's: 0xAARRGGBB
		uint32_t specular;
		float u, v;
	};

	// The most corners in one buffer: its corner numbers are 16 bits
	uint32_t const kMostCornersInABuffer = 65535;

	// The game's projection, as d3d_render.cpp's UpdateProjectionMatrix makes it: 75 degrees high, near 64, far 1000000 (millimetres)
	float const kFieldOfViewHigh = 75.0f;
	float const kNear = 64.0f;
	float const kFar = 1000000.0f;

	// One buffer of the level's corners, and the order its triangles take them in
	struct Part
	{
		VertexBuffer corners;
		IndexBuffer order;
		uint32_t triangles = 0;
	};

	VertexDeclaration layout;
	bool layoutMade = false;
	std::vector<std::unique_ptr<Part>> parts;
	r_VertexShader mainShader;   // only its name is used: register 0 is the renderer's, whichever shader asks

	bool levelWasRunning = false;
	unsigned long framesDrawn = 0;
	unsigned long framesThisLevel = 0;
	unsigned long totalCorners = 0;

	// The frames to keep as pictures (AVP_GL_MAP_PICTURES), read once
	std::vector<unsigned long> picturesAt;
	bool picturesRead = false;

	uint32_t Colour(float red, float green, float blue)
	{
		int const r = (int)(red < 0.0f ? 0.0f : red > 255.0f ? 255.0f : red);
		int const g = (int)(green < 0.0f ? 0.0f : green > 255.0f ? 255.0f : green);
		int const b = (int)(blue < 0.0f ? 0.0f : blue > 255.0f ? 255.0f : blue);
		return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
	}

	// A polygon's colour, from the way it faces. up: 1 a floor, -1 a ceiling, 0 a wall. A wall is lit as if by a light low in the sky, so its
	// shade says which way it faces; each polygon is also a little lighter or darker than the next, by its number, so the polygons of one flat
	// wall can be told apart too.
	uint32_t PolygonColour(const AlienWaysPolygon &polygon, size_t number)
	{
		float const shade = 0.86f + 0.14f * (float)((number * 2654435761u >> 16) % 100) / 100.0f;

		if (polygon.up > 0.7f)
		{
			return Colour(95.0f * shade, 165.0f * shade, 80.0f * shade);    // a floor: green
		}

		if (polygon.up < -0.7f)
		{
			return Colour(70.0f * shade, 95.0f * shade, 170.0f * shade);    // a ceiling: blue
		}

		// A wall, or a slope: sand, lit from one side (the facing's y goes down, so a light from above has y below 0)
		float const light = 0.55f + 0.45f * fabsf(0.6f * polygon.facing[0] + 0.8f * polygon.facing[2]);
		return Colour(205.0f * light * shade, 175.0f * light * shade, 130.0f * light * shade);
	}

	void ForgetTheLevel()
	{
		parts.clear();   // each buffer lets go of its memory as it goes (VertexBuffer and IndexBuffer's own Release)
		totalCorners = 0;
		framesThisLevel = 0;
	}

	// The level's polygons, into buffers. Says what it did on the error output, which a run's output keeps.
	void ListTheLevel()
	{
		ForgetTheLevel();

		if (!layoutMade)
		{
			layout.Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
			layout.Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
			layout.Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    1);
			layout.Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
			layoutMade = layout.Create();

			if (!layoutMade)
			{
				fprintf(stderr, "[gl map view] the corners' layout could not be made: nothing is drawn\n");
				return;
			}
		}

		std::vector<AlienWaysPolygon> polygons;
		std::vector<AlienWaysRange> modules;
		std::vector<AlienWaysLevelDoor> doors;
		AlienWaysLevelCounts counts;
		memset(&counts, 0, sizeof counts);

		const char *const why = AlienWaysLevel_List(&polygons, &modules, &doors, &counts);

		if (why != NULL)
		{
			fprintf(stderr, "[gl map view] the level's polygons could not be listed: %s\n", why);
			return;
		}

		// The corners and their order, a buffer's worth at a time: a polygon is never split between two buffers
		std::vector<std::vector<Corner>> corners(1);
		std::vector<std::vector<uint16_t>> order(1);
		size_t neverDrawn = 0;
		size_t badCorners = 0;
		size_t triangles = 0;

		for (size_t i = 0; i < polygons.size(); i++)
		{
			const AlienWaysPolygon &polygon = polygons[i];

			if (polygon.invisible)
			{
				neverDrawn++;
				continue;
			}

			// The list keeps 3 to kAlienWaysMostCorners corners; anything else is left out, not drawn from past the polygon's own numbers
			if (polygon.corners < 3 || polygon.corners > kAlienWaysMostCorners)
			{
				badCorners++;
				continue;
			}

			if (corners.back().size() + (size_t)polygon.corners > kMostCornersInABuffer)
			{
				corners.emplace_back();
				order.emplace_back();
			}

			std::vector<Corner> &these = corners.back();
			std::vector<uint16_t> &theseInOrder = order.back();
			uint16_t const first = (uint16_t)these.size();
			uint32_t const colour = PolygonColour(polygon, i);

			for (int c = 0; c < polygon.corners; c++)
			{
				Corner const corner = { (float)polygon.x[c], (float)polygon.y[c], (float)polygon.z[c], colour, 0, 0.0f, 0.0f };
				these.push_back(corner);
			}

			// A fan: the first corner, with each two next to each other after it
			for (int c = 1; c + 1 < polygon.corners; c++)
			{
				theseInOrder.push_back(first);
				theseInOrder.push_back((uint16_t)(first + c));
				theseInOrder.push_back((uint16_t)(first + c + 1));
				triangles++;
			}
		}

		for (size_t p = 0; p < corners.size(); p++)
		{
			if (corners[p].empty())
			{
				continue;
			}

			std::unique_ptr<Part> part(new Part);
			uint32_t const cornerCount = (uint32_t)corners[p].size();
			uint32_t const orderCount = (uint32_t)order[p].size();

			Corner *cornersIn = NULL;
			uint16_t *orderIn = NULL;

			if (!part->corners.Create(cornerCount, sizeof(Corner), USAGE_STATIC) || !part->order.Create(orderCount, USAGE_STATIC) ||
				!part->corners.Lock(reinterpret_cast<void **>(&cornersIn)) || cornersIn == NULL)
			{
				fprintf(stderr, "[gl map view] a buffer of %u corners could not be made: nothing is drawn\n", cornerCount);
				ForgetTheLevel();
				return;
			}

			memcpy(cornersIn, corners[p].data(), (size_t)cornerCount * sizeof(Corner));
			part->corners.Unlock();
			part->corners.SetSize(cornerCount);

			if (!part->order.Lock(&orderIn) || orderIn == NULL)
			{
				fprintf(stderr, "[gl map view] a buffer of %u corner numbers could not be made: nothing is drawn\n", orderCount);
				ForgetTheLevel();
				return;
			}

			memcpy(orderIn, order[p].data(), (size_t)orderCount * sizeof(uint16_t));
			part->order.Unlock();
			part->order.SetSize(orderCount);
			part->triangles = orderCount / 3;

			totalCorners += cornerCount;
			parts.push_back(std::move(part));
		}

		fprintf(stderr, "[gl map view] the level's own polygons (a direct map view for the proof): %zu listed from %d modules and %d still "
			"objects, %zu left out as never drawn, %zu with too few or too many corners; %zu triangles, %lu corners, in %zu buffers\n",
			polygons.size(), counts.modules, counts.objects, neverDrawn, badCorners, triangles, totalCorners, parts.size());
	}

	// The camera's matrix for this frame, by rows as Direct3D keeps one: from a point in the world (millimetres, y going down) to the screen.
	// view.cpp leaves VDB_Mat turned from the world to the eye (PrepareVDBForShowView), and the game turns a point as a row times it
	// (maths.cpp, _RotateVector). The eye's y is then turned to go up, as d3d_render.cpp does with each corner, and the projection comes last.
	void TheCamerasMatrix(float out[16], int width, int height)
	{
		const VIEWDESCRIPTORBLOCK &view = *Global_VDB_Ptr;
		double const turn[3][3] =
		{
			{ view.VDB_Mat.mat11 / 65536.0, view.VDB_Mat.mat12 / 65536.0, view.VDB_Mat.mat13 / 65536.0 },
			{ view.VDB_Mat.mat21 / 65536.0, view.VDB_Mat.mat22 / 65536.0, view.VDB_Mat.mat23 / 65536.0 },
			{ view.VDB_Mat.mat31 / 65536.0, view.VDB_Mat.mat32 / 65536.0, view.VDB_Mat.mat33 / 65536.0 },
		};
		double const eye[3] = { (double)view.VDB_World.vx, (double)view.VDB_World.vy, (double)view.VDB_World.vz };

		// From the world to the eye: the turn, with y turned up, and the eye's own place taken away first
		double toEye[4][4] = {};

		for (int row = 0; row < 3; row++)
		{
			for (int column = 0; column < 3; column++)
			{
				toEye[row][column] = turn[row][column] * (column == 1 ? -1.0 : 1.0);
			}
		}

		for (int column = 0; column < 3; column++)
		{
			toEye[3][column] = -(eye[0] * toEye[0][column] + eye[1] * toEye[1][column] + eye[2] * toEye[2][column]);
		}

		toEye[3][3] = 1.0;

		// The projection (d3d_render.cpp, UpdateProjectionMatrix)
		double const pi = 3.14159265358979323846;
		double const yScale = 1.0 / tan(kFieldOfViewHigh * pi / 180.0 / 2.0);
		double const aspect = (double)width / (double)height;
		double projection[4][4] = {};
		projection[0][0] = yScale / aspect;
		projection[1][1] = yScale;
		projection[2][2] = kFar / (kFar - kNear);
		projection[2][3] = 1.0;
		projection[3][2] = -kNear * kFar / (kFar - kNear);

		for (int row = 0; row < 4; row++)
		{
			for (int column = 0; column < 4; column++)
			{
				double sum = 0.0;

				for (int k = 0; k < 4; k++)
				{
					sum += toEye[row][k] * projection[k][column];
				}

				out[row * 4 + column] = (float)sum;
			}
		}
	}

	// AVP_GL_MAP_PICTURES: frame numbers, digits and commas only. Anything else, and nothing is kept.
	void ReadWhichPictures()
	{
		picturesRead = true;
		const char *const asked = getenv("AVP_GL_MAP_PICTURES");

		if (asked == NULL || asked[0] == 0)
		{
			return;
		}

		std::vector<unsigned long> frames;
		unsigned long number = 0;
		int digits = 0;

		for (const char *c = asked; ; c++)
		{
			if (*c >= '0' && *c <= '9')
			{
				if (++digits > 7)
				{
					break;   // too long: refused below
				}

				number = number * 10 + (unsigned long)(*c - '0');
				continue;
			}

			if ((*c == ',' || *c == 0) && digits > 0 && number >= 1 && number <= 1000000 && frames.size() < 8)
			{
				frames.push_back(number);
				number = 0;
				digits = 0;

				if (*c == 0)
				{
					picturesAt = frames;
					return;
				}

				continue;
			}

			break;
		}

		fprintf(stderr, "[gl map view] AVP_GL_MAP_PICTURES is not up to 8 frame numbers from 1 to 1000000 with commas between: no picture is kept\n");
	}

	// The picture now in the back buffer, as a plain PPM file, rows from the top
	void KeepThePicture(unsigned long frame, int width, int height)
	{
		char name[64];
		snprintf(name, sizeof name, "gl-map-view-%lu.ppm", frame);

		std::vector<unsigned char> pixels((size_t)width * (size_t)height * 3);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadBuffer(GL_BACK);
		glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

		FILE *const file = fopen(name, "wb");
		bool written = file != NULL;

		if (file != NULL)
		{
			fprintf(file, "P6\n%d %d\n255\n", width, height);

			for (int row = height - 1; row >= 0; row--)
			{
				written = fwrite(&pixels[(size_t)row * (size_t)width * 3], 1, (size_t)width * 3, file) == (size_t)width * 3 && written;
			}

			written = fclose(file) == 0 && written;
		}

		const VIEWDESCRIPTORBLOCK &view = *Global_VDB_Ptr;
		fprintf(stderr, "[gl map view] frame %lu %s %s (%d x %d), the eye at %d %d %d\n", frame, written ? "kept in" : "COULD NOT BE KEPT in", name,
			width, height, view.VDB_World.vx, view.VDB_World.vy, view.VDB_World.vz);
	}

	// Said once, when the program ends
	struct SayHowItWent
	{
		~SayHowItWent()
		{
			if (framesDrawn > 0)
			{
				fprintf(stderr, "[gl map view] %lu frames drawn, %lu draws refused\n", framesDrawn, RenderGL_RefusedDraws());
			}
		}
	} sayHowItWent;
}

// The frame's drawing is over: the level, drawn and shown. Outside a level (the menus, the loading), nothing is drawn here, and the window's
// own frame (platform_window_x11_game.cpp, a plain colour) is shown instead.
void ThisFramesRenderingHasFinished()
{
	bool const levelIsRunning = AvP.MainLoopRunning && Global_VDB_Ptr != NULL;

	if (levelIsRunning && !levelWasRunning)
	{
		ListTheLevel();
	}
	else if (!levelIsRunning && levelWasRunning)
	{
		ForgetTheLevel();
		PlatformGL_RendererSwaps(false);
	}

	levelWasRunning = levelIsRunning;

	int width = 0;
	int height = 0;

	if (!levelIsRunning || parts.empty() || !PlatformGL_IsReady() || !PlatformGL_Size(&width, &height) || width <= 0 || height <= 0)
	{
		return;
	}

	if (!picturesRead)
	{
		ReadWhichPictures();
	}

	PlatformGL_RendererSwaps(true);

	glViewport(0, 0, width, height);
	glClearColor(0.02f, 0.02f, 0.04f, 1.0f);
	glClearDepth(1.0);
	glDepthMask(GL_TRUE);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	float matrix[16];
	TheCamerasMatrix(matrix, width, height);
	R_SetVertexShaderConstant(mainShader, 0, CONST_MATRIX, matrix);

	RenderBackend &gl = RenderSeam_OpenGL();

	for (const std::unique_ptr<Part> &part : parts)
	{
		gl.BeginList(layout, part->corners, part->order);
		gl.SetDepthWrites(true);
		gl.SetSeeThrough(TRANSLUCENCY_OFF, false);
		gl.DrawTriangles(part->corners.GetSize(), 0, part->triangles);
		gl.EndList();
	}

	framesDrawn++;
	framesThisLevel++;

	for (unsigned long frame : picturesAt)
	{
		if (frame == framesThisLevel)
		{
			KeepThePicture(frame, width, height);
		}
	}

	// The frame is drawn whole and not shown yet: a Hudson run takes its picture or film frame from it here, as d3d_render.cpp lets it after
	// R_EndScene
	if (HudsonRunIsOn)
	{
		Hudson_TakePictureIfDue();
	}

	PlatformGL_SwapBuffers();
}
