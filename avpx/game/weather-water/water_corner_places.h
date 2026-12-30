// water_corner_places.h: THE PLACES A CORNER OF THE WATER'S SURFACE READS. Written 2026-12-24 for the AvP port (the rain and snow proof of concept).
//
// WHY. The water lies on PLACES (a floor's ground in a cell of the map, on one of the card's sheets), and the TABLE OF NEIGHBOURS says which places
// water passes between (water_under_cover.h). The water's surface was drawn as a mesh a sheet: each corner found its water by its spot on the map plus "its
// sheet's rows", so where a floor went from under the sky in under a roof the drawing changed mesh, and the two had to be made to agree along that line.
// Here a corner is given, once, the NAMES of the places it blends between, found through the table. The drawing then knows no sheet: a corner by a doorway
// blends the yard's place and the room's because the table pairs them, on whatever sheets they lie.
//
// WHAT, each a sum here with its rows in tests/water_corner_places_test.cpp. Nothing of the game is in here.
//   1. THE CORNER'S OWN PLACE: of the places in the corner's cell, the one whose ground is nearest the corner's own floor (the floor's height taken at the
//      cell's middle, so a sloping floor is held against the right number), within a metre (kAvPxCornerOwnReach: the floors' own "a metre of room"). A
//      floor that is no cell's ground is so given the ground it belongs with: a tread beside the one under the cell's middle, a rail's top over its bed.
//      A CORNER ON A LINE BETWEEN CELLS IS IN EVERY CELL IT TOUCHES (two on a line, four on a crossing; within kAvPxCornerOnLine of the line): the nearest
//      ground of all of them is its own, the cell it would be counted in first in a tie. A floor's end mostly lies on such a line, and counted in one cell
//      alone the upper floor's corner at a step of under a metre was given the LOWER floor's place (it is in reach): it then carried no film along the
//      step's edge, and what it sends over the step was read from the wrong place.
//      A cell with none in reach hands the corner to the eight cells round it, the nearest in height again (a strip of floor along a wall, in a cell whose
//      middle is inside the wall). With none there either the corner has no places, and the caller leaves it out, counted.
//   2. THE PLACES BESIDE IT: a corner stands in one quarter of its own place's cell. Toward that quarter's side along x, and along z, the place beside it
//      is its own place's PARTNER in the table. A side with no partner (a wall, a shut door) keeps the corner's own place: nothing is read through a wall.
//   3. THE FOURTH PLACE, across the quarter's corner: the partner's partner, by x then z and by z then x. When both ways reach one place, that one; when
//      only one way reaches a place, that one (the way round a wall's end); when they reach different places, or none, the corner's own.
//   4. THE SHARES: how far the corner stands from its own cell's middle toward each side, 0 to a half of a cell. On the line between two cells both cells'
//      corners so blend the same two places half and half: one number from either side.
//   5. THE FILM. y grows DOWN, so a floor OVER its place's ground has the smaller y. A corner whose floor stands more than 450 mm OVER its own place's
//      ground (kAvPxCornerFilmReach: the most step the ground's mesh closes) carries no film of its own: it is wet only by what stands over it (a
//      rail's top floods when the pool tops it). Every other corner carries the water that runs over it as a film, and a floor UNDER its place's ground
//      always does: a stair's lowest tread in a cell lies half a metre under the cell's ground, and the water runs down onto it. (Such a floor is
//      never under that place's pool: the place's water stands over the place's ground, which is over this floor. The surface's sum takes that from
//      the two heights, which it has.)
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): the lists are checked for their lengths once (AvPxCorner_FieldIsWhole, asked by every call), every name read from the
// table is checked before it is used, and a number that is no number gives no places. The game is built with /fp:fast, so a number is told to be one by
// its bits (real_numbers.h) before it is compared.

#ifndef WATER_CORNER_PLACES_H
#define WATER_CORNER_PLACES_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "real_numbers.h"

