// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   added RefuseTheLevelFor, RefuseChildChunk and RefusePlace: every check that refuses a level says why in its log, and where
//   (chunk.hpp); KeepIfItHoldsTooLittle and a chunk too deep inside chunks say so too: they said nothing
//   CheckSoundRange is gone: a sound's range past FarthestPlace is put there by FixSoundRange (chunk.hpp), and the level loads
//   added ReportRepaired, for a piece of a level the loader repaired as the level loads
//   added ReportLeftOut, for a piece of a level left out as the level loads, and RefuseNameWithNoEnd, which says in the
//   log why a name refused the level; ReportFixedValue finds a place in the level the way they do (PlaceInLevel)
//   a level writes the first MostHeldLinesPerLevel lines of values held and, counted apart, the first MostLeftOutLinesPerLevel of
//   pieces left out or repaired, and then how many there were in all
//   added PiecesLeftOutOrRepaired, which tells the level editor how many pieces a file's load left out or repaired
// Modified 2026-12-06 for the AvP port:
//   a file writes the first MostRefusalLinesPerFile lines saying why it's refused, and then one line with how many more there were
//   a Debug build no longer stops on what a level file holds: lookup_single_child takes the first of two children of one name, as
//   every build does
// Modified 2026-11-04 for the AvP port:
//   chunks can only sit so deep inside chunks, so a level file can't run the game off the end of its stack
//   the code that locked chunks inside a level file on disk is gone: nothing could reach it, and it read names onto the stack with no limit
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   added SetAsideForTheLevel, which holds the memory one level's counts make the loader set aside to 64 MB in all (2026-12-06)
//   added KeepIfItsParentHasOne: a second chunk of a kind its parent holds only one of is kept as plain bytes, and the level is
//   refused (2026-12-06)
//   a chunk joins the end of its parent's list in one step, as the parent keeps its last child, and one file may make at most
//   MostChunksInALevel chunks (chunk.hpp): walking the list for each new chunk made a file of many tiny chunks take hours (2026-12-06)
//   added first_child_named_remembered: a chunk walks its children once for each name it's asked for, until a child joins or leaves
//   (2026-12-06)
//   added CheckShapeCopyBytes, which refuses a file whose shapes would take more memory once copied than one level may have
//   (2026-12-06)

#include <string.h>
#include <stdio.h>    // snprintf, for the refusals' log lines (added 2026-12-05 for the AvP port)
#include <limits.h>   // ULONG_MAX: where a file's count of refusals stops (added 2026-12-06 for the AvP port)
#include <vector>     // Remembered_Children (added 2026-12-06 for the AvP port)

#include "chunk.hpp"
#include "logstring.h"   // LogErrorStringC: the level's log says why a level is refused (added 2026-12-05 for the AvP port)

/*
#define UseLocalAssert FALSE
#include "ourasert.h"
#define assert(x) GLOBALASSERT(x)
*/

#include <assert.h>

#define twprintf printf

// users_name: the name a chunk locked in memory is given as its user (Lockable_Chunk_With_Children::lock_chunk, mishchnk.cpp).
char * users_name = "Player";

#include "hash_tem.hpp"
#include "logstring.h"
#include <stdint.h>

// Parent_File: the file chunk being read now (see chunk.hpp).
Chunk * Parent_File;

// The loading rule: see chunk.hpp. Only File_Chunk's own read sets these.
const char * Level_Being_Read = 0;
size_t Level_Being_Read_Bytes = 0;   // and how many bytes it has

// How many lines the level has had of values held (WriteHeldLine), and apart from them of pieces left out or repaired
// (WriteLeftOutLine), and the file they're counted for: its outermost chunk, the last chunk made with no parent (Chunk::Chunk).
// (Added 2026-12-12 for the AvP port; the second count added the same day.)
static unsigned long Held_Lines = 0;
static unsigned long Left_Out_Lines = 0;   // pieces left out or repaired
static Chunk const * Held_Lines_File = 0;   // the file they are counted for

// How many pieces the load of this file left out or repaired (chunk.hpp). (Added 2026-12-12 for the AvP port.)
unsigned long PiecesLeftOutOrRepaired(Chunk const * file)
{
	return (file && file == Held_Lines_File) ? Left_Out_Lines : 0;
}

// Writes one line and counts it in count, unless the level has written most of them already; the first one past says the rest of
// them (kinds, in plain words) aren't written. (Added 2026-12-12 for the AvP port.)
static void WriteCountedLine(const char * line, unsigned long & count, int most, const char * kinds)
{
	if (count < ULONG_MAX)
	{
		count++;
	}

	if (count <= (unsigned long)most)
	{
		LogErrorStringC(line);
	}
	else if (count == (unsigned long)most + 1)
	{
		char more[192];

		snprintf(more, sizeof(more), "level file: more %s than one level writes (%d); the rest aren't written", kinds, most);
		LogErrorStringC(more);
	}
}

