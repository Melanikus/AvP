// water_map.h: THE WATER'S MAP, made in one place (the water's sheets plan, piece 2). Written 2026-12-27 for the AvP port.
//
// WHY: the map the water and the snow lie on (its cells, their grounds, the floors, the ground under cover and its table, the sheets a floor) was made inside
// AvPxBuildUp_Make, between the snow's own work. Made here, in one function, it can be made by the game and, later, by the level editor for its landing preview,
// the same way. The proof that the move changed nothing: -dev -renderwatermapsum (avpx_weather_buildup.h) gives the same sums before and after on every level.
// WHAT: MakeTheMap, and the few functions the build-up uses too (declared here, made in water_map.cpp). The build-up names them by one block of using-declarations.
#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "alien_ways_map.h"
#include "avpx_weather_buildup.h"
#include "water_floor_sheets.h"
#include "water_under_cover.h"

namespace WaterMap
{
	// A number from 0 to 1 for a whole-number place, always the same for the same place (a hash: no game state, the same on every machine)
	double Hash01(long long i, long long j);

	// A smooth noise from 0 to 1 over the world's x, z, with bumps about size units apart (corners hashed, blended smoothly between them)
	double Smooth01(double x, double z, double size);

	// The way a polygon faces (Newell's sum over its corners), made unit; zero if it has no area
	void FaceOf(AlienWaysPolygon const &p, double n[3]);

	// Whether the point (x, z) is inside the polygon as seen from above (its corners' x and z)
	bool InsideFromAbove(AlienWaysPolygon const &p, double x, double z);

	// Where a line from start along way (unit) first meets the polygon, as a distance, or -1. The polygon's plane is met, then the point is
	// tested inside it, seen along the axis the polygon faces most
	double LineMeets(AlienWaysPolygon const &p, double const start[3], double const way[3]);

	// A CELL WHOSE LINE SLIPPED THROUGH A CRACK. The roof map drops its line at the cell's exact middle and tests each polygon with a strict crossing
	// count; where triangulated ground has an edge or a corner right under that middle, both triangles sharing it can each be missed by a rounding
	// hair, and the line falls to the box's bottom though the ground is plainly there (a checker of bare cells). This drops the line again a few
	// units off the middle and takes the first face it meets from lineStart down to the box's bottom: a floor, or the back of a one-sided roof; a face
	// up wins at the same height. Its place in polygons, with its height, its facing and fromBelow; -1 when it meets nothing there either
	// A MODULE'S LID (2026-12-22): a flat face looking down that lies on the box top of a module the level's own record makes rain, over this point. A level
	// closes some modules with one (kens-co-op's bunker modules have one each, 14 m over the roof), and from the sky it was met first: the snow went on the lid,
	// not on the roof under it. Such a face is the box's lid, not ground; the line goes on down past it. A face looking up there is a real roof's top. A module
	// that has weather only because it was put on every module has no lid: its top face is a room's ceiling (module_lid.h has the rule and says why)
	bool IsModuleLid(double x, double z, double y, bool up);

	int TopFaceAt(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearby, double x, double z, double lineStart, double bottom,
		double *groundY, int16_t face[3], bool *fromBelow, long long *lids);

	int const kSteepUp = 575;   // a face whose up part (in 1/1000) is under this (about 55 degrees) is steep: the side snow's, not the ground's   // times a line went on past a module's lid

	// WHAT THE LEVEL'S START FOUND UNDER COVER, kept until the next level for the card's inputs (MakeCardInputs): which cells have a second ground, its height
	// with the water's small unevenness on it, and the table of neighbours over both sheets. made false: none was found, and the water has one sheet
	struct UnderCoverKept
	{
		bool made = false;
		std::vector<uint8_t> has1;
		std::vector<float> ground1;
		AvPxUnderCoverLinks links;
		// and what the probe tells of a place (TellUnderCoverAt), per cell: 1 where the sky's line met nothing; the first face's height; the second ground's real
		// height and the room over it; 1 where a wall stopped a pair of the cell's, 2 a shut door's face; 1 where another floor lies under the second (left out)
		std::vector<uint8_t> nothingUnder, stopped, moreBelow;
		std::vector<float> firstFaceY, second, roomOver;
	};

