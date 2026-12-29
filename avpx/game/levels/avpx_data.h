// avpx_data.h: AvPx's own data in a level, the AVPXDATA chunk, and the first kind read from it, water surfaces (AVPXWATR).
// (Frost, 2026-11-29; the design is AvP-docs/director/design-frost-ghost-chunk.md.)
//
// A level made for AvPx can carry one AVPXDATA chunk at its top level, holding records of any kind. Steam's AvP has no reader for it, so it
// keeps it as plain bytes and never looks inside: the level plays there as it always did. Only AvPx reads it, and it reads it as hostile
// input (Tao 3): every size and value is checked before it is used. The owner's ruling (2026-11-29): bad AvPx data never stops a level.
// A record that fails a check is LEFT OUT, the level plays without it, as Steam's AvP plays it, and one line in the log says why.

#pragma once

#include <vector>

#include "ship_record.h"   // a level's ships in the sky (AvPxData_Ships)

// The most water surfaces a level can have; past this, the rest are left out
int const kAvPxWaterMostSurfaces = 64;

// The card draws water as tiles of one grid, kAvPxWaterTileSquares squares across and deep (128 x 128 corners: AvPxWater_DrawOnCard). A
// surface that would need more than kAvPxWaterMostTiles of them, or a level whose surfaces together would (AvPxRules::WaterTilesInBudget,
// 2026-12-04), gets bigger squares instead: a guard for a hostile file, as the whole of
// Stranded is 30 tiles
int const kAvPxWaterTileSquares = 127;
int const kAvPxWaterMostTiles = 4096;

