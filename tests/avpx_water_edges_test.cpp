// avpx_water_edges_test: where AvPx's water meets the level (avpx/game/weather-water/avpx_water_edges.h): the wall cut, the calm and the rooms, on made-up
// worlds whose answers are worked out by hand. Written 2026-12-05 for the AvP port.
//
// Most worlds are one water surface 4 x 4 m (x 0..4000, z 0..4000) with its still water at y 0 (y grows downwards, so a wall's top is at a
// y below 0), its corners every 500 units: 9 x 9 corners, at x and z 0, 500, ... 4000. The gaps' worlds (added 2026-12-05) are a hall 10 x 4 m
// (x 0..10000, z 0..4000), its corners every 100: 101 x 41 corners.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "alien_ways_map.h"
#include "avpx_water_edges.h"

static int checksMade = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());
	checksMade++;

	if (!good)
	{
		checksFailed++;
	}
}

static bool Near(double a, double b, double within = 1e-6)
{
	return fabs(a - b) <= within;
}

static AvPxWaterArea Pool(int square = 500)
{
	AvPxWaterArea area;

	area.xMin = 0;
	area.zMin = 0;
	area.xMax = 4000;
	area.zMax = 4000;
	area.y = 0;
	area.square = square;
	return area;
}

// A wall standing between (x0, z0) and (x1, z1), from height top (above the water: below 0) down to bottom, the way it faces stored as
// (fx, 0, fz) (0, 0: none stored)
static AlienWaysPolygon Wall(int x0, int z0, int x1, int z1, int top, int bottom, float fx, float fz)
{
	AlienWaysPolygon p;

	memset(&p, 0, sizeof(p));
	p.corners = 4;
	p.x[0] = x0; p.y[0] = top;    p.z[0] = z0;
	p.x[1] = x0; p.y[1] = bottom; p.z[1] = z0;
	p.x[2] = x1; p.y[2] = bottom; p.z[2] = z1;
	p.x[3] = x1; p.y[3] = top;    p.z[3] = z1;
	p.up = 0.0f;
	p.facing[0] = fx;
	p.facing[2] = fz;
	return p;
}

// A flat four-cornered polygon from (x0, z0) to (x1, z1) at height y, facing up (1) or down (-1)
static AlienWaysPolygon Flat(int x0, int z0, int x1, int z1, int y, float up)
{
	AlienWaysPolygon p;

	memset(&p, 0, sizeof(p));
	p.corners = 4;
	p.x[0] = x0; p.z[0] = z0;
	p.x[1] = x1; p.z[1] = z0;
	p.x[2] = x1; p.z[2] = z1;
	p.x[3] = x0; p.z[3] = z1;
	p.y[0] = p.y[1] = p.y[2] = p.y[3] = y;
	p.up = up;
	p.facing[1] = -up;
	return p;
}

// Four walls round a box from (x0, z0) to (x1, z1), each facing out of it, from 2 m above the water to 1 m below
static void Pillar(int x0, int z0, int x1, int z1, std::vector<AlienWaysPolygon> *out)
{
	out->push_back(Wall(x0, z0, x0, z1, -2000, 1000, -1.0f, 0.0f));
	out->push_back(Wall(x1, z0, x1, z1, -2000, 1000, 1.0f, 0.0f));
	out->push_back(Wall(x0, z0, x1, z0, -2000, 1000, 0.0f, -1.0f));
	out->push_back(Wall(x0, z1, x1, z1, -2000, 1000, 0.0f, 1.0f));
}

static int RoomAt(AvPxWaterEdges const &e, double x, double z)
{
	return AvPxWaterRooms_At(e.rooms, e.area, x, z);
}

static AvPxWaterArea Hall()
{
	AvPxWaterArea area = Pool(100);

	area.xMax = 10000;
	return area;
}

static AvPxWaterBox Box(long long xMin, long long zMin, long long xMax, long long zMax)
{
	AvPxWaterBox box;

	box.xMin = xMin;
	box.zMin = zMin;
	box.xMax = xMax;
	box.zMax = zMax;
	return box;
}

// ONE WALL across the pool at x 2000, facing +x: one line, a standing wall, the pool cut in two rooms
static void OneWall()
{
	printf("One wall across the pool at x 2000, facing +x\n");

	std::vector<AlienWaysPolygon> polygons = { Wall(2000, -1000, 2000, 5000, -2000, 1000, 1.0f, 0.0f) };
	AvPxWaterEdges e;

	AvPxWaterEdges_Make(polygons, Pool(), -5000, &e);
	Check(e.cut.lines.size() == 1 && e.cut.counts.looked == 1, "one polygon looked at, one line");

	AvPxWaterEdgeLine const &line = e.cut.lines[0];

	Check(line.x0 == 2000.0 && line.x1 == 2000.0 && line.z0 == 5000.0 && line.z1 == -1000.0,
		"its ends at (2000, 5000) and (2000, -1000): where it meets the still water, in the order that puts its open water above 0");
	Check(Near(line.facing[0], 1.0) && Near(line.facing[1], 0.0) && Near(line.facing[2], 0.0) && line.runPerRise == 0.0 && !line.eitherSide,
		"its facing +x, as stored; a standing wall's run per rise is 0");

	AvPxWaterNearest n;

	Check(AvPxWaterCut_Nearest(e.cut, 2500.0, 2000.0, &n) && Near(n.distance, 500.0) && n.line == 0 && n.runPerRise == 0.0, "at x 2500: 500 in front of it");
	Check(AvPxWaterCut_Nearest(e.cut, 1700.0, 2000.0, &n) && Near(n.distance, -300.0), "at x 1700: 300 behind it");
	Check(AvPxWaterCut_Nearest(e.cut, 2000.0, 6000.0, &n) && Near(n.distance, 1000.0), "past its end, at (2000, 6000): 1000 from that end");
	Check(AvPxWaterCut_Nearest(e.cut, 5900.0, 2000.0, &n) && Near(n.distance, 3900.0), "at x 5900: 3900, within the 4000 reach");
	Check(!AvPxWaterCut_Nearest(e.cut, 6100.0, 2000.0, &n) && n.line == -1 && n.distance == kAvPxWaterEdgeReach, "at x 6100: none within reach");
	Check(!AvPxWaterCut_Nearest(e.cut, 20000.0, 2000.0, &n) && n.line == -1, "far past the buckets: none");

	Check(e.rooms.spacing == 500 && e.rooms.cornersX == 9 && e.rooms.cornersZ == 9 && e.rooms.rooms == 2 && !e.rooms.tooMany && e.rooms.alone == 0,
		"9 x 9 corners every 500, in two rooms");
	Check(RoomAt(e, 0.0, 0.0) == 1 && RoomAt(e, 1500.0, 2000.0) == 1 && RoomAt(e, 2000.0, 2000.0) == 2 && RoomAt(e, 4000.0, 4000.0) == 2,
		"room 1 behind it, room 2 in front: the corners ON it go with +x, where the hair puts them");
	Check(e.rooms.shut == 9 && e.rooms.tests == 27, "the 9 links from x 1500 to 2000 shut, one a row; 3 links tested a row");
}

// A BEACH: a slope from y -1000 at x 0 to y 1000 at x 4000, facing up and towards +x, meets the still water at x 2000. As the water rises by h, the
// line climbs the beach by 2h towards -x, away from the open water: a run per rise of -2
static void Beach()
{
	printf("A beach meets the water at x 2000, its run per rise -2\n");

	AlienWaysPolygon slope;

	memset(&slope, 0, sizeof(slope));
	slope.corners = 4;
	slope.x[0] = 0;    slope.y[0] = -1000; slope.z[0] = 0;
	slope.x[1] = 0;    slope.y[1] = -1000; slope.z[1] = 4000;
	slope.x[2] = 4000; slope.y[2] = 1000;  slope.z[2] = 4000;
	slope.x[3] = 4000; slope.y[3] = 1000;  slope.z[3] = 0;
	slope.facing[0] = 0.4472136f;
	slope.facing[1] = -0.8944272f;

	AvPxWaterCut cut;

	AvPxWaterCut_Make({ slope }, Pool(), &cut);
	Check(cut.lines.size() == 1 && Near(cut.lines[0].x0, 2000.0) && Near(cut.lines[0].x1, 2000.0), "one line, at x 2000");
	Check(Near(cut.lines[0].runPerRise, -2.0, 1e-9) && cut.lines[0].facing[0] > 0.0 && cut.lines[0].facing[1] < 0.0, "facing up and +x; run per rise -2");

	AvPxWaterNearest n;

	Check(AvPxWaterCut_Nearest(cut, 2600.0, 1000.0, &n) && Near(n.distance, 600.0) && Near(n.runPerRise, -2.0, 1e-9),
		"at x 2600: 600 in front; risen 100, its distance is 600 - 100 x -2 = 800 (the line climbed to x 1800)");

	// the same, its facing not stored: the corners' own (they go round the other way, facing down and -x), marked so
	slope.facing[0] = slope.facing[1] = 0.0f;
	AvPxWaterCut_Make({ slope }, Pool(), &cut);
	Check(cut.lines.size() == 1 && cut.lines[0].eitherSide && cut.counts.eitherSide == 1 && cut.lines[0].facing[0] < 0.0 && Near(cut.lines[0].runPerRise, 2.0, 1e-9),
		"no facing stored: the corners' own (facing down and -x here), marked as either side");
}

