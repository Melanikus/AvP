// water_rings_test: when something makes rings on the water (avpx/game/weather-water/water_rings.h): stock's rule on things moved by hand; a track object, a
// switch's moving part and a fan's blade moved frame by frame the way their behaviours move them, which must ring only on the frames they move
// through the surface; and, by reading the game's files, that each of those behaviours begins its frame before anything moves it, and that the
// card holds the rings' summed lift as stock did (THE RINGS' CUT, added later that day), each ring faded in as it spreads (THE RINGS' FADE IN,
// the same day). Written 2026-12-05 for the AvP port. Added 2026-12-06: stock's rule at the edge of the numbers, and a freed dynamics block's
// last ring forgotten.
//
// The water: its surface at y 0 (y grows downwards: below the water is y above 0), over x and z from -5000 to 5000. Every thing is a ball of
// radius 100.

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>

#include "water_rings.h"

static int checksMade = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksMade++;

	if (!good)
	{
		checksFailed++;
	}

	printf("  %s %s\n", good ? "ok    " : "FAILED", what.c_str());
}

int const kRadius = 100;
int const kMinX = -5000, kMaxX = 5000, kMinZ = -5000, kMaxZ = 5000;
int const kSurface = 0;

static DYNAMICSBLOCK Thing(bool isStatic, int x, int y, int z)
{
	DYNAMICSBLOCK dyn;

	memset(&dyn, 0, sizeof(dyn));
	dyn.IsStatic = isStatic ? 1 : 0;
	dyn.Position.vx = dyn.PrevPosition.vx = x;
	dyn.Position.vy = dyn.PrevPosition.vy = y;
	dyn.Position.vz = dyn.PrevPosition.vz = z;
	return dyn;
}

// One frame's move by hand: from (x0, y0, z0) to (x1, y1, z1); does it ring
static bool Moved(int x0, int y0, int z0, int x1, int y1, int z1)
{
	DYNAMICSBLOCK dyn = Thing(false, x0, y0, z0);

	dyn.Position.vx = x1;
	dyn.Position.vy = y1;
	dyn.Position.vz = z1;
	return WaterRings_MovedThrough(&dyn, kRadius, kMinX, kMaxX, kMinZ, kMaxZ, kSurface);
}

// STOCK'S RULE, as it always was
static void StockRule()
{
	printf("Stock's rule\n");

	DYNAMICSBLOCK still = Thing(false, 0, 50, 0);

	Check(!WaterRings_MovedThrough(&still, kRadius, kMinX, kMaxX, kMinZ, kMaxZ, kSurface), "a thing standing still in the surface: no rings");
	Check(Moved(0, -500, 0, 0, 500, 0), "down through the surface: rings");
	Check(Moved(0, 500, 0, 0, -500, 0), "up through the surface: rings");
	Check(Moved(0, 150, 0, 0, 50, 0), "under the water, its ball reaching the surface: rings");
	Check(!Moved(0, 2000, 0, 100, 2000, 0), "deep under the water, across: no rings");
	Check(!Moved(0, -2000, 0, 100, -2000, 0), "high above the water, across: no rings");
	Check(!Moved(0, 300, 0, 0, 100, 0), "from under the water up to its ball's top just at the surface (100 - 100 is 0, not past it): no rings");
	Check(!Moved(6000, -500, 0, 6000, 500, 0), "through the surface's height beside the water in x: no rings");
	Check(!Moved(0, -500, -6000, 0, 500, -6000), "and beside it in z: no rings");
	Check(Moved(5050, -500, 0, 5050, 500, 0), "just past the water's edge in x, its ball over the edge: rings");
	Check(Moved(-5900, 0, 0, -5050, 0, 0), "along the surface into the water from beside it: rings");
}

// One frame's move by hand over water of the given rectangle and height; does it ring
static bool MovedOver(int x0, int y0, int z0, int x1, int y1, int z1, int minX, int maxX, int minZ, int maxZ, int averageY)
{
	DYNAMICSBLOCK dyn = Thing(false, x0, y0, z0);

	dyn.Position.vx = x1;
	dyn.Position.vy = y1;
	dyn.Position.vz = z1;
	return WaterRings_MovedThrough(&dyn, kRadius, minX, maxX, minZ, maxZ, averageY);
}

