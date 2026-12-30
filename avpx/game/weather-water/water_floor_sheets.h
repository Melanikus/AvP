// water_floor_sheets.h: THE WATER'S SHEETS BY FLOORS: which floors lie under a cell, which floor they are part of, and which sheet each takes.
// Written 2026-12-24 for the AvP port (the rain and snow proof of concept).
//
// WHY. The water lies on sheets (water_tall.h), and a cell
// had two grounds and no more: the first face under the sky, and the HIGHEST floor under it with a metre of room. Every floor lower down was left out: a
// corridor under a floor under a street's slab is a third floor, on no sheet, and not one drop came in while the yard's water stood a metre deep at its
// mouth. And "under cover" was one sheet for the whole level, so two floors a storey apart had to be told apart by the cells again and again.
//
// WHAT, in three steps, each a sum here with its rows in tests/water_floor_sheets_test.cpp. Nothing of the game is in here.
//   1. THE FLOORS OF A CELL (AvPxSheets_FloorsOfACell): of the faces that lie over a cell's middle, every one that looks up, lies under the cell's first
//      face, and has a metre of room up to the next face over it (any face: a ceiling counts) is a floor of that cell. A cell with none is looked at again
//      with 150 mm, and then keeps its highest alone: as it always did.
//   2. PARTS (AvPxSheets_Make): floor faces joined edge to edge (an edge's two corners the same, to the unit) are one PART: a floor from wall to wall. A
//      face that would give its part a SECOND floor over one cell (a ramp that turns a full circle over itself) starts a new part there: the part is cut
//      where it first passes over itself. The faces are grown in the level's own order, so the same level always cuts at the same face.
//   3. SHEETS: two parts with floors over one cell may not share a sheet. The parts are taken in the order of their height, highest first (a tie: the part
//      whose first face comes first in the level), and each takes the lowest sheet none of those has. The order is part of the rule: on one of the levels counted,
//      by height the sheets come to the tallest stack's own number, and by size or by the level's order to one more; and every sheet is a whole map's rows
//      on the card, paid by every pass of every frame. A part that would need a sheet past the most (kAvPxSheetsMost) is LEFT OUT, and counted.
// A floor then keeps one sheet from wall to wall, and sheets change only where parts meet.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): every index is checked, and the map's cells, the faces, the corners of a face, the floors of a cell and the sheets are
// each held to a most; what does not fit gives nothing, and is said. No list here grows faster than what it is made from.

#ifndef WATER_FLOOR_SHEETS_H
#define WATER_FLOOR_SHEETS_H

#include <stddef.h>
#include <algorithm>
#include <map>
#include <vector>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)

int const kAvPxSheetsMost = 8;                 // ours: the most sheets (water_tall.h kAvPxTallMostSheets is the same number: the tall picture's)
int const kAvPxSheetsMostFacesOverACell = 64;  // ours: the faces looked through over one cell; a cell with more gets no floors under its first (counted)
int const kAvPxSheetsMostCorners = 8;          // a face's corners at most (the build-up's floors have eight)
int const kAvPxSheetsMostFaces = 1 << 20;      // ours: far past any level
int const kAvPxSheetsMostCells = 512 * 512;    // ours: the map's most (the tall picture's and the build-up's: 512 cells a side)
double const kAvPxSheetsRoom = 1000.0;         // mm: a floor has this much room over it (a marine walks under less, but water needs a place to stand)
double const kAvPxSheetsLeastRoom = 150.0;     // mm: the second look, for a cell that would have none
double const kAvPxSheetsSameHeight = 2.0;      // mm: two faces this near in height over one point are one height

// ONE FACE OVER A CELL'S MIDDLE: its height there (mm, y grows down: higher is a smaller number), whether it looks up, and which face of the level it is
struct AvPxSheetsOver
{
	double y = 0.0;
	bool up = false;
	int face = -1;
};

