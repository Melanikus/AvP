// AvP port by Barry Duncan.
// Modified 2026-12-20 for the AvP port:
//   a sequence's frames are linked by naming the previous frame's member, never the address of a member of the packed KEYFRAME_DATA
// Modified 2026-12-14 for the AvP port:
//   a level's ships in the sky (AVPXSHIP, avpx/game/weather-water/ship_record.h) are read, held to the level's limits and to their star system, and kept for the
//   sky's drawing (AvPxData_Ships)
// Modified 2026-12-12 for the AvP port:
//   the note on IsARealAIModule says how the reader now treats a slave whose master isn't a master (R-RIF-2)
//   a placed object's place from its parent, at the level's scale, is held as every place the level gives is (ScaledWithin, level_scale.h)
// Modified 2026-12-06 for the AvP port:
//   copy_rif_data, AvPxData_ReadWaterAgain and AvPxData_ReadSkyAgain hold the cap on what one file makes the game's log say
//   (level_log.h FileLogCapHeld)
//   an AI module's list of neighbours is asked whether a module is in it in one step (ai_module_neighbours.h), where it was walked for
//   each entry the level file gives, which took minutes with a million entries
//   LoadModuleData, the Debug build's half of the level editor's Link with AVP, is in its own file now, module_link_game.cpp
//   copy_rif_data: in a Debug build with -keeprif, a module with no links of its own gets its list from AllocateMem, as a module with
//   links does, because Link with AVP frees a module's list when it gives it new links
//   build_hierarchy: a sequence's frames come in their places from get_frames_by_place, which checks each place, instead of each going
//   straight into the place it names; a model whose sections can't be built stops the game, and says why (Stop_On_Model)
// Modified 2026-11-18 by Melanikus (Frost) for the AvP port:
//   load_rif_bitmap: the level editor's Prefer .BMP over .RIM (R_SetEditorPreferBmp) tries the picture as a .bmp first; the game never sets it
// Modified 2026-11-14 by Melanikus for the AvP port:
//   every value the level's scale multiplies is held to the bound it has at a scale of 1 (R-RIF-2, level_scale.h)
// Modified 2026-11-14 by Melanikus for the AvP port:
//   avp_try_load_rif: a level file the loader refuses comes back as INVALID_RIFFHANDLE, with nothing shown (chunk_load.cpp)
// Modified 2026-11-08 by Melanikus for the AvP port:
//   a handle can be asked for the size and MD5 sum of the file it was loaded from (level_file_sum.h)
// Modified 2026-11-06 by Melanikus for the AvP port:
//   a set of a model's clothes can be named by its number, so another machine can draw the same one;
//   in a game that plays as single player, a Predator's starting equipment is the level's, not the host's Allow rows
// Modified 2026-11-03 by Melanikus for the AvP port:
//   text is copied using the exact length measured when its space was made, and the debug decal save
//   makes its new chunk from data laid out as in a level file, removing any old chunks first; a level file's
//   decals are limited to the room the game has for them, and unknown kinds of decal are skipped;
//   the module name read from avp_rifs/module.aaa (debug builds only) always ends inside its buffer; a sound
//   file path too long for its buffer, or a sound with an impossible number, is skipped, like a missing sound;
//   a shape set collection is limited to the sets and shapes the game has room for, and one with an impossible
//   number is left out; when two sounds have the same number, the earlier one is given back; a shape's list of
//   baked colours has a place for every point, even if the file has fewer colours
// Modified 2026-11-04 by Melanikus for the AvP port:
//   each of a level's own shapes gets its list of polygon facts once it's finished.
//   a shape records how many baked colours it holds
// Modified 2026-11-05 by Melanikus for the AvP port:
//   a texture's name from a level file has to pass the check in level_file_name.h before it's opened
//   number is left out; when two sounds have the same number, the earlier one is given back
//   a model that lacks a part the game needs stops the game with a message naming the part
//   baked colours has a place for every point, even if the file has fewer colours; the list of shapes grows through
//   ReallocMem
//   a model's frame with no length gets the shortest length there is, because a sequence of them would hang the game
// Modified 2026-11-07 by Melanikus for the AvP port:
//   a placed decal's texture offset is turned from the level file's 16.16 into pixels as it's read, and back as the
//   debug decal save writes it, and a decal whose offset isn't one of its kind's pictures is left out (decal_offset.h).
//   The fix follows Bobblen's avp-forever (282ebb1, 8a0e408), rewritten
//   a model's name is copied with the 0 that ends it written on a line of its own
//   a set of random textures with no name is passed over (2026-11-14)
//   a sound's name and the level's name from the level file go to the log only as safe copies (2026-11-14)
// Modified 2026-11-14 by Melanikus for the AvP port:
//   no number from the AI module setup is used as a place in its arrays unless it's a real place (IsARealAIModule)
// Modified 2026-12-01 by Melanikus for the AvP port:
//   a model's detail-level distances are used only from a list of exactly ten, where only an assert stood; any other list gives the
//   game's own distances, and the log says why
// Modified 2026-12-06 for the AvP port:
//   a hierarchy's own sequence time (build_time_list) is worked out in 64 bits and held to what an int holds, where a time of
//   32,768 ms or more ran the multiply past an int (level_numbers.h)
#define DB_LEVEL 2

#include "3dc.h"
#include "plain_write.h"   // a file is written only through plain_write.h, never through a link (card 6, Tao 1)
#include "inline.h"
#include "module.h"
#include "list_tem.hpp"
#include "chunk_load.hpp"
#include "level_scale.h"
#include "projload.hpp"
#include "gamedef.h"
#include "chunk_shape.hpp"
#include "environment_chunk.hpp"
#include "chunk_object.hpp"
#include "chunk_palette.hpp"
#include "bitmap_names.hpp"
#include "chunk_textures.h"
#include "strategy_chunk.hpp"
#include "animation_chunk.hpp"
#include "chunk_light.hpp"
#include "avp_chunk.hpp"
#include "path_chunk.hpp"
#include "object_setup.hpp"
#include "npcsetup.h"
#include "chunk_sprites.hpp"
#include <math.h>
#include "chunk_waypoint.hpp"
#include "texture_relief.h"
#include "planet_picture.h"
#include "level_log.h"   // the cap on what one file makes the game's log say (FileLogCapHeld)
#include "view_switches.h"
#include "hierarchy_chunk.hpp"
#include "animation_objects.hpp"
#include "sequences.h"
#include "chunk_fragments.hpp"
#include "hierplace.hpp"
#include "level_numbers.h"
#include "pfarlocs.h"
#include "progress_bar.h"
#include "strategy_def.h"
#include "equipment.h"
#include "bh_ais.h"
#include "bh_types.h"
#include "bh_placed_hierarchy.h"
#include "bh_marine.h"
#include "pvisible.h"
#include "psndplat.h"
#include "jsndsup.h"
#include "d3d_hud.h"
#include "decal.h"
#include "decal_offset.h"
#include "mempool.h"
#include "pldnet.h"
#include "inventory.h"
#include <vector>
#include "TextureManager.h"
#include "renderer.h"   // R_SetEditorPreferBmp
#include "utilities.h"
#include "logstring.h"
#include "surface_normals.h"
#include "shadow_reach.h"
#include "level_file_name.h"
#include "custom_maps.h"     // CustomMaps_PlayingATestRunsMap: a test run's map may have no single-player start
#include "test_run_start.h"  // and then the player starts at one of its multiplayer starts
#include "model_needs.h"
#include <string>
#include "track.h"
#include "bh_track.h"   // AVPXRIDE: a track object that carries its riders (TakeRide), Frost 2026-12-02
#include "avpx_data.h"   // AvPx's own data in a level, AVPXDATA (Frost 2026-11-29)
#include "avpx_weather_ask.h"   // what the run asked of the weather (the rain and snow proof of concept)
#include "weather_settings.h"   // the level's own weather record: its writer, its hostile reader (the rain and snow proof of concept)
#include "flood_apply.h"        // the level's flood and snow settings (AVPXFLOD): its hostile reader and the apply that puts them on the game (flood_settings.h)
#include "water_taps.h"         // the level's own water sources and drains (water_tap_record.h's items), made the flood's asks (FromTap)
#include "avpx_data_rules.h"   // the AVPXDATA readers' checks, with no game around them (a unit test reaches them: tests/avpx_data_rules_test.cpp)
#include "sun_light.h"   // the sky a level chose, taken off at the next level's read (SunLight_GiveBackSky; added 2026-12-06 for the AvP port)
#include "level_sky.h"   // a level's own sun (AVPXSUNS) read and put on, under the launch words (added 2026-12-06 for the AvP port)
#include "star_system.h"   // a level's star system (AVPXSYST), read as hostile bytes (added 2026-12-08 for the AvP port)
#include "avpx_water_card.h"   // the card's water tiles (TileAt), for the floor's baked light at their corners (WaterFloorBase)
#include "bh_sounds.h"   // a waterfall's own sound is a placed sound of the level's own kind (SOUND_TOOLS_TEMPLATE)
#include "md5.h"         // and its number is made from its name, as the level's own sounds' are
#include "chunk_sound.hpp"   // AVPXPRNT: a placed sound that follows a track object is found by its name (TakeParent; added 2026-12-08 for the AvP port)
#include "avpx_parent.h"     // and the links kept go to Set Parent (avpx_parent.h)
#include "ai_module_neighbours.h"   // an AI module's list of neighbours, asked in one step whether a module is in it

// object_setup.cpp's: one object for the level's list, made into the game's own when the level starts (create_strategies_from_list)
void AddToBehaviourList(const char *name, const ObjectID &ID, AVP_BEHAVIOUR_TYPE sb_type, void *bhdata, int shapeindex,
                        Object_Alternate_Locations_Chunk *loc_chunk, int flags);

// store texture handles for ingame textures
std::vector<texID_t> ingameTextureList;

// extern variables
extern int VideoMode;
extern VECTORCH PlayerStartLocation;
extern MATRIXCH PlayerStartMat;
extern FARENTRYPOINTSHEADER *FALLP_EntryPoints;
extern RIFFHANDLE env_rif;
extern BOOL KeepMainRifFile;
extern int SkyColour_R;
extern int SkyColour_G;
extern int SkyColour_B;

// extern functions
extern void NewOnScreenMessage(char *messagePtr);
extern void add_placed_hierarchy(Placed_Hierarchy_Chunk* phc,const char* fname,const char* hname);
extern void MulQuat(QUAT *q1,QUAT *q2,QUAT *output);
extern void SetupFragmentType(Fragment_Type_Chunk* ftc);
extern void DeallocateAllFragments();
extern void LoseAllNonCommonSounds();
extern void PurgeMSLShapeList();

BOOL LevelHasStars;

// new directories for new-style graphics - to be determined properly
char const *FirstTex_Directory = "Graphics"; // currently relative to cwd
char const *SecondTex_Directory = 0; // will be the src safe shadow for development builds
								//used for cd graphics directory in final version

char *Rif_Sound_Directory = 0;//set for the main level rif

static char *light_set_name = "NORMALLT";

static Object_Chunk **o_chunk_array;
static int *aimodule_indeces; //array parallel to o_chunk_array

// Is this number a real place in AIModuleArray? Place 0 is kept empty, so real places go from 1 up to the array's size. A module the
// setup below gives no place keeps -1, so every number taken from aimodule_indeces is asked about here before it's used as a place in
// AIModuleArray or in the list of ways in beside it. The reader already leaves no module at -1 that way: a slave whose master isn't a
// master has its link left out, so its module is a plain one with a place of its own (AI_Module_Slave_Chunk, chunk_waypoint.cpp; since
// 2026-12-12, R-RIF-2: the level was refused). This is so that no other way to -1 can ever reach those arrays.
// Added 2026-11-14 by Melanikus for the AvP port.
static bool IsARealAIModule(int index)
{
	return index >= 1 && index < AIModuleArraySize;
}


void setup_preplaced_decals(File_Chunk *fc, Environment_Data_Chunk *edc);
/////////////////////////////////////////
// Functions which operate on RIFFHANDLEs
/////////////////////////////////////////

static_assert(kTestRunStartFlag == AVPGENFLAG_MULTIPLAYERSTART && kTestRunStartForMarine == AVPGENFLAG_AVPGAMEMODEMARINE &&
              kTestRunStartForAlien == AVPGENFLAG_AVPGAMEMODEALIEN && kTestRunStartForPredator == AVPGENFLAG_AVPGAMEMODEPREDATOR,
              "test_run_start.h tells a multiplayer start by the level format's own flags");

// A TEST RUN'S MAP WITH NO SINGLE-PLAYER START (added 2026-12-23 for the AvP port). The player is put at the map's first multiplayer start for
// the species played, or for want of one at its first multiplayer start of any (test_run_start.h says which). The place is held to the level's
// limits as every place read from a level is. The facing is the one number a generator has, a turn about the upright, made into the player's
// facing the way a multiplayer game makes it (pldnet.cpp). A map that has neither kind of start stays at 0, 0, 0, and the log says so.
static void StartAtAMultiplayerStart(Chunk_With_Children *objects)
{
	uint32_t const speciesFlag = AvP.PlayerType == I_Alien ? kTestRunStartForAlien : AvP.PlayerType == I_Predator ? kTestRunStartForPredator : kTestRunStartForMarine;
	List<Chunk *> generators;
	AVP_Generator_Chunk *best = 0;
	int bestIs = kTestRunStartNot;

	objects->lookup_child("AVPGENER", generators);

	for (LIF<Chunk *> each(&generators); !each.done(); each.next())
	{
		AVP_Generator_Chunk *const generator = (AVP_Generator_Chunk *)each();
		int const howGood = TestRunStart_HowGood(generator->type, (uint32_t)generator->flags, speciesFlag);

		if (TestRunStart_Takes(bestIs, howGood))
		{
			best = generator;
			bestIs = howGood;
		}
	}

	if (!best)
	{
		LogString("level: this test run's map has no single-player start and no multiplayer start, so the player starts at 0, 0, 0");
		CustomMaps_ATestRunsMapStartedAt(kTestRunStartedAtNone);
		return;
	}

	PlayerStartLocation.vx = ScaledWithin(best->location.x, local_scale, kScaledPlaceMost, "a place, at the level's scale");
	PlayerStartLocation.vy = ScaledWithin(best->location.y, local_scale, kScaledPlaceMost, "a place, at the level's scale");
	PlayerStartLocation.vz = ScaledWithin(best->location.z, local_scale, kScaledPlaceMost, "a place, at the level's scale");

	EULER turn;

	turn.EulerX = 0;
	turn.EulerY = best->orientation & 4095;
	turn.EulerZ = 0;
	CreateEulerMatrix(&turn, &PlayerStartMat);
	TransposeMatrixCH(&PlayerStartMat);
	CustomMaps_ATestRunsMapStartedAt(bestIs == kTestRunStartThisSpecies ? kTestRunStartedAtThisSpecies : kTestRunStartedAtOtherSpecies);

	LogString(std::string("level: this test run's map has no single-player start, so the player starts at its first multiplayer start ") +
	          (bestIs == kTestRunStartThisSpecies ? "for the species played" : "of any (it has none for the species played)") + ": " +
	          std::to_string(PlayerStartLocation.vx) + ", " + std::to_string(PlayerStartLocation.vy) + ", " + std::to_string(PlayerStartLocation.vz));
}

void setup_start_position(RIFFHANDLE h)
{
	Chunk *pChunk = h->envd->lookup_single_child("SPECLOBJ");
	AVP_Player_Start_Chunk *start_chunk = 0;
	if (pChunk)
	{
		List<Chunk*> start_list;
		((Chunk_With_Children*)pChunk)->lookup_child("AVPSTART",start_list);

		if (start_list.size())
			start_chunk=(AVP_Player_Start_Chunk*)start_list.first_entry();
	}
	if (start_chunk)
	{
		PlayerStartLocation.vx = ScaledWithin(start_chunk->location.x, local_scale, kScaledPlaceMost, "a place, at the level's scale");
		PlayerStartLocation.vy = ScaledWithin(start_chunk->location.y, local_scale, kScaledPlaceMost, "a place, at the level's scale");
		PlayerStartLocation.vz = ScaledWithin(start_chunk->location.z, local_scale, kScaledPlaceMost, "a place, at the level's scale");

		PlayerStartMat.mat11 = start_chunk->orientation.mat11;
		PlayerStartMat.mat12 = start_chunk->orientation.mat12;
		PlayerStartMat.mat13 = start_chunk->orientation.mat13;
		PlayerStartMat.mat21 = start_chunk->orientation.mat21;
		PlayerStartMat.mat22 = start_chunk->orientation.mat22;
		PlayerStartMat.mat23 = start_chunk->orientation.mat23;
		PlayerStartMat.mat31 = start_chunk->orientation.mat31;
		PlayerStartMat.mat32 = start_chunk->orientation.mat32;
		PlayerStartMat.mat33 = start_chunk->orientation.mat33;

		if (CustomMaps_PlayingATestRunsMap())
		{
			CustomMaps_ATestRunsMapStartedAt(kTestRunStartedAtItsOwn);   // for the run's result
		}
	}
	else
	{
		PlayerStartLocation.vx=0;
		PlayerStartLocation.vy=0;
		PlayerStartLocation.vz=0;
		
		PlayerStartMat.mat11=65536;
		PlayerStartMat.mat12=0;
		PlayerStartMat.mat13=0;
		PlayerStartMat.mat21=0;
		PlayerStartMat.mat22=65536;
		PlayerStartMat.mat23=0;
		PlayerStartMat.mat31=0;
		PlayerStartMat.mat32=0;
		PlayerStartMat.mat33=65536;

		// only a test run's own map is ever given another start: every other level starts where it always has
		if (pChunk && CustomMaps_PlayingATestRunsMap())
		{
			StartAtAMultiplayerStart((Chunk_With_Children *)pChunk);
		}
	}
}

void setup_paths(RIFFHANDLE h)
{
	PathArraySize=0;
	PathArray=0;
	
	Chunk * pChunk = h->envd->lookup_single_child("SPECLOBJ");
	if(!pChunk) return;
	
	List<Chunk*> pathlist;
	((Chunk_With_Children*)pChunk)->lookup_child("AVPPATH2",pathlist);

	if(!pathlist.size()) return;
	
	//find the highest path index

	LIF<Chunk*> plif(&pathlist);
	for(;!plif.done();plif.next())
	{
		AVP_Path_Chunk* apc=(AVP_Path_Chunk*) plif();
		PathArraySize=max(PathArraySize,apc->PathID+1);	
	}

	PathArray=(PATHHEADER*)PoolAllocateMem(sizeof(PATHHEADER)*PathArraySize);
	for(int i=0;i<PathArraySize;i++)
	{
		PathArray[i].path_length=0;
		PathArray[i].modules_in_path=0;
	}
	
	for(plif.restart();!plif.done();plif.next())
	{
		AVP_Path_Chunk* apc=(AVP_Path_Chunk*) plif();
		if(!apc->PathLength) continue;

		PATHHEADER* path=&PathArray[apc->PathID];
		
		int length=apc->PathLength;
		if(apc->flags & PathFlag_BackAndForth)
		{
			length=max(length,(length-1)*2);
		}
		
		path->modules_in_path=(AIMODULE**)PoolAllocateMem(sizeof(AIMODULE*)*length);
	
		for(int i=0;i<apc->PathLength;i++)
		{
			Object_Chunk* path_object=h->fc->get_object_by_index(apc->Path[i].module_index);
			if(!path_object)continue;
			if(path_object->program_object_index==-1) continue;
			int const path_ai_module=aimodule_indeces[path_object->program_object_index];
			if(!IsARealAIModule(path_ai_module)) continue;
			AIMODULE* path_module=&AIModuleArray[path_ai_module];
			
			//if this ai module is the same as the previous one in the path , ignore it
			if(path->path_length)
			{
				if(path_module==path->modules_in_path[path->path_length-1])continue;
			}

			path->modules_in_path[path->path_length]=path_module;
			path->path_length++;
		}

		if(apc->flags & PathFlag_BackAndForth)
		{
			for(int i=path->path_length-2;i>0;i--)
			{
				path->modules_in_path[path->path_length]=path->modules_in_path[i];
				path->path_length++;
			}
		}
	}
}

void set_environment_properties(Environment_Data_Chunk* edc)
{
	GLOBALASSERT(edc);
	AVP_Environment_Settings_Chunk* env_set=GetAVPEnvironmentSettings(edc);
	GLOBALASSERT(env_set);

//set sky colour 
	SkyColour_R=env_set->settings->sky_colour_red;
	SkyColour_G=env_set->settings->sky_colour_green;
	SkyColour_B=env_set->settings->sky_colour_blue;

	LevelHasStars=env_set->settings->stars_in_sky;

//get starting equipment data
	StartingEquipment.marine_jetpack=env_set->settings->marine_jetpack;

	StartingEquipment.predator_pistol=env_set->settings->predator_pistol;
	StartingEquipment.predator_plasmacaster=env_set->settings->predator_plasmacaster;
	StartingEquipment.predator_disc=env_set->settings->predator_disc;
	StartingEquipment.predator_medicomp=env_set->settings->predator_medicomp;
	StartingEquipment.predator_grappling_hook=env_set->settings->predator_grappling_hook;
	StartingEquipment.predator_num_spears=env_set->settings->predator_num_spears;

	if(!SameAsSinglePlayer())
	{
		StartingEquipment.predator_pistol=netGameData.allowPistol;	
		StartingEquipment.predator_plasmacaster=netGameData.allowPlasmaCaster;	
		StartingEquipment.predator_disc=netGameData.allowDisc;	
		StartingEquipment.predator_medicomp=netGameData.allowMedicomp;	
		
		if(!netGameData.allowSpeargun)
		{
			StartingEquipment.predator_num_spears=0;
		}
	}
}


int ConvertObjectIndexToPathIndex(int path_index,int object_index)
{
	if(path_index<0 || path_index>=PathArraySize)
	{
		return -1; //path doesn't exist
	}
	
	Object_Chunk* oc=env_rif->fc->get_object_by_index(object_index);
	if(!oc)
	{
		return -1; //object doesn't exist
	}
	int module_index=oc->program_object_index;
	if(module_index==-1)
	{
		return -1; //object isn't a module
	}
	int aimodule_index=aimodule_indeces[module_index];
	if(!IsARealAIModule(aimodule_index))
	{
		return -1; //module isn't in any AI module, so it isn't in the path
	}

	PATHHEADER* path=&PathArray[path_index];
	
	for(int i=0;i<path->path_length;i++)
	{
		if(path->modules_in_path[i]==&AIModuleArray[aimodule_index])
		{
			return i; //found the module in the path
		}
	}

	return -1; //module isn't in path
}


void pre_process_shape (RIFFHANDLE, ChunkShape & cs, Chunk_With_Children * shape_chunk, int /*flags*/)
{
	Shape_Merge_Data_Chunk * smdc = 0;

	Chunk *pChunk = shape_chunk->lookup_single_child("SHPMRGDT");
	if (pChunk) {
		smdc = (Shape_Merge_Data_Chunk *) pChunk;
	}

	if (smdc) {
		merge_polygons_in_chunkshape(cs, smdc);
	}
}

