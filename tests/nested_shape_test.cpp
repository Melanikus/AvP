// The nested shape test: a shape inside another chunk is checked like any other, and the step that works out an
// animation's normals checks the numbers it uses.
// Written 2026-12-05 for the AvP port.
//
// WHAT IT TESTS
//
// A level file is a tree of chunks, and a shape (a REBSHAPE chunk) can be made inside any chunk that holds chunks: the game's list of
// kinds names no parent for it (chunk_shape.cpp). Once the file is read, the loader checks the numbers of each shape, so that every corner
// of a polygon is one of the shape's points (shape_numbers_are_valid). But it did that only for the shapes directly in the file
// (File_Chunk::post_input_processing, mishchnk.cpp), while every chunk's own step then ran on everything inside it. So a shape inside
// another chunk went on unchecked into its animation's step, which works out the animation's normals (ChunkAnimSequence::
// UpdateNormalsAndExtents, chunk_type.cpp) by adding into a list at each polygon's corner numbers. A corner past the shape's points wrote
// past the end of that list, at a place the file chose, while the level loaded. That is a hostile level writing into the game's memory.
//
// 1. A shape inside another chunk (a SHPFRAGS chunk here), with a corner one past its points, is refused, and its animation's step
//    never runs.
// 2. The same shape with good corners is taken, and its animation's normals are worked out: so the test reaches that step at all, and a
//    good shape inside another chunk still loads.
// 3. The step that works out the normals checks the numbers it uses itself, whoever calls it, and writes nothing when one doesn't fit:
//    a corner past the points or below 0, a polygon saying it has more corners than it holds, a frame with fewer normals than the shape
//    has polygons, and a frame with more points than the shape when some polygons are left out of the box.
//
// The bytes are built in memory. No level file is written or read.

#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chunk.hpp"
#include "chunk_type.hpp"
#include "chunk_shape.hpp"
#include "mishchnk.hpp"
#include "list_tem.hpp"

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

// The level's log: the last line is kept, so a refusal can be seen to say why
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

static size_t const ChunkHeaderBytes = 12;

// A shape's header (SHPHEAD1) holds 68 bytes, with its count of points 24 bytes in and its count of polygons 28 bytes in
static size_t const ShapeHeaderDataBytes = 68;
static size_t const ShapePointCountAt = 24;
static size_t const ShapePolygonCountAt = 28;

// An animation's data chunk and a frame's data chunk each hold 5 numbers and an empty name
static size_t const AnimationDataBytes = 24;

// Writes a chunk's header and gives back where its data goes. The data starts as all zeros. A chunk that holds chunks gets its size
// once they're all in (EndChunk).
static char * PutChunk(char * where, char const * name, size_t dataBytes)
{
	int const chunkBytes = (int)(ChunkHeaderBytes + dataBytes);

	memset(where, 0, chunkBytes);
	memcpy(where, name, 8);
	memcpy(where + 8, &chunkBytes, sizeof(chunkBytes));

	return where + ChunkHeaderBytes;
}

static void EndChunk(char * chunk, char const * end)
{
	int const chunkBytes = (int)(end - chunk);

	memcpy(chunk + 8, &chunkBytes, sizeof(chunkBytes));
}

static char * PutPoints(char * where, int points)
{
	return PutChunk(where, "SHPRAWVT", 12 * (size_t)points) + 12 * (size_t)points;
}

// One polygon: 16 bytes of numbers (all 0: its normal is the first, and it has no texture), then 5 places for its corners, which end with -1
static char * PutPolygon(char * where, int const corners[5])
{
	char * data = PutChunk(where, "SHPPOLYS", 36);

	memcpy(data + 16, corners, 5 * sizeof(int));

	return data + 36;
}

static char * PutShapeHeader(char * where, int points, int polygons)
{
	char * data = PutChunk(where, "SHPHEAD1", ShapeHeaderDataBytes);

	memcpy(data + ShapePointCountAt, &points, sizeof(points));
	memcpy(data + ShapePolygonCountAt, &polygons, sizeof(polygons));

	return data + ShapeHeaderDataBytes;
}

