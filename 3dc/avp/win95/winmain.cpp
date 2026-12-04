// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   LevelName has room for any custom level name and the "-n" name from the command line is limited to
//   it; the Debug build's console output is closed properly on every way the game exits; the "-ip" address
//   from the command line is limited to its buffer
// Modified 2026-11-04 by Melanikus for the AvP port:
//   the level's still polygons are built and sent to the graphics card once a level has loaded
//   -keptsnap and -keptsnapfar
//   -shadowshoot
//   with -dev -hudson, a run starts a level with nobody at the keyboard: see hudson.cpp
// Modified 2026-11-05 by Melanikus for the AvP port:
//   -reliefoff and -shadowsoff also say where the LIGHTING and SHADOWS commands start from
//   how the world is drawn comes from the settings file, and those two switches change it for this run only
//   from the command line is limited to its buffer; a plain new that fails now stops the game with a message
// Modified 2026-11-06 by Melanikus for the AvP port:
//   a level called off while it was still loading does not start
//   a network game going on to the next level of a campaign keeps its connection
//   -shadowambient starts with the map's lights that show no corona casting shadows
//   a new level starts with nothing noted about what was on screen
//   -shadownearest chooses lights by distance, as the game used to, to compare with what replaced it
//   -shadowlights goes up to 20 and -shadowbrief up to 12, and -shadownofloatblend tries what a card that can't add to a float picture gets
//   -shadowambient starts with the map's lights that show no corona casting shadows
// Modified 2026-11-07 by Melanikus for the AvP port:
//   the log starts with which build this is: its version and commit, the program file's size and fingerprint, and which Windows
//   it runs on (build_identity.h)
//   F2 marks the moment for a tester, with a line in the log and a picture of the screen (mark_key.h)
//   as a co-op game ends, why it ended is noted before it's wiped, for the page after it
// Modified 2026-11-08 by Melanikus for the AvP port:
//   -n is ignored in a network game and while a saved game loads, and its name has to keep to the rule for a map's name (level_switch.h);
//   the level it names is marked, so that the game doesn't save on it
//   every switch is read as a whole word (one with a number after its '=' as a word that starts with its name), so a longer word with the
//   same letters in it isn't taken for a switch; -ip refuses a word too long to be an address, instead of cutting it short
//   -staticcomparedrop turns the comparing on itself, as it did when -staticcompare was found inside it
//   -m and the Debug build's -s are gone: neither changed anything (-m asked for what's always on, and nothing read -s's number)
//   -alienways, with -dev, built the alien ways map at each level's start while it was made and filmed. Gone since the flip (2026-11-11):
//   the ways are on for every player, and the console's FLOORISLAVA OFF puts 1999's aliens back (alien_ways.h)
//   -alienwaysaim=N, with -dev, says how far along its way an alien aims, in mm, from 0 to 10000; 0 is the aim before the look-ahead
//   -alienwayswatch=N, with -dev, gives the alien with the guide's place N, from 0 to 63, a line in the log every frame (alien_ways.h)
//   -alienwaysgrid, with -dev and -alienways, had the aliens search the grid every NPC will share. Gone since the flip: they always do
//   -alienwaysview, with -dev, draws each alien's way over the level, for films (added 2026-11-11 by Melanikus (Third))
// Modified 2026-11-08 by Melanikus for the AvP port:
//   -dev -secondcopy: a second copy on the same machine keeps its files in a folder of its own, by a fixed name (save_folder.h)
// Modified 2026-11-09 by Melanikus for the AvP port:
//   -dev -onlinescreens shows every online-play screen at the menus, with made-up games, for pictures (online_screens_page.h)
//   while a player asks to join this host, a line on the screen in play says who, and that Esc gets to the answer; the relay's news on
//   the host, and on both copies the relay and its round trip, kept up at the top right while the game goes through a relay
//   -dev -windowed: a test copy in a window on its own half of the screen, so two copies run side by side (window_slot.h)
//   -dev -findgames: at the first menus, straight to the page of games found, the player's own way (online_screens_page.h)
//   the tag on the top right is off until it's asked for: -dev -statuson starts with it on; -statusoff still means off, and says so
//   the log lines for -dev and for a developer switch asked for without it start "developer tools:", not "shadows:", as the switches
//   aren't all about the shadows, and the comment over them says what -dev turns on now; G is the shoulder lamp, not a shadow key (#122)
//   the log says at the start that NEWDYNAMICCOLLISIONS is on, as every run starts (#180, new_dynamic_collisions.h)

#include "game_clock.h"   // the game's one clock (added 2026-12-03 for the AvP port)
#include "3dc.h"
#include "alien_ways.h"
#include "window_slot.h"
#include "build_identity.h"
#include "game_folder.h"     // which folder the game reads from: the game folder above bin (game_folder.h)
#include "mark_key.h"
#include "hudson.h"
#include "hudson_saymarks.h"   // -dev -saymarks: the lane probe watching his own play (Frost 2026-11-21)
#include "online_screens_page.h"
#include "texture_relief.h"
#include "view_settings.h"
#include "view_switches.h"
#include "light_choice.h"
#include "static_level.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "gameplat.h"
#include "bh_types.h"
#include "user_io.h"
#include <mmsystem.h>
#include "renderer.h"
#include "compiled_shapes.h"
#include "chunk_load.hpp"
#include "npcsetup.h" /* JH 30/4/97 */
#include "pldnet.h"
#include "view.h"
#include "vision.h"
#include "menus.h"
#include "coop_menu.h"
#include "ourasert.h" 
#include "davehook.h"
#include "showcmds.h"
#include "console_bind.hpp"
#include "mempool.h"
#include "gammacontrol.h"
#include "intro.h"
#include "MusicPlayer.h"
#include "psndplat.h"
#include "user_profile.h"
#include "menus.h"
#include "configFile.h"
#include "networking.h"
#include "relay_auto.h"
#include "relay_list.h"
#include "view.h"
#include "renderer.h"
#include "mp_config.h"
#include "logString.h"
#include "command_line_word.h"
#include "level_switch.h"
#include "savegame.h"
#include "frame_timing.h"
#include "FastFile.h"
#include "console.h"
#include "new_dynamic_collisions.h"
#include "fast_random.h"   // -renderfixedtime starts the random numbers from a fixed number (render_seam.h)
#include "echo_sense.h"    // the Alien's third vision mode, the world lit by its sounds (echo_sense.h)
#include "sim_checksum.h"  // -simchecksum: the world's sums every N frames, to compare two runs (sim_checksum.h)
#include "server_switch.h" // -dedicatedserver: a game for players elsewhere, with no developer tool (server_switch.h)

#if debug
#define MainTextPrint 1
extern int alloc_cnt, deall_cnt;
extern int ItemCount;
#else
#define MainTextPrint 0
#endif

extern int PrintDebuggingText(const char* t, ...);
extern int FrameRate;
extern BOOL ForceLoad_Alien;
extern BOOL ForceLoad_Marine;
extern BOOL ForceLoad_Predator;
extern BOOL ForceLoad_Hugger;
extern BOOL ForceLoad_Queen;
extern BOOL ForceLoad_Civvie;
extern BOOL ForceLoad_PredAlien;
extern BOOL ForceLoad_Xenoborg;
extern BOOL ForceLoad_Pretorian;
extern BOOL ForceLoad_SentryGun;

BOOL UseMouseCentreing = FALSE;
BOOL KeepMainRifFile = FALSE;

// The name of the level to load. MAX_PATH (260) bytes leaves room for "Custom/" and any custom level's file name.
char LevelName[MAX_PATH] = {"predbit6"};

// Whether the level being played is one -n named, in place of the level the menus chose. Set as each level starts (level_switch.h).
bool PlayingLevelFromSwitch = false;

int VideoModeNotAvailable = 0;
int QuickStartMultiplayer = 1;

extern HWND hWndMain;
extern int WindowMode;
extern int DebuggingCommandsActive;
extern void dx_log_close();
extern void TimeStampedMessage(char *stringPtr);
extern void ThisFramesRenderingHasBegun(void);
extern void ThisFramesRenderingHasFinished(void);
extern void ScanImagesForFMVs();
extern void RestartLevel();
extern void ResetEaxEnvironment(void);
extern void ReleaseAllFMVTextures();
extern void MinimalNetCollectMessages(void);
extern void InitCentreMouseThread();
extern void IngameKeyboardInput_ClearBuffer(void);
extern void Game_Has_Loaded();
extern void FinishCentreMouseThread();
extern void DoCompletedLevelStatisticsScreen(void);
extern void DeInitialisePlayer();
extern void BuildMultiplayerLevelNameArray();
extern char CommandLineIPAddressString[];
extern int AvP_MainMenus(void);
extern int AvP_InGameMenus(void);
extern int InGameMenusAreRunning(void);
extern void InitFmvCutscenes();
extern void ChangeWindowsSize(uint32_t width, uint32_t height); 
extern void DetermineGameVersion();

extern struct DEBUGGINGTEXTOPTIONS ShowDebuggingText;

extern bool bRunning;

bool unlimitedSaves = false;

extern bool IsDemoVersion();
extern texID_t AAFontImageNumber;

void exit_break_point_function()
{
	#if debug
	if (WindowMode == WindowModeSubWindow && !HudsonRunIsOn)
	{
		__debugbreak();
	}
	#endif
}

#ifdef _DEBUG
#define _ALLOC_CONSOLE
#endif

