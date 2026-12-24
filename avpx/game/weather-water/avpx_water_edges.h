// avpx_water_edges.h: where AvPx's water meets the level, worked out as the level starts, for each water surface (avpx_data.h AvPxWaterSurface).
//
// WHAT IT IS FOR. Water that ignored the level would have its waves run up to every wall and its rings pass through them, and look the same in a
// sealed room and in the open. Each water surface therefore learns three things from the level's polygons:
//   (a) THE WALL CUT: the lines where the level's polygons cross the still water, each with its polygon's plane; and, for any place on the
//       surface, the nearest of those lines within reach: how far it is, on which side of it the place lies, and how its wall leans;
//   (b) THE CALM: the water's own roof map, made by the rain's rule (avpx_rain_roofs.h), so that the wind's waves can fade to nothing under a roof;
//   (c) THE ROOMS: the surface's drawn corners joined into rooms. Two corners next to each other are in one room unless a wall line runs between
//       them, so a ring on the water can stop at a wall.
// This file names them and the limits that keep the work bounded. It is pure code with no game state, so the game (avpx_water_edges_level.cpp) and
// the level editor can run the same rule, and tests/avpx_water_edges_test checks it on worlds worked out by hand. Nothing here is stored in the
// level file: it is made again from the level's polygons each time. READ FIRST: (a), (b) and (c) below, then the functions at the end.
//
// THE NUMBERS are the world's, in units (a unit is a millimetre), with y growing DOWNWARDS, as the alien ways list the polygons (alien_ways_map.h).
// "Above the water" is a smaller y.
//
// (a) THE WALL CUT. A polygon is cut when at least one of its corners is above the still water and the water's plane crosses it along a line of
// some length (one that only touches the water at a corner, or lies flat on it, gives none). The line is where the polygon meets the still water.
// Its plane's facing is worked out from its corners (Newell's sums, as AlienWays_HowMuchItFacesUp does), and turned round when the facing the
// level stores points the other way. The water a wall faces is its open water: a place on that side of the line is at a distance above 0, a place
// behind the wall below 0.
//   A wall that leans has a RUN PER RISE: as the water rises by h units, the line where it meets the wall moves by h times the run per rise
//   towards the open water. So a place's distance to the meeting line, with the water risen by h, is its distance at the still water less h times
//   the run per rise. A wall standing straight up has 0; a beach (a slope facing up, the open water at its foot) has less than 0, as the rising
//   water climbs it away from the open water; a wall leaning out over the water has more than 0.
//   The lines go into a grid of buckets over the rectangle and the reach around it, each line into every bucket within kAvPxWaterEdgeReach of it,
//   so the nearest line to a place is found among its own bucket's lines only.
//   Every polygon counts, whichever module or still object it is part of: a door as the level holds it (open), and one the game never draws (a
//   lid, an invisible wall): its line is marked so (invisible), for whoever uses the lines to choose.
//
// (b) THE CALM. The water's own roof map: AvPxRoofs_Make over the surface's rectangle, its lines dropped from the level's sky down to
// kAvPxWaterAboveStill above the still water, so the water's own floor is never met. A cell whose line meets nothing is OPEN to the sky (1); one
// whose line meets a face down (a ceiling) or a face up above the water (a bridge, a ledge, a roof's top) is COVERED (0). Walls stop nothing, and
// faces the game never draws are passed by, as for the rain. AvPxWaterCalm_At reads it at any place, mixed from the four cells around it. With
// no map (the rectangle couldn't be cut into cells), every place is open: the water is as it was without a calm.
//   THE BAND: from open to covered the calm changes over kAvPxWaterCalmBand (16 m), half on each side of a roof's edge, so
//   the wind's waves die away as they run in under a roof and do not stop at a line. Each cell's calm comes from how far its middle is from
//   the nearest cell of the other kind, going round the walls: the way from cell to cell (to a cell beside it, 1 cell; across a corner, 1.4,
//   counted as 7/5) never crosses a line of the cut that the game draws (a wall, a door as the level holds it, never a lid nobody sees). So
//   the water behind a wall is not calmed by a roof on the wall's other side. That distance less half a cell is about how far the middle is
//   from the edge between the two kinds: s, above 0 for an open cell and below 0 for a covered one. The calm is then the smooth step
//   3t^2 - 2t^3 of t = (s + kAvPxWaterCalmBand / 2) / kAvPxWaterCalmBand, held from 0 to 1: a cell beside the edge is about half calm, and
//   one 8 m or more from it, or with no cell of the other kind within that way, is wholly open or wholly covered. A wide surface's cells are
//   wider than a metre (the roof map's), and the band is still 16 m. The doors' faces where they stand shut are not lines for the band:
//   they cover the water under them (below), and the band runs on through the doorway as the wind would when the door opens.
//   THE OLD RULE, when there is no cut to go round (none given, or the cut couldn't be made), or the band's work would pass
//   kAvPxWaterRoomMostTests (the band counts its own: links tested against lines, 8 for each cell it settles): each cell is averaged with
//   the eight around it and eased by the same smooth step, so the calm changes over a cell or two, as it did before the band.
//   THE DOORS, COUNTED SHUT: a door's moving faces where they stand when it is shut cover the water under them, as a roof does,
//   when they are given (the game gives them): a cell whose line meets one above the water is covered too (the rain's doorStop, avpx_rain_roofs.h).
//   It is static: the calm is made once, as the level starts, and a door that opens nearly always stands shut (one that opens as you come near).
//   So the water under a shut hatch reads covered whether the hatch stands open or not. Its faces where they stand open are the level's own
//   polygons, and cover what is under them as every polygon does.
//
// (c) THE ROOMS. The corners are the surface's drawn corners: every `square` units from the rectangle's first corner, the last ones on its far
// edges, as the card draws them (avpx_water_card.h TileAt). Each corner is joined to the corners next to it across x and along z, unless one of
// the cut's lines crosses the link between them. The links are tested as if every corner lay a hair past its place (1/1024 of a unit across x,
// 1/2048 along z: far less than any wall's thickness), so no corner lies exactly on a line and no link runs exactly through a line's end: a line
// made of several polygons, or two lines meeting at a pillar's corner on a row of corners, leaves no gap, and a corner on a line goes with the side
// the hair puts it on (+x, +z), so a pillar's corner lying on the corners' rows and columns does not leak).
// Joined corners are one room, numbered from 1 in the order of their first corner (z, then x). Past kAvPxWaterMostRooms rooms, every corner in a
// room is room 0: the rings aren't cut by rooms there, and the counts say so.
// A corner WALLED IN (its four links to the corners beside it all there, and all shut by lines: inside a wall, a crate, a pillar) is in no room
// (kAvPxWaterRoomOutside), as water in no module is, past the cap too: nobody sees that water, and it costs no room (counting each as a room of
// its own would run a big level out of rooms). A corner joined to none for any other reason (a neighbour in no module, or the
// grid's edge beside it: a module smaller than the corners' spacing) is a room of its own, as before: that water can be seen.
//   Three more things cut the rooms, each only when it is asked for (AvPxWaterRoomCuts; the game asks for all three):
//   - THE DOORS, COUNTED SHUT: each door's moving faces where they stand when it is shut, met with the still water as a wall is (doorLines),
//     shut the links they cross, as the walls' lines do. The doors' faces where they stand open (the level's own polygons) shut theirs too. So
//     the rooms are the same whether a door is open or shut: a ring stops at a door's place either way.
//   - THE MODULES: a corner in none of the surface's modules' boxes (seen from above, their edges counted in) is in no room: kAvPxWaterRoomOutside.
//     That is water nobody can stand by (outside the level, inside the solid between two modules); it is joined to nothing, and costs no room.
//   - THE GAPS: a way between walls narrower than the gap splits its room in two, at the gap: a doorway, a hatch, a slit between two walls. A
//     corner nearer than half the gap to a line (a wall's or a shut door's) is NARROW. The other corners are flooded into rooms first, each step
//     joining two of them only; so two wide places that only meet through narrow corners stay two rooms. Then each narrow corner joins the room
//     it is fewest steps from (through the links that are open), the rooms growing a step at a time from all their wide corners at once, taken
//     in the corners' order so a tie goes the same way each time; so a doorway in a thin wall splits its rooms at the wall, and a narrow passage
//     between two rooms at its middle. The rooms are then numbered again in the order of their first corners. A room made of narrow corners
//     only (a passage on its own, a pocket inside a solid) is flooded as it was, a room of its own. A pillar near a wall leaves one room: the
//     wide water round its other side still joins the two sides.
//
// THE TILES (for the card's per-corner stream, the wind's sea: which tiles of 127 x 127 squares need a buffer of their own). Each helper answers
// for every place of a rectangle, its edges counted in (x0..x1, z0..z1), and is never wrong in the "all the same" direction: where it can't be
// sure, it answers "they differ" (or "a line is near"), which only costs memory.
//
// HOSTILE NUMBERS (Tao 3). The polygons are the level's, so the rule holds its own, as the rain's does: a polygon of fewer than 3 or more than
// kAlienWaysMostCorners corners, or with a corner past kAvPxRoofFarthest, is passed over and counted (nothing past its corners is read). A
// rectangle with no width or depth, a place past kAvPxRoofFarthest, or a square of 0 or less makes nothing. Every count is capped: the lines
// (kAvPxWaterEdgeMostLines), the buckets and their lists (they grow until they fit), the corners of the rooms (their spacing grows until they fit),
// the work of making the rooms (kAvPxWaterRoomMostTests: links tested, corners looked at for the modules and the gaps; past it, no rooms), the
// calm's band's own work (the same cap; past it, the old rule), the gap (0 to kAvPxWaterRoomMostGap), and the rooms themselves. Every place
// in a list is checked before it is read, and sums of places are made in 64 bits or doubles.
#pragma once

