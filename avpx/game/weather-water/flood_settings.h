// flood_settings.h: THE LEVEL'S FLOOD AND SNOW, one AVPXFLOD record in AvPx's own block, AVPXDATA (avpx_data.h): what the card's build-up is (water or snow)
// and how it looks and plays. The weather that falls (rain or snow, how fast it builds up, how thick it falls) is AVPXWTHR's (weather_settings.h); this record
// is what lies on the ground.
//
// ONE LIST FOR THE GAME AND THE EDITOR: the fields, their ranges and defaults, the writer and the hostile reader are here, so the editor and the game cannot
// disagree about a byte. Plain C++ with nothing of the renderer and no game state (the editor includes it from the game's own folder, as weather_settings.h).
//
// ONE RECORD FOR BOTH MATERIALS: the card's build-up is one table that holds both snow and water (card_material.h), chosen by one field; a level has one
// material at a time. The fields of the other material are kept as they are and not used.
//
// THE LAYOUT. After the 12-byte heading every AVPXDATA record has, 4-byte little-endian whole numbers:
//   0  version: the layout in its low 16 bits (1 here), the breaking number in its high 16 (0)
//   4  material: 0 snow, 1 water (-rendercardmaterial=). Water needs rain (AVPXWTHR's kind 1, or -renderweather=rain): without it the card stays snow and
//      the log says why, as today. The one field with no "game's own": a build-up is snow or water, never guessed
//   8 on, one number each: the fields of THE TABLE below, in its order, then four numbers written as 0 for the next fields (as AVPXWATR's reserved ones)
// 68 bytes, 80 with the heading: a multiple of 4, as every AVPXDATA record is.
//
// THE GAME'S OWN, -1, in every field of the table: the field leaves its switch as the game starts it, so a level that was never tuned follows the game's
// tuning in every AvPx, today's and a later one's, as a level with no record does. Any other number is the mapper's, and pins it. The editor shows -1 as
// "the game's own" with today's value beside it, read from the game, never written into the record.
//
// THE TABLE (kFields, one list the reader, the writer, the apply and the editor's form all walk; no range or default is typed twice: each is the game's own
// constant, named in the list, which the field's -dev launch word reads through too):
//   at  key            serves  what it sets                                   values (beside -1)                                        its launch word   (every field: from layout 1)
//   8   rainfeeds      water   rain feeds the flood                           1 yes, 0 no: only the level's water sources bring water    -renderwaternorain
//   12  fog            both    the height fog                                 1 on, 0 off                                                -renderfog=height
//   16  wave           water   how hard bodies push the water (bump, mm)      0 to kAvPxCardMostWaveMm                                   -rendercardwave=
//   20  clear          water   how much the shallowest water hides (%)        kAvPxCardLeastClear to kAvPxCardMostClear                  -rendercardclear=
//   24  shake          water   how far the floor moves through running water  0 to kAvPxCardMostShake                                    -rendercardshake=
//   28  mirror         water   how much of the sky's mirror lies over it (%)  0 to kAvPxCardMostMirror                                   -rendercardmirror=
//   32  roughness      water   Manning's n, in thousandths                    kAvPxCardLeastRoughness to kAvPxCardMostRoughness, x 1000  -rendercardroughness=
//   36  rainlook       rain    the rain drawn as another rain (mm an hour)    the whole number at or above kAvPxRainLookFrom (a double) to kAvPxRainLookMost  -renderrainlook=
//   40  balls          snow    the snow's edge, balls a metre                 0 none drawn, or kAvPxSnowBallsLeastPerMetre to ...Most    -rendersnowballs=
//   44  wallfoot       snow    the snow at a wall's foot                      1 keep: its height against the wall; 0 end: down to its floor  -rendersnowwallfoot=
//   48  wallpattern    snow    the side snow's wall pattern                   1 world, 0 old                                             -rendersnowwallpattern=
// FROM WHICH LAYOUT: each field of kFields names the layout it came in (all 1 here). A field the record's own layout predates is the game's own, WHATEVER
// BYTES SIT THERE: a later field goes into one of the reserved numbers, and a layout-1 level is long enough to hold it, so going by size alone would read
// its reserved 0 as the mapper's value and pin it on every old level. The reserved numbers are never read as a field.
// (kAvPxCardLeastRoughness and kAvPxCardMostRoughness are new names for the 0.010 and 0.100 the roughness word holds today as numbers, card_material.h:252:
// the word and this record read the same two.) The fields of the material a level does not use are kept as they are: the editor writes the record whole.
//
// NOT HERE, each kept where it already is (one place for each fact): the wind, which is each water body's own (AVPXWATR's wind_direction, wind_strength,
// wind_size, avpx_data_rules.h); the weather's kind, build-up, density and crystals (AVPXWTHR).
//
// A LEVEL WITHOUT IT plays exactly as today with no launch word: every field the game's own. AN OLDER AvPx leaves the record out ("a kind this AvPx doesn't
// read", avpx_data_rules.cpp) and plays the level as before. A NEWER LAYOUT is read here for the fields this game knows, the rest skipped by the record's size;
// a field newer than the record's layout, or past the record's end, is the game's own (avpx_data_rules.h, THE RECORDS' FUTURE). The editor writes layout 1 until a field of a later one is used.
//
// HOSTILE BYTES (Tao 3): the record is LEFT OUT WHOLE when it is too short to hold its version and its material (8 bytes: a record that holds those but is cut off before
// its fields is NOT left out, its fields past the end being the game's own), its layout is 0, its breaking number is newer than this game knows,
// or its material is not 0 or 1 (a build-up nobody asked for must not be guessed). Any field of the table outside its values and not -1 is the game's own,
// counted, with the key of the first, as AVPXWTHR's are. A second AVPXFLOD in one level is left out: the first is the level's.
//
// APPLIED at the level's load, with no -dev: each field sets what its launch word sets. A launch word that is said wins for its own field only (a test of
// one setting on a mapped level). The values come from the level, the same file for every player of it, so nothing here differs between two players.

