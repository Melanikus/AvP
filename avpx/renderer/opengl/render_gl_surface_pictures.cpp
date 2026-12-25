// render_gl_surface_pictures.cpp: the surface pictures on OpenGL (written 2026-12-15 for the AvP port). render_gl_surface_pictures.h says what they are and how they are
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
#include "render_gl_surface.h"   // RenderGL_SetHalfPixelFor
#include "render_tripwire.h"   // Headless
#include "platform_gl.h"
#include "RenderList.h"
#include "ShaderManager.h"
#include "VertexDeclaration.h"
#include "surface_normals.h"
#include "texture_relief.h"   // textureRelief: whether the relief pictures are on and made
#include "view_switches.h"     // ReliefDepthNow and the two flips
#include "render_start.h"   // kMainListCorners
#include "render_gl_shadow_mask.h"
#include "logstring.h"

#include <string.h>
#include <string>

// The game's main list of what is drawn, which a surface drawing draws again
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
	X(PFNGLVIEWPORTPROC, Viewport)

// What the surface pictures keep for themselves: the OpenGL functions they call, the two targets and their size, what the card refused and the counts the log reports
namespace
{
	// The OpenGL functions this file calls, found by name
	struct GLFunctions
	{
#define AVP_SURFACE_GL_MEMBER(type, name) type name;
		AVP_SURFACE_GL_FUNCTIONS(AVP_SURFACE_GL_MEMBER)
#undef AVP_SURFACE_GL_MEMBER
	};

	// The functions, filled in by EnsureFunctions
	GLFunctions gl;
	// Whether the functions were looked for (once a run)
	bool functionsTried = false;
	// Whether every one of them was found
	bool functionsFound = false;

	// Finds the functions once a window is there; false for good, and the log says so once, when one is missing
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
	// The surface target: distance (taken from the distance picture), normals and texture colour, with an own depth
	GLTargetId surfaceTarget = 0;
	// The width the two targets were made at
	int targetsWidth = 0;
	// The height the two targets were made at
	int targetsHeight = 0;
	// The size the card wouldn't make them at, or couldn't draw them at (0 when it has not refused): not tried again at that size, and tried again at any other, as the log says ("until the screen's size
	// changes"). A flag that only a Release put right left the pictures off for good after one refusal, whatever the window did next (the hostile-input test of 2026-12-15 found it).
	int failedWidth = 0;
	// The height the card refused (see the width above)
	int failedHeight = 0;

	// What the card or the renderer lacks (no R32F or RGBA8 targets, no shaders, no list of normals): nothing about the screen's size changes it, so it stays until Release (the renderer's end, which makes
	// the list and the shaders again), as Direct3D 9's own flag does (surface_pictures.cpp, picturesFailed). A refusal of a size is the pair above: another size asks the card again.
	bool cannotDrawThem = false;
	// The name of the shader pair the last draw used, for the game's record
	const char *shaderUsedLast = "nothing yet";

	// What the run asked of the draw, said once in the log at the end (the way to see whether the pictures were drawn at all, and why not)
	long drawsAsked = 0;
	// How many surface draws were done
	long drawsDone = 0;
	// How many were refused because the targets were not there
	long drawsWithNoTargets = 0;
	// How many were refused because the world's depth was not there to copy
	long drawsWithNoWorldDepth = 0;

	// Says once in the log why the pictures are off, so that a window dragged through many sizes writes one line and not one for each size
	void SayOnce(const char *why)
	{
		static const char *said = NULL;

		if (said != why)
		{
			said = why;
			LogString(std::string("surface pictures: ") + why);
		}
	}

	// Gives both targets back (the surface target first, since it holds the distance picture) and forgets their size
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
			SayOnce("the shaders or the list of normals aren't there, so they stay off");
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

	// Reads every card setting a drawing changes into saved, to put back after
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

	// Turns a card setting on or off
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

	// Puts every setting back as Capture found it, and the editor's box when there is one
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
		RenderGL_ApplyTheScreenViewport();   // (the level editor's box has its own half pixel)
	}

	// A step of the depth buffer, for the bias: the 24-bit depth buffer the window and the targets have counts its depth in steps of 1 / 2^24
	const float kDepthStep = 1.0f / 16777216.0f;
}

// ---- WHAT THE GAME (d3d_render.cpp, pixel_lights.cpp) ASKS ----

// True when this card can draw the surface pictures: a window and the functions, no headless run, and pictures of one 32-bit float and of 8 bits a colour can be drawn into
bool SurfacePictures_CardCanDrawThem(LPDIRECT3DDEVICE9)
{
	// A run with no screen (-renderheadless) has no card to draw them
	if (Headless || !PlatformGL_IsReady() || !EnsureFunctions())
	{
		return false;
	}

	return GLTarget_CanDrawInto(kGLTargetR32F) && GLTarget_CanDrawInto(kGLTargetRGBA8);
}

