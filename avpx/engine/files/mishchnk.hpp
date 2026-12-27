// AvP port by Barry Duncan.
// Modified 2026-12-06 for the AvP port:
//   while its chunks finish loading, a file keeps its objects sorted by name, for each section of a hierarchy to find its object in
//   (find_object_while_loading)
//   RIF_File_Chunk is gone (mishchnk.cpp)
// Modified 2026-11-08 for the AvP port:
//   a file chunk read from a file keeps that file's size and MD5 sum, for the log (level_file_sum.h)
// Modified 2026-11-06 for the AvP port:
//   an empty file chunk remembers its version chunk, so that who owns it is plain to read
// Modified 2026-11-03 for the AvP port:
//   removed the declarations of code only the level editor used: the game itself never runs it
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit

#ifndef _miscchunk_hpp
#define _miscchunk_hpp 1

#include <time.h>
#include "chunk.hpp"

#include "chunk_type.hpp"
#include "level_file_sum.h"

#define UseLocalAssert FALSE
#include "ourasert.h"
#define assert(x) GLOBALASSERT(x)

#define twprintf printf

extern char * users_name;   // the name a locked chunk is given as its user (chunk.cpp)

class File_Chunk;

// Lockable_Chunk_With_Children: a chunk with children that can be locked and marked updated, in memory only (the shapes and objects the
// tools edited), and written out only when asked (the selective output).
class Lockable_Chunk_With_Children : public Chunk_With_Children
{

public:

	// A new one with a name, not locked.
	Lockable_Chunk_With_Children (Chunk_With_Children * parent, const char * identifier)
		: Chunk_With_Children (parent, identifier),
		output_chunk_for_process(FALSE),
		updated(FALSE), updated_outside(FALSE), local_lock(FALSE),
		external_lock(FALSE), deleted(FALSE)
	{}


// derived classes from this class must have the
// following functions (or it won't compile)!!

	virtual void set_lock_user(char *) = 0;   // writes the user's name into the chunk

// this function will lock the chunk if it can -
// will return true on success or if the chunk has
// already been locked locally.

	BOOL lock_chunk(File_Chunk &);   // locks it in memory

// The unlock_chunk will unlock the chunk
// if the updateyn flag is set, the updated flag will be set
// internally and the chunk may be updated on the next file update
// If there is no update, the chunk will be unlocked in the file

	BOOL unlock_chunk (File_Chunk &, BOOL updateyn);   // unlocks it, marking it updated when asked

	// Selective output functions,
	// These will output on condition of the flag, the flag will be set
	// to FALSE

	BOOL output_chunk_for_process;

	virtual size_t size_chunk_for_process();   // its size when it is to be written, else 0

	virtual void fill_data_block_for_process(char * data_start);   // its bytes when it is to be written, once


	BOOL updated;
	BOOL updated_outside;
	BOOL local_lock;
	BOOL external_lock;

	BOOL deleted;

};


///////////////////////////////////////////////

class Object_Chunk;
class Shape_Chunk;
class Dummy_Object_Chunk;
class Environment_Data_Chunk;
// A file's objects sorted by name, while its chunks finish loading (mishchnk.cpp). (Added 2026-12-06 for the AvP port.)
struct Objects_By_Name;

// File_Chunk: a whole level file (REBINFF2) read into chunks, or a new one to be written: the outermost chunk of the file.
class File_Chunk : public Chunk_With_Children
{
public:

	//constructor
	File_Chunk (const char * filename);
	File_Chunk ();   // a new, empty file

	//destructor
	~File_Chunk ();

	// file handling
	BOOL update_file ();
	BOOL write_file (const char *);   // writes the file under a name



	// the file_chunk must link all of its shapes & objects together
	// in post_input_processing

	virtual void post_input_processing();   // links its shapes and objects once it is read

