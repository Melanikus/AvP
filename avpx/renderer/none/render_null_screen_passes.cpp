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

// nor a frame to copy, a black hole's gas to make, or a picture to read another way (added 2026-12-15 for the AvP port)
void *RenderSeam_FrameCopy(unsigned int, unsigned int)
{
	return 0;
}

void *RenderSeam_HoleGasPicture()
{
	return 0;
}

void RenderSeam_ForgetThePassPictures()
{
}

bool RenderSeam_BodyPictureBegin(unsigned int, unsigned int)
{
	return false;
}

void *RenderSeam_BodyPictureEnd()
{
	return 0;
}

// nor the level editor's sky (added 2026-12-19 for the AvP port)
void *RenderSeam_EditorDrawnPictures(unsigned int, unsigned int, void **distance)
{
	if (distance)
	{
		*distance = 0;
	}

	return 0;
}

void RenderSeam_ScreenPictureAs(uint32_t, void *, bool, bool, bool)
{
}

void RenderSeam_ScreenGamePicture(uint32_t, texID_t, bool, bool, bool)
{
}

void RenderSeam_ScreenGamePictureWithCopies(uint32_t, texID_t)
{
}

void RenderSeam_ScreenHides()
{
}

void RenderSeam_ScreenAddsColourOnly()
{
}
