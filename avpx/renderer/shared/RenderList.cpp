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

// RenderList.cpp: see RenderList.h. A list's work: taking a shape (AddItem, checked against the buffers' room), joining it to the item before it when every state is the
// same, sorting the items on their key (Sort), and drawing them (Draw, DrawOpaqueAgain, DrawSeeThroughAgain). The level editor's switches that change how a list
// draws (R_SetEditorUntextured and the others) are kept here too.
// WITHOUT IT nothing the game adds to a list would reach the card, and a shape too big for a buffer could be written past its end.
// READ FIRST: AddItem, then Draw.
//
// Modified 2026-11-04 for the AvP port:
//   a list no longer takes a shape its buffers have no room for, or a shape while its buffers are closed. It leaves
//   the shape out and says so once in the log. Adding a command can no longer run off the end of the list. The log
//   also says when a list passes each quarter of its room. GetNumIndices moved here from d3d_render.cpp, because
//   this file is the one that writes the index numbers it counts. A shape with any number of corners gets its index
//   numbers, a list's buffers can be missing without harm, and index numbers can't go past the end of their buffer
// Modified 2026-11-05 for the AvP port:
//   DrawOpaqueAgain can draw the list backwards, to find where polygons tie in the surface pictures
// Modified 2026-11-17 for the AvP port:
//   the level editor's No Textures fill (R_SetEditorFillUntextured): while the card draws lines, an untextured solid polygon of the level's list is drawn filled, and in the editor's
//   tint pass a tinted one is filled in its tint times its light; DrawOpaqueAgain can draw only the items with a texture of their own (the fill's plain lines). The game never sets it
//   the level editor's lines for polygons whose picture can't be had (R_SetEditorDrawPolylines, kshape.cpp): an item added while kshape draws one is drawn as lines
// Modified 2026-12-01 for the AvP port:
//   a mesh that writes its own triangles says how many index numbers it writes (AddItem with numIndices), and GetNumIndices counts only a polygon's: its
//   256-corner special case is gone, and a mesh of any other size no longer loses its last triangles
// Modified 2026-12-03 for the AvP port:
//   Draw first asks the render seam (render_seam.h) whether it takes the draw. Without -dev's -rendernew or -rendercompare it never
//   does, and the list is drawn below exactly as before: this route is the reference the seam is compared with. DrawOpaqueAgain asks the
//   same for its forward pass (render_seam.h)
// Modified 2026-12-06 for the AvP port:
//   an item can be kept (RenderListKeepNow): the level editor's lit looks draw its mark at the end of the frame, after the lights and the sun
//   (editor_kept_marks.h), so it never joins an item that isn't kept, and the tint pass of each drawing leaves it out. The game never keeps one
// Modified 2026-12-09 for the AvP port:
//   after the level editor's Untextured, the stage gets back the list's last picture even when that is the white NO_TEXTURE one (a level drawn
//   as lines): it was left with no picture while the record said the white one, and the editor's panels' boxes came out black
// Modified 2026-12-09 for the AvP port:
//   the level editor's plain polygons painted white (R_SetEditorPlainWhite, kshape.cpp), on the screens where inteng paints every level shape white

#include "RenderList.h"
#include "TextureManager.h"
#include "texture_relief.h"
#include "renderer.h"
#include <algorithm>
#include <string>
#include <assert.h>
#include "console.h"
#include <assert.h>
#include "logstring.h"
#include "render_seam.h"
#include "VertexDeclaration.h"

// AvP uses numVerts to represent the actual number of polygon vertices we're passing to the backend.
// we then use the OUTPUT_TRIANGLE function to generate the indices required to represent those
// polygons. This function calculates the number of indices required based on the number of vertices.
// AvP code defined these, so hence the magic numbers.

// The number of index numbers a polygon of numVerts corners takes: two fewer triangles than corners, three numbers each; none for fewer than three corners
uint32_t GetNumIndices(uint32_t numVerts)
{
	// (a mesh that writes its own triangles, with AddTriangle, says how many itself: AddItem with numIndices)

	// anything under three corners is no shape at all
	if (numVerts < 3)
	{
		return 0;
	}

	// a shape with this many corners is cut into two fewer triangles, of three numbers each
	return (numVerts - 2) * 3;
}

// bit getters
#define get_unused(src)			((src & 4278190080) >> 24)
#define get_commandType(src)	((src & 16711680) >> 16)
#define get_sequenceNumber(src)	((src & 65472) >> 6)
#define get_command(src)		((src & 32) >> 5)
#define get_transType1(src)		((src & 24) >> 3)
#define get_layerID(src)		(src & 7)

