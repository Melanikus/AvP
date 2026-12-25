// Modified 2026-12-01 for the AvP port:
//   an alien's tooth whose shape isn't loaded is said in the log (and drawn as nothing, by AddShape)
// Modified 2026-11-06 for the AvP port:
//   the ghost of an alien lying in wait doesn't show on the motion tracker, as the real one doesn't;
//   a campaign with everyone dead shows the failed level screen, as single player does
/*KJL****************************************************************************************
*                                         	hud.c                                           *
****************************************************************************************KJL*/
// AvP port by Barry Duncan.
// Modified 2026-11-06 for the AvP port:
//   a gun can draw its own ammunition panel in place of the usual one
//   the number of rounds climbs at the same speed at any frame rate (see hud_rounds_number.h), and the
//   pulse rifle's digits can ask what it says, so that they climb with it
// Modified 2026-11-03 for the AvP port:
//   angles read from a save file are kept between 0 and 4095 before a sine or cosine lookup, and the
//   zoom-level search stops at the last zoom level
// Modified 2026-11-05 for the AvP port:
//   an Observer's world isn't drawn as if it were the gun
//   a Hudson run has no messages on the screen, because they would be in its pictures
//   asks for the marine's shoulder lamp on each frame of the game, and tells it where he's looking
// Modified 2026-11-06 for the AvP port:
//   a gun can say not to draw it, and draw over the screen. See weapon_hooks.h
// Modified 2026-11-08 for the AvP port:
//   every frame asks how big the HUD is drawn, so a new screen size or HUD size shows at once, and the Predator's symbols are drawn at
//   that size (see hud_scale.h). Reported by Bobblen; follows Bobblen's avp-forever (commit a53f482), rewritten
//   restarting a level forgets the target the sight had locked, as starting one does (ReInitHUD)
//   RequestFadeToBlackLevel is no longer set here: the xenoborg morph room, the only thing that read it, is taken out (#135)


/*
	functions for drawing the HUD, processing sounds and
	Marine Hud contains the information for drawing stuff to the
	HUD. MarineWeaponHud contains he various information needed
	to copy Weapon data into the HUD
*/
#include "3dc.h"
#include "weapon_hooks.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "compiled_shapes.h"
#include "huddefs.h"
#include "dynblock.h"
#include "weapons.h"
#include "psnd.h"
#include "psndplat.h"
#include "dynamics.h"
#include "particle.h"
#include "gadget.h"
#include "lighting.h"
#include "d3d_hud.h"
#include "frustum.h"
#include "pldghost.h"
#include "bh_ais.h"
#include "bh_alien.h"
#include "d3d_render.h"
#include "io.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "input.h"
#include "vision.h"
#include "bonusabilities.h"
#include "menus.h"
#include "showcmds.h"
#include "game_statistics.h"
#include "psndplat.h"
#include "pldnet.h"
#include "user_profile.h"
#include "player.h"
#include "language.h"
#include "tables.h"
#include "assert.h"
#include "shoulder_lamp.h"
#include "los.h"
#include "hud_rounds_number.h"
#include "hud_scale.h"

#define DO_PREDATOR_OVERLAY FALSE
#define DO_ALIEN_OVERLAY FALSE

/*KJL****************************************************************************************
*  										G L O B A L S 	            					    *
****************************************************************************************KJL*/

#include "RenderList.h"
#include "hudson.h"
// Defined in d3d_render.cpp: true while the gun's and the hands' polygons are being drawn (they go on the weapon list).
extern bool gunLayer;

// Defined in map.cpp: the display block of the player's own body, which the HUD reads the player's place and strategy block from.
extern DISPLAYBLOCK* Player;
// Defined in object.cpp: how many display blocks are in the active block list.
extern int NumActiveBlocks;
// Defined in object.cpp: the display blocks of everything that is active in the level.
extern DISPLAYBLOCK *ActiveBlockList[];
// Defined in view.cpp: how many display blocks are in the list of those in view this frame.
extern int NumOnScreenBlocks;
// Defined in view.cpp: the display blocks that are in view this frame.
extern DISPLAYBLOCK *OnScreenBlockList[];
// Defined in strategy_def.cpp: how many strategy blocks are in the active list.
extern int NumActiveStBlocks;
// Defined in strategy_def.cpp: the strategy blocks of everything that is active in the level; the motion tracker and the predator's threat display go through it.
extern STRATEGYBLOCK *ActiveStBlockList[maxstblocks];
// Defined in vdb.cpp: the size of the screen (SDB_Width and SDB_Height) and where the view sits on it.
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;
// Defined in view.cpp: the view being drawn.
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;
// Defined in openal_audio.cpp: the sounds that are playing, which the HUD looks in to see whether its own sound still plays.
extern ACTIVESOUNDSAMPLE ActiveSounds[];
// Defined in targeting.cpp: how far down the smart-targeting sight is on the screen, in fixed point; SmartTargetSightX is how far across.
extern fixed_t SmartTargetSightX, SmartTargetSightY;
// Defined in targeting.cpp: not 0 while the smart-targeting sight is following an object.
extern char CurrentlySmartTargetingObject;
// Defined in targeting.cpp: the object the smart-targeting sight follows now, or 0.
extern DISPLAYBLOCK *SmartTarget_Object;
// Defined in targeting.cpp: the object it followed the frame before, so that a new one can be noticed.
extern DISPLAYBLOCK *Old_SmartTarget_Object;
// Defined in weapons.cpp: which weapon of the alien is shown now (0 is the claws).
extern int Alien_Visible_Weapon;
// Defined in weapons.cpp: the model of the weapon the player holds, with its sections and animation.
extern HMODELCONTROLLER PlayersWeaponHModelController;

/* In 16.16 for smoothness. On-screen coords for the smart targeting system's sight */

// How far down the gun's muzzle sight is on the screen, in fixed point; GunMuzzleSightX is how far across. It moves towards where the gun points at the gun's aiming speed (AimGunSight).
fixed_t GunMuzzleSightX, GunMuzzleSightY;
/* In 16.16 for smoothness. On-screen coords indicating to where the gun's muzzle is pointing */

/* motion tracker info */
static int MTScanLineSize=MOTIONTRACKER_SMALLESTSCANLINESIZE;
// The size of the motion tracker's scan line on the frame before, so that a contact is blipped only on the frame the line passes it.
static int PreviousMTScanLineSize=MOTIONTRACKER_SMALLESTSCANLINESIZE;
// The time left before the motion tracker starts its next scan.
static int MTDelayBetweenScans=0;
// The blips the motion tracker shows this scan, up to MOTIONTRACKER_MAXBLIPS.
static BLIP_TYPE MotionTrackerBlips[MOTIONTRACKER_MAXBLIPS];
// How many of MotionTrackerBlips are in use.
static int NoOfMTBlips=0;
// The handle of the wheep the motion tracker plays when it finds something, or SOUND_NOACTIVEINDEX when none plays.
static int MTSoundHandle=SOUND_NOACTIVEINDEX;
// The handle of the sound the predator's sight plays (target found or locked), or SOUND_NOACTIVEINDEX when none plays.
int predHUDSoundHandle=SOUND_NOACTIVEINDEX;

// The number of rounds the screen shows for the primary weapon, which climbs to the real number after a reload instead of jumping.
static int HUD_PrimaryRounds;
// The number of rounds the screen shows for the secondary weapon, which climbs to the real number after a reload.
static int HUD_SecondaryRounds;
// The part of a frame's time not yet used up by climbing the primary rounds shown (HudRounds_Move).
static int HUD_PrimaryRoundsTimeLeftOver;
// The part of a frame's time not yet used up by climbing the secondary rounds shown.
static int HUD_SecondaryRoundsTimeLeftOver;
/* numerics buffer - the marine has more digits on his HUD than the other species */
char ValueOfHUDDigit[MAX_NO_OF_COMMON_HUD_DIGITS];


#define PREDATOR_LOCK_ON_TIME (ONE_FIXED*5/3)
#define PREDATOR_LOCK_ON_SPEED (3)
// How long the predator's sight has been locked on a target; it is 0 when it has no lock.
static int PredSight_LockOnTime;
// The angle the predator's sight's triangles have turned to, 0 to 4095 for a full turn.
static int PredSight_Angle;

// How far the alien's teeth have closed on its target, in fixed point: 0 open, ONE_FIXED shut.
int AlienTeethOffset;
// How far the alien's tongue is out, in fixed point.
int AlienTongueOffset;

// Not 0 while the company logos are drawn; the console variable of that name sets it.
int DrawCompanyLogos;
// How strong the company logos are drawn, in fixed point; vision.cpp sets it.
int LogosAlphaLevel;
// How strong the flash of being hurt is on the screen, which fades away each frame.
int PlayerDamagedOverlayIntensity;

// How much of the fade from black is left after a level has loaded, in fixed point.
int FadingGameInAfterLoading;

// How fast the motion tracker's scan line moves, in fixed point; the console variable of that name sets it.
int MotionTrackerSpeed = ONE_FIXED;
// How loud the motion tracker's wheeps are, in fixed point; the console variable of that name sets it.
int MotionTrackerVolume = ONE_FIXED;
#define MOTIONTRACKERVOLUME (MUL_FIXED(VOLUME_MAX,MotionTrackerVolume))

// Which of the predator's zoom levels (ZoomLevels) the player asked for.
int CameraZoomLevel;
// Defined in kshape.cpp: what the field of view is multiplied by: 1 for no zoom, smaller to zoom in.
extern float CameraZoomScale;
// Defined in view.cpp: true while the alien's jaw bite is being shown.
extern bool AlienBiteAttackInProgress;
// Not 0 while the predator's zoom is changing, when the scan lines are drawn over the screen.
static int DrawScanlineOverlay;
// How strong the zoom's scan lines are drawn, 0 to 1.
static float ScanlineLevel;


/*KJL****************************************************************************************
*                                    P R O T O T Y P E S	                                *
****************************************************************************************KJL*/
extern void SmartTarget(int speed,int projectile_speed);

