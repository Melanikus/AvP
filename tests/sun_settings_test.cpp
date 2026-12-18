// sun_settings_test.cpp: tries avpx/game/weather-water/sun_settings.h, the list of what a level can choose about its sun, and its record AVPXSUNS read as
// hostile bytes (Tao 3). Added 2026-12-06 for the AvP port.
// Modified 2026-12-07 for the AvP port:
//   a launch word may be read in sun_launch_words.h too, where the sun's own five are read now
//
// Tried: THE TABLE (each key once and found by RowByKey; the choices' places, taken by byte, each right after the one before but for the
// one unused number, and the last ending where the spare numbers start; the rows page by page, STAR, AIR, DAY, each page's own; each
// default inside its range, a pick's words, each short enough for a name field and named once, and every launch word a choice names one
// that the game reads, in winmain.cpp or sun_launch_words.h); THE DEFAULTS against the game's own (the human sun, the black hole's numbers) and the films'; THE BYTES of a
// record of defaults, against a body written out by hand here, so a byte that moves fails this test; records written and read back
// unchanged; and the reader on HOSTILE bytes: a record too short to hold its version, of layout 0, of a breaking number this game doesn't
// know, cut short (in the spare numbers, in a number, in a name, down to its version), longer than it knows, and then for each choice
// rows of its own, each naming its reason: one under its range, one over, the least and the most numbers there are, a float's "not a
// number" bits written into it, and for a name one that doesn't end, one with bytes after its end, an empty one, one in small letters,
// one with a space after it and one from the other table. Each bad one must fall back to its default, be counted and be named, and leave
// every other choice as it was. Then the writer holding a bad choice to its default, which choices apply to which star, path and air,
// 20,000 records of random bytes, each read into values inside their ranges, and read the same whatever bytes follow its end; and THE
// PRESETS: each a whole set of choices made with nothing left out, read back unchanged through Write and Read, changing only choices
// the form shows for it, none alike, no label, its name saying its star, its air and its thickness, and the first eleven as asked.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "sun_settings.h"

static int checksDone = 0;
static int checksFailed = 0;

static void Check(bool good, const char *what, const char *firstWrong = "")
{
	bool const sayWhich = !good && firstWrong && *firstWrong;

	checksDone++;
	printf("  %s  %s%s%s\n", good ? "ok" : "FAILED", what, sayWhich ? ": first wrong " : "", sayWhich ? firstWrong : "");

	if (!good)
	{
		checksFailed++;
	}
}

// The first of many that went wrong, said once
struct FirstWrong
{
	bool any = false;
	char said[200] = "";

	void Note(bool good, const char *what, int number)
	{
		if (!good && !any)
		{
			any = true;
			snprintf(said, sizeof(said), "%s %d", what, number);
		}
	}
};

static bool SameSettings(const SunSettings::Settings &a, const SunSettings::Settings &b)
{
	for (int which = 0; which < SunSettings::kRows; which++)
	{
		const SunSettings::Row &row = SunSettings::RowOf(which);

		if (a.*row.field != b.*row.field)
		{
			return false;
		}
	}

	return true;
}

static int RowByKey(const char *key)
{
	for (int which = 0; which < SunSettings::kRows; which++)
	{
		if (strcmp(SunSettings::RowOf(which).key, key) == 0)
		{
			return which;
		}
	}

	return -1;
}

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string text = all.str();
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

// ---- The table

