// AvP port by Barry Duncan.
// Modified 2026-12-06 for the AvP port:
//   Palette_Outdated, FixedPalette_Outdated and IsFixedPalette are gone (chunk_palette.cpp)
// Modified 2026-11-03 for the AvP port:
//   removed the declarations of code only the level editor used: the game itself never runs it

#ifndef _bmpnames_hpp_
#define _bmpnames_hpp_

#include "chunk.hpp"

#define UseLocalAssert FALSE
#include "ourasert.h"
#define assert(x) GLOBALASSERT(x)

// The flags of one picture file in a list of pictures: whether a shape uses it, whether it has a transparent colour, which mip maps are needed, whether it is lit, which platforms leave it out, which files made from it exist, how it is dithered, and whether it is an IFF file (then its name is a full path, and its width and height are kept where the transparent colour would be).
enum BMPN_Flags
{
	ChunkBMPFlag_Null                 = 0x00000000, // all flags reset
	ChunkBMPFlag_NotInShape           = 0x00000001, // not a texture map, maybe a sprite or hud graphic
	ChunkBMPFlag_UsesTransparency     = 0x00000002, // transparency_colour defines invisible pixels
	ChunkBMPFlag_RequireGameMipMaps   = 0x00000004, // mip maps are required for the game
	ChunkBMPFlag_RequireToolsMipMaps  = 0x00000008, // mip maps are required for the interface engine
	ChunkBMPFlag_MipMapsExist         = 0x00000010, // internal mip maps are up to date
	ChunkBMPFlag_NotLit               = 0x00000020, // not light sourced (eg. hud, iflag_nolight), so do not put darker colours into palette
	ChunkBMPFlag_FixedPalette         = 0x00000040, // will be quantized once only to a fixed sub-palette of each main palette
	ChunkBMPFlag_Quantized            = 0x00000080, // .PG0 exists which corresponds to the palette
	// See below                        0x00000100
	ChunkBMPFlag_MipMapsQuantized     = 0x00000200, // .PG1-.PG6 exist which correspond to the palette and are mip maps
	ChunkBMPFlag_PP0Exists            = 0x00000400, // internal .PP0 exists
	ChunkBMPFlag_NotInPC              = 0x00000800, // for reduced memory, reduced features on some platforms
	ChunkBMPFlag_NotInSaturn          = 0x00001000, // for reduced memory, reduced features on some platforms
	ChunkBMPFlag_NotInPlaystation     = 0x00002000, // for reduced memory, reduced features on some platforms
	ChunkBMPFlag_BM0Exists            = 0x00004000, // 256 colour palettized texture for hw accelerators exists
	ChunkBMPFlag_BMnsExist            = 0x00008000, // mip mapped versions of 256 colour palettized texture exist
	ChunkBMP_Dither                   = 0x00070000, //
	ChunkBMP_DitherFloyd              = 0x00010000, //
	ChunkBMP_DitherFloydDamp1         = 0x00020000, //
	ChunkBMP_DitherFloydDamp2         = 0x00030000, // 3 bits to control the type of error diffusion (if any)
	ChunkBMP_DitherJarvis             = 0x00040000, //
	ChunkBMP_DitherJarvisDamp1        = 0x00050000, //
	ChunkBMP_DitherJarvisDamp2        = 0x00060000, //
	ChunkBMPFlag_RqQuantLUV           = 0x00080000, // Remap in LUV colour space
	ChunkBMPFlag_HistogramExists      = 0x00100000, // used by cencon in palette generation - help by outputting .HST files
	ChunkBMPFlag_HistogramV2Exists    = 0x00200000, // used by cencon in palette generation - help by outputting .HS2 files (non-lit histograms for lit bitmaps with conceptual tlt palette)
	ChunkBMPFlag_CopiedGenMipMaps     = 0x00400000, // mip map HW generic textures have been copied to final dest
	ChunkBMPFlag_CopiedGenBaseTex     = 0x00800000, // base (non-mip) HW generic textures have been copied to final dest

	ChunkBMPFlag_IFF                  = 0x01000000, // a very important flag indeed:
		// when this flag is set, the file is an IFF file and the filename stores a
		// full relative path from the 'textures-root' directory for the project
		// all other flags are complete bollocks when this flag is set
		// (except for the NotIn.... flags)
		// all this data will be in the file itself (transparency data anyway,,,)
		// the file can be updated without the use of cencon, so for this reason
		// I'll store the widths and heights where the transparent colour used
		// to be. I'll also provide member-access functions to access this data
		// which will check the flag is correct

// This flag will be set on newer RIF files, because older ones will have priorities of 0 which is not ideal!
// When a chunk with these flag not set is detected, default values are filled in and the old values are not used.
	ChunkBMPFlag_PriorityAndTransparencyAreValid = 0x00000100

};