// A shape's two lists of normals, every normal all zeros, which is allowed
static char * PutNormals(char * where, int points, int polygons)
{
	char * polygonNormals = PutChunk(where, "SHPVNORM", 12 * (size_t)points) + 12 * (size_t)points;

	return PutChunk(polygonNormals, "SHPPNORM", 12 * (size_t)polygons) + 12 * (size_t)polygons;
}

// An animation of one frame (frame 0), whose points and normals match a shape of 4 points and 1 polygon
static char * PutAnimation(char * where)
{
	char * sequence = where;
	char * at = PutChunk(sequence, "ANIMSEQU", 0);

	at = PutChunk(at, "ANISEQDT", AnimationDataBytes) + AnimationDataBytes;

	char * frame = at;
	at = PutChunk(frame, "ANIMFRAM", 0);
	at = PutChunk(at, "ANIFRADT", AnimationDataBytes) + AnimationDataBytes;
	at = PutPoints(at, 4);
	at = PutChunk(at, "SHPPNORM", 12) + 12;
	EndChunk(frame, at);

	EndChunk(sequence, at);
	return at;
}

// A SHPFRAGS chunk holding an animated shape of 4 points and one polygon with these corners. Gives back where it ends.
static char * PutShapeInsideAChunk(char * where, int const corners[5])
{
	char * holder = where;
	char * at = PutChunk(holder, "SHPFRAGS", 0);

	char * shape = at;
	at = PutChunk(shape, "REBSHAPE", 0);
	at = PutShapeHeader(at, 4, 1);
	at = PutPoints(at, 4);
	at = PutPolygon(at, corners);
	at = PutNormals(at, 4, 1);
	at = PutAnimation(at);
	EndChunk(shape, at);

	EndChunk(holder, at);
	return at;
}

alignas(int) static char levelBytes[4096];

struct WhatTheLoaderDid
{
	bool readWithNoError;     // the chunks were made with no error, so the loader goes on to its step (mishchnk.cpp)
	int errorCode;            // the file's error after that step: 0 is a level taken
	bool sequenceThere;
	bool normalsWorkedOut;    // the animation's step made its list of normals
};

// Makes the chunks from the bytes in a file of their own, then runs the step after reading, as the loader does when nothing went wrong
static WhatTheLoaderDid Load(int const corners[5])
{
	PutShapeInsideAChunk(levelBytes, corners);

	File_Chunk file;
	Parent_File = &file;

	file.DynCreate(levelBytes);

	WhatTheLoaderDid what = { file.error_code == 0, 0, false, false };

	if (what.readWithNoError)
	{
		file.post_input_processing();
	}

	what.errorCode = file.error_code;

	Chunk_With_Children * const holder = dynamic_cast<Chunk_With_Children *>(file.lookup_single_child("SHPFRAGS"));
	Shape_Chunk * const shape = holder ? dynamic_cast<Shape_Chunk *>(holder->lookup_single_child("REBSHAPE")) : 0;
	Anim_Shape_Sequence_Chunk * const sequence = shape ? dynamic_cast<Anim_Shape_Sequence_Chunk *>(shape->lookup_single_child("ANIMSEQU")) : 0;

	what.sequenceThere = sequence != 0;
	what.normalsWorkedOut = sequence && sequence->sequence_data.v_normal_list != 0;

	Parent_File = 0;
	return what;
}

// 1 and 2
static void TestShapeInsideAChunk()
{
	puts("1. a shape inside another chunk");

	int const goodCorners[5] = { 0, 1, 2, -1, -1 };
	int const cornerOnePast[5] = { 0, 1, 4, -1, -1 };

	WhatTheLoaderDid const good = Load(goodCorners);

	Check(good.readWithNoError && good.sequenceThere, "the test's shape and its animation are made inside the chunk");
	Check(good.errorCode == 0 && good.normalsWorkedOut, "a good shape inside another chunk is taken, and its animation's normals are worked out");

	WhatTheLoaderDid const bad = Load(cornerOnePast);

	Check(bad.readWithNoError, "with a corner past its points, the chunks are still made: it's the step after reading that has to see it");
	Check(bad.errorCode == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "a shape inside another chunk with a corner past its points is refused");
	Check(bad.sequenceThere && !bad.normalsWorkedOut, "and its animation's step never works out its normals with that corner");
	Check(strstr(lastLogLine, "REBSHAPE") != 0, "the level's log says a shape was refused");
}

