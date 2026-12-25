// Chunk library

// AvP port by Barry Duncan.
// Modified 2026-12-06 for the AvP port:
//   the friend RIF_File_Chunk is gone with its class (mishchnk.cpp)
//   added StepInChunk and StepPastName, which step through a chunk by a size read from the file or past a name the way a level file keeps it,
//   and never past the chunk's end; CHUNK_EXTRACT_STRING uses StepPastName
//   added NameBytesInChunk and FillNameInChunk: a name a chunk writes takes the bytes its size step counted, all of them written, and
//   CHUNK_FILL_STRING copies a name by its measured length with FillNameInChunk, no longer with strcpy
// Modified 2026-11-03 for the AvP port:
//   removed a group of helper macros that nothing used
//   added ChildChunkFits, which checks that a child chunk's size from the file can be real
//   added CountFitsChunk and NameLengthInChunk, which check a count and a name from the file against the room left in a chunk
//   added ReadListCount, which reads a list's count and measures it against its chunk
//   added CountIfItFits and BytesLeftAfter, for a count that has to be checked before a chunk's body runs
//   added CopyNameFromChunk and CopyOptionalNameFromChunk, so that a name is only read as far as the end of its chunk
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   added the "holding at least" registrations, so that a kind of chunk that always reads a fixed set of fields is never made from a chunk too small to hold them
//   added the "only one" registration, so that a second chunk of a kind its parent holds only one of (a shape's lists) is kept as plain bytes,
//   and the level is refused (2026-12-06)
//   removed CHUNK_EXTRACT_ARRAY, which sized a list from a count in the file with no check: only code in a comment used it
//   added CheckPlace, which refuses a level that gives a place farther than 2^24 millimetres from its middle
//   added CheckRadius, which refuses a shape's radius that isn't a real number from 0 to 2^24
//   CheckRadius and TurnPartFits ask real_numbers.h whether a number is real, so the game has one rule for it
//   added CheckTurn, which refuses a turn with a part that isn't a real number from -2 to 2
//   added SetAsideForTheLevel, which holds the memory one level's counts make the loader set aside to 64 MB in all (2026-12-06)
//   added RIF_IMPLEMENT_DYNCREATE_MADE_BY, the registration for a kind of chunk that has its own function to make it (2026-12-06)
//   a chunk with children keeps its last child, so a new one joins in one step, and added MostChunksInALevel, the most chunks one
//   file may make (2026-12-06)
//   added first_child_named_remembered, which walks a chunk's children once for each name it's asked for, until a child joins or
//   leaves (2026-12-06)
//   the most chunks one file may make is 524,288, now that the loader looks for a chunk's kin once for each parent or file, not once for
//   each chunk (2026-12-06)
//   added MostShapeCopyBytesForALevel and CheckShapeCopyBytes, which refuse a file whose shapes, copied once for each object that uses
//   them, would take more memory than one level may have (2026-12-06)
//   added ReportFixedValue, which writes to the log a value the reader put inside what's safe, and where it was
//   added FixPlace, which puts a place past the bound it's given at it, along each axis, and says so (a level's light)
//   added FixTurn, which puts a turn's parts where they're safe, and makes one of next to no length no turn (a particle
//   generator's turn)
//   added FixRealNumberWithin, the one rule for putting a float a level gives where it's safe (a turn's parts, a texture
//   corner's u and v)
//   added FixSoundRange, which puts a sound's range past FarthestPlace there, and says so, in place of CheckSoundRange, which
//   refused the level (2026-12-12)
//   added ReportLeftOut, which writes to the log a piece of a level left out as the level loads, and where it was (2026-12-12)
//   added ReportRepaired, which writes to the log a piece of a level the loader repaired as the level loads (2026-12-12)
//   a name with no end inside its chunk says so in the log as the level is refused (RefuseNameWithNoEnd): it said nothing (2026-12-12)
//   added MostHeldLinesPerLevel: a level writes that many lines of values held, and then says how many more there were; and
//   MostLeftOutLinesPerLevel, the same for pieces left out or repaired, counted apart so the values held never keep them from the
//   log (2026-12-12)
//   added PiecesLeftOutOrRepaired, how many pieces a file's load left out or repaired, for the level editor (2026-12-12)
//   every check here that refuses a level says why in its log, and where (RefuseTheLevelFor, RefuseChildChunk, RefusePlace): a level
//   refused by them gave no reason anywhere (2026-12-12)

#ifndef _chunk_hpp
#define _chunk_hpp

	#include <string.h>
	#include <type_traits>
	#include <math.h>
	#include "real_numbers.h"
	#include "3dc.h"
	#include "mem3dc.h" // for debug new and delete
	#include "inline.h"

#if SupportModules
	#include "module.h"
#endif
	#include "list_tem.hpp"

#if objedit || sprite_edit || ANIMEXP
#include "stdafx.h"
#include "list_tem.hpp"
#endif

#if shpedit
#include "stdafx.h"
#include "list_tem.hpp"
#endif

#define CHUNK_FAILED_ON_LOAD -1
#define CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED -2
#define CHUNK_FAILED_ON_WRITE -3
#define CHECK_FAILED_NOT_OPEN -4


#define GENERAL_FLAG_LOCKED 0x0000001

// Non class functions ( only one as yet )

// The function will return a list of file pointers
// for the starting position of each chunk within a chunk
// File pointers are offset from the start of the file.

// we start at the header of the chunk we are in
// so that we can stop at the end of the chunk


// Structures for interfacing with the outside application
// these are going to be basically very C-ee so that C
// functions can also read them



// The basic chunk class structure is as follows
//
//											Base_Chunk
//											|				|
//		Chunk_With_Children				Data Chunks
// 			|
// 	File_Chunk
//

// Most chunk classes are either derived from the Chunk
// class or the Chunk_With_Children class.

// A chunk with data is derived from the Chunk class as follows

//	class Sample_Data_Chunk : public Chunk
//	{
// 	public:
//
//	// Constructors are placed either here or may be private
//	// The constructors for most shape data chunks are private
//	// as only the Shape_Chunk can call them.  This is because
//	// the shape chunk deals with the data.
//	//
//	// Any constuctor should initialise class chunk with the
//	// correct identifier for the current chunk.
//	//
//	// There are normally two constructors - one for constructing
//	// from interface data one for constructing from raw data.
//	//
//	// A destructor can also be placed here or may not be needed
//	//
//	// Any variables that are made available for the user should also
//	// be placed here.
//	//
//	// The next three functions are vital for the io functions
//	//
//	virtual BOOL output_chunk (HANDLE &hand);
//	// This function will write the chunk data to the file specified
//	// by the windows file handle - hand.
//	//
//	virtual size_t size_chunk ();
//	// This function will return the size of the chunk (including the header).
//	// IT MUST SET the variable chunk_size to the size it returns
//	//
//	virtual fill_data_block (char * data_start);
//	// This function will fill a data block with data.  The data will be
//	// the same as the file data.  The data is assumed to be pre-allocated
//	// with the size given by the size_chunk function.
//	//
//	}

// A chunk with children is derived from the Chunk_With_Children class
// as follows
//
//	class Sample_Chunk_With_Children : public Chunk
//	{
//	public:
//
//	// Constructors may be used to construct child chunks from
//	// interface data. A parsing constructor should be used for
//	// constructing from raw data (look at Shape_Chunk).
//	//
//	// Any constructor should initialise class Chunk_With_Children with
//	// the correct identifier for the current chunk.
//	//
//	// The Destructor does not need to destroy child chunks as the
//	// Chunk_With_Children destructor will automatically do this.
//	//
//	// The three functions (size_chunk, output_chunk and fill_data_block)
//	// are not needed as Chunk_With_Children can deal with these - but may
//	// be put in.
//	//
//	}

//
//


// A chunk can be marked as locked, and as updated, but only in memory. Marking a chunk as locked inside a level file on disk was for several people
// editing one level at a time, in the tools the game was made with, and it's gone: see REMOVED-CODE.md.



///////////////////////////////////////////////

