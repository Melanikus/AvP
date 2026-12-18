// The test for objects whose "destroyed" event comes back to them: a level could make the game call itself until it crashed.
// Written 2026-12-06 for the AvP port.
//
// THE CRASH. A level file can give any simple object a target to set off when the object is destroyed, with a request of the level's
// choosing (strategy_chunk.cpp, object_setup.cpp). One request tells another object to drop its integrity to 0, which destroys that
// object there and then (SendRequestToInanimateObject, pvisible.cpp): the game's own levels use it, a box that takes a light with it.
// InanimateObjectIsDamaged sends an object's destroyed event before anything marks the object as destroyed, so:
//   - an object whose target is itself is destroyed, sends its event, is destroyed again by it, sends it again, and so on;
//   - two objects that are each other's target do the same between them.
// Nothing stops it, so the game goes deeper and deeper until it runs out of stack and crashes, the moment the first one is shot. That is
// single player and a network game's host, and the other players too, when the host's message that the object is gone comes in.
//
// THE FIX. While an object's destroyed event is being sent, coming back to InanimateObjectIsDamaged for that same object does nothing,
// and the first time through finishes the job. The same object still comes back later on purpose, when an exploding object's timer runs
// out, and that still explodes it.
//
// WHAT IT TESTS
//
// pvisible.cpp is built here as it is. Everything it uses from the rest of the game is a stand-in below that does nothing, apart from
// RequestState, which hands an object's request to SendRequestToInanimateObject as the game's own does (bh_types.cpp; check 7 holds the
// two together), and the few that count what happened. The stand-in RequestState stops when it is sent deeper than there are strategy
// blocks in a level, because no chain of different objects can go that deep: only a loop can. So the old code fails a check, instead
// of crashing the test.
//   1. An object that is its own target: its event is sent once, and it is destroyed once.
//   2. Two objects that are each other's target: each event is sent once, and both are destroyed once.
//   3. The game's own kind of chain, one object that takes another with it: both are destroyed, before and after the fix.
//   4. An exploding object that is its own target: its timer is started once, and when the timer runs out it explodes, once.
//   5. An exploding object with no target, the control for 4: it explodes when its timer runs out.
//   6. The longest chain a level can hold, as many objects as there are strategy blocks, each taking the next with it: all are
//      destroyed, and the game's stack holds out.
//   7. The game's RequestState hands an object's request to SendRequestToInanimateObject as the stand-in here does.
//   8. A network game, 1 and 2 again. The host tells the other players once that each object is destroyed, not again when its event
//      comes back to it: the fix's early return comes before the host's message. And another player, when the host's message comes in,
//      sends each event once and tells no one.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with pvisible.cpp, and the program gives back a non-zero result if any check failed. It needs no game
// files. /FC in its settings is how the source file of check 7 is found.
//
// RED FIRST: on 43463d2f, checks 1, 2, 4 and 8 fail (the stand-in stops a loop of its own objects), and the others pass. With the fix's
// early return moved below the host's message, only 8 fails: the host tells the others twice.
#include <stdio.h>
#include <stdlib.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// the same as pvisible.cpp's, so every stand-in below is for the very function it uses
#include "3dc.h"
#include "io.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "compiled_shapes.h"
#include "dynblock.h"
#include "bh_alien.h"
#include "pvisible.h"
#include "bh_predator.h"
#include "bh_xeno.h"
#include "bh_paq.h"
#include "bh_queen.h"
#include "bh_marine.h"
#include "bh_facehugger.h"
#include "bh_debris.h"
#include "bh_placed_hierarchy.h"
#include "plat_shp.h"
#include "psnd.h"
#include "lighting.h"
#include "pldnet.h"
#include "bh_dummy.h"
#include "bh_videoscreen.h"
#include "bh_platform_lift.h"
#include "weapons.h"
#include "pldghost.h"
#include "pfarlocs.h"
#include "particle.h"

#include "source_slice.h"

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// ---- What this test counts, and the stand-in RequestState

// How deep RequestState has been sent within itself, the deepest it went, how many requests there were, and whether it was stopped
static int requestDepth = 0;
static int requestDeepest = 0;
static int requestsSent = 0;
static bool requestStopped = false;

