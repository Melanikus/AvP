// A planet's or a moon's picture, for the star system. Written 2026-12-08 for the AvP port.
//
// HOW IT'S USED: the code that draws the star system's bodies asks For, with a body's picture name as the body's record holds it. The first
// time a name is asked in a level, its file is read, checked all the way through (planet_picture_file.h) before the graphics card is asked for
// anything, and made into a texture. After that, the same answer comes back at once, without reading anything. MISSING_TEXTURE means there's
// no picture to draw with, and the body is drawn in its one colour, as a body with no picture is.
//
// THE LEVEL'S ALLOWANCE: at most 16 names are looked for in a level, as many as a star system can have bodies, and a file is never longer than
// 2,796,368 bytes (2048 x 1024 with its copies), which is checked before a byte of it is read. So whatever a level's record says, it can't
// make the game read more than about 45 MB of planet pictures. It's separate from the relief maps' allowance (texture_relief.cpp), so neither can spend the other's.
//
// THE LOG: a picture that can't be used is said once, with why, because a name is looked for only once a level. The allowance running out is
// said once too.
//
// AT A LEVEL'S END, ReleaseAll lets every picture go and starts the allowance again (release_rif_bitmaps, with the level's other pictures).

#ifndef PLANET_PICTURE_H
#define PLANET_PICTURE_H

#include <stdint.h>

#include <string>
#include <vector>

#include "TextureManager.h"

uint32_t const kPlanetPicturesMostTries = 16;

class PlanetPictures
{
	public:
		// The picture for a body's picture name, StarSystem::kPictureNameBytes bytes as its record holds them, or MISSING_TEXTURE
		texID_t For(unsigned char const *nameField);

		void ReleaseAll();

	private:
		texID_t Read(std::string const &fileName);

		struct Tried
		{
			std::string nameField;    // all its bytes, so even a name that isn't good is looked for only once
			texID_t picture;
		};

		std::vector<Tried> tried;     // each name looked for this level, and what came of it
		bool stoppedWasLogged = false;
};

extern PlanetPictures planetPictures;

#endif
