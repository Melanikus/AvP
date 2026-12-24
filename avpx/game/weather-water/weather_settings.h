// weather_settings.h: THE LEVEL'S OWN WEATHER, one AVPXWTHR record in AvPx's own block, AVPXDATA (avpx_data.h): snow or rain on every module of the level, how fast it builds up,
// how thick it falls and the share of the snow's flakes that are single crystals. Written 2026-12-22 for the AvP port (the rain and snow proof of concept: "Open Inteng will have
// options of how many crystals we want versus snow clumps falling from the sky").
//
// ONE LIST FOR THE GAME AND THE EDITOR: the choices, their ranges and defaults, the record's writer and its hostile reader are here, so the editor and the game cannot disagree
// about a byte. Plain C++ with nothing of the renderer and no game state (the editor includes it from the game's own folder, as it does sun_settings.h).
//
// THE LAYOUT. After the 12-byte heading every AVPXDATA record has, 4-byte little-endian whole numbers:
//   0  version: the layout in its low 16 bits (2 here), the breaking number in its high 16 (0)
//   4  kind: 0 no weather, 1 rain, 2 snow                                                                        (layout 1)
//   8  build-up: how hard it comes down, 1 to 3600: rain falls at N x 50 mm an hour, snow builds at N x 300 mm an hour (its full 300 mm in 3600 / N seconds)
//   12 density: drops or flakes for each 100 square metres of open sky, 0 (the kind's own: 1000 snow, 150 rain) or 1 to 1000
//   16 crystal share: for snow, the percent of the flakes that are single crystals, 0 to 100 (the rest are clumps); 30 by default
//   20 spare: 0 (layout 1's text stays true: every reader goes by its own layout's table and the record's size)
//   24 floods: rain, 1 the level floods (the water lies and runs through every floor, under cover too), 0 the game's own rain   (layout 2)
//   28 hides floor: the percent of its floor the shallowest water hides, 1 to 90 (5)
//   32 mirror: the percent of the sky's reflection laid over the floor seen through the water, 0 to 100 (100)
//   36 floor shake: how much the floor seen through moving water wobbles, the percent of the game's own wobble, 0 to 500 (100)
//   40 wave: how high a body moving through water pushes it up, in mm, 0 to 3000 (40)
//   44 edge line: the bright line where the water's surface meets the eye, 1 shown, 0 not (0)
//   48 underwater look: the look under the water when the eye goes under, 1 on, 0 off (1)
//   52 height fog: thin everywhere, thick under each module's top, 1 on, 0 off (0)
//   56 snow edge balls: snow, the soft balls along floor edges, 1 on, 0 off (1)
// A LAYOUT ONLY EVER ADDS FIELDS AT ITS END (avpx_data_rules.h, THE RECORDS' FUTURE): a field is never moved or given another meaning. The writer writes the OLDEST layout that holds what the level
// uses, so a level that asks for layout 1's fields alone stays a layout 1 record, and an older game reads it as before. A layout 2 record read by a layout 1 game is read as far as that game knows
// and the rest skipped: nothing is drawn wrong, so the breaking number stays 0.
// A number whose unit belongs to the drawing (pixels) is saved as a share of the game's own look (100 = as the game draws it), so a rewritten drawing keeps the map maker's "a little more" or "none".
// Weather is on every module of the level (a record for single modules comes later). A launch word of the game (-renderweather=) overrides the record (avpx_weather_ask.h).
//
// THE FIELD TABLE (kFields, below): each field of the record is ONE ROW of it, with everything a form needs as well as what the reader and the writer need (where it lives, its range and
// default, what a map maker reads, which kinds of weather it is for). Read() and Write() walk the table, and so does the editor's tab, so a field added to it takes one line here and
// no editor code, and what the editor offers is what the game reads.
//
// HOSTILE BYTES (Tao 3): the record is LEFT OUT WHOLE when it is too short for its version, its layout is 0, or its breaking number is newer than this game knows. A kind outside
// 0 to 2 leaves it out too (weather nobody asked for must not be guessed). Any other number outside its range, or cut off by the record's end, takes its default and is counted,
// with the key of the first. A field NEWER than the record's own layout is no fault: it takes its default and is not counted. Nothing is read past the record's end, and a record
// of a newer layout than this game's is read as far as this game knows.

