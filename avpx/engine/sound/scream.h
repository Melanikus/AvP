#ifndef scream_h
#define scream_h 1

// The kinds of sound a marine's voice makes.
typedef enum sound_category {
	SC_Angry=0,
	SC_Panic,
	SC_Pain,
	SC_Death,
	SC_Surprise,
	SC_Oooph,
	SC_OnFire,
	SC_Electrocution,
	SC_Sobbing,
	SC_Acid,
	SC_Facehugged,
	SC_PC_OnFire,
	SC_Taunt,
	SC_Falling,
	SC_Jump,
} SOUND_CATERGORY;   // the name the game uses for it, spelt as it has always been

// The kinds of sound an alien makes.
typedef enum alien_sound_category
{
	ASC_TailSound,
	ASC_Swipe,
	ASC_Scream_Hurt,
	ASC_Scream_Dying,
	ASC_Scream_General,
	ASC_Taunt,
	ASC_LimbLoss,
	ASC_Death,
	ASC_PC_OnFire,
}ALIEN_SOUND_CATEGORY;   // the name the game uses for it

// The kinds of sound a Predator makes.
typedef enum predator_sound_category
{
	PSC_Swipe,
	PSC_Scream_Hurt,
	PSC_Scream_Dying,
	PSC_Scream_General,
	PSC_Taunt,
	PSC_Acid,
	PSC_Facehugged,
	PSC_PC_OnFire,
	PSC_Jump,
	PSC_Medicomp_Special,
}PREDATOR_SOUND_CATEGORY;   // the name the game uses for it

// The kinds of sound the Queen makes.
typedef enum queen_sound_category
{
	QSC_Hiss,
	QSC_Scream_Hurt,

	QSC_Object_Bounce, //not actually used by the queen , but only occurs in queen's level
}QUEEN_SOUND_CATEGORY;   // the name the game uses for it

// Lets go of the voices of all four kinds of character.
void UnloadScreamSounds();

// Loads the marines' voices.
void LoadMarineScreamSounds();
// Loads the aliens' voices.
void LoadAlienScreamSounds();
// Loads the Predators' voices.
void LoadPredatorScreamSounds();
// Loads the Queen's voices.
void LoadQueenScreamSounds();

// Plays a marine's voice of a kind (VoiceType, one of the file's voice types; SoundCategory, one of the kinds in SOUND_CATERGORY) with a pitch shift, at a place, unless the external reference says a sound is already playing.
void PlayMarineScream(int VoiceType,int SoundCategory,int PitchShift,int* ExternalRef,VECTORCH* Location);
// Plays an alien's sound of a kind, as PlayMarineScream does.
void PlayAlienSound(int VoiceType,int SoundCategory,int PitchShift,int* ExternalRef,VECTORCH* Location);
// Plays a Predator's sound of a kind, as PlayMarineScream does.
void PlayPredatorSound(int VoiceType,int SoundCategory,int PitchShift,int* ExternalRef,VECTORCH* Location);
// Plays the Queen's sound of a kind, as PlayMarineScream does.
void PlayQueenSound(int VoiceType,int SoundCategory,int PitchShift,int* ExternalRef,VECTORCH* Location);

#endif