// One water surface: a flat, world-aligned rectangle at one height (the owner: never turned)
struct AvPxWaterSurface
{
	int xMin, zMin, xMax, zMax;   // the rectangle, in world units: the record's own, cut to the level's box if it went past it
	// The record's own rectangle, as the file gives it, before that cut: the texture is laid over this one, so a surface cut to the level looks
	// just as the same surface would whole (Melanikus (Drake), 2026-11-29, the owner's "AvPx trims it")
	int textureXMin, textureZMin, textureXMax, textureZMax;
	int y;                        // the surface's height
	int textureRepeat;            // the texture repeats every this many units; 0: stretched once over the surface, as stock water is
	int texture;                  // the level's own image number for its texture
	int square;                   // the corners' spacing on the card: the record's quad_size, stock's 500 units by default (larger only past
	                              // kAvPxWaterMostTiles tiles)
	int rippleSpread, rippleFade; // how fast its rings spread and fade, in percents of stock's 2400 units and 50 a second, 25 to 400 (the record's
	                              // ripple_spread and ripple_fade, 100 by default; AddRippleAt). Added 2026-12-04 for the AvP port
	int swellSpeed;               // how fast its two waves run, in percent of stock's, 25 to 400 (swell_speed, 100 by default; AvPxWaterCard::SwellPhase)
	int height;                   // how high its waves and rings stand, in percent of stock's, 25 to 400 (the record's height, version 3, 100 by default;
	                              // water.vsh). Added 2026-12-04 for the AvP port
	int floorDepth;               // its FLOOR: how far below the surface a trough may go, in units, 1 to 2^24 (the record's floor_depth, layout 4,
	                              // AvPxRules::kWaterFloorDepth's 800 by default; water.vsh's c212 y). Added 2026-12-05 for the AvP port
	int sharpness;                // its SHAPE: its waves' and rings' sine to this power, in percent, 25 to 400 (the record's sharpness, layout 5, 100
	                              // by default: the sine itself; water.vsh's c212 z). Added 2026-12-05 for the AvP port
	int ringEdge;                 // how much each of its rings eases to nothing at its rim, in percent, 0 to 100 (the record's ring_edge, layout 5,
	                              // 0 by default: none; water.vsh's c212 w). Added 2026-12-05 for the AvP port
	int windDirection;            // its WIND: the way it blows toward, 0 to 359 degrees from +z toward +x (the rain's way), and its strength, 1 to 100;
	int windStrength;             // strength 0 is no wind of its own: the card then uses the console's (the record's wind_direction and wind_strength,
	                              // layout 6, read and held real by AvPxRules::WaterRecordWhy; d3d_render.cpp AvPxWater_SurfaceSea). Added 2026-12-05
	                              // for the AvP port
	int windSize;                 // its wind's SEA SIZE, 0 to 1000 (avpx_water_card.h WindSea; 0 the sea as it was), only with a wind of its own (the
	                              // record's wind_size, layout 6). Added 2026-12-05 for the AvP port
	bool colourFromPicture;       // what its COLOUR is made of, boxes that add up (the record's colour_flags, layout 6; all three by default; the light
	bool colourFromBehind;        // on it always counts): its own picture, what is behind it as lit, and a tint over it;
	bool colourFromTint;
	int tintRed, tintGreen, tintBlue;   // the tint, 0 to 255 each (120 170 255 by default),
	int tintAmount;               // and how much it counts, 0 to 100 percent (15 by default);
	int viewDistance;             // how far one sees under it, in units (millimetres), 500 to 100,000 (6000 by default). Each held real by
	                              // AvPxRules::WaterRecordWhy, so nothing that draws them checks them again. Added 2026-12-05 for the AvP port
	int tilesX, tilesZ;           // how many tiles of kAvPxWaterTileSquares x kAvPxWaterTileSquares squares it is drawn as, across and deep
	std::vector<struct module const *> modules;   // the modules holding part of it: it is drawn while one of them is on screen. Kept as the modules
	                                              // themselves, not their numbers: the game numbers its modules (m_index) only after the level is read
	std::vector<float> floorBase;   // THE FLOOR'S BAKED LIGHT under it at every corner of its tiles: red, green and blue from 0 to 1, x the fastest,
	                                // (tilesX + 1) x (tilesZ + 1) corners; empty when it has none. Worked out as the level is read (projload.cpp
	                                // WaterFloorBase), sent four a tile to the water lit per pixel (lightWater.vsh FloorBase). Added 2026-12-05 for the AvP port
	std::vector<int> tileModulesFrom;   // THE MODULES UNDER EACH OF ITS TILES: tile (tx, tz), number t = tz x tilesX + tx, lies over the modules
	std::vector<int> tileModules;       // tileModules[tileModulesFrom[t]] to tileModules[tileModulesFrom[t + 1] - 1], each a place in modules above;
	                                    // tilesX x tilesZ + 1 starts, or none. Worked out as the level is read (projload.cpp WaterTileModules); the card
	                                    // draws a tile only while one of them is on screen, and never one over none (d3d_render.cpp
	                                    // AvPxWater_TileModuleOnScreen). Added 2026-12-05 for the AvP port
	int tileModulesReach;               // how far each way, in units, the tiles' rectangles were widened for those lists: the most the wind's sea can
	                                    // carry a corner sideways at its height and sharpness (avpx_water_card.h WindSea), plus one. Added 2026-12-05
	                                    // for the AvP port
};

extern AvPxWaterSurface AvPxWaterSurfaces[kAvPxWaterMostSurfaces];
extern int AvPxWaterSurfaceCount;

// RAIN, AVPXRAIN version 1 (the owner, 2026-11-29: "So rain would be really a module flag", "Inside each ticked module", "Everything stock
// does"; the layout is Drake's, AvP-docs/review/rain-module-flag-drake.md section 3, agreed with Frost). One record for each module that
// rains: while that module is on screen it rains inside the module's own box, as Colony's rain looks (D3D_DrawParticle_Rain), at Colony's
// density, from AvPx's own drops. The stock rain's drops (RainDropStorage, particle.cpp) are never used, so Colony's rain is untouched.
// VERSION 2 (the owner, 2026-11-30: "Per raining room", in drops per 100 square metres; Drake's bytes, agreed with Frost and Dietrich) adds each
// module's own intensity; a version 1 record keeps Colony's density.
// IN THE WORLD, ON THE CARD (the owner, 2026-11-30: "I want it absolute-space", up to 1000 drops per 100 m2): every raining module keeps its drops
// over its whole area, at its own intensity, in one buffer on the card made once a level; rain.vsh moves and draws them, thinning the far ones out
// between kAvPxRainAllDrawn and kAvPxRainNoneDrawn; never the main list (d3d_render.cpp AvPxRain_Draw, AvPxRain_DrawOnCard).
int const kAvPxRainMostModules = 1024;   // records past this are left out (a stock level has at most 608 modules)
int const kAvPxRainMostDrops = 131072;   // the level's drops, every raining module together: 393,216 corners, 12 MB on the card at most
int const kAvPxRainAllDrawn = 30000;     // every drop drawn out to 30 m from the camera
int const kAvPxRainNoneDrawn = 120000;   // fewer and fainter further out, and none past 120 m

