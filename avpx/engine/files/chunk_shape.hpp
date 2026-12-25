// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   a shape's number may be up to 2^30 - 1, where it was 65,535: a community map numbers its shapes past it
//   a chunk of texture coordinates' list and count are no longer const: a shape's repair of a shared list gives it a longer list
// Modified 2026-12-06 for the AvP port:
//   its two friends RIF_File_Chunk are gone with their class (mishchnk.cpp)
// Modified 2026-11-03 for the AvP port:
//   removed code and declarations only the level editor used: the game itself never runs them; added a
//   check on the shape numbers a level file gives, and on the numbers that give a shape's size
//   removed the class that read a shape stored in a level as a raw copy of memory
//   removed the shapes made for the PlayStation and Saturn
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   an animation that can't be used is thrown away by the function that makes it, once it's whole, not inside its own constructor (2026-12-06)
//   an animation frame's lists of points and normals, and an animation's and a frame's names, are given back by their own chunks
//   when the animation never took them (2026-12-06)
//   a morph lists its sub-shapes once while its chunks of frames load, for them to find their sub-shapes in (2026-12-06)

#ifndef _shpchunk_hpp
#define _shpchunk_hpp 1

#include <string>
#include "chunk.hpp"

#include "chunk_type.hpp"
#include "mishchnk.hpp"

// shape flags

#define SHAPE_FLAG_PALETTISED		0x0000100
#define SHAPE_FLAG_USEZSP			0x0000200
#define SHAPE_FLAG_USEAUGZS			0x0000400
#define SHAPE_FLAG_USEAUGZSL		0x0000800
#define SHAPE_FLAG_EXTERNALFILE		0x0001000
#define SHAPE_FLAG_RECENTRED		0x0002000


#define SHAPE_FLAG_UNSTABLEBOUND_ZPOS 0x00004000
#define SHAPE_FLAG_UNSTABLEBOUND_ZNEG 0x00008000
#define SHAPE_FLAG_UNSTABLEBOUND_YPOS 0x00010000
#define SHAPE_FLAG_UNSTABLEBOUND_YNEG 0x00020000
#define SHAPE_FLAG_UNSTABLEBOUND_XPOS 0x00040000
#define SHAPE_FLAG_UNSTABLEBOUND_XNEG 0x00080000

//flags that need to be removed before being copied into the shapeheaders
#define ChunkInternalItemFlags 0x00000000

class Object_Chunk;
class Shape_Header_Chunk;
class Anim_Shape_Frame_Chunk;
// flags structure

// The shape chunk contains and handles all the interface data for the
// child chunks that it recognises in ChunkShape

/*--------------------------------------------------------------------**
** N.B. all changes to shape formats should be made to the sub shapes **
**--------------------------------------------------------------------*/

// Shape_Chunk: one shape of a level file (REBSHAPE): its header, points, normals, polygons, picture places and the chunks that go with them, read whole into one ChunkShape.
class Shape_Chunk : public Lockable_Chunk_With_Children
{
public:

	// constructor from buffer
	Shape_Chunk (Chunk_With_Children * parent, const char *, size_t);

	// says whether the numbers that give this shape's size can be real. See the function itself.
	bool numbers_are_valid();
	// after numbers_are_valid: makes each normal longer than one exactly one long, the same way, and says so in the level's log under this
	// shape's number. Gives back how many. See make_shape_normals_one_long in chunk_shape.cpp (Tao 3, added 2026-12-02)
	int make_long_normals_one_long(int shape_number);
	bool points_fit_box();   // whether every point lies inside the box of the module that uses the shape
	// Turns round each axis of the shape's box whose largest number is below its smallest, and says how many it turned. See the function itself.
	int put_box_right_way_round();
	// The line the level's log gets when this module shape's points don't all lie in its box: the shape's number, the first point outside it, the axis and the box
	// on that axis. Empty when they all do.
	std::string box_refusal_line(int shape_number);

	// I want the external file load to be as transparent as possible
	// i.e. we have a shape which is loaded as usaul - it should then
	// load the shape which is its main copy and copy itself over !!!

	// Problems will be encountered with the texturing data though -
	// but this stuff should onyl be worked with with a hardware
	// accelerator - so that should solve many of the problems

	// destructor
	virtual ~Shape_Chunk();

	const ChunkShape shape_data;

	Shape_Header_Chunk * get_header();   // its header chunk, or none

	List<Object_Chunk *> const & list_assoc_objs();   // the objects that use this shape

	BOOL assoc_with_object(Object_Chunk *);   // one more object uses it

	BOOL deassoc_with_object(Object_Chunk *);   // an object no longer uses it

	// destroy all auxiliary chunks
	// that is all except the header and the chunkshape
	void destroy_auxiliary_chunks();

	// functions for the locking functionality

