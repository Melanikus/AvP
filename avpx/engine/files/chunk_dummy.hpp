// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   removed the declarations of code only the level editor used: the game itself never runs it

#ifndef _DummyObjectChunk_hpp
#define _DummyObjectChunk_hpp 1

#include "chunk.hpp"
#include "list_tem.hpp"
#include "chunk_type.hpp"

class Dummy_Object_Data_Chunk;

// A dummy object, a marker placed in a level, as a DUMMYOBJ chunk: its children are its data (DUMOBJDT: its name, place, turn and box) and its text (DUMOBJTX).
class Dummy_Object_Chunk : public Chunk_With_Children
{
public:

	// constructor from buffer
	Dummy_Object_Chunk (Chunk_With_Children * const parent,const char *, size_t const);

	Dummy_Object_Data_Chunk * get_data_chunk();//gets data chunk (name and location)

	const char* get_text(); //get text attached to a dummy object
	
};

//chunk containing  name and location of dummy object
class  Dummy_Object_Data_Chunk : public Chunk
{
public :
	Dummy_Object_Data_Chunk (Chunk_With_Children * parent, const char * data, size_t );   // reads it from its bytes in the file
	// Frees the name.
	~Dummy_Object_Data_Chunk();


/*------------------------**
** Main dummy object data **
**------------------------*/
	char* name;
	
	ChunkVectorInt location;
	ChunkQuat orientation;
	
	ChunkVectorInt min_extents;
	ChunkVectorInt max_extents;
/*------------------------**
** Main dummy object data **
**------------------------*/

	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the 12-byte header, the place, the two corners of the box and the turn, and the name (NameBytesInChunk).
	size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block (char * data);

private :

	friend class Dummy_Object_Chunk;

};


//contains the 'user text' from 3dsmax
class Dummy_Object_Text_Chunk : public Chunk
{
public :
	Dummy_Object_Text_Chunk(Chunk_With_Children * parent, const char * data, size_t );   // reads it from its bytes in the file
	// Frees the text.
	~Dummy_Object_Text_Chunk();

	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the 12-byte header and the text (NameBytesInChunk).
	size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block (char * data);


	// Gives the text, or 0 when there is none.
	const char* get_text() {return text;}
	// Replaces the text with a copy of _text (none when it is 0); the old text is freed.
	void set_text(const char* _text);

private :
	char* text;

};


#endif