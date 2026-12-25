// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing
//   a track's sound's ranges past FarthestPlace are put there, and the level loads, saying so: they refused it
//   a module's data takes out an AI slave chunk that found no master, and the module is an AI room of its own: it was refused
// Modified 2026-12-06 for the AvP port:
//   numbers the file keeps as 4 bytes are read and written as 4 bytes (uint32_t), never as an unsigned long, which is 8 bytes on some systems
//   an object's module data is only made inside an object: the module chunks inside it take the chunk holding it for one
// Modified 2026-11-03 for the AvP port:
//   object headers in level files are read without going past their end, and names and other text are
//   copied using their exact measured length, so they always fit; code only the level editor used was removed
//   a child chunk whose size cannot be real is refused
//   the copy of an object's name moved to chunk_object_name.hpp
//   a module's lists and an object's track and alternate places are measured against their chunks before they're made
//   an object's header is only made inside an object, because it writes through its parent
//   a jump in a module's list of what it can see has to go forward
//   a track's sound has to be its middle, start or end sound
//   a track's times have to be ones the game can work through
//   a name is only read as far as the end of its chunk
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk
//   every place an object, a track, an alternative location or a module's entry point gives has to be inside the level, as CheckPlace in
//   chunk.hpp says
//   every turn an object, a track or an alternative location gives has to fit, as CheckTurn in chunk.hpp says
//   a module's amount of echo has to be a real number
// Modified 2026-11-14 for the AvP port:
//   an item in a module's list of what it can see may have no flags, and a module only the flags a level maker can set
// Modified 2026-12-06 for the AvP port:
//   an object's notes are written back without reading past their end
//   an object finds its level's name for its ID with one walk of its parent's chunks for all the objects, not one walk each
//   a level file's objects join their shapes' lists without a walk of the list for each one (assoc_with_shape_first_time)

#include <stdint.h>
#include <string>
#include "chunk.hpp"
#include "real_numbers.h"
#include "chunk_type.hpp"
#include "mishchnk.hpp"
#include "chunk_object.hpp"
#include "chunk_waypoint.hpp"   // AI_Module_Slave_Chunk: a module's data takes out one that found no master
#include "chunk_shape.hpp"
#include "environment_chunk.hpp"
#include "md5.h"
// Class Object_Chunk functions

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(chunk_object)

RIF_IMPLEMENT_DYNCREATE("RBOBJECT",Object_Chunk)

/*
Children for Object_Chunk :

"OBJHEAD1"		Object_Header_Chunk
"OBINTDT"		Object_Interface_Data_Chunk
"OBJPRJDT"		Object_Project_Data_Chunk
"MODULEDT"		Object_Module_Data_Chunk
"SHPVTINT"		Shape_Vertex_Intensities_Chunk
"OBJTRAK2"		Object_Track_Chunk2
"TRAKSOUN"		Object_Track_Sound_Chunk
"OBANSEQS"		Object_Animation_Sequences_Chunk
"PLOBJLIT"		Placed_Object_Light_Chunk
"ALTLOCAT"		Object_Alternate_Locations_Chunk
*/





// from buffer
Object_Chunk::Object_Chunk(Chunk_With_Children * parent, const char *data, size_t size)
: Lockable_Chunk_With_Children (parent, "RBOBJECT"),
 object_data ()
{
	const char * buffer_ptr = data;

	object_data_store = (ChunkObject *) &object_data;
	
	while ((data-buffer_ptr)< (signed) size) {

		if (!ChildChunkFits(data, buffer_ptr, (signed) size)) {
			RefuseChildChunk("RBOBJECT", data);
			break;
		}

		DynCreate(data);
		data += *(int *)(data + 8);

	}

	program_object_index=-1;

}

// Object_Chunk::~Object_Chunk: has nothing of its own to let go; its children are let go of as a chunk with children.
Object_Chunk::~Object_Chunk()
{
}

// Object_Chunk::get_header: its header chunk, or none.
Object_Header_Chunk * Object_Chunk::get_header()
{
	
	return (Object_Header_Chunk *) this->lookup_single_child ("OBJHEAD1");


}

// Object_Chunk::get_assoc_shape: the shape its header names, or none.
Shape_Chunk * Object_Chunk::get_assoc_shape()
{
	if (!get_header()) return 0;

	return get_header()->associated_shape;

}

// Object_Chunk::assoc_with_shape: makes it the object of a shape, leaving its old one.
BOOL Object_Chunk::assoc_with_shape (Shape_Chunk * shpch)
{
	Object_Header_Chunk * obhead = get_header();
	
	if (!obhead) return 0;

	// check that we are not already associated with this shape

	if (obhead->associated_shape == shpch) return 1;

	Shape_Header_Chunk * shphead = shpch->get_header();

	if (!shphead) return 0;

	// deassociate with the old shape

	if (obhead->associated_shape)
		deassoc_with_shape (obhead->associated_shape);

	// associate with the new

	obhead->associated_shape = shpch;

	if (!shphead->associated_objects_store.contains(this))
		shphead->associated_objects_store.add_entry(this);

	return 1;

}

