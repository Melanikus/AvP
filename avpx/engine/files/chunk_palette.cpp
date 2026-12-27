// AvP port by Barry Duncan.
// Modified 2026-12-20 for the AvP port:
//   the count of lookup-table blocks, which follows a name of any length, is copied out of its bytes (bytes_read.h), not read in place
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing
// Modified 2026-12-06 for the AvP port:
//   Palette_Outdated, FixedPalette_Outdated, IsFixedPalette and RIF_Child_Chunk's GetMD5Val, RemoveMD5Val and GetMD5Chunk are gone:
//   nothing called them, and they took a level's chunks for their kinds unchecked
//   a Debug build no longer stops on what a level file holds: a palette's table settings with bytes after their blocks
//   a name or a size read from the file is stepped past with StepPastName or StepInChunk (chunk.hpp), never past the end of its chunk
// Modified 2026-11-03 for the AvP port:
//   the TLTCONFG data in a level file is read without going past its end, text is copied using its exact
//   measured length, level file names are kept in a list that grows as needed, and level-editor code was removed
//   a child chunk whose size cannot be real is refused
//   a game mode, its header and its children are only made in their right places, and a game mode must have a header
//   counted lists are measured against their chunks before they're made, and a lighting table's size can't wrap round
//   a name is only read as far as the end of its chunk
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk
//   a colour table is only read from a chunk that holds all of it
//   a texture lighting table that doesn't fit in its chunk refuses the level, and the chunk is written back as the bytes it holds (2026-12-06)
//   that refusal is counted with the file's others, so a file of many such tables writes only its first lines (2026-12-06)

#include <stdio.h>    // snprintf, for a refusal's log line (added 2026-12-06 for the AvP port)

#include "chunk_palette.hpp"
#include "environment_chunk.hpp"
#include "mishchnk.hpp"

#ifndef UseLocalAssert
#define UseLocalAssert 1
#endif
#include "ourasert.h"
#define assert(x) GLOBALASSERT(x)

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(chunk_palette)

///////////////////////////////////////

// Class Environment_Palette_Chunk functions


RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("ENVPALET",Environment_Palette_Chunk,8)

Environment_Palette_Chunk::~Environment_Palette_Chunk ()
{
	if (pixel_data)
	{
		unsigned char * temp_pd = (unsigned char *)pixel_data;
		delete[] temp_pd;
	}
}

// Environment_Palette_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Environment_Palette_Chunk::size_chunk()
{
	chunk_size = 12 + 8 + (width * height * 3 + 3 & ~3);
	return chunk_size;
}

// Environment_Palette_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Environment_Palette_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int*)data_start) = width * height;
	*((int*)(data_start+4)) = flags;
	
	data_start += 8;

	for (int i=0; i<(width*height*3); i++)
	{
		data_start[i] = pixel_data[i];
	}
	
}


///////////////////////////////////////

// Class Preset_Palette_Chunk functions


// Preset_Palette::~Preset_Palette: Frees the colours and the name.
Preset_Palette::~Preset_Palette ()
{
	if (pixel_data)
	{
		unsigned char * temp_pd = (unsigned char *)pixel_data;
		delete[] temp_pd;
	}
	delete[] name;
}

// Preset_Palette::Preset_Palette: Makes a copy of a palette, with its own copy of the colours and the name.
Preset_Palette::Preset_Palette (Preset_Palette const & c)
: size(c.size)
, flags(c.flags)
, reserved1(c.reserved1)
, reserved2(c.reserved2)
, startpos(c.startpos)
, name(0)
, pixel_data(grab_pixel_data(c.size, c.pixel_data))
{
	if (c.name)
	{
		name = new char[strlen(c.name)+1];
		strcpy(name,c.name);
	}
}

