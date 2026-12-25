// Modified 2026-11-05 by Melanikus for the AvP port:
//   the rendering page, and the way to it from both audio and video pages
//   the marine's controls page has the shoulder lamp
//   the rendering page's lines for choosing a key
// Modified 2026-11-07 by Melanikus for the AvP port:
//   the rendering page's two lamp lines: whether lamps cast shadows, and whether their beams show in the air
// Modified 2026-11-06 by Melanikus for the AvP port:
//   the multiplayer and skirmish pages have a row for a campaign's difficulty
//   the class menus reach the new classes and have the sidearm, with limit and allow rows, and Allow Staff
//   the reload key has its line on the marine's keys page
// Modified 2026-11-07 by Melanikus for the AvP port:
//   the co-op pause menu, its Players page, and the host's question before leaving
//   the single player Custom maps page, and the way to it. Credit: Melanikus and Bobblen (the custom single-player maps follow Bobblen's avp-forever, rewritten)
//   the co-op campaign pages, and the way to them from the multiplayer page. Credit: Melanikus and Bobblen (the co-op campaign system follows Bobblen's avp-forever, rewritten)
// Modified 2026-11-08 by Melanikus for the AvP port:
//   both sound pages have a Room echo row (REVERB-TOGGLE-1). Reported by Bobblen; the setting follows the idea in his avp-forever, rewritten
//   the rendering page's last line, the HUD size (HUD-SCALE-1). Reported by Bobblen; follows his avp-forever (commit a53f482), rewritten
// Modified 2026-11-09 by Melanikus for the AvP port:
//   the page of games found has a row for each game the online-play screens show (online_screens_page.h)
//   the Online access pages (server #24), and the Multiplayer page's row to them, which is there only with -dev
// Modified 2026-11-11 by Melanikus for the AvP port (one model for every line):
//   the Online page (online_page.h), every servers.cfg line on its own row, in place of the Servers page and the one-server access page
//   the Join page's first row is "Find Games": its search looks on this network, and with -dev asks the online list of games too
//   (language.cpp's words, which promise a player only this network)
#include "3dc.h"
#include "marine_classes.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "platform.h"
#include "gamedef.h"
#include "hud_gfx.h"
#include "user_io.h"
#include "menu_data.h"
#include "online_page.h"          // the Online page's room for rows, and its question's rows
#include "host_page_rules.h"      // the host page's room for rows (2026-11-11)
#include "view_settings.h"
#include "hud_scale.h"
#include "menus.h"
#include "user_profile.h"
#include "gammacontrol.h"
#include "bh_types.h"
#include "pldnet.h"
#include "coop_menu.h"
#include "mp_config.h"
#include "detaillevels.h"
#include "MusicPlayer.h"
#include "online_screens_page.h"
#include "server_yes_rules.h"
#include "relay_list.h"           // how many good servers.cfg lines there are, for the Multiplayer page's rows (2026-11-11)

#define MPLAYER_SUPPORT 0

#define MAX_IPADDRESS_LENGTH 15
char MP_PlayerName[NET_PLAYERNAMELENGTH+3] = "";   // the player's name for a network game, as typed on the multiplayer pages
char MP_SessionName[MAX_MULTIPLAYER_NAME_LENGTH+23] = "TEST SESH";   // the name of a game being hosted, as typed
char IPAddressString[MAX_IPADDRESS_LENGTH+1]= "";   // the address typed to join a game at
char CommandLineIPAddressString[MAX_IPADDRESS_LENGTH+1]= "";   // the address given on the command line
char UserProfileName[MAX_SIZE_OF_USERS_NAME+1]="";   // the name typed for a new profile
char IP_Address_Name[22];   // the name typed for an address to be saved

int MP_Species=0;   // the species, or marine kind, chosen for a network game (the class slider)
int MP_Sidearm=0; // kSidearmPistol or kSidearmRevolver: what this player chose, kept on this machine only
int MP_GameStyle=0;   // the game style chosen for a network game
int MP_LevelNumber=0;   // the level chosen for a network game

int AlienEpisodeToPlay;   // the alien's level chosen on its levels page
int MarineEpisodeToPlay;   // the marine's level chosen on its levels page
int PredatorEpisodeToPlay;   // the predator's level chosen on its levels page

// The Custom maps page's choices: which map (a place in CustomMaps_Name's list), who plays it (0 marine, 1 predator, 2 alien, as the
// words TEXTSTRING_MULTIPLAYER_MARINE on come), and how hard (0 easy, 1 medium, 2 hard)
int CustomMapToPlay = 0;
int CustomMapSpecies = 0;   // the species chosen for the custom map
int CustomMapDifficulty = 1;   // the difficulty chosen for the custom map
int UserProfileNumber = -1;	/* set to -1 for first time into game */

extern CONTROL_METHODS PlayerControlMethods;   // Defined in menus.cpp: the mouse settings while their page is open, which its rows change
extern JOYSTICK_CONTROL_METHODS PlayerJoystickControlMethods;   // Defined in menus.cpp: the joystick settings while their page is open
extern int FmvSoundVolume;   // Defined in FmvCutscenes.cpp: the films' sound volume, for the sound page's slider
extern int EffectsSoundVolume;   // Defined in psnd.cpp: the effects' sound volume, for the sound page's slider
extern int ReverbIsOn;   // openal_audio.cpp: the Room echo setting, 1 on and 0 off (reverb_choice.h)
extern int MoviesAreActive;   // Defined in FmvCutscenes.cpp: not 0 when the films in levels are played
extern int IntroOutroMoviesAreActive;   // Defined in FmvCutscenes.cpp: not 0 when the opening and closing films are played


extern AVPMENU_ELEMENT* AvPMenu_Multiplayer_LoadConfig;   // Defined in mp_config.cpp: the rows of the page that loads a saved multiplayer configuration
extern AVPMENU_ELEMENT* AvPMenu_Multiplayer_LoadIPAddress;   // Defined in mp_config.cpp: the rows of the page that loads a saved address

#if MARINE_DEMO
// The main page in the marine demo: start the demo, options, sound and video, exit.
static AVPMENU_ELEMENT AvPMenu_MainMenu[] =
{
	{AVPMENU_ELEMENT_STARTMARINEDEMO, TEXTSTRING_START_MARINE_DEMO,		0},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS,		AVPMENU_OPTIONS},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_AVOPTIONS_TITLE,				AVPMENU_MAINMENUAVOPTIONS},
	{AVPMENU_ELEMENT_QUITGAME, TEXTSTRING_MAINMENU_EXITGAME,			0},
	{AVPMENU_ELEMENT_ENDOFMENU}
};
#elif PREDATOR_DEMO
// The main page in the predator demo.
static AVPMENU_ELEMENT AvPMenu_MainMenu[] =
{
	{AVPMENU_ELEMENT_STARTPREDATORDEMO, TEXTSTRING_START_PREDATOR_DEMO,	0},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS,		AVPMENU_OPTIONS},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_AVOPTIONS_TITLE,				AVPMENU_MAINMENUAVOPTIONS},
	{AVPMENU_ELEMENT_QUITGAME, TEXTSTRING_MAINMENU_EXITGAME,			0},
	{AVPMENU_ELEMENT_ENDOFMENU}
};
#elif ALIEN_DEMO
// The main page in the alien demo.
static AVPMENU_ELEMENT AvPMenu_MainMenu[] =
{
	{AVPMENU_ELEMENT_STARTALIENDEMO, TEXTSTRING_START_ALIEN_DEMO,		0},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS,		AVPMENU_OPTIONS},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_AVOPTIONS_TITLE,				AVPMENU_MAINMENUAVOPTIONS},
	{AVPMENU_ELEMENT_QUITGAME, TEXTSTRING_MAINMENU_EXITGAME,			0},
	{AVPMENU_ELEMENT_ENDOFMENU}
};
#elif DEATHMATCH_DEMO
// The main page in the deathmatch demo: multiplayer, options, sound and video, exit.
static AVPMENU_ELEMENT AvPMenu_MainMenu[] =
{
//	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_MAINMENU_STARTSINGLEPLAYER,	AVPMENU_SINGLEPLAYER},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_MAINMENU_MULTIPLAYER,			AVPMENU_MULTIPLAYER_CONNECTION},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS,		AVPMENU_OPTIONS},
	{AVPMENU_ELEMENT_GOTOMENU, TEXTSTRING_AVOPTIONS_TITLE,				AVPMENU_MAINMENUAVOPTIONS},
	{AVPMENU_ELEMENT_QUITGAME, TEXTSTRING_MAINMENU_EXITGAME,			0},
	{AVPMENU_ELEMENT_ENDOFMENU}
};
#else
// The main page: single player, load a game, multiplayer, skirmish, options, sound and video, change profile, exit.
static AVPMENU_ELEMENT AvPMenu_MainMenu[] =
{
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_STARTSINGLEPLAYER},	{AVPMENU_SINGLEPLAYER},{0},{0},		TEXTSTRING_MAINMENU_STARTSINGLEPLAYER_HELP},
#if SAVE_GAME_ON
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_LOADGAME},					{AVPMENU_LOADGAME}, {0},{0},			TEXTSTRING_LOADGAME_HELP},
#endif
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_MULTIPLAYER},		{AVPMENU_MULTIPLAYER_CONNECTION},{0},{0},TEXTSTRING_MAINMENU_MULTIPLAYER_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_SKIRMISH},			{AVPMENU_MULTIPLAYER_SKIRMISH},{0},{0},	TEXTSTRING_MAINMENU_SKIRMISH_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS},	{AVPMENU_OPTIONS},{0},{0},				TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_AVOPTIONS_TITLE},			{AVPMENU_MAINMENUAVOPTIONS},{0},{0},	TEXTSTRING_AVOPTIONS_TITLE_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_CHANGEUSERPROFILE},	{AVPMENU_USERPROFILESELECT},{0},{0},	TEXTSTRING_MAINMENU_CHANGEUSERPROFILE_HELP},
	{AVPMENU_ELEMENT_QUITGAME, {TEXTSTRING_MAINMENU_EXITGAME},			{0}, {0}, {0},                          TEXTSTRING_MAINMENU_EXITGAME_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};
#endif
// The main page with the cheats row, once a cheat has been earned.
static AVPMENU_ELEMENT AvPMenu_MainMenu_WithCheats[] =
{
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_STARTSINGLEPLAYER},	{AVPMENU_SINGLEPLAYER},{0},{0},		TEXTSTRING_MAINMENU_STARTSINGLEPLAYER_HELP},
#if SAVE_GAME_ON
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_LOADGAME},					{AVPMENU_LOADGAME},{0},{0},			TEXTSTRING_LOADGAME_HELP},
#endif
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_MULTIPLAYER},		{AVPMENU_MULTIPLAYER_CONNECTION},{0},{0},TEXTSTRING_MAINMENU_MULTIPLAYER_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_SKIRMISH},			{AVPMENU_MULTIPLAYER_SKIRMISH},{0},{0},	TEXTSTRING_MAINMENU_SKIRMISH_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS},	{AVPMENU_OPTIONS},{0},{0},				TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_AVOPTIONS_TITLE},			{AVPMENU_MAINMENUAVOPTIONS},{0},{0},	TEXTSTRING_AVOPTIONS_TITLE_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_CHANGEUSERPROFILE},	{AVPMENU_USERPROFILESELECT},{0},{0},	TEXTSTRING_MAINMENU_CHANGEUSERPROFILE_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_CHEATOPTIONS},		{AVPMENU_CHEATOPTIONS},{0},{0},			TEXTSTRING_MAINMENU_CHEATOPTIONS_HELP},
	{AVPMENU_ELEMENT_QUITGAME, {TEXTSTRING_MAINMENU_EXITGAME},			{0}, {0}, {0},                          TEXTSTRING_MAINMENU_EXITGAME_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};
// The main page of a debugging build (no multiplayer row).
static AVPMENU_ELEMENT AvPMenu_Debug_MainMenu[] =
{
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_STARTSINGLEPLAYER},	{AVPMENU_SINGLEPLAYER},{0},{0},		TEXTSTRING_MAINMENU_STARTSINGLEPLAYER_HELP},
#if SAVE_GAME_ON
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_LOADGAME},					{AVPMENU_LOADGAME}, {0},{0},		TEXTSTRING_LOADGAME_HELP},
#endif
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_SKIRMISH},			{AVPMENU_MULTIPLAYER_SKIRMISH},{0},{0},	TEXTSTRING_MAINMENU_SKIRMISH_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS},	{AVPMENU_OPTIONS},{0},{0},				TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_AVOPTIONS_TITLE},			{AVPMENU_MAINMENUAVOPTIONS},{0},{0},	TEXTSTRING_AVOPTIONS_TITLE_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_CHANGEUSERPROFILE},	{AVPMENU_USERPROFILESELECT},{0},{0},	TEXTSTRING_MAINMENU_CHANGEUSERPROFILE_HELP},
	{AVPMENU_ELEMENT_QUITGAME, {TEXTSTRING_MAINMENU_EXITGAME},			{0}, {0}, {0},                          TEXTSTRING_MAINMENU_EXITGAME_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};
// The main page of a debugging build, with the cheats row.
static AVPMENU_ELEMENT AvPMenu_Debug_MainMenu_WithCheats[] =
{
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_STARTSINGLEPLAYER},	{AVPMENU_SINGLEPLAYER},{0},{0},			TEXTSTRING_MAINMENU_STARTSINGLEPLAYER_HELP},
#if SAVE_GAME_ON
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_LOADGAME},					{AVPMENU_LOADGAME}, {0},{0},			TEXTSTRING_LOADGAME_HELP},
#endif
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_SKIRMISH},			{AVPMENU_MULTIPLAYER_SKIRMISH},{0},{0},	TEXTSTRING_MAINMENU_SKIRMISH_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS},	{AVPMENU_OPTIONS},{0},{0},				TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_AVOPTIONS_TITLE},			{AVPMENU_MAINMENUAVOPTIONS},{0},{0},	TEXTSTRING_AVOPTIONS_TITLE_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_CHANGEUSERPROFILE},	{AVPMENU_USERPROFILESELECT},{0},{0},	TEXTSTRING_MAINMENU_CHANGEUSERPROFILE_HELP},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_MAINMENU_CHEATOPTIONS},		{AVPMENU_CHEATOPTIONS},{0},{0},			TEXTSTRING_MAINMENU_CHEATOPTIONS_HELP},
	{AVPMENU_ELEMENT_QUITGAME, {TEXTSTRING_MAINMENU_EXITGAME},			{0}, {0}, {0},                          TEXTSTRING_MAINMENU_EXITGAME_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page asking whether to leave the game: No, Yes.
static AVPMENU_ELEMENT AvPMenu_ExitGame[] = 
{
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_NO},	{AVPMENU_MAIN}},
	{AVPMENU_ELEMENT_QUITGAME,	{TEXTSTRING_YES}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

/*static*/ AVPMENU_ELEMENT AvPMenu_SinglePlayer[] =
{
	{AVPMENU_ELEMENT_GOTOMENU_GFX,	{/*AVPMENUGFX_ALIEN_LOGO*/0},		{AVPMENU_ALIENLEVELS},{0},{0},		TEXTSTRING_MAINMENU_SINGLEPLAYER_ALIEN},
	{AVPMENU_ELEMENT_GOTOMENU_GFX,	{/*AVPMENUGFX_MARINE_LOGO*/0},		{AVPMENU_MARINELEVELS},{0},{0},		TEXTSTRING_MAINMENU_SINGLEPLAYER_MARINE},
	{AVPMENU_ELEMENT_GOTOMENU_GFX,	{/*AVPMENUGFX_PREDATOR_LOGO*/0},	{AVPMENU_PREDATORLEVELS},{0},{0},	TEXTSTRING_MAINMENU_SINGLEPLAYER_PREDATOR},
	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_CUSTOMMAPS_TITLE},	{AVPMENU_CUSTOMMAPS},{0},{0},		TEXTSTRING_CUSTOMMAPS_TITLE_HELP},