	void set_lock_user(char *);   // writes the user's name into its header

	virtual void post_input_processing();   // finishes once the whole file is read


	BOOL inc_v_no();   // its header's version number one more

	BOOL same_and_updated(Shape_Chunk &);   // whether another chunk is this shape, updated

	BOOL assoc_with_object_list(File_Chunk *);   // joins the objects of the file that use it

	// THIS IS A HACK, DO NOT USE AFTER AVP AUGUST DEMO

	BOOL has_door;

private:

	friend class Object_Chunk;
	friend class Shape_Vertex_Chunk;
	friend class Shape_Vertex_Normal_Chunk;
	friend class Shape_Polygon_Normal_Chunk;
	friend class Shape_Polygon_Chunk;
	friend class Shape_Texture_Filenames_Chunk;
	friend class Shape_UV_Coord_Chunk;
	friend class Shape_Header_Chunk;
	friend class Shape_External_File_Chunk;
	friend class File_Chunk;
	friend class Shape_Centre_Chunk;

	ChunkShape * shape_data_store;

	static int max_id; // for id checking

};

///////////////////////////////////////////////

class Shape_Sub_Shape_Header_Chunk;

// Shape_Sub_Shape_Chunk: a second shape held inside a shape: its own header, points and polygons.
class Shape_Sub_Shape_Chunk : public Chunk_With_Children
{
public:

	// constructor from buffer
	Shape_Sub_Shape_Chunk (Chunk_With_Children * parent, const char *, size_t);

	// destructor
	virtual ~Shape_Sub_Shape_Chunk();

	const ChunkShape shape_data;

	Shape_Sub_Shape_Header_Chunk * get_header();   // its header chunk, or none

	const char * get_shape_name();   // its name, or none


	// refuses the level if the numbers that give this sub-shape's size can't be real
	virtual void post_input_processing();

	// Number stored for list_pos when loading

	int list_pos_number;

private:

	friend class Shape_Vertex_Chunk;
	friend class Shape_Vertex_Normal_Chunk;
	friend class Shape_Polygon_Normal_Chunk;
	friend class Shape_Polygon_Chunk;
	friend class Shape_Texture_Filenames_Chunk;
	friend class Shape_UV_Coord_Chunk;
	friend class Shape_Sub_Shape_Header_Chunk;
	friend class Shape_Centre_Chunk;

	ChunkShape * shape_data_store;

};

///////////////////////////////////////////////

// Shape_Sub_Shape_Header_Chunk: a sub-shape's header: its counts, flags and name.
class Shape_Sub_Shape_Header_Chunk : public Chunk
{
public:
	// constructor from buffer
	Shape_Sub_Shape_Header_Chunk (Shape_Sub_Shape_Chunk * parent, const char * pdata, size_t psize);

	~Shape_Sub_Shape_Header_Chunk();   // lets what it holds go

	virtual size_t size_chunk ();   // how many bytes it takes written, its heading included

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	const ChunkShape * const shape_data;

	int file_id_num;

	int flags;

private:

	friend class Shape_Sub_Shape_Chunk;
	friend class Shape_Morphing_Frame_Data_Chunk;




};


///////////////////////////////////////////////
#define AnimCentreFlag_CentreSetByUser		0x00000001  //centre should not be recalculated from the extents of the sequences

// Anim_Shape_Centre_Chunk: the centre an animated shape's frames turn about.
class Anim_Shape_Centre_Chunk : public Chunk
{
	public:
	Anim_Shape_Centre_Chunk(Chunk_With_Children* const parent,const char*,size_t const);   // reads it from its bytes in the file
	Anim_Shape_Centre_Chunk(Chunk_With_Children* const parent);   // a new one, at no centre

	ChunkVectorInt Centre;
	int flags;
	int pad2;

	virtual void fill_data_block(char* data_start);   // writes its bytes into a block
	virtual size_t size_chunk();   // how many bytes it takes written, its heading included
};
///////////////////////////////////////////////
class Anim_Shape_Sequence_Chunk :public Chunk_With_Children
{
	public:
//if the first constructor is used then the vertex normals and extents won't be calculated
//unless the post_input_processing function is called
	Anim_Shape_Sequence_Chunk(Chunk_With_Children* const parent,const char*,size_t const);

	// Makes an animation from its chunk in a level file, for DynCreate (chunk.cpp), as RIF_IMPLEMENT_DYNCREATE's own function would.
	// One that can't be used is thrown away here, once it's whole, and this gives back 0. (Added 2026-12-06 for the AvP port: it used
	// to delete itself inside its own constructor, and DynCreate then gave back the memory it had been in.)
	static Chunk * MakeFromFile(Chunk_With_Children * parent, const char * data);

	virtual void post_input_processing();   // finishes once the whole file is read

	const ChunkAnimSequence sequence_data;