// Preset_Palette::operator=: Makes this palette a copy of c: it frees its own colours and name first, then copies the numbers, the colours and the name of c.
Preset_Palette & Preset_Palette::operator = (Preset_Palette const & c)
{
	if (pixel_data)
	{
		unsigned char * temp_pd = (unsigned char *)pixel_data;
		delete[] temp_pd;
	}

	delete[] name;
	name = 0;

	if (c.name)
	{
		name = new char[strlen(c.name)+1];
		strcpy(name,c.name);
	}

	*(int *)&size = c.size;
	*(int *)&flags = c.flags;
	*(int *)&reserved1 = c.reserved1;
	*(int *)&reserved2 = c.reserved2;
	*(int *)&startpos = c.startpos;

	*(const unsigned char * *)&pixel_data = grab_pixel_data(c.size,c.pixel_data);

	return *this;
}



// Preset_Palette::size_chunk: How many bytes this palette takes in a level file: 20 for its five numbers, its colours, and its name with a zero byte, padded to a multiple of 4. A palette with no name counts as 8 bytes of name.
size_t Preset_Palette::size_chunk() const
{
	return 20 + (size * 3 + (name ? strlen(name)+1 : 8) +3 &~3);
}

// Preset_Palette::fill_data_block: Writes this palette at data_start: its five numbers, its colours, then its name, or "unnamed" if it has none. It writes no chunk header; the chunk holding it does that.
void Preset_Palette::fill_data_block (char * data_start)
{
	*(int*)data_start = size;
	*(int*)(data_start+4) = flags;
	*(int*)(data_start+8) = reserved1;
	*(int*)(data_start+12) = reserved2;
	*(int*)(data_start+16) = startpos;
	
	data_start += 20;

	unsigned char const * sptr = pixel_data;

	for (int i=size*3; i; --i, ++sptr, ++data_start)
	{
		*data_start = *sptr;
	}
	strcpy(data_start,name ? name : "unnamed");
}

// The reader of PRSETPAL chunks, Preset_Palette_Chunk, inside any chunk, holding at least 20 bytes. A chunk that breaks the rule refuses the level and is kept as plain bytes. The constructor reads the version number, the flags and three reserved numbers, then the list of palettes: the count is measured against the bytes left (ReadListCount), and each palette is read only while the smallest possible one still fits, else the level is refused and the list stops there.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("PRSETPAL",Preset_Palette_Chunk,20)

Preset_Palette_Chunk::Preset_Palette_Chunk(Chunk_With_Children * const parent, char const * sdata, size_t const ssize)
: Chunk(parent,"PRSETPAL")
, flags(*(int *)(sdata+4))
, version_num(*(int *)sdata)
, reserved1(*(int *)(sdata+8))
, reserved2(*(int *)(sdata+12))
, reserved3(*(int *)(sdata+16))
{
	char const * const start = sdata;
	size_t const smallest_palette = 24;   // five numbers and a name, with no colours

	sdata += 20;

	int const pplistsize = ReadListCount(start, sdata, ssize, smallest_palette);

	for (int i = pplistsize; i; --i)
	{
		// colours can use up the room that the count was measured against
		if ((size_t)(sdata - start) + smallest_palette > ssize)
		{
			RefuseTheLevelFor(0, "a palette (PRSETPAL)", sdata, "runs past the end of its chunk");
			break;
		}

		Preset_Palette current(sdata, ssize - (sdata - start));
		StepInChunk(start, ssize, sdata, current.size_chunk());
		pplist.add_entry(current);
	}
}


// Preset_Palette_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Preset_Palette_Chunk::size_chunk ()
{
	chunk_size = 12 + 24;

	for (LIF<Preset_Palette> li(&pplist); !li.done(); li.next())
	{
		chunk_size += li().size_chunk();
	}

	return chunk_size;
}

// Preset_Palette_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Preset_Palette_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*(int *) data_start = chunk_size;

	data_start += 4;

	*(int*)data_start = version_num;
	*(int*)(data_start+4) = flags;
	*(int*)(data_start+8) = reserved1;
	*(int*)(data_start+12) = reserved2;
	*(int*)(data_start+16) = reserved3;
	*(int*)(data_start+20) = pplist.size();

	data_start += 24;

	for (LIF<Preset_Palette> li(&pplist); !li.done(); li.next())
	{
		Preset_Palette current(li());

		current.fill_data_block(data_start);
		data_start += current.size_chunk();
	}
}


///////////////////////////////////////

// Class Environment_TLT_Chunk functions