// One line of a value held (ReportFixedValue), counted with the others up to MostHeldLinesPerLevel (chunk.hpp)
static void WriteHeldLine(const char * line)
{
	WriteCountedLine(line, Held_Lines, MostHeldLinesPerLevel, "values are held");
}

// One line of a piece left out or repaired (ReportLeftOut, ReportRepaired), counted apart from the values held, up to
// MostLeftOutLinesPerLevel (chunk.hpp), so they never keep it from the log. (Added 2026-12-12 for the AvP port.)
static void WriteLeftOutLine(const char * line)
{
	WriteCountedLine(line, Left_Out_Lines, MostLeftOutLinesPerLevel, "pieces are left out or repaired");
}

// As a level's file is let go: how many lines of one kind it had in all, when the log wrote only the first most of them
static void WriteCountedTotal(unsigned long count, int most, const char * kinds)
{
	if (count > (unsigned long)most)
	{
		char line[192];

		snprintf(line, sizeof(line), "level file: %lu %s in all; the log wrote the first %d", count, kinds, most);
		LogErrorStringC(line);
	}
}
// Writes where at is in the level being read into place, which holds bytes: "byte N", or "an unknown place", and says whether it was
// found. (Moved out of ReportFixedValue 2026-12-12 for the AvP port, for the other lines that say where in a level something is; the
// answer added the same day, for RefuseTheLevelFor.)
static bool PlaceInLevel(const void * at, char * place, size_t bytes)
{
	// The place is worked out only for bytes inside the level being read, compared as addresses, so a pointer from anywhere else is
	// never turned into a place. The level's first 12 bytes are its heading, which the loader reads before the rest.
	uintptr_t const start = (uintptr_t)Level_Being_Read;
	uintptr_t const field = (uintptr_t)at;

	bool const found = Level_Being_Read && field >= start && field - start < Level_Being_Read_Bytes;

	if (found)
	{
		_snprintf(place, bytes - 1, "byte %llu", (unsigned long long)(field - start) + 12ull);
	}
	else
	{
		_snprintf(place, bytes - 1, "an unknown place");
	}

	place[bytes - 1] = 0;
	return found;
}

// ReportFixedValue: see chunk.hpp.
void ReportFixedValue(const char * what, const void * at, double was, double now)
{
	char place[64];

	PlaceInLevel(at, place, sizeof(place));

	// A value held as the level is set up (at the level's scale, level_scale.h) is no longer in the file's bytes: no place is given
	char line[300];

	if (at)
	{
		_snprintf(line, sizeof(line) - 1, "level file: %s, at %s of the level, was %.9g and is now %.9g, the nearest value that's safe",
			what ? what : "a value", place, was, now);
	}
	else
	{
		_snprintf(line, sizeof(line) - 1, "level file: %s was %.9g and is now %.9g, the nearest value that's safe", what ? what : "a value",
			was, now);
	}

	line[sizeof(line) - 1] = 0;
	WriteHeldLine(line);
}

// A piece of the level left out as it loads (chunk.hpp). (Added 2026-12-12 for the AvP port.)
void ReportLeftOut(const char * what, const void * at, const char * why)
{
	char place[64];
	char line[300];

	PlaceInLevel(at, place, sizeof(place));
	_snprintf(line, sizeof(line) - 1, "level file: %s, at %s of the level, %s", what ? what : "a piece", place,
		why ? why : "is left out");
	line[sizeof(line) - 1] = 0;
	WriteLeftOutLine(line);
}

// A piece of the level the loader repaired as it loads (chunk.hpp). (Added 2026-12-12 for the AvP port.)
void ReportRepaired(const char * what)
{
	char line[400];

	_snprintf(line, sizeof(line) - 1, "level file: %s", what ? what : "a piece was repaired");
	line[sizeof(line) - 1] = 0;
	WriteLeftOutLine(line);
}

// A name with no zero byte before its chunk ends (CopyNameFromChunk, chunk.hpp): the level is refused through the file being read,
// as it was, and the log says why. (Added 2026-12-12 for the AvP port.)
void RefuseNameWithNoEnd(const void * at)
{
	char place[64];
	char line[200];

	PlaceInLevel(at, place, sizeof(place));
	snprintf(line, sizeof(line), "level file: a name, at %s of the level, has no end before its chunk's, so the level is refused", place);
	RefuseTheLevel(0, line);
}