#include <vector>

#include "avpx_rain_roofs.h"

struct AlienWaysPolygon;   // alien_ways_map.h

int const kAvPxWaterEdgeReach = 4000;              // units: how far around the rectangle a wall is cut, and how far a place looks for its nearest line
int const kAvPxWaterEdgeBucket = 1000;             // units: a bucket's side, at first (it grows until the buckets fit their caps)
int const kAvPxWaterEdgeMostLines = 1 << 16;       // lines cut from one surface; the polygons past this are left out, and counted
int const kAvPxWaterEdgeMostBuckets = 1 << 20;     // buckets of one surface
int const kAvPxWaterEdgeMostListed = 1 << 22;      // lines listed in the buckets of one surface, all together
double const kAvPxWaterEdgeMostRun = 16.0;         // a run per rise is held from -16 to 16 (a slope of about 3.6 degrees from flat)
int const kAvPxWaterAboveStill = 2;                // units: the calm's lines stop this far above the still water
int const kAvPxWaterRoomMostCorners = 1 << 22;     // corners of one surface's rooms (4 MB of room numbers alone)
long long const kAvPxWaterRoomMostTests = 1 << 26; // the work of making one surface's rooms: links tested, corners looked at
int const kAvPxWaterMostRooms = 254;               // rooms of one surface; a corner's room is one byte, and 255 is kept for the next
int const kAvPxWaterRoomOutside = 255;             // a corner in none of the surface's modules: in no room
int const kAvPxWaterRoomGap = 2500;                // units: the game's gap: a way narrower than 2.5 m between walls splits a room
int const kAvPxWaterRoomMostGap = 8000;            // units: the gap is held from 0 to this
int const kAvPxWaterCalmBand = 16000;              // units: the calm changes from open to covered over this, half on each side of a roof's edge