#ifndef FLOOD_SETTINGS_H
#define FLOOD_SETTINGS_H

#include <stdint.h>
#include <string.h>

#include "avpx_snow_balls.h"   // kAvPxSnowBallsLeastPerMetre and ...Most: the balls' range
#include "card_material.h"     // the material's two kinds, the water's ranges, the rain look's and the roughness' (standard headers only: the editor includes this file)

namespace FloodSettings
{
	char const kRecordName[] = "AVPXFLOD";

	int const kLayout = 1;
	int const kNewestBreaking = 0;
	int const kVersion = kLayout;     // breaking number 0
	int const kBodyBytes = 68;        // after the 12-byte heading: version, material, the table's eleven fields, four reserved numbers
	int const kReservedNumbers = 4;   // written as 0, never read as a field
	int const kHeadBytes = 8;         // the least a record holds: its version and its material (a record shorter than that cannot say what it is)
	int const kGameOwn = -1;          // in every field of the table: the game's own, as the game starts it
	int const kMostFields = 16;       // the most fields a table holds (the table here has eleven)

	// the yes / no fields' own two numbers (the record's: they are not a game constant's range)
	int const kNo = 0, kYes = 1;

	// a field's index in the table, which is also its order in the record
	enum FieldIndex { kRainFeeds = 0, kFog, kWave, kClear, kShake, kMirror, kRoughness, kRainLook, kBalls, kWallFoot, kWallPattern, kFieldCount };

	// what a field serves: the material whose build-up it tunes (both: either), or the rain that falls
	enum Serves { kServesWater = 1, kServesSnow = 2, kServesBoth = 3, kServesRain = 4 };

	// ONE FIELD OF THE TABLE: its key, where it sits in the record's body, the layout it came in, its values beside -1 (least to most, and 0 too when alsoZero), what it
	// serves, what it sets in words, and the launch word that sets the same
	struct Field
	{
		char const *key;
		int at;
		int layout;
		int least, most;
		bool alsoZero;
		int serves;
		char const *sets;
		char const *word;
	};

	// ROUGHNESS in thousandths, the record's whole number for a Manning's n: the game's constant, rounded
	inline int Thousandths(double n)
	{
		return (int)(n * 1000.0 + 0.5);
	}

	// the rain look's least: the whole number at or above kAvPxRainLookFrom (a double: compared like with like, a whole number never read as under it)
	inline int WholeAtOrAbove(double n)
	{
		return (double)(int)n >= n ? (int)n : (int)n + 1;
	}

	// THE TABLE: eleven rows, in the record's order. Every range is a game constant, named here, never a typed number (roughness and the rain look's least are worked out
	// from constants that are doubles, once, when the table is first asked for)
	inline Field const (&Fields())[kFieldCount]
	{
		static Field const fields[kFieldCount] =
		{
			{ "rainfeeds",   8,  1, kNo, kYes, false, kServesWater, "rain feeds the flood (1 yes, 0 no: only the level's water sources bring water)", "-renderwaternorain" },
			{ "fog",         12, 1, kNo, kYes, false, kServesBoth,  "the height fog (1 on, 0 off)", "-renderfog=height" },
			{ "wave",        16, 1, 0, kAvPxCardMostWaveMm, false, kServesWater, "how hard bodies push the water (the bump, mm)", "-rendercardwave=" },
			{ "clear",       20, 1, kAvPxCardLeastClear, kAvPxCardMostClear, false, kServesWater, "how much the shallowest water hides of its floor (%)", "-rendercardclear=" },
			{ "shake",       24, 1, 0, kAvPxCardMostShake, false, kServesWater, "how far the floor moves seen through running water (pixels at a metre)", "-rendercardshake=" },
			{ "mirror",      28, 1, 0, kAvPxCardMostMirror, false, kServesWater, "how much of the sky's mirror lies over the water (%)", "-rendercardmirror=" },
			{ "roughness",   32, 1, Thousandths(kAvPxCardLeastRoughness), Thousandths(kAvPxCardMostRoughness), false, kServesWater, "Manning's n, in thousandths", "-rendercardroughness=" },
			{ "rainlook",    36, 1, WholeAtOrAbove(kAvPxRainLookFrom), kAvPxRainLookMost, false, kServesRain, "the rain drawn as another rain (mm an hour)", "-renderrainlook=" },
			{ "balls",       40, 1, kAvPxSnowBallsLeastPerMetre, kAvPxSnowBallsMostPerMetre, true, kServesSnow, "the snow's edge, balls a metre (0: none drawn)", "-rendersnowballs=" },
			{ "wallfoot",    44, 1, kNo, kYes, false, kServesSnow, "the snow at a wall's foot (1 keep its height against the wall, 0 end down to its floor)", "-rendersnowwallfoot=" },
			{ "wallpattern", 48, 1, kNo, kYes, false, kServesSnow, "the side snow's wall pattern (1 world, 0 old)", "-rendersnowwallpattern=" }
		};

		return fields;
	}