// A level refused for one reason, said in its log with where it is (chunk.hpp). (Added 2026-12-12 for the AvP port.)
void RefuseTheLevelFor(Chunk * where, const char * what, const void * at, const char * why)
{
	Chunk * const root = where ? where->GetRootChunk() : Parent_File;

	// A file that has written all the lines it may is only counted (RefuseTheLevel), so its line isn't made
	if (root && root->refusals >= (unsigned long)MostRefusalLinesPerFile)
	{
		RefuseTheLevel(where, "");
		return;
	}

	char place[64];
	char line[400];

	if (PlaceInLevel(at, place, sizeof(place)))
	{
		snprintf(line, sizeof(line), "level file: %s, at %s of the level, %s, so the level is refused", what ? what : "a piece", place,
		         why ? why : "can't be read");
	}
	else
	{
		snprintf(line, sizeof(line), "level file: %s %s, so the level is refused", what ? what : "a piece", why ? why : "can't be read");
	}

	RefuseTheLevel(where, line);
}

// A chunk that doesn't fit in the one it's in (chunk.hpp). (Added 2026-12-12 for the AvP port.)
void RefuseChildChunk(const char * parent_id, const void * at)
{
	char what[64];

	snprintf(what, sizeof(what), "a chunk inside a %.8s chunk", parent_id ? parent_id : "(no)");
	RefuseTheLevelFor(0, what, at, "is smaller than its own 12-byte heading, or runs past the end of the chunk it's in");
}

// A place farther out than FarthestPlace (chunk.hpp). (Added 2026-12-12 for the AvP port.)
void RefusePlace(long long x, long long y, long long z)
{
	char what[96];

	snprintf(what, sizeof(what), "a place (%lld, %lld, %lld)", x, y, z);
	RefuseTheLevelFor(0, what, 0, "is farther from the level's middle than 2^24 millimetres (FarthestPlace) along an axis");
}

// Non class functions ( only one as yet )


//////////////////////////////////////////////


// Class Chunk functions

// Chunk::~Chunk: takes the chunk off its parent's list (keeping the parent's last child right), and, for a file's outermost chunk, writes
// how many refusals, values held and pieces left out there were past the lines written.
Chunk::~Chunk()
{
	// A file refused more times than it wrote lines for (RefuseTheLevel) says how many more there were, as it's let go. A refused file is
	// let go as soon as it's been read (try_load_rif, chunk_load.cpp), so this line follows the others. (Added 2026-12-06 for the AvP port.)
	if (refusals > (unsigned long)MostRefusalLinesPerFile)
	{
		char line[192];

		snprintf(line, sizeof(line), "level: %lu more refusals of this file aren't written; a file writes only its first %d",
		         refusals - (unsigned long)MostRefusalLinesPerFile, MostRefusalLinesPerFile);
		LogErrorStringC(line);
	}

	// The level's file, let go, says how many values it held in all, and then how many pieces it left out or repaired, for each kind
	// it wrote only the first of (WriteHeldLine, WriteLeftOutLine). (Added 2026-12-12 for the AvP port.)
	if (this == Held_Lines_File)
	{
		WriteCountedTotal(Held_Lines, MostHeldLinesPerLevel, "values held");
		WriteCountedTotal(Left_Out_Lines, MostLeftOutLinesPerLevel, "pieces left out or repaired");
		Held_Lines_File = 0;
	}

	if (parent) {
		// The parent's last child is now the one before this, or none (added 2026-12-06 for the AvP port)
		if (parent->last_child == this)
			parent->last_child = previous;

		if (parent->children == this) {
			parent->children = next;
			if (next)
				next->previous = previous;
		}
		else {
			if (previous)
				previous->next = next;
			if (next)
				next->previous = previous;
		}

		// what the parent remembers of its list may have been this one (added 2026-12-06 for the AvP port)
		parent->forget_remembered_children();
	}
}

// Chunk::Chunk: a chunk of this name (8 letters at most), joined to the end of its parent's list; one with no parent is a file's
// outermost, and its level's counts start again here.
Chunk::Chunk(Chunk_With_Children * _parent, const char * _identifier)
: error_code(0), refusals(0)
{
	// A chunk with no parent is a file's outermost: its level's lines of values held, and of pieces left out or repaired, are counted
	// from here (WriteHeldLine, WriteLeftOutLine; added 2026-12-12 for the AvP port)
	if (!_parent)
	{
		Held_Lines = 0;
		Left_Out_Lines = 0;
		Held_Lines_File = this;
	}

	strncpy (identifier_store, _identifier, 8);
	identifier_store[8] = 0;
	identifier = identifier_store;
	parent = _parent;
	next = NULL;
	previous = NULL;

	// A new chunk joins the end of its parent's list. The parent keeps its last child, so that's one step however many children it
	// has. Walking the whole list for each new one took a time that grows with the square of their number: a file of a couple of
	// million tiny chunks would have taken about 8 hours to load. ~Chunk keeps the last child right. (Changed 2026-12-06 for the AvP
	// port.)
	if (parent){
		if (parent->children) {
			parent->last_child->next = this;
			previous = parent->last_child;
		}
		else
			parent->children = this;

		parent->last_child = this;

		// what the parent remembers of its list may change with this one: a first of its name (added 2026-12-06 for the AvP port)
		parent->forget_remembered_children();
	}
}

