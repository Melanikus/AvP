// The test for avpx/renderer/shared/gun_sun.h: how squarely a corner of the gun or the hands faces the sun, the number the sun on the gun is drawn with
// (kshape.cpp GunSunFacing, d3d_render.cpp THE SUN ON THE GUN). Written 2026-12-08 for the AvP port.
//
// WHAT IT TESTS
//
// A corner square on to the sun, edge on, facing away, at 60 degrees, and one whose normal is a little over one long; then that the sum
// gives exactly the bytes the game's own fixed-point product (mathline.cpp MUL_FIXED) gives, for many corners and ways, since it was moved
// out of kshape.cpp, where it was written with that product.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with avpx/engine/maths/mathline.cpp (tests/gun_sun_test.args). The program gives back a non-zero result if anything
// failed.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "gun_sun.h"

int MUL_FIXED(int a, int b);   // the game's own, avpx/engine/maths/mathline.cpp (win95/inline.h declares it the same way)

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

static int const kOne = 65536;   // ONE_FIXED: one unit long

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);

	printf("How squarely a corner faces the sun:\n");

	Check(GunSun_Facing(0, 0, kOne, 0, 0, kOne) == 255, "square on to the sun: 255");
	Check(GunSun_Facing(0, 0, kOne, 0, 0, -kOne) == 0, "facing straight away from it: 0");
	Check(GunSun_Facing(kOne, 0, 0, 0, kOne, 0) == 0, "edge on to it: 0");
	Check(GunSun_Facing(0, 0, kOne, 0, 56756, 32768) == 127, "60 degrees off it, the cosine a half: 127");
	Check(GunSun_Facing(0, 0, kOne + kOne / 100, 0, 0, kOne) == 255, "a normal a little over one long, square on: 255, never past it");
	// 40000, 30000 and 42400 make a little over one long, even as MUL_FIXED cuts each part down (24414 + 13732 + 27431 = 65577)
	Check(GunSun_Facing(-40000, 30000, 42400, -40000, 30000, 42400) == 255, "a slanting corner facing the way the sun is: 255");

	// HOSTILE NORMALS (Tao 3): a corner's normal is the shape's own, read from the HUD's model file, so a changed file can make it any
	// numbers at all. Whatever they are, the byte is 0 to 255 and says which side of the sun the corner truly faces: 255 for any facing
	// over one long, 0 for any facing the other way. Each part's product alone can be near 2 to the 31st; added in an int, two of them
	// would wrap round to below zero
	printf("Normals a changed model file could hold:\n");

	Check(GunSun_Facing(INT32_MAX, INT32_MAX, 0, kOne, kOne, 0) == 255, "the largest normal there is, facing the sun: 255, not a sum wrapped round");
	Check(GunSun_Facing(INT32_MIN, INT32_MIN, 0, kOne, kOne, 0) == 0, "the most negative, facing away: 0");

	int const extremes[4] = { INT32_MIN, -1, 1, INT32_MAX };
	int const ways[3] = { -kOne, 0, kOne };
	int wrong = 0, tried = 0;

	for (int a : extremes)
		for (int b : extremes)
			for (int c : extremes)
				for (int x : ways)
					for (int y : ways)
						for (int z : ways)
						{
							// the true facing, with no 32-bit number in the way
							double const truly = ((double)a * x + (double)b * y + (double)c * z) / 65536.0;
							unsigned char const wanted = (truly <= 0.0) ? 0 : (truly >= 65536.0) ? 255 : (unsigned char)((int)truly * 255 / 65536);
							wrong += (GunSun_Facing(a, b, c, x, y, z) != wanted) ? 1 : 0;
							tried++;
						}

	Check(wrong == 0, "every mix of the largest, the most negative, and 1 and -1, against ways along each axis: " + std::to_string(tried) + " tried, "
		+ std::to_string(wrong) + " not the true facing's byte");

	// THE GAME'S OWN SUMS: the facing was written in kshape.cpp with MUL_FIXED, and its bytes are what the 12-06 films measured
	uint32_t seed = 20261208;
	auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return (int)(seed >> 8) % 140001 - 70000; };
	int differ = 0;
	char firstDifference[160] = "";

	for (int i = 0; i < 200000; i++)
	{
		int const n[3] = { next(), next(), next() };
		int const w[3] = { next(), next(), next() };
		int const facing = MUL_FIXED(n[0], w[0]) + MUL_FIXED(n[1], w[1]) + MUL_FIXED(n[2], w[2]);
		unsigned char const game = (facing <= 0) ? 0 : (facing >= kOne) ? 255 : (unsigned char)((facing * 255) / kOne);
		unsigned char const here = GunSun_Facing(n[0], n[1], n[2], w[0], w[1], w[2]);

		if (game != here)
		{
			if (!differ)
			{
				snprintf(firstDifference, sizeof(firstDifference), " (first: %d %d %d by %d %d %d, the game's %u, here %u)", n[0], n[1], n[2], w[0], w[1], w[2], game, here);
			}

			differ++;
		}
	}

	Check(differ == 0, "200,000 corners and ways, each part up to 70,000 either way: the same byte as the game's own MUL_FIXED gives" + std::string(firstDifference));

	if (checksFailed)
	{
		printf("%d checks FAILED\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
