// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing
// Modified 2026-12-06 for the AvP port:
//   whether a sequence can be played checks its frames' places itself, with the same check as the level is read: FramesByPlace
//   the game's model building gets a sequence's frames in their places with that check too: get_frames_by_place
// Modified 2026-11-03 by Melanikus for the AvP port:
//   removed code only the level editor used: the game itself never runs it
//   counted lists are measured against their chunks before they're made
//   a sequence checks that each of its frames has a place of its own
//   a name is only read as far as the end of its chunk
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   a sequence the game couldn't play refuses the level: see StartTimeFits
//   how far a frame moves an object has to stay inside the level, as CheckPlace in chunk.hpp says (2026-11-14)
//   how a frame turns an object has to fit, as CheckTurn in chunk.hpp says (2026-11-14)

#include "hierarchy_chunk.hpp"
#include "animation_objects.hpp"
#include "list_tem.hpp"
#include <math.h>
#include <vector>

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(animation_objects)

RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("OBASEQFR",Object_Animation_Sequence_Frame_Chunk,40)

void Object_Animation_Sequence_Frame_Chunk::fill_data_block (char *data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((float *) data_start) = orientation.x;
	data_start += 4;
	*((float *) data_start) = orientation.y;
	data_start += 4;
	*((float *) data_start) = orientation.z;
	data_start += 4;
	*((float *) data_start) = orientation.w;
	data_start += 4;
	
	*((int *) data_start) = transform.x;
	data_start += 4;
	*((int *) data_start) = transform.y;
	data_start += 4;
	*((int *) data_start) = transform.z;
	data_start += 4;

	*((int *) data_start) = at_frame_no;
	data_start += 4;
	
	*((int *) data_start) = frame_ref_no;
	data_start += 4;
	
	*((int *) data_start) = flags;
	data_start += 4;
	
	*(int*) data_start=num_extra_data;
	data_start+=4;
	
	for (int i=0; i<num_extra_data; i++)
	{
		*((int *) data_start) = extra_data[i];
		data_start += 4;
	}
}

Object_Animation_Sequence_Frame_Chunk::Object_Animation_Sequence_Frame_Chunk (Chunk_With_Children * parent,const char *data_start, size_t size)
: Chunk (parent, "OBASEQFR")
{
	char const * const start = data_start;
	orientation.x = *((float *) data_start);
	data_start += 4;
	orientation.y = *((float *) data_start);
	data_start += 4;
	orientation.z = *((float *) data_start);
	data_start += 4;
	orientation.w = *((float *) data_start);
	data_start += 4;

	transform.x = *((int *) data_start);
	data_start += 4;
	transform.y = *((int *) data_start);
	data_start += 4;
	transform.z = *((int *) data_start);
	data_start += 4;
	CheckPlace(transform);
	CheckTurn(orientation);

	at_frame_no = *((int *) data_start);
	data_start += 4;
	
	frame_ref_no = *((int *) data_start);
	data_start += 4;
	
	flags = *((int *) data_start);
	data_start += 4;
	
	num_extra_data=ReadListCount(start,data_start,size,sizeof(int));
	
	if(num_extra_data)
		extra_data=new int[num_extra_data];
	else
		extra_data=0;

	for (int i=0; i<num_extra_data; i++)
	{
		extra_data[i] =	*((int *) data_start);
		data_start += 4;
	}
}

void Object_Animation_Sequence_Frame_Chunk::set_sound_index(int ind)
{
	if(ind>=0 && ind<=127)
	{
		flags &=~HierarchyFrame_SoundIndexMask;
		flags |= (ind<<24);
	}
}

RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("OBASEQHD",Object_Animation_Sequence_Header_Chunk,12)

void Object_Animation_Sequence_Header_Chunk::fill_data_block (char *data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*((int *) data_start) = num_frames;
	data_start += 4;

	*((int *) data_start) = sequence_number;
	data_start += 4;

	*((int *) data_start) = sub_sequence_number;
	data_start += 4;

	*(int*)data_start=num_extra_data;
	data_start+=4;

	for (int i=0; i<num_extra_data; i++)
	{
		*((int *) data_start) = extra_data[i];
		data_start += 4;
	}
	
	if (sequence_name)
	{
		sprintf (data_start, "%s", sequence_name);
	}
	else
	{
		*data_start = 0;
	}
	
}

