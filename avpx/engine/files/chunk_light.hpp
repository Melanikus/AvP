// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   removed the declarations of code only the level editor used: the game itself never runs it; added the
//   number of places a shape needs for its baked colours
// Modified 2026-11-14 for the AvP port:
//   the two ways of applying a light scale, which nothing called, are gone

#ifndef _ltchunk_hpp
#define _ltchunk_hpp 1

#include "chunk.hpp"
#include "chunk_type.hpp"


#define LOFlag_On			0x00000001
#define LOFlag_ShadowData	0x00000002
#define LOFlag_Changed		0x00000004
#define LOFlag_Calc_Data	0x00000008
#define LOFlag_Runtime		0x00000010
#define LOFlag_Invisible	0x00000020
#define LOFlag_NoPreLight	0x00000040

class Environment_Data_Chunk;

// One light of a level, as a STDLIGHT chunk keeps it: its number, its place, its turn (a matrix of nine numbers), its brightness, spread, range (how far it reaches, in millimetres) and colour, two sets of flags (the LOFlag values) and two spare numbers.
class Light_Data
{
public:

	int light_number;
	ChunkVectorInt location;
	ChunkMatrix orientation;
	
	int brightness;
	int spread;
	int range;
	
	int colour;
	
	int engine_light_flags;
	int local_light_flags;

	int pad1;
	int pad2;
	
};


#define PlacedLightType_Standard 0
#define PlacedLightType_Strobe   1
#define PlacedLightType_Flicker  2

#define PlacedLightOnOff_Standard 0
#define PlacedLightOnOff_Fade 1
#define PlacedLightOnOff_Flicker 2

#define PlacedLightFlag_On 				   0x00000001
#define PlacedLightFlag_SwapColourBright   0x00000002
#define PlacedLightFlag_NoSpecular 		   0x00000004
// One light placed on an object, as a PLOBJLIT chunk keeps it: its brightness, spread and range, the colours it has when it is up and when it is down, two sets of flags, the times (in thousandths of a second) it takes to fade up and down, stays up and down, and starts after, how it behaves (a standard, strobe or flicker light; a standard, fading or flickering switch on and off) and flags (the PlacedLightFlag values).
class Placed_Object_Light_Data
{
public:

	int brightness;
	int spread;
	int range;
	
	int up_colour;
	int down_colour;
	
	int engine_light_flags;
	int local_light_flags;

	int fade_up_time;
	int fade_down_time;
	int up_time;
	int down_time;
	int start_time;

	int light_type;
	int on_off_type;
	int flags;

	
};

// A set of lights, as a LIGHTSET chunk: its children are a header with the name of the set (LTSETHDR), the lights (STDLIGHT), an ambience (AMBIENCE), light scales (LITSCALE) and strategy chunks (AVPSTRAT).
class Light_Set_Chunk : public Chunk_With_Children
{
public:

	Light_Set_Chunk (Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file
	
private:
	
	friend class Environment_Data_Chunk;
	

	
};


// The header of a set of lights, as an LTSETHDR chunk: the name of the set (8 letters) and a spare number.
class Light_Set_Header_Chunk : public Chunk
{
public:

	Light_Set_Header_Chunk (Chunk_With_Children * parent, const char *, size_t const);   // reads it from its bytes in the file
	char light_set_name[8];
	
	int pad;
	
	// The chunk always takes 24 bytes: its 12-byte header, the 8-letter name and one number. Keeps that in chunk_size.
	size_t size_chunk()
	{
		return (chunk_size = 12 + 8 + 4);
	}
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block ( char * data_start);
	
private:

	friend class Light_Set_Chunk;

	

};


// One light, as a STDLIGHT chunk: the light (see Light_Data), and whether it has been added to a module.
class Light_Chunk : public Chunk
{
public:

	// A new one, made by the program.
	Light_Chunk (Light_Set_Chunk * parent, Light_Data & new_light)
	: Chunk (parent, "STDLIGHT"), light (new_light) {}

	// Reads the light from the chunk's bytes (it holds at least 84). A light farther than 2^25 from the middle of the level along an axis is put at 2^25 (FixPlace), a brightness outside 0 to 2^17 and a range outside 1 to 2^28 are put at the nearer end, each with a line in the log, and the level loads.
	Light_Chunk (Chunk_With_Children * parent, const char *, size_t const);

	Light_Data light;

	BOOL light_added_to_module;
	
	// The chunk always takes 96 bytes: its 12-byte header and the 84 bytes of the light. Keeps that in chunk_size.
	size_t size_chunk()
	{
		return (chunk_size = 12 + 9 * 4 + 3 * 4 + 9 * 4);
	}
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block ( char * data_start);

private:

