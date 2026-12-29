// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing
// Modified 2026-12-06 for the AvP port:
//   a name or a size read from the file is stepped past with StepPastName or StepInChunk (chunk.hpp), never past the end of its chunk
// Modified 2026-11-03 for the AvP port:
//   removed code only the level editor used: the game itself never runs it;
//   text is copied using its exact measured length, so it always fits
//   counted lists are measured against their chunks before they're made
//   an image's index is checked, because it's used as a place in a list
//   a name is only read as far as the end of its chunk
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk

#include <string.h>
#include "bitmap_names.hpp"
#include "mishchnk.hpp"

#define UseLocalAssert FALSE
#include "ourasert.h"
#define assert(x) GLOBALASSERT(x)

#ifdef cencon
#define new my_new
#endif

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(bitmap_names)


BMP_Name::BMP_Name (const char * fname, int const gbnc_version)
: flags((BMPN_Flags)DEFAULT_BMPN_FLAGS), index(0), version_num (gbnc_version << BMPNAME_PARENT_VER_SHIFT), priority (DEFAULT_BMPN_PRIORITY), transparency_colour_union(0), enum_id(0)
#if cencon
, md5val(0)
#endif
{
	filename = new char [strlen(fname)+1];
	strcpy (filename, fname);
}

// BMP_Name::BMP_Name: Makes an entry for a file name (a copy is kept) with the default flags and priority, an index and a version number of 0, and no transparent colour.
BMP_Name::BMP_Name (const char * fname)
: flags((BMPN_Flags)DEFAULT_BMPN_FLAGS), index(0), version_num (0), priority (DEFAULT_BMPN_PRIORITY), transparency_colour_union(0), enum_id(0)
#if cencon
, md5val(0)
#endif
{
	filename = new char [strlen(fname)+1];
	strcpy (filename, fname);
}

// BMP_Name::~BMP_Name: Frees the file name.
BMP_Name::~BMP_Name ()
{
	delete[] filename;
}

// BMP_Name::BMP_Name: Makes a copy of bn with its own copy of the file name and all its other values.
BMP_Name::BMP_Name (const BMP_Name & bn)
{
	if (&bn == this) return;

	filename = new char [strlen(bn.filename)+1];
	strcpy (filename, bn.filename);
	flags = bn.flags;
	index = bn.index;
	version_num = bn.version_num;
	enum_id = bn.enum_id;
	priority = bn.priority;
	transparency_colour_union = bn.transparency_colour_union;
	#if cencon
	md5val = bn.md5val;
	#endif
}

// BMP_Name::Validate: Makes a picture from an older level file fit: if its flags do not say that its priority and transparent colour are valid, the priority becomes the default and the default flags are added; otherwise nothing changes.
void BMP_Name::Validate(void)
{
	if (flags & ChunkBMPFlag_PriorityAndTransparencyAreValid) return;

	priority = DEFAULT_BMPN_PRIORITY;
	flags = (BMPN_Flags)(flags | DEFAULT_BMPN_FLAGS);
}

// BMP_Name::operator=: Makes this entry a copy of bn: its own file name is freed and a copy of bn's is kept, with all the other values. Copying an entry onto itself changes nothing.
const BMP_Name & BMP_Name::operator=(const BMP_Name & bn)
{
	if (&bn == this) return(*this);

	delete[] filename;

	filename = new char [strlen(bn.filename)+1];
	strcpy (filename, bn.filename);
	flags = bn.flags;
	index = bn.index;
	version_num = bn.version_num;
	enum_id = bn.enum_id;
	priority = bn.priority;
	transparency_colour_union = bn.transparency_colour_union;
	#if cencon
	md5val = bn.md5val;
	#endif

	return(*this);
}

// Whether two picture names are the same: their file names are the same (the case of the letters is ignored), or, when either has no file name, they are the very same entry.
BOOL operator==(const BMP_Name &o1, const BMP_Name &o2)
{
	if (o1.filename && o2.filename) return _stricmp(o1.filename,o2.filename) ? FALSE : TRUE;
	else return &o1 == &o2;
}

// Whether two picture names differ: their file names differ (the case of the letters is ignored), or, when either has no file name, they are not the very same entry.
BOOL operator!=(const BMP_Name &o1, const BMP_Name &o2)
{
	if (o1.filename && o2.filename) return _stricmp(o1.filename,o2.filename) ? TRUE : FALSE;
	else return &o1 != &o2;
}


///////////////////////////////////////

