// sun_settings.h: EVERYTHING A LEVEL CAN CHOOSE ABOUT ITS SUN, ONE LIST FOR THE GAME AND ITS EDITOR (asked for 2026-12-06: "I want all the
// devs, right now, porting this to AvPx and OpenInteng, OI will choose astra type and parameters", and "put in environment settings a
// dropdown for orbit, period and a shitload of options in Open Inteng with defaults from our runs"; and a preset pick, "presets on known
// good configurations"; added for the AvP port).
//
// Until now a sun was set only for one run, by launch words (-rendersun, -renderair= and the rest, winmain.cpp) or by the console (SUN, AIR
// and the rest, d3d_render.cpp). This is what a level carries instead, so it shows its own sun every time it is played. Four parts:
//   - THE CHOICES (Settings). Every one is a whole number, so the record holds no float, and no "not a number" can reach the game.
//   - THE TABLE (RowOf). One row a choice, in the order the editor's form shows them, each on one of its pages (STAR, AIR, DAY): its key,
//     its words, the launch words that override it, what kind of control it is, its lowest, highest and default, a pick's words (taken
//     from sun_light.h's own tables, never copied out), and which stars, paths and air it applies to, so the form hides what doesn't.
//   - THE RECORD, AVPXSUNS, in the level's AVPXDATA (avpx_data.h; avpx_data_rules.h, THE RECORDS' FUTURE): a fixed layout, a writer, and a
//     reader that takes the bytes as hostile (Tao 3), from a level's file or from the editor's live edits alike. A bad choice is never
//     used: it takes its default, and is counted.
//   - THE PRESETS (PresetSettings): whole sets of choices that looked right in the films, for the editor's preset pick.
// Plain C++ with nothing of the renderer and no game state, so a unit test and the editor both build it (tests/sun_settings_test.cpp).
// A level with no AVPXSUNS record, or one whose star is NO SUN, plays exactly as before: the game calls none of the sun's setters.
#pragma once

#include <stdint.h>
#include <string.h>

#include "sun_light.h"

namespace SunSettings
{
	// THE STAR. No sun of the level's own (its own sky, as before), one of sun_light.h's kinds of star (SunSums::StarNumber), a pulsar, a
	// black hole, or a star of a colour of its own. The record holds the choice as its words, so a kind added to sun_light.h's table
	// later never changes what an old level shows. The star is a setting of the level, not a thing in it. What each means to the game:
	//   - a kind: a star of that kind's colour (StarNumber), at the strength below;
	//   - PULSAR: a star of the pulsar's colour (SunSums::kPulsarRed, Green, Blue), flashing pulsarTurns times a minute (SunLight_SetPulsar);
	//   - BLACK HOLE: a black hole (SunLight_SetHole). It lights nothing on the map, ever (ruled 2026-12-06: "blackholes light up
	//     nothing"): the light it gives every surface is none (sun_light.cpp, SunLight_ForThisFrame), the sky under it is night, and
	//     it is drawn in the human sun's colour (SunSums::HumanSun) times its gas's own colours (lightHole.psh), at the strength and
	//     share below. The colour below isn't used for it;
	//   - OWN COLOUR: a star of the colour red, green, blue below.
	int const kNoSun = 0;
	int const kFirstKind = 1;                                 // StarNumber(0) to StarNumber(kStars - 1) are 1 to kStars
	int const kPulsar = kFirstKind + SunSums::kStars;
	int const kBlackHole = kPulsar + 1;
	int const kOwnColour = kBlackHole + 1;
	int const kStarChoices = kOwnColour + 1;
	int const kOurSun = kFirstKind + 4;                       // "G, OUR SUN", the human sun's colour: the default

	inline const char *StarWords(int which)
	{
		if (which >= kFirstKind && which < kPulsar)
		{
			return SunSums::StarNumber(which - kFirstKind).name;
		}

		return (which == kPulsar) ? "PULSAR" : (which == kBlackHole) ? "BLACK HOLE" : (which == kOwnColour) ? "OWN COLOUR" : "NO SUN";
	}

	// THE AIR: one of sun_light.h's airs by its name (SunSums::AirOf, the console's AIR words), Earth's first
	inline const char *AirWords(int which)
	{
		return SunSums::AirOf(which).name;
	}

	// THE SUN'S PATH ACROSS THE SKY. The game's world stands upright to its sun (sun_light.h, THE SUN BY THE CLOCK): no seasons, every day
	// the same. On it the sun can go round by itself (SunLight_RunDay: a day of daySeconds, starting at startMinutes, at latitude), stand
	// still at one hour of that day (SunSums::SunByTheClock: startMinutes at latitude; an hour with the sun down is night, no sun), or stand
	// still where it is put (direction, height).
	int const kDayRuns = 0;
	int const kStandsAtAnHour = 1;
	int const kStandsWherePut = 2;
	int const kPaths = 3;

	inline const char *PathWords(int which)
	{
		return (which == kStandsAtAnHour) ? "STANDS STILL AT AN HOUR" : (which == kStandsWherePut) ? "STANDS STILL WHERE PUT" : "A DAY THAT RUNS";
	}

