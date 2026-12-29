
#ifndef _MusicPlayer_h_
#define _MusicPlayer_h_

#define CDDA_VOLUME_MAX		(127)
#define CDDA_VOLUME_MIN		(0)
#define CDDA_VOLUME_DEFAULT	(127)
#define CDDA_VOLUME_RESTOREPREGAMEVALUE (-100)

// The menus' music volume, from the lowest to the highest the menus allow. The music player gives it to the track playing.
extern int musicVolume;

// Starts the music: reads the track list and lists the files in FMVs. True when the player does not want music, and false if the list cannot be read.
bool Music_Init();
// Ends the music: stops the track.
void Music_Deinit();
// Does nothing: a level's music is chosen by Music_Check.
bool Music_Start();
// Stops the music.
void Music_Stop();
// Whether a track is playing.
bool Music_IsPlaying();
// Once a frame: picks and starts a track from the level's list, or the species' list, when none is playing, and starts another when the playing one has ended.
void Music_Check();
// Gives the playing track the menus' music volume when it has changed.
void Music_CheckVolume();
// At a new level: stops the track, starts the level's list again from its first track, and forgets which tracks were refused.
void Music_ResetForLevel();

#endif
