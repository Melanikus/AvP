// AvP port by Barry Duncan.
// Modified 2026-12-20 for the AvP port:
//   a lookup-table block's numbers are copied out of its bytes (bytes_read.h), not read in place
// Modified 2026-12-06 for the AvP port:
//   RIF_Child_Chunk's GetMD5Val, RemoveMD5Val and GetMD5Chunk are gone (chunk_palette.cpp)
// Modified 2026-11-03 for the AvP port:
//   text is copied using its exact measured length, level file names are kept in a list that grows as
//   needed, and the declarations of code only the level editor used were removed
//   a palette's count of colours is measured against its chunk before it's made
//   a name is only read as far as the end of its chunk

#ifndef _included_chunkpal_hpp_
#define _included_chunkpal_hpp_

#include <string>
#include "bytes_read.h"
#include <vector>
#include "chunk.hpp"
#include "bitmap_names.hpp"

class Environment_Data_Chunk;
// How many bytes one colour takes in a palette: three, one each for red, green and blue.
static size_t const BytesEachColour = 3;

// ssize has been measured against its chunk by now, so it can't be negative, and multiplying it can't wrap round.
static const unsigned char * grab_pixel_data(int ssize, unsigned char const * sdata)
{
	if (!ssize) return 0;
	ssize *= 3;

	unsigned char * pixels = new unsigned char[ssize];

	unsigned char * ddata = pixels;

	for (int cnt = ssize; cnt; --cnt, ++ddata, ++sdata) *ddata = *sdata;

	return pixels;
}



// A palette of colours for one environment, as an ENVPALET chunk holds it: a count of colours, flags, then three bytes for each colour. The count is measured against the bytes the chunk has left before the colours are copied out (CountIfItFits, chunk.hpp), so a count that does not fit gives an empty palette and refuses the level.
class Environment_Palette_Chunk : public Chunk
{

public:

	// constructor from buffer
	Environment_Palette_Chunk (Chunk_With_Children * const parent, const char * sdata, size_t const ssize)
		: Chunk (parent, "ENVPALET")
		, width (CountIfItFits(*(int *)sdata, BytesEachColour, BytesLeftAfter(ssize, 8)))
		, height (1)
		, flags (*(int *)(sdata+4))
		, pixel_data (grab_pixel_data(width,(unsigned char *)(sdata+8)))
		{}
	// Frees the colours.
	~Environment_Palette_Chunk ();
															
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);
	
	const int width;
	const int height;
	int flags; // was width, but width was always 1
	// do not use as a flag     0x00000001
	#define EnvPalFlag_UpToDate       0x00000002 // make flag
	#define EnvPalFlag_Lit            0x00000004 // uses darken flag when generating palette
	#define EnvPalFlag_V2             0x00000008 // flagged to distinguish between big tlt palette & normal palette
	#define DEFAULT_ENV_PAL_FLAGS EnvPalFlag_Lit

	const unsigned char * const pixel_data;
	
private:

	friend class Environment_Data_Chunk;
	friend class Environment_Game_Mode_Chunk;
	

};



class Preset_Palette_Chunk;

// One named palette inside a PRSETPAL or SETPALST chunk: a count of colours, flags, two reserved numbers, where it starts in the whole palette, its colours (three bytes each) and its name. It is only made by those two chunks, which are its friends.
class Preset_Palette
{
public:

	// An empty palette: no colours and no name.
	Preset_Palette ()
		: size(0)
		, flags(0)
		, reserved1(0)
		, reserved2(0)
		, startpos(0)
		, name(0)
		, pixel_data(0)
		{}
	
	// copy constructor
	Preset_Palette (Preset_Palette const & c);

	// Frees the colours and the name.
	~Preset_Palette ();

	Preset_Palette & operator = (Preset_Palette const & c);

	const int size;
	int flags;
	#define PrePalFlag_Reserved 0x00000001 // preset palette defines contant entries in palette for graphics which are not reloaded
	#define PrePalFlag_UpToDate 0x00000002
	#define PrePalFlag_V2       0x00000004 // calculated fixed palette using wide palette, tlt and lit textures

	const int reserved1;
	const int reserved2;
	int startpos;

	char * name;

	const unsigned char * const pixel_data;

