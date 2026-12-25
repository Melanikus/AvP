#ifndef _sprchunk_hpp
#define _sprchunk_hpp
#include "chunk.hpp"
#include "chunk_type.hpp"

// One picture of a sprite action: its texture, the centre of the picture (x and y) and four pairs of texture coordinates.
struct Frame
{
	int Texture;
	int CentreX;
	int CentreY;
	int UVCoords[4][2];
};

// The chunk that holds a whole sprite, as a SPRIHEAD chunk: its children are the parts of the sprite made for the PC, the Saturn and the PlayStation (SPRITEPC, SPRITESA, SPRITEPS), and its size, reach and version, and the lists of its pictures.
class Sprite_Header_Chunk : public Chunk_With_Children
{
public:
	Sprite_Header_Chunk(Chunk_With_Children* const parent,const char*,size_t const);   // reads it from its bytes in the file
	// Makes an empty sprite chunk that has no parent.
	Sprite_Header_Chunk()
	: Chunk_With_Children(0,"SPRIHEAD"){}
	// Makes an empty sprite chunk inside parent.
	Sprite_Header_Chunk(Chunk_With_Children* parent)
	: Chunk_With_Children(parent,"SPRIHEAD"){}

	// It had a write_file too, which nothing called; it went on 2026-12-01 (AvP issue #255). A level is written by File_Chunk::write_file.
	virtual BOOL output_chunk(HANDLE &hand);
};

// The part of a sprite made for the PC, as a SPRITEPC chunk: it holds the actions of the sprite (SPRACTIO chunks); any other child is kept as plain bytes.
class PC_Sprite_Chunk : public Chunk_With_Children
{
public:
	PC_Sprite_Chunk(Sprite_Header_Chunk* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes an empty chunk inside parent.
	PC_Sprite_Chunk(Sprite_Header_Chunk* parent)
	: Chunk_With_Children(parent,"SPRITEPC"){}
};

// The part of a sprite made for the Saturn, as a SPRITESA chunk: it holds the actions of the sprite (SPRACTIO chunks); any other child is kept as plain bytes.
class Saturn_Sprite_Chunk : public Chunk_With_Children
{
public:
	Saturn_Sprite_Chunk(Sprite_Header_Chunk* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes an empty chunk inside parent.
	Saturn_Sprite_Chunk(Sprite_Header_Chunk* parent)
	: Chunk_With_Children(parent,"SPRITESA"){}
};
// The part of a sprite made for the PlayStation, as a SPRITEPS chunk: it holds the actions of the sprite (SPRACTIO chunks); any other child is kept as plain bytes.
class Playstation_Sprite_Chunk : public Chunk_With_Children
{
public:
	Playstation_Sprite_Chunk(Sprite_Header_Chunk* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes an empty chunk inside parent.
	Playstation_Sprite_Chunk(Sprite_Header_Chunk* parent)
	: Chunk_With_Children(parent,"SPRITEPS"){}
};


#define SpriteActionFlag_FlipSecondSide 	0x00000001 //for actions where only right facing views are available
// One action of a sprite, as a SPRACTIO chunk: the action number, the number of yaws, of pitches and of frames, flags, the time of each frame, then the frames (see Frame), held in three lists, one inside the next: a list for each yaw, holding a list for each pitch, holding the frames.
class Sprite_Action_Chunk  : public Chunk
{
public:
	Sprite_Action_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes an empty action: action -1, no yaws, pitches or frames, no flags, and 200 for the time of each frame.
	Sprite_Action_Chunk(Chunk_With_Children* parent);
	// Frees the frames.
	~Sprite_Action_Chunk(); 

	// Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
	virtual BOOL output_chunk (HANDLE &hand);
	
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

public:
	
	int Action;
	int NumYaw;
	int NumPitch;
	int NumFrames;
	Frame*** FrameList;
	int Flags;
	int FrameTime;
	 
};
#define SpriteFlag_NoLight			0x00000001			
#define SpriteFlag_SemiTrans		0x00000002 //for playstation
// The size of a sprite, as a SPRISIZE chunk: a scale, the biggest y and the biggest x, a radius and flags (SpriteFlag_NoLight, SpriteFlag_SemiTrans).
class Sprite_Size_Chunk  : public Chunk
{
public:
	Sprite_Size_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes the chunk with a scale of 15.625, a biggest y of 1000, a biggest x of 500, a radius of 0 and no flags.
	Sprite_Size_Chunk(Chunk_With_Children* parent);

	// Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
	virtual BOOL output_chunk (HANDLE &hand);
	
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

public:
	
	double scale;
	double maxy; 
	double maxx;
	int radius;
	int Flags ;
};

// How far a sprite reaches, as a SPREXTEN chunk: its smallest and biggest x and y, and two spare numbers.
class Sprite_Extent_Chunk  : public Chunk
{
public:
	Sprite_Extent_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes the chunk reaching from -1000 to 1000 in x and in y, with the spare numbers 0.
	Sprite_Extent_Chunk(Chunk_With_Children* parent);

	
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

public:
	
	double minx;
	double maxx; 
	double miny;
	double maxy;
	int spare1,spare2;
};

// The version number of a sprite, as a SPRITVER chunk: one number.
class Sprite_Version_Number_Chunk  : public Chunk
{
public:
	Sprite_Version_Number_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes the chunk with version 0.
	Sprite_Version_Number_Chunk(Chunk_With_Children* parent);

	// Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
	virtual BOOL output_chunk (HANDLE &hand);
	
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

public:
	int version_num;
};

// A scale for each picture of a sprite, as a SPRBMPSC chunk: a count, then that many scales (numbers with a fraction). The count is measured against the bytes left (ReadListCount).
class Sprite_Bitmap_Scale_Chunk : public Chunk
{
public :
	Sprite_Bitmap_Scale_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes the chunk with no pictures.
	Sprite_Bitmap_Scale_Chunk(Chunk_With_Children* parent);
	// Frees the scales.
	~Sprite_Bitmap_Scale_Chunk();

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

	int NumBitmaps;
	float* Scale;
};

// The centre of each picture of a sprite, as a SPRBMPCE chunk: a count, then for each picture a centre x and y and an offset x and y, then a spare number. The count is measured against the bytes left (ReadListCount); the spare number is 0 if it is not inside the chunk.
class Sprite_Bitmap_Centre_Chunk : public Chunk
{
public :
	Sprite_Bitmap_Centre_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	// Makes the chunk with no pictures.
	Sprite_Bitmap_Centre_Chunk(Chunk_With_Children* parent);
	// Frees the four lists of numbers.
	~Sprite_Bitmap_Centre_Chunk();

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

	int NumBitmaps;
	int* CentreX;
	int* CentreY;
	int* OffsetX;
	int* OffsetY;
	int spare;
	
};
#endif
