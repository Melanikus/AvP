// weather_settings_test.cpp: THE LEVEL'S WEATHER RECORD (avpx/game/weather-water/weather_settings.h, AVPXWTHR). Written 2026-12-24 for the AvP port.
// The record's writer and its hostile reader are the game's AND the editor's, so what they make of each byte is held here:
//   - TODAY'S RECORDS: a set of settings written to the bytes the layout says (each byte given in full below), and a set of bodies, some good and some hostile (a kind out of
//     its range, a number out of its range, one cut off by the record's end, a layout of 0, a breaking number from the future, a body too short for its version), read into what
//     they must give: whether the record is read, why not, how many choices fell back and the first one's key, and each setting. These rows were written from the reader as it was
//     before its fields became a table (kFields), and they hold it to the same answers.
//   - THE FIELD TABLE: every entry of kFields is read, written and refused by its own range, by one row that walks the table, so a field added to it is tested by being there; its
//     keys are different, its places are four bytes apart inside the body, and the words a map maker reads (words and help) are there for each.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "weather_settings.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static std::string Hex(const unsigned char *bytes, int count)
{
	std::string out;
	char two[4];

	for (int i = 0; i < count; i++)
	{
		snprintf(two, sizeof(two), "%02x", bytes[i]);
		out += two;
	}

	return out;
}

// what the writer makes of settings: its bytes in hex and how many it held to a default
static std::string Written(WeatherSettings::Settings const &settings)
{
	unsigned char body[WeatherSettings::kBodyBytes];
	int layout = 0;
	int const held = WeatherSettings::Write(settings, body, &layout);

	return Hex(body, WeatherSettings::BodyBytesOf(layout)) + " held " + std::to_string(held);
}

// what the reader makes of a body: read or not, why, how many fell back and the first one's key, and each setting
static std::string ReadOf(const unsigned char *body, int bytes)
{
	WeatherSettings::Settings settings;
	WeatherSettings::Reading const reading = WeatherSettings::Read(body, bytes, &settings);

	return std::string(reading.read ? "read" : "left out") + " [" + reading.why + "] fell " + std::to_string(reading.fellBack) + " first [" + reading.firstBad + "] kind " + std::to_string(settings.kind)
		+ " buildUp " + std::to_string(settings.buildUp) + " density " + std::to_string(settings.density) + " crystals " + std::to_string(settings.crystalShare);
}

// a body of the layout `version` says (the default size is that layout's), every field of layout 2 at its default unless a row changes it
static std::vector<unsigned char> Body(int version, int kind, int buildUp, int density, int crystals, int bytes = -1)
{
	std::vector<unsigned char> body(WeatherSettings::kBodyBytes, 0);

	for (WeatherSettings::Field const &field : WeatherSettings::kFields)
	{
		if (field.sinceLayout > 1)
		{
			WeatherSettings::PutNumber(body.data(), field.at, field.byDefault);
		}
	}

	bytes = bytes < 0 ? WeatherSettings::BodyBytesOf(version & 0xFFFF) : bytes;
	WeatherSettings::PutNumber(body.data(), 0, version);
	WeatherSettings::PutNumber(body.data(), 4, kind);
	WeatherSettings::PutNumber(body.data(), 8, buildUp);
	WeatherSettings::PutNumber(body.data(), 12, density);
	WeatherSettings::PutNumber(body.data(), 16, crystals);
	body.resize((size_t)bytes);
	return body;
}

static void Same(std::string const &got, char const *wanted, std::string const &what)
{
	Check(got == wanted, what + (got == wanted ? "" : ": got [" + got + "], wanted [" + wanted + "]"));
}

