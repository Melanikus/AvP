// AvP port by Barry Duncan.
// Modified 2026-12-06 for the AvP port:
//   a sub-shape's animation (a fragment's, a morph frame's or a skin's) is set up from the sub-shape as what it is, a chunk with children,
//   never cast to a whole shape, which it isn't
//   a shape's name is added up as an unsigned number, so even a name long enough to run over gives a defined result
//   a file whose shapes, copied once for each object that uses them, would take more memory than one level may have is refused as
//   it's loaded (ShapeCopyBytes)
//   a shape's fragment type is found by its name in a set sorted by name, not by walking the list of all the level's types
//   a named shape is found by its name in a set sorted by name, not by walking a list of every name whose letters add up the same
// Modified 2026-11-17 for the AvP port:
//   a level with no list of pictures (no BMPNAMES) has no list of picture numbers to look in: each of its textured polygons is made a line, as one whose picture can't be had
//   the level editor's count of missing pictures (R_SetEditorCountMissingPictures): each of the level's own pictures that can't be loaded is named in the log and counted, with the
//   polygons made lines for it. The game never sets it
// Modified 2026-11-14 for the AvP port:
//   every value the level's scale multiplies is held to the bound it has at a scale of 1 (level_scale.h)
// Modified 2026-11-14 for the AvP port:
//   a level file can be loaded on a "try" path (try_load_rif), which gives a refused file back as INVALID_RIFFHANDLE with nothing
//   shown, for the map editor; load_rif, the game's, still shows its message and stops the game at the same place
// Modified 2026-11-06 for the AvP port:
//   can give a shape's name from its position, for the NORMAL LINES view's log
// Modified 2026-11-03 for the AvP port:
//   the "Error loading" message is built in text that grows as needed, instead of a fixed 200-byte box;
//   text is copied using its exact measured length, so it always fits
//   a shape stored in a level as a raw copy of memory is no longer read, because nothing could check it
//   an animated shape with no merge data no longer crashes; an alternate skin only shares an animation that fits it
//   is_textured moved to chunk_type.cpp, because the checks made as a level is read need it too
//   a shape stays still if a frame of its texture animation names a picture that isn't real
//   the list of a level's image numbers is freed the way it was made
//   a level file can only ask for so many pictures
// Modified 2026-11-04 for the AvP port:
//   a shape records how long each of its texture coordinate lists is
// Modified 2026-11-08 for the AvP port:
//   a shape stays still if a frame of its texture animation has a place on its picture too far out to work out in 16.16 (#97). See
//   texture_animation.h
// Modified 2026-11-14 for the AvP port:
//   an animated shape's radius is worked out from squares that are fractions, as whole numbers can't hold them
//   an outside shape or a skin with no name isn't put on the list of named shapes
// Modified 2026-12-01 for the AvP port:
//   ShapeMissing_Say: a shape the game asks for by name that no loaded file holds is said in the log, once for each name

#include <stdlib.h>
#include <map>
#include <set>
#include <string>
#include <avp_string.hpp>

#include "list_tem.hpp"
#include "chunk_load.hpp"
#include "level_scale.h"
#include "texture_animation.h"
#include "oechunk.h"
#include "strategy_def.h"
//#include "bh_types.h"
#include "chunk_shape.hpp"
#include "environment_chunk.hpp"
#include "chunk_object.hpp"
#include "chunk_palette.hpp"
#include "bitmap_names.hpp"
#include "chunk_light.hpp"
#include "chunk_textures.h"
#include "chunk_sprites.hpp"
#include "chunk_gsprites.hpp"
#include "animation_chunk.hpp"
#include "chunk_fragments.hpp"
#include "jsndsup.h"
#include "level_file_name.h"   // LevelFileName_ForTheLog: a name from the file, safe for the log
#include "mempool.h"
#include "logstring.h"
#include "surface_tangent.h"
#include "surface_normals.h"   // SurfacePolygon, for ShapeCopyBytes (added 2026-12-06 for the AvP port)
#include <math.h>
// for log file
void SetupAnimatedTextures(Shape_Chunk *sc, SHAPEHEADER *shp, Animation_Chunk *ac, Shape_Merge_Data_Chunk *smdc, int local_max_index, int *local_tex_index_nos);
void SetupAnimOnTriangle(SHAPEHEADER *shp, TEXANIM *ta, int poly);   // a triangle's picture animation (below)
void SetupAnimOnQuad(Shape_Chunk *sc, SHAPEHEADER *shp, TEXANIM *ta1, TEXANIM *ta2, int poly);   // a four-cornered polygon's, from two triangles' (below)


void ChangeWindowsSize(uint32_t width, uint32_t height);   // sizes the game's window (the platform's window file)

// what we need to do for now is load shapes into the mainshapelist
// and objects into the Mapheader - Map


// local_scale: the level's scale, what every place and size in it is multiplied by as it is copied (the file's environment says it).
double local_scale;

// Env_Chunk: the level's own file, the one load_rif loaded last; none until then.
File_Chunk *Env_Chunk = 0;

// current_rif_handle: the file loaded last, by load_rif or load_rif_non_env.
RIFFHANDLE current_rif_handle;

// PaletteMapTable: the level's palette's map, when the file has one; none otherwise.
unsigned char const *PaletteMapTable;

//////////////////////////////////////////////////////////
extern LOADED_SOUND const *GetSoundForMainRif(const char *wav_name);
extern char *extsounddir;   // the folder of sounds outside the game's own
extern char *sounddir;   // the game's own folder of sounds

// Shape_Fragment_Type: one named kind of the pieces a shape breaks into: the shapes that use it, and the one description they share.
struct Shape_Fragment_Type
{
	Shape_Fragment_Type(const char *);   // a kind of this name, with no shapes yet
	~Shape_Fragment_Type();   // lets its description and name go; its callers empty its list of shapes first
	void AddShape(SHAPEHEADER *);   // one more shape that uses it
	void Setup_sh_frags(Fragment_Type_Chunk *);   // makes its description from the level's chunk, once

	char *name;
	List<SHAPEHEADER *> shapelist;
	SHAPEFRAGMENTDESC *sh_fragdesc;
};

// Shape_Fragment_Type::Shape_Fragment_Type: keeps a copy of the name.
Shape_Fragment_Type::Shape_Fragment_Type(const char *_name)
{
	name = new char[strlen(_name) + 1];
	strcpy(name, _name);
	sh_fragdesc = 0;
}

// Shape_Fragment_Type::~Shape_Fragment_Type: lets the description and its sound go, and the name. Both callers (DeallocateFragments,
// DeallocateAllFragments) empty the list of shapes first, so its loop over them does not run.
Shape_Fragment_Type::~Shape_Fragment_Type()
{
	while (shapelist.size())
	{
		shapelist.first_entry()->sh_fragdesc = 0;
		delete shapelist.first_entry();
	}

	if (sh_fragdesc)
	{
#if USE_LEVEL_MEMORY_POOL

		if (sh_fragdesc->sh_fragsound)
		{
			if (sh_fragdesc->sh_fragsound->sound_loaded)
			{
				LoseSound(sh_fragdesc->sh_fragsound->sound_loaded);
			}
		}

#else

		if (sh_fragdesc->sh_frags)
		{
			DeallocateMem(sh_fragdesc->sh_frags);
		}

		if (sh_fragdesc->sh_fragsound)
		{
			if (sh_fragdesc->sh_fragsound->sound_loaded)
			{
				LoseSound(sh_fragdesc->sh_fragsound->sound_loaded);
			}

			DeallocateMem(sh_fragdesc->sh_fragsound);
		}

		DeallocateMem(sh_fragdesc);
#endif
	}

	delete[] name;
}

// Shape_Fragment_Type::AddShape: the shape joins the list, and takes the description when there is one already.
void Shape_Fragment_Type::AddShape(SHAPEHEADER *shp)
{
	shapelist.add_entry(shp);

	if (sh_fragdesc)
	{
		shp->sh_fragdesc = sh_fragdesc;
	}
}


// Shape_Fragment_Type::Setup_sh_frags: the description, made once from the level's chunk: each piece's shape, found by name (a name no
// shape has is left out), and how many of it; every shape of the kind takes it.
void Shape_Fragment_Type::Setup_sh_frags(Fragment_Type_Chunk *ftc)
{
	if (sh_fragdesc)
	{
		return;
	}

	List<Chunk *> chlist;
	ftc->lookup_child("FRGTYPSC", chlist);
	sh_fragdesc = (SHAPEFRAGMENTDESC *)PoolAllocateMem(sizeof(SHAPEFRAGMENTDESC));

	for (LIF<SHAPEHEADER *> slif(&shapelist); !slif.done(); slif.next())
	{
		slif()->sh_fragdesc = sh_fragdesc;
	}

	sh_fragdesc->sh_frags = (SHAPEFRAGMENT *)PoolAllocateMem((chlist.size() + 1) * sizeof(SHAPEFRAGMENT));
	int pos = 0;

	while (chlist.size())
	{
		Fragment_Type_Shape_Chunk *ftsc = (Fragment_Type_Shape_Chunk *)chlist.first_entry();
		int shapeindex = GetLoadedShapeMSL(ftsc->name);

		if (shapeindex != -1)
		{
			sh_fragdesc->sh_frags[pos].ShapeIndex = shapeindex;
			sh_fragdesc->sh_frags[pos].NumFrags = ftsc->num_fragments;
			sh_fragdesc->sh_frags[pos].x_offset = 0;
			sh_fragdesc->sh_frags[pos].y_offset = 0;
			sh_fragdesc->sh_frags[pos].z_offset = 0;
			pos++;
		}

		chlist.delete_first_entry();
	}

	sh_fragdesc->sh_frags[pos].ShapeIndex = -1;
	sh_fragdesc->sh_frags[pos].NumFrags = -1;
	sh_fragdesc->sh_fragsound = 0;
	Chunk *pChunk = ftc->lookup_single_child("FRGSOUND");

	if (pChunk)
	{
		Fragment_Type_Sound_Chunk *ftsoc = (Fragment_Type_Sound_Chunk *) pChunk;
		sh_fragdesc->sh_fragsound = (SHAPEFRAGMENTSOUND *)PoolAllocateMem(sizeof(SHAPEFRAGMENTSOUND));
		sh_fragdesc->sh_fragsound->sound_loaded = GetSoundForMainRif(ftsoc->wav_name);
		sh_fragdesc->sh_fragsound->inner_range = (unsigned long)ScaledSoundRangeWithin(ftsoc->inner_range, local_scale, "a sound's range, at the level's scale");
		sh_fragdesc->sh_fragsound->outer_range = (unsigned long)ScaledSoundRangeWithin(ftsoc->outer_range, local_scale, "a sound's range, at the level's scale");
		sh_fragdesc->sh_fragsound->pitch = ftsoc->pitch;
		sh_fragdesc->sh_fragsound->max_volume = ftsoc->max_volume;
	}
}

// FragList: every kind of pieces the level has.
static List<Shape_Fragment_Type *> FragList;

// The same fragment types, by name, so a name finds its type in one search. Each shape copied names its type (ApplyFragTypeToShape),
// and the level's description of each type looks it up (SetupFragmentType). Both used to walk the whole list, comparing names, so a
// level of K shapes, each naming a type of its own, took K x K / 2 steps: 131,071 shapes, the most a level's chunks allow, took 99 s,
// and 907 s with names of 128 letters, in a file of 32 MB (tests/shape_name_lookups_test.cpp). The set is in the order _stricmp gives,
// the compare the walk made, so a name finds the very type the walk found. A name never has two types: a type is only added for a
// name no type has. The list and the set change together, in the three functions that change the list. Each key is the type's own
// copy of its name, which lasts as long as the type does. (Added 2026-12-06 for the AvP port.)
struct NameOrderWithoutCase
{
	bool operator()(char const *a, char const *b) const   // one name before another, A to Z with no case
	{
		return _stricmp(a, b) < 0;
	}
};

static std::map<char const *, Shape_Fragment_Type *, NameOrderWithoutCase> fragmentTypesByName;   // see above

// ApplyFragTypeToShape: a shape that names a kind of pieces joins it, the kind made when it is new.
void ApplyFragTypeToShape(SHAPEHEADER *shp, const char *name)
{
	auto const found = fragmentTypesByName.find(name);

	if (found != fragmentTypesByName.end())
	{
		found->second->AddShape(shp);
		return;
	}

	Shape_Fragment_Type *sft = new Shape_Fragment_Type(name);
	sft->AddShape(shp);
	FragList.add_entry(sft);
	fragmentTypesByName.emplace(sft->name, sft);
}

// SetupFragmentType: the level's description of a kind of pieces, given to that kind when a shape uses it; nothing for a kind with no
// name, or one no shape names.
void SetupFragmentType(Fragment_Type_Chunk *ftc)
{
	const char *name = ftc->get_name();

	if (!name)
	{
		return;
	}

	auto const found = fragmentTypesByName.find(name);

	if (found == fragmentTypesByName.end())
	{
		return;
	}

	found->second->Setup_sh_frags(ftc);
}

// DeallocateFragments: a shape leaves its kind of pieces, and the kind goes with its last shape; a description no kind made is let go
// here.
void DeallocateFragments(SHAPEHEADER *shp, SHAPEFRAGMENTDESC *sh_fragdesc)
{
	for (LIF<Shape_Fragment_Type *> flif(&FragList); !flif.done(); flif.next())
	{
		if (flif()->sh_fragdesc == sh_fragdesc)
		{
			flif()->shapelist.delete_entry(shp);

			if (!flif()->shapelist.size())
			{
				//no more shapes use this fragment type - so deallocate it
				fragmentTypesByName.erase(flif()->name);
				delete flif();
				flif.delete_current();
			}

			return;
		}
	}

	//sh_fragdesc not generated by a fragment type so deallocate it.
#if USE_LEVEL_MEMORY_POOL

	if (sh_fragdesc->sh_fragsound)
	{
		if (sh_fragdesc->sh_fragsound->sound_loaded)
		{
			LoseSound(sh_fragdesc->sh_fragsound->sound_loaded);
		}
	}

#else

	if (sh_fragdesc->sh_frags)
	{
		DeallocateMem(sh_fragdesc->sh_frags);
	}

	if (sh_fragdesc->sh_fragsound)
	{
		if (sh_fragdesc->sh_fragsound->sound_loaded)
		{
			LoseSound(sh_fragdesc->sh_fragsound->sound_loaded);
		}

		DeallocateMem(sh_fragdesc->sh_fragsound);
	}

	DeallocateMem(sh_fragdesc);
#endif
}

// DeallocateAllFragments: every kind of pieces let go, its shapes forgotten first.
void DeallocateAllFragments()
{
	fragmentTypesByName.clear();

	while (FragList.size())
	{
		Shape_Fragment_Type *frag_type = FragList.first_entry();

		while (frag_type->shapelist.size())
		{
			frag_type->shapelist.delete_first_entry();
		}

		frag_type->sh_fragdesc = 0;
		delete frag_type;
		FragList.delete_first_entry();
	}
}

/////////////////////////////////////////
/////////////////////////////////////////
// Hold data about chunk loaded shapes //
/////////////////////////////////////////
/////////////////////////////////////////

// ShapeInMSL: one shape the level loaded into the main shape list (MSL): its place in the list, its header and its name, found by any
// of the three through tables of its own.
class ShapeInMSL
{
	private:
		void AddToHashTables();   // puts it in the tables: by its place when it has one, by its header, and by its name
		void RemoveFromHashTables();   // takes it out of the tables

#define SIM_HASH_BITS 6
#define SIM_HASH_SIZE (1<<SIM_HASH_BITS)
#define SIM_HASH_MASK (SIM_HASH_SIZE-1)

		static List<ShapeInMSL const *> hash_msl[];
		static List<ShapeInMSL const *> hash_ptr[];

		// The named shapes, sorted by name (see AddToHashTables)
		typedef std::multimap<char const *, ShapeInMSL const *, NameOrderWithoutCase> ByName;
		static ByName by_name;

		static int HashMSLFunc(int);   // a place's table, by the place
		static int HashPtrFunc(SHAPEHEADER *);   // a header's table, by its address

		int listpos;
		SHAPEHEADER *shptr;
		String name;
		BOOL in_hash_table;
		ByName::iterator name_place;   // where this one is in by_name, while it's in the tables (in_hash_table)

	public:

		// Its place in the main shape list.
		inline int Listpos() const
		{
			return listpos;
		}
		inline SHAPEHEADER *Shptr() const   // its header
		{
			return shptr;
		}
		inline char const *Name() const   // its name
		{
			return name;
		}

