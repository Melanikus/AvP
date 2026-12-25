// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing
// Modified 2026-11-03 for the AvP port:
//   removed code only the level editor used: the game itself never runs it; the count of baked colours in a
//   level file is checked against the size of its chunk
//   counted lists are measured against their chunks before they're made
//   a light's times have to be ones that don't wrap round
//   a light has to reach somewhere: a range of 0 or less refuses the level
//   a light's range outside 1 to 2^28 is put at the nearer end, and the level loads, with the log saying so (2026-11-14)
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   one of a level's lights has to be inside the level, as CheckPlace in chunk.hpp says
//   a level's light past 2^25 along an axis is put there, and the level loads, with the log saying so (FixPlace)
//   a light scale's six numbers have to be real numbers no bigger than 2^24 either way
//   the two ways of applying a light scale, which nothing called, are gone (2026-11-14)
//   a light's brightness outside 0 to 2^17 is put at the nearer end, and the level loads, with the log saying so (written
//   2026-11-14, brought over 2026-12-12)

#include "chunk.hpp"
#include "chunk_light.hpp"
#include "real_numbers.h"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(chunk_light)

////////////////////////////////////////////////////////////////////////////////////
//Class Light_Set_Chunk

RIF_IMPLEMENT_DYNCREATE("LIGHTSET",Light_Set_Chunk)

CHUNK_WITH_CHILDREN_LOADER("LIGHTSET",Light_Set_Chunk)

/*
Children for Light_Set_Chunk :

"LTSETHDR"		Light_Set_Header_Chunk
"STDLIGHT"		Light_Chunk
"AMBIENCE"		Lighting_Ambience_Chunk
"LITSCALE"		Light_Scale_Chunk
"AVPSTRAT"		AVP_Strategy_Chunk
*/


////////////////////////////////////////////////////////////////////////////////////

RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("LTSETHDR",Light_Set_Header_Chunk,12)

void Light_Set_Header_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	strncpy (data_start, light_set_name, 8);

	data_start += 8;
	
	*((int *) data_start) = pad;
}

Light_Set_Header_Chunk::Light_Set_Header_Chunk (Chunk_With_Children * parent, const char * data, size_t const /*size*/)
: Chunk (parent, "LTSETHDR")
{
	strncpy (light_set_name, data, 8);
	
	data += 8;
	
	pad = *((int *) data);
}


////////////////////////////////////////////////////////////////////////////////////

// The reader of STDLIGHT chunks, Light_Chunk, inside any chunk, holding at least 84 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("STDLIGHT",Light_Chunk,84)


// Light_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Light_Chunk::fill_data_block ( char * data_start)
{

	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = light.light_number;
	data_start += 4;

	*((ChunkVectorInt *) data_start) = light.location;
	data_start += sizeof(ChunkVectorInt);
	
	*((ChunkMatrix *) data_start) = light.orientation;
	data_start += sizeof(ChunkMatrix);

	*((int *) data_start) = light.brightness;
	data_start += 4;
	*((int *) data_start) = light.spread;
	data_start += 4;
	*((int *) data_start) = light.range;
	data_start += 4;

	*((int *) data_start) = light.colour;
	data_start += 4;

	*((int *) data_start) = light.engine_light_flags;
	data_start += 4;
	*((int *) data_start) = light.local_light_flags;
	data_start += 4;

	*((int *) data_start) = light.pad1;
	data_start += 4;
	*((int *) data_start) = light.pad2;
	
}

// A light's range is how far it reaches, in millimetres. The game lights only what's nearer than that, and divides the light's
// brightness by it. It has to be from 1 millimetre, the shortest that reaches anything, to 2^28 millimetres, about 268 kilometres,
// so that the sums the game makes with it stay whole numbers it can hold. The shortest in the game's own levels is 900 for one of a
// level's lights and 100 for a placed light, and the longest 1,024,900. (Added 2026-11-14 for the AvP port.)
//
// A range outside that is put at the nearer end, and the level loads (2026-11-14: a bad value is set to its most likely meaning, the most or the least, and the level loads).
// So a light of range 0 or less, which some community maps have, reaches
// 1 millimetre, and one past the longest reaches the longest. The log says which, where, and what it was (ReportFixedValue, chunk.hpp).
static int const ShortestLightRange = 1;
// The longest range a light may have, in millimetres: 2^28.
static int const LongestLightRange = 1 << 28;

