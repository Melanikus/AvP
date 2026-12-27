// Modified 2026-11-06 for the AvP port: reads the new guns' sounds from their own small file, and gives the shotgun its own firing sound.
//   and the revolver's shot makes its sound
/* Patrick 5/6/97 -------------------------------------------------------------
  AvP Project sound source
  ----------------------------------------------------------------------------*/
// AvP port by Barry Duncan.
// Modified 2026-11-04 for the AvP port:
//   a sound bank that cannot be opened, or that has no end mark, no longer makes the game hang
// Modified 2026-11-06 for the AvP port:
//   a sound in the bank that can't be read isn't counted as loaded, so the game tries that sound's own WAV file
#include "3dc.h"
#include "logstring.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "gameplat.h"
#include "bh_types.h"
#include "inventory.h"
#include "weapons.h"
#include "psnd.h"
#include "psndplat.h"
#include "menus.h"
#include "scream.h"
#include "io.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "dxlog.h"
#include "FileStream.h"
#include "FileStream.h"
#include "weapon_sound_bank.h"

#include <string>
#include <vector>

// Loads the next sound of a sound bank as the sound of a number (defined with the OpenAL sound code).
int ExtractWavFile(int soundNum, FileStream &fStream);

#define PRED_PISTOL_PITCH_CHANGE 300

#define CDDA_TEST       FALSE
#define CD_VOLUME_TEST  FALSE
#define SOUND_TEST_3D   FALSE

#define USE_REBSND_LOADERS  (LOAD_USING_FASTFILES||PREDATOR_DEMO||MARINE_DEMO||ALIEN_DEMO||DEATHMATCH_DEMO)
#define USE_COMMON_FLL_FILE  (LOAD_USING_FASTFILES||PREDATOR_DEMO||MARINE_DEMO||ALIEN_DEMO||DEATHMATCH_DEMO)

// A second sound folder. Nothing else in the program sets or reads it.
char * SecondSoundDir = 0;
// The folder sounds are looked for in first, as a relative path.
static const char *FirstSoundDir = "sound/";

/* Andy 9/6/97 ----------------------------------------------------------------
  Internal globals  
-----------------------------------------------------------------------------*/
int weaponHandle = SOUND_NOACTIVEINDEX;

#if 0
// Compiled out. Whether the weapon is reloading.
static int weaponReloading = 0;
// Compiled out. The handle of the background sound.
static int backgroundHandle = SOUND_NOACTIVEINDEX;
#endif
// How long is left of the reload time of the SADAR, in the game's units. When it ends the player has made a noise.
static int sadarReloadTimer = 0;
// A timer for the pitch of a weapon's sound, in the game's units. It is only used by code that is commented out.
static int weaponPitchTimer = 0;
// 1 while a weapon's one-shot sound may be played. It is 0 once it has been played, and 1 again when the weapon stops firing.
static int playOneShotWS = 1;
// The last random number a cudgel swipe used, so that the same sound is not played twice in a row.
static int oldRandomValue = -1;

#if SOUND_TEST_3D
// Compiled out. The handle of a test loop for 3D sound.
static int testLoop = SOUND_NOACTIVEINDEX;
#endif

#if CDDA_TEST
// Compiled out. Whether the test of the CD player has started.
static int doneCDDA = 0;
#endif

/* Has the player made a noise? */
int playerNoise;

/* Patrick 5/6/97 -------------------------------------------------------------
  External refernces
  ----------------------------------------------------------------------------*/
extern ACTIVESOUNDSAMPLE ActiveSounds[];

/* Patrick 5/6/97 -------------------------------------------------------------
  Function definitions 
  ----------------------------------------------------------------------------*/

/* Patrick 16/6/97 ----------------------------------------------------------------
  A.N.Other background sound management function  
------------------------------------------------------------------------------*/