		static ShapeInMSL const *GetByName(char const *);   // the shape of a name, or none
		static ShapeInMSL const *GetByMSL(int);   // the shape at a place, or none
		static ShapeInMSL const *GetByPtr(SHAPEHEADER *);   // the shape of a header, or none
		static void PurgeMSLShapeList();   // forgets every shape

		ShapeInMSL();   // none
		ShapeInMSL(int _p);   // a place only
		ShapeInMSL(SHAPEHEADER *_s, char const *_n, int _p);   // a header, a name and a place
		ShapeInMSL(ShapeInMSL const &);   // a copy, not in the tables
		ShapeInMSL &operator = (ShapeInMSL const &);
		~ShapeInMSL();   // out of the tables

		BOOL operator == (ShapeInMSL const &s2) const
		{
			return (GLS_NOTINLIST == listpos && GLS_NOTINLIST == s2.listpos) ? shptr == s2.shptr : listpos == s2.listpos;
		}
		inline BOOL operator != (ShapeInMSL const &s2) const   // not == above
		{
			return ! operator == (s2);
		}
};

// ShapeInMSL::AddToHashTables: puts the shape in the table of its place (when it has one), of its header, and of its name.
void ShapeInMSL::AddToHashTables()
{
	if (GLS_NOTINLIST != listpos)
	{
		hash_msl[HashMSLFunc(listpos)].add_entry(this);
	}

	hash_ptr[HashPtrFunc(shptr)].add_entry(this);

	// The names are kept sorted, in the order _stricmp gives (NameOrderWithoutCase, as the fragment types are), so a name is found in
	// one search. They used to be in 64 lists, picked by a name's letters added up, and a name was found by walking its list with
	// _stricmp. A level file chooses its names, so it could put every one in the same list, and each name asked walked them all: every
	// copy of a placed object's shape is named after the shape's first object (copy_to_mainshapelist), and each piece of a fragment
	// type asks for its shape by name (Setup_sh_frags), so N copies and S pieces took N x S steps: 131,000 copies and 262,000 pieces,
	// the most a level's chunks allow, took 1,356 s, in a file of 26 MB (tests/shape_name_lookups_test.cpp). A name can be here more
	// than once, and the walk found the first one added that is still here; a name added again goes after the ones already here, so
	// GetByName's first one is still that one. The key is the name's own letters (String::c_str, made once and kept while the name stays
	// the same). The name only changes in operator =, which takes this one out of the tables first; name_place lets
	// RemoveFromHashTables take out this very one, never another one of the same name. (Changed 2026-12-06 for the AvP port.)
	name_place = by_name.emplace(Name(), this);
	in_hash_table = TRUE;
}

// ShapeInMSL::RemoveFromHashTables: takes it out of them again.
void ShapeInMSL::RemoveFromHashTables()
{
	if (GLS_NOTINLIST != listpos)
	{
		hash_msl[HashMSLFunc(listpos)].delete_entry(this);
	}

	hash_ptr[HashPtrFunc(shptr)].delete_entry(this);
	by_name.erase(name_place);
	in_hash_table = FALSE;
}

// hash_msl, hash_ptr: the tables by place and by header, SIM_HASH_SIZE lists each; by_name, by name.
List<ShapeInMSL const *> ShapeInMSL::hash_msl[SIM_HASH_SIZE];
List<ShapeInMSL const *> ShapeInMSL::hash_ptr[SIM_HASH_SIZE];   // see hash_msl
ShapeInMSL::ByName ShapeInMSL::by_name;   // see hash_msl

// ShapeInMSL::HashMSLFunc: a place's table: its low SIM_HASH_BITS bits.
int ShapeInMSL::HashMSLFunc(int pos)
{
	return pos & SIM_HASH_MASK;
}

// ShapeInMSL::HashPtrFunc: a header's table: its address folded down to SIM_HASH_BITS bits.
int ShapeInMSL::HashPtrFunc(SHAPEHEADER *shp)
{
	size_t p = (size_t)shp;

	while (p >= SIM_HASH_SIZE)
	{
		p = (p & SIM_HASH_MASK) ^ (p >> SIM_HASH_BITS);
	}

	return (int)p;
}

// ShapeInMSL::GetByMSL: the shape at a place in the list, or none.
ShapeInMSL const *ShapeInMSL::GetByMSL(int pos)
{
	for (LIF<ShapeInMSL const *> i(&hash_msl[HashMSLFunc(pos)]); !i.done(); i.next())
	{
		if (i()->listpos == pos)
		{
			return i();
		}
	}

	return 0;
}

// ShapeInMSL::GetByPtr: the shape of a header, or none.
ShapeInMSL const *ShapeInMSL::GetByPtr(SHAPEHEADER *shp)
{
	for (LIF<ShapeInMSL const *> i(&hash_ptr[HashPtrFunc(shp)]); !i.done(); i.next())
	{
		if (i()->shptr == shp)
		{
			return i();
		}
	}

	return 0;
}

// The first shape added of this name that is still here, or none (AddToHashTables says why it's the first)
ShapeInMSL const *ShapeInMSL::GetByName(char const *nam)
{
	ByName::const_iterator const first = by_name.lower_bound(nam);

	return (first != by_name.end() && !_stricmp(first->first, nam)) ? first->second : 0;
}

// ShapeInMSL::ShapeInMSL: no shape, at no place.
ShapeInMSL::ShapeInMSL()
	: listpos(GLS_NOTINLIST)
	, shptr(0)
	, in_hash_table(FALSE)
{
}

ShapeInMSL::ShapeInMSL(int _p)   // a place, with no header
	: listpos(_p)
	, shptr(0)
	, in_hash_table(FALSE)
{
}

ShapeInMSL::ShapeInMSL(SHAPEHEADER *_s, char const *_n, int _p)   // a header, a name and a place
	: listpos(_p)
	, shptr(_s)
	, name(_n)
	, in_hash_table(FALSE)
{
	AddToHashTables();
}

ShapeInMSL::ShapeInMSL(ShapeInMSL const &sim)   // a copy, not in the tables
	: listpos(sim.listpos)
	, shptr(sim.shptr)
	, name(sim.name)
	, in_hash_table(FALSE)
{
	if (sim.in_hash_table)
	{
		AddToHashTables();
	}
}

// ShapeInMSL::operator=: the shape copied, the tables kept right.
ShapeInMSL &ShapeInMSL::operator = (ShapeInMSL const &sim)
{
	if (&sim != this)
	{
		if (in_hash_table)
		{
			RemoveFromHashTables();
		}

		shptr = sim.shptr;
		name = sim.name;
		listpos = sim.listpos;

		if (sim.in_hash_table)
		{
			AddToHashTables();
		}
	}

	return *this;
}

// ShapeInMSL::~ShapeInMSL: takes it out of the tables.
ShapeInMSL::~ShapeInMSL()
{
	if (in_hash_table)
	{
		RemoveFromHashTables();
	}
}


// msl_shapes: every shape the level loaded into the list.
static List<ShapeInMSL *> msl_shapes;

// ShapeInMSL::PurgeMSLShapeList: empties the tables and lets every shape go.
void ShapeInMSL::PurgeMSLShapeList()
{
	for (int i = 0; i < SIM_HASH_SIZE; i++)
	{
		while (hash_msl[i].size())
		{
			hash_msl[i].delete_first_entry();
		}

		while (hash_ptr[i].size())
		{
			hash_ptr[i].delete_first_entry();
		}
	}

	by_name.clear();

	while (msl_shapes.size())
	{
		ShapeInMSL *shp_msl = msl_shapes.first_entry();
		shp_msl->in_hash_table = FALSE;
		delete shp_msl;
		msl_shapes.delete_first_entry();
	}
}
// PurgeMSLShapeList: the same, for the rest of the game.
void PurgeMSLShapeList()
{
	ShapeInMSL::PurgeMSLShapeList();
}

/////////////////////////////////////////
/////////////////////////////////////////
/////////////////////////////////////////

extern unsigned char *TextureLightingTable;   // io.cpp

/////////////////////////////////////////
// HOW MUCH A FILE'S SHAPES TAKE ONCE COPIED (added 2026-12-06 for the AvP port)
/////////////////////////////////////////

// The game draws a level from its own copy of each shape, made by copy_to_mainshapelist below, and a level gets a copy of a shape for
// every object that uses it (copy_rif_data, projload.cpp). A model's file gets one for every object too (copy_rif_data_as_hierarchy),
// and a shape no object uses is copied once. So what the copies take grows as the objects times their shapes, and a small file can
// ask for far more memory than the game has: 16,000 objects of one shape of 10,000 points, in a file of 2.9 MB, ask for 1.9 GB, and
// the game stops when its memory runs out.
//
// ShapeCopyBytes adds up the most the copies of a file's shapes can ask for, before anything is copied, and the two loaders below
// refuse a file whose total is more than MostShapeCopyBytesForALevel (chunk.hpp). It follows the copy code step by step. Where a step
// may or may not be taken, it's counted as taken: a shape copied once in a level (an outside shape) is counted once for each of its
// objects, as a model's file copies it; a polygon whose picture is missing still gets its texture coordinates; a morph's sub-shape
// that no frame names is still copied; a shape's polygons are counted before any pairs are merged into one. So the total is never less
// than what the copies ask for. Every sum and product stops at the largest number there is (BytesPlus and BytesTimes, chunk_load.hpp),
// so the total never comes back round to a small one.
//
// It takes a time that grows only as the file does: each shape is counted once, then taken once for each object that uses it.

// A count from the file. One below 0 is never real, and no copy can be made from it, so it counts as more than can be held.
static unsigned long long CountFromFile(int count)
{
	return count < 0 ? ULLONG_MAX : (unsigned long long)count;
}

// What the game's lists of its shapes take for each shape copied, beside the shape: its place in the main list of shapes, which grows
// in blocks and is copied as it grows, and its number in the file's own list of the shapes it made (h->shape_nums)
static unsigned long long const ListPlaceBytes = 64;

// And for each shape the game can find by its name: an entry in the list of named shapes (ShapeInMSL, which joins two lists of its own),
// besides its own copy of the name
static unsigned long long const NamedShapeBytes = 128;

// A shape found by this name: the entry, and the name's letters with the 0 after them. No name, no entry.
static unsigned long long NamedShapeCopyBytes(char const *name)
{
	return name ? BytesPlus(NamedShapeBytes, BytesPlus(strlen(name), 1)) : 0;
}

// What copy_to_shapeheader asks for, at most, for one copy of this shape, or sub-shape: its header and lists, its texture animation
// (SetupAnimatedTextures) and its animation (SetupAnimatingShape), and its place in the game's lists
static unsigned long long ShapeHeaderCopyBytes(ChunkShape const &shape, Chunk_With_Children *shape_chunk)
{
	unsigned long long const pointer = sizeof(void *);
	unsigned long long const points = CountFromFile(shape.num_verts);
	unsigned long long const polygons = CountFromFile(shape.num_polys);

	// The header, its three lists of lists, its six instructions, and its place in the game's lists
	unsigned long long bytes = sizeof(SHAPEHEADER) + 3 * pointer + 6 * sizeof(SHAPEINSTR) + ListPlaceBytes;

	// Each point and its normal, three numbers each
	bytes = BytesPlus(bytes, BytesTimes(points, 2 * 3 * sizeof(int)));

	// Each polygon: its normal, its place in the list of items, its item of 9 numbers, and its surface tangent
	bytes = BytesPlus(bytes, BytesTimes(polygons, 3 * sizeof(int) + pointer + 9 * sizeof(int) + sizeof(SurfaceTangent)));

	// Each list of texture coordinates: where the copy of it is, and how long it is
	bytes = BytesPlus(bytes, BytesTimes(CountFromFile(shape.num_uvs), pointer + sizeof(int)));

	// The names of the shape's own texture files: where each one is, one more to end the list, and each name
	if (shape.num_texfiles != 0)
	{
		bytes = BytesPlus(bytes, BytesTimes(BytesPlus(CountFromFile(shape.num_texfiles), 1), pointer));

		for (int i = 0; i < shape.num_texfiles; i++)
		{
			bytes = BytesPlus(bytes, shape.texture_fns[i] ? strlen(shape.texture_fns[i]) + 1 : 1);
		}
	}

	// A textured polygon gets its own copy of its texture coordinates, two numbers for each corner, even when it shares its list with
	// another. A list has at most 4 corners (ChunkUV_List), and two polygons merged into one get a list of 4.
	unsigned long long const mostCorners = sizeof(ChunkUV_List::vert) / sizeof(ChunkUV);

	for (int i = 0; i < shape.num_polys; i++)
	{
		if (is_textured(shape.poly_list[i].engine_type) && !(shape.poly_list[i].colour & 0x8000))
		{
			bytes = BytesPlus(bytes, mostCorners * 2 * sizeof(int));
		}
	}

	// Texture animation (SetupAnimOnTriangle, SetupAnimOnQuad): for each animated polygon, a list of its sequences with one place more at
	// each end, and for each sequence its header and its frames, one more than it has, each with its coordinates: at most 4 corners of
	// two numbers
	Animation_Chunk const *const animation = shape_chunk->lookup_single_child_of_kind<Animation_Chunk>("TEXTANIM");

	if (animation)
	{
		for (int i = 0; i < animation->NumPolys; i++)
		{
			TEXANIM const *const polygon = animation->AnimList[i];

			if (!polygon)
			{
				continue;
			}

			bytes = BytesPlus(bytes, BytesTimes(BytesPlus(CountFromFile(polygon->NumSeq), 2), pointer));

			for (int s = 0; s < polygon->NumSeq; s++)
			{
				FrameList const *const sequence = polygon->Seq[s];

				if (!sequence)
				{
					continue;
				}

				unsigned long long const frames = BytesPlus(CountFromFile(sequence->NumFrames), 1);
				bytes = BytesPlus(bytes, BytesPlus(sizeof(txanimheader), BytesTimes(frames, sizeof(txanimframe) + 4 * 2 * sizeof(int))));
			}
		}
	}

	// Animation (SetupAnimatingShape): a header, and a place for each sequence up to the highest number. For each sequence with frames,
	// the normals of its points, and its frames, each with its points and a normal for each of the shape's polygons.
	List<Chunk *> sequences;
	shape_chunk->lookup_child("ANIMSEQU", sequences);

	if (sequences.size())
	{
		long long places = 0;
		bytes = BytesPlus(bytes, sizeof(shapeanimationheader));

		for (LIF<Chunk *> each(&sequences); !each.done(); each.next())
		{
			Anim_Shape_Sequence_Chunk const *const chunk = dynamic_cast<Anim_Shape_Sequence_Chunk const *>(each());

			if (!chunk)
			{
				continue;
			}

			ChunkAnimSequence const &sequence = chunk->sequence_data;
			long long const place = (long long)sequence.SequenceNum + 1;

			if (place > places)
			{
				places = place;
			}

			if (sequence.NumFrames == 0)
			{
				continue;
			}

			bytes = BytesPlus(bytes, BytesTimes(CountFromFile(sequence.num_verts), sizeof(VECTORCH)));
			bytes = BytesPlus(bytes, BytesTimes(CountFromFile(sequence.NumFrames), sizeof(shapeanimationframe)));

			for (int f = 0; f < sequence.NumFrames; f++)
			{
				ChunkAnimFrame const *const frame = sequence.Frames[f];

				if (frame)
				{
					bytes = BytesPlus(bytes, BytesTimes(BytesPlus(CountFromFile(frame->num_verts), polygons), sizeof(VECTORCH)));
				}
			}
		}

		bytes = BytesPlus(bytes, BytesTimes((unsigned long long)places, sizeof(shapeanimationsequence)));
	}

	return bytes;
}

// Every sub-shape (SUBSHAPE) this chunk holds, a copy each. With a name, as a skin has, each is found by it too.
static unsigned long long SubShapesCopyBytes(Chunk_With_Children *holder, bool named)
{
	unsigned long long bytes = 0;
	List<Chunk *> found;
	holder->lookup_child("SUBSHAPE", found);

	for (LIF<Chunk *> each(&found); !each.done(); each.next())
	{
		Shape_Sub_Shape_Chunk *const subShape = dynamic_cast<Shape_Sub_Shape_Chunk *>(each());

		if (subShape)
		{
			bytes = BytesPlus(bytes, ShapeHeaderCopyBytes(subShape->shape_data, subShape));

			if (named)
			{
				bytes = BytesPlus(bytes, NamedShapeCopyBytes(subShape->get_shape_name()));
			}
		}
	}

	return bytes;
}

