// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   added UserProfileNameIsSafe
#ifndef _avp_user_profile_h_
#define _avp_user_profile_h_ 1

#include "user_io.h"
#include "env_info.h"
#include "game_statistics.h"
#include "detaillevels.h"
/* KJL 14:17:41 10/12/98 - User profile

	Structures that contains the information required by the single player game

	e.g. which levels have been played, which difficulty levels etc.

 */
#define MAX_NO_OF_USERS 4

#define MAX_SIZE_OF_USERS_NAME 15

// How well the player has done a level, kept in the profile: never, easy, medium or hard.
enum AVP_DIFFICULTY_LEVEL_ID
{
	AVP_DIFFICULTY_LEVEL_NONE,
	/* the 'none' difficulty level setting can be used to indicate that
	a level has never been completed */

	AVP_DIFFICULTY_LEVEL_EASY,
	AVP_DIFFICULTY_LEVEL_MEDIUM,
	AVP_DIFFICULTY_LEVEL_HARD,
};

// The cheats a profile can earn, one place each in its CheatMode list; MAX_NUMBER_OF_CHEATMODES counts them, and CHEATMODE_NONACTIVE is none in use.
enum CHEATMODE_ID
{
	CHEATMODE_PIGSTICKING,
	CHEATMODE_SLUGTRAIL,
	CHEATMODE_SNIPERMUNCH,
	CHEATMODE_TERROR,
	CHEATMODE_SUPERGORE,
	CHEATMODE_GRENADE,
	CHEATMODE_MIRROR,
	CHEATMODE_PIPECLEANER,
	CHEATMODE_DISCOINFERNO,
	CHEATMODE_TRIPTASTIC,
	CHEATMODE_MOTIONBLUR,
	CHEATMODE_UNDERWATER,
	CHEATMODE_JOHNWOO,
	CHEATMODE_WARPSPEED,
	CHEATMODE_LANDOFTHEGIANTS,
	CHEATMODE_IMPOSSIBLEMISSION,
	CHEATMODE_RAINBOWBLOOD,
	CHEATMODE_TICKERTAPE,
	CHEATMODE_NAUSEA,
	CHEATMODE_FREEFALL,
	CHEATMODE_BALLSOFFIRE,

	MAX_NUMBER_OF_CHEATMODES,

	CHEATMODE_NONACTIVE// leave me at the end!
};

/* Putting this here to get the definition of the cheat enum. */
typedef struct {
	AvP_GameStats_Stored StatTargets;
	enum CHEATMODE_ID CheatModeToActivate;
} AvP_Level_Target_Desc;
static_assert(sizeof(AvP_Level_Target_Desc) == 260, "AvP_Level_Target_Desc is kept in a file or sent over the network: its size is part of the format");

// A user profile as its .prf file holds it, byte for byte: the name, when it was last used, the levels done and at what difficulty, the cheats earned, and the player's settings and personal bests.
typedef struct
{
	char Name[MAX_SIZE_OF_USERS_NAME+1];

	SYSTEMTIME TimeLastUpdated;
	FILETIME FileTime;

	/* KJL 15:14:12 10/12/98 - array to hold level completion data
	3 species, pad out to 16 levels each */
	char LevelCompleted[3][16];

	unsigned char CheatMode[32];
	unsigned char GammaSetting;
	unsigned char AutoWeaponChangeDisabled : 1;
	unsigned char SpareBits : 7; //not used
	char Padding[74];

	int MusicVolume;

	char MultiplayerCallsign[16];

	int FmvSoundVolume;
	int EffectsSoundVolume;
	int MoviesAreActive;
	int IntroOutroMoviesAreActive;

	MENU_DETAIL_LEVEL_OPTIONS DetailLevelSettings;

	PLAYER_INPUT_CONFIGURATION MarineInputPrimaryConfig;
	PLAYER_INPUT_CONFIGURATION MarineInputSecondaryConfig;
	PLAYER_INPUT_CONFIGURATION AlienInputPrimaryConfig;
	PLAYER_INPUT_CONFIGURATION AlienInputSecondaryConfig;
	PLAYER_INPUT_CONFIGURATION PredatorInputPrimaryConfig;
	PLAYER_INPUT_CONFIGURATION PredatorInputSecondaryConfig;
	CONTROL_METHODS ControlMethods;
	JOYSTICK_CONTROL_METHODS JoystickControlMethods;

	/* This feels a bit bloaty. */
	AvP_GameStats_Stored PersonalBests[I_MaxDifficulties][AVP_ENVIRONMENT_END_OF_LIST];
	/* Yes, it contains impossible!  So sue me! */

} AVP_USER_PROFILE;
static_assert(sizeof(AVP_USER_PROFILE) == 44556, "AVP_USER_PROFILE is kept in a file or sent over the network: its size is part of the format");



