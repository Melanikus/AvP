// The shape name lookups test: a level's fragment types, and its named shapes, are found by their names in sets sorted by name, not by
// walking a list of them for each name asked. Written 2026-12-06 for the AvP port (S1.9).
//
// THE PROBLEM. A shape can name a fragment type (its SHPFRGTP chunk), which says what pieces it breaks into, and the game copies a shape
// once for each object that uses it (copy_to_mainshapelist, chunk_load.cpp). Each copy found its type by walking the level's whole list
// of fragment types, comparing names without regard to capitals (ApplyFragTypeToShape), and each fragment type the level describes (a
// FRAGTYPE chunk) walked the list again (SetupFragmentType). So a level of K shapes, each naming a type of its own, took K x K / 2 steps.
// Measured on made-up levels with the game's own loader and copy: 50,000 such shapes took 13.5 s, and 131,071, the most shapes a level's
// chunks allow, took 99 s with names of 8 letters, and 907 s (15 minutes) with names of 128 letters that share all but their last 7, in
// a file of 32 MB, the most a level file may be. Now the list has a set beside it, sorted by name in the order _stricmp gives, so a
// name finds its type in one search, and finds the type the walk found.
//
// The game also finds a loaded shape by its name (GetLoadedShapeMSL), and kept the names in 64 lists, picked by a name's letters added
// up, each walked with _stricmp (ShapeInMSL::GetByName). A level file chooses its names, so it could put all of them in one list. Every
// copy of a placed object's shape is named after the shape's first object, and each piece of a fragment type asks for its shape by
// name (Setup_sh_frags), so N copies and S pieces took N x S steps: 131,000 copies and 262,000 pieces, the most a level's chunks allow,
// took 1,356 s (23 minutes), in a file of 26 MB. Now the names are kept sorted too, and a name finds the first shape added of that name
// that is still there, as the walk did.
//
// WHAT IT TESTS
//
//   1. The time: Few shapes, each naming a type of its own, and as many fragment types (FRAGTYPE) naming none of them; then eight
//      times as many (Many), copied and set up the way the game does it for a level. Many take less than 24 times as long as Few, and
//      10 ms more (a search for each would take about 9 times as long, and walking the list 64), and less than a second.
//   2. What is found, as the walk found it:
//      - two shapes naming one type with different capitals share it, and a name one letter longer is a type of its own;
//      - a fragment type naming no shape's type sets up nothing, and makes no type;
//      - a shape that names a type after it's set up gets it at once, and setting it up again changes nothing;
//      - once a level ends (DeallocateAllFragments), its types are gone: the next level's shape of the same name gets a new type;
//      - once a type's last shape is let go (DeallocateFragments), the type is gone, and the name makes a new one.
//   3. The game's own text: each function that changes the list of types changes the set too, so the two never disagree.
//   4. The time, for the named shapes: Few copies of a placed object, all named after it, and as many pieces of a fragment type asking
//      for names that the old table put in the same list as the object's; then eight times as many of each. The same bounds as 1.
//   5. What a name finds, as the walk found it:
//      - three copies named Crate, CRATE and crate: any of the three names finds the first one added; Crat, Crate_ and no name find none;
//      - a fragment type's pieces find their shapes the same way, and a piece whose name finds none is left out;
//      - taking out the last one added leaves the first found; taking out the first, the next one added is found; with all three out, none;
//      - once a level ends (PurgeMSLShapeList), its names are gone.
//   6. The game's own text: a name goes into the set as it goes into the tables, comes out of it by its own place, and the level's end
//      empties it; GetByName walks no list, and no list picked by a name's letters is left.
//
// RED FIRST: on 5863d441, before the set, part 1's two checks fail (16,384 took 5.8 s, 74.5 times as long as 2,048), part 2 passes, as
// it has to, and part 3's four checks that look for the set fail. With the set: 8.9 times as long, 0.03 s. Four mutants, each caught:
// the set compared with capitals counting (Glass and GLASS apart); the set not emptied at a level's end (the next level found a type
// already deleted, and the test crashed); a type let go left in the set (SOLO found it); a type added to the list but not the set.
// Parts 4 to 6 came with the named shapes' set: on the fragment types' set alone, part 4's two checks fail (16,384 of each took 3.4 s,
// 61.6 times as long as 2,048), part 5 passes, and part 6's six checks fail. With the set: 8.9 times as long, 0.03 s. Five mutants,
// each caught: a name taken out as the first of its name, not by its own place (3 checks); the set not emptied at a level's end (the
// next level found a name already deleted, and the test crashed); a name added before the others of its name (5); a search that takes
// the next name along when the name isn't there (Crat found Crate); the set's order with capitals counting (5, with part 2's).
//
// HOW IT RUNS: tests/build.ps1 builds it from shape_name_lookups_test.args. Every check prints a line, and the program gives back 0
// only if they all pass. The folder it writes in is made inside the folder it runs in, and named by its own process number.
#include <windows.h>
#include <chrono>
#include <fstream>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "chunk_load.hpp"
#include "chunk_textures.h"
#include "animation_chunk.hpp"
#include "bitmap_names.hpp"
#include "environment_chunk.hpp"
#include "chunk_fragments.hpp"
#include "mempool.h"
#include "mishchnk.hpp"
#include "module.h"
#include "surface_normals.h"
#include "texture_animation.h"