// DrawScanlinesOverlay: Defined in d3d_render.cpp: draws the zoom's scan lines over the screen, finer and stronger as level grows.
extern void DrawScanlinesOverlay(float level);
// RenderThisDisplayblock: Defined in kzsort.cpp: draws one display block now.
extern void RenderThisDisplayblock(DISPLAYBLOCK *dbPtr);
// PlotFaceHugger: Defined in bh_facehugger.cpp: draws the facehugger that is on the player's face.
extern void PlotFaceHugger(STRATEGYBLOCK *sbPtr);
// GetBitingTarget: Defined in weapons.cpp: gives the strategy block the alien is biting, or 0.
extern STRATEGYBLOCK *GetBitingTarget(void);
// DisplayPredatorHealthAndEnergy: Draws the predator's columns of health symbols and of field charge and, for the speargun, its rounds (defined further down).
void DisplayPredatorHealthAndEnergy(void);
// InitHUD: Sets up the HUD of the player's species: the marine's, the predator's or the alien's (defined further down).
void InitHUD();
// InitMarineHUD: Sets up the marine's HUD: loads its pictures, clears the digits and puts the sights in the middle of the screen (defined further down).
static void InitMarineHUD();
// InitAlienHUD: Sets up the alien's HUD: loads its pictures and puts the teeth and tongue away (defined further down).
static void InitAlienHUD();
// DisplayHealthAndArmour: Draws the marine's or the alien's health and armour as numbers, rounded down while the player is hurt, from the starting values of the difficulty the game is on (defined further down).
static void DisplayHealthAndArmour(void);
// DisplayMarinesAmmo: Draws the marine's rounds and magazines for the weapon in hand, the number climbing to the real one after a reload; a weapon can draw its own panel instead (defined further down).
static void DisplayMarinesAmmo(void);
// DoMotionTracker: Runs the marine's motion tracker for a frame: draws it with its scan line and picks up the blips, wheeps for the nearest contact and shows its distance (defined further down).
static void DoMotionTracker(void);
// DoMotionTrackerBlips: Looks through the active strategy blocks for contacts the motion tracker's scan line passes this frame, makes a blip for each, and gives the distance of the nearest (defined further down).
static int DoMotionTrackerBlips(void);
// HandleMarineWeapon: Draws the marine's weapon in front of the view, with its muzzle flash, and moves the sights; a weapon can decide not to be drawn, or to draw over the HUD (defined further down).
static void HandleMarineWeapon(void);
// AimGunSight: Moves the gun's muzzle sight towards where the gun is aimed at the speed given, keeping it inside the weapon's bounds (defined further down).
static void AimGunSight(int aimingSpeed, TEMPLATE_WEAPON_DATA *twPtr);
// DrawMarineSights: Draws the marine's crosshair and, for a smart-targeting weapon, the smart-targeting box (red while it follows an object, green when not), unless the gun is not drawn (defined further down).
static void DrawMarineSights(void);
// DrawPredatorSights: Draws the predator's sights: the crosshair and the targeting triangles, with the sounds of finding and losing a target (defined further down).
static void DrawPredatorSights(void);
// DrawWristDisplay: Draws the plasma caster's charge on the predator's wrist (defined further down).
void DrawWristDisplay(void);
// DrawAlienTeeth: Draws the alien's teeth and tongue when it bites: they close on the target and open again as AlienTeethOffset moves (defined further down).
static void DrawAlienTeeth(void);
// RenderInsideAlienTongue: Defined in kshape.cpp: draws the inside of the alien's mouth, with its tongue offset by the amount given.
void RenderInsideAlienTongue(int offset);
// RenderPredatorTargetingSegment: Defined in kshape.cpp: draws one triangle of the predator's targeting sight at the angle theta and size scale, red when drawInRed is not 0.
void RenderPredatorTargetingSegment(int theta, int scale, int drawInRed);
// RenderBriefingText: Defined in menus.cpp: draws the level's briefing text, centred on the row centreY, with the brightness given.
void RenderBriefingText(int centreY, int brightness);
// GetLoadedShapeMSL: Defined in chunk_load.cpp: gives the number of the loaded shape called shapename, or below 0 if there is none.
int GetLoadedShapeMSL(char const * shapename);
void ShapeMissing_Say(char const * shapename);   // chunk_load.h
// D3D_PlayerDamagedOverlay: Defined in d3d_render.cpp: draws the flash of being hurt, as two turning layers of the effects picture over the screen, as strong as intensity.
extern void D3D_PlayerDamagedOverlay(int intensity);
// R_ClearZBuffer: Defined in d3_func.cpp: clears the depth buffer, so that what is drawn next, the weapon, goes in front of the world.
void R_ClearZBuffer();
// RenderPredatorPlasmaCasterCharge: Defined in kshape.cpp: draws the plasma caster's charge, as full as value, at worldOffsetPtr with the orientation orientationPtr.
void RenderPredatorPlasmaCasterCharge(int value, VECTORCH *worldOffsetPtr, MATRIXCH *orientationPtr);

// InitPredatorHUD: Sets up the predator's HUD: loads its pictures and sets up the grappling hook (defined further down).
static void InitPredatorHUD();
#if DO_PREDATOR_OVERLAY
// UpdatePredatorStatusValues: Works out the predator's health and armour as 0 to 45 steps for its symbols (defined further down).
static void UpdatePredatorStatusValues(void);
#endif
// HandlePredatorWeapon: Draws the predator's weapon and its muzzle flash in front of the view, and moves its sights and locks on a target (defined further down).
static void HandlePredatorWeapon(void);

// HandleAlienWeapon: Draws the alien's claws or tail with its muzzle flash, and moves its sights (defined further down).
static void HandleAlienWeapon(void);
#if DO_ALIEN_OVERLAY
// UpdateAlienStatusValues: Works out the alien's health as the digits of its HUD (defined further down).
static void UpdateAlienStatusValues(void);
#endif

// Fast2dMagnitude: Gives a quick guess of the length of the vector (dx, dy): the longer side plus a third of the shorter (defined further down).
int Fast2dMagnitude(int dx, int dy);

/*KJL****************************************************************************************
*                                     F U N C T I O N S	                                    *
****************************************************************************************KJL*/
void InitHUD(void)
{
	switch(AvP.PlayerType)
	{
		case I_Marine:
  	 		InitMarineHUD();
			break;
       	case I_Predator:
			InitPredatorHUD();
			break;
		case I_Alien:
			InitAlienHUD();
			break;

		default:
			LOCALASSERT(1==0);
			break;
	}
}

// InitMarineHUD: Sets up the marine's HUD: loads its pictures, clears the digits and puts the sights in the middle of the screen.
void InitMarineHUD(void)
{
	/*KJL****************************************************************************************
	* Okay. From now on everyone will call the fn below which loads and initialises ALL the gfx *
	* required for a marine, eg. weapons, motion tracker stuff, gun sights, et al.              *
	****************************************************************************************KJL*/
	PlatformSpecificInitMarineHUD();

	SmartTarget_Object = NULL;
	Old_SmartTarget_Object = NULL;

	for (int i = 0; i < MAX_NO_OF_COMMON_HUD_DIGITS; i++)
	{
		ValueOfHUDDigit[i] = 0;
	}

	/* Start the gun sight at the centre of the screen */
	/* SmartTargetSight in 16.16 coords, hence the shift up by 15 */
	SmartTargetSightX = (ScreenDescriptorBlock.SDB_Width<<15);
	SmartTargetSightY = (ScreenDescriptorBlock.SDB_Height<<15);

	GunMuzzleSightX = (ScreenDescriptorBlock.SDB_Width<<15);
	GunMuzzleSightY = (ScreenDescriptorBlock.SDB_Height<<15);

	HUD_PrimaryRounds = 0;
	HUD_SecondaryRounds = 0;
	HUD_PrimaryRoundsTimeLeftOver = 0;
	HUD_SecondaryRoundsTimeLeftOver = 0;
}


// InitAlienHUD: Sets up the alien's HUD: loads its pictures and puts the teeth and tongue away.
static void InitAlienHUD(void)
{
	PlatformSpecificInitAlienHUD();
	AlienTeethOffset = 0;
	AlienTongueOffset = 0;

	SmartTarget_Object = NULL;
	Old_SmartTarget_Object = NULL;
}

// ReInitHUD: Puts the HUD back as a level starts again: the teeth, the tongue, the sights, the rounds shown and the smart-targeting objects.
void ReInitHUD(void)
{
	/* KJL 14:21:33 17/11/98 - Alien */
	AlienTeethOffset = 0;
	AlienTongueOffset = 0;

	/* KJL 14:21:48 17/11/98 - Marine */
	/* Start the gun sight at the centre of the screen */
	/* SmartTargetSight in 16.16 coords, hence the shift up by 15 */
	SmartTargetSightX = (ScreenDescriptorBlock.SDB_Width<<15);
	SmartTargetSightY = (ScreenDescriptorBlock.SDB_Height<<15);

	GunMuzzleSightX = (ScreenDescriptorBlock.SDB_Width<<15);
	GunMuzzleSightY = (ScreenDescriptorBlock.SDB_Height<<15);

	HUD_PrimaryRounds = 0;
	HUD_SecondaryRounds = 0;
	HUD_PrimaryRoundsTimeLeftOver = 0;
	HUD_SecondaryRoundsTimeLeftOver = 0;

	// The target the sight had locked was something in the level as it was before the restart, and none of that is there any more.
	// Starting a level forgets it (InitMarineHUD and the others above); restarting one has to as well, before anything can aim at it.
	SmartTarget_Object = NULL;
	Old_SmartTarget_Object = NULL;

	/* KJL 14:21:54 17/11/98 - Predator */
	InitialiseGrapplingHook();
}