// The reader of ENVTXLIT chunks, Environment_TLT_Chunk, inside any chunk, holding at least 32 bytes. A chunk that breaks the rule refuses the level and is kept as plain bytes. The constructor reads the width, the number of levels, five reserved numbers and the flags, then either the name of a file (external-file flag) or the table. A table that does not fit in the chunk, or a negative width or number of levels, refuses the level with a line in the log, and the width and the number of levels become 0.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("ENVTXLIT",Environment_TLT_Chunk,32)

Environment_TLT_Chunk::Environment_TLT_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize)
: Chunk (parent, "ENVTXLIT"), width (*((int*)(sdata))),
	num_levels (*((int*)(sdata+4))), flags(*(int *)(sdata+28)), filename(0), table (0)
{
	for (int i=0; i<ChunkTLT_NumReserved; ++i) reserved[i] = *(int *)(sdata+8+(i<<2));

	if (flags & ChunkTLTFlag_ExternalFile)
	{
		filename = CopyNameFromChunk(sdata, ssize, sdata+32);
	}
	else if (width >= 0 && num_levels >= 0 && (unsigned long long)width * num_levels + 32 <= ssize)
	{
		// both numbers come from the file, so it's measured with room to spare, and a table that doesn't fit is left out
		table = new unsigned char [width*num_levels];
		unsigned char * tableptr = table;
		unsigned char const * sdataptr = (unsigned char *)(sdata+32);
		for (int i=width*num_levels; i; --i)
		{
			*tableptr++ = *sdataptr++;
		}
	}
	else
	{
		// A table that doesn't fit in its chunk, or a width or a number of levels below 0, can't be real, so the level is refused, and the
		// log says why. Both numbers become 0, so the chunk is measured and written back as the 44 bytes it really holds: kept as the file
		// gave them, size_chunk measured 44 + width x levels bytes, and fill_data_block wrote that many zeros, which for a width of -1
		// meant counting down from -1, far past the end of its block. All 10 tables in the game's own levels fit. (Added 2026-12-06 for
		// the AvP port.)
		// The file goes on being read after this, so the refusal goes through RefuseTheLevel (chunk.cpp), as the level's other checks do:
		// a file of many such tables writes the lines of only its first MostRefusalLinesPerFile, then one saying how many more there were.
		// It finds the file from this chunk, and so needs no Parent_File. (Added 2026-12-06 for the AvP port.)
		char line[200] = { 0 };

		snprintf(line, sizeof(line) - 1, "level: a texture lighting table (ENVTXLIT) of %d by %d doesn't fit in the %u bytes its chunk holds, "
			"so the level is refused", width, num_levels, (unsigned int)ssize);
		RefuseTheLevel(this, line);

		width = 0;
		num_levels = 0;
	}
	
}

// Environment_TLT_Chunk::~Environment_TLT_Chunk: Frees the table and the file name.
Environment_TLT_Chunk::~Environment_TLT_Chunk ()
{
	delete[] table;
	delete[] filename;
}

// Environment_TLT_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Environment_TLT_Chunk::size_chunk()
{
	if (flags & ChunkTLTFlag_ExternalFile)
	{
		if (filename)
		{
			chunk_size = 12 + 32 + (strlen(filename)+4 & ~3);
		}
		else
		{
			chunk_size = 12 + 32 + 4; 
		}
	}
	else
	{
		chunk_size = 12 + 32 + width * num_levels;
	}
	return(chunk_size);
	
}

// Environment_TLT_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Environment_TLT_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int*)data_start) = width;
	*((int*)(data_start+4)) = num_levels;
	
	data_start += 8;
	
	int i;
	for (i=0; i < ChunkTLT_NumReserved ; ++i, data_start+=4)
		*((int *)data_start) = reserved[i];

	*(int *)data_start = flags;
	data_start+=4;

	if (flags & ChunkTLTFlag_ExternalFile)
	{
		if (filename)
			memcpy(data_start,filename,strlen(filename)+1);
		else
			*data_start = 0;
	}
	else
	{
		if (table)
		{
			unsigned char * tableptr = table;

			for (i=width*num_levels; i; --i)
			{
				*data_start++ = *tableptr++;
			}
		}
		else
		{
			for (i=width*num_levels; i; --i)
			{
				*data_start++ = 0;
			}
		}
	}
}