// The renderer's start: makes the list of normals when the card can draw the surface pictures, else turns the relief pictures off since only these read them
void GLSurfacePictures_Start(void)
{
	// This list is filled and emptied every frame, and only the surface pictures read it, so a card that can't draw them skips it
	if (SurfacePictures_CardCanDrawThem(NULL))
	{
		SurfaceNormals_Create(kMainListCorners);   // one for each of the main list's corners: the same room
	}
	else
	{
		// relief pictures are only ever read by the surface pictures, so this card would make them for nothing (as avpx/renderer/direct3d9/d3_func.cpp does)
		textureRelief.TurnOff();
	}
}

// The renderer's end: says in the log how many draws were asked, done and refused, then gives back the two targets, the shadow mask, the list of normals and every other target
void GLSurfacePictures_End(void)
{
	LogString("surface pictures: " + std::to_string(drawsAsked) + " draws asked, " + std::to_string(drawsDone) + " drawn, " + std::to_string(drawsWithNoTargets) + " with no targets, " + std::to_string(drawsWithNoWorldDepth) + " with no world depth to copy");
	SurfacePictures_Release();   // the two targets
	GLShadowMask_Release();
	SurfaceNormals_Release();
	GLTarget_ReleaseAll();
}

// Makes the distance picture and the surface target at the screen's size (once, and again when the size changes). False when they cannot be drawn on this card, or the card refused this size (it is asked again at another size).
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

	if (cannotDrawThem || (failedWidth == width && failedHeight == height))
	{
		return false;
	}

	// not there, or the screen changed its size: made again
	GiveTheTargetsBack();

	if (!SurfacePictures_CardCanDrawThem(NULL) || !WhatTheDrawNeedsIsThere())
	{
		cannotDrawThem = true;
		return false;
	}

	distanceTarget = GLTarget_CreateDistancePicture(width, height);
	surfaceTarget = distanceTarget != 0 ? GLTarget_CreateSurfacePictures(width, height, distanceTarget) : 0;

	if (distanceTarget == 0 || surfaceTarget == 0)
	{
		GiveTheTargetsBack();
		failedWidth = width;
		failedHeight = height;
		SayOnce("the card wouldn't make them, so they stay off until the screen's size changes");
		return false;
	}

	targetsWidth = width;
	targetsHeight = height;
	failedWidth = 0;
	failedHeight = 0;
	return true;
}

// The game asks whether the surface pictures are ready: the same as MakeTargets
bool SurfacePictures_Ready(LPDIRECT3DDEVICE9)
{
	return GLSurfacePictures_MakeTargets();
}

// The distance picture's target; 0 when it is not made
GLTargetId GLSurfacePictures_DistanceTarget(void)
{
	return distanceTarget;
}

// The surface target; 0 when it is not made
GLTargetId GLSurfacePictures_Target(void)
{
	return surfaceTarget;
}

// The distance picture as the pointer the game passes it by; NULL when it is not made
IDirect3DTexture9 *GLSurfacePictures_DistanceHandle(void)
{
	return reinterpret_cast<IDirect3DTexture9 *>(GLTarget_PictureHandle(distanceTarget, 0));
}

// Clears the distance picture to the farthest distance (1)
bool GLSurfacePictures_ClearDistance(void)
{
	return distanceTarget != 0 && GLTarget_ClearColour(distanceTarget, 0, 1.0f, 1.0f, 1.0f, 1.0f);
}

// Empties all three pictures: distance to 1, normals and colour to 0 ("no surface here")
bool GLSurfacePictures_Empty(void)
{
	return surfaceTarget != 0 && GLSurfacePictures_ClearDistance() && GLTarget_ClearColour(surfaceTarget, 1, 0, 0, 0, 0) && GLTarget_ClearColour(surfaceTarget, 2, 0, 0, 0, 0);
}

// The screen changed its size, or the renderer is ending: given back, and made again at the next ask
void SurfacePictures_Release()
{
	GiveTheTargetsBack();
	failedWidth = 0;
	failedHeight = 0;
	cannotDrawThem = false;
}

// As surface_pictures.cpp's: could the relief pictures be drawn (they are on, the shader and the tangents are there), and can they now (the flat picture they read where a texture has none is made too)
bool SurfacePictures_ReliefCouldRun()
{
	return textureRelief.IsOn() && d3d.surfaceReliefEffect != kNullEffectID && SurfaceNormals_TangentsReady();
}

// Whether the relief pictures can run now: they are made, and the shader and the tangents are there
bool SurfacePictures_ReliefCanRun()
{
	return textureRelief.IsReady() && d3d.surfaceReliefEffect != kNullEffectID && SurfaceNormals_TangentsReady();
}