// Chunk: one chunk of a level file: its 8-letter name, its size and its place among its parent's children (see above).
class Chunk
{
public:

	//destructor
	virtual ~Chunk ();

	// constructors
	Chunk (class Chunk_With_Children * parent, const char * ident);

	virtual size_t size_chunk () = 0;   // how many bytes it takes written, heading included

	virtual BOOL output_chunk (HANDLE &);   // writes it to a file

	virtual void fill_data_block (char * data_start) = 0;   // writes its bytes into a block of size_chunk bytes

	// this function is virtual, but will probably not be used elsewhere
	virtual char * make_data_block_from_chunk ();


	// Selective output functions, these are similar to the normal ones
	// and will normally call the equivalents.
	// special chunks will have there own functions which will only respond
	// if they have a flag set

	virtual char * make_data_block_for_process();   // its bytes in a new block, for the selective output

	virtual size_t size_chunk_for_process();   // its size for that

	virtual void fill_data_block_for_process(char * data_start);   // its bytes for that

	// these functions are virtual, but will only be used sparingly

	virtual void prepare_for_output()   // gets ready to be written
	{}

	virtual void post_input_processing()   // finishes once the whole file is read
	{}

	const char * identifier;

	int error_code;

	// How many times the level was refused while this file was read (RefuseTheLevel, chunk.cpp). Like error_code, it's kept on the file's
	// outermost chunk, and every other chunk's stays 0. (Added 2026-12-06 for the AvP port.)
	unsigned long refusals;

	// this allows chunks with children to trap miscellaneous chunks
	// that shouldn't be miscellaneous !!!
	virtual BOOL r_u_miscellaneous()
	{ return FALSE; }

	static void Register(const char* idChunk,const char* idParent ,Chunk * (* pfnCreate) (Chunk_With_Children* parent,const char* data) );   // adds a reader for DynCreate (chunk.cpp)

private:

	// copy - private to stop chunks
	// from being copied
	Chunk (const Chunk &);
	// ditto
	void operator=(const Chunk &);

	// pointers to siblings

	friend class Chunk_With_Children;
	friend class Sprite_Header_Chunk; // sprite updating needs to scan through all child chunks
	friend class File_Chunk;
	friend class Shape_Chunk;

	Chunk * next;
	Chunk * previous;

	// identifier store

	char identifier_store[9];

protected:

	size_t chunk_size;

	// pointer to parent
	class Chunk_With_Children * parent;

public :

	class Chunk_With_Children * GetRootChunk(void);   // the outermost chunk this one is inside: the file
	class Chunk_With_Children const * GetRootChunk(void) const;

};


///////////////////////////////////////////////

// Miscellaneous_Chunk: a chunk kept as its plain bytes: one no reader knows, or one refused (see Chunk_With_Children).
class Miscellaneous_Chunk : public Chunk
{
public:

	// Keeps a chunk of a kind no reader knows as plain bytes, its name and its data, so it is written back as it was.
	Miscellaneous_Chunk (Chunk_With_Children * parent, const char * identifier,
									 const char * _data, size_t _data_size);


	virtual ~Miscellaneous_Chunk ();   // lets its copy go

	virtual size_t size_chunk ()   // its bytes and its heading
	{
		return (chunk_size = (data_size + 12));
	}

	virtual void fill_data_block (char * data_start);   // writes them back as they were

	const size_t data_size;
	const char * const data;

	// this allows chunks with children to trap miscellaneous chunks
	// that shouldn't be miscellaneous !!!
	virtual BOOL r_u_miscellaneous()
	{ return TRUE; }

private:

	char * data_store;

};


///////////////////////////////////////////////

// Chunk_With_Children: a chunk that holds other chunks: its children, kept as a list in the file's order.
class Chunk_With_Children : public Chunk
{

public:

	virtual ~Chunk_With_Children();   // lets go of every child chunk

	Chunk_With_Children (Chunk_With_Children * parent, const char * identifier)   // one with no children yet
		: Chunk (parent, identifier), children (NULL), last_child (NULL), set_aside_for_the_level (0), chunks_made_for_the_level (0),
		  remembered (0) {}

	virtual size_t size_chunk ();   // its heading and every child

	virtual BOOL output_chunk (HANDLE &);   // writes its heading, then each child

	virtual void fill_data_block (char * data_start);   // the same into a block

	virtual void prepare_for_output();   // each child's

	virtual void post_input_processing();   // each child's

	// look for child chunk(s)
	#ifndef RIFF_OPTIMIZE // define this to get compiler errors where you are calling the old slow functions
	List<Chunk *> lookup_child (const char *) const;   // every child of a name
	#endif
	void lookup_child (const char *,List<Chunk*>&) const;   // the same into a list given
	Chunk* lookup_single_child(const char*) const;   // the first child of a name, or 0

	// Finds the first child of this name, and gives it back only if it really is the kind asked for. A chunk of a known name isn't
	// always made as its kind: one too small for what its kind reads, or one more than 64 chunks deep in the file, is kept as plain
	// bytes (a Miscellaneous_Chunk), still under its name, and the level is refused, but only once every chunk is made. Code that
	// runs while chunks are still being made can't wait for that, and plain bytes read as a kind are read past their end, so it asks
	// for the kind. Gives back 0 when there's no child of that name, or when there is one but it isn't of the kind; in the second
	// case it also sets *named_but_not_of_kind, when given, so the caller can refuse the level. (Added 2026-12-05 for the AvP port.)
	template <class Kind> Kind * lookup_single_child_of_kind (const char * class_ident, bool * named_but_not_of_kind = 0) const
	{
		Chunk * const named = first_child_named (class_ident);
		Kind * const of_kind = dynamic_cast<Kind *> (named);

		if (named_but_not_of_kind)
		{
			*named_but_not_of_kind = (named != 0 && of_kind == 0);
		}

		return of_kind;
	}

	// The first child of this name, whatever it was made as, plain bytes too. (Added 2026-12-05 for the AvP port.)
	Chunk * first_child_named (const char *) const;

	// The same answer as first_child_named, but the list is walked only the first time a name is asked for: the answer is kept, and
	// forgotten when a child joins or leaves the list (Chunk's constructor and destructor). For a question each of many children asks
	// their parent: walking the whole list for each, N children took N x N steps. (Added 2026-12-06 for the AvP port.)
	Chunk * first_child_named_remembered (const char *) const;
	unsigned count_children(char const *) const;   // how many children have a name

	// Selective output functions, these are similar to the normal ones
	// and will normally call the equivalents.
	// special chunks will have there own functions which will only respond
	// if they have a flag set

	virtual size_t size_chunk_for_process();   // its size for the selective output

	virtual void fill_data_block_for_process(char * data_start);   // its bytes for that


	Chunk* DynCreate(const char* data);   // makes one child from its bytes (chunk.cpp)

protected:

	friend class Chunk;
	friend class File_Chunk;

	// points to a doubly linked list
	Chunk * children;

	// The last chunk on that list, or none when it's empty, so a new child joins the end in one step (Chunk's constructor), and
	// ~Chunk keeps it right. Only chunk.cpp changes the list. (Added 2026-12-06 for the AvP port.)
	Chunk * last_child;

private:

	// What has been set aside so far for the level whose outermost chunk this is (SetAsideForTheLevel, below). Only the outermost
	// chunk's count is used. (Added 2026-12-06 for the AvP port.)
	long long set_aside_for_the_level;

	// How many chunks have been made for the level whose outermost chunk this is (DynCreate, and MostChunksInALevel, below). Only the
	// outermost chunk's count is used. (Added 2026-12-06 for the AvP port.)
	int chunks_made_for_the_level;

	// What first_child_named_remembered has found so far, or none (chunk.cpp). Forgotten when a child joins or leaves.
	// (Added 2026-12-06 for the AvP port.)
	mutable struct Remembered_Children * remembered;

	void forget_remembered_children ();   // forgets what first_child_named_remembered found

	friend bool SetAsideForTheLevel(Chunk_With_Children * where, long long bytes, char const * what);

};