//	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_MAINMENU_TITLE},	{AVPMENU_MAIN}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The mouse settings page.
static AVPMENU_ELEMENT AvPMenu_ControlsOptions[] =
{
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MOUSECONTROLS_VERTICAL_AXIS},	{1}, {(int*)&PlayerControlMethods.VAxisIsMovement},	{TEXTSTRING_MOUSECONTROLS_LOOKING}, TEXTSTRING_MOUSECONTROLS_VERTICAL_AXIS_HELP},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_MOUSECONTROLS_YSENSITIVITY},	{DEFAULT_MOUSEY_SENSITIVITY*3},	{(int*)&PlayerControlMethods.MouseYSensitivity}, {0}, TEXTSTRING_MOUSECONTROLS_YSENSITIVITY_HELP},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MOUSECONTROLS_HORIZONTAL_AXIS},	{1}, {(int*)&PlayerControlMethods.HAxisIsTurning},	{TEXTSTRING_MOUSECONTROLS_SIDESTEPPING}, TEXTSTRING_MOUSECONTROLS_HORIZONTAL_AXIS_HELP},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_MOUSECONTROLS_XSENSITIVITY},	{DEFAULT_MOUSEX_SENSITIVITY*3},	{(int*)&PlayerControlMethods.MouseXSensitivity}, {0}, TEXTSTRING_MOUSECONTROLS_XSENSITIVITY_HELP},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MOUSECONTROLS_INVERTVERTICAL},	{1}, {(int*)&PlayerControlMethods.FlipVerticalAxis},	{TEXTSTRING_NO}, TEXTSTRING_MOUSECONTROLS_INVERTVERTICAL_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MOUSECONTROLS_AUTOCENTRE},		{1}, {(int*)&PlayerControlMethods.AutoCentreOnMovement},{TEXTSTRING_NO}, TEXTSTRING_MOUSECONTROLS_AUTOCENTRE_HELP},

	{AVPMENU_ELEMENT_KEYCONFIGOK,	{TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS},{AVPMENU_INGAME},{0},{0},TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS_HELP},
	{AVPMENU_ELEMENT_RESETKEYCONFIG,	{TEXTSTRING_CONTROLS_RESETTODEFAULT},	{0},{0},{0}, TEXTSTRING_CONTROLS_RESETTODEFAULT_HELP},

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The joystick settings page.
static AVPMENU_ELEMENT AvPMenu_JoystickControlsOptions[] =
{
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_JOYSTICKCONTROLS_ENABLED},		{1},	{(int*)&PlayerJoystickControlMethods.JoystickEnabled},	{TEXTSTRING_NO},	TEXTSTRING_JOYSTICKCONTROLS_ENABLED_HELP},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MOUSECONTROLS_VERTICAL_AXIS},	{1},	{(int*)&PlayerJoystickControlMethods.JoystickVAxisIsMovement},	{TEXTSTRING_MOUSECONTROLS_LOOKING},	TEXTSTRING_MOUSECONTROLS_VERTICAL_AXIS_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MOUSECONTROLS_HORIZONTAL_AXIS},	{1},	{(int*)&PlayerJoystickControlMethods.JoystickHAxisIsTurning},		{TEXTSTRING_MOUSECONTROLS_SIDESTEPPING},	TEXTSTRING_MOUSECONTROLS_HORIZONTAL_AXIS_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MOUSECONTROLS_INVERTVERTICAL},	{1},	{(int*)&PlayerJoystickControlMethods.JoystickFlipVerticalAxis}, 	{TEXTSTRING_NO},	TEXTSTRING_JOYSTICKCONTROLS_INVERTVERTICAL_HELP},


	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_JOYSTICKCONTROLS_POVHATVERTICAL},{1}, 	{(int*)&PlayerJoystickControlMethods.JoystickPOVVAxisIsMovement},	{TEXTSTRING_MOUSECONTROLS_LOOKING},	  TEXTSTRING_JOYSTICKCONTROLS_POVHATVERTICAL_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_JOYSTICKCONTROLS_POVHATHORIZONTAL},{1},	{(int*)&PlayerJoystickControlMethods.JoystickPOVHAxisIsTurning},	{TEXTSTRING_MOUSECONTROLS_SIDESTEPPING}, TEXTSTRING_JOYSTICKCONTROLS_POVHATHORIZONTAL_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_JOYSTICKCONTROLS_POVHATREVERSED},  {1},	{(int*)&PlayerJoystickControlMethods.JoystickPOVFlipVerticalAxis},{TEXTSTRING_NO},						  TEXTSTRING_JOYSTICKCONTROLS_POVHATREVERSED_HELP},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_JOYSTICKCONTROLS_RUDDERENABLED},	{1}, 	{(int*)&PlayerJoystickControlMethods.JoystickRudderEnabled},		{TEXTSTRING_NO},	TEXTSTRING_JOYSTICKCONTROLS_RUDDERENABLED_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_JOYSTICKCONTROLS_RUDDERAXIS},		{1}, 	{(int*)&PlayerJoystickControlMethods.JoystickRudderAxisIsTurning},{TEXTSTRING_MOUSECONTROLS_SIDESTEPPING}, TEXTSTRING_JOYSTICKCONTROLS_RUDDERAXIS_HELP},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_TRACKERBALL_ENABLED},				{1}, 	{(int*)&PlayerJoystickControlMethods.JoystickTrackerBallEnabled},		{TEXTSTRING_NO},	TEXTSTRING_TRACKERBALL_ENABLED_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_TRACKERBALL_FLIPVERTICALAXIS},	{1}, 	{(int*)&PlayerJoystickControlMethods.JoystickTrackerBallFlipVerticalAxis},		{TEXTSTRING_NO},	TEXTSTRING_TRACKERBALL_FLIPVERTICALAXIS_HELP},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_TRACKERBALL_VERTICAL_SENSITIVITY},	{DEFAULT_TRACKERBALL_VERTICAL_SENSITIVITY*3},	{(int*)&PlayerJoystickControlMethods.JoystickTrackerBallVerticalSensitivity}, {0}, TEXTSTRING_MOUSECONTROLS_YSENSITIVITY_HELP},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_TRACKERBALL_HORIZONTAL_SENSITIVITY},	{DEFAULT_TRACKERBALL_HORIZONTAL_SENSITIVITY*3},	{(int*)&PlayerJoystickControlMethods.JoystickTrackerBallHorizontalSensitivity}, {0}, TEXTSTRING_MOUSECONTROLS_YSENSITIVITY_HELP},

