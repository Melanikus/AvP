// snow_passes.h: the snow's passes, each one that can be left out for a look.
//
// WHAT IT IS FOR. Every pass that draws the snow or the flood each frame is named here: the ground (the cut's mesh with the cut, else each map's own
// ground), the walls (the side snow), the flood (the water, drawn on each map's own ground), the strips (the bridge strips), the balls and the drips. Each
// one says in the log, the first frame it draws, how many triangles it drew and what it reads (flood_snow_draw.cpp, d3d_render.cpp).
// -dev -rendersnowoff=<names> leaves out the passes named, by commas (-rendersnowoff=walls,flood), so a run can turn them off one at a time and see which one
// makes a pattern (winmain.cpp reads it with AvPxSnowPasses_Read). Nothing else changes.

#ifndef SNOW_PASSES_H
#define SNOW_PASSES_H

#include <string.h>
#include <string>

// The passes of the snow, each one drawing step that can be left out; kSnowPassCount is how many there are (and the size of the pass names' list).
enum AvPxSnowPass
{
	kSnowPassGround = 0,
	kSnowPassWalls,
	kSnowPassFlood,
	kSnowPassStrips,
	kSnowPassBalls,
	kSnowPassDrips,
	kSnowPassCount
};

// The pass's name as the launch word and the log say it, or "?" for a number that is no pass.
inline const char *AvPxSnowPassName(int pass)
{
	static const char *const names[kSnowPassCount] = { "ground", "walls", "flood", "strips", "balls", "drips" };
	return (pass >= 0 && pass < kSnowPassCount) ? names[pass] : "?";
}

// the passes left out: one bit a pass (1 << AvPxSnowPass)
inline unsigned &AvPxSnowPassesOff()
{
	static unsigned off = 0;
	return off;
}

// Whether a pass is drawn: true unless its bit is set in the passes left out; false for a number that is no pass.
inline bool AvPxSnowPassOn(int pass)
{
	return pass >= 0 && pass < kSnowPassCount && (AvPxSnowPassesOff() & (1u << pass)) == 0;
}

// -rendersnowoff='s value read: names by commas, up to the first space or the end, at most 128 characters (a launch word is outside input, Tao 3). The
// passes named, as bits; each word that names none is put in `unknown` (by commas), for the log
inline unsigned AvPxSnowPasses_Read(const char *value, std::string *unknown)
{
	unsigned bits = 0;
	size_t start = 0;

	for (size_t at = 0; value && at <= 128; at++)
	{
		char const c = value[at];
		bool const ends = c == '\0' || c == ' ' || c == '\t' || at == 128;

		if (ends || c == ',')
		{
			size_t const length = at - start;
			bool named = false;

			for (int pass = 0; pass < kSnowPassCount && length > 0; pass++)
			{
				if (strlen(AvPxSnowPassName(pass)) == length && strncmp(value + start, AvPxSnowPassName(pass), length) == 0)
				{
					bits |= 1u << pass;
					named = true;
				}
			}

			if (!named && length > 0 && unknown)
			{
				*unknown += (unknown->empty() ? "" : ",") + std::string(value + start, length < 32 ? length : 32);
			}

			start = at + 1;
		}

		if (ends)
		{
			break;
		}
	}

	return bits;
}

#endif
