// star_system.h: A STAR SYSTEM IN THE LEVEL FILE. Its record, AVPXSYST, read as hostile bytes (Tao 3), its writer, and the sums that put
// each of its bodies on the map's sky. Written 2026-12-08 for the AvP port (asked for 2026-12-06: "a small star system simulation with
// multiple planets, moons and even a binary stars", "a school science fair" model, not an N-body one).
//
// The game takes from it where its suns and the other bodies stand on the sky (sun_light.cpp, THE STAR SYSTEM). The record's reader and
// the sums are tried in tests/star_system_test.cpp: the reader on hostile bytes, the sums on known answers.
//
// THE MODEL: a mobile of balls on wires, never gravity. Every body goes round its parent (a body listed before it, or the system's middle)
// on an ellipse with its parent at one of its two focus points, faster when nearer and slower when farther, so that the line from its
// parent sweeps equal areas in equal times (Kepler's first two laws, real; a circle is the ellipse whose closest and farthest points are
// one). Each orbit keeps its shape and its lean for ever: no body pulls on another, so nothing drifts, as it would in a real system over
// many turns. How long a turn takes is the map maker's pick: the record holds no masses, so nothing works it out from them. What follows
// from the orbits is real: where each body stands on the sky of the map, how wide it looks, which side of it its star lights.
// Every number of a system (sizes, distances, how long a turn takes) is the map maker's pick.
//
// Plain C++ with nothing of the renderer and no game state, so a unit test and the level editor both build it (tests/star_system_test.cpp).
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>

namespace StarSystem
{
	// THE RECORD'S LAYOUT. Its body, after the 12-byte heading every AVPXDATA record has (its 8 letters, kRecordName, and its size), is a
	// header and then each body's numbers, one body after another. Every number is 4 bytes, little-endian, a whole number with its sign;
	// a name is kNameBytes: its letters, a 0, then zeros to the end. So no float is in the record, and no "not a number" can reach the game.
	// THE VERSION (avpx_data_rules.h, THE RECORDS' FUTURE): the layout in its low 16 bits, 4 for this one, and the breaking number in its
	// high 16, 0. A later layout only adds at the end of the header and at the end of each body (the spare numbers first). The header says
	// how long it is and how long each body is, so this reader steps over what a later layout added, and reads what it knows. It reads
	// layout 6 and every later one, never an older one: a record of layout 1 to 5 is updated to layout 6 first (Update, below the writer). LAYOUT 3
	// (2026-12-08) added the black hole and the pulsar as kinds, and four numbers to a body. LAYOUT 4 (2026-12-14) added a body's tidal lock: a
	// planet or a moon that always shows its parent the same face. LAYOUT 5 (2026-12-14) added a body's magnetic field: on or off, and how strong.
	// LAYOUT 6 (2026-12-14) added a planet's or a moon's cloud strength: how bright the sky's clouds are seen from it.
	// LAYOUT 7 (2026-12-30) added a planet's ring (A PLANET'S RING, below), and is written only for a system that has one: a system with none is written
	// as layout 6, byte for byte as before, and this reader takes both. An older AvPx steps over the ring's bytes and draws none
	char const kRecordName[] = "AVPXSYST";
	int const kLayout = 6;                       // the oldest layout read, and the one written for a system with no ring
	int const kRingLayout = 7;                   // written for a system with a ring
	int const kNewestBreaking = 0;
	int const kVersion = kLayout;                // breaking number 0
	int const kNameBytes = 32;

	// The header, in bytes from the body's start
	int const kNameAt = 4;               // the system's name
	int const kSystemVersionAt = 36;     // the system's own version: the editor raises it at every change of a body
	int const kHeaderBytesAt = 40;       // how long this header is, in bytes
	int const kBodyBytesAt = 44;         // how long each body is, in bytes
	int const kCountAt = 48;             // how many bodies
	int const kStandsOnAt = 52;          // which body the map stands on, from 0: a planet or a moon
	int const kLatitudeAt = 56;          // where on it, in hundredths of a degree: -9000 (its south pole) to 9000 (its north pole)
	int const kLongitudeAt = 60;         // and round it, 0 to 35999
	int const kStartAt = 64;             // the system's clock as a new game starts, in hundredths of a system hour
	int const kPaceAt = 68;              // how many real milliseconds one system hour lasts
	int const kHeaderSpareAt = 72;
	int const kHeaderSpareInts = 4;
	int const kHeaderBytes = kHeaderSpareAt + 4 * kHeaderSpareInts;   // 88

	// Each body, in bytes from its own start
	int const kKindAt = 0;               // kStar, kPlanet, kMoon, kBlackHole or kPulsar
	int const kBodyNameAt = 4;
	int const kParentAt = 36;            // -1: it goes round the system's middle; else a body listed before it
	int const kSizeAt = 40;              // its width, in kilometres
	int const kRedAt = 44;               // its colour, 0 to 255 each
	int const kGreenAt = 48;
	int const kBlueAt = 52;
	int const kClosestAt = 56;           // the closest it comes to its parent, in thousands of kilometres (layout 1: its circle's radius).
	                                     // 0: it stands still at the system's middle
	int const kTurnAt = 60;              // how long one turn round its orbit takes, in hundredths of a system hour
	int const kDayAt = 64;               // how long it takes to spin once, in hundredths of a system hour; 0: it doesn't spin
	int const kStartAngleAt = 68;        // where on its orbit it is when the clock reads 0, in hundredths of a degree from its rising node
	int const kTiltAt = 72;              // how much its orbit leans from the system's flat, in hundredths of a degree, -18000 to 18000: past
	                                     // 9000 either way it goes backwards. A minus tilt is the plus one's orbit with its node and its angles
	                                     // from the node turned half a turn; it is kept as the person set it (see kLeastTilt)
	int const kNodeAt = 76;              // the line its orbit leans about, round the system's flat, in hundredths of a degree
	int const kAxisTiltAt = 80;          // how much its spin leans from upright to its own orbit, in hundredths of a degree, -18000 to 18000:
	                                     // a minus lean goes the other way about its circle's start way (GroundAt)
	// layout 2 from here; layout 1 had 4 spare numbers in their place and ended at kLayout1BodyBytes
	int const kHeatAt = 84;              // a star's heat at its face, in kelvin (our sun's is 5800); 0 for a planet or a moon
	int const kFarthestAt = 88;          // the farthest it goes from its parent, in thousands of kilometres; the same as the closest: a circle
	int const kClosestAngleAt = 92;      // where on its orbit its closest point is, in hundredths of a degree from its rising node
	int const kRealTurnAt = 96;          // how long one turn would take by Kepler's law, in hundredths of a system hour, as the map maker
	                                     // worked it out (the record holds no masses, so nothing here can): see RealTurnHours, below
	int const kPictureAt = 100;          // the name of the picture drawn on it (PictureNameIsGood, below): all 0 for none
	int const kPictureNameBytes = 32;
	int const kLayout1BodyBytes = 100;
	int const kLayout2BodyBytes = kPictureAt + kPictureNameBytes;     // 132
	// layout 3 from here (2026-12-08, the table agreed that day). Each is 0 for every kind it
	// isn't said for (Read refuses anything else), and a layout-2 body reads all four as 0
	int const kPulseTurnsAt = 132;       // a pulsar's turns a minute, kFewestPulseTurns to kMostPulseTurns
	int const kBeamsAt = 136;            // a pulsar's beams: 0 off, 1 on
	int const kAirKindAt = 140;          // a planet's or a moon's air: 0 not said (the level's own sun record's air decides), 1 to kMostAir the game's airs in
	                                     // their table's order (sun_sums.h SunSums::AirOf(airKind - 1))
	int const kAirTintAt = 144;          // its tint, 0x00RRGGBB (0 to kMostTint): 0 is the air's own day sky; 0 when the air is 0. For the editor's pictures
	int const kLayout3BodyBytes = kAirTintAt + 4;                     // 148
	// layout 4 from here (2026-12-14). A layout-3 body reads it as 0
	int const kTidalLockAt = 148;        // 1: a planet or a moon that always shows its parent the same face (TurnedDegrees); 0 for every other
	int const kLayout4BodyBytes = kTidalLockAt + 4;                   // 152
	// layout 5 from here (2026-12-14). A layout-4 body is updated with them (Update, FieldWhenNotSaid)
	int const kFieldAt = 152;            // 1: a planet or a moon with a magnetic field, which leads the aurora (aurora_sums.h); 0 none, and 0 for every other kind
	int const kFieldStrengthAt = 156;    // its strength, in hundredths of Earth's (kEarthField); 1 to kMostFieldStrength when on, 0 to it when off (kept
	                                     // for when it is turned on again); 0 for every kind but a planet or a moon
	int const kLayout5BodyBytes = kFieldStrengthAt + 4;               // 160
	// layout 6 from here (2026-12-14). A layout-5 body is updated with it (Update, CloudsWhenNotSaid)
	int const kCloudStrengthAt = 160;    // a planet's or a moon's cloud strength, in hundredths: kCloudsAsNow (100) as the clouds were before it,
	                                     // 0 to kMostCloudStrength; 0 for every other kind
	int const kBodyBytes = kCloudStrengthAt + 4;                      // 164
	// layout 7 from here (2026-12-30): A PLANET'S RING. All 0: no ring. What each number means is said at the struct Ring, below
	int const kRingMaterialAt = 164;     // its material's id, kPictureNameBytes bytes, by the picture name's own rule (PictureNameIsGood)
	int const kRingInnerAt = 196;
	int const kRingOuterAt = 200;
	int const kRingTiltAt = 204;
	int const kRingTiltWayAt = 208;
	int const kRingColourAt = 212;
	int const kRingBrightnessAt = 216;
	int const kRingDensityAt = 220;
	int const kRingShownAt = 224;
	int const kRingGapWidthAt = 228;
	int const kRingRingletsAt = 232;
	int const kRingSeedAt = 236;
	int const kRingCountAt = 240;
	int const kRingTableAt = 244;        // kMostRingBands entries of kRingBandBytes: the start, the density, the colour with kRingGap over it for a gap
	int const kRingBandBytes = 12;
	int const kMostRingBands = 16;
	int const kRingGap = 0x01000000;
	int const kRingBodyBytes = kRingTableAt + kMostRingBands * kRingBandBytes;   // 436

	// How long a header or a body may say it is: room for many later layouts, and the most a record can then be is about 17 KB
	int const kMostHeaderBytes = 1024;
	int const kMostBodyBytes = 1024;
	int const kMostBodies = 16;

	// The kinds of body this AvPx knows. A body of another kind is a later layout's: it is left out of the sky, and so is every body that
	// goes round it, and the rest of the system is still read
	int const kStar = 1;
	int const kPlanet = 2;
	int const kMoon = 3;
	// LAYOUT 3's kinds (2026-12-08). THE BLACK HOLE is the system's SUN, the only kind that may be (asked that day: "black hole (as the sun only)"):
	// one at most, going round the middle (or standing still there), its heat 0, as it lights nothing (the 12-06 ruling: "blackholes light up nothing"); its
	// size is its shadow's width, its colour its gas's; planets and moons may go round it, as round any sun. THE PULSAR is a star that turns and beams
	// (its turns a minute and its beams in its own numbers), one at most, never the sun, its heat a star's: it can light a planet
	int const kBlackHole = 4;
	int const kPulsar = 5;

	// The ranges. A size and a radius up to two thousand million: a red giant is about a thousand million kilometres wide, and two thousand
	// million thousands of kilometres is fourteen thousand times our distance from the sun. Two thousand million hundredths of an hour
	// is about 2,300 years. A pace of 10 milliseconds an hour turns a day of 24 hours in a quarter of a second; 3,600,000 is real time
	int const kMostSizeKm = 2000000000;
	int const kMostRadius = 2000000000;
	int const kMostHundredths = 2000000000;
	int const kFewestPace = 10;
	int const kMostPace = 3600000;

	// THE CLOCK'S WHOLE NUMBERS MUST FIT A DOUBLE EXACTLY: a turn's whole, at most kMostHundredths times kMostPace (7.2 x 10^15), is turned
	// into a double in TurnedNearestAt, which holds whole numbers exactly only up to 2^53 (9.0 x 10^15). Raising either limit past that
	// would quietly lose the exactness near a closest point, so the build refuses it here
	static_assert((int64_t)kMostHundredths * (int64_t)kMostPace < ((int64_t)1 << 53), "a turn's whole must fit a double exactly (TurnedNearestAt)");

