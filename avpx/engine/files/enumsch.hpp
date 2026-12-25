#ifndef _included_enumsch_hpp_
#define _included_enumsch_hpp_

#include "chunk.hpp"

// A named number: the name of a constant (cname), its value and a reserved number. A BMPENUMS chunk keeps a list of them. Two are the same when both have a name and the names are the same; one comes before another when its name sorts before the other's.
class Enum_Constant
{
public:
	char * cname;
	int value;
	int reserved;

	// Makes a constant with no name, a value of 0 and a reserved number of 0.
	Enum_Constant() : cname(0), value(0), reserved(0) {}

	// Frees the name.
	~Enum_Constant()
	{
		delete[] cname;
	}

	// Makes a constant with the value and a copy of _cname (no name when it is 0).
	Enum_Constant(char const * const _cname, int const _value);
	// Makes a copy with its own copy of the name.
	Enum_Constant(Enum_Constant const & ec2);

	Enum_Constant & operator = (Enum_Constant const & ec2);

	BOOL operator == (Enum_Constant const & ec2) const;
	BOOL operator != (Enum_Constant const & ec2) const;
	// Whether the name of this constant sorts before the name of ec2; the answer is no when either has no name.
	BOOL operator < (Enum_Constant const & ec2) const;

private:

	friend class BMP_Enums_Chunk;

	// constructor from buffer
	Enum_Constant(char const * sdata);

	// How many bytes the constant takes in a level file: 8 for the value and the reserved number, then its name with its zero byte (1 byte when it has no name), brought to a multiple of 4.
	size_t size_chunk() const;

	// Writes the constant at data_start: the value, the reserved number, then the name (an empty one when it has none). It writes no chunk header.
	void fill_data_block(char * data_start);
};


// The list of constants (see Enum_Constant) that a chunk holds.
class Enum_Const_List
{
public:
	List<Enum_Constant> enums;

	// Has nothing of its own to free.
	virtual ~Enum_Const_List(){}
};


// The names of pictures with numbers, as a BMPENUMS chunk: two reserved numbers, the name of a type (ctype, which may be missing) and a list of constants (see Enum_Constant). The count is measured against the bytes left, a constant is read only while the smallest possible one still fits, and its name has to end inside the chunk, else the level is refused and the list stops there.
class BMP_Enums_Chunk : public Chunk, public Enum_Const_List
{
public:
	// constructor from buffer
	BMP_Enums_Chunk (Chunk_With_Children * const parent, char const * sdata, size_t const ssize);

	// Frees the name of the type.
	~BMP_Enums_Chunk ()
	{
		delete[] ctype;
	}

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	char * ctype;
	int reserved1;
	int reserved2;
	// List<Enum_Constant> enums;

private:

	friend class Enum_Chunk;

};


#endif // !_included_enumsch_hpp_