// Each frame: plays the sounds that come from the player's own weapon and its state, for the weapon held and whether it is firing, reloading or idle, and notes when the player has made a noise.
void DoPlayerSounds(void)
{
	PLAYER_STATUS *playerStatusPtr;
	PLAYER_WEAPON_DATA *weaponPtr;

	#if CDDA_TEST
	if (doneCDDA == 0)
	{
		CDDA_SwitchOn();

		doneCDDA = 1;

		if (AvP.PlayerType == I_Marine) 				CDDA_Play(CDTrack1);
		else if (AvP.PlayerType == I_Predator)	CDDA_Play(CDTrack3);
		else if (AvP.PlayerType == I_Alien) 		CDDA_Play(CDTrack2);

	}
	#endif

	#if CD_VOLUME_TEST
	{
		static int CDVolume = CDDA_VOLUME_DEFAULT;

		if (!CDDA_IsPlaying()) CDDA_Play(CDTrack1);
		if (KeyboardInput[KEY_L])
		{
			CDVolume++;
			CDDA_ChangeVolume(CDVolume);
		}
		else if(KeyboardInput[KEY_K])
		{
			CDVolume--;
			CDDA_ChangeVolume(CDVolume);
		}

		int currentSetting = CDDA_GetCurrentVolumeSetting();
		textprint("CD VOL: %d \n", currentSetting);
	}
	#endif

	#if SOUND_TEST_3D
	if(testLoop == SOUND_NOACTIVEINDEX)
	{
		VECTORCH zeroLoc = {0,0,0};
		Sound_Play(SID_VISION_LOOP,"del",&zeroLoc,&testLoop);
	}
	#endif

	/* do weapon sound */
	/* access the extra data hanging off the strategy block */
	playerStatusPtr = (PLAYER_STATUS *)(Player->ObStrategyBlock->SBdataptr);
	GLOBALASSERT(playerStatusPtr);

	/* init a pointer to the weapon's data */
	weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);

	if (sadarReloadTimer)
	{
		sadarReloadTimer -= NormalFrameTime;
		if (sadarReloadTimer <= 0)
		{
			sadarReloadTimer = 0;
			playerNoise = 1;
		}
	}

	switch (weaponPtr->WeaponIDNumber)
	{
		case WEAPON_PRED_PISTOL:
		{
			if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if (weaponHandle == SOUND_NOACTIVEINDEX) 
				{
					//Sound_Play(SID_PULSE_START,"hp",-PRED_PISTOL_PITCH_CHANGE);
					//Sound_Play(SID_PULSE_LOOP,"elhp",&weaponHandle,-PRED_PISTOL_PITCH_CHANGE);	
					//weaponPitchTimer=ONE_FIXED>>3;
					Sound_Play(SID_PRED_PISTOL,"h");
					playerNoise=1;
				}
				else
				{
					//weaponPitchTimer-=NormalFrameTime;
					//if (weaponPitchTimer<=0)
					//{
					//	weaponPitchTimer=ONE_FIXED>>3;
					//	Sound_ChangePitch(weaponHandle,(FastRandom()&63)-(32+PRED_PISTOL_PITCH_CHANGE));
					//}
				}
			}
			else
			{
				//if(weaponHandle != SOUND_NOACTIVEINDEX)
				//{
		          //if (ActiveSounds[weaponHandle].soundIndex == SID_PULSE_LOOP)
		          //{
			      //    Sound_Play(SID_PULSE_END,"hp",-PRED_PISTOL_PITCH_CHANGE);
				  //	  Sound_Stop(weaponHandle);
				  //}
				//}
			}
		break;
	}

		case WEAPON_PULSERIFLE:
		{
			if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if (weaponHandle == SOUND_NOACTIVEINDEX) 
				{
					Sound_Play(SID_PULSE_START, "h");
					Sound_Play(SID_PULSE_LOOP, "elh", &weaponHandle);
					playerNoise = 1;
					weaponPitchTimer = ONE_FIXED>>3;
				}
				else
				{
					weaponPitchTimer -= NormalFrameTime;
					if (weaponPitchTimer<=0)
					{
						weaponPitchTimer = ONE_FIXED>>3;
						Sound_ChangePitch(weaponHandle, (FastRandom()&63)-32);
						playerNoise = 1;
					}
				}
			}
		else if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_SECONDARY)
		{
			if (weaponHandle == SOUND_NOACTIVEINDEX)
			{
				Sound_Play(SID_NADEFIRE, "h");
				playerNoise = 1;
			}
		}
		else
			{
				if (weaponHandle != SOUND_NOACTIVEINDEX)
				{
					Sound_Play(SID_PULSE_END,"h");
					Sound_Stop(weaponHandle);
				}
			}
		break;
	}

	case WEAPON_FLAMETHROWER:
		{
			if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if (weaponHandle == SOUND_NOACTIVEINDEX)
				{
					Sound_Play(SID_INCIN_START, "h");
					Sound_Play(SID_INCIN_LOOP, "elh", &weaponHandle);
					playerNoise = 1;
			}
		}
			else
			{
				if (weaponHandle != SOUND_NOACTIVEINDEX)
				{
					Sound_Play(SID_INCIN_END, "h");
					Sound_Stop(weaponHandle);
				}
			}
		break;
		}

	case (WEAPON_MINIGUN):
	{
		if (PlayerStatusPtr->IsAlive==0)
		{
			if (weaponHandle != SOUND_NOACTIVEINDEX)
			{
				Sound_Play(SID_MINIGUN_END, "h");
				Sound_Stop(weaponHandle);
			}
		}
		break;
	}

	case WEAPON_MYSTERYGUN:
	{
		// The M79
		if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
		{
			Sound_Play(SID_ROCKFIRE, "h");
			playerNoise = 1;
		}
		break;
	}

	case WEAPON_AUTOSHOTGUN:
	{
		if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
		{
			Sound_Play(SID_WEAPON_SHOTGUN_FIRE, "h");
			playerNoise = 1;
		}
		break;
	}

	case WEAPON_BEAMCANNON: // the revolver
	{
		if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
		{
			Sound_Play(SID_WEAPON_REVOLVER_FIRE, "h");
			playerNoise = 1;
		}
		break;
	}

	case WEAPON_MARINE_PISTOL:
	case WEAPON_TWO_PISTOLS:
	{
		if ((weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			||(weaponPtr->CurrentState == WEAPONSTATE_FIRING_SECONDARY))
		{
			Sound_Play(SID_SHOTGUN, "h");
			playerNoise = 1;
		}
		break;
	}

	case WEAPON_SADAR:
	{
		if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
		{
			Sound_Play(SID_SADAR_FIRE, "h");
			playerNoise = 1;
		}
		break;
	}

	case (WEAPON_FRISBEE_LAUNCHER):
	{
		if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
		{
			if (weaponPtr->StateTimeOutCounter == WEAPONSTATE_INITIALTIMEOUTCOUNT)
			{
				playerNoise = 1;
				if (weaponHandle == SOUND_NOACTIVEINDEX)
				{
					Sound_Play(SID_ED_SKEETERCHARGE,"eh",&weaponHandle);
				}
			}
			else
			{
				if (weaponHandle == SOUND_NOACTIVEINDEX)
				{
					playerNoise = 0;
				}
			}
		}
		else
		{
			if (weaponHandle != SOUND_NOACTIVEINDEX)
			{
				Sound_Stop(weaponHandle);
			}
		}
		break;
	}
		case WEAPON_SMARTGUN:
		{
			if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if (weaponHandle == SOUND_NOACTIVEINDEX)
				{
					unsigned int rand=FastRandom() % 3;
			if (rand == oldRandomValue) rand=(rand + 1) % 3;
			oldRandomValue = rand;
			playerNoise=1;
			switch (rand)
			{
				case 0:
				{
				Sound_Play(SID_SMART1,"ehp",&weaponHandle,(FastRandom()&255)-128);
				break;
				}
				case 1:
				{
				Sound_Play(SID_SMART2,"ehp",&weaponHandle,(FastRandom()&255)-128);
				break;
				}
				case 2:
				{
					Sound_Play(SID_SMART3,"ehp",&weaponHandle,(FastRandom()&255)-128);
					break;
				}
					default:
						{
							break;
						}
					}
				}
		}
			break;
		}

		case WEAPON_GRENADELAUNCHER:
		{
			if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if (playOneShotWS)
				{
					Sound_Play(SID_ROCKFIRE,"h");
					playerNoise=1;
					playOneShotWS = 0;
				}
			}
			else playOneShotWS = 1;
			break;
		}

		case WEAPON_PRED_WRISTBLADE:
		{
			break;
		}

		case WEAPON_ALIEN_CLAW:
		{
			break;
		}

		case WEAPON_ALIEN_GRAB:
		{
			break;
		}

		case WEAPON_PRED_RIFLE:
		{
			if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if (playOneShotWS)
				{
					Sound_Play(SID_PRED_LASER,"hp",(FastRandom()&255)-128);
					playerNoise=1;
					playOneShotWS = 0;
				}
			}
			else playOneShotWS = 1;
			break;
		}

		case WEAPON_PRED_SHOULDERCANNON:
		{
			if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if (playOneShotWS)
				{
					//Sound_Play(SID_PRED_LAUNCHER,"hp",(FastRandom()&255)-128);
					playOneShotWS = 0;
				}
			}
			else playOneShotWS = 1;
			break;
		}

		case WEAPON_PRED_DISC:
		{
			if(weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if(playOneShotWS)
				{
					Sound_Play(SID_PRED_FRISBEE,"hp",(FastRandom()&255)-128);
					playerNoise=1;
					playOneShotWS = 0;
				}
			}
			else playOneShotWS = 1;
			break;
		}

		case WEAPON_ALIEN_SPIT:
		{
			if (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
			{
				if (playOneShotWS)
				{
					Sound_Play(SID_ACID_SPRAY,"hp",(FastRandom()&255)-128);
					playerNoise=1;
					playOneShotWS = 0;
				}
			}
			else playOneShotWS = 1;
			break;
		}
		default:
		{
			break;
		}
	}
}

