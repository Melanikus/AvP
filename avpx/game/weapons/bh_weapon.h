
/***** bh_weap.h *****/

#include "particle.h"

// Makes the thing that flies for a kind of ammunition the player fires: the grenade of the kind the grenade launcher has chosen, a pulse grenade, a rocket, a disc, a spear bolt, a pistol bolt, an energy bolt, flame or alien spit. The player's disc is made elsewhere.
extern void FireProjectileAmmo(enum AMMO_ID AmmoID);
// What a disc does each frame: it bounces off what makes it bounce and sparks, explodes on a creature, when its time is up, or when it hits the level, and while it flies it spins with its sound and goes for a target in sight.
extern void FrisbeeBehaviour(STRATEGYBLOCK *sbPtr);
// What a rocket does each frame: leaves its trail, and when it touches something or its time is up, harms what it hit, makes its explosion, plays the sound, tells other machines and removes itself.
extern void RocketBehaviour(STRATEGYBLOCK *sbPtr);
// What a standard grenade does each frame: leaves its trail, bounces with a sound off what it hits, explodes when it touches a creature or its time is up, and then harms what is near, plays the sound, tells other machines and removes itself.
extern void GrenadeBehaviour(STRATEGYBLOCK *sbPtr);
// What a thrown fire bottle does each frame: counts its time down, and when it hits something or its time is up, makes its burst of fire, harms what is near, plays the sound, tells other machines and removes itself.
extern void MolotovBehaviour(STRATEGYBLOCK *sbPtr);
// What the pulse rifle's grenade does each frame: leaves its trail, and when it touches something or its time is up, harms what it hit, makes its explosion, plays the sound, tells other machines and removes itself.
extern void PulseGrenadeBehaviour(STRATEGYBLOCK *sbPtr);
// What a proximity grenade does each frame: it flies, sticks to what it hits, arms itself, and when something that counts comes near it starts its countdown and then explodes, harming what is near.
extern void ProximityGrenadeBehaviour(STRATEGYBLOCK *sbPtr);
// What a flare does each frame: burns with a light and sparks, sticks where it hits and burns on, and when its life is up it stops its sound and is removed.
extern void FlareGrenadeBehaviour(STRATEGYBLOCK *sbPtr);
// What a cluster grenade does each frame: as a standard grenade, but when it goes off it makes the burst of flying pieces and a set of fragmentation grenades from its place.
extern void ClusterGrenadeBehaviour(STRATEGYBLOCK *sbPtr);
// What a xenoborg's energy bolt does each frame: counts its time down, and when it hits something harms it by the xenoborg's damage, tells other machines and removes itself.
extern void XenoborgEnergyBoltBehaviour(STRATEGYBLOCK *sbPtr);
// What a Predator energy bolt does each frame: leaves its glowing trail, and when it hits something or its time is up harms it by its own damage and blast, makes its plasma burst, tells other machines and removes itself.
extern void PredatorEnergyBoltBehaviour(STRATEGYBLOCK *sbPtr);
// What a globule of alien spit does each frame: counts its time down, and when it hits something harms it, plays a sound, tells other machines and removes itself.
extern void AlienSpitBehaviour(STRATEGYBLOCK *sbPtr);
// What the disc a creature throws does each frame. It does nothing now: its old code is switched off, and creatures' discs run as the player's does (DiscBehaviour_SeekTrack).
extern void NPCDiscBehaviour(STRATEGYBLOCK *sbPtr);
// What the Predator's disc does each frame: while it flies it spins with its sound, homes on its target (or on the player when it is coming back), bounces off the level and harms what it hits; a disc stuck in the level is caught by the player who comes close to it, who gets the disc back with the catching sound, and it is removed.
extern void DiscBehaviour_SeekTrack(STRATEGYBLOCK *sbPtr);
// What the Predator pistol's bolt does each frame: counts its time down, and when it hits something harms it, makes a burst of flechettes, tells other machines and removes itself.
extern void PPPlasmaBoltBehaviour(STRATEGYBLOCK *sbPtr);
// What a speargun bolt does each frame: flies and, when it hits a wall, sticks in it for 20 seconds; when it hits a creature it harms it, tells other machines and removes itself.
extern void SpeargunBoltBehaviour(STRATEGYBLOCK *sbPtr);
// Makes the flame of a flamethrower for this frame: as time passes, burning particles from the base position, thrown in a spread along the way the weapon points.
extern void FireFlameThrower(VECTORCH *position,VECTORCH *base_offset,MATRIXCH *orientmat, int player, int *timer);
// Makes the flame of another machine's player's flamethrower for this frame, as the particles of FireFlameThrower but for a player who is not here.
extern void FireNetGhostFlameThrower(VECTORCH *positionPtr, MATRIXCH *orientMatPtr);
// Makes a thrown fire bottle at the part of the model that holds it, with its model and its dynamics, and a push in the gun's own directions. Gives its display block, or none if there is no room.
extern DISPLAYBLOCK *SpawnMolotovCocktail(SECTION_DATA *root, MATRIXCH *master_orient);
// Defined in inventory.cpp: turns a disc behaviour into a pickup of disc ammunition at the disc's place, made from the disc's own model part.
void Convert_Disc_To_Pickup(STRATEGYBLOCK *sbPtr);
// Makes the flechettes of the Predator pistol's burst for this frame: as time passes, particles from the base position in a narrow spread along the way it points, which harm what they hit only if they are damaging ones.
void FirePredPistolFlechettes(VECTORCH *base_position,VECTORCH *base_offset,MATRIXCH *orientmat,int player,int *timer,BOOL damaging);
// What the disc launcher's energy bolt does each frame: leaves its trail, and when it hits something or its time is up, harms it and what is near, makes its plasma burst, tells other machines and removes itself.
extern void FrisbeeEnergyBoltBehaviour(STRATEGYBLOCK *sbPtr);

