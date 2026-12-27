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
#include "render_gl_surface.h"   // RenderGL_SetHalfPixelFor: the surface drawn on, for the half pixel
#include "render_gl_targets.h"
#include "render_gl_textures.h"   // RenderGL_PictureName: a game picture's texture
#include "render_screen_passes.h"
#include "hole_gas.h"            // HoleGas::Make: the picture of a black hole's gas

#include <stdint.h>
#include <string>
#include <vector>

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
	X(PFNGLDEPTHFUNCPROC, DepthFunc) \
	X(PFNGLBLENDFUNCSEPARATEPROC, BlendFuncSeparate) \
	X(PFNGLSCISSORPROC, Scissor) \
	X(PFNGLSTENCILFUNCSEPARATEPROC, StencilFuncSeparate) \
	X(PFNGLSTENCILOPSEPARATEPROC, StencilOpSeparate) \
	X(PFNGLGETERRORPROC, GetError) \
	X(PFNGLACTIVETEXTUREPROC, ActiveTexture) \
	X(PFNGLGENTEXTURESPROC, GenTextures) \
	X(PFNGLDELETETEXTURESPROC, DeleteTextures) \
	X(PFNGLBINDTEXTUREPROC, BindTexture) \
	X(PFNGLBINDBUFFERPROC, BindBuffer) \
	X(PFNGLPIXELSTOREIPROC, PixelStorei) \
	X(PFNGLTEXPARAMETERIPROC, TexParameteri) \
	X(PFNGLTEXIMAGE2DPROC, TexImage2D)

// What the whole-screen passes keep for themselves: the OpenGL functions they call, the renderer the passes draw through and the pictures they make
namespace
{
	// The OpenGL functions this file calls, found by name
	struct ScreenGLFunctions
	{
#define AVP_SCREEN_GL_MEMBER(type, name) type name;
		AVP_SCREEN_GL_FUNCTIONS(AVP_SCREEN_GL_MEMBER)
#undef AVP_SCREEN_GL_MEMBER
	};

	// The functions, filled in by LookForTheFunctions
	ScreenGLFunctions gl;
	// Whether the functions were looked for (once a run)
	bool functionsLookedFor = false;
	// Whether every one of them was found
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

	// Finds the functions once a window is there. False, and the log says which is missing, when one is not.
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

	// The renderer the whole-screen passes are drawn through: the list calls are never asked of it, the Screen calls are what it does
	class OpenGLScreenPasses : public RenderBackend
	{
	public:
		// The lists are OpenGL's own to draw (render_gl.cpp): never asked of this one
		void BeginList(VertexDeclaration &, VertexBuffer &, IndexBuffer &) override { NotForLists(); }
		// A list call: not asked of this renderer (see above); says so once and draws nothing
		void ClearDepth() override { NotForLists(); }
		// A list call: not asked of this renderer; says so once and draws nothing
		void SetDepthWrites(bool) override { NotForLists(); }
		// A list call: not asked of this renderer; says so once and draws nothing
		void SetPicture(uint32_t, texID_t) override { NotForLists(); }
		// A list call: not asked of this renderer; says so once and draws nothing
		void SetSeeThrough(enum TRANSLUCENCY_TYPE, bool) override { NotForLists(); }
		// A list call: not asked of this renderer; says so once and draws nothing
		void SetFiltering(uint32_t, enum FILTERING_MODE_ID) override { NotForLists(); }
		// A list call: not asked of this renderer; says so once and draws nothing
		void SetWrapping(uint32_t, enum TEXTURE_ADDRESS_MODE) override { NotForLists(); }
		// A list call: not asked of this renderer; says so once and draws nothing
		void DrawTriangles(uint32_t, uint32_t, uint32_t) override { NotForLists(); }
		// A list call: not asked of this renderer; says so once and draws nothing
		void EndList() override { NotForLists(); }

