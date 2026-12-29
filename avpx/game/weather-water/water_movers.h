// water_movers.h: A MOVING THING ACROSS A DOORWAY HOLDS THE WATER: the movers' faces drawn from straight above, each frame, into a SLICE. Written 2026-12-29
// for the AvP port.
//
// WHY. The water's table of neighbours (water_under_cover.h) is made once, at a level's load, from what stands still. A track object (a sliding door made of
// moving parts) is not in it at all, so a shut one lets everything through; a morph door's face at its shut place stopped the pair for ever, so an open one
// let nothing through. So each frame the card is sent every mover's faces at the places the game has them NOW, and draws them from straight above into a
// SLICE: for each cell side, how much of each of four lines across it a mover's face closes within the water's height there. The step reads the share of the
// side the movers close and passes the rest: a side's width this step is the table's width times (1 less that share), and a shut door passes nothing.
// A destroyed mover is simply not sent, and its way opens.
//
// THIS HEADER holds the sums the slice is drawn by, with nothing of the game in them, so a test reaches them (tests/water_movers_test.cpp) and the shader is
// held to them by the compiled rows:
//   1. A FACE'S FOOT: an upright face seen from above is a segment, the line it stands on (x, z), with the heights of its bottom and its top. Only upright faces
//      are a mover's walls; a face that is no wall (the lens's petals, a lift's floor) is the TOP, a later piece. A face 10 mm thick is caught as surely as a
//      thick one, because no area is drawn: the foot is tested against the lines in sums.
//   2. THE SHARE OF EACH LINE A FOOT CLOSES: a side between a place and its partner has four lines across it, from the place's middle to its partner's middle,
//      at 1/8, 3/8, 5/8 and 7/8 of the side's width. Where the foot meets a line (its end at the partner's middle not counted, so a face lying through a middle
//      closes one side, not both), it closes the share of the line's height span its face covers: the span is the PAIR's, from the higher of the two waters'
//      tops (and kAvPxMoversAboveWater over it) down to the lower of the two floors. So a door raised over a slot under deep water, or a low door the water
//      runs over, closes only part. The card keeps each line's share in a channel and draws with MAX, so two faces on one line (a thick door's two faces,
//      two doors) never add up past the larger.
//   3. THE SHARE OF THE SIDE: the mean of its four lines' shares;
//   4. A FACE'S TOP AT A POINT: an upward face's height there and its slope, the ground it makes where it lies under the water (read by the step from the
//      next commit on; drawn from the first, so nothing is thrown away between them).
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): a face with a corner that is no number or past the world's range, fewer than three corners or more than a level's polygon
// has, or no length seen from above, has no foot and is not sent. A line asked with a number that is no number reads CROSSED: what cannot be read reads shut.

#ifndef WATER_MOVERS_H
#define WATER_MOVERS_H

#include <math.h>

#include "real_numbers.h"   // IsRealNumber: a number told by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)

int const kAvPxMoverMostCorners = 8;              // a face's corners at most: the level's own polygons hold eight
int const kAvPxMoverLines = 4;                    // lines across a side, at 1/8, 3/8, 5/8 and 7/8 of its width
int const kAvPxMoversFeetABatch = 8;              // feet the card is sent in one draw of its slice (snowCardMovers.psh kMoversFeetABatch: written out foot by foot there)
double const kAvPxMoversFarthest = 2147483647.0;  // the world's range on any axis (its places are 32-bit whole numbers): past it a place is no place
double const kAvPxMoversUpright = 0.05;           // a face is upright when its normal's upward share is under this (about 3 degrees from vertical)
double const kAvPxMoversAboveWater = 100.0;       // mm: a face whose bottom is this far over the water's top still crosses (a wave reaches it)

// The foot of an upright face: the segment it stands on seen from above, and its heights (world mm, y down: top is the smaller y)
struct AvPxMoverFoot
{
	double x0 = 0.0, z0 = 0.0, x1 = 0.0, z1 = 0.0;
	double top = 0.0, bottom = 0.0;
};