static void TestTheTable()
{
	FirstWrong keys, places, ranges, picks, words, lowests, applies, launches, pages, found;
	int lastPage = SunSettings::kStarPage;
	std::string onPage[SunSettings::kPages];
	std::string const winmain = ReadSourceFile("avpx/game/main/winmain.cpp");
	// the sun's own five launch words are read in sun_launch_words.h, which winmain.cpp calls (moved there 2026-12-07 for the AvP port)
	std::string const sunWords = ReadSourceFile("avpx/game/weather-water/sun_launch_words.h");

	for (int which = 0; which < SunSettings::kRows; which++)
	{
		const SunSettings::Row &row = SunSettings::RowOf(which);
		bool const isPick = row.kind == SunSettings::kPick || row.kind == SunSettings::kPickByName;

		for (int other = 0; other < which; other++)
		{
			keys.Note(strcmp(row.key, SunSettings::RowOf(other).key) != 0, "a key twice at row", which);
		}

		places.Note(row.since == 1, "a choice not of layout 1, row", which);
		pages.Note(row.page >= lastPage && row.page < SunSettings::kPages, "a row on a page before the one above it, or on none, row", which);
		lastPage = row.page;
		found.Note(SunSettings::RowByKey(row.key) == which, "RowByKey not finding its row, row", which);

		if (row.page >= 0 && row.page < SunSettings::kPages)
		{
			onPage[row.page] += (onPage[row.page].empty() ? "" : " ") + std::string(row.key);
		}

		ranges.Note(row.lowest <= row.highest && row.byDefault >= row.lowest && row.byDefault <= row.highest &&
			(row.kind != SunSettings::kTick || (row.lowest == 0 && row.highest == 1)) &&
			(row.kind != SunSettings::kTimeOfDay || (row.lowest == 0 && row.highest == 1439)), "a range or default wrong, row", which);

		picks.Note(isPick ? (row.pickWords != 0 && row.named >= row.highest - row.lowest + 1) : (row.pickWords == 0 && row.named == 0),
			"a pick without its words, or words where there is no pick, row", which);

		for (int value = row.lowest; isPick && row.pickWords && value < row.lowest + row.named; value++)
		{
			const char *const said = row.pickWords(value);

			words.Note(said && said[0] && (row.kind != SunSettings::kPickByName || strlen(said) < (size_t)SunSettings::kNameBytes),
				"a word empty, or a name too long for its field, row", which);

			for (int before = row.lowest; before < value; before++)
			{
				words.Note(strcmp(said, row.pickWords(before)) != 0, "the same words twice, row", which);
			}
		}

		lowests.Note((row.lowestWords != 0) == (row.lowest == -1), "words for a lowest that isn't 'none asked for', or none for one that is, row",
			which);
		applies.Note(row.forStars != 0 && row.forPaths != 0, "a choice for no star or no path, row", which);

		// every launch word it names, "-renderair=" and the like apart by ", ", is one the game reads, as a quoted word in winmain.cpp or
		// in sun_launch_words.h
		std::string const named = row.launchWords ? row.launchWords : "";
		std::string::size_type from = 0;

		while (from < named.size())
		{
			std::string::size_type const end = named.find(", ", from);
			std::string const word = named.substr(from, (end == std::string::npos) ? std::string::npos : end - from);
			std::string const quoted = "\"" + word + "\"";

			launches.Note(word.compare(0, 7, "-render") == 0 && (winmain.find(quoted) != std::string::npos || sunWords.find(quoted) != std::string::npos),
				"a launch word neither winmain.cpp nor sun_launch_words.h reads, row", which);
			from = (end == std::string::npos) ? named.size() : end + 2;
		}
	}

	// the places by byte: from 4, each choice right after the one before, but for the one unused number, up to the spare numbers
	int at = 4;
	int visited = 0;

	while (at < SunSettings::kSpareAt)
	{
		int here = -1;

		for (int which = 0; which < SunSettings::kRows; which++)
		{
			here = (SunSettings::RowOf(which).at == at) ? which : here;
		}

		if (here < 0 && at != SunSettings::kUnusedAt)
		{
			break;
		}

		visited += (here >= 0) ? 1 : 0;
		at += (here >= 0) ? SunSettings::BytesOf(SunSettings::RowOf(here)) : 4;
	}

	Check(SunSettings::kRows == 24 && SunSettings::kLayout == 1 && SunSettings::kBodyBytes == 192 && SunSettings::kUnusedAt == 152 &&
		SunSettings::kSpareAt == 160 && SunSettings::kSpareInts == 8,
		"24 choices of layout 1 in a body of 192 bytes, the number at 152 unused, the 8 spare numbers from byte 160");
	Check(!keys.any, "every key is the table's once", keys.said);
	Check(!places.any && at == SunSettings::kSpareAt && visited == SunSettings::kRows, "by byte, each choice starts where the one before ends, from "
		"byte 4, but for the unused number at 152, and the last ends at the spare numbers; all of layout 1", places.said);
	Check(!pages.any && onPage[SunSettings::kStarPage] == "star red green blue strength share pulsar_turns jets hole_tilt hole_turns hole_bends label" &&
		onPage[SunSettings::kAirPage] == "air thickness mirror dots banks" &&
		onPage[SunSettings::kDayPage] == "path orbit day_seconds start latitude direction height",
		"page by page: STAR the star and its own choices and the label, AIR the air and its lattice's, DAY the path, orbit and day", pages.said);
	Check(strcmp(SunSettings::PageWords(SunSettings::kStarPage), "STAR") == 0 && strcmp(SunSettings::PageWords(SunSettings::kAirPage), "AIR") == 0 &&
		strcmp(SunSettings::PageWords(SunSettings::kDayPage), "DAY") == 0, "the pages' words: STAR, AIR, DAY");
	Check(!found.any && SunSettings::RowByKey("no such key") == -1 && SunSettings::RowByKey(0) == -1,
		"RowByKey finds every row by its key, and gives -1 for a key that is none, or no key at all", found.said);
	Check(!ranges.any, "every default is inside its range, a tick is 0 or 1 and a time of day 0 to 1439", ranges.said);
	Check(!picks.any, "every pick has its words and names at least what it takes", picks.said);
	Check(!words.any, "every pick's words are said and said once, and a name the record holds fits its field with its 0", words.said);
	Check(!lowests.any, "only the thickness and the dots have a lowest that is 'none asked for', with its words", lowests.said);
	Check(!applies.any, "every choice applies to some star and some path", applies.said);
	Check(winmain.size() > 1000 && sunWords.size() > 1000 && !launches.any,
		"every launch word a choice names is one the game reads, in winmain.cpp or sun_launch_words.h (-renderair= and the rest)", launches.said);

	// the star's words: no sun, the nine kinds as sun_light.h names them, then the pulsar, the black hole and a colour of its own
	bool kinds = SunSettings::kStarChoices == 13 && strcmp(SunSettings::StarWords(SunSettings::kNoSun), "NO SUN") == 0 &&
		strcmp(SunSettings::StarWords(SunSettings::kPulsar), "PULSAR") == 0 && strcmp(SunSettings::StarWords(SunSettings::kBlackHole), "BLACK HOLE") == 0 &&
		strcmp(SunSettings::StarWords(SunSettings::kOwnColour), "OWN COLOUR") == 0;

	for (int kind = 0; kind < SunSums::kStars; kind++)
	{
		kinds = kinds && strcmp(SunSettings::StarWords(SunSettings::kFirstKind + kind), SunSums::StarNumber(kind).name) == 0;
	}

	Check(kinds, "the star's words: NO SUN, sun_light.h's nine kinds by their own names, PULSAR, BLACK HOLE, OWN COLOUR");
	Check(strcmp(SunSettings::AirWords(0), "EARTH") == 0 && strcmp(SunSettings::AirWords(SunSums::kAirs - 1), SunSums::AirOf(SunSums::kAirs - 1).name) == 0,
		"the air's words are sun_light.h's airs by their own names, Earth's first");
	Check(SunSettings::RowOf(RowByKey("orbit")).named == 2 && SunSettings::RowOf(RowByKey("orbit")).highest == SunSettings::kUpright &&
		strcmp(SunSettings::OrbitWords(SunSettings::kTilted), "TILTED, WITH SEASONS (NOT YET)") == 0,
		"the orbit names TILTED for the form to grey, and takes only UPRIGHT, the world the game has");
	Check(strcmp(SunSettings::kRecordName, "AVPXSUNS") == 0 && sizeof(SunSettings::kRecordName) == 9, "the record's name is AVPXSUNS, 8 letters");
}

