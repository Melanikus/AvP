// AvP port by Barry Duncan.
// Modified 2026-11-14 for the AvP port:
//   the LAMPSTRENGTH, LAMPHALFDISTANCE, LAMPCONE, LAMPSPILL, LAMPSHOULDER and LAMPSPOTHALFDISTANCE commands (the lamp settings)
// Modified 2026-11-11 for the AvP port:
//   the LAMPLOOK command
// Modified 2026-11-07 for the AvP port:
//   the debug and cheat commands are there in a beta, for testers, and using them doesn't count as cheating (see beta_build.h)
// Modified 2026-11-05 for the AvP port:
//   the LIGHTING and SHADOWS commands
// Modified 2026-11-06 for the AvP port:
//   only a host can restart a network game
//   the LAMPFOLLOW command
//   the LAMPSPOTSIZE and LAMPINTENSITY commands
// Modified 2026-11-06 for the AvP port:
//   the SHADOWAMBIENT command, which says whether the map's lights that show no corona cast shadows
//   the SHADOWEVENGAP command, which says whether a shadow starts the same distance behind every part of its polygon
//   the PIXELGLOW, PIXELCURVE and PIXELLEVEL commands, which change how a lamp's light looks per pixel
// Modified 2026-11-06 for the AvP port:
//   only a host can restart a network game
// Modified 2026-11-09 for the AvP port:
//   the NEWDYNAMICCOLLISIONS command, which says whether a slide along a wall goes on at any frame rate (#180)
// Modified 2026-11-11 for the AvP port:
//   the FLOORISLAVA command, which says whether standard aliens climb walls and ceilings to reach you, from the next level's start (#109)
#include "3dc.h"
#include "console_command.hpp"
#include "build_identity.h"
#include "strutil.h"
#include "FmvCutscenes.h"
#include "view_switches.h"
#include "new_dynamic_collisions.h"
#include "floor_is_lava.h"
#include "underwater_view.h"   // UNDERWATER (added 2026-12-05 for the AvP port)
#include "logstring.h"

// NewOnScreenMessage: Defined in hud.cpp: shows the text messagePtr on the screen for ON_SCREEN_MESSAGE_LIFETIME, in place of any message still showing.
extern void NewOnScreenMessage(char *messagePtr);
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "gameplat.h"
#include "bh_types.h"
#include "showcmds.h"
#include "version.h"
#include "equipment.h"
#include "cheat.h"
#include "dynblock.h"
#include "bh_rubberduck.h"
#include "pvisible.h"
#include "pldnet.h"
#include "lighting.h"
#include "paintball.h"		  
#include "decal.h"
#include "consolelog.hpp"
#include "psndplat.h"
#include "menus.h"
#include "detaillevels.h"
#include "savegame.h"
#include "hudson_saymarks.h"   // SAY marks: notes the player types in the console while a test watches the game, with -dev -saymarks only (2026-11-21)

// Not 0 while the console's debugging commands are switched on.
int DebuggingCommandsActive=0;
// GimmeCharge: Defined in player.cpp: fills the predator's field charge to its most; for any other species it does nothing.
extern void GimmeCharge(void);

// just change these to prototypes etc.
extern void QuickLoad()
{
	//set the load request
	LoadGameRequest = 0; //(that's slot 0 - not false)
}
// QuickSave: Asks for the game to be saved in slot 0, which happens at the next safe moment.
extern void QuickSave()
{
	//set the save request
	SaveGameRequest = 0; //(that's slot 0 - not false)
}

// ConsoleCommandLoad: The console's command that asks for the game saved in slot (1 to the number of slots) to be loaded; any other number does nothing.
void ConsoleCommandLoad(int slot)
{
	if(slot>=1 && slot<=NUMBER_OF_SAVE_SLOTS)
	{
		LoadGameRequest = slot-1;
	}
}

// ConsoleCommandSave: The console's command that asks for the game to be saved in slot (1 to the number of slots); any other number does nothing.
void ConsoleCommandSave(int slot)
{
	if(slot>=1 && slot<=NUMBER_OF_SAVE_SLOTS)
	{
		SaveGameRequest = slot-1;
	}
}
// DisplaySavesLeft: Defined in savegame.cpp: says on the screen how many saves are left.
extern void DisplaySavesLeft();



// One switch for each kind of debugging text the game can show: the frame rate, the environment, the coordinates, the module, the target, networking, dynamics, the gun's place, tears, the polygon count and sounds.
struct DEBUGGINGTEXTOPTIONS ShowDebuggingText;

// ChangeNetGameType_Individual: Defined in pldnet.cpp: changes the network game to every player for himself.
extern void ChangeNetGameType_Individual();
// ChangeNetGameType_Coop: Defined in pldnet.cpp: changes the network game to the players working together.
extern void ChangeNetGameType_Coop();
// ChangeNetGameType_LastManStanding: Defined in pldnet.cpp: changes the network game to last man standing.
extern void ChangeNetGameType_LastManStanding();
// ChangeNetGameType_PredatorTag: Defined in pldnet.cpp: changes the network game to predator tag.
extern void ChangeNetGameType_PredatorTag();
// ShowNearestPlayersName: Defined in pldnet.cpp: shows the name of the nearest player on the screen.
extern void ShowNearestPlayersName();
// ScreenShot: Defined in screenshot.cpp: saves a picture of the screen.
extern void ScreenShot(void);
// CastAlienBot: Defined in bh_alien.cpp: makes an alien in front of the player.
extern void CastAlienBot(void);
// CastMarineBot: Defined in bh_marine.cpp: makes a marine with the weapon given in front of the player.
extern void CastMarineBot(int weapon);
// CastPredoBot: Defined in bh_predator.cpp: makes a predator with the weapon given in front of the player.
extern void CastPredoBot(int weapon);
// CastPredAlienBot: Defined in bh_alien.cpp: makes a predator-alien in front of the player.
extern void CastPredAlienBot(void);
// CastPraetorianBot: Defined in bh_alien.cpp: makes a praetorian alien in front of the player.
extern void CastPraetorianBot(void);
// CastXenoborg: Defined in bh_xeno.cpp: makes a xenoborg in front of the player.
extern void CastXenoborg(void);

