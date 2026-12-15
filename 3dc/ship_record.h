// ship_record.h: A SHIP IN A LEVEL'S SKY. Its record, AVPXSHIP, read as hostile bytes (Tao 3), its writer, and the sums that put it on
// its orbit and say which way it faces. Written 2026-12-14 for the AvP port (asked for as "add a shape": a shape file that orbits a
// chosen star, planet or moon, keeps the same face to it, and is drawn in the sky).
//
// WHY THE SHIP IS IN THE LEVEL. The game never opens a shape file, so the shape's points, triangles and picture are copied into this
// record, inside the level's AVPXDATA. Only AvPx reads it: stock AvP skips AVPXDATA, and an AvPx from before this leaves out a record of
// a kind it doesn't know. One record holds one ship, and everything about it.
//
// THE LAYOUT. After the 12-byte heading every AVPXDATA record has: a header of 4-byte little-endian whole numbers (a name is
// StarSystem::kNameBytes: its letters, a 0, then zeros), then:
//   - the points, 3 x 16 bits each (x, y, z), in steps of kStepAt millimetres, padded to 4 bytes;
//   - the triangles, 3 x 16 bits each: the numbers of their points; padded to 4 bytes;
//   - the texture places, 3 x (u, v) x 16 bits for each triangle, in sixteenths of a texel (past the picture's edge it repeats);
//   - the picture: 256 colours of 3 bytes (red, green, blue), then a byte a pixel, the top row first, padded to 4 bytes.
// The version's low 16 bits are the layout, 2 for this one, its high 16 the breaking number, 0. A later layout only adds, at the end
// of the header (which says its own length) or after the picture, and this reader steps over it.
//
// LAYOUT 2 (2026-12-14) adds one header number, kHomeAt: 1 when the map stands on this ship (a ship as the home: asked for as "when on ship we
// show the compass ribbon but no ground so you can look down"), else 0. A level has one home ship at most (HomeIndex: the first marked; any
// other is read as not the home). A layout 1 record has no such number and is not the home. The star system's own home (its body and its place on
// it) stays as it was, so stock AvP and an AvPx from before this see a level with a ship home as they saw it, the map on that body.
// The home ship's own ways are the map's: up away from its belly, north along its nose, east to its right (HomeGroundAt).
//
// LAYOUT 3 (2026-12-14) adds six header numbers: how the level's rooms sit inside the home ship's model, so the map can be lined up with
// the hull it stands in (asked for as "align the map's entire set of modules to the ship's hull ... we just need really to "rotate" the
// modules to match the ship's orientation"). Three turns, in hundredths of a degree and in the same order and meaning as the ship's own
// (roll about the nose, pitch about the right, yaw about down), and only in quarter turns: a level's walls face the four ways, so any other
// turn is refused. Then where the rooms' middle (the level's 0, 0, 0) sits in the model, in millimetres along the model's x, y and z.
// All six at 0 is how layouts 1 and 2 put the rooms: the level's east the model's right, its up away from the belly, its north the nose,
// its middle the model's middle (RoomsToModel). A record of layout 1 or 2 reads them as 0.
// Then the ship's size, in thousandths of the size its points and step make (asked for as "Grow the ship to fit": a map's rooms can be
// longer than the model), so the hull can be grown or shrunk round its middle to hold them; the rooms themselves never change. Every sum
// of the hull's size takes it (MmPerStep): its radius, so its size in the sky, and where its points are drawn. A record of layout 1 or 2
// reads it as 1000, the size as made.
//
// THE MODEL'S OWN WAYS are a shape file's: x, y down, z, with its nose toward -z (the side Blender's front view looks at), so its right
// side is toward -x. With its three angles at 0 a ship flies nose first with its belly (+y) toward its parent, and so keeps the same
// face to it all the way round, turning once an orbit. A triangle's outer side is the side (p1 - p0) x (p2 - p0) points to.
//
// ITS SIZE IN THE SKY is its true size, but never less than its apparent size, which the map maker can change: a ship is far too small
// to see at its true size from the ground.
//
// Plain C++ with nothing of the renderer and no game state, so a unit test, the level editor and the game all build it
// (tests/ship_record_test.cpp).
#pragma once

#include <vector>

#include "star_system.h"