// The handle of the clicking noise of an empty weapon, so that it is not played again while it plays.
static int SpotEffectWeaponHandle = SOUND_NOACTIVEINDEX;
// Plays the clicking noise of a weapon with nothing to fire, for the pulse rifle, the smartgun and the Predator's spear gun. Nothing is played while a click is still playing.
void PlayWeaponClickingNoise(enum WEAPON_ID weaponIDNumber)
{
	if (SpotEffectWeaponHandle != SOUND_NOACTIVEINDEX)
		return;
	
	switch (weaponIDNumber)
	{
		// Marine weapons
		case WEAPON_PULSERIFLE:
		{
			Sound_Play(SID_PULSE_RIFLE_FIRING_EMPTY,"eh",&SpotEffectWeaponHandle);
			break;
		}
		case WEAPON_SMARTGUN:
		{
			Sound_Play(SID_NOAMMO,"eh",&SpotEffectWeaponHandle);
			break;
		}
		case WEAPON_MINIGUN:
		{
			#if 0
			Sound_Play(SID_MINIGUN_EMPTY,"eh",&SpotEffectWeaponHandle);
			#endif
			break;
		}
		// Predator weapons
		case WEAPON_PRED_RIFLE:
		{
			Sound_Play(SID_PREDATOR_SPEARGUN_EMPTY,"eh",&SpotEffectWeaponHandle);
			break;
		}

		default:
			break;
	}
}

