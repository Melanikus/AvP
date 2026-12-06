// The hierarchy lookups test: a level file's hierarchies find the objects their sections name in a time that grows with their number,
// not with its square, and they find the objects they found before.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A hierarchy (OBJCHIER) is a tree of sections, each itself an OBJCHIER, and each section's data (OBJHIERD) names an object (RBOBJECT)
// of the file. Once every chunk of the file is made, each section finishes loading (post_input_processing) by finding its object: the
// first of the file's objects, in the order of its list, whose name is exactly the section's, or none. It did that by walking the
// file's whole list of chunks, so a file of N hierarchies took N x N steps. A file may hold MostChunksInALevel chunks (chunk.hpp), and
// with that many, loading would take minutes (measured 2026-12-06 with the game's loader on copies of a hierarchy from the game's own
// files: 16,384 of them took 14 seconds, 32,768 took 60). So the file sorts its objects by name once, while its chunks finish loading,
// and each section finds its object there (File_Chunk::find_object_while_loading, mishchnk.cpp).
//
// 1. The time: a file of Few hierarchies, each section naming the one object, then one of eight times as many (Many). Many take less
//    than 24 times as long as Few, and 10 ms more (one step each would take 8 times as long, and walking the list 64), and less than a
//    second.
// 2. What is found: the first object in the file's list with exactly the section's name, or none, as the rule the game has always
//    kept (SectionsByTheRule):
//    a. for many objects of two names, one after the other, so that a sort that didn't keep the order of equal names would be seen;
//    b. for each section asked again once the file has loaded, the way any code may ask it later;
//    c. for an object added to the file after it has loaded: a section asked again finds it, so the sorted list isn't used once the
//       loading is over, and the file's list is walked, as it always was;
//    d. for hierarchies in a file whose outermost chunk isn't a level file's (File_Chunk), which has no sorted list, so its sections
//       walk its list. That chunk is made over memory that isn't 0, as big as a level file's outermost chunk, so code that took it
//       for one would read that memory as a sorted list, not find a 0 there by chance;
//    e. for many small files chosen at random, with names that start alike, names no object has, and an empty name.
//
// The bytes are built in memory. No level file is written or read.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles it with tests/hierarchy_lookups_test.args, the game's own settings and its real chunk code. It prints a line
// for each check and ends "N checks, M failed", with a non-zero result if any failed.

#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "chunk_object.hpp"
#include "hierarchy_chunk.hpp"

// The chunk code can open files and stop the game through these, from other parts of the game. This test only gives it bytes in memory.
HANDLE avp_CreateFile(const char *, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
{
	return INVALID_HANDLE_VALUE;
}

DWORD avp_GetFileAttributes(const char *)
{
	return INVALID_FILE_ATTRIBUTES;
}

void avp_MessageBox(const char * message, int)
{
	puts(message);
}

void avp_exit(int code)
{
	exit(code);
}

// The level's log: the last line is kept, and shown when a file this test builds is refused
static char lastLogLine[512] = { 0 };

void LogErrorStringC(const char * line)
{
	memset(lastLogLine, 0, sizeof(lastLogLine));
	snprintf(lastLogLine, sizeof(lastLogLine) - 1, "%s", line ? line : "");
}

void Sound_ForgetAddressesInside(const void *, size_t)
{
}

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, char const * what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);
	checksRun++;

	if (!passed)
	{
		checksFailed++;
	}
}

static int const ChunkHeaderBytes = 12;

// Bytes of a level file, built one chunk at a time. A chunk that holds chunks is opened, filled and closed, and its size is written
// when it's closed.
class Bytes
{
public:
	// A chunk with this name and these bytes of its own
	void Put(char const * name, void const * data, int dataBytes)
	{
		int const at = Open(name);

		if (dataBytes > 0)
		{
			bytes.insert(bytes.end(), (char const *)data, (char const *)data + dataBytes);
		}

		Close(at);
	}

	// A chunk with this name, which holds the chunks put until Close is given what this gives back
	int Open(char const * name)
	{
		int const at = (int)bytes.size();

		bytes.resize(bytes.size() + ChunkHeaderBytes);
		memcpy(bytes.data() + at, name, 8);
		return at;
	}

	void Close(int at)
	{
		int const size = (int)bytes.size() - at;

		memcpy(bytes.data() + at + 8, &size, sizeof(size));
	}

	std::vector<char> bytes;
};

static void PutInt(std::vector<char> & data, int at, int value)
{
	memcpy(data.data() + at, &value, sizeof(value));
}