// The game's functions for fragment types and named shapes (chunk_load.cpp), declared here as the game's own files declare them
int GetLoadedShapeMSL(char const *shapename);
void DeallocateLoadedShapeMSL(RIFFHANDLE h, int list_pos);
void ApplyFragTypeToShape(SHAPEHEADER *shp, const char *name);
void SetupFragmentType(Fragment_Type_Chunk *ftc);
void DeallocateFragments(SHAPEHEADER *shp, SHAPEFRAGMENTDESC *sh_fragdesc);
void DeallocateAllFragments();
void PurgeMSLShapeList();

// ---- stand-ins for the parts of the game the loader calls (as shape_copies_test's)

static std::vector<std::string> logLines;

void LogErrorStringC(const char *line)
{
	logLines.push_back(line ? line : "");
}

HANDLE avp_CreateFile(const char *name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE model)
{
	return CreateFileA(name, access, share, security, creation, flags, model);
}

DWORD avp_GetFileAttributes(const char *)
{
	return INVALID_FILE_ATTRIBUTES;
}

texID_t MISSING_TEXTURE = 0;

texID_t load_rif_bitmap(char const *, BMPN_Flags)
{
	static int asked = 0;
	return (texID_t)(1000 + ++asked);
}

void avp_MessageBox(const char *message, int)
{
	puts(message);
}

void avp_exit(int code)
{
	exit(code);
}

void ChangeWindowsSize(uint32_t, uint32_t)
{
}

void Sound_ForgetAddressesInside(const void *, size_t)
{
}

char const *cl_pszGameMode = "marine";
MAPHEADER Map[1];
MODULEMAPBLOCK Empty_Module_Map;
SCENEMODULE MainScene;
SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;
unsigned char *TextureLightingTable = 0;

const loaded_sound *GetSoundForMainRif(const char *)
{
	return 0;
}

void LoseSound(const loaded_sound *)
{
}

void pre_process_shape(RIFFHANDLE, ChunkShape &, Chunk_With_Children *, int)
{
}

void post_process_shape(SHAPEHEADER *)
{
}

void DeallocateLoadedShapeheader(SHAPEHEADER *)
{
}

// The game's main list of shapes: places for the most copies one level of this test makes. A level's places are all let go when it ends.
static int const shapePlacesInAll = 140000;
static SHAPEHEADER **shapePlaces = new SHAPEHEADER *[shapePlacesInAll]();
SHAPEHEADER **mainshapelist = shapePlaces;
static int shapePlacesTaken = 0;

int GetMSLPos(void)
{
	if (shapePlacesTaken == shapePlacesInAll)
	{
		puts("  FAILED  the test's list of shapes ran out");
		exit(1);
	}

	return shapePlacesTaken++;
}

void FreeMSLPos(int)
{
}

// The game's pool, which the copies take their memory from (mempool.cpp): blocks of 16 MB, handed out in turn and all let go when a level
// ends, as the game's pool is
static std::vector<char *> poolBlocks;
static size_t poolUsed = 0;
static size_t const poolBlockBytes = 16u << 20;

