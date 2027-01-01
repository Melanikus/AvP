// render_gl_surface.h: which surface the OpenGL renderer is drawing on. Written 2026-12-15 for the AvP port.
//
// Direct3D 9 puts a pixel's centre at its corner and OpenGL at its middle, so the same place on the screen lands half a pixel off between the two.
// render_gl.cpp's FromDirect3D (the end of every vertex shader) moves each corner back by half a pixel, and to do that it needs the size of the surface
// being drawn on. The window's own surface is said at the start of every frame, by R_BeginScene. Anything that draws into a picture of another size (a
// framebuffer) says that picture's size when it makes it the surface drawn on, and the window's again when the window comes back.
#ifndef RENDER_GL_SURFACE_H
#define RENDER_GL_SURFACE_H

// width and height in pixels of the surface drawn on, or of the part of it the viewport is (the level editor's box: then surfaceWidth and surfaceHeight say the whole surface, whose
// rows gl_FragCoord counts from the bottom of, and a pixel shader's SurfaceSize is). A size under 1 in either way changes nothing
void RenderGL_SetHalfPixelFor(int width, int height, int surfaceWidth = 0, int surfaceHeight = 0);

// The window is drawn on again after something drew on a picture of its own (binding the window makes its viewport the whole window): the viewport the level editor's box last asked for
// (R_StraightBoxViewport) and the half pixel of its size; nothing when the whole window is the view
void RenderGL_ApplyTheScreenViewport();

// The size in pixels of the part of the window the view is drawn through: the level editor's box (R_StraightBoxViewport) while one is the view, else the whole window. False when OpenGL can't be
// called or no size is known. (Direct3D 9's draws ask the card's viewport for it.)
bool RenderGL_ScreenViewportSize(int *width, int *height);

// For a file that makes programs of its own (render_gl_card.cpp, AvPx's rain, waterfalls and water) and wants the same FromDirect3D as every vertex shader of the loader:
// the GLSL text they all begin with (the version line, HalfPixel, FromDirect3D, "#line 1"), so there is one copy of it, and the shift HalfPixel is given for the surface
// being drawn on now: x = 1 over its width, y = minus 1 over its height. Both only after the renderer has started
const char *RenderGL_VertexHelpers();
// Gives the four numbers of the half-pixel shift for the surface being drawn on now (x is 1 over its width, y minus 1 over its height)
void RenderGL_HalfPixel(float *fourNumbers);
// The same for a pixel shader: the GLSL text they all begin with (the version line, SurfaceSize, AlphaTested, "#line 1"), so there is one copy of it, and the two numbers
// SurfaceSize is given: the width and the height in pixels of the surface being drawn on now
const char *RenderGL_PixelHelpers();
void RenderGL_SurfaceSize(float *twoNumbers);

#endif