/* KJL 16:27:39 09/20/96 - routine which handles all HUD activity */
void MaintainHUD(void)
{
	PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	GLOBALASSERT(playerStatusPtr);

	// Before anything is drawn: if the screen's size or the player's HUD size has changed, the HUD is drawn at the new size from this frame
	HUD_FollowTheScreen(false);

	HandleParticleSystem();
	HandleDecalSystem();

	RenderGrapplingHook();

	// Asking from here means the shoulder lamp can only ever be drawn on a frame of the game itself: menus and films don't come through this function.
	ShoulderLamp_AskForThisFrame(AvP.PlayerType == I_Marine && playerStatusPtr->IsAlive);

	{
		// The lamp follows where he's looking. These are the view's three directions, as the world has them, and how far the camera has moved since the last frame, which says if he's been put somewhere new.
		MATRIXCH const &view = Global_VDB_Ptr->VDB_Mat;
		double const right[3] = { view.mat11 / 65536.0, view.mat21 / 65536.0, view.mat31 / 65536.0 };
		double const down[3] = { view.mat12 / 65536.0, view.mat22 / 65536.0, view.mat32 / 65536.0 };
		double const look[3] = { view.mat13 / 65536.0, view.mat23 / 65536.0, view.mat33 / 65536.0 };
		static VECTORCH cameraBefore = Global_VDB_Ptr->VDB_World;
		VECTORCH moved;

		moved.vx = Global_VDB_Ptr->VDB_World.vx - cameraBefore.vx;
		moved.vy = Global_VDB_Ptr->VDB_World.vy - cameraBefore.vy;
		moved.vz = Global_VDB_Ptr->VDB_World.vz - cameraBefore.vz;
		cameraBefore = Global_VDB_Ptr->VDB_World;

		ShoulderLamp_FollowTheView(look, right, down, (double)Approximate3dMagnitude(&moved), (double)NormalFrameTime / 65536.0);

		// WHERE ITS LIGHT LANDS (added 2026-12-21 for the AvP port; shoulder_lamp.h, ShoulderLamp_SetWhereItLands): the lamp's middle line, from the shoulder, to the
		// first thing it meets, by the game's own line of sight (los.cpp), so the painted spot is drawn where the real light lands. Only while the lamp is on, one line
		// a frame. That search leaves its answer in shared numbers (LOS_Point and the rest) that the game's own code reads right after its own searches, so they're
		// put back as they were. Past the lamp's reach, or meeting nothing, it lands at its reach along the line.
		if (ShoulderLamp_IsOn() && Player)
		{
			double axis[3];
			float const *const place = ShoulderLamp_PlaceFromEyes();   // across to the right, up, ahead
			VECTORCH const eyes = Global_VDB_Ptr->VDB_World;

			ShoulderLamp_Axis(axis);

			VECTORCH lamp, way;

			lamp.vx = eyes.vx + (int)(right[0] * place[0] - down[0] * place[1] + look[0] * place[2]);
			lamp.vy = eyes.vy + (int)(right[1] * place[0] - down[1] * place[1] + look[1] * place[2]);
			lamp.vz = eyes.vz + (int)(right[2] * place[0] - down[2] * place[1] + look[2] * place[2]);
			way.vx = (int)((right[0] * axis[0] + down[0] * axis[1] + look[0] * axis[2]) * 65536.0);
			way.vy = (int)((right[1] * axis[0] + down[1] * axis[1] + look[1] * axis[2]) * 65536.0);
			way.vz = (int)((right[2] * axis[0] + down[2] * axis[1] + look[2] * axis[2]) * 65536.0);

			VECTORCH const keptPoint = LOS_Point, keptNormal = LOS_ObjectNormal;
			int const keptLambda = LOS_Lambda, keptPolygon = LOS_PolygonNumber;
			DISPLAYBLOCK *const keptObject = LOS_ObjectHitPtr;
			SECTION_DATA *const keptSection = LOS_HModel_Section;

			FindPolygonInLineOfSight(&way, &lamp, 0, Player);

			// How far along its line it lands: meeting nothing (no object hit), at its whole reach; meeting something, where it meets it, but never nearer than
			// kShoulderLampNearestLanding, so a hit at no distance or less (the lamp pressed into a wall) lands right there, a hand ahead, and is drawn on the aim
			// (a landing that near is taken as the aim, ShoulderLamp_SetWhereItLands), never thrown to its whole reach (modified 2026-12-21 for the AvP port, in the review).
			// Its reach is LAMPRANGE's (modified the same day: it was kShoulderLampRange, fixed)
			double const range = ShoulderLamp_Range();
			double const met = (double)LOS_Lambda;
			double const reach = !LOS_ObjectHitPtr ? range : met < kShoulderLampNearestLanding ? kShoulderLampNearestLanding : met < range ? met : range;

			LOS_Point = keptPoint;
			LOS_ObjectNormal = keptNormal;
			LOS_Lambda = keptLambda;
			LOS_PolygonNumber = keptPolygon;
			LOS_ObjectHitPtr = keptObject;
			LOS_HModel_Section = keptSection;

			// The place it meets, from the eyes, in the view's numbers: the lamp's own place (its up turned to down) plus that far along the line
			double const lands[3] = { place[0] + axis[0] * reach, -place[1] + axis[1] * reach, place[2] + axis[2] * reach };

			ShoulderLamp_SetWhereItLands(lands);
		}
		else
		{
			double const nowhere[3] = { 0.0, 0.0, 0.0 };   // not ahead of the eyes: drawn on the aim, as before

			ShoulderLamp_SetWhereItLands(nowhere);
		}
	}

	gunLayer = true;

	if (Observer)
	{
		switch (AvP.PlayerType)
		{
			case I_Marine:
			{
		  		HandleMarineOVision();
				break;
			}
	       	case I_Predator:
			{
  				HandlePredOVision();
				break;
			}
			case I_Alien:
			{
				HandleAlienOVision();
				break;
			}
			default:
				break;
		}
		CheckWireFrameMode(0);

		#if 1 || !PREDATOR_DEMO
			GADGET_Render();
		#endif

		// This goes back off at the end of the usual way through here, and an Observer leaves early. Left on, the whole of the next frame would be drawn as if it were the gun, with no shadows.
		gunLayer = false;

		return;
	}

	/* KJL 18:46:04 03/10/97 - for now I've completely turned off the HUD if you die; this
	can easily be changed */
	if (playerStatusPtr->MyFaceHugger!=NULL)
	{
		/* YUCK! */
		PlotFaceHugger(playerStatusPtr->MyFaceHugger);
	}
	else if (playerStatusPtr->IsAlive)
	{
		/* switch on player type */
		switch (AvP.PlayerType)
		{
			case I_Marine:
			{
				HandleMarineWeapon();

	  	 	 	if (CurrentVisionMode==VISION_MODE_NORMAL)
				{
					DoMotionTracker();
				}

				CheckWireFrameMode(0);

				// flash health if invulnerable
				if ((playerStatusPtr->invulnerabilityTimer/12000 %2) == 0)
				{
					DisplayHealthAndArmour();
				}

				DisplayMarinesAmmo();
		  		DrawMarineSights();

				/* Paranoia check. */
		  		if (predHUDSoundHandle != SOUND_NOACTIVEINDEX) 
				{
		       		Sound_Stop(predHUDSoundHandle);
				}
				break;
			}
	       	case I_Predator:
			{
				HandlePredatorWeapon();
				CheckWireFrameMode(0);

			   	DrawWristDisplay();

  				HandlePredOVision();
				if (DrawScanlineOverlay) 
				{
					DrawScanlinesOverlay(ScanlineLevel);
				}

			   	DrawPredatorSights();

				// flash health if invulnerable
				if ((playerStatusPtr->invulnerabilityTimer/12000 %2) == 0)
				{
	  				DisplayPredatorHealthAndEnergy();
				}

				break;
			}
			case I_Alien:
			{
				// bjd 15/01/2013 - set this to false here otherwise Alien weapon Projection adjustment will take place on the Aliens face/teeth
				// which we DON'T want.
				gunLayer = false;

				DrawAlienTeeth();
				if (AlienTongueOffset)
				{
					RenderInsideAlienTongue(AlienTongueOffset);
					AlienTongueOffset -= NormalFrameTime;
					if (AlienTongueOffset < 0) {
						AlienTongueOffset = 0;
					}
				}

				// bjd 15/01/2013 - ok, we're back to 'weapon' rendering
				gunLayer = true;

				SetFrustumType(FRUSTUM_TYPE_NORMAL);

				// change to normal angle lens (same as marine and predator use)
				Global_VDB_Ptr->VDB_ProjX = (Global_VDB_Ptr->VDB_ClipRight - Global_VDB_Ptr->VDB_ClipLeft) / 2;
				Global_VDB_Ptr->VDB_ProjY = (Global_VDB_Ptr->VDB_ClipDown - Global_VDB_Ptr->VDB_ClipUp)    / 2;

				HandleAlienWeapon();
				HandleAlienOVision();

				SetFrustumType(FRUSTUM_TYPE_WIDE);

				// set back to wide angle lens that alien uses
				Global_VDB_Ptr->VDB_ProjX = (Global_VDB_Ptr->VDB_ClipRight - Global_VDB_Ptr->VDB_ClipLeft) / 4;
				Global_VDB_Ptr->VDB_ProjY = (Global_VDB_Ptr->VDB_ClipDown - Global_VDB_Ptr->VDB_ClipUp)    / 4;

				CheckWireFrameMode(0);

				// flash health if invulnerable
				if ((playerStatusPtr->invulnerabilityTimer/12000 %2)==0)
				{
					DisplayHealthAndArmour();
				}
				// Paranoia check.
		  		if (predHUDSoundHandle != SOUND_NOACTIVEINDEX)
				{
		       		Sound_Stop(predHUDSoundHandle);
				}
				break;
			}
			default:
				LOCALASSERT(1==0);
				break;
		}
	}
	else // player is dead!
	{
		switch (AvP.PlayerType)
		{
			case I_Marine:
			{
				break;
			}
	       	case I_Predator:
			{
  				HandlePredOVision();
				break;
			}
			case I_Alien:
			{
				HandleAlienOVision();
				break;
			}
			default:
				break;
		}
	}

	gunLayer = false;

	CheckWireFrameMode(0);

	#if 1 || !PREDATOR_DEMO
		GADGET_Render();
	#endif

	switch (AvP.PlayerType)
	{
		case I_Marine:
		{
			HandleMarineOVision();
			break;
		}
		case I_Predator:
		{
//			HandlePredOVision();
			break;
		}
		default:
			break;
	}
	

	if (AlienBiteAttackInProgress)
	{
		if (CameraZoomScale != 0.25f)
		{
			int b = static_cast<int>(CameraZoomScale * 65536.0f);

			if (b < 32768) {
				b = 32768;
			}

			D3D_FadeDownScreen(b, 0xff0000);
		}
	}

	// burn baby burn?
	if (Player->ObStrategyBlock->SBDamageBlock.IsOnFire)
	{
		D3D_PlayerOnFireOverlay();
	}
	else
	{
		int intensity = PlayerDamagedOverlayIntensity>>12;
//		if (intensity>255) intensity = 255;
		if (intensity>128) intensity = 128;

		if (intensity)
		{
			D3D_PlayerDamagedOverlay(intensity);
		}

		PlayerDamagedOverlayIntensity -= NormalFrameTime<<5;

		if (PlayerDamagedOverlayIntensity < 0) 
			PlayerDamagedOverlayIntensity = 0;
	}
	
	if (FadingGameInAfterLoading)
	{
		D3D_FadeDownScreen(ONE_FIXED-FadingGameInAfterLoading, 0);

		RenderBriefingText(ScreenDescriptorBlock.SDB_Height/2, FadingGameInAfterLoading);

		FadingGameInAfterLoading -= RealFrameTime/2;

		if (FadingGameInAfterLoading < 0) 
			FadingGameInAfterLoading = 0;
	}
	
	if (!playerStatusPtr->IsAlive)
	{
		// When everyone in a campaign is dead, that's the same thing as dying in single player
		if (AvP.Network == I_No_Network || Coop_EveryoneIsDead())
		{
			DoFailedLevelStatisticsScreen();
		}
		else
		{
			// place multiplayer stuff here - e.g. full scores/frags et al
		}
	}
    if (AvP.Network != I_No_Network)
	{
		DoMultiplayerSpecificHud();
	}
}

// DoCompletedLevelStatisticsScreen: Shows the statistics screen at the end of a level: Escape restarts the level, any other key ends the main loop.
void DoCompletedLevelStatisticsScreen(void)
{
	if (DebouncedKeyboardInput[KEY_ESCAPE])
	{
		AvP.RestartLevel = 1;
	}
	else if (DebouncedGotAnyKey)
	{
		AvP.MainLoopRunning = 0;
	}
	D3D_FadeDownScreen(0,0);
	DoStatisticsScreen(1);
	RenderStringCentred(GetTextString(TEXTSTRING_COMPLETEDLEVEL_PRESSAKEY),ScreenDescriptorBlock.SDB_Width/2,ScreenDescriptorBlock.SDB_Height-20,0xffffffff);
}