Object_Animation_Sequence_Header_Chunk::~Object_Animation_Sequence_Header_Chunk()
{
	if (sequence_name)
		delete[] sequence_name;
	if(extra_data)
		delete[] extra_data;
}

Object_Animation_Sequence_Header_Chunk::Object_Animation_Sequence_Header_Chunk (Chunk_With_Children * parent,const char * data_start, size_t size)
: Chunk (parent, "OBASEQHD"), sequence_name (0)
{
	char const * const start = data_start;
	num_frames = *((int *) data_start);
	data_start += 4;

	sequence_number = *((int *) data_start);
	data_start += 4;

	sub_sequence_number = *((int *) data_start);
	data_start += 4;

	num_extra_data=ReadListCount(start,data_start,size,sizeof(int));

	if(num_extra_data)
		extra_data=new int[num_extra_data];
	else
		extra_data=0;

	for (int i=0; i<num_extra_data; i++)
	{
		extra_data[i] =	*((int *) data_start);
		data_start += 4;
	}

	sequence_name = CopyOptionalNameFromChunk(start, size, data_start);
}

Object_Animation_Sequence_Header_Chunk * Object_Animation_Sequence_Chunk::get_header()
{
	return(Object_Animation_Sequence_Header_Chunk *) lookup_single_child("OBASEQHD");
}

// Each frame says which place it takes in its sequence, and the game puts it straight in that place, in a list just big enough to hold them all. So every
// number has to be a place in the list, or it would write past the end, and no two can be the same, or a place would be left empty for the game to read.
// This puts the frames in *placed by their places, and says false when a place is outside the list or taken twice. The check as the level is read and
// can_be_played both use it, so neither relies on the other having run. (Changed 2026-12-06 for the AvP port: can_be_played wrote each frame's start
// into its place unchecked, safe only because the level's check had run first.)
static bool FramesByPlace(List <Object_Animation_Sequence_Frame_Chunk *> & frames, std::vector <Object_Animation_Sequence_Frame_Chunk *> * placed)
{
	int const num_places = frames.size();

	placed->assign((size_t)num_places, 0);

	for (LIF<Object_Animation_Sequence_Frame_Chunk *> frame(&frames); !frame.done(); frame.next())
	{
		int const place = frame()->frame_ref_no;

		if (place < 0 || place >= num_places || (*placed)[place])
		{
			return false;
		}

		(*placed)[place] = frame();
	}

	return true;
}

void Object_Animation_Sequence_Chunk::post_input_processing()
{
	List <Object_Animation_Sequence_Frame_Chunk *> frames;
	get_frames(&frames);

	std::vector <Object_Animation_Sequence_Frame_Chunk *> placed;

	if (!FramesByPlace(frames, &placed))
	{
		RefuseTheLevelFor(0, "an object's animation sequence (OBANSEQC)", 0, "has a frame whose place is outside the sequence, or a place two frames take");
	}

	Chunk_With_Children::post_input_processing();
}

// Each frame of a sequence says when it starts, from 0 to 65535. The game turns that into how long the frame lasts: the time until the next one starts, or until 65536 for the last. The
// code that plays a sequence divides by that length, and goes round a loop taking lengths away from the time until it finds the right frame, so a length of 0 can stop the game or
// hang it for good, and a negative one comes out as a very long one. So each start has to come after the one before it. This takes the starts in order. earliest is the first time this
// one can start, and it moves on past it. All 304,817 frames in the game's own files keep to this, and start from 0.
static bool StartTimeFits(signed long start, signed long & earliest)
{
	signed long const latest_start = 65535;

	if (start < earliest || start > latest_start)
	{
		return false;
	}

	earliest = start + 1;
	return true;
}

