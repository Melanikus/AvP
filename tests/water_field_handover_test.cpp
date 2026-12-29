// The test for avpx/game/weather-water/water_field_handover.h: THE PLACES, HANDED TO THE RULE OF NEIGHBOURS.
// What must hold: a part's edge on its cell's square is a stretch of its place on that side, at its plane's heights; what stands on the line between two
// cells is handed once, from whichever cell lists it; the maker's edges between two places are handed as edges inside a cell; an open edge inside a cell
// is handed to the first place met going out from it (a floor under a brink, a floor across a seam), with what stands on it, or, with nothing met,
// carried onto the cell's side as a stretch; a place's ceiling is told by its area (a table is not a room's ceiling, a slab under a higher ceiling is,
// anything left open leaves the place open); whatever the field gives that names no place or is no number is refused alone (Tao 3); and the work is
// counted first. Written 2026-12-29 for the AvP port. The program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "water_field_handover.h"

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

static long long const kPlenty = std::numeric_limits<long long>::max();
static int const kPlusX = 0, kMinusX = 1, kPlusZ = 2, kMinusZ = 3;

// a map of `across` cells of 1 m in a row from 0, 0
static AvPxPlacesMap Map(int across)
{
	AvPxPlacesMap m;

	m.originX = 0;
	m.originZ = 0;
	m.cell = 1000;
	m.cellsX = across;
	m.cellsZ = 1;
	return m;
}

// a part: the rectangle x0..x1, z0..z1 seen from above (its sides: 0 along z0, 1 along x1, 2 along z1, 3 along x0), at y = y0 + slopeX x + slopeZ z
static AvPxFieldPart Part(double x0, double z0, double x1, double z1, double y0, int face = 0, double slopeX = 0.0, double slopeZ = 0.0)
{
	AvPxFieldPart p;

	p.face = face;
	p.poly.n = 4;
	p.poly.x[0] = x0; p.poly.z[0] = z0;
	p.poly.x[1] = x1; p.poly.z[1] = z0;
	p.poly.x[2] = x1; p.poly.z[2] = z1;
	p.poly.x[3] = x0; p.poly.z[3] = z1;
	p.planeY = y0;
	p.planeX = slopeX;
	p.planeZ = slopeZ;
	return p;
}

// a place of one part in a cell, added to a field: its number
static int32_t Add(AvPxFieldMade *f, int cell, AvPxFieldPart part)
{
	AvPxFieldPlace place;
	int32_t const number = (int32_t)f->places.size();
	double const area = (part.poly.x[1] - part.poly.x[0]) * (part.poly.z[2] - part.poly.z[1]);
	double const mx = 0.5 * (part.poly.x[0] + part.poly.x[1]), mz = 0.5 * (part.poly.z[1] + part.poly.z[2]);

	part.place = number;
	place.cell = cell;
	place.area = area;
	place.ground = part.planeY + part.planeX * mx + part.planeZ * mz;
	place.firstPart = (int32_t)f->parts.size();
	place.partCount = 1;
	f->parts.push_back(part);
	f->places.push_back(place);
	return number;
}

static AvPxFieldOnEdge Stand(int32_t part, int edge, float from, float to, double top, double foot, int32_t face, int32_t door = -1)
{
	AvPxFieldOnEdge on;

	on.part = part;
	on.edge = edge;
	on.from = from;
	on.to = to;
	on.top = top;
	on.foot = foot;
	on.face = face;
	on.door = door;
	return on;
}

// a flat face (a floor or a ceiling) over the rectangle at a height
static AvPxPlacesFace Flat(double x0, double z0, double x1, double z1, double y)
{
	AvPxPlacesFace f;

	f.corners = 4;
	f.x[0] = x0; f.z[0] = z0; f.y[0] = y;
	f.x[1] = x1; f.z[1] = z0; f.y[1] = y;
	f.x[2] = x1; f.z[2] = z1; f.y[2] = y;
	f.x[3] = x0; f.z[3] = z1; f.y[3] = y;
	return f;
}