// ---- The defaults

static void TestTheDefaults()
{
	SunSettings::Settings const settings = SunSettings::Defaults();
	SunSums::Sun const human = SunSums::HumanSun();
	SunSums::Star const &ourSun = SunSums::StarNumber(SunSettings::kOurSun - SunSettings::kFirstKind);

	Check(settings.star == SunSettings::kOurSun && strcmp(SunSettings::StarWords(settings.star), "G, OUR SUN") == 0 && ourSun.red == human.red &&
		ourSun.green == human.green && ourSun.blue == human.blue, "the star: G, OUR SUN, the kind whose colour is the human sun's");
	Check(settings.red == human.red && settings.green == human.green && settings.blue == human.blue && settings.strength == human.strength &&
		settings.share == 100, "its own colour and its strength: the human sun's, 255 237 222 at 90, all of its light left");
	Check(settings.path == SunSettings::kDayRuns && settings.orbit == SunSettings::kUpright && settings.daySeconds == 24 && settings.startMinutes == 5 * 60,
		"the films': a day that runs, 24 seconds long, from 5 in the morning, on an upright world");
	Check(settings.latitude == 32 && settings.direction == human.direction && settings.height == human.height,
		"the game's: latitude 32, and the place where put is the human sun's, 242 at 37");

	int stands = 0, stood = 0;

	SunSums::SunByTheClock(15 * 60, 32, &stands, &stood);
	Check(stands == human.direction && stood == human.height, "the human sun is 3 in the afternoon at latitude 32, by the game's own clock");
	Check(settings.air == 0 && settings.thickness == -1 && settings.mirror == 0 && settings.dots == -1 && settings.banks == 1,
		"Earth's air, a lattice as thick as its cargo can bear, no mirror, the lattice's own colours, the game's cloud picture");
	Check(settings.pulsarTurns == 20 && settings.jets == 1, "a pulsar: 20 turns a minute and full beams, as most of the films had it");
	Check(settings.holeTilt == (int)(SunSums::kHoleTilt * 100.0f + 0.5f) && settings.holeTurns == SunSums::kHoleTurnsAMinute &&
		settings.holeBends == (int)(SunSums::kHoleBends * 100.0f + 0.5f), "a black hole: sun_light.h's own tilt, turns and bend");
	Check(settings.label == 0, "no label: a saved level shows none (ruled 2026-12-06), though every film had it on");
}

// ---- The bytes

// A record of every default, written out by hand from the layout in sun_settings.h, a field at a time
static std::vector<unsigned char> DefaultsByHand()
{
	std::vector<unsigned char> body(192, 0);
	int const numbers[][2] =
	{
		{ 0, 1 },                                                             // the version: layout 1, breaking 0
		{ 36, 255 }, { 40, 237 }, { 44, 222 }, { 48, 90 }, { 52, 100 },       // the colour, the strength, the share left
		{ 56, 0 }, { 60, 0 }, { 64, 24 }, { 68, 300 }, { 72, 32 },             // the path, the orbit, the day's seconds, its start, the latitude
		{ 76, 242 }, { 80, 37 },                                              // where put
		{ 116, -1 }, { 120, 0 }, { 124, -1 }, { 128, 1 },                     // the thickness, the mirror, the dots, the banks
		{ 132, 20 }, { 136, 1 },                                             // the pulsar's turns and jets
		{ 140, 12 }, { 144, 8 }, { 148, 100 }, { 152, 0 }, { 156, 0 },       // the hole's tilt, turns and bend; the unused number; the label
	};

	for (auto const &number : numbers)
	{
		uint32_t const bits = (uint32_t)number[1];

		body[number[0]] = (unsigned char)(bits & 255u);
		body[number[0] + 1] = (unsigned char)((bits >> 8) & 255u);
		body[number[0] + 2] = (unsigned char)((bits >> 16) & 255u);
		body[number[0] + 3] = (unsigned char)((bits >> 24) & 255u);
	}

	memcpy(&body[4], "G, OUR SUN", 10);
	memcpy(&body[84], "EARTH", 5);
	return body;
}

static void TestTheBytes()
{
	std::vector<unsigned char> body(SunSettings::kBodyBytes, 0xEE);
	std::vector<unsigned char> const byHand = DefaultsByHand();

	Check(SunSettings::Write(SunSettings::Defaults(), body.data()) == 0, "a record of defaults is written with nothing held");
	Check(body == byHand, "it is the body written out by hand here, byte for byte: version 1, G, OUR SUN at 4, EARTH at 84, -1 as FF FF FF FF");
	Check(body[0] == 1 && body[1] == 0 && body[2] == 0 && body[3] == 0 && body[116] == 0xFF && body[119] == 0xFF && body[132] == 20,
		"little-endian: the version's 1 in its first byte, the thickness's -1 as four FF, the pulsar's 20 in its first byte");
}