// THE FLOORS OF A CELL, highest first: the indices (into `over`) of the faces that are floors under the cell's first face (firstY). *lowRoom: the one floor
// given was found by the second look. Returns how many (at most `most`); 0, with *crowded set, for a cell with more faces over it than are looked through
inline int AvPxSheets_FloorsOfACell(std::vector<AvPxSheetsOver> const &over, double firstY, int *floors, int most, bool *lowRoom = nullptr, bool *crowded = nullptr)
{
	if (lowRoom) { *lowRoom = false; }
	if (crowded) { *crowded = false; }

	if (!floors || most < 1 || IsNaN(firstY))
	{
		return 0;
	}

	if (over.size() > (size_t)kAvPxSheetsMostFacesOverACell)
	{
		if (crowded) { *crowded = true; }
		return 0;
	}

	for (int look = 0; look < 2; look++)
	{
		double const least = look == 0 ? kAvPxSheetsRoom : kAvPxSheetsLeastRoom;
		std::vector<int> found;

		for (size_t i = 0; i < over.size(); i++)
		{
			// (a height that is no number is no floor, and is no ceiling over one either)
			if (!over[i].up || !(over[i].y > firstY + kAvPxSheetsSameHeight))
			{
				continue;
			}

			double room = over[i].y - firstY;

			for (size_t j = 0; j < over.size(); j++)
			{
				if (over[j].y < over[i].y - kAvPxSheetsSameHeight)
				{
					room = std::min(room, over[i].y - over[j].y);
				}
			}

			if (room >= least)
			{
				found.push_back((int)i);
			}
		}

		// highest first; two faces at one height are one floor (the first of them in the list given)
		std::stable_sort(found.begin(), found.end(), [&over](int a, int b) { return over[(size_t)a].y < over[(size_t)b].y; });

		int count = 0;

		for (size_t k = 0; k < found.size() && count < most; k++)
		{
			if (count > 0 && over[(size_t)found[k]].y <= over[(size_t)floors[count - 1]].y + kAvPxSheetsSameHeight)
			{
				continue;
			}

			floors[count++] = found[k];

			if (look == 1)
			{
				break;   // (the second look gives the highest alone)
			}
		}

		if (count > 0)
		{
			if (lowRoom) { *lowRoom = look == 1; }
			return count;
		}
	}

	return 0;
}

// A FLOOR FACE, for the parts: its corners, to the unit (a face that is no floor of any cell still joins the faces beside it)
struct AvPxSheetsFace
{
	int corners = 0;
	int x[kAvPxSheetsMostCorners] = {}, y[kAvPxSheetsMostCorners] = {}, z[kAvPxSheetsMostCorners] = {};
};

// A PLACE: one floor of one cell: the cell, the face it lies on, its height there (mm, y grows down)
struct AvPxSheetsPlace
{
	int cell = -1;
	int face = -1;
	double y = 0.0;
	bool first = false;   // it is the cell's FIRST FACE UNDER THE SKY (one a cell at most): read only when the first faces are asked to keep the first sheet
	bool second = false;  // it is the cell's HIGHEST FLOOR UNDER ITS FIRST FACE (the two-sheet way's second ground): read only when those are asked to be laid first
};

// WHAT IS MADE: each face's part and each place's sheet, and the counts for the log
struct AvPxSheetsMade
{
	int sheets = 0;                    // the sheets in use
	std::vector<int> partOfFace;       // -1 for a face that is none (no corners)
	std::vector<int> sheetOfPart;      // -1 for a part with no place, or left out past the most
	std::vector<int> sheetOfPlace;     // -1 for a place left out
	int parts = 0;                     // the parts with a place
	int cuts = 0;                      // faces that started a new part because their part would have passed over itself
	int tallestStack = 0;              // the most floors over one cell
	long long placesLeftOut = 0;       // places of parts past the most sheets
	long long placesRefused = 0;       // places given with a cell or a face that is none, or a height that is no number: on no sheet
};

