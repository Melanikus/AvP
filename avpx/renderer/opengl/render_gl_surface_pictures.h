// render_gl_surface_pictures.h: the surface pictures on OpenGL (written 2026-12-15 for the AvP port). The file that does it is render_gl_surface_pictures.cpp.
//
// WHAT THEY ARE. One drawing of the frame's solid polygons into three pictures the size of the screen, for the lights to read: how far each pixel is (R32F), which way it faces (the
// normals), and what colour its texture is (surface_pictures.cpp says why, and what is left out of them). Direct3D 9 does it in surface_pictures.cpp, with the device's own calls. OpenGL does it
// here, with render_gl_targets.h's framebuffers, and gives the game the SAME names (surface_pictures.h: SurfacePictures_Ready, SurfacePictures_Draw, SurfacePictures_Normal,
// SurfacePictures_Colour ...), so the game's own code (d3d_render.cpp, pixel_lights.cpp) reads the pictures the same way on both.
//
// THE POINTERS. surface_pictures.h hands the pictures about as Direct3D 9's pointers (IDirect3DTexture9 *, IDirect3DSurface9 *, which no OpenGL renderer has). Here they are the pointers of
// GLTarget_PictureHandle (render_gl_targets.h): not Direct3D's, never to be called through, and turned back into the texture by GLTarget_TextureOfHandle where a pass puts one on a stage.
// The device the functions take (LPDIRECT3DDEVICE9) is ignored: OpenGL has one device, the window's, and Direct3D's callers pass NULL here.
//
// THE TWO TARGETS. The DISTANCE picture is a target of its own (a depth picture, which the shadows draw into alone), and the SURFACE target has three outputs, the first of them the SAME
// texture: [0] distance, [1] normals, [2] colour (render_gl_targets.h, GLTarget_CreateSurfacePictures). Both are the screen's size and are made again when it changes.

#ifndef RENDER_GL_SURFACE_PICTURES_H
#define RENDER_GL_SURFACE_PICTURES_H

#include "render_gl_targets.h"

struct IDirect3DTexture9;   // named, never Direct3D's (see THE POINTERS above)

// The renderer's start and its end (render_gl.cpp). The start makes the list of normals the pictures' draw reads (one for each corner of the main list, as Direct3D 9's start does: avpx/renderer/direct3d9/d3_func.cpp
// MakeTheSurfacePictures), when the card can draw the pictures at all; the end gives back the list, the two targets and every other target the frame made.
void GLSurfacePictures_Start(void);
// The renderer's end: gives back the list of normals and the two targets, and every other target the frame made
void GLSurfacePictures_End(void);

// Makes the two targets if they aren't there, or are not the screen's size now. True when both are. False when this card can't draw them (said once in the log) or the window is not there.
bool GLSurfacePictures_MakeTargets(void);

// The distance picture's target (R32F and an own depth), and the surface target (distance, normals, colour). 0 when they are not made.
GLTargetId GLSurfacePictures_DistanceTarget(void);
// The surface target (distance, normals, colour); 0 when it is not made
GLTargetId GLSurfacePictures_Target(void);

// The distance picture as the pointer the game passes it by (toyDepthTexture in d3d_render.cpp): GLTarget_PictureHandle of the distance target's picture. NULL when it is not made.
IDirect3DTexture9 *GLSurfacePictures_DistanceHandle(void);

// Clears the distance picture to far (1.0, the value Direct3D 9 clears its own to), as a frame's first drawing of the pictures does. False when it is not made.
bool GLSurfacePictures_ClearDistance(void);

// Empties all three: nothing in the normals and the colour (all zeros: "no surface here") and far in the distance. For a view drawn over another that already holds walls (the level editor's boxes).
bool GLSurfacePictures_Empty(void);

#endif   // RENDER_GL_SURFACE_PICTURES_H
