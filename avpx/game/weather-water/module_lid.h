// module_lid.h: A MODULE'S LID, and which modules can have one. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// A level's maker ticks the modules where it rains (the level's own AVPXRAIN records). Some close such a module with small faces looking down at its box top,
// only to give a flat module its height (said in these words, relayed: "the "module height" little triangles", "they set the "height" of an otherwise flat
// module", "Rain should ignore backfacing polygons on the roof"). The rain is born at that box top, so a face ON it cannot be a roof over the module: it is
// the box's LID, and the line from the sky goes on down past it (the build-up's ground, and the cut that draws it).
//
// WHICH MODULES. Only one the level's own record makes rain. Weather can also be put on EVERY module of a level (a launch word, or the level's weather record),
// and then a closed room is a weathered module too, whose CEILING lies on its own box top. Read as a lid, every such ceiling let the rain in: on a level that is
// all rooms 432 ceilings were lids and 3781 of the map's cells were rained on through them (said of it in these words, relayed 2026-12-23: "seems our modules
// leak"). A module nobody ticked was never given a top to rain from, so a face on its box top covers what is under it, as any other face looking down.
// What this costs: on a level whose weather comes from the word alone, an open yard's height-setting faces cover again.
//
// Pure, and its numbers are a level's (Tao 3: hostile): a count that can't be real is held to what the list has; a place that is no number is on no top.

#ifndef MODULE_LID_H
#define MODULE_LID_H

#include <math.h>

double const kAvPxModuleLidWithin = 20.0;   // world units: how near a box's top a face's height must be to lie on it

// How many of the level's weathered modules, the first ones in its list, can have a lid: those the level's own records named (byRecord), never more than
// the list holds (count), never fewer than none
inline int AvPxModuleLid_Makers(int byRecord, int count)
{
	int const most = byRecord < count ? byRecord : count;

	return most > 0 ? most : 0;
}

// Whether a face looking down, at height y over the place (x, z), lies on the top of this box (a module's, in the world's numbers; y grows downwards, so the
// top is its smallest y)
inline bool AvPxModuleLid_OnTop(int xMin, int zMin, int xMax, int zMax, int top, double x, double z, double y)
{
	return x >= (double)xMin && x <= (double)xMax && z >= (double)zMin && z <= (double)zMax && fabs(y - (double)top) <= kAvPxModuleLidWithin;
}

// THE BACK OF A CEILING WHOSE WATER IS NOT DRAWN (2026-12-23; asked about in these words, relayed: "71 is an underground floating curtain filling water to the
// top"). A floor the sky's line found by meeting a one-sided roof from behind is the outside of a room. On a level whose own records name NO raining module the
// weather was put on every module by a word, the level is all indoors, and those backs are its shell's outside: the rain's water lies there and feeds the rooms
// through whatever way in it finds, and from inside it showed as sheets and curtains hanging in the dark beyond walls drawn from one side. There it is not drawn,
// the ground's water and the veils off its edges alike. On a level that HAS records of its own a roof met from behind is one its maker put under an open sky (a
// yard's shelter, drawn from below only): its water and its veils are seen from the yard and stay. The same fact the lid's rule stands on (above), so the two
// cannot drift: no record of the level's own = no lids, and the shell's outside is not shown.
// KNOWN LIMIT: a level with a few records of its own AND many closed rooms shows its shell's backs again where the word put weather on those rooms.
inline bool AvPxModuleLid_BackIsHidden(bool metFromBehind, int byRecord)
{
	return metFromBehind && byRecord <= 0;
}

#endif
