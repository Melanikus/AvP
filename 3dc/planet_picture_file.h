// What a planet's or a moon's picture file has to be, and where the game looks for it. Written 2026-12-08 for the AvP port.
//
// STUBS, so the test's rows fail first: the checks come in the next commit.

#ifndef PLANET_PICTURE_FILE_H
#define PLANET_PICTURE_FILE_H

#include <stdint.h>
#include <string.h>

#include <string>

#include "relief_map_file.h"
#include "star_system.h"

uint32_t const kPlanetPictureLargestSide = 1024;
uint64_t const kPlanetPictureMostFileBytes = 1398256;

char const kPlanetPictureFolder[] = "graphics/AvPx/planets/";

inline bool PlanetPicture_FileName(unsigned char const *nameField, std::string *fileName)
{
	if (StarSystem::NoPicture(nameField))
	{
		return false;
	}

	*fileName = std::string(kPlanetPictureFolder) + std::string(reinterpret_cast<char const *>(nameField), strnlen(reinterpret_cast<char const *>(nameField), StarSystem::kPictureNameBytes)) + ".dds";
	return true;
}

inline char const *PlanetPicture_CheckSize(uint64_t fileBytes)
{
	(void)fileBytes;
	return 0;
}

inline char const *PlanetPicture_Check(uint8_t const *file, uint64_t fileBytes, uint32_t *side)
{
	ReliefMapProblem const problem = ReliefMap_CheckDds(file, fileBytes, side);
	return (problem == kMapFine) ? 0 : ReliefMap_ProblemWords(problem);
}

inline uint64_t PlanetPicture_CopyAt(uint32_t side, uint32_t level)
{
	(void)side;
	(void)level;
	return kReliefMapDdsHeadingBytes;
}

inline bool PlanetPicture_CopyBlocks(uint8_t const *from, uint32_t levelSide, uint8_t *to, uint32_t pitch)
{
	(void)from;
	(void)levelSide;
	(void)to;
	(void)pitch;
	return false;
}

#endif
