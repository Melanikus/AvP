// render_gl_screen_passes.cpp: the whole-screen passes (render_seam.h's Screen calls) drawn with OpenGL, for avp_gl. Written 2026-12-15 for the
// AvP port.
//
// WHAT IT IS. render_screen_passes.h gives this renderer to the code that draws a pass the same way whatever the renderer (light_passes.cpp, and
// the shoulder lamp in d3d_render.cpp). Each Screen call does what Direct3D 9's does (render_seam.cpp), with OpenGL:
//   ScreenTarget       a target of render_gl_targets.h becomes the picture drawn into (GLTarget_Bind); 0 is the screen (GLTarget_BindScreen)
//   ScreenClear        every colour picture of it to 0, as Direct3D's Clear(D3DCLEAR_TARGET, 0): with every colour written, and the scissor as it is
//   ScreenShader       the game's shader pair, through the effect system, as for any draw
//   ScreenConstants    pixel shader registers (render_gl_passes.h)
//   ScreenPicture      the stage reads that picture, exactly, pixel for pixel, held at its edges (render_gl_passes.h)
//   ScreenStopReading  those stages read the game's own pictures again
//   ScreenState        no depth test or depth writes, no culling, every colour written; the stencil's marks only (not 0), if asked; added on top
//                      (one and one), if asked. Direct3D's alpha test is off too: OpenGL has none, and the light shaders test nothing (render_gl.cpp)
//   ScreenScissorOn, ScreenScissorPart  the scissor, its box turned from Direct3D's rows, down from the top, to OpenGL's, up from the bottom
//   ScreenRectangle    the whole screen as two triangles, through the renderer's own draw (R_DrawStripFromMemory), which sends the registers,
//                      binds the stages and moves the corners by the half pixel, as for any draw
// The list calls are never asked of this renderer: OpenGL draws the game's lists itself (render_gl.cpp). Each says so once in the log, and does
// nothing.
//
// A PICTURE, to this renderer. RenderSeam_TargetPicture(target, output) is that picture's OpenGL texture, and RenderSeam_Target(target) the
// target's number, each carried in the void * that render_seam.h has for them. 0 is no picture, and the screen.
//
// WHAT IS KEPT AND PUT BACK. As render_seam.h says, a pass leaves the card as each call set it, and the code around the passes puts it back:
// Direct3D 9's keeps a state block. RenderSeam_KeepTheCard and RenderSeam_PutBackTheCard are that here: every setting the calls above change.
// The game keeps a record of the card's settings (CurrentRenderStates, renderStates.h) and trusts it, so the card must be as it says afterwards.

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // windows.h (which 3dc.h brings in) would make min and max macros
#endif
#endif
#include <GL/glcorearb.h>   // the Khronos header (dependencies/khronos-opengl): OpenGL's types, its numbers and its functions' types

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"      // d3d: the effect system and the corners' layout; D3DLVERTEX
#include "VertexDeclaration.h"
#include "ShaderManager.h"
#include "logstring.h"
#include "platform_gl.h"
#include "render_gl_passes.h"   // the registers, and the stages a pass sets itself
#include "render_gl_targets.h"
#include "render_screen_passes.h"

#include <stdint.h>
#include <string>

// ---- THE OPENGL FUNCTIONS ----
// Each one this file calls, looked up by its name the first time it is needed, through the window's PlatformGL_ProcAddress, as render_gl.cpp
// does. Each line is its type in glcorearb.h, then its name less "gl".
#define AVP_SCREEN_GL_FUNCTIONS(X) \
	X(PFNGLGETINTEGERVPROC, GetIntegerv) \
	X(PFNGLGETBOOLEANVPROC, GetBooleanv) \
	X(PFNGLGETFLOATVPROC, GetFloatv) \
	X(PFNGLISENABLEDPROC, IsEnabled) \
	X(PFNGLENABLEPROC, Enable) \
	X(PFNGLDISABLEPROC, Disable) \
	X(PFNGLCLEARPROC, Clear) \
	X(PFNGLCLEARCOLORPROC, ClearColor) \
	X(PFNGLCOLORMASKPROC, ColorMask) \
	X(PFNGLDEPTHMASKPROC, DepthMask) \
	X(PFNGLBLENDFUNCSEPARATEPROC, BlendFuncSeparate) \
	X(PFNGLSCISSORPROC, Scissor) \
	X(PFNGLSTENCILFUNCSEPARATEPROC, StencilFuncSeparate) \
	X(PFNGLSTENCILOPSEPARATEPROC, StencilOpSeparate)

