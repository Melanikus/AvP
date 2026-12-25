// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   a break's sound's ranges past FarthestPlace are put there, and the level loads, saying so: they refused it
//   a break's sound with no file name is no sound, and the level loads, saying so: it refused it, and the writer writes
//   no name as 4 zero bytes, as NameBytesInChunk and FillNameInChunk (chunk.hpp) do for every name
//   a fragment type's piece with a count no break can make is left out, and one whose place is past FarthestPlace is put there; the
//   level loads, and the log says so: both refused it
// Modified 2026-12-06 for the AvP port:
//   numbers the file keeps as 4 bytes are read and written as 4 bytes (uint32_t), never as an unsigned long, which is 8 bytes on some systems
//   a name read from the file is stepped past with StepPastName (chunk.hpp), never past the end of its chunk
// Modified 2026-11-03 for the AvP port:
//   removed code only the level editor used: the game itself never runs it;
//   text is copied using its exact measured length, so it always fits
//   a name is only read as far as the end of its chunk
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk
//   where a shape's pieces go has to be inside the level, as CheckPlace in chunk.hpp says

#include <stdint.h>
#include "chunk_fragments.hpp"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(chunk_fragments)

RIF_IMPLEMENT_DYNCREATE("FRAGTYPE",Fragment_Type_Chunk)

CHUNK_WITH_CHILDREN_LOADER("FRAGTYPE",Fragment_Type_Chunk)

// A fragment type's pieces in all are what one break of a shape using it makes (chunk_load.cpp's Setup_sh_frags), so they're held to
// MostPiecesFromOneBreak (chunk.hpp) like each piece's count, and the level is refused past it. Each count was held as it was read, so
// only a level whose every count is from 0 to that gets here. (Added 2026-12-05 for the AvP port.)
void Fragment_Type_Chunk::post_input_processing()
{
	long long pieces = 0;
	List<Chunk *> shapes;

	lookup_child("FRGTYPSC", shapes);

	for (LIF<Chunk *> shape(&shapes); !shape.done(); shape.next())
	{
		Fragment_Type_Shape_Chunk const * const piece = dynamic_cast<Fragment_Type_Shape_Chunk const *>(shape());

		if (piece)
		{
			pieces += piece->num_fragments;
		}
	}

	if (!CheckPieceCount(this, pieces, "a fragment type (FRAGTYPE), its pieces in all,"))
	{
		return;
	}

	Chunk_With_Children::post_input_processing();
}

/*
Children for Fragment_Type_Chunk :

Fragment_Type_Data_Chunk		"FRGTYPDC"
Fragment_Type_Shape_Chunk		"FRGTYPSC"
Fragment_Type_Sound_Chunk		"FRGSOUND"
*/


// Fragment_Type_Chunk::get_name: its name, from its data chunk, or none.
const char* Fragment_Type_Chunk::get_name()
{
	Fragment_Type_Data_Chunk* ftdc=(Fragment_Type_Data_Chunk*)lookup_single_child("FRGTYPDC");

	if(ftdc)
		return ftdc->frag_type_name;
	else
		return 0;
	
}

////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("FRGTYPDC",Fragment_Type_Data_Chunk)

Fragment_Type_Data_Chunk::Fragment_Type_Data_Chunk(Chunk_With_Children* const parent, const char* data, size_t const chunk_bytes)
:Chunk(parent,"FRGTYPDC")
{
	char const * const start = data;
	size_t length = 0;
	frag_type_name = CopyNameFromChunk(start, chunk_bytes, data, &length);
	StepPastName(start, chunk_bytes, data, length);

	pad1 = ReadFromChunk<int>(start, chunk_bytes, data);
	pad2 = ReadFromChunk<int>(start, chunk_bytes, data);
	pad3 = ReadFromChunk<int>(start, chunk_bytes, data);
}

// Fragment_Type_Data_Chunk::~Fragment_Type_Data_Chunk: lets what it holds go.
Fragment_Type_Data_Chunk::~Fragment_Type_Data_Chunk()
{
	delete[] frag_type_name;
}											 

