// flow_settings.h: THE WATER'S PLACED THINGS, one AVPXFLOW record in AvPx's own block, AVPXDATA (avpx_data.h): a breach (water let into the level at a place), a drain (water taken
// out), and a door that holds water. Written 2026-12-24 for the AvP port (the weather and water record page of the project's docs, section AVPXFLOW).
//
// INTENT (one line): a map maker places a break in a pipe, a drain in a floor, a door that keeps the water back, and the level plays the same in every later AvPx, however the
// water's sums are rewritten. So no field names a cell, a sheet, a step or a picture on the card: a place in the level's units, water as millilitres a second and litres, a time
// in seconds, and a door or switch named the way every record of AvPx names an object.
//
// ONE LIST FOR THE GAME AND THE EDITOR (the same pattern as weather_settings.h): the fields of each item, their ranges and defaults, the writer and the hostile reader are here, plain
// C++ with nothing of the renderer and no game state.
//
// THE RECORD is a packed record of items (avpx_data_rules.h, ONE RECORD PER KIND), one item a placed thing, each item starting with its own version (the layout in its low 16 bits,
// the breaking number in its high 16, both as AVPXWTHR's), so a level can mix them. EVERY NUMBER IS A 4-BYTE WHOLE NUMBER: there is no fraction field anywhere, so no number that is
// no number can come in through the record (Tao 3; the lesson of 2026-12-24, when a NaN compared under /fp:fast came out true).
// An item (body bytes, little-endian whole numbers, the version first):
//   0 version   4 kind: 1 a breach, 2 a drain, 3 a door that holds water
// A BREACH (kind 1; 124 bytes):
//   8 at x   12 at y   16 at z       the point it lets water in
//   20 to x  24 to y   28 to z       for an edge, its other end; the same as at for a point
//   32 ml a second                   how much water it lets in, 1 to 100,000,000 millilitres a second
//   36 up to y                       it lets water in while the water's surface where it lands stands below this height (the game's y grows DOWN), none at or above it
//   40 starts                        0 at the level's start, 1 after `after` seconds, 2 when the switch `by` is thrown
//   44 after                         seconds, 0 to 86400
//   48 by index, 52 by name (64)     the switch, when starts is 2: its object index and its name (1 to 63 plain letters, a NUL, then zeros)
//   116 litres in all                how much it lets in before it stops for good, 0 to 2,000,000,000 (0: no total)
//   120 for seconds                  how long it runs before it stops for good, 0 to 86400 (0: no time)
// A DRAIN (kind 2; 104 bytes): 8 at x, 12 at y, 16 at z; 20 radius (100 to 20000, 500: the area it takes from); 24 ml a second (0 to 100,000,000; 0: all that reaches it);
//   28 starts, 32 after, 36 by index, 40 by name (64) as a breach's.
// A DOOR THAT HOLDS WATER (kind 3; 80 bytes): 8 door index, 12 door name (64): the door; 76 holds: 1 keeps the water back while shut and lets it through when it opens or is
//   destroyed, 0 the water passes it as if it were not there. A door with no item keeps the game's own rule.
// A place is whole numbers in the level's units and frame, as a placed object's, before the level's scale. THE RANGE A PLACE IS HELD TO is a FIXED number, +-kFarthest (2^24, 16,777,216 units),
// the same one every AVPXDATA record holds its places to (avpx_data_rules.h kFarthest: so that no width, area or count made from two places can pass 32 bits), and NOT the level's own box:
// this header knows no level. Whether a place lies inside the level's own box is the game's to ask once it has the level (and a place outside every module simply finds no water).
// Two items that name the SAME door (the same object of the level): the first is kept, the second is left out and the log says so (projload.cpp TakeFlow; DoorTaken below).
//
// HOSTILE BYTES (Tao 3): an item is LEFT OUT WHOLE when it is too short for its version and kind (8 bytes), its layout is 0, its breaking number is newer than this game knows, its kind is not 1 to 3, or
// a number it cannot do without is out of its range (a breach's or a drain's place, a breach's rate, a door's name). Any other number out of its range, or cut off by the item's end,
// takes its default and is counted, with the key of the first. A switch's name that is no name leaves its `starts` at 0 (said), never a guess.

#ifndef FLOW_SETTINGS_H
#define FLOW_SETTINGS_H

#include <stdint.h>
#include <string.h>

#include <string>
#include <vector>

namespace FlowSettings
{
	char const kRecordName[] = "AVPXFLOW";

