// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   is_textured moved here from chunk_load.cpp, because the checks made as a level is read need it too
//   the texture file names of a shape are copied using their exact measured length, so they always fit
//   a texture's file name is freed the way it was made, as a list of letters
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   the texture file names of a shape are copied using their exact measured length, so they always fit; a
//   sequence's frame list is no longer shrunk with realloc, because new[] made it and delete[] gives it back
//   an animation sequence with no point counted in its box gets a box of a single place and a radius of 0 (2026-11-14)
//   a shape gives back its list of texture names, not only each name, when it goes and when it's given another shape's lists; a
//   shape given itself keeps its own (2026-12-06)

#include "chunk.hpp"
#include <math.h>
#include "chunk_type.hpp"

#define UseLocalAssert FALSE
#include "ourasert.h"
#define assert(x) GLOBALASSERT(x)

// misc data structures functions
BOOL operator==(const shpinfile &s1, const shpinfile &s2)
{
	return (&s1 == &s2);
}
// Whether two are not the same one in memory, for the list template.
BOOL operator!=(const shpinfile &s1, const shpinfile &s2)
{
	return (&s1 != &s2);
}

// Whether two lists of texture corners are the same one in memory, not equal ones, for the list template.
BOOL operator== (const ChunkUV_List &c1, const ChunkUV_List &c2)
{
	return(&c1 == &c2);
}

// Whether two are not the same one in memory.
BOOL operator!= (const ChunkUV_List &c1, const ChunkUV_List &c2)
{
	return(&c1 != &c2);
}

// Whether two IDs are equal: both their numbers.
BOOL operator== (const ObjectID &o1, const ObjectID &o2)
{
	return((o1.id1==o2.id1) && (o1.id2==o2.id2));
}

// Whether two IDs differ in either number.
BOOL operator!= (const ObjectID &o1, const ObjectID &o2)
{
	return((o1.id1!=o2.id1) || (o1.id2!=o2.id2));
}

// The smaller of two IDs, by their first number and then their second.
ObjectID Minimum(const ObjectID &o1,const  ObjectID &o2)
{
	if (o1.id1<o2.id1) return o1;
	if (o1.id1>o2.id1) return o2;
	if (o1.id2<o2.id2) return o1;
	return o2;
}

//////////////////////////////////////////////
#define CHUNK_MAX_UVINDEX ((1<<20)-1)
#define CHUNK_MAX_TEXTUREINDEX	((1<<12)-1)

#define CHUNK_UVINDEX_MASK		0xfffff000
#define CHUNK_TEXTUREINDEX_MASK	0xfff
#define CHUNK_NEWUVINDEX_BITS	0x0000f000

// Says whether a polygon of this kind has a texture on it.
BOOL is_textured(int type)
{
	if (
	    type == I_2dTexturedPolygon
	    || type == I_Gouraud2dTexturedPolygon
	    || type == I_3dTexturedPolygon
	    || type == I_Gouraud3dTexturedPolygon
	    || type == I_ZB_2dTexturedPolygon
	    || type == I_ZB_Gouraud2dTexturedPolygon
	    || type == I_ZB_3dTexturedPolygon
	    || type == I_ZB_Gouraud3dTexturedPolygon
	)
	{
		return(TRUE);
	}

	return(FALSE);
}

// ChunkPoly::GetUVIndex: the number of its list of texture corners: the colour's top 16 bits, and for a number of 65536 or more, 4 more bits below them.
unsigned int ChunkPoly::GetUVIndex()
{
	if (colour & CHUNK_NEWUVINDEX_BITS)
	{
		unsigned int uv_index;
		uv_index = (colour & CHUNK_NEWUVINDEX_BITS) << 4;
		uv_index |= (colour >> 16);

		return uv_index;
	}
	else
	{
		//uvindex is just in the top 16 bits
		return (colour >> 16);
	}
}

// ChunkPoly::GetTextureIndex: the number of its picture: the colour's low 12 bits.
unsigned int ChunkPoly::GetTextureIndex()
{
	return (colour & CHUNK_TEXTUREINDEX_MASK);
}

// ChunkPoly::SetUVIndex: puts the number of its list of texture corners into the colour.
void ChunkPoly::SetUVIndex(unsigned int uv_index)
{
	assert(uv_index <= CHUNK_MAX_UVINDEX);
	//clear the old uvindex
	colour &=~CHUNK_UVINDEX_MASK;
	
	if (uv_index < 65536)
	{
		//fit uv index into the top 16 bits if it will fit , to maintain compatibility with
		//old chunk loaders
		colour |= (uv_index<<16);
	}
	else
	{
		//put the bottom 16 bits of the uv_index in the top 16 bits of the colour
		colour |= (uv_index & 0xffff) << 16;
		//put the next 4 bits of the uv_index in the lower middle 4 bits of the colour
		uv_index>>=16;
		colour |= (uv_index <<12);
	}
}

