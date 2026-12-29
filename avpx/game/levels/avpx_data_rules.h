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
// HOSTILE BYTES (Tao 3): a record is read only through IntAt (copied out: any byte, any alignment), and only inside its own size (VersionWhy, FieldOr); every
// place is held within +-kFarthest before any sum is made with it; every sum that could pass 32 bits is done in 64.
//
// THE RECORDS' FUTURE (added 2026-12-05 for the AvP port, before AvPx and its editor ship together; asked for as "fake-reserve chunk size and order" and
// "backward compatibility in order/reuse old items"). Every AVPXDATA record keeps these rules, so a level saved by a newer editor still loads in an older AvPx:
// - ITS SIZE is its chunk heading's. A reader reads the fields it knows and skips the rest by that size, never past the record's end (the walk has already
//   held that size inside AVPXDATA, with the loader's own test, ChildChunkFits).
// - ITS FIRST NUMBER, the version, is two numbers: the LAYOUT in its low 16 bits (1, 2, 3...: which fields it has) and the BREAKING number in its high 16
//   bits (0 so far). A new layout only ever adds fields at the end: a field is never moved, never given another meaning, never used again for something
//   else. The breaking number is raised only when an AvPx that doesn't know it would draw the record WRONG (not just plainer), and only a breaking number
//   this AvPx doesn't know is refused.
// - A NEWER LAYOUT loads here with the fields this AvPx knows, and its newer settings left at stock's. A field past the record's end, or newer than the
//   record's layout, reads its own stock value (FieldOr; each field's is written beside it). A record shorter than its version 1 (the fields every layout
//   has and that have no stock value: its place, its name) is left out.
// - AVPXWATR ends with kWaterReservedInts numbers written as 0, so its next settings fit without a new size; a reader ignores the ones it doesn't know.
//   Layouts 4 to 6 took all of them, and layout 6 grew the body by 8 bytes as well (modified 2026-12-05 for the AvP port): the next settings grow it again.
// - The editor writes the OLDEST layout that holds what the level uses, so an older AvPx still shows it (OpenInteng's avpx_water.cpp).
#pragma once

#include <string>
#include <vector>

