// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// RenderList.h: a list of what one frame draws: the polygons of one kind of thing (the level, the particles, the weapon, the decals, the screen's flat pictures).
//
// WHAT IT IS FOR. The game finds what to draw one polygon at a time, in any order. A list takes each polygon's corners into a vertex buffer and its index numbers into an
// index buffer, and keeps one RenderItem for each run of polygons that share a picture, a way of mixing, a filtering and an edge rule. Sorted on that key, the items
// are drawn with as few changes of the card's settings as can be.
// WITHOUT IT the game would set the card up again for every polygon, and nothing would stop a shape being written past the end of a buffer: a list takes a shape
// only while both buffers are open and have room for all of it.
// READ FIRST: RenderItem (the sort key), then AddItem, Sort and Draw in RenderList.cpp.
// WHERE A VALUE FROM OUTSIDE ENTERS: a shape's corner and index counts come from the level's own files; each is checked against the room left (Check) before a shape is taken.
//
// Modified 2026-11-04 for the AvP port:
//   AddItem now says no when the list's buffers are full or closed, and the list keeps count of what it left out.
//   Its buffers can be missing without harm
// Modified 2026-11-05 for the AvP port:
//   DrawOpaqueAgain can draw the list backwards, to find where polygons tie in the surface pictures
// Modified 2026-11-17 for the AvP port:
//   an item can be drawn as lines (RenderListLinesNow), for the level editor's polygons whose picture can't be had (R_SetEditorDrawPolylines)

#include <stdint.h>
#include <vector>
#include "renderStates.h"
#include "renderer.h"
#include "VertexBuffer.h"   // (Modified 2026-12-15 for the AvP port: these two came in through d3_func.h before)
#include "IndexBuffer.h"

// The layer the world's polygons are drawn in
const int kLayerWorld = 0;
// The layer the player's weapon is drawn in
const int kLayerWeapon = 1;
// The layer the heads-up display is drawn in
const int kLayerHUD = 2;

// Command: clear the depth buffer
const int kCommandZClear = 0;
// Command: depth writes on
const int kCommandZWriteEnable = 1;
// Command: depth writes off
const int kCommandZWriteDisable = 2;

// Added 2026-11-09 for the AvP port (#177): between these two, see-through polygons (glass, a mirror's dirt) don't write
// depth, as the 1999 game drew them in its stretch of see-through things and particles. Solid polygons there still write depth. Particles
// are drawn after the whole list, so a pane that wrote depth hid every particle behind it. RenderList::Draw carries them out.
const int kCommandSeeThroughWithoutDepth = 3;
// Command: the end of the stretch in which see-through polygons write no depth
const int kCommandSeeThroughWithDepth = 4;

// One run of polygons of a list that share a picture, mixing, filtering and edges: where its corners and index numbers lie in the buffers, and its sort key
struct RenderItem
{
	uint32_t	vertStart;
	uint32_t	vertEnd;

	uint32_t	indexStart;
	uint32_t	indexEnd;
	
	/* 
	 * our various rendering states and properties (texture ID, filtering mode etc) are stored in the
	 * below value and are accessed and set using bit masks.
	 */
	uint32_t sortKey;

	// Whether this item was added while the level editor's selected object was being added (RenderListTintNow below), so the editor can draw
	// the selected object again in green. Always false in the game. Added 2026-11-15 for the AvP port (R-DRAW-CHAIN-1 D5).
	bool tinted;

	// The colour the editor draws that object in (ARGB; 0 when not tinted): the selected objects' green, a module's link colour. Added 2026-11-15 for the AvP port.
	uint32_t tintColour;

	// Drawn as lines whatever the card's fill: a polygon whose picture isn't known, which the level editor draws as inteng does (RenderListLinesNow below). Always false in
	// the game. Added 2026-11-17 for the AvP port.
	bool lines;

	// A marked item whose polygons the level editor's lit looks keep to the end of the frame (RenderListKeepNow below, editor_kept_marks.h): its mark is drawn
	// there, after the lights and the sun, so the tint pass of each drawing leaves it out. Always false in the game. Added 2026-12-06 for the AvP port.
	bool kept;

