// Modified 2026-11-07 for the AvP port:
//   whether a marine's shoulder lamp is on goes to the other machines in a bit the message already had free
// Modified 2026-11-06 for the AvP port:
//   an NPC ghost remembers its clothes and its beams
// Modified 2026-11-08 for the AvP port:
//   a ghost remembers when its last news came, for the report's line on figures that wait for news
/*---------------------------Patrick 28/3/97----------------------------
  Header for Multi-Player ghost object support header
  ----------------------------------------------------------------------*/
#ifndef pldghost_h_included
#define pldghost_h_included

#include "pvisible.h"
#include "pldnet.h"
#include "net_watch.h"

/*---------------------------Patrick 28/3/97----------------------------
  Structures for ghosts and ghost data blocks
  ----------------------------------------------------------------------*/

extern bool AlienModelIsLoaded(int alienType);   // whether the model for this kind of alien is loaded: a message names the kind, and a level loads only the ones it uses

// A ghost: this machine's copy of something another machine owns, a player or one of its objects, an NPC or a corpse, kept up from that machine's messages.
typedef struct netghostdatablock
{
	NetID playerId;
	signed int playerObjectId; /* -1 == player, all other numbers used for objects */
	AVP_BEHAVIOUR_TYPE type;
	INANIMATEOBJECT_TYPE IOType;
	int npcClothesDrawn;	/* an NPC marine's ghost: the set of clothes it has, plus one. 0 until it has been told. */
	unsigned char npcXenoBeams;	/* an NPC xenoborg's ghost: which of his beams are on, one bit each: see kNpcXenoBeamHead */
	int subtype;
	SHAPEANIMATIONCONTROLLER ShpAnimCtrl;

	/* KJL 17:33:41 22/01/99 - I've made this a union because I needed a storage space,
	and the currentAnimSequence is only used by specific objects */
//	union
//	{
		int currentAnimSequence;
//		int EventCounter; // used by grenades
//	};
	
	DISPLAYBLOCK *myGunFlash;
	SECTION_DATA *GunflashSectionPtr;
	int GunFlashFrameStamp;
	int CurrentWeapon;

	int SoundHandle;
	int SoundHandle2;
	int SoundHandle3;
	int SoundHandle4;
	int integrity;
	int timer;

	int FlameHitCount;//number of fire particles that have hit since last frame
	int FlechetteHitCount;//number of flechette particles that have hit since last frame

	HMODELCONTROLLER HModelController;
	HITLOCATIONTABLE *hltable;
	
	int CloakingEffectiveness;

	unsigned int lampDecidedAt;  // when this machine last decided whether an NPC marine's lamp is on, by Platform_Milliseconds: 0 until it first does
	int lampLightTimes;           // how many times in a row it has found it clearly light where he is: see LampPick_MarineWantsItOn

	unsigned int IgnitionHandshaking :1;

	unsigned int invulnerable :1; //for netghost's of players
	unsigned int lampOn :1;       // a marine's shoulder lamp is on: a player's as his own machine says, an NPC marine's as this one decides. Drawing chooses the nearest few
	unsigned int onlyValidFar:1; //set for alien ai that are far from everyone
	unsigned int soundStartFlag:1;

	#if EXTRAPOLATION_TEST
	VECTORCH velocity;
	int extrapTimerLast;
	int extrapTimer;
	unsigned int lastTimeRead;
	#endif

	// For the 10-second report's line on figures that wait for news (net_watch.h): when its last news came, where it was drawn before the
	// first news of this frame, and whether news came this frame. All zeros when the ghost is made, which means no news yet.
	NetFigureNews news;
	VECTORCH placeBeforeNews;
	unsigned char newsThisFrame;
}NETGHOSTDATABLOCK;

// A message about this ghost has come, and drawnAt is where it's drawn before the message moves it. Only the frame's first message is
// kept, so that the jump the report gives is the whole of what the frame's news did. PlayerGhostExtrapolation counts it, after the
// frame's messages are all in.
inline void Ghost_NewsCame(NETGHOSTDATABLOCK *ghostData, const VECTORCH *drawnAt)
{
	if (!ghostData->newsThisFrame)
	{
		ghostData->placeBeforeNews = *drawnAt;
		ghostData->newsThisFrame = 1;
	}
}