// How many times each object was broken into fragments, set to be destroyed, and exploded
static std::vector<STRATEGYBLOCK *> counted;
static std::vector<int> fragmented;
static std::vector<int> destroyed;
static std::vector<int> exploded;

// How many times the host told the other players that each object was destroyed (check 8)
static std::vector<int> destroyedMessages;

static int Place(STRATEGYBLOCK *sbPtr)
{
	for (size_t i = 0; i < counted.size(); i++)
	{
		if (counted[i] == sbPtr)
		{
			return (int)i;
		}
	}

	return -1;
}

static void Count(std::vector<int> &counts, STRATEGYBLOCK *sbPtr)
{
	int const at = Place(sbPtr);

	if (at >= 0)
	{
		counts[at]++;
	}
}

// As the game's own, for an object (bh_types.cpp; check 7), and nothing for anything else. Deeper than there are strategy blocks is a
// loop, which the game's own would follow until the stack ran out: this one stops it there and says so
void RequestState(STRATEGYBLOCK *sbptr, int message, STRATEGYBLOCK *)
{
	requestsSent++;

	if (!sbptr)
	{
		return;
	}

	if (requestDepth > maxstblocks)
	{
		requestStopped = true;
		return;
	}

	requestDepth++;
	requestDeepest = (requestDepth > requestDeepest) ? requestDepth : requestDeepest;

	BOOL const state = message & 1;

	if (sbptr->I_SBtype == I_BehaviourInanimateObject)
	{
		SendRequestToInanimateObject(sbptr, state, message >> 1);
	}

	requestDepth--;
}

void MakeFragments(STRATEGYBLOCK *sbPtr)
{
	Count(fragmented, sbPtr);
}

// As the game's own (strategy_def.cpp): it only marks the block, which is taken away at the end of the frame
void DestroyAnyStrategyBlock(STRATEGYBLOCK *sbptr)
{
	sbptr->SBflags.please_destroy_me = 1;
	Count(destroyed, sbptr);
}

void HandleEffectsOfExplosion(STRATEGYBLOCK *objectToIgnorePtr, VECTORCH *, int, DAMAGE_PROFILE *, int)
{
	Count(exploded, objectToIgnorePtr);
}

void AddNetMsg_InanimateObjectDestroyed(STRATEGYBLOCK *sbPtr)
{
	Count(destroyedMessages, sbPtr);
}

// ---- Everything else pvisible.cpp uses from the rest of the game, doing nothing

AIMODULE *AIModuleArray = 0;
int AIModuleArraySize = 0;
STRATEGYBLOCK *ActiveStBlockList[maxstblocks];
AVP_GAME_DESC AvP;
DAMAGE_PROFILE BigExplosionDamage;
DAMAGE_PROFILE SmallExplosionDamage;
DAMAGE_PROFILE certainDeath;
SOUND3DDATA Explosion_SoundData;
FARENTRYPOINTSHEADER *FALLP_EntryPoints = 0;
int GlobalFrameCounter = 0;
SCENEMODULE **Global_ModulePtr = 0;
SCENE Global_Scene;
int ModuleArraySize = 0;
char *ModuleCurrVisArray = 0;
int NormalFrameTime = 0;
int NumActiveStBlocks = 0;
DISPLAYBLOCK *Player = 0;
TEMPLATE_AMMO_DATA TemplateAmmo[MAX_NO_OF_AMMO_TEMPLATES];
SHAPEHEADER **mainshapelist = 0;
NETGAME_GAMEDATA netGameData;

void *AllocMem(size_t size)
{
	return malloc(size);
}

