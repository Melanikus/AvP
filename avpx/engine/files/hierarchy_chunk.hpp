// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   added a check on the shape set collection numbers a level file gives
//   a hierarchy can say whether the game can build it
// Modified 2026-12-01 for the AvP port:
//   a model's list of detail-level distances gives its distances only when it holds exactly ten

#ifndef _hierchnk_hpp
#define _hierchnk_hpp 1

#include "chunk.hpp"
#include "list_tem.hpp"
#include "chunk_type.hpp"

class Object_Chunk;
class Object_Hierarchy_Data_Chunk;
class Object_Hierarchy_Name_Chunk;

class Shape_Chunk;

#ifdef MAXEXPORT
	class INode;
#endif


// Object_Hierarchy_Chunk (OBJCHIER): one section of a hierarchical model, such as a creature's body: its data, its name, and the sections below it as children.
class Object_Hierarchy_Chunk : public Chunk_With_Children
{
public:

	// A new one with no children.
	Object_Hierarchy_Chunk(Chunk_With_Children * parent)
	: Chunk_With_Children (parent, "OBJCHIER")
	{}
	// constructor from buffer
	Object_Hierarchy_Chunk (Chunk_With_Children * const parent,const char *, size_t const);

	List <Object_Hierarchy_Chunk *> list_h_children();   // the sections right below it

	Object_Hierarchy_Data_Chunk * get_data ();   // its data chunk, or none
	Object_Hierarchy_Name_Chunk * get_name ();   // its name chunk, or none

	// Can the game build this hierarchy? Asked of a hierarchy's outermost chunk, once all the file's chunks have checked themselves. See the .cpp.
	bool can_be_built();


#ifdef MAXEXPORT
	INode* node;
#endif

private:

	bool section_can_be_built();   // whether this section, and every section below it, can be built: see the .cpp

};

// Object_Hierarchy_Data_Chunk (OBJHIERD): a section's data: the name of its object, the object once found, and a list of extra numbers.
class Object_Hierarchy_Data_Chunk : public Chunk
{
public:

	Object_Hierarchy_Data_Chunk (Object_Hierarchy_Chunk * parent, const char * obname);   // a new one for the object of that name
	Object_Hierarchy_Data_Chunk (Chunk_With_Children * parent, const char * sdata, size_t /*ssize*/);

	~Object_Hierarchy_Data_Chunk ();   // lets what it holds go

	int num_extra_data;
	int* extra_data;

	Object_Chunk * const object;

	virtual size_t size_chunk ();   // how many bytes it takes written, its heading included

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	virtual void post_input_processing();   // finishes once the whole file is read

	void find_object_for_this_section(); //find the object_chunk from the name

	char * ob_name;

private:

	friend class Object_Hierarchy_Chunk;


};


// This chunk will normally go in the root as a way of identifiying the hierarchy
class Object_Hierarchy_Name_Chunk : public Chunk
{
public:

	Object_Hierarchy_Name_Chunk (Object_Hierarchy_Chunk * parent, const char * hname);   // a new one with a name
	Object_Hierarchy_Name_Chunk (Chunk_With_Children * parent, const char * sdata, size_t /*ssize*/);
	~Object_Hierarchy_Name_Chunk();   // lets what it holds go

	char * hierarchy_name;

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk ()
	{
		size_t hierarchy_name_length = strlen (hierarchy_name);
		return(chunk_size = 12 + hierarchy_name_length + 4 - hierarchy_name_length%4);
	}

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

private:

	friend class Object_Hierarchy_Chunk;


};


// Replaced_Shape_Details: in a set of other shapes, the object whose shape is replaced and the object that replaces it.
struct Replaced_Shape_Details
{
	// lets what it holds go
	~Replaced_Shape_Details()
	{
		delete[] old_object_name;
		delete[] new_object_name;
	}

	//object name of shape to be replaced
	char* old_object_name;
	//object that replaces it.
	char* new_object_name;
};


#define Avp_ShapeSet_Flag_Female 0x00000001

