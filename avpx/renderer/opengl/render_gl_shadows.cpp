// render_gl_shadows.cpp: the shadow pass's drawing with OpenGL (shadow_marks.h). Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The shadow pass (d3d_render.cpp) works out each light's shadow prisms on the processor and asks for them to be marked and darkened
// through shadow_marks.h. This file does that with OpenGL, step for step as Direct3D 9's pass does it with its own card calls (ToyMarkShadow,
// ToyDarkenStencilledPixels and ToyDimWorld, in d3d_render.cpp), so the two pictures should be the same. A difference is a bug.
//
// HOW A LIGHT'S SHADOW IS MARKED ("z-fail"). The stencil is a number the card keeps for every pixel. It is cleared to 0, then every face of every
// prism is drawn with no colour and no depth written, through the depth test, so only the parts of a face hidden behind what is already drawn
// count. There, a face seen from inside its prism (a back face) adds one to the stencil, and a face seen from outside (a front face) takes one
// away. A pixel whose wall stands inside a prism has more hidden back faces than front faces in front of the camera's ray, so its number ends
// above or below 0; a pixel whose wall stands outside every prism ends at 0. Then each pixel whose stencil isn't 0 is darkened: the light can't
// reach it.
//
// WHICH FACE IS WHICH. Direct3D 9 calls a triangle whose corners go clockwise on the screen its front. Its screen counts y downwards; OpenGL's
// counts y upwards, so the same triangle goes anticlockwise there, and anticlockwise is OpenGL's front. So Direct3D's front faces, which take one
// away (STENCILZFAIL, DECR), are OpenGL's front faces here, and its back faces, which add one (CCW_STENCILZFAIL, INCR), are OpenGL's back faces.
// Both add and take away wrap round, as Direct3D's INCR and DECR do, so a pixel crossed by many prisms can't stick at 0 or 255. (If the two were
// the wrong way round, every count would only change sign, and "not 0" would still be the same pixels.)
//
// THE SHADERS. The prisms are drawn with volume.vsh, which puts a corner where the game's vertex.vsh puts the world's corners (the same matrix,
// d3d.matProjection, the same sum), so a prism's face lands exactly on the wall it starts from. Direct3D draws them with no pixel shader at all;
// OpenGL has to have one, and pixel.psh throws away a pixel with no alpha, which would then change no stencil: volume.vsh.glsl hands on an alpha
// of 1 for that reason. The flat squares over the screen (darkening, dimming) are drawn with rhw.vsh and rhw.psh, which give each pixel the
// corners' colour: their corners are given straight in the card's own numbers (-1 to 1 across and up, and the depth Direct3D's way, 0 to 1), so
// rhw's matrix is the one that changes nothing.
//
// WHAT IS KEPT AND PUT BACK. ShadowMarks_Begin reads every setting of the card that this file changes, and ShadowMarks_End puts each back. The game
// keeps a record of the card's settings (CurrentRenderStates, renderStates.h) and trusts it, so it must stay true; Direct3D 9's pass keeps a state
// block for the same reason. The shader pair and the corners' layout are changed through the game's own calls (the effect system, VertexBuffer),
// which keep their own records, as every list's draw does.
//
// WHAT COMES IN IS CHECKED (Tao 3). The corners come from the pass, which builds them from the level's polygons. Only whole triangles are drawn
// (a count that isn't a multiple of 3 loses its last corners), a count larger than the buffer is sent in parts, and nothing is read past the
// count given.

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // windows.h (which 3dc.h brings in) would make min and max macros
#endif
#endif
#include <GL/glcorearb.h>   // the Khronos header (dependencies/khronos-opengl): OpenGL's types, its numbers and its functions' types

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"      // d3d: the effects, their layouts and the projection
#include "VertexDeclaration.h"
#include "ShaderManager.h"      // kNullEffectID
#include "logstring.h"
#include "frame_timing.h"        // the card's marks around each light's prisms (added 2026-12-15 for the AvP port)
#include "platform_gl.h"
#include "shadow_marks.h"
#include "inline.h"                // (d3d_render.h needs these two first)
#include "module.h"
#include "d3d_render.h"            // the light list's numbers: kToyMostLights
#include "light_passes.h"          // the light passes, for the pictures' way
#include "render_gl_targets.h"
#include "render_gl_shadow_mask.h"   // the mask the lights' shadows are added into
#include "render_screen_passes.h"  // this renderer's whole-screen passes, the light total, and the surface pictures

// render_gl.cpp: a list of triangles drawn from memory, through THE PRISMS' STREAM (added 2026-12-15 for the AvP port)
bool RenderGL_DrawListFromMemory(VertexDeclaration &decl, const void *corners, uint32_t count, uint32_t stride);

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <string>