namespace AvPxRules
{
	int const kFarthest = 1 << 24;                          // every coordinate within +-2^24 before any sum, so no width, area or count can overflow
	int const kNameBytes = 128;                             // AVPXWATR's and AVPXFALL's texture field: a name, a NUL, then zeros
	int const kWaterBodyBytes = 4 * 8 + kNameBytes;         // 160 (172 with the heading)
	int const kWaterBodyBytesV2 = kWaterBodyBytes + 4 * 4;  // version 2: 176 (188), version 1's and then quad_size, ripple_spread, ripple_fade, swell_speed
	int const kWaterReservedInts = 8;                       // version 3's last numbers, written as 0 then: layouts 4 to 6 took them all, below
	int const kWaterBodyBytesV3 = kWaterBodyBytesV2 + 4 + 4 * kWaterReservedInts;   // version 3: 212 (224), version 2's, then height, then the 8 reserved
	int const kWaterSquare = 500;                           // quad_size 0 (and version 1): squares of 500 units, half a metre, stock water's own size
	int const kWaterLeastSquare = 100;                      // and any other quad_size is held from 100 to 1000 units
	int const kWaterMostSquare = 1000;
	int const kWaterLeastPercent = 25;                      // ripple_spread, ripple_fade, swell_speed, height: 0 (and an older version) is stock's 100 percent,
	int const kWaterMostPercent = 400;                      // any other is held from 25 to 400 (AvPxWaterCard::HeldPercent holds them the same way)
	// LAYOUT 4 (added 2026-12-05 for the AvP port): floor_depth, in the first of version 3's reserved numbers (body byte 180), so the record keeps its
	// 212 bytes (224 with the heading) and the other 7 stay reserved
	int const kWaterFloorAt = kWaterBodyBytesV2 + 4;
	int const kWaterFloorDepth = 800;                       // floor_depth 0 (and an older layout): a trough stops 800 units below the surface
	int const kWaterLeastFloor = 1;                         // and any other floor_depth is held from 1 unit to kFarthest
	int const kWaterMostFloor = kFarthest;
	// LAYOUT 5 (added 2026-12-05 for the AvP port): the water's SHAPE, in the next two of version 3's reserved numbers (body bytes 184 and 188), so the
	// record still keeps its 212 bytes (224 with the heading) and the other 5 stay reserved. An AvPx before layout 5 reads such a record for the fields
	// it knows and draws its waves and rings with today's shape: plainer, never wrong, so the breaking number stays 0
	int const kWaterSharpnessAt = kWaterFloorAt + 4;        // sharpness: its waves' and rings' sine to this power, in percent (water.vsh's c212 z):
	                                                        // 0 (and an older layout) is 100, the sine itself; any other is held from
	                                                        // kWaterLeastPercent to kWaterMostPercent, 25 to 400
	int const kWaterRingEdgeAt = kWaterFloorAt + 8;         // ring_edge: how much each ring eases to nothing at its rim, in percent (c212 w): 0 (and
	int const kWaterLeastRingEdge = 1;                      // an older layout) is none, today's; any other is held from 1 to 100
	int const kWaterMostRingEdge = 100;
	// LAYOUT 6 (added 2026-12-05 for the AvP port): the WIND on the water, its COLOUR, and HOW FAR ONE SEES UNDER IT. The wind's direction,
	// strength and sea size and the colour's boxes and tint take the last five of version 3's reserved numbers (body bytes 192 to 211); the tint's
	// amount and the view distance don't fit, so layout 6 grows the body by 8 bytes, to 220 (232 with the heading). An AvPx before layout 6 reads
	// such a record for the fields it knows (VersionWhy refuses only a body SHORTER than version 1's) and leaves the rest out: plainer, never wrong,
	// so the breaking number stays 0. A layout 6 record cut short reads each field it doesn't reach as that field's default
	int const kWaterWindDirectionAt = kWaterFloorAt + 12;  // wind_direction: the way the wind blows TOWARD, in degrees, 0 to 359, from +z toward +x
	int const kWaterMostWindDirection = 359;               // (the rain's way, AVPXRAIN version 3); read only while the strength isn't 0
	int const kWaterWindStrengthAt = kWaterFloorAt + 16;   // wind_strength: 0 (and an older layout) is no wind of its own (the game's own then,
	int const kWaterMostWindStrength = 100;                // d3d_render.cpp AvPxWater_SurfaceSea); else 1 to 100. A direction or a strength past
	                                                       // these is no wind of its own, and the log says so
	int const kWaterWindSizeAt = kWaterFloorAt + 20;       // wind_size: THE SEA'S SIZE, 0 to 1000 (avpx_water_card.h kMostSeaSize: its rise in tens of
	int const kWaterMostWindSize = 1000;                   // units at strength 100, WindSea). 0 (and an older layout) is the sea as it was. Read only
	                                                       // with a wind of its own; past 0 to 1000 is 0, and the log says so
	int const kWaterColourFlagsAt = kWaterFloorAt + 24;    // colour_flags: what the water's colour is made of, boxes that add up (the light on it
	int const kWaterColourFromPicture = 1;                 // always counts): its own picture,
	int const kWaterColourFromBehind = 2;                  // what is behind it, as lit,
	int const kWaterColourFromTint = 4;                    // and a tint over it.
	int const kWaterColourSet = 8;                         // SET: always written with the other three, so all three unticked (the light alone) isn't
	                                                       // read as 0. 0 (and an older layout) is all three; not 0 without SET can't be real (Tao 3):
	                                                       // all three, and the log says so. A bit past SET is for a later setting: ignored, and
	                                                       // the log says so
	int const kWaterTintColourAt = kWaterFloorAt + 28;     // tint_colour: 0x00RRGGBB (blue in the low byte), read only with SET; without SET, or with a
	int const kWaterTintRed = 120;                         // top byte that isn't 0 (the log says so), 120 170 255
	int const kWaterTintGreen = 170;
	int const kWaterTintBlue = 255;
	int const kWaterTintAmountAt = kWaterBodyBytesV3;      // tint_amount: how much the tint counts, in percent, 0 to 100, read only with SET; else
	int const kWaterTintAmount = 15;                       // 15. Past 0 to 100 is held at the bound, and the log says so
	int const kWaterMostTintAmount = 100;
	int const kWaterViewDistanceAt = kWaterBodyBytesV3 + 4;   // view_distance: how far one sees under it, in units (millimetres). 0 (and an older
	int const kWaterViewDistance = 6000;                   // layout) is 6 metres, today's; any other is held from 500 (half a metre) to 100,000
	int const kWaterLeastViewDistance = 500;               // (100 metres), and the log says so
	int const kWaterMostViewDistance = 100000;
	int const kWaterBodyBytesL6 = kWaterBodyBytesV3 + 8;   // layout 6: 220 bytes (232 with the heading)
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

