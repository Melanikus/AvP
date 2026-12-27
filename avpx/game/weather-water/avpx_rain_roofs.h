// avpx_rain_roofs.h: WHERE AvPx's RAIN CAN FALL inside each ticked module (avpx_data.h AvPxRainModules): a ROOF MAP made as the level starts,
// so rain stops under a roof. The owner, 2026-11-29 (through Bishop): stock's rain boxes were typed by hand (particle.cpp:3322-3337); "be smarter":
// AvPx works it out at load, and Open Inteng previews it with the same rule. Nothing new is in the level file: the ticks stay AVPXRAIN's 84 bytes.
// Written 2026-11-29 by Melanikus (Drake) for the AvP port, on Melanikus (Frost)'s rain (82a93338). The rule is this file and avpx_rain_roofs.cpp, with
// no game state (tests/avpx_rain_roofs_test checks it on worlds worked out by hand); the level's part is avpx_rain_roofs_level.cpp.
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
// A wall (facing neither up nor down, as the alien ways' kinds say) stops no falling drop. Two faces met at one height (a slab's top and bottom) are
// taken as the one facing up, whichever the list gives first: a drop from above lands on a slab's top. A polygon a little above the top (2 units:
// one lying on it) counts as at the top. A drop is born only over an open cell, at a random place in it, and dies past the stop of the cell it is
// over, or out of the module's box.
//
// HOSTILE NUMBERS (Tao 3). The rule takes any list, so it holds its own: a polygon of fewer than 3 or more than kAlienWaysMostCorners corners is
// passed over (its record holds 8, and nothing past them is read); a box with no width, depth or height, or with a place past kAvPxRoofFarthest
// (AvPx's own bound on a place, its readers' kFarthest), and a cell of no size, make no map; every sum is in 64 bits or doubles, and a stop is held
// inside the box. The cells of one module are capped (kAvPxRoofMostCells: its cells grow), and of every module together (kAvPxRoofMostCellsAll:
// past it a module keeps the box rule, AvPxRoofs_MakeAll).
#pragma once

#include <vector>

struct AlienWaysPolygon;   // alien_ways_map.h

int const kAvPxRoofCell = 1000;               // a cell's side, in world units: 1 m
int const kAvPxRoofMostCells = 1 << 18;       // one module's cells; past this its cells grow, twice as wide each time, until it fits
long long const kAvPxRoofMostCellsAll = 1 << 22;   // every module's cells together (16 MB of stops): past this, a module keeps the box rule
int const kAvPxRoofLeastFall = 1000;          // an open cell's stop is at least this far below the top (1 m), or no drop would be seen
int const kAvPxRoofFarthest = 1 << 24;        // the farthest a box's number may be from the world's middle (AvPx's readers' kFarthest)
int const kAvPxRoofMostSky = 64000;           // the line starts at most this far above a box's top (64 m), however high the level's sky (Frost)

// WHERE A CELL'S DROP LANDS, for its module (FROM THE SKY, the owner's pick 2026-11-30: "Fall from the sky height"; Frost's design)
signed char const kAvPxRoofLandsInside = 0;   // on a face up inside the module's box (from 2 units above its top to its bottom)
signed char const kAvPxRoofLandsAbove = 1;    // on a face up ABOVE the box's top: a roof over the module's column, outside its box (a hut's, say)
signed char const kAvPxRoofLandsBottom = 2;   // on nothing: it falls to the box's bottom, inside the box

// One module's roof map. cellsX == 0: none was made, and the module rains in its whole box (Frost's box rule)
struct AvPxRoofMap
{
	int cell = kAvPxRoofCell;     // a cell's side
	int cellsX = 0, cellsZ = 0;   // cells across x and along z
	std::vector<int> stop;        // for each cell (z * cellsX + x): the y a drop over it dies at, from the line's start (the sky) to the box's bottom
	std::vector<int> open;        // the cells a drop may be born over, by their place in stop, in that order
	std::vector<signed char> lands;   // for each cell: where its drop lands for this module, kAvPxRoofLandsInside, Above or Bottom
	// THE DOORS (the owner, 2026-11-30; Dietrich's avpx_rain_doors.h): for each cell, the first moving face of a door, at its SHUT place, that a line
	// straight down meets above the cell's stop: its y, and its door (the alien ways listing's door number, its place in the list of doors plus 1).
	// doorSlot 0: no door over the cell (doorStop is then 0 and means nothing). The stop above is the level with every door open
	std::vector<int> doorStop;
	std::vector<int> doorSlot;
};

