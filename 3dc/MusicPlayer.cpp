// Modified 2026-11-06 by Melanikus for the AvP port:
//   in the mode that plays as single player does, the music is the level's own
// Modified 2026-12-01 by Melanikus (Dietrich) for the AvP port:
//   Xiph's libraries (libogg, and the music and film codecs built on it) left AvPx (the owner's ruling for alpha.0), and with them the only thing
//   that played the level's music: AvPx never played any on Steam's game, which has no Music folder (the owner's log says it found no music track
//   list). The reading of the level's list of tracks (its text file of track numbers) went too, since nothing played from it, and it wasn't safe:
//   a buffer of the file's own size with no limit, a read never checked, and a number of any length read by the C library's scanf (Frost,
//   2026-12-01). Each step below is kept, doing nothing, so the game calls them as before. The level music comes back here through the game's
//   own Bink decoder (Steam's FMVs\NN <name>.bik), with a reading of the list held to rules. musicVolume stays: the menus' music slider and the
//   player's profile keep it.

#include "MusicPlayer.h"

int musicVolume = 0;   // the menus' music volume, CDDA_VOLUME_MIN to CDDA_VOLUME_MAX (menu_data.cpp, user_profile.cpp)

bool Music_Init()
{
	return true;
}

void Music_Deinit()
{
}

bool Music_Start()
{
	return true;
}

void Music_Stop()
{
}

bool Music_IsPlaying()
{
	return false;
}

void Music_ResetForLevel()
{
}

void Music_CheckVolume()
{
}

void Music_Check()
{
}