static void TestReadBack()
{
	std::vector<unsigned char> body(SunSettings::kBodyBytes, 0);
	SunSettings::Settings read;
	SunSettings::Settings lowest = SunSettings::Defaults(), highest = SunSettings::Defaults(), changed = SunSettings::Defaults();

	SunSettings::Write(SunSettings::Defaults(), body.data());
	SunSettings::Reading reading = SunSettings::Read(body.data(), (int)body.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, SunSettings::Defaults()), "a record of defaults reads back as the defaults");

	for (int which = 0; which < SunSettings::kRows; which++)
	{
		const SunSettings::Row &row = SunSettings::RowOf(which);

		lowest.*row.field = row.lowest;
		highest.*row.field = row.highest;
	}

	SunSettings::Write(lowest, body.data());
	reading = SunSettings::Read(body.data(), (int)body.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, lowest), "every choice at its lowest reads back unchanged");

	SunSettings::Write(highest, body.data());
	reading = SunSettings::Read(body.data(), (int)body.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, highest), "every choice at its highest reads back unchanged");

	// the same body held as chars, as the game's AVPXDATA walk holds it
	std::vector<char> asChars(body.begin(), body.end());

	reading = SunSettings::Read(asChars.data(), (int)asChars.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, highest), "and read from chars, as the game's walk holds a record, the same");

	FirstWrong stars, airs;

	for (int star = 0; star < SunSettings::kStarChoices; star++)
	{
		changed.star = star;
		SunSettings::Write(changed, body.data());
		reading = SunSettings::Read(body.data(), (int)body.size(), &read);
		stars.Note(reading.read && reading.fellBack == 0 && read.star == star, "star", star);
	}

	for (int air = 0; air < SunSums::kAirs; air++)
	{
		changed.air = air;
		SunSettings::Write(changed, body.data());
		reading = SunSettings::Read(body.data(), (int)body.size(), &read);
		airs.Note(reading.read && reading.fellBack == 0 && read.air == air, "air", air);
	}

	Check(!stars.any, "every one of the 13 star choices reads back by its words", stars.said);
	Check(!airs.any, "every one of the 37 airs reads back by its words", airs.said);

	// THE PLANETARY SHIELD, named PULSAR until 2026-12-14 (sun_light.h, THE PLANETARY SHIELD'S NAMES): the record keeps writing PULSAR
	// for it (KeptWords), so a level saved before the rename and one saved after hold the same bytes, and an older AvPx reads both
	int const at = SunSettings::RowOf(RowByKey("air")).at;
	int shield = -1;

	for (int air = 0; air < SunSums::kAirs; air++)
	{
		shield = (strcmp(SunSums::AirOf(air).name, SunSums::kShieldAir) == 0) ? air : shield;
	}

	changed.air = shield;
	SunSettings::Write(changed, body.data());
	reading = SunSettings::Read(body.data(), (int)body.size(), &read);
	Check(shield >= 0 && memcmp(&body[at], "PULSAR", 7) == 0 && reading.read && reading.fellBack == 0 && read.air == shield,
		"the planetary shield is written as PULSAR, its 0 after it, as before the rename, and reads back as the shield");

	memset(&body[at], 0, SunSettings::kNameBytes);
	memcpy(&body[at], SunSums::kShieldAir, strlen(SunSums::kShieldAir));
	reading = SunSettings::Read(body.data(), (int)body.size(), &read);
	Check(reading.read && reading.fellBack == 0 && read.air == shield, "and a record holding its new name, PLANETARY SHIELD, reads as it too");
}

// ---- Hostile records, whole

static void TestHostileRecords()
{
	std::vector<unsigned char> body(SunSettings::kBodyBytes, 0);
	SunSettings::Settings read;
	SunSettings::Settings away = SunSettings::Defaults();

	// settings a good record would change, so a refusal that kept them would show
	away.star = SunSettings::kPulsar;
	away.air = 3;
	away.label = 1;
	SunSettings::Write(away, body.data());

	SunSettings::Reading reading = SunSettings::Read((const unsigned char *)0, 192, &read);
	Check(!reading.read && SameSettings(read, SunSettings::Defaults()), "no bytes at all: left out, every choice its default");
	reading = SunSettings::Read(body.data(), 3, &read);
	Check(!reading.read && strcmp(reading.why, "too short to hold its version") == 0 && SameSettings(read, SunSettings::Defaults()),
		"3 bytes: too short to hold its version, left out");
	reading = SunSettings::Read(body.data(), -5, &read);
	Check(!reading.read, "a size under 0: left out");

	// cut short: what it holds is read, what it doesn't takes its default and is counted (avpx_data_rules.h, THE RECORDS' FUTURE)
	reading = SunSettings::Read(body.data(), 191, &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, away), "cut one byte short, in the spare numbers: every choice read");
	reading = SunSettings::Read(body.data(), 159, &read);

	SunSettings::Settings labelLost = away;

	labelLost.label = 0;
	Check(reading.read && reading.fellBack == 1 && strcmp(reading.firstBad, "label") == 0 && SameSettings(read, labelLost),
		"cut inside the last choice, the label: it alone takes its default, counted and named");
	reading = SunSettings::Read(body.data(), 20, &read);
	Check(reading.read && reading.fellBack == SunSettings::kRows && strcmp(reading.firstBad, "star") == 0 && SameSettings(read, SunSettings::Defaults()),
		"cut inside the star's name: no name is read from a part of one, and every choice is counted");
	reading = SunSettings::Read(body.data(), 4, &read);
	Check(reading.read && reading.fellBack == SunSettings::kRows && SameSettings(read, SunSettings::Defaults()),
		"its version alone: every choice its default, all 24 counted");

	int const versions[][2] = { { 0, 0 }, { 0x00010000, 0 }, { 0x00010001, 1 }, { (int)0xFFFFFFFFu, 1 }, { (int)0x80000001u, 1 } };
	char const *const versionsSaid[] = { "version 0: layout 0", "layout 0 under breaking number 1: layout 0", "breaking number 1",
		"every bit set: breaking number 65535", "the top bit set: a breaking number of 32768" };

	for (int which = 0; which < 5; which++)
	{
		std::vector<unsigned char> bad = body;
		char said[160];

		SunSettings::PutNumber(bad.data(), 0, versions[which][0]);
		reading = SunSettings::Read(bad.data(), (int)bad.size(), &read);
		snprintf(said, sizeof(said), "%s: left out, every choice its default", versionsSaid[which]);
		Check(!reading.read && SameSettings(read, SunSettings::Defaults()) &&
			strcmp(reading.why, versions[which][1] ? "its breaking number is newer than this AvPx knows" : "its layout is 0") == 0, said);
	}

	std::vector<unsigned char> longer = body;

	longer.resize(body.size() + 100, 0xAB);
	reading = SunSettings::Read(longer.data(), (int)longer.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, away), "100 bytes longer than it knows: read, the bytes past its end not looked at");

	SunSettings::PutNumber(longer.data(), 0, 2);
	reading = SunSettings::Read(longer.data(), (int)longer.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, away), "a later layout, 2: read for the choices this one knows");

	std::vector<unsigned char> spares = body;

	memset(&spares[SunSettings::kSpareAt], 0xFF, 4 * SunSettings::kSpareInts);
	reading = SunSettings::Read(spares.data(), (int)spares.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, away), "spare numbers that aren't 0: not read, nothing changes");

	std::vector<unsigned char> unused = body;

	SunSettings::PutNumber(unused.data(), SunSettings::kUnusedAt, 1);
	reading = SunSettings::Read(unused.data(), (int)unused.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, away),
		"the unused number at 152 not 0 (a first draft's black hole that gave no light): not read, nothing changes");
}

