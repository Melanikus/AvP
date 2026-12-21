// The render list test. Written 2026-11-04 by Melanikus for the AvP port.
//
// WHAT IT TESTS
//
// Everything the game draws in a frame first goes into lists: the level's shapes, bullet marks, smoke, and the writing on
// the screen. Each list has two blocks of memory that it shares with the graphics card, called buffers. One holds the
// corners of the shapes, and the other holds the "index numbers" that say which corners make which triangle. The buffers
// are a fixed size, and they may only be written to while they're open.
//
// The code that writes shapes used to write without asking. A frame with too many shapes wrote past the end of a buffer,
// and anything written while a buffer was closed went into memory the graphics card's driver had taken back. So now a
// list is asked first, and says no when it's full or closed. This test fills lists until they say no, then checks that
// nothing was written past the end, that the list stayed in order, and that it gave the right reason.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this file together with the game's real RenderList.cpp, VertexBuffer.cpp and IndexBuffer.cpp,
// using the settings in tests/render_list_test.args. There's no graphics card involved: the stand-ins below give the
// lists ordinary memory instead. After the end of each block is a long stretch filled with a known pattern. The writing
// in this test does what the game's writers do, so a list that wrongly says yes gets written past its end, the pattern
// changes, and the test notices. The program gives back a non-zero result if anything failed.
//
// THE REAL WRITERS
//
// The writers themselves are in d3d_render.cpp, which brings most of the game with it, so the writers run here are copies of
// their shape, and D3D_DrawParticle_Rain's is one of them. The compiler only catches a writer that throws the list's answer
// away. It's fooled by a cast, or by looking at the answer and doing nothing. So this test also reads d3d_render.cpp itself
// as text, and checks every writer is built the right way: that's CheckTheRealWriters at the end. That's a reading, not a run.
// It sees what the code says, and it can only check the rules written there.

#include <fstream>
#include <map>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "RenderList.h"
#include "d3_func.h"   // the corners' layouts (ORTHOVERTEX, D3DLVERTEX) and VertexDeclaration (Modified 2026-12-15 for the AvP port: they came in through renderer.h before)
#include "avpx_list_room.h"
#include "editor_kept_marks.h"
#include "console.h"
#include "logString.h"
#include "texture_relief.h"
#include "render_seam.h"

extern uint32_t GetNumIndices(uint32_t numVerts);

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// ---- Stand-ins for the graphics card ----------------------------------------------------------------------------------

// A buffer's memory, with the known pattern after its end. The stretch is long enough to hold the worst overrun below,
// so an overrun shows up as a failed check rather than damage to the test itself.
struct Block
{
	std::vector<unsigned char> bytes;
	size_t size;
};

static size_t const kPatternBytes = 512 * 1024;
static unsigned char const kPattern = 0xAB;

static std::map<void const *, Block> blocks;

static void MakeBlock(void const *owner, size_t size)
{
	Block &block = blocks[owner];
	block.size = size;
	block.bytes.assign(size + kPatternBytes, 0);
	memset(block.bytes.data() + size, kPattern, kPatternBytes);
}

static bool PatternUntouched(void const *owner)
{
	Block const &block = blocks[owner];

	for (size_t i = block.size; i < block.bytes.size(); i++)
	{
		if (block.bytes[i] != kPattern)
		{
			return false;
		}
	}

	return true;
}

// Set to make opening a buffer fail, which is what a graphics card that has gone away does
static bool opensFail = false;

bool R_CreateVertexBuffer(VertexBuffer &vertexBuffer)
{
	MakeBlock(&vertexBuffer, vertexBuffer._sizeInBytes);
	return true;
}

bool R_ReleaseVertexBuffer(VertexBuffer &vertexBuffer)
{
	blocks.erase(&vertexBuffer);
	return true;
}

bool R_LockVertexBuffer(VertexBuffer &vertexBuffer, uint32_t, uint32_t, void **data, enum R_USAGE)
{
	if (opensFail || vertexBuffer._isLocked)
	{
		return false;
	}

	*data = blocks[&vertexBuffer].bytes.data();
	vertexBuffer._isLocked = true;
	return true;
}

bool R_UnlockVertexBuffer(VertexBuffer &vertexBuffer)
{
	vertexBuffer._isLocked = false;
	return true;
}

bool R_SetVertexBuffer(VertexBuffer &)
{
	return true;
}

bool R_CreateIndexBuffer(IndexBuffer &indexBuffer)
{
	MakeBlock(&indexBuffer, indexBuffer._sizeInBytes);
	return true;
}

bool R_ReleaseIndexBuffer(IndexBuffer &indexBuffer)
{
	blocks.erase(&indexBuffer);
	return true;
}

bool R_LockIndexBuffer(IndexBuffer &indexBuffer, uint32_t, uint32_t, uint16_t **data, enum R_USAGE)
{
	if (opensFail || indexBuffer._isLocked)
	{
		return false;
	}

	*data = reinterpret_cast<uint16_t *>(blocks[&indexBuffer].bytes.data());
	indexBuffer._isLocked = true;
	return true;
}

bool R_UnlockIndexBuffer(IndexBuffer &indexBuffer)
{
	indexBuffer._isLocked = false;
	return true;
}

bool R_SetIndexBuffer(IndexBuffer &)
{
	return true;
}

VertexDeclaration::VertexDeclaration() : offset(0), declaration(0)
{
}

VertexDeclaration::~VertexDeclaration()
{
}

bool VertexDeclaration::Set()
{
	return true;
}

// Each draw the list asks for is written down here, so a check can look at what it would have drawn
// Modified 2026-11-09 by Melanikus for the AvP port (#177): with the picture it was drawn with, and whether depth writes were on, so a
// check can tell which polygon wrote depth
struct DrawnBatch
{
	uint32_t startIndex;
	uint32_t triangles;
	uint32_t corners;
	texID_t picture;
	bool depthWritten;
};

static std::vector<DrawnBatch> drawn;
static int commandsRun = 0;
static enum ZWRITE_ENABLE depthWritesNow = ZWRITE_ENABLED;   // what the card was last told about writing depth
static texID_t pictureNow = 0;                              // and the picture it was last given, on stage 0

bool R_DrawIndexedPrimitive(uint32_t, uint32_t, uint32_t numVerts, uint32_t startIndex, uint32_t numPrimitives)
{
	DrawnBatch const batch = { startIndex, numPrimitives, numVerts, pictureNow, depthWritesNow == ZWRITE_ENABLED };
	drawn.push_back(batch);
	return true;
}

// The most triangles the card takes in one draw (its D3DCAPS9 MaxPrimitiveCount): a modern card's 1,048,575, unless a check sets an old card's
// 65,535 (CheckDrawsTheCardTakes)
static uint32_t cardMostTriangles = 1048575;

uint32_t R_MostTrianglesInOneDraw()
{
	return cardMostTriangles;
}

void R_ClearZBuffer()
{
}

void ChangeZWriteEnable(enum ZWRITE_ENABLE setting)
{
	commandsRun++;
	depthWritesNow = setting;
}

texID_t NO_TEXTURE = 0;   // the game's "no picture" (d3_func.cpp); RenderList.cpp compares with it when it puts the stage back after the editor's plain picture
RENDERSTATES CurrentRenderStates = {};   // the game's record of the card's settings (d3_func.cpp); RenderList.cpp reads its fill only for the editor's No Textures fill, which this test never turns on

bool R_SetTexture(uint32_t stage, texID_t picture)
{
	if (stage == 0)
	{
		pictureNow = picture;
	}

	return true;
}

void ChangeTranslucencyMode(enum TRANSLUCENCY_TYPE)
{
}

void ChangeFilteringMode(uint32_t, enum FILTERING_MODE_ID)
{
}

void ChangeTextureAddressMode(uint32_t, enum TEXTURE_ADDRESS_MODE)
{
}

// The render seam (render_seam.cpp), which RenderList.cpp asks before it draws a list: off here, as in a game without -dev -rendernew.
// Every list is drawn the old way, which is what this test checks. Added 2026-12-03 for the AvP port.
bool RenderSeam_TakeTheDraw(RenderList &, int, VertexDeclaration *)
{
	return false;
}

bool RenderSeam_TakeTheOpaqueDraw(RenderList &, VertexDeclaration *, bool, bool, bool, bool, bool)
{
	return false;
}

// RenderList::DrawOpaqueAgain, which draws a list a second time for the shadow work, needs these names to link. It sets the
// graphics card straight (renderer.h's R_Straight functions), so this test never calls it, and these are never used.
TextureRelief textureRelief;

TextureRelief::TextureRelief(size_t, size_t, size_t)
{
}

texID_t TextureRelief::PictureFor(texID_t) const
{
	return 0;
}

texID_t TextureRelief::HeightFor(texID_t) const
{
	return 0;
}

void R_ForgetTexture(uint32_t)
{
}

void NoteTextureUse(texID_t)
{
}

void R_StraightSetPicture(uint32_t, texID_t, enum TEXTURE_ADDRESS_MODE)
{
}

void R_StraightSetFiltering(uint32_t, enum FILTERING_MODE_ID)
{
}

void R_StraightTakePictureOff(uint32_t)
{
}

void R_StraightSetTint(uint32_t)
{
}

void R_StraightTintFilled(bool)
{
}

void R_StraightDrawLines(bool)
{
}

// The level editor's Untextured: never on in this test
bool R_SetPlainPicture(uint32_t)
{
	return false;
}

// What the list said in the log, kept so a check can count the lines
static std::vector<std::string> logLines;

void LogString(std::string const &logString)
{
	logLines.push_back(logString);
}

void Con_PrintError(std::string const &)
{
}

static int LogLinesContaining(char const *words)
{
	int count = 0;

	for (size_t i = 0; i < logLines.size(); i++)
	{
		if (logLines[i].find(words) != std::string::npos)
		{
			count++;
		}
	}

	return count;
}

// ---- A list with its buffers, and the shapes written into it ------------------------------------------------------

static uint32_t const kMaxVertices = 4096; // these two are the game's own numbers, from avpx/renderer/direct3d9/d3_func.cpp
static uint32_t const kMaxIndices  = 9216;
static uint32_t const kMainListCorners = 40960;   // and the main list's room, also d3_func.cpp's (CheckTheMainListsRoom reads it there)
static uint32_t const kMainListIndices = kMainListCorners * 6;   // and its index numbers, 6 a corner (the same)

struct TestList
{
	VertexBuffer vertexBuffer;
	IndexBuffer indexBuffer;
	VertexDeclaration declaration;

	VertexBuffer *vb;
	IndexBuffer *ib;
	VertexDeclaration *decl;

	RenderList list;

	unsigned char *corners;
	uint32_t cornerSize;
	uint16_t *indices;
	uint32_t written; // which corner comes next, like orthoVBOffset, pVb and the others in the game

	TestList(char const *name, size_t items, uint32_t cornerRoom, uint32_t indexRoom, uint32_t stride):
		vb(&vertexBuffer),
		ib(&indexBuffer),
		decl(&declaration),
		list(name, items, &vb, &ib, &decl),
		corners(0),
		cornerSize(stride),
		indices(0),
		written(0)
	{
		vertexBuffer.Create(cornerRoom, stride, USAGE_DYNAMIC);
		indexBuffer.Create(indexRoom, USAGE_DYNAMIC);
	}

	// What LockExecuteBuffer does for each list at the start of a frame and after a flush
	void Open()
	{
		void *memory = 0;
		vertexBuffer.Lock(&memory);
		corners = static_cast<unsigned char *>(memory);
		indexBuffer.Lock(&indices);
		list.Reset();
		written = 0;
	}

	// What UnlockExecuteBufferAndPrepareForUse does
	void Close()
	{
		vertexBuffer.Unlock();
		indexBuffer.Unlock();
	}

	bool NothingPastTheEnd()
	{
		return PatternUntouched(&vertexBuffer) && PatternUntouched(&indexBuffer);
	}

	void WriteCorners(uint32_t howMany)
	{
		for (uint32_t i = 0; i < howMany; i++)
		{
			memset(corners + static_cast<size_t>(written) * cornerSize, 0x11, cornerSize);
			written++;
		}
	}
};

// One flat rectangle, in the order DrawFontQuad and the other screen writers do it
static bool WriteScreenQuad(TestList &t, texID_t picture)
{
	if (!t.list.AddItem(4, picture, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_CLAMP))
	{
		return false;
	}

	t.WriteCorners(4);
	t.list.CreateOrthoIndices(t.indices);
	return true;
}

// One shape with any number of corners, in the order D3D_Decal_Output and D3D_Particle_Output do it
static bool WriteShape(TestList &t, uint32_t corners, texID_t picture)
{
	if (!t.list.AddItem(corners, picture, TRANSLUCENCY_NORMAL))
	{
		return false;
	}

	t.WriteCorners(corners);
	t.list.CreateIndices(t.indices, corners);
	return true;
}

// ---- The checks -------------------------------------------------------------------------------------------------------

