// The shape copies test: a level file whose shapes, copied once for each object that uses them, would take more memory than one level
// may have is refused as it's loaded, and a level that fits loads. Written 2026-12-06 for the AvP port.
//
// THE PROBLEM. The game draws a level from its own copy of each shape, and makes a copy for every object that uses it (copy_rif_data,
// projload.cpp), so one shape named by many objects is copied many times. 16,000 objects of one shape of 10,000 points, in a file of
// 2.9 MB, asked for 1.9 GB before the game stopped with its out-of-memory message, and 174,000 objects of a shape of 315 points (one of
// the game's own) the same. Nothing crashed, but nothing refused the level either. Now the loaders add up what the copies can take
// before anything is copied (ShapeCopyBytes, chunk_load.cpp), and refuse a file whose total is more than MostShapeCopyBytesForALevel
// (chunk.hpp).
//
// WHAT IT TESTS
//
//   1. The sums the count adds up with (BytesPlus and BytesTimes, chunk_load.hpp): a sum or a product too big to hold stays at the
//      largest number there is, and never comes back round to a small one; one that fits is exact.
//   2. The most (CheckShapeCopyBytes, chunk.cpp): a total of MostShapeCopyBytesForALevel passes and leaves the file as it was; one byte
//      more refuses the file, and the log says why, with the total and the most.
//   3. Made-up levels, written as files in a folder of the test's own and loaded by the game's own loaders: try_load_rif (what the game
//      and the editor load a level with) and load_rif_non_env (what the game loads a model with). Each level is one shape, numbered 0,
//      and objects that all use it:
//      - 16,000 objects of a shape of 10,000 points (the most a shape may have), a file of 1.6 MB, and 174,000 objects of a shape of
//        315 points, a file of 15 MB (the two made-up levels that ran out of memory, above): both refused by both loaders, and the log
//        says why;
//      - 500 objects of the shape of 315 points, which counts about as much as the game's biggest level (Vaults, 9.5 MB): loads;
//      - at the edge, as many objects of that shape as fit the most: loads, and one more object is refused.
//   4. The count itself: each object adds one copy of its shape, and a shape no object uses is counted once, as the game copies it once.
//      And it's never less than what the copies ask for: the game's own copy (copy_to_mainshapelist, and the list of the polygons' facts
//      copy_rif_data adds to a level's shape) of a 3-object level asks the game's pool for no more than its count. (Every one of the
//      game's 93 level and model files was measured the same way when the most was set: chunk.hpp.)
//
// RED FIRST: on 88217a12 with this change but without its two calls in the loaders (so both load every file, as they did), the 12
// checks that the three made-up levels past the most are refused, by each loader, with the line in the log, fail, and the rest pass.
//
// HOW IT RUNS: tests/build.ps1 builds it from shape_copies_test.args. Every check prints a line, and the program gives back 0 only if they
// all pass. The folder it writes in is made inside the folder it runs in, and named by its own process number.
#include <windows.h>
#include <chrono>
#include <limits.h>
#include <memory>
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
#include "mempool.h"
#include "mishchnk.hpp"
#include "module.h"
#include "surface_normals.h"
#include "texture_animation.h"

// ---- stand-ins for the parts of the game the loader calls

// What the loader writes in the log as an error, kept so the test can read it
static std::vector<std::string> logLines;

void LogErrorStringC(const char *line)
{
	logLines.push_back(line ? line : "");
}

// The loader opens its file through this. Here it's Windows' own CreateFile, as it is in the game (utilities.cpp), so the loader reads
// real files, with the same settings the game gives.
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

// The model loader (load_rif_non_env) shows a refused file's message and stops the game. Here, while stopsAllowed is on, a stop is
// counted and the loader goes on to give back its refusal, as it does after the stop; any other stop (the memory code's, when the
// computer runs out) stops the test.
static bool stopsAllowed = false;
static int stopsAsked = 0;