namespace
{
	struct ScreenGLFunctions
	{
#define AVP_SCREEN_GL_MEMBER(type, name) type name;
		AVP_SCREEN_GL_FUNCTIONS(AVP_SCREEN_GL_MEMBER)
#undef AVP_SCREEN_GL_MEMBER
	};

	ScreenGLFunctions gl;
	bool functionsLookedFor = false;
	bool functionsFound = false;

	// Each thing that goes wrong is said once in the log, not once a frame
	void SayOnce(bool &said, const std::string &what)
	{
		if (!said)
		{
			said = true;
			LogString("screen passes (OpenGL): " + what);
		}
	}

	bool LookForTheFunctions()
	{
		if (functionsLookedFor)
		{
			return functionsFound;
		}

		functionsLookedFor = true;
		std::string missing;

#define AVP_SCREEN_GL_LOAD(type, name) \
		{ \
			void *const address = PlatformGL_ProcAddress("gl" #name); \
			gl.name = reinterpret_cast<type>(address); \
			if (!address) \
			{ \
				missing += " gl" #name; \
			} \
		}
		AVP_SCREEN_GL_FUNCTIONS(AVP_SCREEN_GL_LOAD)
#undef AVP_SCREEN_GL_LOAD

		functionsFound = missing.empty();

		if (!functionsFound)
		{
			LogString("screen passes (OpenGL): this OpenGL doesn't give these functions, so no whole-screen pass is drawn:" + missing);
		}

		return functionsFound;
	}

	// OpenGL can be called now: a context on this thread, and every function found
	bool CanCallOpenGL()
	{
		return PlatformGL_IsReady() && LookForTheFunctions();
	}

	// The height of the picture drawn into now, for turning Direct3D's rows into OpenGL's. 0 when it can't be told.
	int HeightDrawnInto()
	{
		int width = 0;
		int height = 0;
		GLTargetId const bound = GLTarget_Bound();
		bool const known = bound == 0 ? PlatformGL_Size(&width, &height) : GLTarget_Size(bound, &width, &height);

		return known && height > 0 ? height : 0;
	}

	// ---- THE RENDERER ----

	class OpenGLScreenPasses : public RenderBackend
	{
	public:
		// The lists are OpenGL's own to draw (render_gl.cpp): never asked of this one
		void BeginList(VertexDeclaration &, VertexBuffer &, IndexBuffer &) override { NotForLists(); }
		void ClearDepth() override { NotForLists(); }
		void SetDepthWrites(bool) override { NotForLists(); }
		void SetPicture(uint32_t, texID_t) override { NotForLists(); }
		void SetSeeThrough(enum TRANSLUCENCY_TYPE, bool) override { NotForLists(); }
		void SetFiltering(uint32_t, enum FILTERING_MODE_ID) override { NotForLists(); }
		void SetWrapping(uint32_t, enum TEXTURE_ADDRESS_MODE) override { NotForLists(); }
		void DrawTriangles(uint32_t, uint32_t, uint32_t) override { NotForLists(); }
		void EndList() override { NotForLists(); }

		void ScreenTarget(void *target) override
		{
			GLTargetId const id = (GLTargetId)(intptr_t)target;

			if (id == 0)
			{
				GLTarget_BindScreen();
			}
			else if (!GLTarget_Bind(id))
			{
				SayOnce(saidNoTarget, "a pass asked to draw into a target that isn't one (" + std::to_string(id) + "), so it draws where it was");
			}
		}

		void ScreenClear() override
		{
			if (!CanCallOpenGL())
			{
				return;
			}

			GLfloat colourWas[4];
			GLboolean writesWere[4];

			gl.GetFloatv(GL_COLOR_CLEAR_VALUE, colourWas);
			gl.GetBooleanv(GL_COLOR_WRITEMASK, writesWere);
			gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
			gl.ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
			gl.Clear(GL_COLOR_BUFFER_BIT);
			gl.ClearColor(colourWas[0], colourWas[1], colourWas[2], colourWas[3]);
			gl.ColorMask(writesWere[0], writesWere[1], writesWere[2], writesWere[3]);
		}

		void ScreenShader(effectID_t effect) override
		{
			if (d3d.effectSystem)
			{
				d3d.effectSystem->SetActive(effect);
			}
		}

		void ScreenConstants(uint32_t first, const float *values, uint32_t count) override
		{
			if (!RenderGL_SetPixelRegisters(first, values, count))
			{
				SayOnce(saidRegisters, "a pass set registers " + std::to_string(first) + " on (" + std::to_string(count) + ") past Direct3D 9's 224, so they were left out");
			}
		}

		void ScreenPicture(uint32_t sampler, void *picture) override
		{
			if (!RenderGL_SetStagePicture(sampler, (unsigned int)(uintptr_t)picture, false, true))
			{
				SayOnce(saidStage, "a pass put a picture on stage " + std::to_string(sampler) + ", which this renderer hasn't got, so it was left out");
			}
		}

		void ScreenStopReading(uint32_t samplers) override
		{
			for (uint32_t sampler = 0; sampler < samplers; sampler++)
			{
				RenderGL_TakeStagePictureOff(sampler);
			}
		}

		void ScreenState(bool onMarksOnly, bool adding) override
		{
			if (!CanCallOpenGL())
			{
				return;
			}

			gl.Disable(GL_DEPTH_TEST);
			gl.DepthMask(GL_FALSE);
			gl.Disable(GL_CULL_FACE);
			gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

			if (onMarksOnly)
			{
				gl.Enable(GL_STENCIL_TEST);
			}
			else
			{
				gl.Disable(GL_STENCIL_TEST);
			}

			// Direct3D's STENCILFUNC NOTEQUAL against 0, every bit read (its STENCILMASK is all ones), and nothing changed, on both sides
			gl.StencilFuncSeparate(GL_FRONT_AND_BACK, GL_NOTEQUAL, 0, 0xFFFFFFFFu);
			gl.StencilOpSeparate(GL_FRONT_AND_BACK, GL_KEEP, GL_KEEP, GL_KEEP);

			if (adding)
			{
				gl.Enable(GL_BLEND);
			}
			else
			{
				gl.Disable(GL_BLEND);
			}

			gl.BlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
		}

		void ScreenScissorOn(bool on) override
		{
			if (!CanCallOpenGL())
			{
				return;
			}

			if (on)
			{
				gl.Enable(GL_SCISSOR_TEST);
			}
			else
			{
				gl.Disable(GL_SCISSOR_TEST);
			}
		}

		void ScreenScissorPart(const RECT &part) override
		{
			int const height = HeightDrawnInto();

			if (!CanCallOpenGL() || height == 0)
			{
				return;
			}

			// Direct3D's box goes from its top row down to (not including) its bottom one; OpenGL's starts at its lowest row, counted from the
			// bottom. A box turned inside out is empty, as Direct3D draws nothing in one.
			GLsizei const across = part.right > part.left ? (GLsizei)(part.right - part.left) : 0;
			GLsizei const down = part.bottom > part.top ? (GLsizei)(part.bottom - part.top) : 0;

			gl.Scissor((GLint)part.left, (GLint)(height - part.bottom), across, down);
		}

		long ScreenRectangle() override
		{
			// The whole screen, corner for corner as pixel_lights.cpp's DrawRectangle has it (shadowBlur.vsh leaves the corners where they are)
			D3DLVERTEX const corners[4] =
			{
				{ -1.0f,  1.0f, 0.0f, 0, 0, 0.0f, 0.0f },
				{  1.0f,  1.0f, 0.0f, 0, 0, 1.0f, 0.0f },
				{ -1.0f, -1.0f, 0.0f, 0, 0, 0.0f, 1.0f },
				{  1.0f, -1.0f, 0.0f, 0, 0, 1.0f, 1.0f },
			};

			if (!d3d.mainDecl || !R_DrawStripFromMemory(*d3d.mainDecl, corners, 2, sizeof(D3DLVERTEX)))
			{
				return E_FAIL;
			}

			return 0;
		}

	private:
		bool saidLists = false;
		bool saidNoTarget = false;
		bool saidRegisters = false;
		bool saidStage = false;

		void NotForLists()
		{
			SayOnce(saidLists, "a render list was asked of the whole-screen passes' renderer, which draws no lists (OpenGL draws them itself), so nothing was drawn");
		}
	};

	OpenGLScreenPasses screenPasses;

	// ---- WHAT IS KEPT ----

	struct KeptCard
	{
		bool kept;
		GLTargetId target;
		GLboolean blend, depthTest, stencilTest, cullFace, scissorTest;
		GLint blendSourceColour, blendDestinationColour, blendSourceAlpha, blendDestinationAlpha;
		GLboolean depthWrites;
		GLboolean colourWrites[4];
		GLint scissor[4];
		GLint stencilFunc[2], stencilRef[2], stencilReadMask[2];    // [0] front faces, [1] back faces
		GLint stencilFail[2], stencilDepthFail[2], stencilPass[2];
	};

	KeptCard kept = {};

	void Turn(GLenum what, GLboolean on)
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
}

// ---- render_screen_passes.h ----

RenderBackend &RenderSeam_ScreenPasses()
{
	return screenPasses;
}

void *RenderSeam_TargetPicture(int target, int output)
{
	return (void *)(uintptr_t)GLTarget_Colour(target, output);
}

void *RenderSeam_Target(int target)
{
	return (void *)(intptr_t)target;
}

bool RenderSeam_KeepTheCard()
{
	if (!CanCallOpenGL())
	{
		return false;
	}

	KeptCard &k = kept;

	k.target = GLTarget_Bound();
	k.blend = gl.IsEnabled(GL_BLEND);
	k.depthTest = gl.IsEnabled(GL_DEPTH_TEST);
	k.stencilTest = gl.IsEnabled(GL_STENCIL_TEST);
	k.cullFace = gl.IsEnabled(GL_CULL_FACE);
	k.scissorTest = gl.IsEnabled(GL_SCISSOR_TEST);
	gl.GetIntegerv(GL_BLEND_SRC_RGB, &k.blendSourceColour);
	gl.GetIntegerv(GL_BLEND_DST_RGB, &k.blendDestinationColour);
	gl.GetIntegerv(GL_BLEND_SRC_ALPHA, &k.blendSourceAlpha);
	gl.GetIntegerv(GL_BLEND_DST_ALPHA, &k.blendDestinationAlpha);
	gl.GetBooleanv(GL_DEPTH_WRITEMASK, &k.depthWrites);
	gl.GetBooleanv(GL_COLOR_WRITEMASK, k.colourWrites);
	gl.GetIntegerv(GL_SCISSOR_BOX, k.scissor);
	gl.GetIntegerv(GL_STENCIL_FUNC, &k.stencilFunc[0]);
	gl.GetIntegerv(GL_STENCIL_REF, &k.stencilRef[0]);
	gl.GetIntegerv(GL_STENCIL_VALUE_MASK, &k.stencilReadMask[0]);
	gl.GetIntegerv(GL_STENCIL_FAIL, &k.stencilFail[0]);
	gl.GetIntegerv(GL_STENCIL_PASS_DEPTH_FAIL, &k.stencilDepthFail[0]);
	gl.GetIntegerv(GL_STENCIL_PASS_DEPTH_PASS, &k.stencilPass[0]);
	gl.GetIntegerv(GL_STENCIL_BACK_FUNC, &k.stencilFunc[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_REF, &k.stencilRef[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_VALUE_MASK, &k.stencilReadMask[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_FAIL, &k.stencilFail[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_PASS_DEPTH_FAIL, &k.stencilDepthFail[1]);
	gl.GetIntegerv(GL_STENCIL_BACK_PASS_DEPTH_PASS, &k.stencilPass[1]);
	k.kept = true;
	return true;
}

void RenderSeam_PutBackTheCard()
{
	KeptCard &k = kept;

	if (!k.kept || !CanCallOpenGL())
	{
		return;
	}

	k.kept = false;

	// the target first: binding one sets the viewport to its whole size, which is what it was drawn with (render_gl_targets.h)
	if (k.target == 0 || !GLTarget_Bind(k.target))
	{
		GLTarget_BindScreen();
	}

	Turn(GL_BLEND, k.blend);
	Turn(GL_DEPTH_TEST, k.depthTest);
	Turn(GL_STENCIL_TEST, k.stencilTest);
	Turn(GL_CULL_FACE, k.cullFace);
	Turn(GL_SCISSOR_TEST, k.scissorTest);
	gl.BlendFuncSeparate((GLenum)k.blendSourceColour, (GLenum)k.blendDestinationColour, (GLenum)k.blendSourceAlpha, (GLenum)k.blendDestinationAlpha);
	gl.DepthMask(k.depthWrites);
	gl.ColorMask(k.colourWrites[0], k.colourWrites[1], k.colourWrites[2], k.colourWrites[3]);
	gl.Scissor(k.scissor[0], k.scissor[1], k.scissor[2], k.scissor[3]);
	gl.StencilFuncSeparate(GL_FRONT, (GLenum)k.stencilFunc[0], k.stencilRef[0], (GLuint)k.stencilReadMask[0]);
	gl.StencilFuncSeparate(GL_BACK, (GLenum)k.stencilFunc[1], k.stencilRef[1], (GLuint)k.stencilReadMask[1]);
	gl.StencilOpSeparate(GL_FRONT, (GLenum)k.stencilFail[0], (GLenum)k.stencilDepthFail[0], (GLenum)k.stencilPass[0]);
	gl.StencilOpSeparate(GL_BACK, (GLenum)k.stencilFail[1], (GLenum)k.stencilDepthFail[1], (GLenum)k.stencilPass[1]);

	// no stage reads a pass's picture any more: the game's own pictures again
	RenderGL_TakeEveryStagePictureOff();
}

// THE LIGHT TOTAL. One target, made as pixel_lights.cpp makes its totalTexture (GLTarget_CreateLightTotal), kept with the size it was made at.
// A size it failed at is kept too, so a card that can't make it is asked once for each size, not on every frame.
namespace
{
	GLTargetId lightTotal = 0;
	int lightTotalWidth = 0;
	int lightTotalHeight = 0;
	bool lightTotalFailed = false;
}

int RenderSeam_LightTotal(int width, int height)
{
	if (width <= 0 || height <= 0)
	{
		return 0;
	}

	if (width == lightTotalWidth && height == lightTotalHeight && (lightTotal != 0 || lightTotalFailed))
	{
		return lightTotal;
	}

	RenderSeam_ForgetTheLightTotal();
	lightTotalWidth = width;
	lightTotalHeight = height;
	lightTotal = GLTarget_CreateLightTotal(width, height);
	lightTotalFailed = lightTotal == 0;

	if (lightTotalFailed)
	{
		LogString("pixel lights: the light total couldn't be made at " + std::to_string(width) + " x " + std::to_string(height) +
		          " (the line before says why), so lights stay in the game's own lighting");
	}

	return lightTotal;
}

// At the renderer's end. GLTarget_ReleaseAll may have given every target back already: the number is then no target, and giving it back does
// nothing (render_gl_targets.h).
void RenderSeam_ForgetTheLightTotal()
{
	if (lightTotal != 0 && CanCallOpenGL())
	{
		GLTarget_Release(lightTotal);
	}

	lightTotal = 0;
	lightTotalWidth = 0;
	lightTotalHeight = 0;
	lightTotalFailed = false;
}
