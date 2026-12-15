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
// GLSL FILE), and ends with gl_Position = FromDirect3D(<place>), which this file gives it. A pixel file ends with Color = AlphaTested(<colour>).
//
// WHAT COMES IN IS CHECKED (Tao 3). Every size here is held to a bound before a byte is made, and a program that does not compile or link is written to the log with
// its text and then draws nothing: never a crash.

#ifndef RENDER_GL_CARD_H
#define RENDER_GL_CARD_H

#include <stddef.h>
#include <stdint.h>

#include <string>

#include "renderer.h"   // texID_t

namespace RenderGLCard
{
	// The most bytes of a GLSL file taken, and of one buffer made here
	size_t const kMostGlslBytes = 256 * 1024;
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
		Program();
		~Program();

		// Makes the program from shaders/glsl/avpx/<vertexName>.vsh.glsl and shaders/glsl/<pixelName>.psh.glsl, with the vertex shader's inputs at places 0, 1, 2 ... in the
		// order given. False, and the log says why once, when a file is missing or wrong or the program will not link.
		bool Make(const char *vertexName, const char *pixelName, const Input *inputs, int inputCount);
		bool IsMade() const { return program != 0; }
		void Release();

		// Makes it the program drawn with, and sends the pictures' places (Tex0 is unit 0)
		bool Use();

		// A number or numbers by name. count is how many in an array (1 for one). A name the shader does not have is quietly left out, as D3DX leaves out what a shader does
		// not use.
		void SetFloat(const char *name, float value);
		void SetInt(const char *name, int value);
		void SetFloat4s(const char *name, const float *values, int count);
		void SetFloat1s(const char *name, const float *values, int count);
		void SetMatrix4(const char *name, const float *sixteen);

	private:
		int Place(const char *name);

		uint32_t program;
		bool tried;
		struct Names;
		Names *names;
	};

	// A buffer of corners made once, from bytes in memory, with a vertex array object that reads them: the layout of the corner (its stride and inputs) is given with it.
	class Corners
	{
	public:
		Corners();
		~Corners();

		// False for no bytes, too many, or nothing OpenGL could make
		bool Make(const void *bytes, size_t size, uint32_t stride, const Input *inputs, int inputCount);
		bool IsMade() const { return array != 0; }
		void Release();

		// Triangles, three corners each, from corner first on. Refused (false) when they would read past the corners the buffer holds.
		bool DrawTriangles(uint32_t firstCorner, uint32_t triangles);

	private:
		uint32_t buffer;
		uint32_t array;
		uint32_t cornerCount;
	};

	// A picture of the game's on a unit: smooth or not, repeated or clamped past its edge. The picture's OpenGL texture is render_gl_textures.cpp's. False for no picture.
	bool BindPicture(uint32_t unit, texID_t picture, bool smooth, bool clamped);
}

#endif
