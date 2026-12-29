/* Patrick 5/6/97 -------------------------------------------------------------
  AvP sound management source
  ----------------------------------------------------------------------------*/
// AvP port by Barry Duncan.
// Modified 2026-11-04 for the AvP port:
//   a saved sound has to hold everything it says it holds, and its name has to end inside the block

// Modified 2026-11-06 for the AvP port:
//   a sound forgets the address of a number in whatever started it, if that goes away before the sound ends
#define DB_LEVEL 1

#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "io.h"
#include "psndplat.h"
#include "sound_address.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "showcmds.h"
#include "user_profile.h"
#include "MusicPlayer.h"

/* Patrick 5/6/97 -------------------------------------------------------------
  Internal globals
  ----------------------------------------------------------------------------*/
int SoundSwitchedOn = 0;
// 1 once the sound system has been started, which stays so after it is switched off, and 0 after it ends.
static int SoundInitialised = 0;
// The global volume now set, from the lowest to the highest the game allows.
static int GlobalVolume = VOLUME_DEFAULT;
// The game's flag for its debugging commands.
extern int DebuggingCommandsActive;
// The game's flag that says whether sounds are played.
extern int PlaySounds;

// The volume of the sound effects, as the game sets it.
int EffectsSoundVolume=VOLUME_DEFAULT;

// How far the master volume has faded, from 0 to ONE_FIXED (full volume).
static int MasterVolumeFadeLevel;
// Which way the master volume is fading now.
static enum FADE_STATUS_ID {FADE_STATUS_READY, FADE_STATUS_UP, FADE_STATUS_DOWN, FADE_STATUS_DOWN_FAST} MasterVolumeFadeStatus = FADE_STATUS_READY;


// The most sounds the platform can play on hardware, asked of it at the start.
static unsigned int Sound_MaxActive_HW = 0;

// Moves the master volume's fade level each frame, by how long the frame took, in the way MasterVolumeFadeStatus says.
static void HandleFadingLevel(void);

/* Patrick 5/6/97 -------------------------------------------------------------
  Internal functions
  ----------------------------------------------------------------------------*/
static int FindFreeActiveSound(unsigned int min, unsigned int max);
// Finds a playing sound within a range of the table with a lower priority than the one given, or SOUND_NOACTIVEINDEX if there is none.
static int FindLowerPriorityActiveSound(ACTIVESOUNDPRIORITY testPriority, unsigned int min, unsigned int max);

/* Patrick 5/6/97 -------------------------------------------------------------
  External refernces
  ----------------------------------------------------------------------------*/
extern int GlobalFrameCounter;


/* Patrick 5/6/97 -------------------------------------------------------------
  Sound system functions
  ----------------------------------------------------------------------------*/
void SoundSys_Start(void)
{
	/* if we have already switched on, so do nothing */
	if(SoundSwitchedOn) return;
	/* we are not switched on, but we are initialised, so do nothing */
	if(SoundInitialised) return;

	/* initialise game sounds and active instances*/
	for(int i=0;i<SID_MAXIMUM;i++) GameSounds[i] = BlankGameSound;
	for(int i=0;i<SOUND_MAXACTIVE;i++) ActiveSounds[i] = BlankActiveSound;
		
	/* try to initialise sound, and turn on */
	SoundInitialised = PlatStartSoundSys();
	Sound_MaxActive_HW = SOUND_MAXACTIVE_SW + PlatMaxHWSounds();
	if(Sound_MaxActive_HW > SOUND_MAXACTIVE)
	{
		Sound_MaxActive_HW = SOUND_MAXACTIVE;
	}

	SoundSys_SwitchOn();

	/* cancel any fades */
	

	/* set global volume */
	GlobalVolume = VOLUME_DEFAULT;
	PlatChangeGlobalVolume(VOLUME_DEFAULT);
}

// Ends the sound system, if it was started: removes every sound, ends the platform's sound, switches off and forgets that it was started, so that SoundSys_Start starts it again.
void SoundSys_End(void)
{
	/* end only if we are initialised, regardless of whether we are switched on */
	if(!SoundInitialised) return;
		
	/* stop and remove all sounds */
	SoundSys_RemoveAll();
	
	/* switch off, and de-initillise */
	PlatEndSoundSys();
	SoundSys_SwitchOff();
	SoundInitialised = 0; /* forces call to Soundsys_Start to re-start sound system */	
}

