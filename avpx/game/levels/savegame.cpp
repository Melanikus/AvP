// AvP port by Barry Duncan.
// Modified 2026-12-18 for the AvP port:
//   the buffer a save is built in grows by save_buffer.h, worked out in size_t and held to a most, where before its growth was worked out
//   in int, and a block size big enough wrapped it round and the block was written past the buffer's end
// Modified 2026-12-06 for the AvP port:
//   a save file's size is a 64-bit number, held to the sizes a save may be before any memory is set aside for it, every byte of it has
//   to be read, and what its packed part says it unpacks to is held the same way (save_file_read.h); where before a file of 4 GB or
//   more was read as its first few bytes, one of 2 GB to 4 GB stopped the game, and a short read was loaded from bytes never read
// Modified 2026-11-06 by Melanikus for the AvP port:
//   the M79's grenades go into a save when they are in the air, and a thrown staff goes in too
// Modified 2026-11-03 by Melanikus for the AvP port:
//   every block of a save file is checked before it is read: its header, its size and the compressed data;
//   the "saves left" message is written with a size limit; a game whose save file path cannot be made is not
//   saved, instead of overwriting another slot, and that does not cost the player a save; the buffer a save is
//   built in grows through ReallocMem
// Modified 2026-11-04 by Melanikus for the AvP port:
//   a save can't list the player as dead and take their strategy block away
//   each load says in the log how many values it refused, and by which check
// Modified 2026-11-05 by Melanikus for the AvP port:
//   a save whose file can't be written says so on the screen and doesn't cost a save, where before a release build said nothing and took one
//   a save that can't be written whole leaves the old one as it was, where before a full disk destroyed it and still said GAME SAVED
// Modified 2026-11-06 by Melanikus for the AvP port:
//   a save from when there were 11 weapon slots keeps its statistics
// Modified 2026-11-07 by Melanikus for the AvP port:
//   no saving on a custom map: a save names its level by campaign and episode, so loading one would start a stock level
// Modified 2026-11-08 by Melanikus for the AvP port:
//   no saving on a level the -n switch named either, for the same reason, and a load while one is played loads the save's own level
//   first (SAVE-LEVEL-1)
#include "3dc.h"
#include "save_file_write.h"
#include "save_file_read.h"
#include "save_buffer.h"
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
#include "bh_lift_door.h"
#include "game_statistics.h"
#include "user_profile.h"
#include "savegame.h"
#include "save_checks.h"
#include "save_level_record.h"
#include "save_layout_map.h"   // the save file's one layout, on every build (added 2026-12-22 for the AvP port)
#include "save_layout_convert.h"   // SaveLayout_CopyWithSpare
#include "huffman.hpp"
#include "FmvCutscenes.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include <assert.h>
#include "logstring.h"
#include "utilities.h"
#include "custom_maps.h"
#include "level_switch.h"
#include "avpx_parent.h"   // AvPxParent_AfterLoad: Set Parent's children put where the save left their parents (added 2026-12-18 for the AvP port, AvP #468)
#include "sun_light.h"   // SunLight_SayTheSkyClock: the dev-only line of the star clock right after a load (-dev -renderskyclock)

extern void NewOnScreenMessage(char *messagePtr);
extern BOOL GetFilenameForSaveSlot(int i, char *filenamePtr);
void ScanSaveSlots(void);
void RestartLevel();
extern void StartFMVAtFrame(int number, int frame);
extern void GetFMVInformation(int *messageNumberPtr, int *frameNumberPtr);

extern bool unlimitedSaves;

// The buffer a save is built in (save_buffer.h)
static SaveBuffer SaveInfo = {0,0,0,0,0};

static struct
{
	char* BufferStart;
	char* BufferPos;
	int BufferSize;
	int BufferSpaceLeft;

} LoadInfo = {0,0,0,0};


int LoadGameRequest = SAVELOAD_REQUEST_NONE; //slot number of game to be loaded
int SaveGameRequest = SAVELOAD_REQUEST_NONE; //slot number of game to be saved


#define NUM_SAVES_FOR_EASY_MODE 8
#define NUM_SAVES_FOR_MEDIUM_MODE 4
#define NUM_SAVES_FOR_HARD_MODE 2

int NumberOfSavesLeft;



static void SaveStrategies();
static void LoadStrategy(SAVE_BLOCK_STRATEGY_HEADER* header);

static void SaveDeadStrategies();
static void LoadDeadStrategy(SAVE_BLOCK_HEADER* block);


static void LoadMiscGlobalStuff(SAVE_BLOCK_HEADER* header);
static void SaveMiscGlobalStuff();