// One water surface, as the rule needs it: its rectangle, its still water's height and its drawn corners' spacing (AvPxWaterSurface's)
struct AvPxWaterArea
{
	int xMin = 0, zMin = 0, xMax = 0, zMax = 0;
	int y = 0;
	int square = 0;
};

// A module's box seen from above (the world's x and z, its edges in it)
struct AvPxWaterBox
{
	long long xMin = 0, zMin = 0, xMax = 0, zMax = 0;
};

// (a) One line of the cut: where one polygon meets the still water
struct AvPxWaterEdgeLine
{
	double x0 = 0.0, z0 = 0.0, x1 = 0.0, z1 = 0.0;   // its two ends, on the still water
	double facing[3] = { 0.0, 0.0, 0.0 };            // its polygon's plane's facing, out of the wall towards its open water (a unit long; y down)
	double runPerRise = 0.0;                         // how far the meeting line moves towards the open water as the water rises a unit (above)
	int polygon = 0;                                 // its polygon's place in the list it was cut from
	int door = 0;                                    // its polygon's door (AlienWaysPolygon::door), 0 for none
	bool invisible = false;                          // its polygon is one the game never draws
	bool eitherSide = false;                         // the level stores no facing for it (one drawn from both sides): the facing is its corners' own
};

// What the cut did, for the log
struct AvPxWaterCutCounts
{
	long long looked = 0;       // polygons looked at
	long long passedOver = 0;   // left out: fewer than 3 or more than kAlienWaysMostCorners corners, or a corner past kAvPxRoofFarthest
	long long touching = 0;     // with a corner above the water, but meeting it at a point only, or with no facing along it
	long long pastCap = 0;      // crossing the water, but left out past kAvPxWaterEdgeMostLines
	long long doors = 0;        // lines of a door's polygon
	long long invisible = 0;    // lines of a polygon the game never draws
	long long eitherSide = 0;   // lines of a polygon with no facing stored
};

