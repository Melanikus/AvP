// card_pictures.h: WHAT EACH PICTURE THE CARD IS SENT HOLDS, made from the map's lists: for the whole map when a level starts, and for a small piece of it when a
// mover (a door, a lift) changes a few cells. Written 2026-12-30 for the AvP port.
//
// WHY. The build-up hands the card its lists as they are worked out (avpx_weather_buildup.h AvPxBuildUpCard): the cells, the table of neighbours, the widths, the
// lips, the taps, the doors. Some of what the card reads is made from those: where a fall lands (water_under_cover.h AvPxUnderCover_Landings), which floor a cell
// with none copies (AvPxUnderCover_GhostSources) and that floor's ground, and a door's two cells. For a door that moved, making all that again for the whole map cost
// tens of milliseconds in one frame, for a change in a few dozen cells.
//
// HOW. There is ONE way of making them (AvPxCardPictures_Make), and it is given a map. The whole map is one. A PIECE cut out of it is another: its cells, all their
// sheets, with every place's number written as the piece counts them (AvPxCardMap_Cut). What a cell's pictures hold depends only on cells near it, so a piece a
// few cells wider than the change gives, in its middle, exactly what the whole map gives there. The middle alone is sent (AvPxCardPictures_Texels), its places
// named as the whole picture names them.
//   HOW FAR A CHANGE REACHES (kAvPxCardPieceReach): a fall changed at a cell takes a landing at the foot beside it, and with it the room another high place, on the
//   foot's other side, had for its own fall: two cells. HOW MUCH WIDER THE PIECE IS (kAvPxCardPieceBorder): what those two cells hold is itself made from cells two
//   further: four.
//   The parts' sizes, which the ghosts' choice asks (the smaller part copies the larger), are the whole map's as it was when it was sent whole, handed in: a door
//   that opens then changes no ghost far from it, and the piece asks nothing of the rest of the map.
//
// A LEVEL IS INPUT FROM OUTSIDE (card_sent_sound.h). The whole map's lists are made sound together. A piece with a number the level cannot hold, or whose
// cells away from its edge name a place outside it in the table, is no piece: the caller makes the whole map's pictures then, and sends the same cells from those. So
// a hostile level is slow and never wrong. A lip may name a place many cells off (a fall found past closed cells): lips are never counted anew, and keep the
// whole map's numbers in a piece too.
//
// Sums only (no card, no file, nothing of the game): tests/card_pictures_test.cpp holds a piece against the whole map, on maps made at random.

#ifndef CARD_PICTURES_H
#define CARD_PICTURES_H

#include <algorithm>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <vector>

#include "card_sent_sound.h"
#include "card_window.h"        // AvPxCardRect
#include "real_numbers.h"
#include "water_tall.h"
#include "water_under_cover.h"

int const kAvPxCardPieceReach = 2;    // cells past a change whose pictures it can change
int const kAvPxCardPieceBorder = 4;   // cells past a change that a piece holds

typedef std::vector<std::vector<float> > AvPxCardSheets;   // a list a sheet

// THE BUILD-UP'S LISTS, where they lie (nothing is copied here). A list the level has none of is null or empty
struct AvPxCardSource
{
	int cellsX = 0, cellsZ = 0;
	int sheets = 1;                  // the sheets this card steps: the first so many of the level's
	double stepUp = 0.0;             // the pipe's limit, mm
	AvPxSentLevel level;             // what the level can hold (its cells: the map's)
	AvPxCardSheets const *cells = nullptr, *next = nullptr, *width = nullptr, *widthLevel = nullptr, *taps = nullptr;
	std::vector<std::vector<int32_t> > const *parts = nullptr;
	std::vector<float> const *lips = nullptr;   // the first sheet's, or every sheet's one after another
	int lipSheets = 1;
	std::vector<float> const *doors = nullptr, *doorUnder = nullptr;
};

// A MAP TO MAKE THE PICTURES OF: the whole one, or a piece
struct AvPxCardMap
{
	int cellsX = 0, cellsZ = 0, sheets = 1;
	int atX = 0, atZ = 0;            // where its first cell lies on the whole map
	double stepUp = 0.0;
	AvPxSentLists lists;             // the level's every sheet. The table's places are this map's; the lips' are the whole map's
	AvPxCardSheets width, widthLevel, taps;
	std::vector<float> doorUnder;
	std::vector<std::vector<int32_t> > parts;
};

