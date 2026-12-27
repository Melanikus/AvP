// The test for a level's end: what points into the level is forgotten when the level goes, not when the next one is read. Written 2026-12-06
// for the AvP port, after the level editor crashed on every second level it opened (the water scenario that trims a surface, red every time).
//
// WHY. Destroy_CurrentEnvironment (system.cpp) lets go of a level: its objects, its shapes and pictures, its modules. Two things outlived it:
//   - playerPherModule, the module the player is in (pheromone.cpp). CleanUpPheromoneSystem frees the pheromone tables but kept it, and only
//     InitPheromoneSystem, in the next level's StartGame, set it to none. Until then it pointed at a freed module;
//   - AvPx's own tables of the level (projload.cpp: its water surfaces, waterfalls, rain, riders, pictures and sky). They were forgotten only at
//     the start of the next level's read (AvPxData_ReadLevel), so their counts stayed as the old level left them.
// Between the two, the next level's loading screen draws frames (InitCharacter's progress bar, progress_bar.cpp), and each frame's last drawing
// runs the look under the water (d3d_render.cpp DrawUnderwater -> underwater_view.cpp Underwater_Draw). With the old count over 0 it went on and
// asked ModuleFromPosition (pvisible.cpp) about the old player's module, which read the freed module: an access violation in the level editor,
// whose open of a level closes the last one first. The game's own level change goes through the same frames (winmain.cpp: Destroy_CurrentEnvironment
// at a level's end, then InitCharacter at the next level's start).
//
// WHAT IT TESTS
//
// The crash needs a whole running game or editor, two levels and a frame drawn between them. A small test can't do that, so this one reads the
// game's own source and fails if the forgetting is taken away or put after what it guards, as tests/player_module_crashes_test.cpp does. The
// level editor's scenario (OpenInteng's acceptance-water-trim) is the run that crashed, and runs the real thing.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the source files are found.
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>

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

// One source file, with Windows line ends made plain so the text below can say what it means. A file that can't be read is a failed check
static std::string ReadSourceFile(char const *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		std::string const text = all.str();
		plain.reserve(text.size());

		for (char const letter : text)
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	Check(!plain.empty(), std::string("the source file ") + name + " can be read");
	return plain;
}

// The text from one marker up to the next (source_slice.h). A marker that isn't there is a failed check of its own, named by the marker.
static std::string Between(std::string const &text, std::string const &from, std::string const &to)
{
	return SourceSlice(text, from, to, kSliceEndAfterTheStart, [](const std::string &why) { Check(false, why.c_str()); });
}

static bool Has(std::string const &text, std::string const &part)
{
	return text.find(part) != std::string::npos;
}

// Are both there, the first earlier than the second? Both must be found: a check of an order between two lines passes on neither
static bool ComesBefore(std::string const &text, std::string const &first, std::string const &second)
{
	std::string::size_type const a = text.find(first);
	std::string::size_type const b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

// How many times a piece of text is in another
static int CountOf(std::string const &text, std::string const &part)
{
	int count = 0;

	for (std::string::size_type at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size()))
	{
		count++;
	}

	return count;
}

// THE STALE POINTER: the player's module is forgotten where the modules' tables are let go of
static void TestThePlayersModule()
{
	puts("The player's module at a level's end (pheromone.cpp CleanUpPheromoneSystem):");

	std::string const cleanUp = Between(ReadSourceFile("avpx/game/alien-paths/pheromone.cpp"), "void CleanUpPheromoneSystem(void)", "\n}\n");

	Check(Has(cleanUp, "\n\tplayerPherModule = (MODULE *)0;"),
		"it is set to none: kept, it pointed at a module the level's end frees, and a loading screen's frame read it");

	std::string const destroy = Between(ReadSourceFile("avpx/game/levels/system.cpp"), "int Destroy_CurrentEnvironment(void)", "\n}\n");

	Check(ComesBefore(destroy, "CleanUpPheromoneSystem();", "DeallocateModules();"), "and that is before the level's modules are freed");
}