void set_local_scale(RIFFHANDLE h, int /*flags*/)
{
	local_scale = GlobalScale;

	if (h->envd)
	{
		Chunk * pChunk = h->envd->lookup_single_child ("ENVSDSCL");
		if (pChunk) {
			local_scale *= ((Environment_Scale_Chunk *)pChunk)->scale;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////
//placed hierarchy stuff

struct LoadedPlacedHierarchy
{
	void load_rif();
	void unload();
	
	const char* file_name;
	const char* hier_name;
	RIFFHANDLE placed_rif;
};

#define NumPlacedHierarchy 3
LoadedPlacedHierarchy PlacedHierarchyArray[NumPlacedHierarchy]=
{
	{ "dropship","dropship",INVALID_RIFFHANDLE },
	{ "pred ship fury","pred ship fury",INVALID_RIFFHANDLE },
	{ "pred ship ob","pred ship ob",INVALID_RIFFHANDLE },
};


void LoadedPlacedHierarchy::load_rif()
{
	if (placed_rif!=INVALID_RIFFHANDLE) return;
	char file_path[100];
	sprintf(file_path,"avp_huds/%s.rif",file_name);
	
	placed_rif=avp_load_rif_non_env(file_path);
	if (placed_rif != INVALID_RIFFHANDLE)
	{
		copy_rif_data(placed_rif,CCF_IMAGEGROUPSET + CCF_LOAD_AS_HIERARCHY_IF_EXISTS+CCF_DONT_INITIALISE_TEXTURES,0,0);
		unload_rif(placed_rif);
	}
}

void LoadedPlacedHierarchy::unload()
{
	if(placed_rif!=INVALID_RIFFHANDLE)
	{
		avp_undo_rif_load(placed_rif); // destroys copied shapes
	}
	placed_rif=INVALID_RIFFHANDLE;
}

void setup_placed_hierarchies(Environment_Data_Chunk * envd)
{
	GLOBALASSERT(envd);
	Special_Objects_Chunk* soc=(Special_Objects_Chunk*)envd->lookup_single_child("SPECLOBJ");
	if(!soc) return;

	List<Chunk*> chlist;
	soc->lookup_child("PLACHIER",chlist);

	for(LIF<Chunk*> chlif(&chlist);!chlif.done();chlif.next())
	{
		Placed_Hierarchy_Chunk* phc=(Placed_Hierarchy_Chunk*)chlif();
		Placed_Hierarchy_Data_Chunk* phdc=phc->get_data_chunk();

		if(phdc->hierarchy_index<0 || phdc->hierarchy_index>=NumPlacedHierarchy) continue;

		//need to store the current sound directory , since it will get altered when loading the 
		//hierarchy rif file.
		char* Temp_Rif_Sound_Directory = Rif_Sound_Directory;
		
		PlacedHierarchyArray[phdc->hierarchy_index].load_rif();

		//restore the sound directory
		Rif_Sound_Directory = Temp_Rif_Sound_Directory;

		add_placed_hierarchy(phc,PlacedHierarchyArray[phdc->hierarchy_index].file_name,PlacedHierarchyArray[phdc->hierarchy_index].hier_name);
	}
}

void unload_placed_hierarchies()
{
	for(int i=0;i<NumPlacedHierarchy;i++)
	{
		PlacedHierarchyArray[i].unload();
	}
}




///////////////////////////////////////////////////////////////////////////////
// stuff for handling hierarchies

List <Global_Hierarchy_Store *> Global_Hierarchy_Library;
List<Hierarchy_ID_Time_Pair*> Global_Hierarchy_Store::time_list;

Global_Hierarchy_Store::Global_Hierarchy_Store (RIFFHANDLE h)
{
	GLOBALASSERT (h->envd);

	Chunk * pChunk = h->envd->lookup_single_child ("RIFFNAME");

	RIF_Name_Chunk * rnc = (RIF_Name_Chunk *) pChunk;

	GLOBALASSERT (rnc);

	size_t const riffname_size = strlen (rnc->rif_name)+1;
	riffname = (char*) PoolAllocateMem(riffname_size);
	memcpy (riffname, rnc->rif_name, riffname_size);

	rif_hand=h;

	sound_array=0;

	//load the sounds used by this file
	List<Chunk*> chlist;
	h->fc->lookup_child("INDSOUND",chlist);

	//find the highest sound index
	int max_index=-1;

	LIF<Chunk*> chlif(&chlist);
	for(;!chlif.done();chlif.next())
	{
		Indexed_Sound_Chunk* isc=(Indexed_Sound_Chunk*)chlif();
		if (isc->index_is_valid())
		{
			max_index=max(max_index,isc->index);
		}
		else
		{
			LogErrorString("level file gives a sound an impossible number: " + Util::IntToString(isc->index));
		}
	}
	//now create a large enough array , and fill it in
	num_sounds=max_index+1;
	if(max_index>=0)
	{
		//find this rif's sound directory
		Sound_Directory_Chunk* dir_chunk=(Sound_Directory_Chunk*) h->envd->lookup_single_child("SOUNDDIR");
		char wavname[200];

		VECTORCH ZeroVector={0,0,0};

		sound_array=(HIERARCHY_SOUND*) PoolAllocateMem(sizeof(HIERARCHY_SOUND)*(max_index+1));
		for(int i=0;i<=max_index;i++)
		{
			sound_array[i].sound_loaded=0;
		}

		for(chlif.restart();!chlif.done();chlif.next())
		{
			Indexed_Sound_Chunk* isc=(Indexed_Sound_Chunk*)chlif();
			int index=isc->index;

			// A number the list has no place for went to the log above, and that sound stays missing. See index_is_valid.
			if (!isc->index_is_valid())
			{
				continue;
			}

			// A level file can leave a sound's name blank, and the chunk then holds no name at all. There is nothing
			// to load, so it stays a missing sound.
			if (!isc->wav_name)
			{
				continue;
			}

			// Two sounds with the same number: the later one takes the place, and the earlier one is given back. A level
			// file can do this, and none of the game's own files does.
			if (sound_array[index].sound_loaded)
			{
				LogErrorString("level file gives two sounds the same number: " + Util::IntToString(index));
				LoseSound(sound_array[index].sound_loaded);
				sound_array[index].sound_loaded = 0;
			}

			sound_array[index].s3d.inner_range = (int)ScaledSoundRangeWithin(isc->inner_range, local_scale, "a sound's range, at the level's scale");
			sound_array[index].s3d.outer_range = (int)ScaledSoundRangeWithin(isc->outer_range, local_scale, "a sound's range, at the level's scale");
			sound_array[index].s3d.velocity=ZeroVector;
			sound_array[index].s3d.position=ZeroVector;

			sound_array[index].pitch=isc->pitch;
			sound_array[index].volume=isc->max_volume;
			if (dir_chunk)
			{
				// wavname holds 200 bytes, and both parts of this path come from the level file, so they could be
				// any length (the longest in the game's own files is 44). A path too long for it is not cut short,
				// which could load the wrong sound: it goes to the log, and the game carries on with no sound
				// here, as it does when a sound is missing.
				if (_snprintf(wavname, sizeof(wavname) - 1, "%s/%s", dir_chunk->directory, isc->wav_name) < 0)
				{
					// The name comes from the level file, so the log gets a safe copy of it (level_file_name.h). (Added 2026-11-14 by Melanikus for the AvP port.)
					char safeName[64];
					LevelFileName_ForTheLog(isc->wav_name, safeName, sizeof(safeName));
					LogErrorString(std::string("sound file path too long: ") + safeName);
					continue;
				}
				wavname[sizeof(wavname) - 1] = '\0';
				sound_array[index].sound_loaded = GetSound(wavname);
			}
			else
			{
				sound_array[index].sound_loaded = GetSound(isc->wav_name);
			}
			if (sound_array[index].sound_loaded)
			{
				sound_array[index].sound_index = (SOUNDINDEX)sound_array[index].sound_loaded->sound_num;
			}
		}
	}
}


Global_Hierarchy_Store::~Global_Hierarchy_Store()
{
	#if !USE_LEVEL_MEMORY_POOL
	if (riffname)
	{
		DeallocateMem(riffname);
	}
	

	while (hierarchy_list.size())
	{
		Hierarchy_Descriptor * hd = hierarchy_list.first_entry();
		
		
		if (hd->hierarchy_name)
			DeallocateMem (hd->hierarchy_name);
		
		if (hd->hierarchy_root)
			delete_section (hd->hierarchy_root);
			
		DeallocateMem (hd);
		
		hierarchy_list.delete_first_entry();
	}
	
	while(alternate_shape_set_list.size())
	{
		Hierarchy_Alternate_Shape_Set* hass=alternate_shape_set_list.first_entry();
		HIERARCHY_SHAPE_REPLACEMENT* hsr=hass->replaced_shapes;
		
		while(hsr->replaced_section_name)
		{
			DeallocateMem (hsr->replaced_section_name);
			hsr++;
		}
		
		DeallocateMem (hass->replaced_shapes);
		DeallocateMem (hass->shape_set_name);
		DeallocateMem (hass);
		alternate_shape_set_list.delete_first_entry();
	}

	if(shape_collections)
	{
		for(int i=0;i<num_shape_collections;i++)
		{
			DeallocateMem (shape_collections[i].replacements);			
		}
		DeallocateMem (shape_collections);
	}
	#else
	while (hierarchy_list.size())
	{
		hierarchy_list.delete_first_entry();
	}
	while(alternate_shape_set_list.size())
	{
		alternate_shape_set_list.delete_first_entry();
	}
	#endif

	//get rid of any loaded sounds
	#if !NEW_DEALLOCATION_ORDER
	if(sound_array)
	{
		for(int i=0;i<num_sounds;i++)
		{
			if(sound_array[i].sound_loaded)
			{
				LoseSound(sound_array[i].sound_loaded);
			}
		}
		#if !USE_LEVEL_MEMORY_POOL
		DeallocateMem (sound_array);
		#endif
	}
	#endif
}

void ChangeWindowsSize(uint32_t width, uint32_t height);
SECTION * GetNamedHierarchyFromLibrary(const char * rif_name, const char * hier_name);

// A model file doesn't hold what the game needs from it. The game stops here, the way it does for a file that won't load at all,
// and says why.
static void Stop_On_Model(const char * file, const char * hierarchy, std::string const & why)
{
	// the names come from the file, so they can be any length: no fixed-size buffer
	std::string const message = std::string("Error loading model \"") + hierarchy + "\" from file " + file + ": " + why;

	LogErrorString(message);
	ChangeWindowsSize(1, 1);
	avp_MessageBox(message.c_str(), MB_OK + MB_SYSTEMMODAL);
	avp_exit(0x111);
}

// A part the game needs is missing from the model (the list, and the reasons, are in model_needs.cpp). An empty part means the whole
// model isn't in the file.
static void Stop_On_Bad_Model(const char * file, const char * hierarchy, const char * part)
{
	Stop_On_Model(file, hierarchy, part ? std::string("it has no part called \"") + part + "\"" : std::string("it isn't in the file"));
}

void Global_Hierarchy_Store::add_hierarchy (List <Object_ShapeNum_Pair *> & osnp_lst, Object_Hierarchy_Chunk * ohc)
{
	List <Object_Hierarchy_Chunk *> ohcl = ohc->list_h_children();

	GLOBALASSERT (ohcl.size() == 1);

	//check to see if this hierarchy has any sequences
	{
		Object_Hierarchy_Chunk* ohc=(Object_Hierarchy_Chunk*) ohcl.first_entry();
		if(!Get_Object_Animation_All_Sequence_Chunk(ohc))
		{
			List <Object_Animation_Sequence_Chunk *> seql;
			Chunk * pChunk = ohc->lookup_single_child ("OBANSEQS");
			if (pChunk)
			{
				((Object_Animation_Sequences_Chunk *)pChunk)->list_sequences(&seql);
			}
			if(!seql.size()) return;
		}
	}
	

	Hierarchy_Descriptor * hd =(Hierarchy_Descriptor*) PoolAllocateMem(sizeof(Hierarchy_Descriptor));
	
	Object_Hierarchy_Name_Chunk * ohnc = ohc->get_name();
	if (ohnc)
	{
		// The name's letters, then the 0 that ends them on a line of its own, so the copy is always ended whatever was read
		size_t const hierarchy_name_length = strlen (ohnc->hierarchy_name);
		hd->hierarchy_name = (char*)PoolAllocateMem(hierarchy_name_length + 1);
		memcpy (hd->hierarchy_name, ohnc->hierarchy_name, hierarchy_name_length);
		hd->hierarchy_name[hierarchy_name_length] = 0;
	}
	else
	{ // throw back from old system, no new hierarchies should be created with no name
		hd->hierarchy_name = (char*) PoolAllocateMem(strlen ("Template") + 1);
		strcpy (hd->hierarchy_name, "Template");
	}

	build_time_list(ohcl.first_entry());
	hd->hierarchy_root = build_hierarchy (ohcl.first_entry(),hd->hierarchy_name);
	while(time_list.size())
	{
		delete time_list.first_entry();
		time_list.delete_first_entry();
	}

	// A model whose sections can't all be built goes no further: build_hierarchy gives back 0 when a sequence has no frames, or they
	// don't fit their places. The check as the level is read (can_be_built, hierarchy_chunk.cpp) refuses such a file first, so this is
	// only a second line.
	if (!hd->hierarchy_root)
	{
		Stop_On_Model(riffname, hd->hierarchy_name,
			"a sequence has no frames, or they don't fit their places, so its parts can't all be built");
	}

	hd->hierarchy_root->flags |= section_is_master_root;

	// a model without the parts the game needs goes no further
	const char * const missing_part = Model_First_Missing_Part(hd->hierarchy_root, riffname, hd->hierarchy_name);

	if (missing_part)
	{
		Stop_On_Bad_Model(riffname, hd->hierarchy_name, missing_part);
	}

	hierarchy_list.add_entry (hd);

	Preprocess_HModel (hd->hierarchy_root ,riffname);
}

static List<int> random_marine_texturings;
static List<int> random_civilian_texturings;

void Global_Hierarchy_Store::setup_alternate_shape_sets(List <Object_ShapeNum_Pair *> & osnp_lst, File_Chunk * fc)
{
	List<Chunk*> chlist;
	fc->lookup_child("OBHALTSH",chlist);

	LIF<Chunk*> chlif(&chlist);
	for(;!chlif.done();chlif.next())
	{
		Object_Hierarchy_Alternate_Shape_Set_Chunk* ohassc=(Object_Hierarchy_Alternate_Shape_Set_Chunk*) chlif();

		Hierarchy_Alternate_Shape_Set* hass=(Hierarchy_Alternate_Shape_Set*) PoolAllocateMem(sizeof(Hierarchy_Alternate_Shape_Set));
		
		size_t const shape_set_name_size=strlen(ohassc->Shape_Set_Name)+1;
		hass->shape_set_name=(char*) PoolAllocateMem(shape_set_name_size);
		hass->index=ohassc->Shape_Set_Num;
		hass->num_replaced_shapes=ohassc->Replaced_Shape_List.size();
		memcpy(hass->shape_set_name,ohassc->Shape_Set_Name,shape_set_name_size);

		hass->flags=ohassc->flags;

		hass->replaced_shapes=(HIERARCHY_SHAPE_REPLACEMENT*) PoolAllocateMem(sizeof(HIERARCHY_SHAPE_REPLACEMENT)*(ohassc->Replaced_Shape_List.size()+1));
		
		HIERARCHY_SHAPE_REPLACEMENT* hsr=hass->replaced_shapes;
		for(LIF<Replaced_Shape_Details*> rlif(&ohassc->Replaced_Shape_List);!rlif.done();rlif.next(),hsr++)
		{
			size_t const section_name_size=strlen(rlif()->old_object_name)+1;
			hsr->replaced_section_name=(char*) PoolAllocateMem(section_name_size);
			memcpy(hsr->replaced_section_name,rlif()->old_object_name,section_name_size);

			hsr->replacement_id = 0;

			//find the shape num for the new shape
			LIF<Object_ShapeNum_Pair*> olif(&osnp_lst);
			for(;!olif.done();olif.next())
			{
				if(!strcmp(olif()->ob->object_data.o_name,rlif()->new_object_name))
				{
					hsr->replacement_shape=mainshapelist[olif()->sh_num];
					hsr->replacement_shape_index=olif()->sh_num;
					break;
				}
			}
			if(olif.done())
			{
				//alternate shape set removes this object
				hsr->replacement_shape=0;
				hsr->replacement_shape_index=0;
			}
		}
		hsr->replaced_section_name=0;
		hsr->replacement_shape=0;

		alternate_shape_set_list.add_entry(hass);
	}

	num_shape_collections=0;
	shape_collections=0;

	//now set up the shape set collections
	List_Hierarchy_Shape_Set_Collection_Chunk(fc,chlist);

	//find the highest index
	int max_index=-1;
	for(chlif.restart();!chlif.done();chlif.next())
	{
		Hierarchy_Shape_Set_Collection_Chunk* coll=(Hierarchy_Shape_Set_Collection_Chunk*)chlif();
		if(coll->number_is_valid())
		{
			max_index=max(max_index,coll->Set_Collection_Num);
		}
		else
		{
			LogErrorString("level file gives a shape set collection an impossible number: " + Util::IntToString(coll->Set_Collection_Num));
		}
	}

	if(max_index==-1) return;

	//allocate array for shape sets and initialise to zero
	num_shape_collections=max_index+1;
	shape_collections=(HIERARCHY_VARIANT_DATA*) PoolAllocateMem(sizeof(HIERARCHY_VARIANT_DATA)*num_shape_collections);
	for(int i=0;i<num_shape_collections;i++)
	{
		shape_collections[i].replacements=0;
		shape_collections[i].voice=0;
		shape_collections[i].female=0;

	}
	//find the collections that can be randomly generated
	List<int>* ran_list=0;
	if(!_stricmp(riffname,"hnpcmarine"))
	{
		if(random_marine_texturings.size()) ran_list=&random_marine_texturings;
	}
	else if(!_stricmp(riffname,"hnpc_civvie"))
	{
		if(random_civilian_texturings.size()) ran_list=&random_civilian_texturings;
	}

	if(!ran_list || ran_list->contains(1))
		random_shape_colls.add_entry(1);

	//now go through the list of shape set collections again
	Hierarchy_Alternate_Shape_Set* found_sets[20];

	// A level file chooses how many sets a collection uses, and how many shapes each set replaces. The sets have to
	// fit in found_sets, and the shapes in the size sum further down, which would come out far too small if the total
	// were huge. The game's own files use at most 3 sets, and a set replaces at most 20 shapes, so these limits leave
	// plenty of room. A set that would go over either limit is left out, and the model keeps those shapes.
	int const max_found_sets=sizeof(found_sets)/sizeof(found_sets[0]);
	int const max_shapes_to_replace=65535;

	int num_found_sets;
	int num_shapes_to_replace;
	LIF<Hierarchy_Alternate_Shape_Set*> alt_lif(&alternate_shape_set_list);
	for(chlif.restart();!chlif.done();chlif.next())
	{
		Hierarchy_Shape_Set_Collection_Chunk* coll=(Hierarchy_Shape_Set_Collection_Chunk*)chlif();

		// A number the list has no place for went to the log above, and that collection is left out. See number_is_valid.
		if(!coll->number_is_valid())
		{
			continue;
		}

		//locate the sets that this collections is using
		num_found_sets=0;
		num_shapes_to_replace=0;
		int combined_flags=0;

		for(LIF<int> ind_lif(&coll->Index_List);!ind_lif.done();ind_lif.next())
		{
			for(alt_lif.restart();!alt_lif.done();alt_lif.next())
			{
				if(ind_lif()==alt_lif()->index)
				{
					if(num_found_sets<max_found_sets && alt_lif()->num_replaced_shapes<=max_shapes_to_replace-num_shapes_to_replace)
					{
						found_sets[num_found_sets]=alt_lif();
						num_found_sets++;
						num_shapes_to_replace+=alt_lif()->num_replaced_shapes;
						combined_flags|=alt_lif()->flags;
					}
					else
					{
						// The level's name comes from the level file, so the log gets a safe copy of it (level_file_name.h). (Added 2026-11-14 by Melanikus for the AvP port.)
						char safeName[64];
						LevelFileName_ForTheLog(riffname, safeName, sizeof(safeName));
						LogErrorString(std::string("level file gives a shape set collection too many sets or shapes: ") + safeName);
					}
					break;
				}
			}
		}

		if(num_found_sets)
		{
			HIERARCHY_SHAPE_REPLACEMENT* hsr=(HIERARCHY_SHAPE_REPLACEMENT*) PoolAllocateMem(sizeof(HIERARCHY_SHAPE_REPLACEMENT)*(num_shapes_to_replace+1));
			shape_collections[coll->Set_Collection_Num].replacements=(struct hierarchy_shape_replacement*)hsr;
			
			if(combined_flags & Avp_ShapeSet_Flag_Female)
				shape_collections[coll->Set_Collection_Num].female=1;
			
			shape_collections[coll->Set_Collection_Num].voice=coll->TypeIndex;
			

			int pos=0;
			for(int i=0;i<num_found_sets;i++)
			{
				Hierarchy_Alternate_Shape_Set* hass=found_sets[i];
				for(int j=0;j<hass->num_replaced_shapes;j++)
				{
					//just take a straight copy since the shape set collections won't deallocate the names	
					hsr[pos]=hass->replaced_shapes[j];
					hsr[pos].replacement_id = coll->Set_Collection_Num;
					pos++;
				}
			}
			hsr[pos].replaced_section_name=0;
			hsr[pos].replacement_shape=0;
		}

		//see if this collection can appear randomly
		if(!ran_list || ran_list->contains(coll->Set_Collection_Num))
		{
			random_shape_colls.add_entry(coll->Set_Collection_Num);
		}
	}
}

void Global_Hierarchy_Store::delete_section(SECTION * s2d)
{
	#if !USE_LEVEL_MEMORY_POOL
	SECTION ** csp = &s2d->Children[0];
	if (csp)
	{
		while (*csp)
		{
			delete_section (*csp);
			csp ++;
		}
		DeallocateMem ((void *)s2d->Children);
		
	}

	for (int i=0; i<s2d->num_sequences; i++)
	{
		DeallocateMem (s2d->sequence_array[i].first_frame);
	}
	
	DeallocateMem ((void *)s2d->sequence_array);

	if (s2d->Section_Name)
	{
		DeallocateMem ((void *)s2d->Section_Name);
	}

	if (s2d->ShapeName)
	{
		DeallocateMem ((void *)s2d->ShapeName);
	}
	
	DeallocateMem ((void *)s2d);
	#endif
}


SECTION * Global_Hierarchy_Store::build_hierarchy (Object_Hierarchy_Chunk * ohc,char* hierarchy_name)
{
	// iterative bit
	// should be called with the root node
	// containing an object

	Object_Hierarchy_Data_Chunk * ohdc = ohc->get_data();

	GLOBALASSERT (ohdc);
	GLOBALASSERT (ohdc->ob_name);

	// make a section
	
	SECTION * currsection = (SECTION *)PoolAllocateMem (sizeof (SECTION));

	currsection->flags = 0;
	currsection->ShapeName = 0;
	currsection->Hierarchy_Name=hierarchy_name;
	currsection->Rif_Name=riffname;

	size_t const section_name_size = strlen (ohdc->ob_name) + 1;
	currsection->Section_Name = (char *)PoolAllocateMem (section_name_size);
	memcpy (currsection->Section_Name, ohdc->ob_name, section_name_size);

	if (ohdc->object)
	{
		GLOBALASSERT(ohdc->object->program_object_index!=-1);
		currsection->ShapeNum = ohdc->object->program_object_index;
		currsection->Shape = mainshapelist[ohdc->object->program_object_index];
	}
	else
	{
		currsection->ShapeNum = -1;
		currsection->Shape = 0;
	}

	Object_Animation_All_Sequence_Chunk* all_seq=Get_Object_Animation_All_Sequence_Chunk(ohc);
	if (all_seq)
	{
		currsection->num_sequences=all_seq->num_sequences;
		currsection->sequence_array = 0;
		if (all_seq->num_sequences)
		{
			currsection->sequence_array = (SEQUENCE *)PoolAllocateMem (sizeof(SEQUENCE) * all_seq->num_sequences);
			SEQUENCE * seqa_p = currsection->sequence_array;

			for (int i=0;i<all_seq->num_sequences;i++)
			{
				// the frame before the one being made, so its Next_Frame is set by NAME: KEYFRAME_DATA is packed (hmodel.h), so Next_Frame is not on a multiple of
				// 8 and the address of it is never taken (a KEYFRAME_DATA ** is read and written as if aligned: undefined behaviour). By its name the compiler makes the safe access
				KEYFRAME_DATA * previous_frame=0;
				KEYFRAME_DATA * delta_frame=0;

				Object_Animation_Sequence* seq=&all_seq->sequences[i];

				// a sequence with no frames has no last frame to set up below (kfd stays 0): a section it can't build isn't built, as the other kind of sequence below is refused
				if (seq->num_frames == 0)
				{
					return 0;
				}

				seqa_p->sequence_id = GetSequenceID (seq->sequence_number, seq->sub_sequence_number);
				seqa_p->Time = (seq->sequence_time*ONE_FIXED)/1000;

				KEYFRAME_DATA * kfd=0;

				for (unsigned int frame_no=0;frame_no<seq->num_frames;)
				{
					Object_Animation_Frame* frame=&seq->frames[frame_no];

					int flags=0;
					HIERARCHY_SOUND* sound=0;

					//see if there are any flags or sounds on this frame
					flags=frame->flags & HierarchyFrame_FlagMask;
					int sound_index=frame->get_sound_index();
					if (sound_index>0 && sound_index<num_sounds)
					{
						if (sound_array[sound_index].sound_loaded)
						{
							sound=&sound_array[sound_index];
						}
					}

					if (flags || sound)
					{
						//need to use extended keyframe
						KEYFRAME_DATA_EXTENDED* kfd_extended=(KEYFRAME_DATA_EXTENDED*) PoolAllocateMem(sizeof(KEYFRAME_DATA_EXTENDED));
						kfd=(KEYFRAME_DATA*) kfd_extended;

						kfd->frame_has_extended_data=1;
						kfd_extended->sound=sound;
						kfd_extended->flags=flags;
					}
					else
					{
						//use standard keyframe
						kfd =(KEYFRAME_DATA*) PoolAllocateMem(sizeof(KEYFRAME_DATA));
						kfd->frame_has_extended_data=0;
					}

					kfd->last_frame=0; //if this is in fact the last frame , then this will be changed later

					//set up previous frames next pointer (by name: see previous_frame above)
					if (previous_frame)
					{
						previous_frame->Next_Frame=kfd;
					}
					else
					{
						seqa_p->first_frame=kfd;
					}
					previous_frame=kfd;

					if(frame->flags & HierarchyFrameFlag_DeltaFrame)
					{
						GLOBALASSERT(delta_frame==0); //should only be one frame with this flag
						delta_frame=kfd;
					}

					VECTORCH offset;
					
					offset.vx = ScaledWithin(frame->transform.x, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					offset.vy = ScaledWithin(frame->transform.y, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					offset.vz = ScaledWithin(frame->transform.z, local_scale, kScaledPlaceMost, "a place, at the level's scale");

					SetKeyFrameOffset(kfd,&offset);
					
					QUAT q;

					q.quatx = (int) -(frame->orientation.x*ONE_FIXED);
					q.quaty = (int) -(frame->orientation.y*ONE_FIXED);
					q.quatz = (int) -(frame->orientation.z*ONE_FIXED);
					q.quatw = (int) (frame->orientation.w*ONE_FIXED);

					CopyIntQuatToShort(&q,&kfd->QOrient);

					int this_frame_no = frame->at_frame_no;

					frame_no++;

					if (frame_no<seq->num_frames)
					{
						//calculate sequence length , making sure it doesn't overflow an unsigned short
						kfd->Sequence_Length =(unsigned short) min(seq->frames[frame_no].at_frame_no - this_frame_no,65535);
					}
					else
					{
						kfd->Sequence_Length =(unsigned short) min(65536 - this_frame_no,65535);
					}

					// These numbers come from the file. If all of a sequence's frames had no length, the search for the current
					// frame in hmodel.cpp would never finish, so each gets the shortest length there is. None of the 304,817
					// frames in the game's own files has no length, so they stay as they are.
					if (kfd->Sequence_Length == 0)
					{
						kfd->Sequence_Length = 1;
					}
				}
				//sort out some settings for the last frame
				kfd->last_frame=1;
				if(kfd->Sequence_Length<=6)
				{
					//this sequence doesn't loop
					kfd->Next_Frame=kfd;
				}
				else
				{
					//this sequence loops
					kfd->Next_Frame=seqa_p->first_frame;
				}

				seqa_p->last_frame = kfd;

				if(delta_frame)
				{
					//this sequence is a delta sequence , so convert all frames to deltas relative
					//to delta_frame

					QUAT inverse_delta; 

					CopyShortQuatToInt(&delta_frame->QOrient,&inverse_delta);

					VECTORCH inverse_offset;
					GetKeyFrameOffset(delta_frame,&inverse_offset);

					inverse_delta.quatx = -inverse_delta.quatx;
					inverse_delta.quaty = -inverse_delta.quaty;
					inverse_delta.quatz = -inverse_delta.quatz;

					inverse_offset.vx = -inverse_offset.vx;
					inverse_offset.vy = -inverse_offset.vy;
					inverse_offset.vz = -inverse_offset.vz;

					kfd = seqa_p->first_frame;

					while (1)
					{
						// do deltas
						QUAT q;

						CopyShortQuatToInt(&kfd->QOrient,&q);

						MulQuat (&q, &inverse_delta, &q);
						CopyIntQuatToShort(&q,&kfd->QOrient);

						VECTORCH offset;
						GetKeyFrameOffset(kfd,&offset);

						offset.vx += inverse_offset.vx;
						offset.vy += inverse_offset.vy;
						offset.vz += inverse_offset.vz;

						SetKeyFrameOffset(kfd,&offset);

						if(kfd->last_frame) break;

						kfd = kfd->Next_Frame;
					}
				}
				seqa_p ++;
			}
		}
	}
	else
	{
		List <Object_Animation_Sequence_Chunk *> seql;

		Chunk * pChunk = ohc->lookup_single_child ("OBANSEQS");

		if (pChunk)
		{
			((Object_Animation_Sequences_Chunk *)pChunk)->list_sequences(&seql);
		}

		currsection->num_sequences = seql.size();
		currsection->sequence_array = 0;

		// fill in sequences
		if (seql.size())
		{
			currsection->sequence_array = (SEQUENCE *)PoolAllocateMem (sizeof(SEQUENCE) * seql.size());
			SEQUENCE * seqa_p = currsection->sequence_array;

			for (LIF<Object_Animation_Sequence_Chunk *> seqi(&seql); !seqi.done(); seqi.next())
			{
				Object_Animation_Sequence_Header_Chunk * oashc = seqi()->get_header();
				GLOBALASSERT (oashc);

				seqa_p->sequence_id = GetSequenceID (oashc->sequence_number, oashc->sub_sequence_number);
				seqa_p->Time = get_time_from_sequence_id(seqa_p->sequence_id);

				// The frames in their places: frame_array[n] is the frame whose place is n. A level with a place outside the list or taken
				// twice, or a sequence with no frames, was refused as it was read (can_be_built, hierarchy_chunk.cpp). This asks again, with
				// the same check, rather than rely on that: a section it can't build isn't built, as a section inside it that can't be isn't.
				std::vector <Object_Animation_Sequence_Frame_Chunk *> frame_array;

				if (!seqi()->get_frames_by_place(&frame_array) || frame_array.empty())
				{
					return 0;
				}

				int num_frames = (int)frame_array.size();
				// the frame before the one being made, so its Next_Frame is set by NAME: KEYFRAME_DATA is packed (hmodel.h), so Next_Frame is not on a multiple of
				// 8 and the address of it is never taken (a KEYFRAME_DATA ** is read and written as if aligned: undefined behaviour). By its name the compiler makes the safe access
				KEYFRAME_DATA * previous_frame=0;
				KEYFRAME_DATA * delta_frame=0;

				KEYFRAME_DATA * kfd=0;

				for (int frame_no=0;frame_no<num_frames;)
				{
					Object_Animation_Sequence_Frame_Chunk* frame=frame_array[frame_no];

					int flags=0;
					HIERARCHY_SOUND* sound=0;

					//see if there are any flags or sounds on this frame
					flags=frame->flags & HierarchyFrame_FlagMask;
					int sound_index=frame->get_sound_index();
					if (sound_index>0 && sound_index<num_sounds)
					{
						if(sound_array[sound_index].sound_loaded)
						{
							sound=&sound_array[sound_index];
						}
					}

					if (flags || sound)
					{
						//need to use extended keyframe
						KEYFRAME_DATA_EXTENDED* kfd_extended=(KEYFRAME_DATA_EXTENDED*) PoolAllocateMem(sizeof(KEYFRAME_DATA_EXTENDED));
						kfd=(KEYFRAME_DATA*) kfd_extended;

						kfd->frame_has_extended_data=1;
						kfd_extended->sound=sound;
						kfd_extended->flags=flags;
					}
					else
					{
						//use standard keyframe
						kfd =(KEYFRAME_DATA*) PoolAllocateMem(sizeof(KEYFRAME_DATA));

						kfd->frame_has_extended_data=0;
					}
					kfd->last_frame=0; //if this is in fact the last frame , then this will be changed later

					//set up previous frames next pointer (by name: see previous_frame above)
					if (previous_frame)
					{
						previous_frame->Next_Frame=kfd;
					}
					else
					{
						seqa_p->first_frame=kfd;
					}
					previous_frame=kfd;

					if (frame->flags & HierarchyFrameFlag_DeltaFrame)
					{
						GLOBALASSERT(delta_frame==0); //should only be one frame with this flag
						delta_frame=kfd;
					}

					VECTORCH offset;

					offset.vx = ScaledWithin(frame->transform.x, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					offset.vy = ScaledWithin(frame->transform.y, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					offset.vz = ScaledWithin(frame->transform.z, local_scale, kScaledPlaceMost, "a place, at the level's scale");

					SetKeyFrameOffset(kfd,&offset);

					QUAT q;

					q.quatx = (int) -(frame->orientation.x*ONE_FIXED);
					q.quaty = (int) -(frame->orientation.y*ONE_FIXED);
					q.quatz = (int) -(frame->orientation.z*ONE_FIXED);
					q.quatw = (int) (frame->orientation.w*ONE_FIXED);

					CopyIntQuatToShort(&q,&kfd->QOrient);

					int this_frame_no = frame->at_frame_no;

					frame_no++;

					if (frame_no<num_frames)
					{
						//calculate sequence length , making sure it doesn't overflow an unsigned short
						kfd->Sequence_Length =(unsigned short) min(frame_array[frame_no]->at_frame_no - this_frame_no,65535);
					}
					else
					{
						kfd->Sequence_Length =(unsigned short) min(65536 - this_frame_no , 65535);
					}

					// These numbers come from the file. If all of a sequence's frames had no length, the search for the current
					// frame in hmodel.cpp would never finish, so each gets the shortest length there is. None of the 304,817
					// frames in the game's own files has no length, so they stay as they are.
					if (kfd->Sequence_Length == 0)
					{
						kfd->Sequence_Length = 1;
					}
				}
				//sort out some settings for the last frame
				kfd->last_frame=1;
				if(kfd->Sequence_Length<=6)
				{
					//this sequence doesn't loop
					kfd->Next_Frame=kfd;
				}
				else
				{
					//this sequence loops
					kfd->Next_Frame=seqa_p->first_frame;
				}
				seqa_p->last_frame = kfd;

				if (delta_frame)
				{
					//this sequence is a delta sequence , so convert all frames to deltas relative
					//to the frame delta_frame

					QUAT inverse_delta; 
					CopyShortQuatToInt(&delta_frame->QOrient,&inverse_delta);

					VECTORCH inverse_offset;
					GetKeyFrameOffset(delta_frame,&inverse_offset);

					inverse_delta.quatx = -inverse_delta.quatx;
					inverse_delta.quaty = -inverse_delta.quaty;
					inverse_delta.quatz = -inverse_delta.quatz;

					inverse_offset.vx = -inverse_offset.vx;
					inverse_offset.vy = -inverse_offset.vy;
					inverse_offset.vz = -inverse_offset.vz;

					kfd = seqa_p->first_frame;

					while (1)
					{
						// do deltas
						QUAT q;

						CopyShortQuatToInt(&kfd->QOrient,&q);

						MulQuat (&q, &inverse_delta, &q);
						CopyIntQuatToShort(&q,&kfd->QOrient);

						VECTORCH offset;
						GetKeyFrameOffset(kfd,&offset);

						offset.vx += inverse_offset.vx;
						offset.vy += inverse_offset.vy;
						offset.vz += inverse_offset.vz;

						SetKeyFrameOffset(kfd,&offset);

						if (kfd->last_frame) break;

						kfd = kfd->Next_Frame;
					}
				}
				seqa_p ++;
			}
		}
	}

	// Every section of a model is asked for a sequence whenever one starts (Init_Sequence_Recursion), so a section with none cannot be played: the model is refused here as one whose
	// sequence has no frames is (build_hierarchy gives back 0, and the caller stops on the model, in words). The root with none was never taken (it is left out above); this is the rest.
	if (currsection->num_sequences <= 0 || currsection->sequence_array == 0)
	{
		return 0;
	}

	currsection->Children = 0;

	List <Object_Hierarchy_Chunk *> h_children = ohc->list_h_children();

	if (h_children.size())
	{
		currsection->Children = (SECTION **)PoolAllocateMem (sizeof (SECTION *) * (h_children.size()+1));
		
		int i = 0;
		
		for (LIF<Object_Hierarchy_Chunk *> hci(&h_children); !hci.done(); hci.next())
		{
			if ((currsection->Children[i++] = build_hierarchy (hci(),hierarchy_name)) == 0)
				return 0;
		}
		currsection->Children[i] = 0;
	}

	return currsection;
}

void Global_Hierarchy_Store::build_time_list(Object_Hierarchy_Chunk* ohc)
{
	List <Object_Animation_Sequence_Chunk *> seql;
	Chunk * pChunk = ohc->lookup_single_child ("OBANSEQS");
	if (pChunk)
	{
		((Object_Animation_Sequences_Chunk *)pChunk)->list_sequences(&seql);
	}

	for (LIF<Object_Animation_Sequence_Chunk *> seqi(&seql); !seqi.done(); seqi.next())
	{
		Object_Animation_Sequence_Header_Chunk * oashc = seqi()->get_header();
		GLOBALASSERT (oashc);
		
		int id=GetSequenceID (oashc->sequence_number, oashc->sub_sequence_number);
		// the file's milliseconds as the game's parts of a second, held to what an int holds (level_numbers.h says why)
		int time = LevelNumbers_SequenceTime(seqi()->get_sequence_time(), ONE_FIXED);
		if(time)
		{
			Hierarchy_ID_Time_Pair* id_time = new Hierarchy_ID_Time_Pair;
			id_time->id=id;
			id_time->time=time;
			time_list.add_entry(id_time);
		}
	}
}

int Global_Hierarchy_Store::get_time_from_sequence_id(int id)
{
	for(LIF<Hierarchy_ID_Time_Pair*> tlif(&time_list);!tlif.done();tlif.next())
	{
		if(tlif()->id==id)
		{
			return tlif()->time;
		}
	}
	return 0;
}


// Gives a shape its baked colours, the lighting worked out when the level was made. The game looks up a colour for each
// point of the shape, so the list has a place for every point, even if the level file has fewer colours than that. The
// list starts empty, so a point with no colour reads as unlit, not as whatever was in that memory before.
static BOOL set_up_baked_colours(SHAPEHEADER * shape, Shape_Vertex_Intensities_Chunk * svic)
{
	size_t const list_bytes = svic->colour_places_for_shape(shape->numpoints) * sizeof(EXTRAITEMDATA);

	shape->sh_extraitemdata = (EXTRAITEMDATA *)PoolAllocateMem(list_bytes);
	if (!shape->sh_extraitemdata)
	{
		memoryInitialisationFailure = 1;
		return FALSE;
	}

	memset(shape->sh_extraitemdata, 0, list_bytes);

	// How many colours the level really gave. The list can be longer, with the rest unlit, and a shape short of colours
	// stays off the fixed buffer, because StaticLevel_Shape compares this with how many points it has.
	shape->sh_numextraitems = svic->num_vertices;

	for (int vn = 0; vn < svic->num_vertices; vn++)
	{
		//convert coloured light to a brightness value
		int ir = svic->intensity_array[vn]>>16;
		int ig = svic->intensity_array[vn]>>8 &0xff;
		int ib = svic->intensity_array[vn] &0xff;
		int mag = (int)sqrt((ir*ir+ig*ig+ib*ib)/3.0);

		shape->sh_extraitemdata[vn].EID_VertexI = svic->intensity_array[vn] + (mag<<24);
	}

	shape->shapeflags |= ShapeFlag_PreLit;

	return TRUE;
}

static BOOL copy_rif_data_as_hierarchy (RIFFHANDLE h, int flags,int progress_start,int progress_interval)
{
 //////////////////////////
 // Sort out local scale //
 //////////////////////////
	set_local_scale(h,flags);

	Set_Progress_Bar_Position(progress_start);

	//SelectGenTexDirectory(ITI_TEXTURE);

	/*find this rif's sound directory*/
	Rif_Sound_Directory = 0;
	Sound_Directory_Chunk* dir_chunk = (Sound_Directory_Chunk*)h->envd->lookup_single_child("SOUNDDIR");
	if (dir_chunk)
	{
		Rif_Sound_Directory = dir_chunk->directory;
	}

	load_rif_bitmaps(h,flags);

	List <Object_ShapeNum_Pair *> osnp_list;
	List <Object_ShapeNum_Pair *> low_osnp_list;
	List <Object_Chunk *> obl;
	h->fc->list_objects(&obl);

	int NumObjectsToLoad = obl.size(); //for progress_bar
	int NumObjectsLoaded = 0;

	for (LIF<Object_Chunk *> oli(&obl); !oli.done(); oli.next())
	{
		if ((NumObjectsLoaded &0xf)==0)
		{
			//update bar every 16 objects
			Set_Progress_Bar_Position((int)(progress_start+progress_interval*((.5*NumObjectsLoaded)/NumObjectsToLoad)));
		}
		NumObjectsLoaded++;

		Shape_Chunk * tmpshp = oli()->get_assoc_shape();
		//ChunkShape cs = tmpshp->shape_data;

		CTM_ReturnType rt_temp = copy_to_mainshapelist(h,tmpshp,flags);
		Object_ShapeNum_Pair * osnp = new Object_ShapeNum_Pair;

		osnp->sh_num = rt_temp.main_list_pos;
		osnp->ob = oli();
		const char* ob_name=osnp->ob->object_data.o_name;

		if (ob_name[0]=='L' && ob_name[1] && ob_name[2]=='#')
		{
			low_osnp_list.add_entry(osnp);
		}
		else
		{
			osnp_list.add_entry (osnp);
		}

		osnp->ob->program_object_index=osnp->sh_num;

		//add the prelighting data to the shape

		Shape_Vertex_Intensities_Chunk * svic = 0;

		List<Chunk *> cl;
		osnp->ob->lookup_child ("SHPVTINT",cl);

		for (LIF<Chunk *> svici(&cl); !svici.done(); svici.next())
		{
			Shape_Vertex_Intensities_Chunk * temp_svic = (Shape_Vertex_Intensities_Chunk *) svici();
			if (!strncmp(temp_svic->light_set_name, ::light_set_name, 8))
			{
				svic = temp_svic;
				break;
			}
		}

		if (svic && !set_up_baked_colours(mainshapelist[osnp->sh_num], svic))
		{
			return FALSE;
		}
	}
	/*-----------------------------**
	** Load shapes with no objects **
	**-----------------------------*/

	//don't want these to be scaled with the level
	double temp_scale=local_scale;
	local_scale=GlobalScale;

	List<Chunk *> shps;
	h->fc->lookup_child ("REBSHAPE",shps);

	for (LIF<Chunk *> shplst(&shps) ; !shplst.done() ; shplst.next())
	{
		Shape_Chunk * tmpshp = (Shape_Chunk *)shplst();

		if (!tmpshp->list_assoc_objs().size())
		{
		//	ChunkShape cs = tmpshp->shape_data;
			copy_to_mainshapelist(h,tmpshp,flags);
		}
	}

	local_scale=temp_scale;

/*
	if(!(flags & CCF_DONT_INITIALISE_TEXTURES))
	{
		//currently on the occasions this flag is used , the textures are shared with the level rif.
		//therefore only clear the fast files if the flag is not set.
		ffclose_almost_all();
	}
*/
	/*-----------------------------**
	** set up hierarchy related stuff **
	**-----------------------------*/

	Set_Progress_Bar_Position((int)(progress_start+progress_interval*.5));
	//get the distances at which the various detail levels should be used
	int const* distance_array=0;
	Hierarchy_Degradation_Distance_Chunk* hddc=(Hierarchy_Degradation_Distance_Chunk*)h->fc->lookup_single_child("HIDEGDIS");
	if (hddc)
	{
		// The loop below reads a distance for each detail level, 0 to 9, so the file's list is used only when it holds exactly ten
		// (distances_for_ten_levels, hierarchy_chunk.cpp). Any other list gives 0 here, and the game's own distances are used, as for a
		// model with no list. Only an assert stood here, and an assert does nothing in a release build. (Changed 2026-12-01 by
		// Melanikus for the AvP port.)
		distance_array=hddc->distances_for_ten_levels();

		if (!distance_array)
		{
			LogErrorString("model file's list of detail-level distances (HIDEGDIS) holds " + Util::IntToString(hddc->num_detail_levels) +
				", not 10: the game's own distances are used");
		}
	}

	//sort out the arrays of low detail shapes
	SHAPEHEADER* low_detail_array[10];
	for (LIF<Object_ShapeNum_Pair *> osnp_lif(&osnp_list);!osnp_lif.done();osnp_lif.next())
	{
		if (!low_osnp_list.size()) break;

		for (int i=0;i<10;i++)
		{
			low_detail_array[i]=0;
		}
		int num_detail_level=0;

		Object_ShapeNum_Pair* osnp=osnp_lif();
		//find all the low detail shapes for this shape;
		for(LIF<Object_ShapeNum_Pair *> low_osnp_lif(&low_osnp_list);!low_osnp_lif.done();)
		{
			Object_ShapeNum_Pair* low_osnp=low_osnp_lif();
			if (!strcmp(&low_osnp->ob->object_data.o_name[3],osnp->ob->object_data.o_name))
			{
				low_osnp_lif.delete_current();
				int detail=low_osnp->ob->object_data.o_name[1]-'0';
				if (detail>=1 && detail <=9)
				{
					low_detail_array[detail]=mainshapelist[low_osnp->sh_num];
					num_detail_level++;
				}
				delete low_osnp;
			}
			else
			{
				low_osnp_lif.next();
			}
		}

		if (num_detail_level)//we have some lower detail shapes
		{
			SHAPEHEADER* main_shape=mainshapelist[osnp->sh_num];
			low_detail_array[0]=main_shape; //detail level 0 is the original shape
			num_detail_level++;

			main_shape->shape_degradation_array=(ADAPTIVE_DEGRADATION_DESC*)PoolAllocateMem(sizeof(ADAPTIVE_DEGRADATION_DESC)*num_detail_level);
			
			ADAPTIVE_DEGRADATION_DESC* deg_ptr=main_shape->shape_degradation_array;
			for (int i=9;i>=0;i--) //shapes are entered in ascending order of detail.
			{
				if (low_detail_array[i])
				{
					if(distance_array)
						deg_ptr->distance=distance_array[i];
					else
						deg_ptr->distance=i*10000;
					deg_ptr->shape=low_detail_array[i];

					if (i!=9)
					{
						deg_ptr->shapeCanBeUsedCloseUp = 1;
					}
					else
					{
						deg_ptr->shapeCanBeUsedCloseUp = 0;
					}
					deg_ptr++;
				}
			}
		}
	}
	//at this point low_osnp_list ought to be empty , but delete the rest anyway
	while (low_osnp_list.size())
	{
		delete low_osnp_list.first_entry();
		low_osnp_list.delete_first_entry();
	}

	List <Chunk *> cl;
	h->fc->lookup_child ("OBJCHIER",cl);

	GLOBALASSERT (cl.size());

	Global_Hierarchy_Store * ghs = new Global_Hierarchy_Store (h);

	int NumHierToLoad=cl.size();
	int NumHierLoaded=0;
	
	for (LIF<Chunk *> cli (&cl); !cli.done(); cli.next())
	{
		Set_Progress_Bar_Position((int)(progress_start+progress_interval*(.7+(.2*NumHierLoaded)/NumHierToLoad)));
		NumHierLoaded++;
		
		Object_Hierarchy_Chunk * ohc = (Object_Hierarchy_Chunk *)cli();
		
		ghs->add_hierarchy (osnp_list, ohc);
	}

	ghs->setup_alternate_shape_sets(osnp_list,h->fc);

	while (osnp_list.size())
	{
		delete osnp_list.first_entry();
		osnp_list.delete_first_entry();
	}

	Global_Hierarchy_Library.add_entry(ghs);

	// a model can also be left out of its file altogether. A file that isn't loaded at all is another matter: each level
	// only loads the files it uses, so a model that can't be found is normal then.
	for (int row = 0; row < model_needs_count; row++)
	{
		const MODEL_NEEDS * needs = &model_needs[row];

		if (!_stricmp(needs->file, ghs->riffname) && !GetNamedHierarchyFromLibrary(needs->file, needs->hierarchy))
		{
			Stop_On_Bad_Model(needs->file, needs->hierarchy, NULL);
		}
	}

	Set_Progress_Bar_Position((int)(progress_start+progress_interval*.9));

	//reset the sound directory
	Rif_Sound_Directory=0;

	return 1;
}

///////////////////////////////////////////////////////////////////////////////
// Library management functions

SECTION * GetNamedHierarchyFromLibrary(const char * rif_name, const char * hier_name);

SECTION * GetHierarchyFromLibrary(const char * rif_name)
{
	return (GetNamedHierarchyFromLibrary(rif_name, "Template"));
}

SECTION * GetNamedHierarchyFromLibrary(const char * rif_name, const char * hier_name)
{
	for (LIF<Global_Hierarchy_Store *> ghli(&Global_Hierarchy_Library); !ghli.done(); ghli.next())
	{
		if (!_stricmp (ghli()->riffname, rif_name))
		{
			for (LIF<Hierarchy_Descriptor *> hdi (&ghli()->hierarchy_list); !hdi.done(); hdi.next())
			{
				if (!strcmp (hdi()->hierarchy_name, hier_name))
				{
					return(hdi()->hierarchy_root);
				}
			}
		}
	}
	return(0);
}

HIERARCHY_SHAPE_REPLACEMENT* GetHierarchyAlternateShapeSetFromLibrary(const char* rif_name,const char* shape_set_name)
{
	for (LIF<Global_Hierarchy_Store *> ghli(&Global_Hierarchy_Library); !ghli.done(); ghli.next())
	{
		if (!_stricmp (ghli()->riffname, rif_name))
		{
			for(LIF<Hierarchy_Alternate_Shape_Set*> hlif(&ghli()->alternate_shape_set_list);!hlif.done();hlif.next())
			{
				if(!_stricmp(hlif()->shape_set_name,shape_set_name))
				{
					return hlif()->replaced_shapes;
				}
			}
			return 0;
		}
	}
	return(0);
}

HIERARCHY_VARIANT_DATA* GetHierarchyAlternateShapeSetCollectionFromLibrary(const char* rif_name,int collection_index)
{
	for (LIF<Global_Hierarchy_Store *> ghli(&Global_Hierarchy_Library); !ghli.done(); ghli.next())
	{
		if (!_stricmp (ghli()->riffname, rif_name))
		{
			//found the appropriate hierarchy library
			Global_Hierarchy_Store * hier=ghli();

			if(hier->num_shape_collections==0) return 0;

			if(collection_index<=0)
			{
				if(hier->random_shape_colls.size()==0) return 0;

				//pick a collection at random.
				int random=FastRandom() % hier->random_shape_colls.size();
				collection_index=hier->random_shape_colls[random];
			}

			collection_index%=hier->num_shape_collections;
			GLOBALASSERT(hier->shape_collections);
			return &hier->shape_collections[collection_index];
		}
	}
	return(0);
}

// Which of its model's sets this one is, to tell another machine. -1 if it isn't one of that model's.
int GetHierarchyAlternateShapeSetCollectionNumber(const char* rif_name, HIERARCHY_VARIANT_DATA const* variant)
{
	for (LIF<Global_Hierarchy_Store *> ghli(&Global_Hierarchy_Library); !ghli.done(); ghli.next())
	{
		if (!_stricmp (ghli()->riffname, rif_name))
		{
			Global_Hierarchy_Store * hier=ghli();

			if (variant >= hier->shape_collections && variant < hier->shape_collections + hier->num_shape_collections)
			{
				return (int)(variant - hier->shape_collections);
			}
		}
	}
	return(-1);
}

// The set with this number, for a number another machine sent. It never picks at random, unlike the one above, and any number comes out as a set the model really has.
HIERARCHY_VARIANT_DATA* GetHierarchyAlternateShapeSetCollectionNumbered(const char* rif_name, int number)
{
	for (LIF<Global_Hierarchy_Store *> ghli(&Global_Hierarchy_Library); !ghli.done(); ghli.next())
	{
		if (!_stricmp (ghli()->riffname, rif_name))
		{
			Global_Hierarchy_Store * hier=ghli();

			if(hier->num_shape_collections<=0 || number<0) return 0;

			return &hier->shape_collections[number % hier->num_shape_collections];
		}
	}
	return(0);
}

HIERARCHY_SHAPE_REPLACEMENT* GetHierarchyAlternateShapeFromId(const char* rif_name,int replacement_id,char* section_name)
{
	int collection_index = replacement_id;
	if(collection_index == 0 ) return NULL;

	for (LIF<Global_Hierarchy_Store *> ghli(&Global_Hierarchy_Library); !ghli.done(); ghli.next())
	{
		if (!_stricmp (ghli()->riffname, rif_name))
		{
			//found the appropriate hierarchy library
			Global_Hierarchy_Store * hier=ghli();

			if(collection_index<0 || collection_index>=hier->num_shape_collections) return NULL;

			HIERARCHY_VARIANT_DATA* variant = &hier->shape_collections[collection_index];
			HIERARCHY_SHAPE_REPLACEMENT* replacement =(HIERARCHY_SHAPE_REPLACEMENT*) variant->replacements;
			HIERARCHY_SHAPE_REPLACEMENT* returnval = NULL;

			/*
			Search through the list of replacements for the desired shape.
			We need to find the last replacement for a given shape. (One shape may be replaced twice)
			*/

			while(replacement->replaced_section_name)
			{
				if(!strcmp(replacement->replaced_section_name,section_name))
				{
					//found a replacement for this shape
					returnval = replacement;
				}
				replacement++;
			}
			
			return returnval;
		}
	}
	return(0);
}


void EmptyHierarchyLibrary ()
{
	while (Global_Hierarchy_Library.size())
	{
		delete Global_Hierarchy_Library.first_entry();
		Global_Hierarchy_Library.delete_first_entry();
	}
}

void DeleteHierarchyLibraryEntry(RIFFHANDLE h)
{
	for (LIF<Global_Hierarchy_Store *> ghli(&Global_Hierarchy_Library); !ghli.done(); ghli.next())
	{
		if(ghli()->rif_hand==h)
		{
			delete ghli();
			ghli.delete_current();
			break;
		}
	}
}

///////////////////////////////////////////////////////////////////////////////

struct Adjacent_AIModule_EP
{
	VECTORCH entry_point;
	int aimodule_index;
	unsigned int alien_only :1;
};

// copies all shapes and objects etc
// the objects a level's links put once with no parent (AvP #430; read below, beside TakeParent)
namespace
{
	void ReadNoParentChildren(RIFFHANDLE level);
}

BOOL copy_rif_data (RIFFHANDLE h, int flags, int progress_start, int progress_interval)
{
#if 0
	/*close all fastfiles so we don't end up with too many open at once*/
	if(!(flags & CCF_DONT_INITIALISE_TEXTURES))
	{
		//currently on the occasions this flag is used , the textures are shared with the level rif.
		//therefore only clear the fast files if the flag is not set.
		ffclose_almost_all();
	}
#endif
	if (INVALID_RIFFHANDLE == h || !h->fc) return(FALSE);

	// What the copy makes the game say goes in the game's log only up to the cap, until the copy ends (level_log.h FileLogCapHeld): a
	// file can repeat what makes a line as often as it likes, and the copy goes on after InitNPCs lets a level's file go, below
	FileLogCapHeld const capped(std::string("copying ") + (h->fc->filename ? h->fc->filename : "a file"));

	if (flags & CCF_LOAD_AS_HIERARCHY_IF_EXISTS)
	{
		if (h->fc->count_children("OBJCHIER"))
			return(copy_rif_data_as_hierarchy (h,flags,progress_start,progress_interval));
	}

 //////////////////////////
 // Sort out local scale //
 //////////////////////////

	set_local_scale(h,flags);

	// THE OBJECTS PUT ONCE WITH NO PARENT (added 2026-12-09 for the AvP port, AvP #430): known before this file's objects are made, so
	// object_setup.cpp makes one of the Predator's weapons from a data tape only when a link names it. Read from the level's own file; any other
	// file (a HUD, an NPC's model) has none
	if (flags & CCF_ENVIRONMENT)
	{
		ReadNoParentChildren(h);
	}
	else
	{
		AvPxParent_SetNoParentChildren({});
	}

	/*find this rif's sound directory*/
	Rif_Sound_Directory=0;
	Sound_Directory_Chunk* dir_chunk=(Sound_Directory_Chunk*)h->envd->lookup_single_child("SOUNDDIR");
	if(dir_chunk)
	{
		Rif_Sound_Directory=dir_chunk->directory;
	}

/*---------------**
** Load Textures **
**---------------*/
	
	if (flags & CCF_ENVIRONMENT)
	{
		load_rif_bitmaps(h,flags);

		// Load in the palette, tlt, and set up lookup table for coloured polys

		PaletteMapTable = 0;
		
		if (h->envd)
		{
			set_quantization_event (h,flags);

//			copy_rif_palette (h,flags);

			copy_rif_tlt (h,flags);

			get_rif_palette_remap_table (h,flags);
		}

		/*find the default sound settings */
		float env_reverb=-1;
		int env_sound_type=0;
		Environment_Acoustics_Chunk* env_ac=(Environment_Acoustics_Chunk*)h->envd->lookup_single_child("ENVACOUS");
		if(env_ac)
		{
			if(env_ac->reverb<=1) env_reverb=env_ac->reverb;
			env_sound_type=env_ac->env_index;
		}

	/*-------------------------------------**
	** Load in shapes to the mainshapelist **
	**-------------------------------------*/

	/*-----------------------------------**
	** Set up arrays of modules          **
	**                                   **
	** There should be two arrays,       **
	** one array of modules and a        **
	** pointer to an array of modules    **
	**-----------------------------------*/

		//count the modules
		int num_modules=0;
		{
			List<Object_Chunk*> object_list;
			h->fc->list_objects(&object_list);
			for(LIF<Object_Chunk*> oblif(&object_list);!oblif.done();oblif.next())
			{
				if(!(oblif()->get_header()->flags & OBJECT_FLAG_PLACED_OBJECT))
				{
					num_modules++;
				}
			}
		}
		// One module per object at the moment

		MainScene.sm_module = (MODULE *) PoolAllocateMem (sizeof(MODULE) * (num_modules + 3));
		if (!MainScene.sm_module)
		{
			memoryInitialisationFailure = 1;
			return FALSE;
		}

		MainScene.sm_marray = (MODULE **) PoolAllocateMem (sizeof(MODULE*) * (num_modules + 3)); // bjd - x64
		if (!MainScene.sm_marray)
		{
			memoryInitialisationFailure = 1;
			return FALSE;
		}

		// putting an infinite module at the beginning - followed by a term
		// by cheating

		MODULE * sm_module_start = MainScene.sm_module;
		MODULE ** sm_marray_start = MainScene.sm_marray;

		MainScene.sm_module += 2;
		MainScene.sm_marray += 1;

		int i;
		for (i=0; i<num_modules; i++)
		{
			MainScene.sm_module[i] = Empty_Module;
			MainScene.sm_marray[i] = &MainScene.sm_module[i];

			MainScene.sm_module[i].m_sound_reverb=env_reverb;
			MainScene.sm_module[i].m_sound_env_index=env_sound_type;
		}

		MainScene.sm_module[i] = Term_Module;

		AIModuleArraySize=0;

		// we'll set the rest up later !!!

	/*-------------------------------------**
	** Load in shapes to the mainshapelist **
	**-------------------------------------*/
		o_chunk_array = new Object_Chunk * [num_modules];
		aimodule_indeces = new int[num_modules];

		int mod_pos = 0;

		List<Shape_Chunk*> shape_list;
		List<Object_Chunk*> object_list;
		h->fc->list_shapes(&shape_list);

		int NumShapesToLoad=shape_list.size(); //for progress_bar
		int NumShapesLoaded=0;

		for(LIF<Shape_Chunk*> shplif(&shape_list);!shplif.done();shplif.next())
		{
			if((NumShapesLoaded & 0xf)==0)
			{
				//update bar every 16 objects
				Set_Progress_Bar_Position((int)(progress_start+progress_interval*((.6*NumShapesLoaded)/NumShapesToLoad)));
			}

			NumShapesLoaded++;

			object_list=shplif()->list_assoc_objs();
			if(object_list.size())
			{
				if(shplif()->get_header()->flags & SHAPE_FLAG_EXTERNALFILE)	
				{
					//only create one copy of the shape for imported objects	
					#if SupportMorphing && LOAD_MORPH_SHAPES
//					db_logf3(("Copying shape to shape list"));
					CTM_ReturnType rt_temp = copy_to_mainshapelist(h,shplif(),flags,0);
					int start_shape_no = rt_temp.start_list_pos;
					int list_pos = rt_temp.main_list_pos;
//					db_logf3(("Shape copied to %d",list_pos));
					#else
					int list_pos = copy_to_mainshapelist(h,shplif(),flags,&ob->object_data);
					int start_shape_no = list_pos;
					#endif

					// An imported shape, such as a crate or a console, gets its list of polygon facts too. Several objects can share the
					// shape, at different angles, and that's fine: the list is in the shape's own numbers, and each object turns it.
					if ((flags & CCF_ENVIRONMENT) && !rt_temp.mc)
					{
						SurfaceNormals_PrepareShape(mainshapelist[list_pos]);
					}

					int AnimationShape=-1;
					if (shplif()->lookup_single_child("TEXTANIM"))
					{
						AnimationShape=list_pos;
					}

					for(LIF<Object_Chunk*> oblif(&object_list);!oblif.done();oblif.next())
					{
						Object_Chunk* ob=oblif();	
						if (ob->get_header()->flags & OBJECT_FLAG_PLACED_OBJECT)
						{
							deal_with_placed_object(ob, start_shape_no, AnimationShape);
						}
						else 
						{
							GLOBALASSERT(0=="Shouldn't be any modules using imported shapes");
						}
					}
				}
				else
				{
					//create one shape per object
					for(LIF<Object_Chunk*> oblif(&object_list);!oblif.done();oblif.next())
					{
						Object_Chunk* ob=oblif();
						#if SupportMorphing && LOAD_MORPH_SHAPES
//						db_logf3(("Copying shape for object %s",ob->object_data.o_name));
						CTM_ReturnType rt_temp = copy_to_mainshapelist(h,shplif(),flags,&ob->object_data);
						int start_shape_no = rt_temp.start_list_pos;
						int list_pos = rt_temp.main_list_pos;
//						db_logf3(("Shape copied to %d",list_pos));
						MORPHCTRL * mc = rt_temp.mc;
						#else
						int list_pos = copy_to_mainshapelist(h,shplif(),flags,&ob->object_data);
						int start_shape_no = list_pos;
						#endif

						// A level's own shape gets its list of polygon facts here, now that it's finished. Models never come through here. A door
						// that morphs doesn't get one, because its polygons are swapped for another shape's as it's made.
						if ((flags & CCF_ENVIRONMENT) && !mc)
						{
							SurfaceNormals_PrepareShape(mainshapelist[list_pos]);
						}

						//see if object has prelighting data
						Shape_Vertex_Intensities_Chunk * svic = 0;

						List<Chunk *> cl;
						ob->lookup_child ("SHPVTINT",cl);

						for (LIF<Chunk *> svici(&cl); !svici.done(); svici.next())
						{
							Shape_Vertex_Intensities_Chunk * temp_svic = (Shape_Vertex_Intensities_Chunk *) svici();
							if (!strncmp(temp_svic->light_set_name, ::light_set_name, 8))
							{
								svic = temp_svic;
								break;
							}
						}

						//if this object has prelighting , set up extra item data
						if (svic && !set_up_baked_colours(mainshapelist[list_pos], svic))
						{
							return FALSE;
						}

						int AnimationShape=-1;
						if (shplif()->lookup_single_child("TEXTANIM"))
						{
							AnimationShape=list_pos;
						}

						if (ob->get_header()->flags & OBJECT_FLAG_PLACED_OBJECT)
						{
							deal_with_placed_object(ob, start_shape_no, AnimationShape);
						}
						else
						{
							copy_to_module (ob, mod_pos, start_shape_no);
							
							int shape2 = -1;
							if (mc)
							{
								if(mc->ObMorphHeader)
								{
									if(mc->ObMorphHeader->mph_frames)
									{
										shape2 = mc->ObMorphHeader->mph_frames[0].mf_shape2;
										DeallocateMem (mc->ObMorphHeader->mph_frames);
									}
									DeallocateMem(mc->ObMorphHeader);
								}
								DeallocateMem (mc);
								mc = 0;
							}
							deal_with_module_object (ob, start_shape_no, AnimationShape, shape2, &MainScene.sm_module[mod_pos]);
							
							Object_Module_Data_Chunk* omdc=(Object_Module_Data_Chunk*)ob->lookup_single_child("MODULEDT");
							if(omdc)
							{
								if(!omdc->lookup_single_child("AIMODSLA"))
									AIModuleArraySize++;
							}
							else
								AIModuleArraySize++;
							o_chunk_array[mod_pos] = ob; //for finding object_chunk from module
							ob->program_object_index=mod_pos; //for finding module from object_chunk
							aimodule_indeces[mod_pos]=-1;
							mod_pos ++;
						}
					}
				}
			}
			else
			{
				//shape has no objects , load it , but don't scale it
				double temp_scale=local_scale;
				local_scale=GlobalScale;
				
				copy_to_mainshapelist(h,shplif(),flags);
				
				local_scale=temp_scale;
			}
		}
		GLOBALASSERT(num_modules==mod_pos);

	/*--------------**
	** Module Stuff **
	**--------------*/

		if (flags & CCF_ENVIRONMENT)
		{
			Set_Progress_Bar_Position((int)(progress_start+progress_interval*.6));
		}
		MainScene.sm_module[mod_pos] = Term_Module;
		MainScene.sm_marray[mod_pos] = 0;

		AIModuleArraySize++;
		AIModuleArray=(AIMODULE*)PoolAllocateMem(sizeof(AIMODULE)*AIModuleArraySize);

		AIModuleArray[0].m_link_ptrs=0;
		AIModuleArray[0].m_module_ptrs=0;
		AIModuleArray[0].m_waypoints=0;
		AIModuleArray[0].m_index=0;

		List<Adjacent_AIModule_EP*>* entry_points=new List<Adjacent_AIModule_EP*>[AIModuleArraySize];

		int ai_mod_pos=1;

		//setup aimodules and the aimodule conversion array
		for(i=0;i<mod_pos;i++)
		{
			Object_Module_Data_Chunk * omdc =(Object_Module_Data_Chunk*) o_chunk_array[i]->lookup_single_child("MODULEDT");
			AI_Module_Master_Chunk* ammc=0;
			if(omdc)
			{
				if(omdc->lookup_single_child("AIMODSLA"))continue;
				ammc=(AI_Module_Master_Chunk*)omdc->lookup_single_child("AIMODMAS");
			}

			AIMODULE* aim=&AIModuleArray[ai_mod_pos];
			aim->m_index=ai_mod_pos;
			aim->m_world=ScaledVectorWithin(o_chunk_array[i]->object_data.location, local_scale, kScaledPlaceMost, "a place, at the level's scale");

			aim->m_link_ptrs=0;
			if(ammc)
			{
				aim->m_module_ptrs=(MODULE**)PoolAllocateMem(sizeof(MODULE*)*(2+ammc->ModuleList.size()));
				aim->m_module_ptrs[0]=&MainScene.sm_module[i];
				MainScene.sm_module[i].m_aimodule=aim;
				aimodule_indeces[i]=ai_mod_pos;

				int pos=1;
				for(LIF<Object_Chunk*> modlif(&ammc->ModuleList);!modlif.done();modlif.next())
				{
					for(int obj=0;obj<mod_pos;obj++)
					{
						if(o_chunk_array[obj]==modlif())
						{
							aim->m_module_ptrs[pos++]=&MainScene.sm_module[obj];
							MainScene.sm_module[obj].m_aimodule=aim;
							aimodule_indeces[obj]=ai_mod_pos;
							break;
						}
					}
				}
				aim->m_module_ptrs[pos++]=0;
			}
			else
			{
				aim->m_module_ptrs=(MODULE**)PoolAllocateMem(2*sizeof(MODULE*));

				aim->m_module_ptrs[0]=&MainScene.sm_module[i];
				MainScene.sm_module[i].m_aimodule=aim;
				aimodule_indeces[i]=ai_mod_pos;

				aim->m_module_ptrs[1]=0;
			}

			ai_mod_pos++;
		}

		FALLP_EntryPoints = (FARENTRYPOINTSHEADER *)AllocateMem(AIModuleArraySize*sizeof(FARENTRYPOINTSHEADER));
		if(!FALLP_EntryPoints)
		{
			memoryInitialisationFailure = 1;
			return FALSE;
		}

		for(i=0;i<AIModuleArraySize;i++)
		{
			FALLP_EntryPoints[i].entryPointsList=0;
			FALLP_EntryPoints[i].numEntryPoints=0;
		}

		if (flags & CCF_ENVIRONMENT)
		{
			Set_Progress_Bar_Position((int)(progress_start+progress_interval*.7));
		}

		// Each AI module's list of the modules next to it is made in this, one list after another (ai_module_neighbours.h)
		AIModuleNeighbours neighbours(AIModuleArraySize);

		for (i=0; i<mod_pos; i++)
		{
			Object_Module_Data_Chunk * omdc = 0;
			Adjacent_Module_Entry_Points_Chunk * amc = 0;
			VModule_Array_Chunk * vmac = 0;
			Module_Flag_Chunk * mfc=0;
			Module_Waypoint_Chunk* mwc=0;

			//fill in module position and extents
			{
				MODULE* mod=&MainScene.sm_module[i];
				Object_Chunk* oc=o_chunk_array[i];
				Shape_Chunk* sc=oc->get_assoc_shape();
				
				mod->m_world=ScaledVectorWithin(oc->object_data.location, local_scale, kScaledPlaceMost, "a place, at the level's scale");
				
				//extents calculated in this way so that if there are no gaps in the extents when stored as doubles ,
				//there shouldn't be any gaps after they have been converted to ints.
				VECTORCH world_min=ScaledVectorWithin((oc->object_data.location+sc->shape_data.min), local_scale, kScaledSpanMost, "a box's corner, at the level's scale");
				VECTORCH world_max=ScaledVectorWithin((oc->object_data.location+sc->shape_data.max), local_scale, kScaledSpanMost, "a box's corner, at the level's scale");

				mod->m_maxx=world_max.vx - mod->m_world.vx;
				mod->m_maxy=world_max.vy - mod->m_world.vy;
				mod->m_maxz=world_max.vz - mod->m_world.vz;

				mod->m_minx=world_min.vx - mod->m_world.vx;
				mod->m_miny=world_min.vy - mod->m_world.vy;
				mod->m_minz=world_min.vz - mod->m_world.vz;

				// The shadow pass asks about this ball many times a frame, so it's worked out once, here. These numbers come from the level
				// file, so they're made floats first: adding whole numbers that big can overflow.
				float const smallest[3] =
				{
					(float)mod->m_world.vx + (float)mod->m_minx, (float)mod->m_world.vy + (float)mod->m_miny, (float)mod->m_world.vz + (float)mod->m_minz
				};
				float const largest[3] =
				{
					(float)mod->m_world.vx + (float)mod->m_maxx, (float)mod->m_world.vy + (float)mod->m_maxy, (float)mod->m_world.vz + (float)mod->m_maxz
				};

				ShadowReach_BallRoundBox(smallest, largest, mod->m_ball);
			}

			Chunk * pChunk = o_chunk_array[i]->lookup_single_child ("MODULEDT");
			if (pChunk)
			{
				omdc = (Object_Module_Data_Chunk *) pChunk;
			}

			if (omdc)
			{
				pChunk = omdc->lookup_single_child("VMDARRAY");

				if (pChunk)
				{
					vmac = (VModule_Array_Chunk *) pChunk;
				}

				amc=(Adjacent_Module_Entry_Points_Chunk*) omdc->lookup_single_child("ADJMDLEP");

				if(omdc->lookup_single_child("ADJMDLST"))
				{
					GLOBALASSERT(0=="Please load this file into module adjacency so that entry points can be calculated.");
				}

				pChunk = omdc->lookup_single_child("MODFLAGS");
				if(pChunk)
				{
					mfc = (Module_Flag_Chunk*)pChunk;
				}

				pChunk = omdc->lookup_single_child("WAYPOINT");
				if(pChunk)
				{
					mwc = (Module_Waypoint_Chunk*)pChunk;
				}

				/*see if this module has its own sound settings*/
				Module_Acoustics_Chunk* mod_ac=(Module_Acoustics_Chunk*)omdc->lookup_single_child("MODACOUS");
				if(mod_ac)
				{
					if(mod_ac->env_index>=0)
					{
						MainScene.sm_module[i].m_sound_env_index=mod_ac->env_index;
					}
					if(mod_ac->reverb>=0)
					{
						if(mod_ac->reverb>1)
							MainScene.sm_module[i].m_sound_reverb=-1;//reverb depends on distance (I think)
						else
							MainScene.sm_module[i].m_sound_reverb=mod_ac->reverb;
					}
				}
			}

			//Deal with module linking
			if (vmac)
			{
				if(KeepMainRifFile)
				{
					//use standard memory allocation , since this may need to be deallocated when updating module linking
					MainScene.sm_module[i].m_vmptr = (VMODULE *)AllocateMem(sizeof(VMODULE) * (vmac->num_array_items+1));
				}
				else
				{
					MainScene.sm_module[i].m_vmptr = (VMODULE *)PoolAllocateMem(sizeof(VMODULE) * (vmac->num_array_items+1));
				}
				if (!MainScene.sm_module[i].m_vmptr)
				{
					memoryInitialisationFailure = 1;
					return FALSE;
				}

				int vmac_no = 0;
				int vmod_no = 0;
				while (vmac_no < vmac->num_array_items)
				{
					Object_Chunk* linked_module=h->fc->get_object_by_index(vmac->vmod_array[vmac_no].object_index);
					
					if (linked_module && linked_module->program_object_index!=-1)
					{
						
						MainScene.sm_module[i].m_vmptr[vmod_no].vmod_type = vmtype_vmodule;
						*((int *)MainScene.sm_module[i].m_vmptr[vmod_no].vmod_name) = vmac_no;
						if (vmac->vmod_array[vmac_no].branch_no)
						{
							MainScene.sm_module[i].m_vmptr[vmod_no].vmod_instr = vmodi_bra_vc;

							#if (StandardStrategyAndCollisions || IntermediateSSACM)
							MainScene.sm_module[j].m_mapptr->MapStrategy = StrategyI_DoorPROX;
							#endif //(StandardStrategyAndCollisions || IntermediateSSACM)
						}
						else
						{
							MainScene.sm_module[i].m_vmptr[vmod_no].vmod_instr = vmodi_null;
						}

						MainScene.sm_module[i].m_vmptr[vmod_no].vmod_data.vmodidata = vmac->vmod_array[vmac_no].branch_no;

						MainScene.sm_module[i].m_vmptr[vmod_no].vmod_mref.mref_ptr = &MainScene.sm_module[linked_module->program_object_index];
						MainScene.sm_module[i].m_vmptr[vmod_no].vmod_dir.vx = 0;
						MainScene.sm_module[i].m_vmptr[vmod_no].vmod_dir.vy = 0;
						MainScene.sm_module[i].m_vmptr[vmod_no].vmod_dir.vz = 0;

						MainScene.sm_module[i].m_vmptr[vmod_no].vmod_angle = 0;
						MainScene.sm_module[i].m_vmptr[vmod_no].vmod_flags = vmac->vmod_array[vmac_no].flags;
						vmod_no ++;
					}
					vmac_no ++;
				}
				MainScene.sm_module[i].m_vmptr[vmod_no].vmod_type = vmtype_term;
				*((int *)MainScene.sm_module[i].m_vmptr[vmod_no].vmod_name) = vmac_no;
			}
			else
			{
				// With -keeprif, a Debug build's Link with AVP may give this module links, and frees this list to do it (module_link_game.cpp),
				// so the list must be the game's own memory then, as a list of links from the level's file is, above. Freeing pool memory
				// breaks the heap. A Release build has no Link with AVP, so its list stays in the pool, which frees it with the level.
#if debug
				if(KeepMainRifFile)
				{
					MainScene.sm_module[i].m_vmptr = (VMODULE *)AllocateMem(sizeof(VMODULE) * (2));
				}
				else
#endif
				{
					MainScene.sm_module[i].m_vmptr = (VMODULE *)PoolAllocateMem(sizeof(VMODULE) * (2));
				}
				if (!MainScene.sm_module[i].m_vmptr)
				{
					memoryInitialisationFailure = 1;
					return FALSE;
				}

				MainScene.sm_module[i].m_vmptr[0].vmod_type = vmtype_vmodule;
				*((int *)MainScene.sm_module[i].m_vmptr[0].vmod_name) = 0;
				MainScene.sm_module[i].m_vmptr[0].vmod_instr = vmodi_null;
				MainScene.sm_module[i].m_vmptr[0].vmod_data.vmodidata = 0;

				MainScene.sm_module[i].m_vmptr[0].vmod_mref.mref_ptr = &MainScene.sm_module[i];
				MainScene.sm_module[i].m_vmptr[0].vmod_dir.vx = 0;
				MainScene.sm_module[i].m_vmptr[0].vmod_dir.vy = 0;
				MainScene.sm_module[i].m_vmptr[0].vmod_dir.vz = 0;

				MainScene.sm_module[i].m_vmptr[0].vmod_angle = 0;
				MainScene.sm_module[i].m_vmptr[0].vmod_flags = 0;

				MainScene.sm_module[i].m_vmptr[1].vmod_type = vmtype_term;
				*((int *)MainScene.sm_module[i].m_vmptr[1].vmod_name) = 1;
			}
			MainScene.sm_module[i].m_link_ptrs=0;

			if(mfc)
			{
				MainScene.sm_module[i].m_flags|=mfc->Flags;
			}

			AI_Module_Master_Chunk* ammc=0;
			if(omdc)
			{
				if(omdc->lookup_single_child("AIMODSLA"))continue;
				ammc=(AI_Module_Master_Chunk*)omdc->lookup_single_child("AIMODMAS");
			}

			int this_ai_module_index=aimodule_indeces[i];
			if(!IsARealAIModule(this_ai_module_index))continue;
			AIMODULE* aim=&AIModuleArray[this_ai_module_index];

			//build list of adjacent ai_modules
			neighbours.StartTheNextList();

			if (amc)
			{
				
				for (LIF<Adjacent_Module> ami(&amc->adjacent_modules_list); !ami.done(); ami.next())
				{
					Object_Chunk* adjacent_module=h->fc->get_object_by_index(ami().object_index);
					
					if (adjacent_module && adjacent_module->program_object_index!=-1)
					{
						int adj_ai_module=aimodule_indeces[adjacent_module->program_object_index];
						if(IsARealAIModule(adj_ai_module) && adj_ai_module!=this_ai_module_index)
						{
							//make sure not already in list
							if(!neighbours.Has(adj_ai_module))
							{
								if(ami().flags & AdjacentModuleFlag_InsideAdjacentModule)
								{
									continue;
								}
								if(ami().flags & AdjacentModuleFlag_AdjacentModuleInsideMe)
								{
									continue;
								}
								Adjacent_AIModule_EP* ad_aim=new Adjacent_AIModule_EP;
								ad_aim->entry_point=ScaledVectorWithin(ami().entry_point, local_scale, kScaledPlaceMost, "a place, at the level's scale");
								ad_aim->aimodule_index=this_ai_module_index;
								ad_aim->alien_only=(ami().flags & AdjacentModuleFlag_Vertical)!=0;

								entry_points[adj_ai_module].add_entry(ad_aim);
								neighbours.Add(adj_ai_module);
							}
						}
					}
				}
			}

			if(ammc)
			{
				for(LIF<Object_Chunk*> oblif(&ammc->ModuleList);!oblif.done();oblif.next())
				{
					Object_Module_Data_Chunk* omdc2=(Object_Module_Data_Chunk*)oblif()->lookup_single_child("MODULEDT");
					if(!omdc2)continue;
					amc=(Adjacent_Module_Entry_Points_Chunk*)omdc2->lookup_single_child("ADJMDLEP");
					if(amc)
					{
						for (LIF<Adjacent_Module> ami(&amc->adjacent_modules_list); !ami.done(); ami.next())
						{
							Object_Chunk* adjacent_module=h->fc->get_object_by_index(ami().object_index);
							
							if (adjacent_module && adjacent_module->program_object_index!=-1)
							{
								int adj_ai_module=aimodule_indeces[adjacent_module->program_object_index];
								if(IsARealAIModule(adj_ai_module) && adj_ai_module!=this_ai_module_index)
								{
									//make sure not already in list
									if(!neighbours.Has(adj_ai_module))
									{
										if(ami().flags & AdjacentModuleFlag_InsideAdjacentModule)
										{
											continue;	
										}
										if(ami().flags & AdjacentModuleFlag_AdjacentModuleInsideMe)
										{
											continue;	
										
										}
										
										Adjacent_AIModule_EP* ad_aim=new Adjacent_AIModule_EP;
										ad_aim->entry_point=ScaledVectorWithin((ami().entry_point), local_scale, kScaledPlaceMost, "a place, at the level's scale");
										ad_aim->aimodule_index=this_ai_module_index;
										ad_aim->alien_only=(ami().flags & AdjacentModuleFlag_Vertical)!=0;

										entry_points[adj_ai_module].add_entry(ad_aim);
										neighbours.Add(adj_ai_module);
									}
								}
							}
						}
					}
				}
			}

			//setup adjacent modules, in the order they joined the list
			std::vector<int> const & adjacent_aimodules = neighbours.InOrder();
			size_t adj_pos=0;
			aim->m_link_ptrs=(AIMODULE**)PoolAllocateMem(sizeof(AIMODULE*)*(1+adjacent_aimodules.size()));
			for(; adj_pos<adjacent_aimodules.size(); adj_pos++)
			{
				aim->m_link_ptrs[adj_pos]=&AIModuleArray[adjacent_aimodules[adj_pos]];
			}
			aim->m_link_ptrs[adj_pos]=0;

			//Deal with waypoints
			if(mwc && mwc->NumAlienWaypoints)
			{
				WAYPOINT_HEADER* wh=(WAYPOINT_HEADER*)PoolAllocateMem(sizeof(WAYPOINT_HEADER));
				aim->m_waypoints=wh;
				MainScene.sm_module[i].m_waypoints=wh;//temporary
				
				wh->num_waypoints=mwc->NumAlienWaypoints;

				wh->first_waypoint=(WAYPOINT_VOLUME*)PoolAllocateMem(sizeof(WAYPOINT_VOLUME)*wh->num_waypoints);
				for(int j=0;j<wh->num_waypoints;j++)
				{
					WAYPOINT_VOLUME* wv=&wh->first_waypoint[j];
					ChunkWaypoint* cw=&mwc->AlienWaypoints[j];

					VECTORCH ObCentre=ScaledVectorWithin(o_chunk_array[i]->object_data.location, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					wv->centre=ScaledVectorWithin(cw->centre, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					wv->min_extents=ScaledVectorWithin(cw->min, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					SubVector(&wv->centre,&wv->min_extents);
					wv->max_extents=ScaledVectorWithin(cw->max, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					SubVector(&wv->centre,&wv->max_extents);
					wv->max_extents.vx--;
					wv->max_extents.vy--;
					wv->max_extents.vz--;
					SubVector(&ObCentre,&wv->centre);
					wv->flags=cw->flags;
					wv->num_links=cw->NumWPLinks;
					if(wv->num_links)
						wv->first_link=(WAYPOINT_LINK*)PoolAllocateMem(sizeof(WAYPOINT_LINK)*wv->num_links);
					else
						wv->first_link=0;
					for(int k=0;k<wv->num_links;k++)
					{
						wv->first_link[k].link_flags=cw->WayLinks[k].flags;
						wv->first_link[k].link_target_index=cw->WayLinks[k].index;
					}
					wv->workspace=0;
					wv->weighting=5;
				}
			}
			else
			{
				aim->m_waypoints=0;
			}
		}

		if (flags & CCF_ENVIRONMENT)
		{
			Set_Progress_Bar_Position((int)(progress_start+progress_interval*.8));
		}
		//setup entry points
		for(i=0;i<AIModuleArraySize;i++)
		{
			int num_ep=entry_points[i].size();
			if(num_ep)
			{
				FALLP_EntryPoints[i].entryPointsList=(FARENTRYPOINT*)AllocateMem(sizeof(FARENTRYPOINT)*num_ep);
				FALLP_EntryPoints[i].numEntryPoints=num_ep;

				int adj_pos=0;
				while(entry_points[i].size())
				{
					Adjacent_AIModule_EP* ad_aim=entry_points[i].first_entry();

					FALLP_EntryPoints[i].entryPointsList[adj_pos].position=ad_aim->entry_point;
					SubVector(&AIModuleArray[i].m_world,&FALLP_EntryPoints[i].entryPointsList[adj_pos].position);
					FALLP_EntryPoints[i].entryPointsList[adj_pos].donorIndex=ad_aim->aimodule_index;
					FALLP_EntryPoints[i].entryPointsList[adj_pos].alien_only=ad_aim->alien_only;

					adj_pos++;
					entry_points[i].delete_first_entry();
					delete ad_aim;
				}
			}
		}
		delete[] entry_points;

		// putting an infinite module at the beginning - followed by a term
		// and setting the arrays back to point at them !!

		MainScene.sm_module = sm_module_start;
		MainScene.sm_marray = sm_marray_start;

		MainScene.sm_module[0] = Empty_Module;
		MainScene.sm_module[0].m_flags |= m_flag_infinite;
		MainScene.sm_module[0].m_vptr.mref_ptr = &MainScene.sm_module[2];
		*((int *)MainScene.sm_module[0].m_name) = 1;
		MainScene.sm_module[0].m_vmptr = (VMODULE *)PoolAllocateMem(sizeof(VMODULE) * (mod_pos+1));
		if (!MainScene.sm_module[0].m_vmptr)
		{
			memoryInitialisationFailure = 1;
			return FALSE;
		}

		for (i=0; i<mod_pos; i++)
		{
			MainScene.sm_module[0].m_vmptr[i].vmod_type = vmtype_vmodule;
			*((int *)MainScene.sm_module[0].m_vmptr[i].vmod_name) = i + 1000;
			MainScene.sm_module[0].m_vmptr[i].vmod_instr = vmodi_null;
			MainScene.sm_module[0].m_vmptr[i].vmod_data.vmodidata = 0;
			MainScene.sm_module[0].m_vmptr[i].vmod_mref.mref_ptr = &MainScene.sm_module[i+2];
			MainScene.sm_module[0].m_vmptr[i].vmod_dir.vx = 0;
			MainScene.sm_module[0].m_vmptr[i].vmod_dir.vy = 0;
			MainScene.sm_module[0].m_vmptr[i].vmod_dir.vz = 0;
			MainScene.sm_module[0].m_vmptr[i].vmod_angle = 0;
			MainScene.sm_module[0].m_vmptr[i].vmod_flags = 0;

		  //	MainScene.sm_module[i]->m_flags|=m_flag_gotptrs;
		}

		MainScene.sm_module[0].m_vmptr[i].vmod_type = vmtype_term;
		*((int *)MainScene.sm_module[0].m_vmptr[i].vmod_name) = i + 1000;

		MainScene.sm_marray[0] = &MainScene.sm_module[0];

		MainScene.sm_module[1] = Term_Module;
		*((int *)MainScene.sm_module[1].m_name) = 2;

		setup_start_position(h);

		//setup ai paths
		setup_paths(h);

		setup_placed_hierarchies(h->envd);

		//alien power cables
		setup_cables(h->envd);

		//particle generators
		setup_particle_generators(h->envd);

		// External lifts / airlocks
		DealWithExternalObjectStategies (h->envd);

		setup_sounds (h->envd);

		setup_preplaced_decals(h->fc,h->envd);

	//	create_strategies_from_list(); //now called later

		//set sky colour , and other envionmental properties
		set_environment_properties(h->envd);

		Set_Progress_Bar_Position((int)(progress_start+progress_interval*.9));
	}
	else
	{
		//not the environment rif , so just load shapes without objects	
		//don't want these to be scaled with the level
		double temp_scale=local_scale;
		local_scale=GlobalScale;

		List<Chunk *> shps;
		h->fc->lookup_child ("REBSHAPE",shps);

		for (LIF<Chunk *> shplst(&shps) ; !shplst.done() ; shplst.next())
		{
			Shape_Chunk * tmpshp = (Shape_Chunk *)shplst();

			if ( ! tmpshp->list_assoc_objs().size() )
			{
				copy_to_mainshapelist(h, tmpshp, flags);
			}
		}
		local_scale=temp_scale;
	}

/*--------------**
** Load sprites **
**--------------*/
#if 0
	//SelectGenTexDirectory(ITI_SPRITE);
	Chunk * pChunk = h->fc->lookup_single_child ("RSPRITES");
	if (pChunk)
	{
		List<Chunk *> sprs;
		((Chunk_With_Children *)pChunk)->lookup_child("SPRIHEAD",sprs);
		for (LIF<Chunk *> sprlst(&sprs) ; !sprlst.done() ; sprlst.next())
		{
			Sprite_Header_Chunk* shc=(Sprite_Header_Chunk*)sprlst();

			RIF_Name_Chunk * rnc = 0;

			pChunk = shc->lookup_single_child("RIFFNAME");
			if (pChunk)
			{
				rnc = (RIF_Name_Chunk *) pChunk;
			}
			else
			{
				GLOBALASSERT(0=="RIF name not found in sprite");
			}
			
			copy_sprite_to_mainshapelist(h,shc,flags);
		}
	}
#endif

	//setup shape fragments;
	{
		List<Chunk*> chlist;
		h->envd->lookup_child("FRAGTYPE",chlist);
		for(LIF<Chunk*> chlif(&chlist);!chlif.done();chlif.next())
		{
			SetupFragmentType((Fragment_Type_Chunk*)chlif());
		}
	}

	if (flags & CCF_ENVIRONMENT)
	{
		SetUpRunTimeLights();
		// setup_generators ,and load hierarchies
		//take copy of scale since it is changed by InitNPCs
		setup_generators (h->envd);

		delete[] o_chunk_array;
		delete[] aimodule_indeces;

		//find the marine/civvie types that can be randomly generated
		List<Chunk*> rlist;
		h->envd->lookup_child("RANTEXID",rlist);
		for(LIF<Chunk*> rlif(&rlist);!rlif.done();rlif.next())
		{
			Random_Texture_ID_Chunk* ran_chunk=(Random_Texture_ID_Chunk*)rlif();

			// A set of random textures with no name names neither kind of NPC, so it's passed over. (Added 2026-11-14 by Melanikus for the AvP port.)
			if(!ran_chunk->name) continue;

			if(!_stricmp(ran_chunk->name,"hnpcmarine"))
			{
				random_marine_texturings=ran_chunk->random_types;
			}
			else if(!_stricmp(ran_chunk->name,"hnpc_civvie"))
			{
				random_civilian_texturings=ran_chunk->random_types;
			}
		}
		
		// AvPx's own data in the level (AVPXDATA: water surfaces): its modules and pictures are made, and InitNPCs is about to let the
		// level's file go (avpx_data.h)
		AvPxData_ReadLevel(h);

		double env_scale=local_scale;
		InitNPCs(h);
		local_scale=env_scale;
	
		while (random_marine_texturings.size())random_marine_texturings.delete_first_entry();
		while (random_civilian_texturings.size())random_civilian_texturings.delete_first_entry();
	}

	//reset sound diretory pointer
	Rif_Sound_Directory=0;

	return TRUE;
}

// The level editor's Prefer .BMP over .RIM (R_SetEditorPreferBmp, renderer.h): never set in the game. Added 2026-11-18 by Melanikus (Frost) for the AvP port.
static bool editorPreferBmp = false;

void R_SetEditorPreferBmp(bool on)
{
	editorPreferBmp = on;
}

// hook to load a bitmap - so you can load them from test directories, etc. should return tex index
texID_t load_rif_bitmap(char const * fname, BMPN_Flags flags)
{
	// The name comes from the level file, which can come from anyone. A refused one goes on as a texture that isn't there, which the game already copes with.
	char const *const whyRefused = LevelFileName_WhyRefused(fname);

	if (whyRefused)
	{
		char safeName[64];

		LevelFileName_ForTheLog(fname, safeName, sizeof(safeName));
		LogErrorString(std::string("level file names a texture the game won't open: ") + whyRefused + ": " + safeName);
	}

	std::string fileName = whyRefused ? "" : fname;

	Util::ChangeSlashes(fileName);

	texID_t textureID = MISSING_TEXTURE;

	// The level editor's Prefer .BMP over .RIM (inteng's FUN_0046df30): the name with its ending after the last '.' made ".bmp" is tried first, and the .RIM is
	// taken when there's no such picture or bmp_picture.h refuses it. Only a name the check above took is ever changed, and only its ending.
	if (!whyRefused && editorPreferBmp)
	{
		std::string::size_type const dot = fileName.rfind('.');

		if (dot != std::string::npos)
		{
			textureID = Tex_CreateFromBMP("graphics/" + fileName.substr(0, dot) + ".bmp");
		}
	}

	if (textureID == MISSING_TEXTURE)
	{
		textureID = whyRefused ? MISSING_TEXTURE : Tex_CreateFromRIM("graphics/" + fileName);
	}
/*
		CL_LoadImageOnce
		(
			fname,
			(LIO_D3DTEXTURE)
			|(flags & ChunkBMPFlag_IFF ? LIO_RELATIVEPATH : LIO_RIFFPATH)
			|(flags & ChunkBMPFlag_UsesTransparency ? LIO_TRANSPARENT : LIO_NONTRANSP)
			|(flags & (cl_pszGameMode ?
				ChunkBMPFlag_RequireGameMipMaps
				: ChunkBMPFlag_RequireToolsMipMaps)
				? LIO_LOADMIPMAPS : LIO_NOMIPMAPS)
			|LIO_RESTORABLE
		);
*/
	ingameTextureList.push_back(textureID);

	// A picture of the shape its painting shows, for the lights to use. A level loaded with a lighting that draws no maps reads no map, so a stranger's file stays unread, and the first run of the
	// game is the old game. Switching to a lighting with maps mid-level draws flat until the next level. -dev reads them anyway, because a developer comparing lightings on one spot wants
	// them all there on the first press. It's a choice made on the command line, and a player without it is unaffected.
	extern int DevMode;
	extern int LightingNow;

	if (DevMode || Lighting_UsesMaps(LightingNow))
	{
		textureRelief.Build(textureID);
	}

	return textureID;
}

void release_rif_bitmaps()
{
	textureRelief.ReleaseAll();
	planetPictures.ReleaseAll();

	for (size_t i = 0; i < ingameTextureList.size(); i++)
	{
		Tex_Release(ingameTextureList[i]);
	}

	Tex_Release(HUDImageNumber);
	Tex_Release(SpecialFXImageNumber);
	Tex_Release(SmokyImageNumber);
	Tex_Release(ChromeImageNumber);
	Tex_Release(CloudyImageNumber);
	Tex_Release(SkyCloudsImageNumber);
	SkyCloudsImageNumber = MISSING_TEXTURE;
	Tex_Release(BurningImageNumber);
	Tex_Release(HUDFontsImageNumber);
	Tex_Release(PredatorVisionChangeImageNumber);
	Tex_Release(PredatorNumbersImageNumber);
	Tex_Release(StaticImageNumber);
	Tex_Release(AlienTongueImageNumber);
	Tex_Release(AAFontImageNumber);
	Tex_Release(WaterShaftImageNumber);
	AvPxWater_ReleasePictures();   // AvPx's stock water pictures, if the level's AVPXDATA asked for any (avpx_data.h)

	ingameTextureList.clear();
}

////////////////////////////////////////////////////////////////////////
// Functions which do not operate on RIFFHANDLEs and may become obsolete
////////////////////////////////////////////////////////////////////////

// these functions work on the current rif; they only remain for historical reasons
// copies all shapes and objects etc
BOOL copy_chunks_from_environment(int flags)
{
	return copy_rif_data(current_rif_handle,flags,0,0);
}

/////////////////////////////////////////////
// Functions for handling the main shape list
/////////////////////////////////////////////

static SHAPEHEADER null_shape; // static to ensure it is initialized to 0s

#define FREE_SHAPE (&null_shape)

int start_of_loaded_shapes;
static int msl_term_pos;
static int first_free_pos = GLS_NOTINLIST;

// reserves the next available position in the main shape list and returns it
int GetMSLPos(void)
{
	if (GLS_NOTINLIST == first_free_pos)
		first_free_pos = msl_term_pos = start_of_loaded_shapes = load_precompiled_shapes();

	int pos = first_free_pos;
	for (; pos < msl_term_pos && FREE_SHAPE != mainshapelist[pos]; ++pos)
		;

	first_free_pos = pos+1;
	if (pos >= msl_term_pos)
	{
		msl_term_pos = first_free_pos;
		if(msl_term_pos>=maxshapes)
		{
			//alocate another 50 slots on the mainshapelist
			mainshapelist=(SHAPEHEADER**)ReallocMem(mainshapelist,sizeof(SHAPEHEADER*)*(maxshapes+50));
			for(int i=maxshapes;i<maxshapes+50;i++)
			{
				mainshapelist[i]=0;
			}
			maxshapes+=50;

		}
		mainshapelist[msl_term_pos]=0;
	}

	return pos;
}

// frees a position in the main shape list
void FreeMSLPos(int pos)
{
	mainshapelist[pos] = FREE_SHAPE;

	if (first_free_pos > pos) first_free_pos = pos;

	if (pos+1 == msl_term_pos)
	{
		while (msl_term_pos > 0 && FREE_SHAPE == mainshapelist[msl_term_pos-1])
		{
			mainshapelist[--msl_term_pos] = 0;
		}
	}
}

////////////////////////////////////////////////
// Functions retrieving data about loaded shapes
////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////////
// Initializing, deallocating of shapes, mainly hooks for project specific fns
//////////////////////////////////////////////////////////////////////////////

// hook to perhaps scale the uv coordinates - should return new value
int ProcessUVCoord(RIFFHANDLE,UVCOORDTYPE uvct,int uv_value,int /*image_num*/)
{
//	return (int)(uv_value*GetUVScale(UVC_SPRITE_U==uvct||UVC_SPRITE_V==uvct ? ITI_SPRITE : ITI_TEXTURE));
	return uv_value;
}


// perform initial post processing on shape just after loading
// note that the copy named shape functions will not call this
void post_process_shape (SHAPEHEADER * shp)
{
	for (int i=0; i<shp->numitems; i++)
	{
		switch (shp->items[i][0])
		{
			case I_Polygon:
				if (!(shp->items[i][2] & iflag_nolight))
					shp->items[i][0] = I_GouraudPolygon;
				break;
			case I_3dTexturedPolygon:
			case I_2dTexturedPolygon:
			case I_Gouraud3dTexturedPolygon:
			case I_Gouraud2dTexturedPolygon:
				if (shp->shapeflags & ShapeFlag_Sprite)
				{
					shp->items[i][0] = I_2dTexturedPolygon;
					shp->items[i][2] &= ~iflag_tx2dor3d;
				}
				else
				{
					shp->items[i][0] = I_Gouraud3dTexturedPolygon;
					shp->items[i][2] |= iflag_tx2dor3d;
				}
		}
		shp->items[i][2] |= iflag_gsort_ptest | iflag_linear_s;

		{
			switch (shp->items[i][0])
			{
				case I_Polygon:
					shp->items[i][0] = I_ZB_Polygon;
					break;
				case I_GouraudPolygon:
					shp->items[i][0] = I_ZB_GouraudPolygon;
					break;
				case I_PhongPolygon:
					shp->items[i][0] = I_ZB_PhongPolygon;
					break;
				case I_2dTexturedPolygon:
					shp->items[i][0] = I_ZB_2dTexturedPolygon;
					break;
				case I_Gouraud2dTexturedPolygon:
					shp->items[i][0] = I_ZB_Gouraud2dTexturedPolygon;
					break;
				case I_3dTexturedPolygon:
					shp->items[i][0] = I_ZB_3dTexturedPolygon;
					break;
				case I_Gouraud3dTexturedPolygon:
					shp->items[i][0] = I_ZB_Gouraud3dTexturedPolygon;
					break;
			}
		}
	}

	shp->shapeflags |= ShapeFlag_AugZ | ShapeFlag_AugZ_Lite;
}

// your function could perform any extra tidying up you need
void DeallocateLoadedShapeheader(SHAPEHEADER * shp)
{
	#if !NEW_DEALLOCATION_ORDER
	DeallocateRifLoadedShapeheader(shp);
	#endif
}


extern int ModuleArraySize;   // how many places the module list has (view.cpp), set as a level loads (module.cpp)

void DeallocateModules()
{
	#if !USE_LEVEL_MEMORY_POOL
	MODULE ** m_arrayPtr = MainScene.sm_marray;
	while (*m_arrayPtr)
	{
		List<Light_Chunk *> lights_for_this_module;
		
		MODULE * this_mod = *m_arrayPtr++;
		
		if(this_mod->m_mapptr) DeallocateMem(this_mod->m_mapptr);
		this_mod->m_mapptr=0;
		if(this_mod->name) DeallocateMem(this_mod->name);
		this_mod->name=0;
		if(this_mod->m_vmptr) DeallocateMem(this_mod->m_vmptr);
		this_mod->m_vmptr=0;
		if(this_mod->m_lightarray) DeallocateMem(this_mod->m_lightarray);
		this_mod->m_lightarray=0;
	}
	if(MainScene.sm_module)DeallocateMem(MainScene.sm_module);
	if(MainScene.sm_marray)DeallocateMem(MainScene.sm_marray);
	#endif
	MainScene.sm_module=0;
	MainScene.sm_marray=0;

	// The list's length goes with the list (modified 2026-12-06 for the AvP port). Kept, it said the last level's modules were still there,
	// and until the next level set it again the game's whole-list search (pvisible.cpp ModuleFromPosition, with no module to start from)
	// and the level editor's loops over the modules read through a list of 0
	ModuleArraySize = 0;


	#if !USE_LEVEL_MEMORY_POOL
	for(int i=0;i<AIModuleArraySize;i++)
	{
		AIMODULE* aim=&AIModuleArray[i];
		if(aim->m_link_ptrs) DeallocateMem(aim->m_link_ptrs);
		if(aim->m_module_ptrs) DeallocateMem(aim->m_module_ptrs);
		if(aim->m_waypoints)
		{
			WAYPOINT_HEADER* wh=aim->m_waypoints;
			for(int j=0;j<wh->num_waypoints;j++)
			{
				WAYPOINT_VOLUME* wv=&wh->first_waypoint[j];
				if(wv->first_link)DeallocateMem(wv->first_link);	
			}
			if(wh->first_waypoint)DeallocateMem(wh->first_waypoint);
			DeallocateMem(wh);
		}
	}
	DeallocateMem(AIModuleArray);
	#endif
	AIModuleArray=0;

	//delete any paths
	#if !USE_LEVEL_MEMORY_POOL
	if(PathArray)
	{
		for(int i=0;i<PathArraySize;i++)
		{
			if(PathArray[i].modules_in_path)
			{
				DeallocateMem(PathArray[i].modules_in_path);
			}
		}
		DeallocateMem(PathArray);
	}
	#endif
	
	PathArray=0;
	PathArraySize=0;

	//may as well unload hierarchies for placed objects here as well
	unload_placed_hierarchies();

	//and get rid of the strategy lists
	deallocate_behaviour_list();
}

void avp_undo_rif_load(RIFFHANDLE h)
{
	DeleteHierarchyLibraryEntry(h);
	undo_rif_load(h);
}

RIFFHANDLE avp_load_rif(const char * fname)
{
	return load_rif(fname);
}

RIFFHANDLE avp_try_load_rif(const char * fname)
{
	return try_load_rif(fname);
}

LevelFileSum avp_rif_file_sum(RIFFHANDLE h)
{
	if (h == INVALID_RIFFHANDLE || !h->fc)
	{
		return LevelFileSum();
	}

	return h->fc->file_sum;
}

RIFFHANDLE avp_load_rif_non_env(const char *fname)
{
	return load_rif_non_env(fname); 
}

void setup_preplaced_decals(File_Chunk* fc,Environment_Data_Chunk* edc)
{
	NumFixedDecals=0;
	CurrentFixedDecalIndex=0;

	GLOBALASSERT(edc);
	GLOBALASSERT(fc);

	Special_Objects_Chunk* soc=(Special_Objects_Chunk*) edc->lookup_single_child("SPECLOBJ");
	if (!soc) return;

	AVP_Decal_Chunk* decal_chunk=(AVP_Decal_Chunk*) soc->lookup_single_child("AVPDECAL");
	if (!decal_chunk) return;

	//decals is 0 when each decal in the file is bigger than the decal this game knows: it cannot read them
	if (!decal_chunk->decals) return;

	NumFixedDecals=0;
	int offsetsRefused = 0;

	for (int i = 0;i < decal_chunk->num_decals; i++)
	{
		//FixedDecalStorage has a fixed number of places, and a level file can ask for more: stop when it is full
		if (NumFixedDecals >= MAX_NO_OF_FIXED_DECALS) break;

		FIXED_DECAL* fd=&FixedDecalStorage[NumFixedDecals];
		AVP_Decal * ad=&decal_chunk->decals[i];

		//the decal's kind picks its entry in the DecalDescription table: skip a kind that is not in the table
		if (ad->DecalID < 0 || ad->DecalID >= MAX_NO_OF_DECAL_IDS) continue;

		//the offset says which of the kind's pictures to draw, and the file keeps it as 16.16, so it's turned into
		//pixels here. A decal whose offset isn't one of its kind's pictures is skipped (decal_offset.h)
		DECAL_DESC const &kind = DecalDescription[ad->DecalID];
		int offsetInPixels = 0;
		if (!DecalOffset_FromLevelFile(ad->UOffset, kind.UOffsetForSubclass, kind.MaxSubclassNumber, &offsetInPixels))
		{
			offsetsRefused++;
			continue;
		}

		//find the decal's module
		Object_Chunk* module=fc->get_object_by_index(ad->object_index);
		if (!module) continue; //module not found
		if (module->program_object_index==-1) continue;
		
		fd->DecalID=(DECAL_ID)ad->DecalID;
		for (int j=0;j<4;j++)
		{
			fd->Vertices[j].vx=ad->Vertices[j].x;
			fd->Vertices[j].vy=ad->Vertices[j].y;
			fd->Vertices[j].vz=ad->Vertices[j].z;
		}

		fd->UOffset=offsetInPixels;
		fd->ModuleIndex=module->program_object_index+2;

		NumFixedDecals++;
	}

	if (offsetsRefused)
	{
		LogErrorString("level file: " + Util::IntToString(offsetsRefused) + " placed decals left out, as their texture offset isn't one of their kind's pictures");
	}

	CurrentFixedDecalIndex=NumFixedDecals;
}

int get_object_index_from_module_index(List<Object_Chunk*>& ob_list,int index)
{
	for(LIF<Object_Chunk*> ob_lif(&ob_list);!ob_lif.done();ob_lif.next())
	{
		if(ob_lif()->program_object_index==index)
		{
			return ob_lif()->object_data.index_num;
		}
	}
	return -1;
}


static BOOL WarnedAboutDiskSpace=FALSE;
static void MakeBackupFile(File_Chunk* fc)
{
#ifdef _WIN32
	unsigned long spc,bps,numclust,total;

	if(GetDiskFreeSpace(0,&spc,&bps,&numclust,&total))
/*
#else
	if(1) // fix this.. is it even ever used?
#endif
*/
	{
		// The free space is worked out in 64 bits (changed 2026-12-21 for the AvP port). The three numbers are 32 bits each and their product was too, so it
		// wrapped round at 4 GB: a disc with 8 GB and a little free came out as that little, and the warning below was given wrongly, with no backup made.
		unsigned long long freespace=(unsigned long long)spc*bps*numclust;
		if(freespace<40000000)
		{
			if(!WarnedAboutDiskSpace)
			{
				WarnedAboutDiskSpace=TRUE;
				NewOnScreenMessage("LESS THAN 40MB FREE DISC SPACE");
				NewOnScreenMessage("NO BACKUP WILL BE MADE");
			}
			return;
		}
	}
	WarnedAboutDiskSpace=FALSE;

	CreateDirectory("avp_rifs/Backup",0);
	size_t length = strlen(fc->filename);
	int32_t pos = (int32_t)length;
	while(pos>=0 && fc->filename[pos]!='/')pos--;
	char* filename=&fc->filename[pos+1];
	length = strlen(filename)-4;

	char* Name1 = new char[length+30];
	char* Name2 = new char[length+30];

	strncpy(Name1,"avp_rifs/Backup/",16);
	strncpy(&Name1[16],filename,length);
	length += 16;
	strncpy(Name2,Name1,length);
	strncpy(&Name1[length],"B0.rif",7);
	strncpy(&Name2[length],"B1.rif",7);

	DeleteFile(Name1);
	
	for (int i=0;i<9;i++)
	{
		Name1[length+1]=i+'0';
		Name2[length+1]=i+'1';
		MoveFile(Name2,Name1);
	}
	Name2[length+1]='9';
	// through plain_write.h: a plain CopyFile follows a link put at the backup's name, and writes the level over what it points at
	PlainWrite_CopyFile(fc->filename, Name2, false, NULL);

	delete[] Name1;
	delete[] Name2;
#endif
}

// Copies the level's pre-placed (fixed) decals, kept in FixedDecalStorage, into the decals array,
// in the form they have in a level file.
static void Fill_Decal_Data(AVP_Decal* decals, List<Object_Chunk*>& ob_list)
{
	for(int i=0;i<NumFixedDecals;i++)
	{
		FIXED_DECAL* fd=&FixedDecalStorage[i];
		AVP_Decal * ad=&decals[i];

		ad->DecalID=(int)fd->DecalID;
		for(int j=0;j<4;j++)
		{
			ad->Vertices[j].x=fd->Vertices[j].vx;
			ad->Vertices[j].y=fd->Vertices[j].vy;
			ad->Vertices[j].z=fd->Vertices[j].vz;
		}

		//the game keeps the offset in pixels and a level file keeps it as 16.16, so it's turned back here, the way the
		//loader reads it (decal_offset.h). A kind not in the table, which the loader would skip anyway, gets 0
		int const kindNumber = (int)fd->DecalID;
		ad->UOffset = (kindNumber >= 0 && kindNumber < MAX_NO_OF_DECAL_IDS)
			? DecalOffset_ToLevelFile(fd->UOffset, DecalDescription[kindNumber].UOffsetForSubclass, DecalDescription[kindNumber].MaxSubclassNumber)
			: 0;

		ad->object_index=get_object_index_from_module_index(ob_list,fd->ModuleIndex-2);
	}
}

// Makes a new AVPDECAL chunk from decal data laid out as in a level file. The chunk adds itself to its parent, soc, as
// it is made (every chunk does), and soc deletes it later along with the rest of the level file's chunks, so the caller
// has nothing to free.
static AVP_Decal_Chunk* Make_Decal_Chunk(Special_Objects_Chunk* soc, const char* data, size_t size)
{
	return new AVP_Decal_Chunk(soc, data, size);
}

void save_preplaced_decals()
{
	GLOBALASSERT(env_rif);
	if(!env_rif->fc)
	{
		NewOnScreenMessage("CAN'T SAVE DECALS. USE -KEEPRIF");
		return;
	}
	
	{
		DWORD attributes = avp_GetFileAttributes(env_rif->fc->filename);
		if (0xffffffff!=attributes)
		{
			if (attributes & FILE_ATTRIBUTE_READONLY)
			{
				NewOnScreenMessage("CAN'T SAVE DECALS.");
				NewOnScreenMessage("FILE IS READ ONLY");
				return;
			}
		}
	}
	MakeBackupFile(env_rif->fc);

	Environment_Data_Chunk* edc = env_rif->envd;
	GLOBALASSERT(edc);

	Special_Objects_Chunk* soc=(Special_Objects_Chunk*) edc->lookup_single_child("SPECLOBJ");
	if(!soc) soc=new Special_Objects_Chunk(edc);
	
	// Delete the old decal chunks. A level file the game wrote has at most one;
	// a broken one could hold more, and every one of them goes, so that the
	// new decals below never end up mixed with old ones. (Deleting a chunk
	// also takes it off soc's list, so this loop ends.)
	while (Chunk* old_decal_chunk = soc->lookup_single_child("AVPDECAL"))
		delete old_decal_chunk;

	if(NumFixedDecals)
	{
		List<Object_Chunk*> ob_list;
		env_rif->fc->list_objects(&ob_list);

		// Lay the decals out as a level file holds them: how many there are, the size
		// of one, then the decals themselves. This is the form the chunk reads when a
		// level loads, so a chunk made here is the same as one loaded from a file.
		const size_t headerSize = 2 * sizeof(int);
		std::vector<char> data(headerSize + NumFixedDecals * sizeof(AVP_Decal));
		((int*)&data[0])[0] = NumFixedDecals;
		((int*)&data[0])[1] = sizeof(AVP_Decal);
		Fill_Decal_Data((AVP_Decal*)&data[headerSize], ob_list);

		Make_Decal_Chunk(soc, &data[0], data.size());
	}

	if(!env_rif->fc->update_file())
	{
		NewOnScreenMessage("ERROR SAVING DECALS!!!!!!");
	}
	else
	{
		NewOnScreenMessage("DECALS SAVED.");
	
	}
}


void check_preplaced_decal_modules()
{
/*-------------------------------------------------------------------------------**
** 	go through the list of decals and make sure their module indeces are correct **
**-------------------------------------------------------------------------------*/

	for(int index=0;index<NumFixedDecals;index++)
	{
		FIXED_DECAL* fd=&FixedDecalStorage[index];

		MODULE* mod=MainScene.sm_marray[fd->ModuleIndex];
		mod=ModuleFromPosition(&fd->Vertices[0],mod);

		if(mod)
		{
			fd->ModuleIndex=mod->m_index;	
		}
	}
}

void DeallocateSoundsAndPoolAllocatedMemory()
{
	deallocate_behaviour_list();

	ClearMemoryPool();

	LoseAllNonCommonSounds();
	
	DeallocateAllFragments();

	PurgeMSLShapeList();
}

/*--------------------------------------------------------------------------------------------------------------------------------------
  AvPx's own data in a level: the AVPXDATA chunk (avpx_data.h). Frost, 2026-11-29; the design is
  AvP-docs/director/design-frost-ghost-chunk.md.

  Nothing registers a reader for AVPXDATA, so the loader keeps it, as it keeps every chunk it doesn't know, as a Miscellaneous_Chunk: its
  bytes exactly as the file has them (chunk.cpp DynCreate), written back the same if the file is ever saved. It is read here, once the
  level's modules are made. It is NOT read through CHUNK_WITH_CHILDREN_LOADER: that one refuses the whole level when a size inside is bad,
  and the owner ruled that bad AvPx data never stops a level. So each record is checked here and, when it fails, left out with its reason.
--------------------------------------------------------------------------------------------------------------------------------------*/

AvPxWaterSurface AvPxWaterSurfaces[kAvPxWaterMostSurfaces];
int AvPxWaterSurfaceCount = 0;
AvPxRainModule AvPxRainModules[kAvPxRainMostModules];
int AvPxRainModuleCount = 0;
int AvPxRainModulesByRecord = 0;
AvPxFall AvPxFalls[kAvPxFallMost];
int AvPxFallCount = 0;

namespace
{
	// The patches in the whole level, every surface together: a guard for a hostile file, not a limit a real level meets (the whole of

	// One line in the log for a record left out: the file, the record, what it is, and the rule it broke
	void LeftOut(char const *file, int record, std::string const &what, std::string const &why)
	{
		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + why
		          + "; left out: the level plays without it");
	}

	// THE LEVEL'S OWN PICTURES, kept when the level is read (KeepLevelPictures, AvPxData_ReadLevel): each name in its own texture list (BMPNAMES), in
	// the list's order, with the image it loaded as (-1 when it didn't, or when its number is past the level's). InitNPCs lets the level's file go
	// once it is read, so the level editor's read again (AvPxData_ReadWaterAgain) finds a record's picture here, as the read at the load did.
	// levelFile: the file's name, for the log. Modified 2026-12-01 by Melanikus (Vasquez) for the AvP port
	std::vector<std::pair<std::string, int>> levelPictures;
	std::string levelFile = "the level";

	void KeepLevelPictures(RIFFHANDLE level)
	{
		levelPictures.clear();

		if (level == INVALID_RIFFHANDLE || !level->envd || !level->tex_index_nos)
		{
			return;
		}

		Chunk *const list = level->envd->lookup_single_child("BMPNAMES");

		if (!list || list->r_u_miscellaneous())
		{
			return;
		}

		for (LIF<BMP_Name> each(&((Global_BMP_Name_Chunk *)list)->bmps); !each.done(); each.next())
		{
			if (each().filename)
			{
				int const index = each().index;

				levelPictures.push_back({ each().filename, index < 0 || index > level->max_index ? -1 : level->tex_index_nos[index] });
			}
		}
	}

	// The level's own image for a name in its own texture list (BMPNAMES, as kept above), or -1: the first name that matches, as the game matches
	// picture names, whatever their case. Only that list is looked in: no file is ever opened by a name a record gives (Tao 3)
	int LevelImage(char const *name)
	{
		for (std::pair<std::string, int> const &each : levelPictures)
		{
			if (!_stricmp(each.first.c_str(), name))
			{
				return each.second;
			}
		}

		return -1;
	}

	// THE LEVEL'S REAL MODULES (mtype_module, not infinite), in the module array's order, with their boxes in the world, for avpx_data_rules.h's checks. *any is the
	// array holding any entry at all (TakeWater's "the level has no modules" asks only that). The array ends at its first empty place
	void RealModules(std::vector<MODULE const *> *real, std::vector<AvPxRules::Box> *boxes, bool *any)
	{
		MODULE **const modules = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;

		if (any)
		{
			*any = modules && *modules;
		}

		for (MODULE **m = modules; m && *m; m++)
		{
			MODULE const *const module = *m;

			if (module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
			{
				continue;
			}

			AvPxRules::Box box;

			box.low[0] = (long long)module->m_world.vx + module->m_minx;
			box.low[1] = (long long)module->m_world.vy + module->m_miny;
			box.low[2] = (long long)module->m_world.vz + module->m_minz;
			box.high[0] = (long long)module->m_world.vx + module->m_maxx;
			box.high[1] = (long long)module->m_world.vy + module->m_maxy;
			box.high[2] = (long long)module->m_world.vz + module->m_maxz;
			real->push_back(module);
			boxes->push_back(box);
		}
	}

	// THE FLOOR'S BAKED LIGHT UNDER THE WATER (added 2026-12-05 for the AvP port, a coarse first version, for the water lit per pixel: lightWater.vsh's
	// FloorBase). The level's bake (its baked colours, set_up_baked_colours above: one for each point of a shape) lights the floor around a pool and under
	// it, and the water lit per pixel took none of it. For one module: the mean colour of its floor under the water, that is its polygons that face up
	// (within 45 degrees) with every corner at or below the surface (y grows down), each weighed by its area seen from above, each one's colour the mean
	// of its corners'. Gives false when the module has no bake or no such floor. Every number read from the shape is checked before it is used (Tao 3):
	// a corner list must end at a negative number within kFloorMostCorners (a longer one is left out), each corner must be one of the shape's points
	// (and so has a colour: the list has a place for every point), and the facing is read only from inside the shape's own list of them
	int const kFloorMostCorners = 16;

	bool ModuleFloorBake(MODULE const *module, int surfaceY, float colour[3])
	{
		SHAPEHEADER const *const shape = module && module->m_mapptr ? GetShapeData(module->m_mapptr->MapShape) : 0;

		if (!shape || !shape->items || !shape->points || !*shape->points || !shape->sh_normals || !*shape->sh_normals || !shape->sh_extraitemdata
		    || !(shape->shapeflags & ShapeFlag_PreLit) || shape->numpoints <= 0 || shape->numitems <= 0)
		{
			return false;
		}

		VECTORCH const *const points = (const VECTORCH *)*shape->points;
		long long const placeX = module->m_world.vx, placeY = module->m_world.vy, placeZ = module->m_world.vz;
		double sum[3] = { 0.0, 0.0, 0.0 };
		double area = 0.0;

		for (int number = 0; number < shape->numitems; number++)
		{
			POLYHEADER const *const polygon = (const POLYHEADER *)shape->items[number];

			if (!polygon)
			{
				continue;
			}

			// Facing up: y goes down, so up is a negative y. A facing is one long at 65536, and 46341 is 65536 times the cosine of 45 degrees. A polygon
			// drawn from both sides faces up whichever way it was stored
			int const normalPlace = polygon->PolyNormalIndex;

			if (normalPlace < 0 || (long long)normalPlace + 3 > (long long)shape->numitems * 3)
			{
				continue;
			}

			VECTORCH const &facing = *(const VECTORCH *)(*shape->sh_normals + normalPlace);
			long long up = -(long long)facing.vy;

			if ((polygon->PolyFlags & iflag_no_bfc) && up < 0)
			{
				up = -up;
			}

			if (up < 46341)
			{
				continue;
			}

			int const *const corners = &polygon->Poly1stPt;
			double x[kFloorMostCorners], z[kFloorMostCorners];
			double rgb[3] = { 0.0, 0.0, 0.0 };
			int count = 0;
			bool good = true;

			for (; count < kFloorMostCorners; count++)
			{
				int const p = corners[count];

				if (p < 0)
				{
					break;
				}

				// not one of the shape's points, or above the surface: not the floor under it
				if (p >= shape->numpoints || placeY + points[p].vy < surfaceY)
				{
					good = false;
					break;
				}

				int const baked = shape->sh_extraitemdata[p].EID_VertexI;

				x[count] = (double)(placeX + points[p].vx);
				z[count] = (double)(placeZ + points[p].vz);
				rgb[0] += (baked >> 16) & 255;
				rgb[1] += (baked >> 8) & 255;
				rgb[2] += baked & 255;
			}

			if (!good || count < 3 || count == kFloorMostCorners)
			{
				continue;
			}

			// its area seen from above (the shoelace sum: half the sum of each side's cross product), so a big floor counts for more than a small step
			double twice = 0.0;

			for (int i = 0; i < count; i++)
			{
				int const j = i + 1 < count ? i + 1 : 0;

				twice += x[i] * z[j] - x[j] * z[i];
			}

			double const seen = fabs(twice) * 0.5;

			if (!(seen > 0.0))
			{
				continue;
			}

			for (int c = 0; c < 3; c++)
			{
				sum[c] += seen * rgb[c] / (double)count;
			}

			area += seen;
		}

		if (!(area > 0.0))
		{
			return false;
		}

		for (int c = 0; c < 3; c++)
		{
			colour[c] = (float)(sum[c] / area / 255.0);   // each a byte, so from 0 to 1
		}

		return true;
	}

	// THE BASE AT EVERY CORNER OF A SURFACE'S TILES (AvPxWaterSurface::floorBase; added 2026-12-05 for the AvP port, a coarse first version): at each
	// corner, the mean of ModuleFloorBake over the surface's modules whose box, seen from above, holds it. A corner none of them holds takes the mean
	// of its neighbours that one holds, and else 0 (no light from below), so a level with no bake or no floor under its water gets 0 everywhere and
	// its lit water looks as before. The corners are where the card's tiles have them (avpx_water_card.h TileAt). Logged once a surface (number is
	// its place in the level's list, from 1)
	void WaterFloorBase(char const *file, int number, AvPxWaterSurface &surface)
	{
		surface.floorBase.clear();

		if (surface.tilesX <= 0 || surface.tilesZ <= 0)
		{
			return;
		}

		struct Held
		{
			long long xLow, zLow, xHigh, zHigh;
			float colour[3];
		};

		std::vector<Held> floors;

		for (MODULE const *const module : surface.modules)
		{
			Held held;

			if (module && ModuleFloorBake(module, surface.y, held.colour))
			{
				held.xLow = (long long)module->m_world.vx + module->m_minx;
				held.zLow = (long long)module->m_world.vz + module->m_minz;
				held.xHigh = (long long)module->m_world.vx + module->m_maxx;
				held.zHigh = (long long)module->m_world.vz + module->m_maxz;
				floors.push_back(held);
			}
		}

		size_t const cornersX = (size_t)surface.tilesX + 1, cornersZ = (size_t)surface.tilesZ + 1;
		std::vector<float> base(cornersX * cornersZ * 3, 0.0f);
		std::vector<char> found(cornersX * cornersZ, 0);
		size_t fromModules = 0, fromNeighbours = 0;

		for (size_t j = 0; j < cornersZ; j++)
		{
			for (size_t i = 0; i < cornersX; i++)
			{
				// the corner's place: a tile's first corner, and past the last tile its far one
				int const tx = (int)(i + 1 < cornersX ? i : i - 1), tz = (int)(j + 1 < cornersZ ? j : j - 1);
				AvPxWaterCard::Tile const tile = AvPxWaterCard::TileAt(surface.xMin, surface.zMin, surface.xMax, surface.zMax, surface.square, tx, tz);
				long long const x = i + 1 < cornersX ? tile.x0 : tile.x0 + tile.reachX;
				long long const z = j + 1 < cornersZ ? tile.z0 : tile.z0 + tile.reachZ;
				double sum[3] = { 0.0, 0.0, 0.0 };
				int holders = 0;

				for (Held const &held : floors)
				{
					if (x >= held.xLow && x <= held.xHigh && z >= held.zLow && z <= held.zHigh)
					{
						for (int c = 0; c < 3; c++)
						{
							sum[c] += held.colour[c];
						}

						holders++;
					}
				}

				if (holders)
				{
					for (int c = 0; c < 3; c++)
					{
						base[(j * cornersX + i) * 3 + c] = (float)(sum[c] / holders);
					}

					found[j * cornersX + i] = 1;
					fromModules++;
				}
			}
		}

		// a corner no module holds: its neighbours' mean, from those a module holds (read from found and base, so the order doesn't matter)
		std::vector<float> filled(base);

		for (size_t j = 0; j < cornersZ; j++)
		{
			for (size_t i = 0; i < cornersX; i++)
			{
				if (found[j * cornersX + i])
				{
					continue;
				}

				double sum[3] = { 0.0, 0.0, 0.0 };
				int neighbours = 0;

				for (int dz = -1; dz <= 1; dz++)
				{
					for (int dx = -1; dx <= 1; dx++)
					{
						long long const ni = (long long)i + dx, nj = (long long)j + dz;

						if ((dx || dz) && ni >= 0 && nj >= 0 && ni < (long long)cornersX && nj < (long long)cornersZ && found[(size_t)nj * cornersX + (size_t)ni])
						{
							for (int c = 0; c < 3; c++)
							{
								sum[c] += base[((size_t)nj * cornersX + (size_t)ni) * 3 + c];
							}

							neighbours++;
						}
					}
				}

				if (neighbours)
				{
					for (int c = 0; c < 3; c++)
					{
						filled[(j * cornersX + i) * 3 + c] = (float)(sum[c] / neighbours);
					}

					fromNeighbours++;
				}
			}
		}

		double mean[3] = { 0.0, 0.0, 0.0 };

		for (size_t k = 0; k < cornersX * cornersZ; k++)
		{
			for (int c = 0; c < 3; c++)
			{
				mean[c] += filled[k * 3 + c] / (double)(cornersX * cornersZ);
			}
		}

		surface.floorBase.swap(filled);

		LogString("AvPx data, " + std::string(file) + ": water surface " + std::to_string(number) + ": the floor's baked light under it, for the water lit per pixel: "
		          + std::to_string(floors.size()) + " of its " + std::to_string(surface.modules.size()) + " modules have a baked floor under it; "
		          + std::to_string(fromModules) + " of its " + std::to_string(cornersX * cornersZ) + " tile corners take theirs, " + std::to_string(fromNeighbours)
		          + " their neighbours', the rest 0; the corners' mean red " + std::to_string(mean[0]) + ", green " + std::to_string(mean[1]) + ", blue "
		          + std::to_string(mean[2]) + " (0 to 1)");
	}

	// THE MODULES UNDER EACH OF A SURFACE'S TILES (AvPxWaterSurface::tileModules; added 2026-12-05 for the AvP port, asked for as "we have a
	// bounding box of things we don't need to draw/update which are the visible modules, would that help?"): for each tile, the surface's
	// modules whose box, seen from above, meets the tile's rectangle (touching counts), so the card draws the tile only while one of them is on
	// screen (d3d_render.cpp AvPxWater_TileModuleOnScreen). The boxes are made as WaterFloorBase makes them, and the tiles are where the card
	// has them (avpx_water_card.h TileAt). A tile over none of them gets an empty list and isn't drawn: it lies outside every room of the
	// level (modified 2026-12-05 for the AvP port). The wind's sea moves a corner sideways too, not only up and down (avpx_water_card.h
	// WindSea), so each tile's rectangle is widened each way by the most any wind can carry a corner at the surface's height and sharpness,
	// kept in tileModulesReach; the card reads the lists only for a sea that carries its corners no further (modified 2026-12-05 for the AvP
	// port). Logged once a surface (number is its place in the level's list, from 1)
	void WaterTileModules(char const *file, int number, AvPxWaterSurface &surface)
	{
		surface.tileModulesFrom.clear();
		surface.tileModules.clear();
		surface.tileModulesReach = 0;

		if (surface.tilesX <= 0 || surface.tilesZ <= 0)
		{
			return;
		}

		// the most the wind's sea can carry a corner sideways: the largest of every strength's, 1 to 100 (the way it blows doesn't change how
		// far), at the sea's size 0 and at its most, kMostSeaSize (a bigger sea carries a corner further: the size can change at any time from
		// the console, so the lists are made for the biggest; modified 2026-12-05 for the AvP port), plus one for the card's rounding. WindSea
		// gives about 40,000 units at the most (its rise, 10,000 at the most, times the height, 4 at the most); held at a million all the same
		float const scale = AvPxWaterCard::HeightScale(surface.height);
		double widest = 0.0;

		for (int strength = 1; strength <= 100; strength++)
		{
			double const still = AvPxWaterCard::WindSea(0, strength, 0, surface.square, surface.sharpness, scale).sideways;
			double const biggest = AvPxWaterCard::WindSea(0, strength, AvPxWaterCard::kMostSeaSize, surface.square, surface.sharpness, scale).sideways;
			double const sideways = still > biggest ? still : biggest;
			widest = sideways > widest ? sideways : widest;
		}

		// a surface's own sea size (layout 6's wind_size) is held to the same 0 to kMostSeaSize by the rules, so these lists cover it too (added
		// 2026-12-05 for the AvP port)
		static_assert(AvPxRules::kWaterMostWindSize == AvPxWaterCard::kMostSeaSize, "a record's sea size reaches no further than the console's");

		long long const wide = widest < 1000000.0 ? (long long)ceil(widest) + 1 : 1000001;
		surface.tileModulesReach = (int)wide;

		struct Held
		{
			long long xLow, zLow, xHigh, zHigh;
		};

		std::vector<Held> boxes;

		for (MODULE const *const module : surface.modules)
		{
			Held held = { 1, 1, 0, 0 };   // a missing module meets no tile: its low is past its high

			if (module)
			{
				held.xLow = (long long)module->m_world.vx + module->m_minx;
				held.zLow = (long long)module->m_world.vz + module->m_minz;
				held.xHigh = (long long)module->m_world.vx + module->m_maxx;
				held.zHigh = (long long)module->m_world.vz + module->m_maxz;
			}

			boxes.push_back(held);
		}

		size_t overNone = 0, most = 0;
		surface.tileModulesFrom.reserve((size_t)surface.tilesX * (size_t)surface.tilesZ + 1);

		for (int tz = 0; tz < surface.tilesZ; tz++)
		{
			for (int tx = 0; tx < surface.tilesX; tx++)
			{
				AvPxWaterCard::Tile const tile = AvPxWaterCard::TileAt(surface.xMin, surface.zMin, surface.xMax, surface.zMax, surface.square, tx, tz);
				size_t const first = surface.tileModules.size();

				surface.tileModulesFrom.push_back((int)first);

				for (size_t m = 0; m < boxes.size(); m++)
				{
					Held const &box = boxes[m];

					if (tile.x0 - wide <= box.xHigh && tile.x0 + tile.reachX + wide >= box.xLow && tile.z0 - wide <= box.zHigh
					    && tile.z0 + tile.reachZ + wide >= box.zLow)
					{
						surface.tileModules.push_back((int)m);
					}
				}

				size_t const here = surface.tileModules.size() - first;
				overNone += here == 0 ? 1 : 0;
				most = here > most ? here : most;
			}
		}

		surface.tileModulesFrom.push_back((int)surface.tileModules.size());

		size_t const tiles = (size_t)surface.tilesX * (size_t)surface.tilesZ;
		LogString("AvPx data, " + std::string(file) + ": water surface " + std::to_string(number) + ": its " + std::to_string(tiles) + " tiles lie over "
		          + std::to_string(tiles ? (double)surface.tileModules.size() / (double)tiles : 0.0) + " of its " + std::to_string(surface.modules.size())
		          + " modules a tile, at most " + std::to_string(most) + "; " + std::to_string(overNone) + " over none (never drawn); each tile widened "
		          + std::to_string(wide) + " units each way for the wind's sideways moves");
	}

	// A record's picture, after its own checks: AvPx's stock picture by number (made once a level), or the level's own texture by name; -1 when it can't be had
	int RecordImage(int stock, std::string const &texture)
	{
		if (stock)
		{
			return AvPxStockWater_Picture(stock);   // AvPx's stock water picture, by number (d3d_hud.cpp: the loader opens a picture in one place only)
		}

		return LevelImage(texture.c_str());
	}

	// THE KINDS OF OBJECT A RECORD NAMES (added 2026-12-12 for the AvP port), each as the game makes it: the tests TakeRain, TakeRide and
	// TakeParent always made, moved here so a record's object is chosen by the same test it is then checked with.
	// A module made as one by this load: the module flag set, the placed-object flag clear, and copy_rif_data's own number for it
	bool IsModuleOfThisLoad(Object_Chunk *object)
	{
		Object_Header_Chunk *const header = object->get_header();
		int const flags = header ? header->flags : 0;

		return (flags & OBJECT_FLAG_MODULE_OBJECT) && !(flags & OBJECT_FLAG_PLACED_OBJECT) && object->program_object_index >= 0;
	}

	// A placed object that isn't a module
	bool IsPlacedObject(Object_Chunk *object)
	{
		Object_Header_Chunk *const header = object->get_header();
		int const flags = header ? header->flags : 0;

		return (flags & OBJECT_FLAG_PLACED_OBJECT) && !(flags & OBJECT_FLAG_MODULE_OBJECT);
	}

	// A track object as the game makes one: a placed object, not a module, with a track and a track object's strategy (object_setup.cpp
	// deal_with_placed_object: OBJPRJDT > AVPSTRAT, kinds 72 and 80 go to add_trackobject)
	bool IsTrackObject(Object_Chunk *object)
	{
		Chunk *const project = object->lookup_single_child("OBJPRJDT");
		Chunk *const strategy = project ? ((Object_Project_Data_Chunk *)project)->lookup_single_child("AVPSTRAT") : 0;
		AvpStrat const *const kind = strategy ? ((AVP_Strategy_Chunk *)strategy)->Strategy : 0;

		return IsPlacedObject(object) && object->lookup_single_child("OBJTRAK2") && kind && (kind->StrategyType == StratTrack || kind->StrategyType == StratTrackDestruct);
	}

	// The object a record names, in the level's own list: of the objects with its number (more than one object can have it), the one of the
	// kind the record wants, and of two or more of that kind, the one with the record's name (AvPxRules::ObjectForRecord). 0 when the level has
	// no object with that number, or, with *why saying so, when the name can't tell which one is meant
	Object_Chunk *ObjectForRecord(RIFFHANDLE level, int index, std::string const &name, bool (*isKind)(Object_Chunk *), char const *kinds, std::string *why)
	{
		List<Object_Chunk *> objects;
		level->fc->list_objects(&objects);
		std::vector<Object_Chunk *> numbered;
		std::vector<AvPxRules::NumberedObject> seen;

		for (LIF<Object_Chunk *> each(&objects); !each.done(); each.next())
		{
			if (each()->object_data.index_num == index)
			{
				AvPxRules::NumberedObject one;

				one.rightKind = isKind(each());
				one.name = each()->object_data.o_name;
				one.nameBytes = OBJECT_NAME_BYTES;
				numbered.push_back(each());
				seen.push_back(one);
			}
		}

		int const at = AvPxRules::ObjectForRecord(seen, index, name, kinds, why);

		return at >= 0 ? numbered[at] : 0;
	}

	// An AVPXRAIN record: one module that rains, kept in AvPxRainModules when every check passes. Its drops are shared out once every
	// record is read (AvPxData_ReadLevel). The checks are avpx_data_rules.h's; the level's objects and modules are looked at here
	void TakeRain(RIFFHANDLE level, char const *file, int record, int version, char const *body, int bytes)
	{
		std::string const what = "AVPXRAIN, a module that rains";
		std::vector<int> earlier;

		for (int i = 0; i < AvPxRainModuleCount; i++)
		{
			earlier.push_back(AvPxRainModules[i].index);
		}

		AvPxRules::RainRecord rain;
		std::string why = AvPxRules::RainRecordWhy(version, body, bytes, AvPxRainModuleCount, kAvPxRainMostModules, Object_Chunk::Max_Index_Num, earlier, &rain);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		// The module with that index and the record's name, in the level's own list (a placed object may have the same number)
		Object_Chunk *const object = ObjectForRecord(level, rain.index, rain.name, IsModuleOfThisLoad, "modules", &why);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		bool const isModule = object && IsModuleOfThisLoad(object);

		why = AvPxRules::RainObjectWhy(rain, object != 0, isModule, object ? object->object_data.o_name : "", OBJECT_NAME_BYTES);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		// The game's module for it: copy_rif_data's number n is the module array's place n + 1, after the infinite module at 0, and the array
		// ends at its first empty place; the number is checked against that end before it is used
		MODULE **const modules = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;
		int count = 0;

		while (modules && modules[count])
		{
			count++;
		}

		int const place = object->program_object_index + 1;
		MODULE const *const module = place < count ? modules[place] : 0;
		bool const hasModule = module && module->m_type == mtype_module && !(module->m_flags & m_flag_infinite);
		AvPxRules::Box box = {};

		if (hasModule)
		{
			box.low[0] = (long long)module->m_world.vx + module->m_minx;
			box.low[1] = (long long)module->m_world.vy + module->m_miny;
			box.low[2] = (long long)module->m_world.vz + module->m_minz;
			box.high[0] = (long long)module->m_world.vx + module->m_maxx;
			box.high[1] = (long long)module->m_world.vy + module->m_maxy;
			box.high[2] = (long long)module->m_world.vz + module->m_maxz;
		}

		why = AvPxRules::RainBoxWhy(rain, hasModule, box);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		AvPxRainModule &kept = AvPxRainModules[AvPxRainModuleCount];
		kept.module = module;
		kept.index = rain.index;
		kept.xMin = (int)box.low[0];   // each within +-2^24: RainBoxWhy
		kept.yMin = (int)box.low[1];
		kept.zMin = (int)box.low[2];
		kept.xMax = (int)box.high[0];
		kept.yMax = (int)box.high[1];
		kept.zMax = (int)box.high[2];
		kept.intensity = rain.intensity;   // 0 (version 1: Colony's density) or 1 to 100000: RainRecordWhy
		kept.windDirection = rain.windDirection;   // version 3's wind, held real by RainRecordWhy; windLean -1 for versions 1 and 2
		kept.windLean = rain.windLean;
		kept.firstDrop = kept.drops = 0;   // shared out once every record is read
		AvPxRainModuleCount++;

		// a version 2 intensity past the most, held at it: the record is kept, and the log says so
		if (!rain.windHeld.empty())
		{
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + rain.windHeld + "; kept");
		}

		if (!rain.held.empty())
		{
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + rain.held + "; kept");
		}
	}

	// AVPXRIDE: a track object that carries its riders (the owner's riders, AvP #323; the record: AvP-docs/review/avpxride-record-frost.md; avpx_ride.h).
	// The indices of the records kept this load, for a second record of the same object. Added 2026-12-02 by Melanikus (Frost)
	std::vector<int> rideIndices;

	// A track's turn in one section, in 4096ths of a turn: the angle between its two orientations (quaternions, 65536 for one)
	int SectionTurn(QUAT const &a, QUAT const &b)
	{
		double const dot = ((double)a.quatw * b.quatw + (double)a.quatx * b.quatx + (double)a.quaty * b.quaty + (double)a.quatz * b.quatz) / (65536.0 * 65536.0);
		double const c = dot < 0 ? -dot : dot;

		return (int)(2.0 * acos(c > 1.0 ? 1.0 : c) * 4096.0 / (2.0 * 3.14159265358979323846) + 0.5);
	}

	// An AVPXRIDE record (avpx_data_rules.h's phases): the record, its object, its track. A record that keeps every rule sets the track object's
	// carriesRiders before the game makes it from the level's list (create_strategies_from_list, at the level's start), in a game played alone only:
	// a network game plays as stock (single player first)
	void TakeRide(RIFFHANDLE level, char const *file, int record, int version, char const *body, int bytes)
	{
		std::string const what = "AVPXRIDE, a track object that carries its riders";
		AvPxRules::RideRecord ride;
		std::string why = AvPxRules::RideRecordWhy(version, body, bytes, (int)rideIndices.size(), kAvPxRideMost, Object_Chunk::Max_Index_Num, rideIndices, &ride);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		// The track object with that index and the record's name, in the level's own list (another object may have the same number)
		Object_Chunk *const object = ObjectForRecord(level, ride.index, ride.name, IsTrackObject, "track objects", &why);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		bool const isTrackObject = object && IsTrackObject(object);
		TRACK_OBJECT_TOOLS_TEMPLATE *const made = isTrackObject
		                                          ? (TRACK_OBJECT_TOOLS_TEMPLATE *)BehaviourList_Data(object->object_data.ID, I_BehaviourTrackObject) : 0;

		why = AvPxRules::RideObjectWhy(ride, object != 0, isTrackObject, object ? object->object_data.o_name : "", OBJECT_NAME_BYTES, made && made->track);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		// Its track as the game made it (setup_track_controller): each section's travel, time and turn, and the speed multiplier
		TRACK_CONTROLLER const *const track = made->track;
		std::vector<AvPxRules::RideSection> sections;

		for (int s = 0; s < track->num_sections && track->sections; s++)
		{
			TRACK_SECTION_DATA const &data = track->sections[s];
			AvPxRules::RideSection section;

			section.travel[0] = data.pivot_travel.vx;
			section.travel[1] = data.pivot_travel.vy;
			section.travel[2] = data.pivot_travel.vz;
			section.time = data.time_for_section;
			section.turn = track->no_rotation ? 0 : SectionTurn(data.quat_start, data.quat_end);
			sections.push_back(section);
		}

		why = AvPxRules::RideTrackWhy(sections, track->use_speed_mult ? track->speed_mult : 65536);

		if (!why.empty())
		{
			LeftOut(file, record, what, AvPxRules::RideNamed(ride) + ": " + why);
			return;
		}

		rideIndices.push_back(ride.index);

		if (AvP.Network != I_No_Network)
		{
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + AvPxRules::RideNamed(ride)
			          + ": a network game, so it carries nothing and moves as stock (single player first)");
			return;
		}

		made->carriesRiders = TRUE;
		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + AvPxRules::RideNamed(ride)
		          + ", " + std::to_string(sections.size()) + " sections, carries its riders");
	}

	// AVPXPRNT: SET PARENT, a placed object that follows a track object (avpx_parent.h; asked for on 2026-12-08). Every link phase 1 kept this
	// load, for a second link of the same child (the first is kept); and the ones phase 2 kept too, each with its two strategy blocks' names (the
	// objects' IDs, as the game names their strategy blocks) and where it came from, for the one-level rule once every record is read
	// (AvPxRules::ParentChainsWhy). Added 2026-12-08 for the AvP port
	std::vector<AvPxRules::ParentRecord> parentLinks;

	struct ParentKept
	{
		AvPxRules::ParentRecord link;
		int record;
		int item;
		char childId[SB_NAME_LENGTH];
		char parentId[SB_NAME_LENGTH];
		VECTORCH place;      // its stored place from its parent, in the game's units (no parent: its own place in the level)
		MATRIXCH turn;       // and its stored turn, as the game's matrix
		bool none = false;   // no parent (AvP #430): put once where it is stored
	};

	std::vector<ParentKept> parentsKept;

	// The level's placed sound with that name (SPECLOBJ's SOUNDOB2 chunks, as setup_sounds reads them; the first, if two share it); 0 for none. A
	// SOUNDOB2 the loader couldn't read as a sound is kept as plain bytes, and is never taken for one
	Sound_Object_Chunk *SoundWithName(RIFFHANDLE level, std::string const &name)
	{
		Chunk *const special = level->envd ? level->envd->lookup_single_child("SPECLOBJ") : 0;

		if (!special || special->r_u_miscellaneous())
		{
			return 0;
		}

		List<Chunk *> sounds;
		((Special_Objects_Chunk *)special)->lookup_child("SOUNDOB2", sounds);

		for (LIF<Chunk *> each(&sounds); !each.done(); each.next())
		{
			if (each()->r_u_miscellaneous())
			{
				continue;
			}

			Sound_Object_Chunk *const sound = (Sound_Object_Chunk *)each();

			if (sound->snd_name && name == sound->snd_name)
			{
				return sound;
			}
		}

		return 0;
	}

	// The objects the level's links put once with NO PARENT (AvP #430), read at the start of the level's copy, before its objects are made, for
	// avpx_parent.h AvPxParent_HasNoParent: the same walk and the same record rules as TakeParent below (the first AVPXDATA, packed items, a
	// child named once, ParentRecordWhy). TakeParent's checks of the link's ends in the level (the child found, a placed object) aren't made
	// here: AvPxParent_HasNoParent matches an object the level makes by its index AND its name, so a link whose child isn't there matches
	// nothing. In a network game TakeParent keeps no link (single player
	// first), so none is read here either: a data tape then stays a data tape, as in Steam's AvP
	void ReadNoParentChildren(RIFFHANDLE level)
	{
		if (AvP.Network != I_No_Network)
		{
			AvPxParent_SetNoParentChildren({});
			return;
		}

		std::vector<std::pair<int, std::string> > children;
		std::vector<AvPxRules::ParentRecord> earlier;
		List<Chunk *> found;

		level->fc->lookup_child("AVPXDATA", found);

		for (LIF<Chunk *> each(&found); !each.done(); each.next())
		{
			if (!each()->r_u_miscellaneous())
			{
				break;
			}

			Miscellaneous_Chunk const *const ghost = (Miscellaneous_Chunk const *)each();

			for (AvPxRules::Found const &one : AvPxRules::Walk(ghost->data, (signed int)ghost->data_size))
			{
				AvPxRules::ParentRecord link;

				if (one.kind != 'P' || one.item == 0 ||
				    !AvPxRules::ParentRecordWhy(one.version, one.body, one.bytes, (int)earlier.size(), kAvPxParentMost, Object_Chunk::Max_Index_Num, earlier,
				                                &link).empty())
				{
					continue;
				}

				earlier.push_back(link);

				if (link.parentIndex == AvPxRules::kParentNone)
				{
					children.push_back(std::make_pair(link.childIndex, link.childName));
				}
			}

			break;   // a level has one AVPXDATA: the first is the one read (AvPxData_ReadLevel)
		}

		AvPxParent_SetNoParentChildren(children);
	}

	// An AVPXPRNT item (avpx_data_rules.h's phases): the link alone; then its two ends as the level has them, the child a placed object that isn't a
	// module (or one of the level's placed sounds), the parent a track object the game made. A link that keeps every rule is kept for the
	// one-level rule, in a game played alone only: a network game plays as stock (single player first)
	void TakeParent(RIFFHANDLE level, char const *file, int record, int item, int version, char const *body, int bytes)
	{
		std::string const what = "AVPXPRNT, a placed object that follows a track object" + (item > 0 ? ", item " + std::to_string(item) : std::string());

		// born packed: its links come only as the items of one packed record (ONE RECORD PER KIND); a link in a record of its own was never written
		if (item == 0)
		{
			LeftOut(file, record, what, "a Set Parent link comes only as an item of a packed AVPXPRNT record");
			return;
		}

		AvPxRules::ParentRecord link;
		std::string why = AvPxRules::ParentRecordWhy(version, body, bytes, (int)parentLinks.size(), kAvPxParentMost, Object_Chunk::Max_Index_Num,
		                                             parentLinks, &link);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		parentLinks.push_back(link);

		ParentKept kept;

		kept.link = link;
		kept.record = record;
		kept.item = item;

		// the child: one of the level's placed sounds, by its name; or the object with its index, a placed object that isn't a module
		if (link.childIndex == AvPxRules::kParentChildIsASound)
		{
			Sound_Object_Chunk *const sound = SoundWithName(level, link.childName);

			why = AvPxRules::ParentEndWhy("its child", link.childIndex, link.childName, sound != 0, sound ? sound->snd_name : 0,
			                              sound ? (int)strlen(sound->snd_name) : 0, true, "");

			if (sound)
			{
				ObjectID const id = sound->CalculateID();

				memcpy(kept.childId, &id, SB_NAME_LENGTH);
			}
		}
		else
		{
			Object_Chunk *const child = ObjectForRecord(level, link.childIndex, link.childName, IsPlacedObject, "placed objects", &why);

			why = !why.empty() ? "its child, " + why
			                   : AvPxRules::ParentEndWhy("its child", link.childIndex, link.childName, child != 0, child ? child->object_data.o_name : 0,
			                                             OBJECT_NAME_BYTES, child && IsPlacedObject(child), "a placed object (a module never follows)");

			if (child)
			{
				memcpy(kept.childId, &child->object_data.ID, SB_NAME_LENGTH);
			}
		}

		if (!why.empty())
		{
			LeftOut(file, record, what, AvPxRules::ParentNamed(link) + ": " + why);
			return;
		}

		// NO PARENT (kParentNone, AvP #430; avpx_data_rules.h): nothing to find; the stored place and turn are the child's own in the level
		if (link.parentIndex == AvPxRules::kParentNone)
		{
			kept.none = true;
			memset(kept.parentId, 0, SB_NAME_LENGTH);
		}

		// the parent: a track object as the game makes one (TakeRide's test), and made
		Object_Chunk *const parent = kept.none ? 0 : ObjectForRecord(level, link.parentIndex, link.parentName, IsTrackObject, "track objects", &why);
		bool const isTrackObject = parent && IsTrackObject(parent);
		TRACK_OBJECT_TOOLS_TEMPLATE *const made = isTrackObject
		                                          ? (TRACK_OBJECT_TOOLS_TEMPLATE *)BehaviourList_Data(parent->object_data.ID, I_BehaviourTrackObject) : 0;

		if (!kept.none)
		{
			why = !why.empty() ? "its parent, " + why
			                   : AvPxRules::ParentEndWhy("its parent", link.parentIndex, link.parentName, parent != 0, parent ? parent->object_data.o_name : 0,
			                                             OBJECT_NAME_BYTES, made && made->track,
			                                             "a track object the game made (strategy 72 or 80, with a track it could set up)");

			if (!why.empty())
			{
				LeftOut(file, record, what, AvPxRules::ParentNamed(link) + ": " + why);
				return;
			}

			memcpy(kept.parentId, &parent->object_data.ID, SB_NAME_LENGTH);
		}

		// its stored place from its parent, in the game's units (times the level's scale, and held within 2^24 either way, as every place
		// the level gives is: level_scale.h), and its stored turn made a matrix as the game makes a placed object's: the quaternion's x, y and z negated, to a
		// matrix, to angles (object_setup.cpp), then the object's own set-up, angles to a matrix, transposed (pvisible.cpp InitInanimateObject,
		// bh_videoscreen.cpp). Phase 1 held each part to the loader's limits, so none of this can overflow
		kept.place.vx = ScaledWithin(link.place[0], local_scale, kScaledPlaceMost, "a placed object's place from its parent, at the level's scale");
		kept.place.vy = ScaledWithin(link.place[1], local_scale, kScaledPlaceMost, "a placed object's place from its parent, at the level's scale");
		kept.place.vz = ScaledWithin(link.place[2], local_scale, kScaledPlaceMost, "a placed object's place from its parent, at the level's scale");

		QUAT q;
		EULER angles;

		q.quatx = (int)-(link.turn[0] * ONE_FIXED);
		q.quaty = (int)-(link.turn[1] * ONE_FIXED);
		q.quatz = (int)-(link.turn[2] * ONE_FIXED);
		q.quatw = (int)(link.turn[3] * ONE_FIXED);
		QuatToMat(&q, &kept.turn);
		MatrixToEuler(&kept.turn, &angles);
		CreateEulerMatrix(&angles, &kept.turn);
		TransposeMatrixCH(&kept.turn);

		if (AvP.Network != I_No_Network)
		{
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + AvPxRules::ParentNamed(link)
			          + ": a network game, so it stays where the level placed it (single player first)");
			return;
		}

		parentsKept.push_back(kept);
	}

	// An AVPXFALL record: one waterfall, kept in AvPxFalls when every check passes. Which water its foot lands in, and its spray drops, are
	// found once every record is read (AvPxData_ReadLevel). The checks are avpx_data_rules.h's, in their phases: the record, its picture, its place
	void TakeFall(char const *file, int record, int version, char const *body, int bytes)
	{
		std::string const what = "AVPXFALL, a waterfall";
		AvPxRules::FallRecord r;
		std::string why = AvPxRules::FallRecordWhy(version, body, bytes, AvPxFallCount, kAvPxFallMost, &r);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		std::string const texture = r.stock ? std::string(AvPxStockWater_Name(r.stock)) : r.name;
		int const image = RecordImage(r.stock, texture);

		if (image < 0)
		{
			LeftOut(file, record, what, r.stock ? "AvPx's stock water " + std::to_string(r.stock) + " (" + texture + ") can't be loaded"
			                                    : "its texture \"" + texture + "\" is not one of the level's own loaded textures");
			return;
		}

		std::vector<MODULE const *> real;
		std::vector<AvPxRules::Box> boxes;
		AvPxRules::FallPlace place;

		RealModules(&real, &boxes, 0);
		why = AvPxRules::FallPlaceWhy(r, boxes, &place);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		AvPxFall &fall = AvPxFalls[AvPxFallCount];
		fall.modules.clear();

		for (int const i : place.modules)
		{
			fall.modules.push_back(real[i]);
		}

		fall.along = r.along;
		fall.from = place.from;
		fall.to = place.to;
		fall.at = r.at;
		fall.topY = place.top;
		fall.bottomY = place.bottom;
		fall.pours = r.pours;
		fall.scroll = r.scroll;
		fall.alpha = r.alpha;
		fall.spray = r.spray;
		fall.textureRepeat = r.repeat;
		fall.texture = image;
		fall.textureFrom = r.from;
		fall.textureTo = r.to;
		fall.textureTop = r.top;
		fall.textureBottom = r.bottom;
		fall.water = -1;
		fall.firstDrop = fall.drops = 0;
		AvPxFallCount++;

		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): the lip along " + (r.along ? "z " : "x ")
		          + std::to_string(fall.from) + ".." + std::to_string(fall.to) + " at " + (r.along ? "x " : "z ") + std::to_string(r.at) + ", y "
		          + std::to_string(fall.topY) + " down to " + std::to_string(fall.bottomY) + ", pouring to " + (r.pours > 0 ? "+" : "-") + (r.along ? "x" : "z")
		          + (r.stock ? ", AvPx's stock water " + std::to_string(r.stock) + " \"" : ", the level's texture \"") + texture + "\" (image " + std::to_string(image)
		          + ") repeating every " + (r.repeat ? std::to_string(r.repeat) : std::string("sheet")) + ", running down " + std::to_string(r.scroll) + " a second, alpha "
		          + std::to_string(r.alpha) + (r.spray ? ", spray" : ", no spray") + ", in " + std::to_string(fall.modules.size()) + " module(s)");
	}

	// An AVPXWATR record: one water surface, kept in AvPxWaterSurfaces when every check passes. The checks are avpx_data_rules.h's, in their phases
	void TakeWater(char const *file, int record, int version, char const *body, int bytes)
	{
		std::string const what = "AVPXWATR, a water surface";
		AvPxRules::WaterRecord r;
		std::string why = AvPxRules::WaterRecordWhy(version, body, bytes, AvPxWaterSurfaceCount, kAvPxWaterMostSurfaces, &r);

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		std::string const texture = r.stock ? std::string(AvPxStockWater_Name(r.stock)) : r.name;
		int const image = RecordImage(r.stock, texture);

		if (image < 0)
		{
			LeftOut(file, record, what, r.stock ? "AvPx's stock water " + std::to_string(r.stock) + " (" + texture + ") can't be loaded"
			                                    : "its texture \"" + texture + "\" is not one of the level's own loaded textures");
			return;
		}

		std::vector<MODULE const *> real;
		std::vector<AvPxRules::Box> boxes;
		bool any = false;
		AvPxRules::WaterPlace place;

		RealModules(&real, &boxes, &any);
		why = AvPxRules::WaterPlaceWhy(r, any, boxes, &place);

		// a surface cut to the level's box says so first, whether or not a module then holds it (Drake's trim)
		if (place.cut && place.trimmed)
		{
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): x " + std::to_string(r.xMin) + ".."
			          + std::to_string(r.xMax) + ", z " + std::to_string(r.zMin) + ".." + std::to_string(r.zMax) + " goes past the level (x "
			          + std::to_string(place.least[0]) + ".." + std::to_string(place.most[0]) + ", z " + std::to_string(place.least[2]) + ".." + std::to_string(place.most[2])
			          + "), so it is trimmed to x " + std::to_string(place.xMin) + ".." + std::to_string(place.xMax) + ", z " + std::to_string(place.zMin) + ".."
			          + std::to_string(place.zMax) + "; its texture lies as it would on the whole surface, and the file is unchanged");
		}

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		AvPxWaterSurface &surface = AvPxWaterSurfaces[AvPxWaterSurfaceCount];
		surface.modules.clear();

		for (int const i : place.modules)
		{
			surface.modules.push_back(real[i]);   // each module once: the array holds each once
		}

		surface.xMin = place.xMin;
		surface.zMin = place.zMin;
		surface.xMax = place.xMax;
		surface.zMax = place.zMax;
		surface.textureXMin = r.xMin;   // the record's own rectangle, which the texture is laid over (AvPxWater_Draw)
		surface.textureZMin = r.zMin;
		surface.textureXMax = r.xMax;
		surface.textureZMax = r.zMax;
		surface.y = r.y;
		surface.textureRepeat = r.repeat;
		surface.texture = image;
		surface.square = r.square;             // the record's quad_size, 500 by default (AvPxRules::kWaterSquare): held from 100 to 1000 by the rules
		surface.rippleSpread = r.spread;       // its rings and its waves, in percents of stock's, 100 by default: held from 25 to 400 by the rules
		surface.rippleFade = r.fade;
		surface.swellSpeed = r.swell;
		surface.height = r.height;             // its waves and rings' height, version 3's, 100 by default, held the same way (added 2026-12-04 for the AvP port)
		surface.floorDepth = r.floorDepth;     // its floor, layout 4's, 800 units by default, held from 1 to 2^24 (added 2026-12-05 for the AvP port)
		surface.sharpness = r.sharpness;       // its shape, layout 5's: 100% and none by default, held by the rules (added 2026-12-05 for the AvP port)
		surface.ringEdge = r.ringEdge;
		surface.windDirection = r.windDirection;   // its wind, layout 6's: none by default, held real by the rules (added 2026-12-05 for the AvP port)
		surface.windStrength = r.windStrength;
		surface.windSize = r.windSize;        // its sea's size, colour and view, layout 6's: the defaults by default, held real by the rules (added
		surface.colourFromPicture = r.colourFromPicture;   // 2026-12-05 for the AvP port)
		surface.colourFromBehind = r.colourFromBehind;
		surface.colourFromTint = r.colourFromTint;
		surface.tintRed = r.tintRed;
		surface.tintGreen = r.tintGreen;
		surface.tintBlue = r.tintBlue;
		surface.tintAmount = r.tintAmount;
		surface.viewDistance = r.viewDistance;
		surface.tilesX = surface.tilesZ = 0;   // set once every record is read
		AvPxWaterSurfaceCount++;

		// its colour and view, layout 6's, for the log: only when they aren't the defaults, so a level without them logs as before (added 2026-12-05
		// for the AvP port). The light on it always counts
		std::string colour;

		if (!r.colourFromPicture || !r.colourFromBehind || !r.colourFromTint || r.tintRed != AvPxRules::kWaterTintRed || r.tintGreen != AvPxRules::kWaterTintGreen
		    || r.tintBlue != AvPxRules::kWaterTintBlue || r.tintAmount != AvPxRules::kWaterTintAmount || r.viewDistance != AvPxRules::kWaterViewDistance)
		{
			colour = std::string(", its colour from the light") + (r.colourFromPicture ? " + its picture" : "") + (r.colourFromBehind ? " + what is behind it" : "")
			         + (r.colourFromTint ? " + the tint" : "") + ", its tint " + std::to_string(r.tintRed) + " " + std::to_string(r.tintGreen) + " "
			         + std::to_string(r.tintBlue) + " at " + std::to_string(r.tintAmount) + "%, seen into for " + std::to_string(r.viewDistance) + " units";
		}

		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): x " + std::to_string(place.xMin)
		          + ".." + std::to_string(place.xMax) + ", z " + std::to_string(place.zMin) + ".." + std::to_string(place.zMax) + ", y " + std::to_string(r.y)
		          + (r.stock ? ", AvPx's stock water " + std::to_string(r.stock) + " \"" : ", the level's texture \"") + texture + "\" (image " + std::to_string(image) + ") repeating every "
		          + (r.repeat ? std::to_string(r.repeat) : std::string("surface")) + ", in " + std::to_string(surface.modules.size()) + " module(s)"
		          + (r.square != AvPxRules::kWaterSquare || r.spread != 100 || r.fade != 100 || r.swell != 100 || r.height != 100
		              || r.floorDepth != AvPxRules::kWaterFloorDepth || r.sharpness != 100 || r.ringEdge != 0
		                 ? ", squares of " + std::to_string(r.square) + " units, its rings spreading at " + std::to_string(r.spread) + "% and fading at "
		                   + std::to_string(r.fade) + "% of stock's, its waves at " + std::to_string(r.swell) + "%"
		                   + ", its waves and rings " + std::to_string(r.height) + "% as high, its troughs stopping "
		                   + std::to_string(r.floorDepth) + " units below it, their sine to " + std::to_string(r.sharpness) + "% and its rings' edges eased "
		                   + std::to_string(r.ringEdge) + "%"
		                 : std::string())
		          + (r.windStrength ? ", its wind blowing toward " + std::to_string(r.windDirection) + " degrees at strength " + std::to_string(r.windStrength)
		                              + (r.windSize ? ", its sea's size " + std::to_string(r.windSize) : std::string())
		                            : std::string())   // its wind, layout 6's: only when it has one, so a level without wind logs as before (added 2026-12-05)
		          + colour);

		// a version 2 number past its bounds, held at the bound: the record is kept, and the log says so (added 2026-12-04 for the AvP port); and
		// layout 6's sea size, colour and view that can't be real, the same way (modified 2026-12-05 for the AvP port)
		if (!r.held.empty())
		{
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + r.held + "; kept");
		}

		// a layout 6 wind that can't be real: no wind, the record kept, and the log says so (added 2026-12-05 for the AvP port)
		if (!r.windWhy.empty())
		{
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + r.windWhy + "; kept");
		}
	}
}