// Chunk::output_chunk: writes the chunk's bytes to a file; false when it cannot be written.
BOOL Chunk::output_chunk (HANDLE & hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = make_data_block_from_chunk();

	if (data_block)
	{
		ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);
		delete[] data_block;

		if (!ok) return FALSE;
	}
	else if (chunk_size)
	{
		return(FALSE);
	}
	return TRUE;
}



// Chunk::make_data_block_from_chunk: the chunk's bytes in a new block, zeros where its writer writes nothing; none for a chunk of no size.
char * Chunk::make_data_block_from_chunk ()
{
	char * data_block;
	size_t block_size;

	block_size = size_chunk();

	if (!chunk_size)
	{
		return(0);
	}

	// The block starts as zeros, so a byte the chunk's writer leaves alone (the rounding after a name, say) is written as 0
	data_block = new char [block_size]();

	this->fill_data_block(data_block);

	return data_block;
}

// Chunk::make_data_block_for_process: the same for the selective output.
char * Chunk::make_data_block_for_process ()
{
	char * data_block;
	size_t block_size;

	block_size = size_chunk_for_process();

	if (!chunk_size)
	{
		return(0);
	}

	// The block starts as zeros, as make_data_block_from_chunk's does: the same writers leave the same bytes alone
	data_block = new char [block_size]();

	fill_data_block_for_process(data_block);

	return data_block;
}


// Chunk::size_chunk_for_process: the chunk's size for the selective output: its plain size.
size_t Chunk::size_chunk_for_process()
{
	return size_chunk();
}


// Chunk::fill_data_block_for_process: its plain bytes.
void Chunk::fill_data_block_for_process(char * data_start)
{
	fill_data_block(data_start);
}

// The checks of a level's numbers that say why in its log (chunk.hpp): the level is refused through its root, the file being read.
// The file counts its refusals, and writes the lines of only its first MostRefusalLinesPerFile. (Added 2026-12-05 for the AvP port;
// the count 2026-12-06.)
void RefuseTheLevel(Chunk * where, char const * line)
{
	Chunk * const root = where ? where->GetRootChunk() : Parent_File;

	// with no file being read there's nothing to refuse, nor to count against: the line is written, as it always was
	if (!root)
	{
		LogErrorStringC(line);
		return;
	}

	root->error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;

	if (root->refusals < ULONG_MAX)
	{
		root->refusals++;
	}

	if (root->refusals <= (unsigned long)MostRefusalLinesPerFile)
	{
		LogErrorStringC(line);
	}
}

// CheckPieceCount: a break's count of pieces, 0 to MostPiecesFromOneBreak; anything else refuses the level and says why.
bool CheckPieceCount(Chunk * where, long long pieces, char const * what)
{
	if (pieces >= 0 && pieces <= MostPiecesFromOneBreak)
	{
		return true;
	}

	char line[256];

	snprintf(line, sizeof(line), "level: %s makes %lld pieces from one break, where 0 to %d can be, so the level is refused", what, pieces,
	         MostPiecesFromOneBreak);
	RefuseTheLevel(where, line);
	return false;
}

// What one level may set aside (chunk.hpp, WHAT ONE LEVEL MAY SET ASIDE). (Added 2026-12-06 for the AvP port.)
bool SetAsideForTheLevel(Chunk_With_Children * where, long long bytes, char const * what)
{
	Chunk_With_Children * const root = where ? where->GetRootChunk() : 0;

	if (root && bytes >= 0 && bytes <= MostSetAsideForALevel - root->set_aside_for_the_level)
	{
		root->set_aside_for_the_level += bytes;
		return true;
	}

	// Only the first refusal says why. The total is then put past the most, so every later ask is refused with no line of its own.
	if (!root || root->set_aside_for_the_level <= MostSetAsideForALevel)
	{
		char line[256];

		snprintf(line, sizeof(line), "level: %s need %lld bytes of memory, which with the %lld already set aside for the level is more than "
		         "the %lld one level may have, so the level is refused", what, bytes, root ? root->set_aside_for_the_level : 0LL,
		         MostSetAsideForALevel);
		RefuseTheLevel(where, line);
	}

	if (root)
	{
		root->set_aside_for_the_level = MostSetAsideForALevel + 1;
	}

	return false;
}