namespace ShipRecord
{
	char const kRecordName[] = "AVPXSHIP";
	int const kLayout = 3;
	int const kNewestBreaking = 0;
	int const kVersion = kLayout;                // breaking number 0

	// The header, in bytes from the body's start
	int const kVersionAt = 0;
	int const kHeaderBytesAt = 4;        // how long this header is, in bytes
	int const kNameAt = 8;
	int const kParentAt = 40;            // the body it orbits: its place in the star system's list, from 0
	int const kParentNameAt = 44;        // and that body's name, so a list that changed under the ship is noticed
	int const kClosestKmAt = 76;         // the closest and farthest it comes to the parent's middle, in kilometres
	int const kFarthestKmAt = 80;
	int const kTurnAt = 84;              // how long one orbit takes, in hundredths of a system hour
	int const kStartAngleAt = 88;        // where on its orbit it is at clock 0, in hundredths of a degree from its rising node
	int const kTiltAt = 92;              // the orbit's lean and node, and where its closest point is, as a body's (star_system.h)
	int const kNodeAt = 96;
	int const kClosestAngleAt = 100;
	int const kYawAt = 104;              // which face it keeps to its parent: nose right, nose up, right side down, hundredths of a degree
	int const kPitchAt = 108;
	int const kRollAt = 112;
	int const kApparentAt = 116;         // the least width it is drawn at, in hundredths of a degree of sky
	int const kStepAt = 120;             // millimetres in one step of a point
	int const kPointsAt = 124;
	int const kTrianglesAt = 128;
	int const kWidthAt = 132;            // the picture's size
	int const kHeightAt = 136;
	int const kLayout1HeaderBytes = 140;   // a layout 1 record's header
	int const kHomeAt = 140;             // layout 2: 1 when the map stands on this ship, else 0
	int const kLayout2HeaderBytes = 144;   // a layout 2 record's header
	int const kRoomsRollAt = 144;        // layout 3: how the level's rooms are turned inside the model, in quarter turns of hundredths of a
	int const kRoomsPitchAt = 148;       // degree (RoomsToModel)
	int const kRoomsYawAt = 152;
	int const kRoomsXAt = 156;           // and where the level's middle is in the model, in millimetres
	int const kRoomsYAt = 160;
	int const kRoomsZAt = 164;
	int const kSizeAt = 168;             // and the ship's size, in thousandths of the size as made (MmPerStep)
	int const kHeaderBytes = 172;

	// One ship's limits. The points and triangles are a shape file's (the game refuses a shape with more); the picture is the largest
	// the editor's imports make
	int const kLeastPoints = 3, kMostPoints = 10000;
	int const kMostTriangles = 32768;
	int const kLeastSide = 16, kMostSide = 512;
	int const kPaletteBytes = 768;
	int const kMostKm = 2000000000;
	int const kMostTurn = 2000000000;
	int const kMostHalfTurn = 18000;     // the facing's angles: -180 to 180 degrees
	int const kQuarterTurn = 9000;       // the rooms' turns are whole quarter turns: -180, -90, 0, 90 or 180 degrees
	int const kMostRoomsMm = 10000000;   // the rooms' middle is at most 10 km from the model's, along each axis
	int const kLeastSize = 100, kMostSize = 10000, kSizeAsMade = 1000;   // the size: a tenth to ten times the size as made
	int const kLeastApparent = 1, kMostApparent = 4500;
	int const kDefaultApparent = 100;    // 1 degree, about 16 pixels (chosen 2026-12-14: "1 degree, ~16 px")
	int const kMostStep = 100000;
	int const kMostRecordBytes = 1024 * 1024;   // the biggest ship the limits above make is under 913,000 bytes

	// A level's limits, held where the level is read. A ship past one is left out, with a log line:
	int const kMostShips = 8;                        // the sky draws every ship in every frame
	int const kMostAllTriangles = 65536;             // and this is all they may cost it together
	int const kMostAllBytes = 4 * 1024 * 1024;       // their records' bytes together: a level is loaded, and passed between players, whole