//	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MOUSECONTROLS_AUTOCENTRE},	{1},	{(int*)&PlayerControlMethods.AutoCentreOnMovement},	TEXTSTRING_NO},

	{AVPMENU_ELEMENT_KEYCONFIGOK,	{TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS},	{AVPMENU_INGAME},	{0},{0},TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS_HELP},
	{AVPMENU_ELEMENT_RESETKEYCONFIG,{TEXTSTRING_CONTROLS_RESETTODEFAULT},	{0},{0},{0}, TEXTSTRING_CONTROLS_RESETTODEFAULT_HELP},

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The video mode page: the mode, and the row that puts it into use.
static AVPMENU_ELEMENT AvPMenu_VideoModeOptions[] =
{
	{AVPMENU_ELEMENT_VIDEOMODE,		{TEXTSTRING_VIDEOOPTIONS_TITLE},	{0},	{0},	{0},	TEXTSTRING_VIDEOOPTIONS_TITLE_HELP},
	{AVPMENU_ELEMENT_VIDEOMODEOK,	{TEXTSTRING_AVOPTIONS_USETHESESETTINGS},	{AVPMENU_MAINMENUAVOPTIONS},	{0},	{0},	TEXTSTRING_AVOPTIONS_USETHESESETTINGS_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// bjd - ingame version of above
static AVPMENU_ELEMENT AvPMenu_InGameVideoModeOptions[] =
{
	{AVPMENU_ELEMENT_VIDEOMODE,		{TEXTSTRING_VIDEOOPTIONS_TITLE},	{0},	{0},	{0},	TEXTSTRING_VIDEOOPTIONS_TITLE_HELP},
	{AVPMENU_ELEMENT_VIDEOMODEOK,	{TEXTSTRING_AVOPTIONS_USETHESESETTINGS},	{AVPMENU_INGAMEAVOPTIONS},	{0},	{0},	TEXTSTRING_AVOPTIONS_USETHESESETTINGS_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// How the world is drawn. These settings are the same from wherever the page is reached, so both ways in share these lines. view_settings.cpp notices when one changes.
static AVPMENU_ELEMENT AvPMenu_Rendering[] =
{
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_RENDERING_MODE},			{3},	{&MenuRendering},		{TEXTSTRING_RENDERING_GOURAUD},	TEXTSTRING_RENDERING_MODE_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_RENDERING_SHADOWS},			{1},	{&MenuShadows},			{TEXTSTRING_NO},				TEXTSTRING_RENDERING_SHADOWS_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_RENDERING_AUTOGENERATE},	{1},	{&MenuAutoGenerate},	{TEXTSTRING_NO},				TEXTSTRING_RENDERING_AUTOGENERATE_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_RENDERING_LAMPSREAL},		{1},	{&MenuLampsReal},		{TEXTSTRING_NO},				TEXTSTRING_RENDERING_LAMPSREAL_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_RENDERING_LAMPBEAMS},		{1},	{&MenuLampBeams},		{TEXTSTRING_NO},				TEXTSTRING_RENDERING_LAMPBEAMS_HELP},
	{AVPMENU_ELEMENT_VIEWKEY,	{TEXTSTRING_RENDERING_KEY_RENDERING},	{kViewKeyRendering},	{0},	{0},	TEXTSTRING_RENDERING_KEY_RENDERING_HELP},
	{AVPMENU_ELEMENT_VIEWKEY,	{TEXTSTRING_RENDERING_KEY_SHADOWS},	{kViewKeyShadows},	{0},	{0},	TEXTSTRING_RENDERING_KEY_SHADOWS_HELP},
	{AVPMENU_ELEMENT_VIEWKEY,	{TEXTSTRING_RENDERING_KEY_DEVVIEWS},	{kViewKeyDevViews},	{0},	{0},	TEXTSTRING_RENDERING_KEY_DEVVIEWS_HELP},
	// The HUD size: a slider with a place for each size, which left and right move one place at a time (hud_scale.h, view_settings.cpp)
	{AVPMENU_ELEMENT_SLIDER,	{TEXTSTRING_RENDERING_HUDSIZE},	{kHUDSizeSliderPlaces},	{&MenuHUDSize},	{0},	TEXTSTRING_RENDERING_HUDSIZE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// Each of the page's lines says when it does nothing, so what a line says can change while the page is showing. See view_settings.cpp.
void RenderingPage_SayWhatLinesDo(bool shadowsCanBeOn, bool mapsAreRead)
{
	AvPMenu_Rendering[1].HelpString = shadowsCanBeOn ? TEXTSTRING_RENDERING_SHADOWS_HELP : TEXTSTRING_RENDERING_SHADOWS_CANT;
	AvPMenu_Rendering[2].HelpString = mapsAreRead ? TEXTSTRING_RENDERING_AUTOGENERATE_HELP : TEXTSTRING_RENDERING_AUTOGENERATE_NOTHING;
}

// Gives the rendering page's lamp row the help line that says whether the lamps can really light the level.
void RenderingPage_SayWhatLampLineDoes(bool lampsCanBeReal)
{
	AvPMenu_Rendering[3].HelpString = lampsCanBeReal ? TEXTSTRING_RENDERING_LAMPSREAL_HELP : TEXTSTRING_RENDERING_LAMPSREAL_NOTHING;
}

// Gives the rendering page's beam row the help line that says whether the lamps' beams can be left out.
void RenderingPage_SayWhatBeamLineDoes(bool beamsCanBeLeftOut)
{
	AvPMenu_Rendering[4].HelpString = beamsCanBeLeftOut ? TEXTSTRING_RENDERING_LAMPBEAMS_HELP : TEXTSTRING_RENDERING_LAMPBEAMS_NOTHING;
}

// Where the key lines start in the table above
static const int kFirstViewKeyElement = 5;

// A key line says what became of the last key it was given, and otherwise what it's for, unless a control has its key too.
void RenderingPage_SayWhatKeyLineDoes(int line, ViewKeyAnswer lastAnswer, bool heldByAControl)
{
	static const enum TEXTSTRING_ID usualHelp[kViewKeyLines] = { TEXTSTRING_RENDERING_KEY_RENDERING_HELP, TEXTSTRING_RENDERING_KEY_SHADOWS_HELP, TEXTSTRING_RENDERING_KEY_DEVVIEWS_HELP };

	if (line < 0 || line >= kViewKeyLines)
	{
		return;
	}

	AVPMENU_ELEMENT &element = AvPMenu_Rendering[kFirstViewKeyElement + line];

	switch (lastAnswer)
	{
	case kViewKeyTheGameKeepsIt:
	case kViewKeyNotAKey:
		element.HelpString = TEXTSTRING_RENDERING_KEY_REFUSED_GAME;
		break;

	case kViewKeyIsOnAnotherLine:
		element.HelpString = TEXTSTRING_RENDERING_KEY_REFUSED_LINE;
		break;

	case kViewKeyIsAControl:
		element.HelpString = TEXTSTRING_RENDERING_KEY_REFUSED_CONTROL;
		break;

	default:
		element.HelpString = heldByAControl ? TEXTSTRING_RENDERING_KEY_HELD : usualHelp[line];
		break;
	}
}

// The sound and video page of the in-game menus.
static AVPMENU_ELEMENT AvPMenu_InGameAVOptions[] = 
{
	{AVPMENU_ELEMENT_GOTOMENU,      {TEXTSTRING_VIDEOOPTIONS_TITLE},  {AVPMENU_INGAMEVIDEOMODE}}, // bjd - for ingame resolution changing
	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_RENDERING_TITLE},	{AVPMENU_INGAMERENDERING},	{0},	{0},	TEXTSTRING_RENDERING_TITLE_HELP},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_AVOPTIONS_GAMMASETTING},	{255},	{&RequestedGammaSetting}},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_AVOPTIONS_EFFECTSVOLUME},	 {VOLUME_MAX},	{&EffectsSoundVolume}},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_AVOPTIONS_MUSICVOLUME},	 {ONE_FIXED/512},	{&FmvSoundVolume}},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_AVOPTIONS_CDVOLUME},	 {CDDA_VOLUME_MAX},	{&musicVolume}},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_AVOPTIONS_ROOMECHO}, {1}, {&ReverbIsOn},	{TEXTSTRING_NO},	TEXTSTRING_AVOPTIONS_ROOMECHO_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_AVOPTIONS_INGAMEMOVIES}, {1}, {&MoviesAreActive},	{TEXTSTRING_NO}},
	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_DETAILLEVELS_TITLE},	{AVPMENU_DETAILLEVELS}},
	{AVPMENU_ELEMENT_SAVESETTINGS,	{TEXTSTRING_AVOPTIONS_USETHESESETTINGS},{0},{0},{0},	TEXTSTRING_AVOPTIONS_USETHESESETTINGS_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The sound and video page of the main menus.
static AVPMENU_ELEMENT AvPMenu_MainMenuAVOptions[] = 
{
	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_VIDEOOPTIONS_TITLE},	{AVPMENU_VIDEOMODE},	{0},	{0},	TEXTSTRING_VIDEOOPTIONS_TITLE_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_RENDERING_TITLE},	{AVPMENU_RENDERING},	{0},	{0},	TEXTSTRING_RENDERING_TITLE_HELP},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_AVOPTIONS_EFFECTSVOLUME},	 {VOLUME_MAX},	{&EffectsSoundVolume},	{0},	TEXTSTRING_AVOPTIONS_EFFECTSVOLUME_HELP},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_AVOPTIONS_MUSICVOLUME},	 {ONE_FIXED/512},	{&FmvSoundVolume},	{0},	TEXTSTRING_AVOPTIONS_MUSICVOLUME_HELP},
	{AVPMENU_ELEMENT_SLIDER,		{TEXTSTRING_AVOPTIONS_CDVOLUME},	 {CDDA_VOLUME_MAX},	{&musicVolume},		{0},	TEXTSTRING_AVOPTIONS_CDVOLUME_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_AVOPTIONS_ROOMECHO}, {1}, {&ReverbIsOn},	{TEXTSTRING_NO},	TEXTSTRING_AVOPTIONS_ROOMECHO_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_AVOPTIONS_INGAMEMOVIES}, {1}, {&MoviesAreActive},	{TEXTSTRING_NO},	TEXTSTRING_AVOPTIONS_INGAMEMOVIES_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_AVOPTIONS_INTROOUTROMOVIES}, {1}, {&IntroOutroMoviesAreActive},	{TEXTSTRING_NO},	TEXTSTRING_AVOPTIONS_INTROOUTROMOVIES_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_DETAILLEVELS_TITLE},	{AVPMENU_DETAILLEVELS},	{0},	{0},	TEXTSTRING_DETAILLEVELS_TITLE_HELP},
	{AVPMENU_ELEMENT_SAVESETTINGS,	{TEXTSTRING_AVOPTIONS_USETHESESETTINGS},{0},{0},{0}, 	TEXTSTRING_AVOPTIONS_USETHESESETTINGS_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The profile page: one row for every profile, scrolled.
static AVPMENU_ELEMENT AvPMenu_UserProfileSelect[] =
{
	{AVPMENU_ELEMENT_USERPROFILE,		{TEXTSTRING_MARINELEVELS_1},	{0}, {&UserProfileNumber}, {0}, TEXTSTRING_USERPROFILE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page for typing a new profile's name (the row is pointed at its name when the page opens).
static AVPMENU_ELEMENT AvPMenu_UserProfileEnterName[] =
{
	{AVPMENU_ELEMENT_TEXTFIELD,		{TEXTSTRING_BLANK}, {MAX_SIZE_OF_USERS_NAME},	{NULL}},
	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_CONTINUE},	{AVPMENU_MAIN}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page asking whether to delete a profile: No, Yes.
static AVPMENU_ELEMENT AvPMenu_UserProfileDelete[] = 
{
	{AVPMENU_ELEMENT_GOTOMENU,				{TEXTSTRING_NO},	{AVPMENU_USERPROFILESELECT}, {0}, {0}, TEXTSTRING_USERPROFILE_DELETE_HELP},
	{AVPMENU_ELEMENT_USERPROFILE_DELETE,	{TEXTSTRING_YES}, {0}, {0}, {0}, TEXTSTRING_USERPROFILE_DELETE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The Custom maps page. The map row's list and its last place are filled in as the page opens (SetupNewMenu in menus.cpp).
static AVPMENU_ELEMENT AvPMenu_CustomMaps[] =
{
	{AVPMENU_ELEMENT_TEXTSLIDER_POINTER,	{TEXTSTRING_CUSTOMMAPS_MAP},		{0},	{&CustomMapToPlay},		{0},								TEXTSTRING_CUSTOMMAPS_MAP_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,			{TEXTSTRING_CUSTOMMAPS_SPECIES},	{2},	{&CustomMapSpecies},		{TEXTSTRING_MULTIPLAYER_MARINE},	TEXTSTRING_CUSTOMMAPS_SPECIES_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,			{TEXTSTRING_DIFFICULTY_LEVEL},		{2},	{&CustomMapDifficulty},	{TEXTSTRING_DIFFICULTY_EASY},		TEXTSTRING_CUSTOMMAPS_DIFFICULTY_HELP},
	{AVPMENU_ELEMENT_CUSTOMMAP_START,		{TEXTSTRING_LEVELSELECT_START},		{0},	{0},						{0},								TEXTSTRING_CUSTOMMAPS_START_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The co-op campaign pages. Their rows are filled in and kept up to date by coop_menu.cpp, every frame. A joiner's page shows the same rows, which can't be
// changed there, with no Start: a joiner goes when the host does.
AVPMENU_ELEMENT AvPMenu_CoopHost[] =
{
	{AVPMENU_ELEMENT_TEXTFIELD,	{TEXTSTRING_MULTIPLAYER_SESSIONNAME},	{MAX_MULTIPLAYER_NAME_LENGTH},	{(int*)MP_SessionName},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_SESSIONNAME},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_CAMPAIGN_LEVEL},	{3},	{&CoopRowCampaign},	{TEXTSTRING_COOP_CAMPAIGN_MARINE},	TEXTSTRING_COOP_CAMPAIGN_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER_POINTER,	{TEXTSTRING_COOP_START_AT},	{0},	{&CoopRowPlace},	{0},	TEXTSTRING_COOP_START_AT_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_CUSTOMMAPS_SPECIES},	{2},	{&CoopRowSpecies},	{TEXTSTRING_MULTIPLAYER_MARINE},	TEXTSTRING_COOP_SPECIES_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DIFFICULTY_LEVEL},	{2},	{&netGameData.coopDifficulty},	{TEXTSTRING_DIFFICULTY_EASY},	TEXTSTRING_MPHELP_CAMPAIGN_DIFFICULTY},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_COOP_KIT},	{1},	{&netGameData.coopKeepKit},	{TEXTSTRING_COOP_KIT_RESET},	TEXTSTRING_COOP_KIT_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_NOFRIENDLYFIRE},	{1},	{&netGameData.disableFriendlyFire},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_NOFRIENDLYFIRE},
	{AVPMENU_ELEMENT_DUMMYTEXTFIELD,	{TEXTSTRING_COOP_PLAYERS},	{kCoopRowTextBytes - 1},	{(int*)CoopRowPlayers},	{TEXTSTRING_BLANK},	TEXTSTRING_COOP_PLAYERS_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTFIELD,	{TEXTSTRING_COOP_NO_MAP},	{kCoopRowTextBytes - 1},	{(int*)CoopRowNoMap},	{TEXTSTRING_BLANK},	TEXTSTRING_COOP_NO_MAP_HELP},
	{AVPMENU_ELEMENT_COOP_START,	{TEXTSTRING_LEVELSELECT_START},	{0},	{0},	{0},	TEXTSTRING_COOP_START_HELP},

	// One row for each joiner, filled in as they come and go. Each stays the end of the page until coop_menu.cpp makes it a row.
	{AVPMENU_ELEMENT_ENDOFMENU,	{TEXTSTRING_COOP_REMOVE},	{0},	{0},	{0},	TEXTSTRING_COOP_REMOVE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU,	{TEXTSTRING_COOP_REMOVE},	{0},	{0},	{0},	TEXTSTRING_COOP_REMOVE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU,	{TEXTSTRING_COOP_REMOVE},	{0},	{0},	{0},	TEXTSTRING_COOP_REMOVE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU,	{TEXTSTRING_COOP_REMOVE},	{0},	{0},	{0},	TEXTSTRING_COOP_REMOVE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU,	{TEXTSTRING_COOP_REMOVE},	{0},	{0},	{0},	TEXTSTRING_COOP_REMOVE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU,	{TEXTSTRING_COOP_REMOVE},	{0},	{0},	{0},	TEXTSTRING_COOP_REMOVE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU,	{TEXTSTRING_COOP_REMOVE},	{0},	{0},	{0},	TEXTSTRING_COOP_REMOVE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page a player joining a co-op campaign sees: the game's settings, shown, not chosen.
AVPMENU_ELEMENT AvPMenu_CoopJoin[] =
{
	{AVPMENU_ELEMENT_DUMMYTEXTFIELD,	{TEXTSTRING_MULTIPLAYER_SESSIONNAME},	{MAX_MULTIPLAYER_NAME_LENGTH},	{(int*)MP_SessionName},	{TEXTSTRING_BLANK},	TEXTSTRING_COOP_JOIN_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_CAMPAIGN_LEVEL},	{3},	{&CoopRowCampaign},	{TEXTSTRING_COOP_CAMPAIGN_MARINE},	TEXTSTRING_COOP_CAMPAIGN_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER_POINTER,	{TEXTSTRING_COOP_START_AT},	{0},	{&CoopRowPlace},	{0},	TEXTSTRING_COOP_START_AT_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_CUSTOMMAPS_SPECIES},	{2},	{&CoopRowSpecies},	{TEXTSTRING_MULTIPLAYER_MARINE},	TEXTSTRING_COOP_SPECIES_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_DIFFICULTY_LEVEL},	{2},	{&netGameData.coopDifficulty},	{TEXTSTRING_DIFFICULTY_EASY},	TEXTSTRING_MPHELP_CAMPAIGN_DIFFICULTY},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_COOP_KIT},	{1},	{&netGameData.coopKeepKit},	{TEXTSTRING_COOP_KIT_RESET},	TEXTSTRING_COOP_KIT_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_NOFRIENDLYFIRE},	{1},	{&netGameData.disableFriendlyFire},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_NOFRIENDLYFIRE},
	{AVPMENU_ELEMENT_DUMMYTEXTFIELD,	{TEXTSTRING_COOP_PLAYERS},	{kCoopRowTextBytes - 1},	{(int*)CoopRowPlayers},	{TEXTSTRING_BLANK},	TEXTSTRING_COOP_PLAYERS_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTFIELD,	{TEXTSTRING_COOP_MAP_LINE},	{kCoopRowTextBytes - 1},	{(int*)CoopRowMapLine},	{TEXTSTRING_BLANK},	TEXTSTRING_COOP_MAP_LINE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page a joiner ends on, when the game has gone on without them or the host has removed them. That game is over on this machine, and
// the host's choice has gone with it, so this page reads nothing of it. The first row is the sentence: coop_menu.cpp sets its words as the
// page opens, and pressing it goes back. The second row is the map's name, kept for a player left behind, and a removed player doesn't get it.
AVPMENU_ELEMENT AvPMenu_CoopOut[] =
{
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_COOP_LEFT_BEHIND},	{AVPMENU_MULTIPLAYER},	{0},	{0},	TEXTSTRING_COOP_MAP_LINE_HELP},
	{AVPMENU_ELEMENT_DUMMYTEXTFIELD,	{TEXTSTRING_COOP_MAP_LINE},	{kCoopRowTextBytes - 1},	{(int*)CoopRowMapLine},	{TEXTSTRING_BLANK},	TEXTSTRING_COOP_MAP_LINE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The marine's levels page.
static AVPMENU_ELEMENT AvPMenu_MarineLevels[] =
{
	{AVPMENU_ELEMENT_MARINEEPISODE,		{TEXTSTRING_MARINELEVELS_1},	{MAX_NO_OF_MARINE_EPISODES-1}, {&MarineEpisodeToPlay}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The alien's levels page.
static AVPMENU_ELEMENT AvPMenu_AlienLevels[] =
{
	{AVPMENU_ELEMENT_ALIENEPISODE,		{TEXTSTRING_ALIENLEVELS_1},		{MAX_NO_OF_ALIEN_EPISODES-1}, {&AlienEpisodeToPlay}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The predator's levels page.
static AVPMENU_ELEMENT AvPMenu_PredatorLevels[] =
{
	{AVPMENU_ELEMENT_PREDATOREPISODE,	{TEXTSTRING_PREDATORLEVELS_1}, 	{MAX_NO_OF_PREDATOR_EPISODES-1}, {&PredatorEpisodeToPlay}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The Multiplayer page: the player's name, the Online row (every servers.cfg line, with its yes and its access), then Start game, Co-op
// campaign and Join game, as in 1999. The rows are written each time the page opens (MenuData_SetMultiplayerRows, below); until then it
// has its four rows of 1999, and room for the Online row. Modified 2026-11-10 and 2026-11-11 by Melanikus for the AvP port (beta.2): the
// Online row in place of the Servers and Online access rows, and no Host on row: Start game and Co-op campaign open the host page, where
// the player chooses the server (host_page.h).
static AVPMENU_ELEMENT const PlayerNameRow = {AVPMENU_ELEMENT_TEXTFIELD,	{TEXTSTRING_MULTIPLAYER_PLAYERNAME},	{NET_PLAYERNAMELENGTH-1},	{(int*)MP_PlayerName},	{0},	TEXTSTRING_MULTIPLAYER_PLAYERNAME_HELP};
static AVPMENU_ELEMENT const OnlineRow = {AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_ONLINE_ROW},	{AVPMENU_ONLINE},	{0},	{0},	TEXTSTRING_ONLINE_ROW_HELP};   // the Online row, to the Online page
static AVPMENU_ELEMENT const StartGameRow = {AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_STARTGAME},	{AVPMENU_MULTIPLAYER_CONFIG},	{0},	{0},	TEXTSTRING_MULTIPLAYER_STARTGAME_HELP};   // the Start game row, to the multiplayer settings page
static AVPMENU_ELEMENT const CoopRow = {AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_COOP_TITLE},	{AVPMENU_COOP_HOST},	{0},	{0},	TEXTSTRING_COOP_TITLE_HELP};   // the Co-op campaign row, to the co-op host page
static AVPMENU_ELEMENT const JoinGameRow = {AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_JOINGAME},	{AVPMENU_MULTIPLAYERJOINGAME},	{0},	{0},	TEXTSTRING_MULTIPLAYER_JOINGAME_HELP};   // the Join game row, to the join page
static AVPMENU_ELEMENT const EndOfTheRows = {AVPMENU_ELEMENT_ENDOFMENU};   // a page's end

// The Multiplayer page's rows.
static AVPMENU_ELEMENT AvPMenu_Multiplayer[]=
{
	PlayerNameRow,
	StartGameRow,
	CoopRow,
	JoinGameRow,
	EndOfTheRows,

	// Room for the Online row, and one more end
	EndOfTheRows,
	EndOfTheRows
};

static int const kMultiplayerRowRoom = sizeof(AvPMenu_Multiplayer) / sizeof(AvPMenu_Multiplayer[0]);   // how many rows the Multiplayer page has room for
static_assert(sizeof(AvPMenu_Multiplayer) / sizeof(AvPMenu_Multiplayer[0]) == 7, "the page's four rows of 1999, the Online row, and two ends");

// Writes the Multiplayer page's rows as it opens: the name, the Online row, then Start game, Co-op campaign and Join game only when servers.cfg has a good line, and the end.
void MenuData_SetMultiplayerRows(void)
{
	int row = 0;
	AvPMenu_Multiplayer[row++] = PlayerNameRow;

	// Every servers.cfg line, each with its yes and its access (online_page.h). Always there, so that even with no servers.cfg at all its
	// page can say why (modified 2026-11-11 by Melanikus for the AvP port: the Online page, in place of the Servers row)
	AvPMenu_Multiplayer[row++] = OnlineRow;

	// Start game, Co-op campaign and Join game only when servers.cfg has a good line. Every game is played through a server (there's no
	// plain game), so with none they'd lead only to pages with nothing in them. The Online page says why there's none. Added 2026-11-11
	// by Melanikus for the AvP port: the owner's ruling R-GOAL-9 ("Online off in beta.2", so it ships no servers.cfg), and his pick of how
	// the page shows it: "Hide them".
	if (RelayList_LineCount() > 0)
	{
		AvPMenu_Multiplayer[row++] = StartGameRow;
		AvPMenu_Multiplayer[row++] = CoopRow;
		AvPMenu_Multiplayer[row++] = JoinGameRow;
	}

	// The rest is the page's end
	while (row < kMultiplayerRowRoom)
	{
		AvPMenu_Multiplayer[row++] = EndOfTheRows;
	}
}

// The host page (host_page.h): its rows are written as it opens, the question, a row for each servers.cfg line, and the end, so only its
// first is set here. The rest are never read before then: the menus count a page's rows up to its end. Added 2026-11-11 by Melanikus for
// the AvP port, in place of the Multiplayer page's Host on row.
static AVPMENU_ELEMENT AvPMenu_HostOn[kHostPageRowRoom] = { {AVPMENU_ELEMENT_ENDOFMENU} };

// The Online page (online_page.h): its rows are written as it opens, a row for each servers.cfg line, then its own rows and the end, so
// only its first is set here. The rest are never read before then: the menus count a page's rows up to its end. Added 2026-11-11 by
// Melanikus for the AvP port, in place of the Servers page and the one-server Online access page.
static AVPMENU_ELEMENT AvPMenu_Online[kOnlinePageRowRoom] = { {AVPMENU_ELEMENT_ENDOFMENU} };

// The player's yes to one servers.cfg line (server_yes_page.h; added 2026-11-10 by Melanikus for the AvP port, #175's last part): No
// comes first, so an Enter pressed by chance sends nothing to the server
static AVPMENU_ELEMENT AvPMenu_ServerYes[]=
{
	{AVPMENU_ELEMENT_ONLINE_ACCESS,	{TEXTSTRING_SERVERYES_NO},	{kServerYesRowNo},	{0},	{0},	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_ONLINE_ACCESS,	{TEXTSTRING_SERVERYES_YES},	{kServerYesRowYes},	{0},	{0},	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The multiplayer page for a game started by a lobby, as its host.
static AVPMENU_ELEMENT AvPMenu_Multiplayer_LobbiedServer[]=
{
	{AVPMENU_ELEMENT_TEXTFIELD,	{TEXTSTRING_MULTIPLAYER_PLAYERNAME},	{NET_PLAYERNAMELENGTH-1},	{(int*)MP_PlayerName},	{0},	TEXTSTRING_MULTIPLAYER_PLAYERNAME_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_CONTINUE},	{AVPMENU_MULTIPLAYER_CONFIG},	{0},	{0},	TEXTSTRING_MULTIPLAYER_CONTINUETOCONFIG_HELP},

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The multiplayer page for a game started by a lobby, as a joiner.
static AVPMENU_ELEMENT AvPMenu_Multiplayer_LobbiedClient[]=
{
	{AVPMENU_ELEMENT_TEXTFIELD,		{TEXTSTRING_MULTIPLAYER_PLAYERNAME},	{NET_PLAYERNAMELENGTH-1},	{(int*)MP_PlayerName},	{0},	TEXTSTRING_MULTIPLAYER_PLAYERNAME_HELP},
	{AVPMENU_ELEMENT_JOINLOBBIED,	{TEXTSTRING_MULTIPLAYER_CONTINUE},	{AVPMENU_MULTIPLAYER_JOINING},	{0},	{0},	TEXTSTRING_MULTIPLAYER_CONTINUETOCONFIG_HELP},

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The skirmish page: the player's name, and on to its settings.
static AVPMENU_ELEMENT AvPMenu_Multiplayer_Skirmish[]=
{
	{AVPMENU_ELEMENT_TEXTFIELD,	{TEXTSTRING_MULTIPLAYER_PLAYERNAME},	{NET_PLAYERNAMELENGTH-1},	{(int*)MP_PlayerName},	{0},	TEXTSTRING_MULTIPLAYER_PLAYERNAME_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_CONTINUE},	{AVPMENU_MULTIPLAYER_CONFIG},	{0},	{0},	TEXTSTRING_MULTIPLAYER_CONTINUETOCONFIG_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page for starting a game: its name, the species, the game style, the level, and Start.
static AVPMENU_ELEMENT AvPMenu_MultiplayerStartGame[]=
{
	{AVPMENU_ELEMENT_TEXTFIELD, 	{TEXTSTRING_MULTIPLAYER_SESSIONNAME},	{MAX_MULTIPLAYER_NAME_LENGTH},	{(int*)MP_SessionName}},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_SPECIES},		{2},								{&MP_Species},		{TEXTSTRING_MULTIPLAYER_MARINE}},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_GAMESTYLE},	{3},								{&MP_GameStyle},		{TEXTSTRING_MULTIPLAYER_DEATHMATCH}},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ENVIRONMENT}, {MAX_NO_OF_MULTIPLAYER_EPISODES-1},	{&MP_LevelNumber},	{TEXTSTRING_MULTIPLAYERLEVELS_1}},
	{AVPMENU_ELEMENT_STARTMPGAME,	{TEXTSTRING_LEVELSELECT_START},	{0}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The join page: Find Games.
static AVPMENU_ELEMENT AvPMenu_MultiplayerJoinGame[]=
{
	{AVPMENU_ELEMENT_GOTOMENU,		{TEXTSTRING_MULTIPLAYER_FINDGAMES},	{AVPMENU_MULTIPLAYERSELECTSESSION},	{0},	{0},	TEXTSTRING_MULTIPLAYER_FINDGAMES_HELP},
	// (Removed 2026-11-10 by Melanikus for the AvP port, the owner's ruling for beta.2: "Everything over nyc3": Open address, as a game at a typed address is plain.)
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page of a game being joined: its name, style and level shown, the species chosen, and Start.
static AVPMENU_ELEMENT AvPMenu_MultiplayerJoinGame2[]=
{
	{AVPMENU_ELEMENT_DUMMYTEXTFIELD,	{TEXTSTRING_MULTIPLAYER_SESSIONNAME},	{MAX_MULTIPLAYER_NAME_LENGTH},		{(int*)MP_SessionName}},
	{AVPMENU_ELEMENT_TEXTSLIDER,		{TEXTSTRING_MULTIPLAYER_SPECIES},		{2},									{&MP_Species},		{TEXTSTRING_MULTIPLAYER_MARINE}},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_GAMESTYLE},	{1},									{&MP_GameStyle},		{TEXTSTRING_MULTIPLAYER_DEATHMATCH}},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ENVIRONMENT}, {MAX_NO_OF_MULTIPLAYER_EPISODES-1},	{&MP_LevelNumber},	{TEXTSTRING_MULTIPLAYERLEVELS_1}},
	{AVPMENU_ELEMENT_JOINMPGAME,		{TEXTSTRING_LEVELSELECT_START},		{0}},
	{AVPMENU_ELEMENT_ENDOFMENU}

};

