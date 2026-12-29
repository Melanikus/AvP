// water_taps.h: WATER SOURCES AND WATER DRAINS ("taps"), as plain sums. Written 2026-12-27 for the AvP port (the flood's proof of a source and a drain).
//
// WHY. The flood's water arrives only as rain, on every open cell at once, which makes a flow hard to follow: there is no one place the water comes from and no
// place it leaves by. A SOURCE pours a told number of litres a second onto the floor under it; a DRAIN takes water out, up to a told number of litres a second,
// while the water's surface stands above the drain's height. With one of each a run can fill a corridor from one end and watch it leave at the other.
//
// WHERE THIS SITS. The card steps the water (snow_card_draw.cpp; card_material.h). Each step, after the fall pass has moved the water and added the rain, a small
// pass of its own (snowCardTaps.psh) reads one more picture, a texel a cell: what a source adds there a second, what a drain takes there a second at most, and
// the drain's height. This file makes that picture's numbers from what was asked (AvPxWaterTaps_Lay), and holds the pass's own sum (AvPxTap_After) so a test
// runs it first (tests/water_taps_test.cpp): a line is changed here and held by its rows before it is changed in the shader.
//
// THE FIRST VERSION IS ASKED BY LAUNCH WORDS, for a developer's run (winmain.cpp reads them under -dev):
//   -renderwatersource=x,y,z,litres[,radius]   a round source at the world place (x, y, z), pouring that many litres a second; radius in mm, 500 when not said
//   -renderwaterdrain=x,y,z,litres[,radius]    a round drain at that place, taking at most that many litres a second; radius 1000 when not said
//   -renderwaternorain                         the water falls from no sky: only the sources bring it (the rain is still drawn falling)
// Several of one kind: the same word's values with a ';' between two, AvPxWaterTaps::kMostAsked at most.
// A LEVEL'S OWN TAPS are its AVPXTAPS items (water_tap_record.h), read at the load (projload.cpp) and made Asks here (FromTap): they add to the launch words'
// (AllAsked), and kMostAsked stays the launch words' own limit (the record has its own: 64 sources and 64 drains).
//
// UNITS: the game's own. A world unit is 1 mm, and y grows DOWN: a place 300 mm above a floor has a y 300 SMALLER than the floor's. One litre over one square
// metre is 1 mm of depth, so a source of L litres a second landing on n cells of 1 m adds L / n mm a second to each.
//
// WHICH CELLS, AND WHICH SHEET. The water lies on sheets (water_tall.h: the ground under the sky, the ground under a cover, a sheet a floor). A tap's cells are
// the map's cells whose middle lies within its radius, and always the cell its own place is in. In each of those cells its ground is the FIRST GROUND AT OR
// UNDER THE TAP'S HEIGHT, chosen from the map's own sheets (never by a new line cast against the level: a cast can meet a floor the map has no cell for). A
// ground up to kTapAboveSlack above the tap still counts, so a tap set a hair under a floor's level finds that floor. THE BACK OF A CEILING IS PASSED OVER: what
// reaches one drains away (card_material.h), so a source goes on to the next ground under it. A cell with no such ground takes nothing, and is counted.
//
// THE DRAIN'S RULE, in y-down words. A drain at height drainY over a ground at groundY leaves groundY - drainY mm of water standing (nothing when the drain is
// at or under the ground). Water above that is taken, at most the drain's rate times the step. It never takes a cell under what it leaves, and never under 0.
// The rate is shared over the drain's cells, so each cell has its own most: a drain that is half dry takes less than its rate.
//
// HOSTILE NUMBERS (Tao 3). A launch word is typed by a person and a record will be read from a file: every number is checked before it is used. A value that
// is no number, a place past kTapMostPlace, a rate outside 0 to kTapMostLitres or a radius outside kTapLeastRadius to kTapMostRadius refuses that tap whole,
// with the reason. What a cell is sent is held to kTapMostMmASecond, so no cell is asked to rise faster than a metre a step of a sixtieth of a second.

#ifndef WATER_TAPS_H
#define WATER_TAPS_H

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "real_numbers.h"   // IsRealNumberFrom: a number told to be a real one by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)
#include "water_tap_record.h"   // a level's own taps, as its file keeps them (FromTap makes them Asks)
#include "water_under_cover.h"  // AvPxUnderCover_SheetOfAPlace: the one rule of the sheet of a place, which a tap's landing asks

