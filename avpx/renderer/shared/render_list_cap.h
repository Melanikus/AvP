// render_list_cap.h: how much one drawn list may carry on the OpenGL renderer. Written 2026-12-20 for the AvP port.
//
// WHY. The OpenGL renderer sends a list of corners from memory in one piece, and refuses a list over kRenderListMostBytes (render_gl.cpp, DrawPrimitivesFromMemory). Direct3D 9's
// DrawPrimitiveUP has no such cap, so the editor's drawing cut its triangles at 16,000 a list, a number made for Direct3D: with the 28-byte corners of D3DLVERTEX that is 1,344,000
// bytes, over the cap, and a run of more than 12,483 triangles was refused whole, silently. The cut is now made from the bytes, here, and both the renderer and the callers read it.
//
// Plain sums, no renderer inside, so a test can run them (tests/render_list_cap_test.cpp).
#pragma once

#include <stddef.h>

// the most bytes one list may hold: the OpenGL renderer's own cap (render_gl.cpp's kMostListBytes is this number)
size_t const kRenderListMostBytes = 1024 * 1024;

// The most triangles in one list of corners of cornerBytes each: three corners to a triangle
inline size_t RenderList_MostTriangles(size_t cornerBytes)
{
	// three corners to a triangle; at least one, so a corner too big for a list never makes a list of none
	size_t const most = kRenderListMostBytes / (3 * (cornerBytes ? cornerBytes : 1));

	return most ? most : 1;
}

// The most corners in one list of lines: two corners to a line, so an even number
inline size_t RenderList_MostLineCorners(size_t cornerBytes)
{
	size_t const corners = kRenderListMostBytes / (cornerBytes ? cornerBytes : 1);
	size_t const even = corners - corners % 2;

	return even ? even : 2;
}