// Class Chunk_With_BMPs functions



// Chunk_With_BMPs::Chunk_With_BMPs: Reads the list from the chunk's bytes: the count of pictures and the version number from the first number, then each picture's flags, index, version and enum number, priorities, transparent colour and name. A picture is read only while the smallest possible one still fits, an index outside 0 to 32767 refuses the level (and is set to 0), and a name with no end inside the chunk refuses the level and stops the list.
Chunk_With_BMPs::Chunk_With_BMPs (Chunk_With_Children * parent, const char * const ident, const char * bdata, size_t bsize)
: Chunk (parent, ident), max_index (0)
{
	char const * const start = bdata;
	size_t const smallest_image = 24;   // five numbers and a name

	int temp = *(int *)bdata;

	int num = temp & 0xffff;

	int ver_num = temp >> 16 & 0xffff; // the remains of a previous mistake - not really necessary anymore

	bdata += 4;
	
	for (int i=0; i<num; i++)
	{
		// names can be longer than the smallest, so they can use up the room that the count was measured against
		if ((size_t)(bdata - start) + smallest_image > bsize)
		{
			RefuseTheLevelFor(0, "an image in a list of images", bdata, "runs past the end of its chunk");
			break;
		}

		int f,j,d1,d2,d3;
	
		f = *((int *)bdata);
		bdata += 4;
		j = *((int *)bdata);
		bdata += 4;

		// This number is used as a place in a list of images, so a negative one would write in front of the list, and a huge one would ask for more memory
		// than there is. The loader reads a polygon's number from 15 bits (copy_to_shapeheader), so 32767 is the most any polygon can use. The game's own levels go up to 73.
		if (j < 0 || j > 32767)
		{
			RefuseTheLevelFor(0, "an image's number in a list of images", bdata - 4, "is outside 0 to 32767, the numbers a polygon can give");
			j = 0;
		}

		d1 = *((int *)bdata);
		bdata += 4;
		d2 = *((int *)bdata);
		bdata += 4;
		d3 = *((int *)bdata);
		bdata += 4;
	
		// BMP_Name measures its name by looking for its end, so that has to be inside the chunk
		if (NameLengthInChunk(bdata, bsize - (size_t)(bdata - start)) < 0)
		{
			RefuseTheLevelFor(0, "an image's name in a list of images", bdata, "has no end before its chunk's");
			break;
		}

		BMP_Name bn (bdata);

		size_t filename_length = strlen(bn.filename);
		StepPastName(start, bsize, bdata, filename_length);

		bn.flags = (BMPN_Flags)f;
		bn.index = j;
		bn.version_num = d1 & BMPNAME_VERSION_NUM_MASK;
		bn.enum_id = (int)((unsigned int)d1 >> BMPNAME_ENUMID_SHIFT);
		bn.priority = d2;
		bn.transparency_colour_union = d3;
						
		max_index = max (bn.index, max_index);
	
		bmps.add_entry (bn);
	}

	if (ver_num)
	{
		set_version_num(ver_num);
	}
}


// Chunk_With_BMPs::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Chunk_With_BMPs::size_chunk ()
{
	int sz = 12 + 4;
	
	for (LIF<BMP_Name> bl(&bmps); !bl.done(); bl.next())
	{
		sz += (4-strlen(bl().filename)%4) + strlen(bl().filename) + 20;
	}

	chunk_size = sz;

	return (chunk_size);
}

// Chunk_With_BMPs::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Chunk_With_BMPs::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = bmps.size();

	data_start += 4;
	
	for (LIF<BMP_Name> bl(&bmps); !bl.done(); bl.next())
	{
		*((int *) data_start) = bl().flags;
		data_start += 4;
		*((int *) data_start) = bl().index;
		data_start += 4;
		*((int *) data_start) = bl().version_num & BMPNAME_VERSION_NUM_MASK | bl().enum_id << BMPNAME_ENUMID_SHIFT;
		data_start += 4;
		*((int *) data_start) = bl().priority;
		data_start += 4;
		*((int *) data_start) = bl().transparency_colour_union;
		data_start += 4;
		
		memcpy (data_start, bl().filename, strlen(bl().filename) + 1);
		data_start += (4-strlen(bl().filename)%4) + strlen(bl().filename);
	}
}

