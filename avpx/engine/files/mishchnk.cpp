// AvP port by Barry Duncan.
// Modified 2026-12-18 for the AvP port (Windows x64, AvP #471):
//   File_Chunk::write_file writes only a level of a size the loader reads back: no bigger than kLevelFileMostBytes, unpacked and packed
//   alike (the loader's other limits, such as how many chunks a level may have, aren't asked)
// Modified 2026-12-12 for the AvP port:
//   a file refused as it's opened or read says why in the level's log (SayWhyTheFileCantBeRead), and so does every refusal
//   once its chunks are read (RefuseTheLevelFor, chunk.hpp): they said nothing
//   a refused shape says in the level's log which it is and why; objects are joined to shapes through a list of the shapes sorted
//   by number, counted with what one level may set aside, where a list had a place for every number up to the highest
// Modified 2026-12-06 for the AvP port:
//   while its chunks finish loading, a file keeps its objects sorted by name, and each section of a hierarchy finds its object there by
//   one search, not a walk of the file's whole list (find_object_while_loading)
//   a packed level is held to the sizes a level file may be by what its package says it unpacks to, before anything is unpacked,
//   and the log says why when it's refused (level_file_sum.h, A PACKED LEVEL IS HELD TO THE SAME SIZES UNPACKED)
//   RIF_File_Chunk, which read a second level file into a chunk of the first, is gone: nothing made one, and it trusted the file's sizes
//   a Debug build no longer stops on what a level file holds: get_env_data takes the first of two level environments, as
//   lookup_single_child does
// Modified 2026-12-01 for the AvP port (AvP issue #255):
//   a level is written the way a saved game is (SaveFile_WriteSafely): written whole and flushed beside the old one, then put in its place
//   in one step, or the old one is left as it was and write_file says FALSE; the uncompressed way of writing, never built, is gone
// Modified 2026-11-23 for the AvP port (Tao 1 and 3):
//   a level file is written only through plain_write.h (PlainWrite_Open, or avp_CreateFile, which uses it), never through a link
// Modified 2026-11-17 for the AvP port:
//   the file's SHA-256 is worked out from the same reads as its MD5 (level_file_sum.h, sha256_stream.h), for the level editor's proof
//   that the loader read exactly the bytes it wrote; the game's MD5 and its log line are as they were
// Modified 2026-11-14 for the AvP port:
//   a file with no level environment is refused, a level or a model alike
//   while a level's chunks are read, a value a reader puts inside what's safe can be said by its place in the level
// Modified 2026-11-08 for the AvP port:
//   a level file's size is read as a 64-bit number, and a file too short to hold a level's heading, or larger than any level the
//   game can use, is refused before any memory is set aside for it, and the log says why; every read has to get all the bytes it
//   asked for; the file's size and MD5 sum are worked out from those same reads, for the log (level_file_sum.h); a failed read
//   gives its memory back
// Modified 2026-11-03 for the AvP port:
//   the level file's name is kept in text that grows as needed, instead of a fixed 256-byte box, and file
//   names and other text are copied using their exact measured length; level-editor code was removed
//   a child chunk whose size cannot be real is refused
//   a compressed level goes through the checked decoder, which knows the size of the file
//   a module's points have to fit the box stored with its shape
//   a level read from a file has zero bytes after it, so that no chunk's fixed reads or names can leave the buffer
//   a child chunk whose size cannot be real is refused; the object list is asked for by count, so a number from
//   a level file cannot make the size sum wrap round
//   a level whose objects and shapes don't join up is refused, and a failed load stops before the steps that
//   rely on a whole level; object numbers are limited to what the object list can hold; so is a level with a
//   shape that has more points than the game's list of points can hold
//   a name is only read as far as the end of its chunk
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   a hierarchy the game couldn't build refuses the level
// Modified 2026-11-14 for the AvP port:
//   a file that holds a hierarchy has to give its own name
// Modified 2026-12-06 for the AvP port:
//   a file's objects join their shapes' lists without a walk of the list for each one

#include <algorithm>  // std::stable_sort and std::lower_bound, for Objects_By_Name (added 2026-12-06 for the AvP port)
#include <stdio.h>    // snprintf, for a refused shape's line in the level's log (added 2026-12-12 for the AvP port)
#include <exception>  // std::uncaught_exceptions, for a load that ends with a throw (added 2026-12-12 for the AvP port)
#include <string>
#include <vector>
#include "chunk.hpp"
#include "chunk_type.hpp"
#include "mishchnk.hpp"
#include "chunk_shape.hpp"
#include "chunk_object.hpp"
#include "hierarchy_chunk.hpp"
#include "huffman.hpp"
#include "save_file_write.h"   // SaveFile_WriteSafely: how File_Chunk::write_file puts a level in place
#include "md5.h"
#include "sha256_stream.h"
#include "logstring.h"
#include "plain_write.h"

// Class Lockable_Chunk_With_Children functions

extern char * users_name;   // chunk.cpp

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(mishchnk)

BOOL Lockable_Chunk_With_Children::lock_chunk(File_Chunk & fchunk)
{
	if (!fchunk.filename) return FALSE;

	if (local_lock) return FALSE; // you can't lock a chunk twice

	if(external_lock) return FALSE;
	local_lock = TRUE;
	set_lock_user (users_name);
	return TRUE;
}	