	int const kLayout = 1;
	int const kNewestBreaking = 0;
	int const kNameBytes = 64;                 // an object's name: 1 to 63 plain letters, a NUL, then zeros (the other records' own)
	int const kFarthest = 1 << 24;             // every place within +-2^24 before any sum, as avpx_data_rules.h's
	int const kMostSeconds = 86400;
	int const kMostMlASecond = 100000000;
	int const kMostLitres = 2000000000;
	int const kLeastRadius = 100, kMostRadius = 20000, kDefaultRadius = 500;

	enum Kind { kNoKind = 0, kBreach = 1, kDrain = 2, kDoor = 3 };
	enum Starts { kAtStart = 0, kAfterSeconds = 1, kBySwitch = 2 };

	// the bytes of an item of a kind in layout 1
	int const kBreachBytes = 124, kDrainBytes = 104, kDoorBytes = 80;

	// HOW MANY OF EACH KIND THE GAME KEEPS, in the file's order (the rest are named in the log, never silently dropped). Doors: 32, the hatch pass's own (snowCardDoors.psh, Doors[32]).
	// Breaches and drains: 64 each, OURS for now: the sums that honour them are not written, so the number is a bound on the log and the record, to be set from the constants a
	// frame can send up when they are
	int const kMostDoors = 32, kMostBreaches = 64, kMostDrains = 64;

	inline int MostOf(int kind)
	{
		return kind == 1 ? kMostBreaches : (kind == 2 ? kMostDrains : kMostDoors);
	}

	inline int BytesOf(int kind)
	{
		return kind == kBreach ? kBreachBytes : (kind == kDrain ? kDrainBytes : (kind == kDoor ? kDoorBytes : 0));
	}

	struct Item
	{
		int kind = kNoKind;
		int atX = 0, atY = 0, atZ = 0;
		int toX = 0, toY = 0, toZ = 0;
		int mlASecond = 0;
		int upToY = 0;
		int starts = kAtStart;
		int after = 0;
		int byIndex = 0;
		std::string byName;                    // when starts is kBySwitch
		int litresInAll = 0;
		int forSeconds = 0;
		int radius = kDefaultRadius;           // a drain's
		int doorIndex = 0;
		std::string doorName;
		int holds = 1;
	};

	// ONE FIELD OF AN ITEM, everything about it in one place (the editor's form reads it too):
	//   kinds         the kinds of item it is in, as bits (1 << kind)
	//   at, into      the byte it lives at in that kind's body (a field has the same place in every kind it is in, except where the kinds differ: see kFields below, a row for each), and the Item member
	//   key, words    its name in the log and the tests, and what a map maker reads
	//   least, most, byDefault   its range, and what a value out of it, or cut off by the item's end, becomes
	//   needed        a value out of its range leaves the whole item out (no default would be a guess)
	//   sameAs        a member this one takes when out of its range (an edge's other end is its first), or null
	struct Field
	{
		int kind;
		int at;
		int Item::*into;
		char const *key;
		char const *words;
		int least, most, byDefault;
		bool needed;
		int Item::*sameAs;
	};

	int const kBox = kFarthest;

