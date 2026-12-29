// The test for avpx/game/weather-water/water_floor_walls.h: A WALL'S FOOT CUTS THE PIECE IT STANDS ON, its geometry. What must hold: a wall face's foot is its
// lowest edge seen from above, a leaning face's too, and its top its highest corner; a face that is no face gives no foot; a foot's segment crosses a piece
// where it lies inside it, and not where it lies outside or ends before it; a piece cut by a line is two convex parts that make the whole; and an edge is open
// where no foot lies along it within the root of 2, so a doorway between two walls is open and a wall 2 mm off the edge blocks nothing. Written 2026-12-29
// for the AvP port. tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any check failed. It
// runs none of the game.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "water_floor_walls.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static bool Near(double a, double b, double within)
{
	return fabs(a - b) <= within;
}

static AvPxWallFace Wall(std::vector<double> const &corners, bool door = false)
{
	AvPxWallFace f;

	f.corners = (int)(corners.size() / 3);
	f.door = door;

	for (int k = 0; k < f.corners && k < kAvPxWallCorners; k++)
	{
		f.x[k] = corners[(size_t)k * 3];
		f.y[k] = corners[(size_t)k * 3 + 1];
		f.z[k] = corners[(size_t)k * 3 + 2];
	}

	return f;
}

static AvPxWallPiece Square(double x0, double z0, double x1, double z1)
{
	AvPxWallPiece p;

	p.n = 4;
	p.x[0] = x0; p.z[0] = z0;
	p.x[1] = x1; p.z[1] = z0;
	p.x[2] = x1; p.z[2] = z1;
	p.x[3] = x0; p.z[3] = z1;
	return p;
}

static double Area(AvPxWallPiece const &p)
{
	double twice = 0.0;

	for (int k = 1; k + 1 < p.n; k++)
	{
		twice += (p.x[k] - p.x[0]) * (p.z[k + 1] - p.z[0]) - (p.x[k + 1] - p.x[0]) * (p.z[k] - p.z[0]);
	}

	return fabs(twice) * 0.5;
}

static AvPxWallFoot Foot(double x0, double z0, double x1, double z1, double y = 0.0, bool door = false)
{
	AvPxWallFoot f;

	f.x0 = x0; f.z0 = z0; f.y0 = y;
	f.x1 = x1; f.z1 = z1; f.y1 = y;
	f.top = y - 3000.0;
	f.door = door;
	return f;
}