struct AvPxRainModule
{
	struct module const *module;             // the module that rains: only compared with the modules on screen, never read through
	int index;                               // its object's index (OBJHEAD1 index_num), so a second record for it can be found
	int xMin, yMin, zMin, xMax, yMax, zMax;  // its box in world units: a drop is born at yMin (the top) and dies past yMax or out of x, z
	int intensity;                           // version 2: drops per 100 square metres in hundredths (1 to 100000); 0 for version 1 (Colony's density)
	int windDirection, windLean;             // version 3 (wind per room): toward (degrees 0-359 from +z toward +x), lean (0-30); windLean -1: stock's drift
	int firstDrop, drops;                    // its own drops in AvPx's pool: firstDrop to firstDrop + drops - 1, always inside the pool. Shared out
	                                         // by its box when read, then again per open sky when the drops are made (d3d_render.cpp RainWorld_Make)
};

extern AvPxRainModule AvPxRainModules[kAvPxRainMostModules];
extern int AvPxRainModuleCount;
// How many of them, the first ones, the level's OWN records named (AVPXRAIN); the rest have weather because it was put on every module (a launch word, or the
// level's weather record). Only a module its maker made rain can have a lid on its box top (avpx/game/weather-water/module_lid.h)
extern int AvPxRainModulesByRecord;

// WATERFALLS, AVPXFALL version 1 (the owner, 2026-11-29: "Curtain + spray at foot", "World-aligned", "Yes, ripples", "Its own sound"; the
// layout is Dietrich's, agreed with Frost: 13 whole numbers, then a 128-byte texture name as a water surface's). A see-through picture
// sheet hangs straight down from a lip along x or z, the picture running down it; spray rises where it lands, and where it lands in an
// AvPx water surface it makes ripples. It does nothing to play, as stock's waterfall doesn't.
int const kAvPxFallMost = 16;               // waterfalls a level can have; past this, the rest are left out
int const kAvPxFallMostSprayDrops = 1000;   // AvPx's own spray drops, every fall together: never the game's 5000 particles. With
                                            // those, the particle list's room (6144 of 4 corners) still holds every one

struct AvPxFall
{
	int along;                    // 0: the lip runs along x, at z = at; 1: it runs along z, at x = at
	int from, to, at;             // the lip, cut to the level's box
	int topY, bottomY;            // the sheet's top (the lip's height) and its foot, cut to the level's box (y grows downwards)
	int pours;                    // +1 or -1: the side of the other axis it pours to, where the spray is thrown
	int scroll;                   // how fast the picture runs down, in units a second
	int alpha;                    // 0 to 255, 255 solid
	int spray;                    // 1: spray at the foot
	int textureRepeat, texture;   // as a water surface's: 0 stretches the picture once over the sheet
	// The record's own sheet, before the cut: the picture is laid over this one, so a cut sheet looks as it would whole
	int textureFrom, textureTo, textureTop, textureBottom;
	int water;                    // the AvPx water surface the foot lands in (its place in AvPxWaterSurfaces), or -1: no ripples
	int firstDrop, drops;         // its spray drops in AvPx's pool: firstDrop to firstDrop + drops - 1, inside kAvPxFallMostSprayDrops
	std::vector<struct module const *> modules;   // the modules the sheet passes through: it is drawn while one of them is on screen
};

extern AvPxFall AvPxFalls[kAvPxFallMost];
extern int AvPxFallCount;