		// Makes a target the picture drawn into (0 is the window, with the level editor's box when there is one). A number that is not a target is said once and the pass draws where it was.
		void ScreenTarget(void *target) override
		{
			GLTargetId const id = (GLTargetId)(intptr_t)target;

			if (id == 0)
			{
				// the window, through the level editor's box when its view is drawn in one: Direct3D 9 keeps its viewport across the passes that draw on the window, so a pass
				// that covers the viewport covers the box
				GLTarget_BindScreen();
				RenderGL_ApplyTheScreenViewport();
			}
			else if (!GLTarget_Bind(id))
			{
				SayOnce(saidNoTarget, "a pass asked to draw into a target that isn't one (" + std::to_string(id) + "), so it draws where it was");
			}
		}

		// Clears every colour picture drawn into to 0, with every colour written and the scissor as it is; the clear colour and the writes are put back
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

		// Makes the game's shader pair the one drawn with, through the effect system
		void ScreenShader(effectID_t effect) override
		{
			if (d3d.effectSystem)
			{
				d3d.effectSystem->SetActive(effect);
			}
		}

		// Sets pixel shader registers from first on; registers past Direct3D 9's 224 are left out and said once
		void ScreenConstants(uint32_t first, const float *values, uint32_t count) override
		{
			if (!RenderGL_SetPixelRegisters(first, values, count))
			{
				SayOnce(saidRegisters, "a pass set registers " + std::to_string(first) + " on (" + std::to_string(count) + ") past Direct3D 9's 224, so they were left out");
			}
		}

		// Makes a stage read this picture exactly, pixel for pixel, held at its edges; a stage this renderer has not got is left out and said once
		void ScreenPicture(uint32_t sampler, void *picture) override
		{
			if (!RenderGL_SetStagePicture(sampler, (unsigned int)(uintptr_t)picture, false, true))
			{
				SayOnce(saidStage, "a pass put a picture on stage " + std::to_string(sampler) + ", which this renderer hasn't got, so it was left out");
			}
		}

		// Makes the first samplers stages read the game's own pictures again
		void ScreenStopReading(uint32_t samplers) override
		{
			for (uint32_t sampler = 0; sampler < samplers; sampler++)
			{
				RenderGL_TakeStagePictureOff(sampler);
			}
		}

		// Sets the card for a pass: no depth test or writes, no culling, every colour written, the stencil's marks only (not 0) when onMarksOnly, and the new colour added on top (one and one) when adding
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

		// Turns the scissor test on or off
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

		// Sets the scissor box from the rectangle (Direct3D's rows run down from the top, OpenGL's up from the bottom); a box turned inside out is empty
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

		// Draws the whole screen as two triangles through the renderer's own draw, with the corners where the lights' own rectangle puts them. Gives 0 when drawn and an error when the draw is refused.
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

		// Says once that a list was asked of this renderer
		void NotForLists()
		{
			SayOnce(saidLists, "a render list was asked of the whole-screen passes' renderer, which draws no lists (OpenGL draws them itself), so nothing was drawn");
		}
	};

	// The one renderer of the whole-screen passes
	OpenGLScreenPasses screenPasses;

	// ---- WHAT IS KEPT ----

	// The card's settings a pass changes, as they were found: the target bound, mixing, depth, stencil, scissor and colour writes (front faces [0], back faces [1])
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

	// The kept settings; empty until RenderSeam_KeepTheCard
	KeptCard kept = {};

