// ship_record_test.cpp: tries the reader of avpx/game/weather-water/ship_record.h, a ship in a level's sky (its record AVPXSHIP), on hostile bytes (Tao 3),
// and its sums on known answers. Written 2026-12-14 for the AvP port.
//
// Tried: a good ship written and read back unchanged; then rows of HOSTILE records, each one rule broken, each left out with its reason;
// a later layout's longer header and bytes after the end stepped over; every length of the good record cut short; 40,000 records of
// changed bytes, each left out or read with every number in its range. THE SUMS: a circle at its start, a quarter and half a turn on;
// a stretched orbit's far point; and the facing: the same face to the parent all the way round, the three angles turning the way they
// say, and never a mirror image.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>
#include <string.h>

#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "ship_record.h"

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

// a small four-sided shape, one picture of 32 x 16
static ShipRecord::Ship Good()
{
	ShipRecord::Ship ship = {};

	Name(ship.name, "Sulaco");
	ship.parent = 1;
	Name(ship.parentName, "Hadley");
	ship.closestKm = 1100;
	ship.farthestKm = 1300;
	ship.turn = 190;
	ship.startAngle = 9000;
	ship.tilt = -1500;
	ship.node = 3000;
	ship.closestAngle = 4500;
	ship.yaw = -9000;
	ship.pitch = 100;
	ship.roll = 18000;
	ship.apparent = ShipRecord::kDefaultApparent;
	ship.home = 0;
	ship.stepMm = 6;
	ship.width = 32;
	ship.height = 16;
	ship.points = { 0, 0, 0, 30000, 0, 0, 0, -30000, 0, 0, 0, 32767 };
	ship.corners = { 0, 1, 2, 0, 3, 1, 0, 2, 3, 1, 3, 2 };

	for (int i = 0; i < 4 * 3 * 2; i++)
	{
		ship.places.push_back((short)(i * 37 - 100));
	}

	for (int i = 0; i < ShipRecord::kPaletteBytes; i++)
	{
		ship.palette.push_back((unsigned char)(i * 7));
	}

	for (int i = 0; i < 32 * 16; i++)
	{
		ship.pixels.push_back((unsigned char)(i * 13));
	}

	return ship;
}

static std::vector<unsigned char> Bytes(ShipRecord::Ship const &ship)
{
	std::vector<unsigned char> bytes;
	ShipRecord::Write(ship, &bytes);
	return bytes;
}

static bool Same(ShipRecord::Ship const &a, ShipRecord::Ship const &b)
{
	return !memcmp(a.name, b.name, sizeof(a.name)) && a.parent == b.parent && !memcmp(a.parentName, b.parentName, sizeof(a.parentName))
		&& a.closestKm == b.closestKm && a.farthestKm == b.farthestKm && a.turn == b.turn && a.startAngle == b.startAngle && a.tilt == b.tilt
		&& a.node == b.node && a.closestAngle == b.closestAngle && a.yaw == b.yaw && a.pitch == b.pitch && a.roll == b.roll
		&& a.apparent == b.apparent && a.home == b.home && a.stepMm == b.stepMm && a.width == b.width && a.height == b.height && a.points == b.points
		&& a.corners == b.corners && a.places == b.places && a.palette == b.palette && a.pixels == b.pixels
		&& a.roomsRoll == b.roomsRoll && a.roomsPitch == b.roomsPitch && a.roomsYaw == b.roomsYaw && a.roomsX == b.roomsX && a.roomsY == b.roomsY
		&& a.roomsZ == b.roomsZ && (a.size == 0 ? 1000 : a.size) == (b.size == 0 ? 1000 : b.size);
}

// left out, with these words in the reason
static void Refused(std::vector<unsigned char> const &bytes, int size, char const *words, std::string const &what)
{
	ShipRecord::Ship ship = {};
	ship.apparent = -7;
	ShipRecord::Reading const reading = ShipRecord::Read(bytes.data(), size, &ship);
	Check(!reading.read && reading.why && strstr(reading.why, words) && ship.apparent == -7 && ship.points.empty(),
		what + ": left out (" + (reading.why ? reading.why : "") + ")");
}

static void Broken(int at, int number, char const *words, std::string const &what)
{
	std::vector<unsigned char> bytes = Bytes(Good());
	StarSystem::PutNumber(bytes.data(), at, number);
	Refused(bytes, (int)bytes.size(), words, what);
}

