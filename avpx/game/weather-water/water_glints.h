// water_glints.h: THE LIGHTS THAT GLINT ON THE CARD'S WATER. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// Asked about in these words, relayed: "Why don't I see like the flare reflection then?". The card's water mirrors the frame as it stood just before the water was
// drawn (floodSnowSnow.psh). A flare's own glow and smoke are drawn after the world, so they are not in that picture: the walls it lights are mirrored, the
// flare is not. And a light off the screen is in no picture at all. So the game sends the lights themselves up each frame, a few of them, and the water's shader
// makes each one's glint where the rippled surface mirrors it to the eye: one bright point on still water, a broken streak on running water, in the light's own
// colour. Nothing is read back; the processor never learns where the water is.
//
// WHICH LIGHTS: the flares first of all (what a player sees burning), at most kAvPxWaterMostGlints, the nearest the eye when there are more. This file is the
// choosing, pure, so tests/water_glints_test.cpp tries it; avpx_weather_buildup.cpp puts the game's flares forward, flood_snow_draw.cpp sends what was chosen.
// THE NUMBERS ARE THE GAME'S, AND HELD (Tao 3): a light whose place, strength or colour is no number, or with no strength, is passed over; at most
// kAvPxWaterGlintsLookedAt are looked at; every colour and strength is held to 0..1.

#ifndef WATER_GLINTS_H
#define WATER_GLINTS_H

#include <math.h>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)

int const kAvPxWaterMostGlints = 4;          // the lights sent to the water's shader in one frame (its registers c17 to c24)
int const kAvPxWaterGlintsLookedAt = 64;     // the most lights looked at for choosing; past it they are not looked at
float const kAvPxWaterGlintReach = 30000.0f; // mm (ours): how far from a light its glint is still seen on the water, fading out to there

// A light put forward by the game: where it is (world mm, y grows down), how strong (0 to 1) and its colour (0 to 1 each)
struct AvPxWaterGlintLight
{
	double x, y, z, strength, r, g, b;
};

// A chosen light as the water's shader takes it: its place and reach, and its colour times its strength
struct AvPxWaterGlint
{
	float x, y, z, reach;
	float r, g, b;
};

inline bool AvPxWaterGlints_IsANumber(double v)
{
	return !IsNaN(v) && v > -1.0e12 && v < 1.0e12;
}

inline double AvPxWaterGlints_Held(double v)
{
	return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

// The lights the water glints with this frame: the nearest the eye, at most kAvPxWaterMostGlints, the nearest first. Gives back how many
inline int AvPxWaterGlints_Choose(const AvPxWaterGlintLight *lights, int count, double eyeX, double eyeY, double eyeZ, AvPxWaterGlint out[kAvPxWaterMostGlints])
{
	int chosen = 0;
	double howFar[kAvPxWaterMostGlints];   // (never "far" or "near": Windows' own headers define both away to nothing, and this file is read after them)

	if (!lights || !out || !AvPxWaterGlints_IsANumber(eyeX) || !AvPxWaterGlints_IsANumber(eyeY) || !AvPxWaterGlints_IsANumber(eyeZ))
	{
		return 0;
	}

	for (int i = 0; i < count && i < kAvPxWaterGlintsLookedAt; i++)
	{
		AvPxWaterGlintLight const &l = lights[i];

		if (!AvPxWaterGlints_IsANumber(l.x) || !AvPxWaterGlints_IsANumber(l.y) || !AvPxWaterGlints_IsANumber(l.z) || !AvPxWaterGlints_IsANumber(l.strength)
		    || !AvPxWaterGlints_IsANumber(l.r) || !AvPxWaterGlints_IsANumber(l.g) || !AvPxWaterGlints_IsANumber(l.b) || IsNaN(l.strength) || !(l.strength > 0.0))
		{
			continue;
		}

		double const dx = l.x - eyeX, dy = l.y - eyeY, dz = l.z - eyeZ;
		double const distance = sqrt(dx * dx + dy * dy + dz * dz);
		int place = chosen;

		// where it goes among the chosen, the nearest first; one further than all of a full list is left out
		while (place > 0 && distance < howFar[place - 1])
		{
			place--;
		}

		if (place >= kAvPxWaterMostGlints)
		{
			continue;
		}

		int const last = chosen < kAvPxWaterMostGlints ? chosen : kAvPxWaterMostGlints - 1;

		for (int k = last; k > place; k--)
		{
			out[k] = out[k - 1];
			howFar[k] = howFar[k - 1];
		}

		double const strength = AvPxWaterGlints_Held(l.strength);

		out[place].x = (float)l.x;
		out[place].y = (float)l.y;
		out[place].z = (float)l.z;
		out[place].reach = kAvPxWaterGlintReach;
		out[place].r = (float)(AvPxWaterGlints_Held(l.r) * strength);
		out[place].g = (float)(AvPxWaterGlints_Held(l.g) * strength);
		out[place].b = (float)(AvPxWaterGlints_Held(l.b) * strength);
		howFar[place] = distance;
		chosen = chosen < kAvPxWaterMostGlints ? chosen + 1 : chosen;
	}

	return chosen;
}

#endif