// AN OVERHANG: a wall leaning out over the water at -x, from x 2000 at y 1000 to x 1000 at y -1000: it meets the water at x 1500, facing -x and
// down. As the water rises by h, the line moves h / 2 towards -x, towards the open water: a run per rise of 0.5
static void Overhang()
{
	printf("An overhang over the water at -x, its run per rise 0.5\n");

	AlienWaysPolygon lean;

	memset(&lean, 0, sizeof(lean));
	lean.corners = 4;
	lean.x[0] = 2000; lean.y[0] = 1000;  lean.z[0] = 0;
	lean.x[1] = 1000; lean.y[1] = -1000; lean.z[1] = 0;
	lean.x[2] = 1000; lean.y[2] = -1000; lean.z[2] = 4000;
	lean.x[3] = 2000; lean.y[3] = 1000;  lean.z[3] = 4000;
	lean.facing[0] = -0.8944272f;
	lean.facing[1] = 0.4472136f;

	AvPxWaterCut cut;
	AvPxWaterNearest n;

	AvPxWaterCut_Make({ lean }, Pool(), &cut);
	Check(cut.lines.size() == 1 && Near(cut.lines[0].x0, 1500.0) && Near(cut.lines[0].runPerRise, 0.5, 1e-9) && cut.lines[0].facing[0] < 0.0,
		"one line at x 1500, facing -x, run per rise 0.5");
	Check(AvPxWaterCut_Nearest(cut, 1000.0, 2000.0, &n) && Near(n.distance, 500.0) && AvPxWaterCut_Nearest(cut, 1800.0, 2000.0, &n) && Near(n.distance, -300.0),
		"x 1000 is 500 in front (under the overhang), x 1800 is 300 behind");
}

// WHAT IS CUT AND WHAT ISN'T
static void WhatIsCut()
{
	printf("What is cut: only what crosses the still water, around the pool and its reach\n");

	std::vector<AlienWaysPolygon> polygons = {
		Wall(1000, 0, 1000, 4000, -2000, -500, 1.0f, 0.0f),     // all above the water: a wall that ends before it
		Wall(1500, 0, 1500, 4000, 500, 1500, 1.0f, 0.0f),       // all under the water
		Wall(2000, 0, 2000, 4000, -2000, 0, 1.0f, 0.0f),        // standing on the water: its foot on it (the water meets it)
		Wall(2500, 0, 2500, 4000, 0, 1500, 1.0f, 0.0f),         // its top at the water: under it, nothing meets it
		Flat(0, 0, 4000, 4000, 0, 1.0f),                         // lying flat on the water
		Wall(9000, 0, 9000, 4000, -2000, 1000, 1.0f, 0.0f),     // crossing it, but 5 m past the pool's edge: past the reach
		Wall(7500, 0, 7500, 4000, -2000, 1000, 1.0f, 0.0f),     // 3.5 m past it: within the reach
	};
	AvPxWaterCut cut;

	AvPxWaterCut_Make(polygons, Pool(), &cut);
	Check(cut.lines.size() == 2 && cut.lines[0].polygon == 2 && cut.lines[1].polygon == 6, "two lines: the wall standing on the water, and the one within reach");
	Check(cut.counts.looked == 7 && cut.counts.passedOver == 0 && cut.counts.touching == 0, "7 looked at; none passed over; the flat one, with no corner above the water, is no wall");

	// a triangle with one corner on the water and the rest above: it meets the water at a point
	AlienWaysPolygon touch;

	memset(&touch, 0, sizeof(touch));
	touch.corners = 3;
	touch.x[0] = 1000; touch.y[0] = 0;     touch.z[0] = 1000;
	touch.x[1] = 2000; touch.y[1] = -1000; touch.z[1] = 1000;
	touch.x[2] = 2000; touch.y[2] = -1000; touch.z[2] = 2000;
	AvPxWaterCut_Make({ touch }, Pool(), &cut);
	Check(cut.lines.empty() && cut.counts.touching == 1, "a corner on the water, the rest above: a point, no line");

	// a door's polygon, and one the game never draws: cut, and marked
	std::vector<AlienWaysPolygon> marked = { Wall(1000, 0, 1000, 4000, -2000, 1000, 1.0f, 0.0f), Wall(3000, 0, 3000, 4000, -2000, 1000, 1.0f, 0.0f) };

	marked[0].door = 3;
	marked[1].invisible = 1;
	AvPxWaterCut_Make(marked, Pool(), &cut);
	Check(cut.lines.size() == 2 && cut.lines[0].door == 3 && cut.lines[1].invisible && cut.counts.doors == 1 && cut.counts.invisible == 1,
		"a door's polygon and one never drawn are cut, and marked so");
}

// TWO POLYGONS OF ONE WALL meeting exactly on a row of corners (z 2000), at x 2250, between two columns: the link across at that row is shut by
// one of them, so no ring leaks between them
static void WallOfTwo()
{
	printf("A wall of two polygons meeting on a row of corners: no gap\n");

	std::vector<AlienWaysPolygon> polygons = { Wall(2250, -1000, 2250, 2000, -2000, 1000, 1.0f, 0.0f), Wall(2250, 2000, 2250, 5000, -2000, 1000, 1.0f, 0.0f) };
	AvPxWaterEdges e;

	AvPxWaterEdges_Make(polygons, Pool(), -5000, &e);
	Check(e.cut.lines.size() == 2 && e.rooms.rooms == 2 && e.rooms.shut == 9, "two lines; two rooms; the 9 links across x 2250 shut, the one at z 2000 too");
	Check(RoomAt(e, 2000.0, 2000.0) == 1 && RoomAt(e, 2500.0, 2000.0) == 2, "x 2000 and x 2500 at z 2000 are in two rooms");

	// a slanted side shared by two triangles: both lines end at the same place, to the last bit, whichever way round each gives the side. Worked
	// out from its (1000, -702, 1300) end, it meets the water at x 1131.1332503113326; from its other end, at 1131.1332503113324
	AlienWaysPolygon a, b;

	memset(&a, 0, sizeof(a));
	memset(&b, 0, sizeof(b));
	a.corners = b.corners = 3;
	a.x[0] = 1000; a.y[0] = -702; a.z[0] = 1300;
	a.x[1] = 1300; a.y[1] = 904;  a.z[1] = 1000;
	a.x[2] = 0;    a.y[2] = -702; a.z[2] = 0;
	b.x[0] = 1300; b.y[0] = 904;  b.z[0] = 1000;
	b.x[1] = 1000; b.y[1] = -702; b.z[1] = 1300;
	b.x[2] = 2500; b.y[2] = -702; b.z[2] = 2500;

	AvPxWaterCut cut;

	AvPxWaterCut_Make({ a, b }, Pool(), &cut);

	bool same = cut.lines.size() == 2;

	if (same)
	{
		double const ends[2][4] = { { cut.lines[0].x0, cut.lines[0].z0, cut.lines[0].x1, cut.lines[0].z1 }, { cut.lines[1].x0, cut.lines[1].z0, cut.lines[1].x1, cut.lines[1].z1 } };
		int found = 0;

		for (int i = 0; i < 2; i++)
		{
			for (int j = 0; j < 2; j++)
			{
				found += ends[0][i * 2] == ends[1][j * 2] && ends[0][i * 2 + 1] == ends[1][j * 2 + 1] ? 1 : 0;
			}
		}

		same = found == 1;
	}

	Check(same, "two triangles sharing a slanted side: their lines share one end exactly");
}