// THE NONZERO COUNT: AvPx's tables of the level are forgotten when the level goes, before anything they point at is let go of
static void TestAvPxsTables()
{
	puts("AvPx's own tables of the level at its end (system.cpp Destroy_CurrentEnvironment, projload.cpp AvPxData_ForgetLevel):");

	std::string const system = ReadSourceFile("avpx/game/levels/system.cpp");
	std::string const destroy = Between(system, "int Destroy_CurrentEnvironment(void)", "\n}\n");

	Check(CountOf(destroy, "AvPxData_ForgetLevel();") == 1, "a level's end forgets them, once");
	Check(ComesBefore(destroy, "AvPxData_ForgetLevel();", "DestroyAllStrategyBlocks();")
		&& ComesBefore(destroy, "AvPxData_ForgetLevel();", "DeallocateSoundsAndPoolAllocatedMemory();")
		&& ComesBefore(destroy, "AvPxData_ForgetLevel();", "DeallocateModules();")
		&& ComesBefore(destroy, "AvPxData_ForgetLevel();", "avp_undo_rif_load(env_rif);"),
		"before the level's objects, pictures, modules and file go: the tables name its modules and its pictures");
	Check(Has(system, "#include \"avpx_data.h\""), "system.cpp knows the function from avpx_data.h");

	std::string const header = ReadSourceFile("avpx/game/levels/avpx_data.h");

	Check(Has(header, "\nvoid AvPxData_ForgetLevel();\n"), "avpx_data.h declares it");

	std::string const loader = ReadSourceFile("avpx/game/levels/projload.cpp");
	std::string const forget = Between(loader, "void AvPxData_ForgetLevel()", "\n}\n");

	Check(Has(forget, "AvPxWaterSurfaceCount = 0;") && Has(forget, "AvPxWaterSurfaces[i].modules.clear();"),
		"it forgets the water surfaces and their modules: the look under the water read the old count, then the old player's module");
	Check(Has(forget, "AvPxFallCount = 0;") && Has(forget, "AvPxFalls[i].modules.clear();"), "the waterfalls and their modules");
	Check(Has(forget, "AvPxRainModuleCount = 0;") && Has(forget, "AvPxRain_ForgetDrops(0);"), "the rain, and its drops on the card");
	Check(Has(forget, "AvPxRainModulesByRecord = 0;"), "and how many of the rain's modules the last level's own records named (a lid is theirs alone)");
	Check(Has(forget, "rideIndices.clear();"), "the track objects that carry riders");
	Check(Has(forget, "levelPictures.clear();") && Has(forget, "levelFile = \"the level\";"), "the level's pictures and its name");
	Check(Has(forget, "SunLight_GiveBackSky();") && Has(forget, "levelSunRead = false;"), "and its own sun and sky, given back");

	std::string const read = Between(loader, "void AvPxData_ReadLevel(RIFFHANDLE level)", "lookup_child(\"AVPXDATA\", found);");

	Check(ComesBefore(read, "AvPxData_ForgetLevel();", "if (level == INVALID_RIFFHANDLE || !level->fc)"),
		"a level's read still starts from nothing, even a file it can't read: the same forgetting, first");
	Check(CountOf(loader, "\tAvPxWaterSurfaceCount = 0;") == 2,
		"the count is set to 0 in two places only, apart from where it is made: the forgetting, and the level editor's read again of the water");
}

// THE MODULE LIST'S LENGTH: it goes with the list. DeallocateModules sets the list to 0 (projload.cpp), and its length, ModuleArraySize
// (view.cpp), stayed as the last level set it. The game's whole-list search (pvisible.cpp ModuleFromPosition, with no module to start from)
// and the level editor's loops over the modules (scene && m < ModuleArraySize) then read through a list of 0 with no level
static void TestTheModuleListsLength()
{
	puts("The module list's length at a level's end (projload.cpp DeallocateModules):");

	std::string const loader = ReadSourceFile("avpx/game/levels/projload.cpp");
	std::string const deallocate = Between(loader, "void DeallocateModules()", "\n}\n");

	Check(ComesBefore(deallocate, "MainScene.sm_marray=0;", "\n\tModuleArraySize = 0;"),
		"the list's length is set to 0 with the list: kept, the whole-list search read through a list of 0 with no level");
	Check(Has(loader, "\nextern int ModuleArraySize;"), "projload.cpp knows the length from view.cpp");

	std::string const search = Between(ReadSourceFile("avpx/game/level-objects/pvisible.cpp"), "MODULE* ModuleFromPosition(VECTORCH *position, MODULE* startingModule)", "\n}\n");

	Check(ComesBefore(search, "moduleCounter = ModuleArraySize;", "while (moduleCounter>0)"),
		"and the whole-list search walks only as many places as the length says, so a length of 0 reads none");
}