// Defined in pldnet.cpp: how much longer the multiplayer scores are shown.
extern int ShowMultiplayerScoreTimer;

// ShowFPS: Switches the showing of the frame rate on and off.
static void ShowFPS(void)
{
	ShowDebuggingText.FPS = ~ShowDebuggingText.FPS;
}
// ShowEnvironment: Switches the showing of the environment's debugging text on and off.
static void ShowEnvironment(void)
{
	ShowDebuggingText.Environment = ~ShowDebuggingText.Environment;
}
// ShowCoords: Switches the showing of the player's coordinates on and off.
static void ShowCoords(void)
{
	ShowDebuggingText.Coords = ~ShowDebuggingText.Coords;
}
// ShowModule: Switches the showing of the module the player is in on and off.
static void ShowModule(void)
{
	ShowDebuggingText.Module = ~ShowDebuggingText.Module;
}
// ShowTarget: Switches the showing of the target on and off.
static void ShowTarget(void)
{
	ShowDebuggingText.Target = ~ShowDebuggingText.Target;
}
// ShowNetworking: Switches the showing of the networking debugging text on and off.
static void ShowNetworking(void)
{
	ShowDebuggingText.Networking = ~ShowDebuggingText.Networking;
}
// ShowDynamics: Switches the showing of the dynamics debugging text on and off.
static void ShowDynamics(void)
{
	ShowDebuggingText.Dynamics = ~ShowDebuggingText.Dynamics;
}
// ShowGunPos: Switches the showing of the gun's place on and off.
static void ShowGunPos(void)
{
	ShowDebuggingText.GunPos = ~ShowDebuggingText.GunPos;
}
// ShowTears: Switches the showing of the tears on and off.
static void ShowTears(void)
{
	ShowDebuggingText.Tears = ~ShowDebuggingText.Tears;
}
// ShowPolyCount: Switches the showing of the polygon count on and off.
static void ShowPolyCount(void)
{
	ShowDebuggingText.PolyCount = ~ShowDebuggingText.PolyCount;
}
// ShowSounds: Switches the showing of the sounds on and off.
static void ShowSounds(void)
{
	ShowDebuggingText.Sounds = ~ShowDebuggingText.Sounds;
}


// ChangeToMarine: Defined in player.cpp: makes the player a marine.
extern void ChangeToMarine();
// ChangeToSpecialist_General: Makes the player a general marine of the network game's kinds, and a marine.
static void ChangeToSpecialist_General()
{
	netGameData.myCharacterSubType=NGSCT_General;
	ChangeToMarine();
}
// ChangeToSpecialist_PulseRifle: Makes the player a pulse rifle marine in a network game.
static void ChangeToSpecialist_PulseRifle()
{
	netGameData.myCharacterSubType=NGSCT_PulseRifle;
	ChangeToMarine();
}
// ChangeToSpecialist_Smartgun: Makes the player a smartgun marine in a network game, if the game allows one.
static void ChangeToSpecialist_Smartgun()
{
	if(netGameData.allowSmartgun)
	{
		netGameData.myCharacterSubType=NGSCT_Smartgun;
	}
	ChangeToMarine();
}
// ChangeToSpecialist_Flamer: Makes the player a flamethrower marine in a network game, if the game allows one.
static void ChangeToSpecialist_Flamer()
{
	if(netGameData.allowFlamer)
	{
		netGameData.myCharacterSubType=NGSCT_Flamer;
	}
	ChangeToMarine();
}
// ChangeToSpecialist_Sadar: Makes the player a SADAR marine in a network game, if the game allows one.
static void ChangeToSpecialist_Sadar()
{
	if(netGameData.allowSadar)
	{
		netGameData.myCharacterSubType=NGSCT_Sadar;
	}
	ChangeToMarine();
}
// ChangeToSpecialist_GrenadeLauncher: Makes the player a grenade launcher marine in a network game, if the game allows one.
static void ChangeToSpecialist_GrenadeLauncher()
{
	if(netGameData.allowGrenadeLauncher)
	{
		netGameData.myCharacterSubType=NGSCT_GrenadeLauncher;
	}
	ChangeToMarine();
}
// ChangeToSpecialist_Minigun: Makes the player a minigun marine in a network game, if the game allows one.
static void ChangeToSpecialist_Minigun()
{
	if(netGameData.allowMinigun)
	{
		netGameData.myCharacterSubType=NGSCT_Minigun;
	}
	ChangeToMarine();
}
// ChangeToSpecialist_Frisbee: Makes the player a smart disc marine in a network game, if the game allows one.
static void ChangeToSpecialist_Frisbee()
{
	if(netGameData.allowSmartDisc)
	{
		netGameData.myCharacterSubType=NGSCT_Frisbee;
	}
	ChangeToMarine();
}

// ChangeToSpecialist_Pistols: Makes the player a two-pistol marine in a network game, if the game allows one.
static void ChangeToSpecialist_Pistols()
{
	if(netGameData.allowPistols)
	{
		netGameData.myCharacterSubType=NGSCT_Pistols;
	}
	ChangeToMarine();
}

// ShowMultiplayerScores: Shows the multiplayer scores for five seconds.
extern void ShowMultiplayerScores()
{
	ShowMultiplayerScoreTimer=5*ONE_FIXED;
}

// AddNetMsg_ChatBroadcast: Defined in pldnet.cpp: sends a chat line to the other players, to every player or only to those of the sender's species.
extern void AddNetMsg_ChatBroadcast(char *string,BOOL same_species_only);