// Each frame: goes through the playing sounds, ends those that have stopped, and updates the 3D ones.
void SoundSys_Management(void)
{
	int numActive = 0;
	int num3dUpdates = 0;

	if (!SoundSwitchedOn) 
		return;

	/* go through all the active sounds */
	for (int i = 0;i < SOUND_MAXACTIVE; i++)
	{
		if (ActiveSounds[i].soundIndex == SID_NOSOUND)
			continue; /* empty slot */

		numActive++;

		if (PlatSoundHasStopped(i)!=0 && !ActiveSounds[i].paused)
		{
			Sound_Stop(i);
			continue;
		}

		if (ActiveSounds[i].threedee)
		{
			PlatDo3dSound(i);
			num3dUpdates++;
		}
	}

	HandleFadingLevel();

	{
		int requestedVolume = MUL_FIXED(EffectsSoundVolume,MasterVolumeFadeLevel);
		if (requestedVolume != GlobalVolume)
		{
			SoundSys_ChangeVolume(requestedVolume);
		}
	}

	Music_CheckVolume();

	PlatUpdatePlayer();
	if (ShowDebuggingText.Sounds)
	{
		int i = Sound_MaxActive_HW;
		PrintDebuggingText("Number of Active Sounds %u \n", SoundNumActiveVoices());
		//display a list of all sounds being played as well
		while(i-- > 0)
		{
			if (ActiveSounds[i].soundIndex != SID_NOSOUND)
			{
				PrintDebuggingText("%s\n",GameSounds[ActiveSounds[i].soundIndex].wavName.c_str());
			}
		}
	}

	if (WARPSPEED_CHEATMODE || JOHNWOO_CHEATMODE || DebuggingCommandsActive)
		UpdateSoundFrequencies();
}

// Puts the master volume back to full with no fade going on.
extern void SoundSys_ResetFadeLevel(void)
{
	MasterVolumeFadeLevel = ONE_FIXED;
	MasterVolumeFadeStatus = FADE_STATUS_READY;
}

// Starts bringing the sound up to full volume.
extern void SoundSys_FadeIn(void)
{
	/* always fade in from silence ? */
	MasterVolumeFadeLevel = ONE_FIXED/2;
	MasterVolumeFadeStatus = FADE_STATUS_UP;
}

// Starts fading the sound down.
extern void SoundSys_FadeOut(void)
{
	MasterVolumeFadeStatus = FADE_STATUS_DOWN;
}

// Starts fading the sound down fast.
extern void SoundSys_FadeOutFast(void)
{
	MasterVolumeFadeStatus = FADE_STATUS_DOWN_FAST;
}

// Moves the master volume's fade level each frame, by how long the frame took, in the way MasterVolumeFadeStatus says.
static void HandleFadingLevel(void)
{
	switch (MasterVolumeFadeStatus)
	{
		default:
		case FADE_STATUS_READY:
			break;

		case FADE_STATUS_UP:
		{
			MasterVolumeFadeLevel+=NormalFrameTime/2;
			if (MasterVolumeFadeLevel>ONE_FIXED)
			{
				MasterVolumeFadeLevel = ONE_FIXED;
				MasterVolumeFadeStatus = FADE_STATUS_READY;
			}
			break;
		}
		case FADE_STATUS_DOWN:
		{
			MasterVolumeFadeLevel-=NormalFrameTime/8;
			if (MasterVolumeFadeLevel<0)
			{
				MasterVolumeFadeLevel = 0;
				MasterVolumeFadeStatus = FADE_STATUS_READY;
			}
			break;
		}
		case FADE_STATUS_DOWN_FAST:
		{
			MasterVolumeFadeLevel-=NormalFrameTime;
			if (MasterVolumeFadeLevel<0)
			{
				MasterVolumeFadeLevel = 0;
				MasterVolumeFadeStatus = FADE_STATUS_READY;
			}
			break;
		}
	}
}

// Pauses every playing sound.
void SoundSys_PauseOn(void)
{
	/* if we're not switched on, should be nothing playing */
	if(!SoundSwitchedOn) return;

	for(int i=0;i<SOUND_MAXACTIVE;i++)
	{
		if(ActiveSounds[i].soundIndex!=SID_NOSOUND) ActiveSounds[i].paused = 1;
	}
}

// Lets every paused sound go on playing.
void SoundSys_PauseOff(void)
{
	/* if we're not switched on, should be nothing playing */
	if(!SoundSwitchedOn) return;

	for(int i=0;i<SOUND_MAXACTIVE;i++)
	{
		if(ActiveSounds[i].soundIndex!=SID_NOSOUND) ActiveSounds[i].paused = 0;
	}
}