#define get_texID(src)			((src & 4294443008) >> 19)
#define get_transType(src)		((src & 522240) >> 11)
#define get_filterType(src)		((src & 1792) >> 8)
#define get_texAddressType(src)	((src & 192) >> 6)

// bit setters
#define set_unused(out, in)			out |= (in << 24)
#define set_commandType(out, in)	out |= (in << 16)
#define set_sequenceNumber(out, in)	out |= (in << 6)

#define set_command(out, in)		out |= (in << 5)
#define set_transType1(out, in)		out |= (in << 3)
#define set_layerID(out, in)		out |= in

#define set_texID(out, in)			out |= (in << 19)
#define set_transType(out, in)		out |= (in << 11)
#define set_filterType(out, in)		out |= (in << 8)
#define set_texAddressType(out, in)	out |= (in << 6)


// Makes an empty list with room for size items, drawing from the vertex and index buffers and the layout given (which may be missing)
RenderList::RenderList(const std::string &listName, size_t size, VertexBuffer **vb, IndexBuffer **ib, VertexDeclaration **decl)
{
	this->listName = listName;
	listIndex   = 0;

	layer = kLayerWorld;

	useIndicesOffset = false;

	leftOutBecauseFull = 0;
	leftOutBecauseClosed = 0;
	quartersReported = 0;

	// treat the vector as an array so resize it to desired size
	Items.reserve(size);
	Items.resize(size);

	this->vb = vb;
	this->ib = ib;
	this->decl = decl;
}

// Sets the useIndicesOffset flag; nothing else in the list reads it
void RenderList::EnableIndicesOffset()
{
	useIndicesOffset = true;
}

// Adds nI to the index buffer's size without writing anything; the tests use it
void RenderList::IncrementIndexCount(uint32_t nI)
{
	if (!BuffersExist())
	{
		return;
	}

	uint32_t iCount = (**ib).GetSize();
	(**ib).SetSize(iCount + nI);
}

// Nothing to let go: the buffers belong to the caller
RenderList::~RenderList()
{
	// nothing to do here
}

// Writes one triangle's index numbers (the caller says which corners just added make it)
void RenderList::AddTriangle(uint16_t *indexArray, uint32_t a, uint32_t b, uint32_t c, uint32_t n)
{
	AddIndices(indexArray, a,b,c, n);
}

// we use this function to create the indices needed to render our screen space quads. 
// We generate the indices differently here than the engine itself does for quads 
// (which it uses for general level geometry.
void RenderList::CreateOrthoIndices(uint16_t *indexArray)
{
	AddIndices(indexArray, 0,1,2, 4);
	AddIndices(indexArray, 2,1,3, 4);
}

// generates triangle indices for the verts we've just added to a vertex buffer
// this function was originally in d3d_render.cpp
void RenderList::CreateIndices(uint16_t *indexArray, uint32_t numVerts)
{
	switch (numVerts)
	{
		case 0:
		case 1:
		case 2:
			Con_PrintError("Asked to render too few verts in CreateIndices");
			break;
		case 3:
		{
			AddIndices(indexArray, 0,2,1, 3);
			break;
		}
		case 4:
		{
			// winding order for main avp rendering system
			AddIndices(indexArray, 0,1,2, 4);
			AddIndices(indexArray, 0,2,3, 4);
			break;
		}
		case 5:
		{
			AddIndices(indexArray, 0,1,4, 5);
			AddIndices(indexArray, 1,3,4, 5);
			AddIndices(indexArray, 1,2,3, 5);
			break;
		}
		default:
		{
			// Six corners or more: a fan of triangles, all from the first corner. Stored polygons have three or four corners. More can only come from
			// the game's clipping (avpx/renderer/shared/frustum.cpp), which cuts a polygon against five flat surfaces, and each cut can add corners. USE_FRUSTUM_CULL isn't
			// defined in this build, so the only thing clipped is the trail behind a thrown disc (RenderTrailSegment), which calls it directly. Nine is not a
			// limit on what clipping can make. It's what a flat polygon with no dent comes to when each cut adds one. With the switch off each cut assumes its
			// first corner is on the visible side, and a dent or a twist adds more, so that trail can go past the nine-corner arrays the clipper uses as things
			// stand. The arithmetic came to about fourteen for the shapes tried, which isn't a proven ceiling. Only the clipper stopping at nine itself (CLIP-1)
			// keeps that safe. This code copes with any number of corners, so it isn't what does.
			for (uint32_t i = numVerts - 2; i >= 1; i--)
			{
				AddIndices(indexArray, 0, i, i + 1, numVerts);
			}

			break;
		}
	}
}