// A PILLAR in the pool, and A DOORWAY in a wall
static void PillarAndDoorway()
{
	printf("A pillar in the pool; a wall with a doorway\n");

	std::vector<AlienWaysPolygon> polygons;

	Pillar(1200, 1200, 2800, 2800, &polygons);

	AvPxWaterEdges e;
	AvPxWaterNearest n;

	AvPxWaterEdges_Make(polygons, Pool(), -5000, &e);
	Check(e.cut.lines.size() == 4 && e.rooms.rooms == 2 && e.rooms.alone == 0, "4 lines; two rooms: round it, and the 9 corners inside it");
	Check(RoomAt(e, 0.0, 0.0) == 1 && RoomAt(e, 4000.0, 4000.0) == 1 && RoomAt(e, 1500.0, 1500.0) == 2 && RoomAt(e, 2500.0, 2500.0) == 2,
		"room 1 round it, room 2 inside");
	Check(AvPxWaterCut_Nearest(e.cut, 1000.0, 2000.0, &n) && Near(n.distance, 200.0) && AvPxWaterCut_Nearest(e.cut, 1500.0, 2000.0, &n) && Near(n.distance, -300.0),
		"200 out from its side at x 1200; 300 inside it");

	// a wall at x 2000 with a doorway from z 1800 to 2200: the row at z 2000 goes through, one room
	std::vector<AlienWaysPolygon> doorway = { Wall(2000, -1000, 2000, 1800, -2000, 1000, 1.0f, 0.0f), Wall(2000, 2200, 2000, 5000, -2000, 1000, 1.0f, 0.0f) };

	AvPxWaterEdges_Make(doorway, Pool(), -5000, &e);
	Check(e.rooms.rooms == 1 && e.rooms.shut == 8 && RoomAt(e, 500.0, 500.0) == RoomAt(e, 3500.0, 3500.0), "one room through the doorway; 8 links shut");
}

// THE CALM under a roof over half the pool (x 0 to 2000, its underside at y -3000), the sky at y -5000
static void Calm()
{
	printf("The calm: a roof over half the pool\n");

	AvPxWaterCalm calm;

	AvPxWaterCalm_Make({ Flat(0, -1000, 2000, 5000, -3000, -1.0f) }, Pool(), -5000, &calm);
	Check(calm.cell == 1000 && calm.cellsX == 4 && calm.cellsZ == 4 && calm.open == 8 && calm.covered == 8, "4 x 4 cells of 1 m; 8 open, 8 covered");

	// across x, every row the same: 0; a third open, eased (7/27 of 255); two thirds (20/27); all open
	bool rows = calm.calm.size() == 16;

	for (int j = 0; rows && j < 4; j++)
	{
		rows = calm.calm[(size_t)j * 4] == 0 && calm.calm[(size_t)j * 4 + 1] == 66 && calm.calm[(size_t)j * 4 + 2] == 189 && calm.calm[(size_t)j * 4 + 3] == 255;
	}

	Check(rows, "each row across x: 0, 66, 189, 255 (each cell with the 8 around it, eased)");
	Check(Near(AvPxWaterCalm_At(calm, 500.0, 2000.0), 0.0) && Near(AvPxWaterCalm_At(calm, 3500.0, 2000.0), 1.0) &&
		Near(AvPxWaterCalm_At(calm, 2000.0, 2000.0), 0.5) && Near(AvPxWaterCalm_At(calm, -9000.0, 2000.0), 0.0),
		"read at x 500: 0; x 3500: 1; x 2000, between the middles of 66 and 189: 0.5; past the edge: the edge's");

	// a bridge (a face up) above the water over x 3000 to 4000 covers too; the pool's floor under the water, a wall, and a roof never drawn don't
	AlienWaysPolygon lid = Flat(0, 0, 4000, 4000, -4000, -1.0f);

	lid.invisible = 1;
	AvPxWaterCalm_Make({ Flat(3000, 0, 4000, 4000, -1000, 1.0f), Flat(0, 0, 4000, 4000, 1000, 1.0f), Wall(1500, 0, 1500, 4000, -2000, 1000, 1.0f, 0.0f), lid },
		Pool(), -5000, &calm);
	Check(calm.open == 12 && calm.covered == 4 && calm.calm[3] < calm.calm[0], "a bridge covers its 4 cells; the floor under the water, a wall and a lid never drawn cover none");

	// nothing over it: all open
	AvPxWaterCalm_Make({}, Pool(), -5000, &calm);
	Check(calm.open == 16 && Near(AvPxWaterCalm_At(calm, 2000.0, 2000.0), 1.0), "nothing over it: all open");

	// the water's own floor at the still water itself is never met: its lines stop 2 above it
	AvPxWaterCalm_Make({ Flat(0, 0, 4000, 4000, 0, 1.0f), Flat(0, 0, 4000, 4000, -1, -1.0f) }, Pool(), -5000, &calm);
	Check(calm.open == 16, "a floor at the still water, and a face 1 above it: under the lines' end, all open");
}

// THE CALM'S BAND (added 2026-12-06), on a strip 40 x 4 m (x 0..40000, z 0..4000): 40 x 4 cells of 1 m, their middles at 500, 1500, ... A
// roof's underside at y -3000 over x 0 to 20000 covers the cells 0 to 19 of every row. The calm a cell should have is worked out here from
// how many cells it is from the roof's edge (between cells 19 and 20), as avpx_water_edges.h (b) says: s = that many metres less half a cell,
// above 0 open and below 0 covered, and the smooth step of (s + 8000) / 16000
static AvPxWaterArea Strip()
{
	AvPxWaterArea area = Pool();

	area.xMax = 40000;
	return area;
}

static int BandByte(double s)
{
	double const t0 = (s + kAvPxWaterCalmBand / 2.0) / kAvPxWaterCalmBand, t = t0 < 0.0 ? 0.0 : (t0 > 1.0 ? 1.0 : t0);

	return (int)lround(t * t * (3.0 - 2.0 * t) * 255.0);
}

// The calm of these polygons over this area, with their own cut given, as the game makes it
static void CalmWithCut(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, AvPxWaterCalm *calm)
{
	AvPxWaterCut cut;

	AvPxWaterCut_Make(polygons, area, &cut);
	AvPxWaterCalm_Make(polygons, area, -5000, calm, nullptr, &cut);
}

static int CellOf(AvPxWaterCalm const &calm, int i, int j)
{
	return calm.calm.size() == (size_t)calm.cellsX * (size_t)calm.cellsZ && i >= 0 && i < calm.cellsX && j >= 0 && j < calm.cellsZ ?
		calm.calm[(size_t)j * (size_t)calm.cellsX + (size_t)i] : -1;
}