// Lockable_Chunk_With_Children::unlock_chunk: unlocks the chunk in memory, and marks it updated when updateyn says so.
BOOL Lockable_Chunk_With_Children::unlock_chunk (File_Chunk & fchunk, BOOL updateyn)
{
	if (updateyn)
	{
		updated = TRUE;
	}
	local_lock = FALSE;
	(void)fchunk;

	return TRUE;
}


// Lockable_Chunk_With_Children::size_chunk_for_process: its size when it is to be written, else 0.
size_t Lockable_Chunk_With_Children::size_chunk_for_process()
{
	if (output_chunk_for_process)
		return size_chunk();
	return(chunk_size = 0);
}


// Lockable_Chunk_With_Children::fill_data_block_for_process: its bytes when it is to be written, and then not again.
void Lockable_Chunk_With_Children::fill_data_block_for_process(char * data_start)
{
	if (output_chunk_for_process)
	{
		fill_data_block(data_start);
		output_chunk_for_process = FALSE;
	}
}




///////////////////////////////////////

// Class File_Chunk functions

/*
Children for File_Chunk :
"REBSHAPE"		Shape_Chunk
"RSPRITES"		AllSprites_Chunk
"RBOBJECT"		Object_Chunk
"RIFVERIN"		RIF_Version_Num_Chunk
"REBENVDT"		Environment_Data_Chunk
"REBENUMS"		Enum_Chunk
"OBJCHIER"		Object_Hierarchy_Chunk
"OBHALTSH"		Object_Hierarchy_Alternate_Shape_Set_Chunk
"HIDEGDIS"		Hierarchy_Degradation_Distance_Chunk
"INDSOUND"		Indexed_Sound_Chunk
"HSETCOLL"		Hierarchy_Shape_Set_Collection_Chunk
"DUMMYOBJ"		Dummy_Object_Chunk

*/

// A level file refused before its chunks are read says why in the log, the way level_file_sum.h's lines do: "level: ", the file's
// path, " can't be read: " and why. why is the code's own words, never anything from the file. (Added 2026-12-12 for the AvP port:
// these refusals said nothing.)
static void SayWhyTheFileCantBeRead(const char * path, const char * why)
{
	LogErrorStringC((std::string("level: ") + (path ? path : "") + " can't be read: " + why).c_str());
}

// A LOAD GIVES BACK WHAT IT HOLDS, HOWEVER IT ENDS (added 2026-12-12 for the AvP port, Tao 1). A load can end with a throw: when the
// computer has no memory left to give, "new" throws (bad_alloc) part way through, in the reading below or in any chunk made from what was
// read, and the level editor catches it and goes on running. Until 2026-12-12 such a throw went straight past every "close" and "give back"
// in the load, so the level file stayed open (opened for the load alone: nothing else could open it, or delete it, until the program ended)
// and the memory holding its bytes stayed taken. These two give back their own when they go, unless that was done sooner, so the load's
// own closes and gives back stay where they were, and a throw is covered too.
namespace
{
	// The level file, open
	struct OpenLevelFile
	{
		HANDLE handle;

		explicit OpenLevelFile(HANDLE opened) : handle(opened)   // holds the open file
		{
		}

		~OpenLevelFile()   // closes it
		{
			Close();
		}

		void Close()   // closes it now, once
		{
			if (handle != INVALID_HANDLE_VALUE)
			{
				CloseHandle(handle);
				handle = INVALID_HANDLE_VALUE;
			}
		}

		OpenLevelFile(OpenLevelFile const &) = delete;   // never copied
		OpenLevelFile & operator=(OpenLevelFile const &) = delete;
	};

	// The file's bytes: the block they are read into (new[]), and, for a packed file, the level unpacked from them (huffman.cpp, malloc)
	struct LevelBytes
	{
		char * read = 0;
		char * unpacked = 0;

		~LevelBytes()   // gives both back
		{
			GiveBackRead();
			GiveBackUnpacked();
		}

		void GiveBackRead()   // the bytes read
		{
			delete[] read;
			read = 0;
		}

		void GiveBackUnpacked()   // the level unpacked
		{
			free(unpacked);
			unpacked = 0;
		}

		LevelBytes() = default;   // none yet
		LevelBytes(LevelBytes const &) = delete;   // never copied
		LevelBytes & operator=(LevelBytes const &) = delete;
	};
}