// Chunk_With_BMPs::get_version_num: Gives the version number kept in the BMNAMVER chunk next to this one, or 0 if there is none or this chunk has no parent. If there are several such chunks, only the one with the highest number is kept.
int Chunk_With_BMPs::get_version_num(void)
{
	if (parent)
	{
		List<Chunk *> verlist;
		parent->lookup_child("BMNAMVER",verlist);
		while (verlist.size()>1)
		{
			Chunk * v1 = verlist.first_entry();
			Chunk * v2 = verlist[1];
			if (((BMP_Names_Version_Chunk *)v1)->version_num > ((BMP_Names_Version_Chunk *)v2)->version_num)
			{
				delete verlist.last_entry();
				verlist.delete_last_entry();
			}
			else
			{
				delete v1;
				verlist.delete_first_entry();
			}
		}
		if (verlist.size())
		{
			int rv = ((BMP_Names_Version_Chunk *)verlist.first_entry())->version_num;
			return rv;
		}
	}
	return 0;
}

// This runs while the file is still being made (from the constructor above, when the list gives a version), so a version chunk kept as
// plain bytes can be among those found by name: one too small for its number (BMNAMVER holds at least 4 bytes), which refuses the level
// only once every chunk is made. Read and written as a version chunk, plain bytes had their own count of bytes taken as the version and
// overwritten by it. So only real version chunks are taken here. (Changed 2026-12-05 for the AvP port.)
void Chunk_With_BMPs::set_version_num(int v)
{
	if (parent)
	{
		List<Chunk *> named;
		parent->lookup_child("BMNAMVER",named);

		List<Chunk *> verlist;
		for (LIF<Chunk *> ver(&named); !ver.done(); ver.next())
		{
			if (dynamic_cast<BMP_Names_Version_Chunk *>(ver()))
			{
				verlist.add_entry(ver());
			}
		}
		while (verlist.size()>1)
		{
			Chunk * v1 = verlist.first_entry();
			Chunk * v2 = verlist[1];
			if (((BMP_Names_Version_Chunk *)v1)->version_num > ((BMP_Names_Version_Chunk *)v2)->version_num)
			{
				delete verlist.last_entry();
				verlist.delete_last_entry();
			}
			else
			{
				delete v1;
				verlist.delete_first_entry();
			}
		}
		if (verlist.size())
		{
			((BMP_Names_Version_Chunk *)verlist.first_entry())->version_num = v;
			return;
		}

		(new BMP_Names_Version_Chunk(parent))->version_num = v;
	}
}

// Chunk_With_BMPs::inc_version_num: Adds 1 to the version number in the BMNAMVER chunk next to this one, making that chunk if there is none; if there are several only the one with the highest number is kept.
void Chunk_With_BMPs::inc_version_num(void)
{
	if (parent)
	{
		List<Chunk *> verlist;
		parent->lookup_child("BMNAMVER",verlist);
		while (verlist.size()>1)
		{
			Chunk * v1 = verlist.first_entry();
			Chunk * v2 = verlist[1];
			if (((BMP_Names_Version_Chunk *)v1)->version_num > ((BMP_Names_Version_Chunk *)v2)->version_num)
			{
				delete verlist.last_entry();
				verlist.delete_last_entry();
			}
			else
			{
				delete v1;
				verlist.delete_first_entry();
			}
		}
		if (verlist.size())
		{
			((BMP_Names_Version_Chunk *)verlist.first_entry())->version_num ++;
			return;
		}

		(new BMP_Names_Version_Chunk(parent))->version_num ++;
	}
}

// Chunk_With_BMPs::GetExtendedData: Gives the extra data (the flags and 12 reserved numbers) in the BMNAMEXT chunk next to this one, making that chunk if there is none; 0 if this chunk has no parent.
BMP_Names_ExtraData * Chunk_With_BMPs::GetExtendedData(void)
{
	if (parent)
	{
		List<Chunk *> verlist;
		parent->lookup_child("BMNAMEXT",verlist);
		if (verlist.size())
		{
			return (BMP_Names_ExtraData_Chunk *) verlist.first_entry();
		}
		return new BMP_Names_ExtraData_Chunk(parent);
	}
	return 0;
}

// Chunk_With_BMPs::GetMD5Val: Gives the MD5 sum (16 bytes) kept for the picture in rcbmp, if its BMPMD5ID chunk exists and has the version number of the picture; otherwise 0.
int const * Chunk_With_BMPs::GetMD5Val(BMP_Name const & rcbmp)
{
	Bitmap_MD5_Chunk * md5c = GetMD5Chunk(rcbmp.filename);
	if (md5c)
		if (rcbmp.version_num == md5c->version_num)
			return md5c->md5_val;
	return 0;
}