// every cell's near list naming every face given
static std::vector<std::vector<int> > Near(int cells, size_t faces)
{
	std::vector<int> all;

	for (size_t f = 0; f < faces; f++)
	{
		all.push_back((int)f);
	}

	return std::vector<std::vector<int> >((size_t)cells, all);
}

static bool Hand(int across, AvPxFieldMade const &field, std::vector<AvPxPlacesFace> const &flats, AvPxHanded *out)
{
	return AvPxHandover_Make(Map(across), field, flats, Near(across, flats.size()), kPlenty, out);
}

static bool Near1(double a, double b)
{
	return fabs(a - b) < 0.01;
}

int main()
{
	printf("the places handed to the rule of neighbours\n");

	// 1. a floor over a whole cell: a stretch on each of its four sides, at its height; open to the sky
	{
		AvPxFieldMade field;
		AvPxHanded out;

		Add(&field, 0, Part(0.0, 0.0, 1000.0, 1000.0, 0.0));

		bool const ok = Hand(1, field, {}, &out);
		AvPxPairsPlace const &p = ok && !out.places.empty() ? out.places[0] : AvPxPairsPlace();
		bool sides = true;

		for (int s = 0; s < 4; s++)
		{
			sides = sides && p.side[s].size() == 1 && p.side[s][0].from == 0.0f && p.side[s][0].to == 1000.0f && p.side[s][0].yFrom == 0.0 && p.side[s][0].yTo == 0.0;
		}

		Check(ok && out.places.size() == 1 && p.cell == 0 && sides && out.stretches == 4, "a floor over a whole cell: a stretch of the whole side on each of its four sides, at its height");
		Check(ok && !p.roofed && out.placesOpen == 1 && out.openStretches == 0 && out.insides.empty(), "open to the sky, and nothing open inside the cell");
	}

	// 2. a sloping floor: its stretches carry its plane's heights
	{
		AvPxFieldMade field;
		AvPxHanded out;

		Add(&field, 0, Part(0.0, 0.0, 1000.0, 1000.0, 0.0, 0, -0.5, 0.0));   // (rising toward +x: 500 mm higher at x 1000)

		bool const ok = Hand(1, field, {}, &out);
		AvPxPairsPlace const &p = ok ? out.places[0] : AvPxPairsPlace();

		Check(ok && p.side[kPlusX].size() == 1 && p.side[kPlusX][0].yFrom == -500.0 && p.side[kPlusX][0].yTo == -500.0 && p.side[kMinusX][0].yFrom == 0.0,
			"a floor rising 500 mm toward +x: its +x stretch at -500, its -x stretch at 0");
		Check(ok && p.side[kPlusZ].size() == 1 && p.side[kPlusZ][0].yFrom == 0.0 && p.side[kPlusZ][0].yTo == -500.0, "and its +z stretch runs from 0 to -500 along the side");
	}

	// 3. a floor that ends inside its cell, with nothing beyond it there: its open edge, carried onto the cell's side, is a stretch there
	{
		AvPxFieldMade field;
		AvPxHanded out;

		Add(&field, 0, Part(0.0, 0.0, 500.0, 1000.0, 0.0));

		bool const ok = Hand(1, field, {}, &out);
		AvPxPairsPlace const &p = ok ? out.places[0] : AvPxPairsPlace();

		Check(ok && p.side[kPlusZ].size() == 1 && p.side[kPlusZ][0].to == 500.0f && out.stretches == 3, "a floor over half a cell: its own stretches on three sides, on +z only to 500");
		Check(ok && out.openStretches == 1 && out.openToASide == 1 && p.side[kPlusX].size() == 1 && p.side[kPlusX][0].from == 0.0f && p.side[kPlusX][0].to == 1000.0f,
			"its end inside the cell meets nothing going out, and is carried onto the +x side as a stretch of the whole side");
	}

	// 4. a ledge over a floor of the same cell, and a parapet on its brink
	{
		AvPxFieldMade field;
		AvPxHanded out;
		int32_t const floor = Add(&field, 0, Part(0.0, 0.0, 1000.0, 1000.0, 0.0));
		int32_t const ledge = Add(&field, 0, Part(0.0, 0.0, 400.0, 1000.0, -2000.0, 1));

		bool ok = Hand(1, field, {}, &out);

		Check(ok && out.insides.size() == 1 && out.insides[0].a == ledge && out.insides[0].b == floor && out.insides[0].length == 1000.0f && out.openAcross == 1,
			"a ledge over a floor of the same cell: its brink is an edge inside the cell to the floor under it, as long as the brink");
		Check(ok && out.insides.size() == 1 && out.insides[0].aFrom == -2000.0 && out.insides[0].aTo == -2000.0 && out.insides[0].bFrom == 0.0 && out.insides[0].on.empty(),
			"at the ledge's height and the floor's, with nothing standing on it");

		field.onEdges.push_back(Stand(1, 1, 0.0f, 1000.0f, -3000.0, -2000.0, 9));   // (a parapet 1 m high along the brink: the ledge part's side along x 400)
		ok = Hand(1, field, {}, &out);
		Check(ok && out.insides.size() == 1 && out.insides[0].on.size() == 1 && out.insides[0].on[0].from == 0.0f && out.insides[0].on[0].to == 1000.0f && out.insides[0].on[0].top == -3000.0,
			"a parapet on the brink goes with the edge, as what stands on it");
	}

	// 5. a seam a few mm off inside a cell: each floor's open edge meets the other
	{
		AvPxFieldMade field;
		AvPxHanded out;

		Add(&field, 0, Part(0.0, 0.0, 500.0, 1000.0, 0.0));
		Add(&field, 0, Part(504.0, 0.0, 1000.0, 1000.0, 0.0));

		bool const ok = Hand(1, field, {}, &out);

		Check(ok && out.insides.size() == 2 && out.openAcross == 2 && out.openToASide == 0, "two floors 4 mm apart inside a cell: each one's edge meets the other across the seam (handed from both: it errs wet)");
	}

	// 6. what stands on the line between two cells, listed in either cell's part: handed once
	{
		AvPxFieldMade field;
		AvPxHanded out;

		Add(&field, 0, Part(0.0, 0.0, 1000.0, 1000.0, 0.0));
		Add(&field, 1, Part(1000.0, 0.0, 2000.0, 1000.0, 0.0));
		field.onEdges.push_back(Stand(1, 3, 0.0f, 1000.0f, -3000.0, 0.0, 7));   // (the high cell's part, its side along x 1000: the near lists put the wall there)

		bool ok = Hand(2, field, {}, &out);

		Check(ok && out.walls.size() == 1 && out.walls[0].cell == 1 && out.walls[0].side == kMinusX && out.walls[0].from == 0.0f && out.walls[0].to == 1000.0f && out.wallsOnSides == 1,
			"a wall on the line between two cells, listed only in the high cell: handed from there, on its -x side, the whole side");

		field.onEdges.push_back(Stand(0, 1, 0.0f, 1000.0f, -3000.0, 0.0, 7));   // (the same face, listed in the low cell's part too)
		ok = Hand(2, field, {}, &out);
		Check(ok && out.walls.size() == 1 && out.walls[0].cell == 0 && out.walls[0].side == kPlusX, "listed in both: handed once, from the low cell's +x side");

		field.onEdges.push_back(Stand(0, 1, 0.0f, 400.0f, -100.0, 0.0, 8));   // (another face on the same side: a kerb)
		ok = Hand(2, field, {}, &out);
		Check(ok && out.walls.size() == 2, "and another face on the same side is its own wall");
	}

	// 7. the maker's edge between two places of a cell
	{
		AvPxFieldMade field;
		AvPxHanded out;
		AvPxFieldBetween between;
		AvPxFieldStands stand;

		Add(&field, 0, Part(0.0, 0.0, 500.0, 1000.0, 0.0));
		Add(&field, 0, Part(500.0, 0.0, 1000.0, 1000.0, 0.0));
		between.a = 0;
		between.b = 1;
		between.x0 = 500.0; between.z0 = 0.0; between.x1 = 500.0; between.z1 = 1000.0;
		stand.from = 0.0f;
		stand.to = 400.0f;
		stand.top = -2500.0;
		stand.foot = 0.0;
		between.on.push_back(stand);
		field.between.push_back(between);

		bool const ok = Hand(1, field, {}, &out);

		Check(ok && out.betweens == 1 && out.insides.size() == 1 && out.insides[0].a == 0 && out.insides[0].b == 1 && out.insides[0].length == 1000.0f && out.insides[0].on.size() == 1
			&& out.insides[0].on[0].to == 400.0f, "the maker's edge between two places is an edge inside the cell, with what stands on it");
		Check(ok && out.openStretches == 0, "and the two parts' edges along it are not open (each lies along the other)");
	}

	// 8. a place's ceiling, by its area
	{
		AvPxFieldMade field;
		AvPxHanded out;

		Add(&field, 0, Part(0.0, 0.0, 1000.0, 1000.0, 0.0, 0));

		std::vector<AvPxPlacesFace> flats = { Flat(0.0, 0.0, 1000.0, 1000.0, 0.0), Flat(0.0, 0.0, 1000.0, 1000.0, -2500.0) };

		Check(Hand(1, field, flats, &out) && out.places[0].roofed && Near1(out.places[0].room, 2500.0) && out.placesRoofed == 1, "a room wholly under a flat ceiling 2.5 m up: roofed, its room 2.5 m (its own floor face is no cover)");

		flats.push_back(Flat(400.0, 400.0, 600.0, 600.0, -800.0));   // (a table over the middle)
		Check(Hand(1, field, flats, &out) && out.places[0].roofed && Near1(out.places[0].room, 2500.0), "a table over its middle: its room is still the ceiling's, not the table's");

		std::vector<AvPxPlacesFace> const canopy = { Flat(0.0, 0.0, 1000.0, 1000.0, 0.0), Flat(0.0, 0.0, 500.0, 1000.0, -2500.0) };

		Check(Hand(1, field, canopy, &out) && !out.places[0].roofed && out.placesOpen == 1, "half under a canopy: open");

		std::vector<AvPxPlacesFace> const slab = { Flat(0.0, 0.0, 1000.0, 1000.0, 0.0), Flat(0.0, 0.0, 1000.0, 1000.0, -6000.0), Flat(0.0, 0.0, 1000.0, 1000.0, -3000.0) };

		Check(Hand(1, field, slab, &out) && out.places[0].roofed && Near1(out.places[0].room, 3000.0), "a slab 3 m up under a ceiling 6 m up: the slab is its ceiling, whatever order the faces come in");

		std::vector<AvPxPlacesFace> const gap = { Flat(0.0, 0.0, 1000.0, 1000.0, 0.0), Flat(0.0, 0.0, 450.0, 1000.0, -2500.0), Flat(550.0, 0.0, 1000.0, 1000.0, -2500.0) };

		Check(Hand(1, field, gap, &out) && !out.places[0].roofed, "two ceilings that leave a gap between them: open");

		std::vector<AvPxPlacesFace> const under = { Flat(0.0, 0.0, 1000.0, 1000.0, 0.0), Flat(0.0, 0.0, 1000.0, 1000.0, 3000.0) };

		Check(Hand(1, field, under, &out) && !out.places[0].roofed, "a floor 3 m under it is no ceiling of it");
	}

	// 9. the door (Tao 3)
	{
		AvPxFieldMade field;
		AvPxHanded out;
		AvPxFieldBetween between;

		Add(&field, 0, Part(0.0, 0.0, 1000.0, 1000.0, 0.0));

		AvPxFieldPart bad = Part(0.0, 0.0, 500.0, 500.0, 0.0);

		bad.poly.n = 2;
		Add(&field, 0, bad);
		Add(&field, 7, Part(0.0, 0.0, 1000.0, 1000.0, 0.0));                                     // (a cell off the map)
		Add(&field, 0, Part(0.0, 0.0, 1000.0, 1000.0, std::numeric_limits<double>::quiet_NaN()));   // (a plane that is no number)
		between.a = 0;
		between.b = 42;
		field.between.push_back(between);
		field.onEdges.push_back(Stand(42, 0, 0.0f, 10.0f, -100.0, 0.0, 3));
		field.onEdges.push_back(Stand(0, 9, 0.0f, 10.0f, -100.0, 0.0, 3));

		bool const ok = Hand(1, field, {}, &out);

		Check(ok && out.placesRefused == 2 && out.partsRefused == 3, "a place in a cell off the map and one whose ground is no number are refused; their parts, and a part of two corners, are refused");
		Check(ok && out.betweensRefused == 1 && out.onEdgesRefused == 2, "an edge between two places that names no place, and what stands on no part or no edge of one, are refused alone");
		Check(ok && out.places[0].side[kPlusX].size() == 1 && out.places[0].cell == 0 && out.places[2].cell == -1, "the good place beside them is handed whole; a refused one is in no cell");
		Check(!AvPxHandover_Make(Map(1), field, {}, Near(2, 0), kPlenty, &out), "near lists that are not the map's: nothing handed");
	}

	// 10. THE GUARD'S ONE ROW: the work is counted first
	{
		AvPxFieldMade field;
		AvPxHanded out;

		Add(&field, 0, Part(0.0, 0.0, 500.0, 1000.0, 0.0));
		Add(&field, 0, Part(504.0, 0.0, 1000.0, 1000.0, 0.0));

		Check(Hand(1, field, {}, &out) && out.work > 0 && out.workDone > 0 && out.workDone <= out.work, "the work counted first is no less than the steps then taken");

		long long const counted = out.work;

		Check(!AvPxHandover_Make(Map(1), field, {}, Near(1, 0), counted - 1, &out) && out.refusedForWork && out.work == counted && out.places.empty() && out.insides.empty(),
			"one step under it: nothing is handed, and the count and the refusal are said");
	}

	// 11. THE COUNT ASKS THE COVERS A PART HAS, not every face near its cell: a floor under a ceiling and a table, with three hundred floors under it that
	// cover none of it, is handed within a million steps (the faces near are each clipped to it twice, and only the two covers are counted as cuts)
	{
		AvPxFieldMade field;
		AvPxHanded out;

		Add(&field, 0, Part(0.0, 0.0, 1000.0, 1000.0, 0.0, 0));

		std::vector<AvPxPlacesFace> flats = { Flat(0.0, 0.0, 1000.0, 1000.0, 0.0), Flat(0.0, 0.0, 1000.0, 1000.0, -2500.0), Flat(400.0, 400.0, 600.0, 600.0, -800.0) };

		for (int k = 0; k < 300; k++)
		{
			flats.push_back(Flat(0.0, 0.0, 1000.0, 1000.0, 1000.0 + 10.0 * k));   // (floors under it: no cover of it)
		}

		Check(AvPxHandover_Make(Map(1), field, flats, Near(1, flats.size()), 1000000, &out) && out.places[0].roofed && Near1(out.places[0].room, 2500.0)
			&& out.work <= 1000000 && out.workDone <= out.work,
			"a floor under a ceiling and a table, with 300 floors under it near its cell: handed within a million steps, roofed 2.5 m up, the steps taken within the count");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