	// Turns a card setting on or off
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

// The renderer the passes draw through
RenderBackend &RenderSeam_ScreenPasses()
{
	return screenPasses;
}

// The OpenGL texture of one output of a target, carried as a pointer; 0 for none
void *RenderSeam_TargetPicture(int target, int output)
{
	return (void *)(uintptr_t)GLTarget_Colour(target, output);
}

// A target's number, carried as a pointer
void *RenderSeam_Target(int target)
{
	return (void *)(intptr_t)target;
}

// Keeps every setting the passes change, to be put back by RenderSeam_PutBackTheCard. False with no window.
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

// Puts back what RenderSeam_KeepTheCard kept: the target (or the window with the editor's box) and every setting, and takes the passes' pictures off the stages
void RenderSeam_PutBackTheCard()
{
	KeptCard &k = kept;

	if (!k.kept || !CanCallOpenGL())
	{
		return;
	}

	k.kept = false;

	// the target first: binding one sets the viewport to its whole size, which is what it was drawn with (render_gl_targets.h). Direct3D 9 keeps the viewport in its state block, so on the
	// window it is put back as it was: the level editor's box (R_StraightBoxViewport) is the viewport the rest of the frame's drawings are made through, and its half pixel the box's own
	if (k.target == 0 || !GLTarget_Bind(k.target))
	{
		GLTarget_BindScreen();
		RenderGL_ApplyTheScreenViewport();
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
	// The light total's target
	GLTargetId lightTotal = 0;
	// The width the light total was made at
	int lightTotalWidth = 0;
	// The height the light total was made at
	int lightTotalHeight = 0;
	// Whether the card refused the light total at that size
	bool lightTotalFailed = false;
}

// The target of the light total at width x height (made once, again when the size changes); 0 when the card refused, which is said once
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

// THE BLACK HOLE'S PICTURES (render_screen_passes.h; added 2026-12-15 for the AvP port), as pixel_lights.cpp makes them for Direct3D 9: the copy of
// the frame (CopyTheFrameNow) and the gas (HoleGasPicture). Each is made the first time it is needed and kept; the copy is made again when the
// frame's size changes. RenderSeam_ForgetThePassPictures gives both back, at the renderer's end.
namespace
{
	// The target of the copy of the frame
	GLTargetId frameCopy = 0;
	// The width the copy was made at
	int frameCopyWidth = 0;
	// The height the copy was made at
	int frameCopyHeight = 0;
	// Whether the log has said the frame was not the lights' size
	bool frameCopyToldSize = false;
	// Whether the log has said the card could not copy the frame
	bool frameCopyToldNo = false;

	// The OpenGL texture of the black hole's gas
	GLuint holeGas = 0;
	// Whether the gas was made or tried
	bool holeGasTried = false;
	// Whether the log has said the gas could not be made
	bool holeGasToldNo = false;

	// Whether the log has said a pass put a picture on a stage this renderer has not got
	bool saidPictureAsStage = false;

	// alpha 255, red 128, green 0, blue 0: no streaks and no knots (pixel_lights.cpp kHoleGasPlain says why)
	uint32_t const kHoleGasPlain = 0xFF800000u;

	// A picture of width x height texels, each four bytes as Direct3D's A8R8G8B8 lays them in memory (blue, green, red, alpha), sent to the card
	// row by row: the first row is at the place 0 down, as Direct3D's first row is (holeGas.fxh.glsl reads it there). 0, and nothing kept, if
	// the card won't take it. The texture bound on stage 0, the buffer pictures are read from and the rows' layout are put back as they were.
	GLuint MadePicture(int width, int height, const uint32_t *texels)
	{
		GLint activeWas = 0, textureWas = 0, unpackBufferWas = 0, alignmentWas = 4, rowLengthWas = 0, skipRowsWas = 0, skipPixelsWas = 0;

		gl.GetIntegerv(GL_ACTIVE_TEXTURE, &activeWas);
		gl.ActiveTexture(GL_TEXTURE0);
		gl.GetIntegerv(GL_TEXTURE_BINDING_2D, &textureWas);
		gl.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackBufferWas);
		gl.GetIntegerv(GL_UNPACK_ALIGNMENT, &alignmentWas);
		gl.GetIntegerv(GL_UNPACK_ROW_LENGTH, &rowLengthWas);
		gl.GetIntegerv(GL_UNPACK_SKIP_ROWS, &skipRowsWas);
		gl.GetIntegerv(GL_UNPACK_SKIP_PIXELS, &skipPixelsWas);

		// the error flag empty first, so an error after the upload is the upload's own
		for (int i = 0; i < 8 && gl.GetError() != GL_NO_ERROR; i++)
		{
		}

		GLuint picture = 0;

		gl.GenTextures(1, &picture);
		gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
		gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
		gl.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
		gl.PixelStorei(GL_UNPACK_SKIP_ROWS, 0);
		gl.PixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
		gl.BindTexture(GL_TEXTURE_2D, picture);
		// one picture, no smaller copies: Direct3D's renderer reads none (MIPFILTER NONE), and a texture with none must say so to be read at all
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
		gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_BGRA, GL_UNSIGNED_BYTE, texels);

		bool const made = picture != 0 && gl.GetError() == GL_NO_ERROR;

		gl.PixelStorei(GL_UNPACK_ALIGNMENT, alignmentWas);
		gl.PixelStorei(GL_UNPACK_ROW_LENGTH, rowLengthWas);
		gl.PixelStorei(GL_UNPACK_SKIP_ROWS, skipRowsWas);
		gl.PixelStorei(GL_UNPACK_SKIP_PIXELS, skipPixelsWas);
		gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)unpackBufferWas);
		gl.BindTexture(GL_TEXTURE_2D, (GLuint)textureWas);
		gl.ActiveTexture((GLenum)activeWas);

		if (!made && picture != 0)
		{
			gl.DeleteTextures(1, &picture);
			picture = 0;
		}

		return picture;
	}
}