//I have removed transparency from the default flags at the request of the artists

// default flags for new bitmaps
#define DEFAULT_BMPN_FLAGS ((BMPN_Flags) ( \
        ChunkBMPFlag_PriorityAndTransparencyAreValid | \
        ChunkBMPFlag_RequireToolsMipMaps | /* test */ \
        ChunkBMPFlag_RequireGameMipMaps ))

// user flags that should correspond for corresponding bitmaps
#define COPY_BMPN_FLAGS ((BMPN_Flags) ( \
        ChunkBMPFlag_NotInShape | \
        ChunkBMPFlag_UsesTransparency | \
        ChunkBMPFlag_RequireToolsMipMaps | \
        ChunkBMPFlag_RequireGameMipMaps | \
        ChunkBMPFlag_MipMapsExist | \
        ChunkBMPFlag_BMnsExist | \
        ChunkBMPFlag_BM0Exists | \
        ChunkBMPFlag_PP0Exists | \
        ChunkBMPFlag_NotLit | \
        ChunkBMPFlag_FixedPalette | \
        ChunkBMPFlag_NotInPC | \
        ChunkBMPFlag_NotInSaturn | \
        ChunkBMPFlag_NotInPlaystation | \
        ChunkBMP_Dither | \
        ChunkBMPFlag_RqQuantLUV | \
        ChunkBMPFlag_IFF))

// flags that when changed require requantizing
#define CHECKMODIFY_BMPN_FLAGS ((BMPN_Flags) ( \
        ChunkBMPFlag_UsesTransparency | \
        ChunkBMPFlag_FixedPalette /* not sure */ | \
        ChunkBMP_Dither | \
        ChunkBMPFlag_RqQuantLUV ))

// flags to reset if a bitmap needs requantizing
#define QUANTIZED_BMPN_FLAGS ((BMPN_Flags) ( \
        ChunkBMPFlag_Quantized | \
        ChunkBMPFlag_MipMapsQuantized ))

#define COMPLETED_BMPN_FLAGS ((BMPN_Flags) ( \
		ChunkBMPFlag_CopiedGenBaseTex | \
		ChunkBMPFlag_CopiedGenMipMaps | \
		QUANTIZED_BMPN_FLAGS ))

#define DEFAULT_BMPN_PRIORITY 6




// The name of one picture file in a list that a chunk keeps (BMPNAMES, BMPLSTST or SHBMPNAM chunks): its file name, flags, place in the list (index), version number, enum number, priorities and a transparent colour, or, for an IFF file, a width and a height, packed in one number.
class BMP_Name
{
public:

	BMP_Name(const char * fname, int const gbnc_version);   // a new one with a file name, for a list of that version
	// Frees the file name.
	~BMP_Name();

	// Makes a copy with its own copy of the file name.
	BMP_Name(const BMP_Name &);
	const BMP_Name & operator=(const BMP_Name &);

	char * filename;

	BMPN_Flags flags;
	int index;
	int version_num;
	int enum_id;
	#define BMPNAME_PARENT_VER_SHIFT 8
	// version num contains bmp version num (incremental on update)
	// and Global_BMP_Name_Chunk version (at the time of creation) num shifted up
	// This is so that if a bitmap is removed and then added, its
	// version num will still be greater than that of the removed version
	#define BMPNAME_VERSION_NUM_MASK 0x000fffff
	#define BMPNAME_ENUMID_SHIFT 20
	// the top 12 bits of the previously spare data item (data1)
	// contain an enumeration constant (max 4095)
	// and the bottom 20 bits are available for version numbers
	// a bit cramped and not ideal, but we are running out of storage space
	// there are still two bytes free(0) in the priority data

	#define MAX_PC_PRIORITY 0xff
	#define MAX_PSX_PRIORITY 0xff
	// The priority a picture has for the palette of the PC: the low 8 bits of its priorities.
	inline int get_pc_priority(void) const { return priority & 0xff; }
	// The priority a picture has for the palette of the PlayStation: the next 8 bits of its priorities.
	inline int get_psx_priority(void) const { return priority >> 8 & 0xff; }
	// Sets the PC priority (the low 8 bits of p) and keeps the other bits.
	inline void set_pc_priority(int const p) { priority &= ~0xff; priority |= p & 0xff; }
	// Sets the PlayStation priority (the low 8 bits of p) and keeps the other bits.
	inline void set_psx_priority(int const p) { priority &= ~0xff00; priority |= (p & 0xff) << 8; }