// STOCK'S RULE AT THE EDGE OF THE NUMBERS (added 2026-12-06, Tao 3): a thing near the largest or the smallest place a number holds meets water
// there. The rule adds the radius to a place, or takes it away, in twelve sums (four for each of y, x and z), and each move below is the one
// where exactly one of them goes past the edge. Worked out in 32 bits, that sum would wrap round to the far side of the world and the ball would
// miss the water. Then one move a side where the ball truly doesn't reach the water: no ring
static void TheEdgeOfTheNumbers()
{
	printf("Stock's rule at the edge of the numbers\n");

	int const top = INT_MAX, bottom = INT_MIN;

	// UP AND DOWN (y grows downwards), the surface 60 from the edge; x and z still, in the middle of the water
	Check(MovedOver(0, top - 50, 0, 0, top - 10, 0, kMinX, kMaxX, kMinZ, kMaxZ, top - 60),
	      "y, down near the largest number (now + radius): rings");
	Check(MovedOver(0, bottom + 10, 0, 0, bottom + 50, 0, kMinX, kMaxX, kMinZ, kMaxZ, bottom + 60),
	      "y, down near the smallest (was - radius): rings");
	Check(MovedOver(0, top - 10, 0, 0, top - 50, 0, kMinX, kMaxX, kMinZ, kMaxZ, top - 60),
	      "y, up near the largest (was + radius): rings");
	Check(MovedOver(0, bottom + 50, 0, 0, bottom + 10, 0, kMinX, kMaxX, kMinZ, kMaxZ, bottom + 60),
	      "y, up near the smallest (now - radius): rings");

	// ACROSS IN X, the water's rectangle 60 wide at the edge; down through the surface at 0, z still
	Check(MovedOver(top - 50, -500, 0, top - 10, 500, 0, top - 60, top, kMinZ, kMaxZ, kSurface),
	      "x, onwards near the largest (now + radius): rings");
	Check(MovedOver(bottom + 10, -500, 0, bottom + 50, 500, 0, bottom, bottom + 60, kMinZ, kMaxZ, kSurface),
	      "x, onwards near the smallest (was - radius): rings");
	Check(MovedOver(top - 10, -500, 0, top - 50, 500, 0, top - 60, top, kMinZ, kMaxZ, kSurface),
	      "x, back near the largest (was + radius): rings");
	Check(MovedOver(bottom + 50, -500, 0, bottom + 10, 500, 0, bottom, bottom + 60, kMinZ, kMaxZ, kSurface),
	      "x, back near the smallest (now - radius): rings");

	// AND IN Z, x still
	Check(MovedOver(0, -500, top - 50, 0, 500, top - 10, kMinX, kMaxX, top - 60, top, kSurface),
	      "z, onwards near the largest (now + radius): rings");
	Check(MovedOver(0, -500, bottom + 10, 0, 500, bottom + 50, kMinX, kMaxX, bottom, bottom + 60, kSurface),
	      "z, onwards near the smallest (was - radius): rings");
	Check(MovedOver(0, -500, top - 10, 0, 500, top - 50, kMinX, kMaxX, top - 60, top, kSurface),
	      "z, back near the largest (was + radius): rings");
	Check(MovedOver(0, -500, bottom + 50, 0, 500, bottom + 10, kMinX, kMaxX, bottom, bottom + 60, kSurface),
	      "z, back near the smallest (now - radius): rings");

	// the ball doesn't reach: the surface 200 over it; the rectangle 300 beyond it in x; 300 short of it in z
	Check(!MovedOver(0, top - 50, 0, 0, top - 10, 0, kMinX, kMaxX, kMinZ, kMaxZ, top - 200),
	      "y, near the largest, the surface out of reach: no rings");
	Check(!MovedOver(top - 500, -500, 0, top - 400, 500, 0, top - 100, top, kMinZ, kMaxZ, kSurface),
	      "x, near the largest, the water out of reach: no rings");
	Check(!MovedOver(0, -500, bottom + 500, 0, 500, bottom + 400, kMinX, kMaxX, bottom, bottom + 100, kSurface),
	      "z, near the smallest, the water out of reach: no rings");
}

