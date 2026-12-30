// star_system_test.cpp: tries the reader of avpx/game/weather-water/star_system.h, a level's star system (its record AVPXSYST), on hostile bytes (Tao 3), and
// its sums on known answers. Written 2026-12-08 for the AvP port.
//
// THE SUMS (TestTheSums): a circle is where layout 1's circle was; a known ellipse is at its closest point, its farthest, and 90 degrees
// past its closest at the time Kepler's equation gives; a tilted one crosses the flat at its two nodes, at the right distances; the most
// stretched ellipse the ranges allow is solved to the stated accuracy, and gives a place in range at every clock; a star's light is its
// width over its distance squared times its heat over our sun's to the fourth; and the map's sun is the brightest star at the clock's
// start (the near small star of a wide pair, a small hot star over a big cool one, and of two equal ones the nearer).
//
// Tried: a good record of four bodies (two stars round the middle, a giant round both, a moon round the giant, the map on the moon),
// written by Write in layout 2 (each body's heat, farthest point, closest point's angle and picture name) and read back unchanged; then
// rows of HOSTILE records, each one rule broken, each naming its reason: too short for its version or its header, a layout of 0, a
// breaking number newer than this game knows, a header or a body that says a length it can't be (for its own layout), no bodies or too
// many, bodies past the record's end, a bad name (empty, not ending, a byte after its end, a letter that isn't plain), the system's
// version under 0, the map past a pole or off its longitude, the clock under 0 or too far on, the pace too slow or too fast, the map on a
// body it doesn't have, a parent that is the body itself or comes after it, a size, a colour, a closest or farthest point, a turn, a
// day, an angle, a tilt or a heat out of its range (a float's "not a number" bits among them), a farthest point nearer than the closest,
// a closest point of 0 round a body or with a farthest point over it, a closest point that doesn't clear its parent (and one that only
// touches it), a body on an orbit that takes no time to go round it, a real turn (Kepler's, as said) under the turn or over 100 times it
// or not said, a body standing still with a real turn, a planet's or a moon's heat, a bad picture name, the map on a star,
// on a body that doesn't spin, or on a body of a kind this game doesn't know, and a system with no star. Each must be LEFT OUT WHOLE,
// with its words and nothing kept. Then what is read in spite of the unknown: a body of a later kind and one going round it left out and
// counted, the rest read; a layout-1 record read as circles, each star at our sun's heat, no pictures; a later layout's longer header and
// bodies stepped over; bytes after the record's end; every length of the good record cut short refused; and 40,000 records of changed
// and random bytes, each either left out or read with every number in its range, its upper bound too.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "star_system.h"

static int checksDone = 0;
static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	checksDone++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static void Name(char *field, const char *name)
{
	memset(field, 0, StarSystem::kNameBytes);
	memcpy(field, name, strlen(name));
}

static StarSystem::Body MakeBody(int kind, const char *name, int parent, int sizeKm, int red, int green, int blue, int radius, int turn, int day,
                                 int startAngle, int tilt, int node, int axisTilt)
{
	StarSystem::Body body;

	memset(&body, 0, sizeof(body));
	body.kind = kind;
	Name(body.name, name);
	body.parent = parent;
	body.sizeKm = sizeKm;
	body.red = red;
	body.green = green;
	body.blue = blue;
	body.closest = radius;
	body.farthest = radius;
	body.turn = turn;
	body.day = day;
	body.startAngle = startAngle;
	body.tilt = tilt;
	body.node = node;
	body.axisTilt = axisTilt;
	body.heat = (kind == StarSystem::kStar) ? StarSystem::kOurSunHeat : 0;
	body.realTurn = (radius > 0) ? turn : 0;   // at real speed (a body standing still has none)
	body.used = true;
	return body;
}

static void Picture(StarSystem::Body *body, const char *name)
{
	memset(body->picture, 0, sizeof(body->picture));
	memcpy(body->picture, name, strlen(name));
}

// THE GOOD SYSTEM: two stars half a turn apart round the middle (the second smaller and cooler), a giant round both on a slight ellipse
// with a picture, going round twice as fast as real, and a moon round the giant that the map stands on, on an ellipse of its own with a
// picture
static StarSystem::System GoodSystem()
{
	StarSystem::System system;

	memset(&system, 0, sizeof(system));
	Name(system.name, "A TEST SYSTEM");
	system.systemVersion = 3;
	system.count = 4;
	system.standsOn = 3;
	system.latitude = 1000;
	system.longitude = 23500;
	system.start = 4000;
	system.pace = 1000;
	system.bodies[0] = MakeBody(StarSystem::kStar, "STAR ONE", -1, 1500000, 255, 237, 222, 15500, 114300, 0, 0, 0, 0, 0);
	system.bodies[1] = MakeBody(StarSystem::kStar, "STAR TWO", -1, 700000, 255, 190, 110, 29500, 114300, 0, 18000, 0, 0, 0);
	system.bodies[2] = MakeBody(StarSystem::kPlanet, "THE GIANT", -1, 140000, 214, 186, 148, 180000, 910300, 990, 9000, 0, 0, 0);
	system.bodies[3] = MakeBody(StarSystem::kMoon, "THE MOON", 2, 5268, 150, 140, 130, 1070, 17170, 17170, 0, 800, 0, 0);
	system.bodies[1].heat = 4400;
	system.bodies[2].farthest = 190000;
	system.bodies[2].closestAngle = 4500;
	system.bodies[2].realTurn = 2 * 910300;   // the giant goes round twice as fast as Kepler's law has it
	Picture(&system.bodies[2], "gas-giant");
	system.bodies[3].farthest = 1200;
	system.bodies[3].closestAngle = 27000;
	Picture(&system.bodies[3], "moon");
	system.bodies[2].cloudStrength = StarSystem::kCloudsAsNow;   // layout 6: as a planet and a moon start (CloudsWhenNotSaid)
	system.bodies[3].cloudStrength = StarSystem::kCloudsAsNow;
	return system;
}

static std::vector<unsigned char> Bytes(const StarSystem::System &system)
{
	std::vector<unsigned char> bytes((size_t)StarSystem::BytesFor(system));
	int const wrote = StarSystem::Write(system, bytes.data(), (int)bytes.size());

	bytes.resize((size_t)wrote);
	return bytes;
}

static bool SameBody(const StarSystem::Body &a, const StarSystem::Body &b)
{
	return a.kind == b.kind && memcmp(a.name, b.name, StarSystem::kNameBytes) == 0 && a.parent == b.parent && a.sizeKm == b.sizeKm && a.red == b.red
		&& a.green == b.green && a.blue == b.blue && a.closest == b.closest && a.farthest == b.farthest && a.turn == b.turn && a.day == b.day
		&& a.startAngle == b.startAngle && a.closestAngle == b.closestAngle && a.tilt == b.tilt && a.node == b.node && a.axisTilt == b.axisTilt
		&& a.heat == b.heat && a.realTurn == b.realTurn && memcmp(a.picture, b.picture, StarSystem::kPictureNameBytes) == 0 && a.used == b.used
		&& a.pulseTurns == b.pulseTurns && a.beams == b.beams && a.airKind == b.airKind && a.airTint == b.airTint
		&& a.tidalLock == b.tidalLock && a.field == b.field && a.fieldStrength == b.fieldStrength && a.cloudStrength == b.cloudStrength && StarSystem::SameRing(a.ring, b.ring);
}

static bool SameSystem(const StarSystem::System &a, const StarSystem::System &b)
{
	if (memcmp(a.name, b.name, StarSystem::kNameBytes) != 0 || a.systemVersion != b.systemVersion || a.count != b.count || a.standsOn != b.standsOn
		|| a.latitude != b.latitude || a.longitude != b.longitude || a.start != b.start || a.pace != b.pace)
	{
		return false;
	}

	for (int which = 0; which < a.count; which++)
	{
		if (!SameBody(a.bodies[which], b.bodies[which]))
		{
			return false;
		}
	}

	return true;
}

// Nothing kept of a record left out: every byte of the system is 0
static bool NothingKept(const StarSystem::System &system)
{
	unsigned char const *const bytes = reinterpret_cast<const unsigned char *>(&system);

	for (size_t at = 0; at < sizeof(system); at++)
	{
		if (bytes[at] != 0)
		{
			return false;
		}
	}

	return true;
}

static void Put(std::vector<unsigned char> &bytes, int at, int32_t number)
{
	StarSystem::PutNumber(bytes.data(), at, number);
}

// Where body `which` starts in a record of this layout
static int BodyAt(int which)
{
	return StarSystem::kHeaderBytes + which * StarSystem::kBodyBytes;
}

static void TestTheGoodRecord()
{
	printf("THE GOOD RECORD\n");

	StarSystem::System const system = GoodSystem();
	std::vector<unsigned char> const bytes = Bytes(system);
	StarSystem::System read;
	StarSystem::Reading const reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &read);

	Check(bytes.size() == 744, "four bodies are written in 88 + 4 x 164 = 744 bytes (layout 6)");
	Check(StarSystem::NumberAt(bytes.data(), 0) == 6, "its version is layout 6, breaking number 0");
	Check(reading.read && std::string(reading.why).empty() && reading.leftOut == 0, "it is read, with no words and nothing left out");
	Check(SameSystem(read, system), "every number and name is read back as written");
	Check(StarSystem::SunOf(read) == 0, "its wider, hotter star is the map's sun");

	// THE REAL TURN, said in the record: the giant's turn is 9,103 hours and its real one 18,206, so it goes round twice as fast as real;
	// the stars at real speed. And the proof's pair 25 million km apart: a turn of 42.35 hours, 473.4 by Kepler's law, 11.18 times
	StarSystem::Body pair = read.bodies[0];

	pair.turn = 4235;
	pair.realTurn = 47340;
	Check(read.bodies[2].realTurn == 1820600 && StarSystem::RealTurnHours(read.bodies[2]) == 18206.0 && StarSystem::SpeedUp(read.bodies[2]) == 2.0
	      && StarSystem::SpeedUp(read.bodies[0]) == 1.0, "the giant's real turn read back, 18,206 hours, 2 times faster than real; a star at real speed, 1");
	Check(fabs(StarSystem::SpeedUp(pair) - 11.178276) < 1e-6 && StarSystem::RealTurnHours(pair) == 473.4,
	      "a turn of 42.35 hours that Kepler's law has at 473.4: 11.18 times faster than real");

	// Write's own limits
	std::vector<unsigned char> small(679);
	StarSystem::System tooMany = system;

	tooMany.count = StarSystem::kMostBodies + 1;
	Check(StarSystem::Write(system, small.data(), (int)small.size()) == 0, "Write with a byte too little room writes nothing");
	Check(StarSystem::Write(tooMany, small.data(), (int)small.size()) == 0, "Write of 17 bodies writes nothing");
}

// ONE HOSTILE RECORD: the good one with one rule broken, left out whole with these words
struct Hostile
{
	const char *reason;                                       // what this row tries
	std::function<void(std::vector<unsigned char> &)> make;   // changes the good record's bytes
	const char *why;                                          // the reader's words for it
};