#ifndef WEATHER_SETTINGS_H
#define WEATHER_SETTINGS_H

#include <stdint.h>
#include <string.h>

namespace WeatherSettings
{
	char const kRecordName[] = "AVPXWTHR";

	int const kLayout = 2;            // the newest layout this game reads and the editor writes
	int const kNewestBreaking = 0;
	int const kBodyBytes = 60;        // the newest layout's body, after the 12-byte heading
	int const kBodyBytesLayout1 = 24; // layout 1's body

	// the bytes of a layout's body (a layout newer than this game's has as many as this game's newest: it is read as far as this game knows)
	inline int BodyBytesOf(int layout)
	{
		return layout <= 1 ? kBodyBytesLayout1 : kBodyBytes;
	}

	enum Kind { kNone = 0, kRain = 1, kSnow = 2 };

	int const kLeastBuildUp = 1, kMostBuildUp = 3600;
	int const kMostDensity = 1000;
	int const kMostCrystalShare = 100;
	int const kDefaultCrystalShare = 30;
	int const kLeastHidesFloor = 1, kMostHidesFloor = 90, kDefaultHidesFloor = 5;
	int const kMostMirror = 100;
	int const kMostFloorShake = 500;
	int const kMostWaveMm = 3000, kDefaultWaveMm = 40;

	struct Settings
	{
		int kind = kNone;
		int buildUp = 1;
		int density = 0;                          // 0: the kind's own
		int crystalShare = kDefaultCrystalShare;
		// layout 2
		int floods = 0;                           // rain: 1 the level floods
		int hidesFloor = kDefaultHidesFloor;      // percent of its floor the shallowest water hides
		int mirror = kMostMirror;                 // percent of the sky's reflection over the floor seen through the water
		int floorShake = 100;                     // percent of the game's own wobble
		int waveMm = kDefaultWaveMm;              // how high a moving body pushes the water, mm
		int edgeLine = 0;                         // 1 the bright line on the water's edge
		int underwaterLook = 1;                   // 1 the look under the water
		int heightFog = 0;                        // 1 the height fog
		int snowEdgeBalls = 1;                    // snow: 1 the soft balls along floor edges
	};

	// THE KINDS A FIELD IS FOR, as a set of bits: rain, snow or both (a form shows the field only for the kind chosen)
	int const kForRain = 1, kForSnow = 2, kForBoth = kForRain | kForSnow;

	// ONE FIELD OF THE RECORD, everything about it in one place (the editor's tab reads it too):
	//   at, into       the byte it lives at in the body, and the Settings member it is read into
	//   key            its name in the log and in the tests
	//   words, help    what the map maker reads: the row's name, and the range in words
	//   least, most    its range; byDefault what a value out of it, or cut off by the record's end, becomes
	//   choices        for a choice, the words of each value from least on, in order, split by '|' ("none|rain|snow"); null for a number
	//   forKinds       the kinds of weather it is for (kForRain, kForSnow, kForBoth)
	//   needs          the key of another field that must be on for this one to act, or null (none of layout 1's fields needs one)
	//   sinceLayout    the layout of the record that added it
	//   leavesRecordOut  a value out of its range leaves the whole record out (the kind only), instead of taking its default
	struct Field
	{
		int at;
		int Settings::*into;
		char const *key;
		char const *words;
		char const *help;
		int least, most, byDefault;
		char const *choices;
		int forKinds;
		char const *needs;
		int sinceLayout;
		bool leavesRecordOut;
	};