// A TRACK OBJECT, frame by frame as its behaviour moves it: its frame begins (WaterRings_StaticFrameBegins), its track puts it at its next place,
// and the water asks whether it rang. Up from under the water at y 1000, 100 a frame for 30 frames (to y -2000, above it), then standing there
// for 100 frames. Its ball crosses the surface on two frames only: frame 10 (from y 100 to 0) and frame 11 (from 0 to -100)
static void TrackObject()
{
	printf("A track object moved through the surface, then standing still\n");

	DYNAMICSBLOCK dyn = Thing(true, 0, 1000, 0);
	int ringsMoving = 0, ringsStill = 0;
	int firstRing = -1, lastRing = -1;

	for (int frame = 1; frame <= 130; frame++)
	{
		WaterRings_StaticFrameBegins(&dyn);

		if (frame <= 30)
		{
			dyn.Position.vy = 1000 - 100 * frame;
		}

		if (WaterRings_MovedThrough(&dyn, kRadius, kMinX, kMaxX, kMinZ, kMaxZ, kSurface))
		{
			(frame <= 30 ? ringsMoving : ringsStill)++;
			firstRing = firstRing < 0 ? frame : firstRing;
			lastRing = frame;
		}
	}

	Check(ringsMoving == 2 && firstRing == 10 && lastRing == 11, "moving: rings on frames 10 and 11 only, where it crosses the surface (rang on " +
	      std::to_string(ringsMoving) + " frames, " + std::to_string(firstRing) + " to " + std::to_string(lastRing) + ")");
	Check(ringsStill == 0, "standing still above the water for 100 frames: no rings (rang on " + std::to_string(ringsStill) + ")");

	// back down through it: rings again where it crosses, and only there
	int ringsBack = 0;

	for (int frame = 1; frame <= 30; frame++)
	{
		WaterRings_StaticFrameBegins(&dyn);
		dyn.Position.vy = -2000 + 100 * frame;
		ringsBack += WaterRings_MovedThrough(&dyn, kRadius, kMinX, kMaxX, kMinZ, kMaxZ, kSurface) ? 1 : 0;
	}

	Check(ringsBack == 2, "back down through it: rings on 2 frames (rang on " + std::to_string(ringsBack) + ")");

	// one that moves only under the water never rings
	DYNAMICSBLOCK deep = Thing(true, 0, 3000, 0);
	int ringsDeep = 0;

	for (int frame = 1; frame <= 60; frame++)
	{
		WaterRings_StaticFrameBegins(&deep);

		if (frame <= 30)
		{
			deep.Position.vx = 100 * frame;
		}

		ringsDeep += WaterRings_MovedThrough(&deep, kRadius, kMinX, kMaxX, kMinZ, kMaxZ, kSurface) ? 1 : 0;
	}

	Check(ringsDeep == 0, "moving only deep under the water, then still: no rings (rang on " + std::to_string(ringsDeep) + ")");
}

// A SWITCH'S MOVING PART (a binary or link switch's, moved by its track when it is switched): down from above the water at y -1000 into it at
// y 1000, 100 a frame for 20 frames, then left there, switched on, for 100 frames. Its ball crosses the surface on frames 10 (from -100 to 0)
// and 11 (from 0 to 100) only
static void SwitchPart()
{
	printf("A switch's moving part, switched down into the water and left there\n");

	DYNAMICSBLOCK dyn = Thing(true, 2000, -1000, -2000);
	int ringsMoving = 0, ringsLeft = 0, firstRing = -1, lastRing = -1;

	for (int frame = 1; frame <= 120; frame++)
	{
		WaterRings_StaticFrameBegins(&dyn);

		if (frame <= 20)
		{
			dyn.Position.vy = -1000 + 100 * frame;
		}

		if (WaterRings_MovedThrough(&dyn, kRadius, kMinX, kMaxX, kMinZ, kMaxZ, kSurface))
		{
			(frame <= 20 ? ringsMoving : ringsLeft)++;
			firstRing = firstRing < 0 ? frame : firstRing;
			lastRing = frame;
		}
	}

	Check(ringsMoving == 2 && firstRing == 10 && lastRing == 11, "switched: rings on frames 10 and 11 only (rang on " + std::to_string(ringsMoving) +
	      " frames, " + std::to_string(firstRing) + " to " + std::to_string(lastRing) + ")");
	Check(ringsLeft == 0, "left switched on in the water for 100 frames: no rings (rang on " + std::to_string(ringsLeft) + ")");
}