static void TestHostileRecords()
{
	printf("HOSTILE RECORDS, each left out whole with its words\n");

	char const *const kVersionWords = "too short to hold its version";
	char const *const kOlderWords = "its layout is older than 6: it has to be updated first (StarSystem::Update)";
	char const *const kHeaderWords = "too short to hold its header";
	char const *const kHeaderLength = "its header says a length this AvPx can't read (under this layout's 88 bytes, or over 1024)";
	char const *const kBodyLength = "it says a body's length this AvPx can't read (under layout 6's 164 bytes, or over 1024)";
	char const *const kCountWords = "it has no bodies, or more than 16";
	char const *const kPastEnd = "its bodies run past its end";
	char const *const kNameWords = "its name is empty, doesn't end inside its 32 bytes, or holds a letter that isn't plain";
	char const *const kBodyName = "a body's name is empty, doesn't end inside its 32 bytes, or holds a letter that isn't plain";
	char const *const kParentWords = "a body's parent is not the middle or a body listed before it";
	char const *const kSizeWords = "a body's size is not 1 to 2,000,000,000 kilometres";
	char const *const kColourWords = "a body's colour is not 0 to 255";
	char const *const kClosestWords = "a body's closest point is under 0, or farther than 2,000,000,000 thousand kilometres";
	char const *const kFarthestWords = "a body's farthest point is nearer than its closest, or farther than 2,000,000,000 thousand kilometres";
	char const *const kClearWords = "a body's closest point doesn't clear its parent";
	char const *const kTurnWords = "a body's turn or day is under 0, or past 20 million hours";
	char const *const kAngleWords = "a body's start, node or closest point's angle is not 0 to 359.99 degrees";
	char const *const kTiltWords = "a body's tilt is not -180 to 180 degrees";
	char const *const kStarHeat = "a star's heat is not 1,000 to 100,000 kelvin";
	char const *const kOtherHeat = "a planet's or a moon's heat is not 0 (only a star's is read)";
	char const *const kPictureWords = "a body's picture name is not 1 to 31 of a-z, 0-9 and -, then zeros, or is a device's name";
	char const *const kRealTurnWords = "a body's real turn is under its turn, over 100 times it, or past 20 million hours";
	char const *const kUnknownUnder = "the map stands on a body of a kind this AvPx doesn't know, or on one going round such a body";
	int32_t const kNotANumber = 0x7FC00000;   // a float's "not a number", as bits: 2,143,289,344 as a whole number
	int const kMoon = BodyAt(3);
	int const kGiant = BodyAt(2);

	std::vector<Hostile> const rows =
	{
		{ "no bytes at all", [](std::vector<unsigned char> &b) { b.clear(); }, kVersionWords },
		{ "3 bytes: a version cut short", [](std::vector<unsigned char> &b) { b.resize(3); }, kVersionWords },
		{ "a version of 0", [](std::vector<unsigned char> &b) { Put(b, 0, 0); }, kOlderWords },
		{ "layout 0 with a breaking number of 1 (the breaking number is looked at first)", [](std::vector<unsigned char> &b) { Put(b, 0, 0x00010000); }, "its breaking number is newer than this AvPx knows" },
		{ "a layout-2 record (Read takes layout 3 and later: an older one is updated first)", [](std::vector<unsigned char> &b) { Put(b, 0, 2); }, kOlderWords },
		{ "a layout-1 record", [](std::vector<unsigned char> &b) { Put(b, 0, 1); }, kOlderWords },
		{ "a breaking number of 1 (a later game's record this one must not guess at)", [](std::vector<unsigned char> &b) { Put(b, 0, 0x00010001); },
		  "its breaking number is newer than this AvPx knows" },
		{ "the highest breaking number there is", [](std::vector<unsigned char> &b) { Put(b, 0, (int32_t)0xFFFF0001u); },
		  "its breaking number is newer than this AvPx knows" },
		{ "87 bytes: a header cut short", [](std::vector<unsigned char> &b) { b.resize(87); }, kHeaderWords },
		{ "a header that says 87 bytes, under this layout's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, 87); }, kHeaderLength },
		{ "a header that says 1025 bytes, over the most", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, 1025); }, kHeaderLength },
		{ "a header that says the least number there is", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, INT_MIN); }, kHeaderLength },
		{ "a body that says 163 bytes, under layout 6's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 163); }, kBodyLength },
		{ "a body that says 160 bytes, layout 5's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 160); }, kBodyLength },
		{ "a body that says 152 bytes, layout 4's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 152); }, kBodyLength },
		{ "a body that says 148 bytes, layout 3's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 148); }, kBodyLength },
		{ "a layout-3 body that says 132 bytes, layout 2's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 132); }, kBodyLength },
		{ "a body that says 1025 bytes, over the most", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 1025); }, kBodyLength },
		{ "a body that says -1 bytes", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, -1); }, kBodyLength },
		{ "no bodies", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kCountAt, 0); }, kCountWords },
		{ "17 bodies, over the most", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kCountAt, 17); }, kCountWords },
		{ "-1 bodies", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kCountAt, -1); }, kCountWords },
		{ "the most bodies a number can say", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kCountAt, INT_MAX); }, kCountWords },
		{ "the record a byte short of its four bodies", [](std::vector<unsigned char> &b) { b.pop_back(); }, kPastEnd },
		{ "five bodies said, four there", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kCountAt, 5); }, kPastEnd },
		{ "the longest header and 16 of the longest bodies said, in a short record (the sum made in 64 bits)", [](std::vector<unsigned char> &b)
		  { Put(b, StarSystem::kHeaderBytesAt, 1024); Put(b, StarSystem::kBodyBytesAt, 1024); Put(b, StarSystem::kCountAt, 16); }, kPastEnd },
		{ "the system's name empty", [](std::vector<unsigned char> &b) { memset(b.data() + StarSystem::kNameAt, 0, 32); }, kNameWords },
		{ "the system's name with no 0 in its 32 bytes", [](std::vector<unsigned char> &b) { memset(b.data() + StarSystem::kNameAt, 'A', 32); }, kNameWords },
		{ "the system's name with a byte after its end", [](std::vector<unsigned char> &b) { b[StarSystem::kNameAt + 31] = 'X'; }, kNameWords },
		{ "the system's name with a control letter in it", [](std::vector<unsigned char> &b) { b[StarSystem::kNameAt + 1] = 1; }, kNameWords },
		{ "the system's name with a letter past the plain ones", [](std::vector<unsigned char> &b) { b[StarSystem::kNameAt + 1] = 0xE9; }, kNameWords },
		{ "the system's version -1", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kSystemVersionAt, -1); }, "its system's version is under 0" },
		{ "the map at latitude 90.01, past the north pole", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kLatitudeAt, 9001); },
		  "the map's latitude is past a pole" },
		{ "the map at latitude -90.01, past the south pole", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kLatitudeAt, -9001); },
		  "the map's latitude is past a pole" },
		{ "the map at longitude -0.01", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kLongitudeAt, -1); },
		  "the map's longitude is not 0 to 359.99 degrees" },
		{ "the map at longitude 360", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kLongitudeAt, 36000); },
		  "the map's longitude is not 0 to 359.99 degrees" },
		{ "the clock's start -1", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kStartAt, -1); },
		  "its clock's start is under 0, or past 20 million hours" },
		{ "the clock's start a hundredth past the most", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kStartAt, 2000000001); },
		  "its clock's start is under 0, or past 20 million hours" },
		{ "a pace of 0 (a divide by nothing)", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kPaceAt, 0); },
		  "its pace is not 10 to 3,600,000 milliseconds a system hour" },
		{ "a pace of 9, under the fewest", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kPaceAt, 9); },
		  "its pace is not 10 to 3,600,000 milliseconds a system hour" },
		{ "a pace of 3,600,001, past real time", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kPaceAt, 3600001); },
		  "its pace is not 10 to 3,600,000 milliseconds a system hour" },
		{ "the map on body -1", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kStandsOnAt, -1); }, "the map stands on a body it doesn't have" },
		{ "the map on body 4 of four (0 to 3)", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kStandsOnAt, 4); }, "the map stands on a body it doesn't have" },
		{ "the moon its own parent (a loop)", [=](std::vector<unsigned char> &b) { Put(b, kMoon + StarSystem::kParentAt, 3); }, kParentWords },
		{ "the giant going round the moon listed after it (a loop)", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kParentAt, 3); }, kParentWords },
		{ "a parent of -2", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kParentAt, -2); }, kParentWords },
		{ "a body's name empty", [=](std::vector<unsigned char> &b) { memset(b.data() + kGiant + StarSystem::kBodyNameAt, 0, 32); }, kBodyName },
		{ "a body's name with no 0 in its 32 bytes", [=](std::vector<unsigned char> &b) { memset(b.data() + kGiant + StarSystem::kBodyNameAt, 'G', 32); }, kBodyName },
		{ "a body's name with a byte after its end", [=](std::vector<unsigned char> &b) { b[kGiant + StarSystem::kBodyNameAt + 30] = 'X'; }, kBodyName },
		{ "a body's size 0", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kSizeAt, 0); }, kSizeWords },
		{ "a body's size -5", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kSizeAt, -5); }, kSizeWords },
		{ "a body's size one past the most", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kSizeAt, 2000000001); }, kSizeWords },
		{ "a body's size a float's not-a-number bits", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kSizeAt, kNotANumber); }, kSizeWords },
		{ "a body's red 256", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kRedAt, 256); }, kColourWords },
		{ "a body's green -1", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kGreenAt, -1); }, kColourWords },
		{ "a body's blue the least number there is", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kBlueAt, INT_MIN); }, kColourWords },
		{ "a closest point of -1", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kClosestAt, -1); }, kClosestWords },
		{ "a closest point one past the most", [=](std::vector<unsigned char> &b)
		  { Put(b, kGiant + StarSystem::kClosestAt, 2000000001); Put(b, kGiant + StarSystem::kFarthestAt, 2000000001); }, kClosestWords },
		{ "a closest point of a float's not-a-number bits", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kClosestAt, kNotANumber); },
		  kClosestWords },
		{ "a farthest point a thousand km nearer than the closest (179,999 under 180,000)", [=](std::vector<unsigned char> &b)
		  { Put(b, kGiant + StarSystem::kFarthestAt, 179999); }, kFarthestWords },
		{ "a farthest point of -1", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kFarthestAt, -1); }, kFarthestWords },
		{ "a farthest point one past the most", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kFarthestAt, 2000000001); }, kFarthestWords },
		{ "a farthest point of a float's not-a-number bits", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kFarthestAt, kNotANumber); },
		  kFarthestWords },
		{ "the moon's closest point 0 round the giant (in its middle)", [=](std::vector<unsigned char> &b) { Put(b, kMoon + StarSystem::kClosestAt, 0); },
		  "a body's closest point is 0 round another body: it would pass through its middle" },
		{ "a star's closest point 0 round the middle, its farthest 15,500 (through the middle)", [](std::vector<unsigned char> &b)
		  { Put(b, BodyAt(0) + StarSystem::kClosestAt, 0); }, "a body's closest point is 0 but its farthest isn't: it would fall through the middle" },
		{ "the moon's closest point inside the giant (70,000 km from its middle, the giant 140,000 km wide)", [=](std::vector<unsigned char> &b)
		  { Put(b, kMoon + StarSystem::kClosestAt, 70); }, kClearWords },
		{ "the moon's closest point only touching the giant (73,000 km = 70,000 + 3,000)", [=](std::vector<unsigned char> &b)
		  { Put(b, kMoon + StarSystem::kClosestAt, 73); Put(b, kMoon + StarSystem::kSizeAt, 6000); }, kClearWords },
		{ "a turn of -1", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kTurnAt, -1); }, kTurnWords },
		{ "a turn one past the most", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kTurnAt, 2000000001); }, kTurnWords },
		{ "a day of -1", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kDayAt, -1); }, kTurnWords },
		{ "a day one past the most (2,000,000,001 hundredths)", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kDayAt, 2000000001); },
		  kTurnWords },
		{ "a body on an orbit with a turn of 0", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kTurnAt, 0); },
		  "a body on an orbit takes no time to go round it" },
		// a body going round the middle must clear one standing still there, as a body clears its parent: the first star made to stand
		// still at the middle (1,500,000 km wide), and the giant (140,000 km) going round it 500,000 km out, inside it (an endless night
		// with nothing said, before); then only touching it (820,000 km = 750,000 + 70,000); then the still body listed AFTER the one
		// going round it: the second star (700,000 km) still, the first going round it 1,000,000 km out, inside it
		{ "the giant going round the middle inside a star standing still there", [=](std::vector<unsigned char> &b)
		  { Put(b, BodyAt(0) + StarSystem::kClosestAt, 0); Put(b, BodyAt(0) + StarSystem::kFarthestAt, 0); Put(b, BodyAt(0) + StarSystem::kRealTurnAt, 0);
		    Put(b, kGiant + StarSystem::kClosestAt, 500); }, "a body going round the middle comes inside a body standing still there" },
		{ "the giant going round the middle only touching a star standing still there", [=](std::vector<unsigned char> &b)
		  { Put(b, BodyAt(0) + StarSystem::kClosestAt, 0); Put(b, BodyAt(0) + StarSystem::kFarthestAt, 0); Put(b, BodyAt(0) + StarSystem::kRealTurnAt, 0);
		    Put(b, kGiant + StarSystem::kClosestAt, 820); }, "a body going round the middle comes inside a body standing still there" },
		{ "a star going round the middle inside a star standing still there, listed after it", [](std::vector<unsigned char> &b)
		  { Put(b, BodyAt(1) + StarSystem::kClosestAt, 0); Put(b, BodyAt(1) + StarSystem::kFarthestAt, 0); Put(b, BodyAt(1) + StarSystem::kRealTurnAt, 0);
		    Put(b, BodyAt(0) + StarSystem::kClosestAt, 1000); }, "a body going round the middle comes inside a body standing still there" },
		{ "a real turn one hundredth of an hour under its turn (slowed, not sped up)", [=](std::vector<unsigned char> &b)
		  { Put(b, kGiant + StarSystem::kRealTurnAt, 910299); }, kRealTurnWords },
		{ "a real turn one past 100 times its turn (sped up more than 100 times)", [=](std::vector<unsigned char> &b)
		  { Put(b, kGiant + StarSystem::kRealTurnAt, 91030001); }, kRealTurnWords },
		{ "a real turn of 0 (not said, which layout 2 must say)", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kRealTurnAt, 0); },
		  kRealTurnWords },
		{ "a real turn of -1", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kRealTurnAt, -1); }, kRealTurnWords },
		{ "a real turn of a float's not-a-number bits", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kRealTurnAt, kNotANumber); },
		  kRealTurnWords },
		{ "a real turn past the most (a turn of 30,000,000 hundredths, its real turn 2,000,000,001, under 100 times it)", [=](std::vector<unsigned char> &b)
		  { Put(b, kGiant + StarSystem::kTurnAt, 30000000); Put(b, kGiant + StarSystem::kRealTurnAt, 2000000001); }, kRealTurnWords },
		{ "a star standing still at the middle (closest and farthest 0) with a real turn of 1", [](std::vector<unsigned char> &b)
		  { Put(b, BodyAt(0) + StarSystem::kClosestAt, 0); Put(b, BodyAt(0) + StarSystem::kFarthestAt, 0); Put(b, BodyAt(0) + StarSystem::kRealTurnAt, 1); },
		  "a body standing still has a real turn: it must be 0" },
		{ "a start angle of 360 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kStartAngleAt, 36000); }, kAngleWords },
		{ "a start angle of -0.01", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kStartAngleAt, -1); }, kAngleWords },
		{ "a node angle of 360 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kNodeAt, 36000); }, kAngleWords },
		{ "a closest point's angle of 360 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kClosestAngleAt, 36000); }, kAngleWords },
		{ "a closest point's angle of -0.01", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kClosestAngleAt, -1); }, kAngleWords },
		{ "a tilt of 180.01 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kTiltAt, 18001); }, kTiltWords },
		{ "a tilt of -180.01 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kTiltAt, -18001); }, kTiltWords },
		{ "an axis tilt of 180.01 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kAxisTiltAt, 18001); }, kTiltWords },
		{ "an axis tilt of -180.01 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kAxisTiltAt, -18001); }, kTiltWords },
		{ "a star's heat of 999 kelvin, under the least", [](std::vector<unsigned char> &b) { Put(b, BodyAt(0) + StarSystem::kHeatAt, 999); }, kStarHeat },
		{ "a star's heat of 100,001 kelvin, over the most", [](std::vector<unsigned char> &b) { Put(b, BodyAt(1) + StarSystem::kHeatAt, 100001); }, kStarHeat },
		{ "a star's heat of 0", [](std::vector<unsigned char> &b) { Put(b, BodyAt(0) + StarSystem::kHeatAt, 0); }, kStarHeat },
		{ "a star's heat of -5800", [](std::vector<unsigned char> &b) { Put(b, BodyAt(0) + StarSystem::kHeatAt, -5800); }, kStarHeat },
		{ "a star's heat of a float's not-a-number bits", [=](std::vector<unsigned char> &b) { Put(b, BodyAt(0) + StarSystem::kHeatAt, kNotANumber); }, kStarHeat },
		{ "the giant's heat 1 kelvin", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kHeatAt, 1); }, kOtherHeat },
		{ "the giant's heat 5800, a star's", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kHeatAt, 5800); }, kOtherHeat },
		{ "the moon's heat -1", [=](std::vector<unsigned char> &b) { Put(b, kMoon + StarSystem::kHeatAt, -1); }, kOtherHeat },
		{ "a picture name with an upper-case letter", [=](std::vector<unsigned char> &b) { b[kGiant + StarSystem::kPictureAt] = 'G'; }, kPictureWords },
		{ "a picture name with a dot (gas-giant.dds)", [=](std::vector<unsigned char> &b) { memcpy(b.data() + kGiant + StarSystem::kPictureAt, "gas-giant.dds", 13); },
		  kPictureWords },
		{ "a picture name that climbs out of its folder (../moon)", [=](std::vector<unsigned char> &b) { memcpy(b.data() + kMoon + StarSystem::kPictureAt, "../moon", 7); },
		  kPictureWords },
		{ "a picture name that is a device (nul)", [=](std::vector<unsigned char> &b) { memcpy(b.data() + kMoon + StarSystem::kPictureAt, "nul\0", 4); },
		  kPictureWords },
		{ "a picture name with no 0 in its 32 bytes", [=](std::vector<unsigned char> &b) { memset(b.data() + kGiant + StarSystem::kPictureAt, 'g', 32); },
		  kPictureWords },
		{ "a picture name empty, with a byte after its 0", [=](std::vector<unsigned char> &b)
		  { memset(b.data() + kGiant + StarSystem::kPictureAt, 0, 32); b[kGiant + StarSystem::kPictureAt + 31] = 'x'; }, kPictureWords },
		{ "the map on a star", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kStandsOnAt, 0); }, "the map stands on a star" },
		{ "the map on a moon that doesn't spin", [=](std::vector<unsigned char> &b) { Put(b, kMoon + StarSystem::kDayAt, 0); },
		  "the body the map stands on doesn't spin (its day is 0)" },
		{ "the map on a body of a kind this game doesn't know", [=](std::vector<unsigned char> &b) { Put(b, kMoon + StarSystem::kKindAt, 6); }, kUnknownUnder },
		{ "the map on a moon going round a body of a kind this game doesn't know", [=](std::vector<unsigned char> &b)
		  { Put(b, kGiant + StarSystem::kKindAt, 0); }, kUnknownUnder },
		{ "both stars of a kind this game doesn't know: no star left", [](std::vector<unsigned char> &b)
		  { Put(b, BodyAt(0) + StarSystem::kKindAt, 7); Put(b, BodyAt(1) + StarSystem::kKindAt, -1); }, "it has no star, pulsar or black hole" },
	};

	std::vector<unsigned char> const good = Bytes(GoodSystem());

	for (Hostile const &row : rows)
	{
		std::vector<unsigned char> bytes = good;

		row.make(bytes);

		StarSystem::System read;

		// filled with a pattern first, so a reader that kept part of a refused record would show
		memset(&read, 0x5A, sizeof(read));

		StarSystem::Reading const reading = StarSystem::Read(bytes.empty() ? 0 : bytes.data(), (int)bytes.size(), &read);
		bool const words = std::string(reading.why) == row.why;

		Check(!reading.read && words && NothingKept(read) && reading.leftOut == 0,
		      std::string(row.reason) + ": left out, \"" + row.why + "\"" + (words ? "" : std::string(" (said: \"") + reading.why + "\")"));
	}
}

// WHAT IS READ IN SPITE OF THE UNKNOWN
static void TestTheUnknownSteppedOver()
{
	printf("THE UNKNOWN, stepped over\n");

	// a body of a later kind (a comet, say: kind 6; 4 and 5 are layout 3's black hole and pulsar) going round the giant, and a body going round it
	StarSystem::System later = GoodSystem();

	later.count = 6;
	later.bodies[4] = MakeBody(6, "A LATER KIND", 2, 10, 200, 200, 200, 2000, 100, 0, 0, 0, 0, 0);
	later.bodies[5] = MakeBody(StarSystem::kMoon, "ROUND THE LATER KIND", 4, 5, 100, 100, 100, 1, 100, 0, 0, 0, 0, 0);

	std::vector<unsigned char> const bytes = Bytes(later);
	StarSystem::System read;
	StarSystem::Reading reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &read);
	StarSystem::System const good = GoodSystem();
	bool firstFour = reading.read;

	for (int which = 0; which < 4 && firstFour; which++)
	{
		firstFour = SameBody(read.bodies[which], good.bodies[which]);
	}

	Check(reading.read && reading.leftOut == 2 && !read.bodies[4].used && !read.bodies[5].used,
	      "a body of a kind this game doesn't know (6) and a moon going round it: both left out, counted 2, the record still read");
	Check(firstFour, "and the four bodies it knows are read as written");

	// a later layout: version 6, a header of 120 bytes and bodies of 170, each with numbers this game doesn't know after its own
	std::vector<unsigned char> const four = Bytes(good);
	int const header = 120, each = 170;
	std::vector<unsigned char> longer((size_t)(header + 4 * each), 0xEE);

	memcpy(longer.data(), four.data(), (size_t)StarSystem::kHeaderBytes);

	for (int which = 0; which < 4; which++)
	{
		memcpy(longer.data() + header + which * each, four.data() + BodyAt(which), (size_t)StarSystem::kBodyBytes);
	}

	Put(longer, 0, 6);
	Put(longer, StarSystem::kHeaderBytesAt, header);
	Put(longer, StarSystem::kBodyBytesAt, each);
	reading = StarSystem::Read(longer.data(), (int)longer.size(), &read);
	Check(reading.read && SameSystem(read, good),
	      "a later layout (6) with a longer header (120) and longer bodies (170), their new bytes 0xEE: what this layout knows is read as written");

	// A LAYOUT-1 RECORD (the slice-1 proof's maps hold one): its bodies are 100 bytes, and the four numbers at 84 to 99 were spare. UPDATED
	// (StarSystem::Update) it reads as circles (each farthest point its closest, the closest point's angle 0), each star at our sun's heat, a planet
	// or a moon at 0, no pictures, and each real turn its turn (layout 1 never said one). Its spare numbers are never read: 0xEE in them changes nothing
	std::vector<unsigned char> first((size_t)(StarSystem::kHeaderBytes + 4 * StarSystem::kLayout1BodyBytes), 0xEE);

	memcpy(first.data(), four.data(), (size_t)StarSystem::kHeaderBytes);

	for (int which = 0; which < 4; which++)
	{
		memcpy(first.data() + StarSystem::kHeaderBytes + which * StarSystem::kLayout1BodyBytes, four.data() + BodyAt(which), 84);
	}

	Put(first, 0, 1);
	Put(first, StarSystem::kBodyBytesAt, StarSystem::kLayout1BodyBytes);

	std::vector<unsigned char> firstUpdated((size_t)StarSystem::BytesWithNoRing(4));
	StarSystem::Updating const firstUpdating = StarSystem::Update(first.data(), (int)first.size(), firstUpdated.data(), (int)firstUpdated.size());

	reading = StarSystem::Read(firstUpdated.data(), firstUpdating.bytes, &read);
	Check(firstUpdating.done && firstUpdating.fromLayout == 1 && firstUpdating.bytes == StarSystem::BytesWithNoRing(4) && StarSystem::NumberAt(firstUpdated.data(), 0) == 6,
	      "a layout-1 record is updated to layout 6 (version 6, 88 + 4 x 164 bytes)");

	StarSystem::System circles = good;

	for (int which = 0; which < 4; which++)
	{
		StarSystem::Body &one = circles.bodies[which];

		one.farthest = one.closest;
		one.closestAngle = 0;
		one.heat = (one.kind == StarSystem::kStar) ? 5800 : 0;
		one.realTurn = (one.closest > 0) ? one.turn : 0;
		memset(one.picture, 0, sizeof(one.picture));
	}

	Check(reading.read && SameSystem(read, circles),
	      "updated, it reads as circles, each star at 5800 kelvin, each real turn its turn, no pictures (0xEE in its spare numbers never read)");
	Check(reading.read && StarSystem::SpeedUp(read.bodies[2]) == 1.0,
	      "and its giant goes round at real speed: layout 1 never said it was sped up");

	// bytes after the record's end, as the next record's would be
	std::vector<unsigned char> trailing = four;

	trailing.insert(trailing.end(), 50, 0xFF);
	reading = StarSystem::Read(trailing.data(), (int)trailing.size(), &read);
	Check(reading.read && SameSystem(read, good), "50 bytes of 0xFF after its end: read the same");

	// every length of the good record cut short: refused, and never read (each in a buffer of exactly its length, so the bounds
	// checks and the address checker catch a read past it)
	int refused = 0;
	int wrongWords = 0;

	for (size_t length = 0; length < four.size(); length++)
	{
		std::vector<unsigned char> cut(four.begin(), four.begin() + (std::ptrdiff_t)length);
		reading = StarSystem::Read(cut.empty() ? 0 : cut.data(), (int)cut.size(), &read);

		std::string const why = reading.why;
		bool const known = why == "too short to hold its version" || why == "too short to hold its header" || why == "its bodies run past its end";

		refused += reading.read ? 0 : 1;
		wrongWords += known ? 0 : 1;
	}

	Check(refused == (int)four.size() && wrongWords == 0,
	      "every length of the good record cut short, 0 to " + std::to_string(four.size() - 1) + " bytes: all " + std::to_string(four.size())
	      + " left out, each for its version, its header, or its bodies past its end");
}