/*   This function scans through the active block list looking for dynamic objects
   which are detectable	by the Motion Tracker.
*/
static void DoMotionTracker(void)
{
 	static char distanceNotLocked=1;
	static int distance=0;

	/* draw static motion tracker background, and the moving scanline */
	D3D_BLTMotionTrackerToHUD(MTScanLineSize);

	if (distanceNotLocked) /* if MT hasn't found any contacts this scan */
	{
		int nearestDistance = DoMotionTrackerBlips();

   		if (nearestDistance < MOTIONTRACKER_RANGE) /* if picked up some blips */
		{
			distance = nearestDistance;
			distanceNotLocked = 0;

			if (MTSoundHandle == SOUND_NOACTIVEINDEX)
			{
				int panicFactor = MUL_FIXED(nearestDistance,MOTIONTRACKER_SCALE);
				if (panicFactor < 21845)
				{
					Sound_Play(SID_TRACKER_WHEEP_HIGH,"ev",&MTSoundHandle,MOTIONTRACKERVOLUME);
				}
				else if (panicFactor < 21845*2)
				{
					Sound_Play(SID_TRACKER_WHEEP,"ev",&MTSoundHandle,MOTIONTRACKERVOLUME);
				}
				else
				{
					Sound_Play(SID_TRACKER_WHEEP_LOW,"ev",&MTSoundHandle,MOTIONTRACKERVOLUME);
				}
			}

			// Do motion tracker pitch change?

			#if 0 // no - it sounds fucking awful
			if (MTSoundHandle!=SOUND_NOACTIVEINDEX)
			{
				int panicFactor = 65536 - MUL_FIXED(nearestDistance,MOTIONTRACKER_SCALE);
				LOCALASSERT(panicFactor>=0);
				panicFactor>>=8;              // Scale to 0-256

				PlatChangeSoundPitch(MTSoundHandle,panicFactor);

			}
			#endif

		}
		else if (NoOfMTBlips==0) /* if the MT is blank, cycle the distance digits */
		{
			distance= MUL_FIXED(MTScanLineSize,MOTIONTRACKER_RANGE);
 		}
	}
	else DoMotionTrackerBlips();

	/* evaluate the distance digits */
	{
    	int value=distance/10;
        ValueOfHUDDigit[MARINE_HUD_MOTIONTRACKER_UNITS]=value%10;

		value/=10;
        ValueOfHUDDigit[MARINE_HUD_MOTIONTRACKER_TENS]=value%10;

        value/=10;
		ValueOfHUDDigit[MARINE_HUD_MOTIONTRACKER_HUNDREDS]=value%10;

		value/=10;
      	ValueOfHUDDigit[MARINE_HUD_MOTIONTRACKER_THOUSANDS]=value%10;
	}

	if (MTDelayBetweenScans)
	{
		MTDelayBetweenScans-=NormalFrameTime;
		if (MTDelayBetweenScans<0)
		{
			MTDelayBetweenScans=0;

			Sound_Play(SID_TRACKER_CLICK,"v",MOTIONTRACKERVOLUME);

			PreviousMTScanLineSize =MTScanLineSize=MOTIONTRACKER_SMALLESTSCANLINESIZE;
			distanceNotLocked=1; /* allow MT to look for a new nearest contact distance */
		}
	}
	else
	{
		/* expand scanline or wrap it around */
		PreviousMTScanLineSize=MTScanLineSize;

		if (MTScanLineSize>=65536)
		{
			MTDelayBetweenScans=65536;
			MTScanLineSize=0;
		}
		else if (MTScanLineSize>32768)
		{
			MTScanLineSize+= MUL_FIXED(MOTIONTRACKER_SPEED*2,NormalFrameTime);
		}
		else
		{
			MTScanLineSize+= MUL_FIXED(MOTIONTRACKER_SPEED,NormalFrameTime);
		}

		if (MTScanLineSize>65536)
		{
			MTScanLineSize=65536;
		}
	}

	/* draw blips to HUD */
	{
		DYNAMICSBLOCK *playerDynPtr = Player->ObStrategyBlock->DynPtr;
		int phi = playerDynPtr->OrientEuler.EulerY;
		int cosPhi = MUL_FIXED(GetCos(phi & wrap360),MOTIONTRACKER_SCALE);
		int sinPhi = MUL_FIXED(GetSin(phi & wrap360),MOTIONTRACKER_SCALE);
    	int i;
    	/* made more awkward because we want to draw the brightest last */
		i=0;

		while(i<NoOfMTBlips)
		{
			int y = MotionTrackerBlips[i].Y-playerDynPtr->Position.vz;
		  	int x = MotionTrackerBlips[i].X-playerDynPtr->Position.vx;
			int y2 = MUL_FIXED(x,sinPhi) + MUL_FIXED(y,cosPhi);

			if (y2>=0)
			{
				x = MUL_FIXED(x,cosPhi) - MUL_FIXED(y,sinPhi);

				if(Fast2dMagnitude(x,y2)<ONE_FIXED)
				{
					D3D_BLTMotionTrackerBlipToHUD
					(
						x,
				   		y2,
						MotionTrackerBlips[i].Brightness
					);
				}
			}
            i++;
		}

		/* now fade or kill blips */
		i = NoOfMTBlips;
		while(i--) /* scan through all blips, starting with the last in the list */
		{
			/* decrease blip's brightness */
			MotionTrackerBlips[i].Brightness-=MUL_FIXED(MOTIONTRACKER_SPEED/3,NormalFrameTime);
			if (MotionTrackerBlips[i].Brightness<0)	/* then kill blip */
			{
				/* Kill ith blip by copying the last blip in the list over the ith
				   and decreasing the number of blips */
				NoOfMTBlips--;
				MotionTrackerBlips[i] = MotionTrackerBlips[NoOfMTBlips];
			}
		}
	}

	return;
}

/*KJL*********************************************************
* DoMotionTrackerBlips() looks a bit messy but works well.   *
*********************************************************KJL*/
int ObjectShouldAppearOnMotionTracker(STRATEGYBLOCK *sbPtr)
{
	DYNAMICSBLOCK *objectDynPtr = sbPtr->DynPtr;

	/* KJL 12:45:54 21/08/98 - objects which will never appear on the MT */
	if((sbPtr->I_SBtype == I_BehaviourInanimateObject)
		||(sbPtr->I_SBtype == I_BehaviourRubberDuck)) {
		return 0;
	}

	if (sbPtr->SBflags.not_on_motiontracker) {
		return(0);
	}

	/* KJL 12:46:28 21/08/98 - objects which need more checks */
	if (sbPtr->I_SBtype == I_BehaviourNetGhost)
	{
		NETGHOSTDATABLOCK *ghostData;

		ghostData = (NETGHOSTDATABLOCK *)sbPtr->SBdataptr;
		LOCALASSERT(ghostData);

		// A real alien lying in wait doesn't show (below). Its ghost is told the same animation, and that's all this machine knows about it.
		if((ghostData->type == I_BehaviourAlien)
		 &&(ghostData->HModelController.Sequence_Type == HMSQT_AlienStand)
		 &&(ghostData->HModelController.Sub_Sequence == ASSS_Dormant))
			return 0;

		if((ghostData->type == I_BehaviourAlienPlayer)
		 &&(objectDynPtr->Position.vx == objectDynPtr->PrevPosition.vx)
		 &&(objectDynPtr->Position.vy == objectDynPtr->PrevPosition.vy)
		 &&(objectDynPtr->Position.vz == objectDynPtr->PrevPosition.vz))
			return 0;
	}
	else if (sbPtr->I_SBtype == I_BehaviourAlien)
	{
		ALIEN_STATUS_BLOCK * statusPtr = (ALIEN_STATUS_BLOCK *)sbPtr->SBdataptr;

   		if(statusPtr->BehaviourState == ABS_Dormant)
			return 0;
	}
	else if (sbPtr->I_SBtype == I_BehaviourPlatform)
	{
		if((objectDynPtr->Position.vx == objectDynPtr->PrevPosition.vx)
		 &&(objectDynPtr->Position.vy == objectDynPtr->PrevPosition.vy)
		 &&(objectDynPtr->Position.vz == objectDynPtr->PrevPosition.vz))
			return 0;
	}
	else if (sbPtr->I_SBtype == I_BehaviourProximityDoor)
	{
		PROXDOOR_BEHAV_BLOCK *doorbhv;
		doorbhv = (PROXDOOR_BEHAV_BLOCK*)sbPtr->SBdataptr;
		if (doorbhv->door_state == I_door_open || doorbhv->door_state == I_door_closed)
		{
			return 0;
		}
	}

	return 1;
}

// DoMotionTrackerBlips: Looks through the active strategy blocks for contacts the motion tracker's scan line passes this frame, makes a blip for each, and gives the distance of the nearest.
static int DoMotionTrackerBlips(void)
{
	DYNAMICSBLOCK *playerDynPtr = Player->ObStrategyBlock->DynPtr;
	int numberOfObjects = NumActiveStBlocks;
	int cosPhi, sinPhi;
	int nearestDistance=MOTIONTRACKER_RANGE;
	{
		int phi = playerDynPtr->OrientEuler.EulerY;
		cosPhi = MUL_FIXED(GetCos(phi & wrap360),MOTIONTRACKER_SCALE);
		sinPhi = MUL_FIXED(GetSin(phi & wrap360),MOTIONTRACKER_SCALE);
	}

	while (numberOfObjects--)
	{
		STRATEGYBLOCK *objectPtr = ActiveStBlockList[numberOfObjects];
		DYNAMICSBLOCK *objectDynPtr = objectPtr->DynPtr;

		if (NoOfMTBlips==MOTIONTRACKER_MAXBLIPS) break;

  		if ((objectDynPtr)&&(!objectDynPtr->IsStatic || objectDynPtr->IsNetGhost)
			&&(ObjectShouldAppearOnMotionTracker(objectPtr)))
		{
		    /* 2d vector from player to object */
			int dx = objectDynPtr->Position.vx-playerDynPtr->Position.vx;
			int dz = objectDynPtr->Position.vz-playerDynPtr->Position.vz;

			{
				int absdx=dx;
				int absdz=dz;
				if (absdx<0) absdx=-absdx;
				if (absdz<0) absdz=-absdz;

				/* ignore objects past MT's detection distance */
				/* do quick box check */
				if (absdx>MOTIONTRACKER_RANGE || absdz>MOTIONTRACKER_RANGE)	continue;
			}

			{
				int y = MUL_FIXED(dx,sinPhi) + MUL_FIXED(dz,cosPhi);

				/* ignore objects 'behind' MT */
				if (y>=0)
				{
//				  	int x = MUL_FIXED(dx,cosPhi) - MUL_FIXED(dz,sinPhi);
					int dist = Fast2dMagnitude(dx,dz);
					int radius = MUL_FIXED(dist,MOTIONTRACKER_SCALE);

					if (radius<=MTScanLineSize)
					{
						int prevRadius;
					 	{
							int dx = objectDynPtr->PrevPosition.vx-playerDynPtr->PrevPosition.vx;
							int dz = objectDynPtr->PrevPosition.vz-playerDynPtr->PrevPosition.vz;
							prevRadius = MUL_FIXED(Fast2dMagnitude(dx,dz),MOTIONTRACKER_SCALE);
						}

						if ((radius>PreviousMTScanLineSize)
					 	  ||(radius<PreviousMTScanLineSize && prevRadius>PreviousMTScanLineSize))
						{
							/* remember distance for possible display on HUD */
							if (nearestDistance>dist) nearestDistance=dist;

							/* create new blip */
				//			MotionTrackerBlips[NoOfMTBlips].X = x;
				//			MotionTrackerBlips[NoOfMTBlips].Y = y;
							MotionTrackerBlips[NoOfMTBlips].X = objectDynPtr->Position.vx;
							MotionTrackerBlips[NoOfMTBlips].Y = objectDynPtr->Position.vz;
							MotionTrackerBlips[NoOfMTBlips].Brightness = 65536;
						 	NoOfMTBlips++;
						 }
					}
				}
			}
		}
	}
	return nearestDistance;
}