// What one copy_to_mainshapelist of this shape asks for, at most: the shape itself, found by its name (an outside shape's own, or its
// object's); its skins (ASALTTEX), when it's animated; its pieces (SHPFRAGS), unless they're of a fragment type, which the game makes
// once for each type's name; its morph's sub-shapes and frames (SHPMORPH). Then what a level's own shape gets once it's copied: the
// list of its polygons' facts (SurfaceNormals_PrepareShape, projload.cpp).
static unsigned long long OneCopyBytes(Shape_Chunk *shape)
{
	unsigned long long bytes = ShapeHeaderCopyBytes(shape->shape_data, shape);

	Shape_External_File_Chunk *const outside = shape->lookup_single_child_of_kind<Shape_External_File_Chunk>("SHPEXTFL");
	bytes = BytesPlus(bytes, outside ? NamedShapeCopyBytes(outside->get_shape_name()) : NamedShapeBytes + sizeof(ChunkObject::o_name));

	bytes = BytesPlus(bytes, BytesTimes(CountFromFile(shape->shape_data.num_polys), sizeof(SurfacePolygon)));

	if (shape->count_children("ANIMSEQU"))
	{
		Chunk_With_Children *const skins = shape->lookup_single_child_of_kind<Anim_Shape_Alternate_Texturing_Chunk>("ASALTTEX");

		if (skins)
		{
			bytes = BytesPlus(bytes, SubShapesCopyBytes(skins, true));
		}
	}

	Shape_Fragments_Chunk *const pieces = shape->lookup_single_child_of_kind<Shape_Fragments_Chunk>("SHPFRAGS");

	if (pieces && !pieces->lookup_single_child("SHPFRGTP"))
	{
		unsigned long long const count = pieces->count_children("SUBSHAPE");

		if (count)
		{
			bytes = BytesPlus(bytes, sizeof(SHAPEFRAGMENTDESC) + sizeof(SHAPEFRAGMENTSOUND));
			bytes = BytesPlus(bytes, BytesTimes(BytesPlus(count, 1), sizeof(SHAPEFRAGMENT)));
			bytes = BytesPlus(bytes, SubShapesCopyBytes(pieces, false));
		}
	}

	Shape_Morphing_Data_Chunk *const morph = shape->lookup_single_child_of_kind<Shape_Morphing_Data_Chunk>("SHPMORPH");

	if (morph)
	{
		bytes = BytesPlus(bytes, SubShapesCopyBytes(morph, false));

		Shape_Morphing_Frame_Data_Chunk *const frames = morph->lookup_single_child_of_kind<Shape_Morphing_Frame_Data_Chunk>("FRMMORPH");

		if (frames && frames->anim_frames.size())
		{
			bytes = BytesPlus(bytes, sizeof(MORPHCTRL) + sizeof(MORPHHEADER));
			bytes = BytesPlus(bytes, BytesTimes(CountFromFile(frames->anim_frames.size()), sizeof(MORPHFRAME)));
		}
	}

	return bytes;
}

// An object's baked colours (set_up_baked_colours, projload.cpp): a list with a place for each of its shape's points, or each colour
// if there are more, for whichever of its sets of colours the game lights the level with. The biggest of them is counted.
static unsigned long long BakedColourBytes(Object_Chunk *object, int shapePoints)
{
	unsigned long long most = 0;
	List<Chunk *> found;
	object->lookup_child("SHPVTINT", found);

	for (LIF<Chunk *> each(&found); !each.done(); each.next())
	{
		Shape_Vertex_Intensities_Chunk const *const colours = dynamic_cast<Shape_Vertex_Intensities_Chunk const *>(each());

		if (colours)
		{
			unsigned long long const bytes = BytesTimes(CountFromFile(colours->colour_places_for_shape(shapePoints)), sizeof(EXTRAITEMDATA));

			if (bytes > most)
			{
				most = bytes;
			}
		}
	}

	return most;
}

// ShapeCopyBytes: how much memory the file's shapes would take, copied once for each object that uses them (see above).
unsigned long long ShapeCopyBytes(File_Chunk *file)
{
	unsigned long long total = 0;
	List<Shape_Chunk *> shapes;
	file->list_shapes(&shapes);

	for (LIF<Shape_Chunk *> each(&shapes); !each.done(); each.next())
	{
		Shape_Chunk *const shape = each();
		List<Object_Chunk *> const &objects = shape->list_assoc_objs();
		unsigned long long const copies = objects.size() ? (unsigned long long)objects.size() : 1;

		total = BytesPlus(total, BytesTimes(copies, OneCopyBytes(shape)));

		for (CLIF<Object_Chunk *> object(&objects); !object.done(); object.next())
		{
			total = BytesPlus(total, BakedColourBytes(object(), shape->shape_data.num_verts));
		}
	}

	return total;
}

// A file whose shapes would take more memory once copied than one level may have is refused, as the loader refuses any other: its
// log says why, and it's given back as refused. One already refused is left as it is. (Added 2026-12-06 for the AvP port.)
static void RefuseIfTheShapesTakeTooMuch(File_Chunk *file)
{
	if (file->error_code == 0)
	{
		CheckShapeCopyBytes(file, ShapeCopyBytes(file));
	}
}


/////////////////////////////////////////
// Functions which operate on RIFFHANDLEs
/////////////////////////////////////////

// Loads a rif file into memory. A file the loader refuses is given back as INVALID_RIFFHANDLE, and nothing is shown: this is the
// "try" path, for the map editor, which tells the mapper why itself. (Added 2026-11-14 for the AvP port: it's what
// load_rif did, up to its message.)
RIFFHANDLE try_load_rif(const char *fname)
{
	File_Chunk *fc = new File_Chunk(fname);
	RefuseIfTheShapesTakeTooMuch(fc);

	if (fc->error_code != 0)
	{
		delete fc;
#if OUTPUT_LOG
		CL_LogFile.lprintf("FAILED TO LOAD RIF: %s\n", fname);
#endif
		return INVALID_RIFFHANDLE;
	}

#if OUTPUT_LOG
	CL_LogFile.lprintf("Successfully Loaded RIF: %s\n", fname);
#endif
	RIFFHANDLE h = current_rif_handle = new _RifHandle;
	h->fc = Env_Chunk = fc;
	Chunk *pChunk = fc->lookup_single_child("REBENVDT");  // Environment_Data_Chunk

	if (pChunk)
	{
		h->envd = (Environment_Data_Chunk *)pChunk;
	}

	return h;
}

// The game's own way to load a rif file into memory: a file the loader refuses shows its message, and stops the game, as it always has
RIFFHANDLE load_rif(const char *fname)
{
	RIFFHANDLE const h = try_load_rif(fname);

	if (h == INVALID_RIFFHANDLE)
	{
		// fname can be a long custom level path: no fixed-size buffer
		std::string message = std::string("Error loading ") + fname;
		ChangeWindowsSize(1, 1);
		avp_MessageBox(message.c_str(), MB_OK + MB_SYSTEMMODAL);
		avp_exit(0x111);
		return INVALID_RIFFHANDLE;
	}

	return h;
}

// load_rif_non_env: see chunk_load.h.
RIFFHANDLE load_rif_non_env(const char *fname)
{
	File_Chunk *fc = new File_Chunk(fname);
	RefuseIfTheShapesTakeTooMuch(fc);

	if (fc->error_code != 0)
	{
		delete fc;
#if OUTPUT_LOG
		CL_LogFile.lprintf("FAILED TO LOAD RIF: %s\n", fname);
#endif
		// no fixed-size buffer: a name's length shouldn't be able to matter here
		std::string message = std::string("Error loading ") + fname;
		ChangeWindowsSize(1, 1);
		avp_MessageBox(message.c_str(), MB_OK + MB_SYSTEMMODAL);
		avp_exit(0x111);
		return INVALID_RIFFHANDLE;
	}

#if OUTPUT_LOG
	CL_LogFile.lprintf("Successfully Loaded RIF: %s\n", fname);
#endif
	RIFFHANDLE h = current_rif_handle = new _RifHandle;
	h->fc = fc;
	Chunk *pChunk = fc->lookup_single_child("REBENVDT");

	if (pChunk)
	{
		h->envd = (Environment_Data_Chunk *)pChunk;
	}

	return h;
}


// deallocate the shapes, unload the rif, close the handle
void undo_rif_load(RIFFHANDLE h)
{
	deallocate_loaded_shapes(h);
	unload_rif(h);
	close_rif_handle(h);
}

// deallocate the shapes copied from the rif
void deallocate_loaded_shapes(RIFFHANDLE h)
{
	// because the SHAPEHEADER is calloced, we can
	// just delete the arrays we want
	LIF<ShapeInMSL *> msl_shape_lif(&msl_shapes);

	while (h->shape_nums.size())
	{
#if !StandardShapeLanguage
#error Must have standard shape language
#endif
		int list_pos = h->shape_nums.first_entry();
		h->shape_nums.delete_first_entry();
		DeallocateLoadedShapeheader(mainshapelist[list_pos]);
		FreeMSLPos(list_pos);

		for (msl_shape_lif.restart(); !msl_shape_lif.done(); msl_shape_lif.next())
		{
			if (list_pos == msl_shape_lif()->Listpos())
			{
				delete msl_shape_lif();
				msl_shape_lif.delete_current();
				break;
			}
		}
	}

	// ?????????? FIXME
	if (Map[0].MapType6Objects)
	{
		DeallocateMem(Map[0].MapType6Objects);
		Map[0].MapType6Objects = 0;
	}
}

// unloads the rif but keeps the handle and associated copied shapes
void unload_rif(RIFFHANDLE h)
{
	if (h->fc)
	{
		if (h->fc == Env_Chunk)
		{
			Env_Chunk = 0;
		}

		delete h->fc;
		h->fc = 0;
	}

	h->envd = 0;
	h->palparent = 0;
	h->max_index = 0;
	delete[] h->tex_index_nos;
	h->tex_index_nos = 0;
}

// close the handle - performs tidying up and memory deallocation
void close_rif_handle(RIFFHANDLE h)
{
	delete h;
}


//////////////////////////////////////////////////////////

// The most pictures one level file can ask for. Each one costs a search through all the textures the game has so far, then a try at opening a file,
// and it costs that even when there's no such file. A file can hold a list of names for each of its outside shapes, with up to 65,535 names in each,
// so without a limit a small file could keep the game busy for as long as it liked, and fill the log, before the level even starts. All of a file's
// lists count together. The most any of the game's 86 files holds is 439, in all its lists, so this leaves plenty of room for a real level.
static int const kMostPicturesOneFileCanAskFor = 4096;

// The level editor's MISSING PICTURES (R_SetEditorCountMissingPictures, renderer.h; 2026-11-17: a map someone gives you very likely lacks some of
// its pictures): a picture that can't be loaded (no file, a refused name) leaves its number unknown, so its polygons become lines (I_Polyline, the conversion below); with this on,
// each such name is said in the log once and counted once, however many of the level's lists name it, and the names past the limit are counted apart (the log says once that
// there are too many), with those polygons and whether the level has no list of pictures at all, for the editor to tell the mapper. The game never sets it.
bool EditorCountsMissingPictures = false;
int EditorPicturesMissing = 0;   // names that could not be loaded, each once
int EditorPicturesPastLimit = 0;   // names past the limit
int EditorPolygonsWithoutPicture = 0;   // polygons drawn as lines for it
bool EditorNoPictureList = false;   // the level has no list of pictures at all

// True while the LEVEL's own pictures and shapes load: from its load_rif_bitmaps (the one with CCF_ENVIRONMENT: copy_rif_data's) to the next RIF's. The game loads other RIFs
// around it (the characters', the HUD's), whose pictures are not the level's.
static bool editorCountingLevel = false;
static bool editorLevelCounted = false;   // the level's pictures were counted once already

// The missing names said so far, in small letters (Windows' file names don't tell the two apart): at most the limit's 4096
static std::set<std::string> editorMissingNames;

// R_SetEditorCountMissingPictures: the level editor turns the counting on (every count starting again from none) or off.
void R_SetEditorCountMissingPictures(bool on)
{
	EditorCountsMissingPictures = on;
	editorCountingLevel = editorCountingLevel && on;

	if (on)
	{
		EditorPicturesMissing = 0;
		EditorPicturesPastLimit = 0;
		EditorPolygonsWithoutPicture = 0;
		EditorNoPictureList = false;
		editorCountingLevel = false;
		editorLevelCounted = false;
		editorMissingNames.clear();
	}
}

// R_EditorMissingPictures: the counts, each only when asked for.
void R_EditorMissingPictures(int *picturesMissing, int *polygonsWithoutPicture, bool *noPictureList, int *picturesPastLimit)
{
	if (picturesMissing) *picturesMissing = EditorPicturesMissing;
	if (polygonsWithoutPicture) *polygonsWithoutPicture = EditorPolygonsWithoutPicture;
	if (noPictureList) *noPictureList = EditorNoPictureList;
	if (picturesPastLimit) *picturesPastLimit = EditorPicturesPastLimit;
}

// Asks for a picture that a level file names. Past the limit it's treated as a picture that couldn't be loaded, which a level already has to cope with,
// because any picture can turn out to be missing.
static texID_t LoadPictureItNames(RIFFHANDLE h, char const * name, BMPN_Flags flags)
{
	if (h->pictures_asked_for >= kMostPicturesOneFileCanAskFor)
	{
		if (!h->said_too_many_pictures)
		{
			LogErrorStringC("This level file names too many pictures, so the rest of them aren't loaded");
			h->said_too_many_pictures = true;
		}

		if (editorCountingLevel)
		{
			EditorPicturesPastLimit++;
		}

		return GEI_NOTLOADED;
	}

	h->pictures_asked_for++;

	texID_t const got = load_rif_bitmap(name, flags);

	if (got == GEI_NOTLOADED && editorCountingLevel)
	{
		std::string key(name ? name : "");

		for (char &letter : key)
		{
			letter = (letter >= 'A' && letter <= 'Z') ? (char)(letter - 'A' + 'a') : letter;
		}

		if (editorMissingNames.insert(key).second)
		{
			char safeName[64];

			EditorPicturesMissing++;
			LevelFileName_ForTheLog(name, safeName, sizeof(safeName));
			LogErrorStringC((std::string("the level names a picture that could not be loaded (its polygons are drawn as lines): ") + safeName).c_str());
		}
	}

	return got;
}

// Not static, only so that tests/level_pictures_test.cpp can reach it
void setup_tex_conv_array(
    int &max_indices,
    int *&conv_array,
    RIFFHANDLE h,
    Chunk_With_Children *tmpshp
)
{
	String rif_name;
	max_indices = h->max_index;
	conv_array = h->tex_index_nos;
	// find out if its come from elsewhere!!!!!!!
	// Doo Dee Doo Doh
	// Just come back from the pub - sorry
	Chunk *pChunk = tmpshp->lookup_single_child("SHPEXTFL");
	Shape_External_File_Chunk *seflc = 0;
	Bitmap_List_Store_Chunk *blsc = 0;

	if (pChunk)
	{
		seflc = (Shape_External_File_Chunk *)pChunk;
		pChunk = seflc->lookup_single_child("BMPLSTST");

		if (pChunk)
		{
			blsc = (Bitmap_List_Store_Chunk *) pChunk;
		}

		pChunk = seflc->lookup_single_child("RIFFNAME");

		if (pChunk)
		{
			rif_name = ((RIF_Name_Chunk *)pChunk)->rif_name;
		}
	}

	if (blsc)
	{
		// load in the textures from the shape
		max_indices = 0;
		LIF<BMP_Name> bns(&blsc->bmps);

		for (; !bns.done(); bns.next())
		{
			max_indices = max(bns().index, max_indices);
		}

		conv_array = new int [max_indices + 1];

		for (int i = 0; i <= max_indices; i++)
		{
			conv_array[i] = -1;
		}

		if (Env_Chunk == 0)
		{
			Env_Chunk = h->fc;
		}

		// JH 17-2-97 -- image loaders have changed to avoid loading the same image twice
		for (bns.restart() ; !bns.done(); bns.next())
		{
			if (!(bns().flags & ChunkBMPFlag_NotInPC))
			{
				String tex;

				if (bns().flags & ChunkBMPFlag_IFF)
				{
					tex = bns().filename;
				}
				else
				{
					tex = rif_name;
					tex += "/";
					tex += bns().filename;
				}

				texID_t imgnum = LoadPictureItNames(h, tex, bns().flags);

				if (GEI_NOTLOADED != imgnum)
				{
					conv_array[bns().index] = imgnum;
				}
			}
		}
	}
}