	struct Ship
	{
		char name[StarSystem::kNameBytes];
		int parent;
		char parentName[StarSystem::kNameBytes];
		int closestKm, farthestKm, turn, startAngle, tilt, node, closestAngle;
		int yaw, pitch, roll;
		int apparent;
		int home;                        // 1: the map stands on this ship (layout 2), else 0
		int roomsRoll, roomsPitch, roomsYaw; // the level's rooms in the model (layout 3, RoomsToModel), else 0
		int roomsX, roomsY, roomsZ;
		int size;                        // thousandths of the size as made (layout 3), else 1000; 0 in a Ship made in code is taken as 1000
		int stepMm;
		int width, height;
		std::vector<int16_t> points;     // x, y, z for each point, in steps
		std::vector<uint16_t> corners;   // 3 for each triangle
		std::vector<int16_t> places;     // u, v for each corner, in sixteenths of a texel
		std::vector<uint8_t> palette;    // 768 bytes
		std::vector<uint8_t> pixels;     // width x height, each a colour's number
	};

	struct Reading
	{
		bool read;           // false: the record is left out whole
		const char *why;     // why, in the log's words; "" when it was read
	};

	inline long long Padded(long long bytes)
	{
		return (bytes + 3) / 4 * 4;
	}

	// The bytes a record of layout 1 needs for these counts
	inline long long BytesFor(int points, int triangles, int width, int height)
	{
		return kHeaderBytes + Padded((long long)points * 6) + Padded((long long)triangles * 6) + (long long)triangles * 12 + kPaletteBytes
			+ Padded((long long)width * height);
	}

	inline int HalfWordAt(const unsigned char *at)
	{
		int const word = at[0] | (at[1] << 8);
		return word >= 0x8000 ? word - 0x10000 : word;
	}