// Puts range at 1 if it is below 1 and at 2^28 if it is above; when it changes, writes a line in the log with what was fixed, where (at), and the old and the new value (ReportFixedValue).
static void FixLightRange(int & range, const char * at, const char * what)
{
	int const was = range;

	if (range < ShortestLightRange)
	{
		range = ShortestLightRange;
	}
	else if (range > LongestLightRange)
	{
		range = LongestLightRange;
	}

	if (range != was)
	{
		ReportFixedValue(what, at, was, range);
	}
}

// How bright a light may be: from 0 to 2^17, in the game's fixed-point numbers, where 65536 is "1". So 2^17 is twice that, which is the
// brightest light in the game's own levels (Invasion) and in every community map surveyed: of 40,209 lights, none is brighter, and none
// is below 0 (surveyed 2026-11-14; again 2026-12-12: of the 44,333 lights in the 422 files it is checked on, none is outside it,
// and the brightest is exactly 2^17). It's never below 0 because the lighting divides by the light's range with DIV_FIXED, which shifts
// its number to the left (mathline.cpp:346), and a flare's colour is shifted to the left too (particle.cpp:2815-2821); neither can be
// done to a number below 0. A brightness outside 0 to 2^17 is put at the nearer end, and the level loads, with the log
// saying which, where and what it was (ReportFixedValue, chunk.hpp). The bound was chosen 2026-11-14 from that survey. (Written
// 2026-11-14 for the AvP port; brought over 2026-12-12.)
static int const DimmestLight = 0;
// The brightest a light may be: 2^17, which is twice 65536, the game's fixed-point 1.
static int const BrightestLight = 1 << 17;

// Puts brightness at 0 if it is below 0 and at 2^17 if it is above; when it changes, writes a line in the log with what was fixed, where (at), and the old and the new value (ReportFixedValue).
static void FixLightBrightness(int & brightness, const char * at, const char * what)
{
	int const was = brightness;

	if (brightness < DimmestLight)
	{
		brightness = DimmestLight;
	}
	else if (brightness > BrightestLight)
	{
		brightness = BrightestLight;
	}

	if (brightness != was)
	{
		ReportFixedValue(what, at, was, brightness);
	}
}

// How far a level's light may be from the level's middle along each of x, y and z: 2^25 millimetres, about 33.5 kilometres (the bounds trace's
// bounds, 2026-11-14). A level's light is used only when its place, at the level's scale, is inside a module's box (object_setup.cpp),
// and module boxes reach 2^25; what it's used for then works in fractions, or within the light's range and an object's size
// (view.cpp, kshape.cpp). So 2^25 adds no new size anywhere. A light farther out along an axis is put at 2^25 on it (FixPlace,
// chunk.hpp). The farthest in the game's own levels is 1,855,168, in Breakout; two community maps have lights 17.6 and 19.8 km out.
static int const FarthestLevelLight = 1 << 25;

Light_Chunk::Light_Chunk(Chunk_With_Children * parent, const char * data, size_t const /*size*/)
: Chunk (parent, "STDLIGHT")
{
	light.light_number = *((int *) data);
	data += 4;

	light.location = *((ChunkVectorInt *) data);
	FixPlace(light.location, FarthestLevelLight, data, "a light's place");
	data += sizeof(ChunkVectorInt);
	
	light.orientation = *((ChunkMatrix *) data);
	data += sizeof(ChunkMatrix);

	light.brightness = *((int *) data);
	FixLightBrightness(light.brightness, data, "a light's brightness");
	data += 4;
	light.spread = *((int *) data);
	data += 4;
	light.range = *((int *) data);
	FixLightRange(light.range, data, "a light's range");
	data += 4;

	light.colour = *((int *) data);
	data += 4;

	light.engine_light_flags = *((int *) data);
	data += 4;
	light.local_light_flags = *((int *) data);
	data += 4;

	light.pad1 = *((int *) data);
	data += 4;
	light.pad2 = *((int *) data);
	light_added_to_module = FALSE;
}

////////////////////////////////////////////////////////////////////////////////////

// The reader of SHPVTINT chunks, Shape_Vertex_Intensities_Chunk, inside any chunk; its constructor from bytes is below. This constructor makes the chunk for the set of lights called lsn from num_v colours copied from i_array.
RIF_IMPLEMENT_DYNCREATE("SHPVTINT",Shape_Vertex_Intensities_Chunk)