namespace AvPxWaterTaps
{
	enum Kind { kSource = 1, kDrain = 2 };

	int const kMostAsked = 8;                    // taps of one kind a run may ask by launch words
	double const kTapMostPlace = 10000000.0;     // mm: 10 km either way, past any level
	double const kTapMostLitres = 100000.0;      // litres a second
	double const kTapLeastRadius = 50.0, kTapMostRadius = 100000.0;   // mm
	double const kSourceRadius = 500.0, kDrainRadius = 1000.0;        // mm, when a word gives none
	double const kTapAboveSlack = 100.0;         // mm: a ground this far above a tap's height is still the tap's
	double const kTapMostMmASecond = 60000.0;    // mm a second one cell is sent at most: a metre a step of a sixtieth of a second
	double const kTapMostReach = 200000.0;       // mm: how far along a turned source's axis its landing is looked for (a fall of 200 m at most, as a column is drawn)
	double const kTapLeastDown = 0.05234;        // a turned source's axis pointing less than 3 degrees below level (or up) falls straight down from its mouth
	double const kTapLeastStep = 50.0;           // mm: the shortest step along that axis (a quarter cell otherwise), so a map of fine cells is never walked in millions

	enum Shape { kRound = 1, kFourSided = 2 };   // the same numbers as the record's (water_tap_record.h kCircle, kRectangle)

	struct Ask
	{
		int kind = kSource;
		double x = 0.0, y = 0.0, z = 0.0;   // world mm, y down
		double litres = 0.0;                // a second: poured (a source), taken at most (a drain)
		double radius = 0.0;                // mm: a round tap's (a launch word's taps are all round)
		int shape = kRound;
		double halfX = 0.0, halfZ = 0.0;    // mm: a four-sided tap's half sizes, along its own x and z
		double turn[4] = { 0.0, 0.0, 0.0, 1.0 };   // a source's turn, x, y, z, w, 1 long (unturned: it lies flat and pours down); a drain's is always unturned
		int id = 0;                         // the level's record's id; 0 for a launch word's
	};

	// What a run asked by launch words (winmain.cpp puts them here once, before the first level loads)
	inline std::vector<Ask> &Asked()
	{
		static std::vector<Ask> asked;
		return asked;
	}

	// Whether the water falls from no sky this run (-renderwaternorain): the build-up then feeds the card no rain
	inline bool &NoRain()
	{
		static bool none = false;
		return none;
	}

	// whether a number is a real one within most either way (told by its bits first: real_numbers.h)
	inline bool Within(double v, double most)
	{
		return IsRealNumberFrom(v, -most, most);
	}

	// What the level's own records asked (projload.cpp puts them here at the load, after every record is read, and the level's end clears them)
	inline std::vector<Ask> &LevelAsked()
	{
		static std::vector<Ask> asked;
		return asked;
	}

	// Every tap the flood lays: the launch words' first, then the level's own
	inline std::vector<Ask> AllAsked()
	{
		std::vector<Ask> all = Asked();

		all.insert(all.end(), LevelAsked().begin(), LevelAsked().end());
		return all;
	}

