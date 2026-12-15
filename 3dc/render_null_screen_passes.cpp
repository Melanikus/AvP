// render_null_screen_passes.cpp: the whole-screen passes in the game with no screen (avp_headless), which draws nothing. Written 2026-12-15 for
// the AvP port. render_screen_passes.h says what each call is; avp_gl answers them with OpenGL (render_gl_screen_passes.cpp).

#include "render_screen_passes.h"

// The renderer that draws nothing (render_seam.cpp)
RenderBackend &RenderSeam_ScreenPasses()
{
	return RenderSeam_Nothing();
}

// There are no pictures with no screen
void *RenderSeam_TargetPicture(int, int)
{
	return 0;
}

void *RenderSeam_Target(int)
{
	return 0;
}

// There is no card to keep, so no pass is drawn
bool RenderSeam_KeepTheCard()
{
	return false;
}

void RenderSeam_PutBackTheCard()
{
}

// and no picture to add the lights up in
int RenderSeam_LightTotal(int, int)
{
	return 0;
}

void RenderSeam_ForgetTheLightTotal()
{
}