// Copies the frame drawn on now into a picture of its own, texel for texel, and gives its texture. 0, said once, when the frame is not the size asked or the card cannot copy.
void *RenderSeam_FrameCopy(unsigned int width, unsigned int height)
{
	if (!CanCallOpenGL() || width == 0 || height == 0)
	{
		return 0;
	}

	// the frame drawn on now: the screen, or a target the frame is drawn into
	GLTargetId const drawnOn = GLTarget_Bound();
	int frameWidth = 0;
	int frameHeight = 0;
	bool const known = drawnOn == 0 ? PlatformGL_Size(&frameWidth, &frameHeight) : GLTarget_Size(drawnOn, &frameWidth, &frameHeight);

	if (!known || frameWidth != (int)width || frameHeight != (int)height)
	{
		SayOnce(frameCopyToldSize, "sun: the frame isn't the size the lights were made at, so it isn't copied: a black hole's sky isn't bent, and a sky body in "
		                           "front of the sun or another body is drawn without what was behind it (said once)");
		return 0;
	}

	if (frameCopy != 0 && (frameCopyWidth != frameWidth || frameCopyHeight != frameHeight))
	{
		GLTarget_Release(frameCopy);
		frameCopy = 0;
	}

	if (frameCopy == 0)
	{
		GLTargetSpec spec;

		spec.width = frameWidth;
		spec.height = frameHeight;
		spec.colour[0] = kGLTargetRGBA8;   // the frame's own kind: 8 bits each of red, green, blue and alpha
		frameCopy = GLTarget_Create(spec);
		frameCopyWidth = frameWidth;
		frameCopyHeight = frameHeight;
	}

	// the same size, so the copy is texel for texel
	if (frameCopy == 0 || !GLTarget_Copy(drawnOn, frameCopy, false))
	{
		SayOnce(frameCopyToldNo, "sun: the card couldn't copy the frame, so a black hole's sky isn't bent, and a sky body in front of the sun or another body "
		                         "is drawn without what was behind it (said once)");
		return 0;
	}

	return (void *)(uintptr_t)GLTarget_Colour(frameCopy, 0);
}

// The picture of a black hole's gas, made once: its own texels, or a plain one-texel picture when those cannot be made. 0 when neither can.
void *RenderSeam_HoleGasPicture()
{
	if (!CanCallOpenGL())
	{
		return 0;
	}

	if (!holeGasTried)
	{
		std::vector<uint32_t> texels;

		holeGasTried = true;
		HoleGas::Make(texels);

		if (texels.size() == (size_t)HoleGas::kAround * (size_t)HoleGas::kAcross)
		{
			holeGas = MadePicture(HoleGas::kAround, HoleGas::kAcross, texels.data());
		}

		if (holeGas == 0)
		{
			holeGas = MadePicture(1, 1, &kHoleGasPlain);
		}

		if (holeGas == 0)
		{
			SayOnce(holeGasToldNo, "sun: the card couldn't make the picture of a black hole's gas, so its gas is drawn faint (said once)");
		}
	}

	return (void *)(uintptr_t)holeGas;
}

