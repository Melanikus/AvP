// render_gl_card.h: the small piece of OpenGL that AvPx's own drawing (its rain, its waterfalls, its water) draws with. Written 2026-12-15 for the AvP port.
//
// WHY IT IS ITS OWN FILE. Direct3D 9 draws AvPx's rain, waterfalls and water with its own device calls, past the game's lists (d3d_render.cpp, AvPxRain_DrawOnCard and
// the others), because their shaders keep arrays of numbers (a hundred ripples, a wave table, thirty-two doors) that the game's one-number-at-a-time shader constants
// (renderer.h) have no room for. OpenGL's renderer (render_gl.cpp) takes the game's lists and constants as the game gives them and keeps its own record of what the
// card is set to. This is the other way in: a program of our own made from two GLSL files, buffers of our own, and numbers by their names, array and all. It reads
// nothing of render_gl.cpp's record and leaves none behind: render_gl.cpp binds its own program, layout and pictures again for every draw it makes, so what is bound here
// is never in its way. The settings of how a draw mixes and writes depth are the game's own calls (ChangeTranslucencyMode, ChangeZWriteEnable), as Direct3D's code makes
// them, so the renderer's record stays true.
//
// THE SHADERS ARE FILES. The vertex shader of a program is shaders/glsl/avpx/<name>.vsh.glsl and the pixel shader shaders/glsl/<name>.psh.glsl (the game's own
// stock pair is used: pixel.psh), both read through the game's file calls and checked: text, and no bigger than kMostGlslBytes. A vertex file's inputs are named by
// whoever makes the program (in the order they are given); it hands on vDiffuse, vSpecular and vTexture0, as the game's own shaders do (render_gl.cpp, THE RULES FOR A
// GLSL FILE), and ends with gl_Position = FromDirect3D(<place>), which the loader gives it (render_gl.cpp: RenderGL_VertexHelpers). A pixel file ends with Color = AlphaTested(<colour>)
// (RenderGL_PixelHelpers, the same text the loader puts before the game's own, SurfaceSize with it).
//
// WHAT COMES IN IS CHECKED (Tao 3). Every size here is held to a bound before a byte is made, and a program that does not compile or link is written to the log with
// its text and then draws nothing: never a crash.

#ifndef RENDER_GL_CARD_H
#define RENDER_GL_CARD_H

#include <stddef.h>
#include <stdint.h>

#include <string>

#include "renderer.h"   // texID_t
#include "render_gl_volume.h"   // the bounds of a volume

// Everything the card layer makes: programs, buffers of corners, volumes, colour writes and the water's grid
namespace RenderGLCard
{
	// The most bytes of a GLSL file taken, and of one buffer made here
	size_t const kMostGlslBytes = 256 * 1024;
	// The most bytes one buffer made here may hold
	size_t const kMostBufferBytes = 64u * 1024u * 1024u;

	// Whether OpenGL can be called now: a context is made, and its functions are found
	bool Ready();

	// A vertex shader's input: its name in the GLSL file, how many floats it reads, and where in the corner they start
	struct Input
	{
		const char *name;
		int floats;
		uint32_t offset;
	};

	// A program of two GLSL files, made the first time it is used. Each program keeps what it needs; nothing is global.
	class Program
	{
	public:
		Program();   // a program not yet made, and not yet tried
		// Lets its list of names go; the card's program is let go by Release, which whoever holds it calls
		~Program();

		// Makes the program from shaders/glsl/avpx/<vertexName>.vsh.glsl and shaders/glsl/<pixelName>.psh.glsl, with the vertex shader's inputs at places 0, 1, 2 ... in the
		// order given. False, and the log says why once, when a file is missing or wrong or the program will not link.
		bool Make(const char *vertexName, const char *pixelName, const Input *inputs, int inputCount);
		// True when the program is made
		bool IsMade() const { return program != 0; }
		// Lets the program go; Make may be tried again after it
		void Release();

		// Makes it the program drawn with, and sends the pictures' places (Tex0 is unit 0)
		bool Use();

		// A number or numbers by name. count is how many in an array (1 for one). A name the shader does not have is quietly left out, as D3DX leaves out what a shader does
		// not use.
		void SetInt(const char *name, int value);
		// Sends count numbers of four floats each to the uniform of this name; a name the shader does not have is left out
		void SetFloat4s(const char *name, const float *values, int count);

	private:
		int Place(const char *name);   // where a value of that name is in the program, from the names it has kept, or -1

		uint32_t program;
		bool tried;
		struct Names;
		Names *names;
	};