// DoMultiplayerSay: Sends what the player typed to every player, and marks it for a test's log when a Hudson run asks for marks.
static void DoMultiplayerSay(char* string)
{
	// SAY marks (-dev -saymarks only; hudson_saymarks.h): a MARK of his words in the probe's log. It only reads them; they go on as always.
	HudsonSayMarks_Said(string);
	AddNetMsg_ChatBroadcast(string,FALSE);
}

// DoMultiplayerSaySpecies: Sends what the player typed to the players of the player's own species.
static void DoMultiplayerSaySpecies(char* string)
{
	AddNetMsg_ChatBroadcast(string,TRUE);
}

// ForceAssertionFailure: Stops the game with an assertion on purpose, to try the assertion handling.
static void ForceAssertionFailure(void)
{
	LOCALASSERT("This assertion has been forced to stop the game"==0);
}


		
// CDCommand_Play: Plays a track of the music disc once; its code is commented out, so it does nothing.
static void CDCommand_Play(int track)
{
/* FIXME
	if(!CDDA_IsOn()) CDDA_SwitchOn();

	CDDA_Stop();
	CDDA_Play(track);
*/
}
// CDCommand_PlayLoop: Plays a track of the music disc over and over; its code is commented out, so it does nothing.
void CDCommand_PlayLoop(int track)
{
/* FIXME
	if(!CDDA_IsOn()) CDDA_SwitchOn();

	CDDA_Stop();
	CDDA_PlayLoop(track);
*/
}

// CDCommand_Stop: Stops the music disc; its code is commented out, so it does nothing.
static void CDCommand_Stop(void)
{
/* FIXME
	CDDA_Stop();
*/
}

// CDCommand_Volume: Sets the music disc's volume, 0 to 127; its code is commented out, so it does nothing.
static void CDCommand_Volume(int volume)
{
/* FIXME
	if (volume>=0 && volume<=127)
	{
		CDDA_ChangeVolume(volume);
	}
	else
	{
		// say the volume setting is incorrect
	}
*/
}


// GunX: Sets how far across the weapon in hand rests, to calibrate where it is drawn.
static void GunX(int x)
{
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	PLAYER_WEAPON_DATA *weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
	TEMPLATE_WEAPON_DATA *twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	twPtr->RestPosition.vx = x;
}
// GunY: Sets how far down the weapon in hand rests, to calibrate where it is drawn.
static void GunY(int y)
{
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	PLAYER_WEAPON_DATA *weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
	TEMPLATE_WEAPON_DATA *twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	twPtr->RestPosition.vy = y;
}
// GunZ: Sets how far forward the weapon in hand rests, to calibrate where it is drawn.
static void GunZ(int z)
{
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	PLAYER_WEAPON_DATA *weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
	TEMPLATE_WEAPON_DATA *twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	twPtr->RestPosition.vz = z;
}

// MakeRotatingLight: Makes a rotating light where the player is.
static void MakeRotatingLight(void)
{
	MakeLightElement(&Player->ObWorld,LIGHTELEMENT_ROTATING);
}

// RestartMultiplayer: Starts the network game again with a new random seed, sent to every player; only the host can do it.
static void RestartMultiplayer(void)
{
	/* obviously have to be in a network game... */
	if (AvP.Network==I_No_Network) return;

	// Only the host can restart the game for everyone: nobody would believe it from anyone else
	if (AvP.Network != I_Host) return;

	int seed=FastRandom();
	AddNetMsg_RestartNetworkGame(seed);
	RestartNetworkGame(seed);
}

// CompleteLevel: Marks the level as completed, which ends it.
static void CompleteLevel(void)
{
	AvP.LevelCompleted = 1;
}

// NEWDYNAMICCOLLISIONS, the console command: see new_dynamic_collisions.h. It's a player's setting, not a cheat, and it's there in a
// network game too. It only changes how the things this machine moves meet walls: its own player, and on a host the NPCs and objects
// it runs. Off only makes them snag more, and on, the fair way, is where every run starts. It isn't kept in the settings.
static void NewDynamicCollisionsCommand(char *words)
{
	char const *said = NewDynamicCollisions_FromWords(words, &NewDynamicCollisionsOn) ? NewDynamicCollisions_Words(NewDynamicCollisionsOn)
		: kNewDynamicCollisionsRefused;

	static char message[100];
	_snprintf(message, sizeof(message) - 1, "%s", said);
	message[sizeof(message) - 1] = 0;

	// There's no HUD to show it on until a level has started.
	if (AvP.MainLoopRunning)
	{
		NewOnScreenMessage(message);
	}

	LogString(message);
}

// FLOORISLAVA, the console command: see floor_is_lava.h. A player's setting, not a cheat, and there in a network game too, where only the
// host's counts, as only the host moves the aliens. It counts from the next level's start, as the aliens' map is built then, so in a level
// the screen says so too. It isn't kept in the settings. (Added 2026-11-11 for the AvP port, #109.)
static void FloorIsLavaCommand(char *words)
{
	bool const took = FloorIsLava_FromWords(words, &FloorIsLavaAsked);
	char const *said = took ? FloorIsLava_Words(FloorIsLavaAsked) : kFloorIsLavaRefused;

	static char message[100];
	_snprintf(message, sizeof(message) - 1, "%s", said);
	message[sizeof(message) - 1] = 0;

	// There's no HUD to show it on until a level has started
	if (AvP.MainLoopRunning)
	{
		NewOnScreenMessage(message);

		if (took)
		{
			static char fromNext[100];
			_snprintf(fromNext, sizeof(fromNext) - 1, "%s", kFloorIsLavaFromTheNextLevel);
			fromNext[sizeof(fromNext) - 1] = 0;
			NewOnScreenMessage(fromNext);
		}

		// A machine that joined a network game doesn't run the aliens, so what it asks counts for nothing there: only the host's does
		if (AvP.Network != I_No_Network && !AvP.NetworkAIServer)
		{
			static char hostOnly[100];
			_snprintf(hostOnly, sizeof(hostOnly) - 1, "%s", kFloorIsLavaOnlyTheHost);
			hostOnly[sizeof(hostOnly) - 1] = 0;
			NewOnScreenMessage(hostOnly);
		}
	}

	LogString(message);
}