// ChunkPoly::SetTextureIndex: puts the number of its picture into the colour.
void ChunkPoly::SetTextureIndex(unsigned int texture_index)
{
	assert(texture_index<=CHUNK_MAX_TEXTUREINDEX);

	colour &=~ CHUNK_TEXTUREINDEX_MASK;
	colour |= texture_index;
}



//////////////////////////////////////////////

// The sum of two vectors.
ChunkVector operator+(const ChunkVector& a, const ChunkVector& b)
{
	ChunkVector v;
	v.x=a.x+b.x;
	v.y=a.y+b.y;
	v.z=a.z+b.z;
	return v;
}


// The difference of two vectors.
ChunkVector operator-(const ChunkVector& a, const ChunkVector& b)
{
	ChunkVector v;
	v.x=a.x-b.x;
	v.y=a.y-b.y;
	v.z=a.z-b.z;
	return v;
}

// Adds a vector to this one.
ChunkVector& ChunkVector::operator+=(const ChunkVector& a)
{
	x += a.x;
	y += a.y;
	z += a.z;

	return *this;
}



// Takes a vector from this one.
ChunkVector& ChunkVector::operator-=(const ChunkVector& a)
{
	x -= a.x;
	y -= a.y;
	z -= a.z;

	return *this;
}

// As the game's own vector, each part cut to a whole number.
ChunkVector::operator VECTORCH () const
{
	VECTORCH v;
	v.vx = (int)x;
	v.vy = (int)y;
	v.vz = (int)z;

	return v;
}

// As whole numbers, each part cut.
ChunkVector::operator ChunkVectorInt () const
{
	ChunkVectorInt v;
	v.x = (int)x;
	v.y = (int)y;
	v.z = (int)z;

	return v;
}

// As floats.
ChunkVector::operator ChunkVectorFloat () const
{
	ChunkVectorFloat v;
	v.x = (float)x;
	v.y = (float)y;
	v.z = (float)z;

	return v;
}

// A vector times a number.
ChunkVector operator*(const ChunkVector & a, const double s)
{
	ChunkVector v;
	v.x = a.x * s;
	v.y = a.y * s;
	v.z = a.z * s;
	return v;
}

// A vector divided by a number.
ChunkVector operator/(const ChunkVector & a, const double s)
{
	ChunkVector v;
	v.x = a.x / s;
	v.y = a.y / s;
	v.z = a.z / s;
	return v;
}

// The cross product of two vectors.
ChunkVector operator*(const ChunkVector& a, const ChunkVector& b)
{
	ChunkVector v;
	v.x=a.y*b.z - a.z*b.y;
	v.y=a.z*b.x - a.x*b.z;
	v.z=a.x*b.y - a.y*b.x;
	return v;
}


// The dot product of two vectors.
double dot(const ChunkVector& a, const ChunkVector& b)
{
	return(a.x*b.x + a.y*b.y + a.z*b.z);
}

// A vector's length.
double mod(const ChunkVector& a)
{
	return(sqrt(dot(a,a)));
}

// ChunkVector::norm: makes it one long, pointing the same way, and gives 1; one with no length stays as it is, and gives 0.
int ChunkVector::norm()
{
	double modulos = mod(*this);

	if (modulos == 0)
		return 0;

	x /= modulos;
	y /= modulos;
	z /= modulos;

	return 1;
}

//////////////////////////////////////////////
ChunkVectorInt operator+(const ChunkVectorInt& a, const ChunkVectorInt& b)
{
	ChunkVectorInt v;
	v.x=a.x+b.x;
	v.y=a.y+b.y;
	v.z=a.z+b.z;
	return v;
}


// The difference of two vectors.
ChunkVectorInt operator-(const ChunkVectorInt& a, const ChunkVectorInt& b)
{
	ChunkVectorInt v;
	v.x=a.x-b.x;
	v.y=a.y-b.y;
	v.z=a.z-b.z;
	return v;
}

// Adds a vector to this one.
ChunkVectorInt& ChunkVectorInt::operator+=(const ChunkVectorInt& a)
{
	x += a.x;
	y += a.y;
	z += a.z;

	return *this;
}

// Takes a vector from this one.
ChunkVectorInt& ChunkVectorInt::operator-=(const ChunkVectorInt& a)
{
	x -= a.x;
	y -= a.y;
	z -= a.z;

	return *this;
}

// As the game's own vector: the same three numbers.
ChunkVectorInt::operator VECTORCH () const
{
	VECTORCH v;
	v.vx = x;
	v.vy = y;
	v.vz = z;

	return v;
}

// A vector times a number, each part cut to a whole number.
ChunkVectorInt operator*(const ChunkVectorInt & a, const double s)
{
	ChunkVectorInt v;
	v.x =(int) (a.x * s);
	v.y =(int) (a.y * s);
	v.z =(int) (a.z * s);
	return v;
}

