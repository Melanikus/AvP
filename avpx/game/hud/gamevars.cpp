/* KJL 11:10:15 28/01/98 - 

	This file contains game-specific console variables
	
 */
// Modified 2026-11-07 for the AvP port:
//   the 8 debug variables are there in a beta, for testers (see beta_build.h), and TIMESCALE is refused in a network game
//#include "reentrant_queue.h"
#include "3dc.h"
#include "build_identity.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "davehook.h"
#include "r2base.h"
	// hooks to R2 code

#include "gadget.h"
	// hooks to gadgets code

#include "daemon.h"
	// hooks to daemon code

#include "reentrant_queue.h"
#include "console_variable.hpp"
#include "console_command.hpp"
#include "equipment.h"
#include "pldnet.h"
#include "menus.h"

/* KJL 11:48:45 28/01/98 - used to scale NormalFrameTime, so the game can be slowed down */
extern int TimeScale;

// For a console variable that a network game refuses
static bool GameVars_InANetworkGame(void)
{
	return AvP.Network != I_No_Network;
}
// Defined in d3d_hud.cpp: how big the motion tracker is drawn, in fixed point; the console variable of that name can change it.
extern int MotionTrackerScale;
// Defined in view.cpp: how strongly the player's view leans, in fixed point: 1 times ONE_FIXED, 3 for the alien.
extern int LeanScale;

// Defined in pmove.cpp: not 0 when the crouch key switches crouching on and off instead of crouching while it is held.
extern int CrouchIsToggleKey;
// Defined in kshape.cpp: how much a cloaked body shows.
extern int CloakingMode;
// Defined in consolelog.cpp: not 0 when the console's text is copied to a log file.
extern int LogConsoleTextToFile;

// Defined in dynamics.cpp: not 0 when gravity pulls along one direction everywhere (down), and not towards a place.
extern int PlanarGravity;


// Defined in hmodel.cpp: how detailed models are drawn, in fixed point.
extern int GlobalLevelOfDetail_Hierarchical;
// Defined in the platform input code: not 0 when the joystick is switched on.
extern int JoystickEnabled;

// Defined in kshape.cpp: the red of the level's cloud colour, 0 to 255; SkyColour_G and SkyColour_B are the green and the blue.
extern int SkyColour_R;
// Defined in kshape.cpp: the green of the level's cloud colour, 0 to 255.
extern int SkyColour_G;
// Defined in kshape.cpp: the blue of the level's cloud colour, 0 to 255.
extern int SkyColour_B;

// Not 0 while the company logos are drawn; the console variable of that name sets it.
extern int DrawCompanyLogos;

// Defined in object_setup.cpp: when it is not negative, the number every quantum object takes for its random place instead of a die roll.
extern int QuantumObjectDieRollOveride;

// Defined in d3d_render.cpp: 0 off, 1 the level, 2 the objects, 3 everything drawn as lines.
extern int WireFrameMode;
// Defined in view.cpp: what every light is multiplied by, 1 (ONE_FIXED) as built.
extern int LightScale;

// How fast the motion tracker's scan line moves, in fixed point; the console variable of that name sets it.
extern int MotionTrackerSpeed; 
// How loud the motion tracker's wheeps are, in fixed point; the console variable of that name sets it.
extern int MotionTrackerVolume;

// Defined in kshape.cpp: not 0 when every corner is drawn at full light, not by the lights.
extern int DrawFullBright;

// ChangeToMarine: Defined in player.cpp: makes the player a marine.
extern void ChangeToMarine();
// ChangeToAlien: Defined in player.cpp: makes the player an alien.
extern void ChangeToAlien();
// ChangeToPredator: Defined in player.cpp: makes the player a predator.
extern void ChangeToPredator();

// Defined in bh_agun.cpp: how far a shot of a sentry gun can stray from where it points, in degrees each way.
extern int SentrygunSpread;
// Not 0 when the game plays sounds; the console variable of that name sets it.
int PlaySounds;
// Not 0 when sounds change pitch as their source moves; the console variable of that name sets it.
int DopplerShiftIsOn;

// Defined in pldghost.cpp: not 0 when other players' places are worked out ahead from their last speed in a network game.
extern int UseExtrapolation;

// Defined in game_commands.cpp: not 0 while the console's debugging commands are switched on.
extern int DebuggingCommandsActive;