// Stops every playing sound. New ones may be started straight away.
void SoundSys_StopAll(void)
{
	/* if we're not switched on, should be nothing playing */
	if (!SoundSwitchedOn) {
		return;
	}

	for (int i = 0;i < SOUND_MAXACTIVE; i++)
	{
		if (ActiveSounds[i].soundIndex != SID_NOSOUND) {
			Sound_Stop(i);
		}
	}
}

// Stops every sound and then unloads any loaded sounds. The sound system stays started, but no sound can play until sounds are loaded.
void SoundSys_RemoveAll(void)
{
	/* if we are not initialised, there should be no sounds loaded or playing.
	if we are switched off, we should still unload them all */
	if (!SoundInitialised) {
		return;
	}

	/* make sure there are no sounds playing */
	SoundSys_StopAll();

	/* deallocate all sounds */
	for (int i = 0;i < SID_MAXIMUM; i++)
	{
		if (GameSounds[i].loaded) 
		{
			LOCALASSERT(GameSounds[i].activeInstances == 0);
			PlatUnloadGameSound(static_cast<SOUNDINDEX>(i));
			GameSounds[i] = BlankGameSound;
		}
	}
}

// Switches sound on, if it was started: sets the volume controls to their start.
void SoundSys_SwitchOn(void)
{
	/* if already switched on, nothing to do*/
	if(SoundSwitchedOn) return; 
	/* if not initialised, can't switch on */
	if(!SoundInitialised) return;

	SoundSwitchedOn = 1;	
	/* initialise global volume controls */
	GlobalVolume = VOLUME_DEFAULT;
	MasterVolumeFadeLevel = ONE_FIXED;
	MasterVolumeFadeStatus = FADE_STATUS_READY;
}

// Turns sound off: every sound stops and none is started until it is switched on again.
void SoundSys_SwitchOff(void)
{	
	/* if already switched off, nothing to do*/
	if(!SoundSwitchedOn) return; 

	SoundSys_StopAll();
	SoundSwitchedOn = 0;
}

// Whether sound is switched on: always 0 if the sound system was not started or the platform could not.
int SoundSys_IsOn(void)
{
	return SoundSwitchedOn;
}

// Changes the global volume for all sounds, current and to come. A value out of range is forced into range.
void SoundSys_ChangeVolume(int volume)
{
	int newVolume, ok;
	
	if(!SoundSwitchedOn) return;
	/* validate argument */
	newVolume = volume;
	if(newVolume>VOLUME_MAX) newVolume = VOLUME_MAX;
	if(newVolume<VOLUME_MIN) newVolume = VOLUME_MIN;	

	if (newVolume==GlobalVolume) return;

	/* set global volume */
	GlobalVolume = newVolume;
	/* call the platform function: if we get back an error, ignore it */
	ok = PlatChangeGlobalVolume(newVolume);
}


/* Patrick 5/6/97 -------------------------------------------------------------
  Functions for playing and controlling individual sounds
  ----------------------------------------------------------------------------*/