// ---- Hostile choices, one at a time

// One bad choice in a record of defaults: it must fall back to its default, be the one counted and named, and leave every other choice its
// default too
static void OneBadChoice(int which, const std::vector<unsigned char> &bad, const char *reason)
{
	const SunSettings::Row &row = SunSettings::RowOf(which);
	SunSettings::Settings read;
	SunSettings::Reading const reading = SunSettings::Read(bad.data(), (int)bad.size(), &read);
	char said[240];

	snprintf(said, sizeof(said), "%s: %s: falls back to its default, counted once and named", row.key, reason);
	Check(reading.read && reading.fellBack == 1 && strcmp(reading.firstBad, row.key) == 0 && SameSettings(read, SunSettings::Defaults()), said);
}

static void TestEveryChoiceHostile()
{
	std::vector<unsigned char> good(SunSettings::kBodyBytes, 0);

	SunSettings::Write(SunSettings::Defaults(), good.data());

	for (int which = 0; which < SunSettings::kRows; which++)
	{
		const SunSettings::Row &row = SunSettings::RowOf(which);

		if (row.kind == SunSettings::kPickByName)
		{
			// the positive control first: a good name other than the default is read, so a fallback below is the check's doing
			std::vector<unsigned char> other = good;
			int const otherValue = (row.byDefault == row.lowest) ? row.lowest + 1 : row.lowest;
			SunSettings::Settings read;
			char said[200];

			memset(&other[row.at], 0, SunSettings::kNameBytes);
			memcpy(&other[row.at], row.pickWords(otherValue), strlen(row.pickWords(otherValue)));
			SunSettings::Reading const reading = SunSettings::Read(other.data(), (int)other.size(), &read);
			snprintf(said, sizeof(said), "%s: a good name, %s, is read", row.key, row.pickWords(otherValue));
			Check(reading.read && reading.fellBack == 0 && read.*row.field == otherValue, said);

			struct Bad
			{
				const char *reason;
				const char *letters;    // what the field holds, then zeros; 0: filled with 'A' to its end, no 0 at all
				int after;              // a byte put after the name's 0, at this place in the field, or -1
			};
			const char *const otherTable = (row.field == &SunSettings::Settings::star) ? SunSettings::AirWords(1) : "BLACK HOLE";
			char smallLetters[SunSettings::kNameBytes] = "";
			char spaceAfter[SunSettings::kNameBytes] = "";
			const char *const byDefault = row.pickWords(row.byDefault);

			for (size_t at = 0; byDefault[at] && at < sizeof(smallLetters) - 1; at++)
			{
				smallLetters[at] = (byDefault[at] >= 'A' && byDefault[at] <= 'Z') ? (char)(byDefault[at] - 'A' + 'a') : byDefault[at];
			}

			snprintf(spaceAfter, sizeof(spaceAfter), "%s ", byDefault);

			Bad const bads[] =
			{
				{ "a name that doesn't end in its 32 bytes", 0, -1 },
				{ "bytes after the name's end", byDefault, SunSettings::kNameBytes - 1 },
				{ "an empty name", "", -1 },
				{ "the name in small letters", smallLetters, -1 },
				{ "the name with a space after it", spaceAfter, -1 },
				{ "a name from the other table", otherTable, -1 },
				{ "a name not in its table", "A SUN OF NO KIND", -1 },
			};

			for (Bad const &one : bads)
			{
				std::vector<unsigned char> bad = good;

				if (one.letters)
				{
					memset(&bad[row.at], 0, SunSettings::kNameBytes);
					memcpy(&bad[row.at], one.letters, strlen(one.letters));
				}
				else
				{
					memset(&bad[row.at], 'A', SunSettings::kNameBytes);
				}

				if (one.after >= 0)
				{
					bad[row.at + one.after] = 'X';
				}

				OneBadChoice(which, bad, one.reason);
			}
		}
		else
		{
			// the positive control first: a good number other than the default, its highest or lowest, is read
			std::vector<unsigned char> other = good;
			int const otherValue = (row.byDefault == row.highest) ? row.lowest : row.highest;
			SunSettings::Settings read;
			char said[200];

			SunSettings::PutNumber(other.data(), row.at, otherValue);
			SunSettings::Reading const reading = SunSettings::Read(other.data(), (int)other.size(), &read);
			snprintf(said, sizeof(said), "%s: a good number, %d, is read", row.key, otherValue);
			Check(reading.read && reading.fellBack == 0 && read.*row.field == otherValue, said);

			struct Bad
			{
				const char *reason;
				int number;
			};

			Bad const bads[] =
			{
				{ "one under its lowest", row.lowest - 1 },
				{ "one over its highest", row.highest + 1 },
				{ "the least number there is", INT_MIN },
				{ "the most number there is", INT_MAX },
				{ "a float's not-a-number bits (7FC00000), a whole number far out of range", 0x7FC00000 },
				{ "a float 1.0's bits (3F800000), a whole number far out of range", 0x3F800000 },
			};

			for (Bad const &one : bads)
			{
				std::vector<unsigned char> bad = good;
				char reason[160];

				snprintf(reason, sizeof(reason), "%s (%d)", one.reason, one.number);
				SunSettings::PutNumber(bad.data(), row.at, one.number);
				OneBadChoice(which, bad, reason);
			}
		}
	}

	// the orbit named but not drawn yet, said on its own
	std::vector<unsigned char> tilted = good;

	SunSettings::PutNumber(tilted.data(), SunSettings::RowOf(RowByKey("orbit")).at, SunSettings::kTilted);
	OneBadChoice(RowByKey("orbit"), tilted, "TILTED, named for the form but not drawn yet");

	// two bad at once: both counted, the first in the table named
	std::vector<unsigned char> two = good;
	SunSettings::Settings read;

	SunSettings::PutNumber(two.data(), SunSettings::RowOf(RowByKey("label")).at, 7);
	SunSettings::PutNumber(two.data(), SunSettings::RowOf(RowByKey("strength")).at, 0);
	SunSettings::Reading const reading = SunSettings::Read(two.data(), (int)two.size(), &read);
	Check(reading.read && reading.fellBack == 2 && strcmp(reading.firstBad, "strength") == 0 && SameSettings(read, SunSettings::Defaults()),
		"a strength of 0 and a label of 7 in one record: both fall back, 2 counted, the strength named first");
}