	// for the list template
	inline BOOL operator == (Preset_Palette const & c) const { return !_stricmp(name,c.name); }
	// Whether two palettes have different names (the case of the letters is ignored).
	inline BOOL operator != (Preset_Palette const & c) const { return _stricmp(name,c.name); }
	// Whether this palette starts earlier in the whole palette than the other.
	inline BOOL operator < (Preset_Palette const & c) const { return startpos < c.startpos; }

private:

	friend class Preset_Palette_Chunk;
	friend class Preset_Palette_Store_Chunk;
	
	// How many bytes this palette takes in a level file: 20 for its five numbers, its colours, and its name with a zero byte, padded to a multiple of 4. A palette with no name counts as 8 bytes of name.
	size_t size_chunk () const;

	// Writes this palette at data_start: its five numbers, its colours, then its name, or "unnamed" if it has none. It writes no chunk header; the chunk holding it does that.
	void fill_data_block (char * data_start);

	// constructor from buffer. bytes_left is how much of the chunk there is from sdata on.
	Preset_Palette (char const * sdata, size_t bytes_left)
		: size (CountIfItFits(*(int *)sdata, BytesEachColour, BytesLeftAfter(bytes_left, 20)))
		, flags (*(int *)(sdata+4))
		, reserved1 (*(int *)(sdata+8))
		, reserved2 (*(int *)(sdata+12))
		, startpos (*(int *)(sdata+16))
		, pixel_data (grab_pixel_data(size,(unsigned char *)(sdata+20)))
		{
			char const * const start = sdata;
			sdata += 20+size*3;
			name = CopyNameFromChunk(start, bytes_left, sdata);
		}
};


// A list of named palettes with a version number and flags, as a PRSETPAL chunk holds them. The count of palettes is measured against the chunk before any palette is read, and each palette is read only while it still fits in the chunk.
class Preset_Palette_Chunk : public Chunk
{
public:

	// constructor from buffer
	Preset_Palette_Chunk (Chunk_With_Children * const parent, char const * sdata, size_t const ssize);
	// Has nothing of its own to free.
	~Preset_Palette_Chunk () {};

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	int flags;
	int version_num;

	const int reserved1;
	const int reserved2;
	const int reserved3;

	List<Preset_Palette> pplist;


private:

	friend class Environment_Data_Chunk;
	

};




// A texture lighting table, as an ENVTXLIT chunk holds it: width, number of levels, five reserved numbers, flags, then either a table of width x levels bytes or the name of a file that holds the table (when the external-file flag is set). A table that does not fit in the chunk refuses the level and is left out.
class Environment_TLT_Chunk : public Chunk
{

public:

	// constructor from buffer
	Environment_TLT_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);

	// Frees the table and the file name.
	~Environment_TLT_Chunk ();
															
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	int width; // should be == palette size, though may well have to be 256 due to the way 3dc lookup works
	int num_levels; // usually 256, for 256 "different" shades of each colour

	#define ChunkTLT_NumReserved 5
	int reserved[ ChunkTLT_NumReserved ];

	int flags; // either expect filename or table
	#define ChunkTLTFlag_ExternalFile   0x00000001
	#define ChunkTLTFlag_OptionsChanged 0x00000002
	#define ChunkTLTFlag_V2             0x00000004 // version 2: may have width != 256, flagged so we can distinguish between two tables in chunk
	
	char * filename; // either a filename

	unsigned char * table; // or an actual table in memory

private:

	friend class Environment_Data_Chunk;
	friend class Environment_Game_Mode_Chunk;
	

	
};


// One block of a lighting setting in a TLTCONFG chunk: an input intensity where it starts and where it ends, and the output intensity for each, four numbers of type double (8 bytes each), then 16 spare bytes. It takes 48 bytes in a level file.
class TLTConfigBlock
{
public:
	// constructos;
	TLTConfigBlock()
		{
			spares[0]=0;
			spares[1]=0;
			spares[2]=0;
			spares[3]=0;
		}

		// Makes a block from its four numbers; the 16 spare bytes are set to 0.
		TLTConfigBlock(double const & iistart, double const & oistart, double const & iiend, double const & oiend)
		: input_intensity_start(iistart)
		, output_intensity_start(oistart)
		, input_intensity_end(iiend)
		, output_intensity_end(oiend)
		{
			spares[0]=0;
			spares[1]=0;
			spares[2]=0;
			spares[3]=0;
		}