// adds a single triangle's worth of indices to an index buffer in the correct order
// where a, b and c are the index order, and n is the number of verts we've just added to the VB
void RenderList::AddIndices(uint16_t *indexArray, uint32_t a, uint32_t b, uint32_t c, uint32_t n)
{
	if (!BuffersExist())
	{
		return;
	}

	uint32_t vCount = (**vb).GetSize();
	uint32_t iCount = (**ib).GetSize();

	// AddItem has saved room for a shape's numbers, but this is what writes them, and a mesh's triangles only have its one AddItem between them. It's the last place to stop.
	if (iCount > (**ib).GetCapacity() || 3 > (**ib).GetCapacity() - iCount)
	{
		NoteLeftOutBecauseFull();
		return;
	}

	indexArray[iCount]   = (vCount - (n) + (a));
	indexArray[iCount+1] = (vCount - (n) + (b));
	indexArray[iCount+2] = (vCount - (n) + (c));
	(**ib).SetSize(iCount + 3);
}

// The list of shapes grows when it needs to. This is what keeps the next entry inside it.
void RenderList::MakeRoomForOneMoreItem()
{
	if (GetSize() + 1 >= Items.size())
	{
		// list is full. let's just resize it
		LogString("Resizing list " + listName);
		Items.resize(Items.size() * 2);
	}
}

// Adds a command item, room made first: a command uses none of the buffers
void RenderList::AddCommand(int commandType)
{
	// Commands use none of the buffers, so they only need room in the list itself. Two in a row at the very end of the
	// list used to write one entry past it.
	MakeRoomForOneMoreItem();

	Items[listIndex].sortKey = 0;
	set_command     (Items[listIndex].sortKey, 1);
	set_commandType (Items[listIndex].sortKey, commandType);
	listIndex++;
}

// Sets the layer the next shapes are added to
void RenderList::SetLayer(int layer)
{
	this->layer = layer;
//	Items[listIndex].layerID = layer;
}

// Is there room in the buffers for one more shape with this many corners?
bool RenderList::Check(uint32_t numVerts)
{
	return Check(numVerts, GetNumIndices(numVerts));
}

// The same, for this many corners and this many index numbers. Taking what's used away from the room can't wrap round to a small number the way adding a huge
// count to it could. What's used can be set from several places, so a size past the room is checked for first, rather than trusted never to happen.
bool RenderList::Check(uint32_t numVerts, uint32_t numIndices)
{
	if (!BuffersExist())
	{
		return false;
	}

	uint32_t const vertexSize = (**vb).GetSize(), vertexRoom = (**vb).GetCapacity();
	uint32_t const indexSize = (**ib).GetSize(), indexRoom = (**ib).GetCapacity();

	if (vertexSize > vertexRoom || numVerts > vertexRoom - vertexSize)
	{
		return false;
	}

	if (indexSize > indexRoom || numIndices > indexRoom - indexSize)
	{
		return false;
	}

	return true;
}

// Says once that shapes are being left out because the list is full, and counts them.
void RenderList::NoteLeftOutBecauseFull()
{
	if (leftOutBecauseFull == 0) {
		LogString("Render list " + listName + " is full, so a shape is left out. Any more like it won't be logged.");
	}
	leftOutBecauseFull++;
}

// Takes a shape of numVerts corners: reserves its corners and (numVerts - 2) x 3 index numbers. False, and nothing reserved, when the buffers are closed or full.
bool RenderList::AddItem(uint32_t numVerts, texID_t textureID, enum TRANSLUCENCY_TYPE translucencyMode, enum FILTERING_MODE_ID filteringMode, enum TEXTURE_ADDRESS_MODE textureAddress)
{
	return AddItem(numVerts, GetNumIndices(numVerts), textureID, translucencyMode, filteringMode, textureAddress);
}