// Plays one of four ricochet sounds, chosen from the frame time, at a place and at a random pitch.
void MakeRicochetSound(VECTORCH *position)
{
	switch (NormalFrameTime & 0x3)
	{
		case 0:
			Sound_Play(SID_RICOCH1,"pd",((FastRandom()&255)-128),position);
			break;
		case 1:
			Sound_Play(SID_RICOCH2,"pd",((FastRandom()&255)-128),position);
			break;
		case 2:
			Sound_Play(SID_RICOCH3,"pd",((FastRandom()&255)-128),position);
			break;
		case 3:
			Sound_Play(SID_RICOCH4,"pd",((FastRandom()&255)-128),position);
			break;
		default:
			break;
	}
}

// Plays the alien's swipe sound at a random pitch.
void PlayAlienSwipeSound(void)
{
	PlayAlienSound(0, ASC_Swipe,((FastRandom()&255)-128), &weaponHandle, NULL);
}

// Plays the alien's tail sound at a random pitch.
void PlayAlienTailSound(void)
{
	PlayAlienSound(0, ASC_TailSound, ((FastRandom()&255)-128), &weaponHandle, NULL);
}

// Plays the Predator's slash sound at a random pitch.
void PlayPredSlashSound(void)
{
	PlayPredatorSound(0, PSC_Swipe, ((FastRandom()&255)-128), &weaponHandle, NULL);
}

