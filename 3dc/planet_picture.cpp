// A planet's or a moon's picture, for the star system. Written 2026-12-08 for the AvP port. planet_picture.h says how it's used.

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
#include "logString.h"

PlanetPictures planetPictures;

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
	std::string const notUsed = "planet pictures: " + fileName + " isn't used, because ";

	// asked first, because opening a file that isn't there writes an error of its own, which wouldn't say which body wanted it
	if (!FF_FileIsThere(fileName))
	{
		LogString(notUsed + "it isn't there");
		return MISSING_TEXTURE;
	}

	FileStream file;
	file.Open(fileName, FileStream::FileRead);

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

	LogString("planet pictures: using " + fileName + ", " + std::to_string(width) + " x " + std::to_string(height) + ", with " + std::to_string(levels) + " copies and "
		+ std::to_string(fileBytes) + " bytes");

	return picture;
}
