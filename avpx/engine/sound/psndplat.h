/* Patrick 5/6/97 -------------------------------------------------------------
  AvP platform specific sound management header:
  Support for sample and CDDA sounds.
  ----------------------------------------------------------------------------*/
// AvP port by Barry Duncan.
// Modified 2026-11-05 for the AvP port:
//   took out what was only for the XAudio2 sound backend, which nothing has built since OpenAL replaced it
// Modified 2026-11-08 for the AvP port:
//   sndSource moved, as it was, to openal_shared.h, which the sound streams' own file shares
#ifndef PSNDPLAT_H
#define PSNDPLAT_H

#ifdef USE_OPENAL
#include <AL/al.h>
#include "openal_shared.h"
#endif

#include "psnd.h"

/* Patrick 10/6/97 -------------------------------------------------------------
  SAMPLE SUPPORT
  ----------------------------------------------------------------------------*/

/* Patrick 5/6/97 -------------------------------------------------------------
  Data structure for a loaded sound.  The first four fields must be included 
  for all platforms. 
  ----------------------------------------------------------------------------*/
// A loaded sound: whether it is loaded, how many of it are playing, its volume and pitch, whether it is for 3D, its samples and OpenAL buffer, its flags, its base frequency, the name of its file and its length.
typedef struct soundsampledata
{
  	int loaded;
	int activeInstances;
	int volume;
	int pitch;

	bool is3D;

#ifdef _XBOX
	LPDIRECTSOUNDBUFFER dsBufferP;
#endif

#ifdef USE_OPENAL
	uint8_t *audioBuffer;
	ALuint  buffer;
#endif

	uint32_t flags;
	int dsFrequency;
	std::string wavName;

	fixed_t length; // time in fixed point seconds

	// constructor
	soundsampledata()
	{
		loaded = 0;
		activeInstances = 0;
		volume = 0;
		pitch = 0;
		is3D = false;

		#ifdef _XBOX
			dsBufferP = NULL;
		#endif

		#ifdef USE_OPENAL
			audioBuffer = NULL;
			buffer = 0;
		#endif

		flags = 0;
		dsFrequency = 0;
		length = 0;
	}
	
}SOUNDSAMPLEDATA;   // the name the game uses for it

/* Defines for the flags. */
#define SAMPLE_IN_HW	0x00000001
#define SAMPLE_IN_SW	0x00000002
#define SAMPLE_IN_3D	0x00000004

/* Patrick 5/6/97 -------------------------------------------------------------
  Data structure for a playing (active) sound. The first eight fields must be
  included for all platforms.
  ----------------------------------------------------------------------------*/
// A playing sound: which sound it is, its priority, volume and pitch, the number outside that is told when it ends, whether it loops, is 3D, is paused, is ignored by marines or has no reverb, its 3D data, and its OpenAL source and buffer.
typedef struct activesoundsample
{
	SOUNDINDEX soundIndex;
	ACTIVESOUNDPRIORITY priority;
	int volume;
	int	pitch;
	int *externalRef;
	bool is3D;
	unsigned int loop :1;
	unsigned int threedee :1;
	unsigned int paused :1;
	unsigned int marine_ignore	:1;
	unsigned int reverb_off :1;
	SOUND3DDATA threedeedata;

#ifdef _XBOX
	LPDIRECTSOUNDBUFFER dsBufferP;
	LPDIRECTSOUND3DBUFFER ds3DBufferP;
#endif

#ifdef USE_OPENAL
	uint8_t *audioBuffer;
	sndSource *source;
	ALuint buffer;
#endif

	// constructor
	activesoundsample()
	{
		soundIndex = SID_NOSOUND;
		priority = ASP_Minimum;
		externalRef = 0;
		is3D = false;

		#ifdef _XBOX
			dsBufferP   = NULL;
			ds3DBufferP = NULL;
		#endif

		#ifdef USE_OPENAL
			audioBuffer = NULL;
			source = NULL;
			buffer = 0;
		#endif
	}

}ACTIVESOUNDSAMPLE;   // the name the game uses for it