	// for std::sort - sort on the above sortKey value to allow sorting render states
	bool operator < (const RenderItem& rhs) const {return sortKey < rhs.sortKey;}
};

// True only while AddShape adds the object the level editor has selected (R_SetEditorSelectedBlock): every item added then is tinted.
extern bool RenderListTintNow;
extern uint32_t RenderListTintColour;   // the colour of what is added while RenderListTintNow is true
extern bool RenderListTintLines;        // the editor's tint pass draws lines (in the colour as it is) rather than see-through solids (half see-through)
extern bool RenderListLinesNow;         // true while kshape adds a polygon whose picture isn't known, for the level editor (R_SetEditorDrawPolylines): its items are lines
extern bool RenderListKeepNow;          // true while a marked polygon is added that the level editor's lit looks keep to the end of the frame (d3d_render.cpp)
extern bool EditorDrawPolylines;        // R_SetEditorDrawPolylines: kshape draws such polygons (I_Polyline) at all; the game leaves them out

class RenderBackend;   // what any renderer is asked for (render_seam.h)

// A list of what one frame draws: each polygon's corners go into a vertex buffer and its index numbers into an index buffer, and the polygons that share their states are kept as one item
class RenderList
{
	private:
		std::string listName;

//		size_t		capacity;
		size_t		listIndex;	// used as list size

//		uint32_t	vertexCount;
//		uint32_t	indexCount;

		int layer;

		std::vector<RenderItem> Items;

		bool useIndicesOffset;

		// Writes one triangle's three index numbers after the ones already in the index buffer: a, b and c count back from the corners just added (n of them)
		void AddIndices(uint16_t *indexArray, uint32_t a, uint32_t b, uint32_t c, uint32_t n);

		// associated vertex, index and declaration
		VertexBuffer **vb;
		IndexBuffer  **ib;
		VertexDeclaration **decl;

		// What this list has had to leave out, counted so a log or a test can tell. A busy game should never get here.
		uint32_t leftOutBecauseFull;
		uint32_t leftOutBecauseClosed;

		// How many quarters of its room this list has been seen using, so the log can say so once for each quarter
		uint32_t quartersReported;

		// Makes the list of items bigger, twice its size, when the next one would not fit
		void MakeRoomForOneMoreItem();
		// Writes a line to the log each time the list gets through another quarter of its room
		void ReportHowFullItGot();
		// True when both the vertex and the index buffer are there
		bool BuffersExist() const { return *vb && *ib; }

	public:
		RenderList(const std::string &listName, size_t size, VertexBuffer **vb, IndexBuffer **ib, VertexDeclaration **decl);   // makes an empty list with room for size items, drawing from the buffers and the layout given
		// Lets the list go; it owns nothing the buffers do not
		~RenderList();

		// Empties the list for the next frame: forgets its items and sets both buffers to size 0
		void Reset();
		// Declared and never written: nothing defines it, and the list's size is given when it is made
		void Init(size_t size);
		// Draws the list's solid polygons again, for a pass that adds light to them: the caller has set the shaders and the mixing. The flags choose what is added for the relief pictures, the order and which items.
		void DrawOpaqueAgain(class VertexDeclaration *declaration, bool withRelief = false, bool withHeight = false, bool backwards = false, bool onlyTinted = false, bool onlyTextured = false);

//		size_t GetCapacity() const { return capacity; }
		size_t GetSize()     const { return listIndex; }

		// How many corners the list has written into its vertex buffer so far
		uint32_t GetVertexCount() const { return *vb ? (**vb).GetSize() : 0; }
		// How many index numbers the list has written into its index buffer so far
		uint32_t GetIndexCount()  const { return *ib ? (**ib).GetSize() : 0; }

		// The layer the list adds to now
		int GetCurrentLayer() const { return layer; }
	
		// Adds a command (a clear of the depth, depth writes on or off, the see-through stretch) as an item of the list
		void AddCommand(int commandType);
		// Sets the layer new items are added to
		void SetLayer(int layer);

