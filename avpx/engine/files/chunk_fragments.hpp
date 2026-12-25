// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   removed code and declarations only the level editor used: the game itself never runs them

#ifndef _fragchnk_hpp_
#define _fragchnk_hpp_

#include "chunk.hpp"
#include "chunk_type.hpp"


// Fragment_Type_Data_Chunk (FRGTYPDC): the name of a kind of fragments, what something breaks into.
class Fragment_Type_Data_Chunk : public Chunk
{
public :
	
	Fragment_Type_Data_Chunk (Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file
	~Fragment_Type_Data_Chunk();   // lets what it holds go
	
	size_t size_chunk ();   // how many bytes it takes written, its heading included
	void fill_data_block (char * data_start);   // writes its bytes into a block
	

	char* frag_type_name;
	int pad1,pad2,pad3;

};

// Fragment_Type_Shape_Chunk (FRGTYPSC): one shape a thing breaks into: how many pieces of it, where, and the shape's name.
class Fragment_Type_Shape_Chunk : public Chunk
{
public:	
	
	Fragment_Type_Shape_Chunk(Chunk_With_Children* parent,const char* _name,int number,ChunkVectorInt _location);   // a new one with a name, a count of pieces and a place
	Fragment_Type_Shape_Chunk (Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file
	~Fragment_Type_Shape_Chunk();   // lets what it holds go
	
	size_t size_chunk ();   // how many bytes it takes written, its heading included
	void fill_data_block (char * data_start);   // writes its bytes into a block
	
	
	int num_fragments;
	ChunkVectorInt location;
	char* name;
	
	int pad1,pad2,pad3;	

};
// Fragment_Type_Sound_Chunk (FRGSOUND): the sound of a thing breaking: its WAV's name, its ranges, volume and pitch.
class Fragment_Type_Sound_Chunk : public Chunk
{
public:	
	
	Fragment_Type_Sound_Chunk(Chunk_With_Children* parent);   // a new one, made by the program
	Fragment_Type_Sound_Chunk (Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file
	~Fragment_Type_Sound_Chunk();   // lets what it holds go
	
	size_t size_chunk ();   // how many bytes it takes written, its heading included
	void fill_data_block (char * data_start);   // writes its bytes into a block
	
	char* wav_name;   // 0 for no sound: a level can give none (added 2026-12-12 for the AvP port)
	unsigned long inner_range;
	unsigned long outer_range;
	int max_volume;
	int	pitch;
	int pad;	

};

// Fragment_Type_Chunk (FRAGTYPE): a kind of fragments: its name, its shapes and its sound, as children.
class Fragment_Type_Chunk : public Chunk_With_Children
{
public :
	Fragment_Type_Chunk (Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file

	const char* get_name();   // its name, from its data chunk, or none

	// its pieces in all held to MostPiecesFromOneBreak, then its children's own step (added 2026-12-05 for the AvP port)
	virtual void post_input_processing();

};






#endif