// File_Chunk::File_Chunk: reads a level file whole: its size checked first, its sums worked out from the very bytes read, unpacked when
// it is packed (each size held to what a level may be), then each chunk in it made, each one checked to fit; a file with no level
// environment, or a model with no name, is refused (see the comments inside).
File_Chunk::File_Chunk(const char * file_name)
: Chunk_With_Children (NULL, "REBINFF2"), version_chunk (0), objects_by_name_while_loading (0)
{
// Load in whole chunk and traverse
	char rifIsCompressed = FALSE;
	char *uncompressedData = NULL;
	DWORD file_size;
	DWORD file_size_from_file;
	DWORD bytes_read;
	char * buffer;
	char * buffer_ptr;
	char id_buffer[9];

	Parent_File = this;

	error_code = 0;
	object_array_size=0;
	object_array=0;

	filename = new char [strlen(file_name) + 1];

	strcpy (filename, file_name);

	// A load that ends with a throw (see A LOAD GIVES BACK WHAT IT HOLDS, above this constructor) never reaches ~File_Chunk, so what it would
	// give back is given back here: the file's name, and the list of its objects. A load that ends any other way, made or refused, keeps
	// them for ~File_Chunk as before. The throw is seen by std::uncaught_exceptions(), the number of throws on their way out right now: more
	// than when this was made means this load ends with one.
	struct GivenBackIfThrown
	{
		File_Chunk & file;
		int const throwsBefore;

		~GivenBackIfThrown()
		{
			if (std::uncaught_exceptions() > throwsBefore)
			{
				delete[] file.filename;
				file.filename = 0;

				if (file.object_array)
				{
					DeallocateMem(file.object_array);
					file.object_array = 0;
				}
			}
		}
	} const given_back = { *this, std::uncaught_exceptions() };

	// The file, closed when the load ends however it ends, or sooner by held_file.Close(); and the bytes read from it, given back the same way
	OpenLevelFile held_file (avp_CreateFile (file_name, GENERIC_READ, 0, 0, OPEN_EXISTING,
					FILE_FLAG_RANDOM_ACCESS, 0));
	HANDLE const rif_file = held_file.handle;
	LevelBytes held_bytes;

	if (rif_file == INVALID_HANDLE_VALUE)
	{
		char why[64];

		snprintf(why, sizeof(why), "it can't be opened (Windows error %lu)", (unsigned long)GetLastError());
		SayWhyTheFileCantBeRead(file_name, why);
		error_code = CHUNK_FAILED_ON_LOAD;
		return;
	}

	// The file's size, as a 64-bit number, so that a file of 4 GB or more can't pass for a small one. A file too short to hold a
	// level's heading, or larger than any level the game can use, is refused here, before any memory is set aside for it. That keeps
	// every size below small enough that adding the spare bytes to it, or taking the heading's bytes from it, always comes out right.
	// A size that can't be found is -1, which is refused with the files too short.
	LARGE_INTEGER size_on_disk;
	long long const bytes_on_disk = GetFileSizeEx(rif_file, &size_on_disk) ? size_on_disk.QuadPart : -1;

	if (!LevelFile_SizeIsUsable(bytes_on_disk))
	{
		LogErrorStringC(LevelFile_SizeRefusalLine(file_name, bytes_on_disk).c_str());
		error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;
		held_file.Close ();
		return;
	}

	file_size = (DWORD)bytes_on_disk;

	// The file's MD5 sum, for the log (level_file_sum.h). Each read below adds what it read, as it reads it, so the sum is of the
	// very bytes that were loaded. The file was opened for this reader alone (the 0 above lets nobody else open it, to write or
	// otherwise), so it can't change between the reads.
	MD5Context sum_so_far;
	MD5Init(&sum_so_far);

	// And its SHA-256, from the same reads, for the level editor's proof that the loader read exactly the bytes it wrote
	Sha256Stream sha256_so_far;
	Sha256_Start(&sha256_so_far);

	// Each read has to get every byte it asked for. The size above says they are all there, so getting fewer means the file
	// isn't what it said it was.
	if (!ReadFile(rif_file, id_buffer, 8, &bytes_read, 0) || bytes_read != 8)
	{
		SayWhyTheFileCantBeRead(file_name, "its first 8 bytes couldn't be read");
		error_code = CHUNK_FAILED_ON_LOAD;
		held_file.Close ();
		return;
	}

	MD5Update(&sum_so_far, (md5byte const *)id_buffer, 8);
	Sha256_Add(&sha256_so_far, id_buffer, 8);

	/* KJL 16:46:14 19/09/98 - check for a compressed rif */
	if (!strncmp (id_buffer, COMPRESSED_RIF_IDENTIFIER, 8))
	{
		rifIsCompressed = TRUE;
	}
	else if (strncmp (id_buffer, "REBINFF2", 8))
	{
		SayWhyTheFileCantBeRead(file_name, "it doesn't start the way a level file does (REBINFF2, or REBCRIF1 packed)");
		error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;
		held_file.Close ();
		return;
	}

	buffer = held_bytes.read = new char [file_size + HUFFMAN_SPARE_BYTES];

	/* KJL 17:57:44 19/09/98 - if the rif is compressed, we must load the whole
	file in and then pass it to the decompression routine, which will return a
	pointer to the original data. */
	if (rifIsCompressed)
	{
		if (!ReadFile(rif_file, buffer+8, (file_size-8), &bytes_read, 0) || bytes_read != file_size-8)
		{
			SayWhyTheFileCantBeRead(file_name, "the rest of it couldn't be read");
			held_bytes.GiveBackRead ();
			error_code = CHUNK_FAILED_ON_LOAD;
			held_file.Close ();
			return;
		}

		// The rest of the file as it is on disk, still packed: the sum is of the file, not of the level unpacked from it
		MD5Update(&sum_so_far, (md5byte const *)(buffer+8), file_size-8);
		Sha256_Add(&sha256_so_far, buffer+8, file_size-8);

		// What the package says the level unpacks to is held to the sizes a level file may be (level_file_sum.h, A PACKED LEVEL IS HELD TO
		// THE SAME SIZES UNPACKED) before the unpacker sets any memory aside for it. A file too short to hold the package's heading is the
		// unpacker's to refuse, so the number is read only from a file that holds all of the heading. (Added 2026-12-06 for the AvP port.)
		if (file_size >= sizeof(HuffmanPackage))
		{
			long long const unpacked = ((HuffmanPackage const *)buffer)->UncompressedDataSize;

			if (!LevelFile_SizeIsUsable(unpacked))
			{
				LogErrorStringC(LevelFile_UnpackedRefusalLine(file_name, unpacked).c_str());
				held_bytes.GiveBackRead ();
				error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;
				held_file.Close ();
				return;
			}
		}

		// Every level the game comes with is compressed, so this runs before anything else looks at the file. A decoder that trusted what the
		// file says could be made to write past the end of its table, or of the memory for the result. This one knows the file's size and checks.
		uncompressedData = held_bytes.unpacked = HuffmanDecompressChecked((HuffmanPackage*)buffer, (int)file_size);

		if (!uncompressedData)
		{
			SayWhyTheFileCantBeRead(file_name, "its packed level can't be unpacked whole");
			held_bytes.GiveBackRead ();
			error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;
			held_file.Close ();
			return;
		}

		file_size = ((HuffmanPackage*)buffer)->UncompressedDataSize;

		held_bytes.GiveBackRead (); // kill the buffer the compressed file was loaded into

		buffer_ptr = buffer = uncompressedData+12; // skip header data
	}
	else // the normal uncompressed approach:
	{
		if (!ReadFile(rif_file, &file_size_from_file, 4, &bytes_read, 0) || bytes_read != 4)
		{
			SayWhyTheFileCantBeRead(file_name, "the size it gives couldn't be read");
			held_bytes.GiveBackRead ();
			error_code = CHUNK_FAILED_ON_LOAD;
			held_file.Close ();
			return;
		}

		// The 4 bytes just as they were read from the file
		MD5Update(&sum_so_far, (md5byte const *)&file_size_from_file, 4);
		Sha256_Add(&sha256_so_far, &file_size_from_file, 4);

		if (file_size != file_size_from_file)
		{
			SayWhyTheFileCantBeRead(file_name, "the size it gives isn't its size on disk");
			held_bytes.GiveBackRead ();
			error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;
			held_file.Close ();
			return;
		}

		memset (buffer, 0, file_size + HUFFMAN_SPARE_BYTES);

		if (!ReadFile(rif_file, buffer, (file_size-12), &bytes_read, 0) || bytes_read != file_size-12)
		{
			SayWhyTheFileCantBeRead(file_name, "the rest of it couldn't be read");
			held_bytes.GiveBackRead ();
			error_code = CHUNK_FAILED_ON_LOAD;
			held_file.Close ();
			return;
		}

		MD5Update(&sum_so_far, (md5byte const *)buffer, file_size-12);
		Sha256_Add(&sha256_so_far, buffer, file_size-12);
		buffer_ptr = buffer;
	}

	// Every byte of the file has now been read, and added to the sum. The size kept is the file's own: for a packed file,
	// file_size above has become the size of the level unpacked from it.
	MD5Final(file_sum.md5, &sum_so_far);
	Sha256_Finish(&sha256_so_far, file_sum.sha256);
	file_sum.bytes = (unsigned int)bytes_on_disk;

	// Process the RIF
	// The start of the first chunk

	// While the chunks are read, a value a reader puts inside what's safe can be said by its place in the level (chunk.hpp). The
	// two are put back to nothing once the chunks are read, below, and by this guard when the constructor ends any other way, a throw
	// for want of memory too, so a later fix never names a place in bytes already given back. (The guard added 2026-12-12.)
	struct NoLevelBeingReadAtTheEnd
	{
		~NoLevelBeingReadAtTheEnd()
		{
			Level_Being_Read = 0;
			Level_Being_Read_Bytes = 0;
		}
	} noLevelBeingReadAtTheEnd;

	Level_Being_Read = buffer;
	Level_Being_Read_Bytes = file_size - 12;

	while ((buffer_ptr-buffer)< ((signed) file_size-12) && !error_code)
	{
		if (!ChildChunkFits(buffer_ptr, buffer, ((signed)file_size-12)))
		{
			RefuseChildChunk("REBINFF2", buffer_ptr);
			break;
		}

		DynCreate(buffer_ptr);
		buffer_ptr += *(int *)(buffer_ptr + 8);
	}

	Level_Being_Read = 0;
	Level_Being_Read_Bytes = 0;

	/* KJL 17:59:42 19/09/98 - release the memory holding the rif */
	if (rifIsCompressed)
	{
		held_bytes.GiveBackUnpacked ();
	}
	else
	{
		held_bytes.GiveBackRead ();
	}

	held_file.Close ();

	// Every file the game loads, a level or a model, has to hold a level environment (REBENVDT). Both loaders keep it for the
	// game (load_rif and load_rif_non_env, in chunk_load.cpp), and copying the file into the game reads it straight away
	// (copy_rif_data, in projload.cpp, for a level and for a model alike). So a file with none is refused here, the one place both
	// loaders pass through, and load_rif stops with its error message. All 86 of the game's own files, 63 levels and 23 models,
	// hold exactly one. Added 2026-11-14 for the AvP port.
	if (!error_code && !lookup_single_child ("REBENVDT"))
	{
		RefuseTheLevelFor(this, "the file", 0, "holds no level environment (REBENVDT), which every level and model must hold");
	}

	// After a failed load the tree is only part of a level, and this step relies on all of it being there. load_rif
	// sees error_code and stops the level with its error message.
	if (!error_code)
	{
		post_input_processing();
	}

	// A file that holds a hierarchy is a model, and the game keeps each model it loads under the file's own name, which the file gives
	// in its level environment (RIFFNAME). It reads that name straight away (Global_Hierarchy_Store, in projload.cpp), so a file with a
	// hierarchy and no name is refused here, and load_rif stops with its error message. All 18 of the game's own files with a hierarchy
	// give their name. Added 2026-11-14 for the AvP port.
	if (!error_code && lookup_single_child ("OBJCHIER"))
	{
		Chunk * const environment = lookup_single_child ("REBENVDT");

		if (!environment || environment->r_u_miscellaneous() || !((Chunk_With_Children *) environment)->lookup_single_child ("RIFFNAME"))
		{
			RefuseTheLevelFor(this, "a model (a file with a hierarchy, OBJCHIER)", 0, "gives no name in its level environment (RIFFNAME)");
		}
	}
}