// THE PULSAR'S OWN PICTURE (render_screen_passes.h; added 2026-12-15 for the AvP port), as pixel_lights.cpp's PixelLights_BodyPictureBegin and
// PixelLights_BodyPictureEnd make and draw on it for Direct3D 9: a target the frame's size with one colour picture of the frame's own kind,
// made the first time it is needed and made again when the frame's size changes. While it is drawn on, the target drawn on before is held,
// and bound again at the end (binding a target sets the view to its whole size, as Direct3D's view is put back there).
namespace
{
	// The pulsar's own picture: the target drawn on while the pulsar is drawn
	GLTargetId bodyPicture = 0;
	// The width the pulsar's picture was made at
	int bodyPictureWidth = 0;
	// The height the pulsar's picture was made at
	int bodyPictureHeight = 0;
	// The target that was drawn on before the pulsar's picture, to bind again at the end
	GLTargetId bodyPictureDrawnOnBefore = 0;
	// Whether the pulsar's picture is being drawn on
	bool bodyPictureOn = false;
	// Whether the log has said the frame was not the lights' size
	bool bodyPictureToldSize = false;
	// Whether the log has said the picture could not be made or drawn on
	bool bodyPictureToldNo = false;
}

// Starts the pulsar's own picture: makes it at the frame's size, empties it whole and draws into it from now on. False, and the log says why once, when it is on already, the frame is not that size or the card cannot.
bool RenderSeam_BodyPictureBegin(unsigned int width, unsigned int height)
{
	if (bodyPictureOn || !CanCallOpenGL() || width == 0 || height == 0)
	{
		return false;
	}

	// the frame drawn on now: the screen, or a target the frame is drawn into; the picture must be its size, as for the frame's copy
	GLTargetId const drawnOn = GLTarget_Bound();
	int frameWidth = 0;
	int frameHeight = 0;
	bool const known = drawnOn == 0 ? PlatformGL_Size(&frameWidth, &frameHeight) : GLTarget_Size(drawnOn, &frameWidth, &frameHeight);

	if (!known || frameWidth != (int)width || frameHeight != (int)height)
	{
		SayOnce(bodyPictureToldSize, "sun: the frame isn't the size the lights were made at, so the pulsar isn't bent by its own lens (said once)");
		return false;
	}

	if (bodyPicture != 0 && (bodyPictureWidth != frameWidth || bodyPictureHeight != frameHeight))
	{
		GLTarget_Release(bodyPicture);
		bodyPicture = 0;
	}

	if (bodyPicture == 0)
	{
		GLTargetSpec spec;

		spec.width = frameWidth;
		spec.height = frameHeight;
		spec.colour[0] = kGLTargetRGBA8;   // the frame's own kind: 8 bits each of red, green, blue and alpha
		bodyPicture = GLTarget_Create(spec);
		bodyPictureWidth = frameWidth;
		bodyPictureHeight = frameHeight;
	}

	if (bodyPicture == 0 || !GLTarget_Bind(bodyPicture))
	{
		SayOnce(bodyPictureToldNo, "sun: the card couldn't make or draw on the pulsar's own picture, so it isn't bent by its own lens (said once)");

		if (drawnOn == 0 || !GLTarget_Bind(drawnOn))
		{
			GLTarget_BindScreen();
			RenderGL_ApplyTheScreenViewport();
		}

		return false;
	}

	// emptied whole, as Direct3D clears it with the scissor off (RenderSeam_PutBackTheCard puts the scissor back)
	gl.Disable(GL_SCISSOR_TEST);
	screenPasses.ScreenClear();
	bodyPictureDrawnOnBefore = drawnOn;
	bodyPictureOn = true;
	return true;
}

// Ends the pulsar's own picture: binds the target drawn on before and gives the picture's texture; 0 when it was not started
void *RenderSeam_BodyPictureEnd()
{
	if (!bodyPictureOn || !CanCallOpenGL())
	{
		return 0;
	}

	bodyPictureOn = false;

	if (bodyPictureDrawnOnBefore == 0 || !GLTarget_Bind(bodyPictureDrawnOnBefore))
	{
		GLTarget_BindScreen();
		RenderGL_ApplyTheScreenViewport();
	}

	return (void *)(uintptr_t)GLTarget_Colour(bodyPicture, 0);
}

