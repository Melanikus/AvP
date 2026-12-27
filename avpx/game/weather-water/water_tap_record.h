// water_tap_record.h: A LEVEL'S OWN WATER SOURCES AND WATER DRAINS, one AVPXTAPS item each, in AvPx's own block, AVPXDATA (avpx_data.h). Written 2026-12-27
// for the AvP port. A SOURCE is a flat portal, round or four-sided, that pours a told flow of water; a DRAIN is a flat shape that takes water out, up to a told
// flow, while the water stands above its height. How the water then moves is the flood's (water_taps.h): this file holds only what the mapper put in the level.
//
// ONE LIST FOR THE GAME AND THE EDITOR: the fields, their ranges, the writer and the hostile reader are here, so the editor and the game cannot disagree about a
// byte. Plain C++ with nothing of the renderer and no game state (the editor includes it from the game's own folder, as it does weather_settings.h).
//
// WHAT IS STORED IS THE MAPPER'S INTENT, never how the water is worked out: a place, a shape, a turn, a flow. The flood's own sums may change; this record does not
// change with them.
//
// THE LAYOUT. One item a tap. After the 12-byte heading an AVPXDATA record has (or as one item of the kind's packed record, avpx_data_rules.h ONE RECORD PER
// KIND), 4-byte little-endian numbers:
//   0  version: the layout in its low 16 bits (1 here), the breaking number in its high 16 (0)
//   4  id: 1 or more, unique in the level (no two taps of one level hold one), so a switch, the selection and undo can name one tap
//   8  kind: 1 a source, 2 a drain
//   12 shape: 1 a circle, 2 a rectangle
//   16 x, 20 y, 24 z: the middle of the shape, in the FILE'S OWN UNITS, before the level's scale, as a placed object's place is (OBJHEAD1). y grows DOWN: a drain
//      300 above a floor has a y 300 smaller than the floor's
//   28 across: a circle's radius; a rectangle's half width, along the shape's own x
//   32 along: a rectangle's half length, along the shape's own z; 0 for a circle
//   36 turn: four fractions x, y, z, w (IEEE 754 single numbers), as a placed object's turn is stored. Unturned (0, 0, 0, 1), a source lies flat and pours DOWN,
//      along its own +y. A drain is never turned: it lies flat, and its four numbers are 0 (the bits 0, as the writer writes them). The numbers are kept as
//      they are stored, so a tap read and written back changes no byte; they are made 1 long where they are used (TurnOneLong)
//   52 flow: millilitres a second (1000 is one litre a second); a source pours it, a drain takes at most it. One litre over one square metre is 1 mm of depth
//   56 on at the start: 1 yes, 0 no (for switches, later)
//   60 name: kNameBytes bytes: 0 to 31 plain letters (the bytes 32 to 126), a NUL, then only zeros
// 92 bytes, 104 with the heading: a multiple of 4, as every AVPXDATA record is.
//
// HOSTILE BYTES (Tao 3): an item is LEFT OUT WHOLE, with the reason in the log's words, when it is too short for its version or not a multiple of 4 bytes, its
// layout is 0 or its breaking number newer than this game knows, its kind or shape is not one of the lists above (a tap nobody asked for must not be guessed), or
// any number is outside its range, a source's turn is not a turn, a drain holds a turn, or the name is not plain. Nothing here takes a default: every field is
// the mapper's, and a wrong one means the item is not the one the mapper made. The level still plays without it.
//
// THE LEVEL'S LIST (Level, Take, WhyNotIn): at most kMostSources sources and kMostDrains drains, and no two taps with one id; what is past those is left out too. Where the
// level puts each tap (its scale, its box) and where its water lands are the game's, after every record is read (projload.cpp, water_taps.h).

#ifndef WATER_TAP_RECORD_H
#define WATER_TAP_RECORD_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "real_numbers.h"   // IsRealNumberFrom: a number told to be a real one by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)

namespace WaterTapRecord
{
	char const kRecordName[] = "AVPXTAPS";

	int const kLayout = 1;
	int const kNewestBreaking = 0;
	int const kVersion = kLayout;             // breaking number 0

	int const kIdAt = 4, kKindAt = 8, kShapeAt = 12, kPlaceAt = 16, kAcrossAt = 28, kAlongAt = 32, kTurnAt = 36, kFlowAt = 52, kOnAt = 56, kNameAt = 60;
	int const kNameBytes = 32;
	int const kBodyBytes = kNameAt + kNameBytes;   // 92 after the 12-byte heading

