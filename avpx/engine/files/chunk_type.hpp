// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   an object's name can now be 63 characters long (it was 49), so the longest name in the stock levels,
//   53 characters, fits; its size now comes from chunk_object_name.hpp
//   is_textured is declared here too, for the checks made as a level is read
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit

#ifndef _chnktype_hpp
#define _chnktype_hpp 1

#include "3dc.h"
#include "list_tem.hpp"
#include "chunk_object_name.hpp"

struct ChunkVectorInt;
struct ChunkVectorFloat;

// ChunkVector: a point or direction in doubles, with its sums.
struct ChunkVector
{
	double x;
	double y;
	double z;

  	ChunkVector friend operator+(const ChunkVector&, const ChunkVector&);   // the sum of two
  	ChunkVector friend operator-(const ChunkVector&, const ChunkVector&);   // the difference of two
  	ChunkVector& operator+=(const ChunkVector&);
  	ChunkVector& operator-=(const ChunkVector&);

	ChunkVector friend operator*(const ChunkVector&, const double);   // times a number
 	ChunkVector friend operator/(const ChunkVector&, const double);   // divided by a number

  	ChunkVector friend operator*(const ChunkVector&, const ChunkVector&); //cross prod

	operator VECTORCH () const;   // as the game's own vector, each part cut to a whole number
	operator ChunkVectorInt () const;   // as whole numbers, each part cut
	operator ChunkVectorFloat () const;   // as floats

  	friend double dot(const ChunkVector&, const ChunkVector&);//dot product
  	friend double mod(const ChunkVector&);//magnitude of vector
  	int norm(); //normalize
};

// ChunkVector: a point or direction in doubles, with its sums.
struct ChunkVectorInt
{
	int x;
	int y;
	int z;

  	ChunkVectorInt friend operator+(const ChunkVectorInt&, const ChunkVectorInt&);   // the sum of two
  	ChunkVectorInt friend operator-(const ChunkVectorInt&, const ChunkVectorInt&);   // the difference of two
  	ChunkVectorInt& operator+=(const ChunkVectorInt&);
  	ChunkVectorInt& operator-=(const ChunkVectorInt&);

	ChunkVectorInt friend operator*(const ChunkVectorInt&, const double);   // times a number, each part cut to a whole number
 	ChunkVectorInt friend operator/(const ChunkVectorInt&, const double);   // divided by a number, each part cut to a whole number

  	//ChunkVectorInt friend operator*(const ChunkVectorInt&, const ChunkVectorInt&); //cross prod

	operator VECTORCH () const;   // as the game's own vector: the same three numbers

  	//friend double dot(const ChunkVector&, const ChunkVector&);//dot product
  	friend double mod(const ChunkVectorInt&);//magnitude of vector
  	int norm(); //normalize to 65536
};

// ChunkVector: a point or direction in doubles, with its sums.
struct ChunkVectorFloat
{
	float x;
	float y;
	float z;

  	ChunkVectorFloat friend operator+(const ChunkVectorFloat&, const ChunkVectorFloat&);   // the sum of two
  	ChunkVectorFloat friend operator-(const ChunkVectorFloat&, const ChunkVectorFloat&);   // the difference of two
  	ChunkVectorFloat& operator+=(const ChunkVectorFloat&);
  	ChunkVectorFloat& operator-=(const ChunkVectorFloat&);

	ChunkVectorFloat friend operator*(const ChunkVectorFloat&, const double);   // times a number
 	ChunkVectorFloat friend operator/(const ChunkVectorFloat&, const double);   // divided by a number

	//ChunkVectorInt friend operator*(const ChunkVectorInt&, const ChunkVectorInt&); //cross prod
	operator VECTORCH () const;   // as the game's own vector, in its fixed point: each part times 65536, cut to a whole number

  	//friend double dot(const ChunkVector&, const ChunkVector&);//dot product
  	friend double mod(const ChunkVectorFloat&);//magnitude of vector
  	int norm(); //normalize to 1
};

// ChunkUV: one corner's place on its picture, u across and v down, in texels.
struct ChunkUV
{

	float u;
	float v;

};

// in integers I suppose

// ChunkMatrix: a turn as nine whole numbers, row by row.
struct ChunkMatrix
{