// assoc_with_shape, for the objects of a level file being read (File_Chunk::post_input_processing), each still with no shape. An
// object is in a shape's list of objects exactly when its header names that shape: assoc_with_shape and deassoc_with_shape are the
// only code that changes either, and they change both together. Given another shape than the object's own, deassoc_with_shape would
// clear the header and leave the object in its shape's list. Its two callers here hand it the object's own shape (assoc_with_shape,
// and Object_Chunk::destroy, which nothing calls), and the one function that can hand it another, Shape_Chunk::deassoc_with_object,
// has no caller in the game or the level editor. So an object whose header names no shape is in no list, and it joins its shape's
// list without the walk assoc_with_shape makes to see whether it's there already. With that walk, N objects of one shape took N x N
// steps to load (CalculateID below gives the times). An object that already has a shape goes through assoc_with_shape, as before.
// (Added 2026-12-06 for the AvP port.)
BOOL Object_Chunk::assoc_with_shape_first_time (Shape_Chunk * shpch)
{
	Object_Header_Chunk * obhead = get_header();

	if (!obhead) return 0;

	if (obhead->associated_shape) return assoc_with_shape (shpch);

	Shape_Header_Chunk * shphead = shpch->get_header();

	if (!shphead) return 0;

	obhead->associated_shape = shpch;
	shphead->associated_objects_store.add_entry(this);

	return 1;
}

// Object_Chunk::deassoc_with_shape: it is no longer the object of a shape.
BOOL Object_Chunk::deassoc_with_shape (Shape_Chunk * shpch)
{
	Shape_Header_Chunk * shphead = shpch->get_header();

	if (!shphead) return 0;

	if (shphead->associated_objects_store.contains(this))
		shphead->associated_objects_store.delete_entry(this);
	
 	Object_Header_Chunk * obhead = get_header();

	obhead->associated_shape = 0;
	
	return 1;

}

	

	

// Object_Chunk::set_lock_user: writes the user's name into its header, 16 letters at most.
void Object_Chunk::set_lock_user (char * user)
{
	Object_Header_Chunk * hdptr = get_header();
	
	if (!hdptr) return;

	strncpy (hdptr->lock_user, user,16);

	hdptr->lock_user[16] = 0;
}	


// Object_Chunk::inc_v_no: its header's version number one more.
BOOL Object_Chunk::inc_v_no ()
{
	Object_Header_Chunk * hdptr = get_header();

	if (!hdptr) return (FALSE);

	hdptr->version_no++;

	return (TRUE);
}

// Object_Chunk::same_and_updated: whether another chunk is this object, by name, with a higher version.
BOOL Object_Chunk::same_and_updated(Object_Chunk & obj)
{
	
	Object_Header_Chunk * hd1ptr = get_header();

	if (!hd1ptr) return (0);

	Object_Header_Chunk * hd2ptr = obj.get_header();

	if (!hd2ptr) return (0);

	return (hd1ptr->version_no < hd2ptr->version_no && 
		(!strcmp(obj.object_data.o_name, object_data.o_name)) );

}

// Object_Chunk::assoc_with_shape_no: finds the shape of the file its header's shape number names, and makes it this object's.
BOOL Object_Chunk::assoc_with_shape_no(File_Chunk *fc)
{
	Object_Header_Chunk * hdptr = get_header();
	Shape_Chunk * shp = NULL;
	Shape_Header_Chunk * shphd;
	
	if (!hdptr) return (FALSE);

	List<Chunk *> chlst;
	fc->lookup_child("REBSHAPE",chlst);
	
	LIF<Chunk *> l(&chlst);
	for (; !l.done(); l.next())
	{
		shp = (Shape_Chunk *)l();
		shphd = shp->get_header();
		if (shphd)
		{
			if (hdptr->shape_id_no == shphd->file_id_num)
				break;
		}
	}
	if (!l.done())
	{
		assoc_with_shape(shp);
	}
	else
	{
		return(FALSE);
	}	

	return(TRUE);
	
	
}




// Object_Chunk::post_input_processing: finishes once the whole file is read.
void Object_Chunk::post_input_processing()
{
	CalculateID();	
	
	if (get_header())
		if (get_header()->flags & GENERAL_FLAG_LOCKED)
			external_lock = TRUE;

	Chunk_With_Children::post_input_processing();

}


// Object_Chunk::get_vmod_chunk: its module's list of what it can see, or none.
VModule_Array_Chunk * Object_Chunk::get_vmod_chunk()
{
	Object_Module_Data_Chunk * omdc = 0;
	
 	omdc = (Object_Module_Data_Chunk *) lookup_single_child ("MODULEDT");
	
	
	if (omdc)
	{
		VModule_Array_Chunk * vmac = 0;
		vmac = (VModule_Array_Chunk *)omdc->lookup_single_child ("VMDARRAY") ;
		
		if (vmac) return(vmac);
	}
	
	return(0);
	
	
}