		// True when the buffers are open and have room for a shape of this many corners
		bool Check(uint32_t numVerts);
		// The same for this many corners and this many index numbers
		bool Check(uint32_t numVerts, uint32_t numIndices);
		// Says once in the log that shapes are being left out because the list is full, and counts them
		void NoteLeftOutBecauseFull();
		// Sorts the items by their sort key, so items with the same states are neighbours
		void Sort();
		// Writes the three index numbers of one triangle
		void AddTriangle(uint16_t *indexArray, uint32_t a, uint32_t b, uint32_t c, uint32_t n);
		// Saves room for one more shape. Returns false, and saves nothing, when there's no room or the list is closed.
		// The caller must then write nothing, which is why the compiler complains about a caller that doesn't look.
		// A polygon of numVerts corners: the list counts its index numbers, (numVerts - 2) x 3 (GetNumIndices), as CreateIndices writes them.
		[[nodiscard]] bool AddItem(uint32_t numVerts, texID_t textureID, enum TRANSLUCENCY_TYPE translucencyMode, enum FILTERING_MODE_ID filteringMode = FILTERING_BILINEAR_ON, enum TEXTURE_ADDRESS_MODE textureAddress = TEXTURE_WRAP);
		// A mesh that writes its own triangles with AddTriangle (the stock water and molten metal meshes): numIndices is how many index numbers it
		// writes, 3 a triangle, and the list draws exactly those. Counted as a polygon's, a mesh lost its last triangles (AvPx's waterfall sheets,
		// 2026-12-01: a 3 x 2 grid drew 10 of its 12)
		[[nodiscard]] bool AddItem(uint32_t numVerts, uint32_t numIndices, texID_t textureID, enum TRANSLUCENCY_TYPE translucencyMode, enum FILTERING_MODE_ID filteringMode = FILTERING_BILINEAR_ON, enum TEXTURE_ADDRESS_MODE textureAddress = TEXTURE_WRAP);
		// Writes the index numbers of a polygon of numVerts corners, as the game cuts a polygon into triangles
		void CreateIndices(uint16_t *indexArray, uint32_t numVerts);
		// Writes the index numbers of a screen-space quad (corners 0 to 3)
		void CreateOrthoIndices(uint16_t *indexArray);
		// Which polygons Draw draws. Solid and see-through are two halves of the same list, drawn at different moments of a frame.
		enum Part { kEverything, kSolid, kSeeThrough };
		// With declarationWithHeights, it's the main draw for Relief map: the corners also get what that declaration brings them, and each polygon's height picture is on stage 2. See
		// DrawSolidsWithHeights in d3d_render.cpp. Without it, this is the game's own draw, unchanged.
		void Draw(Part part = kEverything, class VertexDeclaration *declarationWithHeights = 0);
		// The see-through polygons alone, drawn again with whatever effect, blend and depth writes the caller has set: each with its own picture, its own filtering and its own
		// wrapping, and nothing else of the list's own changes. The shoulder lamp's light on the glass (d3d_render.cpp DrawTheLampOnTheGlass). Added 2026-12-21 for the AvP port.
		void DrawSeeThroughAgain();
		// The same list asked of a renderer through the render seam (render_seam.h, render_seam.cpp), one request at a time, for the game's
		// own drawing. Added 2026-12-03 for the AvP port.
		void DrawThroughSeam(RenderBackend &backend, Part part);
		// DrawOpaqueAgain's forward pass for the game (the surface pictures of per-pixel lighting) asked of a renderer the same way
		void DrawOpaqueAgainThroughSeam(RenderBackend &backend, class VertexDeclaration &declaration, bool withRelief, bool withHeight);
		// The name the list was given
		const std::string &GetName() const { return listName; }

		// How many shapes were left out because the list was full
		uint32_t GetLeftOutBecauseFull()   const { return leftOutBecauseFull; }
		// How many shapes were left out because the buffers were closed
		uint32_t GetLeftOutBecauseClosed() const { return leftOutBecauseClosed; }
		// How many items the list has room for before it grows
		size_t   GetItemRoom()             const { return Items.size(); }

		// test
		void EnableIndicesOffset();
		// Adds nI to the index buffer's size without writing anything; the tests use it to fill a list's index buffer
		void IncrementIndexCount(uint32_t nI);
};