// TRACK OBJECTS THAT CARRY THEIR RIDERS, AVPXRIDE version 1 (the owner, 2026-12-02: "animate an APC or a dropship arriving with AvPx players
// while AvP players have to walk"; the record: AvP-docs/review/avpxride-record-frost.md; avpx_ride.h). One record for each track object a mapper
// flagged: it sets the object's carriesRiders (bh_track.h) as the level loads, in a game played alone. Added 2026-12-02 by Melanikus (Frost)
int const kAvPxRideMost = 32;   // records past this are left out (a stock level has at most 38 track objects, and none is flagged)

// While the level loads (copy_rif_data, its CCF_ENVIRONMENT part), once its modules and pictures are made and before InitNPCs lets its file
// go: reads the level's AVPXDATA into the tables above, and writes to the log what it read and what it left out. A restart of the same
// level loads nothing again, so the tables stay as they are
struct _RifHandle;
void AvPxData_ReadLevel(struct _RifHandle *level);

// A LEVEL'S AVPX TABLES FORGOTTEN (projload.cpp; added 2026-12-06 for the AvP port): the water surfaces, the waterfalls, the rain and the
// riders, with the level's pictures and name, and its own sun and sky given back. At a level's end (system.cpp Destroy_CurrentEnvironment),
// before its modules and pictures go, and at the start of every level's read. A frame drawn in between finds counts of 0, and reads nothing
// of the level that went
void AvPxData_ForgetLevel();

// THE LEVEL EDITOR'S READ AGAIN, after each of its edits (projload.cpp): the water surfaces and waterfalls made again from the AVPXDATA the editor
// now holds (its records, in the file's order, as the level's chunk holds them), by the load's own readers and checks; the rain stays as the load
// read it, and so do the falls' sounds. Editor only: the game never calls it. Added 2026-12-01 by Melanikus (Vasquez)
void AvPxData_ReadWaterAgain(char const *data, int bytes);

// THE LEVEL EDITOR'S READ AGAIN OF THE LEVEL'S OWN SUN, after each edit of it (projload.cpp; added 2026-12-06 for the AvP port): the same
// AVPXDATA bytes as AvPxData_ReadWaterAgain's. The sun the level put on is taken off (the sky as it was before the level), and its AVPXSUNS
// record, if it has one, is read by the load's own reader (SunSettings::Read: the editor's bytes are trusted no more than a file's) and put
// on, under the same launch words. Only the sun: the water, the falls, the rain and the riders are AvPxData_ReadWaterAgain's or the load's
void AvPxData_ReadSkyAgain(char const *data, int bytes);

// THE LEVEL EDITOR'S READ AGAIN OF THE LEVEL'S SHIPS, after an edit of one (projload.cpp; added 2026-12-14 for the AvP port): the same
// AVPXDATA bytes as AvPxData_ReadWaterAgain's. The ships the level had are forgotten, and its AVPXSHIP records read as the load reads them
// (ShipRecord::Read: the editor's bytes are trusted no more than a file's) and held to the star system as it is now. Only the ships: the sun
// and the star system stay on as they are, their clock running on. Editor only: the game never calls it
void AvPxData_ReadShipsAgain(char const *data, int bytes);

// THE LEVEL'S SHIPS IN THE SKY (AVPXSHIP, ship_record.h; added 2026-12-14 for the AvP port): each one read and kept within the level's
// limits, its parent a body of the level's star system that its orbit clears, in the records' order; empty with none, or with no star
// system. For the sky's drawing: their places and facing from ShipRecord::OffsetKm and FacingFor, at the sky's clock
std::vector<ShipRecord::Ship> const &AvPxData_Ships();

// A PICTURE THE LEVEL EDITOR ADDED TO THE LEVEL'S LIST after the load (Texture Map's import, a picker's pick; Frost's NIT 3 on afaa0a1a): its name, as the list
// names it, and the image it was loaded as, kept with the level's own (projload.cpp KeepLevelPictures), so the read again finds it as a picture of the level's,
// and a water or a fall that takes it is drawn at once. A name kept already, an image that isn't one (-1 or less), or no name: nothing. Editor only: the game
// never calls it. Added 2026-12-01 by Melanikus (Vasquez)
void AvPxData_KeepLevelPicture(char const *name, int image);

// When the level's pictures go (release_rif_bitmaps): lets go of the stock water pictures the level's surfaces asked for
void AvPxWater_ReleasePictures();