	// A 4-byte number at a byte offset, copied out, so a record that starts at any byte is read safely. The caller knows the 4 bytes are inside
	int IntAt(char const *bytes, int at);

	// THE VERSION'S TWO HALVES (THE RECORDS' FUTURE, above; added 2026-12-05 for the AvP port): the layout, its low 16 bits, and the breaking number, its
	// high 16 bits. kNewestBreaking is the highest breaking number this AvPx draws right
	int const kNewestBreaking = 0;
	int LayoutOf(int version);
	int BreakingOf(int version);

	// Every reader's first check: a version below 1, a breaking number newer than kNewestBreaking, or a record shorter than firstBytes (its version 1, the
	// fields every layout has) is left out, in these words; "" when the record can be read
	std::string VersionWhy(int version, int bytes, int firstBytes);

	// A field of width bytes at byte at, added in layout since: true when the record's layout has it and it lies wholly inside the record's bytes
	bool FieldIn(int bytes, int layout, int at, int width, int since);

	// A 4-byte field, added in layout since: its value when FieldIn, else byDefault (its stock value), so an older or shorter record reads stock's
	int FieldOr(char const *body, int bytes, int layout, int at, int since, int byDefault);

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

	// THE WALK of AVPXDATA's bytes (AvPxData_ReadLevel): each record in the file's order. kind: 'W' AVPXWATR, 'R' AVPXRAIN, 'F' AVPXFALL, 'C' AVPXRIDE,
	// 'S' AVPXSUNS (the level's own sun, sun_settings.h; added 2026-12-06 for the AvP port), 'Y' AVPXSYST (the level's star system,
	// star_system.h; added 2026-12-08 for the AvP port), 'P' AVPXPRNT (Set Parent, avpx_parent.h; added 2026-12-08 for the AvP port), 'H' AVPXSHIP (a ship
	// in the sky, ship_record.h, one record a ship; added 2026-12-14 for the AvP port), 'T' AVPXWTHR (the level's weather, weather_settings.h; added 2026-12-22),
	// 'A' AVPXTAPS (the level's water sources and drains, water_tap_record.h; added 2026-12-27), 'L' AVPXFLOD (the level's flood and snow settings, flood_settings.h;
	// added 2026-12-27), to be read; 0 when it is left out here, and then `what`
	// and `why` are the log's words. A size that can't be real (chunk.hpp's ChildChunkFits, the loader's own test) ends the walk: nothing after it can be found
	struct Found
	{
		int record = 0;              // from 1
		int item = 0;                // ONE RECORD PER KIND (AvP #401): its place in a packed record, from 1; 0 for a record of its own
		char kind = 0;
		int version = 0;
		char const *body = nullptr;  // after the 12-byte heading
		int bytes = 0;               // the body's size
		std::string what;            // the record as the log names it, when left out here
		std::string why;
	};

	std::vector<Found> Walk(char const *start, int total);