// DisplayHealthAndArmour: Draws the marine's or the alien's health and armour as numbers, rounded down while the player is hurt, from the starting values of the difficulty the game is on.
static void DisplayHealthAndArmour(void)
{
	int health,armour;
    /* access the extra data hanging off the strategy block */
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	NPC_DATA *NpcData = NULL;

	switch (AvP.PlayerType)
	{
		case I_Marine:
			switch (AvP.Difficulty) 
			{
				case I_Easy:
					NpcData=GetThisNpcData(I_PC_Marine_Easy);
					break;
				default:
				case I_Medium:
					NpcData=GetThisNpcData(I_PC_Marine_Medium);
					break;
				case I_Hard:
					NpcData=GetThisNpcData(I_PC_Marine_Hard);
					break;
				case I_Impossible:
					NpcData=GetThisNpcData(I_PC_Marine_Impossible);
					break;
			}
			break;
		case I_Alien:
			switch (AvP.Difficulty) {
				case I_Easy:
					NpcData=GetThisNpcData(I_PC_Alien_Easy);
					break;
				default:
				case I_Medium:
					NpcData=GetThisNpcData(I_PC_Alien_Medium);
					break;
				case I_Hard:
					NpcData=GetThisNpcData(I_PC_Alien_Hard);
					break;
				case I_Impossible:
					NpcData=GetThisNpcData(I_PC_Alien_Impossible);
					break;
			}
			break;
		default:
			LOCALASSERT(0);
	}
    GLOBALASSERT(playerStatusPtr);

	health=(PlayerStatusPtr->Health*100)/NpcData->StartingStats.Health;
	armour=(PlayerStatusPtr->Armour*100)/NpcData->StartingStats.Armour;

	health = (health+65535)>>16;
	armour = (armour+65535)>>16;

	if(PlayerStatusPtr->Health<(NpcData->StartingStats.Health<<16))
	{
		//make sure health isn't displayed as 100 , if it is even slightly below.
		//(ie round down 99.5 , even though health is rounded up normally)
		health = min(health,99);
	}
	if(PlayerStatusPtr->Armour<(NpcData->StartingStats.Armour<<16))
	{
		//similarly for armour
		armour = min(armour,99);
	}

	Render_HealthAndArmour(health,armour);
}

// What the number of rounds on the screen says right now, which can be less than the gun holds while it's climbing
int HUD_PrimaryRoundsShown(void)
{
	return HUD_PrimaryRounds;
}

// DisplayMarinesAmmo: Draws the marine's rounds and magazines for the weapon in hand, the number climbing to the real one after a reload; a weapon can draw its own panel instead.
static void DisplayMarinesAmmo(void)
{
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	int primaryRounds, secondaryRounds;

    /* init a pointer to the weapon's data */
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	if (twPtr->Hooks && twPtr->Hooks->DrawAmmoPanel)
	{
		twPtr->Hooks->DrawAmmoPanel(playerStatusPtr, weaponPtr);
		return;
	}

	primaryRounds=weaponPtr->PrimaryRoundsRemaining>>16;
    if ( (weaponPtr->PrimaryRoundsRemaining&0xffff) ) primaryRounds+=1;
	secondaryRounds=weaponPtr->SecondaryRoundsRemaining>>16;
    if ( (weaponPtr->SecondaryRoundsRemaining&0xffff) ) secondaryRounds+=1;

	HudRounds_Move(&HUD_PrimaryRounds, &HUD_PrimaryRoundsTimeLeftOver, primaryRounds, NormalFrameTime);
	HudRounds_Move(&HUD_SecondaryRounds, &HUD_SecondaryRoundsTimeLeftOver, secondaryRounds, NormalFrameTime);

	{
		enum AMMO_ID ammo;

		if (weaponPtr->WeaponIDNumber == WEAPON_GRENADELAUNCHER)
		{
			ammo = GrenadeLauncherData.SelectedAmmo;
		}
		else
		{
			ammo = twPtr->PrimaryAmmoID;
		}
	    Render_MarineAmmo
	    (
	    	TemplateAmmo[ammo].ShortName,
	    	TEXTSTRING_MAGAZINES,
	    	weaponPtr->PrimaryMagazinesRemaining,
	    	TEXTSTRING_ROUNDS,
	    	HUD_PrimaryRounds,
			1
	    );
	}
	if (weaponPtr->WeaponIDNumber == WEAPON_PULSERIFLE)
	{
        Render_MarineAmmo
        (
        	TemplateAmmo[twPtr->SecondaryAmmoID].ShortName,
        	TEXTSTRING_MAGAZINES,
        	weaponPtr->SecondaryMagazinesRemaining,
        	TEXTSTRING_ROUNDS,
        	HUD_SecondaryRounds,
			0
        );
	}

	if (weaponPtr->WeaponIDNumber == WEAPON_TWO_PISTOLS)
	{
        Render_MarineAmmo
        (
        	TemplateAmmo[twPtr->SecondaryAmmoID].ShortName,
        	TEXTSTRING_MAGAZINES,
        	weaponPtr->SecondaryMagazinesRemaining,
        	TEXTSTRING_ROUNDS,
        	HUD_SecondaryRounds,
			0
        );
	}
}

// HandleMarineWeapon: Draws the marine's weapon in front of the view, with its muzzle flash, and moves the sights; a weapon can decide not to be drawn, or to draw over the HUD.
static void HandleMarineWeapon(void)
{
	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;

	// access the extra data hanging off the strategy block
	PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	GLOBALASSERT(playerStatusPtr);

	// player's current weapon
	GLOBALASSERT(playerStatusPtr->SelectedWeaponSlot<MAX_NO_OF_WEAPON_SLOTS);

	// init a pointer to the weapon's data
	weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
	twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	// draw 3d weapon
	PositionPlayersWeapon();

	// if there is no shape name then return
	if (twPtr->WeaponShapeName == NULL) {
		return;
	}

	// A gun can say not to draw it, as when looking through a scope
	if (!twPtr->Hooks || !twPtr->Hooks->DrawGun || twPtr->Hooks->DrawGun(playerStatusPtr, weaponPtr))
	{
		RenderThisDisplayblock(&PlayersWeapon);
	}

	if ((twPtr->MuzzleFlashShapeName != NULL)
	  && (!twPtr->PrimaryIsMeleeWeapon)
	  && ((weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
		|| ( (weaponPtr->WeaponIDNumber == WEAPON_MARINE_PISTOL)&&(weaponPtr->CurrentState == WEAPONSTATE_FIRING_SECONDARY) )
		|| ( (weaponPtr->WeaponIDNumber == WEAPON_TWO_PISTOLS)&&(weaponPtr->CurrentState == WEAPONSTATE_FIRING_SECONDARY) ) ) )
		PositionPlayersWeaponMuzzleFlash();
	{
		if ((twPtr->MuzzleFlashShapeName != NULL)
				&& (!twPtr->PrimaryIsMeleeWeapon)
				&& ((weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY)
				|| ((weaponPtr->WeaponIDNumber == WEAPON_MARINE_PISTOL)&&(weaponPtr->CurrentState == WEAPONSTATE_FIRING_SECONDARY))
				|| ((weaponPtr->WeaponIDNumber == WEAPON_TWO_PISTOLS)&&(weaponPtr->CurrentState == WEAPONSTATE_FIRING_SECONDARY) )))
		{
			static int onThisFrame=1;
			if (onThisFrame || !twPtr->PrimaryIsRapidFire)
			{
				VECTORCH direction;

				direction.vx = PlayersWeaponMuzzleFlash.ObMat.mat31;
				direction.vy = PlayersWeaponMuzzleFlash.ObMat.mat32;
				direction.vz = PlayersWeaponMuzzleFlash.ObMat.mat33;

				if (weaponPtr->WeaponIDNumber == WEAPON_SMARTGUN)
				{
					DrawMuzzleFlash(&PlayersWeaponMuzzleFlash.ObWorld, &direction, MUZZLE_FLASH_SMARTGUN);
				}
				else if (weaponPtr->WeaponIDNumber == WEAPON_FRISBEE_LAUNCHER)
				{
					DrawMuzzleFlash(&PlayersWeaponMuzzleFlash.ObWorld, &direction, MUZZLE_FLASH_SKEETER);
				}
				else
				{
					DrawMuzzleFlash(&PlayersWeaponMuzzleFlash.ObWorld, &direction, MUZZLE_FLASH_AMORPHOUS);
				}
			}
			onThisFrame=!onThisFrame;
		}
	}

	// handle smart targeting
	SmartTarget(twPtr->SmartTargetSpeed, 0);

	// aim gun sight
	int aimingSpeed = twPtr->GunCrosshairSpeed * NormalFrameTime;
	AimGunSight(aimingSpeed, twPtr);

	// A gun can draw over the screen, like a scope's picture or a list of grenades
	if (twPtr->Hooks && twPtr->Hooks->DrawOverHud)
	{
		twPtr->Hooks->DrawOverHud(playerStatusPtr, weaponPtr);
	}
}

// DrawMarineSights: Draws the marine's crosshair and, for a smart-targeting weapon, the smart-targeting box (red while it follows an object, green when not), unless the gun is not drawn.
static void DrawMarineSights(void)
{
	// A gun that's not drawn, because he's looking through its scope, has no crosshair either
	{
		PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
		PLAYER_WEAPON_DATA *weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
		TEMPLATE_WEAPON_DATA *twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

		if (twPtr->Hooks && twPtr->Hooks->DrawGun && !twPtr->Hooks->DrawGun(playerStatusPtr, weaponPtr))
		{
			return;
		}
	}

	/* draw standard crosshairs */
	if (MIRROR_CHEATMODE)
	{
		D3D_BLTGunSightToHUD(ScreenDescriptorBlock.SDB_Width - (GunMuzzleSightX>>16),GunMuzzleSightY>>16,GUNSIGHT_CROSSHAIR);
	}
	else
	{
		D3D_BLTGunSightToHUD(GunMuzzleSightX>>16, GunMuzzleSightY>>16, GUNSIGHT_CROSSHAIR);
	}

	/* draw smart target sights if required */
	/* access the extra data hanging off the strategy block */
	PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	PLAYER_WEAPON_DATA *weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);

	if (TemplateWeapon[weaponPtr->WeaponIDNumber].IsSmartTarget)
	{
		if (MIRROR_CHEATMODE)
		{
			if (CurrentlySmartTargetingObject)	/* tracking target so use the red box */
			{
				D3D_BLTGunSightToHUD(ScreenDescriptorBlock.SDB_Width - (SmartTargetSightX>>16),SmartTargetSightY>>16,GUNSIGHT_REDBOX);
			}
			else /* not tracking anything, use green box */
			{
				D3D_BLTGunSightToHUD(ScreenDescriptorBlock.SDB_Width - (SmartTargetSightX>>16),SmartTargetSightY>>16,GUNSIGHT_GREENBOX);
			}
		}
		else
		{
			if (CurrentlySmartTargetingObject)	/* tracking target so use the red box */
			{
				D3D_BLTGunSightToHUD(SmartTargetSightX>>16,SmartTargetSightY>>16,GUNSIGHT_REDBOX);
			}
			else /* not tracking anything, use green box */
			{
				D3D_BLTGunSightToHUD(SmartTargetSightX>>16,SmartTargetSightY>>16,GUNSIGHT_GREENBOX);
			}
		}
	}
}