// A FAN'S BLADE, turned round its hub by its track: the hub at (0, 0, 0) in the surface, the blade's middle 1000 from it, turning in the
// up-and-down plane 10 degrees a frame from straight down (90 degrees: y 1000, under the water). It turns for 81 frames (two and a quarter
// turns), and stops at 900 degrees, level with the hub, in the surface (x -1000, y 0), for 100 frames. Its ball crosses the surface on two
// frames round each time it passes 180, 360, 540 and 720 degrees (frames 9-10, 27-28, 45-46, 63-64) and on the last frame, into it: 9
static void FanBlade()
{
	printf("A fan's blade turning through the surface, then stopped in it\n");

	double const degree = 3.14159265358979323846 / 180.0;
	DYNAMICSBLOCK dyn = Thing(true, 0, 1000, 0);
	int ringsTurning = 0, ringsStopped = 0;
	std::string frames;

	for (int frame = 1; frame <= 181; frame++)
	{
		WaterRings_StaticFrameBegins(&dyn);

		if (frame <= 81)
		{
			double const angle = (90.0 + 10.0 * frame) * degree;

			dyn.Position.vx = (int)lround(1000.0 * cos(angle));
			dyn.Position.vy = (int)lround(1000.0 * sin(angle));
		}

		if (WaterRings_MovedThrough(&dyn, kRadius, kMinX, kMaxX, kMinZ, kMaxZ, kSurface))
		{
			(frame <= 81 ? ringsTurning : ringsStopped)++;
			frames += frame <= 81 ? (frames.empty() ? "" : " ") + std::to_string(frame) : "";
		}
	}

	Check(frames == "9 10 27 28 45 46 63 64 81",
	      "turning: rings on frames 9 10 27 28 45 46 63 64 81, round each crossing of the surface (rang on " + frames + ")");
	Check(ringsStopped == 0, "stopped in the surface for 100 frames: no rings (rang on " + std::to_string(ringsStopped) + ")");
}

// WHAT THE FRAME'S BEGINNING TOUCHES: a static thing's PrevPosition only. A thing the dynamics move keeps its own; nothing at all is safe
static void FrameBegins()
{
	printf("A frame's beginning\n");

	DYNAMICSBLOCK moving = Thing(false, 0, 1000, 0);

	moving.Position.vy = 500;
	WaterRings_StaticFrameBegins(&moving);
	Check(moving.PrevPosition.vy == 1000 && moving.Position.vy == 500, "a thing that isn't static keeps the PrevPosition the dynamics gave it");

	DYNAMICSBLOCK track = Thing(true, 0, 1000, 0);

	track.Position.vx = 7;
	track.Position.vy = -300;
	track.Position.vz = 9;
	WaterRings_StaticFrameBegins(&track);
	Check(track.PrevPosition.vx == 7 && track.PrevPosition.vy == -300 && track.PrevPosition.vz == 9 && track.Position.vy == -300,
	      "a static thing: where it stands now is where its frame began, and it stays where it is");

	WaterRings_StaticFrameBegins(nullptr);
	Check(true, "no thing: nothing happens");
}

// The game's file name (from the repository's root), as it is on the disk with its line ends made \n
static std::string ReadSourceFile(char const *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string text = all.str(), out;

	for (char c : text)
	{
		if (c != '\r')
		{
			out += c;
		}
	}

	return out;
}

// A function's body in a file's text: from its first line to the first line that is only a closing brace; "" when it isn't there
static std::string BodyOf(std::string const &text, std::string const &firstLine)
{
	std::string::size_type const start = text.find(firstLine + "\n{\n");
	std::string::size_type const end = start == std::string::npos ? std::string::npos : text.find("\n}\n", start);

	return end == std::string::npos ? "" : text.substr(start, end - start);
}

// Where in a body the first of these is, or the body's end when none is there
static std::string::size_type FirstOf(std::string const &body, std::string const &what)
{
	std::string::size_type const at = body.find(what);

	return at == std::string::npos ? body.size() : at;
}