	// THE ORBIT: how the world is turned to its star. UPRIGHT is the game's today. TILTED, a world leaning to its star as Earth does, would
	// give seasons: days longer or shorter by the time of year, the noon sun higher or lower. It is named so the form can show it, greyed,
	// and its number is kept for it; no layout reads it yet. Its own numbers (how far the world leans, the day of its year) would come at
	// the end of the layout that draws it
	int const kUpright = 0;
	int const kTilted = 1;

	inline const char *OrbitWords(int which)
	{
		return (which == kTilted) ? "TILTED, WITH SEASONS (NOT YET)" : "UPRIGHT, NO SEASONS";
	}

	// The two looks of a lattice's banks of cloud (SunLight_SetBanksLook) and of a pulsar's jets (SunLight_SetJetsLook), 1 and 2
	inline const char *BanksWords(int which)
	{
		return (which == 2) ? "MADE IN THE SHADER" : "THE GAME'S CLOUD PICTURE";
	}

	inline const char *JetsWords(int which)
	{
		return (which == 2) ? "STEADY HALO, ONLY THE LIGHT FLASHES" : "FULL BEAMS, THE HALO FLASHES";
	}

	// THE FORM'S PAGES: the editor shows the choices on three tabs, each row on one (Row::page), in the table's order
	int const kStarPage = 0;
	int const kAirPage = 1;
	int const kDayPage = 2;
	int const kPages = 3;

	inline const char *PageWords(int page)
	{
		return (page == kAirPage) ? "AIR" : (page == kDayPage) ? "DAY" : "STAR";
	}

	// THE CHOICES. Each one's range and default is in its row of the table below
	struct Settings
	{
		int star;            // kNoSun to kOwnColour
		int red;             // the star's own colour, 0 to 255 each: read only for OWN COLOUR
		int green;
		int blue;
		int strength;        // how strong its light is, percent, 1 to SunSums::kMostStrength (the console's SUN)
		int share;           // the share of that light left, percent, 1 to 100, and the level's own sky dims to the same share
		                     // (SunLight_SetSkyLeft; -rendersunshare=): the game's strength is strength x share / 100, never under 1
		int path;            // kDayRuns to kStandsWherePut
		int orbit;           // kUpright (kTilted is named, not drawn yet)
		int daySeconds;      // how many seconds of real time a whole day lasts, 10 to 86400 (a day that runs)
		int startMinutes;    // the hour the day starts at, or the sun stands at: minutes after midnight, 0 to 1439
		int latitude;        // degrees north of the equator, -90 (the south pole) to 90
		int direction;       // where the sun stands when put: its compass bearing, 0 to 359, from +z toward +x
		int height;          // and how high, SunSums::kLowestHeight to kHighestHeight degrees
		int air;             // 0 to SunSums::kAirs - 1: the air, or the lattice and its cargo
		int thickness;       // the lattice's thickness, hundredths, 0 to 300; -1: as thick as its cargo can bear (sun_light.cpp, ThicknessNow)
		int mirror;          // 1: the mirror kind of lattice, a white overcast with no disc
		int dots;            // the CDSE-QDOT lattice's dots, 0 (blue) to SunSums::kLargestDots (red); -1: the lattice's own colours
		int banks;           // 1 or 2 (BanksWords)
		int pulsarTurns;     // a pulsar's turns a minute, 1 to SunSums::kMostPulsarTurns
		int jets;            // 1 or 2 (JetsWords)
		int holeTilt;        // a black hole's ring's tilt on the sky: its rise for one unit across, in hundredths, 0 to 100 (0 to 45 degrees)
		int holeTurns;       // how many times a minute its gas turns, 1 to SunSums::kMostPulsarTurns (the same limit as a pulsar's flashing)
		int holeBends;       // how strongly the sky behind it is bent, hundredths, 0 (not at all) to 100
		int label;           // 1: the sun's label on the screen, what star and what air (SunLight_ShowLabel)
	};

	// What kind of control a choice is
	enum Kind
	{
		kPickByName,     // a pick from words; the record holds the words themselves (kNameBytes)
		kPick,           // a pick from words; the record holds the number
		kWholeNumber,    // a whole number from lowest to highest
		kTick,           // 0 or 1
		kTimeOfDay       // minutes after midnight, 0 to 1439, which the form shows as hours and minutes
	};

	// Which stars a choice applies to, as bits: the form hides a choice whose bit the star chosen doesn't have (StarBit)
	unsigned const kForKind = 1;
	unsigned const kForOwnColour = 2;
	unsigned const kForPulsar = 4;
	unsigned const kForBlackHole = 8;
	unsigned const kForNoSun = 16;
	unsigned const kForAnySun = kForKind | kForOwnColour | kForPulsar | kForBlackHole;
	unsigned const kForEveryStar = kForAnySun | kForNoSun;

	inline unsigned StarBit(int star)
	{
		return (star >= kFirstKind && star < kPulsar) ? kForKind : (star == kPulsar) ? kForPulsar : (star == kBlackHole) ? kForBlackHole :
			(star == kOwnColour) ? kForOwnColour : kForNoSun;
	}

	// Which paths, as bits: 1 << the path's number
	unsigned const kForEveryPath = (1u << kPaths) - 1u;

