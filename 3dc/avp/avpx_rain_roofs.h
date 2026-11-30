// avpx_rain_roofs.h: WHERE AvPx's RAIN CAN FALL inside each ticked module (avpx_data.h AvPxRainModules): a ROOF MAP made as the level starts,
// so rain stops under a roof. The owner, 2026-11-29 (through Bishop): stock's rain boxes were typed by hand (particle.cpp:3322-3337); "be smarter":
// AvPx works it out at load, and Open Inteng previews it with the same rule. Nothing new is in the level file: the ticks stay AVPXRAIN's 84 bytes.
// Written 2026-11-29 by Melanikus (Drake) for the AvP port, on Melanikus (Frost)'s rain (82a93338).
//
// THE RULE. The module's x, z is cut into square cells (kAvPxRoofCell, 1 m, bigger only for a module too big for kAvPxRoofMostCells). At each
// cell's middle a line is dropped straight down from the module's top (its smallest y: y grows downwards) against the level's own polygons, every
// module's and every still object's, as the alien ways list them (alien_ways_level.h: in the world's numbers, each with which way it faces). The
// FIRST polygon it meets is where a drop over that cell stops:
//   - a polygon facing up (the ground, a roof's top): the drop falls from the top and dies on it. The cell is OPEN when at least
//     kAvPxRoofLeastFall lies between the top and it, so a drop is seen falling;
//   - a polygon facing down (a ceiling, a roof's underside): the line has met it from behind, so the cell is under a roof: COVERED, no drop is
//     born over it, and a drop that drifts in under it dies there;
//   - nothing: the drop falls to the module's bottom, as Frost's box rule had it. The cell is open.
// A wall (facing neither up nor down, as the alien ways' kinds say) stops no falling drop. A drop is born only over an open cell, at a random
// place in it, and dies past the stop of the cell it is over, or out of the module's box.
//
// HOSTILE NUMBERS (Tao 3): the polygons are the alien ways' own list, every corner already checked to be one of its shape's points and within
// 64 km (AlienWays_PlaceCorner); every sum here is in 64 bits or doubles, and a cell's stop is held inside the module's box. The cells of all
// modules together are capped (kAvPxRoofMostCellsAll): past it, a module keeps Frost's box rule, and the log says so.
#pragma once

#include <vector>

struct AlienWaysPolygon;   // alien_ways_map.h

int const kAvPxRoofCell = 1000;               // a cell's side, in world units: 1 m
int const kAvPxRoofMostCells = 1 << 18;       // one module's cells; past this its cells grow, twice as wide each time, until it fits
long long const kAvPxRoofMostCellsAll = 1 << 22;   // every module's cells together (16 MB of stops): past this, a module keeps the box rule
int const kAvPxRoofLeastFall = 1000;          // an open cell's stop is at least this far below the top (1 m), or no drop would be seen

// One module's roof map. cellsX == 0: none was made, and the module rains in its whole box (Frost's box rule)
struct AvPxRoofMap
{
	int cell = kAvPxRoofCell;     // a cell's side
	int cellsX = 0, cellsZ = 0;   // cells across x and along z
	std::vector<int> stop;        // for each cell (z * cellsX + x): the y a drop over it dies at, inside the module's box
	std::vector<int> open;        // the cells a drop may be born over, by their place in stop
};

// The roof map of one box (the module's: x, y, z min and max, y growing downwards) from polygons in the world's numbers. Pure: no game state
void AvPxRoofs_Make(std::vector<AlienWaysPolygon> const &polygons, int const box[6], int cell, AvPxRoofMap *out);

// One map for each of AvPxRainModules, in the same order (made by AvPxRain_BuildRoofs)
extern std::vector<AvPxRoofMap> AvPxRainRoofs;

// At the level's start (game.cpp, right after the alien ways list the level), on the game's thread: a roof map for every raining module, and a
// log line for each (its cells, how many are open, how long it took). A restart makes them again, the same
void AvPxRain_BuildRoofs();