/////////////////////////////////////////////
// the file chunk being loaded, for the loaders' error codes

// Parent_File: the file chunk being read now (File_Chunk and GodFather_Chunk set it).
extern Chunk * Parent_File;

// THE LOADING RULE (since 2026-11-14): a value a level gives that's outside what's safe is put inside it at the reader, before anything
// uses it, and the map loads. Each such fix goes to the game's log, which the level's own log gathers (level_log.h), so whoever made
// the level can see it: the field, where it is in the level, the value it had and the one it has now.
//
// Where it is: File_Chunk sets Level_Being_Read to the level's bytes while it reads them (the level after its 12-byte heading, unpacked
// if the file was packed), and Level_Being_Read_Bytes to how many there are, and puts both back to 0 when it's done. A place is then
// given as the byte of the level it's at, counted from the level's start, heading included. A chunk read on its own (as tests make
// them) has no level around it, so its place is said to be unknown.
extern const char * Level_Being_Read;
extern size_t Level_Being_Read_Bytes;   // and how many bytes they are

// Writes one fix to the log. what names the field in plain words (the editor's own, never anything from the level); at is where the
// field's bytes are in the level being read, or 0 for a value held as the level is set up, which has no place in the file (level_scale.h).
void ReportFixedValue(const char * what, const void * at, double was, double now);

// Writes to the log a piece of the level that is left out, as the level loads without it. what names the piece in plain words
// (the code's own, never anything from the level); at is where its bytes are in the level being read, as for ReportFixedValue; and why
// says what is wrong with it and what the game does in its place. (Added 2026-12-12 for the AvP port.)
void ReportLeftOut(const char * what, const void * at, const char * why);

// Writes to the log a piece of the level the loader repaired, as the level loads with it: "level file: " and what, which says
// in plain words what was wrong and what it is now (the code's own words, with numbers, never text from the level). (Added 2026-12-12
// for the AvP port.)
void ReportRepaired(const char * what);

// Refuses the level being read, and says why in its log, through RefuseTheLevel (below): "level file: " what, then ", at byte N of the
// level" when at is in the level being read, then why, then ", so the level is refused". what names the piece and why says what is
// wrong with it, both in plain words: the code's own, never text from the level, and never what a level past the limit would do.
// where is one of the file's chunks, or 0 for the file being read (Parent_File). Every check that refuses a level goes through this or
// RefuseTheLevel, so no level is refused without a reason in its log. (Added 2026-12-12 for the AvP port.)
void RefuseTheLevelFor(Chunk * where, const char * what, const void * at, const char * why);

// A chunk inside another that doesn't fit in it (ChildChunkFits, below): the level is refused, and its log says so, with where the
// chunk starts. parent_id is the outer chunk's kind, from the code that reads it. (Added 2026-12-12 for the AvP port.)
void RefuseChildChunk(const char * parent_id, const void * at);

// A place farther out than FarthestPlace (CheckPlace, below): the level is refused, and its log gives the place's three numbers.
// (Added 2026-12-12 for the AvP port.)
void RefusePlace(long long x, long long y, long long z);

// The most lines one level writes in its log with ReportFixedValue, one for each value held. A level can hold many values: a
// community map, LabsB.RIF, wrote 24,244 such lines each time it loaded, and a file made to could write one for every value it gives,
// each line going to disk as it's written (logString.cpp). Past this, the rest are counted and not written: one line says so, and when
// the level's file is let go (Chunk::~Chunk) one more says how many there were in all. The count starts again with each file made (a
// chunk with no parent). The bound was chosen 2026-12-12, the same as MostRefusalLinesPerFile. (Added 2026-12-12
// for the AvP port.)
static int const MostHeldLinesPerLevel = 20;

// The most lines one level writes with ReportLeftOut and ReportRepaired, one for each piece left out or repaired. They're counted
// apart from the values held, so a level's many values held never keep them from its log: what a level loads without, or with
// repaired, is said there. With one count for both, three community maps (BreakoutB, NostromoB and SUBWAY2 Crash Site) wrote 20
// lines of values held first, and no line of what was repaired or left out (measured 2026-12-12). Past this, as above: one line says
// so, and one more, as the file is let go, how many there were in all. With both counts a level writes at most 40 of these lines,
// one more for each count that's passed, and one more for each as its file is let go: 44 in all. The bound was chosen 2026-12-12,
// so that what a level is loaded without is always in its log. (Added 2026-12-12 for the AvP port.)
static int const MostLeftOutLinesPerLevel = 20;

// How many pieces the load of file left out or repaired (ReportLeftOut, ReportRepaired), all of them, the ones the log didn't write
// too. It's counted for the file made last (a chunk with no parent, Chunk::Chunk), so it's 0 for any other, and 0 once another file is
// made. The level editor asks it right after its own load of a level: a level the game repaired can't be paired with its file's bytes
// one for one, and the editor then holds the level as the game made it (level_file.cpp in AVP_OpenInteng). Nothing here changes a
// count. (Added 2026-12-12 for the AvP port.)
unsigned long PiecesLeftOutOrRepaired(Chunk const * file);

// A chunk's children sit one after another inside it. Each child starts with a 12-byte header, an 8-byte name and then
// its own size, and that size counts the header. All of this comes from the file, so before a child is used the
// loaders ask this function whether it can be real: there must be room left for a header, the size must at least hold
// the header, and the child must end inside its parent. A size below 12 would make the loaders walk backwards or spin
// on the same spot, and would hand the child a "size minus 12" that wraps round to about 4 GB.
// child is where the child starts, start is where the parent's data starts, total is the size of the parent's data.
inline bool ChildChunkFits(char const * child, char const * start, signed int total)
{
	signed int const bytes_left = total - (signed int)(child - start);

	if (bytes_left < 12)
	{
		return false;
	}

	signed int const child_size = *(int const *)(child + 8);

	return child_size >= 12 && child_size <= bytes_left;
}

// Is there room in bytes_left for count items of item_bytes each? A count comes from the file, so it can be negative, and it can be so big
// that the sum wraps round in a 32-bit number and looks small. A negative count is refused, and this sum is done in numbers wide enough
// not to wrap. Ask this before making a list of that size: asking for too much memory ends the game, and a chunk's own size can't be
// too big for the file it came from.
inline bool CountFitsChunk(int count, size_t item_bytes, size_t bytes_left)
{
	return count >= 0 && (unsigned long long) count * item_bytes <= bytes_left;
}

// How many bytes are left of size once used have gone, and never less than none.
inline size_t BytesLeftAfter(size_t size, size_t used)
{
	return (size > used) ? size - used : 0;
}

// Gives back a count from the file if it fits in what's left of its chunk. If it doesn't, the level is refused, and this gives back 0, so the chunk goes
// on with an empty list. A real count always fits, because the items it counts are in the chunk.
// at is where the count's bytes are in the level, for the log's line, or 0. (at added 2026-12-12 for the AvP port.)
inline int CountIfItFits(int count, size_t item_bytes, size_t bytes_left, const void * at = 0)
{
	if (!CountFitsChunk(count, item_bytes, bytes_left))
	{
		RefuseTheLevelFor(0, "a list's count", at, "is below 0, or more than what's left of its chunk holds");
		return 0;
	}

	return count;
}

// Reads a list's count from the file, and steps past it. A count sizes a list, so it's measured against what's left of the chunk before anything is
// made: asking for more memory than there is ends the game, and a count too big reads past the end. start is where the reading began, size
// how many bytes it can use, and data where the count is. If the count is wrong, the level is refused, and this gives back 0, so the chunk goes on with an
// empty list. A real count always fits, because the items it counts are in the chunk, so no level that's whole can be refused by this.
inline int ReadListCount(char const * start, char const * & data, size_t size, size_t item_bytes)
{
	size_t const used = data - start;

	if (used + sizeof(int) > size)
	{
		RefuseTheLevelFor(0, "a list's count", data, "runs past the end of its chunk");
		return 0;
	}

	char const * const count_at = data;
	int const count = *(int *)data;
	data += sizeof(int);

	return CountIfItFits(count, item_bytes, size - used - sizeof(int), count_at);
}