	// I/O
	// datablock holds the whole 48 bytes (Size()): the one caller, TLT_Config_Chunk's reader (chunk_palette.cpp), keeps only the blocks that fit. The doubles are copied out
	// of the file's bytes, which are not always on a multiple of 8
	TLTConfigBlock(char const * datablock)
		: input_intensity_start(ReadFromBytes<double>(datablock))
		, output_intensity_start(ReadFromBytes<double>(datablock+8))
		, input_intensity_end(ReadFromBytes<double>(datablock+16))
		, output_intensity_end(ReadFromBytes<double>(datablock+24))
		{
			memcpy(spares,datablock+32,16);
		}
	// How many bytes a block takes in a level file: always 48.
	inline size_t Size() const { return 48; }
	// Writes the block at datablock: its four numbers, then its 16 spare bytes.
	inline void WriteData(char * datablock) const
		{
			*(double *)datablock = input_intensity_start;
			datablock += 8;
			*(double *)datablock = output_intensity_start;
			datablock += 8;
			*(double *)datablock = input_intensity_end;
			datablock += 8;
			*(double *)datablock = output_intensity_end;
			datablock += 8;
			memcpy(datablock,spares,16);
		}

	// operators
	inline BOOL operator == (TLTConfigBlock const & tcb2) const
		{
			return input_intensity_start == tcb2.input_intensity_start
				&& output_intensity_start == tcb2.output_intensity_start
				&& input_intensity_end == tcb2.input_intensity_end
				&& output_intensity_end == tcb2.output_intensity_end;
		}
	// Whether two blocks differ in any of their four numbers (the spare bytes are ignored).
	inline BOOL operator != (TLTConfigBlock const & tcb2) const
		{ return ! operator == (tcb2); }
	
	// members
	double input_intensity_start;
	double output_intensity_start;
	double input_intensity_end;
	double output_intensity_end;

private:

	int spares[4];
	
};

// The flags of a TLTCONFG chunk, kept one bit each: whether the palette size refers to a bigger table, and whether to leave out the normal 256 colour tables.
struct TLTCC_Flags
{
	// Makes the flags from the number a level file holds; bit 0 is allow_v2 and bit 1 is nodefault, and any other bit is dropped.
	TLTCC_Flags(unsigned int data = 0);

	// Gives the flags back as the number a level file holds: bit 0 for allow_v2 and bit 1 for nodefault.
	operator unsigned int () const;

	unsigned int allow_v2 : 1; // palette size refers to bigger size table
	unsigned int nodefault : 1; // suppress normal 256 colour tlts
};

// The settings for building the lighting tables of one environment, as a TLTCONFG chunk holds them: how many shades of white, the table size, flags, the palette size, three reserved numbers, the name of the file the settings come from and a list of blocks. A chunk too short for a field keeps the default of that field and the blocks that fit.
class TLT_Config_Chunk : public Chunk
{

public:

	// constructor from buffer
	TLT_Config_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);

	// Frees the name of the file the settings come from.
	~TLT_Config_Chunk()
		{ delete[] srcrifname; }

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	char * srcrifname;

	unsigned int num_shades_white;

	unsigned int table_size;

	List<TLTConfigBlock> blocks;

	unsigned int palette_size; // for version 2 palettes and big tlt

	TLTCC_Flags flags;

	inline BOOL operator == (TLT_Config_Chunk const & tcc2) const
		{ return blocks == tcc2.blocks && num_shades_white == tcc2.num_shades_white && table_size == tcc2.table_size && flags == tcc2.flags && (!flags.allow_v2 || palette_size == tcc2.palette_size); }
	// Whether two settings differ in the number of shades of white, the table size, the flags, the blocks, or (when the bigger table is allowed) the palette size.
	inline BOOL operator != (TLT_Config_Chunk const & tcc2) const
		{ return ! operator == (tcc2); }
	// Whether a change from tcc_old means the tables must all be made again: when the blocks or the number of shades of white differ.
	inline BOOL NeedFullRemake(TLT_Config_Chunk const & tcc_old) const
		{ return blocks != tcc_old.blocks || num_shades_white != tcc_old.num_shades_white; }
	// Whether a change from tcc_old means a new palette is needed for the tables: when the flags differ, or the bigger table is allowed and the palette size differs.
	inline BOOL NeedNewTLTPalette(TLT_Config_Chunk const & tcc_old) const
		{ return flags != tcc_old.flags || flags.allow_v2 && palette_size != tcc_old.palette_size; }
		