static void Band()
{
	printf("The calm's band: 16 m from open to covered, round the walls\n");

	AlienWaysPolygon const roof = Flat(0, -1000, 20000, 5000, -3000, -1.0f);
	AvPxWaterCalm calm;

	CalmWithCut({ roof }, Strip(), &calm);
	Check(calm.cell == 1000 && calm.cellsX == 40 && calm.cellsZ == 4 && calm.covered == 80 && calm.band == kAvPxWaterCalmBand && calm.bandShut == 0,
		"40 x 4 cells, 80 covered; made by the band, no line to go round");

	// every cell of every row as worked out from its distance to the edge
	bool rows = true;
	std::string first;

	for (int j = 0; j < 4; j++)
	{
		for (int i = 0; i < 40; i++)
		{
			int const want = BandByte(i < 20 ? -(1000.0 * (20 - i) - 500.0) : 1000.0 * (i - 19) - 500.0);

			if (CellOf(calm, i, j) != want && first.empty())
			{
				first = " (first wrong: cell " + std::to_string(i) + ", row " + std::to_string(j) + ": " + std::to_string(CellOf(calm, i, j)) + ", not " +
					std::to_string(want) + ")";
			}

			rows = rows && CellOf(calm, i, j) == want;
		}
	}

	Check(rows, "every cell: the smooth step of its distance to the roof's edge" + first);
	Check(CellOf(calm, 11, 0) == 0 && CellOf(calm, 12, 0) == 1 && CellOf(calm, 19, 0) == 116 && CellOf(calm, 20, 0) == 139 && CellOf(calm, 24, 0) == 224 &&
		CellOf(calm, 27, 0) == 254 && CellOf(calm, 28, 0) == 255, "by hand: 0 at 8.5 m under the roof, 1 at 7.5, 116 and 139 either side of the edge, "
		"224 at 4.5 m out, 254 at 7.5, 255 from 8.5");
	Check(Near(AvPxWaterCalm_At(calm, 20000.0, 2000.0), 0.5), "read at the roof's edge itself: half calm");

	// AS THE GAME MAKES IT: AvPxWaterEdges_Make gives the calm its own cut, so the level's water gets the band
	AvPxWaterEdges made;

	AvPxWaterEdges_Make({ roof }, Strip(), -5000, &made);
	Check(made.calm.band == kAvPxWaterCalmBand && made.calm.calm == calm.calm, "the edges the game makes: the same band, cell for cell");

	// A STEP ACROSS A CORNER: a roof over rows 0 and 1 alone (to z 2000). Cell (20, 1) is a step beside the covered (19, 1): 5 fifths, 500 from
	// its middle less half a cell. Cell (20, 2) is a step across the corner from it: 7 fifths, 900. Cell (21, 3) is two such steps: 14, 2300
	AvPxWaterCalm across;

	CalmWithCut({ Flat(0, -1000, 20000, 2000, -3000, -1.0f) }, Strip(), &across);
	Check(across.band == kAvPxWaterCalmBand && across.covered == 40 && CellOf(across, 20, 1) == BandByte(500.0) && CellOf(across, 20, 2) == BandByte(900.0) &&
		CellOf(across, 21, 3) == BandByte(2300.0), "a roof's corner: a step across it is 7 fifths, not 5 (139 beside it, 149 across it, 181 two across: " +
		std::to_string(CellOf(across, 20, 1)) + " " + std::to_string(CellOf(across, 20, 2)) + " " + std::to_string(CellOf(across, 21, 3)) + ")");

	// THE OLD RULE with no cut: a cell beside the edge has a third of its nine open (7/27 eased: 66), and the band isn't made
	AvPxWaterCalm old;

	AvPxWaterCalm_Make({ roof }, Strip(), -5000, &old);
	Check(old.band == 0 && old.bandTests == 0 && CellOf(old, 19, 0) == 66 && CellOf(old, 17, 0) == 0, "no cut given: the old rule (66 beside the edge, 0 two cells in)");
	AvPxWaterCut none;
	AvPxWaterCalm_Make({ roof }, Strip(), -5000, &old, nullptr, &none);
	Check(old.band == 0 && CellOf(old, 19, 0) == 66, "a cut that was never made (no buckets): the old rule too");

	// A WALL ACROSS THE STRIP at x 24300: the water behind it (cells 24 on) is a way from the roof only round the wall, and there is none. Not
	// on a cell's edge: the links joining the cells' middles (23500 and 24500 here) are the ones a line cuts, not the cells' edges (24000, 25000)
	CalmWithCut({ roof, Wall(24300, -1000, 24300, 5000, -2000, 1000, 1.0f, 0.0f) }, Strip(), &calm);
	Check(calm.band == kAvPxWaterCalmBand && calm.bandShut == 4 && CellOf(calm, 23, 0) == BandByte(3500.0) && CellOf(calm, 24, 0) == 255 &&
		CellOf(calm, 24, 3) == 255 && CellOf(calm, 30, 2) == 255, "a wall across the strip: its 4 links shut; behind it all open (255, not 224); in front as before");

	// the same wall never drawn: no wall for the band
	AlienWaysPolygon unseen = Wall(24300, -1000, 24300, 5000, -2000, 1000, 1.0f, 0.0f);

	unseen.invisible = 1;
	CalmWithCut({ roof, unseen }, Strip(), &calm);
	Check(calm.bandShut == 0 && CellOf(calm, 24, 0) == 224 && CellOf(calm, 24, 3) == 224, "the same wall, never drawn: nothing shut, 224 behind it as with no wall");

	// A WALL WITH A WAY ROUND ITS END: from z 1000 on, so row 0 passes. Cell 24 of row 3 is 3 cells along the wall, then through, then 4 to
	// the roof: 40 fifths, 7.5 m: 254, where it is 224 with no wall
	CalmWithCut({ roof, Wall(24000, 1000, 24000, 5000, -2000, 1000, 1.0f, 0.0f) }, Strip(), &calm);
	Check(calm.bandShut == 3 && CellOf(calm, 24, 0) == 224 && CellOf(calm, 24, 3) == BandByte(7500.0) && CellOf(calm, 24, 3) == 254,
		"a wall with a way round its end: row 0 as with no wall (224), row 3 the long way round (254)");

	// TWO WALLS MEETING AT A CORNER: one at x 24000 up to z 2000, one along z 2000 from x 24000 on. They close the cells 24 on of rows 0 and 1
	// off from the rest, and meet at a point the step from cell (24, 1) to cell (23, 2) would cross: no corner step slips between them
	std::vector<AlienWaysPolygon> corner = { roof, Wall(24000, -1000, 24000, 2000, -2000, 1000, 1.0f, 0.0f), Wall(24000, 2000, 41000, 2000, -2000, 1000, 0.0f, 1.0f) };

	CalmWithCut(corner, Strip(), &calm);
	Check(calm.bandShut == 18 && CellOf(calm, 24, 1) == 255 && CellOf(calm, 24, 0) == 255 && CellOf(calm, 24, 2) == 224 && CellOf(calm, 23, 1) == BandByte(3500.0),
		"two walls meeting at a corner: 18 links shut; the closed-off water all open (255, never through the corner), the water above it 224");

	// THE SAME TWICE
	AvPxWaterCalm again;

	CalmWithCut(corner, Strip(), &again);
	Check(again.calm == calm.calm && again.bandTests == calm.bandTests && again.bandShut == calm.bandShut, "made twice: the same calm and the same work");

	// PAST THE WORK ALLOWED (Tao 3): a surface 7 km by 33.4 km (7 x 33400 cells of 1 m) with walls along its whole length, each tested at about
	// 3 links a row (100,203 tests a wall): 600 of them are 60.1 million tests, and with 8 for each of the 233,912 cells the distances settle,
	// 62.0 million, under kAvPxWaterRoomMostTests (2^26, 67.1 million): the band is made. 660 are 66.1 million in the links, still under, and the
	// distances take it past (68.0 million): their own cap stops it. 700 are 70.1 million in the links alone. Past it, the old rule makes the calm
	AvPxWaterArea huge = Pool();

	huge.xMax = 7000;
	huge.zMin = -16700000;
	huge.zMax = 16700000;

	std::vector<AlienWaysPolygon> walls(600, Wall(3000, -16700000, 4000, 16700000, -2000, 1000, 1.0f, 0.0f));

	walls.push_back(Flat(0, -16700000, 7000, -16690000, -3000, -1.0f));   // a roof over the first 10 rows, so the two rules differ
	CalmWithCut(walls, huge, &calm);
	Check(calm.cellsX == 7 && calm.cellsZ == 33400 && calm.band == kAvPxWaterCalmBand && calm.bandTests <= kAvPxWaterRoomMostTests,
		"600 long walls: the band, " + std::to_string(calm.bandTests) + " tests");
	walls.insert(walls.begin(), 60, Wall(3000, -16700000, 4000, 16700000, -2000, 1000, 1.0f, 0.0f));
	CalmWithCut(walls, huge, &calm);
	AvPxWaterCalm_Make(walls, huge, -5000, &old);
	Check(calm.band == 0 && calm.bandTests > kAvPxWaterRoomMostTests && calm.calm == old.calm && old.calm.size() == 233800,
		"660: the links under the work allowed, the distances past it (" + std::to_string(calm.bandTests) + " tests), the old rule's calm, cell for cell");
	walls.insert(walls.begin(), 40, Wall(3000, -16700000, 4000, 16700000, -2000, 1000, 1.0f, 0.0f));
	CalmWithCut(walls, huge, &calm);
	AvPxWaterCalm_Make(walls, huge, -5000, &old);
	Check(calm.band == 0 && calm.bandTests > kAvPxWaterRoomMostTests && calm.calm == old.calm && old.calm.size() == 233800,
		"700: past the work allowed (" + std::to_string(calm.bandTests) + " tests), the old rule's calm, cell for cell");
}