// Fragment_Type_Data_Chunk::fill_data_block: writes its bytes into a block.
void Fragment_Type_Data_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	strcpy(data_start,frag_type_name);
	data_start+=(strlen(frag_type_name)+4)&~3;	

	*(int*)data_start=pad1;
	data_start+=4;
	*(int*)data_start=pad2;
	data_start+=4;
	*(int*)data_start=pad3;
	data_start+=4;

}

// Fragment_Type_Data_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Fragment_Type_Data_Chunk::size_chunk()
{
	chunk_size=12+12;
	chunk_size+=(strlen(frag_type_name)+4)&~3;
	return chunk_size;
}


////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("FRGTYPSC",Fragment_Type_Shape_Chunk)

Fragment_Type_Shape_Chunk::Fragment_Type_Shape_Chunk(Chunk_With_Children* parent,const char* _name,int number,ChunkVectorInt _location)
:Chunk(parent,"FRGTYPSC")
{
	name=new char[strlen(_name)+1];
	strcpy(name,_name);
	num_fragments=number;
	location=_location;
	pad1=pad2=pad3=0;
}

// Fragment_Type_Shape_Chunk::Fragment_Type_Shape_Chunk: reads one shape a thing breaks into from its bytes in the file: its name, its count of pieces (one no break can make leaves the piece out), its place, held to FarthestPlace, and three spare numbers. Every read stays inside the chunk.
Fragment_Type_Shape_Chunk::Fragment_Type_Shape_Chunk(Chunk_With_Children* const parent,const char* data,size_t const chunk_bytes)
:Chunk(parent,"FRGTYPSC")
{
	char const * const start = data;
	size_t length = 0;
	name = CopyNameFromChunk(start, chunk_bytes, data, &length);
	StepPastName(start, chunk_bytes, data, length);

	char const * const count_at = data;
	num_fragments = ReadFromChunk<int>(start, chunk_bytes, data);

	// A count no break can make, below 0 or past MostPiecesFromOneBreak (chunk.hpp), leaves this piece out: it makes no pieces, and the
	// log says so. Five maps of the community's pack have such pieces (DerelictB, EscapeB, GatewayB, InvasionB and SulacoB, with counts
	// past a thousand million). Leaving the piece out was chosen 2026-12-12; it refused the level. (The count
	// was checked from 2026-12-05 for the AvP port.)
	if (num_fragments < 0 || num_fragments > MostPiecesFromOneBreak)
	{
		ReportLeftOut("a fragment type's piece (FRGTYPSC)", count_at, "gives a count of pieces no break can make, so it makes none");
		num_fragments = 0;
	}

	// where the pieces start, held to FarthestPlace, the log saying so (FixPlace, chunk.hpp), chosen as the count above
	char const * const location_at = data;
	location = ReadFromChunk<ChunkVectorInt>(start, chunk_bytes, data);
	FixPlace(location, FarthestPlace, location_at, "a fragment type's piece's place (FRGTYPSC)");

	pad1 = ReadFromChunk<int>(start, chunk_bytes, data);
	pad2 = ReadFromChunk<int>(start, chunk_bytes, data);
	pad3 = ReadFromChunk<int>(start, chunk_bytes, data);
}

// Fragment_Type_Shape_Chunk::~Fragment_Type_Shape_Chunk: lets what it holds go.
Fragment_Type_Shape_Chunk::~Fragment_Type_Shape_Chunk()
{
	delete[] name;
}											 

// Fragment_Type_Shape_Chunk::fill_data_block: writes its bytes into a block.
void Fragment_Type_Shape_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	strcpy(data_start,name);
	data_start+=(strlen(name)+4)&~3;	

	*(int*)data_start=num_fragments;
	data_start+=4;

	*(ChunkVectorInt*)data_start=location;
	data_start+=sizeof(ChunkVectorInt);
	
	*(int*)data_start=pad1;
	data_start+=4;
	*(int*)data_start=pad2;
	data_start+=4;
	*(int*)data_start=pad3;
	data_start+=4;

}