/*KJL****************************************
* ************** PREDATOR HUD ************* *
****************************************KJL*/

// InitPredatorHUD: Sets up the predator's HUD: loads its pictures and sets up the grappling hook.
static void InitPredatorHUD(void)
{
	PlatformSpecificInitPredatorHUD();

	SmartTarget_Object=NULL;
	Old_SmartTarget_Object=NULL;
	InitialiseGrapplingHook();
}

#if DO_PREDATOR_OVERLAY

// UpdatePredatorStatusValues: Works out the predator's health and armour as 0 to 45 steps for its symbols.
static void UpdatePredatorStatusValues(void)
{
	PLAYER_WEAPON_DATA *weaponPtr;

    /* access the extra data hanging off the strategy block */
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);

	{
		/* player's current weapon */
    	GLOBALASSERT(playerStatusPtr->SelectedWeaponSlot<MAX_NO_OF_WEAPON_SLOTS);

        /* init a pointer to the weapon's data */
        weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    }


	{
    	int value=WideMulNarrowDiv(playerStatusPtr->Health,45,6553600);

        if (value>=37)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_HEALTH_5]= value-36;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_4]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_1]= 9;
		}
		else if (value>=28)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_HEALTH_5]=	0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_4]= value-27;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_1]= 9;
		}
		else if (value>=19)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_HEALTH_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_3]= value-18;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_1]= 9;
		}
		else if (value>=10)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_HEALTH_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_3]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_2]= value-9;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_1]= 9;
		}
		else
		{
        	ValueOfHUDDigit[PREDATOR_HUD_HEALTH_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_3]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_2]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_HEALTH_1]= value;
		}
	}
	{
    	int value=WideMulNarrowDiv(playerStatusPtr->Armour,45,6553600);

        if (value>=37)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_5]= value-36;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_4]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_1]= 9;
		}
		else if (value>=28)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_5]=	0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_4]= value-27;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_1]= 9;
		}
		else if (value>=19)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_3]= value-18;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_1]= 9;
		}
		else if (value>=10)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_3]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_2]= value-9;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_1]= 9;
		}
		else
		{
        	ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_3]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_2]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_ARMOUR_1]= value;
		}
	}

#if 0
	{
    	int value=playerStatusPtr->Energy>>16;	/* stored in 16.16 so shift down */
        ValueOfHUDDigit[MARINE_HUD_ENERGY_UNITS]=value%10;
		value/=10;
        ValueOfHUDDigit[MARINE_HUD_ENERGY_TENS]=value%10;
        value/=10;
		ValueOfHUDDigit[MARINE_HUD_ENERGY_HUNDREDS]=value%10;
	}
	{
    	int value=weaponPtr->RoundsRemaining>>16;
        /* ammo is in 16.16. we want the integer part, rounded up */
        if ( (weaponPtr->RoundsRemaining&0xffff) ) value+=1;

        ValueOfHUDDigit[MARINE_HUD_AMMO_ROUNDS_UNITS]=value%10;
		value/=10;
        ValueOfHUDDigit[MARINE_HUD_AMMO_ROUNDS_TENS]=value%10;
        value/=10;
		ValueOfHUDDigit[MARINE_HUD_AMMO_ROUNDS_HUNDREDS]=value%10;
	}
	{
    	int value=weaponPtr->MagazinesRemaining;
        ValueOfHUDDigit[MARINE_HUD_AMMO_MAGAZINES_UNITS]=value%10;
		value/=10;
        ValueOfHUDDigit[MARINE_HUD_AMMO_MAGAZINES_TENS]=value%10;
    }
#endif

}

#endif

// DisplayPredatorHealthAndEnergy: Draws the predator's columns of health symbols and of field charge and, for the speargun, its rounds.
void DisplayPredatorHealthAndEnergy(void)
{
	PLAYER_WEAPON_DATA *weaponPtr = &(PlayerStatusPtr->WeaponSlot[PlayerStatusPtr->SelectedWeaponSlot]);
	int value;
	int i;

	// The symbols are drawn at the HUD's size (HUD_FollowTheScreen, d3d_hud.cpp), which in 1999 was worked out here from the screen's
	// width. Each column is kPredatorColumnSymbols symbols of kPredatorSymbolRows rows (hud_scale.h), and the test checks that a column
	// fits on the screen at the largest HUD size.
	int scale = HUDScaleFactor;
	int size = MUL_FIXED(kPredatorSymbolRows,scale);
	{
		NPC_DATA *NpcData = NULL;
		switch (AvP.Difficulty) {
			case I_Easy:
				NpcData=GetThisNpcData(I_PC_Predator_Easy);
				break;
			default:
			case I_Medium:
				NpcData=GetThisNpcData(I_PC_Predator_Medium);
				break;
			case I_Hard:
				NpcData=GetThisNpcData(I_PC_Predator_Hard);
				break;
			case I_Impossible:
				NpcData=GetThisNpcData(I_PC_Predator_Impossible);
				break;
		}
		LOCALASSERT(NpcData);
		value=MUL_FIXED(PlayerStatusPtr->Health/NpcData->StartingStats.Health,59);
	}
	for (i=0; i<kPredatorColumnSymbols; i++)
	{
		HUDCharDesc charDesc;
		charDesc.X = 0;
		charDesc.Y = i*size;

		charDesc.Red = 255;
		charDesc.Green = 0;
		charDesc.Blue = 0;
		charDesc.Alpha= 255;

		{
			int v=value-i*9;
			if (v>9) v=9;
			else if (v<0) v=0;
			charDesc.Character=v;
		}

		D3D_DrawHUDPredatorDigit(&charDesc,scale);
	}
	value= MUL_FIXED(DIV_FIXED(PlayerStatusPtr->FieldCharge,PLAYERCLOAK_MAXENERGY),59);
	for (i=0; i<kPredatorColumnSymbols; i++)
	{
		HUDCharDesc charDesc;
		charDesc.X = ScreenDescriptorBlock.SDB_Width-size;
		charDesc.Y = i*size;

		charDesc.Red = 0;
		charDesc.Green = 255;
		charDesc.Blue = 255;
		charDesc.Alpha= 255;

		{
			int v=value-i*9;
			if (v>9) v=9;
			else if (v<0) v=0;
			charDesc.Character=v;
		}

		D3D_DrawHUDPredatorDigit(&charDesc,scale);
	}
	if (weaponPtr->WeaponIDNumber == WEAPON_PRED_RIFLE)
	{
		value = weaponPtr->PrimaryRoundsRemaining>>16;
		for (i=0; i<4; i++)
		{
			HUDCharDesc charDesc;
			charDesc.X = i*size/2;
			charDesc.Y = ScreenDescriptorBlock.SDB_Height-size/2;

			charDesc.Red = 0;
			charDesc.Green = 0;
			charDesc.Blue = 255;
			charDesc.Alpha= 255;

			{
				int v=value-i*9;
				if (v>9) v=9;
				else if (v<0) v=0;
				charDesc.Character=v;
			}

			D3D_DrawHUDPredatorDigit(&charDesc,scale/2);
		}
	}

}
#if 0
// DoPredatorThreatDisplay: Draws the predator's threat display: how near the nearest creature is, as a step of 0 to 8.
static void DoPredatorThreatDisplay(void)
{
	/* evaluate the distance digits */
	{
    	int value=WideMulNarrowDiv(FindPredatorThreats(),72,MOTIONTRACKER_RANGE);

        if (value>=64)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_8]= value-63;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_7]= 9;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_6]= 9;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_5]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_4]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_1]= 9;
		}
        else if (value>=55)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_8]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_7]= value-54;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_6]= 9;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_5]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_4]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_1]= 9;
		}
        else if (value>=46)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_8]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_7]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_6]= value-45;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_5]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_4]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_1]= 9;
		}
        else if (value>=37)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_8]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_7]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_6]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_5]= value-36;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_4]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_1]= 9;
		}
		else if (value>=28)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_8]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_7]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_6]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_5]=	0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_4]= value-27;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_3]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_1]= 9;
		}
		else if (value>=19)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_8]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_7]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_6]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_3]= value-18;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_2]= 9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_1]= 9;
		}
		else if (value>=10)
        {
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_8]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_7]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_6]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_3]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_2]= value-9;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_1]= 9;
		}
		else
		{
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_8]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_7]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_6]= 0;
        	ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_5]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_4]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_3]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_2]= 0;
			ValueOfHUDDigit[PREDATOR_HUD_THREATDISPLAY_1]= value;
		}
	}


	return;
}


// FindPredatorThreats: Gives the distance across the floor of the nearest other thing with dynamics in the active list, as seen from the player, and the motion tracker's range when none is nearer.
static int FindPredatorThreats(void)
{
	DYNAMICSBLOCK *playerDynPtr = Player->ObStrategyBlock->DynPtr;
	int numberOfObjects = NumActiveStBlocks;
	int nearestDistance=MOTIONTRACKER_RANGE;

	while (numberOfObjects--)
	{
		STRATEGYBLOCK *objectPtr = ActiveStBlockList[numberOfObjects];
		DYNAMICSBLOCK *objectDynPtr = objectPtr->DynPtr;

		if (objectPtr == Player->ObStrategyBlock) continue;

  		if (objectDynPtr)
		{
		    /* 2d vector from player to object */
			int dx = objectDynPtr->Position.vx-playerDynPtr->Position.vx;
			int dz = objectDynPtr->Position.vz-playerDynPtr->Position.vz;
			int dy = objectDynPtr->Position.vy-playerDynPtr->Position.vy;

			if (dy > -2000 || dy <2000)
			{
				int dist = Fast2dMagnitude(dx,dz);
				/* remember distance for possible display on HUD */
				if (nearestDistance>dist) nearestDistance=dist;

			}
		}
	}
	return nearestDistance;
}
#endif
// HandlePredatorWeapon: Draws the predator's weapon and its muzzle flash in front of the view, and moves its sights and locks on a target.
static void HandlePredatorWeapon(void)
{
	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;

    /* access the extra data hanging off the strategy block */
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);

	{
		/* player's current weapon */
    	GLOBALASSERT(playerStatusPtr->SelectedWeaponSlot<MAX_NO_OF_WEAPON_SLOTS);

        /* init a pointer to the weapon's data */
        weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
        twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];
    }

	//PositionPlayersWeapon();

	/* draw 3d muzzle flash */
	if ((twPtr->MuzzleFlashShapeName != NULL)
	  &&(!twPtr->PrimaryIsMeleeWeapon)
	  &&(weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY) )
		RenderThisDisplayblock(&PlayersWeaponMuzzleFlash);

	// draw 3d weapon
	if (twPtr->WeaponShapeName != NULL) {
		RenderThisDisplayblock(&PlayersWeapon);
	}

	if (twPtr->PrimaryIsMeleeWeapon)
	{
		GunMuzzleSightX = (ScreenDescriptorBlock.SDB_Width<<15);
		GunMuzzleSightY = (ScreenDescriptorBlock.SDB_Height<<15);
	}
	else
	{
	    SmartTarget(twPtr->SmartTargetSpeed,ONE_FIXED);

		/* aim gun sight */
		if (weaponPtr->WeaponIDNumber == WEAPON_PRED_SHOULDERCANNON)
		{
			if (PredSight_LockOnTime)
			{
				GunMuzzleSightX = (ScreenDescriptorBlock.SDB_Width<<15);
				GunMuzzleSightY = (ScreenDescriptorBlock.SDB_Height<<15);
			}
			else
			{
				GunMuzzleSightX = SmartTargetSightX;
				GunMuzzleSightY = SmartTargetSightY;
			}
		}
		else
	    {
	    	int aimingSpeed=twPtr->GunCrosshairSpeed * NormalFrameTime;
	        AimGunSight(aimingSpeed,twPtr);
		}
	}

}