// TOO MANY ROOMS: little pillars, each round two corners (every 100 here), and the room round them all. 255 is kept for a corner in no module,
// and for one walled in alone
static void TooManyRooms()
{
	printf("Rooms: at most 254; a corner walled in alone is in none\n");

	AvPxWaterArea area = Pool(100);
	std::vector<AlienWaysPolygon> polygons;
	AvPxWaterEdges e;

	// 253 pillars, each round the corners (x, z) and (x + 100, z), 13 to a row 300 apart, the rows 200 apart: the water round them joins up
	for (int k = 0; k < 253; k++)
	{
		int const x = 300 * (k % 13) + 100, z = 200 * (k / 13) + 100;

		Pillar(x - 40, z - 40, x + 140, z + 40, &polygons);
	}

	AvPxWaterEdges_Make(polygons, area, -5000, &e);
	Check(e.rooms.cornersX == 41 && e.rooms.rooms == 254 && !e.rooms.tooMany && e.rooms.alone == 0 && RoomAt(e, 0.0, 0.0) == 1 &&
		RoomAt(e, 100.0, 100.0) == 2 && RoomAt(e, 200.0, 100.0) == 2 && RoomAt(e, 1600.0, 3900.0) == 254 && RoomAt(e, 1700.0, 3900.0) == 254,
		"253 pillars round two corners each: 254 rooms, the water round them all room 1, the first pillar's two corners room 2, the last's (at 1600, 3900) 254");

	std::vector<AlienWaysPolygon> more = polygons;

	Pillar(3400 - 40, 3900 - 40, 3400 + 140, 3900 + 40, &more);
	AvPxWaterEdges_Make(more, area, -5000, &e);
	Check(e.rooms.rooms == 255 && e.rooms.tooMany && RoomAt(e, 100.0, 100.0) == 0 && RoomAt(e, 0.0, 0.0) == 0, "254 of them: 255 rooms, past 254: every corner is room 0");

	// past the cap, a corner walled in alone (one more pillar, round the single corner (2800, 3900)) stays in no room: only a room's corners
	// become room 0
	std::vector<AlienWaysPolygon> morePlusOne = more;

	Pillar(2800 - 40, 3900 - 40, 2800 + 40, 3900 + 40, &morePlusOne);
	AvPxWaterEdges_Make(morePlusOne, area, -5000, &e);
	Check(e.rooms.rooms == 255 && e.rooms.tooMany && e.rooms.alone == 1 && RoomAt(e, 2800.0, 3900.0) == kAvPxWaterRoomOutside &&
		RoomAt(e, 100.0, 100.0) == 0 && RoomAt(e, 0.0, 0.0) == 0,
		"and past the cap, a corner walled in alone stays in no room (255) while every room's corner is room 0");

	// one pillar more round one corner alone, in a gap of the row z 3900: it takes no room, so the count stays
	std::vector<AlienWaysPolygon> lone = polygons;

	Pillar(3400 - 40, 3900 - 40, 3400 + 40, 3900 + 40, &lone);
	AvPxWaterEdges_Make(lone, area, -5000, &e);
	Check(e.rooms.rooms == 254 && !e.rooms.tooMany && e.rooms.alone == 1 && e.rooms.single == 0 && RoomAt(e, 3400.0, 3900.0) == kAvPxWaterRoomOutside &&
		RoomAt(e, 3500.0, 3900.0) == 1 && RoomAt(e, 1600.0, 3900.0) == 254,
		"and one round a single corner: in no room (255), the count still 254, the water beside it still room 1");

	// 254 pillars round one corner each, as the test before this rule had them (16 to a row, 200 apart): no rooms but the water round them
	std::vector<AlienWaysPolygon> singles;

	for (int k = 0; k < 254; k++)
	{
		int const x = 200 * (k % 16) + 100, z = 200 * (k / 16) + 100;

		Pillar(x - 40, z - 40, x + 40, z + 40, &singles);
	}

	AvPxWaterEdges_Make(singles, area, -5000, &e);
	Check(e.rooms.rooms == 1 && !e.rooms.tooMany && e.rooms.alone == 254 && RoomAt(e, 100.0, 100.0) == kAvPxWaterRoomOutside && RoomAt(e, 0.0, 0.0) == 1,
		"254 pillars round one corner each: one room, 254 corners walled in alone, each in no room (they took the rooms past 254 before)");
}

// A ROOM OF ONE CORNER is in no room only when it is WALLED IN: its four links all there and all shut by lines. Alone for any other reason (the
// surface's edge beside it, or its neighbours in no module: water that can be seen), it is a room of its own, as before
static void OneCornerRooms()
{
	printf("A room of one corner: in no room only when walled in\n");

	AvPxWaterArea area = Pool(100);
	AvPxWaterEdges e;

	// a pillar round the corner (2000, 2000), in the middle: four lines round it
	std::vector<AlienWaysPolygon> middle;

	Pillar(2000 - 40, 2000 - 40, 2000 + 40, 2000 + 40, &middle);
	AvPxWaterEdges_Make(middle, area, -5000, &e);
	Check(e.rooms.rooms == 1 && e.rooms.alone == 1 && e.rooms.single == 0 && RoomAt(e, 2000.0, 2000.0) == kAvPxWaterRoomOutside && RoomAt(e, 2100.0, 2000.0) == 1,
		"a pillar round a corner in the middle: walled in, in no room; the water round it room 1");

	// a pillar round the corner (0, 2000), on the surface's edge: three links shut, and no corner past the edge to shut the fourth
	std::vector<AlienWaysPolygon> edge;

	Pillar(-40, 2000 - 40, 40, 2000 + 40, &edge);
	AvPxWaterEdges_Make(edge, area, -5000, &e);
	Check(e.rooms.rooms == 2 && e.rooms.alone == 0 && e.rooms.single == 1 && RoomAt(e, 0.0, 2000.0) == 2 && RoomAt(e, 100.0, 2000.0) == 1,
		"a pillar round a corner on the surface's edge: not walled in (the edge isn't a line), a room of its own (" + std::to_string(e.rooms.rooms) +
		" rooms, " + std::to_string(e.rooms.alone) + " walled in, " + std::to_string(e.rooms.single) + " single, its room " + std::to_string(RoomAt(e, 0.0, 2000.0)) + ")");

	// a module smaller than the corners' spacing, round the corner (1000, 1000) alone, and no lines (corners every 500): its neighbours are in
	// no module, so it joins none, but nothing walls it in. Room 1, as before the rule
	std::vector<AvPxWaterBox> boxes = { Box(900, 900, 1100, 1100) };
	AvPxWaterLevelCuts level;

	level.modules = &boxes;
	AvPxWaterEdges_Make({}, Pool(), -5000, &e, level);
	Check(e.rooms.rooms == 1 && e.rooms.alone == 0 && e.rooms.single == 1 && e.rooms.outside == 80 && RoomAt(e, 1000.0, 1000.0) == 1,
		"a module round one corner alone, no lines: not walled in, its own room 1 (that water can be seen)");

	// that module with walls on two sides only: two links shut, the other two open (to corners in no module). Not walled in, either way round
	std::vector<AlienWaysPolygon> sidesX = { Wall(800, 500, 800, 1500, -2000, 1000, -1.0f, 0.0f), Wall(1200, 500, 1200, 1500, -2000, 1000, 1.0f, 0.0f) };
	std::vector<AlienWaysPolygon> sidesZ = { Wall(500, 800, 1500, 800, -2000, 1000, 0.0f, -1.0f), Wall(500, 1200, 1500, 1200, -2000, 1000, 0.0f, 1.0f) };

	AvPxWaterEdges_Make(sidesX, Pool(), -5000, &e, level);
	Check(e.rooms.rooms == 1 && e.rooms.alone == 0 && e.rooms.single == 1 && RoomAt(e, 1000.0, 1000.0) == 1,
		"and walls on its two x sides only: not walled in (its z links open), its own room 1");
	AvPxWaterEdges_Make(sidesZ, Pool(), -5000, &e, level);
	Check(e.rooms.rooms == 1 && e.rooms.alone == 0 && e.rooms.single == 1 && RoomAt(e, 1000.0, 1000.0) == 1,
		"and walls on its two z sides only: not walled in (its x links open), its own room 1");
}

