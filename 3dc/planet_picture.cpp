// A planet's or a moon's picture, for the star system. Written 2026-12-08 for the AvP port. planet_picture.h says how it's used.
//
// STUBS, so the test's rows fail first: the reading comes in the next commit.

#include "planet_picture.h"

PlanetPictures planetPictures;

texID_t PlanetPictures::For(unsigned char const *nameField)
{
	(void)nameField;
	return MISSING_TEXTURE;
}

void PlanetPictures::ReleaseAll()
{
}

texID_t PlanetPictures::Read(std::string const &fileName)
{
	(void)fileName;
	return MISSING_TEXTURE;
}
