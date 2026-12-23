// The test for avpx/game/weather-water/flood_snow_view.h: THE STEPS. Where two floors meet at a small step the ground's mesh has two open edges lying on one
// another seen from above, a little apart in height. JoinSteps joins them with a skirt when they are a step; the last stitch (StitchOpenEdges) makes them one
// edge when they are a seam. A pair that is neither stays OPEN, and an open edge is outline: the snow comes down to the floor along it as a groove, and a pool
// of water dived to its floor round it. Checked: a step at both ends gets a skirt; a pair past a seam's height at ONE end only gets one too (until 2026-12-23
// it was neither a step nor a seam and stayed open); a seam at both ends is left to the stitch, which closes it; two floors that cross past a seam's height
// each way get none; a drop past kRimDrop at either end gets none; and after the two passes together no pair within kRimDrop is left open, whatever its two
// heights. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none
// of the game.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "flood_snow_view.h"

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

static FloodSnowCorner Corner(float x, float y, float z)
{
	FloodSnowCorner c = {};
	c.x = x;
	c.y = y;
	c.z = z;
	c.u = 1.0f;
	c.v = FloodSnow::kRimFar;
	return c;
}

// Two floors of a metre square side by side, meeting along x = 1000: the first at y 0, the second lower by lowerAtNear where z is 0 and by lowerAtFar where z
// is 1000 (y grows down; under 0: higher). Each is two triangles with its own corners, turning the same way seen from above, so the edge between them is two
// open edges on one another
static FloodSnow::SnowMesh TwoFloors(float lowerAtNear, float lowerAtFar)
{
	FloodSnow::SnowMesh mesh;

	mesh.corners = {
		Corner(0.0f, 0.0f, 0.0f), Corner(1000.0f, 0.0f, 0.0f), Corner(1000.0f, 0.0f, 1000.0f), Corner(0.0f, 0.0f, 1000.0f),
		Corner(1000.0f, lowerAtNear, 0.0f), Corner(2000.0f, lowerAtNear, 0.0f), Corner(2000.0f, lowerAtFar, 1000.0f), Corner(1000.0f, lowerAtFar, 1000.0f),
	};
	mesh.indices = { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 };
	return mesh;
}

// how many of the mesh's open edges lie along the line x = 1000 (the edge between the two floors). A skirt's own two ends are open edges too, standing straight
// up at one place each (a corner over a corner): they have no length seen from above and are not counted
static int OpenBetween(FloodSnow::SnowMesh const &mesh)
{
	std::vector<FloodSnow::SnowOpenEdge> open;
	int count = 0;

	FloodSnow::FindOpenEdges(mesh, &open);

	for (FloodSnow::SnowOpenEdge const &o : open)
	{
		count += (fabsf(mesh.corners[o.a].x - 1000.0f) < 0.5f && fabsf(mesh.corners[o.b].x - 1000.0f) < 0.5f && fabsf(mesh.corners[o.a].z - mesh.corners[o.b].z) > 1.0f) ? 1 : 0;
	}

	return count;
}

struct Joined
{
	int openAfterSteps, openAfterStitch;
	long long skirts, stitched;
};

static Joined Join(float lowerAtNear, float lowerAtFar)
{
	FloodSnow::SnowMesh mesh = TwoFloors(lowerAtNear, lowerAtFar);
	FloodSnow::SnowFineStats stats;
	std::vector<int> const madeByFloor = { 0, 0, 0, 0, 1, 1, 1, 1 };
	std::vector<FloodSnow::SnowSkirt> skirts;
	Joined j = {};

	FloodSnow::JoinSteps(&mesh, &stats, madeByFloor, &skirts);
	j.openAfterSteps = OpenBetween(mesh);
	FloodSnow::StitchOpenEdges(&mesh, &stats);
	j.openAfterStitch = OpenBetween(mesh);
	j.skirts = stats.stepSkirts;
	j.stitched = stats.stitchedEdges;
	return j;
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);

	printf("Two floors as they are made: two open edges between them\n");
	Check(OpenBetween(TwoFloors(100.0f, 100.0f)) == 2, "before any pass the edge between the two floors is two open edges, one of each");

	printf("\nA step at both ends\n");
	{
		Joined const j = Join(100.0f, 100.0f);
		Check(j.skirts == 1 && j.openAfterSteps == 0, "10 cm lower at both ends: one skirt, and no open edge left between them");
		Joined const up = Join(-100.0f, -100.0f);
		Check(up.skirts == 1 && up.openAfterSteps == 0, "10 cm higher at both ends: the same");
		Joined const just = Join(6.0f, 6.0f);
		Check(just.skirts == 1 && just.openAfterSteps == 0, "6 mm at both ends (just past a seam's height): a skirt");
	}

	printf("\nPast a seam's height at one end only (it stayed open before)\n");
	{
		Joined const j = Join(4.0f, 6.0f);
		Check(j.skirts == 1 && j.openAfterSteps == 0, "4 mm at one end and 6 mm at the other: a skirt, nothing left open");
		Joined const other = Join(6.0f, 4.0f);
		Check(other.skirts == 1 && other.openAfterSteps == 0, "6 mm and 4 mm, the other way round: the same");
		Joined const level = Join(0.0f, 30.0f);
		Check(level.skirts == 1 && level.openAfterSteps == 0, "level at one end and 30 mm lower at the other (a ramp's foot): a skirt");
		Joined const side = Join(-4.0f, 6.0f);
		Check(side.skirts == 1 && side.openAfterSteps == 0, "4 mm higher at one end (within a seam's height: no side) and 6 mm lower at the other: a skirt");
	}

	printf("\nA seam at both ends is the stitch's\n");
	{
		Joined const j = Join(3.0f, 3.0f);
		Check(j.skirts == 0 && j.openAfterSteps == 2, "3 mm at both ends: no skirt");
		Check(j.stitched >= 1 && j.openAfterStitch == 0, "and the last stitch makes the two edges one: nothing left open");
		Joined const edge = Join(5.0f, 5.0f);
		Check(edge.skirts == 0 && edge.openAfterStitch == 0, "exactly a seam's height at both ends: the stitch's still, closed");
	}

	printf("\nWhat is no step\n");
	{
		Joined const crossing = Join(-100.0f, 100.0f);
		Check(crossing.skirts == 0 && crossing.openAfterStitch == 2, "10 cm higher at one end and 10 cm lower at the other (two floors that cross): no skirt, left open");
		Joined const drop = Join(100.0f, 500.0f);
		Check(drop.skirts == 0 && drop.openAfterStitch == 2, "past kRimDrop at one end: a drop, no skirt (a rim, the outline's)");
		Joined const far = Join(500.0f, 500.0f);
		Check(far.skirts == 0 && far.openAfterStitch == 2, "past kRimDrop at both: no skirt");
	}

	printf("\nNo pair within kRimDrop on one side is left open, whatever its two heights\n");
	{
		int left = 0, tried = 0;

		for (float atNear = 0.0f; atNear <= 12.0f; atNear += 0.5f)
		{
			for (float atFar = 0.0f; atFar <= 12.0f; atFar += 0.5f)
			{
				tried++;
				left += Join(atNear, atFar).openAfterStitch != 0 ? 1 : 0;
			}
		}

		Check(left == 0, "every pair from 0 to 12 mm at each end, half a millimetre at a time (" + std::to_string(tried) + " of them): each is closed by a skirt or by the stitch");
	}

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	puts("All checks passed");
	return 0;
}