// ---- The writer holds a bad choice

static void TestTheWriterHolds()
{
	SunSettings::Settings bad = SunSettings::Defaults();
	std::vector<unsigned char> body(SunSettings::kBodyBytes, 0xEE);
	SunSettings::Settings read;

	for (int which = 0; which < SunSettings::kRows; which++)
	{
		const SunSettings::Row &row = SunSettings::RowOf(which);

		bad.*row.field = (which % 2) ? row.highest + 1 : row.lowest - 1;
	}

	Check(SunSettings::Write(bad, body.data()) == SunSettings::kRows, "settings with every choice out of range: every one written as its default");

	SunSettings::Reading const reading = SunSettings::Read(body.data(), (int)body.size(), &read);
	Check(reading.read && reading.fellBack == 0 && SameSettings(read, SunSettings::Defaults()) && body == DefaultsByHand(),
		"and that record is a record of defaults, byte for byte");
}

// ---- What applies

static void TestWhatApplies()
{
	SunSettings::Settings settings = SunSettings::Defaults();
	int cdse = -1;

	for (int air = 0; air < SunSums::kAirs; air++)
	{
		cdse = (strcmp(SunSums::AirOf(air).name, SunSums::kDotsAir) == 0) ? air : cdse;
	}

	auto applies = [&](const char *key) { return SunSettings::Applies(SunSettings::RowOf(RowByKey(key)), settings); };

	Check(applies("star") && applies("strength") && applies("share") && !applies("red") && !applies("pulsar_turns") && !applies("hole_tilt") &&
		!applies("dots"), "under our sun: its strength and share yes; its own colour, a pulsar's turns, a hole's tilt and the dots no");
	settings.star = SunSettings::kPulsar;
	Check(applies("pulsar_turns") && applies("jets") && !applies("hole_turns"), "a pulsar: its turns and jets, not a hole's");
	settings.star = SunSettings::kBlackHole;
	Check(applies("hole_tilt") && applies("hole_turns") && applies("hole_bends") && !applies("pulsar_turns") && !applies("red"),
		"a black hole: its tilt, turns and bend; not a pulsar's turns, nor a colour of its own (it is drawn in the human sun's)");
	settings.star = SunSettings::kOwnColour;
	Check(applies("red") && applies("green") && applies("blue"), "a star of its own colour: its red, green and blue");
	settings.star = SunSettings::kNoSun;

	bool nothingElse = true;

	for (int which = 0; which < SunSettings::kRows; which++)
	{
		nothingElse = nothingElse && (SunSettings::Applies(SunSettings::RowOf(which), settings) == (which == RowByKey("star")));
	}

	Check(nothingElse, "no sun: only the star's own choice applies");
	settings = SunSettings::Defaults();
	Check(applies("day_seconds") && applies("start") && applies("latitude") && !applies("direction"), "a day that runs: its seconds, start and latitude");
	settings.path = SunSettings::kStandsAtAnHour;
	Check(!applies("day_seconds") && applies("start") && applies("latitude") && !applies("height"), "standing at an hour: the hour and latitude only");
	settings.path = SunSettings::kStandsWherePut;
	Check(applies("direction") && applies("height") && !applies("start"), "standing where put: where and how high only");
	settings.path = 7;
	Check(!applies("strength"), "a path that isn't one: nothing applies");
	settings = SunSettings::Defaults();
	settings.air = cdse;
	Check(cdse >= 0 && applies("dots"), "the dots under the CDSE-QDOT lattice, and only there");
}