// False always: the fixed buffer of walls is held on OpenGL
bool SurfacePictures_LastDrawWasFromBuffer()
{
	return false;   // the fixed buffer of walls is held on OpenGL
}

// The pixel shader's c0 to c3 for surface.psh and surfaceRelief.psh: the world's three directions in the light list's space, and the relief walk's numbers (how deep it goes, which is 0 with no walk,
// and the two flips), exactly as surface_pictures.cpp sets them
void SurfacePictures_SetReliefConstants(LPDIRECT3DDEVICE9, const float *worldAxes, bool march)
{
	float const constants[4 * 4] =
	{
		worldAxes[0], worldAxes[1], worldAxes[2], 0.0f,
		worldAxes[3], worldAxes[4], worldAxes[5], 0.0f,
		worldAxes[6], worldAxes[7], worldAxes[8], 0.0f,
		march ? ReliefDepthNow : 0.0f, ReliefHeightFlipped ? -1.0f : 1.0f, ReliefTiltFlipped ? -1.0f : 1.0f, 0.0f,
	};

	RenderGL_SetPixelRegisters(0, constants, 4);
}

// Draws the game's main list again into the three pictures (surface layout): empties normals and colour (unless adding to walls drawn early), copies the world's depth in, sets the card for the draw, the shaders and their numbers, and gives every setting back. False when the targets or the world's depth are not there.
bool SurfacePictures_Draw(LPDIRECT3DDEVICE9, IDirect3DSurface9 *, const float *worldAxes, bool reliefWanted, bool, bool marchWanted, bool backwards, bool addToWhatIsThere)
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

	// THE CHOICE: with relief pictures, or exactly as it was without them (surface.vsh and surface.psh, the same lists), so turning relief off leaves nothing of it behind
	bool const withRelief = reliefWanted && SurfacePictures_ReliefCanRun();
	bool const march = withRelief && marchWanted;

	shaderUsedLast = withRelief ? "surfaceRelief.psh" : "surface.psh";

	// the world's directions for the shader to turn each normal the way the camera does, and what the walk needs
	SurfacePictures_SetReliefConstants(NULL, worldAxes, march);

	R_MATRIX projectionDown;

	R_MatrixTranspose(&projectionDown, &d3d.matProjection);   // a matrix is read down its columns in the shader's registers

	float const route[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	RenderGL_SetVertexRegisters(0, reinterpret_cast<const float *>(&projectionDown), 4);
	RenderGL_SetVertexRegisters(4, route, 1);

	d3d.effectSystem->SetActive(withRelief ? d3d.surfaceReliefEffect : d3d.surfaceEffect);
	SurfaceNormals_UseList();

	// The walk reads its depth map many times, so it is smoothed however the picture itself is read, or the walk would land on steps (surface_pictures.cpp says the same)
	if (march)
	{
		R_StraightSetFiltering(2, FILTERING_BILINEAR_ON);
	}

	// As Direct3D 9's SurfacePictures_Draw does: a hand-made map's smaller copies blended, the normal map's (stage 1) and the depth map's (stage 2, when walking)
	RenderGL_SetStageReadsSmallerCopies(1, withRelief);
	RenderGL_SetStageReadsSmallerCopies(2, march);

	// 4. the game's list drawn again with the surface layout (with the tangents of the polygons too, for relief), and everything given back
	if (withRelief)
	{
		SurfaceNormals_UseTangents();
		mainList->DrawOpaqueAgain(d3d.surfaceReliefDecl, true, march, backwards);
		SurfaceNormals_StopUsingTangents();
	}
	else
	{
		mainList->DrawOpaqueAgain(d3d.surfaceDecl, false, false, backwards);
	}

	SurfaceNormals_StopUsingList();
	RenderGL_SetStageReadsSmallerCopies(1, false);
	RenderGL_SetStageReadsSmallerCopies(2, false);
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

// Does nothing: the picture of the normals is a Direct3D 9 checking tool
void SurfacePictures_ShowNormals(LPDIRECT3DDEVICE9)
{
}

// The normals' picture as the pointer the game passes it by; NULL when it is not made
IDirect3DTexture9 *SurfacePictures_Normal()
{
	return reinterpret_cast<IDirect3DTexture9 *>(GLTarget_PictureHandle(surfaceTarget, 1));
}

// The texture colour's picture as the pointer the game passes it by; NULL when it is not made
IDirect3DTexture9 *SurfacePictures_Colour()
{
	return reinterpret_cast<IDirect3DTexture9 *>(GLTarget_PictureHandle(surfaceTarget, 2));
}

// The name of the shader pair the last draw used
const char *SurfacePictures_ShaderUsedLast()
{
	return shaderUsedLast;
}