void *PoolAllocateMem(size_t amount)
{
	size_t const rounded = (amount + 7) / 8 * 8;

	if (rounded > poolBlockBytes)
	{
		puts("  FAILED  the test's pool was asked for more than a block");
		exit(1);
	}

	if (poolBlocks.empty() || rounded > poolBlockBytes - poolUsed)
	{
		char *const block = (char *)malloc(poolBlockBytes);

		if (!block)
		{
			puts("  FAILED  the test's memory ran out");
			exit(1);
		}

		poolBlocks.push_back(block);
		poolUsed = 0;
	}

	void *const memory = poolBlocks.back() + poolUsed;
	poolUsed += rounded;
	return memory;
}

static void ClearPool()
{
	for (char *block : poolBlocks)
	{
		free(block);
	}

	poolBlocks.clear();
	poolUsed = 0;
}

// ---- reporting

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());
	checksRun++;

	if (!passed)
	{
		checksFailed++;
	}
}

// The address sanitizer checks every read and write, so built with it (/fsanitize=address, which defines __SANITIZE_ADDRESS__, as
// tests.yml's sanitizer job builds every test) the bounds in seconds are 10 times as long, as generator_lookups_test's are. The ones
// that compare two times are the same.
#if defined(__SANITIZE_ADDRESS__)
static double const SanitizerSlowerBy = 10;
static char const *const SanitizerSays = ", 10 times the plain bound, as this was built with the address sanitizer";
#else
static double const SanitizerSlowerBy = 1;
static char const *const SanitizerSays = "";
#endif

// ---- making level files

typedef std::vector<char> Bytes;

static void PutInt(Bytes &to, int number)
{
	char const *const bytes = (char const *)&number;
	to.insert(to.end(), bytes, bytes + sizeof(number));
}

static void SetInt(Bytes &in, size_t at, int number)
{
	memcpy(in.data() + at, &number, sizeof(number));
}

// One chunk: its kind in 8 letters, its size counting these 12 bytes, then what it holds
static void AddChunk(Bytes &to, char const *kind, Bytes const &holds)
{
	to.insert(to.end(), kind, kind + 8);
	PutInt(to, (int)(12 + holds.size()));
	to.insert(to.end(), holds.begin(), holds.end());
}

// A name as a level file keeps it: its letters, a zero byte, and zeros to a multiple of 4
static void PutName(Bytes &to, std::string const &name)
{
	size_t const bytes = (name.size() + 4) & ~(size_t)3;
	size_t const at = to.size();
	to.resize(at + bytes, 0);
	memcpy(to.data() + at, name.data(), name.size());
}

// A shape with only its header (no points and no polygons, which the loader takes), and its pieces of the fragment type typeName
static void AddShapeOfType(Bytes &to, std::string const &typeName)
{
	Bytes header(68, 0);
	SetInt(header, 44, 1);

	Bytes type;
	PutName(type, typeName);
	PutInt(type, 0);
	PutInt(type, 0);

	Bytes pieces;
	AddChunk(pieces, "SHPFRGTP", type);

	Bytes shape;
	AddChunk(shape, "SHPHEAD1", header);
	AddChunk(shape, "SHPFRAGS", pieces);
	AddChunk(to, "REBSHAPE", shape);
}

// A fragment type the level describes (FRAGTYPE, in its environment), with its name and no pieces
static void AddFragmentType(Bytes &to, std::string const &name)
{
	Bytes data;
	PutName(data, name);
	PutInt(data, 0);
	PutInt(data, 0);
	PutInt(data, 0);

	Bytes type;
	AddChunk(type, "FRGTYPDC", data);
	AddChunk(to, "FRAGTYPE", type);
}

// A level file: its environment (REBENVDT) with the fragment types, then a shape for each of shapeTypes, naming that type
static Bytes LevelOfTypes(std::vector<std::string> const &shapeTypes, std::vector<std::string> const &fragmentTypes)
{
	Bytes environment;

	for (std::string const &name : fragmentTypes)
	{
		AddFragmentType(environment, name);
	}

	Bytes holds;
	AddChunk(holds, "REBENVDT", environment);

	for (std::string const &name : shapeTypes)
	{
		AddShapeOfType(holds, name);
	}

	Bytes file;
	AddChunk(file, "REBINFF2", holds);
	return file;
}

// The folder for this run's files, ending in a backslash, named by this program's number, as shape_copies_test's is
static std::string const folder = "shape_name_lookups_test_files_" + std::to_string(GetCurrentProcessId()) + "\\";

