// The test for avpx/game/weather-water/rock_bodies.h: THE BOULDER AND THE CLIFF. Rock faces that share a corner are one rock; a rock no taller than
// kAvPxBoulderMost is a boulder (its faces join the ground as one sheet of snow), a taller one is a cliff (all of it walls). Checked: faces that share a corner
// are one rock and faces that share none are two; a chain of faces is one rock through the faces between; a rock exactly at the line is a boulder and one a unit
// taller is a cliff; a tall rock made of short faces is a cliff, every face of it; a short face that shares a corner with a cliff is the cliff's; a face that
// can't be read is no rock's; a great many faces are grouped without looking at every pair; and a place's distance to a face is its distance to the plane over
// the face and to the nearest edge beside it. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if
// any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "rock_bodies.h"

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

// A face's corners, kept so the pointers handed to the grouping stay good
struct Face
{
	int corners;
	int x[8], y[8], z[8];
};

// A three-cornered face
static Face Triangle(int x0, int y0, int z0, int x1, int y1, int z1, int x2, int y2, int z2)
{
	Face f = {};
	f.corners = 3;
	f.x[0] = x0; f.y[0] = y0; f.z[0] = z0;
	f.x[1] = x1; f.y[1] = y1; f.z[1] = z1;
	f.x[2] = x2; f.y[2] = y2; f.z[2] = z2;
	return f;
}

static AvPxRockBodies Group(std::vector<Face> const &faces)
{
	std::vector<AvPxRockFaceCorners> views;

	for (Face const &f : faces)
	{
		views.push_back({ f.corners, f.x, f.y, f.z });
	}

	return AvPxRock_Group(views.data(), views.size());
}

static void TestFacesThatShareACornerAreOneRock()
{
	printf("Faces that share a corner are one rock:\n");

	// two faces of a boulder 2 m tall that share an edge (y grows down: -2000 is its top), and a third, 10 m off, that shares nothing
	std::vector<Face> const faces = {
		Triangle(0, 0, 0, 1000, 0, 0, 500, -2000, 500),
		Triangle(1000, 0, 0, 1000, 0, 1000, 500, -2000, 500),
		Triangle(10000, 0, 0, 11000, 0, 0, 10500, -1000, 500),
	};
	AvPxRockBodies const bodies = Group(faces);

	Check(bodies.top.size() == 2, "three faces, two of them sharing corners: two rocks");
	Check(bodies.rockOf[0] == bodies.rockOf[1] && bodies.rockOf[0] != bodies.rockOf[2], "the two that share are one rock, the third is its own");
	Check(bodies.rockOf[0] == 0 && bodies.rockOf[2] == 1, "the rocks are numbered in the order their first face comes");
	Check(AvPxRock_Height(bodies, 0) == 2000 && AvPxRock_Height(bodies, 1) == 1000, "each rock's height is from its highest corner to its lowest");
	Check(bodies.faces[0] == 2 && bodies.faces[1] == 1, "and each knows how many faces it has");
	Check(AvPxRock_FaceIsABoulders(bodies, 0) && AvPxRock_FaceIsABoulders(bodies, 1) && AvPxRock_FaceIsABoulders(bodies, 2), "all three are boulders' faces");

	// the same corner in x and z but another height is another corner: no rock
	std::vector<Face> const apart = {
		Triangle(0, 0, 0, 1000, 0, 0, 500, -2000, 500),
		Triangle(0, -1, 0, -1000, -1, 0, -500, -2000, 500),
	};

	Check(Group(apart).top.size() == 2, "a corner a unit higher is another corner: two rocks");
}

static void TestAChainIsOneRock()
{
	printf("A chain of faces is one rock:\n");

	// five faces in a row, each sharing one corner with the next only; handed over out of order, so the first and the last meet only through the middle
	std::vector<Face> chain;
	int const order[5] = { 0, 4, 2, 1, 3 };

	for (int k : order)
	{
		chain.push_back(Triangle(k * 1000, 0, 0, (k + 1) * 1000, 0, 0, k * 1000 + 500, -500, 500));
	}

	AvPxRockBodies const bodies = Group(chain);
	bool one = bodies.top.size() == 1;

	for (size_t i = 0; i < chain.size(); i++)
	{
		one = one && bodies.rockOf[i] == 0;
	}

	Check(one, "five faces joined corner to corner, in any order, are one rock");
	Check(bodies.faces.size() == 1 && bodies.faces[0] == 5, "of five faces");
}