	int const kMostAngle = 35999;
	int const kMostTilt = 18000;
	// A TILT MAY BE UNDER 0 (2026-12-14), an orbit's and an axis's: -180 to 180 degrees, as the person set it in the editor, never turned into its
	// plus twin. The ask, as the team's order of that day quotes it: "I want the planet's tilt to be independent of its orbit's tilt and work the
	// same way, I can do +/- 180 inclination (even if they're quivalent/mirror/don't make much sense, this is for humans to deal better with the
	// interface)". The sums take a minus tilt as it is (cos and sin of it). An AvPx built before this change leaves the whole system out for it
	// (projload.cpp LeftOut) and the level plays without its system; Steam's AvP never reads the record
	int const kLeastTilt = -kMostTilt;
	int const kMostLatitude = 9000;

	// A star's heat, in kelvin: from a cool brown dwarf's 1,000 to a white dwarf's 100,000 (our sun's face is 5,800). A star of a layout-1
	// record, which has no heat, is read as our sun's
	int const kLeastHeat = 1000;
	int const kMostHeat = 100000;

	// Layout 3's numbers: a pulsar's turns a minute (pulsar_lens.h kMostTurns, the same flashing limit), the game's airs (sun_sums.h SunSums::kAirs;
	// tested to be the same in tests/star_system_test.cpp), and a tint's 24 bits
	int const kFewestPulseTurns = 1;
	int const kMostPulseTurns = 120;
	int const kMostAir = 37;
	int const kMostTint = 0x00FFFFFF;
	// A magnetic field's strength, in hundredths of Earth's: Earth's is 100, and the most is 100 times it (ours, room for a giant's: Jupiter's is
	// about 14 times Earth's at its face)
	int const kEarthField = 100;
	int const kMostFieldStrength = 10000;
	// A CLOUD STRENGTH (asked 2026-12-14, relayed: "let's have a editable cloud strenght too if people want to make it stronger even at night"):
	// how bright the level's clouds are seen from a planet or a moon as the home, in hundredths of the light they are given (sun_light.h,
	// SunLight_CloudLight): 100 as they were before it, 0 none, at most ten times (ours: kMostCloudStrength). A black light stays black at any strength
	int const kCloudsAsNow = 100;
	int const kMostCloudStrength = 1000;
	int const kOurSunHeat = 5800;

	// Our own sun's width on Earth's sky, in degrees: 1,392,700 km seen from 149,600,000 km. Real. The game's sun is drawn in times this
	double const kOurSunDegrees = 0.5333;

	// STAR KINDS, for an editor's picker (asked for 2026-12-08, the level editor's SKY MAP): one row a kind, each a real star of that kind
	// or a typical one, with its width in our sun's widths (its radius over ours), its heat at its face in kelvin, its mass in our sun's,
	// and a colour. THE NUMBERS are published ones as remembered here, rounded: good to about a tenth, and to about a fifth where a row says
	// "about"; enough to pick a star by, and a named star is worth looking up before it is quoted. THE COLOURS are the game's own star
	// table's where it has the kind (sun_light.h, StarNumber), and picked where it doesn't, as said. Our sun's 5,772 K is the IAU's
	// nominal; kOurSunHeat, 5,800, is the round number LightOf measures by. WidthKmOf gives a row's width for the record (a body's sizeKm),
	// and every row makes a star Read accepts (star_system_test, THE STAR KINDS). A black hole and a neutron star are a later card, with
	// their own drawing.
	struct StarKind
	{
		const char *name;
		double widthSuns;    // its width in our sun's (kOurSunWidthKm)
		int heat;            // kelvin, at its face
		double massSuns;     // its mass in our sun's
		int red, green, blue;
	};

	int const kStarKinds = 14;
	double const kOurSunWidthKm = 1391400.0;   // twice the IAU's nominal radius of our sun, 695,700 km

	// Row which, 0 to kStarKinds - 1. An index outside that gives row 0, the O star, rather than nothing: a caller checks its index first,
	// so a bad one is never taken for a pick
	inline const StarKind &StarKindNumber(int which)
	{
		static const StarKind kinds[kStarKinds] =
		{
			// a typical O5 main-sequence star (Martins, Schaerer and Hillier, 2005, their O5 V): about 40,900 K, 11.4 suns, 37 suns' mass
			{ "O, THE HOTTEST, BLUE (O5 V)",        11.4,  40900, 37.0,     90, 120, 255 },
			// a typical B5 main-sequence star: about 15,500 K, 3.9 suns, 5 suns' mass (about)
			{ "B, BLUE-WHITE (B5 V)",               3.9,   15500, 5.0,      130, 165, 255 },
			// Sirius A (A1 V): 9,940 K, 1.71 suns, 2.06 suns' mass
			{ "A, WHITE (SIRIUS A)",                1.71,  9940,  2.06,     190, 210, 255 },
			// Procyon A (F5 IV-V): 6,530 K, 2.05 suns, 1.50 suns' mass
			{ "F, YELLOW-WHITE (PROCYON A)",        2.05,  6530,  1.50,     255, 250, 235 },
			// our sun (G2 V; the IAU's nominal numbers)
			{ "G, OUR SUN",                         1.0,   5772,  1.0,      255, 237, 222 },
			// Alpha Centauri B (K1 V): 5,260 K, 0.86 suns, 0.91 suns' mass
			{ "K, ORANGE (ALPHA CENTAURI B)",       0.86,  5260,  0.91,     255, 190, 110 },
			// Lacaille 8760 (M0 V), a large red dwarf: about 3,800 K, 0.51 suns, 0.60 suns' mass. Its colour picked, between K and M
			{ "M, A LARGE RED DWARF (LACAILLE 8760)", 0.51, 3800, 0.60,     255, 150, 80 },
			// Proxima Centauri (M5.5 V), the nearest star: 3,042 K, 0.154 suns, 0.122 suns' mass
			{ "M, A RED DWARF (PROXIMA CENTAURI)",  0.154, 3042,  0.122,    255, 120, 60 },
			// Arcturus (K1.5 III), an orange giant: 4,286 K, 25.4 suns, 1.08 suns' mass. Its colour picked, a deeper orange than K's
			{ "AN ORANGE GIANT (ARCTURUS)",         25.4,  4286,  1.08,     255, 170, 90 },
			// Gacrux (M3.5 III), a red giant: about 3,600 K, about 84 suns, about 1.5 suns' mass
			{ "A RED GIANT (GACRUX)",               84.0,  3600,  1.5,      255, 80, 40 },
			// Betelgeuse (M1-2 Ia), a red supergiant: about 3,600 K, about 760 suns, about 17 suns' mass (its width is uncertain: 640 to 1,000)
			{ "A RED SUPERGIANT (BETELGEUSE)",      760.0, 3600,  17.0,     255, 80, 40 },
			// Rigel (B8 Ia), a blue supergiant: about 12,100 K, about 79 suns, about 21 suns' mass. Its colour picked, between B and A
			{ "A BLUE SUPERGIANT (RIGEL)",          79.0,  12100, 21.0,     160, 185, 255 },
			// Sirius B, a white dwarf: about 25,000 K, 0.0084 suns (11,700 km: the Earth's size), 1.02 suns' mass
			{ "A WHITE DWARF (SIRIUS B)",           0.0084, 25000, 1.02,    240, 245, 255 },
			// a brown dwarf, as Luhman 16 A (L7.5): about 1,300 K, about 0.1 suns, about 0.03 suns' mass: a star too small to burn. Its colour
			// picked: a deep red, as most of its light is past the red
			{ "A BROWN DWARF (LUHMAN 16 A)",        0.1,   1300,  0.03,     150, 50, 40 },
		};

		return kinds[(which < 0 || which >= kStarKinds) ? 0 : which];
	}

	// A row's width in kilometres, for a body's sizeKm: rounded, and never under 1 or over the record's kMostSizeKm
	inline int WidthKmOf(const StarKind &kind)
	{
		double const km = kind.widthSuns * kOurSunWidthKm + 0.5;

		return !(km >= 1.0) ? 1 : (km >= (double)kMostSizeKm) ? kMostSizeKm : (int)km;
	}

	// A PLANET'S RING (layout 7). Its MATERIAL's bands as they were when it was picked, and how the map maker tuned them; sky_ring.h turns both into the bands
	// drawn. The id only says which material the editor shows: the numbers draw the ring, so a material changed later changes no saved level, and an id this
	// AvPx doesn't know draws as any other. A band runs from its start to the next one's start (the last to the outer edge). The first starts at 0:
	// a ring clear at its inner edge says so with a gap, so a gap is said in one way only
	struct RingBand
	{
		int start;           // ten-thousandths of the way from the inner edge to the outer, 0 to kMostRingStart
		int density;         // how much it hides, 0 to 255
		int colour;          // 0x00RRGGBB
		bool gap;            // a gap between bands (it may still hold a little dust), not one of the bands counted and shown
	};

	struct Ring
	{
		unsigned char material[kPictureNameBytes];
		int inner, outer;    // its edges, thousandths of the planet's radius from its middle: kLeastRingInner up, inner under outer, outer to kMostRingOuter
		int tilt;            // how far it leans from the planet's equator, hundredths of a degree, 0 to kMostRingTilt
		int tiltWay;         // which way it leans, hundredths of a degree round the planet's axis, 0 to kMostAngle; 0: the way a plus axis tilt leans (RingAxisOf)
		int colour;          // 0x00RRGGBB, times each band's own
		int brightness;      // percent, 0 to kMostRingPercent
		int density;         // percent of each band's own, 0 to kMostRingDensity, held at hiding all
		int shown;           // how many bands are drawn, gaps not counted, 1 to kMostRingShown
		int gapWidth;        // percent of the material's own, 0 to kMostRingPercent
		int ringlets;        // how strong the fine ringlets are, percent, 0 to 100
		int seed;            // only picks where the ringlets stand, 0 to kMostRingSeed
		int count;           // entries in the table, 1 to kMostRingBands, 1 to kMostRingShown of them bands; 0: no ring
		RingBand bands[kMostRingBands];
	};

	int const kLeastRingInner = 1001;
	int const kMostRingOuter = 20000;
	int const kMostRingTilt = 9000;
	int const kMostRingPercent = 400;
	int const kMostRingDensity = 200;
	int const kMostRingShown = 8;
	int const kMostRingSeed = 65535;
	int const kMostRingStart = 9999;

	struct Body
	{
		int kind;
		char name[kNameBytes];
		int parent;
		int sizeKm;
		int red, green, blue;
		int closest;
		int farthest;
		int turn;
		int day;
		int startAngle;
		int closestAngle;
		int tilt;
		int node;
		int axisTilt;
		int heat;
		int realTurn;
		unsigned char picture[kPictureNameBytes];   // all 0 for none
		int pulseTurns;      // layout 3: a pulsar's turns a minute; 0 for every other kind
		int beams;           // a pulsar's beams, 0 off or 1 on; 0 for every other kind
		int airKind;         // a planet's or a moon's air, 0 not said or 1 to kMostAir; 0 for a star, a black hole or a pulsar
		int airTint;         // its tint, 0x00RRGGBB; 0 for the air's own, and 0 with no air
		int tidalLock;       // layout 4: 1, a planet or a moon that always shows its parent the same face (its day is then its turn); 0 otherwise
		int field;           // layout 5: 1, a planet or a moon with a magnetic field; 0 otherwise
		int fieldStrength;   // its strength, hundredths of Earth's: 1 to kMostFieldStrength when on, 0 to it when off; 0 for a star, a black hole or a pulsar
		int cloudStrength;   // layout 6: its clouds' strength, hundredths (kCloudsAsNow as before), 0 to kMostCloudStrength; 0 for a star, a black hole or a pulsar
		Ring ring;           // layout 7: a planet's ring; a moon's is read and kept, and not drawn; all 0 for none, and for a star, a black hole or a pulsar
		bool used;           // false: of a kind this AvPx doesn't know, or going round one; it is not in the sky
	};

	struct System
	{
		char name[kNameBytes];
		int systemVersion;
		int count;
		int standsOn;
		int latitude;
		int longitude;
		int start;
		int pace;
		Body bodies[kMostBodies];
	};

