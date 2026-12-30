// avpx_weather_buildup.h: THE BUILD-UP MAPS of AvPx's rain and snow proof (2026-12-22): how deep the water and the snow lie on each open cell of every
// weathered module, filled while it rains or snows, and where the water runs off an edge. Written 2026-12-22 for the AvP port.
//
// WHAT IT IS. ONE map for the whole level (since 2026-12-22: one connected thing, no seams between modules), in 1 m squares lined up with the world,
// over every weathered module (the launch words: avpx_weather_ask.h). Each cell drops a line from the level's sky, a few units off its middle, and
// the first face it meets is its ground: a floor, a roof's top, or the back of a one-sided roof. When that face lies inside a weathered module's
// box the cell is OPEN and holds a depth of water and of snow; a cell with nothing under the sky holds nothing. AvPxBuildUpModules holds that
// one map (its module is -1); the readers may still loop over it.
//   - SNOW rises on every open cell at the build-up's rate (full depth in 3600 / N seconds, N the multiplier). At an edge, past
//     kAvPxSnowLipHold, the excess falls off as a clump to the cell below.
//   - WATER rises at the same rate and runs to lower neighbours by the height of its surface (its ground less its depth: y grows down), so
//     puddles form in low places and the place floods. It never spreads across an EDGE.
//   - AN EDGE (a lip) is two neighbouring cells whose grounds differ by more than kAvPxBuildUpStep. What runs over it reaches the lower cell after
//     its fall time. A short line dropped from the lip down the step says what is under it: a wall flush under the lip (a bridge strip hugs it)
//     or nothing (the water falls free, as drips or a stream).
//
// WHO READS IT. The drawing of the flood and the snow and the drips at the edges read these arrays, on the game's thread, and never write them.
// Only this file's functions write them. Arrays are plain rows, z major: cell (x, z) is [z * cellsX + x].
//
// UNITS: the game's own. A world unit is 1 mm; y grows DOWN, so a water surface is at groundY - water.
#pragma once

#include <cstdint>
#include "water_glints.h"   // the lights that glint on the card's water, as they are sent up each frame
#include <string>
#include <vector>

int const kAvPxBuildUpStep = 300;          // neighbours whose grounds differ by more than this (30 cm) are an edge, not a slope
int const kAvPxWaterFullDepth = 500;       // the most water a cell holds over its ground (50 cm): the top of the flood's scale
int const kAvPxSnowFullDepth = 300;        // the snow's full depth (30 cm): the top of its scale
int const kAvPxSnowDriftDepth = 600;       // the most snow a cell holds in a drift against a wall (60 cm): the top of the snow's scale for the drawing
int const kAvPxSnowLipHold = 150;          // snow deeper than this at an edge falls off as a clump
// A HARD ANGLE: an edge where the floor really drops away. Read this far out (mm) from the edge, the ground must lie this far (mm) or more below the
// edge's own height (AvPxBuildUp_DropsAway). The numbers are the snow balls' own from their first day (ours, 2026-12-22); the dusty stream asks the same
int const kAvPxEdgeLookOut = 300;
int const kAvPxEdgeDropsFrom = 450;
// PAST CLOSED CELLS: a cell whose sky line finds nothing (it fell past faces steep enough to be walls, as round a pillar whose sides flare out, and met no floor)
// is closed. An edge looks past at most this many such cells, along its way out, for the open cell lower by kAvPxEdgeDropsFrom or more where the snow lands (ours,
// 2026-12-22: the widest flare in Stranded, a 12 m mesa's, is 1.4 to 1.9 m)
int const kAvPxLipReach = 3;
int const kAvPxSnowTaper = 600;            // mm: how far in from a cover line the snow's thickness takes to reach its full (openTaper)
int const kAvPxBuildUpMostModules = 1024;  // modules with a map (the rain's own kAvPxRainMostModules); past this a module gets none (its weather still falls)
int const kAvPxBuildUpShownStep = 4;      // a cell's water or snow above is moved only when it has changed this much (4 mm), so a reader isn't sent
                                           // a new version for every small rise of the whole map
int const kAvPxBuildUpCell = 1000;         // a cell's side, world units: 1 m (25 cm was tried: 16 times the cells, to be chosen by the timings)
int const kAvPxBuildUpMostCells = 1 << 21;   // the map's cells (2,097,152); past this its cells grow, twice as wide each time, until it fits
int const kAvPxBuildUpMostLips = 32768;     // every module's edges together; past this an edge is not listed (its water stays on the high cell)

// Which layers the run shows, from the launch words (-renderweather=rain: the flood; =snow: the snow)
enum AvPxBuildUpLayer
{
	kAvPxBuildUpNone = 0,
	kAvPxBuildUpFlood = 1,
	kAvPxBuildUpSnow = 2
};

