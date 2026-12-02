// See music_tracks.h. Written 2026-12-01 by Melanikus (Dietrich) for the AvP port.

#include "music_tracks.h"

std::vector<std::vector<int> > MusicTracks_ReadList(char const *text, size_t size, size_t *leftOut)
{
	(void)text;
	(void)size;

	if (leftOut)
	{
		*leftOut = 0;
	}

	return std::vector<std::vector<int> >();
}

bool MusicTracks_FileFor(int track, std::vector<std::string> const &names, std::string *file, std::string *why)
{
	(void)track;
	(void)names;
	(void)file;

	if (why)
	{
		*why = "not written yet";
	}

	return false;
}

int MusicTracks_Next(std::vector<int> const &tracks, uint32_t *counter)
{
	(void)tracks;
	(void)counter;
	return -1;
}