// The page of games found: the Search box and the Refresh row, then a row for each of up to 10 games (MakeSelectSessionMenu)
static AVPMENU_ELEMENT AvPMenu_MultiplayerSelectSession[]=
{
	{AVPMENU_ELEMENT_ENDOFMENU}, // Search
	{AVPMENU_ELEMENT_ENDOFMENU}, // Refresh
	{AVPMENU_ELEMENT_ENDOFMENU}, // 1
	{AVPMENU_ELEMENT_ENDOFMENU}, // 2
	{AVPMENU_ELEMENT_ENDOFMENU}, // 3
	{AVPMENU_ELEMENT_ENDOFMENU}, // 4
	{AVPMENU_ELEMENT_ENDOFMENU}, // 5
	{AVPMENU_ELEMENT_ENDOFMENU}, // 6
	{AVPMENU_ELEMENT_ENDOFMENU}, // 7
	{AVPMENU_ELEMENT_ENDOFMENU}, // 8
	{AVPMENU_ELEMENT_ENDOFMENU}, // 9
	{AVPMENU_ELEMENT_ENDOFMENU}, // 10

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page of ways to connect, written by MakeConnectionSelectMenu.
static AVPMENU_ELEMENT AvPMenu_MultiplayerConnection[]=
{
	{AVPMENU_ELEMENT_ENDOFMENU}, // 1
	{AVPMENU_ELEMENT_ENDOFMENU}, // 2
	{AVPMENU_ELEMENT_ENDOFMENU}, // 3
	{AVPMENU_ELEMENT_ENDOFMENU}, // 4
	{AVPMENU_ELEMENT_ENDOFMENU}, // 5

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page for typing an address to join at: the address, a name to keep it under, Connect, and Load a kept address.
static AVPMENU_ELEMENT AvPMenu_MultiplayerOpenAddress[]=
{
	{AVPMENU_ELEMENT_TEXTFIELD, {TEXTSTRING_MULTIPLAYER_ADDRESS},	{MAX_IPADDRESS_LENGTH},	{(int*)IPAddressString},	{0},	TEXTSTRING_MPHELP_IPADDRESS},
	{AVPMENU_ELEMENT_TEXTFIELD, {TEXTSTRING_FILENAME}, {20},	{(int*)IP_Address_Name},	{0},	TEXTSTRING_MPHELP_ADDRESSDESCRIPTION},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_OKTOCONNECT},	{AVPMENU_MULTIPLAYERSELECTSESSION},	{0},	{0},	TEXTSTRING_MULTIPLAYER_OKTOCONNECT_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_LOADADDRESS},	{AVPMENU_MULTIPLAYER_LOADIPADDRESS},	{0},	{0},	TEXTSTRING_MPHELP_LOADADDRESS},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The multiplayer settings page of a host: every setting of the game, its level and its weapons.
AVPMENU_ELEMENT AvPMenu_Multiplayer_Config[]=
{
	{AVPMENU_ELEMENT_RESETMPCONFIG,	{TEXTSTRING_CONTROLS_RESETTODEFAULT},	{0},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_CONTROLS_RESETTODEFAULT_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_LOADCONFIG},	{AVPMENU_MULTIPLAYER_LOADCONFIG},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_MULTIPLAYER_LOADCONFIG_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_SAVECONFIG},	{AVPMENU_MULTIPLAYER_SAVECONFIG},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_MULTIPLAYER_SAVECONFIG_HELP},
	
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_LEVELSELECT_START},	{AVPMENU_MULTIPLAYER_SPECIES_HOST},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_LEVELSELECT_START_HELP},
	
	{AVPMENU_ELEMENT_TEXTFIELD,	{TEXTSTRING_MULTIPLAYER_SESSIONNAME},	{MAX_MULTIPLAYER_NAME_LENGTH},	{(int*)MP_SessionName},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_SESSIONNAME},