void Sound_Play(SOUNDINDEX soundNumber, char *format, ...)
{
	int newIndex;
	int loop = 0;
	int	*externalRef = NULL;
	ACTIVESOUNDPRIORITY priority = ASP_Minimum;
	SOUND3DDATA * p_3ddata = 0;
	VECTORCH * worldPosn = 0;
	int volume;
	int pitch;
	int marine_ignore;
	int reverb_off = 0;
	int soundStartPosition = 0;

	if (!PlaySounds) return;

	if (!SoundSwitchedOn) return;

	/* check soundIndex for bounds, whether it has been loaded, and number of instances */
	if ((soundNumber<0)||(soundNumber>=SID_MAXIMUM)) return;
	if (!(GameSounds[soundNumber].loaded)) return;
	if (!(GameSounds[soundNumber].activeInstances<SOUND_MAXINSTANCES)) return;

//	db_logf5(("About to play sound %i", soundNumber));

	/* initialise volume and pitch from game sound data */
	volume = GameSounds[soundNumber].volume;
	pitch = GameSounds[soundNumber].pitch;
	marine_ignore = 0;

	/* examine the format string: if it is null, ignore it */
	if (format)
	{
		char *nextChar = format;
		va_list argPtr;

		va_start(argPtr,format);
		while (*nextChar != '\0')
		{
			switch (*nextChar)
			{
				case('d'):
				{
					worldPosn = va_arg(argPtr, VECTORCH*);
					break;
				}
				case('n'):
				{
					p_3ddata = va_arg(argPtr, SOUND3DDATA*);
					break;
				}
				case('e'):
				{
					externalRef = va_arg(argPtr, int*);
					break;
				}
				case('l'):
				{
					loop = 1;
					priority = ASP_Maximum;
					break;
				}
				case('h'):
				{
					priority = ASP_Maximum;
					break;
				}
				case('v'):
				{
					volume = va_arg(argPtr, int);
					if (volume > VOLUME_MAX) volume = VOLUME_MAX;
					if (volume < VOLUME_MIN) volume = VOLUME_MIN;
					break;
				}
				case('p'):
				{
					pitch = va_arg(argPtr, int);
					if (pitch > PITCH_MAX) pitch = PITCH_MAX;
					if (pitch < PITCH_MIN) pitch = PITCH_MIN;
					break;
				}
				case('m'):
				{
					marine_ignore = 1;
					break;
				}
				case('r'):
				{
					reverb_off = 1;
					break;
				}
				case('P'):
				{
					soundStartPosition = va_arg(argPtr, int);
					break;
				}
				default:
				{
					break;
				}
			}
			nextChar++;
		}
		va_end(argPtr);
	}

	/* check for invalid parameter combinations */
	if ((loop)&&(externalRef==NULL))
	{
//		db_log5("SoundPlay bad params.");
		return;
	}

	/* Deal with resource allocation. */
	{
		/* Range of active buffers to search. */
		unsigned int min, max;
		if (GameSounds[soundNumber].flags & SAMPLE_IN_SW)
		{
			min = 0;
			max = SOUND_MAXACTIVE_SW;
		}
		else
		{
			min = SOUND_MAXACTIVE_SW + 1;
			max = Sound_MaxActive_HW;
		}

		/* find free active sound slot */
		newIndex = FindFreeActiveSound(min, max);
		if (newIndex==SOUND_NOACTIVEINDEX && !(GameSounds[soundNumber].flags & SAMPLE_IN_SW))
		{
			//failed to find a free hardware slot , so try software slot instead.
			//mainly to cope with cards that can load sounds into hardware , but can't play them there
			newIndex = FindFreeActiveSound(0, SOUND_MAXACTIVE_SW);

		}
		if (newIndex==SOUND_NOACTIVEINDEX)
		{
//			db_log3("Having to stop another sound.");
			/* try to find an existing sound with a lower priority */
			newIndex = FindLowerPriorityActiveSound(priority, min, max);
			if (newIndex==SOUND_NOACTIVEINDEX && !(GameSounds[soundNumber].flags & SAMPLE_IN_SW))
			{
				//failed to find a free hardware slot , so try software slot instead.
				//mainly to cope with cards that can load sounds into hardware , but can't play them there
				newIndex = FindLowerPriorityActiveSound(priority, 0, SOUND_MAXACTIVE_SW);
			}

			if (newIndex==SOUND_NOACTIVEINDEX)
			{
//				db_log3("Failed to find a lower priority sound.");
				return; /* give up */
			}
			/* remove it, and use it's slot */
//			db_log3("Stopping a lower priority sound.");
			Sound_Stop(newIndex);
		}
		else
		{
//			db_log3("Found a free slot.");
		}
	}

	/* fill out the active sound */
	ActiveSounds[newIndex].soundIndex = soundNumber;
	ActiveSounds[newIndex].priority = priority;
	ActiveSounds[newIndex].volume = volume;
	ActiveSounds[newIndex].pitch = pitch;
	ActiveSounds[newIndex].externalRef = externalRef;
	ActiveSounds[newIndex].loop = loop; // 1 or 0
	ActiveSounds[newIndex].marine_ignore = marine_ignore;
	ActiveSounds[newIndex].reverb_off = reverb_off;

	if (worldPosn)
	{
		VECTORCH zeroPosn = {0,0,0};
		ActiveSounds[newIndex].threedeedata.position = *worldPosn;
		ActiveSounds[newIndex].threedeedata.velocity = zeroPosn;
		ActiveSounds[newIndex].threedeedata.inner_range = 0;
		ActiveSounds[newIndex].threedeedata.outer_range = 32000;
		
		ActiveSounds[newIndex].threedee = 1;
	}
	else if (p_3ddata)
	{
		ActiveSounds[newIndex].threedeedata = *p_3ddata;
		ActiveSounds[newIndex].threedee = 1;
	}
	else 
	{
		VECTORCH zeroPosn = {0,0,0};
		ActiveSounds[newIndex].threedeedata.position = zeroPosn;
		ActiveSounds[newIndex].threedeedata.velocity = zeroPosn;
		ActiveSounds[newIndex].threedee = 0;
	}

	/* try and play the sound */
	if (PlatPlaySound(newIndex) == SOUND_PLATFORMERROR)
	{
		/* the sound failed to play: any platform cleanups should have been done,
		so just bank the sound slot */
		ActiveSounds[newIndex] = BlankActiveSound;
//		db_log5("Error: PlatPlaySound failed.");
		return;
	}

	/* finally, update the game sound instances, and external reference */
	GameSounds[soundNumber].activeInstances++;
	if (externalRef) { *externalRef = newIndex; }

	if (soundStartPosition && CheckSoundBufferIsValid(&ActiveSounds[newIndex]))
	{
		//sound starts part of the way in
		SetBufferCurrentPosition(&ActiveSounds[newIndex], soundStartPosition);
	}
}

