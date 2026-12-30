// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   LevelName has room for any custom level name and the "-n" name from the command line is limited to
//   it; the Debug build's console output is closed properly on every way the game exits; the "-ip" address
//   from the command line is limited to its buffer
// Modified 2026-11-04 for the AvP port:
//   the level's still polygons are built and sent to the graphics card once a level has loaded
//   -keptsnap and -keptsnapfar
//   -shadowshoot
//   with -dev -hudson, a run starts a level with nobody at the keyboard: see hudson.cpp
// Modified 2026-11-05 for the AvP port:
//   -reliefoff and -shadowsoff also say where the LIGHTING and SHADOWS commands start from
//   how the world is drawn comes from the settings file, and those two switches change it for this run only
//   from the command line is limited to its buffer; a plain new that fails now stops the game with a message
// Modified 2026-11-06 for the AvP port:
//   a level called off while it was still loading does not start
//   a network game going on to the next level of a campaign keeps its connection
//   -shadowambient starts with the map's lights that show no corona casting shadows
//   a new level starts with nothing noted about what was on screen
//   -shadownearest chooses lights by distance, as the game used to, to compare with what replaced it
//   -shadowlights goes up to 20 and -shadowbrief up to 12, and -shadownofloatblend tries what a card that can't add to a float picture gets
//   -shadowambient starts with the map's lights that show no corona casting shadows
// Modified 2026-11-07 for the AvP port:
//   the log starts with which build this is: its version and commit, the program file's size and fingerprint, and which Windows
//   it runs on (build_identity.h)
//   F2 marks the moment for a tester, with a line in the log and a picture of the screen (mark_key.h)
//   as a co-op game ends, why it ended is noted before it's wiped, for the page after it
// Modified 2026-11-08 for the AvP port:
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
//   -alienwaysview, with -dev, draws each alien's way over the level, for films (added 2026-11-11)
// Modified 2026-11-08 for the AvP port:
//   -dev -secondcopy: a second copy on the same machine keeps its files in a folder of its own, by a fixed name (save_folder.h)
// Modified 2026-11-09 for the AvP port:
//   -dev -onlinescreens shows every online-play screen at the menus, with made-up games, for pictures (online_screens_page.h)
//   while a player asks to join this host, a line on the screen in play says who, and that Esc gets to the answer; the relay's news on
//   the host, and on both copies the relay and its round trip, kept up at the top right while the game goes through a relay
//   -dev -windowed: a test copy in a window on its own half of the screen, so two copies run side by side (window_slot.h)
//   -dev -findgames: at the first menus, straight to the page of games found, the player's own way (online_screens_page.h)
//   the tag on the top right is off until it's asked for: -dev -statuson starts with it on; -statusoff still means off, and says so
//   the log lines for -dev and for a developer switch asked for without it start "developer tools:", not "shadows:", as the switches
//   aren't all about the shadows, and the comment over them says what -dev turns on now; G is the shoulder lamp, not a shadow key (#122)
//   the log says at the start that NEWDYNAMICCOLLISIONS is on, as every run starts (#180, new_dynamic_collisions.h)
// Modified 2026-12-15 for the AvP port:
//   the game's start and end are Game_Main (game_main.h), the same on every system: WinMain keeps what Windows gives for the window and
//   calls it, and a POSIX build's main() calls it too (avpx/platform/linux/main_posix.cpp). The few lines only Windows has (the sticky keys, the timer's
//   period, the message box, the cursor) are marked _WIN32.

#include "3dc.h"
#include "game_main.h"
#include "alien_ways.h"
#include "window_slot.h"
#include "build_identity.h"
#include "shader_folder.h"   // which shaders folder this exe reads (shader_folder.h)
#include "game_folder.h"     // which folder the game reads from: the game folder above bin (game_folder.h)
#include "mark_key.h"
#include "hudson.h"
#include "hudson_saymarks.h"   // -dev -saymarks: the lane probe watching his own play (2026-11-21)
#include "online_screens_page.h"
#include "texture_relief.h"
#include "view_settings.h"
#include "view_switches.h"
#include "underwater_view.h"   // -renderwaterline (added 2026-12-05 for the AvP port)
#include "avpx_water_edges.h"   // -renderwaterdump: AvPx's water's edges in the log (added 2026-12-05 for the AvP port)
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
#include "ConfigFile.h"
#include "networking.h"
#include "relay_auto.h"
#include "relay_list.h"
#include "view.h"
#include "renderer.h"
#include "mp_config.h"
#include "shader_built_in.h"   // the shaders compiled while the game was built, handed to the renderer before it makes any
#include "logstring.h"
#include "command_line_word.h"
#include "level_switch.h"
#include "savegame.h"
#include "frame_timing.h"
#include "FastFile.h"
#include "new_dynamic_collisions.h"
#include "platform_gl.h"   // -rendergl: an OpenGL context on the window, PlatformGL_Ask (added 2026-12-15 for the AvP port)
#include "fast_random.h"   // -renderfixedtime starts the random numbers from a fixed number (render_seam.h)
#include "echo_sense.h"    // the Alien's third vision mode, the world lit by its sounds (echo_sense.h)
#include "sun_light.h"     // -rendersun: a sun up from the start (sun_light.h)
#include "sky_ring.h"      // -renderskyring=: a planet's ring on the sky, a proof (sky_ring.h)
#include "avpx_rain_roofs.h"   // -dev -renderdoorcount: the doors counted at each level's start
#include "avpx_weather_buildup.h"   // -dev -renderwatermapsum: the map's sum at each level's start
#include "water_taps.h"   // -dev -renderwatersource=, -renderwaterdrain=, -renderwaternorain: a water source and a drain for a developer's run (water_taps.h)
#include "weather_launch_words.h"   // -renderweather=, -renderweatherbuildup=: rain or snow on every module (weather_launch_words.h)
#include "snow_tint.h"     // -rendersnowtint: the snow's layers each in a colour of their own (snow_tint.h)
#include "snow_cover.h"    // -rendersnowcover=stencil | map: how the snow knows where the sky reaches (snow_cover.h)
#include "card_material.h"   // -rendercardmaterial=water | snow: the card build-up's material (card_material.h)
#include "shader_refuse.h"   // -rendershaderrefuse=: shaders the game takes as refused by the card (shader_refuse.h)
#include "height_fog.h"    // -renderfog=height: the height fog over the snow (height_fog.h)
#include "snow_passes.h"   // -rendersnowoff=<names>: the snow's passes left out, one at a time, for a look (snow_passes.h)
#include "avpx_snow_balls.h"   // -rendersnowballs=N: how dense the snow's edge is, balls a metre (avpx_snow_balls.h)
#include "snow_card.h"     // -rendersnowcard: the snow builds up on the card too (snow_card.h)
#include "fluid_minimap.h" // -renderminimapsize=W or =W,H: how much of the screen the little map may take (fluid_minimap.h)
#include "flood_apply.h"   // which of the flood's and the snow's launch words are said, so that a level's own settings leave those fields alone (flood_apply.h)
#include "sun_launch_words.h"   // the sun's launch words, read in one place (sun_launch_words.h)
#include "second_sun.h"         // the star system's other stars' launch words (second_sun.h)
#include "no_aliens_word.h"   // -dev -noaliens: the generators make no alien (no_aliens_word.h)
#include "sky_clock_line.h"    // -dev -renderskyclock: the star system's clock in the log (sky_clock_line.h)
#include "level_sky.h"     // each sun launch word that took, kept on top of a level's own sun (added 2026-12-06 for the AvP port)
#include "sim_checksum.h"  // -simchecksum: the world's sums every N frames, to compare two runs (sim_checksum.h)
#include "platform_time.h"

#if debug
#define MainTextPrint 1
// A count of memory made, for debug builds.
extern int alloc_cnt, deall_cnt;
// A count of items, for debug builds.
extern int ItemCount;
#else
#define MainTextPrint 0
#endif

// Prints a line of debugging text on the screen (io.cpp).
extern int PrintDebuggingText(const char* t, ...);
// The frames a second the game is running at, defined elsewhere.
extern int FrameRate;
// True to load the aliens' models even if the level has none.
extern BOOL ForceLoad_Alien;
// True to load the marines' models even if the level has none.
extern BOOL ForceLoad_Marine;
// True to load the Predators' models even if the level has none.
extern BOOL ForceLoad_Predator;
// True to load the face huggers' models even if the level has none.
extern BOOL ForceLoad_Hugger;
// True to load the Queen's model even if the level has none.
extern BOOL ForceLoad_Queen;
// True to load the civilians' models even if the level has none.
extern BOOL ForceLoad_Civvie;
// True to load the Predator-aliens' models even if the level has none.
extern BOOL ForceLoad_PredAlien;
// True to load the Xenoborgs' models even if the level has none.
extern BOOL ForceLoad_Xenoborg;
// True to load the Praetorians' models even if the level has none.
extern BOOL ForceLoad_Pretorian;
// True to load the sentry guns' models even if the level has none.
extern BOOL ForceLoad_SentryGun;

// Whether the mouse is kept inside the game's window. It is, unless -dontgrabmouse says not.
BOOL UseMouseCentreing = FALSE;
// True when -keeprif asks for the level's main RIF file to be kept.
BOOL KeepMainRifFile = FALSE;

// The name of the level to load. MAX_PATH (260) bytes leaves room for "Custom/" and any custom level's file name.
char LevelName[MAX_PATH] = {"predbit6"};

// Whether the level being played is one -n named, in place of the level the menus chose. Set as each level starts (level_switch.h).
bool PlayingLevelFromSwitch = false;

// Set when the video mode asked for was not available; the menus then say so and clear it (menus.cpp).
int VideoModeNotAvailable = 0;
// Which multiplayer game -qm, -qa or -qp start straight away (1, 2 or 3), or 0 for none.
int QuickStartMultiplayer = 1;

