// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing
// Modified 2026-12-06 for the AvP port:
//   a sprite action with no yaws has no pitches or frames, and with no pitches no frames
//   Sprite_Header_Chunk's constructor that read a sprite file by its name is gone: nothing called it, and it trusted the file's sizes
// Modified 2026-12-01 for the AvP port (AvP issue #255):
//   Sprite_Header_Chunk::write_file is gone: nothing called it
// Modified 2026-11-03 for the AvP port:
//   the PC, Saturn and PlayStation sprite parts of a level file are read by one shared loader, not three
//   identical loops
//   a child chunk whose size cannot be real is refused
//   counted lists are measured against their chunks before they're made
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk

#include "chunk_sprites.hpp"
#include "mishchnk.hpp"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(chunk_sprites)

extern Chunk* Parent_File;

// The reader of SPRACTIO chunks, Sprite_Action_Chunk, inside any chunk. The constructor reads six numbers (the action, the numbers of yaws, pitches and frames, the flags and the time of each frame), then the frames. A chunk smaller than its six numbers refuses the level, and so do counts whose frames are more than the chunk holds, or a list inside an empty list that is not empty; the lists are then empty.
RIF_IMPLEMENT_DYNCREATE("SPRACTIO",Sprite_Action_Chunk)

Sprite_Action_Chunk::Sprite_Action_Chunk(Chunk_With_Children* parent,const char* data,size_t size)
: Chunk(parent, "SPRACTIO")
{
	size_t const numbers_bytes=6*sizeof(int);

	Action=NumYaw=NumPitch=NumFrames=Flags=FrameTime=0;
	FrameList=0;

	if(size<numbers_bytes)
	{
		RefuseTheLevelFor(0, "a sprite's action (SPRACTIO)", data, "is smaller than its six numbers");
		return;
	}

	Action=*((int*)data);
	data+=4;
	NumYaw=*((int*)data);
	data+=4;
	NumPitch=*((int*)data);
	data+=4;
	NumFrames=*((int*)data);
	data+=4;
	Flags=*((int*)data);
	data+=4;
	FrameTime=*((int*)data);
	data+=4;

	// Frames are held in three lists, one inside the next: a list for each yaw, holding a list for each pitch, holding the frames. All the frames are
	// in the chunk, so the three counts are measured together, adding one more at each step. Passing a step keeps the sum in the next one from wrapping round.
	size_t const frames_room=size-numbers_bytes;

	// A list inside an empty list holds nothing: with no yaws there are no pitches or frames, and with no pitches no frames. Each count
	// is measured with the size of what it holds, which is 0 inside an empty list, so any count passed there, and size_chunk went on to
	// multiply two counts from the file, past what a whole number holds (changed 2026-12-06 for the AvP port; tests/sprite_action_test.cpp)
	bool const empty_lists_hold_nothing=(NumYaw!=0 || NumPitch==0) && (NumPitch!=0 || NumFrames==0);

	if(!CountFitsChunk(NumYaw,sizeof(Frame),frames_room)
		|| !CountFitsChunk(NumPitch,NumYaw*sizeof(Frame),frames_room)
		|| !CountFitsChunk(NumFrames,(size_t)NumYaw*NumPitch*sizeof(Frame),frames_room)
		|| !empty_lists_hold_nothing)
	{
		RefuseTheLevelFor(0, "a sprite's action's frames (SPRACTIO)", data, "are more than its chunk holds, or a list inside an empty list isn't empty");
		NumYaw=NumPitch=NumFrames=0;
	}

	FrameList=new Frame**[NumYaw];
	for(int i=0;i<NumYaw;i++)
	{
		FrameList[i]=new Frame*[NumPitch];
		for(int j=0;j<NumPitch;j++)
		{
			FrameList[i][j]=new Frame[NumFrames];
			for(int k=0;k<NumFrames;k++)
			{
				Frame* f=&FrameList[i][j][k];
				f->Texture=*((int*)data);
				data+=4;
				f->CentreX=*((int*)data);
				data+=4;
				f->CentreY=*((int*)data);
				data+=4;
				for(int l=0;l<4;l++)
				{
					f->UVCoords[l][0]=*((int*)data);		
					data+=4;
					f->UVCoords[l][1]=*((int*)data);		
					data+=4;
				}
			}
		}
	}
}
// Sprite_Action_Chunk::Sprite_Action_Chunk: Makes an empty action: action -1, no yaws, pitches or frames, no flags, and 200 for the time of each frame.
Sprite_Action_Chunk::Sprite_Action_Chunk(Chunk_With_Children* parent)
: Chunk(parent, "SPRACTIO")
{
	Action=-1;
	NumPitch=0;
	NumYaw=0;
	NumFrames=0;
	FrameList=0;
   	Flags=0;
	FrameTime=200;
}
// Sprite_Action_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Sprite_Action_Chunk::size_chunk()
{
	chunk_size=36+NumFrames*NumPitch*NumYaw*44;
	return chunk_size;	
}