	void set_sequence_flags(int flags);   // sets the flags of the sequence
	void set_frame_flags(int frameno,int flags);   // sets the flags of one of its frames

	void GenerateInterpolatedFrames();   // makes the frames between two marked to be worked out

	private :
	ChunkAnimSequence *sequence_data_store;

	int ConstructSequenceDataFromChildren();//copies everyting into the sequence_data

	// Whether ConstructSequenceDataFromChildren made a sequence the game can use (MakeFromFile). (Added 2026-12-06 for the AvP port.)
	bool usable;
};

///////////////////////////////////////////////
class Anim_Shape_Sequence_Data_Chunk:public Chunk
{
	public:
	Anim_Shape_Sequence_Data_Chunk(Anim_Shape_Sequence_Chunk* const parent,const char*,size_t const);   // reads it from its bytes in the file
	~Anim_Shape_Sequence_Data_Chunk();   // lets what it holds go

	private:
	friend class Anim_Shape_Sequence_Chunk;

	int SequenceNum;
	int flags,pad2,pad3,pad4;
	char* name;

	// Whether name is still this chunk's to give back. The animation takes it (Anim_Shape_Sequence_Chunk::
	// ConstructSequenceDataFromChildren) and gives it back from then on (ChunkAnimSequence); an animation that stops before that, or a
	// second of these chunks, never took it. (Added 2026-12-06 for the AvP port.)
	bool owns_name = false;

	virtual size_t size_chunk();   // how many bytes it takes written, its heading included

	virtual void fill_data_block(char* data_start);   // writes its bytes into a block
};

///////////////////////////////////////////////
class Anim_Shape_Frame_Chunk : public Chunk_With_Children
{
	public:
	Anim_Shape_Frame_Chunk(Anim_Shape_Sequence_Chunk* const parent,const char*,size_t const);   // reads it from its bytes in the file
};

///////////////////////////////////////////////
class Anim_Shape_Frame_Data_Chunk : public Chunk
{
	public:
	Anim_Shape_Frame_Data_Chunk(Anim_Shape_Frame_Chunk* const parent,const char*,size_t const);   // reads it from its bytes in the file
	~Anim_Shape_Frame_Data_Chunk();   // lets what it holds go

	private:
	friend class Anim_Shape_Frame_Chunk;
	friend class Anim_Shape_Sequence_Chunk;

	int FrameNum;
	int flags,num_interp_frames,pad3,pad4;
	char* name;//name of asc file for frame

	// Whether name is still this chunk's to give back. The animation takes it for the frame (Anim_Shape_Sequence_Chunk::
	// ConstructSequenceDataFromChildren), and the frame gives it back from then on (ChunkAnimFrame); an animation that stops before
	// this frame, or a second of these chunks in a frame, never took it. (Added 2026-12-06 for the AvP port.)
	bool owns_name = false;

	virtual size_t size_chunk();   // how many bytes it takes written, its heading included

	virtual void fill_data_block(char* data_start);   // writes its bytes into a block
};
///////////////////////////////////////////////
class Anim_Shape_Alternate_Texturing_Chunk : public Chunk_With_Children
{
	public :
	Anim_Shape_Alternate_Texturing_Chunk(Chunk_With_Children* const parent,const char*,size_t const);   // reads it from its bytes in the file
	// a new one (ASALTTEX), with no other pictures yet
	Anim_Shape_Alternate_Texturing_Chunk(Chunk_With_Children* const parent)
	:Chunk_With_Children(parent,"ASALTTEX")
	{}
};
///////////////////////////////////////////////
class Poly_Not_In_Bounding_Box_Chunk : public Chunk
{
	public :
	Poly_Not_In_Bounding_Box_Chunk(Chunk_With_Children* const parent,const char*,size_t const);   // reads it from its bytes in the file
	Poly_Not_In_Bounding_Box_Chunk(Chunk_With_Children* const parent);   // a new one, with no polygons on its list

	virtual size_t size_chunk();   // how many bytes it takes written, its heading included

	virtual void fill_data_block(char* data_start);   // writes its bytes into a block


	List<int> poly_no;
	int pad1,pad2;
};
///////////////////////////////////////////////

// Shape_Vertex_Chunk: a shape's points (SHPRAWVT), three whole numbers each.
class Shape_Vertex_Chunk : public Chunk
{
public:


	// How many bytes it takes written, its heading included.
	virtual size_t size_chunk ()
	{
		return (chunk_size = (12 + (num_verts*sizeof(ChunkVectorInt))));
	}

	virtual BOOL output_chunk (HANDLE &);   // writes it to a file

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	const ChunkVectorInt * const vert_data;

	const int num_verts;

