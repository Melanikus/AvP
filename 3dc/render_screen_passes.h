// render_screen_passes.h: who draws the whole-screen passes (render_seam.h's Screen calls) in a game built without Direct3D 9, and the pictures
// they read. Written 2026-12-15 for the AvP port.
//
// WHY. The passes that light each pixel (light_passes.h) and the shoulder lamp ask a RenderBackend for their whole-screen drawing. With Direct3D 9
// that is RenderSeam_Direct3D9(). A game built without it is one of two programs, each with its own renderer: avp_gl draws with OpenGL
// (render_gl_screen_passes.cpp), and avp_headless draws nothing (render_null_screen_passes.cpp). The code that asks, d3d_render.cpp, is the same
// in both, so it asks through these calls, and each program answers them with its own.
//
// A TARGET here is one of the frame's pictures that are drawn into (render_gl_targets.h's GLTargetId: 0 is the screen), and its outputs 0 to 3
// are its colour pictures.

#ifndef RENDER_SCREEN_PASSES_H
#define RENDER_SCREEN_PASSES_H

#include "render_seam.h"

// The renderer for the whole-screen passes
RenderBackend &RenderSeam_ScreenPasses();

// One colour picture of a target, as the renderer above reads it (ScreenPicture, LightPassPictures). 0 for none.
void *RenderSeam_TargetPicture(int target, int output);

// A target, as the renderer above draws into it (ScreenTarget). Target 0 is the screen.
void *RenderSeam_Target(int target);

// Before a run of passes, keeps every setting of the card that the Screen calls change; after it, puts each back, draws on the target that was
// drawn on before, and leaves no stage reading a pass's picture. Direct3D 9's passes do the same with a state block. Keep says false when it
// can't, and then the passes are not drawn.
bool RenderSeam_KeepTheCard();
void RenderSeam_PutBackTheCard();

#endif   // RENDER_SCREEN_PASSES_H