// A record read must hold every number in its range, whatever its bytes were
static bool AllInRange(const StarSystem::System &system, std::string *wrong)
{
	if (system.count < 1 || system.count > StarSystem::kMostBodies || system.standsOn < 0 || system.standsOn >= system.count
		|| system.latitude < -9000 || system.latitude > 9000 || system.longitude < 0 || system.longitude > 35999 || system.start < 0
		|| system.start > 2000000000 || system.pace < StarSystem::kFewestPace || system.pace > StarSystem::kMostPace || system.systemVersion < 0)
	{
		*wrong = "the header";
		return false;
	}

	for (int which = 0; which < system.count; which++)
	{
		StarSystem::Body const &one = system.bodies[which];

		if (!one.used)
		{
			continue;
		}

		// every range from both ends, written here as numbers, not as the header's names, so a wrong name there can't pass here
		// layout 3 (2026-12-08): kinds 1 to 5, a pulsar's heat a star's and a black hole's 0, a pulsar's turns 1 to 120 and its beams 0 or 1 (every other
		// kind's 0), an air 0 to 37 and its tint 0 to 0xFFFFFF (both 0 for any star kind, the tint 0 with no air), a black hole only round the middle
		bool const star = one.kind == StarSystem::kStar || one.kind == 5;
		bool const starKind = star || one.kind == 4;
		bool const good = (one.kind >= 1 && one.kind <= 5) && one.parent >= -1 && one.parent < which && (one.parent < 0 || system.bodies[one.parent].used)
			&& one.sizeKm >= 1 && one.sizeKm <= 2000000000 && one.red >= 0 && one.red <= 255 && one.green >= 0 && one.green <= 255 && one.blue >= 0
			&& one.blue <= 255 && one.closest >= 0 && one.closest <= 2000000000 && one.farthest >= one.closest && one.farthest <= 2000000000
			&& (one.closest > 0 || (one.parent < 0 && one.farthest == 0)) && one.turn >= 0 && one.turn <= 2000000000 && one.day >= 0
			&& one.day <= 2000000000 && (one.closest == 0 || one.turn > 0) && one.startAngle >= 0 && one.startAngle <= 35999 && one.node >= 0
			&& one.node <= 35999 && one.closestAngle >= 0 && one.closestAngle <= 35999 && one.tilt >= -18000 && one.tilt <= 18000 && one.axisTilt >= -18000
			&& one.axisTilt <= 18000 && (star ? (one.heat >= 1000 && one.heat <= 100000) : one.heat == 0)
			// a real turn from the turn to 100 times it, or 0: not said (a layout-1 record, which a changed version byte can make)
			&& (one.closest == 0 ? one.realTurn == 0
				: (one.realTurn == 0 || (one.realTurn >= one.turn && (long long)one.realTurn <= 100LL * one.turn && one.realTurn <= 2000000000)))
			&& (StarSystem::NoPicture(one.picture) || StarSystem::PictureNameIsGood(one.picture))
			&& (one.kind == 5 ? (one.pulseTurns >= 1 && one.pulseTurns <= 120 && (one.beams == 0 || one.beams == 1)) : (one.pulseTurns == 0 && one.beams == 0))
			&& one.airKind >= 0 && one.airKind <= 37 && one.airTint >= 0 && one.airTint <= 0x00FFFFFF && (!starKind || (one.airKind == 0 && one.airTint == 0))
			&& (one.airKind != 0 || one.airTint == 0) && (one.kind != 4 || one.parent == -1)
			&& (one.tidalLock == 0 || (one.tidalLock == 1 && (one.kind == 2 || one.kind == 3) && one.closest > 0))
			// layout 5 (2026-12-14): a field 0 or 1 and its strength 0 to 10,000, both 0 on any kind but a planet or a moon, and on, at least 1
			&& one.field >= 0 && one.field <= 1 && one.fieldStrength >= 0 && one.fieldStrength <= 10000
			&& (one.kind == 2 || one.kind == 3 || (one.field == 0 && one.fieldStrength == 0)) && (one.field == 0 || one.fieldStrength >= 1)
			// layout 6 (2026-12-14): a cloud strength 0 to 1,000, and 0 on any kind but a planet or a moon
			&& one.cloudStrength >= 0 && one.cloudStrength <= 1000 && (one.kind == 2 || one.kind == 3 || one.cloudStrength == 0)
			&& (one.parent < 0 || 2000LL * one.closest > (long long)system.bodies[one.parent].sizeKm + one.sizeKm);

		if (!good)
		{
			*wrong = "body " + std::to_string(which);
			return false;
		}
	}

	// a body going round the middle clears every body standing still there
	for (int still = 0; still < system.count; still++)
	{
		StarSystem::Body const &centre = system.bodies[still];

		for (int round = 0; round < system.count && centre.used && centre.parent < 0 && centre.closest == 0; round++)
		{
			StarSystem::Body const &one = system.bodies[round];

			if (one.used && one.parent < 0 && one.closest > 0 && 2000LL * one.closest <= (long long)centre.sizeKm + one.sizeKm)
			{
				*wrong = "body " + std::to_string(round) + " inside body " + std::to_string(still) + ", standing still at the middle";
				return false;
			}
		}
	}

	StarSystem::Body const &on = system.bodies[system.standsOn];

	if (!on.used || on.kind == StarSystem::kStar || on.day <= 0 || StarSystem::SunOf(system) < 0)
	{
		*wrong = "the body the map stands on, or no star";
		return false;
	}

	return true;
}

static void TestRandomBytes()
{
	printf("CHANGED AND RANDOM BYTES\n");

	std::vector<unsigned char> const good = Bytes(GoodSystem());
	uint32_t seed = 20261208u;
	auto next = [&seed]()
	{
		seed = seed * 1664525u + 1013904223u;
		return seed >> 8;
	};

	int read = 0, outOfRange = 0;
	std::string firstWrong;

	// 20,000 copies of the good record with 1 to 8 of its bytes changed at random
	for (int round = 0; round < 20000; round++)
	{
		std::vector<unsigned char> bytes = good;
		int const changes = 1 + (int)(next() % 8);

		for (int change = 0; change < changes; change++)
		{
			bytes[next() % bytes.size()] = (unsigned char)(next() & 255u);
		}

		StarSystem::System system;
		StarSystem::Reading const reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &system);
		std::string wrong;

		if (reading.read)
		{
			read++;

			if (!AllInRange(system, &wrong))
			{
				outOfRange++;
				firstWrong = firstWrong.empty() ? wrong : firstWrong;
			}
		}
		else if (!NothingKept(system))
		{
			outOfRange++;
			firstWrong = firstWrong.empty() ? "a record left out kept something" : firstWrong;
		}
	}

	Check(outOfRange == 0, "20,000 good records with 1 to 8 bytes changed at random: " + std::to_string(read) + " read, each with every number in its range"
	      + (firstWrong.empty() ? "" : " (first wrong: " + firstWrong + ")"));
	Check(read > 0 && read < 20000, "and some are read, some left out (so both ways were tried)");

	// 20,000 records of random bytes behind a header that gets past the first rules: 1 to 16 bodies of this layout
	read = 0;
	outOfRange = 0;
	firstWrong.clear();

	for (int round = 0; round < 20000; round++)
	{
		int const count = 1 + (int)(next() % 16);
		std::vector<unsigned char> bytes((size_t)StarSystem::BytesWithNoRing(count));

		for (unsigned char &byte : bytes)
		{
			byte = (unsigned char)(next() & 255u);
		}

		// small numbers where small numbers are needed, half the time, so the bodies' own rules are reached (this layout: the only one Read takes)
		Put(bytes, 0, StarSystem::kLayout);
		Put(bytes, StarSystem::kHeaderBytesAt, StarSystem::kHeaderBytes);
		Put(bytes, StarSystem::kBodyBytesAt, StarSystem::kBodyBytes);
		Put(bytes, StarSystem::kCountAt, count);
		memcpy(bytes.data() + StarSystem::kNameAt, "RANDOM\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 32);

		if (next() & 1u)
		{
			Put(bytes, StarSystem::kLatitudeAt, (int)(next() % 18001) - 9000);
			Put(bytes, StarSystem::kLongitudeAt, (int)(next() % 36000));
			Put(bytes, StarSystem::kStartAt, (int)(next() % 100000));
			Put(bytes, StarSystem::kPaceAt, 10 + (int)(next() % 100000));
			Put(bytes, StarSystem::kStandsOnAt, (int)(next() % (unsigned)count));
			Put(bytes, StarSystem::kSystemVersionAt, (int)(next() % 1000));

			// every body's numbers small and mostly in range, and then one number in eight of the whole record left random, so
			// some records are read and the rest are left out by one rule or another
			for (int which = 0; which < count; which++)
			{
				int const at = BodyAt(which);
				int const parent = (int)(next() % (unsigned)(which + 1)) - 1;
				int const kind = 1 + (int)(next() % 6);   // a star, planet or moon, layout 3's black hole and pulsar, and a kind this game doesn't know (6)
				int const closest = (parent < 0 && (next() & 1u)) ? 0 : (int)(next() % 1000);
				int const turn = (int)(next() % 100000);

				Put(bytes, at + StarSystem::kKindAt, kind);
				Put(bytes, at + StarSystem::kParentAt, parent);
				memcpy(bytes.data() + at + StarSystem::kBodyNameAt, "B\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 32);
				Put(bytes, at + StarSystem::kSizeAt, 1 + (int)(next() % 3000));
				Put(bytes, at + StarSystem::kRedAt, (int)(next() % 257));
				Put(bytes, at + StarSystem::kGreenAt, (int)(next() % 256));
				Put(bytes, at + StarSystem::kBlueAt, (int)(next() % 256));
				Put(bytes, at + StarSystem::kClosestAt, closest);
				Put(bytes, at + StarSystem::kTurnAt, turn);
				Put(bytes, at + StarSystem::kDayAt, (int)(next() % 100000));
				Put(bytes, at + StarSystem::kStartAngleAt, (int)(next() % 36001));
				Put(bytes, at + StarSystem::kTiltAt, (int)(next() % 36003) - 18001);
				Put(bytes, at + StarSystem::kNodeAt, (int)(next() % 36000));
				Put(bytes, at + StarSystem::kAxisTiltAt, (int)(next() % 36003) - 18001);

				// layout 2's numbers: a farthest point from one under the closest, a heat mostly a star's or 0, a picture name or none
				Put(bytes, at + StarSystem::kFarthestAt, (closest == 0 && (next() & 1u)) ? 0 : closest - 1 + (int)(next() % 1000));
				Put(bytes, at + StarSystem::kClosestAngleAt, (int)(next() % 36001));
				Put(bytes, at + StarSystem::kHeatAt, (kind == StarSystem::kStar || kind == 5) ? 999 + (int)(next() % 99003) : ((next() % 16 == 0) ? 1 : 0));
				// a real turn of 1 to 3 times its turn, now and then 1 under it; 0 for a body standing still
				Put(bytes, at + StarSystem::kRealTurnAt, (closest > 0) ? turn * (1 + (int)(next() % 3)) - ((next() % 32 == 0) ? 1 : 0) : 0);
				unsigned char picture[StarSystem::kPictureNameBytes] = {};

				if (next() & 1u)
				{
					memcpy(picture, "p-1", 3);
				}

				memcpy(bytes.data() + at + StarSystem::kPictureAt, picture, sizeof(picture));

				// layout 3's numbers: a pulsar's turns and beams mostly in range (now and then one past), every other kind's 0 but now and then 1; an air
				// for a planet or a moon from 0 to one past the most, now and then on a star kind; a tint now and then, past its 24 bits now and then
				int const air = (kind == StarSystem::kPlanet || kind == StarSystem::kMoon) ? (int)(next() % 39) : ((next() % 32 == 0) ? 1 : 0);

				Put(bytes, at + StarSystem::kPulseTurnsAt, (kind == 5) ? (int)(next() % 122) : ((next() % 32 == 0) ? 1 : 0));
				Put(bytes, at + StarSystem::kBeamsAt, (kind == 5) ? (int)(next() % 3) : 0);
				Put(bytes, at + StarSystem::kAirKindAt, air);
				Put(bytes, at + StarSystem::kAirTintAt, (air > 0 && (next() & 1u)) ? (int)(next() % 0x01000001) : 0);

				// layout 4's lock: a planet's or a moon's 0 or 1 (now and then 2), every other kind's 0 but now and then 1
				bool const lockable = kind == StarSystem::kPlanet || kind == StarSystem::kMoon;

				Put(bytes, at + StarSystem::kTidalLockAt, lockable ? ((next() % 16 == 0) ? 2 : (int)(next() & 1u)) : ((next() % 32 == 0) ? 1 : 0));

				// layout 5's field: a planet's or a moon's 0 or 1 (now and then 2), its strength mostly 1 to 10,000 (now and then 0 or one past);
				// every other kind's 0 but now and then 1
				Put(bytes, at + StarSystem::kFieldAt, lockable ? ((next() % 16 == 0) ? 2 : (int)(next() & 1u)) : ((next() % 32 == 0) ? 1 : 0));
				Put(bytes, at + StarSystem::kFieldStrengthAt, lockable ? ((next() % 16 == 0) ? (int)(next() % 2u) * 10001 : 1 + (int)(next() % 10000)) : 0);

				// layout 6's cloud strength: a planet's or a moon's mostly 0 to 1,000 (now and then -1 or one past); every other kind's 0 but now and then 1
				Put(bytes, at + StarSystem::kCloudStrengthAt, lockable ? ((next() % 16 == 0) ? ((next() & 1u) ? -1 : 1001) : (int)(next() % 1001)) : ((next() % 32 == 0) ? 1 : 0));
			}

			for (int number = StarSystem::kStandsOnAt; number + 4 <= (int)bytes.size(); number += 4)
			{
				if (next() % 64 == 0)
				{
					Put(bytes, number, (int32_t)next() * 257);
				}
			}
		}

		StarSystem::System system;
		StarSystem::Reading const reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &system);
		std::string wrong;

		if (reading.read)
		{
			read++;

			if (!AllInRange(system, &wrong))
			{
				outOfRange++;
				firstWrong = firstWrong.empty() ? wrong : firstWrong;
			}
		}
		else if (!NothingKept(system))
		{
			outOfRange++;
			firstWrong = firstWrong.empty() ? "a record left out kept something" : firstWrong;
		}
	}

	Check(outOfRange == 0, "20,000 records of random bytes: " + std::to_string(read) + " read, each with every number in its range"
	      + (firstWrong.empty() ? "" : " (first wrong: " + firstWrong + ")"));
	Check(read > 0 && read < 20000, "and some are read, some left out (so both ways were tried)");
}

// A BODY'S PICTURE NAME (layout 2): good names, and hostile ones, each naming its reason. The picture is looked for in one folder as
// <name>.dds, so a name must be 1 to 31 of a-z, 0-9 and -, then a 0, then zeros: nothing that climbs out of the folder (. / \ :),
// names another kind of file, or is one of Windows' device names (con, prn, aux, nul, com0-9, lpt0-9), which open a device even
// with ".dds" after them. All 32 bytes 0 is no picture, which NoPicture says, and is not a name.
static void TestPictureNames()
{
	struct Row
	{
		const char *letters;   // the name's letters (a 0 is added after them, and zeros to the end), or 0 for the bytes below
		int bytes;              // with letters 0: how many of raw[] to use, the rest 0
		unsigned char raw[32];
		bool good;
		const char *why;
	};
	static const Row rows[] =
	{
		{ "giant", 0, {}, true, "a plain name is good" },
		{ "gas-giant-2", 0, {}, true, "letters, digits and - are good" },
		{ "a", 0, {}, true, "one letter is good" },
		{ "abcdefghijklmnopqrstuvwxyz01234", 0, {}, true, "31 letters, then the 0 in the last byte, is good" },
		{ "-", 0, {}, true, "a lone - is a plain file name too" },
		{ "com", 0, {}, true, "com with no digit is not a device: good" },
		{ "console", 0, {}, true, "a name only starting with con is not a device: good" },
		{ 0, 32, { 'a','b','c','d','e','f','g','h','i','j','k','l','m','n','o','p','q','r','s','t','u','v','w','x','y','z','0','1','2','3','4','5' }, false,
		  "32 letters: no 0 to end it inside its 32 bytes" },
		{ 0, 0, {}, false, "all 0: no picture, not a name" },
		{ 0, 2, { 0, 'a' }, false, "empty, with a letter after its 0" },
		{ 0, 7, { 'g','i','a','n','t', 0, 'x' }, false, "a byte after its 0" },
		{ "Giant", 0, {}, false, "an upper-case letter: two names must never be one file on a case-blind disk" },
		{ "giant.dds", 0, {}, false, "a dot: it would name another kind of file" },
		{ "..", 0, {}, false, "two dots: it would climb out of the folder" },
		{ "a/b", 0, {}, false, "a / : another folder" },
		{ "a\\b", 0, {}, false, "a \\ : another folder" },
		{ "c:", 0, {}, false, "a : : another drive, or a file's hidden stream" },
		{ "gas giant", 0, {}, false, "a space" },
		{ "gas_giant", 0, {}, false, "a _ (not in the list)" },
		{ 0, 2, { 'a', 0xE9 }, false, "a byte over 127" },
		{ 0, 2, { 'a', 9 }, false, "a control byte (a tab)" },
		{ "con", 0, {}, false, "con: Windows' console device" },
		{ "prn", 0, {}, false, "prn: a device" },
		{ "aux", 0, {}, false, "aux: a device" },
		{ "nul", 0, {}, false, "nul: a device" },
		{ "com1", 0, {}, false, "com1: a device" },
		{ "com0", 0, {}, false, "com0: a device" },
		{ "lpt9", 0, {}, false, "lpt9: a device" },
	};

	for (const Row &row : rows)
	{
		unsigned char field[StarSystem::kPictureNameBytes] = {};

		if (row.letters)
		{
			memcpy(field, row.letters, strnlen(row.letters, sizeof(field)));
		}
		else
		{
			memcpy(field, row.raw, (size_t)row.bytes);
		}

		Check(StarSystem::PictureNameIsGood(field) == row.good, std::string("picture name: ") + row.why);
	}

	unsigned char none[StarSystem::kPictureNameBytes] = {};
	unsigned char one[StarSystem::kPictureNameBytes] = { 'g' };

	Check(StarSystem::NoPicture(none) && !StarSystem::NoPicture(one), "NoPicture: all 32 bytes 0, and only then");
}