	// THE RECORD'S LAYOUT. Its body, after the 12-byte heading every AVPXDATA record has (its 8 letters, kRecordName, and its size), is
	// kBodyBytes long. Every number is 4 bytes, little-endian, a whole number with its sign; a name is kNameBytes: its letters, a 0, then
	// zeros to the end. The body: the version at byte 0, then each choice at its row's place (RowOf(...).at; the table's order is the
	// form's, not the bytes'), then kSpareInts numbers written as 0, for the next layouts' choices. THE VERSION (avpx_data_rules.h, THE
	// RECORDS' FUTURE): the layout in its low 16 bits, 1 for this one, and the breaking number in its high 16, 0. A later layout only adds
	// at the end (the spare numbers first): a choice is never moved, never given another meaning. One number inside the layout,
	// kUnusedAt, is written 0 and never read: in the first drafts of this layout it said whether a black hole gave light, before a hole
	// was ruled to light nothing, ever, and it is kept so no byte after it moved.
	char const kRecordName[] = "AVPXSUNS";
	int const kLayout = 1;
	int const kNewestBreaking = 0;
	int const kVersion = kLayout;                // breaking number 0
	int const kNameBytes = 32;
	int const kUnusedAt = 152;
	int const kSpareInts = 8;
	int const kSpareAt = 160;
	int const kBodyBytes = kSpareAt + 4 * kSpareInts;   // 192 (204 with the heading)

	// ONE ROW A CHOICE
	struct Row
	{
		const char *key;                        // its short name, never changed: the editor's, the log's and the test's
		const char *words;                      // what the form shows beside it
		const char *launchWords;                // the launch words that override it for a run (winmain.cpp), ", " between, or 0 for none
		Kind kind;
		int Settings::*field;                   // which choice in Settings
		int at;                                 // where it starts in the record's body, in bytes
		int since;                              // the layout it came in: a record of an older layout doesn't have it, and it reads its default
		int lowest;
		int highest;
		int byDefault;
		const char *lowestWords;                // for a number whose lowest is "none asked for" (the thickness, the dots): the form's words for it; else 0
		const char *(*pickWords)(int which);    // a pick's words, for which from lowest on; else 0
		int named;                              // how many a pick names. Past highest they are named but not drawn yet: the form shows them greyed
		unsigned forStars;                      // the stars it applies to (kForKind and the rest)
		unsigned forPaths;                      // the paths it applies to (1 << path)
		const char *onlyForAir;                 // the one air it applies to, or 0 for any
		int page;                               // the form's page it is on (kStarPage, kAirPage, kDayPage)
	};

	int const kRows = 24;