// Object_Chunk::destroy: takes this object out of every other object's list of what it can see, before it goes: the jumps past it move one back, and a list left empty goes.
void Object_Chunk::destroy(File_Chunk * fc)
{
	List<Chunk *> cl;
	fc->lookup_child("RBOBJECT",cl);
	
	for (LIF<Chunk *> cli(&cl); !cli.done(); cli.next())
	{
		Object_Chunk * ob = (Object_Chunk *)cli();
		assert(ob);

		if (ob == this) continue;
		
		VModule_Array_Chunk * vmac = ob->get_vmod_chunk();
		
		BOOL in_object_va = FALSE;
		
		if (vmac)
		{
			int pos=0;
			for(int i=0;i<vmac->num_array_items;i++)
			{
								
				if (vmac->vmod_array[i].object_index==object_data.index_num)
				{
					in_object_va=TRUE;
					//update branch indeces for branches that go beyond this point
					for(int j=0;j<vmac->num_array_items;j++)
					{
						if(vmac->vmod_array[j].branch_no> pos)
							vmac->vmod_array[j].branch_no--;
					}		
				}
				else
				{
					if(pos!=i)
					{
						vmac->vmod_array[pos]=vmac->vmod_array[i];
					}
					pos++;
				}					
			}

			if(in_object_va)
			{
				if(pos==0)
				{
					delete vmac;
				}
				else
				{
					//excess entries should be properly deleted when the array is deleted
					vmac->num_array_items=pos;
				}
			}
		}

		//now remove this object from any adjacency data

		Object_Module_Data_Chunk* omdc=(Object_Module_Data_Chunk*)ob->lookup_single_child("MODULEDT");
		if(omdc)
		{
			Adjacent_Module_Entry_Points_Chunk* amepc=(Adjacent_Module_Entry_Points_Chunk*)omdc->lookup_single_child("ADJMDLEP");
		
			if(amepc)
			{
				for(LIF<Adjacent_Module> ad_lif(&amepc->adjacent_modules_list);!ad_lif.done();)
				{
					if(ad_lif().object_index==object_data.index_num)
						ad_lif.delete_current();
					else
						ad_lif.next();
										
				}
			}
		}
		
		
	}
	
	Shape_Chunk * shp = get_assoc_shape();
	
	deassoc_with_shape (shp);

	lock_chunk(*fc);
	
	deleted = TRUE;

	unlock_chunk(*fc,TRUE);
	
}


// Object_Chunk::update_my_chunkobject: takes another object's data, keeping its own number, and makes its ID again.
void Object_Chunk::update_my_chunkobject(ChunkObject & cob)
{
	//store the object's index , so that it doesn't get lost
	int object_index=object_data_store->index_num;
	*object_data_store = cob;
	//replace the object index
	object_data_store->index_num=object_index;
	//recalculate the object's id in case the name has changed
	CalculateID();	
}

// The ID is made from the level's name, the RIFFNAME in the first environment (REBENVDT) beside the object. Every object of a file
// asks the same two questions, so the answers are remembered by the file and the environment (first_child_named_remembered,
// chunk.hpp): walking the file's whole list for each object, N objects took N x N steps. With the walk that
// assoc_with_shape_first_time leaves out, a file of 32,767 objects took 18 seconds to load, and one of 65,535 took 46 (measured
// 2026-12-06 with the game's loader). (Changed 2026-12-06 for the AvP port.)
ObjectID Object_Chunk::CalculateID()
{
	ObjectID retval={0,0};
	Chunk * const environment = parent->first_child_named_remembered("REBENVDT");
	if(!environment) return retval;
	Chunk * const level_name = ((Environment_Data_Chunk*)environment)->first_child_named_remembered("RIFFNAME");
	if(!level_name) return retval;
	// rif name + object name, hashed; both come from the .rif and have no length limit
	std::string Name(((RIF_Name_Chunk*)level_name)->rif_name);

	Name += object_data.o_name;
	char buffer[16];
	md5_buffer(Name.c_str(),(unsigned int)Name.size(),&buffer[0]);
	buffer[7]=0;
	object_data_store->ID=*(ObjectID*)&buffer[0];
	return 	object_data_store->ID;
	
}

/////////////////////////////////////////

// Class Object_Header_Chunk functions
// This constructor writes through its parent, so it can only be made under the object it belongs to. Under anything else it's a chunk
// nothing reads. Every one of the 23068 of these in the game's own levels is inside an object.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("OBJHEAD1",Object_Header_Chunk,"RBOBJECT",Object_Chunk)

// from buffer
Object_Header_Chunk::Object_Header_Chunk(Chunk_With_Children * parent, const char * hdata, size_t hsize)
: Chunk (parent, "OBJHEAD1"), object_data (((Object_Chunk*)parent)->object_data_store),
flags(0), version_no (0), associated_shape (0)
{
	Object_Chunk* parent_object = (Object_Chunk*) parent;

	// the 60-byte fixed part below is read from a copy that is never longer than the chunk: a chunk shorter than 60
	// bytes (only a damaged or crafted one) reads as if padded with zeros; the name after it is read from the chunk
	char const * const chunk_data = hdata;
	alignas(int) char fixed_part[60] = { 0 };
	memcpy (fixed_part, hdata, hsize < sizeof(fixed_part) ? hsize : sizeof(fixed_part));
	hdata = fixed_part;

	flags = *((int *) hdata);

	if (flags & OBJECT_FLAG_BASE_OBJECT)
		parent_object->object_data_store->is_base_object = TRUE;
	else
	{
		parent_object->object_data_store->is_base_object = FALSE;
	}

	// the lock-user name is the 16 bytes after the flags: copy it up to its first zero byte (or all 16 bytes if it
	// has none), and fill the rest of lock_user with zeros, so it always ends with a zero byte
	size_t lock_user_length = 0;
	while (lock_user_length < 16 && hdata[4 + lock_user_length])
	{
		lock_user_length++;
	}
	memset (lock_user, 0, sizeof(lock_user));
	memcpy (lock_user, hdata + 4, lock_user_length);

	hdata+=20;

	parent_object->object_data_store->location = *(ChunkVectorInt*) hdata;
	CheckPlace(parent_object->object_data_store->location);
	hdata+=sizeof(ChunkVectorInt);

	parent_object->object_data_store->orientation = *((ChunkQuat *) hdata);
	CheckTurn(parent_object->object_data_store->orientation);
	hdata+=sizeof(ChunkQuat);

	parent_object->object_data_store->index_num = *(int *) hdata;
	hdata+=4;

	version_no = *((int *) hdata);
	hdata+=4;

	shape_id_no = *((int *) hdata);
	hdata+=4;

	// the name fills the rest of the chunk (after the 60 bytes above): copy what fits in o_name, and never read
	// past the chunk
	CopyObjectName (parent_object->object_data_store->o_name, chunk_data, hsize);
	parent_object->object_data_store->ID.id1=0;
	parent_object->object_data_store->ID.id2=0;
}