// THE SUMS (layout 2): where a body is on its orbit at a clock, on known answers, and which star is the map's sun.
// A system of one star standing still at the middle and one planet round it, the map on the planet: a turn of 1,000,000 hundredths of an
// hour at a pace of 1000, so a whole turn is 1,000,000,000 on the clock. Every system here is one Read accepts (checked first)
static int const kTestTurn = 1000000;
static double const kWholeTurn = 1e9;
static double const kPi = 3.14159265358979323846;

static StarSystem::System Orbiting(int closest, int farthest, int closestAngle, int tilt, int node, int startAngle)
{
	StarSystem::System system;

	memset(&system, 0, sizeof(system));
	Name(system.name, "AN ORBIT");
	system.count = 2;
	system.standsOn = 1;
	system.pace = 1000;
	system.bodies[0] = MakeBody(StarSystem::kStar, "THE STAR", -1, 1000, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0);
	system.bodies[1] = MakeBody(StarSystem::kPlanet, "THE PLANET", -1, 1, 100, 100, 100, closest, kTestTurn, 100, startAngle, tilt, node, 0);
	system.bodies[1].farthest = farthest;
	system.bodies[1].closestAngle = closestAngle;
	return system;
}

static bool Readable(const StarSystem::System &system)
{
	std::vector<unsigned char> const bytes = Bytes(system);
	StarSystem::System read;

	return StarSystem::Read(bytes.data(), (int)bytes.size(), &read).read && SameSystem(read, system);
}

static StarSystem::Way PlaceAt(const StarSystem::System &system, int64_t clock, int which)
{
	StarSystem::Way places[StarSystem::kMostBodies];

	StarSystem::PlacesAt(system, clock, places);
	return places[which];
}

static double Off(StarSystem::Way a, StarSystem::Way b)
{
	return StarSystem::Length(StarSystem::Minus(a, b));
}

// How far apart two directions round the flat are, in degrees, 0 to 180
static double DegreesApart(double a, double b)
{
	double d = fmod(fabs(a - b), 360.0);

	return (d > 180.0) ? 360.0 - d : d;
}

static void TestTheSums()
{
	printf("THE SUMS\n");

	// 1. A CIRCLE (its farthest point its closest) is layout 1's circle, wherever its closest point is said to lie: from its node, its start
	// angle plus the turn so far
	{
		StarSystem::System const circle = Orbiting(180000, 180000, 4500, 1300, 2500, 9000);
		StarSystem::Way along, quarter, square;
		double worst = 0.0;

		StarSystem::CircleWays(circle.bodies[1], &along, &quarter, &square);

		for (int64_t clock : { (int64_t)0, (int64_t)123456789, (int64_t)500000000, (int64_t)999999999, (int64_t)3700000000LL })
		{
			double const angle = (90.0 + 360.0 * StarSystem::TurnedAt(circle, clock, kTestTurn)) * StarSystem::kDegree;
			StarSystem::Way const was = StarSystem::Plus(StarSystem::Times(along, 180000000.0 * cos(angle)), StarSystem::Times(quarter, 180000000.0 * sin(angle)));

			worst = fmax(worst, Off(PlaceAt(circle, clock, 1), was));
		}

		Check(Readable(circle) && worst < 0.001, "a circle (180,000,000 km, its closest point's angle 45, tilted 13 about a node at 25) is where layout 1's circle "
		      "was at 5 clocks, within a metre (" + std::to_string(worst * 1000.0) + " m)");
	}

	// 2. A KNOWN ELLIPSE: closest 1,000,000 km, farthest 3,000,000 (half its length 2,000,000, stretched 0.5), flat, its closest point on the
	// x way, there at clock 0. Half a turn on it is at its farthest. At 9.775% of the turn it is 90 degrees past its closest point and
	// 1,500,000 km out: there its eccentric anomaly is 60 degrees, and Kepler's equation gives the time, pi/3 - 0.5 sin(pi/3) = 0.6142 of a
	// radian of the turn's 2 pi. A circle would be 35.2 degrees on there
	{
		StarSystem::System const ellipse = Orbiting(1000, 3000, 0, 0, 0, 0);
		double const mean = kPi / 3.0 - 0.5 * sin(kPi / 3.0);
		int64_t const ninety = (int64_t)llround(mean / (2.0 * kPi) * kWholeTurn);

		Check(Readable(ellipse), "the ellipse 1,000,000 to 3,000,000 km is a record Read accepts");
		Check(Off(PlaceAt(ellipse, 0, 1), { 1000000.0, 0.0, 0.0 }) < 1.0, "at clock 0 it is at its closest point, 1,000,000 km on the x way (within 1 km)");
		Check(Off(PlaceAt(ellipse, 500000000, 1), { -3000000.0, 0.0, 0.0 }) < 1.0, "half a turn on it is at its farthest, 3,000,000 km the other way (within 1 km)");
		Check(Off(PlaceAt(ellipse, ninety, 1), { 0.0, 1500000.0, 0.0 }) < 1.0,
		      "at " + std::to_string(ninety / 1e7) + "% of the turn it is 90 degrees past its closest point, 1,500,000 km out (within 1 km)");
		Check(Off(PlaceAt(ellipse, 1000000000, 1), PlaceAt(ellipse, 0, 1)) < 1.0, "a whole turn on it is back at its closest point");
	}

	// 3. A TILTED ELLIPSE CROSSES THE FLAT AT ITS TWO NODES, rising at the node angle and falling half a turn round the flat from it: the
	// same ellipse tilted 30 degrees about a node at 40, its closest point 70 degrees past the rising node, at the rising node at clock 0.
	// There it is 70 degrees before its closest point, 1,500,000 / (1 + 0.5 cos 70) = 1,280,940 km out; at the falling node 110 degrees
	// past it, 1,500,000 / (1 + 0.5 cos 110) = 1,809,460 km out. Swept in 3,600 steps a turn, from half a step on
	{
		StarSystem::System const tilted = Orbiting(1000, 3000, 7000, 3000, 4000, 0);
		double const rise = 1500000.0 / (1.0 + 0.5 * cos(70.0 * StarSystem::kDegree));
		double const fall = 1500000.0 / (1.0 + 0.5 * cos(110.0 * StarSystem::kDegree));
		int rising = 0, falling = 0, wrong = 0;
		double worstWay = 0.0, worstOut = 0.0;
		StarSystem::Way before = PlaceAt(tilted, (int64_t)(kWholeTurn / 7200.0), 1);

		for (int step = 1; step <= 3600; step++)
		{
			StarSystem::Way const now = PlaceAt(tilted, (int64_t)((step + 0.5) * kWholeTurn / 3600.0), 1);

			if ((before.z < 0.0) != (now.z < 0.0))
			{
				// where it crossed, between the two steps, by the part of the step at which z was 0
				double const part = before.z / (before.z - now.z);
				StarSystem::Way const at = StarSystem::Plus(before, StarSystem::Times(StarSystem::Minus(now, before), part));
				double const way = atan2(at.y, at.x) / StarSystem::kDegree;
				bool const up = now.z > before.z;
				double const out = StarSystem::Length(at);

				rising += up ? 1 : 0;
				falling += up ? 0 : 1;
				worstWay = fmax(worstWay, DegreesApart(way, up ? 40.0 : 220.0));
				worstOut = fmax(worstOut, fabs(out / (up ? rise : fall) - 1.0));
				wrong += (DegreesApart(way, up ? 40.0 : 220.0) > 0.2) ? 1 : 0;
			}

			before = now;
		}

		Check(Readable(tilted) && rising == 1 && falling == 1 && wrong == 0 && worstOut < 0.005,
		      "tilted 30 about a node at 40: it crosses the flat twice a turn, rising at 40 and falling at 220 (worst " + std::to_string(worstWay)
		      + " degrees off), 1,280,940 and 1,809,460 km out (worst " + std::to_string(worstOut * 100.0) + "% off)");

		// FromNode: the point at an angle from the rising node, along the orbit, for the editor's node line: on the flat, on the node line
		StarSystem::Way const up = StarSystem::FromNode(tilted.bodies[1], 0.0);
		StarSystem::Way const down = StarSystem::FromNode(tilted.bodies[1], 180.0);

		Check(fabs(up.z) < 1.0 && fabs(down.z) < 1.0 && DegreesApart(atan2(up.y, up.x) / StarSystem::kDegree, 40.0) < 1e-6
		      && DegreesApart(atan2(down.y, down.x) / StarSystem::kDegree, 220.0) < 1e-6 && fabs(StarSystem::Length(up) - rise) < 1.0
		      && fabs(StarSystem::Length(down) - fall) < 1.0, "FromNode 0 and 180: on the flat, at 40 and 220, 1,280,940 and 1,809,460 km out (within 1 km)");
		Check(Off(StarSystem::FromNode(tilted.bodies[1], 0.0), PlaceAt(tilted, 0, 1)) < 1.0, "and at clock 0, with a start angle of 0, the body is at FromNode 0");

		// OrbitOf: its ways one unit long and square to each other, their cross the orbit's own square way, and its two ends on OnOrbit
		StarSystem::Orbit const orbit = StarSystem::OrbitOf(tilted.bodies[1]);
		StarSystem::Way along, quarter, square;
		StarSystem::Way const closest = orbit.closestWay, ahead = orbit.aheadWay;
		StarSystem::Way const cross = { closest.y * ahead.z - closest.z * ahead.y, closest.z * ahead.x - closest.x * ahead.z, closest.x * ahead.y - closest.y * ahead.x };

		StarSystem::CircleWays(tilted.bodies[1], &along, &quarter, &square);
		Check(fabs(StarSystem::Length(closest) - 1.0) < 1e-12 && fabs(StarSystem::Length(ahead) - 1.0) < 1e-12 && fabs(StarSystem::DotOf(closest, ahead)) < 1e-12
		      && Off(cross, square) < 1e-12, "OrbitOf: its two ways one unit long, square, and crossed they are the orbit's square way");
		Check(fabs(StarSystem::Length(StarSystem::OnOrbit(orbit, 0.0)) - 1000000.0) < 1e-6 && fabs(StarSystem::Length(StarSystem::OnOrbit(orbit, kPi)) - 3000000.0) < 1e-6
		      && fabs(orbit.e - 0.5) < 1e-15, "OnOrbit at 0 and pi: its closest and farthest points, 1,000,000 and 3,000,000 km; stretched 0.5");
	}

	// 4. THE MOST STRETCHED ELLIPSE THE RANGES ALLOW: closest 1,000 km, farthest 2,000,000,000,000 km (stretched 1 less a millionth of a
	// thousandth). The halving must meet its stated accuracy everywhere, even right at the closest point where the sum is flattest: E less
	// e sin E within 1e-14 of the time asked, and the place within 10 m of where the true E puts it; and give a place that is a number, and
	// between the closest and the farthest, at every clock
	{
		// its numbers worked out here, not taken from the header: how stretched it is, and how far out an E puts it (written as the closest
		// plus the rest times sin squared of half E, so nothing near 1 is taken from 1)
		StarSystem::System const extreme = Orbiting(1, 2000000000, 0, 0, 0, 0);
		StarSystem::Orbit const orbit = StarSystem::OrbitOf(extreme.bodies[1]);
		double const closestKm = 1000.0, farthestKm = 2e12;
		double const e = (farthestKm - closestKm) / (farthestKm + closestKm);
		auto outAt = [&](double around) { double const half = sin(around / 2.0); return closestKm + (farthestKm - closestKm) * half * half; };
		double worstTime = 0.0, worstPlace = 0.0, worstOut = 0.0;
		int bad = 0;

		for (int i = 0; i <= 20000; i++)
		{
			double const mean = 2.0 * kPi * i / 20001.0;
			double const around = StarSystem::AroundFor(mean, e);

			worstTime = fmax(worstTime, fabs(around - e * sin(around) - mean));
		}

		for (double tiny : { 1e-15, 1e-12, 1e-9, 1e-6, 1e-3, 2.0 * kPi - 1e-9 })
		{
			double const around = StarSystem::AroundFor(tiny, e);

			worstTime = fmax(worstTime, fabs(around - e * sin(around) - tiny));
		}

		// known answers: an E, its time by Kepler's equation, and back. E from -pi to pi, so that next to the closest point (E near 0, from
		// either side) the time is a small number a double holds to its last figure; near 2 pi it would hold only about 16 figures of
		// 6.28, and the true E for that rounded time would itself be kilometres away on this orbit
		for (int i = 0; i <= 4000; i++)
		{
			double const truth = (i < 2000) ? pow(10.0, -9.0 + 9.0 * i / 2000.0)
				: (i < 3000) ? -pow(10.0, -9.0 + 9.0 * (i - 2000) / 1000.0) : -kPi + 2.0 * kPi * (i - 3000) / 1000.0;
			double const found = StarSystem::AroundFor(truth - e * sin(truth), e);

			worstPlace = fmax(worstPlace, Off(StarSystem::OnOrbit(orbit, found), StarSystem::OnOrbit(orbit, truth)));
			worstOut = fmax(worstOut, fabs(StarSystem::Length(StarSystem::OnOrbit(orbit, truth)) - outAt(truth)) / outAt(truth));
		}

		// the places, at 10,000 clocks round the turn and at clocks just after its closest point
		std::vector<int64_t> clocks = { 0, 1, 2, 10, 100, 1000, 10000, 100000, 1000000, 499999999, 500000000, 500000001, 999999999 };

		for (int i = 0; i < 10000; i++)
		{
			clocks.push_back((int64_t)(kWholeTurn * i / 10000.0) + 7);
		}

		for (int64_t clock : clocks)
		{
			StarSystem::Way const at = PlaceAt(extreme, clock, 1);
			double const out = StarSystem::Length(at);

			bad += (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z) || !(out >= 1000.0 - 0.01) || !(out <= 2e12 + 0.01)) ? 1 : 0;
		}

		Check(Readable(extreme) && fabs(orbit.e - e) < 1e-15 && e < 1.0, "the most stretched ellipse, 1,000 km to 2,000,000,000,000 km, is a record Read accepts, "
		      "and OrbitOf has it stretched " + std::to_string((1.0 - orbit.e) * 1e9) + " thousand-millionths short of 1 (1 asked)");
		Check(worstTime < 1e-14, "its halving: E - e sin E within 1e-14 of the time at 20,007 times (worst " + std::to_string(worstTime * 1e15) + "e-15)");
		// just before its closest point is the mirror of just after it: the same x, the opposite y (the time is told in whole numbers on
		// both sides, TurnedNearestAt)
		double worstMirror = 0.0;

		for (int64_t step : { (int64_t)1, (int64_t)10, (int64_t)1000, (int64_t)1000000, (int64_t)100000000 })
		{
			StarSystem::Way const after = PlaceAt(extreme, step, 1);
			StarSystem::Way const before = PlaceAt(extreme, (int64_t)kWholeTurn - step, 1);

			worstMirror = fmax(worstMirror, Off(before, { after.x, -after.y, after.z }));
		}

		Check(worstMirror < 0.01, "just before its closest point is the mirror of just after it, 1 to 100,000,000 clock steps either side, within 10 m (worst "
		      + std::to_string(worstMirror * 1000.0) + " m)");
		Check(worstOut < 1e-12 && worstPlace < 0.01, "its places from 4,001 known E, -pi to pi: each as far out as the E says (worst "
		      + std::to_string(worstOut) + " of it), and the halving's within 10 m of the true E's (worst " + std::to_string(worstPlace * 1000.0) + " m)");
		Check(bad == 0 && fabs(StarSystem::Length(PlaceAt(extreme, 0, 1)) - 1000.0) < 0.01 && fabs(StarSystem::Length(PlaceAt(extreme, 500000000, 1)) - 2e12) < 0.01,
		      "at " + std::to_string(clocks.size()) + " clocks, right after its closest point too, a place that is a number, between 1,000 km and "
		      "2,000,000,000,000 km; at clock 0, 1,000 km out; half a turn on, 2,000,000,000,000 km");
	}

	// 5. THE LIGHT OF A STAR: its width over its distance, squared, times its heat over our sun's, to the fourth. Our sun from the Earth is
	// (1,392,700 / 149,600,000) squared; twice as hot, 16 times that; twice as far, a quarter
	{
		StarSystem::Body sun = MakeBody(StarSystem::kStar, "OUR SUN", -1, 1392700, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0);
		double const ours = (1392700.0 / 149600000.0) * (1392700.0 / 149600000.0);
		double const here = StarSystem::LightOf(sun, 149600000.0);
		double const farther = StarSystem::LightOf(sun, 299200000.0);

		sun.heat = 11600;
		Check(fabs(here / ours - 1.0) < 1e-12 && fabs(farther / ours - 0.25) < 1e-12 && fabs(StarSystem::LightOf(sun, 149600000.0) / ours - 16.0) < 1e-12,
		      "LightOf: our sun from the Earth, from twice as far (a quarter), and twice as hot (16 times)");
	}

	// 6. THE MAP'S SUN: the brightest star by that light, from where the map is at the clock's start
	{
		// a map near the smaller star of a wide pair: the wide one at the middle, the small one 1,500,000,000 km out, the map's planet
		// 150,000,000 km from the small one. The small one gives it about 20 times the light: it is the sun (the widest was the old rule)
		StarSystem::System wide;

		memset(&wide, 0, sizeof(wide));
		Name(wide.name, "A WIDE PAIR");
		wide.count = 3;
		wide.standsOn = 2;
		wide.pace = 1000;
		wide.bodies[0] = MakeBody(StarSystem::kStar, "THE WIDE STAR", -1, 1500000, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0);
		wide.bodies[1] = MakeBody(StarSystem::kStar, "THE NEAR STAR", -1, 700000, 255, 200, 150, 1500000, 100000000, 0, 0, 0, 0, 0);
		wide.bodies[2] = MakeBody(StarSystem::kPlanet, "THE MAP", 1, 5000, 100, 100, 100, 150000, 1000000, 1000, 0, 0, 0, 0);
		Check(Readable(wide) && StarSystem::SunOf(wide) == 1, "a map near the smaller star of a wide pair: that near star is its sun, not the wide far one");

		// the same system with the map elsewhere (a ship as the home): an eye 3,000,000 km from the wide star is lit most by it; one 3,000,000 km
		// from the near star by that one; the body's own place when no eye is given
		{
			StarSystem::Way places[StarSystem::kMostBodies];

			StarSystem::PlacesAt(wide, StarSystem::ClockAt(wide, 0), places);

			StarSystem::Way const byTheWide = StarSystem::Plus(places[0], StarSystem::Way { 3000000.0, 0.0, 0.0 });
			StarSystem::Way const byTheNear = StarSystem::Plus(places[1], StarSystem::Way { 3000000.0, 0.0, 0.0 });

			Check(StarSystem::SunOf(wide, &byTheWide) == 0, "an eye 3,000,000 km from the wide star: it is the sun, whatever body the record's map stands on");
			Check(StarSystem::SunOf(wide, &byTheNear) == 1, "an eye 3,000,000 km from the near star: that one is the sun");
			Check(StarSystem::SunOf(wide, nullptr) == StarSystem::SunOf(wide), "no eye given: the body's own place, as before");
		}

		// a small hot star (700,000 km, 10,000 K) and a big cool one (1,500,000 km, 3,000 K), a close pair, the map 150,000,000 km off:
		// the small one gives 27 times the light
		StarSystem::System hot;

		memset(&hot, 0, sizeof(hot));
		Name(hot.name, "A HOT AND A COOL STAR");
		hot.count = 3;
		hot.standsOn = 2;
		hot.pace = 1000;
		hot.bodies[0] = MakeBody(StarSystem::kStar, "THE BIG COOL STAR", -1, 1500000, 255, 150, 100, 1000, 10000, 0, 0, 0, 0, 0);
		hot.bodies[1] = MakeBody(StarSystem::kStar, "THE SMALL HOT STAR", -1, 700000, 200, 220, 255, 1000, 10000, 0, 18000, 0, 0, 0);
		hot.bodies[2] = MakeBody(StarSystem::kPlanet, "THE MAP", -1, 5000, 100, 100, 100, 150000, 1000000, 1000, 0, 0, 0, 0);
		hot.bodies[0].heat = 3000;
		hot.bodies[1].heat = 10000;
		Check(Readable(hot) && StarSystem::SunOf(hot) == 1, "a small hot star outshines a big cool one: the small hot one is the sun");

		// two equal stars 100,000,000 km apart, turning in 100 hours, the map 150,000,000 km out: the one nearer the map at the clock's start
		// is the sun, and a start half their turn later makes it the other
		StarSystem::System twins;

		memset(&twins, 0, sizeof(twins));
		Name(twins.name, "TWINS");
		twins.count = 3;
		twins.standsOn = 2;
		twins.pace = 1000;
		twins.bodies[0] = MakeBody(StarSystem::kStar, "TWIN ONE", -1, 1000000, 255, 255, 255, 50000, 10000, 0, 0, 0, 0, 0);
		twins.bodies[1] = MakeBody(StarSystem::kStar, "TWIN TWO", -1, 1000000, 255, 255, 255, 50000, 10000, 0, 18000, 0, 0, 0);
		twins.bodies[2] = MakeBody(StarSystem::kPlanet, "THE MAP", -1, 5000, 100, 100, 100, 150000, 100000000, 1000, 0, 0, 0, 0);

		StarSystem::System later = twins;

		later.start = 5000;
		Check(Readable(twins) && Readable(later) && StarSystem::SunOf(twins) == 0 && StarSystem::SunOf(later) == 1,
		      "two equal stars: the one nearer the map at the clock's start is the sun (a start half their turn later: the other)");
		Check(StarSystem::SunOf(GoodSystem()) == 0, "the good system: its wider, hotter star is the sun");
	}
}