// Takes a mesh of numVerts corners that writes numIndices index numbers itself. The shape joins the item before it when every state is the same (picture, mixing, filtering, edges, tint, lines, kept); else it starts a new item. False, and nothing reserved, when the buffers are closed or full.
bool RenderList::AddItem(uint32_t numVerts, uint32_t numIndices, texID_t textureID, enum TRANSLUCENCY_TYPE translucencyMode, enum FILTERING_MODE_ID filteringMode, enum TEXTURE_ADDRESS_MODE textureAddress)
{
	assert(numVerts != 0);

	// The caller is about to write this shape's corners into the buffers, so both have to be open: a closed buffer's
	// memory belongs to the graphics card's driver again. A buffer also stays closed if opening it failed, and it isn't there at all
	// while the game is getting the graphics card back after losing it.
	if (!BuffersExist() || !(**vb)._isLocked || !(**ib)._isLocked)
	{
		if (leftOutBecauseClosed == 0) {
			LogString("Render list " + listName + " was asked for a shape while it was closed, so the shape is left out. Any more like it won't be logged.");
		}
		leftOutBecauseClosed++;
		return false;
	}

	// Both also need room for the whole shape. Leaving it out costs one shape for one frame. Writing past the end of a
	// buffer could damage anything at all.
	if (!Check(numVerts, numIndices))
	{
		NoteLeftOutBecauseFull();
		return false;
	}

	// check that we have room in the render list array
	MakeRoomForOneMoreItem();

	Items[listIndex].sortKey = 0; // zero it out
	Items[listIndex].tinted = RenderListTintNow;
	Items[listIndex].tintColour = RenderListTintNow ? RenderListTintColour : 0;
	Items[listIndex].lines = RenderListLinesNow;
	Items[listIndex].kept = RenderListTintNow && RenderListKeepNow;   // only a marked item is ever kept (editor_kept_marks.h)

	set_layerID        (Items[listIndex].sortKey, layer);
	set_texID          (Items[listIndex].sortKey, textureID);
	set_transType      (Items[listIndex].sortKey, translucencyMode);
	set_filterType     (Items[listIndex].sortKey, filteringMode);
	set_texAddressType (Items[listIndex].sortKey, textureAddress);

	// lets see if we can merge this item with the previous item
	// (a tinted item, the editor's selected object, never joins an untinted one, or the other way round: joined, its polygons would be drawn
	// with the neighbour's mark, so the selected object would show no green when the object beside it uses the same texture and states)
	if ((listIndex != 0) &&		// only do this check if we're not adding the first item
		(Items[listIndex-1].sortKey == Items[listIndex].sortKey) &&
		(Items[listIndex-1].tinted == Items[listIndex].tinted) &&
		(Items[listIndex-1].tintColour == Items[listIndex].tintColour) &&
		(Items[listIndex-1].lines == Items[listIndex].lines) &&   // nor a line item with a filled one (the editor's polygons whose picture can't be had)
		(Items[listIndex-1].kept == Items[listIndex].kept))   // nor a kept item with one that isn't: the tint pass would draw a kept mark twice, or lose one
	{
		// our new item uses the same states as previous item.
		listIndex--;
	}
	else
	{
		// we need to add a new item
		Items[listIndex].vertStart  = (**vb).GetSize();
		Items[listIndex].indexStart = (**ib).GetSize();
	}

	Items[listIndex].vertEnd = (**vb).GetSize() + numVerts;
	Items[listIndex].indexEnd = (**ib).GetSize() + numIndices;

	listIndex++;

	// update the vertex buffer object with how many items it's holding
	uint32_t currentSize = (**vb).GetSize();
	(**vb).SetSize(currentSize + numVerts);

	return true;
}

// Sorts the items on their sort key, so equal states are neighbours; only the items in use are sorted
void RenderList::Sort()
{
	// sort the list on the sortKey int value. We use the vector
	// as an array so we can't do Items.end() as we don't use push_back
	// or pop_back. Our size is controlled by the value of listIndex
	std::sort(Items.begin(), Items.begin() + listIndex);
}

// Writes a line to the log each time this list gets through another quarter of its room, at most four lines per list.
// It's there to answer one question from a real run: how close does a busy frame come to filling each list?
void RenderList::ReportHowFullItGot()
{
	if (!BuffersExist())
	{
		return;
	}

	uint32_t const vertexRoom = (**vb).GetCapacity();
	uint32_t const indexRoom  = (**ib).GetCapacity();

	if (!vertexRoom || !indexRoom) {
		return;
	}

	uint32_t const verts   = (**vb).GetSize();
	uint32_t const indices = (**ib).GetSize();

	// Multiplied as 64-bit numbers, so a very large count can't wrap round to a small one. Whichever buffer is fuller
	// is the one that counts.
	uint32_t const vertexQuarters = static_cast<uint32_t>((static_cast<uint64_t>(verts)   * 4) / vertexRoom);
	uint32_t const indexQuarters  = static_cast<uint32_t>((static_cast<uint64_t>(indices) * 4) / indexRoom);
	uint32_t const quarters = (vertexQuarters > indexQuarters) ? vertexQuarters : indexQuarters;

	if (quarters > quartersReported)
	{
		quartersReported = quarters;
		LogString("Render list " + listName + " reached " + std::to_string(verts) + " of " + std::to_string(vertexRoom) + " corners and " + std::to_string(indices) + " of " + std::to_string(indexRoom) + " index numbers");
	}
}

// Ends a frame: reports how full the list got, forgets its items and sets both buffers to size 0
void RenderList::Reset()
{
	// the frame's numbers are about to go, so this is the moment to look at them
	ReportHowFullItGot();

	// reset our index back to the first item
	listIndex = 0;

	// lets specify that the VB and IB are now empty
	if (BuffersExist())
	{
		(**vb).SetSize(0);
		(**ib).SetSize(0);
	}
}