// File_Chunk::File_Chunk: a new, empty file, with only its version (0) and no name.
File_Chunk::File_Chunk()
: Chunk_With_Children (NULL, "REBINFF2"), objects_by_name_while_loading (0)
{
// Empty File chunk
	// It joins this chunk's children as it's made, and ~Chunk_With_Children deletes it with the rest
	version_chunk = new RIF_Version_Num_Chunk (this);
	filename = 0;

	object_array_size=0;
	object_array=0;
}


// File_Chunk::~File_Chunk: lets its name and its list of numbered objects go (the chunks go with ~Chunk_With_Children).
File_Chunk::~File_Chunk()
{
	delete[] filename;

	if (object_array)
		DeallocateMem(object_array);
}

// Writes the level to fname, packed as the game's levels are (huffman.cpp), and gives back TRUE only when it's safely there.
//
// It's written the way a saved game is (SaveFile_WriteSafely, avpx/game/levels/save_file_write.h): to "<fname>.new" beside it, made only as a plain file
// (plain_write.h), every byte checked as written and flushed to the disk, and only then put in the old level's place, which Windows does in
// one step. If anything goes wrong on the way, the old level is still there as it was, nothing new is left beside it, and this gives back FALSE.
// Changed 2026-12-01 for the AvP port, AvP issue #255: before, the old file was deleted and the new one moved into its
// place after it, neither step looked at and nothing flushed, and TRUE came back either way. tests/level_write_test writes real files to prove it.
BOOL File_Chunk::write_file (const char * fname)
{
	if(!fname) return FALSE;
	//if a read_only file exists with this filename , then abort attempt to save
	DWORD attributes = avp_GetFileAttributes(fname);
	if (0xffffffff!=attributes)
	{
		if (attributes & FILE_ATTRIBUTE_READONLY)
		{
			return FALSE;
		}
	}

	delete[] filename;

	filename = new char [strlen(fname) + 1];
	strcpy (filename, fname);

	prepare_for_output();

	// A level is written only if its SIZE is one every build loads back. (Only its size: the loader's other limits, such as the most chunks in
	// a level, MostChunksInALevel in chunk.hpp, aren't asked here; only an editor session that made over half a million chunks would reach
	// that one.) The loader (this file's other constructor) refuses a level file, and what a
	// packed one unpacks to, bigger than kLevelFileMostBytes (level_file_sum.h, 32 MB), so a level bigger than that isn't written at all: the
	// old one, which can be read, stays in its place. The size is compared as a 64-bit number, before anything is cast. The most is far
	// below an int's, so every size the chunks write in their 4 bytes (CHUNK_FILL_START), and the level's size the packer takes as an int, fit
	// too. (Changed 2026-12-18 for the AvP port: it was held only to an int's most, so a level of 32 MB to 2 GB was written and never loaded.)
	if (!LevelFile_SizeIsUsable(static_cast<long long>(size_chunk()))) return FALSE;

	// The whole level in one block, which starts as zeros (Chunk::make_data_block_from_chunk), then packed
	unsigned char* uncompressedData = (unsigned char*) make_data_block_from_chunk();
	if(!uncompressedData) return FALSE;

	HuffmanPackage *outPackage = HuffmanCompression(uncompressedData,chunk_size);
	delete[] uncompressedData;
	if(!outPackage) return FALSE;

	// The packed file is held to the same most: the loader asks its size first, before it unpacks anything. Data that hardly packs (every
	// byte value about as common as any other) comes out a little bigger packed than it was, so a level just under the most can make a file
	// just over it, and that isn't written either.
	if (!LevelFile_SizeIsUsable(static_cast<long long>(sizeof(HuffmanPackage)) + outPackage->CompressedDataSize))
	{
		free (outPackage);
		return FALSE;
	}

	// The package's header, then its packed data, which comes right after the header in the same block
	bool const saved = SaveFile_WriteSafely(fname, outPackage, sizeof(HuffmanPackage), outPackage + 1, (DWORD)outPackage->CompressedDataSize);

	free (outPackage);

	return saved ? TRUE : FALSE;
}