// A vector divided by a number, each part cut to a whole number.
ChunkVectorInt operator/(const ChunkVectorInt & a, const double s)
{
	ChunkVectorInt v;
	v.x =(int) (a.x / s);
	v.y =(int) (a.y / s);
	v.z =(int) (a.z / s);
	return v;
}

// A vector's length.
double  mod(const ChunkVectorInt& a)
{
	return(sqrt((double)a.x*(double)a.x+(double)a.y*(double)a.y+(double)a.z*(double)a.z));
}

// ChunkVectorInt::norm: makes it 65536 long, pointing the same way, and gives 1; one with no length stays as it is, and gives 0.
int ChunkVectorInt::norm()
{
	double modulos = mod(*this) /65536.0;

	if (modulos == 0)
		return 0;

	x =(int) (x/modulos);
	y =(int) (y/modulos);
	z =(int) (z/modulos);

	return 1;
}
////////////////////////////////////////////////////////
ChunkVectorFloat operator+(const ChunkVectorFloat& a, const ChunkVectorFloat& b)
{
	ChunkVectorFloat v;
	v.x=a.x+b.x;
	v.y=a.y+b.y;
	v.z=a.z+b.z;
	return v;
}


// The difference of two vectors.
ChunkVectorFloat operator-(const ChunkVectorFloat& a, const ChunkVectorFloat& b)
{
	ChunkVectorFloat v;
	v.x=a.x-b.x;
	v.y=a.y-b.y;
	v.z=a.z-b.z;
	return v;
}

// Adds a vector to this one.
ChunkVectorFloat& ChunkVectorFloat::operator+=(const ChunkVectorFloat& a)
{
	x += a.x;
	y += a.y;
	z += a.z;

	return *this;
}

// Takes a vector from this one.
ChunkVectorFloat& ChunkVectorFloat::operator-=(const ChunkVectorFloat& a)
{
	x -= a.x;
	y -= a.y;
	z -= a.z;

	return *this;
}

// A vector times a number.
ChunkVectorFloat operator*(const ChunkVectorFloat & a, const double s)
{
	ChunkVectorFloat v;
	v.x =(float) (a.x * s);
	v.y =(float) (a.y * s);
	v.z =(float) (a.z * s);
	return v;
}

// A vector divided by a number.
ChunkVectorFloat operator/(const ChunkVectorFloat & a, const double s)
{
	ChunkVectorFloat v;
	v.x =(float) (a.x / s);
	v.y =(float) (a.y / s);
	v.z =(float) (a.z / s);
	return v;
}

// As the game's own vector, in its fixed point: each part times 65536, cut to a whole number.
ChunkVectorFloat::operator VECTORCH () const
{
	VECTORCH v;
	v.vx =(int) (x*65536);
	v.vy =(int) (y*65536);
	v.vz =(int) (z*65536);

	return v;
}

// ChunkVectorFloat::norm: makes it one long, pointing the same way, and gives 1; one with no length stays as it is, and gives 0.
int ChunkVectorFloat::norm()
{
	float modulos =(float) mod(*this);

	if (modulos == 0)
		return 0;

	x /= modulos;
	y /= modulos;
	z /= modulos;

	return 1;
}
// A vector's length.
double  mod(const ChunkVectorFloat& a)
{
	return(sqrt((double)a.x*(double)a.x+(double)a.y*(double)a.y+(double)a.z*(double)a.z));
}
////////////////////////////////////////////////////////
ChunkShape::~ChunkShape()
{
	delete[] v_list;
	delete[] v_normal_list;
	delete[] p_normal_list;
	delete[] poly_list;
	delete[] uv_list;

	// The names, each a block of its own, and then the list that held them. The shape owns both. Its SHPTEXFN chunk only points at the
	// list: it's deleted after this, with the shape's other chunks, and reads nothing as it goes. The game's shape header takes a copy
	// of each name of its own (copy_to_shapeheader, chunk_load.cpp). (Changed 2026-12-06 for the AvP port: the list itself was never
	// given back, 4 bytes a name on every load.)
	if (texture_fns)
	{
		for (int i = 0; i < num_texfiles; i++)
		{
			delete[] texture_fns[i];
		}
	}

	delete[] texture_fns;
}

// ChunkShape::ChunkShape: an empty shape.
ChunkShape::ChunkShape()
{
	num_polys = 0;
	num_verts = 0;
	num_uvs = 0;
	num_texfiles = 0;

	v_list = 0;
	v_normal_list = 0;
	p_normal_list = 0;
	poly_list = 0;
	uv_list = 0;
	texture_fns = 0;

	radius_about_centre=0;
}

