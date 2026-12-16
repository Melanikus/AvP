// render_null_sun_pictures.cpp: the sun's two pictures for the renderer that draws nothing (avp_headless). Written 2026-12-15 for the AvP port.
// sun_pictures.h says what the pictures are. This renderer draws nothing, so it never has them: sun_light.cpp then has no picture for the
// frame and draws no sun's pass, as a Windows run with -renderheadless draws none.

#include "sun_pictures.h"

bool SunPictures_Make(int, int)
{
	return false;
}

bool SunPictures_MakeSecond()
{
	return false;
}

bool SunPictures_Draw(int, const float *, const SunCasterRun *, int)
{
	return false;
}

IDirect3DTexture9 *SunPictures_Picture(int)
{
	return 0;
}

void *SunPictures_ForThePasses(int)
{
	return 0;
}

void SunPictures_Release()
{
}