int32_t const kAvPxCornerNoPlace = -1;     // the table's own "no partner on that side" (water_under_cover.h kAvPxUnderCoverNone)
int const kAvPxCornerOwnReach = 1000;      // mm, ours: how far in height a corner's floor may lie from the ground of the place it is given
int const kAvPxCornerFilmReach = 450;      // mm, ours: a corner whose floor stands further than this OVER its place's ground (the smaller y) carries no film of its own
int const kAvPxCornerMostSheets = 8;       // as the tall picture's (water_tall.h kAvPxTallMostSheets)
double const kAvPxCornerOnLine = 1.0;      // mm, ours: a corner this near a line between two cells is in both (the mesh's corners are welded to a quarter of a millimetre)
long long const kAvPxCornerMostCells = 1LL << 21;   // as the build-up's map at most (avpx_weather_buildup.h kAvPxBuildUpMostCells)

// The field's lists, as the build-up keeps them: a place's number is sheet x cells + cell, a cell's is z x cellsX + x
struct AvPxCornerField
{
	int cellsX = 0, cellsZ = 0, sheets = 0;
	double originX = 0.0, originZ = 0.0;   // the map's low corner, world mm
	double cellSize = 0.0;                 // mm
	const uint8_t *has = nullptr;          // [place]: 1 where the cell has a floor on that sheet
	const float *ground = nullptr;         // [place]: its height, mm, y grows down
	const int32_t *next = nullptr;         // [place x 4 + side]: the place the water passes to, or kAvPxCornerNoPlace; sides: 0 toward +x, 1 -x, 2 +z, 3 -z
	size_t places = 0;                     // how long has and ground are
	size_t nexts = 0;                      // how long next is
};

// What a corner reads: its own place, the place toward x, the place toward z and the place across; and how far toward x and toward z it stands (0 to 0.5)
struct AvPxCornerPlaces
{
	int32_t place[4];
	float shareX, shareZ;
	bool film;
};

inline bool AvPxCorner_FieldIsWhole(AvPxCornerField const &f)
{
	if (!f.has || !f.ground || !f.next || f.cellsX < 1 || f.cellsZ < 1 || f.sheets < 1 || f.sheets > kAvPxCornerMostSheets)
	{
		return false;
	}

	long long const cells = (long long)f.cellsX * (long long)f.cellsZ;

	// (each number told to be one by its bits and held to a range in one ask: real_numbers.h IsRealNumberFrom)
	if (cells > kAvPxCornerMostCells || !IsRealNumberFrom(f.originX, -1.0e9, 1.0e9) || !IsRealNumberFrom(f.originZ, -1.0e9, 1.0e9) || !IsRealNumberFrom(f.cellSize, 1.0, 1.0e6))
	{
		return false;
	}

	size_t const whole = (size_t)cells * (size_t)f.sheets;

	return f.places == whole && f.nexts == whole * 4u;
}

// The four shares the corner's places are blended by: its own, toward x, toward z, across. They add up to one
inline void AvPxCorner_Weights(AvPxCornerPlaces const &p, float weights[4])
{
	weights[0] = (1.0f - p.shareX) * (1.0f - p.shareZ);
	weights[1] = p.shareX * (1.0f - p.shareZ);
	weights[2] = (1.0f - p.shareX) * p.shareZ;
	weights[3] = p.shareX * p.shareZ;
}