// ChunkShape::ChunkShape: a copy, with lists of its own.
ChunkShape::ChunkShape(const ChunkShape &shp)
{
	int i;

	radius = shp.radius;
	max = shp.max;
	min = shp.min;
	num_polys = shp.num_polys;
	num_verts = shp.num_verts;
	num_uvs = shp.num_uvs;
	num_texfiles = shp.num_texfiles;

	v_list = 0;
	v_normal_list = 0;
	p_normal_list = 0;
	poly_list = 0;
	uv_list = 0;
	texture_fns = 0;

	if (shp.v_list)
	{
		v_list = new ChunkVectorInt [num_verts];
		for (i=0; i < num_verts; i++)
		{
			v_list[i] = shp.v_list[i];
		}
	}

	if (shp.v_normal_list)
	{
		v_normal_list = new ChunkVectorFloat [num_verts];
		for (i=0; i < num_verts; i++)
		{
			v_normal_list[i] = shp.v_normal_list[i];
		}
	}

	if (shp.p_normal_list)
	{
		p_normal_list = new ChunkVectorFloat [num_polys];
		for (i=0; i < num_polys; i++)
		{
			p_normal_list[i] = shp.p_normal_list[i];
		}
	}

	if (shp.poly_list)
	{
		poly_list = new ChunkPoly [num_polys];
		for (i=0; i < num_polys; i++)
		{
			poly_list[i] = shp.poly_list[i];
		}
	}

	if (shp.uv_list)
	{
		uv_list = new ChunkUV_List [num_uvs];
		for (i=0; i<num_uvs; i++)
		{
			uv_list[i] = shp.uv_list[i];
		}
	}

	if (shp.texture_fns)
	{
		texture_fns = new char * [num_texfiles];
		for (i=0; i < num_texfiles; i++)
		{
			size_t const texture_fn_size = strlen (shp.texture_fns[i]) + 1;
			texture_fns[i] = new char [texture_fn_size];
			memcpy (texture_fns[i], shp.texture_fns[i], texture_fn_size);
		}
	}

	centre = shp.centre;
	radius_about_centre = shp.radius_about_centre;
}

// ChunkShape::operator=: makes this shape a copy of another, with lists of its own; given itself, it keeps what it has.
ChunkShape& ChunkShape::operator=(const ChunkShape &shp)
{
	// Given itself, a shape keeps what it has: giving its lists back first would leave nothing to copy. (Added 2026-12-06 for the
	// AvP port.)
	if (this == &shp)
	{
		return *this;
	}

	delete[] v_list;
	delete[] v_normal_list;
	delete[] p_normal_list;
	delete[] poly_list;
	delete[] uv_list;

	v_list = 0;
	v_normal_list = 0;
	p_normal_list = 0;
	poly_list = 0;
	uv_list = 0;

	// The old names, and then their list, go back before the list is forgotten. (Changed 2026-12-06 for the AvP port: the list was
	// set to 0 first, so neither the names nor the list was ever given back.)
	if (texture_fns)
	{
		for (int i = 0; i < num_texfiles; i++)
		{
			delete[] texture_fns[i];
		}
	}

	delete[] texture_fns;
	texture_fns = 0;

	radius = shp.radius;
	max = shp.max;
	min = shp.min;
	num_polys = shp.num_polys;
	num_verts = shp.num_verts;
	num_uvs = shp.num_uvs;
	num_texfiles = shp.num_texfiles;

	if (shp.v_list)
	{
		v_list = new ChunkVectorInt [num_verts];
		for (int i=0; i < num_verts; i++)
		{
			v_list[i] = shp.v_list[i];
		}
	}

	if (shp.v_normal_list)
	{
		v_normal_list = new ChunkVectorFloat [num_verts];
		for (int i=0; i < num_verts; i++)
		{
			v_normal_list[i] = shp.v_normal_list[i];
		}
	}

	if (shp.p_normal_list)
	{
		p_normal_list = new ChunkVectorFloat [num_polys];
		for (int i=0; i < num_polys; i++)
		{
			p_normal_list[i] = shp.p_normal_list[i];
		}
	}

	if (shp.poly_list)
	{
		poly_list = new ChunkPoly [num_polys];
		for (int i=0; i < num_polys; i++)
		{
			poly_list[i] = shp.poly_list[i];
		}
	}

	if (shp.uv_list)
	{
		uv_list = new ChunkUV_List [num_uvs];
		for (int i=0; i < num_uvs; i++)
		{
			uv_list[i] = shp.uv_list[i];
		}
	}

	if (shp.texture_fns)
	{
		texture_fns = new char * [num_texfiles];
		for (int i=0; i < num_texfiles; i++)
		{
			size_t const texture_fn_size = strlen (shp.texture_fns[i]) + 1;
			texture_fns[i] = new char [texture_fn_size];
			memcpy (texture_fns[i], shp.texture_fns[i], texture_fn_size);
		}
	}
	
	centre = shp.centre;
	radius_about_centre = shp.radius_about_centre;

	return *this;
}

