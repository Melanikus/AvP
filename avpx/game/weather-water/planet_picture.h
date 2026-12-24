// planet_picture.h: a planet's or a moon's picture, for the star system.
//
// WHAT IT IS FOR. The code that draws the star system's bodies asks For, with a body's picture name as the body's record holds it. The first time a
// name is asked in a level, its file is read, checked all the way through (planet_picture_file.h) before the graphics card is asked for anything, and
// made into a texture. After that, the same answer comes back at once, without reading anything. MISSING_TEXTURE means there is no picture to draw
// with, and the body is drawn in its one colour, as a body with no picture is.
//
// THE LEVEL'S ALLOWANCE: at most 16 names are looked for in a level, as many as a star system can have bodies, and a file is never longer than
// 2,796,368 bytes (2048 x 1024 with its copies), which is checked before a byte of it is read. So whatever a level's record says, it cannot make the
// game read more than about 45 MB of planet pictures. It is separate from the relief maps' allowance (texture_relief.cpp), so neither can spend the
// other's.
//
// THE LOG: a picture that cannot be used is said once, with why, because a name is looked for only once a level. The allowance running out is said
// once too.
//
// AT A LEVEL'S END, ReleaseAll lets every picture go and starts the allowance again (release_rif_bitmaps, with the level's other pictures).

#ifndef PLANET_PICTURE_H
#define PLANET_PICTURE_H

#include <stdint.h>

#include <string>
#include <vector>

#include "TextureManager.h"

// kPlanetPicturesMostTries: the most names looked for in one level (a count). Read by PlanetPictures::For.
uint32_t const kPlanetPicturesMostTries = 16;

// The planet pictures of the level that is loaded: the answers for the names asked so far, and the allowance. There is one object, planetPictures.
class PlanetPictures
{
	public:
		// The picture for a body's picture name, StarSystem::kPictureNameBytes bytes as its record holds them, or MISSING_TEXTURE
		texID_t For(unsigned char const *nameField);

		// At a level's end: lets every picture go and starts the allowance again.
		void ReleaseAll();

	private:
		// Reads, checks whole and makes the texture of one of the game's own picture files; MISSING_TEXTURE, with the reason said in the log, when it cannot.
		texID_t Read(std::string const &fileName);

		struct Tried
		{
			std::string nameField;    // all its bytes, so even a name that isn't good is looked for only once
			texID_t picture;
		};

		std::vector<Tried> tried;     // each name looked for this level, and what came of it
		// Whether the allowance running out has been said in the log this level (it is said once).
		bool stoppedWasLogged = false;
};

// The one object (defined in planet_picture.cpp).
extern PlanetPictures planetPictures;

// THE SECOND FOLDER: the editor's download carries its own copy of our pictures (the planets' and moons', and the sky's clouds) in graphics/AvPx below
// its own program, for a game folder that has none. A picture is read from the game's folder when it is there, as the game has always read it, and from
// the second folder only when it is not. Only the editor names a second folder: its own program's folder, as Windows gives it (GetModuleFileName), never
// one read from a file, a setting or a level. The game names none, so it reads its own folder alone. Takes the folder; names none when it is not a whole
// folder.
void AvPxPictures_SetSecondFolder(std::string const &folder);

// Where one of our picture files is read from. Only for our own fixed names (kSkyCloudsFile, and PlanetPicture_FileName's, made from the
// game's own list): any other name is given back as it is, and never looked for in the second folder.
struct AvPxPictureFile
{
	std::string path;          // the file to open: the name itself (the game's folder), or the second folder's copy, a whole path
	bool editorsOwn = false;   // true when it's the second folder's copy
	bool there = false;        // the file was there when it was looked for, so it's looked for once
};

AvPxPictureFile AvPxPictures_Where(std::string const &fileName);

// Said after a picture's name, in the log and on the editor's state line, when it's the second folder's copy
char const kAvPxPicturesEditorsOwn[] = " (the editor's own copy)";

#endif