// One module's map
struct AvPxBuildUpModule
{
	int module;                  // -1: the one map of the whole level
	int cellsX, cellsZ;          // cells across x, along z
	int originX, originZ;        // world x, z of the low corner of cell (0, 0) (the module's xMin, zMin)
	int cellSize;                // a cell's side, world units (the roof map's: 1000)
	std::vector<int32_t> groundY;   // per cell: the y of the ground a drop meets (the roof map's stop); meaningful only where open is 1
	std::vector<int16_t> faceX, faceY, faceZ;   // per cell: the way that ground faces, in 1/1000 (y down: flat ground is 0, -1000, 0)
	std::vector<uint16_t> water;    // per cell: water over the ground, world units, 0 to kAvPxWaterFullDepth
	std::vector<uint16_t> snow;     // per cell: snow over the ground, world units, 0 to kAvPxSnowFullDepth
	std::vector<uint8_t> open;      // per cell: 1 open to the sky (this module's ground), 0 under a roof, another module's, or on no floor (nothing drawn)
	int fine;                       // the fine open mask's subcells along each side of a cell (4: 25 cm)
	std::vector<uint8_t> openFine;  // per subcell ((z * fine + j) * cellsX * fine + x * fine + i): 255 open to the sky on a face inside a weathered
	                                // module's box, 0 not (its own sky line, at its middle): the snow's edge follows a roof's outline finer than a cell
	std::vector<uint8_t> openTaper; // per subcell, laid out as openFine: how far it is to the nearest subcell not open to the sky (measured to the line
	                                // between them), 0 at a closed one up to 255 at kAvPxSnowTaper and beyond. A smooth field, so the snow's thickness
	                                // can go to nothing at every cover line whatever the triangles under it (the stencil cover's taper; openFine stays)
	std::vector<uint8_t> under;     // WATER UNDER COVER (water_under_cover.h), per cell: 1 where the cell has a second ground, under the first face the sky's line met; empty when
	                                // none was looked for (snow, or water without the card)
	std::vector<int32_t> underY;    // and that second ground's y (meaningful only where under is 1); as long as under
	std::vector<int32_t> floor;     // per cell: the floor its line landed on, its place in AvPxBuildUpFloors; -1 for none (then open is 0). MAP THE MAP (2026-12-22):
	                                // water and snow lie only on the level's own floors, and are drawn on them
	unsigned version;               // goes up only when some cell's water or snow above moved by kAvPxBuildUpShownStep or more: a reader rebuilds only then
	int changedX0, changedZ0, changedX1, changedZ1;   // the cells that moved at the last version, x and z from the 0s to the 1s inclusive (a reader may
	                                                 // rebuild only what lies over them); changedX1 < changedX0 when none did
};

// One floor some open cells landed on: a polygon of the level facing up, copied from the level's own list as the roof maps read it (alien_ways_level.h),
// in world units. ONE entry per polygon for the whole level: a floor that spans two modules is drawn once, and its cells may lie in either map
// (AvPxBuildUp_DepthAt finds them)
int const kAvPxBuildUpFloorMostCorners = 8;   // the level list's own most corners (alien_ways_map.h kAlienWaysMostCorners)

struct AvPxBuildUpFloor
{
	int module;                  // the first map whose cells landed on it (its place in AvPxBuildUpModules)
	int corners;                 // 3 to kAvPxBuildUpFloorMostCorners
	int x[kAvPxBuildUpFloorMostCorners], y[kAvPxBuildUpFloorMostCorners], z[kAvPxBuildUpFloorMostCorners];
	int faceX, faceY, faceZ;     // the way it faces, in 1/1000 (y down: flat is 0, -1000, 0)
	int cells;                   // how many open cells, in every map, landed on it
	uint8_t outer[kAvPxBuildUpFloorMostCorners];   // per edge (corner i to i + 1): 1 where the snow ends (no other floor lies along it), 0 a seam
	int door = 0;                // the door whose moving face this floor is, at its shut place (the level's own number, 1 up; AlienWaysPolygon::door); 0: no door's
	int seenFromBelow;           // 1: a one-sided roof met on its back (the game draws it only from below; its corners wind the other way): the
	                             // facing above is still its top side's, and the water or snow on it must be drawn on that top side
};

extern std::vector<AvPxBuildUpFloor> AvPxBuildUpFloors;

// THE ROCK (2026-12-23, ours: "The rock's snow is one sheet from its top over its rim down to its foot."). A face that is steeper than a floor (up under
// 0.575) but not upright (up from kAvPxRockFromUp), of a rock that stands no taller than a BOULDER (rock_bodies.h: the steep faces that share corners are one rock,
// and a taller one is a cliff, all walls), is part of the rock, not a wall: it is no side snow's, and it joins the ground's own floors, the ones
// the sky cut and the ground mesh are made from (flood_snow_source.cpp), so the plateau's snow runs on over the rim down the face. It is in no map cell
// (the cells, their grounds, the lips and the field stay as they were). Made once, at the level's start, with the walls
float const kAvPxRockFromUp = 0.0175f;        // a face whose up part is under this (1 degree off upright) is a wall: side snow, as ever
int const kAvPxBuildUpMostRocks = 65536;

struct AvPxBuildUpRock
{
	int corners;                 // 3 to kAvPxBuildUpFloorMostCorners
	int x[kAvPxBuildUpFloorMostCorners], y[kAvPxBuildUpFloorMostCorners], z[kAvPxBuildUpFloorMostCorners];
	int faceX, faceY, faceZ;     // the way it faces, read as a floor's facing is (the ground's planes divide by faceY), but in its SLOPE form: faceY is -1000 and
	                             // faceX, faceZ are the change of y over a metre along x and along z, in mm (so 57000 for a face 1 degree off upright). A unit
	                             // facing in thousandths would put such a face's plane 3% out: 15 cm over a 5 m face
};

extern std::vector<AvPxBuildUpRock> AvPxBuildUpRocks;

// A LISTED ROCK'S FACE NEAR A PLACE: true when a face of AvPxBuildUpRocks lies within reach mm of (x, y, z), world mm, in all three directions (at most 2 m;
// looked for in the map's 1 m cells round the place); false for a reach that is no number or over 2 m. The dusty stream asks it at each lip (snow_stream.h)
bool AvPxBuildUp_RockNear(double x, double y, double z, double reach);

// One wall the snow can cling to and drift against: a polygon of the level standing up (a wall, by the alien ways' kinds), whose foot stands on an
// open cell: the cell 50 cm out in front of its lowest edge is open, with its ground within 50 cm of that edge. Made once, at the level's start
int const kAvPxBuildUpMostWalls = 16384;