// The handle of the game's window.
extern HWND hWndMain;
// How the game's window is shown, full screen or in a window.
extern int WindowMode;
// Whether the game's debugging commands are on.
extern int DebuggingCommandsActive;
// Closes the game's log file (dxlog.cpp).
extern void dx_log_close();
// Writes a line to the game's log, with how long it has been since the last such line.
extern void TimeStampedMessage(char *stringPtr);
// The renderer's start of a frame's drawing (d3d_render.cpp): it opens the card's scene.
extern void ThisFramesRenderingHasBegun(void);
// The renderer's end of a frame's drawing (d3d_render.cpp): it draws what is left of the frame and ends the card's scene.
extern void ThisFramesRenderingHasFinished(void);
// Finds the level's pictures that show a film, and makes a video screen of each (FmvCutscenes.cpp).
extern void ScanImagesForFMVs();
// Starts the level again (system.cpp).
extern void RestartLevel();
// Would put the room echo back to its default. It does nothing (openal_audio.cpp).
extern void ResetEaxEnvironment(void);
// Lets go of every video screen's texture (FmvCutscenes.cpp).
extern void ReleaseAllFMVTextures();
// Looks after the connection while nothing else does, so that others do not think this machine has gone (pldnet.cpp).
extern void MinimalNetCollectMessages(void);
// Starts the thread that keeps the mouse in the game's window.
extern void InitCentreMouseThread();
// Forgets the keys waiting in the in-game keyboard buffer.
extern void IngameKeyboardInput_ClearBuffer(void);
// Tells the loading bar that the game has loaded (progress_bar.cpp).
extern void Game_Has_Loaded();
// Ends the thread that keeps the mouse in the game's window.
extern void FinishCentreMouseThread();
// Shows the statistics of a level that was completed (hud.cpp).
extern void DoCompletedLevelStatisticsScreen(void);
// Called at the end of a level to tidy the player's state (player.cpp).
extern void DeInitialisePlayer();
// Makes the list of the multiplayer levels' names (mp_config.cpp).
extern void BuildMultiplayerLevelNameArray();
// The address that the command line gave for joining a game, with room for 15 letters and its end marker.
extern char CommandLineIPAddressString[];
// Runs the main menus; true if the game is to go on to a level, false to leave (menus.cpp).
extern int AvP_MainMenus(void);
// Runs the menus that come up in a level.
extern int AvP_InGameMenus(void);
// Whether the menus that come up in a level are up.
extern int InGameMenusAreRunning(void);
// Makes every place of the list of films free (FmvCutscenes.cpp).
extern void InitFmvCutscenes();
// Changes the size of the game's window.
extern void ChangeWindowsSize(uint32_t width, uint32_t height); 
// Finds out which edition of the game is installed, from which of its files are there, and says so in the console.
extern void DetermineGameVersion();

// Which lines of debugging text are shown on the screen.
extern struct DEBUGGINGTEXTOPTIONS ShowDebuggingText;

// False once the game is being closed. The main loops stop when it is.
extern bool bRunning;

// True when the settings file's [Misc] UnlimitedSaves says so.
bool unlimitedSaves = false;

// Whether the game found is one of the demos.
extern bool IsDemoVersion();
// The number of the picture that holds the smooth font (d3d_hud.cpp).
extern texID_t AAFontImageNumber;

// In a debug build, in a window and not in a Hudson run, stops in the debugger as the game ends. Otherwise it does nothing.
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

// Reads the player's key settings (user_io.cpp).
extern void LoadKeyConfiguration();
// Makes the game's window and the system it needs, as shown by the instance and show flag it is given.
extern bool InitialiseWindowsSystem(HINSTANCE hInstance, int nCmdShow, int WinInitMode);

// What Windows hands WinMain for the window's start: the program's instance and how its window is first shown. WinMain keeps them here for
// InitialiseWindowsSystem. A POSIX build has neither, so they stay 0 there, and its window layer reads neither.
static HINSTANCE gameInstance = 0;
// How the game's window is first shown, as Windows gave it to WinMain. 0 on a build that has none.
static int gameShowWindow = 0;

#ifdef _WIN32
// so we can disable/enable stickey keys
STICKYKEYS startupStickyKeys = {sizeof(STICKYKEYS), 0};
// The sticky keys settings with the sticky keys' hotkeys switched off, put in place while the game runs and restored when it ends.
STICKYKEYS skOff;
#endif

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

#ifdef _WIN32
// Windows' entry point: keeps what Windows gives for the window's start, then runs the game with the command line Windows gives, which is
// everything after the program's own name, as one line
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPTSTR lpCmdLine, int nCmdShow)
{
	gameInstance = hInstance;
	gameShowWindow = nCmdShow;

	return Game_Main(lpCmdLine);
}
#endif