// The places of a corner at x, z (world mm) on a floor that is y high there (mm, y grows down) and changes by slopeX and slopeZ of a mm for each mm
// toward +x and +z. False, with *out untouched, when it has none (section 1 above), or when the lists or the numbers are not sound
inline bool AvPxCorner_Places(AvPxCornerField const &f, double x, double z, double y, double slopeX, double slopeZ, AvPxCornerPlaces *out)
{
	if (!out || !AvPxCorner_FieldIsWhole(f) || !IsRealNumber(x) || !IsRealNumber(z) || !IsRealNumberFrom(y, -1.0e9, 1.0e9) || !IsRealNumberFrom(slopeX, -1.0e3, 1.0e3)
		|| !IsRealNumberFrom(slopeZ, -1.0e3, 1.0e3))
	{
		return false;
	}

	// the corner's cell, tested while it is still a float (a float past an int's range has no int to be cast to); a corner on the map's last line is the
	// last cell's, and one within a cell of the map is held to its nearest cell (a mesh's corner may stand a little off its map)
	double const acrossX = floor((x - f.originX) / f.cellSize), acrossZ = floor((z - f.originZ) / f.cellSize);

	if (!IsRealNumberFrom(acrossX, -1.0, (double)f.cellsX) || !IsRealNumberFrom(acrossZ, -1.0, (double)f.cellsZ))
	{
		return false;
	}

	int const cornerX = acrossX < 0.0 ? 0 : (acrossX >= (double)f.cellsX ? f.cellsX - 1 : (int)acrossX);
	int const cornerZ = acrossZ < 0.0 ? 0 : (acrossZ >= (double)f.cellsZ ? f.cellsZ - 1 : (int)acrossZ);
	size_t const cells = (size_t)f.cellsX * (size_t)f.cellsZ;

	// 1. its own place: the nearest ground in height in the cells it touches, else in the eight cells round its own. THE ORDER OF ASKING IS FIXED, and a
	// later cell takes the corner only with a NEARER ground: so the same corner gets the same place at every start of a level
	int32_t own = kAvPxCornerNoPlace;
	double ownApart = (double)kAvPxCornerOwnReach, ownOver = 0.0;
	int ownX = 0, ownZ = 0;

	auto const ask = [&](int cx, int cz)
	{
		if (cx < 0 || cz < 0 || cx >= f.cellsX || cz >= f.cellsZ)
		{
			return;
		}

		// the corner's floor at this cell's middle
		double const middleX = f.originX + ((double)cx + 0.5) * f.cellSize, middleZ = f.originZ + ((double)cz + 0.5) * f.cellSize;
		double const floorY = y + slopeX * (middleX - x) + slopeZ * (middleZ - z);
		size_t const cell = (size_t)cz * (size_t)f.cellsX + (size_t)cx;

		for (int sheet = 0; sheet < f.sheets; sheet++)
		{
			size_t const place = (size_t)sheet * cells + cell;

			if (!f.has[place] || !IsRealNumber(f.ground[place]))
			{
				continue;
			}

			double const apart = fabs((double)f.ground[place] - floorY);

			if (apart <= ownApart && (own == kAvPxCornerNoPlace || apart < ownApart))
			{
				own = (int32_t)place;
				ownApart = apart;
				ownOver = (double)f.ground[place] - floorY;   // how far the corner's floor stands over this ground (under it: less than nothing)
				ownX = cx;
				ownZ = cz;
			}
		}
	};

	// the cells it touches: its own (the one it is counted in), then the cell across the line it stands on along x, the one along z, and the one across
	// the crossing. Which way such a cell lies: -1, +1, or 0 when the corner stands on no line that way
	double const inX = (x - f.originX) - (double)cornerX * f.cellSize, inZ = (z - f.originZ) - (double)cornerZ * f.cellSize;
	int const acrossLineX = inX < kAvPxCornerOnLine ? -1 : (f.cellSize - inX < kAvPxCornerOnLine ? 1 : 0);
	int const acrossLineZ = inZ < kAvPxCornerOnLine ? -1 : (f.cellSize - inZ < kAvPxCornerOnLine ? 1 : 0);

	ask(cornerX, cornerZ);

	if (acrossLineX != 0)
	{
		ask(cornerX + acrossLineX, cornerZ);
	}

	if (acrossLineZ != 0)
	{
		ask(cornerX, cornerZ + acrossLineZ);
	}

	if (acrossLineX != 0 && acrossLineZ != 0)
	{
		ask(cornerX + acrossLineX, cornerZ + acrossLineZ);
	}

	// with none in reach there: the eight cells round its own, z by z, x by x, the nearest of them all (a cell asked above is asked again and changes
	// nothing: it had none in reach)
	if (own == kAvPxCornerNoPlace)
	{
		for (int dz = -1; dz <= 1; dz++)
		{
			for (int dx = -1; dx <= 1; dx++)
			{
				if (dx != 0 || dz != 0)
				{
					ask(cornerX + dx, cornerZ + dz);
				}
			}
		}
	}

	if (own == kAvPxCornerNoPlace)
	{
		return false;
	}

	// 4. the shares, from its own place's cell's middle (a corner whose place is a cell beside its own stands past that cell's side: held at the half)
	double const fromX = (x - (f.originX + ((double)ownX + 0.5) * f.cellSize)) / f.cellSize, fromZ = (z - (f.originZ + ((double)ownZ + 0.5) * f.cellSize)) / f.cellSize;
	int const sideX = fromX >= 0.0 ? 0 : 1, sideZ = fromZ >= 0.0 ? 2 : 3;
	double const shareX = fabs(fromX) < 0.5 ? fabs(fromX) : 0.5, shareZ = fabs(fromZ) < 0.5 ? fabs(fromZ) : 0.5;

	// 2. a place's partner on a side: the table's name, taken only when it is a place of the lists, has a floor, and lies in the cell beside on that side
	auto partner = [&](int32_t from, int side) -> int32_t
	{
		int32_t const named = f.next[(size_t)from * 4u + (size_t)side];

		if (named < 0 || (size_t)named >= f.places || !f.has[(size_t)named])
		{
			return kAvPxCornerNoPlace;
		}

		size_t const fromCell = (size_t)from % cells, namedCell = (size_t)named % cells;
		int const fromCellX = (int)(fromCell % (size_t)f.cellsX), fromCellZ = (int)(fromCell / (size_t)f.cellsX);
		int const besideX = fromCellX + (side == 0 ? 1 : (side == 1 ? -1 : 0)), besideZ = fromCellZ + (side == 2 ? 1 : (side == 3 ? -1 : 0));

		if (besideX < 0 || besideZ < 0 || besideX >= f.cellsX || besideZ >= f.cellsZ || namedCell != (size_t)besideZ * (size_t)f.cellsX + (size_t)besideX)
		{
			return kAvPxCornerNoPlace;
		}

		return named;
	};

	int32_t const alongX = partner(own, sideX), alongZ = partner(own, sideZ);

	// 3. the fourth, by both ways round
	int32_t const byX = alongX != kAvPxCornerNoPlace ? partner(alongX, sideZ) : kAvPxCornerNoPlace;
	int32_t const byZ = alongZ != kAvPxCornerNoPlace ? partner(alongZ, sideX) : kAvPxCornerNoPlace;
	int32_t across = own;

	if (byX != kAvPxCornerNoPlace && byZ != kAvPxCornerNoPlace)
	{
		across = byX == byZ ? byX : own;
	}
	else if (byX != kAvPxCornerNoPlace)
	{
		across = byX;
	}
	else if (byZ != kAvPxCornerNoPlace)
	{
		across = byZ;
	}

	out->place[0] = own;
	out->place[1] = alongX != kAvPxCornerNoPlace ? alongX : own;
	out->place[2] = alongZ != kAvPxCornerNoPlace ? alongZ : own;
	out->place[3] = across;
	out->shareX = (float)shareX;
	out->shareZ = (float)shareZ;
	// 5. (the corner's floor at its own place's cell's middle, as it was measured above; one-sided: a floor under its place's ground always has the film)
	out->film = ownOver <= (double)kAvPxCornerFilmReach;
	return true;
}