struct AvPxBuildUpWall
{
	int corners;                 // 3 to kAvPxBuildUpFloorMostCorners
	int x[kAvPxBuildUpFloorMostCorners], y[kAvPxBuildUpFloorMostCorners], z[kAvPxBuildUpFloorMostCorners];   // world units, y down
	int outX, outZ;               // the way out of it toward its open side, flat, in 1/1000
	int footY[kAvPxBuildUpFloorMostCorners];   // per corner: the ground's y 50 cm out in front of it (a corner high up takes the ground under it)
	float mapU[kAvPxBuildUpFloorMostCorners], mapV[kAvPxBuildUpFloorMostCorners];   // per corner: that place in the map's picture, 0 to 1 across and along
	float windward;              // 0 to 1: how much it faces into its module's wind (0.5 where the module has no wind of its own)
	int topY;                    // its highest corner's y
	int topLip;                  // 1: an edge's lip runs along its top (a roof's or a ledge's, flush with it or reaching out over it): snow builds under it
};

extern std::vector<AvPxBuildUpWall> AvPxBuildUpWalls;

// THE WALLS' TOP EDGES (avpx_weather_buildup.cpp THE STACKED FACES): each edge of a listed wall whose two ends lie within 50 of its top, made once a
// level with the walls, stacked faces too: its two ends (world mm), its wall's place in AvPxBuildUpWalls, and the ground under each end (its footY there).
// The stacking stands faces on them, and the stream's columns run down the face under one (AvPxBuildUp_WallTopNear), so both read the one list.
// After the stacking, THE BARE FACES' top edges are added (below): wall is then under 0, -1 less the face's place in AvPxBuildUpBareFaces, and the ground
// under both ends is the open ground in front of the face
struct AvPxBuildUpWallTop
{
	int ax, ay, az, bx, by, bz;
	int wall;
	int groundA, groundB;
};

// THE BARE FACES (2026-12-23, for the dusty stream's veil alone: "flush with the geometry"): the steep faces whose lowest edge stands in the air over the open
// ground in front and that stand on no listed wall (a roof's fascia, a beam's side), doors' frames left out. They are no walls: no side snow lies on them.
// But a veil that leaves the edge over one runs down it, so their corners and their way out (flat, toward the open side, in 1/1000) are kept
int const kAvPxBuildUpMostBareFaces = 16384;

struct AvPxBuildUpBareFace
{
	int corners;                 // 3 to kAvPxBuildUpFloorMostCorners
	int x[kAvPxBuildUpFloorMostCorners], y[kAvPxBuildUpFloorMostCorners], z[kAvPxBuildUpFloorMostCorners];
	int outX, outZ;
};

extern std::vector<AvPxBuildUpBareFace> AvPxBuildUpBareFaces;

extern std::vector<AvPxBuildUpWallTop> AvPxBuildUpWallTops;

// The wall top edge nearest (x, y, z), world mm, within reach mm in 3D (at most 2 m; looked for in the map's 1 m cells round the place); false when
// none, or for a reach that is no number or over 2 m
bool AvPxBuildUp_WallTopNear(double x, double y, double z, double reach, AvPxBuildUpWallTop *found);

// A WALL'S OWN SHAPE, DOWN FROM ITS TOP EDGE, as a profile seen along that edge: where a wall's top edge lies within topReach of the place (mx, my, mz) and the
// wall looks the way given (lookX, lookZ, flat: a parapet's inner face does not), the straight pieces down its face and down the faces stacked under it (each one's
// top edge within stackReach of the last one's bottom), kAvPxWallDownMostFaces at most, to the ground at the wall's foot (within footSlack of it: reachedGround) or to
// where the last face ends in the air. A face that leans out over its own foot is not walked. out[i], y[i]: piece i's top (and i + 1 its bottom): how far out from
// the top edge's line (out[0] is standOff, the caller's own) and how high. False, and faces 0, where no such wall lies under the place.
// The snow stream's veil runs down it (flood_snow_draw.cpp MakeCurtains), and the water's falls rest on it (water_faces.h): both ask this one walk
int const kAvPxWallDownMostFaces = 4;
double const kAvPxWallDownStackReach = 60.0;   // mm: a wall's top edge this near a face's bottom is the face stacked under it (ours)
double const kAvPxWallDownFootSlack = 150.0;   // mm: a face whose bottom lies this near the ground in front stands on it (ours)

struct AvPxBuildUpWallDown
{
	int faces = 0;
	double out[kAvPxWallDownMostFaces + 1] = {}, y[kAvPxWallDownMostFaces + 1] = {};
	double outX = 0.0, outZ = 0.0;                                         // the first wall's way out, flat, unit
	double ax = 0.0, ay = 0.0, az = 0.0, bx = 0.0, by = 0.0, bz = 0.0;     // its top edge
	double middleTopY = 0.0;                                               // that edge's height under the place
	double groundY = 0.0;                                                  // the ground at the foot of the last face walked (with faces over 0)
	bool reachedGround = false;                                            // the last face stands on that ground
	bool rock = false;                                                     // the first face looks up, 1 to 55 degrees off upright
};

bool AvPxBuildUp_WallDown(double mx, double my, double mz, double lookX, double lookZ, double topReach, double stackReach, double standOff, double footSlack, AvPxBuildUpWallDown *found);

// THE TRAILS (2026-12-22: the snow takes footprints and trails where the characters walk, and they fill back with the snowfall). A fine map around the
// player, far finer than the build-up's cells: for each texel, the change to the snow's top there in mm, offset by kAvPxTrailNoChange so it is never
// below 0 (1000: no change; less: pressed in by a foot; more: the raised rim round a print). The window follows the player and moves by whole texels,
// so a print stays where it was made. Made at the level's start, stamped and filled back each frame (AvPxBuildUp_Step)
int const kAvPxTrailSize = 512;              // texels across and along (30.7 m at 60 mm)
int const kAvPxTrailCell = 60;               // a texel's side, world units (6 cm)
int const kAvPxTrailNoChange = 1000;         // the value of a texel with no change to the snow's top