// The game, from its start to its end (game_main.h). Until 2026-12-15 this was WinMain's own body; it moved here unchanged, so that every
// system starts the game the same way, but for the few lines only Windows has, which are marked _WIN32.
int Game_Main(char *lpCmdLine)
{
	StopGameIfNewFails();
	// FIRST, before anything is read: the folder the game reads from (game_folder.h; 2026-11-30: the game can sit in a bin folder, and finds the game folder from there).
	// Started from the game's bin folder, it switches to the game folder above it, from the exe's own path alone. The log, opened below, says which
	GameFolder_UseTheExesOwn();

	// before anything that uses the save folder, which the log does: a run keeps its files somewhere else
	Hudson_ReadCommandLine(lpCmdLine);
	HudsonSayMarks_ReadCommandLine(lpCmdLine);   // SAY marks: nothing unless -dev -saymarks (hudson_saymarks.h)

	// -dev -secondcopy: a second copy of the game on this machine, for trying two players on one PC, keeps its files in a folder of its own,
	// by a fixed name, so the two don't share a log. It's decided first of all, because the log, opened just below, is in that folder. Only
	// whether the two words are there is read from the command line: no part of it becomes part of a path.
	bool const secondCopyAsked = CommandLineHasWord(lpCmdLine, "-secondcopy");
	bool const secondCopy = secondCopyAsked && CommandLineHasWord(lpCmdLine, "-dev") && SaveFolder_UseTheSecondCopy();

	SetWindowTitle();
	ClearLog();
	LogString(GetWindowTitle());
	LogString(BuildIdentity_Lines());
	LogString(GameFolder_LogWords());   // which folder the game reads from, and why (game_folder.h)
	LogString(ShaderFolder_Words());   // which shaders folder, after the switch to the game folder (shader_folder.h)

	// #180: how walls are met in this run. It always starts on, and only the console's NEWDYNAMICCOLLISIONS changes it, which logs again.
	LogString(NewDynamicCollisions_Words(NewDynamicCollisionsOn));

	if (secondCopy)
	{
		LogString("this is the second copy: its settings, log and saved games are in My Games/Aliens versus Predator (second copy) (-dev -secondcopy)");
	}
	else if (secondCopyAsked && !CommandLineHasWord(lpCmdLine, "-dev"))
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

#ifdef _WIN32
	skOff = startupStickyKeys;

	// a run isn't anyone playing, so it has no business changing how the keyboard works for whoever's machine this is
	if ((skOff.dwFlags & SKF_STICKYKEYSON) == 0 && !HudsonRunIsOn)
	{
		// Disable the hotkey and the confirmation
		skOff.dwFlags &= ~SKF_HOTKEYACTIVE;
		skOff.dwFlags &= ~SKF_CONFIRMHOTKEY;

		SystemParametersInfo(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &skOff, 0);
	}
#endif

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
		DevMode = CommandLineHasWord(command_line, "-dev") ? 1 : 0;
		if (DevMode)
		{
			LogString("developer tools: on (-dev)");
		}

		// Modified 2026-11-09 for the AvP port: -dev -relayhost and -dev -relayjoin, hosting or joining through the relay on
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

		// Modified 2026-11-08 for the AvP port: the alien's mover on the grid's way (#149, alien_ways.h). It picks one goal for an
		// alien whatever its state, and heads it straight there when there's no way. Its own switch, so one exe films the grid with and
		// without it. (Modified 2026-11-11: the grid is always on since the flip, so it needs only -dev.)
		if (devSwitch("-alienwaysmover"))
		{
			AlienWaysMoverSwitchedOn = 1;
			LogString("alien ways: the mover picks where each alien heads, the same whatever its state, and heads it straight there with no way (-alienwaysmover)");
		}

		// Added 2026-11-11 for the AvP port (#109): the developer's view of the aliens' ways,
		// coloured lines through the level (alien_ways_view.h), drawn only when asked for, so it stays a filming tool now the ways are on for
		// every player. It needs nothing else: it draws only the guide's ways, and with FLOORISLAVA OFF there are none. (Whether this
		// level has the ways can't be asked here, as it's only known once a level starts: modified 2026-11-11, the flip.)
		if (devSwitch("-alienwaysview"))
		{
			AlienWaysViewSwitchedOn = 1;
			LogString("alien ways: each alien's way is drawn over the level (-alienwaysview)");
		}

		// Added 2026-12-28 for the AvP port: -dev -noaliens, the level's generators make no alien (no_aliens_word.h says what stays and where it is let go).
		if (devSwitch("-noaliens"))
		{
			NoAliens::Ask(true);
			LogString(NoAliens::WordLine());
		}

		// Added 2026-12-28 for the AvP port: -dev -renderskyclock, the star system's clock goes to the log every 10 s, at every put-on and unload and right after a saved game is loaded (sky_clock_line.h)
		if (devSwitch("-renderskyclock"))
		{
			SkyClockLine::Ask(true);
			LogString("sky clock: the star system's clock goes to the log every 10 s, at every put-on and unload of a system and right after a saved game is loaded (-renderskyclock)");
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
		extern bool RenderSeam_SkipDrawing;
		if (devSwitch("-renderskipdrawing"))
		{
			RenderSeam_SkipDrawing = true;
			LogString("render seam: the frames aren't drawn; only the local player's part of the view runs (-renderskipdrawing)");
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
		if (devSwitch("-renderfixedtime"))
		{
			// The random numbers were started from the clock before the switches were read (SetFastRandom above): from a fixed number now
			RenderSeam_FixedTime = true;
			FastRandom_StartFrom(1);
			LogString("render seam: every frame counts as 16 ms, and the random numbers start from 1 (-renderfixedtime)");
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
		// -simlist=F, with -simchecksum: the world listed thing by thing at frame F, to name what two runs disagree on (sim_checksum.h)
		if (char const *const listSwitch = devNumber("-simlist="))
		{
			char *afterNumber = 0;
			long const asked = strtol(listSwitch + strlen("-simlist="), &afterNumber, 10);
			if (asked >= 1 && asked <= 1000000 && afterNumber && (*afterNumber == 0 || *afterNumber == ' '))
			{
				SimChecksum_ListAt = (int)asked;
				LogString(std::string("sim checksum: -simlist=") + std::to_string(asked));
			}
			else
			{
				LogString("sim checksum: -simlist= takes a number from 1 to 1000000, so it's left off");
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
		// OpenGL on the game's own window in place of the Direct3D 9 device (platform_gl.h): the run is a run with no screen as far as Direct3D goes,
		// and the window shows what OpenGL gives it. Added 2026-12-15 for the AvP port.
		if (devSwitch("-rendergl"))
		{
#ifdef USE_D3D9
			// the Direct3D 9 program carries no OpenGL (platform_gl_win32.cpp says why): OpenGL is the other program, AvPxGL.exe, and this run goes on drawing with Direct3D
			LogString("OpenGL: -rendergl is ignored: this is the Direct3D 9 program and carries no OpenGL; AvPxGL.exe is the one that draws with it");
#else
			PlatformGL_Ask();
			Headless = true;
			LogString("OpenGL: the game's window gets an OpenGL context in place of the Direct3D device (-rendergl)");
#endif
		}
		if (devSwitch("-renderdropcheck"))
		{
			RenderSeam_DropCheck = true;
			LogString("render seam: the seam leaves out every other polygon, so the compare must find a difference (-renderdropcheck)");
		}
		// AvPx's water as its triangles' lines from the start, for a run's pictures (added 2026-12-05 for the AvP port); the console's WATERWIRE switches it
		if (devSwitch("-renderwaterwire"))
		{
			WaterWire_Set(true);
			LogString("AvPx water: drawn as its triangles' lines from the start (-renderwaterwire; the console's WATERWIRE switches it)");
		}
		// AvPx's water with wind from the start, toward 90 degrees at strength 50, for a run's pictures (added 2026-12-05 for the AvP port); the
		// console's WATERWIND changes it (WaterWind_Set logs it)
		if (devSwitch("-renderwaterwind"))
		{
			WaterWind_Set(90, 50, 0);
		}
		// with no wind from the start, stock's two waves, for a control (added 2026-12-05 for the AvP port: the wind is on unless asked off)
		if (devSwitch("-renderwaterwindoff"))
		{
			WaterWind_Set(90, 0, 0);
		}
		// THE STAR SYSTEM'S OTHER STARS' LAUNCH WORDS, -rendersecondsunoff, -rendersecondsunshadowsoff and -rendersecondsunboost=, for a test
		// run's controls: read in avpx/game/weather-water/second_sun.h, which says what each one does, and put up here (added 2026-12-08 for the AvP port)
		{
			SecondSun::Words const words = SecondSun::Read(devNumber);

			SunLight_SetOtherStars(words.light, words.shadows, words.boost);

			for (const std::string &line : words.lines)
			{
				LogString(line);
			}
		}
		// THE SUN'S LAUNCH WORDS, -rendersun, -rendersuntime=, -rendersunat=, -rendersuncolour= and -rendersunshare=, for a run's pictures:
		// read in one place, avpx/game/weather-water/sun_launch_words.h, which says what each one does, and put up here (moved there 2026-12-07 for the AvP
		// port, so a test can try them together)
		{
			SunLaunchWords::Answer const words = SunLaunchWords::Read(SunLight_Now(), devNumber);

			if (words.sunChanged)
			{
				SunLight_Set(words.sun);
			}
			if (words.skyLeftAsked)
			{
				SunLight_SetSkyLeft(words.skyLeft);
			}
			for (const std::string &word : words.took)
			{
				LevelSky_LaunchWordTook(word.c_str());   // the level's own choice under it is left unused (level_sky.h)
			}
			for (const std::string &line : words.lines)
			{
				LogString(line);
			}
		}
		// THE WEATHER'S LAUNCH WORDS, -renderweather=rain|snow and -renderweatherbuildup=<1 to 3600>: weather on every module of the level, and how fast it builds
		// up (added 2026-12-22 for the AvP port, the rain and snow proof of concept). Read in weather_launch_words.h; the answer is kept in AvPxWeather_Ask()
		{
			WeatherLaunchWords::Answer const words = WeatherLaunchWords::Read(devNumber);

			AvPxWeather_AskToSet() = words.ask;

			for (const std::string &line : words.lines)
			{
				LogString(line);
			}
		}
		// THE SNOW'S DEVELOPER TINT from the start, -dev -rendersnowtint: every layer of the snow in a flat colour of its own (snow_tint.h), so a run's
		// pictures say which layer draws what, near and far (added 2026-12-22 for the AvP port, the rain and snow proof of concept)
		if (devSwitch("-rendersnowtint"))
		{
			AvPxSnowTint_On() = true;
			LogString("snow tint: on from the start (-rendersnowtint): the ground's snow blue (on a steep floor orange, in a footprint yellow), the cornices red, "
				"the side snow green, the flood cyan");
		}
		// THE SNOW'S ALPHA TEST, -dev -rendersnowalphatest (snow_tint.h): the level flat red, every snow pass flat blue with its own alpha, nothing after
		// the snow, so a picture shows where the snow is see-through (magenta). Off when not said (added 2026-12-22 for the AvP port)
		// (-rendersnowalphatest=N: for the first N seconds of play only, 1 to 3600, then the normal view in the same run; any other N leaves it off and says so)
		if (char const *const testSeconds = devNumber("-rendersnowalphatest="))
		{
			long seconds = 0;

			if (CommandLineWholeNumber(testSeconds + strlen("-rendersnowalphatest="), &seconds) && seconds >= 1 && seconds <= 3600)
			{
				AvPxSnowAlphaTest_On() = true;
				AvPxSnowAlphaTest_Seconds() = seconds;
				LogString("snow alpha test: on for the first " + std::to_string(seconds) + " s of play (-rendersnowalphatest=" + std::to_string(seconds) + "), then the normal view");
			}
			else
			{
				LogString("snow alpha test: -rendersnowalphatest= takes a whole number of seconds from 1 to 3600, so it stays off");
			}
		}
		else if (devSwitch("-rendersnowalphatest"))
		{
			AvPxSnowAlphaTest_On() = true;
			LogString("snow alpha test: on from the start (-rendersnowalphatest)");
		}
		// THE CUT'S GRID FOR A TEST, -dev -rendersnowcutsize=<mm> (snow_cover.h): the pieces the snow's ground is cut into, 250 mm when not said; 62 to 500 is taken, any other number is refused and the
		// default stays. Meant for a test that looks at whether the bands are the grid (a finer grid shrinks them). The mesh's caps scale with it under a hard ceiling (added 2026-12-22 for the AvP port)
		if (char const *const gridSwitch = devNumber("-rendersnowcutsize="))
		{
			long millimetres = 0;

			if (CommandLineWholeNumber(gridSwitch + strlen("-rendersnowcutsize="), &millimetres) && AvPxSnowCutSize_Set(millimetres))
			{
				LogString("snow cut grid: " + std::to_string(millimetres) + " mm (-rendersnowcutsize=" + std::to_string(millimetres) + "), the mesh's caps scaled to match under a hard ceiling");
			}
			else
			{
				LogString("snow cut grid: -rendersnowcutsize= takes a whole number of millimetres from 62 to 500, so it stays 250");
			}
		}
		// THE SNOW'S PROBE, -dev -rendersnowprobe=x,z (world mm; snow_tint.h): the log lists the cut's snow outline within 6 m of there once (added
		// 2026-12-22 for the AvP port)
		if (char const *const probeSwitch = devNumber("-rendersnowprobe="))
		{
			float x = 0.0f, z = 0.0f;

			if (AvPxSnowProbe_Read(probeSwitch + strlen("-rendersnowprobe="), &x, &z))
			{
				AvPxSnowProbe().set = true;
				AvPxSnowProbe().x = x;
				AvPxSnowProbe().z = z;
				LogString("snow probe: at " + std::to_string((int)x) + " " + std::to_string((int)z) + " (-rendersnowprobe=)");
			}
			else
			{
				LogString("snow probe: -rendersnowprobe= takes x,z in whole mm (each up to 8 digits, maybe with a '-'), so it is off");
			}
		}
		// HOW DENSE THE SNOW'S EDGE IS, -dev -rendersnowballs=N: balls a metre along an edge, big and small in turn (avpx_snow_balls.h), a whole number from
		// kAvPxSnowBallsLeastPerMetre to kAvPxSnowBallsMostPerMetre; anything else keeps the first number and says so (added 2026-12-22 for the AvP port)
		if (char const *const ballsSwitch = devNumber("-rendersnowballs="))
		{
			char *afterNumber = 0;
			long const asked = strtol(ballsSwitch + strlen("-rendersnowballs="), &afterNumber, 10);
			bool const whole = afterNumber && afterNumber != ballsSwitch + strlen("-rendersnowballs=") && (*afterNumber == '\0' || *afterNumber == ' ' || *afterNumber == '\t');

			if (whole && asked == 0)
			{
				// 0: no balls drawn (avpx_snow_balls.h AvPxSnowBallsDrawn); the list is still made, as dense as without the knob, so nothing else changes
				AvPxSnowBallsDrawn() = false;
				FloodApply::SayWord(FloodSettings::kBalls);   // the word was taken: a level's own setting leaves this field alone (flood_apply.h)
				LogString("snow balls: none drawn (-rendersnowballs=0): the snow's edge without its balls; the console's SNOWBALLS draws them again");
			}
			else if (whole && asked >= kAvPxSnowBallsLeastPerMetre && asked <= kAvPxSnowBallsMostPerMetre)
			{
				AvPxSnowBallsPerMetre() = (int)asked;
				FloodApply::SayWord(FloodSettings::kBalls);   // the word was taken: a level's own setting leaves this field alone (flood_apply.h)
				LogString("snow balls: " + std::to_string(asked) + " a metre along the snow's edge (-rendersnowballs)");
			}
			else
			{
				LogString("snow balls: -rendersnowballs= takes 0 (none drawn) or a whole number from " + std::to_string(kAvPxSnowBallsLeastPerMetre) + " to "
					+ std::to_string(kAvPxSnowBallsMostPerMetre) + ", so it stays " + std::to_string(AvPxSnowBallsPerMetre()) + " a metre (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// HOW THE SNOW KNOWS WHERE THE SKY REACHES from the start, -dev -rendersnowcover=map | cut | stencil (snow_cover.h; the cut when not said, with the card, as the cut's word has
		// always had it: the map and the stencil are the words that put the cut and the card off, to compare). Only those words, whole; anything else leaves the cut and says so
		// (added 2026-12-22 for the AvP port, the rain and snow proof of concept; the cut made the default 2026-12-27)
		if (char const *const coverSwitch = devNumber("-rendersnowcover="))
		{
			char const *const value = coverSwitch + strlen("-rendersnowcover=");
			size_t length = 0;

			while (value[length] != '\0' && value[length] != ' ' && value[length] != '\t' && length < 16)
			{
				length++;
			}

			if (length == 7 && strncmp(value, "stencil", 7) == 0)
			{
				AvPxSnowCover_Stencil() = true;
				AvPxSnowCover_Cut() = false;
				AvPxSnowCard_On() = false;   // (-rendersnowcard, read below, puts it back)
				LogString("snow cover: the stencil (-rendersnowcover=stencil): the level's polygons, pushed down as shadow volumes, say where the sky reaches; the cut and the card are off");
			}
			else if (length == 3 && strncmp(value, "cut", 3) == 0)
			{
				AvPxSnowCover_Cut() = true;
				// (the game's own since 2026-12-27: the word says it again, and puts back what an earlier word of the same line took off)
				AvPxSnowCover_Cut() = true;
				LogString("snow cover: the cut (-rendersnowcover=cut): each floor less the straight-down shadow of the polygons above it is where the snow lies");
				// and the snow builds up on the card (snow_card.h), whose own pictures the cut's ground reads (flood_snow_draw.cpp): nothing is read back
				AvPxSnowCard_On() = true;
				LogString("snow card: on with the cut: the cut's ground reads the snow's depth and its prints from the card");
			}
			else if (length == 3 && strncmp(value, "map", 3) == 0)
			{
				AvPxSnowCover_Cut() = false;
				AvPxSnowCard_On() = false;   // (-rendersnowcard, read below, puts it back)
				LogString("snow cover: the map (-rendersnowcover=map): the open-to-the-sky maps say where the sky reaches; the cut and the card are off");
			}
			else
			{
				LogString("snow cover: -rendersnowcover= takes map, cut or stencil, so it stays the cut");
			}
		}
		// THE SNOW AT A WALL'S FOOT with the cut, -dev -rendersnowwallfoot=keep | end (snow_cover.h; keep when not said). Only those words, whole; anything
		// else leaves keep and says so (added 2026-12-22 for the AvP port, a choice to be made by look)
		if (char const *const wallSwitch = devNumber("-rendersnowwallfoot="))
		{
			char const *const value = wallSwitch + strlen("-rendersnowwallfoot=");
			size_t length = 0;

			while (value[length] != '\0' && value[length] != ' ' && value[length] != '\t' && length < 16)
			{
				length++;
			}

			if (length == 3 && strncmp(value, "end", 3) == 0)
			{
				AvPxSnowWallFoot_Keep() = false;
				FloodApply::SayWord(FloodSettings::kWallFoot);   // the word was taken: a level's own setting leaves this field alone (flood_apply.h)
				LogString("snow at a wall's foot: end (-rendersnowwallfoot=end): the snow comes down to its floor at every end of it, a wall's foot too");
			}
			else if (length == 4 && strncmp(value, "keep", 4) == 0)
			{
				FloodApply::SayWord(FloodSettings::kWallFoot);   // the word was taken: a level's own setting leaves this field alone (flood_apply.h)
				LogString("snow at a wall's foot: keep (-rendersnowwallfoot=keep): against a wall tall enough to hide it, the snow keeps its height");
			}
			else
			{
				LogString("snow at a wall's foot: -rendersnowwallfoot= takes keep or end, so it stays keep (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// THE SIDE SNOW'S WALL PATTERN, -dev -rendersnowwallpattern=world | old (snow_cover.h, where the default and the words asked are; J flips it live). Only those
		// words, whole; anything else leaves the default and says so
		if (char const *const patternSwitch = devNumber("-rendersnowwallpattern="))
		{
			char const *const value = patternSwitch + strlen("-rendersnowwallpattern=");
			size_t length = 0;

			while (value[length] != '\0' && value[length] != ' ' && value[length] != '\t' && length < 16)
			{
				length++;
			}

			if (length == 5 && strncmp(value, "world", 5) == 0)
			{
				AvPxSnowWallPattern_World() = true;
				FloodApply::SayWord(FloodSettings::kWallPattern);   // the word was taken: a level's own setting leaves this field alone (flood_apply.h)
				LogString("side snow wall pattern: world (-rendersnowwallpattern=world): the coat's patches from the world's noise, carried on across every seam");
			}
			else if (length == 3 && strncmp(value, "old", 3) == 0)
			{
				AvPxSnowWallPattern_World() = false;
				FloodApply::SayWord(FloodSettings::kWallPattern);   // the word was taken: a level's own setting leaves this field alone (flood_apply.h)
				LogString("side snow wall pattern: old (-rendersnowwallpattern=old): the coat's patches from the noise over each face's own coordinates");
			}
			else
			{
				LogString(std::string("side snow wall pattern: -rendersnowwallpattern= takes world or old, so it stays ") + (kAvPxSnowWallPatternWorldByDefault ? "world" : "old") + " (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// THE DEVELOPER'S REFUSED SHADERS, -dev -rendershaderrefuse=<file>[,<file>...] (shader_refuse.h): the game takes those shaders as refused by the card, so a run shows
		// the level drawn without what they make, as on a card too small for them. The list is the person's own text and is read as input: plain file names only, 16 at most,
		// each 64 letters at most; anything else refuses the whole word and nothing is refused (added 2026-12-23 for the AvP port)
		if (char const *const refuseSwitch = devNumber("-rendershaderrefuse="))
		{
			ShaderRefuseList refused;
			int const why = ShaderRefuse_Read(refuseSwitch + strlen("-rendershaderrefuse="), &refused);

			if (why == kShaderRefuseOk)
			{
				ShaderRefuse_Asked() = refused;
				std::string names;

				for (int i = 0; i < refused.count; i++)
				{
					names += (i ? ", " : "");
					names += refused.names[i];
				}

				LogString("shader refuse: the card is made to refuse " + std::to_string(refused.count) + " shader" + (refused.count == 1 ? "" : "s") + " (-rendershaderrefuse=): " + names);
			}
			else
			{
				LogString(std::string("shader refuse: -rendershaderrefuse= takes plain file names (letters, digits, _ and .) with a ',' between two, at most 16, each at most 64 letters; ") +
					ShaderRefuse_WhyText(why) + ", so no shader is refused");
			}
		}
		// WATER SOURCES AND DRAINS FOR A DEVELOPER'S RUN, -dev -renderwatersource=x,y,z,litres[,radius] and -dev -renderwaterdrain=x,y,z,litres[,radius] (several of
		// one kind with a ';' between two), and -dev -renderwaternorain: no rain feeds the water, only the sources (water_taps.h says what each does; added
		// 2026-12-27 for the AvP port, the flood's proof of a source and a drain). Every number is checked there; a value that cannot be read is left out, and said
		{
			std::vector<std::string> lines;

			AvPxWaterTaps::Asked().clear();

			if (char const *const sourceSwitch = devNumber("-renderwatersource="))
			{
				AvPxWaterTaps::ReadWord(sourceSwitch + strlen("-renderwatersource="), AvPxWaterTaps::kSource, &AvPxWaterTaps::Asked(), &lines);
			}

			if (char const *const drainSwitch = devNumber("-renderwaterdrain="))
			{
				AvPxWaterTaps::ReadWord(drainSwitch + strlen("-renderwaterdrain="), AvPxWaterTaps::kDrain, &AvPxWaterTaps::Asked(), &lines);
			}

			AvPxWaterTaps::NoRain() = devSwitch("-renderwaternorain");
			AvPxRainDoors_ListAsked() = devSwitch("-renderdoorlist");   // and every polygon of the count listed (avpx_rain_roofs.h)
			AvPxRainDoors_CountAsked() = devSwitch("-renderdoorcount") || AvPxRainDoors_ListAsked();   // the doors counted at each level's start (avpx_rain_roofs.h)
			AvPxBuildUp_MapSumAsked() = devSwitch("-renderwatermapsum");   // the map's sum at each level's start (avpx_weather_buildup.h)

			if (AvPxWaterTaps::NoRain())
			{
				lines.push_back("water taps: no rain feeds the water on the card (-renderwaternorain): only the sources bring it; the rain is still drawn falling");
			}

			for (const std::string &line : lines)
			{
				LogString(line);
			}
		}
		// THE CARD BUILD-UP'S MATERIAL, -dev -rendercardmaterial=water | snow (card_material.h; snow when not said). Only those words, whole; anything else leaves snow and says so
		// (added 2026-12-23 for the AvP port: the water version of the snow's system)
		if (char const *const materialSwitch = devNumber("-rendercardmaterial="))
		{
			char const *const value = materialSwitch + strlen("-rendercardmaterial=");
			size_t length = 0;

			while (value[length] != '\0' && value[length] != ' ' && value[length] != '\t' && length < 16)
			{
				length++;
			}

			if (length == 5 && strncmp(value, "water", 5) == 0)
			{
				AvPxCardMaterial_Asked() = kAvPxCardMaterialWater;
				FloodApply::SayWord(FloodApply::kMaterialWord);   // the word was taken: a level's own setting leaves this field alone (flood_apply.h)
				LogString("card material: water asked (-rendercardmaterial=water): the card's field is water when the weather is rain and the card and the cut are on");
			}
			else if (length == 4 && strncmp(value, "snow", 4) == 0)
			{
				FloodApply::SayWord(FloodApply::kMaterialWord);   // the word was taken: a level's own setting leaves this field alone (flood_apply.h)
				LogString("card material: snow (-rendercardmaterial=snow), as before");
			}
			else
			{
				LogString("card material: -rendercardmaterial= takes water or snow, so it stays snow (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// THE WATER'S FLOW VIEW, -dev -rendercardview=flow (card_material.h; the normal view when not said). Only that word, whole; anything else leaves the normal view and says so
		// (added 2026-12-23 for the AvP port)
		if (char const *const viewSwitch = devNumber("-rendercardview="))
		{
			char const *const value = viewSwitch + strlen("-rendercardview=");
			size_t length = 0;

			while (value[length] != '\0' && value[length] != ' ' && value[length] != '\t' && length < 16)
			{
				length++;
			}

			if (length == 5 && strncmp(value, "speed", 5) == 0)
			{
				AvPxCardView_Mode() = kAvPxCardViewSpeed;
				LogString("card view: speed (-rendercardview=speed): in the colour view the water's blue carries its SPEED, not its depth");
			}
			else if (length == 4 && strncmp(value, "flow", 4) == 0)
			{
				AvPxCardView_Mode() = kAvPxCardViewFlow;
				LogString("card view: flow (-rendercardview=flow): with water the ground draws the water's own texture flowing at the field's speed, with no light, gloss, ripples or foam");
			}
			else if (length == 6 && strncmp(value, "motion", 6) == 0)
			{
				AvPxCardView_Mode() = kAvPxCardViewMotion;
				LogString("card view: motion (-rendercardview=motion): in the colour view the water is flat, its hue the way it runs and its brightness its speed; still water grey");
			}
			else if (length == 8 && strncmp(value, "chevrons", 8) == 0)
			{
				AvPxCardView_Mode() = kAvPxCardViewChevrons;
				LogString("card view: chevrons (-rendercardview=chevrons): the motion view, and in each cell of the map whose water runs a chevron pointing the way it runs, larger the faster");
			}
			else if (length == 9 && strncmp(value, "onpicture", 9) == 0)
			{
				AvPxCardView_Mode() = kAvPxCardViewOnPicture;
				LogString("card view: onpicture (-rendercardview=onpicture): the normal picture, with the water's motion colours and chevrons laid over the water alone");
			}
			else
			{
				LogString("card view: -rendercardview= takes flow, speed, motion, chevrons or onpicture, so it stays the normal view");
			}
		}
		// THE OLDER TWO GROUNDS, FOR A COMPARISON, -dev -rendercardtwogrounds (card_material.h): a water level's water on two sheets, each drawn as a mesh of its own,
		// in place of the level's own floors and the one water surface
		if (devSwitch("-rendercardtwogrounds"))
		{
			AvPxCardTwoGrounds_Asked() = true;
			LogString("card material: the older two grounds (-rendercardtwogrounds): a water level's water lies on two sheets, the ground under the sky and the one under a cover, each drawn as a mesh of its own, kept to be compared with the floors");
		}
		// THE FIELD FROM THE GEOMETRY, COUNTED, -dev -rendercardfield (card_material.h): a water level's places, the ways between them and what water can reach,
		// made at its load and said in the log; nothing reads them yet
		if (devSwitch("-rendercardfield"))
		{
			AvPxCardField_Asked() = true;
			LogString("card material: the field from the geometry is counted (-rendercardfield): a water level's places, the ways between them and what water can reach are made at its load and said in the log; nothing reads them yet");
		}
		// -rendercardfloors, the floors' word before they were the way, changes nothing: a run that still gives it is not refused, and the log says the word is gone
		if (CommandLineFindSwitch(command_line, "-rendercardfloors"))
		{
			LogString("card material: -rendercardfloors is gone: a water level's water always lies on the level's own floors, drawn by the one water surface (-dev -rendercardtwogrounds asks for the older two grounds)");
		}
		// ONE SHEET'S WATER ALONE, FOR A TEST, -dev -rendercardsheet=N (card_material.h: a single figure, 0 to 7; anything else leaves every sheet drawn, and says so)
		if (char const *const sheetSwitch = devNumber("-rendercardsheet="))
		{
			int sheet = -1;

			if (AvPxCardView_ReadSheet(sheetSwitch + strlen("-rendercardsheet="), &sheet))
			{
				AvPxCardView_OnlySheet() = sheet;
				LogString("card view: only the water of sheet " + std::to_string(sheet) + " is drawn (-rendercardsheet=" + std::to_string(sheet) + "; 0 the ground under the sky's, 1 the ground under a cover's); the card steps every sheet");
			}
			else
			{
				LogString("card view: -rendercardsheet= takes one figure from 0 to 7, so every sheet is drawn");
			}
		}
		// THE WAVES COUNTED EVERY N FRAMES, FOR A TEST, -dev -rendercardwavescount=N (card_material.h: 10 to 300 frames; anything else leaves it unasked, and says so)
		if (char const *const wavesSwitch = devNumber("-rendercardwavescount="))
		{
			int frames = 0;

			if (AvPxCardMaterial_ReadWavesCount(wavesSwitch + strlen("-rendercardwavescount="), &frames))
			{
				AvPxCardMaterial_WavesCountAsked() = frames;
				LogString("card material: the waves bodies make are read back and counted every " + std::to_string(frames) + " frames (-rendercardwavescount=), a developer's measure");
			}
			else
			{
				LogString("card material: -rendercardwavescount= takes a whole number of frames from 10 to 300, so the waves are counted only with the probe's tell");
			}
		}

		// THE CARD'S TALLEST PICTURE HELD LOWER, FOR A TEST, -dev -rendercardmostrows=N (card_material.h: 1024, 2048 or 4096; anything else leaves the card's own, and says so)
		if (char const *const rowsSwitch = devNumber("-rendercardmostrows="))
		{
			int rows = 0;

			if (AvPxCardMaterial_ReadMostRows(rowsSwitch + strlen("-rendercardmostrows="), &rows))
			{
				AvPxCardMaterial_MostRowsAsked() = rows;
				LogString("card material: the water's card takes " + std::to_string(rows) + " rows as the most a picture may have (-rendercardmostrows=), when the device's own is more, as an older card would");
			}
			else
			{
				LogString("card material: -rendercardmostrows= takes 1024, 2048 or 4096, so the card's pictures are held to the device's own most");
			}
		}

		// THE WATER'S CARD STEPS FOR EACH SIXTIETH OF A SECOND, -dev -rendercardsteps=N (card_material.h; 1, 2, 4, 8 or 16, the table's one step of 1/60 s when not said or not such a number; the log says which)
		if (char const *const stepsSwitch = devNumber("-rendercardsteps="))
		{
			int steps = 0;

			if (AvPxCardMaterial_ReadSteps(stepsSwitch + strlen("-rendercardsteps="), &steps))
			{
				AvPxCardMaterial_StepsAsked() = steps;
				LogString("card material: the water's card takes " + std::to_string(steps) + " steps for each sixtieth of a second (-rendercardsteps=), steps of 1/" + std::to_string(60 * steps) +
				          " s and at most " + std::to_string(16 * steps < kAvPxCardMostStepsAFrame ? 16 * steps : kAvPxCardMostStepsAFrame) + " a frame, not the table's");
			}
			else
			{
				LogString("card material: -rendercardsteps= takes 1, 2, 4, 8 or 16, so the water's step stays the table's");
			}
		}
		// THE WATER'S CLOCK, -dev -rendercardclock=N (card_material.h; 1, 2, 4 or 8 times as fast as real time, real time when not said or not such a number; the log says which)
		if (char const *const clockSwitch = devNumber("-rendercardclock="))
		{
			int clock = 0;

			if (AvPxCardMaterial_ReadClock(clockSwitch + strlen("-rendercardclock="), &clock))
			{
				AvPxCardMaterial_ClockAsked() = clock;
				LogString("card material: the water's clock runs " + std::to_string(clock) + " times as fast as real time (-rendercardclock=): " + std::to_string(clock) +
				          " of the same steps for each step's length, so the water, its rain and its sources all go that much faster");
			}
			else
			{
				LogString("card material: -rendercardclock= takes 1, 2, 4 or 8, so the water keeps real time");
			}
		}
		// HOW MUCH OF ITS FLOOR THE SHALLOWEST WATER HIDES, -dev -rendercardclear=N (card_material.h; whole percent, 1 to 90, the table's 5 when not said or not such a number; the log says which)
		if (char const *const clearSwitch = devNumber("-rendercardclear="))
		{
			double clear = 0.0;

			if (AvPxCardMaterial_ReadClear(clearSwitch + strlen("-rendercardclear="), &clear))
			{
				AvPxCardMaterial_ClearAsked() = clear;
				LogString("card material: the shallowest water hides " + std::to_string((int)clear) + "% of its floor (-rendercardclear=), not the table's");
			}
			else
			{
				LogString("card material: -rendercardclear= takes a whole percent from " + std::to_string(kAvPxCardLeastClear) + " to " + std::to_string(kAvPxCardMostClear) + ", so the shallowest water's cover stays the table's (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// HOW MUCH THE FLOOR SHAKES THROUGH MOVING WATER, -dev -rendercardshake=N (card_material.h; whole pixels, 0 to 200, the table's 40 when not said or not such a number; the log says which)
		if (char const *const shakeSwitch = devNumber("-rendercardshake="))
		{
			double shake = 0.0;

			if (AvPxCardMaterial_ReadShake(shakeSwitch + strlen("-rendercardshake="), &shake))
			{
				AvPxCardMaterial_ShakeAsked() = shake;
				LogString("card material: the floor seen through moving water shakes by " + std::to_string((int)shake) + " pixels at a metre (-rendercardshake=), not the table's");
			}
			else
			{
				LogString("card material: -rendercardshake= takes a whole number of pixels from 0 to " + std::to_string(kAvPxCardMostShake) + ", so the shake stays the table's (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// THE RAIN DRAWN AS ANOTHER RAIN, -dev -renderrainlook=N (card_material.h; whole mm an hour, 50 to 180000; when not said or not such a number the rain follows what the card fills with; the log says which)
		if (char const *const rainLookSwitch = devNumber("-renderrainlook="))
		{
			double rainLook = 0.0;

			if (AvPxRain_ReadLook(rainLookSwitch + strlen("-renderrainlook="), &rainLook))
			{
				AvPxRain_LookAsked() = rainLook;
				LogString("card material: the rain in the air is drawn as " + std::to_string((int)rainLook) + " mm an hour (-renderrainlook=), whatever the card fills with");
			}
			else
			{
				LogString("card material: -renderrainlook= takes a whole number of mm an hour from " + std::to_string((int)kAvPxRainLookFrom) + " to " + std::to_string(kAvPxRainLookMost) + ", so the rain follows what the card fills with (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// HOW MUCH OF THE SKY'S MIRROR LIES OVER THE FLOOR SEEN THROUGH THE WATER, -dev -rendercardmirror=N (card_material.h; whole percent, 0 to 100, the table's 100 when not said or not such a number; the log says which)
		if (char const *const mirrorSwitch = devNumber("-rendercardmirror="))
		{
			double mirror = 0.0;

			if (AvPxCardMaterial_ReadMirror(mirrorSwitch + strlen("-rendercardmirror="), &mirror))
			{
				AvPxCardMaterial_MirrorAsked() = mirror;
				LogString("card material: " + std::to_string((int)mirror) + "% of the sky's mirror is laid over the floor seen through the water (-rendercardmirror=), not the table's");
			}
			else
			{
				LogString("card material: -rendercardmirror= takes a whole percent from 0 to " + std::to_string(kAvPxCardMostMirror) + ", so the mirror stays the table's (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// HOW HARD BODIES PUSH THE WATER, -dev -rendercardwave=N (card_material.h; whole mm, 0 to its kAvPxCardMostWaveMm, the table's 40 when not said or not such a number; the log says which)
		if (char const *const waveSwitch = devNumber("-rendercardwave="))
		{
			double wave = 0.0;

			if (AvPxCardMaterial_ReadWave(waveSwitch + strlen("-rendercardwave="), &wave))
			{
				AvPxCardMaterial_WaveAsked() = wave;
				LogString("card material: a body moving through the water carries a bump of " + std::to_string((int)wave) + " mm (-rendercardwave=), not the table's");
			}
			else
			{
				LogString("card material: -rendercardwave= takes a whole number of mm from 0 to " + std::to_string(kAvPxCardMostWaveMm) + ", so the bump stays the table's (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// THE FRICTION'S ROUGHNESS FOR A TEST, -dev -rendercardroughness=N (card_material.h; Manning's n, 0.010 to 0.100, the table's 0.025 when not said or not such a number; the log says which)
		if (char const *const roughSwitch = devNumber("-rendercardroughness="))
		{
			double rough = 0.0;

			if (AvPxCardMaterial_ReadRoughness(roughSwitch + strlen("-rendercardroughness="), &rough))
			{
				AvPxCardMaterial_RoughnessAsked() = rough;
				LogString("card material: the friction's roughness n is " + std::to_string(rough) + " (-rendercardroughness=), not the table's");
			}
			else
			{
				LogString("card material: -rendercardroughness= takes 0.010 to 0.100 (0.013, 0.03), so n stays the table's (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// THE SNOW'S BACK-FACE CULLING, -dev -rendersnowcull=normal | test | testflip | off (snow_cover.h; normal when not said). Only those words, whole; anything else leaves normal and says so
		// (added 2026-12-22 for the AvP port; a measure's switch, ours)
		if (char const *const cullSwitch = devNumber("-rendersnowcull="))
		{
			char const *const value = cullSwitch + strlen("-rendersnowcull=");
			size_t length = 0;

			while (value[length] != '\0' && value[length] != ' ' && value[length] != '\t' && length < 16)
			{
				length++;
			}

			if (length == 3 && strncmp(value, "off", 3) == 0)
			{
				AvPxSnowCull_Mode() = kAvPxSnowCullOff;
				LogString("snow culling: off (-rendersnowcull=off): no culling in any pass, as before");
			}
			else if (length == 4 && strncmp(value, "test", 4) == 0)
			{
				AvPxSnowCull_Mode() = kAvPxSnowCullTest;
				LogString("snow culling: test (-rendersnowcull=test): the ground and the side snow cull their back faces in the colour views too");
			}
			else if (length == 8 && strncmp(value, "testflip", 8) == 0)
			{
				AvPxSnowCull_Mode() = kAvPxSnowCullTestFlip;
				LogString("snow culling: testflip (-rendersnowcull=testflip): as test, with the OTHER D3D cull value");
			}
			else if (length == 6 && strncmp(value, "normal", 6) == 0)
			{
				LogString("snow culling: normal (-rendersnowcull=normal): the ground and the side snow cull their back faces in the normal view only");
			}
			else
			{
				LogString("snow culling: -rendersnowcull= takes normal, test, testflip or off, so it stays normal");
			}
		}
		// THE HEIGHT FOG from the start, -dev -renderfog=height (height_fog.h; off when not said). Only that word, whole; anything else leaves it off and says
		// so (added 2026-12-22 for the AvP port, the rain and snow proof of concept)
		if (char const *const fogSwitch = devNumber("-renderfog="))
		{
			char const *const value = fogSwitch + strlen("-renderfog=");
			size_t length = 0;

			while (value[length] != '\0' && value[length] != ' ' && value[length] != '\t' && length < 16)
			{
				length++;
			}

			if (length == 6 && strncmp(value, "height", 6) == 0)
			{
				HeightFog_On() = true;
				LogString("height fog: on from the start (-renderfog=height): a thin fog everywhere, thick in the top tenth of each raining module and solid above it");
			}
			else
			{
				LogString("height fog: -renderfog= takes height, so it stays off (the word is left out; the level's own setting for it, if it has one, applies)");
			}
		}
		// THE SNOW'S PASSES LEFT OUT, -dev -rendersnowoff=<names by commas> (snow_passes.h: ground, walls, flood, strips, balls, drips), so a run can turn
		// them off one at a time and see which one makes a pattern (added 2026-12-22 for the AvP port, the rain and snow proof of concept)
		if (char const *const offSwitch = devNumber("-rendersnowoff="))
		{
			std::string unknown;
			AvPxSnowPassesOff() = AvPxSnowPasses_Read(offSwitch + strlen("-rendersnowoff="), &unknown);
			std::string named;

			for (int pass = 0; pass < kSnowPassCount; pass++)
			{
				named += AvPxSnowPassOn(pass) ? "" : (named.empty() ? "" : ", ") + std::string(AvPxSnowPassName(pass));
			}

			LogString("snow passes: left out (-rendersnowoff=): " + (named.empty() ? std::string("none") : named) + (unknown.empty() ? "" : "; not passes, so not read: " + unknown));
		}
		// THE SNOW'S BUILD-UP ON THE CARD from the start, -dev -rendersnowcard (snow_card.h): the card steps the snow itself, beside the processor's own
		// steps, and a view in the screen's corner shows where the two differ (added 2026-12-22 for the AvP port, the rain and snow proof of concept)
		if (devSwitch("-rendersnowcard"))
		{
			AvPxSnowCard_On() = true;
			AvPxSnowMap_On() = true;
			LogString("snow card: on from the start (-rendersnowcard): the snow builds up on the card too; the little map shows it, red where the card has more "
				"than the processor and blue where less");
		}
		// THE LITTLE MAP from the start, -dev -renderminimap (snow_card.h): the level from above in the screen's top-left corner, its snow, or its water when the card's material is water, the player a yellow dot
		if (devSwitch("-renderminimap"))
		{
			AvPxSnowMap_On() = true;
			LogString("little map: on from the start (-renderminimap): the level from above in the screen's top-left corner, its snow grey by depth, or its water by depth when the card's material is water, you a yellow dot");
		}
		// HOW MUCH OF THE SCREEN THE LITTLE MAP MAY TAKE, -dev -renderminimapsize=W or =W,H (fluid_minimap.h): W percent of the screen's width, and H percent of its height, or
		// with W alone as tall as the map's own shape makes it; whole numbers from 1 to 100. Anything else is refused, and the map keeps the box it always had
		if (char const *const sizeSwitch = devNumber("-renderminimapsize="))
		{
			AvPxFluidMinimapSize size;

			if (AvPxFluidMinimap_ReadSize(sizeSwitch + strlen("-renderminimapsize="), &size))
			{
				AvPxFluidMinimap_SizeAsked() = size;
				LogString("little map: its box is " + std::to_string(size.widthPercent) + "% of the screen's width and " + (size.heightPercent > 0 ? std::to_string(size.heightPercent) + "% of its height"
					: std::string("as tall as the map's own shape makes it")) + " (-renderminimapsize=), from the screen's top-left corner");
			}
			else
			{
				LogString("little map: -renderminimapsize= takes W or W,H, whole numbers from 1 to 100 (percent of the screen's width and height), so the map keeps the box it always had");
			}
		}
		// the air of the world from the start, -renderair=<number>: 0 Earth's, 1 dust, 2 ice crystals, 3 methane, then the shielded worlds, 4 sodium, 5 potassium,
		// 6 barium, 7 lithium, 8 planetary shield, 9 copper, then 10 helium, 11 neon, 12 argon, then more shielded worlds, 13 strontium, 14 caesium,
		// 15 indium, 16 calcium, then the compounds, 17 ce-yag, 18 sral-eu, 19 ruby, 20 cdse-qdot, 21 han-purple, 22 chlorophyll,
		// 23 c60-fullerene, 24 tio2-zno, 25 ln-mof, 26 zns-phosphor, 27 csi-hfo2, 28 ingan-ito, 29 o-airglow, 30 n2-aurora, 31 h-alpha,
		// 32 c2-swan, 33 alo-trail, 34 s2-flame, 35 borate, 36 k-alum-cr (the console's AIR, for a run that can't type; added 2026-12-05
		// for the AvP port, 13 to 36 on 2026-12-06: the numbers are the places in sun_light.h's table of airs, AirOf, and the answer's
		// last one is kAirs less one, so it follows the table). Any other number leaves Earth's air and says so, and so does anything
		// that isn't a whole number, like -renderair=3x or an empty -renderair= (CommandLineWholeNumber; Tao 3, changed 2026-12-06 for
		// the AvP port)
		{
			char const *const airSwitch = devNumber("-renderair=");

			if (airSwitch)
			{
				long which = 0;

				if (!CommandLineWholeNumber(airSwitch + strlen("-renderair="), &which) || which >= SunSums::kAirs)
				{
					LogString(std::string("sun: -renderair= takes a whole number, 0 to ") + std::to_string(SunSums::kAirs - 1) +
						" (the console's AIR names them), so the air is left as Earth's");
				}
				else
				{
					SunLight_SetAir((int)which);
					LevelSky_LaunchWordTook("-renderair=");   // the level's own choice under it is left unused (level_sky.h)
					LogString(std::string("sun: the air of the world from the start is ") + SunSums::AirOf((int)which).name + " (-renderair)");
				}
			}
		}
		// a pulsar for a sun from the start, -renderpulsar=<turns a minute>, 1 to 120 (the console's PULSAR without its change of air,
		// which -renderair=8 gives; added 2026-12-05 for the AvP port). Anything else, a number that isn't whole included, leaves the star
		// steady and says so (CommandLineWholeNumber; Tao 3, changed 2026-12-06 for the AvP port)
		{
			char const *const pulsarSwitch = devNumber("-renderpulsar=");

			if (pulsarSwitch)
			{
				long turns = 0;

				if (!CommandLineWholeNumber(pulsarSwitch + strlen("-renderpulsar="), &turns) || turns < 1 || turns > SunSums::kMostPulsarTurns)
				{
					LogString("sun: -renderpulsar= takes the turns a minute as a whole number, 1 to 120, so the star is left steady");
				}
				else
				{
					SunLight_SetPulsar((int)turns);
					LevelSky_LaunchWordTook("-renderpulsar=");   // the level's own choice under it is left unused (level_sky.h)
					LogString("sun: a pulsar from the start, turning " + std::to_string(turns) + " times a minute (-renderpulsar)");
				}
			}
		}
		// A PLANET'S RING ON THE SKY, a proof, -renderskyring=<body>,<inner>,<outer>,<density> (sky_ring.h says each number and its range; added
		// 2026-12-29 for the AvP port). Anything else draws no ring and says so (Tao 3)
		{
			char const *const ringSwitch = devNumber("-renderskyring=");

			if (ringSwitch)
			{
				SkyRing::Ask ask;

				if (!SkyRing::Read(ringSwitch + strlen("-renderskyring="), &ask))
				{
					LogString("sky ring: -renderskyring= takes <body>,<inner>,<outer>,<density>: a body's place from 0, two edges in its radii (1 < inner < outer <= 20, at most four "
						"figures after a point) and 0 to 255, so no ring is drawn");
				}
				else
				{
					SkyRing::Asked() = ask;
					LogString("sky ring: round body " + std::to_string(ask.body) + " of the level's star system, if it is a planet, from " + std::to_string(ask.inner) + " to "
						+ std::to_string(ask.outer) + " of its radii, hiding " + std::to_string(ask.density) + " of what is behind it (-renderskyring)");
				}
			}
		}
		// which look a pulsar's jets have, -renderjets=1 or 2 (SunLight_SetJetsLook; added 2026-12-06 for the AvP port). Anything else
		// leaves the first look and says so
		{
			char const *const jetsSwitch = devNumber("-renderjets=");

			if (jetsSwitch)
			{
				char const *const digits = jetsSwitch + strlen("-renderjets=");

				// one digit, 1 or 2, and nothing after it
				if ((digits[0] == '1' || digits[0] == '2') && (digits[1] == 0 || digits[1] == ' '))
				{
					SunLight_SetJetsLook(digits[0] - '0');
					LevelSky_LaunchWordTook("-renderjets=");   // the level's own choice under it is left unused (level_sky.h)
					LogString(std::string("sun: a pulsar's jets have look ") + digits[0] + " (-renderjets)");
				}
				else
				{
					LogString("sun: -renderjets= takes 1 or 2, so the jets keep their first look");
				}
			}
		}
		// a black hole for a sun from the start, -renderhole (the console's BLACKHOLE; sun_light.h, A BLACK HOLE FOR A SUN; added 2026-12-06
		// for the AvP port). It is read after -renderpulsar=, and a star is one or the other, so with both the star is the black hole. The
		// sun itself comes with -rendersun or another of the sun's words
		if (devSwitch("-renderhole"))
		{
			SunLight_SetHole(true);
			LevelSky_LaunchWordTook("-renderhole");   // the level's own choice under it is left unused (level_sky.h)
			LogString("sun: a black hole from the start (-renderhole)");
		}
		// which kind of bank the clouds in a lattice are, -renderbanks=1 (the game's cloud picture) or 2 (made in the shader), to set side
		// by side (SunLight_SetBanksLook; added 2026-12-06 for the AvP port). Anything else leaves the picture and says so
		{
			char const *const banksSwitch = devNumber("-renderbanks=");

			if (banksSwitch)
			{
				char const *const digits = banksSwitch + strlen("-renderbanks=");

				// one digit, 1 or 2, and nothing after it
				if ((digits[0] == '1' || digits[0] == '2') && (digits[1] == 0 || digits[1] == ' '))
				{
					SunLight_SetBanksLook(digits[0] - '0');
					LevelSky_LaunchWordTook("-renderbanks=");   // the level's own choice under it is left unused (level_sky.h)
					LogString(std::string("sun: the banks in a lattice are look ") + digits[0] + (digits[0] == '2' ? ", made in the shader" : ", the game's cloud picture") + " (-renderbanks)");
				}
				else
				{
					LogString("sun: -renderbanks= takes 1 or 2, so the banks stay the game's cloud picture");
				}
			}
		}

		// the sun's label on the screen from the start, -rendersunlabel: what star and what air a film shows (added 2026-12-06 for the
		// AvP port)
		if (devSwitch("-rendersunlabel"))
		{
			SunLight_ShowLabel(true);
			LevelSky_LaunchWordTook("-rendersunlabel");   // the level's own choice under it is left unused (level_sky.h)
			LogString("sun: the star and the air are named on the screen (-rendersunlabel)");
		}

		// how thick the lattice is from the start, -renderlattice=<hundredths>, 0 to 300: 100 is a world 3.16 times closer to its star,
		// 200 one ten times closer (sun_light.h, HOW THICK A LATTICE IS; added 2026-12-06 for the AvP port). -renderlatticemirror: the
		// mirror kind, a white overcast with no disc. Anything that is not a whole number from 0 to 300 leaves the lattice as it was
		// and says so (CommandLineWholeNumber; Tao 3)
		{
			char const *const latticeSwitch = devNumber("-renderlattice=");

			if (latticeSwitch)
			{
				long hundredths = 0;

				if (!CommandLineWholeNumber(latticeSwitch + strlen("-renderlattice="), &hundredths) || hundredths < 0 || hundredths > 300)
				{
					LogString("sun: -renderlattice= takes a whole number, 0 to 300, so the lattice is left as it was");
				}
				else
				{
					SunLight_SetLattice((int)hundredths);
					LevelSky_LaunchWordTook("-renderlattice=");   // the level's own choice under it is left unused (level_sky.h)
					LogString("sun: the lattice is " + std::to_string(hundredths) + " hundredths thick from the start (-renderlattice)");
				}
			}

			if (devSwitch("-renderlatticemirror"))
			{
				SunLight_SetLatticeMirror(true);
				LevelSky_LaunchWordTook("-renderlatticemirror");   // the level's own choice under it is left unused (level_sky.h)
				LogString("sun: the lattice is the mirror kind, a white overcast with no disc (-renderlatticemirror)");
			}
		}

		// how big the CDSE-QDOT lattice's dots are from the start, -renderdots=<size>, 0 to 100: 0 the smallest, a blue sky, 100 the
		// largest, a red one (sun_light.h, DOTS THAT TUNE A SKY; added 2026-12-06 for the AvP port). Anything that is not a whole number
		// from 0 to 100 leaves the dots as they were and says so (CommandLineWholeNumber; Tao 3)
		{
			char const *const dotsSwitch = devNumber("-renderdots=");

			if (dotsSwitch)
			{
				long dots = 0;

				if (!CommandLineWholeNumber(dotsSwitch + strlen("-renderdots="), &dots) || dots > SunSums::kLargestDots)
				{
					LogString("sun: -renderdots= takes a whole number, 0 to " + std::to_string(SunSums::kLargestDots) + ", so the dots are left as they were");
				}
				else
				{
					SunLight_SetDots((int)dots);
					LevelSky_LaunchWordTook("-renderdots=");   // the level's own choice under it is left unused (level_sky.h)
					LogString("sun: the CDSE-QDOT lattice's dots are " + std::to_string(dots) + " from the start, about " +
						std::to_string((int)(SunSums::DotsWavelength((int)dots) + 0.5f)) + " nanometres (-renderdots)");
				}
			}
		}

		// the show of suns from the start, -rendersunshow=<seconds a whole day would last>, 10 to 600 (the console's SUNSHOW, for a run
		// that can't type; added 2026-12-06 for the AvP port). Anything else, a number that isn't whole included, starts no show and says
		// so (CommandLineWholeNumber; Tao 3)
		{
			char const *const showSwitch = devNumber("-rendersunshow=");

			if (showSwitch)
			{
				long seconds = 0;

				if (!CommandLineWholeNumber(showSwitch + strlen("-rendersunshow="), &seconds) || seconds < 10 || seconds > 600)
				{
					LogString("sun: -rendersunshow= takes the seconds a whole day would last as a whole number, 10 to 600, so no show is started");
				}
				else
				{
					SunLight_RunShow((float)seconds);
					LogString("sun: the show of suns from the start, a day every " + std::to_string(seconds) + " seconds (-rendersunshow)");
				}
			}
		}
		// a day that runs by itself from the start, -rendersunday=<seconds a day lasts>, 10 to 86400, at latitude 32 from 5 in the
		// morning (the console's SUNDAY, for a run that can't type; added 2026-12-05 for the AvP port). With -rendersunday=<seconds>
		// and -rendersunstart=<HHMM> the day starts at that hour instead. Anything else leaves the sun as it was and says so, and so does
		// a number that isn't whole in either (CommandLineWholeNumber, each word's number read on its own; Tao 3, changed 2026-12-06 for
		// the AvP port). -rendersunstart= with no -rendersunday= starts nothing, and says it was dropped
		{
			char const *const daySwitch = devNumber("-rendersunday=");
			char const *const startSwitch = devNumber("-rendersunstart=");

			if (daySwitch)
			{
				long seconds = 0;
				long startAsked = 500;
				bool const secondsGood = CommandLineWholeNumber(daySwitch + strlen("-rendersunday="), &seconds) && seconds >= 10 && seconds <= 86400;
				bool const startGood = !startSwitch ||
					(CommandLineWholeNumber(startSwitch + strlen("-rendersunstart="), &startAsked) && startAsked / 100 <= 23 && startAsked % 100 <= 59);

				if (!secondsGood)
				{
					LogString("sun: -rendersunday= takes the seconds a day lasts as a whole number, 10 to 86400, so the sun is left as it was");
				}
				else if (!startGood)
				{
					LogString("sun: -rendersunstart= takes an hour as a whole number HHMM, 0000 to 2359, so the sun is left as it was");
				}
				else
				{
					if (!SunLight_IsOn())
					{
						SunLight_Set(SunSums::HumanSun());
					}

					SunLight_RunDay((float)seconds, 32, (int)(startAsked / 100) * 60 + (int)(startAsked % 100));
					LevelSky_LaunchWordTook("-rendersunday=");   // the level's own choices under them are left unused (level_sky.h)

					if (startSwitch)
					{
						LevelSky_LaunchWordTook("-rendersunstart=");
					}
					LogString("sun: a day that runs by itself from the start, one every " + std::to_string(seconds) + " seconds (-rendersunday)");
				}
			}
			else if (startSwitch)
			{
				LogString("sun: -rendersunstart= dropped: it says when -rendersunday='s day starts, and there is no -rendersunday=");
			}
		}
		// the bright line on the water's edge at the eye from the start, for test runs (added 2026-12-05 for the AvP port: off unless asked); the
		// console's UNDERWATERLINE switches it
		if (devSwitch("-renderwaterline"))
		{
			UnderwaterLine_Set(true);
			LogString("AvPx under the water: the bright line on the water's edge from the start (-renderwaterline; the console's UNDERWATERLINE switches it)");
		}
		// the look under the water off from the start (added 2026-12-05 for the AvP port), for a test run's picture of a frame without it; the
		// console's UNDERWATER switches it back
		if (devSwitch("-renderunderwateroff"))
		{
			Underwater_Set(false);
			LogString("AvPx under the water: the look off from the start (-renderunderwateroff; the console's UNDERWATER switches it)");
		}
		// the wind from the start with its sea's size too, -renderwaterwind=<direction>,<strength>,<size> like -renderwaterwind=90,50,200, for a
		// run's pictures of a bigger sea (added 2026-12-05 for the AvP port; WaterWind_SetFromLaunch checks the numbers). From PowerShell, put
		// the word in quotes, so its commas reach the game as they are
		{
			char const *const switchName = "-renderwaterwind=";
			char const *const windSwitch = devNumber(switchName);
			if (windSwitch)
			{
				char const *at = windSwitch;
				char const *start = 0;
				size_t length = 0;
				size_t const nameLength = strlen(switchName);
				bool const found = CommandLineNextWord(&at, &start, &length) && start == windSwitch && length >= nameLength;
				WaterWind_SetFromLaunch(found ? windSwitch + nameLength : "", found ? length - nameLength : 0);
			}
		}
		// AvPx's water's edges written to the log as the level starts, for a picture made from the log after a run (added 2026-12-05 for the AvP port)
		if (devSwitch("-renderwaterdump"))
		{
			AvPxWaterEdges_DumpAsked = true;
			LogString("AvPx water: each surface's edges are written to the log as the level starts (-renderwaterdump)");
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

	// A RUN AS A PLAYER'S GAME (the driver's asplayer=yes, hudson_plan.h). The driver's gate (-dev and -hudson) was passed as for every run, and each -dev word above
	// was read as always; from here on DevMode is 0, so the run plays as a player's game does: no developer key, view, console command or -dev-only path is
	// reachable, but the two that read -dev from the command line itself, -windowed's window (below) and -secondcopy's save folder (above, decided first of all),
	// which the log names when said. It grants nothing and opens nothing. The log names the launch words the start read with -dev, so a run that said one is never taken for a
	// player's: those words keep what they set
	if (Hudson_AsPlayer())
	{
		extern int DevMode;   // (d3d_render.cpp)
		DevMode = 0;   // asplayer: a player's game from here

		std::string said;
		char const *at = command_line;
		char const *start = 0;
		size_t length = 0;

		// (every word of the line that starts with -, wherever it stands, but -dev and -hudson themselves: the driver's own words are name=value and never start
		// with -, so a game word put after them is named too)
		while (CommandLineNextWord(&at, &start, &length))
		{
			if (length > 1 && start[0] == '-' && !(length == 4 && strncmp(start, "-dev", 4) == 0) && !(length == 7 && strncmp(start, "-hudson", 7) == 0) && said.size() < 1000)
			{
				said += " " + std::string(start, length);
			}
		}

		LogString("hudson: asplayer: from here the game runs as a player's (-dev off: no developer key, view or command); the launch words the start read with -dev:"
			+ (said.empty() ? std::string(" none") : said));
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
		if (CommandLineHasWord(command_line, "-dev"))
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

#ifdef _WIN32
	timeBeginPeriod(1);
#endif

	// Initialise main window, windows procedure etc
	InitialiseWindowsSystem(gameInstance, gameShowWindow, WinInitFull);
	InitialiseSystem();
	InitialiseRenderer();

	// The shaders the game was built with (added 2026-12-12 for the AvP port): each is taken from here, not compiled, while its files are unchanged
	size_t builtInShaderCount = 0;
	const BuiltInShader *const builtInShaders = BuiltInShaders(&builtInShaderCount);
	R_SetBuiltInShaders(builtInShaders, builtInShaderCount);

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
#ifdef _WIN32
		MessageBox(hWndMain, error.c_str(), "Couldn't create render device!", MB_OK | MB_ICONSTOP);
#else
		// no window to ask in: the words go where whoever started the game reads them
		fprintf(stderr, "Couldn't create render device!\n%s\n", error.c_str());
#endif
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
		// a copy of the picture's details, as the cast always made: its pixels are changed on the card through it. A named copy, because only
		// Microsoft's compiler lets a passing copy stand for a reference that can change it.
		Texture fontPicture = (Texture)Tex_GetTextureDetails(AAFontImageNumber);
		DeRedTexture(fontPicture);
	}

	// load slider graphics
	AVPMENUGFX_SLIDERBAR       = Tex_CreateFromRIM("graphics/Menus/SliderBar.RIM");
	AVPMENUGFX_SLIDER          = Tex_CreateFromRIM("graphics/Menus/Slider.RIM");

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

#ifdef _WIN32
	// get rid of the mouse cursor
	SetCursor(NULL);
#endif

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
				// named has room for kLevelSwitchMostLetters + 1 and LevelName for more (the static_assert above), so the whole name fits
				snprintf(LevelName, sizeof(LevelName), "%s", named);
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

		// what the level takes of its 40 blocks of memory, once it's loaded (mempool.h; 2026-11-21, a track import)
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
			// so a run's log says why its level's films never play (2026-11-30, the first measure run of a custom map)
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

		uint32_t startTime = Platform_Milliseconds();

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

							UpdateGame();

							// The sim's checksum, right after the frame's rules have run and before anything is drawn (sim_checksum.h)
							SimChecksum_Frame();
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
					FrameCounterHandler();

					if (HudsonRunIsOn)
					{
						Hudson_EndOfFrame();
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

	// Modified 2026-11-09 for the AvP port: a game this machine hosted through a relay comes off the relays' list before the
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

#ifdef _WIN32
	// restore stickey keys setting
	SystemParametersInfo(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &startupStickyKeys, 0);

	// 'shutdown' timer
	timeEndPeriod(1);
#endif

	if (UseMouseCentreing)
	{
		FinishCentreMouseThread();
	}

	CloseDebugConsole();

	return Hudson_LastThingBeforeExit();   // 0 in a normal game
}
