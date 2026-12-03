// Modified 2026-11-06 by Melanikus for the AvP port:
//   in the mode that plays as single player does, the music is the level's own
// Modified 2026-12-01 by Melanikus (Dietrich) for the AvP port:
//   Xiph's libraries (libogg, and the music and film codecs built on it) left AvPx (the owner's ruling for alpha.0), and with them the only thing
//   that played the level's music: AvPx never played any on Steam's game, which has no Music folder (the owner's log says it found no music track
//   list). The reading of the level's list of tracks went too for alpha.0, since nothing played from it, and it wasn't safe (Frost, 2026-12-01).
// Modified 2026-12-01 by Melanikus (Dietrich) for the AvP port (the owner's ruling for alpha.1):
//   THE LEVEL MUSIC PLAYS AGAIN, from Steam's own files: FMVs\01 Marine Music 1.bik ... FMVs\15 Earthbound.bik, numbered as the old CD's tracks,
//   through the game's own Bink decoder (BinkPlayback, for its sound only: no picture, no texture).
//   - CD Tracks.txt says which tracks each level plays. It is read once, at the start, within limits: no bigger than 64 KB, read whole or not at all,
//     and its numbers by music_tracks.h's rules (a number of any length can't overflow; one above 99 is left out).
//   - FMVs is listed once, at the start. Track N is the one file there named "NN <name>.bik" (music_tracks.h): the name is one Windows listed,
//     never made from the list's text, and a link is passed over.
//   - A track plays at the menus' music volume, set on its stream before its sound starts. When it ends, the level's next track plays (#94),
//     round to the first after the last.
//   - The log says each track as it starts, and once a level, for each track that can't play, why. When none of a level's tracks can play, it stops
//     trying until the next level, so a missing file costs nothing each frame.
//   - Not done: the last 0.2 to 0.3 s of a track, still in the player's ring and OpenAL's queue as its file ends, isn't played (Frost's point 4,
//     accepted: the next track starts at once).

#include "game_clock.h"   // the game's one clock (added 2026-12-03 for the AvP port)
#include <windows.h>

#include <new>
#include <set>
#include <string>
#include <vector>

#include "MusicPlayer.h"
#include "music_tracks.h"
#include "BinkPlayback.h"
#include "FmvPlayback.h"
#include "FileStream.h"
#include "logString.h"
#include "3dc.h"
#include "gamedef.h"
#include "env_info.h"
#include "ConfigFile.h"

extern bool SameAsSinglePlayer(void); // pldnet.cpp
extern int NumberForCurrentLevel();

int musicVolume = 0;   // the menus' music volume, CDDA_VOLUME_MIN to CDDA_VOLUME_MAX (menu_data.cpp, user_profile.cpp)

namespace
{
	size_t const kSpeciesLists = 3;           // the list's first three # lines: the Marine's, the Predator's and the Alien's tracks
	size_t const kMostFilesLooked = 4096;     // names looked at in FMVs (Steam's has 79)
	DWORD const kEndedAtOnceMs = 2000;        // a track that ends sooner than this after it started is taken as one that can't play

	bool musicOn = false;                              // [Music] UseMusic, and the list read
	std::vector<std::vector<int> > speciesTracks;      // kSpeciesLists of them: in a multiplayer game, or a level with none of its own
	std::vector<std::vector<int> > levelTracks;        // AVP_ENVIRONMENT_END_OF_LIST of them
	std::vector<std::string> fmvNames;                 // the files in FMVs, as Windows listed them at the start

	BinkPlayback *playing = nullptr;   // the track playing, or none
	int trackPlaying = -1;
	DWORD trackStartedMs = 0;
	uint32_t trackCounter = 0;         // the level's next track (MusicTracks_Next)
	int volumeSet = -1;                // the volume last given to the playing track's stream
	std::set<int> refused;             // this level's tracks that can't play: not tried again until the next level
	bool nothingPlays = false;         // none of the lists' tracks could play: no more tries until the next level
	I_PLAYER_TYPE lastPlayerType = I_Marine;

	// Once a level, the reason a track can't play
	void Refuse(int track, std::string const &why)
	{
		if (refused.insert(track).second)
		{
			LogErrorString("Level music: track " + std::to_string(track) + " isn't played: " + why);
		}
	}

	bool ReadTrackList()
	{
		FileStream file;

		if (!file.Open("CD Tracks.txt", FileStream::FileRead, FileStream::SkipFastFileCheck))
		{
			LogErrorString("Level music: there's no CD Tracks.txt, so no level has music");
			return false;
		}

		uint32_t const size = file.GetFileSize();

		if (size == 0 || size > kMusicTracksMostListBytes)
		{
			LogErrorString("Level music: CD Tracks.txt is " + std::to_string(size) + " bytes, and it is read only when it is 1 to " +
				std::to_string(kMusicTracksMostListBytes) + ": no level has music");
			return false;
		}

		std::vector<char> text(size);

		if (file.ReadBytes(reinterpret_cast<uint8_t *>(text.data()), size) != size || file.RanOutOfData())
		{
			LogErrorString("Level music: CD Tracks.txt couldn't be read whole: no level has music");
			return false;
		}

		size_t leftOut = 0;
		std::vector<std::vector<int> > lines = MusicTracks_ReadList(text.data(), text.size(), &leftOut);

		if (leftOut > 0)
		{
			LogErrorString("Level music: CD Tracks.txt: " + std::to_string(leftOut) + " track numbers left out (above 99, or past 32 on a line)");
		}

		// a list with fewer lines gives the rest none; one with more has them passed over
		lines.resize(kSpeciesLists + AVP_ENVIRONMENT_END_OF_LIST);
		speciesTracks.assign(lines.begin(), lines.begin() + kSpeciesLists);
		levelTracks.assign(lines.begin() + kSpeciesLists, lines.end());
		return true;
	}