// ChunkShape::rescale: makes it bigger or smaller by a number: its points, box and sizes.
void ChunkShape::rescale (double scale)
{
	if (v_list)
	{
		for (int i=0; i < num_verts; i++)
		{
			v_list[i].x =(int) (v_list[i].x*scale);
			v_list[i].y =(int) (v_list[i].y*scale);
			v_list[i].z =(int) (v_list[i].z*scale);
		}
	}

	radius =(float) (radius*scale);
	max.x =(int) (max.x*scale);
	max.y =(int) (max.y*scale);
	max.z =(int) (max.z*scale);
	
	min.x =(int) (min.x*scale);
	min.y =(int) (min.y*scale);
	min.z =(int) (min.z*scale);

	centre = centre*scale;
	radius_about_centre = (float) (radius_about_centre*scale);
}


// VMod_Arr_Item::VMod_Arr_Item: an empty entry.
VMod_Arr_Item::VMod_Arr_Item()
{
}

// VMod_Arr_Item::~VMod_Arr_Item: lets what it holds go.
VMod_Arr_Item::~VMod_Arr_Item()
{
}

// VMod_Arr_Item::VMod_Arr_Item: a copy.
VMod_Arr_Item::VMod_Arr_Item(const VMod_Arr_Item & vma)
{
	branch_no = vma.branch_no;
	flags = vma.flags;
	spare = vma.spare;
	object_index=vma.object_index;
}

// VMod_Arr_Item::operator=: makes this entry a copy of another.
VMod_Arr_Item& VMod_Arr_Item::operator=(const VMod_Arr_Item & vma)
{
	if (&vma == this) return(*this);

	branch_no = vma.branch_no;
	flags = vma.flags;
	spare = vma.spare;
	object_index=vma.object_index;

	return(*this);
}

// Whether two entries are the same one in memory, for the list template.
BOOL operator==(const VMod_Arr_Item & vm1, const VMod_Arr_Item & vm2)
{
	return(&vm1 == &vm2);
}

// Whether two entries are not the same one in memory.
BOOL operator!=(const VMod_Arr_Item & vm1, const VMod_Arr_Item & vm2)
{
	return(&vm1 != &vm2);
}

///////////////////////////////////////

// Adjacent_Module::Adjacent_Module: an empty entry.
Adjacent_Module::Adjacent_Module()
{
	flags = 0;
	entry_point.x=0;
	entry_point.y=0;
	entry_point.z=0;
}

// Adjacent_Module::~Adjacent_Module: lets what it holds go.
Adjacent_Module::~Adjacent_Module()
{
}

// Adjacent_Module::Adjacent_Module: a copy.
Adjacent_Module::Adjacent_Module(const Adjacent_Module & am)
{
	object_index=am.object_index;
	flags = am.flags;
	entry_point = am.entry_point;
}

// Adjacent_Module::operator=: makes this entry a copy of another.
Adjacent_Module& Adjacent_Module::operator=(const Adjacent_Module & am)
{
	if (&am == this) return(*this);

	object_index=am.object_index;
	flags = am.flags;
	entry_point = am.entry_point;

	return(*this);
}

// Whether two entries are the same one in memory, for the list template.
BOOL operator==(const Adjacent_Module & am1, const Adjacent_Module & am2)
{
	return(&am1 == &am2);
}

// Whether two entries are not the same one in memory.
BOOL operator!=(const Adjacent_Module & am1, const Adjacent_Module & am2)
{
	return(&am1 != &am2);
}


///////////////////////////////////////

// Whether two changes are the same one in memory, for the list template.
BOOL operator==(poly_change_info const &f1, poly_change_info const &f2)
{
	return(&f1 == &f2);
}

// Whether two changes are not the same one in memory.
BOOL operator!=(poly_change_info const &f1, poly_change_info const &f2)
{
	return(&f1 != &f2);
}


//////////////////////////////////////////////
ChunkAnimFrame::~ChunkAnimFrame()
{
	delete[] name;
	delete[] v_list;
	delete[] p_normal_list;
}

// ChunkAnimFrame::ChunkAnimFrame: an empty frame.
ChunkAnimFrame::ChunkAnimFrame()
{
	name=0;
	num_polys=0;
	num_verts=0;
	v_list=0;
	p_normal_list=0;
	flags=num_interp_frames=pad3=pad4=0;
}