// What one level's shapes may take once copied (chunk.hpp, WHAT ONE LEVEL'S SHAPES MAY TAKE ONCE COPIED). (Added 2026-12-06 for the
// AvP port.)
bool CheckShapeCopyBytes(Chunk * where, unsigned long long bytes)
{
	if (bytes <= MostShapeCopyBytesForALevel)
	{
		return true;
	}

	char line[256];

	snprintf(line, sizeof(line), "level: its shapes, copied once for each object that uses them, could take %llu bytes of memory, more "
	         "than the %llu one level may have, so the level is refused", bytes, MostShapeCopyBytesForALevel);
	RefuseTheLevel(where, line);
	return false;
}

// Chunk::GetRootChunk: the file's outermost chunk, up through the parents.
Chunk_With_Children * Chunk::GetRootChunk(void)
{
	Chunk * retp = this;

	while (retp->parent) retp = retp->parent;

	return (Chunk_With_Children *) retp;
}

Chunk_With_Children const * Chunk::GetRootChunk(void) const   // the same, for a chunk that is not changed
{
	Chunk const * retp = this;

	while (retp->parent) retp = retp->parent;

	return (Chunk_With_Children const *) retp;
}


///////////////////////////////////////

// Class Miscellaneous_Chunk functions

// Miscellaneous_Chunk::Miscellaneous_Chunk: keeps a copy of a chunk's bytes as they are, for a name no reader knows, or one refused.
Miscellaneous_Chunk::Miscellaneous_Chunk (Chunk_With_Children * parent, const char * identifier,
 const char * _data, size_t _data_size) 
:Chunk (parent, identifier), data_size (_data_size), data(NULL)
{
	if (data_size)
	{
		data_store = new char [data_size];

		*((char **) &data) = data_store;

		for (int i = 0; i < (signed)data_size; i++)
			data_store[i] = _data[i];
	}
	else
	{
		data_store = NULL;
	}
}

// Miscellaneous_Chunk::fill_data_block: writes them back as they were, under their name and size.
void Miscellaneous_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	for (int i = 0; i<(signed)(chunk_size-12); i++)
		data_start[i] = data[i];
}

// Miscellaneous_Chunk::~Miscellaneous_Chunk: lets the copy go.
Miscellaneous_Chunk::~Miscellaneous_Chunk ()
{
	delete[] data_store;
}

///////////////////////////////////////

// Class Chunk_With_Children functions

// Chunk_With_Children::~Chunk_With_Children: lets every child go, and what was remembered of them.
Chunk_With_Children::~Chunk_With_Children()
{
	while (children)
		delete children;

	forget_remembered_children();
}

// What first_child_named_remembered has found: each name it was asked for, and the first child of that name, or none. Code asks a chunk
// for only a few names, so a short list is enough. (Added 2026-12-06 for the AvP port.)
struct Remembered_Children
{
	// Found: one name asked for, and the first child of that name, or none.
	struct Found
	{
		char name[8];
		Chunk * first;
	};

	std::vector<Found> found;
};

// Chunk_With_Children::first_child_named_remembered: see chunk.hpp.
Chunk * Chunk_With_Children::first_child_named_remembered (const char * class_ident) const
{
	if (!remembered)
	{
		remembered = new Remembered_Children;
	}

	for (size_t i = 0; i < remembered->found.size(); i++)
	{
		if (strncmp (class_ident, remembered->found[i].name, 8) == 0)
		{
			return remembered->found[i].first;
		}
	}

	Remembered_Children::Found found;

	strncpy (found.name, class_ident, 8);
	found.first = first_child_named (class_ident);
	remembered->found.push_back (found);

	return found.first;
}

// Chunk_With_Children::forget_remembered_children: what was remembered is forgotten.
void Chunk_With_Children::forget_remembered_children ()
{
	delete remembered;
	remembered = 0;
}

// Chunk_With_Children::size_chunk: its 12-byte heading and every child's size.
size_t Chunk_With_Children::size_chunk ()
{
	Chunk * child_ptr = children;
	
	chunk_size = 12; // identifier + length

	if (children)
	{
		while (child_ptr != NULL)
		{
			chunk_size += child_ptr->size_chunk();
			child_ptr = child_ptr->next;
		}
	}
	return chunk_size;
}

// Chunk_With_Children::output_chunk: writes its heading, then each child; false at the first that cannot be written.
BOOL Chunk_With_Children::output_chunk (HANDLE &hand)
{
	DWORD nBytesWritten;
	Chunk * child_ptr = children;
	BOOL ok;

	ok = WriteFile (hand, reinterpret_cast<void*>(&identifier), 8, &nBytesWritten, 0);

	if (!ok) return FALSE;

	ok = WriteFile (hand, reinterpret_cast<void*>(&chunk_size), 4, &nBytesWritten, 0);

	if (!ok) return FALSE;

	if (children)
	{
		while (child_ptr != NULL && ok)
		{
			ok = child_ptr->output_chunk(hand);
			child_ptr = child_ptr->next;
		}
	}

	if (!ok) return FALSE;

	return TRUE;
}