	// ONE RECORD PER KIND (added 2026-12-08 for the AvP port; AvP #401, AVP_OpenInteng #150: "Merge anyway"). A level holds one record of each kind that
	// has items (AVPXRAIN, AVPXWATR, AVPXFALL, AVPXRIDE, and AVPXPRNT and AVPXTAPS, which are born packed), not one record per item. Its body:
	//   - its version, kPackedVersion: breaking number 1, layout 1. An AvPx before this one draws none of its items (its readers refuse breaking number
	//     1, and say so in the log): it would read the item count as a room's number, so it must not read it at all (THE RECORDS' FUTURE);
	//   - the item count, 0 to kPackedMostItems;
	//   - each item: its length (2 bytes, little-endian), its form (1 byte), and its bytes. Form kPackedItemAsIs is TODAY'S RECORD'S BODY AS IT IS, its own
	//     version first, so each item keeps the layout it was written with (a level mixes AVPXRAIN's versions 2 and 3: a room with no wind of its own
	//     is version 2). A later form (a compacted item, if ever asked for) is left out here by its length, in words.
	// THE WALK gives each item of such a record as if it were a record of its own: the same kind, its own version, its body byte for byte (Found::item
	// its place, from 1; Found::record the packed record's). So today's readers (TakeWater, TakeRain, TakeFall, TakeRide and their rules here) judge
	// every item, and a level gives the same tables packed or not. A per-item record, as every level before this has them, is read as it always was,
	// for ever: released AvPx and editor builds wrote them. A record of another kind (AVPXSUNS, AVPXSYST) is never unpacked, whatever its version, and
	// an item holding a packed record is given as it is (its reader refuses its breaking number): nothing is unpacked twice.
	// HOSTILE BYTES (Tao 3): a packed record with no item count, or a count past 0 to kPackedMostItems, is left out whole; an item that runs past the
	// record ends it (the items before it are kept, as the walk itself ends at a size that can't be real); an item with no version, or of a form this
	// AvPx doesn't read, is left out and the next is found by its length; bytes after the last item are said, but for up to 3 zero bytes, the
	// record's padding (every AVPXDATA record is a multiple of 4 bytes: the level editor refuses to write one that isn't). Each in the log's
	// words (Found::why)
	int const kPackedBreaking = 1;
	int const kPackedVersion = (kPackedBreaking << 16) | 1;
	int const kPackedItemAsIs = 1;
	int const kPackedMostItems = 4096;            // past every kind's own cap (rain's 1024 modules); each kind's reader keeps its own
	int const kPackedItemMostBytes = 65535;       // an item's length is 2 bytes

	// PACKING (the level editor's, at its next save; and the tests'): a kind's item bodies (today's records' bodies, each with its own version) into one
	// packed record's body, in their order, padded with 0 to 3 zero bytes to a multiple of 4. False, with *why, and nothing made, when there are more
	// than kPackedMostItems, or a body is under 4 bytes (no version) or over kPackedItemMostBytes
	bool PackKind(std::vector<std::vector<char> > const &bodies, std::vector<char> *out, std::string *why);