// A shape (REBSHAPE) with a header and no points and no polygons, the shape numbered 0: all its header's numbers 0
static void PutShape(Bytes & file)
{
	int const shape = file.Open("REBSHAPE");
	std::vector<char> header(68, 0);

	file.Put("SHPHEAD1", header.data(), (int)header.size());
	file.Close(shape);
}

// An object (RBOBJECT) of the shape numbered 0, with its header (OBJHEAD1): 60 bytes of numbers, then its name. The numbers are all 0
// but its index, which is -1 (no index yet, as the original tools could leave it).
static void PutObject(Bytes & file, char const * name)
{
	int const object = file.Open("RBOBJECT");
	std::vector<char> header(60 + ((strlen(name) + 4) & ~(size_t)3), 0);

	PutInt(header, 48, -1);
	memcpy(header.data() + 60, name, strlen(name));
	file.Put("OBJHEAD1", header.data(), (int)header.size());
	file.Close(object);
}

// A hierarchy (OBJCHIER) holding one section, itself an OBJCHIER, whose data (OBJHIERD) names an object: no numbers of its own (a
// count of 0), then the name
static void PutHierarchy(Bytes & file, char const * objectName)
{
	int const hierarchy = file.Open("OBJCHIER");
	int const section = file.Open("OBJCHIER");
	std::vector<char> data(4 + ((strlen(objectName) + 4) & ~(size_t)3), 0);

	memcpy(data.data() + 4, objectName, strlen(objectName));
	file.Put("OBJHIERD", data.data(), (int)data.size());
	file.Close(section);
	file.Close(hierarchy);
}

// A level file of a shape numbered 0, objects of it with these names, then hierarchies whose sections name these
static std::vector<char> HierarchiesFile(std::vector<char const *> const & objectNames, std::vector<char const *> const & sectionNames)
{
	Bytes file;

	PutShape(file);

	for (size_t i = 0; i < objectNames.size(); i++)
	{
		PutObject(file, objectNames[i]);
	}

	for (size_t i = 0; i < sectionNames.size(); i++)
	{
		PutHierarchy(file, sectionNames[i]);
	}

	return file.bytes;
}

// Makes each chunk at the top of these bytes in this chunk, one after the other, as a level file is read (File_Chunk, mishchnk.cpp)
static void MakeChunks(Chunk_With_Children & outermost, std::vector<char> const & bytes)
{
	size_t at = 0;

	while (at + ChunkHeaderBytes <= bytes.size() && !outermost.error_code)
	{
		int size = 0;

		memcpy(&size, bytes.data() + at + 8, sizeof(size));
		outermost.DynCreate(bytes.data() + at);
		at += (size_t)size;
	}
}

static double SecondsNow()
{
	LARGE_INTEGER now, perSecond;

	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&perSecond);
	return (double)now.QuadPart / (double)perSecond.QuadPart;
}

// Makes a file of these bytes, then times its loading's last step, post_input_processing, where the lookups are. The best of three,
// each from a new file. Gives back -1 if a file is refused.
static double SecondsToFinishLoading(std::vector<char> const & bytes)
{
	double best = 1e9;

	for (int run = 0; run < 3; run++)
	{
		File_Chunk file;
		Parent_File = &file;

		MakeChunks(file, bytes);

		double const start = SecondsNow();

		if (!file.error_code)
		{
			file.post_input_processing();
		}

		double const took = SecondsNow() - start;

		Parent_File = 0;

		if (file.error_code)
		{
			printf("    a file was refused: %s\n", lastLogLine);
			return -1;
		}

		if (took < best)
		{
			best = took;
		}
	}

	return best;
}

// The two sizes the timed check loads (see 1 at the top). Fixed numbers, so the test asks the same of every build whatever the most
// chunks a file may make; the bigger file, Many hierarchies of three chunks each, has to fit under that most.
static int const Few = 2048;
static int const Many = 8 * Few;
static_assert(3 * Many + 16 <= MostChunksInALevel, "the test's bigger file has to fit under the most chunks a file may make");

// ---- 1. The time ----

static void TestManyHierarchies()
{
	puts("1. the time");

	std::vector<char const *> const oneObject(1, "object");

	double const forFew = SecondsToFinishLoading(HierarchiesFile(oneObject, std::vector<char const *>(Few, "object")));
	double const forMany = SecondsToFinishLoading(HierarchiesFile(oneObject, std::vector<char const *>(Many, "object")));
	char line[300];

	printf("    %d: %.4f s; %d: %.4f s; %.1f times as long\n", Few, forFew, Many, forMany, forFew > 0 ? forMany / forFew : 0);

	snprintf(line, sizeof(line), "hierarchies, each section naming the one object: eight times as many take less than 24 times as long, "
	         "and 10 ms (walking the list took 64)");
	Check(forFew > 0 && forMany > 0 && forMany < 24.0 * forFew + 0.01, line);
	Check(forMany >= 0 && forMany < 1.0, "  and less than a second");
}

