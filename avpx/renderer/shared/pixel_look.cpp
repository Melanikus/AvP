// How a lamp's light looks per pixel: see pixel_look.h. Written 2026-11-06 for the AvP port.
#include "pixel_look.h"

#include "shoulder_lamp.h"

// Each number as the game was built: the look the game has always had
static double const kAsBuilt[kPixelLookNumbers] = { kPixelGlowAsBuilt, kPixelCurveAsBuilt, kPixelLevelAsBuilt };
// The least each number may be set to
static double const kFewest[kPixelLookNumbers] = { kPixelGlowFewest, kPixelCurveFewest, kPixelLevelFewest };
// The most each number may be set to
static double const kMost[kPixelLookNumbers] = { kPixelGlowMost, kPixelCurveMost, kPixelLevelMost };

// Each number now: as built until someone types a word
static double now[kPixelLookNumbers] = { kPixelGlowAsBuilt, kPixelCurveAsBuilt, kPixelLevelAsBuilt };

// The number now of the look asked for
double PixelLook_Now(PixelLookNumber which)
{
	return now[which];
}

// Sets a number from words someone typed: false, and nothing changed, if they are not a plain number inside this one's limits
bool PixelLook_FromWords(PixelLookNumber which, const char *words, unsigned int length)
{
	double number = 0.0;

	if (!ReadPlainNumber(words, length, &number) || number < kFewest[which] || number > kMost[which])
	{
		return false;
	}

	now[which] = number;
	return true;
}

// Puts all three back as built; true when that changed any of them
bool PixelLook_PutBack()
{
	bool wasChanged = false;

	for (int i = 0; i < kPixelLookNumbers; i++)
	{
		wasChanged = wasChanged || now[i] != kAsBuilt[i];
		now[i] = kAsBuilt[i];
	}

	return wasChanged;
}

// Gives the three numbers in order as floats, and 0 as the spare, for the shader
void PixelLook_Numbers(float *four)
{
	for (int i = 0; i < kPixelLookNumbers; i++)
	{
		four[i] = (float)now[i];
	}

	four[3] = 0.0f;
}