	// AVPXWATR (TakeWater). Phase 1, the record alone: its version and size (VersionWhy), the cap, its numbers, its name. *out is the record when it passes.
	// Each field past version 1 reads 0 when the record doesn't have it (FieldOr), and 0 is that field's stock value (square: 500; the percents: 100)
	struct WaterRecord
	{
		int xMin = 0, zMin = 0, xMax = 0, zMax = 0, y = 0, repeat = 0, stock = 0;
		std::string name;            // with stock 0: 1 to 127 plain letters; else empty
		// VERSION 2 (added 2026-12-04 for the AvP port): the size of its squares on the card, in units, and how fast its rings spread and fade
		// and its two waves run, in percents of stock's. Version 1, or a 0, keeps stock's; a number past its bounds is held at the bound, the
		// record is kept, and held says so
		int square = kWaterSquare;
		int spread = 100, fade = 100, swell = 100;
		// VERSION 3 (added 2026-12-04 for the AvP port): its height, its waves and rings at percent of stock's (water.vsh); 0, or an older
		// version, keeps stock's 100
		int height = 100;
		// LAYOUT 4 (added 2026-12-05 for the AvP port): its floor, how far below the surface a trough may go, in units (water.vsh); 0, or an older
		// layout, keeps kWaterFloorDepth's 800
		int floorDepth = kWaterFloorDepth;
		// LAYOUT 5 (added 2026-12-05 for the AvP port): its shape, the sine's power in percent (100 its own) and its rings' eased edge in percent
		// (0 none); 0, or an older layout, keeps those
		int sharpness = 100;
		int ringEdge = 0;
		// LAYOUT 6 (added 2026-12-05 for the AvP port): its wind, the way it blows toward (0 to 359 degrees, from +z toward +x) and its strength (1 to
		// 100); strength 0, or an older layout, is no wind of its own (the game's own then), and its direction then reads 0. A wind that can't be
		// real is no wind of its own either, the record is kept, and windWhy gives the log's words for it ("" otherwise)
		int windDirection = 0;
		int windStrength = 0;
		std::string windWhy;
		// LAYOUT 6's sea, colour and view (added 2026-12-05 for the AvP port), each held real here so the game never checks them again, each
		// default the constant's above: the sea's size with its own wind (0 the sea as it was); what its colour is made of; the tint's red,
		// green and blue (0 to 255) and how much it counts (0 to 100%); how far one sees under it, in units. Their log words go in held
		int windSize = 0;
		bool colourFromPicture = true, colourFromBehind = true, colourFromTint = true;
		int tintRed = kWaterTintRed, tintGreen = kWaterTintGreen, tintBlue = kWaterTintBlue;
		int tintAmount = kWaterTintAmount;
		int viewDistance = kWaterViewDistance;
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

	// ONE NUMBER, MORE THAN ONE OBJECT (added 2026-12-12 for the AvP port). A level's objects don't each have a number of their own: in the
	// community's BreakoutB, 132 of its 137 rooms (modules) share their number with another object listed before them (122 placed objects,
	// and 10 rooms the game makes with no module flag), and in NostromoB 305 of its 608 (all placed objects). A reader that took the FIRST
	// object with a record's number missed those rooms. So a record that names an object (AVPXRAIN, AVPXRIDE, AVPXPRNT) finds it by its
	// number, its kind and its name. The caller lists the level's objects that have the record's number, in the level's own order, each
	// with whether it is the kind the record wants (a module, for rain) and its name field (nameBytes long,
	// ended by a NUL or its end). This gives back the place in that list of the object the record means:
	//   - no object at all: -1, and why stays empty (the record's own words then say its object isn't in this map);
	//   - none of the kind: 0, the first, so the record's own words say what that object is not;
	//   - one of the kind: that one (the record's own words then check its name, as before);
	//   - two or more of the kind: the one of them with the record's name. When none of them has it, or more than one does, -1, and *why
	//     says so: a file that can't say which object it means is left out, never guessed (Tao 3)
	struct NumberedObject
	{
		bool rightKind = false;
		char const *name = nullptr;
		int nameBytes = 0;
	};

	int ObjectForRecord(std::vector<NumberedObject> const &objects, int index, std::string const &recordName, char const *kinds, std::string *why);

	// AVPXRAIN (TakeRain). Phase 1, the record alone: its version and size (VersionWhy), the cap, the object index (0 to mostIndex), the name,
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
	// riders (AvP #323). Added 2026-12-02 for the AvP port. Phase 1, the record alone: its version and size (VersionWhy), the cap (mostRides), the object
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