// WHAT THE PICTURES HOLD, a list a sheet the card steps; an empty one: that picture is not made on this level. Places are the map's own numbers, but for the lips'
struct AvPxCardPictures
{
	AvPxCardSheets cells, lips, next, landings, widths, widthsLevel, taps, doors, ghosts;
	long long landingsMade = 0, fallsDropped = 0, groundsOfGhosts = 0;
};

// The numbers a list a sheet has for the cells of a rectangle, put into a list of that rectangle alone. A list that is not the map's size gives none
template <typename T>
inline std::vector<T> AvPxCardMap_Part(T const *from, size_t length, int cellsX, int cellsZ, AvPxCardRect const &w, size_t stride)
{
	std::vector<T> out;

	if (!from || length != (size_t)cellsX * (size_t)cellsZ * stride)
	{
		return out;
	}

	size_t const across = (size_t)(w.x1 - w.x0 + 1) * stride;

	out.reserve(across * (size_t)(w.z1 - w.z0 + 1));

	for (int z = w.z0; z <= w.z1; z++)
	{
		T const *const row = from + ((size_t)z * (size_t)cellsX + (size_t)w.x0) * stride;

		out.insert(out.end(), row, row + across);
	}

	return out;
}

// THE MAP OF A RECTANGLE of the whole one. False, and no map, for a rectangle off the map or turned round, or for lists that are not the map's; and for a piece (a
// rectangle that is not the whole map) that is none by the rules above
inline bool AvPxCardMap_Cut(AvPxCardSource const &from, AvPxCardRect const &w, AvPxCardMap *map)
{
	if (!map)
	{
		return false;
	}

	*map = AvPxCardMap();

	if (!from.cells || !from.lips || from.cellsX < 1 || from.cellsZ < 1 || from.cellsX > 512 || from.cellsZ > 512 || w.x0 < 0 || w.z0 < 0 || w.x1 < w.x0 || w.z1 < w.z0
		|| w.x1 >= from.cellsX || w.z1 >= from.cellsZ)
	{
		return false;
	}

	int const cellsX = from.cellsX, cellsZ = from.cellsZ;
	size_t const count = (size_t)cellsX * (size_t)cellsZ, levelSheets = from.cells->size(), across = (size_t)(w.x1 - w.x0 + 1), down = (size_t)(w.z1 - w.z0 + 1), here = across * down;
	bool const whole = here == count, table = from.next && !from.next->empty();

	if (levelSheets < 1u || levelSheets > (size_t)kAvPxSentMostSheets || from.sheets < 1 || (size_t)from.sheets > levelSheets || from.level.cells != count
		|| (from.lipSheets != 1 && (size_t)from.lipSheets != levelSheets) || from.lips->size() != count * 4u * (size_t)std::max(1, from.lipSheets)
		|| (table && from.next->size() != levelSheets))
	{
		return false;
	}

	map->cellsX = (int)across;
	map->cellsZ = (int)down;
	map->sheets = from.sheets;
	map->atX = w.x0;
	map->atZ = w.z0;
	map->stepUp = from.stepUp;

	auto const part = [&](std::vector<float> const &list, size_t stride) { return AvPxCardMap_Part(list.data(), list.size(), cellsX, cellsZ, w, stride); };

	for (size_t s = 0; s < levelSheets; s++)
	{
		map->lists.cells.push_back(part((*from.cells)[s], 4u));
		map->lists.lips.push_back(s < (size_t)from.lipSheets ? AvPxCardMap_Part(from.lips->data() + s * count * 4u, count * 4u, cellsX, cellsZ, w, 4u) : std::vector<float>(here * 4u, -1.0f));

		if (table)
		{
			map->lists.next.push_back(part((*from.next)[s], 4u));
		}

		if (map->lists.cells[s].size() != here * 4u || (table && map->lists.next[s].size() != here * 4u))
		{
			return false;
		}
	}

	// (the widths, the taps and the parts are looked at where they are read: a list of another size there is no list. A sheet too few is a sheet without)
	for (size_t s = 0; s < levelSheets; s++)
	{
		if (from.width && s < from.width->size()) { map->width.push_back(part((*from.width)[s], 4u)); }
		if (from.widthLevel && s < from.widthLevel->size()) { map->widthLevel.push_back(part((*from.widthLevel)[s], 4u)); }
		if (from.taps && from.taps->size() == levelSheets) { map->taps.push_back(part((*from.taps)[s], 4u)); }
		if (from.parts && s < from.parts->size()) { map->parts.push_back(AvPxCardMap_Part((*from.parts)[s].data(), (*from.parts)[s].size(), cellsX, cellsZ, w, 1u)); }
	}

	// (a door's cell needs the ground under its face named, or two sheets, where that is the second)
	bool const underGiven = from.doorUnder && from.doorUnder->size() == count;

	if (from.sheets > 1 && from.doors && from.doors->size() == count && (underGiven || levelSheets == 2u))
	{
		map->lists.doors = part(*from.doors, 1u);
		map->doorUnder = underGiven ? part(*from.doorUnder, 1u) : std::vector<float>(here, 1.0f);
		map->lists.face = AvPxSent_FirstFaces(map->lists.cells, here);
	}

	if (whole)
	{
		return true;
	}

	// A PIECE: nothing in it that the level can't hold, and its table's places counted as the piece counts them
	AvPxSentRange cellsIn[4], tableIn[4], lipsIn[4];
	AvPxSentRange const doorIn = AvPxSent_DoorRange(from.level.mostDoors);
	std::vector<uint8_t> mark(here, 0);
	long long outside = 0;

	AvPxSent_CellsRanges(from.level.leastY, from.level.mostY, cellsIn);
	AvPxSent_TableRanges(count * levelSheets, from.level.fallsOfTheirOwn, tableIn);
	AvPxSent_LipsRanges(count * levelSheets, from.level.water, lipsIn);

	for (size_t s = 0; s < levelSheets; s++)
	{
		outside += AvPxSent_MarkOutside(map->lists.cells[s].data(), here, 4, cellsIn, mark.data());
		outside += AvPxSent_MarkOutside(map->lists.lips[s].data(), here, 4, lipsIn, mark.data());
		outside += table ? AvPxSent_MarkOutside(map->lists.next[s].data(), here, 4, tableIn, mark.data()) : 0;
	}

	outside += map->lists.doors.empty() ? 0 : AvPxSent_MarkOutside(map->lists.doors.data(), here, 1, &doorIn, mark.data());

	if (outside > 0)
	{
		*map = AvPxCardMap();
		return false;
	}

	for (std::vector<float> &sheet : map->lists.next)
	{
		for (size_t i = 0; i < sheet.size(); i++)
		{
			float &name = sheet[i];

			if (name == -1.0f)
			{
				continue;
			}

			// (whole numbers in their range, looked at just above)
			bool const fall = name < 0.0f;
			size_t const place = (size_t)(fall ? -(name + 2.0f) : name), cell = place % count;
			int const x = (int)(cell % (size_t)cellsX), z = (int)(cell / (size_t)cellsX);

			if (x >= w.x0 && x <= w.x1 && z >= w.z0 && z <= w.z1)
			{
				float const its = (float)((place / count) * here + (size_t)(z - w.z0) * across + (size_t)(x - w.x0));

				name = fall ? -(its + 2.0f) : its;
				continue;
			}

			// (at the piece's edge a way leads out of it, and what is made there is not sent; anywhere else the table names no neighbour, and this is no piece)
			size_t const itsCell = i / 4u;
			int const cx = (int)(itsCell % across) + w.x0, cz = (int)(itsCell / across) + w.z0;

			if ((cx > w.x0 || w.x0 == 0) && (cx < w.x1 || w.x1 == cellsX - 1) && (cz > w.z0 || w.z0 == 0) && (cz < w.z1 || w.z1 == cellsZ - 1))
			{
				*map = AvPxCardMap();
				return false;
			}

			name = -1.0f;
		}
	}

	return true;
}

