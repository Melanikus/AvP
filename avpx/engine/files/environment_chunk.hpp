// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   added LevelScaleLeast and LevelScaleMost, the least and most scale a level may give, held as it's read, and LevelScaleWithin, the
//   one rule that holds it, for the reader and the level editor
// Modified 2026-12-06 for the AvP port:
//   the friend RIF_File_Chunk is gone with its class (mishchnk.cpp)
// Modified 2026-11-03 for the AvP port:
//   removed code and declarations only the level editor used: the game itself never runs them
//   a level's paths each need a number of their own
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   a level's scale is read in environment_chunk.cpp, where it's checked

#ifndef _envchunk_hpp
#define _envchunk_hpp 1

#include "chunk.hpp"
#include "chunk_type.hpp"
#include "mishchnk.hpp"


class Environment_Data_Header_Chunk;

// The environment of a level, as a REBENVDT chunk: its children are the scale, the game modes with their palettes, lighting tables and bitmaps, the lights, the special objects, the sound directory and the other settings of the level. It can be marked as locked by someone, and keeps the name of the one who locked it in its header.
class Environment_Data_Chunk : public Lockable_Chunk_With_Children
{
public:

	// constructor from buffer
	Environment_Data_Chunk (Chunk_With_Children * const parent,const char *, size_t const);

	// Gives the header child (ENDTHEAD), or 0 if there is none.
	Environment_Data_Header_Chunk * get_header();

	// functions for the locking functionality

	// Writes the name of the one who locked this chunk into its header: the first 16 letters of user, ended with a zero byte. With no header it does nothing.
	void set_lock_user(char *);
	
	// Run once the whole level has been read: if the header says the chunk is locked, marks it as locked from outside (external_lock), then does what every chunk with children does.
	void post_input_processing();

private:

	friend class File_Chunk;
	friend class GodFather_Chunk;




};

///////////////////////////////////////////////

// The header of the environment of a level, as an ENDTHEAD chunk: flags, the name of the one who locked it (up to 16 letters) and a version number.
class Environment_Data_Header_Chunk : public Chunk
{
public:
	// constructor from buffer
	Environment_Data_Header_Chunk (Chunk_With_Children * parent, const char * pdata, size_t psize);

	// The chunk always takes 36 bytes: its 12-byte header and 24 bytes of data. Keeps that in chunk_size.
	virtual size_t size_chunk ()
	{
		chunk_size = 36;
		return chunk_size;
	}

	// Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
	virtual BOOL output_chunk (HANDLE &);

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	// Run before the chunk is written out: adds 1 to the version number.
	void prepare_for_output();

private:

	friend class Environment_Data_Chunk;
	friend class File_Chunk;

	int flags;

	int version_no;

	char lock_user[17];
	
	
	
};
	
///////////////////////////////////////////////

// The least and the most a level's scale may be: the reader holds the scale a file gives to these (environment_chunk.cpp). The
// bound was chosen 2026-12-12: a light's place, up to 2^25 (twice FarthestPlace, chunk.hpp), times
// 16 is 2^29, a quarter of the most a whole number holds, which leaves room for the sums the game and the level editor make with it;
// and the level editor divides by the scale too, where 1/16 does the same. The game's own levels use 0.8 or 0.9, and the community's
// maps 0.45 to 10, inside it. (Added 2026-12-12 for the AvP port.)
constexpr double LevelScaleLeast = 1.0 / 16.0;
// The most a level's scale may be: 16.
constexpr double LevelScaleMost = 16.0;

static_assert(2.0 * FarthestPlace * LevelScaleMost <= 536870912.0 && 2.0 * FarthestPlace / LevelScaleLeast <= 536870912.0,
              "a light's place at the most or the least scale has to stay within 2^29");

// A real scale above 0, held from LevelScaleLeast to LevelScaleMost; any other is given back as it is, for whoever asks to refuse it.
// The reader holds the scale a level gives with this (environment_chunk.cpp), and the level editor holds with it a scale it reads from
// its own copy of a level's bytes, so the two can't disagree. Whether it's a real number is told from its bits (real_numbers.h), as
// the game's fast arithmetic (/fp:fast) isn't promised to compare NaN properly. (Added 2026-12-12 for the AvP port.)
inline double LevelScaleWithin(double scale)
{
	if (!IsRealNumber(scale) || !(scale > 0.0))
	{
		return scale;
	}

	return scale > LevelScaleMost ? LevelScaleMost : (scale < LevelScaleLeast ? LevelScaleLeast : scale);
}