	// constructor from buffer
	Shape_Vertex_Chunk (Shape_Sub_Shape_Chunk * parent, const char * vtdata, size_t vtsize);
	Shape_Vertex_Chunk (Shape_Chunk * parent, const char * vtdata, size_t vtsize);   // reads them from its bytes in the file
	Shape_Vertex_Chunk (Anim_Shape_Frame_Chunk * parent, const char * vtdata, size_t vtsize);   // reads them for a frame of an animation
	~Shape_Vertex_Chunk ();   // lets what it holds go
private:

	friend class Shape_Chunk;
	friend class Shape_Sub_Shape_Chunk;
	friend class Anim_Shape_Frame_Chunk;
	friend class Anim_Shape_Sequence_Chunk;

	// Whether vert_data is still this chunk's to give back. Only an animation frame's own list is, until the animation takes it for
	// the frame (Anim_Shape_Sequence_Chunk::ConstructSequenceDataFromChildren), and the frame gives it back from then on
	// (ChunkAnimFrame); an animation that stops before this frame never took it. A shape's list is its shape's (ChunkShape), and
	// one made from data is someone else's. (Added 2026-12-06 for the AvP port.)
	bool owns_points = false;


	// constructor from data
	Shape_Vertex_Chunk (Shape_Sub_Shape_Chunk * parent, int n_verts)
	: Chunk (parent, "SHPRAWVT"),
	vert_data (parent->shape_data_store->v_list), num_verts (n_verts)
	{}

	// the shape's own points, n_verts of them, to be written
	Shape_Vertex_Chunk (Shape_Chunk * parent, int n_verts)
	: Chunk (parent, "SHPRAWVT"),
	vert_data (parent->shape_data_store->v_list), num_verts (n_verts)
	{}

	// a frame's points, to be written
	Shape_Vertex_Chunk (Anim_Shape_Frame_Chunk * parent,ChunkVectorInt* v_list ,int n_verts)
	: Chunk (parent, "SHPRAWVT"),
	vert_data (v_list), num_verts (n_verts)
	{}

};


///////////////////////////////////////////////

// Shape_Vertex_Normal_Chunk: the way each point of a shape faces (SHPVNORM).
class Shape_Vertex_Normal_Chunk: public Chunk
{
public:
	// constructor from buffer
	Shape_Vertex_Normal_Chunk (Shape_Sub_Shape_Chunk * parent, const char * vtdata, size_t vtsize);
	Shape_Vertex_Normal_Chunk (Shape_Chunk * parent, const char * vtdata, size_t vtsize);   // reads them from its bytes in the file

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		return (chunk_size = (12 + (num_verts*sizeof(ChunkVectorFloat))));
	}

	virtual BOOL output_chunk (HANDLE &);   // writes it to a file

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	const ChunkVectorFloat * const vert_norm_data;

	const int num_verts;

private:

	friend class Shape_Chunk;
	friend class Shape_Sub_Shape_Chunk;


	// constructor from data
	Shape_Vertex_Normal_Chunk (Shape_Sub_Shape_Chunk * parent, int n_verts)
	: Chunk (parent, "SHPVNORM"),
	vert_norm_data (parent->shape_data_store->v_normal_list), num_verts (n_verts)
	{}

	// the shape's own, to be written
	Shape_Vertex_Normal_Chunk (Shape_Chunk * parent, int n_verts)
	: Chunk (parent, "SHPVNORM"),
	vert_norm_data (parent->shape_data_store->v_normal_list), num_verts (n_verts)
	{}

};


///////////////////////////////////////////////

// Shape_Polygon_Normal_Chunk: the way each polygon of a shape faces (SHPPNORM).
class Shape_Polygon_Normal_Chunk: public Chunk
{
public:
	// constructor from buffer
	Shape_Polygon_Normal_Chunk (Shape_Sub_Shape_Chunk * parent, const char * pndata, size_t pnsize);
	Shape_Polygon_Normal_Chunk (Shape_Chunk * parent, const char * pndata, size_t pnsize);   // reads them from its bytes in the file
	Shape_Polygon_Normal_Chunk (Anim_Shape_Frame_Chunk * parent, const char * pndata, size_t pnsize);   // reads them for a frame of an animation
	~Shape_Polygon_Normal_Chunk ();   // lets what it holds go

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		return (chunk_size = (12 + (num_polys*sizeof(ChunkVectorFloat))));
	}

	virtual BOOL output_chunk (HANDLE &);   // writes it to a file

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	const ChunkVectorFloat * const poly_norm_data;

	const int num_polys;

