// star_system_test.cpp: tries the reader of 3dc/star_system.h, a level's star system (its record AVPXSYST), on hostile bytes (Tao 3).
// Written 2026-12-08 for the AvP port.
//
// Only the reader: it reads a level's file, so it is tried now. The sums that put the bodies on the sky are a proof to be looked at
// first, and are tried once they are kept.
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
// touches it), a body on an orbit that takes no time to go round it, a planet's or a moon's heat, a bad picture name, the map on a star,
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
	body.used = true;
	return body;
}

static void Picture(StarSystem::Body *body, const char *name)
{
	memset(body->picture, 0, sizeof(body->picture));
	memcpy(body->picture, name, strlen(name));
}

// THE GOOD SYSTEM: two stars half a turn apart round the middle (the second smaller and cooler), a giant round both on a slight ellipse
// with a picture, and a moon round the giant that the map stands on, on an ellipse of its own with a picture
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
	Picture(&system.bodies[2], "gas-giant");
	system.bodies[3].farthest = 1200;
	system.bodies[3].closestAngle = 27000;
	Picture(&system.bodies[3], "moon");
	return system;
}

static std::vector<unsigned char> Bytes(const StarSystem::System &system)
{
	std::vector<unsigned char> bytes((size_t)StarSystem::BytesFor(system.count));
	int const wrote = StarSystem::Write(system, bytes.data(), (int)bytes.size());

	bytes.resize((size_t)wrote);
	return bytes;
}

