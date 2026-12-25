#ifndef _animchnk_hpp
#define _animchnk_hpp
#include "chunk.hpp"
#include "chunk_type.hpp"

struct TEXANIM;


// The animation of the textures of the polygons of a shape, as a TEXTANIM chunk: a count of polygons, then for each polygon (see TEXANIM) its sequences of frames (see FrameList). Every polygon in it is a triangle.
class Animation_Chunk : public Chunk
{
public :
	Animation_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes an empty chunk with no animated polygons.
	Animation_Chunk(Chunk_With_Children* parent);
	// Frees the animated polygons.
	~Animation_Chunk();
	
	// Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
	virtual BOOL output_chunk (HANDLE &hand);
	
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

	int NumPolys; //with animation in this shape
	TEXANIM** AnimList;
	
};

#define txa_flag_nointerptofirst 0x80000000

// One sequence of frames of a texture animation: its speed and flags, the number of frames, the frame it is on, the texture number of each frame, the texture coordinates of each corner for each frame, and two spare numbers.
struct FrameList
{
	// Frees the texture numbers and the coordinates.
	~FrameList();
	// Makes an empty sequence for the animated polygon p: a speed of 65536, no flags or frames, and not on any frame yet (CurFrame is -1).
	FrameList(TEXANIM*);
	int Speed;
	int Flags;
	
	int NumFrames;
	int CurFrame;
	TEXANIM* parent;

	int* Textures;
	int* UVCoords;
	int spare1,spare2;
};

#define AnimFlag_NotPlaying 0x00000001
// The texture animation of one polygon: its shape and polygon, its number of corners, an ID and an identifier, flags, its sequences (see FrameList) and the sequence it is on.
struct TEXANIM
{
	// Makes an animation of no polygon: three corners, no sequences, not on any sequence yet (CurSeq is -1), no flags.
	TEXANIM();
	// Frees the sequences.
	~TEXANIM();

	int shape;
	int poly;
	int NumVerts;
	int ID;
	int NumSeq;//number of sequences
	int CurSeq;
	int AnimFlags;
	int Identifier;
	FrameList** Seq;

	// Whether every picture the animation shows is a real one: the texture number of every frame must be 0 to max_index and have a picture in image_numbers (not -1). With no image_numbers the answer is no.
	bool ImagesAreKnown(int max_index, int const * image_numbers) const;
};

#endif
