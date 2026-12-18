// star_globe_data_test.cpp: tries the numbers the star globe is drawn from (avpx/game/weather-water/star_globe_data.h), which Direct3D 9 and OpenGL draw the same globe from, and the bounds of the volume
// the card layer makes of its noise (avpx/renderer/opengl/render_gl_volume.h). Written 2026-12-15 for the AvP port.
//
// The noise is made from a fixed seed and the texels' own places: the same bytes every time, exactly kNoiseBytes of them, the first ones as an independent copy of the mix of bits says.
// The kinds' colours are the game's table's, in range. Where in the noise a system's clouds are comes from the system's number's bits, each part under the noise's size. The globe's
// faces are all at the radius the projection allows, the same count every time, with the numbers the pixel shader is given. And what can't make a globe (Tao 3) is refused whole: a view that
// squashes a way to nothing, a view that is not a number, a projection with no nearest and farthest, no height for the viewport, no place to write. The volume's bounds: only the size we
// make (a multiple of four from 4 to 64 each way) with exactly that cubed in bytes.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <limits>
#include <vector>

#include "render_gl_volume.h"
#include "star_globe_data.h"

static int checks = 0, failed = 0;

static void Check(bool good, const char *what)
{
	checks++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what);

	if (!good)
	{
		failed++;
	}
}

// an independent copy of the mix of bits the noise is made with (the "lowbias32" mix, with the fixed seed), so the test does not only ask the code what the code says
static uint8_t Expected(uint32_t index)
{
	uint32_t x = index ^ 0x5A17C10Du;

	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	x ^= x >> 16;
	return (uint8_t)(x >> 24);
}

// a view that turns nothing and moves nothing: the way of the world's z is the view's z (the game's twelve numbers: three rows of a turn and a move)
static const float kIdentityView[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 };

// a projection: near 1, far 100000 (its _33 is far / (far - near) and its _43 is -near * far / (far - near)), about 90 degrees across and up
static const float kP11 = 1.0f, kP22 = 1.33f;
static const float kP33 = 100000.0f / 99999.0f, kP43 = -100000.0f / 99999.0f;

static void TestTheNoise()
{
	printf("The noise:\n");

	std::vector<uint8_t> bytes(StarGlobeData::kNoiseBytes + 8, 0xEE);

	StarGlobeData::NoiseBytes(bytes.data());

	Check(StarGlobeData::kNoiseBytes == 32 * 32 * 32, "it is 32 each way, 32768 bytes");

	bool same = true;
	long sum = 0;
	bool allEqual = true;

	for (size_t i = 0; i < StarGlobeData::kNoiseBytes; i++)
	{
		same = same && bytes[i] == Expected((uint32_t)i);
		sum += bytes[i];
		allEqual = allEqual && bytes[i] == bytes[0];
	}

	Check(same, "every texel is the mix of bits of its own index, as an independent copy of the mix says");
	Check(!allEqual && sum / (long)StarGlobeData::kNoiseBytes > 100 && sum / (long)StarGlobeData::kNoiseBytes < 155, "and they are spread, not one number (the mean of 32768 of them is near the middle of 0 to 255)");

	bool guarded = true;

	for (size_t i = StarGlobeData::kNoiseBytes; i < bytes.size(); i++)
	{
		guarded = guarded && bytes[i] == 0xEE;
	}

	Check(guarded, "and not one byte is written past the cube");

	std::vector<uint8_t> again(StarGlobeData::kNoiseBytes);

	StarGlobeData::NoiseBytes(again.data());
	Check(memcmp(again.data(), bytes.data(), StarGlobeData::kNoiseBytes) == 0, "made again, the same bytes");

	// the texel at (x, y, z) is at (z * 32 + y) * 32 + x
	Check(bytes[(3 * 32 + 2) * 32 + 1] == Expected(((3 * 32) + 2) * 32 + 1), "the texel at x 1, y 2, z 3 is the one at index 3266");
}

static void TestTheKinds()
{
	printf("The kinds' colours:\n");

	uint8_t colours[StarGlobeData::kKindsAcross][3];

	for (int i = 0; i < StarGlobeData::kKindsAcross; i++)
	{
		colours[i][0] = colours[i][1] = colours[i][2] = 7;
	}

	StarGlobeData::KindsColours(colours);

	Check(StarGlobeData::kKindsAcross == 16, "there are 16 texels");

	bool changed = true, notBlack = true;

	for (int i = 0; i < StarGlobeData::kKindsAcross; i++)
	{
		changed = changed && !(colours[i][0] == 7 && colours[i][1] == 7 && colours[i][2] == 7);
		notBlack = notBlack && (colours[i][0] + colours[i][1] + colours[i][2]) > 0;
	}

	Check(changed && notBlack, "each is filled in, and none is black");
	Check(colours[0][2] > colours[0][0], "the first kind, the hottest, is blue (more blue than red)");
	Check(colours[1][0] == colours[2][0] && colours[2][0] == colours[3][0] && colours[1][2] == colours[3][2], "a kind is in as many texels as how often it comes: the three of the next are one colour");
}