extern void LoadKeyConfiguration();
extern bool InitialiseWindowsSystem(HINSTANCE hInstance, int nCmdShow, int WinInitMode);

// so we can disable/enable stickey keys
STICKYKEYS startupStickyKeys = {sizeof(STICKYKEYS), 0};
STICKYKEYS skOff;

#ifdef _ALLOC_CONSOLE
// The Debug build opens a console window and sends the game's printed text
// (printf) to it. This is that text stream, kept here so it can be closed.
static FILE *debugConsole = 0;
#endif

// Closes the Debug build's console text stream, if it is open. WinMain calls
// this on each of its own ways out: its normal end and its three early exit()
// calls. Nothing in the game prints after that point, so no text is lost. Code
// elsewhere that stops the game with exit() leaves the stream to the C runtime,
// which closes every open stream when the program ends.
static void CloseDebugConsole(void)
{
#ifdef _ALLOC_CONSOLE
	if (debugConsole)
	{
		fclose(debugConsole);
		debugConsole = 0;
	}
#endif
}

// entry point
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPTSTR lpCmdLine, int nCmdShow)
{
	StopGameIfNewFails();
	// FIRST, before anything is read: the folder the game reads from (game_folder.h; the owner, 2026-11-30: "bin\ + finds the game folder").
	// Started from the game's bin folder, it switches to the game folder above it, from the exe's own path alone. The log, opened below, says which
	GameFolder_UseTheExesOwn();

	// before anything that uses the save folder, which the log does: a run keeps its files somewhere else
	Hudson_ReadCommandLine(lpCmdLine);
	HudsonSayMarks_ReadCommandLine(lpCmdLine);   // SAY marks: nothing unless -dev -saymarks (hudson_saymarks.h)

	// -dev -secondcopy: a second copy of the game on this machine, for trying two players on one PC, keeps its files in a folder of its own,
	// by a fixed name, so the two don't share a log. It's decided first of all, because the log, opened just below, is in that folder. Only
	// whether the two words are there is read from the command line: no part of it becomes part of a path.
	bool const secondCopyAsked = CommandLineHasWord(lpCmdLine, "-secondcopy");
	bool const secondCopy = secondCopyAsked && CommandLineAsksForDev(lpCmdLine) && SaveFolder_UseTheSecondCopy();

	SetWindowTitle();
	ClearLog();
	LogString(GetWindowTitle());
	LogString(BuildIdentity_Lines());
	LogString(GameFolder_LogWords());   // which folder the game reads from, and why (game_folder.h)

	// #180: how walls are met in this run. It always starts on, and only the console's NEWDYNAMICCOLLISIONS changes it, which logs again.
	LogString(NewDynamicCollisions_Words(NewDynamicCollisionsOn));

	if (secondCopy)
	{
		LogString("this is the second copy: its settings, log and saved games are in My Games/Aliens versus Predator (second copy) (-dev -secondcopy)");
	}
	else if (secondCopyAsked && !CommandLineAsksForDev(lpCmdLine))
	{
		LogString("-secondcopy needs -dev, so this copy keeps its files in the usual folder");
	}
	else if (secondCopyAsked)
	{
		// Something asked for the save folder before this, so everything since is in the usual one, and it isn't changed now
		LogString("-secondcopy came after the save folder was first used, so this copy keeps its files in the usual folder");
	}

	{
		int const hudsonStop = Hudson_CheckBeforeStarting();

		if (hudsonStop)
		{
			return hudsonStop;
		}
	}

	char *command_line = lpCmdLine;

#ifdef _ALLOC_CONSOLE
	AllocConsole();
	debugConsole = freopen("CONOUT$", "wb", stdout);
#endif

	skOff = startupStickyKeys;

	// a run isn't anyone playing, so it has no business changing how the keyboard works for whoever's machine this is
	if ((skOff.dwFlags & SKF_STICKYKEYSON) == 0 && !HudsonRunIsOn)
	{
		// Disable the hotkey and the confirmation
		skOff.dwFlags &= ~SKF_HOTKEYACTIVE;
		skOff.dwFlags &= ~SKF_CONFIRMHOTKEY;

		SystemParametersInfo(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &skOff, 0);
	}

	DetermineGameVersion();

	InitFmvCutscenes();

	// load AliensVsPredator.cfg
	Config_Load();
	ViewSettings_Load();

	if (HudsonRunIsOn)
	{
		Hudson_SetVideoSettings();
	}
	else
	{
		Music_Init(); // the level music (MusicPlayer.cpp): nothing until it plays through the game's Bink decoder. A run makes no sound, so it never starts there
	}

	SetFastRandom();

	// -l asks for more kinds of creature to be loaded with every level, one letter for each kind. command_line_word.h says how it's read.
	{
		struct LoadLetter
		{
			char letter;
			BOOL *load;
			const char *kind;
		};

		// Every letter in kCommandLineLoadLetters is here, and nothing else (level_switch_test checks)
		LoadLetter const loadLetters[] = {
			{ 'a', &ForceLoad_Alien, "aliens" },
			{ 'm', &ForceLoad_Marine, "marines" },
			{ 'p', &ForceLoad_Predator, "predators" },
			{ 'h', &ForceLoad_Hugger, "facehuggers" },
			{ 'q', &ForceLoad_Queen, "the queen" },
			{ 'c', &ForceLoad_Civvie, "civilians" },
			{ 'x', &ForceLoad_Xenoborg, "xenoborgs" },
			{ 't', &ForceLoad_Pretorian, "praetorians" },
			{ 'r', &ForceLoad_PredAlien, "predaliens" },
			{ 's', &ForceLoad_SentryGun, "sentry guns" },
		};

		std::string loaded;

		for (LoadLetter const &each : loadLetters)
		{
			if (CommandLineLoadAsks(command_line, each.letter))
			{
				*each.load = TRUE;
				loaded += (loaded.empty() ? "" : ", ") + std::string(each.kind);
			}
		}

		if (!loaded.empty())
		{
			LogString("command line: -l loads these with every level: " + loaded);
		}

		if (int const notRead = CommandLineLoadWordsNotRead(command_line))
		{
			LogString("command line: " + std::to_string(notRead) + " word(s) starting -l weren't read as -l, which takes only the letters "
				+ kCommandLineLoadLetters + " after it");
		}
	}

	// not -norelief, for the same reason as -shadowsoff below
	if (CommandLineHasWord(command_line, "-reliefoff"))
	{
		textureRelief.TurnOff();

		if (Lighting_UsesMaps(LightingNow))
		{
			LightingNow = kLightingPerPixel;
		}
	}

	{
		// -dev turns on the developer tools. A tester has no need of them, and shouldn't be able to reach them by accident, so without it
		// they're off. They are:
		// - the shadows' tools: the tag; J, or the key chosen for it on the rendering page, F7 and F8; the shoot tool's F9, F10 and F5; the
		//   flicker number and the full report (d3d_render.cpp, where DevMode is);
		// - every switch below that's read through devSwitch or devNumber: Hudson's -hudson, and the shadows' and the still polygons' alike;
		// - the test words that check it where they're read: -relayhost and -relayjoin (relay_auto.h), the relay list's own settings
		//   (relay_list.cpp), -onlinescreens, -findgames, -windowed and -secondcopy.
		// Their log lines start "developer tools:", because they aren't all about the shadows (#122).
		extern int DevMode;
		// -dev counts as not given in a dedicated server's game (CommandLineAsksForDev, command_line_word.h). Modified 2026-12-04 for the
		// AvP port.
		DevMode = CommandLineAsksForDev(command_line) ? 1 : 0;
		if (DevMode)
		{
			LogString("developer tools: on (-dev)");
		}

		// THE DEDICATED SERVER (-dedicatedserver, server_switch.h; added 2026-12-04 for the AvP port): a game played for players
		// elsewhere, with nobody at it and no picture. It runs no developer tool (DevMode stayed 0 just above, whatever the line
		// says), and it turns on only the render seam's moves proven to make a game that draws nothing play as a drawn one.
		if (CommandLineHasWord(command_line, ServerSwitch_Word))
		{
			if (CommandLineRefusesDev(command_line))
			{
				LogString("developer tools: -dev is refused with -dedicatedserver: a dedicated server's game runs no developer tool");
			}

			ServerSwitch_IsOn = true;   // its frames are held to its own rate (ServerSwitch_HoldToTheFrameRate, below)
			GameClock_FineTimer(true);   // so the hold's 1 ms sleeps are a millisecond, not Windows' ordinary step of about 16 (game_clock.h)

			// No Direct3D: the stand-in device that counts every call made to it, and the renderer that draws nothing, as -renderheadless
			// gives a game with -dev, without its control (render_tripwire.h). Added 2026-12-04 for the AvP port.
			extern bool Headless;
			Headless = true;
			ServerSwitch_TurnOnTheProvenMoves();

			std::string turnedOn;
			for (int i = 0; i < ServerSwitch_TheProvenSwitchCount; i++)
			{
				turnedOn += std::string(i == 0 ? "" : " ") + ServerSwitch_TheProvenSwitches[i];
			}
			LogString("dedicated server: no developer tool; the proven moves are on, as " + turnedOn + " turn them on (-dedicatedserver)");
		}

		// Modified 2026-11-09 by Melanikus for the AvP port: -dev -relayhost and -dev -relayjoin, hosting or joining through the relay on
		// its own for a test (relay_auto.h). Read once -dev is, since they do nothing without it.
		RelayAuto_ReadCommandLine(command_line, DevMode != 0);

		// -dev -syncline: the HOST/JOIN, frame and ping line in a game a person plays (online_screens_page.h). Added 2026-12-03 for the
		// AvP port.
		OnlinePlay_ReadCommandLine(command_line, DevMode != 0);

		// -dev -onlinescreens: every online-play screen, once, at the menus, with made-up games and no network, for pictures. A word only,
		// with no value after it.
		if (CommandLineHasWord(command_line, "-onlinescreens"))
		{
			if (DevMode)
			{
				OnlineDemo_TurnOn();
				LogString("online screens: every screen will be shown at the menus, F2 for each picture (-dev -onlinescreens)");
			}
			else
			{
				LogString("online screens: -onlinescreens needs -dev, so it's left out");
			}
		}

		// -dev -findgames: at the first menus, straight to the page of games found by the player's own way, and it stays there, so a test
		// shows the listed games with nobody at the keyboard. A word only, with no value after it.
		if (CommandLineHasWord(command_line, "-findgames"))
		{
			if (DevMode)
			{
				OnlinePage_FindGamesAtStart();
				LogString("online screens: this copy goes straight to the page of games found at the menus (-dev -findgames)");
			}
			else
			{
				LogString("online screens: -findgames needs -dev, so it's left out");
			}
		}

		// says whether a developer tool's switch is on, and if it was asked for without -dev, says why it isn't. A switch is a whole word, or
		// for one with a number after its '=', a word that starts with its name (CommandLineFindSwitch).
		auto const devSwitch = [&](const char *name)
		{
			if (!CommandLineFindSwitch(command_line, name))
			{
				return false;
			}
			if (!DevMode)
			{
				LogString(std::string("developer tools: ") + name + " needs -dev, so it's off");
			}
			return DevMode != 0;
		};

		// the same for one that's followed by a number: it gives back where the switch is, or nothing if it wasn't asked for or there's no -dev
		auto const devNumber = [&](const char *name) -> const char *
		{
			return devSwitch(name) ? CommandLineFindSwitch(command_line, name) : 0;
		};

		// A run is decided at the very start of the game, by Hudson_ReadCommandLine. This only adds the line in the log that says why -hudson did nothing without -dev.
		devSwitch("-hudson");

		// THE ALIEN'S ECHO SENSE (echo_sense.h), on for every player: the Alien's vision key goes normal, sense, echo. [Gameplay] AlienEchoSense
		// = false in the settings file turns it off for a player, and -dev -renderechooff for a test that plays stock (a -render switch, so the
		// test runner passes it): the key goes normal, sense.
		EchoSense_On = Config_GetBool(kEchoSenseHeading, kEchoSenseName, true) && !devSwitch("-renderechooff");
		LogString(std::string("echo sense: ") + (EchoSense_On ? "on, the Alien's vision key goes normal, sense, echo" : "off, the Alien's vision key goes normal, sense") +
			" ([Gameplay] AlienEchoSense in the settings file, -renderechooff)");
		if (devSwitch("-renderechoalways"))
		{
			EchoSense_Always = true;
			LogString("echo sense: the Alien sees in the echo mode all the run, her clicks on, with no key pressed (-renderechoalways, for scripted runs)");
		}
		// -renderechosoundspeed=N: in the echo mode a wall throbs when her heartbeat's sound reaches it, at N metres a second (343 is sound
		// in air), in place of 172; 0: every wall throbs at once (echo_sense.h)
		{
			char const *const switchName = "-renderechosoundspeed=";
			char const *const soundSwitch = devNumber(switchName);
			if (soundSwitch)
			{
				char *afterNumber = 0;
				long const asked = strtol(soundSwitch + strlen(switchName), &afterNumber, 10);
				if (asked >= 0 && asked <= 100000 && afterNumber && (*afterNumber == 0 || *afterNumber == ' '))
				{
					EchoSense_SoundSpeed = (float)asked;
					LogString(std::string("echo sense: in the echo mode a wall throbs when her heartbeat's sound reaches it, at ") + std::to_string(asked) +
						" m a second (-renderechosoundspeed)");
				}
				else
				{
					LogString(std::string("echo sense: ") + switchName + " takes a number from 0 to 100000 (metres a second, 0 for every wall at once), so it stays at 172");
				}
			}
		}

		extern int ToyShadowsMode;
		// -shadowsoff, not -noshadows, because the level name switch -n used to take any word starting with -n. It reads only the
		// whole word now (LEVEL-SWITCH-1), but the names stay as they are, so that launch options already written keep working.
		if (CommandLineHasWord(command_line, "-shadowsoff"))
		{
			ToyShadowsMode = 0;
			ShadowVolumesOn = 0;
			LightingNow = kLightingGouraud;
		}
		// Like SHADOWAMBIENT, this only changes what this player's own screen draws, so it needs no -dev. See light_choice.h.
		if (CommandLineHasWord(command_line, "-shadowambient"))
		{
			ShadowAmbientOn = 1;
		}
		extern int ShadowLightsByNearest;
		if (devSwitch("-shadownearest"))
		{
			ShadowLightsByNearest = 1;
		}
		// The alien ways ("For Aliens, Floor is lava", #109) are on for every player since the flip (2026-11-11): each level's start reads
		// what the console's FLOORISLAVA asked (floor_is_lava.h), and the aliens search the grid (npc_grid.h). -alienways and -alienwaysgrid,
		// the developer's switches for them while they were made and filmed, are gone. The ones below are still a developer's.

		// Modified 2026-11-08 by Melanikus for the AvP port: the alien's mover on the grid's way (#149, alien_ways.h). It picks one goal for an
		// alien whatever its state, and heads it straight there when there's no way. Its own switch, so one exe films the grid with and
		// without it. (Modified 2026-11-11 by Melanikus (Third): the grid is always on since the flip, so it needs only -dev.)
		if (devSwitch("-alienwaysmover"))
		{
			AlienWaysMoverSwitchedOn = 1;
			LogString("alien ways: the mover picks where each alien heads, the same whatever its state, and heads it straight there with no way (-alienwaysmover)");
		}

		// Added 2026-11-11 by Melanikus (Third) for the AvP port (#109; PO's decision R-LAVA-P2): the developer's view of the aliens' ways,
		// coloured lines through the level (alien_ways_view.h), drawn only when asked for, so it stays a filming tool now the ways are on for
		// every player. It needs nothing else: it draws only the guide's ways, and with FLOORISLAVA OFF there are none. (Whether this
		// level has the ways can't be asked here, as it's only known once a level starts: modified 2026-11-11 by Melanikus (Third), the flip.)
		if (devSwitch("-alienwaysview"))
		{
			AlienWaysViewSwitchedOn = 1;
			LogString("alien ways: each alien's way is drawn over the level (-alienwaysview)");
		}
		extern int ShadowFlickerOn;
		if (devSwitch("-shadowflicker"))
		{
			ShadowFlickerOn = 1;
		}
		extern int ShadowShootOn;
		if (devSwitch("-shadowshoot"))
		{
			ShadowShootOn = 1;
			LogString("shadows: F9 sends a ray through the crosshair and logs what it goes through, F10 stops that polygon casting, and F5 undoes that (-shadowshoot)");
		}
		// The tag on the top right (ShadowStatus_Draw in d3d_render.cpp) is off until it's asked for, because it covers the game, and the
		// relay's line in play, at the top right. F7 shows and hides it in play, and -dev -statuson starts with it on, for a film that needs it.
		// -statusoff was how to hide it when it started on. It still means off, even with -statuson, so a launch line that says it gets
		// what it asked for, and the log says it isn't needed any more.
		extern int ShadowStatusOn;
		if (devSwitch("-statuson"))
		{
			ShadowStatusOn = 1;
			LogString("tag: shown on the top right from the start (-dev -statuson); F7 hides it");
		}
		if (CommandLineHasWord(command_line, "-statusoff"))
		{
			ShadowStatusOn = 0;
			LogString("tag: off (-statusoff), as it is anyway until F7 or -dev -statuson asks for it");
		}
		extern int ShadowsFullReport;
		if (devSwitch("-shadowreport"))
		{
			ShadowsFullReport = 1;
		}
		extern int ShadowsEvenGap;
		if (devSwitch("-shadowevengap"))
		{
			ShadowsEvenGap = 1;
		}
		extern int StaticSurfaceOn;
		if (devSwitch("-staticsurface"))
		{
			StaticSurfaceOn = 1;
		}
		extern int StaticSceneOn;
		if (devSwitch("-staticscene"))
		{
			StaticSceneOn = 1;
		}
		extern int StaticSceneNoLiveLights;
		if (devSwitch("-staticnolivelights"))
		{
			StaticSceneNoLiveLights = 1;
		}
		extern int StaticSurfaceCompare;
		if (devSwitch("-staticcompare"))
		{
			StaticSurfaceCompare = 1;
		}
		extern int StaticCompareDropsHalf;
		if (devSwitch("-staticcomparedrop"))
		{
			StaticCompareDropsHalf = 1;

			// It only acts while the routes are compared. When switches were found anywhere in a word, -staticcompare was found inside
			// this one and turned the comparing on, so this still does that.
			StaticSurfaceCompare = 1;
		}
		// The render seam (render_seam.h): the render lists through the seam's renderer, a frame's lists drawn both ways and compared, and
		// the compare's own check that it can find a difference. Added 2026-12-03 for the AvP port.
		extern bool RenderSeam_New;
		extern bool RenderSeam_DropCheck;
		extern int RenderSeam_CompareFrame;
		extern int RenderSeam_CompareEvery;
		extern bool RenderSeam_FixedTime;
		extern bool RenderSeam_DropSurface;
		extern bool RenderSeam_DropLight;
		extern int RenderSeam_TickDrawsAt;
		extern bool RenderSeam_TickDrawsCheck;
		extern int RenderSeam_ExtraDrawingDraws;
		if (char const *extraSwitch = devNumber("-renderextradraws="))
		{
			long const asked = strtol(extraSwitch + strlen("-renderextradraws="), 0, 10);
			if (asked >= 1 && asked <= 1000)
			{
				RenderSeam_ExtraDrawingDraws = (int)asked;
				LogString("render seam: " + std::to_string(asked) + " more random numbers are drawn as each frame's drawing starts (-renderextradraws, the own ring's check)");
			}
		}
		if (devSwitch("-renderownrandom"))
		{
			FastRandom_DrawingRingOn(true);
			LogString("render seam: the drawing draws its random numbers from a ring of its own, started from each frame's number (-renderownrandom)");
		}
		extern bool RenderSeam_RoomsInTheTick;
		extern int RenderSeam_RoomsWrongFrom;
		extern bool RenderSeam_WaterInTheTick;
		extern int RenderSeam_WaterWrongFrom;
		if (devSwitch("-renderwaterinthetick"))
		{
			RenderSeam_WaterInTheTick = true;
			LogString("render seam: every water of the level is checked by the sim's step, every frame, not only the water on screen (-renderwaterinthetick)");
		}
		if (char const *waterWrong = devNumber("-renderwaterwrong="))
		{
			long const asked = strtol(waterWrong + strlen("-renderwaterwrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_WaterWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " the step checks the water 100,000 too high (-renderwaterwrong, the control)");
			}
		}
		extern bool RenderSeam_ModelsInTheTick;
		extern int RenderSeam_ModelsWrongFrom;
		if (devSwitch("-rendermodelsinthetick"))
		{
			// The models follow the things in play, which the rooms decide: the rooms go to the sim's step with them
			RenderSeam_ModelsInTheTick = true;
			RenderSeam_RoomsInTheTick = true;
			LogString("render seam: every animated model is updated by the sim's step after the tick, not only while drawn; the rooms in play go there too (-rendermodelsinthetick)");
		}
		if (char const *modelsWrong = devNumber("-rendermodelswrong="))
		{
			long const asked = strtol(modelsWrong + strlen("-rendermodelswrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_ModelsWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " every model's update runs twice (-rendermodelswrong, the control)");
			}
		}
		extern bool RenderSeam_ParticlesInTheTick;
		extern int RenderSeam_ParticlesWrongFrom;
		if (devSwitch("-renderparticlesinthetick"))
		{
			RenderSeam_ParticlesInTheTick = true;
			LogString("render seam: the particles, ripples, scent trails, explosions and decals are moved by the sim's step after the tick, every one, not only while drawn (-renderparticlesinthetick)");
		}
		if (char const *particlesWrong = devNumber("-renderparticleswrong="))
		{
			long const asked = strtol(particlesWrong + strlen("-renderparticleswrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_ParticlesWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " no particle ages in the step (-renderparticleswrong, the control)");
			}
		}
		extern bool RenderSeam_GunInTheTick;
		extern int RenderSeam_GunWrongFrom;
		if (devSwitch("-rendergunintick"))
		{
			// The drawing then only draws the gun, as it only draws the other models when the sim's step has worked them out: the models
			// go to the step with it (and the rooms with them, as above)
			RenderSeam_GunInTheTick = true;
			RenderSeam_ModelsInTheTick = true;
			RenderSeam_RoomsInTheTick = true;
			LogString("render seam: the player's gun model (a marine's, a Predator's or an Alien's) is worked out, and a marine's gun placed (a late weapon's second shot), in the player's part of the view, not only while the HUD draws it; the models go to the step with it (-rendergunintick)");
		}
		if (char const *gunWrong = devNumber("-rendergunwrong="))
		{
			long const asked = strtol(gunWrong + strlen("-rendergunwrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_GunWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " the gun model is worked out twice a frame (-rendergunwrong, the control)");
			}
		}
		extern bool RenderSeam_PlayerRandom;
		extern int RenderSeam_PlayerRandomWrongFrom;
		if (devSwitch("-renderplayerrandom"))
		{
			RenderSeam_PlayerRandom = true;
			LogString("render seam: the player's weapon draws its random numbers from the sim's rings, not the drawing's (-renderplayerrandom)");
		}
		if (char const *playerRandomWrong = devNumber("-renderplayerrandomwrong="))
		{
			long const asked = strtol(playerRandomWrong + strlen("-renderplayerrandomwrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_PlayerRandomWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " the player's part draws one more number from the sim's ring (-renderplayerrandomwrong, the control)");
			}
		}
		extern bool RenderSeam_FireInTheTick;
		extern int RenderSeam_FireWrongFrom;
		extern bool RenderSeam_LightsInTheTick;
		if (devSwitch("-renderfireinthetick"))
		{
			// The fire is made where the model's parts are and lit where its thing is: the models and the lights go to the step with it
			// (and the rooms with them, as above)
			RenderSeam_FireInTheTick = true;
			RenderSeam_ModelsInTheTick = true;
			RenderSeam_LightsInTheTick = true;
			RenderSeam_RoomsInTheTick = true;
			LogString("render seam: a burning thing's fire and glow are made by the sim's step after the tick for every burning thing in play, not only while drawn; the models and the lights go to the step with it (-renderfireinthetick)");
		}
		if (char const *fireWrong = devNumber("-renderfirewrong="))
		{
			long const asked = strtol(fireWrong + strlen("-renderfirewrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_FireWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " no fire is made (-renderfirewrong, the control)");
			}
		}
		extern bool RenderSeam_FixedDetail;
		extern int RenderSeam_FixedDetailWrongFrom;
		extern bool RenderSeam_DetailMinimal;
		if (devSwitch("-renderfixeddetail"))
		{
			RenderSeam_FixedDetail = true;
			LogString("render seam: the game's own effects take the starting detail setting on every machine, not this machine's (-renderfixeddetail)");
		}
		if (char const *detailWrong = devNumber("-renderfixeddetailwrong="))
		{
			long const asked = strtol(detailWrong + strlen("-renderfixeddetailwrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_FixedDetailWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " the game's effects take this machine's detail setting again (-renderfixeddetailwrong, the control)");
			}
		}
		if (devSwitch("-renderdetailminimal"))
		{
			RenderSeam_DetailMinimal = true;
			LogString("render seam: this copy plays as a machine with the lowest detail setting (-renderdetailminimal, a test's switch)");
		}
		extern bool RenderSeam_SkipDrawing;
		if (devSwitch("-renderskipdrawing"))
		{
			RenderSeam_SkipDrawing = true;
			LogString("render seam: the frames aren't drawn; only the local player's part of the view runs (-renderskipdrawing)");
		}
		extern bool RenderSeam_LightsInTheTick;
		extern int RenderSeam_LightsWrongFrom;
		if (devSwitch("-renderlightsinthetick"))
		{
			// The lights follow the things in play, which the rooms decide: the rooms go to the sim's step with them
			RenderSeam_LightsInTheTick = true;
			RenderSeam_RoomsInTheTick = true;
			LogString("render seam: where every light is is set by the sim's step after the tick, and the short-lived lights are freed right before the tick, not in the drawing; the rooms in play go there too (-renderlightsinthetick)");
		}
		if (char const *lightsWrong = devNumber("-renderlightswrong="))
		{
			long const asked = strtol(lightsWrong + strlen("-renderlightswrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_LightsWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " the step puts every light 100,000 above its thing (-renderlightswrong, the control)");
			}
		}
		if (devSwitch("-renderroomsinthetick"))
		{
			RenderSeam_RoomsInTheTick = true;
			LogString("render seam: the rooms in play are decided by the sim's step after the tick, not in the drawing (-renderroomsinthetick)");
		}
		if (char const *roomsWrong = devNumber("-renderroomswrong="))
		{
			long const asked = strtol(roomsWrong + strlen("-renderroomswrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_RoomsWrongFrom = (int)asked;
				LogString("render seam: from frame " + std::to_string(asked) + " no room is in view after the rooms are decided (-renderroomswrong, the control)");
			}
		}
		extern int RenderSeam_RandomDrawsAt;
		if (char const *randomSwitch = devNumber("-renderrandomdraws="))
		{
			long const asked = strtol(randomSwitch + strlen("-renderrandomdraws="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				RenderSeam_RandomDrawsAt = (int)asked;
				LogString("render seam: the random numbers drawn outside the sim's tick are counted, and said at frame " + std::to_string(asked) + " (-renderrandomdraws)");
			}
		}
		if (devSwitch("-rendertickdrawscheck"))
		{
			RenderSeam_TickDrawsCheck = true;
		}
		if (char const *tickSwitch = devNumber("-rendertickdraws="))
		{
			char *afterNumber = 0;
			long const asked = strtol(tickSwitch + strlen("-rendertickdraws="), &afterNumber, 10);
			if (asked >= 1 && asked <= 1000000 && afterNumber && (*afterNumber == 0 || *afterNumber == ' '))
			{
				RenderSeam_TickDrawsAt = (int)asked;
				LogString("render seam: the drawing done during the sim's tick is counted, and said at frame " + std::to_string(asked) + " (-rendertickdraws)");
			}
			else
			{
				LogString("render seam: -rendertickdraws= takes a frame from 1 to 1000000, so nothing is counted");
			}
		}
		if (devSwitch("-renderdroplight"))
		{
			RenderSeam_DropLight = true;
		}
		if (devSwitch("-renderdropsurface"))
		{
			RenderSeam_DropSurface = true;
		}
		extern int RenderSeam_ScreenAt;
		extern int RenderSeam_ScreenEvery;
		// The game's one clock (game_clock.h) counts looks time by the frames under -renderfixedtime, and its control looks at them too
		extern int GlobalFrameCounter;
		GameClock_KnowTheFrames(&GlobalFrameCounter);
		if (devSwitch("-renderfixedtime"))
		{
			// The random numbers were started from the clock before the switches were read (SetFastRandom above): from a fixed number now
			RenderSeam_FixedTime = true;
			GameClock_LooksFollowTheFrames(true);   // what only shows animates by the frames too (game_clock.h)
			FastRandom_StartFrom(1);
			LogString("render seam: every frame counts as 16 ms, and the random numbers start from 1 (-renderfixedtime)");
		}
		// -renderlookswrong=F: the looks clock's control (game_clock.h), a second ahead from frame F. Added 2026-12-03 for the AvP port.
		if (char const *looksWrong = devNumber("-renderlookswrong="))
		{
			long const asked = strtol(looksWrong + strlen("-renderlookswrong="), 0, 10);
			if (asked >= 1 && asked <= 1000000)
			{
				GameClock_LooksWrongFrom((int)asked);
				LogString("render seam: from frame " + std::to_string(asked) + " the looks clock is a second ahead (-renderlookswrong, the control)");
			}
		}
		// The sim's checksum (sim_checksum.h): every N frames the world's sums go to the log, and its control moves one creature 1 mm at
		// frame F, so the sums must see it. Added 2026-12-03 for the AvP port.
		for (int which = 0; which < 2; which++)
		{
			char const *const switchName = which == 0 ? "-simchecksum=" : "-simnudge=";
			char const *const simSwitch = devNumber(switchName);
			if (simSwitch)
			{
				char *afterNumber = 0;
				long const asked = strtol(simSwitch + strlen(switchName), &afterNumber, 10);
				if (asked >= 1 && asked <= 1000000 && afterNumber && (*afterNumber == 0 || *afterNumber == ' '))
				{
					(which == 0 ? SimChecksum_Every : SimChecksum_NudgeAt) = (int)asked;
					LogString(std::string("sim checksum: ") + switchName + std::to_string(asked));
				}
				else
				{
					LogString(std::string("sim checksum: ") + switchName + " takes a number from 1 to 1000000, so it's left off");
				}
			}
		}
		// Which thing (sim_checksum.h, -simchecksumthings=F): every frame up to F also gets a line for each thing, so two runs' logs say
		// which thing parted. Up to 1000 frames, as each is a line a thing. Modified 2026-12-04 for the AvP port.
		if (char const *const thingsSwitch = devNumber("-simchecksumthings="))
		{
			char *afterNumber = 0;
			long const asked = strtol(thingsSwitch + strlen("-simchecksumthings="), &afterNumber, 10);
			if (asked >= 1 && asked <= 1000 && afterNumber && (*afterNumber == 0 || *afterNumber == ' '))
			{
				SimChecksum_ThingsUpTo = (int)asked;
				LogString("sim checksum: -simchecksumthings=" + std::to_string(asked) + " (written only with -simchecksum as well)");
			}
			else
			{
				LogString("sim checksum: -simchecksumthings= takes a number from 1 to 1000, so it's left off");
			}
		}
		for (int which = 0; which < 2; which++)
		{
			char const *const switchName = which == 0 ? "-renderscreenat=" : "-renderscreenevery=";
			char const *const screenSwitch = devNumber(switchName);
			if (screenSwitch)
			{
				char *afterNumber = 0;
				long const asked = strtol(screenSwitch + strlen(switchName), &afterNumber, 10);
				if (asked >= 1 && asked <= 1000000 && afterNumber && (*afterNumber == 0 || *afterNumber == ' '))
				{
					(which == 0 ? RenderSeam_ScreenAt : RenderSeam_ScreenEvery) = (int)asked;
					LogString(std::string("render seam: whole screens are saved: ") + switchName + std::to_string(asked));
				}
				else
				{
					LogString(std::string("render seam: ") + switchName + " takes a number from 1 to 1000000, so no screen is saved for it");
				}
			}
		}
		if (devSwitch("-rendernew"))
		{
			RenderSeam_New = true;
			LogString("render seam: the render lists go through the seam's Direct3D 9 renderer (-rendernew)");
		}
		// A run with no screen (render_tripwire.h): no Direct3D, a stand-in device that counts every call made to it, and the render
		// lists drawn by the renderer that draws nothing. Added 2026-12-03 for the AvP port.
		extern bool Headless;
		extern bool HeadlessControl;
		if (devSwitch("-renderheadless"))
		{
			Headless = true;
			LogString("headless: no Direct3D; a stand-in device counts every call made to it, and the render lists go to the renderer that "
				"draws nothing (-renderheadless)");
			if (devSwitch("-renderheadlesscontrol"))
			{
				HeadlessControl = true;
				LogString("headless: the control, one deliberate call to the stand-in on the first frame, which its count must name "
					"(-renderheadlesscontrol)");
			}
		}
		if (devSwitch("-renderdropcheck"))
		{
			RenderSeam_DropCheck = true;
			LogString("render seam: the seam leaves out every other polygon, so the compare must find a difference (-renderdropcheck)");
		}
		char const *compareSwitch = devNumber("-rendercompare=");
		if (compareSwitch)
		{
			// a frame from 1 to 1,000,000; anything else compares nothing, rather than quietly comparing a frame nobody asked for
			char *afterNumber = 0;
			long const asked = strtol(compareSwitch + strlen("-rendercompare="), &afterNumber, 10);
			if (asked >= 1 && asked <= 1000000 && afterNumber && (*afterNumber == 0 || *afterNumber == ' '))
			{
				RenderSeam_CompareFrame = (int)asked;
				LogString("render seam: frame " + std::to_string(asked) + "'s render lists are drawn both ways and compared (-rendercompare)");
			}
			else
			{
				LogString("render seam: -rendercompare= takes a frame from 1 to 1000000, so nothing is compared");
			}
		}
		char const *everySwitch = devNumber("-rendercompareevery=");
		if (everySwitch)
		{
			char *afterNumber = 0;
			long const asked = strtol(everySwitch + strlen("-rendercompareevery="), &afterNumber, 10);
			if (asked >= 1 && asked <= 100000 && afterNumber && (*afterNumber == 0 || *afterNumber == ' '))
			{
				RenderSeam_CompareEvery = (int)asked;
				LogString("render seam: every " + std::to_string(asked) + "th frame's render lists are drawn both ways and compared (-rendercompareevery)");
			}
			else
			{
				LogString("render seam: -rendercompareevery= takes a number of frames from 1 to 100000, so nothing more is compared");
			}
		}
		extern int KeptPrismsOff;
		// not -nokeptprisms, for the same reason as -shadowsoff
		// they're off unless this says otherwise, and -keptprismsoff is still accepted, so that an old launch option does no harm
		if (devSwitch("-keptprismson"))
		{
			KeptPrismsOff = 0;
		}
		extern int ShadowsDepthGap;
		if (devSwitch("-shadowdepthgap"))
		{
			ShadowsDepthGap = 1;
			LogString("shadows: a shadow's start stands further behind its polygon as depth gets coarser (-shadowdepthgap), on prisms made each frame only: not kept prisms, and not the walls -staticscene walks");
		}
		char const *biasSwitch = devNumber("-shadowbiassteps=");
		if (biasSwitch)
		{
			extern float ShadowSurfaceBias;
			extern int ShadowBiasSteps;
			// anything but a number from 1 to 64 leaves the margin as it was, rather than quietly testing a margin nobody asked for
			char const *number = biasSwitch + strlen("-shadowbiassteps=");
			char *afterNumber = 0;
			long const asked = strtol(number, &afterNumber, 10);

			// it has to start with a digit and stop where the switch stops, so that 5abc and 5.9 aren't taken for 5
			bool const wholeNumber = *number >= '0' && *number <= '9' && (*afterNumber == 0 || *afterNumber == ' ' || *afterNumber == '\t');

			if (wholeNumber && asked >= 1 && asked <= 64)
			{
				ShadowBiasSteps = (int)asked;
				ShadowSurfaceBias = -(float)ShadowBiasSteps / 16777216.0f;
				LogString("shadows: the surface pictures' margin is " + std::to_string(asked) + " depth steps (-shadowbiassteps)");
			}
			else
			{
				LogString("shadows: -shadowbiassteps needs a number from 1 to 64, so it was ignored");
			}
		}
		// How far along its way an alien aims, so it curves round bends (alien_ways.h). Anything but a whole number from 0 to 10000 leaves it
		// at 1.5 m; 0 aims at the way's next point, as before, so a film can compare the two.
		char const *aimSwitch = devNumber("-alienwaysaim=");
		if (aimSwitch)
		{
			char const *number = aimSwitch + strlen("-alienwaysaim=");
			char *afterNumber = 0;
			long const asked = strtol(number, &afterNumber, 10);
			bool const wholeNumber = *number >= '0' && *number <= '9' && (*afterNumber == 0 || *afterNumber == ' ' || *afterNumber == '\t');

			if (wholeNumber && asked >= 0 && asked <= kAlienWaysAimMostAheadMm)
			{
				AlienWaysAimAheadMm = (int)asked;
				LogString("alien ways: an alien aims " + std::to_string(asked) + " mm along its way (-alienwaysaim)");
			}
			else
			{
				LogString("alien ways: -alienwaysaim needs a whole number from 0 to 10000, so it was ignored");
			}
		}
		// One alien, by the guide's place for it, gets a line in the log every frame: what its state did, whether its way steered it, its grip
		// and the marine scent round it (alien_ways.h). Off unless asked. Anything but a whole number from 0 to 63 leaves it off.
		char const *watchSwitch = devNumber("-alienwayswatch=");
		if (watchSwitch)
		{
			char const *number = watchSwitch + strlen("-alienwayswatch=");
			char *afterNumber = 0;
			long const asked = strtol(number, &afterNumber, 10);
			bool const wholeNumber = *number >= '0' && *number <= '9' && (*afterNumber == 0 || *afterNumber == ' ' || *afterNumber == '\t');

			if (wholeNumber && asked >= 0 && asked <= kAlienWaysMostWatchPlace)
			{
				AlienWaysWatchPlace = (int)asked;
				LogString("alien ways: the alien with the guide's place " + std::to_string(asked) + " is watched every frame (-alienwayswatch)");
			}
			else
			{
				LogString("alien ways: -alienwayswatch needs a whole number from 0 to 63, so it was ignored");
			}
		}
		extern int KeptSnap;
		// if both are given, -keptsnapfar wins, as it always has
		if (devSwitch("-keptsnapfar"))
		{
			KeptSnap = 2;
		}
		else if (devSwitch("-keptsnap"))
		{
			KeptSnap = 1;
		}

		// Walls drawn from the fixed buffer have no corners on the list, so their prisms always go through the card's own sums. Exact corners against
		// the scene's cut ones are what made kept prisms flicker, so these always use the cut ones.
		if (StaticSceneOn && !KeptSnap)
		{
			KeptSnap = 1;
		}
		extern int ToyShadowsDarkness;
		char const *darkSwitch = devNumber("-shadowdark=");
		if (darkSwitch)
		{
			int const asked = atoi(darkSwitch + strlen("-shadowdark="));
			ToyShadowsDarkness = (asked < 0) ? 0 : (asked > 99) ? 99 : asked;
		}
		extern int ToyShadowsSoft;
		char const *softSwitch = devNumber("-shadowsoft=");
		if (softSwitch)
		{
			int const asked = atoi(softSwitch + strlen("-shadowsoft="));
			ToyShadowsSoft = (asked < 0) ? 0 : (asked > 32) ? 32 : asked;
		}
		extern int ToyShadowsPositions;
		char const *positionsSwitch = devNumber("-shadowpositions=");
		if (positionsSwitch)
		{
			int const asked = atoi(positionsSwitch + strlen("-shadowpositions="));
			ToyShadowsPositions = (asked < 1) ? 1 : (asked > 8) ? 8 : asked;
		}
		extern int ToyShadowsNearLights;
		char const *nearSwitch = devNumber("-shadownearlights=");
		if (nearSwitch)
		{
			int const asked = atoi(nearSwitch + strlen("-shadownearlights="));
			ToyShadowsNearLights = (asked < 0) ? 0 : (asked > 12) ? 12 : asked;
		}
		extern int ToyShadowsLampSize;
		char const *lampSwitch = devNumber("-shadowlampsize=");
		if (lampSwitch)
		{
			int const asked = atoi(lampSwitch + strlen("-shadowlampsize="));
			ToyShadowsLampSize = (asked < 0) ? 0 : (asked > 2000) ? 2000 : asked;
		}
		extern int ToyShadowsFlareSize;
		char const *flareSizeSwitch = devNumber("-shadowflaresize=");
		if (flareSizeSwitch)
		{
			int const asked = atoi(flareSizeSwitch + strlen("-shadowflaresize="));
			ToyShadowsFlareSize = (asked < 0) ? 0 : (asked > 2000) ? 2000 : asked;
		}
		extern int ToyShadowsModelGap;
		char const *modelGapSwitch = devNumber("-shadowmodelgap=");
		if (modelGapSwitch)
		{
			int const asked = atoi(modelGapSwitch + strlen("-shadowmodelgap="));
			ToyShadowsModelGap = (asked < 8) ? 8 : (asked > 200) ? 200 : asked;
		}
		extern int ToyShadowsFlareReach;
		char const *reachSwitch = devNumber("-shadowflarereach=");
		if (reachSwitch)
		{
			int const asked = atoi(reachSwitch + strlen("-shadowflarereach="));
			ToyShadowsFlareReach = (asked < 50) ? 50 : (asked > 400) ? 400 : asked;
		}
		extern int ToyShadowsFlareCap;
		char const *flareSwitch = devNumber("-shadowflare=");
		if (flareSwitch)
		{
			int const asked = atoi(flareSwitch + strlen("-shadowflare="));
			ToyShadowsFlareCap = (asked < 10) ? 10 : (asked > 800) ? 800 : asked;
		}
		extern int ToyShadowsWorld;
		char const *worldSwitch = devNumber("-shadowworld=");
		if (worldSwitch)
		{
			int const asked = atoi(worldSwitch + strlen("-shadowworld="));
			ToyShadowsWorld = (asked < 10) ? 10 : (asked > 100) ? 100 : asked;
		}
		extern int ToyShadowsTest;
		if (devSwitch("-shadowtest"))
		{
			ToyShadowsTest = 1;
		}
		extern int ShadowsPretendNoFloatBlend;
		if (devSwitch("-shadownofloatblend"))
		{
			ShadowsPretendNoFloatBlend = 1;
		}
		extern int ToyShadowsMaxLights;
		char const *lightsSwitch = devNumber("-shadowlights=");
		if (lightsSwitch)
		{
			int const asked = atoi(lightsSwitch + strlen("-shadowlights="));
			ToyShadowsMaxLights = (asked < 1) ? 1 : (asked > 20) ? 20 : asked;
		}
		extern int ToyShadowsMaxBrief;
		char const *briefSwitch = devNumber("-shadowbrief=");
		if (briefSwitch)
		{
			int const asked = atoi(briefSwitch + strlen("-shadowbrief="));
			ToyShadowsMaxBrief = (asked < 0) ? 0 : (asked > 12) ? 12 : asked;
		}
		extern int ToyShadowsCasters;
		char const *castersSwitch = devNumber("-shadowcasters=");
		if (castersSwitch)
		{
			int const asked = atoi(castersSwitch + strlen("-shadowcasters="));
			ToyShadowsCasters = (asked < 0) ? 0 : (asked > 7) ? 7 : asked;
		}
		LogString(ToyShadowsMode ? "toy-shadows: on" : "toy-shadows: off");
		extern int KeptSnap;
		LogString((KeptSnap == 2) ? "shadows: a kept prism's near ends are cut each frame like the walls, and its far ends stay exact (-keptsnapfar)"
			: (KeptSnap == 1) ? "shadows: a kept prism's corners are cut each frame like the walls (-keptsnap)" : "shadows: a kept prism's corners stay exact");
		extern int ShadowsEvenGap;
		LogString(ShadowsEvenGap ? "shadows: each corner works out where its shadow starts (-shadowevengap)" : "shadows: one gap for a whole polygon");
	}

	if (CommandLineHasWord(command_line, "-intro"))	{
		WeWantAnIntro();
	}

	if (CommandLineHasWord(command_line, "-qm"))
	{
		QuickStartMultiplayer = 1;
	}
	else if (CommandLineHasWord(command_line, "-qa"))
	{
		QuickStartMultiplayer = 2;
	}
	else if (CommandLineHasWord(command_line, "-qp"))
	{
		QuickStartMultiplayer = 3;
	}
	else
	{
		QuickStartMultiplayer = 0;
	}

	if (CommandLineHasWord(command_line, "-keeprif"))
	{
		KeepMainRifFile = TRUE;
	}

	// The mouse is kept inside the game's window unless -dontgrabmouse says not to. (-m used to ask for this. It isn't read any more,
	// because this line has made it so whatever -m said, and an -m left in old launch options does nothing, as before.)
	UseMouseCentreing = TRUE;

	// windowed mode?
	if (CommandLineHasWord(command_line, "-w"))
	{
		WindowMode = WindowModeSubWindow;
	}

	// -dev -windowed: a test copy in a window on its own half of the screen, the first copy on the left and the second (-dev -secondcopy)
	// on the right, so two copies run side by side on one PC (window_slot.h). A word only: the size comes from the screen, never from the
	// command line, and the player's settings aren't changed.
	if (CommandLineHasWord(command_line, "-windowed"))
	{
		if (CommandLineAsksForDev(command_line))
		{
			WindowMode = WindowModeSubWindow;
			WindowSlot_TurnOn(secondCopy);
			LogString(secondCopy ? "windowed: this copy opens in a window on the right half of the screen (-dev -windowed)"
				: "windowed: this copy opens in a window on the left half of the screen (-dev -windowed)");
		}
		else
		{
			LogString("windowed: -windowed needs -dev, so this copy opens as it usually does");
		}
	}

	if (CommandLineHasWord(command_line, "-dontgrabmouse"))
	{
		// the mouse is let go, whatever the lines above say
		UseMouseCentreing = FALSE;
	}

	// a run is always in a window, and always leaves the mouse where it is: it's someone else's
	if (HudsonRunIsOn)
	{
		WindowMode = WindowModeSubWindow;
		UseMouseCentreing = FALSE;
	}

	if (UseMouseCentreing)
	{
		InitCentreMouseThread();
	}

//	#endif //AVP_DEBUG_VERSION

	// -server and -client start a network game straight away, so they have to be the words themselves: a level's name given to -n may
	// hold a '-', and a name like arena-server mustn't open a game to the network (SWITCH-WORDS-1)
	if (CommandLineHasWord(command_line, "-server"))
	{
		//game has been launched by mplayer , we best humour it
		LobbiedGame = LobbiedGame_Server;
		if (!Net_InitLobbiedGame())
		{
			CloseDebugConsole();
			exit(0x6364);
		}
	}
	else if (CommandLineHasWord(command_line, "-client"))
	{
		//ditto
		LobbiedGame = LobbiedGame_Client;
		if (!Net_InitLobbiedGame())
		{
			CloseDebugConsole();
			exit(0x6364);
		}
	}
	else if (CommandLineHasWord(command_line, "-debug"))
	{
		DebuggingCommandsActive = 1;
	}

	// -ip <address> fills in the address on the page for joining a game. It's outside input, so a word too long to be an address is
	// refused whole, not cut short: an address cut short could be another address.
	{
		// CommandLineIPAddressString holds 15 letters and its end marker (MAX_IPADDRESS_LENGTH, in menu_data.cpp)
		char address[15 + 1];
		const CommandLineWordAfterAnswer asked = CommandLineWordAfter(command_line, "-ip", address, sizeof(address));

		if (asked == kWordAfterFound)
		{
			memcpy(CommandLineIPAddressString, address, strlen(address) + 1);
		}
		else if (asked == kWordAfterNothing)
		{
			LogString("command line: -ip is ignored: no address follows it");
		}
		else if (asked == kWordAfterTooLong)
		{
			LogString("command line: -ip is ignored: what follows it is longer than an address can be");
		}
	}

	#if PLAY_INTRO//(MARINE_DEMO||ALIEN_DEMO||PREDATOR_DEMO)
	if (!LobbiedGame) { // Edmond
		WeWantAnIntro();
	}
	#endif

	// Initialise 'fast' file system
	FF_Init();

	InitGame();

	Env_List[0]->main = LevelName;

	// as per linux port
	AvP.CurrentEnv = AvP.StartingEnv = I_Gen1;

	/******* System initialisation **********/

	GameClock_FineTimer(true);

	// Initialise main window, windows procedure etc
	InitialiseWindowsSystem(hInstance, nCmdShow, WinInitFull);
	InitialiseSystem();
	InitialiseRenderer();

	if (!InitialiseDirect3D())
	{
		// the device might have actually created OK, but maybe we are missing an important shader, so release
		// this first so we can exit fullscreen mode if needed
		ReleaseDirect3D();

		ChangeWindowsSize(1, 1);

		// give the user back their mouse cursor
		if (UseMouseCentreing)
		{
			FinishCentreMouseThread();
		}

		std::string error = "Failed to initialise Direct3D backend.\n" + GetLastErrorMessage();
		Hudson_StopIfTheGameWantsToAsk(error.c_str());
		MessageBox(hWndMain, error.c_str(), "Couldn't create render device!", MB_OK | MB_ICONSTOP);
		CloseDebugConsole();
		exit(-1);
	}

	// load common font
	if (IsDemoVersion()) {
		AAFontImageNumber = Tex_CreateFromRIM("graphics/Menus/smallfont.RIM");
	}
	else {
		AAFontImageNumber = Tex_CreateFromRIM("graphics/Common/aa_font.RIM");
	}

	extern void CalculateWidthsOfAAFont();
	CalculateWidthsOfAAFont();

	// call a function to remove the red grid from the small font texture- only if the texture is loaded
	if (MISSING_TEXTURE != AAFontImageNumber)
	{
		DeRedTexture((Texture)Tex_GetTextureDetails(AAFontImageNumber));
	}

	// load slider graphics
	AVPMENUGFX_SLIDERBAR       = Tex_CreateFromRIM("graphics/Menus/SliderBar.RIM");
	AVPMENUGFX_SLIDER          = Tex_CreateFromRIM("graphics/Menus/Slider.RIM");

	Con_Init();

	Net_Initialise();

	LoadKeyConfiguration();

	/*-------------------Patrick 2/6/97-----------------------
	Start the sound system
	----------------------------------------------------------*/
	SoundSys_Start();
	Music_Start();

	// A run makes no sound. This is the same as the sound being switched off: nothing gets played, and nothing else changes. The echo
	// sense's scripted runs (-renderechoalways) need the sounds playing, for the echo to light them, so there they play and nothing is
	// heard: the listener's volume stays at 0 (openal_audio.cpp).
	if (HudsonRunIsOn && EchoSense_Always)
	{
		extern void Sound_MakeUnheard();
		Sound_MakeUnheard();
		LogString("echo sense: in this run the sounds play for the echo to light, and nothing is heard (-renderechoalways)");
	}
	else if (HudsonRunIsOn)
	{
		SoundSys_SwitchOff();
	}

	// get rid of the mouse cursor
	SetCursor(NULL);

	// load language file and setup text string access
	InitTextStrings();

	BuildMultiplayerLevelNameArray(); //sort out multiplayer level names

	AvP.LevelCompleted = 0;
	LoadSounds("PLAYER");

	#if PREDATOR_DEMO||MARINE_DEMO||ALIEN_DEMO
	if(AvP_MainMenus())
	#else

	// support removing limit on number of game saves
	unlimitedSaves = Config_GetBool("[Misc]", "UnlimitedSaves", false);

	while (AvP_MainMenus() && bRunning)
	#endif
	{
		// start of level load
		BOOL menusActive = FALSE;
		int thisLevelHasBeenCompleted = 0;

		mainMenu = false;

		#if !(PREDATOR_DEMO||MARINE_DEMO||ALIEN_DEMO)
		// -n names a level to load instead of the one the menus chose. level_switch.h says when it's used, and when it's ignored.
		{
			static_assert(kLevelSwitchMostLetters < sizeof(LevelName), "LevelName has room for any name -n can give");

			char named[kLevelSwitchMostLetters + 1];
			bool const networkGame = AvP.Network != I_No_Network;
			bool const loadingASave = LoadGameRequest != SAVELOAD_REQUEST_NONE;
			const LevelSwitchAnswer answer = LevelSwitch_Read(command_line, networkGame, loadingASave, named, sizeof(named));

			PlayingLevelFromSwitch = (answer == kLevelSwitchUseIt);

			if (answer == kLevelSwitchUseIt)
			{
				LogString(std::string("level: loading ") + named + ", which -n names, instead of " + LevelName + ", which the menus chose");
				strcpy_s(LevelName, sizeof(LevelName), named);
			}
			else if (answer != kLevelSwitchNotAsked)
			{
				LogString(std::string("level: -n is ignored: ") + LevelSwitch_Why(answer) + ". Loading " + LevelName + ".");
			}
		}
		#endif

		// turn off any special effects
		d3d_light_ctrl.ctrl = LCCM_NORMAL;

		/* Check Gamma Settings are correct after video mode change */
		InitialiseGammaSettings(RequestedGammaSetting);

		// Load precompiled shapes 
		start_of_loaded_shapes = load_precompiled_shapes();

		/***********  Load up the character stuff *******/
		InitCharacter();

		LoadRifFile(); /* sets up a map*/

		/*********** Process the data ************/
		AssignAllSBNames();
		StartGame();

		// What the level before had on screen is no use for this one's lights
		extern LightChoiceSamples lightChoiceSamples;
		LightChoice_Forget(&lightChoiceSamples);

		// after StartGame, because that's when every module that's controlled by something has been told so
		StaticLevel_BuildThisLevel();

		// what the level takes of its 40 blocks of memory, once it's loaded (mempool.h; Frost 2026-11-21, the owner's track import)
		LevelMemoryPool_Say();

		/* JH 28/5/97 */
		/* remove resident loaded 'fast' files */
//		ffcloseall();
		/*********** Play the game ***************/

		/* KJL 15:43:25 03/11/97 - run until this boolean is set to 0 */
		// (Not if the next level was called for while this one was still loading. Without this, he'd stay here alone.)
		AvP.MainLoopRunning = Coop_LevelChangeIsDue() ? 0 : 1;

		// a video on a wall in a level could make a sound, and it plays in real time
		if (!HudsonRunIsOn)
		{
			ScanImagesForFMVs();
		}
		else
		{
			// so a run's log says why its level's films never play (Dietrich's first measure run of the owner's Stranded, 2026-11-30)
			LogString("film screens: not looked for in a Hudson run, so no level film plays in it");
		}

		ResetFrameCounter();
		Game_Has_Loaded();
		ResetFrameCounter();

		if (AvP.Network != I_No_Network)
		{
			/*Need to choose a starting position for the player , but first we must look
			through the network messages to find out which generator spots are currently clear*/
			netGameData.myGameState = NGS_Playing;
			MinimalNetCollectMessages();
			TeleportNetPlayerToAStartingPosition(Player->ObStrategyBlock,1);
		}

		IngameKeyboardInput_ClearBuffer();

		uint32_t startTime = GameClock_Milliseconds();

		while (AvP.MainLoopRunning && bRunning) 
		{
			{
				ProcessorStageClock clock(kProcessorMessages);

				CheckForWindowsMessages();

				CursorHome();
			}

			#if debug
			if (memoryInitialisationFailure)
			{
				OutputDebugString("Initialisation not completed - out of memory!\n");
				textprint("Initialisation not completed - out of memory!\n");
				GLOBALASSERT(1 == 0);
			}
			#endif

			switch (AvP.GameMode)
			{
				case I_GM_Playing:
				{
					if ((!menusActive || (AvP.Network != I_No_Network && !netGameData.skirmishMode)) && !AvP.LevelCompleted)
					{
						//#if MainTextPrint 		/* debugging stuff */
						{
							if (ShowDebuggingText.FPS) ReleasePrintDebuggingText("FrameRate = %d fps\n",FrameRate);
							if (ShowDebuggingText.Environment) ReleasePrintDebuggingText("Environment %s\n", Env_List[AvP.CurrentEnv]->main);
							if (ShowDebuggingText.Coords) ReleasePrintDebuggingText("Player World Coords: %d,%d,%d\n",Player->ObWorld.vx,Player->ObWorld.vy,Player->ObWorld.vz);
							{
								PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *)(Player->ObStrategyBlock->SBdataptr);
								PLAYER_WEAPON_DATA* weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
								TEMPLATE_WEAPON_DATA *twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];
								if (ShowDebuggingText.GunPos)
								{
									PrintDebuggingText("Gun Position x:%d,y:%d,z:%d\n",twPtr->RestPosition.vx,twPtr->RestPosition.vy,twPtr->RestPosition.vz);
								}
							}
						}
						//#endif  /* MainTextPrint */

						ThisFramesRenderingHasBegun();

						{
							ProcessorStageClock clock(kProcessorGame);

							DoAllShapeAnimations();

							// The sim's step before the tick: what the render seam's switches move there (render_seam.h)
							extern void RenderSeam_SimStepBeforeTheTick();
							RenderSeam_SimStepBeforeTheTick();

							// The sim's tick: the render seam's -rendertickdraws counts the drawing done inside it (render_seam.h)
							extern bool RenderSeam_InTheTick;
							RenderSeam_InTheTick = true;
							UpdateGame();
							RenderSeam_InTheTick = false;

							// The sim's checksum, right after the frame's rules have run and before anything is drawn (sim_checksum.h)
							SimChecksum_Frame();

							// The sim's step after the tick: what the render seam's switches move out of the drawing (render_seam.h)
							extern void RenderSeam_SimStepAfterTheTick();
							RenderSeam_SimStepAfterTheTick();

							// From here to FlipBuffers the frame is drawn: with -renderownrandom its random numbers come from a ring of its own
							// (fast_random.h)
							extern int GlobalFrameCounter;
							FastRandom_BeginTheDrawing((uint32_t)GlobalFrameCounter);

							// -renderextradraws=N (render_seam.h), the own ring's check: N more draws as the drawing starts
							extern int RenderSeam_ExtraDrawingDraws;
							for (int extra = 0; extra < RenderSeam_ExtraDrawingDraws; extra++)
							{
								(void)FastRandom();
							}
						}

						{
							ProcessorStageClock clock(kProcessorViews);

							// -renderskipdrawing (render_seam.h): nothing is drawn, only the local player's part of the view runs
							extern bool RenderSeam_SkipDrawing;
							extern void AvpShowViews_TheLocalPlayersPart(void);

							if (RenderSeam_SkipDrawing)
							{
								AvpShowViews_TheLocalPlayersPart();
							}
							else
							{
								AvpShowViews();
							}
						}

						{
							ProcessorStageClock clock(kProcessorHud);

							// Do screen shot here so that text and hud graphics aren't shown
							extern bool RenderSeam_SkipDrawing;   // -renderskipdrawing (render_seam.h): no HUD either

							if (!RenderSeam_SkipDrawing)
							{
								MaintainHUD();
							}

							// A tester's mark: noted now, and its picture taken when this frame is drawn
							Mark_ReadKey();

							// SAY marks (-dev -saymarks only; hudson_saymarks.h): the probe's watch of his play, a frame on
							HudsonSayMarks_EndOfFrame();

							// Online play's lines: a player asking to join this host, the relay's news, and the relay and its round trip, kept up
							// at the top right for as long as the game goes through a relay (online_screens_page.h)
							OnlinePlay_Frame();

							FlushTextprintBuffer();

							// check music status
							Music_Check();
						}

						// check to see if we're pausing the game;
						// if so kill off any sound effects
						if (InGameMenusAreRunning() && ((AvP.Network != I_No_Network && netGameData.skirmishMode) || (AvP.Network == I_No_Network))) {
							SoundSys_StopAll();
						}
					}
					else
					{
						ReadUserInput();
						SoundSys_Management();

						ThisFramesRenderingHasBegun();
					}

					// draw ingame menu
					{
						ProcessorStageClock clock(kProcessorMenus);

						menusActive = AvP_InGameMenus();
					}

					if (AvP.RestartLevel) menusActive = FALSE;

					if (AvP.LevelCompleted)
					{
						SoundSys_FadeOutFast();
						DoCompletedLevelStatisticsScreen();
						thisLevelHasBeenCompleted = 1;
					}

					/* after this call, no more graphics can be drawn until the next frame */
					ThisFramesRenderingHasFinished();

					FlipBuffers();
					FastRandom_EndTheDrawing();   // the frame is drawn: random numbers from the sim's ring again
					FrameCounterHandler();

					if (HudsonRunIsOn)
					{
						Hudson_EndOfFrame();
					}

					// A dedicated server has no screen to wait for, so it holds its frames to its own rate (server_switch.h). Added
					// 2026-12-04 for the AvP port.
					if (ServerSwitch_IsOn)
					{
						ServerSwitch_HoldToTheFrameRate();
					}
					
					PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);

					if (!menusActive && playerStatusPtr->IsAlive && !AvP.LevelCompleted)
					{
						DealWithElapsedTime();
					}
					
					break;
				}
				case I_GM_Menus:
				{
					AvP.GameMode = I_GM_Playing;
					LOCALASSERT(AvP.Network == I_No_Network);
					break;
				}

				default:
				{
					GLOBALASSERT(2<1);
					break;
				}
			}

			if (AvP.RestartLevel)
			{
				AvP.RestartLevel = 0;
				AvP.LevelCompleted = 0;
				FixCheatModesInUserProfile(UserProfilePtr);
				RestartLevel();
			}
		} 
		// end of main game loop

		AvP.LevelCompleted = thisLevelHasBeenCompleted;
		mainMenu = true;

		FixCheatModesInUserProfile(UserProfilePtr);

		#if !(PREDATOR_DEMO||MARINE_DEMO||ALIEN_DEMO)
		TimeStampedMessage("We're out of the main loop");

		ReleaseAllFMVTextures();

		CONSBIND_WriteKeyBindingsToConfigFile();

		DeInitialisePlayer();

		DeallocatePlayersMirrorImage();

		// bjd - here temporarily as a test
		SoundSys_StopAll();

		Destroy_CurrentEnvironment();

		EndNPCs(); /* JH 30/4/97 - unload npc rifs */
		ExitGame();

		#endif

		ResetEaxEnvironment();

		// make sure the volume gets reset for the menus
		SoundSys_ResetFadeLevel();

		Music_Stop();

		// netgame support
		if (AvP.Network != I_No_Network && !Coop_LevelChangeIsDue())
		{
			// The page after a co-op game says why it ended, and the game's end is about to wipe what tells
			CoopMenu_TheGameIsEnding();

			/* we cleanup and reset our game mode here, at the end of the game loop, as other 
			clean-up functions need to know if we've just exited a netgame */
			EndAVPNetGame();
			//EndOfNetworkGameScreen();
		}

		ClearMemoryPool();

#if 0 //bjd - FIXME
		if (LobbiedGame)
		{
			/*
			We have been playing a lobbied game , and have now diconnected.
			Since we can't start a new multiplayer game , exit to avoid confusion
			*/
			break;
		}
#endif
	}
	#if !(PREDATOR_DEMO||MARINE_DEMO||ALIEN_DEMO)
	TimeStampedMessage("After Menus");

	/* Added 28/1/98 by DHM: hook for my code on program shutdown */
	DAVEHOOK_UnInit();

	EmptyUserProfilesList();
	ClearMultiplayerLevelNameArray();

	/*-------------------Patrick 2/6/97-----------------------
	End the sound system
	----------------------------------------------------------*/

	SoundSys_StopAll();
	SoundSys_RemoveAll(); 

	#else
//	QuickSplashScreens();
	#endif

	Tex_Release(AAFontImageNumber);
	Tex_Release(AVPMENUGFX_SLIDERBAR);
	Tex_Release(AVPMENUGFX_SLIDER);

	// Modified 2026-11-09 by Melanikus for the AvP port: a game this machine hosted through a relay comes off the relays' list before the
	// game closes, waiting at most 2 seconds for that (relay_list.h)
	RelayList_BeforeQuitting(2000);

	ExitSystem();

	Config_Save();

	// close dx logfile if open (has to be called after all calls to TimeStampedMessage()
#if debug
	dx_log_close();
#endif

	Music_Deinit();
	ClearMemoryPool();

	// restore stickey keys setting
	SystemParametersInfo(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &startupStickyKeys, 0);

	// 'shutdown' timer
	GameClock_FineTimer(false);

	if (UseMouseCentreing)
	{
		FinishCentreMouseThread();
	}

	CloseDebugConsole();

	return Hudson_LastThingBeforeExit();   // 0 in a normal game
}