// WHERE THE GAME USES THE RULE, by reading its files: each behaviour that moves a static thing by a track begins its frame before it returns or
// anything moves it, and the water asks the rule
static void TheGameUsesIt()
{
	printf("Where the game uses it, by reading its files\n");

	struct Behaviour { char const *file, *firstLine, *what; };
	Behaviour const behaviours[] = {
		{ "avpx/game/level-objects/bh_track.cpp", "void TrackObjectBehaveFun(STRATEGYBLOCK* sbptr)", "a track object" },
		{ "avpx/game/level-objects/bh_binary_switch.cpp", "void BinarySwitchBehaveFun(STRATEGYBLOCK* sbptr)", "a binary switch" },
		{ "avpx/game/level-objects/bh_link_switch.cpp", "void LinkSwitchBehaveFun(STRATEGYBLOCK* sbptr)", "a link switch" },
		{ "avpx/game/level-objects/bh_fan.cpp", "void FanBehaveFun(STRATEGYBLOCK* sbptr)", "a fan" },
	};

	for (Behaviour const &b : behaviours)
	{
		std::string const body = BodyOf(ReadSourceFile(b.file), b.firstLine);
		std::string::size_type const begins = body.find("\tWaterRings_StaticFrameBegins(sbptr->DynPtr);\n");
		bool const first = begins != std::string::npos && begins < FirstOf(body, "return") && begins < FirstOf(body, "Update_Track_Position") &&
		                   begins < FirstOf(body, "Start_Track_Playing") && begins < FirstOf(body, "Stop_Track_Playing");

		Check(!body.empty() && first, std::string(b.what) + "'s behaviour (" + b.file + ") begins its frame before it returns or its track moves it");
	}

	std::string const particles = ReadSourceFile("avpx/game/effects/particle.cpp");
	std::string const water = BodyOf(particles,
	                                 "static void ObjectsInWater(int minX, int maxX, int minZ, int maxZ, int averageY, int spreadPercent, int fadePercent, bool everyFrame)");

	Check(water.find("if (!WaterRings_MovedThrough(dynPtr, objectPtr->ObRadius, minX, maxX, minZ, maxZ, averageY))") != std::string::npos &&
	      water.find("PrevPosition") == std::string::npos, "the water (particle.cpp, ObjectsInWater) asks the rule, and reads no PrevPosition itself");

	// A RING A METRE (added 2026-12-05): a ring is made only when stock's water asks for every frame or the table says so, and nowhere else
	std::string::size_type const asks = water.find("if (everyFrame || WaterRings_RingNow(dynPtr, objectPtr->ObRadius, averageY))");
	std::string::size_type const made = water.find("AddRippleAt(dynPtr->Position.vx, dynPtr->Position.vz, 100, spreadPercent, fadePercent);");

	Check(asks != std::string::npos && made != std::string::npos && asks < made && made == water.rfind("AddRippleAt"),
	      "the water rings only when stock's water rings every frame, or a ring a metre says so (WaterRings_RingNow)");
	Check(BodyOf(particles, "void CheckForObjectsInWater(int minX, int maxX, int minZ, int maxZ, int averageY)")
	          .find("ObjectsInWater(minX, maxX, minZ, maxZ, averageY, 0, 0, true);") != std::string::npos,
	      "stock's water keeps a ring every frame (CheckForObjectsInWater)");
	Check(BodyOf(particles, "void CheckForObjectsInAvPxWater(int minX, int maxX, int minZ, int maxZ, int averageY, int spreadPercent, int fadePercent)")
	          .find("ObjectsInWater(minX, maxX, minZ, maxZ, averageY, spreadPercent, fadePercent, false);") != std::string::npos,
	      "an AvPx surface rings a ring a metre (CheckForObjectsInAvPxWater)");
	Check(BodyOf(particles, "void InitialiseRainDrops(void)").find("WaterRings_Forget();") != std::string::npos,
	      "every thing's last ring is forgotten as a level starts (InitialiseRainDrops)");
	Check(BodyOf(ReadSourceFile("avpx/engine/world/dynblock.cpp"), "void DeallocateDynamicsBlock(DYNAMICSBLOCK *dynPtr)").find("WaterRings_ForgetThing(dynPtr);") !=
	          std::string::npos,
	      "a thing's last ring is forgotten as its dynamics block is freed (dynblock.cpp, DeallocateDynamicsBlock)");
}

// One frame of a thing's own: where the frame began becomes where it was, and it moves by (dx, dy, dz). Did it move through the surface, and
// does it ring (on an AvPx surface)
static bool Step(DYNAMICSBLOCK &dyn, int dx, int dy, int dz)
{
	dyn.PrevPosition = dyn.Position;
	dyn.Position.vx += dx;
	dyn.Position.vy += dy;
	dyn.Position.vz += dz;
	return WaterRings_MovedThrough(&dyn, kRadius, kMinX, kMaxX, kMinZ, kMaxZ, kSurface) && WaterRings_RingNow(&dyn, kRadius, kSurface);
}

// How many rings a thing wading at its own pace makes over so many frames, and on which (the first frame is 1)
static int Wade(DYNAMICSBLOCK &dyn, int dx, int dz, int frames, std::string *which)
{
	int rings = 0;

	for (int f = 1; f <= frames; f++)
	{
		if (Step(dyn, dx, 0, dz))
		{
			rings++;

			if (which)
			{
				*which += (which->empty() ? "" : " ") + std::to_string(f);
			}
		}
	}

	return rings;
}