// THE LEVEL EDITOR'S SKY (render_screen_passes.h; added 2026-12-19 for the AvP port), as d3d_render.cpp's DrawTheSkyBehindTheEditor makes its two
// pictures for Direct3D 9: the picture of what is drawn, a target the frame's size with one colour picture of the frame's own kind and a depth of
// its own, which the world's depth is copied into (render_gl_targets.h: a picture can't share the window's); and the distance picture, a target
// with one picture of one float, cleared to 0. Each is made the first time it is needed and made again when the frame's size changes.
// THE DRAWN PICTURE is made as Direct3D's is: emptied to 0, then one square over the whole picture at the farthest depth, black with alpha 1,
// drawn with the depth test "greater", so it is kept only where the level wrote something nearer than the farthest depth (the sky is drawn with
// no depth, so its pixels still hold the farthest). The same test as ShadowMarks_DimWorld's (render_gl_shadows.cpp).
namespace
{
	// The picture of what is drawn behind the editor's views, with the world's depth under it
	GLTargetId editorDrawn = 0;
	// The distance picture, cleared to 0
	GLTargetId editorDistance = 0;
	// The width the two were made at
	int editorWidth = 0;
	// The height the two were made at
	int editorHeight = 0;
	// Whether the log has said the frame was not the size asked
	bool editorToldSize = false;
	// Whether the log has said the card could not make or draw the pictures
	bool editorToldNo = false;

	// One corner of a flat square over the screen, laid out as d3d.rhwDecl says: a place of four numbers, a colour, a place on a picture
	struct EditorSquareCorner
	{
		float x, y, z, w;
		uint32_t colour;
		float u, v;
	};

	// The square: black with alpha 1, at the farthest depth (Direct3D's numbers: 1 is the farthest), through rhw.vsh and rhw.psh, with the
	// card's settings as the caller set them
	bool DrawTheDrawnSquare()
	{
		if (!d3d.effectSystem || d3d.rhwEffect == kNullEffectID || !d3d.rhwDecl)
		{
			return false;
		}

		uint32_t const black = 0xFF000000u;
		EditorSquareCorner const square[4] =
		{
			{ -1.0f,  1.0f, 1.0f, 1.0f, black, 0.0f, 0.0f },
			{  1.0f,  1.0f, 1.0f, 1.0f, black, 0.0f, 0.0f },
			{ -1.0f, -1.0f, 1.0f, 1.0f, black, 0.0f, 0.0f },
			{  1.0f, -1.0f, 1.0f, 1.0f, black, 0.0f, 0.0f },
		};

		R_MATRIX same;
		R_MatrixIdentity(&same);

		d3d.effectSystem->SetActive(d3d.rhwEffect);
		d3d.effectSystem->SetVertexShaderConstant(d3d.rhwEffect, 0, CONST_MATRIX, &same);   // rhw.vsh's Projection, its one number
		return R_DrawStripFromMemory(*d3d.rhwDecl, square, 2, sizeof(EditorSquareCorner));
	}

	// Puts back the target drawn on before: the screen, with its viewport, or a target
	void DrawOnAgain(GLTargetId drawnOn)
	{
		if (drawnOn == 0 || !GLTarget_Bind(drawnOn))
		{
			GLTarget_BindScreen();
			RenderGL_ApplyTheScreenViewport();
		}
	}
}

