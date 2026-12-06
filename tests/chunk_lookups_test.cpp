// The chunk lookups test: chunks that each look something up in their parent's list of chunks are loaded in a time that grows with their
// number, not with its square, and they find what they found before.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A level file is a tree of chunks. Once every chunk is made, each one finishes loading (post_input_processing), and some of them look
// for another chunk by its name in their parent's list of children. When every child of a big list did that by walking the whole list,
// N of them took N x N steps. A file may hold MostChunksInALevel chunks (chunk.hpp), and with that many, loading would take minutes to
// hours (measured 2026-12-06 with the game's loader on copies of the game's own chunks: 65,535 chunks of morph frames in one morph took
// 26 seconds, and each doubling took four times as long). So each of these now finds what it needs once for its parent.
//
// 1. Morph frames. A morph (SHPMORPH) holds sub-shapes (SUBSHAPE), each with a number in its header, and chunks of frames (FRMMORPH),
//    each frame naming two sub-shapes by their numbers. Each chunk of frames listed the morph's sub-shapes again, and for each frame
//    walked that list to find the two.
//    a. The time for many chunks of frames: a morph of Few chunks of frames beside one sub-shape, then one of eight times as many
//       (Many). Many take less than 24 times as long as Few, and 10 ms more, and less than a second. One step each would take 8 times
//       as long, and walking the list 64 times. The two sizes are fixed and far apart so that a busy computer can't blur them: between
//       N and 2N, where a walk takes four times as long, a walk once measured only 2.91 times and passed. The 10 ms are room for other
//       programs: once each chunk takes one step, Few of them take a fraction of a millisecond.
//    b. The time for many frames and many sub-shapes: one chunk of Few frames, each naming a number no sub-shape has, beside Few
//       sub-shapes; then Many and Many. The same two checks.
//    c. What is found: the frames made from many small morphs, chosen at random, are exactly those of the rule the game has always
//       kept, written out here step by step (FramesByTheRule).
//
// 2. Outside shapes' object names. An outside shape (SHPEXTFL) holds the names of its objects (EXTOBJNM), and each made its full name,
//    "object@level", from the first level name (RIFFNAME) in the same list, which it found by walking the list.
//    a. The time: an outside shape of Few object names with its level name after them, then one of Many. The same two checks.
//    b. What is found: each full name takes the first level name, or "*NotFound*" when there is none, as before.
//    c. first_child_named_remembered (chunk.hpp), which remembers its answer for the parent it was asked of: its answer is
//       first_child_named's as children join and leave.
//
// The bytes are built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "chunk_shape.hpp"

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

// A shape's header with no points and no polygons, the shape numbered 0: all its numbers 0
static void PutShapeHeader(Bytes & file)
{
	std::vector<char> header(68, 0);

	file.Put("SHPHEAD1", header.data(), (int)header.size());
}

// A sub-shape with no points and no polygons, as a morph's frames must be for a shape with none. With a header carrying its number,
// or with no header at all, when number is NoHeader.
static int const NoHeader = -1000000;

static void PutSubShape(Bytes & file, int number)
{
	int const subShape = file.Open("SUBSHAPE");

	if (number != NoHeader)
	{
		std::vector<char> header(44, 0);

		PutInt(header, 4, number);
		file.Put("SUBSHPHD", header.data(), (int)header.size());
	}

	file.Close(subShape);
}

// A chunk of frames: its flags and speed (0), the count of frames, then three numbers for each frame, as the file holds them
static void PutFrames(Bytes & file, std::vector<int> const & numbers)
{
	std::vector<char> data(12 + numbers.size() * 4, 0);

	PutInt(data, 8, (int)(numbers.size() / 3));

	for (size_t i = 0; i < numbers.size(); i++)
	{
		PutInt(data, 12 + (int)i * 4, numbers[i]);
	}

	file.Put("FRMMORPH", data.data(), (int)data.size());
}

static double SecondsNow()
{
	LARGE_INTEGER now, perSecond;

	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&perSecond);
	return (double)now.QuadPart / (double)perSecond.QuadPart;
}