	int mat11;
	int mat12;
	int mat13;

	int mat21;
	int mat22;
	int mat23;

	int mat31;
	int mat32;
	int mat33;

};


// ChunkUV: one corner's place on its picture, u across and v down, in texels.
struct ChunkUV_List
{
	int num_verts;
	ChunkUV vert[4];

	// for list iterator
	friend BOOL operator== (const ChunkUV_List &, const ChunkUV_List &);
	friend BOOL operator!= (const ChunkUV_List &, const ChunkUV_List &);

};

BOOL is_textured(int type);   // whether a polygon of this kind has a picture on it

// ChunkPoly: one polygon of a shape: its kind, its normal's number, flags, its colour (which also holds its picture's number and its corner list's number), and its 3 or 4 corners by number.
class ChunkPoly
{
public:

	int engine_type;
	int normal_index;
	int flags;
	unsigned int colour;

	int num_verts;

	int vert_ind[4];


	//functions for gettings and setting texture and uv indeces in the colour
	unsigned int GetUVIndex();
	unsigned int GetTextureIndex();   // the number of its picture: the colour's low 12 bits

	void SetUVIndex(unsigned int uv_index);   // puts the number of its list of texture corners into the colour
	void SetTextureIndex(unsigned int texture_index);   // puts the number of its picture into the colour


};


// ChunkShape: a shape as a level file gives it: its size and box, its points, normals, polygons, lists of texture corners and the names of its pictures.
struct ChunkShape
{
	ChunkShape();   // an empty shape
	~ChunkShape();   // lets what it holds go

	ChunkShape (const ChunkShape &);   // a copy, with lists of its own
	ChunkShape& operator=(const ChunkShape &);


	float radius;	 //radius of points about 0,0,0

	ChunkVectorInt max;
	ChunkVectorInt min;

	ChunkVectorInt centre;	//average of min and max
	float radius_about_centre;

	int num_verts;
	ChunkVectorInt * v_list;

	//int num_vert_normals; //I don't think num_vert_normals is ever used
	ChunkVectorFloat * v_normal_list;

	int num_polys;
	ChunkPoly * poly_list;
	ChunkVectorFloat * p_normal_list;

	int num_uvs;
	ChunkUV_List * uv_list;

	int num_texfiles;
	char ** texture_fns;

	void rescale (double);   // makes it bigger or smaller by a number: its points, box and sizes

};

// ChunkQuat: a turn as a quaternion of four floats.
struct ChunkQuat
{
	float x,y,z,w;
};


// ObjectID: an object's ID: two numbers, 8 bytes.
struct ObjectID
{
	int id1;
	int id2;

	friend BOOL operator== (const ObjectID  &, const ObjectID &);
	friend BOOL operator!= (const ObjectID  &, const ObjectID &);
	friend ObjectID  Minimum(const ObjectID &,const  ObjectID &);

};

// ChunkObject: an object of a level: its place, its turn, whether it is a base object, its name, its number and its ID.
struct ChunkObject
{

	ChunkVectorInt location;

	ChunkQuat orientation;

	BOOL is_base_object;

	char o_name[OBJECT_NAME_BYTES]; // was 50; a stock level has a 53-character object name

	int index_num; //this won't get changed by update_my_chunkobject

	ObjectID ID;

};


// VMod_Arr_Item: one entry of a module's list of what it can see: a branch number, flags and the object's number.
struct VMod_Arr_Item
{
	VMod_Arr_Item();   // an empty entry
	~VMod_Arr_Item();   // lets what it holds go

	VMod_Arr_Item(const VMod_Arr_Item & vma);   // a copy
	VMod_Arr_Item & operator=(const VMod_Arr_Item & vma);

	int branch_no;
	int flags;
	int spare;
	int object_index;

	friend BOOL operator==(const VMod_Arr_Item &, const VMod_Arr_Item &);
	friend BOOL operator!=(const VMod_Arr_Item &, const VMod_Arr_Item &);

};

// Adjacent_Module: a module next to another: flags, where it is entered, and the object's number.
struct Adjacent_Module
{
	Adjacent_Module();   // an empty entry
	~Adjacent_Module();   // lets what it holds go