// THE FLOORS OF A MAP as the ghosts' choice asks for them, of the sheets the card steps
inline AvPxUnderCoverFloors AvPxCardMap_Floors(AvPxCardMap const &map)
{
	size_t const count = (size_t)map.cellsX * (size_t)map.cellsZ, sheets = (size_t)map.sheets;
	AvPxUnderCoverFloors floors;

	floors.sheets = map.sheets;
	floors.has.assign(sheets, std::vector<uint8_t>(count, 0));
	floors.ground.assign(sheets, std::vector<float>(count, 0.0f));
	floors.part.assign(sheets, std::vector<int32_t>(count, -1));   // (no parts known: none is larger than another)
	floors.sky = AvPxSent_FirstFaces(map.lists.cells, count, sheets);

	for (size_t s = 0; s < sheets && s < map.lists.cells.size(); s++)
	{
		if (map.parts.size() >= sheets && map.parts[s].size() == count)
		{
			floors.part[s] = map.parts[s];
		}

		for (size_t c = 0; map.lists.cells[s].size() == count * 4u && c < count; c++)
		{
			floors.has[s][c] = map.lists.cells[s][c * 4u] > 0.5f ? 1 : 0;
			floors.ground[s][c] = map.lists.cells[s][c * 4u + 3u];
		}
	}

	return floors;
}