// THE PARTS AND THE SHEETS: the top of this file. cells: the map's cells; faces: the level's floor faces, in the level's own order; places: every floor of
// every cell (the first face under the sky too). False, and nothing made, for a map or lists past the most.
// firstFacesFirst: THE FIRST FACES KEEP THE FIRST SHEET. Every place marked `first` lies on sheet 0, whatever its part, and stands in nobody's way; the parts
// are given their sheets by their OTHER places alone (the floors under cover), from sheet 1 up, highest first by the highest of those. So the ground under
// the sky stays one sheet, as it is with two sheets today, and a floor that runs from under the sky in under a cover changes sheet on the cover's line. A
// second place marked first in one cell is refused (on no sheet, counted). On a map of two grounds a cell this is the two grounds' lay: first faces 0, seconds 1
// secondsFirst: THE SECOND GROUNDS ARE LAID FIRST. The parts that hold any place marked `second` take their sheets before the rest, each group highest first. So
// when the most sheets cut a part, it is one whose every place lies under another floor of its own cell: no cell loses the ground under cover the two-sheet
// way gave it. (A read of the level files, which sees no invisible face, suggested that by height alone the cap would take some away; the build-up's
// floors' line counts the ones left on no sheet, and 0 is right.)
inline bool AvPxSheets_Make(int cells, std::vector<AvPxSheetsFace> const &faces, std::vector<AvPxSheetsPlace> const &places, int mostSheets, AvPxSheetsMade *made, bool firstFacesFirst = false,
	bool secondsFirst = false)
{
	if (!made)
	{
		return false;
	}

	*made = AvPxSheetsMade();

	if (cells < 1 || cells > kAvPxSheetsMostCells || faces.size() > (size_t)kAvPxSheetsMostFaces || places.size() > (size_t)cells * (size_t)kAvPxSheetsMostFacesOverACell || mostSheets < 1 || mostSheets > kAvPxSheetsMost)
	{
		return false;
	}

	size_t const faceCount = faces.size();

	// WHICH FACES SHARE AN EDGE: every edge under the name of its two corners (the lesser first), then the faces of each name are neighbours
	struct Corner
	{
		int x, y, z;
		bool operator<(Corner const &o) const { return x != o.x ? x < o.x : (y != o.y ? y < o.y : z < o.z); }
		bool operator==(Corner const &o) const { return x == o.x && y == o.y && z == o.z; }
	};

	struct Edge
	{
		Corner a, b;
		int face;
	};

	std::vector<Edge> edges;

	for (size_t f = 0; f < faceCount; f++)
	{
		int const n = faces[f].corners;

		if (n < 3 || n > kAvPxSheetsMostCorners)
		{
			continue;   // (no face: it joins nothing and has no part)
		}

		for (int k = 0; k < n; k++)
		{
			int const l = (k + 1) % n;
			Corner const p = { faces[f].x[k], faces[f].y[k], faces[f].z[k] }, q = { faces[f].x[l], faces[f].y[l], faces[f].z[l] };

			if (!(p == q))
			{
				edges.push_back(q < p ? Edge{ q, p, (int)f } : Edge{ p, q, (int)f });
			}
		}
	}

	std::sort(edges.begin(), edges.end(), [](Edge const &m, Edge const &n)
	{
		return !(m.a == n.a) ? m.a < n.a : (!(m.b == n.b) ? m.b < n.b : m.face < n.face);
	});

	std::vector<std::vector<int> > beside(faceCount);

	for (size_t i = 0; i < edges.size(); )
	{
		size_t j = i + 1;

		while (j < edges.size() && edges[j].a == edges[i].a && edges[j].b == edges[i].b)
		{
			j++;
		}

		// the faces of one edge are joined AS A CHAIN, each to the next (they are in the faces' own order here): one part all the same, and two entries a
		// face. Joined each to every other, a level with thousands of faces on one edge would write millions of entries and take the start of the level with it
		// (found by a run: 16,000 faces on one edge took 7.5 s and a gigabyte). A real floor's edge has two faces, now and then three or four
		for (size_t m = i; m + 1 < j; m++)
		{
			if (edges[m].face != edges[m + 1].face)
			{
				beside[(size_t)edges[m].face].push_back(edges[m + 1].face);
				beside[(size_t)edges[m + 1].face].push_back(edges[m].face);
			}
		}

		i = j;
	}

	// THE PLACES OF EACH FACE (a place given wrong is on no sheet, and counted)
	std::vector<std::vector<int> > placesOfFace(faceCount);
	std::vector<int> floorsOverCell((size_t)cells, 0);
	std::vector<char> given(places.size(), 0);   // the places that are given right
	std::vector<char> hasFirst((size_t)cells, 0);   // (with the first faces first: the cells that have theirs)
	// whether a place lies on the first sheet by being its cell's first face
	auto onFirst = [&](size_t p) { return firstFacesFirst && places[p].first; };

	made->sheetOfPlace.assign(places.size(), -1);

	for (size_t p = 0; p < places.size(); p++)
	{
		AvPxSheetsPlace const &place = places[p];
		bool const good = place.cell >= 0 && place.cell < cells && place.face >= 0 && (size_t)place.face < faceCount && faces[(size_t)place.face].corners >= 3
			&& faces[(size_t)place.face].corners <= kAvPxSheetsMostCorners && !IsNaN(place.y) && floorsOverCell[(size_t)place.cell] < kAvPxSheetsMostFacesOverACell
			&& !(onFirst(p) && hasFirst[(size_t)place.cell]);

		if (!good)
		{
			made->placesRefused++;
			continue;
		}

		given[p] = 1;
		hasFirst[(size_t)place.cell] = onFirst(p) ? 1 : hasFirst[(size_t)place.cell];
		placesOfFace[(size_t)place.face].push_back((int)p);
		floorsOverCell[(size_t)place.cell]++;
		made->tallestStack = std::max(made->tallestStack, floorsOverCell[(size_t)place.cell]);
	}

	// THE PARTS, grown face by face in the level's order. A part's floor over each cell it has reached is kept (cell -> height); a face one of whose
	// places would put a second floor of the part over a cell is not taken in: it waits, and starts a part of its own when its turn comes
	made->partOfFace.assign(faceCount, -1);

	std::vector<std::vector<int> > facesOfPart;
	std::vector<char> refusedOnce(faceCount, 0);

	for (size_t start = 0; start < faceCount; start++)
	{
		if (made->partOfFace[start] >= 0 || faces[start].corners < 3 || faces[start].corners > kAvPxSheetsMostCorners)
		{
			continue;
		}

		int const part = (int)facesOfPart.size();
		std::map<int, double> floorOver;   // this part's floor over each cell it has reached
		std::vector<int> queue(1, (int)start);

		facesOfPart.push_back(std::vector<int>());
		made->cuts += refusedOnce[start] ? 1 : 0;
		made->partOfFace[start] = part;

		for (size_t at = 0; at < queue.size(); at++)
		{
			int const f = queue[at];

			facesOfPart[(size_t)part].push_back(f);

			for (int p : placesOfFace[(size_t)f])
			{
				floorOver[places[(size_t)p].cell] = places[(size_t)p].y;
			}

			for (int next : beside[(size_t)f])
			{
				if (made->partOfFace[(size_t)next] >= 0)
				{
					continue;
				}

				bool over = false;

				for (int p : placesOfFace[(size_t)next])
				{
					const std::map<int, double>::const_iterator had = floorOver.find(places[(size_t)p].cell);

					over = over || (had != floorOver.end() && (had->second > places[(size_t)p].y + kAvPxSheetsSameHeight || had->second < places[(size_t)p].y - kAvPxSheetsSameHeight));
				}

				if (over)
				{
					refusedOnce[(size_t)next] = 1;
					continue;
				}

				made->partOfFace[(size_t)next] = part;
				queue.push_back(next);

				// (its places are the part's from now on: a face taken in later in this same growing is asked against them too)
				for (int p : placesOfFace[(size_t)next])
				{
					floorOver[places[(size_t)p].cell] = places[(size_t)p].y;
				}
			}
		}
	}

	// THE SHEETS: the parts with a place, highest first (the part's highest floor; y grows down), a tie by the part's first face
	size_t const partCount = facesOfPart.size();
	std::vector<double> top(partCount, 0.0);
	std::vector<char> hasPlace(partCount, 0), hasOther(partCount, 0);   // a part with any place; with one that is not on the first sheet by being a first face
	std::vector<char> hasSecond(partCount, 0);   // a part that holds a cell's second ground (read only when those are asked to be laid first)
	std::vector<std::vector<int> > placesOverCell((size_t)cells);
	std::vector<int> order;

	for (size_t p = 0; p < places.size(); p++)
	{
		if (!given[p])   // (a place refused above is on no sheet)
		{
			continue;
		}

		int const part = made->partOfFace[(size_t)places[p].face];

		hasPlace[(size_t)part] = 1;
		placesOverCell[(size_t)places[p].cell].push_back((int)p);

		if (onFirst(p))
		{
			made->sheets = std::max(made->sheets, 1);   // (the first sheet is in use; the place is no part's to lay)
			continue;
		}

		top[(size_t)part] = hasOther[(size_t)part] ? std::min(top[(size_t)part], places[p].y) : places[p].y;
		hasOther[(size_t)part] = 1;
		hasSecond[(size_t)part] = (char)(hasSecond[(size_t)part] || (secondsFirst && places[p].second));
	}

	for (size_t part = 0; part < partCount; part++)
	{
		if (hasPlace[part])
		{
			order.push_back((int)part);
		}
	}

	made->parts = (int)order.size();
	// (stable: a tie keeps the parts' own order, which is their first faces'; asked, the parts holding a second ground come before the rest)
	std::stable_sort(order.begin(), order.end(), [&top, &hasSecond](int a, int b)
	{
		return hasSecond[(size_t)a] != hasSecond[(size_t)b] ? hasSecond[(size_t)a] > hasSecond[(size_t)b] : top[(size_t)a] < top[(size_t)b];
	});
	made->sheetOfPart.assign(partCount, -1);

	std::vector<char> leftOut(partCount, 0);

	for (int part : order)
	{
		bool taken[kAvPxSheetsMost] = {};

		// (a part all of whose places are first faces lies on the first sheet and takes no other)
		if (!hasOther[(size_t)part])
		{
			made->sheetOfPart[(size_t)part] = 0;
			continue;
		}

		taken[0] = firstFacesFirst;   // (the first sheet is the first faces')

		for (int f : facesOfPart[(size_t)part])
		{
			for (int p : placesOfFace[(size_t)f])
			{
				if (onFirst((size_t)p))
				{
					continue;
				}

				for (int other : placesOverCell[(size_t)places[(size_t)p].cell])
				{
					if (onFirst((size_t)other))
					{
						continue;
					}

					int const theirs = made->partOfFace[(size_t)places[(size_t)other].face];
					int const sheet = theirs == part ? -1 : made->sheetOfPart[(size_t)theirs];

					if (sheet >= 0)
					{
						taken[sheet] = true;
					}
				}
			}
		}

		int sheet = 0;

		while (sheet < mostSheets && taken[sheet])
		{
			sheet++;
		}

		if (sheet >= mostSheets)
		{
			leftOut[(size_t)part] = 1;
			continue;
		}

		made->sheetOfPart[(size_t)part] = sheet;
		made->sheets = std::max(made->sheets, sheet + 1);
	}

	for (size_t cell = 0; cell < placesOverCell.size(); cell++)
	{
		for (int p : placesOverCell[cell])
		{
			int const part = made->partOfFace[(size_t)places[(size_t)p].face];

			made->sheetOfPlace[(size_t)p] = onFirst((size_t)p) ? 0 : made->sheetOfPart[(size_t)part];
			made->placesLeftOut += (leftOut[(size_t)part] && !onFirst((size_t)p)) ? 1 : 0;
		}
	}

	return true;
}

