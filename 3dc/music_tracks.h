// music_tracks.h: THE LEVEL MUSIC'S RULES, apart from the game, so a test can try each one. Written 2026-12-01 by Melanikus (Dietrich) for the AvP
// port (the owner's ruling for alpha.1: the level music plays from Steam's FMVs\NN <name>.bik through the game's own Bink decoder).
//
// Steam's game has its level music as 15 Bink files, FMVs\01 Marine Music 1.bik ... FMVs\15 Earthbound.bik, numbered as the tracks of the old CD.
// CD Tracks.txt says which tracks each level plays, in order. Three rules decide what plays, and MusicPlayer.cpp plays it:
// 1. READING THE LIST (MusicTracks_ReadList). Only a line starting with # says anything: the numbers on it, up to a ; (after which nothing counts),
//    anything else between them. The text is the player's file, so it is held to limits (Tao 3): a number above 99, which no file's name can
//    have, is left out, and so is one past the 32 a line can hold; a line past the 64th isn't read; and a number of any length is read digit by
//    digit with its size watched, so it can never overflow (the old reading's sscanf could).
// 2. WHICH FILE IS A TRACK (MusicTracks_FileFor). Track N is the one file in FMVs whose name is N in two digits, a space, any name, then .bik (in
//    any capitals): "03 Invasion.bik" for track 3. Exactly one, or none plays: two such files is a reason in the log, never a guess. The name is
//    one Windows gave when the folder was listed, never made from the list's text, and a name with a folder's mark or a letter Windows couldn't
//    give whole (/ \ : ? * or a control letter) is never one.
// 3. THE NEXT TRACK (MusicTracks_Next). When a track ends, the level's next one plays, round to the first after the last (#94: a track used to
//    play for ever).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

int const kMusicTracksMostTrack = 99;               // a track's number is two digits in its file's name
size_t const kMusicTracksMostPerLine = 32;          // track numbers on one # line
size_t const kMusicTracksMostLines = 64;            // # lines read (3 for the species, then one for each level: 18 today)
size_t const kMusicTracksMostListBytes = 65536;     // CD Tracks.txt is read only up to this size (Steam's is about 1.6 KB)
size_t const kMusicTracksMostNameLength = 255;      // the longest name a file in FMVs can have and be a track

// The # lines of the list, in order, each its track numbers. *leftOut (if given) counts the numbers left out (above 99, or past a line's 32)
std::vector<std::vector<int> > MusicTracks_ReadList(char const *text, size_t size, size_t *leftOut);

// The one file among names (a folder's listing) that is track's, in *file; false with the reason in *why when there's none, more than one, or the
// track has no two-digit number
bool MusicTracks_FileFor(int track, std::vector<std::string> const &names, std::string *file, std::string *why);

// The track to play next from a level's list, *counter moved on: -1, with *counter unchanged, for a list with none
int MusicTracks_Next(std::vector<int> const &tracks, uint32_t *counter);