static bool SameBody(const StarSystem::Body &a, const StarSystem::Body &b)
{
	return a.kind == b.kind && memcmp(a.name, b.name, StarSystem::kNameBytes) == 0 && a.parent == b.parent && a.sizeKm == b.sizeKm && a.red == b.red
		&& a.green == b.green && a.blue == b.blue && a.closest == b.closest && a.farthest == b.farthest && a.turn == b.turn && a.day == b.day
		&& a.startAngle == b.startAngle && a.closestAngle == b.closestAngle && a.tilt == b.tilt && a.node == b.node && a.axisTilt == b.axisTilt
		&& a.heat == b.heat && memcmp(a.picture, b.picture, StarSystem::kPictureNameBytes) == 0 && a.used == b.used;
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

	Check(bytes.size() == 616, "four bodies are written in 88 + 4 x 132 = 616 bytes");
	Check(StarSystem::NumberAt(bytes.data(), 0) == 2, "its version is layout 2, breaking number 0");
	Check(reading.read && std::string(reading.why).empty() && reading.leftOut == 0, "it is read, with no words and nothing left out");
	Check(SameSystem(read, system), "every number and name is read back as written");
	Check(StarSystem::SunOf(read) == 0, "the widest star is the map's sun");

	// Write's own limits
	std::vector<unsigned char> small(615);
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
	char const *const kHeaderWords = "too short to hold its header";
	char const *const kHeaderLength = "its header says a length this AvPx can't read (under this layout's 88 bytes, or over 1024)";
	char const *const kBodyLength = "it says a body's length this AvPx can't read (under its layout's, 100 bytes for layout 1 and 132 from layout 2, or over 1024)";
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
	char const *const kTiltWords = "a body's tilt is not 0 to 180 degrees";
	char const *const kStarHeat = "a star's heat is not 1,000 to 100,000 kelvin";
	char const *const kOtherHeat = "a planet's or a moon's heat is not 0 (only a star's is read)";
	char const *const kPictureWords = "a body's picture name is not 1 to 31 of a-z, 0-9 and -, then zeros, or is a device's name";
	char const *const kUnknownUnder = "the map stands on a body of a kind this AvPx doesn't know, or on one going round such a body";
	int32_t const kNotANumber = 0x7FC00000;   // a float's "not a number", as bits: 2,143,289,344 as a whole number
	int const kMoon = BodyAt(3);
	int const kGiant = BodyAt(2);

	std::vector<Hostile> const rows =
	{
		{ "no bytes at all", [](std::vector<unsigned char> &b) { b.clear(); }, kVersionWords },
		{ "3 bytes: a version cut short", [](std::vector<unsigned char> &b) { b.resize(3); }, kVersionWords },
		{ "a version of 0", [](std::vector<unsigned char> &b) { Put(b, 0, 0); }, "its layout is 0" },
		{ "layout 0 with a breaking number of 1", [](std::vector<unsigned char> &b) { Put(b, 0, 0x00010000); }, "its layout is 0" },
		{ "a breaking number of 1 (a later game's record this one must not guess at)", [](std::vector<unsigned char> &b) { Put(b, 0, 0x00010001); },
		  "its breaking number is newer than this AvPx knows" },
		{ "the highest breaking number there is", [](std::vector<unsigned char> &b) { Put(b, 0, (int32_t)0xFFFF0001u); },
		  "its breaking number is newer than this AvPx knows" },
		{ "87 bytes: a header cut short", [](std::vector<unsigned char> &b) { b.resize(87); }, kHeaderWords },
		{ "a header that says 87 bytes, under this layout's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, 87); }, kHeaderLength },
		{ "a header that says 1025 bytes, over the most", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, 1025); }, kHeaderLength },
		{ "a header that says the least number there is", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kHeaderBytesAt, INT_MIN); }, kHeaderLength },
		{ "a body that says 131 bytes, under layout 2's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 131); }, kBodyLength },
		{ "a layout-2 body that says 100 bytes, layout 1's", [](std::vector<unsigned char> &b) { Put(b, StarSystem::kBodyBytesAt, 100); }, kBodyLength },
		{ "a layout-1 record whose body says 99 bytes, under layout 1's", [](std::vector<unsigned char> &b)
		  { Put(b, 0, 1); Put(b, StarSystem::kBodyBytesAt, 99); }, kBodyLength },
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
		{ "a start angle of 360 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kStartAngleAt, 36000); }, kAngleWords },
		{ "a start angle of -0.01", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kStartAngleAt, -1); }, kAngleWords },
		{ "a node angle of 360 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kNodeAt, 36000); }, kAngleWords },
		{ "a closest point's angle of 360 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kClosestAngleAt, 36000); }, kAngleWords },
		{ "a closest point's angle of -0.01", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kClosestAngleAt, -1); }, kAngleWords },
		{ "a tilt of 180.01 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kTiltAt, 18001); }, kTiltWords },
		{ "a tilt of -0.01", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kTiltAt, -1); }, kTiltWords },
		{ "an axis tilt of 180.01 degrees", [=](std::vector<unsigned char> &b) { Put(b, kGiant + StarSystem::kAxisTiltAt, 18001); }, kTiltWords },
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
		{ "the map on a body of a kind this game doesn't know", [=](std::vector<unsigned char> &b) { Put(b, kMoon + StarSystem::kKindAt, 4); }, kUnknownUnder },
		{ "the map on a moon going round a body of a kind this game doesn't know", [=](std::vector<unsigned char> &b)
		  { Put(b, kGiant + StarSystem::kKindAt, 0); }, kUnknownUnder },
		{ "both stars of a kind this game doesn't know: no star left", [](std::vector<unsigned char> &b)
		  { Put(b, BodyAt(0) + StarSystem::kKindAt, 7); Put(b, BodyAt(1) + StarSystem::kKindAt, -1); }, "it has no star" },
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

	// a body of a later kind (a comet, say: kind 4) going round the giant, and a body going round it
	StarSystem::System later = GoodSystem();

	later.count = 6;
	later.bodies[4] = MakeBody(4, "A LATER KIND", 2, 10, 200, 200, 200, 2000, 100, 0, 0, 0, 0, 0);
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
	      "a body of a kind this game doesn't know (4) and a moon going round it: both left out, counted 2, the record still read");
	Check(firstFour, "and the four bodies it knows are read as written");

	// a later layout: version 3, a header of 120 bytes and bodies of 170, each with numbers this game doesn't know after its own
	std::vector<unsigned char> const four = Bytes(good);
	int const header = 120, each = 170;
	std::vector<unsigned char> longer((size_t)(header + 4 * each), 0xEE);

	memcpy(longer.data(), four.data(), (size_t)StarSystem::kHeaderBytes);

	for (int which = 0; which < 4; which++)
	{
		memcpy(longer.data() + header + which * each, four.data() + BodyAt(which), (size_t)StarSystem::kBodyBytes);
	}

	Put(longer, 0, 3);
	Put(longer, StarSystem::kHeaderBytesAt, header);
	Put(longer, StarSystem::kBodyBytesAt, each);
	reading = StarSystem::Read(longer.data(), (int)longer.size(), &read);
	Check(reading.read && SameSystem(read, good),
	      "a later layout (3) with a longer header (120) and longer bodies (170), their new bytes 0xEE: what this layout knows is read as written");

	// A LAYOUT-1 RECORD (the slice-1 proof's maps hold one): its bodies are 100 bytes, and the four numbers at 84 to 99 were spare. It is read
	// as circles (each farthest point its closest, the closest point's angle 0), each star at our sun's heat, a planet or a moon at 0, and
	// no pictures. Its spare numbers are never read: 0xEE in them here changes nothing
	std::vector<unsigned char> first((size_t)(StarSystem::kHeaderBytes + 4 * StarSystem::kLayout1BodyBytes), 0xEE);

	memcpy(first.data(), four.data(), (size_t)StarSystem::kHeaderBytes);

	for (int which = 0; which < 4; which++)
	{
		memcpy(first.data() + StarSystem::kHeaderBytes + which * StarSystem::kLayout1BodyBytes, four.data() + BodyAt(which), 84);
	}

	Put(first, 0, 1);
	Put(first, StarSystem::kBodyBytesAt, StarSystem::kLayout1BodyBytes);
	reading = StarSystem::Read(first.data(), (int)first.size(), &read);

	StarSystem::System circles = good;

	for (int which = 0; which < 4; which++)
	{
		StarSystem::Body &one = circles.bodies[which];

		one.farthest = one.closest;
		one.closestAngle = 0;
		one.heat = (one.kind == StarSystem::kStar) ? 5800 : 0;
		memset(one.picture, 0, sizeof(one.picture));
	}

	Check(reading.read && SameSystem(read, circles),
	      "a layout-1 record (bodies of 100 bytes, 0xEE in their spare numbers): read as circles, each star at 5800 kelvin, no pictures");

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
		bool const star = one.kind == StarSystem::kStar;
		bool const good = (one.kind >= 1 && one.kind <= 3) && one.parent >= -1 && one.parent < which && (one.parent < 0 || system.bodies[one.parent].used)
			&& one.sizeKm >= 1 && one.sizeKm <= 2000000000 && one.red >= 0 && one.red <= 255 && one.green >= 0 && one.green <= 255 && one.blue >= 0
			&& one.blue <= 255 && one.closest >= 0 && one.closest <= 2000000000 && one.farthest >= one.closest && one.farthest <= 2000000000
			&& (one.closest > 0 || (one.parent < 0 && one.farthest == 0)) && one.turn >= 0 && one.turn <= 2000000000 && one.day >= 0
			&& one.day <= 2000000000 && (one.closest == 0 || one.turn > 0) && one.startAngle >= 0 && one.startAngle <= 35999 && one.node >= 0
			&& one.node <= 35999 && one.closestAngle >= 0 && one.closestAngle <= 35999 && one.tilt >= 0 && one.tilt <= 18000 && one.axisTilt >= 0
			&& one.axisTilt <= 18000 && (star ? (one.heat >= 1000 && one.heat <= 100000) : one.heat == 0)
			&& (StarSystem::NoPicture(one.picture) || StarSystem::PictureNameIsGood(one.picture))
			&& (one.parent < 0 || 2000LL * one.closest > (long long)system.bodies[one.parent].sizeKm + one.sizeKm);

		if (!good)
		{
			*wrong = "body " + std::to_string(which);
			return false;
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
		std::vector<unsigned char> bytes((size_t)StarSystem::BytesFor(count));

		for (unsigned char &byte : bytes)
		{
			byte = (unsigned char)(next() & 255u);
		}

		// small numbers where small numbers are needed, half the time, so the bodies' own rules are reached
		Put(bytes, 0, 2);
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
				int const kind = 1 + (int)(next() % 4);
				int const closest = (parent < 0 && (next() & 1u)) ? 0 : (int)(next() % 1000);

				Put(bytes, at + StarSystem::kKindAt, kind);
				Put(bytes, at + StarSystem::kParentAt, parent);
				memcpy(bytes.data() + at + StarSystem::kBodyNameAt, "B\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 32);
				Put(bytes, at + StarSystem::kSizeAt, 1 + (int)(next() % 3000));
				Put(bytes, at + StarSystem::kRedAt, (int)(next() % 257));
				Put(bytes, at + StarSystem::kGreenAt, (int)(next() % 256));
				Put(bytes, at + StarSystem::kBlueAt, (int)(next() % 256));
				Put(bytes, at + StarSystem::kClosestAt, closest);
				Put(bytes, at + StarSystem::kTurnAt, (int)(next() % 100000));
				Put(bytes, at + StarSystem::kDayAt, (int)(next() % 100000));
				Put(bytes, at + StarSystem::kStartAngleAt, (int)(next() % 36001));
				Put(bytes, at + StarSystem::kTiltAt, (int)(next() % 18001));
				Put(bytes, at + StarSystem::kNodeAt, (int)(next() % 36000));
				Put(bytes, at + StarSystem::kAxisTiltAt, (int)(next() % 18002));

				// layout 2's numbers: a farthest point from one under the closest, a heat mostly a star's or 0, a picture name or none
				Put(bytes, at + StarSystem::kFarthestAt, (closest == 0 && (next() & 1u)) ? 0 : closest - 1 + (int)(next() % 1000));
				Put(bytes, at + StarSystem::kClosestAngleAt, (int)(next() % 36001));
				Put(bytes, at + StarSystem::kHeatAt, (kind == StarSystem::kStar) ? 999 + (int)(next() % 99003) : ((next() % 16 == 0) ? 1 : 0));
				unsigned char picture[StarSystem::kPictureNameBytes] = {};

				if (next() & 1u)
				{
					memcpy(picture, "p-1", 3);
				}

				memcpy(bytes.data() + at + StarSystem::kPictureAt, picture, sizeof(picture));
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

int main()
{
	TestTheGoodRecord();
	TestPictureNames();
	TestHostileRecords();
	TestTheUnknownSteppedOver();
	TestRandomBytes();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return (checksFailed == 0) ? 0 : 1;
}