// THE LEVEL'S OWN PLACES KEEP THEIR SHEETS (2026-12-30). A mover (a door, a lift) is made part of the map where it stands, so its top is a floor of its cells.
// Laid with the rest, that floor took sheets from the level's own floors: a room's floor lay on the first sheet with the door open and on the second with it
// shut, though it had not moved, and whatever had named it once (the drawn surface's corners) then read another floor's water. So on a level with movers the
// sheets are given in two steps:
//   1. THE LEVEL ALONE, with no mover in it, by AvPxSheets_Make: every place of it gets its sheet and its part, once, when the level starts (AvPxSheets_Freeze).
//      A cell's place keeps them however the movers stand. The sheet a place lies on then says nothing of the sky: which floor of a cell is its first face
//      under the sky NOW is told apart (water_under_cover.h AvPxUnderCoverFloors sky).
//   2. THE MOVERS' TOPS AFTER THEM (AvPxSheets_NameWithMovers): in each cell, highest first, the lowest sheet past the first that no place of the level alone
//      has there and no other top took. Decided in the cell by the cell alone, so a mover changes no name outside the cells it covers. The first sheet is never
//      theirs, so a level's ground under the sky stays one sheet. A cell whose sheets are all taken has none for a top: left out, and counted.
struct AvPxSheetsNamed
{
	double y = 0.0;   // the place's height (mm, y grows down): no two of a cell lie within kAvPxSheetsSameHeight of each other
	int sheet = -1;   // -1: past the most sheets, on none
	int part = -1;
};

