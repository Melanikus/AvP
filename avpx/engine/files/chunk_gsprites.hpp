// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   removed code and declarations only the level editor used: the game itself never runs them
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit

#ifndef _included_gsprchnk_hpp_
#define _included_gsprchnk_hpp_

#include "chunk.hpp"
#include "mishchnk.hpp"

class AllSprites_Header_Chunk;

// All the sprites of a level, as an RSPRITES chunk: its children are a header (ASPRHEAD) and the sprites themselves (SPRIHEAD chunks). It can be marked as locked by someone, and keeps the name of the one who locked it in its header.
class AllSprites_Chunk : public Lockable_Chunk_With_Children
{
public:

	// constructor from buffer
	AllSprites_Chunk (Chunk_With_Children * const parent,const char *, size_t const);

	// Gives the header chunk (ASPRHEAD) among its children, or 0 if it has none.
	AllSprites_Header_Chunk * get_header();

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

// The header of all the sprites of a level, as an ASPRHEAD chunk: flags, the name of the one who locked it (up to 16 letters) and a version number.
class AllSprites_Header_Chunk : public Chunk
{
public:
	// constructor from buffer
	AllSprites_Header_Chunk (Chunk_With_Children * parent, const char * pdata, size_t psize);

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

	friend class AllSprites_Chunk;
	friend class File_Chunk;

	int flags;

	int version_no;

	char lock_user[17];
	

	
	
};
	



#endif // _included_gsprchnk_hpp_