// CopyShapeAnimationHeader: a copied shape shares the animation of the shape it is copied from (counted as one more user), and starts on
// a sequence that has frames.
void CopyShapeAnimationHeader(SHAPEHEADER *shpfrom, SHAPEHEADER *shpto)
{
	GLOBALASSERT(shpfrom->numitems == shpto->numitems);
	GLOBALASSERT(shpfrom->animation_header);
	shpto->animation_header = shpfrom->animation_header;
	shpto->animation_header->num_shapes_using_this++;
	//find a sequence which has some frames;
	shapeanimationsequence *sas = 0;

	for (int i = 0; i < shpto->animation_header->num_sequences; i++)
	{
		sas = &shpto->animation_header->anim_sequences[i];

		if (sas->num_frames)
		{
			break;
		}
	}

	//copy the pointers for the first frame of this sequence
#if !USE_LEVEL_MEMORY_POOL
	DeallocateMem(shpto->points[0]);
	DeallocateMem(shpto->sh_normals[0]);
	DeallocateMem(shpto->sh_vnormals[0]);
#endif
	shpto->points[0] = sas->anim_frames[0].vertices;
	shpto->sh_normals[0] = sas->anim_frames[0].item_normals;
	shpto->sh_vnormals[0] = sas->vertex_normals;
}

// copies shape to main shape list
CTM_ReturnType copy_to_mainshapelist(RIFFHANDLE h, Shape_Chunk *tmpshp, int flags, const ChunkObject *object)
{
	int local_max_index;
	int *local_tex_index_nos;
	int list_pos = GetMSLPos();
	int main_shape_num = list_pos;
	int start_shape_no = list_pos;
	String rif_name;
	setup_tex_conv_array(local_max_index, local_tex_index_nos, h, tmpshp);
	copy_to_shapeheader(
	    h,
	    tmpshp->shape_data,
	    mainshapelist[list_pos],
	    tmpshp,
	    flags,
	    local_max_index,
	    local_tex_index_nos,
	    list_pos,
	    object
	);

	Shape_External_File_Chunk *seflc = 0;
	Chunk *pChunk = tmpshp->lookup_single_child("SHPEXTFL");

	if (pChunk)
	{
		seflc = (Shape_External_File_Chunk *)pChunk;
		char const * const shape_name = seflc->get_shape_name();

		// An outside shape keeps its name in an object name chunk or a level name chunk, and one with neither has no name to be found
		// by, so it isn't put on the list of named shapes. (Added 2026-11-14 for the AvP port.)
		if (shape_name)
		{
			rif_name = shape_name;
			msl_shapes.add_entry(new ShapeInMSL(mainshapelist[list_pos], rif_name, list_pos));
		}
	}
	else
	{
		List<Object_Chunk *> const &oblist = tmpshp->list_assoc_objs();

		if (oblist.size())
		{
			Object_Chunk *oc = oblist.first_entry();

			if (oc->get_header()->flags & OBJECT_FLAG_PLACED_OBJECT)
			{
				msl_shapes.add_entry(new ShapeInMSL(mainshapelist[list_pos], oc->object_data.o_name, list_pos));
			}
		}
	}

	post_process_shape(mainshapelist[list_pos]);
	h->shape_nums.add_entry(list_pos);

	if (tmpshp->count_children("ANIMSEQU"))
	{
		// look for alternate texture mappings
		pChunk = tmpshp->lookup_single_child("ASALTTEX");

		if (pChunk)
		{
			List<Chunk *> chlst;
			((Chunk_With_Children *)pChunk)->lookup_child("SUBSHAPE", chlst);

			for (LIF<Chunk *> chlif(&chlst); !chlif.done(); chlif.next())
			{
				Shape_Sub_Shape_Chunk *sssc = (Shape_Sub_Shape_Chunk *)chlif();
				list_pos = GetMSLPos();
				copy_to_shapeheader(
				    h,
				    sssc->shape_data,
				    mainshapelist[list_pos],
				    sssc,
				    flags,
				    local_max_index,
				    local_tex_index_nos,
				    list_pos,
				    object
				);
				// Sharing an animation points this skin at the frames' lists, which fit the main shape. A skin with other
				// counts would run off the end of them, so it stays still instead.
				if (mainshapelist[start_shape_no]->numpoints == mainshapelist[list_pos]->numpoints &&
				    mainshapelist[start_shape_no]->numitems == mainshapelist[list_pos]->numitems)
				{
					CopyShapeAnimationHeader(mainshapelist[start_shape_no], mainshapelist[list_pos]);
				}

				// A skin keeps its name in a shape name chunk, and one with none has no name to be found by, so it isn't put on the
				// list of named shapes. (Added 2026-11-14 for the AvP port.)
				const char *shpname = sssc->get_shape_name();

				if (shpname)
				{
					msl_shapes.add_entry(new ShapeInMSL(mainshapelist[list_pos], shpname, list_pos));
				}
				h->shape_nums.add_entry(list_pos);
				post_process_shape(mainshapelist[list_pos]);
			}
		}
	}

	Shape_Fragments_Chunk *sfc = 0;

	pChunk = tmpshp->lookup_single_child("SHPFRAGS");

	if (pChunk)
	{
		sfc = (Shape_Fragments_Chunk *)pChunk;
		pChunk = sfc->lookup_single_child("SHPFRGTP");

		if (pChunk)
		{
			//the shape is using a fragment type
			Shape_Fragment_Type_Chunk *sftc = (Shape_Fragment_Type_Chunk *)pChunk;
			ApplyFragTypeToShape(mainshapelist[main_shape_num], sftc->frag_type_name);
		}
		else
		{
			List<Chunk *> cl;
			sfc->lookup_child("SUBSHAPE", cl);

			if (cl.size())
			{
				mainshapelist[main_shape_num]->sh_fragdesc = (SHAPEFRAGMENTDESC *)PoolAllocateMem(sizeof(SHAPEFRAGMENTDESC));
				mainshapelist[main_shape_num]->sh_fragdesc->sh_frags = (SHAPEFRAGMENT *)PoolAllocateMem((cl.size() + 1) * sizeof(SHAPEFRAGMENT));
				mainshapelist[main_shape_num]->sh_fragdesc->sh_fragsound = 0;
				int fragpos = 0;

				for (LIF<Chunk *> cli(&cl); !cli.done(); cli.next(), fragpos++)
				{
					Shape_Sub_Shape_Chunk *sssc = ((Shape_Sub_Shape_Chunk *)cli());
					list_pos = GetMSLPos();
					copy_to_shapeheader(
					    h,
					    sssc->shape_data,
					    mainshapelist[list_pos],
					    sssc,
					    flags,
					    local_max_index,
					    local_tex_index_nos,
					    list_pos,
					    object
					);
					post_process_shape(mainshapelist[list_pos]);
					h->shape_nums.add_entry(list_pos);
					int num_frags = 1;
					pChunk = sssc->lookup_single_child("FRAGDATA");

					if (pChunk)
					{
						num_frags = ((Shape_Fragments_Data_Chunk *)pChunk)->num_fragments;
					}

					Shape_Fragment_Location_Chunk *sflc = 0;
					pChunk = sssc->lookup_single_child("FRAGLOCN");

					if (pChunk)
					{
						sflc = (Shape_Fragment_Location_Chunk *)pChunk;
					}

					mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].ShapeIndex = list_pos;
					mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].NumFrags = num_frags;

					if (sflc)
					{
						mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].x_offset = ScaledWithin(sflc->frag_loc.x, local_scale, kScaledPlaceMost, "a place, at the level's scale");
						mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].y_offset = ScaledWithin(sflc->frag_loc.y, local_scale, kScaledPlaceMost, "a place, at the level's scale");
						mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].z_offset = ScaledWithin(sflc->frag_loc.z, local_scale, kScaledPlaceMost, "a place, at the level's scale");
					}
					else
					{
						mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].x_offset = 0;
						mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].y_offset = 0;
						mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].z_offset = 0;
					}
				}

				mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].ShapeIndex = -1;
				mainshapelist[main_shape_num]->sh_fragdesc->sh_frags[fragpos].NumFrags = -1;
				//see if fragment has a sound to go with it
				Fragment_Type_Sound_Chunk *ftsoc = (Fragment_Type_Sound_Chunk *) sfc->lookup_single_child("FRGSOUND");

				if (ftsoc)
				{
					mainshapelist[main_shape_num]->sh_fragdesc->sh_fragsound = (SHAPEFRAGMENTSOUND *)PoolAllocateMem(sizeof(SHAPEFRAGMENTSOUND));
					mainshapelist[main_shape_num]->sh_fragdesc->sh_fragsound->sound_loaded = GetSoundForMainRif(ftsoc->wav_name);
					mainshapelist[main_shape_num]->sh_fragdesc->sh_fragsound->inner_range = (unsigned long)ScaledSoundRangeWithin(ftsoc->inner_range, local_scale,
						"a sound's range, at the level's scale");
					mainshapelist[main_shape_num]->sh_fragdesc->sh_fragsound->outer_range = (unsigned long)ScaledSoundRangeWithin(ftsoc->outer_range, local_scale,
						"a sound's range, at the level's scale");
					mainshapelist[main_shape_num]->sh_fragdesc->sh_fragsound->pitch = ftsoc->pitch;
					mainshapelist[main_shape_num]->sh_fragdesc->sh_fragsound->max_volume = ftsoc->max_volume;
				}
			}
		}
	}

#if SupportMorphing && LOAD_MORPH_SHAPES
	/*-------------------**
	** Morphing stuff    **
	**-------------------*/
	MORPHCTRL *mc = 0;

	if (!(flags & CCF_NOMORPH))
	{
		pChunk = tmpshp->lookup_single_child("SHPMORPH");

		if (pChunk)
		{
			// this shape has some morphing data
			// (store the list no. of the shape)
			Shape_Morphing_Data_Chunk *smdc = (Shape_Morphing_Data_Chunk *)pChunk;
			// set all the subshape list_pos numbers to -1
			// so later we can check to see if it has already been loaded
			List<Chunk *> chlst;
			smdc->lookup_child("SUBSHAPE", chlst);

			for (LIF<Chunk *> ssi(&chlst); !ssi.done(); ssi.next())
			{
				((Shape_Sub_Shape_Chunk *)ssi())->list_pos_number = -1;
			}

			pChunk = smdc->lookup_single_child("FRMMORPH");

			if (pChunk)
			{
				Shape_Morphing_Frame_Data_Chunk *smfdc = (Shape_Morphing_Frame_Data_Chunk *)pChunk;

				// Check there are some frames!!
				if (smfdc->anim_frames.size())
				{
					mc = (MORPHCTRL *)AllocateMem(sizeof(MORPHCTRL));
					mc->ObMorphFlags = smfdc->a_flags;
					mc->ObMorphSpeed = smfdc->a_speed;
					MORPHHEADER *mh = (MORPHHEADER *)AllocateMem(sizeof(MORPHHEADER));
					mc->ObMorphHeader = mh;
					mh->mph_numframes = 0;
					mh->mph_frames = (MORPHFRAME *)AllocateMem(sizeof(MORPHFRAME) * (smfdc->anim_frames.size()));
					int frame_no = 0;

					for (LIF<a_frame *> afi(&smfdc->anim_frames); !afi.done(); afi.next())
					{
						if (afi()->shape1a)
						{
							if (afi()->shape1a->list_pos_number == -1)
							{
								list_pos = GetMSLPos();
								copy_to_shapeheader(
								    h,
								    afi()->shape1a->shape_data,
								    mainshapelist[list_pos],
								    afi()->shape1a,
								    flags,
								    local_max_index,
								    local_tex_index_nos,
								    list_pos,
								    object
								);

								post_process_shape(mainshapelist[list_pos]);
								afi()->shape1a->list_pos_number = list_pos;
								h->shape_nums.add_entry(list_pos);
								/*
								Copy the item data for this door shape from the main shape. This is largely done to cope
								with the problem of the polygons being merged differently in different morph shapes.
								*/
								SHAPEHEADER *main_shape = mainshapelist[main_shape_num];
								SHAPEHEADER *this_shape = mainshapelist[list_pos];
								this_shape->numitems = main_shape->numitems;
								this_shape->items = main_shape->items;
								this_shape->sh_textures = main_shape->sh_textures;
								this_shape->sh_normals = main_shape->sh_normals;
								//update shape instructions (probably not uses anyway)
								this_shape->sh_instruction[1].sh_numitems = main_shape->numitems;
								this_shape->sh_instruction[1].sh_instr_data = main_shape->sh_normals;
								this_shape->sh_instruction[4].sh_numitems = main_shape->numitems;
								this_shape->sh_instruction[4].sh_instr_data = main_shape->items;
							}

							mh->mph_frames[frame_no].mf_shape1 = afi()->shape1a->list_pos_number;
						}
						else
						{
							mh->mph_frames[frame_no].mf_shape1 = main_shape_num;
						}

						if (afi()->shape2a)
						{
							if (afi()->shape2a->list_pos_number == -1)
							{
								list_pos = GetMSLPos();
								copy_to_shapeheader(
								    h,
								    afi()->shape2a->shape_data,
								    mainshapelist[list_pos],
								    afi()->shape2a,
								    0,
								    local_max_index,
								    local_tex_index_nos,
								    list_pos,
								    object
								);

								post_process_shape(mainshapelist[list_pos]);
								afi()->shape2a->list_pos_number = list_pos;
								h->shape_nums.add_entry(list_pos);
								/*
								Copy the item data for this door shape from the main shape. This is largely done to cope
								with the problem of the polygons being merged differently in different morph shapes.
								*/
								SHAPEHEADER *main_shape = mainshapelist[main_shape_num];
								SHAPEHEADER *this_shape = mainshapelist[list_pos];
								this_shape->numitems = main_shape->numitems;
								this_shape->items = main_shape->items;
								this_shape->sh_textures = main_shape->sh_textures;
								this_shape->sh_normals = main_shape->sh_normals;
								//update shape instructions (probably not uses anyway)
								this_shape->sh_instruction[1].sh_numitems = main_shape->numitems;
								this_shape->sh_instruction[1].sh_instr_data = main_shape->sh_normals;
								this_shape->sh_instruction[4].sh_numitems = main_shape->numitems;
								this_shape->sh_instruction[4].sh_instr_data = main_shape->items;
							}

							mh->mph_frames[frame_no].mf_shape2 = afi()->shape2a->list_pos_number;
						}
						else
						{
							mh->mph_frames[frame_no].mf_shape2 = main_shape_num;
						}

						if (frame_no == 0)
						{
							start_shape_no = mh->mph_frames[frame_no].mf_shape1;
						}

						frame_no ++;
					}

					mh->mph_numframes = frame_no;
					mh->mph_maxframes = frame_no << 16;
				}
			}
		}
	}

	CTM_ReturnType retval = { start_shape_no, main_shape_num, mc };

	if (local_tex_index_nos != h->tex_index_nos)
	{
		delete[] local_tex_index_nos;
	}

	return retval;
#else

	if (local_tex_index_nos != h->tex_index_nos)
	{
		delete[] local_tex_index_nos;
	}

	return list_pos;
#endif
}