	// AVPXPRNT (TakeParent; avpx_parent.h): SET PARENT, a placed object that follows a track object, as asked for on 2026-12-08 ("I would make the
	// trolley, put a screen/smoke effects/whatever aligned to it and set 'parent' and pick up the carrying track object and everything on it works
	// but gets carried/rotated with it"). Added 2026-12-08 for the AvP port. BORN PACKED: its links come only as the items of one packed record
	// (ONE RECORD PER KIND above). Each item is one link, version 1 of 168 bytes: its version; the child's object index, or kParentChildIsASound for
	// one of the level's placed sounds (they are a list of their own, with no index: named by their name alone); the child's name (64 bytes); the
	// parent's object index; the parent's name (64 bytes); then the child's PLACE AND TURN FROM ITS PARENT, stored, as its parent stands at its
	// track's start (the storage cube asked for on 2026-12-08: in the level file a carried object may stand far from where it is carried, in a box of
	// its own, so its place there says nothing): the place as three whole numbers in the level's units (as a placed object's, OBJHEAD1, before the
	// level's scale), in the parent's own frame; the turn as four fractions x, y, z, w (as a placed object's), the child's turn in the parent's
	// own frame. The game reads only these: the child is put there from its parent, and kept there.
	// Phase 1, the item alone: its version and size (VersionWhy), the cap (mostLinks), both indices (0 to mostIndex; the child's may be
	// kParentChildIsASound), both names (1 to 63 plain ASCII bytes, a NUL, then only zeros), the place (each part from -kParentMostPlace to
	// kParentMostPlace, the loader's own limit for a place, chunk.hpp CheckPlace), the turn (each part a real number from -2 to 2, the loader's
	// TurnPartFits, and the four a turn: their squares adding to 1, give or take 2%, so it never stretches what it turns), a child that isn't
	// its own parent, and a child no earlier link named (the first link is kept).
	// PARENT NONE (added 2026-12-09 for the AvP port, AvP #430: a pick-up that only AvPx shows, as the Predator's weapons): a parent index of
	// kParentNone and a parent name field of 64 zero bytes say the child has NO parent. Its stored place and turn are then its own in the level,
	// in the level's units and frame as a placed object's (OBJHEAD1), and the game puts it there once, as the level starts (avpx_parent.h); the
	// level file keeps it in the storage cube's cage, so Steam's AvP never shows it. A placed sound always has a parent
	int const kParentNameBytes = 64;
	int const kParentPlaceAt = 4 + 4 + kParentNameBytes + 4 + kParentNameBytes;     // 140
	int const kParentBodyBytes = kParentPlaceAt + 3 * 4 + 4 * 4;                     // version 1: 168 (180 with the heading)
	int const kParentChildIsASound = -1;
	int const kParentNone = -1;                 // the parent index of a link with no parent (AvP #430): its child is put once where the link stores it
	int const kParentMostPlace = 1 << 24;
	int const kParentMostDepth = 8;             // the most links in a chain of track objects that carry each other (ours, 2026-12-17: a hostile level must not make the game walk without end)

	struct ParentRecord
	{
		int childIndex = 0;          // kParentChildIsASound: a placed sound
		std::string childName;       // 1 to 63 plain letters
		int parentIndex = 0;
		std::string parentName;
		int place[3] = { 0, 0, 0 };            // from its parent, in its parent's own frame, in the level's units
		float turn[4] = { 0, 0, 0, 1 };        // x, y, z, w, in its parent's own frame
	};

	std::string ParentRecordWhy(int version, char const *body, int bytes, int linksSoFar, int mostLinks, int mostIndex,
	                            std::vector<ParentRecord> const &earlier, ParentRecord *out);

	// Phase 2, one end of a link (role: "its child" or "its parent") against what the level has for it (its object list, or its placed sounds for a
	// sound): found; its name field (objectBytes long, ended by a NUL or its end); and whether it is the kind that end must be (wanted: that kind in
	// words, for the log)
	std::string ParentEndWhy(char const *role, int index, std::string const &name, bool found, char const *objectName, int objectBytes, bool rightKind,
	                         char const *wanted);

	// CHAINS (asked for on 2026-12-17: "Allow chains"; on 2026-12-08 it was one level only), once every link is read: a track object that is carried
	// may carry riders of its own. A link is left out (its why, in words; "" for a link kept) when it is in a loop, when its parent's chain runs into
	// a loop, when its chain is more than kParentMostDepth links deep (the loop and the depth are ours: a hostile level must not make the game walk
	// without end), or when its parent is put once with no parent (it stands still). Whatever the order of the links; the links that hang from a
	// refused one are refused with it, and the walk is never longer than kParentMostDepth steps
	std::vector<std::string> ParentChainsWhy(std::vector<ParentRecord> const &links);

	// "object #<i> \"<name>\" on track object #<j> \"<name>\"" ("placed sound \"<name>\" on ..." for a sound): how the log names a link
	std::string ParentNamed(ParentRecord const &r);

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