	// A LEVEL'S TAP AS THE FLOOD TAKES IT: its record (read by water_tap_record.h's Read, which held every field) at the level's scale, inside the level's box.
	//   scale: the level's, 1/16 to 16 as the loader holds it; least, most: the level's box in world mm (its real modules' boxes together), y down.
	// False, with the reason in the log's words and *ask left as it was, when its place at the scale is past kTapMostPlace or outside the level's box, a size at
	// the scale is outside kTapLeastRadius to kTapMostRadius, or the scale is not 1/16 to 16. Nothing is held to a bound: a tap moved or shrunk is not the one made
	inline bool FromTap(WaterTapRecord::Tap const &tap, double scale, double const least[3], double const most[3], Ask *ask, std::string *why)
	{
		std::string unused;
		std::string &said = why ? *why : unused;

		if (!ask || !least || !most)
		{
			said = "nothing to make it into";
			return false;
		}

		std::string const bad = WaterTapRecord::WhyNot(tap);

		if (!bad.empty())
		{
			said = bad;
			return false;
		}

		if (!IsRealNumberFrom(scale, 1.0 / 16.0, 16.0))
		{
			said = "the level's scale is not 1/16 to 16";
			return false;
		}

		Ask made;
		double place[3] = { 0.0, 0.0, 0.0 };

		for (int i = 0; i < 3; i++)
		{
			place[i] = (double)tap.place[i] * scale;

			if (!Within(place[i], kTapMostPlace))
			{
				said = std::string("its ") + "xyz"[i] + " at the level's scale is past 10 km from the world's middle";
				return false;
			}

			if (!IsRealNumberFrom(least[i], -kTapMostPlace * 2.0, kTapMostPlace * 2.0) || !IsRealNumberFrom(most[i], least[i], kTapMostPlace * 2.0)
				|| place[i] < least[i] || place[i] > most[i])
			{
				said = std::string("its place is outside the level's box (its ") + "xyz"[i] + " at the level's scale is " + std::to_string((long long)place[i]) + ")";
				return false;
			}
		}

		double const across = (double)tap.across * scale, along = (double)tap.along * scale;
		bool const round = tap.shape == WaterTapRecord::kCircle;

		if (!IsRealNumberFrom(across, kTapLeastRadius, kTapMostRadius) || (!round && !IsRealNumberFrom(along, kTapLeastRadius, kTapMostRadius)))
		{
			said = std::string("its ") + (round ? "radius" : "size") + " at the level's scale is not 50 mm to 100 m";
			return false;
		}

		made.kind = tap.kind == WaterTapRecord::kDrain ? kDrain : kSource;
		made.x = place[0];
		made.y = place[1];
		made.z = place[2];
		made.litres = (double)tap.flow / 1000.0;
		made.shape = round ? kRound : kFourSided;
		made.radius = round ? across : 0.0;
		made.halfX = round ? 0.0 : across;
		made.halfZ = round ? 0.0 : along;
		WaterTapRecord::TurnOneLong(tap, made.turn);
		made.id = tap.id;
		*ask = made;
		said.clear();
		return true;
	}