#ifdef MPLAYER_DEMO
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_GAMESTYLE},	{1},								{(int*)&netGameData.gameType},		{TEXTSTRING_MULTIPLAYER_DEATHMATCH},	TEXTSTRING_MPHELP_GAMESTYLE_DEATHMATCH},
#else
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_GAMESTYLE},	{5},								{(int*)&netGameData.gameType},		{TEXTSTRING_MULTIPLAYER_DEATHMATCH},	TEXTSTRING_MPHELP_GAMESTYLE_DEATHMATCH},
#endif
	// values initialised later
	{AVPMENU_ELEMENT_TEXTSLIDER_POINTER,	{TEXTSTRING_MULTIPLAYER_ENVIRONMENT}, {0},	{&netGameData.levelNumber},	{0},	TEXTSTRING_MPHELP_ENVIRONMENT},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DIFFICULTY_LEVEL},	{2},	{&netGameData.coopDifficulty},	{TEXTSTRING_DIFFICULTY_EASY},	TEXTSTRING_MPHELP_CAMPAIGN_DIFFICULTY},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_GAMESPEED},	{3},								{(int*)&netGameData.gameSpeed},		{TEXTSTRING_MULTIPLAYER_70PERCENT},	TEXTSTRING_MPHELP_GAMESPEED},

	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_SCORELIMIT},	{1000000},	{&netGameData.scoreLimit},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_SCORELIMIT,	TEXTSTRING_MULTIPLAYER_NOSCORELIMIT},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_TIMELIMIT},	{255},	{&netGameData.timeLimit},			{TEXTSTRING_MULTIPLAYER_MINUTES},	TEXTSTRING_MPHELP_TIMELIMIT,	TEXTSTRING_MULTIPLAYER_NOTIMELIMIT},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_INVULNTIME},	{255},	{&netGameData.invulnerableTime},	{TEXTSTRING_MULTIPLAYER_SECONDS},	TEXTSTRING_MPHELP_INVULNTIME,	TEXTSTRING_BLANK},
	
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXPREDATOR},				{8},	{&netGameData.maxPredator},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXCHARACTER,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXALIEN},				{8},	{&netGameData.maxAlien},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXCHARACTER,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE},				{8},	{&netGameData.maxMarine},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXCHARACTER,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_GENERAL},		{8},	{&netGameData.maxMarineGeneral},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_PULSERIFLE},	{8},	{&netGameData.maxMarinePulseRifle},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_SMARTGUN},		{8},	{&netGameData.maxMarineSmartgun},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_FLAMER},		{8},	{&netGameData.maxMarineFlamer},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_SADAR},			{8},	{&netGameData.maxMarineSadar},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_GRENADE},		{8},	{&netGameData.maxMarineGrenade},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_MINIGUN},		{8},	{&netGameData.maxMarineMinigun},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_SKEETER},		{8},	{&netGameData.maxMarineSmartDisc},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_PISTOLS},		{8},	{&netGameData.maxMarinePistols},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_SHOTGUN},		{8},	{&netGameData.maxMarineShotgun},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_REVOLVER},		{8},	{&netGameData.maxMarineRevolver},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_M79},		{8},	{&netGameData.maxMarineM79},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SMARTGUN},	{1},	{&netGameData.allowSmartgun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_FLAMER},	{1},	{&netGameData.allowFlamer},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SADAR},	{1},	{&netGameData.allowSadar},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_GRENADELAUNCHER},	{1},	{&netGameData.allowGrenadeLauncher},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MINIGUN},	{1},	{&netGameData.allowMinigun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SKEETER},	{1},	{&netGameData.allowSmartDisc},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MARINE_PISTOLS},	{1},	{&netGameData.allowPistols},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SHOTGUN},	{1},	{&netGameData.allowShotgun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_REVOLVER},	{1},	{&netGameData.allowRevolver},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_M79},	{1},	{&netGameData.allowM79},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_STAFF},	{1},	{&netGameData.allowStaff},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_DISC},	{1},	{&netGameData.allowDisc},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_PISTOL},	{1},	{&netGameData.allowPistol},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_PLASMACASTER},	{1},	{&netGameData.allowPlasmaCaster},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SPEARGUN},	{1},	{&netGameData.allowSpeargun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MEDICOMP},	{1},	{&netGameData.allowMedicomp},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_DYNAMICSCORING},	{1},	{&netGameData.useDynamicScoring},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_DYNAMICSCORING},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_CHARACTERSCORING},	{1},	{&netGameData.useCharacterKillValues},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_CHARACTERSCORING},
	
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_BASEKILLVALUE},	{255},	{&netGameData.baseKillValue},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_BASEKILLVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_ALIENVALUE},	{255},	{&netGameData.characterKillValues[NGCT_Alien]},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_ALIENVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MARINEVALUE},	{255},	{&netGameData.characterKillValues[NGCT_Marine]},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MARINEVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_PREDATORVALUE},	{255},	{&netGameData.characterKillValues[NGCT_Predator]},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_PREDATORVALUE,	TEXTSTRING_BLANK},

	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_ALIENVALUE},	{255},	{&netGameData.aiKillValues[0]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_PREDALIENVALUE},	{255},	{&netGameData.aiKillValues[1]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_PRAETORIANVALUE},	{255},	{&netGameData.aiKillValues[2]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_LIVES},	{255},	{&netGameData.maxLives},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_LIVES,	TEXTSTRING_MULTIPLAYER_INFINITE},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_SHAREDLIVES},	{1},	{&netGameData.useSharedLives},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_SHAREDLIVES},

	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_RESPAWN_POINTS},	{1000000},	{&netGameData.pointsForRespawn},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_RESPAWN_POINTS,	TEXTSTRING_MULTIPLAYER_RESPAWN_POINTS_NO},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_RESPAWN_TIME},	{255},	{&netGameData.timeForRespawn},	{TEXTSTRING_MULTIPLAYER_SECONDS},	TEXTSTRING_MPHELP_RESPAWN_TIME,	TEXTSTRING_MULTIPLAYER_RESPAWN_TIME_NO},
	
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_PREDESTROYLIGHTS},	{1},	{&netGameData.preDestroyLights},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_PREDESTROYLIGHTS},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_NOFRIENDLYFIRE},	{1},	{&netGameData.disableFriendlyFire},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_NOFRIENDLYFIRE},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_FALLINGDAMAGE},	{1},	{&netGameData.fallingDamage},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_FALLINGDAMAGE},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_PISTOLINFINITEAMMO},	{1},	{&netGameData.pistolInfiniteAmmo},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_PISTOLINFINITEAMMO},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_SPECIALISTPISTOLS},	{1},	{&netGameData.specialistPistols},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_SPECIALISTPISTOLS},

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The multiplayer settings page of a joiner: the host's settings, shown, not chosen.
AVPMENU_ELEMENT AvPMenu_Multiplayer_Config_Join[]=
{
	{AVPMENU_ELEMENT_GOTOMENU, 	{TEXTSTRING_LEVELSELECT_START},	{AVPMENU_MULTIPLAYER_SPECIES_JOIN},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_LEVELSELECT_START_HELP},
	
	{AVPMENU_ELEMENT_DUMMYTEXTFIELD, 	{TEXTSTRING_MULTIPLAYER_SESSIONNAME},	{MAX_MULTIPLAYER_NAME_LENGTH},	{(int*)MP_SessionName},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_SESSIONNAME},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_GAMESTYLE},	{5},								{(int*)&netGameData.gameType},		{TEXTSTRING_MULTIPLAYER_DEATHMATCH},	TEXTSTRING_MPHELP_GAMESTYLE_DEATHMATCH},
	//values initialised later
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER_POINTER,	{TEXTSTRING_MULTIPLAYER_ENVIRONMENT}, {0},	{&netGameData.levelNumber},	{0},	TEXTSTRING_MPHELP_ENVIRONMENT},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_DIFFICULTY_LEVEL},	{2},	{&netGameData.coopDifficulty},	{TEXTSTRING_DIFFICULTY_EASY},	TEXTSTRING_MPHELP_CAMPAIGN_DIFFICULTY},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_GAMESPEED},	{3},								{(int*)&netGameData.gameSpeed},		{TEXTSTRING_MULTIPLAYER_70PERCENT},	TEXTSTRING_MPHELP_GAMESPEED},

	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_SCORELIMIT},	{1000000},	{&netGameData.scoreLimit},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_SCORELIMIT,	TEXTSTRING_MULTIPLAYER_NOSCORELIMIT},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_TIMELIMIT},	{255},	{&netGameData.timeLimit},			{TEXTSTRING_MULTIPLAYER_MINUTES},	TEXTSTRING_MPHELP_TIMELIMIT,	TEXTSTRING_MULTIPLAYER_NOTIMELIMIT},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_INVULNTIME},	{255},	{&netGameData.invulnerableTime},	{TEXTSTRING_MULTIPLAYER_SECONDS},	TEXTSTRING_MPHELP_INVULNTIME,	TEXTSTRING_BLANK},
	
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXPREDATOR},				{8},	{&netGameData.maxPredator},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXCHARACTER,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXALIEN},				{8},	{&netGameData.maxAlien},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXCHARACTER,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE},				{8},	{&netGameData.maxMarine},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXCHARACTER,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_GENERAL},		{8},	{&netGameData.maxMarineGeneral},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_PULSERIFLE},	{8},	{&netGameData.maxMarinePulseRifle},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_SMARTGUN},		{8},	{&netGameData.maxMarineSmartgun},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_FLAMER},		{8},	{&netGameData.maxMarineFlamer},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_SADAR},			{8},	{&netGameData.maxMarineSadar},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_GRENADE},		{8},	{&netGameData.maxMarineGrenade},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_MINIGUN},		{8},	{&netGameData.maxMarineMinigun},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_SKEETER},		{8},	{&netGameData.maxMarineSmartDisc},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_PISTOLS},		{8},	{&netGameData.maxMarinePistols},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_SHOTGUN},		{8},	{&netGameData.maxMarineShotgun},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_REVOLVER},		{8},	{&netGameData.maxMarineRevolver},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MAXMARINE_M79},		{8},	{&netGameData.maxMarineM79},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MAXSPECIALIST,	TEXTSTRING_BLANK},

	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SMARTGUN},	{1},	{&netGameData.allowSmartgun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_FLAMER},	{1},	{&netGameData.allowFlamer},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SADAR},	{1},	{&netGameData.allowSadar},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_GRENADELAUNCHER},	{1},	{&netGameData.allowGrenadeLauncher},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MINIGUN},	{1},	{&netGameData.allowMinigun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SKEETER},	{1},	{&netGameData.allowSmartDisc},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MARINE_PISTOLS},	{1},	{&netGameData.allowPistols},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SHOTGUN},	{1},	{&netGameData.allowShotgun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_REVOLVER},	{1},	{&netGameData.allowRevolver},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_M79},	{1},	{&netGameData.allowM79},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_STAFF},	{1},	{&netGameData.allowStaff},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_DISC},	{1},	{&netGameData.allowDisc},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_PISTOL},	{1},	{&netGameData.allowPistol},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_PLASMACASTER},	{1},	{&netGameData.allowPlasmaCaster},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SPEARGUN},	{1},	{&netGameData.allowSpeargun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MEDICOMP},	{1},	{&netGameData.allowMedicomp},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},

	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_DYNAMICSCORING},	{1},	{&netGameData.useDynamicScoring},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_DYNAMICSCORING},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_CHARACTERSCORING},	{1},	{&netGameData.useCharacterKillValues},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_CHARACTERSCORING},
	
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_BASEKILLVALUE},	{255},	{&netGameData.baseKillValue},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_BASEKILLVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_ALIENVALUE},	{255},	{&netGameData.characterKillValues[NGCT_Alien]},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_ALIENVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_MARINEVALUE},	{255},	{&netGameData.characterKillValues[NGCT_Marine]},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_MARINEVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_PREDATORVALUE},	{255},	{&netGameData.characterKillValues[NGCT_Predator]},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_PREDATORVALUE,	TEXTSTRING_BLANK},

	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_ALIENVALUE},	{255},	{&netGameData.aiKillValues[0]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_PREDALIENVALUE},	{255},	{&netGameData.aiKillValues[1]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_PRAETORIANVALUE},	{255},	{&netGameData.aiKillValues[2]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_LIVES},	{255},	{&netGameData.maxLives},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_LIVES,	TEXTSTRING_MULTIPLAYER_INFINITE},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_SHAREDLIVES},	{1},	{&netGameData.useSharedLives},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_SHAREDLIVES},

	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_RESPAWN_POINTS},	{1000000},	{&netGameData.pointsForRespawn},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_RESPAWN_POINTS,	TEXTSTRING_MULTIPLAYER_RESPAWN_POINTS_NO},
	{AVPMENU_ELEMENT_DUMMYNUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_RESPAWN_TIME},	{255},	{&netGameData.timeForRespawn},	{TEXTSTRING_MULTIPLAYER_SECONDS},	TEXTSTRING_MPHELP_RESPAWN_TIME,	TEXTSTRING_MULTIPLAYER_RESPAWN_TIME_NO},
	
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_PREDESTROYLIGHTS},	{1},	{&netGameData.preDestroyLights},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_PREDESTROYLIGHTS},

	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_NOFRIENDLYFIRE},	{1},	{&netGameData.disableFriendlyFire},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_NOFRIENDLYFIRE},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_FALLINGDAMAGE},	{1},	{&netGameData.fallingDamage},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_FALLINGDAMAGE},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_PISTOLINFINITEAMMO},	{1},	{&netGameData.pistolInfiniteAmmo},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_PISTOLINFINITEAMMO},
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_SPECIALISTPISTOLS},	{1},	{&netGameData.specialistPistols},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_SPECIALISTPISTOLS},

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The skirmish settings page.
AVPMENU_ELEMENT AvPMenu_Skirmish_Config[]=
{
	{AVPMENU_ELEMENT_RESETMPCONFIG,	{TEXTSTRING_CONTROLS_RESETTODEFAULT},	{0},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_CONTROLS_RESETTODEFAULT_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_LOADCONFIG},	{AVPMENU_MULTIPLAYER_LOADCONFIG},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_MULTIPLAYER_LOADCONFIG_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MULTIPLAYER_SAVECONFIG},	{AVPMENU_MULTIPLAYER_SAVECONFIG},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_MULTIPLAYER_SAVECONFIG_HELP},
	
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_LEVELSELECT_START},	{AVPMENU_MULTIPLAYER_SPECIES_HOST},	{0},	{TEXTSTRING_BLANK},	TEXTSTRING_LEVELSELECT_START_HELP},
	
	//values initialised later
	{AVPMENU_ELEMENT_TEXTSLIDER_POINTER,	{TEXTSTRING_MULTIPLAYER_ENVIRONMENT}, {0},	{&netGameData.levelNumber},	{0},	TEXTSTRING_MPHELP_ENVIRONMENT},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DIFFICULTY_LEVEL},	{2},	{&netGameData.coopDifficulty},	{TEXTSTRING_DIFFICULTY_EASY},	TEXTSTRING_MPHELP_CAMPAIGN_DIFFICULTY},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_GAMESPEED},	{3},								{(int*)&netGameData.gameSpeed},		{TEXTSTRING_MULTIPLAYER_70PERCENT},	TEXTSTRING_MPHELP_GAMESPEED},

	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_SCORELIMIT},	{1000000},	{&netGameData.scoreLimit},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_SCORELIMIT,	TEXTSTRING_MULTIPLAYER_NOSCORELIMIT},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_TIMELIMIT},	{255},	{&netGameData.timeLimit},			{TEXTSTRING_MULTIPLAYER_MINUTES},	TEXTSTRING_MPHELP_TIMELIMIT,	TEXTSTRING_MULTIPLAYER_NOTIMELIMIT},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_INVULNTIME},	{255},	{&netGameData.invulnerableTime},	{TEXTSTRING_MULTIPLAYER_SECONDS},	TEXTSTRING_MPHELP_INVULNTIME,	TEXTSTRING_BLANK},
	
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SMARTGUN},	{1},	{&netGameData.allowSmartgun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_FLAMER},	{1},	{&netGameData.allowFlamer},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SADAR},	{1},	{&netGameData.allowSadar},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_GRENADELAUNCHER},	{1},	{&netGameData.allowGrenadeLauncher},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MINIGUN},	{1},	{&netGameData.allowMinigun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SKEETER},	{1},	{&netGameData.allowSmartDisc},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MARINE_PISTOLS},	{1},	{&netGameData.allowPistols},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SHOTGUN},	{1},	{&netGameData.allowShotgun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_REVOLVER},	{1},	{&netGameData.allowRevolver},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_M79},	{1},	{&netGameData.allowM79},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_STAFF},	{1},	{&netGameData.allowStaff},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_DISC},	{1},	{&netGameData.allowDisc},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_PISTOL},	{1},	{&netGameData.allowPistol},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_PLASMACASTER},	{1},	{&netGameData.allowPlasmaCaster},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_SPEARGUN},	{1},	{&netGameData.allowSpeargun},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ALLOW_MEDICOMP},	{1},	{&netGameData.allowMedicomp},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_ALLOWEAPON_PRED},
	
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_BASEKILLVALUE},	{255},	{&netGameData.baseKillValue},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_BASEKILLVALUE,	TEXTSTRING_BLANK},

	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_ALIENVALUE},	{255},	{&netGameData.aiKillValues[0]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_PREDALIENVALUE},	{255},	{&netGameData.aiKillValues[1]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_AI_PRAETORIANVALUE},	{255},	{&netGameData.aiKillValues[2]},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_AIVALUE,	TEXTSTRING_BLANK},
	
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_LIVES},	{255},	{&netGameData.maxLives},	{TEXTSTRING_BLANK},	TEXTSTRING_MPHELP_LIVES,	TEXTSTRING_MULTIPLAYER_INFINITE},

	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_RESPAWN_POINTS},	{1000000},	{&netGameData.pointsForRespawn},	{TEXTSTRING_MULTIPLAYER_POINTS},	TEXTSTRING_MPHELP_RESPAWN_POINTS,	TEXTSTRING_MULTIPLAYER_RESPAWN_POINTS_NO},
	{AVPMENU_ELEMENT_NUMBERFIELD,	{TEXTSTRING_MULTIPLAYER_RESPAWN_TIME},	{255},	{&netGameData.timeForRespawn},	{TEXTSTRING_MULTIPLAYER_SECONDS},	TEXTSTRING_MPHELP_RESPAWN_TIME,	TEXTSTRING_MULTIPLAYER_RESPAWN_TIME_NO},
	
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_PREDESTROYLIGHTS},	{1},	{&netGameData.preDestroyLights},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_PREDESTROYLIGHTS},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_FALLINGDAMAGE},	{1},	{&netGameData.fallingDamage},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_FALLINGDAMAGE},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_PISTOLINFINITEAMMO},	{1},	{&netGameData.pistolInfiniteAmmo},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_PISTOLINFINITEAMMO},

	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_SPECIALISTPISTOLS},	{1},	{&netGameData.specialistPistols},	{TEXTSTRING_NO},	TEXTSTRING_MPHELP_SPECIALISTPISTOLS},

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page where a host chooses the species, or marine kind, to play.
static AVPMENU_ELEMENT AvPMenu_Multiplayer_Species_Host[]=
{
	{AVPMENU_ELEMENT_SPECIES_TEXTSLIDER,		{TEXTSTRING_MULTIPLAYER_SPECIES},		{kClassSliderLast},	{&MP_Species},		{TEXTSTRING_MULTIPLAYER_MARINE},	TEXTSTRING_MULTIPLAYER_SPECIES_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,		{TEXTSTRING_MULTIPLAYER_SIDEARM},		{1},	{&MP_Sidearm},		{TEXTSTRING_SIDEARM_PISTOL},	TEXTSTRING_MPHELP_SIDEARM},
	{AVPMENU_ELEMENT_STARTMPGAME,		{TEXTSTRING_LEVELSELECT_START},		{0},	{0},	{0},	TEXTSTRING_MULTIPLAYER_START2_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page where a joiner chooses the species, or marine kind, to play.
static AVPMENU_ELEMENT AvPMenu_Multiplayer_Species_Join[]=
{
	{AVPMENU_ELEMENT_SPECIES_TEXTSLIDER,		{TEXTSTRING_MULTIPLAYER_SPECIES},		{kClassSliderLast},	{&MP_Species},		{TEXTSTRING_MULTIPLAYER_MARINE},	TEXTSTRING_MULTIPLAYER_SPECIES_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,		{TEXTSTRING_MULTIPLAYER_SIDEARM},		{1},	{&MP_Sidearm},		{TEXTSTRING_SIDEARM_PISTOL},	TEXTSTRING_MPHELP_SIDEARM},
	{AVPMENU_ELEMENT_JOINMPGAME,		{TEXTSTRING_LEVELSELECT_START},		{0},	{0},	{0},	TEXTSTRING_MULTIPLAYER_START2_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

char MP_Config_Name[22];   // the name typed for a multiplayer configuration to be saved
char MP_Config_Description[202]="";   // the description typed for it

// The page for saving a multiplayer configuration: its name and its description.
static AVPMENU_ELEMENT AvPMenu_Multiplayer_SaveConfig[] =
{
	{AVPMENU_ELEMENT_TEXTFIELD,		{TEXTSTRING_FILENAME}, {20},	{(int*)MP_Config_Name},	{0},	TEXTSTRING_CONFIGFILENAME_HELP},
	{AVPMENU_ELEMENT_TEXTFIELD_SMALLWRAPPED,	{TEXTSTRING_DESCRIPTION}, {200},	{(int*)MP_Config_Description},	{0},	TEXTSTRING_CONFIGDESCRIPTION_HELP},
	{AVPMENU_ELEMENT_SAVEMPCONFIG,		{TEXTSTRING_SAVEFILE},	{AVPMENU_MULTIPLAYER_CONFIG},	{0},	{0},	TEXTSTRING_CONFIGSAVEFILE_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page asking whether to delete a multiplayer configuration: No, Yes.
static AVPMENU_ELEMENT AvPMenu_Multiplayer_DeleteConfig[] =
{
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_NO},	{AVPMENU_MULTIPLAYER_CONFIG},	{0},	{0},	TEXTSTRING_DELETECONFIGURATION_HELP},
	{AVPMENU_ELEMENT_DELETEMPCONFIG,	{TEXTSTRING_YES},	{0},	{0},	{0},	TEXTSTRING_DELETECONFIGURATION_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page shown while a game is joined: how far the join has got.
static AVPMENU_ELEMENT AvPMenu_Multiplayer_Joining[] =
{
	{AVPMENU_ELEMENT_DUMMYTEXTSLIDER, 	{TEXTSTRING_BLANK},	{1},	{&netGameData.joiningGameStatus},	{TEXTSTRING_MULTIPLAYER_WAITSTART},	TEXTSTRING_MULTIPLAYER_WAIT_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The in-game menus' first page in single player: resume, save, load, restart, mouse, joystick, keys, sound and video, quit to the main menus.
static AVPMENU_ELEMENT AvPMenu_InGame[] =
{
	{AVPMENU_ELEMENT_RESUMEGAME,{TEXTSTRING_INGAMEMENU_RESUMEGAME},			{0}},
#if SAVE_GAME_ON
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_SAVEGAME},						{AVPMENU_SAVEGAME}},
	{AVPMENU_ELEMENT_GOTOMENU, {TEXTSTRING_LOADGAME},						{AVPMENU_LOADGAME}},
#endif
	{AVPMENU_ELEMENT_RESTARTGAME, {TEXTSTRING_INGAMEMENU_RESTARTMISSION},	{0}},
	{AVPMENU_ELEMENT_GOTOMENU,    {TEXTSTRING_MOUSECONTROLS_TITLE},			{AVPMENU_CONTROLS}},
	{AVPMENU_ELEMENT_GOTOMENU,    {TEXTSTRING_JOYSTICKCONTROLS_TITLE},		{AVPMENU_JOYSTICKCONTROLS}},
	{AVPMENU_ELEMENT_GOTOMENU,    {TEXTSTRING_MARINEKEYCONTROLS_TITLE},		{AVPMENU_MARINEKEYCONFIG}},
	{AVPMENU_ELEMENT_GOTOMENU,    {TEXTSTRING_AVOPTIONS_TITLE},				{AVPMENU_INGAMEAVOPTIONS}},
	{AVPMENU_ELEMENT_QUITGAME,    {TEXTSTRING_INGAMEMENU_QUITTOMAINMENU},	{0}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The pause menu in a co-op campaign. The game carries on behind it, as in any network game, so every row's help line says so. Quit is a
// question first on the host's machine, because leaving ends the game for everyone: coop_menu.cpp makes the last row that as the menu opens.
AVPMENU_ELEMENT AvPMenu_InCoopGame[] =
{
	{AVPMENU_ELEMENT_RESUMEGAME,	{TEXTSTRING_INGAMEMENU_RESUMEGAME},	{0},	{0},	{0},	TEXTSTRING_COOP_GAME_CARRIES_ON},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_COOP_PLAYERS_ROW},	{AVPMENU_COOP_PLAYERS},	{0},	{0},	TEXTSTRING_COOP_GAME_CARRIES_ON},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MOUSECONTROLS_TITLE},	{AVPMENU_CONTROLS},	{0},	{0},	TEXTSTRING_COOP_GAME_CARRIES_ON},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_JOYSTICKCONTROLS_TITLE},	{AVPMENU_JOYSTICKCONTROLS},	{0},	{0},	TEXTSTRING_COOP_GAME_CARRIES_ON},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MARINEKEYCONTROLS_TITLE},	{AVPMENU_MARINEKEYCONFIG},	{0},	{0},	TEXTSTRING_COOP_GAME_CARRIES_ON},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_AVOPTIONS_TITLE},	{AVPMENU_INGAMEAVOPTIONS},	{0},	{0},	TEXTSTRING_COOP_GAME_CARRIES_ON},
	{AVPMENU_ELEMENT_QUITGAME,	{TEXTSTRING_INGAMEMENU_QUITTOMAINMENU},	{0},	{0},	{0},	TEXTSTRING_COOP_GAME_CARRIES_ON},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// Who's in and alive. One row for each place on the list of players, then on the host's machine one Remove row for each other player.