// Three things the code that builds a sequence uses with no check: its header, at least one frame, and each frame's start. An outermost hierarchy chunk's sequences have no frames, because
// they're only names, so this is only asked about the sections the game really builds, and not where the chunks are read.
bool Object_Animation_Sequence_Chunk::can_be_played()
{
	if (!get_header())
	{
		return false;
	}

	List <Object_Animation_Sequence_Frame_Chunk *> frames;
	get_frames(&frames);

	int const num_frames = frames.size();

	if (num_frames == 0)
	{
		return false;
	}

	// The file can hold them in any order, and each says which place it takes. A place outside the list, or one taken twice, refuses the level as it's
	// read, and this refuses it again rather than rely on that (FramesByPlace)
	std::vector <Object_Animation_Sequence_Frame_Chunk *> placed;

	if (!FramesByPlace(frames, &placed))
	{
		return false;
	}

	bool good = true;
	signed long earliest = 0;

	for (int i = 0; i < num_frames && good; i++)
	{
		good = StartTimeFits(placed[i]->at_frame_no, earliest);
	}

	return good;
}

void Object_Animation_Sequence_Chunk::get_frames(List <Object_Animation_Sequence_Frame_Chunk*> *pList)
{
	List <Chunk *> cl;
	lookup_child ("OBASEQFR",cl);
		
	for (LIF<Chunk *> cli(&cl); !cli.done(); cli.next())
	{
		pList->add_entry((Object_Animation_Sequence_Frame_Chunk *)cli());
	}
	
}

// The frames in their places, with the same check as the level is read (FramesByPlace, above). The game builds a model's sequences from
// this (build_hierarchy, projload.cpp), and it used to put each frame straight into the place the frame names.
bool Object_Animation_Sequence_Chunk::get_frames_by_place(std::vector <Object_Animation_Sequence_Frame_Chunk *> * placed)
{
	List <Object_Animation_Sequence_Frame_Chunk *> frames;
	get_frames(&frames);
	return FramesByPlace(frames, placed);
}

////////////////////////////////

RIF_IMPLEMENT_DYNCREATE("OBANSEQS",Object_Animation_Sequences_Chunk)

void Object_Animation_Sequences_Chunk::list_sequences(List <Object_Animation_Sequence_Chunk *> * pList)
{
	List <Chunk *> cl; 
	lookup_child ("OBANSEQC",cl);
	
	for (LIF<Chunk *> cli(&cl); !cli.done(); cli.next())
	{
		pList->add_entry((Object_Animation_Sequence_Chunk *)cli());
	}
}


Object_Animation_Sequence_Chunk * Object_Animation_Sequences_Chunk::get_sequence (int num, int subnum)
{
	List <Object_Animation_Sequence_Chunk *> seq_list;
	list_sequences(&seq_list);

	LIF<Object_Animation_Sequence_Chunk *> sli(&seq_list);
	for (; !sli.done(); sli.next())
	{
		Object_Animation_Sequence_Header_Chunk * oashc = sli()->get_header();
		if (oashc)
		{
			if (oashc->sequence_number == num && oashc->sub_sequence_number == subnum)
			{
				break;
			}
		}
	}
	
	if (!sli.done())
	{
		return(sli());
	}

	return(0);
}

int Object_Animation_Sequence_Chunk::get_sequence_time()
{
	Object_Animation_Sequence_Time_Chunk* time_chunk=(Object_Animation_Sequence_Time_Chunk*)lookup_single_child("OBASEQTM");
	if(time_chunk)
	{
		return time_chunk->sequence_time;
	}
	return 0;
}

int Object_Animation_Sequence_Chunk::get_sequence_speed()
{
	Object_Animation_Sequence_Speed_Chunk* speed_chunk=(Object_Animation_Sequence_Speed_Chunk*)lookup_single_child("OBASEQSP");
	if(speed_chunk)
	{
		return speed_chunk->sequence_speed;
	}
	return 0;
}