	friend BOOL operator==(const BMP_Name &o1, const BMP_Name &o2);
	friend BOOL operator!=(const BMP_Name &o1, const BMP_Name &o2);

	// Makes an entry with no file name, the default flags, an index and a version number of 0, the default priority and no transparent colour.
	BMP_Name()
	: filename(0), flags((BMPN_Flags)DEFAULT_BMPN_FLAGS), index(0), version_num (0), priority (DEFAULT_BMPN_PRIORITY), transparency_colour_union(0) {}

	// Makes a picture from an older level file fit: if its flags do not say that its priority and transparent colour are valid, the priority becomes the default and the default flags are added; otherwise nothing changes.
	void Validate(void);

	// The red part of the transparent colour, 0 to 255. Only for a picture that is not an IFF file.
	unsigned GetTranspRedVal() const;
	// The green part of the transparent colour, 0 to 255. Only for a picture that is not an IFF file.
	unsigned GetTranspGreenVal() const;
	// The blue part of the transparent colour, 0 to 255. Only for a picture that is not an IFF file.
	unsigned GetTranspBlueVal() const;
	// The width of the picture, kept where the transparent colour would be. Only for an IFF file.
	unsigned GetWidth() const;
	// The height of the picture, kept where the transparent colour would be. Only for an IFF file.
	unsigned GetHeight() const;

	// Sets the red part of the transparent colour; v is meant to be 0 to 255. Only for a picture that is not an IFF file.
	void SetTranspRedVal(unsigned);
	// Sets the green part of the transparent colour; v is meant to be 0 to 255. Only for a picture that is not an IFF file.
	void SetTranspGreenVal(unsigned);
	// Sets the blue part of the transparent colour; v is meant to be 0 to 255. Only for a picture that is not an IFF file.
	void SetTranspBlueVal(unsigned);
	// Sets the width, kept where the transparent colour would be; v is meant to be 0 to 65535. Only for an IFF file.
	void SetWidth(unsigned);
	// Sets the height, kept where the transparent colour would be; v is meant to be 0 to 65535. Only for an IFF file.
	void SetHeight(unsigned);

	// copy all data
	void CopyUnionDataFrom(BMP_Name const & rBmp);
	// Whether the two pictures have different transparent colours. Neither is meant to be an IFF file.
	bool DifferentTransparencyColour(BMP_Name const & rBmp) const;

	// The largest value of a part of the transparent colour (255) and of a width or a height (65535).
	enum
	{
		MAXVAL_RGB = 0xff,
		MAXVAL_WH = 0xffff
	};

private:

	int priority; // contains pc palettized mode palette generating priority as well as 16/256 colour priority for attahced palettes

	// Where each part sits in the packed number: red from bit 22, green from bit 12, blue from bit 2, the width from bit 0 and the height from bit 16.
	enum
	{
		SHIFT_R = 22,
		SHIFT_G = 12,
		SHIFT_B = 2,

		SHIFT_W = 0,
		SHIFT_H = 16
	};

	unsigned transparency_colour_union; // == r<<22 + g<<12 + b << 2 ; r,g,b <- [0..255], but don't assume this'll always be the case
		// or H<<16 + W

	// Makes an entry for a file name (a copy is kept) with the default flags and priority, an index and a version number of 0, and no transparent colour. Only the chunk readers and BMP_Flags, which put in the rest, make entries this way.
	BMP_Name(const char * fname);
	// initial part of constructor from buffer.
	// GBNC and BLSC loaders find the rest of the data
	// and put it into the BMP_Name object constructed with this constructor

	friend class Chunk_With_BMPs;
	friend class BMP_Flags;
};

// functions to access the union transparency_colour_union which isn't a real C/C++ union
// they will check that you're performing valid accesses (ie. using the right part of the union)
// if you're a friend class, please ensure you use these access functions or know what you're doing
inline unsigned BMP_Name::GetTranspRedVal() const
{
	assert(!(flags & ChunkBMPFlag_IFF)); // not available for IFF files - it's in the file
	return transparency_colour_union >> SHIFT_R & MAXVAL_RGB;
}

// BMP_Name::GetTranspGreenVal: The green part of the transparent colour, 0 to 255. Only for a picture that is not an IFF file.
inline unsigned BMP_Name::GetTranspGreenVal() const
{
	assert(!(flags & ChunkBMPFlag_IFF)); // not available for IFF files - it's in the file
	return transparency_colour_union >> SHIFT_G & MAXVAL_RGB;
}