struct AvPxSheetsFrozen
{
	bool made = false;
	int cells = 0;
	int sheets = 0;     // the sheets in use: the level's own, and as many more as a mover's top ever took (it only grows: a sheet more renames nothing)
	int parts = 0;      // the first number that is no part of the level's own: the movers' parts are numbered from it
	std::vector<std::vector<AvPxSheetsNamed> > ofCell;
};

// Keeps what AvPxSheets_Make gave the level alone. False, and nothing kept, for lists that are not each other's
inline bool AvPxSheets_Freeze(int cells, std::vector<AvPxSheetsPlace> const &places, AvPxSheetsMade const &made, AvPxSheetsFrozen *frozen)
{
	if (!frozen)
	{
		return false;
	}

	*frozen = AvPxSheetsFrozen();

	if (cells < 1 || cells > kAvPxSheetsMostCells || made.sheetOfPlace.size() != places.size() || made.sheets < 0 || made.sheets > kAvPxSheetsMost)
	{
		return false;
	}

	std::vector<std::vector<AvPxSheetsNamed> > ofCell((size_t)cells);

	for (size_t p = 0; p < places.size(); p++)
	{
		AvPxSheetsPlace const &place = places[p];

		if (place.cell < 0 || place.cell >= cells || place.face < 0 || (size_t)place.face >= made.partOfFace.size() || IsNaN(place.y) || made.sheetOfPlace[p] >= made.sheets)
		{
			continue;   // (a place AvPxSheets_Make refused)
		}

		AvPxSheetsNamed named;

		named.y = place.y;
		named.sheet = made.sheetOfPlace[p] >= 0 ? made.sheetOfPlace[p] : -1;
		named.part = made.partOfFace[(size_t)place.face];
		ofCell[(size_t)place.cell].push_back(named);
	}

	frozen->made = true;
	frozen->cells = cells;
	frozen->sheets = std::max(made.sheets, 1);   // (the first sheet is the level's, even on one whose every place is a mover's)
	frozen->parts = (int)made.sheetOfPart.size();
	frozen->ofCell.swap(ofCell);
	return true;
}