struct AvPxTrailMap
{
	int originX = 0, originZ = 0;   // world x, z of the low corner of texel (0, 0)
	int cellSize = kAvPxTrailCell;
	int size = 0;                   // texels across and along; 0: no trail map (no snow in this run)
	std::vector<uint16_t> top;      // per texel (z * size + x): the change to the snow's top, mm + kAvPxTrailNoChange
	unsigned version = 0;           // goes up each time the values or the window move
};

extern AvPxTrailMap AvPxTrail;

#include "avpx_snow_balls.h"   // the snow's edge as balls: their list, made with the maps (avpx_weather_buildup.cpp)

// THE DOORWAYS (2026-12-22): each door's box (its faces' corners), grown 1.2 m across and 1 m up and down, in world units (y down). The side snow is
// cut away inside them per pixel, so no face that borders a doorway's opening shows snow there, however big the face
struct AvPxBuildUpDoorBox
{
	float x0, y0, z0, x1, y1, z1;
};

extern std::vector<AvPxBuildUpDoorBox> AvPxBuildUpDoorBoxes;

// One edge, where water runs over and snow falls off
struct AvPxBuildUpLip
{
	int module;                  // the module whose map holds the high cell (its place in AvPxBuildUpModules)
	int lowModule;               // the module whose map holds the low cell: the same, or the next module's when the edge is on a border between two
	int highCell, lowCell;       // the high cell in module's map, the low cell in lowModule's (z * cellsX + x)
	int x, y, z;                 // the middle of the lip's stretch, world units (y: the high ground)
	int nx, nz;                  // the way from the high cell out to the low side, flat, in 1/1000
	int width;                   // its length along the lip, world units (one cell's side)
	int footY;                   // the y of the ground below it (the low cell's)
	int flush;                   // 1: a wall right under the lip (a bridge strip goes on it); 0: nothing under it, the water falls free
	int walked;                  // closed cells (nothing under the sky) between the high cell and the low one: 0 for the cell beside it, at most kAvPxLipReach
	float fallSeconds;           // how long a drop takes from the lip to the foot
	float litresPerSecond;       // the water running over it now (a litre is 1,000,000 cubic units)
	int flow;                    // the same, 0 to 255, for the drawing (255: a full stream)
	float snowClumpLitres;       // snow that fell off it in the last step (0: none)
};

// Every map, in the order of the level's weathered modules that got one, and every edge. Made at the level's start, stepped each frame
extern std::vector<AvPxBuildUpModule> AvPxBuildUpModules;
extern std::vector<AvPxBuildUpLip> AvPxBuildUpLips;
extern int AvPxBuildUpLayers;    // AvPxBuildUpLayer bits on in this run
extern double AvPxBuildUpTime;   // seconds of build-up so far in this level (paused when the game is)

// ONE PRESS INTO THE SNOW, as the card is sent it (AvPxBuildUpCard's stamps): a FOOT is an ellipse, a along (ax, az) and b along (bx, bz), the soft
// print's profile (the processor's StampFoot); an OBJECT is a rectangle, halfA along (ax, az) and halfB along (bx, bz), its place kept clear (StampObject).
// Each is pressed in by pressShare x the snow there + pressAdd mm, with a rim of rimShare x the snow there, at most rimMost mm, and only where the snow
// there is deeper than least mm: the numbers the processor's own presses use, so the card's prints match them
struct AvPxBuildUpCard;

// Whether a card's lists are whole for their map: one to eight sheets of cells, each the map's size; a table for every sheet or for none; the lips the map's size
bool AvPxBuildUpCard_ListsWhole(AvPxBuildUpCard const &card);

struct AvPxBuildUpCardStamp
{
	int kind;                    // 0 a foot, 1 an object
	float x, z;                  // its middle, world units
	float ax, az, bx, bz;        // its two ways, flat, unit
	float halfA, halfB;          // its half sizes along them, mm
	float pressShare, pressAdd, rimShare, rimMost, least;
};

int const kAvPxCardMostStamps = 1024;   // stamps sent to the card in one frame at most (the processor's own caps keep a frame far under it)

// ONE BODY MOVING THROUGH THE WATER, as the card is sent it each frame (AvPxBuildUpCard's bodies; snowCardWaves.psh): the player or a character, where it is and how
// fast it goes along the ground. The card lifts the water's surface ahead of it and lets it down behind, where there is water under it; nothing comes back
struct AvPxBuildUpCardBody
{
	float x, y, z;               // its middle's x and z and its feet's y, world units
	float radius;                // mm
	float vx, vz;                // its speed along the ground, mm a second
};

int const kAvPxCardMostBodies = 8;      // bodies sent to the card in one frame at most: the nearest the player (the rest counted)

// A WINDOW OF THE MAP MADE AGAIN (2026-12-29): when a mover (a track object, a door) moves, the water's map is made again by the same rules over the cells its
// old and new places cover, and the card's lists are written again there in place (water_map.cpp). The card sends only those texels from the lists. x0, z0, x1,
// z1: the cells, both ends in, in EVERY sheet's rows; the window already holds the one cell beyond whose table or widths changed (and a lip's old and new landing
// cells come as windows of their own). lists: what changed there, the kAvPxCardWindow flags
struct AvPxCardWindow
{
	int x0 = 0, z0 = 0, x1 = -1, z1 = -1;
	unsigned lists = 0;
};

unsigned const kAvPxCardWindowCells = 1u, kAvPxCardWindowNext = 2u, kAvPxCardWindowWidth = 4u, kAvPxCardWindowDoors = 8u, kAvPxCardWindowTaps = 16u, kAvPxCardWindowLips = 32u;
int const kAvPxCardMostWindows = 64;   // (ours) windows since the card last sent them: past it the card sends the whole lists once, and the log says so

