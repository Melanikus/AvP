// planet_picture.cpp: a planet's or a moon's picture, for the star system (planet_picture.h says how it is used).
//
// WHAT IT IS FOR. A body's record names its picture by a short name. This file turns the name into one of the game's own files, reads and checks
// the file whole before the graphics card is asked for anything, and makes the texture, so that no level can make the game read anything else, or more
// than the allowance. READ FIRST: PlanetPictures::For, then PlanetPictures::Read.

#include <stdint.h>
#include <string.h>

#include <memory>
#include <new>
#include <string>

#include "planet_picture.h"
#include "planet_picture_file.h"
#include "star_system.h"
#include "FileStream.h"
#include "FastFile.h"
#include "logstring.h"

// The one object that holds every planet picture of the level that is loaded: asked by the sky's drawing and by the star system's set-up, emptied at a
// level's end (projload.cpp, release_rif_bitmaps).
PlanetPictures planetPictures;

// THE SECOND FOLDER (planet_picture.h): "" until the editor names its own program's folder
static std::string secondFolder;

// Keeps the folder the editor names as its own program's, or none: a picture can then be read from the editor's own copy when the game's folder has
// none. Takes the folder as Windows gave it; names none for anything that is not a whole folder (a drive letter, a colon, a slash and a path under 260
// characters ending in a slash, with no '?').
void AvPxPictures_SetSecondFolder(std::string const &folder)
{
	secondFolder.clear();

	// a whole folder, a drive's letter, a colon and a slash first, with its closing slash, as the editor's ProgramFolder gives it. A '?' is a
	// letter Windows couldn't give in this program's code page, so no file is there by that name: no second folder then
	bool const whole = folder.size() >= 4 && ((folder[0] >= 'A' && folder[0] <= 'Z') || (folder[0] >= 'a' && folder[0] <= 'z')) && folder[1] == ':'
		&& (folder[2] == '\\' || folder[2] == '/');

	if (!whole || folder.size() >= 260 || (folder.back() != '\\' && folder.back() != '/') || folder.find('?') != std::string::npos)
	{
		return;
	}

	secondFolder = folder;
}

// One of our own fixed names: graphics/AvPx/, then only plain letters, digits, '_', '-', '.' and '/', with no ".." and no empty part, and no
// part that starts or ends with a '.': Windows drops a '.' that ends a name or a folder's name, and reads a "." folder as none, so
// "graphics/AvPx/planets/p4.dds." would open p4.dds
static bool IsOurPictureName(std::string const &fileName)
{
	static char const kOurs[] = "graphics/AvPx/";

	if (fileName.size() <= sizeof(kOurs) - 1 || fileName.compare(0, sizeof(kOurs) - 1, kOurs) != 0 || fileName.find("..") != std::string::npos
		|| fileName.find("//") != std::string::npos || fileName.back() == '/' || fileName.back() == '.' || fileName.find("/.") != std::string::npos
		|| fileName.find("./") != std::string::npos)
	{
		return false;
	}

	for (char const one : fileName)
	{
		bool const plain = (one >= 'a' && one <= 'z') || (one >= 'A' && one <= 'Z') || (one >= '0' && one <= '9') || one == '_' || one == '-'
			|| one == '.' || one == '/';

		if (!plain)
		{
			return false;
		}
	}

	return true;
}

// Where one of our picture files is read from: the game's folder first (the name as given), else the second folder's copy when one is named and the
// name is one of ours (IsOurPictureName). Gives the path to open, whether it is the editor's copy and whether the file was there when asked.
AvPxPictureFile AvPxPictures_Where(std::string const &fileName)
{
	AvPxPictureFile where;
	where.path = fileName;

	// the game's folder first (the process is in it: a name with no folder is read from there), as the game reads it
	where.there = FF_FileIsThere(fileName);

	if (where.there || secondFolder.empty() || !IsOurPictureName(fileName))
	{
		return where;
	}

	std::string const own = secondFolder + fileName;

	if (DoesFileExist(own))
	{
		where.path = own;
		where.editorsOwn = true;
		where.there = true;
	}

	return where;
}