// ---- THE OPENGL FUNCTIONS ----
// Each one this file calls, looked up by its name the first time it's needed, through the window's PlatformGL_ProcAddress, as render_gl.cpp does
// (most of these aren't in OpenGL 1.1, the most a Windows system's own library gives by name). Each line is its type in glcorearb.h, then its
// name less "gl".
#define AVP_SHADOW_GL_FUNCTIONS(X) \
	X(PFNGLGETINTEGERVPROC, GetIntegerv) \
	X(PFNGLGETBOOLEANVPROC, GetBooleanv) \
	X(PFNGLISENABLEDPROC, IsEnabled) \
	X(PFNGLENABLEPROC, Enable) \
	X(PFNGLDISABLEPROC, Disable) \
	X(PFNGLCLEARPROC, Clear) \
	X(PFNGLCLEARSTENCILPROC, ClearStencil) \
	X(PFNGLCOLORMASKPROC, ColorMask) \
	X(PFNGLDEPTHMASKPROC, DepthMask) \
	X(PFNGLDEPTHFUNCPROC, DepthFunc) \
	X(PFNGLBLENDFUNCSEPARATEPROC, BlendFuncSeparate) \
	X(PFNGLCULLFACEPROC, CullFace) \
	X(PFNGLSCISSORPROC, Scissor) \
	X(PFNGLSTENCILFUNCSEPARATEPROC, StencilFuncSeparate) \
	X(PFNGLSTENCILOPSEPARATEPROC, StencilOpSeparate) \
	X(PFNGLSTENCILMASKSEPARATEPROC, StencilMaskSeparate) \
	X(PFNGLGETFRAMEBUFFERATTACHMENTPARAMETERIVPROC, GetFramebufferAttachmentParameteriv)

// What the shadow marks keep for themselves: the OpenGL functions they call, the card's settings kept at Begin, and whether the mask is made for this frame
namespace
{
	// The OpenGL functions this file calls, found by name
	struct ShadowGLFunctions
	{
#define AVP_SHADOW_GL_MEMBER(type, name) type name;
		AVP_SHADOW_GL_FUNCTIONS(AVP_SHADOW_GL_MEMBER)
#undef AVP_SHADOW_GL_MEMBER
	};

	// The functions, filled in by LookForTheFunctions
	ShadowGLFunctions gl;
	// Whether the functions were looked for (once a run)
	bool functionsLookedFor = false;
	// Whether every one of them was found
	bool functionsFound = false;

	// The stencil marks are only right with 8 bits: Direct3D 9's pass asks for the same (a depth of 24 bits with a stencil of 8)
	const GLint kStencilBitsNeeded = 8;

	// The most corners sent in one draw: a whole number of triangles (576 KB), so a light's prisms go to the card in pieces each part of the
	// prisms' stream holds (render_gl.cpp, THE STREAMS FROM MEMORY)
	const uint32_t kCornersPerDraw = 3 * 16384;
	const uint32_t kCornerBytes = 3 * sizeof(float);   // x, y and z: d3d.volumeDecl's one part

	// One corner of a flat square over the screen, laid out as d3d.rhwDecl says: a place of four numbers, a colour, a place on a picture
	struct ScreenCorner
	{
		float x, y, z, w;
		uint32_t colour;
		float u, v;
	};

	// The card's settings this file changes, as they were when ShadowMarks_Begin read them. [0] is for front faces and [1] for back faces.
	struct CardSettings
	{
		GLboolean blend, depthTest, stencilTest, cullFace, scissorTest;
		GLint blendSourceColour, blendDestinationColour, blendSourceAlpha, blendDestinationAlpha;
		GLint depthFunc;
		GLboolean depthWrites;
		GLboolean colourWrites[4];
		GLint cullMode;
		GLint scissor[4];
		GLint stencilClear;
		GLint stencilFunc[2], stencilRef[2], stencilReadMask[2], stencilWriteMask[2];
		GLint stencilFail[2], stencilDepthFail[2], stencilPass[2];
	};

	// The card's settings as ShadowMarks_Begin read them, to be put back by ShadowMarks_End
	CardSettings kept;
	// Whether the settings are kept now: true from Begin to End, and every other call does nothing without it
	bool settingsKept = false;
	bool maskThisFrame = false;   // ShadowMarks_MaskBegin made the mask for this frame (until ShadowMarks_End)