void AvPxWater_ReleasePictures()
{
	AvPxStockWater_Release();
}

// A LEVEL'S OWN SUN (level_sky.h; added 2026-12-06 for the AvP port). The launch words that took, as winmain.cpp read them: a level's own
// choice that one of them sets too is left unused
static std::vector<std::string> launchWordsTaken;

void LevelSky_LaunchWordTook(const char *word)
{
	if (word && word[0])
	{
		launchWordsTaken.push_back(word);
	}
}

const std::vector<std::string> &LevelSky_LaunchWordsTaken()
{
	return launchWordsTaken;
}

// The level's AVPXSUNS record, as SunSettings::Read gave it, until it is put on once every record is read
static SunSettings::Settings levelSun;
static bool levelWeatherRead = false;   // the level's AVPXWTHR was read (TakeWeather)
static bool levelFloodRead = false;     // the level's AVPXFLOD was read (TakeFlood)
static bool levelSunRead = false;

// An AVPXSUNS record: read by SunSettings::Read alone, which takes its bytes as hostile and holds every choice real (a bad one takes its
// default, and is counted). A level has one: a second is left out, and so is one Read refuses whole
// AVPXWTHR, the level's weather (weather_settings.h; added 2026-12-22 for the AvP port, the rain and snow proof of concept): the first record the reader reads becomes the level's own ask
// (avpx_weather_ask.h); a second is left out. A launch word of the game (-renderweather=) overrides it. Every module of the level gets it (AddEveryModuleToTheWeather)
static void TakeWeather(char const *file, int record, char const *body, int bytes)
{
	std::string const what = "AVPXWTHR, the level's weather";

	if (levelWeatherRead)
	{
		LeftOut(file, record, what, "a level has one weather, and it was read already");
		return;
	}

	WeatherSettings::Settings read;
	WeatherSettings::Reading const reading = WeatherSettings::Read(reinterpret_cast<const unsigned char *>(body), bytes, &read);

	if (!reading.read)
	{
		LeftOut(file, record, what, reading.why);
		return;
	}

	AvPxWeatherAsk &ask = AvPxWeather_LevelToSet();

	ask = AvPxWeatherAsk();
	ask.kind = read.kind == WeatherSettings::kRain ? AvPxWeatherAsk::Rain : (read.kind == WeatherSettings::kSnow ? AvPxWeatherAsk::Snow : AvPxWeatherAsk::None);
	ask.buildUp = read.buildUp;
	ask.density = read.density;
	ask.crystalShare = read.crystalShare;
	levelWeatherRead = true;
	LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): read, " + (read.kind == WeatherSettings::kSnow ? "snow" : (read.kind == WeatherSettings::kRain ? "rain" : "none"))
	          + " on every module, build-up x" + std::to_string(read.buildUp) + ", " + std::to_string(read.crystalShare) + " in every hundred flakes single crystals, " + std::to_string(reading.fellBack)
	          + " of its choices took their default" + (reading.fellBack ? std::string(" (the first: ") + reading.firstBad + ")" : std::string()));
}