private:
	int reserved[3];

	friend class Environment_Data_Chunk;
	friend class Environment_Game_Mode_Chunk;
	

	
};



// Multi-Palettes for one environment

// Coloured polygons will be set on load-up
// If 15 bit is good-enough, we can use a 32K
// lookup table for the coloured polygons,
// otherwise we'll have to do the slower
// distance comparisons

// We need a new chunk which is a child of the REBENVDT environment data chunk

// this will be a GAMEMODE chunk with children, and there may be more than one
//  in the case where there are several palettes available for the environment

// there will be an identifying string in the gamepalette chunk.
// the "REBENVDT"->lookup_child("GAMPALET") will return a list of these chunks,
// so you can look through them to find the one you want
// There should be some sort of convention/restriction/communication
// about the 

// most of the information will be in its children, which can be any of the following

// ENVPALET

// RIFCHILD(s) - the name of RIF file(s)
//	   this is basically a RIF_Name_Chunk, but named differently so as to distinguish it from its own file's name
//     which should have a REBENVDT chunk with BMPNAMES and/or RIFCHILD(s) (even more RIFs)
//     specifying what non-environment specific bitmaps are used, and probably much more data,
//         - they could be sprites, etc.
//     then all the data could be automatically included (but not loaded) by the inclusion of one file

// ENVTXLIT - texture lighting table,
//     but maybe this should a filename to load if required

// CLRLOOKP - 15-bit r;g;b lookup table to get palette entries for coloured polygons on load
//     can have a table or a reference file

// other relevant chunks to be added later
// we may need some sort of BMPNAMES chunk, for flags about which bmps are quantized, etc.


// HOW TO USE - example (supplied without warranty)
// ----------

/*
File_Chunk * environment = $current environment$;

List<Chunk *> envdatalist = environment->lookup_child("REBENVDT");

if (envdatalist.size())
{
	Environment_Data_Chunk * envdata = (Environment_Data_Chunk *)envdatalist.first_entry();

	List<Chunk *> gamemodelist = envdata->lookup_child("GAMEMODE");

	Environment_Game_Mode_Chunk * selected = 0;
	
	for(LIF<Chunk *> li(&gamemodelist); !li.done(); li.next())
	{
		Environment_Game_Mode_Chunk * try_this = (Environment_Game_Mode_Chunk *) li();
		if (try_this->id_equals((const char *)$your identifier$))
		{
			selected = try_this;
			break;
		}
	}

	if (selected)
	{
		List<Chunk *> bmpgrouplist = selected->lookup_child("RIFCHILD");

		String subdir;
		
		List<Chunk *> rifnamechunk = envdata->lookup_child("RIFFNAME");
		if (rifnamechunk.size())
			subdir = ((RIF_Name_Chunk *) rifnamechunk.first_entry())->rif_name;
		else
			subdir = "empty";

		// load graphics loop
		for (LIF<Chunk *> g(&bmpgrouplist); !g.done(); g.next())
		{
			RIF_Child_Chunk * current = (RIF_Child_Chunk *)g();

			const char * mipmap_0;
			const char * mipmap_n;
			String dir;
			
			if ($loading pgms$)
			{
				dir = (String)"Game-Textures/" + subdir + "/" + (String)$your identifier$ + "/";
				if (*current->filename)
				{
					dir += (String)current->rifname + "/";
				}
				mipmap_0 = ".pg0";
				mipmap_n = ".pg%1d";
			}
			else // loading bm0 to bm6
			{
				dir = (String)"Generic-Textures/" + current->rifname + "/";
				mipmap_0 = ".pg0";
				mipmap_n = ".pg%1d";
			}

			// load graphics-set loop
			for (LIF<BMP_Flags> img(&current->bmps); !img.done(); img.next())
			{
				BMP_Flags bmp = img();

				char * imname = new char[strlen(bmp.filename)+5];
				strcpy(imname,bmp.filename);
				char * dotpos = strrchr(imname,'.');
				if (!dotpos) dotpos = imname + strlen(imname);
				strcpy(dotpos,mipmap_0);
				
				String filename = dir + imname;

				$load image$(filename)

				if (bmp.flags & ChunkBMPFlag_MipMapsQuantized)
				{
					// load mipmaps loop
					for (int i = 1 ; i<=6 ; ++i)
					{
						sprintf(dotpos,mipmap_n,i);
						filename = dir + imname;
						$load image$(filename)
					}
				}
				delete[] imname;
			}
		}
	}
	else
	{
		// your identifier is not valid
	}
}
else
{
	// no data
}



*/