	// THE TABLE, in the form's order, page by page. Where each default is from: the films of 2026-12-06 (their run.txt files: every one
	// -rendersunday=24 -rendersunstart=0500; the pulsar films mostly -renderpulsar=20 -renderjets=1), the game's own human sun
	// (SunSums::HumanSun), what the game does when nothing is asked for (all of the star's light; a lattice as thick as its cargo can bear,
	// sun_light.cpp ThicknessNow), sun_light.h's black hole numbers (kHoleTilt, kHoleTurnsAMinute, kHoleBends), and a ruling of 2026-12-06:
	// a saved level shows no label.
	inline const Row &RowOf(int which)
	{
		static const Row rows[kRows] =
		{
			// THE STAR PAGE
			// the star: the human sun's own kind, G (its colour, 255 237 222, is StarNumber's "G, OUR SUN")
			{ "star", "STAR", "-rendersuncolour=, -renderpulsar=, -renderhole", kPickByName, &Settings::star, 4, 1, kNoSun, kOwnColour, kOurSun, 0,
				StarWords, kStarChoices, kForEveryStar, kForEveryPath, 0, kStarPage },
			// its own colour: the human sun's
			{ "red", "STAR'S OWN COLOUR: RED", "-rendersuncolour=", kWholeNumber, &Settings::red, 36, 1, 0, 255, 255, 0, 0, 0,
				kForOwnColour, kForEveryPath, 0, kStarPage },
			{ "green", "STAR'S OWN COLOUR: GREEN", "-rendersuncolour=", kWholeNumber, &Settings::green, 40, 1, 0, 255, 237, 0, 0, 0,
				kForOwnColour, kForEveryPath, 0, kStarPage },
			{ "blue", "STAR'S OWN COLOUR: BLUE", "-rendersuncolour=", kWholeNumber, &Settings::blue, 44, 1, 0, 255, 222, 0, 0, 0,
				kForOwnColour, kForEveryPath, 0, kStarPage },
			// the human sun's 90 (no launch word sets it: -rendersun puts the human sun up)
			{ "strength", "HOW STRONG ITS LIGHT IS, PERCENT", 0, kWholeNumber, &Settings::strength, 48, 1, 1, SunSums::kMostStrength, 90, 0, 0, 0,
				kForAnySun, kForEveryPath, 0, kStarPage },
			// the game's: all of it unless asked (the black hole's night film took 10)
			{ "share", "SHARE OF ITS LIGHT LEFT, PERCENT: THE SKY DIMS THE SAME", "-rendersunshare=", kWholeNumber, &Settings::share, 52, 1, 1, 100, 100,
				0, 0, 0, kForAnySun, kForEveryPath, 0, kStarPage },
			// the films: -renderpulsar=20 in 8 of the 11 pulsar films (60 in the other 3)
			{ "pulsar_turns", "PULSAR: TURNS A MINUTE", "-renderpulsar=", kWholeNumber, &Settings::pulsarTurns, 132, 1, 1, SunSums::kMostPulsarTurns, 20,
				0, 0, 0, kForPulsar, kForEveryPath, 0, kStarPage },
			// the films: -renderjets=1, and the game's own first look
			{ "jets", "PULSAR: ITS JETS", "-renderjets=", kPick, &Settings::jets, 136, 1, 1, 2, 1, 0, JetsWords, 2, kForPulsar, kForEveryPath, 0,
				kStarPage },
			// sun_light.h's kHoleTilt (0.12), kHoleTurnsAMinute (8) and kHoleBends (1); no launch word sets them yet
			{ "hole_tilt", "BLACK HOLE: ITS RING'S TILT, HUNDREDTHS OF A RISE", 0, kWholeNumber, &Settings::holeTilt, 140, 1, 0, 100, 12, 0, 0, 0,
				kForBlackHole, kForEveryPath, 0, kStarPage },
			{ "hole_turns", "BLACK HOLE: ITS GAS'S TURNS A MINUTE", 0, kWholeNumber, &Settings::holeTurns, 144, 1, 1, SunSums::kMostPulsarTurns,
				SunSums::kHoleTurnsAMinute, 0, 0, 0, kForBlackHole, kForEveryPath, 0, kStarPage },
			{ "hole_bends", "BLACK HOLE: HOW STRONGLY THE SKY BEHIND IS BENT, HUNDREDTHS", 0, kWholeNumber, &Settings::holeBends, 148, 1, 0, 100, 100, 0,
				0, 0, kForBlackHole, kForEveryPath, 0, kStarPage },
			// ruled 2026-12-06: a saved level shows no label; -rendersunlabel still puts it on, for a film
			{ "label", "THE SUN'S LABEL ON THE SCREEN", "-rendersunlabel", kTick, &Settings::label, 156, 1, 0, 1, 0, 0, 0, 0, kForAnySun, kForEveryPath,
				0, kStarPage },

			// THE AIR PAGE
			// Earth's, the game's own and the bare star films'
			{ "air", "AIR, OR LATTICE AND ITS CARGO", "-renderair=", kPickByName, &Settings::air, 84, 1, 0, SunSums::kAirs - 1, 0, 0, AirWords,
				SunSums::kAirs, kForAnySun, kForEveryPath, 0, kAirPage },
			// the game's with none asked for: as thick as the cargo can bear (the films chose 100, 140, 200 and 300 by hand)
			{ "thickness", "LATTICE THICKNESS, HUNDREDTHS", "-renderlattice=", kWholeNumber, &Settings::thickness, 116, 1, -1, 300, -1,
				"AS THICK AS ITS CARGO CAN BEAR", 0, 0, kForAnySun, kForEveryPath, 0, kAirPage },
			{ "mirror", "MIRROR LATTICE: A WHITE OVERCAST, NO DISC", "-renderlatticemirror", kTick, &Settings::mirror, 120, 1, 0, 1, 0, 0, 0, 0,
				kForAnySun, kForEveryPath, 0, kAirPage },
			{ "dots", "SIZE OF THE LATTICE'S DOTS, 0 BLUE TO 100 RED", "-renderdots=", kWholeNumber, &Settings::dots, 124, 1, -1, SunSums::kLargestDots,
				-1, "THE LATTICE'S OWN COLOURS", 0, 0, kForAnySun, kForEveryPath, SunSums::kDotsAir, kAirPage },
			{ "banks", "THE LATTICE'S BANKS OF CLOUD", "-renderbanks=", kPick, &Settings::banks, 128, 1, 1, 2, 1, 0, BanksWords, 2, kForAnySun,
				kForEveryPath, 0, kAirPage },

			// THE DAY PAGE
			// the films: a day that runs, on the world the game has
			{ "path", "THE SUN'S PATH", "-rendersunday=, -rendersuntime=, -rendersunat=", kPick, &Settings::path, 56, 1, kDayRuns, kStandsWherePut,
				kDayRuns, 0, PathWords, kPaths, kForAnySun, kForEveryPath, 0, kDayPage },
			{ "orbit", "ORBIT", 0, kPick, &Settings::orbit, 60, 1, kUpright, kUpright, kUpright, 0, OrbitWords, 2, kForAnySun, kForEveryPath, 0,
				kDayPage },
			// the films: -rendersunday=24
			{ "day_seconds", "SECONDS A DAY LASTS", "-rendersunday=", kWholeNumber, &Settings::daySeconds, 64, 1, 10, 86400, 24, 0, 0, 0, kForAnySun,
				1u << kDayRuns, 0, kDayPage },
			// the films: -rendersunstart=0500
			{ "start", "THE HOUR IT STARTS AT, OR STANDS AT", "-rendersunstart=, -rendersuntime=", kTimeOfDay, &Settings::startMinutes, 68, 1, 0, 1439,
				5 * 60, 0, 0, 0, kForAnySun, (1u << kDayRuns) | (1u << kStandsAtAnHour), 0, kDayPage },
			// the game's: -rendersunday= runs its day at 32, and the human sun is 3 in the afternoon at 32
			{ "latitude", "LATITUDE, NORTH (UNDER 0: SOUTH)", "-rendersuntime=", kWholeNumber, &Settings::latitude, 72, 1, -90, 90, 32, 0, 0, 0,
				kForAnySun, (1u << kDayRuns) | (1u << kStandsAtAnHour), 0, kDayPage },
			// the human sun's place
			{ "direction", "WHERE IT STANDS, DEGREES FROM +Z TOWARD +X", "-rendersunat=", kWholeNumber, &Settings::direction, 76, 1, 0, 359, 242, 0, 0,
				0, kForAnySun, 1u << kStandsWherePut, 0, kDayPage },
			{ "height", "HOW HIGH, DEGREES", "-rendersunat=", kWholeNumber, &Settings::height, 80, 1, SunSums::kLowestHeight, SunSums::kHighestHeight,
				37, 0, 0, 0, kForAnySun, 1u << kStandsWherePut, 0, kDayPage },
		};

		return rows[(which < 0 || which >= kRows) ? 0 : which];
	}