struct AvPxSheetsWithMovers
{
	std::vector<int> sheetOfPlace;   // -1 for a place on none
	std::vector<int> partOfPlace;
	int sheets = 0;                  // the sheets in use now: never fewer than the frozen ones
	long long tops = 0;              // the movers' places that have a sheet
	long long topsLeftOut = 0;       // the movers' places with no sheet left in their cell
	long long notNamed = 0;          // places of the level that the level alone has not at that cell and height: on no sheet (a floor found only because a mover
	                                 // left the floors over it too little room)
};

// Names the places as they are with the movers where they stand. partOfMoverPlace: one a place, the part of a mover's place, and under 0 for a place of the
// level's own. False, and nothing named, for lists that are not each other's
inline bool AvPxSheets_NameWithMovers(AvPxSheetsFrozen const &frozen, std::vector<AvPxSheetsPlace> const &places, std::vector<int> const &partOfMoverPlace, int mostSheets, AvPxSheetsWithMovers *with)
{
	if (!with)
	{
		return false;
	}

	*with = AvPxSheetsWithMovers();

	if (!frozen.made || frozen.cells < 1 || frozen.ofCell.size() != (size_t)frozen.cells || partOfMoverPlace.size() != places.size() || mostSheets < 1 || mostSheets > kAvPxSheetsMost
		|| frozen.sheets < 1 || frozen.sheets > mostSheets)
	{
		return false;
	}

	std::vector<unsigned> taken((size_t)frozen.cells, 1u);   // a bit a sheet; the first is never a top's
	std::vector<int> tops;

	with->sheetOfPlace.assign(places.size(), -1);
	with->partOfPlace.assign(places.size(), -1);
	with->sheets = frozen.sheets;

	for (size_t c = 0; c < frozen.ofCell.size(); c++)
	{
		for (AvPxSheetsNamed const &named : frozen.ofCell[c])
		{
			taken[c] |= (named.sheet >= 0 && named.sheet < kAvPxSheetsMost) ? 1u << named.sheet : 0u;
		}
	}

	for (size_t p = 0; p < places.size(); p++)
	{
		AvPxSheetsPlace const &place = places[p];

		if (place.cell < 0 || place.cell >= frozen.cells || IsNaN(place.y))
		{
			with->notNamed++;
			continue;
		}

		if (partOfMoverPlace[p] >= 0)
		{
			tops.push_back((int)p);
			continue;
		}

		bool found = false;

		for (AvPxSheetsNamed const &named : frozen.ofCell[(size_t)place.cell])
		{
			if (!found && named.y >= place.y - kAvPxSheetsSameHeight && named.y <= place.y + kAvPxSheetsSameHeight)
			{
				with->sheetOfPlace[p] = named.sheet;
				with->partOfPlace[p] = named.part;
				found = true;
			}
		}

		with->notNamed += found ? 0 : 1;
	}

	// (highest first in a cell; a tie: as the places were given)
	std::stable_sort(tops.begin(), tops.end(), [&places](int a, int b)
	{
		return places[(size_t)a].cell != places[(size_t)b].cell ? places[(size_t)a].cell < places[(size_t)b].cell : places[(size_t)a].y < places[(size_t)b].y;
	});

	for (int p : tops)
	{
		unsigned &here = taken[(size_t)places[(size_t)p].cell];
		int sheet = 1;

		while (sheet < mostSheets && (here & (1u << sheet)) != 0u)
		{
			sheet++;
		}

		if (sheet >= mostSheets)
		{
			with->topsLeftOut++;
			continue;
		}

		here |= 1u << sheet;
		with->sheetOfPlace[(size_t)p] = sheet;
		with->partOfPlace[(size_t)p] = partOfMoverPlace[(size_t)p];
		with->sheets = std::max(with->sheets, sheet + 1);
		with->tops++;
	}

	return true;
}

#endif