/*---------------------------------------------**
** externs for all the load and save functions **
**---------------------------------------------*/
extern void LoadStrategy_LiftDoor(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_LiftDoor(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_ProxDoor(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_ProxDoor(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_SwitchDoor(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_SwitchDoor(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_PlatformLift(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_PlatformLift(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_BinarySwitch(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_BinarySwitch(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_LinkSwitch(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_LinkSwitch(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Generator(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Generator(STRATEGYBLOCK* sbPtr);

extern void LoadHiveSettings(SAVE_BLOCK_HEADER* header);
extern void SaveHiveSettings();

extern void LoadStrategy_InanimateObject(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_InanimateObject(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_LightFx(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_LightFx(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_PlacedSound(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_PlacedSound(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Message(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Message(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_MissionComplete(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_MissionComplete(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_TrackObject(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_TrackObject(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Fan(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Fan(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_PlacedLight(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_PlacedLight(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_VideoScreen(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_VideoScreen(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_DeathVolume(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_DeathVolume(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_ParticleGenerator(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_ParticleGenerator(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_SelfDestruct(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_SelfDestruct(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Alien(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Alien(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Corpse(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Corpse(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_FaceHugger(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_FaceHugger(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Marine(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Marine(STRATEGYBLOCK* sbPtr);

extern void LoadMarineSquadState(SAVE_BLOCK_HEADER* header);
extern void SaveMarineSquadState();

extern void LoadStrategy_PlacedHierarchy(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_PlacedHierarchy(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Predator(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Predator(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Xenoborg(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Xenoborg(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Queen(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Queen(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Player(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Player(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Autogun(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Autogun(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_HierarchicalDebris(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_HierarchicalDebris(STRATEGYBLOCK* sbPtr);

extern void Load_Decals(SAVE_BLOCK_HEADER* header);
extern void Save_Decals();

extern void Load_Particles(SAVE_BLOCK_HEADER* header);
extern void Save_Particles();

extern void Load_VolumetricExplosions(SAVE_BLOCK_HEADER* header);
extern void Save_VolumetricExplosions();

extern void Load_PheromoneTrails(SAVE_BLOCK_HEADER* header);
extern void Save_PheromoneTrails();

extern void Load_LightElements(SAVE_BLOCK_HEADER* header);
extern void Save_LightElements();

extern void Load_MessageHistory(SAVE_BLOCK_HEADER* header);
extern void Save_MessageHistory();

extern void LoadStrategy_Grenade(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void LoadStrategy_M79Grenade(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_M79Grenade(STRATEGYBLOCK* sbPtr);
extern void LoadStrategy_ThrownStaff(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_ThrownStaff(STRATEGYBLOCK* sbPtr);
extern void SaveStrategy_Grenade(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_FlareGrenade(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_FlareGrenade(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_ProxGrenade(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_ProxGrenade(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Rocket(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Rocket(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_PPPlasmaBolt(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_PPPlasmaBolt(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_PredatorEnergyBolt(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_PredatorEnergyBolt(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_PulseGrenade(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_PulseGrenade(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_ClusterGrenade(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_ClusterGrenade(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Molotov(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Molotov(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_PredatorDisc(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_PredatorDisc(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_SpearBolt(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_SpearBolt(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Grapple(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Grapple(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_Debris(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Debris(STRATEGYBLOCK* sbPtr);

extern void LoadLevelHeader(SAVE_BLOCK_HEADER* header);
extern void SaveLevelHeader();

extern void Load_WeaponsCGlobals(SAVE_BLOCK_HEADER* header);
extern void Save_WeaponsCGlobals();

extern void Load_SoundState_NoRef(SAVE_BLOCK_HEADER* header);
extern void Save_SoundsWithNoReference();

extern void LoadStrategy_Frisbee(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_Frisbee(STRATEGYBLOCK* sbPtr);

extern void LoadStrategy_FrisbeeEnergyBolt(SAVE_BLOCK_STRATEGY_HEADER* header);
extern void SaveStrategy_FrisbeeEnergyBolt(STRATEGYBLOCK* sbPtr);

extern int DebuggingCommandsActive;

/*-----------------------------------------------------**
** end of externs for all the load and save functions  **
**-----------------------------------------------------*/

extern void DisplaySavesLeft();

/*
Functions for converting between ai modules and their indeces.
They don't really belong here , but they are only used by loading/saving at 
the moment.
*/

struct aimodule * GetPointerFromAIModuleIndex(int index)
{
	if (index>=0 && index<AIModuleArraySize)
	{
		return &AIModuleArray[index];
	}
	else
	{
		return NULL;
	}
}

int GetIndexFromAIModulePointer(struct aimodule* module)
{
	if(module)
		return module->m_index;
	else
		return -1;
}

// Room in the save's buffer for a block of size bytes, which the caller writes whole (save_buffer.h says how it grows, and why it can't
// hand back less room than asked for)
void* GetPointerForSaveBlock(unsigned int size)
{
	return SaveBuffer_Take(SaveInfo, size);
}

static void InitSaveGame()
{
	SaveInfo.BufferPos = SaveInfo.BufferStart;
	SaveInfo.BufferSpaceLeft = SaveInfo.BufferSize;
	SaveInfo.BufferSpaceUsed = 0;
}


static BOOL SaveGameAllowed()
{
	PLAYER_STATUS *playerStatusPtr;

	//can't save in multiplayer (or skirmish)
	if(AvP.Network != I_No_Network) return FALSE;

	//check player's state
	if(!Player) return FALSE;
	if(!Player->ObStrategyBlock) return FALSE;
	if(!Player->ObStrategyBlock->SBdataptr) return FALSE;

	playerStatusPtr = (PLAYER_STATUS*)Player->ObStrategyBlock->SBdataptr;

	//player must be alive , and not face hugged
	if(!playerStatusPtr->IsAlive) return FALSE;
	if(playerStatusPtr->MyFaceHugger) return FALSE;

	// A custom map saves its name in the save's first block (savegame.h, LEVEL_SAVE_BLOCK_CUSTOM; AvP #419, modified 2026-12-08 for the AvP port:
	// a custom map saved nothing, because a save named its level by campaign and episode only). One played with no name kept (with others) still
	// saves nothing
	if (CustomMaps_Playing() && !CustomMaps_PlayingName()[0])
	{
		NewOnScreenMessage(GetTextString(TEXTSTRING_SAVEGAME_NOTALLOWED));
		return FALSE;
	}

	// The same for a level the -n switch named: the save would name the level the menus chose, and later load onto that map (SAVE-LEVEL-1)
	if (PlayingLevelFromSwitch)
	{
		NewOnScreenMessage(GetTextString(TEXTSTRING_SAVEGAME_NOTALLOWED));
		LogString("save: not saved, because this level is the one -n named, and a save would name the level the menus chose instead");
		return FALSE;
	}

	//cheating?
	if(DebuggingCommandsActive || CheatMode_Active!=CHEATMODE_NONACTIVE)
	{
		NewOnScreenMessage(GetTextString(TEXTSTRING_SAVEGAME_NOTALLOWED));
		return FALSE;
	}

	//now check the number of saves left
	//first some validation
	
	if (NumberOfSavesLeft < 0) 
		NumberOfSavesLeft = 0;

	switch(AvP.Difficulty)
	{
		case I_Easy :
			if(NumberOfSavesLeft > NUM_SAVES_FOR_EASY_MODE) 
				NumberOfSavesLeft = NUM_SAVES_FOR_EASY_MODE;
			break;
		case I_Medium : 
			if(NumberOfSavesLeft > NUM_SAVES_FOR_MEDIUM_MODE) 
				NumberOfSavesLeft = NUM_SAVES_FOR_MEDIUM_MODE;
			break;
		case I_Hard :
		case I_Impossible :
			if(NumberOfSavesLeft > NUM_SAVES_FOR_HARD_MODE) 
				NumberOfSavesLeft = NUM_SAVES_FOR_HARD_MODE;
			break;
	}

	if (!unlimitedSaves)
	{
		if (!NumberOfSavesLeft)
		{
			NewOnScreenMessage(GetTextString(TEXTSTRING_SAVEGAME_NOSAVESLEFT));
			return FALSE;
		}
		
		NumberOfSavesLeft--;
	}

	//saving is allowed then
	return TRUE;
}

// ---- The level record (SAVE-HOSTILE-1, part c; save_level_record.h says why). Added 2026-11-10 by Melanikus for the AvP port.

// The level that's loaded, as system.cpp noted it when it loaded: what a new save records, and what a load is held to
static SaveLevelRecord levelLoaded;
static bool levelLoadedHasRecord = false;

// The record's block, as it's stored in the save: its header, then the record's 52 bytes
typedef struct level_identity_save_block
{
	SAVE_BLOCK_HEADER header;
	SaveLevelRecord record;
} LEVEL_IDENTITY_SAVE_BLOCK;
static_assert(sizeof(LEVEL_IDENTITY_SAVE_BLOCK) == 60, "LEVEL_IDENTITY_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");

void SaveGame_NoteTheLevel(const char *name, unsigned int fileBytes, const unsigned char sum[16])
{
	levelLoadedHasRecord = SaveLevel_Make(name, fileBytes, sum, &levelLoaded);
}

// The record, first in the save's body, so a load reads it before anything that would change the level
static void SaveLevelIdentity(void)
{
	if (!levelLoadedHasRecord)
	{
		LogString("save: this save carries no level record: the level wasn't read from a file, or its name isn't one a record can hold");
		return;
	}

	LEVEL_IDENTITY_SAVE_BLOCK *block = NULL;
	GET_SAVE_BLOCK_POINTER(LEVEL_IDENTITY_SAVE_BLOCK, block);
	block->header.type = SaveBlock_LevelIdentity;
	block->header.size = sizeof(*block);
	block->record = levelLoaded;
}

// ---- No layout stamp is written any more (2026-12-22, for the AvP port). Every build writes ONE layout, the Windows 32-bit one (save_layout_map.h), so a save
// loads on every build and there is nothing to stamp. Only test builds of ours wrote a stamp (save_layout.h); a save that has one is refused in words (below).

// Whether the save's first block lets the load go on (PO's ruling, 2026-11-10): a record of this level, and this copy of it, or no record
// at all (a save made before saves had one, which loads as it always did). A record that's refused as it's read, one of another level or
// another copy of this one, or one on a level with no record of its own to compare it with, stops the load. A record is used up here, so
// the blocks after it load as before.
static bool TheSaveIsForThisLevel(bool customMapSave)
{
	SAVE_BLOCK_HEADER const *const header = (SAVE_BLOCK_HEADER const *)LoadInfo.BufferPos;

	// A custom map's save (AvP #419; added 2026-12-08 for the AvP port) is never one made before records: it always has one, or isn't loaded
	if (customMapSave && (LoadInfo.BufferSpaceLeft < (int)sizeof(SAVE_BLOCK_HEADER) || header->type != SaveBlock_LevelIdentity))
	{
		LogString("save: not loaded: a custom map's save always has a level record first, and this one has none");
		return false;
	}

	if (LoadInfo.BufferSpaceLeft < (int)sizeof(SAVE_BLOCK_HEADER) || header->type != SaveBlock_LevelIdentity)
	{
		LogString("save: this save has no level record, as saves made before it don't, so it's loaded as it always was");
		return true;
	}

	if (header->size < (int)sizeof(SAVE_BLOCK_HEADER) || header->size > LoadInfo.BufferSpaceLeft)
	{
		LogString(std::string("save: not loaded: ") + SaveLevel_RefusalWords(kSaveLevelWrongSize));
		return false;
	}

	SaveLevelRecord saved;
	SaveLevelRefusal const read = SaveLevel_Read(header + 1, (size_t)header->size - sizeof(SAVE_BLOCK_HEADER), &saved);

	if (read != kSaveLevelRead)
	{
		LogString(std::string("save: not loaded: ") + SaveLevel_RefusalWords(read));
		return false;
	}

	if (!levelLoadedHasRecord)
	{
		LogString(std::string("save: not loaded: the save is for level ") + saved.name + ", and this level has no record to hold it to");
		return false;
	}

	SaveLevelMatch const match = SaveLevel_Compare(saved, levelLoaded);
	LogString(SaveLevel_LoadLine(match, saved, levelLoaded));

	if (match != kSaveLevelSameLevel)
	{
		return false;
	}

	LoadInfo.BufferPos += header->size;
	LoadInfo.BufferSpaceLeft -= header->size;
	return true;
}

// A save that carries a layout stamp is refused: only test builds of ours wrote one (they wrote the layout of their own build, which is not the one a save has now),
// and no build does any more. The blocks after the level record load as before.
static bool TheSaveHasNoLayoutStamp(void)
{
	SAVE_BLOCK_HEADER const *const header = (SAVE_BLOCK_HEADER const *)LoadInfo.BufferPos;

	if (LoadInfo.BufferSpaceLeft >= (int)sizeof(SAVE_BLOCK_HEADER) && header->type == SaveBlock_LayoutStamp)
	{
		LogString("save: not loaded: it carries a layout stamp, which only a test build wrote (every build now writes the one layout of the Windows 32-bit game)");
		return false;
	}

	return true;
}

void SaveGame()
{
	char filename[MAX_PATH];
	int headerLength;
	HuffmanPackage *packagePtr;

	//make sure there is a save request
	if(SaveGameRequest ==  SAVELOAD_REQUEST_NONE) return;

	if(SaveGameRequest<0 || SaveGameRequest>=NUMBER_OF_SAVE_SLOTS)
	{
		SaveGameRequest = SAVELOAD_REQUEST_NONE;		
		return;
	}

	//Work out the save file's name first. If it cannot be made, nothing can be saved, so the
	//player is told, and this comes before the check below so that it does not cost them a save.
	if(!GetFilenameForSaveSlot(SaveGameRequest,filename))
	{
		SaveGameRequest = SAVELOAD_REQUEST_NONE;
		NewOnScreenMessage("GAME NOT SAVED: ITS FILE PATH CANNOT BE USED");
		return;
	}

	//check that we are allowed to save at this point
	if(!SaveGameAllowed())
	{
		//cancel request
		SaveGameRequest = SAVELOAD_REQUEST_NONE;
		return;	
	}

	InitSaveGame();

	SaveLevelHeader();

	headerLength = SaveInfo.BufferSpaceUsed;

	// The level record first, so a load is held to it before anything changes the level (added 2026-11-10, SAVE-HOSTILE-1 part c)
	SaveLevelIdentity();

	SaveDeadStrategies();

	SaveStrategies();

	SaveHiveSettings();

	SaveMarineSquadState();

	SaveMiscGlobalStuff();

	Save_SoundsWithNoReference();

	//save particles etc.
	Save_Decals();
	Save_Particles();
	Save_VolumetricExplosions();
	Save_PheromoneTrails();
	Save_LightElements();

	Save_MessageHistory();

	Save_WeaponsCGlobals();


	
	//clear the save request
	SaveGameRequest = SAVELOAD_REQUEST_NONE;

	// EVERY BUILD WRITES THE ONE LAYOUT (save_layout_map.h): the blocks, built in this build's own struct layout, are rewritten in the Windows 32-bit one, with every
	// pointer and every padding byte 0, before they are packed. A block no map knows is the same bytes on every build and is copied.
	std::vector<uint8_t> fileBody;
	std::string layoutWhy;
	packagePtr = NULL;

	if (SaveLayout_NativeToFile(reinterpret_cast<const uint8_t*>(SaveInfo.BufferStart+headerLength), (size_t)(SaveInfo.BufferSpaceUsed-headerLength), &fileBody, &layoutWhy))
	{
		packagePtr = HuffmanCompression(fileBody.data(), (int)fileBody.size());
	}
	else
	{
		LogErrorString("save: not saved: " + layoutWhy);
	}

	// The new save goes in a file of its own, and only takes the old one's place once it's all there. See save_file_write.h.
	bool const saved = packagePtr && SaveFile_WriteSafely(filename, SaveInfo.BufferStart, headerLength, packagePtr, packagePtr->CompressedDataSize + sizeof(HuffmanPackage));

	if (packagePtr)
	{
		DeallocateMem(packagePtr);
	}

	// The player is told, and it doesn't cost them a save, because SaveGameAllowed took one off for a save that hasn't happened.
	if (!saved)
	{
		if (!unlimitedSaves)
		{
			NumberOfSavesLeft++;
		}

		NewOnScreenMessage("GAME NOT SAVED: ITS FILE CANNOT BE WRITTEN");
		return;
	}

	NewOnScreenMessage(GetTextString(TEXTSTRING_SAVEGAME_GAMESAVED));
	DisplaySavesLeft();
}

static void EndLoadGame()
{
	if (LoadInfo.BufferStart)
	{
		DeallocateMem(LoadInfo.BufferStart);
	}
	LoadInfo.BufferStart = NULL;
	LoadInfo.BufferPos = NULL;
	LoadInfo.BufferSize = 0;
	LoadInfo.BufferSpaceLeft = 0;

}

extern SAVE_SLOT_HEADER SaveGameSlot[];

extern int AlienEpisodeToPlay;
extern int MarineEpisodeToPlay;
extern int PredatorEpisodeToPlay;

BOOL ValidateLevelForLoadGameRequest(SAVE_SLOT_HEADER* save_slot)
{
	//see if we will need to change level
	if(save_slot->Species != AvP.PlayerType) return FALSE;

	//probably need to reload if in cheat mode
	if(CheatMode_Active!=CHEATMODE_NONACTIVE) return FALSE;

	// A level the -n switch named isn't the level the save's campaign and episode name, so the save's own level is loaded first. The
	// load goes back through the menus, and -n is ignored while a save loads (SAVE-LEVEL-1).
	if (PlayingLevelFromSwitch)
	{
		LogString("save: the save's own level is loaded first, because this level is the one -n named");
		return FALSE;
	}

	// A CUSTOM MAP'S SAVE loads on its own map only, and a stock save never on a custom map: otherwise the save's own level is started first,
	// through the menus (CheckForLoadGame). Its level record then holds the load to that very file (AvP #419; added 2026-12-08 for the AvP port)
	if (save_slot->CustomMapName[0] || CustomMaps_Playing())
	{
		bool const itsOwnMap = save_slot->CustomMapName[0] && _stricmp(save_slot->CustomMapName, CustomMaps_PlayingName()) == 0;

		if (!itsOwnMap)
		{
			LogString("save: the save's own level is loaded first, because this level is another map");
			return FALSE;
		}

		return AvP.Network == I_No_Network;
	}

	switch(save_slot->Species)
	{
		case I_Marine :
			if(save_slot->Episode != MarineEpisodeToPlay) return FALSE;;
			break;

		case I_Alien :
			if(save_slot->Episode != AlienEpisodeToPlay) return FALSE;
			break;

		case I_Predator :
			if(save_slot->Episode != PredatorEpisodeToPlay) return FALSE;
			break;
	}
	//certainly need to change level if in multiplayer (or skirmish)
	if(AvP.Network != I_No_Network) return FALSE;

	return TRUE;
}

// How many loads have ended well since the game started, for Hudson's loadat= (added 2026-12-08 for the AvP port, AvP #419)
static int savesLoaded = 0;

int SaveGame_LoadsDone(void)
{
	return savesLoaded;
}

void LoadSavedGame()
{
	SAVE_SLOT_HEADER* save_slot;
	char filename[MAX_PATH];
	HANDLE file;
	BOOL terminal_error = FALSE;

	if(LoadGameRequest == SAVELOAD_REQUEST_NONE) return;

	if(LoadGameRequest<0 || LoadGameRequest>=NUMBER_OF_SAVE_SLOTS)
	{
		LoadGameRequest = SAVELOAD_REQUEST_NONE;
		return;
	}

	//get the save_slot
	save_slot = &SaveGameSlot[LoadGameRequest];

	//make sure the slot is being used
	ScanSaveSlots();

	// Modified 2026-11-09 by Melanikus for the AvP port (#86): an empty slot ends the request. The 1999 code returned and kept it, so a
	// quick load (or the console's LOAD) from an empty slot stayed waiting: the save folder was read again every frame, and the next
	// save made in that slot was loaded the moment it was made, unasked. Every other way out of here, and out of SaveGame, ends its request.
	if(!save_slot->SlotUsed)
	{
		LogString("save: there's no save in that slot, so nothing is loaded");
		LoadGameRequest = SAVELOAD_REQUEST_NONE;
		return;
	}

	///make sure we're on the right level etc.
	if(!ValidateLevelForLoadGameRequest(save_slot))
	{
		AvP.MainLoopRunning = FALSE;
		return;
	}
	{
		extern int GlobalFrameCounter;
		if(!GlobalFrameCounter) return;
	}
	//set the difficulty level and restart the level
	AvP.Difficulty = static_cast<enum gamedifficulty>(save_slot->Difficulty);
	RestartLevel();

	//get the filename for the save slot
	GetFilenameForSaveSlot(LoadGameRequest,filename);

	//we can now clear the load request
	LoadGameRequest = SAVELOAD_REQUEST_NONE;

	Save_StartCountingRefusals();

	//load the file
	file = avp_CreateFile(filename,GENERIC_READ, 0, 0, OPEN_EXISTING,FILE_FLAG_RANDOM_ACCESS, 0);

	if(file==INVALID_HANDLE_VALUE)
	{
		//failed to load
		EndLoadGame();
		return;
	}

	// The file's whole size, held to the sizes a save may be before any memory is set aside for it, and every byte of it read
	// (save_file_read.h). A file refused here is a broken save: the player is told it couldn't be loaded, below.
	{
		long long const bytes = SaveFile_SizeOf(file);

		if (!SaveFile_SizeIsUsable(bytes))
		{
			LogString(SaveFile_SizeRefusalLine(bytes));
			terminal_error = TRUE;
		}
		else
		{
			//allocate buffer , and read file into memory
			LoadInfo.BufferSize = (int)bytes;
			LoadInfo.BufferStart = (char*) AllocateMem(LoadInfo.BufferSize);

			if (!SaveFile_ReadAll(file, LoadInfo.BufferStart, (DWORD)LoadInfo.BufferSize))
			{
				LogString(SaveFile_ShortReadLine(bytes));
				terminal_error = TRUE;
			}
		}
	}

	CloseHandle(file);

	LoadInfo.BufferPos = LoadInfo.BufferStart;
	LoadInfo.BufferSpaceLeft = LoadInfo.BufferSize;

	// attempt to access level header
	if (!terminal_error)
	{
		//read the next header
		SAVE_BLOCK_HEADER* header = (SAVE_BLOCK_HEADER*) LoadInfo.BufferPos;

		//the header must fit in the file before it is read, and its size must at least cover it
		if(LoadInfo.BufferSpaceLeft < (int)sizeof(SAVE_BLOCK_HEADER) || header->size < (int)sizeof(SAVE_BLOCK_HEADER))
		{
			LogErrorString("LoadSavedGame - invalid level header (file size " + Util::IntToString(LoadInfo.BufferSize) + ")");
			terminal_error = TRUE;
		}
		else if(header->size>LoadInfo.BufferSpaceLeft)
		{
			//oh dear, dodgy file
			GLOBALASSERT("Invalid save game header size"==0);
			terminal_error = TRUE;
		}
		else
		{
			//go to the next header
			LoadInfo.BufferPos += header->size;
			LoadInfo.BufferSpaceLeft -= header->size;
	
			switch(header->type)
			{
				case SaveBlock_MainHeader :
					LoadLevelHeader(header);
					break;
				default:
					GLOBALASSERT("Unrecognized save block type"==0);
					terminal_error = TRUE;
					break;
			}
		}
	}
	
	if (!terminal_error)
	{
		//the rest of the file is one Huffman package; it must at least hold the package header
		if (LoadInfo.BufferSpaceLeft >= (int)sizeof(HuffmanPackage) && !strncmp (LoadInfo.BufferPos, "REBCRIF1", 8))
		{
			//what the package says it unpacks to is held to the sizes a save may be, before the unpacker sets memory aside for it
			//(save_file_read.h)
			long long const unpacked = ((HuffmanPackage const *)LoadInfo.BufferPos)->UncompressedDataSize;

			if (!SaveFile_SizeIsUsable(unpacked))
			{
				LogString(SaveFile_UnpackedRefusalLine(unpacked));
				terminal_error = TRUE;
			}
			else
			{
				//checked decompression: rejects sizes and code tables that would overrun, never reads past the file
				char *uncompressedBufferPtr = HuffmanDecompressChecked((HuffmanPackage*)(LoadInfo.BufferPos), LoadInfo.BufferSpaceLeft);
				if (uncompressedBufferPtr)
				{
					LoadInfo.BufferSpaceLeft = ((HuffmanPackage*)LoadInfo.BufferPos)->UncompressedDataSize;
					DeallocateMem(LoadInfo.BufferStart);
					LoadInfo.BufferStart=uncompressedBufferPtr;
					LoadInfo.BufferPos = LoadInfo.BufferStart;

					// THE SAVE'S ONE LAYOUT BECOMES THIS BUILD'S OWN (save_layout_map.h): every block is rewritten, whole body at once, into the struct layout this
					// build's loaders read. A block whose size is not its kind's, or that does not fit, refuses the whole save, in words: nothing is half loaded.
					std::vector<uint8_t> nativeBody;
					std::string layoutWhy;

					if (SaveLayout_FileToNative(reinterpret_cast<const uint8_t*>(LoadInfo.BufferStart), (size_t)LoadInfo.BufferSpaceLeft, &nativeBody, &layoutWhy))
					{
						// What the decoder gave back had HUFFMAN_SPARE_BYTES of zeros after the body (huffman.hpp: a loader that reads a name or a number past its block's end stays inside
						// the memory, and finds a zero), and this buffer has to give the same: the loaders were written to rely on it.
						char *const nativeBuffer = (char*)AllocateMem(nativeBody.size() + HUFFMAN_SPARE_BYTES);

						SaveLayout_CopyWithSpare(nativeBody.data(), nativeBody.size(), reinterpret_cast<uint8_t*>(nativeBuffer), HUFFMAN_SPARE_BYTES);

						DeallocateMem(LoadInfo.BufferStart);
						LoadInfo.BufferStart = nativeBuffer;
						LoadInfo.BufferPos = LoadInfo.BufferStart;
						LoadInfo.BufferSpaceLeft = (int)nativeBody.size();
					}
					else
					{
						LogString("save: not loaded: " + layoutWhy);
						terminal_error = TRUE;
					}
				}
				else
				{
					LogErrorString("LoadSavedGame - the compressed save data is invalid");
					terminal_error = TRUE;
				}
			}
		}
		else
		{
			terminal_error = TRUE;
		}
	}

	// The level record, first in the body, before any block can change the level (added 2026-11-10 by Melanikus for the AvP port,
	// SAVE-HOSTILE-1 part c): a save for another level, or another copy of this one, isn't loaded
	if (!terminal_error && !TheSaveIsForThisLevel(save_slot->CustomMapName[0] != 0))
	{
		terminal_error = TRUE;
	}

	// A save with a layout stamp (a test build's) isn't loaded (see TheSaveHasNoLayoutStamp)
	if (!terminal_error && !TheSaveHasNoLayoutStamp())
	{
		terminal_error = TRUE;
	}

	//go through loading things
	while(LoadInfo.BufferSpaceLeft && !terminal_error)
	{
		//read the next header
		SAVE_BLOCK_HEADER* header = (SAVE_BLOCK_HEADER*) LoadInfo.BufferPos;

		//the header itself must fit in what is left, and a block must at least hold its header: a size of 0 never
		//advances (the load hangs) and a negative one moves backwards
		if(LoadInfo.BufferSpaceLeft < (int)sizeof(SAVE_BLOCK_HEADER) || header->size < (int)sizeof(SAVE_BLOCK_HEADER))
		{
			LogErrorString("LoadSavedGame - invalid save block header (space left " + Util::IntToString(LoadInfo.BufferSpaceLeft) + ")");
			terminal_error = TRUE;
			break;
		}

		if(header->size>LoadInfo.BufferSpaceLeft)
		{
			//oh dear, dodgy file
			GLOBALASSERT("Invalid save game header size"==0);
			terminal_error = TRUE;
			break;
		}
		
		//go to the next header
		LoadInfo.BufferPos += header->size;
		LoadInfo.BufferSpaceLeft -= header->size;


		switch(header->type)
		{
			case SaveBlock_MainHeader :
				LoadLevelHeader(header);
				break;

			case SaveBlock_DeadStrategy :
				LoadDeadStrategy(header);
				break;

			case SaveBlock_Strategy :
				LoadStrategy((SAVE_BLOCK_STRATEGY_HEADER*) header);
				break;

			case SaveBlock_Track :
				//all these should be used up by the various strategy loaders
				GLOBALASSERT("Unexpected track save block"==0);
				break;

			case SaveBlock_Hierarchy :
				//all these should be used up by the various strategy loaders
				GLOBALASSERT("Unexpected hierarchy save block"==0);
				break;

			case SaveBlock_HierarchySection :
				//all these should be used up by the various strategy loaders
				GLOBALASSERT("Unexpected hierarchy section save block"==0);
				break;
			
			case SaveBlock_HierarchyTween :
				//all these should be used up by the various strategy loaders
				GLOBALASSERT("Unexpected hierarchy tween save block"==0);
				break;
			
			case SaveBlock_HierarchyDecals :
				//all these should be used up by the various strategy loaders
				GLOBALASSERT("Unexpected hierarchy decal save block"==0);
				break;

			case SaveBlock_HierarchyDelta :
				//all these should be used up by the various strategy loaders
				GLOBALASSERT("Unexpected hierarchy delta save block"==0);
				break;

			case SaveBlock_GlobalHive :
				LoadHiveSettings(header);
				break;

			case SaveBlock_MiscGlobal :
				LoadMiscGlobalStuff(header);
				break;

			case SaveBlock_MarineSquad :
				LoadMarineSquadState(header);
				break;

			case SaveBlock_Particles :
				Load_Particles(header);
				break;

			case SaveBlock_Decals :
				Load_Decals(header);
				break;

			case SaveBlock_PheromoneTrail :
				Load_PheromoneTrails(header);
				break;

			case SaveBlock_VolumetricExplosions :
				Load_VolumetricExplosions(header);
				break;

			case SaveBlock_LightElements :
				Load_LightElements(header);
				break;

			case SaveBlock_MessageHistory :
				Load_MessageHistory(header);
				break;

			case SaveBlock_WeaponsCGlobals :
				Load_WeaponsCGlobals(header);
				break;

			case SaveBlock_SoundState :
				Load_SoundState_NoRef(header);
				break;

			// A level record anywhere but first, where TheSaveIsForThisLevel has already used it up, is one the game never writes:
			// a second one, or one moved after blocks that have changed the level (added 2026-11-10, SAVE-HOSTILE-1 part c)
			case SaveBlock_LevelIdentity :
				LogString("save: not loaded: its level record isn't first, where the game writes it");
				terminal_error = TRUE;
				break;

			// A layout stamp anywhere but right after the level record, where TheSaveIsOfThisLayout has already used it up, is one the game never writes
			case SaveBlock_LayoutStamp :
				LogString("save: not loaded: its layout stamp isn't where the game writes it");
				terminal_error = TRUE;
				break;

			default :
				GLOBALASSERT("Unrecognized save block type"==0);
				terminal_error = TRUE;
				break;
		}
	}

	if(terminal_error)
	{
		//the save file was screwed , restart the level to be on the safe side
		RestartLevel();
		NewOnScreenMessage(GetTextString(TEXTSTRING_SAVEGAME_ERRORLOADING));
	}

	//on a save the player really made, this has to say none: see save_checks.h
	{
		char refusals[600] = { 0 };

		Save_DescribeRefusals(refusals, sizeof(refusals));
		LogString(refusals);
	}

	EndLoadGame();

	RemoveDestroyedStrategyBlocks();

	// AvPx's Set Parent (avpx_parent.h): each child put where the save left its parent, and a small track object's own place taken again from its
	// own track as the save left it (added 2026-12-18 for the AvP port, AvP #468)
	AvPxParent_AfterLoad();

	//make sure all the containing modules are set properly
	{
        int sbIndex = 0;
        STRATEGYBLOCK *sbPtr;

        /* loop thro' the strategy block list, looking for objects that need to have
        their visibilities managed ... */
        while(sbIndex < NumActiveStBlocks)
        {
        	sbPtr = ActiveStBlockList[sbIndex++];
        	if(sbPtr->maintainVisibility && sbPtr->DynPtr)
			{
        		MODULE* newModule;
        		newModule = ModuleFromPosition(&(sbPtr->DynPtr->Position), (sbPtr->containingModule));

				if(newModule) sbPtr->containingModule = newModule;
			}
        }
	}

	AllNewModuleHandler();

	DoObjectVisibilities();

	ResetFrameCounter();

	if(!terminal_error)
	{
		savesLoaded++;
		LogString("save: loaded");
		SunLight_SayTheSkyClock("right after the saved game was loaded");   // the dev-only line of the star clock (-dev -renderskyclock, sky_clock_line.h)
		NewOnScreenMessage(GetTextString(TEXTSTRING_SAVEGAME_GAMELOADED));
		DisplaySavesLeft();
	}
}

SAVE_BLOCK_HEADER* GetNextBlockIfOfType(SAVE_BLOCK_TYPE type)
{
	SAVE_BLOCK_HEADER* header;

	GLOBALASSERT(LoadInfo.BufferPos);

	if(LoadInfo.BufferSpaceLeft==0)
	{
		//no more blocks left
		return 0;
	}
	
	//look at the next header in the buffer (it must fit in what is left, and a block must at least hold its header:
	//a size of 0 would be returned again and again by the loops that call this)
	if(LoadInfo.BufferSpaceLeft < (int)sizeof(SAVE_BLOCK_HEADER))
	{
		LogErrorString("GetNextBlockIfOfType - save data ends inside a block header");
		return 0;
	}
	header = (SAVE_BLOCK_HEADER*) LoadInfo.BufferPos;
	if(header->size < (int)sizeof(SAVE_BLOCK_HEADER))
	{
		LogErrorString("GetNextBlockIfOfType - invalid save block size " + Util::IntToString(header->size));
		return 0;
	}
	if(header->size>LoadInfo.BufferSpaceLeft)
	{
		//oh dear, dodgy file
		GLOBALASSERT("Invalid save game header size"==0);
		return 0;
	}

	//see if the header is of the type that we are after
	if(header->type == type)
	{
		//okay , advance the buffer position , and return this header
		LoadInfo.BufferPos += header->size;
		LoadInfo.BufferSpaceLeft -= header->size;

		return header;
	}
	else
	{
		//out of luck
		return 0;
	}
}

//the count and the size of a "fixed part + array" block both come from the save file: the loaders' own size test
//(fixed + count * elemSize == header->size, in int) wraps for a large count, and they copy count elements
BOOL SaveBlockArrayFits(const SAVE_BLOCK_HEADER* header, int fixedSize, const int* countPtr, int elemSize, int capacity)
{
	int count;

	if(!header || !countPtr || fixedSize < (int)sizeof(SAVE_BLOCK_HEADER) || elemSize <= 0) return FALSE;

	//the fixed part (which holds the count) must be inside the block before the count is read
	if(header->size < fixedSize)
	{
		Save_NoteRefused("a list's count");
		LogErrorString("SaveBlockArrayFits - block type " + Util::IntToString(header->type) + " is smaller than its header");
		return FALSE;
	}

	count = *countPtr;
	if(count < 0 || count > capacity || count > (header->size - fixedSize) / elemSize)
	{
		Save_NoteRefused("a list's count");
		LogErrorString("SaveBlockArrayFits - block type " + Util::IntToString(header->type) + ": invalid count " + Util::IntToString(count));
		return FALSE;
	}

	return TRUE;
}

static void SaveStrategies()
{
	int i;

	for(i=0;i<NumActiveStBlocks;i++)
	{
		STRATEGYBLOCK* sbPtr = ActiveStBlockList[i];

		switch(sbPtr->I_SBtype)
		{
			case I_BehaviourMarinePlayer :
				SaveStrategy_Player(sbPtr);
				break;

			case I_BehaviourLiftDoor :
				SaveStrategy_LiftDoor(sbPtr);
				break;

			case I_BehaviourProximityDoor :
				SaveStrategy_ProxDoor(sbPtr);
				break;

			case I_BehaviourSwitchDoor :
				SaveStrategy_SwitchDoor(sbPtr);
				break;

			case I_BehaviourPlatform :
				SaveStrategy_PlatformLift(sbPtr);
				break;

			case I_BehaviourBinarySwitch :
				SaveStrategy_BinarySwitch(sbPtr);
				break;

			case I_BehaviourLinkSwitch :
				SaveStrategy_LinkSwitch(sbPtr);
				break;

			case I_BehaviourGenerator :
				SaveStrategy_Generator(sbPtr);
				break;

			case I_BehaviourInanimateObject :
				SaveStrategy_InanimateObject(sbPtr);
				break;

			case I_BehaviourLightFX :
				SaveStrategy_LightFx(sbPtr);
				break;

			case I_BehaviourPlacedSound :
				SaveStrategy_PlacedSound(sbPtr);
				break;

			case I_BehaviourMessage :
				SaveStrategy_Message(sbPtr);
				break;

			case I_BehaviourMissionComplete :
				SaveStrategy_MissionComplete(sbPtr);
				break;

			case I_BehaviourTrackObject :
				SaveStrategy_TrackObject(sbPtr);
				break;

			case I_BehaviourFan :
				SaveStrategy_Fan(sbPtr);
				break;

			case I_BehaviourPlacedLight :
				SaveStrategy_PlacedLight(sbPtr);
				break;

			case I_BehaviourVideoScreen :
				SaveStrategy_VideoScreen(sbPtr);
				break;

			case I_BehaviourSelfDestruct :
				SaveStrategy_SelfDestruct(sbPtr);
				break;

			case I_BehaviourParticleGenerator :
				SaveStrategy_ParticleGenerator(sbPtr);
				break;

			case I_BehaviourDeathVolume :
				SaveStrategy_DeathVolume(sbPtr);
				break;

			case I_BehaviourAlien :
			   	SaveStrategy_Alien(sbPtr);
				break;

			case I_BehaviourNetCorpse :
			   	SaveStrategy_Corpse(sbPtr);
				break;

			case I_BehaviourFaceHugger :
			   	SaveStrategy_FaceHugger(sbPtr);
				break;

			case I_BehaviourMarine :
			   	SaveStrategy_Marine(sbPtr);
				break;

			case I_BehaviourPlacedHierarchy :
			   	SaveStrategy_PlacedHierarchy(sbPtr);
				break;

			case I_BehaviourPredator :
			   	SaveStrategy_Predator(sbPtr);
				break;

			case I_BehaviourXenoborg :
			   	SaveStrategy_Xenoborg(sbPtr);
				break;

			case I_BehaviourQueenAlien :
			   	SaveStrategy_Queen(sbPtr);
				break;

			case I_BehaviourAutoGun :
			   	SaveStrategy_Autogun(sbPtr);
				break;

			case I_BehaviourHierarchicalFragment :
			   	SaveStrategy_HierarchicalDebris(sbPtr);
				break;

			case I_BehaviourGrenade :
				SaveStrategy_Grenade(sbPtr);
				break;

			case I_BehaviourM79Grenade :
			case I_BehaviourM79FireGrenade :
			case I_BehaviourM79FragGrenade :
				SaveStrategy_M79Grenade(sbPtr);
				break;

			case I_BehaviourFlareGrenade :
				SaveStrategy_FlareGrenade(sbPtr);
				break;

			case I_BehaviourProximityGrenade :
				SaveStrategy_ProxGrenade(sbPtr);
				break;

			case I_BehaviourRocket :
				SaveStrategy_Rocket(sbPtr);
				break;

			case I_BehaviourPPPlasmaBolt :
				SaveStrategy_PPPlasmaBolt(sbPtr);
				break;

			case I_BehaviourPredatorEnergyBolt :
				SaveStrategy_PredatorEnergyBolt(sbPtr);
				break;

			case I_BehaviourFrisbeeEnergyBolt :
				SaveStrategy_FrisbeeEnergyBolt(sbPtr);
				break;

			case I_BehaviourPulseGrenade :
				SaveStrategy_PulseGrenade(sbPtr);
				break;

			case I_BehaviourClusterGrenade :
				SaveStrategy_ClusterGrenade(sbPtr);
				break;

			case I_BehaviourMolotov :
				SaveStrategy_Molotov(sbPtr);
				break;

			case I_BehaviourPredatorDisc_SeekTrack :
				SaveStrategy_PredatorDisc(sbPtr);
				break;

			case I_BehaviourSpeargunBolt :
				SaveStrategy_SpearBolt(sbPtr);
				break;

			case I_BehaviourThrownStaff :
				SaveStrategy_ThrownStaff(sbPtr);
				break;

			case I_BehaviourGrapplingHook :
				SaveStrategy_Grapple(sbPtr);
				break;

			case I_BehaviourFragment :
				SaveStrategy_Debris(sbPtr);
				break;
	
			case I_BehaviourFrisbee :
				SaveStrategy_Frisbee(sbPtr);
				break;

			default: ;
		}
	}
}

static void LoadStrategy(SAVE_BLOCK_STRATEGY_HEADER* header)
{
	//the behaviour type and the name are read from the block, so the whole strategy header must be there
	if(header->size < (int)sizeof(SAVE_BLOCK_STRATEGY_HEADER)) return;

	switch(header->bhvr_type)
	{
		case I_BehaviourMarinePlayer :
			LoadStrategy_Player(header);
			break;

		case I_BehaviourLiftDoor :
			LoadStrategy_LiftDoor(header);
			break;

		case I_BehaviourProximityDoor :
			LoadStrategy_ProxDoor(header);
			break;

		case I_BehaviourSwitchDoor :
			LoadStrategy_SwitchDoor(header);
			break;

		case I_BehaviourPlatform :
			LoadStrategy_PlatformLift(header);
			break;

		case I_BehaviourBinarySwitch :
			LoadStrategy_BinarySwitch(header);
			break;

		case I_BehaviourLinkSwitch :
			LoadStrategy_LinkSwitch(header);
			break;

		case I_BehaviourGenerator :
			LoadStrategy_Generator(header);
			break;

		case I_BehaviourInanimateObject :
			LoadStrategy_InanimateObject(header);
			break;

		case I_BehaviourLightFX :
			LoadStrategy_LightFx(header);
			break;

		case I_BehaviourPlacedSound :
			LoadStrategy_PlacedSound(header);
			break;

		case I_BehaviourMessage :
			LoadStrategy_Message(header);
			break;

		case I_BehaviourMissionComplete :
			LoadStrategy_MissionComplete(header);
			break;

		case I_BehaviourTrackObject :
			LoadStrategy_TrackObject(header);
			break;

		case I_BehaviourFan :
			LoadStrategy_Fan(header);
			break;

		case I_BehaviourPlacedLight :
			LoadStrategy_PlacedLight(header);
			break;

		case I_BehaviourVideoScreen :
			LoadStrategy_VideoScreen(header);
			break;

		case I_BehaviourSelfDestruct :
			LoadStrategy_SelfDestruct(header);
			break;

		case I_BehaviourParticleGenerator :
			LoadStrategy_ParticleGenerator(header);
			break;

		case I_BehaviourDeathVolume :
			LoadStrategy_DeathVolume(header);
			break;

		case I_BehaviourAlien :
			LoadStrategy_Alien(header);
			break;

		case I_BehaviourNetCorpse :
		   	LoadStrategy_Corpse(header);
			break;

		case I_BehaviourFaceHugger :
		   	LoadStrategy_FaceHugger(header);
			break;

		case I_BehaviourMarine :
		   	LoadStrategy_Marine(header);
			break;

		case I_BehaviourPlacedHierarchy :
		   	LoadStrategy_PlacedHierarchy(header);
			break;

		case I_BehaviourPredator :
		   	LoadStrategy_Predator(header);
			break;

		case I_BehaviourXenoborg :
		   	LoadStrategy_Xenoborg(header);
			break;

		case I_BehaviourQueenAlien :
		   	LoadStrategy_Queen(header);
			break;

		case I_BehaviourAutoGun :
		   	LoadStrategy_Autogun(header);
			break;

		case I_BehaviourHierarchicalFragment :
		   	LoadStrategy_HierarchicalDebris(header);
			break;

		case I_BehaviourGrenade :
			LoadStrategy_Grenade(header);
			break;

		case I_BehaviourM79Grenade :
		case I_BehaviourM79FireGrenade :
		case I_BehaviourM79FragGrenade :
			LoadStrategy_M79Grenade(header);
			break;

		case I_BehaviourFlareGrenade :
			LoadStrategy_FlareGrenade(header);
			break;

		case I_BehaviourProximityGrenade :
			LoadStrategy_ProxGrenade(header);
			break;

		case I_BehaviourRocket :
			LoadStrategy_Rocket(header);
			break;

		case I_BehaviourPPPlasmaBolt :
			LoadStrategy_PPPlasmaBolt(header);
			break;

		case I_BehaviourPredatorEnergyBolt :
			LoadStrategy_PredatorEnergyBolt(header);
			break;

		case I_BehaviourFrisbeeEnergyBolt :
			LoadStrategy_FrisbeeEnergyBolt(header);
			break;

		case I_BehaviourPulseGrenade :
			LoadStrategy_PulseGrenade(header);
			break;

		case I_BehaviourClusterGrenade :
			LoadStrategy_ClusterGrenade(header);
			break;

		case I_BehaviourMolotov :
			LoadStrategy_Molotov(header);
			break;

		case I_BehaviourPredatorDisc_SeekTrack :
			LoadStrategy_PredatorDisc(header);
			break;

		case I_BehaviourSpeargunBolt :
			LoadStrategy_SpearBolt(header);
			break;

		case I_BehaviourThrownStaff :
			LoadStrategy_ThrownStaff(header);
			break;

		case I_BehaviourGrapplingHook :
			LoadStrategy_Grapple(header);
			break;

		case I_BehaviourFragment :
			LoadStrategy_Debris(header);
			break;

		case I_BehaviourFrisbee :
			LoadStrategy_Frisbee(header);
			break;
		default: ;
	}
}


/*------------------------------------**
** Loading and saving dead strategies **
**------------------------------------*/

typedef struct dead_strategy_save_block
{
	SAVE_BLOCK_HEADER header;
	char SBname[SB_NAME_LENGTH];
}DEAD_STRATEGY_SAVE_BLOCK;
static_assert(sizeof(DEAD_STRATEGY_SAVE_BLOCK) == 16, "DEAD_STRATEGY_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");

static void SaveDeadStrategies()
{
	extern STRATEGYBLOCK FreeStBlockData[];
	int i;
	STRATEGYBLOCK* sbPtr = &FreeStBlockData[0];

	//search for all the strategies that existed at the start , and have been destroyed
	for(i=0;i<maxstblocks;i++ , sbPtr++)
	{
		if(sbPtr->SBflags.destroyed_but_preserved)
		{
			DEAD_STRATEGY_SAVE_BLOCK* block;	
			GET_SAVE_BLOCK_POINTER(DEAD_STRATEGY_SAVE_BLOCK, block);

			block->header.type = SaveBlock_DeadStrategy;
			block->header.size = sizeof(*block);

			COPY_NAME(block->SBname,sbPtr->SBname);
		}
	}
}

static void LoadDeadStrategy(SAVE_BLOCK_HEADER* header)
{
	DEAD_STRATEGY_SAVE_BLOCK* block = (DEAD_STRATEGY_SAVE_BLOCK*) header;

	//the name is read from the block, so it must be all there
	if(header->size < (int)sizeof(*block)) return;

	//The game runs on the player's block being there, so a save can't take it away. A dead player is never saved.
	STRATEGYBLOCK* sbPtr = FindSBWithName(block->SBname);
	if(sbPtr && sbPtr != Player->ObStrategyBlock)
	{
		DestroyAnyStrategyBlock(sbPtr);
	}
	else if(sbPtr)
	{
		Save_NoteRefused("the player's block being taken away");
	}
}


/*--------------------------------------------------------------------------------**
** Loading and saving miscellaneos global rubbish that  has nowhere else to live **
**--------------------------------------------------------------------------------*/

extern unsigned int IncrementalSBname;
extern int PlayersMaxHeightWhilstNotInContactWithGround;


#include "weapon_slots.h"

typedef struct misc_global_save_block
{
	SAVE_BLOCK_HEADER header;

	unsigned int IncrementalSBname;
	AvP_GameStats CurrentGameStatistics;
	int PlayersMaxHeightWhilstNotInContactWithGround;
	int  NumberOfSavesLeft;

	int FMV_MessageNumber; 
	int FMV_FrameNumber;

}MISC_GLOBAL_SAVE_BLOCK;
static_assert(sizeof(MISC_GLOBAL_SAVE_BLOCK) == 452, "MISC_GLOBAL_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");

static void LoadMiscGlobalStuff(SAVE_BLOCK_HEADER* header)
{
	MISC_GLOBAL_SAVE_BLOCK* block;
	block = (MISC_GLOBAL_SAVE_BLOCK*) header;

	// In a save from when there were 11 weapon slots, the statistics have three shorter lists. Without this, the size check below would quietly lose his statistics and his saves left.
	MISC_GLOBAL_SAVE_BLOCK upgraded[2];
	if(block->header.size == (int)(sizeof(*block) - 3 * kSlotsAddedSinceOlderSaves * sizeof(unsigned int)))
	{
		size_t size = block->header.size;

		size = Slots_UpgradeArray(block, size, &upgraded[0], sizeof(upgraded[0]), offsetof(MISC_GLOBAL_SAVE_BLOCK, CurrentGameStatistics.WeaponTimes), sizeof(unsigned int));
		size = Slots_UpgradeArray(&upgraded[0], size, &upgraded[1], sizeof(upgraded[1]), offsetof(MISC_GLOBAL_SAVE_BLOCK, CurrentGameStatistics.ShotsFired), sizeof(unsigned int));
		size = Slots_UpgradeArray(&upgraded[1], size, &upgraded[0], sizeof(upgraded[0]), offsetof(MISC_GLOBAL_SAVE_BLOCK, CurrentGameStatistics.ShotsHit), sizeof(unsigned int));

		if(size != sizeof(*block)) return;

		upgraded[0].header.size = (int)size;
		block = &upgraded[0];
	}

	if(block->header.size != sizeof(*block)) return;

	IncrementalSBname = block->IncrementalSBname;
	CurrentGameStatistics = block->CurrentGameStatistics;
	PlayersMaxHeightWhilstNotInContactWithGround = block->PlayersMaxHeightWhilstNotInContactWithGround;
	NumberOfSavesLeft = block-> NumberOfSavesLeft;

	StartFMVAtFrame(block->FMV_MessageNumber,block->FMV_FrameNumber);
}

static void SaveMiscGlobalStuff()
{
	MISC_GLOBAL_SAVE_BLOCK* block;
	block = static_cast<MISC_GLOBAL_SAVE_BLOCK*>(GetPointerForSaveBlock(sizeof(*block)));

	//fill in the header
	block->header.type = SaveBlock_MiscGlobal;
	block->header.size = sizeof(*block);

	block->IncrementalSBname = IncrementalSBname;
	block->CurrentGameStatistics = CurrentGameStatistics;
	block->PlayersMaxHeightWhilstNotInContactWithGround = PlayersMaxHeightWhilstNotInContactWithGround;
	block->NumberOfSavesLeft =  NumberOfSavesLeft;

	GetFMVInformation(&block->FMV_MessageNumber,&block->FMV_FrameNumber);
}

extern void DisplaySavesLeft()
{
	char text [100];

	// text holds 100 bytes. The words come from the game's language text file on
	// disk, so _snprintf stops at 99 characters, and we write the end marker (the
	// zero byte that ends a text) into the last byte ourselves, because _snprintf
	// leaves it out when it has to cut the text short. Text that fits comes out
	// exactly as before.
	_snprintf(text, sizeof(text) - 1, "%s: %d", GetTextString(TEXTSTRING_SAVEGAME_SAVESLEFT), NumberOfSavesLeft);
	text[sizeof(text) - 1] = '\0';

	NewOnScreenMessage(text);
}

extern void ResetNumberOfSaves()
{
	switch(AvP.Difficulty)
	{
		case I_Easy :
			NumberOfSavesLeft = NUM_SAVES_FOR_EASY_MODE;
			break;
		case I_Medium :
			NumberOfSavesLeft = NUM_SAVES_FOR_MEDIUM_MODE;
			break;
		case I_Hard :
		case I_Impossible :
			NumberOfSavesLeft = NUM_SAVES_FOR_HARD_MODE;
			break;
		default:
			break;
	}
}