// AVPXFLOD, the level's flood and snow settings (flood_settings.h; added 2026-12-27 for the AvP port): the first record the reader reads is the level's own; a second is left out, and
// so is one the reader refuses whole. Each of its fields that is not -1 is put on the game as its launch word puts it (flood_apply.h Apply), no -dev needed; a word that was taken
// wins for its own field; the level's end gives them back (AvPxData_ForgetLevel)
static void TakeFlood(char const *file, int record, char const *body, int bytes)
{
	std::string const what = "AVPXFLOD, the level's flood and snow settings";

	if (levelFloodRead)
	{
		LeftOut(file, record, what, "a level has one flood and snow record, and it was read already");
		return;
	}

	FloodSettings::Settings read;
	FloodSettings::Reading const reading = FloodSettings::Read(reinterpret_cast<const unsigned char *>(body), bytes, &read);

	if (!reading.read)
	{
		LeftOut(file, record, what, reading.why);
		return;
	}

	int const set = FloodApply::Apply(read);

	levelFloodRead = true;
	LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): read, " + (read.material == kAvPxCardMaterialWater ? "water" : "snow") + " as the card's material, "
	          + std::to_string(set) + " of its settings put on the game (the rest are the game's own, or a launch word's), " + std::to_string(reading.fellBack) + " of its fields took the game's own"
	          + (reading.fellBack ? std::string(" (the first: ") + reading.firstBad + ")" : std::string()));
}

