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
