// The test that a particle generator's save holds no memory the game never wrote. Written 2026-12-22 for the AvP port.
//
// THE LEAK. A particle generator's place and turn relative to a parent object (relative_position, relative_orientation) were set only when the
// generator has a parent with a dynamics block (ParticleGeneratorBehaveInit, bh_particle_generator.cpp). Its block comes from AllocateMem, which does not
// clear what it hands out, and SaveStrategy_ParticleGenerator copies both into every save. So a generator with no parent (all 14 of Derelict's) put
// whatever the heap held there into the save file: on a 64-bit build, values that look like halves of heap addresses. A file players share then carried
// it, and on loading it the game's own checks refused it ("a distance", "a turn").
//
// THE FIX (in ParticleGeneratorBehaveInit, before the parent is looked for): no place (0, 0, 0) and no turn (the identity); a parent with a dynamics block
// then sets them as before.
//
// WHAT IT TESTS
//
// bh_particle_generator.cpp is built here as it is. Everything it uses from the rest of the game is a stand-in below. The stand-in AllocMem hands out
// memory filled with 0xCD, as a used heap would be, and the stand-in GetPointerForSaveBlock a buffer of 0s, as the game's does. For each case a generator
// is made by ParticleGeneratorBehaveInit and saved by SaveStrategy_ParticleGenerator, and the saved block's bytes 68 to 115 (the file's places of
// relative_position and relative_orientation) are read:
//   1. no parent at all (the parent's name finds nothing): 0, 0, 0 and the identity;
//   2. a parent with no dynamics block (the game then drops the parent): 0, 0, 0 and the identity;
//   3. the control, a parent with a dynamics block, not turned, 1000 mm away on x: the place relative to it, (-1000, 0, 0), and the identity, as before.
//
// RED FIRST: on the commit before the fix, cases 1 and 2 read 0xCDCDCDCD (-842150451) in all twelve numbers, and case 3 passes.
//
// HOW IT RUNS: tests/build.ps1 compiles this with bh_particle_generator.cpp, and the program gives back a non-zero result if any check failed. It needs
// no game files.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

// the same as bh_particle_generator.cpp's, so every stand-in below is for the very function it uses
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "dynblock.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "bh_particle_generator.h"
#include "dynamics.h"
#include "pvisible.h"
#include "particle.h"
#include "lighting.h"
#include "io.h"
#include "ourasert.h"

// the game's save function (bh_particle_generator.cpp; savegame.cpp declares it the same way). Its block is 124 bytes (the static_assert beside the struct):
// relative_position at 68 and relative_orientation at 80, as the checks below read them
void SaveStrategy_ParticleGenerator(STRATEGYBLOCK *sbPtr);

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// ---- the stand-ins ------------------------------------------------------------------------------------------------------------------------------

// a used heap: what AllocMem hands out is not cleared
void *AllocMem(size_t size)
{
	void *const memory = malloc(size);

	if (memory)
	{
		memset(memory, 0xCD, size);
	}

	return memory;
}

// the game's save buffer hands out room that is all 0 (save_buffer.h)
static unsigned char saveRoom[4096];

void *GetPointerForSaveBlock(unsigned int size)
{
	if (size > sizeof(saveRoom))
	{
		return 0;
	}

	memset(saveRoom, 0, sizeof(saveRoom));
	return saveRoom;
}

// the parent the next generator's name finds (0: none)
static STRATEGYBLOCK *parentFound = 0;

STRATEGYBLOCK *FindSBWithName(char *)
{
	return parentFound;
}

static MODULE theModule;

MODULE *ModuleFromPosition(VECTORCH *, MODULE *)
{
	return &theModule;
}

// the maths the generator uses (maths.cpp, mathline.cpp: those files need much more of the game). Only case 3 reaches them, with a parent that is not
// turned, so the order of a matrix's rows and columns makes no difference to what is checked; a vector less another is as the game's SubVector does it
// (the second takes away the first)
int MUL_FIXED(int a, int b) { return (int)(((long long)a * b) >> 16); }
void SubVector(VECTORCH *v1, VECTORCH *v2) { v2->vx -= v1->vx; v2->vy -= v1->vy; v2->vz -= v1->vz; }
void AddVector(VECTORCH *v1, VECTORCH *v2) { v2->vx += v1->vx; v2->vy += v1->vy; v2->vz += v1->vz; }
void TransposeMatrixCH(MATRIXCH *m)
{
	int t;
	t = m->mat12; m->mat12 = m->mat21; m->mat21 = t;
	t = m->mat13; m->mat13 = m->mat31; m->mat31 = t;
	t = m->mat23; m->mat23 = m->mat32; m->mat32 = t;
}
void _RotateVector(VECTORCH *v, MATRIXCH *m)
{
	const VECTORCH o = *v;
	v->vx = MUL_FIXED(o.vx, m->mat11) + MUL_FIXED(o.vy, m->mat21) + MUL_FIXED(o.vz, m->mat31);
	v->vy = MUL_FIXED(o.vx, m->mat12) + MUL_FIXED(o.vy, m->mat22) + MUL_FIXED(o.vz, m->mat32);
	v->vz = MUL_FIXED(o.vx, m->mat13) + MUL_FIXED(o.vy, m->mat23) + MUL_FIXED(o.vz, m->mat33);
}
void MatrixMultiply(MATRIXCH *m1, MATRIXCH *m2, MATRIXCH *m3)
{
	const MATRIXCH a = *m1, b = *m2;
	m3->mat11 = MUL_FIXED(a.mat11, b.mat11) + MUL_FIXED(a.mat12, b.mat21) + MUL_FIXED(a.mat13, b.mat31);
	m3->mat12 = MUL_FIXED(a.mat11, b.mat12) + MUL_FIXED(a.mat12, b.mat22) + MUL_FIXED(a.mat13, b.mat32);
	m3->mat13 = MUL_FIXED(a.mat11, b.mat13) + MUL_FIXED(a.mat12, b.mat23) + MUL_FIXED(a.mat13, b.mat33);
	m3->mat21 = MUL_FIXED(a.mat21, b.mat11) + MUL_FIXED(a.mat22, b.mat21) + MUL_FIXED(a.mat23, b.mat31);
	m3->mat22 = MUL_FIXED(a.mat21, b.mat12) + MUL_FIXED(a.mat22, b.mat22) + MUL_FIXED(a.mat23, b.mat32);
	m3->mat23 = MUL_FIXED(a.mat21, b.mat13) + MUL_FIXED(a.mat22, b.mat23) + MUL_FIXED(a.mat23, b.mat33);
	m3->mat31 = MUL_FIXED(a.mat31, b.mat11) + MUL_FIXED(a.mat32, b.mat21) + MUL_FIXED(a.mat33, b.mat31);
	m3->mat32 = MUL_FIXED(a.mat31, b.mat12) + MUL_FIXED(a.mat32, b.mat22) + MUL_FIXED(a.mat33, b.mat32);
	m3->mat33 = MUL_FIXED(a.mat31, b.mat13) + MUL_FIXED(a.mat32, b.mat23) + MUL_FIXED(a.mat33, b.mat33);
}

