// How squarely a corner of the gun or the hands faces the sun (THE SUN ON THE GUN, d3d_render.cpp; kshape.cpp GunSunFacing). Written
// 2026-12-08 for the AvP port, out of kshape.cpp, so a test can reach it (tests/gun_sun_test.cpp).
//
// The number rides in the corner's specular colour's alpha (kshape.h SunFacing), and lightGunSun.psh lights the gun by it: 0 for a corner
// edge on to the sun or facing away from it, 255 for one square on to it.

#ifndef GUN_SUN_H
#define GUN_SUN_H

#include <stdint.h>

// The game's own fixed-point product (mathline.cpp MUL_FIXED), a times b over 65536, but NOT cut to 32 bits: kept whole, in 64. For a
// normal and a way near one long it is exactly MUL_FIXED, so the same bytes as when this was written in kshape.cpp with MUL_FIXED itself.
// For any numbers at all it is the true product: at most 2 to the 46th, so three of them add up in 64 bits without wrapping round
inline int64_t GunSun_Times(int a, int b)
{
	return ((int64_t)a * b) >> 16;
}

// The corner's normal and the way to the sun, each 65536 long (ONE_FIXED), in the same space. A normal a little over one long can't go
// past 255. The normal is the shape's own, read from the HUD's model file, so a changed file can make it any numbers (Tao 3): the three
// parts are added in 64 bits, so the byte always says which side of the sun the corner truly faces
inline unsigned char GunSun_Facing(int normalX, int normalY, int normalZ, int wayX, int wayY, int wayZ)
{
	int64_t const facing = GunSun_Times(normalX, wayX) + GunSun_Times(normalY, wayY) + GunSun_Times(normalZ, wayZ);

	if (facing <= 0)
	{
		return 0;
	}

	return (facing >= 65536) ? 255 : (unsigned char)((facing * 255) / 65536);
}

#endif