/*---------------------------Patrick 28/3/97----------------------------
  Protoypes
  ----------------------------------------------------------------------*/
extern void UpdateGhost(STRATEGYBLOCK *sbPtr,VECTORCH *position,EULER *orientation,int sequence, int special);
extern void RemoveGhost(STRATEGYBLOCK *sbPtr);   // removes a ghost; a facehugger ghost on this player lets go first
extern void RemovePlayersGhosts(NetID id);   // removes a player's ghost and all its other ghosts, as when that player leaves the game
extern void RemovePlayerGhost(NetID id);   // declared only: there is no such function
extern STRATEGYBLOCK *FindGhost(NetID Id, int obId);   // the ghost with this player ID and object ID; NULL if there is none
extern STRATEGYBLOCK *CreateNetGhost(NetID playerId, int objectId, VECTORCH *position, EULER* orientation, AVP_BEHAVIOUR_TYPE type, unsigned char IOType, unsigned char subtype);   // a new ghost; NULL, with nothing made, when it can't be (pldghost.cpp says when)
extern void MakeGhostNear(STRATEGYBLOCK *sbPtr);   // a ghost that has come into sight gets its display block (the visibility code calls it)
extern void MakeGhostFar(STRATEGYBLOCK *sbPtr);   // a ghost that has gone out of sight loses its display block (the other half of MakeGhostNear, above)
extern void DamageNetworkGhost(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, SECTION_DATA *section,VECTORCH* incoming);   // damage to a ghost is sent to the machine that owns it, which applies it
extern void HandleGhostGunFlashEffect(STRATEGYBLOCK *sbPtr, int gunFlashOn);   // a player ghost's muzzle flash, as its last message said
extern void HandlePlayerGhostWeaponSound(STRATEGYBLOCK *sbPtr, int weapon, int firingPrimary, int firingSecondary);   // a player ghost's weapon sounds, as its last message said
extern void HandleWeaponElevation(STRATEGYBLOCK *sbPtr, int elevation, int weapon);   // a player ghost's gun follows where its player looks
extern void MaintainGhosts(void);   // each frame while playing: each ghost's integrity runs down and one that runs out goes; a flare keeps its sparks and light, a proximity grenade its warning sounds
extern void HandleGhostAutoGunMuzzleFlash(STRATEGYBLOCK *sbPtr, int firing);   // an autogun ghost's muzzle flash: made while it fires, kept at its barrel, and taken away when it stops
// An autogun ghost's sound: the sentry gun's while it fires, then its end, once.
extern void HandleGhostAutoGunSound(STRATEGYBLOCK *sbPtr, int firing);
extern void MaintainGhostCloakingStatus(STRATEGYBLOCK *sbPtr, int IsCloaked);   // a predator ghost's cloak, as its last message said
extern void MaintainGhostFireStatus(STRATEGYBLOCK *sbPtr, int IsOnFire);   // a ghost's burning follows what the machine that owns it says: set alight when its messages say so, and put out when they stop saying so

extern void NetGhostBehaviour(STRATEGYBLOCK *sbPtr);   // each frame, a ghost's own behaviour
extern void KillGhost(STRATEGYBLOCK *sbPtr, int objectId);   // kills a ghost, to leave a corpse
extern int Deduce_PlayerDeathSequence(void);   // a death for this player's own body: one of eight at random, its code even when crouched and the odd one after it when standing
extern STRATEGYBLOCK *MakeNewCorpse();   // this player's own corpse as it dies, where it stands
extern void ApplyGhostCorpseDeathAnim(STRATEGYBLOCK *sbPtr,int deathId);   // a corpse ghost's death, by the death's code from the machine that owns it
extern void ApplyCorpseDeathAnim(STRATEGYBLOCK *sbPtr,int deathId);   // the same for this machine's own corpse (a NETCORPSEDATABLOCK), by its death's code