// Draws this list's solid polygons a second time, for a pass that adds light to them. The caller has set the shaders and
// the blending. This goes straight to the device, because the caller puts the device back afterwards, and the game's own
// record of its settings has to stay true (the R_Straight functions of renderer.h; modified 2026-12-15 for the AvP port: this told
// Direct3D 9 itself).
// backwards draws every polygon in the opposite order, for the check in static_frame.cpp that finds where two polygons tie. It's only for that: the
// polygons of one item normally go to the card in one draw, and here each goes in a draw of its own, because the order inside an item matters as well.
bool RenderListTintNow = false;

// The level editor's Untextured (R_SetEditorUntextured, renderer.h): the main draw binds a 1 by 1 texture of one plain colour in place of each polygon's texture
bool EditorUntextured = false;
// The colour the level editor's Untextured binds in place of each picture
static unsigned int editorUntexturedColour = 0xFFFFFFFFu;

// Sets the level editor's Untextured: the main draw binds one plain colour in place of each polygon's picture
void R_SetEditorUntextured(bool on, unsigned int colour)
{
	EditorUntextured = on;
	editorUntexturedColour = colour;
}

// The renderer makes the 1 by 1 picture and puts it on stage 0 (R_SetPlainPicture). Modified 2026-12-15 for the AvP port: this made it with
// Direct3D 9 itself.
static void BindThePlainTexture()
{
	if (R_SetPlainPicture(editorUntexturedColour))
	{
		R_ForgetTexture(0);   // what R_SetTexture remembers about this stage is no longer so
	}
}
// The colour the editor's tint pass draws the selected object in
uint32_t RenderListTintColour = 0xFF00FF00u;
bool RenderListKeepNow = false;   // set only for a marked polygon of the level editor's lit looks (d3d_render.cpp, EditorMarkKeeping): never in the game
// Whether the editor's tint pass draws lines in the colour as it is, rather than half see-through solids
bool RenderListTintLines = false;
int RenderListTintedDrawn = 0;   // how many tinted items the last editor green pass drew (for the editor's report)

// The level editor's No Textures fill (R_SetEditorFillUntextured, renderer.h): untextured polygons filled while the card draws lines, the rest drawn again as lines in one plain colour
bool EditorFillUntextured = false;
// The colour of the lines the No Textures fill draws
unsigned int EditorFillUntexturedLineColour = 0xFFFFFFFFu;
extern RENDERSTATES CurrentRenderStates;   // the game's record of the card's settings (d3_func.cpp): its fill, lines or solid

// Sets the level editor's No Textures fill: untextured polygons filled while the card draws lines, the rest as lines in lineColour
void R_SetEditorFillUntextured(bool on, unsigned int lineColour)
{
	EditorFillUntextured = on;
	EditorFillUntexturedLineColour = lineColour;
}

// The level editor's polygons whose picture isn't known (R_SetEditorDrawPolylines, renderer.h): the game's level loader makes a textured polygon whose picture can't be had a
// line (I_Polyline, white, unlit: chunk_load.cpp), which the game never draws; inteng draws it (its kind 0xe), so the editor does too, as a line
bool RenderListLinesNow = false;
// Whether the level editor draws the polygons whose picture can't be had, as lines
bool EditorDrawPolylines = false;

// Switches the level editor's lines for polygons whose picture can't be had
void R_SetEditorDrawPolylines(bool on)
{
	EditorDrawPolylines = on;
}

// The level editor's plain polygons painted white (R_SetEditorPlainWhite, renderer.h): kshape.cpp draws the level's plain polygon white instead of in its own colour
bool EditorPlainWhite = false;

// Switches the level editor's plain polygons painted white
void R_SetEditorPlainWhite(bool on)
{
	EditorPlainWhite = on;
}

// An item the No Textures fill draws filled: a solid polygon with no texture of its own (the game's untextured polygons are added with NO_TEXTURE)
static bool UntexturedSolid(RenderItem const *it)
{
	return EditorFillUntextured && get_texID(it->sortKey) == NO_TEXTURE && get_transType(it->sortKey) == TRANSLUCENCY_OFF;
}