/* Patrick 5/6/97 -------------------------------------------------------------
  Data structures for WAV headers and chuncks
  ----------------------------------------------------------------------------*/
// A chunk's header in a WAV file: its four-letter name and its length.
typedef struct pwavchunkheader
{
	char chunkName[4];
	int chunkLength;
} PWAVCHUNKHEADER;   // the name the game uses for it

// The type at the start of a WAV file's RIFF header.
typedef struct pwavriffheader
{
	char type[4];
} PWAVRIFFHEADER;   // the name the game uses for it

// Puts a loaded sound's pitch within the platform's range and, when it is not the default pitch, moves the sound's base frequency by that pitch. It cannot be put on a source yet, because a source is only given at play time.
void InitialiseBaseFrequency(SOUNDINDEX soundNum);
// Loads a WAV file as the sound of a number: opens the file, checks the header against what the game plays and against the file's own bytes before any memory is asked for, and reads the samples. 0 if it could not.
int LoadWavFile(int soundNum, const std::string &fileName);

/* Patrick 5/6/97 -------------------------------------------------------------
  Start and EndSoundSys: does any platform operations required to initialise
  and exit the sound system
  ----------------------------------------------------------------------------*/
extern int PlatStartSoundSys(void);
// Ends the sound: removes every sound, has every stream let go of its source, releases the sources, and closes OpenAL.
extern void PlatEndSoundSys(void);
/* Patrick 5/6/97 -------------------------------------------------------------
  Sets the global volume, and returns true (1) if successful, or false (0) 
  otherwise.
  ----------------------------------------------------------------------------*/
extern int PlatChangeGlobalVolume(int volume);
/* Patrick 5/6/97 -------------------------------------------------------------
  Play a sound: does platform operations required to create and play a new
  sound from the active sound data for the given sound. This function must
  also perform any neccessary operations that may be required to initilaise
  a sounds volume, pitch, or 3d attributes.
  PlatStartSoundSys returns true (1) if successful, or false (0) otherwise.
  ----------------------------------------------------------------------------*/
extern int PlatPlaySound(int activeIndex);
/* Patrick 5/6/97 -------------------------------------------------------------
  Stop a sound: Any platform operations required for stopping a sound. returns 
  true (1) if successful, or SOUND_PLATFORMERROR (-1) otherwise.
  ----------------------------------------------------------------------------*/
extern void PlatStopSound(int activeIndex);
/* Patrick 5/6/97 -------------------------------------------------------------
 The following perform the required platform operations for changing volume,
 and pitch for a playing sound. All return true (1) if successful, or 
 SOUND_PLATFORMERROR (-1) otherwise.
  ----------------------------------------------------------------------------*/
extern int PlatChangeSoundVolume(int activeIndex, int volume);
// Changes a playing sound's pitch: works out the new frequency from the sound's base frequency and its loaded pitch, and sets the source's pitch from it. A sound with no source is left alone.
extern int PlatChangeSoundPitch(int activeIndex, int pitch);
/* Patrick 5/6/97 -------------------------------------------------------------
 The following function performs the neccessary operations required for a 3d 
 sound (eg volume, pan). Return true (1) if successful, or SOUND_PLATFORMERROR 
 (-1) otherwise.
  ----------------------------------------------------------------------------*/
extern int PlatDo3dSound(int activeIndex);
/* Patrick 5/6/97 -------------------------------------------------------------
	Return true (1) if the sound has stopped, false (0) if it is still playing
	or SOUND_PLATFORMERROR (-1) otherwise.
  ----------------------------------------------------------------------------*/
extern int PlatSoundHasStopped(int activeIndex);
/* Patrick 5/6/97 -------------------------------------------------------------
  Performs any platform specific operations required to unload a game sound,
  wile the sound system is exiting
  ----------------------------------------------------------------------------*/
extern void PlatUnloadGameSound(SOUNDINDEX index);

/* Davew 23/7/98 --------------------------------------------------------------
	Update the player in the 3D sound system.
  ----------------------------------------------------------------------------*/
extern void PlatUpdatePlayer();

