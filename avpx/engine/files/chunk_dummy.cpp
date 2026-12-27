// AvP port by Barry Duncan.
// Modified 2026-12-06 for the AvP port:
//   a dummy object's size and its text's count their names with NameBytesInChunk, the bytes CHUNK_FILL_STRING writes for them (chunk.hpp)
// Modified 2026-11-03 for the AvP port:
//   removed code only the level editor used: the game itself never runs it
//   a name is only read as far as the end of its chunk
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   a dummy object and its box have to be inside the level, as CheckPlace in chunk.hpp says
//   a dummy object's turn has to fit, as CheckTurn in chunk.hpp says

#include "chunk_dummy.hpp"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(chunk_dummy)


RIF_IMPLEMENT_DYNCREATE("DUMMYOBJ",Dummy_Object_Chunk)

CHUNK_WITH_CHILDREN_LOADER("DUMMYOBJ",Dummy_Object_Chunk)
/*
Children for Dummy_Object_Chunk :

"DUMOBJDT"	Dummy_Object_Data_Chunk
"DUMOBJTX"	Dummy_Object_Text_Chunk
*/



Dummy_Object_Data_Chunk* Dummy_Object_Chunk::get_data_chunk()
{
	return (Dummy_Object_Data_Chunk*) lookup_single_child("DUMOBJDT");
}


// Dummy_Object_Chunk::get_text: Gives the text of the dummy object, which is the text of its DUMOBJTX child, or 0 if it has none.
const char* Dummy_Object_Chunk::get_text()
{
	//find the text
	Dummy_Object_Text_Chunk* text_chunk = (Dummy_Object_Text_Chunk*) lookup_single_child("DUMOBJTX");
	if(!text_chunk)
	{
		//no text
		return NULL;
	}
	
	return text_chunk->get_text();
}


//////////////////////////////Dummy_Object_Data_Chunk////////////////////////////////

// The reader of DUMOBJDT chunks, Dummy_Object_Data_Chunk, inside any chunk, holding at least 52 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes. Reads the place, the two corners of the box, the turn and the name. The place and the corners have to be inside the level (CheckPlace), the turn has to fit (CheckTurn), and the name is copied only as far as the end of the chunk.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("DUMOBJDT",Dummy_Object_Data_Chunk,52)


Dummy_Object_Data_Chunk::Dummy_Object_Data_Chunk(Chunk_With_Children* parent,const char* data,size_t const chunk_bytes)
:Chunk(parent,"DUMOBJDT")
{
	char const * const chunk_start = data;
	CHUNK_EXTRACT(location,ChunkVectorInt)
	CHUNK_EXTRACT(min_extents,ChunkVectorInt)
	CHUNK_EXTRACT(max_extents,ChunkVectorInt)
	CheckPlace(location);
	CheckPlace(min_extents);
	CheckPlace(max_extents);
	CHUNK_EXTRACT(orientation,ChunkQuat)
	CheckTurn(orientation);
	CHUNK_EXTRACT_STRING(name,chunk_start,chunk_bytes)
}


// Dummy_Object_Data_Chunk::~Dummy_Object_Data_Chunk: Frees the name.
Dummy_Object_Data_Chunk::~Dummy_Object_Data_Chunk()
{
	delete[] name;
}


// Dummy_Object_Data_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Dummy_Object_Data_Chunk::fill_data_block(char* data)
{
	CHUNK_FILL_START
	
	CHUNK_FILL(location,ChunkVectorInt)
	CHUNK_FILL(min_extents,ChunkVectorInt)
	CHUNK_FILL(max_extents,ChunkVectorInt)
	CHUNK_FILL(orientation,ChunkQuat)
	CHUNK_FILL_STRING(name)

}


// Dummy_Object_Data_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the 12-byte header, the place, the two corners of the box and the turn, and the name (NameBytesInChunk).
size_t Dummy_Object_Data_Chunk::size_chunk()
{
	chunk_size=12+3*sizeof(ChunkVectorInt)+sizeof(ChunkQuat);
	chunk_size+=NameBytesInChunk(name);   // what CHUNK_FILL_STRING writes for it (no name is 0 bytes of it: an empty name is read as none, CopyOptionalNameFromChunk)
	return chunk_size;
}

/////////////////////////////////////////////////////////////////////////////////////
//////////////////////////////Dummy_Object_Text_Chunk////////////////////////////////

// The reader of DUMOBJTX chunks, Dummy_Object_Text_Chunk, inside any chunk. Reads the text (the user text made in 3ds Max), copied only as far as the end of the chunk.
RIF_IMPLEMENT_DYNCREATE("DUMOBJTX",Dummy_Object_Text_Chunk)

Dummy_Object_Text_Chunk::Dummy_Object_Text_Chunk(Chunk_With_Children* parent,const char* data,size_t const chunk_bytes)
:Chunk(parent,"DUMOBJTX")
{
	CHUNK_EXTRACT_STRING(text,data,chunk_bytes)
}


// Dummy_Object_Text_Chunk::~Dummy_Object_Text_Chunk: Frees the text.
Dummy_Object_Text_Chunk::~Dummy_Object_Text_Chunk()
{
	delete[] text;
}

// Dummy_Object_Text_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Dummy_Object_Text_Chunk::fill_data_block(char* data)
{
	CHUNK_FILL_START
	
	CHUNK_FILL_STRING(text)
}

// Dummy_Object_Text_Chunk::set_text: Replaces the text with a copy of _text (none when it is 0); the old text is freed.
void Dummy_Object_Text_Chunk::set_text(const char* _text)
{
	char* new_text = NULL;
	if(_text)
	{
		new_text = new char[strlen(_text)+1];
		strcpy(new_text,_text);
	}

	delete[] text;
	text = new_text;
}


// Dummy_Object_Text_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the 12-byte header and the text (NameBytesInChunk).
size_t Dummy_Object_Text_Chunk::size_chunk()
{
	chunk_size=12;
	chunk_size+=NameBytesInChunk(text);   // what CHUNK_FILL_STRING writes for it
	return chunk_size;
}
