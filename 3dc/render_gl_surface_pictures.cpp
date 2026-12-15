// render_gl_surface_pictures.cpp: the surface pictures on OpenGL (written 2026-12-15 by Melanikus for the AvP port). render_gl_surface_pictures.h says what they are and how they are
// handed about; surface_pictures.cpp is Direct3D 9's own and its comments say why the pictures exist and what they leave out. This file gives the game the same functions
// (surface_pictures.h), answered with render_gl_targets.h's framebuffers.
//
// THE DRAW, step for step as SurfacePictures_Draw in surface_pictures.cpp does it:
//   1. the normals and the colour are emptied (all zeros: "no surface here"), unless this drawing adds to walls a list drawn early put there (addToWhatIsThere); the distance was cleared by
//      the caller
//   2. the three pictures become the places drawn into (GLTarget_Bind: outputs 0, 1 and 2 of surface.psh), after the world's depth and stencil are copied into the surface target's own depth
//      (GLTarget_CopyWorldDepth: Direct3D 9 draws with the screen's depth shared, and this is how OpenGL gets the same numbers)
//   3. the card's settings for this drawing (the depth test, no depth writes, all colours written, nothing mixed, both sides drawn, no stencil, the surfaces "a hair nearer"), the
//      surface shader pair, its numbers by Direct3D's register numbers (the projection turned over in c0 to c3, the route in c4, the world's directions in the pixel shader's c0 to c3),
//      and the second stream of the corners (the normals the frame wrote: surface_normals.h)
//   4. the game's list drawn again with the surface layout (RenderList::DrawOpaqueAgain), and everything given back
//
// THE CARD'S SETTINGS ARE PUT BACK as they were found, each one read and written back (a Saved, below), so the renderer's own record of the card (render_gl.cpp, render_gl_states.cpp) is as
// true after as before.
//
// WHAT IS NOT HERE. Relief (the height pictures and the walk through them) and the fixed buffer of walls (surface_static.h) are held on OpenGL, so the draw never takes either route, and the
// two answers about relief are no. The compare and the picture of the normals (DrawWalls, ShowNormals) are Direct3D 9's checking tools and answer nothing here.

#include "surface_pictures.h"
#include "render_gl_surface_pictures.h"

#include <GL/glcorearb.h>   // the Khronos header (dependencies/khronos-opengl): OpenGL's types, its numbers and its functions' types

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"
#include "render_math.h"
#include "render_gl_passes.h"
#include "render_tripwire.h"   // Headless
#include "platform_gl.h"
#include "RenderList.h"
#include "ShaderManager.h"
#include "VertexDeclaration.h"
#include "surface_normals.h"
#include "render_start.h"   // kMainListCorners
#include "logstring.h"

#include <string.h>
#include <stdlib.h>
#include <string>

extern RenderList *mainList;
extern float ShadowSurfaceBias;   // d3d_render.cpp, -shadowbiassteps=N: how much nearer the surface pictures draw, in the depth buffer's own numbers

// The OpenGL functions this file calls, looked up once by name through the window, as render_gl.cpp does for its own
#define AVP_SURFACE_GL_FUNCTIONS(X) \
	X(PFNGLGETINTEGERVPROC, GetIntegerv) \
	X(PFNGLGETBOOLEANVPROC, GetBooleanv) \
	X(PFNGLGETFLOATVPROC, GetFloatv) \
	X(PFNGLISENABLEDPROC, IsEnabled) \
	X(PFNGLENABLEPROC, Enable) \
	X(PFNGLDISABLEPROC, Disable) \
	X(PFNGLDEPTHFUNCPROC, DepthFunc) \
	X(PFNGLDEPTHMASKPROC, DepthMask) \
	X(PFNGLCOLORMASKPROC, ColorMask) \
	X(PFNGLPOLYGONOFFSETPROC, PolygonOffset) \
	X(PFNGLVIEWPORTPROC, Viewport) \
	X(PFNGLGETERRORPROC, GetError) \
	X(PFNGLGENQUERIESPROC, GenQueries) \
	X(PFNGLBEGINQUERYPROC, BeginQuery) \
	X(PFNGLENDQUERYPROC, EndQuery) \
	X(PFNGLGETQUERYOBJECTUIVPROC, GetQueryObjectuiv)

