// AvP port by Barry Duncan.
// Modified 2026-12-06 for the AvP port:
//   Sound_Object_Extra_Data_Chunk::get_sound_chunk is gone (chunk_sound.cpp)
// Modified 2026-11-03 for the AvP port:
//   removed the declarations of code only the level editor used: the game itself never runs it; added a
//   check on the sound numbers a level file gives
//   a chunk for collections of sounds, which was only ever a comment, is gone

#ifndef _sndchunk_hpp
#define _sndchunk_hpp 1
#include "chunk_type.hpp"

#define SoundObjectFlag_NotPlayingAtStart 0x00000001
#define SoundObjectFlag_NoLoop			  0x00000002
	 
class Object_Alternate_Locations_Chunk;
class Sound_Object_Extra_Data_Chunk;

// A sound placed in a level, as a SOUNDOB2 chunk: its place, its inner and outer range in millimetres, its biggest volume (0 to 127), a pitch shift, flags (SoundObjectFlag_NotPlayingAtStart and SoundObjectFlag_NoLoop), a probability, a spare number, its name (snd_name) and the name of its wav file (wav_name, which may be missing).
class Sound_Object_Chunk : public Chunk
{
public:
	
	// A new one, made by the program.
	Sound_Object_Chunk (Chunk_With_Children * parent, 
											ChunkVectorInt & pos,
											const char * name
											);
	// constructor from buffer
	Sound_Object_Chunk (Chunk_With_Children * parent, const char * sdata, size_t /*ssize*/);

	// Frees the two names.
	~Sound_Object_Chunk ();
	
	ChunkVectorInt position;

	unsigned long inner_range; //millimetres
	unsigned long outer_range; //millimetres
	int max_volume; //from 0 to 127
	int	pitch;	   //pitch shift in 1/1536ths of an actave
	
	int flags;
	int probability;
	int pad3;
	
	char * snd_name;
	char * wav_name;
	
	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: 52, plus the two names with their zero bytes (a missing wav name counts as one zero byte), then 1 to 4 more to bring it to a multiple of 4.
	size_t size_chunk ()
	{
		chunk_size = 12 + 3*4 + 7*4 + strlen(snd_name) + 1;
		if (wav_name)
		{
			chunk_size += strlen (wav_name);
		}
		else
		{
			chunk_size += 1;
		}
		
		chunk_size +=  4 - chunk_size%4;
		return (chunk_size);
	}
	
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block (char *);
	
	// Works out the ID of the sound from its name: the first 7 bytes of the MD5 sum of snd_name, followed by a zero byte.
	ObjectID CalculateID();

	// Finds, among the SOUNDEXD chunks next to this one, the one whose SOUNDNAM child has the name of this sound. Gives 0 if there is none.
	Sound_Object_Extra_Data_Chunk* get_extra_data_chunk();

	// Gives the ALTLOCAT child of this sound's extra data chunk, or 0 if the sound has no extra data chunk or it has no such child.
	Object_Alternate_Locations_Chunk* get_alternate_locations_chunk();

private:

	friend class Special_Objects_Chunk;


	
};

//For attaching extra data to the sound objects
class Sound_Object_Extra_Data_Chunk : public Chunk_With_Children
{
public:
	Sound_Object_Extra_Data_Chunk (Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file
};
	
//Needed so I can match the extra data chunk with the appropriate sound chunk
class Sound_Object_Extra_Name_Chunk : public Chunk
{
public :	
	Sound_Object_Extra_Name_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	// Frees the name.
	~Sound_Object_Extra_Name_Chunk();
	
	char* name;

	
	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the 12-byte header and the name with its zero byte, brought to a multiple of 4.
	virtual size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);
};



#define IndexedSoundFlag_Loop 0x00000001
// A sound with a number, as an INDSOUND chunk: its number, the name of its wav file, its inner and outer range in millimetres, its biggest volume (0 to 127), a pitch shift, flags (IndexedSoundFlag_Loop) and a list of extra numbers.
class Indexed_Sound_Chunk : public Chunk
{
public :

	Indexed_Sound_Chunk(Chunk_With_Children* parent,const char*,const size_t);   // reads it from its bytes in the file
	// Makes the chunk with number 0, no wav file name and no extra numbers.
	Indexed_Sound_Chunk(Chunk_With_Children* parent);
	// Frees the extra numbers and the name of the wav file.
	~Indexed_Sound_Chunk();

	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: 36, plus 4 for the count and 4 for each extra number, plus what the name takes (NameBytesInChunk).
	size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	void fill_data_block(char*);

	int index;
	char* wav_name;
	unsigned long inner_range; //millimetres
	unsigned long outer_range; //millimetres
	int max_volume; //from 0 to 127
	int	pitch; //pitch shift in 1/1536ths of an actave
	int flags;
	
	int num_extra_data;
	int* extra_data;

	// The game keeps a list of sounds, just long enough for the highest number it finds, and uses each sound's number
	// as its place in that list. The number comes straight from the level file, so it could be anything. A negative
	// number would point in front of the list, and a huge one would need more memory than the size sum can count,
	// which leaves a list far too short. Numbers in the game's own files run from 0 to 39, so this limit leaves plenty
	// of room. Anything using index as a place in a list must skip a sound that fails this check.
	static const int Max_Sound_Number = 4095;
	// Whether index can be used as a place in the list of sounds: from 0 to Max_Sound_Number (4095).
	bool index_is_valid() const { return index >= 0 && index <= Max_Sound_Number; }
};

#endif