// THE PICTURES OF A MAP, whole or a piece. partsSeen: the parts of the whole map's floors, one entry a cell, sorted (AvPxUnderCover_PartsSeen); noCells: a sheet
// each, 1 where a place was made no cell (AvPxSent_MakeSound; empty: none was). False, and none made, for a map whose table does not land
inline bool AvPxCardPictures_Make(AvPxCardMap const &map, std::vector<int32_t> const &partsSeen, std::vector<std::vector<uint8_t> > const &noCells, AvPxCardPictures *made)
{
	if (!made)
	{
		return false;
	}

	*made = AvPxCardPictures();

	size_t const count = (size_t)map.cellsX * (size_t)map.cellsZ, sheets = (size_t)map.sheets;

	if (count < 1u || sheets < 1u || map.lists.cells.size() < sheets || map.lists.lips.size() < sheets)
	{
		return false;
	}

	auto const isNoCell = [&](size_t s, size_t c) { return s < noCells.size() && c < noCells[s].size() && noCells[s][c] != 0; };

	made->cells.assign(map.lists.cells.begin(), map.lists.cells.begin() + (ptrdiff_t)sheets);
	made->lips.assign(map.lists.lips.begin(), map.lists.lips.begin() + (ptrdiff_t)sheets);

	if (map.lists.next.empty())
	{
		return true;   // (snow: no table, and nothing that is made from one)
	}

	// THE TABLE AND THE LANDINGS OF ITS FALLS OF THEIR OWN: the landings are made from the table itself, of the sheets this card steps, and a fall with no landing
	// (no room at its foot, or a foot on a sheet this card does not step) is made none in the table first: a high place never sends to a foot that does not add it
	made->next.assign(map.lists.next.begin(), map.lists.next.begin() + (ptrdiff_t)sheets);

	if (!AvPxUnderCover_Landings(map.cellsX, map.cellsZ, &made->next, &made->landings, &made->landingsMade, &made->fallsDropped))
	{
		*made = AvPxCardPictures();
		return false;
	}

	// THE WAYS' WIDTHS, laid as the table (with none given, or lists that are not the table's size, every way of the table sent has its whole side), and THE WAYS'
	// WIDTHS WITH NO MOVER, over the same ways, only when there is a list for every sheet of the table (one that is not the table's size takes that sheet's widths)
	bool const given = map.width.size() >= sheets, levelGiven = map.widthLevel.size() >= sheets;

	for (size_t s = 0; s < sheets; s++)
	{
		std::vector<float> const &table = made->next[s];
		std::vector<float> now(table.size(), 0.0f), level(table.size(), 0.0f);
		bool const fits = given && map.width[s].size() == table.size(), levelFits = levelGiven && map.widthLevel[s].size() == table.size();

		for (size_t i = 0; i < table.size(); i++)
		{
			bool const aWay = table[i] >= -0.5f || table[i] <= -1.5f;   // (the table as it is sent: a fall made none above has no way)

			now[i] = !aWay ? 0.0f : (fits ? map.width[s][i] : 1.0f);
			level[i] = !aWay ? 0.0f : (levelFits ? map.widthLevel[s][i] : now[i]);
		}

		made->widths.push_back(now);

		if (levelGiven)
		{
			made->widthsLevel.push_back(level);
		}
	}

	// THE WATER SOURCES AND DRAINS (water_taps.h), as they are given
	if (map.taps.size() >= sheets)
	{
		made->taps.assign(map.taps.begin(), map.taps.begin() + (ptrdiff_t)sheets);
	}

	// THE DOORS' CELLS: each of a door's two cells has the other's place and which of the two it is (snowCardDoors.psh): the face, on the sheet of the cell's first face,
	// gives; the ground under it takes. Every other cell is no door's: no door, no other cell, neither of the two
	if (sheets > 1u && !map.lists.doors.empty() && map.lists.face.size() == count && map.doorUnder.size() == count)
	{
		AvPxSentRange const underIn = { 0.0f, (float)(sheets - 1u), true };   // the sheet under a face: one this card steps, and never the face's own

		made->doors.assign(sheets, std::vector<float>(count * 4u, 0.0f));

		for (size_t s = 0; s < sheets; s++)
		{
			for (size_t c = 0; c < count; c++)
			{
				made->doors[s][c * 4u + 1u] = -1.0f;
			}
		}

		for (size_t c = 0; c < count; c++)
		{
			// (a door the game keeps, by the lists' own look; the sheet under its face a real one; and neither of its two places made no cell)
			if (!(map.lists.doors[c] >= 0.5f) || map.lists.face[c] < 0 || !AvPxSent_InRange(map.doorUnder[c], underIn))
			{
				continue;
			}

			size_t const under = (size_t)map.doorUnder[c], face = (size_t)map.lists.face[c];

			if (face >= sheets || under == face || isNoCell(face, c) || isNoCell(under, c))
			{
				continue;
			}

			made->doors[face][c * 4u + 0u] = made->doors[under][c * 4u + 0u] = map.lists.doors[c];
			made->doors[face][c * 4u + 1u] = (float)(under * count + c);
			made->doors[under][c * 4u + 1u] = (float)(face * count + c);
			made->doors[face][c * 4u + 2u] = 1.0f;       // the face: it gives
			made->doors[under][c * 4u + 2u] = 2.0f;      // the ground under it: it takes
		}
	}

	// THE GHOSTS' SOURCES, from the sheets' floors and the table (with one sheet there are none), and A GHOST'S GROUND IS ITS SOURCE'S
	AvPxUnderCoverFloors const floors = AvPxCardMap_Floors(map);
	std::vector<int32_t> partners(count * sheets * 4u, kAvPxUnderCoverNone), sources;

	made->ghosts.assign(sheets, std::vector<float>(count, -1.0f));

	for (size_t s = 0; s < sheets; s++)
	{
		for (size_t i = 0; i < count * 4u; i++)
		{
			float const partner = made->next[s][i];

			// (a partner only: a fall of its own, none, or a number that is no place of these sheets is none here)
			partners[s * count * 4u + i] = (partner >= 0.0f && partner < (float)(count * sheets)) ? (int32_t)partner : kAvPxUnderCoverNone;
		}
	}

	// (the limit is the pipe's: a source within it is taken before one past it; and held to at least a millimetre, so a level with none still has sources)
	if (AvPxUnderCover_GhostSources(map.cellsX, map.cellsZ, floors, partners, std::max(1.0, map.stepUp), &sources, nullptr, &partsSeen) && sources.size() == count * sheets)
	{
		for (size_t i = 0; i < sources.size(); i++)
		{
			// (a cell sent as no cell copies nobody: it is no ghost, and keeps no other cell's ground below)
			sources[i] = isNoCell(i / count, i % count) ? kAvPxUnderCoverNone : sources[i];
			made->ghosts[i / count][i % count] = (float)sources[i];
		}

		if (sheets > 1u)
		{
			AvPxUnderCover_GhostGrounds(count, sources, &made->cells, &made->groundsOfGhosts);
		}
	}

	return true;
}

