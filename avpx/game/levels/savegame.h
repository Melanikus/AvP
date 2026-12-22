// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   declares SaveBlockArrayFits, the shared check that a counted list from a save file fits its block and array
// Modified 2026-11-06 by Melanikus for the AvP port:
//   a block for a gun's own state
// Modified 2026-11-10 by Melanikus for the AvP port (SAVE-HOSTILE-1, part c):
//   a block for the level record, which level a save was made on (save_level_record.h), and the call that notes the level loaded
#ifndef savegame_h_
#define savegame_h_ 1

#define SAVELOAD_REQUEST_NONE -1
extern int LoadGameRequest; //slot number of game to be loaded
extern int SaveGameRequest;	//slot number of game to be saved

extern int NumberOfSavesLeft;

typedef enum save_block_type
{
	SaveBlock_MainHeader,
	SaveBlock_DeadStrategy,
	SaveBlock_Strategy,
	SaveBlock_Track,
	SaveBlock_GlobalHive,
	SaveBlock_Hierarchy,
	SaveBlock_HierarchySection,
	SaveBlock_HierarchyDecals,
	SaveBlock_HierarchyTween,
	SaveBlock_HierarchyDelta,
	SaveBlock_MiscGlobal,
	SaveBlock_MarineSquad,
	SaveBlock_Particles,
	SaveBlock_Decals,
	SaveBlock_PheromoneTrail,
	SaveBlock_VolumetricExplosions,
	SaveBlock_LightElements,
	SaveBlock_MessageHistory,
	SaveBlock_WeaponsCGlobals,
	SaveBlock_SoundState,
	SaveBlock_GunOwnState, // one gun's own state, straight after the player. See weapon_hooks.h
	// The level record: which level the save was made on, first in a new save's body (save_level_record.h). Last, so every block an older
	// save holds keeps its number.
	SaveBlock_LevelIdentity,
	// The layout stamp: which kind of build made the save. Only test builds of ours wrote one, and none does now (every build writes the one layout of
	// save_layout_map.h); a save that has one is refused. The number stays, so every block an older save holds keeps its number.
	SaveBlock_LayoutStamp,
}SAVE_BLOCK_TYPE;


//structure needs to be at the start of each block
typedef struct save_block_header
{
	SAVE_BLOCK_TYPE type;
	int size;
}SAVE_BLOCK_HEADER;
static_assert(sizeof(SAVE_BLOCK_HEADER) == 8, "SAVE_BLOCK_HEADER is kept in a file or sent over the network: its size is part of the format");


//structure to go at the start of stategy save blocks
typedef struct save_block_strategy_header
{
	SAVE_BLOCK_TYPE type;
	int size;

	AVP_BEHAVIOUR_TYPE bhvr_type;
	char SBname[SB_NAME_LENGTH];

}SAVE_BLOCK_STRATEGY_HEADER;
static_assert(sizeof(SAVE_BLOCK_STRATEGY_HEADER) == 20, "SAVE_BLOCK_STRATEGY_HEADER is kept in a file or sent over the network: its size is part of the format");

typedef struct level_save_block
{
	SAVE_BLOCK_HEADER header;

	char AvP_Save_String[8];

	unsigned char	Species;
	unsigned char	Episode;
	unsigned char	ElapsedTime_Hours;
	unsigned char	ElapsedTime_Minutes;
	unsigned int	ElapsedTime_Seconds;
	unsigned char	Difficulty;
	unsigned char 	NumberOfSavesLeft;//For Load/Save menu only (if it gets used)

}LEVEL_SAVE_BLOCK;
static_assert(sizeof(LEVEL_SAVE_BLOCK) == 28, "LEVEL_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");