// THE GAPS (a gap of 2.5 m: a corner nearer a line than 1250 is narrow) in the hall
static void Gaps()
{
	printf("The gaps: a way narrower than the gap splits a room\n");

	AvPxWaterLevelCuts level;
	AvPxWaterEdges e;

	level.gap = 2500;

	// a thin wall across the hall at x 5000 with a doorway 1 m wide (z 1500 to 2500): two rooms, split in the doorway's middle. The wide corners
	// nearest it are at x 3800 and 6200 (1300 from its ends), so the corner at x 4900 is 11 steps from the left ones and 13 from the right
	std::vector<AlienWaysPolygon> doorway = { Wall(5000, -1000, 5000, 1500, -2000, 1000, 1.0f, 0.0f), Wall(5000, 2500, 5000, 5000, -2000, 1000, 1.0f, 0.0f) };

	AvPxWaterEdges_Make(doorway, Hall(), -5000, &e);
	Check(e.rooms.rooms == 1 && e.rooms.gap == 0 && e.rooms.narrow == 0, "with no gap: one room through the doorway");
	AvPxWaterEdges_Make(doorway, Hall(), -5000, &e, level);
	Check(e.rooms.rooms == 2 && e.rooms.wallRooms == 1 && e.rooms.gap == 2500 && e.rooms.narrow > 0 && RoomAt(e, 1000.0, 2000.0) == 1 && RoomAt(e, 9000.0, 2000.0) == 2,
		"a 1 m doorway, the gap 2.5 m: two rooms (the walls alone made one)");
	Check(RoomAt(e, 4900.0, 2000.0) == 1 && RoomAt(e, 5100.0, 2000.0) == 2 && RoomAt(e, 4900.0, 1000.0) == 1 && RoomAt(e, 5100.0, 3000.0) == 2,
		"the narrow corners go to the room fewest steps away: split at the doorway, each side of the wall to its own room");

	// a doorway 2.6 m wide (z 700 to 3300): its middle is 1300 from both ends, wide, so it stays one room
	std::vector<AlienWaysPolygon> wide = { Wall(5000, -1000, 5000, 700, -2000, 1000, 1.0f, 0.0f), Wall(5000, 3300, 5000, 5000, -2000, 1000, 1.0f, 0.0f) };

	AvPxWaterEdges_Make(wide, Hall(), -5000, &e, level);
	Check(e.rooms.rooms == 1 && e.rooms.narrow > 0, "a 2.6 m doorway: one room");

	// a pillar 500 from a wall (the wall at z -50, the pillar from z 450): the gap between them is narrow, but the water round its other side joins
	// the two sides. Two rooms: the hall, and the pillar's inside (all narrow, flooded as it was)
	std::vector<AlienWaysPolygon> pillar = { Wall(-1000, -50, 11000, -50, -2000, 1000, 0.0f, 1.0f) };

	Pillar(4500, 450, 5500, 1450, &pillar);
	AvPxWaterEdges_Make(pillar, Hall(), -5000, &e, level);
	Check(e.rooms.rooms == 2 && e.rooms.wallRooms == 2 && RoomAt(e, 3000.0, 200.0) == RoomAt(e, 7000.0, 200.0) && RoomAt(e, 5000.0, 1000.0) != RoomAt(e, 5000.0, 200.0),
		"a pillar 0.5 m from a wall: the hall stays one room round it, its inside another (rooms " + std::to_string(e.rooms.rooms) + ", by the walls " + std::to_string(e.rooms.wallRooms) + "; " + std::to_string(RoomAt(e, 3000.0, 200.0)) + " " + std::to_string(RoomAt(e, 7000.0, 200.0)) + " " + std::to_string(RoomAt(e, 5000.0, 1000.0)) + " " + std::to_string(RoomAt(e, 5000.0, 200.0)) + ")");

	// a corridor 1.3 m wide (walls at z 1350 and 2650, across the hall): every corner in it is narrow and no wide one reaches it, so it is a room of
	// its own; the strips either side are 1350 from their wall at their far edges, wide there, a room each
	std::vector<AlienWaysPolygon> corridor = { Wall(-1000, 1350, 11000, 1350, -2000, 1000, 0.0f, 1.0f), Wall(-1000, 2650, 11000, 2650, -2000, 1000, 0.0f, -1.0f) };

	AvPxWaterEdges_Make(corridor, Hall(), -5000, &e, level);
	Check(e.rooms.rooms == 3 && e.rooms.wallRooms == 3 && RoomAt(e, 5000.0, 2000.0) == 2 && RoomAt(e, 5000.0, 0.0) == 1 && RoomAt(e, 5000.0, 4000.0) == 3,
		"a corridor 1.3 m wide, all narrow: a room of its own between the two strips");
}

// THE DOORS, COUNTED SHUT: a doorway 3 m wide (z 500 to 3500, so the gap leaves it open) and its door's face where it stands shut, across it
static void ShutDoors()
{
	printf("The doors, counted shut, cut the rooms\n");

	std::vector<AlienWaysPolygon> walls = { Wall(5000, -1000, 5000, 500, -2000, 1000, 1.0f, 0.0f), Wall(5000, 3500, 5000, 5000, -2000, 1000, 1.0f, 0.0f) };
	std::vector<AlienWaysPolygon> faces = { Wall(5000, 500, 5000, 3500, -2000, 1000, 1.0f, 0.0f), Flat(4000, 500, 6000, 3500, -1000, -1.0f) };
	AvPxWaterLevelCuts level;
	AvPxWaterEdges e;

	faces[0].door = 2;
	faces[1].door = 2;
	level.gap = 2500;
	AvPxWaterEdges_Make(walls, Hall(), -5000, &e, level);
	Check(e.rooms.rooms == 1 && e.doorLines.empty(), "with no door: one room");

	level.doorFaces = &faces;
	AvPxWaterEdges_Make(walls, Hall(), -5000, &e, level);
	Check(e.doorLines.size() == 1 && e.doorLines[0].door == 2 && e.doorLines[0].polygon == 0 && e.doorCounts.looked == 2 && e.cut.lines.size() == 2,
		"its standing face is cut (its door kept), its flat top isn't; the cut itself has only the walls");
	Check(e.rooms.rooms == 2 && e.rooms.wallRooms == 2 && e.rooms.shutByDoors == 30 && RoomAt(e, 1000.0, 2000.0) != RoomAt(e, 9000.0, 2000.0),
		"the shut door splits the hall: the 30 rows z 500 to 3400 (each a hair past its place) shut by it alone (" + std::to_string(e.rooms.shutByDoors) + ")");

	AvPxWaterNearest n;

	Check(AvPxWaterCut_Nearest(e.cut, 5200.0, 2000.0, &n) && Near(fabs(n.distance), sqrt(200.0 * 200.0 + 1500.0 * 1500.0)), "the shut door is no wall for the distances");
	Check(e.calm.coveredByDoors == 6 && e.calm.covered == 6, "its flat top, 1 m above the water over x 4000 to 6000, z 500 to 3500, covers the calm's 6 cells under it (" +
		std::to_string(e.calm.coveredByDoors) + ")");
}

// THE DOOR ROOF: a door's moving faces where they stand shut cover the calm under them, as a roof does; the level's own roof stays the level's
static void DoorRoof()
{
	printf("The doors, counted shut, cover the calm\n");

	AlienWaysPolygon hatch = Flat(1200, 1200, 2800, 2800, -1000, -1.0f);
	AvPxWaterCalm calm;

	hatch.door = 1;
	AvPxWaterCalm_Make({}, Pool(), -5000, &calm);
	Check(calm.open == 16 && calm.coveredByDoors == 0, "with no door's faces given: all 16 open");

	std::vector<AlienWaysPolygon> faces = { hatch };

	AvPxWaterCalm_Make({}, Pool(), -5000, &calm, &faces);
	Check(calm.open == 12 && calm.covered == 4 && calm.coveredByDoors == 4, "the shut hatch over x and z 1200 to 2800 covers the 4 cells whose middles it lies over");
	Check(AvPxWaterCalm_At(calm, 2000.0, 2000.0) < AvPxWaterCalm_At(calm, 500.0, 500.0) && Near(AvPxWaterCalm_At(calm, 3500.0, 3500.0), AvPxWaterCalm_At(calm, 500.0, 500.0)),
		"the calm under it reads less open than a corner of the pool");

	// a face under the water, a wall, a face never drawn, and a face of no door cover nothing
	AlienWaysPolygon under = Flat(1200, 1200, 2800, 2800, 500, -1.0f), wall = Wall(2000, 0, 2000, 4000, -2000, 1000, 1.0f, 0.0f);
	AlienWaysPolygon unseen = hatch, noDoor = hatch;

	under.door = 1;
	wall.door = 1;
	unseen.invisible = 1;
	noDoor.door = 0;
	faces = { under, wall, unseen, noDoor };
	AvPxWaterCalm_Make({}, Pool(), -5000, &calm, &faces);
	Check(calm.open == 16 && calm.coveredByDoors == 0, "a door's face under the water, standing as a wall, never drawn, or of no door: all open");

	// under the level's own roof: covered by the roof, not counted as the door's
	faces = { hatch };
	AvPxWaterCalm_Make({ Flat(0, 0, 4000, 4000, -3000, -1.0f) }, Pool(), -5000, &calm, &faces);
	Check(calm.open == 0 && calm.covered == 16 && calm.coveredByDoors == 0, "under the level's own roof over it all: 16 covered, none by the door alone");
}