// A FACE'S FOOT: its corners (x, y, z in world mm, y down), `corners` of them. False, and no foot, for a face that is no wall: a corner that is no number or
// past the world's range, fewer than three corners or more than kAvPxMoverMostCorners, a normal leaning more than kAvPxMoversUpright upward (a floor, a slope,
// a petal: the TOP's), or no length seen from above. The foot runs between the two corners that lie farthest apart seen from above
inline bool AvPxMovers_FootOf(double const *x, double const *y, double const *z, int corners, AvPxMoverFoot *foot)
{
	if (!x || !y || !z || !foot || corners < 3 || corners > kAvPxMoverMostCorners)
	{
		return false;
	}

	for (int i = 0; i < corners; i++)
	{
		if (!IsRealNumber(x[i]) || !IsRealNumber(y[i]) || !IsRealNumber(z[i]) || fabs(x[i]) > kAvPxMoversFarthest || fabs(y[i]) > kAvPxMoversFarthest || fabs(z[i]) > kAvPxMoversFarthest)
		{
			return false;
		}
	}

	// (the face's normal by its corners all round, Newell's way: a face whose corners are not quite in one plane still has one)
	double nx = 0.0, ny = 0.0, nz = 0.0;

	for (int i = 0; i < corners; i++)
	{
		int const j = (i + 1) % corners;

		nx += (y[i] - y[j]) * (z[i] + z[j]);
		ny += (z[i] - z[j]) * (x[i] + x[j]);
		nz += (x[i] - x[j]) * (y[i] + y[j]);
	}

	double const length = sqrt(nx * nx + ny * ny + nz * nz);

	if (!(length > 0.0) || fabs(ny) >= kAvPxMoversUpright * length)
	{
		return false;
	}

	int from = 0, to = 1;
	double farthest = -1.0;

	for (int i = 0; i < corners; i++)
	{
		for (int j = i + 1; j < corners; j++)
		{
			double const d = (x[i] - x[j]) * (x[i] - x[j]) + (z[i] - z[j]) * (z[i] - z[j]);

			if (d > farthest)
			{
				farthest = d;
				from = i;
				to = j;
			}
		}
	}

	if (!(farthest > 0.0))
	{
		return false;
	}

	foot->x0 = x[from];
	foot->z0 = z[from];
	foot->x1 = x[to];
	foot->z1 = z[to];
	foot->top = y[0];
	foot->bottom = y[0];

	for (int i = 1; i < corners; i++)
	{
		foot->top = y[i] < foot->top ? y[i] : foot->top;
		foot->bottom = y[i] > foot->bottom ? y[i] : foot->bottom;
	}

	return true;
}

// A FACE'S TOP AT A POINT: an upward face (its normal leaning up at least kAvPxMoversUpright, a floor or a slope of a mover: a lift's platform, a crate's
// top, the lens's petals), its plane's height at (px, pz) seen from above and its slope along x and z (dy/dx and dy/dz, y down), from its own normal, so water
// runs off it as off a level floor. False for a face that is upright (a wall: the slice's), a corner that is no number or past the world's range, fewer than
// three corners or more than kAvPxMoverMostCorners, or a point that is not over it seen from above
inline bool AvPxMovers_TopAt(double const *x, double const *y, double const *z, int corners, double px, double pz, double *height, double *slopeX, double *slopeZ)
{
	if (!x || !y || !z || !height || !slopeX || !slopeZ || corners < 3 || corners > kAvPxMoverMostCorners || !IsRealNumber(px) || !IsRealNumber(pz)
		|| fabs(px) > kAvPxMoversFarthest || fabs(pz) > kAvPxMoversFarthest)
	{
		return false;
	}

	for (int i = 0; i < corners; i++)
	{
		if (!IsRealNumber(x[i]) || !IsRealNumber(y[i]) || !IsRealNumber(z[i]) || fabs(x[i]) > kAvPxMoversFarthest || fabs(y[i]) > kAvPxMoversFarthest || fabs(z[i]) > kAvPxMoversFarthest)
		{
			return false;
		}
	}

	double nx = 0.0, ny = 0.0, nz = 0.0;

	for (int i = 0; i < corners; i++)
	{
		int const j = (i + 1) % corners;

		nx += (y[i] - y[j]) * (z[i] + z[j]);
		ny += (z[i] - z[j]) * (x[i] + x[j]);
		nz += (x[i] - x[j]) * (y[i] + y[j]);
	}

	double const length = sqrt(nx * nx + ny * ny + nz * nz);

	if (!(length > 0.0) || fabs(ny) < kAvPxMoversUpright * length)
	{
		return false;
	}

	// (over it seen from above: a line from the point crosses its edges an odd number of times)
	bool inside = false;

	for (int i = 0, j = corners - 1; i < corners; j = i++)
	{
		if ((z[i] > pz) != (z[j] > pz) && px < (x[j] - x[i]) * (pz - z[i]) / (z[j] - z[i]) + x[i])
		{
			inside = !inside;
		}
	}

	if (!inside)
	{
		return false;
	}

	// (the plane through its first corner: nx (x - x0) + ny (y - y0) + nz (z - z0) = 0)
	*slopeX = -nx / ny;
	*slopeZ = -nz / ny;
	*height = y[0] + *slopeX * (px - x[0]) + *slopeZ * (pz - z[0]);
	return true;
}