// AVPXTAPS, the level's water sources and drains (water_tap_record.h; added 2026-12-27 for the AvP port): one item a tap, born packed. Each item is read as hostile
// bytes and held to the level's own rules (WaterTapRecord::Take: at most 64 sources and 64 drains, one id a tap); one that fails is left out, in words, and counted.
// They are made the flood's asks once every record is read and the level's modules stand (PutOnTheLevelsTaps)
static WaterTapRecord::Level levelTaps;
static std::vector<int> levelTapRecords, levelTapItems;   // each kept tap's record and item, for the log's words

static std::string TapWhat(int item)
{
	return "AVPXTAPS, a water source or drain" + (item ? ", item " + std::to_string(item) : std::string());
}

static void TakeTap(char const *file, int record, int item, char const *body, int bytes)
{
	std::string why;

	if (!WaterTapRecord::Take(&levelTaps, reinterpret_cast<const unsigned char *>(body), bytes, &why))
	{
		LeftOut(file, record, TapWhat(item), why);
		return;
	}

	levelTapRecords.push_back(record);
	levelTapItems.push_back(item);
}

// THE LEVEL'S TAPS PUT ON, once every record is read: each one on at the start made an ask of the flood (AvPxWaterTaps::FromTap) at the level's scale and inside the
// level's box (its real modules' world boxes together, as AddEveryModuleToTheWeather takes each), added to what the launch words asked (AvPxWaterTaps::AllAsked).
// One that is off at the start pours nothing (nothing turns a tap on yet: switches come later), and the log says so. One line a tap, and one for the level
static void PutOnTheLevelsTaps(char const *file)
{
	AvPxWaterTaps::LevelAsked().clear();

	if (levelTaps.taps.empty() && levelTaps.leftOut == 0)
	{
		return;
	}

	double least[3] = { 0.0, 0.0, 0.0 }, most[3] = { 0.0, 0.0, 0.0 };
	bool haveBox = false;
	MODULE **const modules = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;

	for (int place = 1; modules && modules[0] && modules[place]; place++)   // place 0 is the infinite module
	{
		MODULE const *const module = modules[place];

		if (module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
		{
			continue;
		}

		double const low[3] = { (double)module->m_world.vx + module->m_minx, (double)module->m_world.vy + module->m_miny, (double)module->m_world.vz + module->m_minz };
		double const high[3] = { (double)module->m_world.vx + module->m_maxx, (double)module->m_world.vy + module->m_maxy, (double)module->m_world.vz + module->m_maxz };

		for (int k = 0; k < 3; k++)
		{
			least[k] = haveBox ? std::min(least[k], low[k]) : low[k];
			most[k] = haveBox ? std::max(most[k], high[k]) : high[k];
		}

		haveBox = true;
	}

	int asked = 0, off = 0, refused = 0;

	for (size_t i = 0; i < levelTaps.taps.size(); i++)
	{
		WaterTapRecord::Tap const &tap = levelTaps.taps[i];
		int const record = i < levelTapRecords.size() ? levelTapRecords[i] : 0;
		std::string const what = TapWhat(i < levelTapItems.size() ? levelTapItems[i] : 0);
		bool const drain = tap.kind == WaterTapRecord::kDrain;
		std::string const named = std::string(drain ? "the drain" : "the source") + " with id " + std::to_string(tap.id) + (tap.name.empty() ? std::string() : " \"" + tap.name + "\"");

		if (!tap.onAtStart)
		{
			off++;
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + named + " is off at the start, so it "
			          + (drain ? "drains" : "pours") + " nothing (nothing turns a tap on yet)");
			continue;
		}

		AvPxWaterTaps::Ask ask;
		std::string why = haveBox ? std::string() : "the level has no module with a box";

		if (haveBox && AvPxWaterTaps::FromTap(tap, local_scale, least, most, &ask, &why))
		{
			AvPxWaterTaps::LevelAsked().push_back(ask);
			asked++;
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): read, " + named + " at " + std::to_string((long long)ask.x) + ", "
			          + std::to_string((long long)ask.y) + ", " + std::to_string((long long)ask.z) + " (y grows down), " + std::to_string(ask.litres) + " litres a second" + (drain ? " at most" : "")
			          + (ask.shape == AvPxWaterTaps::kRound ? ", a circle of radius " + std::to_string((long long)ask.radius) + " mm"
			                                                : ", a rectangle of " + std::to_string((long long)(2.0 * ask.halfX)) + " by " + std::to_string((long long)(2.0 * ask.halfZ)) + " mm"));
			continue;
		}

		refused++;
		LeftOut(file, record, what, named + ": " + why);
	}

	LogString("AvPx data, " + std::string(file) + ": " + std::to_string(levelTaps.sources) + " water sources and " + std::to_string(levelTaps.drains) + " water drains read ("
	          + std::to_string(levelTaps.leftOut) + " left out as they were read); " + std::to_string(asked) + " asked of the flood, " + std::to_string(off) + " off at the start, "
	          + std::to_string(refused) + " left out at the level's scale and box");
}