// MINUS TILTS (2026-12-14): an orbit's tilt and a body's axis tilt are -180 to 180 degrees, kept as the person set them, never turned into
// their plus twins. The ask, as the team's order of that day quotes it: "I can do +/- 180 inclination (even if they're quivalent/mirror/don't
// make much sense, this is for humans to deal better with the interface)". A minus orbit tilt is the same orbit as the plus one with its node
// and both its angles from the node turned half a turn; a minus axis tilt leans the axis the other way about the circle's start way, which no
// plus number gives
static void TestMinusTilts()
{
	printf("MINUS TILTS\n");

	// 1. READ BACK AS WRITTEN: the good system with its giant's orbit tilted -45 and the moon the map stands on leaning -23.44, then both at -180
	{
		StarSystem::System system = GoodSystem();

		system.bodies[2].tilt = -4500;
		system.bodies[3].axisTilt = -2344;
		Check(Readable(system), "an orbit tilted -45 and an axis leaning -23.44: read back as written");
		system.bodies[2].tilt = -18000;
		system.bodies[3].axisTilt = -18000;
		Check(Readable(system), "and both at -180: read back as written");
	}

	// 2. THE SAME ORBIT: tilted -30 about a node at 40, its closest point 70 past the node and its start 10, is tilted +30 about 220 with its
	// angles 250 and 190: the same place at every clock over a whole turn (the game's PlacesAt); and its plane's square way is the plus one's
	// mirrored round the up way (x and y turned over), as CircleWays gives it
	{
		StarSystem::System const minus = Orbiting(1000, 3000, 7000, -3000, 4000, 1000);
		StarSystem::System const twin = Orbiting(1000, 3000, 25000, 3000, 22000, 19000);
		StarSystem::System const plus = Orbiting(1000, 3000, 7000, 3000, 4000, 1000);
		double worst = 0.0;

		for (int step = 0; step <= 720; step++)
		{
			int64_t const clock = (int64_t)(step * kWholeTurn / 720.0);
			double const off = Off(PlaceAt(minus, clock, 1), PlaceAt(twin, clock, 1));

			worst = (off > worst) ? off : worst;
		}

		Check(Readable(minus) && Readable(twin) && worst < 0.001,
		      "tilted -30 about a node at 40 is the orbit of +30 about 220, its angles turned half a turn: the same place over a whole turn (worst "
		      + std::to_string(worst) + " km)");

		StarSystem::Way along, quarter, squareMinus, squarePlus;

		StarSystem::CircleWays(minus.bodies[1], &along, &quarter, &squareMinus);
		StarSystem::CircleWays(plus.bodies[1], &along, &quarter, &squarePlus);
		Check(fabs(squareMinus.x + squarePlus.x) < 1e-12 && fabs(squareMinus.y + squarePlus.y) < 1e-12 && fabs(squareMinus.z - squarePlus.z) < 1e-12
		      && fabs(squarePlus.x) > 0.1, "and its plane leans the other way: its square way is +30's with x and y turned over");
	}

	// 3. THE AXIS LEANS THE OTHER WAY: the map at the pole (latitude 90) of a planet leaning -23.44 sees up along its axis, which is the square way
	// times cos 23.44 PLUS the quarter way times sin 23.44 (GroundAt: square cos lean less quarter sin lean); +23.44 gives the minus of the
	// quarter part. Its orbit tilted 10 about a node at 20, at three clocks
	{
		StarSystem::System minus = Orbiting(180000, 180000, 0, 1000, 2000, 0);

		minus.latitude = 9000;
		minus.bodies[1].axisTilt = -2344;

		StarSystem::System plus = minus;

		plus.bodies[1].axisTilt = 2344;

		StarSystem::Way along, quarter, square;

		StarSystem::CircleWays(minus.bodies[1], &along, &quarter, &square);

		double const lean = 23.44 * StarSystem::kDegree;
		StarSystem::Way const wantMinus = StarSystem::Plus(StarSystem::Times(square, cos(lean)), StarSystem::Times(quarter, sin(lean)));
		StarSystem::Way const wantPlus = StarSystem::Minus(StarSystem::Times(square, cos(lean)), StarSystem::Times(quarter, sin(lean)));
		double worst = 0.0;

		for (int64_t clock : { (int64_t)0, (int64_t)123456789, (int64_t)777777777 })
		{
			StarSystem::Way placesMinus[StarSystem::kMostBodies], placesPlus[StarSystem::kMostBodies];

			StarSystem::PlacesAt(minus, clock, placesMinus);
			StarSystem::PlacesAt(plus, clock, placesPlus);

			double const offMinus = Off(StarSystem::GroundAt(minus, clock, placesMinus).up, wantMinus);
			double const offPlus = Off(StarSystem::GroundAt(plus, clock, placesPlus).up, wantPlus);

			worst = (offMinus > worst) ? offMinus : worst;
			worst = (offPlus > worst) ? offPlus : worst;
		}

		Check(Readable(minus) && Readable(plus) && worst < 1e-12 && Off(wantMinus, wantPlus) > 0.5,
		      "an axis leaning -23.44 leans the other way about the circle's start way from +23.44: the pole's up is each one's axis (worst "
		      + std::to_string(worst) + ")");
	}
}

// THE STAR KINDS (an editor's picker, StarKindNumber): every row makes a star Read accepts, put in the good system in its first star's
// place with the row's width (WidthKmOf), heat and colour; and the rows at the table's ends and our own sun hold their numbers
static const StarSystem::StarKind *KindNamed(const char *start)
{
	for (int which = 0; which < StarSystem::kStarKinds; which++)
	{
		StarSystem::StarKind const &kind = StarSystem::StarKindNumber(which);

		if (kind.name && strncmp(kind.name, start, strlen(start)) == 0)
		{
			return &kind;
		}
	}

	return 0;
}


static void TestStarKinds()
{
	printf("THE STAR KINDS\n");

	int good = 0;
	std::string firstBad;

	for (int which = 0; which < StarSystem::kStarKinds; which++)
	{
		StarSystem::StarKind const &kind = StarSystem::StarKindNumber(which);
		StarSystem::System system = GoodSystem();
		StarSystem::Body &star = system.bodies[0];

		star.sizeKm = StarSystem::WidthKmOf(kind);
		star.heat = kind.heat;
		star.red = kind.red;
		star.green = kind.green;
		star.blue = kind.blue;

		bool const ok = kind.name && kind.name[0] && kind.widthSuns > 0.0 && kind.massSuns > 0.0 && Readable(system);

		good += ok ? 1 : 0;

		if (!ok && firstBad.empty())
		{
			firstBad = (kind.name && kind.name[0]) ? kind.name : "a row with no name";
		}
	}

	Check(StarSystem::kStarKinds == 14 && good == StarSystem::kStarKinds, "every one of the " + std::to_string(StarSystem::kStarKinds)
	      + " star kinds makes a star Read accepts" + (firstBad.empty() ? "" : " (the first that doesn't: " + firstBad + ")"));

	// our sun: 1,391,400 km (twice the IAU's 695,700), 5,772 K, one sun's mass; the smallest, a white dwarf (Sirius B, 0.0084 of our sun's
	// width: 11,688 km); and the widest, a red supergiant (Betelgeuse, about 760: 1,057,464,000 km, under the record's 2,000,000,000)
	StarSystem::StarKind const *const sun = KindNamed("G,");
	StarSystem::StarKind const *const dwarf = KindNamed("A WHITE DWARF");
	StarSystem::StarKind const *const supergiant = KindNamed("A RED SUPERGIANT");

	Check(sun && StarSystem::WidthKmOf(*sun) == 1391400 && sun->heat == 5772 && sun->massSuns == 1.0, "our sun's row: 1,391,400 km, 5,772 K, one sun's mass");
	Check(dwarf && StarSystem::WidthKmOf(*dwarf) == 11688 && supergiant && StarSystem::WidthKmOf(*supergiant) == 1057464000,
	      "the table's ends: a white dwarf 11,688 km wide, a red supergiant 1,057,464,000 km");
}

// HOW MUCH OF A SUN A NEARER BODY COVERS (SunCovered; ruling 3: "a moon in front of a sun dims the map's light by the part it covers"):
// known answers. A sun 1 degree across, straight ahead; bodies set by how far their middle is from the sun's and how wide they are, nearer
// or farther than it. Two equal discs whose middles are one radius apart overlap 2 acos(1/2) - (sqrt 3)/2 of a radius squared, 0.3910 of
// either disc (the lens's area); a disc a fifth as wide inside the sun covers (1/5)^2 = 0.04 of it
static StarSystem::InTheSky SkyBody(int body, double offDegrees, double width, double distanceKm)
{
	StarSystem::InTheSky sky;

	memset(&sky, 0, sizeof(sky));
	sky.body = body;
	sky.kind = (body == 0) ? StarSystem::kStar : StarSystem::kMoon;
	sky.width = width;
	sky.distanceKm = distanceKm;
	sky.way[0] = (float)sin(offDegrees * StarSystem::kDegree);
	sky.way[1] = 0.0f;
	sky.way[2] = (float)cos(offDegrees * StarSystem::kDegree);
	return sky;
}

static void TestSunCovered()
{
	printf("HOW MUCH OF A SUN IS COVERED\n");

	StarSystem::InTheSky const sun = SkyBody(0, 0.0, 1.0, 1e8);
	double const lens = (2.0 * acos(0.5) - sqrt(3.0) / 2.0) / kPi;
	auto covered = [&](std::vector<StarSystem::InTheSky> bodies)
	{
		bodies.insert(bodies.begin(), sun);
		return StarSystem::SunCovered(bodies.data(), (int)bodies.size(), 0);
	};

	Check(covered({ SkyBody(1, 5.0, 0.5, 1e6) }) == 0.0, "a body 5 degrees off, half a degree wide: none of the sun covered");
	Check(fabs(covered({ SkyBody(1, 0.0, 2.0, 1e6) }) - 1.0) < 1e-9, "a body twice as wide, straight in front of it: all of it");
	Check(fabs(covered({ SkyBody(1, 0.5, 1.0, 1e6) }) - lens) < 0.01, "a body as wide, its middle one radius off: " + std::to_string(lens) + " of it, the lens (within 0.01)");
	Check(fabs(covered({ SkyBody(1, 0.5, 1.0, 1e6), SkyBody(2, 0.5, 1.0, 2e6) }) - lens) < 0.01, "two such bodies over the same part: counted once");
	Check(fabs(covered({ SkyBody(1, 0.2, 0.2, 1e6) }) - 0.04) < 0.003, "a body a fifth as wide, wholly on it: 0.04 of it (within 0.003)");
	Check(covered({ SkyBody(1, 0.0, 2.0, 2e8) }) == 0.0, "a body wider than it but farther away, behind it: none covered");
	Check(fabs(covered({ SkyBody(1, -0.5, 1.0, 1e6), SkyBody(2, 0.5, 1.0, 1e6) }) - 2.0 * lens) < 0.02,
	      "two bodies covering its two sides, not overlapping each other there: the two lenses added (within 0.02)");
}

// LAYOUT 3 (2026-12-08; the table agreed that day): a body 148 bytes, its four new numbers at 132
// to 147 (a pulsar's turns a minute and its beams, a planet's or a moon's air and its tint), and two new kinds: the BLACK HOLE (4), which is the sun, one at
// most, round the middle, lighting nothing; and the PULSAR (5), one at most, never the sun. The numbers are this file's own, so the rows run on a layout-2
// reader too (red), and match the reader's own once it knows them (static_assert in TestLayout3)
int const k3BodyBytes = 148;
int const k3PulseTurnsAt = 132;
int const k3BeamsAt = 136;
int const k3AirKindAt = 140;
int const k3AirTintAt = 144;
int const k3BlackHole = 4;
int const k3Pulsar = 5;

// A system's record in layout 3: what Write gives (any layout from 2), each body's first 132 bytes kept and the four new numbers put after them
static std::vector<unsigned char> Layout3(const StarSystem::System &system, const std::vector<std::array<int32_t, 4>> &extras)
{
	std::vector<unsigned char> const written = Bytes(system);
	int const header = StarSystem::NumberAt(written.data(), StarSystem::kHeaderBytesAt);
	int const each = StarSystem::NumberAt(written.data(), StarSystem::kBodyBytesAt);
	std::vector<unsigned char> out((size_t)(header + system.count * k3BodyBytes), 0);

	memcpy(out.data(), written.data(), (size_t)header);

	for (int which = 0; which < system.count; which++)
	{
		memcpy(out.data() + header + which * k3BodyBytes, written.data() + header + which * each, (size_t)(each < 132 ? each : 132));

		for (int i = 0; i < 4 && which < (int)extras.size(); i++)
		{
			Put(out, header + which * k3BodyBytes + k3PulseTurnsAt + 4 * i, extras[(size_t)which][(size_t)i]);
		}
	}

	Put(out, 0, 3);
	Put(out, StarSystem::kBodyBytesAt, k3BodyBytes);
	return out;
}

// A layout-3 record read as the game and the editor read one (projload.cpp, star_home.cpp StarRecords_UpdateAtOpen): updated to this layout
// first (StarSystem::Update), then read; when it can't be updated, left out with the updater's words
static StarSystem::Reading ReadLayout3(const std::vector<unsigned char> &bytes, StarSystem::System *system)
{
	std::vector<unsigned char> made((size_t)StarSystem::BytesWithNoRing(StarSystem::kMostBodies));
	StarSystem::Updating const updating = StarSystem::Update(bytes.data(), (int)bytes.size(), made.data(), (int)made.size());

	if (!updating.done)
	{
		memset(system, 0, sizeof(*system));
		return StarSystem::Reading{ false, updating.why, 0 };
	}

	return StarSystem::Read(made.data(), updating.bytes, system);
}

// Where body `which` starts in a layout-3 record from Layout3
static int Body3(int which)
{
	return StarSystem::kHeaderBytes + which * k3BodyBytes;
}

// THE HOLE SYSTEM: the good system with its first star a black hole (heat 0: it lights nothing) and its second a pulsar (60 turns a minute, its beams on),
// the giant with an air (1, EARTH) and the moon the map stands on with an air and a tint
static std::vector<unsigned char> HoleRecord()
{
	std::vector<unsigned char> bytes = Layout3(GoodSystem(), { { 0, 0, 0, 0 }, { 60, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 3, 0x00336699 } });

	Put(bytes, Body3(0) + StarSystem::kKindAt, k3BlackHole);
	Put(bytes, Body3(0) + StarSystem::kHeatAt, 0);
	Put(bytes, Body3(1) + StarSystem::kKindAt, k3Pulsar);
	return bytes;
}