// BMP_Name::GetTranspBlueVal: The blue part of the transparent colour, 0 to 255. Only for a picture that is not an IFF file.
inline unsigned BMP_Name::GetTranspBlueVal() const
{
	assert(!(flags & ChunkBMPFlag_IFF)); // not available for IFF files - it's in the file
	return transparency_colour_union >> SHIFT_B & MAXVAL_RGB;
}

// BMP_Name::GetWidth: The width of the picture, kept where the transparent colour would be. Only for an IFF file.
inline unsigned BMP_Name::GetWidth() const
{
	assert(flags & ChunkBMPFlag_IFF); // only available for IFF files - required since they can be modified externally
	return transparency_colour_union >> SHIFT_W & MAXVAL_WH;
}

// BMP_Name::GetHeight: The height of the picture, kept where the transparent colour would be. Only for an IFF file.
inline unsigned BMP_Name::GetHeight() const
{
	assert(flags & ChunkBMPFlag_IFF); // only available for IFF files - required since they can be modified externally
	return transparency_colour_union >> SHIFT_H & MAXVAL_WH;
}

// BMP_Name::SetTranspRedVal: Sets the red part of the transparent colour; v is meant to be 0 to 255. Only for a picture that is not an IFF file.
inline void BMP_Name::SetTranspRedVal(unsigned v)
{
	assert(!(flags & ChunkBMPFlag_IFF)); // not available for IFF files - it's in the file
	assert(v<=MAXVAL_RGB); // sensible value

	transparency_colour_union &= ~(MAXVAL_RGB << SHIFT_R);
	transparency_colour_union |= v << SHIFT_R;
}

// BMP_Name::SetTranspGreenVal: Sets the green part of the transparent colour; v is meant to be 0 to 255. Only for a picture that is not an IFF file.
inline void BMP_Name::SetTranspGreenVal(unsigned v)
{
	assert(!(flags & ChunkBMPFlag_IFF)); // not available for IFF files - it's in the file
	assert(v<=MAXVAL_RGB); // sensible value

	transparency_colour_union &= ~(MAXVAL_RGB << SHIFT_G);
	transparency_colour_union |= v << SHIFT_G;
}

// BMP_Name::SetTranspBlueVal: Sets the blue part of the transparent colour; v is meant to be 0 to 255. Only for a picture that is not an IFF file.
inline void BMP_Name::SetTranspBlueVal(unsigned v)
{
	assert(!(flags & ChunkBMPFlag_IFF)); // not available for IFF files - it's in the file
	assert(v<=MAXVAL_RGB); // sensible value

	transparency_colour_union &= ~(MAXVAL_RGB << SHIFT_B);
	transparency_colour_union |= v << SHIFT_B;
}

// BMP_Name::SetWidth: Sets the width, kept where the transparent colour would be; v is meant to be 0 to 65535. Only for an IFF file.
inline void BMP_Name::SetWidth(unsigned v)
{
	assert(flags & ChunkBMPFlag_IFF); // only available for IFF files - required since they can be modified externally
	assert(v<=MAXVAL_WH); // sensible value

	transparency_colour_union &= ~(MAXVAL_WH << SHIFT_W);
	transparency_colour_union |= v << SHIFT_W;
}

// BMP_Name::SetHeight: Sets the height, kept where the transparent colour would be; v is meant to be 0 to 65535. Only for an IFF file.
inline void BMP_Name::SetHeight(unsigned v)
{
	assert(flags & ChunkBMPFlag_IFF); // only available for IFF files - required since they can be modified externally
	assert(v<=MAXVAL_WH); // sensible value

	transparency_colour_union &= ~(MAXVAL_WH << SHIFT_H);
	transparency_colour_union |= v << SHIFT_H;
}

// BMP_Name::CopyUnionDataFrom: Copies the transparent colour (or, for an IFF file, the width and the height) of rBmp. Both pictures are meant to be of the same kind.
inline void BMP_Name::CopyUnionDataFrom(BMP_Name const & rBmp)
{
	assert((flags & ChunkBMPFlag_IFF)==(rBmp.flags & ChunkBMPFlag_IFF));

	transparency_colour_union = rBmp.transparency_colour_union;
}

// BMP_Name::DifferentTransparencyColour: Whether the two pictures have different transparent colours. Neither is meant to be an IFF file.
inline bool BMP_Name::DifferentTransparencyColour(BMP_Name const & rBmp) const
{
	assert(!(flags & ChunkBMPFlag_IFF) && !(rBmp.flags & ChunkBMPFlag_IFF));

	return transparency_colour_union != rBmp.transparency_colour_union;
}