int main()
{
	printf("today's records: what the writer makes of settings\n");
	{
		struct WriteCase { char const *name; int kind, buildUp, density, crystals; char const *wanted; };
		static WriteCase const cases[] =
		{
			{ "no weather, all as the reader defaults them", 0, 1, 0, 30, "010000000000000001000000000000001e00000000000000 held 0" },
			{ "rain, x500, 150 drops, 30 percent", 1, 500, 150, 30, "0100000001000000f4010000960000001e00000000000000 held 0" },
			{ "snow, the most of everything", 2, 3600, 1000, 100, "0100000002000000100e0000e80300006400000000000000 held 0" },
			{ "snow, the least of everything", 2, 1, 0, 0, "010000000200000001000000000000000000000000000000 held 0" },
			{ "every choice out of its range (kind 5, build-up 0, density 2000, crystals -1)", 5, 0, 2000, -1, "010000000000000001000000000000001e00000000000000 held 4" },
			{ "kind below none, build-up past 3600, density -1, crystals 101", -1, 3601, -1, 101, "010000000000000001000000000000001e00000000000000 held 4" },
			{ "build-up 3600 and density 1000 exactly (the ends are in)", 1, 3600, 1000, 100, "0100000001000000100e0000e80300006400000000000000 held 0" },
			{ "build-up 3601 (one past the end)", 1, 3601, 1, 1, "010000000100000001000000010000000100000000000000 held 1" },
		};

		// the oldest layout that holds the settings: layout 2's fields at their defaults are a layout 1 record, any other value makes it layout 2
		struct WriteLayoutCase { char const *name; int WeatherSettings::Settings::*field; int value; int layout; };
		static WriteLayoutCase const layoutCases[] =
		{
			{ "no change: layout 1", nullptr, 0, 1 },
			{ "floods", &WeatherSettings::Settings::floods, 1, 2 },
			{ "hides floor 90", &WeatherSettings::Settings::hidesFloor, 90, 2 },
			{ "mirror 0", &WeatherSettings::Settings::mirror, 0, 2 },
			{ "floor shake 0", &WeatherSettings::Settings::floorShake, 0, 2 },
			{ "wave 3000", &WeatherSettings::Settings::waveMm, 3000, 2 },
			{ "edge line", &WeatherSettings::Settings::edgeLine, 1, 2 },
			{ "underwater look off", &WeatherSettings::Settings::underwaterLook, 0, 2 },
			{ "height fog", &WeatherSettings::Settings::heightFog, 1, 2 },
			{ "snow edge balls off", &WeatherSettings::Settings::snowEdgeBalls, 0, 2 },
			{ "a layout 2 value out of its range is held to its default, so it stays layout 1 (floods 7)", &WeatherSettings::Settings::floods, 7, 1 },
		};

		for (WriteLayoutCase const &c : layoutCases)
		{
			WeatherSettings::Settings s;
			unsigned char body[WeatherSettings::kBodyBytes];
			int layout = 0;

			if (c.field)
			{
				s.*c.field = c.value;
			}

			WeatherSettings::Write(s, body, &layout);
			Check(layout == c.layout && WeatherSettings::LayoutFor(s) == c.layout && (WeatherSettings::NumberAt(body, 0) & 0xFFFF) == c.layout, std::string("the oldest layout that holds it: ") + c.name + " is layout " + std::to_string(c.layout));
		}

		// a layout 2 record in full, written byte for byte (rain, x500, 150 drops, 30 percent; floods, hides 20, mirror 50, shake 250, wave 100, line on, underwater look off, fog on)
		{
			WeatherSettings::Settings s;

			s.kind = 1;
			s.buildUp = 500;
			s.density = 150;
			s.floods = 1;
			s.hidesFloor = 20;
			s.mirror = 50;
			s.floorShake = 250;
			s.waveMm = 100;
			s.edgeLine = 1;
			s.underwaterLook = 0;
			s.heightFog = 1;
			Same(Written(s), "0200000001000000f4010000960000001e00000000000000010000001400000032000000fa0000006400000001000000000000000100000001000000 held 0", "written: a layout 2 record, every byte");

			unsigned char body[WeatherSettings::kBodyBytes];

			WeatherSettings::Write(s, body);
			WeatherSettings::Settings back;
			WeatherSettings::Reading const reading = WeatherSettings::Read(body, WeatherSettings::kBodyBytes, &back);

			Check(reading.read && reading.fellBack == 0 && back.floods == 1 && back.hidesFloor == 20 && back.mirror == 50 && back.floorShake == 250 && back.waveMm == 100 && back.edgeLine == 1
				&& back.underwaterLook == 0 && back.heightFog == 1 && back.snowEdgeBalls == 1 && back.kind == 1 && back.buildUp == 500, "that layout 2 record reads back as it was written");
		}

		for (WriteCase const &c : cases)
		{
			WeatherSettings::Settings s;

			s.kind = c.kind;
			s.buildUp = c.buildUp;
			s.density = c.density;
			s.crystalShare = c.crystals;
			Same(Written(s), c.wanted, std::string("written: ") + c.name);
		}
	}

	printf("today's records: what the reader makes of bodies, good and hostile\n");
	{
		struct ReadCase { char const *name; std::vector<unsigned char> body; int bytes; char const *wanted; };
		int const v1 = 1;
		std::vector<ReadCase> cases;

		cases.push_back({ "a good record: rain x500, 150, 30 percent", Body(v1, 1, 500, 150, 30), 24, "read [] fell 0 first [] kind 1 buildUp 500 density 150 crystals 30" });
		cases.push_back({ "the ends: snow, 3600, 1000, 100", Body(v1, 2, 3600, 1000, 100), 24, "read [] fell 0 first [] kind 2 buildUp 3600 density 1000 crystals 100" });
		cases.push_back({ "no weather", Body(v1, 0, 1, 0, 30), 24, "read [] fell 0 first [] kind 0 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "kind 3: the record is left out", Body(v1, 3, 500, 150, 30), 24, "left out [its kind is not none, rain or snow] fell 0 first [] kind 0 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "kind -1: the record is left out", Body(v1, -1, 500, 150, 30), 24, "left out [its kind is not none, rain or snow] fell 0 first [] kind 0 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "build-up 0 takes its default and is counted", Body(v1, 1, 0, 150, 30), 24, "read [] fell 1 first [buildUp] kind 1 buildUp 1 density 150 crystals 30" });
		cases.push_back({ "build-up 3601 takes its default", Body(v1, 1, 3601, 150, 30), 24, "read [] fell 1 first [buildUp] kind 1 buildUp 1 density 150 crystals 30" });
		cases.push_back({ "density 1001 takes its default", Body(v1, 1, 500, 1001, 30), 24, "read [] fell 1 first [density] kind 1 buildUp 500 density 0 crystals 30" });
		cases.push_back({ "density -5 takes its default", Body(v1, 1, 500, -5, 30), 24, "read [] fell 1 first [density] kind 1 buildUp 500 density 0 crystals 30" });
		cases.push_back({ "crystals 101 takes its default", Body(v1, 2, 500, 150, 101), 24, "read [] fell 1 first [crystalShare] kind 2 buildUp 500 density 150 crystals 30" });
		cases.push_back({ "crystals -1 takes its default", Body(v1, 2, 500, 150, -1), 24, "read [] fell 1 first [crystalShare] kind 2 buildUp 500 density 150 crystals 30" });
		cases.push_back({ "every number past its range but the kind: three fall back, the first is buildUp", Body(v1, 2, 0, 1001, 101), 24, "read [] fell 3 first [buildUp] kind 2 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "cut off after the version: every field falls back, the first is kind", Body(v1, 2, 500, 150, 60), 4, "read [] fell 4 first [kind] kind 0 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "cut off after the kind", Body(v1, 2, 500, 150, 60), 8, "read [] fell 3 first [buildUp] kind 2 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "cut off in the middle of the build-up", Body(v1, 2, 500, 150, 60), 11, "read [] fell 3 first [buildUp] kind 2 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "cut off after the density", Body(v1, 2, 500, 150, 60), 16, "read [] fell 1 first [crystalShare] kind 2 buildUp 500 density 150 crystals 30" });
		cases.push_back({ "cut off in the middle of the crystal share", Body(v1, 2, 500, 150, 60), 19, "read [] fell 1 first [crystalShare] kind 2 buildUp 500 density 150 crystals 30" });
		cases.push_back({ "cut off at the end of the crystal share", Body(v1, 2, 500, 150, 60), 20, "read [] fell 0 first [] kind 2 buildUp 500 density 150 crystals 60" });
		cases.push_back({ "layout 0: left out", Body(0, 2, 500, 150, 60), 24, "left out [its layout is 0] fell 0 first [] kind 0 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "a breaking number of 1: left out", Body(v1 | (1 << 16), 2, 500, 150, 60), 24, "left out [its breaking number is newer than this game knows] fell 0 first [] kind 0 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "a layout 2 record cut off at layout 1's size: layout 2's nine fields take their default and are counted, the first is floods", Body(2, 2, 500, 150, 60), 24, "read [] fell 9 first [floods] kind 2 buildUp 500 density 150 crystals 60" });
		cases.push_back({ "a layout 1 record that is 60 bytes long (what follows its four fields is no fault: the nine newer fields take their default, uncounted)", Body(v1, 2, 500, 150, 60, 60), 60, "read [] fell 0 first [] kind 2 buildUp 500 density 150 crystals 60" });
		cases.push_back({ "a layout 1 record: the newer fields are the game's own look, uncounted", Body(v1, 1, 500, 150, 30), 24, "read [] fell 0 first [] kind 1 buildUp 500 density 150 crystals 30" });
		cases.push_back({ "a layout 3 record (64 bytes): read as far as this game knows", Body(3, 1, 500, 150, 30, 64), 64, "read [] fell 0 first [] kind 1 buildUp 500 density 150 crystals 30" });
		cases.push_back({ "a body of 3 bytes: too short for its version", Body(v1, 2, 500, 150, 60), 3, "left out [it is too short to hold its version] fell 0 first [] kind 0 buildUp 1 density 0 crystals 30" });
		cases.push_back({ "no bytes", Body(v1, 2, 500, 150, 60), 0, "left out [it is too short to hold its version] fell 0 first [] kind 0 buildUp 1 density 0 crystals 30" });

		for (ReadCase const &c : cases)
		{
			Same(ReadOf(c.body.data(), c.bytes), c.wanted, std::string("read: ") + c.name);
		}

		// layout 2's nine fields, as read (the first column of each row is the field's own number in the body, 0 = the record's default)
		struct Read2Case { char const *name; int version; int bytes; int at; int value; char const *wanted; };
		static Read2Case const rows2[] =
		{
			{ "layout 2, every field at its default", 2, 60, 0, 0, "fell 0 first [] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "floods yes", 2, 60, 24, 1, "fell 0 first [] floods 1 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "floods 2 is out of its range: its default, counted", 2, 60, 24, 2, "fell 1 first [floods] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "floods -1 is out of its range: its default, counted", 2, 60, 24, -1, "fell 1 first [floods] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "hides floor 0 is below its range", 2, 60, 28, 0, "fell 1 first [hidesFloor] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "hides floor 90 is the most", 2, 60, 28, 90, "fell 0 first [] floods 0 hides 90 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "hides floor 91 is past it", 2, 60, 28, 91, "fell 1 first [hidesFloor] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "mirror 0 is the least", 2, 60, 32, 0, "fell 0 first [] floods 0 hides 5 mirror 0 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "mirror 101 is past it", 2, 60, 32, 101, "fell 1 first [mirror] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "floor shake 500 is the most", 2, 60, 36, 500, "fell 0 first [] floods 0 hides 5 mirror 100 shake 500 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "floor shake 501 is past it", 2, 60, 36, 501, "fell 1 first [floorShake] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "wave 3000 is the most", 2, 60, 40, 3000, "fell 0 first [] floods 0 hides 5 mirror 100 shake 100 wave 3000 line 0 under 1 fog 0 balls 1" },
			{ "wave 3001 is past it", 2, 60, 40, 3001, "fell 1 first [waveMm] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "edge line shown", 2, 60, 44, 1, "fell 0 first [] floods 0 hides 5 mirror 100 shake 100 wave 40 line 1 under 1 fog 0 balls 1" },
			{ "the look under the water off", 2, 60, 48, 0, "fell 0 first [] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 0 fog 0 balls 1" },
			{ "height fog on", 2, 60, 52, 1, "fell 0 first [] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 1 balls 1" },
			{ "snow edge balls off", 2, 60, 56, 0, "fell 0 first [] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 0" },
			{ "snow edge balls 2 is out of its range", 2, 60, 56, 2, "fell 1 first [snowEdgeBalls] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "cut off before the height fog (52 bytes): the fog and the balls take their default, counted, the first is heightFog", 2, 52, 0, 0, "fell 2 first [heightFog] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "cut off in the middle of the snow edge balls (59 bytes)", 2, 59, 0, 0, "fell 1 first [snowEdgeBalls] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "cut off at the end of the floods (28 bytes): the eight after it take their default, counted", 2, 28, 0, 0, "fell 8 first [hidesFloor] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
			{ "a layout 3 record: layout 2's numbers read from their places", 3, 64, 52, 1, "fell 0 first [] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 1 balls 1" },
			{ "a layout 1 record with a number where layout 2's fog would be: not read", 1, 60, 52, 1, "fell 0 first [] floods 0 hides 5 mirror 100 shake 100 wave 40 line 0 under 1 fog 0 balls 1" },
		};

		for (Read2Case const &r : rows2)
		{
			std::vector<unsigned char> raw = Body(r.version, 1, 500, 150, 30, 64);

			if (r.at > 0)
			{
				WeatherSettings::PutNumber(raw.data(), r.at, r.value);
			}

			WeatherSettings::Settings s;
			WeatherSettings::Reading const reading = WeatherSettings::Read(raw.data(), r.bytes, &s);
			std::string const got = "fell " + std::to_string(reading.fellBack) + " first [" + reading.firstBad + "] floods " + std::to_string(s.floods) + " hides " + std::to_string(s.hidesFloor) + " mirror "
				+ std::to_string(s.mirror) + " shake " + std::to_string(s.floorShake) + " wave " + std::to_string(s.waveMm) + " line " + std::to_string(s.edgeLine) + " under " + std::to_string(s.underwaterLook)
				+ " fog " + std::to_string(s.heightFog) + " balls " + std::to_string(s.snowEdgeBalls);

			Same(reading.read ? got : std::string("left out"), r.wanted, std::string("read, layout 2's fields: ") + r.name);
		}

		Same(ReadOf(nullptr, 24), "left out [it is too short to hold its version] fell 0 first [] kind 0 buildUp 1 density 0 crystals 30", "read: no body at all");
	}

	printf("the field table: one row walks it\n");
	{
		int const n = WeatherSettings::kFieldCount;
		std::vector<std::string> keys;
		bool shape = n >= 13, places = true, words = true, ranges = true, choicesRight = true, helpSaysRange = true;

		for (int k = 0; k < n; k++)
		{
			WeatherSettings::Field const &f = WeatherSettings::kFields[k];

			shape = shape && f.key && f.key[0] && f.into && f.sinceLayout >= 1 && f.forKinds >= 1 && f.forKinds <= WeatherSettings::kForBoth;
			places = places && f.at >= 4 && f.at + 4 <= WeatherSettings::kBodyBytes && f.at % 4 == 0 && f.at + 4 <= WeatherSettings::BodyBytesOf(f.sinceLayout) && f.sinceLayout <= WeatherSettings::kLayout
				&& (f.sinceLayout == 1 ? f.at < WeatherSettings::kBodyBytesLayout1 : f.at >= WeatherSettings::kBodyBytesLayout1);
			words = words && f.words && f.words[0] && f.help && f.help[0];
			ranges = ranges && f.least <= f.byDefault && f.byDefault <= f.most && f.least <= f.most;

			for (int j = 0; j < k; j++)
			{
				places = places && WeatherSettings::kFields[j].at != f.at;
				shape = shape && std::string(WeatherSettings::kFields[j].key) != f.key;
			}

			if (f.choices)
			{
				int count = 1;

				for (char const *c = f.choices; *c; c++)
				{
					count += *c == '|' ? 1 : 0;
				}

				choicesRight = choicesRight && count == f.most - f.least + 1;
			}
			else
			{
				// a number's help says its range in numbers (the table's words are written by hand, so this is what keeps them with the numbers)
				helpSaysRange = helpSaysRange && std::string(f.help).find(std::to_string(f.least)) != std::string::npos && std::string(f.help).find(std::to_string(f.most)) != std::string::npos;
			}
		}

		Check(shape, "every field has a key (all different), a place to read into, a layout it came with and the kinds it is for");
		Check(places, "every field's four bytes lie inside the body after the heading, at a multiple of four, and no two fields share one");
		Check(words, "every field has the words a map maker reads, its name and its range in words");
		Check(ranges, "every field's default is inside its range, and its range is least to most");
		Check(choicesRight, "a choice's words are as many as its values (none, rain, snow)");
		Check(helpSaysRange, "a number's range in words says its least and its most");

		int readOk = 0, wroteOk = 0, refusedOk = 0, cutOk = 0, first = 0;

		for (int k = 0; k < n; k++)
		{
			WeatherSettings::Field const &f = WeatherSettings::kFields[k];

			// each value inside the range is written to its place and read back from it: the least, the most and the default
			for (int value : { f.least, f.most, f.byDefault })
			{
				WeatherSettings::Settings s;
				unsigned char body[WeatherSettings::kBodyBytes];

				s.*f.into = value;
				int layout = 0;
				int const held = WeatherSettings::Write(s, body, &layout);
				WeatherSettings::Settings back;
				WeatherSettings::Reading const reading = WeatherSettings::Read(body, WeatherSettings::BodyBytesOf(layout), &back);

				// a field of a newer layout than the one written (its default, in a layout 1 record) is not in the bytes, and reads back as its default
				bool const there = f.sinceLayout <= layout;

				wroteOk += (held == 0 && (!there || WeatherSettings::NumberAt(body, f.at) == value)) ? 1 : 0;
				readOk += (reading.read && reading.fellBack == 0 && back.*f.into == value) ? 1 : 0;
				first++;
			}

			// a value one outside either end: the writer writes the default and counts it; the reader takes the default and counts it, or leaves the record out for the kind
			for (int value : { f.least - 1, f.most + 1 })
			{
				WeatherSettings::Settings s;
				unsigned char body[WeatherSettings::kBodyBytes];

				s.*f.into = value;
				int layout = 0;
				bool const held = WeatherSettings::Write(s, body, &layout) == 1 && (f.sinceLayout > layout || WeatherSettings::NumberAt(body, f.at) == f.byDefault);

				std::vector<unsigned char> raw = Body(WeatherSettings::kLayout, 0, 1, 0, 30);

				WeatherSettings::PutNumber(raw.data(), f.at, value);

				WeatherSettings::Settings back;
				WeatherSettings::Reading const reading = WeatherSettings::Read(raw.data(), WeatherSettings::kBodyBytes, &back);
				bool const refused = f.leavesRecordOut ? (!reading.read && back.*f.into == f.byDefault)
					: (reading.read && reading.fellBack == 1 && std::string(reading.firstBad) == f.key && back.*f.into == f.byDefault);

				refusedOk += (held && refused) ? 1 : 0;
			}

			// a record cut off just before this field: it and every field after it take their default and are counted, the first named
			{
				std::vector<unsigned char> raw = Body(WeatherSettings::kLayout, 2, 500, 150, 60);
				WeatherSettings::Settings back;
				WeatherSettings::Reading const reading = WeatherSettings::Read(raw.data(), f.at, &back);
				int after = 0;

				for (int j = 0; j < n; j++)
				{
					after += WeatherSettings::kFields[j].at + 4 > f.at ? 1 : 0;
				}

				cutOk += (reading.read && reading.fellBack == after && back.*f.into == f.byDefault) ? 1 : 0;
			}
		}

		Check(wroteOk == first && readOk == first, "each field's least, most and default is written to its place and read back from it: " + std::to_string(wroteOk) + " written and " + std::to_string(readOk) + " read of " + std::to_string(first));
		Check(refusedOk == 2 * n, "a value one outside either end is written as the field's default and counted, and read as its default and counted, or the whole record left out for the kind: " + std::to_string(refusedOk) + " of " + std::to_string(2 * n));
		Check(cutOk == n, "a record cut off just before each field gives that field and the ones after it their default, counted: " + std::to_string(cutOk) + " of " + std::to_string(n));
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