// Sprite_Action_Chunk::~Sprite_Action_Chunk: Frees the frames.
Sprite_Action_Chunk::~Sprite_Action_Chunk()
{
	for(int i=0;i<NumYaw;i++)
	{
		for(int j=0;j<NumPitch;j++)
		{
			delete[] FrameList[i][j];
		}
		delete[]  FrameList[i];
	}
	delete[] FrameList;
}


// Sprite_Action_Chunk::output_chunk: Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
BOOL Sprite_Action_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Sprite_Action_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sprite_Action_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*(int*)data_start=Action;
	data_start += 4;
	*(int*)data_start=NumYaw;
	data_start += 4;
	*(int*)data_start=NumPitch;
	data_start += 4;
	*(int*)data_start=NumFrames;
	data_start += 4;
	*(int*)data_start=Flags;
	data_start += 4;
	*(int*)data_start=FrameTime;
	data_start += 4; 
	
	for(int i=0;i<NumYaw;i++)
	{
		for(int j=0;j<NumPitch;j++)
		{
			for(int k=0;k<NumFrames;k++)
			{
				Frame* f=&FrameList[i][j][k];
				*(int*)data_start=f->Texture;
				data_start += 4;
				*(int*)data_start=f->CentreX;
				data_start +=4;
				*(int*)data_start=f->CentreY;
				data_start +=4;
				for(int l=0;l<4;l++)
				{
					*(int*)data_start=f->UVCoords[l][0];
					data_start+=4;
					*(int*)data_start=f->UVCoords[l][1];
					data_start+=4;
				}
   			}
		}
	}
}

//////////////////////////////////////////////////
//Class Sprite_Header_Chunk
RIF_IMPLEMENT_DYNCREATE("SPRIHEAD",Sprite_Header_Chunk)
CHUNK_WITH_CHILDREN_LOADER("SPRIHEAD",Sprite_Header_Chunk)

/*
Children for Sprite_Header_Chunk :

"SPRITVER"		Sprite_Version_Number_Chunk 
"SPRITEPC"		PC_Sprite_Chunk 
"SPRITEPS"		Playstation_Sprite_Chunk 
"SPRITESA"		Saturn_Sprite_Chunk 
"BMPLSTST"		Bitmap_List_Store_Chunk 
"BMNAMVER"		BMP_Names_Version_Chunk 
"BMNAMEXT"		BMP_Names_ExtraData_Chunk 
"RIFFNAME"		RIF_Name_Chunk 
"SHPEXTFN"		Shape_External_Filename_Chunk 
"SPRISIZE"		Sprite_Size_Chunk 
"BMPMD5ID"		Bitmap_MD5_Chunk 
"SPRBMPSC"		Sprite_Bitmap_Scale_Chunk 
"SPRBMPCE"		Sprite_Bitmap_Centre_Chunk 
"SPREXTEN"		Sprite_Extent_Chunk 
*/