///////////////////////////////////////////////

class BMP_Names_ExtraData;
class Bitmap_MD5_Chunk;

// What the chunks that keep a list of picture names have in common: the list (bmps), the biggest index in it (max_index) and the version number, which is kept in a BMNAMVER chunk next to the chunk. A list in a level file starts with one number: its count of pictures in the low 16 bits and a version in the high 16 bits.
class Chunk_With_BMPs : public Chunk
{
public:

	int max_index;

	List<BMP_Name> bmps;

	// Gives the version number kept in the BMNAMVER chunk next to this one, or 0 if there is none or this chunk has no parent. If there are several such chunks, the one with the highest number is kept and the others are deleted.
	virtual int get_version_num(void);
	// Sets the version number in the BMNAMVER chunk next to this one, making that chunk if there is none; only a real version chunk counts, and if there are several the one with the highest number is kept and the others are deleted.
	virtual void set_version_num(int);
	// Adds 1 to the version number in the BMNAMVER chunk next to this one, making that chunk if there is none; if there are several the one with the highest number is kept and the others are deleted.
	virtual void inc_version_num(void);
	// Gives the extra data (the flags and 12 reserved numbers) in the BMNAMEXT chunk next to this one, making that chunk if there is none; 0 if this chunk has no parent.
	virtual BMP_Names_ExtraData * GetExtendedData(void);

	// Gives the MD5 sum (16 bytes) kept for the picture in rcbmp, if its BMPMD5ID chunk exists and has the version number of the picture; otherwise 0.
	virtual int const * GetMD5Val(BMP_Name const & rcbmp);
	// Deletes the BMPMD5ID chunk kept for the picture called bname, if there is one.
	virtual void RemoveMD5Val(char const * bname);

protected:
	virtual Bitmap_MD5_Chunk * GetMD5Chunk(char const * bname) = 0;   // the MD5 chunk kept for the picture of this name, or none

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	// Makes an empty list for a chunk called ident.
	Chunk_With_BMPs (Chunk_With_Children * parent, const char * const ident) : Chunk(parent,ident), max_index(0) {}
	// Reads the list from the chunk's bytes: the count of pictures and the version number from the first number, then each picture's flags, index, version and enum number, priorities, transparent colour and name. A picture is read only while the smallest possible one still fits, an index outside 0 to 32767 refuses the level (and is set to 0), and a name with no end inside the chunk refuses the level and stops the list.
	Chunk_With_BMPs (Chunk_With_Children * parent, const char * const ident, const char * sdata, size_t ssize);
};


// The list of pictures a whole level uses, as a BMPNAMES chunk holds it (see Chunk_With_BMPs). The MD5 sums that belong to it are the BMPMD5ID chunks that name neither a level file nor a shape.
class Global_BMP_Name_Chunk : public Chunk_With_BMPs
{
public:

	// A new one, made by the program.
	Global_BMP_Name_Chunk (Chunk_With_Children * parent)
	: Chunk_With_BMPs (parent, "BMPNAMES")
	{}
	// constructor from buffer
	Global_BMP_Name_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize)
	: Chunk_With_BMPs (parent, "BMPNAMES", sdata, ssize) {}
private:
	virtual Bitmap_MD5_Chunk * GetMD5Chunk(char const * bname);   // the MD5 chunk kept for the picture of this name, or none

	friend class Environment_Data_Chunk;
};


// A stored list of pictures, as a BMPLSTST chunk holds it (see Chunk_With_BMPs). The MD5 sums that belong to it are the BMPMD5ID chunks that name the level file of the RIFFNAME chunk next to it, and no shape.
class Bitmap_List_Store_Chunk : public Chunk_With_BMPs
{
public:

	// A new one, made by the program.
	Bitmap_List_Store_Chunk (Chunk_With_Children * parent)
	: Chunk_With_BMPs (parent, "BMPLSTST")
	{}

	// constructor from buffer
	// not private, so that it is easy to get to
	Bitmap_List_Store_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize)
	: Chunk_With_BMPs (parent, "BMPLSTST", sdata, ssize) {}

private:
	virtual Bitmap_MD5_Chunk * GetMD5Chunk(char const * bname);   // the MD5 chunk kept for the picture of this name, or none

	friend class Shape_External_File_Chunk;
};



// The version number of a list of pictures, as a BMNAMVER chunk holds it: one number.
class BMP_Names_Version_Chunk : public Chunk
{
public:

