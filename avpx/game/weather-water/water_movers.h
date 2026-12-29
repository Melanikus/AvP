// water_movers.h: A MOVING THING ACROSS A DOORWAY HOLDS THE WATER: the movers' faces drawn from straight above, each frame, into a SLICE. Written 2026-12-29
// for the AvP port.
//
// WHY. The water's table of neighbours (water_under_cover.h) is made once, at a level's load, from what stands still. A track object (a sliding door made of
// moving parts) is not in it at all, so a shut one lets everything through; a morph door's face at its shut place stopped the pair for ever, so an open one
// let nothing through. So each frame the card is sent every mover's faces at the places the game has them NOW, and draws them from straight above into a
// SLICE: for each cell side, which of four lines across it a mover's face crosses within the water's height there. The water's step reads the share of the
// side the movers close and passes the rest (snowCardWidths.psh; the doors' page, AvP-docs). A destroyed mover is simply not sent, and its way opens.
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
	(void)x;
	(void)y;
	(void)z;
	(void)corners;
	(void)foot;
	return false;   // (a stub: the rows come first)
}

// A FACE'S TOP AT A POINT: an upward face (its normal leaning up at least kAvPxMoversUpright, a floor or a slope of a mover: a lift's platform, a crate's
// top, the lens's petals), its plane's height at (px, pz) seen from above and its slope along x and z (dy/dx and dy/dz, y down), from its own normal, so water
// runs off it as off a level floor. False for a face that is upright (a wall: the slice's), a corner that is no number or past the world's range, fewer than
// three corners or more than kAvPxMoverMostCorners, or a point that is not over it seen from above
inline bool AvPxMovers_TopAt(double const *x, double const *y, double const *z, int corners, double px, double pz, double *height, double *slopeX, double *slopeZ)
{
	(void)x;
	(void)y;
	(void)z;
	(void)corners;
	(void)px;
	(void)pz;
	(void)height;
	(void)slopeX;
	(void)slopeZ;
	return false;   // (a stub: the rows come first)
}

// Whether two segments seen from above meet: p0-p1 (a face's foot, its ends counted) and q0-q1 (a line, its start counted and its END not: the end is the
// partner's middle, whose own line starts there)
inline bool AvPxMovers_SegmentsMeet(double p0x, double p0z, double p1x, double p1z, double q0x, double q0z, double q1x, double q1z)
{
	(void)p0x;
	(void)p0z;
	(void)p1x;
	(void)p1z;
	(void)q0x;
	(void)q0z;
	(void)q1x;
	(void)q1z;
	return false;   // (a stub: the rows come first)
}

// THE PAIR'S HEIGHT SPAN: the water's height span between two places side by side, from the higher of their waters' tops (y down: the smaller y) to the lower
// of their floors (the larger y). Each place's floor and its water's top as the card has them
inline void AvPxMovers_PairSpan(double floorA, double waterTopA, double floorB, double waterTopB, double *floorY, double *waterTopY)
{
	(void)floorB;
	(void)waterTopB;
	*floorY = floorA;   // (a stub: the rows come first)
	*waterTopY = waterTopA;
}

// THE SHARE OF EACH LINE A FOOT CLOSES (shares[i] for the line at (2i + 1)/8 of the side's width, counted from the left of the way from the place to its
// partner): the place's middle (ax, az), its partner's (bx, bz), the side's width (the cell's size), and the pair's height span (AvPxMovers_PairSpan: its
// floor's y and its water's top's y, y down). A line the foot meets is closed by the share of the span from (the water's top less kAvPxMoversAboveWater) down
// to the floor that the face covers; a line it does not meet, by none. A number that is no number, a width that is not over 0, or a place that is its own
// partner: every line wholly closed
inline void AvPxMovers_LineShares(AvPxMoverFoot const &foot, double ax, double az, double bx, double bz, double width, double floorY, double waterTopY, double shares[kAvPxMoverLines])
{
	(void)foot;
	(void)ax;
	(void)az;
	(void)bx;
	(void)bz;
	(void)width;
	(void)floorY;
	(void)waterTopY;

	for (int i = 0; i < kAvPxMoverLines; i++)
	{
		shares[i] = 0.0;   // (a stub: the rows come first)
	}
}

// THE SHARE OF A SIDE THE MOVERS CLOSE: the mean of its four lines' shares (each the largest any face gave it, as the card's MAX gives it), 0 to 1
inline double AvPxMovers_Share(double const shares[kAvPxMoverLines])
{
	(void)shares;
	return 0.0;   // (a stub: the rows come first)
}

#endif