static void TestTheLine()
{
	printf("The line between a boulder and a cliff:\n");

	std::vector<Face> const atTheLine = { Triangle(0, 0, 0, 1000, 0, 0, 500, -kAvPxBoulderMost, 500) };
	std::vector<Face> const overIt = { Triangle(0, 0, 0, 1000, 0, 0, 500, -kAvPxBoulderMost - 1, 500) };

	Check(AvPxRock_FaceIsABoulders(Group(atTheLine), 0), "a rock exactly as tall as the line is a boulder");
	Check(!AvPxRock_FaceIsABoulders(Group(overIt), 0), "a rock a unit taller is a cliff");

	// a cliff 7 m tall made of seven faces of 1 m each, one over the other, each sharing its top corner with the next one's foot
	std::vector<Face> tall;

	for (int k = 0; k < 7; k++)
	{
		tall.push_back(Triangle(0, -k * 1000, 0, 1000, -k * 1000, 0, 0, -(k + 1) * 1000, 0));
	}

	AvPxRockBodies const cliff = Group(tall);
	bool noneABoulders = cliff.top.size() == 1 && AvPxRock_Height(cliff, 0) == 7000;

	for (size_t i = 0; i < tall.size(); i++)
	{
		noneABoulders = noneABoulders && !AvPxRock_FaceIsABoulders(cliff, i);
	}

	Check(noneABoulders, "a tall rock made of short faces is a cliff, every face of it");

	// a short face that shares a corner with that cliff's foot is the cliff's too
	tall.push_back(Triangle(1000, 0, 0, 2000, 0, 0, 1500, -500, 500));
	AvPxRockBodies const joined = Group(tall);

	Check(joined.top.size() == 1 && !AvPxRock_FaceIsABoulders(joined, tall.size() - 1), "a short face that shares a corner with a cliff is the cliff's");
}

static void TestWhatCannotBeRead()
{
	printf("Faces that can't be read (a level's list is outside input):\n");

	Face const good = Triangle(0, 0, 0, 1000, 0, 0, 500, -1000, 500);
	std::vector<AvPxRockFaceCorners> const views = {
		{ 3, good.x, good.y, good.z },
		{ 2, good.x, good.y, good.z },        // too few corners
		{ 9, good.x, good.y, good.z },        // more than the most
		{ -4, good.x, good.y, good.z },       // a number under 0
		{ 3, nullptr, good.y, good.z },       // no array
		{ 3, good.x, good.y, good.z },        // the first one again: the same rock
	};
	AvPxRockBodies const bodies = AvPxRock_Group(views.data(), views.size());

	Check(bodies.rockOf.size() == 6 && bodies.rockOf[1] == -1 && bodies.rockOf[2] == -1 && bodies.rockOf[3] == -1 && bodies.rockOf[4] == -1, "too few corners, too many, under 0 or no array: no rock's");
	Check(!AvPxRock_FaceIsABoulders(bodies, 1) && !AvPxRock_FaceIsABoulders(bodies, 4), "and so no boulder's: it stays a wall");
	Check(bodies.top.size() == 1 && bodies.rockOf[0] == 0 && bodies.rockOf[5] == 0, "the two that can be read are one rock");
	Check(!AvPxRock_FaceIsABoulders(bodies, 99), "a face number past the list is no boulder's");
	Check(AvPxRock_Height(bodies, -1) == 0 && AvPxRock_Height(bodies, 7) == 0, "a rock number that is none has no height");
	Check(AvPxRock_Group(nullptr, 5).top.empty() && AvPxRock_Group(views.data(), 0).rockOf.empty(), "no list, or an empty one: no rocks");

	// the farthest corners a level can hold: the height is worked out wide, so it does not wrap round
	Face const huge = Triangle(0, 2147483647, 0, 1000, -2147483647 - 1, 0, 500, 0, 500);
	std::vector<AvPxRockFaceCorners> const hugeView = { { 3, huge.x, huge.y, huge.z } };
	AvPxRockBodies const hugeBodies = AvPxRock_Group(hugeView.data(), 1);

	Check(AvPxRock_Height(hugeBodies, 0) == 4294967295ll && !AvPxRock_FaceIsABoulders(hugeBodies, 0), "a face from the lowest number to the highest is 4294967295 tall: a cliff");
}