// Whether two segments seen from above meet: p0-p1 (a face's foot, its ends counted) and q0-q1 (a line, its start counted and its END not: the end is the
// partner's middle, whose own line starts there)
inline bool AvPxMovers_SegmentsMeet(double p0x, double p0z, double p1x, double p1z, double q0x, double q0z, double q1x, double q1z)
{
	auto side = [](double ax, double az, double bx, double bz, double cx, double cz) { return (bx - ax) * (cz - az) - (bz - az) * (cx - ax); };
	double const d1 = side(q0x, q0z, q1x, q1z, p0x, p0z), d2 = side(q0x, q0z, q1x, q1z, p1x, p1z);
	double const d3 = side(p0x, p0z, p1x, p1z, q0x, q0z), d4 = side(p0x, p0z, p1x, p1z, q1x, q1z);

	// (they cross: each one's ends on either side of the other, so the crossing lies strictly inside both, never at the line's end)
	if (((d1 > 0.0 && d2 < 0.0) || (d1 < 0.0 && d2 > 0.0)) && ((d3 > 0.0 && d4 < 0.0) || (d3 < 0.0 && d4 > 0.0)))
	{
		return true;
	}

	// (an end on the other segment: within its box on its line; a foot's end at the line's end, or the line's end on the foot, is not counted)
	auto onIt = [](double ax, double az, double bx, double bz, double cx, double cz)
	{
		return cx >= (ax < bx ? ax : bx) && cx <= (ax > bx ? ax : bx) && cz >= (az < bz ? az : bz) && cz <= (az > bz ? az : bz);
	};
	bool const p0AtEnd = p0x == q1x && p0z == q1z, p1AtEnd = p1x == q1x && p1z == q1z;

	return (d1 == 0.0 && !p0AtEnd && onIt(q0x, q0z, q1x, q1z, p0x, p0z)) || (d2 == 0.0 && !p1AtEnd && onIt(q0x, q0z, q1x, q1z, p1x, p1z))
		|| (d3 == 0.0 && onIt(p0x, p0z, p1x, p1z, q0x, q0z));
}

// THE PAIR'S HEIGHT SPAN: the water's height span between two places side by side, from the higher of their waters' tops (y down: the smaller y) to the lower
// of their floors (the larger y). Each place's floor and its water's top as the card has them
inline void AvPxMovers_PairSpan(double floorA, double waterTopA, double floorB, double waterTopB, double *floorY, double *waterTopY)
{
	*floorY = floorA > floorB ? floorA : floorB;
	*waterTopY = waterTopA < waterTopB ? waterTopA : waterTopB;
}

// THE SHARE OF EACH LINE A FOOT CLOSES (shares[i] for the line at (2i + 1)/8 of the side's width, counted from the left of the way from the place to its
// partner): the place's middle (ax, az), its partner's (bx, bz), the side's width (the cell's size), and the pair's height span (AvPxMovers_PairSpan: its
// floor's y and its water's top's y, y down). A line the foot meets is closed by the share of the span from (the water's top less kAvPxMoversAboveWater) down
// to the floor that the face covers; a line it does not meet, by none. A number that is no number, a width that is not over 0, or a place that is its own
// partner: every line wholly closed
inline void AvPxMovers_LineShares(AvPxMoverFoot const &foot, double ax, double az, double bx, double bz, double width, double floorY, double waterTopY, double shares[kAvPxMoverLines])
{
	for (int i = 0; i < kAvPxMoverLines; i++)
	{
		shares[i] = 1.0;
	}

	double const numbers[12] = { foot.x0, foot.z0, foot.x1, foot.z1, foot.top, foot.bottom, ax, az, bx, bz, floorY, waterTopY };

	for (double v : numbers)
	{
		if (!IsRealNumber(v) || fabs(v) > kAvPxMoversFarthest)
		{
			return;
		}
	}

	double const wx = bx - ax, wz = bz - az, way = sqrt(wx * wx + wz * wz);

	if (!IsRealNumber(width) || !(width > 0.0) || width > kAvPxMoversFarthest || !(way > 0.0))
	{
		return;
	}

	// (y down: the span runs from the water's top, a little over it, down to the floor; the face covers the part between its top and its bottom)
	double const spanTop = waterTopY - kAvPxMoversAboveWater, spanBottom = floorY;
	double const coverTop = foot.top > spanTop ? foot.top : spanTop, coverBottom = foot.bottom < spanBottom ? foot.bottom : spanBottom;
	double const span = spanBottom - spanTop;
	double const height = (span > 0.0 && coverBottom > coverTop) ? (coverBottom - coverTop) / span : 0.0;
	double const leftX = -wz / way, leftZ = wx / way;   // across the way, to its left

	for (int i = 0; i < kAvPxMoverLines; i++)
	{
		double const off = ((i + 0.5) / kAvPxMoverLines - 0.5) * width;

		shares[i] = AvPxMovers_SegmentsMeet(foot.x0, foot.z0, foot.x1, foot.z1, ax + leftX * off, az + leftZ * off, bx + leftX * off, bz + leftZ * off)
			? (height > 1.0 ? 1.0 : height) : 0.0;
	}
}