// Reads one number, or anything else of a fixed size, from a level file's chunk, and moves data on past it. start and size are the chunk's own. This is for what comes after a name or a
// list: how far along those end depends on the file, so nobody can say in advance that there's room left. If there isn't, the file is refused, and the answer is a zero, so the code after
// this needs no special case.
template <class Type>
inline Type ReadFromChunk(char const * start, size_t size, char const * & data)
{
	size_t const used = (size_t)(data - start);

	if (used > size || size - used < sizeof(Type))
	{
		RefuseTheLevelFor(0, "a number", data, "runs past the end of its chunk");
		return Type();
	}

	Type const value = *(Type const *)data;
	data += sizeof(Type);

	return value;
}

// How long is the name that starts here? A name in a level file ends at a zero byte, and strlen reads until it finds one, so a name with no
// zero byte would run off the end of the chunk. This only looks at the bytes_left bytes it's given, and says -1 if there's no zero in them.
inline int NameLengthInChunk(char const * name, size_t bytes_left)
{
	char const * const zero = (char const *) memchr(name, 0, bytes_left);

	return zero ? (int)(zero - name) : -1;
}

// Copies a name out of a level file's chunk, into a new list that the caller gives back with delete[]. start and size are the chunk's own: where its data begins
// and how many bytes it holds. name is where in it the name begins. A name ends at a zero byte, and this only looks for one inside the chunk, so it never goes on
// into whatever comes after. If there isn't one, the file is refused, and the name comes back empty, so the code after this needs no special case. length, if it's
// asked for, gets how long the name is, not counting its zero byte.
//
// A refused name says so in the level's log, with where it begins (RefuseNameWithNoEnd, chunk.cpp). It said nothing, so a level refused
// for a name gave no reason anywhere. (Changed 2026-12-12 for the AvP port.)
void RefuseNameWithNoEnd(const void * at);

// CopyNameFromChunk: see above.
inline char * CopyNameFromChunk(char const * start, size_t size, char const * name, size_t * length = 0)
{
	size_t const used = (size_t)(name - start);
	int const found = NameLengthInChunk(name, used < size ? size - used : 0);

	if (found < 0)
	{
		RefuseNameWithNoEnd(name);
	}

	size_t const bytes = found < 0 ? 0 : (size_t)found;
	char * const copy = new char[bytes + 1];

	memcpy(copy, name, bytes);
	copy[bytes] = 0;

	if (length)
	{
		*length = bytes;
	}

	return copy;
}

// The same, for a name a chunk can do without: an empty one, or none because the chunk has ended, gives back no list at all. Letters with no zero byte after them are
// still refused, because that's not a name left out.
inline char * CopyOptionalNameFromChunk(char const * start, size_t size, char const * name, size_t * length = 0)
{
	if (length)
	{
		*length = 0;
	}

	if ((size_t)(name - start) >= size)
	{
		return 0;
	}

	size_t bytes = 0;
	char * const copy = CopyNameFromChunk(start, size, name, &bytes);

	if (length)
	{
		*length = bytes;
	}

	if (bytes == 0)
	{
		delete[] copy;
		return 0;
	}

	return copy;
}

// Steps data on by bytes, inside a level file's chunk, and never past its end: a step that would go past it stops data at the end instead. C++ lets
// a pointer go no further than just past the end of what it points into, even one that is never read, so every step by a number the file had a say
// in (a name's length, or the size of something read from it) goes through this or StepPastName. Whatever reads next then finds no room left
// there, as it would have past the end. start and size are the chunk's own: where its data begins and how many bytes it holds. (Added 2026-12-06
// for the AvP port.)
inline void StepInChunk(char const * start, size_t size, char const * & data, size_t bytes)
{
	size_t const used = (size_t)(data - start);

	data = (used <= size && bytes <= size - used) ? data + bytes : start + size;
}

// Steps data past a name CopyNameFromChunk has just read there, length its letters as it gave them: a level file keeps a name as its letters, its
// zero byte, and up to 3 bytes more, to bring it to a multiple of 4. A name that ends in the chunk's last bytes, or has no zero byte in it, stops
// data at the chunk's end (StepInChunk). (Added 2026-12-06 for the AvP port.)
inline void StepPastName(char const * start, size_t size, char const * & data, size_t length)
{
	StepInChunk(start, size, data, (length + 4) & ~(size_t)3);
}

// How many bytes a name takes in a chunk the game writes, the way a level file keeps it: its letters, its zero byte, and up to 3 more
// zeros to bring it to a multiple of 4. No name takes 4 bytes, all zero, as an empty one does: the reader takes both for no name
// (CopyOptionalNameFromChunk). A chunk's size step (size_chunk) counts its name with this, and FillNameInChunk writes exactly this
// many bytes, so the two can't disagree. (Added 2026-12-06 for the AvP port.)
inline size_t NameBytesInChunk(char const * name)
{
	return ((name ? strlen(name) : 0) + 4) & ~(size_t)3;
}

// Writes a name into the block of a chunk being written, and steps data past it: NameBytesInChunk(name) bytes, the room the chunk's
// size step counted for it. The letters are copied by their measured length, and every byte after them in that room is written as
// 0, so a written file holds no byte the game didn't mean to write. (Added 2026-12-06 for the AvP port: CHUNK_FILL_STRING copied
// with strcpy, which copies up to whatever zero byte it finds, and wrote only the first byte after the letters.)
inline void FillNameInChunk(char * & data, char const * name)
{
	size_t const letters = name ? strlen(name) : 0;
	size_t const bytes = NameBytesInChunk(name);

	if (letters > 0)
	{
		memcpy(data, name, letters);
	}

	memset(data + letters, 0, bytes - letters);
	data += bytes;
}

// The farthest a place in a level can be from the level's middle, along each of x, y and z: 2^24 millimetres, about 16.8 kilometres.
// Every place a level file gives, and every corner of a box it gives, has to be within this, so that the sums and differences the
// game makes with places stay whole numbers it can hold. The farthest in the game's own levels is 1,855,168, a light in Breakout.
// (Added 2026-11-14 for the AvP port.)
static int const FarthestPlace = 1 << 24;

// Refuses the level if this place is farther out than FarthestPlace along any of x, y and z. A place is anything with an x, a y and a z
// that are whole numbers, as each kind of chunk keeps its own. The compiler holds every caller to whole numbers: a place kept as a
// fraction could be something that isn't a number, which the game's fast arithmetic isn't promised to compare properly, so it would
// need a check of its own.
template <class Place>
inline void CheckPlace(Place const & place)
{
	static_assert(std::is_integral<decltype(place.x)>::value && std::is_integral<decltype(place.y)>::value && std::is_integral<decltype(place.z)>::value,
		"CheckPlace is for whole-number places; a place kept as a fraction needs a check for NaN too");

	if (place.x < -FarthestPlace || place.x > FarthestPlace ||
		place.y < -FarthestPlace || place.y > FarthestPlace ||
		place.z < -FarthestPlace || place.z > FarthestPlace)
	{
		RefusePlace((long long)place.x, (long long)place.y, (long long)place.z);
	}
}

// One number of a place, put at farthest, or at minus it, if it's farther out, with the log saying so. at is where the number's bytes
// are in the level being read. (Added 2026-11-14 for the AvP port.)
inline void FixPlacePart(int & part, int farthest, const char * at, const char * what)
{
	int const was = part;

	if (part < -farthest)
	{
		part = -farthest;
	}
	else if (part > farthest)
	{
		part = farthest;
	}

	if (part != was)
	{
		ReportFixedValue(what, at, was, part);
	}
}