#define SUPERGORE_MODE				(CheatMode_Active == CHEATMODE_SUPERGORE)
#define SLUGTRAIL_MODE				(CheatMode_Active == CHEATMODE_SLUGTRAIL)
#define TERROR_MODE					(CheatMode_Active == CHEATMODE_TERROR)
#define GRENADE_MODE				(CheatMode_Active == CHEATMODE_GRENADE)
#define PIGSTICKING_MODE			(CheatMode_Active == CHEATMODE_PIGSTICKING)
#define SNIPERMUNCH_MODE			(CheatMode_Active == CHEATMODE_SNIPERMUNCH)
#define MIRROR_CHEATMODE 			(CheatMode_Active == CHEATMODE_MIRROR)
#define PIPECLEANER_CHEATMODE 		(CheatMode_Active == CHEATMODE_PIPECLEANER)
#define DISCOINFERNO_CHEATMODE 		(CheatMode_Active == CHEATMODE_DISCOINFERNO)
#define TRIPTASTIC_CHEATMODE 		(CheatMode_Active == CHEATMODE_TRIPTASTIC)
#define MOTIONBLUR_CHEATMODE 		(CheatMode_Active == CHEATMODE_MOTIONBLUR)
#define UNDERWATER_CHEATMODE 		(CheatMode_Active == CHEATMODE_UNDERWATER)
#define JOHNWOO_CHEATMODE			(CheatMode_Active == CHEATMODE_JOHNWOO)
#define WARPSPEED_CHEATMODE			(CheatMode_Active == CHEATMODE_WARPSPEED)
#define LANDOFTHEGIANTS_CHEATMODE	(CheatMode_Active == CHEATMODE_LANDOFTHEGIANTS)
#define IMPOSSIBLEMISSION_CHEATMODE	(CheatMode_Active == CHEATMODE_IMPOSSIBLEMISSION)
#define RAINBOWBLOOD_CHEATMODE		(CheatMode_Active == CHEATMODE_RAINBOWBLOOD)
#define TICKERTAPE_CHEATMODE		(CheatMode_Active == CHEATMODE_TICKERTAPE)
#define NAUSEA_CHEATMODE			(CheatMode_Active == CHEATMODE_NAUSEA)
#define FREEFALL_CHEATMODE			(CheatMode_Active == CHEATMODE_FREEFALL)
#define BALLSOFFIRE_CHEATMODE		(CheatMode_Active == CHEATMODE_BALLSOFFIRE)


/* e.g. to access a cheat mode

	if (UserProfilePtr->CheatMode[CHEATMODE_PIGSTICKING]&CHEATMODE_IS_ACTIVE)
	{
		...
	}
*/

#define USER_PROFILES_PATH "User_Profiles/"
#define USER_PROFILES_WILDCARD_NAME "User_Profiles/*.prf"
#define USER_PROFILES_SUFFIX ".prf"

extern void ExamineSavedUserProfiles(void);   // reads the profiles again from the User_Profiles folder, and adds the New Profile entry, with the default settings, for making a new one
extern int NumberOfUserProfiles(void);   // how many profiles there are (the New Profile entry isn't counted)
extern AVP_USER_PROFILE *GetFirstUserProfile(void);   // the first profile in the list, the most recently used
extern AVP_USER_PROFILE *GetNextUserProfile(void);   // the next profile in the list, round to the first after the last
extern int SaveUserProfile(AVP_USER_PROFILE *profilePtr);   // saves a profile, with the settings in use, to User_Profiles/<name>.prf; 0 when its name is not safe or the file can't be written
extern BOOL UserProfileNameIsSafe(const char *name);   // a profile's name becomes part of file paths: its .prf file and its .sav files
extern void DeleteUserProfile(int number);   // deletes the profile at number in the list: its .prf file and its save files (a name that is not safe deletes nothing)

void EmptyUserProfilesList();   // lets go of every profile in the list

extern void FixCheatModesInUserProfile(AVP_USER_PROFILE *profilePtr);   // marks each cheat just earned (2) as earned (1)
extern void GetSettingsFromUserProfile(void);   // puts the profile in use's settings into use
extern void SaveSettingsToUserProfile(AVP_USER_PROFILE *profilePtr);   // puts the settings in use into a profile

extern AVP_USER_PROFILE *UserProfilePtr;   // Defined in menus.cpp: the profile in use

extern int CheatMode_Active;   // Defined in cheatmodes.cpp: the cheat in use (CHEATMODE_NONACTIVE for none)
extern int CheatMode_Species;   // Defined in cheatmodes.cpp: the species chosen on the cheats page
extern int CheatMode_Environment;   // Defined in cheatmodes.cpp: the level chosen on the cheats page

#endif