// THE MARKS OF WHAT WAS ON SCREEN: the water's and the waterfalls' go with the level's tables. The game sets them in each frame's HUD pass
// (d3d_render.cpp AvPxWater_Draw, AvPxFall_Draw), and the water's were never cleared outside it, so the next level's surfaces met the last
// level's marks in the frames before its own first pass
static void TestTheMarks()
{
	puts("What was on screen at a level's end (projload.cpp AvPxData_ForgetLevel, d3d_render.cpp AvPxWater_ForgetMarks):");

	std::string const forget = Between(ReadSourceFile("avpx/game/levels/projload.cpp"), "void AvPxData_ForgetLevel()", "\n}\n");

	Check(Has(forget, "\n\tAvPxWater_ForgetMarks();"), "the level's end forgets which water surfaces were on screen");
	Check(Has(forget, "\n\tAvPxFall_ForgetSpray();"), "and the waterfalls' marks, spray and ripples, as a read does");

	std::string const render = ReadSourceFile("avpx/renderer/shared/d3d_render.cpp");
	std::string const marks = Between(render, "void AvPxWater_ForgetMarks()", "\n}\n");

	Check(Has(marks, "for (int s = 0; s < kAvPxWaterMostSurfaces; s++)") && Has(marks, "waterOnScreen[s] = false;") && Has(marks, "waterModulesOnScreen[s].clear();"),
		"every surface's mark, and its modules' marks, are cleared: not only the last level's count of them");

	std::string const falls = Between(render, "void AvPxFall_ForgetSpray()", "\n}\n");

	Check(Has(falls, "fallOnScreen[i] = false;"), "the waterfalls' forgetting clears their marks");
	Check(Has(ReadSourceFile("avpx/game/levels/avpx_data.h"), "\nvoid AvPxWater_ForgetMarks();\n"), "avpx_data.h declares the water's");
}

// WHY THE FORGETTING IS ENOUGH: the frames between the two levels look at the counts before anything the tables point at
static void TestWhatTheFramesRead()
{
	puts("What a loading screen's frame reads of them (underwater_view.cpp Underwater_Draw):");

	std::string const draw = Between(ReadSourceFile("avpx/game/weather-water/underwater_view.cpp"), "void Underwater_Draw(IDirect3DTexture9 *depthPicture, bool gunDrawn)",
		"\n}\n");

	Check(ComesBefore(draw, "if (!Player || (AvPxWaterSurfaceCount <= 0 && !cardWater))", "ModuleFromPosition(&eyePoint, playerPherModule)"),
		"the look under the water stops with no water of either kind, before it asks which module the eye is in");
	Check(Has(draw, "MODULE const *const eyeModule = AvPxWaterSurfaceCount > 0 ? ModuleFromPosition(&eyePoint, playerPherModule) : nullptr;") && CountOf(draw, "ModuleFromPosition(") == 1,
		"and it asks only at a count over 0: with the card's water alone no module is read");
	Check(ComesBefore(draw, "bool const cardWater = AvPxCardWater_On() && AvPxRainModuleCount > 0;", "if (!Player || (AvPxWaterSurfaceCount <= 0 && !cardWater))"),
		"the card's water counts only while the level's weathered modules are listed: the same forgetting ends it");
}

int main()
{
	TestThePlayersModule();
	TestAvPxsTables();
	TestWhatTheFramesRead();
	TestTheModuleListsLength();
	TestTheMarks();

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