static void TestTheReader()
{
	ShipRecord::Ship const good = Good();
	std::vector<unsigned char> const bytes = Bytes(good);
	ShipRecord::Ship read = {};
	ShipRecord::Reading const reading = ShipRecord::Read(bytes.data(), (int)bytes.size(), &read);

	Check(!bytes.empty() && bytes.size() % 4 == 0 && (long long)bytes.size() == ShipRecord::BytesFor(4, 4, 32, 16),
		"the good ship is written, a multiple of 4 bytes, the size its counts need: " + std::to_string(bytes.size()));
	Check(reading.read && Same(good, read), std::string("and read back unchanged (") + (reading.why ? reading.why : "") + ")");

	if (bytes.empty())
	{
		return;   // nothing written: the rows below would have nothing to break
	}

	Broken(ShipRecord::kVersionAt, 0, "layout", "a layout of 0");
	Broken(ShipRecord::kVersionAt, (1 << 16) | 1, "newer", "a newer breaking number");
	Broken(ShipRecord::kVersionAt, -1, "layout", "a version below 0");
	Broken(ShipRecord::kHeaderBytesAt, 136, "header", "a header shorter than layout 1's");
	Broken(ShipRecord::kHeaderBytesAt, 140, "header", "a layout 2 header as short as layout 1's");
	Broken(ShipRecord::kHomeAt, 2, "home", "a home mark of 2");
	Broken(ShipRecord::kHomeAt, -1, "home", "a home mark below 0");
	Broken(ShipRecord::kHeaderBytesAt, 144, "header", "a layout 3 header as short as layout 2's");
	Broken(ShipRecord::kRoomsRollAt, 4500, "quarter", "the rooms rolled 45 degrees");
	Broken(ShipRecord::kRoomsPitchAt, 1, "quarter", "the rooms pitched a hundredth of a degree");
	Broken(ShipRecord::kRoomsYawAt, 27000, "quarter", "the rooms yawed 270 degrees (past 180)");
	Broken(ShipRecord::kRoomsYawAt, -27000, "quarter", "the rooms yawed -270 degrees");
	Broken(ShipRecord::kRoomsXAt, 10000001, "middle", "the rooms' middle past 10 km along x");
	Broken(ShipRecord::kRoomsZAt, -10000001, "middle", "the rooms' middle past 10 km along -z");
	Broken(ShipRecord::kRoomsYAt, -2147483647 - 1, "middle", "the rooms' middle at the least number there is");
	Broken(ShipRecord::kSizeAt, 99, "size", "a size under a tenth");
	Broken(ShipRecord::kSizeAt, 10001, "size", "a size over ten times");
	Broken(ShipRecord::kSizeAt, 0, "size", "a size of 0");
	Broken(ShipRecord::kHeaderBytesAt, 168, "header", "a layout 3 header without its size");
	Broken(ShipRecord::kHeaderBytesAt, 141, "header", "a header not a multiple of 4");
	Broken(ShipRecord::kHeaderBytesAt, 2000000000, "header", "a header past the record");
	Broken(ShipRecord::kNameAt, 0, "name", "no name");
	Broken(ShipRecord::kNameAt + 28, 0x41414141, "name", "a name that doesn't end");
	Broken(ShipRecord::kParentAt, -1, "parent", "a parent below 0");
	Broken(ShipRecord::kParentAt, 16, "parent", "a parent past the most bodies");
	Broken(ShipRecord::kParentNameAt, 1, "parent", "a parent's name with a letter that isn't plain");
	Broken(ShipRecord::kClosestKmAt, 0, "orbit", "an orbit that touches its parent's middle");
	Broken(ShipRecord::kFarthestKmAt, 1099, "orbit", "a far point nearer than the near one");
	Broken(ShipRecord::kFarthestKmAt, 2000000001, "orbit", "a far point past the most");
	Broken(ShipRecord::kTurnAt, 0, "turn", "an orbit that takes no time");
	Broken(ShipRecord::kStartAngleAt, 36000, "angle", "a start angle of 360 degrees");
	Broken(ShipRecord::kTiltAt, -18001, "angle", "a lean under -180 degrees");
	Broken(ShipRecord::kNodeAt, -1, "angle", "a node below 0");
	Broken(ShipRecord::kClosestAngleAt, 36000, "angle", "a closest angle of 360 degrees");
	Broken(ShipRecord::kYawAt, 18001, "facing", "a yaw over 180 degrees");
	Broken(ShipRecord::kPitchAt, -18001, "facing", "a pitch under -180 degrees");
	Broken(ShipRecord::kRollAt, 100000, "facing", "a roll far out");
	Broken(ShipRecord::kApparentAt, 0, "apparent", "an apparent size of 0");
	Broken(ShipRecord::kApparentAt, 4501, "apparent", "an apparent size over 45 degrees");
	Broken(ShipRecord::kStepAt, 0, "step", "points 0 mm apart");
	Broken(ShipRecord::kStepAt, 100001, "step", "a step past the most");
	Broken(ShipRecord::kPointsAt, 2, "points", "two points");
	Broken(ShipRecord::kPointsAt, 10001, "points", "10,001 points");
	Broken(ShipRecord::kPointsAt, -4, "points", "a minus count of points");
	Broken(ShipRecord::kTrianglesAt, 0, "triangles", "no triangles");
	Broken(ShipRecord::kTrianglesAt, 32769, "triangles", "32,769 triangles");
	Broken(ShipRecord::kTrianglesAt, 2147483647, "triangles", "the biggest count there is");
	Broken(ShipRecord::kWidthAt, 8, "picture", "a picture 8 wide");
	Broken(ShipRecord::kWidthAt, 33, "picture", "a width no multiple of 16");
	Broken(ShipRecord::kWidthAt, 528, "picture", "a picture 528 wide");
	Broken(ShipRecord::kHeightAt, 15, "picture", "a picture 15 high");
	Broken(ShipRecord::kHeightAt, 513, "picture", "a picture 513 high");
	Broken(ShipRecord::kPointsAt, 100, "shorter", "more points than the record holds");
	Broken(ShipRecord::kHeightAt, 512, "shorter", "a bigger picture than the record holds");

	{
		ShipRecord::Ship bad = good;
		bad.corners[5] = 4;
		Refused(Bytes(bad), (int)Bytes(bad).size(), "corner", "a corner past the points");
	}

	Check(ShipRecord::BytesFor(ShipRecord::kMostPoints, ShipRecord::kMostTriangles, 512, 512) <= ShipRecord::kMostRecordBytes,
		"the biggest ship allowed fits in the most a record may be: "
		+ std::to_string(ShipRecord::BytesFor(ShipRecord::kMostPoints, ShipRecord::kMostTriangles, 512, 512)));
	{
		std::vector<unsigned char> bytes2 = bytes;
		bytes2.resize(ShipRecord::kMostRecordBytes + 4, 0);
		Refused(bytes2, (int)bytes2.size(), "bytes", "a record past the most one may be");
	}

	// every length short of the whole
	int refusedShort = 0;

	for (int size = 0; size < (int)bytes.size(); size++)
	{
		ShipRecord::Ship none = {};
		refusedShort += ShipRecord::Read(bytes.data(), size, &none).read ? 0 : 1;
	}

	Check(refusedShort == (int)bytes.size(), "every length cut short is refused: " + std::to_string(refusedShort));
	Refused(bytes, -1, "version", "a minus size");
	Check(!ShipRecord::Read(nullptr, 100, &read).read, "no bytes at all");

	// a later layout: a longer header, and more after the arrays
	{
		std::vector<unsigned char> later = bytes;
		later.insert(later.begin() + ShipRecord::kHeaderBytes, 12, 0x5A);
		later.insert(later.end(), 20, 0xA5);
		StarSystem::PutNumber(later.data(), ShipRecord::kVersionAt, ShipRecord::kLayout + 1);
		StarSystem::PutNumber(later.data(), ShipRecord::kHeaderBytesAt, ShipRecord::kHeaderBytes + 12);
		ShipRecord::Ship newer = {};
		ShipRecord::Reading const again = ShipRecord::Read(later.data(), (int)later.size(), &newer);
		Check(again.read && Same(good, newer), std::string("a later layout's longer header and extra bytes are stepped over (") + again.why + ")");
	}

	// LAYOUT 2: THE HOME MARK. A home ship written and read back; a layout 1 record (its header 140 bytes, no mark) read as not the home
	{
		ShipRecord::Ship homeShip = good;
		homeShip.home = 1;
		std::vector<unsigned char> const homeBytes = Bytes(homeShip);
		ShipRecord::Ship homeRead = {};
		ShipRecord::Reading const homeReading = ShipRecord::Read(homeBytes.data(), (int)homeBytes.size(), &homeRead);

		Check(homeReading.read && homeRead.home == 1 && Same(homeShip, homeRead), "a home ship is written and read back as the home");

		ShipRecord::Ship notAMark = good;
		notAMark.home = 2;
		std::vector<unsigned char> none;
		Check(!ShipRecord::Write(notAMark, &none), "a home mark of 2 is not written");

		std::vector<unsigned char> first = homeBytes;
		first.erase(first.begin() + ShipRecord::kHomeAt, first.begin() + ShipRecord::kHeaderBytes);
		StarSystem::PutNumber(first.data(), ShipRecord::kVersionAt, 1);
		StarSystem::PutNumber(first.data(), ShipRecord::kHeaderBytesAt, ShipRecord::kLayout1HeaderBytes);
		ShipRecord::Ship firstRead = {};
		firstRead.home = 7;
		ShipRecord::Reading const firstReading = ShipRecord::Read(first.data(), (int)first.size(), &firstRead);
		Check(firstReading.read && firstRead.home == 0 && Same(good, firstRead), std::string("a layout 1 record is read, and is not the home (") + firstReading.why + ")");

		// LAYOUT 3: THE ROOMS' TURNS AND MIDDLE. Written and read back; a layout 2 record (its header 144 bytes) reads them as 0
		ShipRecord::Ship turned = homeShip;
		turned.roomsRoll = -18000;
		turned.roomsPitch = 9000;
		turned.roomsYaw = -9000;
		turned.roomsX = 10000000;
		turned.roomsY = -2500;
		turned.roomsZ = -10000000;
		turned.size = 10000;
		std::vector<unsigned char> const turnedBytes = Bytes(turned);
		ShipRecord::Ship turnedRead = {};
		ShipRecord::Reading const turnedReading = ShipRecord::Read(turnedBytes.data(), (int)turnedBytes.size(), &turnedRead);
		Check(turnedReading.read && Same(turned, turnedRead), std::string("the rooms' turns and middle at their limits are written and read back (") + turnedReading.why + ")");

		std::vector<unsigned char> second = turnedBytes;
		second.erase(second.begin() + ShipRecord::kLayout2HeaderBytes, second.begin() + ShipRecord::kHeaderBytes);
		StarSystem::PutNumber(second.data(), ShipRecord::kVersionAt, 2);
		StarSystem::PutNumber(second.data(), ShipRecord::kHeaderBytesAt, ShipRecord::kLayout2HeaderBytes);
		ShipRecord::Ship secondRead = {};
		secondRead.roomsYaw = 7;
		secondRead.roomsX = 7;
		secondRead.size = 7;
		ShipRecord::Reading const secondReading = ShipRecord::Read(second.data(), (int)second.size(), &secondRead);
		Check(secondReading.read && Same(homeShip, secondRead) && secondRead.size == 1000,
			std::string("a layout 2 record is read, its rooms unturned at the model's middle, at its size as made (") + secondReading.why + ")");

		std::vector<unsigned char> secondLong = second;
		secondLong.insert(secondLong.begin() + ShipRecord::kLayout2HeaderBytes, ShipRecord::kHeaderBytes - ShipRecord::kLayout2HeaderBytes, 0x5A);
		StarSystem::PutNumber(secondLong.data(), ShipRecord::kHeaderBytesAt, ShipRecord::kHeaderBytes);
		ShipRecord::Ship secondLongRead = {};
		Check(ShipRecord::Read(secondLong.data(), (int)secondLong.size(), &secondLongRead).read && Same(homeShip, secondLongRead),
			"a layout 2 record with a longer header: its extra bytes are never read as the rooms' numbers");

		std::vector<ShipRecord::Ship> ships(3, good);
		Check(ShipRecord::HomeIndex(ships) == -1, "no ship marked: no home ship");
		ships[1].home = 1;
		ships[2].home = 1;
		Check(ShipRecord::HomeIndex(ships) == 1, "two ships marked: the first is the home ship");
		Check(ShipRecord::HomeIndex(std::vector<ShipRecord::Ship>()) == -1, "no ships: no home ship");
	}

	// changed and random bytes: left out, or read with every number in its range
	unsigned seed = 12345;
	auto next = [&seed]() { seed = seed * 1103515245u + 12345u; return seed >> 16; };
	int readCount = 0, wrong = 0;

	for (int round = 0; round < 40000; round++)
	{
		std::vector<unsigned char> changed = bytes;
		int const changes = 1 + (int)(next() % 6);

		for (int i = 0; i < changes; i++)
		{
			size_t const at = next() % changed.size();
			changed[at] = (unsigned char)((round % 3 == 0) ? 0xFF : next());
		}

		int const size = (round % 7 == 0) ? (int)(next() % (changed.size() + 1)) : (int)changed.size();
		std::vector<unsigned char> const exact(changed.begin(), changed.begin() + size);   // nothing to read past the size
		ShipRecord::Ship got = {};

		if (!ShipRecord::Read(exact.data(), size, &got).read)
		{
			continue;
		}

		readCount++;
		int const points = (int)got.points.size() / 3;
		bool fine = points >= 3 && points <= ShipRecord::kMostPoints && got.corners.size() % 3 == 0 && !got.corners.empty()
			&& got.places.size() == got.corners.size() * 2 && got.pixels.size() == (size_t)got.width * got.height && got.palette.size() == 768
			&& got.parent >= 0 && got.parent < StarSystem::kMostBodies && got.closestKm >= 1 && got.farthestKm >= got.closestKm && got.turn >= 1
			&& got.apparent >= 1 && got.apparent <= 4500 && got.stepMm >= 1 && got.stepMm <= ShipRecord::kMostStep && (got.home == 0 || got.home == 1);

		for (int turn : { got.roomsRoll, got.roomsPitch, got.roomsYaw })
		{
			fine = fine && turn >= -18000 && turn <= 18000 && turn % 9000 == 0;
		}

		for (int mm : { got.roomsX, got.roomsY, got.roomsZ })
		{
			fine = fine && mm >= -10000000 && mm <= 10000000;
		}

		fine = fine && got.size >= 100 && got.size <= 10000;

		for (unsigned short corner : got.corners)
		{
			fine = fine && corner < points;
		}

		wrong += fine ? 0 : 1;
	}

	Check(wrong == 0 && readCount > 1000 && readCount < 40000,
		"40,000 changed records: " + std::to_string(readCount) + " read, none with a number out of range (" + std::to_string(wrong) + ")");
}