// Chunk_With_Children::size_chunk_for_process: the same, by each child's size for the selective output.
size_t Chunk_With_Children::size_chunk_for_process()
{
	Chunk * child_ptr = children;
	
	chunk_size = 12; // identifier + length

	if (children)
	{
		while (child_ptr != NULL) 
		{
			chunk_size += child_ptr->size_chunk_for_process();
			child_ptr = child_ptr->next;
		}
	}
	return chunk_size;
}


// Chunk_With_Children::fill_data_block_for_process: its heading, then each child's bytes for the selective output.
void Chunk_With_Children::fill_data_block_for_process(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	Chunk * child_ptr = children;

	if (children)
	{
		while (child_ptr != NULL) 
		{
			child_ptr->fill_data_block_for_process (data_start);
			data_start += child_ptr->chunk_size;
			child_ptr = child_ptr->next;
		}
	}
}

// Chunk_With_Children::fill_data_block: its heading, then each child's bytes.
void Chunk_With_Children::fill_data_block(char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	Chunk * child_ptr = children;

	if (children)
	{
		while (child_ptr != NULL) 
		{
			child_ptr->fill_data_block (data_start);
			data_start += child_ptr->chunk_size;
			child_ptr = child_ptr->next;
		}
	}
}

#ifndef RIFF_OPTIMIZE
// Chunk_With_Children::lookup_child: every child of this name, as a new list.
List<Chunk *> Chunk_With_Children::lookup_child (const char * class_ident) const
{
	List<Chunk *> child_list;
	
	lookup_child(class_ident,child_list);
	
	return child_list;
}
#endif

void Chunk_With_Children::lookup_child (const char * class_ident,List<Chunk*>& child_list) const   // the same into a list given, emptied first
{
	//make sure the list is empty first
	while(child_list.size())
	{
		child_list.delete_first_entry();
	}

	Chunk * child_ptr = children;

	if (children)
	{
		while (child_ptr != NULL) 
		{
			if (strncmp (class_ident, child_ptr->identifier, 8) == 0)
			{
				assert (!child_ptr->r_u_miscellaneous());
				child_list.add_entry(child_ptr);
			}
			child_ptr = child_ptr->next;
		}
	}
}

// Chunk_With_Children::count_children: how many children have this name.
unsigned Chunk_With_Children::count_children (char const * class_ident) const
{
	unsigned nChildren = 0;
	
	Chunk * child_ptr = children;

	if (children)
	{
		while (child_ptr != NULL) {
			if (strncmp (class_ident, child_ptr->identifier, 8) == 0)
			{
				assert (!child_ptr->r_u_miscellaneous());
				++ nChildren;
			}
			child_ptr = child_ptr->next;
		}
	}

	return nChildren;
}

// Gives back the first child of this name, or 0. A file can hold more than one of a name the game asks for one of: 8 of the game's own
// files hold two hierarchies (OBJCHIER) or more at their top, and File_Chunk asks for one as it loads them (mishchnk.cpp). Every build
// takes the first. A Debug build used to stop on a second one instead, so it couldn't load those 8 files; an assert is for a mistake in
// the code, never for what a file holds. (Changed 2026-12-06 for the AvP port.)
Chunk* Chunk_With_Children::lookup_single_child (const char * class_ident) const
{
	Chunk * child_ptr = children;

	if (children)	
		while	(child_ptr != NULL) {
			if (strncmp (class_ident, child_ptr->identifier, 8) == 0)
			{
				assert (!child_ptr->r_u_miscellaneous());
				return child_ptr;
			}
			child_ptr = child_ptr->next;
		}
	return 0;
}

// lookup_single_child_of_kind (chunk.hpp) looks at what this finds. Unlike lookup_single_child, it never stops a Debug build on a child
// kept as plain bytes: finding one is what the caller asks about. (Added 2026-12-05 for the AvP port.)
Chunk * Chunk_With_Children::first_child_named (const char * class_ident) const
{
	for (Chunk * child_ptr = children; child_ptr != NULL; child_ptr = child_ptr->next)
	{
		if (strncmp (class_ident, child_ptr->identifier, 8) == 0)
		{
			return child_ptr;
		}
	}

	return 0;
}

// Chunk_With_Children::prepare_for_output: asks each child to get ready to be written.
void Chunk_With_Children::prepare_for_output()
{
	Chunk * child_ptr = children;
	if (children)
	{
		while (child_ptr != NULL)
		{
			child_ptr->prepare_for_output ();
			child_ptr = child_ptr->next;
		}
	}
}	