static std::string Written(char const *name, Bytes const &bytes)
{
	std::string const path = folder + name;
	FILE *const file = fopen(path.c_str(), "wb");
	bool written = file != 0;

	if (file)
	{
		written = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
		written = fclose(file) == 0 && written;
	}

	if (!written)
	{
		Check(false, std::string("the level ") + name + " is written");
	}

	return path;
}

// The name numbered n: a letter, then n in 7 digits
static std::string NameOf(char first, int n)
{
	char name[16];
	snprintf(name, sizeof(name), "%c%07d", first, n);
	return name;
}

// A level of placed objects: its environment with the fragment type t, whose pieces (FRGTYPSC) name pieceNames, when there are any;
// shapes header-only shapes numbered from 0, the first one breaking into pieces of type t; then the objects, each placed
// (OBJECT_FLAG_PLACED_OBJECT), using the shape its number names, and named its name (Object_Header_Chunk, chunk_object.cpp)
static Bytes LevelOfPlacedObjects(int shapes, std::vector<std::pair<int, std::string>> const &objects,
                                  std::vector<std::string> const &pieceNames)
{
	Bytes environment;

	if (!pieceNames.empty())
	{
		Bytes data;
		PutName(data, "t");
		PutInt(data, 0);
		PutInt(data, 0);
		PutInt(data, 0);

		Bytes type;
		AddChunk(type, "FRGTYPDC", data);

		for (std::string const &name : pieceNames)
		{
			Bytes piece;
			PutName(piece, name);

			for (int i = 0; i < 7; i++)   // how many pieces (none), where (0, 0, 0), and three spare numbers
			{
				PutInt(piece, 0);
			}

			AddChunk(type, "FRGTYPSC", piece);
		}

		AddChunk(environment, "FRAGTYPE", type);
	}

	Bytes holds;
	AddChunk(holds, "REBENVDT", environment);

	for (int number = 0; number < shapes; number++)
	{
		Bytes header(68, 0);
		SetInt(header, 20, number);   // its number, which the objects name it by
		SetInt(header, 44, 1);

		Bytes shape;
		AddChunk(shape, "SHPHEAD1", header);

		if (number == 0)
		{
			Bytes type;
			PutName(type, "t");
			PutInt(type, 0);
			PutInt(type, 0);

			Bytes pieces;
			AddChunk(pieces, "SHPFRGTP", type);
			AddChunk(shape, "SHPFRAGS", pieces);
		}

		AddChunk(holds, "REBSHAPE", shape);
	}

	for (std::pair<int, std::string> const &object : objects)
	{
		Bytes header(60, 0);
		SetInt(header, 0, OBJECT_FLAG_PLACED_OBJECT);
		SetInt(header, 48, -1);              // its number among the level's objects: none
		SetInt(header, 56, object.first);    // the number of its shape
		PutName(header, object.second);

		Bytes chunk;
		AddChunk(chunk, "OBJHEAD1", header);
		AddChunk(holds, "RBOBJECT", chunk);
	}

	Bytes file;
	AddChunk(file, "REBINFF2", holds);
	return file;
}

// ---- loading them as the game loads a level

// A level loaded through try_load_rif, each shape copied as copy_rif_data copies a level's shape (copy_to_mainshapelist): once for
// each object that uses it, or once if none does; then each fragment type set up (SetupFragmentType), in the game's order. copies
// gets each copy, in the order made. seconds, if asked for, gets how long the copies and the setups took, the file's reading left out.
struct LoadedLevel
{
	RIFFHANDLE h = INVALID_RIFFHANDLE;
	std::vector<SHAPEHEADER *> copies;
	std::vector<int> places;   // each copy's place on the game's main list of shapes, which GetLoadedShapeMSL gives back
	std::vector<Fragment_Type_Chunk *> fragmentTypes;
};