#define GameModeFlag_Editable 0x00000001 // game modes are not editable if they are included from another RIF
#define GameModeFlag_Deleted  0x00000002 // so you can click on cancel and invisibly no updating will be done
#define GameModeFlag_Added    0x00000004 // ditto

class Environment_Game_Mode_Chunk;
class Environment_Game_Mode_Header_Chunk;



// A game mode of an environment, as a GAMEMODE chunk holds it: a header chunk naming the mode, and children that carry its palette, lighting table, bitmaps and other settings. It can only be made inside an environment data chunk, and a game mode with no header refuses the level.
class Environment_Game_Mode_Chunk : public Chunk_With_Children
{

public:

	// constructor from buffer
	Environment_Game_Mode_Chunk (Chunk_With_Children * const parent, const char * sdata, size_t const ssize);

	// Has nothing of its own to free.
	~Environment_Game_Mode_Chunk(){}
															
	Environment_Game_Mode_Header_Chunk * header;
	Environment_Data_Chunk * const envd_parent;

	inline BOOL operator == (Environment_Game_Mode_Chunk const & m) const;
	inline BOOL operator != (Environment_Game_Mode_Chunk const & m) const;
	// public function for people to check if they have	the game mode they want
	inline BOOL id_equals(const char * s) const;

private:

	friend class Environment_Data_Chunk;
	

	
};

// A pointer to a game mode that a list can hold, whose comparisons look at the game modes it points to (their names), not at the addresses.
class Environment_Game_Mode_Chunk_Pointer
{
private:
	Environment_Game_Mode_Chunk * p;
	// poor lonely thing has no friends and never will -- aaaahh

private:	
	inline Environment_Game_Mode_Chunk_Pointer(void) : p(0) {};   // points at nothing
	friend struct List_Member<Environment_Game_Mode_Chunk_Pointer>;

public:
	// copy constructor from another of this type
	//inline Environment_Game_Mode_Chunk_Pointer(Environment_Game_Mode_Chunk_Pointer const & cp) : p(cp.p) {};
	// cast constructor from C pointer
	inline Environment_Game_Mode_Chunk_Pointer(Environment_Game_Mode_Chunk * const cp) : p(cp) {};
	// cast to C pointer operator
	inline operator Environment_Game_Mode_Chunk * (void) const { return p; }
	// no empty constructor -- p must always be valid

	// equavalence based on contents of pointer, not addresses being the same
	inline BOOL operator == (Environment_Game_Mode_Chunk_Pointer const &m) const
	{
		if (!p || !m.p) return 0;
		return *p == *m.p;
	}
	// Whether the two game modes are different: they are when either pointer is empty, or the game modes differ (their names differ, or either one is marked deleted).
	inline BOOL operator != (Environment_Game_Mode_Chunk_Pointer const &m) const
	{
		if (!p || !m.p) return 1;
		return *p != *m.p;
	}

};


///////////////////////////////////////////////




// The header of a game mode, as a GMODHEAD chunk holds it: flags, three reserved numbers, a version number, the name of the mode and a list of the names of the files it goes to or comes from. A name with no end before the end of the chunk refuses the level and the list stops there. It can only be made inside a game mode, whose header it becomes.
class Environment_Game_Mode_Header_Chunk : public Chunk
{
public:
	// constructor from buffer
	Environment_Game_Mode_Header_Chunk (Chunk_With_Children * const parent, const char * pdata, size_t const psize);
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	// Whether the name of this game mode is s; the case of the letters is ignored.
	inline BOOL id_equals(const char * s)
	{
		if (_stricmp(s,mode_identifier))
			return FALSE;
		else
			return TRUE;
	}

	int flags;
	char * mode_identifier;

	// Gives the name of the file the game mode comes from: "this.rif" for one that can be edited, "unknown.rif" when it lists no file, else its first file.
	inline const char * get_safe_source(void)
	{
		if (flags & GameModeFlag_Editable)
			return "this.rif";
		if (rif_files.empty())
			return "unknown.rif";
		return rif_files[0].c_str();
	}
	
private:

	friend class Environment_Game_Mode_Chunk;
	friend class Cwm_GAMEMODEDlg;
	friend class Cwm_GAMEMODClicked116Dlg;
	friend class GameModeDlg;
	friend class GameModeRifDlg;

	std::vector<std::string> rif_files; // where the game mode goes to or comes from
	
	#define ChunkGMod_NumReserved 3
	int reserved[ChunkGMod_NumReserved];

	int version_num;

	// deconstructor
	~Environment_Game_Mode_Header_Chunk();


	
};

//////////////////

// Whether two game modes are the same: they are not if either is marked deleted, and otherwise they are when their names are the same (the case of the letters is ignored).
inline BOOL Environment_Game_Mode_Chunk::operator == (Environment_Game_Mode_Chunk const & m) const
{
	if ((header->flags | m.header->flags) & GameModeFlag_Deleted) return FALSE;
	return !_stricmp(header->mode_identifier,m.header->mode_identifier);
}
// Whether two game modes differ: they do if either is marked deleted, and otherwise when their names differ (the case of the letters is ignored).
inline BOOL Environment_Game_Mode_Chunk::operator != (Environment_Game_Mode_Chunk const & m) const
{
	if ((header->flags | m.header->flags) & GameModeFlag_Deleted) return TRUE;
	return _stricmp(header->mode_identifier,m.header->mode_identifier);
}
// Whether the name of this game mode is s, asking its header.
inline BOOL Environment_Game_Mode_Chunk::id_equals(const char * s) const
{
	return header->id_equals(s);
}

	
///////////////////////////////////////////////


class RIF_Child_Chunk;

// The name of one picture file and its flags, version number and number kept in a list by a RIFCHILD chunk (the picture's name is a copy it owns).
class BMP_Flags
{
public:
	// No name, no flags, version 0.
	BMP_Flags(void) : filename(0), flags((BMPN_Flags)0), version_num(0), enum_id(0) {}
	// Makes the entry for the picture file called fname (a copy of the name is kept, or none for 0), with no flags, version number or enum number.
	BMP_Flags(const char * const fname) : filename(0), flags((BMPN_Flags)0), version_num(0), enum_id(0)
	{
		if (fname)
		{
			filename = new char[strlen(fname)+1];
			strcpy(filename,fname);
		}
	}
	// Makes the entry from a bitmap name: its file name is copied, and its flags are kept except for the ones that are not copied (COPY_BMPN_FLAGS).
	BMP_Flags(BMP_Name const & bn) : filename(0), flags((BMPN_Flags)(bn.flags & COPY_BMPN_FLAGS)), version_num(bn.version_num), enum_id(bn.enum_id)
	{
		if (bn.filename)
		{
			filename = new char[strlen(bn.filename)+1];
			strcpy(filename,bn.filename);
		}
	}
	// Makes a copy of an entry, with its own copy of the file name.
	BMP_Flags(BMP_Flags const & c) : filename(0), flags(c.flags), version_num(c.version_num), enum_id(c.enum_id)
	{
		if (c.filename)
		{
			filename = new char[strlen(c.filename)+1];
			strcpy(filename,c.filename);
		}
	}
	// Makes a bitmap name from the entry: its file name, flags, version number and enum number.
	operator BMP_Name () const
	{
		BMP_Name cast(filename);
		cast.flags = flags;
		cast.version_num = version_num;
		cast.enum_id = enum_id;
		return cast;
	}
	// Frees the file name.
	~BMP_Flags()
	{
		delete[] filename;
	}
	
	BMP_Flags & operator = (BMP_Flags const & c)
	{
		delete[] filename;
		if (c.filename)
		{
			size_t const filename_size = strlen(c.filename)+1;
			filename = new char[filename_size];
			memcpy(filename,c.filename,filename_size);
		}
		else
			filename = 0;
		flags = c.flags;
		version_num = c.version_num;
		enum_id = c.enum_id;
		return *this;
	}


	char * filename;
	BMPN_Flags flags;
	#define BMPFLAGS_VERSION_NUM_MASK 0x000fffff
	#define BMPFLAGS_ENUMID_SHIFT 20
	int version_num;
	int enum_id;

