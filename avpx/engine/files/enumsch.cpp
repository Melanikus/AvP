// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing
// Modified 2026-12-06 for the AvP port:
//   a name or a size read from the file is stepped past with StepPastName or StepInChunk (chunk.hpp), never past the end of its chunk
// Modified 2026-11-04 for the AvP port:
//   a list of enums is measured against its chunk before it's read
//   a name is only read as far as the end of its chunk
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused

#include <string.h>

#include "enumsch.hpp"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(enumsch)

Enum_Constant::Enum_Constant(char const * const _cname, int const _value) : cname(0), value(_value), reserved(0)
{
	if (_cname)
	{
		cname = new char[strlen(_cname)+1];
		strcpy(cname,_cname);
	}
}

// Enum_Constant::Enum_Constant: Makes a copy with its own copy of the name.
Enum_Constant::Enum_Constant(Enum_Constant const & ec2) : cname(0), value(ec2.value), reserved(ec2.reserved)
{
	if (ec2.cname)
	{
		cname = new char[strlen(ec2.cname)+1];
		strcpy(cname,ec2.cname);
	}
}

// Enum_Constant::operator=: Makes this constant a copy of ec2: its own name is freed first, then a copy of the name of ec2 is kept, with the value and the reserved number.
Enum_Constant & Enum_Constant::operator = (Enum_Constant const & ec2)
{
	delete[] cname;
	cname = 0;
	value = ec2.value;
	reserved = ec2.reserved;
	if (ec2.cname)
	{
		cname = new char[strlen(ec2.cname)+1];
		strcpy(cname,ec2.cname);
	}

	return *this;
}

// Enum_Constant::operator==: Whether both constants have a name and the names are the same (the case of the letters counts).
BOOL Enum_Constant::operator == (Enum_Constant const & ec2) const
{
	if (cname && ec2.cname)
		if (!strcmp(cname,ec2.cname)) return TRUE;
	return FALSE;
}

// Enum_Constant::operator !=: Whether the two constants differ: they do unless both have a name and the names are the same.
BOOL Enum_Constant::operator != (Enum_Constant const & ec2) const
{
	if (cname && ec2.cname)
		if (!strcmp(cname,ec2.cname)) return FALSE;
	return TRUE;
}

// Enum_Constant::operator <: Whether the name of this constant sorts before the name of ec2; the answer is no when either has no name.
BOOL Enum_Constant::operator < (Enum_Constant const & ec2) const
{
	if (cname && ec2.cname)
		if (strcmp(cname,ec2.cname)<0) return TRUE;
	return FALSE;
}


// Enum_Constant::Enum_Constant: Reads the constant from a level file's bytes: the value, the reserved number, then the name (none when its first byte is the zero byte). The chunk's reader has checked that the name ends inside the chunk before it makes the constant.
Enum_Constant::Enum_Constant(char const * sdata)
: cname(0), value(*(int *)sdata), reserved(*(int *)(sdata+4))
{
	sdata+=8;
	if (*sdata)
	{
		cname = new char[strlen(sdata)+1];
		strcpy(cname,sdata);
	}
}

// Enum_Constant::size_chunk: How many bytes the constant takes in a level file: 8 for the value and the reserved number, then its name with its zero byte (1 byte when it has no name), brought to a multiple of 4.
size_t Enum_Constant::size_chunk() const
{
	return 8 + ((cname ? strlen(cname)+1 : 1) +3 &~3);
}

// Enum_Constant::fill_data_block: Writes the constant at data_start: the value, the reserved number, then the name (an empty one when it has none). It writes no chunk header.
void Enum_Constant::fill_data_block (char * data_start)
{
	*(int*)data_start = value;
	*(int*)(data_start+4) = reserved;
	
	data_start += 8;

	strcpy(data_start,cname ? cname : "");
}


///////
// The reader of BMPENUMS chunks, BMP_Enums_Chunk, inside any chunk, holding at least 8 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("BMPENUMS",BMP_Enums_Chunk,8)

BMP_Enums_Chunk::BMP_Enums_Chunk(Chunk_With_Children * const parent, char const * sdata, size_t const ssize)
: Chunk(parent,"BMPENUMS"), ctype(0), reserved1(*(int *)sdata), reserved2(*(int *)(sdata+4))
{
	char const * const start = sdata;
	size_t const smallest_enum = 12;   // two numbers and a name

	sdata+=8;
	size_t len = 0;
	ctype = CopyOptionalNameFromChunk(start, ssize, sdata, &len);

	StepPastName(start, ssize, sdata, len);

	int const enlistsize = ReadListCount(start, sdata, ssize, smallest_enum);

	for (int i = enlistsize; i; --i)
	{
		// names can be longer than the smallest, so they can use up the room that the count was measured against
		if ((size_t)(sdata - start) + smallest_enum > ssize)
		{
			RefuseTheLevelFor(0, "a name in a list of image names (BMPENUMS)", sdata, "runs past the end of its chunk");
			break;
		}

		// An enum measures its name by looking for its end, 8 bytes in, so that has to be inside the chunk
		if (NameLengthInChunk(sdata + 8, ssize - ((size_t)(sdata - start) + 8)) < 0)
		{
			RefuseTheLevelFor(0, "a name in a list of image names (BMPENUMS)", sdata, "has no end before its chunk's");
			break;
		}

		Enum_Constant current(sdata);
		StepInChunk(start, ssize, sdata, current.size_chunk());
		enums.add_entry(current);
	}
}

// BMP_Enums_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t BMP_Enums_Chunk::size_chunk ()
{
	chunk_size = 12 + 8 + (ctype ? strlen(ctype)+1 : 1) + 4 +3 &~3;

	for (LIF<Enum_Constant> li(&enums); !li.done(); li.next())
	{
		chunk_size += li().size_chunk();
	}
	return chunk_size;
}

// BMP_Enums_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void BMP_Enums_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;

	*(int *) data_start = chunk_size;
	data_start += 4;

	*(int*)data_start = reserved1;
	*(int*)(data_start+4) = reserved2;
	data_start += 8;

	strcpy(data_start,ctype ? ctype : "");
	data_start += strlen(data_start)+1 +3 &~3;

	*(int *)data_start = enums.size();
	data_start += 4;

	for (LIF<Enum_Constant> li(&enums); !li.done(); li.next())
	{
		Enum_Constant current(li());

		current.fill_data_block(data_start);
		data_start += current.size_chunk();
	}

}

