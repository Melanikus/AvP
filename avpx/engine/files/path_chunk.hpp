// Modified 2026-11-04 for the AvP port:
//   says how many numbers a path can have

#ifndef pathchnk_hpp
#define pathchnk_hpp 1

#include "chunk.hpp"
#include "chunk_type.hpp"
#include "chunk_object.hpp"

#define PathPointFlag_InterpolatedPoint 0x00000001
#define PathPointFlag_LocationValid     0x00000002

// One point of a path: the index of the module it is in, its place in the world, flags (PathPointFlag_InterpolatedPoint and PathPointFlag_LocationValid) and a spare number.
struct ChunkPathPoint
{
	int module_index;
	ChunkVectorInt location; //relative to world
	int flags,spare2;
};


#define PathFlag_LoopPath 0x00000001
#define PathFlag_BackAndForth 0x00000002

// A path's number is its place in the game's list of paths, and a switch can only name a path up to 255.
enum { MostPathNumbers = 256 };
 
// A path, as an AVPPATH2 chunk: its name, its number (PathID, from 0 to MostPathNumbers - 1), flags (PathFlag_LoopPath and PathFlag_BackAndForth), a spare number and a list of points (see ChunkPathPoint). The count of points is measured against the bytes left (ReadListCount), each point has to be inside the level (CheckPlace), and a number outside its range refuses the level.
class AVP_Path_Chunk : public Chunk
{
	public :
	AVP_Path_Chunk(Chunk_With_Children*,const char *,size_t);   // reads it from its bytes in the file
	// Makes an empty path: no name, number 0, no flags, no points.
	AVP_Path_Chunk(Chunk_With_Children*);
	// Frees the name and the points.
	~AVP_Path_Chunk();

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

	int PathLength;
	ChunkPathPoint* Path;
	
	char* PathName;
	int PathID;
	int flags,spare2;	


};

#endif