// Makes the editor's sky pictures at the frame's size: the distance picture (cleared to 0, given in *distance) and the picture of what is drawn, emptied, then a black square at the farthest depth kept only where the level wrote something nearer. Gives that picture's texture, or 0 (said once) when the size is wrong or the card cannot.
void *RenderSeam_EditorDrawnPictures(unsigned int width, unsigned int height, void **distance)
{
	if (distance)
	{
		*distance = 0;
	}

	if (!distance || !CanCallOpenGL() || width == 0 || height == 0)
	{
		return 0;
	}

	// the frame drawn on now: the screen, or a target the frame is drawn into; the pictures must be its size, as for the frame's copy
	GLTargetId const drawnOn = GLTarget_Bound();
	int frameWidth = 0;
	int frameHeight = 0;
	bool const known = drawnOn == 0 ? PlatformGL_Size(&frameWidth, &frameHeight) : GLTarget_Size(drawnOn, &frameWidth, &frameHeight);

	if (!known || frameWidth != (int)width || frameHeight != (int)height)
	{
		SayOnce(editorToldSize, "editor's sky: the frame isn't the size asked for, so the sun and the bodies aren't drawn behind the level editor's views (said once)");
		return 0;
	}

	if ((editorDrawn != 0 || editorDistance != 0) && (editorWidth != frameWidth || editorHeight != frameHeight))
	{
		GLTarget_Release(editorDrawn);
		GLTarget_Release(editorDistance);
		editorDrawn = 0;
		editorDistance = 0;
	}

	if (editorDrawn == 0)
	{
		GLTargetSpec spec;

		spec.width = frameWidth;
		spec.height = frameHeight;
		spec.colour[0] = kGLTargetRGBA8;     // Direct3D's A8R8G8B8, as its picture of what is drawn
		spec.depth = kGLTargetD24S8;         // the one the world's depth is copied into
		editorDrawn = GLTarget_Create(spec);
	}

	if (editorDistance == 0)
	{
		GLTargetSpec spec;

		spec.width = frameWidth;
		spec.height = frameHeight;
		spec.colour[0] = kGLTargetR32F;      // the distance picture's kind (GLTarget_CreateDistancePicture)
		editorDistance = GLTarget_Create(spec);
	}

	editorWidth = frameWidth;
	editorHeight = frameHeight;

	// the distance picture: 0 everywhere; the drawn picture: emptied, the world's depth under it
	if (editorDrawn == 0 || editorDistance == 0 || !GLTarget_ClearColour(editorDistance, 0, 0.0f, 0.0f, 0.0f, 0.0f) ||
		!GLTarget_ClearColour(editorDrawn, 0, 0.0f, 0.0f, 0.0f, 0.0f) || !GLTarget_CopyWorldDepth(editorDrawn) || !GLTarget_Bind(editorDrawn))
	{
		SayOnce(editorToldNo, "editor's sky: the card couldn't make or draw the pictures, so the sun and the bodies aren't drawn behind the level editor's views (said once)");
		DrawOnAgain(drawnOn);
		return 0;
	}

	// the card's settings the square needs, each as it was put back after it
	GLboolean const blendWas = gl.IsEnabled(GL_BLEND);
	GLboolean const depthTestWas = gl.IsEnabled(GL_DEPTH_TEST);
	GLboolean const stencilTestWas = gl.IsEnabled(GL_STENCIL_TEST);
	GLboolean const cullWas = gl.IsEnabled(GL_CULL_FACE);
	GLboolean const scissorWas = gl.IsEnabled(GL_SCISSOR_TEST);
	GLint depthFuncWas = GL_LEQUAL;
	GLboolean depthWritesWas = GL_TRUE;
	GLboolean colourWritesWas[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };

	gl.GetIntegerv(GL_DEPTH_FUNC, &depthFuncWas);
	gl.GetBooleanv(GL_DEPTH_WRITEMASK, &depthWritesWas);
	gl.GetBooleanv(GL_COLOR_WRITEMASK, colourWritesWas);

	gl.Disable(GL_BLEND);
	gl.Disable(GL_STENCIL_TEST);
	gl.Disable(GL_CULL_FACE);
	gl.Disable(GL_SCISSOR_TEST);
	gl.Enable(GL_DEPTH_TEST);
	gl.DepthFunc(GL_GREATER);
	gl.DepthMask(GL_FALSE);
	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	bool const drawn = DrawTheDrawnSquare();

	gl.ColorMask(colourWritesWas[0], colourWritesWas[1], colourWritesWas[2], colourWritesWas[3]);
	gl.DepthMask(depthWritesWas);
	gl.DepthFunc((GLenum)depthFuncWas);
	(depthTestWas ? gl.Enable : gl.Disable)(GL_DEPTH_TEST);
	(scissorWas ? gl.Enable : gl.Disable)(GL_SCISSOR_TEST);
	(cullWas ? gl.Enable : gl.Disable)(GL_CULL_FACE);
	(stencilTestWas ? gl.Enable : gl.Disable)(GL_STENCIL_TEST);
	(blendWas ? gl.Enable : gl.Disable)(GL_BLEND);
	DrawOnAgain(drawnOn);

	if (!drawn)
	{
		SayOnce(editorToldNo, "editor's sky: rhw.vsh/rhw.psh couldn't draw the picture of what is drawn, so the sun and the bodies aren't drawn behind the level "
		                      "editor's views (said once)");
		return 0;
	}

	*distance = (void *)(uintptr_t)GLTarget_Colour(editorDistance, 0);
	return (void *)(uintptr_t)GLTarget_Colour(editorDrawn, 0);
}