// ---- Random bytes

static void TestRandomBytes()
{
	uint32_t seed = 20261206u;
	auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
	FirstWrong ranges, inside;
	int read = 0, leftOut = 0;

	// What follows a record's end, in one of its two copies below: a good record's bytes whose every choice that can be is away from its
	// default, so a reader that looked past the end would read something there
	SunSettings::Settings away = SunSettings::Defaults();
	std::vector<unsigned char> goodRecord(SunSettings::kBodyBytes, 0);

	for (int which = 0; which < SunSettings::kRows; which++)
	{
		const SunSettings::Row &row = SunSettings::RowOf(which);

		away.*row.field = (row.byDefault == row.highest) ? row.lowest : row.highest;
	}

	SunSettings::Write(away, goodRecord.data());

	for (int record = 0; record < 20000; record++)
	{
		// sizes from 0 to 300, so short, exact and long ones all come
		int const bytes = (record % 3 == 0) ? SunSettings::kBodyBytes : (int)(next() % 301u);

		// The record's bytes twice: once followed by FF bytes, once by the good record's bytes from where it ends (then AB). The reader is
		// handed a pointer, which the library's bounds checks don't watch, so this is how a read past the end shows: the two copies would
		// read differently
		std::vector<unsigned char> body((size_t)bytes + 300u, 0xFF);
		std::vector<unsigned char> followed((size_t)bytes + 300u, 0xAB);
		SunSettings::Settings settings, settingsFollowed;

		memcpy(followed.data(), goodRecord.data(), goodRecord.size());

		for (int at = 0; at < bytes; at++)
		{
			body[at] = (unsigned char)(next() & 255u);
		}

		// most get a version this game reads, so their choices are read and not only the version
		if (bytes >= 4 && record % 4 != 0)
		{
			SunSettings::PutNumber(body.data(), 0, 1 + (int)(next() % 3u));
		}

		// and some get good names, so a good name among bad numbers is read too
		if (bytes >= SunSettings::kBodyBytes && record % 5 == 0)
		{
			memset(&body[4], 0, SunSettings::kNameBytes);
			memcpy(&body[4], "PULSAR", 6);
		}

		memcpy(followed.data(), body.data(), (size_t)bytes);

		SunSettings::Reading const reading = SunSettings::Read(body.data(), bytes, &settings);
		SunSettings::Reading const readingFollowed = SunSettings::Read(followed.data(), bytes, &settingsFollowed);

		read += reading.read ? 1 : 0;
		leftOut += reading.read ? 0 : 1;
		ranges.Note(reading.read || SameSettings(settings, SunSettings::Defaults()), "a record left out but not all defaults, record", record);
		ranges.Note(reading.fellBack >= 0 && reading.fellBack <= SunSettings::kRows, "a count past the choices, record", record);
		inside.Note(reading.read == readingFollowed.read && reading.fellBack == readingFollowed.fellBack &&
			strcmp(reading.firstBad, readingFollowed.firstBad) == 0 && SameSettings(settings, settingsFollowed),
			"a record read differently by what follows its end, record", record);

		for (int which = 0; which < SunSettings::kRows; which++)
		{
			ranges.Note(SunSettings::InRange(SunSettings::RowOf(which), settings.*SunSettings::RowOf(which).field), "a choice out of range, record", record);
		}
	}

	char said[200];

	snprintf(said, sizeof(said), "20,000 records of random bytes, sizes 0 to 300 (%d read, %d left out): every choice inside its range", read, leftOut);
	Check(!ranges.any && read > 1000 && leftOut > 1000, said, ranges.said);
	Check(!inside.any, "and each read the same whatever bytes follow its end: nothing past a record's end is read", inside.said);
}

// ---- The presets

static int AirNamed(const char *name)
{
	for (int air = 0; air < SunSums::kAirs; air++)
	{
		if (strcmp(SunSums::AirOf(air).name, name) == 0)
		{
			return air;
		}
	}

	return -1;
}

// What a preset's name must say, from its choices: its star, the air it is under, and a thickness asked for
static bool NameSaysIt(const std::string &name, const SunSettings::Settings &settings)
{
	// the kinds in sun_light.h's order, as the names say them
	char const *const kinds[] = { "AN O STAR", "A B STAR", "AN A STAR", "AN F STAR", "OUR SUN", "A K STAR", "A RED DWARF", "A RED GIANT", "A WHITE DWARF" };
	std::string star;

	if (settings.star == SunSettings::kPulsar)
	{
		star = "A PULSAR AT " + std::to_string(settings.pulsarTurns) + (settings.jets == 1 ? ", FULL BEAMS," : ", STEADY HALO,");
	}
	else if (settings.star == SunSettings::kBlackHole)
	{
		star = "A BLACK HOLE";
	}
	else if (settings.star >= SunSettings::kFirstKind && settings.star < SunSettings::kFirstKind + SunSums::kStars && SunSums::kStars == 9)
	{
		star = kinds[settings.star - SunSettings::kFirstKind];
	}

	std::string const air = (settings.air == 0) ? "UNDER EARTH'S AIR" : (strcmp(SunSums::AirOf(settings.air).name, SunSums::kShieldAir) == 0) ?
		"UNDER ITS OWN LATTICE" : "UNDER THE " + std::string(SunSums::AirOf(settings.air).name) + " LATTICE";
	std::string const thick = (settings.thickness == -1) ? "" : ", " + std::to_string(settings.thickness);
	bool const endsInAThickness = name.find_last_of("0123456789") == name.size() - 1;

	return !star.empty() && name.compare(0, star.size(), star) == 0 && name.find(air) != std::string::npos &&
		(thick.empty() ? !endsInAThickness : name.size() >= thick.size() && name.compare(name.size() - thick.size(), thick.size(), thick) == 0);
}