///////////////////////////////////////

// Class TLT_Config_Chunk functions

// TLTCC_Flags::TLTCC_Flags: Makes the flags from the number a level file holds; bit 0 is allow_v2 and bit 1 is nodefault, and any other bit is dropped.
TLTCC_Flags::TLTCC_Flags(unsigned int data)
: allow_v2  (data & 0x00000001 ? 1 : 0)
, nodefault (data & 0x00000002 ? 1 : 0)
{
}

// TLTCC_Flags::operator unsigned int: Gives the flags back as the number a level file holds: bit 0 for allow_v2 and bit 1 for nodefault.
TLTCC_Flags::operator unsigned int () const
{
	return
		allow_v2  * 0x00000001 +
		nodefault * 0x00000002 ;
}

// The reader of TLTCONFG chunks, TLT_Config_Chunk, inside any chunk. The constructor reads the settings only while they fit in the chunk: a chunk under 28 bytes keeps the defaults, a name with no end inside the chunk leaves the settings after it at their defaults, and only the blocks that fit are kept. Nothing after the blocks is read.
RIF_IMPLEMENT_DYNCREATE("TLTCONFG",TLT_Config_Chunk)

TLT_Config_Chunk::TLT_Config_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize)
: Chunk (parent, "TLTCONFG")
, srcrifname(0)
, num_shades_white(0)
, table_size(256)
, palette_size(0)
, flags(0)
{
	reserved[0] = reserved[1] = reserved[2] = 0;

	// sdata is ssize bytes of a .rif file (level data, possibly a custom level): read nothing past it.
	// A chunk too short for a field keeps the defaults, or the blocks that fit.
	char const * const sdata_end = sdata + ssize;

	if (ssize < 28) {
		return;
	}

	num_shades_white = *(unsigned int const *)sdata;
	table_size       = *(unsigned int const *)(sdata+4);
	flags            = TLTCC_Flags(*(unsigned int const *)(sdata+8));
	palette_size     = *(unsigned int const *)(sdata+12);
	if (!table_size) table_size = 256;

	sdata+=16;

	for (int i=0; i<3; ++i, sdata+=4) reserved[i] = *(int *)sdata;
	
	// the name, its NUL and its padding must all be inside the chunk (a name with no NUL gives len > room)
	size_t const room = sdata_end - sdata;
	size_t const name_length = strnlen(sdata, room);
	unsigned int const len = name_length+4&~3;
	if (len > room) {
		return;
	}
	srcrifname = new char[len];
	memcpy(srcrifname,sdata,len);
	// len > name_length, so the copy holds the name's NUL; the last byte (that NUL or padding after it) is 0 as well
	srcrifname[len-1] = 0;
	sdata += len;
	
	if (sdata_end - sdata < 4) {
		return;
	}
	// the 4 bytes are there (the check above); they follow the lookup table's name, of any length, so they are copied out and not read in place
	unsigned int listsize = (unsigned int)ReadFromBytes<int>(sdata);
	sdata += 4;

	// keep only the blocks that fit (TLTConfigBlock::Size() is 48)
	size_t const blocks_that_fit = (sdata_end - sdata) / 48;
	bool const blocks_dropped = listsize > blocks_that_fit;
	if (blocks_dropped) listsize = (unsigned int)blocks_that_fit;

	while (listsize)
	{
		TLTConfigBlock block(sdata);
		sdata += block.Size();
		blocks.add_entry_end(block);
		listsize--;
	}
	
	// Bytes after the blocks are never read. A file can hold them, so they stop nothing, not even a Debug build: an assert is for a
	// mistake in the code, never for what a file holds. All 24 of these in the game's own files are exactly the size they give.
}

// TLT_Config_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t TLT_Config_Chunk::size_chunk()
{
	chunk_size = 44 + (srcrifname ? strlen(srcrifname) : 0) + 4 &~3;
	for (LIF<TLTConfigBlock> tbli(&blocks); !tbli.done(); tbli.next())
	{
		chunk_size += tbli().Size();
	}
	return chunk_size;
}