// EVERY PLACE OF THE FIELD HAS GROUND IN THE MESH: THE COUNT THAT SAYS SO (added 2026-12-29). The water's field steps water in every place it has; the
// surface draws water only where one of its corners reads it. A place that is no corner's OWN place has no ground in the mesh: the field holds its water
// and nothing draws it there (a floor under an overhang that held water and showed dry was this). So, when the surface is made, each of the field's
// places is looked for among the corners' own places:
//   withGround: some corner has it as its own place: the mesh has ground there;
//   readOnly:   no corner's own, but a corner beside reads it (its water shows only blended into the neighbour's ground);
//   unnamed:    no corner names it at all: water the drawing never sees.
// 0 is right for readOnly and unnamed. The first places with no ground of their own are kept, in the places' own order, so a run can stand on one.
// A PLACE THE MESH LEAVES OUT BY ITS OWN RULE (a ceiling's back: what reaches it drains away and is not drawn) is no fault and is counted apart:
//   leftOutByRule:      said to be left out, and no corner has it as its own: as meant;
//   drawnThoughLeftOut: said to be left out, and a corner HAS it as its own: the rule and the mesh disagree (0 is right).
// Geometry only: it reads the lists the surface is made from and nothing of the card.
struct AvPxCornerCover
{
	enum { kFirst = 8 };   // how many of the first such places are kept for the log (a line's length, not a limit on the count)