// ---- 2. What is found ----

static int const NoObject = -1;
static int const FileRefused = -2;
static int const NotInTheList = -3;

// The places, in its list of objects, of the objects the sections under this chunk found (each section's data, then the sections
// inside it, as the file gives them): NoObject for none, NotInTheList for one that isn't the file's (never right). With askAgain, each
// section looks again first, the way any code may ask it later.
static void Found(Chunk_With_Children * holder, std::vector<Chunk *> const & objects, bool askAgain, std::vector<int> & found)
{
	List<Chunk *> data;
	holder->lookup_child("OBJHIERD", data);

	for (LIF<Chunk *> each(&data); !each.done(); each.next())
	{
		Object_Hierarchy_Data_Chunk * const section = (Object_Hierarchy_Data_Chunk *)each();

		if (askAgain)
		{
			section->find_object_for_this_section();
		}

		size_t const place = (size_t)(std::find(objects.begin(), objects.end(), (Chunk *)section->object) - objects.begin());

		found.push_back(section->object == 0 ? NoObject : place < objects.size() ? (int)place : NotInTheList);
	}

	List<Chunk *> inner;
	holder->lookup_child("OBJCHIER", inner);

	for (LIF<Chunk *> each(&inner); !each.done(); each.next())
	{
		Found((Chunk_With_Children *)each(), objects, askAgain, found);
	}
}

static std::vector<Chunk *> ObjectsOf(Chunk_With_Children & outermost)
{
	List<Chunk *> made;
	std::vector<Chunk *> objects;

	outermost.lookup_child("RBOBJECT", made);

	for (LIF<Chunk *> each(&made); !each.done(); each.next())
	{
		objects.push_back(each());
	}

	return objects;
}

// Loads a level file of these bytes, and gives back what each section found, in the order of the file, or one FileRefused if the
// file is refused. With askAgain, each section asks again once the file has loaded, and the second answer is given. With laterName,
// an object of that name is added to the file once it has loaded, before the sections ask again.
static std::vector<int> SectionsFound(std::vector<char> const & bytes, bool askAgain, char const * laterName = 0)
{
	std::vector<int> found;
	File_Chunk file;
	Parent_File = &file;

	MakeChunks(file, bytes);

	if (!file.error_code)
	{
		file.post_input_processing();
	}

	if (!file.error_code && laterName)
	{
		Bytes later;

		PutObject(later, laterName);
		file.DynCreate(later.bytes.data());
	}

	Parent_File = 0;

	if (file.error_code)
	{
		found.push_back(FileRefused);
		return found;
	}

	Found(&file, ObjectsOf(file), askAgain, found);
	return found;
}

// The rule the game has always kept (Object_Hierarchy_Data_Chunk::find_object_for_this_section, as it was before 2026-12-06): a
// section takes the first object in the file's list whose name is exactly its own, or none
static std::vector<int> SectionsByTheRule(std::vector<char const *> const & objectNames, std::vector<char const *> const & sectionNames)
{
	std::vector<int> found;

	for (size_t s = 0; s < sectionNames.size(); s++)
	{
		int place = NoObject;

		for (size_t o = 0; o < objectNames.size() && place == NoObject; o++)
		{
			if (strcmp(objectNames[o], sectionNames[s]) == 0)
			{
				place = (int)o;
			}
		}

		found.push_back(place);
	}

	return found;
}

// A number from 0 to below, the same every run
static unsigned randomState = 20261206;

static int Random(int below)
{
	randomState = randomState * 1103515245u + 12345u;
	return (int)((randomState >> 16) % (unsigned)below);
}

static void TestTwoNames()
{
	// 200 objects named b, a, b, a...
	std::vector<char const *> twoNames;

	for (int i = 0; i < 200; i++)
	{
		twoNames.push_back(i % 2 ? "a" : "b");
	}

	std::vector<char const *> asked;
	asked.push_back("a");
	asked.push_back("b");
	asked.push_back("c");

	Check(SectionsFound(HierarchiesFile(twoNames, asked), false) == SectionsByTheRule(twoNames, asked),
	      "200 objects named b, a, b, a...: a finds the first a (place 1), b the first b (place 0), c none");
	Check(SectionsFound(HierarchiesFile(twoNames, asked), true) == SectionsByTheRule(twoNames, asked),
	      "  asked again once the file has loaded: the same");
}