	// The row with this key, or -1
	inline int RowByKey(const char *key)
	{
		for (int which = 0; key && which < kRows; which++)
		{
			if (strcmp(RowOf(which).key, key) == 0)
			{
				return which;
			}
		}

		return -1;
	}

	// How many bytes a row takes in the record: a name's kNameBytes, or a number's 4
	inline int BytesOf(const Row &row)
	{
		return (row.kind == kPickByName) ? kNameBytes : 4;
	}

	// Every choice at its default: what a level shows when its record names nothing else
	inline Settings Defaults()
	{
		Settings settings;

		memset(&settings, 0, sizeof(settings));

		for (int which = 0; which < kRows; which++)
		{
			const Row &row = RowOf(which);

			settings.*row.field = row.byDefault;
		}

		return settings;
	}

	// Does this choice apply to these settings: the star's kind, the path, and the one air it is for? The form hides it when it doesn't, and
	// the game leaves it unused
	inline bool Applies(const Row &row, const Settings &settings)
	{
		bool const pathKnown = settings.path >= 0 && settings.path < kPaths;

		if ((row.forStars & StarBit(settings.star)) == 0 || !pathKnown || (row.forPaths & (1u << settings.path)) == 0)
		{
			return false;
		}

		return !row.onlyForAir || strcmp(row.onlyForAir, AirWords(settings.air)) == 0;
	}

	// A 4-byte little-endian number at byte `at`, put together a byte at a time, so the body may start at any byte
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

	// Is this value one the row takes? For a pick by name, the value is its place among the words
	inline bool InRange(const Row &row, int value)
	{
		return value >= row.lowest && value <= row.highest;
	}

	// The words the record keeps for a pick: its drawn words, but an air's old name (sun_light.h, THE PLANETARY SHIELD'S NAMES), so the
	// air renamed on 2026-12-14 is still written as PULSAR and a level's bytes stay as they were
	inline const char *KeptWords(const Row &row, int value)
	{
		return (row.pickWords == AirWords) ? SunSums::AirOldName(value) : row.pickWords(value);
	}

	// The place among a row's drawn words (lowest to highest) of these words, or -1. Matched letter for letter, to the drawn words or
	// the kept ones (KeptWords)
	inline int ValueOfWords(const Row &row, const char *words)
	{
		for (int value = row.lowest; words && row.pickWords && value <= row.highest; value++)
		{
			if (strcmp(row.pickWords(value), words) == 0 || strcmp(KeptWords(row, value), words) == 0)
			{
				return value;
			}
		}

		return -1;
	}

	// The place among a row's drawn words of the name in a name field, or -1. The field must hold a name that ends inside it, followed by
	// nothing but zeros: a name that doesn't end would be read past its field, and bytes hidden after the end are refused rather than
	// carried (Tao 3). Only then is it read as words, its own 0 ending them
	inline int NamedIn(const Row &row, const unsigned char *field)
	{
		int end = 0;

		while (end < kNameBytes && field[end] != 0)
		{
			end++;
		}

		if (end == 0 || end == kNameBytes)
		{
			return -1;
		}

		for (int after = end; after < kNameBytes; after++)
		{
			if (field[after] != 0)
			{
				return -1;
			}
		}

		return ValueOfWords(row, reinterpret_cast<const char *>(field));
	}

	// WRITING: the record's body, kBodyBytes into body, for these settings: the version, each choice at its place (a pick by name as
	// its kept words, KeptWords, a 0 and zeros), and the spare numbers as 0. A choice out of its range is written as its default, as the reader would take it; the
	// answer is how many were. The editor writes what its form holds, and its form may have been read from a hostile file
	inline int Write(const Settings &settings, unsigned char *body)
	{
		int heldToDefault = 0;

		memset(body, 0, kBodyBytes);
		PutNumber(body, 0, kVersion);

		for (int which = 0; which < kRows; which++)
		{
			const Row &row = RowOf(which);
			int value = settings.*row.field;

			if (!InRange(row, value))
			{
				value = row.byDefault;
				heldToDefault++;
			}

			if (row.kind == kPickByName)
			{
				const char *const words = KeptWords(row, value);
				size_t const length = strlen(words);

				memcpy(body + row.at, words, (length < (size_t)kNameBytes) ? length : (size_t)kNameBytes - 1);
			}
			else
			{
				PutNumber(body, row.at, value);
			}
		}

		return heldToDefault;
	}