// Makes a file of these bytes (a shape, or what a test gives), then times its loading's last step, post_input_processing, where the
// lookups are. The best of three, each from a new file. Gives back -1 if a file is refused.
static double SecondsToFinishLoading(std::vector<char> const & bytes)
{
	double best = 1e9;

	for (int run = 0; run < 3; run++)
	{
		File_Chunk file;
		Parent_File = &file;

		file.DynCreate(bytes.data());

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

// The two sizes each timed check loads (see 1a at the top). Fixed numbers, so the test asks the same of every build whatever the most
// chunks a file may make; the biggest file here, Many hierarchies of three chunks each, has to fit under that most.
static int const Few = 2048;
static int const Many = 8 * Few;
static_assert(3 * Many + 16 <= MostChunksInALevel, "the test's biggest file has to fit under the most chunks a file may make");

static void CheckEightTimesAsMany(double forFew, double forMany, char const * what)
{
	char line[300];

	printf("    %d: %.4f s; %d: %.4f s; %.1f times as long\n", Few, forFew, Many, forMany, forFew > 0 ? forMany / forFew : 0);

	snprintf(line, sizeof(line), "%s: eight times as many take less than 24 times as long, and 10 ms (walking the list took 64)", what);
	Check(forFew > 0 && forMany > 0 && forMany < 24.0 * forFew + 0.01, line);

	snprintf(line, sizeof(line), "%s: and less than a second", what);
	Check(forMany >= 0 && forMany < 1.0, line);
}

// ---- 1. Morph frames ----

// A shape whose morph holds these sub-shapes (their numbers) and then these chunks of frames (the numbers of each). frameChunksAt
// puts the chunks of frames before the sub-shape of that place instead (0 to the count of sub-shapes, which is the end).
static std::vector<char> MorphingShape(std::vector<int> const & subShapes, std::vector<std::vector<int>> const & frameChunks, size_t frameChunksAt)
{
	Bytes file;
	int const shape = file.Open("REBSHAPE");

	PutShapeHeader(file);

	int const morph = file.Open("SHPMORPH");

	for (size_t i = 0; i <= subShapes.size(); i++)
	{
		if (i == frameChunksAt)
		{
			for (size_t k = 0; k < frameChunks.size(); k++)
			{
				PutFrames(file, frameChunks[k]);
			}
		}

		if (i < subShapes.size())
		{
			PutSubShape(file, subShapes[i]);
		}
	}

	file.Close(morph);
	file.Close(shape);
	return file.bytes;
}

static void TestManyChunksOfFrames()
{
	std::vector<int> const oneSubShape(1, 7);
	std::vector<std::vector<int>> frameChunks(Few);

	double const forFew = SecondsToFinishLoading(MorphingShape(oneSubShape, frameChunks, 1));

	frameChunks.resize(Many);
	double const forMany = SecondsToFinishLoading(MorphingShape(oneSubShape, frameChunks, 1));

	CheckEightTimesAsMany(forFew, forMany, "chunks of frames beside one sub-shape");
}

static void TestManyFramesAndSubShapes()
{
	// A chunk can hold at most 32,767 frames (Shape_Morphing_Frame_Data_Chunk's constructor): Many is fewer
	static_assert(Many <= 32767, "one chunk of frames holds at most 32,767");
	double seconds[2] = { 0, 0 };

	for (int more = 0; more < 2; more++)
	{
		int const count = more ? Many : Few;
		std::vector<int> subShapes;
		std::vector<std::vector<int>> frameChunks(1, std::vector<int>(3 * (size_t)count, 999999));

		for (int i = 0; i < count; i++)
		{
			subShapes.push_back(i);
		}

		seconds[more] = SecondsToFinishLoading(MorphingShape(subShapes, frameChunks, subShapes.size()));
	}

	CheckEightTimesAsMany(seconds[0], seconds[1], "frames naming no sub-shape, beside as many sub-shapes");
}

// What a frame names: a sub-shape by its place in the morph's list, the morph's own shape, or nothing
static int const MainShape = -1;
static int const Nothing = -2;

struct FoundFrame
{
	int first;
	int second;
	int spare;
};

// The rule the game's loader has always kept for a chunk of frames (Shape_Morphing_Frame_Data_Chunk::post_input_processing), written out
// step by step as the loader did it before 2026-12-06. Frame i is checked for -1 (the morph's own shape) at places i*2 and i*2+1 of the
// chunk's numbers, and takes the numbers of its sub-shapes from places i and i+1, and its spare number from i+2. The first sub-shape is
// looked for from where the last look stopped, the second from the start of the list. Sub-shapes with no header are passed over. A
// frame is made only when both are found.
static std::vector<FoundFrame> FramesByTheRule(std::vector<int> const & subShapes, std::vector<int> const & numbers)
{
	std::vector<FoundFrame> made;
	int const count = (int)subShapes.size();
	int const frames = (int)(numbers.size() / 3);
	int place = 0;

	for (int i = 0; i < frames; i++)
	{
		int first = Nothing;
		int second = Nothing;

		if (numbers[i * 2] == -1)
		{
			first = MainShape;
		}
		else
		{
			while (place < count && !(subShapes[place] != NoHeader && subShapes[place] == numbers[i]))
			{
				place++;
			}

			if (place < count)
			{
				first = place;
			}
		}

		if (numbers[i * 2 + 1] == -1)
		{
			second = MainShape;
		}
		else
		{
			place = 0;

			while (place < count && !(subShapes[place] != NoHeader && subShapes[place] == numbers[i + 1]))
			{
				place++;
			}

			if (place < count)
			{
				second = place;
			}
		}

		if (first != Nothing && second != Nothing)
		{
			FoundFrame const frame = { first, second, numbers[i + 2] };
			made.push_back(frame);
		}
	}

	return made;
}

// A number from 0 to below, the same every run
static unsigned randomState = 20261206;

static int Random(int below)
{
	randomState = randomState * 1103515245u + 12345u;
	return (int)((randomState >> 16) % (unsigned)below);
}

static void TestWhatIsFound()
{
	int const cases = 2000;
	int casesWrong = 0;
	int framesCompared = 0;
	int filesRefused = 0;

	for (int c = 0; c < cases; c++)
	{
		// Up to 6 sub-shapes numbered 1 to 4, some with no header; one or two chunks of up to 4 frames, each number -1 or 1 to 5
		std::vector<int> subShapes(Random(7));

		for (size_t i = 0; i < subShapes.size(); i++)
		{
			subShapes[i] = Random(5) == 0 ? NoHeader : 1 + Random(4);
		}

		std::vector<std::vector<int>> frameChunks(1 + Random(2));

		for (size_t k = 0; k < frameChunks.size(); k++)
		{
			frameChunks[k].resize(3 * (size_t)Random(5));

			for (size_t i = 0; i < frameChunks[k].size(); i++)
			{
				frameChunks[k][i] = Random(4) == 0 ? -1 : 1 + Random(5);
			}
		}

		std::vector<char> const bytes = MorphingShape(subShapes, frameChunks, (size_t)Random((int)subShapes.size() + 1));

		File_Chunk file;
		Parent_File = &file;
		file.DynCreate(bytes.data());

		if (!file.error_code)
		{
			file.post_input_processing();
		}

		Parent_File = 0;

		if (file.error_code)
		{
			filesRefused++;
			continue;
		}

		Shape_Chunk * const shape = (Shape_Chunk *)file.lookup_single_child("REBSHAPE");
		Chunk_With_Children * const morph = (Chunk_With_Children *)shape->lookup_single_child("SHPMORPH");
		List<Chunk *> found;
		morph->lookup_child("SUBSHAPE", found);

		std::vector<Chunk *> subShapeChunks;

		for (LIF<Chunk *> each(&found); !each.done(); each.next())
		{
			subShapeChunks.push_back(each());
		}

		List<Chunk *> frameChunksMade;
		morph->lookup_child("FRMMORPH", frameChunksMade);

		bool right = frameChunksMade.size() == (int)frameChunks.size();
		size_t k = 0;

		for (LIF<Chunk *> each(&frameChunksMade); right && !each.done(); each.next(), k++)
		{
			Shape_Morphing_Frame_Data_Chunk * const made = (Shape_Morphing_Frame_Data_Chunk *)each();
			std::vector<FoundFrame> const expected = FramesByTheRule(subShapes, frameChunks[k]);

			right = made->anim_frames.size() == (int)expected.size();
			size_t f = 0;

			for (LIF<a_frame *> frame(&made->anim_frames); right && !frame.done(); frame.next(), f++)
			{
				int const first = frame()->shape1b == shape ? MainShape : frame()->shape1a ?
					(int)(std::find(subShapeChunks.begin(), subShapeChunks.end(), (Chunk *)frame()->shape1a) - subShapeChunks.begin()) : Nothing;
				int const second = frame()->shape2b == shape ? MainShape : frame()->shape2a ?
					(int)(std::find(subShapeChunks.begin(), subShapeChunks.end(), (Chunk *)frame()->shape2a) - subShapeChunks.begin()) : Nothing;

				right = first == expected[f].first && second == expected[f].second && frame()->spare == expected[f].spare;
				framesCompared++;
			}
		}

		if (!right)
		{
			casesWrong++;

			if (casesWrong <= 3)
			{
				printf("    case %d isn't the rule's\n", c);
			}
		}
	}

	char line[200];

	// The cases are the same every run, and they make 1,370 frames to compare: at least 1,000 shows the comparison wasn't skipped
	printf("    %d morphs, %d frames compared, %d files refused\n", cases, framesCompared, filesRefused);
	snprintf(line, sizeof(line), "the frames found in %d small morphs are the rule's (%d not; at least 1,000 frames compared)", cases,
	         casesWrong);
	Check(casesWrong == 0 && filesRefused == 0 && framesCompared >= 1000, line);
}

static void TestMorphFrames()
{
	printf("1. Morph frames:\n");
	TestManyChunksOfFrames();
	TestManyFramesAndSubShapes();
	TestWhatIsFound();
}

// ---- 2. Outside shapes' object names ----

// An outside shape (SHPEXTFL) holding count object names (EXTOBJNM, each "obj"), and after them a RIFFNAME for each of these names
static std::vector<char> OutsideShape(int count, std::vector<char const *> const & rifNames)
{
	Bytes file;
	int const outside = file.Open("SHPEXTFL");

	// a spare number of 4 bytes, then the name and its zero
	char const objectName[8] = { 0, 0, 0, 0, 'o', 'b', 'j', 0 };

	for (int i = 0; i < count; i++)
	{
		file.Put("EXTOBJNM", objectName, (int)sizeof(objectName));
	}

	for (size_t i = 0; i < rifNames.size(); i++)
	{
		std::vector<char> name((strlen(rifNames[i]) + 4) & ~(size_t)3, 0);

		memcpy(name.data(), rifNames[i], strlen(rifNames[i]));
		file.Put("RIFFNAME", name.data(), (int)name.size());
	}

	file.Close(outside);
	return file.bytes;
}

static void TestManyObjectNames()
{
	std::vector<char const *> const oneName(1, "outside");

	double const forFew = SecondsToFinishLoading(OutsideShape(Few, oneName));
	double const forMany = SecondsToFinishLoading(OutsideShape(Many, oneName));

	CheckEightTimesAsMany(forFew, forMany, "object names in one outside shape, its RIFFNAME after them");
}

// Each object name of the outside shape in the file of these bytes, as it was made: its object name, "@", and the rif name found
static std::vector<std::string> NamesMade(std::vector<char> const & bytes)
{
	std::vector<std::string> names;
	File_Chunk file;
	Parent_File = &file;

	file.DynCreate(bytes.data());

	if (!file.error_code)
	{
		file.post_input_processing();
	}

	Parent_File = 0;

	Chunk_With_Children * const outside = (Chunk_With_Children *)file.lookup_single_child("SHPEXTFL");

	if (file.error_code || !outside)
	{
		names.push_back("(refused)");
		return names;
	}

	List<Chunk *> made;
	outside->lookup_child("EXTOBJNM", made);

	for (LIF<Chunk *> each(&made); !each.done(); each.next())
	{
		char const * const name = ((Shape_External_Object_Name_Chunk *)each())->shape_name;
		names.push_back(name ? name : "(none)");
	}

	return names;
}

static bool AllAre(std::vector<std::string> const & names, size_t count, char const * name)
{
	if (names.size() != count)
	{
		return false;
	}

	for (size_t i = 0; i < names.size(); i++)
	{
		if (names[i] != name)
		{
			return false;
		}
	}

	return true;
}

static void TestObjectNamesFound()
{
	std::vector<char const *> twoNames;
	twoNames.push_back("first");
	twoNames.push_back("second");

	Check(AllAre(NamesMade(OutsideShape(3, twoNames)), 3, "obj@first"),
	      "three object names, then two RIFFNAMEs: each is named with the first (obj@first)");
	Check(AllAre(NamesMade(OutsideShape(2, std::vector<char const *>())), 2, "obj@*NotFound*"),
	      "two object names and no RIFFNAME: each is named obj@*NotFound*, as before");
}

// first_child_named_remembered (chunk.hpp) gives first_child_named's answer, and forgets it when a child joins or leaves
static void TestRememberedAnswers()
{
	File_Chunk file;
	Parent_File = &file;

	Check(file.first_child_named_remembered("RIFFNAME") == 0, "remembered: none asked for, none there");

	RIF_Name_Chunk * const first = new RIF_Name_Chunk(&file, "first");
	Check(file.first_child_named_remembered("RIFFNAME") == first, "remembered: one joins, and is found");

	RIF_Name_Chunk * const second = new RIF_Name_Chunk(&file, "second");
	Check(file.first_child_named_remembered("RIFFNAME") == first, "remembered: a second joins, and the first is still the answer");

	delete first;
	Check(file.first_child_named_remembered("RIFFNAME") == second, "remembered: the first leaves, and the second is the answer");

	delete second;
	Check(file.first_child_named_remembered("RIFFNAME") == 0 && file.first_child_named("RIFFNAME") == 0,
	      "remembered: the second leaves, and there's none");

	Parent_File = 0;
}

static void TestObjectNames()
{
	printf("2. Outside shapes' object names:\n");
	TestManyObjectNames();
	TestObjectNamesFound();
	TestRememberedAnswers();
}

int main()
{
	TestMorphFrames();
	TestObjectNames();

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