	// whether a number is a value of the field (itself, not the game's own)
	inline bool Holds(Field const &field, int value)
	{
		return (value >= field.least && value <= field.most) || (field.alsoZero && value == 0);
	}

	// THE LEVEL'S CHOICES: the material (0 snow, 1 water: kAvPxCardMaterialSnow, kAvPxCardMaterialWater) and one number a field of the table, each -1, the game's own, until set
	struct Settings
	{
		int material = kAvPxCardMaterialSnow;
		int field[kMostFields];

		Settings()
		{
			for (int &one : field)
			{
				one = kGameOwn;
			}
		}
	};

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

	// WRITING: the record's body, kBodyBytes into body, for these settings, in layout 1. A field outside its values and not -1 is written as -1, the game's own, as the reader
	// would take it; a material that is not 0 or 1 is written as snow (a build-up is never guessed); the answer is how many were held back
	inline int Write(Settings const &settings, unsigned char *body)
	{
		int held = 0;
		Field const (&fields)[kFieldCount] = Fields();

		memset(body, 0, kBodyBytes);
		PutNumber(body, 0, kVersion);

		int material = settings.material;

		if (material != kAvPxCardMaterialSnow && material != kAvPxCardMaterialWater)
		{
			material = kAvPxCardMaterialSnow;
			held++;
		}

		PutNumber(body, 4, material);

		for (int i = 0; i < kFieldCount; i++)
		{
			int value = settings.field[i];

			if (value != kGameOwn && !Holds(fields[i], value))
			{
				value = kGameOwn;
				held++;
			}

			PutNumber(body, fields[i].at, value);
		}

		return held;   // (the reserved numbers stay 0)
	}

	struct Reading
	{
		bool read;              // false: the record is left out whole, and the level plays as if it had none
		char const *why;        // why it was left out, in the log's words; "" when it was read
		int fellBack;           // how many fields were outside their values and took the game's own (a field the record's layout predates, or past the record's end, is not counted)
		char const *firstBad;   // the key of the first of them, or ""
	};

	// READING as hostile bytes: the record's body, `bytes` long (its version first), by a table of `count` fields (the game's own Fields() unless a test passes another) into
	// *settings, every field starting at -1. A field the record's layout predates (its table row names a later layout) is the game's own, whatever bytes sit there; so is a field
	// past the record's end, one that holds -1, and one outside its values (that last counted, with the key of the first)
	inline Reading ReadWith(Field const *fields, int count, const unsigned char *body, int bytes, Settings *settings)
	{
		Reading reading = { false, "", 0, "" };

		*settings = Settings();

		if (!fields || count < 0 || count > kMostFields)
		{
			reading.why = "its table is not one this game holds";
			return reading;
		}

		if (!body || bytes < kHeadBytes)
		{
			reading.why = "it is too short to hold its version and its material";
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

		int const material = NumberAt(body, 4);

		if (material != kAvPxCardMaterialSnow && material != kAvPxCardMaterialWater)
		{
			reading.why = "its material is not 0 (snow) or 1 (water)";
			return reading;
		}

		settings->material = material;

		for (int i = 0; i < count; i++)
		{
			Field const &field = fields[i];

			if (field.layout > layout || field.at < kHeadBytes || field.at + 4 > bytes)
			{
				continue;   // newer than the record, or past its end: the game's own
			}

			int const value = NumberAt(body, field.at);

			if (value == kGameOwn)
			{
				continue;
			}

			if (!Holds(field, value))
			{
				reading.fellBack++;
				reading.firstBad = reading.firstBad[0] ? reading.firstBad : field.key;
				continue;
			}

			settings->field[i] = value;
		}

		reading.read = true;
		return reading;
	}

	inline Reading Read(const unsigned char *body, int bytes, Settings *settings)
	{
		return ReadWith(Fields(), kFieldCount, body, bytes, settings);
	}
}

#endif
