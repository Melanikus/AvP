// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   a placed sound's and a sound by number's ranges past FarthestPlace are put there, and the level loads
// Modified 2026-12-06 for the AvP port:
//   Sound_Object_Extra_Data_Chunk::get_sound_chunk is gone: nothing called it, and it took a level's chunks for their kinds unchecked
//   a name or a size read from the file is stepped past with StepPastName or StepInChunk (chunk.hpp), never past the end of its chunk
//   a sound by number's size counts its file's name with NameBytesInChunk, the bytes CHUNK_FILL_STRING writes for it (chunk.hpp)
// Modified 2026-11-03 for the AvP port:
//   removed code only the level editor used: the game itself never runs it;
//   text is copied using its exact measured length, so it always fits
//   counted lists are measured against their chunks before they're made
//   a name is only read as far as the end of its chunk
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk
//   a chunk for collections of sounds, which was only ever a comment, is gone
//   a sound has to be inside the level, as CheckPlace in chunk.hpp says

#include "chunk.hpp"
#include "environment_chunk.hpp"
#include "chunk_sound.hpp"
#include "chunk_object.hpp"
#include "md5.h"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(chunk_sound)

RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("SOUNDOB2",Sound_Object_Chunk,40)

Sound_Object_Chunk::Sound_Object_Chunk (Chunk_With_Children * parent, 
	ChunkVectorInt & pos,
	const char * _name
	)
: Chunk (parent, "SOUNDOB2"), position (pos), 
	inner_range (0), outer_range (0), max_volume (0), pitch (0),
	flags (0), probability (0), pad3 (0),
	snd_name (0), wav_name (0)
{
	if (_name) 
	{
		snd_name = new char [strlen(_name)+1];
		strcpy (snd_name, _name);	
	}
	else
	{
		snd_name = new char [1];
		snd_name [0] = 0;
	}
}

// Sound_Object_Chunk::~Sound_Object_Chunk: Frees the two names.
Sound_Object_Chunk::~Sound_Object_Chunk()
{
	delete[] snd_name;
	delete[] wav_name;
}

// Sound_Object_Chunk::Sound_Object_Chunk: The reader of SOUNDOB2 chunks, Sound_Object_Chunk, inside any chunk, holding at least 40 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes. Reads the sound from the chunk's bytes: its place has to be inside the level (CheckPlace), a range farther than FarthestPlace is put there (FixSoundRange), and the name has to end inside the chunk; the name of the wav file may be missing.
Sound_Object_Chunk::Sound_Object_Chunk (Chunk_With_Children * parent, const char * data, size_t const chunk_bytes)
: Chunk (parent, "SOUNDOB2"), snd_name (0), wav_name (0)
{
	char const * const chunk_start = data;
	position = *((ChunkVectorInt *) data);
	CheckPlace(position);
	data += sizeof(ChunkVectorInt);

	inner_range = *((int *)data);
	FixSoundRange(inner_range, data, "a placed sound's inner range (SOUNDOB2)");
	data += 4;
	outer_range = *((int *)data);
	FixSoundRange(outer_range, data, "a placed sound's outer range (SOUNDOB2)");
	data += 4;
	max_volume = *((int *)data);
	data += 4;
	pitch = *((int *)data);
	data += 4;
	flags = *((int *)data);
	data += 4;
	probability = *((int *)data);
	data += 4;
	pad3 = *((int *)data);
	data += 4;
	size_t length = 0;
	snd_name = CopyNameFromChunk(chunk_start, chunk_bytes, data, &length);
	StepInChunk(chunk_start, chunk_bytes, data, length + 1);   // a name and its zero byte, with nothing to bring it to a multiple of 4
	wav_name = CopyOptionalNameFromChunk(chunk_start, chunk_bytes, data);
}

// Sound_Object_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sound_Object_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((ChunkVectorInt *) data_start) = position;
	data_start += sizeof(ChunkVectorInt);
	

	*((int *)data_start) = inner_range;
	data_start += 4;
	*((int *)data_start) = outer_range;
	data_start += 4;
	*((int *)data_start) = max_volume;
	data_start += 4;
	*((int *)data_start) = pitch;
	data_start += 4;
	*((int *)data_start) = flags;
	data_start += 4;
	*((int *)data_start) = probability;
	data_start += 4;
	*((int *)data_start) = pad3;
	data_start += 4;

	sprintf (data_start, "%s", snd_name);	
	data_start += strlen (snd_name) + 1;
	if (wav_name)
	{
		sprintf (data_start, "%s", wav_name);	
	}
	else
	{
		*data_start = 0;
	}
}


// Sound_Object_Chunk::CalculateID: Works out the ID of the sound from its name: the first 7 bytes of the MD5 sum of snd_name, followed by a zero byte.
ObjectID Sound_Object_Chunk::CalculateID()
{
	ObjectID retval;

	char buffer[16];
	md5_buffer(snd_name,strlen(snd_name),&buffer[0]);
	buffer[7]=0;
	retval = *(ObjectID*)&buffer[0];
	return retval;
}

// Sound_Object_Chunk::get_extra_data_chunk: Finds, among the SOUNDEXD chunks next to this one, the one whose SOUNDNAM child has the name of this sound. Gives 0 if there is none.
Sound_Object_Extra_Data_Chunk* Sound_Object_Chunk::get_extra_data_chunk()
{
	List<Chunk*> chlist;
	parent->lookup_child("SOUNDEXD",chlist);
	if(!chlist.size())return 0;

	for(LIF<Chunk*> chlif(&chlist);!chlif.done();chlif.next())
	{
		Sound_Object_Extra_Data_Chunk* soedc=(Sound_Object_Extra_Data_Chunk*)chlif();
		Sound_Object_Extra_Name_Chunk* sname=(Sound_Object_Extra_Name_Chunk*) soedc->lookup_single_child("SOUNDNAM");
		
		if(sname)
		{
			if(!strcmp(snd_name,sname->name))
			{
				return soedc;
			}
		}
	}
	//no extra data chunk found
	return 0;

}