private:

	friend class Shape_Chunk;
	friend class Shape_Sub_Shape_Chunk;
	friend class Anim_Shape_Frame_Chunk;
	friend class Anim_Shape_Sequence_Chunk;

	// Whether poly_norm_data is still this chunk's to give back: as owns_points in Shape_Vertex_Chunk, above, for the list of
	// polygon normals. (Added 2026-12-06 for the AvP port.)
	bool owns_normals = false;



	// constructor from data
	Shape_Polygon_Normal_Chunk (Shape_Sub_Shape_Chunk * parent, int n_polys)
	: Chunk (parent, "SHPPNORM"),
	poly_norm_data (parent->shape_data_store->p_normal_list), num_polys (n_polys)
	{}

	// the shape's own, to be written
	Shape_Polygon_Normal_Chunk (Shape_Chunk * parent, int n_polys)
	: Chunk (parent, "SHPPNORM"),
	poly_norm_data (parent->shape_data_store->p_normal_list), num_polys (n_polys)
	{}

	// a frame's, to be written
	Shape_Polygon_Normal_Chunk (Anim_Shape_Frame_Chunk * parent,ChunkVectorFloat* p_normal_list ,int n_polys)
	: Chunk (parent, "SHPPNORM"),
	poly_norm_data (p_normal_list), num_polys (n_polys)
	{}

};


///////////////////////////////////////////////

// Shape_Polygon_Chunk: a shape's polygons (SHPPOLYS): each one's kind, flags, picture and corners.
class Shape_Polygon_Chunk : public Chunk
{
public:
	// constructor from buffer
	Shape_Polygon_Chunk (Shape_Sub_Shape_Chunk * parent, const char * pdata, size_t psize);
	Shape_Polygon_Chunk (Shape_Chunk * parent, const char * pdata, size_t psize);   // reads them from its bytes in the file

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		return (chunk_size = (12 + (num_polys*36)));// 36 bytes per vertex
	}

	virtual BOOL output_chunk (HANDLE &);   // writes it to a file

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	const ChunkPoly * const poly_data;

	const int num_polys;

private:

	friend class Shape_Chunk;
	friend class Shape_Sub_Shape_Chunk;



	// constructor from data
	Shape_Polygon_Chunk (Shape_Sub_Shape_Chunk * parent, int n_polys)
	: Chunk (parent, "SHPPOLYS"),
	poly_data (parent->shape_data_store->poly_list), num_polys (n_polys)
	{}

	// the shape's own, to be written
	Shape_Polygon_Chunk (Shape_Chunk * parent, int n_polys)
	: Chunk (parent, "SHPPOLYS"),
	poly_data (parent->shape_data_store->poly_list), num_polys (n_polys)
	{}

};

///////////////////////////////////////////////

// Shape_Header_Chunk: a shape's header: its counts and flags, the objects that use it, its version and number in the file, and the name of
// who locked it.
class Shape_Header_Chunk : public Chunk
{
public:
	// constructor from buffer
	Shape_Header_Chunk (Shape_Chunk * parent, const char * pdata, size_t psize);

	~Shape_Header_Chunk();   // lets what it holds go

	virtual size_t size_chunk ();   // how many bytes it takes written, its heading included

	virtual BOOL output_chunk (HANDLE &);   // writes it to a file

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	const ChunkShape * const shape_data;

	virtual void prepare_for_output();   // gets ready to be written

	char lock_user[17];

	List<char *> object_names_store;

	int flags;

	// The most a shape's number may be. It comes straight from the level file, so it could be anything. Numbers in the game's own
	// files run from 1 to 7304; a community map's (DM_Corridor.rif, 58 shapes) run up to 15,287,738. File_Chunk joins objects to
	// shapes through a list of the shapes sorted by number (mishchnk.cpp), so a number takes no room of its own, and this bound is
	// only so a new shape, numbered one past the highest (prepare_for_output), stays far from the largest an int holds. The bound
	// was chosen 2026-12-12; it was 65,535, when the list had a place for every number up to the highest.
	// A file that fails this check is refused, and the log says which shape.
	static const int Max_File_Id_Num = (1 << 30) - 1;
	bool file_id_num_is_valid() const { return file_id_num >= 0 && file_id_num <= Max_File_Id_Num; }   // whether its number is 0 to Max_File_Id_Num

private:

	friend class Shape_Chunk;
	friend class Object_Chunk;
	friend class File_Chunk;
	friend class Environment;
	friend class Shape_Morphing_Frame_Data_Chunk;
	friend class Shape_External_File_Chunk;

	int version_no;

	int file_id_num;

	List<Object_Chunk *> associated_objects_store;




};
///////////////////////////////////////////////
class Shape_Centre_Chunk : public Chunk
{
public :
	// constructor from buffer
	Shape_Centre_Chunk (Chunk_With_Children * parent, const char * data, size_t datasize);

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{return chunk_size=4*4+12;}

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

private:

	friend class Shape_Chunk;
	friend class Shape_Sub_Shape_Chunk;


	// constructor from data
	Shape_Centre_Chunk (Chunk_With_Children * parent)
	: Chunk (parent, "SHPCENTR")
	{}

	//the data for this chunk is stored in its parent's ChunkShape
};
///////////////////////////////////////////////