// THE SHARE OF A SIDE THE MOVERS CLOSE: the mean of its four lines' shares (each the largest any face gave it, as the card's MAX gives it), 0 to 1
inline double AvPxMovers_Share(double const shares[kAvPxMoverLines])
{
	double sum = 0.0;

	for (int i = 0; i < kAvPxMoverLines; i++)
	{
		sum += (IsRealNumber(shares[i]) && shares[i] >= 0.0) ? (shares[i] > 1.0 ? 1.0 : shares[i]) : 1.0;
	}

	return sum / (double)kAvPxMoverLines;
}

// THE GROUND NOW: A MOVER'S TOP IS GROUND (2026-12-29). Each frame the card draws every mover's faces from straight above into a TOP picture on the water's
// tall grid: for each place, the highest mover face over its cell that lies between that place's own floor and the floor of the sheet above it (so a mover on
// a roof raises the roof's place, never the floor under it). Then every place's cells (has a ground, its share of the rain, the most it holds, its ground's
// y: the card's Cells picture) are made again for the frame with its ground the HIGHER of the level's and that top, and its room less the rise: a sloped door
// across a doorway is a ramp of ground, the flood climbs it as it climbs any floor and stands below its crest; when the door moves away the place reads the
// level's ground again and the water goes through. The water is kept as a DEPTH over the ground, so water standing where a ground rises rides up with it.
// WHICH FACES ARE GROUND is the movers' list's to say (water_movers_list.h: a face standing on or near its floor; a canopy high over it is not drawn), so a
// door of any height that stands on its sill dams. A top at or past the cover over the place (a door as tall as its room) raises the ground to the cover: the
// room is then nothing, and the doorway is shut. NOTHING IS LOST: the room is never less than the water the place holds now (depth), so the card, which holds
// each place's water to its room, never cuts it; a place left holding more than its room sends as any other and takes nothing until it drains (water_step.h
// A CELL THAT IS FULL REFUSES). level and now: has, share, most, ground (y, mm, y down); top: the top picture's number, world y, mm (the card clears it to
// 1.0e30 each frame: at or past kAvPxMoversTopNone there is none); depth: the place's water now, mm (held to 0 .. the level's room as it is read). A level's cell with a number that is none, or past any a picture holds (1.0e30 either
// way), is refused whole: it is written as no cell (nothing, nothing, the empty row's mark -1, nothing), so no pass ever reads a bad number from it.
// snowCardCellsNow.psh holds these sums line for line.
float const kAvPxMoversTopNone = 1.0e29f;
inline void AvPxMovers_GroundNow(float const level[4], float top, float depth, float now[4])
{
	bool sound = true;

	for (int i = 0; i < 4; i++)
	{
		now[i] = level[i];
		sound = sound && !IsNaN(level[i]) && fabsf(level[i]) <= 1.0e30f;
	}

	if (!sound)
	{
		now[0] = 0.0f;
		now[1] = 0.0f;
		now[2] = -1.0f;
		now[3] = 0.0f;
		return;
	}

	// (each number told by its bits: the game is built with /fp:fast; a place with no ground, an empty row's cell, or a number that is none keeps its own)
	bool const place = !IsNaN(level[0]) && level[0] >= 0.5f && !IsNaN(level[2]) && level[2] >= 0.0f && level[2] <= 1.0e30f && !IsNaN(level[3]) && fabsf(level[3]) <= (float)kAvPxMoversFarthest;
	bool const isTop = !IsNaN(top) && top >= -(float)kAvPxMoversFarthest && top < kAvPxMoversTopNone;

	if (!place || !isTop)
	{
		return;
	}

	// the ground rises to the top, and never past the cover over it (y down)
	float const rise = level[3] - top;

	if (!(rise > 0.0f))
	{
		return;
	}

	float const raised = rise < level[2] ? rise : level[2];
	// (the water there now, held to what the level's room could hold: a number that is none, or under nothing, is none)
	float const water = (!IsNaN(depth) && depth > 0.0f) ? (depth < level[2] ? depth : level[2]) : 0.0f;

	now[3] = level[3] - raised;
	now[2] = (level[2] - raised) > water ? (level[2] - raised) : water;
}

#endif