static double SecondsSince(std::chrono::steady_clock::time_point start)
{
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

static bool LoadAndCopy(std::string const &path, LoadedLevel &level, double *seconds = 0)
{
	level.h = try_load_rif(path.c_str());

	if (level.h == INVALID_RIFFHANDLE)
	{
		return false;
	}

	level.h->palparent = level.h->envd;
	load_rif_bitmaps(level.h, CCF_ENVIRONMENT);

	auto const start = std::chrono::steady_clock::now();
	List<Shape_Chunk *> shapes;
	level.h->fc->list_shapes(&shapes);

	for (LIF<Shape_Chunk *> shape(&shapes); !shape.done(); shape.next())
	{
		List<Object_Chunk *> objects = shape()->list_assoc_objs();

		if (!objects.size())
		{
			CTM_ReturnType const copied = copy_to_mainshapelist(level.h, shape(), CCF_ENVIRONMENT);
			level.copies.push_back(mainshapelist[copied.main_list_pos]);
			level.places.push_back(copied.main_list_pos);
			continue;
		}

		for (LIF<Object_Chunk *> object(&objects); !object.done(); object.next())
		{
			CTM_ReturnType const copied = copy_to_mainshapelist(level.h, shape(), CCF_ENVIRONMENT, &object()->object_data);
			level.copies.push_back(mainshapelist[copied.main_list_pos]);
			level.places.push_back(copied.main_list_pos);
		}
	}

	List<Chunk *> types;
	level.h->envd->lookup_child("FRAGTYPE", types);

	for (LIF<Chunk *> type(&types); !type.done(); type.next())
	{
		level.fragmentTypes.push_back((Fragment_Type_Chunk *)type());
		SetupFragmentType((Fragment_Type_Chunk *)type());
	}

	if (seconds)
	{
		*seconds = SecondsSince(start);
	}

	return true;
}

// The level's end, in the game's order (DeallocateSoundsAndPoolAllocatedMemory, then the file let go): the fragment types, the named
// shapes, the pool, then the file
static void EndLevel(LoadedLevel &level)
{
	DeallocateAllFragments();
	PurgeMSLShapeList();
	ClearPool();

	if (level.h != INVALID_RIFFHANDLE)
	{
		undo_rif_load(level.h);
	}

	level = LoadedLevel();
	shapePlacesTaken = 0;
}

// ---- 1. the time

static double SecondsForTypes(int count, char const *name)
{
	std::vector<std::string> shapeTypes;
	std::vector<std::string> fragmentTypes;

	for (int i = 0; i < count; i++)
	{
		shapeTypes.push_back(NameOf('t', i));
		fragmentTypes.push_back(NameOf('x', i));
	}

	std::string const path = Written(name, LevelOfTypes(shapeTypes, fragmentTypes));
	LoadedLevel level;
	double seconds = -1;
	bool const loaded = LoadAndCopy(path, level, &seconds);

	EndLevel(level);
	remove(path.c_str());
	return loaded ? seconds : -1;
}

static void TestTheTime()
{
	puts("1. The time:");

	int const Few = 2048;
	int const Many = 8 * Few;

	double const forFew = SecondsForTypes(Few, "few.rif");
	double const forMany = SecondsForTypes(Many, "many.rif");

	printf("    %d: %.4f s; %d: %.4f s; %.1f times as long\n", Few, forFew, Many, forMany, forFew > 0 ? forMany / forFew : 0);

	double const mostForMany = 1.0 * SanitizerSlowerBy;

	Check(forFew > 0 && forMany > 0 && forMany < 24.0 * forFew + 0.01,
	      "shapes each naming a type of its own, and as many FRAGTYPEs naming none: eight times as many take less than 24 times as long, "
	      "and 10 ms more");
	Check(forMany >= 0 && forMany < mostForMany, "  and less than " + std::to_string(mostForMany) + " s" + SanitizerSays);
}

// ---- 2. what is found

static void TestWhatIsFound()
{
	puts("2. What is found:");

	// The shape the test makes itself, as the game's own code makes one: a SHAPEHEADER of zeros
	SHAPEHEADER *const extra = (SHAPEHEADER *)calloc(1, sizeof(SHAPEHEADER));

	{
		LoadedLevel level;
		std::string const path = Written("cases.rif", LevelOfTypes({ "Glass", "GLASS", "Glass_", "a", "b" }, { "glass", "c" }));
		bool const loaded = LoadAndCopy(path, level) && level.copies.size() == 5;

		Check(loaded, "a level of five shapes loads");

		if (loaded)
		{
			SHAPEFRAGMENTDESC *const glass = level.copies[0]->sh_fragdesc;

			Check(glass != 0 && level.copies[1]->sh_fragdesc == glass,
			      "two shapes naming one type, Glass and GLASS, share it, set up by the FRAGTYPE glass");
			Check(level.copies[2]->sh_fragdesc == 0, "a name one letter longer, Glass_, is a type of its own, and not set up");
			Check(level.copies[3]->sh_fragdesc == 0 && level.copies[4]->sh_fragdesc == 0,
			      "a FRAGTYPE naming no shape's type, c, sets up nothing");

			extra->sh_fragdesc = 0;
			ApplyFragTypeToShape(extra, "C");
			Check(extra->sh_fragdesc == 0, "  and makes no type: a shape naming C afterwards gets a new one, not set up");

			extra->sh_fragdesc = 0;
			ApplyFragTypeToShape(extra, "gLaSs");
			Check(extra->sh_fragdesc == glass, "a shape that names a type after it's set up, as gLaSs, gets it at once");

			SetupFragmentType(level.fragmentTypes[0]);
			Check(level.copies[0]->sh_fragdesc == glass && level.copies[1]->sh_fragdesc == glass && extra->sh_fragdesc == glass,
			      "  and setting the type up again changes nothing");
		}

		EndLevel(level);
		remove(path.c_str());
	}

	{
		LoadedLevel level;
		std::string const path = Written("next.rif", LevelOfTypes({ "GLASS" }, {}));
		bool const loaded = LoadAndCopy(path, level) && level.copies.size() == 1;

		Check(loaded && level.copies[0]->sh_fragdesc == 0,
		      "once a level ends, its types are gone: the next level's shape naming GLASS gets a new type, not set up");

		EndLevel(level);
		remove(path.c_str());
	}

	{
		LoadedLevel level;
		std::string const path = Written("solo.rif", LevelOfTypes({ "solo" }, { "solo" }));
		bool const loaded = LoadAndCopy(path, level) && level.copies.size() == 1;
		SHAPEFRAGMENTDESC *const solo = loaded ? level.copies[0]->sh_fragdesc : 0;

		Check(solo != 0, "a type with one shape, solo, is set up");

		if (solo)
		{
			DeallocateFragments(level.copies[0], solo);
			extra->sh_fragdesc = 0;
			ApplyFragTypeToShape(extra, "SOLO");
			Check(extra->sh_fragdesc == 0,
			      "once its last shape is let go (DeallocateFragments), the type is gone: a shape naming SOLO gets a new one, not set up");
		}

		EndLevel(level);
		remove(path.c_str());
	}

	free(extra);
}

// ---- 3. the game's own text

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the game's files can be found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	// The game's files have Windows' line ends, and what's looked for is written with plain ones
	std::string plain;

	for (char const c : all.str())
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

static int CountOf(std::string const &text, char const *what)
{
	int count = 0;

	for (std::string::size_type at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

// A function's text, from its first line to the line that closes it
static std::string FunctionText(std::string const &text, char const *firstLine)
{
	std::string::size_type const start = text.find(firstLine);
	std::string::size_type const end = start == std::string::npos ? start : text.find("\n}\n", start);

	return (start == std::string::npos || end == std::string::npos) ? std::string() : text.substr(start, end - start);
}

static void TestTheText()
{
	puts("3. The game's own text:");

	std::string const loader = ReadSourceFile("avpx/engine/files/chunk_load.cpp");
	std::string const apply = FunctionText(loader, "void ApplyFragTypeToShape(SHAPEHEADER *shp, const char *name)\n{");
	std::string const setup = FunctionText(loader, "void SetupFragmentType(Fragment_Type_Chunk *ftc)\n{");
	std::string const letGo = FunctionText(loader, "void DeallocateFragments(SHAPEHEADER *shp, SHAPEFRAGMENTDESC *sh_fragdesc)\n{");
	std::string const letAllGo = FunctionText(loader, "void DeallocateAllFragments()\n{");

	Check(!apply.empty() && !setup.empty() && !letGo.empty() && !letAllGo.empty(), "the four functions are found");

	// The list changes in three places: a type added, a type deleted once its last shape goes, and every type deleted at the level's end
	Check(CountOf(loader, "FragList.add_entry(") == 1 && CountOf(apply, "FragList.add_entry(") == 1,
	      "a type is added to the list in one place, ApplyFragTypeToShape");
	Check(CountOf(apply, "fragmentTypesByName.emplace(") == 1, "  and it's added to the set there too");
	Check(CountOf(loader, "flif.delete_current();") == 1 && CountOf(letGo, "flif.delete_current();") == 1 &&
	      CountOf(letGo, "fragmentTypesByName.erase(") == 1,
	      "a type let go with its last shape (DeallocateFragments) leaves the list and the set together");
	Check(CountOf(loader, "FragList.delete_first_entry();") == 1 && CountOf(letAllGo, "FragList.delete_first_entry();") == 1 &&
	      CountOf(letAllGo, "fragmentTypesByName.clear();") == 1,
	      "the level's end (DeallocateAllFragments) empties the list and the set together");
	Check(CountOf(loader, "FragList.delete_entry(") == 0 && CountOf(loader, "FragList.add_entry_") == 0,
	      "nothing else adds to the list or takes from it");
	Check(CountOf(apply, "_stricmp") == 0 && CountOf(setup, "_stricmp") == 0 && CountOf(apply, "LIF<") == 0 && CountOf(setup, "LIF<") == 0,
	      "ApplyFragTypeToShape and SetupFragmentType walk no list: each asks the set");
}

// ---- 4. the time, for the named shapes

// Which of 64 lists the game put a name in, before the names were kept sorted (ShapeInMSL::HashNameFunc, as it was): its letters made
// capitals, added up, and the last 6 bits kept. A level file could choose its names so that every one went in the same list.
static int OldListOf(std::string const &name)
{
	unsigned int sum = 0;

	for (char const c : name)
	{
		sum += (unsigned char)toupper((unsigned char)c);
	}

	return (int)(sum & 63);
}

// A name the old table put in list: a letter, n in 7 digits, then one sign from '!' to '`', picked so the letters add up to list.
// Those are 64 signs in a row, and none is a small letter, so making capitals changes none of them.
static std::string NameInOldList(int list, char first, int n)
{
	std::string const name = NameOf(first, n);

	for (int sign = '!'; sign <= '`'; sign++)
	{
		if (OldListOf(name + (char)sign) == list)
		{
			return name + (char)sign;
		}
	}

	return name;
}

static double SecondsForNames(int count, char const *name)
{
	int const list = 5;
	std::vector<std::pair<int, std::string>> const objects((size_t)count, std::make_pair(0, NameInOldList(list, 'o', 0)));
	std::vector<std::string> pieces;

	for (int i = 1; i <= count; i++)
	{
		pieces.push_back(NameInOldList(list, 'p', i));
	}

	std::string const path = Written(name, LevelOfPlacedObjects(1, objects, pieces));
	LoadedLevel level;
	double seconds = -1;
	bool const loaded = LoadAndCopy(path, level, &seconds) && level.copies.size() == (size_t)count;

	EndLevel(level);
	remove(path.c_str());
	return loaded ? seconds : -1;
}

static void TestTheTimeForNames()
{
	puts("4. The time, for the named shapes:");

	int const Few = 2048;
	int const Many = 8 * Few;

	double const forFew = SecondsForNames(Few, "few_names.rif");
	double const forMany = SecondsForNames(Many, "many_names.rif");

	printf("    %d: %.4f s; %d: %.4f s; %.1f times as long\n", Few, forFew, Many, forMany, forFew > 0 ? forMany / forFew : 0);

	double const mostForMany = 1.0 * SanitizerSlowerBy;

	Check(forFew > 0 && forMany > 0 && forMany < 24.0 * forFew + 0.01,
	      "copies of a placed object, all named after it, and as many pieces asking for names the old table put in the same list: eight "
	      "times as many of each take less than 24 times as long, and 10 ms more");
	Check(forMany >= 0 && forMany < mostForMany, "  and less than " + std::to_string(mostForMany) + " s" + SanitizerSays);
}

// ---- 5. what a name finds

static void TestWhatNamesFind()
{
	puts("5. What a name finds:");

	{
		LoadedLevel level;
		std::string const path = Written("crates.rif", LevelOfPlacedObjects(3, { { 0, "Crate" }, { 1, "CRATE" }, { 2, "crate" } },
		                                                                    { "cRaTe", "nothing" }));
		bool const loaded = LoadAndCopy(path, level) && level.places.size() == 3;

		Check(loaded, "a level of three shapes, each used by a placed object, loads");

		if (loaded)
		{
			int const first = level.places[0];
			int const second = level.places[1];
			int const third = level.places[2];

			Check(GetLoadedShapeMSL("crate") == first && GetLoadedShapeMSL("CRATE") == first && GetLoadedShapeMSL("Crate") == first,
			      "three copies named Crate, CRATE and crate: each of the three names finds the first one added");
			Check(GetLoadedShapeMSL("Crat") == GLS_NOTINLIST && GetLoadedShapeMSL("Crate_") == GLS_NOTINLIST &&
			      GetLoadedShapeMSL("") == GLS_NOTINLIST, "Crat, Crate_ and no name at all find none");

			SHAPEFRAGMENTDESC const *const pieces = level.copies[0]->sh_fragdesc;

			Check(pieces && pieces->sh_frags && pieces->sh_frags[0].ShapeIndex == first && pieces->sh_frags[1].ShapeIndex == -1,
			      "a fragment type's pieces, cRaTe and nothing, find the first Crate, and the one whose name finds none is left out");

			DeallocateLoadedShapeMSL(level.h, third);
			Check(GetLoadedShapeMSL("crate") == first, "taking out the last one added leaves the first one found");
			DeallocateLoadedShapeMSL(level.h, first);
			Check(GetLoadedShapeMSL("crate") == second, "taking out the first one, the next one added is found");
			DeallocateLoadedShapeMSL(level.h, second);
			Check(GetLoadedShapeMSL("crate") == GLS_NOTINLIST, "and with all three taken out, none");
		}

		EndLevel(level);
		remove(path.c_str());
	}

	{
		LoadedLevel level;
		std::string const path = Written("one_crate.rif", LevelOfPlacedObjects(1, { { 0, "Crate" } }, {}));
		bool const loaded = LoadAndCopy(path, level) && level.places.size() == 1 && GetLoadedShapeMSL("Crate") == level.places[0];

		EndLevel(level);
		Check(loaded && GetLoadedShapeMSL("Crate") == GLS_NOTINLIST, "once a level ends, its names are gone: Crate, found before, finds none");
		remove(path.c_str());
	}
}

// ---- 6. the game's own text, for the named shapes

static void TestTheNamesText()
{
	puts("6. The game's own text, for the named shapes:");

	std::string const loader = ReadSourceFile("avpx/engine/files/chunk_load.cpp");
	std::string const getByName = FunctionText(loader, "ShapeInMSL const *ShapeInMSL::GetByName(char const *nam)\n{");
	std::string const add = FunctionText(loader, "void ShapeInMSL::AddToHashTables()\n{");
	std::string const takeOut = FunctionText(loader, "void ShapeInMSL::RemoveFromHashTables()\n{");
	std::string const purge = FunctionText(loader, "void ShapeInMSL::PurgeMSLShapeList()\n{");

	Check(!getByName.empty() && !add.empty() && !takeOut.empty() && !purge.empty(), "the four functions are found");
	Check(CountOf(add, "name_place = by_name.emplace(") == 1, "a name goes into the set as it goes into the tables, and its place is kept");
	Check(CountOf(takeOut, "by_name.erase(name_place);") == 1, "  and it comes out by that place: that very one, never another of its name");
	Check(CountOf(purge, "by_name.clear();") == 1, "the level's end empties the set with the tables");
	Check(CountOf(loader, "by_name.emplace(") == 1 && CountOf(loader, "by_name.erase(") == 1 && CountOf(loader, "by_name.clear(") == 1,
	      "nothing else adds to the set or takes from it");
	Check(CountOf(getByName, "LIF<") == 0 && CountOf(getByName, "by_name.lower_bound(nam)") == 1,
	      "GetByName walks no list: it asks the set for the first one of the name");
	Check(CountOf(loader, "hash_name") == 0 && CountOf(loader, "HashNameFunc") == 0, "no list picked by a name's letters is left");
}

int main()
{
	// Every line goes out as soon as it's printed, so the last line shown is always the last step reached
	setvbuf(stdout, NULL, _IONBF, 0);

	if (!CreateDirectoryA(folder.c_str(), NULL))
	{
		printf("  FAILED  the test couldn't make its own folder %s (a folder of that name may be left from an earlier run)\n", folder.c_str());
		return 1;
	}

	TestTheTime();
	TestWhatIsFound();
	TestTheText();
	TestTheTimeForNames();
	TestWhatNamesFind();
	TestTheNamesText();

	RemoveDirectoryA(folder.c_str());

	printf("%d checks, %s\n", checksRun, checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