// The cut of one surface: its lines, and the grid of buckets that finds the nearest one: bucket is a bucket's side (0: no cut was made), bucketsX and
// bucketsZ the grid's size, x0 and z0 its first corner, bucketStart and bucketLines the lists, counts what the cut did, for the log.
struct AvPxWaterCut
{
	std::vector<AvPxWaterEdgeLine> lines;
	int bucket = 0;                // a bucket's side; 0: no cut was made
	int bucketsX = 0, bucketsZ = 0;
	int x0 = 0, z0 = 0;            // the first bucket's first corner: the rectangle's, less the reach
	std::vector<int> bucketStart;  // for bucket b (z * bucketsX + x): its lines are bucketLines[bucketStart[b]] to bucketLines[bucketStart[b + 1] - 1]
	std::vector<int> bucketLines;  // places in lines
	AvPxWaterCutCounts counts;
};

// What the cut says at one place
struct AvPxWaterNearest
{
	double distance = 0.0;     // to the nearest line, above 0 on its open water's side, below 0 behind it; kAvPxWaterEdgeReach when there's none
	double runPerRise = 0.0;   // that line's, 0 when there's none
	int line = -1;             // its place in the cut's lines, -1 for none within reach
};

// The cut of one surface from the level's polygons. With an area it refuses (above), *out has no cut (bucket 0, no lines)
void AvPxWaterCut_Make(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, AvPxWaterCut *out);

// The lines alone, as the cut makes them (no buckets): for the doors' faces where they stand shut. With an area it refuses, none
void AvPxWaterCut_Lines(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, std::vector<AvPxWaterEdgeLine> *lines,
	AvPxWaterCutCounts *counts);

// The nearest line to (x, z) within kAvPxWaterEdgeReach: true and *out when there's one; false, and *out as for none, otherwise. A tie in
// distance goes to the line found first in the polygons' order. THE SIGN PAST A LINE'S END MEANS NOTHING: the sign is the
// side of the whole straight line its polygon lies in, even where the nearest point is one of the line's ends. So a place beyond the open end of
// a lone wall (a fence, a pillar's face with no wall after it) is "in front" or "behind" by which side of that wall's line, drawn on and on,
// it happens to be on: neither is true. Only the distance can be trusted there; the calm's band uses no sign for that reason
bool AvPxWaterCut_Nearest(AvPxWaterCut const &cut, double x, double z, AvPxWaterNearest *out);