// Shape_UV_Coord_Chunk: the places on their pictures of a shape's polygons' corners (SHPUVCRD).
class Shape_UV_Coord_Chunk : public Chunk
{
public:
	// constructor from buffer
	Shape_UV_Coord_Chunk (Shape_Sub_Shape_Chunk * parent, const char * uvdata, size_t uvsize);
	Shape_UV_Coord_Chunk (Shape_Chunk * parent, const char * uvdata, size_t uvsize);   // reads them from its bytes in the file

	virtual size_t size_chunk ();   // how many bytes it takes written, its heading included

	virtual BOOL output_chunk (HANDLE &);   // writes it to a file

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	// The shape's own list and count (ChunkShape::uv_list and num_uvs), which this chunk writes to a file. Not const: when a still polygon
	// shares an animated polygon's list, the shape is given a longer list with a copy of it, and so is this chunk, both at once
	// (give_still_polygons_their_own_lists, chunk_shape.cpp). (Changed 2026-12-12 for the AvP port.)
	const ChunkUV_List * uv_data;

	int num_uvs;

private:

	friend class Shape_Chunk;
	friend class Shape_Sub_Shape_Chunk;


	// constructor from data
	Shape_UV_Coord_Chunk (Shape_Sub_Shape_Chunk * parent, int n_uvs)
	: Chunk (parent, "SHPUVCRD"),
	uv_data (parent->shape_data_store->uv_list), num_uvs (n_uvs)
	{}

	// the shape's own, to be written
	Shape_UV_Coord_Chunk (Shape_Chunk * parent, int n_uvs)
	: Chunk (parent, "SHPUVCRD"),
	uv_data (parent->shape_data_store->uv_list), num_uvs (n_uvs)
	{}

};

///////////////////////////////////////////////

// Shape_Texture_Filenames_Chunk: the names of the picture files a shape's polygons use (SHPTEXFN).
class Shape_Texture_Filenames_Chunk : public Chunk
{
public:
	// constructor from buffer
	Shape_Texture_Filenames_Chunk (Shape_Sub_Shape_Chunk * parent, const char * tfndata, size_t tfnsize);
	Shape_Texture_Filenames_Chunk (Shape_Chunk * parent, const char * tfndata, size_t tfnsize);   // reads them from its bytes in the file

	virtual size_t size_chunk ();   // how many bytes it takes written, its heading included

	virtual BOOL output_chunk (HANDLE &);   // writes it to a file

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	char ** tex_fns;

	const int num_tex_fns;

private:

	friend class Shape_Chunk;
	friend class Shape_Sub_Shape_Chunk;


	// constructor from data
	Shape_Texture_Filenames_Chunk (Shape_Sub_Shape_Chunk * parent, int n_tfns)
	: Chunk (parent, "SHPTEXFN"),
	tex_fns (parent->shape_data_store->texture_fns), num_tex_fns (n_tfns)
	{}

	// the shape's own, to be written
	Shape_Texture_Filenames_Chunk (Shape_Chunk * parent, int n_tfns)
	: Chunk (parent, "SHPTEXFN"),
	tex_fns (parent->shape_data_store->texture_fns), num_tex_fns (n_tfns)
	{}


};



///////////////////////////////////////////////

// Shape_Merge_Data_Chunk: which pairs of a shape's triangles may be joined into four-cornered polygons (SHPMRGDT): each polygon's partner, or -1.
class Shape_Merge_Data_Chunk : public Chunk
{
public:

	Shape_Merge_Data_Chunk (Shape_Sub_Shape_Chunk * parent, int *, int);   // a new one for a sub-shape: a copy of the merge data given, one number for each polygon
	Shape_Merge_Data_Chunk (Shape_Chunk * parent, int *, int);   // a new one from a list of partners

	~Shape_Merge_Data_Chunk ();   // lets what it holds go

	int * merge_data;
	int num_polys;

	// how many bytes it takes written, its heading included
	size_t size_chunk()
	{
		return chunk_size = 12 + num_polys*4;
	}

	void fill_data_block (char *);   // writes its bytes into a block

	Shape_Merge_Data_Chunk (Shape_Sub_Shape_Chunk * parent, const char *, size_t);   // reads it from its bytes in the file
	Shape_Merge_Data_Chunk (Shape_Chunk * parent, const char *, size_t);   // the same, in a shape

};


///////////////////////////////////////////////

// Shape_External_File_Chunk: a shape that came from another file: that file's name and the object it came from.
class Shape_External_File_Chunk : public Chunk_With_Children
{
public:

	Shape_External_File_Chunk (Chunk_With_Children * const parent, const char *, size_t const);   // reads it from its bytes in the file

	void post_input_processing();   // finishes once the whole file is read

