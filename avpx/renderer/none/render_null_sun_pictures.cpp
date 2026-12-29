// render_null_sun_pictures.cpp: the sun's two pictures for the renderer that draws nothing (avp_headless). Written 2026-12-15 for the AvP port.
// sun_pictures.h says what the pictures are. This renderer draws nothing, so it never has them: sun_light.cpp then has no picture for the
// frame and draws no sun's pass, as a Windows run with -renderheadless draws none. Without it the headless game would not link: the sun's code names
// these calls. READ FIRST: sun_pictures.h. Nothing from outside enters here.

#include "sun_pictures.h"

// SunPictures_Make: makes the sun's shadow picture and sky picture. Here: says no (false).
bool SunPictures_Make(int, int)
{
	return false;
}

// SunPictures_MakeSecond: makes the second sun's shadow picture. Here: says no (false).
bool SunPictures_MakeSecond()
{
	return false;
}

// SunPictures_Draw: draws the sun's casters into a picture. Here: says no (false).
bool SunPictures_Draw(int, const float *, const SunCasterRun *, int)
{
	return false;
}

// SunPictures_Picture: gives a sun picture. Here: gives nothing (0).
IDirect3DTexture9 *SunPictures_Picture(int)
{
	return 0;
}

// SunPictures_ForThePasses: gives the same picture as the whole-screen passes read it. Here: gives nothing (0).
void *SunPictures_ForThePasses(int)
{
	return 0;
}

// SunPictures_Release: gives every sun picture back. Here: does nothing.
void SunPictures_Release()
{
}