// Object_Header_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Object_Header_Chunk::size_chunk()
{
	size_t length = 72;

	length += (strlen(object_data->o_name)+1);

	length += (4-length%4)%4;

	chunk_size = length;

	return length;
}

// Object_Header_Chunk::output_chunk: writes it to a file.
BOOL Object_Header_Chunk::output_chunk (HANDLE & hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Object_Header_Chunk::fill_data_block: writes its bytes into a block.
void Object_Header_Chunk::fill_data_block ( char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = flags;
	strncpy ((data_start + 4), lock_user, 16);
	data_start+=20;

	*((ChunkVectorInt *) (data_start)) = object_data->location;
	data_start+=sizeof(ChunkVectorInt);
		
	*((ChunkQuat *) (data_start)) = object_data->orientation;
	data_start+=sizeof(ChunkQuat);

	*(int*) data_start=object_data->index_num;
	data_start+=4;

	*((int *) data_start) = version_no;
	data_start+=4;
	
	*((int *) data_start) = shape_id_no;
	data_start+=4;

	memcpy (data_start, object_data->o_name, strlen(object_data->o_name) + 1);
}

// Object_Header_Chunk::prepare_for_output: gets ready to be written.
void Object_Header_Chunk::prepare_for_output()
{
	version_no ++;
}

/////////////////////////////////////////

// Class Object_Interface_Data_Chunk functions
RIF_IMPLEMENT_DYNCREATE("OBINTDT",Object_Interface_Data_Chunk)

/*
Children for Object_Interface_Data_Chunk :

"OBJNOTES"		Object_Notes_Chunk
*/

// from buffer
Object_Interface_Data_Chunk::Object_Interface_Data_Chunk(Chunk_With_Children * parent, const char *data, size_t size)
: Chunk_With_Children (parent, "OBINTDT")
{
	const char * buffer_ptr = data;

	while ((data-buffer_ptr)< (signed) size) {

		if (!ChildChunkFits(data, buffer_ptr, (signed) size)) {
			RefuseChildChunk("OBINTDT", data);
			break;
		}

		DynCreate(data);
		data += *(int *)(data + 8);
	}
}


///////////////////////////////////////

// Class Object_Notes_Chunk functions
RIF_IMPLEMENT_DYNCREATE("OBJNOTES",Object_Notes_Chunk)

Object_Notes_Chunk::Object_Notes_Chunk (Chunk_With_Children * parent,
 const char * _data, size_t _data_size) 
: Chunk(parent, "OBJNOTES"), data_size(_data_size), data(NULL)
{
	data_store = new char [data_size];

	*((char **) &data) = data_store;

	for (int i = 0; i<(signed) data_size; i++)
		data_store[i] = _data[i];

}

// Object_Notes_Chunk::fill_data_block: writes its bytes into a block.
void Object_Notes_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	// The notes hold data_size bytes, and the chunk is rounded up to the next 4 (size_chunk). So the notes are copied, and the rounding
	// is written as zeros: copying the rounded size read up to 3 bytes past the notes, from whatever memory came after them, and wrote
	// them into the saved level (changed 2026-12-06 for the AvP port; tests/object_notes_test.cpp)
	size_t const room = (chunk_size > 12) ? (size_t)chunk_size - 12 : 0;
	size_t const notes = (data_size < room) ? data_size : room;

	memcpy(data_start, data, notes);
	memset(data_start + notes, 0, room - notes);
}

// Object_Notes_Chunk::~Object_Notes_Chunk: lets what it holds go.
Object_Notes_Chunk::~Object_Notes_Chunk ()
{
	delete[] data_store;
}

// Object_Notes_Chunk::output_chunk: writes it to a file.
BOOL Object_Notes_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}


///////////////////////////////////////
// Only made inside an object (RBOBJECT). A module's master and slave chunks inside it take the chunk holding it for an object: a slave hands
// it to its master's list, and the game's AI setup takes every entry there for one of the level's objects (chunk_waypoint.cpp, projload.cpp).
// Anywhere else it's a chunk nothing reads, kept as plain bytes, and the level still loads; the game only ever looks for it in an object. All
// 13,376 in the game's own levels (the 93 files of Steam's avp_rifs and avp_huds) are inside an object. (Changed 2026-12-06 for the AvP port.)
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("MODULEDT",Object_Module_Data_Chunk,"RBOBJECT",Object_Chunk)

