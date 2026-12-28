// The test for avpx/game/weather-water/flood_settings.h: THE LEVEL'S FLOOD AND SNOW, one AVPXFLOD record. What must hold: the table (kFields, here Fields()) is one list that the writer and
// the reader both walk, each range being the game's own constant its launch word reads (a SOURCE row reads the header for each name); a record of layout 1 is read field by field and
// written back byte for byte; -1 is the game's own in every field and the material is 0 or 1 only; hostile bytes (too short, layout 0, a breaking number of 1, a material that is not
// 0 or 1) leave the whole record out, and a field outside its values (one past each end, a none's bits) is the game's own, counted, with the key of the first; a layout 2 record is read for
// the fields layout 1 knows, a record cut off is read as far as it goes, and a field newer than the record's layout is the game's own whatever bytes sit there (a layout-1 record's reserved
// numbers are never read as a field). Written 2026-12-27 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "flood_settings.h"

using namespace FloodSettings;

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static std::string ReadSource(char const *path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();
	return all.str();
}

static bool Has(std::string const &text, std::string const &part)
{
	return text.find(part) != std::string::npos;
}

// the record's body for these settings, as the writer makes it
static std::vector<unsigned char> Written(Settings const &settings, int *held = nullptr)
{
	std::vector<unsigned char> body(kBodyBytes, 0xAA);
	int const answer = Write(settings, body.data());

	if (held)
	{
		*held = answer;
	}

	return body;
}

static Reading ReadOf(std::vector<unsigned char> const &body, Settings *settings, int bytes = -1)
{
	return Read(body.data(), bytes < 0 ? (int)body.size() : bytes, settings);
}