// The scale of a level, as an ENVSDSCL chunk: one number with a fraction (a double) that the game multiplies every place, size and distance of the level by as it sets the level up. A scale above 0 is held from 1/16 to 16 as it is read; one that is not a real number above 0 refuses the level.
class Environment_Scale_Chunk : public Chunk
{

public:

	// constructor from data
	Environment_Scale_Chunk (Environment_Data_Chunk * parent, double _scale)
	: Chunk (parent, "ENVSDSCL"),
	scale (_scale)
	{}
	
	// constructor from buffer: the scale is checked and held there (environment_chunk.cpp)
	Environment_Scale_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);
	
	// The chunk always takes 20 bytes: its 12-byte header and the scale. Keeps that in chunk_size.
	virtual size_t size_chunk ()
	{
		chunk_size = 20;
		return chunk_size;
	}

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);
	
	const double scale;

private:

	friend class Environment_Data_Chunk;

	
	
	
};

///////////////////////////////////////////////

// The special objects of a level, as a SPECLOBJ chunk: its children are generators, sound objects, virtual objects, power cables, player starts, paths, particle generators, placed hierarchies, camera origins, decals and waypoints.
class Special_Objects_Chunk : public Chunk_With_Children
{

public:

	// A new one, made by the program.
	Special_Objects_Chunk(Chunk_With_Children * parent)
	: Chunk_With_Children (parent, "SPECLOBJ")
	{}
	// constructor from buffer
	Special_Objects_Chunk (Chunk_With_Children * const parent,const char *, size_t const);

	// Refuses the level if two of its paths have one number. See the .cpp.
	virtual void post_input_processing();
private:

	friend class Environment_Data_Chunk;
	friend class AVP_Generator_Chunk;



};

///////////////////////////////////////////////
class Environment_Acoustics_Chunk : public Chunk
{
public:
	Environment_Acoustics_Chunk(Environment_Data_Chunk * parent);   // a new one, made by the program
	// Reads the chunk from its bytes (it holds at least 12): the index of the environment, the amount of echo and a spare number. An amount of echo that is not a real number refuses the level.
	Environment_Acoustics_Chunk(Chunk_With_Children* parent, const char * data, size_t );	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char*);
	// The chunk always takes 24 bytes: its 12-byte header and 12 bytes of data. Keeps that in chunk_size.
	virtual size_t size_chunk()
	{return chunk_size=24;}

	int env_index; 
	float reverb;
	int spare;
private:
	friend class Environment_Data_Chunk;
	


};
///////////////////////////////////////////////
class Sound_Directory_Chunk : public Chunk
{
public :
	Sound_Directory_Chunk(Environment_Data_Chunk* parent,const char* dir);   // a new one, made by the program
	// Frees the name of the directory.
	~Sound_Directory_Chunk();
	// constructor from buffer
	Sound_Directory_Chunk (Chunk_With_Children * const parent,const char *, size_t const);
	char* directory;

	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the 12-byte header and the name of the directory with its zero byte, brought to a multiple of 4.
	size_t size_chunk()
	{
		return (chunk_size =12 + ((strlen (directory)+4)&~3));
	}

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block(char* data_start);

private:

	friend class Environment_Data_Chunk;



};

/////////////////////Available shape set collections////////////////////////////////////////
class Random_Texture_ID_Chunk : public Chunk
{
public :
	Random_Texture_ID_Chunk(Chunk_With_Children* parent,const char* _name);   // a new one with a name
	// Reads the chunk from its bytes: the name (a set without a name refuses the level), a count of numbers (measured against the bytes left, ReadListCount) and that many numbers, then two spare numbers, which are 0 if they are not inside the chunk.
	Random_Texture_ID_Chunk(Chunk_With_Children* parent,const char* data, size_t);
	// Frees the name.
	~Random_Texture_ID_Chunk();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block(char* data);
	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: 24, plus 4 for each number, plus what the name takes (NameBytesInChunk).
	size_t size_chunk();

	char* name;
	List<int> random_types;
	
	int spare1,spare2;

};
#endif