// Chunk_With_BMPs::RemoveMD5Val: Deletes the BMPMD5ID chunk kept for the picture called bname, if there is one.
void Chunk_With_BMPs::RemoveMD5Val(char const * bname)
{
	Bitmap_MD5_Chunk * md5c = GetMD5Chunk(bname);
	if (md5c)
		delete md5c;
}


/////////////////////////////////////
// Global_BMP_Name_Chunk
/////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("BMPNAMES",Global_BMP_Name_Chunk,4)

Bitmap_MD5_Chunk * Global_BMP_Name_Chunk::GetMD5Chunk(char const * bname)
{
	List<Chunk *> chlst;
	parent->lookup_child("BMPMD5ID",chlst);

	for (LIF<Chunk *> i_chlst(&chlst); !i_chlst.done(); i_chlst.next())
	{
		Bitmap_MD5_Chunk * md5c = (Bitmap_MD5_Chunk *)i_chlst();

		if (!strcmp(md5c->bmpname,bname))
			if (!(md5c->rifname ? *md5c->rifname : 1) && !(md5c->shapename ? *md5c->shapename : 1))
				return md5c;
	}

	return 0;
}

/////////////////////////////////////
// Bitmap_List_Store_Chunk
/////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("BMPLSTST",Bitmap_List_Store_Chunk,4)

Bitmap_MD5_Chunk * Bitmap_List_Store_Chunk::GetMD5Chunk(char const * bname)
{
	List<Chunk *> chlst;
	parent->lookup_child("BMPMD5ID",chlst);

	List<Chunk *> rnlst;
	parent->lookup_child("RIFFNAME",rnlst);
	char const * rname = 0;
	if (rnlst.size())
	{
		rname = ((RIF_Name_Chunk *)rnlst.first_entry())->rif_name;
	}

	for (LIF<Chunk *> i_chlst(&chlst); !i_chlst.done(); i_chlst.next())
	{
		Bitmap_MD5_Chunk * md5c = (Bitmap_MD5_Chunk *)i_chlst();

		if (!strcmp(md5c->bmpname,bname))
			if (!(md5c->rifname ? rname ? strcmp(rname,md5c->rifname) : *md5c->rifname : rname ? *rname : 0) &&
				!(md5c->shapename ? *md5c->shapename : 1))
				return md5c;
	}

	return 0;
}



///////////////////////////////////////

// Class BMP_Names_Version_Chunk functions

// The reader of BMNAMVER chunks, BMP_Names_Version_Chunk, inside any chunk, holding at least 4 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes. It holds one number, the version of a list of pictures.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("BMNAMVER",BMP_Names_Version_Chunk,4)


// BMP_Names_Version_Chunk::size_chunk: The chunk always takes 16 bytes: its 12-byte header and one number.
size_t BMP_Names_Version_Chunk::size_chunk ()
{
	chunk_size = 12+4;
	
	return (chunk_size);
}

// BMP_Names_Version_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void BMP_Names_Version_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = version_num;
}



///////////////////////////////////////

// Class BMP_Names_ExtraData_Chunk functions

// The reader of BMNAMEXT chunks, BMP_Names_ExtraData_Chunk, inside any chunk, holding at least 52 bytes: a chunk that breaks the rule refuses the level and is kept as plain bytes. It holds the flags and 12 reserved numbers.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("BMNAMEXT",BMP_Names_ExtraData_Chunk,52)


// BMP_Names_ExtraData_Chunk::size_chunk: The chunk always takes 64 bytes: its 12-byte header, the flags and 12 reserved numbers.
size_t BMP_Names_ExtraData_Chunk::size_chunk ()
{
	chunk_size = 12+52;
	
	return (chunk_size);
}

// BMP_Names_ExtraData_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void BMP_Names_ExtraData_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;

	*((int *) data_start) = chunk_size;
	data_start += 4;

	*((int *) data_start) = flags;
	data_start += 4;

	for (int i=0; i<12; ++i, data_start+=4)
	{	
		*(int *)data_start = reserved[i];
	}
}

///////////////////////////////////////

// Class External_Shape_BMPs_Store_Chunk functions
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("SHBMPNAM",External_Shape_BMPs_Store_Chunk,4)