	// A new one, made by the program.
	BMP_Names_Version_Chunk (Chunk_With_Children * parent)
	: Chunk (parent, "BMNAMVER"), version_num (0)
	{}
	// constructor from buffer
	BMP_Names_Version_Chunk (Chunk_With_Children * parent, const char * sdata, size_t /*ssize*/)
	: Chunk (parent, "BMNAMVER"), version_num(*(int *)sdata)
	{}

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

private:

	int version_num;

	friend class Environment_Data_Chunk;
	friend class Chunk_With_BMPs;
	friend class Shape_External_File_Chunk;
	friend class Sprite_Header_Chunk;


};

// The flags of a list of pictures: whether it uses a fixed palette, whether it is for a sprite, and whether a histogram exists (two kinds). GBF_MASK keeps only the low byte of the number a level file holds.
enum GlobalBMPFlags
{
	GBF_FIXEDPALETTE      = 0x00000001,
	GBF_SPRITE            = 0x00000002,
	GBF_HISTOGRAMEXISTS   = 0x00000004,
	GBF_HISTOGRAMV2EXISTS = 0x00000008,

	GBF_NONE = 0,

	// IMPORTANT
	// since enums are not guaranteed to assume any particular
	// storage class, code compiled on different compilers or
	// with different settings may result in enums to be written
	// to the data block as a char and read back in as an int,
	// with the three most significant bytes containing junk.
	// THIS MASK MUST BE KEPT UP TO DATE AS THE ENUM IS EXTENDED;
	// ALSO ENSURE THAT NEW FILES LOADED INTO OLD SOFTWARE WILL
	// NOT HAVE THEIR ENUM VALUE OVER-MASKED; THE MASK IS ONLY
	// HERE TO ATTEMPT TO REMOVE PROBLEMS FROM FILES MADE
	// PRIOR TO ITS INTRODUCTION
	GBF_MASK = 0x000000ff
};

// The extra data of a list of pictures: its flags and 12 reserved numbers.
class BMP_Names_ExtraData
{
public:
	GlobalBMPFlags flags;
protected:
	int reserved[12];
};


// The extra data of a list of pictures, as a BMNAMEXT chunk holds it: the flags (only the low byte of the number in the file is kept), then 12 reserved numbers.
class BMP_Names_ExtraData_Chunk : public Chunk, public BMP_Names_ExtraData
{
public:

	// A new one, made by the program.
	BMP_Names_ExtraData_Chunk (Chunk_With_Children * parent)
	: Chunk (parent, "BMNAMEXT")
	{
		for (int i=0; i<12; ++i) reserved[i] = 0;
		flags = GBF_NONE;
	}

	// constructor from buffer
	BMP_Names_ExtraData_Chunk (Chunk_With_Children * parent, const char * sdata, size_t /*ssize*/)
	: Chunk (parent, "BMNAMEXT")
	{
		flags = (GlobalBMPFlags)(*(int *)sdata & GBF_MASK);
		sdata += 4;
		for (int i=0; i<12; ++i, sdata+=4) reserved[i] = *(int *)sdata;
	}

private:

	virtual size_t size_chunk ();   // how many bytes it takes written, its heading included

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	friend class Environment_Data_Chunk;
	friend class Shape_External_File_Chunk;
	friend class Sprite_Header_Chunk;


};


// The list of pictures of a shape that comes from another level file, as an SHBMPNAM chunk holds it (see Chunk_With_BMPs), then the name of the level file (rifname) and of the shape (shapename), the flags, a version number and 12 reserved numbers.
class External_Shape_BMPs_Store_Chunk : public Chunk_With_BMPs, protected BMP_Names_ExtraData
{
public:
	char * rifname; // to match one in RIF_Child_Chunk
	char * shapename; // matches rif name of original shape

	// Makes an empty list for the shape called shapen of the level file called rifn; a copy of each name is kept.
	External_Shape_BMPs_Store_Chunk (Chunk_With_Children * parent, char const * rifn, char const * shapen);
	// Reads the list as Chunk_With_BMPs does, then the two names, the flags (the low byte only), the version number and the 12 reserved numbers. Each name is copied only as far as the end of the chunk, and a number is read only if it is inside the chunk (ReadFromChunk gives 0 otherwise).
	External_Shape_BMPs_Store_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);
	// Frees the two names.
	~External_Shape_BMPs_Store_Chunk();

	// Gives the version number this chunk keeps itself, not one from a BMNAMVER chunk.
	virtual int get_version_num(void) { return version_num; }
	// Sets the version number this chunk keeps itself.
	virtual void set_version_num(int v) { version_num = v; }
	// Adds 1 to the version number this chunk keeps itself.
	virtual void inc_version_num(void) { ++version_num; }
	// Gives this chunk itself, which holds the flags and the reserved numbers.
	virtual BMP_Names_ExtraData * GetExtendedData(void) { return this; }

