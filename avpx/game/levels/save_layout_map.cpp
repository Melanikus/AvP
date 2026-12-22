// save_layout_map.cpp: the table of the kinds that have a map, the maps that kinds share, and the two passes savegame.cpp calls. See save_layout_map.h for what
// and why. Written 2026-12-22 for the AvP port.
#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "dynblock.h"
#include "hmodel.h"
#include "bh_ais.h"
#include "savegame.h"

#include "save_layout_map.h"
#include "save_layout_convert.h"
#include "logstring.h"

// The maps that kinds share (the dynamics block, the damage block, the obstruction report) are in save_layout_shared.cpp: a test that compiles one game file that holds a
// kind needs only that, not this file and with it every other kind.

// ---- the kinds, in groups: each kind's object is defined beside its struct (the structs are defined in the game's .cpp files) ----------------------
// A group's commit adds its lines to its own section here (the object, and the table row). The behaviour type of a strategy block names its kind: the struct
// that the behaviour's LoadStrategy_ function reads (savegame.cpp's switch on header->bhvr_type, and each loader's own cast). MOLOTOV_SAVE_BLOCK has no map:
// the game saves a molotov in a PULSE_GRENADE_SAVE_BLOCK (bh_weapon.cpp, SaveStrategy_Molotov), and its own struct is not used.

// the first group: the layer's own: the example, and the odd ones (a long, a lot of pointers)
extern const SaveLayoutKind kSaveLayoutAlien;
extern const SaveLayoutKind kSaveLayoutPlayer;      // player.cpp: the player's block (weapon slots, and the older block from when there were 11)
extern const SaveLayoutKind kSaveLayoutLightFx;     // bh_light_fx.cpp: four longs

// the creatures group: AGUN, CORPSE, FACE_HUGGER, MARINE, PREDATOR, QUEEN, XENOBORG
extern const SaveLayoutKind kSaveLayoutAutogun;
extern const SaveLayoutKind kSaveLayoutCorpse;
extern const SaveLayoutKind kSaveLayoutFaceHugger;
extern const SaveLayoutKind kSaveLayoutMarine;
extern const SaveLayoutKind kSaveLayoutPredator;
extern const SaveLayoutKind kSaveLayoutQueen;
extern const SaveLayoutKind kSaveLayoutXenoborg;

// the grenades and rockets group: GRENADE, CLUSTER_GRENADE, FLARE_GRENADE, PROX_GRENADE, ROCKET, PPPLASMA, PULSE_GRENADE (also the molotov), M79_GRENADE
// (bh_weapon.cpp and weapon_m79.cpp: each is 356 bytes in the file, the strategy header, two ints, the dynamics block at 28)
extern const SaveLayoutKind kSaveLayoutGrenade;
extern const SaveLayoutKind kSaveLayoutClusterGrenade;
extern const SaveLayoutKind kSaveLayoutFlareGrenade;
extern const SaveLayoutKind kSaveLayoutProxGrenade;
extern const SaveLayoutKind kSaveLayoutRocket;
extern const SaveLayoutKind kSaveLayoutPPPlasma;
extern const SaveLayoutKind kSaveLayoutPulseGrenade;
extern const SaveLayoutKind kSaveLayoutM79Grenade;

// the rest: PREDATOR_ENERGY_BOLT, PREDATOR_DISC, SPEAR_BOLT, FRISBEE, GRAPPLE, DEBRIS, HIER_DEBRIS, INANIMATE_OBJECT, PLATFORM_LIFT
extern const SaveLayoutKind kSaveLayoutPredatorEnergyBolt;
extern const SaveLayoutKind kSaveLayoutPredatorDisc;
extern const SaveLayoutKind kSaveLayoutSpearBolt;
extern const SaveLayoutKind kSaveLayoutFrisbee;
extern const SaveLayoutKind kSaveLayoutGrapple;
extern const SaveLayoutKind kSaveLayoutDebris;
extern const SaveLayoutKind kSaveLayoutHierDebris;
extern const SaveLayoutKind kSaveLayoutInanimateObject;
extern const SaveLayoutKind kSaveLayoutPlatformLift;

struct SaveLayoutEntry
{
	int behaviour;
	const SaveLayoutKind *kind;
};