	long long places = 0, withGround = 0, readOnly = 0, unnamed = 0, leftOutByRule = 0, drawnThoughLeftOut = 0;
	int32_t first[kFirst] = { -1, -1, -1, -1, -1, -1, -1, -1 };
	int firstCount = 0;
};

// WHICH FLOOR OF THE MAP'S LIST A PLACE'S GROUND IS (added 2026-12-29), for the one question asked of it: is that floor a ceiling's back.
//   - A FIRST SHEET'S PLACE (its name under the cells' count) lies on its cell's first face, and the map's own list says which floor that is
//     (firstFloorOfCell, a number a cell, -1 for a first face that is no floor of the list). That is asked and NO HEIGHT: the place's ground is the map's
//     ground and the floor's plane is worked out from a facing rounded to thousandths (flood_snow_view.h FloorPlaneY), two sums that leave each other by
//     millimetres on a wide sloping face, so a height asked a hair over the ground passed under the very floor it lay on and answered the next floor down.
//   - A LATER SHEET'S PLACE has no floor of its own in any list: it takes what a height asking gave (underByHeight, -1 for none), and the caller says by
//     what line it asked.
// -1 for no floor: no list, no cells, or a number under nothing (Tao 3: the list is the map's, read inside the cells only). A number too great is given
// back as it is: whoever asks about the floor refuses a number past its own list, as it must for any floor's number
inline int32_t AvPxCorner_FloorOfAPlace(size_t place, size_t cells, const int32_t *firstFloorOfCell, int32_t underByHeight)
{
	if (cells == 0)
	{
		return -1;
	}

	if (place < cells)
	{
		return (firstFloorOfCell && firstFloorOfCell[place] >= 0) ? firstFloorOfCell[place] : -1;
	}

	return underByHeight >= 0 ? underByHeight : -1;
}

// cornerPlaces: four a corner, as AvPxCorner_Places gives them (its own place first), kAvPxCornerNoPlace for none; corners: how many corners. A name that
// is past the field's places, or under nothing, names no place (Tao 3). leftOut: when given, one for each of the field's places: 1 where the mesh leaves
// that place out by its own rule. withNoGround: when given, every place counted as read only or unnamed, in the places' own order (as long as their
// count: the caller may say what kind of place each is). False, and nothing counted, for a field that is not whole, no out, or corners said and not given
inline bool AvPxCorner_Cover(AvPxCornerField const &f, const int32_t *cornerPlaces, size_t corners, const uint8_t *leftOut, AvPxCornerCover *out, std::vector<int32_t> *withNoGround = nullptr)
{
	if (!out || !AvPxCorner_FieldIsWhole(f) || (corners > 0 && !cornerPlaces))
	{
		return false;
	}

	*out = AvPxCornerCover();

	if (withNoGround)
	{
		withNoGround->clear();
	}

	// what is known of each place: 1 read by a corner beside, 2 some corner's own (the larger stays)
	std::vector<uint8_t> seen(f.places, 0);

	for (size_t corner = 0; corner < corners; corner++)
	{
		for (int k = 0; k < 4; k++)
		{
			int32_t const place = cornerPlaces[corner * 4u + (size_t)k];

			if (place < 0 || (size_t)place >= f.places || !f.has[(size_t)place])
			{
				continue;
			}

			uint8_t const how = k == 0 ? 2 : 1;

			if (how > seen[(size_t)place])
			{
				seen[(size_t)place] = how;
			}
		}
	}

	for (size_t place = 0; place < f.places; place++)
	{
		if (!f.has[place])
		{
			continue;
		}

		out->places++;

		if (seen[place] == 2)
		{
			out->withGround++;
			out->drawnThoughLeftOut += (leftOut && leftOut[place]) ? 1 : 0;
			continue;
		}

		if (leftOut && leftOut[place])
		{
			out->leftOutByRule++;
			continue;
		}

		out->readOnly += seen[place] == 1 ? 1 : 0;
		out->unnamed += seen[place] == 0 ? 1 : 0;

		if (withNoGround)
		{
			withNoGround->push_back((int32_t)place);
		}

		if (out->firstCount < AvPxCornerCover::kFirst)
		{
			out->first[out->firstCount++] = (int32_t)place;
		}
	}

	return true;
}