// AvPx's built-in stock water pictures, picked by a record's number, 1 to 5, never by a name from the file (Tao 3). They load in d3d_hud.cpp,
// beside the stock water's own pictures, so the level loader opens a picture in one place only, load_rif_bitmap, where a name from the file
// is checked first (level_file_name_test). The path, for the log ("" past 1 to 5); the picture, made once a level (-1 when it can't be);
// and letting go of the ones made
char const *AvPxStockWater_Name(int stock);
int AvPxStockWater_Picture(int stock);
void AvPxStockWater_Release();

// Each frame, after the landscape: each surface one of whose modules is on screen does what stock water does (CheckForObjectsInWater:
// ripples, fire put out, flares float, splash sounds, the cloak), and is marked to be drawn
void AvPxWater_Draw();

// In the frame's last drawing, after the see-through polygons (ExecuteBuffer): the surfaces marked are drawn on the card (water.vsh)
void AvPxWater_DrawOnCard();

// THE WATER'S HEIGHT AT A POINT, for the view's waterline (added 2026-12-05 for the AvP port; d3d_render.cpp): surface s's water at world (x, z), in
// world y, as the card draws it this frame (the wind's sea or stock's two waves, the wind's sideways moves, every ring, at its height, never
// deeper than its floor); false, with *y untouched, for a surface that isn't one or a point outside its rectangle. And the most its water can
// stand off its still y this frame, up or down, in *most. Before or after the card draws the frame's water, they read the same clocks
bool AvPxWater_SeaYAt(int s, double x, double z, double *y);
bool AvPxWater_SeaMost(int s, double *most);

// Each frame, after the landscape and before the water: which raining modules are on screen (their drops are drawn in the frame's last drawing),
// and the rain's clock. Never the main list. Its log line, every 300 frames, gives the modules on screen, the drops drawn, the milliseconds and
// the frames' early flushes (which must be 0)
void AvPxRain_Draw();

// At the level's start, right after its roof maps are made (game.cpp): the rain's own buffer on the card made, every drop of the level in it
void AvPxRain_MakeOnCard();

// In the frame's last drawing, after the water: the drops of the raining modules on screen, from the rain's own buffer on the card (made once a
// level), moved and drawn by shaders/rain.vsh
void AvPxRain_DrawOnCard();
void AvPxDrips_DrawOnCard();   // the drips at edges (d3d_render.cpp), drawn right after the rain and the snow: a look only (the rain and snow proof of concept)

// In the frame's last drawing, just before the rain: the flood, the snow and the bridge strips of the rain and snow proof of concept (renderer/shared/flood_snow_draw.cpp;
// Direct3D 9 only, for now: any other renderer draws none of it)
// At the level's start, right after its build-up maps are made (game.cpp): every one-time part of the flood and the snow made then, not on the first frame
// The snow's build-up on the card (renderer/shared/snow_card_draw.cpp; -dev -rendersnowcard, snow_card.h): each frame just before the snow is drawn, the
// steps the build-up counted, taken on the card; and after the drips, the corner view that checks the card's snow against the processor's.
// THE DEVELOPER'S MEASURE OF THE WATER'S FLOW (AvPxSnowCard_TellWaterFlow; weather-water/water_flow_tell.h has the sums): written to the log: how much water each
// of the two sheets holds, the rain, and for every pair that joins the sheets (a way in, a fall) what it passes now against what a weir of its head would pass;
// with atAPlace, the water and the flux of the cell at world (atX, atZ) and the four beside it too. THE ONE DOWNLOAD: it copies the water and its flux off the
// card, once each time it is asked (the console's WATERPROBE; every 300 frames of a run made with -dev -rendersnowprobe=x,z). The game's drawing and steps never
// ask it. False, and one line saying why, when there is nothing to measure
#ifdef USE_D3D9
void AvPxFloodSnow_DrawOnCard();
void AvPxWaterColumn_DrawOnCard();   // the water falling from each water source to the floor it pours onto (flood_snow_draw.cpp; water_column.h), right after the flood and the snow: a look only
void AvPxFloodSnow_MakeOnCard();
bool AvPxFloodSnow_CanDraw();   // whether the card's flood, snow and water can be drawn at all (flood_snow_draw.cpp: asked before their water is read for a look)
bool AvPxWaterSurface_CanDraw();   // whether the one water surface can be drawn on this machine (flood_snow_draw.cpp: asked by the cut before it leaves the later sheets' grounds unbuilt)
void AvPxSnowCard_Step();
void AvPxSnowCard_DrawCheck();
bool AvPxSnowCard_TellWaterFlow(bool atAPlace, double atX, double atZ);
// THE LEVEL'S END (avpx_weather_buildup.h AvPxWeather_LetGoOfTheLevel): the card's pictures (snow_card_draw.cpp) and the flood's buffers and pictures
// (flood_snow_draw.cpp) let go of, each giving back the bytes they held on the card; the next level makes them again
long long AvPxSnowCard_LetGo();
long long AvPxFloodSnow_LetGo();
#else
inline void AvPxFloodSnow_DrawOnCard() {}
inline void AvPxWaterColumn_DrawOnCard() {}
inline void AvPxFloodSnow_MakeOnCard() {}
inline bool AvPxFloodSnow_CanDraw() { return false; }
inline bool AvPxWaterSurface_CanDraw() { return false; }
inline void AvPxSnowCard_Step() {}
inline void AvPxSnowCard_DrawCheck() {}
inline bool AvPxSnowCard_TellWaterFlow(bool, double, double) { return false; }
inline long long AvPxSnowCard_LetGo() { return 0; }
inline long long AvPxFloodSnow_LetGo() { return 0; }
#endif