// Like CheckPlace's rule, but a place farther out than farthest along any of x, y and z is put at farthest on that axis, and the level
// loads (the loading rule, above: a bad value is set to its most likely meaning, the most or the least).
// It's for the places we chose to hold, each with the bound its own uses need: a level's light (chunk_light.cpp says why its bound is
// 2^25), and an area switch's box and where a fragment type's pieces start, at FarthestPlace (strategy_chunk.cpp, chunk_fragments.cpp;
// 2026-12-12). Every other place still refuses the level through CheckPlace. at is where the place's bytes start in the level being read;
// x, y and z follow one another there as they do in the place itself, so each one's bytes are found the same way. (Added 2026-11-14.)
template <class Place>
inline void FixPlace(Place & place, int farthest, const char * at, const char * what)
{
	static_assert(std::is_same<decltype(place.x), int>::value && std::is_same<decltype(place.y), int>::value && std::is_same<decltype(place.z), int>::value,
		"FixPlace is for a place kept as three ints");

	const char * const start = (const char *)&place;
	char axis[96];

	_snprintf(axis, sizeof(axis) - 1, "%s, along x", what);
	axis[sizeof(axis) - 1] = 0;
	FixPlacePart(place.x, farthest, at + ((const char *)&place.x - start), axis);
	_snprintf(axis, sizeof(axis) - 1, "%s, along y", what);
	axis[sizeof(axis) - 1] = 0;
	FixPlacePart(place.y, farthest, at + ((const char *)&place.y - start), axis);
	_snprintf(axis, sizeof(axis) - 1, "%s, along z", what);
	axis[sizeof(axis) - 1] = 0;
	FixPlacePart(place.z, farthest, at + ((const char *)&place.z - start), axis);
}

// A shape's radius is how far its points reach from its middle. The file keeps it as a fraction, and the game makes a whole number of it
// and adds it to other distances, so it has to be a real number from 0 up to FarthestPlace. The largest in the game's own levels is
// 1,520,512.6. Whether it's a real number, and not endless or not a number at all, is told from its bits (real_numbers.h): the game is
// built for fast arithmetic, which isn't promised to compare something that isn't a number properly. (Added 2026-11-14
// for the AvP port.)
inline void CheckRadius(float radius)
{
	if (!IsRealNumberFrom(radius, 0.0f, (float)FarthestPlace))
	{
		RefuseTheLevelFor(0, "a shape's radius", 0, "isn't a real number from 0 to 2^24 millimetres (FarthestPlace)");
	}
}

// The most lines one file writes in the level's log to say why it's refused (RefuseTheLevel, chunk.cpp, which the checks below that
// name their chunk go through). An error line goes to disk the moment it's written (logString.cpp), and the chunks a file holds go on
// being read after one is refused, so a file of many bad chunks wrote a line for every one, and the game waited for every write. Past
// this, a file's refusals are counted and not written, and when the file is let go one more line says how many there were
// (Chunk::~Chunk). A file refused for a reason or two still writes every line. The game's own levels are refused for none. (Added
// 2026-12-06 for the AvP port.)
static int const MostRefusalLinesPerFile = 20;

// Refuses the level being read, and writes the line it's given, which says why, in the level's log, unless the file has already written
// MostRefusalLinesPerFile of them. The file is found from where, one of its chunks, or is Parent_File when where is 0. A check that
// refuses the level for one chunk, while the file's other chunks go on being read, goes through this, so the most lines holds for it;
// a refusal that stops the file's reading at once writes its one line itself (mishchnk.cpp). (Added 2026-12-05 for the AvP port; in
// this header, and the most lines, 2026-12-06.)
void RefuseTheLevel(Chunk * where, char const * line);

// The most pieces one break can make. A shape that breaks (glass, a light, a crate) throws its pieces, each made as many times as its
// count says, and every piece takes one of the game's display blocks (750 in all) for the second or so it lives. So each count has to be
// from 0 to this, and so do all of a shape's own pieces together (SHPFRAGS) and all of a fragment type's (FRAGTYPE). The most in the
// game's own levels is 95 pieces (a shape in Sulaco_a); a type's most is 60 (Vaults_M), and the largest single count is 30 (Escape).
// (Added 2026-12-05 for the AvP port.)
static int const MostPiecesFromOneBreak = 100;

// True when a number of pieces from one break (one count, or a shape's or a type's in all) is from 0 to MostPiecesFromOneBreak. When it
// isn't, the level is refused, and its log says why: what says whose number it is, naming its chunk. (Added 2026-12-05 for the AvP port.)
bool CheckPieceCount(Chunk * where, long long pieces, char const * what);

// WHAT ONE LEVEL MAY SET ASIDE (added 2026-12-06 for the AvP port). Some chunks make lists whose sizes come from counts in the file,
// and the lists take more memory than the file does: a decal kept from 1 byte of the file takes 60 (AVPDECAL), a list of texture
// coordinates kept from 4 bytes takes 36 (SHPUVCRD), and every texture name, however short, is a block of memory of its own
// (SHPTEXFN). A level can hold any number of these chunks, so a limit on each one alone wouldn't hold the level. So each of them asks
// SetAsideForTheLevel before it sets memory aside, and what the whole level sets aside is held to this. The most any of the game's own
// levels sets aside this way is 1,217,592 bytes (Vaults, measured 2026-12-06), so 64 MB leaves plenty of room for a real map, and none
// for a file made to fill the computer's memory.
static long long const MostSetAsideForALevel = 64LL << 20;

// Says whether bytes more can be set aside for the level that where is part of, and if they can, counts them. where is the chunk the
// memory is for. The level's total is kept by the outermost chunk of its file (Chunk_With_Children, above), so each file read starts
// from 0, and the total only grows. When the bytes would take it past MostSetAsideForALevel, the level is refused, and the first time
// its log says why: what says whose memory it is, naming its chunk. Every later ask for that level is refused too, with no more lines.
// (Added 2026-12-06 for the AvP port.)
bool SetAsideForTheLevel(Chunk_With_Children * where, long long bytes, char const * what);

// WHAT ONE LEVEL'S SHAPES MAY TAKE ONCE COPIED (added 2026-12-06 for the AvP port). The game draws a level from its own copy of each
// shape, and makes a copy for every object that uses it, so one shape named by many objects is copied many times: 16,000 objects of
// one shape of 10,000 points, in a file of 2.9 MB, ask for 1.9 GB, and the game stops when its memory runs out. So before anything
// is copied, the loader adds up the most the copies can take (ShapeCopyBytes, chunk_load.cpp), and refuses a file whose total is
// more than this.
// Why 128 MB: the most any of the game's own levels counts is 9.5 MB (Vaults, whose copies really ask for 5.5 MB; measured 2026-12-06
// over all 93 level and model files), so this leaves room for a level 13 times as big. The game is a 32-bit program without the
// large-address switch, so it has 2 GB of memory in all, and the level's textures and Direct3D need theirs from the same 2 GB. The
// memory pool most of the copies come from leaves unused at most as much as it hands out, plus one 1 MB block, so a level at this
// most holds at most about 257 MB, an eighth of the 2 GB. And a file made to reach this most copies in under a fifth of a second
// (measured), so it can't stall the game either.
static unsigned long long const MostShapeCopyBytesForALevel = 128ULL << 20;

// Says whether a file's shapes, bytes in all once copied (ShapeCopyBytes), fit MostShapeCopyBytesForALevel. When they don't, the file
// is refused through where, any chunk of it, and its log says why. (Added 2026-12-06 for the AvP port.)
bool CheckShapeCopyBytes(Chunk * where, unsigned long long bytes);