// Plays one of four swipe sounds for a cudgel, never the one played last.
void PlayCudgelSound(void)
{
	unsigned int rand=FastRandom() % 4;
	if (rand == oldRandomValue) rand = (rand + 1) % 4;
	oldRandomValue = rand;
	switch (rand)
	{
		case 0:
		{
			Sound_Play(SID_PULSE_SWIPE01,"ehp",&weaponHandle,(FastRandom()&255)-128);
			break;
		}
		case 1:
		{
			Sound_Play(SID_PULSE_SWIPE02,"ehp",&weaponHandle,(FastRandom()&255)-128);
			break;
		}
		case 2:
		{
			Sound_Play(SID_PULSE_SWIPE03,"ehp",&weaponHandle,(FastRandom()&255)-128);
			break;
		}
		case 3:
		{
			Sound_Play(SID_PULSE_SWIPE04,"ehp",&weaponHandle,(FastRandom()&255)-128);
			break;
		}
		default:
		{
			break;
		}
	}
}

// Loads a WAV file from the first sound folder as the sound of a number. 0 if it could not.
int FindAndLoadWavFile(int soundNum, const char* wavFileName)
{
	std::string fileName = FirstSoundDir;
	fileName += wavFileName;

	Util::ChangeSlashes(fileName);

	return LoadWavFile(soundNum, fileName);
}

/* Patrick 5/6/97 -------------------------------------------------------------
  Sound data loaders 
  ----------------------------------------------------------------------------*/

// The new guns' sounds. They come from a small file of their own, which also holds the mod's versions of some of the
// game's sounds. Those stay unused: only the sounds named here are taken, so everything the game already had still
// sounds the way it did.
struct NewWeaponSound
{
	const char *wavName;
	SOUNDINDEX number;
};

// The new guns' sounds taken from the mod's small sound file: the revolver's shot, the headshot, the shotgun's shot and the sniper rifle's shot.
static const NewWeaponSound kNewWeaponSounds[] =
{
	{ "Revolver_Fire.wav", SID_WEAPON_REVOLVER_FIRE },
	{ "headshot.wav", SID_WEAPON_HEADSHOT },
	{ "AutoShotgun4.wav", SID_WEAPON_SHOTGUN_FIRE },
	{ "SniperRifle_Fire.wav", SID_WEAPON_SNIPER_FIRE },
};

// The real file is under a megabyte. Anything far bigger isn't that file, so it isn't read into memory at all.
static const uint32_t kLargestNewWeaponSoundFile = 16 * 1024 * 1024;