	friend class Light_Set_Chunk;
	
	

};

//should be a child of an object_chunk
class Placed_Object_Light_Chunk : public Chunk
{
public :	
	// A new one, made by the program.
	Placed_Object_Light_Chunk (Chunk_With_Children * parent, Placed_Object_Light_Data & new_light)
	: Chunk (parent, "PLOBJLIT"), light(new_light), extra_data(0), num_extra_data(0) {}

	// Reads the light from the chunk's bytes (it holds at least 60), then its list of extra numbers (the count is measured against the bytes left, ReadListCount). A brightness outside 0 to 2^17 and a range outside 1 to 2^28 are put at the nearer end, with a line in the log, and the level loads; a time outside 0 to 32767 thousandths of a second refuses the level.
	Placed_Object_Light_Chunk (Chunk_With_Children * parent, const char *, size_t const);
	
	// Frees the extra numbers.
	~Placed_Object_Light_Chunk();
	
	Placed_Object_Light_Data light;
	int* extra_data;
	int num_extra_data;

	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the 12-byte header, the 60 bytes of the light, 4 for the count and 4 for each extra number.
	size_t size_chunk()
	{
		return (chunk_size = 12 +sizeof(Placed_Object_Light_Data) +4 +4*num_extra_data);
	}
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block ( char * data_start);
	
};


// The baked colours of the points of a shape for one set of lights, as a SHPVTINT chunk: the name of the set (8 letters), a spare number, a count and one number for each point.
class Shape_Vertex_Intensities_Chunk : public Chunk
{
public:

	Shape_Vertex_Intensities_Chunk(Chunk_With_Children *, char *, int, int *);   // a new one, made by the program
	// Reads the chunk from its bytes: the name of the set, a spare number, the count, then the numbers. A count below 0, or more than what the chunk holds, refuses the level and leaves the chunk with no numbers.
	Shape_Vertex_Intensities_Chunk(Chunk_With_Children *, const char *, size_t const);
	// Frees the numbers.
	~Shape_Vertex_Intensities_Chunk();
	
	char light_set_name[8];

	int pad;
	
	int num_vertices;
	
	int * intensity_array;

	// How many places a shape's list of baked colours needs. The game looks up a colour for each point of the shape, so
	// there must be a place for every point, even if the file has fewer colours than that. One stock object does: 224
	// colours for 228 points. A few stock objects have more colours than points, and those are all kept too.
	int colour_places_for_shape(int shape_points) const
	{
		return num_vertices > shape_points ? num_vertices : shape_points;
	}

	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: 28 plus 4 for each colour.
	size_t size_chunk()
	{
		return (chunk_size = 12 + 8 + 4 + 4 + 4 * num_vertices);
	}

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block ( char * data_start);

private:

	friend class Object_Chunk;

	
	
};

// The ambient light of a set of lights, as an AMBIENCE chunk: one number.
class Lighting_Ambience_Chunk : public Chunk
{
public:

	// A new one, made by the program.
	Lighting_Ambience_Chunk (Light_Set_Chunk * parent, int _ambience)
	: Chunk (parent, "AMBIENCE"), ambience (_ambience)
	{}
	Lighting_Ambience_Chunk (Chunk_With_Children * parent, const char * data, size_t const /*size*/)
	: Chunk (parent, "AMBIENCE"), ambience (*((int *)data))
	{}
	int ambience;
	
	// The chunk always takes 16 bytes: its 12-byte header and one number. Keeps that in chunk_size.
	size_t size_chunk()
	{
		return (chunk_size = 12 + 4);
	}

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block ( char * data_start);

private:

	friend class Light_Set_Chunk;



};

//details of how light data should be altered for different platforms.
//currently just playstation
class Light_Scale_Chunk : public Chunk
{
public :
	Light_Scale_Chunk(Light_Set_Chunk * parent,int mode);   // a new one, made by the program
	// Reads the chunk from its bytes: the mode, six numbers (for the light before it is run, a multiplier, the level it starts above and an amount added, and the same three for the light at run time), then three spare numbers. A number that is not a real number from -2^24 to 2^24 refuses the level and is kept as 0.
	Light_Scale_Chunk(Chunk_With_Children* parent,const char* data,size_t);

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block ( char * data_start);
	// Counts the chunk as 56 bytes (its 12-byte header and 44 bytes of data) and keeps that in chunk_size.
	size_t size_chunk()
	{
		return (chunk_size = 12 + 44);
	}
	
	int LightMode;
	float prelight_multiply;	
	int prelight_multiply_above;
	int prelight_add;			
	
	float runtime_multiply;
	int runtime_multiply_above;
	int runtime_add;

	int spare1,spare2,spare3,spare4;	
};

#endif