	// What a reading found
	struct Reading
	{
		bool read;              // false: the record is left out whole, and the level plays as if it had none
		const char *why;        // why it was left out, in the log's words; "" when it was read
		int fellBack;           // how many choices were bad, or cut off by the record's end, and took their default
		const char *firstBad;   // the key of the first of them in the table, or ""
	};

	// READING, as hostile (Tao 3): the record's body, `bytes` long (its version first), into *settings. Every choice starts at its default.
	// The record is LEFT OUT WHOLE (read false, every choice its default) only when it is too short to hold its version, when its layout is 0,
	// or when its breaking number is newer than this game knows (avpx_data_rules.h, THE RECORDS' FUTURE). Otherwise each choice:
	//   - one newer than the record's layout (its row's since) isn't in it: its default, not counted (an older editor's record);
	//   - one the record's bytes end before, wholly or in part: its default, counted (the record was cut short);
	//   - a number outside its row's range, or a name that doesn't end in its field, has bytes after its end, or isn't one of its row's
	//     drawn words: not used. Its default, counted;
	//   - anything else is read.
	// A record longer than this layout's is a later layout's: the bytes past what this one knows are skipped. The spare numbers are not
	// read. Nothing is read outside body[0] to body[bytes - 1]
	inline Reading Read(const unsigned char *body, int bytes, Settings *settings)
	{
		Reading reading = { false, "", 0, "" };

		*settings = Defaults();

		if (!body || bytes < 4)
		{
			reading.why = "too short to hold its version";
			return reading;
		}

		uint32_t const version = (uint32_t)NumberAt(body, 0);
		int const layout = (int)(version & 0xFFFFu);

		if (layout == 0)
		{
			reading.why = "its layout is 0";
			return reading;
		}

		if ((version >> 16) > (uint32_t)kNewestBreaking)
		{
			reading.why = "its breaking number is newer than this AvPx knows";
			return reading;
		}

		reading.read = true;

		for (int which = 0; which < kRows; which++)
		{
			const Row &row = RowOf(which);

			if (row.since > layout)
			{
				continue;
			}

			bool good = false;
			int value = 0;

			if (row.at + BytesOf(row) <= bytes)
			{
				value = (row.kind == kPickByName) ? NamedIn(row, body + row.at) : (int)NumberAt(body, row.at);
				good = (row.kind == kPickByName) ? value >= 0 : InRange(row, value);
			}

			if (good)
			{
				settings->*row.field = value;
			}
			else
			{
				if (reading.fellBack == 0)
				{
					reading.firstBad = row.key;
				}

				reading.fellBack++;
			}
		}

		return reading;
	}

	// The same, for a body held as chars, as the game's AVPXDATA walk holds it
	inline Reading Read(const char *body, int bytes, Settings *settings)
	{
		return Read(reinterpret_cast<const unsigned char *>(body), bytes, settings);
	}

	// THE PRESETS (asked for 2026-12-06: "presets on known good configurations"). Each is a name and the choices it changes from the
	// defaults, a choice named by its key and a pick by name by its words, as the form shows them. Read by the editor only: its preset
	// pick fills the form with one (PresetSettings), and the level's record then holds the choices, never the preset's name. They are, in
	// order: the black hole by night, as its film of 2026-12-06 had it; the nine kinds of star under Earth's air, every other choice its
	// default (the films' day); the pulsar under the CSI-HFO2 lattice; and the other looks of the 2026-12-06 film of the compounds, in that
	// film's order, each with its own launch words (its run.txt). The label is off in all of them, as for any saved level.
	// sun_settings_test holds each to reading back unchanged through Write and Read.
	struct PresetChange
	{
		const char *key;      // the row's key; 0 ends the list
		int number;           // the number, for a row that holds one
		const char *words;    // or the words, for a pick by name
	};

	int const kMostPresetChanges = 8;

	struct Preset
	{
		const char *name;
		PresetChange changes[kMostPresetChanges];
	};

	int const kPresets = 40;