// the file_chunk must link all of its shapes & objects together

// A file's objects, sorted by name, while its chunks finish loading (File_Chunk::find_object_while_loading). Objects of the same name
// keep the order of the file's list, so the first of them here is the first a walk of the list finds. An object's name is set as it is
// made, and no chunk's post_input_processing changes it, or makes or deletes an object, so the list holds while it's used (checked
// 2026-12-06: the game's only other writer of a name, update_my_chunkobject, has no caller, and the editor never calls it). (Added
// 2026-12-06 for the AvP port.)
struct Objects_By_Name
{
	explicit Objects_By_Name (List<Object_Chunk *> & objects)   // the objects, sorted by name, the list's order kept among equal names
	{
		for (LIF<Object_Chunk *> each(&objects); !each.done(); each.next())
		{
			by_name.push_back (each());
		}

		std::stable_sort (by_name.begin(), by_name.end(), named_before);
	}

	static bool named_before (Object_Chunk const * a, Object_Chunk const * b)   // one name before another
	{
		return strcmp (a->object_data.o_name, b->object_data.o_name) < 0;
	}

	static bool named_before_this (Object_Chunk const * object, const char * name)   // an object's name before a name
	{
		return strcmp (object->object_data.o_name, name) < 0;
	}

	std::vector<Object_Chunk *> by_name;
};