	//gets name from shape_external_object_name_chunk if it has one
	//otherwise takes name from rif_name_chunk
	const char * get_shape_name();
private:

	friend class Shape_Chunk;
	friend class Shape_Sub_Shape_Chunk;

	//Used to avoid updating external shapes in files that have been loaded
	//by Shape_External_File_Chunk::post_input_processing
	static BOOL UpdatingExternalShape;

};


///////////////////////////////////////////////


// Shape_External_Filename_Chunk: the name of that file, the scale the shape was brought in at, and its version.
class Shape_External_Filename_Chunk : public Chunk
{
public:

	Shape_External_Filename_Chunk (Chunk_With_Children * parent, const char *, size_t);   // reads it from its bytes in the file
	~Shape_External_Filename_Chunk ();   // lets what it holds go

	// Here is stored the shape name, rescale value and version number.

	char * file_name;

	double rescale;

	int version_no;

	// how many bytes it takes written, its heading included
	size_t size_chunk()
	{
		size_t file_name_length = strlen(file_name);
		return chunk_size = 12 + 8 + 4 + file_name_length + (4-file_name_length%4);
	}

	void fill_data_block (char *);   // writes its bytes into a block


private:

	friend class Shape_External_File_Chunk;
	friend class Sprite_Header_Chunk;


};



///////////////////////////////////////////////

//This is needed if more than one shape is being imported from a rif file
class Shape_External_Object_Name_Chunk : public Chunk
{
public :
	Shape_External_Object_Name_Chunk(Chunk_With_Children * parent, const char * fname);   // a new one with a name
	Shape_External_Object_Name_Chunk (Chunk_With_Children * parent, const char *, size_t);   // reads it from its bytes in the file
	~Shape_External_Object_Name_Chunk();   // lets what it holds go

	int pad;
	char* object_name;
	char* shape_name; //a combination of object and file name
	// how many bytes it takes written, its heading included
	size_t size_chunk()
	{
		size_t object_name_length = strlen(object_name);
		return chunk_size = 12 +4+ object_name_length + (4-object_name_length%4);
	}

	void post_input_processing();   // finishes once the whole file is read

	void fill_data_block (char *);   // writes its bytes into a block

private:

	friend class Shape_External_File_Chunk;

};

///////////////////////////////////////////////

class Morph_Sub_Shapes;

// Shape_Morphing_Data_Chunk: a shape's morph (SHPMORPH): the sub-shapes it changes between and its frames.
class Shape_Morphing_Data_Chunk : public Chunk_With_Children
{
public:

	// A new one with no children.
	Shape_Morphing_Data_Chunk (Shape_Chunk * parent)
	: Chunk_With_Children (parent, "SHPMORPH"), parent_shape (parent), parent_sub_shape (0), sub_shapes_while_loading (0) {}

	Shape_Chunk * parent_shape;

	// The sub-shape this morph belongs to, or 0 when it belongs to a shape. Until 2026-12-06 the constructor above left it unset, while
	// the other two set it. Nothing in the game or the editor reads it.
	Shape_Sub_Shape_Chunk * parent_sub_shape;

	// While this chunk's children finish loading (post_input_processing), its sub-shapes, listed once for all its chunks of frames to
	// find the sub-shapes their frames name in (Morph_Sub_Shapes, chunk_shape.cpp). None at any other time. (Added 2026-12-06 for the
	// AvP port.)
	Morph_Sub_Shapes const * sub_shapes_while_loading;

	virtual void prepare_for_output();   // gets ready to be written
	virtual void post_input_processing();   // finishes once the whole file is read

	Shape_Morphing_Data_Chunk (Shape_Chunk * parent, const char *, size_t);   // reads it from its bytes in the file
	Shape_Morphing_Data_Chunk (Shape_Sub_Shape_Chunk * parent, const char *, size_t);   // the same, in a sub-shape

};


///////////////////////////////////////////////

// Shape_Morphing_Frame_Data_Chunk: a morph's frames (FRMMORPH): its flags and speed, and each frame's two sub-shapes.
class Shape_Morphing_Frame_Data_Chunk : public Chunk
{
public:

	// constructor from wherever: the flags and the speed start as 0, as the save writes them (fill_data_block)
	Shape_Morphing_Frame_Data_Chunk (Shape_Morphing_Data_Chunk * parent)
	: Chunk (parent, "FRMMORPH"), a_flags(0), a_speed(0), num_frames(0), frame_store(0)
	{}
	// constructor from buffer
	Shape_Morphing_Frame_Data_Chunk (Shape_Morphing_Data_Chunk * parent,const char *, size_t);

	~Shape_Morphing_Frame_Data_Chunk();   // lets what it holds go

	int a_flags;
	int a_speed;

	List<a_frame *> anim_frames;