	Field const kFields[] =
	{
		// a breach
		{ kBreach, 8,   &Item::atX,        "atX",        "WHERE IT LETS WATER IN, ACROSS",        -kBox, kBox,        0,   true,  nullptr },
		{ kBreach, 12,  &Item::atY,        "atY",        "WHERE IT LETS WATER IN, HEIGHT",        -kBox, kBox,        0,   true,  nullptr },
		{ kBreach, 16,  &Item::atZ,        "atZ",        "WHERE IT LETS WATER IN, ALONG",         -kBox, kBox,        0,   true,  nullptr },
		{ kBreach, 20,  &Item::toX,        "toX",        "AN EDGE'S OTHER END, ACROSS",           -kBox, kBox,        0,   false, &Item::atX },
		{ kBreach, 24,  &Item::toY,        "toY",        "AN EDGE'S OTHER END, HEIGHT",           -kBox, kBox,        0,   false, &Item::atY },
		{ kBreach, 28,  &Item::toZ,        "toZ",        "AN EDGE'S OTHER END, ALONG",            -kBox, kBox,        0,   false, &Item::atZ },
		{ kBreach, 32,  &Item::mlASecond,  "mlASecond",  "MILLILITRES A SECOND",                  1,     kMostMlASecond, 1,  true,  nullptr },
		{ kBreach, 36,  &Item::upToY,      "upToY",      "LETS WATER IN WHILE THE SURFACE STANDS BELOW THIS HEIGHT", -kBox, kBox, 0, false, &Item::atY },
		{ kBreach, 40,  &Item::starts,     "starts",     "STARTS AT THE LEVEL'S START, AFTER SECONDS, OR BY A SWITCH", kAtStart, kBySwitch, kAtStart, false, nullptr },
		{ kBreach, 44,  &Item::after,      "after",      "SECONDS AFTER THE START",               0,     kMostSeconds, 0,   false, nullptr },
		{ kBreach, 48,  &Item::byIndex,    "byIndex",    "THE SWITCH'S OBJECT NUMBER",            0,     kBox,         0,   false, nullptr },
		{ kBreach, 116, &Item::litresInAll, "litresInAll", "LITRES IN ALL BEFORE IT STOPS (0: NO TOTAL)", 0, kMostLitres, 0, false, nullptr },
		{ kBreach, 120, &Item::forSeconds, "forSeconds", "SECONDS IT RUNS BEFORE IT STOPS (0: NO TIME)", 0, kMostSeconds, 0,  false, nullptr },
		// a drain
		{ kDrain,  8,   &Item::atX,        "atX",        "WHERE IT TAKES WATER, ACROSS",          -kBox, kBox,        0,   true,  nullptr },
		{ kDrain,  12,  &Item::atY,        "atY",        "WHERE IT TAKES WATER, HEIGHT",          -kBox, kBox,        0,   true,  nullptr },
		{ kDrain,  16,  &Item::atZ,        "atZ",        "WHERE IT TAKES WATER, ALONG",           -kBox, kBox,        0,   true,  nullptr },
		{ kDrain,  20,  &Item::radius,     "radius",     "THE AREA IT TAKES FROM, 100 TO 20000",  kLeastRadius, kMostRadius, kDefaultRadius, false, nullptr },
		{ kDrain,  24,  &Item::mlASecond,  "mlASecond",  "MILLILITRES A SECOND (0: ALL THAT REACHES IT)", 0, kMostMlASecond, 0, false, nullptr },
		{ kDrain,  28,  &Item::starts,     "starts",     "STARTS AT THE LEVEL'S START, AFTER SECONDS, OR BY A SWITCH", kAtStart, kBySwitch, kAtStart, false, nullptr },
		{ kDrain,  32,  &Item::after,      "after",      "SECONDS AFTER THE START",               0,     kMostSeconds, 0,   false, nullptr },
		{ kDrain,  36,  &Item::byIndex,    "byIndex",    "THE SWITCH'S OBJECT NUMBER",            0,     kBox,         0,   false, nullptr },
		// a door that holds water
		{ kDoor,   8,   &Item::doorIndex,  "doorIndex",  "THE DOOR'S OBJECT NUMBER",              0,     kBox,         0,   true,  nullptr },
		{ kDoor,   76,  &Item::holds,      "holds",      "1 KEEPS THE WATER BACK WHILE SHUT, 0 LETS IT PASS", 0, 1,      1,   false, nullptr },
	};

	int const kFieldCount = (int)(sizeof(kFields) / sizeof(kFields[0]));

	// where each kind keeps its two names (a switch's for a breach and a drain, a door's), and the field of `starts` that says the switch is used
	inline int NameAt(int kind)
	{
		return kind == kBreach ? 52 : (kind == kDrain ? 40 : (kind == kDoor ? 12 : 0));
	}

	// TWO ITEMS, ONE DOOR: the objects (any address that names one object of the level) the kept door items have taken already. True, and the object noted, when this door is new; false when an
	// item has it already, and then the later item is left out. No object (null) is never taken: the caller leaves that item out before asking
	inline bool DoorTaken(std::vector<const void *> *taken, const void *door)
	{
		if (!taken || !door)
		{
			return false;
		}

		for (const void *one : *taken)
		{
			if (one == door)
			{
				return false;
			}
		}

		taken->push_back(door);
		return true;
	}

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

	// A NAME as the other records have it: 1 to 63 plain letters (a space to a tilde), a NUL, then zeros to the end of its 64 bytes. "" is a good name read; why says what is wrong with a bad one
	inline bool NameRead(const unsigned char *body, int at, std::string *name, std::string *why)
	{
		int length = 0;

		name->clear();

		while (length < kNameBytes && body[at + length] != 0)
		{
			unsigned char const c = body[at + length];

			if (c < 0x20 || c > 0x7E)
			{
				*why = "its name has a character that is not plain";
				return false;
			}

			length++;
		}

		if (length == 0)
		{
			*why = "its name is empty";
			return false;
		}

		if (length >= kNameBytes)
		{
			*why = "its name has no end";
			return false;
		}

		for (int i = length; i < kNameBytes; i++)
		{
			if (body[at + i] != 0)
			{
				*why = "its name has something after its end";
				return false;
			}
		}

		name->assign((const char *)body + at, (size_t)length);
		return true;
	}