void ActivateSelfDestructSequence(int) {}
void AddLightingEffectToObject(DISPLAYBLOCK *, enum LIGHTING_EFFECTS_ID) {}
void AddNetMsg_CreateWeapon(char *, int, VECTORCH *) {}
void AddNetMsg_InanimateObjectDamaged(STRATEGYBLOCK *, DAMAGE_PROFILE *, int) {}
DYNAMICSBLOCK *AllocateDynamicsBlock(enum DYNAMICS_TEMPLATE_ID) { return 0; }
void AllocateModuleObject(MODULE *) {}
void AssignNewSBName(STRATEGYBLOCK *) {}
STRATEGYBLOCK *CreateActiveStrategyBlock(void) { return 0; }
void CreateEulerMatrix(EULER *, MATRIXCH *) {}
int DestroyActiveObject(DISPLAYBLOCK *) { return 0; }
void EnableBehaviourType(STRATEGYBLOCK *, AVP_BEHAVIOUR_TYPE, void *) {}
STRATEGYBLOCK *FindSBWithName(char *) { return 0; }
int GetLoadedShapeMSL(char const *) { return -1; }
SECTION *GetNamedHierarchyFromLibrary(const char *, const char *) { return 0; }
void *GetPointerForSaveBlock(unsigned int) { return 0; }
SHAPEHEADER *GetShapeData(int) { return 0; }
NPC_DATA *GetThisNpcData(NPC_TYPES) { return 0; }
SECTION *GetThisSection(SECTION *, char *) { return 0; }
int *GetTxAnimArrayZ(int, int) { return 0; }
TXANIMHEADER *GetTxAnimHeaderFromShape(TXACTRLBLK *, int) { return 0; }
void InitialiseSBValues(STRATEGYBLOCK *) {}
void LevelEvents_NoteItem(const char *, const char *, int, int, int, int) {}
void MakeAlienFar(STRATEGYBLOCK *) {}
void MakeAlienNear(STRATEGYBLOCK *) {}
void MakeCorpseFar(STRATEGYBLOCK *) {}
void MakeCorpseNear(STRATEGYBLOCK *) {}
void MakeDummyFar(STRATEGYBLOCK *) {}
void MakeDummyNear(STRATEGYBLOCK *) {}
void MakeFacehuggerFar(STRATEGYBLOCK *) {}
void MakeFacehuggerNear(STRATEGYBLOCK *) {}
void MakeGhostFar(STRATEGYBLOCK *) {}
void MakeGhostNear(STRATEGYBLOCK *) {}
void MakeMarineFar(STRATEGYBLOCK *) {}
void MakeMarineNear(STRATEGYBLOCK *) {}
void MakePlacedHierarchyNear(STRATEGYBLOCK *) {}
void MakePlacedLightNear(STRATEGYBLOCK *) {}
void MakePredatorFar(STRATEGYBLOCK *) {}
void MakePredatorNear(STRATEGYBLOCK *) {}
void MakeQueenFar(STRATEGYBLOCK *) {}
void MakeQueenNear(STRATEGYBLOCK *) {}
void MakeSentrygunFar(STRATEGYBLOCK *) {}
void MakeSentrygunNear(STRATEGYBLOCK *) {}
void MakeVolumetricExplosionAt(VECTORCH *, enum EXPLOSION_ID) {}
void MakeXenoborgFar(STRATEGYBLOCK *) {}
void MakeXenoborgNear(STRATEGYBLOCK *) {}
int ModuleIsPhysical(MODULE *) { return 0; }
void RemoveBehaviourStrategy(STRATEGYBLOCK *) {}
int Request_PolyFlags(void *) { return 0; }
void RespawnLight(STRATEGYBLOCK *) {}
bool SameAsSinglePlayer(void) { return true; }
void Save_RestoreDynamics(DYNAMICSBLOCK *, const DYNAMICSBLOCK *, int) {}
void Sound_Play(SOUNDINDEX, char *, ...) {}
int ThisObjectIsInAModuleVisibleFromCurrentlyVisibleModules(STRATEGYBLOCK *) { return 0; }
void TransposeMatrixCH(MATRIXCH *) {}
int VectorDistance(VECTORCH *, VECTORCH *) { return 0; }

// ---- The objects

// A request that sets its target off ("on") and drops the target's integrity to 0, so the target is destroyed there and then: what the
// game's own levels use (a request of 3, SendRequestToInanimateObject)
static int const kDestroyTheTarget = 3;

// One of the level's simple objects: a block, its object's own data and its event, already destroyed (no health left), counted
struct Thing
{
	STRATEGYBLOCK block = {};
	INANIMATEOBJECT_STATUSBLOCK data = {};
	OBJECT_EVENT_TARGET event = {};
	DYNAMICSBLOCK dynamics = {};
};

static void MakeThing(Thing &thing, bool explodes)
{
	thing.block.I_SBtype = I_BehaviourInanimateObject;
	thing.block.SBdataptr = &thing.data;
	thing.block.DynPtr = &thing.dynamics;
	thing.block.SBDamageBlock.Health = 0;
	thing.data.typeId = IOT_Static;
	thing.data.Indestructable = FALSE;
	thing.data.explosionType = explodes ? 1 : 0;
	thing.data.event_target = 0;
}