// File_Chunk::find_object_while_loading: see mishchnk.hpp.
bool File_Chunk::find_object_while_loading (const char * name, Object_Chunk * & found) const
{
	found = 0;

	if (!objects_by_name_while_loading)
	{
		return false;
	}

	std::vector<Object_Chunk *> const & by_name = objects_by_name_while_loading->by_name;
	auto const first = std::lower_bound (by_name.begin(), by_name.end(), name, Objects_By_Name::named_before_this);

	if (first != by_name.end() && strcmp ((*first)->object_data.o_name, name) == 0)
	{
		found = *first;
	}

	return true;
}

// A shape's number and the shape, for the list that joins objects to their shapes (File_Chunk::post_input_processing). (Added
// 2026-12-12 for the AvP port.)
typedef std::pair<int, Shape_Chunk *> Numbered_Shape;

// Numbered_Before: one shape's number before another's.
static bool Numbered_Before(Numbered_Shape const & a, Numbered_Shape const & b)
{
	return a.first < b.first;
}

// The shape numbered number in a list sorted by number, the last of two or more with it, or 0 when no shape has it
static Shape_Chunk * Shape_Numbered(std::vector<Numbered_Shape> const & sorted, int number)
{
	const auto after =
		std::upper_bound(sorted.begin(), sorted.end(), Numbered_Shape(number, (Shape_Chunk *) 0), Numbered_Before);

	if (after == sorted.begin() || (after - 1)->first != number)
	{
		return 0;
	}

	return (after - 1)->second;
}

// File_Chunk::post_input_processing: once the whole file is read, checks every shape's numbers and joins each object to its shape by
// number (a shape or an object that fails refuses the level; a module's box is checked to hold its shape's points), then lets each child
// finish, with the objects sorted by name for the hierarchies to find theirs.
void File_Chunk::post_input_processing()
{
	List<Shape_Chunk *> shplist;
	List<Object_Chunk *> objlist;

	List<Chunk *> child_lists;

	lookup_child("REBSHAPE",child_lists);

	while (child_lists.size())
	{
		shplist.add_entry((Shape_Chunk *)child_lists.first_entry());
		child_lists.delete_first_entry();
	}

	lookup_child("RBOBJECT",child_lists);

	while (child_lists.size())
	{
		objlist.add_entry((Object_Chunk *)child_lists.first_entry());
		child_lists.delete_first_entry();
	}

	// Next, each object is joined to its shape, by the number it gives. All of these numbers come from the level file, so
	// they are checked first. In all 86 of the game's own levels every shape and object has its header, and every object
	// names a shape in its own file. Anything else means the file is damaged, so the whole level is refused: error_code
	// makes load_rif stop with its error message. Leaving out just the bad object wouldn't be safe, because the code that
	// builds the level relies on every object having a shape.
	LIF<Shape_Chunk *> sli(&shplist);
	for (; !sli.done(); sli.next())
	{
		Shape_Header_Chunk * shape_header = sli()->get_header();

		if (!shape_header || !shape_header->file_id_num_is_valid() || !sli()->numbers_are_valid())
		{
			// the level's log says which shape and why (added 2026-12-12 for the AvP port: it said nothing)
			char line[220];

			if (!shape_header)
			{
				snprintf(line, sizeof(line), "level file: a shape has no header, so the level is refused");
			}
			else if (!shape_header->file_id_num_is_valid())
			{
				snprintf(line, sizeof(line), "level file: a shape is numbered %d, where 0 to %d can be, so the level is refused",
				         shape_header->file_id_num, Shape_Header_Chunk::Max_File_Id_Num);
			}
			else
			{
				snprintf(line, sizeof(line), "level file: shape %d's numbers don't fit its own lists (numbers_are_valid, chunk_shape.cpp), so the "
				         "level is refused", shape_header->file_id_num);
			}

			RefuseTheLevel(this, line);
			return;
		}

		// a normal longer than one is made one long, never refused, and the log says which shape (chunk_shape.cpp: Tao 3)
		sli()->make_long_normals_one_long(shape_header->file_id_num);

		Shape_Chunk::max_id = max (Shape_Chunk::max_id,shape_header->file_id_num);
	}

	// The shapes sorted by number, each with its shape, so an object finds its own by halving the list (Shape_Numbered). A number
	// can be up to Max_File_Id_Num, and a community map's run to 15,287,738, so the list that had a place for every number up to the
	// highest would have been too big; this one takes one place a shape, counted (in a number that can't overflow: the shapes are
	// chunks, at most MostChunksInALevel) with what one level may set aside. A number no shape has reads as no shape, as a gap did.
	// (Changed 2026-12-12 for the AvP port.)
	if (!SetAsideForTheLevel(this, (long long)shplist.size() * (long long)sizeof(Numbered_Shape), "the list that joins objects to their shapes"))
	{
		return;
	}

	std::vector<Numbered_Shape> shapes_by_number;
	shapes_by_number.reserve((size_t)shplist.size());

	for(sli.restart();!sli.done();sli.next())
	{
		shapes_by_number.push_back(Numbered_Shape(sli()->get_header()->file_id_num, sli()));
	}

	// stable, so two shapes with one number stay in the file's order, and the last is the one found, as the old list had it
	std::stable_sort(shapes_by_number.begin(), shapes_by_number.end(), Numbered_Before);

	for (LIF<Object_Chunk *> ol(&objlist); !ol.done(); ol.next())
	{
		Object_Header_Chunk * object_header = ol()->get_header();

		// Only an object number too big for the object list is refused. A negative one is allowed: the original tools
		// could leave -1 on an object that had no number yet, and build_object_array leaves those out of its list.
		Shape_Chunk * const shape = object_header ? Shape_Numbered(shapes_by_number, object_header->shape_id_no) : 0;

		if (!object_header || ol()->object_data.index_num > Object_Chunk::Max_Index_Num || !shape)
		{
			RefuseTheLevelFor(this, "an object (RBOBJECT)", 0,
				"has no header, a number past the most an object may have (Max_Index_Num), or a shape number no shape in the file has");
			return;
		}

		// a module's box with an axis the wrong way round, as inteng's save writes after turning a module, is read the right way round first (put_box_right_way_round)
		if (ol()->lookup_single_child ("MODULEDT"))
		{
			shape->put_box_right_way_round();
		}

		if (ol()->lookup_single_child ("MODULEDT") && !shape->points_fit_box())
		{
			LogErrorStringC(shape->box_refusal_line(object_header->shape_id_no).c_str());   // the level's log says why (it was silent)
			error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;
			return;
		}

		// no object has a shape yet, so each joins its shape's list without a walk of the list (chunk_object.cpp)
		ol()->assoc_with_shape_first_time(shape);
	}

	// Each section of a hierarchy names its object, and finds it in this list, sorted by name once, while the chunks finish loading
	// (find_object_while_loading): walking the file's whole list for each section, N sections took N x N steps. The file holds the
	// list only for as long as its chunks finish loading, and lets it go however that ends, so it's never asked for once it's gone.
	// (Added 2026-12-06 for the AvP port.)
	Objects_By_Name const objects_by_name (objlist);

	struct Held
	{
		File_Chunk & file;

		Held (File_Chunk & holder, Objects_By_Name const & list) : file (holder)
		{
			file.objects_by_name_while_loading = &list;
		}

		~Held ()
		{
			file.objects_by_name_while_loading = 0;
		}
	};

	Held const held (*this, objects_by_name);

	Chunk_With_Children::post_input_processing();

	// Last, because this relies on what the chunks above have just checked for themselves
	if (!error_code)
	{
		List<Chunk *> hierarchies;
		lookup_child ("OBJCHIER",hierarchies);

		for (LIF<Chunk *> hierarchy(&hierarchies); !hierarchy.done(); hierarchy.next())
		{
			if (!((Object_Hierarchy_Chunk *)hierarchy())->can_be_built())
			{
				RefuseTheLevelFor(this, "a hierarchy (OBJCHIER)", 0, "can't be built: it holds other than one section, a sequence in that section has no header, or the section isn't whole");
				return;
			}
		}
	}
}