	virtual void fill_data_block (char *);   // writes its bytes into a block
	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		return (chunk_size = 12 + 12 + num_frames * 12);
	}

	virtual void prepare_for_output();   // gets ready to be written
	virtual void post_input_processing();   // finishes once the whole file is read

private:

	int num_frames;
	int * frame_store;

	friend class Shape_Morphing_Data_Chunk;


};

///////////////////////////////////////////////

// Shape_Poly_Change_Info_Chunk: how a shape's polygons changed since it was made (SHPPCINF): how many points it had, and the list of changes.
class Shape_Poly_Change_Info_Chunk : public Chunk
{
public:

	// A new one from a list of changes and the number of points before them.
	Shape_Poly_Change_Info_Chunk (Shape_Chunk * parent, List<poly_change_info> & pci, int orig_num_v)
	: Chunk (parent, "SHPPCINF"), original_num_verts (orig_num_v), change_list (pci)
	{}

	int original_num_verts;
	List<poly_change_info> change_list;

	virtual void fill_data_block (char *);   // writes its bytes into a block
	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		return (chunk_size = 12 + 4 + 4 + change_list.size() * 12);
	}

	Shape_Poly_Change_Info_Chunk (Chunk_With_Children * parent,const char *, size_t);   // reads it from its bytes in the file
};

///////////////////////////////////////////////

// Shape_Name_Chunk: a shape's name, read with CopyNameFromChunk.
class Shape_Name_Chunk : public Chunk
{
public:
	Shape_Name_Chunk (Chunk_With_Children * parent, const char * rname);   // a new one with a name
	// constructor from buffer
	Shape_Name_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);
	~Shape_Name_Chunk();   // lets what it holds go

	char * shape_name;

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		size_t shape_name_length = strlen (shape_name);
		return (chunk_size = 12 + shape_name_length + 4 - shape_name_length%4);
	}

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

private:

	friend class Shape_Sub_Shape_Chunk;

};

///////////////////////////////////////////////

// Shape_Fragments_Chunk: the pieces a shape breaks into (SHPFRAGS).
class Shape_Fragments_Chunk : public Chunk_With_Children
{
public:

	// A new one with no children.
	Shape_Fragments_Chunk (Chunk_With_Children * parent)
	: Chunk_With_Children (parent, "SHPFRAGS")
	{}

	Shape_Fragments_Chunk (Chunk_With_Children * const parent, char const *, const size_t);   // reads it from its bytes in the file

	// its own pieces in all held to MostPiecesFromOneBreak, then its children's own step (added 2026-12-05 for the AvP port)
	virtual void post_input_processing();

};

///////////////////////////////////////////////
class Shape_Fragment_Type_Chunk : public Chunk
{
public :
	Shape_Fragment_Type_Chunk(Chunk_With_Children* parent,const char* name);   // a new one with a name
	Shape_Fragment_Type_Chunk (Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file
	~Shape_Fragment_Type_Chunk();   // lets what it holds go

	size_t size_chunk ();   // how many bytes it takes written, its heading included
	void fill_data_block (char * data_start);   // writes its bytes into a block

	char* frag_type_name;
	int pad1,pad2;



};
///////////////////////////////////////////////

// Shape_Fragments_Data_Chunk: how many pieces of one shape a break makes (FRAGDATA).
class Shape_Fragments_Data_Chunk : public Chunk
{
public:

	// A new one, made by the program.
	Shape_Fragments_Data_Chunk (Chunk_With_Children * parent, int num_frags)
	: Chunk (parent, "FRAGDATA"), num_fragments (num_frags),
		pad1(0), pad2(0), pad3(0)
	{}
	Shape_Fragments_Data_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);   // reads it from its bytes in the file

	int num_fragments;

	int pad1, pad2, pad3;

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		return (chunk_size = 12 + 16);
	}

	virtual void fill_data_block (char *);   // writes its bytes into a block

private:

	friend class Shape_Sub_Shape_Chunk;


};

///////////////////////////////////////////////

// Shape_Fragment_Location_Chunk: where a piece starts, against the shape (FRAGLOCN).
class Shape_Fragment_Location_Chunk : public Chunk
{
public:

	// A new one, made by the program.
	Shape_Fragment_Location_Chunk (Chunk_With_Children * parent, ChunkVectorInt & location)
	: Chunk (parent, "FRAGLOCN"), frag_loc (location),
		pad1(0), pad2(0), pad3(0), pad4(0)
	{}
	Shape_Fragment_Location_Chunk (Chunk_With_Children * parent, const char * sdata, size_t ssize);   // reads it from its bytes in the file

	ChunkVectorInt frag_loc;

	int pad1, pad2, pad3, pad4;

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		return (chunk_size = 12 + 28);
	}

	virtual void fill_data_block (char *);   // writes its bytes into a block

private:

	friend class Shape_Sub_Shape_Chunk;


};

#endif
