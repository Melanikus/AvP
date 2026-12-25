// render_gl_shadow_mask.cpp: the shadows' mask on OpenGL (written 2026-12-15 for the AvP port). render_gl_shadow_mask.h says what it is and why it has its own depth.

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // windows.h (which 3dc.h brings in) would make min and max macros
#endif
#endif
#include <GL/glcorearb.h>   // the Khronos header (dependencies/khronos-opengl): OpenGL's types, its numbers and its functions' types

#include "3dc.h"
#include "render_gl_shadow_mask.h"
#include "render_gl_surface.h"   // RenderGL_ApplyTheScreenViewport
#include "render_tripwire.h"   // Headless
#include "platform_gl.h"
#include "logstring.h"

#include <string>

// The OpenGL functions this file calls (the scissor test is the only setting it touches itself), looked up once by name through the window, as render_gl.cpp does
#define AVP_MASK_GL_FUNCTIONS(X) \
	X(PFNGLISENABLEDPROC, IsEnabled) \
	X(PFNGLENABLEPROC, Enable) \
	X(PFNGLDISABLEPROC, Disable)

// What the mask keeps for itself: three OpenGL functions, its target and its size, and the size the card refused
namespace
{
	// The OpenGL functions this file calls, found by name
	struct GLFunctions
	{
#define AVP_MASK_GL_MEMBER(type, name) type name;
		AVP_MASK_GL_FUNCTIONS(AVP_MASK_GL_MEMBER)
#undef AVP_MASK_GL_MEMBER
	};

	// The functions, filled in by EnsureFunctions
	GLFunctions gl;
	// Whether the functions were looked for
	bool functionsTried = false;
	// Whether every one of them was found
	bool functionsFound = false;

	// Finds the functions once a window is there. False (and tried again later) with no window; false for good if one is missing.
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

#define AVP_MASK_GL_LOAD(type, name) \
		{ \
			void *const address = PlatformGL_ProcAddress("gl" #name); \
			gl.name = reinterpret_cast<type>(address); \
			all = all && address != NULL; \
		}
		AVP_MASK_GL_FUNCTIONS(AVP_MASK_GL_LOAD)
#undef AVP_MASK_GL_LOAD

		functionsFound = all;
		return functionsFound;
	}

	// The mask's target, 0 when there is none
	GLTargetId maskTarget = 0;
	// The width the mask was made at
	int maskWidth = 0;
	// The height the mask was made at
	int maskHeight = 0;
	// The size the card wouldn't make a mask at (0 when it has not refused): not tried again at that size, and tried again at any other, which is what "until the screen's size changes" means. A flag that only
	// a Release put right left the shadows on the flat route for good after one refusal, whatever the window did next (the hostile-input test of 2026-12-15 found it).
	int failedWidth = 0;
	// The height the card refused to make a mask at, 0 when it has not refused (see the width above)
	int failedHeight = 0;

	// Says once in the log why the mask is off, so a run with no soft shadows says why
	void SayOnce(const char *why)
	{
		static const char *said = NULL;

		if (said != why)
		{
			said = why;
			LogString(std::string("shadow mask (OpenGL): ") + why);
		}
	}

	// Gives the mask's target back and forgets its size
	void GiveBack()
	{
		GLTarget_Release(maskTarget);
		maskTarget = 0;
		maskWidth = 0;
		maskHeight = 0;
	}
}

// Starts the mask: makes it at the screen's size (once, and again when the size changes), copies the world's depth into it (from depthFrom when that holds it already), empties it and draws into it from now on. False, and the log says why once, when the card cannot, and then the shadows take the flat route.
bool GLShadowMask_Begin(GLTargetId depthFrom)
{
	int width = 0, height = 0;

	if (Headless || !EnsureFunctions() || !PlatformGL_Size(&width, &height) || width < 1 || height < 1)
	{
		return false;
	}

	if (maskTarget != 0 && (maskWidth != width || maskHeight != height))
	{
		GiveBack();
	}

	if (maskTarget == 0)
	{
		if (failedWidth == width && failedHeight == height)
		{
			return false;
		}

		maskTarget = GLTarget_CreateShadowMask(width, height);

		if (maskTarget == 0)
		{
			failedWidth = width;
			failedHeight = height;
			SayOnce("the card wouldn't make the mask, so the shadows take the flat route");
			return false;
		}

		failedWidth = 0;
		failedHeight = 0;
		maskWidth = width;
		maskHeight = height;
	}

	// the world's depth in the mask's own (its stencil emptied), from a target that holds it already when there is one, then nothing blocked anywhere
	bool const copied = depthFrom != 0 ? GLTarget_CopyDepth(depthFrom, maskTarget) : GLTarget_CopyWorldDepth(maskTarget);

	if (!copied)
	{
		SayOnce("the world's depth wouldn't copy into the mask, so the shadows take the flat route");
		return false;
	}

	GLShadowMask_Empty();

	return GLTarget_Bind(maskTarget);
}

// Chooses where the next drawing goes: into the mask (true) or back to the screen with the editor's box applied (false). False when the mask is wanted and there is none.
bool GLShadowMask_DrawInto(bool mask)
{
	if (!mask)
	{
		GLTarget_BindScreen();
		RenderGL_ApplyTheScreenViewport();   // the level editor's box, if the view is drawn in one
		return true;
	}

	return maskTarget != 0 && GLTarget_Bind(maskTarget);
}

// Empties the mask: every pixel of its picture to 0, the whole of it whatever scissor is set; the scissor is put back
void GLShadowMask_Empty()
{
	if (maskTarget == 0 || !EnsureFunctions())
	{
		return;
	}

	// a clear is cut by the scissor, and this one is the whole mask
	bool const scissor = gl.IsEnabled(GL_SCISSOR_TEST) == GL_TRUE;

	gl.Disable(GL_SCISSOR_TEST);
	GLTarget_ClearColour(maskTarget, 0, 0.0f, 0.0f, 0.0f, 0.0f);

	if (scissor)
	{
		gl.Enable(GL_SCISSOR_TEST);
	}
}

// The mask's target; 0 when there is none
GLTargetId GLShadowMask_Target()
{
	return maskTarget;
}

// Gives the mask back and forgets a size the card refused, so the next Begin tries again
void GLShadowMask_Release()
{
	GiveBack();
	failedWidth = 0;
	failedHeight = 0;
}