	enum Kind { kSource = 1, kDrain = 2 };        // the same numbers as the flood's (water_taps.h AvPxWaterTaps::Kind)
	enum Shape { kCircle = 1, kRectangle = 2 };

	int const kMostSources = 64, kMostDrains = 64;     // a level's (ours, 2026-12-27: the flood's picture has room for many more; a list a mapper can still read)
	int const kFarthest = 1 << 24;                     // a place, either way, in the file's units: the loader's own bound for a place (chunk.hpp CheckPlace)
	int const kLeastSize = 50, kMostSize = 100000;     // a radius, half width or half length, in the file's units: 50 mm to 100 m at a scale of 1
	int const kMostFlow = 100000000;                   // millilitres a second: 100,000 litres, the flood's own most (water_taps.h kTapMostLitres)

	// One tap, as the level means it
	struct Tap
	{
		int32_t id = 0;
		int kind = kSource;
		int shape = kCircle;
		int32_t place[3] = { 0, 0, 0 };              // x, y, z, the file's units, y down
		int32_t across = 0;                           // a circle's radius; a rectangle's half width, along its own x
		int32_t along = 0;                            // a rectangle's half length, along its own z; 0 for a circle
		float turn[4] = { 0.0f, 0.0f, 0.0f, 1.0f };   // a source's x, y, z, w, 1 long; a drain's is not stored (written as four 0, read as unturned)
		int32_t flow = 0;                             // millilitres a second
		int onAtStart = 1;                            // 1 yes, 0 no
		std::string name;                             // 0 to 31 plain letters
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

	// THE RULES A TAP KEEPS, in the fields' order: "" when it keeps every one, else the log's words for the first it breaks. The writer and the reader both ask this,
	// so the editor refuses to write what the game would leave out
	inline std::string WhyNot(const Tap &tap)
	{
		if (tap.id < 1)
		{
			return "its id " + std::to_string(tap.id) + " is not 1 or more";
		}

		if (tap.kind != kSource && tap.kind != kDrain)
		{
			return "its kind " + std::to_string(tap.kind) + " is not 1 (a source) or 2 (a drain)";
		}

		if (tap.shape != kCircle && tap.shape != kRectangle)
		{
			return "its shape " + std::to_string(tap.shape) + " is not 1 (a circle) or 2 (a rectangle)";
		}

		for (int i = 0; i < 3; i++)
		{
			if (tap.place[i] < -kFarthest || tap.place[i] > kFarthest)
			{
				return std::string("its ") + "xyz"[i] + " " + std::to_string(tap.place[i]) + " is past +-" + std::to_string(kFarthest);
			}
		}

		bool const round = tap.shape == kCircle;
		char const *const acrossName = round ? "radius" : "half width";

		if (tap.across < kLeastSize || tap.across > kMostSize)
		{
			return std::string("its ") + acrossName + " " + std::to_string(tap.across) + " is not " + std::to_string(kLeastSize) + " to " + std::to_string(kMostSize);
		}

		if (round && tap.along != 0)
		{
			return "a circle's half length is " + std::to_string(tap.along) + ", not 0";
		}

		if (!round && (tap.along < kLeastSize || tap.along > kMostSize))
		{
			return "its half length " + std::to_string(tap.along) + " is not " + std::to_string(kLeastSize) + " to " + std::to_string(kMostSize);
		}

		// A SOURCE'S TURN, as a placed object's is held (chunk.hpp TurnPartFits; AVPXPRNT's rule, avpx_data_rules.h): each part a real number from -2 to 2, and the
		// four a turn, their squares adding to 1 give or take 2%, so it never stretches what it turns. A drain has no turn
		if (tap.kind == kSource)
		{
			double squares = 0.0;

			for (int i = 0; i < 4; i++)
			{
				if (!IsRealNumberFrom(tap.turn[i], -2.0f, 2.0f))
				{
					return std::string("its turn's ") + "xyzw"[i] + " isn't a real number from -2 to 2";
				}

				squares += (double)tap.turn[i] * (double)tap.turn[i];
			}

			if (squares < 0.98 || squares > 1.02)
			{
				char sum[32];

				snprintf(sum, sizeof(sum), "%.3f", squares);
				return std::string("its turn isn't a turn: its four parts' squares add to ") + sum + ", not 1";
			}
		}

		if (tap.flow < 0 || tap.flow > kMostFlow)
		{
			return "its flow " + std::to_string(tap.flow) + " is not 0 to " + std::to_string(kMostFlow) + " millilitres a second";
		}

		if (tap.onAtStart != 0 && tap.onAtStart != 1)
		{
			return "its on at the start is " + std::to_string(tap.onAtStart) + ", not 0 or 1";
		}

		if (tap.name.size() > (size_t)kNameBytes - 1u)
		{
			return "its name is " + std::to_string(tap.name.size()) + " letters, past " + std::to_string(kNameBytes - 1);
		}

		for (char const letter : tap.name)
		{
			unsigned char const byte = (unsigned char)letter;

			if (byte < 32 || byte > 126)
			{
				return "its name has a byte that isn't a plain letter (32 to 126)";
			}
		}

		return std::string();
	}