Shape_Vertex_Intensities_Chunk::Shape_Vertex_Intensities_Chunk
(Chunk_With_Children *parent, char *lsn, int num_v, int * i_array)
: Chunk (parent, "SHPVTINT"), pad (0), num_vertices(num_v)
{
	strncpy (light_set_name, lsn, 8);
	
	intensity_array = new int [num_v];
	
	for (int i=0; i<num_v; i++)
	{
		intensity_array[i] = i_array[i];
	}
}


// Shape_Vertex_Intensities_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Shape_Vertex_Intensities_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	strncpy (data_start, light_set_name,8);

	data_start += 8;
	
	*((int *) data_start) = pad;

	data_start += 4;

	*((int *) data_start) = num_vertices;

	data_start += 4;

	int * cia = (int *)data_start, * ia = intensity_array;
	
	for (int i = num_vertices; i; i--)
	{
		*cia++ = *ia++;
	}
	
}

// Shape_Vertex_Intensities_Chunk::Shape_Vertex_Intensities_Chunk: Reads the chunk from its bytes: the name of the set, a spare number, the count, then the numbers. A count below 0, or more than what the chunk holds, refuses the level and leaves the chunk with no numbers.
Shape_Vertex_Intensities_Chunk::Shape_Vertex_Intensities_Chunk(Chunk_With_Children * parent, const char * data, size_t const size)
: Chunk (parent, "SHPVTINT"), pad (0), num_vertices (0), intensity_array (0)
{
	memset (light_set_name, 0, sizeof(light_set_name));

	// The chunk holds a name, a spare number and a count, then one number for each colour. The count comes from the file,
	// so it's checked against the room the chunk really has. All 12963 chunks in the game's own levels fit exactly. If
	// this one can't be right, the level is refused: load_rif sees the error and stops with its message.
	size_t const fixed_part = 16;
	int const count = size < fixed_part ? -1 : *((int *)(data + 12));

	if (count < 0 || (size_t)count > (size - fixed_part) / sizeof(int))
	{
		RefuseTheLevelFor(0, "a shape's list of light (SHPVTINT)", data, "is below 0, or more than its chunk holds");
		return;
	}

	strncpy (light_set_name, data, 8);

	data += 8;

	pad = *((int *)data);
	data += 4;

	num_vertices = count;
	data += 4;

	intensity_array = new int [num_vertices];

	int * cia = (int *)data, * ia = intensity_array;

	for (int i = num_vertices; i; i--)
	{
		*ia++ = *cia++;
	}
}


// Shape_Vertex_Intensities_Chunk::~Shape_Vertex_Intensities_Chunk: Frees the numbers.
Shape_Vertex_Intensities_Chunk::~Shape_Vertex_Intensities_Chunk()
{
	delete[] intensity_array;
}

///////////////////////////////////////////////////////////////////////////

// The reader of AMBIENCE chunks, Lighting_Ambience_Chunk, inside any chunk, holding at least 4 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("AMBIENCE",Lighting_Ambience_Chunk,4)


// Lighting_Ambience_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Lighting_Ambience_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = ambience;
	data_start += 4;
}



///////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("LITSCALE",Light_Scale_Chunk,40)

Light_Scale_Chunk::Light_Scale_Chunk(Light_Set_Chunk* parent,int mode)
:Chunk(parent,"LITSCALE")
{
	LightMode=mode;
	prelight_multiply=runtime_multiply=1;
	prelight_multiply_above=runtime_multiply_above=0;
	prelight_add=runtime_add=0;
	spare1=spare2=spare3=0;
}