	// THE ONE READER. body[0] to body[bytes - 1] and nothing else is read; *ship is written only when the whole record keeps every rule
	inline Reading Read(const void *body, int bytes, Ship *ship)
	{
		auto refuse = [](const char *why) { return Reading { false, why }; };
		const unsigned char *const at = static_cast<const unsigned char *>(body);

		if (!at || !ship || bytes < 4)
		{
			return refuse("it is too short for its version");
		}

		int const version = StarSystem::NumberAt(at, kVersionAt);

		if (version < 1 || (version & 0xFFFF) < 1)
		{
			return refuse("its version gives no layout from 1 up");
		}

		if ((version >> 16) > kNewestBreaking)
		{
			return refuse("it is a newer ship than this AvPx can read");
		}

		if (bytes > kMostRecordBytes)
		{
			return refuse("it has more bytes than one ship may");
		}

		if (bytes < kLayout1HeaderBytes)
		{
			return refuse("it is too short for its header");
		}

		auto number = [at](int where) { return StarSystem::NumberAt(at, where); };
		int const header = number(kHeaderBytesAt);

		int const layout = version & 0xFFFF;

		if (header < (layout >= 3 ? kHeaderBytes : layout == 2 ? kLayout2HeaderBytes : kLayout1HeaderBytes) || header % 4 != 0 || header > bytes)
		{
			return refuse("its header says a length it can't have");
		}

		if (layout >= 2 && !StarSystem::Between(number(kHomeAt), 0, 1))
		{
			return refuse("its home mark is neither 0 nor 1");
		}

		if (layout >= 3)
		{
			for (int where : { kRoomsRollAt, kRoomsPitchAt, kRoomsYawAt })
			{
				if (!StarSystem::Between(number(where), -kMostHalfTurn, kMostHalfTurn) || number(where) % kQuarterTurn != 0)
				{
					return refuse("its rooms are turned by an angle that is not a quarter turn from -180 to 180 degrees");
				}
			}

			for (int where : { kRoomsXAt, kRoomsYAt, kRoomsZAt })
			{
				if (!StarSystem::Between(number(where), -kMostRoomsMm, kMostRoomsMm))
				{
					return refuse("its rooms' middle is too far from the model's");
				}
			}

			if (!StarSystem::Between(number(kSizeAt), kLeastSize, kMostSize))
			{
				return refuse("its size is not a tenth to ten times its size as made");
			}
		}

		if (!StarSystem::NameIsGood(at + kNameAt))
		{
			return refuse("its name is not a good one");
		}

		if (!StarSystem::Between(number(kParentAt), 0, StarSystem::kMostBodies - 1) || !StarSystem::NameIsGood(at + kParentNameAt))
		{
			return refuse("its parent is no body's place and name");
		}

		if (!StarSystem::Between(number(kClosestKmAt), 1, kMostKm) || !StarSystem::Between(number(kFarthestKmAt), number(kClosestKmAt), kMostKm))
		{
			return refuse("its orbit's closest and farthest points are not two it can have");
		}

		if (!StarSystem::Between(number(kTurnAt), 1, kMostTurn))
		{
			return refuse("the time it takes to turn once round its orbit is out of range");
		}

		if (!StarSystem::Between(number(kStartAngleAt), 0, StarSystem::kMostAngle) || !StarSystem::Between(number(kNodeAt), 0, StarSystem::kMostAngle)
			|| !StarSystem::Between(number(kClosestAngleAt), 0, StarSystem::kMostAngle)
			|| !StarSystem::Between(number(kTiltAt), StarSystem::kLeastTilt, StarSystem::kMostTilt))
		{
			return refuse("an angle of its orbit is out of range");
		}

		if (!StarSystem::Between(number(kYawAt), -kMostHalfTurn, kMostHalfTurn) || !StarSystem::Between(number(kPitchAt), -kMostHalfTurn, kMostHalfTurn)
			|| !StarSystem::Between(number(kRollAt), -kMostHalfTurn, kMostHalfTurn))
		{
			return refuse("its facing has an angle out of range");
		}

		if (!StarSystem::Between(number(kApparentAt), kLeastApparent, kMostApparent))
		{
			return refuse("its apparent size is out of range");
		}

		if (!StarSystem::Between(number(kStepAt), 1, kMostStep))
		{
			return refuse("the step between its points' places is out of range");
		}

		int const points = number(kPointsAt), triangles = number(kTrianglesAt), width = number(kWidthAt), height = number(kHeightAt);

		if (!StarSystem::Between(points, kLeastPoints, kMostPoints))
		{
			return refuse("it says a count of points it can't have");
		}

		if (!StarSystem::Between(triangles, 1, kMostTriangles))
		{
			return refuse("it says a count of triangles it can't have");
		}

		if (!StarSystem::Between(width, kLeastSide, kMostSide) || width % 16 != 0 || !StarSystem::Between(height, kLeastSide, kMostSide))
		{
			return refuse("its picture's size is not one it can have");
		}

		// every count is in range, so these sums are small
		long long const need = BytesFor(points, triangles, width, height) - kHeaderBytes + header;

		if (bytes < need)
		{
			return refuse("it is shorter than its counts need");
		}

		const unsigned char *const pointBytes = at + header;
		const unsigned char *const cornerBytes = pointBytes + Padded((long long)points * 6);
		const unsigned char *const placeBytes = cornerBytes + Padded((long long)triangles * 6);
		const unsigned char *const paletteBytes = placeBytes + (long long)triangles * 12;
		const unsigned char *const pixelBytes = paletteBytes + kPaletteBytes;

		for (int i = 0; i < triangles * 3; i++)
		{
			if ((HalfWordAt(cornerBytes + 2 * i) & 0xFFFF) >= points)
			{
				return refuse("a triangle's corner is past its points");
			}
		}

		memcpy(ship->name, at + kNameAt, StarSystem::kNameBytes);
		ship->parent = number(kParentAt);
		memcpy(ship->parentName, at + kParentNameAt, StarSystem::kNameBytes);
		ship->closestKm = number(kClosestKmAt);
		ship->farthestKm = number(kFarthestKmAt);
		ship->turn = number(kTurnAt);
		ship->startAngle = number(kStartAngleAt);
		ship->tilt = number(kTiltAt);
		ship->node = number(kNodeAt);
		ship->closestAngle = number(kClosestAngleAt);
		ship->yaw = number(kYawAt);
		ship->pitch = number(kPitchAt);
		ship->roll = number(kRollAt);
		ship->apparent = number(kApparentAt);
		ship->home = (layout >= 2) ? number(kHomeAt) : 0;
		ship->roomsRoll = (layout >= 3) ? number(kRoomsRollAt) : 0;
		ship->roomsPitch = (layout >= 3) ? number(kRoomsPitchAt) : 0;
		ship->roomsYaw = (layout >= 3) ? number(kRoomsYawAt) : 0;
		ship->roomsX = (layout >= 3) ? number(kRoomsXAt) : 0;
		ship->roomsY = (layout >= 3) ? number(kRoomsYAt) : 0;
		ship->roomsZ = (layout >= 3) ? number(kRoomsZAt) : 0;
		ship->size = (layout >= 3) ? number(kSizeAt) : kSizeAsMade;
		ship->stepMm = number(kStepAt);
		ship->width = width;
		ship->height = height;
		ship->points.resize((size_t)points * 3);
		ship->corners.resize((size_t)triangles * 3);
		ship->places.resize((size_t)triangles * 6);

		for (size_t i = 0; i < ship->points.size(); i++)
		{
			ship->points[i] = (int16_t)HalfWordAt(pointBytes + 2 * i);
		}

		for (size_t i = 0; i < ship->corners.size(); i++)
		{
			ship->corners[i] = (uint16_t)(HalfWordAt(cornerBytes + 2 * i) & 0xFFFF);
		}

		for (size_t i = 0; i < ship->places.size(); i++)
		{
			ship->places[i] = (int16_t)HalfWordAt(placeBytes + 2 * i);
		}

		ship->palette.assign(paletteBytes, paletteBytes + kPaletteBytes);
		ship->pixels.assign(pixelBytes, pixelBytes + (size_t)width * height);
		return { true, "" };
	}