// A BATCH IN PARTS THE CARD CAN TAKE (2026-11-30): the card draws at most R_MostTrianglesInOneDraw triangles in one call (its
// MaxPrimitiveCount: 65,535 on a card from Direct3D 9's time), and a call over it fails, so what it held goes undrawn. The main list's 245,760 index
// numbers let one batch of same-picture meshes pass that: 150 water meshes in a row are 67,500 triangles, and the most, 160 of them filling all
// 40,960 corners, 72,000 (the old 138,240 held at most 46,080). So a
// batch goes in parts of at most that many, one after the other, each a whole number of triangles (3 index numbers each): every triangle once, in the
// order one call would have drawn them.
static void DrawWholeTriangles(uint32_t baseVertexIndex, uint32_t numVerts, uint32_t startIndex, uint32_t numPrimitives)
{
	uint32_t const asked = R_MostTrianglesInOneDraw();
	uint32_t const most = asked > 0 ? asked : 1;

	while (numPrimitives > 0)
	{
		uint32_t const now = numPrimitives < most ? numPrimitives : most;

		R_DrawIndexedPrimitive(baseVertexIndex, 0, numVerts, startIndex, now);
		startIndex += now * 3;
		numPrimitives -= now;
	}
}

// onlyTinted: only the items added for the editor's selected object (the editor's green pass; nothing is tinted in the game). onlyTextured: only the items with a texture of their own,
// whatever their see-through mode (the No Textures fill's plain lines; the caller sets the colour and the lines)
void RenderList::DrawOpaqueAgain(VertexDeclaration *declaration, bool withRelief, bool withHeight, bool backwards, bool onlyTinted, bool onlyTextured)
{
	// The render seam (render_seam.h): with -dev -rendernew, the game's own forward pass goes through the seam. Otherwise, and for the
	// editor's passes and the backwards one, it is drawn here as it always was. Added 2026-12-03 for the AvP port.
	if (RenderSeam_TakeTheOpaqueDraw(*this, declaration, withRelief, withHeight, backwards, onlyTinted, onlyTextured))
	{
		return;
	}

	declaration->Set();
	(**vb).Set();
	(**ib).Set();

	for (size_t i = 0; i < listIndex; i++)
	{
		RenderItem *it = &Items[backwards ? listIndex - 1 - i : i];
		uint32_t numPrimitives = (it->indexEnd - it->indexStart) / 3;

		// the editor's green pass draws the selected object whatever its see-through mode, so a glass or cut-out object is green too; a kept item's
		// mark is drawn at the end of the frame instead (editor_kept_marks.h)
		bool const wrongKind = onlyTinted ? (!it->tinted || it->kept) : onlyTextured ? get_texID(it->sortKey) == NO_TEXTURE : get_transType(it->sortKey) != TRANSLUCENCY_OFF;

		if (get_command(it->sortKey) || !numPrimitives || wrongKind)
		{
			continue;
		}

		if (onlyTinted)
		{
			RenderListTintedDrawn++;
		}

		// the No Textures fill: a tinted block's untextured polygon is filled in its tint times the light it was given (inteng paints the block's shape the colour, FUN_0046da70, and
		// lights its kinds 2 / 3), not drawn as a line
		bool const tintFilled = onlyTinted && RenderListTintLines && UntexturedSolid(it);

		// the editor's tint pass: each item in its own colour, a solid half see-through, a line as it is
		if (onlyTinted)
		{
			uint32_t const colour = (RenderListTintLines || tintFilled) ? it->tintColour : ((it->tintColour & 0x00FFFFFFu) | 0x80000000u);

			R_StraightSetTint(colour);
		}

		if (tintFilled)
		{
			R_StraightTintFilled(true);
		}

		const TEXTURE_ADDRESS_MODE addressing = (enum TEXTURE_ADDRESS_MODE)get_texAddressType(it->sortKey);
		const FILTERING_MODE_ID filter = (enum FILTERING_MODE_ID)get_filterType(it->sortKey);

		R_StraightSetPicture(0, get_texID(it->sortKey), addressing);
		R_StraightSetFiltering(0, filter);

		// the relief picture lies exactly over its texture, so it's read the same way
		if (withRelief)
		{
			extern void NoteTextureUse(texID_t textureID);
			NoteTextureUse(textureRelief.PictureFor(get_texID(it->sortKey)));
			R_StraightSetPicture(1, textureRelief.PictureFor(get_texID(it->sortKey)), addressing);
			R_StraightSetFiltering(1, filter);
		}

		// The depth map lies over it the same way. It's on the card only for the Relief map lighting.
		if (withHeight)
		{
			extern void NoteTextureUse(texID_t textureID);
			NoteTextureUse(textureRelief.HeightFor(get_texID(it->sortKey)));
			R_StraightSetPicture(2, textureRelief.HeightFor(get_texID(it->sortKey)), addressing);
		}

		if (backwards)
		{
			for (uint32_t triangle = numPrimitives; triangle-- > 0;)
			{
				R_DrawIndexedPrimitive(0, 0, (**vb).GetSize(), it->indexStart + triangle * 3, 1);
			}
		}
		else
		{
			DrawWholeTriangles(0, (**vb).GetSize(), it->indexStart, numPrimitives);
		}

		// back to the tint pass's lines in a plain colour (DrawTheSelectedInGreen set them)
		if (tintFilled)
		{
			R_StraightTintFilled(false);
		}
	}

	if (withRelief)
	{
		R_StraightTakePictureOff(1);
	}

	if (withHeight)
	{
		R_StraightTakePictureOff(2);
	}
}

