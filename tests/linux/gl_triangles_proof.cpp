// gl_triangles_proof.cpp: the OpenGL renderer's first picture. Written 2026-12-15 for the AvP port (GL sub-MVP 2).
//
// WHAT IT SHOWS. A window with a cube turning slowly, each of its eight corners its own colour, and two flat triangles that cut through each
// other below it. Each triangle is drawn the way the game will draw its own: the corners go into the game's VertexBuffer and IndexBuffer,
// in the game's own corner layout (the main list's: place, colour, second colour, picture place), placed relative to the eye on the CPU (as the
// game places its own), with the game's projection set in register 0 as d3d_render.cpp sets it, and drawn through the render seam's OpenGL
// renderer (3dc/render_gl.cpp). Where the two triangles cut through each other, the one nearer the eye is seen: the depth test works.
//
//   gl_triangles_proof [--hidden] [--frames N] [--picture file.ppm]
//     --hidden          the window is made and drawn to, and never shown on a screen (a check with no one watching)
//     --frames N        stops after N frames (otherwise it runs until its window is closed, or Escape is pressed)
//     --picture FILE    keeps the 30th frame (or the last, if fewer) as a picture, in the plain PPM format, before it is shown
//
// It ends with a line that says how many frames it drew and how many draws the renderer refused (0 is right), and exits with 1 if it could not
// open its window or a draw was refused.
//
// Built by tests/linux/run-gl-proof.sh, with 3dc/render_gl.cpp, the game's buffer files and the X11 window (posix/platform_window_x11.cpp).

#include "render_seam.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "platform_gl.h"
#include "platform_x11.h"

#include <GL/gl.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vector>

unsigned long RenderGL_RefusedDraws();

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

	int const kWidth = 800;
	int const kHeight = 600;

	// The projection as d3d_render.cpp's UpdateProjectionMatrix makes it: 75 degrees high, the window's shape, near 64 and far 100000 (game units)
	void TheGamesProjection(float m[16])
	{
		float const pi = 3.14159265f;
		float const fovY = 75.0f * pi / 180.0f;
		float const aspect = (float)kWidth / (float)kHeight;
		float const zNear = 64.0f;
		float const zFar = 100000.0f;
		float const yScale = 1.0f / tanf(fovY / 2.0f);
		float const xScale = yScale / aspect;

		memset(m, 0, 16 * sizeof(float));
		m[0] = xScale;                              // _11
		m[5] = yScale;                              // _22
		m[10] = zFar / (zFar - zNear);              // _33
		m[11] = 1.0f;                               // _34
		m[14] = -zNear * zFar / (zFar - zNear);     // _43
	}

	uint32_t Colour(int red, int green, int blue)
	{
		return 0xFF000000u | ((uint32_t)red << 16) | ((uint32_t)green << 8) | (uint32_t)blue;
	}

	// The picture now in the window's back buffer, as a PPM file (rows from the top)
	bool KeepThePicture(const char *name)
	{
		std::vector<unsigned char> pixels((size_t)kWidth * kHeight * 3);

		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadBuffer(GL_BACK);
		glReadPixels(0, 0, kWidth, kHeight, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

		FILE *const file = fopen(name, "wb");

		if (!file)
		{
			return false;
		}

		fprintf(file, "P6\n%d %d\n255\n", kWidth, kHeight);

		for (int row = kHeight - 1; row >= 0; row--)
		{
			fwrite(&pixels[(size_t)row * kWidth * 3], 1, (size_t)kWidth * 3, file);
		}

		return fclose(file) == 0;
	}
}

