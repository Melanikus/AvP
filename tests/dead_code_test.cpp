// The test that code taken out because it could never run stays out (#135). Written 2026-11-08 by Melanikus for the AvP port.
//
// WHY. Code that can never run only makes the game harder to understand (AVP Tao 2: dead code goes). #135 took out:
//   - the xenoborg morph room: nothing in a level makes one (no level loader asks for it);
//   - a lift's change of environment: every lift station is made in the level being played (object_setup.cpp gives each one the level
//     being played), so the code for a station in another one, and everything only it used, could never run;
//   - a proximity door's lock by another door: the level loader always made it "no lock", so its target was never looked for, and nothing
//     read it;
//   - GetMeThisStrategyBlock, which nothing called, and the list of yard doors only it read;
//   - set_link_switch_states_off, switched off with #if 0 since 1999.
// If one comes back by mistake, a merge say, this fails and names it.
//
// The level readers' dead code (2026-12-06) is checked here too: code that read a level, or a file beside it, with no check of what
// it read, and that nothing called. A reader nobody calls is still one a later change could call, so it went rather than being fixed.
//
// WHAT IT TESTS, by reading the game's files with their comments taken out (a change notice may name what was taken out):
//   - each name that was taken out is in none of the files it was in;
//   - the morph room's files are gone, from the folder and from the project;
//   - the morph room's kind keeps its number: it stays in the list of kinds, between the two kinds it was between, as saved games carry the
//     numbers (savegame.cpp reads them back), and no code handles it.
// Every file is checked to have been read, so a file that moved fails by name instead of passing with nothing in it.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/dead_code_test.args, and the program gives back a non-zero result if any check failed.
// tests/takeouts/dead_code_test.json proves each check can fail, by putting each thing back.

#include <stdio.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// The repository's top, from this file's own path: /FC in this test's settings makes __FILE__ the whole path
static std::string RepositoryTop()
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	return tests == std::string::npos ? std::string() : path.substr(0, tests);
}

// Whether a file of the repository's can be opened at all
static bool FileIsThere(char const *name)
{
	std::ifstream file((RepositoryTop() + name).c_str(), std::ios::binary);
	return file.good();
}