// THE TILES: whether any of the cut's lines comes within margin of the rectangle x0..x1, z0..z1 (0 when it touches or crosses it). True when it
// can't be sure (numbers that aren't, a rectangle the wrong way round, a margin below 0); false with no cut, as there are no lines
bool AvPxWaterCut_AnyWithin(AvPxWaterCut const &cut, double x0, double z0, double x1, double z1, double margin);

// (b) The calm of one surface: one number a cell, 0 (covered) to 255 (open to the sky)
struct AvPxWaterCalm
{
	int cell = 0;                       // a cell's side (the roof map's); 0: no map, every place is open
	int cellsX = 0, cellsZ = 0;
	int x0 = 0, z0 = 0;                 // the first cell's first corner: the rectangle's
	std::vector<unsigned char> calm;    // for each cell (z * cellsX + x), by the band, or by the old rule (averaged and eased)
	long long open = 0, covered = 0;    // cells open to the sky and covered, before the band or the averaging
	long long coveredByDoors = 0;       // of the covered, those covered by a shut door's face alone (open to the sky with every door open)
	int band = 0;                       // the band's width (kAvPxWaterCalmBand); 0: the calm was made by the old rule
	long long bandTests = 0;            // the band's work, when it was tried: links tested against lines, 8 for each cell settled
	long long bandShut = 0;             // links between the cells' middles shut by a line the game draws
};

// The calm of one surface, its lines dropped from skyY (the level's sky: y grows down) as AvPxRoofs_Make drops them, at most kAvPxRoofMostSky above
// the water. doorFaces, if given: the doors' moving faces where they stand shut, each with its door's number; each covers the cells under it, as a
// roof does. cut, if given: the surface's cut (AvPxWaterCut_Make), for the band to go round its lines; with none, the old rule. With an area it
// refuses, or a roof map that can't be made, *out has no map (cell 0)
void AvPxWaterCalm_Make(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, int skyY, AvPxWaterCalm *out,
	std::vector<AlienWaysPolygon> const *doorFaces = nullptr, AvPxWaterCut const *cut = nullptr);

// The calm at (x, z), from 0 (covered) to 1 (open), mixed from the four cells around it; a place past the map takes its nearest edge's; no map: 1
double AvPxWaterCalm_At(AvPxWaterCalm const &calm, double x, double z);

// THE TILES: the one calm byte (0 to 255) that every place of the rectangle x0..x1, z0..z1 reads, every cell its four-cell mix takes counted in,
// or -1 when they differ (or the numbers aren't). With no map, 255, as every place reads open
int AvPxWaterCalm_Uniform(AvPxWaterCalm const &calm, double x0, double z0, double x1, double z1);

// (c) The rooms of one surface: one byte a corner
struct AvPxWaterRooms
{
	long long spacing = 0;              // the corners' spacing: the surface's square, or a multiple of it when they wouldn't fit; 0: no rooms
	int cornersX = 0, cornersZ = 0;
	std::vector<unsigned char> room;    // for each corner (z * cornersX + x): its room, 1 to kAvPxWaterMostRooms; kAvPxWaterRoomOutside in no module or
	                                    // walled in alone; 0 for every other corner past kAvPxWaterMostRooms rooms
	int rooms = 0;                      // rooms found (past kAvPxWaterMostRooms, how many there were), a corner walled in alone not counted
	int wallRooms = 0;                  // rooms the walls and the shut doors alone make, before the gaps split them
	int alone = 0;                      // corners walled in alone (four links, all shut by lines: inside a wall, a crate, a pillar): in no room
	int single = 0;                     // rooms of one corner that isn't walled in (a neighbour in no module, or the grid's edge beside it): counted in rooms
	bool tooMany = false;               // past kAvPxWaterMostRooms: every corner in a room is room 0 (one walled in alone stays kAvPxWaterRoomOutside)
	long long shut = 0;                 // links shut by a line
	long long shutByDoors = 0;          // of them, shut by a shut door's line and by no wall's
	long long outside = 0;              // corners in no module (kAvPxWaterRoomOutside)
	long long narrow = 0;               // corners nearer a line than half the gap
	int gap = 0;                        // the gap used (held from 0 to kAvPxWaterRoomMostGap)
	long long tests = 0;                // the work done: links tested against lines, corners looked at
};