	// WRITING: the tap's body, kBodyBytes into body. False, with *why and nothing but zeros written, when the tap breaks a rule (WhyNot)
	inline bool Write(const Tap &tap, unsigned char *body, std::string *why)
	{
		memset(body, 0, kBodyBytes);

		std::string const bad = WhyNot(tap);

		if (!bad.empty())
		{
			if (why)
			{
				*why = bad;
			}

			return false;
		}

		PutNumber(body, 0, kVersion);
		PutNumber(body, kIdAt, tap.id);
		PutNumber(body, kKindAt, tap.kind);
		PutNumber(body, kShapeAt, tap.shape);

		for (int i = 0; i < 3; i++)
		{
			PutNumber(body, kPlaceAt + 4 * i, tap.place[i]);
		}

		PutNumber(body, kAcrossAt, tap.across);
		PutNumber(body, kAlongAt, tap.along);

		for (int i = 0; i < 4 && tap.kind == kSource; i++)
		{
			int32_t bits = 0;

			memcpy(&bits, &tap.turn[i], sizeof(bits));
			PutNumber(body, kTurnAt + 4 * i, bits);
		}

		PutNumber(body, kFlowAt, tap.flow);
		PutNumber(body, kOnAt, tap.onAtStart);
		memcpy(body + kNameAt, tap.name.data(), tap.name.size() < (size_t)kNameBytes ? tap.name.size() : (size_t)kNameBytes - 1u);
		return true;
	}

	// READING as hostile bytes: an item's body, `bytes` long (its version first), into *tap. False, with *why in the log's words, when it is left out whole; *tap
	// is then a Tap() again
	inline bool Read(const unsigned char *body, int bytes, Tap *tap, std::string *why)
	{
		std::string unused;
		std::string &said = why ? *why : unused;

		*tap = Tap();
		said.clear();

		if (!body || bytes < 4)
		{
			said = "it is too short to hold its version";
			return false;
		}

		int const version = NumberAt(body, 0);
		int const layout = version & 0xFFFF;
		int const breaking = (int)(((uint32_t)version >> 16) & 0xFFFFu);

		if (layout < 1)
		{
			said = "its layout is 0";
			return false;
		}

		if (breaking > kNewestBreaking)
		{
			said = "its breaking number " + std::to_string(breaking) + " is newer than this game knows";
			return false;
		}

		// its size: layout 1 is kBodyBytes exactly; a newer layout only adds fields at the end, 4 bytes each (avpx_data_rules.h THE RECORDS' FUTURE)
		if (bytes < kBodyBytes)
		{
			said = "it is " + std::to_string(bytes) + " bytes, shorter than layout 1's " + std::to_string(kBodyBytes);
			return false;
		}

		if (layout == 1 && bytes != kBodyBytes)
		{
			said = "it is " + std::to_string(bytes) + " bytes: layout 1 is " + std::to_string(kBodyBytes);
			return false;
		}

		if (bytes % 4 != 0)
		{
			said = "it is " + std::to_string(bytes) + " bytes, not a multiple of 4";
			return false;
		}

		// the name's field: plain letters, a NUL, then only zeros
		int nul = -1;

		for (int i = 0; i < kNameBytes; i++)
		{
			unsigned char const byte = body[kNameAt + i];

			if (nul < 0 && byte == 0)
			{
				nul = i;
			}
			else if (nul < 0 && (byte < 32 || byte > 126))
			{
				said = "its name has a byte that isn't a plain letter (32 to 126)";
				return false;
			}
			else if (nul >= 0 && byte != 0)
			{
				said = "its name's field has bytes after the name's end";
				return false;
			}
		}

		if (nul < 0)
		{
			said = "its name's field has no NUL in its " + std::to_string(kNameBytes) + " bytes";
			return false;
		}

		tap->id = NumberAt(body, kIdAt);
		tap->kind = NumberAt(body, kKindAt);
		tap->shape = NumberAt(body, kShapeAt);

		for (int i = 0; i < 3; i++)
		{
			tap->place[i] = NumberAt(body, kPlaceAt + 4 * i);
		}

		tap->across = NumberAt(body, kAcrossAt);
		tap->along = NumberAt(body, kAlongAt);

		// a drain's turn is four 0, the bits the writer writes (a -0 too is refused: written back it would change a byte): a drain whose bytes hold anything else
		// is not one this layout makes
		for (int i = 0; i < 4 && tap->kind == kDrain; i++)
		{
			if (NumberAt(body, kTurnAt + 4 * i) != 0)
			{
				*tap = Tap();
				said = "a drain's turn is not four 0";
				return false;
			}
		}

		for (int i = 0; i < 4 && tap->kind == kSource; i++)
		{
			int32_t const bits = NumberAt(body, kTurnAt + 4 * i);

			memcpy(&tap->turn[i], &bits, sizeof(bits));
		}

		tap->flow = NumberAt(body, kFlowAt);
		tap->onAtStart = NumberAt(body, kOnAt);
		tap->name.assign((const char *)body + kNameAt, (size_t)nul);

		std::string const bad = WhyNot(*tap);

		if (!bad.empty())
		{
			*tap = Tap();
			said = bad;
			return false;
		}

		return true;
	}