// The room check trusts GetNumIndices to say how many index numbers the writing will use
static void CheckTheCountsAgree()
{
	printf("The number of index numbers a shape is said to need:\n");

	for (uint32_t corners = 3; corners <= 12; corners++)
	{
		TestList t("counts", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		bool const added = WriteShape(t, corners, 1);
		Check(added && t.indexBuffer.GetSize() == GetNumIndices(corners), std::to_string(corners) + " corners write exactly as many index numbers as GetNumIndices says");
		t.Close();
	}

	{
		TestList t("counts", 10, 1000, 2000, sizeof(ORTHOVERTEX));
		t.Open();
		bool added = t.list.AddItem(256, 15 * 15 * 6, 1, TRANSLUCENCY_NORMAL);

		// the two triangles for each of the 15 x 15 squares of the water and molten metal meshes
		for (int square = 0; added && square < 15 * 15; square++)
		{
			t.list.AddTriangle(t.indices, 0, 1, 16, 256);
			t.list.AddTriangle(t.indices, 1, 17, 16, 256);
		}

		Check(added && t.indexBuffer.GetSize() == 15 * 15 * 6, "the 256-corner mesh writes exactly the 1,350 index numbers it is added with");
		Check(GetNumIndices(256) == 254 * 3, "and a polygon of 256 corners is counted as any polygon is, (256 - 2) x 3: the mesh's own count is no special case of it");
		t.Close();
	}

	for (uint32_t corners = 1; corners <= 2; corners++)
	{
		TestList t("counts", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		bool const added = WriteShape(t, corners, 1);
		Check(added && t.indexBuffer.GetSize() == 0 && GetNumIndices(corners) == 0, std::to_string(corners) + " corners aren't a shape, so no index numbers are said to be needed, and none are written");
		t.Close();
	}
}

// Which corners make which triangle, from how the game has always done it up to eight corners. Nine and up carry on the same way.
static void CheckTheTriangles()
{
	printf("Which corners make which triangle:\n");

	struct Expected
	{
		uint32_t corners;
		std::vector<int> triangles;
	};

	Expected const expected[] =
	{
		{ 3, { 0,2,1 } },
		{ 4, { 0,1,2, 0,2,3 } },
		{ 5, { 0,1,4, 1,3,4, 1,2,3 } },
		{ 6, { 0,4,5, 0,3,4, 0,2,3, 0,1,2 } },
		{ 7, { 0,5,6, 0,4,5, 0,3,4, 0,2,3, 0,1,2 } },
		{ 8, { 0,6,7, 0,5,6, 0,4,5, 0,3,4, 0,2,3, 0,1,2 } },
		{ 9, { 0,7,8, 0,6,7, 0,5,6, 0,4,5, 0,3,4, 0,2,3, 0,1,2 } },
	};

	for (size_t e = 0; e < sizeof(expected) / sizeof(expected[0]); e++)
	{
		TestList t("triangles", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();

		// a shape first, so that these corners aren't numbered from zero
		bool const first = WriteShape(t, 4, 1);
		uint32_t const startIndex = t.indexBuffer.GetSize();
		bool const added = WriteShape(t, expected[e].corners, 1);
		bool same = first && added && (t.indexBuffer.GetSize() - startIndex == expected[e].triangles.size());

		for (size_t i = 0; same && i < expected[e].triangles.size(); i++)
		{
			same = t.indices[startIndex + i] == 4 + expected[e].triangles[i];
		}

		Check(same, std::to_string(expected[e].corners) + " corners make the triangles they always have");
		t.Close();
	}

	// A shape with nine corners used to say it needed index numbers, and write none, so that the draw read whatever was already there
	{
		TestList t("nine", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		bool const added = WriteShape(t, 9, 1);
		t.Close();
		drawn.clear();
		t.list.Draw();
		Check(added && drawn.size() == 1 && drawn[0].triangles == 7, "a nine-cornered shape draws its seven triangles");
		Check(drawn.size() == 1 && drawn[0].startIndex + drawn[0].triangles * 3 == t.indexBuffer.GetSize(), "from exactly the index numbers it wrote");
	}
}

// A list's buffers can be gone: they're let go of while the game gets the graphics card back
static void CheckMissingBuffers()
{
	printf("A list whose buffers aren't there:\n");

	TestList t("missing", 10, 100, 100, sizeof(ORTHOVERTEX));
	t.vb = 0;
	t.ib = 0;

	Check(!t.list.Check(4), "it has no room");
	Check(!t.list.AddItem(4, 1, TRANSLUCENCY_NORMAL), "it says no to a shape");
	Check(t.list.GetLeftOutBecauseClosed() == 1, "and counts it as closed");
	Check(t.list.GetSize() == 0, "and saves nothing");
	t.list.CreateOrthoIndices(0);
	t.list.CreateIndices(0, 4);
	t.list.AddTriangle(0, 0, 1, 2, 3);
	t.list.IncrementIndexCount(3);
	t.list.Reset();
	t.list.AddCommand(kCommandZWriteDisable);
	drawn.clear();
	t.list.Draw();
	Check(drawn.empty() && t.list.GetVertexCount() == 0 && t.list.GetIndexCount() == 0, "and everything else it can be asked to do is safe");

	t.vb = &t.vertexBuffer;
	t.ib = &t.indexBuffer;
	t.Open();
	Check(WriteScreenQuad(t, 1), "and when they're back, it carries on");
	t.Close();

	t.decl = 0;
	drawn.clear();
	t.list.Draw();
	Check(drawn.empty(), "and with no description of its corners, it draws nothing");
}

// What's used can be set in several ways, so the room check can't assume it's never past the room
static void CheckSizesPastTheRoom()
{
	printf("A list said to hold more than it has room for:\n");

	{
		TestList t("past", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		t.vertexBuffer.SetSize(101);
		Check(!t.list.Check(1), "too many corners: no room, instead of wrapping round to a lot of room");
		t.vertexBuffer.SetSize(0xFFFFFFF0u);
		Check(!t.list.Check(1), "far too many corners: no room");
		Check(!t.list.AddItem(4, 1, TRANSLUCENCY_NORMAL), "and a shape is refused");
		t.Close();
	}

	{
		TestList t("past", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		t.indexBuffer.SetSize(101);
		Check(!t.list.Check(3), "too many index numbers: no room");
		t.list.AddTriangle(t.indices, 0, 1, 2, 3);
		Check(t.indexBuffer.GetSize() == 101 && t.NothingPastTheEnd(), "and no more are written");
		t.Close();
	}
}

// Asking for room for a certain number of each, which is what an overlay in two parts does
static void CheckRoomForTwoParts()
{
	printf("Room for a shape in two parts:\n");

	TestList t("parts", 10, 8, 12, sizeof(ORTHOVERTEX));
	t.Open();
	Check(t.list.Check(8, 12), "two rectangles fit in exactly their room");
	Check(!t.list.Check(9, 12), "one corner more doesn't");
	Check(!t.list.Check(8, 13), "and neither does one index number more");
	Check(WriteScreenQuad(t, 1), "the first goes in");
	Check(!t.list.Check(8, 12), "and then two more don't fit");
	Check(t.list.Check(4, 6), "but one does");
	uint32_t const before = t.list.GetLeftOutBecauseFull();
	logLines.clear();
	t.list.NoteLeftOutBecauseFull();
	t.list.NoteLeftOutBecauseFull();
	Check(t.list.GetLeftOutBecauseFull() == before + 2, "what an overlay leaves out is counted");
	Check(LogLinesContaining("parts is full") == 1, "and said once");
	t.Close();
}

// A mesh only has one AddItem for all its triangles, so nothing stops the triangles but the code writing them
static void CheckTrianglesCantRunOver()
{
	printf("Too many triangles for what was saved:\n");

	TestList t("mesh", 10, 300, 12, sizeof(ORTHOVERTEX));
	t.Open();
	bool const added = t.list.AddItem(4, 1, TRANSLUCENCY_NORMAL);

	for (int i = 0; i < 2000; i++)
	{
		t.list.AddTriangle(t.indices, 0, 1, 2, 4);
	}

	Check(added && t.indexBuffer.GetSize() == 12, "they stop at the end of the room");
	Check(t.NothingPastTheEnd(), "and nothing is written past the end");
	Check(t.list.GetLeftOutBecauseFull() > 0, "and it's counted");
	t.Close();
}

// Each of the game's four kinds of buffer, at its real size, filled with rectangles until the list says no
static void CheckFillingEveryList()
{
	printf("Filling the game's lists at their real sizes:\n");

	struct Size
	{
		char const *name;
		size_t items;
		uint32_t cornerRoom;
		uint32_t indexRoom;
		uint32_t stride;
		uint32_t rectanglesThatFit;
	};

	Size const sizes[] =
	{
		{ "orthoList",    50,  kMaxVertices,     kMaxIndices * 3,     sizeof(ORTHOVERTEX),    1024 },
		{ "particleList", 200, kMaxVertices * 6, kMaxIndices * 6 * 3, sizeof(PARTICLEVERTEX), 6144 },
		{ "decalList",    200, 8192 * 2,         12288 * 2,           sizeof(DECAL_VERTEX),   4096 },
		{ "mainList",     400, kMainListCorners, kMainListIndices, sizeof(D3DLVERTEX),     kMainListCorners / 4 },
	};

	for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++)
	{
		std::string const name = sizes[s].name;
		TestList t(sizes[s].name, sizes[s].items, sizes[s].cornerRoom, sizes[s].indexRoom, sizes[s].stride);
		t.Open();

		// Five more than fit, so a list that says yes too often writes well past its end
		uint32_t accepted = 0;
		uint32_t const tries = sizes[s].rectanglesThatFit + 5;

		for (uint32_t i = 0; i < tries; i++)
		{
			if (WriteScreenQuad(t, 1))
			{
				accepted++;
			}
		}

		Check(accepted == sizes[s].rectanglesThatFit, name + " takes exactly the rectangles that fit, " + std::to_string(accepted));
		Check(t.list.GetLeftOutBecauseFull() == 5, name + " counts the 5 it refused as full");
		Check(t.list.GetLeftOutBecauseClosed() == 0, name + " counts none of them as closed");
		Check(t.vertexBuffer.GetSize() <= t.vertexBuffer.GetCapacity(), name + " says it holds no more corners than it has room for");
		Check(t.indexBuffer.GetSize() <= t.indexBuffer.GetCapacity(), name + " says it holds no more index numbers than it has room for");
		Check(t.NothingPastTheEnd(), name + " had nothing written past the end of its buffers");
		t.Close();
	}
}

// Running out of index numbers has to stop a shape just as running out of corners does
static void CheckIndexRoomCounts()
{
	printf("When index numbers run out first:\n");

	{
		TestList t("indexes", 10, kMaxVertices, 12, sizeof(ORTHOVERTEX));
		t.Open();
		bool const first = WriteScreenQuad(t, 1);
		bool const second = WriteScreenQuad(t, 1);
		bool const third = WriteScreenQuad(t, 1);
		Check(first && second && !third, "with room for 12 index numbers, two rectangles fit and a third doesn't");
		Check(t.indexBuffer.GetSize() == 12, "the two rectangles used all 12");
		Check(t.vertexBuffer.GetSize() == 8, "the third one saved no corners");
		Check(t.NothingPastTheEnd(), "nothing was written past the end");
		t.Close();
	}

	{
		TestList t("indexes", 10, kMaxVertices, 11, sizeof(ORTHOVERTEX));
		t.Open();
		bool const first = WriteScreenQuad(t, 1);
		bool const second = WriteScreenQuad(t, 1);
		Check(first && !second, "with room for 11 index numbers, one rectangle fits and the second doesn't");
		Check(t.NothingPastTheEnd(), "nothing was written past the end");
		t.Close();
	}

	{
		// Five-cornered shapes use up decalList's index numbers before its corners: 24,576 / 9 is 2,730
		TestList t("decals", 200, 8192 * 2, 12288 * 2, sizeof(DECAL_VERTEX));
		t.Open();
		uint32_t accepted = 0;

		for (uint32_t i = 0; i < 3000; i++)
		{
			if (WriteShape(t, 5, 1))
			{
				accepted++;
			}
		}

		Check(accepted == 2730, "decalList takes exactly 2,730 five-cornered shapes, " + std::to_string(accepted));
		Check(t.NothingPastTheEnd(), "nothing was written past the end");
		t.Close();
	}
}

// Shapes of mixed sizes, to reach every way the room can run out, in a fixed order so a failure can be repeated
static void CheckMixedShapes()
{
	printf("Filling with shapes of mixed sizes:\n");

	bool agreed = true;
	bool inside = true;
	uint32_t refusals = 0;

	for (uint32_t round = 0; round < 20; round++)
	{
		TestList t("mixed", 2, 500 + round * 37, 700 + round * 53, sizeof(DECAL_VERTEX));
		t.Open();
		uint32_t state = 12345 + round;

		for (uint32_t i = 0; i < 1000; i++)
		{
			state = state * 1103515245 + 12345;
			uint32_t const corners = 3 + ((state >> 16) % 6);

			// What Check says must be what AddItem does, or the main list's "make room first" would be wrong
			bool const saidYes = t.list.Check(corners);
			bool const didIt = WriteShape(t, corners, (state >> 8) & 3);

			agreed = agreed && (saidYes == didIt);
			refusals += didIt ? 0 : 1;
			inside = inside && (t.vertexBuffer.GetSize() <= t.vertexBuffer.GetCapacity()) && (t.indexBuffer.GetSize() <= t.indexBuffer.GetCapacity());
		}

		inside = inside && t.NothingPastTheEnd();
		t.Close();
	}

	Check(refusals > 0, "the lists did fill up, with " + std::to_string(refusals) + " shapes refused");
	Check(agreed, "Check and AddItem gave the same answer every time");
	Check(inside, "no list went past the end of its buffers");
}

// A count too large to add up must not wrap round to a small number and get a yes
static void CheckHugeCounts()
{
	printf("A shape claiming a huge number of corners:\n");

	TestList t("huge", 10, 100, 100, sizeof(ORTHOVERTEX));
	t.Open();
	bool const hasSome = WriteScreenQuad(t, 1);
	uint32_t const huge[] = { 0xFFFFFFFFu, 0xFFFFFFFCu, 0x80000000u, 101u };

	for (size_t i = 0; i < sizeof(huge) / sizeof(huge[0]); i++)
	{
		uint32_t const corners = huge[i];
		Check(hasSome && !t.list.Check(corners), "there's no room for " + std::to_string(corners) + " corners");
		Check(!t.list.AddItem(corners, 1, TRANSLUCENCY_NORMAL), "the list refuses " + std::to_string(corners) + " corners");
	}

	Check(t.vertexBuffer.GetSize() == 4, "the refused shapes saved no corners");
	Check(t.list.GetLeftOutBecauseFull() == 4, "the 4 refusals are counted as full");
	t.Close();

	// Picked so that adding it to what's used would wrap round to almost nothing, in the corners and in the index numbers at once: with 12 index numbers used, this one needs 12 fewer than none
	TestList both("both", 10, 100, 100, sizeof(ORTHOVERTEX));
	both.Open();
	bool const two = WriteScreenQuad(both, 1) && WriteScreenQuad(both, 1);
	Check(two && !both.list.Check(0xFFFFFFFEu), "a count that would wrap both sums round still gets a no");
	both.Close();
}

// Writing to a closed buffer is the bug this test exists for
static void CheckClosedLists()
{
	printf("A list whose buffers are closed:\n");

	{
		TestList t("closed", 10, 100, 100, sizeof(ORTHOVERTEX));
		Check(!t.list.AddItem(4, 1, TRANSLUCENCY_NORMAL), "a list that has never been opened says no");
		Check(t.list.GetLeftOutBecauseClosed() == 1, "and counts it as closed");
		Check(t.list.GetLeftOutBecauseFull() == 0, "not as full");
		Check(t.vertexBuffer.GetSize() == 0 && t.indexBuffer.GetSize() == 0 && t.list.GetSize() == 0, "and has saved nothing");
	}

	{
		TestList t("closed", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		bool const whileOpen = WriteScreenQuad(t, 1);
		t.Close();
		Check(whileOpen, "an open list says yes");
		Check(!WriteScreenQuad(t, 1), "the same list says no once it's closed, which is where particles and coronas used to be written");
		Check(t.list.GetLeftOutBecauseClosed() == 1, "and counts it as closed");
		Check(t.vertexBuffer.GetSize() == 4 && t.list.GetSize() == 1, "and has saved nothing more");
		t.Open();
		Check(WriteScreenQuad(t, 1), "and says yes again once it's opened");
		t.Close();
	}

	{
		TestList t("closed", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		t.vertexBuffer.Unlock();
		Check(!t.list.AddItem(4, 1, TRANSLUCENCY_NORMAL), "the list says no with only its corners closed");
		Check(t.list.GetLeftOutBecauseClosed() == 1, "and counts it as closed");
		t.Close();
	}

	{
		TestList t("closed", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		t.indexBuffer.Unlock();
		Check(!t.list.AddItem(4, 1, TRANSLUCENCY_NORMAL), "the list says no with only its index numbers closed");
		Check(t.list.GetLeftOutBecauseClosed() == 1, "and counts it as closed");
		t.Close();
	}

	{
		TestList t("closed", 10, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		t.Close();
		opensFail = true;
		t.Open();
		opensFail = false;
		Check(!t.list.AddItem(4, 1, TRANSLUCENCY_NORMAL), "the list says no when opening its buffers failed");
		Check(t.list.GetLeftOutBecauseClosed() == 1, "and counts it as closed");
	}
}

// The next frame must have all its room back
static void CheckTheNextFrame()
{
	printf("The frame after a full one:\n");

	TestList t("frames", 10, 8, 100, sizeof(ORTHOVERTEX));
	t.Open();
	bool const first = WriteScreenQuad(t, 1) && WriteScreenQuad(t, 1);
	bool const third = WriteScreenQuad(t, 1);
	Check(first && !third, "the first frame fits two rectangles and refuses a third");
	t.Close();
	t.Open();
	Check(WriteScreenQuad(t, 1) && WriteScreenQuad(t, 1), "the next frame has room for two again");
	Check(t.list.GetLeftOutBecauseFull() == 1, "and the count of what's been left out stays, for the log and for a test");
	Check(t.NothingPastTheEnd(), "nothing was written past the end");
	t.Close();
}

// A command is an entry in the list that isn't a shape, like "stop writing depth". Coronas and particles each add two.
static void CheckCommands()
{
	printf("Commands at the end of the list:\n");

	{
		TestList t("commands", 2, 100, 100, sizeof(ORTHOVERTEX));
		t.Open();
		bool inside = true;

		for (int i = 0; i < 40; i++)
		{
			t.list.AddCommand(kCommandZWriteDisable);
			inside = inside && (t.list.GetSize() <= t.list.GetItemRoom());
		}

		Check(inside, "40 commands in a row never run past the end of a list made with room for 2");
		Check(t.list.GetSize() == 40, "all 40 are there");
		commandsRun = 0;
		t.list.Draw();
		Check(commandsRun == 40, "and all 40 are carried out when the list is drawn");
		t.Close();
	}

	{
		TestList t("commands", 2, 400, 800, sizeof(ORTHOVERTEX));
		t.Open();
		bool inside = true;

		for (int i = 0; i < 30; i++)
		{
			inside = inside && WriteScreenQuad(t, static_cast<texID_t>(1 + (i & 1)));
			inside = inside && (t.list.GetSize() <= t.list.GetItemRoom());
			t.list.AddCommand(kCommandZWriteDisable);
			inside = inside && (t.list.GetSize() <= t.list.GetItemRoom());
			t.list.AddCommand(kCommandZWriteEnable);
			inside = inside && (t.list.GetSize() <= t.list.GetItemRoom());
		}

		Check(inside, "shapes and pairs of commands in turn never run past the end of the list");
		Check(t.list.GetSize() == 90, "there are 30 shapes and 60 commands");
		t.Close();
	}
}

// ---- Added 2026-11-09 by Melanikus for the AvP port (#177): see-through polygons without depth
// The 1999 game drew its glass and its particles in one stretch with depth writes off, so particles behind a window showed. This port
// draws the particles after the whole main list, so glass that wrote depth hid them. Between kCommandSeeThroughWithoutDepth and
// kCommandSeeThroughWithDepth, see-through polygons don't write depth; solid ones still do; the sky's own commands still win, and the sky
// still counts as solid; and a list its caller draws with depth writes off (the decals) is left that way.

static std::string ReadSourceFile(char const *name);   // below, with the other checks that read the game's source

// One four-cornered polygon of the given kind, with its own picture, so a check can find it among what was drawn
static bool WriteQuadOfKind(TestList &t, texID_t picture, enum TRANSLUCENCY_TYPE kind)
{
	if (!t.list.AddItem(4, picture, kind))
	{
		return false;
	}

	t.WriteCorners(4);
	t.list.CreateIndices(t.indices, 4);
	return true;
}

// -1 if that picture wasn't drawn, 0 if it was drawn without depth writes, 1 if with them
static int DrawnWithDepth(texID_t picture)
{
	int found = -1;

	for (size_t i = 0; i < drawn.size(); i++)
	{
		if (drawn[i].picture == picture)
		{
			found = drawn[i].depthWritten ? 1 : 0;
		}
	}

	return found;
}

static std::string WithoutReturns(std::string const &text)
{
	std::string out;

	for (size_t i = 0; i < text.size(); i++)
	{
		if (text[i] != '\r')
		{
			out += text[i];
		}
	}

	return out;
}

static void CheckGlassWithoutDepth()
{
	printf("See-through polygons without depth, between their two commands (#177):\n");

	texID_t const kSky = 11, kWall = 12, kGlass = 13, kBolt = 14, kSmoke = 15, kSkyInside = 16, kDirt = 17, kGlassAfter = 18;

	{
		TestList t("glass", 32, 400, 800, sizeof(ORTHOVERTEX));
		t.Open();
		bool written = true;
		t.list.AddCommand(kCommandZWriteDisable);
		written = written && WriteQuadOfKind(t, kSky, TRANSLUCENCY_GLOWING);
		t.list.AddCommand(kCommandZWriteEnable);
		written = written && WriteQuadOfKind(t, kWall, TRANSLUCENCY_OFF);
		t.list.AddCommand(kCommandSeeThroughWithoutDepth);
		written = written && WriteQuadOfKind(t, kGlass, TRANSLUCENCY_NORMAL);
		written = written && WriteQuadOfKind(t, kBolt, TRANSLUCENCY_OFF);
		written = written && WriteQuadOfKind(t, kSmoke, TRANSLUCENCY_GLOWING);
		t.list.AddCommand(kCommandZWriteDisable);
		written = written && WriteQuadOfKind(t, kSkyInside, TRANSLUCENCY_GLOWING);
		t.list.AddCommand(kCommandZWriteEnable);
		written = written && WriteQuadOfKind(t, kDirt, TRANSLUCENCY_COLOUR);
		t.list.AddCommand(kCommandSeeThroughWithDepth);
		written = written && WriteQuadOfKind(t, kGlassAfter, TRANSLUCENCY_NORMAL);
		t.Close();
		Check(written, "a frame's sky, wall, glass, solid bolt, smoke, a sky inside the stretch, a mirror's dirt and glass after it all went in");

		depthWritesNow = ZWRITE_ENABLED;
		drawn.clear();
		t.list.Draw();
		Check(DrawnWithDepth(kSky) == 0 && DrawnWithDepth(kWall) == 1, "before the stretch: the sky without depth, as always, and a wall with it");
		Check(DrawnWithDepth(kGlass) == 0 && DrawnWithDepth(kSmoke) == 0 && DrawnWithDepth(kDirt) == 0,
			"in the stretch, glass and the other see-through polygons don't write depth, so particles drawn after them still show");
		Check(DrawnWithDepth(kBolt) == 1, "but a solid polygon there still writes depth, or the walls drawn later would paint over it");
		Check(DrawnWithDepth(kSkyInside) == 0, "and the sky's own commands still win inside it");
		Check(DrawnWithDepth(kGlassAfter) == 1 && depthWritesNow == ZWRITE_ENABLED, "after the stretch, glass writes depth again, and the list leaves depth writes on");

		drawn.clear();
		t.list.Draw(RenderList::kSolid);
		Check(DrawnWithDepth(kSky) == 0 && DrawnWithDepth(kSkyInside) == 0 && DrawnWithDepth(kWall) == 1 && DrawnWithDepth(kBolt) == 1 &&
			DrawnWithDepth(kGlass) == -1 && DrawnWithDepth(kSmoke) == -1 && DrawnWithDepth(kDirt) == -1 && DrawnWithDepth(kGlassAfter) == -1,
			"the solid half: the wall and the bolt with depth, both skies without (the sky still counts as solid), and nothing see-through");
		Check(depthWritesNow == ZWRITE_ENABLED, "and depth writes are on after it");

		drawn.clear();
		t.list.Draw(RenderList::kSeeThrough);
		Check(DrawnWithDepth(kGlass) == 0 && DrawnWithDepth(kSmoke) == 0 && DrawnWithDepth(kDirt) == 0 && DrawnWithDepth(kGlassAfter) == 1 &&
			DrawnWithDepth(kWall) == -1 && DrawnWithDepth(kBolt) == -1 && DrawnWithDepth(kSky) == -1 && DrawnWithDepth(kSkyInside) == -1,
			"the see-through half: the stretch's glass without depth, the glass after it with depth, and nothing solid");
		Check(depthWritesNow == ZWRITE_ENABLED, "and depth writes are on after it");
	}

	{
		TestList t("open", 8, 100, 200, sizeof(ORTHOVERTEX));
		t.Open();
		t.list.AddCommand(kCommandSeeThroughWithoutDepth);
		bool const written = WriteQuadOfKind(t, kGlass, TRANSLUCENCY_NORMAL);
		t.Close();
		depthWritesNow = ZWRITE_ENABLED;
		drawn.clear();
		t.list.Draw();
		Check(written && DrawnWithDepth(kGlass) == 0 && depthWritesNow == ZWRITE_ENABLED,
			"a list drawn with its stretch still open (it filled up mid-frame) draws the glass without depth, then puts depth writes back on");
	}

	{
		TestList t("decals", 8, 100, 200, sizeof(ORTHOVERTEX));
		t.Open();
		bool const written = WriteQuadOfKind(t, kWall, TRANSLUCENCY_OFF) && WriteQuadOfKind(t, kGlass, TRANSLUCENCY_NORMAL);
		t.Close();
		depthWritesNow = ZWRITE_DISABLED;
		drawn.clear();
		t.list.Draw();
		Check(written && DrawnWithDepth(kWall) == 0 && DrawnWithDepth(kGlass) == 0 && depthWritesNow == ZWRITE_DISABLED,
			"a list its caller draws with depth writes off, with no stretch in it, is left that way: nothing turns them on");
		depthWritesNow = ZWRITE_ENABLED;
	}

	// Where the game opens and closes the stretch (read, not run: it needs the whole game)
	std::string const particles = WithoutReturns(ReadSourceFile("avpx/game/effects/particle.cpp"));
	std::string const render = WithoutReturns(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"));
	size_t const handle = particles.find("void HandleParticleSystem(void)\n{");
	size_t const handleEnd = handle == std::string::npos ? std::string::npos : particles.find("\n}\n", handle);
	std::string const handling = handleEnd == std::string::npos ? std::string() : particles.substr(handle, handleEnd + 3 - handle);
	Check(handling.find("PostLandscapeRendering();\n") != std::string::npos &&
		handling.find("\tD3D_SeeThroughWithoutDepth_Begin();\n\tOutputTranslucentPolyList();\n") != std::string::npos &&
		handling.find("\tD3D_SeeThroughWithoutDepth_End();\n}\n") != std::string::npos,
		"SOURCE: the particles' frame opens the stretch just before the glass goes out, sorted with the particles, and closes it at its end, as 1999's did");

	size_t const begin = render.find("void D3D_SeeThroughWithoutDepth_Begin()\n{\n\tseeThroughWithoutDepth = true;\n\tmainList->AddCommand(kCommandSeeThroughWithoutDepth);\n}\n");
	size_t const end = render.find("void D3D_SeeThroughWithoutDepth_End()\n{\n\tseeThroughWithoutDepth = false;\n\tmainList->AddCommand(kCommandSeeThroughWithDepth);\n}\n");
	Check(begin != std::string::npos && end != std::string::npos, "SOURCE: opening the stretch puts its start on the main list, and closing it puts its end there");

	size_t const flush = render.find("static void FlushLists()\n{");
	size_t const flushEnd = flush == std::string::npos ? std::string::npos : render.find("\n}\n", flush);
	std::string const flushing = flushEnd == std::string::npos ? std::string() : render.substr(flush, flushEnd - flush);
	size_t const relock = flushing.find("LockExecuteBuffer();\n");
	size_t const again = flushing.find("if (seeThroughWithoutDepth)\n\t{\n\t\tmainList->AddCommand(kCommandSeeThroughWithoutDepth);");
	Check(relock != std::string::npos && again != std::string::npos && relock < again,
		"SOURCE: a list drawn and started again in the middle of the stretch gets its start again");

	size_t const frameStart = render.find("void ThisFramesRenderingHasBegun()\n{");
	size_t const reset = render.find("\tseeThroughWithoutDepth = false;\n", frameStart);
	size_t const sceneStarts = render.find("R_BeginScene()", frameStart);
	Check(frameStart != std::string::npos && reset != std::string::npos && sceneStarts != std::string::npos && reset < sceneStarts,
		"SOURCE: and a frame always starts outside the stretch");

	Check(render.find("\t\t\tD3D_SeeThroughWithoutDepth_Begin();\n\t\t\tRenderParticlesInMirror();\n\t\t\tRenderMirrorSurface();\n\t\t\tRenderMirrorSurface2();\n\t\t\tD3D_SeeThroughWithoutDepth_End();\n") != std::string::npos,
		"SOURCE: the mirror's dirt goes on without depth too, so the smoke and flashes in the mirror show through it");
}

// What the list draws afterwards has to be exactly what was written
static void CheckWhatGetsDrawn()
{
	printf("What a list draws after it has refused something:\n");

	{
		TestList t("drawn", 2, kMaxVertices, kMaxIndices * 3, sizeof(ORTHOVERTEX));
		t.Open();
		uint32_t accepted = 0;

		for (uint32_t i = 0; i < 1100; i++)
		{
			// a different picture each time, so the list can't join them into one batch
			accepted += WriteScreenQuad(t, 1 + (i & 1)) ? 1 : 0;
		}

		t.Close();
		drawn.clear();
		t.list.Draw();

		uint32_t triangles = 0;
		bool inside = true;

		for (size_t i = 0; i < drawn.size(); i++)
		{
			triangles += drawn[i].triangles;
			inside = inside && (drawn[i].startIndex + drawn[i].triangles * 3 <= t.indexBuffer.GetSize());
			inside = inside && (drawn[i].corners <= t.vertexBuffer.GetCapacity());
		}

		Check(accepted == 1024, "1024 rectangles fit");
		Check(drawn.size() == 1024, "they draw as 1024 batches");
		Check(triangles == 2048, "of two triangles each");
		Check(inside, "and no batch reaches past what was written");
	}

	{
		// A shape that's too big is refused, and a smaller one after it still fits and draws correctly
		TestList t("drawn", 10, 7, 100, sizeof(ORTHOVERTEX));
		t.Open();
		bool const quad = WriteShape(t, 4, 1);
		bool const tooBig = WriteShape(t, 4, 2);
		bool const triangle = WriteShape(t, 3, 2);
		t.Close();
		drawn.clear();
		t.list.Draw();

		Check(quad && !tooBig && triangle, "after a rectangle, a second is refused and a triangle still fits");
		Check(drawn.size() == 2, "they draw as two batches");
		Check(drawn.size() == 2 && drawn[0].startIndex == 0 && drawn[0].triangles == 2, "the first is the rectangle, two triangles");
		Check(drawn.size() == 2 && drawn[1].startIndex == 6 && drawn[1].triangles == 1, "the second is the triangle, starting right after it");
		Check(t.NothingPastTheEnd(), "nothing was written past the end");
	}

	{
		// Shapes that can join into one batch still join, and a refusal in between doesn't upset that
		TestList t("drawn", 10, 7, 100, sizeof(ORTHOVERTEX));
		t.Open();
		bool const quad = WriteShape(t, 4, 1);
		bool const tooBig = WriteShape(t, 4, 1);
		bool const triangle = WriteShape(t, 3, 1);
		t.Close();
		drawn.clear();
		t.list.Draw();

		Check(quad && !tooBig && triangle, "the same, with shapes that can join");
		Check(drawn.size() == 1 && drawn[0].triangles == 3, "they draw as one batch of three triangles");
	}
}

// A WATERFALL'S SHEET, AS AvPxFall_DrawSheet WROTE IT AT be0ea2c1: cols x rows squares, (cols + 1) x (rows + 1) corners, room asked for all its
// index numbers, then two triangles a square, (i, i + 1, below) and (i + 1, below + 1, below), with below = i + cols + 1. Added 2026-12-01 by
// Melanikus (Dietrich): the owner's three pictures of a waterfall with squares missing (alpha.0 waits on it). The sheets are on the card now
// (AvPxFall_DrawOnCard), and this is any mesh that writes its own triangles: it is added with its own index count, 6 a square (Frost, the
// same day). At be0ea2c1 the sheet was added by its corners alone, and given a fan's count
static bool WriteSheet(TestList &t, int cols, int rows)
{
	uint32_t const corners = (uint32_t)((cols + 1) * (rows + 1));

	if (!t.list.Check(corners, (uint32_t)(cols * rows * 6)))
	{
		return false;
	}

	if (!t.list.AddItem(corners, (uint32_t)(cols * rows * 6), 1, TRANSLUCENCY_NORMAL))
	{
		return false;
	}

	t.WriteCorners(corners);

	for (int r = 0; r < rows; r++)
	{
		for (int c = 0; c < cols; c++)
		{
			uint32_t const i = (uint32_t)(r * (cols + 1) + c), below = i + (uint32_t)(cols + 1);

			t.list.AddTriangle(t.indices, i, i + 1, below, corners);
			t.list.AddTriangle(t.indices, i + 1, below + 1, below, corners);
		}
	}

	return true;
}

// EVERY SQUARE OF A SHEET IS DRAWN: each grid a waterfall's sheet can have, 1 x 1 to 15 x 15 squares (avpx_water_card.h SheetGridFor: at most
// kSheetMostSquares a side), written into a list of its own and drawn; the list draws all 2 x cols x rows of its triangles, and nothing past what was
// written. At be0ea2c1 a shape added by its corners alone was given a fan's index numbers, (corners - 2) x 3, so a sheet drew (cols - 1) x (rows - 1)
// triangles too few, all but the grids one square wide or tall and 15 x 15 (whose 256 corners hit the stock mesh's count)
static void CheckSheetsDrawWhole()
{
	printf("A waterfall's sheet draws all its squares:\n");

	int grids = 0, shortGrids = 0;
	bool inside = true;
	std::string examples;

	for (int rows = 1; rows <= 15; rows++)
	{
		for (int cols = 1; cols <= 15; cols++)
		{
			TestList t("sheet", 4, 300, 1400, sizeof(ORTHOVERTEX));
			t.Open();
			bool const written = WriteSheet(t, cols, rows);
			t.Close();
			drawn.clear();
			t.list.Draw();

			uint32_t triangles = 0;

			for (size_t i = 0; i < drawn.size(); i++)
			{
				triangles += drawn[i].triangles;
				inside = inside && drawn[i].startIndex + drawn[i].triangles * 3 <= t.indexBuffer.GetSize() && drawn[i].corners <= t.vertexBuffer.GetSize();
			}

			uint32_t const squares = (uint32_t)(cols * rows);
			grids++;

			if (!written || triangles != 2 * squares)
			{
				shortGrids++;

				if (shortGrids <= 4)
				{
					examples += (examples.empty() ? "" : ", ") + std::to_string(cols) + " x " + std::to_string(rows) + " drew " + std::to_string(triangles) +
						" of " + std::to_string(2 * squares);
				}
			}
		}
	}

	Check(grids == 225 && shortGrids == 0, "every sheet from 1 x 1 to 15 x 15 squares draws its 2 x cols x rows triangles: " + std::to_string(shortGrids) + " of " +
		std::to_string(grids) + " grids short" + (examples.empty() ? std::string() : " (" + examples + ")"));
	Check(inside, "and no draw reaches past the index numbers and corners written");
}

// main and weapon are two lists sharing one pair of buffers, so room has to be shared too
static void CheckSharedBuffers()
{
	printf("Two lists sharing their buffers, as the main list and the weapon list do:\n");

	TestList t("mainList", 10, 40, 400, sizeof(D3DLVERTEX));
	RenderList weapon("weaponList", 10, &t.vb, &t.ib, &t.decl);
	t.Open();
	uint32_t accepted = 0;

	for (uint32_t i = 0; i < 50; i++)
	{
		RenderList &list = (i & 1) ? weapon : t.list;

		if (list.AddItem(4, 1, TRANSLUCENCY_NORMAL))
		{
			t.WriteCorners(4);
			list.CreateIndices(t.indices, 4);
			accepted++;
		}
	}

	Check(accepted == 10, "10 rectangles fit between them in room for 40 corners");
	Check(t.list.GetLeftOutBecauseFull() + weapon.GetLeftOutBecauseFull() == 40, "the other 40 were refused, whichever list asked");
	Check(t.NothingPastTheEnd(), "nothing was written past the end");
	t.Close();
}

// Rain: 999 drops of 3 corners each, reaching the main list when it's already busy
static void CheckRain()
{
	printf("Rain on a busy frame, at the main list's real size:\n");

	uint32_t const cornerRoom = kMainListCorners;
	uint32_t const busy = cornerRoom - 2480;   // what the level has already used in this frame: busy enough that the 999 drops don't fit (18,000 of the old 20,480)
	uint32_t const raindrops = 999;    // HandleRain(999) in PostLandscapeRendering
	uint32_t const fitting = (cornerRoom - busy) / 3;

	{
		// The old way: rain didn't ask. The list says no now, so nothing runs past the end, but some of the rain is lost.
		TestList t("mainList", 400, cornerRoom, kMainListIndices, sizeof(D3DLVERTEX));
		t.Open();
		bool level = true;

		for (uint32_t i = 0; i < busy / 4; i++)
		{
			level = level && WriteShape(t, 4, 1 + (i & 1));
		}

		uint32_t drops = 0;

		for (uint32_t i = 0; i < raindrops; i++)
		{
			drops += WriteShape(t, 3, 0) ? 1 : 0;
		}

		Check(level, "the level's shapes fit");
		Check(drops == fitting, "rain that doesn't make room gets " + std::to_string(fitting) + " of its drops in, " + std::to_string(drops));
		Check(t.NothingPastTheEnd(), "and nothing is written past the end of the buffers");
		t.Close();
	}

	{
		// The way D3D_DrawParticle_Rain does it now: when there's no room, draw what's waiting and start the list again
		TestList t("mainList", 400, cornerRoom, kMainListIndices, sizeof(D3DLVERTEX));
		t.Open();

		for (uint32_t i = 0; i < busy / 4; i++)
		{
			(void)WriteShape(t, 4, 1 + (i & 1));
		}

		uint32_t drops = 0;
		uint32_t flushes = 0;

		for (uint32_t i = 0; i < raindrops; i++)
		{
			if (!t.list.Check(3))
			{
				t.Close();
				t.Open();
				flushes++;
			}

			drops += WriteShape(t, 3, 0) ? 1 : 0;
		}

		Check(drops == raindrops, "rain that makes room gets all " + std::to_string(raindrops) + " drops in, " + std::to_string(drops));
		Check(flushes == 1, "it needed one flush to do that");
		Check(t.list.GetLeftOutBecauseFull() == 0, "and nothing was left out");
		Check(t.NothingPastTheEnd(), "and nothing is written past the end of the buffers");
		t.Close();
	}

	{
		// On a frame with room, rain makes no flush at all, so a frame like that looks just as it always has
		TestList t("mainList", 400, cornerRoom, kMainListIndices, sizeof(D3DLVERTEX));
		t.Open();
		uint32_t flushes = 0;

		for (uint32_t i = 0; i < raindrops; i++)
		{
			if (!t.list.Check(3))
			{
				flushes++;
			}

			(void)WriteShape(t, 3, 0);
		}

		Check(flushes == 0, "rain on a frame with room causes no flush");
		t.Close();
	}
}

// The log lines: one for each list and reason, and one for each quarter of room used
static void CheckTheLog()
{
	printf("What goes in the log:\n");

	{
		logLines.clear();
		TestList t("loudList", 10, 8, 100, sizeof(ORTHOVERTEX));
		TestList other("otherList", 10, 8, 100, sizeof(ORTHOVERTEX));
		t.Open();
		other.Open();

		for (int i = 0; i < 100; i++)
		{
			(void)WriteScreenQuad(t, 1);
			(void)WriteScreenQuad(other, 1);
		}

		Check(LogLinesContaining("loudList is full") == 1, "a list that refuses 98 shapes says it's full once");
		Check(LogLinesContaining("otherList is full") == 1, "another list says so for itself");
		t.Close();
		(void)WriteScreenQuad(t, 1);
		(void)WriteScreenQuad(t, 1);
		Check(LogLinesContaining("loudList was asked for a shape while it was closed") == 1, "and being closed gets its own single line");
		Check(t.list.GetLeftOutBecauseFull() == 98, "the count of full refusals is still exact");
		Check(t.list.GetLeftOutBecauseClosed() == 2, "and of closed ones");
		other.Close();
	}

	{
		logLines.clear();
		TestList t("reportList", 10, 4096, 27648, sizeof(ORTHOVERTEX));

		t.Open();
		Check(logLines.empty(), "a list opened for the first time says nothing");

		for (int i = 0; i < 200; i++)
		{
			(void)WriteScreenQuad(t, 1);
		}

		t.Close();
		t.Open();
		Check(logLines.empty(), "800 of 4,096 corners, under a quarter, says nothing");

		for (int i = 0; i < 300; i++)
		{
			(void)WriteScreenQuad(t, 1);
		}

		t.Close();
		t.Open();
		Check(LogLinesContaining("reportList reached 1200 of 4096 corners and 1800 of 27648 index numbers") == 1, "1,200 corners, past a quarter, gets one line with the numbers");

		for (int i = 0; i < 300; i++)
		{
			(void)WriteScreenQuad(t, 1);
		}

		t.Close();
		t.Open();
		Check(logLines.size() == 1, "the same quarter again adds no line");

		for (int i = 0; i < 1024; i++)
		{
			(void)WriteScreenQuad(t, 1);
		}

		t.Close();
		t.Open();
		Check(logLines.size() == 2, "a full list adds one more line");
		Check(LogLinesContaining("reportList reached 4096 of 4096 corners") == 1, "and it says how full");
		t.Close();
	}

	{
		// Index numbers can be the fuller of the two, and they count as well
		logLines.clear();
		TestList t("indexReport", 10, 4096, 24, sizeof(ORTHOVERTEX));
		t.Open();
		(void)WriteScreenQuad(t, 1);
		t.Close();
		t.Open();
		Check(LogLinesContaining("indexReport reached 4 of 4096 corners and 6 of 24 index numbers") == 1, "a list a quarter full of index numbers says so, whatever its corners say");
		t.Close();
	}
}

// A new buffer's counts are read before the first frame sets them, so they have to start at zero, not at whatever number
// was lying in that memory. This builds the buffers on memory full of a different number to show which it is.
static void CheckNewBuffersStartEmpty()
{
	printf("A brand new buffer:\n");

	alignas(VertexBuffer) unsigned char vertexMemory[sizeof(VertexBuffer)];
	memset(vertexMemory, 0xCD, sizeof(vertexMemory));
	VertexBuffer *vertexBuffer = new (vertexMemory) VertexBuffer;
	Check(vertexBuffer->GetSize() == 0, "holds no corners");
	vertexBuffer->~VertexBuffer();

	alignas(IndexBuffer) unsigned char indexMemory[sizeof(IndexBuffer)];
	memset(indexMemory, 0xCD, sizeof(indexMemory));
	IndexBuffer *indexBuffer = new (indexMemory) IndexBuffer;
	Check(indexBuffer->GetSize() == 0, "holds no index numbers");
	indexBuffer->~IndexBuffer();
}

// ---- Reading the real writers, as text ----------------------------------------------------------------------------------

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	path = path.substr(0, tests) + name;

	std::ifstream file(path.c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

// The code with its comments gone, and what's inside quotes gone, and anything in an #if 0, so none of those can be mistaken for code
static std::string JustTheCode(std::string const &source)
{
	std::string out;
	out.reserve(source.size());

	for (size_t i = 0; i < source.size();)
	{
		char const c = source[i];

		if (c == '/' && i + 1 < source.size() && source[i + 1] == '/')
		{
			while (i < source.size() && source[i] != '\n')
			{
				i++;
			}
		}
		else if (c == '/' && i + 1 < source.size() && source[i + 1] == '*')
		{
			std::string::size_type const end = source.find("*/", i + 2);
			i = (end == std::string::npos) ? source.size() : end + 2;
		}
		else if (c == '"' || c == '\'')
		{
			out += c;
			i++;

			while (i < source.size() && source[i] != c && source[i] != '\n')
			{
				i += (source[i] == '\\') ? 2 : 1;
			}

			if (i < source.size())
			{
				out += source[i];
				i++;
			}
		}
		else
		{
			out += c;
			i++;
		}
	}

	// The lines between an #if 0 and its #endif, counting any others inside it
	std::stringstream lines(out);
	std::string line, kept;
	int insideIfZero = 0;

	while (std::getline(lines, line))
	{
		std::string::size_type const first = line.find_first_not_of(" \t");
		std::string const trimmed = (first == std::string::npos) ? "" : line.substr(first);

		if (insideIfZero > 0)
		{
			insideIfZero += (trimmed.compare(0, 3, "#if") == 0) ? 1 : (trimmed.compare(0, 6, "#endif") == 0) ? -1 : 0;
			continue;
		}

		if (trimmed.compare(0, 5, "#if 0") == 0)
		{
			insideIfZero = 1;
			continue;
		}

		kept += line;
		kept += '\n';
	}

	return kept;
}

struct SourceFunction
{
	std::string name;
	std::string body;
};

// Splits code at the outermost braces. What comes before an opening brace says what it is, and it's a function if the name is followed by round brackets.
static std::vector<SourceFunction> SplitIntoFunctions(std::string const &code, bool *balanced)
{
	std::vector<SourceFunction> functions;
	int depth = 0;
	size_t headerStart = 0, bodyStart = 0;

	for (size_t i = 0; i < code.size(); i++)
	{
		char const c = code[i];

		if (c == '{')
		{
			if (depth == 0)
			{
				bodyStart = i + 1;
			}
			depth++;
		}
		else if (c == '}')
		{
			depth--;

			if (depth == 0)
			{
				std::string const header = code.substr(headerStart, bodyStart - 1 - headerStart);
				std::string::size_type const bracket = header.find('(');

				if (bracket != std::string::npos)
				{
					std::string::size_type end = bracket;

					while (end > 0 && isspace((unsigned char)header[end - 1]))
					{
						end--;
					}

					std::string::size_type start = end;

					while (start > 0 && (isalnum((unsigned char)header[start - 1]) || header[start - 1] == '_'))
					{
						start--;
					}

					SourceFunction const function = { header.substr(start, end - start), code.substr(bodyStart, i - bodyStart) };
					functions.push_back(function);
				}

				headerStart = i + 1;
			}
		}
		else if (c == ';' && depth == 0)
		{
			headerStart = i + 1;
		}
	}

	*balanced = (depth == 0);
	return functions;
}

static size_t SkipSpace(std::string const &text, size_t at)
{
	while (at < text.size() && isspace((unsigned char)text[at]))
	{
		at++;
	}

	return at;
}

// Where the round bracket that closes the one at this place is
static size_t ClosingBracket(std::string const &text, size_t open)
{
	int depth = 0;

	for (size_t i = open; i < text.size(); i++)
	{
		depth += (text[i] == '(') ? 1 : (text[i] == ')') ? -1 : 0;

		if (depth == 0)
		{
			return i;
		}
	}

	return std::string::npos;
}

static int CountOf(std::string const &text, std::string const &words)
{
	int count = 0;

	for (std::string::size_type at = text.find(words); at != std::string::npos; at = text.find(words, at + words.size()))
	{
		count++;
	}

	return count;
}

// The checks on the source, kept apart from running it, so that a test of the checks themselves can hand them broken copies
struct SourceFindings
{
	std::vector<std::string> addItemNotFollowed;     // writers that don't stop when a list says no
	std::vector<std::string> wrongWayOut;            // those that stop the wrong way
	std::vector<std::string> mainWithoutRoom;        // main list writers that don't make room first
	std::vector<std::string> avpxFlushing;           // AvPx's own main list writers that flush the lists, which they never may
	int avpxWritersRead = 0;                         // AvPx's own main list writers read (their names start "AvPx")
	std::vector<std::string> avpxCallsUnasked;       // AvPx's own functions that hand a shape to one of the game's main list writers unasked
	int avpxCallsRead = 0;                           // such hand-overs read
	std::vector<std::string> avpxLeavesNoRoom;       // AvPx's own main list checks that don't ask for the rest of the frame's room too (keep)
	int avpxChecksRead = 0;                          // AvPx's own main list checks read
	std::vector<std::string> avpxRainInMainList;     // AvPx's rain writing to the main list, or handing a drop to the game's rain writer
	int avpxRainRead = 0;                            // AvPxRain_Draw read
	std::vector<std::string> avpxFallInMainList;     // AvPx's waterfall functions writing to the main list, or handing a shape to one of the game's writers
	int avpxFallRead = 0;                            // AvPx's waterfall functions read (their names start "AvPxFall_")
	std::vector<std::string> avpxFallMarksKept;      // the waterfalls' card draw able to return before it has cleared the frame's sheet marks
	int avpxFallCardRead = 0;                        // AvPxFall_DrawOnCard read
	std::vector<std::string> writesBeforeAsking;     // corners written ahead of asking for room
	std::vector<std::string> wrongCornerCount;       // a different number of corners from what was asked for
	std::vector<std::string> flushOutsideTheHelper;  // places that flush the lists by hand, with no check that the frame is open
	std::vector<std::string> twoPartsUnchecked;      // two-part overlays that don't ask for room for both
	bool writesBeforeClosing;
	bool executeWrites;
	bool flushChecksTheFrame;
	bool frameEndChecksTheFrame;
	bool frameEndAlwaysFinishes;
	bool frameEndForgetsCasters;
	bool frameEndEmptiesTheLists;
	bool frameStartRemembers;
	int writersRead;
	int mainWritersRead;
	bool balanced;
};

// Where a word first stands on its own in a text (no letter, digit or _ either side of it), or npos
static std::string::size_type FirstWordAt(std::string const &text, char const *word)
{
	std::string::size_type const length = strlen(word);

	for (std::string::size_type at = text.find(word); at != std::string::npos; at = text.find(word, at + 1))
	{
		bool const before = at > 0 && (isalnum((unsigned char)text[at - 1]) || text[at - 1] == '_');
		bool const after = at + length < text.size() && (isalnum((unsigned char)text[at + length]) || text[at + length] == '_');

		if (!before && !after)
		{
			return at;
		}
	}

	return std::string::npos;
}

static SourceFindings ReadTheWriters(std::string const &source)
{
	SourceFindings found;
	std::string const code = JustTheCode(source);
	std::vector<SourceFunction> const functions = SplitIntoFunctions(code, &found.balanced);

	found.writesBeforeClosing = false;
	found.executeWrites = false;
	found.flushChecksTheFrame = false;
	found.frameEndChecksTheFrame = false;
	found.frameEndAlwaysFinishes = false;
	found.frameEndForgetsCasters = false;
	found.frameStartRemembers = false;
	found.writersRead = 0;
	found.mainWritersRead = 0;

	// The lists a writer can add to. coronaList shares the screen list's buffers (#178). The ones from firstMainList on share the main buffers,
	// and anything adding to those has to make room first (below).
	static char const * const lists[] = { "orthoList", "coronaList", "particleList", "decalList", "mainList", "weaponList" };
	static size_t const firstMainList = 4;
	static char const * const stores[] = { "orthoVertex[", "particleVertex[", "decalVertex[", "mainVertex[" };

	for (size_t f = 0; f < functions.size(); f++)
	{
		SourceFunction const &function = functions[f];
		std::string const &body = function.body;

		// Every AddItem has to be the question of an if, and the answer no has to leave
		size_t firstAdd = std::string::npos;
		size_t firstMainAdd = std::string::npos;
		int adds = 0;

		for (size_t l = 0; l < sizeof(lists) / sizeof(lists[0]); l++)
		{
			std::string const call = std::string(lists[l]) + "->AddItem(";

			for (std::string::size_type at = body.find(call); at != std::string::npos; at = body.find(call, at + call.size()))
			{
				adds++;
				firstAdd = (at < firstAdd) ? at : firstAdd;

				if (l >= firstMainList)
				{
					firstMainAdd = (at < firstMainAdd) ? at : firstMainAdd;
				}

				size_t const before = body.find_last_not_of(" \t\r\n", at - 1);
				bool const asked = before != std::string::npos && before >= 4 && body.compare(before - 4, 5, "if (!") == 0;
				size_t const end = ClosingBracket(body, at + call.size() - 1);
				bool stops = false;

				if (asked && end != std::string::npos)
				{
					size_t next = SkipSpace(body, end + 1);

					if (next < body.size() && body[next] == ')')
					{
						next = SkipSpace(body, next + 1);

						if (next < body.size() && body[next] == '{')
						{
							next = SkipSpace(body, next + 1);
						}

						bool const leavesByReturn = body.compare(next, 7, "return;") == 0;
						bool const leavesByContinue = body.compare(next, 9, "continue;") == 0;

						stops = leavesByReturn || leavesByContinue;

						// A corona is in a loop, and the end of its function has to run. Everything else just leaves.
						if ((function.name == "DrawCoronas") != leavesByContinue)
						{
							found.wrongWayOut.push_back(function.name);
						}
					}
				}

				if (!stops)
				{
					found.addItemNotFollowed.push_back(function.name);
				}
			}
		}

		found.writersRead += (adds > 0) ? 1 : 0;

		// Anything adding to the main list has to make room first. TWO RULES, and each writer follows one (Bishop's ruling, 2026-11-29):
		// - the game's own writers, the way the level's shapes do: ask (mainList->Check), and with no room draw what's waiting (FlushLists);
		// - AvPx's own writers (avpx_data.h: the water, the waterfalls, the rain; their names start "AvPx"): ask, and with no room LEAVE THE
		//   SHAPE OUT for the frame, counted in their log line. They never flush the lists mid-frame. 2026-11-29: the water's mid-frame flush drew the level's walls before the shadow and lamp pass (Derelict: 300 early flushes per
		//   300 frames, then 0; the owner: "We seem to have broken all lights and shadows")
		if (firstMainAdd != std::string::npos)
		{
			found.mainWritersRead++;
			size_t const check = body.find("mainList->Check(");
			bool const avpx = function.name.compare(0, 4, "AvPx") == 0;

			if (avpx)
			{
				found.avpxWritersRead++;

				if (check == std::string::npos || check > firstMainAdd)
				{
					found.mainWithoutRoom.push_back(function.name);
				}

				if (body.find("FlushLists()") != std::string::npos)
				{
					found.avpxFlushing.push_back(function.name);
				}
			}
			else
			{
				size_t const flush = (check == std::string::npos) ? std::string::npos : body.find("FlushLists()", check);

				if (check == std::string::npos || check > firstMainAdd || flush == std::string::npos || flush > firstMainAdd)
				{
					found.mainWithoutRoom.push_back(function.name);
				}
			}
		}

		// No corner can be written until a list has said yes
		for (size_t s = 0; s < sizeof(stores) / sizeof(stores[0]); s++)
		{
			size_t const write = body.find(stores[s]);

			if (write != std::string::npos && (firstAdd == std::string::npos || write < firstAdd))
			{
				found.writesBeforeAsking.push_back(function.name);
			}
		}

		// The screen writers ask for 4 corners, and that's what they have to write. A loop that goes round twice for two parts is checked below.
		bool const twoParts = CountOf(body, "orthoList->AddItem(") == 2;

		if (twoParts && (body.find("orthoList->Check(8, 12)") == std::string::npos || body.find("orthoList->Check(8, 12)") > firstAdd))
		{
			found.twoPartsUnchecked.push_back(function.name);
		}

		if (!twoParts && CountOf(body, "orthoList->AddItem(4,") + CountOf(body, "coronaList->AddItem(4,") == 1)
		{
			// a writer may write its corners in a loop of four, one step each (DrawQuadSharp: "for (int corner = 0; corner < 4; corner++)" around one orthoVBOffset++): that step is
			// written once and counts four times, so the loop adds three
			int const cornerLoops = CountOf(body, "for (int corner = 0; corner < 4; corner++)");
			int const corners = CountOf(body, "orthoVBOffset++") + 3 * cornerLoops + 4 * CountOf(body, "orthoVBOffset += 4");

			if (corners != 4)
			{
				found.wrongCornerCount.push_back(function.name);
			}
		}

		// Everything has to go through the one place that checks a frame is open, apart from the end of a frame, which checks for itself
		if (body.find("UnlockExecuteBufferAndPrepareForUse()") != std::string::npos && function.name != "FlushLists" && function.name != "ThisFramesRenderingHasFinished")
		{
			found.flushOutsideTheHelper.push_back(function.name);
		}

		if (function.name == "UnlockExecuteBufferAndPrepareForUse")
		{
			size_t const sort1 = body.find("particleList->Sort()");
			size_t const sort2 = body.find("decalList->Sort()");
			size_t const particles = body.find("DrawParticles()");
			size_t const coronas = body.find("DrawCoronas()");
			size_t const close = body.find("->Unlock()");

			found.writesBeforeClosing = sort1 != std::string::npos && sort1 < sort2 && sort2 < particles && particles < coronas && coronas < close && close != std::string::npos;
		}

		if (function.name == "ExecuteBuffer")
		{
			found.executeWrites = body.find("DrawParticles()") != std::string::npos || body.find("DrawCoronas()") != std::string::npos || body.find("->Sort()") != std::string::npos;
		}

		if (function.name == "FlushLists")
		{
			size_t const guard = body.find("if (!frameIsOpen)");
			found.flushChecksTheFrame = guard != std::string::npos && guard < body.find("UnlockExecuteBufferAndPrepareForUse()");
		}

		if (function.name == "ThisFramesRenderingHasFinished")
		{
			size_t const guard = body.find("if (!frameIsOpen)");
			found.frameEndChecksTheFrame = guard != std::string::npos && guard < body.find("UnlockExecuteBufferAndPrepareForUse()");
			found.frameEndAlwaysFinishes = body.find("LightBlockDeallocation()") != std::string::npos && body.find("return") == std::string::npos;
			found.frameEndForgetsCasters = guard != std::string::npos && body.find("ToyForgetCasters();", guard) < body.find("frameIsOpen = false");
			found.frameEndEmptiesTheLists = guard != std::string::npos
				&& guard < body.find("particleList->Reset();") && guard < body.find("mainList->Reset();") && guard < body.find("orthoList->Reset();")
				&& guard < body.find("coronaList->Reset();") && body.find("coronaList->Reset();") != std::string::npos
				&& guard < body.find("decalList->Reset();") && guard < body.find("weaponList->Reset();")
				&& body.find("weaponList->Reset();") != std::string::npos && body.find("decalList->Reset();") != std::string::npos
				&& body.find("orthoList->Reset();") != std::string::npos && body.find("mainList->Reset();") != std::string::npos && body.find("particleList->Reset();") != std::string::npos;
		}

		if (function.name == "ThisFramesRenderingHasBegun")
		{
			size_t const begin = body.find("R_BeginScene()");
			size_t const remember = body.find("frameIsOpen = true");
			size_t const open = body.find("LockExecuteBuffer()");
			found.frameStartRemembers = begin != std::string::npos && begin < remember && remember != std::string::npos && remember < open && open != std::string::npos;
		}
	}

	// AN AvPx FUNCTION THAT HANDS A SHAPE TO ONE OF THE GAME'S OWN MAIN LIST WRITERS (AvPxRain_Draw gives its drops to D3D_DrawParticle_Rain,
	// which flushes the lists when they're full) keeps AvPx's rule only by asking first: each such call needs a mainList->Check( before it in
	// the same function, so the game's writer never finds the list full and flushes for it (Drake's review of 9106ca0a; Bishop, 2026-11-29:
	// "A rule the test doesn't hold isn't a rule"). The game's own main list writers are those not named "AvPx" that add to the main list.
	std::vector<std::string> stockMainWriters;

	for (SourceFunction const &function : functions)
	{
		if (function.name.compare(0, 4, "AvPx") != 0 && function.body.find("mainList->AddItem(") != std::string::npos)
		{
			stockMainWriters.push_back(function.name);
		}
	}

	for (SourceFunction const &function : functions)
	{
		if (function.name.compare(0, 4, "AvPx") != 0)
		{
			continue;
		}

		for (std::string const &writer : stockMainWriters)
		{
			std::string const call = writer + "(";

			for (std::string::size_type at = function.body.find(call); at != std::string::npos; at = function.body.find(call, at + call.size()))
			{
				found.avpxCallsRead++;

				// the last Check before this call, so each call's own is held, not only the function's first (Drake's NIT on cf0a084a)
				size_t const asked = at == 0 ? std::string::npos : function.body.rfind("mainList->Check(", at - 1);

				if (asked == std::string::npos)
				{
					found.avpxCallsUnasked.push_back(function.name);
				}
			}
		}
	}

	// AN AvPx MAIN LIST CHECK LEAVES THE REST OF THE FRAME ITS ROOM (Drake's Q1 on fd324c69; the Colony storm, 2026-11-30: AvPx's rain filled the
	// list to its last corner and the game's own writers after it, the see-through polygons and the weapon, flushed early 6 times in 300 frames).
	// Each mainList->Check( in a function named "AvPx" asks for its own corners plus keep (AvPxMainList_RoomToLeave), on the same line
	for (SourceFunction const &function : functions)
	{
		if (function.name.compare(0, 4, "AvPx") != 0)
		{
			continue;
		}

		std::string const ask = "mainList->Check(";

		for (std::string::size_type at = function.body.find(ask); at != std::string::npos; at = function.body.find(ask, at + ask.size()))
		{
			std::string::size_type const lineEnd = function.body.find('\n', at);
			std::string const asked = function.body.substr(at, lineEnd == std::string::npos ? std::string::npos : lineEnd - at);

			found.avpxChecksRead++;

			if (asked.find("keep") == std::string::npos)
			{
				found.avpxLeavesNoRoom.push_back(function.name);
			}
		}
	}

	// AvPx's RAIN IS ON THE CARD (the owner, 2026-11-30: "I want it absolute-space"): AvPxRain_Draw only marks the raining modules on screen, whose
	// drops are drawn from the rain's own buffer; it never writes the main list, nor hands a drop to the game's own rain writer, which would
	for (SourceFunction const &function : functions)
	{
		if (function.name != "AvPxRain_Draw")
		{
			continue;
		}

		found.avpxRainRead++;

		if (function.body.find("mainList->") != std::string::npos || function.body.find("D3D_DrawParticle_Rain(") != std::string::npos)
		{
			found.avpxRainInMainList.push_back(function.name);
		}
	}

	// AvPx's WATERFALLS ARE ON THE CARD (the owner, 2026-12-01: alpha.0 waits until "the waterfall is fixed and drawn on the GPU"): its sheets are drawn
	// from one grid on the card by its own shader, as the water's tiles are, so no function of the waterfall's ("AvPxFall_...") writes the main list,
	// or hands a shape to one of the game's own main list writers. Its spray drops are particles, never the main list's. (Added 2026-12-01 by
	// Melanikus (Dietrich): at be0ea2c1 AvPxFall_DrawSheet wrote each sheet into the main list with a fan's index count, (corners - 2) x 3, so a
	// cols x rows sheet drew (cols - 1) x (rows - 1) fewer triangles than its squares have: the owner's three pictures.)
	for (SourceFunction const &function : functions)
	{
		if (function.name.compare(0, 9, "AvPxFall_") != 0)
		{
			continue;
		}

		found.avpxFallRead++;
		bool handsOver = false;

		for (std::string const &writer : stockMainWriters)
		{
			handsOver = handsOver || function.body.find(writer + "(") != std::string::npos;
		}

		if (function.body.find("mainList->") != std::string::npos || handsOver)
		{
			found.avpxFallInMainList.push_back(function.name);
		}
	}

	// EACH FRAME'S SHEET MARKS ARE TAKEN BEFORE ANYTHING CAN RETURN (Frost's NIT 2 on Vasquez's 789f932c, 2026-12-01): AvPxFall_DrawOnCard draws the
	// sheets AvPxFall_Draw marked this frame and clears the marks, so that a frame that marks none (a menu's or a film's, which run no HUD pass; the level
	// editor's with its water hidden) draws none. At d2765dbb it cleared them only on its way out after drawing, so a frame it returned from early (no
	// device, no waterfall shader, a card that wouldn't make the grid) left them, and the next frame that marked none drew them. So the marks are
	// cleared before its first return
	for (SourceFunction const &function : functions)
	{
		if (function.name != "AvPxFall_DrawOnCard")
		{
			continue;
		}

		found.avpxFallCardRead++;
		std::string::size_type const cleared = function.body.find("fallOnScreen[f] = false");
		std::string::size_type const firstReturn = FirstWordAt(function.body, "return");

		if (cleared == std::string::npos || (firstReturn != std::string::npos && firstReturn < cleared))
		{
			found.avpxFallMarksKept.push_back(function.name);
		}
	}

	return found;
}

static std::string Names(std::vector<std::string> const &names)
{
	std::string all;

	for (size_t i = 0; i < names.size(); i++)
	{
		all += (i ? ", " : "") + names[i];
	}

	return all;
}

// The level editor's line polygons (RenderListLinesNow, R_SetEditorDrawPolylines): an item drawn as lines never joins its filled neighbour, though both use the same
// states, or one of them would be drawn the other's way. (Added 2026-11-18 by Melanikus (Frost) for the AvP port.)
static void CheckLinesStayApart()
{
	TestList t("lines", 10, 100, 100, sizeof(ORTHOVERTEX));
	bool const wasWire = CurrentRenderStates.WireFrameModeIsOn != 0;

	t.Open();
	RenderListLinesNow = true;
	bool const lineAdded = WriteShape(t, 4, 1);
	RenderListLinesNow = false;
	bool const filledAdded = WriteShape(t, 4, 1);
	bool const secondFilled = WriteShape(t, 4, 1);
	t.Close();

	// the card already draws lines, so neither way changes its fill (this test has no card)
	CurrentRenderStates.WireFrameModeIsOn = 1;
	drawn.clear();
	t.list.Draw();
	CurrentRenderStates.WireFrameModeIsOn = wasWire ? 1 : 0;

	Check(lineAdded && filledAdded && secondFilled && drawn.size() == 2, "a line polygon and two filled ones with the same states are two items, not one (" +
		std::to_string(drawn.size()) + " drawn)");
}

static void CheckTheRealWriters()
{
	printf("Reading the real writers in d3d_render.cpp:\n");

	std::string const source = ReadSourceFile("avpx/renderer/shared/d3d_render.cpp");
	Check(source.size() > 100000, "the source file was found and read");

	SourceFindings const found = ReadTheWriters(source);

	Check(found.balanced, "its braces add up, so the functions were read as they are");
	Check(found.writersRead >= 25, "it read " + std::to_string(found.writersRead) + " functions that write shapes");
	Check(found.mainWritersRead >= 6, "of which " + std::to_string(found.mainWritersRead) + " write to the main or weapon list");
	Check(found.addItemNotFollowed.empty(), "every AddItem is asked as a question, and a no leaves at once: " + Names(found.addItemNotFollowed));
	Check(found.wrongWayOut.empty(), "a corona skips to the next one, and every other writer returns: " + Names(found.wrongWayOut));
	Check(found.mainWithoutRoom.empty(), "every main list writer makes room first, rain included: " + Names(found.mainWithoutRoom));
	Check(found.avpxWritersRead == 0, "of those, none is AvPx's own: its water, rain and waterfalls are all drawn on the card (the owner, 2026-12-01), so " +
	      std::to_string(found.avpxWritersRead) + " should be 0. AvPx's rule for one that does is still read, on a made-up writer below");
	Check(found.avpxFlushing.empty(), "and AvPx's own never flush the lists mid-frame: they ask, and leave a shape out (2026-11-29): " + Names(found.avpxFlushing));
	Check(found.avpxCallsUnasked.empty(), "any shape AvPx's own hand to the game's main list writers (" + std::to_string(found.avpxCallsRead)
	      + " now) is asked room for first, so the game's writer never flushes for them: " + Names(found.avpxCallsUnasked));
	Check(found.avpxChecksRead == 0, "and none of AvPx's own asks the main list for room: " + std::to_string(found.avpxChecksRead) + " time(s), which should be 0");
	Check(found.avpxRainRead == 1 && found.avpxRainInMainList.empty(), "AvPx's rain is on the card (2026-11-30): AvPxRain_Draw never writes the main list nor hands"
	      " a drop to the game's rain writer: " + Names(found.avpxRainInMainList));
	Check(found.avpxFallRead >= 2 && found.avpxFallInMainList.empty(), "AvPx's waterfalls are on the card (the owner, 2026-12-01): " + std::to_string(found.avpxFallRead) +
	      " of the waterfall's functions read, and none writes the main list nor hands a shape to the game's main list writers: " + Names(found.avpxFallInMainList));
	Check(found.avpxLeavesNoRoom.empty(), "and each asks for the rest of the frame's room too (keep), so the game's writers after them never find the list full: "
	      + Names(found.avpxLeavesNoRoom));
	Check(found.avpxFallCardRead == 1 && found.avpxFallMarksKept.empty(), "the waterfalls' card draw (AvPxFall_DrawOnCard, " + std::to_string(found.avpxFallCardRead) +
	      " read) clears the frame's sheet marks before it can return, so a frame it draws nothing in leaves none for a frame that marks none: " + Names(found.avpxFallMarksKept));
	Check(found.writesBeforeAsking.empty(), "no corner is written before a list has said yes: " + Names(found.writesBeforeAsking));
	Check(found.wrongCornerCount.empty(), "each screen writer writes the 4 corners it asked for: " + Names(found.wrongCornerCount));
	Check(found.twoPartsUnchecked.empty(), "an overlay in two parts asks for room for both first: " + Names(found.twoPartsUnchecked));
	Check(found.flushOutsideTheHelper.empty(), "nothing flushes the lists except through the one place that checks the frame is open: " + Names(found.flushOutsideTheHelper));
	Check(found.writesBeforeClosing, "particles and coronas are written before their buffers close, after the two sorts, in that order");
	Check(!found.executeWrites, "and not afterwards");
	Check(found.flushChecksTheFrame, "a flush checks the frame is open");
	Check(found.frameEndChecksTheFrame, "the end of a frame checks it too");
	Check(found.frameEndAlwaysFinishes, "and a frame that couldn't be drawn still gets to the end of that function, where the lights that are due to go are let go of");
	Check(found.frameEndForgetsCasters, "and it forgets what it collected for shadows, because the shadow pass, which would have, didn't run");
	Check(found.frameEndEmptiesTheLists, "and every list is emptied, because commands still go on them with nothing to draw them");
	Check(found.frameStartRemembers, "and the start of a frame only says it's open if it did start");

	// That these checks can catch anything has to be shown as well. Each of these breaks one writer in a copy of the file.
	struct Broken
	{
		char const *what;
		char const *from;
		char const *to;
		std::vector<std::string> SourceFindings::*list;
		char const *function;
	};

	Broken const broken[] =
	{
		{ "an answer that's looked at and ignored", "if (!decalList->AddItem(RenderPolygon.NumberOfVertices, textureID, decalDescPtr->TranslucencyType, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {\n\t\treturn;\n\t}", "if (!decalList->AddItem(RenderPolygon.NumberOfVertices, textureID, decalDescPtr->TranslucencyType, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {\n\t}", &SourceFindings::addItemNotFollowed, "D3D_Decal_Output" },
		{ "an answer that's thrown away with a cast", "if (!decalList->AddItem(RenderPolygon.NumberOfVertices, textureID, decalDescPtr->TranslucencyType, FILTERING_BILINEAR_ON, TEXTURE_CLAMP)) {\n\t\treturn;\n\t}", "(void)decalList->AddItem(RenderPolygon.NumberOfVertices, textureID, decalDescPtr->TranslucencyType, FILTERING_BILINEAR_ON, TEXTURE_CLAMP);", &SourceFindings::addItemNotFollowed, "D3D_Decal_Output" },
		{ "a writer that writes one corner too many", "if (!orthoList->AddItem(4, NO_TEXTURE, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {\n\t\treturn;\n\t}", "if (!orthoList->AddItem(4, NO_TEXTURE, TRANSLUCENCY_GLOWING, FILTERING_BILINEAR_ON, TEXTURE_WRAP)) {\n\t\treturn;\n\t}\n\torthoVBOffset++;", &SourceFindings::wrongCornerCount, "DrawFadeQuad" },
		{ "a writer whose loop of four writes each corner twice", "orthoVertex[orthoVBOffset].v = vs[corner];\n\t\torthoVBOffset++;", "orthoVertex[orthoVBOffset].v = vs[corner];\n\t\torthoVBOffset++;\n\t\torthoVBOffset++;", &SourceFindings::wrongCornerCount, "DrawQuadSharp" },
		{ "a writer that writes before it asks", "\tif (!particleList->AddItem(4,", "\tparticleVertex[pVb].x = 0.0f;\n\tif (!particleList->AddItem(4,", &SourceFindings::writesBeforeAsking, "D3D_Particle_Output" },
		{ "a corona that returns", "continue; // no room for this one", "return; // no room for this one", &SourceFindings::wrongWayOut, "DrawCoronas" },
		{ "an AvPx writer that flushes the lists when they're full", "\tif (!mainList->Check(sheetCorners + keep, (uint32_t)(squares * 6) + 3 * keep))\n\t{\n\t\treturn;\n\t}", "\tif (!mainList->Check(sheetCorners + keep, (uint32_t)(squares * 6) + 3 * keep))\n\t{\n\t\tFlushLists();\n\t}", &SourceFindings::avpxFlushing, "AvPxMadeUp_Sheet" },
		{ "an AvPx writer that doesn't ask first", "\tif (!mainList->Check(sheetCorners + keep, (uint32_t)(squares * 6) + 3 * keep))\n\t{\n\t\treturn;\n\t}", "", &SourceFindings::mainWithoutRoom, "AvPxMadeUp_Sheet" },
		{ "AvPx's rain handing its drops to the game's rain writer again", "\t\t\tm.drawn += rain.drops;", "\t\t\tm.drawn += rain.drops;\n\t\t\tD3D_DrawParticle_Rain(0, 0);",
		  &SourceFindings::avpxRainInMainList, "AvPxRain_Draw" },
		{ "an AvPx writer that leaves the rest of the frame no room", "if (!mainList->Check(sheetCorners + keep, (uint32_t)(squares * 6) + 3 * keep))",
		  "if (!mainList->Check(sheetCorners, (uint32_t)(squares * 6)))", &SourceFindings::avpxLeavesNoRoom, "AvPxMadeUp_Sheet" },
		{ "a waterfall's function writing the main list again", "static void AvPxMadeUp_Sheet(", "static void AvPxFall_MadeUpSheet(", &SourceFindings::avpxFallInMainList,
		  "AvPxFall_MadeUpSheet" },
		{ "the waterfalls' card draw that keeps the frame's marks when it returns early", "\t\tfallOnScreen[f] = false;\n", "", &SourceFindings::avpxFallMarksKept,
		  "AvPxFall_DrawOnCard" },
		{ "rain that doesn't make room", "if (!mainList->Check(3)) {\n\t\t\tFlushLists();\n\t\t}", "", &SourceFindings::mainWithoutRoom, "D3D_DrawParticle_Rain" },
		{ "a flush by hand", "\t\tif (!mainList->Check(3)) {\n\t\t\tFlushLists();\n\t\t}", "\t\tif (!mainList->Check(3)) {\n\t\t\tUnlockExecuteBufferAndPrepareForUse();\n\t\t\tExecuteBuffer();\n\t\t\tLockExecuteBuffer();\n\t\t}", &SourceFindings::flushOutsideTheHelper, "D3D_DrawParticle_Rain" },
		{ "an overlay that doesn't check for both parts", "// alien overlay\n\tint theta[2];\n\tint colour = 0xffffffff;\n\n\t// It's two rectangles that only look right together, so if both won't fit, neither is drawn\n\tif (!orthoList->Check(8, 12))", "// alien overlay\n\tint theta[2];\n\tint colour = 0xffffffff;\n\n\tif (false)", &SourceFindings::twoPartsUnchecked, "D3D_ScreenInversionOverlay" },
	};

	std::string plain = source;

	for (std::string::size_type at = plain.find("\r\n"); at != std::string::npos; at = plain.find("\r\n", at))
	{
		plain.erase(at, 1);
	}

	// A MADE-UP AvPx MAIN LIST WRITER, written the way AvPx's rule asks (Dietrich, 2026-12-01): none of AvPx's own writes the main list now (its water,
	// rain and waterfalls are on the card), so the rule's own copies break this one instead, added at the end of the real file. On its own it is read
	// as AvPx's own, asks once with keep, and is named in no list
	plain += "\nstatic void AvPxMadeUp_Sheet(int squares, uint32_t sheetCorners, texID_t picture)\n{\n\tuint32_t const keep = AvPxMainList_RoomToLeave();\n\n"
		"\tif (!mainList->Check(sheetCorners + keep, (uint32_t)(squares * 6) + 3 * keep))\n\t{\n\t\treturn;\n\t}\n\n"
		"\tif (!mainList->AddItem(sheetCorners, picture, TRANSLUCENCY_NORMAL))\n\t{\n\t\treturn;\n\t}\n\n"
		"\tfor (uint32_t corner = 0; corner < sheetCorners; corner++)\n\t{\n\t\tmainVertex[vb].x = 0.0f;\n\t\tvb++;\n\t}\n}\n";

	{
		SourceFindings const withIt = ReadTheWriters(plain);
		bool named = false;

		for (std::vector<std::string> SourceFindings::*list : { &SourceFindings::addItemNotFollowed, &SourceFindings::wrongWayOut, &SourceFindings::mainWithoutRoom,
			&SourceFindings::avpxFlushing, &SourceFindings::avpxCallsUnasked, &SourceFindings::avpxLeavesNoRoom, &SourceFindings::avpxRainInMainList,
			&SourceFindings::avpxFallInMainList, &SourceFindings::avpxFallMarksKept, &SourceFindings::writesBeforeAsking, &SourceFindings::wrongCornerCount, &SourceFindings::flushOutsideTheHelper,
			&SourceFindings::twoPartsUnchecked })
		{
			for (std::string const &name : withIt.*list)
			{
				named = named || name == "AvPxMadeUp_Sheet";
			}
		}

		Check(withIt.avpxWritersRead == found.avpxWritersRead + 1 && withIt.avpxChecksRead == found.avpxChecksRead + 1 && !named,
			"a made-up AvPx writer that asks with keep and leaves a shape out is read as AvPx's own, and named in no list (the copies below break it)");
	}

	for (size_t b = 0; b < sizeof(broken) / sizeof(broken[0]); b++)
	{
		std::string copy = plain;
		std::string::size_type const at = copy.find(broken[b].from);
		Check(at != std::string::npos, std::string("the copy for \"") + broken[b].what + "\" could be made");

		if (at != std::string::npos)
		{
			copy.replace(at, strlen(broken[b].from), broken[b].to);
			SourceFindings const caught = ReadTheWriters(copy);
			bool named = false;

			for (size_t n = 0; n < (caught.*broken[b].list).size(); n++)
			{
				named = named || (caught.*broken[b].list)[n] == broken[b].function;
			}

			Check(named, std::string("and ") + broken[b].what + " is caught, in " + broken[b].function);
		}
	}

	{
		// Writing particles and coronas after the buffers have closed, which is how it used to be
		std::string copy = plain;
		std::string::size_type const unlock = copy.find("static bool UnlockExecuteBufferAndPrepareForUse()");
		std::string::size_type const particles = (unlock == std::string::npos) ? unlock : copy.find("DrawParticles();", unlock);
		std::string::size_type const coronas = (particles == std::string::npos) ? particles : copy.find("DrawCoronas();", particles);
		bool made = coronas != std::string::npos;

		if (made)
		{
			copy.erase(coronas, strlen("DrawCoronas();"));
			copy.erase(particles, strlen("DrawParticles();"));
			std::string::size_type const execute = copy.find("static bool ExecuteBuffer()\n{");
			made = execute != std::string::npos;

			if (made)
			{
				copy.insert(execute + strlen("static bool ExecuteBuffer()\n{"), "\n\tDrawParticles();\n\tDrawCoronas();\n");
			}
		}

		SourceFindings const caught = ReadTheWriters(copy);
		Check(made && !caught.writesBeforeClosing && caught.executeWrites, "and writing particles and coronas after the buffers close is caught");
	}

	// The compiler has to be asked to refuse a thrown away answer, and the list has to ask for that
	std::string const header = JustTheCode(ReadSourceFile("avpx/renderer/shared/RenderList.h"));
	Check(header.find("[[nodiscard]] bool AddItem") != std::string::npos, "the list says its answer can't be thrown away");
	std::string const project = ReadSourceFile("projects/windows/AvP.vcxproj");
	Check(CountOf(project, "/we4834") >= 2, "and both of the game's builds treat throwing it away as an error");

	// The wait for a lost graphics card can't be run here, because it needs a graphics card, so it's read.
	std::string const device = JustTheCode(ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp"));
	bool deviceBalanced = false;
	std::vector<SourceFunction> const deviceFunctions = SplitIntoFunctions(device, &deviceBalanced);
	std::string beginScene;

	for (size_t f = 0; f < deviceFunctions.size(); f++)
	{
		beginScene = (deviceFunctions[f].name == "R_BeginScene") ? deviceFunctions[f].body : beginScene;
	}

	size_t const wait = beginScene.find("while (1)");
	size_t const askAgain = (wait == std::string::npos) ? wait : beginScene.find("TestCooperativeLevel()", wait);
	size_t const makeAgain = beginScene.find("if (!d3d.mainVB)");

	Check(deviceBalanced && wait != std::string::npos, "the wait for a lost graphics card was found");
	Check(askAgain != std::string::npos, "it asks the card again each time round, so it can't wait on an old answer forever");
	Check(wait != std::string::npos && beginScene.find("if (!bRunning)", wait) != std::string::npos, "and it ends if the player closes the game");
	Check(makeAgain != std::string::npos && makeAgain > wait && beginScene.find("BeginScene()", makeAgain) != std::string::npos, "and what it let go of is made again before a frame can start");
	Check(CountOf(beginScene, "CreateVolatileResources()") == 1, "in one place, whichever way the wait ended");

	// The wait goes round twenty times a second, so anything it says has to be said once. Saying something and then leaving the wait is fine too.
	size_t const waitEnd = (wait == std::string::npos) ? wait : beginScene.find("Sleep(50)", wait);
	bool saysEachThingOnce = waitEnd != std::string::npos;
	int thingsSaid = 0;
	char const *const ways[] = { "LogDebugString(", "Con_PrintError(" };

	for (size_t w = 0; saysEachThingOnce && w < sizeof(ways) / sizeof(ways[0]); w++)
	{
		for (size_t at = beginScene.find(ways[w], wait); at != std::string::npos && at < waitEnd; at = beginScene.find(ways[w], at + 1))
		{
			thingsSaid++;

			size_t const lineEnd = beginScene.find(';', at);
			size_t const after = beginScene.find_first_not_of(" \t\r\n", lineEnd + 1);
			bool const leavesStraightAfter = after != std::string::npos && beginScene.compare(after, 6, "break;") == 0;

			// Otherwise it has to be inside "if (!said...)", with nothing closing that between the two, and it has to note that it's been said
			size_t const guard = beginScene.rfind("if (!said", at);
			size_t const blockEnd = beginScene.find('}', at);
			bool const insideGuard = guard != std::string::npos && guard > wait && beginScene.find('}', guard) == blockEnd;
			bool const notesIt = blockEnd != std::string::npos && beginScene.substr(at, blockEnd - at).find("= true") != std::string::npos;

			if (!leavesStraightAfter && !(insideGuard && notesIt))
			{
				saysEachThingOnce = false;
			}
		}
	}

	Check(saysEachThingOnce && thingsSaid >= 4, "and everything it says, it says once, so a long wait doesn't fill the log");

	size_t const clear = beginScene.find("->Clear(");
	size_t const closedAfterClear = (clear == std::string::npos) ? clear : beginScene.find("R_EndScene()", clear);
	size_t const stoppedAfterClear = (clear == std::string::npos) ? clear : beginScene.find("return false", clear);
	Check(closedAfterClear != std::string::npos && stoppedAfterClear != std::string::npos && closedAfterClear < stoppedAfterClear, "and a frame stopped by a failed clear closes the scene it opened, or no frame could ever start again");

	std::string const windows = JustTheCode(ReadSourceFile("avpx/platform/windows/win_func.cpp"));
	// Modified 2026-11-09 by Melanikus for the AvP port: the loop's end also lets a network game go on behind another window, after bRunning
	Check(windows.find("while (!bActive && bRunning") != std::string::npos, "and being closed also ends the wait for the game to become active");

	// Nothing else adds to these lists. kshape.cpp has the only other mention, in code that's switched off.
	std::string const shapes = JustTheCode(ReadSourceFile("avpx/renderer/shared/kshape.cpp"));
	Check(shapes.size() > 100000 && shapes.find("->AddItem(") == std::string::npos, "and the only other file that uses the lists doesn't add shapes to them");
}

// THE SCREEN LIST'S ROOM (Frost 2026-11-18): the level editor draws every letter of its panels as a quad on the screen list, and at 2560 x 1440 they
// filled the 4096 corners the game made it with, so letters and boxes were left out ("Render list orthoList is full"). d3_func.cpp makes it with
// 65536 corners now, the most its 16-bit index numbers can number: read there, then a list of that size filled to the brim.
static void CheckTheScreenListsRoom()
{
	printf("The screen list's room:\n");

	std::string const device = JustTheCode(WithoutReturns(ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp") + ReadSourceFile("avpx/renderer/shared/render_start.cpp") + ReadSourceFile("avpx/renderer/shared/render_start.h")));   // the list sizes and the buffers are made in render_start.h and .cpp, which d3_func.cpp's start calls (2026-12-15)
	Check(device.find("const uint32_t kMaxOrthoVertices = 65536;") != std::string::npos, "d3_func.cpp gives the screen list 65536 corners, the most 16-bit numbers reach");
	Check(device.find("const uint32_t kMaxOrthoIndices  = (kMaxOrthoVertices / 4) * 6;") != std::string::npos, "and the index numbers for that many quads");
	Check(device.find("d3d.orthoVB->Create(kMaxOrthoVertices, sizeof(ORTHOVERTEX), USAGE_DYNAMIC);") != std::string::npos
		&& device.find("d3d.orthoIB->Create(kMaxOrthoIndices, USAGE_DYNAMIC);") != std::string::npos, "and makes the screen list's two buffers with them");
	Check(device.find("d3d.particleVB->Create(kMaxVertices*6, sizeof(PARTICLEVERTEX), USAGE_DYNAMIC);") != std::string::npos,
		"while the particle list keeps its size (the main list's own is CheckTheMainListsRoom's)");

	uint32_t const corners = 65536;
	uint32_t const indexRoom = (corners / 4) * 6;
	TestList t("orthoList", 50, corners, indexRoom, sizeof(ORTHOVERTEX));
	t.Open();

	uint32_t accepted = 0;

	for (uint32_t i = 0; i < corners / 4 + 3; i++)
	{
		accepted += WriteScreenQuad(t, 1) ? 1 : 0;
	}

	uint32_t highest = 0;

	for (uint32_t i = 0; i < t.indexBuffer.GetSize(); i++)
	{
		highest = t.indices[i] > highest ? t.indices[i] : highest;
	}

	Check(accepted == corners / 4, "a list of that size takes 16384 quads, " + std::to_string(accepted));
	Check(t.list.GetLeftOutBecauseFull() == 3, "and refuses the 3 past them as full, " + std::to_string(t.list.GetLeftOutBecauseFull()));
	Check(t.indexBuffer.GetSize() == indexRoom && highest == corners - 1, "its index numbers fill their room and the last corner is number 65535: none wrapped past 16 bits, " + std::to_string(highest));
	Check(t.NothingPastTheEnd(), "and nothing was written past the end of its buffers");
	t.Close();
}

// THE ROOM AvPx's RAIN AND WATERFALLS LEAVE FOR THE WEAPON AND THE HUD (avpx_list_room.h; Frost, 2026-11-30): the allowance learned from each frame,
// at its edges. The Colony storm's marine measured 1,072 corners after the rain and its glass
static void CheckAvPxRoomForTheHud()
{
	using AvPxListRoom::Next;

	printf("The room AvPx leaves for the weapon and the HUD:\n");

	Check(Next(0, false, 0, false) == 2048, "nothing yet: the least, 2048");
	Check(Next(2048, true, 1072, false) == 2048, "the marine's 1,072 measured: a quarter more is 1,340, under the least, so 2048 stays");
	Check(Next(2048, true, 2000, false) == 2500, "2,000 measured: a quarter more, 2,500");
	Check(Next(2500, true, 100, false) == 2500, "a smaller one later: it never shrinks");
	Check(Next(2048, false, 5000, false) == 2048, "a frame it couldn't measure, with no early flush: its number is not used");
	Check(Next(2048, false, 0, true) == 4096 && Next(4096, false, 0, true) == 8192, "an early flush after the rain anyway: doubled, 4096, then 8192");
	Check(Next(8192, false, 0, true) == 8192 && Next(8192, true, 9000, false) == 8192, "and never past 8192, a fifth of the main list's 40,960, by a flush or a measure");
	Check(Next(0xFFFFFFFFu, false, 0, true) == 8192 && Next(2048, true, 0xFFFFFFFFu, false) == 8192, "the largest numbers held at 8192, with no 32-bit sum to wrap");
}

// The longest a size's text in d3_func.cpp may be, in letters: a call's first argument, or a constant's definition ("(kMaxIndices*5) * 3" is 19)
static std::string::size_type const kLongestSize = 200;

// The text of a source file from a place on, at most this many letters, read letter by letter (as TextUpTo, below: no length worked out from places
// found in the file)
static std::string TextFrom(std::string const &source, std::string::size_type from, std::string::size_type most)
{
	std::string text;

	for (std::string::size_type i = from; i < source.size() && text.size() < most; i++)
	{
		text += source[i];
	}

	return text;
}

// The text of d3_func.cpp from a place up to a stop letter, read letter by letter: "" when the stop doesn't come within kLongestSize letters. The
// file's text is read, so no length is worked out from places found in it: the text only grows, one letter at a time, to a fixed most
static std::string TextUpTo(std::string const &device, std::string::size_type from, char stop)
{
	std::string text;

	for (std::string::size_type i = from; i < device.size(); i++)
	{
		if (device[i] == stop)
		{
			return text;
		}

		if (text.size() >= kLongestSize)
		{
			return std::string();
		}

		text += device[i];
	}

	return std::string();
}

// A SIZE AS d3_func.cpp WRITES IT: whole numbers and named constants multiplied, brackets and spaces aside ("kMainListCorners",
// "kMainListCorners * 6", "(kMaxIndices*5) * 3", as it was), each name read from its own "const uint32_t <name> = ...;" line the same way, at most
// three names deep. 0 when it can't be read, or when it passes 2^24 (no list here comes near). The terms are gathered letter by letter, the end
// of the text closing the last one as a "*" would
static uint64_t SizeIn(std::string const &device, std::string const &expression, int depth)
{
	if (depth > 3 || expression.empty())
	{
		return 0;
	}

	uint64_t value = 1;
	std::string term;

	for (std::string::size_type i = 0; i <= expression.size(); i++)
	{
		char const c = i < expression.size() ? expression[i] : '*';

		if (c == '(' || c == ')' || c == ' ' || c == '\t')
		{
			continue;
		}

		if (c != '*')
		{
			term += c;
			continue;
		}

		uint64_t part = 0;

		if (!term.empty() && term.size() <= 9 && term.find_first_not_of("0123456789") == std::string::npos)
		{
			part = strtoull(term.c_str(), 0, 10);
		}
		else if (!term.empty() && term.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") == std::string::npos)
		{
			// "const uint32_t <name>", then any spaces, then "=": the name has to end there ("kMaxIndices  = 9216", lined up with the line above it)
			std::string const head = "const uint32_t " + term;
			std::string::size_type at = device.find(head), equals = std::string::npos;

			while (at != std::string::npos && equals == std::string::npos)
			{
				std::string::size_type const after = device.find_first_not_of(" \t", at + head.size());

				equals = after != std::string::npos && device[after] == '=' ? after : std::string::npos;
				at = equals == std::string::npos ? device.find(head, at + 1) : at;
			}

			part = equals == std::string::npos ? 0 : SizeIn(device, TextUpTo(device, equals + 1, ';'), depth + 1);
		}

		value *= part;

		if (value == 0 || value > (1u << 24))
		{
			return 0;
		}

		term.clear();
	}

	return value;
}

// The first thing a call in d3_func.cpp is given (what's between "<call>(" and the next comma), as a size
static uint64_t FirstArgumentSizeIn(std::string const &device, std::string const &call)
{
	std::string::size_type const at = device.find(call + "(");

	return at == std::string::npos ? 0 : SizeIn(device, TextUpTo(device, at + call.size() + 1, ','), 0);
}

// One of the stock water and molten-metal meshes, as D3D_DrawMoltenMetalMesh_Unclipped writes it: 256 corners, 16 x 16, and the two triangles of
// each of its 15 x 15 squares, 1,350 index numbers in all, which it is added with (kNumMeshIndices)
static bool WriteMesh(TestList &t, texID_t picture)
{
	if (!t.list.AddItem(256, 15 * 15 * 6, picture, TRANSLUCENCY_NORMAL))
	{
		return false;
	}

	t.WriteCorners(256);

	for (uint32_t square = 0; square < 15 * 15; square++)
	{
		uint32_t const corner = (square / 15) * 16 + square % 15;

		t.list.AddTriangle(t.indices, corner, corner + 1, corner + 16, 256);
		t.list.AddTriangle(t.indices, corner + 1, corner + 17, corner + 16, 256);
	}

	return true;
}

// THE MAIN LIST'S ROOM (Frost's finding, 2026-11-30): Colony as a Predator, frames 180-184 of its LargeSpace walk, drew 18,983 corners before its
// glass, 228 of glass, then the Predator's weapon, about 1,680: 20,892 in all, past the 20,480 the main list was made with (kMaxVertices*5). The
// list was drawn early to make room (an early flush), so the walls went out before their lamp pass and their shadows (the 11-29 dark walls).
// d3_func.cpp makes the main list, and the surface normals that go with each of its corners, with kMainListCorners now, 40,960, and its index
// list with kMainListIndices, 6 numbers a corner (Drake's review of 6194efb2: the stock meshes ask 5.3 a corner, so with the old 138,240 a frame of
// them ran out of index numbers at 102 meshes, 26,112 corners). Both read there, and two frames written into a list of the sizes read: the measured
// one, with room left over; and one of nothing but meshes, which now fills every corner before the index numbers run out
static void CheckTheMainListsRoom()
{
	printf("The main list's room:\n");

	std::string const device = JustTheCode(WithoutReturns(ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp") + ReadSourceFile("avpx/renderer/shared/render_start.cpp") + ReadSourceFile("avpx/renderer/shared/render_start.h")));   // the list sizes and the buffers are made in render_start.h and .cpp, which d3_func.cpp's start calls (2026-12-15)
	uint64_t const cornersRead = FirstArgumentSizeIn(device, "d3d.mainVB->Create");
	uint64_t const indicesRead = FirstArgumentSizeIn(device, "d3d.mainIB->Create");
	uint32_t const corners = cornersRead > 0 && cornersRead <= 65536 ? (uint32_t)cornersRead : 1;
	uint32_t const indices = indicesRead > 0 ? (uint32_t)indicesRead : 3;

	Check(device.find("const uint32_t kMainListCorners = 40960;") != std::string::npos, "d3_func.cpp gives the main list 40,960 corners, kMainListCorners");
	Check(device.find("d3d.mainVB->Create(kMainListCorners, sizeof(D3DLVERTEX), USAGE_DYNAMIC);") != std::string::npos
		&& device.find("SurfaceNormals_Create(kMainListCorners);") != std::string::npos, "and makes the main list and its surface normals with it, so the two stay the same size");
	Check(device.find("const uint32_t kMainListIndices = kMainListCorners * 6;") != std::string::npos
		&& device.find("d3d.mainIB->Create(kMainListIndices, USAGE_DYNAMIC);") != std::string::npos, "and its index list with kMainListIndices, 6 numbers for each corner");
	Check(cornersRead == kMainListCorners, "the main list is made with 40,960 corners, " + std::to_string(cornersRead));
	Check(cornersRead <= 65536, "which its 16-bit index numbers can number");
	Check(indicesRead == kMainListIndices, "and its index list with 245,760 numbers, " + std::to_string(indicesRead));

	bool sixAtMost = true;

	for (uint32_t n = 3; n <= 4096; n++)
	{
		sixAtMost = sixAtMost && GetNumIndices(n) <= 6 * n;
	}

	std::string const render = JustTheCode(WithoutReturns(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp")));
	bool const meshCount = render.find("const uint32_t kNumMeshIndices = 15 * 15 * 6;") != std::string::npos
		&& render.find("mainList->AddItem(kNumMeshVerts, kNumMeshIndices, currentWaterTexture, TRANSLUCENCY_NORMAL)") != std::string::npos;

	Check(sixAtMost && meshCount, "6 a corner is the most any shape asks for, 3 to 4,096 corners: the 256-corner mesh is added with its 1,350 (5.3 a corner, kNumMeshIndices), a polygon fewer than 3");

	// The measured frame, in a list of the size read: the level before its glass, 18,983 corners (4,745 four-cornered polygons and a triangle); the
	// glass, 228 (57 four-cornered); the Predator's weapon, 1,681 (419 four-cornered and a five-cornered). Two pictures, turn about, as the level's do
	TestList t("mainList", 400, corners, indices, sizeof(D3DLVERTEX));
	t.Open();

	bool whole = true;

	for (uint32_t i = 0; i < 4745; i++)
	{
		whole = WriteShape(t, 4, 1 + (i & 1)) && whole;
	}

	whole = WriteShape(t, 3, 1) && whole;

	for (uint32_t i = 0; i < 57; i++)
	{
		whole = WriteShape(t, 4, 3) && whole;
	}

	for (uint32_t i = 0; i < 419; i++)
	{
		whole = WriteShape(t, 4, 4) && whole;
	}

	whole = WriteShape(t, 5, 4) && whole;

	Check(whole && t.written == 20892 && t.list.GetLeftOutBecauseFull() == 0, "the measured Colony Predator frame, 20,892 corners, fits whole with no flush, "
		+ std::to_string(t.written) + " written, " + std::to_string(t.list.GetLeftOutBecauseFull()) + " left out as full");
	Check(t.list.Check(corners / 4), "with a quarter of the list (10,240 corners) still free after it");
	Check(t.NothingPastTheEnd(), "and nothing was written past the end of its buffers");
	t.Close();

	// A frame of nothing but the stock meshes (Drake's review): meshes written until the list says no. The corners must be what runs out: 160 meshes,
	// every one of the 40,960 corners, and 216,000 index numbers; the one after them is left out as full
	TestList m("mainList", 400, corners, indices, sizeof(D3DLVERTEX));
	m.Open();

	uint32_t meshes = 0;

	while (meshes < 1000 && WriteMesh(m, 1 + (meshes & 1)))
	{
		meshes++;
	}

	Check(meshes == corners / 256 && m.written == corners, "a frame of nothing but 256-corner meshes fills all the list's corners: " + std::to_string(meshes) + " meshes, "
		+ std::to_string(m.written) + " corners");
	Check(m.indexBuffer.GetSize() == meshes * 1350 && m.indexBuffer.GetSize() <= indices, "with room for all their index numbers, " + std::to_string(m.indexBuffer.GetSize())
		+ " of " + std::to_string(indices));
	Check(m.list.GetLeftOutBecauseFull() == 1, "and only the one after them is left out as full, " + std::to_string(m.list.GetLeftOutBecauseFull()));
	Check(m.NothingPastTheEnd(), "and nothing was written past the end of its buffers");
	m.Close();
}

// DRAWS THE CARD CAN TAKE (Bishop's ruling on 8b647cfc, 2026-11-30): the main list's 245,760 index numbers let one batch of same-picture meshes pass
// 65,535 triangles (150 water meshes in a row: 67,500), more than an old card takes in one draw (its D3DCAPS9 MaxPrimitiveCount). The old 138,240
// numbers held at most 46,080. So RenderList draws a batch in parts of at most the card's count, each a whole number of triangles, as the game's
// other draws do (d3d_render.cpp, static_level_card.cpp). With the card's count set to 65,535: no draw over it, and every triangle drawn once, in order
static void CheckDrawsTheCardTakes()
{
	printf("Draws the card can take:\n");

	uint32_t const before = cardMostTriangles;
	cardMostTriangles = 65535;

	TestList t("mainList", 400, kMainListCorners, kMainListIndices, sizeof(D3DLVERTEX));
	t.Open();

	uint32_t meshes = 0;

	for (uint32_t i = 0; i < 150; i++)
	{
		meshes += WriteMesh(t, 1) ? 1 : 0;
	}

	t.Close();
	drawn.clear();
	t.list.Draw();

	uint32_t triangles = 0, most = 0, next = 0;
	bool inOrder = true, wholeTriangles = true;

	for (size_t i = 0; i < drawn.size(); i++)
	{
		triangles += drawn[i].triangles;
		most = drawn[i].triangles > most ? drawn[i].triangles : most;
		inOrder = inOrder && drawn[i].startIndex == next;
		wholeTriangles = wholeTriangles && drawn[i].startIndex % 3 == 0;
		next = drawn[i].startIndex + drawn[i].triangles * 3;
	}

	Check(meshes == 150 && t.indexBuffer.GetSize() == 150 * 1350, "150 water meshes of one picture in a row, 67,500 triangles in one batch");
	Check(most <= 65535, "no draw is over the card's 65,535 triangles: the largest is " + std::to_string(most));
	Check(drawn.size() == 2, "the batch goes in 2 draws, " + std::to_string(drawn.size()));
	Check(triangles == 67500 && inOrder && wholeTriangles && next == t.indexBuffer.GetSize(),
		"every triangle is drawn once, in order, each draw starting on a whole triangle: " + std::to_string(triangles) + " drawn");
	cardMostTriangles = before;

	// All three of RenderList's batch draws (Draw; DrawOpaqueAgain for the shadow work; DrawSeeThroughAgain for the shoulder lamp's light on the glass; the last two talk to the card
	// themselves, so they aren't run here) go through the one that takes the card's count: the card's draw is called in two places only, that one, and the backwards pass's one
	// triangle at a time
	std::string const list = JustTheCode(WithoutReturns(ReadSourceFile("avpx/renderer/shared/RenderList.cpp")));
	int calls = 0, parts = 0;

	for (std::string::size_type at = list.find("R_DrawIndexedPrimitive("); at != std::string::npos; at = list.find("R_DrawIndexedPrimitive(", at + 1))
	{
		calls++;
	}

	for (std::string::size_type at = list.find("DrawWholeTriangles("); at != std::string::npos; at = list.find("DrawWholeTriangles(", at + 1))
	{
		parts++;
	}

	Check(calls == 2 && list.find("R_DrawIndexedPrimitive(0, 0, (**vb).GetSize(), it->indexStart + triangle * 3, 1);") != std::string::npos,
		"SOURCE: RenderList.cpp calls the card's draw in two places only, DrawWholeTriangles and the backwards pass's single triangles, " + std::to_string(calls));
	Check(parts == 4 && list.find("R_MostTrianglesInOneDraw()") != std::string::npos, "SOURCE: and DrawWholeTriangles, which asks the card's count, draws all three batch draws, "
		+ std::to_string(parts) + " times named");

	// THE CARD'S COUNT IS ASKED AFRESH FOR EACH DEVICE (Drake's NIT on 751c421f, Bishop's ruling): a device is never told apart by its address, which a
	// new one can reuse (a laptop that moves from a big card to a small one would keep the big card's count, and an item over the small one's would go
	// undrawn). d3_func.cpp forgets the count where it makes the device, after its last CreateDevice, and where it releases it, right after the
	// release; and R_MostTrianglesInOneDraw keeps no device of its own to compare with. Each place's text is read letter by letter, a fixed most
	std::string const device = JustTheCode(WithoutReturns(ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp")));
	std::string::size_type const lastMade = device.rfind("CreateDevice(");
	std::string::size_type const released = device.find("SAFE_RELEASE(d3d.lpD3DDevice);");
	std::string::size_type const asking = device.find("uint32_t R_MostTrianglesInOneDraw()");
	std::string const afterMade = lastMade == std::string::npos ? std::string() : TextFrom(device, lastMade, 1200);
	std::string const afterRelease = released == std::string::npos ? std::string() : TextFrom(device, released, 200);
	std::string const askingText = asking == std::string::npos ? std::string() : TextFrom(device, asking, 1200);
	std::string const askingBody = askingText.substr(0, askingText.find("\n}"));   // up to its own closing brace, at the start of a line
	int forgets = 0;

	for (std::string::size_type at = device.find("ForgetMostTrianglesInOneDraw("); at != std::string::npos; at = device.find("ForgetMostTrianglesInOneDraw(", at + 1))
	{
		forgets++;
	}

	Check(afterMade.find("ForgetMostTrianglesInOneDraw();") != std::string::npos, "SOURCE: d3_func.cpp forgets the card's count where it makes the device, after its last CreateDevice");
	Check(afterRelease.find("ForgetMostTrianglesInOneDraw();") != std::string::npos, "SOURCE: and where it releases it, right after SAFE_RELEASE(d3d.lpD3DDevice)");
	Check(forgets == 3, "SOURCE: those two places, and the forgetting itself: ForgetMostTrianglesInOneDraw named 3 times, " + std::to_string(forgets));
	Check(!askingBody.empty() && askingBody.find("IDirect3DDevice9") == std::string::npos && askingBody.find("lpD3DDevice !=") == std::string::npos
		&& askingBody.find("!= d3d.lpD3DDevice") == std::string::npos, "SOURCE: and R_MostTrianglesInOneDraw keeps no device of its own and compares none");
}

// THE LEVEL EDITOR'S KEPT MARKS (editor_kept_marks.h; added 2026-12-06 for the AvP port). Under the editor's lit looks a marked polygon is kept to the end of the
// frame, and its mark drawn there, after the lights and the sun. Its list item is marked kept, so the tint pass of each drawing leaves it out: a kept item must never
// join one that isn't (one mark would be drawn twice, or lost), and only a marked item is ever kept. The keeper cuts a polygon into the same triangles the list does,
// so a polygon drawn again covers the same pixels; joins polygons of one look into one run; and keeps nothing past its room, so a full keeper gives back the old look.
static void CheckTheEditorsKeptMarks()
{
	printf("The level editor's kept marks:\n");

	bool const tintWas = RenderListTintNow;
	uint32_t const colourWas = RenderListTintColour;

	{
		TestList t("kept", 10, 100, 100, sizeof(ORTHOVERTEX));

		t.Open();
		RenderListTintNow = true;
		RenderListTintColour = 0xFF00FF00u;
		RenderListKeepNow = true;
		bool const keptAdded = WriteShape(t, 4, 1);
		RenderListKeepNow = false;
		bool const markedAdded = WriteShape(t, 4, 1);
		bool const secondMarked = WriteShape(t, 4, 1);
		RenderListTintNow = false;
		RenderListKeepNow = true;   // asked for, but the polygon isn't marked: never kept, so it joins the plain one after it
		bool const unmarkedAsked = WriteShape(t, 4, 1);
		RenderListKeepNow = false;
		bool const unmarked = WriteShape(t, 4, 1);
		t.Close();

		drawn.clear();
		t.list.Draw();

		Check(keptAdded && markedAdded && secondMarked && unmarkedAsked && unmarked && drawn.size() == 3,
			"a kept marked polygon, two marked ones that aren't kept and two plain ones, all with the same states, are 3 items: the kept one alone, the two "
			"marked together, the two plain together, as a plain one is never kept (" + std::to_string(drawn.size()) + " drawn)");
	}

	RenderListTintNow = tintWas;
	RenderListTintColour = colourWas;

	// the same triangles as CreateIndices, for every count of corners a polygon can come with here and more
	bool sameTriangles = true;
	uint32_t countsCompared = 0;

	for (uint32_t corners = 3; corners <= 16; corners++)
	{
		TestList t("triangles", 10, 100, 100, sizeof(ORTHOVERTEX));

		t.Open();
		bool const added = WriteShape(t, corners, 1);
		uint32_t const numbers = t.indexBuffer.GetSize();
		t.Close();

		EditorKeptMarks<uint32_t> keeper(1000);
		EditorKeptMarkLook const look = { 1, 0, 0, 0, 0xFF00FF00u };
		bool const kept = keeper.Keep(look, corners, [](uint32_t i) { return i; });   // each corner kept as its own number
		bool same = added && kept && numbers == GetNumIndices(corners) && keeper.Corners().size() == numbers;

		for (uint32_t n = 0; same && n < numbers; n++)
		{
			same = keeper.Corners()[n] == t.indices[n];   // the list's first shape: its index numbers are its corner numbers
		}

		uint32_t three[3];

		same = same && !EditorKeptMarks_Triangle(corners, corners - 2, three);   // and no triangle past the last
		sameTriangles = sameTriangles && same;
		countsCompared++;
	}

	Check(sameTriangles && countsCompared == 14, "a kept polygon of 3 to 16 corners is cut into exactly the triangles the list cuts it into, in the same order");

	// runs: polygons of one look one after another are one run; another look starts another; Forget lets everything go
	{
		EditorKeptMarks<uint32_t> keeper(1000);
		EditorKeptMarkLook const green = { 7, 0, 1, 0, 0xFF00FF00u };
		EditorKeptMarkLook const red = { 7, 0, 1, 0, 0xFFFF0000u };
		auto number = [](uint32_t i) { return i; };
		bool const all = keeper.Keep(green, 4, number) && keeper.Keep(green, 4, number) && keeper.Keep(red, 3, number);
		std::vector<EditorKeptMarkRun> const runs = keeper.Runs();
		bool const twoRuns = runs.size() == 2 && runs[0].look == green && runs[0].first == 0 && runs[0].count == 12 && runs[1].look == red
		                     && runs[1].first == 12 && runs[1].count == 3 && keeper.Corners().size() == 15;

		keeper.Forget();
		Check(all && twoRuns && keeper.Empty() && keeper.Runs().empty(), "two green quads are one run of 12 corners, a red triangle after them a run of 3, and "
			"Forget lets them all go");
	}

	// room: a keeper of 12 corners takes two quads (6 each), then nothing more, and says so; no count of corners wraps its sum round
	{
		EditorKeptMarks<uint32_t> keeper(12);
		EditorKeptMarkLook const look = { 1, 0, 0, 0, 0xFF00FF00u };
		auto number = [](uint32_t i) { return i; };
		bool const twoFit = keeper.Keep(look, 4, number) && keeper.Keep(look, 4, number);
		bool const thirdRefused = !keeper.HasRoomFor(3) && !keeper.Keep(look, 3, number) && keeper.Corners().size() == 12 && keeper.Runs().size() == 1;
		EditorKeptMarks<uint32_t> empty(1000);
		bool const tooFew = !empty.HasRoomFor(0) && !empty.HasRoomFor(2) && !empty.Keep(look, 2, number) && empty.Empty();
		bool const tooMany = !empty.HasRoomFor(1001) && !empty.HasRoomFor(0xFFFFFFFFu) && !empty.HasRoomFor(0x55555557u);

		Check(twoFit && thirdRefused && tooFew && tooMany, "a keeper of 12 corners keeps two quads and refuses a third polygon, keeping nothing of it; fewer than "
			"3 corners is no polygon; a count past the room, or one whose corners times 3 would wrap round, is refused");
	}

	// the tint pass of each drawing (DrawOpaqueAgain with onlyTinted, which talks to the card itself, so it isn't run here) leaves a kept item out
	std::string const list = JustTheCode(WithoutReturns(ReadSourceFile("avpx/renderer/shared/RenderList.cpp")));

	Check(list.find("bool const wrongKind = onlyTinted ? (!it->tinted || it->kept) :") != std::string::npos,
		"SOURCE: RenderList.cpp's tint pass leaves out an item that isn't marked, and one that is kept");
}

int main()
{
	CheckAvPxRoomForTheHud();
	CheckTheMainListsRoom();
	CheckDrawsTheCardTakes();
	CheckTheCountsAgree();
	CheckTheTriangles();
	CheckMissingBuffers();
	CheckSizesPastTheRoom();
	CheckRoomForTwoParts();
	CheckTrianglesCantRunOver();
	CheckFillingEveryList();
	CheckIndexRoomCounts();
	CheckMixedShapes();
	CheckHugeCounts();
	CheckClosedLists();
	CheckTheNextFrame();
	CheckCommands();
	CheckGlassWithoutDepth();
	CheckWhatGetsDrawn();
	CheckSheetsDrawWhole();
	CheckSharedBuffers();
	CheckRain();
	CheckTheLog();
	CheckNewBuffersStartEmpty();
	CheckTheRealWriters();
	CheckLinesStayApart();
	CheckTheScreenListsRoom();
	CheckTheEditorsKeptMarks();

	if (checksFailed)
	{
		printf("%d checks FAILED\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