static void TestManyFaces()
{
	printf("A great many faces:\n");

	// 200,000 faces: 100,000 boulders of two faces each, 10 m apart. Looking at every pair would be 20,000,000,000 looks; by the corners' table it is done at once
	std::vector<Face> faces;
	faces.reserve(200000);

	for (int k = 0; k < 100000; k++)
	{
		int const x = (k % 1000) * 10000, z = (k / 1000) * 10000;

		faces.push_back(Triangle(x, 0, z, x + 1000, 0, z, x + 500, -1500, z + 500));
		faces.push_back(Triangle(x + 1000, 0, z, x + 1000, 0, z + 1000, x + 500, -1500, z + 500));
	}

	AvPxRockBodies const bodies = Group(faces);
	bool paired = bodies.top.size() == 100000;

	for (size_t k = 0; paired && k < 100000; k++)
	{
		paired = bodies.rockOf[2 * k] == (int)k && bodies.rockOf[2 * k + 1] == (int)k;
	}

	Check(paired, "200,000 faces in 100,000 pairs: 100,000 rocks, each pair one");
}

static void TestTheDistanceToAFace()
{
	printf("A place's distance to a face:\n");

	// a square face lying flat at y 0, 1 m a side
	int const x[4] = { 0, 1000, 1000, 0 }, y[4] = { 0, 0, 0, 0 }, z[4] = { 0, 0, 1000, 1000 };

	Check(fabs(AvPxRock_FaceDistance2(4, x, y, z, 500.0, -300.0, 500.0) - 90000.0) < 0.001, "300 over its middle: 300 from it");
	Check(fabs(AvPxRock_FaceDistance2(4, x, y, z, 500.0, 300.0, 500.0) - 90000.0) < 0.001, "300 under its middle: 300 too");
	Check(fabs(AvPxRock_FaceDistance2(4, x, y, z, 500.0, 0.0, 500.0)) < 0.001, "on it: 0");
	Check(fabs(AvPxRock_FaceDistance2(4, x, y, z, 1400.0, 0.0, 500.0) - 160000.0) < 0.001, "400 out past an edge, level with it: 400");
	Check(fabs(AvPxRock_FaceDistance2(4, x, y, z, 1300.0, -400.0, 500.0) - 250000.0) < 0.001, "300 out past an edge and 400 over it: 500");
	Check(fabs(AvPxRock_FaceDistance2(4, x, y, z, 1300.0, 0.0, 1400.0) - 250000.0) < 0.001, "past a corner, 300 one way and 400 the other: 500");

	// the same square with its corners going round the other way reads the same
	int const xBack[4] = { 0, 0, 1000, 1000 }, zBack[4] = { 0, 1000, 1000, 0 };

	Check(fabs(AvPxRock_FaceDistance2(4, xBack, y, zBack, 500.0, -300.0, 500.0) - 90000.0) < 0.001 && fabs(AvPxRock_FaceDistance2(4, xBack, y, zBack, 1400.0, 0.0, 500.0) - 160000.0) < 0.001,
	      "its corners going round the other way: the same distances");

	// a steep face, 66 degrees from flat (the plane 2 m up over 890 mm along x): a place 400 straight off its middle, along the way it looks
	int const sx[4] = { 0, 0, 890, 890 }, sy[4] = { -2000, -2000, 0, 0 }, sz[4] = { 0, 1000, 1000, 0 };
	double const length = sqrt(2000.0 * 2000.0 + 890.0 * 890.0);
	double const nx = 2000.0 / length, ny = -890.0 / length;   // the way it looks: out along x and up (y grows down)

	Check(fabs(sqrt(AvPxRock_FaceDistance2(4, sx, sy, sz, 445.0 + 400.0 * nx, -1000.0 + 400.0 * ny, 500.0)) - 400.0) < 0.01, "a steep face: 400 off its middle along the way it looks is 400");

	// what can't be read, and a face of no area
	Check(AvPxRock_FaceDistance2(2, x, y, z, 0.0, 0.0, 0.0) > 1.0e29 && AvPxRock_FaceDistance2(9, x, y, z, 0.0, 0.0, 0.0) > 1.0e29 && AvPxRock_FaceDistance2(4, nullptr, y, z, 0.0, 0.0, 0.0) > 1.0e29,
	      "too few corners, too many or no array: as far as can be");

	int const lx[3] = { 0, 1000, 2000 }, ly[3] = { 0, 0, 0 }, lz[3] = { 0, 0, 0 };

	Check(fabs(AvPxRock_FaceDistance2(3, lx, ly, lz, 500.0, -300.0, 0.0) - 90000.0) < 0.001, "three corners in a line (no area): the distance to the line");

	double const notANumber = sqrt(-1.0);

	Check(!(AvPxRock_FaceDistance2(4, x, y, z, notANumber, 0.0, 500.0) <= 160000.0), "a place that is no number is never within reach");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);

	TestFacesThatShareACornerAreOneRock();
	TestAChainIsOneRock();
	TestTheLine();
	TestWhatCannotBeRead();
	TestManyFaces();
	TestTheDistanceToAFace();

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	puts("All checks passed");
	return 0;
}
