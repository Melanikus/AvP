// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing
//   a level's scale is held from 1/16 to 16 as it's read, and the level loads, with the log saying so (the bound set
//   2026-12-12); one that isn't a real number above 0 refuses the level, and now the log says so
// Modified 2026-12-06 for the AvP port:
//   a set of random textures' size counts its name with NameBytesInChunk, the bytes CHUNK_FILL_STRING writes for it (chunk.hpp)
// Modified 2026-11-03 for the AvP port:
//   removed code only the level editor used: the game itself never runs it;
//   text is copied using its exact measured length, so it always fits
//   counted lists are measured against their chunks before they're made
//   a level's paths each need a number of their own
//   a lift in another level file is no longer one of its children
//   a name is only read as far as the end of its chunk
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk
//   a level's scale has to be from 0.5 to 1
//   a level's amount of echo has to be a real number
//   a set of random textures has to have a name
//   whether a level's scale is a real number is asked of real_numbers.h, the game's one rule for it
//   a level's scale may be any real number above 0, with every value it multiplies held as the level is set up (level_scale.h)

#include "chunk.hpp"
#include "environment_chunk.hpp"
#include "real_numbers.h"
#include "path_chunk.hpp"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(environment_chunk)

// Class Environment_Data_Chunk functions
RIF_IMPLEMENT_DYNCREATE("REBENVDT",Environment_Data_Chunk)

// constructor from buffer
LOCKABLE_CHUNK_WITH_CHILDREN_LOADER("REBENVDT",Environment_Data_Chunk)
/*
Children for Enviornment_Data_Chunk :

"ENVSDSCL"		Environment_Scale_Chunk
"GAMEMODE"		Environment_Game_Mode_Chunk
"ENVPALET"		Environment_Palette_Chunk
"ENVTXLIT"		Environment_TLT_Chunk
"TLTCONFG"		TLT_Config_Chunk
"CLRLOOKP"		Coloured_Polygons_Lookup_Chunk
"MATCHIMG"		Matching_Images_Chunk
"BMPNAMES"		Global_BMP_Name_Chunk
"BMNAMVER"		BMP_Names_Version_Chunk
"BMNAMEXT"		BMP_Names_ExtraData_Chunk
"RIFFNAME"		RIF_Name_Chunk
"ENDTHEAD"		Environment_Data_Header_Chunk
"LIGHTSET"		Light_Set_Chunk
"PRSETPAL"		Preset_Palette_Chunk
"SPECLOBJ"		Special_Objects_Chunk
"BMPMD5ID"		Bitmap_MD5_Chunk
"GLOGENDC"		Global_Generator_Data_Chunk
"FRAGTYPE"		Fragment_Type_Chunk
"ENVACOUS"		Environment_Acoustics_Chunk
"AVPENVIR"		AVP_Environment_Settings_Chunk
"SOUNDDIR"		Sound_Directory_Chunk
"RANTEXID"		Random_Texture_ID_Chunk
*/




	

Environment_Data_Header_Chunk * Environment_Data_Chunk::get_header()
{
	return (Environment_Data_Header_Chunk *) this->lookup_single_child ("ENDTHEAD");
}	

	

// Environment_Data_Chunk::set_lock_user: Writes the name of the one who locked this chunk into its header: the first 16 letters of user, ended with a zero byte. With no header it does nothing.
void Environment_Data_Chunk::set_lock_user (char * user)
{
	Environment_Data_Header_Chunk * hdptr = get_header();

	if (!hdptr) return;

	strncpy (hdptr->lock_user, user,16);

	hdptr->lock_user[16] = 0;
}
	
// Environment_Data_Chunk::post_input_processing: Run once the whole level has been read: if the header says the chunk is locked, marks it as locked from outside (external_lock), then does what every chunk with children does.
void Environment_Data_Chunk::post_input_processing()
{
	if (get_header())
		if (get_header()->flags & GENERAL_FLAG_LOCKED)
			external_lock = TRUE;

	Chunk_With_Children::post_input_processing();
}

///////////////////////////////////////

// Class Environment_Data_Header_Chunk functions
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("ENDTHEAD",Environment_Data_Header_Chunk,24)

// from buffer
Environment_Data_Header_Chunk::Environment_Data_Header_Chunk (Chunk_With_Children * parent, const char * hdata, size_t /*hsize*/)
	: Chunk (parent, "ENDTHEAD"),
	flags (0), version_no (0)
{
	flags = *((int *) hdata);

	strncpy (lock_user, (hdata + 4), 16);
	lock_user[16] = '\0';

	version_no = *((int *) (hdata + 20));
}	

// Environment_Data_Header_Chunk::output_chunk: Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
BOOL Environment_Data_Header_Chunk::output_chunk (HANDLE & hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Environment_Data_Header_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Environment_Data_Header_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = flags;
	strncpy ((data_start + 4), lock_user, 16);

	*((int *) (data_start+20)) = version_no;
}

// Environment_Data_Header_Chunk::prepare_for_output: Run before the chunk is written out: adds 1 to the version number.
void Environment_Data_Header_Chunk::prepare_for_output()
{
	version_no ++;
}