// A SAVE MADE ON A CUSTOM MAP (AvP #419; added 2026-12-08 for the AvP port): the same first block, with the map's name after it, its string
// "AVPSAVE1" and its header's size this block's. The load page reads it to say which map the save is of, and a load starts that map by its
// name, looked up on the list of maps in avp_rifs/Custom (never used to build a path). The save's level record (SaveBlock_LevelIdentity) holds
// the map file's size and MD5, so the load is held to that very file. An AvPx before this one lists such a slot as empty (its size and string
// aren't a stock save's), so it never loads one; but it may save over it.
typedef struct level_save_block_custom
{
	LEVEL_SAVE_BLOCK level;
	char CustomMapName[40];   // custom_map_name.h's rule: 1 to 39 letters, ended with a 0 inside these 40 bytes

}LEVEL_SAVE_BLOCK_CUSTOM;
static_assert(sizeof(LEVEL_SAVE_BLOCK_CUSTOM) == 68, "LEVEL_SAVE_BLOCK_CUSTOM is kept in a file or sent over the network: its size is part of the format");

// How many loads have ended well since the game started (Hudson's loadat=; added 2026-12-08 for the AvP port)
int SaveGame_LoadsDone(void);


#define COPYELEMENT_LOAD(element) SAVELOAD_BEHAV->element = SAVELOAD_BLOCK->element;
#define COPYELEMENT_SAVE(element) SAVELOAD_BLOCK->element = SAVELOAD_BEHAV->element;

#define COPYELEMENT_LOAD_EXT(block,behav) behav=block;
#define COPYELEMENT_SAVE_EXT(block,behav) block=behav;

// COPYELEMENT_LOAD for a saved place, distance, speed, turn, quaternion or set of angles: the saved one is taken only when it is within the
// level's reach, and otherwise the object keeps its own, counted as refused (THE LEVEL'S REACH, save_checks.h; the file using one of these
// includes save_checks.h). Added 2026-11-30 by Melanikus (Drake) for the AvP port.
#define HOLDPLACE_LOAD(element) Save_HoldPlace(&SAVELOAD_BEHAV->element, &SAVELOAD_BLOCK->element);
#define HOLDDISTANCE_LOAD(element) Save_HoldDistance(&SAVELOAD_BEHAV->element, &SAVELOAD_BLOCK->element);
#define HOLDSPEED_LOAD(element) Save_HoldSpeed(&SAVELOAD_BEHAV->element, &SAVELOAD_BLOCK->element);
#define HOLDTURN_LOAD(element) Save_HoldTurn(&SAVELOAD_BEHAV->element, &SAVELOAD_BLOCK->element);
#define HOLDQUAT_LOAD(element) Save_HoldQuat(&SAVELOAD_BEHAV->element, &SAVELOAD_BLOCK->element);



extern void* GetPointerForSaveBlock(unsigned int size);
extern struct aimodule * GetPointerFromAIModuleIndex(int index);
extern int GetIndexFromAIModulePointer(struct aimodule* module);

extern SAVE_BLOCK_HEADER* GetNextBlockIfOfType(SAVE_BLOCK_TYPE type);

//for a block made of a fixed part of fixedSize bytes, which holds the element count at *countPtr, followed by an array
//of elements of elemSize bytes: TRUE when the fixed part fits in header->size, 0 <= count <= capacity and the elements
//fit in the rest of the block (no overflow). The caller keeps its own exact size test.
extern BOOL SaveBlockArrayFits(const SAVE_BLOCK_HEADER* header, int fixedSize, const int* countPtr, int elemSize, int capacity);

#define GET_SAVE_BLOCK_POINTER(blockStructDefinition, block) block = (blockStructDefinition*)GetPointerForSaveBlock(sizeof(*block))

#define GET_STRATEGY_SAVE_BLOCK(blockStructDefinition, block, sbPtr)\
	block = (blockStructDefinition*)GetPointerForSaveBlock(sizeof(*block));\
	block->header.type = SaveBlock_Strategy;\
	block->header.size = sizeof(*block);\
	block->header.bhvr_type = sbPtr->I_SBtype;\
	COPY_NAME(block->header.SBname,sbPtr->SBname);


extern void SaveGame();
extern void LoadSavedGame();
extern void ResetNumberOfSaves();

// The level that's loaded, as each new save records it and each load is held to (save_level_record.h): its name from the game's list of
// levels, and its file's size and MD5 sum as the level loader worked them out. system.cpp calls it as each level loads. A level with no
// record (one that wasn't read from a file) makes saves with none, and a save with a record isn't loaded on it.
extern void SaveGame_NoteTheLevel(const char *name, unsigned int fileBytes, const unsigned char sum[16]);

#endif
