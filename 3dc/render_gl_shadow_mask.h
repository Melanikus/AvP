// render_gl_shadow_mask.h: the shadows' MASK on OpenGL (written 2026-12-15 for the AvP port). The file that does it is render_gl_shadow_mask.cpp.
//
// WHAT THE MASK IS. A picture the screen's size, one number for each pixel: how much of the light that reaches the pixel is blocked, 0 for none and 1 for all of it. Each light's
// shadow prisms are marked in a stencil, and every pixel the stencil marked has that light's share of all the light added to the mask (render_gl_shadows.cpp, ShadowMarks_MaskAddShare). At
// the end the mask is softened and multiplied into the screen. Direct3D 9's pass (d3d_render.cpp, ToyShadows_Draw) does the same into toyMaskSurface.
//
// WHY ITS OWN DEPTH. Direct3D 9 draws the prisms and the mask with the SCREEN's depth and stencil, whichever picture is the colour. Here the scene stays in the window, and the world's depth and
// stencil are COPIED into the mask's own on request (render_gl_targets.h, GLTarget_CopyWorldDepth), so the prisms are marked in the mask's stencil, tested against the world's depth, and the
// screen's own stencil is never touched.
//
// ONE MASK, one size (the screen's), made the first time a frame asks and made again when the screen's size changes. It is given back at the renderer's end
// (render_gl_surface_pictures.h, GLSurfacePictures_End) and, with every other target, when the card is lost.

#ifndef RENDER_GL_SHADOW_MASK_H
#define RENDER_GL_SHADOW_MASK_H

#include "render_gl_targets.h"

// Makes the mask ready for a frame's shadows: made if it is not there or the screen's size changed, the world's depth copied into it and its stencil emptied, every pixel of it cleared to 0
// (nothing blocked), and it is the picture drawn into from now on. The depth is copied from depthFrom, a target of the screen's size that holds the world's depth of this frame already (the
// surface pictures), or from the screen when it is 0. False when it can't be made (the log says why, once), and then nothing was changed.
bool GLShadowMask_Begin(GLTargetId depthFrom = 0);

// The picture drawn into from now on: the mask (true), or the screen (false). False for the mask when it is not made.
bool GLShadowMask_DrawInto(bool mask);

// Every pixel of the mask to 0 again, the whole of it whatever the scissor (a flare's own mask is made afresh for each flare)
void GLShadowMask_Empty();

// The mask's target (render_gl_targets.h), 0 when it is not made
GLTargetId GLShadowMask_Target();

// Gives it back (and forgets it)
void GLShadowMask_Release();

// How much of full white a flare's mask paints, 0 to 255, from the amount the game gives (0 to 1 of full white). It is rounded up, so that every position of a flare together reach all the way. Both
// callers pass a constant today (1.0 for a flare's own mask, kToyCloakedShadow, 0.25, for a cloaked thing's shadow, d3d_render.cpp), but the amount is a float handed in, so a caller that works it out later could
// hand in anything: below 0, or not a number at all, paints nothing; above 1 paints all of it.
inline uint32_t GLShadowMask_FlareGrey(float amount)
{
	if (!(amount > 0.0f))   // also a number that is not a number: every comparison with it is false
	{
		return 0;
	}

	if (amount >= 1.0f)
	{
		return 255;
	}

	float const scaled = amount * 255.0f;
	uint32_t grey = (uint32_t)scaled;

	if ((float)grey < scaled)
	{
		grey++;
	}

	return grey > 255 ? 255 : grey;
}

#endif   // RENDER_GL_SHADOW_MASK_H