	// What a reading found
	struct Reading
	{
		bool read;           // false: the record is left out whole, and the level plays as if it had none
		const char *why;     // why it was left out, in the log's words; "" when it was read
		int leftOut;         // bodies of a kind this AvPx doesn't know, and bodies that go round one: not in the sky
	};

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

	// A name is good when it has at least one letter, ends inside its kNameBytes with a 0 and only zeros after it, and every letter is a
	// plain one (a space to a ~), so it can go into the log and onto the screen as it is
	inline bool NameIsGood(const unsigned char *field)
	{
		int end = 0;

		while (end < kNameBytes && field[end] != 0)
		{
			if (field[end] < 32 || field[end] > 126)
			{
				return false;
			}

			end++;
		}

		if (end == 0 || end == kNameBytes)
		{
			return false;
		}

		for (int after = end; after < kNameBytes; after++)
		{
			if (field[after] != 0)
			{
				return false;
			}
		}

		return true;
	}

	// A BODY'S PICTURE NAME (layout 2; the picture is drawn on the body from slice 4): kPictureNameBytes bytes, all 0 for no picture
	// (NoPicture). The game looks for it in ONE folder, as graphics/AvPx/planets/<name>.dds, so a name from a map must never become a path
	// the map chose (Tao 3). A good name (PictureNameIsGood) is 1 to 31 of a-z, 0-9 and -, then a 0, then zeros to the end:
	//   - no . / \ or : so it can't climb out of the folder, reach another drive or a file's hidden stream, or name another kind of file;
	//   - lower case only, so Windows' case-blind disk can't make two names one file;
	//   - not one of Windows' device names, con, prn, aux, nul, com0 to com9 and lpt0 to lpt9: those open a device, not a file, even with
	//     ".dds" after them.
	// The record's reader checks it, and the picture's loader checks it again before it makes the path, with this same function.
	inline bool NoPicture(const unsigned char *field)
	{
		for (int at = 0; at < kPictureNameBytes; at++)
		{
			if (field[at] != 0)
			{
				return false;
			}
		}

		return true;
	}