extern int Deduce_PlayerMarineDeathSequence(STRATEGYBLOCK* sbPtr,DAMAGE_PROFILE* damage,int multiple,VECTORCH* incoming);   // which death this player's marine corpse plays, from the damage that killed it, how much of it there was and where it came from: the death's code
extern int Deduce_PlayerAlienDeathSequence(STRATEGYBLOCK* sbPtr,DAMAGE_PROFILE* damage,int multiple,VECTORCH* incoming);   // which death this player's alien corpse plays, from the damage that killed it, how much of it there was and where it came from: the death's code
extern int Deduce_PlayerPredatorDeathSequence(STRATEGYBLOCK* sbPtr,DAMAGE_PROFILE* damage,int multiple,VECTORCH* incoming);   // which death this player's predator corpse plays, from the damage that killed it, how much of it there was and where it came from: the death's code

extern void UpdateAlienAIGhost(STRATEGYBLOCK *sbPtr,VECTORCH *position,EULER *orientation,int sequence_type,int sub_sequence, int sequence_length);   // an alien NPC ghost's place, facing and sequence, as the host says (UpdateGhost's, with the sequence's type and length)
extern void KillAlienAIGhost(STRATEGYBLOCK *sbPtr,int death_code,int death_time,int GibbFactor);   // an alien NPC ghost dies as the host says, and becomes a corpse with the death its code names

extern void Convert_DiscGhost_To_PickupGhost(STRATEGYBLOCK *sbPtr);   // a smart disc ghost becomes the disc's ammunition, a pickup: it stops, and its model becomes its disc's plain shape
extern void PlayHitDeltaOnGhost(STRATEGYBLOCK *sbPtr,char delta_seq,char delta_sub_seq);   // a player ghost flinches: the hit sequence its message named plays on its model, if the model has it
extern void PlayOtherSound(enum soundindex SoundIndex, VECTORCH *position, int explosion);   // a sound a ghost's owner said to play, where it was played: an explosion's at Ghost_Explosion_SoundData's range, any other at the sound's own
void CreateMarineHModel(NETGHOSTDATABLOCK *ghostDataPtr, int weapon);   // a marine ghost's model for the gun it holds (MarineBodyForGun), in its player's clothes, standing, with its muzzle flash's section, its elevation and hit sequences, and the marine's hit table
void CreateAlienHModel(NETGHOSTDATABLOCK *ghostDataPtr,int alienType);   // an alien ghost's model for its kind (a predalien, a praetorian, or the alien), standing, with its elevation sequence off and its kind's hit table
void CreatePredatorHModel(NETGHOSTDATABLOCK *ghostDataPtr, int weapon);   // a predator ghost's model for the weapon it holds (PredatorBodyForGun), standing, with its elevation sequence off, its hit sequence if the model has one, and the predator's hit table

/*---------------------------Patrick 29/3/97----------------------------
  Defines
  ----------------------------------------------------------------------*/
#define GHOST_PLAYEROBJECTID	-1
#define PLAYERGHOST_NUMBEROFFRAGMENTS			10
#define GHOST_INTEGRITY							(ONE_FIXED*8)

#define MPPRED_MUZZLEFLASHOFFSET_INFRONT		800
#define MPPRED_MUZZLEFLASHOFFSET_ACROSS			200
#define MPPRED_MUZZLEFLASHOFFSET_UP				100
#define MPPRED_MUZZLEFLASHOFFSET_INFRONT_CROUCH	1000
#define MPPRED_MUZZLEFLASHOFFSET_ACROSS_CROUCH	200
#define MPPRED_MUZZLEFLASHOFFSET_UP_CROUCH		0

#define MPMARINE_MUZZLEFLASHOFFSET_INFRONT			1100
#define MPMARINE_MUZZLEFLASHOFFSET_ACROSS			200
#define MPMARINE_MUZZLEFLASHOFFSET_UP				0
#define MPMARINE_MUZZLEFLASHOFFSET_INFRONT_CROUCHED	400
#define MPMARINE_MUZZLEFLASHOFFSET_ACROSS_CROUCHED	300
#define MPMARINE_MUZZLEFLASHOFFSET_UP_CROUCHED		(-400)
#define MPMARINE_MUZZLEFLASHOFFSET_INFRONT_RUNNING	1100
#define MPMARINE_MUZZLEFLASHOFFSET_ACROSS_RUNNING	50
#define MPMARINE_MUZZLEFLASHOFFSET_UP_RUNNING		400


/*---------------------------Patrick 28/3/97----------------------------
  Globals
  ----------------------------------------------------------------------*/

#endif