// coop_menu.cpp fills them in every frame, because players come and go behind this page. Each stays the end of the page until it's a row.
AVPMENU_ELEMENT AvPMenu_CoopPlayers[] =
{
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The host's question before leaving. No comes first, so a key pressed by mistake doesn't end the game for everyone.
static AVPMENU_ELEMENT AvPMenu_CoopHostQuits[] =
{
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_NO},	{AVPMENU_INGAME},	{0},	{0},	TEXTSTRING_COOP_HOST_QUITS},
	{AVPMENU_ELEMENT_QUITGAME,	{TEXTSTRING_YES},	{0},	{0},	{0},	TEXTSTRING_COOP_HOST_QUITS},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The in-game menus' first page in a network game (no restart).
static AVPMENU_ELEMENT AvPMenu_InNetGame[] =
{
	{AVPMENU_ELEMENT_RESUMEGAME, {TEXTSTRING_INGAMEMENU_RESUMEGAME},		{0}},
	{AVPMENU_ELEMENT_GOTOMENU,	 {TEXTSTRING_MOUSECONTROLS_TITLE},			{AVPMENU_CONTROLS}},
	{AVPMENU_ELEMENT_GOTOMENU,	 {TEXTSTRING_JOYSTICKCONTROLS_TITLE},		{AVPMENU_JOYSTICKCONTROLS}},
	{AVPMENU_ELEMENT_GOTOMENU,	 {TEXTSTRING_MARINEKEYCONTROLS_TITLE}, 		{AVPMENU_MARINEKEYCONFIG}},
	{AVPMENU_ELEMENT_GOTOMENU,   {TEXTSTRING_AVOPTIONS_TITLE},				{AVPMENU_INGAMEAVOPTIONS}},
	{AVPMENU_ELEMENT_QUITGAME,   {TEXTSTRING_INGAMEMENU_QUITTOMAINMENU},	{0}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};


/*
extra +1 for marine auto weapon change option.
Not really necessary , since the marine has fewer options anyway (I think), but
I'll add it to keep things honest.
*/
static AVPMENU_ELEMENT AvPMenu_KeyConfig[NUMBER_OF_PREDATOR_INPUTS+2+1];

// The options page: the mouse, the joystick, and the three species' key set-up pages.
static AVPMENU_ELEMENT AvPMenu_Options[] =
{
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MOUSECONTROLS_TITLE},		{AVPMENU_CONTROLS},			{0},	{0},	TEXTSTRING_MOUSECONTROLS_TITLE_HELP},
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_JOYSTICKCONTROLS_TITLE},	{AVPMENU_JOYSTICKCONTROLS},	{0},	{0},	TEXTSTRING_JOYSTICKCONTROLS_TITLE_HELP},
#if !(MARINE_DEMO || ALIEN_DEMO)
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_PREDATORKEYCONTROLS_TITLE},	{AVPMENU_PREDATORKEYCONFIG},{0},	{0},	TEXTSTRING_PREDATORKEYCONTROLS_TITLE_HELP},
#endif
#if !(PREDATOR_DEMO || ALIEN_DEMO)
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_MARINEKEYCONTROLS_TITLE},	{AVPMENU_MARINEKEYCONFIG},	{0},	{0},	TEXTSTRING_MARINEKEYCONTROLS_TITLE_HELP},
#endif
#if !(PREDATOR_DEMO || MARINE_DEMO)
	{AVPMENU_ELEMENT_GOTOMENU,	{TEXTSTRING_ALIENKEYCONTROLS_TITLE},	{AVPMENU_ALIENKEYCONFIG},	{0},	{0},	TEXTSTRING_ALIENKEYCONTROLS_TITLE_HELP},
