// What the renderer that draws nothing calls its things. Written 2026-12-15 for the AvP port.
//
// The game keeps the pictures, buffers and shaders a renderer makes, and hands them back to it, but never looks inside them (renderer.h).
// So each renderer only has to give them names. This file gives the names for the build with no graphics at all (USE_NULL_RENDERER): the
// headless game, which loads a level and runs its frames with no screen, on any system. It has the same fields, in the same order, as the
// Direct3D 9 renderer's own file (win32/d3d9_handles.h), so code that keeps one of them (the shader pool, the buffers) builds the same way
// with either. The only difference is what the pointers point at.
//
// NullRendererThing is declared and never defined: a pointer to one can be kept, compared with 0 and handed back, and nothing can ever be
// read through it. The renderer that draws nothing makes none, so every one of these stays 0.
//
// This file includes no graphics header and no system header, so it builds the same on every system.

#ifndef RENDER_NULL_HANDLES_H
#define RENDER_NULL_HANDLES_H

#include <stdint.h>
#include <string>
#include <vector>

struct NullRendererThing;

// A vertex buffer: the corners of what is drawn
struct r_VertexBuffer
{
	NullRendererThing *vertexBuffer;

	r_VertexBuffer()
	{
		vertexBuffer = 0;
	}
};

// An index buffer: which corners make each triangle
struct r_IndexBuffer
{
	NullRendererThing *indexBuffer;

	r_IndexBuffer()
	{
		indexBuffer = 0;
	}
};

// A picture, and a description of what each corner carries
typedef NullRendererThing *r_Texture;
typedef NullRendererThing *r_vertexDeclaration;

// A vertex shader: the small program that places each corner on the screen
struct r_VertexShader
{
	bool                     isValid;
	int32_t                  refCount;
	NullRendererThing        *shader;
	NullRendererThing        *constantTable;
	r_vertexDeclaration      vertexDeclaration;
	std::string              shaderName;
	std::vector<const char *> constantsArray;

	r_VertexShader()
	{
		isValid = false;
		refCount = 0;
		shader = 0;
		constantTable = 0;
		vertexDeclaration = 0;
	}
};

// A pixel shader: the small program that colours each point of what is drawn
struct r_PixelShader
{
	bool                     isValid;
	int32_t                  refCount;
	NullRendererThing        *shader;
	NullRendererThing        *constantTable;
	std::string              shaderName;
	std::vector<const char *> constantsArray;

	r_PixelShader()
	{
		isValid = false;
		refCount = 0;
		shader = 0;
		constantTable = 0;
	}
};

#endif