// Stops a playing sound by its handle and clears its place in the table. A handle that is out of range has no effect.
void Sound_Stop(int activeSoundNumber)
{
	SOUNDINDEX soundNo;

	if (!SoundSwitchedOn)
		return;

	/* validate argument */
	if (activeSoundNumber < 0) 
		return;

	if (activeSoundNumber >= SOUND_MAXACTIVE)
		return;

	/* Check there's a sound in this slot */
	if (ActiveSounds[activeSoundNumber].soundIndex == SID_NOSOUND)
		return;

	/* update game sound instances, and external reference */
	soundNo = ActiveSounds[activeSoundNumber].soundIndex;
	GameSounds[soundNo].activeInstances--;
//	db_assert1((GameSounds[soundNo].activeInstances>=0) && (GameSounds[soundNo].activeInstances<SOUND_MAXINSTANCES));

	if (ActiveSounds[activeSoundNumber].externalRef)
		*(ActiveSounds[activeSoundNumber].externalRef) = SOUND_NOACTIVEINDEX;

	/* stop the sound: it may have already stopped, of course, but never mind */
	PlatStopSound(activeSoundNumber);

	/* release the active sound slot */
	ActiveSounds[activeSoundNumber] = BlankActiveSound;
}

// Some memory is about to be freed: every sound that holds an address inside it, to say when it ended, forgets the address and plays on.
void Sound_ForgetAddressesInside(const void *start, size_t bytes)
{
	for (int i = 0; i < SOUND_MAXACTIVE; i++)
	{
		if (ActiveSounds[i].soundIndex != SID_NOSOUND && SoundAddressIsInside(ActiveSounds[i].externalRef, start, bytes))
		{
			ActiveSounds[i].externalRef = NULL;
		}
	}
}

// Changes the volume of a playing sound, on an absolute scale where its original volume is the maximum. A handle that is not valid has no effect.
void Sound_ChangeVolume(int activeSoundNumber, int volume)
{
	int newVolume;
	if(!SoundSwitchedOn) return;

	/* validate argument */
	if(activeSoundNumber<0) return;
	if(activeSoundNumber>=SOUND_MAXACTIVE) return;
	/* Check there's a sound in this slot */
	if(ActiveSounds[activeSoundNumber].soundIndex == SID_NOSOUND) return;

	/* validate other argument */
	newVolume = volume;
	if(newVolume>VOLUME_MAX) newVolume = VOLUME_MAX;
	if(newVolume<VOLUME_MIN) newVolume = VOLUME_MAX;

	/* check the new volume is different from the old one */
	if(volume==(ActiveSounds[activeSoundNumber].volume)) return;

	/* set volume field in active sound */
	ActiveSounds[activeSoundNumber].volume = newVolume;
	
	/* if we're a 2d sound, just change the volume, but if we're 3d
	then call 3d update instead */
	if (ActiveSounds[activeSoundNumber].threedee) PlatDo3dSound(activeSoundNumber);
	else PlatChangeSoundVolume(activeSoundNumber, ActiveSounds[activeSoundNumber].volume);
}