// File_Chunk::update_file: writes the file again under its own name, the shapes and objects marked deleted left out; false with no name.
BOOL File_Chunk::update_file()
{
	if (!filename) return FALSE;

	// a copy, because write_file frees filename before it uses its argument; a level path can be 259 characters
	std::string tempname (filename);

	List<Shape_Chunk *> slist;
	list_shapes(&slist);
	List<Object_Chunk *> olist;
	list_objects(&olist);

	for (LIF<Shape_Chunk *> sli(&slist); !sli.done(); sli.next())
	{
		if (sli()->deleted)
		{
			delete sli();
		}
	}

	for (LIF<Object_Chunk *> oli(&olist); !oli.done(); oli.next())
	{
		if (oli()->deleted)
		{
			delete oli();
		}
	}

	return(write_file(tempname.c_str()));

}

// File_Chunk::list_objects: every object chunk of the file, into the list given (emptied first).
void File_Chunk::list_objects(List<Object_Chunk *> * pList)
{
	Chunk * child_ptr = children;

	while (pList->size())
		pList->delete_first_entry();

	if (children)
	{
		while (child_ptr != NULL) 
		{
			if (strncmp ("RBOBJECT", child_ptr->identifier, 8) == 0)
			{
				assert (!child_ptr->r_u_miscellaneous());
				pList->add_entry((Object_Chunk *)child_ptr);
			}
			child_ptr = child_ptr->next;
		}
	}
}

// File_Chunk::list_shapes: every shape chunk.
void File_Chunk::list_shapes(List<Shape_Chunk *> * pList)
{
	Chunk * child_ptr = children;

	while (pList->size())
		pList->delete_first_entry();

	if (children)
	{
		while (child_ptr != NULL)
		{
			if (strncmp ("REBSHAPE", child_ptr->identifier, 8) == 0)
			{
				assert (!child_ptr->r_u_miscellaneous());
				pList->add_entry((Shape_Chunk *)child_ptr);
			}
			child_ptr = child_ptr->next;
		}
	}
}

// File_Chunk::list_dummy_objects: every stand-in object chunk.
void File_Chunk::list_dummy_objects(List<Dummy_Object_Chunk *> * pList)
{
	Chunk * child_ptr = children;
	
	while (pList->size())
	{
		pList->delete_first_entry();
	}

	if (children)
	{
		while (child_ptr != NULL)
		{
			if (strncmp ("DUMMYOBJ", child_ptr->identifier, 8) == 0)
			{
				assert (!child_ptr->r_u_miscellaneous());
				pList->add_entry((Dummy_Object_Chunk *)child_ptr);
			}
			child_ptr = child_ptr->next;
		}
	}
}

