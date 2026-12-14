// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   removed code and declarations only the level editor used: the game itself never runs them

#ifndef _fragchnk_hpp_
#define _fragchnk_hpp_

#include "chunk.hpp"
#include "chunk_type.hpp"


class Fragment_Type_Data_Chunk : public Chunk
{
public :
	
	Fragment_Type_Data_Chunk (Chunk_With_Children * const parent,const char *, size_t const);
	~Fragment_Type_Data_Chunk();
	
	size_t size_chunk ();
	void fill_data_block (char * data_start);
	

	char* frag_type_name;
	int pad1,pad2,pad3;

};

class Fragment_Type_Shape_Chunk : public Chunk
{
public:	
	
	Fragment_Type_Shape_Chunk(Chunk_With_Children* parent,const char* _name,int number,ChunkVectorInt _location);
	Fragment_Type_Shape_Chunk (Chunk_With_Children * const parent,const char *, size_t const);
	~Fragment_Type_Shape_Chunk();
	
	size_t size_chunk ();
	void fill_data_block (char * data_start);
	
	
	int num_fragments;
	ChunkVectorInt location;
	char* name;
	
	int pad1,pad2,pad3;	

};
class Fragment_Type_Sound_Chunk : public Chunk
{
public:	
	
	Fragment_Type_Sound_Chunk(Chunk_With_Children* parent);
	Fragment_Type_Sound_Chunk (Chunk_With_Children * const parent,const char *, size_t const);
	~Fragment_Type_Sound_Chunk();
	
	size_t size_chunk ();
	void fill_data_block (char * data_start);
	
	char* wav_name;   // 0 for no sound: a level can give none (added 2026-12-12 for the AvP port)
	unsigned long inner_range;
	unsigned long outer_range;
	int max_volume;
	int	pitch;
	int pad;	

};

class Fragment_Type_Chunk : public Chunk_With_Children
{
public :
	Fragment_Type_Chunk (Chunk_With_Children * const parent,const char *, size_t const);

	const char* get_name();

	// its pieces in all held to MostPiecesFromOneBreak, then its children's own step (added 2026-12-05 for the AvP port)
	virtual void post_input_processing();

};






#endif