// Changes the pitch of a playing sound, as a shift from its base pitch. A handle that is not valid has no effect.
void Sound_ChangePitch(int activeSoundNumber, int pitch)
{
	int newPitch;
	if(!SoundSwitchedOn) return;

	/* validate argument */
	if(activeSoundNumber<0) return;
	if(activeSoundNumber>=SOUND_MAXACTIVE) return;
	/* Check there's a sound in this slot */
	if(ActiveSounds[activeSoundNumber].soundIndex == SID_NOSOUND) return;

	/* validate other argument */
	newPitch = pitch;
	if(newPitch>PITCH_MAX) newPitch = PITCH_MAX;
	if(newPitch<PITCH_MIN) newPitch = PITCH_MAX;

	/* check the new pitch is different from the old one */
	if(pitch==(ActiveSounds[activeSoundNumber].pitch)) return;

	/* set pitch field in active sound, and change it... */
	ActiveSounds[activeSoundNumber].pitch = newPitch;
	PlatChangeSoundPitch(activeSoundNumber,ActiveSounds[activeSoundNumber].pitch);
}

// Moves a playing 3D sound to a new place in the world.
void Sound_Update3d(int activeSoundNumber, VECTORCH* posn)
{
	if(!SoundSwitchedOn) return;

	/* validate argument */
	if(activeSoundNumber<0) return;
	if(activeSoundNumber>=SOUND_MAXACTIVE) return;

	/* Check there's a sound in this slot */
	if(ActiveSounds[activeSoundNumber].soundIndex == SID_NOSOUND) return;

	ActiveSounds[activeSoundNumber].threedeedata.position = *posn;
}

// Gives a playing sound new 3D data: its place, speed and ranges.
void Sound_UpdateNew3d(int activeSoundNumber, SOUND3DDATA * s3d)
{
	if(!SoundSwitchedOn) return;

	/* validate argument */
	if(activeSoundNumber<0) return;
	if(activeSoundNumber>=SOUND_MAXACTIVE) return;

	/* Check there's a sound in this slot */
	if(ActiveSounds[activeSoundNumber].soundIndex == SID_NOSOUND) return;

	ActiveSounds[activeSoundNumber].threedeedata = *s3d;
}

// How many sounds are playing now.
unsigned int SoundNumActiveVoices()
{
	int i = Sound_MaxActive_HW;
	int num_active = 0;

	while(i-- > 0)
	{
		if(ActiveSounds[i].soundIndex != SID_NOSOUND)
		{
			num_active++;
		}
	}

	return num_active;
}

/* Patrick 5/6/97 -------------------------------------------------------------
  Internal support functions
  ----------------------------------------------------------------------------*/
static int FindFreeActiveSound(unsigned int min, unsigned int max)
{
	for (unsigned int i = min; (i < max); i++) 
	{
		if (ActiveSounds[i].soundIndex == SID_NOSOUND) return i;
	}
	return SOUND_NOACTIVEINDEX;
}

// Finds a playing sound within a range of the table with a lower priority than the one given, or SOUND_NOACTIVEINDEX if there is none.
static int FindLowerPriorityActiveSound(ACTIVESOUNDPRIORITY testPriority, unsigned int min, unsigned int max)
{
	for(unsigned int i = min; (i < max); i++) 
	{
		if((ActiveSounds[i].soundIndex != SID_NOSOUND)&&
		   (ActiveSounds[i].priority < testPriority)) return i;
	}
	return SOUND_NOACTIVEINDEX;
}



#include "savegame.h"
#include "save_checks.h"

// Finds the sound a save block names: the sound at the given index if it has that name, otherwise by its name. SID_NOSOUND if there is none.
static SOUNDINDEX GetSoundIndexFromNameAndIndex(const SaveName &name,SOUNDINDEX index);

// A sound's state as it is kept in a save: the header, the length of the sound's file name, which sound, priority, volume, pitch, flags, 3D data and position. The name follows the block, and the block's size is part of the format.
typedef struct sound_save_block
{
	SAVE_BLOCK_HEADER header;

	int fileNameLength;

	SOUNDINDEX soundIndex;
	ACTIVESOUNDPRIORITY priority;
	int volume;
	int	pitch;
	unsigned int loop :1;
	unsigned int threedee :1;
	unsigned int paused :1;
	unsigned int marine_ignore	:1;
	unsigned int reverb_off :1;
	unsigned int externalRef :1;
	SOUND3DDATA threedeedata;
	int position;
}SOUND_SAVE_BLOCK;   // the name the game uses for it
static_assert(sizeof(SOUND_SAVE_BLOCK) == 68, "SOUND_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");

//defines for load/save macros
#define SAVELOAD_BLOCK block
#define SAVELOAD_BEHAV sound