// WHERE A PLACE'S WATER GOES when a window changed which sheets hold a ground in a cell: from the place it was to the place that holds it now, each named as the card names places (its
// texel's row x 1024 + x: water_tall.h AvPxTall_NameOfPlace). Always a place that holds a ground now: the one in its cell now holding that height, else the
// nearest over it there (a mover's top come over it), else the nearest under it (a top gone from under it: the water falls), else the first place the table
// passed its water to that holds a ground now (its cell holds none). A place that finds none is named in no move and keeps its water where it was (the window
// check counts them); the card refuses a name that is none, or past its picture, says so and keeps the water where it was. The water moved is the place's amount,
// never a height: no water is made or lost
struct AvPxCardMove
{
	float from = -1.0f, to = -1.0f;
};

// THE BUILD-UP ON THE CARD (2026-12-22). The snow's steps above (it falls, it spreads, it falls off the lips) are run again on the card,
// by passes over pictures a texel a cell (avpx/renderer/shared/snow_card_draw.cpp, shaders/hlsl/snowCard*.psh), so the snow there never comes back to
// the processor. What the card needs is made here, once a level, from the same numbers the steps use, and sent once; each frame only how many steps to
// take is sent. With -dev -rendersnowcard (snow_card.h); the steps above still run as before, as the reference to compare the card with.
struct AvPxBuildUpCard
{
	bool made = false;            // a map the card can step: snow, one map, within the caps; false: the card has nothing to do this level
	int cellsX = 0, cellsZ = 0;
	std::vector<std::vector<float> > cells;   // A LIST A SHEET (one sheet for snow and for a level with no ground under cover; the water's sheets are to become one a floor:
	                              // water_floor_sheets.h). Four numbers a cell: whether it has a ground on that sheet (1 or 0), its share of the rain or the snowfall (WATER: 1 on real
	                              // ground under the sky, -1 on a ceiling's back, 0 under cover, which only receives), the most it holds (mm), its ground's y (a sheet with no ground
	                              // in a cell holds a y a read blended across its edge can stay on: today the first sheet's)
	std::vector<std::vector<int32_t> > parts;   // a sheet each, one number a cell: THE PART the cell's floor on that sheet belongs to (water_floor_sheets.h: floor faces joined edge to
	                              // edge), -1 for none. Only with a sheet a floor; no lists: no parts are known (two sheets), and no part is larger than another. Read by the card's
	                              // choice of which sheet copies which across a way in (water_under_cover.h AvPxUnderCover_GhostSources); never sent to the card
	std::vector<float> doorUnder; // one a cell, beside `doors`: THE SHEET of the ground under a door's face (the highest floor under it: the floors', a sheet a floor); -1 where
	                              // the cell is no door's. Empty: the second sheet, as it is with two sheets
	std::vector<float> lips;      // four numbers a cell: the snow it holds at most when it is a lip's high cell (else -1), then up to three high cells
	                              // (a cell's number, z x cellsX + x; else -1) whose snow past their hold falls onto it. WATER: a high cell's number names its low cell
	int lipSheets = 1;            // the sheets `lips` has: 1, the first sheet's cells alone, where every first face lies; or, on a level with movers, as many as `cells`, one
	                              // sheet after another, and every name in it a PLACE (sheet x cells + cell): a mover's top is a first face on another sheet
	std::vector<std::vector<float> > next;    // WATER by the flux: THE TABLE OF NEIGHBOURS (water_under_cover.h), a list a sheet as `cells`, four numbers a cell: the PLACE its water passes to
	                              // toward +x, -x, +z, -z (a place is sheet x cells + cell; -1 for none), which the flux and the fall read in place of "the cell beside". No lists at
	                              // all for snow and the pair rule
	std::vector<std::vector<float> > width;   // WATER by the flux: THE WAYS' WIDTHS, a list a sheet as `next`, four numbers a cell: the share of its side each way of the table has (a third,
	                              // two thirds or 1: water_under_cover.h AvPxUnderCover_OfThreeLines; 0 where the table has no way). The step sends through it (water_step.h)
	std::vector<std::vector<float> > widthLevel;   // WATER by the flux: THE WAYS' WIDTHS WITH NO MOVER IN THE LEVEL, laid as width, the same places: a side whose width
	                              // now is under this one is a gap a mover narrows, and its water squirts (water_step.h AvPxStep_Narrowed). Empty: none given (nothing squirts)
	std::vector<float> doors;     // WATER UNDER COVER: one number a cell: the door (1 to AvPxRainDoors::kMost) whose moving face is the cell's ground under the sky, where the
	                              // cell has a second ground under it (water_under_cover.h AvPxUnderCover_DoorOfCell); 0 for every other cell. Empty: no such cell this level.
	                              // While that door is open the card moves the face's water to the ground under it (snowCardDoors.psh)
	std::vector<std::vector<float> > taps;    // WATER SOURCES AND DRAINS (water_taps.h), a list a sheet as `cells`, four numbers a cell: mm a second a source adds, mm a second a drain takes at
	                              // most, the drain's height (y down), 1 where a drain is. No lists at all when the run asked none: the card then draws no pass for them
	float addedPerStep = 0.0f;    // mm of snow a step adds where the share is 1 (the snowfall's rate x the step)
	float spread = 0.0f;          // the share of a difference a step moves to a neighbour (the steps' kSnowSpread)
	float stepUp = 0.0f;          // the most two neighbours' grounds may differ and still pass snow (kAvPxBuildUpStep)
	float stepSeconds = 0.0f;     // a step's length
	float backKeeps = 1.0f;       // WATER: what the back of a ceiling keeps of its water over one step (card_material.h AvPxCardMaterial_BackKeeps); 1: nothing drains
	int mostSteps = 0;            // the most steps a frame
	unsigned version = 0;         // a new number for each level's map: the card sends its pictures again when it changes
	std::vector<AvPxCardWindow> windows;   // the windows of the map made again since the card last sent them (it sends those texels and clears this); merged where
	                              // they overlap
	std::vector<AvPxCardMove> moves;       // and where a place's water goes because of them (cleared with them)
	long long landingsDropped = 0;   // lips whose snow had no room in their low cell's three (counted, the log says how many)
	bool water = false;           // the card's material is water (card_material.h): the fall pass spreads by the surface, the lips hold none
	bool flux = false;            // water with momentum: the card keeps a flux picture (card_material.h); the card sets it false if it cannot make the pictures
	float fluxRoughness = 0.0f, fluxSpeedCap = 0.0f;   // the step's friction (Manning's n) and the fastest water runs (mm a second): water_step.h
	float fluxCalm = 0.0f;        // the most of the step's weighting (card_material.h kAvPxCardStepCalm)
	float sheenFromMms = 0.0f;    // mm a second: a thin sheet at least this fast is drawn as a sheen (card_material.h)
	float capMm = 0.0f;           // WATER: mm a cell holds at most (card_material.h capMm): the top of the colour view's depth ramp
	double leastY = 0.0, mostY = 0.0;   // THE LEVEL'S OWN LOWEST AND HIGHEST CORNER (y grows down), of every polygon the map was made from: the card holds each cell's
	                              // ground to it before it takes the cells (card_sent_sound.h: a ground outside the level is no cell). Least over most: not known
	float shallowCover = 0.0f;    // WATER: how much of its floor the shallowest water hides, 0 to 1 (card_material.h shallowPercent, or -rendercardclear=)
	float movingMms = 0.0f;   // mm a second: moving water from (for the drawing)
	float cellMm = 0.0f;          // the map's cell, mm (the drawing's speed: the net outflow over the depth x cell / step)
	int stepsOwed = 0;            // steps the card hasn't taken yet (AvPxBuildUp_Step adds them, the card takes them; at most mostSteps)
	double seconds = 0.0;         // the build-up's own time when the card's steps were last added: a card that starts again (a lost device) starts there