// One shape and one sequence of one frame, made by hand, for the step itself
struct ShapeAndAnimation
{
	ChunkShape shape;
	ChunkAnimSequence sequence;

	ShapeAndAnimation(int shapePoints, int const corners[4], int cornerCount, int framePoints, int frameNormals)
	{
		shape.num_verts = shapePoints;
		shape.v_list = new ChunkVectorInt[shapePoints]();
		shape.num_polys = 1;
		shape.poly_list = new ChunkPoly[1]();
		shape.poly_list[0].num_verts = cornerCount;

		for (int i = 0; i < 4; i++)
		{
			shape.poly_list[0].vert_ind[i] = corners[i];
		}

		ChunkAnimFrame * const frame = new ChunkAnimFrame;
		frame->num_verts = framePoints;
		frame->v_list = new ChunkVectorInt[framePoints]();
		frame->num_polys = frameNormals;
		frame->p_normal_list = frameNormals > 0 ? new ChunkVectorFloat[frameNormals]() : 0;

		sequence.NumFrames = 1;
		sequence.Frames = new ChunkAnimFrame *[1];
		sequence.Frames[0] = frame;
	}
};

// 3
static void TestTheNormalsStep()
{
	puts("2. the step that works out an animation's normals");

	int const good[4] = { 0, 1, 2, 0 };
	int const onePast[4] = { 0, 1, 4, 0 };
	int const belowZero[4] = { 0, 1, -1, 0 };
	List<int> noneLeftOut;

	{
		ShapeAndAnimation made(4, good, 3, 4, 1);
		made.sequence.UpdateNormalsAndExtents(&made.shape);
		Check(made.sequence.v_normal_list != 0, "a shape whose numbers fit has its animation's normals worked out");
	}

	{
		ShapeAndAnimation made(4, onePast, 3, 4, 1);
		made.sequence.UpdateNormalsAndExtents(&made.shape);
		Check(made.sequence.v_normal_list == 0, "a corner one past the shape's points: nothing is worked out or written");
	}

	{
		ShapeAndAnimation made(4, belowZero, 3, 4, 1);
		made.sequence.UpdateNormalsAndExtents(&made.shape);
		Check(made.sequence.v_normal_list == 0, "a corner below 0: nothing is worked out or written");
	}

	{
		ShapeAndAnimation made(4, good, 5, 4, 1);
		made.sequence.UpdateNormalsAndExtents(&made.shape);
		Check(made.sequence.v_normal_list == 0, "a polygon saying it has 5 corners, where it holds 4: nothing is worked out or written");
	}

	{
		ShapeAndAnimation made(4, good, 3, 4, 0);
		made.sequence.UpdateNormalsAndExtents(&made.shape);
		Check(made.sequence.v_normal_list == 0, "a frame with no normal for the shape's polygon: nothing is worked out or written");
	}

	{
		ShapeAndAnimation made(4, good, 3, 5, 1);
		made.sequence.UpdateNormalsAndExtents(&made.shape, &noneLeftOut);
		Check(made.sequence.v_normal_list == 0, "a frame with more points than its shape, with a list of polygons left out of the box: nothing is worked out or written");
	}

	{
		ShapeAndAnimation made(4, good, 3, 4, 1);
		made.sequence.UpdateNormalsAndExtents(&made.shape, &noneLeftOut);
		Check(made.sequence.v_normal_list != 0, "the same with as many points as its shape is worked out");
	}
}

int main()
{
	puts("The nested shape test");

	TestShapeInsideAChunk();
	TestTheNormalsStep();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		printf("The nested shape test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The nested shape test passed");
	return 0;
}