/*
Children For Object_Module_Data_Chunk :

"VMDARRAY"		VModule_Array_Chunk
"ADJMDLEP"		Adjacent_Module_Entry_Points_Chunk
"MODFLAGS"		Module_Flag_Chunk
"WAYPOINT"		Module_Waypoint_Chunk
"MODACOUS"		Module_Acoustics_Chunk
"AIMODMAS"		AI_Module_Master_Chunk
"AIMODSLA"		AI_Module_Slave_Chunk

*/

Object_Module_Data_Chunk::Object_Module_Data_Chunk (Chunk_With_Children * parent,const char * mdata, size_t msize)
: Chunk_With_Children (parent, "MODULEDT")
{
	const char * buffer_ptr = mdata;

	while ((mdata-buffer_ptr)< (signed) msize) {

		if (!ChildChunkFits(mdata, buffer_ptr, (signed) msize)) {
			RefuseChildChunk("MODULEDT", mdata);
			break;
		}
		DynCreate(mdata);
		mdata += *(int *)(mdata + 8);

	}
	
}

// Each chunk inside runs its own step first. An AI slave chunk whose master isn't a master says so then (NoMaster; the log has already said
// why, AI_Module_Slave_Chunk::post_input_processing, chunk_waypoint.cpp), and only after that walk is over is it taken out, here: a chunk
// can't be taken out of the list while the walk still holds it. Nothing keeps it: it was never put in a master's list. The module is
// then what every module with no slave chunk is, an AI room of its own (the AI setup, projload.cpp), and a save writes it without the
// link. A slave chunk too small to read is kept as plain bytes (not a slave chunk at all, so dynamic_cast gives none) and has refused the
// level already, so it's left as it is. (Added 2026-12-12 for the AvP port: the level was refused.)
void Object_Module_Data_Chunk::post_input_processing()
{
	Chunk_With_Children::post_input_processing();

	List<Chunk *> slaves;
	lookup_child("AIMODSLA", slaves);

	for (LIF<Chunk *> slave(&slaves); !slave.done(); slave.next())
	{
		AI_Module_Slave_Chunk const * const link = dynamic_cast<AI_Module_Slave_Chunk const *>(slave());

		if (link && link->NoMaster)
		{
			delete slave();
		}
	}
}

///////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("VMDARRAY",VModule_Array_Chunk)

VModule_Array_Chunk::VModule_Array_Chunk(Object_Module_Data_Chunk * parent, VMod_Arr_Item * vma, int num_in_vma)
: Chunk (parent, "VMDARRAY")
{
	int i;
	
	num_array_items = num_in_vma;
	
	vmod_array = new VMod_Arr_Item [num_in_vma];
	
	for (i=0; i<num_in_vma; i++)
	{
		vmod_array[i] = vma[i];
	}
	
}


// VModule_Array_Chunk::fill_data_block: writes its bytes into a block.
void VModule_Array_Chunk::fill_data_block (char *data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = num_array_items;

	data_start += 4;
	
	for (int i=0; i<num_array_items; i++)
	{
		*((int *) data_start) = vmod_array[i].object_index;
		data_start += 4;
			
		*((int *) data_start) = vmod_array[i].branch_no;
		data_start += 4;
		
		*((int *) data_start) = vmod_array[i].flags;
		data_start += 4;

		*((int *) data_start) = vmod_array[i].spare;
		data_start += 4;
		
	}
	
}


// VModule_Array_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t VModule_Array_Chunk::size_chunk()
{
	chunk_size =16+16*num_array_items;
	return(chunk_size);
		
}

// VModule_Array_Chunk::VModule_Array_Chunk: reads a module's list of what it can see from its bytes in the file: the count has to fit inside the chunk (ReadListCount), and a jump along the list has to go forward, no further than its end.
VModule_Array_Chunk::VModule_Array_Chunk (Chunk_With_Children * parent, const char * vmdata, size_t vmsize)
: Chunk (parent, "VMDARRAY")
{
	char const * const start = vmdata;
	size_t const item_bytes = 4 * sizeof(int);

	num_array_items = ReadListCount (start, vmdata, vmsize, item_bytes);

	vmod_array = new VMod_Arr_Item [num_array_items];

	for (int i=0; i<num_array_items; i++)
	{

		vmod_array[i].object_index = *((int *) vmdata);
		vmdata += 4;

		vmod_array[i].branch_no = *((int *) vmdata);
		vmdata += 4;

		// A closed door makes the game jump along this list to the place named here, and it walks the list until the end. A jump back would never reach the
		// end, so the game would hang. So a jump goes forward, as far as the end of the list and no further.
		if (vmod_array[i].branch_no != 0 && (vmod_array[i].branch_no <= i || vmod_array[i].branch_no > num_array_items))
		{
			RefuseTheLevelFor(0, "a jump in a module's list (VMDARRAY)", vmdata - 4, "goes back, or past the end of the list");
		}

		vmod_array[i].flags = *((int *) vmdata);
		vmdata += 4;

		// An item's flags belong to the game while it runs: whether it has already turned the branch's number into a place in the list
		// (module.h). A file has no business setting them, and none of the 299,874 items in the game's own levels sets any, so any flag
		// at all refuses the level. Added 2026-11-14 for the AvP port.
		if (vmod_array[i].flags != 0)
		{
			RefuseTheLevelFor(0, "a module list item's flags (VMDARRAY)", vmdata - 4, "aren't 0: they're the game's own, set while it runs");
		}

		vmod_array[i].spare = *((int *) vmdata);
		vmdata += 4;
			
	}

}