// ChunkAnimFrame::ChunkAnimFrame: a copy, with lists of its own.
ChunkAnimFrame::ChunkAnimFrame(const ChunkAnimFrame & frm)
{
	name = 0;
	p_normal_list = 0;
	v_list=0;

	if (frm.name)
	{
		name = new char[strlen(frm.name)+1];
		strcpy(name, frm.name);
	}

	num_polys = frm.num_polys;
	num_verts = frm.num_verts;

	if (num_polys)
	{
		p_normal_list = new ChunkVectorFloat[num_polys];
		for (int i=0;i < num_polys;i++)
		{
			p_normal_list[i] = frm.p_normal_list[i];
		}
	}
	
	if (num_verts)
	{
		v_list = new ChunkVectorInt[num_verts];
		for (int i=0;i < num_verts;i++)
		{
			v_list[i]=frm.v_list[i];
		}
	}

	flags = frm.flags;
	num_interp_frames = frm.num_interp_frames;
	pad3 = frm.pad3;
	pad4 = frm.pad4;
}
/*
ChunkAnimFrame::ChunkAnimFrame(ChunkAnimFrame* startframe,ChunkAnimFrame* endframe,int startwt,int endwt,ChunkShape const *cs)
{
	name=0;
	num_polys=startframe->num_polys;
	num_verts=startframe->num_verts;
	flags=startframe->flags|animframeflag_interpolated_frame;
	num_interp_frames=0;
	pad3=0;
	pad4=0;

	v_list=new ChunkVector[num_verts];
	p_normal_list=new ChunkVector[num_polys];

	double start_mult=startwt/(double)(startwt+endwt);
	double end_mult=endwt/(double)(startwt+endwt);

	for(int i=0;i<num_verts;i++)
	{
		v_list[i].x=startframe->v_list[i].x*start_mult+endframe->v_list[i].x*end_mult;
		v_list[i].y=startframe->v_list[i].y*start_mult+endframe->v_list[i].y*end_mult;
		v_list[i].z=startframe->v_list[i].z*start_mult+endframe->v_list[i].z*end_mult;
	}

	for(i=0;i<num_polys;i++)
	{
		ChunkVector v1=cs->v_list[cs->poly_list[i].vert_ind[1]]-cs->v_list[cs->poly_list[i].vert_ind[0]];	
		ChunkVector v2=cs->v_list[cs->poly_list[i].vert_ind[2]]-cs->v_list[cs->poly_list[i].vert_ind[0]];
		ChunkVector norm;
		norm.x=v1.y*v2.z-v1.z*v2.y;	
		norm.y=v1.z*v2.x-v1.x*v2.z;	
		norm.z=v1.x*v2.y-v1.y*v2.x;
		double length=sqrt(norm.x*norm.x+norm.y*norm.y+norm.z*norm.z);	
		cs->p_normal_list[i]=norm*(1/length);
	}

}
*/
ChunkAnimFrame& ChunkAnimFrame::operator=(const ChunkAnimFrame &frm)
{
	delete[] name;
	delete[] v_list;
	delete[] p_normal_list;

	name = 0;
	v_list=0;
	p_normal_list = 0;
	
	if (frm.name)
	{
		name = new char[strlen(frm.name)+1];
		strcpy(name, frm.name);
	}

	num_polys = frm.num_polys;
	num_verts = frm.num_verts;

	if (num_polys)
	{
		p_normal_list = new ChunkVectorFloat[num_polys];
		for (int i = 0;i < num_polys; i++)
		{
			p_normal_list[i] = frm.p_normal_list[i];
		}
	}
	
	if (num_verts)
	{
		v_list = new ChunkVectorInt[num_verts];
		for (int i = 0;i < num_verts; i++)
		{
			v_list[i] = frm.v_list[i];
		}
	}

	flags = frm.flags;
	num_interp_frames = frm.num_interp_frames;
	pad3 = frm.pad3;
	pad4 = frm.pad4;
	return *this;
}


// ChunkAnimSequence::~ChunkAnimSequence: lets what it holds go.
ChunkAnimSequence::~ChunkAnimSequence()
{
	delete[] name;

	for (int i = 0;i < NumFrames; i++)
	{
		delete Frames[i];
	}

	delete[] Frames;
	delete[] v_normal_list;
}

// ChunkAnimSequence::ChunkAnimSequence: an empty sequence.
ChunkAnimSequence::ChunkAnimSequence()
{
	SequenceNum = -1;
	name = 0;
	NumFrames = 0;
	Frames = 0;
	flags = pad2 = pad3= pad4 = 0;
	
	num_verts = 0;
	v_normal_list = 0;
	min.x = min.y = min.z = 0;
	max.x = max.y = max.z = 0;
	radius = 0;
}

// ChunkAnimSequence::ChunkAnimSequence: a copy, with frames of its own.
ChunkAnimSequence::ChunkAnimSequence(const ChunkAnimSequence & seq)
{
	SequenceNum = seq.SequenceNum;

	name = 0;
	Frames = 0;

	if (seq.name)
	{
		name = new char[strlen(seq.name)+1];
		strcpy(name, seq.name);
	}

	NumFrames = seq.NumFrames;
	if (NumFrames)
	{
		Frames = new ChunkAnimFrame*[NumFrames];
		for (int i = 0;i < NumFrames; i++)
		{
			Frames[i] = new ChunkAnimFrame(*seq.Frames[i]);
		}
	}
	
	flags = seq.flags;
	pad2 = seq.pad2;
	pad3 = seq.pad3;
	pad4 = seq.pad4;
	
	num_verts = seq.num_verts;
	if (num_verts)
	{
		v_normal_list = new ChunkVectorFloat[num_verts];
		for (int i = 0; i < num_verts; i++)
		{
			v_normal_list[i]=seq.v_normal_list[i];
		}
	}
	else v_normal_list = 0;
	min = seq.min;
	max = seq.max;
	radius = seq.radius;
}