// HOW MANY CHUNKS ONE LEVEL MAY HAVE (added 2026-12-06 for the AvP port). Each chunk of a file is made as a piece of memory of its own,
// however little the file gives it: a chunk can be just its 12-byte header, and is then made as 52 bytes (tests/many_chunks_test.cpp),
// so a 32 MB level file could make 2.8 million of them, 145 MB.
// The most is 524,288: a level file as big as one may be, 32 MB (kLevelFileMostBytes, level_file_sum.h), with 64 bytes for each chunk.
// Every one of the 93 files in the game's folder holds more bytes for each chunk than that, unpacked, with its chunks counted as the
// loader counts them here. The fewest: Staff_Hud with 66.0, MelPyth_MarWep with 78.0 and MelPyth_MarHUD with 78.9, three HUD models
// found in the game's folder that aren't the game's own, and Hangar with 99.9, a level (measured 2026-12-06). So a file made as densely
// as any of them reaches the most a level file may be before it reaches this. The game's own levels have at most 15,935 chunks
// (Nost03_M), and the most empty chunks take 26 MB.
// It was 65,536 while the loader still walked a list once for each chunk to find its kin: 32,768 hierarchies took 60 seconds to load,
// and each doubling four times as long. Now each such search goes once for each parent or file (tests/chunk_lookups_test.cpp and
// tests/hierarchy_lookups_test.cpp).
// Past the most, nothing more is made, the level is refused, and its log says why (Chunk_With_Children::DynCreate). The count is kept
// by the outermost chunk of the file, like what is set aside.
static int const MostChunksInALevel = 524288;

// A turn, which is how something is turned from where it started, is kept as four fractions, x, y, z and w. Each part of a real turn is
// from -1 to 1, and one saved by a tool can be a rounding step past that, so each part has to be a real number from -2 to 2. The game
// makes a whole number of each part, so it has to stay one the game can hold. Every part of every turn in the game's own levels is from
// -1 to 1. Whether a part is a real number is told from its bits, as for a radius. (Added 2026-11-14 for the AvP port.)
inline bool TurnPartFits(float part)
{
	return IsRealNumberFrom(part, -2.0f, 2.0f);
}

// Refuses the level unless each part of this turn fits. The compiler holds every caller to a turn kept as four floats.
template <class Turn>
inline void CheckTurn(Turn const & turn)
{
	static_assert(std::is_same<decltype(turn.x), float>::value && std::is_same<decltype(turn.y), float>::value &&
		std::is_same<decltype(turn.z), float>::value && std::is_same<decltype(turn.w), float>::value,
		"CheckTurn is for a turn kept as four floats");

	if (!TurnPartFits(turn.x) || !TurnPartFits(turn.y) || !TurnPartFits(turn.z) || !TurnPartFits(turn.w))
	{
		RefuseTheLevelFor(0, "a turn (four numbers)", 0, "has a part that isn't a real number from -2 to 2");
	}
}

// A float a level gives, put where it's safe, with the log saying so if it moved. NaN points no way at all, so its nearest
// meaning is 0. Endless, or a real number past furthest either way, goes to furthest or minus it, by its sign. NaN and endless are told
// by their bits (real_numbers.h), as the game's fast arithmetic isn't promised to compare them properly; only a real number is
// compared. (Added 2026-11-14 for the AvP port; it was FixTurnPart's own, and is now the one rule for every such float.)
inline void FixRealNumberWithin(float & value, float furthest, const char * at, const char * what)
{
	float const was = value;

	if (IsNaN(value))
	{
		value = 0.0f;
	}
	else if (IsNaNOrEndless(value))
	{
		unsigned int bits;
		memcpy(&bits, &value, sizeof(bits));
		value = (bits >> 31) ? -furthest : furthest;
	}
	else if (value < -furthest)
	{
		value = -furthest;
	}
	else if (value > furthest)
	{
		value = furthest;
	}

	unsigned int wasBits, nowBits;
	memcpy(&wasBits, &was, sizeof(wasBits));
	memcpy(&nowBits, &value, sizeof(nowBits));

	// Compared as bits, so a NaN that became 0 counts as a change
	if (wasBits != nowBits)
	{
		ReportFixedValue(what, at, was, value);
	}
}

// How far a sound may reach, its inner and its outer range (how far off it starts to fade, and how far off it's heard), in millimetres:
// FarthestPlace, 2^24, about 16.8 kilometres. The game makes a whole number of a range times the level's scale (projload.cpp,
// object_setup.cpp) and adds other distances to it as it plays the sound (openal_audio.cpp), so a range has to stay one the game can
// hold, like a place. The largest in the game's own levels is 1,000,000. A range is kept as a whole number with no sign, so it's never
// below 0 (a negative number in the file reads as a huge one). One farther than FarthestPlace is put at FarthestPlace, before anything
// uses it, and the level loads, with the log saying so. Loading with the value clamped is the loading rule (above,
// since 2026-11-14). The bound is not from that rule: it
// was set from the bounds trace on 2026-11-14 at 2^28, and narrowed on 2026-12-12 to the bound the reader has held a range to since
// 2026-12-05 (CheckSoundRange, which refused the level), as code since may count on it. at is where
// the range's bytes are in the level being read; what says whose range it is, naming its chunk. (Added 2026-11-14; at
// FarthestPlace, in CheckSoundRange's place, since 2026-12-12.)
inline void FixSoundRange(unsigned long & range, const char * at, const char * what)
{
	if (range > (unsigned long)FarthestPlace)
	{
		unsigned long const was = range;
		range = (unsigned long)FarthestPlace;
		ReportFixedValue(what, at, (double)was, (double)range);
	}
}

// One part of a turn, from -2 to 2. (Added 2026-11-14 for the AvP port.)
inline void FixTurnPart(float & part, const char * at, const char * what)
{
	FixRealNumberWithin(part, 2.0f, at, what);
}

// The same rule as CheckTurn's, but each part that doesn't fit is put where it's safe (FixTurnPart), and the level loads (the loading
// rule, above). Then a turn whose
// length is next to nothing, which two community maps' particle generators have, can't say which way anything faces, so it becomes no
// turn at all: x, y and z 0 and w 1. "Next to nothing" is a length below a millionth: every part is a real number from -2 to 2 by then,
// so the sum of their squares is too, and comparing it is safe. It's for a particle generator's turns; every
// other turn still refuses the level through CheckTurn. at is where the turn's bytes start in the level being read; its parts follow
// one another there as they do in the turn itself. (Added 2026-11-14 for the AvP port.)
template <class Turn>
inline void FixTurn(Turn & turn, const char * at, const char * what)
{
	static_assert(std::is_same<decltype(turn.x), float>::value && std::is_same<decltype(turn.y), float>::value &&
		std::is_same<decltype(turn.z), float>::value && std::is_same<decltype(turn.w), float>::value,
		"FixTurn is for a turn kept as four floats");

	const char * const start = (const char *)&turn;
	char part[96];

	_snprintf(part, sizeof(part) - 1, "%s, its x", what);
	part[sizeof(part) - 1] = 0;
	FixTurnPart(turn.x, at + ((const char *)&turn.x - start), part);
	_snprintf(part, sizeof(part) - 1, "%s, its y", what);
	part[sizeof(part) - 1] = 0;
	FixTurnPart(turn.y, at + ((const char *)&turn.y - start), part);
	_snprintf(part, sizeof(part) - 1, "%s, its z", what);
	part[sizeof(part) - 1] = 0;
	FixTurnPart(turn.z, at + ((const char *)&turn.z - start), part);
	_snprintf(part, sizeof(part) - 1, "%s, its w", what);
	part[sizeof(part) - 1] = 0;
	FixTurnPart(turn.w, at + ((const char *)&turn.w - start), part);

	double const lengthSquared = (double)turn.x * turn.x + (double)turn.y * turn.y + (double)turn.z * turn.z + (double)turn.w * turn.w;

	if (lengthSquared < 1e-12)
	{
		_snprintf(part, sizeof(part) - 1, "%s, its length, made no turn", what);
		part[sizeof(part) - 1] = 0;
		ReportFixedValue(part, at, sqrt(lengthSquared), 1.0);
		turn.x = 0.0f;
		turn.y = 0.0f;
		turn.z = 0.0f;
		turn.w = 1.0f;
	}
}

///////////////////////////////////////////////
//macros for use in chunk construction from buffer, assume buffer is called data

//read variable of type 'type'
#define CHUNK_EXTRACT(var,type) \
	var=*(type*)data; \
	data+=sizeof(type);

//read 4 byte aligned string. start and size are the chunk's own: see CopyOptionalNameFromChunk and StepPastName
#define CHUNK_EXTRACT_STRING(var,start,size) { \
	size_t __length=0; \
	var=CopyOptionalNameFromChunk(start,size,data,&__length); \
	StepPastName(start,size,data,__length);}