	// The record's bytes for a ship. It judges nothing but that the lists fit each other: the reader is the judge, so a writer reads back
	// what it wrote before keeping it. False when the lists don't fit
	inline bool Write(const Ship &ship, std::vector<unsigned char> *out)
	{
		size_t const points = ship.points.size() / 3, triangles = ship.corners.size() / 3;

		if (!out || ship.points.size() != points * 3 || ship.corners.size() != triangles * 3 || ship.places.size() != triangles * 6
			|| points > (size_t)kMostPoints || triangles > (size_t)kMostTriangles || ship.palette.size() != (size_t)kPaletteBytes
			|| !StarSystem::Between(ship.width, 1, kMostSide) || !StarSystem::Between(ship.height, 1, kMostSide)
			|| ship.pixels.size() != (size_t)ship.width * ship.height || !StarSystem::Between(ship.home, 0, 1))
		{
			return false;
		}

		out->assign((size_t)BytesFor((int)points, (int)triangles, ship.width, ship.height), 0);
		unsigned char *const at = out->data();
		auto put = [at](int where, int value) { StarSystem::PutNumber(at, where, value); };

		put(kVersionAt, kVersion);
		put(kHeaderBytesAt, kHeaderBytes);
		memcpy(at + kNameAt, ship.name, StarSystem::kNameBytes);
		put(kParentAt, ship.parent);
		memcpy(at + kParentNameAt, ship.parentName, StarSystem::kNameBytes);
		put(kClosestKmAt, ship.closestKm);
		put(kFarthestKmAt, ship.farthestKm);
		put(kTurnAt, ship.turn);
		put(kStartAngleAt, ship.startAngle);
		put(kTiltAt, ship.tilt);
		put(kNodeAt, ship.node);
		put(kClosestAngleAt, ship.closestAngle);
		put(kYawAt, ship.yaw);
		put(kPitchAt, ship.pitch);
		put(kRollAt, ship.roll);
		put(kApparentAt, ship.apparent);
		put(kStepAt, ship.stepMm);
		put(kPointsAt, (int)points);
		put(kTrianglesAt, (int)triangles);
		put(kWidthAt, ship.width);
		put(kHeightAt, ship.height);
		put(kHomeAt, ship.home);
		put(kRoomsRollAt, ship.roomsRoll);
		put(kRoomsPitchAt, ship.roomsPitch);
		put(kRoomsYawAt, ship.roomsYaw);
		put(kRoomsXAt, ship.roomsX);
		put(kRoomsYAt, ship.roomsY);
		put(kRoomsZAt, ship.roomsZ);
		put(kSizeAt, ship.size == 0 ? kSizeAsMade : ship.size);

		auto halves = [](unsigned char *to, const auto &list) {
			for (size_t i = 0; i < list.size(); i++)
			{
				to[2 * i] = (unsigned char)((uint16_t)list[i] & 255u);
				to[2 * i + 1] = (unsigned char)((uint16_t)list[i] >> 8);
			}
		};
		unsigned char *place = at + kHeaderBytes;

		halves(place, ship.points);
		place += Padded((long long)points * 6);
		halves(place, ship.corners);
		place += Padded((long long)triangles * 6);
		halves(place, ship.places);
		place += (long long)triangles * 12;
		memcpy(place, ship.palette.data(), kPaletteBytes);
		memcpy(place + kPaletteBytes, ship.pixels.data(), ship.pixels.size());
		return true;
	}

