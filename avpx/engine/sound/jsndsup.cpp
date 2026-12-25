// Modified 2026-11-05 for the AvP port:
//   a sound's name from a level file has to pass the check in level_file_name.h before it's opened
#include "3dc.h"
#include "inline.h"
#include "module.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "psndplat.h"
#include "list_tem.hpp"
#include "jsndsup.h"
#include "logstring.h"
#include "level_file_name.h"
#include <string>

// Whether sound is on at all, from the game.
extern int SoundSwitchedOn;
// Pat sets this up

// The sounds a level has loaded, each shared by everything that uses it.
List <LOADED_SOUND *> loaded_sounds;

// Lets go of one use of a loaded sound. When nothing uses it any more it is unloaded and its record freed, but a permanent sound stays loaded.
void LoseSound (LOADED_SOUND const * ls)
{
	LOADED_SOUND ** ucls_p = (LOADED_SOUND **) &ls;
	LOADED_SOUND * ucls = *ucls_p;

	if (loaded_sounds.contains (ucls))
	{
		LOADED_SOUND * ls_in_list = loaded_sounds.similar_entry (ucls);
		ls_in_list->num_attached --;
		
		if (ls_in_list->permanent == 1)
		{
			if (ls_in_list->num_attached <= 0)
			{
				loaded_sounds.delete_entry (ls_in_list);
				DeallocateMem (ls_in_list->wavname);
				DeallocateMem (ls_in_list);
			}
			return;
		}
		
		if (ls_in_list->num_attached <= 0)
		{
			PlatUnloadGameSound ((SOUNDINDEX)ls_in_list->sound_num);
			loaded_sounds.delete_entry (ls_in_list);
			DeallocateMem (ls_in_list->wavname);
			DeallocateMem (ls_in_list);
		}
	}
	else
	{
		GLOBALASSERT (0);
	}
}

// Unloads every sound the level loaded and frees the records, except that the permanent sounds stay loaded.
void LoseAllNonCommonSounds()
{
	LOADED_SOUND* ls;
	while (loaded_sounds.size())
	{
		ls = loaded_sounds.first_entry();
		loaded_sounds.delete_first_entry();

		if (!ls->permanent)
		{
			PlatUnloadGameSound ((SOUNDINDEX)ls->sound_num);
		}

		DeallocateMem (ls->wavname);
		DeallocateMem (ls);
	}
}

// Finds a free slot among the loadable slots of the game's sounds, or -1 if sound is off or none is free.
static int find_empty_game_sound()
{
	if (!SoundSwitchedOn) return -1;

	for (int i=SID_STARTOF_LOADSLOTS; i<=SID_ENDOF_LOADSLOTS; i++)
	{
		if (GameSounds[i].loaded == 0)
		{
			return i;
		}
	}
	return -1;
}

// Finds the sound that was loaded under a file's name, among all the game's sounds, or -1 if there is none or sound is off.
static int find_permanent_game_sound(const char * wavname)
{
	if (!SoundSwitchedOn) return -1;

	for (int i=0; i<SID_MAXIMUM; i++)
	{
		if (!(_stricmp(GameSounds[i].wavName.c_str(), wavname)))
		{
			return i;
		}
	}
	return -1;
}

// Gives a sound by the name of its file, loading it if it is not loaded and counting one more use. The name comes from the level file, so a name the game will not open is refused and gives no sound.
LOADED_SOUND const * GetSound(char const *fname)
{
	if (!SoundSwitchedOn) return 0;

	// The name comes from the level file, which can come from anyone. A refused one goes on as a sound that isn't there, which the game already copes with.
	char const *const whyRefused = LevelFileName_WhyRefused(fname);

	if (whyRefused)
	{
		char safeName[64];

		LevelFileName_ForTheLog(fname, safeName, sizeof(safeName));
		LogErrorString(std::string("level file names a sound the game won't open: ") + whyRefused + ": " + safeName);
		return 0;
	}

	const char * wavname = strrchr (fname, '/');
	
	if (wavname)
	{
		wavname ++;
	}
	else
	{
		wavname = fname;
	}
	
	// check if wavname already loaded
	for (LIF<LOADED_SOUND *> lsi(&loaded_sounds); !lsi.done(); lsi.next())
	{
		if (!_stricmp (lsi()->wavname, wavname))
		{
			lsi()->num_attached ++;
			return lsi();
		}
	}
	
	LOADED_SOUND * ls = 0;

	int perm_snum = find_permanent_game_sound (wavname);
	
	if (perm_snum != -1)
	{
		ls = (LOADED_SOUND *) AllocateMem(sizeof (LOADED_SOUND));
		
		ls->sound_num = perm_snum;
		ls->wavname = (char *) AllocateMem(sizeof (char) * (strlen (wavname)+1));
		strcpy (ls->wavname, wavname);
		ls->num_attached = 1;
		ls->permanent = 1;
		loaded_sounds.add_entry (ls);
		return ls;
	}
	
	// not loaded, so try and load it
	int soundNum = find_empty_game_sound();
	if (soundNum == -1)
	{
		GLOBALASSERT(0=="Run out of sound slots");
		return 0;
	}

	int ok = FindAndLoadWavFile(soundNum, fname);

	if (ok)
	{
		GameSounds[soundNum].loaded = 1;
		GameSounds[soundNum].activeInstances = 0;
		GameSounds[soundNum].volume = VOLUME_DEFAULT;
		GameSounds[soundNum].pitch = 0;
		InitialiseBaseFrequency((SOUNDINDEX)soundNum);

		ls = (LOADED_SOUND *) AllocateMem(sizeof (LOADED_SOUND));
		
		ls->sound_num = soundNum;
		ls->wavname = (char *)AllocateMem(sizeof (char) * (strlen (wavname)+1));
		strcpy (ls->wavname, wavname);
		ls->num_attached = 1;
		ls->permanent = 0;
		loaded_sounds.add_entry (ls);
	}
	
	return ls;
}