BOOL Sprite_Header_Chunk::output_chunk(HANDLE & hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// A child of a PC, Saturn or PlayStation sprite chunk: SPRACTIO is a Sprite_Action_Chunk, and any other id is kept as
// raw data in a Miscellaneous_Chunk (never handed to another registered chunk class, as DynCreate would). Like every
// chunk, the new one links itself into parent's children (Chunk::Chunk), and parent's destructor deletes it.
static Chunk * Create_Sprite_Child_Chunk(Chunk_With_Children * parent, const char * data)
{
	if (!strncmp(data, "SPRACTIO",8))
	{
		return new Sprite_Action_Chunk (parent, (data + 12), (*(int *) (data + 8))-12);
	}
	return new Miscellaneous_Chunk (parent, data, (data + 12), (*(int *) (data + 8)) -12);
}

// the loader the three sprite chunks share (it was three identical loops)
static void Load_Sprite_Child_Chunks(Chunk_With_Children * parent, const char * data, size_t datasize)
{
	const char * buffer_ptr = data;

	while ((data-buffer_ptr)< (signed) datasize)
	{
		if (!ChildChunkFits(data, buffer_ptr, (signed) datasize))
		{
			RefuseChildChunk(parent->identifier, data);
			break;
		}

		Create_Sprite_Child_Chunk(parent, data);
		data += *(int *)(data + 8);
	}
}

// The reader of SPRITEPC chunks, PC_Sprite_Chunk, made only inside a SPRIHEAD chunk. The constructor reads the chunks inside it with Load_Sprite_Child_Chunks (a child whose size cannot be real refuses the level and ends the list).
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("SPRITEPC",PC_Sprite_Chunk,"SPRIHEAD",Sprite_Header_Chunk)

PC_Sprite_Chunk::PC_Sprite_Chunk(Sprite_Header_Chunk* parent,const char* data,size_t datasize)
:Chunk_With_Children(parent,"SPRITEPC")
{
	Load_Sprite_Child_Chunks(this, data, datasize);
}
/////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("SPRITESA",Saturn_Sprite_Chunk,"SPRIHEAD",Sprite_Header_Chunk)


Saturn_Sprite_Chunk::Saturn_Sprite_Chunk(Sprite_Header_Chunk* parent,const char* data,size_t datasize)
:Chunk_With_Children(parent,"SPRITESA")
{
	Load_Sprite_Child_Chunks(this, data, datasize);
}
/////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT("SPRITEPS",Playstation_Sprite_Chunk,"SPRIHEAD",Sprite_Header_Chunk)

Playstation_Sprite_Chunk::Playstation_Sprite_Chunk(Sprite_Header_Chunk* parent,const char* data,size_t datasize)
:Chunk_With_Children(parent,"SPRITEPS")
{
	Load_Sprite_Child_Chunks(this, data, datasize);
}



////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("SPRISIZE",Sprite_Size_Chunk,32)


Sprite_Size_Chunk::Sprite_Size_Chunk(Chunk_With_Children* parent,const char* data,size_t /*datasize*/)
: Chunk(parent, "SPRISIZE")
{
	scale=*(double*)data;
	data+=8;
	maxy=*(double*)data;
	data+=8;
	maxx=*(double*)data;
	data+=8;
	radius=*(int*)data;
	data+=4;
	Flags=*(int*)data;
	data+=4;
}

// Sprite_Size_Chunk::Sprite_Size_Chunk: Makes the chunk with a scale of 15.625, a biggest y of 1000, a biggest x of 500, a radius of 0 and no flags.
Sprite_Size_Chunk::Sprite_Size_Chunk(Chunk_With_Children* parent)
: Chunk(parent, "SPRISIZE")
{
	scale=15.625;
	maxy=1000;
	maxx=500;
	radius=0;
	Flags=0;
}

// Sprite_Size_Chunk::output_chunk: Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
BOOL Sprite_Size_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Sprite_Size_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Sprite_Size_Chunk::size_chunk()
{
	chunk_size=44;
	return chunk_size;	
}

// Sprite_Size_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sprite_Size_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*(double*)data_start=scale;
	data_start+=8;
	*(double*)data_start=maxy;
	data_start+=8;
	*(double*)data_start=maxx;
	data_start+=8;
	*(int*)data_start=radius;
	data_start+=4;
	*(int*)data_start=Flags;
	data_start+=4;
}
///////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("SPRITVER",Sprite_Version_Number_Chunk,4)