External_Shape_BMPs_Store_Chunk::External_Shape_BMPs_Store_Chunk (Chunk_With_Children * parent, char const * rifn, char const * shapen)
: Chunk_With_BMPs (parent, "SHBMPNAM"), rifname(0), shapename(0), version_num(0)
{
	for (int i=0; i<12; ++i)
		reserved[i] = 0;

	flags = GBF_NONE;

	if (rifn)
	{
		rifname = new char [strlen(rifn)+1];
		strcpy(rifname,rifn);
	}
	if (shapen)
	{
		shapename = new char [strlen(shapen)+1];
		strcpy(shapename,shapen);
	}
}

// External_Shape_BMPs_Store_Chunk::~External_Shape_BMPs_Store_Chunk: Frees the two names.
External_Shape_BMPs_Store_Chunk::~External_Shape_BMPs_Store_Chunk()
{
	delete[] rifname;
	delete[] shapename;
}

// External_Shape_BMPs_Store_Chunk::fill_data_block: Writes the list as Chunk_With_BMPs does, then the two names, the flags, the version number and the 12 reserved numbers.
void External_Shape_BMPs_Store_Chunk::fill_data_block(char * data_start)
{
	Chunk_With_BMPs::fill_data_block(data_start);
	data_start += Chunk_With_BMPs::size_chunk();
	size_chunk(); // resize it just in case

	strcpy(data_start,rifname ? rifname : "");
	unsigned int const l1 = rifname ? strlen(rifname)+1 : 1;

	strcpy(data_start+l1,shapename ? shapename : "");
	unsigned int const l2 = shapename ? strlen(shapename)+1 : 1;

	data_start += l1+l2 +3&~3;

	*(int *)data_start = flags;
	data_start+=4;

	*(int *)data_start = version_num;
	data_start+=4;
	
	for (int i=0; i<12; ++i, data_start+=4)
	{
		*(int *)data_start = reserved[i];
	}
}

// External_Shape_BMPs_Store_Chunk::External_Shape_BMPs_Store_Chunk: Reads the list as Chunk_With_BMPs does, then the two names, the flags (the low byte only), the version number and the 12 reserved numbers. Each name is copied only as far as the end of the chunk, and a number is read only if it is inside the chunk (ReadFromChunk gives 0 otherwise).
External_Shape_BMPs_Store_Chunk::External_Shape_BMPs_Store_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize)
: Chunk_With_BMPs (parent, "SHBMPNAM", sdata, ssize)
{
	char const * const chunk_start = sdata;
	StepInChunk(chunk_start, ssize, sdata, Chunk_With_BMPs::size_chunk() - 12);
	size_t l1 = 0, l2 = 0;
	rifname = CopyNameFromChunk(chunk_start, ssize, sdata, &l1);
	l1++;

	// The second name starts just after the first one's zero byte, and the two together, each with its zero byte, are brought to a multiple of 4
	char const * shapename_at = sdata;
	StepInChunk(chunk_start, ssize, shapename_at, l1);
	shapename = CopyNameFromChunk(chunk_start, ssize, shapename_at, &l2);
	l2++;

	StepInChunk(chunk_start, ssize, sdata, (l1 + l2 + 3) & ~(size_t)3);

	flags = (GlobalBMPFlags)(ReadFromChunk<int>(chunk_start, ssize, sdata) & GBF_MASK);

	version_num = ReadFromChunk<int>(chunk_start, ssize, sdata);

	for (int i=0; i<12; ++i)
	{
		reserved[i] = ReadFromChunk<int>(chunk_start, ssize, sdata);
	}
}


// External_Shape_BMPs_Store_Chunk::GetMD5Chunk: Finds the BMPMD5ID chunk next to this one for the picture called bname: its level file name and its shape name must be this chunk's (a missing name counts as an empty one), and it must be for a sprite exactly when this list is for a sprite. Gives 0 if there is none.
Bitmap_MD5_Chunk * External_Shape_BMPs_Store_Chunk::GetMD5Chunk(char const * bname)
{
	List<Chunk *> chlst;
	parent->lookup_child("BMPMD5ID",chlst);

	for (LIF<Chunk *> i_chlst(&chlst); !i_chlst.done(); i_chlst.next())
	{
		Bitmap_MD5_Chunk * md5c = (Bitmap_MD5_Chunk *)i_chlst();

		if (!strcmp(md5c->bmpname,bname))
			if (!(md5c->rifname ? rifname ? strcmp(rifname,md5c->rifname) : *md5c->rifname : rifname ? *rifname : 0) &&
				!(md5c->shapename ? shapename ? strcmp(shapename,md5c->shapename) : *md5c->shapename : shapename ? *shapename : 0) &&
				(flags & GBF_SPRITE && md5c->flags & BMD5F_SPRITE || !(flags & GBF_SPRITE) && !(md5c->flags & BMD5F_SPRITE)))

				return md5c;
	}

	return 0;
}