// THE WATER AT A PLACE, AS THE DEVELOPER'S MEASURE LAST READ IT (hudson's waterwatch=, hudson_plan.h). Each measure above keeps what it copied off the card: the
// cells and the water of every sheet. This reads one place in that copy (water_flow_tell.h AvPxFlow_WaterAt). Nothing more is read off the card for it, so a run
// has these numbers only as often as its measures come (every 300 frames with -dev -rendersnowprobe=x,z). measure: which measure it was, counted from 1 as the game
// runs (0: none kept); steps: the card's steps then. False when no measure of this level's map is kept, or the place is off its map
struct AvPxFlowWaterAt;
#ifdef USE_D3D9
bool AvPxSnowCard_MeasuredWaterAt(double atX, double atZ, AvPxFlowWaterAt *found, long long *measure, long long *steps);
#else
inline bool AvPxSnowCard_MeasuredWaterAt(double, double, AvPxFlowWaterAt *, long long *measure, long long *steps) { *measure = 0; *steps = 0; return false; }
#endif

// Each frame, after the rain and before the water: every waterfall one of whose modules is on screen is marked to have its sheet drawn,
// its picture run down, its spray moved and drawn, and its ripples made
void AvPxFall_Draw();

// In the frame's last drawing, just before the water: the sheets marked are drawn on the card (shaders/waterfall.vsh), each in one draw.
// Never the main list
void AvPxFall_DrawOnCard();

// After AvPx's waterfalls, each frame: what the frame draws after this point is measured from here, in its last drawing (AvPx writes nothing
// to the main list now: its water, rain and waterfall sheets are all drawn on the card)
void AvPxMainList_NoteTheEnd();

// A new level: the log names its early flushes again, up to the most a level (d3d_render.cpp)
void AvPxEarlyFlushLines_Forget();

// When a level's waterfalls are read: every spray drop is made new, so each is born again the first time it is drawn
void AvPxFall_ForgetSpray();

// At a level's end and the start of every read (AvPxData_ForgetLevel; added 2026-12-06 for the AvP port): no water surface, and none of its
// modules, is marked as on screen. The marks are set by each frame's HUD pass (AvPxWater_Draw), so until a level's first pass they were the
// last level's, and the frame's last drawing (AvPxWater_DrawOnCard) drew by them
void AvPxWater_ForgetMarks();

// When a level's rain is read: AvPx's pool is made again with this many drops (0 to kAvPxRainMostDrops; anything else makes none), every one new,
// so each is born, at a random height, the first time it is drawn
void AvPxRain_ForgetDrops(int drops);