// Reads a sound's state from the next block of the save, if it is a sound state block: checks its size and name and, for a 3D sound, that its place and speed are in the level, and starts the saved sound again with its saved volume, pitch, position and flags, giving its handle in soundHandle.
void Load_SoundState(int* soundHandle)
{
	SOUND_SAVE_BLOCK* block;
	SaveName name = { 0, 0 };
	SOUNDINDEX soundIndex;

	if(!soundHandle) return;
	block = (SOUND_SAVE_BLOCK*)GetNextBlockIfOfType(SaveBlock_SoundState);
	if(!block) return ;

	//stop the current sound
	if(*soundHandle == SOUND_NOACTIVEINDEX)
	{
		Sound_Stop(*soundHandle);
	}

	//a handle with no sound playing is saved as a bare header: nothing to start again, and it is no refusal (save_checks.h: Save_SoundBlockHoldsNoSound)
	if(Save_SoundBlockHoldsNoSound(block->header.size, (int)sizeof(SAVE_BLOCK_HEADER))) return;

	//check the size, and take the name with its length (save_checks.h: Save_TakeNameFillingBlock)
	if(!Save_TakeNameFillingBlock(block->header.size, sizeof(*block), &block->fileNameLength, (const char*)(block+1), &name)) return;

	soundIndex = GetSoundIndexFromNameAndIndex(name, block->soundIndex);
	if(soundIndex==SID_NOSOUND) return;

	//THE LEVEL'S REACH (save_checks.h; added 2026-11-30 for the AvP port): a sound in the world has a place and a speed,
	//held to the level; one past it isn't played, and is counted
	if(block->threedee && (!Save_PlaceIsInTheLevel(&block->threedeedata.position) || !Save_SpeedIsReal(&block->threedeedata.velocity)))
	{
		Save_NoteRefused("a place");
		return;
	}

	{
		char playOptions[20]="evpP";

		if(block->loop) strcat(playOptions,"l");
		if(block->marine_ignore) strcat(playOptions,"m");
		if(block->reverb_off) strcat(playOptions,"r");
		if(block->priority == ASP_Maximum) strcat(playOptions,"h");

		if(block->threedee)
		{
			strcat(playOptions,"n");
			Sound_Play(soundIndex,playOptions,soundHandle,block->volume,block->pitch,block->position,&block->threedeedata);
		}
		else
		{
			Sound_Play(soundIndex,playOptions,soundHandle,block->volume,block->pitch,block->position);
		}
	}
}


// Writes a sound's state into the save: a bare header when the handle says no sound is playing, otherwise the block with the sound's file name after it.
void Save_SoundState(int* soundHandle)
{
	if(!soundHandle)
		return;

	if(*soundHandle == SOUND_NOACTIVEINDEX)
	{
		SAVE_BLOCK_HEADER* header;
		GET_SAVE_BLOCK_POINTER(SAVE_BLOCK_HEADER, header);

		//fill in the header
		header->size = sizeof(*header);
		header->type = SaveBlock_SoundState;
	}
	else
	{
		ACTIVESOUNDSAMPLE* sound = &ActiveSounds[*soundHandle];
		
		SOUND_SAVE_BLOCK* block;
		const char* name = GameSounds[sound->soundIndex].wavName.c_str();
		int name_length = strlen(name) + 1;

		block = static_cast<SOUND_SAVE_BLOCK*>(GetPointerForSaveBlock(sizeof(*block)+name_length));

		//fill in the header
		block->header.size = sizeof(*block) + name_length;
		block->header.type = SaveBlock_SoundState;

		COPYELEMENT_SAVE(soundIndex)
		COPYELEMENT_SAVE(priority)
		COPYELEMENT_SAVE(volume)
		COPYELEMENT_SAVE(pitch)
		COPYELEMENT_SAVE(loop)
		COPYELEMENT_SAVE(threedee)
		COPYELEMENT_SAVE(paused)
		COPYELEMENT_SAVE(marine_ignore)
		COPYELEMENT_SAVE(reverb_off)
		COPYELEMENT_SAVE(threedeedata)
		block->externalRef = 1;

		block->position = 0;
		block->fileNameLength = name_length;

		//the volume in the active sound list is scaled differently from the volume used
		//by Sound_Play
		block->volume<<=7;
		block->volume/=VOLUME_PLAT2DSCALE;
		
		if (CheckSoundBufferIsValid(sound)) {
			GetBufferCurrentPosition(sound, &block->position);
		}
		else {
			block->position = 0;
		}

		strcpy((char*)(block+1),name);
	}
}

