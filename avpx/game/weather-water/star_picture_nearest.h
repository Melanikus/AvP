// star_picture_nearest.h: the picture a planet or a moon of no type wears: the picture of the type nearest to it, by its size and its colour.
//
// WHAT IT IS FOR. A level's planets and moons each have a picture name in their record (star_system.h, the body's picture field), and the editor puts one
// there when a type is picked. A body whose field is empty (every level made before the pictures, and any body whose type was never set) would be drawn in
// its one colour. So it wears the picture of the type it looks most like, picked again each time it is drawn, and its record is never changed for it: the
// level stays exactly as it was saved until a type is set by hand. This is also where a picture name read from a level is held to the names of the
// pictures the game ships (ONLY OUR OWN NAMES, below).
//
// ONE FUNCTION FOR BOTH: the game's sky (sun_light.cpp) and the editor's Sky Map (its balls and its ground inset) ask this same function, so a body wears
// the same picture in both.
//
// THE TYPES: the nine of the editor's Edit form that have a picture the game ships (graphics/AvPx/planets/<name>.dds), with the size and colour that form
// gives each type (star_edit.cpp's looks, the same numbers). Planets are matched only to planets' types, moons only to moons'. A NEW TYPE WITH A SHIPPED
// PICTURE IS ONE ROW HERE.
//
// ONLY OUR OWN NAMES (Tao 3): a level is a file anyone could have made, so a picture name read from one never becomes a path. It only
// SELECTS one of the names below, the pictures the game ships; the path is made from our own copy of that name (planet_picture_file.h
// PlanetPicture_FileName). A name that isn't one of them counts as no name at all: the body wears its nearest type's picture. A NEW SHIPPED
// PICTURE IS ONE LINE IN kShippedNames (and a row in the types below if an untyped body may be given it).
//
// HOW NEAR: for each type, how far its colour is (each of red, green and blue, as a share of 255, squared and added) plus how far its size
// is (the size over the type's, as a power of two, halved, then squared: 4 times as wide or a quarter as wide counts 1). The smallest wins;
// on a tie the first in the list. The halving and the sum are picked so that size tells a giant from a rocky world of the same colour and colour tells the
// rest apart. A body with no colour (black) still gets the nearest.

#ifndef STAR_PICTURE_NEAREST_H
#define STAR_PICTURE_NEAREST_H

#include <math.h>
#include <string.h>

#include "star_system.h"

// Everything about the picture a body wears is in this namespace: the names of the pictures the game ships, the types, and the two functions. No game state.
namespace StarPictureNearest
{
	// Every picture the game ships, graphics/AvPx/planets/<name>.dds, 512 x 256, one line each. The only names ever used as a picture's name.
	char const *const kShippedNames[] =
	{
		// the planets' types (the editor's kPlanetLooks)
		"p1",
		"p2",
		"p3",
		"p4",
		"p5",
		// the moons' types (kMoonLooks)
		"m1",
		"m2",
		"m3",
		"m4",
		// the kinds of several pictures each (the editor's Picture drop-down)
		"ice-volcanic-1",
		"ice-volcanic-2",
		"ice-volcanic-3",
		"ice-volcanic-4",
		"methane-oceans-1",
		"methane-oceans-2",
		"methane-oceans-3",
		"methane-oceans-4",
		"iron-moon-1",
		"iron-moon-2",
		"iron-moon-3",
		"iron-moon-4",
		"streaked-ice-1",
		"streaked-ice-2",
		"streaked-ice-3",
		"streaked-ice-4",
		"sulphur-venus-1",
		"sulphur-venus-2",
		"sulphur-venus-3",
		"sulphur-venus-4",
		"eyeball-world-1",
		"eyeball-world-2",
		"eyeball-world-3",
		"eyeball-world-4",
		"carbon-tar-1",
		"carbon-tar-2",
		"carbon-tar-3",
		"carbon-tar-4",
		"salt-flats-1",
		"salt-flats-2",
		"salt-flats-3",
		// the clouds an air wears
		"c1",
		"c4",
	};

	int const kShippedCount = (int)(sizeof(kShippedNames) / sizeof(kShippedNames[0]));