static void TestPresets()
{
	FirstWrong names, made, back, shown, alike, label, says;
	int lattices = 0;

	for (int which = 0; which < SunSettings::kPresets; which++)
	{
		const char *const name = SunSettings::PresetWords(which);
		std::vector<unsigned char> body(SunSettings::kBodyBytes, 0xEE);
		SunSettings::Settings settings, read;

		names.Note(name[0] != 0, "a preset with no name, preset", which);

		for (int other = 0; other < which; other++)
		{
			names.Note(strcmp(name, SunSettings::PresetWords(other)) != 0, "a name twice, preset", which);
		}

		made.Note(SunSettings::PresetSettings(which, &settings) == 0, "a change not made, preset", which);
		back.Note(SunSettings::Write(settings, body.data()) == 0, "a choice the writer held to its default, preset", which);

		SunSettings::Reading const reading = SunSettings::Read(body.data(), (int)body.size(), &read);

		back.Note(reading.read && reading.fellBack == 0 && SameSettings(read, settings), "not read back unchanged, preset", which);
		label.Note(settings.label == 0, "a label, preset", which);
		says.Note(NameSaysIt(name, settings), "a name that doesn't say its star, air or thickness, preset", which);
		lattices += (settings.air != 0) ? 1 : 0;

		// every choice a preset changes is one the form shows for it
		const SunSettings::Preset &preset = SunSettings::PresetOf(which);

		for (int change = 0; change < SunSettings::kMostPresetChanges && preset.changes[change].key; change++)
		{
			int const row = SunSettings::RowByKey(preset.changes[change].key);

			shown.Note(row >= 0 && SunSettings::Applies(SunSettings::RowOf(row), settings), "a change to a choice hidden for it, preset", which);
		}

		for (int other = 0; other < which; other++)
		{
			SunSettings::Settings before;

			SunSettings::PresetSettings(other, &before);
			alike.Note(!SameSettings(settings, before), "two presets alike, preset", which);
		}
	}

	Check(SunSettings::kPresets == 40 && lattices == 30, "40 presets: a black hole, nine kinds, and 30 under a lattice (the CSI-HFO2 pulsar and 29 "
		"looks of the compounds' film)");
	Check(!names.any, "every preset has a name, and no name is two presets'", names.said);
	Check(!made.any, "every preset's changes are made: every key a row's, every value one its row takes", made.said);
	Check(!back.any, "every preset is written with nothing held and read back unchanged", back.said);
	Check(!shown.any, "every choice a preset changes is shown for it (it applies to the preset's star, path and air)", shown.said);
	Check(!alike.any, "no two presets alike", alike.said);
	Check(!label.any, "no preset shows the label", label.said);
	Check(!says.any, "every preset's name says its star, the air or lattice it is under, and its thickness if one is asked", says.said);

	SunSettings::Settings settings, wanted = SunSettings::Defaults();

	wanted.star = SunSettings::kBlackHole;
	wanted.share = 10;
	wanted.daySeconds = 96;
	SunSettings::PresetSettings(0, &settings);
	Check(SameSettings(settings, wanted), "the first is the black hole's night film's: a tenth of its light, a day of 96 seconds, Earth's air");

	bool kinds = true;

	for (int kind = 0; kind < SunSums::kStars; kind++)
	{
		wanted = SunSettings::Defaults();
		wanted.star = SunSettings::kFirstKind + kind;
		SunSettings::PresetSettings(1 + kind, &settings);
		kinds = kinds && SameSettings(settings, wanted);
	}

	Check(kinds, "then the nine kinds of star in sun_light.h's order, each under Earth's air with every other choice its default");
	wanted = SunSettings::Defaults();
	wanted.star = SunSettings::kPulsar;
	wanted.pulsarTurns = 20;
	wanted.jets = 1;
	wanted.air = AirNamed("CSI-HFO2");
	SunSettings::PresetSettings(1 + SunSums::kStars, &settings);
	Check(wanted.air > 0 && SameSettings(settings, wanted), "then the pulsar at 20 turns a minute, full beams, under the CSI-HFO2 lattice");
	Check(SunSettings::PresetSettings(-1, &settings) == -1 && SameSettings(settings, SunSettings::Defaults()) &&
		SunSettings::PresetSettings(SunSettings::kPresets, &settings) == -1 && SunSettings::PresetWords(-1)[0] == 0 &&
		SunSettings::PresetWords(SunSettings::kPresets)[0] == 0, "a preset that is none: -1, the defaults and no name");
}

int main()
{
	TestTheTable();
	TestTheDefaults();
	TestTheBytes();
	TestReadBack();
	TestHostileRecords();
	TestEveryChoiceHostile();
	TestTheWriterHolds();
	TestWhatApplies();
	TestRandomBytes();
	TestPresets();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return (checksFailed == 0) ? 0 : 1;
}