#endif
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The page for choosing the difficulty before a level.
static AVPMENU_ELEMENT AvPMenu_DifficultyLevelSelect[] =
{
	{AVPMENU_ELEMENT_DIFFICULTYLEVEL, {TEXTSTRING_DIFFICULTY_EASY},	  {0},	{0},	{0},	TEXTSTRING_DIFFICULTY_EASY_HELP},
	{AVPMENU_ELEMENT_DIFFICULTYLEVEL, {TEXTSTRING_DIFFICULTY_MEDIUM}, {0},	{0},	{0},	TEXTSTRING_DIFFICULTY_MEDIUM_HELP},
	{AVPMENU_ELEMENT_DIFFICULTYLEVEL, {TEXTSTRING_DIFFICULTY_HARD},   {0},	{0},	{0},	TEXTSTRING_DIFFICULTY_HARD_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The briefing page before a bonus level: start.
static AVPMENU_ELEMENT AvPMenu_BriefingBonus[] =
{
	{AVPMENU_ELEMENT_DIFFICULTYLEVEL, {TEXTSTRING_LEVELSELECT_START}},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The cheats page: the cheat, the species and the level.
static AVPMENU_ELEMENT AvPMenu_CheatOptions[] =
{
	{AVPMENU_ELEMENT_CHEATMODE_TEXTSLIDER,	{TEXTSTRING_MAINMENU_CHEATMODE},	{MAX_NUMBER_OF_CHEATMODES-1}, {&CheatMode_Active}, {TEXTSTRING_CHEATOPTIONS_1}, TEXTSTRING_CHEATOPTIONS_CHEATMODE_HELP},
	{AVPMENU_ELEMENT_CHEATMODE_SPECIES_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_SPECIES},		{2},	{&CheatMode_Species},		{TEXTSTRING_MULTIPLAYER_MARINE}, TEXTSTRING_CHEATOPTIONS_SPECIES_HELP},
	{AVPMENU_ELEMENT_CHEATMODE_ENVIRONMENT_TEXTSLIDER,	{TEXTSTRING_MULTIPLAYER_ENVIRONMENT}, {(MAX_NO_OF_MARINE_EPISODES+MAX_NO_OF_PREDATOR_EPISODES+MAX_NO_OF_ALIEN_EPISODES-1)},	{&CheatMode_Environment},	{TEXTSTRING_MARINELEVELS_1},	TEXTSTRING_CHEATOPTIONS_ENVIRONMENT_HELP},
	{AVPMENU_ELEMENT_STARTLEVELWITHCHEAT, {TEXTSTRING_LEVELSELECT_START},			{0}},

	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The detail page: decals, light coronas, decals on characters, explosions that deform, character and particle detail, and Use these settings.
static AVPMENU_ELEMENT AvPMenu_DetailLevels[] =
{
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DETAILLEVELS_DECALNUMBER},			{3},	{&MenuDetailLevelOptions.DecalNumber},			{TEXTSTRING_DETAILLEVELS_VERYLOW},	TEXTSTRING_DETAILLEVELS_DECALNUMBER_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DETAILLEVELS_LIGHTCORONAS},			{1},	{&MenuDetailLevelOptions.LightCoronas},			{TEXTSTRING_DETAILLEVELS_OFF},		TEXTSTRING_DETAILLEVELS_LIGHTCORONAS_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DETAILLEVELS_DECALSONCHARACTERS},	{1},	{&MenuDetailLevelOptions.DecalsOnCharacters},		{TEXTSTRING_DETAILLEVELS_OFF},		TEXTSTRING_DETAILLEVELS_DECALSONCHARACTERS_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DETAILLEVELS_DEFORMABLEEXPLOSIONS},	{1},	{&MenuDetailLevelOptions.DeformableExplosions},	{TEXTSTRING_DETAILLEVELS_OFF},		TEXTSTRING_DETAILLEVELS_DEFORMABLEEXPLOSIONS_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DETAILLEVELS_CHARACTERCOMPLEXITY},	{3},	{&MenuDetailLevelOptions.CharacterComplexity},	{TEXTSTRING_DETAILLEVELS_VERYLOW},	TEXTSTRING_DETAILLEVELS_CHARACTERCOMPLEXITY_HELP},
	{AVPMENU_ELEMENT_TEXTSLIDER,	{TEXTSTRING_DETAILLEVELS_PARTICLECOMPLEXITY},	{1},	{&MenuDetailLevelOptions.ParticleComplexity},		{TEXTSTRING_DETAILLEVELS_OFF},		TEXTSTRING_DETAILLEVELS_PARTICLECOMPLEXITY_HELP},
	{AVPMENU_ELEMENT_SAVESETTINGS,	{TEXTSTRING_AVOPTIONS_USETHESESETTINGS},		{0},	{0},												{0}, 									TEXTSTRING_AVOPTIONS_USETHESESETTINGS_HELP},
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The load page: one row for each save slot.
static AVPMENU_ELEMENT AvPMenu_LoadGame[] =
{
	{AVPMENU_ELEMENT_LOADGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_LOADGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_LOADGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_LOADGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_LOADGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_LOADGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_LOADGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_LOADGAME_INSTRUCTIONS},

	{AVPMENU_ELEMENT_LOADGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_LOADGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_LOADGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_LOADGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_LOADGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_LOADGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_LOADGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_LOADGAME_INSTRUCTIONS},
	
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// The save page: one row for each save slot.
static AVPMENU_ELEMENT AvPMenu_SaveGame[] =
{
	{AVPMENU_ELEMENT_SAVEGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_SAVEGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_SAVEGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_SAVEGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_SAVEGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_SAVEGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_SAVEGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_SAVEGAME_INSTRUCTIONS},

	{AVPMENU_ELEMENT_SAVEGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_SAVEGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_SAVEGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_SAVEGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_SAVEGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_SAVEGAME_INSTRUCTIONS},
	{AVPMENU_ELEMENT_SAVEGAME,	{TEXTSTRING_BLANK},	{0},	{0},	{0},	TEXTSTRING_SAVEGAME_INSTRUCTIONS},
	
	{AVPMENU_ELEMENT_ENDOFMENU}
};

// Every page of the menus, by its AVPMENU_ID: its rows, its title, its font, the page Esc goes back to, and the row selected first.
AVPMENU AvPMenusData[]=
{
	// AVPMENU_MAIN
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_TITLE,				AvPMenu_MainMenu,					AVPMENU_MAIN,	0},

	// AVPMENU_MAIN_WITHCHEATS
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_TITLE,				AvPMenu_MainMenu_WithCheats,		AVPMENU_MAIN_WITHCHEATS,	0},

	// AVPMENU_DEBUG_MAIN
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_TITLE,				AvPMenu_Debug_MainMenu,				AVPMENU_DEBUG_MAIN,	0},

	// AVPMENU_DEBUG_MAIN_WITHCHEATS
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_TITLE,				AvPMenu_Debug_MainMenu_WithCheats,	AVPMENU_DEBUG_MAIN_WITHCHEATS,	0},

	// AVPMENU_EXITGAME
	{AVPMENU_FONT_BIG,	TEXTSTRING_EXITGAME_TITLE,				AvPMenu_ExitGame,					AVPMENU_MAIN,	1},

	// AVPMENU_USERPROFILESELECT
	{AVPMENU_FONT_BIG,	TEXTSTRING_USERPROFILE_SELECT,			AvPMenu_UserProfileSelect,			AVPMENU_USERPROFILESELECT,	0},

	// AVPMENU_USERPROFILEENTERNAME
	{AVPMENU_FONT_BIG,	TEXTSTRING_USERPROFILE_ENTERNAME,		AvPMenu_UserProfileEnterName,		AVPMENU_USERPROFILESELECT,	0},

	// AVPMENU_USERPROFILEDELETE
	{AVPMENU_FONT_BIG,	TEXTSTRING_USERPROFILE_DELETE,			AvPMenu_UserProfileDelete,			AVPMENU_USERPROFILESELECT, 0},

	// AVPMENU_SINGLEPLAYER
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_STARTSINGLEPLAYER,	AvPMenu_SinglePlayer,				AVPMENU_MAIN,	0},

	// AVPMENU_MARINELEVELS
	{AVPMENU_FONT_BIG,	TEXTSTRING_LEVELSELECT_TITLE,			AvPMenu_MarineLevels,				AVPMENU_SINGLEPLAYER,	0},

	// AVPMENU_ALIENLEVELS
	{AVPMENU_FONT_BIG,	TEXTSTRING_LEVELSELECT_TITLE,			AvPMenu_AlienLevels,				AVPMENU_SINGLEPLAYER,	0},

	// AVPMENU_PREDATORLEVELS
	{AVPMENU_FONT_BIG,	TEXTSTRING_LEVELSELECT_TITLE,			AvPMenu_PredatorLevels,				AVPMENU_SINGLEPLAYER,	0},

	// AVPMENU_MULTIPLAYER
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_MULTIPLAYER,		AvPMenu_Multiplayer,				AVPMENU_MAIN,	0},

	// AVPMENU_MULTIPLAYER_LOBBIEDSERVER
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_MULTIPLAYER,		AvPMenu_Multiplayer_LobbiedServer,	AVPMENU_MAIN,	0},

	// AVPMENU_MULTIPLAYER_LOBBIEDCLIENT
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_MULTIPLAYER,		AvPMenu_Multiplayer_LobbiedClient,	AVPMENU_MAIN,	0},

	// AVPMENU_MULTIPLAYER_LOBBIEDCLIENT
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_SKIRMISH,			AvPMenu_Multiplayer_Skirmish,		AVPMENU_MAIN,	0},

	// AVPMENU_MULTIPLAYERSTARTGAME
	{AVPMENU_FONT_BIG,	TEXTSTRING_MULTIPLAYER_STARTGAME,		AvPMenu_MultiplayerStartGame,		AVPMENU_MULTIPLAYER,	0},

	// AVPMENU_MULTIPLAYERJOINGAME
	{AVPMENU_FONT_BIG,	TEXTSTRING_MULTIPLAYER_JOINGAME,		AvPMenu_MultiplayerJoinGame,		AVPMENU_MULTIPLAYER,	0},

	// AVPMENU_MULTIPLAYERSELECTSESSION
	{AVPMENU_FONT_BIG,	TEXTSTRING_MULTIPLAYER_SELECTSESSION,	AvPMenu_MultiplayerSelectSession,	AVPMENU_MULTIPLAYERJOINGAME,	0},

	// AVPMENU_MULTIPLAYERJOINGAME2
	{AVPMENU_FONT_BIG,	TEXTSTRING_MULTIPLAYER_JOINGAME,		AvPMenu_MultiplayerJoinGame2,		AVPMENU_MULTIPLAYERJOINGAME,	0},

	// AVPMENU_MULTIPLAYEROPENADDRESS
	{AVPMENU_FONT_BIG,	TEXTSTRING_MULTIPLAYER_OPENADDRESS,		AvPMenu_MultiplayerOpenAddress,		AVPMENU_MULTIPLAYERJOINGAME,	0},

	// AVPMENU_MULTIPLAYER_LOADIPADDRESS
	{AVPMENU_FONT_BIG,	TEXTSTRING_MULTIPLAYER_LOADADDRESS,	0,	AVPMENU_MULTIPLAYEROPENADDRESS,	0},

	// AVPMENU_MULTIPLAYER CONNECTION
	{AVPMENU_FONT_BIG,	TEXTSTRING_MAINMENU_MULTIPLAYER,		AvPMenu_MultiplayerConnection,		AVPMENU_MAIN,	0},

	// AVPMENU_MULTIPLAYER_CONFIG
	{AVPMENU_FONT_SMALL,TEXTSTRING_MULTIPLAYER_CONFIG,			AvPMenu_Multiplayer_Config,			AVPMENU_MULTIPLAYER,	0},

	// AVPMENU_MULTIPLAYER_CONFIG_JOIN
	{AVPMENU_FONT_SMALL,TEXTSTRING_MULTIPLAYER_CONFIG,			AvPMenu_Multiplayer_Config_Join,	AVPMENU_MULTIPLAYER,	0},

	// AVPMENU_SKIRMISH_CONFIG
	{AVPMENU_FONT_SMALL,TEXTSTRING_MAINMENU_SKIRMISH,			AvPMenu_Skirmish_Config,			AVPMENU_MULTIPLAYER_SKIRMISH,	0},

	// AVPMENU_MULTIPLAYER_SPECIES_HOST
	{AVPMENU_FONT_BIG,TEXTSTRING_MULTIPLAYER_STARTGAME,			AvPMenu_Multiplayer_Species_Host,	AVPMENU_MULTIPLAYER_CONFIG,	0},

	// AVPMENU_MULTIPLAYER_SPECIES_JOIN
	{AVPMENU_FONT_BIG,TEXTSTRING_MULTIPLAYER_JOINGAME,			AvPMenu_Multiplayer_Species_Join,	AVPMENU_MULTIPLAYER_CONFIG_JOIN,	0},

	// AVPMENU_MULTIPLAYER_SAVECONFIG
	{AVPMENU_FONT_BIG,TEXTSTRING_MULTIPLAYER_SAVECONFIG,		AvPMenu_Multiplayer_SaveConfig,		AVPMENU_MULTIPLAYER_CONFIG,	0},

	// AVPMENU_MULTIPLAYER_LOADCONFIG
	{AVPMENU_FONT_BIG,TEXTSTRING_MULTIPLAYER_LOADCONFIG,		0,									AVPMENU_MULTIPLAYER_CONFIG,	0},

	// AVPMENU_MULTIPLAYER_DELETECONFIG
	{AVPMENU_FONT_BIG,TEXTSTRING_DELETECONFIGURATION,			AvPMenu_Multiplayer_DeleteConfig,	AVPMENU_MULTIPLAYER_LOADCONFIG,	0},

	// AVPMENU_MULTIPLAYER_JOINING
	{AVPMENU_FONT_BIG,TEXTSTRING_MULTIPLAYER_JOININGGAME,		AvPMenu_Multiplayer_Joining,		AVPMENU_MULTIPLAYER_JOINING,	0},

	// AVPMENU_HOST_ON (host_page.h, 2026-11-11): Esc goes back to the Multiplayer page, with nothing chosen
	{AVPMENU_FONT_SMALL,	TEXTSTRING_HOSTPAGE_TITLE,			AvPMenu_HostOn,					AVPMENU_MULTIPLAYER, 0},

	// AVPMENU_CONTROLS
	{AVPMENU_FONT_SMALL,TEXTSTRING_MOUSECONTROLS_TITLE,			AvPMenu_ControlsOptions,			AVPMENU_OPTIONS,	0},

	// AVPMENU_JOYSTICKCONTROLS
	{AVPMENU_FONT_SMALL,TEXTSTRING_JOYSTICKCONTROLS_TITLE,		AvPMenu_JoystickControlsOptions,	AVPMENU_OPTIONS,	0},

	// AVPMENU_INGAMEAVOPTIONS
	{AVPMENU_FONT_SMALL,TEXTSTRING_AVOPTIONS_TITLE,				AvPMenu_InGameAVOptions,		AVPMENU_INGAME, 0},

	// AVPMENU_MAINMENUAVOPTIONS
	{AVPMENU_FONT_SMALL,TEXTSTRING_AVOPTIONS_TITLE,				AvPMenu_MainMenuAVOptions,		AVPMENU_MAIN, 0},

	// AVPMENU_VIDEOMODE
	{AVPMENU_FONT_BIG,	TEXTSTRING_VIDEOOPTIONS_TITLE,			AvPMenu_VideoModeOptions,		AVPMENU_MAINMENUAVOPTIONS,	0},

	// AVPMENU_INGAME
	{AVPMENU_FONT_SMALL,TEXTSTRING_BLANK,						AvPMenu_InGame,					AVPMENU_INGAME,	0},

	// AVPMENU_INNETGAME
	{AVPMENU_FONT_SMALL,TEXTSTRING_BLANK,						AvPMenu_InNetGame,				AVPMENU_INNETGAME,	0},

	// AVPMENU_MARINEKEYCONFIG
	{AVPMENU_FONT_SMALL,TEXTSTRING_MARINEKEYCONTROLS_TITLE,		AvPMenu_KeyConfig,				AVPMENU_OPTIONS,	0},
	// AVPMENU_PREDATORKEYCONFIG
	{AVPMENU_FONT_SMALL,TEXTSTRING_PREDATORKEYCONTROLS_TITLE,	AvPMenu_KeyConfig,				AVPMENU_OPTIONS,	0},
	// AVPMENU_ALIENKEYCONFIG
	{AVPMENU_FONT_SMALL,TEXTSTRING_ALIENKEYCONTROLS_TITLE,		AvPMenu_KeyConfig,				AVPMENU_OPTIONS,	0},

	// AVPMENU_OPTIONS
	{AVPMENU_FONT_BIG,TEXTSTRING_MAINMENU_GAMEPLAYOPTIONS,		AvPMenu_Options,				AVPMENU_MAIN,	0},

	// AVPMENU_LEVELBRIEFING_BASIC
	{AVPMENU_FONT_BIG,TEXTSTRING_LEVELBRIEFING_TITLE,			AvPMenu_DifficultyLevelSelect, AVPMENU_MAIN, 0},

	// AVPMENU_LEVELBRIEFING_BONUS
	{AVPMENU_FONT_BIG,TEXTSTRING_LEVELBRIEFING_TITLE,			AvPMenu_BriefingBonus, AVPMENU_MAIN, 0},

	// AVPMENU_CHEATOPTIONS
	{AVPMENU_FONT_BIG,TEXTSTRING_MAINMENU_CHEATOPTIONS,			AvPMenu_CheatOptions, AVPMENU_MAIN, 0},

	// AVPMENU_DETAILLEVELS
	{AVPMENU_FONT_SMALL,TEXTSTRING_DETAILLEVELS_TITLE,			AvPMenu_DetailLevels, AVPMENU_MAINMENUAVOPTIONS, 0},

	// AVPMENU_LOADGAME
	{AVPMENU_FONT_SMALL,TEXTSTRING_LOADGAME,					AvPMenu_LoadGame, AVPMENU_MAIN, 0},

	// AVPMENU_SAVEGAME
	{AVPMENU_FONT_SMALL,TEXTSTRING_SAVEGAME,					AvPMenu_SaveGame, AVPMENU_MAIN, 0},

	// AVPMENU_INGAMEVIDEOMODE
	{AVPMENU_FONT_SMALL,	TEXTSTRING_VIDEOOPTIONS_TITLE,		AvPMenu_InGameVideoModeOptions,		AVPMENU_INGAMEAVOPTIONS,	0},

	// AVPMENU_RENDERING
	{AVPMENU_FONT_SMALL,	TEXTSTRING_RENDERING_TITLE,			AvPMenu_Rendering,					AVPMENU_MAINMENUAVOPTIONS, 0},

	// AVPMENU_INGAMERENDERING
	{AVPMENU_FONT_SMALL,	TEXTSTRING_RENDERING_TITLE,			AvPMenu_Rendering,					AVPMENU_INGAMEAVOPTIONS, 0},

	// AVPMENU_CUSTOMMAPS
	{AVPMENU_FONT_SMALL,	TEXTSTRING_CUSTOMMAPS_TITLE,			AvPMenu_CustomMaps,					AVPMENU_SINGLEPLAYER, 0},

	// AVPMENU_COOP_HOST
	{AVPMENU_FONT_SMALL,	TEXTSTRING_COOP_TITLE,			AvPMenu_CoopHost,					AVPMENU_MULTIPLAYER, 0},

	// AVPMENU_COOP_JOIN
	{AVPMENU_FONT_SMALL,	TEXTSTRING_COOP_TITLE,			AvPMenu_CoopJoin,					AVPMENU_MULTIPLAYER, 0},

	// AVPMENU_COOP_OUT
	{AVPMENU_FONT_SMALL,	TEXTSTRING_COOP_TITLE,			AvPMenu_CoopOut,					AVPMENU_MULTIPLAYER, 0},

	// AVPMENU_INCOOPGAME
	{AVPMENU_FONT_SMALL,	TEXTSTRING_BLANK,			AvPMenu_InCoopGame,					AVPMENU_INCOOPGAME, 0},

	// AVPMENU_COOP_PLAYERS
	{AVPMENU_FONT_SMALL,	TEXTSTRING_BLANK,			AvPMenu_CoopPlayers,					AVPMENU_INGAME, 0},

	// AVPMENU_COOP_HOSTQUITS
	{AVPMENU_FONT_SMALL,	TEXTSTRING_BLANK,			AvPMenu_CoopHostQuits,					AVPMENU_INGAME, 0},

	// AVPMENU_ONLINE (2026-11-11): Esc goes back to the Multiplayer page
	{AVPMENU_FONT_SMALL,	TEXTSTRING_ONLINE_ROW,			AvPMenu_Online,					AVPMENU_MULTIPLAYER, 0},

	// AVPMENU_SERVER_YES: Esc goes back to the Online page, as a no does
	{AVPMENU_FONT_SMALL,	TEXTSTRING_SERVERYES_TITLE,			AvPMenu_ServerYes,					AVPMENU_ONLINE, 0},
};