	Adjacent_Module(const Adjacent_Module & vma);   // a copy
	Adjacent_Module & operator=(const Adjacent_Module & vma);

	int flags;
	ChunkVectorInt entry_point;
	int object_index;

	friend BOOL operator==(const Adjacent_Module & am1, const Adjacent_Module & am2);
	friend BOOL operator!=(const Adjacent_Module & am1, const Adjacent_Module & am2);

};

class Shape_Chunk;
class Shape_Sub_Shape_Chunk;

// a_frame: one frame of a morph: the two shapes it goes between, each a sub-shape or a shape.
struct a_frame
{
	// The spare number starts as 0 too, as a morph's save writes it (Shape_Morphing_Frame_Data_Chunk::prepare_for_output)
	a_frame()
	: shape1a (0), shape1b(0), shape2a(0), shape2b(0), spare(0)
	{}

	Shape_Sub_Shape_Chunk * shape1a;
	Shape_Chunk * shape1b;
	Shape_Sub_Shape_Chunk * shape2a;
	Shape_Chunk * shape2b;
	int spare;
};


// Data structures for bits and pieces

// shpinfile: where a shape is in a file: its place, its ID and its length.
struct shpinfile
{
	int filepos;
	int id;
	size_t length;

	friend BOOL operator==(const shpinfile &s1, const shpinfile &s2);
	friend BOOL operator!=(const shpinfile &s1, const shpinfile &s2);
};


// poly_change_info: one change to a polygon: its number, and its corner count before and after.
struct poly_change_info
{
	int poly_num;
	int vert_num_before;
	int vert_num_after;

	friend BOOL operator==(poly_change_info const &f1, poly_change_info const &f2);
	friend BOOL operator!=(poly_change_info const &f1, poly_change_info const &f2);
};



#define animframeflag_not_in_psx			0x00000001
#define animframeflag_not_in_saturn			0x00000002
#define animframeflag_interpolated_frame	0x00000004
// ChunkAnimFrame: one frame of a shape's animation: its name, its points and polygon normals, its flags and how many frames are worked out after it.
struct ChunkAnimFrame
{
	ChunkAnimFrame();   // an empty frame
	~ChunkAnimFrame();   // lets what it holds go

	ChunkAnimFrame(const ChunkAnimFrame &);   // a copy, with lists of its own
	//constructor for interpolated frame
	//ChunkAnimFrame(ChunkAnimFrame* startframe,ChunkAnimFrame* endframe,int startwt,int endwt,ChunkShape const *cs);
	ChunkAnimFrame& operator=(const ChunkAnimFrame &);


	char* name;

	int num_polys;
	int num_verts;

	ChunkVectorInt * v_list;
	ChunkVectorFloat * p_normal_list;

	int flags;
	int num_interp_frames;
	int pad3,pad4;
};


#define animseqflag_not_in_psx			0x00000001
#define animseqflag_not_in_saturn		0x00000002


// ChunkAnimSequence: one animation of a shape: its number, name, frames, flags, box, size and point normals.
struct ChunkAnimSequence
{
	ChunkAnimSequence();   // an empty sequence
	~ChunkAnimSequence();   // lets what it holds go

	ChunkAnimSequence (const ChunkAnimSequence &);   // a copy, with frames of its own
	ChunkAnimSequence& operator=(const ChunkAnimSequence &);

	void DeleteInterpolatedFrames();   // takes out the frames that were worked out between others
	void GenerateInterpolatedFrames(ChunkShape const *cs);   // takes out the worked-out frames; the code that made new ones is commented out

	// Makes the sequence's point normals and its box from its frames and its shape. Every number it goes by is checked first: gives back
	// false, and changes nothing, when the shape or a frame doesn't fit (sequence_fits_shape, chunk_type.cpp). (Changed 2026-12-05 for
	// the AvP port: it gave back nothing, and checked nothing.)
	bool UpdateNormalsAndExtents(ChunkShape const *cs,List<int>* poly_not_in_bb=0);

	int SequenceNum;
	char* name;

	int NumFrames;
	ChunkAnimFrame** Frames;

	int flags;
	int pad2,pad3,pad4;

	ChunkVectorInt min;
	ChunkVectorInt max;
	float radius;

	int num_verts;
	ChunkVectorFloat* v_normal_list;
};
#endif

