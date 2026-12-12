// A level's scale, and every value it multiplies held to the bound that value has at a scale of 1. Written 2026-11-14 by Melanikus for
// the AvP port (R-RIF-2). Changed 2026-12-12: the scale itself is held from 1/16 to 16 as it's read (environment_chunk.cpp), and the
// words of R-RIF-2 are told apart from how they're applied here.
//
// WHY. A level can give a scale (ENVSDSCL, environment_chunk.cpp) that the game multiplies every place, size and distance in it by, as it
// sets the level up, turning each answer back into a whole number. The game's own levels use 0.8, 0.9 or none (1); community maps use 0.45
// to 10. A whole number can't hold every place times 10, and turning a number it can't hold into one isn't defined. So until 2026-11-14
// the scale had to be from 0.5 to 1. R-RIF-2 (RULINGS.md, 2026-11-14) says: "We'll default the bad values to their most likely
// meaning (max/min) and load the map". How it's applied here is ours: every value the scale multiplies is held, after the multiply, to
// the bound it has at a scale of 1 (the bounds trace's reading of every use, 2026-11-14), and since 2026-12-12 the scale itself is held
// from 1/16 to 16 as it's read (LevelScaleLeast and LevelScaleMost, environment_chunk.hpp). Nothing at run time is then ever larger
// than a level at a scale of 1 allows, so the rest of the game needs no new limits.
//
// HOW. Each product is worked out as a double, which holds it closely enough, and is put within its bound before it becomes a whole
// number, so the conversion is always defined. A product so large that a double calls it endless is told by its bits (real_numbers.h),
// as the game's fast arithmetic isn't promised to compare it properly. Each value held is written to the log (ReportFixedValue,
// chunk.hpp); its place in the file isn't known here, as the level is being set up, not read.
#ifndef LEVEL_SCALE_H
#define LEVEL_SCALE_H

#include "chunk.hpp"

// The bounds, at a scale of 1
enum
{
	kScaledPlaceMost = 1 << 24,   // a place: an object's, a strategy's, a sound's, an AI module's, a fragment's, a frame's move, a box's
	                              // corner, a shape's radius and size (CheckPlace's own bound, chunk.hpp)
	kScaledSpanMost = 1 << 25,    // a shape's point with its object's place, a module's or an animation's box, a distance between two
	                              // places, a level's light (chunk_light.cpp)
	kScaledSoundRangeMost = 1 << 24,   // a sound's inner and outer ranges: FarthestPlace, as FixSoundRange holds them as they're read
	                                   // (chunk.hpp; R-RIF-2 item 8 as narrowed 2026-12-12)
	kScaledRangeMost = 1 << 28    // a light's range
};

// A product, put within most either way, with the log saying so if it moved
inline double ScaledHeld(double product, double most, const char * what)
{
	double kept = product;

	if (IsNaNOrEndless(product))
	{
		// The scale is a real number above 0 and the value a whole number, so this is only ever endless, never NaN: its sign says which end
		unsigned long long bits;
		memcpy(&bits, &product, sizeof(bits));
		kept = (bits >> 63) ? -most : most;
	}
	else if (product > most)
	{
		kept = most;
	}
	else if (product < -most)
	{
		kept = -most;
	}

	if (kept != product || IsNaNOrEndless(product))
	{
		ReportFixedValue(what, 0, product, kept);
	}

	return kept;
}

// A whole number times the scale, held within most either way, as a whole number
inline int ScaledWithin(double value, double scale, int most, const char * what)
{
	return (int)ScaledHeld(value * scale, (double)most, what);
}

// A light's range times the scale, held from 0 to kScaledRangeMost
inline unsigned long ScaledRangeWithin(double range, double scale, const char * what)
{
	double const kept = ScaledHeld(range * scale, (double)kScaledRangeMost, what);
	return kept < 0.0 ? 0ul : (unsigned long)kept;
}

// A sound's range times the scale, held from 0 to kScaledSoundRangeMost (added 2026-12-12: a sound's range at a scale of 1 is held to
// FarthestPlace as it's read, so it's held to the same after the multiply)
inline unsigned long ScaledSoundRangeWithin(double range, double scale, const char * what)
{
	double const kept = ScaledHeld(range * scale, (double)kScaledSoundRangeMost, what);
	return kept < 0.0 ? 0ul : (unsigned long)kept;
}

// A place or a box's corner (any of the chunk library's vectors) times the scale, each of x, y and z held within most either way
template <class Vector>
inline Vector ScaledVectorWithin(Vector const & vector, double scale, int most, const char * what)
{
	Vector held = vector;
	held.x = (decltype(held.x))ScaledHeld(vector.x * scale, (double)most, what);
	held.y = (decltype(held.y))ScaledHeld(vector.y * scale, (double)most, what);
	held.z = (decltype(held.z))ScaledHeld(vector.z * scale, (double)most, what);
	return held;
}

#endif
