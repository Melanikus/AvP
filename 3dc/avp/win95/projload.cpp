// AvP port by Barry Duncan.
// Modified 2026-11-18 by Melanikus (Frost) for the AvP port:
//   load_rif_bitmap: the level editor's Prefer .BMP over .RIM (R_SetEditorPreferBmp) tries the picture as a .bmp first; the game never sets it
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
#define DB_LEVEL 2

#include "3dc.h"
#include "plain_write.h"   // a file is written only through plain_write.h, never through a link (card 6, Tao 1)
#include "inline.h"
#include "module.h"
#include "list_tem.hpp"
#include "chunk_load.hpp"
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
#include "view_switches.h"
#include "hierarchy_chunk.hpp"
#include "animation_objects.hpp"
#include "sequences.h"
#include "chunk_fragments.hpp"
#include "hierplace.hpp"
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
#include "logString.h"
#include "surface_normals.h"
#include "shadow_reach.h"
#include "level_file_name.h"
#include "model_needs.h"
#include <string>
#include "avpx_data.h"   // AvPx's own data in a level, AVPXDATA (Frost 2026-11-29, a proof)
#include "bh_sounds.h"   // a waterfall's own sound is a placed sound of the level's own kind (SOUND_TOOLS_TEMPLATE)
#include "md5.h"         // and its number is made from its name, as the level's own sounds' are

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
// AIModuleArray or in the list of ways in beside it. The reader already refuses a level that would leave a module at -1 (a slave whose
// master isn't a master: AI_Module_Slave_Chunk, chunk_waypoint.cpp). This is so that no other way to -1 can ever reach those arrays.
// Added 2026-11-14 by Melanikus for the AvP port.
static bool IsARealAIModule(int index)
{
	return index >= 1 && index < AIModuleArraySize;
}


void setup_preplaced_decals(File_Chunk *fc, Environment_Data_Chunk *edc);
/////////////////////////////////////////
// Functions which operate on RIFFHANDLEs
/////////////////////////////////////////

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
		PlayerStartLocation.vx = (int)(start_chunk->location.x * local_scale);
		PlayerStartLocation.vy = (int)(start_chunk->location.y * local_scale);
		PlayerStartLocation.vz = (int)(start_chunk->location.z * local_scale);

		PlayerStartMat.mat11 = start_chunk->orientation.mat11;
		PlayerStartMat.mat12 = start_chunk->orientation.mat12;
		PlayerStartMat.mat13 = start_chunk->orientation.mat13;
		PlayerStartMat.mat21 = start_chunk->orientation.mat21;
		PlayerStartMat.mat22 = start_chunk->orientation.mat22;
		PlayerStartMat.mat23 = start_chunk->orientation.mat23;
		PlayerStartMat.mat31 = start_chunk->orientation.mat31;
		PlayerStartMat.mat32 = start_chunk->orientation.mat32;
		PlayerStartMat.mat33 = start_chunk->orientation.mat33;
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

			sound_array[index].s3d.inner_range = (int)(isc->inner_range*local_scale);
			sound_array[index].s3d.outer_range = (int)(isc->outer_range*local_scale);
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