// One entry above for each page, in the order of AVPMENU_ID, which is how a page is found
static_assert(sizeof(AvPMenusData) / sizeof(AvPMenusData[0]) == AVPMENU_SERVER_YES + 1, "AvPMenusData needs one entry for each AVPMENU_ID, in order");

// The page of games found (online_screens_page.h). On the list: the Search box (the menus' own text field, typing into the page's own
// buffer of 20 letters), the Refresh row, and a row for each game the search lets through, even none. While the open sessions are fetched
// or a fetch has failed: one Refresh row, for Enter to try again, whose words the page draws itself.
extern void MakeSelectSessionMenu(void)
{
	int i = 0;
	int const room = (int)(sizeof(AvPMenu_MultiplayerSelectSession) / sizeof(AvPMenu_MultiplayerSelectSession[0])) - 1;

	if (OnlinePage_ShowsTheList())
	{
		AvPMenu_MultiplayerSelectSession[i].ElementID = AVPMENU_ELEMENT_TEXTFIELD;
		AvPMenu_MultiplayerSelectSession[i].TextDescription = TEXTSTRING_MULTIPLAYER_SEARCH;
		AvPMenu_MultiplayerSelectSession[i].MaxTextLength = OnlinePage_SearchLetters();
		AvPMenu_MultiplayerSelectSession[i].TextPtr = OnlinePage_SearchBox();
		AvPMenu_MultiplayerSelectSession[i].HelpString = TEXTSTRING_MULTIPLAYER_SEARCH_HELP;
		i++;

		AvPMenu_MultiplayerSelectSession[i].ElementID = AVPMENU_ELEMENT_FINDAGAIN;
		AvPMenu_MultiplayerSelectSession[i].TextDescription = TEXTSTRING_MULTIPLAYER_REFRESH;
		AvPMenu_MultiplayerSelectSession[i].HelpString = TEXTSTRING_MULTIPLAYER_REFRESH_HELP;
		i++;

		for (int row = 0; row < OnlinePage_RowCount() && i < room; row++, i++)
		{
			AvPMenu_MultiplayerSelectSession[i].ElementID = AVPMENU_ELEMENT_LISTCHOICE;
			AvPMenu_MultiplayerSelectSession[i].TextPtr = OnlinePage_RowName(row);
			AvPMenu_MultiplayerSelectSession[i].MenuToGoTo = AVPMENU_MULTIPLAYER_JOINING;
			AvPMenu_MultiplayerSelectSession[i].HelpString = TEXTSTRING_MULTIPLAYER_SELECTSESSION_HELP;
		}
	}
	else
	{
		AvPMenu_MultiplayerSelectSession[i].ElementID = AVPMENU_ELEMENT_FINDAGAIN;
		AvPMenu_MultiplayerSelectSession[i].TextDescription = TEXTSTRING_BLANK;
		AvPMenu_MultiplayerSelectSession[i].HelpString = TEXTSTRING_BLANK;
		i++;
	}

	AvPMenu_MultiplayerSelectSession[i].ElementID = AVPMENU_ELEMENT_ENDOFMENU;

	AvPMenusData[AVPMENU_MULTIPLAYERSELECTSESSION].ParentMenu = AVPMENU_MULTIPLAYERJOINGAME;
}

// Sets the in-game menus' key row to the player's species' own key set-up page, in single player and in a network game.
extern void MakeInGameMenu(void)
{
	/* KJL 14:51:28 06/11/98 - set the only available key config to be that of the player's
	cyrrent character */
	/*Adjust both variants of the menu -Richard*/
	switch (AvP.PlayerType)
	{
		case I_Marine:
		{
			AvPMenu_InGame[6].TextDescription = TEXTSTRING_MARINEKEYCONTROLS_TITLE;
			AvPMenu_InGame[6].MenuToGoTo = AVPMENU_MARINEKEYCONFIG;
			
			AvPMenu_InNetGame[3].TextDescription = TEXTSTRING_MARINEKEYCONTROLS_TITLE;
			AvPMenu_InNetGame[3].MenuToGoTo = AVPMENU_MARINEKEYCONFIG;
			break;
		}
		case I_Predator:
		{
			AvPMenu_InGame[6].TextDescription = TEXTSTRING_PREDATORKEYCONTROLS_TITLE;
			AvPMenu_InGame[6].MenuToGoTo = AVPMENU_PREDATORKEYCONFIG;
			
			AvPMenu_InNetGame[3].TextDescription = TEXTSTRING_PREDATORKEYCONTROLS_TITLE;
			AvPMenu_InNetGame[3].MenuToGoTo = AVPMENU_PREDATORKEYCONFIG;
			break;
		}
		case I_Alien:
		{
			AvPMenu_InGame[6].TextDescription = TEXTSTRING_ALIENKEYCONTROLS_TITLE;
			AvPMenu_InGame[6].MenuToGoTo = AVPMENU_ALIENKEYCONFIG;
			
			AvPMenu_InNetGame[3].TextDescription = TEXTSTRING_ALIENKEYCONTROLS_TITLE;
			AvPMenu_InNetGame[3].MenuToGoTo = AVPMENU_ALIENKEYCONFIG;
			break;
		}
	}
}

// Writes the key set-up page for the predator: Save these settings, Reset to default, then one row for each of its keys.
extern void MakePredatorKeyConfigMenu(void)
{
	int i=0;
	int j;
	
	AvPMenu_KeyConfig[i].ElementID = AVPMENU_ELEMENT_KEYCONFIGOK;
	AvPMenu_KeyConfig[i].TextDescription = TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS;
	AvPMenu_KeyConfig[i].MenuToGoTo = AVPMENU_INGAME;
	AvPMenu_KeyConfig[i].HelpString = TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS_HELP;
	i++;
	AvPMenu_KeyConfig[i].ElementID = AVPMENU_ELEMENT_RESETKEYCONFIG;
	AvPMenu_KeyConfig[i].TextDescription = TEXTSTRING_CONTROLS_RESETTODEFAULT;
	AvPMenu_KeyConfig[i].HelpString = TEXTSTRING_CONTROLS_RESETTODEFAULT_HELP;
	i++;

	for(j=0; j<NUMBER_OF_PREDATOR_INPUTS; j++)
	{
		AvPMenu_KeyConfig[i+j].ElementID = AVPMENU_ELEMENT_KEYCONFIG;
		AvPMenu_KeyConfig[i+j].TextDescription = TEXTSTRING_PREDATOR_KEY_FORWARD+j;
		AvPMenu_KeyConfig[i+j].MenuToGoTo = AVPMENU_MAIN;
		AvPMenu_KeyConfig[i+j].HelpString = TEXTSTRING_KEYCONTROLS_HELP;
	}

	AvPMenu_KeyConfig[i+j].ElementID = AVPMENU_ELEMENT_ENDOFMENU;
}

extern int AutoWeaponChangeOn;   // Defined in inventory.cpp: a weapon picked up that the player didn't have is taken up at once
int AutoWeaponChangeOn_Temp;   // the key set-up page's copy of it, kept until the page is saved

// Writes the key set-up page for the marine: Save, Reset, one row for each of its keys, and the automatic weapon change row.
extern void MakeMarineKeyConfigMenu(void)
{
	int i=0;
	int j;
	
	AvPMenu_KeyConfig[i].ElementID = AVPMENU_ELEMENT_KEYCONFIGOK;
	AvPMenu_KeyConfig[i].TextDescription = TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS;
	AvPMenu_KeyConfig[i].MenuToGoTo = AVPMENU_INGAME;
	AvPMenu_KeyConfig[i].HelpString = TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS_HELP;
	i++;
	AvPMenu_KeyConfig[i].ElementID = AVPMENU_ELEMENT_RESETKEYCONFIG;
	AvPMenu_KeyConfig[i].TextDescription = TEXTSTRING_CONTROLS_RESETTODEFAULT;
	AvPMenu_KeyConfig[i].HelpString = TEXTSTRING_CONTROLS_RESETTODEFAULT_HELP;
	i++;

	for(j=0; j<NUMBER_OF_MARINE_INPUTS; j++)
	{
		AvPMenu_KeyConfig[i+j].ElementID = AVPMENU_ELEMENT_KEYCONFIG;
		// The lamp and the reload key came after everything in the language file, so their names aren't next in line after the others
		AvPMenu_KeyConfig[i+j].TextDescription = (j == NUMBER_OF_MARINE_INPUTS - 1) ? TEXTSTRING_MARINE_KEY_RELOAD : (j == NUMBER_OF_MARINE_INPUTS - 2) ? TEXTSTRING_MARINE_KEY_SHOULDER_LAMP : TEXTSTRING_MARINE_KEY_FORWARD+j;
		AvPMenu_KeyConfig[i+j].MenuToGoTo = AVPMENU_MAIN;
		AvPMenu_KeyConfig[i+j].HelpString = TEXTSTRING_KEYCONTROLS_HELP;
	}

	//store the value of AutoWeaponChange in a seperate variable , so we can restore the value
	//if the user decides to cancel
	AutoWeaponChangeOn_Temp = AutoWeaponChangeOn;
	//add autoweapon change option , for lack of anywhere better to put it
	AvPMenu_KeyConfig[i+j].ElementID = AVPMENU_ELEMENT_TEXTSLIDER;
	AvPMenu_KeyConfig[i+j].TextDescription = TEXTSTRING_AUTOWEAPONCHANGE;
	AvPMenu_KeyConfig[i+j].MaxSliderValue = 1;
	AvPMenu_KeyConfig[i+j].SliderValuePtr = &AutoWeaponChangeOn_Temp;
	AvPMenu_KeyConfig[i+j].FirstTextSliderString = TEXTSTRING_NO;
	AvPMenu_KeyConfig[i+j].HelpString = TEXTSTRING_AUTOWEAPONCHANGE_HELP;

	AvPMenu_KeyConfig[i+j+1].ElementID = AVPMENU_ELEMENT_ENDOFMENU;
}

// Writes the key set-up page for the alien: Save, Reset, then one row for each of its keys.
extern void MakeAlienKeyConfigMenu(void)
{
	int i=0;
	int j;
	
	AvPMenu_KeyConfig[i].ElementID = AVPMENU_ELEMENT_KEYCONFIGOK;
	AvPMenu_KeyConfig[i].TextDescription = TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS;
	AvPMenu_KeyConfig[i].MenuToGoTo = AVPMENU_INGAME;
	AvPMenu_KeyConfig[i].HelpString = TEXTSTRING_MOUSECONTROLS_SAVETHESESETTINGS_HELP;
	i++;
	AvPMenu_KeyConfig[i].ElementID = AVPMENU_ELEMENT_RESETKEYCONFIG;
	AvPMenu_KeyConfig[i].TextDescription = TEXTSTRING_CONTROLS_RESETTODEFAULT;
	AvPMenu_KeyConfig[i].HelpString = TEXTSTRING_CONTROLS_RESETTODEFAULT_HELP;
	i++;

	for(j=0; j<NUMBER_OF_ALIEN_INPUTS; j++)
	{
		AvPMenu_KeyConfig[i+j].ElementID = AVPMENU_ELEMENT_KEYCONFIG;
		AvPMenu_KeyConfig[i+j].TextDescription = TEXTSTRING_ALIEN_KEY_FORWARD+j;
		AvPMenu_KeyConfig[i+j].MenuToGoTo = AVPMENU_MAIN;
		AvPMenu_KeyConfig[i+j].HelpString = TEXTSTRING_KEYCONTROLS_HELP;
	}

	AvPMenu_KeyConfig[i+j].ElementID = AVPMENU_ELEMENT_ENDOFMENU;
}

// Sets the profile page's rows to the profiles there are, the first selected (or the New Profile row when there are none).
extern void MakeUserProfileSelectMenu(void)
{
	int n = NumberOfUserProfiles();
	AvPMenu_UserProfileSelect[0].MaxSliderValue = n;
	
	if (n>0) UserProfileNumber=1;
	else UserProfileNumber=0;
}

// Writes the page of ways to connect: only TCP/IP.
extern void MakeConnectionSelectMenu()
{
	AvPMenu_MultiplayerConnection[0].ElementID = AVPMENU_ELEMENT_CONNECTIONCHOICE;
	AvPMenu_MultiplayerConnection[0].TextDescription = TEXTSTRING_MULTIPLAYER_TCPIP;
	AvPMenu_MultiplayerConnection[0].MenuToGoTo = AVPMENU_MULTIPLAYER;
//	AvPMenu_MultiplayerConnection[0].Value = CONN_TCPIP;
	AvPMenu_MultiplayerConnection[0].HelpString = TEXTSTRING_MULTIPLAYER_PROTOCOL_HELP;

	AvPMenu_MultiplayerConnection[1].ElementID = AVPMENU_ELEMENT_ENDOFMENU;
}

// Clears the address name, and offers the load row only when there are saved addresses (BuildLoadIPAddressMenu).
extern void MakeOpenIPAddressMenu()
{
	IP_Address_Name[0] = 0;
	//determine whether the load ip address option should be available
	if (BuildLoadIPAddressMenu())
	{
		AvPMenu_MultiplayerOpenAddress[3].ElementID = AVPMENU_ELEMENT_GOTOMENU;
	}
	else
	{
		AvPMenu_MultiplayerOpenAddress[3].ElementID = AVPMENU_ELEMENT_ENDOFMENU;
	}
}