/*************************/
/* matching images stuff */
/*************************/

// class ImageDescriptor
// ---------------------
ImageDescriptor::ImageDescriptor()
: filename(0)
, rifname(0)
, fixrifname(0)
{
}

// ImageDescriptor::ImageDescriptor: Makes a copy with its own copies of the three names.
ImageDescriptor::ImageDescriptor(ImageDescriptor const & id2)
: flags(id2.flags)
, filename(0)
, rifname(0)
, fixrifname(0)
{
	spares[0] = id2.spares[0];
	spares[1] = id2.spares[1];
	spares[2] = id2.spares[2];

	if (id2.filename)
	{
		filename = new char [strlen(id2.filename)+1];
		strcpy(filename,id2.filename);
	}
	if (id2.rifname)
	{
		rifname = new char [strlen(id2.rifname)+1];
		strcpy(rifname,id2.rifname);
	}
	if (id2.fixrifname)
	{
		fixrifname = new char [strlen(id2.fixrifname)+1];
		strcpy(fixrifname,id2.fixrifname);
	}
}

// ImageDescriptor::ImageDescriptor: Makes an image from its flags and names; a name that is given is copied, and one that is 0 stays empty.
ImageDescriptor::ImageDescriptor(IDscFlags idscf, char const * fname, char const * rname, char const * xname)
: flags(idscf)
, filename(0)
, rifname(0)
, fixrifname(0)
{
	spares[0] = 0;
	spares[1] = 0;
	spares[2] = 0;

	if (fname)
	{
		filename = new char [strlen(fname)+1];
		strcpy(filename,fname);
	}
	if (rname)
	{
		rifname = new char [strlen(rname)+1];
		strcpy(rifname,rname);
	}
	if (xname)
	{
		fixrifname = new char [strlen(xname)+1];
		strcpy(fixrifname,xname);
	}
}

// ImageDescriptor::~ImageDescriptor: Frees the three names.
ImageDescriptor::~ImageDescriptor()
{
	delete[] filename;
	delete[] rifname;
	delete[] fixrifname;
}

// ImageDescriptor::operator=: Makes this image a copy of id2: its own names are freed and copies of id2's are kept, with the flags and the spare numbers. Copying an image onto itself changes nothing.
ImageDescriptor & ImageDescriptor::operator = (ImageDescriptor const & id2)
{
	if (&id2 != this)
	{
		flags = id2.flags;
		spares[0] = id2.spares[0];
		spares[1] = id2.spares[1];
		spares[2] = id2.spares[2];

		delete[] filename;
		filename = 0;

		delete[] rifname;
		rifname = 0;

		delete[] fixrifname;
		fixrifname = 0;

		if (id2.filename)
		{
			filename = new char [strlen(id2.filename)+1];
			strcpy(filename,id2.filename);
		}
		if (id2.rifname)
		{
			rifname = new char [strlen(id2.rifname)+1];
			strcpy(rifname,id2.rifname);
		}
		if (id2.fixrifname)
		{
			fixrifname = new char [strlen(id2.fixrifname)+1];
			strcpy(fixrifname,id2.fixrifname);
		}
	}
	return *this;
}


// I/O
ImageDescriptor::ImageDescriptor(char const * datablock)
: flags((IDscFlags)(*(int const *)datablock & IDSCF_MASK))
{
	spares[0] = *(int const *)(datablock+4);
	spares[1] = *(int const *)(datablock+8);
	spares[2] = *(int const *)(datablock+12);
	datablock += 16;

	size_t len = strlen(datablock)+1;
	filename = new char[len];
	strcpy(filename,datablock);
	datablock += len;

	len = strlen(datablock)+1;
	rifname = new char[len];
	strcpy(rifname,datablock);
	datablock += len;

	len = strlen(datablock)+1;
	fixrifname = new char[len];
	strcpy(fixrifname,datablock);
}

// ImageDescriptor::Size: How many bytes the image takes in a level file: 16 for the flags and the spare numbers, the letters of the three names and their zero bytes, brought to a multiple of 4.
size_t ImageDescriptor::Size() const
{
	return 16
		+ (filename ? strlen(filename) : 0)
		+ (rifname ? strlen(rifname) : 0)
		+ (fixrifname ? strlen(fixrifname) : 0)
		+ 3
	+3&~3;
}