// Whether this object is part of the level itself: nothing, or something that belongs to a module. Gives 1 if so.
extern int SBIsEnvironment(STRATEGYBLOCK *sbPtr);

// A thing that flies and is removed when its time is up or it hits something: its time left.
typedef struct OneShotBehaviourType
{
	int counter;
} ONE_SHOT_BEHAV_BLOCK;

// The state of a Predator pistol bolt, a rocket or a pulse grenade: its time left and whether it is the player's.
typedef struct PredPistolBehaviourType
{
	int counter;
	int player;
} PREDPISTOL_BEHAV_BLOCK;

// The state of a grenade: its time left and whether it bounced last frame.
typedef struct GrenadeBehaviourType
{
	int counter;
	int bouncelastframe;
} GRENADE_BEHAV_BLOCK;

// The state of a flare: its life left, the time to the next burst of sparks, its sound and whether it has stuck to a surface and the network has not yet been told.
typedef struct
{
	int LifeTimeRemaining;
	int ParticleGenerationTimer;
	int SoundHandle;

	/*
	becomeStuck set when flare hits wall.
	gets reset once a network message about it has been sent
	*/
	unsigned int becomeStuck:1;

} FLARE_BEHAV_BLOCK;

// The state of a proximity grenade: its life left, the time to its next sound and the sound that is playing.
typedef struct
{
	int LifeTimeRemaining;
	int SoundGenerationTimer;
	int SoundHandle;

} PROX_GRENADE_BEHAV_BLOCK;

// The state of an energy bolt: its time left, its damage, the size of its blast, whether it is the player's and its sound.
typedef struct CasterBoltBehaviourType
{
	int counter;
	DAMAGE_PROFILE damage;
	int blast_radius;
	int player;
	int soundHandle;
} CASTER_BOLT_BEHAV_BLOCK;

// The state of a thrown fire bottle: its time left and the animated model of the bottle.
typedef struct MolotovBehaviourType {
	int counter;
	HMODELCONTROLLER HModelController;
} MOLOTOV_BEHAV_BLOCK;

// The state of a marine's disc: its time left, its model, its sound, whether and how often it bounced and its laser beam.
typedef struct FrisbeeBehaviourType
{
	int counter;
	HMODELCONTROLLER HModelController;
	int soundHandle;
	int Bounced :1;
	int bounces;

	LASER_BEAM_DESC Laser;

} FRISBEE_BEHAV_BLOCK;

// The state of the Predator's disc: its time left, its target and the names of this one, the last one and the last one it damaged, its model and sound, whether it is to destroy itself, is stuck or has bounced, and how often it bounced.
typedef struct PCPredDiscBehaviourType
{
	int counter;
	STRATEGYBLOCK *Target;
	char Target_SBname[SB_NAME_LENGTH];
	char Prev_Target_SBname[SB_NAME_LENGTH];
	char Prev_Damaged_SBname[SB_NAME_LENGTH];
	HMODELCONTROLLER HModelController;
	int soundHandle;
	int Destruct:1;
	int Stuck	:1;
	int Bounced :1;
	int bounces;


} PC_PRED_DISC_BEHAV_BLOCK;

// The state of a speargun bolt: its time left, its facing and place, the model of the fragment it passed through, what it is stuck in and whether it passed through a fragment.
typedef struct SpearBehaviourType
{
	int counter;
	MATRIXCH Orient;
	VECTORCH Position;
	HMODELCONTROLLER HierarchicalFragment;
	int Android;

	/* behaviour type of parent object, e.g. I_BehaviourAlien */
	AVP_BEHAVIOUR_TYPE Type;
	int SubType;

	unsigned int SpearThroughFragment;
	unsigned int Stuck :1;

} SPEAR_BEHAV_BLOCK;

#define FLARE_LIFETIME 16
#define FLARE_PARTICLE_GENERATION_TIME (ONE_FIXED/120)

#define FRAG_LIFETIME 65536

#define NO_OF_FRAGS_IN_CLUSTER_BOMB 6

#define PROX_GRENADE_TRIGGER_TIME (ONE_FIXED/4)
#define PROX_GRENADE_RANGE (4000)
#define PROX_GRENADE_SOUND_GENERATION_TIME 65536
#define PROX_GRENADE_LIFETIME (20)