	// Says once in the log why the marks can't run, so a run that has no shadows says why
	void SayOnce(const char *why)
	{
		static std::string said;

		if (said != why)
		{
			said = why;
			LogString(std::string("shadow marks (OpenGL): ") + why);
		}
	}

	// Finds the functions once a window is there; false for good, and the log says which, when one is missing
	bool LookForTheFunctions()
	{
		if (functionsLookedFor)
		{
			return functionsFound;
		}

		functionsLookedFor = true;
		std::string missing;

#define AVP_SHADOW_GL_LOAD(type, name) \
		{ \
			void *const address = PlatformGL_ProcAddress("gl" #name); \
			gl.name = reinterpret_cast<type>(address); \
			if (!address) \
			{ \
				missing += " gl" #name; \
			} \
		}
		AVP_SHADOW_GL_FUNCTIONS(AVP_SHADOW_GL_LOAD)
#undef AVP_SHADOW_GL_LOAD

		functionsFound = missing.empty();

		if (!functionsFound)
		{
			LogString("shadow marks (OpenGL): this OpenGL doesn't give these functions, so there are no shadows:" + missing);
		}

		return functionsFound;
	}

	// How many bits of stencil the picture being drawn into has. The window's own picture names its stencil GL_STENCIL; a picture made by the
	// game (a framebuffer object) names it GL_STENCIL_ATTACHMENT. 0 if there is none, or if the card won't say.
	GLint StencilBits()
	{
		GLint framebuffer = 0;
		gl.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);

		GLint bits = 0;
		gl.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, framebuffer == 0 ? GL_STENCIL : GL_STENCIL_ATTACHMENT, GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE, &bits);
		return bits;
	}

	// Lets drawing happen only in the part of the screen a light can reach. The box is in the card's numbers, -1 to 1 across and up; the
	// rectangle is worked out exactly as Direct3D's pass works out its own (ToyLightRectangle, d3d_render.cpp), whose rows count from the top,
	// then turned over, as OpenGL's rows count from the bottom.
	void LimitToReach(const LightReachBox &reach)
	{
		GLint viewport[4] = { 0, 0, 0, 0 };
		gl.GetIntegerv(GL_VIEWPORT, viewport);

		GLint const width = viewport[2];
		GLint const height = viewport[3];
		GLint const left = (GLint)floor((reach.left + 1.0f) * 0.5f * width);
		GLint const right = (GLint)ceil((reach.right + 1.0f) * 0.5f * width);
		GLint const top = (GLint)floor((1.0f - reach.top) * 0.5f * height);
		GLint const bottom = (GLint)ceil((1.0f - reach.bottom) * 0.5f * height);

		gl.Enable(GL_SCISSOR_TEST);
		gl.Scissor(viewport[0] + left, viewport[1] + height - bottom, right > left ? right - left : 0, bottom > top ? bottom - top : 0);
	}

	// Turns one of the card's switches on or off, as it was
	void TurnOn(GLenum what, GLboolean on)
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

	// One flat square over the whole screen, in colour, at depth (Direct3D's numbers: 0 the nearest, 1 the farthest). The card's settings at the
	// time decide what it does, as with Direct3D's ToyDrawScreenQuad.
	void DrawScreenSquare(uint32_t colour, float depth)
	{
		ScreenCorner const square[4] =
		{
			{ -1.0f,  1.0f, depth, 1.0f, colour, 0.0f, 0.0f },
			{  1.0f,  1.0f, depth, 1.0f, colour, 0.0f, 0.0f },
			{ -1.0f, -1.0f, depth, 1.0f, colour, 0.0f, 0.0f },
			{  1.0f, -1.0f, depth, 1.0f, colour, 0.0f, 0.0f },
		};

		R_MATRIX same;
		R_MatrixIdentity(&same);

		d3d.effectSystem->SetActive(d3d.rhwEffect);
		d3d.effectSystem->SetVertexShaderConstant(d3d.rhwEffect, 0, CONST_MATRIX, &same);   // rhw.vsh's Projection, its one number
		R_DrawStripFromMemory(*d3d.rhwDecl, square, 2, sizeof(ScreenCorner));
	}
}

// True when the marks can run: a window and the functions are there, volume.vsh and rhw.vsh/rhw.psh were made, and the picture drawn into has a stencil of 8 bits. Says once in the log why not.
bool ShadowMarks_CanRun()
{
	if (!PlatformGL_IsReady() || !LookForTheFunctions())
	{
		return false;
	}

	if (!d3d.effectSystem || d3d.volumeEffect == kNullEffectID || d3d.rhwEffect == kNullEffectID || !d3d.volumeDecl || !d3d.rhwDecl)
	{
		SayOnce("volume.vsh or rhw.vsh/rhw.psh is held (shaders/glsl has no file for it), so there are no shadows");
		return false;
	}

	if (StencilBits() < kStencilBitsNeeded)
	{
		SayOnce("the picture drawn into has a stencil of fewer than 8 bits, so there are no shadows");
		return false;
	}

	return true;
}