	struct Reading
	{
		bool read = false;          // false: the item is left out whole
		std::string why;            // why, in the log's words; "" when it was read
		int fellBack = 0;           // how many numbers took their default (out of their range, or cut off by the item's end), and a switch's name that was no name
		std::string firstBad;       // the key of the first of them, or ""
		Item item;
	};

	namespace Inner
	{
		inline void Bad(Reading *reading, char const *key)
		{
			reading->fellBack++;

			if (reading->firstBad.empty())
			{
				reading->firstBad = key;
			}
		}
	}

	// READING an item as hostile bytes: its `bytes`, its version first
	inline Reading Read(const unsigned char *body, int bytes)
	{
		Reading reading;

		if (!body || bytes < 8)
		{
			reading.why = "it is too short to hold its version and its kind";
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

		int const kind = NumberAt(body, 4);

		if (kind < kBreach || kind > kDoor)
		{
			reading.why = "its kind is not a breach, a drain or a door";
			return reading;
		}

		Item item;

		item.kind = kind;

		for (Field const &field : kFields)
		{
			if (field.kind != kind)
			{
				continue;
			}

			// a field cut off by the item's end is a value out of its range
			int const value = field.at + 4 > bytes ? field.least - 1 : NumberAt(body, field.at);

			if (value < field.least || value > field.most)
			{
				if (field.needed)
				{
					reading.why = std::string("its ") + field.key + (field.at + 4 > bytes ? " is cut off by its end" : " is out of its range");
					return reading;
				}

				Inner::Bad(&reading, field.key);
				item.*field.into = -1;     // settled below, when every field is in: a default, or another field's value
				continue;
			}

			item.*field.into = value;
		}

		// the values that were out of their range: their default, or the field they follow (an edge's other end is its first; the height up to is the place's own)
		for (Field const &field : kFields)
		{
			if (field.kind != kind)
			{
				continue;
			}

			int const value = field.at + 4 > bytes ? field.least - 1 : NumberAt(body, field.at);

			if (value < field.least || value > field.most)
			{
				item.*field.into = field.sameAs ? item.*field.sameAs : field.byDefault;
			}
		}

		if (kind != kDoor && item.starts == kBySwitch)
		{
			std::string why;

			if (NameAt(kind) + kNameBytes > bytes || !NameRead(body, NameAt(kind), &item.byName, &why))
			{
				// a switch that cannot be told is never guessed: it starts with the level, and the log says so
				item.starts = kAtStart;
				item.byName.clear();
				Inner::Bad(&reading, "by");
			}
		}

		if (kind == kDoor)
		{
			std::string why;

			if (NameAt(kind) + kNameBytes > bytes)
			{
				reading.why = "the door's name is cut off by its end";
				return reading;
			}

			if (!NameRead(body, NameAt(kind), &item.doorName, &why))
			{
				reading.why = std::string("the door's name is no name: ") + why;
				return reading;
			}
		}

		reading.item = item;
		reading.read = true;
		return reading;
	}

	// WRITING an item: its bytes (BytesOf its kind) into body, which has room for kBreachBytes. A number out of its range is written as its default (the other field it follows for an edge's
	// other end and the height up to), as the reader would take it; the answer is how many were. 0 bytes written, and the answer -1, for an item with no kind or a place or rate out of its range
	inline int Write(const Item &item, unsigned char *body, int *bytesWritten)
	{
		int held = 0;
		int const kind = item.kind;

		*bytesWritten = 0;

		if (kind < kBreach || kind > kDoor)
		{
			return -1;
		}

		memset(body, 0, (size_t)kBreachBytes);
		PutNumber(body, 0, kLayout);
		PutNumber(body, 4, kind);

		for (Field const &field : kFields)
		{
			if (field.kind != kind)
			{
				continue;
			}

			int value = item.*field.into;

			if (value < field.least || value > field.most)
			{
				if (field.needed)
				{
					*bytesWritten = 0;
					return -1;
				}

				value = field.sameAs ? item.*field.sameAs : field.byDefault;
				held++;
			}

			PutNumber(body, field.at, value);
		}

		std::string const &name = kind == kDoor ? item.doorName : item.byName;

		if ((kind == kDoor || item.starts == kBySwitch) && !name.empty() && name.size() < (size_t)kNameBytes)
		{
			memcpy(body + NameAt(kind), name.data(), name.size());
		}

		*bytesWritten = BytesOf(kind);
		return held;
	}
}

#endif