// THE MODULES: a corner in none of their boxes is in no room (255)
static void Modules()
{
	printf("The modules: a corner in none is in no room\n");

	std::vector<AvPxWaterBox> boxes = { Box(0, 0, 2000, 4000) };
	AvPxWaterLevelCuts level;
	AvPxWaterEdges e;

	level.modules = &boxes;
	AvPxWaterEdges_Make({}, Pool(), -5000, &e, level);
	Check(e.rooms.rooms == 1 && e.rooms.outside == 36 && RoomAt(e, 2000.0, 1000.0) == 1 && RoomAt(e, 2500.0, 1000.0) == kAvPxWaterRoomOutside,
		"a box over x 0 to 2000: its 45 corners one room (its edge's in), the other 36 in none");

	boxes = { Box(0, 0, 1000, 4000), Box(3000, 0, 4000, 4000) };
	AvPxWaterEdges_Make({}, Pool(), -5000, &e, level);
	Check(e.rooms.rooms == 2 && e.rooms.outside == 27 && RoomAt(e, 1000.0, 0.0) == 1 && RoomAt(e, 4000.0, 4000.0) == 2, "two boxes apart: two rooms, nothing joins them");

	// the last column lies on the far edge (x 3800, not 4000): a box over x 3600 to 3900 holds it alone
	AvPxWaterArea shorter = Pool();

	shorter.xMax = 3800;
	boxes = { Box(3600, -100000, 3900, 100000) };
	AvPxWaterEdges_Make({}, shorter, -5000, &e, level);
	Check(e.rooms.cornersX == 9 && e.rooms.rooms == 1 && e.rooms.outside == 72 && AvPxWaterRooms_At(e.rooms, shorter, 3800.0, 0.0) == 1,
		"a box round the far edge's column alone: its 9 corners one room");

	// none, and a box the wrong way round: every corner in none
	boxes.clear();
	AvPxWaterEdges_Make({}, Pool(), -5000, &e, level);
	Check(e.rooms.rooms == 0 && e.rooms.outside == 81 && !e.rooms.tooMany && RoomAt(e, 0.0, 0.0) == kAvPxWaterRoomOutside, "no boxes: every corner in none, no rooms");
	boxes = { Box(4000, 4000, 0, 0) };
	AvPxWaterEdges_Make({}, Pool(), -5000, &e, level);
	Check(e.rooms.rooms == 0 && e.rooms.outside == 81, "a box the wrong way round holds nothing");
}

// THE TILES: the helpers for the card's stream
static void Tiles()
{
	printf("The tiles: one answer for a rectangle, never a wrong \"all the same\"\n");

	AvPxWaterEdges e;
	std::vector<AlienWaysPolygon> one = { Wall(2000, -1000, 2000, 5000, -2000, 1000, 1.0f, 0.0f) };

	AvPxWaterEdges_Make(one, Pool(), -5000, &e);

	// the wall at x 2000: a rectangle from x 2100 is 100 from it; one from x 3100 1100 (in the next bucket); one crossing it 0
	Check(!AvPxWaterCut_AnyWithin(e.cut, 2100.0, 0.0, 2500.0, 400.0, 99.0) && AvPxWaterCut_AnyWithin(e.cut, 2100.0, 0.0, 2500.0, 400.0, 100.0),
		"100 from the wall: not within 99, within 100");
	Check(!AvPxWaterCut_AnyWithin(e.cut, 3100.0, 0.0, 3200.0, 100.0, 1099.0) && AvPxWaterCut_AnyWithin(e.cut, 3100.0, 0.0, 3200.0, 100.0, 1100.0),
		"1100 from it, a bucket away: not within 1099, within 1100");
	Check(AvPxWaterCut_AnyWithin(e.cut, 1500.0, 0.0, 2500.0, 100.0, 0.0), "a rectangle the wall crosses: within 0");
	Check(!AvPxWaterCut_AnyWithin(e.cut, 20000.0, 0.0, 21000.0, 100.0, 2000.0) && AvPxWaterCut_AnyWithin(e.cut, 20000.0, 0.0, 21000.0, 100.0, 18000.0),
		"past the buckets (18000 away): every line looked at");
	Check(AvPxWaterCut_AnyWithin(e.cut, nan(""), 0.0, 100.0, 100.0, 10.0) && AvPxWaterCut_AnyWithin(e.cut, 100.0, 0.0, 0.0, 100.0, 10.0) &&
		AvPxWaterCut_AnyWithin(e.cut, 2100.0, 0.0, 2500.0, 400.0, -1.0), "no number, the wrong way round, a margin below 0: within (it can't be sure)");

	// a slanted wall along x + z = 3000: from the rectangle's corner (2000, 2000), sqrt(2) x 500 = 707.1 away
	AvPxWaterEdges slant;

	AvPxWaterEdges_Make({ Wall(0, 3000, 3000, 0, -2000, 1000, 0.7071f, 0.7071f) }, Pool(), -5000, &slant);
	Check(!AvPxWaterCut_AnyWithin(slant.cut, 2000.0, 2000.0, 2500.0, 2500.0, 707.0) && AvPxWaterCut_AnyWithin(slant.cut, 2000.0, 2000.0, 2500.0, 2500.0, 708.0),
		"a slanted wall 707.1 from the rectangle's corner: not within 707, within 708");

	// a calm made by hand: 4 x 4 cells of 1000, each row 0, 0, 255, 255. A place reads the cells floor(x / 1000 - 0.5) and the next
	AvPxWaterCalm calm;

	calm.cell = 1000;
	calm.cellsX = 4;
	calm.cellsZ = 4;
	calm.calm.assign(16, 0);

	for (int j = 0; j < 4; j++)
	{
		calm.calm[(size_t)j * 4 + 2] = calm.calm[(size_t)j * 4 + 3] = 255;
	}

	Check(AvPxWaterCalm_Uniform(calm, 0.0, 0.0, 1400.0, 4000.0) == 0 && Near(AvPxWaterCalm_At(calm, 1400.0, 2000.0), 0.0), "x 0 to 1400 reads cells 0 and 1: 0");
	Check(AvPxWaterCalm_Uniform(calm, 0.0, 0.0, 1600.0, 4000.0) == -1 && AvPxWaterCalm_At(calm, 1600.0, 2000.0) > 0.0, "to 1600 it takes cell 2 too: they differ");
	Check(AvPxWaterCalm_Uniform(calm, 2600.0, 0.0, 9000.0, 4000.0) == 255, "x 2600 on, past the map's edge: 255");
	Check(AvPxWaterCalm_Uniform(AvPxWaterCalm(), 0.0, 0.0, 100.0, 100.0) == 255 && AvPxWaterCalm_Uniform(calm, 0.0, nan(""), 100.0, 100.0) == -1 &&
		AvPxWaterCalm_Uniform(calm, 100.0, 0.0, 0.0, 100.0) == -1, "no map: 255; no number, the wrong way round: -1");

	// the rooms either side of the wall at x 2000 (corners every 500; those on it in room 2): a place reads its nearest corner, so x 1750 reads the
	// one at 2000
	Check(AvPxWaterRooms_One(e.rooms, e.area, 0.0, 0.0, 1749.0, 4000.0) == 1 && AvPxWaterRooms_One(e.rooms, e.area, 0.0, 0.0, 1750.0, 4000.0) == -1 &&
		RoomAt(e, 1750.0, 0.0) == 2, "x 0 to 1749: room 1; to 1750, where the corner at 2000 is the nearest: they differ");
	Check(AvPxWaterRooms_One(e.rooms, e.area, 2000.0, -900.0, 9000.0, 9000.0) == 2, "x 2000 on, past the edges: room 2");
	Check(AvPxWaterRooms_One(AvPxWaterRooms(), e.area, 0.0, 0.0, 100.0, 100.0) == 0 && AvPxWaterRooms_One(e.rooms, e.area, nan(""), 0.0, 100.0, 100.0) == -1 &&
		AvPxWaterRooms_One(e.rooms, e.area, 0.0, 100.0, 100.0, 0.0) == -1, "no rooms: 0; no number, the wrong way round: -1");
}