// A SIDE A MOVER HOLDS SHUT, FOR THE DRAWING (added 2026-12-29 for the AvP port). A door's pair is made (the movers' slice closes it each frame, while
// the door is shut), so a corner by a shut door names the room's place as well as the yard's, and blended by the shares above the water would run half
// a cell into the room. The card's read pass works out how SHUT each side of each place is for the drawing (1 less the side's width now over its width
// with nothing moving; 0 where that width is 0, and 0 on a level with no mover) and carries the four in the read picture's FOURTH number, 6 bits a side.
// (Its third number is the ghost's mark, which the ground's sums read: snowPools.fxh GhostCells. Nothing reads the fourth but the corners.) A corner then
// moves what a shut side would have blended onto its own place, as a wall's side keeps the corner's own place (section 2 above): the water stands against
// the door. waterShut.fxh and waterSurface.fxh do the same line for line, and tests/compiled_shader_rows_test.cpp holds them to these sums.
int const kAvPxCornerShutSteps = 63;             // a side's shut number in 6 bits, 0 (open) to this (shut): four of them pack exactly into one 32-bit number
float const kAvPxCornerShutPack = 64.0f;         // one side's room in the packed number: +x x 64^3 + -x x 64^2 + +z x 64 + -z
float const kAvPxCornerShutMost = 16777215.0f;   // the most four sides pack: 64^4 less 1, which is 2^24 less 1, so every whole number up to it is exact

// What a place's read carries for the drawing: its four sides packed into one number, +x, -x, +z, -z (the read picture's fourth number)
struct AvPxCornerShut
{
	float sides = 0.0f;
};

// A side's shut number held to 0..1: one that is none is open
inline float AvPxCorner_HeldShut(float shut)
{
	// (told by its bits first: the game is built with /fp:fast, where a comparison with a number that is none says nothing)
	return !IsRealNumber(shut) ? 0.0f : (shut < 0.0f ? 0.0f : (shut > 1.0f ? 1.0f : shut));
}

// The four sides' shut numbers (0 open to 1 shut) packed into one, as the read pass writes it: each held to 0..1 and taken to the nearest of
// kAvPxCornerShutSteps steps
inline float AvPxCorner_PackShut(float shutPlusX, float shutMinusX, float shutPlusZ, float shutMinusZ)
{
	float const steps = (float)kAvPxCornerShutSteps;
	float const plusX = floorf(AvPxCorner_HeldShut(shutPlusX) * steps + 0.5f), minusX = floorf(AvPxCorner_HeldShut(shutMinusX) * steps + 0.5f);
	float const plusZ = floorf(AvPxCorner_HeldShut(shutPlusZ) * steps + 0.5f), minusZ = floorf(AvPxCorner_HeldShut(shutMinusZ) * steps + 0.5f);

	return ((plusX * kAvPxCornerShutPack + minusX) * kAvPxCornerShutPack + plusZ) * kAvPxCornerShutPack + minusZ;
}

// One side's shut number, 0 to 1, of a place's packed one: side 0 is +x, 1 -x, 2 +z, 3 -z. A packed number that is none, under 0 or past the most four
// sides pack holds no side shut, and neither does a side that is none of the four (the picture is the card's own, made by our pass; held all the same)
inline float AvPxCorner_ShutOfSide(float packed, int side)
{
	if (side < 0 || side > 3 || !IsRealNumberFrom(packed, 0.0f, kAvPxCornerShutMost))
	{
		return 0.0f;
	}

	// (each step down divides by a power of two, which is exact, and every number here is a whole one under 2^24)
	float const p = kAvPxCornerShutPack;
	float const plusX = floorf(packed / (p * p * p));
	float const afterPlusX = packed - plusX * (p * p * p);
	float const minusX = floorf(afterPlusX / (p * p));
	float const afterMinusX = afterPlusX - minusX * (p * p);
	float const plusZ = floorf(afterMinusX / p);
	float const minusZ = afterMinusX - plusZ * p;
	float const each[4] = { plusX, minusX, plusZ, minusZ };

	return AvPxCorner_HeldShut(each[side] / (float)kAvPxCornerShutSteps);
}