// Fragment_Type_Shape_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Fragment_Type_Shape_Chunk::size_chunk()
{
	chunk_size=12+16+sizeof(ChunkVectorInt);
	chunk_size+=(strlen(name)+4)&~3;
	return chunk_size;
}

////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("FRGSOUND",Fragment_Type_Sound_Chunk,20)

Fragment_Type_Sound_Chunk::Fragment_Type_Sound_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"FRGSOUND")
{
	wav_name=0;
	inner_range=5000;
	outer_range=40000;
	max_volume=127;
	pitch=0;
	pad=0;
}

// Fragment_Type_Sound_Chunk::Fragment_Type_Sound_Chunk: reads the sound of a thing breaking from its bytes in the file: its two ranges, each made sound (FixSoundRange), its volume and pitch, then its WAV's name, which a level may leave out for no sound.
Fragment_Type_Sound_Chunk::Fragment_Type_Sound_Chunk(Chunk_With_Children* const parent,const char* data,size_t const chunk_bytes)
:Chunk(parent,"FRGSOUND")
{
	char const * const chunk_start = data;
	// The file keeps each as 4 bytes, so each is read as 4 bytes (uint32_t). An unsigned long is 4 bytes in Windows, 32-bit or 64-bit,
	// but 8 on some other 64-bit systems, where reading one here would take in the next number's bytes too.
	inner_range=*(uint32_t const *)data;
	FixSoundRange(inner_range, data, "a break's sound's inner range (FRGSOUND)");
	data+=4;
	outer_range=*(uint32_t const *)data;
	FixSoundRange(outer_range, data, "a break's sound's outer range (FRGSOUND)");
	data+=4;

	max_volume=*(int*)data;
	data+=4;
	pitch=*(int*)data;
	data+=4;
	pad=*(int*)data;
	data+=4;

	// A level file can end the chunk here, with no file name at all: maps the community made have a break's sound of 20 bytes, its
	// numbers and nothing after them. Its name was copied as one that has to be there, which refused the level. Here no name is no
	// sound: GetSoundForMainRif (object_setup.cpp) loads none for it, and a break plays a sound only when one loaded (bh_debris.cpp).
	// Reading it so follows the loading rule (chunk.hpp),
	// chosen 2026-12-12; that rule doesn't say what a missing name means. (Changed 2026-12-12.)
	wav_name=CopyOptionalNameFromChunk(chunk_start,chunk_bytes,data);

	// The log says so only when the chunk ended before any name, the case that refused the level: an empty name, as the writer below
	// writes for none, is a sound left blank, and loads as it always did.
	if (!wav_name && chunk_bytes <= 20)
	{
		ReportLeftOut("a break's sound (FRGSOUND)", chunk_start, "has no file name, so the break plays no sound");
	}
}

// Fragment_Type_Sound_Chunk::~Fragment_Type_Sound_Chunk: lets what it holds go.
Fragment_Type_Sound_Chunk::~Fragment_Type_Sound_Chunk()
{
	delete[] wav_name;
}											 

// Fragment_Type_Sound_Chunk::fill_data_block: writes its bytes into a block.
void Fragment_Type_Sound_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;
	
	// written as the 4 bytes the file keeps for each (see the reader above)
	*(uint32_t*)data_start=(uint32_t)inner_range;
	data_start+=4;
	*(uint32_t*)data_start=(uint32_t)outer_range;
	data_start+=4;

	*(int*)data_start=max_volume;
	data_start+=4;
	*(int*)data_start=pitch;
	data_start+=4;
	*(int*)data_start=pad;
	data_start+=4;

	// no name is written as 4 zero bytes, which the reader takes for no name (changed 2026-12-12: strlen of no name stopped the program)
	FillNameInChunk(data_start,wav_name);

}

// Fragment_Type_Sound_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Fragment_Type_Sound_Chunk::size_chunk()
{
	chunk_size=12+20;
	chunk_size+=NameBytesInChunk(wav_name);   // what FillNameInChunk writes for it, 4 bytes for no name (changed 2026-12-12)
	return chunk_size;
}