// HOSTILE NUMBERS (Tao 3)
static void Hostile()
{
	printf("Hostile numbers\n");

	AlienWaysPolygon few = Wall(1000, 0, 1000, 4000, -2000, 1000, 1.0f, 0.0f), many = few, pastBound = few, bad = few;

	few.corners = 2;
	many.corners = kAlienWaysMostCorners + 1;
	pastBound.x[0] = kAvPxRoofFarthest + 1;
	bad.corners = -5;

	AvPxWaterCut cut;

	AvPxWaterCut_Make({ few, many, pastBound, bad }, Pool(), &cut);
	Check(cut.lines.empty() && cut.counts.passedOver == 4, "2 corners, 9 corners, -5 corners, a corner past the world's bound: passed over, counted");

	AvPxWaterArea flat = Pool(), wide = Pool(), noSquare = Pool(), deep = Pool();

	flat.xMax = flat.xMin;
	wide.xMax = kAvPxRoofFarthest + 1;
	noSquare.square = 0;
	deep.y = -kAvPxRoofFarthest - 1;

	AvPxWaterEdges e;
	std::vector<AlienWaysPolygon> one = { Wall(2000, -1000, 2000, 5000, -2000, 1000, 1.0f, 0.0f) };
	bool none = true;

	for (AvPxWaterArea const &area : { flat, wide, noSquare, deep })
	{
		AvPxWaterEdges_Make(one, area, -5000, &e);
		none = none && e.cut.bucket == 0 && e.cut.lines.empty() && e.calm.cell == 0 && e.rooms.spacing == 0 && RoomAt(e, 0.0, 0.0) == 0 &&
			Near(AvPxWaterCalm_At(e.calm, 0.0, 0.0), 1.0);
	}

	Check(none, "a pool of no width, one past the world's bound, of no square, its water past the bound: nothing made, and read as none");

	AvPxWaterNearest n;

	AvPxWaterEdges_Make(one, Pool(), -5000, &e);
	Check(!AvPxWaterCut_Nearest(e.cut, nan(""), 0.0, &n) && Near(AvPxWaterCalm_At(e.calm, nan(""), 0.0), 1.0) && RoomAt(e, 0.0, nan("")) == 0,
		"a place that is no number: none, open, room 0");

	// THE LINES' CAP: 65537 short walls crossing the water, in rows 10 apart; the last left out, counted. The buckets grow to fit their caps
	std::vector<AlienWaysPolygon> lots;

	for (int k = 0; k <= kAvPxWaterEdgeMostLines; k++)
	{
		int const x = (k % 400) * 10, z = (k / 400) * 10;

		lots.push_back(Wall(x, z, x, z + 5, -100, 100, 1.0f, 0.0f));
	}

	AvPxWaterCut_Make(lots, Pool(), &cut);

	long long listed = (long long)cut.bucketLines.size();

	Check(cut.lines.size() == (size_t)kAvPxWaterEdgeMostLines && cut.counts.pastCap == 1, "65537 crossing: 65536 lines, 1 left out and counted");
	Check(listed <= kAvPxWaterEdgeMostListed && (long long)cut.bucketsX * cut.bucketsZ <= kAvPxWaterEdgeMostBuckets && cut.bucket > kAvPxWaterEdgeBucket,
		"their buckets grew past 1000 to fit " + std::to_string(listed) + " listed, under the cap");
	Check(AvPxWaterCut_Nearest(cut, 1005.0, 1002.0, &n) && Near(fabs(n.distance), 5.0), "and the nearest still found: 5 from the walls at x 1000 and 1010");

	// a big pool with small squares: its corners' spacing grows until they fit
	AvPxWaterArea big = Pool(100);

	big.xMax = 400000;
	big.zMax = 400000;
	AvPxWaterEdges_Make(one, big, -5000, &e);
	Check(e.rooms.spacing == 200 && (long long)e.rooms.cornersX * e.rooms.cornersZ <= kAvPxWaterRoomMostCorners,
		"400 x 400 m at squares of 100: corners every 200, " + std::to_string(e.rooms.cornersX) + " x " + std::to_string(e.rooms.cornersZ));

	// the gap held from 0 to kAvPxWaterRoomMostGap
	AvPxWaterLevelCuts level;

	level.gap = -5;
	AvPxWaterEdges_Make(one, Pool(), -5000, &e, level);
	Check(e.rooms.gap == 0 && e.rooms.narrow == 0 && e.rooms.rooms == 2, "a gap below 0: none");
	level.gap = 1 << 30;
	AvPxWaterEdges_Make(one, Pool(), -5000, &e, level);
	Check(e.rooms.gap == kAvPxWaterRoomMostGap && e.rooms.rooms == 2 && e.rooms.narrow == 81, "a gap of 2^30: held to 8 m (every corner narrow; the wall's two rooms stand)");
}

// THE SAME AGAIN: made twice, the same
static void Deterministic()
{
	printf("Made twice, the same\n");

	std::vector<AlienWaysPolygon> polygons;

	Pillar(1200, 1200, 2800, 2800, &polygons);
	polygons.push_back(Flat(0, 0, 2000, 4000, -3000, -1.0f));

	std::vector<AlienWaysPolygon> faces = { Wall(0, 2000, 1200, 2000, -2000, 1000, 0.0f, 1.0f) };
	std::vector<AvPxWaterBox> boxes = { Box(0, 0, 3500, 4000) };
	AvPxWaterLevelCuts level;
	AvPxWaterEdges a, b;

	level.doorFaces = &faces;
	level.modules = &boxes;
	level.gap = 1000;
	AvPxWaterEdges_Make(polygons, Pool(), -5000, &a, level);
	AvPxWaterEdges_Make(polygons, Pool(), -5000, &b, level);

	bool same = a.cut.lines.size() == b.cut.lines.size() && a.cut.bucketLines == b.cut.bucketLines && a.calm.calm == b.calm.calm && a.rooms.room == b.rooms.room &&
		a.doorLines.size() == b.doorLines.size() && a.rooms.rooms == b.rooms.rooms && a.rooms.narrow == b.rooms.narrow && a.rooms.outside == b.rooms.outside;

	for (size_t l = 0; same && l < a.cut.lines.size(); l++)
	{
		AvPxWaterEdgeLine const &p = a.cut.lines[l], &q = b.cut.lines[l];

		same = p.x0 == q.x0 && p.z0 == q.z0 && p.x1 == q.x1 && p.z1 == q.z1 && p.facing[0] == q.facing[0] && p.facing[1] == q.facing[1] &&
			p.facing[2] == q.facing[2] && p.runPerRise == q.runPerRise && p.polygon == q.polygon;
	}

	Check(same, "the lines, the buckets, the calm and the rooms (with a shut door, a module and a gap)");
}

// PLACES THAT ARE NO NUMBER, AND ENDLESS ONES (2026-12-24): every place lookup fed each, read through a volatile so the compiler can't settle the
// answers beforehand. This test is built with the game's release flags (/O2 /fp:fast): under them a number compared with itself is taken as "the
// same" whatever it is, and four of these lookups, guarded that way, read past their maps when handed a number that is none
static void PlacesThatAreNoNumber()
{
	puts("places that are no number, and endless ones");
	unsigned long long const noNumberBits = 0x7FF8000000000000ull;
	double noNumber = 0.0;
	memcpy(&noNumber, &noNumberBits, sizeof(noNumber));
	volatile double const held[3] = { noNumber, HUGE_VAL, -HUGE_VAL };
	char const *const names[3] = { "a number that is none", "an endless one", "an endless one below nothing" };
	std::vector<AlienWaysPolygon> const walls = { Wall(2000, 0, 2000, 3000, -2000, 1000, 1.0f, 0.0f) };
	AvPxWaterCut cut;
	AvPxWaterCut_Make(walls, Pool(), &cut);
	AvPxWaterCalm calm;
	AvPxWaterCalm_Make(walls, Pool(), -3000, &calm);
	AvPxWaterRooms rooms;
	AvPxWaterRooms_Make(cut, Pool(), &rooms);
	Check(cut.bucket > 0 && calm.cell > 0 && rooms.cornersX > 0, "a cut, a calm and rooms of one wall across the pool, to ask");

	for (int k = 0; k < 3; k++)
	{
		double const v = held[k];
		std::string const what = std::string(names[k]) + ": ";
		AvPxWaterNearest n;
		Check(!AvPxWaterCut_Nearest(cut, v, 1000.0, &n), what + "the nearest line to it: none");
		double const calmAt = AvPxWaterCalm_At(calm, v, 1000.0);
		Check(k == 0 ? Near(calmAt, 1.0) : (calmAt >= 0.0 && calmAt <= 1.0), what + "the calm at it: " + (k == 0 ? "open, 1" : "its nearest edge's, 0 to 1"));
		int const room = AvPxWaterRooms_At(rooms, Pool(), v, 1000.0);
		Check(k == 0 ? room == 0 : (room >= 0 && room <= kAvPxWaterRoomOutside), what + "the room at it: " + (k == 0 ? "0" : "a corner's, held inside the corners"));
		Check(AvPxWaterCut_AnyWithin(cut, v, 0.0, 1000.0, 1000.0, 100.0) || k == 2, what + "a tile's corner: any line within, as it can't be sure");
		int const uniform = AvPxWaterCalm_Uniform(calm, v, 0.0, 1000.0, 1000.0);
		Check(k == 2 ? (uniform >= -1 && uniform <= 255) : uniform == -1, what + "the calm a tile with that corner reads: " + (k == 2 ? "-1 to 255" : "-1"));
		int const one = AvPxWaterRooms_One(rooms, Pool(), v, 0.0, 1000.0, 1000.0);
		Check(k == 2 ? (one >= -1 && one <= kAvPxWaterRoomOutside) : one == -1, what + "the room a tile with that corner reads: " + (k == 2 ? "-1 or a room" : "-1"));
	}
}

int main()
{
	OneWall();
	Beach();
	Overhang();
	WhatIsCut();
	WallOfTwo();
	PillarAndDoorway();
	Calm();
	Band();
	TooManyRooms();
	OneCornerRooms();
	Gaps();
	ShutDoors();
	DoorRoof();
	Modules();
	Tiles();
	Hostile();
	PlacesThatAreNoNumber();
	Deterministic();

	printf("\n%d checks, %d failed\n", checksMade, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