// The see-through polygons alone, drawn again (RenderList.h). Which polygons are see-through is decided as Draw decides it: not TRANSLUCENCY_OFF, and not inside a stretch whose depth
// writes are off by a command (the sky, which Draw counts as solid). Each takes its own picture, filtering and wrapping; the effect, the blend and the depth writes are the caller's,
// and are not changed here. Added 2026-12-21 for the AvP port (the shoulder lamp's light on the glass).
void RenderList::DrawSeeThroughAgain()
{
	if (!BuffersExist() || !*decl)
	{
		return;
	}

	(**decl).Set();
	(**vb).Set();
	(**ib).Set();

	bool depthWritesOff = false;

	for (size_t i = 0; i < listIndex; i++)
	{
		RenderItem *it = &Items[i];

		if (get_command(it->sortKey))
		{
			if (get_commandType(it->sortKey) == kCommandZWriteEnable)
			{
				depthWritesOff = false;
			}
			else if (get_commandType(it->sortKey) == kCommandZWriteDisable)
			{
				depthWritesOff = true;
			}

			continue;
		}

		uint32_t const numPrimitives = (it->indexEnd - it->indexStart) / 3;
		bool const solid = get_transType(it->sortKey) == TRANSLUCENCY_OFF || depthWritesOff;

		if (!numPrimitives || solid || it->lines)
		{
			continue;
		}

		R_SetTexture(0, get_texID(it->sortKey));
		ChangeFilteringMode(0, (enum FILTERING_MODE_ID)get_filterType(it->sortKey));
		ChangeTextureAddressMode(0, (enum TEXTURE_ADDRESS_MODE)get_texAddressType(it->sortKey));
		DrawWholeTriangles(0, (**vb).GetSize(), it->indexStart, numPrimitives);
	}
}