// Starts the shadow pass: reads every setting of the card this file changes. False with no window or functions, or when it is already started.
bool ShadowMarks_Begin()
{
	if (settingsKept || !PlatformGL_IsReady() || !LookForTheFunctions())
	{
		return false;
	}

	CardSettings &k = kept;

	k.blend = gl.IsEnabled(GL_BLEND);
	k.depthTest = gl.IsEnabled(GL_DEPTH_TEST);
	k.stencilTest = gl.IsEnabled(GL_STENCIL_TEST);
	k.cullFace = gl.IsEnabled(GL_CULL_FACE);
	k.scissorTest = gl.IsEnabled(GL_SCISSOR_TEST);
	gl.GetIntegerv(GL_BLEND_SRC_RGB, &k.blendSourceColour);
	gl.GetIntegerv(GL_BLEND_DST_RGB, &k.blendDestinationColour);
	gl.GetIntegerv(GL_BLEND_SRC_ALPHA, &k.blendSourceAlpha);
	gl.GetIntegerv(GL_BLEND_DST_ALPHA, &k.blendDestinationAlpha);
	gl.GetIntegerv(GL_DEPTH_FUNC, &k.depthFunc);
	gl.GetBooleanv(GL_DEPTH_WRITEMASK, &k.depthWrites);
	gl.GetBooleanv(GL_COLOR_WRITEMASK, k.colourWrites);
	gl.GetIntegerv(GL_CULL_FACE_MODE, &k.cullMode);
	gl.GetIntegerv(GL_SCISSOR_BOX, k.scissor);
	gl.GetIntegerv(GL_STENCIL_CLEAR_VALUE, &k.stencilClear);

	gl.GetIntegerv(GL_STENCIL_FUNC, &k.stencilFunc[0]);
	gl.GetIntegerv(GL_STENCIL_REF, &k.stencilRef[0]);
	gl.GetIntegerv(GL_STENCIL_VALUE_MASK, &k.stencilReadMask[0]);
	gl.GetIntegerv(GL_STENCIL_WRITEMASK, &k.stencilWriteMask[0]);
	gl.GetIntegerv(GL_STENCIL_FAIL, &k.stencilFail[0]);
	gl.GetIntegerv(GL_STENCIL_PASS_DEPTH_FAIL, &k.stencilDepthFail[0]);
	gl.GetIntegerv(GL_STENCIL_PASS_DEPTH_PASS, &k.stencilPass[0]);

	gl.GetIntegerv(GL_STENCIL_BACK_FUNC, &k.stencilFunc[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_REF, &k.stencilRef[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_VALUE_MASK, &k.stencilReadMask[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_WRITEMASK, &k.stencilWriteMask[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_FAIL, &k.stencilFail[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_PASS_DEPTH_FAIL, &k.stencilDepthFail[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_PASS_DEPTH_PASS, &k.stencilPass[1]);

	settingsKept = true;
	return true;
}

// Marks one light's prisms in the stencil: clears the stencil (even for a light with no prisms), then draws the whole triangles of corners with no colour and no depth written, so the stencil counts what is hidden behind the world; stays inside the light's reach
void ShadowMarks_Mark(const float *corners, int count, const LightReachBox &reach)
{
	if (!settingsKept)
	{
		return;
	}

	// The card's marks, where Direct3D 9's ToyMarkShadow and ToyDrawVolumes put theirs (frame_timing.h; added 2026-12-15 for the AvP port): what
	// the card did since the last mark is shading (the last light's darkening), then the clearing, then the prisms sent
	FrameTiming_Mark(kStageShading);
	LimitToReach(reach);

	// the stencil starts at 0 for every light, even one with no prisms, or the last light's marks would be darkened again
	gl.StencilMaskSeparate(GL_FRONT_AND_BACK, 0xFF);
	gl.ClearStencil(0);
	gl.Clear(GL_STENCIL_BUFFER_BIT);
	FrameTiming_Mark(kStageClearing);

	// whole triangles only
	uint32_t const total = (corners && count > 0) ? (uint32_t)count - (uint32_t)count % 3 : 0;

	if (total == 0)
	{
		return;
	}

	// Direct3D's ToySetVolumeState and ToyMarkShadow's two-sided marking: nothing written but the stencil, only where a face is hidden
	gl.ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	gl.DepthMask(GL_FALSE);
	gl.Enable(GL_DEPTH_TEST);
	gl.DepthFunc(GL_LEQUAL);
	gl.Disable(GL_BLEND);
	gl.Disable(GL_CULL_FACE);
	gl.Enable(GL_STENCIL_TEST);
	gl.StencilFuncSeparate(GL_FRONT_AND_BACK, GL_ALWAYS, 0, 0xFF);
	gl.StencilOpSeparate(GL_BACK, GL_KEEP, GL_INCR_WRAP, GL_KEEP);
	gl.StencilOpSeparate(GL_FRONT, GL_KEEP, GL_DECR_WRAP, GL_KEEP);

	d3d.effectSystem->SetActive(d3d.volumeEffect);
	d3d.effectSystem->SetVertexShaderConstant(d3d.volumeEffect, 0, CONST_MATRIX, &d3d.matProjection);   // volume.vsh's WorldToClip

	// each piece written into the prisms' stream and drawn from where it lies, as Direct3D's DrawPrimitiveUP with a list (render_gl.cpp)
	for (uint32_t start = 0; start < total; start += kCornersPerDraw)
	{
		uint32_t const these = (total - start < kCornersPerDraw) ? total - start : kCornersPerDraw;

		if (!RenderGL_DrawListFromMemory(*d3d.volumeDecl, corners + (size_t)start * 3, these, kCornerBytes))
		{
			SayOnce("the prisms couldn't be sent to the card, so a light's shadow is missing");
			return;
		}
	}

	FrameTiming_Mark(kStagePrismsSent);
}

// Darkens every pixel whose stencil is not 0 by a square of this colour mixed in by its alpha, whatever its depth, inside the light's reach
void ShadowMarks_DarkenMarked(uint32_t colour, const LightReachBox &reach)
{
	if (!settingsKept)
	{
		return;
	}

	// Direct3D's ToyDarkenStencilledPixels: black mixed in by its alpha, where the stencil isn't 0, whatever the depth
	LimitToReach(reach);
	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	gl.DepthMask(GL_FALSE);
	gl.Disable(GL_DEPTH_TEST);
	gl.Disable(GL_CULL_FACE);
	gl.Enable(GL_STENCIL_TEST);
	gl.StencilFuncSeparate(GL_FRONT_AND_BACK, GL_NOTEQUAL, 0, 0xFF);
	gl.StencilOpSeparate(GL_FRONT_AND_BACK, GL_KEEP, GL_KEEP, GL_KEEP);
	gl.Enable(GL_BLEND);
	gl.BlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	DrawScreenSquare(colour, 0.0f);
}

// Dims the world: a square of this colour at the farthest depth, kept only where something nearer is drawn (so never the sky), multiplies what is there
void ShadowMarks_DimWorld(uint32_t colour)
{
	if (!settingsKept)
	{
		return;
	}

	// Direct3D's ToyDimWorld: the square at the farthest depth, kept only where something nearer is already there, so over the level and
	// never over the sky; what is there is multiplied by the square's colour
	gl.Disable(GL_SCISSOR_TEST);
	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	gl.Disable(GL_STENCIL_TEST);
	gl.Enable(GL_DEPTH_TEST);
	gl.DepthFunc(GL_GREATER);
	gl.DepthMask(GL_FALSE);
	gl.Disable(GL_CULL_FACE);
	gl.Enable(GL_BLEND);
	gl.BlendFuncSeparate(GL_ZERO, GL_SRC_COLOR, GL_ZERO, GL_SRC_COLOR);

	DrawScreenSquare(colour, 1.0f);
}

// Ends the shadow pass: draws into the screen again if the mask was bound, and puts back every setting Begin read
void ShadowMarks_End()
{
	if (!settingsKept)
	{
		return;
	}

	// the screen is the picture drawn into again, as it was when Begin kept the settings
	if (maskThisFrame)
	{
		GLShadowMask_DrawInto(false);
		maskThisFrame = false;
	}

	CardSettings const &k = kept;
	GLenum const sides[2] = { GL_FRONT, GL_BACK };

	TurnOn(GL_BLEND, k.blend);
	TurnOn(GL_DEPTH_TEST, k.depthTest);
	TurnOn(GL_STENCIL_TEST, k.stencilTest);
	TurnOn(GL_CULL_FACE, k.cullFace);
	TurnOn(GL_SCISSOR_TEST, k.scissorTest);
	gl.BlendFuncSeparate((GLenum)k.blendSourceColour, (GLenum)k.blendDestinationColour, (GLenum)k.blendSourceAlpha, (GLenum)k.blendDestinationAlpha);
	gl.DepthFunc((GLenum)k.depthFunc);
	gl.DepthMask(k.depthWrites);
	gl.ColorMask(k.colourWrites[0], k.colourWrites[1], k.colourWrites[2], k.colourWrites[3]);
	gl.CullFace((GLenum)k.cullMode);
	gl.Scissor(k.scissor[0], k.scissor[1], k.scissor[2], k.scissor[3]);
	gl.ClearStencil(k.stencilClear);

	for (int side = 0; side < 2; side++)
	{
		gl.StencilFuncSeparate(sides[side], (GLenum)k.stencilFunc[side], k.stencilRef[side], (GLuint)k.stencilReadMask[side]);
		gl.StencilOpSeparate(sides[side], (GLenum)k.stencilFail[side], (GLenum)k.stencilDepthFail[side], (GLenum)k.stencilPass[side]);
		gl.StencilMaskSeparate(sides[side], (GLuint)k.stencilWriteMask[side]);
	}

	settingsKept = false;
}

// THE PICTURES' WAY (shadow_marks.h; added 2026-12-15 for the AvP port). The lights added per pixel, drawn by the same passes Direct3D 9's
// pixel_lights.cpp draws them with (light_passes.h: the light total, then each light), through this renderer's whole-screen passes
// (render_screen_passes.h). They read the surface pictures d3d_render.cpp holds (ToyShadows_SurfacePicturesGL), and add the lights up in a
// light total the screen's size (RenderSeam_LightTotal). Until the surface pictures are made with OpenGL, ShadowMarks_PicturesCanRun says no,
// and every light stays in the game's own lighting.
// NOT DRAWN YET: the shadows' mask. Direct3D 9 paints each such light's prisms into a picture (ToyPaintFlareMask) and adds the light less what
// the picture blocks. Here no picture is given: an empty stage reads as 0, "nothing blocked", so a light added per pixel lights everything in
// its reach, as Direct3D 9's does with the prisms turned off (ToyShadows_Draw, !volumesThisFrame).
namespace
{
	// The pictures the passes read and draw into: this frame's surface pictures, and the light total at their size. False when the frame
	// has none, and then nothing is drawn.
	bool PicturesForTheLights(LightPassPictures *pictures)
	{
		int const surfaces = ToyShadows_SurfacePicturesAreFromThisFrame() ? ToyShadows_SurfacePicturesGL() : 0;
		int width = 0;
		int height = 0;

		if (surfaces == 0 || !GLTarget_Size(surfaces, &width, &height))
		{
			return false;
		}

		int const total = RenderSeam_LightTotal(width, height);

		pictures->depth = RenderSeam_TargetPicture(surfaces, 0);
		pictures->normals = RenderSeam_TargetPicture(surfaces, 1);
		pictures->colours = RenderSeam_TargetPicture(surfaces, 2);
		pictures->totals = RenderSeam_TargetPicture(total, 0);
		pictures->totalsTarget = RenderSeam_Target(total);
		pictures->width = (unsigned int)width;
		pictures->height = (unsigned int)height;

		return total != 0 && pictures->depth && pictures->normals && pictures->colours && pictures->totals;
	}

	// A light's reach, from the card's numbers (-1 to 1 across and up) to pixels, exactly as Direct3D 9's pass works its rectangle out
	// (ToyLightRectangle, d3d_render.cpp): rows counted down from the top, as the passes' scissor takes them (render_gl_screen_passes.cpp turns
	// them over). The view is the whole screen with this renderer (the level editor's boxes are Direct3D 9's only), so it starts at 0, 0.
	RECT ReachInPixels(const LightReachBox &reach)
	{
		GLint viewport[4] = { 0, 0, 0, 0 };
		gl.GetIntegerv(GL_VIEWPORT, viewport);

		RECT rectangle;

		rectangle.left = (LONG)floor((reach.left + 1.0f) * 0.5f * viewport[2]);
		rectangle.right = (LONG)ceil((reach.right + 1.0f) * 0.5f * viewport[2]);
		rectangle.top = (LONG)floor((1.0f - reach.top) * 0.5f * viewport[3]);
		rectangle.bottom = (LONG)ceil((1.0f - reach.bottom) * 0.5f * viewport[3]);
		return rectangle;
	}
}

// Yes once the shaders the passes draw with are there, the surface pictures are made, and the light total can be made at their size: as
// Direct3D 9's ToyPicturesCanRun asks (PixelLights_Ready, ToyMakeTargets). lightShare.psh and shadowBlur.psh, which Direct3D 9 asks for too,
// are the mask's, which isn't drawn here yet.
bool ShadowMarks_PicturesCanRun()
{
	if (d3d.lightTotalEffect == kNullEffectID || d3d.lightOneEffect == kNullEffectID)
	{
		SayOnce("pixel lights: a shader is missing (lightTotal or lightOne), so lights stay in the game's own lighting");
		return false;
	}

	int const surfaces = ToyShadows_SurfacePicturesGL();
	int width = 0;
	int height = 0;

	return surfaces != 0 && GLTarget_Size(surfaces, &width, &height) && RenderSeam_LightTotal(width, height) != 0;
}

// PixelLights_DrawTotal's place. The card is kept and put back around the pass, so the shadow pass's own settings (ShadowMarks_Begin) and the
// screen it draws on are as they were.
float ShadowMarks_LightTotal(const float *lights, int count, const LightReachBox *reach, const bool *reachesScreen)
{
	LightPassPictures pictures = {};

	if (!lights || !reach || !reachesScreen || count <= 0 || !PicturesForTheLights(&pictures))
	{
		return 0.0f;
	}

	// the pass reads no more than kToyMostLights (light_passes.cpp); a light that can't reach the screen has no box worked out, so none is read
	int const lightsRead = count < kToyMostLights ? count : kToyMostLights;
	RECT rectangles[kToyMostLights] = {};

	for (int light = 0; light < lightsRead; light++)
	{
		if (reachesScreen[light])
		{
			rectangles[light] = ReachInPixels(reach[light]);
		}
	}

	if (!RenderSeam_KeepTheCard())
	{
		return 0.0f;
	}

	float const screens = LightPasses_DrawTotal(RenderSeam_ScreenPasses(), pictures, lights, lightsRead, rectangles, reachesScreen);
	RenderSeam_PutBackTheCard();
	return screens;
}

// ToyAddLight's place: one light onto the screen, added on top, in the part it reaches (Direct3D 9's pass sets the scissor to it around
// ToyAddLight). The mask is the frame's (the light's own, painted just before: ShadowMarks_MaskPaintFlare), or none when the frame has none.
void ShadowMarks_AddLight(const float *light, const LightReachBox &reach)
{
	LightPassPictures pictures = {};

	// the screen is what a light is added to
	if (maskThisFrame)
	{
		GLShadowMask_DrawInto(false);
	}

	if (!light || !PicturesForTheLights(&pictures))
	{
		return;
	}

	RECT const rectangle = ReachInPixels(reach);

	if (rectangle.right <= rectangle.left || rectangle.bottom <= rectangle.top || !RenderSeam_KeepTheCard())
	{
		return;
	}

	float softWidth = 0.0f;
	float softStaysWideTo = 0.0f;
	ToyShadows_SoftEdge(&softWidth, &softStaysWideTo);

	RenderBackend &renderer = RenderSeam_ScreenPasses();

	renderer.ScreenScissorPart(rectangle);
	renderer.ScreenScissorOn(true);
	LightPasses_AddLight(renderer, pictures, maskThisFrame ? RenderSeam_TargetPicture(GLShadowMask_Target(), 0) : 0, light, softWidth, softStaysWideTo);
	RenderSeam_PutBackTheCard();
}

// ---- THE MASK ROUTE (shadow_marks.h; added 2026-12-15 for the AvP port) ----
// The same steps as Direct3D 9's pass, with the mask a target of its own that holds a copy of the world's depth and stencil (render_gl_shadow_mask.h says why). So everything the prisms are
// marked with and every pass that reads those marks is drawn with the mask bound, and the screen is bound again to multiply the mask in and to add the lights.

// The mask route's start: makes the mask for the frame (the world's depth copied into it, from the surface pictures of this frame when they hold it). True when it is made; asking again in the same frame gives the same answer.
bool ShadowMarks_MaskBegin()
{
	if (!settingsKept || maskThisFrame)
	{
		return maskThisFrame;
	}

	// the world's depth read from the window once a frame (render_gl_targets.cpp, THE DEPTH COPIES): the surface pictures drawn this frame hold it, copied just before, and only
	// the light total (its own target) is drawn between them, so the mask's is copied from theirs
	maskThisFrame = GLShadowMask_Begin(ToyShadows_SurfacePicturesAreFromThisFrame() ? ToyShadows_SurfacePicturesGL() : 0);
	return maskThisFrame;
}

// Chooses whether the next drawing goes into the mask (true) or to the screen (false), when the mask is made this frame
void ShadowMarks_MaskDrawInto(bool mask)
{
	if (settingsKept && maskThisFrame)
	{
		GLShadowMask_DrawInto(mask);
	}
}

// ToyShadeLevel's place: the light's share of all the light, added to the mask where the stencil marked (LightPasses_AddShareToMask), inside the light's reach
void ShadowMarks_MaskAddShare(const float *light, float strength, const LightReachBox &reach)
{
	LightPassPictures pictures = {};

	if (!settingsKept || !maskThisFrame || !light || !PicturesForTheLights(&pictures))
	{
		return;
	}

	GLShadowMask_DrawInto(true);
	LimitToReach(reach);

	if (!RenderSeam_KeepTheCard())
	{
		return;
	}

	LightPasses_AddShareToMask(RenderSeam_ScreenPasses(), pictures, light, strength);
	RenderSeam_PutBackTheCard();
}

// ToyPaintFlareMask's place: white where the stencil marked, in reach, amount of full white (rounded up, so that every position of a flare together reach all the way), on an emptied mask, or on
// top of what is there
void ShadowMarks_MaskPaintFlare(bool addToMask, float amount, const LightReachBox &reach)
{
	if (!settingsKept || !maskThisFrame)
	{
		return;
	}

	GLShadowMask_DrawInto(true);

	// the whole mask is emptied, not just this flare's part, or the last flare's marks would still be there
	if (!addToMask)
	{
		GLShadowMask_Empty();
	}

	LimitToReach(reach);

	uint32_t const grey = GLShadowMask_FlareGrey(amount);

	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	gl.DepthMask(GL_FALSE);
	gl.Disable(GL_DEPTH_TEST);
	gl.Disable(GL_CULL_FACE);
	gl.Enable(GL_STENCIL_TEST);
	gl.StencilFuncSeparate(GL_FRONT_AND_BACK, GL_NOTEQUAL, 0, 0xFF);
	gl.StencilOpSeparate(GL_FRONT_AND_BACK, GL_KEEP, GL_KEEP, GL_KEEP);

	if (addToMask)
	{
		gl.Enable(GL_BLEND);
		gl.BlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
	}
	else
	{
		gl.Disable(GL_BLEND);
	}

	DrawScreenSquare(0xFF000000u | (grey << 16) | (grey << 8) | grey, 0.0f);
}

// ToyApplySoftenedMask's place: the screen is the picture drawn into again, and shadowBlur.psh gives how much of each pixel to keep: the mask averaged over a few pixels (the same surface only),
// the average taken from 1 and scaled by darkness. What is there is multiplied by it, or, to see the mask alone, replaced.
void ShadowMarks_MaskApply(bool showMaskAlone, float darkness)
{
	LightPassPictures pictures = {};

	if (!settingsKept || !maskThisFrame || !PicturesForTheLights(&pictures))
	{
		return;
	}

	GLShadowMask_DrawInto(false);

	void *const maskPicture = RenderSeam_TargetPicture(GLShadowMask_Target(), 0);
	int width = 0;
	int height = 0;

	if (!maskPicture || !GLTarget_Size(GLShadowMask_Target(), &width, &height) || width < 1 || height < 1 || !RenderSeam_KeepTheCard())
	{
		return;
	}

	float softWidth = 0.0f;
	float softStaysWideTo = 0.0f;
	ToyShadows_SoftEdge(&softWidth, &softStaysWideTo);

	// shadowBlur.psh.glsl's two numbers, by their place among its names: 0 Dark, 1 Soft (the HLSL's c1 and c0)
	float const dark[4] = { darkness, 0.0f, 0.0f, 0.0f };
	float const soft[4] = { 1.0f / (float)width, 1.0f / (float)height, softWidth, softStaysWideTo };

	RenderBackend &renderer = RenderSeam_ScreenPasses();

	renderer.ScreenShader(d3d.shadowBlurEffect);
	d3d.effectSystem->SetPixelShaderConstant(d3d.shadowBlurEffect, 0, CONST_VECTOR4, dark);
	d3d.effectSystem->SetPixelShaderConstant(d3d.shadowBlurEffect, 1, CONST_VECTOR4, soft);
	renderer.ScreenPicture(0, maskPicture);
	renderer.ScreenPicture(1, pictures.depth);
	renderer.ScreenState(false, false);
	renderer.ScreenScissorOn(false);

	if (!showMaskAlone)
	{
		gl.Enable(GL_BLEND);
		gl.BlendFuncSeparate(GL_ZERO, GL_SRC_COLOR, GL_ZERO, GL_SRC_COLOR);
	}

	renderer.ScreenRectangle();
	renderer.ScreenStopReading(2);
	RenderSeam_PutBackTheCard();
}