// TLT_Config_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void TLT_Config_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;

	*((int *) data_start) = chunk_size;
	data_start += 4;

	*(unsigned int *)data_start = num_shades_white;
	data_start += 4;

	*(unsigned int *)data_start = table_size;
	data_start += 4;

	*(unsigned int *)data_start = flags;
	data_start += 4;

	*(unsigned int *)data_start = palette_size;
	data_start += 4;

	for (int i=0; i<3 ; ++i, data_start+=4)
		*(int *)data_start = reserved[i];

	strcpy(data_start,srcrifname ? srcrifname : "");
	
	data_start += strlen(data_start) + 4 &~3;

	*(int *)data_start = blocks.size();
	data_start+=4;

	for (LIF<TLTConfigBlock> tbli(&blocks); !tbli.done(); tbli.next())
	{
		tbli().WriteData(data_start);
		data_start += tbli().Size();
	}
}


///////////////////////////////////////

// Class Environment_Data_Chunk functions

// constructor from buffer

// These two keep a pointer to their parent as a particular kind of chunk, so they can only be made under that kind. In the game's own
// levels all 14 game modes are in the environment data, and all 88 of these children are in a game mode.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("GAMEMODE",Environment_Game_Mode_Chunk,"REBENVDT",Environment_Data_Chunk)

/*
Children For  Environment_Game_Mode_Chunk :


"GMODHEAD"		Environment_Game_Mode_Header_Chunk
"ENVPALET"		Environment_Palette_Chunk
"ENVTXLIT"		Environment_TLT_Chunk
"TLTCONFG"		TLT_Config_Chunk
"CLRLOOKP"		Coloured_Polygons_Lookup_Chunk
"MATCHIMG"		Matching_Images_Chunk
"SHBMPNAM"		External_Shape_BMPs_Store_Chunk
"RIFCHILD"		RIF_Child_Chunk
"SETPALST"		Preset_Palette_Store_Chunk
"BMPMD5ID"		Bitmap_MD5_Chunk
*/


Environment_Game_Mode_Chunk::Environment_Game_Mode_Chunk(Chunk_With_Children* const parent,const char* data,size_t const size)
:Chunk_With_Children(parent,"GAMEMODE") , header(0), envd_parent((Environment_Data_Chunk *)parent)
{
	const char * buffer_ptr = data;
	while ((data-buffer_ptr)< (signed) size) {
		if (!ChildChunkFits(data, buffer_ptr, (signed) size)) {
			RefuseChildChunk("GAMEMODE", data);
			break;
		}
		
		DynCreate(data);
		data += *(int *)(data + 8);
	}

	// The game reads a game mode's name through its header with no check. All 14 in the game's own levels have one.
	if (!header)
	{
		RefuseTheLevelFor(0, "a game mode (GAMEMODE)", 0, "holds no header (GMODHEAD), which every game mode must hold");
	}
}

// header chunk
// This constructor writes into its parent, so it can only be made under a game mode. Under anything else it's a chunk nothing reads.
// All 14 of these in the game's own levels are inside a game mode.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("GMODHEAD",Environment_Game_Mode_Header_Chunk,"GAMEMODE",Environment_Game_Mode_Chunk,20)

Environment_Game_Mode_Header_Chunk::Environment_Game_Mode_Header_Chunk(Chunk_With_Children * const parent, const char * pdata, size_t const chunk_bytes)
: Chunk (parent, "GMODHEAD"), flags(0), rif_files()
{
	char const * const chunk_start = pdata;
	flags = *((int *) pdata);

	pdata+=4;

	for (int i=0; i<ChunkGMod_NumReserved; i++, pdata+=4)
	{
		reserved[i] = *((int *) pdata);
	}

	version_num = *(int *)pdata;
	pdata+=4;
	
	size_t length = 0;
	mode_identifier = CopyNameFromChunk(chunk_start, chunk_bytes, pdata, &length);
	StepInChunk(chunk_start, chunk_bytes, pdata, length + 1);   // a name and its zero byte, with nothing to bring it to a multiple of 4

	// A list of names, which ends at an empty one or at the end of the chunk
	while ((size_t)(pdata - chunk_start) < chunk_bytes && *pdata)
	{
		int const name_length = NameLengthInChunk(pdata, chunk_bytes - (size_t)(pdata - chunk_start));

		if (name_length < 0)
		{
			RefuseTheLevelFor(0, "a name in a game mode's list (GMODHEAD)", pdata, "has no end before its chunk's");
			break;
		}

		rif_files.push_back(pdata);

		pdata += name_length + 1;
	}

	((Environment_Game_Mode_Chunk*)parent)->header = this;
}


