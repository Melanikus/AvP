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

// Makes the mask ready for a frame's shadows: made if it is not there or the screen's size changed, the world's depth and stencil copied into it, every pixel of it cleared to 0 (nothing
// blocked), and it is the picture drawn into from now on. False when it can't be made (the log says why, once), and then nothing was changed.
bool GLShadowMask_Begin();

// The picture drawn into from now on: the mask (true), or the screen (false). False for the mask when it is not made.
bool GLShadowMask_DrawInto(bool mask);

// Every pixel of the mask to 0 again, the whole of it whatever the scissor (a flare's own mask is made afresh for each flare)
void GLShadowMask_Empty();

// The mask's target (render_gl_targets.h), 0 when it is not made
GLTargetId GLShadowMask_Target();

// Gives it back (and forgets it)
void GLShadowMask_Release();

#endif   // RENDER_GL_SHADOW_MASK_H