	// Our own copy of a record's picture name, when it is one of kShippedNames byte for byte (the name, then zeros to the field's end); 0 for
	// any other bytes. Only the returned words are ever used, never the record's
	inline char const *ShippedName(unsigned char const *field)
	{
		for (int i = 0; i < kShippedCount; i++)
		{
			size_t const length = strlen(kShippedNames[i]);
			bool same = length < (size_t)StarSystem::kPictureNameBytes && memcmp(field, kShippedNames[i], length) == 0;

			for (int at = (int)length; same && at < StarSystem::kPictureNameBytes; at++)
			{
				same = field[at] == 0;
			}

			if (same)
			{
				return kShippedNames[i];
			}
		}

		return 0;
	}

	// A type of planet or moon that has a shipped picture, and the size and colour the editor gives it.
	struct Type
	{
		char const *picture;   // its file's name, graphics/AvPx/planets/<picture>.dds, a good name (StarSystem::PictureNameIsGood)
		int sizeKm;            // as wide as this
		int red, green, blue;  // of this colour
	};

	// the editor's planet types (star_edit.cpp kPlanetLooks), in its order
	Type const kPlanetTypes[] =
	{
		{ "p1", 12742, 70, 110, 190 },    // ROCKY, AS THE EARTH
		{ "p2", 6779, 200, 110, 70 },     // DESERT, AS MARS
		{ "p3", 12742, 215, 228, 240 },   // ICE, AS A FROZEN EARTH
		{ "p4", 139820, 210, 170, 130 },  // GAS GIANT, AS JUPITER
		{ "p5", 49244, 90, 130, 230 },    // ICE GIANT, AS NEPTUNE
	};

	// the editor's moon types (star_edit.cpp kMoonLooks), in its order
	Type const kMoonTypes[] =
	{
		{ "m1", 3474, 170, 170, 170 },    // ROCKY GREY, AS OUR MOON
		{ "m2", 3122, 220, 210, 190 },    // ICE, AS EUROPA
		{ "m3", 3643, 230, 210, 100 },    // VOLCANIC, AS IO
		{ "m4", 5268, 150, 140, 130 },    // BIG AND ICY, AS GANYMEDE
	};

	int const kPlanetTypeCount = (int)(sizeof(kPlanetTypes) / sizeof(kPlanetTypes[0]));
	int const kMoonTypeCount = (int)(sizeof(kMoonTypes) / sizeof(kMoonTypes[0]));

	// How far a body is from a type (HOW NEAR, above). A size under 1 km counts as 1 km, so a record's 0 can't divide by nothing
	inline double FarFrom(StarSystem::Body const &body, Type const &type)
	{
		double const red = (body.red - type.red) / 255.0;
		double const green = (body.green - type.green) / 255.0;
		double const blue = (body.blue - type.blue) / 255.0;
		double const size = (body.sizeKm < 1) ? 1.0 : (double)body.sizeKm;
		double const sizeFar = log(size / (double)type.sizeKm) / log(2.0) / 2.0;

		return red * red + green * green + blue * blue + sizeFar * sizeFar;
	}

	// The picture name a body wears: its record's own when that is one of ours (ShippedName); else, for a planet or a moon, the nearest
	// type's; else (a star, a black hole, a pulsar) none. A name that isn't ours is never passed on, so the loader is only ever asked for ours.
	// The name is put in name, StarSystem::kPictureNameBytes bytes as a record holds them (all 0 for none), so the picture's loader takes it
	// as it takes a record's
	inline void PictureOf(StarSystem::Body const &body, unsigned char name[StarSystem::kPictureNameBytes])
	{
		memset(name, 0, StarSystem::kPictureNameBytes);

		if (body.kind != StarSystem::kPlanet && body.kind != StarSystem::kMoon)
		{
			return;
		}

		char const *const own = ShippedName(body.picture);

		if (own)
		{
			strncpy((char *)name, own, StarSystem::kPictureNameBytes - 1);
			return;
		}

		Type const *const types = (body.kind == StarSystem::kPlanet) ? kPlanetTypes : kMoonTypes;
		int const count = (body.kind == StarSystem::kPlanet) ? kPlanetTypeCount : kMoonTypeCount;
		int nearest = 0;
		double nearestFar = FarFrom(body, types[0]);

		for (int i = 1; i < count; i++)
		{
			double const howFar = FarFrom(body, types[i]);

			if (howFar < nearestFar)
			{
				nearest = i;
				nearestFar = howFar;
			}
		}

		// every name in the lists is under kPictureNameBytes letters, so the 0 after it is kept; each type's name is one of kShippedNames
		strncpy((char *)name, types[nearest].picture, StarSystem::kPictureNameBytes - 1);
	}
}

#endif