static void TestLayout3()
{
	printf("LAYOUT 3: the black hole, the pulsar, the air\n");

	// this file's numbers are the reader's own
	static_assert(k3BodyBytes == StarSystem::kLayout3BodyBytes && k3PulseTurnsAt == StarSystem::kPulseTurnsAt && k3BeamsAt == StarSystem::kBeamsAt
	              && k3AirKindAt == StarSystem::kAirKindAt && k3AirTintAt == StarSystem::kAirTintAt, "layout 3's places, as the reader has them");
	static_assert(k3BlackHole == StarSystem::kBlackHole && k3Pulsar == StarSystem::kPulsar, "layout 3's kinds, as the reader has them");
	static_assert(StarSystem::kMostPulseTurns == 120 && StarSystem::kLayout == 6 && StarSystem::kLayout2BodyBytes == 132, "the flashing limit and the layouts");

	// THE SEAM with every writer (the editor builds whole records with Write: star_edit, and the home and pulsar picks read what Write made)
	{
		// Write writes layout 6 (since 2026-12-14), each body 164 bytes, layout 3's four new numbers as the Body holds them
		StarSystem::System four = GoodSystem();

		four.bodies[1].kind = k3Pulsar;
		four.bodies[1].pulseTurns = 45;
		four.bodies[1].beams = 1;
		four.bodies[3].airKind = 12;
		four.bodies[3].airTint = 0x00123456;

		std::vector<unsigned char> const written = Bytes(four);
		StarSystem::System back;
		StarSystem::Reading const backRead = StarSystem::Read(written.data(), (int)written.size(), &back);

		Check(written.size() == (size_t)(StarSystem::kHeaderBytes + 4 * 164) && StarSystem::NumberAt(written.data(), StarSystem::kBodyBytesAt) == 164
		      && StarSystem::NumberAt(written.data(), 0) == 6, "Write writes layout 6: version 6, each body 164 bytes");
		Check(backRead.read && SameSystem(back, four), "a pulsar's turns and beams and a moon's air and tint, written and read back as they were");

		// a body made fresh (zeroed: memset, as MakeBody does, or Body{}, as the editor's Add does) says 0 for all four
		StarSystem::Body fresh = {};
		StarSystem::System good = GoodSystem();

		good.bodies[2] = fresh;
		good.bodies[2] = MakeBody(StarSystem::kPlanet, "THE GIANT", -1, 140000, 214, 186, 148, 180000, 910300, 990, 9000, 0, 0, 0);
		good.bodies[2].farthest = 190000;
		good.bodies[2].closestAngle = 4500;
		good.bodies[2].realTurn = 2 * 910300;

		std::vector<unsigned char> const made = Bytes(good);
		StarSystem::Reading const madeRead = StarSystem::Read(made.data(), (int)made.size(), &back);

		Check(fresh.pulseTurns == 0 && fresh.beams == 0 && fresh.airKind == 0 && fresh.airTint == 0, "a Body{} says 0 for the four new numbers");
		Check(madeRead.read && back.bodies[2].pulseTurns == 0 && back.bodies[2].beams == 0 && back.bodies[2].airKind == 0 && back.bodies[2].airTint == 0
		      && StarSystem::NumberAt(made.data(), BodyAt(2) + StarSystem::kAirKindAt) == 0, "a body made fresh is written and read with the four at 0 (not said)");

		// a layout-2 record (as an older map holds one), UPDATED, read, written again and read: layout 6, nothing lost
		std::vector<unsigned char> const three = Bytes(GoodSystem());
		std::vector<unsigned char> two((size_t)(StarSystem::kHeaderBytes + 4 * 132), 0);

		memcpy(two.data(), three.data(), (size_t)StarSystem::kHeaderBytes);

		for (int which = 0; which < 4; which++)
		{
			memcpy(two.data() + StarSystem::kHeaderBytes + which * 132, three.data() + BodyAt(which), 132);
		}

		Put(two, 0, 2);
		Put(two, StarSystem::kBodyBytesAt, 132);

		StarSystem::System fromTwo, again;
		std::vector<unsigned char> twoUpdated((size_t)StarSystem::BytesWithNoRing(4));
		StarSystem::Updating const twoUpdating = StarSystem::Update(two.data(), (int)two.size(), twoUpdated.data(), (int)twoUpdated.size());
		StarSystem::Reading const twoRead = StarSystem::Read(twoUpdated.data(), twoUpdating.bytes, &fromTwo);

		Check(twoUpdating.done && twoUpdating.fromLayout == 2 && twoUpdated == three, "a layout-2 record is updated to exactly what Write makes of the same system");
		std::vector<unsigned char> const rewritten = Bytes(fromTwo);
		StarSystem::Reading const againRead = StarSystem::Read(rewritten.data(), (int)rewritten.size(), &again);

		Check(twoRead.read && SameSystem(fromTwo, GoodSystem()), "updated, a layout-2 record reads as written, its four new numbers 0");
		Check(againRead.read && SameSystem(again, fromTwo) && StarSystem::NumberAt(rewritten.data(), 0) == 6 && rewritten.size() == 744,
		      "written again it is layout 6 (744 bytes), and read back the same: nothing lost");
	}

	StarSystem::System read;
	StarSystem::Reading reading;

	// THE HOLE SYSTEM, read by this reader
	{
		std::vector<unsigned char> const hole = HoleRecord();

		reading = ReadLayout3(hole, &read);
		Check(reading.read && reading.leftOut == 0 && read.bodies[0].used && read.bodies[1].used,
		      "a black hole and a pulsar are read, nothing left out");
		Check(reading.read && read.bodies[0].kind == k3BlackHole && read.bodies[1].kind == k3Pulsar, "with their kinds, 4 and 5");
		Check(reading.read && StarSystem::SunOf(read) == 0, "the black hole is the map's sun");

		// a pulsar never a sun, a hole always: with the pulsar made a bright ordinary star, the hole is still the sun
		std::vector<unsigned char> bright = hole;

		Put(bright, Body3(1) + StarSystem::kKindAt, StarSystem::kStar);
		Put(bright, Body3(1) + k3PulseTurnsAt, 0);
		Put(bright, Body3(1) + k3BeamsAt, 0);
		Put(bright, Body3(1) + StarSystem::kHeatAt, 40000);
		reading = ReadLayout3(bright, &read);
		Check(reading.read && StarSystem::SunOf(read) == 0, "beside a star far brighter at the map, the black hole is still the sun");

		// A HOLE LIGHTS NOTHING (the 12-06 ruling, sun_light.cpp: "blackholes light up nothing"): no planet or moon in the sky has the hole as its lamp
		StarSystem::InTheSky sky[StarSystem::kMostBodies];
		int shown = 0;

		// the sky of the map on its body, the body it stands on left out, as the game works it out (sun_light.cpp SkyNow)
		if (reading.read)
		{
			int64_t const clock = StarSystem::ClockAt(read, 0);
			StarSystem::Way places[StarSystem::kMostBodies];

			StarSystem::PlacesAt(read, clock, places);
			shown = StarSystem::SkyFrom(read, clock, places, StarSystem::GroundAt(read, clock, places), read.standsOn, sky, StarSystem::kMostBodies);
		}

		bool neverTheHole = shown > 0;

		for (int i = 0; i < shown; i++)
		{
			neverTheHole = neverTheHole && sky[i].lamp != 0;
		}

		Check(neverTheHole, "no body in the sky is lit by the black hole: its lamp is the star, never the hole");

	}

	// RULES, each refused whole with its words
	struct Row
	{
		const char *reason;
		std::function<void(std::vector<unsigned char> &)> make;
		const char *why;
	};

	char const *const kPulseWords = "a pulsar's turns are not 1 to 120 a minute, or its beams not 0 or 1";
	char const *const kOnlyPulsar = "a body that isn't a pulsar has turns or beams: they must be 0";
	char const *const kAirWords = "a body's air is not 0 (not said) to 37, or its tint not 0 to 0xFFFFFF";
	char const *const kAirOnStar = "a star, a black hole or a pulsar has an air or a tint: they must be 0";
	char const *const kTintNoAir = "a body's air tint is said with no air: it must be 0";
	char const *const kHoleRound = "a black hole goes round the middle, as the system's sun, never round a body";
	char const *const kHoleHeat = "a black hole's heat is not 0: it lights nothing";
	char const *const kStandsOnHole = "the map stands on a black hole or a pulsar";
	char const *const kNoSun = "it has no star, pulsar or black hole";
	int const kGiant3 = Body3(2);
	int const kMoon3 = Body3(3);

	std::vector<Row> const rows =
	{
		{ "a pulsar's turns 0", [](std::vector<unsigned char> &b) { Put(b, Body3(1) + k3PulseTurnsAt, 0); }, kPulseWords },
		{ "a pulsar's turns 121 (past the flashing limit)", [](std::vector<unsigned char> &b) { Put(b, Body3(1) + k3PulseTurnsAt, 121); }, kPulseWords },
		{ "a pulsar's turns -1", [](std::vector<unsigned char> &b) { Put(b, Body3(1) + k3PulseTurnsAt, -1); }, kPulseWords },
		{ "a pulsar's beams 2", [](std::vector<unsigned char> &b) { Put(b, Body3(1) + k3BeamsAt, 2); }, kPulseWords },
		{ "a pulsar's beams -1", [](std::vector<unsigned char> &b) { Put(b, Body3(1) + k3BeamsAt, -1); }, kPulseWords },
		{ "a planet with turns", [=](std::vector<unsigned char> &b) { Put(b, kGiant3 + k3PulseTurnsAt, 60); }, kOnlyPulsar },
		{ "a black hole with beams", [](std::vector<unsigned char> &b) { Put(b, Body3(0) + k3BeamsAt, 1); }, kOnlyPulsar },
		{ "an air of -1", [=](std::vector<unsigned char> &b) { Put(b, kGiant3 + k3AirKindAt, -1); }, kAirWords },
		{ "an air of 38 (past the 37 airs)", [=](std::vector<unsigned char> &b) { Put(b, kGiant3 + k3AirKindAt, 38); }, kAirWords },
		{ "a tint of -1", [=](std::vector<unsigned char> &b) { Put(b, kMoon3 + k3AirTintAt, -1); }, kAirWords },
		{ "a tint past 0xFFFFFF (a top byte)", [=](std::vector<unsigned char> &b) { Put(b, kMoon3 + k3AirTintAt, 0x01000000); }, kAirWords },
		{ "a tint with no air", [=](std::vector<unsigned char> &b) { Put(b, kGiant3 + k3AirKindAt, 0); Put(b, kGiant3 + k3AirTintAt, 0x00102030); }, kTintNoAir },
		{ "a pulsar with an air", [](std::vector<unsigned char> &b) { Put(b, Body3(1) + k3AirKindAt, 1); }, kAirOnStar },
		{ "a black hole with a tint", [](std::vector<unsigned char> &b) { Put(b, Body3(0) + k3AirKindAt, 1); Put(b, Body3(0) + k3AirTintAt, 5); }, kAirOnStar },
		{ "a black hole's heat 100", [](std::vector<unsigned char> &b) { Put(b, Body3(0) + StarSystem::kHeatAt, 100); }, kHoleHeat },
		{ "the map on the pulsar", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kStandsOnAt, 1); Put(b, Body3(1) + StarSystem::kDayAt, 100); }, kStandsOnHole },
		{ "the map on the black hole", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kStandsOnAt, 0); Put(b, Body3(0) + StarSystem::kDayAt, 100); }, kStandsOnHole },
		{ "no star, pulsar or hole (the hole and the pulsar made planets)", [](std::vector<unsigned char> &b)
		  { Put(b, Body3(0) + StarSystem::kKindAt, StarSystem::kPlanet); Put(b, Body3(1) + StarSystem::kKindAt, StarSystem::kPlanet);
		    Put(b, Body3(1) + StarSystem::kHeatAt, 0); Put(b, Body3(1) + k3PulseTurnsAt, 0); Put(b, Body3(1) + k3BeamsAt, 0); }, kNoSun },
	};

	for (Row const &row : rows)
	{
		std::vector<unsigned char> bytes = HoleRecord();

		row.make(bytes);
		reading = ReadLayout3(bytes, &read);
		Check(!reading.read && std::string(reading.why) == row.why && NothingKept(read), std::string("refused whole: ") + row.reason + " (" + row.why + ")");
	}

	// TWO BLACK HOLES ARE READ (the pulsar made one), and the map's sun is the first of them. Asked 2026-12-14: "Pulsar, blackholes,
	// stars are all the same right, just different shaders, there should be no rule preventing any of them single or in pairs"
	{
		std::vector<unsigned char> bytes = HoleRecord();

		Put(bytes, Body3(1) + StarSystem::kKindAt, k3BlackHole);
		Put(bytes, Body3(1) + StarSystem::kHeatAt, 0);
		Put(bytes, Body3(1) + k3PulseTurnsAt, 0);
		Put(bytes, Body3(1) + k3BeamsAt, 0);
		reading = ReadLayout3(bytes, &read);
		Check(reading.read && read.bodies[0].kind == k3BlackHole && read.bodies[1].kind == k3BlackHole && StarSystem::SunOf(read) == 0,
			"two black holes are read, the first the sun");

		// and written again at layout 6 (a planet's or a moon's cloud strength, 2026-12-14; the two changes to the reader met in one merge), with a planet's
		// clouds at 250: the two holes, the sun and every body come back the same
		StarSystem::System again = {};
		int planet = -1;

		for (int i = 0; i < read.count && planet < 0; i++)
		{
			planet = (read.bodies[i].kind == StarSystem::kPlanet) ? i : -1;
		}

		if (planet >= 0)
		{
			read.bodies[planet].cloudStrength = 250;
		}

		std::vector<unsigned char> const six = Bytes(read);
		StarSystem::Reading const back = StarSystem::Read(six.empty() ? 0 : six.data(), (int)six.size(), &again);
		bool same = back.read && planet >= 0 && again.count == read.count;

		for (int i = 0; same && i < read.count; i++)
		{
			same = SameBody(read.bodies[i], again.bodies[i]);
		}

		Check(same && again.bodies[0].kind == k3BlackHole && again.bodies[1].kind == k3BlackHole && again.bodies[planet].cloudStrength == 250
			&& StarSystem::SunOf(again) == 0, "two black holes written at layout 6 with a planet's cloud strength read back the same, the first the sun");
	}

	// A BLACK HOLE ROUND A BODY: a star at the middle, the hole going round it, refused (the hole made body 1 round the star 0)
	{
		StarSystem::System starFirst = GoodSystem();

		starFirst.bodies[0].closest = 0;
		starFirst.bodies[0].farthest = 0;
		starFirst.bodies[0].turn = 0;
		starFirst.bodies[0].realTurn = 0;
		starFirst.bodies[1].parent = 0;
		starFirst.bodies[1].closest = 30000;
		starFirst.bodies[1].farthest = 30000;

		std::vector<unsigned char> bytes = Layout3(starFirst, {});

		Put(bytes, Body3(1) + StarSystem::kKindAt, k3BlackHole);
		Put(bytes, Body3(1) + StarSystem::kHeatAt, 0);
		reading = ReadLayout3(bytes, &read);
		Check(!reading.read && std::string(reading.why) == kHoleRound, std::string("refused whole: a black hole going round a star (") + kHoleRound + ")");
	}

	// TWO PULSARS ARE READ (the second, the giant made one, turning 30 times a minute, its beams on). Asked 2026-12-14 07:02 (process-log.md
	// line 5391): "Pulsar, blackholes, stars are all the same right, just different shaders, there should be no rule preventing any of them
	// single or in pairs...". Until then the reader refused a second pulsar
	{
		std::vector<unsigned char> two = HoleRecord();

		Put(two, kGiant3 + StarSystem::kKindAt, k3Pulsar);
		Put(two, kGiant3 + StarSystem::kHeatAt, 4000);
		Put(two, kGiant3 + k3PulseTurnsAt, 30);
		Put(two, kGiant3 + k3AirKindAt, 0);
		Put(two, kGiant3 + k3AirTintAt, 0);
		reading = ReadLayout3(two, &read);

		int pulsars = 0;

		for (int which = 0; which < read.count; which++)
		{
			pulsars += (read.bodies[which].used && read.bodies[which].kind == StarSystem::kPulsar) ? 1 : 0;
		}

		Check(reading.read && pulsars == 2, "two pulsars (the giant made the second, 30 turns a minute): read, both kept as pulsars");
	}

	// READ: the limits themselves, a planet round the hole, the most airs and tint
	{
		std::vector<unsigned char> edges = HoleRecord();

		Put(edges, Body3(1) + k3PulseTurnsAt, 120);
		Put(edges, Body3(1) + k3BeamsAt, 0);
		Put(edges, kMoon3 + k3AirKindAt, 37);
		Put(edges, kMoon3 + k3AirTintAt, 0x00FFFFFF);
		reading = ReadLayout3(edges, &read);
		Check(reading.read, "a pulsar of 120 turns with its beams off, and a moon of the 37th air with the tint 0xFFFFFF: read");

		Put(edges, Body3(1) + k3PulseTurnsAt, 1);
		reading = ReadLayout3(edges, &read);
		Check(reading.read, "a pulsar of 1 turn a minute: read");

		std::vector<unsigned char> round = HoleRecord();

		Put(round, kGiant3 + StarSystem::kParentAt, 0);
		reading = ReadLayout3(round, &read);
		Check(reading.read && read.bodies[2].parent == 0, "a planet going round the black hole, its sun, is read");
	}
}

// THE UPDATER (StarSystem::Update; 2026-12-08, asked that day: "We just update the chunks if possible/clear them if outdated"): an older record in, layout 3
// out, or nothing with its words. Every old record here starts as the good system's layout-2 bytes
static std::vector<unsigned char> Layout2Good()
{
	std::vector<unsigned char> const three = Bytes(GoodSystem());
	std::vector<unsigned char> two((size_t)(StarSystem::kHeaderBytes + 4 * 132), 0);

	memcpy(two.data(), three.data(), (size_t)StarSystem::kHeaderBytes);

	for (int which = 0; which < 4; which++)
	{
		memcpy(two.data() + StarSystem::kHeaderBytes + which * 132, three.data() + BodyAt(which), 132);
	}

	Put(two, 0, 2);
	Put(two, StarSystem::kBodyBytesAt, 132);
	return two;
}

// A LONE PULSAR AS THE SUN (asked 2026-12-14: "You pick the initial sun and pick pulsar, blackhole, red giant, etc"): a system whose only
// star is a pulsar is read, and the pulsar is its sun (SunOf). Beside a star, the star stays the sun; beside a black hole, the hole does
static void TestTheLonePulsar()
{
	StarSystem::System lone;

	memset(&lone, 0, sizeof(lone));
	Name(lone.name, "A LONE PULSAR");
	lone.systemVersion = 3;
	lone.count = 2;
	lone.standsOn = 1;
	lone.pace = 1000;
	lone.bodies[0] = MakeBody(StarSystem::kPulsar, "THE PULSAR", -1, 20, 200, 220, 255, 0, 0, 0, 0, 0, 0, 0);
	lone.bodies[0].heat = 100000;
	lone.bodies[0].pulseTurns = 30;
	lone.bodies[0].beams = 1;
	lone.bodies[1] = MakeBody(StarSystem::kPlanet, "THE WORLD", -1, 12742, 120, 130, 140, 180000, 910300, 990, 9000, 0, 0, 0);

	std::vector<unsigned char> const bytes = Bytes(lone);
	StarSystem::System read;
	StarSystem::Reading const reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &read);

	Check(reading.read && SameSystem(read, lone), std::string("a pulsar alone at the middle, a planet round it: read (") + reading.why + ")");
	Check(StarSystem::SunOf(lone) == 0, "the lone pulsar is the system's sun");

	StarSystem::System withStar = GoodSystem();

	withStar.bodies[1].kind = StarSystem::kPulsar;
	withStar.bodies[1].pulseTurns = 45;
	withStar.bodies[1].beams = 1;
	Check(Readable(withStar) && StarSystem::SunOf(withStar) == 0, "a pulsar beside a star: the star stays the sun");
}

