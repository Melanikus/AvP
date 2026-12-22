// weather_settings.h: THE LEVEL'S OWN WEATHER, one AVPXWTHR record in AvPx's own block, AVPXDATA (avpx_data.h): snow or rain on every module of the level, how fast it builds up,
// how thick it falls and the share of the snow's flakes that are single crystals. Written 2026-12-22 for the AvP port (the rain and snow proof of concept: "Open Inteng will have
// options of how many crystals we want versus snow clumps falling from the sky").
//
// ONE LIST FOR THE GAME AND THE EDITOR: the choices, their ranges and defaults, the record's writer and its hostile reader are here, so the editor and the game cannot disagree
// about a byte. Plain C++ with nothing of the renderer and no game state (the editor includes it from the game's own folder, as it does sun_settings.h).
//
// THE LAYOUT. After the 12-byte heading every AVPXDATA record has, 4-byte little-endian whole numbers:
//   0  version: the layout in its low 16 bits (1 here), the breaking number in its high 16 (0)
//   4  kind: 0 no weather, 1 rain, 2 snow
//   8  build-up: the multiplier, 1 to 3600 (x1 reaches full depth in 3600 seconds, xN in 3600 / N)
//   12 density: drops or flakes for each 100 square metres of open sky, 0 (the kind's own: 1000 snow, 150 rain) or 1 to 1000
//   16 crystal share: for snow, the percent of the flakes that are single crystals, 0 to 100 (the rest are clumps); 30 by default
//   20 spare: 0
// Weather is on every module of the level (a record for single modules comes later). A launch word of the game (-renderweather=) overrides the record (avpx_weather_ask.h).
//
// HOSTILE BYTES (Tao 3): the record is LEFT OUT WHOLE when it is too short for its version, its layout is 0, or its breaking number is newer than this game knows. A kind outside
// 0 to 2 leaves it out too (weather nobody asked for must not be guessed). Any other number outside its range, or cut off by the record's end, takes its default and is counted,
// with the key of the first.

#ifndef WEATHER_SETTINGS_H
#define WEATHER_SETTINGS_H

#include <stdint.h>
#include <string.h>

namespace WeatherSettings
{
	char const kRecordName[] = "AVPXWTHR";

	int const kLayout = 1;
	int const kNewestBreaking = 0;
	int const kVersion = kLayout;     // breaking number 0
	int const kBodyBytes = 24;        // after the 12-byte heading

	enum Kind { kNone = 0, kRain = 1, kSnow = 2 };

	int const kLeastBuildUp = 1, kMostBuildUp = 3600;
	int const kMostDensity = 1000;
	int const kMostCrystalShare = 100;
	int const kDefaultCrystalShare = 30;

	struct Settings
	{
		int kind = kNone;
		int buildUp = 1;
		int density = 0;                          // 0: the kind's own
		int crystalShare = kDefaultCrystalShare;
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

	// WRITING: the record's body, kBodyBytes into body, for these settings. A choice out of its range is written as its default, as the reader would take it; the answer is how many were
	inline int Write(const Settings &settings, unsigned char *body)
	{
		int heldToDefault = 0;

		memset(body, 0, kBodyBytes);
		PutNumber(body, 0, kVersion);

		int kind = settings.kind;
		int buildUp = settings.buildUp;
		int density = settings.density;
		int crystals = settings.crystalShare;

		if (kind < kNone || kind > kSnow)
		{
			kind = kNone;
			heldToDefault++;
		}

		if (buildUp < kLeastBuildUp || buildUp > kMostBuildUp)
		{
			buildUp = 1;
			heldToDefault++;
		}

		if (density < 0 || density > kMostDensity)
		{
			density = 0;
			heldToDefault++;
		}

		if (crystals < 0 || crystals > kMostCrystalShare)
		{
			crystals = kDefaultCrystalShare;
			heldToDefault++;
		}

		PutNumber(body, 4, kind);
		PutNumber(body, 8, buildUp);
		PutNumber(body, 12, density);
		PutNumber(body, 16, crystals);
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

		struct Field
		{
			int at;
			char const *key;
			int *into;
			int least, most;
			int byDefault;
			bool leavesRecordOut;
		};

		Field const fields[4] =
		{
			{ 4,  "kind",         &settings->kind,         kNone,            kSnow,              kNone,                 true },
			{ 8,  "buildUp",      &settings->buildUp,      kLeastBuildUp,    kMostBuildUp,       1,                     false },
			{ 12, "density",      &settings->density,      0,                kMostDensity,       0,                     false },
			{ 16, "crystalShare", &settings->crystalShare, 0,                kMostCrystalShare,  kDefaultCrystalShare,  false }
		};

		for (const Field &field : fields)
		{
			if (field.at + 4 > bytes)
			{
				// cut off by the record's end: its default, counted
				reading.fellBack++;
				reading.firstBad = reading.firstBad[0] ? reading.firstBad : field.key;
				*field.into = field.byDefault;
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
				*field.into = field.byDefault;
				continue;
			}

			*field.into = value;
		}

		reading.read = true;
		return reading;
	}
}

#endif