// VModule_Array_Chunk::~VModule_Array_Chunk: lets what it holds go.
VModule_Array_Chunk::~VModule_Array_Chunk ()
{
	delete[] vmod_array;
}

///////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("ADJMDLEP",Adjacent_Module_Entry_Points_Chunk)

void Adjacent_Module_Entry_Points_Chunk::fill_data_block (char *data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = adjacent_modules_list.size();

	data_start += 4;
	
	for (LIF<Adjacent_Module> ami(&adjacent_modules_list); !ami.done(); ami.next())
	{
	
		*((int *) data_start) = ami().object_index;
		data_start += 4;
		
		*((int *) data_start) = ami().flags;
		data_start += 4;

		*((ChunkVectorInt *) data_start) = ami().entry_point;
		data_start += sizeof(ChunkVectorInt);

		
	}
	
}


// Adjacent_Module_Entry_Points_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Adjacent_Module_Entry_Points_Chunk::size_chunk()
{
	chunk_size = 16+adjacent_modules_list.size()*20;
	return(chunk_size);
}

// Adjacent_Module_Entry_Points_Chunk::Adjacent_Module_Entry_Points_Chunk: reads it from its bytes in the file.
Adjacent_Module_Entry_Points_Chunk::Adjacent_Module_Entry_Points_Chunk (Chunk_With_Children * parent, const char * data, size_t size)
: Chunk (parent, "ADJMDLEP")
{
	char const * const start = data;
	size_t const item_bytes = 2 * sizeof(int) + sizeof(ChunkVectorInt);
	int num_array_items = ReadListCount (start, data, size, item_bytes);

	for (int i=0; i<num_array_items; i++)
	{
		Adjacent_Module am;

		am.object_index = *((int *) data);
		data += 4;
		
		am.flags = *((int *) data);
		data += 4;

		am.entry_point = *((ChunkVectorInt *) data);
		CheckPlace(am.entry_point);
		data += sizeof(ChunkVectorInt);

		
		adjacent_modules_list.add_entry(am);	
			
	}

}

///////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("MODFLAGS",Module_Flag_Chunk,8)

Module_Flag_Chunk::Module_Flag_Chunk(Object_Module_Data_Chunk* parent)
:Chunk(parent,"MODFLAGS")
{
	Flags=spare=0;
}

// The flags a module may have in a level file: the ones a level maker can set in the editor (fields-spec.md, MODFLAGS): air duct
// 0x80000000, stairs 0x40000000, sky 0x20000000, fog 0x10000000, a message number 0x0FE00000, not passable 0x00100000, not a doorway
// 0x00080000, a doorway 0x00040000, sneaky 0x00020000, victory zone 0x00010000, and exclude from the map 0x00000200. The low bits are
// the game's own state while it runs, such as "already turned its lists' numbers into places" (m_flag_gotptrs, module.h), and a file
// has no business setting them. All 478 in the game's own levels keep to this. Added 2026-11-14 for the AvP port.
static unsigned int const FlagsALevelMayGiveAModule = 0xFFFF0200u;

// Module_Flag_Chunk::Module_Flag_Chunk: reads it from its bytes in the file.
Module_Flag_Chunk::Module_Flag_Chunk(Chunk_With_Children* parent,const char* data,size_t)
:Chunk(parent,"MODFLAGS")
{
	Flags=*(int*)data;
	data+=4;
	spare=*(int*)data;

	if ((unsigned int)Flags & ~FlagsALevelMayGiveAModule)
	{
		RefuseTheLevelFor(0, "a module's flags (MODFLAGS)", data - 4, "hold a flag a level may not give a module");
	}
}

// Module_Flag_Chunk::fill_data_block: writes its bytes into a block.
void Module_Flag_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*(int*)data_start=Flags;
	data_start+=4;
	*(int*)data_start=spare;
	
}
///////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("MODZONE",Module_Zone_Chunk,8)

Module_Zone_Chunk::Module_Zone_Chunk(Object_Module_Data_Chunk* parent)
:Chunk(parent,"MODZONE")
{
	Zone=spare=0;
}

// Module_Zone_Chunk::Module_Zone_Chunk: reads it from its bytes in the file.
Module_Zone_Chunk::Module_Zone_Chunk(Chunk_With_Children* parent,const char* data,size_t)
:Chunk(parent,"MODZONE")
{
	Zone=*(int*)data;
	data+=4;
	spare=*(int*)data;
}

// Module_Zone_Chunk::fill_data_block: writes its bytes into a block.
void Module_Zone_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*(int*)data_start=Zone;
	data_start+=4;
	*(int*)data_start=spare;
	
}

///////////////////////////////////////

// The reader of MODACOUS chunks, Module_Acoustics_Chunk, inside any chunk: holding at least 12 bytes. A chunk that breaks a rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("MODACOUS",Module_Acoustics_Chunk,12)

Module_Acoustics_Chunk::Module_Acoustics_Chunk(Object_Module_Data_Chunk* parent)
:Chunk(parent,"MODACOUS")
{
	env_index=-1; //negative means default environment acoustics
	reverb=-1.0;
	spare=0;
}