	// The files in FMVs, by the names Windows gives (a folder, or a link, is passed over)
	void ListFmvs()
	{
		fmvNames.clear();

		WIN32_FIND_DATAA found;
		HANDLE const search = FindFirstFileA("FMVs\\*", &found);

		if (search == INVALID_HANDLE_VALUE)
		{
			LogErrorString("Level music: there's no FMVs folder to play it from");
			return;
		}

		size_t looked = 0;

		do
		{
			if (++looked > kMostFilesLooked)
			{
				LogErrorString("Level music: FMVs has more than " + std::to_string(kMostFilesLooked) + " files: only the first are looked at");
				break;
			}

			if (!(found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
			{
				fmvNames.push_back(std::string(found.cFileName));
			}
		}
		while (FindNextFileA(search, &found));

		FindClose(search);
	}

	void StopTrack()
	{
		delete playing;   // its threads finish, and its sound stops, before this returns
		playing = nullptr;
		trackPlaying = -1;
	}

	bool StartTrack(int track)
	{
		if (refused.count(track))
		{
			return false;
		}

		std::string file, why;

		if (!MusicTracks_FileFor(track, fmvNames, &file, &why))
		{
			Refuse(track, why);
			return false;
		}

		BinkPlayback *const music = new (std::nothrow) BinkPlayback();
		int const volume = musicVolume;

		if (!music)
		{
			Refuse(track, "there was no memory for its player");
			return false;
		}

		if (music->Open("FMVs/" + file, false, true, (uint32_t)(volume < 0 ? 0 : volume)) != FMV_OK)
		{
			delete music;
			Refuse(track, "FMVs/" + file + " couldn't be played (the lines above say why)");
			return false;
		}

		playing = music;
		trackPlaying = track;
		trackStartedMs = GameClock_Milliseconds();
		volumeSet = volume;
		LogString("Level music: track " + std::to_string(track) + " plays FMVs/" + file);
		return true;
	}

	// The next of a list's tracks that can play, tried once round the list
	bool PickTrack(std::vector<int> const &tracks)
	{
		for (size_t tries = 0; tries < tracks.size(); tries++)
		{
			if (StartTrack(MusicTracks_Next(tracks, &trackCounter)))
			{
				return true;
			}
		}

		return false;
	}

	bool HasTrack(std::vector<int> const &tracks, int track)
	{
		for (int const one : tracks)
		{
			if (one == track)
			{
				return true;
			}
		}

		return false;
	}
}

bool Music_Init()
{
	musicOn = false;

	if (!Config_GetBool("[Music]", "UseMusic", true))
	{
		return true;   // the player doesn't want music
	}

	if (!ReadTrackList())
	{
		return false;
	}

	ListFmvs();
	musicOn = true;
	return true;
}

void Music_Deinit()
{
	StopTrack();
}

bool Music_Start()
{
	return true;
}

void Music_Stop()
{
	StopTrack();
}

bool Music_IsPlaying()
{
	return playing && playing->IsPlaying();
}

void Music_ResetForLevel()
{
	StopTrack();
	trackCounter = 0;
	refused.clear();
	nothingPlays = false;
}

void Music_CheckVolume()
{
	if (playing && playing->_audioStream && musicVolume != volumeSet)
	{
		playing->_audioStream->SetVolume((uint32_t)(musicVolume < 0 ? 0 : musicVolume));
		volumeSet = musicVolume;
	}
}

// CheckCDAndChooseTrackIfNeeded()
void Music_Check()
{
	if (!musicOn)
	{
		return;
	}

	if (playing)
	{
		if (playing->IsPlaying())
		{
			// a multiplayer game whose player has become another species keeps its track if that species' list has it too
			if (SameAsSinglePlayer() || AvP.PlayerType == lastPlayerType)
			{
				return;
			}

			if ((size_t)AvP.PlayerType < kSpeciesLists && HasTrack(speciesTracks[(size_t)AvP.PlayerType], trackPlaying))
			{
				lastPlayerType = AvP.PlayerType;
				return;
			}
		}
		else if (GameClock_Milliseconds() - trackStartedMs < kEndedAtOnceMs)
		{
			// a track that ends as soon as it starts would start again each frame
			Refuse(trackPlaying, "it ended less than 2 s after it started");
		}

		StopTrack();   // it ended, or the species changed: the next track plays (#94)
	}

	if (nothingPlays)
	{
		return;
	}

	if (SameAsSinglePlayer())
	{
		int const level = NumberForCurrentLevel();

		if (level >= 0 && level < AVP_ENVIRONMENT_END_OF_LIST && PickTrack(levelTracks[(size_t)level]))
		{
			return;
		}
	}

	// a multiplayer game, or a level with no track that plays: the species' own
	lastPlayerType = AvP.PlayerType;

	if ((size_t)AvP.PlayerType < kSpeciesLists && PickTrack(speciesTracks[(size_t)AvP.PlayerType]))
	{
		return;
	}

	nothingPlays = true;   // no track of either list can play (each reason is in the log once): no more tries until the next level
}