private:
	virtual Bitmap_MD5_Chunk * GetMD5Chunk(char const * bname);   // the MD5 chunk kept for the picture of this name, or none

	int version_num;

	// Works out how many bytes the chunk takes in a level file and keeps that in chunk_size: the list with its header, the two names with their zero bytes (padded to a multiple of 4), and 56 bytes for the flags, the version number and the 12 reserved numbers.
	virtual size_t size_chunk()
	{
		return chunk_size = Chunk_With_BMPs::size_chunk() + ((rifname ? strlen(rifname) : 0) + (shapename ? strlen(shapename) : 0)+2 +3&~3) + 56;
	}

	// Writes the list as Chunk_With_BMPs does, then the two names, the flags, the version number and the 12 reserved numbers.
	virtual void fill_data_block(char * data_start);



	friend class Environment_Game_Mode_Chunk;
};


// for dealing with matching images

// The flags of one image in a pair of matching images: whether it is in a sprite, comes from another level file, has pgm files for a fixed palette, or is for a shape included from another file. IDSCF_MASK keeps only the low byte of the number a level file holds.
enum IDscFlags
{
	IDSCF_SPRITE       = 0x00000001, // image is in a sprite
	IDSCF_INCLUDED     = 0x00000002, // image is from another rif file
	IDSCF_FIXEDPALETTE = 0x00000004, // image has pgms for fixed palette
	IDSCF_SUBSHAPE     = 0x00000008, // image for shape included from another file

	IDSCF_0 = 0,

	// IMPORTANT
	// since enums are not guaranteed to assume any particular
	// storage class, code compiled on different compilers or
	// with different settings may result in enums to be written
	// to the data block as a char and read back in as an int,
	// with the three most significant bytes containing junk.
	// THIS MASK MUST BE KEPT UP TO DATE AS THE ENUM IS EXTENDED;
	// ALSO ENSURE THAT NEW FILES LOADED INTO OLD SOFTWARE WILL
	// NOT HAVE THEIR ENUM VALUE OVER-MASKED; THE MASK IS ONLY
	// HERE TO ATTEMPT TO REMOVE PROBLEMS FROM FILES MADE
	// PRIOR TO ITS INTRODUCTION
	IDSCF_MASK = 0x000000ff
};

// One image of a pair of matching images: its flags, its file name, the name of its level file (only when it comes from another one), the name of its level file with the fixed palette (only when it has one), and three spare numbers.
class ImageDescriptor
{
public:
	// constructos;
	ImageDescriptor();
	// Makes a copy with its own copies of the three names.
	ImageDescriptor(ImageDescriptor const &);
	// Makes an image from its flags and names; a name that is given is copied, and one that is 0 stays empty.
	ImageDescriptor(IDscFlags, char const * fname, char const * rname = 0, char const * xname = 0);
	// Frees the three names.
	~ImageDescriptor();
	ImageDescriptor & operator = (ImageDescriptor const &);

	// operators
	BOOL operator == (ImageDescriptor const &) const;
	// Whether two images differ in any of their flags or names.
	inline BOOL operator != (ImageDescriptor const & id2) const
		{ return ! operator == (id2); }

	// members
	IDscFlags flags;

	char * filename; // name.bmp
	char * rifname; // only if IDSCF_INCLUDED is set
	char * fixrifname; // only if IDSCF_FIXEDPALETTE is set

private:
	// I/O
	ImageDescriptor(char const * datablock);
	// How many bytes the image takes in a level file: 16 for the flags and the spare numbers, the letters of the three names and their zero bytes, brought to a multiple of 4.
	size_t Size() const;
	// Writes the image at datablock: the flags, the three spare numbers, then the three names each with its zero byte (a name that is 0 is written as an empty one).
	void WriteData(char * datablock) const;

	friend class MatchingImages;

	int spares[3];
};

// A pair of images in a MATCHIMG chunk: the image to load, and the image it is loaded instead of, with three spare numbers.
class MatchingImages
{
public:
	// constructos;
	MatchingImages() {}
	// Makes a pair from the image to load and the image it replaces; the spare numbers are 0.
	MatchingImages(ImageDescriptor const & _load, ImageDescriptor const & _insteadof);

	// operators
	inline BOOL operator == (MatchingImages const & m2)
		{ return load == m2.load && insteadof == m2.insteadof; }
	// Whether two pairs differ in the image to load or in the image it replaces.
	inline BOOL operator != (MatchingImages const & m2)
		{ return load != m2.load || insteadof != m2.insteadof; }