// A RING A METRE ON AN AVPX SURFACE (added 2026-12-05 for the AvP port; water_rings.h, WaterRings_RingNow): things wading at their own pace, a
// splash in and out, a thing jittering on the spot, two things side by side, a full table, a level starting, and places at the edge of the numbers
static void ARingAMetre()
{
	printf("A ring a metre on an AvPx surface\n");
	WaterRings_Forget();

	// wading at 11.5 m/s at 60 frames a second: 192 units a frame, 52 frames (10 m). A ring on its first frame, then on the first frame a metre
	// from its last: 6 frames on (1152 units)
	static DYNAMICSBLOCK fast;
	std::string which;

	fast = Thing(false, -4900, 0, 0);
	int const fastRings = Wade(fast, 192, 0, 52, &which);

	Check(fastRings == 9 && which == "1 7 13 19 25 31 37 43 49",
	      "wading 10 m at 11.5 m/s (192 units a frame, 52 frames): 9 rings, on frames 1 7 13 ... 49 (a ring a frame made 52): " + which);

	// at 2.4 m/s: 40 units a frame, 150 frames (6 m). The 26th frame is exactly a metre on: a ring there
	static DYNAMICSBLOCK slow;

	which.clear();
	slow = Thing(false, -4500, 0, 1000);
	int const slowRings = Wade(slow, 40, 0, 150, &which);

	Check(slowRings == 6 && which == "1 26 51 76 101 126",
	      "wading 6 m at 2.4 m/s (40 units a frame, 150 frames): 6 rings, every 25 frames, one at exactly a metre: " + which);

	// across a diagonal: 100 along x and 100 along z a frame (141 units), 40 frames. A metre is 8 frames on (1131 units); 7 (990) is not
	static DYNAMICSBLOCK slant;

	which.clear();
	slant = Thing(false, -4500, 0, -4500);
	int const slantRings = Wade(slant, 100, 100, 40, &which);

	Check(slantRings == 5 && which == "1 9 17 25 33",
	      "wading a diagonal (141 units a frame, 40 frames): a metre is measured across the water, x and z together: " + which);

	// a thing on the spot, jittering a unit either way across x 0 for 100 frames: one ring, its first. (A rule that rang on crossing a line
	// every metre would ring on every frame here.)
	static DYNAMICSBLOCK jitter;
	int jitterRings = 0;

	jitter = Thing(false, 0, 0, 2000);

	for (int f = 0; f < 100; f++)
	{
		jitterRings += Step(jitter, f % 2 == 0 ? 1 : -1, 0, 0) ? 1 : 0;
	}

	Check(jitterRings == 1, "a thing jittering a unit either way on the spot for 100 frames: 1 ring, its first (" + std::to_string(jitterRings) + ")");

	// a splash: a thing it knows, 300 units from its last ring, jumps out of the water (its ball left the surface): it rings. Then falls back
	// in, 50 units on: it rings again. And, wading on, none until a metre from that last
	static DYNAMICSBLOCK jumper;

	jumper = Thing(false, 3000, 0, -3000);
	bool const first = Step(jumper, 10, 0, 0);
	bool const wadeOn = Step(jumper, 290, 0, 0);
	bool const out = Step(jumper, 0, -500, 0);
	bool const backIn = Step(jumper, 50, 500, 0);
	bool const after = Step(jumper, 100, 0, 0);

	Check(first && !wadeOn && out && backIn && !after,
	      "a splash: a ring as it is first seen, none 290 units on, one as it jumps out, one as it falls back in, none 100 units on");

	// two things side by side, each with its own metre: the second's rings don't move the first's last ring
	static DYNAMICSBLOCK left, right;

	left = Thing(false, -4500, 0, 3000);
	right = Thing(false, -4500, 0, 3500);
	int leftRings = 0, rightRings = 0;

	for (int f = 0; f < 21; f++)
	{
		leftRings += Step(left, 100, 0, 0) ? 1 : 0;
		rightRings += Step(right, 50, 0, 0) ? 1 : 0;
	}

	Check(leftRings == 3 && rightRings == 2, "two things side by side, 21 frames at 100 and at 50 units a frame: 3 rings and 2, each its own metre (" +
	      std::to_string(leftRings) + ", " + std::to_string(rightRings) + ")");

	// A FULL TABLE: as many things as it holds each ring as they are first seen; one more takes the place of the one that rang longest ago,
	// which then rings again as it moves, as a new thing does; the others still remember theirs
	WaterRings_Forget();
	static DYNAMICSBLOCK many[kWaterRingsMostThings + 1];
	int firstRings = 0;

	for (int k = 0; k < kWaterRingsMostThings; k++)
	{
		many[k] = Thing(false, -4000 + 30 * (k % 256), 0, -4000);
		firstRings += Step(many[k], 1, 0, 0) ? 1 : 0;
	}

	many[kWaterRingsMostThings] = Thing(false, 4000, 0, 4000);
	bool const oneMore = Step(many[kWaterRingsMostThings], 1, 0, 0);
	bool const secondRemembered = !Step(many[1], 1, 0, 0);
	bool const firstForgotten = Step(many[0], 1, 0, 0);

	Check(firstRings == kWaterRingsMostThings && oneMore && secondRemembered && firstForgotten,
	      "a full table (" + std::to_string(kWaterRingsMostThings) + " things): each rang as first seen (" + std::to_string(firstRings) +
	      "); one more rang and took the place of the first, which rang again as it moved; the second still remembered its last ring");

	// A LEVEL STARTS: everything forgotten, so a thing it knew rings again as it moves; one it knew by the middle of the map too (so a place
	// left behind at 0, 0 can't pass for forgetting)
	static DYNAMICSBLOCK middle;

	middle = Thing(false, 10, 0, 10);
	bool const middleFirst = Step(middle, 1, 0, 0);

	WaterRings_Forget();
	Check(Step(many[1], 1, 0, 0), "after a level starts (WaterRings_Forget): a thing it knew rings again as it moves, a unit on");
	Check(middleFirst && Step(middle, 1, 0, 0), "and one it knew by the middle of the map (11, 10), a unit on");

	// A BLOCK FREED (added 2026-12-06; dynblock.cpp, DeallocateDynamicsBlock): a thing's block is freed and given to a new thing, which starts
	// 300 units from where the old one last rang. It rings, as a new thing does. Forgetting it forgets no other thing; a null thing, or one the
	// table never held, changes nothing
	static DYNAMICSBLOCK reused, other, stranger;

	WaterRings_Forget();
	reused = Thing(false, 1000, 0, -1000);
	other = Thing(false, -1000, 0, -1000);
	stranger = Thing(false, 0, 0, 0);
	bool const reusedFirst = Step(reused, 1, 0, 0);
	bool const otherFirst = Step(other, 1, 0, 0);

	WaterRings_ForgetThing(&reused);
	WaterRings_ForgetThing(nullptr);
	WaterRings_ForgetThing(&stranger);
	reused = Thing(false, 1300, 0, -1000);
	bool const newThing = Step(reused, 1, 0, 0);
	bool const otherKept = !Step(other, 1, 0, 0);

	Check(reusedFirst && otherFirst && newThing && otherKept,
	      "a freed block given to a new thing 300 units from the old one's last ring: it rings; the other thing still remembers its own");

	// THE EDGE OF THE NUMBERS (Tao 3): a thing remembered at x 2147483000 next seen at x -2147483600 is 4294966600 units away, far. Worked out
	// in 32 bits that would wrap round to 696, under a metre, and it wouldn't ring. A thing with no dynamics rings, as stock did
	static DYNAMICSBLOCK edge;

	edge = Thing(false, 2147483000, 0, 0);
	WaterRings_RingNow(&edge, kRadius, kSurface);
	edge.PrevPosition = edge.Position;
	edge.Position.vx = -2147483600;
	Check(WaterRings_RingNow(&edge, kRadius, kSurface), "a thing remembered at x 2147483000 and next at -2147483600: far (in 64 bits), so it rings");

	edge.PrevPosition = edge.Position;
	edge.Position.vx = -2147483100;
	Check(!WaterRings_RingNow(&edge, kRadius, kSurface), "and 500 units on from there: no ring");

	// and along z: x the same, so only z can say it is far. Squared, 4294966600 would wrap round 64 bits (to less than nothing): the sum is
	// squared only when x and z are both under a metre
	static DYNAMICSBLOCK edgeZ;

	edgeZ = Thing(false, 0, 0, 2147483000);
	WaterRings_RingNow(&edgeZ, kRadius, kSurface);
	edgeZ.PrevPosition = edgeZ.Position;
	edgeZ.Position.vz = -2147483600;
	Check(WaterRings_RingNow(&edgeZ, kRadius, kSurface), "a thing remembered at z 2147483000 and next at -2147483600, x the same: far, so it rings");
	Check(WaterRings_RingNow(nullptr, kRadius, kSurface), "a thing with no dynamics: a ring, as stock's rule");
}