	// THE LEVEL'S FLOORS, A SHEET A FLOOR (water_floor_sheets.h), as TellFloors makes them at the level's start on every level whose map has grounds under
	// cover: every floor of every cell with its sheet (THE FIRST FACES ON THE FIRST SHEET), the table of neighbours over them and the falls of their own.
	// THE CARD AND THE DRAWING ARE HANDED THESE on every water level; with the older two grounds asked (-dev -rendercardtwogrounds, card_material.h), two sheets
	struct FloorsKept
	{
		bool made = false;
		AvPxUnderCoverFloors floors;        // a sheet each: has, ground (with the water's unevenness), part; and each cell's first face's sheet
		AvPxUnderCoverLinks links;          // the table over them: cells x sheets x 4
		std::vector<int32_t> falls;         // the falls of their own: the high place, then the low
		std::vector<float> width;           // the share of its side each way has, laid as the table (place x 4 + side): 0 where the place has no way on that side,
		                                    // else a third, two thirds or 1 (AvPxUnderCover_OfThreeLines); a fall of its own is written at its high place's side
		std::vector<float> widthLevel;      // the same, with no mover in the level: each side near a mover's face asked again of the level's own faces alone; every
		                                    // other side the same as width
		std::vector<int32_t> underSheet;    // per cell: the sheet of the highest floor under its first face (the two grounds' second ground), or -1
		std::vector<std::vector<float> > real;   // a sheet each: every floor's real height, without the water's unevenness
		std::vector<int> underPolygons;      // the level's polygons that hold a place on a sheet after the first, each once: with the floors they join the floors the
		                                    // cut cuts, so a floor that is no cell's second ground (a third floor, a deeper one) has pieces for its sheet's mesh too
		bool namedAlone = false;            // the level has movers: its own places have the sheets they were given with no mover in it (water_floor_sheets.h), so a cell's
		                                    // first face lies on whichever sheet floors.sky says. False: every first face lies on the first sheet
		std::vector<uint8_t> topLeftOut;    // with movers, a cell each: 1 where its first face is a mover's top that no sheet was left for (no water lies on it)
		bool fits = false;                  // every open cell's first face has a sheet (or is marked above), and no other cell has one: the card can be handed them
		// and the same floors as the drawing's split takes them (AvPxBuildUp_FloorSheets): sheet x cells + cell
		std::vector<uint8_t> viewHas;
		std::vector<float> viewY;
		std::vector<int32_t> viewSky;
	};

	// WHAT THE WATER'S TWO SHEETS ARE AT A PLACE, in the log: the cell there, its grounds and where each one's water passes to; then the same for the cell on each
	// of its four sides, with what was found there (a wall, a shut door's face, a third floor), so that "the water does not go there" can be named from the log
	// alone; then a little map of the cells round it. From the level's start for the probe's place (-dev -rendersnowprobe=x,z) and, while playing, for the place
	// the player stands on (the console's WATERPROBE). whose: "the probe" or "the player". False, and one line saying so, when there is nothing to tell
	bool TellUnderCoverAt(UnderCoverKept const &k, AvPxBuildUpModule const &m, double atX, double atZ, char const *whose);

	// THE MAP, MADE IN ONE PLACE (piece 2 of the water's sheets plan, step 2a, 2026-12-27; water_map.cpp is its next place). Its parts were AvPxBuildUp_Make's, and are
	// moved here in their order, line for line: the one map and the floors near its cells; the floors' outer edges (map work: the floors under cover, listed at its end,
	// come after them, so none of their edges is an end of the snow); the fine open mask and its taper; the ground lists kept; the water's unevenness; the water under
	// cover; the unevenness and the map kept (AvPxBuildUpModules). The snow's work, which ran between those parts, reads none of what they make after it and writes
	// none of it, so it runs after them, as the proof says (T1, -renderwatermapsum: the same sums before and after on every level). In: the level's polygons with the
	// doors shut, and the counters AvPxBuildUp_Make keeps for its log, by reference, under their own names. Out: the map in AvPxBuildUpModules, the floors in
	// AvPxBuildUpFloors, the ground lists, and the numbers the snow reads after it (*made). False: no map, the log has said why, and AvPxBuildUp_Make returns
	struct MapMade
	{
		int count = 0;
		long long yLow = 0, yHigh = 0;
		int weathered = 0;
		long long cell = 0, originX = 0, originZ = 0, cellsX = 0, cellsZ = 0;
		size_t cells = 0;
		int floorsNearOnly = 0;
		int fine = 0;
		bool waterMaterial = false;                    // in: the card's material is water this level
		int cardMaterialKind = 0;                       // in: which material (card_material.h; the build-up gives it before the call)
		size_t levelFaces = (size_t)-1;                 // in: how many of the polygons are the level's own; the rest, at the list's end, are the movers'
		std::vector<size_t> moversFirst;                // in: where each mover's faces start among those, in the list's order
		double kSnowSpread = 0.0;                       // out: the snow's spread for this map's cell
		std::vector<std::vector<float> > relief;         // out: the water's unevenness, per map, per cell
		UnderCoverKept underCover;                      // out: the ground under cover and its table
		FloorsKept floorsKept;                          // out: the floors kept for a sheet a floor
	};