/* Davew 27/7/98 ---------------------------------------------------------------
	This sets the enviroment for the Listener. The first parameter is the index
	of the enviroment, the second is the reverb ratio to apply to sound (0 - 1)
	float. Negative means let the card deal with reverb.
	---------------------------------------------------------------------------*/
extern void PlatSetEnviroment(unsigned int env_index, float reverb_mix);
// How many sounds may play at once.
extern unsigned int PlatMaxHWSounds();

/* Davew 11/11/98 --------------------------------------------------------------
	Controls the use of 3DHW, by default it is used if present. Return codes
	2 means it was already in that state, 1 means to changed state sucessfully
	-1 means it failed to change state. Note these functions may well be slow.
	---------------------------------------------------------------------------*/
extern int PlatUse3DSoundHW();
// Would turn off the use of 3D sound hardware, for a console command. It does nothing and says it worked.
extern int PlatDontUse3DSoundHW();

// Moves a playing sound to a byte position in its buffer.
extern void SetBufferCurrentPosition(ACTIVESOUNDSAMPLE *activeSound, int position);
// Gives the byte position a playing sound has got to in its buffer.
extern void GetBufferCurrentPosition(ACTIVESOUNDSAMPLE *activeSound, int *position);
// Whether a playing sound has a source to play on.
bool CheckSoundBufferIsValid(ACTIVESOUNDSAMPLE *activeSound);

/* Patrick 5/6/97 -------------------------------------------------------------
  Defines for max number of sounds, and instances of sounds, allowed;
  also maximum and minimum volume, pitch, and pan values for platform.
  ----------------------------------------------------------------------------*/
#define SOUND_MAXACTIVE			(120)
#define SOUND_MAXACTIVE_SW		(20)
#define SOUND_MAXINSTANCES		(20)
#define SOUND_MAXSIZE 			(250000)	/* biggest sample we will allow to be loaded */

#define SOUND_DEACTIVATERANGE (10000 * GlobalScale)

#define VOLUME_MAXPLAT			(0)			/* attenuation values, in db's */
#define VOLUME_MINPLAT			(-10000)
#define VOLUME_PLAT2DSCALE		(96)		/* in 128ths of the original volume */

/* frequency values are those accepted by ds. Pitch is measured in semi-tones,
and is applied relative to the loaded frequency of the sound */
#define FREQUENCY_MAXPLAT			(100000)
#define FREQUENCY_MINPLAT			(100)
#define PITCH_MAXPLAT				(6144)
#define PITCH_MINPLAT				(-6144)
#define PITCH_DEFAULTPLAT			(0)

#define PAN_MAXPLAT					(1200)
#define PAN_MINPLAT					(-1200)
#define PAN_3DDAMPDISTANCE			(1000)

/* NB ds supports pan +- 10000: */

/* Patrick 5/6/97 -------------------------------------------------------------
  Defines for 3D attenuation:
  Volume attenuation is per metre, in global volume units, as defined by 
  VOLUME_MAX and VOLUME_MIN in psnd.h
  Pan attenuation is per 180/2048 degrees, in platform units as defined above
  by PAN_MAXPLAT and PAN_MINPLAT (ie panattenuation*(1024)<=PAN_MAXPLAT), 
  assuming symetrical range.
  ----------------------------------------------------------------------------*/
#define VOLUME_3DATTENUATION	(4)

/* Patrick 5/6/97 -------------------------------------------------------------
  Global references to sound management data areas, and blank instances of data
  structures storted in those areas    
  ----------------------------------------------------------------------------*/
extern SOUNDSAMPLEDATA GameSounds[];
// The table of playing sounds, SOUND_MAXACTIVE places.
extern ACTIVESOUNDSAMPLE ActiveSounds[];
// An empty loaded-sound record, to put in a place when its sound is removed.
extern SOUNDSAMPLEDATA BlankGameSound;
// An empty playing-sound record, to put in a place when its sound ends.
extern ACTIVESOUNDSAMPLE BlankActiveSound;

// Works out again the frequency of every playing sound, when sound is on.
void UpdateSoundFrequencies(void);

#endif