int main()
{
	Field const (&fields)[kFieldCount] = Fields();

	printf("the table, one list\n");
	{
		bool ordered = true, layouts = true, ranges = true, words = true, keys = true;

		for (int i = 0; i < kFieldCount; i++)
		{
			ordered = ordered && fields[i].at == kHeadBytes + 4 * i;
			layouts = layouts && fields[i].layout >= 1 && fields[i].layout <= kLayout;
			ranges = ranges && fields[i].least <= fields[i].most;
			words = words && fields[i].word && strncmp(fields[i].word, "-render", 7) == 0 && fields[i].sets && fields[i].sets[0];
			keys = keys && fields[i].key && fields[i].key[0];

			for (int j = 0; j < i; j++)
			{
				keys = keys && strcmp(fields[i].key, fields[j].key) != 0;
			}
		}

		Check(kFieldCount == 11 && kBodyBytes == kHeadBytes + 4 * kFieldCount + 4 * kReservedNumbers && kBodyBytes % 4 == 0 && kBodyBytes + 12 == 80, "eleven fields, then four reserved numbers: 68 bytes, 80 with the heading, a multiple of 4");
		Check(ordered, "each field sits where the table says, one number each from byte 8, in the table's order");
		Check(layouts && ranges && words && keys, "each field names a layout of 1, least at most, its launch word, its words and its own key");
		Check(fields[kRoughness].least == 10 && fields[kRoughness].most == 100 && fields[kRainLook].least == 50 && fields[kRainLook].most == 180000 && fields[kBalls].alsoZero && fields[kBalls].least == 2 && fields[kBalls].most == 16
			&& fields[kWave].most == 3000 && fields[kClear].least == 1 && fields[kClear].most == 90 && fields[kShake].most == 200 && fields[kMirror].most == 100,
			"the ranges are the game's: roughness 10 to 100 thousandths, the rain look 50 to 180000, the balls 0 or 2 to 16, the wave 0 to 3000, the clear 1 to 90, the shake 0 to 200, the mirror 0 to 100");
		Check(WholeAtOrAbove(50.0) == 50 && WholeAtOrAbove(50.5) == 51 && WholeAtOrAbove(49.2) == 50 && WholeAtOrAbove(-0.5) == 0 && Thousandths(0.010) == 10 && Thousandths(0.025) == 25 && Thousandths(0.1005) == 101,
			"the rain look's least is the whole number at or above 50.0 (a double compared like with like) and the roughness in thousandths rounds");
	}

	printf("SOURCE: each range is the game's constant, and the roughness word reads the same two\n");
	{
		std::string const header = ReadSource("avpx/game/weather-water/flood_settings.h");
		std::string const material = ReadSource("avpx/game/weather-water/card_material.h");

		Check(!header.empty() && !material.empty(), "the two headers are read from the top of the repository");
		Check(Has(header, "kAvPxCardMostWaveMm,") && Has(header, "kAvPxCardLeastClear, kAvPxCardMostClear") && Has(header, "kAvPxCardMostShake,") && Has(header, "kAvPxCardMostMirror,")
			&& Has(header, "Thousandths(kAvPxCardLeastRoughness), Thousandths(kAvPxCardMostRoughness)") && Has(header, "WholeAtOrAbove(kAvPxRainLookFrom), kAvPxRainLookMost")
			&& Has(header, "kAvPxSnowBallsLeastPerMetre, kAvPxSnowBallsMostPerMetre"), "each field's range in the table is the constant that names it: no number is typed there");
		Check(Has(material, "double const kAvPxCardLeastRoughness = 0.010;") && Has(material, "double const kAvPxCardMostRoughness = 0.100;"), "card_material.h names the roughness' two ends");
		Check(Has(material, "number < kAvPxCardLeastRoughness - 0.0005 || number > kAvPxCardMostRoughness + 0.0005") && !Has(material, "0.0095") && !Has(material, "0.1005"),
			"and its word reads those two names, with its half-thousandth to spare, no longer typed numbers");
		Check(Has(material, "int const kAvPxCardMostWaveMm = 3000;") && Has(material, "int const kAvPxCardMostShake = 200;") && Has(material, "int const kAvPxCardMostMirror = 100;") && Has(material, "int const kAvPxCardLeastClear = 1;"),
			"the other constants stay the game's own (the words read them too)");
	}

	printf("writing and reading, field by field\n");
	{
		Settings none;
		Settings back;
		int held = -1;
		std::vector<unsigned char> const body = Written(none, &held);
		Reading const reading = ReadOf(body, &back);

		Check(held == 0 && reading.read && reading.fellBack == 0 && back.material == kAvPxCardMaterialSnow, "the default settings are written whole (nothing held back) and read back");

		bool every = true, bytes = true;

		for (int i = 0; i < kFieldCount; i++)
		{
			every = every && back.field[i] == kGameOwn;
		}

		Check(every, "every field at -1 reads the game's own");
		Check(NumberAt(body.data(), 0) == kVersion && NumberAt(body.data(), 4) == 0 && NumberAt(body.data(), 8) == -1 && NumberAt(body.data(), 48) == -1, "the version leads, then the material, then each field's -1");

		for (int i = 0; i < kFieldCount; i++)
		{
			for (int pick = 0; pick < 3; pick++)
			{
				int const value = pick == 0 ? fields[i].least : (pick == 1 ? fields[i].most : (fields[i].alsoZero ? 0 : (fields[i].least + fields[i].most) / 2));
				Settings one;
				Settings read;

				one.material = kAvPxCardMaterialWater;
				one.field[i] = value;

				std::vector<unsigned char> const written = Written(one);
				Reading const answer = ReadOf(written, &read);
				std::vector<unsigned char> const again = Written(read);

				bytes = bytes && answer.read && answer.fellBack == 0 && read.material == kAvPxCardMaterialWater && read.field[i] == value && again == written;

				for (int j = 0; j < kFieldCount; j++)
				{
					bytes = bytes && (j == i || read.field[j] == kGameOwn);
				}

				if (!bytes)
				{
					printf("    field %s value %d failed\n", fields[i].key, value);
					break;
				}
			}
		}

		Check(bytes, "each field at its least, its most and a middle value (and 0 for the balls): written, read back as that field alone, and written again byte for byte");

		Settings all;
		all.material = kAvPxCardMaterialWater;

		for (int i = 0; i < kFieldCount; i++)
		{
			all.field[i] = fields[i].most;
		}

		Settings allBack;
		std::vector<unsigned char> const allBody = Written(all);

		Check(ReadOf(allBody, &allBack).read && Written(allBack) == allBody && NumberAt(allBody.data(), 52) == 0 && NumberAt(allBody.data(), 64) == 0, "all eleven at their most: read back whole and written again the same, the four reserved numbers 0");
	}

	printf("the writer holds a bad choice back\n");
	{
		Settings bad;
		int held = 0;

		bad.material = 2;
		bad.field[kWave] = fields[kWave].most + 1;
		bad.field[kBalls] = 1;
		bad.field[kFog] = -2;
		std::vector<unsigned char> const body = Written(bad, &held);

		Check(held == 4 && NumberAt(body.data(), 4) == 0 && NumberAt(body.data(), fields[kWave].at) == -1 && NumberAt(body.data(), fields[kBalls].at) == -1 && NumberAt(body.data(), fields[kFog].at) == -1,
			"a material that is not 0 or 1 is written as snow, a field outside its values as -1, each counted: four held back");
	}

	printf("hostile bytes: left out whole\n");
	{
		Settings out;
		std::vector<unsigned char> good = Written(Settings());

		for (int bytes : { 0, 4, 7 })
		{
			Reading const reading = Read(good.data(), bytes, &out);

			Check(!reading.read && reading.why[0] && out.material == kAvPxCardMaterialSnow, "a record of " + std::to_string(bytes) + " bytes is too short to hold its version and its material: left out, with the words");
		}

		Check(!Read(nullptr, 68, &out).read && !Read(good.data(), -4, &out).read, "no bytes, or a size under 0: left out");

		std::vector<unsigned char> layout0 = good;
		PutNumber(layout0.data(), 0, 0);
		Check(!ReadOf(layout0, &out).read && strstr(ReadOf(layout0, &out).why, "layout is 0"), "a layout of 0: left out, saying so");

		std::vector<unsigned char> breaking = good;
		PutNumber(breaking.data(), 0, (1 << 16) | 1);
		Check(!ReadOf(breaking, &out).read && strstr(ReadOf(breaking, &out).why, "breaking number is newer"), "a breaking number of 1: left out, saying so");

		bool materials = true;

		for (int material : { 2, -1, 3, 1000000, std::numeric_limits<int>::min(), 0x7FC00000 })
		{
			std::vector<unsigned char> body = good;

			PutNumber(body.data(), 4, material);
			Settings some;
			some.field[kWave] = 77;
			Reading const reading = ReadOf(body, &some);
			materials = materials && !reading.read && strstr(reading.why, "material") && some.material == kAvPxCardMaterialSnow && some.field[kWave] == kGameOwn;
		}

		Check(materials, "a material that is not 0 or 1 (2, -1, a none's bits, ...): left out whole, nothing kept: a build-up nobody asked for is never guessed");
	}

	printf("a field outside its values is the game's own, counted\n");
	{
		bool pastEnds = true, noneBits = true, kept = true;

		for (int i = 0; i < kFieldCount; i++)
		{
			for (int side = 0; side < 2; side++)
			{
				std::vector<unsigned char> body = Written(Settings());
				int const value = side == 0 ? (fields[i].alsoZero ? fields[i].least - 1 : fields[i].least - 1) : fields[i].most + 1;
				Settings read;

				if (value == -1)
				{
					continue;   // (the game's own: not a bad number)
				}

				PutNumber(body.data(), fields[i].at, value);
				Reading const reading = ReadOf(body, &read);
				pastEnds = pastEnds && reading.read && reading.fellBack == 1 && strcmp(reading.firstBad, fields[i].key) == 0 && read.field[i] == kGameOwn;
			}

			std::vector<unsigned char> body = Written(Settings());
			Settings read;

			PutNumber(body.data(), fields[i].at, 0x7FC00000);
			Reading const reading = ReadOf(body, &read);
			noneBits = noneBits && reading.read && reading.fellBack == 1 && strcmp(reading.firstBad, fields[i].key) == 0 && read.field[i] == kGameOwn;

			// the others are kept while one is bad
			Settings mixed;
			mixed.field[(i + 1) % kFieldCount] = fields[(i + 1) % kFieldCount].least;
			std::vector<unsigned char> mix = Written(mixed);
			PutNumber(mix.data(), fields[i].at, fields[i].most + 1);
			Settings readMixed;
			Reading const m = ReadOf(mix, &readMixed);
			kept = kept && m.read && readMixed.field[i] == kGameOwn && readMixed.field[(i + 1) % kFieldCount] == fields[(i + 1) % kFieldCount].least;
		}

		Check(pastEnds, "each field one past each end of its values (not -1): the game's own, one counted, with its key");
		Check(noneBits, "a none's bits in each field: the game's own, one counted, with its key");
		Check(kept, "the other fields are read as they are while one is bad");

		std::vector<unsigned char> two = Written(Settings());
		Settings read;

		PutNumber(two.data(), fields[kClear].at, 0);   // clear's least is 1: 0 is one under it
		PutNumber(two.data(), fields[kShake].at, 201);
		Reading const reading = ReadOf(two, &read);

		Check(reading.read && reading.fellBack == 2 && strcmp(reading.firstBad, "clear") == 0, "two bad fields are two counted, the first one's key said");

		std::vector<unsigned char> balls = Written(Settings());
		Settings readBalls;

		PutNumber(balls.data(), fields[kBalls].at, 1);
		Check(ReadOf(balls, &readBalls).fellBack == 1 && readBalls.field[kBalls] == kGameOwn, "one ball a metre is neither none (0) nor the range (2 to 16): counted");
		PutNumber(balls.data(), fields[kBalls].at, 0);
		Check(ReadOf(balls, &readBalls).fellBack == 0 && readBalls.field[kBalls] == 0, "and 0 is none drawn, read as it is");
	}

	printf("layouts and lengths\n");
	{
		// a layout 2 record: eight bytes more; layout 1's fields are read, the rest skipped by the size
		Settings set;
		set.material = kAvPxCardMaterialWater;
		set.field[kWave] = 123;
		set.field[kWallPattern] = 0;
		std::vector<unsigned char> longer = Written(set);

		PutNumber(longer.data(), 0, 2);
		longer.resize(kBodyBytes + 8, 0xEE);

		Settings readLong;
		Reading const readLongBack = ReadOf(longer, &readLong);

		Check(readLongBack.read && readLong.field[kWave] == 123 && readLong.field[kWallPattern] == 0 && readLong.material == kAvPxCardMaterialWater && readLongBack.fellBack == 0, "a layout 2 record, 8 bytes more: layout 1's fields are read, the rest skipped by the size");

		// a record cut off after field 24 (shake): the fields past the end are the game's own
		Settings cutSet;
		for (int i = 0; i < kFieldCount; i++) { cutSet.field[i] = fields[i].least; }
		std::vector<unsigned char> whole = Written(cutSet);
		Settings readCut;
		Reading const cutReading = Read(whole.data(), 28, &readCut);

		Check(cutReading.read && cutReading.fellBack == 0 && readCut.field[kRainFeeds] == fields[kRainFeeds].least && readCut.field[kShake] == fields[kShake].least && readCut.field[kMirror] == kGameOwn
			&& readCut.field[kWallPattern] == kGameOwn && readCut.field[kRoughness] == kGameOwn, "a record cut off after field 24: the fields up to it are read, the ones past its end the game's own");

		Settings readHead;

		Check(Read(whole.data(), 8, &readHead).read && readHead.field[kRainFeeds] == kGameOwn && readHead.material == kAvPxCardMaterialSnow, "a record of the version and the material alone: every field the game's own");

		// a layout-1 record with its reserved 0s (or anything else), read by a table with one field of layout 2 in the first reserved slot: that field is the game's own, whatever bytes sit there
		Field later[kFieldCount + 1];
		memcpy(later, fields, sizeof(fields));
		later[kFieldCount] = { "later", kHeadBytes + 4 * kFieldCount, 2, 0, 1000, false, kServesBoth, "a field of a later layout", "-renderlater=" };

		std::vector<unsigned char> reserved = Written(Settings());
		Settings readLater;

		PutNumber(reserved.data(), 52, 7);
		Reading const laterReading = ReadWith(later, kFieldCount + 1, reserved.data(), (int)reserved.size(), &readLater);

		Check(laterReading.read && laterReading.fellBack == 0 && readLater.field[kFieldCount] == kGameOwn, "a layout-1 record read with a table that has a field of layout 2 in its first reserved slot: that field is the game's own, whatever bytes sit there");

		PutNumber(reserved.data(), 0, 2);   // the same record, now of layout 2: the slot is the field's
		Settings readLater2;
		Reading const laterReading2 = ReadWith(later, kFieldCount + 1, reserved.data(), (int)reserved.size(), &readLater2);

		Check(laterReading2.read && readLater2.field[kFieldCount] == 7, "and the same bytes in a record of layout 2 are read as that field's value");

		bool neverRead = true;

		for (int slot = 0; slot < kReservedNumbers; slot++)
		{
			std::vector<unsigned char> body = Written(Settings());
			Settings read;

			PutNumber(body.data(), kHeadBytes + 4 * kFieldCount + 4 * slot, 12345);
			Reading const reading = ReadOf(body, &read);

			for (int i = 0; i < kFieldCount; i++)
			{
				neverRead = neverRead && reading.read && read.field[i] == kGameOwn && reading.fellBack == 0;
			}
		}

		Check(neverRead, "the reserved numbers of a record are never read as a field: nothing they hold changes a field or the count");

		// the table's size is held: a table longer than the settings hold is refused whole
		Settings small;
		Reading const tooMany = ReadWith(later, kMostFields + 1, whole.data(), (int)whole.size(), &small);

		Check(!tooMany.read, "a table of more fields than the settings hold is refused, left out");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
