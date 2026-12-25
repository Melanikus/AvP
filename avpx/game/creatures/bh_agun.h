// RWH - the autogun code

/* CDF 25/7/98 - Heaven help us. */

// Runs a sentry gun each frame: with no module it destroys itself; its velocity is set to 0; it drops a target that is gone, is no longer one to shoot at or cannot be seen, and, when it has none and is near, looks for one (Autogun_GetNewTarget). In its tracking state it swings its gun left and right while it has no target and aims at the target when it has one; when inactive it centres the gun and ignores targets; when disabled it counts its dying time down and is destroyed when it is over. It then moves the gun's pan and tilt to match, plays the whirr of the motors near the player, and fires (AGun_MaintainGun) with the firing sounds and animations.
extern void AutoGunBehaveFun(STRATEGYBLOCK* ag_sbptr);
// Sets up a sentry gun from the level's data (bhdata): it is removed in a network game unless that plays the same as single player; it takes its name and place from the data, gets a dynamics block of the sprite NPC kind (mass 10000), the NPC data of a sentry gun, its starting ammunition, its death target and whether it starts inactive; its model is the "gun" of the "sentry" hierarchy with two delta animations for pan and tilt. With no model, no module or no blocks, it is removed.
extern void AutoGunBehaveInit(void* bhdata, STRATEGYBLOCK* sbptr);
//extern void CreatePlayerAutogun(void);

// Makes the gun drawn: a display block for it, at its place and turn, with its model, a velocity of 0 and the gun marked as near.
void MakeSentrygunNear(STRATEGYBLOCK *sbPtr);
// Takes the gun's display block away, removes any gun flash, and marks the gun as far; a gun that is not disabled starts its state timer again; its velocity is set to 0.
void MakeSentrygunFar(STRATEGYBLOCK *sbPtr);
// Whether a target is inside a sentry gun's cone of view: 1 if so, given the offset from the gun to the target in the gun's own directions; the view is 180 degrees across and 90 up and down.
int AGunSight_FrustumReject(VECTORCH *localOffset);
// Deals with a hit on a sentry gun: when its health has run out and it is not disabled yet, it is killed (the explosion sound, the network told, its state disabled for AGUN_DYINGTIME, sparks, and its death target asked to change state).
void AGunIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, int wounds,VECTORCH *incoming);

// What a sentry gun is doing: disabled (destroyed and sinking away), tracking (shooting at targets and swinging to look for them) or inactive (its gun centred, no target).
typedef enum {
	I_disabled,
	I_tracking,
	I_inactive,
}AG_STATE;

// The data of a sentry gun: its state and timer, its model and the pan and tilt animations of its gun, its target (the strategy block and its name), where it is tracking, the gun's pan and tilt, its gun flash, the incident flag and timer, its ammunition, the rounds fired and the volley fired, two sound handles, whether it is firing, whether the whirr is on, a delay before firing (Drama), flags (made by the player, which way it is panning and tilting, whether it is far, whether it is on target now and last frame), and the death target: the name, the block and the request it is sent.
typedef struct autogun_behaviour_block
{
	AG_STATE behaviourState;
	int stateTimer;

	HMODELCONTROLLER HModelController;
	DELTA_CONTROLLER *gun_pan;
	DELTA_CONTROLLER *gun_tilt;

	STRATEGYBLOCK *Target;
	char Target_SBname[SB_NAME_LENGTH];
	/* A level of indirection for better control. */
	VECTORCH targetTrackPos;

	int Gun_Pan;
	int Gun_Tilt;
	DISPLAYBLOCK *GunFlash;

	int incidentFlag;
	int incidentTimer;

	int ammo;
	int roundsFired;
	int volleyFired;

  	int soundHandle;
  	int soundHandle2;
	int Firing;
	int WhirrSoundOn;
	int Drama;

  	unsigned int createdByPlayer:1;
	unsigned int gunpandir	:1;
	unsigned int guntiltdir	:1;
	unsigned int IAmFar	:1;

	unsigned int OnTarget	:1;
	unsigned int OnTarget_LastFrame	:1;

	char death_target_ID[SB_NAME_LENGTH];
	STRATEGYBLOCK* death_target_sbptr;
	int death_target_request;

}AUTOGUN_STATUS_BLOCK;


// What the level file holds for one sentry gun: its place and turn, its ammunition, its shape, whether it starts inactive, its name, and the name and request of its death target.
typedef struct autogun_tools_template
{
	VECTORCH position;
	EULER orientation;

	int ammo;
	int shapenum;
	int startInactive;

	char nameID[SB_NAME_LENGTH];

	char death_target_ID[SB_NAME_LENGTH];
	int death_target_request;

}AUTOGUN_TOOLS_TEMPLATE;

#define SGUN_PITCH_GIMBALL		(1024)
#define SGUN_PAN_GIMBALL		(1024)
#define AGUN_NEAR_VIEW_WIDTH	500		/* mm */

#define AGUN_ROF		(30)
#define AGUN_VOLLEYSIZE	(15)