// Sound_Object_Chunk::get_alternate_locations_chunk: Gives the ALTLOCAT child of this sound's extra data chunk, or 0 if the sound has no extra data chunk or it has no such child.
Object_Alternate_Locations_Chunk* Sound_Object_Chunk::get_alternate_locations_chunk()
{
	Sound_Object_Extra_Data_Chunk* soedc=get_extra_data_chunk();
	if(!soedc) return 0;
	return (Object_Alternate_Locations_Chunk*)soedc->lookup_single_child("ALTLOCAT");
}


/////////////////////////////////////////////////////////////////////////////////////
//class Sound_Object_Extra_Data_Chunk
RIF_IMPLEMENT_DYNCREATE("SOUNDEXD",Sound_Object_Extra_Data_Chunk)

CHUNK_WITH_CHILDREN_LOADER("SOUNDEXD",Sound_Object_Extra_Data_Chunk)

/*
Children for Sound_Object_Extra_Data_Chunk :

"SOUNDNAM"		Sound_Object_Extra_Name_Chunk
"ALTLOCAT"		Object_Alternate_Locations_Chunk
*/


/////////////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("SOUNDNAM",Sound_Object_Extra_Name_Chunk)

Sound_Object_Extra_Name_Chunk::Sound_Object_Extra_Name_Chunk(Chunk_With_Children * parent, const char * data, size_t const chunk_bytes)
:Chunk(parent,"SOUNDNAM")
{
	name=CopyNameFromChunk(data,chunk_bytes,data);
}

// Sound_Object_Extra_Name_Chunk::~Sound_Object_Extra_Name_Chunk: Frees the name.
Sound_Object_Extra_Name_Chunk::~Sound_Object_Extra_Name_Chunk()
{
	delete[] name;
}

// Sound_Object_Extra_Name_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sound_Object_Extra_Name_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	memcpy(data_start,name,strlen(name)+1);
}


// Sound_Object_Extra_Name_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the 12-byte header and the name with its zero byte, brought to a multiple of 4.
size_t Sound_Object_Extra_Name_Chunk::size_chunk()
{
	chunk_size=12;
	chunk_size+=(strlen(name)+4)&~3;
	return chunk_size;
}
/////////////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("INDSOUND",Indexed_Sound_Chunk,4)

Indexed_Sound_Chunk::Indexed_Sound_Chunk(Chunk_With_Children* parent,const char* data,const size_t size)
:Chunk(parent,"INDSOUND")
{
	char const * const start = data;
	CHUNK_EXTRACT(index,int)
	CHUNK_EXTRACT_STRING(wav_name,start,size)
	char const * const inner_at = data;
	inner_range=ReadFromChunk<int>(start,size,data);
	FixSoundRange(inner_range, inner_at, "a sound by number's inner range (INDSOUND)");
	char const * const outer_at = data;
	outer_range=ReadFromChunk<int>(start,size,data);
	FixSoundRange(outer_range, outer_at, "a sound by number's outer range (INDSOUND)");
	max_volume=ReadFromChunk<int>(start,size,data);
	pitch=ReadFromChunk<int>(start,size,data);
	flags=ReadFromChunk<int>(start,size,data);
	num_extra_data=ReadListCount(start,data,size,sizeof(int));

	if(num_extra_data)
	{
		extra_data=new int[num_extra_data];

		for(int i=0;i<num_extra_data;i++)
		{
			CHUNK_EXTRACT(extra_data[i],int)
		}
	}
	else
	{
		extra_data=0;
	}
}

// Indexed_Sound_Chunk::Indexed_Sound_Chunk: Makes the chunk with number 0, no wav file name and no extra numbers.
Indexed_Sound_Chunk::Indexed_Sound_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"INDSOUND")
{
	index=0;
	wav_name=0;
	num_extra_data=0;
	extra_data=0;
}

// Indexed_Sound_Chunk::~Indexed_Sound_Chunk: Frees the extra numbers and the name of the wav file.
Indexed_Sound_Chunk::~Indexed_Sound_Chunk()
{
	delete[] extra_data;
	delete[] wav_name;
}

// Indexed_Sound_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Indexed_Sound_Chunk::fill_data_block(char * data)
{
	CHUNK_FILL_START
	CHUNK_FILL(index,int)
	CHUNK_FILL_STRING(wav_name)
	CHUNK_FILL(inner_range,int)
	CHUNK_FILL(outer_range,int)
	CHUNK_FILL(max_volume,int)
	CHUNK_FILL(pitch,int)
	CHUNK_FILL(flags,int)
	CHUNK_FILL_ARRAY(num_extra_data,extra_data,int)
	
}

// Indexed_Sound_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: 36, plus 4 for the count and 4 for each extra number, plus what the name takes (NameBytesInChunk).
size_t Indexed_Sound_Chunk::size_chunk()
{
	chunk_size=12+24;
	chunk_size+=4+4*num_extra_data;
	chunk_size+=NameBytesInChunk(wav_name);   // what CHUNK_FILL_STRING writes for it

	return chunk_size;
}
