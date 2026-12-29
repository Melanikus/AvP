// water_map_side.h: HOW WIDE A LEVEL'S ONE MAP OF WATER AND SNOW MAY BE, in cells a side. Added 2026-12-28 for the AvP port.
//
// THE CAPACITY, kAvPxMapMostCellsAside: the most cells a side anything in the water's and the snow's code is made for: the card's lists, the view, the cut,
// the tall picture (water_tall.h) and the corner table. One number, here; those files name it. Nothing is sized by it: it only bounds what is taken, and the
// names a place has on the card count across by a power of two at least as large (water_tall.h kAvPxTallNameAcross), so an x never reaches the next row.
// THE SIDE A MAP IS TAKEN WITH, AvPxMap_CellsAsideAllowed(): 512, the default game's, or the capacity behind the developer word -dev -rendermapwide
// (winmain.cpp). EVERY test that refuses a map for its side asks this, never the capacity: the tests are independent (the card's lists, the view, the cut's
// two splits, the second sheet, the tall picture, the corner table), so without the word no map past 512 a side is taken anywhere, exactly as before the
// capacity was raised. With the word, the stock levels whose maps are wider get their water on the card, so what that costs (the card's memory, the ground's
// corners, the time a frame) can be measured. The map's cells stay held by their own bound, 2^21 (avpx_weather_buildup.h kAvPxBuildUpMostCells), so a map
// at the most across is shorter along.
#pragma once

#include <algorithm>
#include <vector>

int const kAvPxMapMostCellsAside = 2048;     // the capacity (above)
int const kAvPxMapDefaultCellsAside = 512;   // the side the default game takes a map with

// whether the developer word asked for the wider maps: set once, at the start, by winmain.cpp, and false otherwise
inline bool &AvPxMapWide_Asked()
{
	static bool asked = false;

	return asked;
}

// the most cells a side a level's map is taken with: 512, or the capacity with the word
inline int AvPxMap_CellsAsideAllowed()
{
	return AvPxMapWide_Asked() ? kAvPxMapMostCellsAside : kAvPxMapDefaultCellsAside;
}

// THE MAP OVER ITS FLOORS (with the word, water_map.cpp MakeTheMap). A level's weathered modules can make a box that is mostly sky (one stock level: 6,690
// open cells in 665 x 819), and the map need only hold the cells that can hold water. A face's box, in world units, x and z from low to high:
struct AvPxFaceBox
{
	long long lowX = 0, lowZ = 0, highX = 0, highZ = 0;
};

// a map's cells, of its own grid, from x0, z0 to x1, z1 inclusive; none when x1 < x0
struct AvPxMapCells
{
	long long x0 = 0, z0 = 0, x1 = -1, z1 = -1;
};

// THE BOX OVER THE FLOORS, in the cells of today's map (its origin, its cell, cellsX by cellsZ): the floor faces' box, grown by every wall face that comes within
// one cell of it, taken whole (a wall's corners read the map's picture: off its edge they would read the edge cell's; a steep face the sky's line lands on is a
// wall by its kind); then a cell's margin on each side; held to today's map. THE GRID IS TODAY'S: the cells are today's cells, so a map made over them keeps
// every cell's place in the world. None for a cell under 1, no map, or floors wholly outside it. *wallsTaken: how many walls grew it
inline AvPxMapCells AvPxMap_OverTheFloors(AvPxFaceBox const &floors, std::vector<AvPxFaceBox> const &walls, long long originX, long long originZ, long long cell,
	long long cellsX, long long cellsZ, long long *wallsTaken)
{
	AvPxMapCells cells;
	AvPxFaceBox grown = floors;

	*wallsTaken = 0;

	if (cell < 1 || cellsX < 1 || cellsZ < 1 || floors.highX < floors.lowX || floors.highZ < floors.lowZ)
	{
		return cells;
	}

	for (AvPxFaceBox const &w : walls)
	{
		if (w.highX < floors.lowX - cell || w.lowX > floors.highX + cell || w.highZ < floors.lowZ - cell || w.lowZ > floors.highZ + cell)
		{
			continue;
		}

		grown.lowX = (std::min)(grown.lowX, w.lowX);
		grown.lowZ = (std::min)(grown.lowZ, w.lowZ);
		grown.highX = (std::max)(grown.highX, w.highX);
		grown.highZ = (std::max)(grown.highZ, w.highZ);
		(*wallsTaken)++;
	}

	// (a place's cell, rounded down: a place before the origin is in a cell under 0)
	auto const cellOf = [cell](long long place, long long origin) -> long long
	{
		long long const d = place - origin;

		return d >= 0 ? d / cell : -((-d + cell - 1) / cell);
	};

	cells.x0 = (std::max)(0LL, cellOf(grown.lowX, originX) - 1);
	cells.z0 = (std::max)(0LL, cellOf(grown.lowZ, originZ) - 1);
	cells.x1 = (std::min)(cellsX - 1, cellOf(grown.highX, originX) + 1);
	cells.z1 = (std::min)(cellsZ - 1, cellOf(grown.highZ, originZ) + 1);

	if (cells.x1 < cells.x0 || cells.z1 < cells.z0)
	{
		cells = AvPxMapCells();
	}

	return cells;
}