BOOL Object_Animation_Sequence_Chunk::get_sequence_vector(ChunkVectorFloat* direction)
{
	if(!direction) return FALSE;

	//default direction is forwards
	direction->x=0;
	direction->y=0;
	direction->z=1;

	
	Object_Animation_Sequence_Speed_Chunk* speed_chunk=(Object_Animation_Sequence_Speed_Chunk*)lookup_single_child("OBASEQSP");
	if(speed_chunk)
	{
		double radian_angle=(speed_chunk->angle/360.0)*2*3.1415278;
		direction->x =(float) sin(radian_angle);
		direction->z =(float) cos(radian_angle);

		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

int Object_Animation_Sequence_Chunk::get_sequence_flags()
{
	Object_Animation_Sequence_Flags_Chunk* flag_chunk=(Object_Animation_Sequence_Flags_Chunk*)lookup_single_child("OBASEQFL");
	if(flag_chunk)
	{
		return flag_chunk->flags;
	}
	return 0;
}

Hierarchy_Bounding_Box_Chunk* Object_Animation_Sequence_Chunk::get_bounding_box()
{
   return (Hierarchy_Bounding_Box_Chunk*)lookup_single_child("HIERBBOX");
}

////////////////////////////////////////////////////////////////////////////////
				/*--------------------------------------**
				** Object_Animation_Sequence_Time_Chunk **
				**--------------------------------------*/

RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("OBASEQTM",Object_Animation_Sequence_Time_Chunk,4)

Object_Animation_Sequence_Time_Chunk::Object_Animation_Sequence_Time_Chunk (Chunk_With_Children * parent,const char * data_start, size_t)
: Chunk (parent, "OBASEQTM")
{
	sequence_time=*(unsigned int*) data_start;	
}

void Object_Animation_Sequence_Time_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	*(unsigned int*) data_start = sequence_time;
}

////////////////////////////////////////////////////////////////////////////////
				/*---------------------------------------**
				** Object_Animation_Sequence_Speed_Chunk **
				**---------------------------------------*/

RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("OBASEQSP",Object_Animation_Sequence_Speed_Chunk,12)

Object_Animation_Sequence_Speed_Chunk::Object_Animation_Sequence_Speed_Chunk (Chunk_With_Children * parent,const char * data, size_t)
: Chunk (parent, "OBASEQSP")
{
	CHUNK_EXTRACT(sequence_speed,int)
	CHUNK_EXTRACT(angle,int)
	CHUNK_EXTRACT(spare,int)
}

void Object_Animation_Sequence_Speed_Chunk::fill_data_block(char* data)
{
	CHUNK_FILL_START
	CHUNK_FILL(sequence_speed,int)
	CHUNK_FILL(angle,int)
	CHUNK_FILL(spare,int)
}

////////////////////////////////////////////////////////////////////////////////
				/*---------------------------------------**
				** Object_Animation_Sequence_Flags_Chunk **
				**---------------------------------------*/


RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("OBASEQFL",Object_Animation_Sequence_Flags_Chunk,4)

Object_Animation_Sequence_Flags_Chunk::Object_Animation_Sequence_Flags_Chunk (Chunk_With_Children * parent,const char * data, size_t)
: Chunk (parent, "OBASEQFL")
{
	CHUNK_EXTRACT(flags,int)
}

void Object_Animation_Sequence_Flags_Chunk::fill_data_block(char* data)
{
	CHUNK_FILL_START
	CHUNK_FILL(flags,int)
}

////////////////////////////////////////////////////////////////////////////////

RIF_IMPLEMENT_DYNCREATE("OBANALLS",Object_Animation_All_Sequence_Chunk)

Object_Animation_All_Sequence_Chunk::Object_Animation_All_Sequence_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"OBANALLS")
{
	num_sequences=0;
	sequences=0;
}

