// The test for THE COVERED PART of avpx/game/weather-water/snow_area.h: the pieces of a floor that lie UNDER what covers it, which the cut keeps only when asked (for
// water under cover; snow never asks). What must hold: asking for them changes NOTHING else (the open pieces, the cover edges and the cut flags are the same to the
// bit with and without); open and covered together are the floor (their areas add up to the floor's, less the slivers the cut drops); a floor wholly under a roof
// has no open piece and is all covered; the ground under a kerb resting on the floor is no covered piece; a floor given no snow for passing a cap has none; and
// without the asking nothing is kept. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check
// failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "snow_area.h"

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

// A flat floor facing up: a rectangle from (x0, z0) to (x1, z1) at height y (mm, y down)
static FloodSnowFloorView Floor(int x0, int z0, int x1, int z1, int y)
{
	FloodSnowFloorView f = {};

	f.module = 0;
	f.corners = 4;
	f.x[0] = x0; f.z[0] = z0;
	f.x[1] = x1; f.z[1] = z0;
	f.x[2] = x1; f.z[2] = z1;
	f.x[3] = x0; f.z[3] = z1;

	for (int k = 0; k < 4; k++)
	{
		f.y[k] = y;
	}

	f.faceX = 0;
	f.faceY = -1000;
	f.faceZ = 0;
	return f;
}

// A flat thing lying over the floors: a rectangle at height y, as the cut takes an occluder (its plane, its box, two triangles the turn positive)
static SnowArea::Occluder Over(float x0, float z0, float x1, float z1, float y)
{
	SnowArea::Occluder o;
	float const corners[4][2] = { { x0, z0 }, { x1, z0 }, { x1, z1 }, { x0, z1 } };
	int const order[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };

	o.nx = 0.0;
	o.ny = 1.0;
	o.nz = 0.0;
	o.d = (double)y;
	o.area = (x1 - x0) * (z1 - z0);
	o.up = 1.0f;
	o.low[0] = x0;
	o.low[1] = z0;
	o.high[0] = x1;
	o.high[1] = z1;

	for (int t = 0; t < 2; t++)
	{
		float tri[6];

		for (int k = 0; k < 3; k++)
		{
			tri[2 * k] = corners[order[t][k]][0];
			tri[2 * k + 1] = corners[order[t][k]][1];
		}

		if (SnowArea::Turn(tri[0], tri[1], tri[2], tri[3], tri[4], tri[5]) < 0.0f)
		{
			float const sx = tri[2], sz = tri[3];

			tri[2] = tri[4];
			tri[3] = tri[5];
			tri[4] = sx;
			tri[5] = sz;
		}

		o.tris.insert(o.tris.end(), tri, tri + 6);
	}

	return o;
}

// The area of some pieces, mm2
static double AreaOfAll(std::vector<FloodSnow::SnowPoly> const &pieces, int from, int to)
{
	double all = 0.0;

	for (int i = from; i < to; i++)
	{
		all += (double)fabsf(SnowArea::AreaOf(pieces[(size_t)i]));
	}

	return all;
}

// Two lists of pieces the same to the bit
static bool SamePieces(std::vector<FloodSnow::SnowPoly> const &a, std::vector<FloodSnow::SnowPoly> const &b)
{
	if (a.size() != b.size())
	{
		return false;
	}

	for (size_t i = 0; i < a.size(); i++)
	{
		if (a[i].n != b[i].n || memcmp(a[i].x, b[i].x, sizeof(float) * (size_t)a[i].n) != 0 || memcmp(a[i].z, b[i].z, sizeof(float) * (size_t)a[i].n) != 0)
		{
			return false;
		}
	}

	return true;
}

// Everything the cut gives besides the covered part is the same in two results
static bool SameBesidesCovered(SnowArea::Area const &a, SnowArea::Area const &b)
{
	bool same = SamePieces(a.pieces, b.pieces) && a.start == b.start && a.cut == b.cut && a.edges.size() == b.edges.size();

	for (size_t e = 0; same && e < a.edges.size(); e++)
	{
		same = memcmp(&a.edges[e], &b.edges[e], sizeof(a.edges[e])) == 0;
	}

	return same;
}

static bool Near(double a, double b, double within)
{
	return fabs(a - b) <= within;
}

