// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   removed the declaration of unused code for making new level files; added a check on the sequence numbers a
//   level file gives
//   a placed hierarchy checks what kind of strategy it holds
// Modified 2026-12-01 for the AvP port:
//   a placed hierarchy gives its strategy as the hierarchy kind only when it is that kind (get_hierarchy_strategy)

#ifndef _hierplace_hpp
#define _hierplace_hpp 1

#include "chunk.hpp"
#include "chunk_type.hpp"

class Placed_Hierarchy_Data_Chunk;
class HierarchyStrategy;

// A hierarchy (a model with moving parts) placed in a level, as a PLACHIER chunk: its children are its data (PLACHIDT), its sequences (PLHISEQU), sounds by number (INDSOUND) and a strategy (AVPSTRAT).
class Placed_Hierarchy_Chunk : public Chunk_With_Children
{
public :

	Placed_Hierarchy_Chunk(Chunk_With_Children * const parent,const char* ,const size_t);   // reads it from its bytes in the file

	// Refuses the level if its strategy isn't the hierarchy kind. See the .cpp.
	virtual void post_input_processing();


	// Gives the data child (PLACHIDT), or 0 if there is none.
	Placed_Hierarchy_Data_Chunk* get_data_chunk()
	{
		return (Placed_Hierarchy_Data_Chunk*)lookup_single_child("PLACHIDT");
	}

	// The placed hierarchy's strategy (AVPSTRAT) when it is the hierarchy kind (StratHierarchy), and 0 when there is none or it is
	// any other kind. See the .cpp.
	HierarchyStrategy* get_hierarchy_strategy();
};

// The data of a placed hierarchy, as a PLACHIDT chunk: its name, the index of the hierarchy, where it stands (location), its turn (orientation), an ID and a list of extra numbers. The chunk has to be exactly as long as its name, its numbers and its list of extra numbers; else the level is refused and the chunk is left with no name and no list.
class  Placed_Hierarchy_Data_Chunk : public Chunk
{
public :	
	Placed_Hierarchy_Data_Chunk(Chunk_With_Children* parent,const char* , const size_t);   // reads it from its bytes in the file
	// Frees the name and the extra numbers.
	~Placed_Hierarchy_Data_Chunk();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block(char*);
	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: its header and numbers, 4 for the count of extra numbers and 4 for each of them, and the name with its zero byte brought to a multiple of 4 (4 bytes when there is no name).
	size_t size_chunk();



	char* name;
	
	int hierarchy_index;

	ChunkVectorInt location;
	ChunkQuat	orientation;

	ObjectID id;

	int num_extra_data;
	int* extra_data;


};

// A sound by number (sound_index) that plays between two times, start_time and end_time, both in milliseconds.
struct Timed_Sound_Description
{
	int sound_index;
	int start_time; //in ms
	int end_time; //in ms
};


#define  HierarchySequenceFlag_Loop 0x00000001
#define  HierarchySequenceFlag_InitialSequence 0x00000002
#define  HierarchySequenceFlag_Playing 0x00000004
// One sequence of a placed hierarchy, as a PLHISEQU chunk: its index, the sequence number and the sub-sequence number, the time to play it in milliseconds, flags (HierarchySequenceFlag_Loop, HierarchySequenceFlag_InitialSequence and HierarchySequenceFlag_Playing), a list of timed sounds and a list of extra numbers. The chunk has to be exactly as long as its five numbers, its two counts and its two lists; else the level is refused.
class Placed_Hierarchy_Sequence_Chunk : public Chunk
{
public:	
	Placed_Hierarchy_Sequence_Chunk(Chunk_With_Children* parent,const char* , const size_t);   // reads it from its bytes in the file
	// Makes a sequence with this index: sequence and sub-sequence 0, a time of 1000, no flags, no sounds and no extra numbers.
	Placed_Hierarchy_Sequence_Chunk(Chunk_With_Children* parent,int _index);
	// Frees the extra numbers and the sounds.
	~Placed_Hierarchy_Sequence_Chunk();
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block(char*);
	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: 36, plus 12 for each sound, plus 4 for the count of extra numbers and 4 for each of them.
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
	// Whether index can be used as a place in the list of an object's sequences: from 0 to Max_Sequence_Number (4095).
	bool index_is_valid() const { return index >= 0 && index <= Max_Sequence_Number; }
};


#endif