Object_Animation_All_Sequence_Chunk::Object_Animation_All_Sequence_Chunk(Chunk_With_Children * const parent,const char * data, const size_t size)
:Chunk(parent,"OBANALLS")
{
	char const * const start = data;
	size_t const sequence_bytes=4*sizeof(int);

	num_sequences=ReadListCount(start,data,size,sequence_bytes);

	if(num_sequences) sequences=new Object_Animation_Sequence[num_sequences];
	else sequences=0;

	for(int i=0;i<num_sequences;i++)
	{
		// the lists of frames can use up the room that the count of sequences was measured against
		if((size_t)(data - start) + sequence_bytes > size)
		{
			RefuseTheLevelFor(0, "an object's animation sequence (OBANALLS)", data, "runs past the end of its chunk");
			break;
		}

		Object_Animation_Sequence* seq=&sequences[i];
		int const frames_in_file=*(int*)data;
		data+=4;
		seq->sequence_number=*(int*)data;
		data+=4;
		seq->sub_sequence_number=*(int*)data;
		data+=4;
		seq->sequence_time=*(int*)data;
		data+=4;

		if(!CountFitsChunk(frames_in_file,sizeof(Object_Animation_Frame),size-(data-start)))
		{
			RefuseTheLevelFor(0, "an object's animation sequence's frames (OBANALLS)", data, "are below 0, or more than what's left of its chunk holds");
			break;
		}

		seq->num_frames=frames_in_file;

		if(seq->num_frames) seq->frames=new Object_Animation_Frame[seq->num_frames];
		else seq->frames=0;

		for(unsigned j=0;j<seq->num_frames;j++)
		{
			seq->frames[j]=*(Object_Animation_Frame*)data;
			CheckPlace(seq->frames[j].transform);
			CheckTurn(seq->frames[j].orientation);
			data+=sizeof(Object_Animation_Frame);
		}
	}
}

// The same for the compact list: at least one sequence, because the game looks one up in every section it animates, and in each, at least one frame, with their starts in order
bool Object_Animation_All_Sequence_Chunk::sequences_can_be_played()
{
	if (num_sequences == 0)
	{
		return false;
	}

	for (int i = 0; i < num_sequences; i++)
	{
		Object_Animation_Sequence const & sequence = sequences[i];

		if (sequence.num_frames == 0)
		{
			return false;
		}

		signed long earliest = 0;

		for (unsigned long frame = 0; frame < sequence.num_frames; frame++)
		{
			if (!StartTimeFits(sequence.frames[frame].at_frame_no, earliest))
			{
				return false;
			}
		}
	}

	return true;
}

void Object_Animation_All_Sequence_Chunk::fill_data_block(char* data)
{
	strncpy (data, identifier, 8);
	data += 8;
	*((int *) data) = chunk_size;
	data += 4;

	*(int*)data=num_sequences;
	data+=4;

	for(int i=0;i<num_sequences;i++)
	{
		Object_Animation_Sequence* seq=&sequences[i];
		*(int*)data=seq->num_frames;
		data+=4;
		*(int*)data=seq->sequence_number;
		data+=4;
		*(int*)data=seq->sub_sequence_number;
		data+=4;
		*(int*)data=seq->sequence_time;
		data+=4;

		for(unsigned j=0;j<seq->num_frames;j++)
		{
			*(Object_Animation_Frame*)data=seq->frames[j];
			data+=sizeof(Object_Animation_Frame);
		}
		
	}
}

size_t Object_Animation_All_Sequence_Chunk::size_chunk()
{
	chunk_size=12+4;
	chunk_size+=num_sequences*16;
	for(int i=0;i<num_sequences;i++)
	{
		chunk_size+=sequences[i].num_frames*sizeof(Object_Animation_Frame);
	}
	return chunk_size;
}


////////////////////////////////////////////////////////////////////////////////

//loader for Object_Animation_Sequences_Chunk
CHUNK_WITH_CHILDREN_LOADER("OBANSEQS",Object_Animation_Sequences_Chunk)



//Object_Animation_Sequence_Chunk 

RIF_IMPLEMENT_DYNCREATE("OBANSEQC",Object_Animation_Sequence_Chunk)
//loader for Object_Animation_Sequence_Chunk
CHUNK_WITH_CHILDREN_LOADER("OBANSEQC",Object_Animation_Sequence_Chunk)