static void TestTheUpdater()
{
	printf("THE UPDATER: older layouts made layout 3, hostile ones refused, and the black hole folded\n");

	struct Row
	{
		const char *reason;
		std::function<void(std::vector<unsigned char> &)> make;
		const char *why;
		int room;   // 0: room enough
	};

	char const *const kHeaderWords = "its header says a length this AvPx can't read (under 88 bytes, or over 1024)";
	char const *const kBodyWords = "it says a body's length this AvPx can't read (under its layout's, 100 bytes for layout 1, 132 for layout 2, 148 for layout 3, 152 for layout 4 and 160 for layout 5, or over 1024)";
	char const *const kCountWords = "it has no bodies, or more than 16";

	std::vector<Row> const rows =
	{
		{ "3 bytes", [](std::vector<unsigned char> &b) { b.resize(3); }, "too short to hold its version", 0 },
		{ "a breaking number of 1", [](std::vector<unsigned char> &b) { Put(b, 0, 0x00010002); }, "its breaking number is not 0", 0 },
		{ "a layout of 0", [](std::vector<unsigned char> &b) { Put(b, 0, 0); }, "its layout is 0", 0 },
		{ "a layout of 6 (nothing to update)", [](std::vector<unsigned char> &b) { Put(b, 0, 6); }, "it is this layout or a later one already: nothing to update", 0 },
		{ "87 bytes", [](std::vector<unsigned char> &b) { b.resize(87); }, "too short to hold its header", 0 },
		{ "a header of 87", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, 87); }, kHeaderWords, 0 },
		{ "a header of 1025", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, 1025); }, kHeaderWords, 0 },
		{ "a layout-2 body of 131", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 131); }, kBodyWords, 0 },
		{ "a layout-1 body of 99", [](std::vector<unsigned char> &b) { Put(b, 0, 1); Put(b, StarSystem::kBodyBytesAt, 99); }, kBodyWords, 0 },
		{ "a body of 1025", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 1025); }, kBodyWords, 0 },
		{ "a body of the least number there is", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, INT_MIN); }, kBodyWords, 0 },
		{ "no bodies", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kCountAt, 0); }, kCountWords, 0 },
		{ "17 bodies", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kCountAt, 17); }, kCountWords, 0 },
		{ "its last body cut short by a byte", [](std::vector<unsigned char> &b) { b.resize(b.size() - 1); }, "its bodies run past its end", 0 },
		{ "a body count that runs past the end in 64 bits", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, 1024); Put(b, StarSystem::kBodyBytesAt, 1024); Put(b, StarSystem::kCountAt, 16); },
		  "its bodies run past its end", 0 },
		{ "room for one byte less than it needs", [](std::vector<unsigned char> &b) { (void)b; }, "there is no room to write it", StarSystem::BytesWithNoRing(4) - 1 },
	};

	for (Row const &row : rows)
	{
		std::vector<unsigned char> old = Layout2Good();
		std::vector<unsigned char> out((size_t)StarSystem::BytesWithNoRing(StarSystem::kMostBodies), 0xAB);

		row.make(old);

		int const room = row.room > 0 ? row.room : (int)out.size();
		StarSystem::Updating const updating = StarSystem::Update(old.data(), (int)old.size(), out.data(), room);
		bool untouched = true;

		for (unsigned char const c : out)
		{
			untouched = untouched && c == 0xAB;
		}

		Check(!updating.done && std::string(updating.why) == row.why && updating.bytes == 0 && untouched,
		      std::string("the updater refuses ") + row.reason + ", writing nothing (" + row.why + ")");
	}

	// an updated record is the reader's to judge: a layout-2 record with a colour of 256 is updated (its numbers copied), then refused by Read
	{
		std::vector<unsigned char> old = Layout2Good();
		std::vector<unsigned char> out((size_t)StarSystem::BytesWithNoRing(4));
		StarSystem::System read;

		Put(old, StarSystem::kHeaderBytes + 2 * 132 + StarSystem::kRedAt, 256);

		StarSystem::Updating const updating = StarSystem::Update(old.data(), (int)old.size(), out.data(), (int)out.size());
		StarSystem::Reading const reading = StarSystem::Read(out.data(), updating.bytes, &read);

		Check(updating.done && !reading.read && std::string(reading.why) == "a body's colour is not 0 to 255",
		      "an old record's numbers are copied, never judged by the updater: a colour of 256 is the reader's to refuse");
	}

	// THE FOLD (StarSystem::FoldTheHole): the level's own sun record's black hole made the system's sun body
	{
		StarSystem::System folded = GoodSystem();
		char const *const why = StarSystem::FoldTheHole(&folded);
		std::vector<unsigned char> const bytes = Bytes(folded);
		StarSystem::System read;
		StarSystem::Reading const reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &read);

		Check(std::string(why).empty() && folded.bodies[0].kind == StarSystem::kBlackHole && folded.bodies[0].heat == 0 && folded.bodies[1].kind == StarSystem::kStar,
		      "the good system's sun (its first, brighter star) folded into a black hole, heat 0; its other star kept");
		Check(reading.read && StarSystem::SunOf(read) == 0, "and the folded system is read, the black hole its sun");

		// an old map as the game takes it: a layout-2 record updated, read, folded, written and read again
		std::vector<unsigned char> const old = Layout2Good();
		std::vector<unsigned char> out((size_t)StarSystem::BytesWithNoRing(4));
		StarSystem::Updating const updating = StarSystem::Update(old.data(), (int)old.size(), out.data(), (int)out.size());
		StarSystem::System taken, again;
		StarSystem::Reading const takenRead = StarSystem::Read(out.data(), updating.bytes, &taken);
		char const *const foldWhy = StarSystem::FoldTheHole(&taken);
		std::vector<unsigned char> const rewritten = Bytes(taken);
		StarSystem::Reading const againRead = StarSystem::Read(rewritten.data(), (int)rewritten.size(), &again);

		Check(updating.done && takenRead.read && std::string(foldWhy).empty() && againRead.read && again.bodies[0].kind == StarSystem::kBlackHole,
		      "an old map with the sun record's black hole: updated, folded, and read as layout 3 with its sun a black hole");

		// two stars as bright as each other: standing still together at the middle, the same size and heat
		StarSystem::System twins = GoodSystem();

		for (int which = 0; which < 2; which++)
		{
			twins.bodies[which].closest = 0;
			twins.bodies[which].farthest = 0;
			twins.bodies[which].turn = 0;
			twins.bodies[which].realTurn = 0;
			twins.bodies[which].sizeKm = 1500000;
			twins.bodies[which].heat = 5800;
		}

		StarSystem::System const twinsBefore = twins;
		char const *const twinsWhy = StarSystem::FoldTheHole(&twins);

		Check(std::string(twinsWhy) == "two stars are as bright as each other: which one is the black hole isn't clear" && SameSystem(twins, twinsBefore),
		      "two stars as bright as each other: can't fold, the system unchanged (it is cleared, its own words said)");

		// the sun going round a body: the second star, made the brightest, goes round the first
		StarSystem::System roundOne = GoodSystem();

		roundOne.bodies[0].closest = 0;
		roundOne.bodies[0].farthest = 0;
		roundOne.bodies[0].turn = 0;
		roundOne.bodies[0].realTurn = 0;
		roundOne.bodies[1].parent = 0;
		roundOne.bodies[1].closest = 30000;
		roundOne.bodies[1].farthest = 30000;
		roundOne.bodies[1].heat = 40000;

		StarSystem::System const roundBefore = roundOne;
		char const *const roundWhy = StarSystem::FoldTheHole(&roundOne);

		Check(std::string(roundWhy) == "its sun goes round another body, and a black hole goes round the middle" && SameSystem(roundOne, roundBefore),
		      "a sun going round another star: can't fold, the system unchanged");

		// no star at all
		StarSystem::System none = GoodSystem();

		none.bodies[0].kind = StarSystem::kPlanet;
		none.bodies[0].heat = 0;
		none.bodies[1].kind = StarSystem::kPlanet;
		none.bodies[1].heat = 0;

		Check(std::string(StarSystem::FoldTheHole(&none)) == "the system has no star to be its black hole", "no star: can't fold");

		// a layout-3 system whose sun is a black hole already, its other star a pulsar (no ordinary star at all): nothing to fold, never "can't"
		// (found 2026-12-08 by the Sky Map scene on a layout-3 map whose sun record still said BLACK HOLE: the whole system had been cleared)
		std::vector<unsigned char> const holeBytes = HoleRecord();
		StarSystem::System already;
		StarSystem::Reading const alreadyRead = ReadLayout3(holeBytes, &already);
		StarSystem::System const alreadyBefore = already;

		Check(alreadyRead.read && std::string(StarSystem::FoldTheHole(&already)).empty() && SameSystem(already, alreadyBefore),
		      "a system whose sun is a black hole already: nothing to fold, the system unchanged");
	}
}

// TIDAL LOCK (layout 4, 2026-12-14): a planet or a moon that always shows its parent the same face. Asked: "We need to add "geosynchronous"
// flag to planets and moons meaning they always face their parent (star or planet)", then named "Tidal lock yeah"; its axis tilt kept, so its
// parent nods north and south by it over each turn (picked: "Keep tilt, it nods"). Tried: a locked body written in layout 4 (152-byte bodies,
// the lock at byte 148) and read back; a layout-3 record updated to layout 4 with every lock 0 and every other number as it was, and refused
// by the reader until it is; locks of 2 and -1, a lock on a star and one on a
// planet standing still, refused with their words. THE SUMS: from 0/0 on a locked moon (on an
// ellipse, so a day as long as its turn alone would rock it east and west), its parent stays on longitude 0 and on the picture's middle column
// at every one of 73 clocks round a turn; with an axis tilt of 23.44 it still stays on longitude 0 and nods to 23.44 north and south; a
// locked planet going round the middle of two stars faces that middle; and the same moon not locked, its day as long as its turn, turns by
// its day as before (its parent rocks east and west)

// The same record in layout 3: version 3 and 148-byte bodies, each body's first 148 bytes
static std::vector<unsigned char> AsLayout3(const std::vector<unsigned char> &bytes)
{
	int const header = StarSystem::NumberAt(bytes.data(), StarSystem::kHeaderBytesAt);
	int const bodyBytes = StarSystem::NumberAt(bytes.data(), StarSystem::kBodyBytesAt);
	int const count = StarSystem::NumberAt(bytes.data(), StarSystem::kCountAt);
	std::vector<unsigned char> out(bytes.begin(), bytes.begin() + header);

	for (int which = 0; which < count; which++)
	{
		auto const from = bytes.begin() + header + which * bodyBytes;

		out.insert(out.end(), from, from + 148);
	}

	Put(out, 0, 3);
	Put(out, StarSystem::kBodyBytesAt, 148);
	return out;
}

// Where a body's parent stands in its own sky, from 0/0 on it, over one of its turns: the longitude and latitude the parent is at, and how
// far east of the picture's middle column it is, each the least and the most of 73 clocks
struct Facing
{
	double lonLeast = 1e9, lonMost = -1e9, latLeast = 1e9, latMost = -1e9, picLeast = 1e9, picMost = -1e9;
	double firstLon = 0.0;
	double swing = 0.0;   // the most the parent's longitude moves from where it was at the first clock, east or west
};

static Facing FacingOver(const StarSystem::System &system, int body)
{
	static StarSystem::System own;
	Facing facing;
	double const degree = 180.0 / 3.14159265358979;

	own = system;
	own.standsOn = body;
	own.latitude = 0;
	own.longitude = 0;

	StarSystem::Body const &one = own.bodies[body];
	int64_t const whole = (int64_t)one.turn * (int64_t)own.pace;

	for (int step = 0; step <= 72; step++)
	{
		int64_t const clock = whole * step / 72;
		StarSystem::Way places[StarSystem::kMostBodies];

		StarSystem::PlacesAt(own, clock, places);

		StarSystem::Ground const ground = StarSystem::GroundAt(own, clock, places);
		StarSystem::Way const parent = (one.parent >= 0) ? places[one.parent] : StarSystem::Way{ 0.0, 0.0, 0.0 };
		StarSystem::Way const way = StarSystem::Minus(parent, places[body]);
		double const length = sqrt(StarSystem::DotOf(way, way));
		double const lon = atan2(StarSystem::DotOf(way, ground.east), StarSystem::DotOf(way, ground.up)) * degree;
		double const lat = asin(StarSystem::DotOf(way, ground.north) / length) * degree;

		// the spin axis as the game's sky list builds it (BodiesInTheSky), and the picture's middle column round it
		StarSystem::Way along, quarter, square, middle, east;

		StarSystem::CircleWays(one, &along, &quarter, &square);

		double const lean = (double)one.axisTilt / 100.0 * StarSystem::kDegree;
		StarSystem::Way const spin = StarSystem::Minus(StarSystem::Times(square, cos(lean)), StarSystem::Times(quarter, sin(lean)));
		double const pic = StarSystem::WrapWaysOf(own, clock, body, spin, &middle, &east)
			? atan2(StarSystem::DotOf(way, east), StarSystem::DotOf(way, middle)) * degree : 1e6;

		double moved = lon - ((step == 0) ? lon : facing.firstLon);

		moved = (moved > 180.0) ? moved - 360.0 : (moved < -180.0) ? moved + 360.0 : moved;
		facing.firstLon = (step == 0) ? lon : facing.firstLon;
		facing.swing = std::max(facing.swing, fabs(moved));
		facing.lonLeast = std::min(facing.lonLeast, lon);
		facing.lonMost = std::max(facing.lonMost, lon);
		facing.latLeast = std::min(facing.latLeast, lat);
		facing.latMost = std::max(facing.latMost, lat);
		facing.picLeast = std::min(facing.picLeast, pic);
		facing.picMost = std::max(facing.picMost, pic);
	}

	return facing;
}

static std::string Said(const Facing &f)
{
	char text[240];

	snprintf(text, sizeof(text), "longitude %.3f to %.3f (moving %.3f), latitude %.3f to %.3f, east of the picture's middle %.3f to %.3f", f.lonLeast,
	         f.lonMost, f.swing, f.latLeast, f.latMost, f.picLeast, f.picMost);
	return text;
}

// THE CLOUD STRENGTH (layout 6, 2026-12-14; asked, relayed: "let's have a editable cloud strenght too if people want to make it stronger even
// at night"): a planet's or a moon's, 0 to 1,000 hundredths, at byte 160 of a 164-byte body. Tried: written and read back; hostile strengths each
// refused with their words; a layout-5 record updated to layout 6, its planet and moon at kCloudsAsNow, its stars at 0, and every number it
// had kept, its magnetic field as saved too (an updater that gave it the field a body starts with would turn a field off by hand back on)
static void TestCloudStrength()
{
	printf("THE CLOUD STRENGTH\n");

	int const moon = 3, giant = 2;
	int const header = StarSystem::kHeaderBytes;

	Check(StarSystem::kCloudStrengthAt == 160 && StarSystem::kBodyBytes == 164 && StarSystem::kLayout5BodyBytes == 160, "layout 6: the strength at byte 160, bodies of 164");
	Check(StarSystem::CloudsWhenNotSaid(StarSystem::kPlanet) == 100 && StarSystem::CloudsWhenNotSaid(StarSystem::kMoon) == 100
	      && StarSystem::CloudsWhenNotSaid(StarSystem::kStar) == 0 && StarSystem::CloudsWhenNotSaid(StarSystem::kBlackHole) == 0
	      && StarSystem::CloudsWhenNotSaid(StarSystem::kPulsar) == 0, "a planet and a moon start at 100 (as before), every other kind at 0");

	// ---- written and read back
	StarSystem::System strong = GoodSystem();

	strong.bodies[moon].cloudStrength = 1000;
	strong.bodies[giant].cloudStrength = 0;

	std::vector<unsigned char> const bytes = Bytes(strong);
	StarSystem::System read;
	StarSystem::Reading const reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &read);

	Check(bytes.size() == 744 && StarSystem::NumberAt(bytes.data(), header + moon * 164 + 160) == 1000
	      && StarSystem::NumberAt(bytes.data(), header + giant * 164 + 160) == 0, "the moon's 1,000 and the giant's 0 at their byte 160");
	Check(reading.read && read.bodies[moon].cloudStrength == 1000 && read.bodies[giant].cloudStrength == 0 && SameSystem(read, strong),
	      "and read back as written");

	// ---- hostile strengths: each refused, with its words
	struct Bad
	{
		int body;
		int32_t strength;
		const char *what;
	};

	Bad const bads[] = { { moon, 1001, "a strength of 1,001" }, { moon, -1, "a strength of -1" }, { moon, INT32_MIN, "the least number" },
	                     { 0, 1, "a strength on a star" } };

	for (Bad const &bad : bads)
	{
		std::vector<unsigned char> hostile = Bytes(GoodSystem());
		StarSystem::System hostileRead;

		if (hostile.size() == 744)
		{
			Put(hostile, header + bad.body * 164 + 160, bad.strength);
		}

		StarSystem::Reading const hostileReading = StarSystem::Read(hostile.data(), (int)hostile.size(), &hostileRead);

		Check(!hostileReading.read && std::string(hostileReading.why).find("cloud strength") != std::string::npos && NothingKept(hostileRead),
		      std::string(bad.what) + ": the record left out, saying why (" + (hostileReading.why ? hostileReading.why : "") + ")");
	}

	// ---- a layout-5 record: its moon's field turned OFF by hand, its giant's on at 3,000
	StarSystem::System saved = GoodSystem();

	saved.bodies[moon].field = 0;
	saved.bodies[moon].fieldStrength = 250;
	saved.bodies[moon].airKind = 1;   // an air and a day: the field a body starts with would be on
	saved.bodies[giant].field = 1;
	saved.bodies[giant].fieldStrength = 3000;

	std::vector<unsigned char> const six = Bytes(saved);
	std::vector<unsigned char> five(six.begin(), six.begin() + header);

	for (int which = 0; which < saved.count && six.size() == 744; which++)
	{
		auto const from = six.begin() + header + which * 164;

		five.insert(five.end(), from, from + 160);
	}

	Put(five, 0, 5);
	Put(five, StarSystem::kBodyBytesAt, 160);

	std::vector<unsigned char> made((size_t)StarSystem::BytesWithNoRing(StarSystem::kMostBodies));
	StarSystem::Updating const updating = StarSystem::Update(five.data(), (int)five.size(), made.data(), (int)made.size());
	StarSystem::System updated;
	StarSystem::Reading const updatedReading = updating.done ? StarSystem::Read(made.data(), updating.bytes, &updated) : StarSystem::Reading{ false, "", 0 };
	StarSystem::System notUpdated;
	StarSystem::Reading const fiveReading = StarSystem::Read(five.data(), (int)five.size(), &notUpdated);

	Check(updating.done && updating.fromLayout == 5 && updating.bytes == 744 && StarSystem::NumberAt(made.data(), 0) == 6,
	      std::string("a layout-5 record is updated to layout 6 (") + (updating.why ? updating.why : "") + ")");
	Check(updatedReading.read && SameSystem(updated, saved), "every number as it was, the planet's and the moon's strength 100, the stars' 0");
	Check(updatedReading.read && updated.bodies[moon].field == 0 && updated.bodies[moon].fieldStrength == 250 && updated.bodies[giant].fieldStrength == 3000,
	      "its fields as saved: the moon's still off (250 kept), the giant's 3,000");
	Check(!fiveReading.read && std::string(fiveReading.why).find("updated first") != std::string::npos,
	      std::string("the reader leaves a layout-5 record to be updated first (") + (fiveReading.why ? fiveReading.why : "") + ")");
}