	// THE HOME SHIP of a level's ships: the first one marked as the home (a level has one at most), -1 for none
	inline int HomeIndex(const std::vector<Ship> &ships)
	{
		for (size_t i = 0; i < ships.size(); i++)
		{
			if (ships[i].home == 1)
			{
				return (int)i;
			}
		}

		return -1;
	}

	// MILLIMETRES IN ONE STEP OF A POINT, the ship's size taken in (layout 3): every sum of where the hull's points are, or how big it is, uses
	// this. A size of 0 (a Ship made in code) is the size as made
	inline double MmPerStep(const Ship &ship)
	{
		return (double)ship.stepMm * (ship.size == 0 ? (double)kSizeAsMade : (double)ship.size) / (double)kSizeAsMade;
	}

	// The model's farthest point from its own middle, in millimetres, at its size
	inline double RadiusMm(const Ship &ship)
	{
		double most = 0.0;

		for (size_t i = 0; i + 2 < ship.points.size(); i += 3)
		{
			double const x = ship.points[i], y = ship.points[i + 1], z = ship.points[i + 2];
			double const square = x * x + y * y + z * z;
			most = square > most ? square : most;
		}

		return sqrt(most) * MmPerStep(ship);
	}

	// How wide the ship is drawn, in degrees of sky, seen from this far: its true width, but never less than its apparent size
	inline double DrawnDegrees(const Ship &ship, double distanceKm)
	{
		double const radiusKm = RadiusMm(ship) / 1000000.0;
		double const trueDegrees = (distanceKm > radiusKm) ? 2.0 * asin(radiusKm / distanceKm) / StarSystem::kDegree : 180.0;
		double const least = (double)ship.apparent / 100.0;

		return trueDegrees > least ? trueDegrees : least;
	}

	// WHERE IT IS, from its parent's middle, in kilometres and in the system's frame (star_system.h: x and y on its flat, z up), at this
	// clock: as a body is put on its orbit (StarSystem::PlacesAt), with its distances in kilometres. *motion, when asked for, is the way
	// it is flying, one unit long
	inline StarSystem::Way OffsetKm(const Ship &ship, const StarSystem::System &system, int64_t clock, StarSystem::Way *motion)
	{
		using namespace StarSystem;
		Body lean = {};
		lean.node = ship.node;
		lean.tilt = ship.tilt;

		Way along, quarter, square;
		CircleWays(lean, &along, &quarter, &square);

		double const turned = (double)ship.closestAngle / 100.0 * kDegree;
		Orbit orbit = {};
		orbit.closestKm = (double)ship.closestKm;
		orbit.farthestKm = (double)ship.farthestKm;
		orbit.a = (orbit.closestKm + orbit.farthestKm) / 2.0;
		orbit.e = (orbit.a > 0.0) ? (orbit.farthestKm - orbit.closestKm) / (orbit.farthestKm + orbit.closestKm) : 0.0;
		orbit.b = sqrt(orbit.closestKm * orbit.farthestKm);
		orbit.closestWay = Plus(Times(along, cos(turned)), Times(quarter, sin(turned)));
		orbit.aheadWay = Plus(Times(along, -sin(turned)), Times(quarter, cos(turned)));

		double const startAround = AroundPast(orbit, ((double)ship.startAngle - (double)ship.closestAngle) / 100.0 * kDegree);
		double startMean = fmod(startAround - orbit.e * sin(startAround), 2.0 * kPi);
		startMean = (startMean < 0.0) ? startMean + 2.0 * kPi : startMean;

		int64_t const whole = (system.pace > 0 && ship.turn > 0) ? (int64_t)ship.turn * (int64_t)system.pace : 0;
		int64_t const startStep = (whole > 0) ? (int64_t)llround(startMean / (2.0 * kPi) * (double)whole) % whole : 0;
		double const around = AroundFor(2.0 * kPi * TurnedNearestAt(clock, startStep, whole), orbit.e);

		if (motion)
		{
			Way const way = Plus(Times(orbit.closestWay, -orbit.a * sin(around)), Times(orbit.aheadWay, orbit.b * cos(around)));
			double const length = Length(way);
			*motion = (length > 0.0) ? Times(way, 1.0 / length) : orbit.aheadWay;
		}

		return OnOrbit(orbit, around);
	}