static bool Near(StarSystem::Way a, double x, double y, double z, double within = 0.001)
{
	return fabs(a.x - x) <= within && fabs(a.y - y) <= within && fabs(a.z - z) <= within;
}

static StarSystem::Way CrossOf(StarSystem::Way a, StarSystem::Way b)
{
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

// where the model's direction (x, y, z) points in the system
static StarSystem::Way Turned(ShipRecord::Facing const &f, double x, double y, double z)
{
	return StarSystem::Plus(StarSystem::Times(f.x, x), StarSystem::Plus(StarSystem::Times(f.y, y), StarSystem::Times(f.z, z)));
}

// WHERE A SHIP IS ON THE MAP'S SKY (ShipRecord::OnTheSky), for the ground view to aim at: its bearing (0 north, 90 east), height and
// distance from the eye. The ground here is made by hand: up the system's z, east its x, north its y; the ship goes round body 0 at the
// middle, 5000 km out, starting on +x and moving toward +y (TestTheSums)
static void TestTheShipOnTheSky()
{
	StarSystem::System system = {};
	system.pace = 1000;
	system.count = 1;
	system.bodies[0].used = true;

	ShipRecord::Ship ship = Good();
	ship.parent = 0;
	ship.closestKm = ship.farthestKm = 5000;
	ship.turn = 400;
	ship.startAngle = ship.tilt = ship.node = ship.closestAngle = 0;

	StarSystem::Way const places[1] = { { 0.0, 0.0, 0.0 } };
	StarSystem::Ground ground = {};
	ground.up = { 0.0, 0.0, 1.0 };
	ground.east = { 1.0, 0.0, 0.0 };
	ground.north = { 0.0, 1.0, 0.0 };
	ground.eye = { 0.0, 0.0, 0.0 };

	long long const whole = 400LL * 1000LL;
	ShipRecord::OnSky sky = {};

	Check(ShipRecord::OnTheSky(ship, system, 0, places, ground, &sky) && fabs(sky.bearing - 90.0) < 1e-6 && fabs(sky.height) < 1e-6 &&
		fabs(sky.distanceKm - 5000.0) < 1e-6, "a ship on +x, the eye at the middle: due east, on the horizon, 5000 km off");
	Check(ShipRecord::OnTheSky(ship, system, whole / 4, places, ground, &sky) && fabs(sky.bearing) < 1e-6 && fabs(sky.height) < 1e-6,
		"a quarter turn on, on +y: due north");
	Check(ShipRecord::OnTheSky(ship, system, whole / 2, places, ground, &sky) && fabs(sky.bearing - 270.0) < 1e-6,
		"half a turn on, on -x: due west, never a minus bearing");

	ground.eye = { 5000.0, 0.0, -5000.0 };
	Check(ShipRecord::OnTheSky(ship, system, 0, places, ground, &sky) && fabs(sky.height - 90.0) < 1e-6 && fabs(sky.distanceKm - 5000.0) < 1e-6,
		"the eye straight under it: overhead");

	ground.eye = { 0.0, 0.0, 5000.0 };
	Check(ShipRecord::OnTheSky(ship, system, 0, places, ground, &sky) && fabs(sky.height + 45.0) < 1e-6 && fabs(sky.bearing - 90.0) < 1e-6,
		"the eye above its orbit: 45 degrees down, to the east");

	// none on the sky: the eye on it, a parent that isn't a body of the system (hostile: the record names it), none at all
	ground.eye = { 5000.0, 0.0, 0.0 };
	Check(!ShipRecord::OnTheSky(ship, system, 0, places, ground, &sky), "the eye on the ship: not on its sky");
	ground.eye = { 0.0, 0.0, 0.0 };
	ship.parent = 1;
	Check(!ShipRecord::OnTheSky(ship, system, 0, places, ground, &sky), "a parent past the system's bodies: not placed");
	ship.parent = -1;
	Check(!ShipRecord::OnTheSky(ship, system, 0, places, ground, &sky), "a parent of -1: not placed");
	ship.parent = 0;
	system.bodies[0].used = false;
	Check(!ShipRecord::OnTheSky(ship, system, 0, places, ground, &sky), "a parent no longer used: not placed");
}

static void TestTheSums()
{
	StarSystem::System system = {};
	system.pace = 1000;

	ShipRecord::Ship ship = Good();
	ship.closestKm = ship.farthestKm = 5000;
	ship.turn = 400;
	ship.startAngle = ship.tilt = ship.node = ship.closestAngle = 0;
	ship.yaw = ship.pitch = ship.roll = 0;

	long long const whole = 400LL * 1000LL;
	StarSystem::Way motion = {};
	StarSystem::Way const at0 = ShipRecord::OffsetKm(ship, system, 0, &motion);
	Check(Near(at0, 5000, 0, 0) && Near(motion, 0, 1, 0), "a circle at clock 0: on +x, moving toward +y");
	StarSystem::Way const quarter = ShipRecord::OffsetKm(ship, system, whole / 4, nullptr);
	Check(Near(quarter, 0, 5000, 0), "a quarter turn on: on +y");

	// THE DEFAULT FACING: belly (the model's +y) to the parent, nose (the model's -z) the way it flies, its right (the model's -x) to the right
	ShipRecord::Facing const f0 = ShipRecord::FacingFor(ship, StarSystem::Times(at0, -1.0), motion);
	Check(Near(Turned(f0, 0, 1, 0), -1, 0, 0), "the belly faces the parent");
	Check(Near(Turned(f0, 0, 0, -1), 0, 1, 0), "the nose points the way it flies");
	Check(Near(Turned(f0, -1, 0, 0), 0, 0, -1), "its right side is on the right of the way it flies, the parent below");
	Check(Near(CrossOf(f0.x, f0.y), f0.z.x, f0.z.y, f0.z.z), "no mirror image: x across y is z, as in the model");

	StarSystem::Way motion2 = {};
	StarSystem::Way const half = ShipRecord::OffsetKm(ship, system, whole / 2, &motion2);
	ShipRecord::Facing const f2 = ShipRecord::FacingFor(ship, StarSystem::Times(half, -1.0), motion2);
	Check(Near(half, -5000, 0, 0) && Near(Turned(f2, 0, 1, 0), 1, 0, 0) && Near(Turned(f2, 0, 0, -1), 0, -1, 0),
		"half a turn on it has turned half a turn: the same face to the parent");

	ShipRecord::Ship turned = ship;
	turned.yaw = 9000;
	ShipRecord::Facing const yawed = ShipRecord::FacingFor(turned, StarSystem::Times(at0, -1.0), motion);
	Check(Near(Turned(yawed, 0, 0, -1), 0, 0, -1) && Near(Turned(yawed, 0, 1, 0), -1, 0, 0), "yaw 90: the nose goes right, the belly stays down");
	turned.yaw = 0;
	turned.pitch = 9000;
	ShipRecord::Facing const pitched = ShipRecord::FacingFor(turned, StarSystem::Times(at0, -1.0), motion);
	Check(Near(Turned(pitched, 0, 0, -1), 1, 0, 0), "pitch 90: the nose goes up, away from the parent");
	turned.pitch = 0;
	turned.roll = 9000;
	ShipRecord::Facing const rolled = ShipRecord::FacingFor(turned, StarSystem::Times(at0, -1.0), motion);
	Check(Near(Turned(rolled, -1, 0, 0), -1, 0, 0) && Near(Turned(rolled, 0, 0, -1), 0, 1, 0), "roll 90: the right side goes down, the nose stays");

	ship.farthestKm = 15000;
	StarSystem::Way const far = ShipRecord::OffsetKm(ship, system, whole / 2, nullptr);
	Check(Near(far, -15000, 0, 0, 0.01), "a stretched orbit is at its far point half a turn on");
	Check(fabs(ShipRecord::RadiusMm(Good()) - 32767.0 * 6.0) < 1.0, "its size: the farthest point from its middle, " + std::to_string(ShipRecord::RadiusMm(Good())));

	// its width in the sky: the apparent size far off, its true width close to (a radius of 0.196602 km)
	Check(fabs(ShipRecord::DrawnDegrees(Good(), 100000.0) - 1.0) < 1e-9, "far off it is drawn at its apparent size, 1 degree");
	Check(fabs(ShipRecord::DrawnDegrees(Good(), 1.0) - 2.0 * asin(0.196602) * 180.0 / 3.14159265358979) < 1e-6, "1 km off it is drawn at its true width");

	// THE MAP ON A HOME SHIP: at clock 0 the ship is on +x (5000 km from its parent at the system's middle) flying toward +y
	{
		StarSystem::System sys = {};
		sys.pace = 1000;
		sys.count = 1;
		sys.bodies[0].used = true;
		sys.bodies[0].kind = StarSystem::kStar;
		sys.bodies[0].sizeKm = 1000;

		StarSystem::Way places[StarSystem::kMostBodies] = {};
		ShipRecord::Ship home = ship;
		home.parent = 0;
		home.farthestKm = home.closestKm;

		StarSystem::Ground g = ShipRecord::HomeGroundAt(home, sys, 0, places);
		Check(Near(g.eye, 5000, 0, 0) && Near(g.up, 1, 0, 0) && Near(g.north, 0, 1, 0) && Near(g.east, 0, 0, -1),
			"the home ship's ways: up away from the parent, north the way it flies, east to its right");
		Check(Near(CrossOf(g.east, StarSystem::Times(g.up, -1.0)), g.north.x, g.north.y, g.north.z),
			"and as the game's world has them: east across down is north");

		places[0] = { 100, 0, 0 };
		g = ShipRecord::HomeGroundAt(home, sys, 0, places);
		Check(Near(g.eye, 5100, 0, 0), "the parent off the middle: the eye goes with it");
		places[0] = { 0, 0, 0 };

		ShipRecord::Ship pitchedUp = home;
		pitchedUp.pitch = 9000;
		g = ShipRecord::HomeGroundAt(pitchedUp, sys, 0, places);
		Check(Near(g.north, 1, 0, 0), "pitch 90: its nose, so north, goes up, away from the parent");

		// the sky from it: the parent is straight under its belly (height -90), the way down; with no body left out
		StarSystem::InTheSky sky[StarSystem::kMostBodies];
		g = ShipRecord::HomeGroundAt(home, sys, 0, places);
		int const seen = StarSystem::SkyFrom(sys, 0, places, g, -1, sky, StarSystem::kMostBodies);
		Check(seen == 1 && sky[0].body == 0 && fabs(sky[0].height + 90.0) < 0.01, "from the home ship its parent is straight down: height " + std::to_string(seen > 0 ? sky[0].height : 0.0));
		Check(StarSystem::SkyFrom(sys, 0, places, g, 0, sky, StarSystem::kMostBodies) == 0, "and a body left out is not on the sky");

		// THE ROOMS TURNED INSIDE THE SHIP (layout 3): the map's ways go with them. Pitching the rooms a quarter turn gives the same ways as
		// pitching the whole ship one (the same sums, the same order)
		ShipRecord::Ship roomsPitched = home;
		roomsPitched.roomsPitch = 9000;
		StarSystem::Ground const byRooms = ShipRecord::HomeGroundAt(roomsPitched, sys, 0, places);
		StarSystem::Ground const byShip = ShipRecord::HomeGroundAt(pitchedUp, sys, 0, places);
		Check(Near(byRooms.north, 1, 0, 0) && Near(byRooms.up, byShip.up.x, byShip.up.y, byShip.up.z)
			&& Near(byRooms.east, byShip.east.x, byShip.east.y, byShip.east.z) && Near(byRooms.eye, 5000, 0, 0),
			"the rooms pitched 90: north goes up as when the ship is pitched, and the eye stays at the ship's middle");

		ShipRecord::Ship roomsYawed = home;
		roomsYawed.roomsYaw = 9000;
		g = ShipRecord::HomeGroundAt(roomsYawed, sys, 0, places);
		Check(Near(g.up, 1, 0, 0) && Near(g.north, 0, 0, -1) && Near(g.east, 0, -1, 0),
			"the rooms yawed 90: up stays away from the parent, the rooms' north turns to the ship's right, their east to its tail");

		// every one of the 125 quarter-turn sets: three square ways, one long each, and east across down is north (never a mirror image)
		int badSets = 0;

		for (int roll = -18000; roll <= 18000; roll += 9000)
		{
			for (int pitch = -18000; pitch <= 18000; pitch += 9000)
			{
				for (int yaw = -18000; yaw <= 18000; yaw += 9000)
				{
					ShipRecord::Ship any = home;
					any.roomsRoll = roll;
					any.roomsPitch = pitch;
					any.roomsYaw = yaw;
					StarSystem::Ground const w = ShipRecord::HomeGroundAt(any, sys, 0, places);
					bool const square = fabs(StarSystem::Length(w.up) - 1) < 1e-9 && fabs(StarSystem::Length(w.east) - 1) < 1e-9
						&& fabs(StarSystem::DotOf(w.up, w.east)) < 1e-9 && fabs(StarSystem::DotOf(w.up, w.north)) < 1e-9
						&& fabs(StarSystem::DotOf(w.east, w.north)) < 1e-9;
					badSets += (square && Near(CrossOf(w.east, StarSystem::Times(w.up, -1.0)), w.north.x, w.north.y, w.north.z, 1e-9)) ? 0 : 1;
				}
			}
		}

		Check(badSets == 0, "all 125 quarter-turn sets give three square ways, never a mirror image: " + std::to_string(badSets) + " bad");

		// a level point as a model point: unturned it is (-x, y, -z); turned, a whole number stays a whole number exactly; then the middle
		ShipRecord::Point const plain = ShipRecord::RoomsToModel(home, { 1000.0, 2000.0, 3000.0 });
		Check(plain.x == -1000.0 && plain.y == 2000.0 && plain.z == -3000.0, "unturned rooms: the level's (x, y, z) is the model's (-x, y, -z)");

		ShipRecord::Ship rolled = home;
		rolled.roomsRoll = 9000;
		rolled.roomsX = 5;
		rolled.roomsY = -6;
		rolled.roomsZ = 7;
		ShipRecord::Point const moved = ShipRecord::RoomsToModel(rolled, { 1000.0, 0.0, 3000.0 });
		Check(moved.x == 5.0 && moved.y == 994.0 && moved.z == -2993.0,
			"the rooms rolled 90: the level's east goes to the belly, exactly, then the middle is added: "
			+ std::to_string(moved.x) + ", " + std::to_string(moved.y) + ", " + std::to_string(moved.z));

		// THE SIZE: the radius and the step grow with it; 0 (a Ship made in code) is the size as made
		ShipRecord::Ship grown = home;
		grown.size = 1500;
		ShipRecord::Ship asMade = home;
		asMade.size = 0;
		Check(fabs(ShipRecord::RadiusMm(grown) - 1.5 * ShipRecord::RadiusMm(asMade)) < 1e-6 && ShipRecord::MmPerStep(grown) == 1.5 * home.stepMm
			&& ShipRecord::MmPerStep(asMade) == (double)home.stepMm, "the size 1.5: the radius and a step's millimetres 1.5 times the size as made");

		ShipRecord::Ship notQuarter = home;
		notQuarter.roomsYaw = 4500;
		ShipRecord::Point const kept = ShipRecord::RoomsTurned(notQuarter, { 1.0, 2.0, 3.0 });
		Check(kept.x == -1.0 && kept.y == 2.0 && kept.z == -3.0, "a turn that is not a quarter turn (never read, Tao 3) turns nothing");

		// a parent past the system's bodies never reads past the list
		ShipRecord::Ship lost = home;
		lost.parent = 9;
		g = ShipRecord::HomeGroundAt(lost, sys, 0, places);
		Check(std::isfinite(g.eye.x) && std::isfinite(g.up.y), "a parent that is not in the system gives finite ways");
	}

	// a motion along the way to the parent (no sideways part at all) still gives three square ways
	ShipRecord::Facing const odd = ShipRecord::FacingFor(ship, { 1, 0, 0 }, { 1, 0, 0 });
	Check(fabs(StarSystem::Length(odd.x) - 1) < 0.001 && fabs(StarSystem::Length(odd.z) - 1) < 0.001 && fabs(StarSystem::DotOf(odd.x, odd.z)) < 0.001
		&& fabs(StarSystem::DotOf(odd.y, odd.z)) < 0.001, "a way that gives no frame still gives three square ways");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);
	TestTheReader();
	TestTheSums();
	TestTheShipOnTheSky();
	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