// Environment_Game_Mode_Header_Chunk::~Environment_Game_Mode_Header_Chunk: Frees the name of the mode.
Environment_Game_Mode_Header_Chunk::~Environment_Game_Mode_Header_Chunk()
{
	delete[] mode_identifier;
}
	


// Environment_Game_Mode_Header_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Environment_Game_Mode_Header_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = flags;
	data_start+=4;

	for (int i=0; i<ChunkGMod_NumReserved; i++, data_start+=4)
	{
		*((int *) data_start) = reserved[i];
	}
	*(int *)data_start = version_num;
	data_start+=4;
	
	strcpy ((data_start), mode_identifier);

	data_start += strlen(mode_identifier) + 1;

	for (size_t i = 0; i < rif_files.size(); ++i)
	{
		memcpy(data_start,rif_files[i].c_str(),rif_files[i].size()+1);

		data_start += rif_files[i].size()+1;
	}

	*data_start = 0; // double 0-byte terminator
}

	
// Environment_Game_Mode_Header_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Environment_Game_Mode_Header_Chunk::size_chunk ()
{
	chunk_size = 12+20+(strlen(mode_identifier)+1);

	for (size_t i = 0; i < rif_files.size(); ++i)
	{
		chunk_size += rif_files[i].size()+1;
	}

	chunk_size += 4; // 1 byte terminator, 3(max) to pad
	chunk_size &= ~3;
	return chunk_size;
}



////////////////////////////////////////

// Class RIF_Child_Chunk - for RIFs in game modes containing graphics
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("RIFCHILD",RIF_Child_Chunk,"GAMEMODE",Environment_Game_Mode_Chunk,12)

RIF_Child_Chunk::~RIF_Child_Chunk()
{
	delete[] filename;
	delete[] rifname;
}

// RIF_Child_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t RIF_Child_Chunk::size_chunk()
{
	chunk_size = 12 + 12 + (strlen(rifname)+1 +3 &~3) + 4 + (strlen(filename)+1 +3 &~3) + 4;

	for (LIF<BMP_Flags> li(&bmps); !li.done(); li.next())
	{
		chunk_size += 8 + strlen(li().filename)+1 +3 & ~3;
	}

	return chunk_size;
}

// RIF_Child_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void RIF_Child_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	for (int i=0; i<ChunkRIFChild_NumReserved; i++, data_start+=4)
	{
		*((int *) data_start) = reserved[i];
	}

	*(RCC_Flags *)data_start = flags;
	data_start += 4;

	strcpy(data_start,rifname);
	data_start += strlen(rifname)+1 +3 &~3;

	*((int *) data_start) = version_num;

	data_start += 4;

	memcpy(data_start,filename,strlen(filename)+1);
	data_start += strlen(filename)+1 +3 &~3;

	*((int *) data_start) = bmps.size();
	data_start += 4;

	for (LIF<BMP_Flags> li(&bmps); !li.done(); li.next())
	{
		*((int *) data_start) = li().flags;
		data_start += 4;
		*((int *) data_start) = li().version_num & BMPFLAGS_VERSION_NUM_MASK | li().enum_id << BMPFLAGS_ENUMID_SHIFT;
		data_start += 4;

		memcpy(data_start, li().filename, strlen(li().filename)+1);
		data_start += strlen(li().filename)+1 +3 &~3;
	}

}