// ImageDescriptor::WriteData: Writes the image at datablock: the flags, the three spare numbers, then the three names each with its zero byte (a name that is 0 is written as an empty one).
void ImageDescriptor::WriteData(char * datablock) const
{
	*(int *)datablock = flags;
	*(int *)(datablock+4) = spares[0];
	*(int *)(datablock+8) = spares[1];
	*(int *)(datablock+12) = spares[2];
	datablock+=16;

	strcpy(datablock,filename ? filename : "");
	datablock += strlen(datablock)+1;

	strcpy(datablock,rifname ? rifname : "");
	datablock += strlen(datablock)+1;

	strcpy(datablock,fixrifname ? fixrifname : "");
}

// operators
BOOL ImageDescriptor::operator == (ImageDescriptor const & id2) const
{
	if (flags!=id2.flags) return FALSE;
	if (_stricmp(filename ? filename : "",id2.filename ? id2.filename : "")) return FALSE;
	if (_stricmp(rifname ? rifname : "",id2.rifname ? id2.rifname : "")) return FALSE;
	if (_stricmp(fixrifname ? fixrifname : "",id2.fixrifname ? id2.fixrifname : "")) return FALSE;
	return TRUE;
}

// class MatchingImages
// --------------------

// constructos;
MatchingImages::MatchingImages(ImageDescriptor const & _load, ImageDescriptor const & _insteadof)
: load(_load)
, insteadof(_insteadof)
{
	spares[0] = 0;
	spares[1] = 0;
	spares[2] = 0;
}

// I/O
MatchingImages::MatchingImages(char const * datablock)
: load(datablock+12)
, insteadof(datablock+12+load.Size())
{
	spares[0] = *(int const *)datablock;
	spares[1] = *(int const *)(datablock+4);
	spares[2] = *(int const *)(datablock+8);
}

// MatchingImages::Size: How many bytes the pair takes in a level file: 12 for the spare numbers, then its two images.
size_t MatchingImages::Size() const
{
	return 12 + load.Size() + insteadof.Size();
}

// MatchingImages::WriteData: Writes the pair at datablock: the three spare numbers, the image to load, then the image it replaces.
void MatchingImages::WriteData(char * datablock) const
{
	*(int *)datablock = spares[0];
	*(int *)(datablock+4) = spares[1];
	*(int *)(datablock+8) = spares[2];
	
	load.WriteData(datablock+12);
	insteadof.WriteData(datablock+12+load.Size());
}


// class Matching_Images_Chunk : public Chunk
// ------------------------------------------
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("MATCHIMG",Matching_Images_Chunk,12)

// I/O
// A pair of images as a level file holds them: three numbers, then for each image four numbers and three names, padded to a multiple of 4 bytes. Do all six names end inside
// the bytes that are left of the chunk? The images measure their own names by looking for their ends, so this has to be asked first.
static bool MatchingImagesEndInChunk(char const * datablock, size_t bytes_left)
{
	size_t used = 12;

	for (int image = 0; image < 2; image++)
	{
		size_t const image_starts = used;
		used += 16;

		for (int name = 0; name < 3; name++)
		{
			int const length = (used < bytes_left) ? NameLengthInChunk(datablock + used, bytes_left - used) : -1;

			if (length < 0)
			{
				return false;
			}

			used += (size_t)length + 1;
		}

		used = image_starts + ((used - image_starts + 3) & ~(size_t)3);
	}

	return true;
}

// Matching_Images_Chunk::Matching_Images_Chunk: Reads the chunk from its bytes: two spare numbers, the flags (the low byte only), the count of pairs, then the pairs. The count is measured against the bytes left (ReadListCount), and a pair is read only while the smallest possible one still fits and its six names end inside the chunk; else the level is refused and the list stops there.
Matching_Images_Chunk::Matching_Images_Chunk(Chunk_With_Children * parent, char const * datablock, size_t size)
: Chunk(parent,"MATCHIMG")
, flags ((MICFlags)(*(int *)(datablock+8) & MICF_MASK))
{
	char const * const datastart = datablock;
	size_t const smallest_match = 52;   // three numbers, and two images of at least 20 bytes each

	spares[0] = *(int *)datablock;
	spares[1] = *(int *)(datablock+4);

	datablock += 12;

	int listsize = ReadListCount(datastart, datablock, size, smallest_match);

	for (;listsize; --listsize)
	{
		// names can be longer than the smallest, so they can use up the room that the count was measured against
		if ((size_t)(datablock - datastart) + smallest_match > size)
		{
			RefuseTheLevelFor(0, "a set of matching images (MATCHIMG)", datablock, "runs past the end of its chunk");
			break;
		}

		if (!MatchingImagesEndInChunk(datablock, size - (size_t)(datablock - datastart)))
		{
			RefuseTheLevelFor(0, "a set of matching images (MATCHIMG)", datablock, "runs past the end of its chunk");
			break;
		}

		mlist.add_entry_end(datablock);
		StepInChunk(datastart, size, datablock, mlist.last_entry().Size());
	}
}