	inline BOOL operator == (BMP_Flags const & c) const
	{
		return !_stricmp(filename,c.filename);
	}
	// Whether two entries have different file names (the case of the letters is ignored).
	inline BOOL operator != (BMP_Flags const & c) const
	{
		return _stricmp(filename,c.filename);
	}
};

// The flags of a RIFCHILD chunk: whether its bitmaps come from an external shape, whether its pgm pictures are quantized with one fixed palette, and whether a histogram exists (two kinds).
enum RCC_Flags {
	RCCF_EXTERNSHAPE         = 0x00000001, // bitmaps from shape which is in game mode solely because it was an external shape added to the environment with this game mode
	RCCF_FIXEDPALETTE        = 0x00000002, // pgms are quantized with a fixed constant palette
	RCCF_HISTOGRAMEXISTS     = 0x00000004,
	RCCF_HISTOGRAMV2EXISTS     = 0x00000008,

	RCCF_DEFAULT = 0
};

// The graphics of one other level file a game mode brings in, as a RIFCHILD chunk holds them: two reserved numbers, flags, a level file name (rifname), a version number, a file name (filename) and a list of pictures with their flags. The pictures' count is measured against the chunk before any is read. It can only be made inside a game mode.
class RIF_Child_Chunk : public Chunk
{
public:

// constructor from buffer
	RIF_Child_Chunk (Chunk_With_Children * const parent, const char * sdata, size_t const ssize);
	// Frees the two names.
	~RIF_Child_Chunk();

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);
	
	
	Environment_Game_Mode_Chunk * const egm_parent;
	
   	int version_num;

	char * filename;
	char * rifname;

	inline BOOL operator == (RIF_Child_Chunk const & c) const
	{
		return !strcmp(rifname,c.rifname);
	}
	// Whether two chunks name different level files.
	inline BOOL operator != (RIF_Child_Chunk const & c) const
	{
		return strcmp(rifname,c.rifname);
	}

	List<BMP_Flags> bmps;
	
	RCC_Flags flags;
	
	#define ChunkRIFChild_NumReserved 2
	int reserved[ChunkRIFChild_NumReserved];


private:

	friend class Environment_Game_Mode_Chunk;
	
	
};



// The preset palettes of one other level file, as a SETPALST chunk holds them: a version number, flags, three reserved numbers, the name of the level file, and a list of palettes. The count of palettes is measured against the chunk before any is read, and each is read only while it fits.
class Preset_Palette_Store_Chunk : public Chunk
{
public:

	// constructor from buffer
	Preset_Palette_Store_Chunk (Chunk_With_Children * const parent, char const * sdata, size_t const ssize);
	// Frees the name of the level file.
	~Preset_Palette_Store_Chunk ()
	{
		delete[] rifname;
	}

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);

	int flags;
	int version_num;

	const int reserved1;
	const int reserved2;
	const int reserved3;

	char * rifname;

	inline BOOL operator == (Preset_Palette_Store_Chunk const & c) const
	{
		return !strcmp(rifname,c.rifname);
	}
	// Whether two chunks name different level files.
	inline BOOL operator != (Preset_Palette_Store_Chunk const & c) const
	{
		return strcmp(rifname,c.rifname);
	}

	List<Preset_Palette> pplist;


private:

	friend class Environment_Game_Mode_Chunk;
	

};





///////////////////////////////////////////////



// A table of 32768 entries (15 bits of colour) that tells which palette colour to use for a coloured polygon, as a CLRLOOKP chunk holds it, or the name of a file that holds the table (when the external-file flag is set). A chunk too small for the whole table refuses the level and has no table.
class Coloured_Polygons_Lookup_Chunk : public Chunk
{
public:

	// constructor from buffer
	Coloured_Polygons_Lookup_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);

	// Frees the table and the file name.
	~Coloured_Polygons_Lookup_Chunk ();
															
	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk ();

	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block (char * data_start);
	
	int flags;
	#define ChunkCPLUFlag_ExternalFile 0x00000001

	#define ChunkCPLU_NumReserved 7
	int reserved[ ChunkCPLU_NumReserved ];

	char * filename;
	unsigned char * table;
	
private:

	friend class Environment_Game_Mode_Chunk;
	friend class Environment_Data_Chunk;
	

};



		
	
#endif // !included


