// CreateGameSpecificConsoleCommands: Makes the game's console commands, with their help lines: after clearing the debugging text switches, one call of ConsoleCommand::Make for each. game.cpp calls it when a game starts, after DAVEHOOK_Init.
void CreateGameSpecificConsoleCommands(void)
{
	ShowDebuggingText.FPS = 0;
	ShowDebuggingText.Environment = 0;
	ShowDebuggingText.Coords = 0;
	ShowDebuggingText.Module = 0;
	ShowDebuggingText.Target = 0;
	ShowDebuggingText.Networking = 0;
	ShowDebuggingText.Dynamics = 0;
	ShowDebuggingText.GunPos = 0;
	ShowDebuggingText.Tears = 0;
	ShowDebuggingText.PolyCount = 0;

	// Player settings, not cheats or developer tools, so anyone can use them, or put them on a key: BIND L LIGHTING. See view_switches.h.
	ConsoleCommand::Make
	(
		"LIGHTING",
		"HOW THE WORLD IS LIT: 1 GOURAUD, 2 PERPIXEL, 3 NORMALS, 4 RELIEF. ON ITS OWN, THE NEXT ONE",
		LightingCommand
	);

	ConsoleCommand::Make
	(
		"SHADOWS",
		"SHADOWS: 1 ON, 0 OFF. ON ITS OWN, SWITCHES THEM",
		ShadowsCommand
	);

	// The developer's own (they refuse without -dev, and in a game anyone else can be in): the three switches the view key's round used to carry. See view_switches.h.
	ConsoleCommand::Make("SNOWBALLS", "WHETHER THE SNOW'S BALLS ARE DRAWN: ON OR OFF. ON ITS OWN, SWITCHES THEM. NEEDS -DEV", SnowBallsCommand);
	ConsoleCommand::Make("HEIGHTFOG", "WHETHER THE HEIGHT FOG IS ON: ON OR OFF. ON ITS OWN, SWITCHES IT. NEEDS -DEV", HeightFogCommand);
	ConsoleCommand::Make("WALLPATTERN", "THE SIDE SNOW'S WALL PATTERN: WORLD OR OLD. ON ITS OWN, SWITCHES IT. NEEDS -DEV", WallPatternCommand);
	ConsoleCommand::Make("WATERPROBE", "WRITES TO THE LOG WHAT THE WATER KNOWS OF THE PLACE YOU STAND ON: ITS GROUNDS, ITS NEIGHBOURS, THE CELLS ROUND IT. NEEDS -DEV", WaterProbeCommand);

	ConsoleCommand::Make
	(
		"LAMPFOLLOW",
		"HOW MANY SECONDS THE SHOULDER LAMP TAKES TO CATCH UP WITH THE VIEW, FROM 0 TO 5. 0 STICKS IT TO THE VIEW. ON ITS OWN, SAYS WHAT IT IS",
		LampFollowCommand
	);

	ConsoleCommand::Make
	(
		"LAMPSPOTSIZE",
		"HOW BIG THE SHOULDER LAMP'S SPOT IS, AS A SCALE ON THE LAMP'S CONE, FROM 0.25 TO 2. 1 IS AS BUILT. NOT IN A NETWORK GAME",
		LampSpotSizeCommand
	);

	ConsoleCommand::Make
	(
		"LAMPINTENSITY",
		"HOW STRONG THE SHOULDER LAMP'S SPOT IS, FROM 0.25 TO 2. 1 IS AS BUILT. NOT IN A NETWORK GAME",
		LampIntensityCommand
	);

	ConsoleCommand::Make
	(
		"LAMPLOOK",
		"HOW THE SHOULDER LAMP LOOKS AS A REAL LIGHT: 0 THE REAL LIGHT, 1 THE REAL LIGHT AND THE PAINTED SPOT (AS BUILT), 2 PAINTED ONLY, 3 THE REAL LIGHT AND THE PAINTED LAMP AT FULL. NOT IN A NETWORK GAME",
		LampLookCommand
	);

	// The lamp's look (shoulder_lamp.h): player settings, like the two above, for this run of the game, playing alone. Added 2026-11-14 for the AvP port.
	ConsoleCommand::Make
	(
		"LAMPSTRENGTH",
		"HOW STRONG THE SHOULDER LAMP IS AS A REAL LIGHT, FROM 0.1 TO 4. 2.2 IS AS BUILT. OTHER MARINES' LAMPS FOLLOW IT. NOT IN A NETWORK GAME",
		LampStrengthCommand
	);

	ConsoleCommand::Make
	(
		"LAMPHALFDISTANCE",
		"HOW FAR AWAY THE SHOULDER LAMP'S LIGHT HAS FALLEN TO HALF, IN MILLIMETRES, FROM 1000 TO 20000. 5000 IS AS BUILT. OTHER MARINES' LAMPS FOLLOW IT. NOT IN A NETWORK GAME",
		LampHalfDistanceCommand
	);

	ConsoleCommand::Make
	(
		"LAMPRANGE",
		"HOW FAR THE SHOULDER LAMP REACHES, IN MILLIMETRES, FROM 5000 TO 40000. 20000 IS AS BUILT. FURTHER MEANS MORE SHADOW TO WORK OUT. OTHER MARINES' LAMPS FOLLOW IT. NOT IN A NETWORK GAME",
		LampRangeCommand
	);

	ConsoleCommand::Make
	(
		"LAMPAUTOBYRANGE",
		"ONE KNOB FOR THE SHOULDER LAMP, IN METRES FROM 5 TO 40: SHORT IS A WIDE, SOFT, DIMMER FLOOD, LONG A SMALL, SHARP SPOT THAT THROWS FAR. IT SETS LAMPRANGE, LAMPCONE, LAMPSTRENGTH, LAMPINTENSITY, LAMPHALFDISTANCE AND LAMPSPILL. 20 IS THE LAMP AS BUILT, 0 IS OFF. NOT IN A NETWORK GAME",
		LampAutoByRangeCommand
	);

	ConsoleCommand::Make
	(
		"LAMPCONE",
		"HOW WIDE THE SHOULDER LAMP'S LIGHT IS: INSIDE THEN OUTSIDE, AS COSINES. 0.98 0.94 IS AS BUILT. SMALLER IS WIDER. THE PAINTED SPOT, OTHER MARINES' LAMPS AND THEIR BEAMS IN THE AIR FOLLOW IT. NOT IN A NETWORK GAME",
		LampConeCommand
	);

	ConsoleCommand::Make
	(
		"LAMPSPILL",
		"HOW STRONG THE FAINT SPILL AROUND THE SHOULDER LAMP'S BEAM IS, FROM 0 TO 0.5. 0.05 IS AS BUILT, 0 IS NO SPILL. THE PAINTED SPOT HAS IT TOO. NOT IN A NETWORK GAME",
		LampSpillCommand
	);

	ConsoleCommand::Make
	(
		"LAMPSHOULDER",
		"WHERE THE PAINTED LAMP'S CONE STARTS ON THE SCREEN: ACROSS THEN DOWN, EACH FROM -0.5 TO 1.5. 1 -0.1 IS AS BUILT. NOT IN A NETWORK GAME",
		LampShoulderCommand
	);

	ConsoleCommand::Make
	(
		"LAMPSPOTHALFDISTANCE",
		"HOW FAR AWAY THE PAINTED SPOT'S LIGHT HAS FALLEN TO HALF, IN MILLIMETRES, FROM 1000 TO 20000, OR 0 FOR NO FALL, AS BUILT. NOT IN A NETWORK GAME",
		LampSpotHalfDistanceCommand
	);

	ConsoleCommand::Make
	(
		"SHADOWAMBIENT",
		"WHETHER THE MAP'S LIGHTS THAT SHOW NO CORONA CAST SHADOWS: ON OR OFF. ON ITS OWN, SWITCHES IT",
		ShadowAmbientCommand
	);

	// A player's setting too, there for everyone and on by default, so that a player can switch it off to compare. See new_dynamic_collisions.h.
	ConsoleCommand::Make
	(
		"NEWDYNAMICCOLLISIONS",
		"WHETHER A SLIDE ALONG A WALL GOES ON AT ANY FRAME RATE: ON OR OFF. OFF MEETS WALLS AS IN 1999. ON ITS OWN, SWITCHES IT",
		NewDynamicCollisionsCommand
	);

	// A player's setting too, there for everyone, so that a player can put 1999's aliens back to compare. See floor_is_lava.h. (#109)
	ConsoleCommand::Make
	(
		"FLOORISLAVA",
		"WHETHER ALIENS CLIMB WALLS AND CEILINGS TO REACH YOU: ON OR OFF. OFF MOVES THEM AS IN 1999. ON ITS OWN, SWITCHES IT. FROM THE NEXT LEVEL",
		FloorIsLavaCommand
	);

	// A test build's look, there for everyone, as it only changes how this machine draws AvPx's water (added 2026-12-05 for the AvP port). See d3d_render.cpp
	ConsoleCommand::Make
	(
		"WATERWIRE",
		"WHETHER AVPX'S WATER IS DRAWN AS ITS TRIANGLES' LINES, TO SEE ITS WAVES' SHAPE: ON OR OFF. ON ITS OWN, SWITCHES IT",
		WaterWireCommand
	);

	// The wind on AvPx's water, for a look before the level file carries one; for everyone, as it only changes how this machine draws the water
	// (added 2026-12-05 for the AvP port). See d3d_render.cpp
	ConsoleCommand::Make
	(
		"WATERWIND",
		"THE WIND ON AVPX'S WATER: THE WAY IT BLOWS TOWARD, 0 TO 359, ITS STRENGTH, 0 TO 100, AND ITS SEA'S SIZE, 0 TO 1000 (ITS HIGHEST RISE IN TENS OF "
		"UNITS AT STRENGTH 100; 0 AS IT WAS), LIKE 90 50 200; OR OFF. ON ITS OWN, SAYS WHAT IT IS",
		WaterWindCommand
	);

	// The sun and the sky's look, from the console; a level can carry its own sun too (AVPXSUNS, sun_settings.h). For everyone, as they
	// only change how this machine draws the level (added 2026-12-05 for the AvP port). See avpx/game/weather-water/sun_light.h and d3d_render.cpp
	ConsoleCommand::Make
	(
		"SUN",
		"THE SUN, WHILE LIT PER PIXEL: WHERE IT STANDS, 0 TO 359, HOW HIGH, 1 TO 90, ITS STRENGTH, 0 TO 300, THEN RED GREEN BLUE IF WANTED, "
		"LIKE 135 50 100; OR ON, OR OFF. ON ITS OWN, SAYS WHAT IT IS",
		SunCommand
	);
	ConsoleCommand::Make
	(
		"SUNTIME",
		"THE SUN BY THE CLOCK: THE HOUR (OR HOUR:MINUTES) AND THE LATITUDE 0 TO 90 (S AFTER IT FOR SOUTH), LIKE 15 32 OR 7:30 32S. "
		"NORTH IS +Z. A TIME WITH THE SUN DOWN IS NIGHT",
		SunTimeCommand
	);
	ConsoleCommand::Make
	(
		"AIR",
		"THE AIR OF THE WORLD, WHICH COLOURS ITS SKY, SUN AND SUNSET: EARTH, DUST, ICE, METHANE, HELIUM, NEON OR ARGON; OR A SHIELD, BY ITS CARGO: "
		"SODIUM, POTASSIUM, BARIUM, LITHIUM, PLANETARY SHIELD (OR ITS OLD NAME PULSAR), COPPER, STRONTIUM, CAESIUM, INDIUM, CALCIUM, CE-YAG, "
		"SRAL-EU, RUBY, CDSE-QDOT, HAN-PURPLE, "
		"CHLOROPHYLL, C60-FULLERENE, TIO2-ZNO, LN-MOF, ZNS-PHOSPHOR, CSI-HFO2, INGAN-ITO, O-AIRGLOW, N2-AURORA, H-ALPHA, C2-SWAN, ALO-TRAIL, "
		"S2-FLAME, BORATE OR K-ALUM-CR",
		AirCommand
	);
	ConsoleCommand::Make("SUNSHOW", "ONE ARC FROM DAWN TO DUSK UNDER EVERY KIND OF STAR, THEN EVERY AIR: THE SECONDS A WHOLE DAY WOULD LAST, 10 TO 600, LIKE 24. OFF STOPS IT", SunShowCommand);
	ConsoleCommand::Make("PULSAR", "THE SUN IS A PULSAR UNDER A BLUE SHIELD: HOW MANY TIMES A MINUTE IT TURNS AND FLASHES, 1 TO 120, LIKE 20. OFF STOPS THE FLASHING", PulsarCommand);
	ConsoleCommand::Make("BLACKHOLE", "THE SUN IS A BLACK HOLE WITH ITS RING OF GAS, WHATEVER ITS COLOUR. OFF MAKES IT A STAR AGAIN", BlackHoleCommand);
	ConsoleCommand::Make
	(
		"LATTICE",
		"HOW THICK A SHIELDED WORLD'S LATTICE IS, IN HUNDREDTHS, 0 TO 300, LIKE 100: 100 PUTS THE WORLD 3.16 TIMES CLOSER TO ITS STAR, 200 TEN "
		"TIMES. OFF: AS THICK AS ITS CARGO CAN BEAR, OR WITH NO CARGO AS ITS STAR NEEDS, 200 FOR A STAR THAT IS ONLY A POINT (THE HOT "
		"ONES, A PULSAR), 100 FOR THE REST. MIRROR: A WHITE OVERCAST WITH NO DISC, AND MIRROR OFF ENDS IT",
		LatticeCommand
	);
	ConsoleCommand::Make
	(
		"DOTS",
		"HOW BIG THE DOTS OF A CDSE-QDOT LATTICE ARE, 0 TO 100, LIKE 50: 0 THE SMALLEST, A BLUE SKY (ABOUT 480 NANOMETRES), 100 THE "
		"LARGEST, A RED ONE (ABOUT 640). OFF: THE LATTICE'S OWN COLOURS",
		DotsCommand
	);
	ConsoleCommand::Make
	(
		"SUNDAY",
		"A DAY THAT RUNS BY ITSELF: THE SECONDS ONE DAY LASTS, 10 TO 86400, THEN THE LATITUDE 0 TO 90 IF WANTED, LIKE 60 OR 60 32. "
		"OFF STOPS THE SUN WHERE IT IS",
		SunDayCommand
	);
	ConsoleCommand::Make("SKY", "THE COLOUR BEHIND THE SKY: RED GREEN BLUE, 0 TO 255 EACH, LIKE 135 190 235; OR LEVEL", SkyCommand);
	ConsoleCommand::Make("SKYCLOUDS", "WHETHER THE SKY HAS ITS MOVING CLOUDS: ON, OFF, OR LEVEL FOR WHAT THE LEVEL HAS", SkyCloudsCommand);
	ConsoleCommand::Make("SKYSTARS", "WHETHER THE SKY HAS ITS STARS: ON, OFF, OR LEVEL FOR WHAT THE LEVEL HAS", SkyStarsCommand);

	// A test build's look, there for everyone, as it only changes how this machine draws the view in AvPx's water (added 2026-12-05 for the AvP port).
	// See underwater_view.h. The 1999 cheat with the same idea keeps its own name and its own menu
	ConsoleCommand::Make
	(
		"UNDERWATER",
		"WHETHER THE VIEW IS TINTED AND MOVES WHEN THE EYE IS IN AVPX'S WATER, OR A WAVE CROSSES IT: ON OR OFF. ON ITS OWN, SWITCHES IT",
		UnderwaterCommand
	);
	ConsoleCommand::Make
	(
		"UNDERWATERLINE",
		"WHETHER A BRIGHT LINE IS DRAWN ON THE WATER'S EDGE WHERE IT CROSSES THE EYE, FOR TEST RUNS: ON OR OFF. ON ITS OWN, SWITCHES IT",
		UnderwaterLineCommand
	);
	ConsoleCommand::Make
	(
		"UNDERWATERTONE",
		"THE COLOUR OF AVPX'S WATER WHEN THE EYE IS IN IT: TEXTURE, BEHIND OR TINT ON OR OFF; TINT R G B PERCENT; DISTANCE IN METRES. ALONE, SAYS THEM",
		UnderwaterToneCommand
	);

	// Only do anything with -dev, and they say so without it. See view_switches.h.
	ConsoleCommand::Make("RELIEFFLIP", "SWAPS WHICH OF BLACK AND WHITE IS THE POLYGON'S LEVEL IN A DEPTH MAP, LIVE", ReliefFlipCommand);
	ConsoleCommand::Make("TILTFLIP", "SWAPS BUMPS AND DENTS IN A NORMAL MAP, LIVE", TiltFlipCommand);
	ConsoleCommand::Make("SHADOWEVENGAP", "WHETHER A SHADOW STARTS THE SAME DISTANCE BEHIND EVERY PART OF ITS POLYGON: ON OR OFF. ON ITS OWN, SWITCHES IT", ShadowEvenGapCommand);
	ConsoleCommand::Make("RELIEFDEPTH", "HOW DEEP A DEPTH MAP GOES, AS A FRACTION OF A PICTURE'S WIDTH, FROM 0 TO 0.2", ReliefDepthCommand);
	ConsoleCommand::Make("PIXELGLOW", "HOW MUCH OF A LAMP'S LIGHT GOES ON TOP WITH NO TEXTURE, FROM 0 TO 1. 0.25 IS AS BUILT", PixelGlowCommand);
	ConsoleCommand::Make("PIXELCURVE", "HOW DEEP A LAMP'S DIM TONES GO PER PIXEL, FROM 0.25 TO 4. 1 IS AS BUILT, AND HIGHER IS DARKER", PixelCurveCommand);
	ConsoleCommand::Make("PIXELLEVEL", "HOW STRONG A LAMP'S LIGHT LOOKS PER PIXEL, FROM 0 TO 2. 1 IS AS BUILT", PixelLevelCommand);

	#ifndef AVP_DEBUG_VERSION 
	bool IsACheat = true;
	#else
	bool IsACheat = false;
	#endif
	
	// In a beta these are there for testers, without DebuggingCommandsActive, which would also stop saving, statistics and the next
	// level's unlock: see beta_build.h. The 11 commands.
	#ifndef AVP_DEBUG_VERSION // allow debug commands without -debug
	#ifndef AVP_DEBUG_FOR_FOX // allow debug commands without -debug
	if (DebuggingCommandsActive || BuildIdentity_IsABeta())
	#endif
	#endif
	{
		ConsoleCommand::Make
		(
			"GIVEALLWEAPONS",
			"BE CAREFUL WHAT YOU WISH FOR",
			GiveAllWeaponsCheat,
			IsACheat
		);

		/* KJL 14:51:09 29/03/98 - show commands */
		ConsoleCommand::Make
		(
			"SHOWFPS",
			"DISPLAY THE FRAMERATE",
			ShowFPS,
			IsACheat
		);

		ConsoleCommand::Make
		(
			"SHOWPOLYCOUNT",
			"DISPLAY NUMBER OF LANDSCAPE POLYS, AND NUMBER OF POLYS ACTUALLY RENDERED",
			ShowPolyCount,
			IsACheat
		);
		ConsoleCommand::Make
		(
			"LIGHT",
			"CREATE A LIGHT",
			MakeRotatingLight,
			IsACheat
		);
		ConsoleCommand :: Make
		(
			"GIMME_CHARGE",
			"GRANTS FULL FIELD CHARGE",
			GimmeCharge,
			IsACheat
		);
		ConsoleCommand :: Make
		(
			"ALIENBOT",
			"CREATES ALIEN BOT. SAME AS ANY OTHER ALIEN.",
			CastAlienBot,
			IsACheat
		);

		ConsoleCommand :: Make
		(
			"MARINEBOT",
			"CREATES MARINE BOT. SAME AS A GENERATED MARINE.",
			CastMarineBot,
			IsACheat
		);

		ConsoleCommand :: Make
		(
			"PREDOBOT",
			"CREATES PREDATOR BOT.",
			CastPredoBot,
			IsACheat
		);

		ConsoleCommand :: Make
		(
			"PREDALIENBOT",
			"CREATES PREDATOR ALIEN BOT.",
			CastPredAlienBot,
			IsACheat
		);

		ConsoleCommand :: Make
		(
			"PRAETORIANBOT",
			"CREATES PRAETORIAN GUARD BOT.",
			CastPraetorianBot,
			IsACheat
		);

		ConsoleCommand :: Make
		(
			"XENOBORG",
			"THEY'RE ALL BOTS ANYWAY...",
			CastXenoborg,
			IsACheat
		);


	}

	#if CONSOLE_DEBUGGING_COMMANDS_ACTIVATED
	ConsoleCommand::Make
	(
		"SHOWENV",
		"DISPLAY THE ENVIRONMENT NAME",
		ShowEnvironment
	);

	ConsoleCommand::Make
	(
		"SHOWCOORDS",
		"DISPLAY THE PLAYERS CURRENT POSITION",
		ShowCoords
	);

	ConsoleCommand::Make
	(
		"SHOWMODULE",
		"DISPLAY THE PLAYERS CURRENT MODULE",
		ShowModule
	);

	ConsoleCommand::Make
	(
		"SHOWTARGET",
		"DISPLAY THE CURRENT TARGET POSITION",
		ShowTarget
	);

	ConsoleCommand::Make
	(
		"SHOWNETWORKING",
		"DISPLAY NETWORKING DEBUG TEXT",
		ShowNetworking
	);
	
	ConsoleCommand::Make
	(
		"SHOWDYNAMICS",
		"DISPLAY DYNAMICS DEBUG TEXT",
		ShowDynamics
	);

	ConsoleCommand::Make
	(
		"SHOWGUNPOS",
		"DISPLAY GUN OFFSET COORDS",
		ShowGunPos
	);

	ConsoleCommand::Make
	(
		"SHOWTEARS",
		"MAKE TEARS AND LINKING ERRORS APPEAR BRIGHT GREEN",
		ShowTears
	);

	ConsoleCommand::Make
	(
		"SHOWSOUNDS",
		"DISPLAY NUMBER OF ACTIVE SOUNDS",
		ShowSounds
	);


	#if 1
	ConsoleCommand::Make
	(
		"GUNX",
		"CHANGE POSITION",
		GunX
	);
	ConsoleCommand::Make
	(
		"GUNY",
		"CHANGE POSITION",
		GunY
	);
	ConsoleCommand::Make
	(
		"GUNZ",
		"CHANGE POSITION",
		GunZ
	);
	ConsoleCommand::Make
	(
		"DUCKBOT",
		"MAKE A RUBBER DUCK",
		CreateRubberDuckBot
	);

	ConsoleCommand::Make
	(
		"FORCEASSERTIONFAILURE",
		"MAKE AN ASSERTION FIRE, EXITING THE GAME",
		ForceAssertionFailure
	);
	#endif

	ConsoleCommand::Make
	(
		"RESTARTMULTIPLAYER",
		"RESTARTS A NETWORK GAME FROM SCRATCH",
		RestartMultiplayer
	);
	ConsoleCommand::Make
	(
		"PAINTBALL",
		"TOGGLES PAINTBALLMODE ON/OFF",
		TogglePaintBallMode
	);

	ConsoleCommand::Make
	(
		"BUG",
		"ADD A BUG REPORT TO CONSOLELOG.TXT",
		OutputBugReportToConsoleLogfile
	);
	ConsoleCommand::Make
	(
		"REMOVEDECALS",
		"DELETES ALL PRE-DECALS",
		RemoveAllFixedDecals
	);
	
	ConsoleCommand::Make
	(
		"TURN3DSOUNDHARDWAREOFF",
		"DEACTIVATES 3D SOUND IN HARDWARE",
		PlatDontUse3DSoundHW
	);
	ConsoleCommand::Make
	(
		"TURN3DSOUNDHARDWAREON",
		"ACTIVATES 3D SOUND IN HARDWARE",
		PlatUse3DSoundHW
	);

	ConsoleCommand::Make
	(
		"NETGAME_INDIVIDUAL",
		"CHANGE NETWORK GAME TYPE",
		ChangeNetGameType_Individual
	);
	ConsoleCommand::Make
	(
		"NETGAME_COOP",
		"CHANGE NETWORK GAME TYPE",
		ChangeNetGameType_Coop
	);
	ConsoleCommand::Make
	(
		"NETGAME_LASTMANSTANDING",
		"CHANGE NETWORK GAME TYPE",
		ChangeNetGameType_LastManStanding
	);
	ConsoleCommand::Make
	(
		"NETGAME_PREDATORTAG",
		"CHANGE NETWORK GAME TYPE",
		ChangeNetGameType_PredatorTag
	);


	ConsoleCommand::Make
	(
		"TRIGGER_PLOT_FMV",
		"",
		StartTriggerPlotFMV
	);

	
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_GENERAL",
		"Become a general marine (can use all weapons)",
		ChangeToSpecialist_General
	);
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_PULSERIFLE",
		"Become a pulserifle marine",
		ChangeToSpecialist_PulseRifle
	);
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_SMARTGUN",
		"Become a smartgun marine",
		ChangeToSpecialist_Smartgun
	);
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_FLAMER",
		"Become a flamethrower marine",
		ChangeToSpecialist_Flamer
	);
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_SADAR",
		"Become a sadar marine",
		ChangeToSpecialist_Sadar
	);
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_GRENADELAUNCHER",
		"Become a grenade launcher marine",
		ChangeToSpecialist_GrenadeLauncher
	);
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_MINIGUN",
		"Become a minigun marine",
		ChangeToSpecialist_Minigun
	);
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_SD",
		"Become an SD marine",
		ChangeToSpecialist_Frisbee
	);
	ConsoleCommand::Make
	(
		"SPECIALISTMARINE_PISTOLS",
		"Become a pistol marine",
		ChangeToSpecialist_Pistols
	);
	ConsoleCommand::Make
	(
		"COMPLETE_LEVEL",
		"",
		CompleteLevel
	);
	#endif
	/* KJL 15:52:41 29/03/98 - version info */
	ConsoleCommand::Make
	(
		"VERSION",
		"",
		GiveVersionDetails
	);

	ConsoleCommand::Make
	(
		"SAY",
		"BROADCAST MESSAGE",
		DoMultiplayerSay
	);

	ConsoleCommand::Make
	(
		"SAY_SPECIES",
		"BROADCAST MESSAGE",
		DoMultiplayerSaySpecies
	);
 	ConsoleCommand::Make
	(
		"CDSTOP",
		"STOP THE CD PLAYING",
		CDCommand_Stop
	);

	ConsoleCommand::Make
	(
		"CDPLAY",
		"SELECT A TRACK TO PLAY",
		CDCommand_Play
	);
	ConsoleCommand::Make
	(
		"CDPLAYLOOP",
		"SELECT A TRACK TO PLAY LOOPED",
		CDCommand_PlayLoop
	);
	
	ConsoleCommand::Make
	(
		"CDVOLUME",
		"SELECT SOUND LEVEL 0 TO 127",
		CDCommand_Volume
	);
	ConsoleCommand::Make
	(
		"ID_PLAYER",
		"Get name of player nearest centre of screen",
		ShowNearestPlayersName
	);
	ConsoleCommand::Make
	(
		"SHOW_SCORE",
		"Show frag table",
		ShowMultiplayerScores
	);

	ConsoleCommand::Make
	(
		"DETAIL_LEVEL_MAX",
		"",
		SetToDefaultDetailLevels
	);
	
	ConsoleCommand::Make
	(
		"DETAIL_LEVEL_MIN",
		"",
		SetToMinimalDetailLevels
	);

	ConsoleCommand::Make
	(
		"SCREENSHOT",
		"",
		ScreenShot
	);
	
	ConsoleCommand::Make
	(
		"QUICKSAVE",
		"",
		QuickSave
	);
	ConsoleCommand::Make
	(
		"QUICKLOAD",
		"",
		QuickLoad
	);
	ConsoleCommand::Make
	(
		"SAVE",
		"Save game to slot 1-8",
		ConsoleCommandSave
	);
	ConsoleCommand::Make
	(
		"LOAD",
		"Load game from slot 1-8",
		ConsoleCommandLoad
	);
	ConsoleCommand::Make
	(
		"SAVESLEFT",
		"",
		DisplaySavesLeft
	);
}