	bool MakeTheMap(std::vector<AlienWaysPolygon> const &polygons, bool doorsShut, long long doorFacesListed, long long &totalOpen, long long &leftToAnother,
	                long long &noFloorNothing, int &floorsFromBelow, long long &lidsPassed, long long &steepCells, std::map<int, int> &floorOf,
	                std::vector<std::vector<std::vector<int> > > &allBuckets, std::vector<std::vector<uint8_t> > &allNothingUnder, MapMade *made);

	// THE MAP MADE AGAIN OVER A WINDOW (2026-12-29: a mover's faces moved on the list): the cells x0..x1, z0..z1 (both ends in) of the level's one map made again
	// by MakeTheMap's own rule (each cell's first face from the sky) from the list as it now stands (polygons and buckets: the make's own, the mover's faces put at
	// their new place), and the floors made again over the whole map from those cells' places and every other cell's places as the last making kept them (the
	// floors' sheets, table and widths by their own rules; a side with an end in the window asked again). In and out: the map (AvPxBuildUpModules[0]) and the floors'
	// entries (AvPxBuildUpFloors, by floorOf); movedFirst..movedLast (the last one out): the mover's faces on the list, whose floor entries take their corners and
	// facing where they are now; uneven: the water's unevenness (the build-up's own); limit: the water's pipe limit. Out: the floors made again (*floors). False,
	// and nothing changed (all of it put back), for a window or lists that are not the map's, a map made with no floors, or floors that could not be made again.
	// True: what it changed is kept to put back (UndoWindow) until KeepWindow, the next window or LetGo
	bool RemakeWindow(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &buckets, int x0, int z0, int x1, int z1, int movedFirst,
	                  int movedLast, std::map<int, int> &floorOf, std::vector<float> const &uneven, double limit, FloorsKept *floors);

	// THE LAST WINDOW PUT BACK (when what was made from it cannot be used: the build-up's card lists): the map's window cells, the floors' entries and floorOf, and
	// the floors' making, as they were before the last RemakeWindow that gave true. The floors made again (*floors) and the list's faces are the caller's to put
	// back. False: nothing kept to put back
	bool UndoWindow(std::map<int, int> &floorOf);

	// THE LAST WINDOW KEPT: what UndoWindow would put back, let go
	void KeepWindow();

	// THE CELLS WHOSE SKY LINE FOUND NOTHING, one a cell of the one map, as the last making or window left them (empty with no map): for the map's edges found
	// again over a window (the build-up's FindTheEdges)
	std::vector<uint8_t> const &KeptNothingUnder();

	// WHOSE TOP A FLOOR IS, by its part (FloorsKept floors.part) and its cell: the mover's number, in the order of MapMade moversFirst; -1 for a floor of the level's own
	// and for no floor. bucket: the polygons near the cell, as they now stand. (A square that stands for a mover's first face has a part of its cell's own: the first
	// mover with a face near the cell is its)
	int MoverOfPart(int part, std::vector<int> const &bucket);

	// FOR THE BUILD-UP'S WINDOW CHECK ALONE: every floor laid on its sheet together, a mover's with the level's own, where a level with movers keeps its own floors'
	// sheets as they are with no mover in it (water_floor_sheets.h). The check holds the two makings against each other. Never set while a window is made
	bool &FloorsLaidTogether();

	// THE LEVEL LET GO (at its end: AvPxBuildUp_LetGo): the floors' making a window takes its cells from, each cell's kept first-face answer, and what the last
	// window kept to put back. Gives back the bytes they held, the larger part
	long long LetGo();
}