int main()
{
	printf("a wall face's foot and top\n");
	{
		AvPxWallFoot foot;

		Check(AvPxWalls_FootOf(Wall({ 0, -3000, 0, 1000, -3000, 0, 1000, 0, 0, 0, 0, 0 }), &foot) && foot.y0 == 0.0 && foot.y1 == 0.0 && foot.top == -3000.0
			&& ((foot.x0 == 1000.0 && foot.x1 == 0.0) || (foot.x0 == 0.0 && foot.x1 == 1000.0)), "an upright wall 3 m high: its foot the bottom edge, at y 0, its top -3000");
		Check(AvPxWalls_FootOf(Wall({ 0, 0, 0, 1000, 0, 0, 1000, -3000, 500, 0, -3000, 500 }), &foot) && foot.y0 == 0.0 && foot.z0 == 0.0 && foot.z1 == 0.0 && foot.top == -3000.0,
			"a wall that leans 500 mm over its height: its foot is still its lowest edge, z 0");
		Check(AvPxWalls_FootOf(Wall({ 0, 0, 0, 1000, 0, 0, 1000, -3000, 0, 0, -3000, 0 }, true), &foot) && foot.door, "a door's moving face: a foot, said as a door's");

		AvPxWallFace noNumber = Wall({ 0, 0, 0, 1000, 0, 0, 1000, -3000, 0 });

		noNumber.y[1] = NAN;
		Check(!AvPxWalls_FootOf(noNumber, &foot) && !AvPxWalls_FootOf(Wall({ 0, 0, 0, 1000, 0, 0 }), &foot) && !AvPxWalls_FootOf(Wall({ 5, 0, 5, 5, -100, 5, 5, -200, 5 }), &foot),
			"a face that is no face: a corner that is no number, two corners, or no edge with a length seen from above: no foot");
	}

	printf("a foot across a piece\n");
	{
		AvPxWallPiece const cell = Square(0, 0, 1000, 1000);
		double ax = 0.0, az = 0.0, bx = 0.0, bz = 0.0;

		Check(AvPxWalls_FootAt(Foot(-500, 500, 1500, 500), cell, &ax, &az, &bx, &bz) == kAvPxWallAcross && Near(ax, 0.0, 1e-9) && Near(bx, 1000.0, 1e-9) && Near(az, 500.0, 1e-9),
			"a wall right across the cell: inside it from x 0 to 1000");
		Check(AvPxWalls_FootAt(Foot(-500, 500, 500, 500), cell, &ax, &az, &bx, &bz) == kAvPxWallAcross && Near(ax, 0.0, 1e-9) && Near(bx, 500.0, 1e-9), "a wall that ends in the cell's middle: inside it to x 500");
		Check(AvPxWalls_FootAt(Foot(-500, 1500, 1500, 1500), cell, &ax, &az, &bx, &bz) == kAvPxWallNotThere && AvPxWalls_FootAt(Foot(-900, 500, -100, 500), cell, &ax, &az, &bx, &bz) == kAvPxWallNotThere,
			"a wall beside the cell, or one that ends before it: not there");
	}

	printf("a foot on a piece's side is on it; one at its corner is not there\n");
	{
		AvPxWallPiece const cell = Square(0, 0, 1000, 1000);
		double ax = 0.0, az = 0.0, bx = 0.0, bz = 0.0;

		Check(AvPxWalls_FootAt(Foot(-500, 0, 1500, 0), cell, &ax, &az, &bx, &bz) == kAvPxWallOnASide && Near(ax, 0.0, 1e-9) && Near(bx, 1000.0, 1e-9)
			&& AvPxWalls_FootAt(Foot(1000, -500, 1000, 1500), cell, &ax, &az, &bx, &bz) == kAvPxWallOnASide, "a wall exactly along a side of the cell: on that side, along all of it");
		Check(AvPxWalls_FootAt(Foot(-500, 1, 1500, 1), cell, &ax, &az, &bx, &bz) == kAvPxWallOnASide && AvPxWalls_FootAt(Foot(-500, -1, 1500, -1), cell, &ax, &az, &bx, &bz) == kAvPxWallOnASide,
			"a wall 1 mm inside or 1 mm outside, along a side: within rounding of the side, so on it");
		Check(AvPxWalls_FootAt(Foot(-500, 2, 1500, 2), cell, &ax, &az, &bx, &bz) == kAvPxWallAcross && AvPxWalls_FootAt(Foot(-500, -2, 1500, -2), cell, &ax, &az, &bx, &bz) == kAvPxWallNotThere,
			"2 mm inside, along a side: across the cell; 2 mm outside: not there (past the rounding)");
		Check(AvPxWalls_FootAt(Foot(-500, 1500, 1500, -500), cell, &ax, &az, &bx, &bz) == kAvPxWallAcross && AvPxWalls_FootAt(Foot(1000, 1000, 2000, 2000), cell, &ax, &az, &bx, &bz) == kAvPxWallNotThere,
			"a wall corner to corner crosses; one that only touches the cell's corner is not there");
	}

	printf("a piece cut by a line\n");
	{
		AvPxWallPiece left, right;

		Check(AvPxWalls_CutByLine(Square(0, 0, 1000, 1000), 0, 0, 1000, 1000, &left, &right) && Near(Area(left), 5.0e5, 1e-6) && Near(Area(right), 5.0e5, 1e-6),
			"a cell cut corner to corner: two halves of half a square metre");
		Check(AvPxWalls_CutByLine(Square(0, 0, 1000, 1000), 0, 300, 1000, 317, &left, &right) && Near(Area(left) + Area(right), 1.0e6, 1e-6), "a cell cut one degree off the grid: two parts making the whole");
		Check(!AvPxWalls_CutByLine(Square(0, 0, 1000, 1000), 0, 1500, 1000, 1500, &left, &right) && left.n == 4 && right.n == 0, "a line that misses the cell: no cut, the cell whole");
		Check(!AvPxWalls_CutByLine(Square(0, 0, 1000, 1000), 0, 1000, 1000, 1000, &left, &right), "a line along the cell's side: no cut");
		Check(!AvPxWalls_CutByLine(Square(0, 0, 1000, 1000), 0, 1, 1000, 1, &left, &right) && left.n == 4, "a line 1 mm inside the cell's side: no cut, the cell whole (its two corners within rounding of the line are on it)");
	}

	printf("where a wall stands on an edge\n");
	{
		std::vector<AvPxWallFoot> feet = { Foot(0, 500.5, 400, 500.5) };
		int standing = 0, doors = 0;

		Check(Near(AvPxWalls_OpenAlong(0, 500, 1000, 500, 0, 1000, feet, &standing, &doors), 600.0, 1e-9) && standing == 1 && doors == 0,
			"a wall half a millimetre off the edge over its first 400 mm: 600 mm open, one wall standing on it");
		feet.push_back(Foot(600, 500, 1000, 500, 0.0, true));
		Check(Near(AvPxWalls_OpenAlong(0, 500, 1000, 500, 0, 1000, feet, &standing, &doors), 200.0, 1e-9) && standing == 2 && doors == 1,
			"a doorway: walls either side, the gap 400 to 600 open (200 mm), one of the two a door's");
		Check(Near(AvPxWalls_OpenAlong(0, 500, 1000, 500, 0, 1000, { Foot(0, 502, 1000, 502) }, &standing), 1000.0, 1e-9) && standing == 0,
			"a wall 2 mm off the edge (over the root of 2): it stands on none of it");
		Check(Near(AvPxWalls_OpenAlong(0, 500, 1000, 500, 0, 1000, { Foot(0, 501.41, 1000, 501.41) }), 0.0, 1e-9), "1.41 mm off: it stands on all of it");
	}

	printf("a piece that is no piece, and a cut that runs out of room\n");
	{
		AvPxWallPiece tooMany = Square(0, 0, 1000, 1000), left, right;
		double ax = 0.0, az = 0.0, bx = 0.0, bz = 0.0;
		bool ranOut = true;

		tooMany.n = kAvPxWallPieceCorners + 1;
		Check(!AvPxWalls_CutByLine(tooMany, 0, 500, 1000, 500, &left, &right, &ranOut) && left.n == tooMany.n && right.n == 0 && !ranOut && AvPxWalls_FootAt(Foot(-500, 500, 1500, 500), tooMany, &ax, &az, &bx, &bz) == kAvPxWallNotThere,
			"a piece said to have more corners than a piece holds: no piece, neither cut nor crossed, given back as it came");

		// a piece of 24 corners round a circle, its first corner cut off: the larger part would need 25
		AvPxWallPiece round;

		round.n = kAvPxWallPieceCorners;

		for (int k = 0; k < round.n; k++)
		{
			round.x[k] = 1000.0 * cos(6.283185307179586 * k / round.n);
			round.z[k] = 1000.0 * sin(6.283185307179586 * k / round.n);
		}

		Check(AvPxWalls_CutByLine(round, 990, -1000, 990, 1000, &left, &right, &ranOut) && ranOut, "a piece of 24 corners with one corner cut off: the larger part runs out of room, and says so");
		Check(AvPxWalls_CutByLine(Square(0, 0, 1000, 1000), 0, 500, 1000, 500, &left, &right, &ranOut) && !ranOut, "a square cut in two: no part runs out of room");
	}

	printf("how far a foot hangs\n");
	{
		Check(Near(AvPxWalls_Hangs(Foot(0, 0, 1000, 0, -5.0), 500, 0, 0.0), 5.0, 1e-9) && Near(AvPxWalls_Hangs(Foot(0, 0, 1000, 0, 20.0), 500, 0, 0.0), -20.0, 1e-9),
			"a foot 5 mm over the floor hangs 5 mm; one 20 mm under it, -20");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