int main(int argc, char **argv)
{
	bool hidden = false;
	long frames = -1;
	const char *pictureName = 0;

	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--hidden") == 0)
		{
			hidden = true;
		}
		else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
		{
			frames = strtol(argv[++i], 0, 10);
		}
		else if (strcmp(argv[i], "--picture") == 0 && i + 1 < argc)
		{
			pictureName = argv[++i];
		}
		else
		{
			fprintf(stderr, "usage: gl_triangles_proof [--hidden] [--frames N] [--picture file.ppm]\n");
			return 2;
		}
	}

	if (!X11Window_Open(kWidth, kHeight, !hidden, "AvP: the OpenGL renderer's first triangles") || !PlatformGL_MakeContext())
	{
		fprintf(stderr, "gl_triangles_proof: no window: %s\n", X11Window_Why());
		return 1;
	}

	PlatformGL_RendererSwaps(true);
	printf("gl_triangles_proof: OpenGL %s, %s, %s\n", (const char *)glGetString(GL_VERSION), (const char *)glGetString(GL_RENDERER),
		(const char *)glGetString(GL_VENDOR));

	// The game's main layout and buffers
	VertexDeclaration layout;
	layout.Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	layout.Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
	layout.Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    1);
	layout.Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);

	VertexBuffer corners;
	IndexBuffer order;

	if (!layout.Create() || !corners.Create(64, sizeof(Corner), USAGE_DYNAMIC) || !order.Create(256, USAGE_DYNAMIC))
	{
		fprintf(stderr, "gl_triangles_proof: the buffers could not be made\n");
		return 1;
	}

	float projection[16];
	TheGamesProjection(projection);
	r_VertexShader mainShader;

	// The cube: eight corners, each its own colour, and its six sides as two triangles each
	float const cube[8][3] = { {-1,-1,-1}, {1,-1,-1}, {1,1,-1}, {-1,1,-1}, {-1,-1,1}, {1,-1,1}, {1,1,1}, {-1,1,1} };
	uint32_t const cubeColours[8] = { Colour(255,0,0), Colour(0,255,0), Colour(0,0,255), Colour(255,255,0),
		Colour(255,0,255), Colour(0,255,255), Colour(255,255,255), Colour(255,128,0) };
	uint16_t const cubeSides[36] = { 0,1,2, 0,2,3, 4,6,5, 4,7,6, 0,4,5, 0,5,1, 3,2,6, 3,6,7, 0,3,7, 0,7,4, 1,5,6, 1,6,2 };

	long frame = 0;
	bool running = true;
	struct timespec started;
	clock_gettime(CLOCK_MONOTONIC, &started);

	while (running && (frames < 0 || frame < frames))
	{
		X11Event event;

		while (X11Window_NextEvent(&event))
		{
			if (event.kind == kX11CloseAsked || (event.kind == kX11Key && event.down && event.code == 9))   // 9: Escape's key code
			{
				running = false;
			}
		}

		struct timespec now;
		clock_gettime(CLOCK_MONOTONIC, &now);
		float const seconds = (float)(now.tv_sec - started.tv_sec) + (float)(now.tv_nsec - started.tv_nsec) / 1e9f;
		float const turn = hidden ? (float)frame * 0.02f : seconds * 0.6f;

		// The corners, placed relative to the eye on the CPU, as the game places its own: the cube turned, 4500 units ahead and above the middle
		Corner *c = 0;

		if (!corners.Lock(reinterpret_cast<void **>(&c)))
		{
			fprintf(stderr, "gl_triangles_proof: the corners' buffer could not be locked\n");
			return 1;
		}

		float const ca = cosf(turn), sa = sinf(turn), cb = cosf(turn * 0.7f), sb = sinf(turn * 0.7f);

		for (int i = 0; i < 8; i++)
		{
			float const x = cube[i][0] * 800.0f, y = cube[i][1] * 800.0f, z = cube[i][2] * 800.0f;
			float const x1 = x * ca + z * sa, z1 = -x * sa + z * ca;      // about the up axis
			float const y1 = y * cb - z1 * sb, z2 = y * sb + z1 * cb;     // then about the side axis

			c[i].x = x1;
			c[i].y = y1 + 900.0f;
			c[i].z = z2 + 4500.0f;
			c[i].colour = cubeColours[i];
			c[i].specular = 0;
			c[i].u = c[i].v = 0.0f;
		}

		// Two flat triangles below the cube, one red-to-yellow and one blue-to-cyan. They lean opposite ways (the red one's left corner is far
		// and its right corner near, the blue one the other way round), so they cut through each other down the middle: left of the cut the
		// blue one is nearer and is seen, right of it the red one
		Corner const flat[6] =
		{
			{ -1300.0f, -1000.0f, 3400.0f, Colour(255,40,40),  0, 0, 0 },
			{   900.0f,  -800.0f, 2000.0f, Colour(255,220,0),  0, 0, 0 },
			{  -200.0f,   300.0f, 2700.0f, Colour(255,40,40),  0, 0, 0 },
			{  1300.0f, -1000.0f, 3400.0f, Colour(40,80,255),  0, 0, 0 },
			{  -900.0f,  -800.0f, 2000.0f, Colour(0,230,230),  0, 0, 0 },
			{   200.0f,   300.0f, 2700.0f, Colour(40,80,255),  0, 0, 0 },
		};
		memcpy(&c[8], flat, sizeof flat);
		corners.Unlock();
		corners.SetSize(14);

		uint16_t *o = 0;

		if (!order.Lock(&o))
		{
			fprintf(stderr, "gl_triangles_proof: the order's buffer could not be locked\n");
			return 1;
		}

		memcpy(o, cubeSides, sizeof cubeSides);
		for (int i = 0; i < 6; i++)
		{
			o[36 + i] = (uint16_t)(8 + i);
		}
		order.Unlock();
		order.SetSize(42);

		// The frame: cleared, the projection in register 0 as d3d_render.cpp sets it, then the list through the seam's OpenGL renderer
		glViewport(0, 0, kWidth, kHeight);
		glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
		glClearDepth(1.0);
		glDepthMask(GL_TRUE);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		R_SetVertexShaderConstant(mainShader, 0, CONST_MATRIX, projection);

		RenderBackend &gl = RenderSeam_OpenGL();
		gl.BeginList(layout, corners, order);
		gl.SetDepthWrites(true);
		gl.SetSeeThrough(TRANSLUCENCY_OFF, false);
		gl.DrawTriangles(corners.GetSize(), 0, 12);    // the cube
		gl.DrawTriangles(corners.GetSize(), 36, 2);    // the two flat triangles
		gl.EndList();

		frame++;

		if (pictureName && (frame == 30 || frame == frames))
		{
			if (!KeepThePicture(pictureName))
			{
				fprintf(stderr, "gl_triangles_proof: the picture could not be written to %s\n", pictureName);
			}
			else
			{
				printf("gl_triangles_proof: frame %ld kept in %s\n", frame, pictureName);
			}

			pictureName = 0;
		}

		PlatformGL_SwapBuffers();
	}

	printf("gl_triangles_proof: %ld frames drawn, %lu draws refused\n", frame, RenderGL_RefusedDraws());
	return RenderGL_RefusedDraws() == 0 ? 0 : 1;
}