// Puts a picture on a stage, smoothed or not and repeated across, down or both; a stage this renderer has not got is left out and said once
void RenderSeam_ScreenPictureAs(uint32_t stage, void *picture, bool smooth, bool repeatedAcross, bool repeatedDown)
{
	unsigned int const name = (unsigned int)(uintptr_t)picture;
	bool const done = (repeatedAcross && !repeatedDown) ? RenderGL_SetStagePictureHeldDown(stage, name, smooth) :
		RenderGL_SetStagePicture(stage, name, smooth, !repeatedAcross);

	if (!done)
	{
		SayOnce(saidPictureAsStage, "a pass put a picture on stage " + std::to_string(stage) + ", which this renderer hasn't got, so it was left out");
	}
}

// The same for one of the game's own pictures, by its number
void RenderSeam_ScreenGamePicture(uint32_t stage, texID_t picture, bool smooth, bool repeatedAcross, bool repeatedDown)
{
	RenderSeam_ScreenPictureAs(stage, (void *)(uintptr_t)RenderGL_PictureName(picture), smooth, repeatedAcross, repeatedDown);
}

// Puts one of the game's own pictures, with all its smaller copies, on a stage; a stage this renderer has not got is left out and said once
void RenderSeam_ScreenGamePictureWithCopies(uint32_t stage, texID_t picture)
{
	if (!RenderGL_SetStagePictureHeldDownWithCopies(stage, RenderGL_PictureName(picture)))
	{
		SayOnce(saidPictureAsStage, "a pass put a picture on stage " + std::to_string(stage) + ", which this renderer hasn't got, so it was left out");
	}
}

// Sets the card to draw over what is there: what it gives plus what is there times one less its alpha, writing no alpha, so what is drawn hides what is behind it
void RenderSeam_ScreenHides()
{
	if (!CanCallOpenGL())
	{
		return;
	}

	gl.Enable(GL_BLEND);
	gl.BlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
}

// Sets the card to add colour (one and one), writing no alpha
void RenderSeam_ScreenAddsColourOnly()
{
	if (!CanCallOpenGL())
	{
		return;
	}

	gl.Enable(GL_BLEND);
	gl.BlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
	gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
}

// Gives back every picture the passes made (the frame's copy, the gas, the pulsar's picture and the editor's sky) and forgets their sizes
void RenderSeam_ForgetThePassPictures()
{
	if (CanCallOpenGL())
	{
		if (frameCopy != 0)
		{
			GLTarget_Release(frameCopy);
		}

		if (holeGas != 0)
		{
			gl.DeleteTextures(1, &holeGas);
		}

		if (bodyPicture != 0)
		{
			GLTarget_Release(bodyPicture);
		}

		GLTarget_Release(editorDrawn);      // (0 does nothing)
		GLTarget_Release(editorDistance);
	}

	editorDrawn = 0;
	editorDistance = 0;
	editorWidth = 0;
	editorHeight = 0;

	frameCopy = 0;
	frameCopyWidth = 0;
	frameCopyHeight = 0;
	holeGas = 0;
	holeGasTried = false;
	bodyPicture = 0;
	bodyPictureWidth = 0;
	bodyPictureHeight = 0;
	bodyPictureDrawnOnBefore = 0;
	bodyPictureOn = false;
}