Sprite_Version_Number_Chunk::Sprite_Version_Number_Chunk(Chunk_With_Children* parent,const char* data,size_t /*datasize*/)
: Chunk(parent, "SPRITVER")
{
	version_num=*(int*)data;
	data+=4;
}

// Sprite_Version_Number_Chunk::Sprite_Version_Number_Chunk: Makes the chunk with version 0.
Sprite_Version_Number_Chunk::Sprite_Version_Number_Chunk(Chunk_With_Children* parent)
: Chunk(parent, "SPRITVER")
{
	version_num=0;
}

// Sprite_Version_Number_Chunk::output_chunk: Writes the chunk to the file with this handle: makes its data block (make_data_block_from_chunk), writes chunk_size bytes of it, frees the block, and says whether the write worked.
BOOL Sprite_Version_Number_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// Sprite_Version_Number_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Sprite_Version_Number_Chunk::size_chunk()
{
	chunk_size=16;
	return chunk_size;	
}

// Sprite_Version_Number_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sprite_Version_Number_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*(int*)data_start=version_num;
}


//////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("SPRBMPSC",Sprite_Bitmap_Scale_Chunk)


Sprite_Bitmap_Scale_Chunk::Sprite_Bitmap_Scale_Chunk(Chunk_With_Children* parent,const char* data,size_t size)
: Chunk(parent, "SPRBMPSC")
{
	char const * const start = data;
	NumBitmaps=ReadListCount(start,data,size,sizeof(float));
	if(NumBitmaps)
	{
		Scale=new float[NumBitmaps];
		for(int i=0;i<NumBitmaps;i++)
		{
			Scale[i]=*(float*)data;
			data+=sizeof(float);
		}
	}
	else
		Scale=0;
}
// Sprite_Bitmap_Scale_Chunk::Sprite_Bitmap_Scale_Chunk: The reader of SPRBMPSC chunks, inside any chunk. Reads the chunk from its bytes: the count of pictures (measured against the bytes left, ReadListCount), then that many scales.
Sprite_Bitmap_Scale_Chunk::Sprite_Bitmap_Scale_Chunk(Chunk_With_Children* parent)
: Chunk(parent, "SPRBMPSC")
{
	NumBitmaps=0;
	Scale=0;
}
// Sprite_Bitmap_Scale_Chunk::~Sprite_Bitmap_Scale_Chunk: Frees the scales.
Sprite_Bitmap_Scale_Chunk::~Sprite_Bitmap_Scale_Chunk()
{
	delete[] Scale;
}
// Sprite_Bitmap_Scale_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Sprite_Bitmap_Scale_Chunk::size_chunk()
{
	chunk_size=16+sizeof(float)*NumBitmaps;
	return chunk_size;	
}

// Sprite_Bitmap_Scale_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sprite_Bitmap_Scale_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*(int*)data_start=NumBitmaps;
	data_start+=4;
	for(int i=0;i<NumBitmaps;i++)
	{
		*(float*)data_start=Scale[i];
		data_start+=sizeof(float);
	}
}
/////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("SPRBMPCE",Sprite_Bitmap_Centre_Chunk)