int main()
{
	double const whole = 4000.0 * 4000.0;   // a floor 4 m by 4 m
	double const slivers = 4.0 * 50.0 * 8.0;   // what the cut may drop: a few pieces under its least area (50 mm2 each)

	printf("a deck over half a floor\n");
	{
		std::vector<FloodSnowFloorView> const floors = { Floor(0, 0, 4000, 4000, 0) };
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f) };
		SnowArea::Area plain, asked;
		SnowArea::Stats plainStats, askedStats;

		SnowArea::Build(floors.data(), 1, over, &plain, &plainStats);
		SnowArea::Build(floors.data(), 1, over, &asked, &askedStats, nullptr, true);
		Check(plain.covered.empty() && plain.coveredStart.empty() && plainStats.coveredPieces == 0, "not asked: no covered piece is kept, and no list of where they start");
		Check(SameBesidesCovered(plain, asked) && plainStats.cuts == askedStats.cuts && plainStats.pieces == askedStats.pieces && plainStats.coverEdges == askedStats.coverEdges,
			"asked: the open pieces, their starts, the cut flags and the cover edges are the same to the bit as without");
		Check(asked.coveredStart.size() == 2 && asked.coveredStart[0] == 0 && asked.coveredStart[1] == (int)asked.covered.size() && askedStats.coveredPieces == (int)asked.covered.size() && !asked.covered.empty(),
			"asked: the floor's covered pieces are kept, with where they start and end");

		double const open = AreaOfAll(asked.pieces, 0, (int)asked.pieces.size()), under = AreaOfAll(asked.covered, 0, (int)asked.covered.size());
		Check(Near(under, 2000.0 * 4000.0, slivers) && Near(open, whole - 2000.0 * 4000.0, slivers), "the covered part is the deck's shadow on the floor (2 m by 4 m) and the open part the rest");
		Check(Near(open + under, whole, slivers), "open and covered together are the floor");

		bool inShadow = true;

		for (FloodSnow::SnowPoly const &p : asked.covered)
		{
			for (int k = 0; k < p.n; k++)
			{
				inShadow = inShadow && p.x[k] >= 999.0f && p.x[k] <= 3001.0f && p.z[k] >= -1.0f && p.z[k] <= 4001.0f && p.n <= SnowArea::kMostCorners;
			}
		}

		Check(inShadow, "every covered piece lies in the shadow and on the floor, with no more corners than a piece may have");
	}

	printf("a beam across a floor\n");
	{
		std::vector<FloodSnowFloorView> const floors = { Floor(0, 0, 4000, 4000, 0) };
		std::vector<SnowArea::Occluder> const over = { Over(-500.0f, 1800.0f, 4500.0f, 2200.0f, -500.0f) };
		SnowArea::Area plain, asked;
		SnowArea::Stats stats;

		SnowArea::Build(floors.data(), 1, over, &plain, nullptr);
		SnowArea::Build(floors.data(), 1, over, &asked, &stats, nullptr, true);
		double const open = AreaOfAll(asked.pieces, 0, (int)asked.pieces.size()), under = AreaOfAll(asked.covered, 0, (int)asked.covered.size());
		Check(SameBesidesCovered(plain, asked), "the open pieces are the same to the bit with and without the asking");
		Check(Near(under, 4000.0 * 400.0, slivers) && Near(open + under, whole, slivers), "the covered part is the beam's shadow (4 m by 40 cm), and with the open part it is the floor");
	}

	printf("two things over one floor, one over the other\n");
	{
		// a deck and a beam that cross: the part under both is covered once, not twice
		std::vector<FloodSnowFloorView> const floors = { Floor(0, 0, 4000, 4000, 0) };
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f), Over(-500.0f, 1800.0f, 4500.0f, 2200.0f, -500.0f) };
		SnowArea::Area asked;

		SnowArea::Build(floors.data(), 1, over, &asked, nullptr, nullptr, true);
		double const open = AreaOfAll(asked.pieces, 0, (int)asked.pieces.size()), under = AreaOfAll(asked.covered, 0, (int)asked.covered.size());
		Check(Near(under, 2000.0 * 4000.0 + 2000.0 * 400.0, 2.0 * slivers) && Near(open + under, whole, 2.0 * slivers), "the covered pieces do not overlap: the crossing is counted once, and open and covered are the floor");
	}

	printf("a floor wholly under a roof, beside one under the sky\n");
	{
		std::vector<FloodSnowFloorView> const floors = { Floor(0, 0, 4000, 4000, 0), Floor(10000, 0, 14000, 4000, 0) };
		std::vector<SnowArea::Occluder> const over = { Over(-500.0f, -500.0f, 4500.0f, 4500.0f, -3000.0f) };
		SnowArea::Area asked;

		SnowArea::Build(floors.data(), 2, over, &asked, nullptr, nullptr, true);
		Check(asked.cut.size() == 2 && asked.cut[0] == 1 && asked.start[0] == asked.start[1], "the room's floor is cut and has no open piece");
		Check(asked.coveredStart.size() == 3 && Near(AreaOfAll(asked.covered, asked.coveredStart[0], asked.coveredStart[1]), whole, slivers), "all of it is covered");
		Check(asked.cut[1] == 0 && asked.coveredStart[1] == asked.coveredStart[2], "the floor under the sky is not cut and has no covered piece");
	}

	printf("a kerb resting on the floor\n");
	{
		// the kerb's top is a floor of its own, 50 mm over the big one: it cuts the big floor (the seam's rule), but under it is the kerb, not a place for water
		std::vector<FloodSnowFloorView> const floors = { Floor(0, 0, 4000, 4000, 0), Floor(1000, 1000, 2000, 2000, -50) };
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, 1000.0f, 2000.0f, 2000.0f, -50.0f) };
		SnowArea::Area asked;
		SnowArea::Stats stats;

		SnowArea::Build(floors.data(), 2, over, &asked, &stats, nullptr, true);
		Check(asked.cut[0] == 1 && Near(AreaOfAll(asked.pieces, asked.start[0], asked.start[1]), whole - 1000.0 * 1000.0, slivers), "the big floor is cut round the kerb, as before");
		Check(asked.coveredStart[0] == asked.coveredStart[1] && stats.coveredUnderGround > 0, "the ground under the kerb is no covered piece, and it is counted");
	}

	printf("a floor past a cap\n");
	{
		// more things over one floor than the cut looks at: the floor gets no snow, and no covered piece either
		std::vector<FloodSnowFloorView> const floors = { Floor(0, 0, 4000, 4000, 0) };
		std::vector<SnowArea::Occluder> over;

		for (int k = 0; k <= SnowArea::kMostCandidates; k++)
		{
			over.push_back(Over(100.0f, 100.0f, 200.0f, 200.0f, -1000.0f - (float)k));
		}

		SnowArea::Area asked;
		SnowArea::Stats stats;

		SnowArea::Build(floors.data(), 1, over, &asked, &stats, nullptr, true);
		Check(stats.noSnowFloors == 1 && asked.pieces.empty() && asked.covered.empty() && asked.coveredStart.size() == 2 && asked.coveredStart[1] == 0, "given no snow, and no covered piece");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