	// THE TRAILS ON THE CARD (the prints and the objects' places, AvPxTrail above): the processor still decides who presses where (a character's
	// stride, an object lying still: the game's own state), and sends each press as a stamp; the card reads its own snow there to know how deep, so
	// the snow's depth never comes back. Sent since the card last took them, and taken (cleared) by it each frame
	std::vector<AvPxBuildUpCardStamp> stamps;   // at most kAvPxCardMostStamps; past it counted in stampsDropped
	long long stampsDropped = 0;
	int trailShiftX = 0, trailShiftZ = 0;       // texels the trail's window moved since the card last took it (its texel (x, z) is now the old (x + shiftX, z + shiftZ))
	double trailFill = 0.0;                     // mm the prints have filled back since the card last took it (15% of the snowfall's rate; a rim settles at 10%)

	// THE WAVES BODIES MAKE IN THE WATER (water on the card; snowCardWaves.psh): a fine picture round the player, the snow trail's own size (kAvPxTrailSize texels of
	// kAvPxTrailCell), that the card steps as waves. The processor sends only where the window is, how far it moved, how much time to step, and this frame's bodies
	int wavesSize = 0;                          // the picture's texels a side; 0: none (not water, or no player yet)
	int wavesOriginX = 0, wavesOriginZ = 0;     // world x, z of the low corner of its texel (0, 0)
	int wavesShiftX = 0, wavesShiftZ = 0;       // texels the window moved since the card last took it
	int wavesSheet = 0;                         // the sheet the waves lie on: the water round the player's feet (AvPxBuildUp_WaterSheetAt); 0 the first
	double wavesOwed = 0.0;                     // seconds of waves the card hasn't stepped yet (held to a few steps: after a long frame the waves only lag)
	std::vector<AvPxBuildUpCardBody> bodies;    // this frame's, at most kAvPxCardMostBodies
	std::vector<AvPxWaterGlint> glints;         // WATER: this frame's lights that glint on it (water_glints.h): the burning flares nearest the player, at most
	                                            // kAvPxWaterMostGlints, the nearest first; sent up each frame, nothing read back
	long long bodiesPastCap = 0;
	float waveMm = 0.0f;                        // mm: the height of the bump a moving body carries (card_material.h waveMm, or -rendercardwave=); 0: bodies push nothing
};
extern AvPxBuildUpCard AvPxBuildUpCardInputs;

// THE MAP'S SUM, A DEVELOPER'S MEASURE (added 2026-12-27 for the AvP port; T1 of the water's sheets plan): with -dev -renderwatermapsum, AvPxBuildUp_Make writes
// once a level, right after the card's inputs are made, a SHA-256 of the map's cells, of the level's floors and of the card's inputs, and one sum for each of the
// card's lists. Two builds whose lines are the same make the same map and hand the card the same inputs, byte for byte: the proof that moving the map's making
// into a function of its own changed nothing. It reads only; it changes nothing
bool &AvPxBuildUp_MapSumAsked();

// THE MOVERS ARE FACES OF THE LEVEL (2026-12-29): with water, every track object's shape is on the water's list of the level's faces, where the game has it, by
// the level listing's own rules, and when one moves the map is made again over the cells its old and new places cover (AvPxBuildUp_RemakeWindow).
// A DEVELOPER'S CHECK, -dev -renderwatermapwindow: at the level's start, each listed track object with a track is taken to its track's far end, and the whole
// map made with it there is held against the map made with it where it stands and then made again over the window: every list of the card's (each sheet's cells,
// the table, the widths, the parts and the taps, the doors and the doors' under, the lips) number for number; every changed cell inside a window that names its
// list; and a window made again over an unchanged list must change nothing. One line a mover, with the window's ms and its moves; the map is left as the level
// starts. Called right after AvPxBuildUp_Make
bool &AvPxBuildUp_WindowCheckAsked();
void AvPxBuildUp_CheckWindow();