//macros for use in fill_data_block

#define CHUNK_FILL_START \
	strncpy (data, identifier, 8); \
	data += 8; \
	*(int *) data = chunk_size; \
	data += 4;


//write variable of type 'type'
#define CHUNK_FILL(var,type) \
	*(type*)data=var; \
	data+=sizeof(type);

//write 4 byte aligned string: see FillNameInChunk, and NameBytesInChunk for what the chunk's size step counts for it
#define CHUNK_FILL_STRING(var) \
	FillNameInChunk(data,var);

#define CHUNK_FILL_ARRAY(length,pointer,type){\
	CHUNK_FILL(length,int) \
	for(int __i=0;__i<length;__i++)	\
	{ \
		CHUNK_FILL(pointer[__i],type); \
	}	\
}

//macros for use in size_chunk

#define CHUNK_SIZE_START \
	chunk_size = 12


//size of variable of type 'type'
#define CHUNK_SIZE(var,type) \
	+ sizeof(type)

//size of 4 byte aligned string
#define CHUNK_SIZE_STRING(string) \
	+ (string ? (strlen(string)+4)&~3 : 4)

#define CHUNK_SIZE_ARRAY(length,pointer,type) \
	+ sizeof(int) \
	+ (length * sizeof(type))

#define CHUNK_SIZE_END ;

///////////////////////////////////////////////

// GodFather_Chunk: a whole file held in memory as one outermost chunk (REBINFF2) and read from a buffer: each chunk in it must fit, or
// the file is refused.
class GodFather_Chunk : public Chunk_With_Children
{
public:

	// A new, empty outermost chunk (REBINFF2).
	GodFather_Chunk ()
	: Chunk_With_Children (NULL, "REBINFF2")
	{}

	GodFather_Chunk (char * buffer, size_t size);   // reads the chunks in buffer, size bytes
};


///////////////////////////////////////////////

/*
Macro for adding chunk class to list of that can be created using DynCreate
Chunks registered this way can be created as a child of any chunk
*/

#define RIF_IMPLEMENT_DYNCREATE(idChunk,tokenClassName) _RIF_IMPLEMENT_DYNCREATE_LINE_EX(idChunk,tokenClassName,__LINE__)
#define _RIF_IMPLEMENT_DYNCREATE_LINE_EX(idChunk,tokenClassName,nLine) _RIF_IMPLEMENT_DYNCREATE_LINE(idChunk,tokenClassName,nLine)

#define _RIF_IMPLEMENT_DYNCREATE_LINE(idChunk,tokenClassName,nLine) \
static Chunk * RifCreateClassObject ## tokenClassName ##_## nLine (Chunk_With_Children* parent,const char* data) { \
	Chunk * pChunk = new tokenClassName(parent,data+12,(*(int *) (data + 8))-12); \
	return pChunk; \
} \
 class RegisterRifChunkClass ## tokenClassName ##_## nLine { \
	public: RegisterRifChunkClass ## tokenClassName ##_## nLine () { \
		Chunk::Register(idChunk ,0,RifCreateClassObject ## tokenClassName ##_## nLine); \
	} \
} rifcc ## tokenClassName ##_## nLine;

/*
The same, for a kind of chunk that has its own function to make it from its chunk in a level file, in place of the one the macro above
writes. makeFunction is given the parent and the chunk's bytes, as that one is, and gives back the chunk it made, or 0 for none. Such
a kind is still registered under this family's name, so a reader of the source looking for the kinds the game makes
(tests/rif_mutate_test.cpp) finds it with the others. Can be created as a child of any chunk. (Added 2026-12-06 for the AvP port.)
*/

#define RIF_IMPLEMENT_DYNCREATE_MADE_BY(idChunk,tokenClassName,makeFunction) _RIF_IMPLEMENT_DYNCREATE_MADE_BY_LINE_EX(idChunk,tokenClassName,makeFunction,__LINE__)
#define _RIF_IMPLEMENT_DYNCREATE_MADE_BY_LINE_EX(idChunk,tokenClassName,makeFunction,nLine) _RIF_IMPLEMENT_DYNCREATE_MADE_BY_LINE(idChunk,tokenClassName,makeFunction,nLine)

#define _RIF_IMPLEMENT_DYNCREATE_MADE_BY_LINE(idChunk,tokenClassName,makeFunction,nLine) \
 class RegisterRifChunkClass ## tokenClassName ##_## nLine { \
	public: RegisterRifChunkClass ## tokenClassName ##_## nLine () { \
		Chunk::Register(idChunk ,0,makeFunction); \
	} \
} rifcc ## tokenClassName ##_## nLine;

/*
Macro for adding chunk class to list of that can be created using DynCreate.
Chunks registered this way will only be created as children of the parent named
*/


#define RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT(idChunk,tokenClassName,idParent,parentClassName) _RIF_IMPLEMENT_DYNCREATE_PARENT_LINE_EX(idChunk,tokenClassName,idParent,parentClassName,__LINE__)
#define _RIF_IMPLEMENT_DYNCREATE_PARENT_LINE_EX(idChunk,tokenClassName,idParent,parentClassName,nLine) _RIF_IMPLEMENT_DYNCREATE_PARENT_LINE(idChunk,tokenClassName,idParent,parentClassName,nLine)

#define _RIF_IMPLEMENT_DYNCREATE_PARENT_LINE(idChunk,tokenClassName,idParent,parentClassName,nLine) \
static Chunk * RifCreateClassObject ## tokenClassName ##_## nLine (Chunk_With_Children* parent,const char* data) { \
	Chunk * pChunk = new tokenClassName((parentClassName*)parent,data+12,(*(int *) (data + 8))-12); \
	return pChunk; \
} \
 class RegisterRifChunkClass ## tokenClassName ##_## nLine { \
	public: RegisterRifChunkClass ## tokenClassName ##_## nLine () { \
		Chunk::Register(idChunk ,idParent,RifCreateClassObject ## tokenClassName ##_## nLine); \
	} \
} rifcc ## tokenClassName ##_## nLine;

/*
The same two, for a kind of chunk that always reads at least leastBytes bytes as it's made, whatever they turn out to hold. A level file can say a chunk holds any number of bytes, so this
has to be asked before the chunk is made. One that holds too few never reaches its constructor: it's kept as plain bytes instead, and the level is refused. tests/chunk_room_test.cpp
tries every kind at every size with memory ending right after the chunk, so a number here that's too small stops the test, and level files that a number too big would refuse show up
in the run over the game's own levels.
*/

// Is this chunk too small to hold leastBytes bytes? If it is, this refuses the level and gives back the chunk kept as plain bytes, and if not it gives back 0.
Chunk * KeepIfItHoldsTooLittle(Chunk_With_Children * parent, const char * data, int leastBytes);

#define RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST(idChunk,tokenClassName,leastBytes) _RIF_IMPLEMENT_DYNCREATE_LEAST_LINE_EX(idChunk,tokenClassName,leastBytes,__LINE__)
#define _RIF_IMPLEMENT_DYNCREATE_LEAST_LINE_EX(idChunk,tokenClassName,leastBytes,nLine) _RIF_IMPLEMENT_DYNCREATE_LEAST_LINE(idChunk,tokenClassName,leastBytes,nLine)

#define _RIF_IMPLEMENT_DYNCREATE_LEAST_LINE(idChunk,tokenClassName,leastBytes,nLine) \
static Chunk * RifCreateClassObject ## tokenClassName ##_## nLine (Chunk_With_Children* parent,const char* data) { \
	Chunk * const tooSmall = KeepIfItHoldsTooLittle(parent,data,leastBytes); \
	if (tooSmall) return tooSmall; \
	Chunk * pChunk = new tokenClassName(parent,data+12,(*(int *) (data + 8))-12); \
	return pChunk; \
} \
 class RegisterRifChunkClass ## tokenClassName ##_## nLine { \
	public: RegisterRifChunkClass ## tokenClassName ##_## nLine () { \
		Chunk::Register(idChunk ,0,RifCreateClassObject ## tokenClassName ##_## nLine); \
	} \
} rifcc ## tokenClassName ##_## nLine;