static void TestTheClouds()
{
	printf("Where the clouds are:\n");

	float where[3] = { -1, -1, -1 };

	StarGlobeData::CloudsAt(0, where);
	Check(where[0] == 0.0f && where[1] == 0.0f && where[2] == 0.0f, "a system of number 0 has its clouds at the noise's start");

	StarGlobeData::CloudsAt(0xFFFFFFFFu, where);
	Check(where[0] < 32.0f && where[1] < 32.0f && where[2] < 32.0f && where[0] > 31.0f, "the greatest number's are under the noise's size, and near its end");

	bool inRange = true;

	for (unsigned int seed = 0; seed < 5000; seed += 7)
	{
		StarGlobeData::CloudsAt(seed * 2654435761u, where);
		inRange = inRange && where[0] >= 0.0f && where[0] < 32.0f && where[1] >= 0.0f && where[1] < 32.0f && where[2] >= 0.0f && where[2] < 32.0f;
	}

	Check(inRange, "and for 700 other numbers each part is from 0 to under 32");

	StarGlobeData::CloudsAt(1u << 10, where);
	Check(where[0] == 0.0f && where[1] == 1.0f / 1024.0f * 32.0f && where[2] == 0.0f, "each part comes from ten bits of the number: bit 10 is the second part's lowest");
}

static void TestTheGlobe()
{
	printf("The globe:\n");

	StarGlobeData::Drawing made;
	bool const good = StarGlobeData::Make(0x1234u, kIdentityView, kP11, kP22, kP33, kP43, 480, &made);

	Check(good, "a plain view and projection make a globe");

	if (!good)
	{
		return;
	}

	// 24 bands of 48 faces, two triangles of three corners of three numbers each
	Check(made.corners.size() == (size_t)24 * 48 * 2 * 3 * 3, "its 2304 triangles are 20736 numbers");

	// the projection's nearest is -_43 / _33 and its farthest _43 / (1 - _33), in doubles from the floats it is given (a float _33 so near one has few digits: the farthest is not exactly 100000)
	double const nearest = -(double)kP43 / (double)kP33, farthest = (double)kP43 / (1.0 - (double)kP33);
	double const radius = sqrt(nearest * farthest);
	bool onTheBall = true, finite = true;

	for (size_t i = 0; i + 2 < made.corners.size(); i += 3)
	{
		double const x = made.corners[i], y = made.corners[i + 1], z = made.corners[i + 2];
		double const length = sqrt(x * x + y * y + z * z);

		finite = finite && isfinite(x) && isfinite(y) && isfinite(z);
		onTheBall = onTheBall && fabs(length - radius) < radius * 1e-5;
	}

	Check(finite, "every number is a number");
	Check(onTheBall, "every corner is at the radius between the projection's nearest and farthest (their geometric middle)");
	Check(made.globe[0] == (float)0x1234 / 65536.0f && made.globe[1] == 60.0f && made.globe[2] == 0.10f, "the pixel shader's first numbers: the system's number over 65536, 60 cells, a star in a tenth of them");
	Check(fabs(made.globe[3] - 2.0f / (kP22 * 480.0f)) < 1e-9f, "and a pixel's width on the sky is two over the projection's _22 times the viewport's height");
	Check(made.clouds[3] == 1.0f && made.clouds[0] >= 0.0f && made.clouds[0] < 32.0f, "the clouds' numbers: from the seed, and a brightness of 1");
	Check(made.toWorld[0][0] == 1.0f && made.toWorld[1][1] == -1.0f && made.toWorld[2][2] == 1.0f && made.toWorld[0][3] == 0.0f, "the view turned back into the world's ways: the identity's turn, with up turned over");
	Check(made.turn == 1 || made.turn == -1, "the first face wholly in front of the eye turns one way or the other on the screen");

	StarGlobeData::Drawing second;

	Check(StarGlobeData::Make(0x1234u, kIdentityView, kP11, kP22, kP33, kP43, 480, &second) && second.corners == made.corners && second.turn == made.turn, "made again, the same faces");

	// a bigger viewport makes the pixel narrower, the faces the same
	StarGlobeData::Drawing tall;

	Check(StarGlobeData::Make(0x1234u, kIdentityView, kP11, kP22, kP33, kP43, 1080, &tall) && tall.globe[3] < made.globe[3] && tall.corners == made.corners, "a taller viewport: a narrower pixel, the same faces");

	// a second Make into the same thing replaces, never adds to, what was there
	Check(StarGlobeData::Make(0x1234u, kIdentityView, kP11, kP22, kP33, kP43, 480, &made) && made.corners.size() == (size_t)24 * 48 * 2 * 3 * 3, "made into a drawing that already has faces: the same count, nothing added");
}