	// THE TURN AS IT IS USED, by the game and the editor alike: a source's stored turn made 1 long (WhyNot has held its length to 1% of that, so it is never near
	// 0); a drain's, and a tap that breaks a rule, unturned. Into q: x, y, z, w
	inline void TurnOneLong(const Tap &tap, double q[4])
	{
		q[0] = 0.0;
		q[1] = 0.0;
		q[2] = 0.0;
		q[3] = 1.0;

		if (tap.kind != kSource || !WhyNot(tap).empty())
		{
			return;
		}

		double const length = sqrt((double)tap.turn[0] * tap.turn[0] + (double)tap.turn[1] * tap.turn[1] + (double)tap.turn[2] * tap.turn[2] + (double)tap.turn[3] * tap.turn[3]);

		for (int i = 0; i < 4; i++)
		{
			q[i] = (double)tap.turn[i] / length;
		}
	}

	// THE LEVEL'S LIST of taps, as its records are read
	struct Level
	{
		std::vector<Tap> taps;
		int sources = 0, drains = 0;
		int leftOut = 0;           // items read and left out, each said in the log
	};

	// THE LEVEL'S RULES for one more tap, beside the taps already in `level`: "" when it may join them, else the log's words. The editor asks it before Create, and
	// before Edit with a level that holds the others only; Take asks it for each item read
	inline std::string WhyNotIn(const Level &level, const Tap &tap)
	{
		if (tap.kind == kSource && level.sources >= kMostSources)
		{
			return "a level has at most " + std::to_string(kMostSources) + " water sources";
		}

		if (tap.kind == kDrain && level.drains >= kMostDrains)
		{
			return "a level has at most " + std::to_string(kMostDrains) + " water drains";
		}

		for (Tap const &earlier : level.taps)
		{
			if (earlier.id == tap.id)
			{
				return "its id " + std::to_string(tap.id) + " is another tap's of this level (the first is kept)";
			}
		}

		return std::string();
	}

	// One item taken into the level's list: read (Read), then held to the level's rules (WhyNotIn). False, with *why, when it is left out (counted)
	inline bool Take(Level *level, const unsigned char *body, int bytes, std::string *why)
	{
		Tap tap;
		std::string said;

		if (Read(body, bytes, &tap, &said))
		{
			said = WhyNotIn(*level, tap);
		}

		if (!said.empty())
		{
			level->leftOut++;

			if (why)
			{
				*why = said;
			}

			return false;
		}

		level->taps.push_back(tap);
		level->sources += tap.kind == kSource ? 1 : 0;
		level->drains += tap.kind == kDrain ? 1 : 0;
		return true;
	}
}

#endif