static void TakeSun(char const *file, int record, char const *body, int bytes)
{
	std::string const what = "AVPXSUNS, the level's own sun";

	if (levelSunRead)
	{
		LeftOut(file, record, what, "a level has one sun of its own, and it was read already");
		return;
	}

	SunSettings::Settings read;
	SunSettings::Reading const reading = SunSettings::Read(body, bytes, &read);

	if (!reading.read)
	{
		LeftOut(file, record, what, reading.why);
		return;
	}

	levelSun = read;
	levelSunRead = true;
	LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): read, " + std::to_string(reading.fellBack)
			  + " of its choices took their default" + (reading.fellBack ? std::string(" (the first: ") + reading.firstBad + ")" : std::string()));
}

// The level's own sun put on, once every record is read (level_sky.h, PlanFor): the sky as it is kept first (SunLight_KeepSky), to be
// given back at the next load, then each choice through the sun's own setters, and one line in the log
static void PutOnTheLevelsSun(char const *file)
{
	if (!levelSunRead)
	{
		return;
	}

	LevelSky::Plan const plan = LevelSky::PlanFor(levelSun, LevelSky_LaunchWordsTaken(), SunLight_Now(), SunLight_SkyLeft(), SunLight_ShowRuns());

	if (!plan.putOn)
	{
		LogString("AvPx data, " + std::string(file) + ": the level's own sun isn't put on: " + plan.why);
		return;
	}

	SunLight_KeepSky();

	// a day or a show from before stopped first, so the sun stands where the level puts it (stopping leaves it where the day had brought it)
	if (plan.pathSet)
	{
		SunLight_RunDay(0.0f, plan.latitude, 0);
	}

	// a pulsar's turns and a black hole: a star is one or the other, or neither
	if (plan.starSet)
	{
		SunLight_SetHole(plan.hole);
		SunLight_SetPulsar(plan.hole ? 0 : plan.pulsarTurns);
	}

	SunSums::Sun sun = SunLight_Now();

	if (plan.starSet)
	{
		sun.red = plan.red;
		sun.green = plan.green;
		sun.blue = plan.blue;
	}

	if (plan.strengthSet)
	{
		sun.strength = plan.strength;
	}

	if (plan.pathSet)
	{
		sun.direction = plan.direction;
		sun.height = plan.height;
	}

	SunLight_Set(sun);

	if (plan.pathSet && plan.dayRuns)
	{
		SunLight_RunDay(plan.daySeconds, plan.latitude, plan.startMinutes);
	}

	if (plan.skyLeftSet)
	{
		SunLight_SetSkyLeft(plan.skyLeft);
	}

	if (plan.airSet)
	{
		SunLight_SetAir(plan.air);
	}

	if (plan.thicknessSet)
	{
		SunLight_SetLattice(plan.thickness);
	}

	if (plan.mirrorSet)
	{
		SunLight_SetLatticeMirror(plan.mirror);
	}

	if (plan.dotsSet)
	{
		SunLight_SetDots(plan.dots);
	}

	if (plan.banksSet)
	{
		SunLight_SetBanksLook(plan.banks);
	}

	if (plan.jetsSet)
	{
		SunLight_SetJetsLook(plan.jets);
	}

	if (plan.labelSet)
	{
		SunLight_ShowLabel(plan.label);
	}

	LogString("AvPx data, " + std::string(file) + ": the level's own sun is on: " + SunSettings::StarWords(levelSun.star) + ", strength " + std::to_string(sun.strength)
			  + ", " + SunSettings::AirWords(levelSun.air) + ", " + SunSettings::PathWords(levelSun.path) + (plan.night ? " (an hour with the sun down: night, no sun)" : "")
			  + (plan.overridden.empty() ? std::string() : "; the launch words keep " + plan.overridden)
			  + (plan.notDrawn.empty() ? std::string() : "; not drawn yet: " + plan.notDrawn));
}