// Module_Acoustics_Chunk::Module_Acoustics_Chunk: reads it from its bytes in the file.
Module_Acoustics_Chunk::Module_Acoustics_Chunk(Chunk_With_Children* parent,const char* data,size_t)
:Chunk(parent,"MODACOUS")
{
	env_index=*(int*)data;
	data+=4;
	reverb=*(float*)data;
	data+=4;
	spare=*(int*)data;

	// A module's amount of echo has to be a real number: the game compares it to choose what it means, so each answer has to be one
	// the comparison can give. Told from its bits (real_numbers.h). (Added 2026-11-14 for the AvP port.)
	if (!IsRealNumber(reverb))
	{
		RefuseTheLevelFor(0, "a module's amount of echo (MODACOUS)", data - 4, "isn't a real number");
	}
}

// Module_Acoustics_Chunk::fill_data_block: writes its bytes into a block.
void Module_Acoustics_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*(int*)data_start=env_index;
	data_start+=4;
	*(float*)data_start=reverb;
	data_start+=4;
	*(int*)data_start=spare;
	
}


///////////////////////////////////////


// The reader of OBJTRAK2 chunks, Object_Track_Chunk2, inside any chunk.
RIF_IMPLEMENT_DYNCREATE("OBJTRAK2",Object_Track_Chunk2)

Object_Track_Chunk2::Object_Track_Chunk2(Object_Chunk * parent)
: Chunk (parent, "OBJTRAK2")
{
	num_sections=0;
	sections=0;
	flags=timer_start=0;
}

// Object_Track_Chunk2::~Object_Track_Chunk2: lets what it holds go.
Object_Track_Chunk2::~Object_Track_Chunk2()
{
	delete[] sections;
}

// Object_Track_Chunk2::fill_data_block: writes its bytes into a block.
void Object_Track_Chunk2::fill_data_block (char *data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*(int*)data_start=num_sections;
	data_start+=4;

	for(int i=0;i<num_sections;i++)
	{
		*(ChunkTrackSection*)data_start=sections[i];
		data_start+=sizeof(ChunkTrackSection);
	}

	*(int*)data_start=flags;
	data_start+=4;
	
	*(int*)data_start=timer_start;

	
	
}

// Object_Track_Chunk2::size_chunk: how many bytes it takes written, its heading included.
size_t Object_Track_Chunk2::size_chunk ()
{
	chunk_size = 12 + 12 +num_sections*sizeof(ChunkTrackSection) ;
	return(chunk_size);
}

// Object_Track_Chunk2::Object_Track_Chunk2: reads it from its bytes in the file.
Object_Track_Chunk2::Object_Track_Chunk2 (Chunk_With_Children * parent,const char * data, size_t size)
: Chunk (parent, "OBJTRAK2")
{
	int i;
	char const * const start = data;

	num_sections=ReadListCount(start,data,size,sizeof(ChunkTrackSection));

	if(num_sections)
		sections=new ChunkTrackSection[num_sections];
	else
		sections=0;

	for(i=0;i<num_sections;i++)
	{
		sections[i]=*(ChunkTrackSection*)data;
		data+=sizeof(ChunkTrackSection);
	}

	flags=ReadFromChunk<int>(start,size,data);
	timer_start=ReadFromChunk<int>(start,size,data);

	// The game works through a track's timer a section at a time, until what's left fits inside a section. So a section has to take some time, or the timer
	// would never be used up, and the game would hang. 65 is about a thousandth of a second, and the shortest in the game's own levels is 3,276. A start
	// time that's negative or huge could keep that going as well, and the game's own go up to 524,288.
	int const shortest_section=65;
	int const latest_start=1<<24;

	for(i=0;i<num_sections;i++)
	{
		if(sections[i].time_for_section<shortest_section)
		{
			RefuseTheLevelFor(0, "a track's section (OBJTRAK2)", 0, "takes under 65 (65536ths of a second), the shortest a section may take");
		}

		// A section's pivots and the object's offset from them are places too, so they have to be inside the level (CheckPlace, in
		// chunk.hpp). (Added 2026-11-14 for the AvP port.)
		CheckPlace(sections[i].pivot_start);
		CheckPlace(sections[i].pivot_end);
		CheckPlace(sections[i].object_offset);
		CheckTurn(sections[i].quat_start);
		CheckTurn(sections[i].quat_end);
	}

	if(timer_start<0 || timer_start>latest_start)
	{
		RefuseTheLevelFor(0, "a track's start time (OBJTRAK2)", 0, "is outside 0 to 2^24");
	}

	if(!(flags & TrackFlag_QuatProblemSorted))
	{
		for(i=0;i<num_sections;i++)
		{
			ChunkQuat temp=sections[i].quat_start;
			sections[i].quat_start.x=-temp.w;
			sections[i].quat_start.y=temp.x;
			sections[i].quat_start.z=temp.y;
			sections[i].quat_start.w=-temp.z;

			temp=sections[i].quat_end;
			sections[i].quat_end.x=-temp.w;
			sections[i].quat_end.y=temp.x;
			sections[i].quat_end.z=temp.y;
			sections[i].quat_end.w=-temp.z;
		}
		flags|=TrackFlag_QuatProblemSorted;
	}
	
}

///////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("TRAKSOUN",Object_Track_Sound_Chunk,24)

Object_Track_Sound_Chunk::Object_Track_Sound_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"TRAKSOUN")
{
	wav_name=0;
	inner_range=5000;
	outer_range=40000;
	max_volume=127;
	pitch=0;
	flags=0;
	index=0;
}

