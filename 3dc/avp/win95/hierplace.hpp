// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   removed the declaration of unused code for making new level files; added a check on the sequence numbers a
//   level file gives
//   a placed hierarchy checks what kind of strategy it holds
// Modified 2026-12-01 by Melanikus for the AvP port:
//   a placed hierarchy gives its strategy as the hierarchy kind only when it is that kind (get_hierarchy_strategy)

#ifndef _hierplace_hpp
#define _hierplace_hpp 1

#include "chunk.hpp"
#include "chunk_type.hpp"

class Placed_Hierarchy_Data_Chunk;
class HierarchyStrategy;

class Placed_Hierarchy_Chunk : public Chunk_With_Children
{
public :

	Placed_Hierarchy_Chunk(Chunk_With_Children * const parent,const char* ,const size_t);

	// Refuses the level if its strategy isn't the hierarchy kind. See the .cpp.
	virtual void post_input_processing();


	Placed_Hierarchy_Data_Chunk* get_data_chunk()
	{
		return (Placed_Hierarchy_Data_Chunk*)lookup_single_child("PLACHIDT");
	}

	// The placed hierarchy's strategy (AVPSTRAT) when it is the hierarchy kind (StratHierarchy), and 0 when there is none or it is
	// any other kind. See the .cpp.
	HierarchyStrategy* get_hierarchy_strategy();
};

class  Placed_Hierarchy_Data_Chunk : public Chunk
{
public :	
	Placed_Hierarchy_Data_Chunk(Chunk_With_Children* parent,const char* , const size_t);
	~Placed_Hierarchy_Data_Chunk();

	void fill_data_block(char*);
	size_t size_chunk();



	char* name;
	
	int hierarchy_index;

	ChunkVectorInt location;
	ChunkQuat	orientation;

	ObjectID id;

	int num_extra_data;
	int* extra_data;


};

struct Timed_Sound_Description
{
	int sound_index;
	int start_time; //in ms
	int end_time; //in ms
};


#define  HierarchySequenceFlag_Loop 0x00000001
#define  HierarchySequenceFlag_InitialSequence 0x00000002
#define  HierarchySequenceFlag_Playing 0x00000004
class Placed_Hierarchy_Sequence_Chunk : public Chunk
{
public:	
	Placed_Hierarchy_Sequence_Chunk(Chunk_With_Children* parent,const char* , const size_t);
	Placed_Hierarchy_Sequence_Chunk(Chunk_With_Children* parent,int _index);
	~Placed_Hierarchy_Sequence_Chunk();
	
	void fill_data_block(char*);
	size_t size_chunk();
	
	
	int index;
	int sequence;
	int sub_sequence;
	int time; //time to play sequence in ms
	int flags;
	
	int sound_list_size;
	Timed_Sound_Description* sound_list;
	

	int num_extra_data;
	int* extra_data;

	// The game keeps a list of an object's sequences, just long enough for the highest number it finds, and uses each
	// sequence's number as its place in that list. The number comes straight from the level file, so it could be
	// anything, with the same dangers as Indexed_Sound_Chunk::index_is_valid describes. The game's own files only use
	// 0, so this limit leaves plenty of room. Anything using index as a place in a list must skip a sequence that fails.
	static const int Max_Sequence_Number = 4095;
	bool index_is_valid() const { return index >= 0 && index <= Max_Sequence_Number; }
};


#endif