// A file of the game's, with its line ends written \n whatever the checkout made them. Empty if it can't be read.
static std::string ReadSourceFile(char const *name)
{
	std::ifstream file((RepositoryTop() + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string text = all.str();
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

// The same text with its comments taken out, // to the end of the line and /* to */, but not inside "..." or '...', so a name that's
// only in a change notice doesn't count. What's left of each line stays on its line.
static std::string WithoutComments(std::string const &text)
{
	std::string out;
	out.reserve(text.size());
	size_t i = 0;

	while (i < text.size())
	{
		char const c = text[i];
		char const next = i + 1 < text.size() ? text[i + 1] : '\0';

		if (c == '/' && next == '/')
		{
			while (i < text.size() && text[i] != '\n')
			{
				i++;
			}
		}
		else if (c == '/' && next == '*')
		{
			i += 2;

			while (i < text.size() && !(text[i] == '*' && i + 1 < text.size() && text[i + 1] == '/'))
			{
				if (text[i] == '\n')
				{
					out += '\n';
				}

				i++;
			}

			i += 2;
		}
		else if (c == '"' || c == '\'')
		{
			// a string or a character, copied as it is, with its escapes
			out += c;
			i++;

			while (i < text.size() && text[i] != c && text[i] != '\n')
			{
				if (text[i] == '\\' && i + 1 < text.size())
				{
					out += text[i++];
				}

				out += text[i++];
			}

			if (i < text.size())
			{
				out += text[i++];
			}
		}
		else
		{
			out += c;
			i++;
		}
	}

	return out;
}

static bool Has(std::string const &text, char const *words)
{
	return text.find(words) != std::string::npos;
}

// One of the game's files, read, with its comments out, and checked to have been read: a marker that has to be in it is in it
static std::string Code(char const *name, char const *marker)
{
	std::string const code = WithoutComments(ReadSourceFile(name));
	Check(Has(code, marker), std::string(name) + " was read (it has " + marker + ")");
	return code;
}

// None of the names in a file
static void NoneOf(std::string const &code, char const *file, char const *const *names, size_t count)
{
	for (size_t k = 0; k < count; k++)
	{
		Check(!Has(code, names[k]), std::string(file) + " has no " + names[k]);
	}
}

#define NONE_OF(code, file, ...) \
	do \
	{ \
		static char const *const names[] = { __VA_ARGS__ }; \
		NoneOf(code, file, names, sizeof(names) / sizeof(names[0])); \
	} while (0)

// AudioStream's two functions the game never calls, and the count of samples written that only one of them read (the beta.0 train)
static void AudioStreamDeadCode()
{
	std::string const stream = Code("avpx/engine/sound/openal_stream.cpp", "uint64_t AudioStream::GetBytesFed()");
	NONE_OF(stream, "openal_stream.cpp", "GetNumSamplesWritten", "GetWritableBufferSize", "_totalSamplesWritten");
	std::string const streaming = Code("avpx/engine/sound/AudioStreaming.h", "uint64_t GetBytesFed();");
	NONE_OF(streaming, "AudioStreaming.h", "GetNumSamplesWritten", "GetWritableBufferSize", "_totalSamplesWritten");
}

// The level readers' dead code, with unchecked reads: nothing called any of it
//   - get_generator_chunk and get_sound_chunk, which took a level's chunks for their kinds without asking what they were;
//   - Palette_Outdated, FixedPalette_Outdated, IsFixedPalette, and RIF_Child_Chunk's GetMD5Val, RemoveMD5Val and GetMD5Chunk, the same;
//   - Sprite_Header_Chunk's constructor that read a sprite file, and RIF_File_Chunk, which read a level file into another, both
//     trusting the file's sizes;
//   - a texture animation made as a copy of another (TEXANIM(TEXANIM*), CopyAnimData and FrameList's copy), whose FrameList took each
//     frame's picture number as a place in a table without checking it;
//   - String's substring, whose start with "to the end" for its length wrapped round to a length past the text.
static void LevelReadersDeadCode()
{
	printf("dead_code_test: the level readers' dead code stays out\n");

	std::string const avpChunk = Code("avpx/engine/files/avp_chunk.cpp", "RIF_IMPLEMENT_DYNCREATE(\"AVPGENNM\",AVP_Generator_Extra_Name_Chunk)");
	NONE_OF(avpChunk, "avp_chunk.cpp", "get_generator_chunk");
	std::string const avpChunkHeader = Code("avpx/engine/files/avp_chunk.hpp", "class AVP_Generator_Extra_Data_Chunk");
	NONE_OF(avpChunkHeader, "avp_chunk.hpp", "get_generator_chunk");

	std::string const sound = Code("avpx/engine/files/chunk_sound.cpp", "RIF_IMPLEMENT_DYNCREATE(\"SOUNDEXD\",Sound_Object_Extra_Data_Chunk)");
	NONE_OF(sound, "chunk_sound.cpp", "get_sound_chunk");
	std::string const soundHeader = Code("avpx/engine/files/chunk_sound.hpp", "class Sound_Object_Extra_Data_Chunk : public Chunk_With_Children");
	NONE_OF(soundHeader, "chunk_sound.hpp", "get_sound_chunk");

	std::string const palette = Code("avpx/engine/files/chunk_palette.cpp", "RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST(\"ENVPALET\",Environment_Palette_Chunk,8)");
	NONE_OF(palette, "chunk_palette.cpp", "Palette_Outdated", "IsFixedPalette", "RIF_Child_Chunk::GetMD5");
	std::string const paletteHeader = Code("avpx/engine/files/chunk_palette.hpp", "class RIF_Child_Chunk");
	NONE_OF(paletteHeader, "chunk_palette.hpp", "GetMD5Val", "RemoveMD5Val", "GetMD5Chunk");
	std::string const bitmapHeader = Code("avpx/engine/files/bitmap_names.hpp", "class Chunk_With_BMPs");
	NONE_OF(bitmapHeader, "bitmap_names.hpp", "Palette_Outdated", "IsFixedPalette");

	std::string const sprites = Code("avpx/engine/files/chunk_sprites.cpp", "RIF_IMPLEMENT_DYNCREATE(\"SPRIHEAD\",Sprite_Header_Chunk)");
	NONE_OF(sprites, "chunk_sprites.cpp", "Sprite_Header_Chunk::Sprite_Header_Chunk(const char");
	std::string const spritesHeader = Code("avpx/engine/files/chunk_sprites.hpp", "class Sprite_Header_Chunk : public Chunk_With_Children");
	NONE_OF(spritesHeader, "chunk_sprites.hpp", "Sprite_Header_Chunk(const char");

	std::string const files = Code("avpx/engine/files/mishchnk.cpp", "Environment_Data_Chunk * File_Chunk::get_env_data()");
	NONE_OF(files, "mishchnk.cpp", "RIF_File_Chunk", "SUBRIFFL");
	std::string const filesHeader = Code("avpx/engine/files/mishchnk.hpp", "class File_Chunk");
	NONE_OF(filesHeader, "mishchnk.hpp", "RIF_File_Chunk");
	NONE_OF(Code("avpx/engine/files/chunk.hpp", "class Chunk_With_Children"), "chunk.hpp", "RIF_File_Chunk");
	NONE_OF(Code("avpx/engine/files/chunk_object.hpp", "class Object_Chunk"), "chunk_object.hpp", "RIF_File_Chunk");
	NONE_OF(Code("avpx/engine/files/chunk_shape.hpp", "class Shape_Chunk"), "chunk_shape.hpp", "RIF_File_Chunk");
	NONE_OF(Code("avpx/engine/files/environment_chunk.hpp", "class Environment_Data_Chunk"), "environment_chunk.hpp", "RIF_File_Chunk");

	std::string const animation = Code("avpx/engine/files/animation_chunk.cpp", "bool TEXANIM::ImagesAreKnown(");
	NONE_OF(animation, "animation_chunk.cpp", "CopyAnimData", "TEXANIM(TEXANIM", "FrameList(TEXANIM* p,FrameList*");
	std::string const animationHeader = Code("avpx/engine/files/animation_chunk.hpp", "struct TEXANIM");
	NONE_OF(animationHeader, "animation_chunk.hpp", "CopyAnimData", "TEXANIM(TEXANIM", "FrameList(TEXANIM* p,FrameList*");

	std::string const text = Code("avpx/engine/text/avp_string.cpp", "String::~String()");
	NONE_OF(text, "avp_string.cpp", "size_t start", "maxlen");
	std::string const textHeader = Code("avpx/engine/text/avp_string.hpp", "class String");
	NONE_OF(textHeader, "avp_string.hpp", "operator () (size_t, size_t)", "_BIGSIZET");
}

int main()
{
	AudioStreamDeadCode();
	LevelReadersDeadCode();
	printf("dead_code_test: code that could never run stays out (#135)\n");

	// The xenoborg morph room
	Check(!FileIsThere("avpx/game/level-objects/bh_spcl.cpp") && !FileIsThere("avpx/game/level-objects/bh_spcl.h") && FileIsThere("avpx/game/level-objects/bh_types.cpp"),
		"the morph room's files, bh_spcl.cpp and bh_spcl.h, are gone (and the folder is the right one: bh_types.cpp is there)");
	std::string const project = ReadSourceFile("projects/windows/AvP.vcxproj"), filters = ReadSourceFile("projects/windows/AvP.vcxproj.filters");
	Check(Has(project, "bh_types.cpp") && Has(filters, "bh_types.cpp"), "the project files were read");
	Check(!Has(project, "bh_spcl") && !Has(filters, "bh_spcl"), "neither project file lists the morph room's files");

	std::string const types = Code("avpx/game/level-objects/bh_types.cpp", "void AssignAllSBNames()");
	NONE_OF(types, "bh_types.cpp", "bh_spcl.h", "XenoMorphRoom", "XENO_MORPH_ROOM", "I_BehaviourXenoborgMorphRoom", "door_lock_target", "lockable_door",
		"has_lock_target", "RequestEnvChangeViaLift", "SBNeededForNextEnv", "curr_stn->env");

	// The morph room's fade to black: bh_spcl.cpp held it, and hud.cpp set it to 0 and nothing else read it. A name a taken-out file
	// held is only gone once nothing names it, or the game won't link (GitHub's Build the game found this one)
	std::string const hud = Code("avpx/game/hud/hud.cpp", "void InitMarineHUD(void)");
	NONE_OF(hud, "hud.cpp", "RequestFadeToBlackLevel");

	std::string const setup = Code("avpx/game/levels/object_setup.cpp", "static void add_prox_door");
	NONE_OF(setup, "object_setup.cpp", "bh_spcl.h", "XENO_MORPH_ROOM", "xmrtt", "Xenoborg_Morph_Thingy", "has_lock_target", "ltt->environment", "ltt->orient");

	// The morph room's kind keeps its number, and nothing handles it
	std::string const kinds = Code("avpx/engine/world/strategy_def.h", "I_BehaviourLightFX,");
	std::string::size_type const test = kinds.find("I_BehaviourTest,"), room = kinds.find("I_BehaviourXenoborgMorphRoom,"), light = kinds.find("I_BehaviourLightFX,");
	Check(test != std::string::npos && room != std::string::npos && light != std::string::npos && test < room && room < light &&
		kinds.find_first_not_of(" \t\n", test + 16) == room && kinds.find_first_not_of(" \t\n", room + 29) == light,
		"the morph room's kind stays in the list, right after I_BehaviourTest and before I_BehaviourLightFX, so no kind's number moves");

	// The proximity door's lock by another door
	std::string const typesHeader = Code("avpx/game/level-objects/bh_types.h", "} PROXDOOR_BEHAV_BLOCK;");
	NONE_OF(typesHeader, "bh_types.h", "door_lock_target", "lockable_door", "has_lock_target");

	// A lift's change of environment, and everything only it used
	std::string const lift = Code("avpx/game/level-objects/bh_lift.cpp", "void LiftBehaveFun(STRATEGYBLOCK* sbptr)");
	NONE_OF(lift, "bh_lift.cpp", "CleanUpLiftControl", "TeleportFloorSwitches", "EC_Lift_Ctrl", "Old_Pos_Module", "RequestEnvChange", "->env",
		"lift_tt->environment", "->orient", "IntegrateNewEnvironment", "ChangeEnvironmentToEnv", "PreservedSB", "PreserveStBlocksInModule",
		"UpdateWeaponShape", "#if 0");

	std::string const liftHeader = Code("avpx/game/level-objects/bh_lift.h", "} LIFT_TOOLS_TEMPLATE;");
	NONE_OF(liftHeader, "bh_lift.h", "CleanUpLiftControl", "RequestEnvChange", "I_AVP_ENVIRONMENTS env", "int environment", "int orient");

	std::string const game = Code("avpx/game/main/game.cpp", "ObjectDynamics();");
	NONE_OF(game, "game.cpp", "RequestEnvChangeViaLift", "CleanUpLiftControl");

	std::string const system = Code("avpx/game/levels/system.cpp", "void LoadRifFile()");
	NONE_OF(system, "system.cpp", "ChangeEnvironmentToEnv", "IntegrateNewEnvironment");

	std::string const gamedef = Code("avpx/game/main/gamedef.h", "extern int Destroy_CurrentEnvironment();");
	NONE_OF(gamedef, "gamedef.h", "ChangeEnvironmentToEnv");

	std::string const strategy = Code("avpx/engine/world/strategy_def.cpp", "void DestroyAnyStrategyBlock(STRATEGYBLOCK *sbptr)");
	NONE_OF(strategy, "strategy_def.cpp", "PreservedSB", "PreserveStBlocksInModule", "SBNeededForNextEnv", "SB_Preserved", "MAX_PRESERVED_SB");
	NONE_OF(kinds, "strategy_def.h", "PreservedSB", "PreserveStBlocksInModule", "SBNeededForNextEnv", "MAX_PRESERVED_SB");

	std::string const weapons = Code("avpx/game/weapons/weapons.cpp", "void GetHierarchicalWeapon(");
	std::string const weaponsHeader = Code("avpx/game/weapons/weapons.h", "extern void GrabWeaponShape(PLAYER_WEAPON_DATA *weaponPtr);");
	NONE_OF(weapons, "weapons.cpp", "UpdateWeaponShape");
	NONE_OF(weaponsHeader, "weapons.h", "UpdateWeaponShape");

	// GetMeThisStrategyBlock and the yard doors only it read
	std::string const flow = Code("avpx/game/main/gameflow.cpp", "BOOL GameFlowOn = 1;");
	std::string const flowHeader = Code("avpx/game/main/gameflow.h", "GOT_LASTGAMEOBJECT,");
	NONE_OF(flow, "gameflow.cpp", "GetMeThisStrategyBlock", "GameStratblockList", "GT_YARD_DOOR");
	NONE_OF(flowHeader, "gameflow.h", "GetMeThisStrategyBlock", "GAMETARGETOBJECTS", "GAME_STRATBLOCK_LIST_ENTRY", "GT_YARD_DOOR");

	// The link switch's code under #if 0
	std::string const links = Code("avpx/game/level-objects/bh_link_switch.cpp", "static BOOL check_link_switch_states");
	NONE_OF(links, "bh_link_switch.cpp", "set_link_switch_states_off", "#if 0");

	if (checksFailed)
	{
		printf("dead_code_test: %d check(s) FAILED\n", checksFailed);
		return 1;
	}

	printf("dead_code_test: all checks passed\n");
	return 0;
}