	Field const kFields[] =
	{
		{ 4,  &Settings::kind,         "kind",         "WEATHER",        "EVERY MODULE OF THE LEVEL",                                                       kNone,         kSnow,             kNone,                 "none|rain|snow", kForBoth, nullptr, 1, true },
		{ 8,  &Settings::buildUp,      "buildUp",      "BUILD-UP SPEED", "1 TO 3600 (1: FULL IN AN HOUR, 120: FULL IN 30 SECONDS)",                         kLeastBuildUp, kMostBuildUp,      1,                     nullptr,          kForBoth, nullptr, 1, false },
		{ 12, &Settings::density,      "density",      "DENSITY",        "0 TO 1000 PER 100 SQUARE METRES (0: THE KIND'S OWN)",                             0,             kMostDensity,      0,                     nullptr,          kForBoth, nullptr, 1, false },
		{ 16, &Settings::crystalShare, "crystalShare", "CRYSTALS",       "0 TO 100 PERCENT OF THE FLAKES (THE REST ARE CLUMPS)",                            0,             kMostCrystalShare, kDefaultCrystalShare,  nullptr,          kForSnow, nullptr, 1, false },
		// layout 2: what the level's flood and water look like (each one the launch word the team has been using, as a map maker means it)
		{ 24, &Settings::floods,         "floods",         "FLOODS",         "WATER LIES AND RUNS THROUGH EVERY FLOOR, UNDER COVER TOO",                       0,             1,                 0,                     "no|yes",         kForRain, nullptr, 2, false },
		{ 28, &Settings::hidesFloor,     "hidesFloor",     "WATER HIDES FLOOR", "1 TO 90 PERCENT OF ITS FLOOR THE SHALLOWEST WATER HIDES",                      kLeastHidesFloor, kMostHidesFloor, kDefaultHidesFloor, nullptr,          kForRain, "floods", 2, false },
		{ 32, &Settings::mirror,         "mirror",         "SKY MIRROR",     "0 TO 100 PERCENT OF THE SKY'S REFLECTION OVER THE FLOOR SEEN THROUGH THE WATER",  0,             kMostMirror,       kMostMirror,           nullptr,          kForRain, "floods", 2, false },
		{ 36, &Settings::floorShake,     "floorShake",     "FLOOR WOBBLE",   "0 TO 500 PERCENT OF THE GAME'S OWN WOBBLE OF THE FLOOR SEEN THROUGH MOVING WATER", 0,            kMostFloorShake,   100,                   nullptr,          kForRain, "floods", 2, false },
		{ 40, &Settings::waveMm,         "waveMm",         "WAVE HEIGHT",    "0 TO 3000 MM A BODY MOVING THROUGH THE WATER PUSHES IT UP",                       0,             kMostWaveMm,       kDefaultWaveMm,        nullptr,          kForRain, "floods", 2, false },
		{ 44, &Settings::edgeLine,       "edgeLine",       "EDGE LINE",      "A BRIGHT LINE WHERE THE WATER'S SURFACE MEETS THE EYE",                          0,             1,                 0,                     "no|yes",         kForBoth, nullptr, 2, false },
		{ 48, &Settings::underwaterLook, "underwaterLook", "UNDERWATER LOOK", "THE LOOK UNDER THE WATER WHEN THE EYE GOES UNDER",                                0,             1,                 1,                     "no|yes",         kForBoth, nullptr, 2, false },
		{ 52, &Settings::heightFog,      "heightFog",      "HEIGHT FOG",     "THIN EVERYWHERE, THICK UNDER EACH MODULE'S TOP",                                 0,             1,                 0,                     "no|yes",         kForBoth, nullptr, 2, false },
		{ 56, &Settings::snowEdgeBalls,  "snowEdgeBalls",  "SNOW EDGE BALLS", "THE SOFT BALLS ALONG THE SNOW'S EDGE",                                           0,             1,                 1,                     "no|yes",         kForSnow, nullptr, 2, false }
	};

	int const kFieldCount = (int)(sizeof(kFields) / sizeof(kFields[0]));

	inline int32_t NumberAt(const unsigned char *body, int at)
	{
		uint32_t const bits = (uint32_t)body[at] | ((uint32_t)body[at + 1] << 8) | ((uint32_t)body[at + 2] << 16) | ((uint32_t)body[at + 3] << 24);
		int32_t number = 0;

		memcpy(&number, &bits, sizeof(number));
		return number;
	}