	inline bool PictureNameIsGood(const unsigned char *field)
	{
		int end = 0;

		while (end < kPictureNameBytes && field[end] != 0)
		{
			unsigned char const letter = field[end];

			if (!((letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '-'))
			{
				return false;
			}

			end++;
		}

		// empty, or no 0 to end it inside its bytes
		if (end == 0 || end == kPictureNameBytes)
		{
			return false;
		}

		for (int after = end; after < kPictureNameBytes; after++)
		{
			if (field[after] != 0)
			{
				return false;
			}
		}

		// Windows' device names: three letters alone, or com or lpt with one digit
		static const char *const kDevices[] = { "con", "prn", "aux", "nul" };

		for (const char *device : kDevices)
		{
			if (end == 3 && memcmp(field, device, 3) == 0)
			{
				return false;
			}
		}

		if (end == 4 && (memcmp(field, "com", 3) == 0 || memcmp(field, "lpt", 3) == 0) && field[3] >= '0' && field[3] <= '9')
		{
			return false;
		}

		return true;
	}

	// A BODY'S REAL TURN (layout 2): a map maker may speed a turn up for the look ("cheat real universe for effect", asked for
	// 2026-12-08), but the record must say by how much, so it is never taken for real. The record holds how long one turn would take by
	// Kepler's law (realTurn), as the map maker worked it out: no masses are in it, so nothing here can. From its turn to kMostSpeedUp
	// times its turn: sped up 1 to 100 times, never slowed. 0 for a body standing still, and 0 for a layout-1 body: not said.
	int const kMostSpeedUp = 100;

	// How long one turn would take by Kepler's law, in system hours; 0: not said
	inline double RealTurnHours(const Body &body)
	{
		return (double)body.realTurn / 100.0;
	}

	// How many times faster than real it goes round: 1 at real speed; 0: not said (or it doesn't go round)
	inline double SpeedUp(const Body &body)
	{
		return (body.realTurn > 0 && body.turn > 0) ? (double)body.realTurn / (double)body.turn : 0.0;
	}

	inline bool Between(int value, int lowest, int highest)
	{
		return value >= lowest && value <= highest;
	}
	// Whether a body wears no ring: every one of its numbers is 0
	// Whether two rings are the same: every number of them and of their bands (a field added to either struct belongs here too: star_clock_keep.h stops the
	// build when their size changes)
	inline bool SameRing(const Ring &a, const Ring &b)
	{
		if (memcmp(a.material, b.material, sizeof(a.material)) != 0 || a.inner != b.inner || a.outer != b.outer || a.tilt != b.tilt || a.tiltWay != b.tiltWay
			|| a.colour != b.colour || a.brightness != b.brightness || a.density != b.density || a.shown != b.shown || a.gapWidth != b.gapWidth
			|| a.ringlets != b.ringlets || a.seed != b.seed || a.count != b.count)
		{
			return false;
		}

		for (int i = 0; i < kMostRingBands; i++)
		{
			if (a.bands[i].start != b.bands[i].start || a.bands[i].density != b.bands[i].density || a.bands[i].colour != b.bands[i].colour || a.bands[i].gap != b.bands[i].gap)
			{
				return false;
			}
		}

		return true;
	}

	inline bool NoRing(const Ring &ring)
	{
		bool none = NoPicture(ring.material) && ring.inner == 0 && ring.outer == 0 && ring.tilt == 0 && ring.tiltWay == 0 && ring.colour == 0 && ring.brightness == 0
			&& ring.density == 0 && ring.shown == 0 && ring.gapWidth == 0 && ring.ringlets == 0 && ring.seed == 0 && ring.count == 0;

		for (RingBand const &band : ring.bands)
		{
			none = none && band.start == 0 && band.density == 0 && band.colour == 0 && !band.gap;
		}

		return none;
	}

	// WHAT IS WRONG WITH A BODY'S RING, in the log's words, or null for a good one or none. The reader asks it of every body, and the editor before it keeps one
	inline const char *RingProblem(int kind, const Ring &ring)
	{
		if (NoRing(ring))
		{
			return nullptr;
		}

		if (kind != kPlanet && kind != kMoon)
		{
			return "a star, a black hole or a pulsar has a ring: its numbers must be 0";
		}

		if (!PictureNameIsGood(ring.material))
		{
			return "a ring's material is not a good name (a-z, 0-9 and -, ending inside its 32 bytes)";
		}

		if (!Between(ring.inner, kLeastRingInner, kMostRingOuter) || !Between(ring.outer, ring.inner + 1, kMostRingOuter))
		{
			return "a ring's edges are not over 1 radius, the inner under the outer, to 20 radii";
		}

		if (!Between(ring.tilt, 0, kMostRingTilt) || !Between(ring.tiltWay, 0, kMostAngle))
		{
			return "a ring's lean is not 0 to 90 degrees, or its way not 0 to 359.99";
		}

		if (!Between(ring.colour, 0, kMostTint) || !Between(ring.brightness, 0, kMostRingPercent) || !Between(ring.density, 0, kMostRingDensity)
			|| !Between(ring.gapWidth, 0, kMostRingPercent) || !Between(ring.ringlets, 0, 100) || !Between(ring.seed, 0, kMostRingSeed))
		{
			return "a ring's colour, brightness, density, gap width, ringlets or seed is out of its range";
		}

		if (!Between(ring.shown, 1, kMostRingShown) || !Between(ring.count, 1, kMostRingBands))
		{
			return "a ring's bands to show are not 1 to 8, or its table's entries not 1 to 16";
		}

		int shown = 0;

		for (int i = 0; i < kMostRingBands; i++)
		{
			RingBand const &band = ring.bands[i];

			if (i >= ring.count)
			{
				if (band.start != 0 || band.density != 0 || band.colour != 0 || band.gap)
				{
					return "a ring's table has numbers past its last entry: they must be 0";
				}

				continue;
			}

			if (!Between(band.start, (i == 0) ? 0 : ring.bands[i - 1].start + 1, (i == 0) ? 0 : kMostRingStart) || !Between(band.density, 0, 255) || !Between(band.colour, 0, kMostTint))
			{
				return "a ring's first band doesn't start at its inner edge, one doesn't start past the one before it, or a density or colour is out of its range";
			}

			shown += band.gap ? 0 : 1;
		}

		return Between(shown, 1, kMostRingShown) ? nullptr : "a ring's table has no bands but gaps, or more than 8";
	}

	// A body's ring from its bytes, of layout 7 or later, before anything is judged (RingProblem judges it). false for a colour whose top byte is neither
	// a band's nor a gap's, which the struct can't hold
	inline bool RingFrom(const unsigned char *at, Ring *ring)
	{
		memcpy(ring->material, at + kRingMaterialAt, kPictureNameBytes);
		ring->inner = NumberAt(at, kRingInnerAt);
		ring->outer = NumberAt(at, kRingOuterAt);
		ring->tilt = NumberAt(at, kRingTiltAt);
		ring->tiltWay = NumberAt(at, kRingTiltWayAt);
		ring->colour = NumberAt(at, kRingColourAt);
		ring->brightness = NumberAt(at, kRingBrightnessAt);
		ring->density = NumberAt(at, kRingDensityAt);
		ring->shown = NumberAt(at, kRingShownAt);
		ring->gapWidth = NumberAt(at, kRingGapWidthAt);
		ring->ringlets = NumberAt(at, kRingRingletsAt);
		ring->seed = NumberAt(at, kRingSeedAt);
		ring->count = NumberAt(at, kRingCountAt);

		for (int i = 0; i < kMostRingBands; i++)
		{
			int const from = kRingTableAt + i * kRingBandBytes;
			int const colour = NumberAt(at, from + 8);

			if (!Between(colour, 0, kRingGap + kMostTint))
			{
				return false;
			}

			ring->bands[i].start = NumberAt(at, from);
			ring->bands[i].density = NumberAt(at, from + 4);
			ring->bands[i].gap = colour >= kRingGap;
			ring->bands[i].colour = colour % kRingGap;
		}

		return true;
	}

	// READING, as hostile (Tao 3): the record's body, `bytes` long (its version first), into *system. The record is read whole or LEFT
	// OUT WHOLE: one broken rule, and *system is all zeros, read is false, and why says which rule, in the log's words. The rules, in the
	// order they are tried, every count, size and angle before it is used:
	//   - the record holds its version and its header; its layout is 3 or later and its breaking number isn't newer than this AvPx knows;
	//   - the header and each body are at least as long as the layout's own (a body 164 bytes for layout 6, 436 for layout 7 and later), and
	//     no longer than kMostHeaderBytes and kMostBodyBytes;
	//   - 1 to kMostBodies bodies, every one of them inside the record (the sum made in 64 bits);
	//   - the system's name is good (NameIsGood), its version isn't under 0, the map's place is on its body (a latitude from pole to pole,
	//     a longitude under 360 degrees), the clock's start isn't under 0, and the pace is kFewestPace to kMostPace;
	//   - the map stands on one of the bodies;
	//   - each body, in order: a kind this AvPx doesn't know is left out (counted in leftOut), and so is a body that goes round one left
	//     out. Its parent is the middle (-1) or a body before it, so no loop can be written. Its name is good; its size is 1 to kMostSizeKm;
	//     its colour 0 to 255; its closest point 0 to kMostRadius, and its farthest from its closest to kMostRadius; a closest point of 0
	//     only round the middle, and only with a farthest of 0 (it stands still there); its closest point clears its parent (from middle
	//     to middle, farther than their two half-widths); its turn and its day are 0 to kMostHundredths; a body on an orbit takes time to go
	//     round it; its real turn (layout 2) is its turn to kMostSpeedUp times it, and 0 for a body standing still; its angles are
	//     0 to kMostAngle, and its tilts kLeastTilt to kMostTilt; a star's heat (and a pulsar's) is kLeastHeat to kMostHeat, and a black hole's, a
	//     planet's or a moon's is 0; its picture name is none (NoPicture) or a good one (PictureNameIsGood); a pulsar's turns are 1 to 120 and
	//     its beams 0 or 1, and every other kind's are 0; its air is 0 to kMostAir and its tint 0 to kMostTint, both 0 for a star, a black hole
	//     or a pulsar, and the tint 0 with no air; a black hole goes round the middle (or stands still there); any number of black holes and
	//     of pulsars (changed 2026-12-14 from one of each at most: the sun is the first hole, SunOf);
	//   - a ring (layout 7) is none, or good by RingProblem's rules: on a planet or a moon, every number in its range, its bands' starts rising;
	//   - every body going round the middle clears every body standing still there, by the same sum as a parent (once all are read, as
	//     either may come first);
	//   - the body the map stands on is in the sky's list (not left out), a planet or a moon (never a star, a black hole or a pulsar), and it
	//     spins (a day over 0);
	//   - the system has at least one star or a black hole.
	// A record longer than it says it needs is a later layout's: the bytes past what this one knows are skipped. Nothing is read outside
	// body[0] to body[bytes - 1]
	inline Reading Read(const unsigned char *body, int bytes, System *system)
	{
		Reading reading = { false, "", 0 };

		memset(system, 0, sizeof(*system));

		// one broken rule: the whole record left out, and nothing kept of it
		auto refuse = [&](const char *why)
		{
			memset(system, 0, sizeof(*system));
			reading.read = false;
			reading.why = why;
			reading.leftOut = 0;
			return reading;
		};

		if (!body || bytes < 4)
		{
			return refuse("too short to hold its version");
		}

		uint32_t const version = (uint32_t)NumberAt(body, 0);

		if ((version >> 16) > (uint32_t)kNewestBreaking)
		{
			return refuse("its breaking number is newer than this AvPx knows");
		}

		// LAYOUT 3 AND LATER ONLY: an older record is updated first (Update, below), as the game and the editor do as they read a level
		if ((version & 0xFFFFu) < (uint32_t)kLayout)
		{
			return refuse("its layout is older than 6: it has to be updated first (StarSystem::Update)");
		}

		if (bytes < kHeaderBytes)
		{
			return refuse("too short to hold its header");
		}

		int const headerBytes = NumberAt(body, kHeaderBytesAt);
		int const bodyBytes = NumberAt(body, kBodyBytesAt);
		int const count = NumberAt(body, kCountAt);


		if (!Between(headerBytes, kHeaderBytes, kMostHeaderBytes))
		{
			return refuse("its header says a length this AvPx can't read (under this layout's 88 bytes, or over 1024)");
		}

		if (!Between(bodyBytes, kBodyBytes, kMostBodyBytes))
		{
			return refuse("it says a body's length this AvPx can't read (under layout 6's 164 bytes, or over 1024)");
		}

		bool const holdsRings = (version & 0xFFFFu) >= (uint32_t)kRingLayout;

		if (holdsRings && bodyBytes < kRingBodyBytes)
		{
			return refuse("its layout has rings, but its bodies are too short to hold one (under layout 7's 436 bytes)");
		}

		if (!Between(count, 1, kMostBodies))
		{
			return refuse("it has no bodies, or more than 16");
		}

		if ((int64_t)headerBytes + (int64_t)count * (int64_t)bodyBytes > (int64_t)bytes)
		{
			return refuse("its bodies run past its end");
		}

		if (!NameIsGood(body + kNameAt))
		{
			return refuse("its name is empty, doesn't end inside its 32 bytes, or holds a letter that isn't plain");
		}

		memcpy(system->name, body + kNameAt, kNameBytes);
		system->systemVersion = NumberAt(body, kSystemVersionAt);
		system->count = count;
		system->standsOn = NumberAt(body, kStandsOnAt);
		system->latitude = NumberAt(body, kLatitudeAt);
		system->longitude = NumberAt(body, kLongitudeAt);
		system->start = NumberAt(body, kStartAt);
		system->pace = NumberAt(body, kPaceAt);

		if (system->systemVersion < 0)
		{
			return refuse("its system's version is under 0");
		}

		if (!Between(system->latitude, -kMostLatitude, kMostLatitude))
		{
			return refuse("the map's latitude is past a pole");
		}

		if (!Between(system->longitude, 0, kMostAngle))
		{
			return refuse("the map's longitude is not 0 to 359.99 degrees");
		}

		if (!Between(system->start, 0, kMostHundredths))
		{
			return refuse("its clock's start is under 0, or past 20 million hours");
		}

		if (!Between(system->pace, kFewestPace, kMostPace))
		{
			return refuse("its pace is not 10 to 3,600,000 milliseconds a system hour");
		}

		if (!Between(system->standsOn, 0, count - 1))
		{
			return refuse("the map stands on a body it doesn't have");
		}

		int stars = 0;
		int holes = 0;
		int pulsars = 0;

		for (int which = 0; which < count; which++)
		{
			const unsigned char *const at = body + headerBytes + which * bodyBytes;
			Body &one = system->bodies[which];

			one.kind = NumberAt(at, kKindAt);
			one.parent = NumberAt(at, kParentAt);

			// a later layout's kind: left out, with everything that goes round it
			if (one.kind != kStar && one.kind != kPlanet && one.kind != kMoon && one.kind != kBlackHole && one.kind != kPulsar)
			{
				one.used = false;
				reading.leftOut++;
				continue;
			}

			if (one.parent < -1 || one.parent >= which)
			{
				return refuse("a body's parent is not the middle or a body listed before it");
			}

			if (one.parent >= 0 && !system->bodies[one.parent].used)
			{
				one.used = false;
				reading.leftOut++;
				continue;
			}

			// the sun goes round the middle (or stands still there), never round a body
			if (one.kind == kBlackHole && one.parent != -1)
			{
				return refuse("a black hole goes round the middle, as the system's sun, never round a body");
			}

			if (!NameIsGood(at + kBodyNameAt))
			{
				return refuse("a body's name is empty, doesn't end inside its 32 bytes, or holds a letter that isn't plain");
			}

			memcpy(one.name, at + kBodyNameAt, kNameBytes);
			one.sizeKm = NumberAt(at, kSizeAt);
			one.red = NumberAt(at, kRedAt);
			one.green = NumberAt(at, kGreenAt);
			one.blue = NumberAt(at, kBlueAt);
			one.closest = NumberAt(at, kClosestAt);
			one.turn = NumberAt(at, kTurnAt);
			one.day = NumberAt(at, kDayAt);
			one.startAngle = NumberAt(at, kStartAngleAt);
			one.tilt = NumberAt(at, kTiltAt);
			one.node = NumberAt(at, kNodeAt);
			one.axisTilt = NumberAt(at, kAxisTiltAt);

			one.farthest = NumberAt(at, kFarthestAt);
			one.closestAngle = NumberAt(at, kClosestAngleAt);
			one.heat = NumberAt(at, kHeatAt);
			one.realTurn = NumberAt(at, kRealTurnAt);
			memcpy(one.picture, at + kPictureAt, kPictureNameBytes);
			one.pulseTurns = NumberAt(at, kPulseTurnsAt);
			one.beams = NumberAt(at, kBeamsAt);
			one.airKind = NumberAt(at, kAirKindAt);
			one.airTint = NumberAt(at, kAirTintAt);
			one.tidalLock = NumberAt(at, kTidalLockAt);
			one.field = NumberAt(at, kFieldAt);
			one.fieldStrength = NumberAt(at, kFieldStrengthAt);
			one.cloudStrength = NumberAt(at, kCloudStrengthAt);

			if (holdsRings && !RingFrom(at, &one.ring))
			{
				return refuse("a ring's band has a colour that is neither a band's nor a gap's");
			}

			if (const char *const problem = RingProblem(one.kind, one.ring))
			{
				return refuse(problem);
			}

			if (!Between(one.sizeKm, 1, kMostSizeKm))
			{
				return refuse("a body's size is not 1 to 2,000,000,000 kilometres");
			}

			if (!Between(one.red, 0, 255) || !Between(one.green, 0, 255) || !Between(one.blue, 0, 255))
			{
				return refuse("a body's colour is not 0 to 255");
			}

			if (!Between(one.closest, 0, kMostRadius))
			{
				return refuse("a body's closest point is under 0, or farther than 2,000,000,000 thousand kilometres");
			}

			if (!Between(one.farthest, one.closest, kMostRadius))
			{
				return refuse("a body's farthest point is nearer than its closest, or farther than 2,000,000,000 thousand kilometres");
			}

			if (one.closest == 0 && one.parent >= 0)
			{
				return refuse("a body's closest point is 0 round another body: it would pass through its middle");
			}

			// a closest point of 0 is a body standing still at the middle: so its farthest is 0 too
			if (one.closest == 0 && one.farthest > 0)
			{
				return refuse("a body's closest point is 0 but its farthest isn't: it would fall through the middle");
			}

			if (one.parent >= 0 && 2000LL * (int64_t)one.closest <= (int64_t)system->bodies[one.parent].sizeKm + (int64_t)one.sizeKm)
			{
				return refuse("a body's closest point doesn't clear its parent");
			}

			if (!Between(one.turn, 0, kMostHundredths) || !Between(one.day, 0, kMostHundredths))
			{
				return refuse("a body's turn or day is under 0, or past 20 million hours");
			}

			if (one.closest > 0 && one.turn == 0)
			{
				return refuse("a body on an orbit takes no time to go round it");
			}

			// the real turn: from the turn to kMostSpeedUp times it, the sum in 64 bits
			if (one.closest > 0
				&& !(one.realTurn >= one.turn && (int64_t)one.realTurn <= (int64_t)kMostSpeedUp * (int64_t)one.turn && one.realTurn <= kMostHundredths))
			{
				return refuse("a body's real turn is under its turn, over 100 times it, or past 20 million hours");
			}

			if (one.closest == 0 && one.realTurn != 0)
			{
				return refuse("a body standing still has a real turn: it must be 0");
			}

			if (!Between(one.startAngle, 0, kMostAngle) || !Between(one.node, 0, kMostAngle) || !Between(one.closestAngle, 0, kMostAngle))
			{
				return refuse("a body's start, node or closest point's angle is not 0 to 359.99 degrees");
			}

			if (!Between(one.tilt, kLeastTilt, kMostTilt) || !Between(one.axisTilt, kLeastTilt, kMostTilt))
			{
				return refuse("a body's tilt is not -180 to 180 degrees");
			}

			if ((one.kind == kStar || one.kind == kPulsar) && !Between(one.heat, kLeastHeat, kMostHeat))
			{
				return refuse("a star's heat is not 1,000 to 100,000 kelvin");
			}

			if (one.kind == kBlackHole && one.heat != 0)
			{
				return refuse("a black hole's heat is not 0: it lights nothing");
			}

			if ((one.kind == kPlanet || one.kind == kMoon) && one.heat != 0)
			{
				return refuse("a planet's or a moon's heat is not 0 (only a star's is read)");
			}

			if (one.kind == kPulsar && !(Between(one.pulseTurns, kFewestPulseTurns, kMostPulseTurns) && Between(one.beams, 0, 1)))
			{
				return refuse("a pulsar's turns are not 1 to 120 a minute, or its beams not 0 or 1");
			}

			if (one.kind != kPulsar && (one.pulseTurns != 0 || one.beams != 0))
			{
				return refuse("a body that isn't a pulsar has turns or beams: they must be 0");
			}

			if (!Between(one.airKind, 0, kMostAir) || !Between(one.airTint, 0, kMostTint))
			{
				return refuse("a body's air is not 0 (not said) to 37, or its tint not 0 to 0xFFFFFF");
			}

			if ((one.kind == kStar || one.kind == kBlackHole || one.kind == kPulsar) && (one.airKind != 0 || one.airTint != 0))
			{
				return refuse("a star, a black hole or a pulsar has an air or a tint: they must be 0");
			}

			if (one.airKind == 0 && one.airTint != 0)
			{
				return refuse("a body's air tint is said with no air: it must be 0");
			}

			if (!Between(one.tidalLock, 0, 1))
			{
				return refuse("a body's tidal lock is not 0 or 1");
			}

			if (one.tidalLock != 0 && one.kind != kPlanet && one.kind != kMoon)
			{
				return refuse("a tidal lock on a body that isn't a planet or a moon: it must be 0");
			}

			if (one.tidalLock != 0 && one.closest == 0)
			{
				return refuse("a tidal lock on a body standing still: it goes round nothing it could face");
			}

			if (!Between(one.field, 0, 1) || !Between(one.fieldStrength, 0, kMostFieldStrength))
			{
				return refuse("a body's magnetic field is not 0 or 1, or its strength not 0 to 10,000 hundredths of Earth's");
			}

			if ((one.field != 0 || one.fieldStrength != 0) && one.kind != kPlanet && one.kind != kMoon)
			{
				return refuse("a magnetic field on a body that isn't a planet or a moon: it must be 0");
			}

			if (one.field != 0 && one.fieldStrength == 0)
			{
				return refuse("a magnetic field turned on with no strength: on, it must be 1 to 10,000 hundredths of Earth's");
			}

			if (!Between(one.cloudStrength, 0, kMostCloudStrength))
			{
				return refuse("a body's cloud strength is not 0 to 1,000 hundredths");
			}

			if (one.cloudStrength != 0 && one.kind != kPlanet && one.kind != kMoon)
			{
				return refuse("a cloud strength on a body that isn't a planet or a moon: it must be 0");
			}

			if (!NoPicture(one.picture) && !PictureNameIsGood(one.picture))
			{
				return refuse("a body's picture name is not 1 to 31 of a-z, 0-9 and -, then zeros, or is a device's name");
			}

			one.used = true;
			stars += (one.kind == kStar) ? 1 : 0;
			holes += (one.kind == kBlackHole) ? 1 : 0;
			pulsars += (one.kind == kPulsar) ? 1 : 0;

			// ANY NUMBER OF PULSARS AND OF BLACK HOLES (changed 2026-12-14; it was one of each at most). Asked that day, 07:02 (process-log.md line 5391): "Pulsar,
			// blackholes, stars are all the same right, just different shaders, there should be no rule preventing any of them single or in
			// pairs...". The sky draws each one turning at its own rate (sun_light.cpp, THE PULSARS)
		}

		// A BODY GOING ROUND THE MIDDLE CLEARS EVERY BODY STANDING STILL THERE, by the same sum a body clears its parent with (from middle to
		// middle, farther than their two half-widths): a planet going round inside a sun at the middle would put the map in an endless night
		// with nothing said. Checked once every body is read, as the one standing still may be listed before or after the one going round it
		for (int still = 0; still < count; still++)
		{
			Body const &centre = system->bodies[still];

			for (int round = 0; round < count && centre.used && centre.parent < 0 && centre.closest == 0; round++)
			{
				Body const &one = system->bodies[round];

				if (one.used && one.parent < 0 && one.closest > 0 && 2000LL * (int64_t)one.closest <= (int64_t)centre.sizeKm + (int64_t)one.sizeKm)
				{
					return refuse("a body going round the middle comes inside a body standing still there");
				}
			}
		}

		Body const &standsOn = system->bodies[system->standsOn];

		if (!standsOn.used)
		{
			return refuse("the map stands on a body of a kind this AvPx doesn't know, or on one going round such a body");
		}

		if (standsOn.kind == kStar)
		{
			return refuse("the map stands on a star");
		}

		if (standsOn.kind == kBlackHole || standsOn.kind == kPulsar)
		{
			return refuse("the map stands on a black hole or a pulsar");
		}

		if (standsOn.day <= 0)
		{
			return refuse("the body the map stands on doesn't spin (its day is 0)");
		}

		// a lone pulsar is a sun too (asked 2026-12-14: "You pick the initial sun and pick pulsar, blackhole, red giant, etc"; SunOf)
		if (stars + holes + pulsars == 0)
		{
			return refuse("it has no star, pulsar or black hole");
		}

		reading.read = true;
		reading.why = "";
		return reading;
	}

	// The same, for a body held as chars, as the game's AVPXDATA walk holds it
	inline Reading Read(const char *body, int bytes, System *system)
	{
		return Read(reinterpret_cast<const unsigned char *>(body), bytes, system);
	}

	// HOW LONG A RECORD'S BODY IS. A system with a ring is written in layout 7, whose bodies are longer, so it hangs on the system, not on its count alone.
	// MostBytes: room for any system. BytesWithNoRing: count bodies of layout 6, which is what Update writes
	inline bool HasARing(const System &system)
	{
		for (int which = 0; which < system.count && which < kMostBodies; which++)
		{
			if (!NoRing(system.bodies[which].ring))
			{
				return true;
			}
		}

		return false;
	}

	int const kMostBytes = kHeaderBytes + kMostBodies * kRingBodyBytes;   // 7064

	inline int BytesWithNoRing(int count)
	{
		return kHeaderBytes + count * kBodyBytes;
	}

	inline int BytesFor(const System &system)
	{
		return kHeaderBytes + system.count * (HasARing(system) ? kRingBodyBytes : kBodyBytes);
	}

	// A body's ring put at its bytes, as RingFrom reads them
	inline void PutRing(unsigned char *at, const Ring &ring)
	{
		memcpy(at + kRingMaterialAt, ring.material, kPictureNameBytes);
		PutNumber(at, kRingInnerAt, ring.inner);
		PutNumber(at, kRingOuterAt, ring.outer);
		PutNumber(at, kRingTiltAt, ring.tilt);
		PutNumber(at, kRingTiltWayAt, ring.tiltWay);
		PutNumber(at, kRingColourAt, ring.colour);
		PutNumber(at, kRingBrightnessAt, ring.brightness);
		PutNumber(at, kRingDensityAt, ring.density);
		PutNumber(at, kRingShownAt, ring.shown);
		PutNumber(at, kRingGapWidthAt, ring.gapWidth);
		PutNumber(at, kRingRingletsAt, ring.ringlets);
		PutNumber(at, kRingSeedAt, ring.seed);
		PutNumber(at, kRingCountAt, ring.count);

		for (int i = 0; i < kMostRingBands; i++)
		{
			int const to = kRingTableAt + i * kRingBandBytes;

			PutNumber(at, to, ring.bands[i].start);
			PutNumber(at, to + 4, ring.bands[i].density);
			PutNumber(at, to + 8, (ring.bands[i].colour & kMostTint) | (ring.bands[i].gap ? kRingGap : 0));
		}
	}

	// WRITING: the record's body for this system, in layout 7 when a body has a ring and in layout 6 when none has, into out (room bytes). Gives back how many bytes it wrote, or 0 when the
	// count is not 0 to kMostBodies or the room is too small. A name is cut to 31 letters. Nothing is checked here: Read does that, on the
	// bytes, in the game and in the editor alike
	inline int Write(const System &system, unsigned char *out, int room)
	{
		if (!out || system.count < 0 || system.count > kMostBodies || room < BytesFor(system))
		{
			return 0;
		}

		int const bytes = BytesFor(system);
		bool const holdsRings = HasARing(system);
		int const bodyBytes = holdsRings ? kRingBodyBytes : kBodyBytes;

		memset(out, 0, (size_t)bytes);
		PutNumber(out, 0, holdsRings ? kRingLayout : kVersion);
		memcpy(out + kNameAt, system.name, strnlen(system.name, kNameBytes - 1));
		PutNumber(out, kSystemVersionAt, system.systemVersion);
		PutNumber(out, kHeaderBytesAt, kHeaderBytes);
		PutNumber(out, kBodyBytesAt, bodyBytes);
		PutNumber(out, kCountAt, system.count);
		PutNumber(out, kStandsOnAt, system.standsOn);
		PutNumber(out, kLatitudeAt, system.latitude);
		PutNumber(out, kLongitudeAt, system.longitude);
		PutNumber(out, kStartAt, system.start);
		PutNumber(out, kPaceAt, system.pace);

		for (int which = 0; which < system.count; which++)
		{
			Body const &one = system.bodies[which];
			unsigned char *const at = out + kHeaderBytes + which * bodyBytes;

			PutNumber(at, kKindAt, one.kind);
			memcpy(at + kBodyNameAt, one.name, strnlen(one.name, kNameBytes - 1));
			PutNumber(at, kParentAt, one.parent);
			PutNumber(at, kSizeAt, one.sizeKm);
			PutNumber(at, kRedAt, one.red);
			PutNumber(at, kGreenAt, one.green);
			PutNumber(at, kBlueAt, one.blue);
			PutNumber(at, kClosestAt, one.closest);
			PutNumber(at, kTurnAt, one.turn);
			PutNumber(at, kDayAt, one.day);
			PutNumber(at, kStartAngleAt, one.startAngle);
			PutNumber(at, kTiltAt, one.tilt);
			PutNumber(at, kNodeAt, one.node);
			PutNumber(at, kAxisTiltAt, one.axisTilt);
			PutNumber(at, kHeatAt, one.heat);
			PutNumber(at, kFarthestAt, one.farthest);
			PutNumber(at, kClosestAngleAt, one.closestAngle);
			PutNumber(at, kRealTurnAt, one.realTurn);
			// the picture's name as it is, all its bytes: Read judges it
			memcpy(at + kPictureAt, one.picture, kPictureNameBytes);
			PutNumber(at, kPulseTurnsAt, one.pulseTurns);
			PutNumber(at, kBeamsAt, one.beams);
			PutNumber(at, kAirKindAt, one.airKind);
			PutNumber(at, kAirTintAt, one.airTint);
			PutNumber(at, kTidalLockAt, one.tidalLock);
			PutNumber(at, kFieldAt, one.field);
			PutNumber(at, kFieldStrengthAt, one.fieldStrength);
			PutNumber(at, kCloudStrengthAt, one.cloudStrength);

			if (holdsRings)
			{
				PutRing(at, one.ring);
			}
		}

		return bytes;
	}

	// THE FIELD A BODY STARTS WITH, where nothing said one (a body added in the editor, a body of a layout-4 record updated), asked 2026-12-14:
	// "On for spinning bodies with air". On, at Earth's strength, for a planet or a moon that spins (its day isn't 0) and has an air said
	// (airKind isn't 0, which the editor calls VACUUM); off for every other body. Its one place: a change of mind is a change here
	inline bool FieldWhenNotSaid(int kind, int day, int airKind)
	{
		return (kind == kPlanet || kind == kMoon) && day != 0 && airKind != 0;
	}

	// THE CLOUD STRENGTH A BODY STARTS WITH, where nothing said one (a body added in the editor, a body of a layout-5 or older record updated):
	// kCloudsAsNow for a planet or a moon, so a saved map looks as it did; 0 for every other body. Its one place
	inline int CloudsWhenNotSaid(int kind)
	{
		return (kind == kPlanet || kind == kMoon) ? kCloudsAsNow : 0;
	}

	// UPDATING AN OLD RECORD (2026-12-08, asked that day: "We just update the chunks if possible/clear them if outdated"). The only place the older layouts
	// are known: Read takes layout 3 and later. A record of layout 1 or 2, its body as it is in the level, is written into out (room bytes) in layout 3:
	// its header's numbers as they were (a longer header's own numbers dropped), each body's numbers as they were, and what the old layout didn't hold as
	// that layout was always read: for layout 1, a circle (its farthest point its closest), a star at our sun's heat (a planet's or a moon's 0) and no
	// picture, and its real turn, which layout 1 never said, taken as its turn (at real speed: a layout-2 record must say one); for both, layout 3's
	// four numbers 0 (not said). The old bytes are hostile: their lengths, count and end are checked before
	// one is copied (nothing is read outside body[0] to body[bytes - 1]); every number is then the reader's to judge (the caller reads what this wrote).
	struct Updating
	{
		bool done;           // false: nothing written, why says why
		const char *why;
		int bytes;           // how many bytes were written
		int fromLayout;      // the layout it was
	};

	inline Updating Update(const unsigned char *body, int bytes, unsigned char *out, int room)
	{
		Updating updating = { false, "", 0, 0 };

		auto cant = [&](const char *why)
		{
			updating.done = false;
			updating.why = why;
			updating.bytes = 0;
			return updating;
		};

		if (!body || !out || bytes < 4)
		{
			return cant("too short to hold its version");
		}

		uint32_t const version = (uint32_t)NumberAt(body, 0);
		int const layout = (int)(version & 0xFFFFu);

		if ((version >> 16) != 0)
		{
			return cant("its breaking number is not 0");
		}

		if (layout < 1 || layout >= kLayout)
		{
			return cant(layout >= kLayout ? "it is this layout or a later one already: nothing to update" : "its layout is 0");
		}

		if (bytes < kHeaderBytes)
		{
			return cant("too short to hold its header");
		}

		int const headerBytes = NumberAt(body, kHeaderBytesAt);
		int const bodyBytes = NumberAt(body, kBodyBytesAt);
		int const count = NumberAt(body, kCountAt);
		int const least = (layout == 1) ? kLayout1BodyBytes : (layout == 2) ? kLayout2BodyBytes : (layout == 3) ? kLayout3BodyBytes
		                : (layout == 4) ? kLayout4BodyBytes : kLayout5BodyBytes;

		if (!Between(headerBytes, kHeaderBytes, kMostHeaderBytes))
		{
			return cant("its header says a length this AvPx can't read (under 88 bytes, or over 1024)");
		}

		if (!Between(bodyBytes, least, kMostBodyBytes))
		{
			return cant("it says a body's length this AvPx can't read (under its layout's, 100 bytes for layout 1, 132 for layout 2, 148 for layout 3, 152 for layout 4 and 160 for layout 5, or over 1024)");
		}

		if (!Between(count, 1, kMostBodies))
		{
			return cant("it has no bodies, or more than 16");
		}

		if ((int64_t)headerBytes + (int64_t)count * (int64_t)bodyBytes > (int64_t)bytes)
		{
			return cant("its bodies run past its end");
		}

		if (room < BytesWithNoRing(count))
		{
			return cant("there is no room to write it");
		}

		int const made = BytesWithNoRing(count);

		memset(out, 0, (size_t)made);
		memcpy(out, body, (size_t)kHeaderBytes);
		PutNumber(out, 0, kVersion);
		PutNumber(out, kHeaderBytesAt, kHeaderBytes);
		PutNumber(out, kBodyBytesAt, kBodyBytes);

		for (int which = 0; which < count; which++)
		{
			const unsigned char *const from = body + headerBytes + which * bodyBytes;
			unsigned char *const to = out + kHeaderBytes + which * kBodyBytes;

			if (layout == 1)
			{
				// every number layout 1 has, kind to axis tilt (its four spare numbers after them never read); then as layout 1 was always read
				memcpy(to, from, (size_t)kHeatAt);
				PutNumber(to, kHeatAt, (NumberAt(from, kKindAt) == kStar) ? kOurSunHeat : 0);
				PutNumber(to, kFarthestAt, NumberAt(from, kClosestAt));
				PutNumber(to, kRealTurnAt, (NumberAt(from, kClosestAt) > 0) ? NumberAt(from, kTurnAt) : 0);
			}
			else
			{
				// every number its layout has; what it didn't have (layout 3's four for a layout-2 body, layout 4's lock, layout 5's field) stays 0
				memcpy(to, from, (size_t)((layout == 2) ? kLayout2BodyBytes : (layout == 3) ? kLayout3BodyBytes : (layout == 4) ? kLayout4BodyBytes
				                          : kLayout5BodyBytes));
			}

			// layout 5's field, which no layout before it said: as a body starts with one (FieldWhenNotSaid). A layout-5 body's own is kept
			if (layout < 5 && FieldWhenNotSaid(NumberAt(to, kKindAt), NumberAt(to, kDayAt), NumberAt(to, kAirKindAt)))
			{
				PutNumber(to, kFieldAt, 1);
				PutNumber(to, kFieldStrengthAt, kEarthField);
			}

			// layout 6's cloud strength, which no older layout said: as a body starts with one (CloudsWhenNotSaid)
			PutNumber(to, kCloudStrengthAt, CloudsWhenNotSaid(NumberAt(to, kKindAt)));
		}

		updating.done = true;
		updating.bytes = made;
		updating.fromLayout = layout;
		return updating;
	}

	// THE SUMS, only for a system Read gave back as read. Nothing below checks a number again.

	// THE CLOCK. The system's time is kept as a whole number: its hundredths of an hour times the pace, which is the start's hundredths
	// times the pace plus the real milliseconds gone times 100 (a hundredth of an hour lasts pace / 100 real milliseconds). How far round a
	// turn of P hundredths a body is, is then that number taken modulo P times the pace, so it stays exact however long the game runs,
	// and only the last step is a fraction. The real milliseconds are held to 2^40 (about 35 years), so every sum stays inside 64 bits
	inline int64_t ClockAt(const System &system, uint64_t realMs)
	{
		uint64_t const held = (realMs > (1ULL << 40)) ? (1ULL << 40) : realMs;

		return (int64_t)system.start * (int64_t)system.pace + (int64_t)held * 100;
	}

	// How far round a turn of `hundredths` the clock is, 0 to under 1. A turn of 0 never moves
	inline double TurnedAt(const System &system, int64_t clock, int hundredths)
	{
		if (hundredths <= 0 || system.pace <= 0 || clock < 0)
		{
			return 0.0;
		}

		int64_t const whole = (int64_t)hundredths * (int64_t)system.pace;

		return (double)(clock % whole) / (double)whole;
	}

	// How far round a turn of `whole` clock steps the clock is, from -1/2 to 1/2, with the turn starting at the clock's `startStep`: as
	// TurnedAt, but a turn more than half gone is told as the part still to come, below 0. Worked out in whole numbers, so it stays exact
	// on both sides of the turn's start, which is a body's closest point (where a long thin orbit's sums need it most): a double near 1
	// holds only about 16 figures, and 1 less it would lose them
	inline double TurnedNearestAt(int64_t clock, int64_t startStep, int64_t whole)
	{
		if (whole <= 0 || clock < 0 || startStep < 0)
		{
			return 0.0;
		}

		int64_t const gone = (clock % whole + startStep % whole) % whole;

		return (2 * gone > whole) ? -(double)(whole - gone) / (double)whole : (double)gone / (double)whole;
	}

	// The system's hour, for the log
	inline double HoursAt(const System &system, int64_t clock)
	{
		return (system.pace > 0) ? (double)clock / (double)system.pace / 100.0 : 0.0;
	}

	struct Way
	{
		double x, y, z;
	};

	inline Way Plus(Way a, Way b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
	inline Way Minus(Way a, Way b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
	inline Way Times(Way a, double by) { return { a.x * by, a.y * by, a.z * by }; }
	// (DotOf, never Dot: the game's own avpx/engine/maths/inline.h makes Dot a macro, which would take this name's place)
	inline double DotOf(Way a, Way b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	inline double Length(Way a) { return sqrt(DotOf(a, a)); }

	double const kPi = 3.14159265358979323846;
	double const kDegree = kPi / 180.0;

	// A BODY'S CIRCLE, in the system's own frame (x and y on its flat, z up from it): the way from its middle to the circle's start, the way a
	// quarter turn on, and the way square to its circle. The circle leans by its tilt about the node line, which lies on the flat at the
	// node angle; a tilt over 90 degrees goes round the other way. These are the usual three of an orbit: node, tilt, and the angle from the node
	inline void CircleWays(const Body &body, Way *along, Way *quarter, Way *square)
	{
		double const node = (double)body.node / 100.0 * kDegree;
		double const tilt = (double)body.tilt / 100.0 * kDegree;

		*along = { cos(node), sin(node), 0.0 };
		*quarter = { -sin(node) * cos(tilt), cos(node) * cos(tilt), sin(tilt) };
		*square = { sin(node) * sin(tilt), -cos(node) * sin(tilt), cos(tilt) };
	}

	// A BODY'S ORBIT: an ellipse with its parent at one focus point, lying in the plane of its circle's ways above (CircleWays), turned in
	// that plane so its closest point lies its closest point's angle past the rising node. Its numbers, in kilometres:
	struct Orbit
	{
		double a;            // half its longest width: its closest and farthest distances added and halved
		double e;            // how stretched it is: 0 a circle, nearer 1 longer and thinner (the farthest less the closest, over the two added)
		double b;            // half its shortest width: the root of the closest times the farthest
		double closestKm;
		double farthestKm;
		Way closestWay;      // from its parent toward its closest point, one unit long
		Way aheadWay;        // a quarter turn on from that, the way it goes round, one unit long (crossed with closestWay: square to the orbit)
	};

	inline Orbit OrbitOf(const Body &body)
	{
		Way along, quarter, square;

		CircleWays(body, &along, &quarter, &square);

		double const turned = (double)body.closestAngle / 100.0 * kDegree;
		Orbit orbit;

		orbit.closestKm = (double)body.closest * 1000.0;
		orbit.farthestKm = (double)body.farthest * 1000.0;
		orbit.a = (orbit.closestKm + orbit.farthestKm) / 2.0;
		orbit.e = (orbit.a > 0.0) ? (orbit.farthestKm - orbit.closestKm) / (orbit.farthestKm + orbit.closestKm) : 0.0;
		orbit.b = sqrt(orbit.closestKm * orbit.farthestKm);
		orbit.closestWay = Plus(Times(along, cos(turned)), Times(quarter, sin(turned)));
		orbit.aheadWay = Plus(Times(along, -sin(turned)), Times(quarter, cos(turned)));
		return orbit;
	}

	// WHERE ON ITS ORBIT, by E (the "eccentric anomaly": the angle, at the ellipse's middle, of the point on the circle round the ellipse
	// that stands over the body). E = 0 is its closest point and pi its farthest; E from 0 to 2 pi draws the whole ellipse, evenly enough
	// to draw. The point, from its parent: a (cos E - e) along the closest way and b sin E along the ahead way. The first is written as
	// the closest distance less 2 a sin squared (E / 2), the same sum, so that nothing near 1 is taken from 1 on a long thin ellipse
	inline Way OnOrbit(const Orbit &orbit, double around)
	{
		double const half = sin(around / 2.0);

		return Plus(Times(orbit.closestWay, orbit.closestKm - 2.0 * orbit.a * half * half), Times(orbit.aheadWay, orbit.b * sin(around)));
	}

	// E for the point an angle past the closest point (the "true anomaly", in radians, as seen from the parent): the tangent of half E is
	// the root of the closest over the farthest times the tangent of half the angle. A circle gives the angle itself
	inline double AroundPast(const Orbit &orbit, double past)
	{
		return 2.0 * atan2(sqrt(orbit.closestKm) * sin(past / 2.0), sqrt(orbit.farthestKm) * cos(past / 2.0));
	}

	// The point on a body's orbit this many degrees past its rising node, from its parent: 0 is the rising node and 180 the falling one,
	// both on the system's flat, which is the node line's two ends. The editor draws them; its start angle is where it is at clock 0
	inline Way FromNode(const Body &body, double degrees)
	{
		Orbit const orbit = OrbitOf(body);

		return OnOrbit(orbit, AroundPast(orbit, (degrees - (double)body.closestAngle / 100.0) * kDegree));
	}

	// KEPLER'S EQUATION, M = E - e sin E. The part of its turn gone by, as an angle (M, the "mean anomaly", 0 to 2 pi), and how far round
	// its ellipse it is (E) are tied by it: that is the equal areas in equal times. Given M, E is found by HALVING: E - e sin E only grows
	// as E grows (its slope, 1 - e cos E, is never under 1 - e, which is over 0), and E is never more than e from M (sin E is never past
	// 1 either way), so the answer lies between M - e and M + e. Each step halves that span, keeping the half that holds it. Always
	// kKeplerSteps steps, so it can neither run away nor take longer on a hard orbit; the span ends 2e / 2^50 wide, under 2 x 10^-15 of a
	// radian, and E - e sin E then lands within 2 x 10^-15 of M. On a very stretched ellipse near its closest point the sum is flattest,
	// so there a rounding of M itself, in its last figure, moves E far more: M must come as exactly as it can, small on both sides of
	// the closest point, as PlacesAt gives it (TurnedNearestAt, whole numbers). The stated accuracy is then the place: within 10 m on the
	// most stretched orbit the record allows (star_system_test, the most stretched ellipse, 1.2 m measured; with M told from 0 to 2 pi
	// instead, its place one clock step before its closest point missed the mirror of the one after it by 542 m). A circle (e 0) gives M
	// itself
	int const kKeplerSteps = 50;

	inline double AroundFor(double mean, double e)
	{
		double low = mean - e;
		double high = mean + e;

		for (int step = 0; step < kKeplerSteps; step++)
		{
			double const middle = 0.5 * (low + high);

			if (middle - e * sin(middle) < mean)
			{
				low = middle;
			}
			else
			{
				high = middle;
			}
		}

		return 0.5 * (low + high);
	}

	// WHERE EVERY BODY IS, in kilometres from the system's middle, at this clock: its parent's place plus its own point on its orbit.
	// Where it starts is its start angle past its rising node, so its start angle less its closest point's angle past its closest point;
	// that gives its E there and, by Kepler's equation, the part of its turn already gone by at clock 0. Then the clock's own part of its
	// turn is added (TurnedNearestAt), and the E for that is where it is now. Parents are listed first, so one pass in order finds them all. A
	// body left out is put at the middle and never read
	inline void PlacesAt(const System &system, int64_t clock, Way *places)
	{
		for (int which = 0; which < system.count; which++)
		{
			Body const &one = system.bodies[which];

			places[which] = { 0.0, 0.0, 0.0 };

			if (!one.used)
			{
				continue;
			}

			Way const from = (one.parent >= 0) ? places[one.parent] : Way { 0.0, 0.0, 0.0 };

			if (one.closest == 0)
			{
				places[which] = from;
				continue;
			}

			// the start, as the clock step its turn would read had it started at its closest point (rounded to a whole step: a hundredth of
			// a real millisecond), so all the time from there on is whole numbers (TurnedNearestAt) and the part of its turn is exact near
			// its closest point. Read made sure a body on an orbit has a turn, and the pace is at least 10
			Orbit const orbit = OrbitOf(one);
			double const startAround = AroundPast(orbit, ((double)one.startAngle - (double)one.closestAngle) / 100.0 * kDegree);
			double startMean = fmod(startAround - orbit.e * sin(startAround), 2.0 * kPi);

			startMean = (startMean < 0.0) ? startMean + 2.0 * kPi : startMean;

			int64_t const whole = (int64_t)one.turn * (int64_t)system.pace;
			int64_t const startStep = (whole > 0) ? (int64_t)llround(startMean / (2.0 * kPi) * (double)whole) % whole : 0;
			double const mean = 2.0 * kPi * TurnedNearestAt(clock, startStep, whole);

			places[which] = Plus(from, OnOrbit(orbit, AroundFor(mean, orbit.e)));
		}
	}

	// HOW FAR ROUND ITS DAY BODY `which` HAS TURNED at this clock, in degrees, from its circle's start way (CircleWays' along) toward the
	// quarter way leaned by its axis tilt, as GroundAt turns the ground: by its day (TurnedAt). A TIDALLY LOCKED body (layout 4) has turned as
	// far as the way to its parent has gone round its axis, so its longitude 0 is always toward its parent (a body going round the middle faces
	// the middle: a binary's balance point). Its axis keeps its tilt, so over a turn its parent nods north and south by it. `places` from
	// PlacesAt at this clock, or null to work them out here
	inline double TurnedDegrees(const System &system, int64_t clock, int which, const Way *places)
	{
		Body const &one = system.bodies[which];

		if (!one.tidalLock)
		{
			return 360.0 * TurnedAt(system, clock, one.day);
		}

		Way own[kMostBodies];

		if (!places)
		{
			PlacesAt(system, clock, own);
			places = own;
		}

		Way along, quarter, square;

		CircleWays(one, &along, &quarter, &square);

		double const lean = (double)one.axisTilt / 100.0 * kDegree;
		Way const second = Plus(Times(quarter, cos(lean)), Times(square, sin(lean)));
		Way const toParent = Minus((one.parent >= 0) ? places[one.parent] : Way{ 0.0, 0.0, 0.0 }, places[which]);
		double const a = DotOf(toParent, along), b = DotOf(toParent, second);

		return (a * a + b * b > 0.0) ? atan2(b, a) / kDegree : 0.0;
	}

	// THE MAP'S OWN WAYS at this clock: up from the ground, east and north along it, and where the eye is. The body the map stands on spins
	// about its axis, which leans from square to its own circle by its axis tilt (about the circle's start way, so it keeps pointing the
	// same way in space as the body goes round: that gives seasons). It turns by its day, from the map's longitude at clock 0; east is the
	// way the ground moves, so the stars rise in the east (a tidally locked body turns with its parent instead: TurnedDegrees). The eye is
	// on the ground, half the body's width from its middle
	struct Ground
	{
		Way up, east, north;
		Way eye;
	};

	inline Ground GroundAt(const System &system, int64_t clock, const Way *places)
	{
		Body const &on = system.bodies[system.standsOn];
		Way along, quarter, square;

		CircleWays(on, &along, &quarter, &square);

		double const lean = (double)on.axisTilt / 100.0 * kDegree;
		Way const first = along;
		Way const second = Plus(Times(quarter, cos(lean)), Times(square, sin(lean)));
		Way const axis = Minus(Times(square, cos(lean)), Times(quarter, sin(lean)));

		double const round = ((double)system.longitude / 100.0 + TurnedDegrees(system, clock, system.standsOn, places)) * kDegree;
		double const latitude = (double)system.latitude / 100.0 * kDegree;
		Way const out = Plus(Times(first, cos(round)), Times(second, sin(round)));

		Ground ground;

		ground.up = Plus(Times(out, cos(latitude)), Times(axis, sin(latitude)));
		ground.east = Plus(Times(first, -sin(round)), Times(second, cos(round)));
		ground.north = Plus(Times(out, -sin(latitude)), Times(axis, cos(latitude)));
		ground.eye = Plus(places[system.standsOn], Times(ground.up, (double)on.sizeKm / 2.0));
		return ground;
	}

	// A way in the system's frame, as the game's world has it (SunSums::WayToSun): x east, y down, z north
	inline void InTheWorld(const Ground &ground, Way way, float *world)
	{
		world[0] = (float)DotOf(way, ground.east);
		world[1] = (float)-DotOf(way, ground.up);
		world[2] = (float)DotOf(way, ground.north);
	}

	// A STAR'S LIGHT where it shines, a number to compare stars by: its width over its distance, squared (how much of the sky it fills),
	// times its heat over our sun's to the fourth (how bright each bit of its face is: Stefan and Boltzmann's law). Real, for stars that
	// shine as hot balls do. Our sun from the Earth is (1,392,700 / 149,600,000) squared, 0.0000867. 0 for a distance that is 0 or not a
	// number
	inline double LightOf(const Body &star, double distanceKm)
	{
		if (!(distanceKm > 0.0))
		{
			return 0.0;
		}

		double const fills = (double)star.sizeKm / distanceKm;
		double const face = (double)star.heat / (double)kOurSunHeat;

		return fills * fills * face * face * face * face;
	}

	// THE STAR THAT LIGHTS A PLACE: the star or pulsar that gives that place the most light (LightOf), its number, and the way to it from
	// the place, one long; -1 and a way of 0s when none does (no star, or every one at the place itself). A black hole lights nothing (its
	// heat is 0), so it is never the one. A planet's or a moon's lamp on the sky (SkyFrom), and a ship's (sun_light.cpp, ShipNumbersFor)
	inline int LampAt(const System &system, const Way *places, Way at, Way *toLamp)
	{
		int lamp = -1;
		double most = 0.0;

		*toLamp = Way{ 0.0, 0.0, 0.0 };

		for (int star = 0; star < system.count && star < kMostBodies; star++)
		{
			Body const &one = system.bodies[star];

			if (!one.used || (one.kind != kStar && one.kind != kPulsar))
			{
				continue;
			}

			Way const way = Minus(places[star], at);
			double const apart = Length(way);
			double const light = LightOf(one, apart);

			if (light > most)
			{
				most = light;
				lamp = star;
				*toLamp = Times(way, 1.0 / apart);
			}
		}

		return lamp;
	}

	// THE SYSTEM'S OWN NUMBER (moved 2026-12-14 from the level editor's Sky Map, SkyMapBalls_Seed, so the game's sky round a ship draws the
	// same stars and gas clouds as Sky Map draws round the system: star_globe.h): FNV-1a over the bytes of its name, the same every run
	inline uint32_t GlobeSeedOf(const System &system)
	{
		uint32_t seed = 2166136261u;
		size_t const length = strnlen(system.name, sizeof(system.name));

		for (size_t i = 0; i < length; i++)
		{
			seed = (seed ^ (uint8_t)system.name[i]) * 16777619u;
		}

		return seed;
	}

	// THE SUN OF THE MAP: the star that gives the map the most light (LightOf) where the map is as the clock starts (ClockAt with no time
	// gone), the first of the brightest; picked once for a system, as it starts, and kept. It lights the map and casts its shadows (ruled
	// 2026-12-07: "the brighter one lights the map and casts the shadows"; brighter by width and heat, ruled 2026-12-08). -1 for none. eye: where the
	// map is, in the system's frame, when it is not on the body it stands on (a ship as the home: ship_record.h HomeGroundAt); null for the body's
	inline int SunOf(const System &system, const Way *eye = nullptr)
	{
		// a black hole is the sun whenever the system has one (layout 3: it may be nothing else), however bright its stars are
		for (int which = 0; which < system.count; which++)
		{
			if (system.bodies[which].used && system.bodies[which].kind == kBlackHole)
			{
				return which;
			}
		}

		Way places[kMostBodies];
		int64_t const clock = ClockAt(system, 0);

		PlacesAt(system, clock, places);

		Way const where = eye ? *eye : GroundAt(system, clock, places).eye;
		int sun = -1;
		double most = 0.0;

		for (int which = 0; which < system.count; which++)
		{
			Body const &one = system.bodies[which];

			if (!one.used || one.kind != kStar)
			{
				continue;
			}

			double const light = LightOf(one, Length(Minus(places[which], where)));

			if (sun < 0 || light > most)
			{
				sun = which;
				most = light;
			}
		}

		// A LONE PULSAR (asked 2026-12-14: "You pick the initial sun and pick pulsar, blackhole, red giant, etc"): with no star and no black hole,
		// the pulsar is the sun. Beside a star it never is: about 20 km across, it gives next to no light. With two or more and no star (2026-12-14:
		// a system may have any number of pulsars), the one giving the map the most light, the first of the brightest, as among stars
		for (int which = 0; which < system.count && (sun < 0 || system.bodies[sun].kind == kPulsar); which++)
		{
			Body const &one = system.bodies[which];

			if (!one.used || one.kind != kPulsar)
			{
				continue;
			}

			double const light = LightOf(one, Length(Minus(places[which], where)));

			if (sun < 0 || light > most)
			{
				sun = which;
				most = light;
			}
		}

		return sun;
	}

	// FOLDING A LEVEL'S OWN BLACK HOLE INTO ITS SYSTEM (2026-12-08). Before layout 3 a system's sun was made a black hole by the level's own sun
	// record (AVPXSUNS, its star BLACK HOLE). Now the hole is a body kind, so on a map with a system that sun becomes a body of kind kBlackHole (its
	// heat 0: it lights nothing), and the caller changes only the sun record's star field, from BLACK HOLE to the default (sun_settings.h kOurSun). Its
	// hole fields (the ring's tilt, the gas's turns, how strongly it bends) stay: they still shape the hole's look, and a body has no numbers of its own
	// for them. Possible only when the sun is clear: the brightest star at the clock's start (SunOf) with no other as bright, going round the middle
	// (as a black hole must). A system whose sun is a black hole already (layout 3) has nothing to fold: the sun record's BLACK HOLE only says so
	// again, and "" is given back with the system unchanged (the caller still makes the sun record's star the default, and paints the hole the
	// record's gas colour: under a BLACK HOLE record the record's colour wins, projload.cpp FoldTheLevelsHole). Gives back "" when folded, else
	// why it can't, with the system unchanged. A system for Read to judge again after
	inline const char *FoldTheHole(System *system)
	{
		for (int which = 0; which < system->count; which++)
		{
			if (system->bodies[which].used && system->bodies[which].kind == kBlackHole)
			{
				return "";
			}
		}

		Way places[kMostBodies];
		int64_t const clock = ClockAt(*system, 0);

		PlacesAt(*system, clock, places);

		Ground const ground = GroundAt(*system, clock, places);
		int sun = -1, asBright = 0;
		double most = 0.0;

		for (int which = 0; which < system->count; which++)
		{
			Body const &one = system->bodies[which];

			if (!one.used || one.kind != kStar)
			{
				continue;
			}

			double const light = LightOf(one, Length(Minus(places[which], ground.eye)));

			if (sun < 0 || light > most)
			{
				sun = which;
				most = light;
				asBright = 0;
			}
			else if (light == most)
			{
				asBright++;
			}
		}

		if (sun < 0)
		{
			return "the system has no star to be its black hole";
		}

		if (asBright > 0)
		{
			return "two stars are as bright as each other: which one is the black hole isn't clear";
		}

		if (system->bodies[sun].parent != -1)
		{
			return "its sun goes round another body, and a black hole goes round the middle";
		}

		system->bodies[sun].kind = kBlackHole;
		system->bodies[sun].heat = 0;
		return "";
	}

	// WHERE A PLANET'S OR A MOON'S PICTURE'S MIDDLE COLUMN FACES NOW, and a quarter turn east of that (moved here 2026-12-14 for the AvP port from
	// the editor's sky_map_balls.cpp WrapWays, so its Sky Map and the game's sky turn a picture the same way): two ways square to its axis, in
	// the system's frame, turned round the axis by how far through its day the clock is (TurnedAt; a body whose day is 0, as a moon's is,
	// turns once each time round its orbit, so it keeps one face to what it goes round). The column at the start of its day is the
	// system's x made square to the axis, or its y for an axis that nearly lies along x. false for no axis
	inline bool WrapWaysOf(const System &system, int64_t clock, int body, Way axis, Way *middle, Way *east)
	{
		double const length = sqrt(DotOf(axis, axis));

		if (!(length > 1e-9) || body < 0 || body >= kMostBodies)
		{
			return false;
		}

		Way const a = Times(axis, 1.0 / length);
		Way const from = { fabs(a.x) > 0.9 ? 0.0 : 1.0, fabs(a.x) > 0.9 ? 1.0 : 0.0, 0.0 };
		Way start = Minus(from, Times(a, DotOf(from, a)));

		start = Times(start, 1.0 / sqrt(DotOf(start, start)));

		Way const quarter = { a.y * start.z - a.z * start.y, a.z * start.x - a.x * start.z, a.x * start.y - a.y * start.x };
		Body const &one = system.bodies[body];

		// A TIDALLY LOCKED body's middle column faces its parent: the way to it, square to the axis (the same way GroundAt's longitude 0 is)
		if (one.tidalLock)
		{
			Way places[kMostBodies];

			PlacesAt(system, clock, places);

			Way const toParent = Minus((one.parent >= 0) ? places[one.parent] : Way{ 0.0, 0.0, 0.0 }, places[body]);
			Way const flat = Minus(toParent, Times(a, DotOf(toParent, a)));
			double const flatLength = sqrt(DotOf(flat, flat));

			if (flatLength > 1e-9)
			{
				*middle = Times(flat, 1.0 / flatLength);
				*east = { a.y * middle->z - a.z * middle->y, a.z * middle->x - a.x * middle->z, a.x * middle->y - a.y * middle->x };
				return true;
			}
		}

		double const turned = 2.0 * 3.14159265358979 * TurnedAt(system, clock, one.day > 0 ? one.day : one.turn);
		double const c = cos(turned), s = sin(turned);

		*middle = Plus(Times(start, c), Times(quarter, s));
		*east = Minus(Times(quarter, c), Times(start, s));
		return true;
	}

	// ONE BODY ON THE MAP'S SKY
	struct InTheSky
	{
		int body;            // which, from 0
		int kind;
		double bearing;      // round the horizon, 0 to under 360 degrees, from north toward east
		double height;       // above the horizon, in degrees; under 0 is below it
		double width;        // how wide it looks, in degrees: twice the angle whose sine is its half-width over its distance. Real
		double distanceKm;
		float way[3];        // the way to it in the game's world (x east, y down, z north)
		int lamp;            // a planet's or a moon's: the star that gives it the most light, from 0; -1 for a star
		float lightWay[3];   // and the way from it to that star, in the game's world; 0s for a star
		float axis[3];       // the way its spin axis points, in the game's world
		float ringAxis[3];   // and the way square to its ring's plane (RingAxisOf); its spin axis for a body with no ring
		float middle[3];     // a planet's or a moon's: the way its picture's middle column faces now, in the game's world (WrapWaysOf, added
		float east[3];       // 2026-12-14), and a quarter turn east of it; 0s for none
	};

	// THE WAY SQUARE TO A BODY'S RING, in the system's frame, one long: the body's spin axis leaned by the ring's tilt, toward the way round the axis that
	// tiltWay says, told from the body's own circle, which it always has: 0 the way a plus axis tilt leans it, 90 degrees its circle's start way. Both keep still in space, so the ring doesn't turn
	// with the body's day. With no tilt it is the axis: the ring lies over the equator
	inline Way RingAxisOf(const Body &one)
	{
		Way along, quarter, square;

		CircleWays(one, &along, &quarter, &square);

		double const lean = (double)one.axisTilt / 100.0 * kDegree;
		double const tilt = (double)one.ring.tilt / 100.0 * kDegree;
		double const round = (double)one.ring.tiltWay / 100.0 * kDegree;
		Way const axis = Minus(Times(square, cos(lean)), Times(quarter, sin(lean)));
		Way const leans = Times(Plus(Times(quarter, cos(lean)), Times(square, sin(lean))), -1.0);
		Way const toward = Plus(Times(leans, cos(round)), Times(along, sin(round)));

		return Plus(Times(axis, cos(tilt)), Times(toward, sin(tilt)));
	}

	// EVERY BODY ON THE MAP'S SKY at this clock, but the one the map stands on and any the eye would be inside: into out (room of them),
	// the farthest first, so a body drawn later in that order is nearer and covers the ones behind it. Gives back how many
	// The same from a ground given (a ship as the home: ship_record.h HomeGroundAt) and the body to leave out: the one the eye stands on, or -1
	// for none (a ship's eye is on no body). places are the bodies' (PlacesAt) at that clock
	inline int SkyFrom(const System &system, int64_t clock, const Way *places, const Ground &ground, int leaveOut, InTheSky *out, int room)
	{
		int count = 0;

		for (int which = 0; which < system.count && count < room; which++)
		{
			Body const &one = system.bodies[which];

			if (!one.used || which == leaveOut)
			{
				continue;
			}

			Way const toIt = Minus(places[which], ground.eye);
			double const distance = Length(toIt);
			double const half = (double)one.sizeKm / 2.0;

			// the eye inside it, or too close to say: never on the sky (written so a distance that is not a number is left out too)
			if (!(distance > half * 1.0001))
			{
				continue;
			}

			Way const way = Times(toIt, 1.0 / distance);
			double const up = DotOf(way, ground.up);
			InTheSky &sky = out[count];

			sky.body = which;
			sky.kind = one.kind;
			sky.height = asin((up > 1.0) ? 1.0 : (up < -1.0) ? -1.0 : up) / kDegree;
			sky.bearing = atan2(DotOf(way, ground.east), DotOf(way, ground.north)) / kDegree;
			sky.bearing = (sky.bearing < 0.0) ? sky.bearing + 360.0 : sky.bearing;
			sky.width = 2.0 * asin(half / distance) / kDegree;
			sky.distanceKm = distance;
			InTheWorld(ground, way, sky.way);

			Way along, quarter, square;

			CircleWays(one, &along, &quarter, &square);

			double const lean = (double)one.axisTilt / 100.0 * kDegree;

			Way const spin = Minus(Times(square, cos(lean)), Times(quarter, sin(lean)));

			InTheWorld(ground, spin, sky.axis);
			InTheWorld(ground, RingAxisOf(one), sky.ringAxis);

			// its picture's ways (WrapWaysOf): a planet's or a moon's, 0s for any other
			Way middle = { 0.0, 0.0, 0.0 }, east = { 0.0, 0.0, 0.0 };

			if ((one.kind == kPlanet || one.kind == kMoon) && !WrapWaysOf(system, clock, which, spin, &middle, &east))
			{
				middle = east = Way{ 0.0, 0.0, 0.0 };
			}

			InTheWorld(ground, middle, sky.middle);
			InTheWorld(ground, east, sky.east);

			sky.lamp = -1;
			sky.lightWay[0] = sky.lightWay[1] = sky.lightWay[2] = 0.0f;

			// the star that gives it the most light (LightOf), for a planet or a moon. A pulsar is a star and can light it; a black hole lights nothing
			// (its heat is 0), so it is never a lamp
			if (one.kind == kPlanet || one.kind == kMoon)
			{
				Way toLamp;

				sky.lamp = LampAt(system, places, places[which], &toLamp);

				if (sky.lamp >= 0)
				{
					InTheWorld(ground, toLamp, sky.lightWay);
				}
			}

			count++;
		}

		// the farthest first: a few bodies, so the plainest sort
		for (int i = 1; i < count; i++)
		{
			for (int j = i; j > 0 && out[j].distanceKm > out[j - 1].distanceKm; j--)
			{
				InTheSky const swap = out[j];

				out[j] = out[j - 1];
				out[j - 1] = swap;
			}
		}

		return count;
	}

	// HOW MUCH OF A SUN IS COVERED (ruling 3, 2026-12-07: "a moon in front of a sun dims the map's light by the part it covers"): the part
	// of the sun's disc on the sky (sky[sunEntry], at its true width) that bodies NEARER than it cover, 0 to 1. Found by looking: a grid of
	// kCoverSamples by kCoverSamples points is laid across the sun's disc, on the flat square to the way to it (where a circle round that way
	// stays a circle), and each point inside the disc counts as covered when it lies on any nearer body's disc, so two bodies over the same
	// part count it once. Good to about one point in a hundred at the edges (star_system_test, HOW MUCH OF A SUN IS COVERED). A body that
	// can't reach the disc (its middle farther off than the two half-widths added) is passed over first, so a sky with nothing near its sun
	// costs nothing.
	int const kCoverSamples = 96;

	inline double SunCovered(const InTheSky *sky, int count, int sunEntry)
	{
		if (!sky || sunEntry < 0 || sunEntry >= count)
		{
			return 0.0;
		}

		InTheSky const &sun = sky[sunEntry];
		double const sunRadius = sun.width / 2.0 * kDegree;

		if (!(sunRadius > 0.0 && sunRadius < 1.5))
		{
			return 0.0;
		}

		auto wayOf = [](const InTheSky &body) { return Way { body.way[0], body.way[1], body.way[2] }; };
		auto apart = [](Way a, Way b) { double const dot = DotOf(a, b); return acos(dot > 1.0 ? 1.0 : dot < -1.0 ? -1.0 : dot); };
		Way const toSun = wayOf(sun);

		// the nearer bodies that reach its disc: their ways, and the cosine of their half-widths
		Way nearWays[kMostBodies];
		double nearReach[kMostBodies];
		int nearCount = 0;

		for (int which = 0; which < count && nearCount < kMostBodies; which++)
		{
			InTheSky const &body = sky[which];
			double const radius = body.width / 2.0 * kDegree;

			if (which == sunEntry || !(body.distanceKm < sun.distanceKm) || !(radius > 0.0) || !(apart(wayOf(body), toSun) < sunRadius + radius))
			{
				continue;
			}

			nearWays[nearCount] = wayOf(body);
			nearReach[nearCount] = cos(radius);
			nearCount++;
		}

		if (nearCount == 0)
		{
			return 0.0;
		}

		// two ways across the sun's disc, square to the way to it and to each other
		Way const helper = (fabs(toSun.y) < 0.9) ? Way { 0.0, 1.0, 0.0 } : Way { 1.0, 0.0, 0.0 };
		Way across = { helper.y * toSun.z - helper.z * toSun.y, helper.z * toSun.x - helper.x * toSun.z, helper.x * toSun.y - helper.y * toSun.x };

		across = Times(across, 1.0 / Length(across));

		Way const up = { toSun.y * across.z - toSun.z * across.y, toSun.z * across.x - toSun.x * across.z, toSun.x * across.y - toSun.y * across.x };
		double const flatRadius = tan(sunRadius);
		int inside = 0, covered = 0;

		for (int row = 0; row < kCoverSamples; row++)
		{
			for (int column = 0; column < kCoverSamples; column++)
			{
				double const x = (column + 0.5) / kCoverSamples * 2.0 - 1.0;
				double const y = (row + 0.5) / kCoverSamples * 2.0 - 1.0;

				if (x * x + y * y > 1.0)
				{
					continue;
				}

				inside++;

				Way point = Plus(toSun, Plus(Times(across, x * flatRadius), Times(up, y * flatRadius)));

				point = Times(point, 1.0 / Length(point));

				// (each, never "near": the game's own code makes near a macro, as it does far, min and max)
				for (int each = 0; each < nearCount; each++)
				{
					if (DotOf(point, nearWays[each]) > nearReach[each])
					{
						covered++;
						break;
					}
				}
			}
		}

		return (inside > 0) ? (double)covered / (double)inside : 0.0;
	}
}