// ChunkAnimSequence::operator=: makes this sequence a copy of another, with a name, frames and point normals of its own.
ChunkAnimSequence& ChunkAnimSequence::operator=(const ChunkAnimSequence &seq)
{
	delete[] name;
	delete[] Frames;
	delete[] v_normal_list;

	name = 0;
	Frames = 0;
	v_normal_list = 0;

	SequenceNum = seq.SequenceNum;

	if (seq.name)
	{
		name = new char[strlen(seq.name)+1];
		strcpy(name, seq.name);
		
	}

	NumFrames = seq.NumFrames;
	if (NumFrames)
	{
		Frames = new ChunkAnimFrame*[NumFrames];
		for (int i = 0; i < NumFrames; i++)
		{
			Frames[i] = new ChunkAnimFrame(*seq.Frames[i]);
		}
	}

	flags = seq.flags;
	pad2 = seq.pad2;
	pad3 = seq.pad3;
	pad4 = seq.pad4;
	
	num_verts = seq.num_verts;
	if (num_verts)
	{
		v_normal_list = new ChunkVectorFloat[num_verts];
		for (int i = 0; i < num_verts; i++)
		{
			v_normal_list[i] = seq.v_normal_list[i];
		}
	}

	min = seq.min;
	max = seq.max;
	radius = seq.radius;
	return *this;
}


// The numbers the normals step below goes by all come from the level file: the shape's polygons and their corners, and each frame's
// lists. The step adds each frame's normal of a polygon to the normal of each of that polygon's corners, so a corner past the shape's
// points, or a frame with fewer polygon normals than the shape has polygons, would read and write past the end of a list. The loader
// checks a shape's own numbers (shape_numbers_are_valid, chunk_shape.cpp), but not how its animations' frames fit it, and any path
// that reaches the step without that check would reach those lists too. So everything the step reads is checked here, at the use,
// before anything is written. (Added 2026-12-05 for the AvP port.)
static bool sequence_fits_shape (ChunkAnimSequence const & sequence, ChunkShape const & shape, List<int> const * poly_not_in_bb)
{
	if (shape.num_verts < 0 || shape.num_polys < 0 || (shape.num_polys > 0 && !shape.poly_list))
	{
		return false;
	}

	// a list of point normals made by an earlier call is only used again for a shape with as many points
	if (sequence.v_normal_list && sequence.num_verts != shape.num_verts)
	{
		return false;
	}

	if (sequence.NumFrames < 0 || (sequence.NumFrames > 0 && !sequence.Frames))
	{
		return false;
	}

	int const most_corners = (int)(sizeof (shape.poly_list[0].vert_ind) / sizeof (shape.poly_list[0].vert_ind[0]));

	for (int i = 0; i < shape.num_polys; i++)
	{
		ChunkPoly const & polygon = shape.poly_list[i];

		if (polygon.num_verts < 0 || polygon.num_verts > most_corners)
		{
			return false;
		}

		for (int j = 0; j < polygon.num_verts; j++)
		{
			if (polygon.vert_ind[j] < 0 || polygon.vert_ind[j] >= shape.num_verts)
			{
				return false;
			}
		}
	}

	for (int k = 0; k < sequence.NumFrames; k++)
	{
		ChunkAnimFrame const * const frame = sequence.Frames[k];

		// every frame gives a normal for each of the shape's polygons
		if (!frame || frame->num_polys < shape.num_polys || (shape.num_polys > 0 && !frame->p_normal_list))
		{
			return false;
		}

		if (frame->num_verts < 0 || (frame->num_verts > 0 && !frame->v_list))
		{
			return false;
		}

		// the box marks which of the shape's points to count, and looks each of the frame's points up in those marks
		if (poly_not_in_bb && frame->num_verts > shape.num_verts)
		{
			return false;
		}
	}

	return true;
}