// THE MAP MADE AGAIN OVER A WINDOW (2026-12-29): the track object named (its strategy block's 8-letter name) is put on the water's list at place (world x, y, z),
// turned by turn (its turn's nine numbers, mat11 to mat33), and the map is made again by the same rules over the cells its old and new places cover; the card's lists are written again there and the window added to
// AvPxBuildUpCardInputs.windows, with where each place's water goes (moves). False, with nothing changed (all of it put back), when no such mover is listed, the
// map's or the card's lists are not the map's size, or the window or the card's lists could not be made from it (the log says why, once). The frame's call asks
// it (AvPxBuildUp_MoversFrameAsked, below), and the window check
bool AvPxBuildUp_RemakeWindow(char const name[8], int const place[3], int const turn[9]);

// THE MOVERS' PLACES MADE READY (2026-12-30; water_ready_places.h says why): at the level's start, after the whole map is made, every listed mover that goes along a
// track is taken to each step of it (water_track_steps.h) and the map made again there, and what each step makes of the cells it changes is kept. Two movers that
// can stand on one cell are taken to every pair of their steps. The map is left as the level starts, with as many sheets as any step needs, so the card's pictures
// are made once. LEFT AS THE LEVEL STARTS, each said in the log with why: a mover whose track goes round without end (ours, 2026-12-30: until one is measured by
// itself), one whose track has none or too many steps, three or more that share cells, and what is past the most makings a level's start may take.
// With the movers followed (AvPxBuildUp_MoversFrameAsked) or the window check asked; then the check also stands every mover at mixed steps and holds the map
// really made there against the one put together from what is kept
void AvPxBuildUp_MakeReadyPlaces();

// THE MOVERS EACH FRAME (2026-12-29; water_movers_frame.h): with water and the developer's word -dev -renderwatermoving, each frame of the build-up's step asks
// every listed mover where it stands and how it is turned, and one that moved has its window made again (AvPxBuildUp_RemakeWindow), at most one a frame, the
// movers that moved taking their turns round. Off without the word: a window costs the processor much until it is windowed itself. Never while the window
// check makes its own maps. One line every 120 frames says the movers that moved, the windows made, those left waiting, those refused and the frames' ms
bool &AvPxBuildUp_MoversFrameAsked();

// ONLY THE MOVERS NAMED (-dev -renderwatermovingonly=Door_01/Door_02, with -renderwatermoving; a '_' for a space, a '/' between two; empty: every mover): a
// developer's run may follow a door alone, so its water is seen without the cost of the others. A mover not named keeps the window it was listed with, wherever
// it goes: the map is wrong there, and the log says which are left out. Read as the level's movers are listed
std::string &AvPxBuildUp_MoversFrameOnly();

// The snow in the air over the lips: what has fallen off and not landed yet, by the cell it will land on, mm (the one map's size; empty without one).
// For the card's check, which lands its snow in the same step
void AvPxBuildUp_SnowInTheAir(std::vector<float> *byCell);

// At the level's start, after the roof maps (game.cpp), on the game's thread: a map for every weathered module and its edges, all dry
// The water or snow (layer: kAvPxBuildUpFlood or kAvPxBuildUpSnow) over a point (x, z, world units) of a floor (its place in AvPxBuildUpFloors),
// in world units: the cell under it, in whichever map holds it, when that cell landed on this floor; at the floor's edge, the nearest side cell that
// did. 0 when none did. For the drawing, at each corner of a floor (it reads every map: call it when a version changed, not per pixel)
float AvPxBuildUp_DepthAt(int floor, double x, double z, int layer);

// A LIST LET GO OF: emptied, and its memory given back (a cleared list keeps its room). Gives back how many bytes its room held: its own, not what its
// elements hold in turn. For the weather's lists at a level's end (AvPxWeather_LetGoOfTheLevel)
template <typename T>
inline long long AvPxLetGoOf(std::vector<T> &list)
{
	long long const bytes = (long long)list.capacity() * (long long)sizeof(T);

	std::vector<T>().swap(list);
	return bytes;
}

// THE BUILD-UP LET GO: everything a level's build-up made, emptied and its memory given back, and no weather: the maps, their floors, lips, walls, rocks and
// doors, the processor's own snow and water, the ground lookup, the trails and the bodies seen, the card's inputs (their number goes on, so the card takes the
// next level's map as a new one) and the water's columns. At the start of every making (AvPxBuildUp_Make) and at a level's end (AvPxWeather_LetGoOfTheLevel).
// Gives back the bytes its lists held (the maps and their per-cell lists, the card's inputs and the trail: the larger part, not every small list)
long long AvPxBuildUp_LetGo();

// THE BUILD-UP'S LEVEL NUMBER: moved on by every letting go (AvPxBuildUp_LetGo, at a level's end and at the start of every making), so whoever keeps a
// copy of one of the build-up's lists (flood_snow_view.h FloodSnowListKey) takes a next level's list for a new one, even at the same address and length
extern unsigned AvPxBuildUpLevel;

void AvPxBuildUp_Make();

// THE WEATHER LET GO AT A LEVEL'S END (Destroy_CurrentEnvironment, system.cpp): the card's pictures and the flood's buffers (renderer/shared), the cut's meshes and
// the sky's volumes, and the build-up. The next level's start makes each again (game.cpp) and nothing reads them in between, so the menus hold none of them.
// Says in the log how much of each it let go of
void AvPxWeather_LetGoOfTheLevel();

