// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   removed code only the level editor used: the game itself never runs it
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused

#include "enum_chunk.hpp"
//#include "enumsch.hpp"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(enum_chunk)

// Class Enum_Chunk functions

RIF_IMPLEMENT_DYNCREATE("REBENUMS",Enum_Chunk)
// constructor from buffer
LOCKABLE_CHUNK_WITH_CHILDREN_LOADER("REBENUMS",Enum_Chunk)
/*
Children for Enum_Chunk :

"ENUMHEAD"	Enum_Header_Chunk
"BMPENUMS"	BMP_Enums_Chunk
*/



	

Enum_Header_Chunk * Enum_Chunk::get_header()
{
	
	return (Enum_Header_Chunk *) this->lookup_single_child ("ENUMHEAD");
}	

	

// Enum_Chunk::set_lock_user: Writes the name of the one who locked this chunk into its header: the first 16 letters of user, ended with a zero byte. With no header it does nothing.
void Enum_Chunk::set_lock_user (char * user)
{
	Enum_Header_Chunk * hdptr = get_header();

	if (!hdptr) return;

	strncpy (hdptr->lock_user, user,16);

	hdptr->lock_user[16] = 0;
}
	
// Enum_Chunk::post_input_processing: Run once the whole level has been read: if the header says the chunk is locked, marks it as locked from outside (external_lock), then does what every chunk with children does.
void Enum_Chunk::post_input_processing()
{
	if (get_header())
		if (get_header()->flags & GENERAL_FLAG_LOCKED)
			external_lock = TRUE;

	Chunk_With_Children::post_input_processing();

}

///////////////////////////////////////

// Class Enum_Header_Chunk functions
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("ENUMHEAD",Enum_Header_Chunk,24)

// from buffer
Enum_Header_Chunk::Enum_Header_Chunk (Chunk_With_Children * parent, const char * hdata, size_t /*hsize*/)
	: Chunk (parent, "ENUMHEAD"),
	flags (0), version_no (0)
{
	flags = *((int *) hdata);

	strncpy (lock_user, (hdata + 4), 16);
	lock_user[16] = '\0';

	version_no = *((int *) (hdata + 20));
}	

// Enum_Header_Chunk::output_chunk: Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
BOOL Enum_Header_Chunk::output_chunk (HANDLE & hand)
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

// Enum_Header_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Enum_Header_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = flags;
	strncpy ((data_start + 4), lock_user, 16);

	*((int *) (data_start+20)) = version_no;
}

// Enum_Header_Chunk::prepare_for_output: Run before the chunk is written out: adds 1 to the version number.
void Enum_Header_Chunk::prepare_for_output()
{
	version_no ++;
}