	// A buffer of corners made once, from bytes in memory, with a vertex array object that reads them: the layout of the corner (its stride and inputs) is given with it.
	class Corners
	{
	public:
		Corners();   // corners not yet made
		// Lets the buffer and its vertex array object go
		~Corners();

		// False for no bytes, too many, or nothing OpenGL could make
		bool Make(const void *bytes, size_t size, uint32_t stride, const Input *inputs, int inputCount);
		// True when the corners are made
		bool IsMade() const { return array != 0; }
		// Lets the corners go; Make may be called again after it
		void Release();

		// Triangles, three corners each, from corner first on. Refused (false) when they would read past the corners the buffer holds.
		bool DrawTriangles(uint32_t firstCorner, uint32_t triangles);

	private:
		uint32_t buffer;
		uint32_t array;
		uint32_t cornerCount;
	};

	// A cube of bytes, one a texel (a volume: a picture with three ways): made once from bytes in memory, read smoothed between its texels and wrapped at its edges on every side. The
	// star globe's noise is one (Tex1 in its pixel shader is a sampler3D). Tao 3: the size and the byte count are held to VolumeSizeIsRight (render_gl_volume.h) before a byte is made.
	class Volume
	{
	public:
		Volume();   // a volume not yet made
		// Does nothing: the texture is let go by Release
		~Volume();

		// False for no bytes, a size or byte count VolumeSizeIsRight refuses, or nothing OpenGL could make
		bool Make(uint32_t texels, const uint8_t *bytes, size_t size);
		// True when the volume is made
		bool IsMade() const { return texture != 0; }
		// How many texels each way the volume has; 0 until it is made
		uint32_t Texels() const { return texels; }
		// Lets the volume go; Make may be called again after it
		void Release();

		// On a unit (0 to 7), for the shader's TexN to read. False for nothing made
		bool Bind(uint32_t unit);

	private:
		uint32_t texture;
		uint32_t texels;
	};

	// The card's colour writes, set for one drawing and put back as they were when this goes out of scope (the star globe writes no alpha: the game's sky passes read an alpha of half or
	// under as sky). Nothing is set when OpenGL can't be called.
	class ColourWrites
	{
	public:
		ColourWrites(bool red, bool green, bool blue, bool alpha);   // sets which colours are written, keeping how they were
		// Puts the colour writes back as they were before this was made
		~ColourWrites();

	private:
		bool changed;
		unsigned char was[4];
	};

	// A grid of corners with its index numbers (stream 0: two floats a corner), drawn with a second buffer of corners (stream 1: four shorts a corner, read as they are)
	// that is chosen at every draw, as Direct3D 9's second stream is. AvPx's water is drawn so: one grid for every tile, and the level's own numbers for each corner of a tile.
	class GridWithStream
	{
	public:
		GridWithStream();   // a grid not yet made
		// Lets the grid, its index numbers and its vertex array object go
		~GridWithStream();

		// The grid's corners (two floats each) and index numbers (16 bits), as the vertex shader's first two inputs, at places 0 and 1. False for no corners, too many, or an
		// index number that names no corner.
		bool Make(const float *corners, size_t cornerCount, const uint16_t *indices, size_t indexCount);
		// True when the grid is made
		bool IsMade() const { return array != 0; }
		// Lets the grid go; Make may be called again after it
		void Release();

		// A buffer of corners of the second stream, made from bytes in memory (eight bytes a corner, one per corner of the grid): its name, or 0 when refused. Let go of with
		// ReleaseStream.
		uint32_t MakeStream(const void *bytes, size_t size);
		// Lets one second-stream buffer go; a number that is not one made here is left alone
		void ReleaseStream(uint32_t stream);

		// Triangles: indexCount index numbers from firstIndex on, with this second stream. Refused (false) when they would read past the indices, or the stream is not one made here.
		bool DrawIndexed(uint32_t stream, uint32_t firstIndex, uint32_t indexCount);

	private:
		uint32_t cornerBuffer;
		uint32_t indexBuffer;
		uint32_t array;
		uint32_t cornerCount;
		uint32_t indexCount;
		uint32_t streamBytes;   // the size every second stream must be: eight bytes a corner
	};

	// A picture of the game's on a unit: smooth or not, repeated or clamped past its edge. The picture's OpenGL texture is render_gl_textures.cpp's. False for no picture.
	bool BindPicture(uint32_t unit, texID_t picture, bool smooth, bool clamped);

	// The same for an OpenGL texture by its name (a picture the card was drawn into: render_gl_targets.h GLTarget_Colour). False for 0.
	bool BindTexture(uint32_t unit, uint32_t texture, bool smooth, bool clamped);
}

#endif