void avp_MessageBox(const char *message, int)
{
	if (!stopsAllowed)
	{
		puts(message);
	}
}

void avp_exit(int code)
{
	if (!stopsAllowed)
	{
		exit(code);
	}

	stopsAsked++;
}

void ChangeWindowsSize(uint32_t, uint32_t)
{
}

// The memory code tells the game's sounds about memory that's about to go. There are no sounds in this test.
void Sound_ForgetAddressesInside(const void *, size_t)
{
}

// The loader can do far more than this test asks of it. All of that needs these to exist, and none of it runs here.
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

// The game's main list of shapes, with a place for each copy test 4 makes
static int const shapePlacesInAll = 64;
static SHAPEHEADER *shapePlaces[shapePlacesInAll];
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

// The game's pool, which the copies take their memory from (mempool.cpp). Every byte asked is counted, as the game's own pool hands out
// exactly what it's asked for. A level's memory all goes at once when the level ends, so nothing asks for it back.
static long long poolAsked = 0;

void *PoolAllocateMem(size_t amount)
{
	alignas(8) static char pool[1024 * 1024];
	static size_t used = 0;

	size_t const rounded = (amount + 7) / 8 * 8;

	if (rounded > sizeof(pool) - used)
	{
		puts("  FAILED  the test's memory ran out");
		exit(1);
	}

	void *const memory = pool + used;
	used += rounded;
	poolAsked += (long long)amount;
	return memory;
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

static std::string Number(unsigned long long number)
{
	return std::to_string(number);
}

// ---- making level files

typedef std::vector<char> Bytes;

static void PutInt(Bytes &to, int number)
{
	char const *const bytes = (char const *)&number;
	to.insert(to.end(), bytes, bytes + sizeof(number));
}

static void PutFloat(Bytes &to, float number)
{
	char const *const bytes = (char const *)&number;
	to.insert(to.end(), bytes, bytes + sizeof(number));
}

static void SetInt(Bytes &in, size_t at, int number)
{
	memcpy(in.data() + at, &number, sizeof(number));
}

static void SetFloat(Bytes &in, size_t at, float number)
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

// The level's one shape, numbered 0. Point i is at (i, i % 2, 0), inside the shape's box, and each point has a normal. Each polygon is
// the triangle of the first three points, plain (not textured), with a normal of its own.
static void AddShape(Bytes &to, int points, int polygons)
{
	Bytes header(68, 0);           // the header: its flags, its lock name, then its numbers (Shape_Header_Chunk, chunk_shape.cpp)
	SetInt(header, 24, points);
	SetInt(header, 28, polygons);
	SetFloat(header, 32, (float)points);   // its radius
	SetInt(header, 36, points);    // the box: the largest x, then the smallest, and the same for y and z
	SetInt(header, 44, 1);

	Bytes places;
	Bytes pointNormals;

	for (int i = 0; i < points; i++)
	{
		PutInt(places, i);
		PutInt(places, i % 2);
		PutInt(places, 0);
		PutFloat(pointNormals, 0.0f);
		PutFloat(pointNormals, 0.0f);
		PutFloat(pointNormals, 1.0f);
	}

	Bytes triangles;
	Bytes polygonNormals;

	for (int i = 0; i < polygons; i++)
	{
		PutInt(triangles, I_Polygon);   // its kind
		PutInt(triangles, i);           // its normal's place
		PutInt(triangles, 0);           // its flags
		PutInt(triangles, 0);           // its colour
		PutInt(triangles, 0);           // its corners, then -1 after the last, and -1 for the place it doesn't use
		PutInt(triangles, 1);
		PutInt(triangles, 2);
		PutInt(triangles, -1);
		PutInt(triangles, -1);
		PutFloat(polygonNormals, 0.0f);
		PutFloat(polygonNormals, 0.0f);
		PutFloat(polygonNormals, 1.0f);
	}

	Bytes shape;
	AddChunk(shape, "SHPHEAD1", header);
	AddChunk(shape, "SHPRAWVT", places);
	AddChunk(shape, "SHPVNORM", pointNormals);

	if (polygons)
	{
		AddChunk(shape, "SHPPOLYS", triangles);
		AddChunk(shape, "SHPPNORM", polygonNormals);
	}

	AddChunk(to, "REBSHAPE", shape);
}

// count objects, each with only its header, all named a and all using shape 0 (Object_Header_Chunk, chunk_object.cpp)
static void AddObjects(Bytes &to, int count)
{
	Bytes header(64, 0);
	SetInt(header, 48, -1);   // its number among the level's objects: none
	SetInt(header, 56, 0);    // the number of its shape
	header[60] = 'a';         // its name, then 0s to a multiple of 4 bytes

	Bytes object;
	AddChunk(object, "OBJHEAD1", header);

	Bytes one;
	AddChunk(one, "RBOBJECT", object);

	to.reserve(to.size() + one.size() * (size_t)count);

	for (int i = 0; i < count; i++)
	{
		to.insert(to.end(), one.begin(), one.end());
	}
}

// A whole level file: its level environment (REBENVDT, which every file the game loads has to hold), the shape, then the objects
static Bytes LevelFile(int objects, int points, int polygons)
{
	Bytes holds;
	AddChunk(holds, "REBENVDT", Bytes());
	AddShape(holds, points, polygons);
	AddObjects(holds, objects);

	Bytes file;
	AddChunk(file, "REBINFF2", holds);
	return file;
}

// The made-up levels' two shapes: the most points a shape may have (maxrotpts), and as many as one of the game's own module shapes
static int const mostPoints = 16384;
static int const levelPoints = 315;
static int const levelPolygons = 100;

static bool Write(std::string const &path, Bytes const &bytes)
{
	FILE *const file = fopen(path.c_str(), "wb");

	if (!file)
	{
		return false;
	}

	size_t const written = fwrite(bytes.data(), 1, bytes.size(), file);
	return fclose(file) == 0 && written == bytes.size();
}

// The folder for this run's files, ending in a backslash. It's inside the folder the test runs in, and named by nothing but this program's
// number, as level_file_sum_test's is, so every file the test writes, reads and deletes is a name it built itself, in a folder it made.
static std::string const folder = "shape_copies_test_files_" + std::to_string(GetCurrentProcessId()) + "\\";

// A made-up level written in the folder, under this name: its path, or "" if it couldn't be written
static std::string LevelAt(char const *name, int objects, int points, int polygons)
{
	std::string const path = folder + name;
	Bytes const bytes = LevelFile(objects, points, polygons);
	bool const written = Write(path, bytes);

	Check(written, std::string("the level ") + name + " is written: " + Number(objects) + " objects of a shape of " + Number(points) +
	      " points, " + Number(bytes.size()) + " bytes");
	return written ? path : "";
}

// ---- loading them

static double SecondsSince(std::chrono::steady_clock::time_point start)
{
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// The line the log gets when a file is refused for what its shapes would take
static std::string RefusalLine(unsigned long long bytes)
{
	return "level: its shapes, copied once for each object that uses them, could take " + Number(bytes) + " bytes of memory, more than the " +
	       Number(MostShapeCopyBytesForALevel) + " one level may have, so the level is refused";
}

// What a file's shapes count once copied (ShapeCopyBytes), read by the game's own reader; the largest number there is if the reader
// refuses it
static unsigned long long CountOf(std::string const &path)
{
	std::unique_ptr<File_Chunk> const file(new File_Chunk(path.c_str()));
	return file->error_code == 0 ? ShapeCopyBytes(file.get()) : ULLONG_MAX;
}

// Whether a file loads through try_load_rif, the loader the game and the editor load a level with. One that loads is let go again.
static bool LevelLoads(std::string const &path)
{
	auto const start = std::chrono::steady_clock::now();
	RIFFHANDLE const h = try_load_rif(path.c_str());
	bool const loaded = h != INVALID_RIFFHANDLE;

	printf("          (try_load_rif took %.2f s)\n", SecondsSince(start));

	if (loaded)
	{
		undo_rif_load(h);
	}

	return loaded;
}

// Whether a file loads through load_rif_non_env, the loader the game loads a model with, which stops the game for a refused file
// (stopsAsked counts it here). One that loads is let go again.
static bool ModelLoads(std::string const &path)
{
	auto const start = std::chrono::steady_clock::now();
	stopsAllowed = true;
	stopsAsked = 0;
	RIFFHANDLE const h = load_rif_non_env(path.c_str());
	stopsAllowed = false;
	bool const loaded = h != INVALID_RIFFHANDLE;

	printf("          (load_rif_non_env took %.2f s)\n", SecondsSince(start));

	if (loaded)
	{
		undo_rif_load(h);
	}

	return loaded;
}

// ---- 1. the sums

static void TestTheSums()
{
	printf("The sums the count adds up with:\n");

	unsigned long long const most = ULLONG_MAX;
	unsigned long long const twoTo32 = 1ULL << 32;

	Check(BytesPlus(1, 2) == 3 && BytesPlus(most - 1, 1) == most, "a sum that fits is exact, up to the largest number there is");
	Check(BytesPlus(most - 1, 2) == most && BytesPlus(2, most - 1) == most, "one past it stays at it, never coming round to 0");
	Check(BytesPlus(most, most) == most, "and so does the largest number added to itself");
	Check(BytesTimes(0, most) == 0 && BytesTimes(most, 0) == 0 && BytesTimes(most, 1) == most, "a product with 0 is 0, and with 1 the number");
	Check(BytesTimes(twoTo32, twoTo32 - 1) == most - (twoTo32 - 1) && BytesTimes(3, most / 3) == most / 3 * 3,
	      "a product that fits is exact, up to the largest it can be");
	Check(BytesTimes(twoTo32, twoTo32) == most && BytesTimes(3, most / 3 + 1) == most,
	      "one too big to hold stays at the largest number there is (2^32 x 2^32 would come round to 0)");
}

// ---- 2. the most

static void TestTheMost()
{
	printf("The most one level's shapes may take once copied, %llu bytes:\n", MostShapeCopyBytesForALevel);

	std::string const path = LevelAt("one.rif", 1, levelPoints, levelPolygons);
	std::unique_ptr<File_Chunk> const file(new File_Chunk(path.c_str()));
	size_t const linesBefore = logLines.size();

	Check(file->error_code == 0, "a level of one object loads");
	Check(CheckShapeCopyBytes(file.get(), MostShapeCopyBytesForALevel) && file->error_code == 0 && logLines.size() == linesBefore,
	      "a total of the most passes, and leaves the file as it was, with nothing in the log");
	Check(!CheckShapeCopyBytes(file.get(), MostShapeCopyBytesForALevel + 1) && file->error_code != 0,
	      "one byte more refuses the file");
	Check(logLines.size() == linesBefore + 1 && logLines.back() == RefusalLine(MostShapeCopyBytesForALevel + 1),
	      "and the log says why, with the total and the most");
	remove(path.c_str());
}

// ---- 3. made-up levels

static void TestTheMadeUpLevels()
{
	printf("Made-up levels, loaded by the game's loaders:\n");

	struct Level
	{
		char const *name;
		int objects;
		int points;
		bool loads;
	};

	// The edge: as many objects of the level's shape as fit the most, and one more
	unsigned long long const oneObject = CountOf(LevelAt("count.rif", 1, levelPoints, levelPolygons));
	int const fit = oneObject ? (int)(MostShapeCopyBytesForALevel / oneObject) : 0;
	remove((folder + "count.rif").c_str());

	Level const levels[] = {
		{ "many_big.rif", 16000, mostPoints, false },
		{ "most_small.rif", 174000, levelPoints, false },
		{ "game_sized.rif", 500, levelPoints, true },
		{ "at_the_most.rif", fit, levelPoints, true },
		{ "past_the_most.rif", fit + 1, levelPoints, false },
	};

	for (Level const &level : levels)
	{
		std::string const path = LevelAt(level.name, level.objects, level.points, levelPolygons);
		unsigned long long const count = CountOf(path);
		std::string const counted = " (" + Number(count) + " bytes counted)";

		if (level.loads)
		{
			Check(LevelLoads(path), std::string(level.name) + " loads as a level" + counted);
			Check(ModelLoads(path) && stopsAsked == 0, std::string(level.name) + " loads as a model");
			continue;
		}

		size_t const linesBefore = logLines.size();

		Check(!LevelLoads(path), std::string(level.name) + " is refused as a level" + counted);
		Check(logLines.size() > linesBefore && logLines.back() == RefusalLine(count), "and the log says why");

		size_t const linesThen = logLines.size();

		Check(!ModelLoads(path) && stopsAsked == 1, std::string(level.name) + " is refused as a model, and the game stopped");
		Check(logLines.size() > linesThen && logLines.back() == RefusalLine(count), "and the log says why");
	}

	for (Level const &level : levels)
	{
		remove((folder + level.name).c_str());
	}
}

// ---- 4. the count

static void TestTheCount()
{
	printf("The count:\n");

	std::string const none = LevelAt("none.rif", 0, levelPoints, levelPolygons);
	std::string const one = LevelAt("one.rif", 1, levelPoints, levelPolygons);
	std::string const three = LevelAt("three.rif", 3, levelPoints, levelPolygons);
	unsigned long long const ofOne = CountOf(one);
	unsigned long long const ofThree = CountOf(three);

	Check(ofOne > 0 && ofThree == 3 * ofOne, "each object adds one copy of its shape: 3 objects count 3 times what 1 does (" + Number(ofThree) +
	      " and " + Number(ofOne) + " bytes)");
	Check(CountOf(none) == ofOne, "a shape no object uses is counted once, as it's copied once");

	// The copies of the 3-object level, as copy_rif_data makes them for a level's own shape
	RIFFHANDLE const h = try_load_rif(three.c_str());
	Check(h != INVALID_RIFFHANDLE, "the level of 3 objects loads");

	if (h != INVALID_RIFFHANDLE)
	{
		h->palparent = h->envd;
		load_rif_bitmaps(h, CCF_ENVIRONMENT);

		List<Shape_Chunk *> shapes;
		h->fc->list_shapes(&shapes);
		Shape_Chunk *const shape = shapes.size() ? shapes.first_entry() : 0;
		long long const poolBefore = poolAsked;
		int copies = 0;

		if (shape)
		{
			for (CLIF<Object_Chunk *> object(&shape->list_assoc_objs()); !object.done(); object.next())
			{
				CTM_ReturnType const copied = copy_to_mainshapelist(h, shape, CCF_ENVIRONMENT, &object()->object_data);
				PoolAllocateMem(mainshapelist[copied.main_list_pos]->numitems * sizeof(SurfacePolygon));
				copies++;
			}
		}

		long long const asked = poolAsked - poolBefore;

		Check(copies == 3 && asked > 0, "the game's copy makes a copy for each of the 3 objects, asking its pool for " + Number(asked) + " bytes");
		Check(asked > 0 && (unsigned long long)asked <= ofThree, "and the count is never less than that");
		undo_rif_load(h);
	}

	remove(none.c_str());
	remove(one.c_str());
	remove(three.c_str());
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

	TestTheSums();
	TestTheMost();
	TestTheMadeUpLevels();
	TestTheCount();

	RemoveDirectoryA(folder.c_str());

	printf("%d checks, %s\n", checksRun, checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
