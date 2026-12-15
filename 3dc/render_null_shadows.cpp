// render_null_shadows.cpp: the shadow pass's drawing (shadow_marks.h) for the renderer that draws nothing, in the game with no screen
// (avp_headless). Written 2026-12-15 for the AvP port.
//
// There is no card and no stencil, so the marks can never run: the shadow pass (d3d_render.cpp) asks ShadowMarks_CanRun, hears no, and
// draws nothing, as Direct3D 9's pass draws nothing on a run with no screen. The other calls are never reached; they do nothing, so a call
// made by mistake changes nothing either.

#include "shadow_marks.h"

bool ShadowMarks_CanRun()
{
	return false;
}

bool ShadowMarks_Begin()
{
	return false;
}

void ShadowMarks_Mark(const float *, int, const LightReachBox &)
{
}

void ShadowMarks_DarkenMarked(uint32_t, const LightReachBox &)
{
}

void ShadowMarks_DimWorld(uint32_t)
{
}

void ShadowMarks_End()
{
}

bool ShadowMarks_PicturesCanRun()
{
	return false;
}

float ShadowMarks_LightTotal(const float *, int, const LightReachBox *, const bool *)
{
	return 0.0f;
}

void ShadowMarks_AddLight(const float *, const LightReachBox &)
{
}

bool ShadowMarks_MaskBegin()
{
	return false;
}

void ShadowMarks_MaskDrawInto(bool)
{
}

void ShadowMarks_MaskAddShare(const float *, float, const LightReachBox &)
{
}

void ShadowMarks_MaskPaintFlare(bool, float, const LightReachBox &)
{
}

void ShadowMarks_MaskApply(bool, float)
{
}