Sprite_Bitmap_Centre_Chunk::Sprite_Bitmap_Centre_Chunk(Chunk_With_Children* parent,const char* data,size_t size)
: Chunk(parent, "SPRBMPCE")
{
	char const * const start = data;
	NumBitmaps=ReadListCount(start,data,size,4*sizeof(int));
	if(NumBitmaps)
	{
		CentreX=new int[NumBitmaps];
		CentreY=new int[NumBitmaps];
		OffsetX=new int[NumBitmaps];
		OffsetY=new int[NumBitmaps];

		for(int i=0;i<NumBitmaps;i++)
		{
			CentreX[i]=*(int*)data;
			data+=4;
			CentreY[i]=*(int*)data;
			data+=4;
			OffsetX[i]=*(int*)data;
			data+=4;
			OffsetY[i]=*(int*)data;
			data+=4;
		}
	}
	else
	{
		CentreX=0;
		CentreY=0;
		OffsetX=0;
		OffsetY=0;
	}
	spare=ReadFromChunk<int>(start,size,data);
}
// Sprite_Bitmap_Centre_Chunk::Sprite_Bitmap_Centre_Chunk: The reader of SPRBMPCE chunks, inside any chunk. Reads the chunk from its bytes: the count of pictures (measured against the bytes left, ReadListCount), then for each picture a centre x and y and an offset x and y, then the spare number.
Sprite_Bitmap_Centre_Chunk::Sprite_Bitmap_Centre_Chunk(Chunk_With_Children* parent)
: Chunk(parent, "SPRBMPCE")
{
	NumBitmaps=0;
	CentreX=CentreY=0;
	OffsetX=OffsetY=0;
	spare=0;
}
// Sprite_Bitmap_Centre_Chunk::~Sprite_Bitmap_Centre_Chunk: Frees the four lists of numbers.
Sprite_Bitmap_Centre_Chunk::~Sprite_Bitmap_Centre_Chunk()
{
	delete[] CentreX;
	delete[] CentreY;
	delete[] OffsetX;
	delete[] OffsetY;
}
// Sprite_Bitmap_Centre_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Sprite_Bitmap_Centre_Chunk::size_chunk()
{
	chunk_size=20+16*NumBitmaps;
	return chunk_size;	
}

// Sprite_Bitmap_Centre_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sprite_Bitmap_Centre_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*(int*)data_start=NumBitmaps;
	data_start+=4;
	for(int i=0;i<NumBitmaps;i++)
	{
		*(int*)data_start=CentreX[i];
		data_start+=4;
		*(int*)data_start=CentreY[i];
		data_start+=4;
		*(int*)data_start=OffsetX[i];
		data_start+=4;
		*(int*)data_start=OffsetY[i];
		data_start+=4;
	}
	*(int*)data_start=spare;
}
/////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("SPREXTEN",Sprite_Extent_Chunk,40)

Sprite_Extent_Chunk::Sprite_Extent_Chunk(Chunk_With_Children* parent,const char* data,size_t /*datasize*/)
: Chunk(parent, "SPREXTEN")
{
	minx=*(double*)data;
	data+=8;
	maxx=*(double*)data;
	data+=8;
	miny=*(double*)data;
	data+=8;
	maxy=*(double*)data;
	data+=8;
	spare1=*(int*)data;
	data+=4;
	spare2=*(int*)data;
	data+=4;
}
// Sprite_Extent_Chunk::Sprite_Extent_Chunk: Makes the chunk reaching from -1000 to 1000 in x and in y, with the spare numbers 0.
Sprite_Extent_Chunk::Sprite_Extent_Chunk(Chunk_With_Children* parent)
: Chunk(parent, "SPREXTEN")
{
	minx=miny=-1000;
	maxx=maxy=1000;
	spare1=spare2=0;
}
// Sprite_Extent_Chunk::size_chunk: Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
size_t Sprite_Extent_Chunk::size_chunk()
{
	chunk_size=12+40;
	return chunk_size;	
}

// Sprite_Extent_Chunk::fill_data_block: Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
void Sprite_Extent_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*(double*)data_start=minx;
	data_start+=8;	
	*(double*)data_start=maxx;
	data_start+=8;	
	*(double*)data_start=miny;
	data_start+=8;	
	*(double*)data_start=maxy;
	data_start+=8;	

	*(int*)data_start=spare1;
	data_start+=4;
	*(int*)data_start=spare2;
	data_start+=4;

}