namespace
{
	struct GLFunctions
	{
#define AVP_SURFACE_GL_MEMBER(type, name) type name;
		AVP_SURFACE_GL_FUNCTIONS(AVP_SURFACE_GL_MEMBER)
#undef AVP_SURFACE_GL_MEMBER
	};

	GLFunctions gl;
	bool functionsTried = false;
	bool functionsFound = false;

	bool EnsureFunctions()
	{
		if (functionsTried)
		{
			return functionsFound;
		}

		if (!PlatformGL_IsReady())
		{
			return false;   // no context yet: ask again later
		}

		functionsTried = true;

		bool all = true;

#define AVP_SURFACE_GL_LOAD(type, name) \
		{ \
			void *const address = PlatformGL_ProcAddress("gl" #name); \
			gl.name = reinterpret_cast<type>(address); \
			all = all && address != NULL; \
		}
		AVP_SURFACE_GL_FUNCTIONS(AVP_SURFACE_GL_LOAD)
#undef AVP_SURFACE_GL_LOAD

		functionsFound = all;

		if (!all)
		{
			LogString("surface pictures: this OpenGL has not the functions the surface pictures need, so they stay off");
		}

		return all;
	}

	// The two targets, and why the pictures are off if they are
	GLTargetId distanceTarget = 0;
	GLTargetId surfaceTarget = 0;
	int targetsWidth = 0;
	int targetsHeight = 0;
	bool picturesFailed = false;
	const char *shaderUsedLast = "nothing yet";

	// What the run asked of the draw, said once in the log at the end (the way to see whether the pictures were drawn at all, and why not)
	long drawsAsked = 0;
	long drawsDone = 0;
	long drawsWithNoTargets = 0;
	long drawsWithNoWorldDepth = 0;

	void GiveTheTargetsBack()
	{
		GLTarget_Release(surfaceTarget);   // the one that took the distance picture goes first
		GLTarget_Release(distanceTarget);
		surfaceTarget = 0;
		distanceTarget = 0;
		targetsWidth = 0;
		targetsHeight = 0;
	}

	// Whether the shaders and the list of normals the draw needs are there (CardCanDoThis in surface_pictures.cpp, the same three)
	bool WhatTheDrawNeedsIsThere()
	{
		if (d3d.surfaceEffect == kNullEffectID || !d3d.surfaceDecl || !SurfaceNormals_Ready())
		{
			LogString("surface pictures: the shaders or the list of normals aren't there, so they stay off");
			return false;
		}

		return true;
	}

	// The card's settings a drawing changes, as found
	struct Saved
	{
		GLboolean depthTest = GL_FALSE;
		GLboolean blend = GL_FALSE;
		GLboolean cull = GL_FALSE;
		GLboolean stencil = GL_FALSE;
		GLboolean offsetFill = GL_FALSE;
		GLboolean depthWrites = GL_TRUE;
		GLboolean colourWrites[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
		GLint depthFunction = GL_LESS;
		GLfloat offsetFactor = 0.0f;
		GLfloat offsetUnits = 0.0f;
		GLint viewport[4] = { 0, 0, 0, 0 };
	};

	void Capture(Saved *saved)
	{
		saved->depthTest = gl.IsEnabled(GL_DEPTH_TEST);
		saved->blend = gl.IsEnabled(GL_BLEND);
		saved->cull = gl.IsEnabled(GL_CULL_FACE);
		saved->stencil = gl.IsEnabled(GL_STENCIL_TEST);
		saved->offsetFill = gl.IsEnabled(GL_POLYGON_OFFSET_FILL);
		gl.GetBooleanv(GL_DEPTH_WRITEMASK, &saved->depthWrites);
		gl.GetBooleanv(GL_COLOR_WRITEMASK, saved->colourWrites);
		gl.GetIntegerv(GL_DEPTH_FUNC, &saved->depthFunction);
		gl.GetFloatv(GL_POLYGON_OFFSET_FACTOR, &saved->offsetFactor);
		gl.GetFloatv(GL_POLYGON_OFFSET_UNITS, &saved->offsetUnits);
		gl.GetIntegerv(GL_VIEWPORT, saved->viewport);
	}

	void Enable(GLenum what, bool on)
	{
		if (on)
		{
			gl.Enable(what);
		}
		else
		{
			gl.Disable(what);
		}
	}

	void PutBack(const Saved &saved)
	{
		Enable(GL_DEPTH_TEST, saved.depthTest == GL_TRUE);
		Enable(GL_BLEND, saved.blend == GL_TRUE);
		Enable(GL_CULL_FACE, saved.cull == GL_TRUE);
		Enable(GL_STENCIL_TEST, saved.stencil == GL_TRUE);
		Enable(GL_POLYGON_OFFSET_FILL, saved.offsetFill == GL_TRUE);
		gl.DepthMask(saved.depthWrites);
		gl.ColorMask(saved.colourWrites[0], saved.colourWrites[1], saved.colourWrites[2], saved.colourWrites[3]);
		gl.DepthFunc((GLenum)saved.depthFunction);
		gl.PolygonOffset(saved.offsetFactor, saved.offsetUnits);
		gl.Viewport(saved.viewport[0], saved.viewport[1], saved.viewport[2], saved.viewport[3]);
	}

	// A step of the depth buffer, for the bias: the 24-bit depth buffer the window and the targets have counts its depth in steps of 1 / 2^24
	const float kDepthStep = 1.0f / 16777216.0f;
}

// ---- WHAT THE GAME (d3d_render.cpp, pixel_lights.cpp) ASKS ----

bool SurfacePictures_CardCanDrawThem(LPDIRECT3DDEVICE9)
{
	// A run with no screen (-renderheadless) has no card to draw them
	if (Headless || !PlatformGL_IsReady() || !EnsureFunctions())
	{
		return false;
	}

	return GLTarget_CanDrawInto(kGLTargetR32F) && GLTarget_CanDrawInto(kGLTargetRGBA8);
}

void GLSurfacePictures_Start(void)
{
	// This list is filled and emptied every frame, and only the surface pictures read it, so a card that can't draw them skips it
	if (SurfacePictures_CardCanDrawThem(NULL))
	{
		SurfaceNormals_Create(kMainListCorners);   // one for each of the main list's corners: the same room
	}
}

void GLSurfacePictures_End(void)
{
	LogString("surface pictures: " + std::to_string(drawsAsked) + " draws asked, " + std::to_string(drawsDone) + " drawn, " + std::to_string(drawsWithNoTargets) + " with no targets, " + std::to_string(drawsWithNoWorldDepth) + " with no world depth to copy");
	SurfacePictures_Release();   // the two targets
	SurfaceNormals_Release();
	GLTarget_ReleaseAll();
}

bool GLSurfacePictures_MakeTargets(void)
{
	int width = 0, height = 0;

	if (!PlatformGL_Size(&width, &height) || width < 1 || height < 1 || !EnsureFunctions())
	{
		return false;
	}

	if (distanceTarget != 0 && surfaceTarget != 0 && targetsWidth == width && targetsHeight == height)
	{
		return true;
	}

	if (picturesFailed)
	{
		return false;
	}

	// not there, or the screen changed its size: made again
	GiveTheTargetsBack();

	if (!SurfacePictures_CardCanDrawThem(NULL) || !WhatTheDrawNeedsIsThere())
	{
		picturesFailed = true;
		return false;
	}

	distanceTarget = GLTarget_CreateDistancePicture(width, height);
	surfaceTarget = distanceTarget != 0 ? GLTarget_CreateSurfacePictures(width, height, distanceTarget) : 0;

	if (distanceTarget == 0 || surfaceTarget == 0)
	{
		GiveTheTargetsBack();
		picturesFailed = true;
		LogString("surface pictures: the card wouldn't make them, so they stay off until the screen's size changes");
		return false;
	}

	targetsWidth = width;
	targetsHeight = height;
	return true;
}

bool SurfacePictures_Ready(LPDIRECT3DDEVICE9)
{
	return GLSurfacePictures_MakeTargets();
}

GLTargetId GLSurfacePictures_DistanceTarget(void)
{
	return distanceTarget;
}

GLTargetId GLSurfacePictures_Target(void)
{
	return surfaceTarget;
}

IDirect3DTexture9 *GLSurfacePictures_DistanceHandle(void)
{
	return reinterpret_cast<IDirect3DTexture9 *>(GLTarget_PictureHandle(distanceTarget, 0));
}

bool GLSurfacePictures_ClearDistance(void)
{
	return distanceTarget != 0 && GLTarget_ClearColour(distanceTarget, 0, 1.0f, 1.0f, 1.0f, 1.0f);
}

bool GLSurfacePictures_Empty(void)
{
	return surfaceTarget != 0 && GLSurfacePictures_ClearDistance() && GLTarget_ClearColour(surfaceTarget, 1, 0, 0, 0, 0) && GLTarget_ClearColour(surfaceTarget, 2, 0, 0, 0, 0);
}

// The screen changed its size, or the renderer is ending: given back, and made again at the next ask
void SurfacePictures_Release()
{
	GiveTheTargetsBack();
	picturesFailed = false;
}

bool SurfacePictures_ReliefCouldRun()
{
	return false;   // held on OpenGL
}

bool SurfacePictures_ReliefCanRun()
{
	return false;
}

bool SurfacePictures_LastDrawWasFromBuffer()
{
	return false;   // the fixed buffer of walls is held on OpenGL
}

// The pixel shader's c0 to c3 for surface.psh: the world's three directions in the light list's space, and the relief walk's numbers (none: relief is held, so the walk is off and the two
// flips are their starting 1)
void SurfacePictures_SetReliefConstants(LPDIRECT3DDEVICE9, const float *worldAxes, bool)
{
	float const constants[4 * 4] =
	{
		worldAxes[0], worldAxes[1], worldAxes[2], 0.0f,
		worldAxes[3], worldAxes[4], worldAxes[5], 0.0f,
		worldAxes[6], worldAxes[7], worldAxes[8], 0.0f,
		0.0f, 1.0f, 1.0f, 0.0f,
	};

	RenderGL_SetPixelRegisters(0, constants, 4);
}

bool SurfacePictures_Draw(LPDIRECT3DDEVICE9, IDirect3DSurface9 *, const float *worldAxes, bool, bool, bool, bool backwards, bool addToWhatIsThere)
{
	drawsAsked++;

	if (!GLSurfacePictures_MakeTargets() || worldAxes == NULL)
	{
		drawsWithNoTargets++;
		return false;
	}

	// 1. the normals and the colour emptied, unless this drawing adds to walls drawn early
	if (!addToWhatIsThere)
	{
		GLTarget_ClearColour(surfaceTarget, 1, 0, 0, 0, 0);
		GLTarget_ClearColour(surfaceTarget, 2, 0, 0, 0, 0);
	}

	// 2. the three pictures are what is drawn into, with the world's depth to test against
	Saved saved;

	Capture(&saved);

	if (!GLTarget_CopyWorldDepth(surfaceTarget) || !GLTarget_Bind(surfaceTarget))
	{
		GLTarget_BindScreen();
		PutBack(saved);
		drawsWithNoWorldDepth++;
		return false;
	}

	// 3. the card's settings for it: depth tested against the world's but not written, every colour written, nothing mixed, both sides, no stencil, and a hair nearer (the surfaces are the ones
	// the game has just drawn, so rounding would leave specks of them behind the game's own: surface_pictures.cpp, ToyDrawPictures, says how far)
	gl.Enable(GL_DEPTH_TEST);
	gl.DepthFunc(GL_LEQUAL);
	gl.DepthMask(GL_FALSE);
	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	gl.Disable(GL_BLEND);
	gl.Disable(GL_CULL_FACE);
	gl.Disable(GL_STENCIL_TEST);
	gl.Enable(GL_POLYGON_OFFSET_FILL);
	gl.PolygonOffset(0.0f, ShadowSurfaceBias / kDepthStep);

	shaderUsedLast = "surface.psh";

	// the world's directions for the shader to turn each normal the way the camera does, and the route (0: nothing was drawn from the fixed buffer, so nothing is left out here)
	SurfacePictures_SetReliefConstants(NULL, worldAxes, false);

	R_MATRIX projectionDown;

	R_MatrixTranspose(&projectionDown, &d3d.matProjection);   // a matrix is read down its columns in the shader's registers

	float const route[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	RenderGL_SetVertexRegisters(0, reinterpret_cast<const float *>(&projectionDown), 4);
	RenderGL_SetVertexRegisters(4, route, 1);

	d3d.effectSystem->SetActive(d3d.surfaceEffect);
	SurfaceNormals_UseList();

	// 4. the game's list drawn again with the surface layout, and everything given back
	static const char *const debugWord = getenv("NEWT_SURF_DEBUG");
	int const debugMode = debugWord ? atoi(debugWord) : 0;
	GLuint query = 0;

	if (debugMode)
	{
		if (debugMode == 1) { gl.DepthFunc(GL_ALWAYS); }
		if (debugMode == 2) { gl.Disable(GL_DEPTH_TEST); }
		gl.GenQueries(1, &query);
		gl.BeginQuery(GL_SAMPLES_PASSED, query);
	}

	mainList->DrawOpaqueAgain(d3d.surfaceDecl, false, false, backwards);

	if (debugMode)
	{
		gl.EndQuery(GL_SAMPLES_PASSED);
		GLuint passed = 0;
		gl.GetQueryObjectuiv(query, GL_QUERY_RESULT, &passed);
		if (drawsAsked < 4 || drawsAsked % 100 == 0)
		{
			LogString("surface pictures DEBUG " + std::to_string(debugMode) + ": draw " + std::to_string(drawsAsked) + " samples passed " + std::to_string(passed) + ", GL error " + std::to_string(gl.GetError()) + ", list items " + std::to_string(mainList->GetSize()));
		}
	}
	SurfaceNormals_StopUsingList();
	GLTarget_BindScreen();
	PutBack(saved);
	drawsDone++;
	return true;
}

// Direct3D 9's checking tools: the surface pictures drawn from a list of walls twice to compare the routes, and the picture of the normals on the screen. Nothing here to compare or show.
bool SurfacePictures_DrawWalls(LPDIRECT3DDEVICE9, IDirect3DSurface9 *, bool)
{
	return false;
}

void SurfacePictures_ShowNormals(LPDIRECT3DDEVICE9)
{
}

IDirect3DTexture9 *SurfacePictures_Normal()
{
	return reinterpret_cast<IDirect3DTexture9 *>(GLTarget_PictureHandle(surfaceTarget, 1));
}

IDirect3DTexture9 *SurfacePictures_Colour()
{
	return reinterpret_cast<IDirect3DTexture9 *>(GLTarget_PictureHandle(surfaceTarget, 2));
}

const char *SurfacePictures_ShaderUsedLast()
{
	return shaderUsedLast;
}