// ChunkAnimSequence::UpdateNormalsAndExtents: makes the sequence's point normals and its box from its frames and its shape. Every number it goes by is checked first: gives back false, and changes nothing, when the shape or a frame doesn't fit (sequence_fits_shape, chunk_type.cpp). (Changed 2026-12-05 for the AvP port: it gave back nothing, and checked nothing.).
bool ChunkAnimSequence::UpdateNormalsAndExtents(ChunkShape const * cs,List<int>* poly_not_in_bb)
{
	// no shape: nothing to make, and nothing wrong
	if (!cs)
		return true;

	if (!sequence_fits_shape (*this, *cs, poly_not_in_bb))
	{
		return false;
	}

	num_verts=cs->num_verts;

	if (!v_normal_list)
	{
		v_normal_list = new ChunkVectorFloat[cs->num_verts];
	}

	for (int i = 0; i < num_verts; i++)
	{
		v_normal_list[i].x = 0;
		v_normal_list[i].y = 0;
		v_normal_list[i].z = 0;
	}

	for(int i = 0; i < cs->num_polys; i++)
	{
		const ChunkPoly* cp = &cs->poly_list[i];

		for (int j = 0; j < cp->num_verts; j++)
		{
			int vi = cp->vert_ind[j];
			for (int k = 0; k < NumFrames; k++)
			{
				v_normal_list[vi] += Frames[k]->p_normal_list[i];
			}
		}
	}
	for (int i = 0; i< num_verts; i++)
	{
		double length = mod(v_normal_list[i]);
		if (length)
		{
			v_normal_list[i] = v_normal_list[i]/length;
		}
		else
		{
			v_normal_list[i].x = 1;
			v_normal_list[i].y = 0;
			v_normal_list[i].z = 0;
		}
	}

	max.x = -2000000000;
	max.y = -2000000000;
	max.z = -2000000000;
	
	min.x = 2000000000;
	min.y = 2000000000;
	min.z = 2000000000;
	
	radius = 0;
	
	int* vert_in_bb  =0;
	bool counted = false;   // whether any point is counted in the box, below
	if (poly_not_in_bb)
	{
		vert_in_bb = new int[cs->num_verts];
		for (int i = 0; i < cs->num_verts; i++)
		{
			vert_in_bb[i] = 0;
		}
		for (int i = 0; i < cs->num_polys; i++)
		{
			if (poly_not_in_bb->contains(i))
				continue;

			const ChunkPoly* cp = &cs->poly_list[i];
			for (int j = 0; j < cp->num_verts; j++)
			{
				vert_in_bb[cp->vert_ind[j]] = 1;
			}
		}
	}
	for(int i = 0; i < NumFrames; i++)
	{
		ChunkAnimFrame* caf = Frames[i];
		for (int j = 0; j < caf->num_verts; j++)
		{
			if (vert_in_bb && !vert_in_bb[j])
				continue;

			counted = true;
			// ::max and ::min: this class has members called max and min, which a plain call would find first
			max.x = ::max(max.x, caf->v_list[j].x);
			max.y = ::max(max.y, caf->v_list[j].y);
			max.z = ::max(max.z, caf->v_list[j].z);

			min.x = ::min(min.x, caf->v_list[j].x);
			min.y = ::min(min.y, caf->v_list[j].y);
			min.z = ::min(min.z, caf->v_list[j].z);
			
			double temp_rad = mod(caf->v_list[j]);
			
			radius = ::max (radius, (float)temp_rad);
		}
	}
	delete[] vert_in_bb;

	// A sequence with no point counted in its box, because its frames have no points or all its polygons are left out of the box, has no
	// size: its box is the single place at its middle, and its radius 0, rather than the starting numbers above, which no box can have.
	// (Added 2026-11-14 for the AvP port.)
	if (!counted)
	{
		max.x = max.y = max.z = 0;
		min.x = min.y = min.z = 0;
		radius = 0;
	}

	return true;
}

// ChunkAnimSequence::DeleteInterpolatedFrames: takes out the frames that were worked out between others.
void ChunkAnimSequence::DeleteInterpolatedFrames()
{
	int NewNumFrames=NumFrames;
	for(int i=0;i<NumFrames;i++)
	{
		if(Frames[i]->flags & animframeflag_interpolated_frame)NewNumFrames--;
	}
	if(NewNumFrames==NumFrames)return;

	int framepos=0;
	for(int i=0;i<NumFrames;i++)
	{
		if(Frames[i]->flags & animframeflag_interpolated_frame) continue;
		Frames[framepos++]=Frames[i];
	}
	// The list keeps its old size: the spare room at the end does no harm, and it can only be given back with delete[],
	// because new[] made it.
	NumFrames=NewNumFrames;
}

// ChunkAnimSequence::GenerateInterpolatedFrames: takes out the worked-out frames; the code that made new ones is commented out.
void ChunkAnimSequence::GenerateInterpolatedFrames(ChunkShape const *cs)
{
	DeleteInterpolatedFrames();
	/*
	int NewNumFrames=NumFrames;
	for(int i=0;i<NumFrames;i++)
	{
		NewNumFrames+=Frames[i]->num_interp_frames;
	}
	if(NewNumFrames==NumFrames) return;

	ChunkAnimFrame** NewFrames=new ChunkAnimFrame*[NewNumFrames];
	
	int framepos=0;
	for( i=0;i<NumFrames;i++ )
	{
		NewFrames[framepos++]=Frames[i];
		if(Frames[i]->num_interp_frames==0)continue;

		ChunkAnimFrame* startframe=Frames[i];
		ChunkAnimFrame*	endframe=Frames[(i+1)%NumFrames];
		
		for(int j=0;j<startframe->num_interp_frames;j++)
		{
			NewFrames[framepos++]=new ChunkAnimFrame(startframe,endframe,startframe->num_interp_frames-j,j+1,cs);
		}
	}
	delete[] Frames;
	Frames=NewFrames;
	NumFrames=NewNumFrames;
	*/
}
