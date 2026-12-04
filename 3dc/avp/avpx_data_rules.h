// avpx_data_rules.h: THE RULES AvPx's AVPXDATA READERS KEEP, with no game around them, so a unit test can reach every one (Bishop's Tao 3 card, 2026-11-29: "a
// DETERMINISTIC unit test of AvPx's AVPXDATA readers on hostile records"). Moved, word for word and in their own order, out of projload.cpp's TakeWater, TakeRain,
// TakeFall and AvPxData_ReadLevel (Frost's readers, Drake's water trim fb8a9532; Frost's OK on the move, 2026-11-29) by Melanikus (Dietrich). What stays in
// projload.cpp is only what needs the game: the level's chunks and objects, its module array (turned into Box lists here), its pictures, and the log.
//
// EVERY FUNCTION HERE gives back the words the log has always said for the first rule a record breaks ("" when it keeps every rule), so projload.cpp's LeftOut
// writes exactly the lines it wrote before (the move's proof: every "AvPx data, ..." line the same, byte for byte, on four levels before and after).
// A reader's checks come in PHASES where the game must look between them (a record's picture is looked up after its own numbers and before its place), so the
// first rule broken is still the one the log names.
//
// HOSTILE BYTES (Tao 3): a record is read only through IntAt (copied out: any byte, any alignment) and only after its size is known to be exact; every place
// is held within +-kFarthest before any sum is made with it; every sum that could pass 32 bits is done in 64.
#pragma once

#include <string>
#include <vector>

namespace AvPxRules
{
	int const kFarthest = 1 << 24;                          // every coordinate within +-2^24 before any sum, so no width, area or count can overflow
	int const kNameBytes = 128;                             // AVPXWATR's and AVPXFALL's texture field: a name, a NUL, then zeros
	int const kWaterBodyBytes = 4 * 8 + kNameBytes;         // 160 (172 with the heading)
	int const kWaterBodyBytesV2 = kWaterBodyBytes + 4 * 4;  // version 2: 176 (188), version 1's and then quad_size, ripple_spread, ripple_fade, swell_speed
	int const kWaterSquare = 500;                           // quad_size 0 (and version 1): squares of 500 units, half a metre, stock water's own size
	int const kWaterLeastSquare = 100;                      // and any other quad_size is held from 100 to 1000 units
	int const kWaterMostSquare = 1000;
	int const kWaterLeastPercent = 25;                      // ripple_spread, ripple_fade, swell_speed: 0 (and version 1) is stock's 100 percent,
	int const kWaterMostPercent = 400;                      // any other is held from 25 to 400 (AvPxWaterCard::HeldPercent holds them the same way)
	int const kFallBodyBytes = 13 * 4 + kNameBytes;         // 180 (192)
	int const kRainNameBytes = 64;
	int const kRainBodyBytes = 4 + 4 + kRainNameBytes;      // version 1: 72 (84)
	int const kRainBodyBytesV2 = kRainBodyBytes + 4;        // version 2: 76 (88), version 1's and then its intensity
	int const kRainBodyBytesV3 = kRainBodyBytesV2 + 8;      // version 3: 84 (96), version 2's and then its wind: direction, lean (wind per room)
	int const kRainMostLean = 30;                           // a wind's lean, degrees from straight down, at most (the owner, 2026-11-30: "30º max")
	int const kRainLeastIntensity = 1;                      // version 2's intensity, drops per 100 square metres in hundredths: 0.01 at least
	int const kRainMostIntensity = 100000;                  // and 1000 at most (ten a square metre; the owner, 2026-11-30: "I meant 1000"); more is
	                                                        // held at this, with its log line
	int const kRainMostPool = 1 << 20;                      // RainDrops' pool held at this (the game's is 40,000), so its share sums stay inside 64 bits
	long long const kRainAreaPerDrop = 41000000;            // Colony's density: 999 drops over its 40,872 square metres (Drake's s1), square units

	// A 4-byte number at a byte offset, copied out, so a record that starts at any byte is read safely
	int IntAt(char const *bytes, int at);

	// A chunk's 8-letter name as the log can show it: a byte that isn't plain ASCII is written as \xNN
	std::string Shown(char const *name);

	// A name from the file as the log can show it: a byte that isn't plain ASCII is written as ?
	std::string Plain(char const *name, int bytes);

	// A module's box in the world: m_world plus m_minx .. m_maxz, in 64 bits
	struct Box
	{
		long long low[3];
		long long high[3];
	};

	// THE WALK of AVPXDATA's bytes (AvPxData_ReadLevel): each record in the file's order. kind: 'W' AVPXWATR, 'R' AVPXRAIN, 'F' AVPXFALL, 'C' AVPXRIDE, to be read; 0 when it is
	// left out here, and then `what` and `why` are the log's words. A size that can't be real (chunk.hpp's ChildChunkFits, the loader's own test) ends the walk:
	// nothing after it can be found
	struct Found
	{
		int record = 0;              // from 1
		char kind = 0;
		int version = 0;
		char const *body = nullptr;  // after the 12-byte heading
		int bytes = 0;               // the body's size
		std::string what;            // the record as the log names it, when left out here
		std::string why;
	};