///////////////////////////////////////

// Class Environment_Scale_Chunk functions
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("ENVSDSCL",Environment_Scale_Chunk,8)

// A level's scale is a number from the file, with a fraction, that the game multiplies every place, size and distance in the level by as it
// sets it up, turning each answer back into a whole number (projload.cpp's set_local_scale, then object_setup.cpp and chunk_load.cpp).
// The level editor multiplies and divides by it too, as it shows and moves them. It has to be a real number above 0, or the level is
// refused, with the log saying so: 0, a negative scale, NaN and endless have no meaning a level could use. A real scale above 0 is held,
// as it's read, from LevelScaleLeast to LevelScaleMost, 1/16 to 16 (environment_chunk.hpp says why), with the log saying so, and the
// level loads; every value it multiplies is still held, as the level is set up, to the bound it has at a scale of 1 (level_scale.h).
// Loading with the value held follows the rule of 2026-11-14 that a bad value is set to its most likely meaning
// (the most or the least) and the level loads; the bounds were set 2026-11-14 for each value it multiplies and 2026-12-12 for the scale itself. The
// game's own levels use 0.8 or 0.9, or none, which is 1; community maps use 0.45 to 10. (Added 2026-11-14 for the AvP port;
// before that it had to be from 0.5 to 1; held from 1/16 to 16 since 2026-12-12, as a scale of any size reached the level editor's
// whole numbers with no hold of its own.)
static double LevelScaleHeld(const char * sdata)
{
	double const read = *((double const *) sdata);

	// one that isn't a real number above 0 is given back as it is, for the constructor to refuse (LevelScaleWithin, environment_chunk.hpp)
	double const held = LevelScaleWithin(read);

	if (IsRealNumber(read) && held != read)
	{
		ReportFixedValue("a level's scale (ENVSDSCL)", sdata, read, held);
	}

	return held;
}

Environment_Scale_Chunk::Environment_Scale_Chunk (Chunk_With_Children * parent, const char * sdata, size_t /*ssize*/)
: Chunk (parent, "ENVSDSCL"),
scale ( LevelScaleHeld(sdata) )
{
	if (!IsRealNumber(scale) || !(scale > 0.0))
	{
		RefuseTheLevel(0, "level file: a level's scale (ENVSDSCL) isn't a real number above 0, so the level is refused");
	}
}

// Environment_Scale_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Environment_Scale_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((double *) data_start) = scale;
}

///////////////////////////////////////

// The reader of ENVACOUS chunks, Environment_Acoustics_Chunk, inside any chunk, holding at least 12 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes. This constructor makes the chunk with environment 0, an amount of echo of 2 and a spare number of 0.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("ENVACOUS",Environment_Acoustics_Chunk,12)

Environment_Acoustics_Chunk::Environment_Acoustics_Chunk(Environment_Data_Chunk* parent)
:Chunk(parent,"ENVACOUS")
{
	env_index=0; 
	reverb=2;
	spare=0;
}

// Environment_Acoustics_Chunk::Environment_Acoustics_Chunk: Reads the chunk from its bytes (it holds at least 12): the index of the environment, the amount of echo and a spare number. An amount of echo that is not a real number refuses the level.
Environment_Acoustics_Chunk::Environment_Acoustics_Chunk(Chunk_With_Children* parent,const char* data,size_t)
:Chunk(parent,"ENVACOUS")
{
	env_index=*(int*)data;
	data+=4;
	reverb=*(float*)data;
	data+=4;
	spare=*(int*)data;

	// The level's amount of echo has to be a real number: the game compares it to choose what it means, so each answer has to be one
	// the comparison can give. Told from its bits (real_numbers.h). (Added 2026-11-14 for the AvP port.)
	if (!IsRealNumber(reverb))
	{
		RefuseTheLevelFor(0, "the level's amount of echo (ENVACOUS)", data - 4, "isn't a real number");
	}
}

// Environment_Acoustics_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Environment_Acoustics_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*(int*)data_start=env_index;
	data_start+=4;
	*(float*)data_start=reverb;
	data_start+=4;
	*(int*)data_start=spare;
}
///////////////////////////////////////

// The reader of SOUNDDIR chunks, Sound_Directory_Chunk, inside any chunk; its constructor from bytes is below. This constructor makes the chunk for the directory called dir, of which a copy is kept.
RIF_IMPLEMENT_DYNCREATE("SOUNDDIR",Sound_Directory_Chunk)

Sound_Directory_Chunk::Sound_Directory_Chunk(Environment_Data_Chunk* parent,const char* dir)
:Chunk(parent,"SOUNDDIR")
{
	directory=new char[strlen(dir)+1];
	strcpy(directory,dir);
}

// Sound_Directory_Chunk::Sound_Directory_Chunk: Reads the name of the directory from the chunk's bytes, copied only as far as the end of the chunk.
Sound_Directory_Chunk::Sound_Directory_Chunk(Chunk_With_Children * const parent, const char* data, size_t const chunk_bytes)
:Chunk(parent,"SOUNDDIR")
{
	directory=CopyNameFromChunk(data,chunk_bytes,data);
}