// Reads the state of a sound that had no handle outside it, from a save block: checks it as Load_SoundState does, leaves out one that needs a handle, and starts it again.
void Load_SoundState_NoRef(SAVE_BLOCK_HEADER* header)
{
	SOUND_SAVE_BLOCK* block = (SOUND_SAVE_BLOCK*) header;
	SaveName name = { 0, 0 };
	SOUNDINDEX soundIndex;

	//check the size, and take the name with its length (save_checks.h: Save_TakeNameFillingBlock)
	if(!Save_TakeNameFillingBlock(block->header.size, sizeof(*block), &block->fileNameLength, (const char*)(block+1), &name)) return;

	//only load if the sound doesn't require an external reference
	if(block->externalRef) return;

	
	soundIndex = GetSoundIndexFromNameAndIndex(name, block->soundIndex);
	if(soundIndex==SID_NOSOUND) return;

	//THE LEVEL'S REACH (save_checks.h; added 2026-11-30 for the AvP port): a sound in the world has a place and a speed,
	//held to the level; one past it isn't played, and is counted
	if(block->threedee && (!Save_PlaceIsInTheLevel(&block->threedeedata.position) || !Save_SpeedIsReal(&block->threedeedata.velocity)))
	{
		Save_NoteRefused("a place");
		return;
	}

	{
		char playOptions[20]="vpP";

		if(block->marine_ignore) strcat(playOptions,"m");
		if(block->reverb_off) strcat(playOptions,"r");
		if(block->priority == ASP_Maximum) strcat(playOptions,"h");

		if(block->threedee)
		{
			strcat(playOptions,"n");
			Sound_Play(soundIndex,playOptions,block->volume,block->pitch,block->position,&block->threedeedata);
		}
		else
		{
			Sound_Play(soundIndex,playOptions,block->volume,block->pitch,block->position);
		}
	}
}

// Writes into the save the state of every playing sound that has no handle outside it.
void Save_SoundsWithNoReference()
{
	int i;

	for(i=0;i<SOUND_MAXACTIVE;i++)
	{
		if(ActiveSounds[i].soundIndex != SID_NOSOUND)
		{
			if(!ActiveSounds[i].externalRef)
			{
				ACTIVESOUNDSAMPLE* sound = &ActiveSounds[i];
				SOUND_SAVE_BLOCK* block;

				const char* name = GameSounds[sound->soundIndex].wavName.c_str();
				int name_length = strlen(name) + 1;

				block = static_cast<SOUND_SAVE_BLOCK*>(GetPointerForSaveBlock(sizeof(*block)+name_length));

				//fill in the header
				block->header.size = sizeof(*block) + name_length;
				block->header.type = SaveBlock_SoundState;
				

				COPYELEMENT_SAVE(soundIndex)
				COPYELEMENT_SAVE(priority)
				COPYELEMENT_SAVE(volume)
				COPYELEMENT_SAVE(pitch)
				COPYELEMENT_SAVE(loop)
				COPYELEMENT_SAVE(threedee)
				COPYELEMENT_SAVE(paused)
				COPYELEMENT_SAVE(marine_ignore)
				COPYELEMENT_SAVE(reverb_off)
				COPYELEMENT_SAVE(threedeedata)
				block->externalRef = 0;

				block->position = 0;
				block->fileNameLength = name_length;

				//the volume in the active sound list is scaled differently from the volume used
				//by Sound_Play
				block->volume<<=7;
				block->volume/=VOLUME_PLAT2DSCALE;

				if (CheckSoundBufferIsValid(sound)) {
					GetBufferCurrentPosition(sound, &block->position);
				}
				else {
					block->position = 0;
				}

				strcpy((char*)(block+1),name);
			}
		}
	}
}


// The sound a saved name means: the one the save says it was, if that one has the name, else the first loaded one that has it. The name is compared by its length
// (SaveName_Is), as a name out of a save always is (save_checks.h), and never read as a string.
static SOUNDINDEX GetSoundIndexFromNameAndIndex(const SaveName &name, SOUNDINDEX index)
{
	if (index >= 0 && index < SID_MAXIMUM)
	{
		if (GameSounds[index].loaded)
		{
			if (SaveName_Is(name, GameSounds[index].wavName.c_str())) return index;
		}
	}

	for (int i = 0; i < SID_MAXIMUM;i++)
	{
		if (GameSounds[i].loaded)
		{
			if (SaveName_Is(name, GameSounds[i].wavName.c_str())) return (SOUNDINDEX) i;
		}
	}
	return SID_NOSOUND;
}