// THE TEXELS OF A RECTANGLE OF ONE PICTURE (inner: cells of the WHOLE map, inside this one), as the whole picture holds them: sheet by sheet, row by row, a number that
// may not be sent laid as no cell, and the places named as the whole map's texels are (water_tall.h). names: which of a cell's numbers are places; wholePlaces:
// they are the whole map's numbers already (the lips'); fallsToo: the table's. False, and out empty, for a rectangle outside the map or a picture not its size
inline bool AvPxCardPictures_Texels(AvPxCardMap const &map, AvPxCardSheets const &picture, int wholeX, int wholeZ, size_t numbersACell, unsigned names, bool wholePlaces, bool fallsToo,
	float const *noCell, AvPxCardRect const &inner, std::vector<float> *out, long long *laid)
{
	if (!out)
	{
		return false;
	}

	out->clear();

	size_t const count = (size_t)map.cellsX * (size_t)map.cellsZ;

	if (numbersACell < 1u || numbersACell > 4u || !noCell || !AvPxTall_Fits(wholeX, wholeZ, map.sheets) || picture.size() != (size_t)map.sheets || inner.x0 < map.atX || inner.z0 < map.atZ
		|| inner.x1 < inner.x0 || inner.z1 < inner.z0 || inner.x1 >= map.atX + map.cellsX || inner.z1 >= map.atZ + map.cellsZ || map.atX + map.cellsX > wholeX || map.atZ + map.cellsZ > wholeZ)
	{
		return false;
	}

	for (std::vector<float> const &sheet : picture)
	{
		if (sheet.size() != count * numbersACell)
		{
			out->clear();
			return false;
		}

		for (int z = inner.z0; z <= inner.z1; z++)
		{
			float const *const row = sheet.data() + ((size_t)(z - map.atZ) * (size_t)map.cellsX + (size_t)(inner.x0 - map.atX)) * numbersACell;

			out->insert(out->end(), row, row + (size_t)(inner.x1 - inner.x0 + 1) * numbersACell);
		}
	}

	long long const laidHere = AvPxSent_LayNoCell(out->data(), out->size() / numbersACell, (int)numbersACell, noCell, nullptr);

	if (laid)
	{
		*laid += laidHere;
	}

	if (names == 0u)
	{
		return true;
	}

	// (a piece's places as the whole map counts them; a number that is no place of the piece becomes no place of the map, and none by the naming)
	if (!wholePlaces && (map.cellsX != wholeX || map.cellsZ != wholeZ))
	{
		float const places = (float)(count * (size_t)map.sheets);
		size_t const wholeCount = (size_t)wholeX * (size_t)wholeZ;

		for (size_t i = 0; i < out->size(); i++)
		{
			float &number = (*out)[i];

			if (!((names >> (i % numbersACell)) & 1u))
			{
				continue;
			}

			bool const fall = fallsToo && number <= -2.0f;
			float const its = fall ? -(number + 2.0f) : number;

			if (!(its >= 0.0f && its < places))
			{
				number = -1.0f;
				continue;
			}

			size_t const place = (size_t)its, cell = place % count;
			size_t const x = cell % (size_t)map.cellsX + (size_t)map.atX, z = cell / (size_t)map.cellsX + (size_t)map.atZ;
			float const wholePlace = (float)((place / count) * wholeCount + z * (size_t)wholeX + x);

			number = fall ? -(wholePlace + 2.0f) : wholePlace;
		}
	}

	if (!AvPxTall_NameThePlaces(wholeX, wholeZ, map.sheets, numbersACell, names, out, fallsToo))
	{
		out->clear();
		return false;
	}

	return true;
}

