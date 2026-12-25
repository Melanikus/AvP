// render_null_shadows.cpp: the shadow pass's drawing (shadow_marks.h) for the renderer that draws nothing, in the game with no screen
// (avp_headless). Written 2026-12-15 for the AvP port.
//
// There is no card and no stencil, so the marks can never run: the shadow pass (d3d_render.cpp) asks ShadowMarks_CanRun, hears no, and
// draws nothing, as Direct3D 9's pass draws nothing on a run with no screen. The other calls are never reached; they do nothing, so a call
// made by mistake changes nothing either. Without it the headless game would not link: the shared code names these calls. READ FIRST: shadow_marks.h.
// Nothing from outside enters here.

#include "shadow_marks.h"

// ShadowMarks_CanRun: says whether this renderer can mark shadows now. Here: says no (false).
bool ShadowMarks_CanRun()
{
	return false;
}

// ShadowMarks_Begin: keeps the card's settings the shadow calls change. Here: says no (false).
bool ShadowMarks_Begin()
{
	return false;
}

// ShadowMarks_Mark: clears the stencil and marks every pixel inside the shadow prisms. Here: does nothing.
void ShadowMarks_Mark(const float *, int, const LightReachBox &)
{
}

// ShadowMarks_DarkenMarked: mixes black into the marked pixels. Here: does nothing.
void ShadowMarks_DarkenMarked(uint32_t, const LightReachBox &)
{
}

// ShadowMarks_DimWorld: multiplies every pixel the level was drawn on by a colour. Here: does nothing.
void ShadowMarks_DimWorld(uint32_t)
{
}

// ShadowMarks_End: puts back every setting Begin kept. Here: does nothing.
void ShadowMarks_End()
{
}

// ShadowMarks_PicturesCanRun: says whether the lights can be added per pixel now. Here: says no (false).
bool ShadowMarks_PicturesCanRun()
{
	return false;
}

// ShadowMarks_LightTotal: adds up all the lights at each pixel, once a frame, and gives how much of the screen it asked. Here: adds nothing and says 0 of the screen was asked.
float ShadowMarks_LightTotal(const float *, int, const LightReachBox *, const bool *)
{
	return 0.0f;
}

// ShadowMarks_AddLight: adds one light per pixel, less what its shadows block. Here: does nothing.
void ShadowMarks_AddLight(const float *, const LightReachBox &)
{
}

// ShadowMarks_MaskBegin: makes the shadow mask ready. Here: says no (false).
bool ShadowMarks_MaskBegin()
{
	return false;
}

// ShadowMarks_MaskDrawInto: chooses whether the next calls draw into the mask or the screen. Here: does nothing.
void ShadowMarks_MaskDrawInto(bool)
{
}

// ShadowMarks_MaskAddShare: adds one light's share of the light to the mask where the stencil marks it. Here: does nothing.
void ShadowMarks_MaskAddShare(const float *, float, const LightReachBox &)
{
}

// ShadowMarks_MaskPaintFlare: paints the pixels the stencil marked white in the mask. Here: does nothing.
void ShadowMarks_MaskPaintFlare(bool, float, const LightReachBox &)
{
}

// ShadowMarks_MaskApply: softens the mask and multiplies it into the screen. Here: does nothing.
void ShadowMarks_MaskApply(bool, float)
{
}
