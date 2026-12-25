#ifndef bh_corpse_h_included
#define bh_corpse_h_included

#define CORPSE_SIGHTINGS 1

// The data of a corpse, which takes the place of a creature's own data when it dies (or when a corpse is made from a save or another machine): its countdown (timer) and the time until it is valid, four sound handles, its model, the kind of creature it was (Type), its hit location table, how far it is to be torn apart (GibbFactor), the death it plays (This_Death), a predator's cloak and self-destruct countdown, a marine's misfire function, gunflash, template model, weapon, weapon variable and whether it was an android or a real marine, an alien's subtype, its wounds, and whether it died with the trigger held down (DeathFiring).
typedef struct netcorpsedatablock {
	int timer;
	int validityTimer;
	int SoundHandle; /* Just in case. */
	int SoundHandle2;
	int SoundHandle3;
	int SoundHandle4;
	HMODELCONTROLLER HModelController;
	
	AVP_BEHAVIOUR_TYPE Type;
	HITLOCATIONTABLE *hltable;
	int GibbFactor;
	DEATH_DATA *This_Death;
	/* If you're a predator... */
	PRED_CLOAKSTATE CloakStatus;
	int CloakTimer;
	int destructTimer;
	/* If you're a marine... */
	void (*WeaponMisfireFunction)(SECTION_DATA *, int *);
	SECTION_DATA *My_Gunflash_Section;
	SECTION *TemplateRoot;
	struct marine_weapon_data *My_Weapon;
	int weapon_variable;
	int Android;
	int ARealMarine;
	/* If you're an alien... */
	int subtype;

	int Wounds;

	int DeathFiring	:1;
	

}NETCORPSEDATABLOCK;

// Turns the alien into a corpse that plays the death this_death: in a network game the others are told, the alien's data block is replaced by a corpse data block, its model is handed over, the hit location table is chosen by the kind of alien (standard, predalien or praetorian), its sounds are stopped, the death animation starts, and it stops moving and only collides with the level. A death that is electrical plays the electrical death sound. It stays for ALIEN_DYINGTIME.
extern void Convert_Alien_To_Corpse(STRATEGYBLOCK *sbPtr,DEATH_DATA *this_death,DAMAGE_PROFILE* damage);
// Turns the predator into a corpse that plays the death this_death, as Convert_Alien_To_Corpse does: it keeps its cloak, and a predator in the middle of destroying itself keeps its self-destruct countdown; the hit location table is its weapon's; a death that is on the template model changes its model to the template. The others are told, and it stays for PRED_DIETIME.
extern void Convert_Predator_To_Corpse(STRATEGYBLOCK *sbPtr,DEATH_DATA *this_death);
// Turns the marine into a corpse that plays the death this_death, as Convert_Alien_To_Corpse does: it keeps its weapon, gunflash and template model, whether it was an android or a real marine, and that it died firing (a marine in the firing state whose weapon can misfire); the hit location table is its weapon's; a death on the template model changes its model to the template. The others are told, and it stays for MARINE_DYINGTIME.
extern void Convert_Marine_To_Corpse(STRATEGYBLOCK *sbPtr,DEATH_DATA *this_death);
// Turns the xenoborg into a corpse that plays the death this_death, as Convert_Alien_To_Corpse does. It stays for XENO_DYINGTIME.
extern void Convert_Xenoborg_To_Corpse(STRATEGYBLOCK *sbPtr,DEATH_DATA *this_death);
// Runs a corpse each frame: counts its time down, and when that runs out stops its sounds, makes the player's own corpse pointer empty if it was that, destroys it and tells the network. Meanwhile, if it is not drawn it keeps its model moving (ProveHModel_Far); a marine's scream stops when it loses its head; a predator's cloak carries on switching off; a marine that died firing keeps its gunflash going, and a marine's weapons are cut off to the template model when the animation says so; its fire sound plays while it is burning and moves with it; marine corpses are noticed by living marines (Marine_CorpseSightingTest); and a predator that was destroying itself explodes when its countdown ends.
extern void CorpseBehaveFun(STRATEGYBLOCK *sbPtr);
// Makes the corpse drawn: a display block for it, with its place and turn and its model (ProveHModel); a corpse whose model was never made stays far.
extern void MakeCorpseNear(STRATEGYBLOCK *sbPtr);
// Takes the corpse's display block away, so it is no longer drawn.
extern void MakeCorpseFar(STRATEGYBLOCK *sbPtr);
// Records a hit on a corpse: the wounds are added to its wounds, and for a marine player's corpse or an alien's the damage (an explosion, a heavy burst of bullets, or a forced boom, according to the kind) can raise its GibbFactor, so that it is torn apart. A predator's or xenoborg's corpse is only given the wounds.
extern void CorpseIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, int wounds,SECTION_DATA *Section,VECTORCH *incoming);

#define CORPSE_EXPIRY_TIME		(ONE_FIXED*10)
#define CORPSE_VALIDITY_TIME	(ONE_FIXED>>2)
#define ALIEN_DYINGTIME			(ONE_FIXED*8)
#define PRED_DIETIME			(ONE_FIXED*16)
#define MARINE_DYINGTIME		(ONE_FIXED*16)
#define XENO_DYINGTIME			(ONE_FIXED*8)
#define AGUN_DYINGTIME			(ONE_FIXED*8)
#define HDEBRIS_LIFETIME		(ONE_FIXED*8)
/* Was (ONE_FIXED*3)... */

#endif