// Defined in inventory.cpp: not 0 when the game changes the player's weapon by itself when it runs out of rounds.
extern int AutoWeaponChangeOn;

// CreateGameSpecificConsoleVariables: Makes the game's own console variables and gives each its start value; the debugging ones are made only when the debugging commands are on or the build is a beta. game.cpp calls it when a game starts, after DAVEHOOK_Init.
void CreateGameSpecificConsoleVariables(void)
{
	TimeScale = 65536;
	if (AvP.PlayerType==I_Alien)
	{
		LeanScale=ONE_FIXED*3;
	}
	else
	{
		LeanScale=ONE_FIXED;
	}
	CrouchIsToggleKey = 0;
	CloakingMode=0;
	LogConsoleTextToFile=0;
	JoystickEnabled=0;
	GlobalLevelOfDetail_Hierarchical = ONE_FIXED;
	DrawCompanyLogos=0;
	LightScale = ONE_FIXED;
	DopplerShiftIsOn=1;
	PlaySounds=1;
	DrawFullBright=0;

	#ifndef AVP_DEBUG_VERSION // allow debug commands without -debug
	bool IsACheat = false;
	#else
	bool IsACheat = false;
	#endif

	// In a beta these are there for testers, without DebuggingCommandsActive, which would also stop saving, statistics and the next
	// level's unlock: see beta_build.h. The 8 variables.
	#ifndef AVP_DEBUG_VERSION // allow debug commands without -debug
	#ifndef AVP_DEBUG_FOR_FOX // allow debug commands without -debug
	if (DebuggingCommandsActive || BuildIdentity_IsABeta())
	#endif
	#endif
	{
		// The game's speed. Refused in a network game: the host sets everyone's speed as the game starts, and one machine going faster or
		// slower than the rest would break the game for the others.
		ConsoleVariable *const timeScale = ConsoleVariable :: MakeSimpleConsoleVariable_FixP
		(
			TimeScale, // int& Value_ToUse,
			"TIMESCALE", // ProjChar* pProjCh_ToUse,
			"1.0 IS NORMAL", // ProjChar* pProjCh_Description_ToUse
			655, // int MinVal_New,
			65536*4, // int MaxVal_New
			IsACheat
		);
		timeScale -> RefuseWhen(GameVars_InANetworkGame, "NO TIMESCALE IN MULTIPLAYER MODE");
		ConsoleVariable :: MakeSimpleConsoleVariable_FixP
		(
			LeanScale, // int& Value_ToUse,
			"LEANSCALE", // ProjChar* pProjCh_ToUse,
			"1.0 IS DEFAULT, HIGHER MEANS MORE TILT", // ProjChar* pProjCh_Description_ToUse
			0, // int MinVal_New,
			65536*10,  // int MaxVal_New
			IsACheat
		);

		ConsoleVariable :: MakeSimpleConsoleVariable_Int
		(
			WireFrameMode, // int& Value_ToUse,
			"WIREFRAMEMODE", // ProjChar* pProjCh_ToUse,
			"0 = OFF, 1 = ENVIRONMENT, 2 = OBJECTS, 3 = EVERYTHING", // ProjChar* pProjCh_Description_ToUse
			 0, // int MinVal_New,
			 3, // int MaxVal_New
			IsACheat
		);
		ConsoleVariable :: MakeSimpleConsoleVariable_Int
		(
			(int&)DopplerShiftIsOn, // int& Value_ToUse,
			"DOPPLERSHIFT", // ProjChar* pProjCh_ToUse,
			"", // ProjChar* pProjCh_Description_ToUse
			 0, // int MinVal_New,
			 1, // int MaxVal_New
			IsACheat
		);
		ConsoleVariable :: MakeSimpleConsoleVariable_Int
		(
			SkyColour_R, // int& Value_ToUse,
			"SKY_RED", // ProjChar* pProjCh_ToUse,
			"SET RED COMPONENT OF SKY COLOUR", // ProjChar* pProjCh_Description_ToUse
			0, // int MinVal_New,
			255,  // int MaxVal_New
			IsACheat
		);

		ConsoleVariable :: MakeSimpleConsoleVariable_Int
		(
			SkyColour_G, // int& Value_ToUse,
			"SKY_GREEN", // ProjChar* pProjCh_ToUse,
			"SET GREEN COMPONENT OF SKY COLOUR", // ProjChar* pProjCh_Description_ToUse
			0, // int MinVal_New,
			255,  // int MaxVal_New
			IsACheat
		);

		ConsoleVariable :: MakeSimpleConsoleVariable_Int
		(
			SkyColour_B, // int& Value_ToUse,
			"SKY_BLUE", // ProjChar* pProjCh_ToUse,
			"SET BLUE COMPONENT OF SKY COLOUR", // ProjChar* pProjCh_Description_ToUse
			0, // int MinVal_New,
			255,  // int MaxVal_New
			IsACheat
		);
		ConsoleVariable :: MakeSimpleConsoleVariable_FixP
		(
			MotionTrackerSpeed, // int& Value_ToUse,
			"MOTIONTRACKERSPEED", // ProjChar* pProjCh_ToUse,
			"1.0 IS NORMAL", // ProjChar* pProjCh_Description_ToUse
			0, // int MinVal_New,
			65536*16, // int MaxVal_New
			IsACheat
		);
	}

	#if CONSOLE_DEBUGGING_COMMANDS_ACTIVATED
	ConsoleVariable :: MakeSimpleConsoleVariable_FixP
	(
		MotionTrackerScale, // int& Value_ToUse,
		"MOTIONTRACKERSCALE", // ProjChar* pProjCh_ToUse,
		"1.0 IS FULL SIZE", // ProjChar* pProjCh_Description_ToUse
		26214, // int MinVal_New,
		655360  // int MaxVal_New
	);



	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		CloakingMode, // int& Value_ToUse,
		"CLOAKINGMODE", // ProjChar* pProjCh_ToUse,
		"0 MEANS TRANSLUCENCY WAVES, 1 MEANS SPECKLED", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		LogConsoleTextToFile, // int& Value_ToUse,
		"LOGCONSOLE", // ProjChar* pProjCh_ToUse,
		"ENABLE/DISABLE LOGGING CONSOLE TEXT TO FILE", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		JoystickEnabled, // int& Value_ToUse,
		"JOYSTICKENABLED", // ProjChar* pProjCh_ToUse,
		"ENABLE/DISABLE JOYSTICK", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		PlanarGravity,
		"PLANARGRAVITY",
		"",
		0,
		1
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		DrawCompanyLogos,
		"DRAW_LOGOS",
		"",
		0,
		1
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_FixP
	(
		GlobalLevelOfDetail_Hierarchical, // int& Value_ToUse,
		"LOD_HIERARCHICAL", // ProjChar* pProjCh_ToUse,
		"1.0 IS NORMAL, 0 MEANS ALWAYS USE MOST DETAILED LEVEL, HIGHER NUMBERS MEAN LOWER DETAIL MODELS ARE USED AT CLOSER DISTANCES", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536*100 // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_FixP
	(
		LightScale, // int& Value_ToUse,
		"LIGHTSCALE", // ProjChar* pProjCh_ToUse,
		"1.0 IS NORMAL", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536*100 // int MaxVal_New
	);



	
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		QuantumObjectDieRollOveride, // int& Value_ToUse,
		"QUANTUM_ROLL", // ProjChar* pProjCh_ToUse,
		"FORCE QUANTUM OBJECT DIE ROLL (-1 MEANS DON'T FORCE ROLL)", // ProjChar* pProjCh_Description_ToUse
		 -1, // int MinVal_New,
		 65535 // int MaxVal_New
	);

	ConsoleCommand :: Make
	(
		"MORPH_ALIEN",
		"BECOME AN ALIEN",
		ChangeToAlien
	);
	ConsoleCommand :: Make
	(
		"MORPH_MARINE",
		"BECOME A MARINE",
		ChangeToMarine
	);
	ConsoleCommand :: Make
	(
		"MORPH_PREDATOR",
		"BECOME A PREDATOR",
		ChangeToPredator
	);

	//various network scoring options
	
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		netGameData.baseKillValue, // int& Value_ToUse,
		"NETSCORE_BASEKILLVALUE", // ProjChar* pProjCh_ToUse,
		"SET BASE VALUE FOR KILL/SUICIDE", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 255 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		netGameData.characterKillValues[NGCT_Marine], // int& Value_ToUse,
		"NETSCORE_MARINEVALUE", // ProjChar* pProjCh_ToUse,
		"SET RELATIVE VALUE OF MARINE", // ProjChar* pProjCh_Description_ToUse
		 1, // int MinVal_New,
		 255 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		netGameData.characterKillValues[NGCT_Predator], // int& Value_ToUse,
		"NETSCORE_PREDATORVALUE", // ProjChar* pProjCh_ToUse,
		"SET RELATIVE VALUE OF PREDATOR", // ProjChar* pProjCh_Description_ToUse
		 1, // int MinVal_New,
		 255 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		netGameData.characterKillValues[NGCT_Alien], // int& Value_ToUse,
		"NETSCORE_ALIENVALUE", // ProjChar* pProjCh_ToUse,
		"SET RELATIVE VALUE OF ALIEN", // ProjChar* pProjCh_Description_ToUse
		 1, // int MinVal_New,
		 255 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		netGameData.useDynamicScoring, // int& Value_ToUse,
		"NETSCORE_USEDYNAMICSCORING", // ProjChar* pProjCh_ToUse,
		"TURN DYNAMIC SCORING ON AND OFF", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 1 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		netGameData.useCharacterKillValues, // int& Value_ToUse,
		"NETSCORE_USECHARVALUES", // ProjChar* pProjCh_ToUse,
		"TURN RELATIVE SCORES FOR CHARACTER TYPES ON AND OFF", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 1 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		netGameData.invulnerableTime, // int& Value_ToUse,
		"NETSTAT_INVULNERABLETIME", // ProjChar* pProjCh_ToUse,
		"SET INVULNERABILITY TIME AFTER RESPAWN (IN SECONDS)", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 255 // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		(int&)AvP.Difficulty, // int& Value_ToUse,
		"DIFFICULTY", // ProjChar* pProjCh_ToUse,
		"SET DIFFICULTY LEVEL (WILL REQUIRE LEVEL RESTART)", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 2 // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		(int&)netGameData.sendDecals, // int& Value_ToUse,
		"NETOPTION_SENDDECALS", // ProjChar* pProjCh_ToUse,
		"SHOULD DECALS BE SENT ACROSS THE NETWORK?", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 1 // int MaxVal_New
	);
	
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		(int&)SentrygunSpread, // int& Value_ToUse,
		"SENTRYGUN_SPREAD", // ProjChar* pProjCh_ToUse,
		"Angle in degrees for random deviation in direction", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 360 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		(int&)PlaySounds, // int& Value_ToUse,
		"PLAYSOUNDS", // ProjChar* pProjCh_ToUse,
		"", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 1 // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		(int&)DrawFullBright, // int& Value_ToUse,
		"DRAWFULLBRIGHT", // ProjChar* pProjCh_ToUse,
		"", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 1 // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_FixP
	(
		netGameData.sendFrequency, // int& Value_ToUse,
		"NETSENDFREQUENCY", // ProjChar* pProjCh_ToUse,
		"0 MEANS SEND EVERY FRAME", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536 // int MaxVal_New
	);
	#endif