// What else cuts the rooms, past the cut's own lines (c). Left as it is, nothing: the rooms are the walls' alone
struct AvPxWaterRoomCuts
{
	std::vector<AvPxWaterEdgeLine> const *doorLines = nullptr;   // the doors' faces where they stand shut, met with the still water (AvPxWaterCut_Lines)
	std::vector<AvPxWaterBox> const *modules = nullptr;          // the surface's modules' boxes; none given: every corner is in a module
	int gap = 0;                                                 // units: a way narrower than this between lines splits a room; 0: no gaps
};

// The rooms of one surface, from its cut. With an area it refuses, or past kAvPxWaterRoomMostTests, *out has no rooms (spacing 0)
void AvPxWaterRooms_Make(AvPxWaterCut const &cut, AvPxWaterArea const &area, AvPxWaterRooms *out, AvPxWaterRoomCuts const &cuts = AvPxWaterRoomCuts());

// Where corner (i, j) of the rooms lies: x and z (its last corners lie on the rectangle's far edges)
double AvPxWaterRooms_CornerX(AvPxWaterRooms const &rooms, AvPxWaterArea const &area, int i);
double AvPxWaterRooms_CornerZ(AvPxWaterRooms const &rooms, AvPxWaterArea const &area, int j);

// The room of the corner nearest (x, z), held inside the corners; 0 with no rooms
int AvPxWaterRooms_At(AvPxWaterRooms const &rooms, AvPxWaterArea const &area, double x, double z);

// THE TILES: the one room byte that every place of the rectangle x0..x1, z0..z1 reads by AvPxWaterRooms_At (every corner nearest to any of its
// places counted in), or -1 when they differ (or the numbers aren't). With no rooms, 0, as every place reads 0
int AvPxWaterRooms_One(AvPxWaterRooms const &rooms, AvPxWaterArea const &area, double x0, double z0, double x1, double z1);

// All three for one surface
struct AvPxWaterEdges
{
	AvPxWaterArea area;
	AvPxWaterCut cut;
	AvPxWaterCalm calm;
	AvPxWaterRooms rooms;
	std::vector<AvPxWaterEdgeLine> doorLines;   // the doors' faces where they stand shut, met with the still water: they cut the rooms only
	AvPxWaterCutCounts doorCounts;
};

// What the level adds for the rooms (avpx_water_edges_level.cpp): left as it is, nothing
struct AvPxWaterLevelCuts
{
	std::vector<AlienWaysPolygon> const *doorFaces = nullptr;   // the doors' moving faces where they stand shut, each with its door's number: they
	                                                            // cut the rooms (their lines) and cover the calm (as roofs)
	std::vector<AvPxWaterBox> const *modules = nullptr;         // the surface's modules' boxes
	int gap = 0;                                                // units
};

void AvPxWaterEdges_Make(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, int skyY, AvPxWaterEdges *out,
	AvPxWaterLevelCuts const &level = AvPxWaterLevelCuts());

// Whether the rule takes an area: its places within kAvPxRoofFarthest, some width and depth, a square above 0
bool AvPxWaterArea_Fits(AvPxWaterArea const &area);

// THE LEVEL THAT'S LOADED (avpx_water_edges_level.cpp, the game only): one AvPxWaterEdges for each of AvPxWaterSurfaces, in the same order, made by
// AvPxWater_BuildEdges at the level's start (game.cpp, right after the rain's roof maps), with a log line for each surface. A restart makes them again,
// the same. With -renderwaterdump (winmain.cpp, a test build's look) each surface's lines, calm and rooms are written to the log too
extern std::vector<AvPxWaterEdges> AvPxWaterEdgesMade;
extern bool AvPxWaterEdges_DumpAsked;
void AvPxWater_BuildEdges();