static void TestTidalLock()
{
	int const moon = 3, giant = 2;
	double const near = 0.01;   // degrees

	// ---- the record
	StarSystem::System locked = GoodSystem();

	locked.bodies[moon].tidalLock = 1;

	std::vector<unsigned char> const bytes = Bytes(locked);
	int const header = StarSystem::kHeaderBytes;
	StarSystem::System read;
	StarSystem::Reading const reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &read);

	Check(bytes.size() == 744 && StarSystem::NumberAt(bytes.data(), 0) == 6 && StarSystem::NumberAt(bytes.data(), StarSystem::kBodyBytesAt) == 164,
	      "a locked moon is written in layout 6: 88 + 4 x 164 = 744 bytes (it is " + std::to_string(bytes.size()) + ")");
	Check(bytes.size() == 744 && StarSystem::NumberAt(bytes.data(), header + moon * 164 + 148) == 1
	      && StarSystem::NumberAt(bytes.data(), header + giant * 164 + 148) == 0, "its lock is 1 at its byte 148, the giant's 0");
	Check(reading.read && read.bodies[moon].tidalLock == 1 && read.bodies[giant].tidalLock == 0 && SameSystem(read, locked),
	      "and it is read back as written, the lock with it");

	// ---- a layout-3 record
	std::vector<unsigned char> const three = AsLayout3(Bytes(GoodSystem()));
	std::vector<unsigned char> made((size_t)StarSystem::BytesWithNoRing(StarSystem::kMostBodies));
	StarSystem::Updating const updating = StarSystem::Update(three.data(), (int)three.size(), made.data(), (int)made.size());
	StarSystem::System updated;
	StarSystem::Reading const updatedReading = updating.done ? StarSystem::Read(made.data(), updating.bytes, &updated) : StarSystem::Reading{ false, "", 0 };
	StarSystem::System notUpdated;
	StarSystem::Reading const threeReading = StarSystem::Read(three.data(), (int)three.size(), &notUpdated);

	Check(updating.done && updating.fromLayout == 3 && updating.bytes == 744 && StarSystem::NumberAt(made.data(), 0) == 6,
	      std::string("a layout-3 record is updated to layout 6 (") + (updating.why ? updating.why : "") + ")");
	Check(updatedReading.read && SameSystem(updated, GoodSystem()), "every lock 0 and every other number as it was");
	Check(!threeReading.read && std::string(threeReading.why).find("updated first") != std::string::npos,
	      std::string("the reader leaves a layout-3 record to be updated first (") + (threeReading.why ? threeReading.why : "") + ")");

	// ---- hostile locks: each refused, with its words
	struct Bad
	{
		int body;
		int32_t lock;
		const char *what;
	};

	Bad const bads[] = { { moon, 2, "a lock of 2" }, { moon, -1, "a lock of -1" }, { 0, 1, "a lock on a star" } };

	for (Bad const &bad : bads)
	{
		std::vector<unsigned char> hostile = Bytes(GoodSystem());
		StarSystem::System hostileRead;

		if (hostile.size() == 744)
		{
			Put(hostile, header + bad.body * 164 + 148, bad.lock);
		}

		StarSystem::Reading const hostileReading = StarSystem::Read(hostile.data(), (int)hostile.size(), &hostileRead);

		Check(!hostileReading.read && std::string(hostileReading.why).find("tidal lock") != std::string::npos && NothingKept(hostileRead),
		      std::string(bad.what) + ": the record left out, saying why (" + (hostileReading.why ? hostileReading.why : "") + ")");
	}

	// a lock on a planet standing still at the middle (no closest point, no turn): it goes round nothing it could face
	{
		std::vector<unsigned char> still = Bytes(GoodSystem());
		StarSystem::System stillRead;

		if (still.size() == 744)
		{
			for (int at : { StarSystem::kClosestAt, StarSystem::kFarthestAt, StarSystem::kTurnAt, StarSystem::kRealTurnAt })
			{
				Put(still, header + giant * 164 + at, 0);
			}

			Put(still, header + giant * 164 + 148, 1);
		}

		StarSystem::Reading const stillReading = StarSystem::Read(still.data(), (int)still.size(), &stillRead);

		Check(!stillReading.read && std::string(stillReading.why).find("tidal lock") != std::string::npos && NothingKept(stillRead),
		      std::string("a lock on a planet standing still: the record left out, saying why (") + (stillReading.why ? stillReading.why : "") + ")");
	}

	// ---- the sums
	Facing const lockedMoon = FacingOver(locked, moon);

	Check(fabs(lockedMoon.lonLeast) < near && fabs(lockedMoon.lonMost) < near && fabs(lockedMoon.latLeast) < near && fabs(lockedMoon.latMost) < near,
	      "a locked moon on an ellipse: from 0/0 its parent stays overhead all its turn (" + Said(lockedMoon) + ")");
	Check(fabs(lockedMoon.picLeast) < near && fabs(lockedMoon.picMost) < near, "and on its picture's middle column");

	StarSystem::System nodding = locked;

	nodding.bodies[moon].axisTilt = 2344;

	Facing const noddingMoon = FacingOver(nodding, moon);

	Check(fabs(noddingMoon.lonLeast) < near && fabs(noddingMoon.lonMost) < near && fabs(noddingMoon.picLeast) < near && fabs(noddingMoon.picMost) < near,
	      "with an axis tilt of 23.44 its parent stays on longitude 0 and on the picture's middle (" + Said(noddingMoon) + ")");
	Check(noddingMoon.latMost > 23.3 && noddingMoon.latMost < 23.44 + near && noddingMoon.latLeast < -23.3 && noddingMoon.latLeast > -23.44 - near,
	      "and nods to 23.44 north and south over the turn");

	StarSystem::System lockedGiant = GoodSystem();

	lockedGiant.bodies[giant].tidalLock = 1;

	Facing const giantFacing = FacingOver(lockedGiant, giant);

	Check(fabs(giantFacing.lonLeast) < near && fabs(giantFacing.lonMost) < near && fabs(giantFacing.picLeast) < near && fabs(giantFacing.picMost) < near,
	      "a locked planet round the middle of two stars faces that middle (" + Said(giantFacing) + ")");

	Facing const freeMoon = FacingOver(GoodSystem(), moon);

	Check(freeMoon.swing > 1.0 && freeMoon.swing < 20.0, "the same moon not locked, its day as long as its turn, turns by its day as before: its parent "
	      "rocks east and west (" + Said(freeMoon) + ")");
}

// LAYOUT 7, A PLANET'S RING (2026-12-30). A system with no ring is written byte for byte as layout 6; one with a ring in layout 7 and read back as written; the
// ring taken off again gives layout 6's bytes; a reader of layout 6 steps over the ring; every number out of its range is refused with its words, and a ring on
// a body that wears none; a sound ring on a moon is read. The way square to the ring leans from the axis by its tilt, toward the way asked for
static StarSystem::Ring GoodRing()
{
	StarSystem::Ring ring = {};

	memcpy(ring.material, "a-material", 10);
	ring.inner = 1400;
	ring.outer = 2400;
	ring.tilt = 1250;
	ring.tiltWay = 27000;
	ring.colour = 0xFFEEDD;
	ring.brightness = 120;
	ring.density = 90;
	ring.shown = 3;
	ring.gapWidth = 150;
	ring.ringlets = 45;
	ring.seed = 65535;
	ring.count = 3;
	ring.bands[0] = { 0, 200, 0x102030, false };
	ring.bands[1] = { 4000, 5, 0x405060, true };
	ring.bands[2] = { 9999, 255, 0xFFFFFF, false };
	return ring;
}

static void TestTheRing()
{
	printf("A PLANET'S RING\n");

	int const star = 0, giant = 2, moon = 3;
	int const each = StarSystem::kRingBodyBytes;
	int const header = StarSystem::kHeaderBytes;
	std::vector<unsigned char> const without = Bytes(GoodSystem());
	StarSystem::System ringed = GoodSystem();

	ringed.bodies[giant].ring = GoodRing();

	std::vector<unsigned char> const bytes = Bytes(ringed);
	StarSystem::System read;
	StarSystem::Reading reading = StarSystem::Read(bytes.data(), (int)bytes.size(), &read);

	Check(each == 436 && StarSystem::kRingMaterialAt == StarSystem::kBodyBytes && StarSystem::kMostBytes == 88 + 16 * 436, "a body with room for a ring is 436 bytes, its ring after layout 6's own");
	Check(without.size() == 744 && StarSystem::NumberAt(without.data(), 0) == 6, "a system with no ring is written as layout 6, 744 bytes");
	// the very bytes the writer made before rings were added (their FNV-1a sum, taken from that writer on this same system, 2026-12-30)
	unsigned long long sum = 14695981039346656037ull;

	for (unsigned char const byte : without)
	{
		sum = (sum ^ byte) * 1099511628211ull;
	}

	Check(sum == 0x7fa19c99131fa308ull, "and byte for byte as it was written before a planet could have a ring");
	Check(bytes.size() == (size_t)(header + 4 * each) && StarSystem::NumberAt(bytes.data(), 0) == 7 && StarSystem::NumberAt(bytes.data(), StarSystem::kBodyBytesAt) == each,
		"one with a ring as layout 7");
	Check(reading.read && SameSystem(read, ringed), std::string("and read back as written, the ring with it (") + reading.why + ")");

	std::vector<unsigned char> small(bytes.size() - 1);

	Check(StarSystem::Write(ringed, small.data(), (int)small.size()) == 0, "room for one byte less than it needs: nothing written");
	ringed.bodies[giant].ring = StarSystem::Ring{};
	Check(Bytes(ringed) == without, "the ring taken off: the bytes of layout 6 again");
	Check(!bytes.empty() && StarSystem::Update(bytes.data(), (int)bytes.size(), small.data(), (int)small.size()).done == false, "a layout-7 record is not updated");

	// as a reader of layout 6 takes it: a later layout with longer bodies, whose own numbers are the same
	std::vector<unsigned char> asSix = bytes;

	Put(asSix, 0, 6);
	reading = StarSystem::Read(asSix.data(), (int)asSix.size(), &read);
	Check(reading.read && SameSystem(read, GoodSystem()), "by layout 6's rules the same bytes are read, with no ring");

	StarSystem::System moonRinged = GoodSystem();

	moonRinged.bodies[moon].ring = GoodRing();
	std::vector<unsigned char> const moonBytes = Bytes(moonRinged);
	reading = StarSystem::Read(moonBytes.data(), (int)moonBytes.size(), &read);
	Check(reading.read && SameSystem(read, moonRinged), "a sound ring on a moon is read and kept");

	struct Bad
	{
		int body, at;
		int32_t number;
		const char *what;
	};
	int const table = StarSystem::kRingTableAt;
	Bad const bads[] =
	{
		{ giant, StarSystem::kRingMaterialAt, 0, "no material" }, { giant, StarSystem::kRingMaterialAt, 0x2F2E2E, "a material that climbs out of a folder" },
		{ giant, StarSystem::kRingInnerAt, 1000, "an inner edge on the planet" }, { giant, StarSystem::kRingInnerAt, 2400, "an inner edge at the outer" },
		{ giant, StarSystem::kRingInnerAt, INT32_MAX, "the greatest inner edge there is" }, { giant, StarSystem::kRingOuterAt, 20001, "an outer edge past 20 radii" },
		{ giant, StarSystem::kRingTiltAt, -1, "a lean under 0" }, { giant, StarSystem::kRingTiltAt, 9001, "a lean over 90 degrees" },
		{ giant, StarSystem::kRingTiltWayAt, 36000, "a way of 360 degrees" }, { giant, StarSystem::kRingColourAt, 0x01000000, "a colour over 24 bits" },
		{ giant, StarSystem::kRingBrightnessAt, 401, "a brightness of 401" }, { giant, StarSystem::kRingDensityAt, 201, "a density of 201" },
		{ giant, StarSystem::kRingShownAt, 0, "no bands to show" }, { giant, StarSystem::kRingShownAt, 9, "9 bands to show" },
		{ giant, StarSystem::kRingGapWidthAt, 401, "a gap width of 401" }, { giant, StarSystem::kRingRingletsAt, 101, "ringlets of 101" },
		{ giant, StarSystem::kRingSeedAt, 65536, "a seed of 65,536" }, { giant, StarSystem::kRingSeedAt, -1, "a seed of -1" },
		{ giant, StarSystem::kRingCountAt, 0, "a table of none, its numbers there" }, { giant, StarSystem::kRingCountAt, 17, "a table of 17" },
		{ giant, StarSystem::kRingCountAt, INT32_MIN, "a table of the least number there is" }, { giant, StarSystem::kRingCountAt, 2, "a table with numbers past its end" },
		{ giant, table, 1, "a first band past the inner edge" }, { giant, table + 12, 0, "a band that starts where the one before it does" },
		{ giant, table + 24, 10000, "a band that starts at the outer edge" }, { giant, table + 4, 256, "a band's density of 256" },
		{ giant, table + 8, 0x02000000, "a colour neither a band's nor a gap's" }, { giant, table + 8, -1, "a colour under 0" },
		{ star, StarSystem::kRingSeedAt, 1, "a star with a ring's number" },
	};

	for (Bad const &bad : bads)
	{
		std::vector<unsigned char> hostile = bytes;

		Put(hostile, header + bad.body * each + bad.at, bad.number);
		reading = StarSystem::Read(hostile.data(), (int)hostile.size(), &read);
		Check(!reading.read && std::string(reading.why).find("ring") != std::string::npos && NothingKept(read), std::string(bad.what) + ": the record left out, saying why (" + reading.why + ")");
	}

	// how many bands and gaps a table may hold
	StarSystem::System table9 = GoodSystem();
	StarSystem::Ring &many = table9.bodies[giant].ring;

	many = GoodRing();
	many.count = 9;

	for (int i = 0; i < 9; i++)
	{
		many.bands[i] = { i * 1000, 100, 0x808080, false };
	}

	Check(StarSystem::RingProblem(StarSystem::kPlanet, many) != nullptr, "a table of 9 bands is refused: 8 at most, gaps not counted");
	many.bands[4].gap = true;
	Check(StarSystem::RingProblem(StarSystem::kPlanet, many) == nullptr, "8 bands and a gap are good");

	for (StarSystem::RingBand &band : many.bands)
	{
		band.gap = band.density != 0;
	}

	Check(StarSystem::RingProblem(StarSystem::kPlanet, many) != nullptr, "a table of gaps alone is refused");

	std::vector<unsigned char> shortBodies = without;

	Put(shortBodies, 0, 7);
	reading = StarSystem::Read(shortBodies.data(), (int)shortBodies.size(), &read);
	Check(!reading.read && std::string(reading.why).find("too short to hold one") != std::string::npos, "layout 7 with bodies too short for a ring is left out");

	// every length cut short: nothing is read past the end, and nothing kept
	bool cut = true;

	for (size_t length = 0; length < bytes.size(); length++)
	{
		std::vector<unsigned char> const part(bytes.begin(), bytes.begin() + (std::ptrdiff_t)length);

		cut = cut && !StarSystem::Read(part.data(), (int)part.size(), &read).read;
	}

	Check(cut, "cut short at every length: left out");

	// THE WAY SQUARE TO THE RING
	StarSystem::Body body = GoodSystem().bodies[giant];
	auto apart = [](StarSystem::Way a, StarSystem::Way b) { return StarSystem::Length(StarSystem::Minus(a, b)); };
	bool axis = true, square = true, mirror = true, steady = true, unit = true;

	body.ring = GoodRing();

	for (int way = 0; way < 36000; way += 1500)
	{
		body.ring.tiltWay = way;
		body.axisTilt = 2670;
		body.ring.tilt = 0;

		StarSystem::Way const spin = StarSystem::RingAxisOf(body);

		body.ring.tiltWay = 0;
		axis = axis && apart(spin, StarSystem::RingAxisOf(body)) < 1e-12;
		body.ring.tiltWay = way;
		body.ring.tilt = 9000;
		square = square && fabs(StarSystem::DotOf(spin, StarSystem::RingAxisOf(body))) < 1e-12;
		body.ring.tilt = 3000;

		StarSystem::Way const one = StarSystem::RingAxisOf(body);

		body.ring.tiltWay = (way + 18000) % 36000;

		StarSystem::Way const other = StarSystem::RingAxisOf(body);

		mirror = mirror && apart(StarSystem::Plus(one, other), StarSystem::Times(spin, 2.0 * cos(30.0 * StarSystem::kDegree))) < 1e-12;
		unit = unit && fabs(StarSystem::Length(one) - 1.0) < 1e-12;
		body.ring.tiltWay = way;
		body.axisTilt = -1;

		StarSystem::Way const under = StarSystem::RingAxisOf(body);

		body.axisTilt = 1;
		steady = steady && apart(under, StarSystem::RingAxisOf(body)) < 0.001;
	}

	Check(axis, "with no tilt it is the same way whatever way the ring leans");
	Check(square, "leaned 90 degrees it is square to the axis");
	Check(mirror, "two ways half a turn apart lean it alike on either side of the axis");
	Check(steady, "it doesn't jump as the axis's own tilt goes through 0");
	Check(unit, "it is one long");

	body.ring.tilt = 1000;
	body.ring.tiltWay = 0;
	body.axisTilt = 2000;

	StarSystem::Way const leaned = StarSystem::RingAxisOf(body);

	body.ring.tilt = 0;
	body.axisTilt = 3000;
	Check(apart(leaned, StarSystem::RingAxisOf(body)) < 1e-12, "leaned the way 0, a ring's 10 degrees add to the axis's 20");
}

int main()
{
	TestTheGoodRecord();
	TestPictureNames();
	TestHostileRecords();
	TestTheUnknownSteppedOver();
	TestRandomBytes();
	TestTheSums();
	TestMinusTilts();
	TestStarKinds();
	TestSunCovered();
	TestLayout3();
	TestTheUpdater();
	TestTidalLock();
	TestCloudStrength();
	TestTheRing();
	TestTheLonePulsar();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return (checksFailed == 0) ? 0 : 1;
}