	inline const Preset &PresetOf(int which)
	{
		static const Preset presets[kPresets] =
		{
			// a black hole by night, a tenth of its light left: the sky black, the level's stars out, the disc drawn twelve times as bright
			// (black-hole/018, b83edc19, called perfect: -rendersunday=96 -renderair=0 -rendersuncolour=255237222 -rendersunshare=10
			// -renderhole: the human sun's colour, which a hole is always drawn in)
			{ "A BLACK HOLE AT NIGHT, UNDER EARTH'S AIR", { { "star", 0, "BLACK HOLE" }, { "share", 10, 0 }, { "day_seconds", 96, 0 } } },
			// each kind of star under Earth's air, every other choice its default
			{ "AN O STAR UNDER EARTH'S AIR", { { "star", 0, "O, THE HOTTEST, BLUE" } } },
			{ "A B STAR UNDER EARTH'S AIR", { { "star", 0, "B, BLUE-WHITE" } } },
			{ "AN A STAR UNDER EARTH'S AIR", { { "star", 0, "A, WHITE" } } },
			{ "AN F STAR UNDER EARTH'S AIR", { { "star", 0, "F, YELLOW-WHITE" } } },
			{ "OUR SUN UNDER EARTH'S AIR", { { "star", 0, "G, OUR SUN" } } },
			{ "A K STAR UNDER EARTH'S AIR", { { "star", 0, "K, ORANGE" } } },
			{ "A RED DWARF UNDER EARTH'S AIR", { { "star", 0, "M, A RED DWARF" } } },
			// also compounds-mix/025
			{ "A RED GIANT UNDER EARTH'S AIR", { { "star", 0, "A RED GIANT" } } },
			{ "A WHITE DWARF UNDER EARTH'S AIR", { { "star", 0, "A WHITE DWARF" } } },
			// the pulsar under the CSI-HFO2 lattice (compounds-mix/028)
			{ "A PULSAR AT 20, FULL BEAMS, UNDER THE CSI-HFO2 LATTICE", { { "star", 0, "PULSAR" }, { "pulsar_turns", 20, 0 }, { "jets", 1, 0 },
				{ "air", 0, "CSI-HFO2" } } },
			// the compounds' looks, in their film's order (compounds-mix/<name>)
			// 002-A-white-strontium-140
			{ "AN A STAR UNDER THE STRONTIUM LATTICE, 140", { { "star", 0, "A, WHITE" }, { "air", 0, "STRONTIUM" }, { "thickness", 140, 0 } } },
			// 003-our-sun-s2-flame-own
			{ "OUR SUN UNDER THE S2-FLAME LATTICE", { { "star", 0, "G, OUR SUN" }, { "air", 0, "S2-FLAME" } } },
			// 005-white-dwarf-indium-140
			{ "A WHITE DWARF UNDER THE INDIUM LATTICE, 140", { { "star", 0, "A WHITE DWARF" }, { "air", 0, "INDIUM" },
				{ "thickness", 140, 0 } } },
			// 016-pulsar-20-jets-2-ce-yag-own
			{ "A PULSAR AT 20, STEADY HALO, UNDER THE CE-YAG LATTICE", { { "star", 0, "PULSAR" }, { "pulsar_turns", 20, 0 },
				{ "jets", 2, 0 }, { "air", 0, "CE-YAG" } } },
			// 001-red-dwarf-copper-own
			{ "A RED DWARF UNDER THE COPPER LATTICE", { { "star", 0, "M, A RED DWARF" }, { "air", 0, "COPPER" } } },
			// 007-B-blue-white-c60-fullerene-own
			{ "A B STAR UNDER THE C60-FULLERENE LATTICE", { { "star", 0, "B, BLUE-WHITE" }, { "air", 0, "C60-FULLERENE" } } },
			// 017-our-sun-alo-trail-own
			{ "OUR SUN UNDER THE ALO-TRAIL LATTICE", { { "star", 0, "G, OUR SUN" }, { "air", 0, "ALO-TRAIL" } } },
			// 020-pulsar-60-jets-2-h-alpha-own
			{ "A PULSAR AT 60, STEADY HALO, UNDER THE H-ALPHA LATTICE", { { "star", 0, "PULSAR" }, { "pulsar_turns", 60, 0 },
				{ "jets", 2, 0 }, { "air", 0, "H-ALPHA" } } },
			// 010-O-blue-lithium-140
			{ "AN O STAR UNDER THE LITHIUM LATTICE, 140", { { "star", 0, "O, THE HOTTEST, BLUE" }, { "air", 0, "LITHIUM" },
				{ "thickness", 140, 0 } } },
			// 006-F-yellow-white-sral-eu-own
			{ "AN F STAR UNDER THE SRAL-EU LATTICE", { { "star", 0, "F, YELLOW-WHITE" }, { "air", 0, "SRAL-EU" } } },
			// 013-O-blue-potassium-140
			{ "AN O STAR UNDER THE POTASSIUM LATTICE, 140", { { "star", 0, "O, THE HOTTEST, BLUE" }, { "air", 0, "POTASSIUM" },
				{ "thickness", 140, 0 } } },
			// 008-pulsar-60-jets-1-barium-140
			{ "A PULSAR AT 60, FULL BEAMS, UNDER THE BARIUM LATTICE, 140", { { "star", 0, "PULSAR" }, { "pulsar_turns", 60, 0 },
				{ "jets", 1, 0 }, { "air", 0, "BARIUM" }, { "thickness", 140, 0 } } },
			// 011-red-giant-chlorophyll-own
			{ "A RED GIANT UNDER THE CHLOROPHYLL LATTICE", { { "star", 0, "A RED GIANT" }, { "air", 0, "CHLOROPHYLL" } } },
			// 009-K-orange-c2-swan-own
			{ "A K STAR UNDER THE C2-SWAN LATTICE", { { "star", 0, "K, ORANGE" }, { "air", 0, "C2-SWAN" } } },
			// 015-white-dwarf-ln-mof-own
			{ "A WHITE DWARF UNDER THE LN-MOF LATTICE", { { "star", 0, "A WHITE DWARF" }, { "air", 0, "LN-MOF" } } },
			// 012-pulsar-120-jets-1-ingan-ito-own
			{ "A PULSAR AT 120, FULL BEAMS, UNDER THE INGAN-ITO LATTICE", { { "star", 0, "PULSAR" }, { "pulsar_turns", 120, 0 },
				{ "jets", 1, 0 }, { "air", 0, "INGAN-ITO" } } },
			// 014-F-yellow-white-sodium-100
			{ "AN F STAR UNDER THE SODIUM LATTICE, 100", { { "star", 0, "F, YELLOW-WHITE" }, { "air", 0, "SODIUM" }, { "thickness", 100, 0 } } },
			// 021-B-blue-white-k-alum-cr-own
			{ "A B STAR UNDER THE K-ALUM-CR LATTICE", { { "star", 0, "B, BLUE-WHITE" }, { "air", 0, "K-ALUM-CR" } } },
			// 027-red-dwarf-zns-phosphor-own
			{ "A RED DWARF UNDER THE ZNS-PHOSPHOR LATTICE", { { "star", 0, "M, A RED DWARF" }, { "air", 0, "ZNS-PHOSPHOR" } } },
			// 031-pulsar-60-jets-1-its-own-lattice-100
			{ "A PULSAR AT 60, FULL BEAMS, UNDER ITS OWN LATTICE, 100", { { "star", 0, "PULSAR" }, { "pulsar_turns", 60, 0 },
				{ "jets", 1, 0 }, { "air", 0, SunSums::kShieldAir }, { "thickness", 100, 0 } } },
			// 019-red-dwarf-caesium-100
			{ "A RED DWARF UNDER THE CAESIUM LATTICE, 100", { { "star", 0, "M, A RED DWARF" }, { "air", 0, "CAESIUM" },
				{ "thickness", 100, 0 } } },
			// 018-A-white-o-airglow-own
			{ "AN A STAR UNDER THE O-AIRGLOW LATTICE", { { "star", 0, "A, WHITE" }, { "air", 0, "O-AIRGLOW" } } },
			// 004-pulsar-20-jets-1-cdse-qdot-own
			{ "A PULSAR AT 20, FULL BEAMS, UNDER THE CDSE-QDOT LATTICE", { { "star", 0, "PULSAR" }, { "pulsar_turns", 20, 0 },
				{ "jets", 1, 0 }, { "air", 0, "CDSE-QDOT" } } },
			// 023-B-blue-white-n2-aurora-own
			{ "A B STAR UNDER THE N2-AURORA LATTICE", { { "star", 0, "B, BLUE-WHITE" }, { "air", 0, "N2-AURORA" } } },
			// 029-A-white-ruby-own
			{ "AN A STAR UNDER THE RUBY LATTICE", { { "star", 0, "A, WHITE" }, { "air", 0, "RUBY" } } },
			// 022-K-orange-tio2-zno-own
			{ "A K STAR UNDER THE TIO2-ZNO LATTICE", { { "star", 0, "K, ORANGE" }, { "air", 0, "TIO2-ZNO" } } },
			// 024-pulsar-120-jets-2-borate-own
			{ "A PULSAR AT 120, STEADY HALO, UNDER THE BORATE LATTICE", { { "star", 0, "PULSAR" }, { "pulsar_turns", 120, 0 },
				{ "jets", 2, 0 }, { "air", 0, "BORATE" } } },
			// 030-F-yellow-white-calcium-100
			{ "AN F STAR UNDER THE CALCIUM LATTICE, 100", { { "star", 0, "F, YELLOW-WHITE" }, { "air", 0, "CALCIUM" },
				{ "thickness", 100, 0 } } },
			// 026-O-blue-han-purple-own
			{ "AN O STAR UNDER THE HAN-PURPLE LATTICE", { { "star", 0, "O, THE HOTTEST, BLUE" }, { "air", 0, "HAN-PURPLE" } } },
		};

		return presets[(which < 0 || which >= kPresets) ? 0 : which];
	}