// A LEVEL'S STAR SYSTEM (star_system.h; a proof, added 2026-12-08 for the AvP port). The level's AVPXSYST record, as StarSystem::Read gave it,
// until it is put on once every record is read
static StarSystem::System levelSystem;
static bool levelSystemRead = false;

// An AVPXSYST record: read by StarSystem::Read alone, which takes its bytes as hostile and leaves the whole record out at the first rule it
// breaks, with that rule's words. A level has one: a second is left out
static void TakeSystem(char const *file, int record, char const *body, int bytes)
{
	std::string const what = "AVPXSYST, the level's star system";

	if (levelSystemRead)
	{
		LeftOut(file, record, what, "a level has one star system, and it was read already");
		return;
	}

	// AN OLDER LAYOUT (1 or 2; layout 3 from 2026-12-08) is updated first (StarSystem::Update, the only place older layouts are known), then read as
	// any record is. One that can't be updated is left out, with its words
	static unsigned char updated[StarSystem::kMostBytes];
	char const *readFrom = body;
	int readBytes = bytes;

	if (body && bytes >= 4 && ((uint32_t)StarSystem::NumberAt(reinterpret_cast<const unsigned char *>(body), 0) & 0xFFFFu) < (uint32_t)StarSystem::kLayout)
	{
		StarSystem::Updating const updating = StarSystem::Update(reinterpret_cast<const unsigned char *>(body), bytes, updated, (int)sizeof(updated));

		if (!updating.done)
		{
			LeftOut(file, record, what, std::string("an older layout that can't be updated: ") + updating.why);
			return;
		}

		readFrom = reinterpret_cast<char const *>(updated);
		readBytes = updating.bytes;
		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): layout " + std::to_string(updating.fromLayout)
				  + ", updated to layout " + std::to_string(StarSystem::kLayout) + " as it is read");
	}

	StarSystem::Reading const reading = StarSystem::Read(readFrom, readBytes, &levelSystem);

	if (!reading.read)
	{
		LeftOut(file, record, what, reading.why);
		return;
	}

	levelSystemRead = true;
	LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): read, \"" + levelSystem.name + "\", "
			  + std::to_string(levelSystem.count) + " bodies, the map on \"" + levelSystem.bodies[levelSystem.standsOn].name + "\""
			  + (reading.leftOut ? ", " + std::to_string(reading.leftOut) + " of a kind this AvPx doesn't know left out of the sky" : std::string()));

	for (int which = 0; which < levelSystem.count; which++)
	{
		StarSystem::Body const &one = levelSystem.bodies[which];

		if (one.used && !StarSystem::NoRing(one.ring))
		{
			LogString("AvPx data, " + std::string(file) + ": \"" + one.name + "\" has a ring" + (one.kind == StarSystem::kPlanet ? "" : ": only a planet's is drawn, so it is not"));
		}
	}
}

// A LEVEL'S OWN BLACK HOLE FOLDED INTO ITS STAR SYSTEM (2026-12-08; star_system.h FoldTheHole). Before layout 3 a system's sun was made a black hole
// by the level's own sun record (its star BLACK HOLE); now the hole is a body kind, so the system's sun becomes a body of kind kBlackHole and the sun
// record's star field becomes the default (kOurSun). Its hole fields (the ring's tilt, the gas's turns, how strongly it bends) stay: they shape the
// hole's look, and a body has no numbers of its own for them. The folded system is judged by the reader again, as every system the game takes. When
// it can't be folded (no clear sun, or a sun going round a body), the system is left out, with its words: the map plays as one without a system,
// its own sun record (the black hole) driving the sky as before. Before the sun and the system are put on
static void FoldTheLevelsHole(char const *file)
{
	if (!levelSystemRead || !levelSunRead || levelSun.star != SunSettings::kBlackHole)
	{
		return;
	}

	StarSystem::System folded = levelSystem;
	std::string why = StarSystem::FoldTheHole(&folded);

	// the hole's gas's colour, as the sun record gives it while its star is BLACK HOLE (LevelSky::PlanFor), is the hole body's colour from now on
	// (a black hole's colour in a system is its gas's: star_system.h kBlackHole); only then is the record's star made the default
	LevelSky::Plan const gas = LevelSky::PlanFor(levelSun, LevelSky_LaunchWordsTaken(), SunLight_Now(), SunLight_SkyLeft(), SunLight_ShowRuns());
	int const hole = StarSystem::SunOf(folded);

	if (why.empty() && gas.starSet && hole >= 0)
	{
		folded.bodies[hole].red = gas.red;
		folded.bodies[hole].green = gas.green;
		folded.bodies[hole].blue = gas.blue;
	}
	static unsigned char again[StarSystem::kMostBytes];
	StarSystem::System checked = {};

	if (why.empty())
	{
		int const wrote = StarSystem::Write(folded, again, (int)sizeof(again));
		StarSystem::Reading const reading = StarSystem::Read(again, wrote, &checked);

		why = (wrote > 0 && reading.read) ? std::string() : std::string(reading.why);
	}

	if (!why.empty())
	{
		levelSystemRead = false;
		LogString("AvPx data, " + std::string(file) + ": its star system is left out: the level's own black hole can't be its sun: " + why);
		return;
	}

	levelSystem = checked;
	levelSun.star = SunSettings::kOurSun;
	LogString("AvPx data, " + std::string(file) + ": the level's own black hole is its star system's sun now, \""
			  + std::string(levelSystem.bodies[StarSystem::SunOf(levelSystem)].name) + "\" (the sun record's star the default, its hole's look kept)");
}

// The level's star system put on, after its own sun (PutOnTheLevelsSun): the sky as it is kept first (SunLight_KeepSky; only the first keep
// after the last level's sky was given back counts, so a level with its own sun too keeps the sky from before both), then a sun put up if
// none is on (the human sun's strength: the system says where its star stands and what colour it is, not how strong its light is), and
// then the system, which from now on says where the sun stands (sun_light.cpp, THE STAR SYSTEM)
static void PutOnTheLevelsSystem(char const *file)
{
	if (!levelSystemRead)
	{
		return;
	}

	SunLight_KeepSky();

	if (!SunLight_IsOn())
	{
		SunLight_Set(SunSums::HumanSun());
	}

	SunLight_SetSystem(&levelSystem);
	LogString("AvPx data, " + std::string(file) + ": the level's star system is on: \"" + levelSystem.name + "\", its sun \""
			  + levelSystem.bodies[StarSystem::SunOf(levelSystem)].name + "\", one system hour lasting " + std::to_string(levelSystem.pace) + " ms");

	// A TURN SPED UP IS SAID, never hidden (star_system.h, A BODY'S REAL TURN): once, as the level starts, for every body that goes round
	// faster than Kepler's law has it, and once when a layout-1 record says nothing of it
	bool notSaid = false;

	for (int which = 0; which < levelSystem.count; which++)
	{
		StarSystem::Body const &one = levelSystem.bodies[which];
		double const speedUp = StarSystem::SpeedUp(one);

		if (!one.used || one.closest == 0)
		{
			continue;
		}

		if (speedUp == 0.0)
		{
			notSaid = true;
			continue;
		}

		if (speedUp > 1.0)
		{
			char said[200] = { 0 };

			_snprintf(said, sizeof(said) - 1, "\" goes round %.2f times faster than real (Kepler's law: %.2f hours a turn; set: %.2f)", speedUp,
				StarSystem::RealTurnHours(one), (double)one.turn / 100.0);
			LogString("AvPx data, " + std::string(file) + ": the level's star system: \"" + one.name + said);
		}
	}

	if (notSaid)
	{
		LogString("AvPx data, " + std::string(file) + ": the level's star system: how fast its bodies go round against Kepler's law is not said "
				  "(a layout-1 record)");
	}
}

// A LEVEL'S SHIPS IN THE SKY (ship_record.h; added 2026-12-14 for the AvP port): each AVPXSHIP record, as ShipRecord::Read gave it,
// kept within the level's limits; then, once the star system is on, each ship held to the body it orbits
static std::vector<ShipRecord::Ship> levelShips;
static std::vector<int> levelShipRecords;   // each kept ship's record number, for the log
static long long levelShipBytes = 0, levelShipTriangles = 0;
static char const *const kShipWhat = "AVPXSHIP, a ship in the sky";

static void ForgetTheShips()
{
	std::vector<ShipRecord::Ship>().swap(levelShips);
	levelShipRecords.clear();
	levelShipBytes = 0;
	levelShipTriangles = 0;
	SunLight_ShipsChanged();   // the card's copy goes too (only here and at a read again: putting the system on again keeps it)
}

// An AVPXSHIP record: read by ShipRecord::Read alone, which takes its bytes as hostile; a ship past the level's limits is left out
static void TakeShip(char const *file, int record, char const *body, int bytes)
{
	if ((int)levelShips.size() >= ShipRecord::kMostShips)
	{
		LeftOut(file, record, kShipWhat, "a level has at most " + std::to_string(ShipRecord::kMostShips) + " ships in its sky");
		return;
	}

	ShipRecord::Ship ship = {};
	ShipRecord::Reading const reading = ShipRecord::Read(body, bytes, &ship);

	if (!reading.read)
	{
		LeftOut(file, record, kShipWhat, reading.why);
		return;
	}

	long long const triangles = (long long)ship.corners.size() / 3;

	if (levelShipBytes + bytes > ShipRecord::kMostAllBytes || levelShipTriangles + triangles > ShipRecord::kMostAllTriangles)
	{
		LeftOut(file, record, kShipWhat, "with it the level's ships would be past " + std::to_string(ShipRecord::kMostAllBytes) + " bytes or "
			+ std::to_string(ShipRecord::kMostAllTriangles) + " triangles together");
		return;
	}

	levelShipBytes += bytes;
	levelShipTriangles += triangles;
	LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + kShipWhat + "): read, \"" + ship.name + "\", "
		+ std::to_string(ship.points.size() / 3) + " points, " + std::to_string(triangles) + " triangles, picture " + std::to_string(ship.width)
		+ " x " + std::to_string(ship.height));
	// ONE HOME SHIP AT MOST (ship_record.h HomeIndex): a second ship marked as the home is read as not the home, and the log says so
	if (ship.home == 1 && ShipRecord::HomeIndex(levelShips) >= 0)
	{
		ship.home = 0;
		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + kShipWhat + "): \"" + ship.name + "\" is marked as the home, but another ship is: read as not the home");
	}

	levelShips.push_back(std::move(ship));
	levelShipRecords.push_back(record);
}