// How open a corner's three other places are to it, 0 to 1: toward x (through its own side along x), toward z, and across. plusX, plusZ: whether its
// sides are +x and +z (it stands at or past its own cell's middle toward them, as section 4 takes them). THE ACROSS is open only as far as every side
// of both ways round is: its own two sides, the x place's side along z and the z place's side along x (each only where that place is a partner, not
// the corner's own place again). So a corner never blends a place through a shut door by either way; at a door's end it keeps its own water instead
inline void AvPxCorner_Open(AvPxCornerShut const &own, AvPxCornerShut const &alongX, AvPxCornerShut const &alongZ, bool plusX, bool plusZ, bool xIsAPartner, bool zIsAPartner,
	float open[3])
{
	float const openX = 1.0f - AvPxCorner_ShutOfSide(own.sides, plusX ? 0 : 1);
	float const openZ = 1.0f - AvPxCorner_ShutOfSide(own.sides, plusZ ? 2 : 3);
	float const farZ = xIsAPartner ? 1.0f - AvPxCorner_ShutOfSide(alongX.sides, plusZ ? 2 : 3) : 1.0f;   // the x place's side along z, on the way by x
	float const farX = zIsAPartner ? 1.0f - AvPxCorner_ShutOfSide(alongZ.sides, plusX ? 0 : 1) : 1.0f;   // the z place's side along x, on the way by z

	open[0] = openX;
	open[1] = openZ;
	open[2] = openX * openZ * farZ * farX;
}

// The four shares (AvPxCorner_Weights) with what each side holds shut moved onto the corner's own place. open: AvPxCorner_Open's three. They still add
// up to one, and with every side open they are AvPxCorner_Weights' own
inline void AvPxCorner_OpenWeights(AvPxCornerPlaces const &p, float const open[3], float weights[4])
{
	float plain[4];

	AvPxCorner_Weights(p, plain);
	weights[1] = plain[1] * open[0];
	weights[2] = plain[2] * open[1];
	weights[3] = plain[3] * open[2];
	weights[0] = plain[0] + (plain[1] - weights[1]) + (plain[2] - weights[2]) + (plain[3] - weights[3]);
}
// HOW SHUT A SIDE IS FOR THE DRAWING, from its width now and its width with nothing moving (each the share of the side open to its way, 0 to 1, as the Widths
// picture lays them): 1 less now over away, held to 0..1; 0 where the side has no way at all (a wall is no shut door: the corner names its own place there).
// A width now that is no number is 0 (shut, as the step reads it); a width with nothing moving that is no number is no way. The read pass's own sum
// (waterShut.fxh WaterShutOfWidths)
inline float AvPxCorner_ShutOfWidths(float widthNow, float widthAway)
{
	float const away = IsRealNumber(widthAway) ? widthAway : 0.0f;
	float const now = IsRealNumber(widthNow) ? (widthNow < 0.0f ? 0.0f : (widthNow > 1.0f ? 1.0f : widthNow)) : 0.0f;

	if (!(away > 0.0f))
	{
		return 0.0f;
	}

	float const shut = 1.0f - now / (away > 0.000001f ? away : 0.000001f);

	return shut < 0.0f ? 0.0f : (shut > 1.0f ? 1.0f : shut);
}

// A PLACE'S PACKED NUMBER (the read picture's fourth) from its four sides' widths now and with nothing moving: +x, -x, +z, -z, as the Widths picture
// lays them (waterShut.fxh WaterSidesShutPacked)
inline AvPxCornerShut AvPxCorner_SidesShutOfWidths(float const now[4], float const away[4])
{
	AvPxCornerShut s;

	s.sides = AvPxCorner_PackShut(AvPxCorner_ShutOfWidths(now[0], away[0]), AvPxCorner_ShutOfWidths(now[1], away[1]), AvPxCorner_ShutOfWidths(now[2], away[2]),
		AvPxCorner_ShutOfWidths(now[3], away[3]));
	return s;
}

#endif