	// WHERE A SHIP IS ON THE MAP'S SKY at this clock (added 2026-12-14, so the editor's ground view can aim at it): its bearing round the
	// horizon (0 north, 90 east), its height over it, both in degrees, and its distance from the eye in kilometres, by the same sums the
	// sky draws it with (avpx sun_light.cpp, ShipNumbersFor). False when the body it goes round isn't one of the system's, or it is on the eye
	struct OnSky
	{
		double bearing, height, distanceKm;
	};

	inline bool OnTheSky(const Ship &ship, const StarSystem::System &system, int64_t clock, const StarSystem::Way *places,
		const StarSystem::Ground &ground, OnSky *out)
	{
		using namespace StarSystem;

		// the body it goes round, a number from the record (hostile): one of the system's, and still used
		if (!out || !places || ship.parent < 0 || ship.parent >= system.count || ship.parent >= kMostBodies || !system.bodies[ship.parent].used)
		{
			return false;
		}

		Way const at = Plus(places[ship.parent], OffsetKm(ship, system, clock, nullptr));
		Way const fromEye = Minus(at, ground.eye);
		double const distance = Length(fromEye);

		if (!(distance > 0.0))
		{
			return false;
		}

		// its way from the eye along the ground's east, up and north (InTheWorld's axes, kept in doubles)
		Way const way = Times(fromEye, 1.0 / distance);
		double const east = DotOf(way, ground.east), up = DotOf(way, ground.up), north = DotOf(way, ground.north);

		out->bearing = fmod(atan2(east, north) / kDegree + 360.0, 360.0);
		out->height = atan2(up, sqrt(east * east + north * north)) / kDegree;
		out->distanceKm = distance;
		return true;
	}

	// Where the model's own x, y and z axes point, in the system's frame
	struct Facing
	{
		StarSystem::Way x, y, z;
	};