// DrawPredatorSights: Draws the predator's sights: the crosshair and the targeting triangles, with the sounds of finding and losing a target.
static void DrawPredatorSights(void)
{
	/* access the extra data hanging off the strategy block */
	PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	PLAYER_WEAPON_DATA *weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);

	/* Enforce quiet unless we've got the plasmacaster. */
	if (weaponPtr->WeaponIDNumber!=WEAPON_PRED_SHOULDERCANNON)
	{
		if (predHUDSoundHandle != SOUND_NOACTIVEINDEX)
		{
			Sound_Stop(predHUDSoundHandle);
		}
	}
	else
	{
		/* Think about plasmacaster HUD sounds! */
		textprint("PredSight_LockOnTime %d\n",PredSight_LockOnTime);
		if ((PredSight_LockOnTime == 0)
			&&(weaponPtr->CurrentState != WEAPONSTATE_SWAPPING_IN)
			&&(weaponPtr->CurrentState != WEAPONSTATE_READYING)
			&&(SmartTarget_Object))
		{
			/* We must be locked on and steady. */
			if(predHUDSoundHandle != SOUND_NOACTIVEINDEX)
			{
				if (ActiveSounds[predHUDSoundHandle].soundIndex != SID_PREDATOR_PLASMACASTER_TARGET_LOCKED)
				{
					Sound_Stop(predHUDSoundHandle);
				}
			}
			if (predHUDSoundHandle == SOUND_NOACTIVEINDEX)
			{
				Sound_Play(SID_PREDATOR_PLASMACASTER_TARGET_LOCKED, "elh", &predHUDSoundHandle);
			}
		}
		else
		{
			/* Not locked on - don't be looping! */
			if (predHUDSoundHandle != SOUND_NOACTIVEINDEX)
			{
				Sound_Stop(predHUDSoundHandle);
				/* We were locked on... */
				Sound_Play(SID_PREDATOR_PLASMACASTER_TARGET_LOST, "h");
			}
		}
	}

	if (TemplateWeapon[weaponPtr->WeaponIDNumber].IsSmartTarget)
	{
		/* ChrisF 19/2/99 Changed this to prevent 'instant' re-targetting. */
		if ((SmartTarget_Object == NULL) || (SmartTarget_Object != Old_SmartTarget_Object))
		{
			PredSight_LockOnTime = PREDATOR_LOCK_ON_TIME;
			PredSight_Angle = 0;
			/* Think about sound... */
			if (SmartTarget_Object)
			{
				Sound_Play(SID_PREDATOR_PLASMACASTER_REDTRIANGLES, "h");
			}
		}
		else
		{
			int segmentScale = PredSight_LockOnTime;

			if (segmentScale <= ONE_FIXED)
			{
				RenderPredatorTargetingSegment((PredSight_Angle+1365*2)&4095, segmentScale, PredSight_LockOnTime);
			}

			segmentScale -= PREDATOR_LOCK_ON_TIME/5;
			if (segmentScale < 0) segmentScale = 0;
			if (segmentScale <= ONE_FIXED)
			{
				RenderPredatorTargetingSegment((PredSight_Angle+1365)&4095, segmentScale, PredSight_LockOnTime);
			}

			segmentScale -= PREDATOR_LOCK_ON_TIME/5;
			if (segmentScale < 0) segmentScale = 0;
			if (segmentScale > ONE_FIXED) segmentScale = ONE_FIXED;

			RenderPredatorTargetingSegment(PredSight_Angle, segmentScale, PredSight_LockOnTime);

			if (PredSight_LockOnTime > 0)
			{
				PredSight_LockOnTime -= NormalFrameTime*PREDATOR_LOCK_ON_SPEED;

				if (PredSight_LockOnTime < 0)
				{
					PredSight_LockOnTime = 0;
					/* Locked on - play a sound. */
					if (weaponPtr->WeaponIDNumber == WEAPON_PRED_DISC)
					{
						Sound_Play(SID_PREDATOR_DISK_TARGET_LOCKED, "h");
					}
					else if (weaponPtr->WeaponIDNumber == WEAPON_PRED_SHOULDERCANNON)
					{
						Sound_Play(SID_PREDATOR_PLASMACASTER_TARGET_FOUND, "h");
					}
				}
			}
			else
			{
				PredSight_Angle += (NormalFrameTime>>6);
				PredSight_Angle &= 4095;
			}
		}
	}
	{
		HUDImageDesc imageDesc;

		imageDesc.ImageNumber = HUDFontsImageNumber;
		imageDesc.TopLeftX = (ScreenDescriptorBlock.SDB_Width-16)/2;
		imageDesc.TopLeftY = (ScreenDescriptorBlock.SDB_Height-14)/2;
		imageDesc.TopLeftU = 1;
		imageDesc.TopLeftV = 51;
		imageDesc.Height = 15;
		imageDesc.Width = 17;
		imageDesc.Scale = ONE_FIXED;
		imageDesc.Translucency = 255;
		imageDesc.Red   = 255;
		imageDesc.Green = 255;
		imageDesc.Blue  = 255;
		imageDesc.filterTexture = FALSE;

		Draw_HUDImage(&imageDesc);
	}
}

// DrawWristDisplay: Draws the plasma caster's charge on the predator's wrist.
void DrawWristDisplay(void)
{
	SECTION_DATA *sectionPtr;

 	char *sectionName[]= {"Dum bar display","Dum 1 display","Dum 2 display","Dum 3 display","Dum 4 display"};

 	sectionPtr=GetThisSectionData(PlayersWeaponHModelController.section_data,sectionName[0]);
	if (!sectionPtr) return;

	RenderPredatorPlasmaCasterCharge(PlayerStatusPtr->PlasmaCasterCharge, &sectionPtr->World_Offset, &sectionPtr->SecMat);
	#if 0
   	for (i=0; i<5; i++)
   	{
   		DECAL CurrentDecal;
		int z= 0,halfWidth=50,halfHeight=50;


 		sectionPtr=GetThisSectionData(PlayersWeaponHModelController.section_data,sectionName[i]);
		if (!sectionPtr) return;

		CurrentDecal.DecalID = DECAL_PREDATOR_BLOOD;

 		CurrentDecal.Vertices[0].vx = -halfWidth;
		CurrentDecal.Vertices[0].vz = -halfHeight;
		CurrentDecal.Vertices[0].vy = z;
		RotateVector(&(CurrentDecal.Vertices[0]),&sectionPtr->SecMat);
		CurrentDecal.Vertices[0].vx += sectionPtr->World_Offset.vx;
		CurrentDecal.Vertices[0].vy += sectionPtr->World_Offset.vy;
		CurrentDecal.Vertices[0].vz += sectionPtr->World_Offset.vz;


		CurrentDecal.Vertices[1].vx = halfWidth;
		CurrentDecal.Vertices[1].vz = -halfHeight;
		CurrentDecal.Vertices[1].vy = z;
		RotateVector(&(CurrentDecal.Vertices[1]),&sectionPtr->SecMat);
		CurrentDecal.Vertices[1].vx += sectionPtr->World_Offset.vx;
		CurrentDecal.Vertices[1].vy += sectionPtr->World_Offset.vy;
		CurrentDecal.Vertices[1].vz += sectionPtr->World_Offset.vz;

		CurrentDecal.Vertices[2].vx = halfWidth;
		CurrentDecal.Vertices[2].vz = halfHeight;
		CurrentDecal.Vertices[2].vy = z;
		RotateVector(&(CurrentDecal.Vertices[2]),&sectionPtr->SecMat);
		CurrentDecal.Vertices[2].vx += sectionPtr->World_Offset.vx;
		CurrentDecal.Vertices[2].vy += sectionPtr->World_Offset.vy;
		CurrentDecal.Vertices[2].vz += sectionPtr->World_Offset.vz;

		CurrentDecal.Vertices[3].vx = -halfWidth;
		CurrentDecal.Vertices[3].vz = halfHeight;
		CurrentDecal.Vertices[3].vy = z;
		RotateVector(&(CurrentDecal.Vertices[3]),&sectionPtr->SecMat);
		CurrentDecal.Vertices[3].vx += sectionPtr->World_Offset.vx;
		CurrentDecal.Vertices[3].vy += sectionPtr->World_Offset.vy;
		CurrentDecal.Vertices[3].vz += sectionPtr->World_Offset.vz;

		CurrentDecal.ModuleIndex = playerPherModule->m_index;

		CurrentDecal.UOffset = 0;

		RenderDecal(&CurrentDecal);
	}
	#endif
}
// RotateVertex: Turns the point vertexPtr about the origin by the angle theta, 0 to 4095 for a full turn.
void RotateVertex(VECTOR2D *vertexPtr, int theta)
{
	int vx,vy;
	int sin = GetSin(theta);
	int cos = GetCos(theta);

	vx = MUL_FIXED(vertexPtr->vx,cos) - MUL_FIXED(vertexPtr->vy,sin);
	vy = MUL_FIXED(vertexPtr->vx,sin) + MUL_FIXED(vertexPtr->vy,cos);

	vertexPtr->vx = vx;
	vertexPtr->vy = vy;
}



/*KJL********
* ALIEN HUD *
********KJL*/

// HandleAlienWeapon: Draws the alien's claws or tail with its muzzle flash, and moves its sights.
static void HandleAlienWeapon(void)
{
	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;

    /* access the extra data hanging off the strategy block */
	PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);

	/* player's current weapon */
    GLOBALASSERT(playerStatusPtr->SelectedWeaponSlot<MAX_NO_OF_WEAPON_SLOTS);

    /* init a pointer to the weapon's data */
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	/* draw 3d muzzle flash */
	if ((twPtr->MuzzleFlashShapeName != NULL) && (!twPtr->PrimaryIsMeleeWeapon) && (weaponPtr->CurrentState == WEAPONSTATE_FIRING_PRIMARY))
		RenderThisDisplayblock(&PlayersWeaponMuzzleFlash);

	/* draw 3d weapon */
	/* if there is no shape name then return */
	if (twPtr->WeaponShapeName == NULL) {
		return;
	}

	RenderThisDisplayblock(&PlayersWeapon);

	if ((weaponPtr->WeaponIDNumber == WEAPON_ALIEN_CLAW) && (Alien_Visible_Weapon == 0))
	{
		GunMuzzleSightX = (ScreenDescriptorBlock.SDB_Width<<15);
		GunMuzzleSightY = (ScreenDescriptorBlock.SDB_Height<<15);
	}
	else
	{
	    SmartTarget(twPtr->SmartTargetSpeed, 0);
		/* aim gun sight */
	    {
	    	int aimingSpeed=twPtr->GunCrosshairSpeed * NormalFrameTime;
	        AimGunSight(aimingSpeed,twPtr);
		}
	}
}