// Draws the list as the game does: each item's picture, filtering and edges set, then its triangles (in parts the card can take), the commands carried out between. part chooses everything, the solid half or the see-through half; with declarationWithHeights the corners also get what that layout gives them, for the relief map.
void RenderList::Draw(Part part, VertexDeclaration *declarationWithHeights)
{
	// The render seam (render_seam.h): with -dev -rendernew the seam draws the list instead, and with -dev -rendercompare=N it draws
	// frame N's lists both ways first, to compare them. Otherwise it does nothing, and the list is drawn here as it always was.
	if (RenderSeam_TakeTheDraw(*this, part, declarationWithHeights))
	{
		return;
	}

	uint32_t baseIndexValue = 0;

	// The level editor's Untextured: the picture the game had set on stage 0 before the plain one was bound over it, and whether the plain one was bound at all
	texID_t plainOverPicture = NO_TEXTURE;
	bool plainWasBound = false;

	if (!BuffersExist() || !*decl)
	{
		return;
	}

	// The sky is drawn before anything else, as glowing polygons with depth writes off, so that the level simply covers it. That makes it
	// see-through by its kind, but it has to stay in the solid half, or it would be drawn over the level.
	bool depthWritesOff = false;

	// Added 2026-11-09 for the AvP port (#177): between kCommandSeeThroughWithoutDepth and kCommandSeeThroughWithDepth, a
	// see-through polygon is drawn with depth writes off, and a solid one with them on. Only what this stretch turned off is turned back
	// on, so a list drawn with depth writes off by its caller (the decals) is left as it is, and the sky's own commands still win.
	bool seeThroughWithoutDepth = false;
	bool stretchTurnedDepthOff = false;

	// set vertex declaration
	if (declarationWithHeights)
	{
		declarationWithHeights->Set();

		// The shadow pass and the surface pass both use stage 2 without telling R_SetTexture, so what it remembers about that stage may not be so.
		R_ForgetTexture(2);
	}
	else
	{
		(**decl).Set();
	}

	// set vb and ibs to active
	(**vb).Set();
	(**ib).Set();

	for (size_t i = 0; i < listIndex; i++)
	{
		RenderItem *it = &Items[i];

		if (get_command(it->sortKey)) {
			switch (get_commandType(it->sortKey)) {
				case kCommandZClear:
					R_ClearZBuffer();
					break;
				case kCommandZWriteEnable:
					ChangeZWriteEnable(ZWRITE_ENABLED);
					depthWritesOff = false;
					stretchTurnedDepthOff = false;
					break;
				case kCommandZWriteDisable:
					ChangeZWriteEnable(ZWRITE_DISABLED);
					depthWritesOff = true;
					stretchTurnedDepthOff = false;
					break;
				case kCommandSeeThroughWithoutDepth:
					seeThroughWithoutDepth = true;
					break;
				case kCommandSeeThroughWithDepth:
					seeThroughWithoutDepth = false;

					if (stretchTurnedDepthOff)
					{
						ChangeZWriteEnable(ZWRITE_ENABLED);
						stretchTurnedDepthOff = false;
					}

					break;
			}
		}
		else
		{
			uint32_t numPrimitives = (it->indexEnd - it->indexStart) / 3;
			bool const solid = get_transType(it->sortKey) == TRANSLUCENCY_OFF || depthWritesOff;

			if (numPrimitives && (part == kEverything || (part == kSolid) == solid))
			{
				// In the stretch (#177): depth writes off for a see-through polygon, back on for a solid one, told to the card only when that
				// changes what's set now
				bool const wantDepthOff = !solid;

				if (seeThroughWithoutDepth && !depthWritesOff && wantDepthOff != stretchTurnedDepthOff)
				{
					stretchTurnedDepthOff = wantDepthOff;
					ChangeZWriteEnable(wantDepthOff ? ZWRITE_DISABLED : ZWRITE_ENABLED);
				}

				// set texture
				R_SetTexture(0, get_texID(it->sortKey));

				// only the level's own list: the text, the HUD and the panels are drawn from other lists and keep their pictures
				if (EditorUntextured && listName == "mainList")
				{
					plainOverPicture = get_texID(it->sortKey);
					plainWasBound = true;
					BindThePlainTexture();
				}

				ChangeTranslucencyMode((enum TRANSLUCENCY_TYPE)			get_transType(it->sortKey));
				ChangeFilteringMode(0, (enum FILTERING_MODE_ID)			get_filterType(it->sortKey));
				ChangeTextureAddressMode(0, (enum TEXTURE_ADDRESS_MODE) get_texAddressType(it->sortKey));

				// the height picture lies exactly over its texture, so it wraps where the texture wraps
				if (declarationWithHeights)
				{
					R_SetTexture(2, textureRelief.HeightFor(get_texID(it->sortKey)));
					ChangeTextureAddressMode(2, (enum TEXTURE_ADDRESS_MODE) get_texAddressType(it->sortKey));
				}

				// The level editor's No Textures fill (R_SetEditorFillUntextured): the level's untextured polygon is filled though the card draws lines, and the lines come back after it
				// (the card's fill stays what the game's record says: CheckWireFrameMode)
				bool const filled = CurrentRenderStates.WireFrameModeIsOn && !it->lines && UntexturedSolid(it) && listName == "mainList";
				// The level editor's polygon whose picture isn't known (R_SetEditorDrawPolylines): a line, whatever the card's fill (inteng draws it as kind 0xe)
				bool const lined = it->lines && !CurrentRenderStates.WireFrameModeIsOn;

				if (filled)
				{
					R_StraightDrawLines(false);
				}
				else if (lined)
				{
					R_StraightDrawLines(true);
				}

				DrawWholeTriangles(baseIndexValue, (**vb).GetSize(), it->indexStart, numPrimitives);

				if (filled)
				{
					R_StraightDrawLines(true);
				}
				else if (lined)
				{
					R_StraightDrawLines(false);
				}
			}
		}
	}

	// A stretch still open at the end of the list (the list was drawn before the stretch's end was added, when it filled up mid-frame):
	// depth writes go back on, for whatever's drawn next
	if (stretchTurnedDepthOff)
	{
		ChangeZWriteEnable(ZWRITE_ENABLED);
	}

	if (declarationWithHeights)
	{
		R_StraightTakePictureOff(2);
		R_ForgetTexture(2);
	}

	// The level editor's Untextured bound its one plain picture over this list's items. What is drawn next, such as the editor's panels' boxes (a plain colour, no picture of their own),
	// must not be left holding it: with a black plain colour they would come out black. So the stage is given back the last picture the list set, which is what the game's own record
	// says it holds, and the game then changes it the way it always does (R_SetTexture only acts when the picture is not the one it remembers). When the list's last polygon had no
	// picture of its own (a level drawn as lines, its pictures missing), that is the white NO_TEXTURE picture: the stage once got NO picture then, while the record said the white one,
	// so the panels' boxes after it, which ask for the white one, sampled nothing and came out black (2026-12-09). The forget makes R_SetTexture give it whatever it is (d3_func.cpp).
	if (plainWasBound)
	{
		R_ForgetTexture(0);
		R_SetTexture(0, plainOverPicture);
	}
}