	// ONE TAP'S VALUES, "x,y,z,litres" or "x,y,z,litres,radius", read from text up to the first ';', space, tab or the text's end. Every number must be a whole
	// plain decimal the text holds in full (digits, one '-' in front, one '.'), at most 15 letters long. False, with the reason, when the text is anything else
	// or a number is out of its range; *read is then left as it was. *used gets the letters taken, the ';' after them not counted
	inline bool ReadOne(char const *text, int kind, Ask *read, size_t *used, std::string *why)
	{
		double numbers[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
		int count = 0;
		size_t at = 0;

		if (!text || !read || !used || !why)
		{
			return false;
		}

		for (;;)
		{
			char digits[16];
			size_t length = 0;
			bool dot = false, anyDigit = false;

			if (count >= 5)
			{
				*why = "more than five numbers";
				return false;
			}

			while (text[at] != '\0' && text[at] != ',' && text[at] != ';' && text[at] != ' ' && text[at] != '\t')
			{
				char const letter = text[at];
				bool const digit = letter >= '0' && letter <= '9';

				if (length >= sizeof(digits) - 1 || !(digit || (letter == '-' && length == 0) || (letter == '.' && !dot)))
				{
					*why = "a number is not a plain decimal of at most 15 letters";
					return false;
				}

				dot = dot || letter == '.';
				anyDigit = anyDigit || digit;
				digits[length++] = letter;
				at++;
			}

			if (!anyDigit)
			{
				*why = "a number is missing";
				return false;
			}

			digits[length] = '\0';
			numbers[count++] = strtod(digits, nullptr);

			if (text[at] != ',')
			{
				break;
			}

			at++;
		}

		if (count < 4)
		{
			*why = "it takes x,y,z,litres and may take a radius after them";
			return false;
		}

		double const radius = count == 5 ? numbers[4] : (kind == kDrain ? kDrainRadius : kSourceRadius);

		if (!Within(numbers[0], kTapMostPlace) || !Within(numbers[1], kTapMostPlace) || !Within(numbers[2], kTapMostPlace))
		{
			*why = "its place is past 10 km from the world's middle";
			return false;
		}

		if (!IsRealNumberFrom(numbers[3], 0.0, kTapMostLitres))
		{
			*why = "its litres a second are not 0 to 100000";
			return false;
		}

		if (!IsRealNumberFrom(radius, kTapLeastRadius, kTapMostRadius))
		{
			*why = "its radius is not 50 mm to 100 m";
			return false;
		}

		read->kind = kind;
		read->x = numbers[0];
		read->y = numbers[1];
		read->z = numbers[2];
		read->litres = numbers[3];
		read->radius = radius;
		*used = at;
		return true;
	}

	// A WORD'S WHOLE VALUE: one tap, or several with a ';' between two. Each good one is added to *asked, up to kMostAsked of this kind in all; *lines gets a
	// line for each tap taken and for each refused (with the reason), in words for the log. Nothing is added past the cap, and the line says so
	inline void ReadWord(char const *text, int kind, std::vector<Ask> *asked, std::vector<std::string> *lines)
	{
		char const *const name = kind == kDrain ? "water drain" : "water source";
		char const *const word = kind == kDrain ? "-renderwaterdrain=" : "-renderwatersource=";

		if (!text || !asked || !lines)
		{
			return;
		}

		for (int guard = 0; guard < 64; guard++)
		{
			Ask one;
			size_t used = 0;
			std::string why;
			int ofKind = 0;

			for (Ask const &a : *asked)
			{
				ofKind += a.kind == kind ? 1 : 0;
			}

			if (!ReadOne(text, kind, &one, &used, &why))
			{
				lines->push_back(std::string(name) + ": " + word + " takes x,y,z,litres[,radius] in the world's mm and litres a second: " + why + ", so that one is left out");
				return;   // (what follows a value that could not be read is not guessed at)
			}

			if (ofKind >= kMostAsked)
			{
				lines->push_back(std::string(name) + ": more than " + std::to_string(kMostAsked) + " asked, so the rest are left out");
				return;
			}

			asked->push_back(one);
			lines->push_back(std::string(name) + ": asked at " + std::to_string((long long)one.x) + ", " + std::to_string((long long)one.y) + ", " + std::to_string((long long)one.z) + " (y grows down), "
				+ std::to_string(one.litres) + " litres a second" + (kind == kDrain ? " at most" : "") + ", radius " + std::to_string((long long)one.radius) + " mm");

			if (text[used] != ';')
			{
				return;
			}

			text += used + 1;
		}
	}

	// THE PASS'S OWN SUM (snowCardTaps.psh holds it line for line): a cell's water after the taps, from its water after the step's fall.
	//   water: mm standing after the fall; groundY: the cell's ground (y down); most: the most the cell holds, mm; pours: mm a second a source adds;
	//   takes: mm a second a drain takes at most; drainY: the drain's height (y down); drains: whether a drain is here; seconds: the step's length.
	// FIRST THE SOURCE, THEN THE DRAIN, both from the water as it stands after the step's moves and its rain (never from the water before the step: the flux has
	// already sent part of that away). A number that is no number pours or takes nothing
	inline double After(double water, double groundY, double most, double pours, double takes, double drainY, bool drains, double seconds)
	{
		double const kPast = 1.0e30;   // (the shader's own: past any number a picture holds)
		double const top = IsRealNumberFrom(most, 0.0, kPast) ? most : 0.0;
		double const had = IsRealNumberFrom(water, 0.0, kPast) ? std::min(water, top) : 0.0;
		double const in = IsRealNumberFrom(pours, 0.0, kPast) ? std::min(pours, kTapMostMmASecond) : 0.0;
		double const out = IsRealNumberFrom(takes, 0.0, kPast) ? std::min(takes, kTapMostMmASecond) : 0.0;
		double const step = IsRealNumberFrom(seconds, 0.0, 1.0) ? seconds : 0.0;
		double const poured = std::min(had + in * step, top);
		double const over = groundY - drainY;   // mm of water the drain leaves standing, when it is over the ground (y grows down)
		double const leaves = (drains && IsRealNumberFrom(over, 0.0, kPast)) ? over : 0.0;
		double const taken = drains ? std::min(out * step, std::max(poured - leaves, 0.0)) : 0.0;

		return poured - taken;
	}

	// What laying the taps found, for the log: for each tap asked, the cells it has and what each is sent
	struct Laid
	{
		int cells = 0;               // the map's cells the tap pours onto or drains
		int noGround = 0;            // cells under its shape with no ground at or under its height (they take nothing)
		std::vector<size_t> dry;     // those cells, each once (the map's cell: z x cellsX + x), so the start can say what lies under them; a slanted tap whose water meets no ground
		                             // at all counts one in noGround and names no cell here
		double mmASecond = 0.0;      // what each of its cells is sent, mm a second
		bool held = false;           // the rate was held to kTapMostMmASecond for a cell
		bool hasFoot = false;        // it has a floor: footY is one
		double footY = 0.0;          // the floor it lands on (y down): the ground of the cell its own place is in when that cell has one, else the lowest of its cells' grounds
		int footSheet = -1;          // the sheet that floor is a ground of (the sheets handed in: 0 the first); -1 with no foot. A piece drawn on the tap's water (its rings, its sink) reads that sheet's rows
		double footX = 0.0, footZ = 0.0;   // where on that floor its water lands (world mm)
		std::vector<size_t> places;  // the cells it pours onto or drains, the very list the picture is made from (a place: sheet x cells + cell), so a measure of the taps counts the cells the pass does
	};

	// WHAT LAYING THE TAPS FOUND, KEPT for the developer's measure (water_flow_tell.h AvPxFlow_TapLines): the taps asked and what Lay made of each, as the card was made with them. Made at the level's
	// start where Lay is called, emptied with the card's lists; nothing here is read by the game itself
	struct Kept
	{
		std::vector<Ask> asked;
		std::vector<Laid> laid;
	};

	inline Kept &LaidNow()
	{
		static Kept kept;
		return kept;
	}

	// A SOURCE'S TURN AS ITS OWN AXES: axes[i] is the tap's own x, y or z in the world (y down), from the turn's four fractions x, y, z, w, made 1 long. False when
	// they are no turn: a part that is no real number from -2 to 2, or squares that do not add to 1 give or take 2% (the record's own rule, water_tap_record.h).
	// The turn means what a placed object's does: the game turns an object by the matrix of (-x, -y, -z, w) (object_setup.cpp) and turns a point by that
	// matrix's transpose (RotateVector, maths.cpp), which together are the matrix of (x, y, z, w) below
	inline bool TurnAxes(double const turn[4], double axes[3][3])
	{
		double squares = 0.0;

		for (int i = 0; i < 4; i++)
		{
			if (!IsRealNumberFrom(turn[i], -2.0, 2.0))
			{
				return false;
			}

			squares += turn[i] * turn[i];
		}

		if (squares < 0.98 || squares > 1.02)
		{
			return false;
		}

		double const n = sqrt(squares), x = turn[0] / n, y = turn[1] / n, z = turn[2] / n, w = turn[3] / n;

		// the turn's own x, y and z (the columns of its matrix)
		axes[0][0] = 1.0 - 2.0 * (y * y + z * z);
		axes[0][1] = 2.0 * (x * y + z * w);
		axes[0][2] = 2.0 * (x * z - y * w);
		axes[1][0] = 2.0 * (x * y - z * w);
		axes[1][1] = 1.0 - 2.0 * (x * x + z * z);
		axes[1][2] = 2.0 * (y * z + x * w);
		axes[2][0] = 2.0 * (x * z + y * w);
		axes[2][1] = 2.0 * (y * z - x * w);
		axes[2][2] = 1.0 - 2.0 * (x * x + y * y);
		return true;
	}

	// THE FIRST GROUND AT OR UNDER A HEIGHT in one cell of the map's sheets (y down): the one rule of the sheet of a place (water_under_cover.h AvPxUnderCover_SheetOfAPlace),
	// asked with the taps' own slack and choices: a ground up to kTapAboveSlack over the height is still the tap's (its water arrives from above), a height under every
	// ground lands on none, and the back of a ceiling is passed over (what reaches one drains away, card_material.h). The cell's grounds are read from the card's own lists,
	// the very floors its water lies on (their heights with the water's unevenness of a few mm, under the slack): a ground is one on its sheet, a real number within the
	// taps' reach, with a share that is a real number (-1: a ceiling's back). False when the cell has none
	inline bool GroundAtOrUnder(std::vector<std::vector<float> > const &sheets, size_t cell, double height, int *sheet, double *y)
	{
		AvPxCellFloors floors;
		AvPxPlaceAsk ask;

		floors.sheets = (int)(sheets.size() < (size_t)kAvPxUnderCoverMostSheets ? sheets.size() : (size_t)kAvPxUnderCoverMostSheets);

		for (int s = 0; s < floors.sheets; s++)
		{
			float const *const info = &sheets[(size_t)s][cell * 4u];
			bool const ground = IsRealNumberFrom(info[0], 0.5f, 1.5f) && IsRealNumberFrom(info[1], -1.5f, 1.5f) && Within((double)info[3], kTapMostPlace * 2.0);

			floors.y[s] = ground ? info[3] : kAvPxUnderCoverNoFloor;
			floors.back[s] = ground && !IsRealNumberFrom(info[1], -0.5f, 1.5f);   // (a share under -0.5, as the -1 of a ceiling's back: the split the taps always made; -0.5 itself is a ground)
		}

		ask.slack = kTapAboveSlack;
		ask.underAllTakesLowest = false;
		ask.backsCount = false;

		int const found = AvPxUnderCover_SheetOfAPlace(floors, height, ask);

		*sheet = found;
		*y = found >= 0 ? (double)floors.y[found] : 0.0;
		return found >= 0;
	}

	// THE TAPS' PICTURE, A LIST A SHEET as the card's cells are (four numbers a cell: mm a second a source adds; mm a second a drain takes at most; the drain's
	// height, y down; 1 where a drain is, else 0), made from the map's own sheets.
	//   cellsX, cellsZ, originX, originZ, cellSize: the map (world mm; cell (x, z) is [z * cellsX + x]);
	//   sheets: the card's cells, a list a sheet, four numbers a cell: whether it has a ground there (over a half), its share of the rain (-1: the back of a
	//   ceiling), the most it holds, its ground's y.
	// Two sources on one cell add up; two drains on one cell add their rates and keep the LOWER height (the larger y): the one that leaves less.
	// A TAP'S CELLS (its footprint): a round tap's, the cells whose middle lies within its radius; a four-sided one's, those whose middle lies within its half sizes
	// along its own x and z, as its turn lays them on the ground (turned about y only; a drain is never turned); and always the cell its water lands in.
	// WHERE A SOURCE'S WATER LANDS: under its place, unless its turn points its axis (its own +y, the way its water leaves the mouth) away from straight down; then
	// where that axis first meets a ground of the map's sheets (the turn picks the landing; the water is given no push sideways), and the footprint is laid round that
	// point, each cell taking the first ground at or under the height the water arrives at. An axis less than 3 degrees below level, or pointing up (a mouth in a
	// wall), falls straight down. One that leaves the map, or runs kTapMostReach, before it meets a ground pours nothing (counted as a place with no ground).
	// False, with nothing made, when the map's numbers or a list's size are not a map's (sizes that would not fit a 32-bit count included)
	inline bool Lay(int cellsX, int cellsZ, double originX, double originZ, double cellSize, std::vector<std::vector<float> > const &sheets, std::vector<Ask> const &asked,
		std::vector<std::vector<float> > *taps, std::vector<Laid> *laid)
	{
		if (!taps || !laid || cellsX < 1 || cellsZ < 1 || cellsX > 4096 || cellsZ > 4096 || !IsRealNumberFrom(cellSize, 1.0, 100000.0) || sheets.empty() || sheets.size() > 8u
			|| !Within(originX, kTapMostPlace * 2.0) || !Within(originZ, kTapMostPlace * 2.0))
		{
			return false;
		}

		size_t const cells = (size_t)cellsX * (size_t)cellsZ;

		for (std::vector<float> const &sheet : sheets)
		{
			if (sheet.size() != cells * 4u)
			{
				return false;
			}
		}

		taps->assign(sheets.size(), std::vector<float>(cells * 4u, 0.0f));
		laid->assign(asked.size(), Laid());

		for (size_t t = 0; t < asked.size(); t++)
		{
			Ask const &tap = asked[t];
			Laid &told = (*laid)[t];

			bool const round = tap.shape == kRound;

			if ((tap.kind != kSource && tap.kind != kDrain) || (!round && tap.shape != kFourSided) || !Within(tap.x, kTapMostPlace) || !Within(tap.y, kTapMostPlace)
				|| !Within(tap.z, kTapMostPlace) || !IsRealNumberFrom(tap.litres, 0.0, kTapMostLitres)
				|| (round && !IsRealNumberFrom(tap.radius, kTapLeastRadius, kTapMostRadius))
				|| (!round && (!IsRealNumberFrom(tap.halfX, kTapLeastRadius, kTapMostRadius) || !IsRealNumberFrom(tap.halfZ, kTapLeastRadius, kTapMostRadius))))
			{
				continue;   // (a tap that was not read by ReadOne or FromTap is no tap)
			}

			// its own axes: a source's from its turn (one that is no turn is no tap), a drain's the world's
			double axes[3][3] = { { 1.0, 0.0, 0.0 }, { 0.0, 1.0, 0.0 }, { 0.0, 0.0, 1.0 } };

			if (tap.kind == kSource && !TurnAxes(tap.turn, axes))
			{
				continue;
			}

			// its own x laid flat on the ground (its own z laid flat, a quarter turned, when its own x stands upright); its own z on the ground is a quarter turn from it
			double alongX = axes[0][0], alongZ = axes[0][2];

			if (alongX * alongX + alongZ * alongZ < 1.0e-6)
			{
				alongX = axes[2][2];
				alongZ = -axes[2][0];
			}

			double const flat = sqrt(alongX * alongX + alongZ * alongZ);

			alongX /= flat;
			alongZ /= flat;

			// where its water lands, and the height it arrives at there: under its place at its own height, or along its turned axis
			double landX = tap.x, landZ = tap.z, height = tap.y;
			double const down = axes[1][1];

			if (tap.kind == kSource && down < 1.0 - 1.0e-9 && down >= kTapLeastDown)
			{
				// stepped a quarter cell at a time (the build-up's cells are 1 m or more, kAvPxBuildUpCell doubled to fit, so a step is 250 mm or more; on a finer map
				// the step is held to kTapLeastStep, and a step may then pass over a cell it never tests), each step testing the cells of both its ends
				double const step = std::max(cellSize / 4.0, kTapLeastStep);
				long long const steps = (long long)ceil(kTapMostReach / step);
				double previous = tap.y - kTapAboveSlack;   // the axis's height a step before (a ground a hair over the mouth still counts)
				bool met = false;
				double metY = 0.0;

				for (long long k = 1; k <= steps && !met; k++)
				{
					double const qy = tap.y + axes[1][1] * step * (double)k;
					bool endOnMap = false;
					long long tested = -1;

					for (int end = 0; end < 2; end++)
					{
						double const along = step * (double)(k - 1 + end);
						double const cx = floor((tap.x + axes[1][0] * along - originX) / cellSize), cz = floor((tap.z + axes[1][2] * along - originZ) / cellSize);

						if (!(cx >= 0.0 && cz >= 0.0 && cx < (double)cellsX && cz < (double)cellsZ))
						{
							continue;   // (off the map: no ground of its is there)
						}

						endOnMap = endOnMap || end == 1;

						long long const cell = (long long)cz * (long long)cellsX + (long long)cx;

						if (cell == tested)
						{
							continue;   // (both ends in one cell)
						}

						tested = cell;

						// a ground the axis crossed in this step: over it a step before, at or under it now; the first it meets is the highest such (the smallest y)
						for (size_t s = 0; s < sheets.size(); s++)
						{
							float const *const info = &sheets[s][(size_t)cell * 4u];
							double const ground = (double)info[3];

							if (IsRealNumberFrom(info[0], 0.5f, 1.5f) && IsRealNumberFrom(info[1], -0.5f, 1.5f) && Within(ground, kTapMostPlace * 2.0) && ground > previous && ground <= qy
								&& (!met || ground < metY))
							{
								met = true;
								metY = ground;
							}
						}
					}

					previous = qy;

					if (!endOnMap)
					{
						break;   // the step ends off the map: nothing further along is on it
					}
				}

				if (!met)
				{
					told.noGround++;   // its water meets no ground of the map: it pours nothing
					continue;
				}

				double const reachMet = (metY - tap.y) / down;   // along the axis to where it meets that ground exactly

				landX = tap.x + axes[1][0] * reachMet;
				landZ = tap.z + axes[1][2] * reachMet;
				height = metY;
			}

			// the cells of its footprint laid round where its water lands, and the cell that is in; and in each, the sheet of the first ground at or under the height
			// its water arrives at
			std::vector<size_t> places;   // sheet x cells + cell
			bool ownFound = false;        // the cell its water lands in has a ground
			double const ownX = floor((landX - originX) / cellSize), ownZ = floor((landZ - originZ) / cellSize);
			double const widest = round ? tap.radius : sqrt(tap.halfX * tap.halfX + tap.halfZ * tap.halfZ);
			double const reach = ceil(widest / cellSize) + 1.0;
			long long const x0 = (long long)std::max(ownX - reach, 0.0), x1 = (long long)std::min(ownX + reach, (double)(cellsX - 1));
			long long const z0 = (long long)std::max(ownZ - reach, 0.0), z1 = (long long)std::min(ownZ + reach, (double)(cellsZ - 1));

			for (long long z = z0; z <= z1; z++)
			{
				for (long long x = x0; x <= x1; x++)
				{
					double const midX = originX + ((double)x + 0.5) * cellSize - landX, midZ = originZ + ((double)z + 0.5) * cellSize - landZ;
					bool const own = (double)x == ownX && (double)z == ownZ;
					double const u = midX * alongX + midZ * alongZ, v = -midX * alongZ + midZ * alongX;   // along its own x and z, on the ground
					bool const inside = round ? midX * midX + midZ * midZ <= tap.radius * tap.radius : fabs(u) <= tap.halfX && fabs(v) <= tap.halfZ;

					if (!own && !inside)
					{
						continue;
					}

					size_t const cell = (size_t)z * (size_t)cellsX + (size_t)x;
					int best = -1;
					double bestY = 0.0;

					GroundAtOrUnder(sheets, cell, height, &best, &bestY);

					if (best < 0)
					{
						told.noGround++;
						told.dry.push_back(cell);   // (each cell of the footprint is looked at once: x and z each go once over their range)
						continue;
					}

					places.push_back((size_t)best * cells + cell);

					// the floor it lands on: its own cell's ground, or, with none there, the lowest ground of the others (the larger y); where on it: where its water lands
					if (own || (!ownFound && (!told.hasFoot || bestY > told.footY)))
					{
						told.footY = bestY;
						told.footSheet = best;
						told.footX = landX;
						told.footZ = landZ;
						told.hasFoot = true;
						ownFound = ownFound || own;
					}
				}
			}

			told.cells = (int)places.size();
			told.places = places;

			if (places.empty())
			{
				continue;
			}

			// litres a second over n cells of cellSize mm a side: a litre is a million cubic mm
			double const asked1 = tap.litres * 1000000.0 / ((double)places.size() * cellSize * cellSize);
			double const each = std::min(asked1, kTapMostMmASecond);

			told.mmASecond = each;
			told.held = asked1 > kTapMostMmASecond;

			for (size_t const place : places)
			{
				float *const numbers = &(*taps)[place / cells][(place % cells) * 4u];

				if (tap.kind == kSource)
				{
					numbers[0] = (float)std::min((double)numbers[0] + each, kTapMostMmASecond);
				}
				else
				{
					numbers[1] = (float)std::min((double)numbers[1] + each, kTapMostMmASecond);
					numbers[2] = numbers[3] > 0.5f ? std::max(numbers[2], (float)tap.y) : (float)tap.y;
					numbers[3] = 1.0f;
				}
			}
		}

		return true;
	}

	// whether a laid picture holds any tap at all (a level with none sends no picture and draws no pass)
	inline bool Any(std::vector<std::vector<float> > const &taps)
	{
		for (std::vector<float> const &sheet : taps)
		{
			for (size_t i = 0; i + 3u < sheet.size(); i += 4u)
			{
				if (IsRealNumberFrom(sheet[i], 1.0e-12f, 1.0e30f) || IsRealNumberFrom(sheet[i + 3u], 0.5f, 1.5f))
				{
					return true;
				}
			}
		}

		return false;
	}
}

#endif