// Light_Scale_Chunk::Light_Scale_Chunk: The reader of LITSCALE chunks, Light_Scale_Chunk, inside any chunk, holding at least 40 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes. Reads the chunk from its bytes: the mode, six numbers (the multiplier, the level it starts above and the amount added for the light before it is run, and the same three for the light at run time), then three spare numbers. A number that is not a real number from -2^24 to 2^24 refuses the level and is kept as 0.
Light_Scale_Chunk::Light_Scale_Chunk(Chunk_With_Children* parent,const char* data,size_t)
:Chunk(parent,"LITSCALE")
{
	LightMode=*(int*)data;
	data+=4;

	// Six fractions follow: the prelight's multiplier, the level it starts above and what it adds, then the same three for the light at
	// run time. Four of them are made whole numbers here, so each has to be a real number no bigger than 2^24 either way, or the level is
	// refused. One that isn't is kept as 0. Nothing else in the game uses them: they're kept so that the chunk can be written back as it
	// was. No level of the game's own has a light scale.
	// Whether each is a real number is told from its bits (real_numbers.h). (Added 2026-11-14 for the AvP port.)
	float numbers[6];
	memcpy(numbers, data, sizeof(numbers));
	data+=sizeof(numbers);

	for (int i = 0; i < 6; i++)
	{
		if (!IsRealNumberFrom(numbers[i], -16777216.0f, 16777216.0f))
		{
			RefuseTheLevelFor(0, "a light scale's number (LITSCALE)", 0, "isn't a real number from -2^24 to 2^24");
			numbers[i] = 0;
		}
	}

	prelight_multiply=numbers[0];
	prelight_multiply_above= (int) numbers[1];
	prelight_add= (int) numbers[2];

	runtime_multiply=numbers[3];
	runtime_multiply_above= (int) numbers[4];
	runtime_add= (int) numbers[5];

	spare1=*(int*)data;
	data+=4;
	spare2=*(int*)data;
	data+=4;
	spare3=*(int*)data;
	data+=4;

}

// Light_Scale_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Light_Scale_Chunk::fill_data_block(char* data_start)
{
	strncpy(data_start,identifier,8);
	data_start+=8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	*(int*)data_start=LightMode;
	data_start+=4;

	*(float*)data_start=prelight_multiply;
	data_start+=4;
	*(float*)data_start= (float) prelight_multiply_above;
	data_start+=4;
	*(float*)data_start= (float) prelight_add;
	data_start+=4;

	*(float*)data_start=runtime_multiply;
	data_start+=4;
	*(float*)data_start= (float) runtime_multiply_above;
	data_start+=4;
	*(float*)data_start= (float) runtime_add;
	data_start+=4;

	*(int*)data_start=spare1;
	data_start+=4;
	*(int*)data_start=spare2;
	data_start+=4;
	*(int*)data_start=spare3;
	data_start+=4;
}

////////////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("PLOBJLIT",Placed_Object_Light_Chunk,60)

Placed_Object_Light_Chunk::Placed_Object_Light_Chunk(Chunk_With_Children * parent, const char * data, size_t const size)
: Chunk (parent, "PLOBJLIT")
{
	char const * const start = data;
	light=*(Placed_Object_Light_Data*) data;
	data+=sizeof(Placed_Object_Light_Data);

	FixLightRange(light.range, start + offsetof(Placed_Object_Light_Data, range), "a placed light's range");
	FixLightBrightness(light.brightness, start + offsetof(Placed_Object_Light_Data, brightness), "a placed light's brightness");

	// A light's times are in thousandths of a second, and the game multiplies each one by 65536. A bigger number than this wraps round, and a light whose times
	// all came to nothing would change state for ever, which would hang the game. The largest in the game's own levels is 10,000.
	int const most_light_time=32767;
	int const light_times[]={light.fade_up_time,light.fade_down_time,light.up_time,light.down_time,light.start_time};

	for(size_t time=0;time<sizeof(light_times)/sizeof(light_times[0]);time++)
	{
		if(light_times[time]<0 || light_times[time]>most_light_time)
		{
			RefuseTheLevelFor(0, "a light's time (PLOBJLIT)", 0, "is outside 0 to 32767 thousandths of a second");
		}
	}

	num_extra_data=ReadListCount(start,data,size,sizeof(int));

	if(num_extra_data)
	{
		extra_data=new int[num_extra_data];
		for(int i=0;i<num_extra_data;i++)
		{
			extra_data[i]=*(int*)data;
			data+=4;
		}
	} 
	else
	{
		extra_data=0;
	}
}

// Placed_Object_Light_Chunk::~Placed_Object_Light_Chunk: Frees the extra numbers.
Placed_Object_Light_Chunk::~Placed_Object_Light_Chunk()
{
	delete[] extra_data;
}

// Placed_Object_Light_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Placed_Object_Light_Chunk::fill_data_block(char* data)
{
	strncpy (data, identifier, 8);

	data += 8;

	*((int *) data) = chunk_size;

	data += 4;

	*(Placed_Object_Light_Data*)data=light;
	data+=sizeof(Placed_Object_Light_Data);

	*(int*)data=num_extra_data;
	data+=4;
	
	for(int i=0;i<num_extra_data;i++)
	{
		*(int*)data=extra_data[i];
		data+=4;
	}
}


////////////////////////////////////////////////////////////////////////////////////