#define List_Object_Hierarchy_Alternate_Shape_Set_Chunk(parent,list) (parent)->lookup_child("OBHALTSH",list)
// Object_Hierarchy_Alternate_Shape_Set_Chunk (OBHALTSH): a set of other shapes for a model, such as another look of a creature: its name, number, the shapes it replaces and flags.
class Object_Hierarchy_Alternate_Shape_Set_Chunk : public Chunk
{
public :
	Object_Hierarchy_Alternate_Shape_Set_Chunk(Chunk_With_Children* parent,int num,const char* name);   // a new one with a number and a name
	Object_Hierarchy_Alternate_Shape_Set_Chunk(Chunk_With_Children* parent,const char* name);   // a new one with a name and the next free number
	Object_Hierarchy_Alternate_Shape_Set_Chunk (Chunk_With_Children * parent, const char * data, size_t /*ssize*/);
	~Object_Hierarchy_Alternate_Shape_Set_Chunk();   // lets what it holds go

	virtual size_t size_chunk();   // how many bytes it takes written, its heading included

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	char* Shape_Set_Name;
	int Shape_Set_Num;

	List<Replaced_Shape_Details*> Replaced_Shape_List;

	int flags;
	int spare[3];

private:


};


#define AvP_HColl_Flag_NotRandom 0x00000001

#define List_Hierarchy_Shape_Set_Collection_Chunk(parent,list) (parent)->lookup_child("HSETCOLL",list)
//this chunk hold a list of indeces for shape_set_chunks that should be applied
class Hierarchy_Shape_Set_Collection_Chunk : public Chunk
{
public :
	Hierarchy_Shape_Set_Collection_Chunk(Chunk_With_Children* parent,int num,const char* name);   // a new one with a number and a name
	Hierarchy_Shape_Set_Collection_Chunk (Chunk_With_Children * parent, const char * data, size_t /*ssize*/);
	~Hierarchy_Shape_Set_Collection_Chunk();   // lets what it holds go

	virtual size_t size_chunk();   // how many bytes it takes written, its heading included

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	char* Set_Collection_Name;
	int Set_Collection_Num;

	List<int> Index_List;

	int TypeIndex;
	int flags;

	// The game keeps a list of collections, just long enough for the highest number it finds, and uses each
	// collection's number as its place in that list. The number comes straight from the level file, so it could be
	// anything, with the same dangers as Indexed_Sound_Chunk::index_is_valid describes. Numbers in the game's own files
	// run from 2 to 18, so this limit leaves plenty of room. Anything using the number as a place in a list must skip a
	// collection that fails this check.
	static const int Max_Set_Collection_Number = 4095;
	bool number_is_valid() const { return Set_Collection_Num >= 0 && Set_Collection_Num <= Max_Set_Collection_Number; }   // whether its number is 0 to Max_Set_Collection_Number
};

// Hierarchy_Degradation_Distance_Chunk (HIDEGDIS): a model's distances for its detail levels.
class Hierarchy_Degradation_Distance_Chunk : public Chunk
{
public :
	Hierarchy_Degradation_Distance_Chunk(Chunk_With_Children * parent, const char * data, size_t /*ssize*/);   // reads it from its bytes in the file
	Hierarchy_Degradation_Distance_Chunk(Chunk_With_Children* parent,int _num_detail_levels);   // a new one with room for a number of detail levels
	~Hierarchy_Degradation_Distance_Chunk();   // lets what it holds go

	virtual size_t size_chunk();   // how many bytes it takes written, its heading included

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	int num_detail_levels;
	int* distance_array;

	// The distances for a model's ten detail levels, one for each: the game reads ten of them (copy_rif_data_as_hierarchy in
	// projload.cpp). The list's count comes from the file, so a list that doesn't hold exactly ten gives 0, and the game then uses its
	// own distances, as it does for a model with no list. Every stock model with a list holds ten.
	int const * distances_for_ten_levels() const;

private:
};

// Hierarchy_Bounding_Box_Chunk (HIERBBOX): a model's box: its least and greatest corners.
class Hierarchy_Bounding_Box_Chunk :public Chunk
{
public :
	Hierarchy_Bounding_Box_Chunk(Chunk_With_Children * parent,const char*data,size_t datasize);   // reads it from its bytes in the file

	// A new one with no box set.
	Hierarchy_Bounding_Box_Chunk(Chunk_With_Children * parent)
	:Chunk(parent,"HIERBBOX")
	{}

	virtual void fill_data_block (char * data_start);   // writes its bytes into a block

	// how many bytes it takes written, its heading included
	virtual size_t size_chunk()
	{return chunk_size=12+6*4;}

	ChunkVectorInt min;
	ChunkVectorInt max;
};
#endif