// THE SHEET OF THE WATER ROUND A PLACE (world units, y down): the one rule, water_under_cover.h AvPxUnderCover_SheetOfAPlace, over the floors of the place's cell (with a
// sheet a floor, the cell's own stack; else the map's two grounds), each marked a ceiling's back where the card's lists give its cell no share of the rain, and asked as the
// caller says (ask: its slack and its choices). -1 for none: no map or no water on the card this level, a place that is no number or off the map, and what the rule calls
// none. Asked for the eye by the look under the water, and for the player's feet by the waves
struct AvPxPlaceAsk;   // (water_under_cover.h)
int AvPxBuildUp_WaterSheetAt(double x, double y, double z, AvPxPlaceAsk const &ask);

// THE WATER'S SHEETS FOR THE DRAWING, when the card is handed the level's floors (every water level but the older two grounds'; water_floor_sheets.h): what the one water
// surface is laid by (avpx_rain_roofs_level.cpp MakeWaterSurface) for the level's one map: how many sheets; has[sheet x cells + cell] 1 where the cell has a floor on that
// sheet; y[sheet x cells + cell] that floor's real height (a number that is none where it has no floor there); sky[cell] the sheet of the cell's first face
// under the sky (0: the first faces keep the first sheet) or -1. The lists are the build-up's own and stay until the next level's map is made.
// False, and nothing given, when the card is handed the two grounds (-dev -rendercardtwogrounds, or floors that do not fit): the one water surface is then not laid, and no water is drawn
bool AvPxBuildUp_FloorSheets(int *sheets, const uint8_t **has, const float **y, const int32_t **sky);
// THE TABLE OF NEIGHBOURS over those sheets, for the corners of the one water surface (water_corner_places.h): for each place (sheet x cells + cell) and each of its
// four sides (toward +x, -x, +z, -z) the place the water passes to, or -1; *count is how long the list is (the map's cells x the sheets x 4). True exactly when
// AvPxBuildUp_FloorSheets is, and the list is that long; the list is the build-up's own and stays until the level's floors are made again
bool AvPxBuildUp_FloorNeighbours(const int32_t **next, size_t *count);

// THE GROUND UNDER THE SKY, the one the snow balls test their edges by, kept from AvPxBuildUp_Make for the level: the y (world units, y down) of the
// first face a line from the sky meets at (x, z). False where there is none to find (no snow map made, a place that is no number or off the map, no
// face there)
bool AvPxBuildUp_GroundAt(double x, double z, double *groundY);

// A MODULE'S LID, by the build-up's own rule (the one its line from the sky goes by): a face looking down (up false) at height y over (x, z) that lies on the box
// top of a module the level's own record makes rain (module_lid.h). The level's makers close some modules with one; from the sky it is met first, and the line
// goes on down past it. Here for whoever else must read the sky the same way (the exact cut takes such lids out of its covers): one rule, one place
bool AvPxBuildUp_IsModuleLid(double x, double z, double y, bool up);
// WHETHER A FLOOR IS THE BACK OF A CEILING WHOSE WATER IS NOT DRAWN (2026-12-23): one of AvPxBuildUpFloors that the build-up found by meeting a one-sided roof
// from behind (its seenFromBelow), ON A LEVEL WHOSE OWN RECORDS NAME NO RAINING MODULE (module_lid.h AvPxModuleLid_BackIsHidden says why: such a level is all
// indoors and that floor is its shell's outside; on a level with records of its own it is a shelter under an open sky and keeps its water). The water's ground is
// not laid on such a floor and no veil of water hangs from its edge: both ask HERE, so the two cannot come to disagree. False for a number that is no floor
bool AvPxBuildUp_FloorIsACeilingsBack(int floor);
// WHAT THE WATER'S TWO SHEETS ARE WHERE THE PLAYER STANDS, written to the log (the console's WATERPROBE, d3d_render.cpp): the cell, its grounds and where each one's
// water passes to, the four cells beside it as fully, and a little map of the cells round it: what -rendersnowprobe= writes at a level's start, for any place and
// at any time, so "the water does not go there" can be named from a player's own log. False when there is nothing to tell (no water on the card, no player)
bool AvPxBuildUp_TellUnderCoverAtPlayer();

// Whether the floor really drops away at an edge (x, z) whose own height is edgeY, going out along the flat unit way (outX, outZ): the ground
// kAvPxEdgeLookOut out lies kAvPxEdgeDropsFrom or more below edgeY. False where no ground is found out there. The balls (their lip balls) and the
// dusty stream's lips (snow_stream.h) ask this one test, on this one ground
bool AvPxBuildUp_DropsAway(double x, double z, double edgeY, double outX, double outZ);

// Each frame, on the game's thread: seconds of game time. Fills, runs off and drops at edges; bumps version on each module that changed
void AvPxBuildUp_Step(double seconds);

// Whether this level's card build-up is WATER (card_material.h): asked for, with rain, the card and the cut. Decided at the level's start. The drawing then draws the card's field as water and
// leaves out what is snow's alone (the wall coat, the balls, the stream, the prints and the old flood layer's own drawing)
bool AvPxCardWater_On();

// The rain this level's card water fills with, in mm an hour: the table's own rain times the build-up's multiplier, the very number the card is fed (0 when the level's
// build-up is not water on the card). The rain drawn in the air reads it, so the two go together (card_material.h AvPxRain_LookFor). It is the last level's until the
// next level's build-up is made; the rain's draw runs only while a level's raining modules are on screen, and takes a look from it, never a place in memory
double AvPxCardWater_RainMmPerHour();

// The card material in use this level (card_material.h): snow unless water was asked for and could be had
int AvPxCardMaterial_Now();