	// THE SAME FACE TO THE PARENT: down is toward the parent, the nose the way it flies (the part of it square to down), and then the
	// three angles turn it from there: roll about the nose, pitch about the right, yaw about down. A turn, never a mirror image
	inline Facing FacingFor(const Ship &ship, StarSystem::Way toParent, StarSystem::Way motion)
	{
		using namespace StarSystem;
		auto cross = [](Way a, Way b) { return Way { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; };
		auto unit = [](Way a, Way otherwise) {
			double const length = Length(a);
			return (length > 1e-9) ? Times(a, 1.0 / length) : otherwise;
		};

		Way const down = unit(toParent, { 0.0, 0.0, -1.0 });
		Way const spare = fabs(down.z) < 0.9 ? cross(down, { 0.0, 0.0, 1.0 }) : cross(down, { 1.0, 0.0, 0.0 });
		Way const nose = unit(Minus(motion, Times(down, DotOf(motion, down))), unit(spare, { 1.0, 0.0, 0.0 }));
		Way const right = cross(down, nose);

		double const yaw = (double)ship.yaw / 100.0 * kDegree;
		double const pitch = (double)ship.pitch / 100.0 * kDegree;
		double const roll = (double)ship.roll / 100.0 * kDegree;

		auto place = [&](double x, double y, double z) {
			double const r = -x, d = y, f = -z;   // the model's right, belly and nose

			double const r1 = r * cos(roll) - d * sin(roll), d1 = r * sin(roll) + d * cos(roll);
			double const d2 = d1 * cos(pitch) - f * sin(pitch), f2 = d1 * sin(pitch) + f * cos(pitch);
			double const r3 = r1 * cos(yaw) + f2 * sin(yaw), f3 = -r1 * sin(yaw) + f2 * cos(yaw);

			return Plus(Times(right, r3), Plus(Times(down, d2), Times(nose, f3)));
		};

		return { place(1.0, 0.0, 0.0), place(0.0, 1.0, 0.0), place(0.0, 0.0, 1.0) };
	}

	// THE LEVEL'S ROOMS IN THE MODEL (layout 3): a point of the level, in millimetres along its east, down and north (the game's x, y and z),
	// as a point of the model, in millimetres along the model's own x, y and z. The level's east, down and north start as the model's right,
	// belly and nose, which are the model's -x, +y and -z; then the rooms' three quarter turns turn them as FacingFor turns a ship (roll about
	// the nose, pitch about the right, yaw about down); then the rooms' middle is moved to its place. Quarter turns are done with whole
	// numbers, so a point the turns carry onto an axis lands on it exactly. With all six at 0, a level point (x, y, z) is the model's (-x, y, -z)
	struct Point
	{
		double x, y, z;
	};

	inline Point RoomsTurned(const Ship &ship, Point level)
	{
		// the cosine and sine of a quarter turn of the record's (hostile: a number that is not a quarter turn turns nothing)
		auto cosSin = [](int hundredths, int *c, int *s) {
			int const quarters = (hundredths % kQuarterTurn == 0) ? (((hundredths / kQuarterTurn) % 4) + 4) % 4 : 0;
			int const cosines[4] = { 1, 0, -1, 0 }, sines[4] = { 0, 1, 0, -1 };
			*c = cosines[quarters];
			*s = sines[quarters];
		};
		int cr, sr, cp, sp, cy, sy;
		cosSin(ship.roomsRoll, &cr, &sr);
		cosSin(ship.roomsPitch, &cp, &sp);
		cosSin(ship.roomsYaw, &cy, &sy);

		double const r = level.x, d = level.y, f = level.z;   // the model's right, belly and nose
		double const r1 = r * cr - d * sr, d1 = r * sr + d * cr;
		double const d2 = d1 * cp - f * sp, f2 = d1 * sp + f * cp;
		double const r3 = r1 * cy + f2 * sy, f3 = -r1 * sy + f2 * cy;

		return { -r3, d2, -f3 };
	}

	inline Point RoomsToModel(const Ship &ship, Point level)
	{
		Point const turned = RoomsTurned(ship, level);
		return { turned.x + ship.roomsX, turned.y + ship.roomsY, turned.z + ship.roomsZ };
	}

	// THE MAP'S OWN WAYS ON THE HOME SHIP at this clock (the ship's, as StarSystem::GroundAt is the body's): the eye at the ship's middle, up
	// away from its belly, north along its nose and east to its right, its three angles (yaw, pitch, roll) turning them with the model, and
	// then the rooms' quarter turns (layout 3) turning the level inside it: the map's east, up and north are where its rooms' east, up and
	// north point. The model's axes are FacingFor's: its right is -x, its belly +y, its nose -z. places are the bodies' (StarSystem::PlacesAt).
	// A parent past the system's bodies gives the middle's ways, never a read past the list
	inline StarSystem::Ground HomeGroundAt(const Ship &home, const StarSystem::System &system, int64_t clock, const StarSystem::Way *places)
	{
		using namespace StarSystem;
		Way motion = { 0.0, 0.0, 1.0 };
		Way parentAt = { 0.0, 0.0, 0.0 };

		if (home.parent >= 0 && home.parent < system.count && home.parent < kMostBodies)
		{
			parentAt = places[home.parent];
		}

		Way const at = Plus(parentAt, OffsetKm(home, system, clock, &motion));
		Facing const facing = FacingFor(home, Minus(parentAt, at), motion);
		Ground ground;

		// a way along the model's x, y and z, in the system's frame
		auto inSystem = [&facing](Point model) { return Plus(Times(facing.x, model.x), Plus(Times(facing.y, model.y), Times(facing.z, model.z))); };

		ground.up = inSystem(RoomsTurned(home, { 0.0, -1.0, 0.0 }));
		ground.east = inSystem(RoomsTurned(home, { 1.0, 0.0, 0.0 }));
		ground.north = inSystem(RoomsTurned(home, { 0.0, 0.0, 1.0 }));
		ground.eye = at;
		return ground;
	}
}
