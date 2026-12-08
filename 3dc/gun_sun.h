// How squarely a corner of the gun or the hands faces the sun (THE SUN ON THE GUN, d3d_render.cpp; kshape.cpp GunSunFacing). Written
// 2026-12-08 for the AvP port, out of kshape.cpp, so a test can reach it (tests/gun_sun_test.cpp).
//
// The number rides in the corner's specular colour's alpha (kshape.h SunFacing), and lightGunSun.psh lights the gun by it: 0 for a corner
// edge on to the sun or facing away from it, 255 for one square on to it.

#ifndef GUN_SUN_H
#define GUN_SUN_H

#include <stdint.h>

// The game's own fixed-point product (mathline.cpp MUL_FIXED): a times b over 65536, kept to 32 bits. The same sum, so the same bytes as
// when this was written in kshape.cpp with MUL_FIXED itself
inline int GunSun_Times(int a, int b)
{
	return (int)(((int64_t)a * b) >> 16);
}

// The corner's normal and the way to the sun, each 65536 long (ONE_FIXED), in the same space. A normal a little over one long can't go
// past 255
inline unsigned char GunSun_Facing(int normalX, int normalY, int normalZ, int wayX, int wayY, int wayZ)
{
	int const facing = GunSun_Times(normalX, wayX) + GunSun_Times(normalY, wayY) + GunSun_Times(normalZ, wayZ);

	if (facing <= 0)
	{
		return 0;
	}

	return (facing >= 65536) ? 255 : (unsigned char)((facing * 255) / 65536);
}

#endif