// File_Chunk::get_env_data: the file's level environment, or none.
Environment_Data_Chunk * File_Chunk::get_env_data()
{
	List<Environment_Data_Chunk *> e_list;
	Chunk * child_ptr = children;

	if (children)
	{
		while (child_ptr != NULL)
		{
			if (strncmp ("REBENVDT", child_ptr->identifier, 8) == 0)
			{
				assert (!child_ptr->r_u_miscellaneous());
				e_list.add_entry((Environment_Data_Chunk *)child_ptr);
			}
			child_ptr = child_ptr->next;
		}
	}

	// A level should hold one, and all 93 of the game's own files do, but a file can hold more: the first is used, the one
	// lookup_single_child (chunk.cpp) gives, and a Debug build doesn't stop over it. An assert is for a mistake in the code, never for
	// what a file holds.
	if (e_list.size())
		return e_list.first_entry();
	return 0;
}

// File_Chunk::build_object_array: a list of the file's objects by their number.
void File_Chunk::build_object_array()
{
	List<Object_Chunk*> oblist;
	list_objects(&oblist);

	if (object_array)
	{
		DeallocateMem(object_array);
		object_array=0;
	}
	object_array_size=0;

	LIF<Object_Chunk*> oblif(&oblist);

	// find the highest object index. The numbers come from the level file, and a huge one would make the size sum below
	// wrap round to a tiny list, which the loop after it would then write far past. See index_num_is_valid.
	for (oblif.restart();!oblif.done();oblif.next())
	{
		if(oblif()->index_num_is_valid())
		{
			object_array_size=max(object_array_size,oblif()->object_data.index_num+1);
		}
	}

	if (object_array_size<=0) return;

	object_array = (Object_Chunk**) AllocArrayMem(object_array_size,sizeof(Object_Chunk*));
	for(int i=0;i<object_array_size;i++)
	{
		object_array[i]=0;
	}

	//now fill in object array

	for(oblif.restart();!oblif.done();oblif.next())
	{
		if(oblif()->index_num_is_valid())
		{
			object_array[oblif()->object_data.index_num]=oblif();
		}
	}
}

// File_Chunk::get_object_by_index: the object of this number, or none for a number that is not one.
Object_Chunk* File_Chunk::get_object_by_index(int index)
{
	if (!object_array) build_object_array();
	if (index<0 || index>=object_array_size)return 0;
	return object_array[index];
}

/////////////////////////////////////////

// Class GodFather_Chunk functions

/*
Children for GodFather_Chunk :
"REBSHAPE"		Shape_Chunk
"RSPRITES"		AllSprites_Chunk
"RBOBJECT"		Object_Chunk
"RIFVERIN"		RIF_Version_Num_Chunk
"REBENVDT"		Environment_Data_Chunk
"REBENUMS"		Enum_Chunk
"OBJCHIER"		Object_Hierarchy_Chunk
"OBHALTSH"		Object_Hierarchy_Alternate_Shape_Set_Chunk

*/

// GodFather_Chunk::GodFather_Chunk: reads the chunks of a file held in memory, each one checked to fit, and refuses the file at the first
// that does not.
GodFather_Chunk::GodFather_Chunk(char * buffer, size_t size)
: Chunk_With_Children (NULL, "REBINFF2")
{
	Parent_File = this;

	char * buffer_ptr = buffer;

	// The start of the first chunk

	while ((buffer_ptr-buffer)< ((signed)size-12) && !error_code) 
	{
		if (!ChildChunkFits(buffer_ptr, buffer, ((signed)size-12))) 
		{
			RefuseChildChunk("REBINFF2", buffer_ptr);
			break;
		}

		DynCreate(buffer_ptr);
		buffer_ptr += *(int *)(buffer_ptr + 8);
	}
}

/////////////////////////////////////////

// Class RIF_Version_Num_Chunk functions

// The version chunk's reader: made only from at least 4 bytes.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("RIFVERIN",RIF_Version_Num_Chunk,4)

void RIF_Version_Num_Chunk::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = file_version_no;
}

/////////////////////////////////////////

// Class RIF_Name_Chunk functions
RIF_IMPLEMENT_DYNCREATE("RIFFNAME",RIF_Name_Chunk)

RIF_Name_Chunk::RIF_Name_Chunk (Chunk_With_Children * parent, const char * rname)
: Chunk (parent, "RIFFNAME")
{
	rif_name = new char [strlen(rname)+1];
	strcpy (rif_name, rname);
}

// RIF_Name_Chunk::RIF_Name_Chunk: the name read from the chunk's own bytes (CopyNameFromChunk); a name with no end refuses the file.
RIF_Name_Chunk::RIF_Name_Chunk (Chunk_With_Children * parent, const char * rdata, size_t const chunk_bytes)
: Chunk (parent, "RIFFNAME")
{
	rif_name = CopyNameFromChunk(rdata, chunk_bytes, rdata);
}

// RIF_Name_Chunk::~RIF_Name_Chunk: lets the name go.
RIF_Name_Chunk::~RIF_Name_Chunk ()
{
	delete[] rif_name;
}


// RIF_Name_Chunk::fill_data_block: writes its heading and the name.
void RIF_Name_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	memcpy (data_start, rif_name, strlen(rif_name) + 1);
}