	std::vector<Found> Walk(char const *start, int total);

	// AVPXWATR (TakeWater). Phase 1, the record alone: version (1 or 2), size (exactly that version's), the cap, its numbers, its name. *out is the
	// record when it passes
	struct WaterRecord
	{
		int xMin = 0, zMin = 0, xMax = 0, zMax = 0, y = 0, repeat = 0, stock = 0;
		std::string name;            // with stock 0: 1 to 127 plain letters; else empty
		// VERSION 2 (added 2026-12-04 for the AvP port): the size of its squares on the card, in units, and how fast its rings spread and fade
		// and its two waves run, in percents of stock's. Version 1, or a 0, keeps stock's; a number past its bounds is held at the bound, the
		// record is kept, and held says so
		int square = kWaterSquare;
		int spread = 100, fade = 100, swell = 100;
		std::string held;            // "", or the log's words for each number held at a bound, joined by "; "
	};

	std::string WaterRecordWhy(int version, char const *body, int bytes, int surfacesSoFar, int mostSurfaces, WaterRecord *out);

	// Phase 2, after its picture: anyModules is the module array holding any entry at all; boxes are its real modules' (mtype_module, not infinite), in the array's
	// order. Its y inside the level's box, its rectangle cut to it, and the modules it lies in (indices into boxes)
	// cut is true once the surface is cut to the level's box: then *out holds the cut even when no module holds it (TakeWater logs the trim BEFORE that check,
	// so the log names both, in that order)
	struct WaterPlace
	{
		bool cut = false;
		int xMin = 0, zMin = 0, xMax = 0, zMax = 0;   // cut to the level's box
		bool trimmed = false;                         // the cut changed it
		long long least[3] = { 0, 0, 0 }, most[3] = { 0, 0, 0 };   // the level's box
		std::vector<int> modules;
	};

	std::string WaterPlaceWhy(WaterRecord const &r, bool anyModules, std::vector<Box> const &boxes, WaterPlace *out);

	// AVPXFALL (TakeFall). Phase 1, the record alone
	struct FallRecord
	{
		int along = 0, from = 0, to = 0, at = 0, top = 0, bottom = 0, pours = 0, scroll = 0, alpha = 0, spray = 0, repeat = 0, stock = 0;
		std::string name;
	};

	std::string FallRecordWhy(int version, char const *body, int bytes, int fallsSoFar, int mostFalls, FallRecord *out);

	// Phase 2, after its picture: boxes are the real modules' (none: "the level has no modules"). The sheet cut to the level's box and the modules it passes through
	struct FallPlace
	{
		int from = 0, to = 0, top = 0, bottom = 0;   // cut
		std::vector<int> modules;
	};

	std::string FallPlaceWhy(FallRecord const &r, std::vector<Box> const &boxes, FallPlace *out);

	// AVPXRAIN (TakeRain). Phase 1, the record alone: version (1 or 2), size (exactly that version's), the cap, the object index (0 to mostIndex), the name,
	// version 2's intensity (at least 1; past 10000 held at 10000, its words in held), an index no earlier record named
	struct RainRecord
	{
		int index = 0;
		std::string name;            // 1 to 63 plain letters
		int intensity = 0;           // version 2: drops per 100 square metres in hundredths, 1 to 10000 (the owner, 2026-11-30: "Per raining room"). 0 for
		                             // version 1, which keeps Colony's density exactly (kRainAreaPerDrop), so every level made before it rains as it did
		std::string held;            // "", or the log's words when a version 2 intensity past 10000 was held at 10000 (the record is kept)
		int windDirection = 90;      // version 3 (wind per room): the compass way it blows TOWARD, degrees 0 to 359 from +z toward +x (90: +x, stock's)
		int windLean = -1;           // version 3: degrees from straight down, 0 to kRainMostLean; -1: stock's drift (versions 1 and 2)
		std::string windHeld;        // "", or the log's words when a version 3 wind couldn't be real and the rain falls straight down (kept)
	};

	std::string RainRecordWhy(int version, char const *body, int bytes, int modulesSoFar, int mostModules, int mostIndex, std::vector<int> const &earlier,
	                          RainRecord *out);

	// Phase 2, the object with that index as the level's list has it: found, isModule (its module flag set, its placed flag clear, and a number of its own from
	// copy_rif_data), its name field (objectBytes long, ended by a NUL or its end)
	std::string RainObjectWhy(RainRecord const &r, bool found, bool isModule, char const *objectName, int objectBytes);