// RECTANGLES THAT COME NEAR EACH OTHER JOINED INTO ONE (nearer than `reach` cells between them, by both of its ways): their pieces would hold the same cells twice.
// What is left is far enough apart that no cell is in two pieces' middles
inline void AvPxCardRects_Join(std::vector<AvPxCardRect> *rects, int reach)
{
	for (bool again = rects != nullptr; again;)
	{
		again = false;

		for (size_t a = 0; a < rects->size() && !again; a++)
		{
			for (size_t b = a + 1u; b < rects->size() && !again; b++)
			{
				AvPxCardRect &p = (*rects)[a];
				AvPxCardRect const q = (*rects)[b];

				if (q.x0 > p.x1 + reach || p.x0 > q.x1 + reach || q.z0 > p.z1 + reach || p.z0 > q.z1 + reach)
				{
					continue;
				}

				p.x0 = std::min(p.x0, q.x0);
				p.z0 = std::min(p.z0, q.z0);
				p.x1 = std::max(p.x1, q.x1);
				p.z1 = std::max(p.z1, q.z1);
				rects->erase(rects->begin() + (ptrdiff_t)b);
				again = true;
			}
		}
	}
}

// A rectangle so many cells wider each way, held to the map
inline AvPxCardRect AvPxCardRect_Wider(AvPxCardRect const &r, int by, int cellsX, int cellsZ)
{
	AvPxCardRect out;

	out.x0 = std::max(0, r.x0 - by);
	out.z0 = std::max(0, r.z0 - by);
	out.x1 = std::min(cellsX - 1, r.x1 + by);
	out.z1 = std::min(cellsZ - 1, r.z1 + by);
	return out;
}

#endif
