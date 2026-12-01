// The test of a shape the game asks for that isn't there. Written 2026-12-01 by Melanikus (Frost) for the AvP port (#229).
//
// WHAT IT TESTS
//
// The game asks for some shapes by name (a grenade, a shell case, the player's gun), and the name is looked up among the shapes the level
// and its models brought in. A name no loaded file holds gives -1 (GetLoadedShapeMSL), and a number with no shape behind it gives nothing
// (GetShapeData). AllocateModuleObject sets a display block up from its map block's shape, so a map block whose number has no shape makes no
// display block, and one with a real shape makes one as it always has. Every caller already handles a module with no display block: it's
// what happens when the blocks run out.
//
// HOW IT RUNS
//
// It uses the game's real AllocateModuleObject (module.cpp), MapBlockInit (map.cpp) and display blocks (object.cpp), with the settings
// players' copies have, so the asserts are gone just as they are for players. GetShapeData below is the game's own rule (io.cpp:126-135)
// over a shape list of four places: a real shape in the first, nothing in the other three.
//
// Those files call much of the rest of the game, which isn't here. tests/shape_missing_test.args tells the linker to carry on anyway
// (/FORCE:UNRESOLVED), as limits_test does. A call to something that isn't here would crash this test, which would fail it, and none of
// the code tested here makes one. Each line is printed straight away, so the last line shows how far it got.

#include <stdio.h>
#include <string.h>

#include "3dc.h"
#include "module.h"

static int checks = 0;
static int checksFailed = 0;

static void Check(bool ok, char const *what)
{
	checks++;

	if (!ok)
	{
		checksFailed++;
	}

	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what);
}

// The shape list: a real shape in the first place, nothing in the others
static SHAPEHEADER realShape;
static SHAPEHEADER *shapeList[4] = { &realShape, 0, 0, 0 };

// The game's own rule (io.cpp:126-135): a number inside the list gives what's there, which can be nothing; any other number gives nothing
SHAPEHEADER *GetShapeData(int shapenum)
{
	if (shapenum >= 0 && shapenum < (int)(sizeof(shapeList) / sizeof(shapeList[0])))
	{
		return shapeList[shapenum];
	}

	return NULL;
}

// The game's hook for a module's new display block (game.cpp), which does nothing in the game either
void ModuleObjectJustAllocated(MODULE *)
{
}

// Whether a module whose map block has this shape number gets a display block. The few made stay made: the game has room for hundreds.
static bool MakesADisplayBlock(int shapeNumber)
{
	static MODULEMAPBLOCK map;
	MODULE module;

	memset(&map, 0, sizeof(map));
	memset(&module, 0, sizeof(module));
	map.MapShape = shapeNumber;
	module.m_mapptr = &map;

	AllocateModuleObject(&module);

	return module.m_dptr != 0;
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);
	puts("1. a map block's shape, when the shape list has nothing for its number");

	InitialiseObjectBlocks();

	Check(MakesADisplayBlock(0), "a map block with a real shape gets a display block");
	Check(!MakesADisplayBlock(-1), "one whose shape was asked for by a name no loaded file holds (-1) gets none");
	Check(!MakesADisplayBlock(1), "one whose number is an empty place in the shape list gets none");
	Check(!MakesADisplayBlock(4), "one whose number is just past the end of the list gets none");
	Check(!MakesADisplayBlock(0x7fffffff), "and one far past it");
	Check(MakesADisplayBlock(0), "and a real shape still gets one afterwards");

	// No module at all is left alone: AllocateModuleObject looks before it writes to it. A write would stop the test here.
	puts("2. no module at all");
	AllocateModuleObject(0);
	Check(true, "no module at all is left alone");

	printf("%d checks, %d failed\n", checks, checksFailed);

	if (checksFailed)
	{
		printf("The shape missing test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The shape missing test passed");
	return 0;
}