#define RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST(idChunk,tokenClassName,idParent,parentClassName,leastBytes) _RIF_IMPLEMENT_DYNCREATE_PARENT_LEAST_LINE_EX(idChunk,tokenClassName,idParent,parentClassName,leastBytes,__LINE__)
#define _RIF_IMPLEMENT_DYNCREATE_PARENT_LEAST_LINE_EX(idChunk,tokenClassName,idParent,parentClassName,leastBytes,nLine) _RIF_IMPLEMENT_DYNCREATE_PARENT_LEAST_LINE(idChunk,tokenClassName,idParent,parentClassName,leastBytes,nLine)

#define _RIF_IMPLEMENT_DYNCREATE_PARENT_LEAST_LINE(idChunk,tokenClassName,idParent,parentClassName,leastBytes,nLine) \
static Chunk * RifCreateClassObject ## tokenClassName ##_## nLine (Chunk_With_Children* parent,const char* data) { \
	Chunk * const tooSmall = KeepIfItHoldsTooLittle(parent,data,leastBytes); \
	if (tooSmall) return tooSmall; \
	Chunk * pChunk = new tokenClassName((parentClassName*)parent,data+12,(*(int *) (data + 8))-12); \
	return pChunk; \
} \
 class RegisterRifChunkClass ## tokenClassName ##_## nLine { \
	public: RegisterRifChunkClass ## tokenClassName ##_## nLine () { \
		Chunk::Register(idChunk ,idParent,RifCreateClassObject ## tokenClassName ##_## nLine); \
	} \
} rifcc ## tokenClassName ##_## nLine;

/*
The kinds of chunk a parent holds only one of: a shape's lists (its points, polygons, normals, texture coordinates and texture names),
in a shape, a part of a shape (a sub-shape) or an animation frame. Each one's constructor puts its list in the parent's place for it,
so a second one would put its own list in place of the first one's, which would then never be given back, and the checks made once
the file is read would count a list the parent no longer has. So a second chunk of such a kind in the same parent never reaches its
constructor: it's kept as plain bytes instead, and the level is refused. None of the 31,871 shapes and sub-shapes in the game's own
levels has two, and none of them has an animation. leastBytes is as in the "holding at least" registrations above, and 0 for a kind
that has no least. tests/chunk_memory_test.cpp reads each kind twice and checks that all its memory comes back. (Added 2026-12-06 for
the AvP port.)
*/

// Does parent already hold a chunk of this one's kind? If it does, this refuses the level and gives back the chunk kept as plain bytes,
// and if not it gives back 0.
Chunk * KeepIfItsParentHasOne(Chunk_With_Children * parent, const char * data);

#define RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE(idChunk,tokenClassName,idParent,parentClassName,leastBytes) _RIF_IMPLEMENT_DYNCREATE_PARENT_ONE_LINE_EX(idChunk,tokenClassName,idParent,parentClassName,leastBytes,__LINE__)
#define _RIF_IMPLEMENT_DYNCREATE_PARENT_ONE_LINE_EX(idChunk,tokenClassName,idParent,parentClassName,leastBytes,nLine) _RIF_IMPLEMENT_DYNCREATE_PARENT_ONE_LINE(idChunk,tokenClassName,idParent,parentClassName,leastBytes,nLine)

#define _RIF_IMPLEMENT_DYNCREATE_PARENT_ONE_LINE(idChunk,tokenClassName,idParent,parentClassName,leastBytes,nLine) \
static Chunk * RifCreateClassObject ## tokenClassName ##_## nLine (Chunk_With_Children* parent,const char* data) { \
	Chunk * const second = KeepIfItsParentHasOne(parent,data); \
	if (second) return second; \
	Chunk * const tooSmall = KeepIfItHoldsTooLittle(parent,data,leastBytes); \
	if (tooSmall) return tooSmall; \
	Chunk * pChunk = new tokenClassName((parentClassName*)parent,data+12,(*(int *) (data + 8))-12); \
	return pChunk; \
} \
 class RegisterRifChunkClass ## tokenClassName ##_## nLine { \
	public: RegisterRifChunkClass ## tokenClassName ##_## nLine () { \
		Chunk::Register(idChunk ,idParent,RifCreateClassObject ## tokenClassName ##_## nLine); \
	} \
} rifcc ## tokenClassName ##_## nLine;


/*
Load from buffer function for standard Chunk_With_Children
*/
#define CHUNK_WITH_CHILDREN_LOADER(id,chunk_class) \
chunk_class::chunk_class(Chunk_With_Children * const parent, char const * __data, size_t const __size)\
:Chunk_With_Children(parent,id)\
{\
	const char * __buffer_ptr = __data;\
	while ((__data-__buffer_ptr)< (signed) __size) {\
		if (!ChildChunkFits(__data, __buffer_ptr, (signed) __size)) {\
			RefuseChildChunk(id, __data);\
			break;\
		}\
		\
		DynCreate(__data);\
		__data += *(int *)(__data + 8);\
	}\
}
/*
Load from buffer function for standard Lockable_Chunk_With_Children
*/

#define LOCKABLE_CHUNK_WITH_CHILDREN_LOADER(id,chunk_class) \
chunk_class::chunk_class(Chunk_With_Children * const parent,char const * __data, size_t const __size)\
:Lockable_Chunk_With_Children(parent,id)\
{\
	const char * __buffer_ptr = __data;\
	while ((__data-__buffer_ptr)< (signed) __size) {\
		if (!ChildChunkFits(__data, __buffer_ptr, (signed) __size)) {\
			RefuseChildChunk(id, __data);\
			break;\
		}\
		\
		DynCreate(__data);\
		__data += *(int *)(__data + 8);\
	}\
}


//macros for forcing inclusion of chunk files from a library
#define FORCE_CHUNK_INCLUDE_START //not needed anymore

#define FORCE_CHUNK_INCLUDE(filename)\
	extern int __Chunk_Include_##filename;\
	int* p__Chunk_Include_##filename =& __Chunk_Include_##filename;

#define FORCE_CHUNK_INCLUDE_END //not needed anymore


#define FORCE_CHUNK_INCLUDE_IMPLEMENT(filename) int __Chunk_Include_##filename;

/*
//eg.
FORCE_CHUNK_INCLUDE_START
FORCE_CHUNK_INCLUDE(mishchnk)
FORCE_CHUNK_INCLUDE(shpchunk)
FORCE_CHUNK_INCLUDE(obchunk)
FORCE_CHUNK_INCLUDE(envchunk)
FORCE_CHUNK_INCLUDE(animchnk)
FORCE_CHUNK_INCLUDE(hierchnk)
FORCE_CHUNK_INCLUDE(animobs)
FORCE_CHUNK_INCLUDE(sndchunk)
FORCE_CHUNK_INCLUDE(avpchunk)
FORCE_CHUNK_INCLUDE(bmpnames)
FORCE_CHUNK_INCLUDE(chunkpal)
FORCE_CHUNK_INCLUDE(dummyobjectchunk)
FORCE_CHUNK_INCLUDE(enumchnk)
FORCE_CHUNK_INCLUDE(enumsch)
FORCE_CHUNK_INCLUDE(fragchnk)
FORCE_CHUNK_INCLUDE(gsprchnk)
FORCE_CHUNK_INCLUDE(hierplace)
FORCE_CHUNK_INCLUDE(ltchunk)
FORCE_CHUNK_INCLUDE(oechunk)
FORCE_CHUNK_INCLUDE(pathchnk)
FORCE_CHUNK_INCLUDE(sprchunk)
FORCE_CHUNK_INCLUDE(strachnk)
FORCE_CHUNK_INCLUDE(toolchnk)
FORCE_CHUNK_INCLUDE(wpchunk)
FORCE_CHUNK_INCLUDE_END
*/

#endif // !included