	// While this file's chunks finish loading (post_input_processing): found is the first of its objects with this name, in the order
	// of its list, as a walk of the list would find it, or 0 if none has it, and the answer is true. At any other time the answer is
	// false and found is 0: the file has no sorted list then, and the caller walks the list itself. For each section of a hierarchy,
	// which names its object (Object_Hierarchy_Data_Chunk::find_object_for_this_section, hierarchy_chunk.cpp). (Added 2026-12-06 for
	// the AvP port.)
	bool find_object_while_loading (const char * name, Object_Chunk * & found) const;

	// copy string when constructed
	// to this variable
	char * filename;

	// A file chunk that starts empty starts with a version chunk, and this remembers it. A chunk joins its parent's list of children as it's made,
	// and the parent's destructor deletes everything on that list (chunk.cpp), so this is not to be freed here. It's 0 in a file chunk read from a file.
	Chunk * version_chunk;

	// The size and MD5 sum of the file this was read from, worked out from the same reads that loaded it, so that the log can say
	// which file was loaded (level_file_sum.h). Both stay 0 in a file chunk that starts empty.
	LevelFileSum file_sum;


	// some easy access functions

	void list_objects(List<Object_Chunk *> * pList);   // its objects
	void list_shapes(List<Shape_Chunk *> * pList);   // its shapes
	void list_dummy_objects(List<Dummy_Object_Chunk *> * pList);   // its stand-in objects

	Environment_Data_Chunk * get_env_data();   // its level environment, or none

	Object_Chunk* get_object_by_index(int index);   // its object of this number, or none

private:

	friend class Shape_Chunk;
	friend class Object_Chunk;
	friend class Lockable_Chunk_With_Children;

	int flags;

	int object_array_size;
	Object_Chunk** object_array;

	void build_object_array();   // numbers its objects

	// The file's objects sorted by name, only while its chunks finish loading, or none (mishchnk.cpp). (Added 2026-12-06 for the AvP
	// port.)
	Objects_By_Name const * objects_by_name_while_loading;
};

///////////////////////////////////////////////


// RIF_Version_Num_Chunk: the file's version number (RIFVERIN), one 4-byte number (its reader asks for at least 4 bytes).
class RIF_Version_Num_Chunk : public Chunk
{
public:
	// Reads the file's version number from its bytes in the file.
	RIF_Version_Num_Chunk	(Chunk_With_Children * parent, const char *data, size_t /*size*/)
	:	Chunk (parent,"RIFVERIN"), file_version_no (*((int *) data))
	{}

	int file_version_no;

// output_chunk updates the above

	virtual void fill_data_block (char * data_start);   // writes it

	virtual size_t size_chunk ()   // always 16 bytes
	{
		chunk_size = 16;
		return 16;
	}

private:

	friend class File_Chunk;
	friend class GodFather_Chunk;



	RIF_Version_Num_Chunk	(Chunk_With_Children * parent)   // a new one, version 0
	:	Chunk (parent,"RIFVERIN"), file_version_no (0)
	{}
};

///////////////////////////////////////////////

// RIF_Name_Chunk: the file's own name (RIFFNAME), read with CopyNameFromChunk, so a name with no end refuses the file.
class RIF_Name_Chunk : public Chunk
{
public:

	RIF_Name_Chunk (Chunk_With_Children * parent, const char * rname);   // a new one with a name
	~RIF_Name_Chunk();   // lets the name go
	// constructor from buffer
	RIF_Name_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);
	char * rif_name;

	virtual size_t size_chunk ()   // its heading and the name, rounded up to 4 bytes
	{
		size_t rif_name_length = strlen (rif_name);
		return (chunk_size = 12 + rif_name_length + 4 - rif_name_length%4);
	}

	virtual void fill_data_block (char * data_start);   // writes it

private:

	friend class Environment_Data_Chunk;
	friend class Environment_Game_Mode_Chunk;
	friend class Shape_External_File_Chunk;
	friend class Sprite_Header_Chunk;



};

#endif