	// members
	ImageDescriptor load;
	ImageDescriptor insteadof;

private:

	// I/O
	MatchingImages(char const * datablock);
	// How many bytes the pair takes in a level file: 12 for the spare numbers, then its two images.
	size_t Size() const;
	// Writes the pair at datablock: the three spare numbers, the image to load, then the image it replaces.
	void WriteData(char * datablock) const;

	friend class Matching_Images_Chunk;

	int spares[3];

};

// The flags of a MATCHIMG chunk: whether its images use a fixed palette. MICF_MASK keeps only the low byte of the number a level file holds.
enum MICFlags
{
	MICF_0 = 0,

	MICF_FIXEDPALETTE = 0x00000001,

	// IMPORTANT
	// since enums are not guaranteed to assume any particular
	// storage class, code compiled on different compilers or
	// with different settings may result in enums to be written
	// to the data block as a char and read back in as an int,
	// with the three most significant bytes containing junk.
	// THIS MASK MUST BE KEPT UP TO DATE AS THE ENUM IS EXTENDED;
	// ALSO ENSURE THAT NEW FILES LOADED INTO OLD SOFTWARE WILL
	// NOT HAVE THEIR ENUM VALUE OVER-MASKED; THE MASK IS ONLY
	// HERE TO ATTEMPT TO REMOVE PROBLEMS FROM FILES MADE
	// PRIOR TO ITS INTRODUCTION
	MICF_MASK = 0x000000ff
};

// A list of pairs of images (an image to load in place of another) as a MATCHIMG chunk holds it: two spare numbers, the flags, a count, then the pairs. The count is measured against the bytes left, and a pair is read only when its six names end inside the chunk.
class Matching_Images_Chunk : public Chunk
{
public:
	// constructors
	Matching_Images_Chunk(Chunk_With_Children * parent)	: Chunk(parent,"MATCHIMG"), flags(MICF_0)
		{ spares[0]=0; spares[1]=0; } // empty list
	// I/O
	Matching_Images_Chunk(Chunk_With_Children * parent, char const * datablock, size_t);
	// members
	List<MatchingImages> mlist;

	MICFlags flags;

	// methods
	ImageDescriptor const & GetLoadImage(ImageDescriptor const &);

private:
	int spares[2];


	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char * data_start);

	friend class Environment_Data_Chunk;
	friend class Environment_Game_Mode_Chunk;
};

// The flags of a BMPMD5ID chunk: whether the picture is a sprite's. BMD5F_MASK keeps only the low byte of the number a level file holds.
enum BMPMD5_Flags
{
	BMD5F_0 = 0,

	BMD5F_SPRITE = 0x00000001,

	// IMPORTANT
	// since enums are not guaranteed to assume any particular
	// storage class, code compiled on different compilers or
	// with different settings may result in enums to be written
	// to the data block as a char and read back in as an int,
	// with the three most significant bytes containing junk.
	// THIS MASK MUST BE KEPT UP TO DATE AS THE ENUM IS EXTENDED;
	// ALSO ENSURE THAT NEW FILES LOADED INTO OLD SOFTWARE WILL
	// NOT HAVE THEIR ENUM VALUE OVER-MASKED; THE MASK IS ONLY
	// HERE TO ATTEMPT TO REMOVE PROBLEMS FROM FILES MADE
	// PRIOR TO ITS INTRODUCTION
	BMD5F_MASK = 0x000000ff
};

// The MD5 sum (16 bytes) of one picture file, as a BMPMD5ID chunk holds it, with the flags, the version number of the picture it was made from, and the names of the picture, of its level file and of its shape.
class Bitmap_MD5_Chunk : public Chunk
{
public :
	Bitmap_MD5_Chunk(Chunk_With_Children * parent, char const * datablock, size_t);   // reads it from its bytes in the file
private:
	~Bitmap_MD5_Chunk();   // lets what it holds go
	int md5_val[4];
	char * bmpname;
	char * rifname;
	char * shapename;
	BMPMD5_Flags flags;
	int version_num;

	int spare;

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char * data_start);

	// your parents are your friends
	friend class Environment_Data_Chunk;
	friend class Environment_Game_Mode_Chunk;
	friend class Shape_External_File_Chunk;
	friend class Sprite_Header_Chunk;
	// some of your siblings are friends as well
	friend class Chunk_With_BMPs;
	friend class Global_BMP_Name_Chunk;
	friend class Bitmap_List_Store_Chunk;
	friend class External_Shape_BMPs_Store_Chunk;
	friend class RIF_Child_Chunk;
};

#endif