// Without this file the game runs as normal, and the new guns are silent. A damaged file is the same: it's checked
// from end to end first, and if any part of it is wrong, none of it is used.
static void LoadNewWeaponSounds()
{
	const char *fileName = "./MelPyth/fastfile/common.ffl";

	FileStream fStream;
	if (!fStream.Open(fileName, FileStream::FileRead, FileStream::SkipFastFileCheck))
	{
		return;
	}

	const uint32_t fileSize = fStream.GetFileSize();
	if (fileSize > kLargestNewWeaponSoundFile)
	{
		LogErrorString("The new weapon sounds file is far too big, so it wasn't used");
		return;
	}

	std::vector<uint8_t> bytes(fileSize);
	if (fileSize == 0 || fStream.ReadBytes(bytes.data(), fileSize) != fileSize)
	{
		LogErrorString("The new weapon sounds file couldn't be read, so it wasn't used");
		return;
	}

	const SoundBankVerdict verdict = SoundBank_CheckWholeFile(bytes.data(), bytes.size(), NULL);
	if (verdict != SOUND_BANK_REACHED_THE_END_MARK)
	{
		LogErrorString("The new weapon sounds file is damaged, so it wasn't used. Reason number " + std::to_string((int)verdict));
		return;
	}

	size_t at = 0;
	SoundBankEntry entry;
	while (SoundBank_ReadEntry(bytes.data(), bytes.size(), at, &entry) == SOUND_BANK_ENTRY_IS_GOOD)
	{
		const std::string name(reinterpret_cast<const char *>(bytes.data()) + entry.nameAt, entry.nameLength);

		for (const NewWeaponSound &wanted : kNewWeaponSounds)
		{
			if (_stricmp(name.c_str(), wanted.wavName) != 0)
			{
				continue;
			}

			// A number already holding a sound is left alone
			if (GameSounds[wanted.number].loaded)
			{
				continue;
			}

			fStream.Seek(entry.nameAt, FileStream::SeekStart);
			if (!ExtractWavFile(wanted.number, fStream))
			{
				continue;
			}

			GameSounds[wanted.number].loaded = 1;
			GameSounds[wanted.number].activeInstances = 0;
			GameSounds[wanted.number].volume = VOLUME_DEFAULT;
			GameSounds[wanted.number].pitch = entry.pitch;
			InitialiseBaseFrequency(wanted.number);
		}

		at = entry.nextEntryAt;
	}
}

// Loads the game's sounds from its sound bank, common.ffl, when sound is on: for each sound in the bank its number and pitch, then the WAV. A bank that is cut short ends the loop, and a sound that cannot be read is left unloaded. After them the new weapon sounds are loaded.
void LoadSounds(char *soundDirectory)
{
	int soundIndex;
	int8_t pitch;

	LOCALASSERT(soundDirectory);

	/* first check that sound has initialised and is turned on */
	if (!SoundSys_IsOn())
		return;

	char filename[MAX_PATH];

#if ALIEN_DEMO
	strcpy(filename, "./alienfastfile");
#else
	strcpy(filename, "./fastfile");
#endif
	strcat(filename, "/common.ffl");

	FileStream fStream;
	fStream.Open(filename, FileStream::FileRead, FileStream::SkipFastFileCheck);

	// without the sound bank there is nothing to load here
	if (!fStream.IsGood())
	{
		LogErrorString(std::string("LoadSounds - cannot open the sound bank: ") + filename);
		return;
	}

	soundIndex = fStream.GetByte();
	pitch      = fStream.GetByte();

	// the bank finishes with an end mark, but a damaged one may not have it, so stop at the end of the file as well
	while (((soundIndex != 0xff) || (pitch != -1)) && !fStream.RanOutOfData())
	{
		if ((soundIndex < 0) || (soundIndex >= SID_MAXIMUM))
		{
			/* invalid sound number */
			LOCALASSERT("Invalid Sound Index"==0);
		}
		if (GameSounds[soundIndex].loaded)
		{
			/* Duplicate game sound loaded */
			LOCALASSERT("Duplicate game sound loaded"==0);
		}

		// A sound that can't be read isn't loaded. It had already read this sound's name, and a name left here would make GetSound take this for a loaded sound, and it would stay silent
		// instead of trying the WAV on its own. The loop's own test ends a bank that's cut short.
		if (!ExtractWavFile(soundIndex, fStream))
		{
			GameSounds[soundIndex].wavName.clear();
			soundIndex = fStream.GetByte();
			pitch      = fStream.GetByte();
			continue;
		}

		GameSounds[soundIndex].loaded = 1;
		GameSounds[soundIndex].activeInstances = 0;
		GameSounds[soundIndex].volume = VOLUME_DEFAULT;

		/* pitch offset is in semitones: need to convert to 1/128ths */
		GameSounds[soundIndex].pitch = pitch;

		InitialiseBaseFrequency(static_cast<enum soundindex>(soundIndex));
		soundIndex = fStream.GetByte();
		pitch      = fStream.GetByte();
	}

	// After the game's own sounds, so that the game's own always win
	LoadNewWeaponSounds();
}