// Sound_Directory_Chunk::~Sound_Directory_Chunk: Frees the name of the directory.
Sound_Directory_Chunk::~Sound_Directory_Chunk()
{
	delete[] directory;
}

// Sound_Directory_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sound_Directory_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	memcpy(data_start,directory,strlen(directory)+1);
}


///////////////////////////////////////
/////////////////////Available shape set collections////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("RANTEXID",Random_Texture_ID_Chunk)

Random_Texture_ID_Chunk::Random_Texture_ID_Chunk(Chunk_With_Children* parent,const char* _name)
:Chunk(parent,"RANTEXID")
{
	name=new char[strlen(_name)+1];
	strcpy(name,_name);
	spare1=spare2=0;
}


// Random_Texture_ID_Chunk::Random_Texture_ID_Chunk: The reader of RANTEXID chunks, Random_Texture_ID_Chunk, inside any chunk. Reads the chunk from its bytes: the name (a set without a name refuses the level), a count of numbers (measured against the bytes left, ReadListCount) and that many numbers, then two spare numbers, which are 0 if they are not inside the chunk.
Random_Texture_ID_Chunk::Random_Texture_ID_Chunk(Chunk_With_Children* parent,const char* data,size_t size)
:Chunk(parent,"RANTEXID")
{
	char const * const start = data;
	CHUNK_EXTRACT_STRING(name,start,size);

	// A set of random textures is found by its name, the kind of NPC it's for, so one with no name is refused. Every one in the game's own
	// levels has a name. (Added 2026-11-14 for the AvP port.)
	if (!name)
	{
		RefuseTheLevelFor(0, "a set of random textures (RANTEXID)", start, "has no name, which every set must have");
	}
	
	int type;
	int const num_types=ReadListCount(start,data,size,sizeof(int));
	for(int i=0;i<num_types;i++)
	{
		CHUNK_EXTRACT(type,int);
		random_types.add_entry(type);
	}
	spare1=ReadFromChunk<int>(start,size,data);
	spare2=ReadFromChunk<int>(start,size,data);
}

// Random_Texture_ID_Chunk::~Random_Texture_ID_Chunk: Frees the name.
Random_Texture_ID_Chunk::~Random_Texture_ID_Chunk()
{
	delete[] name;
}

// Random_Texture_ID_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Random_Texture_ID_Chunk::fill_data_block(char* data)
{
	CHUNK_FILL_START

	CHUNK_FILL_STRING(name)

	CHUNK_FILL(random_types.size(),int);
	for(LIF<int> rlif(&random_types);!rlif.done();rlif.next())
	{
		CHUNK_FILL(rlif(),int)
	}

	CHUNK_FILL(spare1,int)
	CHUNK_FILL(spare2,int)
}

// Random_Texture_ID_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: 24, plus 4 for each number, plus what the name takes (NameBytesInChunk).
size_t Random_Texture_ID_Chunk::size_chunk()
{
	chunk_size=12+12+random_types.size()*4;
	chunk_size+=NameBytesInChunk(name);   // what CHUNK_FILL_STRING writes for it
	return chunk_size;
}
///////////////////////////////////////




//Class Special_Objects_Chunk :
RIF_IMPLEMENT_DYNCREATE("SPECLOBJ",Special_Objects_Chunk)

CHUNK_WITH_CHILDREN_LOADER("SPECLOBJ",Special_Objects_Chunk)

// A path's number is its place in the game's list of paths. Two paths with one number would share that place, and the second one's shorter list would then be
// filled to the length of the first. So each number can only be used once. A number outside the list has refused the level already: see AVP_Path_Chunk.
void Special_Objects_Chunk::post_input_processing()
{
	bool number_taken[MostPathNumbers] = { false };

	List<Chunk *> paths;
	lookup_child ("AVPPATH2", paths);

	for (LIF<Chunk *> path (&paths); !path.done(); path.next())
	{
		int const number = path()->r_u_miscellaneous() ? -1 : ((AVP_Path_Chunk *) path())->PathID;

		if (number < 0 || number >= MostPathNumbers)
		{
			continue;
		}

		if (number_taken[number])
		{
			RefuseTheLevelFor(0, "a path's number (AVPPATH2)", 0, "is given to two paths");
		}

		number_taken[number] = true;
	}

	Chunk_With_Children::post_input_processing();
}
/*
Children for Special_Objects_Chunk :
"AVPGENER"		AVP_Generator_Chunk
"SOUNDOB2"		Sound_Object_Chunk
"VIOBJECT"		Virtual_Object_Chunk
"AVPCABLE"		AVP_Power_Cable_Chunk
"AVPSTART"		AVP_Player_Start_Chunk
"AVPPATH2"		AVP_Path_Chunk
"AVPGENEX"		AVP_Generator_Extra_Data_Chunk
"SOUNDEXD"		Sound_Object_Extra_Data_Chunk
"PARGENER"		AVP_Particle_Generator_Chunk
"PLACHIER"		Placed_Hierarchy_Chunk
"CAMORIGN"		Camera_Origin_Chunk
"AVPDECAL"		AVP_Decal_Chunk
"R6WAYPNT"		R6_Waypoint_Chunk

*/