// The thing sets off this target, which may be itself, when it is destroyed
static void Targets(Thing &thing, Thing &target)
{
	thing.event.triggering_event = ObjectEventFlag_Destroyed;
	thing.event.request = kDestroyTheTarget;
	thing.event.event_target_sbptr = &target.block;
	thing.data.event_target = &thing.event;
}

// Starts the counting afresh, for these things
static void CountThese(std::vector<Thing> &things)
{
	counted.clear();

	for (Thing &thing : things)
	{
		counted.push_back(&thing.block);
	}

	fragmented.assign(counted.size(), 0);
	destroyed.assign(counted.size(), 0);
	exploded.assign(counted.size(), 0);
	destroyedMessages.assign(counted.size(), 0);
	requestDepth = 0;
	requestDeepest = 0;
	requestsSent = 0;
	requestStopped = false;
}

// A shot that destroys the thing
static void Shoot(Thing &thing)
{
	thing.block.SBDamageBlock.Health = 0;
	InanimateObjectIsDamaged(&thing.block, &certainDeath, ONE_FIXED);
}

// A frame later, when an exploding thing's timer has run out
static void TimerRunsOut(Thing &thing)
{
	GlobalFrameCounter++;
	NormalFrameTime = ONE_FIXED;
	InanimateObjectBehaviour(&thing.block);
}

static bool AllAre(std::vector<int> const &counts, int howMany)
{
	for (int count : counts)
	{
		if (count != howMany)
		{
			return false;
		}
	}

	return !counts.empty();
}

// ---- The checks

static void TestItsOwnTarget()
{
	puts("1. an object that is its own target");

	std::vector<Thing> things(1);
	MakeThing(things[0], false);
	Targets(things[0], things[0]);
	CountThese(things);

	Shoot(things[0]);

	Check(!requestStopped && requestsSent == 1, "its destroyed event is sent once, and doesn't come back to it with no end");
	Check(AllAre(fragmented, 1) && AllAre(destroyed, 1), "and it is broken up and destroyed once");
}

static void TestEachOthersTarget()
{
	puts("2. two objects that are each other's target");

	std::vector<Thing> things(2);
	MakeThing(things[0], false);
	MakeThing(things[1], false);
	Targets(things[0], things[1]);
	Targets(things[1], things[0]);
	CountThese(things);

	Shoot(things[0]);

	Check(!requestStopped && requestsSent == 2, "each one's destroyed event is sent once, and they don't send them back and forth with no end");
	Check(AllAre(fragmented, 1) && AllAre(destroyed, 1), "and both are broken up and destroyed once");
}

static void TestTheGamesOwnChain()
{
	puts("3. the game's own kind of chain: an object that takes another with it");

	std::vector<Thing> things(2);
	MakeThing(things[0], false);
	MakeThing(things[1], false);
	things[1].block.SBDamageBlock.Health = ONE_FIXED;
	Targets(things[0], things[1]);
	CountThese(things);

	Shoot(things[0]);

	Check(!requestStopped && requestsSent == 1 && AllAre(destroyed, 1) && AllAre(fragmented, 1),
		"the first one's event destroys the second, and both are broken up and destroyed once");
}

static void TestItsOwnTargetExploding()
{
	puts("4. an exploding object that is its own target");

	std::vector<Thing> things(1);
	MakeThing(things[0], true);
	Targets(things[0], things[0]);
	CountThese(things);

	Shoot(things[0]);

	bool const waiting = things[0].data.explosionTimer > 0 && exploded[0] == 0 && destroyed[0] == 0;
	Check(!requestStopped && waiting, "shot, it starts its timer and waits, and its event doesn't come back to it with no end");

	TimerRunsOut(things[0]);

	Check(!requestStopped && exploded[0] == 1 && fragmented[0] == 1 && destroyed[0] == 1,
		"when the timer runs out it explodes, and is broken up and destroyed, once");
}

