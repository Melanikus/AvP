// THE LEVEL EDITOR'S MARKS, KEPT FOR THE END OF THE FRAME. Written 2026-12-06 for the AvP port.
//
// WHAT A MARK IS: the level editor shows which blocks it means by drawing them again in a colour, half see-through, over the level: green
// for a block with a strategy, red for the current object, orange for the flag page's modules, and the selection (R_SetEditorTintedBlocks,
// renderer.h). That is the tint pass, d3d_render.cpp's DrawTheSelectedInGreen, and it runs in each drawing of the frame's list.
//
// WHY THEY ARE KEPT: with AvPx's lighting on (the editor's lit looks on Strategy Data > Normal), the frame's per-pixel lights and its sun are
// added after the list is drawn, over everything already on the screen, the marks included. So a green mark under a lamp came out pale,
// nearly white, and not the green that means "has a strategy". For the editor's two lit looks (R_SetEditorTintLook, renderer.h) each marked
// polygon is kept here as well, as it is written, and its mark is drawn after the lights and the sun, in the frame's last drawing. They have
// to be kept on this side: the card's copy of the list can't be read back, and a list that fills up in the middle of a frame is drawn and
// emptied early (FlushLists), which a large level does on every frame. The game never asks for a look, so the game never keeps anything.
//
// HOW: a polygon is kept as whole triangles, cut the way RenderList::CreateIndices cuts it (three corners: 0 2 1; four: 0 1 2, then 0 2 3;
// five: 0 1 4, 1 3 4, 1 2 3; six or more: a fan from the first corner, its last triangle first), so a polygon drawn again covers the same
// pixels. Polygons one after another with the same texture, states and mark colour join into one run, which is drawn in one go. The
// keeper holds at most the corners it was made with room for: a polygon that doesn't fit isn't kept (Keep says no), and its mark is then
// drawn the old way, so the worst a full keeper does is give back the look as it was.

#ifndef EDITOR_KEPT_MARKS_H
#define EDITOR_KEPT_MARKS_H

#include <stddef.h>
#include <stdint.h>
#include <vector>

// What a kept polygon is drawn with: its texture, its see-through kind, filtering and texture edges (the game's own numbers for each), and
// its mark's colour (ARGB, as the editor gave it)
struct EditorKeptMarkLook
{
	size_t texture;   // the game's texID_t (renderer.h)
	int translucency;
	int filtering;
	int addressing;
	uint32_t markColour;

	bool operator==(const EditorKeptMarkLook &other) const
	{
		return texture == other.texture && translucency == other.translucency && filtering == other.filtering && addressing == other.addressing
		       && markColour == other.markColour;
	}
};

// Polygons kept one after another with the same look: the corners from first, count of them, three to a triangle
struct EditorKeptMarkRun
{
	EditorKeptMarkLook look;
	uint32_t first;
	uint32_t count;
};

// Triangle number `triangle` of a polygon with `corners` corners, as RenderList::CreateIndices makes it: its three corner numbers into
// `out`. False for a triangle the polygon doesn't have.
inline bool EditorKeptMarks_Triangle(uint32_t corners, uint32_t triangle, uint32_t out[3])
{
	static const uint32_t kThree[1][3] = { { 0, 2, 1 } };
	static const uint32_t kFour[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
	static const uint32_t kFive[3][3] = { { 0, 1, 4 }, { 1, 3, 4 }, { 1, 2, 3 } };

	if (corners < 3 || triangle > corners - 3)
	{
		return false;
	}

	const uint32_t *from = 0;

	if (corners == 3)
	{
		from = kThree[triangle];
	}
	else if (corners == 4)
	{
		from = kFour[triangle];
	}
	else if (corners == 5)
	{
		from = kFive[triangle];
	}

	if (from)
	{
		out[0] = from[0];
		out[1] = from[1];
		out[2] = from[2];
		return true;
	}

	// six or more: CreateIndices goes from corner corners - 2 down to corner 1, each triangle the first corner, that one and the next
	out[0] = 0;
	out[1] = corners - 2 - triangle;
	out[2] = corners - 1 - triangle;
	return true;
}

// The level editor's marks that are kept to the end of the frame: the corners of each kept item and the runs they make, to be drawn after the lights and the sun
template <typename Corner>
class EditorKeptMarks
{
	public:
		explicit EditorKeptMarks(uint32_t mostCorners) : most(mostCorners) {}   // an empty list with room for mostCorners corners

		// Is there room for a polygon of this many corners, three corners for each of its triangles? None for fewer than three corners.
		bool HasRoomFor(uint32_t corners) const
		{
			if (corners < 3 || corners > most)
			{
				return false;
			}

			uint64_t const needed = (uint64_t)(corners - 2) * 3;   // in 64 bits, so no count of corners can wrap it round to a small number
			return kept.size() <= most && needed <= most - kept.size();
		}

		// Keeps one polygon: its corners (cornerAt(i) gives corner i, i from 0 to corners - 1), cut into triangles, joined to the last run when
		// the look is the same. Says no, and keeps nothing, when it doesn't fit.
		template <typename CornerAt>
		bool Keep(const EditorKeptMarkLook &look, uint32_t corners, CornerAt cornerAt)
		{
			if (!HasRoomFor(corners))
			{
				return false;
			}

			polygon.clear();

			for (uint32_t i = 0; i < corners; i++)
			{
				polygon.push_back(cornerAt(i));
			}

			uint32_t const first = (uint32_t)kept.size();

			for (uint32_t t = 0; t + 2 < corners; t++)
			{
				uint32_t three[3];

				EditorKeptMarks_Triangle(corners, t, three);
				kept.push_back(polygon[three[0]]);
				kept.push_back(polygon[three[1]]);
				kept.push_back(polygon[three[2]]);
			}

			uint32_t const added = (uint32_t)kept.size() - first;

			if (!runs.empty() && runs.back().look == look)
			{
				runs.back().count += added;
			}
			else
			{
				EditorKeptMarkRun const run = { look, first, added };
				runs.push_back(run);
			}

			return true;
		}

		// Lets go of everything kept: at the end of each frame, and when the look changes
		void Forget()
		{
			kept.clear();
			runs.clear();
		}

		// True when nothing is kept
		bool Empty() const { return kept.empty(); }
		// The corners kept, in order
		const std::vector<Corner> &Corners() const { return kept; }
		// The runs of kept corners: which run of corners each kept item is
		const std::vector<EditorKeptMarkRun> &Runs() const { return runs; }

	private:
		uint32_t most;
		std::vector<Corner> kept;
		std::vector<EditorKeptMarkRun> runs;
		std::vector<Corner> polygon;   // the polygon being kept, before it is cut into triangles
};

#endif