// The roof map of one box (the module's: x, y, z min, then x, y, z max; y growing downwards) from polygons in the world's numbers. Pure: no game
// state. With a box or a cell it refuses (above), *out is no map
void AvPxRoofs_Make(std::vector<AlienWaysPolygon> const &polygons, int const box[6], int cell, AvPxRoofMap *out);

// FROM THE SKY (the owner's pick, 2026-11-30): the same, with each cell's line starting at skyY (y grows down) instead of the box's top, held to
// at most kAvPxRoofMostSky above the top and never below it. Faces above the top count, so a real ceiling over the box covers it, and a stop may
// lie above the top (lands says so). Faces the game never draws (AlienWaysPolygon::invisible: a lid) are passed by. The 6-number form starts at the top
void AvPxRoofs_Make(std::vector<AlienWaysPolygon> const &polygons, int const box[6], int skyY, int cell, AvPxRoofMap *out);

// WITH THE DOORS: the same from the sky, and each cell's doorStop / doorSlot from doorFaces: the doors' moving faces at their SHUT places, each with its
// door number (AlienWaysPolygon::door). With no list (nullptr) every cell has no door
void AvPxRoofs_Make(std::vector<AlienWaysPolygon> const &polygons, std::vector<AlienWaysPolygon> const *doorFaces, int const box[6], int skyY, int cell,
	AvPxRoofMap *out);

// Every module's map, in the boxes' order (each box 6 numbers, or 7 with its sky y last): each made as AvPxRoofs_Make makes it, until the cells of the
// maps made would pass mostCellsAll; that module, and only it, gets no map (it rains in its whole box), and the ones after it are still made if they
// fit. kept, if given, says which got one. doorFaces, if given, go to every module's map (AvPxRoofs_Make WITH THE DOORS)
void AvPxRoofs_MakeAll(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &boxes, int cell, long long mostCellsAll,
	std::vector<AvPxRoofMap> *maps, std::vector<bool> *kept = nullptr, std::vector<AlienWaysPolygon> const *doorFaces = nullptr);

// What a map says, for the log: its cells, the open ones, the shut ones (under a roof, or under 1 m to fall), and the open ones whose drops land
// more than kAvPxRoofLeastFall above the box's bottom (on a roof's top or a ledge, not the module's floor)
struct AvPxRoofCounts
{
	long long cells = 0, open = 0, shut = 0, raised = 0, above = 0;   // above: open cells whose drop lands above the box's top
};

AvPxRoofCounts AvPxRoofs_Count(AvPxRoofMap const &map, int const box[6]);

// One map for each of AvPxRainModules, in the same order (made by AvPxRain_BuildRoofs)
extern std::vector<AvPxRoofMap> AvPxRainRoofs;

// THE LEVEL'S SKY, as AvPxRain_BuildRoofs works it out: the highest module top of the scene (the smallest y: y grows down), the infinite module left
// out. Every raining module's lines start there (at most kAvPxRoofMostSky above its own top), and so do the rain's drops (Frost's RainWorld_Make).
// AvPxRainSkyKnown is false when none was worked out (no roof maps)
extern long long AvPxRainSky;
extern bool AvPxRainSkyKnown;

// At the level's start (game.cpp, right after the alien ways list the level), on the game's thread: a roof map for every raining module, and a
// log line for each (its cells, how many are open, how many of those land on something raised, how many are shut). A restart makes them again, the same
void AvPxRain_BuildRoofs();

// THE DOORS COUNTED, A DEVELOPER'S MEASURE (added 2026-12-27 for the AvP port): whether two programs that load one level (the game, and the level editor,
// which runs the game's own loader and StartGame) hold the same doors, shut the same way, and the same level as the sky sees it. Asked by -dev
// -renderdoorcount in the game and by the editor's own switch; StartGame (game.cpp) tells it right after AvPxRain_BuildRoofs. One log line a door: its
// module's number, whether its morph control is there, its open and shut shapes' numbers, how many of its faces move, and a sum of its shut polygons'
// corners in their order; then one line for the level: its doors, the polygons of the level with its doors shut (AvPxSkyLevelPolygons) and a sum of all
// their corners and door numbers (in their order, and in any order), its real modules' boxes and their sum, the raining modules (and how many a record named), and the sky's height.
// Two programs whose lines are the same hold the same doors shut the same way. It reads only; it changes nothing
bool &AvPxRainDoors_CountAsked();
// THE LIST AS WELL, a developer's measure for when two counts differ (added 2026-12-27 for the AvP port): after the level's line, one log line for each polygon of the level
// as the sky sees it, in the order the sums take them: its door number and its corners. Asked by -dev -renderdoorlist in the game (which asks for the count too) and
// by the editor's own switch. It reads only; it changes nothing
bool &AvPxRainDoors_ListAsked();
void AvPxRainDoors_TellCounts();