static void TestExplodingWithNoTarget()
{
	puts("5. an exploding object with no target, the control for 4");

	std::vector<Thing> things(1);
	MakeThing(things[0], true);
	CountThese(things);

	Shoot(things[0]);
	TimerRunsOut(things[0]);

	Check(requestsSent == 0 && exploded[0] == 1 && fragmented[0] == 1 && destroyed[0] == 1,
		"it explodes when its timer runs out, and is broken up and destroyed, once");
}

static void TestTheLongestChain()
{
	puts("6. the longest chain a level can hold");

	std::vector<Thing> things(maxstblocks);

	for (size_t i = 0; i < things.size(); i++)
	{
		MakeThing(things[i], false);
		things[i].block.SBDamageBlock.Health = ONE_FIXED;

		if (i + 1 < things.size())
		{
			Targets(things[i], things[i + 1]);
		}
	}

	CountThese(things);
	Shoot(things[0]);

	printf("  %d objects, %d requests deep\n", (int)things.size(), requestDeepest);
	Check(!requestStopped && AllAre(destroyed, 1) && AllAre(fragmented, 1),
		"as many objects as there are strategy blocks, each taking the next with it: all are destroyed, once, and the stack holds out");
}

// One source file, with Windows line ends made plain so the text below can say what it means
static std::string ReadSourceFile(char const *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string const text = all.str();
	std::string plain;
	plain.reserve(text.size());

	for (char const letter : text)
	{
		if (letter != '\r')
		{
			plain += letter;
		}
	}

	return plain;
}

static void TestTheStandInIsTheGames()
{
	puts("7. the game's RequestState, for an object (bh_types.cpp)");

	std::string const request = SourceSlice(ReadSourceFile("avpx/game/level-objects/bh_types.cpp"),
		"void RequestState(STRATEGYBLOCK* sbptr, int message, STRATEGYBLOCK * SBRequester)\n{", "\n}\n", kSliceEndAfterTheStart,
		[](const std::string &why) { Check(false, why.c_str()); });
	std::string const object = SourceSlice(request, "case I_BehaviourInanimateObject:", "break;", kSliceEndAfterTheStart,
		[](const std::string &why) { Check(false, why.c_str()); });

	Check(request.find("BOOL state=message & 1;") != std::string::npos &&
		object.find("SendRequestToInanimateObject(sbptr,state,message>>1);") != std::string::npos,
		"hands an object's request to SendRequestToInanimateObject, its lowest bit as on or off and the rest as its extended data, as here");
}

// Set when the host's message that an object is destroyed has come in, and the damage is the host's (pvisible.cpp)
extern int InanimateDamageFromNetHost;

static void TestOnTheNetwork(I_NETWORK network, char const *who)
{
	printf("8. on a network game, %s\n", who);

	AvP.Network = network;
	InanimateDamageFromNetHost = network == I_Peer ? 1 : 0;
	int const messages = network == I_Host ? 1 : 0;
	std::string const tells = network == I_Host ? "tells the other players once" : "tells no one";

	{
		std::vector<Thing> things(1);
		MakeThing(things[0], false);
		Targets(things[0], things[0]);
		CountThese(things);

		Shoot(things[0]);

		Check(!requestStopped && requestsSent == 1 && AllAre(destroyedMessages, messages),
			std::string(who) + ", an object that is its own target: its event is sent once, and it " + tells + " that it is destroyed");
	}

	{
		std::vector<Thing> things(2);
		MakeThing(things[0], false);
		MakeThing(things[1], false);
		Targets(things[0], things[1]);
		Targets(things[1], things[0]);
		CountThese(things);

		Shoot(things[0]);

		Check(!requestStopped && requestsSent == 2 && AllAre(destroyedMessages, messages),
			std::string(who) + ", two that are each other's target: each event is sent once, and each " + tells + " that it is destroyed");
	}

	AvP.Network = I_No_Network;
	InanimateDamageFromNetHost = 0;
}

int main()
{
	puts("The destroyed event test");

	AvP.Network = I_No_Network;

	TestItsOwnTarget();
	TestEachOthersTarget();
	TestTheGamesOwnChain();
	TestItsOwnTargetExploding();
	TestExplodingWithNoTarget();
	TestTheLongestChain();
	TestTheStandInIsTheGames();
	TestOnTheNetwork(I_Host, "the host");
	TestOnTheNetwork(I_Peer, "another player, when the host's message comes in");

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