	inline void PutNumber(unsigned char *body, int at, int32_t number)
	{
		uint32_t bits = 0;

		memcpy(&bits, &number, sizeof(bits));
		body[at] = (unsigned char)(bits & 255u);
		body[at + 1] = (unsigned char)((bits >> 8) & 255u);
		body[at + 2] = (unsigned char)((bits >> 16) & 255u);
		body[at + 3] = (unsigned char)((bits >> 24) & 255u);
	}

	// THE OLDEST LAYOUT THAT HOLDS THESE SETTINGS: the newest layout of any field that is not at its default (a value out of its range is held to its default first, as the writer does). The editor
	// writes this one, so a level that asks for layout 1's fields alone stays a layout 1 record
	inline int LayoutFor(const Settings &settings)
	{
		int layout = 1;

		for (Field const &field : kFields)
		{
			int const value = settings.*field.into;
			bool const inRange = value >= field.least && value <= field.most;

			if (inRange && value != field.byDefault && field.sinceLayout > layout)
			{
				layout = field.sinceLayout;
			}
		}

		return layout;
	}

	// WRITING: the record's body for these settings, in the oldest layout that holds them (LayoutFor): BodyBytesOf(that layout) bytes into body, which has room for kBodyBytes. A value out of its range
	// is written as its default, as the reader would take it; the answer is how many were. *layoutWritten, when it is given, says which layout it was
	inline int Write(const Settings &settings, unsigned char *body, int *layoutWritten = nullptr)
	{
		int heldToDefault = 0;
		int const layout = LayoutFor(settings);

		memset(body, 0, kBodyBytes);
		PutNumber(body, 0, layout);

		for (Field const &field : kFields)
		{
			int value = settings.*field.into;

			if (value < field.least || value > field.most)
			{
				value = field.byDefault;
				heldToDefault++;
			}

			if (field.sinceLayout <= layout)
			{
				PutNumber(body, field.at, value);
			}
		}

		if (layoutWritten)
		{
			*layoutWritten = layout;
		}

		return heldToDefault;
	}

	struct Reading
	{
		bool read;              // false: the record is left out whole, and the level plays as if it had none
		const char *why;        // why it was left out, in the log's words; "" when it was read
		int fellBack;           // how many choices were bad, or cut off by the record's end, and took their default
		const char *firstBad;   // the key of the first of them, or ""
	};

	// READING as hostile bytes: the record's body, `bytes` long (its version first), into *settings (every choice starting at its default)
	inline Reading Read(const unsigned char *body, int bytes, Settings *settings)
	{
		Reading reading = { false, "", 0, "" };

		*settings = Settings();

		if (!body || bytes < 4)
		{
			reading.why = "it is too short to hold its version";
			return reading;
		}

		int const version = NumberAt(body, 0);
		int const layout = version & 0xFFFF;
		int const breaking = (int)(((uint32_t)version >> 16) & 0xFFFFu);

		if (layout < 1)
		{
			reading.why = "its layout is 0";
			return reading;
		}

		if (breaking > kNewestBreaking)
		{
			reading.why = "its breaking number is newer than this game knows";
			return reading;
		}

		for (const Field &field : kFields)
		{
			if (field.sinceLayout > layout)
			{
				// a field newer than this record's own layout is no fault: its default, not counted
				settings->*field.into = field.byDefault;
				continue;
			}

			if (field.at + 4 > bytes)
			{
				// cut off by the record's end: its default, counted
				reading.fellBack++;
				reading.firstBad = reading.firstBad[0] ? reading.firstBad : field.key;
				settings->*field.into = field.byDefault;
				continue;
			}

			int const value = NumberAt(body, field.at);

			if (value < field.least || value > field.most)
			{
				if (field.leavesRecordOut)
				{
					*settings = Settings();
					reading.why = "its kind is not none, rain or snow";
					return reading;
				}

				reading.fellBack++;
				reading.firstBad = reading.firstBad[0] ? reading.firstBad : field.key;
				settings->*field.into = field.byDefault;
				continue;
			}

			settings->*field.into = value;
		}

		reading.read = true;
		return reading;
	}
}

#endif