// The picture for a body's picture name (StarSystem::kPictureNameBytes bytes as its record holds them): MISSING_TEXTURE for no name, a name that is not
// one of the game's, a file that cannot be used, or when 16 names were already looked for this level; otherwise the texture, read on the first ask and the
// same answer after. A name is never written to the log.
texID_t PlanetPictures::For(unsigned char const *nameField)
{
	if (StarSystem::NoPicture(nameField))
	{
		return MISSING_TEXTURE;
	}

	std::string const name(reinterpret_cast<char const *>(nameField), StarSystem::kPictureNameBytes);

	for (Tried const &each : tried)
	{
		if (each.nameField == name)
		{
			return each.picture;
		}
	}

	if (tried.size() >= kPlanetPicturesMostTries)
	{
		if (!stoppedWasLogged)
		{
			stoppedWasLogged = true;
			LogString("planet pictures: no more are read in this level, because it has looked for " + std::to_string(kPlanetPicturesMostTries) + " of them");
		}

		return MISSING_TEXTURE;
	}

	Tried one;
	one.nameField = name;
	one.picture = MISSING_TEXTURE;

	std::string fileName;

	// The sky asks only with our own names (StarPictureNearest::PictureOf), so this is only reached by a caller that skipped it. The name is
	// never written into the log: it isn't words that can be trusted.
	if (!PlanetPicture_FileName(nameField, &fileName))
	{
		LogString("planet pictures: a body's picture isn't used, because its picture name isn't one of the planet pictures the game has");
	}
	else
	{
		one.picture = Read(fileName);
	}

	tried.push_back(one);
	return one.picture;
}

// At a level's end: lets every picture go and starts the allowance again.
void PlanetPictures::ReleaseAll()
{
	for (Tried const &each : tried)
	{
		if (each.picture != MISSING_TEXTURE)
		{
			Tex_Release(each.picture);
		}
	}

	tried.clear();
	stoppedWasLogged = false;
}

// The file, checked all the way through before the card is asked for anything, and made into a texture; or MISSING_TEXTURE, said in the log
texID_t PlanetPictures::Read(std::string const &fileName)
{
	// the game's folder's copy, or the editor's own when the game's folder has none (THE SECOND FOLDER, planet_picture.h). The words name the
	// picture by our own name, never by the whole path
	AvPxPictureFile const where = AvPxPictures_Where(fileName);
	std::string const said = fileName + (where.editorsOwn ? kAvPxPicturesEditorsOwn : "");
	std::string const notUsed = "planet pictures: " + said + " isn't used, because ";

	// asked first (by AvPxPictures_Where), because opening a file that isn't there writes an error of its own, which wouldn't say which body wanted it
	if (!where.there)
	{
		LogString(notUsed + "it isn't there");
		return MISSING_TEXTURE;
	}

	FileStream file;
	file.Open(where.path, FileStream::FileRead);

	if (!file.IsGood())
	{
		LogString(notUsed + "it couldn't be opened");
		return MISSING_TEXTURE;
	}

	uint64_t const fileBytes = file.GetFileSize();
	char const *problem = PlanetPicture_CheckSize(fileBytes);

	if (problem)
	{
		LogString(notUsed + problem);
		return MISSING_TEXTURE;
	}

	std::unique_ptr<uint8_t[]> const bytes(new(std::nothrow) uint8_t[(size_t)fileBytes + 1]);

	if (!bytes)
	{
		LogString(notUsed + "there isn't the memory to read it");
		return MISSING_TEXTURE;
	}

	if (fileBytes > 0 && file.ReadBytes(bytes.get(), (size_t)fileBytes) != fileBytes)
	{
		LogString(notUsed + "it couldn't be read");
		return MISSING_TEXTURE;
	}

	uint32_t width = 0, height = 0;
	problem = PlanetPicture_Check(bytes.get(), fileBytes, &width, &height);

	if (problem)
	{
		LogString(notUsed + problem);
		return MISSING_TEXTURE;
	}

	uint32_t const levels = PlanetPicture_Levels(width);
	texID_t const picture = Tex_CreateDxt5WithCopies(fileName, width, height, levels);

	if (picture == MISSING_TEXTURE)
	{
		LogString(notUsed + "the graphics card can't make a DXT5 texture " + std::to_string(width) + " x " + std::to_string(height) + " with smaller copies");
		return MISSING_TEXTURE;
	}

	for (uint32_t level = 0; level < levels; level++)
	{
		uint8_t *to = 0;
		uint32_t pitch = 0;

		if (!Tex_LockCopy(picture, level, &to, &pitch))
		{
			Tex_Release(picture);
			LogString(notUsed + "the graphics card wouldn't let it be written");
			return MISSING_TEXTURE;
		}

		// the check said where each copy is and how long, and the file is exactly that long, so this reads only bytes it holds
		bool const copied = PlanetPicture_CopyBlocks(bytes.get() + PlanetPicture_CopyAt(width, height, level), PlanetPicture_LevelSide(width, level),
			PlanetPicture_LevelSide(height, level), to, pitch);
		Tex_UnlockCopy(picture, level);

		if (!copied)
		{
			Tex_Release(picture);
			LogString(notUsed + "the graphics card made rows shorter than the picture's");
			return MISSING_TEXTURE;
		}
	}

	LogString("planet pictures: using " + said + ", " + std::to_string(width) + " x " + std::to_string(height) + ", with " + std::to_string(levels) + " copies and "
		+ std::to_string(fileBytes) + " bytes");

	return picture;
}