// Matching_Images_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Matching_Images_Chunk::size_chunk()
{
	chunk_size = 28; // 2dw spares, 1dw flags, 1dw list size, 12b header

	for (LIF<MatchingImages> mlit(&mlist); !mlit.done(); mlit.next())
	{
		chunk_size += mlit().Size();
	}

	return chunk_size;
}

// Matching_Images_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Matching_Images_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*(int *) data_start = chunk_size;
	data_start += 4;

	*(int *)data_start = spares[0];
	*(int *)(data_start+4) = spares[1];
	*(int *)(data_start+8) = flags;

	*(int *)(data_start+12) = mlist.size();

	data_start += 16;

	for (LIF<MatchingImages> mlit(&mlist); !mlit.done(); mlit.next())
	{
		mlit().WriteData(data_start);
		data_start += mlit().Size();
	}
}

// Matching_Images_Chunk::GetLoadImage: Gives the image to load in place of _insteadof: the first pair whose replaced image is the same as _insteadof gives its image to load, and _insteadof itself comes back when no pair has it.
ImageDescriptor const & Matching_Images_Chunk::GetLoadImage(ImageDescriptor const & _insteadof)
{
	for (LIF<MatchingImages> mlit(&mlist); !mlit.done(); mlit.next())
	{
		if (_insteadof == mlit().insteadof) return mlit().load;
	}
	return _insteadof;
}

// Bitmap MD5 Chunk
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("BMPMD5ID",Bitmap_MD5_Chunk,28)

Bitmap_MD5_Chunk::Bitmap_MD5_Chunk(Chunk_With_Children * parent, char const * datablock, size_t const chunk_bytes)
: Chunk(parent,"BMPMD5ID"), spare(*(int *)datablock), flags((BMPMD5_Flags)(*(int *)(datablock+4) & BMD5F_MASK)), version_num(*(int *)(datablock+8))
{
	char const * const chunk_start = datablock;
	memcpy(md5_val, datablock+12, 16);
	datablock += 28;

	size_t length = 0;
	// each name and its zero byte, with nothing to bring them to a multiple of 4
	bmpname = CopyNameFromChunk(chunk_start, chunk_bytes, datablock, &length);
	StepInChunk(chunk_start, chunk_bytes, datablock, length + 1);

	rifname = CopyNameFromChunk(chunk_start, chunk_bytes, datablock, &length);
	StepInChunk(chunk_start, chunk_bytes, datablock, length + 1);

	shapename = CopyNameFromChunk(chunk_start, chunk_bytes, datablock);
}

// Bitmap_MD5_Chunk::~Bitmap_MD5_Chunk: Frees the three names.
Bitmap_MD5_Chunk::~Bitmap_MD5_Chunk()
{
	delete[] bmpname;
	delete[] rifname;
	delete[] shapename;
}

// Bitmap_MD5_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Bitmap_MD5_Chunk::fill_data_block(char * datastart)
{
	strncpy (datastart, identifier, 8);
	datastart += 8;
	*((int *) datastart) = chunk_size;
	datastart += 4;

	*(int *)datastart = spare;
	*(int *)(datastart+4) = flags;
	*(int *)(datastart+8) = version_num;
	memcpy(datastart+12,md5_val,16);
	datastart += 28;
	strcpy(datastart,bmpname ? bmpname : "");
	datastart += strlen(datastart)+1;
	strcpy(datastart,rifname ? rifname : "");
	datastart += strlen(datastart)+1;
	strcpy(datastart,shapename ? shapename : "");
}

// Bitmap_MD5_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Bitmap_MD5_Chunk::size_chunk()
{
	return chunk_size =	12+28
		+(bmpname ? strlen(bmpname) : 0)
		+(rifname ? strlen(rifname) : 0)
		+(shapename ? strlen(shapename) : 0)
		+3 +3&~3;
}