// THE RINGS' CUT ON THE CARD (added 2026-12-05 for the AvP port), by reading the shaders' files: water.vsh and lightWater.vsh each sum the rings apart
// from the sea's waves and add them held to 256 up or down (waterWaves.fxh RingsHeld) before the surface's height multiplies the corner's offset, and
// lightWater.vsh gives the rings no slope where their sum is held (RingsSlopeKept). The processor's copy, SeaCornerAt, is tried by its sums in
// avpx_water_card_test
static void TheCardHoldsTheRings()
{
	printf("The rings' cut on the card, by reading the shaders' files\n");

	std::string const waves = ReadSourceFile("avpx/shaders/hlsl/waterWaves.fxh");

	Check(waves.find("static const float kRingsMostLift = 256.0f;\n") != std::string::npos &&
	      BodyOf(waves, "float RingsHeld(float rings)").find("return clamp(rings, -kRingsMostLift, kRingsMostLift);") != std::string::npos &&
	      BodyOf(waves, "float RingsSlopeKept(float rings)").find("return abs(rings) >= kRingsMostLift ? 0.0f : 1.0f;") != std::string::npos,
	      "waterWaves.fxh: the cut is 256, RingsHeld holds a sum to it either way, and RingsSlopeKept is 0 where a sum is held");

	std::string const drawn = BodyOf(ReadSourceFile("avpx/shaders/hlsl/water.vsh"), "VS_OUTPUT vs_main(in VS_INPUT In)");
	std::string::size_type const drawnHeight = FirstOf(drawn, "offset * Height.x");

	Check(!drawn.empty() && drawn.find("rings += RingLiftWhole(here, Ripples[i]) * max(RingGrownIn(Ripples[i].z), wholeInEditor);") != std::string::npos &&
	      drawn.find("float rippled = RingsHeld(rings);") < drawnHeight && drawn.find("offset += rippled;") < drawnHeight &&
	      drawn.find("offset += RingLift") == std::string::npos && drawn.find("offset += lift") == std::string::npos,
	      "water.vsh: the rings summed apart, and added to the offset only held, before the surface's height");

	std::string const lit = BodyOf(ReadSourceFile("avpx/shaders/hlsl/lightWater.vsh"), "VS_OUTPUT vs_main(in VS_INPUT In)");
	std::string::size_type const litHeight = FirstOf(lit, "offset * Height.x");

	Check(!lit.empty() && lit.find("rings += RingLift(here, Ripples[i]);") != std::string::npos &&
	      lit.find("ringSlope += RingSlope(here, Ripples[i]);") != std::string::npos && lit.find("offset += RingsHeld(rings);") < litHeight &&
	      lit.find("offset += RingLift") == std::string::npos,
	      "lightWater.vsh: the rings summed apart, and added to the offset only held, before the surface's height");
	Check(!lit.empty() && lit.find("slope += ringSlope * RingsSlopeKept(rings);") < litHeight && lit.find("slope += RingSlope") == std::string::npos &&
	      lit.find("slope += ringSlope;") == std::string::npos,
	      "lightWater.vsh: the rings' slope added only where their sum isn't held, before the surface's height");

	// THE RINGS' FADE IN (added 2026-12-05 for the AvP port): each ring's lift and slope come in by its radius, in waterWaves.fxh's RingLift and
	// RingSlope themselves, so lightWater.vsh, which sums those, sums the rings faded and only then holds them; water.vsh sums each ring whole
	// (RingLiftWhole) by as much as has come in, all of it in the level editor's flat look, and only then holds them. The processor's RingGrownIn
	// is tried by its sums in avpx_water_card_test (the same 200, 1300 and 2400); water.vsh's two looks on a device in avpx_water_shader_test
	Check(waves.find("static const float kRingBorn  = 200.0f;") != std::string::npos && waves.find("static const float kRingGrown = 2400.0f;") != std::string::npos &&
	      BodyOf(waves, "float RingGrownIn(float radius)").find("return smoothstep(kRingBorn, kRingGrown, radius);") != std::string::npos,
	      "waterWaves.fxh: a ring comes in by a smooth step of its radius, from its birth's 200 to all of it at 2400 (RingGrownIn)");
	Check(BodyOf(waves, "float RingLift(float2 here, float4 ripple)").find("return RingLiftWhole(here, ripple) * RingGrownIn(ripple.z);") != std::string::npos,
	      "waterWaves.fxh: each ring's lift only as much as has come in (RingLift), so lightWater.vsh holds the rings faded");
	Check(drawn.find("float wholeInEditor = Editor.x > 0.5f ? 1.0f : 0.0f;") < FirstOf(drawn, "for (int i = 0; i < RippleCount; i++)"),
	      "water.vsh: every ring whole in the editor's flat look only (Editor.x), each as much as has come in in the game's");
	Check(BodyOf(waves, "float2 RingSlope(float2 here, float4 ripple)").find("return inside * change * RingGrownIn(ripple.z) * ") != std::string::npos,
	      "waterWaves.fxh: each ring's slope only as much as its lift has come in (RingSlope), so lightWater.vsh faces the way it draws");
}

int main()
{
	StockRule();
	TheEdgeOfTheNumbers();
	TrackObject();
	SwitchPart();
	FanBlade();
	FrameBegins();
	TheGameUsesIt();
	ARingAMetre();
	TheCardHoldsTheRings();
	printf("%d checks, %d failed\n", checksMade, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