static const SaveLayoutEntry kEntries[] =
{
	// the layer's own
	{ I_BehaviourAlien, &kSaveLayoutAlien },
	{ I_BehaviourMarinePlayer, &kSaveLayoutPlayer },
	{ I_BehaviourLightFX, &kSaveLayoutLightFx },

	// the creatures group
	{ I_BehaviourAutoGun, &kSaveLayoutAutogun },
	{ I_BehaviourNetCorpse, &kSaveLayoutCorpse },
	{ I_BehaviourFaceHugger, &kSaveLayoutFaceHugger },
	{ I_BehaviourMarine, &kSaveLayoutMarine },
	{ I_BehaviourPredator, &kSaveLayoutPredator },
	{ I_BehaviourQueenAlien, &kSaveLayoutQueen },
	{ I_BehaviourXenoborg, &kSaveLayoutXenoborg },

	// the grenades and rockets group: each behaviour that savegame.cpp's switch sends to one of their loaders
	{ I_BehaviourGrenade, &kSaveLayoutGrenade },
	{ I_BehaviourClusterGrenade, &kSaveLayoutClusterGrenade },
	{ I_BehaviourFlareGrenade, &kSaveLayoutFlareGrenade },
	{ I_BehaviourProximityGrenade, &kSaveLayoutProxGrenade },
	{ I_BehaviourRocket, &kSaveLayoutRocket },
	{ I_BehaviourPPPlasmaBolt, &kSaveLayoutPPPlasma },
	{ I_BehaviourPulseGrenade, &kSaveLayoutPulseGrenade },
	{ I_BehaviourMolotov, &kSaveLayoutPulseGrenade },        // LoadStrategy_Molotov reads a PULSE_GRENADE_SAVE_BLOCK
	{ I_BehaviourM79Grenade, &kSaveLayoutM79Grenade },
	{ I_BehaviourM79FireGrenade, &kSaveLayoutM79Grenade },
	{ I_BehaviourM79FragGrenade, &kSaveLayoutM79Grenade },

	// the rest (the frisbee's energy bolt is saved in a predator energy bolt's block)
	{ I_BehaviourPredatorEnergyBolt, &kSaveLayoutPredatorEnergyBolt },
	{ I_BehaviourFrisbeeEnergyBolt, &kSaveLayoutPredatorEnergyBolt },
	{ I_BehaviourPredatorDisc_SeekTrack, &kSaveLayoutPredatorDisc },
	{ I_BehaviourSpeargunBolt, &kSaveLayoutSpearBolt },
	{ I_BehaviourFrisbee, &kSaveLayoutFrisbee },
	{ I_BehaviourGrapplingHook, &kSaveLayoutGrapple },
	{ I_BehaviourFragment, &kSaveLayoutDebris },
	{ I_BehaviourHierarchicalFragment, &kSaveLayoutHierDebris },
	{ I_BehaviourInanimateObject, &kSaveLayoutInanimateObject },
	{ I_BehaviourPlatform, &kSaveLayoutPlatformLift },
};

const SaveLayoutKind *SaveLayout_KindOfStrategy(int behaviourType)
{
	for (const SaveLayoutEntry &entry : kEntries)
	{
		if (entry.behaviour == behaviourType)
		{
			return entry.kind;
		}
	}

	return nullptr;
}

bool SaveLayout_KindsAreConsistent(std::string *why)
{
	for (const SaveLayoutEntry &entry : kEntries)
	{
		const SaveLayoutKind *const kind = entry.kind;

		// an object that no file defines (with a linker told to leave out what is missing) reads as zeros
		if (!kind || kind->fileSize == 0 || kind->nativeSize == 0 || !kind->regions)
		{
			*why = "the row of behaviour " + std::to_string(entry.behaviour) + " names a kind that has no size or no regions (its object is not defined where the program is linked)";
			return false;
		}

		std::string inner;

		if (!SaveLayout_KindIsConsistent(*kind, &inner))
		{
			*why = "the kind of behaviour " + std::to_string(entry.behaviour) + ": " + inner;
			return false;
		}
	}

	return true;
}

// A DEBUG BUILD of the game holds the table to itself once, at its first save or load (a mistake in a map that the compiler cannot see is then a line in the log at the
// first save, not a block that is refused later). A release build has none of this: AVP_DEBUG_VERSION is what turns the game's own assertions on.
#ifdef AVP_DEBUG_VERSION
static void CheckTheKindsOnce()
{
	static bool done = false;

	if (!done)
	{
		done = true;
		std::string why;

		if (!SaveLayout_KindsAreConsistent(&why))
		{
			LogErrorString("save layout: the table of kinds is not consistent: " + why);
		}
	}
}
#define SAVE_LAYOUT_CHECK_THE_KINDS_ONCE() CheckTheKindsOnce()
#else
#define SAVE_LAYOUT_CHECK_THE_KINDS_ONCE() ((void)0)
#endif

bool SaveLayout_NativeToFile(const uint8_t *native, size_t nativeBytes, std::vector<uint8_t> *file, std::string *why)
{
	SAVE_LAYOUT_CHECK_THE_KINDS_ONCE();
	return SaveLayout_ConvertBody(true, (int)SaveBlock_Strategy, &SaveLayout_KindOfStrategy, native, nativeBytes, file, why);
}

bool SaveLayout_FileToNative(const uint8_t *file, size_t fileBytes, std::vector<uint8_t> *native, std::string *why)
{
	SAVE_LAYOUT_CHECK_THE_KINDS_ONCE();
	return SaveLayout_ConvertBody(false, (int)SaveBlock_Strategy, &SaveLayout_KindOfStrategy, file, fileBytes, native, why);
}
