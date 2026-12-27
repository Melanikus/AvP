// render_null_screen_passes.cpp: the whole-screen passes in the game with no screen (avp_headless), which draws nothing. Written 2026-12-15 for
// the AvP port. render_screen_passes.h says what each call is; avp_gl answers them with OpenGL (render_gl_screen_passes.cpp).
// Without it the headless game would have no screen-pass renderer to give the shared code. READ FIRST: render_screen_passes.h. Nothing from outside enters here.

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

// RenderSeam_Target: gives the target the whole-screen passes draw into (0 is the screen). Here: gives nothing (0).
void *RenderSeam_Target(int)
{
	return 0;
}

// There is no card to keep, so no pass is drawn
bool RenderSeam_KeepTheCard()
{
	return false;
}

// RenderSeam_PutBackTheCard: puts the card's settings back after a pass. Here: does nothing.
void RenderSeam_PutBackTheCard()
{
}

// and no picture to add the lights up in
int RenderSeam_LightTotal(int, int)
{
	return 0;
}

// RenderSeam_ForgetTheLightTotal: forgets the total light's target. Here: does nothing.
void RenderSeam_ForgetTheLightTotal()
{
}

// nor a frame to copy, a black hole's gas to make, or a picture to read another way (added 2026-12-15 for the AvP port)
void *RenderSeam_FrameCopy(unsigned int, unsigned int)
{
	return 0;
}

// RenderSeam_HoleGasPicture: gives the picture of a black hole's gas. Here: gives nothing (0).
void *RenderSeam_HoleGasPicture()
{
	return 0;
}

// RenderSeam_ForgetThePassPictures: forgets the pictures the passes made. Here: does nothing.
void RenderSeam_ForgetThePassPictures()
{
}

// RenderSeam_BodyPictureBegin: starts the pulsar's own picture. Here: says no (false).
bool RenderSeam_BodyPictureBegin(unsigned int, unsigned int)
{
	return false;
}

// RenderSeam_BodyPictureEnd: ends the pulsar's own picture and gives it. Here: gives nothing (0).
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

// RenderSeam_ScreenPictureAs: reads a screen picture another way (its own filtering and edges). Here: does nothing.
void RenderSeam_ScreenPictureAs(uint32_t, void *, bool, bool, bool)
{
}

// RenderSeam_ScreenGamePicture: sets one of the game's own pictures for the next rectangle. Here: does nothing.
void RenderSeam_ScreenGamePicture(uint32_t, texID_t, bool, bool, bool)
{
}

// RenderSeam_ScreenGamePictureWithCopies: sets one of the game's own pictures with its smaller copies. Here: does nothing.
void RenderSeam_ScreenGamePictureWithCopies(uint32_t, texID_t)
{
}

// RenderSeam_ScreenHides: makes the next rectangle hide what is behind it as far as its alpha says. Here: does nothing.
void RenderSeam_ScreenHides()
{
}

// RenderSeam_ScreenAddsColourOnly: makes the next rectangle add its colour only. Here: does nothing.
void RenderSeam_ScreenAddsColourOnly()
{
}