// the rest: what the generator's behaviour, sounds, lights and particles use, and what loading uses, does nothing here (this test makes and saves a
// generator, and never runs or loads one)
int memoryInitialisationFailure = 0;
char *ModuleCurrVisArray = 0;
int NormalFrameTime = 0;
int FastRandom(void) { return 0; }
void Load_SoundState(int *) {}
void Save_SoundState(int *) {}
void MakeLightElement(VECTORCH *, enum LIGHTELEMENT_BEHAVIOUR_ID) {}
void MakeParticle(VECTORCH *, VECTORCH *, enum PARTICLE_ID) {}
void Save_HoldDistance(VECTORCH *, const VECTORCH *) {}
void Save_HoldPlace(VECTORCH *, const VECTORCH *) {}
void Save_HoldTurn(MATRIXCH *, const MATRIXCH *) {}
void Start_Track_Sound(struct track_sound *, VECTORCH *) {}
void Stop_Track_Sound(struct track_sound *) {}
void Update_Track_Sound(struct track_sound *, VECTORCH *) {}

// ---- the cases ----------------------------------------------------------------------------------------------------------------------------------

static int Int(int at)
{
	int value;
	memcpy(&value, saveRoom + at, 4);
	return value;
}

// a generator made and saved, with the parent its name finds; then its saved relative place and turn, against the ones wanted
static void SavedRelative(const char *what, STRATEGYBLOCK *parent, int x, int y, int z)
{
	PARTICLE_GENERATOR_TOOLS_TEMPLATE tools;
	memset(&tools, 0, sizeof(tools));
	tools.orientation.mat11 = tools.orientation.mat22 = tools.orientation.mat33 = ONE_FIXED;
	tools.active = 1;
	tools.frequency = ONE_FIXED;

	STRATEGYBLOCK generator;
	memset(&generator, 0, sizeof(generator));
	parentFound = parent;

	void *const behaviour = ParticleGeneratorBehaveInit(&tools, &generator);
	Check(behaviour != 0, std::string(what) + ": the generator is made");

	if (!behaviour)
	{
		return;
	}

	generator.SBdataptr = behaviour;
	SaveStrategy_ParticleGenerator(&generator);

	char words[300];
	snprintf(words, sizeof(words), "%s: the saved relative place is (%d, %d, %d), wanted (%d, %d, %d)", what, Int(68), Int(72), Int(76), x, y, z);
	Check(Int(68) == x && Int(72) == y && Int(76) == z, words);

	const int identity[9] = { ONE_FIXED, 0, 0, 0, ONE_FIXED, 0, 0, 0, ONE_FIXED };
	bool turnIsIdentity = true;

	for (int i = 0; i < 9; i++)
	{
		turnIsIdentity = turnIsIdentity && Int(80 + i * 4) == identity[i];
	}

	snprintf(words, sizeof(words), "%s: the saved relative turn is the identity (it starts %d %d %d)", what, Int(80), Int(84), Int(88));
	Check(turnIsIdentity, words);

	free(behaviour);
}

int main()
{
	puts("particle_generator_save_test: a particle generator's save holds only what the game set");

	// 1. no parent
	SavedRelative("1. no parent", 0, 0, 0, 0);

	// 2. a parent with no dynamics block
	STRATEGYBLOCK still;
	memset(&still, 0, sizeof(still));
	SavedRelative("2. a parent with no dynamics block", &still, 0, 0, 0);

	// 3. the control: a parent with a dynamics block, not turned, 1000 mm away on x
	DYNAMICSBLOCK dynamics;
	memset(&dynamics, 0, sizeof(dynamics));
	dynamics.OrientMat.mat11 = dynamics.OrientMat.mat22 = dynamics.OrientMat.mat33 = ONE_FIXED;
	dynamics.Position.vx = 1000;
	STRATEGYBLOCK moving;
	memset(&moving, 0, sizeof(moving));
	moving.DynPtr = &dynamics;
	SavedRelative("3. the control, a parent 1000 mm away", &moving, -1000, 0, 0);

	printf("%d checks failed\n", checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