static void TestAnObjectAddedLater()
{
	std::vector<char const *> objectNames;
	objectNames.push_back("a");

	std::vector<char const *> asked;
	asked.push_back("a");
	asked.push_back("late");

	// "late" is the second object once it's added: place 1
	std::vector<int> expected;
	expected.push_back(0);
	expected.push_back(1);

	std::vector<int> const duringTheLoad = SectionsFound(HierarchiesFile(objectNames, asked), false, "late");
	std::vector<int> const askedAgain = SectionsFound(HierarchiesFile(objectNames, asked), true, "late");

	Check(duringTheLoad.size() == 2 && duringTheLoad[0] == 0 && duringTheLoad[1] == NoObject,
	      "an object added once the file has loaded: while it loaded, the section naming it found none");
	Check(askedAgain == expected, "  asked again, it finds it: the file's list is walked once the loading is over");
}

// Hierarchies in a file whose outermost chunk is a hierarchy made in code, not a level file: its objects and hierarchies are made in it
// as a level file's are, and it finishes loading the same way. It's made over memory that isn't 0 (see 2d at the top).
alignas(File_Chunk) static char notALevelFile[sizeof(File_Chunk) + 64];

static void TestNotALevelFile()
{
	std::vector<char const *> objectNames;
	objectNames.push_back("b");
	objectNames.push_back("a");
	objectNames.push_back("a");

	std::vector<char const *> asked;
	asked.push_back("a");
	asked.push_back("b");
	asked.push_back("c");

	Bytes bytes;

	for (size_t i = 0; i < objectNames.size(); i++)
	{
		PutObject(bytes, objectNames[i]);
	}

	for (size_t i = 0; i < asked.size(); i++)
	{
		PutHierarchy(bytes, asked[i]);
	}

	memset(notALevelFile, 0x5A, sizeof(notALevelFile));

	Object_Hierarchy_Chunk & outermost = *new (notALevelFile) Object_Hierarchy_Chunk(0);
	std::vector<int> found;
	Parent_File = &outermost;

	MakeChunks(outermost, bytes.bytes);

	if (!outermost.error_code)
	{
		outermost.post_input_processing();
	}

	Parent_File = 0;

	if (!outermost.error_code)
	{
		Found(&outermost, ObjectsOf(outermost), false, found);
	}

	Check(!outermost.error_code && found == SectionsByTheRule(objectNames, asked),
	      "hierarchies whose outermost chunk isn't a level file's find the first of the name in its list, as before");

	outermost.~Object_Hierarchy_Chunk();
}

static void TestSmallFilesAtRandom()
{
	// Names that start alike, an empty one, and one an object has twice; sections ask for some no object has
	char const * const names[] = { "", "a", "b", "ab", "ba", "a" };
	char const * const askable[] = { "a", "b", "ab", "ba", "c" };
	int const cases = 1000;
	int casesWrong = 0;
	int filesRefused = 0;
	int sectionsWithAnObject = 0;

	for (int c = 0; c < cases; c++)
	{
		std::vector<char const *> objectNames(Random(7));
		std::vector<char const *> sectionNames(1 + Random(4));

		for (size_t i = 0; i < objectNames.size(); i++)
		{
			objectNames[i] = names[Random(6)];
		}

		for (size_t i = 0; i < sectionNames.size(); i++)
		{
			sectionNames[i] = askable[Random(5)];
		}

		std::vector<char> const bytes = HierarchiesFile(objectNames, sectionNames);
		std::vector<int> const made = SectionsFound(bytes, false);
		std::vector<int> const expected = SectionsByTheRule(objectNames, sectionNames);

		if (!made.empty() && made[0] == FileRefused)
		{
			filesRefused++;
		}
		else if (made != expected || SectionsFound(bytes, true) != expected)
		{
			casesWrong++;

			if (casesWrong <= 3)
			{
				printf("    case %d isn't the rule's\n", c);
			}
		}

		for (size_t i = 0; i < expected.size(); i++)
		{
			sectionsWithAnObject += expected[i] != NoObject;
		}
	}

	char line[200];

	printf("    %d files, %d sections that find an object, %d files refused\n", cases, sectionsWithAnObject, filesRefused);
	snprintf(line, sizeof(line), "the objects found in %d small files, while they load and asked again, are the rule's (%d not; at "
	         "least 500 sections find one)", cases, casesWrong);
	Check(casesWrong == 0 && filesRefused == 0 && sectionsWithAnObject >= 500, line);
}

static void TestWhatIsFound()
{
	puts("2. what is found");
	TestTwoNames();
	TestAnObjectAddedLater();
	TestNotALevelFile();
	TestSmallFilesAtRandom();
}

int main()
{
	puts("The hierarchy lookups test");

	TestManyHierarchies();
	TestWhatIsFound();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		printf("The hierarchy lookups test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The hierarchy lookups test passed");
	return 0;
}
