#ifndef _oechunk_h_
#define _oechunk_h_ 1

#include "chunk.hpp"
#include "chunk_object.hpp"

// The numbers of a map block: a template name (20 bytes) and notes (100 bytes), then the type, the shape, three sets of flags, the collision type, the game type, two strategy numbers, the interior type, the light type, the mass, a vector (MapNewtonV), an origin, the view type, some VDB data and a shape list.
struct	ChunkMapBlock
{
	char TemplateName[20];
	char TemplateNotes[100];
	int MapType;
	int MapShape;
	int MapFlags;
	int MapFlags2;
	int MapFlags3;
	int MapCType;
	int MapCGameType;
	int MapCStrategyS;
	int MapCStrategyL;
	int MapInteriorType;
	int MapLightType;
	int MapMass;
	VECTORCH MapNewtonV;
	VECTORCH MapOrigin;
	int MapViewType;

	int MapVDBData;
	int SimShapeList;
};

// A map block, as a MAPBLOCK chunk: the numbers in map_data (see ChunkMapBlock). It always takes 216 bytes.
class Map_Block_Chunk : public Chunk
{
public:
	// How many bytes it takes written, its heading included.
	virtual size_t size_chunk()
	{
		return (chunk_size=216);
	}
	// Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
	virtual BOOL output_chunk (HANDLE &);

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	ChunkMapBlock map_data;
	friend class Object_Project_Data_Chunk;
	
	// Makes the chunk inside the project data chunk; map_data is left for whoever makes it to fill in.
	Map_Block_Chunk (Object_Project_Data_Chunk * parent)
		:Chunk(parent,"MAPBLOCK")
	{}

	//constructor from buffer
	Map_Block_Chunk (Chunk_With_Children * parent,const char* data,size_t);
};

// The numbers of a strategy: a name (20 bytes), notes (100 bytes) and a strategy number.
struct ChunkStrategy
{
	char StrategyName[20];
	char StrategyNotes[100];
	int Strategy;
};

// A strategy, as a STRATEGY chunk: the numbers in strategy_data (see ChunkStrategy). It always takes 136 bytes.
class Strategy_Chunk : public Chunk
{
public :
	// How many bytes it takes written, its heading included.
	virtual size_t size_chunk()
	{
		return (chunk_size=136);
	}
	// Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
	virtual BOOL output_chunk (HANDLE &);

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	ChunkStrategy strategy_data;
	friend class Object_Project_Data_Chunk;

	// Makes the chunk inside the project data chunk; strategy_data is left for whoever makes it to fill in.
	Strategy_Chunk(Object_Project_Data_Chunk *parent)
		:Chunk(parent,"STRATEGY")
	{}

	//constructor from buffer
	Strategy_Chunk (Chunk_With_Children * parent,const char* data,size_t);
};
#endif