// A model file doesn't hold what the game needs from it (the list, and the reasons, are in model_needs.cpp). The game stops
// here, the way it does for a file that won't load at all. An empty part means the whole model isn't in the file.
static void Stop_On_Bad_Model(const char * file, const char * hierarchy, const char * part)
{
	// the names come from the file, so they can be any length: no fixed-size buffer
	std::string message = std::string("Error loading model \"") + hierarchy + "\" from file " + file + ": ";
	message += part ? std::string("it has no part called \"") + part + "\"" : std::string("it isn't in the file");

	LogErrorString(message);
	ChangeWindowsSize(1, 1);
	avp_MessageBox(message.c_str(), MB_OK + MB_SYSTEMMODAL);
	avp_exit(0x111);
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
				KEYFRAME_DATA ** next_frame_ptr=&seqa_p->first_frame;
				KEYFRAME_DATA * delta_frame=0;

				Object_Animation_Sequence* seq=&all_seq->sequences[i];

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

					//set up previous frames next pointer
					*next_frame_ptr=kfd;
					next_frame_ptr=&kfd->Next_Frame;

					if(frame->flags & HierarchyFrameFlag_DeltaFrame)
					{
						GLOBALASSERT(delta_frame==0); //should only be one frame with this flag
						delta_frame=kfd;
					}

					VECTORCH offset;
					
					offset.vx = (int)(frame->transform.x * local_scale);
					offset.vy = (int)(frame->transform.y * local_scale);
					offset.vz = (int)(frame->transform.z * local_scale);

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

				List <Object_Animation_Sequence_Frame_Chunk	*> f_list;
				seqi()->get_frames(&f_list);

				GLOBALASSERT (f_list.size());

				int num_frames=f_list.size();
				Object_Animation_Sequence_Frame_Chunk ** frame_array= new Object_Animation_Sequence_Frame_Chunk*[num_frames];
				
				LIF<Object_Animation_Sequence_Frame_Chunk *> fli(&f_list);

				for (; !fli.done(); fli.next())
				{
					GLOBALASSERT(fli()->frame_ref_no<num_frames);
					frame_array[fli()->frame_ref_no]=fli();
				}
				KEYFRAME_DATA ** next_frame_ptr=&seqa_p->first_frame;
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

					//set up previous frames next pointer
					*next_frame_ptr=kfd;
					next_frame_ptr=&kfd->Next_Frame;

					if (frame->flags & HierarchyFrameFlag_DeltaFrame)
					{
						GLOBALASSERT(delta_frame==0); //should only be one frame with this flag
						delta_frame=kfd;
					}

					VECTORCH offset;

					offset.vx = (int)(frame->transform.x * local_scale);
					offset.vy = (int)(frame->transform.y * local_scale);
					offset.vz = (int)(frame->transform.z * local_scale);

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

				delete[] frame_array;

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
		int time=(seqi()->get_sequence_time()*ONE_FIXED)/1000;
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
	int* distance_array=0;
	Hierarchy_Degradation_Distance_Chunk* hddc=(Hierarchy_Degradation_Distance_Chunk*)h->fc->lookup_single_child("HIDEGDIS");
	if (hddc)
	{
		GLOBALASSERT(hddc->num_detail_levels==10);
		distance_array=hddc->distance_array;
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

	if (flags & CCF_LOAD_AS_HIERARCHY_IF_EXISTS)
	{
		if (h->fc->count_children("OBJCHIER"))
			return(copy_rif_data_as_hierarchy (h,flags,progress_start,progress_interval));
	}

 //////////////////////////
 // Sort out local scale //
 //////////////////////////

	set_local_scale(h,flags);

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
			aim->m_world=o_chunk_array[i]->object_data.location*local_scale;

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
				
				mod->m_world=oc->object_data.location*local_scale;
				
				//extents calculated in this way so that if there are no gaps in the extents when stored as doubles ,
				//there shouldn't be any gaps after they have been converted to ints.
				VECTORCH world_min=(oc->object_data.location+sc->shape_data.min)*local_scale;
				VECTORCH world_max=(oc->object_data.location+sc->shape_data.max)*local_scale;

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
				MainScene.sm_module[i].m_vmptr = (VMODULE *)PoolAllocateMem(sizeof(VMODULE) * (2));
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
			List<int> adjacent_aimodule_list; 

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
							LIF<int> adjlif(&adjacent_aimodule_list);
							for(;!adjlif.done();adjlif.next())
							{
								if(adjlif()==adj_ai_module) break;
							}
							if(adjlif.done())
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
								ad_aim->entry_point=ami().entry_point*local_scale;
								ad_aim->aimodule_index=this_ai_module_index;
								ad_aim->alien_only=(ami().flags & AdjacentModuleFlag_Vertical)!=0;

								entry_points[adj_ai_module].add_entry(ad_aim);
								adjacent_aimodule_list.add_entry(adj_ai_module);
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
									LIF<int> adjlif(&adjacent_aimodule_list);
									for(;!adjlif.done();adjlif.next())
									{
										if(adjlif()==adj_ai_module) break;
									}
									if(adjlif.done())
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
										ad_aim->entry_point=(ami().entry_point)*local_scale;
										ad_aim->aimodule_index=this_ai_module_index;
										ad_aim->alien_only=(ami().flags & AdjacentModuleFlag_Vertical)!=0;

										entry_points[adj_ai_module].add_entry(ad_aim);
										adjacent_aimodule_list.add_entry(adj_ai_module);
									}
								}
							}
						}
					}
				}
			}

			//setup adjacent modules
			int adj_pos=0;
			aim->m_link_ptrs=(AIMODULE**)PoolAllocateMem(sizeof(AIMODULE*)*(1+adjacent_aimodule_list.size()));
			if(adjacent_aimodule_list.size())
			{
			
				while(adjacent_aimodule_list.size())
				{
					aim->m_link_ptrs[adj_pos]=&AIModuleArray[adjacent_aimodule_list.first_entry()];
					adj_pos++;
					adjacent_aimodule_list.delete_first_entry();
					
				}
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

					VECTORCH ObCentre=o_chunk_array[i]->object_data.location*local_scale;
					wv->centre=cw->centre*local_scale;
					wv->min_extents=cw->min*local_scale;
					SubVector(&wv->centre,&wv->min_extents);
					wv->max_extents=cw->max*local_scale;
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

	for (size_t i = 0; i < ingameTextureList.size(); i++)
	{
		Tex_Release(ingameTextureList[i]);
	}

	Tex_Release(HUDImageNumber);
	Tex_Release(SpecialFXImageNumber);
	Tex_Release(SmokyImageNumber);
	Tex_Release(ChromeImageNumber);
	Tex_Release(CloudyImageNumber);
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


#if debug

extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;

void LoadModuleData()
{
	GLOBALASSERT(env_rif);

	HANDLE file = avp_CreateFile ("avp_rifs/module.bbb", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_FLAG_RANDOM_ACCESS, 0);
	unsigned long byteswritten;
	WriteFile(file,&Global_VDB_Ptr->VDB_World,sizeof(VECTORCH),&byteswritten,0);
	WriteFile(file,&Global_VDB_Ptr->VDB_Mat,sizeof(MATRIXCH),&byteswritten,0);
	
	CloseHandle(file);

	file = avp_CreateFile ("avp_rifs/module.aaa", GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, 0);

	if(file==INVALID_HANDLE_VALUE) return;

	if(!env_rif->fc)
	{
		CloseHandle(file);
		NewOnScreenMessage("MODULE UPDATING REQUIRES -KEEPRIF OPTION.");
		return;
	}

	int file_size = GetFileSize(file, 0);
	GLOBALASSERT((file_size % 4)==0);
	int pos=0;
	unsigned long bytesread;
	{
		// the 60-byte name field; one spare byte, always 0, ends the scans below
		char name[61] = { 0 };
		ReadFile(file,name,60,&bytesread,0);
		
		int i=0;
		char* name1=&name[0];
		while(name[i])
		{
			if(name[i]=='/' || name[i]==':')
			{
				name1=&name[i+1];
			}
			i++;
		}
		i=0;
		char* name2=&env_rif->fc->filename[0];
		while(env_rif->fc->filename[i])
		{
			if(env_rif->fc->filename[i]=='/' || env_rif->fc->filename[i]==':')
			{
				name2=&env_rif->fc->filename[i+1];
			}
			i++;
		}

		if(_stricmp(name1,name2))
		{
			CloseHandle(file);
			DeleteFile("avp_rifs/module.aaa");
			return;
		}
	}
	pos+=60;

	while(pos<file_size)
	{
		int obj_index;
		ReadFile(file,&obj_index,4,&bytesread,0);
		pos+=4;

		Object_Chunk* obj=env_rif->fc->get_object_by_index(obj_index);
		GLOBALASSERT(obj);
		GLOBALASSERT(obj->program_object_index!=-1);
		MODULE* this_mod=&MainScene.sm_module[obj->program_object_index+2];

		int numlinks;
		ReadFile(file,&numlinks,4,&bytesread,0);
		pos+=4;

		if(!numlinks) continue;

		if(this_mod->m_vmptr)
			DeallocateMem(this_mod->m_vmptr);

		this_mod->m_vmptr = (VMODULE *)AllocateMem(sizeof(VMODULE) * (numlinks+1));

		int vmac_no = 0;
		int vmod_no = 0;
		while (vmac_no < numlinks)
		{
			int linked_index;
			int branch_no;
			ReadFile(file,&linked_index,4,&bytesread,0);
			ReadFile(file,&branch_no,4,&bytesread,0);
			pos+=8;

			Object_Chunk* linked_module=env_rif->fc->get_object_by_index(linked_index);

			GLOBALASSERT(linked_module);
			if (linked_module && linked_module->program_object_index!=-1)
			{
				
				this_mod->m_vmptr[vmod_no].vmod_type = vmtype_vmodule;
				*((int *)this_mod->m_vmptr[vmod_no].vmod_name) = vmac_no;
				if (branch_no)
				{
					this_mod->m_vmptr[vmod_no].vmod_instr = vmodi_bra_vc;
				}
				else
				{
					this_mod->m_vmptr[vmod_no].vmod_instr = vmodi_null;
				}

				this_mod->m_vmptr[vmod_no].vmod_data.vmodidata = branch_no;

				this_mod->m_vmptr[vmod_no].vmod_mref.mref_ptr = &MainScene.sm_module[linked_module->program_object_index+2];
				this_mod->m_vmptr[vmod_no].vmod_dir.vx = 0;
				this_mod->m_vmptr[vmod_no].vmod_dir.vy = 0;
				this_mod->m_vmptr[vmod_no].vmod_dir.vz = 0;

				this_mod->m_vmptr[vmod_no].vmod_angle = 0;
				this_mod->m_vmptr[vmod_no].vmod_flags = 0;
				vmod_no ++;
			}

			vmac_no ++;
		}
		for(int j=0;j<vmac_no;j++)
		{
			if(this_mod->m_vmptr[j].vmod_data.vmodidata)
			{
				int k;
				for(k=j+1;k<vmod_no;k++)
				{
					if(*((int *)this_mod->m_vmptr[k].vmod_name)>=this_mod->m_vmptr[j].vmod_data.vmodidata)
					{
						this_mod->m_vmptr[j].vmod_data.vmodidata_ptr=&this_mod->m_vmptr[k];
						break;
					}
				}
				if(k==vmod_no)
				{
					this_mod->m_vmptr[j].vmod_data.vmodidata_ptr=&this_mod->m_vmptr[k];
				}
			}
		}
		this_mod->m_vmptr[vmod_no].vmod_type = vmtype_term;
		*((int *)this_mod->m_vmptr[vmod_no].vmod_name) = vmac_no;
	}
	
	CloseHandle(file);
	DeleteFile("avp_rifs/module.aaa");
}
#endif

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
		unsigned int freespace=spc*bps*numclust;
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
  AvPx's own data in a level: the AVPXDATA chunk (avpx_data.h). Frost, 2026-11-29, a PROOF build; the design is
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
AvPxFall AvPxFalls[kAvPxFallMost];
int AvPxFallCount = 0;

namespace
{
	// AVPXWATR version 1's body, exactly: the version, x_min, z_min, x_max, z_max, y, texture_repeat and stock_water, 4 bytes each, then
	// the texture's name: up to 127 letters, a NUL, and nothing but zeros after it (all zeros when stock_water picks a stock picture)
	int const kWaterNameBytes = 128;
	int const kWaterBodyBytes = 4 * 8 + kWaterNameBytes;

	// AvPx's built-in stock water pictures, picked by number (stock_water 1 to 5; the owner's (b), 2026-11-29: "Level's own + stock
	// water"). The paths are the game's own, the ones stock water loads (d3d_hud.cpp:351-364), fixed here: a record gives only the number,
	// never a name, so no file is ever opened by a name from a level (Tao 3)
	char const *const kStockWater[5] = {
		"graphics/Envrnmts/fall/stream_water.RIM",
		"graphics/Envrnmts/Invasion/water2.RIM",
		"graphics/Envrnmts/Invasion/water-shaft.RIM",
		"graphics/Envrnmts/Derelict/water.RIM",
		"graphics/Envrnmts/GenShd1/colonywater.RIM",
	};

	// The stock pictures this level made, so AvPxWater_ReleasePictures lets go of them when the level's pictures go
	bool stockMade[5] = { false, false, false, false, false };
	texID_t stockImage[5];

	// Every coordinate within +-2^24 before any sum is made, so no width, area or patch count can overflow an int
	int const kFarthest = 1 << 24;

	// The quad size: the water is laid out from it, as many patches as the rectangle needs. 500 units, half a metre, stock water's own
	// size (its squares are 320 to 670: Drake's map, AvP-docs/review/water-and-duck-map-drake.md) and the owner's default, 2026-11-29:
	// "make the algorithm based on minimal quad size and we start with stock game's 0.5 quads by default". A patch is 15 quads across,
	// 16 x 16 corners, so 7.5 m
	int const kSquare = 500;

	// The patches in the whole level, every surface together: a guard for a hostile file, not a limit a real level meets (the whole of

	// A chunk's 8-letter name as the log can show it: a byte that isn't plain ASCII is written as \xNN
	std::string Shown(char const *name)
	{
		std::string shown;

		for (int i = 0; i < 8; i++)
		{
			unsigned char const c = (unsigned char)name[i];

			if (c >= 0x20 && c < 0x7f)
			{
				shown += (char)c;
			}
			else
			{
				char hex[8];
				snprintf(hex, sizeof(hex), "\\x%02x", c);
				shown += hex;
			}
		}

		return shown;
	}

	// One line in the log for a record left out: the file, the record, what it is, and the rule it broke
	void LeftOut(char const *file, int record, std::string const &what, std::string const &why)
	{
		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): " + why
		          + "; left out: the level plays without it");
	}

	// A 4-byte number at a byte offset, copied out, so a record that starts at any byte is read safely
	int IntAt(char const *bytes, int at)
	{
		int value;
		memcpy(&value, bytes + at, 4);
		return value;
	}

	// The level's own image for a name in its own texture list (BMPNAMES), or -1. Only that list is looked in: no file is ever opened by a
	// name a record gives (Tao 3). The names match as the game matches picture names, whatever their case
	int LevelImage(RIFFHANDLE level, char const *name)
	{
		if (level == INVALID_RIFFHANDLE || !level->envd || !level->tex_index_nos)
		{
			return -1;
		}

		Chunk *const list = level->envd->lookup_single_child("BMPNAMES");

		if (!list || list->r_u_miscellaneous())
		{
			return -1;
		}

		for (LIF<BMP_Name> each(&((Global_BMP_Name_Chunk *)list)->bmps); !each.done(); each.next())
		{
			if (each().filename && !_stricmp(each().filename, name))
			{
				int const index = each().index;

				if (index < 0 || index > level->max_index)
				{
					return -1;
				}

				return level->tex_index_nos[index];   // -1 when the picture didn't load
			}
		}

		return -1;
	}

	// AVPXRAIN version 1's body: version, the module's object index (OBJHEAD1 index_num), its 64-byte name (Drake's s3)
	int const kRainBodyBytes = 4 + 4 + 64;

	// Colony's density: 999 drops over its 40,872 square metres, one drop to about 41 square metres (Drake's s1), in square units (mm)
	long long const kRainAreaPerDrop = 41000000;

	// A name from the file as the log can show it: a byte that isn't plain ASCII is written as ?
	std::string Plain(char const *name, int bytes)
	{
		std::string shown;

		for (int i = 0; i < bytes && name[i]; i++)
		{
			unsigned char const c = (unsigned char)name[i];
			shown += (c >= 0x20 && c < 0x7f) ? (char)c : '?';
		}

		return shown;
	}

	// An AVPXRAIN record: one module that rains, kept in AvPxRainModules when every check passes. Its drops are shared out once every
	// record is read (AvPxData_ReadLevel)
	void TakeRain(RIFFHANDLE level, char const *file, int record, int version, char const *body, int bytes)
	{
		std::string const what = "AVPXRAIN, a module that rains";

		if (version != 1)
		{
			LeftOut(file, record, what, "version " + std::to_string(version) + " is newer than this AvPx reads (1)");
			return;
		}

		if (bytes != kRainBodyBytes)
		{
			LeftOut(file, record, what, "it is " + std::to_string(bytes) + " bytes, and version 1 is exactly " + std::to_string(kRainBodyBytes));
			return;
		}

		if (AvPxRainModuleCount >= kAvPxRainMostModules)
		{
			LeftOut(file, record, what, "a level has at most " + std::to_string(kAvPxRainMostModules) + " modules that rain");
			return;
		}

		int const index = IntAt(body, 4);

		if (index < 0 || index > Object_Chunk::Max_Index_Num)
		{
			LeftOut(file, record, what, "object index " + std::to_string(index) + " is not from 0 to " + std::to_string(Object_Chunk::Max_Index_Num));
			return;
		}

		// The name: 1 to 63 plain ASCII bytes, a NUL, then only zeros, so one name is written only one way
		char name[64];
		memcpy(name, body + 8, sizeof(name));
		int length = 0;

		while (length < (int)sizeof(name) && name[length])
		{
			length++;
		}

		bool plain = length > 0 && length < (int)sizeof(name);

		for (int i = 0; plain && i < (int)sizeof(name); i++)
		{
			unsigned char const c = (unsigned char)name[i];
			plain = i < length ? (c >= 0x20 && c < 0x7f) : c == 0;
		}

		if (!plain)
		{
			LeftOut(file, record, what, "its module name isn't 1 to 63 plain ASCII bytes, a NUL and then only zeros");
			return;
		}

		std::string const named = "module #" + std::to_string(index) + " \"" + std::string(name, length) + "\"";

		for (int i = 0; i < AvPxRainModuleCount; i++)
		{
			if (AvPxRainModules[i].index == index)
			{
				LeftOut(file, record, what, named + " is already named by an earlier record");
				return;
			}
		}

		// The object with that index, in the level's own list
		List<Object_Chunk *> objects;
		level->fc->list_objects(&objects);
		Object_Chunk *object = 0;

		for (LIF<Object_Chunk *> each(&objects); !each.done() && !object; each.next())
		{
			if (each()->object_data.index_num == index)
			{
				object = each();
			}
		}

		if (!object)
		{
			LeftOut(file, record, what, named + " is not in this map (renamed or deleted?)");
			return;
		}

		// A module, made as one by this load: the module flag set, the placed-object flag clear, and copy_rif_data's own number for it
		Object_Header_Chunk *const header = object->get_header();
		int const flags = header ? header->flags : 0;

		if (!(flags & OBJECT_FLAG_MODULE_OBJECT) || (flags & OBJECT_FLAG_PLACED_OBJECT) || object->program_object_index < 0)
		{
			LeftOut(file, record, what, "object #" + std::to_string(index) + " is not one of this level's modules");
			return;
		}

		char const *const objectName = object->object_data.o_name;
		int objectLength = 0;

		while (objectLength < OBJECT_NAME_BYTES && objectName[objectLength])
		{
			objectLength++;
		}

		if (objectLength != length || memcmp(objectName, name, length))
		{
			LeftOut(file, record, what, "object #" + std::to_string(index) + " is \"" + Plain(objectName, objectLength) + "\", not \""
			        + std::string(name, length) + "\" (renamed?)");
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

		if (!module || module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
		{
			LeftOut(file, record, what, named + " has no module of its own in the game");
			return;
		}

		// Its box: every number within +-2^24, so no width, area or drop place can overflow
		long long const box[6] = { (long long)module->m_world.vx + module->m_minx, (long long)module->m_world.vy + module->m_miny,
		                           (long long)module->m_world.vz + module->m_minz, (long long)module->m_world.vx + module->m_maxx,
		                           (long long)module->m_world.vy + module->m_maxy, (long long)module->m_world.vz + module->m_maxz };

		for (int k = 0; k < 6; k++)
		{
			if (box[k] < -kFarthest || box[k] > kFarthest)
			{
				LeftOut(file, record, what, named + "'s box goes past +-" + std::to_string(kFarthest));
				return;
			}
		}

		if (box[3] <= box[0] || box[5] <= box[2] || box[4] <= box[1])
		{
			LeftOut(file, record, what, named + "'s box has no width, depth or height, so no rain can fall in it");
			return;
		}

		AvPxRainModule &rain = AvPxRainModules[AvPxRainModuleCount];
		rain.module = module;
		rain.index = index;
		rain.xMin = (int)box[0];
		rain.yMin = (int)box[1];
		rain.zMin = (int)box[2];
		rain.xMax = (int)box[3];
		rain.yMax = (int)box[4];
		rain.zMax = (int)box[5];
		rain.firstDrop = rain.drops = 0;   // shared out once every record is read
		AvPxRainModuleCount++;
	}

	// An AVPXFALL record: one waterfall, kept in AvPxFalls when every check passes. Which water its foot lands in, and its spray drops, are
	// found once every record is read (AvPxData_ReadLevel)
	void TakeFall(RIFFHANDLE level, char const *file, int record, int version, char const *body, int bytes)
	{
		std::string const what = "AVPXFALL, a waterfall";
		int const kFallBodyBytes = 13 * 4 + kWaterNameBytes;   // 180

		if (version > 1)
		{
			LeftOut(file, record, what, "version " + std::to_string(version) + " is newer than this AvPx reads (1)");
			return;
		}

		if (bytes != kFallBodyBytes)
		{
			LeftOut(file, record, what, "it is " + std::to_string(bytes) + " bytes, and version 1 is exactly " + std::to_string(kFallBodyBytes));
			return;
		}

		if (AvPxFallCount >= kAvPxFallMost)
		{
			LeftOut(file, record, what, "a level has at most " + std::to_string(kAvPxFallMost) + " waterfalls");
			return;
		}

		int const along = IntAt(body, 4), from = IntAt(body, 8), to = IntAt(body, 12), at = IntAt(body, 16);
		int const top = IntAt(body, 20), bottom = IntAt(body, 24), pours = IntAt(body, 28), scroll = IntAt(body, 32);
		int const alpha = IntAt(body, 36), spray = IntAt(body, 40), repeat = IntAt(body, 44), stock = IntAt(body, 48);
		char const *const name = body + 52;

		char const *const fields[5] = { "lip_from", "lip_to", "lip_at", "top_y", "bottom_y" };
		int const values[5] = { from, to, at, top, bottom };

		for (int i = 0; i < 5; i++)
		{
			if (values[i] < -kFarthest || values[i] > kFarthest)
			{
				LeftOut(file, record, what, std::string(fields[i]) + " " + std::to_string(values[i]) + " is past +-" + std::to_string(kFarthest));
				return;
			}
		}

		// Each rule in words, the first one broken
		std::string const why = along != 0 && along != 1 ? "along " + std::to_string(along) + " is neither 0 (x) nor 1 (z)"
		                      : from >= to ? "lip_from " + std::to_string(from) + " is not below lip_to " + std::to_string(to)
		                      : top >= bottom ? "top_y " + std::to_string(top) + " is not above bottom_y " + std::to_string(bottom) + " (y grows downwards)"
		                      : pours != 1 && pours != -1 ? "pours " + std::to_string(pours) + " is neither +1 nor -1"
		                      : scroll < 0 || scroll > 100000 ? "scroll " + std::to_string(scroll) + " is not from 0 to 100000"
		                      : alpha < 0 || alpha > 255 ? "alpha " + std::to_string(alpha) + " is not from 0 to 255"
		                      : spray != 0 && spray != 1 ? "spray " + std::to_string(spray) + " is neither 0 nor 1"
		                      : repeat != 0 && (repeat < 64 || repeat > kFarthest) ? "texture_repeat " + std::to_string(repeat) + " is neither 0 nor from 64 to " + std::to_string(kFarthest)
		                      : stock < 0 || stock > 5 ? "stock_water " + std::to_string(stock) + " is not from 0 to 5"
		                      : std::string();

		if (!why.empty())
		{
			LeftOut(file, record, what, why);
			return;
		}

		// The name, as a water surface's: plain ASCII, then a NUL inside the field, then nothing but zeros; all zeros with a stock picture
		int length = 0;

		while (length < kWaterNameBytes && name[length])
		{
			length++;
		}

		bool nameKept = stock ? length == 0 : (length > 0 && length < kWaterNameBytes);

		for (int i = 0; nameKept && i < kWaterNameBytes; i++)
		{
			unsigned char const c = (unsigned char)name[i];
			nameKept = i < length ? (c >= 0x20 && c <= 0x7e) : c == 0;
		}

		if (!nameKept)
		{
			LeftOut(file, record, what, stock ? "it picks stock water " + std::to_string(stock) + " and its texture field isn't all zeros"
			                                  : "its texture name isn't 1 to 127 plain ASCII bytes, a NUL and then only zeros");
			return;
		}

		std::string const texture = stock ? std::string(kStockWater[stock - 1]) : std::string(name, length);
		int image = -1;

		if (stock)
		{
			if (!stockMade[stock - 1])
			{
				stockImage[stock - 1] = Tex_CreateFromRIM(kStockWater[stock - 1]);
				stockMade[stock - 1] = true;
			}

			image = stockImage[stock - 1] == MISSING_TEXTURE ? -1 : (int)stockImage[stock - 1];
		}
		else
		{
			image = LevelImage(level, texture.c_str());
		}

		if (image < 0)
		{
			LeftOut(file, record, what, stock ? "AvPx's stock water " + std::to_string(stock) + " (" + texture + ") can't be loaded"
			                                  : "its texture \"" + texture + "\" is not one of the level's own loaded textures");
			return;
		}

		// The level's own box, all its rooms together (not the infinite module at the array's start)
		MODULE **const modules = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;
		long long least[3] = { 0, 0, 0 }, most[3] = { 0, 0, 0 };
		bool any = false;

		for (MODULE **m = modules; m && *m; m++)
		{
			MODULE const *const module = *m;

			if (module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
			{
				continue;
			}

			long long const low[3] = { (long long)module->m_world.vx + module->m_minx, (long long)module->m_world.vy + module->m_miny,
			                           (long long)module->m_world.vz + module->m_minz };
			long long const high[3] = { (long long)module->m_world.vx + module->m_maxx, (long long)module->m_world.vy + module->m_maxy,
			                            (long long)module->m_world.vz + module->m_maxz };

			for (int k = 0; k < 3; k++)
			{
				least[k] = !any || low[k] < least[k] ? low[k] : least[k];
				most[k] = !any || high[k] > most[k] ? high[k] : most[k];
			}

			any = true;
		}

		if (!any)
		{
			LeftOut(file, record, what, "the level has no modules");
			return;
		}

		// CUT TO THE LEVEL'S BOX, as a water surface is (Drake's trim): the lip along its axis, the top and the foot in y. Each cut number
		// lies between the record's own two, which are within +-2^24, so each fits an int
		int const lip = along == 0 ? 0 : 2, other = along == 0 ? 2 : 0;

		if (at < least[other] || at > most[other])
		{
			LeftOut(file, record, what, "its lip_at " + std::to_string(at) + " is outside the level (" + std::to_string(least[other]) + ".."
			        + std::to_string(most[other]) + ")");
			return;
		}

		long long const cutFrom = least[lip] > from ? least[lip] : from, cutTo = most[lip] < to ? most[lip] : to;
		long long const cutTop = least[1] > top ? least[1] : top, cutBottom = most[1] < bottom ? most[1] : bottom;

		if (cutFrom >= cutTo || cutTop >= cutBottom)
		{
			LeftOut(file, record, what, "its sheet is wholly outside the level: nothing is left of it inside");
			return;
		}

		AvPxFall &fall = AvPxFalls[AvPxFallCount];
		fall.modules.clear();

		// The modules the sheet passes through: drawn while one of them is on screen
		for (MODULE **m = modules; m && *m; m++)
		{
			MODULE const *const module = *m;

			if (module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
			{
				continue;
			}

			long long const low[3] = { (long long)module->m_world.vx + module->m_minx, (long long)module->m_world.vy + module->m_miny,
			                           (long long)module->m_world.vz + module->m_minz };
			long long const high[3] = { (long long)module->m_world.vx + module->m_maxx, (long long)module->m_world.vy + module->m_maxy,
			                            (long long)module->m_world.vz + module->m_maxz };

			if (low[lip] < cutTo && high[lip] > cutFrom && low[other] <= at && at <= high[other] && low[1] < cutBottom && high[1] > cutTop)
			{
				fall.modules.push_back(module);
			}
		}

		if (fall.modules.empty())
		{
			LeftOut(file, record, what, "its sheet lies in none of the level's modules");
			return;
		}

		fall.along = along;
		fall.from = (int)cutFrom;
		fall.to = (int)cutTo;
		fall.at = at;
		fall.topY = (int)cutTop;
		fall.bottomY = (int)cutBottom;
		fall.pours = pours;
		fall.scroll = scroll;
		fall.alpha = alpha;
		fall.spray = spray;
		fall.textureRepeat = repeat;
		fall.texture = image;
		fall.textureFrom = from;
		fall.textureTo = to;
		fall.textureTop = top;
		fall.textureBottom = bottom;
		fall.water = -1;
		fall.firstDrop = fall.drops = 0;
		AvPxFallCount++;

		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): the lip along " + (along ? "z " : "x ")
		          + std::to_string(fall.from) + ".." + std::to_string(fall.to) + " at " + (along ? "x " : "z ") + std::to_string(at) + ", y "
		          + std::to_string(fall.topY) + " down to " + std::to_string(fall.bottomY) + ", pouring to " + (pours > 0 ? "+" : "-") + (along ? "x" : "z")
		          + (stock ? ", AvPx's stock water " + std::to_string(stock) + " \"" : ", the level's texture \"") + texture + "\" (image " + std::to_string(image)
		          + ") repeating every " + (repeat ? std::to_string(repeat) : std::string("sheet")) + ", running down " + std::to_string(scroll) + " a second, alpha "
		          + std::to_string(alpha) + (spray ? ", spray" : ", no spray") + ", in " + std::to_string(fall.modules.size()) + " module(s)");
	}

	// An AVPXWATR record: one water surface, kept in AvPxWaterSurfaces when every check passes
	void TakeWater(RIFFHANDLE level, char const *file, int record, int version, char const *body, int bytes)
	{
		std::string const what = "AVPXWATR, a water surface";

		if (version > 1)
		{
			LeftOut(file, record, what, "version " + std::to_string(version) + " is newer than this AvPx reads (1)");
			return;
		}

		if (bytes != kWaterBodyBytes)
		{
			LeftOut(file, record, what, "it is " + std::to_string(bytes) + " bytes, and version 1 is exactly " + std::to_string(kWaterBodyBytes));
			return;
		}

		if (AvPxWaterSurfaceCount >= kAvPxWaterMostSurfaces)
		{
			LeftOut(file, record, what, "a level has at most " + std::to_string(kAvPxWaterMostSurfaces) + " water surfaces");
			return;
		}

		int const xMin = IntAt(body, 4), zMin = IntAt(body, 8), xMax = IntAt(body, 12), zMax = IntAt(body, 16);
		int const y = IntAt(body, 20), repeat = IntAt(body, 24), stock = IntAt(body, 28);
		char const *const name = body + 32;

		char const *const fields[5] = { "x_min", "z_min", "x_max", "z_max", "y" };
		int const values[5] = { xMin, zMin, xMax, zMax, y };

		for (int i = 0; i < 5; i++)
		{
			if (values[i] < -kFarthest || values[i] > kFarthest)
			{
				LeftOut(file, record, what, std::string(fields[i]) + " " + std::to_string(values[i]) + " is past +-" + std::to_string(kFarthest));
				return;
			}
		}

		if (xMin >= xMax || zMin >= zMax)
		{
			LeftOut(file, record, what, "x " + std::to_string(xMin) + ".." + std::to_string(xMax) + ", z " + std::to_string(zMin) + ".."
			        + std::to_string(zMax) + ": each start must be below its end");
			return;
		}

		if (repeat != 0 && (repeat < 64 || repeat > kFarthest))
		{
			LeftOut(file, record, what, "texture_repeat " + std::to_string(repeat) + " is neither 0 nor from 64 to " + std::to_string(kFarthest));
			return;
		}

		if (stock < 0 || stock > 5)
		{
			LeftOut(file, record, what, "stock_water " + std::to_string(stock) + (stock < 0 ? " is below 0" : " is a stock picture this AvPx doesn't know (1 to 5)"));
			return;
		}

		// The name: plain ASCII, then a NUL inside the field, then nothing but zeros. With a stock picture, the whole field is zeros
		int length = 0;

		while (length < kWaterNameBytes && name[length])
		{
			length++;
		}

		if (stock ? length != 0 : (length == 0 || length == kWaterNameBytes))
		{
			LeftOut(file, record, what, stock ? "it picks stock water " + std::to_string(stock) + " and also names a texture"
			                            : (length ? "its texture name has no end inside its 128 bytes" : "its texture name is empty"));
			return;
		}

		for (int i = 0; i < kWaterNameBytes; i++)
		{
			unsigned char const c = (unsigned char)name[i];

			if ((i < length && (c < 0x20 || c > 0x7e)) || (i > length && c != 0))
			{
				LeftOut(file, record, what, i < length ? "its texture name has a byte that isn't plain ASCII"
				                                       : "its texture name's field has bytes after the name's end");
				return;
			}
		}

		std::string const texture = stock ? std::string(kStockWater[stock - 1]) : std::string(name, length);
		int image = -1;

		if (stock)
		{
			if (!stockMade[stock - 1])
			{
				stockImage[stock - 1] = Tex_CreateFromRIM(kStockWater[stock - 1]);
				stockMade[stock - 1] = true;
			}

			image = stockImage[stock - 1] == MISSING_TEXTURE ? -1 : (int)stockImage[stock - 1];
		}
		else
		{
			image = LevelImage(level, texture.c_str());
		}

		if (image < 0)
		{
			LeftOut(file, record, what, stock ? "AvPx's stock water " + std::to_string(stock) + " (" + texture + ") can't be loaded"
			                                  : "its texture \"" + texture + "\" is not one of the level's own loaded textures");
			return;
		}

		// The level's own box (all its modules together), and the modules the rectangle touches at its height
		MODULE **const modules = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;

		if (!modules || !*modules)
		{
			LeftOut(file, record, what, "the level has no modules");
			return;
		}

		long long least[3] = { 0, 0, 0 }, most[3] = { 0, 0, 0 };
		bool first = true;

		for (MODULE **m = modules; *m; m++)
		{
			MODULE const *const module = *m;

			// The level's own rooms only: not the infinite module copy_rif_data puts at the array's start, which has no extent
			if (module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
			{
				continue;
			}

			long long const low[3] = { (long long)module->m_world.vx + module->m_minx, (long long)module->m_world.vy + module->m_miny,
			                           (long long)module->m_world.vz + module->m_minz };
			long long const high[3] = { (long long)module->m_world.vx + module->m_maxx, (long long)module->m_world.vy + module->m_maxy,
			                            (long long)module->m_world.vz + module->m_maxz };

			for (int k = 0; k < 3; k++)
			{
				least[k] = first || low[k] < least[k] ? low[k] : least[k];
				most[k] = first || high[k] > most[k] ? high[k] : most[k];
			}

			first = false;

		}

		// A height can't be cut down to the level: a surface above or below every one of its modules is left out
		if (y < least[1] || y > most[1])
		{
			LeftOut(file, record, what, "at y " + std::to_string(y) + " it is above or below the whole level (y " + std::to_string(least[1]) + ".."
			        + std::to_string(most[1]) + ")");
			return;
		}

		// CUT TO THE LEVEL'S BOX (the owner, 2026-11-29, "AvPx trims it": his Derelict water, drawn in Open Inteng, went 28 units past the
		// level's z and was left out whole). What lies past the level's box, all its modules together, can never be seen or swum in, so it is
		// cut off here, as the level loads; the file keeps the surface as it was written. Only when nothing is left is the surface left out.
		// Added 2026-11-29 by Melanikus (Drake) for the AvP port
		long long const cutXMin = least[0] > xMin ? least[0] : xMin, cutXMax = most[0] < xMax ? most[0] : xMax;
		long long const cutZMin = least[2] > zMin ? least[2] : zMin, cutZMax = most[2] < zMax ? most[2] : zMax;

		if (cutXMin >= cutXMax || cutZMin >= cutZMax)
		{
			LeftOut(file, record, what, "x " + std::to_string(xMin) + ".." + std::to_string(xMax) + ", z " + std::to_string(zMin) + ".."
			        + std::to_string(zMax) + " is wholly outside the level (x " + std::to_string(least[0]) + ".." + std::to_string(most[0]) + ", z "
			        + std::to_string(least[2]) + ".." + std::to_string(most[2]) + "): nothing is left of it inside");
			return;
		}

		// Each cut number lies between the record's own min and max, which are within +-2^24 (checked above), so each fits an int
		int const inXMin = (int)cutXMin, inXMax = (int)cutXMax, inZMin = (int)cutZMin, inZMax = (int)cutZMax;

		if (inXMin != xMin || inXMax != xMax || inZMin != zMin || inZMax != zMax)
		{
			LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): x " + std::to_string(xMin) + ".."
			          + std::to_string(xMax) + ", z " + std::to_string(zMin) + ".." + std::to_string(zMax) + " goes past the level (x "
			          + std::to_string(least[0]) + ".." + std::to_string(most[0]) + ", z " + std::to_string(least[2]) + ".." + std::to_string(most[2])
			          + "), so it is trimmed to x " + std::to_string(inXMin) + ".." + std::to_string(inXMax) + ", z " + std::to_string(inZMin) + ".."
			          + std::to_string(inZMax) + "; its texture lies as it would on the whole surface, and the file is unchanged");
		}

		AvPxWaterSurface &surface = AvPxWaterSurfaces[AvPxWaterSurfaceCount];
		surface.modules.clear();

		for (MODULE **m = modules; *m; m++)
		{
			MODULE const *const module = *m;

			if (module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
			{
				continue;
			}

			long long const x0 = (long long)module->m_world.vx + module->m_minx, x1 = (long long)module->m_world.vx + module->m_maxx;
			long long const y0 = (long long)module->m_world.vy + module->m_miny, y1 = (long long)module->m_world.vy + module->m_maxy;
			long long const z0 = (long long)module->m_world.vz + module->m_minz, z1 = (long long)module->m_world.vz + module->m_maxz;

			if (x0 < inXMax && x1 > inXMin && z0 < inZMax && z1 > inZMin && y0 <= y && y <= y1)
			{
				surface.modules.push_back(module);   // each module once: the array holds each once
			}
		}

		if (surface.modules.empty())
		{
			LeftOut(file, record, what, "at y " + std::to_string(y) + " it lies in none of the level's modules");
			return;
		}

		surface.xMin = inXMin;
		surface.zMin = inZMin;
		surface.xMax = inXMax;
		surface.zMax = inZMax;
		surface.textureXMin = xMin;   // the record's own rectangle, which the texture is laid over (AvPxWater_Draw)
		surface.textureZMin = zMin;
		surface.textureXMax = xMax;
		surface.textureZMax = zMax;
		surface.y = y;
		surface.textureRepeat = repeat;
		surface.texture = image;
		surface.square = kSquare;
		surface.tilesX = surface.tilesZ = 0;   // set once every record is read
		AvPxWaterSurfaceCount++;

		LogString("AvPx data, " + std::string(file) + ": record " + std::to_string(record) + " (" + what + "): x " + std::to_string(inXMin)
		          + ".." + std::to_string(inXMax) + ", z " + std::to_string(inZMin) + ".." + std::to_string(inZMax) + ", y " + std::to_string(y)
		          + (stock ? ", AvPx's stock water " + std::to_string(stock) + " \"" : ", the level's texture \"") + texture + "\" (image " + std::to_string(image) + ") repeating every "
		          + (repeat ? std::to_string(repeat) : std::string("surface")) + ", in " + std::to_string(surface.modules.size()) + " module(s)");
	}
}

void AvPxWater_ReleasePictures()
{
	for (int i = 0; i < 5; i++)
	{
		if (stockMade[i])
		{
			Tex_Release(stockImage[i]);   // nothing happens if the stock water itself let go of it already (Tex_Release)
			stockMade[i] = false;
		}
	}
}

void AvPxData_ReadLevel(RIFFHANDLE level)
{
	for (int i = 0; i < kAvPxWaterMostSurfaces; i++)
	{
		AvPxWaterSurfaces[i].modules.clear();
	}

	AvPxWaterSurfaceCount = 0;
	AvPxRainModuleCount = 0;

	for (int i = 0; i < kAvPxFallMost; i++)
	{
		AvPxFalls[i].modules.clear();
	}

	AvPxFallCount = 0;

	// THE POSITIVE CONTROL (a proof's): one line every time this runs, so a level with no line shows the reader never ran
	if (level == INVALID_RIFFHANDLE || !level->fc)
	{
		LogString(std::string("AvPx data: no level file to read (") + (level == INVALID_RIFFHANDLE ? "no handle" : "its file chunk is gone") + ")");
		return;
	}

	char const *const file = level->fc->filename ? level->fc->filename : "the level";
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
		char const *const start = ghost->data;
		signed int const total = (signed int)ghost->data_size;   // no more than the file's size, which the loader has bounded
		int record = 0;

		for (char const *at = start; start && at - start < total;)
		{
			record++;

			// The same test the loader gives every chunk inside another. After a size that can't be real nothing else can be found
			if (!ChildChunkFits(at, start, total))
			{
				LeftOut(file, record, "the rest of AVPXDATA", "the record at byte " + std::to_string(at - start) + " gives a size that can't be real");
				break;
			}

			char const *const here = at;
			int const size = IntAt(here, 8);
			char const *const body = here + 12;
			int const bytes = size - 12;
			std::string const kind = Shown(here);
			at += size;

			if (bytes < 4)
			{
				LeftOut(file, record, kind, "it has no version");
				continue;
			}

			int const version = IntAt(body, 0);

			if (version < 1)
			{
				LeftOut(file, record, kind, "version " + std::to_string(version) + " is below 1");
			}
			else if (!memcmp(here, "AVPXWATR", 8))
			{
				TakeWater(level, file, record, version, body, bytes);
			}
			else if (!memcmp(here, "AVPXRAIN", 8))
			{
				TakeRain(level, file, record, version, body, bytes);
			}
			else if (!memcmp(here, "AVPXFALL", 8))
			{
				TakeFall(level, file, record, version, body, bytes);
			}
			else
			{
				LeftOut(file, record, kind, "a kind this AvPx doesn't read");
			}
		}
	}

	// The drops, shared out: each raining module gets Colony's density for its x, z area (at least one drop), and when the level would need
	// more than AvPx's kAvPxRainMostDrops, every module's share shrinks alike; a module past the end of the pool gets none, and says so
	long long wanted = 0;

	for (int i = 0; i < AvPxRainModuleCount; i++)
	{
		AvPxRainModule const &rain = AvPxRainModules[i];
		long long const area = (long long)(rain.xMax - rain.xMin) * (rain.zMax - rain.zMin);   // each side at most 2^25: at most 2^50
		long long const drops = area / kRainAreaPerDrop;
		wanted += drops > 0 ? drops : 1;
	}

	int used = 0;

	for (int i = 0; i < AvPxRainModuleCount; i++)
	{
		AvPxRainModule &rain = AvPxRainModules[i];
		long long const area = (long long)(rain.xMax - rain.xMin) * (rain.zMax - rain.zMin);
		long long want = area / kRainAreaPerDrop;
		want = want > 0 ? want : 1;

		if (wanted > kAvPxRainMostDrops)
		{
			want = want * kAvPxRainMostDrops / wanted;   // at most 2^50 / 41,000,000 x 1000, far inside 64 bits
			want = want > 0 ? want : 1;
		}

		int const left = kAvPxRainMostDrops - used;
		rain.firstDrop = used;
		rain.drops = want < left ? (int)want : left;
		used += rain.drops;

		LogString("AvPx data, " + std::string(file) + ": rain in module #" + std::to_string(rain.index) + " \"" + Plain(rain.module->name ? rain.module->name : "", 64)
		          + "\": x " + std::to_string(rain.xMin) + ".." + std::to_string(rain.xMax) + ", y " + std::to_string(rain.yMin) + ".." + std::to_string(rain.yMax)
		          + ", z " + std::to_string(rain.zMin) + ".." + std::to_string(rain.zMax) + ", " + std::to_string(rain.drops) + " drops"
		          + (rain.drops == 0 ? " (AvPx's " + std::to_string(kAvPxRainMostDrops) + " are all taken: it stays dry)" : ""));
	}

	if (AvPxRainModuleCount)
	{
		LogString("AvPx data, " + std::string(file) + ": rain in " + std::to_string(AvPxRainModuleCount) + " modules, " + std::to_string(used) + " of AvPx's "
		          + std::to_string(kAvPxRainMostDrops) + " drops");
	}

	AvPxRain_ForgetDrops();

	// The waterfalls: the AvPx water surface each foot lands in (the first whose height lies between the lip and the foot, under the lip),
	// and the spray drops shared out alike among the falls that spray, at most 300 each
	int sprayers = 0;

	for (int i = 0; i < AvPxFallCount; i++)
	{
		sprayers += AvPxFalls[i].spray ? 1 : 0;
	}

	int dropsUsed = 0;

	for (int i = 0; i < AvPxFallCount; i++)
	{
		AvPxFall &fall = AvPxFalls[i];

		for (int s = 0; s < AvPxWaterSurfaceCount && fall.water < 0; s++)
		{
			AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];
			int const lipMin = fall.along == 0 ? surface.xMin : surface.zMin, lipMax = fall.along == 0 ? surface.xMax : surface.zMax;
			int const otherMin = fall.along == 0 ? surface.zMin : surface.xMin, otherMax = fall.along == 0 ? surface.zMax : surface.xMax;

			if (surface.y > fall.topY && surface.y <= fall.bottomY && lipMin < fall.to && lipMax > fall.from && otherMin <= fall.at && fall.at <= otherMax)
			{
				fall.water = s;
			}
		}

		int const share = sprayers ? kAvPxFallMostSprayDrops / sprayers : 0;
		fall.firstDrop = dropsUsed;
		// About one drop to 15 cm of lip, 8 at least and 300 at most: stock's spray drops are big and glowing, so they add up, and 300 on a
		// 4.5 m lip were one white blob (bed831eb's run, 2026-11-29)
		int const wanted = (fall.to - fall.from) / 150 < 8 ? 8 : ((fall.to - fall.from) / 150 > 300 ? 300 : (fall.to - fall.from) / 150);
		fall.drops = fall.spray ? (share < wanted ? share : wanted) : 0;
		dropsUsed += fall.drops;

		LogString("AvPx data, " + std::string(file) + ": waterfall " + std::to_string(i + 1) + ": " + std::to_string(fall.drops) + " spray drops, "
		          + (fall.water >= 0 ? "ripples on water surface " + std::to_string(fall.water + 1) + " at y " + std::to_string(AvPxWaterSurfaces[fall.water].y)
		                             : std::string("no AvPx water at its foot, so no ripples")));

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

	// The card's tiles (AvPxWater_DrawOnCard): every surface at stock's squares. Only one that would need more than kAvPxWaterMostTiles tiles
	// (a hostile file's) gets bigger squares, until it fits; it is never left out for its size
	for (int i = 0; i < AvPxWaterSurfaceCount; i++)
	{
		AvPxWaterSurface &surface = AvPxWaterSurfaces[i];
		long long const width = surface.xMax - surface.xMin, depth = surface.zMax - surface.zMin;   // each at most 2^25: the bounds above

		for (;;)
		{
			long long const span = (long long)kAvPxWaterTileSquares * surface.square;
			long long const across = (width + span - 1) / span, deep = (depth + span - 1) / span;

			if (across * deep <= kAvPxWaterMostTiles)
			{
				surface.tilesX = (int)across;
				surface.tilesZ = (int)deep;
				break;
			}

			surface.square *= 2;   // a tile covers the whole surface by 2^25 / 127 < 2^19, so this stays small
		}

		LogString("AvPx data, " + std::string(file) + ": water surface " + std::to_string(i + 1) + ": " + std::to_string(surface.tilesX) + " x "
		          + std::to_string(surface.tilesZ) + " tiles on the card, squares of " + std::to_string(surface.square) + " units");
	}
}