// load textures for environment
BOOL load_rif_bitmaps(RIFFHANDLE h, int flags)
{
	Global_BMP_Name_Chunk *gbnc = 0;

	if (h->envd)
	{
		Chunk *pChunk = h->envd->lookup_single_child("BMPNAMES");

		if (pChunk)
		{
			gbnc = (Global_BMP_Name_Chunk *) pChunk;
		}
	}

	// the level editor's count (R_SetEditorCountMissingPictures): the level's own pictures load here with CCF_ENVIRONMENT (copy_rif_data); its shapes follow. Another RIF's
	// load (a character's, the HUD's) ends the count
	if (EditorCountsMissingPictures)
	{
		editorCountingLevel = (flags & CCF_ENVIRONMENT) != 0 && !editorLevelCounted;

		if (editorCountingLevel)
		{
			editorLevelCounted = true;
			EditorNoPictureList = gbnc == 0;
		}
	}

	h->max_index = 0;

	if (gbnc)
	{
		LIF<BMP_Name> bns(&gbnc->bmps);

		for (; !bns.done(); bns.next())
		{
			h->max_index = max(bns().index, h->max_index);
		}

		if (h->tex_index_nos)
		{
			delete[] h->tex_index_nos;
		}

		h->tex_index_nos = new int [h->max_index + 1];

		for (int i = 0; i <= h->max_index; i++)
		{
			h->tex_index_nos[i] = -1;
		}

		if (Env_Chunk == 0)
		{
			Env_Chunk = h->fc;
		}

		for (bns.restart() ; !bns.done(); bns.next())
		{
			if (!(bns().flags & ChunkBMPFlag_NotInPC))
			{
				// JH 17-2-97 -- image loaders have changed to avoid loading the same image twice
				texID_t imgnum = LoadPictureItNames(h, bns().filename, bns().flags);

				if (GEI_NOTLOADED != imgnum)
				{
					h->tex_index_nos[bns().index] = imgnum;
				}
			}
		}

		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

// set the quantization event depending on cl_pszGameMode
BOOL set_quantization_event(RIFFHANDLE h, int /*flags*/)
{
	if (h->envd)
	{
		h->palparent = h->envd;

		if (cl_pszGameMode)
		{
			List<Chunk *> egmcs;
			h->envd->lookup_child("GAMEMODE", egmcs);

			for (LIF<Chunk *> egmcLIF(&egmcs); !egmcLIF.done(); egmcLIF.next())
			{
				Environment_Game_Mode_Chunk *egmcm = (Environment_Game_Mode_Chunk *) egmcLIF();

				if (egmcm->id_equals(cl_pszGameMode))
				{
					h->palparent = egmcm;
					break;
				}
			}
		}

		return TRUE;
	}
	else
	{
		h->palparent = 0;
		return FALSE;
	}
}

#if 0
// copy palette
BOOL copy_rif_palette(RIFFHANDLE h, int /*flags*/)
{
	if (h->palparent)
	{
		List<Chunk *> chlst;
		h->palparent->lookup_child("ENVPALET", chlst);

		for (LIF<Chunk *> i_ch(&chlst); !i_ch.done(); i_ch.next())
		{
			Environment_Palette_Chunk *palch = (Environment_Palette_Chunk *)i_ch();

			if (!(palch->flags & EnvPalFlag_V2) && palch->width * palch->height <= 256)
			{
				for (int i = 0; i < palch->width * palch->height * 3; i++)
				{
					TestPalette[i] = (unsigned char)(palch->pixel_data[i] >> 2);
				}

				return TRUE;
			}
		}
	}

	return FALSE;
}
#endif

// copy texture lighting table
BOOL copy_rif_tlt(RIFFHANDLE h, int /*flags*/)
{
	if (h->palparent)
	{
		List<Chunk *> chlst;
		h->palparent->lookup_child("ENVTXLIT", chlst);

		if (TextureLightingTable)
		{
			DeallocateMem(TextureLightingTable);
			TextureLightingTable = 0;
		}

		for (LIF<Chunk *> i_ch(&chlst); !i_ch.done(); i_ch.next())
		{
			Environment_TLT_Chunk *tltch = (Environment_TLT_Chunk *)i_ch();

			if ((tltch->flags & ChunkTLTFlag_V2 &&
			     ScreenDescriptorBlock.SDB_Flags & SDB_Flag_TLTPalette ||
			     !(tltch->flags & ChunkTLTFlag_V2) &&
			     !(ScreenDescriptorBlock.SDB_Flags & SDB_Flag_TLTPalette)) &&
			    tltch->table
			   )
			{
				TextureLightingTable = (unsigned char *)AllocateMem(tltch->width * tltch->num_levels);
				memcpy(TextureLightingTable, tltch->table, tltch->width * tltch->num_levels);

				if (ScreenDescriptorBlock.SDB_Flags & SDB_Flag_TLTPalette)
				{
					ScreenDescriptorBlock.SDB_Flags &= ~(SDB_Flag_TLTSize | SDB_Flag_TLTShift);

					if (tltch->width != 256)
					{
						ScreenDescriptorBlock.SDB_Flags |= SDB_Flag_TLTSize;
						ScreenDescriptorBlock.TLTSize = tltch->width;
						int shft;

						for (shft = 0; 1 << shft < tltch->width; ++shft)
							;

						if (1 << shft == tltch->width)
						{
							ScreenDescriptorBlock.SDB_Flags |= SDB_Flag_TLTShift;
							ScreenDescriptorBlock.TLTShift = shft;
						}
					}
				}

				return TRUE;
			}
		}
	}

	return FALSE;
}

// copy palette remap table (15-bit) - post_process_shape may use it
BOOL get_rif_palette_remap_table(RIFFHANDLE h, int /*flags*/)
{
	PaletteMapTable = 0;

	if (h->palparent)
	{
		Chunk *pChunk = h->palparent->lookup_single_child("CLRLOOKP");

		if (pChunk)
		{
			Coloured_Polygons_Lookup_Chunk *cplook = (Coloured_Polygons_Lookup_Chunk *)pChunk;

			if (cplook->table)
			{
				PaletteMapTable = cplook->table;
				return TRUE;
			}
		}
	}

	return FALSE;
}

// copy one named shape or sprite; intended to go in position listpos
static SHAPEHEADER *CreateShapeFromRif(RIFFHANDLE h, char const *shapename, int listpos = GLS_NOTINLIST)
{
	if (!h->fc)
	{
		return 0;    // no rif file loaded
	}

	List<Chunk *> shape_chunks;
	h->fc->lookup_child("REBSHAPE", shape_chunks);

	for (LIF<Chunk *> search(&shape_chunks); !search.done(); search.next())
	{
		Shape_Chunk *cur_shape = (Shape_Chunk *) search();
		Chunk *pShpextfile = cur_shape->lookup_single_child("SHPEXTFL");

		if (pShpextfile)
		{
			Shape_External_File_Chunk *shexdata = (Shape_External_File_Chunk *) pShpextfile;
			Chunk *pRnc = shexdata->lookup_single_child("RIFFNAME");

			if (pRnc)
			{
				RIF_Name_Chunk *rnc = (RIF_Name_Chunk *) pRnc;

				if (!_stricmp(rnc->rif_name, shapename)) // haha! matching shape found
				{
					SHAPEHEADER *shptr = 0;
					int local_max_index;
					int *local_tex_index_nos;
					setup_tex_conv_array(local_max_index, local_tex_index_nos, h, cur_shape);
					copy_to_shapeheader(
					    h,
					    cur_shape->shape_data,
					    shptr,
					    cur_shape,
					    0,
					    local_max_index,
					    local_tex_index_nos,
					    listpos
					);

					if (local_tex_index_nos != h->tex_index_nos)
					{
						delete[] local_tex_index_nos;
					}

					return shptr;
				}
			}
		}
	}

#if 0
	//look to see if is a sprite
	Chunk *pSprite_chunks = h->fc->lookup_single_child("RSPRITES");

	if (pSprite_chunks)
	{
		AllSprites_Chunk *asc = (AllSprites_Chunk *) pSprite_chunks;
		List<Chunk *> sprite_chunks;
		asc->lookup_child("SPRIHEAD", sprite_chunks);

		for (LIF<Chunk *> slif(&sprite_chunks); !slif.done(); slif.next())
		{
			Sprite_Header_Chunk *shc = (Sprite_Header_Chunk *)slif();
			Chunk *pRn = shc->lookup_single_child("RIFFNAME");

			if (pRn)
			{
				RIF_Name_Chunk *rnc = (RIF_Name_Chunk *)pRn;

				if (!_stricmp(rnc->rif_name, shapename)) // haha! matching sprite found
				{
					SHAPEHEADER *shptr = 0;
					copy_sprite_to_shapeheader(h, shptr, shc, listpos);
					return shptr;
				}
			}
		}
	}

#endif
	return 0; // could not match shape
}

// copy one named shape or sprite; does not put in main shape list
SHAPEHEADER *CopyNamedShapePtr(RIFFHANDLE h, char const *shapename)
{
	return CreateShapeFromRif(h, shapename);
}

// copy one named shape or sprite; put it in the main shape list
int CopyNamedShapeMSL(RIFFHANDLE h, char const *shapename)
{
	int listpos = GetMSLPos();
	SHAPEHEADER *shp = CreateShapeFromRif(h, shapename, listpos);

	if (shp)
	{
		h->shape_nums.add_entry(listpos);
		mainshapelist[listpos] = shp;
		return listpos;
	}
	else
	{
		FreeMSLPos(listpos);
		return GLS_NOTINLIST;
	}
}

////////////////////////////////////////////////////////////////////////
// Functions which do not operate on RIFFHANDLEs and may become obsolete
////////////////////////////////////////////////////////////////////////

// CopyNamedShape: a copy of the named shape of the file loaded last (CopyNamedShapePtr).
SHAPEHEADER *CopyNamedShape(char const *shapename)
{
	return CopyNamedShapePtr(current_rif_handle, shapename);
}

/////////////////////////////////////////////
// Functions for handling the main shape list
/////////////////////////////////////////////

////////////////////////////////////////////////
// Functions retrieving data about loaded shapes
////////////////////////////////////////////////

// The other way round, for a developer's log: a shape's name from its position, or nothing if there's no such shape
char const *GetLoadedShapeName(int position)
{
	ShapeInMSL const *const sim = (position >= 0) ? ShapeInMSL::GetByMSL(position) : 0;

	return sim ? sim->Name() : 0;
}

// gets the main shape list position of a shape loaded into the msl
int GetLoadedShapeMSL(char const *shapename)
{
	ShapeInMSL const *sim = ShapeInMSL::GetByName(shapename);

	if (sim)
	{
		return sim->Listpos();
	}
	else
	{
		return GLS_NOTINLIST;
	}
}

// A shape the game asks for by name that no loaded file holds (GetLoadedShapeMSL gave GLS_NOTINLIST): the log says so, once for each name, so a
// mapper or a modder can tell which level or model file lacks it. Only the game's own names come here, never a name from a file. The first 32
// names are remembered; after that, nothing more is said. (Added 2026-12-01 for the AvP port.)
void ShapeMissing_Say(char const *shapename)
{
	static char said[32][48];
	static int saidCount = 0;

	if (!shapename)
	{
		return;
	}

	for (int i = 0; i < saidCount; i++)
	{
		if (!_stricmp(said[i], shapename))
		{
			return;
		}
	}

	if (saidCount >= 32)
	{
		return;
	}

	snprintf(said[saidCount++], sizeof(said[0]), "%s", shapename);   // as much of the name as fits, always ended (strncpy_s with _TRUNCATE did the same)
	LogErrorStringC((std::string("a shape the game asks for by name isn't in this level's or its models' files: \"") + shapename +
		"\"; what would show it isn't made or drawn").c_str());
}

// ditto, but returns a pointer; the shape need not be in the msl
SHAPEHEADER *GetLoadedShapePtr(char const *shapename)
{
	ShapeInMSL const *sim = ShapeInMSL::GetByName(shapename);

	if (sim)
	{
		return sim->Shptr();
	}
	else
	{
		return 0;
	}
}

// gets name of shape from msl pos
char const *GetMSLLoadedShapeName(int listpos)
{
	ShapeInMSL const *sim = ShapeInMSL::GetByMSL(listpos);

	if (sim)
	{
		return sim->Name();
	}
	else
	{
		return 0;
	}
}

// gets name of shape from pointer; the shape need not be in msl
char const *GetPtrLoadedShapeName(SHAPEHEADER *shptr)
{
	ShapeInMSL const *sim = ShapeInMSL::GetByPtr(shptr);

	if (sim)
	{
		return sim->Name();
	}
	else
	{
		return 0;
	}
}

// free a reference to a named shape if it exists - not necessary since these are all tidied up
void FreeShapeNameReference(SHAPEHEADER *shptr)
{
	for (LIF<ShapeInMSL *> search(&msl_shapes); !search.done(); search.next())
	{
		if (search()->Shptr() == shptr)
		{
			delete search();
			search.delete_current();
			break;
		}
	}

	return;
}

//////////////////////////////////////////////////////////////////////////////
// Initializing, deallocating of shapes, mainly hooks for project specific fns
//////////////////////////////////////////////////////////////////////////////

// delete a shape by the shapeheader
void DeallocateLoadedShapePtr(SHAPEHEADER *shp)
{
	DeallocateLoadedShapeheader(shp);
	FreeShapeNameReference(shp);
}

// delete a shape by the shape list number
void DeallocateLoadedShapeMSL(RIFFHANDLE h, int list_pos)
{
	h->shape_nums.delete_entry(list_pos);
	DeallocateLoadedShapeheader(mainshapelist[list_pos]);
	FreeMSLPos(list_pos);

	for (LIF<ShapeInMSL *> msl_shape_lif(&msl_shapes); !msl_shape_lif.done(); msl_shape_lif.next())
	{
		if (list_pos == msl_shape_lif()->Listpos())
		{
			delete msl_shape_lif();
			msl_shape_lif.delete_current();
			break;
		}
	}
}

// DeallocateRifLoadedShapeheader: lets go of everything a shape copied from a level file holds: its lists, its pictures' places, its
// animation (when it is the last user) and its pieces.
void DeallocateRifLoadedShapeheader(SHAPEHEADER *shp)
{
	// because the SHAPEHEADER is calloced, we can
	// just delete the arrays we want
#if !StandardShapeLanguage
#error Must have standard shape language
#endif
	int max_num_texs = 0;

	if (shp->animation_header)
	{
		// so it gets deallocated properly
		shp->points[0] = 0;
		shp->sh_normals[0] = 0;
		shp->sh_vnormals[0] = 0;
	}

	if (shp->sh_fragdesc)
	{
		DeallocateFragments(shp, shp->sh_fragdesc);
	}

#if !USE_LEVEL_MEMORY_POOL

	if (shp->points)
	{
		if (*shp->points)
		{
			DeallocateMem(*shp->points);
		}

		DeallocateMem(shp->points);
	}

	if (shp->sh_normals)
	{
		if (*shp->sh_normals)
		{
			DeallocateMem(*shp->sh_normals);
		}

		DeallocateMem(shp->sh_normals);
	}

	if (shp->sh_vnormals)
	{
		if (*shp->sh_vnormals)
		{
			DeallocateMem(*shp->sh_vnormals);
		}

		DeallocateMem(shp->sh_vnormals);
	}

	if (shp->sh_extraitemdata)
	{
		DeallocateMem(shp->sh_extraitemdata);
	}

	/* the items are allocated in one big bunch
	// 9 int's per item (to make bsp simple)
	// this should be changed if it is to be done
	// a different way
	*/
	if (shp->items)
	{
		if (shp->shapeflags & ShapeFlag_MultiViewSprite)
		{
			TXANIMHEADER **thlist = (TXANIMHEADER **)shp->sh_textures[0];

			for (int j = 1; thlist[j] != 0; j++)
			{
				int k;
				TXANIMHEADER *th = thlist[j];

				for (k = 0; k < th->txa_numframes; k++)
				{
					txanimframe_mvs *tf = (txanimframe_mvs *)&th->txa_framedata[k];

					if (tf->txf_uvdata[0])
					{
						DeallocateMem(tf->txf_uvdata[0]);
					}

					if (tf->txf_uvdata)
					{
						DeallocateMem(tf->txf_uvdata);
					}

					if (tf->txf_images)
					{
						DeallocateMem(tf->txf_images);
					}
				}

				if (th->txa_framedata)
				{
					DeallocateMem(th->txa_framedata);
				}

				DeallocateMem(th);
			}

			DeallocateMem(thlist);
			shp->sh_textures[0] = 0;
		}
		else
		{
			for (i = 0; i < shp->numitems; i++)
			{
				if (is_textured(shp->items[i][0]))
				{
					int UVIndex = (shp->items[i][3] & 0xffff0000) >> 16;
					max_num_texs = max(max_num_texs, shp->items[i][3] & 0x7fff);

					if (shp->items[i][2]& iflag_txanim)
					{
						int j;
						TXANIMHEADER **thlist = (TXANIMHEADER **)shp->sh_textures[UVIndex];

						for (j = 1; thlist[j] != 0; j++)
						{
							int k;
							TXANIMHEADER *th = thlist[j];

							for (k = 0; k < th->txa_numframes; k++)
							{
								if (th->txa_framedata[k].txf_uvdata)
								{
									DeallocateMem(th->txa_framedata[k].txf_uvdata);
								}
							}

							if (th->txa_framedata)
							{
								DeallocateMem(th->txa_framedata);
							}

							DeallocateMem(th);
						}

						DeallocateMem(thlist);
						shp->sh_textures[UVIndex] = 0;
					}
					else
					{
						if (shp->sh_textures[UVIndex])
						{
							DeallocateMem(shp->sh_textures[UVIndex]);
						}
					}
				}
			}
		}

		DeallocateMem(*shp->items);
		DeallocateMem(shp->items);
	}

	if (shp->sh_textures)
	{
		DeallocateMem(shp->sh_textures);
	}

	if (shp->sh_localtextures)
	{
		for (i = 0; i < (max_num_texs + 1); i++)
		{
			DeallocateMem(shp->sh_localtextures[i]);
		}

		DeallocateMem(shp->sh_localtextures);
	}

#if SupportTrackOptimisation

	if (shp->sh_track_data)
	{
		DeallocateMem(shp->sh_track_data);
	}

#endif

	if (shp->sh_instruction)
	{
		DeallocateMem(shp->sh_instruction);
	}

#if SupportBSP

	if (shp->sh_bsp_blocks)
	{
		DeallocateMem(shp->sh_bsp_blocks);
	}

#endif

	if (shp->animation_header)
	{
		shp->animation_header->num_shapes_using_this--;

		if (shp->animation_header->num_shapes_using_this == 0)
		{
			shapeanimationheader *sah = shp->animation_header;

			for (int i = 0; i < sah->num_sequences; i++)
			{
				shapeanimationsequence *sas = &sah->anim_sequences[i];

				for (int j = 0; j < sas->num_frames; j++)
				{
					shapeanimationframe *saf = &sas->anim_frames[j];
					DeallocateMem(saf->vertices);
					DeallocateMem(saf->item_normals);
				}

				if (sas->vertex_normals)
				{
					DeallocateMem(sas->vertex_normals);
				}

				if (sas->anim_frames)
				{
					DeallocateMem(sas->anim_frames);
				}
			}

			DeallocateMem(sah->anim_sequences);
			DeallocateMem(sah);
		}
	}

	if (shp->shape_degradation_array)
	{
		DeallocateMem(shp->shape_degradation_array);
	}

	DeallocateMem(shp);
#endif  //!USE_LEVEL_MEMORY_POOL
}

#if SupportModules

// static Object_Chunk ** o_chunk_array;

// copy_to_module: one object of the level file made module mod_pos of the scene: its name, its map block, its shape, and what its
// chunks say of it (its map block, its strategy).
void copy_to_module(Object_Chunk *ob, int mod_pos, int shplst_pos)
{
	Object_Project_Data_Chunk *opdc = 0;
	Map_Block_Chunk *mapblok = 0;
	Strategy_Chunk *strat = 0;
	MODULEMAPBLOCK *Map = (MODULEMAPBLOCK *) PoolAllocateMem(sizeof(MODULEMAPBLOCK));
	*Map = Empty_Module_Map;
	MainScene.sm_module[mod_pos].m_mapptr = Map;
	MainScene.sm_module[mod_pos].name = (char *) PoolAllocateMem(strlen(ob->object_data.o_name) + 1);
	strcpy(MainScene.sm_module[mod_pos].name, ob->object_data.o_name);
	*((int *)MainScene.sm_module[mod_pos].m_name) = mod_pos + ONE_FIXED;
	// add 65536 to this value to this value to preserve 0
	Chunk *pChunk = ob->lookup_single_child("OBJPRJDT");

	if (pChunk)
	{
		opdc = (Object_Project_Data_Chunk *)pChunk;
	}

	if (opdc)
	{
		pChunk = opdc->lookup_single_child("MAPBLOCK");

		if (pChunk)
		{
			mapblok = (Map_Block_Chunk *)pChunk;
		}

		pChunk = opdc->lookup_single_child("STRATEGY");

		if (pChunk)
		{
			strat = (Strategy_Chunk *)pChunk;
		}
	}

	if (mapblok)
	{
		Map->MapType = mapblok->map_data.MapType;
		Map->MapFlags = mapblok->map_data.MapFlags;
#if (StandardStrategyAndCollisions || IntermediateSSACM)
		Map->MapCType = mapblok->map_data.MapCType;
		Map->MapCGameType = mapblok->map_data.MapCGameType;
		Map->MapCStrategyS = mapblok->map_data.MapCStrategyS;
		Map->MapCStrategyL = mapblok->map_data.MapCStrategyL;
#endif
		Map->MapInteriorType = mapblok->map_data.MapInteriorType;
	}

#if (StandardStrategyAndCollisions || IntermediateSSACM)

	if (strat)
	{
		Map->MapStrategy = strat->strategy_data.Strategy;
	}

#endif
	Map->MapShape = shplst_pos;
	Map->MapWorld.vx = ScaledWithin(ob->object_data.location.x, local_scale, kScaledPlaceMost, "a place, at the level's scale");
	Map->MapWorld.vy = ScaledWithin(ob->object_data.location.y, local_scale, kScaledPlaceMost, "a place, at the level's scale");
	Map->MapWorld.vz = ScaledWithin(ob->object_data.location.z, local_scale, kScaledPlaceMost, "a place, at the level's scale");
}

#endif

// SetupAnimOnTriangle: one textured triangle given its picture animation: its sequences and their frames' places, and marked animated.
void SetupAnimOnTriangle(SHAPEHEADER *shp, TEXANIM *ta, int poly, int *local_tex_index_nos)
{
	if (!is_textured(shp->items[poly][0])) {
		return;
	}

	txanimheader **thlist = (txanimheader **)PoolAllocateMem((ta->NumSeq + 2) * sizeof(txanimheader *));
	thlist[0] = 0;
	thlist[ta->NumSeq + 1] = 0;

	for (int i = 0; i < ta->NumSeq; i++)
	{
		thlist[i + 1] = (txanimheader *)PoolAllocateMem(sizeof(txanimheader));
		txanimheader *th = thlist[i + 1];
		FrameList *fl = ta->Seq[i];
		th->txa_flags = fl->Flags;

		if (!(ta->AnimFlags & AnimFlag_NotPlaying))
		{
			th->txa_flags |= txa_flag_play;
		}

		th->txa_numframes = fl->NumFrames + 1;

		if (fl->Flags & txa_flag_nointerptofirst)
		{
			th->txa_flags &= ~txa_flag_nointerptofirst;
			th->txa_numframes--;
		}

		th->txa_currentframe = 0;
		th->txa_state = 0;
		th->txa_maxframe = (th->txa_numframes - 1) << 16;
		th->txa_speed = fl->Speed;
		th->txa_framedata = (txanimframe *)PoolAllocateMem(th->txa_numframes * sizeof(txanimframe));
		th->txa_anim_id = ta->Identifier;
		txanimframe *tf;

		for (int j = 0; j < th->txa_numframes; j++)
		{
			tf = &th->txa_framedata[j];
			tf->txf_flags = 0;
			tf->txf_scale = ONE_FIXED;
			tf->txf_scalex = 0;
			tf->txf_scaley = 0;
			tf->txf_orient = 0;
			tf->txf_orientx = 0;
			tf->txf_orienty = 0;
			tf->txf_numuvs = 3;
			tf->txf_uvdata = (int *)PoolAllocateMem(6 * sizeof(int));

			if (j == fl->NumFrames)
			{
				tf->txf_image = local_tex_index_nos[fl->Textures[0]];

				for (int k = 0; k < 6; k++)
				{
					tf->txf_uvdata[k] = fl->UVCoords[k];
				}
			}
			else
			{
				tf->txf_image = local_tex_index_nos[fl->Textures[j]];

				for (int k = 0; k < 6; k++)
				{
					tf->txf_uvdata[k] = fl->UVCoords[j * 6 + k];
				}
			}
		}
	}

	int UVIndex = shp->items[poly][3] >> 16;
#if !USE_LEVEL_MEMORY_POOL

	if (shp->sh_textures[UVIndex])
	{
		DeallocateMem(shp->sh_textures[UVIndex]);
	}

#endif
	shp->sh_textures[UVIndex] = (int *)thlist;
	shp->items[poly][2] |= iflag_txanim;
	shp->items[poly][3] = UVIndex << 16;
}

// SetupAnimOnQuad: the same for a four-cornered polygon made of two triangles, when both have the same animation.
void SetupAnimOnQuad(Shape_Chunk *sc, SHAPEHEADER *shp, TEXANIM *ta1, TEXANIM *ta2, int poly, int *local_tex_index_nos)
{
	if (!is_textured(shp->items[poly][0]))
	{
		return;
	}

	if (ta1->ID != ta2->ID)
	{
		return;
	}

	int VertConv[3];//conversion between vert nos in triangles and vert nos in quad
	int VertFrom, VertTo; //for remaining vert in second poly
	int i;
	VertTo = 6;

	for (i = 0; i < 3; i++)
	{
		int j;

		for (j = 0; j < 4; j++)
		{
			if (sc->shape_data.poly_list[ta1->poly].vert_ind[i] == (shp->items[poly][j + 4]))
			{
				break;
			}
		}

		if (j == 4)
		{
			return;
		}

		VertConv[i] = j;
		VertTo -= j;
	}

	for (i = 0; i < 3; i++)
	{
		if (sc->shape_data.poly_list[ta2->poly].vert_ind[i] == (shp->items[poly][4 + VertTo]))
		{
			break;
		}
	}

	if (i == 3)
	{
		return;
	}

	VertFrom = i;
	txanimheader **thlist = (txanimheader **)PoolAllocateMem((ta1->NumSeq + 2) * sizeof(txanimheader *));
	thlist[0] = 0;
	thlist[ta1->NumSeq + 1] = 0;

	for (i = 0; i < ta1->NumSeq; i++)
	{
		thlist[i + 1] = (txanimheader *)PoolAllocateMem(sizeof(txanimheader));
		txanimheader *th = thlist[i + 1];
		FrameList *fl1 = ta1->Seq[i];
		FrameList *fl2 = ta2->Seq[i];
		th->txa_flags = fl1->Flags;

		if (!(ta1->AnimFlags & AnimFlag_NotPlaying))
		{
			th->txa_flags |= txa_flag_play;
		}

		th->txa_numframes = fl1->NumFrames + 1;

		if (fl1->Flags & txa_flag_nointerptofirst)
		{
			th->txa_flags &= ~txa_flag_nointerptofirst;
			th->txa_numframes--;
		}

		th->txa_currentframe = 0;
		th->txa_state = 0;
		th->txa_maxframe = (th->txa_numframes - 1) << 16;
		th->txa_speed = fl1->Speed;
		th->txa_framedata = (txanimframe *)PoolAllocateMem(th->txa_numframes * sizeof(txanimframe));
		th->txa_anim_id = ta1->Identifier;
		txanimframe *tf;

		for (int j = 0; j < th->txa_numframes; j++)
		{
			tf = &th->txa_framedata[j];
			tf->txf_flags = 0;
			tf->txf_scale = ONE_FIXED;
			tf->txf_scalex = 0;
			tf->txf_scaley = 0;
			tf->txf_orient = 0;
			tf->txf_orientx = 0;
			tf->txf_orienty = 0;
			tf->txf_numuvs = 4;
			tf->txf_uvdata = (int *)PoolAllocateMem(8 * sizeof(int));

			if (j == fl1->NumFrames)
			{
				tf->txf_image = local_tex_index_nos[fl1->Textures[0]];

				for (int k = 0; k < 3; k++)
				{
					tf->txf_uvdata[VertConv[k] * 2] = fl1->UVCoords[k * 2];
					tf->txf_uvdata[VertConv[k] * 2 + 1] = fl1->UVCoords[k * 2 + 1];
				}

				tf->txf_uvdata[VertTo * 2] = fl2->UVCoords[VertFrom * 2];
				tf->txf_uvdata[VertTo * 2 + 1] = fl2->UVCoords[VertFrom * 2 + 1];
			}
			else
			{
				tf->txf_image = local_tex_index_nos[fl1->Textures[j]];

				for (int k = 0; k < 3; k++)
				{
					tf->txf_uvdata[VertConv[k] * 2] = fl1->UVCoords[j * 6 + k * 2];
					tf->txf_uvdata[VertConv[k] * 2 + 1] = fl1->UVCoords[j * 6 + k * 2 + 1];
				}

				tf->txf_uvdata[VertTo * 2] = fl2->UVCoords[j * 6 + VertFrom * 2];
				tf->txf_uvdata[VertTo * 2 + 1] = fl2->UVCoords[j * 6 + VertFrom * 2 + 1];
			}
		}
	}

	int UVIndex = shp->items[poly][3] >> 16;
#if !USE_LEVEL_MEMORY_POOL

	if (shp->sh_textures[UVIndex])
	{
		DeallocateMem(shp->sh_textures[UVIndex]);
	}

#endif
	shp->sh_textures[UVIndex] = (int *)thlist;
	shp->items[poly][2] |= iflag_txanim;
	shp->items[poly][3] = UVIndex << 16;
}

// SetupAnimatedTextures: every animated polygon of a copied shape given its animation; a shape any of whose frames names a picture that
// is not there stays still (see inside).
void SetupAnimatedTextures(Shape_Chunk *sc, SHAPEHEADER *shp, Animation_Chunk *ac, Shape_Merge_Data_Chunk *smdc, int local_max_index, int *local_tex_index_nos)
{
	// Each frame finds its picture by a texture number from the level file, and a picture that isn't there would become part of the polygon's
	// colour. It can only be checked here, once the level's pictures are known. A shape with one that isn't real stays still, and keeps
	// the texture it has. All 14542 frames in the game's own levels have a real one.
	for (int i = 0; i < ac->NumPolys; i++)
	{
		if (!ac->AnimList[i]->ImagesAreKnown(local_max_index, local_tex_index_nos))
		{
			return;
		}
	}

	// Each frame's places on its picture come from the level file too, and the game works with them in 16.16 (texture_animation.h), so
	// one too far out would run over. A shape with one stays still the same way. Every one in the game's own levels is 0 to 127 texels.
	// Each frame has two numbers for each of its corners, and the chunk's own check has already made sure of the count (animation_chunk.cpp).
	for (int i = 0; i < ac->NumPolys; i++)
	{
		TEXANIM const *animation = ac->AnimList[i];

		for (int j = 0; j < animation->NumSeq; j++)
		{
			FrameList const *sequence = animation->Seq[j];

			if (!TextureAnimation_PlacesFit(sequence->UVCoords, 2LL * animation->NumVerts * sequence->NumFrames))
			{
				return;
			}
		}
	}

	//create conversion between unmerged poly nos and merged poly nos
	int *PolyConv = 0;
	int *mgd = 0;

	if (smdc)
	{
		mgd = smdc->merge_data;
		PolyConv = new int[smdc->num_polys];
		assert(PolyConv);

		for (int i = 0, j = 0; i < smdc->num_polys; i++)
		{
			if (mgd[i] == -1)
			{
				PolyConv[i] = j;
				j++;
			}
			else if (mgd[i] > i)
			{
				if (shp->items[j][7] == -1)
				{
					//quad in merge data,but not actually merged;
					PolyConv[i] = j;
					j++;
					PolyConv[mgd[i]] = j;
					j++;
				}
				else
				{
					PolyConv[i] = j;
					PolyConv[mgd[i]] = j;
					j++;
				}
			}
		}

		for (int i = 0; i < ac->NumPolys; i++)
		{
			TEXANIM *ta1, *ta2;
			ta1 = ac->AnimList[i];

			if (mgd[ta1->poly] == -1)
			{
				SetupAnimOnTriangle(shp, ta1, PolyConv[ta1->poly], local_tex_index_nos);
			}
			else if (mgd[ta1->poly] > ta1->poly)
			{
				int j;

				for (j = 0; j < ac->NumPolys; j++)
				{
					if (ac->AnimList[j]->poly == mgd[ta1->poly])
					{
						break;
					}
				}

				if (j < ac->NumPolys)
				{
					ta2 = ac->AnimList[j];

					if (PolyConv[ta1->poly] == PolyConv[ta2->poly])
					{
						SetupAnimOnQuad(sc, shp, ta1, ta2, PolyConv[ta1->poly], local_tex_index_nos);
					}
					else
					{
						SetupAnimOnTriangle(shp, ta1, PolyConv[ta1->poly], local_tex_index_nos);
						SetupAnimOnTriangle(shp, ta2, PolyConv[ta2->poly], local_tex_index_nos);
					}
				}
				else if (PolyConv[ta1->poly] != PolyConv[mgd[ta1->poly]])
				{
					SetupAnimOnTriangle(shp, ta1, PolyConv[ta1->poly], local_tex_index_nos);
				}
			}
		}

		delete[] PolyConv;
	}
	else
	{
		for (int i = 0; i < ac->NumPolys; i++)
		{
			SetupAnimOnTriangle(shp, ac->AnimList[i], ac->AnimList[i]->poly, local_tex_index_nos);
		}
	}

	shp->shapeflags |= ShapeFlag_HasTextureAnimation;
}


// Sets up the animation (the ANIMSEQU sequences) in the game's copy of a shape. What holds it can be a shape, or a sub-shape: a fragment, a
// frame of a door's morph or a skin, which the game copies the same way (copy_to_shapeheader). Only its children are asked for, so it's
// taken as a chunk with children, which both are. It used to be cast to a whole shape, which a sub-shape isn't, and C++ leaves what that
// does undefined, even though it seemed to work (tests/level_pictures_test.cpp, 7).
void SetupAnimatingShape(Chunk_With_Children *sc, SHAPEHEADER *shp, Shape_Merge_Data_Chunk *smdc)
{
	//create conversion between unmerged poly nos and merged poly nos
	int *PolyConv = 0;
	int *mgd = 0;
	// with no merge data, nothing was merged, so the shape still has all its polygons
	int const polys_before_merging = smdc ? smdc->num_polys : shp->numitems;
	PolyConv = new int[polys_before_merging];

	if (smdc)
	{
		mgd = smdc->merge_data;

		// j steps through the merged list, but that list no longer says which pairs really merged, so j goes by whether the
		// polygon it's looking at has a fourth corner. Why it can't run off the end: call the true place in the merged list t.
		// j starts equal to t. While they're equal, items[j] really is this step's polygon, so j moves as t does: 2 for a pair
		// of triangles that stayed apart, 1 for a pair that merged. If a pair of four-cornered polygons stayed apart, t moves 2
		// and j only 1, so j falls behind, and from behind, a step of 2 can only catch up, never pass. So j never gets past t,
		// and t is always inside the list. If merging never ran, j is limited by the polygons used so far. The checks on merge
		// data made as the level is read are what make each step here a real pair.
		for (int i = 0, j = 0; i < smdc->num_polys; i++)
		{
			if (mgd[i] == -1)
			{
				PolyConv[i] = j;
				j++;
			}
			else if (mgd[i] > i)
			{
				if (shp->items[j][7] == -1)
				{
					//quad in merge data,but not actually merged;
					PolyConv[i] = j;
					j++;
					PolyConv[mgd[i]] = j;
					j++;
				}
				else
				{
					PolyConv[i] = j;
					PolyConv[mgd[i]] = j;
					j++;
				}
			}
		}
	}
	else
	{
		for (int i = 0; i < polys_before_merging; i++)
		{
			PolyConv[i] = i;
		}
	}

	ChunkVectorInt Centre = {0, 0, 0};
	Chunk *pChunk = sc->lookup_single_child("ANSHCEN2");

	if (pChunk)
	{
		Centre = ((Anim_Shape_Centre_Chunk *)pChunk)->Centre;
	}

	int numseq = 0;
	List<Chunk *> chlist;
	sc->lookup_child("ANIMSEQU", chlist);
	LIF<Chunk *> chlif(&chlist);

	for (; !chlif.done(); chlif.next())
	{
		Anim_Shape_Sequence_Chunk *assc = (Anim_Shape_Sequence_Chunk *)chlif();
		numseq = max(assc->sequence_data.SequenceNum + 1, numseq);
	}

	shapeanimationheader *sah = (shapeanimationheader *)PoolAllocateMem(sizeof(shapeanimationheader));
	shp->animation_header = sah;
	sah->num_sequences = numseq;
	sah->anim_sequences = (shapeanimationsequence *)PoolAllocateMem(sizeof(shapeanimationsequence) * numseq);
	sah->num_shapes_using_this = 1;
	//sah->vertices_store = shp->points[0];
	//sah->item_normals_store = shp->sh_normals[0];
	//sah->vertex_normals_store = shp->sh_vnormals[0];

	for (int i = 0; i < numseq; i++)
	{
		sah->anim_sequences[i].num_frames = 0;
		sah->anim_sequences[i].anim_frames = 0;
	}

	for (chlif.restart(); !chlif.done(); chlif.next())
	{
		Anim_Shape_Sequence_Chunk *assc = (Anim_Shape_Sequence_Chunk *)chlif();
		assc->GenerateInterpolatedFrames();
		const ChunkAnimSequence *cas = & assc->sequence_data;

		if (!cas->NumFrames)
		{
			continue;
		}

		shapeanimationsequence *sas = &sah->anim_sequences[cas->SequenceNum];
		sas->max_x = ScaledWithin((cas->max.x - Centre.x), local_scale, kScaledSpanMost, "a box's corner, at the level's scale");
		sas->min_x = ScaledWithin((cas->min.x - Centre.x), local_scale, kScaledSpanMost, "a box's corner, at the level's scale");
		sas->max_y = ScaledWithin((cas->max.y - Centre.y), local_scale, kScaledSpanMost, "a box's corner, at the level's scale");
		sas->min_y = ScaledWithin((cas->min.y - Centre.y), local_scale, kScaledSpanMost, "a box's corner, at the level's scale");
		sas->max_z = ScaledWithin((cas->max.z - Centre.z), local_scale, kScaledSpanMost, "a box's corner, at the level's scale");
		sas->min_z = ScaledWithin((cas->min.z - Centre.z), local_scale, kScaledSpanMost, "a box's corner, at the level's scale");
		int x = max(-sas->min_x, sas->max_x);
		int y = max(-sas->min_y, sas->max_y);
		int z = max(-sas->min_z, sas->max_z);
		//      double square_root = x*x+y*y+z*z;
		//      square_root = sqrt(square_root);
		//      sas->radius = (int)square_root;
		// Each of x, y and z is at most 2^25: an end of the sequence's box and its centre are each within 2^24 of the level's middle
		// (CheckPlace, in chunk.hpp), and the scale is at most 1. So the squares are worked out as fractions, where they fit, and the
		// radius, at most the square root of 3 times 2^25, about 58 million, fits a whole number. (Added 2026-11-14 for the AvP port.)
		sas->radius = (int)sqrt((double)x * x + (double)y * y + (double)z * z);
		sas->vertex_normals = (int *)PoolAllocateMem(sizeof(VECTORCH) * cas->num_verts);

		for (int i = 0; i < cas->num_verts; i++)
		{
			sas->vertex_normals[i * 3] = (int)(cas->v_normal_list[i].x * ONE_FIXED);
			sas->vertex_normals[i * 3 + 1] = (int)(cas->v_normal_list[i].y * ONE_FIXED);
			sas->vertex_normals[i * 3 + 2] = (int)(cas->v_normal_list[i].z * ONE_FIXED);
		}

		sas->num_frames = cas->NumFrames;
		sas->anim_frames = (shapeanimationframe *)PoolAllocateMem(sizeof(shapeanimationframe) * cas->NumFrames);

		for (int i = 0; i < cas->NumFrames; i++)
		{
			const ChunkAnimFrame *caf = cas->Frames[i];
			shapeanimationframe *saf = &sas->anim_frames[i];
			saf->vertices = (int *)PoolAllocateMem(sizeof(VECTORCH) * caf->num_verts);

			for (int j = 0; j < caf->num_verts; j++)
			{
				saf->vertices[j * 3] = ScaledWithin((caf->v_list[j].x - Centre.x), local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
				saf->vertices[j * 3 + 1] = ScaledWithin((caf->v_list[j].y - Centre.y), local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
				saf->vertices[j * 3 + 2] = ScaledWithin((caf->v_list[j].z - Centre.z), local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
			}

			saf->item_normals = (int *) PoolAllocateMem(sizeof(VECTORCH) * shp->numitems);

			for (int j = 0; j < caf->num_polys; j++)
			{
				saf->item_normals[PolyConv[j] * 3] = (int)(caf->p_normal_list[j].x * ONE_FIXED);
				saf->item_normals[PolyConv[j] * 3 + 1] = (int)(caf->p_normal_list[j].y * ONE_FIXED);
				saf->item_normals[PolyConv[j] * 3 + 2] = (int)(caf->p_normal_list[j].z * ONE_FIXED);
			}
		}
	}

	delete[] PolyConv;
	//find a sequence which has some frames;
	shapeanimationsequence *sas = 0;

	for (unsigned int i = 0; i < shp->animation_header->num_sequences; i++)
	{
		sas = &shp->animation_header->anim_sequences[i];

		if (sas->num_frames)
		{
			break;
		}
	}

	//copy the pointers for the first frame of this sequence
#if !USE_LEVEL_MEMORY_POOL
	DeallocateMem(shp->points[0]);
	DeallocateMem(shp->sh_normals[0]);
	DeallocateMem(shp->sh_vnormals[0]);
#endif
	shp->points[0] = sas->anim_frames[0].vertices;
	shp->sh_normals[0] = sas->anim_frames[0].item_normals;
	shp->sh_vnormals[0] = sas->vertex_normals;
}


// How big a triangle is, as the square of twice its area, which is all a comparison needs. a, b and c have been checked by the caller.
static double TriangleSize(const int *points, int a, int b, int c)
{
	double const ax = (double)points[b * 3 + 0] - points[a * 3 + 0], ay = (double)points[b * 3 + 1] - points[a * 3 + 1], az = (double)points[b * 3 + 2] - points[a * 3 + 2];
	double const bx = (double)points[c * 3 + 0] - points[a * 3 + 0], by = (double)points[c * 3 + 1] - points[a * 3 + 1], bz = (double)points[c * 3 + 2] - points[a * 3 + 2];
	double const x = ay * bz - az * by, y = az * bx - ax * bz, z = ax * by - ay * bx;

	return x * x + y * y + z * z;
}

// Works out which way this polygon's texture runs across it, for relief pictures. These numbers all come from the level file, so each is checked
// first: a polygon that fails keeps an empty entry, and nothing bends its normal.
static void work_out_polygon_tangent(SHAPEHEADER *shphd, const ChunkShape *cshp_ptr, int polygon, int UVIndex)
{
	ChunkPoly const &poly = cshp_ptr->poly_list[polygon];

	if (!shphd->sh_surfacetangents || UVIndex < 0 || UVIndex >= cshp_ptr->num_uvs || poly.num_verts < 3 || cshp_ptr->uv_list[UVIndex].num_verts < 3)
	{
		return;
	}

	// A polygon's first three corners can lie almost in a line, and then they say very little about how the texture lies on it. So a four-cornered
	// polygon uses whichever of its two triangles is bigger.
	int const *points = *shphd->points;
	int which[3] = { 0, 1, 2 };

	for (int corner = 0; corner < poly.num_verts; corner++)
	{
		int const point = poly.vert_ind[corner];

		if (corner >= 4 || point < 0 || point >= shphd->numpoints)
		{
			return;
		}
	}

	if (poly.num_verts == 4 && cshp_ptr->uv_list[UVIndex].num_verts >= 4
		&& TriangleSize(points, poly.vert_ind[0], poly.vert_ind[2], poly.vert_ind[3]) > TriangleSize(points, poly.vert_ind[0], poly.vert_ind[1], poly.vert_ind[2]))
	{
		which[1] = 2;
		which[2] = 3;
	}

	float corners[9], coordinates[6];

	for (int i = 0; i < 3; i++)
	{
		int const corner = which[i];
		int const point = poly.vert_ind[corner];

		corners[i * 3 + 0] = (float)points[point * 3 + 0];
		corners[i * 3 + 1] = (float)points[point * 3 + 1];
		corners[i * 3 + 2] = (float)points[point * 3 + 2];
		coordinates[i * 2 + 0] = cshp_ptr->uv_list[UVIndex].vert[corner].u;
		coordinates[i * 2 + 1] = cshp_ptr->uv_list[UVIndex].vert[corner].v;
	}

	SurfaceTangent_Work(corners, coordinates, &shphd->sh_surfacetangents[polygon]);
}

// copy_to_shapeheader: copies one shape of the level file into a new SHAPEHEADER the game draws: its points, normals, polygons, picture
// places, its surface tangents and its pieces; a shape with no points or polygons is taken, said in the log, and drawn as nothing.
BOOL copy_to_shapeheader(
    RIFFHANDLE h,
    ChunkShape const &cshp,
    SHAPEHEADER  *&shphd,
    Chunk_With_Children *shape,
    int flags,
    int local_max_index,
    int *local_tex_index_nos,
    int /*listpos*/,
    const ChunkObject *object
)
{
	ChunkShape merged_cshp;
	const ChunkShape *cshp_ptr;

	if (shape->lookup_single_child("SHPMRGDT"))
	{
		merged_cshp = cshp;
		pre_process_shape(h, merged_cshp, shape, flags);
		cshp_ptr = &merged_cshp;
	}
	else
	{
		cshp_ptr = &cshp;
	}

	shphd = (SHAPEHEADER *) PoolAllocateMem(sizeof(SHAPEHEADER));
	memset(shphd, 0, sizeof(SHAPEHEADER));
	int i, j;
	int *tptr;
	// header data (note shapeheader is calloced)
	shphd->numpoints = cshp_ptr->num_verts;
	shphd->numitems = cshp_ptr->num_polys;

	// A shape with no points or no polygons is taken, as it always was, and drawn as nothing (kshape.cpp: ShapeHasNothingToDraw). It is said in the log, so that a level that carries one is known.
	static int shapesSaid = 0;   // (a shape is copied for each object that uses it: the first ten are said)

	if ((shphd->numitems <= 0 || shphd->numpoints <= 0) && shapesSaid++ < 10)
	{
		LogErrorStringC(("A shape of this level has no " + std::string(shphd->numpoints <= 0 ? "points" : "polygons") + " (points " + std::to_string(shphd->numpoints) + ", polygons " + std::to_string(shphd->numitems) + "): the game takes it and draws nothing of it.").c_str());
	}
	shphd->shaperadius = ScaledWithin(cshp_ptr->radius, local_scale, kScaledPlaceMost, "a shape's radius, at the level's scale");
	shphd->shapemaxx = ScaledWithin(cshp_ptr->max.x, local_scale, kScaledPlaceMost, "a shape's size, at the level's scale");
	shphd->shapeminx = ScaledWithin(cshp_ptr->min.x, local_scale, kScaledPlaceMost, "a shape's size, at the level's scale");
	shphd->shapemaxy = ScaledWithin(cshp_ptr->max.y, local_scale, kScaledPlaceMost, "a shape's size, at the level's scale");
	shphd->shapeminy = ScaledWithin(cshp_ptr->min.y, local_scale, kScaledPlaceMost, "a shape's size, at the level's scale");
	shphd->shapemaxz = ScaledWithin(cshp_ptr->max.z, local_scale, kScaledPlaceMost, "a shape's size, at the level's scale");
	shphd->shapeminz = ScaledWithin(cshp_ptr->min.z, local_scale, kScaledPlaceMost, "a shape's size, at the level's scale");
	// AllocateMem arrays
	shphd->points = (int **) PoolAllocateMem(sizeof(int *));
	*(shphd->points) = (int *) PoolAllocateMem(sizeof(int) * shphd->numpoints * 3);
	shphd->sh_vnormals = (int **) PoolAllocateMem(sizeof(int *));
	*(shphd->sh_vnormals) = (int *) PoolAllocateMem(sizeof(int) * shphd->numpoints * 3);
	shphd->sh_normals = (int **) PoolAllocateMem(sizeof(int *));
	*(shphd->sh_normals) = (int *) PoolAllocateMem(sizeof(int) * shphd->numitems * 3);

	// for textures
	if (cshp_ptr->num_uvs)
	{
		shphd->sh_textures = (int **) PoolAllocateMem(sizeof(int *) * cshp_ptr->num_uvs);
	}

	if (cshp_ptr->num_texfiles)
	{
		shphd->sh_localtextures = (char **) PoolAllocateMem(sizeof(char *) * (cshp_ptr->num_texfiles + 1));
	}

	int *item_list;
	shphd->items = (int **) PoolAllocateMem(sizeof(int *) * shphd->numitems);
	item_list = (int *) PoolAllocateMem(sizeof(int) * shphd->numitems * 9);
	tptr = *(shphd->points);
	static char buffer[100];

	/*
	    if (strcmp(h->fc->filename, buffer) != 0)
	    {
	        sprintf(buffer, "filename: %s numpoints: %d\n", h->fc->filename, shphd->numpoints);
	        OutputDebugString(buffer);
	    }
	*/
	if (object && local_scale != 1)
	{
		//convert from floating point to integers using world coordinates  in an attempt to stop
		//tears from being generated
		ChunkVector object_float;
		object_float.x = (double)object->location.x;
		object_float.y = (double)object->location.y;
		object_float.z = (double)object->location.z;
		VECTORCH object_int;
		object_int.vx = ScaledWithin(object_float.x, local_scale, kScaledPlaceMost, "a place, at the level's scale");
		object_int.vy = ScaledWithin(object_float.y, local_scale, kScaledPlaceMost, "a place, at the level's scale");
		object_int.vz = ScaledWithin(object_float.z, local_scale, kScaledPlaceMost, "a place, at the level's scale");

		for (i = 0; i < shphd->numpoints; i++)
		{
			tptr[i * 3] = ScaledWithin((cshp_ptr->v_list[i].x + object_float.x), local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
			tptr[i * 3 + 1] = ScaledWithin((cshp_ptr->v_list[i].y + object_float.y), local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
			tptr[i * 3 + 2] = ScaledWithin((cshp_ptr->v_list[i].z + object_float.z), local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
			tptr[i * 3] -= object_int.vx;
			tptr[i * 3 + 1] -= object_int.vy;
			tptr[i * 3 + 2] -= object_int.vz;
		}
	}
	else
	{
		for (i = 0; i < shphd->numpoints; i++)
		{
			tptr[i * 3] = ScaledWithin(cshp_ptr->v_list[i].x, local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
			tptr[i * 3 + 1] = ScaledWithin(cshp_ptr->v_list[i].y, local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
			tptr[i * 3 + 2] = ScaledWithin(cshp_ptr->v_list[i].z, local_scale, kScaledSpanMost, "a shape's point, at the level's scale");
		}
	}

	tptr = *(shphd->sh_vnormals);

	for (i = 0; i < shphd->numpoints; i++)
	{
		tptr[i * 3]     = (int)(cshp_ptr->v_normal_list[i].x * ONE_FIXED);
		tptr[i * 3 + 1] = (int)(cshp_ptr->v_normal_list[i].y * ONE_FIXED);
		tptr[i * 3 + 2] = (int)(cshp_ptr->v_normal_list[i].z * ONE_FIXED);
	}

	tptr = *(shphd->sh_normals);

	for (i = 0; i < shphd->numitems; i++)
	{
		tptr[i * 3]     = (int)(cshp_ptr->p_normal_list[i].x * ONE_FIXED);
		tptr[i * 3 + 1] = (int)(cshp_ptr->p_normal_list[i].y * ONE_FIXED);
		tptr[i * 3 + 2] = (int)(cshp_ptr->p_normal_list[i].z * ONE_FIXED);
	}

	for (i = 0; i < shphd->numitems; i++)
	{
		shphd->items[i] = &item_list[i * 9];
	}

	int *uv_imnums = 0;

	if (cshp_ptr->num_uvs)
	{
		uv_imnums = new int[cshp_ptr->num_uvs];

		for (i = 0; i < cshp_ptr->num_uvs; ++i)
		{
			uv_imnums[i] = -1;
			shphd->sh_textures[i] = 0;
		}

		// nothing else remembers how long these lists are once the shape is built
		shphd->sh_uvlistlengths = (int *) PoolAllocateMem(sizeof(int) * cshp_ptr->num_uvs);

		if (shphd->sh_uvlistlengths)
		{
			memset(shphd->sh_uvlistlengths, 0, sizeof(int) * cshp_ptr->num_uvs);
			shphd->sh_numuvlists = cshp_ptr->num_uvs;
		}
	}

	shphd->sh_surfacetangents = (SurfaceTangent *) PoolAllocateMem(sizeof(SurfaceTangent) * shphd->numitems);

	if (shphd->sh_surfacetangents)
	{
		memset(shphd->sh_surfacetangents, 0, sizeof(SurfaceTangent) * shphd->numitems);
	}

	for (i = 0; i < shphd->numitems; i++)
	{
		item_list[i * 9] = (cshp_ptr->poly_list[i].engine_type);
		item_list[i * 9 + 1] = (cshp_ptr->poly_list[i].normal_index * 3);
		item_list[i * 9 + 2] = (cshp_ptr->poly_list[i].flags&~ChunkInternalItemFlags);
		item_list[i * 9 + 3] = (cshp_ptr->poly_list[i].colour);

		if (is_textured(item_list[i * 9]) && !(item_list[i * 9 + 3] & 0x8000))
		{
			int texno = item_list[i * 9 + 3] & 0x7fff;
			int UVIndex = item_list[i * 9 + 3] >> 16;

			// A level with no list of pictures (no BMPNAMES) has no list of picture numbers: each of its textured polygons is one whose picture isn't
			// known, and goes on as a line below (tests/level_pictures_test.cpp, 5)
			if (local_tex_index_nos &&
			    texno <= local_max_index &&
			    local_tex_index_nos[texno] != -1 &&
			    cshp_ptr->uv_list[UVIndex].num_verts)
			{
				item_list[i * 9 + 3] &= 0xffff0000;
				uv_imnums[item_list[i * 9 + 3] >> 16] = local_tex_index_nos[texno];
				item_list[i * 9 + 3] += local_tex_index_nos[texno];
				shphd->sh_textures[UVIndex] = (int *) PoolAllocateMem(sizeof(int) * cshp_ptr->uv_list[UVIndex].num_verts * 2);

				if (shphd->sh_uvlistlengths)
				{
					shphd->sh_uvlistlengths[UVIndex] = cshp_ptr->uv_list[UVIndex].num_verts;
				}

				for (j = 0; j < cshp_ptr->uv_list[UVIndex].num_verts; j++)
				{
					(shphd->sh_textures[UVIndex])[(j * 2)] = (int)cshp_ptr->uv_list[UVIndex].vert[j].u; //ProcessUVCoord(h, UVC_POLY_U, (int)cshp_ptr->uv_list[UVIndex].vert[j].u, uv_imnums[UVIndex]);
					(shphd->sh_textures[UVIndex])[(j * 2) + 1] = (int)cshp_ptr->uv_list[UVIndex].vert[j].v; //ProcessUVCoord(h, UVC_POLY_V, (int)cshp_ptr->uv_list[UVIndex].vert[j].v, uv_imnums[UVIndex]);
				}

				work_out_polygon_tangent(shphd, cshp_ptr, i, UVIndex);
			}
			else
			{
				item_list[i * 9] = I_Polyline;
				item_list[i * 9 + 2] = (cshp_ptr->poly_list[i].flags&~ChunkInternalItemFlags) | iflag_nolight;
				item_list[i * 9 + 3] = 0xffffffff;

				if (editorCountingLevel)
				{
					EditorPolygonsWithoutPicture++;
				}
			}
		}

		for (j = 0; j < cshp_ptr->poly_list[i].num_verts; j++)
			//  item_list[i*9 + 4 +j] = (cshp_ptr->poly_list[i].vert_ind[j] *3);
			/* KJL 12:21:58 9/17/97 - I've removed the annoying *3 */
		{
			item_list[i * 9 + 4 + j] = (cshp_ptr->poly_list[i].vert_ind[j]);
		}

		for (; j < 5; j++)
		{
			item_list[i * 9 + 4 + j] = -1;
		}
	}

	delete[] uv_imnums;

	if (cshp_ptr->num_texfiles)
	{
		for (i = 0; i < cshp_ptr->num_texfiles; i++)
		{
			size_t const texture_fn_size = strlen(cshp_ptr->texture_fns[i]) + 1;
			shphd->sh_localtextures[i] = (char *) PoolAllocateMem(sizeof(char) * texture_fn_size);
			memcpy(shphd->sh_localtextures[i], cshp_ptr->texture_fns[i], texture_fn_size);
		}

		shphd->sh_localtextures[i] = 0;
	}

	SHAPEINSTR *instruct = (SHAPEINSTR *)PoolAllocateMem(sizeof(SHAPEINSTR) * 6);
	shphd->sh_instruction = instruct;
	instruct[0].sh_instr = I_ShapePoints;                                           /*I_shapepoints*/
	instruct[0].sh_numitems = shphd->numpoints;
	instruct[0].sh_instr_data = shphd->points;
	instruct[1].sh_instr = I_ShapeNormals;                                          /*I_shapenormals*/
	instruct[1].sh_numitems = shphd->numitems;
	instruct[1].sh_instr_data = shphd->sh_normals;
	instruct[2].sh_instr = I_ShapeProject;                                          /*I_shapeproject*/
	instruct[2].sh_numitems = shphd->numpoints;
	instruct[2].sh_instr_data = shphd->points;
	instruct[3].sh_instr = I_ShapeVNormals;                                          /*I_shapevnormals*/
	instruct[3].sh_numitems = shphd->numpoints;
	instruct[3].sh_instr_data = shphd->sh_vnormals;
	instruct[4].sh_instr = I_ShapeItems;
	instruct[4].sh_numitems = shphd->numitems;
	instruct[4].sh_instr_data = shphd->items;
	instruct[5].sh_instr = I_ShapeEnd;                                              /*I_shapeEND*/
	instruct[5].sh_numitems = 0;
	instruct[5].sh_instr_data = 0;
	Chunk *pchAnim = shape->lookup_single_child("TEXTANIM");

	if (pchAnim)
	{
		Animation_Chunk *ac = (Animation_Chunk *)pchAnim;
		Shape_Merge_Data_Chunk *smdc = 0;
		Chunk *pCh = shape->lookup_single_child("SHPMRGDT");

		if (pCh)
		{
			smdc = (Shape_Merge_Data_Chunk *)pCh;
		}

		// The one cast to a whole shape left here, and it holds: a sub-shape with texture animation (TEXTANIM) refuses the level
		// (Shape_Sub_Shape_Chunk::post_input_processing, chunk_shape.cpp), so only a shape gets this far with one
		SetupAnimatedTextures((Shape_Chunk *)shape, shphd, ac, smdc, local_max_index, local_tex_index_nos);
	}

	if (shape->count_children("ANIMSEQU"))
	{
		Shape_Merge_Data_Chunk *smdc = 0;
		Chunk *pCh = shape->lookup_single_child("SHPMRGDT");

		if (pCh)
		{
			smdc = (Shape_Merge_Data_Chunk *)pCh;
		}

		SetupAnimatingShape(shape, shphd, smdc);
	}

	return TRUE;
}

BOOL tex_merge_polys(ChunkPoly &p1, ChunkPoly &p2, ChunkPoly &p, ChunkShape &shp, int * /*mgd*/)
{
	int j;

	if (p1.engine_type != p2.engine_type)
	{
		return(FALSE);
	}

	if ((p1.colour & 0xffff) != (p2.colour & 0xffff))
	{
		return(FALSE);
	}

	if (p1.flags != p2.flags)
	{
		return(FALSE);
	}

	int p1_uvind = p1.colour >> 16;
	int p2_uvind = p2.colour >> 16;
	ChunkUV_List uv;
	p = p1;
	p.num_verts = 4;
	uv.num_verts = 4;
	int num_ins = 0;
	int p_onv = 0;
	int new_p_onv;
	int *p_on = p1.vert_ind;
	int *p_oth = p2.vert_ind;
	int *temp;
	ChunkUV *uv_on = shp.uv_list[p1_uvind].vert;
	ChunkUV *uv_oth = shp.uv_list[p2_uvind].vert;
	ChunkUV *uvtemp;

	while (num_ins < 4)
	{
		uv.vert[num_ins] = uv_on[p_onv];
		p.vert_ind[num_ins++] = p_on[p_onv];

		for (j = 0; j < 3; j++)
		{
			if (p_on[p_onv] == p_oth[j] &&
			    (uv_on[p_onv].u != uv_oth[j].u || uv_on[p_onv].v != uv_oth[j].v))
			{
				return(FALSE);
			}

			if (p_on[p_onv] == p_oth[j])
			{
				break;
			}
		}

		if (j == 3)
		{
			p_onv = (p_onv + 1) % 3;
		}
		else
		{
			new_p_onv = j;

			for (j = 0; j < 3; j++)
			{
				if (p_on[(p_onv + 1) % 3] == p_oth[j] &&
				    (uv_on[(p_onv + 1) % 3].u != uv_oth[j].u || uv_on[(p_onv + 1) % 3].v != uv_oth[j].v))
				{
					return (FALSE);
				}

				if (p_on[(p_onv + 1) % 3] == p_oth[j])
				{
					break;
				}
			}

			if (j == 3)
			{
				p_onv = (p_onv + 1) % 3;
			}
			else
			{
				temp = p_on;
				p_on = p_oth;
				p_oth = temp;
				p_onv = (new_p_onv + 1) % 3;
				uvtemp = uv_on;
				uv_on = uv_oth;
				uv_oth = uvtemp;
			}
		}
	}

	shp.uv_list[p1_uvind] = uv;
	return(TRUE);
}

BOOL merge_polys(ChunkPoly &p1, ChunkPoly &p2, ChunkPoly &p, int * /*mgd*/)
{
	int j;

	if (p1.engine_type != p2.engine_type)
	{
		return(FALSE);
	}

	if (p1.colour != p2.colour)
	{
		return(FALSE);
	}

	if (p1.flags != p2.flags)
	{
		return(FALSE);
	}

	p = p1;
	p.num_verts = 4;
	int num_ins = 0;
	int p_onv = 0;
	int new_p_onv;
	int *p_on = p1.vert_ind;
	int *p_oth = p2.vert_ind;
	int *temp;

	while (num_ins < 4)
	{
		p.vert_ind[num_ins++] = p_on[p_onv];

		for (j = 0; j < 3; j++)
		{
			if (p_on[p_onv] == p_oth[j])
			{
				break;
			}
		}

		if (j == 3)
		{
			p_onv = (p_onv + 1) % 3;
		}
		else
		{
			new_p_onv = j;

			for (j = 0; j < 3; j++)
			{
				if (p_on[(p_onv + 1) % 3] == p_oth[j])
				{
					break;
				}
			}

			if (j == 3)
			{
				p_onv = (p_onv + 1) % 3;
			}
			else
			{
				temp = p_on;
				p_on = p_oth;
				p_oth = temp;
				p_onv = (new_p_onv + 1) % 3;
			}
		}
	}

	return(TRUE);
}


// merge_polygons_in_chunkshape: joins the pairs of triangles the shape's merge data names into four-cornered polygons, where the two lie
// flat together. The merge data was checked as it was read (merge_data_is_valid, chunk_shape.cpp: one partner each, both ways).
void merge_polygons_in_chunkshape(ChunkShape &shp, Shape_Merge_Data_Chunk *smdc)
{
	int *mgd = smdc->merge_data;
	int p_no = 0;
	ChunkPoly *new_polys = new ChunkPoly [shp.num_polys];
	ChunkVectorFloat *new_pnorms = new ChunkVectorFloat [shp.num_polys];

	for (int i = 0; i < shp.num_polys; i++)
	{
		if (mgd[i] == -1)
		{
			new_polys[p_no] = shp.poly_list[i];
			new_polys[p_no].normal_index = p_no;
			new_pnorms[p_no] = shp.p_normal_list[i];
			p_no ++;
		}
		else if (mgd[i] > i)
		{
			ChunkPoly p;
			BOOL merged = FALSE;
			//make sure points are within 10mm of being planar
			int mpoly = mgd[i];
			//find the 'unique vertex' in the second triangle
			int j, k;

			for (j = 0; j < 3; j++)
			{
				for (k = 0; k < 3; k++)
				{
					if (shp.poly_list[mpoly].vert_ind[j] == shp.poly_list[i].vert_ind[k])
					{
						break;
					}
				}

				if (k == 3)
				{
					break;
				}
			}

			GLOBALASSERT(j != 3);
			int vert1 = shp.poly_list[mpoly].vert_ind[j];
			int vert2 = shp.poly_list[mpoly].vert_ind[(j + 1) % 3];
			ChunkVectorInt diff = shp.v_list[vert1] - shp.v_list[vert2];
			ChunkVectorFloat *norm = &shp.p_normal_list[i];
			//take the dot product of the normal and the difference to find the distance form the first
			//triangles plane
			float distance = (float)diff.x * norm->x + (float)diff.y * norm->y + (float)diff.z * norm->z;

			if (distance > -1 && distance < 1)
			{
				if (is_textured(shp.poly_list[i].engine_type))
				{
					merged = tex_merge_polys(shp.poly_list[i], shp.poly_list[mgd[i]], p, shp, mgd);
				}
				else
				{
					merged = merge_polys(shp.poly_list[i], shp.poly_list[mgd[i]], p, mgd);
				}
			}

			if (merged)
			{
				p.normal_index = p_no;
				new_polys[p_no] = p;
				new_pnorms[p_no] = shp.p_normal_list[i];
				p_no++;
			}
			else
			{
				new_polys[p_no] = shp.poly_list[i];
				new_polys[p_no].normal_index = p_no;
				new_pnorms[p_no] = shp.p_normal_list[i];
				p_no ++;
				new_polys[p_no] = shp.poly_list[mgd[i]];
				new_polys[p_no].normal_index = p_no;
				new_pnorms[p_no] = shp.p_normal_list[mgd[i]];
				p_no ++;
			}
		}
	}

	delete[] shp.poly_list;
	delete[] shp.p_normal_list;
	shp.poly_list = new_polys;
	shp.p_normal_list = new_pnorms;
	shp.num_polys = p_no;
}