/*
	MakeSimpleConsoleVariable_Int
	(
		bEnableTextprint, // int& Value_ToUse,
		"TEXT", // ProjChar* pProjCh_ToUse,
		"(ENABLE/DISABLE DIAGNOSTIC TEXT)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1  // int MaxVal_New
	);
*/

	ConsoleVariable :: MakeSimpleConsoleVariable_FixP
	(
		MotionTrackerVolume, // int& Value_ToUse,
		"MOTIONTRACKERVOLUME", // ProjChar* pProjCh_ToUse,
		"1.0 IS NORMAL", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		(int&)UseExtrapolation, // int& Value_ToUse,
		"EXTRAPOLATE_MOVEMENT", // ProjChar* pProjCh_ToUse,
		"TURN EXTRAPOLATION FOR MOVEMENT OF NETWORK OPPONENTS ON AND OFF", // ProjChar* pProjCh_Description_ToUse
		 0, // int MinVal_New,
		 1 // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		CrouchIsToggleKey, // int& Value_ToUse,
		"CROUCHMODE", // ProjChar* pProjCh_ToUse,
		"0 MEANS HOLD DOWN MODE, 1 MEANS TOGGLE MODE", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		AutoWeaponChangeOn,
		"AUTOWEAPONCHANGE",
		"SET TO 0 IF YOU DON'T WANT TO CHANGE TO NEWLY GAINED WEAPONS AUTOMATICALLY. OTHERWISE SET TO 1.",
		0,
		1
	);
	

}
