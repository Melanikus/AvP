#ifndef _jsndsup_h
#define _jsndsup_h 1

#include "3dc.h"
#include "inline.h"
#include "module.h"

// A sound a level has loaded: its number, the file's name, how many things use it, and whether it is permanent.
typedef struct loaded_sound
{
	int sound_num;

	char * wavname;
	int num_attached;

	unsigned long permanent :1;

} LOADED_SOUND;   // the name the game uses for it


// Lets go of one use of a loaded sound. When nothing uses it any more it is unloaded and its record freed, but a permanent sound stays loaded.
void LoseSound (LOADED_SOUND const * ls);
// Gives a sound by the name of its file, loading it if it is not loaded and counting one more use. The name comes from the level file, so a name the game will not open is refused and gives no sound.
LOADED_SOUND const * GetSound (char const * fname);

#endif