// Each ship held to the body it orbits, after the star system is on (PutOnTheLevelsSystem): one that no longer fits it is left out. The system
// is the one the ships are held to: the load's own, or (the level editor's read again of the ships) the one the sky holds, which the editor may
// have built itself; null for none
static void CheckTheShips(char const *file, StarSystem::System const *system)
{
	for (size_t i = 0; i < levelShips.size(); )
	{
		ShipRecord::Ship const &ship = levelShips[i];
		std::string why;

		if (!system)
		{
			why = "the level has no star system for it to be in";
		}
		else if (ship.parent >= system->count || !system->bodies[ship.parent].used
			|| strncmp(system->bodies[ship.parent].name, ship.parentName, StarSystem::kNameBytes) != 0)
		{
			why = std::string("the body it orbits, \"") + ship.parentName + "\", isn't at its place in the star system";
		}
		else if ((double)ship.closestKm <= (double)system->bodies[ship.parent].sizeKm / 2.0 + ShipRecord::RadiusMm(ship) / 1000000.0)
		{
			why = "its orbit doesn't clear the body it goes round";
		}

		if (why.empty())
		{
			LogString("AvPx data, " + std::string(file) + ": the ship \"" + ship.name + "\" goes round \"" + ship.parentName + "\"");
			i++;
			continue;
		}

		LeftOut(file, levelShipRecords[i], kShipWhat, why);
		levelShips.erase(levelShips.begin() + (std::ptrdiff_t)i);
		levelShipRecords.erase(levelShipRecords.begin() + (std::ptrdiff_t)i);
	}
}

std::vector<ShipRecord::Ship> const &AvPxData_Ships()
{
	return levelShips;
}

static void ShareTheFallsAndTiles(char const *file, bool withSounds);   // below: the falls' shares and the card's tiles, after the walk

// A LEVEL'S AVPX TABLES FORGOTTEN (avpx_data.h; added 2026-12-06 for the AvP port): at a level's end (Destroy_CurrentEnvironment), before
// anything they point at goes, and again at the start of every level's read. These are the steps AvPxData_ReadLevel began with, moved here.
// Until then they ran only at the next read, so the frames drawn before it (the next level's loading screen) found the old counts, and the
// look under the water read the old player's module, freed by then (the level editor crashed on every second level it opened)
void AvPxData_ForgetLevel()
{
	// the last level's own sky taken off, even when the next level can't be read: a level with no sky of its own plays with the sky as it
	// was before that one (sun_light.h, THE SKY A LEVEL CHOSE). A second time gives back nothing: the sky was given back already
	SunLight_GiveBackSky();
	levelSunRead = false;   // and the last level's own sun forgotten (TakeSun reads the next one's)
	levelWeatherRead = false;   // and its weather (TakeWeather reads the next one's)
	FloodApply::PutBack();      // and its flood and snow settings given back, the game's as they were before it (TakeFlood puts the next one's on)
	levelFloodRead = false;
	levelTaps = WaterTapRecord::Level();   // and its water sources and drains (TakeTap reads the next one's), taken off the flood
	levelTapRecords.clear();
	levelTapItems.clear();
	AvPxWaterTaps::LevelAsked().clear();
	AvPxWeather_LevelToSet() = AvPxWeatherAsk();
	levelSystemRead = false;   // and its star system (TakeSystem reads the next one's), taken off the sky
	ForgetTheShips();          // and its ships (TakeShip reads the next one's)
	SunLight_SetSystem(0);

	levelPictures.clear();   // the last level's (KeepLevelPictures keeps the next one's)
	levelFile = "the level";

	for (int i = 0; i < kAvPxWaterMostSurfaces; i++)
	{
		AvPxWaterSurfaces[i].modules.clear();
	}

	AvPxWaterSurfaceCount = 0;
	AvPxRainModuleCount = 0;
	AvPxRainModulesByRecord = 0;
	AvPxRain_ForgetDrops(0);   // the last level's pool let go of, even when the next level has no AVPXDATA

	for (int i = 0; i < kAvPxFallMost; i++)
	{
		AvPxFalls[i].modules.clear();
	}

	AvPxFallCount = 0;
	rideIndices.clear();   // the last level's AVPXRIDE records (each track object's carriesRiders comes from its own level's list, FALSE unless kept)
	parentLinks.clear();   // and its Set Parent links (AVPXPRNT), here and in avpx_parent
	parentsKept.clear();
	AvPxParent_Forget();

	// and what of them was on screen: the frame's marks are set only by a level's HUD pass, so the next level's surfaces and falls would meet
	// the last level's marks in the frames before its own first pass (d3d_render.cpp)
	AvPxWater_ForgetMarks();
	AvPxFall_ForgetSpray();   // the falls' marks, with their spray and ripples, as a read does once its falls are in
}

// THE WEATHER ON EVERY MODULE (-renderweather=rain|snow, the rain and snow proof of concept; added 2026-12-22 for the AvP port, avpx_weather_ask.h). When the run asked for weather,
// every real module of the level that has no AVPXRAIN record of its own is added to AvPxRainModules after the records the level has, in the module array's order (its place - 1 as
// its index), at the rain's own box (the module's world box), the density the run asked for (-renderweatherdensity=; 1000 flakes or 150 drops for each 100 square metres of open sky when it did not) and stock's drift (windLean -1). A module whose box is empty or past the reader's
// bounds (each side more than 0, every number within +-2^24: Tao 3) is left out and the count says so. The roof maps, the drops' shares and the drawing all read AvPxRainModules,
// so they follow: the weather falls on every module's open cells and never under a roof.
static void AddEveryModuleToTheWeather(char const *file)
{
	if (AvPxWeather_Ask().kind == AvPxWeatherAsk::None)
	{
		return;
	}

	MODULE **const modules = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;

	if (!modules)
	{
		LogString("AvPx weather, " + std::string(file) + ": the level has no module list, so no module has weather");
		return;
	}

	int count = 0;

	while (modules[count])
	{
		count++;
	}

	int added = 0;
	int already = 0;
	int left = 0;
	long long const bound = 1LL << 24;

	for (int place = 1; place < count && AvPxRainModuleCount < kAvPxRainMostModules; place++)   // place 0 is the infinite module
	{
		MODULE const *const module = modules[place];

		if (!module || module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
		{
			continue;
		}

		bool have = false;

		for (int i = 0; i < AvPxRainModuleCount && !have; i++)
		{
			have = AvPxRainModules[i].module == module;
		}

		if (have)
		{
			already++;
			continue;
		}

		long long const low[3] = { (long long)module->m_world.vx + module->m_minx, (long long)module->m_world.vy + module->m_miny, (long long)module->m_world.vz + module->m_minz };
		long long const high[3] = { (long long)module->m_world.vx + module->m_maxx, (long long)module->m_world.vy + module->m_maxy, (long long)module->m_world.vz + module->m_maxz };
		bool real = true;

		for (int k = 0; k < 3; k++)
		{
			real = real && low[k] >= -bound && high[k] <= bound && high[k] > low[k];
		}

		if (!real)
		{
			left++;
			continue;
		}

		AvPxRainModule &kept = AvPxRainModules[AvPxRainModuleCount];
		kept.module = module;
		kept.index = place - 1;
		kept.xMin = (int)low[0];
		kept.yMin = (int)low[1];
		kept.zMin = (int)low[2];
		kept.xMax = (int)high[0];
		kept.yMax = (int)high[1];
		kept.zMax = (int)high[2];
		kept.intensity = AvPxWeather_DensityPer100(AvPxWeather_Ask()) * 100;   // drops or flakes for each 100 square metres of open sky, in hundredths (a version 2 record's): 1 to 1000 a hundred, so 100 to 100000
		kept.windDirection = 0;
		kept.windLean = -1;       // stock's drift
		kept.firstDrop = kept.drops = 0;
		AvPxRainModuleCount++;
		added++;
	}

	LogString("AvPx weather, " + std::string(file) + ": " + (AvPxWeather_Ask().kind == AvPxWeatherAsk::Snow ? "snow" : "rain") + " on every module: " + std::to_string(added) + " modules added to the "
	          + std::to_string(already) + " the level's records gave" + (left ? ", " + std::to_string(left) + " left out (a box that is empty or past the reader's bounds)" : std::string()));
}

void AvPxData_ReadLevel(RIFFHANDLE level)
{
	// the last level's tables forgotten first, even when this level can't be read. A level's end forgot them already; a read with no end
	// before it (the game's first level) needs this one
	AvPxData_ForgetLevel();

	// THE POSITIVE CONTROL: one line every time this runs, so a level with no line shows the reader never ran
	if (level == INVALID_RIFFHANDLE || !level->fc)
	{
		LogString(std::string("AvPx data: no level file to read (") + (level == INVALID_RIFFHANDLE ? "no handle" : "its file chunk is gone") + ")");
		return;
	}

	char const *const file = level->fc->filename ? level->fc->filename : "the level";
	levelFile = file;
	KeepLevelPictures(level);   // its pictures by name, kept for the level editor's read again (AvPxData_ReadWaterAgain) after its file goes
	List<Chunk *> found;
	level->fc->lookup_child("AVPXDATA", found);

	LogString("AvPx data, " + std::string(file) + ": at its top level " + std::to_string(level->fc->count_children("REBENVDT")) + " REBENVDT, "
	          + std::to_string(level->fc->count_children("RBOBJECT")) + " RBOBJECT, " + std::to_string(level->fc->count_children("AVPXDATA"))
	          + " AVPXDATA (" + std::to_string(found.size()) + " found)");
	int containers = 0;

	for (LIF<Chunk *> each(&found); !each.done(); each.next())
	{
		containers++;

		if (containers > 1)
		{
			LogString("AvPx data, " + std::string(file) + ": AVPXDATA number " + std::to_string(containers)
			          + ": a level has one; left out: the level plays without it");
			continue;
		}

		if (!each()->r_u_miscellaneous())
		{
			continue;   // only if something registered a reader for it: then this isn't the chunk this code reads
		}

		Miscellaneous_Chunk const *const ghost = (Miscellaneous_Chunk const *)each();

		// THE WALK, each record and its kind (avpx_data_rules.h AvPxRules::Walk: the loader's own size test, a version, a kind this AvPx reads). Its
		// bytes are no more than the file's size, which the loader has bounded
		for (AvPxRules::Found const &found : AvPxRules::Walk(ghost->data, (signed int)ghost->data_size))
		{
			switch (found.kind)
			{
				case 'W': TakeWater(file, found.record, found.version, found.body, found.bytes); break;
				case 'R': TakeRain(level, file, found.record, found.version, found.body, found.bytes); break;
				case 'F': TakeFall(file, found.record, found.version, found.body, found.bytes); break;
				case 'C': TakeRide(level, file, found.record, found.version, found.body, found.bytes); break;
				case 'S': TakeSun(file, found.record, found.body, found.bytes); break;
				case 'Y': TakeSystem(file, found.record, found.body, found.bytes); break;
				case 'H': TakeShip(file, found.record, found.body, found.bytes); break;
				case 'T': TakeWeather(file, found.record, found.body, found.bytes); break;
				case 'L': TakeFlood(file, found.record, found.body, found.bytes); break;
				case 'A': TakeTap(file, found.record, found.item, found.body, found.bytes); break;
				case 'P': TakeParent(level, file, found.record, found.item, found.version, found.body, found.bytes); break;
				default: LeftOut(file, found.record, found.what, found.why); break;
			}
		}
	}

	if (!rideIndices.empty())
	{
		LogString("AvPx data, " + std::string(file) + ": " + std::to_string(rideIndices.size()) + " track objects carry riders");
	}

	// SET PARENT, once every link is read: chains are allowed, but a loop and a chain past kParentMostDepth links are left out, whatever the order (ParentChainsWhy),
	// and the rest go to avpx_parent, which binds them once the game has made the level's objects (game.cpp)
	{
		std::vector<AvPxRules::ParentRecord> links;

		for (ParentKept const &one : parentsKept)
		{
			links.push_back(one.link);
		}

		std::vector<std::string> const chains = AvPxRules::ParentChainsWhy(links);
		int follow = 0;
		int once = 0;   // links with no parent, put once (AvP #430)

		for (size_t i = 0; i < parentsKept.size(); i++)
		{
			ParentKept const &one = parentsKept[i];
			std::string const what = "AVPXPRNT, a placed object that follows a track object, item " + std::to_string(one.item);

			if (!chains[i].empty())
			{
				LeftOut(file, one.record, what, AvPxRules::ParentNamed(one.link) + ": " + chains[i]);
			}
			else if (AvPxParent_Add(one.childId, one.parentId, one.place, one.turn, one.none, AvPxRules::ParentNamed(one.link)))
			{
				(one.none ? once : follow)++;
			}
		}

		if (follow)
		{
			LogString("AvPx data, " + std::string(file) + ": " + std::to_string(follow) + " placed objects follow a track object (Set Parent)");
		}

		if (once)
		{
			LogString("AvPx data, " + std::string(file) + ": " + std::to_string(once) + " placed objects with no parent are put once where their links store them");
		}
	}

	AvPxRainModulesByRecord = AvPxRainModuleCount;   // the modules the level's own records named: the ones added next are not theirs (module_lid.h)
	AddEveryModuleToTheWeather(file);   // -renderweather=: every module of the level, before the drops are shared out

	// The drops, shared out: each raining module gets its own intensity (version 1: Colony's density) for its x, z area, at least one drop, and
	// when the level would need more than AvPx's kAvPxRainMostDrops, one drop is kept for every module first and the rest shrinks alike by want
	// (RainDrops), so none goes without (kAvPxRainMostModules is far below the pool); a module with none would still say so. The pool is then made
	// for exactly the drops shared out
	std::vector<long long> areas;
	std::vector<int> intensities;

	for (int i = 0; i < AvPxRainModuleCount; i++)
	{
		AvPxRainModule const &rain = AvPxRainModules[i];

		areas.push_back((long long)(rain.xMax - rain.xMin) * (rain.zMax - rain.zMin));   // each side at most 2^25: at most 2^50
		intensities.push_back(rain.intensity);
	}

	std::vector<int> const shares = AvPxRules::RainDrops(areas, intensities, kAvPxRainMostDrops);
	int used = 0;

	for (int i = 0; i < AvPxRainModuleCount; i++)
	{
		AvPxRainModule &rain = AvPxRainModules[i];
		rain.firstDrop = used;
		rain.drops = shares[(size_t)i];
		used += rain.drops;

		// a version 2 module says its intensity, as drops per 100 square metres (244 is "2.44"); a version 1 module's line is as it always was
		std::string const hundredths = std::to_string(rain.intensity % 100);
		std::string const intensity = rain.intensity == 0 ? std::string()
		                              : ", at " + std::to_string(rain.intensity / 100) + "." + (hundredths.size() < 2 ? "0" : "") + hundredths + " drops per 100 square metres";

		LogString("AvPx data, " + std::string(file) + ": rain in module #" + std::to_string(rain.index) + " \"" + AvPxRules::Plain(rain.module->name ? rain.module->name : "", 64)
		          + "\": x " + std::to_string(rain.xMin) + ".." + std::to_string(rain.xMax) + ", y " + std::to_string(rain.yMin) + ".." + std::to_string(rain.yMax)
		          + ", z " + std::to_string(rain.zMin) + ".." + std::to_string(rain.zMax) + ", " + std::to_string(rain.drops) + " drops" + intensity
		          + (rain.windLean >= 0 ? ", wind toward " + std::to_string(rain.windDirection) + " degrees leaning " + std::to_string(rain.windLean) : std::string())
		          + (rain.drops == 0 ? " (AvPx's " + std::to_string(kAvPxRainMostDrops) + " are all taken: it stays dry)" : ""));
	}

	if (AvPxRainModuleCount)
	{
		LogString("AvPx data, " + std::string(file) + ": rain in " + std::to_string(AvPxRainModuleCount) + " modules, " + std::to_string(used) + " of AvPx's "
		          + std::to_string(kAvPxRainMostDrops) + " drops");
	}

	// the level's pool as shared above, by box; once the roof maps are made, d3d_render.cpp RainWorld_Make shares it out again per open sky and lays out
	// each module's stretch from that
	AvPxRain_ForgetDrops(used);

	ShareTheFallsAndTiles(file, true);
	PutOnTheLevelsTaps(file);   // the level's water sources and drains, asked of the flood once the modules stand

	// the level's own sun, if it has one (added 2026-12-06 for the AvP port), then its star system, if it has one (added 2026-12-08); a black hole the
	// sun record asked for, folded into the system first (layout 3)
	FoldTheLevelsHole(file);
	PutOnTheLevelsSun(file);
	PutOnTheLevelsSystem(file);
	CheckTheShips(file, levelSystemRead ? &levelSystem : nullptr);
}

// THE WATERFALLS' SHARES AND THE CARD'S TILES, once the water surfaces and the falls are read: at the load (AvPxData_ReadLevel, withSounds true:
// each fall's own placed sound is made too) and in the level editor's read again (AvPxData_ReadWaterAgain, withSounds false: the sounds the
// load made stay, and a fall made or moved in the editor gets its sound at the next load). Moved here from AvPxData_ReadLevel's end, unchanged
// but for that one test. Modified 2026-12-01 by Melanikus (Vasquez) for the AvP port
static void ShareTheFallsAndTiles(char const *file, bool withSounds)
{
	// The waterfalls: the AvPx water surface each foot lands in (the first whose height lies between the lip and the foot, under the lip),
	// and the spray drops shared out alike among the falls that spray, at most 300 each
	int sprayers = 0;

	for (int i = 0; i < AvPxFallCount; i++)
	{
		sprayers += AvPxFalls[i].spray ? 1 : 0;
	}

	int dropsUsed = 0;
	std::vector<AvPxRules::Surface> surfaces;

	for (int s = 0; s < AvPxWaterSurfaceCount; s++)
	{
		AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];
		AvPxRules::Surface const one = { surface.xMin, surface.zMin, surface.xMax, surface.zMax, surface.y };

		surfaces.push_back(one);
	}

	for (int i = 0; i < AvPxFallCount; i++)
	{
		AvPxFall &fall = AvPxFalls[i];

		fall.water = AvPxRules::FallFootWater(fall.along, fall.from, fall.to, fall.at, fall.topY, fall.bottomY, surfaces);
		fall.firstDrop = dropsUsed;
		fall.drops = AvPxRules::FallSprayDrops(fall.from, fall.to, fall.spray != 0, sprayers, kAvPxFallMostSprayDrops);
		dropsUsed += fall.drops;

		LogString("AvPx data, " + std::string(file) + ": waterfall " + std::to_string(i + 1) + ": " + std::to_string(fall.drops) + " spray drops, "
		          + (fall.water >= 0 ? "ripples on water surface " + std::to_string(fall.water + 1) + " at y " + std::to_string(AvPxWaterSurfaces[fall.water].y)
		                             : std::string("no AvPx water at its foot, so no ripples")));

		if (!withSounds)
		{
			continue;   // the level editor's read again: each fall's sound stays as the load made it (a second would be a second placed sound)
		}

		// ITS OWN SOUND (the owner: "Its own sound"): stock's waterfall sound, Fall's waterfl1.wav (fastfile Snd12.FFL), looping, at the middle
		// of the sheet, at full volume within half the sheet's size and 2 m, fading out 30 m further. It is a placed sound of the level's own
		// kind, made as setup_sounds makes theirs, so the game plays it, saves it and lets go of it as it does theirs. The name is a fixed one
		// of AvPx's, never one from the file
		LOADED_SOUND const *const sound = GetSound("Env/Fall/Waterfl1.wav");
		static char const kSoundName[] = "Waterfl1.wav";
		SOUND_TOOLS_TEMPLATE *const stt = sound ? (SOUND_TOOLS_TEMPLATE *)PoolAllocateMem(sizeof(SOUND_TOOLS_TEMPLATE)) : 0;
		char *const soundName = stt ? (char *)PoolAllocateMem(sizeof(kSoundName)) : 0;

		if (!soundName)
		{
			LogString("AvPx data, " + std::string(file) + ": waterfall " + std::to_string(i + 1) + ": no sound (the game's sound is off, or Fall's waterfl1.wav can't be loaded)");
			continue;
		}

		int const length = fall.to - fall.from, height = fall.bottomY - fall.topY;   // each at most 2^25 (the reader's bounds)
		int const middle = fall.from + length / 2, middleY = fall.topY + height / 2;

		stt->position = fall.along == 0 ? VECTORCH{ middle, middleY, fall.at } : VECTORCH{ fall.at, middleY, middle };
		stt->inner_range = (unsigned long)((length > height ? length : height) / 2) + 2000;
		stt->outer_range = stt->inner_range + 30000;
		stt->max_volume = 127;
		stt->pitch = 0;
		stt->playing = 1;
		stt->loop = 1;
		memcpy(soundName, kSoundName, sizeof(kSoundName));
		stt->sound_name = soundName;
		stt->sound_loaded = sound;

		// Its own name, and its number made from that name as Sound_Object_Chunk::CalculateID makes a level sound's
		std::string const objectName = "AvPx waterfall " + std::to_string(i + 1);
		char digest[16];
		static_assert(sizeof(ObjectID) <= sizeof(digest), "an object's number is made from the first bytes of the sum");
		md5_buffer(objectName.c_str(), (unsigned int)objectName.size(), digest);
		digest[7] = 0;
		ObjectID id;
		memcpy(&id, digest, sizeof(id));
		AddToBehaviourList(objectName.c_str(), id, I_BehaviourPlacedSound, (void *)stt, -1, 0, 0);

		LogString("AvPx data, " + std::string(file) + ": waterfall " + std::to_string(i + 1) + ": its sound, waterfl1.wav, at " + std::to_string(stt->position.vx) + " "
		          + std::to_string(stt->position.vy) + " " + std::to_string(stt->position.vz) + ", heard fully within " + std::to_string(stt->inner_range) + " and to "
		          + std::to_string(stt->outer_range));
	}

	AvPxFall_ForgetSpray();

	// The card's tiles (AvPxWater_DrawOnCard): every surface at its own squares (quad_size). One that would need more than kAvPxWaterMostTiles tiles (a
	// hostile file's) gets bigger squares, until it fits; and so does the level's water together (AvPxRules::WaterTilesInBudget: the surface with
	// the most tiles grows first). A surface is never left out for its size. Modified 2026-12-04 for the AvP port: the level's budget, as 64
	// surfaces could ask the card for 64 times kAvPxWaterMostTiles
	std::vector<AvPxRules::SurfaceTiles> tiles;

	for (int i = 0; i < AvPxWaterSurfaceCount; i++)
	{
		AvPxWaterSurface const &surface = AvPxWaterSurfaces[i];
		AvPxRules::SurfaceTiles one;

		one.width = surface.xMax - surface.xMin;   // each at most 2^25: the bounds above
		one.depth = surface.zMax - surface.zMin;
		AvPxRules::WaterTiles(one.width, one.depth, surface.square, kAvPxWaterTileSquares, kAvPxWaterMostTiles, &one.square, &one.tilesX, &one.tilesZ);
		tiles.push_back(one);
	}

	AvPxRules::WaterTilesInBudget(&tiles, kAvPxWaterTileSquares, kAvPxWaterMostTiles);

	for (int i = 0; i < AvPxWaterSurfaceCount; i++)
	{
		AvPxWaterSurface &surface = AvPxWaterSurfaces[i];
		AvPxRules::SurfaceTiles const &one = tiles[(size_t)i];

		surface.square = one.square;
		surface.tilesX = one.tilesX;
		surface.tilesZ = one.tilesZ;

		LogString("AvPx data, " + std::string(file) + ": water surface " + std::to_string(i + 1) + ": " + std::to_string(surface.tilesX) + " x "
		          + std::to_string(surface.tilesZ) + " tiles on the card, squares of " + std::to_string(surface.square) + " units"
		          + (one.grown ? " (grown, so that the level's water together is at most " + std::to_string(kAvPxWaterMostTiles) + " tiles)" : ""));

		WaterFloorBase(file, i + 1, surface);   // the floor's baked light at its tiles' corners, now that they are set (added 2026-12-05 for the AvP port)
		WaterTileModules(file, i + 1, surface);   // the modules under each tile, for the card's test (added 2026-12-05 for the AvP port)
	}
}

// THE LEVEL EDITOR'S READ AGAIN (avpx_data.h). The editor changes a level's water surfaces and waterfalls (Create, a drag, a picture, Ctrl+Z)
// in its own copy of the level, and AvPx's tables were read only at the load: so a surface made or changed wasn't drawn, or was drawn as it was,
// until the next load (Frost's proof, 2026-12-01: a surface made by Create drew 0 tiles). Here the tables are made again from the AVPXDATA the
// editor now holds (data, bytes: its records, in the file's order, as the level's chunk holds them), by the load's own readers and checks
// (AvPxRules::Walk, TakeWater, TakeFall), with the level's pictures kept at the load and its modules as they are in play. The rain stays as the
// load read it: its records name the level's objects, from the level's file, which is gone by now. Editor only: the game never calls it.
// Modified 2026-12-01 by Melanikus (Vasquez) for the AvP port
void AvPxData_ReadWaterAgain(char const *data, int bytes)
{
	for (int i = 0; i < kAvPxWaterMostSurfaces; i++)
	{
		AvPxWaterSurfaces[i].modules.clear();
	}

	AvPxWaterSurfaceCount = 0;

	for (int i = 0; i < kAvPxFallMost; i++)
	{
		AvPxFalls[i].modules.clear();
	}

	AvPxFallCount = 0;

	char const *const file = levelFile.c_str();

	// What its records make the game say goes in the game's log only up to the cap, as in a load (level_log.h FileLogCapHeld): the
	// editor reads them again at each edit, and a file can hold as many as it likes
	FileLogCapHeld const capped("reading again the AvPx data of " + levelFile);

	// THE WALK, as the load's (AvPxRules::Walk: each record's own size checked against what is left, a version, a kind this AvPx reads)
	if (data && bytes > 0)
	{
		for (AvPxRules::Found const &found : AvPxRules::Walk(data, bytes))
		{
			switch (found.kind)
			{
				case 'W': TakeWater(file, found.record, found.version, found.body, found.bytes); break;
				case 'F': TakeFall(file, found.record, found.version, found.body, found.bytes); break;
				case 'R': break;   // the rain stays as the load read it
				case 'C': break;   // and so do the track objects that carry riders: the game's objects are made already
				case 'S': break;   // and the level's own sun is AvPxData_ReadSkyAgain's
				case 'Y': break;   // and so is its star system
				case 'T': break;   // the level's weather is read at the load only (a level's end takes it off)
				case 'L': break;   // and so are its flood and snow settings
				case 'A': break;   // and so are its water sources and drains
				case 'H': break;   // and the ships are AvPxData_ReadShipsAgain's (they were said left out here, with no reason, until 2026-12-14)
				case 'P': break;   // and the Set Parent links stay as the load read them: the game's objects are made already
				default: LeftOut(file, found.record, found.what, found.why); break;
			}
		}
	}

	LogString("AvPx data, " + std::string(file) + ", read again for the level editor: " + std::to_string(AvPxWaterSurfaceCount) + " water surfaces, "
	          + std::to_string(AvPxFallCount) + " waterfalls (the rain as the load read it)");
	ShareTheFallsAndTiles(file, false);
}

// THE LEVEL EDITOR'S READ AGAIN OF THE LEVEL'S OWN SUN (avpx_data.h; added 2026-12-06 for the AvP port): the sun the level put on taken
// off, then its AVPXSUNS record read and put on as the load does (TakeSun, PutOnTheLevelsSun), from the bytes the editor now holds, which
// are trusted no more than a file's. A record the walk leaves out is said by AvPxData_ReadWaterAgain's walk, so not again here
void AvPxData_ReadSkyAgain(char const *data, int bytes)
{
	SunLight_GiveBackSky();
	levelSunRead = false;
	levelSystemRead = false;
	SunLight_SetSystem(0);
	ForgetTheShips();

	char const *const file = levelFile.c_str();

	// What its records make the game say goes in the game's log only up to the cap, as in a load and in AvPxData_ReadWaterAgain
	// (level_log.h FileLogCapHeld): the editor reads the sun again at each edit, and a file can hold as many sun records as it likes
	FileLogCapHeld const capped("reading again the AvPx sun of " + levelFile);

	if (data && bytes > 0)
	{
		for (AvPxRules::Found const &found : AvPxRules::Walk(data, bytes))
		{
			if (found.kind == 'S')
			{
				TakeSun(file, found.record, found.body, found.bytes);
			}
			else if (found.kind == 'Y')
			{
				TakeSystem(file, found.record, found.body, found.bytes);
			}
			else if (found.kind == 'H')
			{
				TakeShip(file, found.record, found.body, found.bytes);
			}
		}
	}

	LogString("AvPx data, " + std::string(file) + ", the sun read again for the level editor: " + (levelSunRead ? "the level's own" : "none of its own, the sky as it was before the level"));
	// the level's own black hole folded into its star system first, as the load does (added 2026-12-11 for the AvP port): without it the editor's game
	// view showed such a system unfolded, while the game plays it folded
	FoldTheLevelsHole(file);
	PutOnTheLevelsSun(file);
	PutOnTheLevelsSystem(file);
	CheckTheShips(file, levelSystemRead ? &levelSystem : nullptr);
}

// THE LEVEL EDITOR'S READ AGAIN OF THE LEVEL'S SHIPS (avpx_data.h; added 2026-12-14 for the AvP port): a ship added, turned, sized or taken
// out on Sky Map changes only its AVPXSHIP record, so only the ships are read again, the sky left running. A record the walk leaves out is
// said by AvPxData_ReadWaterAgain's walk, so not again here
void AvPxData_ReadShipsAgain(char const *data, int bytes)
{
	ForgetTheShips();

	char const *const file = levelFile.c_str();
	FileLogCapHeld const capped("reading again the AvPx ships of " + levelFile);

	if (data && bytes > 0)
	{
		for (AvPxRules::Found const &found : AvPxRules::Walk(data, bytes))
		{
			if (found.kind == 'H')
			{
				TakeShip(file, found.record, found.body, found.bytes);
			}
		}
	}

	// held to the system the sky has now, not to the one the load read: a system the editor built (a level that had none, or a changed one) is
	// on the sky, and its ships were all dropped as having no system until the level was loaded again (found 2026-12-14: Set home on a ship
	// in a system made from scratch drew the ground's sky until the mode was left and entered again)
	CheckTheShips(file, SunLight_SystemInUse());
	SunLight_ShipsChanged();
	LogString("AvPx data, " + std::string(file) + ", the ships read again for the level editor: " + std::to_string(levelShips.size()));
}

// A PICTURE THE LEVEL EDITOR ADDED TO THE LEVEL'S LIST (avpx_data.h). Kept after the load's own, in the order added; the first of a name wins, as LevelImage
// looks. Modified 2026-12-01 by Melanikus (Vasquez) for the AvP port
void AvPxData_KeepLevelPicture(char const *name, int image)
{
	if (!name || !name[0] || image < 0)
	{
		return;
	}

	for (std::pair<std::string, int> const &each : levelPictures)
	{
		if (!_stricmp(each.first.c_str(), name))
		{
			return;
		}
	}

	levelPictures.push_back({ name, image });
}