// Reads the chunk from its bytes: two reserved numbers, the flags, the two names, the version number and the list of pictures. Each name is copied only as far as the end of the chunk (CopyNameFromChunk), the count of pictures is measured against the bytes left (ReadListCount), and a picture is read only while the smallest possible one still fits, else the level is refused and the list stops there.
RIF_Child_Chunk::RIF_Child_Chunk (Chunk_With_Children * const parent, const char * sdata, size_t const ssize)
: Chunk(parent,"RIFCHILD"), egm_parent((Environment_Game_Mode_Chunk * const)parent)
{
	char const * const start = sdata;
	int i;
	for (i=0; i<ChunkRIFChild_NumReserved; i++, sdata+=4)
	{
		reserved[i] = *((int *) sdata);
	}
	flags = *(RCC_Flags *)sdata;
	sdata += 4;

	size_t len = 0;
	rifname = CopyNameFromChunk(start, ssize, sdata, &len);
	StepPastName(start, ssize, sdata, len);

	version_num = ReadFromChunk<int>(start, ssize, sdata);

	filename = CopyNameFromChunk(start, ssize, sdata, &len);
	StepPastName(start, ssize, sdata, len);

	size_t const smallest_image = 12;   // two numbers and a name
	int const listsize = ReadListCount(start, sdata, ssize, smallest_image);

	for (i = listsize; i; --i)
	{
		// names can be longer than the smallest, so they can use up the room that the count was measured against
		if ((size_t)(sdata - start) + smallest_image > ssize)
		{
			RefuseTheLevelFor(0, "an image in a list of images (RIFCHILD)", sdata, "runs past the end of its chunk");
			break;
		}

		BMP_Flags temp;
		temp.flags = *(BMPN_Flags *)sdata;
		sdata += 4;
		temp.enum_id = (int)(*(unsigned int *)sdata >> BMPFLAGS_ENUMID_SHIFT);
		temp.version_num = *(int *)sdata & BMPFLAGS_VERSION_NUM_MASK;
		sdata += 4;

		temp.filename = CopyNameFromChunk(start, ssize, sdata, &len);
		StepPastName(start, ssize, sdata, len);

		bmps.add_entry(temp);
	}
	
}

/////////////////////////////////
// Preset_Palette_Store_Chunk
// ties in with RIF_Child_Chunk
// the filenames (-dirname) should match

// The reader of SETPALST chunks, Preset_Palette_Store_Chunk, inside any chunk, holding at least 20 bytes. A chunk that breaks the rule refuses the level and is kept as plain bytes. The constructor reads the version number, the flags, three reserved numbers and the level file name, then the list of palettes: the count is measured against the bytes left (ReadListCount), and each palette is read only while the smallest possible one still fits, else the level is refused and the list stops there.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("SETPALST",Preset_Palette_Store_Chunk,20)

Preset_Palette_Store_Chunk::Preset_Palette_Store_Chunk(Chunk_With_Children * const parent, char const * sdata, size_t const ssize)
: Chunk(parent,"SETPALST")
, flags(*(int *)(sdata+4))
, version_num(*(int *)sdata)
, reserved1(*(int *)(sdata+8))
, reserved2(*(int *)(sdata+12))
, reserved3(*(int *)(sdata+16))
{
	char const * const start = sdata;
	size_t const smallest_palette = 24;   // five numbers and a name, with no colours

	sdata += 20;

	size_t len = 0;
	rifname = CopyNameFromChunk(start, ssize, sdata, &len);
	StepPastName(start, ssize, sdata, len);

	int const pplistsize = ReadListCount(start, sdata, ssize, smallest_palette);

	for (int i = pplistsize; i; --i)
	{
		// colours can use up the room that the count was measured against
		if ((size_t)(sdata - start) + smallest_palette > ssize)
		{
			RefuseTheLevelFor(0, "a palette (SETPALST)", sdata, "runs past the end of its chunk");
			break;
		}

		Preset_Palette current(sdata, ssize - (sdata - start));
		StepInChunk(start, ssize, sdata, current.size_chunk());
		pplist.add_entry(current);
	}
}


// Preset_Palette_Store_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Preset_Palette_Store_Chunk::size_chunk ()
{
	chunk_size = 12 + 24 + strlen(rifname)+1+3 &~3;

	for (LIF<Preset_Palette> li(&pplist); !li.done(); li.next())
	{
		chunk_size += li().size_chunk();
	}

	return chunk_size;
}