// Chunk_With_Children::post_input_processing: asks each child to finish once the whole file is read.
void Chunk_With_Children::post_input_processing()
{
	Chunk * child_ptr = children;
	if (children)
	{
		while (child_ptr != NULL)
		{
			child_ptr->post_input_processing ();
			child_ptr = child_ptr->next;
		}
	}
}	

///////////////////////////////////////////////////
//Chunk registering stuff


// RifRegEntry: one reader known to DynCreate: the chunk's name and its parent's name, each as two 4-byte numbers, and the function that
// makes it.
class RifRegEntry
{
	public:
		int chunk_id_1;
		int chunk_id_2;
		int parent_id_1;
		int parent_id_2;
		Chunk * (* m_pfnCreate) (Chunk_With_Children* parent,const char* data);   // makes the chunk from its bytes
		
		
		/*
			For two members of this class to be considered similar there chunk_is members must match.
			If both parent_id members are zero for one of the objects being compared , then they are considered
			equal regardless of the parent_id members of the other object.
			Otherwise the parent_id members of the two objects must match.
			(This is done because not all of the constructors insist on a given parent)
		*/
		inline bool operator == (RifRegEntry const & rEntry) const
		{
			if(chunk_id_1 != rEntry.chunk_id_1 || chunk_id_2 != rEntry.chunk_id_2) return FALSE;
			if(parent_id_1 == 0 && parent_id_2 == 0) return TRUE;
			if(rEntry.parent_id_1 == 0 && rEntry.parent_id_2 == 0) return TRUE;
			return  parent_id_1 == rEntry.parent_id_1 && parent_id_2 == rEntry.parent_id_2;	
		}
		inline bool operator != (RifRegEntry const & rEntry) const   // not ==, above
		{
			return ! operator == (rEntry);
		}
};

// HashFunction: a reader's place in the table, from its chunk's name alone (so a reader for any parent is found).
inline unsigned HashFunction(RifRegEntry const & rEntry)
{
	return HashFunction(rEntry.chunk_id_1 + rEntry.chunk_id_2);
}

// g_pRifRegister: the table of readers, once the first one is registered.
static HashTable<RifRegEntry> * g_pRifRegister = NULL;
	
// Chunk::Register: adds a reader to the table: the chunk's name, its parent's name or none for any parent, and the function that makes it.
void Chunk::Register(const char* idChunk,const char* idParent, Chunk * (* pfnCreate) (Chunk_With_Children* parent,const char* data) )
{
	static HashTable<RifRegEntry> reg;
	char temp_id[8];
	
	g_pRifRegister = &reg;
	
	RifRegEntry entry;

	strncpy(temp_id,idChunk,8);
	entry.chunk_id_1 = *(int*) &temp_id[0];
	entry.chunk_id_2 = *(int*) &temp_id[4];
	entry.m_pfnCreate = pfnCreate;

	if(idParent)
	{
		strncpy(temp_id,idParent,8);
		entry.parent_id_1 = *(int*) &temp_id[0];
		entry.parent_id_2 = *(int*) &temp_id[4];
	}
	else
	{
		entry.parent_id_1 = 0;
		entry.parent_id_2 = 0;
	}
	
	reg.AddAsserted(entry);
}

// How deep chunks can sit inside chunks. A chunk's constructor makes its children, and theirs make theirs, so each level uses more of the
// stack, and every chunk that holds chunks comes through here. A chunk needs only 12 bytes, so a file of a couple of megabytes could
// nest deep enough to run off the end of the stack and crash the game. The deepest in the game's own levels is 15.
static int const most_chunks_inside_chunks = 64;
static int chunks_being_made = 0;   // how deep the making is now

// This file's own helper.
namespace
{
	// One chunk being made, counted in chunks_being_made for as long as this is alive: one more when it's made, one less when it goes,
	// however the making ends. A making can end with a throw: when the computer has no memory left to give, "new" throws (bad_alloc),
	// in this chunk's own making or in any chunk inside it, and the level editor catches it and goes on running. Until 2026-12-12 the
	// count went back down only after a making that came back, so every throw left it one higher for good, and after 64 of them every
	// chunk of every file read later was kept as plain bytes and the file refused, until the program was started again.
	struct OneChunkBeingMade
	{
		OneChunkBeingMade()   // one more
		{
			chunks_being_made++;
		}

		~OneChunkBeingMade()   // one less
		{
			chunks_being_made--;
		}

		OneChunkBeingMade(OneChunkBeingMade const &) = delete;   // never copied
		OneChunkBeingMade & operator=(OneChunkBeingMade const &) = delete;
	};
}