	// A preset's name, as the form's pick shows it, or "" for a which that is no preset
	inline const char *PresetWords(int which)
	{
		return (which >= 0 && which < kPresets) ? PresetOf(which).name : "";
	}

	// Fills *settings with a preset: the defaults, then its changes. The answer is how many of its changes could not be made (a key that
	// is no row's, or a value its row doesn't take; the test holds every preset to 0), or -1 for a which that is no preset, which leaves
	// the defaults
	inline int PresetSettings(int which, Settings *settings)
	{
		*settings = Defaults();

		if (which < 0 || which >= kPresets)
		{
			return -1;
		}

		const Preset &preset = PresetOf(which);
		int notMade = 0;

		for (int change = 0; change < kMostPresetChanges && preset.changes[change].key; change++)
		{
			const PresetChange &one = preset.changes[change];
			int const rowNumber = RowByKey(one.key);
			bool good = false;
			int value = 0;

			if (rowNumber >= 0)
			{
				const Row &row = RowOf(rowNumber);

				value = (row.kind == kPickByName) ? ValueOfWords(row, one.words) : one.number;
				good = (row.kind == kPickByName) ? value >= 0 : InRange(row, value);
			}

			if (good)
			{
				settings->*RowOf(rowNumber).field = value;
			}
			else
			{
				notMade++;
			}
		}

		return notMade;
	}
}