// Object_Track_Sound_Chunk::Object_Track_Sound_Chunk: reads it from its bytes in the file.
Object_Track_Sound_Chunk::Object_Track_Sound_Chunk(Chunk_With_Children* const parent,const char* data,size_t const chunk_bytes)
:Chunk(parent,"TRAKSOUN")
{
	char const * const chunk_start = data;
	// The file keeps each as 4 bytes, so each is read as 4 bytes (uint32_t). An unsigned long is 4 bytes in Windows, 32-bit or 64-bit,
	// but 8 on some other 64-bit systems, where reading one here would take in the next number's bytes too.
	inner_range=*(uint32_t const *)data;
	FixSoundRange(inner_range, data, "a track's sound's inner range (TRAKSOUN)");
	data+=4;
	outer_range=*(uint32_t const *)data;
	FixSoundRange(outer_range, data, "a track's sound's outer range (TRAKSOUN)");
	data+=4;

	max_volume=*(int*)data;
	data+=4;
	pitch=*(int*)data;
	data+=4;
	flags=*(int*)data;
	data+=4;
	index=*(int*)data;
	data+=4;

	// A track has three sounds, for the middle, the start and the end of its movement, and this says which one this is.
	if(index<0 || index>2)
	{
		RefuseTheLevelFor(0, "a track's sound (TRAKSOUN)", data - 4, "says which of the track's 3 sounds it is with a number outside 0 to 2");
	}

	wav_name=CopyNameFromChunk(chunk_start,chunk_bytes,data);

}

// Object_Track_Sound_Chunk::~Object_Track_Sound_Chunk: lets what it holds go.
Object_Track_Sound_Chunk::~Object_Track_Sound_Chunk()
{
	delete[] wav_name;
}											 

// Object_Track_Sound_Chunk::fill_data_block: writes its bytes into a block.
void Object_Track_Sound_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;
	
	// written as the 4 bytes the file keeps for each (see the reader above)
	*(uint32_t*)data_start=(uint32_t)inner_range;
	data_start+=4;
	*(uint32_t*)data_start=(uint32_t)outer_range;
	data_start+=4;

	*(int*)data_start=max_volume;
	data_start+=4;
	*(int*)data_start=pitch;
	data_start+=4;
	*(int*)data_start=flags;
	data_start+=4;
	*(int*)data_start=index;
	data_start+=4;

	memcpy(data_start,wav_name,strlen(wav_name)+1);

}

// Object_Track_Sound_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Object_Track_Sound_Chunk::size_chunk()
{
	chunk_size=12+24;
	chunk_size+=(strlen(wav_name)+4)&~3;
	return chunk_size;
}
///////////////////////////////////////

// The reader of ALTLOCAT chunks, Object_Alternate_Locations_Chunk, inside any chunk: holding at least 8 bytes. A chunk that breaks a rule refuses the level and is kept as plain bytes.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("ALTLOCAT",Object_Alternate_Locations_Chunk,8)

Object_Alternate_Locations_Chunk::Object_Alternate_Locations_Chunk(Chunk_With_Children* parent,const char* data,size_t size)
:Chunk(parent,"ALTLOCAT")
{
	char const * const start = data;

	group=*(int*) data;
	data+=4;
	spare2=*(int*) data;
	data+=4;

	num_locations=ReadListCount(start,data,size,sizeof(AltObjectLocation));

	if(num_locations)
		locations=new AltObjectLocation[num_locations];
	else
		locations=0;

	for(int i=0;i<num_locations;i++)
	{
		locations[i] = *(AltObjectLocation*) data;
		CheckPlace(locations[i].position);
		CheckTurn(locations[i].orientation);
		data+=sizeof(AltObjectLocation);
	}
}

// Object_Alternate_Locations_Chunk::~Object_Alternate_Locations_Chunk: lets what it holds go.
Object_Alternate_Locations_Chunk::~Object_Alternate_Locations_Chunk()
{
	delete[] locations;
}

// Object_Alternate_Locations_Chunk::fill_data_block: writes its bytes into a block.
void Object_Alternate_Locations_Chunk::fill_data_block(char* data)
{
	strncpy (data, identifier, 8);
	data += 8;
	*((int *) data) = chunk_size;
	data += 4;

	*(int*)data=group;
	data+=4;
	
	*(int*)data=spare2;
	data+=4;
	
	
	*(int*) data = num_locations;
	data+=4;	
	
	for(int i=0;i<num_locations;i++)
	{
		*(AltObjectLocation*)data=locations[i];
		data+=sizeof(AltObjectLocation);
	}

}

// Object_Alternate_Locations_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Object_Alternate_Locations_Chunk::size_chunk()
{
	chunk_size=24+num_locations*sizeof(AltObjectLocation);
	return chunk_size;
}


/////////////////////////////////////////
//class Object_Project_Data_Chunk

RIF_IMPLEMENT_DYNCREATE("OBJPRJDT",Object_Project_Data_Chunk)

CHUNK_WITH_CHILDREN_LOADER("OBJPRJDT",Object_Project_Data_Chunk)

/*
Children for Object_Project_Data_Chunk :

"MAPBLOCK"	Map_Block_Chunk
"STRATEGY"	Strategy_Chunk
"AVPSTRAT"	AVP_Strategy_Chunk
*/