	// Phase 3, the game's module for it: hasModule false when there is none of type mtype_module, not infinite; its box within +-kFarthest and not empty
	std::string RainBoxWhy(RainRecord const &r, bool hasModule, Box const &box);

	// "module #<index> \"<name>\"": how the log names a rain record once its name is read
	std::string RainNamed(RainRecord const &r);

	// AVPXRIDE (TakeRide; avpx_ride.h; the record: AvP-docs/review/avpxride-record-frost.md): a track object a mapper flagged to carry its riders, the owner's
	// riders (AvP #323). Added 2026-12-02 by Melanikus (Frost). Phase 1, the record alone: version 1, exactly kRideBodyBytes, the cap (mostRides), the object
	// index (0 to mostIndex), its name (1 to 63 plain letters, a NUL, then zeros), an index no earlier record named
	int const kRideNameBytes = 64;
	int const kRideBodyBytes = 4 + 4 + kRideNameBytes;   // version 1: 72 (84 with the heading)
	int const kRideMostSpeed = 50000;                     // a carrying track's fastest section, in units (mm) a second: 50 m/s, 180 km/h
	int const kRideMostTurn = 4096;                       // and its fastest turn, in 4096ths a second: one whole turn

	struct RideRecord
	{
		int index = 0;
		std::string name;            // 1 to 63 plain letters
	};

	std::string RideRecordWhy(int version, char const *body, int bytes, int ridesSoFar, int mostRides, int mostIndex, std::vector<int> const &earlier,
	                          RideRecord *out);

	// Phase 2, the object with that index as the level's list has it: found; a track object (a placed object, not a module, with a track and a track object's
	// strategy, 72 Track or 80 Track Destruct); its name field (objectBytes long, ended by a NUL or its end); and made, the game's track object made from it
	// (add_trackobject drops one whose track it can't set up)
	std::string RideObjectWhy(RideRecord const &r, bool found, bool isTrackObject, char const *objectName, int objectBytes, bool made);

	// Phase 3, its track as the game made it: each section's travel (x, y, z), its time (65536 a second) and its turn (4096ths), the speed multiplier
	// (65536 for none). A section with no time, or one moving past kRideMostSpeed or turning past kRideMostTurn, leaves the record out
	struct RideSection
	{
		long long travel[3] = { 0, 0, 0 };
		int time = 0;
		int turn = 0;
	};

	std::string RideTrackWhy(std::vector<RideSection> const &sections, int speedMultiplier);

	// "track object #<index> \"<name>\"": how the log names a ride record once its name is read
	std::string RideNamed(RideRecord const &r);

	// THE SHARES, once every record is read (AvPxData_ReadLevel). Rain: each raining module's drops for its x, z area at its own intensity (0: version 1,
	// Colony's density exactly), at least one. When the level would need more than mostDrops, one drop is kept for every module first and the rest shared alike
	// by want, so none goes without (only with more modules than drops do the last get none).
	// An area is at most 2^50 square units and an intensity 0 to 100000 (one past it counts as 100000); intensities has one for each area (a missing one counts
	// as 0); mostDrops is held from 0 to kRainMostPool
	std::vector<int> RainDrops(std::vector<long long> const &areas, std::vector<int> const &intensities, int mostDrops);

	// A waterfall's foot: the first water surface (its rectangle and y) whose height lies between the lip (below it) and the foot (at it or above), under the
	// lip; -1 for none
	struct Surface
	{
		int xMin, zMin, xMax, zMax, y;
	};

	int FallFootWater(int along, int from, int to, int at, int topY, int bottomY, std::vector<Surface> const &surfaces);

	// A waterfall's spray drops: about one to 15 cm of lip, 8 to 300, at most its share of the pool (mostDrops over the falls that spray); 0 without spray
	int FallSprayDrops(int from, int to, bool spray, int sprayers, int mostDrops);

	// A water surface's tiles on the card: from startSquare, the squares doubled until its tiles (tileSquares squares a side) number at most mostTiles
	void WaterTiles(long long width, long long depth, int startSquare, int tileSquares, int mostTiles, int *square, int *tilesX, int *tilesZ);

	// THE LEVEL'S BUDGET OF TILES on the card (added 2026-12-04 for the AvP port): every water surface's tiles together, at most mostTiles. WaterTiles holds
	// each surface to mostTiles alone, so a hostile level of 64 surfaces could ask the card for 64 times that. Here, while they number more, the surface with
	// the most tiles (the first such, in the level's order) has its squares doubled (WaterTiles from twice its square). A surface of one tile is never grown,
	// so this always ends. Each surface's square and tiles are changed in place, and grown says which were
	struct SurfaceTiles
	{
		long long width = 0, depth = 0;
		int square = 0, tilesX = 0, tilesZ = 0;
		bool grown = false;
	};

	void WaterTilesInBudget(std::vector<SurfaceTiles> *surfaces, int tileSquares, int mostTiles);
}