// KeepIfItHoldsTooLittle: a chunk that holds fewer than leastBytes after its heading is kept as plain bytes and the level refused (see
// chunk.hpp); 0 for one that holds enough.
Chunk * KeepIfItHoldsTooLittle(Chunk_With_Children * parent, const char * data, int leastBytes)
{
	int const holds = *(int *)(data + 8) - 12;

	if (holds >= leastBytes)
	{
		return 0;
	}

	RefuseTheLevelFor(0, "a chunk", data, "is smaller than what its kind always reads, and is kept as plain bytes");
	return new Miscellaneous_Chunk(parent, data, data + 12, holds);
}

// A chunk of a kind its parent holds only one of (chunk.hpp, RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_ONLY_ONE). The parent's children so
// far are those made before this one, in the file's order, so the first of a kind is made as its kind and any after it are kept as
// plain bytes. (Added 2026-12-06 for the AvP port.)
//
// Looking through the parent's children every time would take a time that grows with the square of their number, and a file can hold
// hundreds of thousands of these. So once the level is refused, which nothing in it is used after (a refused file is never
// post-processed, mishchnk.cpp), each one is kept as plain bytes with no look at all. Until then a parent holds at most one of each of
// its kinds, so it is looked through once for each, and once more for the second of a kind, which refuses the level: the time grows
// only as the file does. first_child_named stops at the first it finds, and, unlike count_children, doesn't stop a Debug build on one
// kept as plain bytes.
Chunk * KeepIfItsParentHasOne(Chunk_With_Children * parent, const char * data)
{
	Chunk * const root = parent->GetRootChunk();
	bool const refused = (Parent_File && Parent_File->error_code != 0) || (root && root->error_code != 0);

	if (!refused)
	{
		char kind[9];

		memcpy(kind, data, 8);
		kind[8] = 0;

		if (!parent->first_child_named(kind))
		{
			return 0;
		}

		char line[160];

		snprintf(line, sizeof(line), "level: a %s chunk holds a second %s chunk, where it can hold only one, so the level is refused",
		         parent->identifier, kind);
		RefuseTheLevel(parent, line);
	}

	return new Miscellaneous_Chunk(parent, data, data + 12, *(int *)(data + 8) - 12);
}

// Chunk_With_Children::DynCreate: makes one child from its bytes (see the comment inside): by the reader its name and this chunk's name
// find, else as plain bytes; nothing past the most chunks a file may make, and plain bytes past the deepest a chunk may sit.
Chunk* Chunk_With_Children::DynCreate(const char* data)
{
	// Each chunk read from a file is made here, and is counted by the file's outermost chunk, so each file starts from 0. Past the most
	// chunks one file may make (MostChunksInALevel, chunk.hpp), nothing more is made and the level is refused; only the first chunk past
	// it says why in the log. Every caller goes on to the next chunk's bytes whatever comes back, so giving back 0 is safe for it.
	// (Added 2026-12-06 for the AvP port.)
	Chunk_With_Children * const root = GetRootChunk();

	if (root->chunks_made_for_the_level >= MostChunksInALevel)
	{
		if (root->chunks_made_for_the_level == MostChunksInALevel)
		{
			char line[256];

			snprintf(line, sizeof(line), "level: the file holds more than the %d chunks one level may have, so the level is refused",
			         MostChunksInALevel);
			RefuseTheLevel(this, line);
			root->chunks_made_for_the_level++;
		}

		return 0;
	}

	root->chunks_made_for_the_level++;

	// Past the limit this chunk is kept as plain bytes, so nothing goes any deeper, and the level is refused.
	if (chunks_being_made >= most_chunks_inside_chunks)
	{
		char why[128];

		snprintf(why, sizeof(why), "sits deeper inside other chunks than the %d a level may nest, and is kept as plain bytes",
		         most_chunks_inside_chunks);
		RefuseTheLevelFor(0, "a chunk", data, why);
		return new Miscellaneous_Chunk(this,data,(data + 12), (*(int *) (data + 8))-12);
	}

	/*
	Look in hash tables for a constructor for this block
	If none exists , create a Miscellaneous_Chunk
	*/
	if (g_pRifRegister)
	{
		RifRegEntry test;
		test.chunk_id_1 = *(int*) data;
		test.chunk_id_2 = *(int*) &data[4];
		test.parent_id_1 = *(int*) identifier;
		test.parent_id_2 = *(int*) &identifier[4];
		test.m_pfnCreate = NULL;
		
		RifRegEntry const * pEntry = g_pRifRegister->Contains(test);
		if (pEntry)
		{
			OneChunkBeingMade const counted;   // counted until the making ends, however it ends

			return pEntry->m_pfnCreate(this,data);
		}
	}
	return new Miscellaneous_Chunk(this,data,(data + 12), (*(int *) (data + 8))-12);
}