// Preset_Palette_Store_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Preset_Palette_Store_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*(int *) data_start = chunk_size;

	data_start += 4;

	*(int*)data_start = version_num;
	*(int*)(data_start+4) = flags;
	*(int*)(data_start+8) = reserved1;
	*(int*)(data_start+12) = reserved2;
	*(int*)(data_start+16) = reserved3;
	data_start += 20;

	strcpy(data_start,rifname);
	data_start+=strlen(rifname)+1+3 &~3;

	*(int*)(data_start) = pplist.size();
	data_start += 4;

	for (LIF<Preset_Palette> li(&pplist); !li.done(); li.next())
	{
		Preset_Palette current(li());

		current.fill_data_block(data_start);
		data_start += current.size_chunk();
	}
}





///////////////////////////////////////

// Class Coloured_Polygons_Lookup_Chunk functions

// simple 32K tables for palettes to quickly map coloured
// polygons to the right palette colour on loading, with 15-bit definition


// The reader of CLRLOOKP chunks, Coloured_Polygons_Lookup_Chunk, inside any chunk, holding at least 32 bytes. A chunk that breaks the rule refuses the level and is kept as plain bytes. The constructor reads the flags and seven reserved numbers, then either the name of a file (external-file flag) or the table of 32768 entries; a chunk that is too small for the whole table refuses the level and has no table.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("CLRLOOKP",Coloured_Polygons_Lookup_Chunk,32)

Coloured_Polygons_Lookup_Chunk::Coloured_Polygons_Lookup_Chunk (Chunk_With_Children * parent, const char * sdata, size_t const ssize)
: Chunk (parent, "CLRLOOKP"), flags (*((int*)(sdata))),
	filename(0), table (0)
{
	int i;
	for (i=0; i<ChunkCPLU_NumReserved; ++i) reserved[i] = *(int *)(sdata+4+(i<<2));

	if (flags & ChunkCPLUFlag_ExternalFile)
	{
		filename = CopyNameFromChunk(sdata, ssize, sdata+32);
	}
	else
	{
		// The table is always this big, and it comes after the 32 bytes of numbers, so only a chunk that holds all of it gets one.
		if (ssize < 32 + (size_t)(1<<15))
		{
			RefuseTheLevelFor(0, "a colour lookup (CLRLOOKP)", sdata, "is smaller than its 32 bytes of numbers and its table of 32768");
			return;
		}

		table = new unsigned char [1<<15];
		unsigned char * tableptr = table;
		unsigned char const * sdataptr = (unsigned char *)(sdata+32);
		for (i=1<<15; i; --i)
		{
			*tableptr++ = *sdataptr++;
		}
	}

}

// Coloured_Polygons_Lookup_Chunk::~Coloured_Polygons_Lookup_Chunk: Frees the table and the file name.
Coloured_Polygons_Lookup_Chunk::~Coloured_Polygons_Lookup_Chunk ()
{
	delete[] table;
	delete[] filename;
}

// Coloured_Polygons_Lookup_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Coloured_Polygons_Lookup_Chunk::size_chunk()
{
	if (flags & ChunkCPLUFlag_ExternalFile)
	{
		if (filename)
		{
			chunk_size = 12 + 32 + (strlen(filename)+4 & ~3);
		}
		else
		{
			chunk_size = 12 + 32 + 4; 
		}
	}
	else
	{
		chunk_size = 12 + 32 + (1<<15);
	}
	return(chunk_size);
	
}

// Coloured_Polygons_Lookup_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Coloured_Polygons_Lookup_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int*)data_start) = flags;
	
	data_start += 4;

	int i;
	for (i=0; i < ChunkCPLU_NumReserved ; ++i, data_start+=4)
		*((int *)data_start) = reserved[i];

	if (flags & ChunkCPLUFlag_ExternalFile)
	{
		if (filename)
			memcpy(data_start,filename,strlen(filename)+1);
		else // escape
			*data_start = 0;
	}
	else
	{
		if (table)
		{
			unsigned char * tableptr = table;

			for (i=1<<15; i; --i)
			{
				*data_start++ = *tableptr++;
			}
		}
		else // escape
		{
			for (i=1<<15; i; --i)
			{
				*data_start++ = 0;
			}
		}
	}
}