#if DO_ALIEN_OVERLAY

// UpdateAlienStatusValues: Works out the alien's health as the digits of its HUD.
static void UpdateAlienStatusValues(void)
{
    /* access the extra data hanging off the strategy block */
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
	{
    	int value=playerStatusPtr->Health>>16;	/* stored in 16.16 so shift down */
        ValueOfHUDDigit[ALIEN_HUD_HEALTH_UNITS]=value%10;
		value/=10;
        ValueOfHUDDigit[ALIEN_HUD_HEALTH_TENS]=value%10;
        value/=10;
		ValueOfHUDDigit[ALIEN_HUD_HEALTH_HUNDREDS]=value%10;
	}
}

#endif

// DrawAlienTeeth: Draws the alien's teeth and tongue when it bites: they close on the target and open again as AlienTeethOffset moves.
static void DrawAlienTeeth(void)
{
	/* KJL 14:51:00 08/10/98 - test if bite attack is possible */
	{
		if(GetBitingTarget())
		{
			if (AlienTeethOffset<ONE_FIXED)
			{
				AlienTeethOffset += NormalFrameTime*2;
			}
			if (AlienTeethOffset>ONE_FIXED)
			{
				AlienTeethOffset = ONE_FIXED;
			}
		}
		else
		{
			if (AlienTeethOffset>0)
			{
				AlienTeethOffset -= NormalFrameTime;
			}
			if (AlienTeethOffset<0)
			{
				AlienTeethOffset = 0;
			}
		}
	}

	if (AlienTeethOffset)
	{
		int offsetY;

	   	DISPLAYBLOCK displayblock;

	   	displayblock.ObMat = Global_VDB_Ptr->VDB_Mat;
		TransposeMatrixCH(&displayblock.ObMat);
	   	displayblock.name=NULL;
	   	displayblock.ObEuler.EulerX=0;
	   	displayblock.ObEuler.EulerY=0;
	   	displayblock.ObEuler.EulerZ=0;
	   	displayblock.ObFlags=ObFlag_ArbRot;
	   	displayblock.ObFlags2=0;
	   	displayblock.ObFlags3=0;
	   	displayblock.ObNumLights=0;
	   	displayblock.ObRadius=0;
	   	displayblock.ObMaxX=0;
	   	displayblock.ObMinX=0;
	   	displayblock.ObMaxY=0;
	   	displayblock.ObMinY=0;
	   	displayblock.ObMaxZ=0;
	   	displayblock.ObMinZ=0;
	   	displayblock.ObTxAnimCtrlBlks=NULL;
	   	displayblock.ObEIDPtr=NULL;
	   	displayblock.ObMorphCtrl=NULL;
	   	displayblock.ObStrategyBlock=NULL;
	   	displayblock.ShapeAnimControlBlock=NULL;
	   	displayblock.HModelControlBlock=NULL;
	   	displayblock.ObMyModule=NULL;
	   	displayblock.SpecialFXFlags = 0;
	   	displayblock.SfxPtr=0;

	   	offsetY = MUL_FIXED(GetSin(AlienTeethOffset/64),80);

	   	displayblock.ObShape=GetLoadedShapeMSL("uppertuth@tongue");

		// A tooth whose shape the alien's model file doesn't hold is drawn as nothing (AddShape), and the log says so once.
		// (Added 2026-12-01 for the AvP port.)
		if (displayblock.ObShape < 0)
		{
			ShapeMissing_Say("uppertuth@tongue");
		}

	   	displayblock.ObWorld.vx = 0;
	   	displayblock.ObWorld.vy = -200+offsetY;
	   	displayblock.ObWorld.vz = 80;
	   	displayblock.ObView = displayblock.ObWorld;
	   	{
	   		MATRIXCH myMat = Global_VDB_Ptr->VDB_Mat;
	   		TransposeMatrixCH(&myMat);
	   		RotateVector(&(displayblock.ObWorld), &(myMat));
	   		displayblock.ObWorld.vx += Global_VDB_Ptr->VDB_World.vx;
	   		displayblock.ObWorld.vy += Global_VDB_Ptr->VDB_World.vy;
	   		displayblock.ObWorld.vz += Global_VDB_Ptr->VDB_World.vz;
	   	}

		RenderThisDisplayblock(&displayblock);

	   	displayblock.ObShape=GetLoadedShapeMSL("lowertuth@tongue");

		if (displayblock.ObShape < 0)
		{
			ShapeMissing_Say("lowertuth@tongue");
		}

	   	displayblock.ObWorld.vx = 0;
	   	displayblock.ObWorld.vy = 200-offsetY;
	   	displayblock.ObWorld.vz = 80;
	   	displayblock.ObView = displayblock.ObWorld;
	   	{
	   		MATRIXCH myMat = Global_VDB_Ptr->VDB_Mat;
	   		TransposeMatrixCH(&myMat);
	   		RotateVector(&(displayblock.ObWorld), &(myMat));
	   		displayblock.ObWorld.vx += Global_VDB_Ptr->VDB_World.vx;
	   		displayblock.ObWorld.vy += Global_VDB_Ptr->VDB_World.vy;
	   		displayblock.ObWorld.vz += Global_VDB_Ptr->VDB_World.vz;
	   	}

		RenderThisDisplayblock(&displayblock);
	}
}

/*KJL**************
* Some useful fns *
**************KJL*/

/* returns approx. magnitude */
int Fast2dMagnitude(int dx, int dy)
{
	if (dx<0) dx = -dx;
	if (dy<0) dy = -dy;

	if (dx>dy)
		return dx+dy/3;
	else
		return dy+dx/3;
}



/*KJL*************************
* On screen messaging system *
*************************KJL*/

// NewOnScreenMessage: Shows the text messagePtr on the screen for ON_SCREEN_MESSAGE_LIFETIME, in place of any message still showing.
extern void NewOnScreenMessage(char *messagePtr)
{
	// Words on the screen would be in a run's pictures, so two pictures of the same thing wouldn't match. A hostile run is testing the words themselves.
	if (HudsonRunIsOn && !Hudson_NetIsHostile())
	{
		return;
	}

	GADGET_NewOnScreenMessage(messagePtr);
}

// AimGunSight: Moves the gun's muzzle sight towards where the gun is aimed at the speed given, keeping it inside the weapon's bounds.
static void AimGunSight(int aimingSpeed, TEMPLATE_WEAPON_DATA *twPtr)
{
	int dx,dy,mag;
	int targetX,targetY;
    int boundary = twPtr->SmartTargetRadius*(ScreenDescriptorBlock.SDB_Height/2);

	/* setup target */
    targetX = SmartTargetSightX;
    targetY = SmartTargetSightY;

    /* restrict target to a bounding box */
    {
    	int leftBoundary = (ScreenDescriptorBlock.SDB_Width<<15) - boundary;
        int rightBoundary = (ScreenDescriptorBlock.SDB_Width<<15) + boundary;

	    if (targetX<leftBoundary) targetX=leftBoundary;
    	else if (targetX>rightBoundary)	targetX=rightBoundary;
    }
    {
    	int topBoundary = (ScreenDescriptorBlock.SDB_Height<<15) - boundary;
        int bottomBoundary = (ScreenDescriptorBlock.SDB_Height<<15) + boundary;

	    if (targetY<topBoundary) targetY=topBoundary;
    	else if (targetY>bottomBoundary) targetY=bottomBoundary;
    }

    dx = targetX-GunMuzzleSightX;
  	dy = targetY-GunMuzzleSightY;
    mag = Fast2dMagnitude(dx,dy);

    /* return if no need to move sight */
	if (mag==0) return;

    /* move the sight */
	if (aimingSpeed)
	{
		dx = WideMulNarrowDiv(aimingSpeed,dx,mag);
		dy = WideMulNarrowDiv(aimingSpeed,dy,mag);
	    GunMuzzleSightX += dx;
		GunMuzzleSightY += dy;

	    /* if overshoot target, move sight back */
		if ( (dx>0 && GunMuzzleSightX>targetX) || (dx<0 && GunMuzzleSightX<targetX)	)
		{
	    	GunMuzzleSightX = targetX;
	    }
		if ( (dy>0 && GunMuzzleSightY>targetY) || (dy<0 && GunMuzzleSightY<targetY)	)
		{
	    	GunMuzzleSightY = targetY;
	    }
	}
	else
	{
		GunMuzzleSightX = targetX;
		GunMuzzleSightY = targetY;
	}
	return;
}

/* returns approx. 9 times the magnitude of the vector */
int Fast3dMagnitude(VECTORCH *v)
{
	int dx,dy,dz;

	dx = v->vx;
	if (dx<0) dx = -dx;

	dy = v->vy;
	if (dy<0) dy = -dy;

	dz = v->vz*3;
	if (dz<0) dz = -dz;

	{
		int temp;

		if (dx>dy)
			temp = 3*dx+dy;
		else
			temp = 3*dy+dx;

		if (temp>dz)
			return 3*temp+dz;
		else
			return 3*dz+temp;
	}
}

#define ZOOM_SCALE_0 1.0f
#define ZOOM_SCALE_1 0.4f
#define ZOOM_SCALE_2 0.1f
#define ZOOM_SCALE_3 0.02f

// The field-of-view scales of the predator's zoom levels, from no zoom to the most.
static float ZoomLevels[] = {1.0f,0.4f,0.1f,0.02f};

// MaintainZoomingLevel: Moves the camera's zoom (CameraZoomScale) towards the level the player asked for (CameraZoomLevel), with the zoom sounds and the scan lines while it moves.
void MaintainZoomingLevel(void)
{
	int i;
	float deltaZoom;
	float requestedZoomScale;

	i = 0;
	while (i < 3 && CameraZoomScale<=ZoomLevels[++i]); // stops at the last entry (3): at full zoom it used to read ZoomLevels[4]

	assert(i < 4);

	deltaZoom = (ZoomLevels[i-1] - ZoomLevels[i])*(float)NormalFrameTime/32768.0f;
//	textprint("deltaZoom %f, zone %d\n",deltaZoom,i);

	requestedZoomScale = ZoomLevels[CameraZoomLevel];

	if (requestedZoomScale < CameraZoomScale)
	{
		if (CameraZoomScale == ZoomLevels[i-1])
		{
			Sound_Play(SID_PRED_ZOOM_IN,"h");
		}

		CameraZoomScale -= deltaZoom;
		if (CameraZoomScale < ZoomLevels[i])
		{
			CameraZoomScale = ZoomLevels[i];
		}
		DrawScanlineOverlay = 1;
		ScanlineLevel = (CameraZoomScale - ZoomLevels[i-1])/(ZoomLevels[i]-ZoomLevels[i-1]);
	}
	else if (requestedZoomScale > CameraZoomScale)
	{
		CameraZoomScale = requestedZoomScale;
		DrawScanlineOverlay = 1;
		ScanlineLevel = 1.0f;
		Sound_Play(SID_PRED_ZOOM_OUT,"h");
	}
	else
	{
		DrawScanlineOverlay = 0;
	}
//	textprint("ScanlineLevel %f\n",ScanlineLevel);
}















