// d3d9_handles.h: what the game holds for each thing the Direct3D 9 renderer made on the graphics card (a picture, a buffer, a
// shader), written without the DirectX headers. Written 2026-12-15 for the AvP port.
//
// WHY THIS FILE EXISTS. renderer.h is the line between the game and whatever draws it. It used to take in all of d3_func.h, so every
// file that only asked for a picture or a buffer also took in Direct3D 9, and no part of the game could be built without it: not on
// another system, not with a renderer that draws nothing (a server's), not with OpenGL. But the game only HOLDS these things and hands
// them back to the renderer; it never looks inside them. For that, a name is enough. So each card object below is only named here
// ("struct IDirect3DTexture9;" says such a thing exists, nothing more), and only the Direct3D 9 renderer's own files, the ones that
// include d3_func.h and so the DirectX headers, see what is inside.
//
// Each renderer has a file like this one, and renderer.h takes the one being built (this one when USE_D3D9 is set). Nothing here
// changes what the game does: these are the same types d3_func.h defined before, in the same order.

#ifndef D3D9_HANDLES_H
#define D3D9_HANDLES_H

#include <stdint.h>
#include <string>
#include <vector>

// Direct3D 9's own objects, named but not described (d3d9.h and d3dx9.h describe them, for the renderer's files only)
struct IDirect3DVertexBuffer9;
struct IDirect3DIndexBuffer9;
struct IDirect3DTexture9;
struct IDirect3DVertexDeclaration9;
struct IDirect3DVertexShader9;
struct IDirect3DPixelShader9;
struct ID3DXConstantTable;

// A list of corners on the card
struct r_VertexBuffer
{
	IDirect3DVertexBuffer9 *vertexBuffer;

	// constructor to ensure above pointer is null
	r_VertexBuffer()
	{
		vertexBuffer = 0;
	}
};

// The order those corners are joined in, on the card
struct r_IndexBuffer
{
	IDirect3DIndexBuffer9 *indexBuffer;

	// constructor to ensure above pointer is null
	r_IndexBuffer()
	{
		indexBuffer = 0;
	}
};

// A picture on the card
typedef IDirect3DTexture9 *r_Texture;

// What a corner is made of (its place, colour, place on its picture...), as the card was told
typedef IDirect3DVertexDeclaration9 *r_vertexDeclaration;

// A shader and the names of its settings. A setting's name is a D3DXHANDLE, which the DirectX headers make a const char * (d3_func.h
// checks that they still do, so this can't quietly become a different type).
struct r_VertexShader
{
	bool 			isValid;
	int32_t			refCount;
	IDirect3DVertexShader9	*shader;
	ID3DXConstantTable		*constantTable;
	r_vertexDeclaration		vertexDeclaration;
	std::string 			shaderName;
	std::vector<const char *>	constantsArray;

	// Starts with nothing made: not valid, no shader, no constant table, no declaration.
	r_VertexShader()
	{
		isValid = false;
		refCount = 0;
		shader = 0;
		constantTable = 0;
		vertexDeclaration = 0;
	}
};

// A pixel shader and the names of its settings, as r_VertexShader is for a vertex shader (with no declaration: a pixel shader needs none).
struct r_PixelShader
{
	bool			isValid;
	int32_t			refCount;
	IDirect3DPixelShader9	*shader;
	ID3DXConstantTable		*constantTable;
	std::string 			shaderName;
	std::vector<const char *>	constantsArray;

	// Starts with nothing made: not valid, no shader, no constant table.
	r_PixelShader()
	{
		isValid = false;
		refCount = 0;
		shader = 0;
		constantTable = 0;
	}
};

#endif
