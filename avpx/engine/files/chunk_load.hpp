// AvP port by Barry Duncan.
// Modified 2026-11-04 for the AvP port:
//   removed the code that read a shape stored in a level as a raw copy of memory
//   a level file can only ask for so many pictures, so its handle keeps count
// Modified 2026-12-06 for the AvP port:
//   added ShapeCopyBytes, what a file's shapes take once copied, and BytesPlus and BytesTimes, the sums it adds them up with

#ifndef _chnkload_hpp
#define _chnkload_hpp 1

#include <limits.h>   // ULLONG_MAX, where BytesPlus and BytesTimes stop (added 2026-12-06 for the AvP port)

#include "chunk_load.h"
#include "TextureManager.h"
#include "chunk.hpp"
#include "chunk_shape.hpp"
#include "chunk_object.hpp"
#include "bitmap_names.hpp"
#include "projload.hpp"

class Sprite_Header_Chunk;

// copy_to_module: one object of the file made a module of the scene (chunk_load.cpp).
extern void copy_to_module (Object_Chunk * ob, int mod_pos, int shplst_pos);

// copy_to_shapeheader: one shape of the file copied into a shape the game draws (chunk_load.cpp).
extern BOOL copy_to_shapeheader (
							RIFFHANDLE,
							ChunkShape const & cshp,
							SHAPEHEADER *& shphd,
							Chunk_With_Children * shape,
							int flags,
							int local_max_index,
							int * local_tex_index_nos,
							int listpos = GLS_NOTINLIST,
							const ChunkObject* object=0	  //object used so that conversion from float to int can be done in world coordinates
							);

// merge_polygons_in_chunkshape: joins the shape's pairs of triangles (chunk_load.cpp).
extern void merge_polygons_in_chunkshape (ChunkShape & shp, Shape_Merge_Data_Chunk * smdc);

extern File_Chunk * Env_Chunk;   // the level's own file

extern double local_scale;   // the level's scale

// copies shape to msl
#if SupportMorphing && LOAD_MORPH_SHAPES
// CTM_ReturnType: what copy_to_mainshapelist gives back: with morphing loaded, where the shape's frames start and where it is in the
// list, and its morph; otherwise its place in the list.
typedef struct
{
	int start_list_pos;
	int main_list_pos;
	MORPHCTRL * mc;

} CTM_ReturnType;   // see above
#else
typedef int CTM_ReturnType;   // its place in the list
#endif

CTM_ReturnType copy_to_mainshapelist(RIFFHANDLE,  Shape_Chunk *, int flags,const ChunkObject* object=0);   // see above

// copies sprite to msl
int copy_sprite_to_mainshapelist(RIFFHANDLE, Sprite_Header_Chunk *, int flags);

// hook to load a bitmap - so you can load them from test directories, etc. should return tex index
extern texID_t load_rif_bitmap (char const * fname, BMPN_Flags flags);

// project specific shape pre processing - usually merge polys
extern void pre_process_shape (RIFFHANDLE, ChunkShape &, Chunk_With_Children * shape_chunk, int flags);

// HOW MUCH A FILE'S SHAPES TAKE ONCE COPIED (added 2026-12-06 for the AvP port). The most that copying this file's shapes into the
// game can ask for, in bytes: a copy of each shape for every object that uses it, and one of each shape no object uses. Its comment
// in chunk_load.cpp says how it's counted. try_load_rif and load_rif_non_env refuse a file whose total is more than
// MostShapeCopyBytesForALevel (chunk.hpp).
unsigned long long ShapeCopyBytes(File_Chunk * file);

// A sum and a product of numbers of bytes, for ShapeCopyBytes. One too big to hold stays at the largest number there is, so it's
// refused like any total past the most, and never comes back round to a small one. (Added 2026-12-06 for the AvP port.)
inline unsigned long long BytesPlus(unsigned long long a, unsigned long long b)
{
	return a > ULLONG_MAX - b ? ULLONG_MAX : a + b;
}

inline unsigned long long BytesTimes(unsigned long long a, unsigned long long b)   // see above
{
	return a != 0 && b > ULLONG_MAX / a ? ULLONG_MAX : a * b;
}

// _RifHandle: one loaded level file as the game holds it: the file, its environment, where its palette is, the shapes it copied, and
// its pictures' numbers.
struct _RifHandle : Project_RifHandle
{
	File_Chunk * fc;
	Environment_Data_Chunk * envd;
	Chunk_With_Children * palparent;
	List<int> shape_nums;
	int max_index;
	int * tex_index_nos;
	int pictures_asked_for;       // how many pictures this file has asked for so far: see LoadPictureItNames in chunk_load.cpp
	bool said_too_many_pictures;  // so that the log says so once, not once for every name

	~_RifHandle()   // nothing to let go here: the loader lets each part go
		{}
	_RifHandle()   // none of it yet
		: fc(0)
		, envd(0)
		, palparent(0)
		, max_index(0)
		, tex_index_nos(0)
		, pictures_asked_for(0)
		, said_too_many_pictures(false)
		{}
};

#endif