static void TestWhatCannotBeMade()
{
	printf("What can't make a globe (Tao 3):\n");

	StarGlobeData::Drawing made;
	float const nan = std::numeric_limits<float>::quiet_NaN();
	float const inf = std::numeric_limits<float>::infinity();
	float const squashed[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	float notANumber[12];

	memcpy(notANumber, kIdentityView, sizeof(notANumber));
	notANumber[5] = nan;

	Check(!StarGlobeData::Make(1, 0, kP11, kP22, kP33, kP43, 480, &made), "no view");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, kP22, kP33, kP43, 480, 0), "no place to write");
	Check(!StarGlobeData::Make(1, squashed, kP11, kP22, kP33, kP43, 480, &made), "a view that squashes every way to nothing");
	Check(!StarGlobeData::Make(1, notANumber, kP11, kP22, kP33, kP43, 480, &made), "a view with a number that is not a number");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, kP22, kP33, kP43, 0, &made), "a viewport with no height");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, 0.0f, kP33, kP43, 480, &made), "a projection whose _22 is 0");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, -1.0f, kP33, kP43, 480, &made), "or under 0");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, nan, kP33, kP43, 480, &made), "or not a number");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, kP22, 0.0f, kP43, 480, &made), "a projection with no nearest (its _33 is 0)");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, kP22, 0.5f, -1.0f, 480, &made), "a projection whose farthest is nearer than its nearest");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, kP22, inf, kP43, 480, &made), "a projection with an infinite _33");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, kP22, nan, kP43, 480, &made), "or one that is not a number");
	Check(!StarGlobeData::Make(1, kIdentityView, kP11, kP22, kP33, nan, 480, &made), "a projection with an _43 that is not a number");
}

static void TestTheVolumesBounds()
{
	printf("The volume the noise goes in (render_gl_volume.h):\n");

	Check(RenderGLCard::VolumeSizeIsRight(32, 32 * 32 * 32), "32 each way and 32768 bytes: the noise's own");
	Check(RenderGLCard::VolumeSizeIsRight(4, 64) && RenderGLCard::VolumeSizeIsRight(64, 64 * 64 * 64), "the least, 4, and the most, 64, are taken");
	Check(!RenderGLCard::VolumeSizeIsRight(32, 32 * 32 * 32 - 1) && !RenderGLCard::VolumeSizeIsRight(32, 32 * 32 * 32 + 1), "one byte fewer or one more is refused");
	Check(!RenderGLCard::VolumeSizeIsRight(32, 0) && !RenderGLCard::VolumeSizeIsRight(0, 0), "no bytes, and no size");
	Check(!RenderGLCard::VolumeSizeIsRight(2, 8) && !RenderGLCard::VolumeSizeIsRight(3, 27) && !RenderGLCard::VolumeSizeIsRight(1, 1), "a size under 4 is refused");
	Check(!RenderGLCard::VolumeSizeIsRight(68, 68 * 68 * 68) && !RenderGLCard::VolumeSizeIsRight(65, 65 * 65 * 65) && !RenderGLCard::VolumeSizeIsRight(1024, (size_t)1024 * 1024 * 1024), "a size over 64 is refused, a billion bytes among them");
	Check(!RenderGLCard::VolumeSizeIsRight(30, 30 * 30 * 30) && !RenderGLCard::VolumeSizeIsRight(5, 125), "a size that is not a multiple of four is refused");
	Check(!RenderGLCard::VolumeSizeIsRight(0xFFFFFFFFu, (size_t)-1) && !RenderGLCard::VolumeSizeIsRight(32, (size_t)-1), "the greatest numbers are refused, with no overflow into a right answer");
}

int main()
{
	TestTheNoise();
	TestTheKinds();
	TestTheClouds();
	TestTheGlobe();
	TestWhatCannotBeMade();
	TestTheVolumesBounds();

	printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
