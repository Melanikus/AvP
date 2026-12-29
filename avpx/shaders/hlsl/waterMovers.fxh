// waterMovers.fxh: THE MOVERS' SLICE, the card's own sums. Written 2026-12-29 for the AvP port.
//
// Each frame the movers' faces (track objects, morph doors) are drawn from straight above, at the places the game has them now, into a slice on the water's
// grid: for each side between a place and its partner, how much of each of four lines across it a mover's face closes within the pair's height span. A
// face goes up as its FOOT (the segment it stands on seen from above, x and z, with its top and its bottom, y down). These are the sums of
// avpx/game/weather-water/water_movers.h (AvPxMovers_SegmentsMeet, AvPxMovers_LineShares), line for line, held to them by tests/compiled_shader_rows_test.cpp,
// which runs this file's code as the game's compiler makes it against those sums. Read that header for why each step is as it is.
//
// The points are taken from the place's middle before they are compared, so a level far from its origin keeps its millimetres in 32-bit numbers (the
// header's sums are the same in any frame). FOR PIXEL SHADERS: its guards are snowSound.fxh's picks.

#ifndef WATER_MOVERS_FXH
#define WATER_MOVERS_FXH

#include "snowSound.fxh"

static const float kMoversFarthest = 2147483647.0f;   // (water_movers.h kAvPxMoversFarthest) the world's range on any axis: past it a place is no place
static const float kMoversAboveWater = 100.0f;        // (kAvPxMoversAboveWater) mm: a face this far over the water's top still closes (a wave reaches it)

// which side of the line a-b the point c lies on (its sign), seen from above
float MoversSide(float2 a, float2 b, float2 c)
{
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

// whether c lies within the box of a and b
bool MoversOnIt(float2 a, float2 b, float2 c)
{
    return c.x >= min(a.x, b.x) && c.x <= max(a.x, b.x) && c.y >= min(a.y, b.y) && c.y <= max(a.y, b.y);
}

// WHETHER A FOOT p0-p1 MEETS A LINE q0-q1 (the foot's ends counted; the line's start counted and its END not: the end is the partner's middle, whose own line
// starts there). water_movers.h AvPxMovers_SegmentsMeet
bool MoversSegmentsMeet(float2 p0, float2 p1, float2 q0, float2 q1)
{
    float d1 = MoversSide(q0, q1, p0), d2 = MoversSide(q0, q1, p1), d3 = MoversSide(p0, p1, q0), d4 = MoversSide(p0, p1, q1);

    if (((d1 > 0.0f && d2 < 0.0f) || (d1 < 0.0f && d2 > 0.0f)) && ((d3 > 0.0f && d4 < 0.0f) || (d3 < 0.0f && d4 > 0.0f)))
    {
        return true;
    }

    bool p0AtEnd = p0.x == q1.x && p0.y == q1.y, p1AtEnd = p1.x == q1.x && p1.y == q1.y;

    return (d1 == 0.0f && !p0AtEnd && MoversOnIt(q0, q1, p0)) || (d2 == 0.0f && !p1AtEnd && MoversOnIt(q0, q1, p1)) || (d3 == 0.0f && MoversOnIt(p0, p1, q0));
}

// whether a number is a real one inside the world's range (snowSound.fxh's pick: a number that is none fails both tests)
bool MoversSound(float v)
{
    return v >= -kMoversFarthest && v <= kMoversFarthest;
}

// THE SHARE OF EACH OF A SIDE'S FOUR LINES A FOOT CLOSES (x, y, z, w: the lines at 1/8, 3/8, 5/8 and 7/8 of the side's width, counted from the left of the way
// from the place to its partner): foot (x0, z0, x1, z1), heights (its top, its bottom), the place's middle a, its partner's b, the side's width, and the pair's
// height span (its floor's y, its water's top's y). Anything that cannot be read: every line wholly closed. water_movers.h AvPxMovers_LineShares
float4 MoversLineShares(float4 foot, float2 heights, float2 a, float2 b, float width, float floorY, float waterTopY)
{
    bool sound = MoversSound(foot.x) && MoversSound(foot.y) && MoversSound(foot.z) && MoversSound(foot.w) && MoversSound(heights.x) && MoversSound(heights.y)
        && MoversSound(a.x) && MoversSound(a.y) && MoversSound(b.x) && MoversSound(b.y) && MoversSound(floorY) && MoversSound(waterTopY)
        && width > 0.0f && width <= kMoversFarthest;
    float2 way = b - a;
    float wayLength = sqrt(way.x * way.x + way.y * way.y);

    if (!sound || !(wayLength > 0.0f))
    {
        return float4(1.0f, 1.0f, 1.0f, 1.0f);
    }

    // (y down: the span runs from the water's top, a little over it, down to the floor; the face covers the part between its top and its bottom)
    float spanTop = waterTopY - kMoversAboveWater, spanBottom = floorY;
    float coverTop = max(heights.x, spanTop), coverBottom = min(heights.y, spanBottom);
    float span = spanBottom - spanTop;
    float height = (span > 0.0f && coverBottom > coverTop) ? min((coverBottom - coverTop) / span, 1.0f) : 0.0f;
    float2 left = float2(-way.y, way.x) / wayLength;
    float2 p0 = foot.xy - a, p1 = foot.zw - a, to = way;   // (from the place's middle)
    float4 shares;

    shares.x = MoversSegmentsMeet(p0, p1, left * (-0.375f * width), to + left * (-0.375f * width)) ? height : 0.0f;
    shares.y = MoversSegmentsMeet(p0, p1, left * (-0.125f * width), to + left * (-0.125f * width)) ? height : 0.0f;
    shares.z = MoversSegmentsMeet(p0, p1, left * (0.125f * width), to + left * (0.125f * width)) ? height : 0.0f;
    shares.w = MoversSegmentsMeet(p0, p1, left * (0.375f * width), to + left * (0.375f * width)) ? height : 0.0f;
    return shares;
}

// WHETHER A FOOT CAN CLOSE ANY OF A SIDE'S LINES AT ALL: whether the box round the foot, seen from above, meets the box round the side's four lines (the
// segment from a to b, half the side's width either way, and a millimetre more). A foot outside it meets no line, so MoversLineShares gives it nothing on
// every line: the card skips its sums. A foot or a place that cannot be read is NEAR, so MoversLineShares closes every line for it, as it must. (Not in
// water_movers.h: it only saves the card work, and tests/compiled_shader_rows_test.cpp holds the pass with it to the header's sums, near feet and far)
bool MoversNear(float4 foot, float2 a, float2 b, float width)
{
    bool sound = MoversSound(foot.x) && MoversSound(foot.y) && MoversSound(foot.z) && MoversSound(foot.w) && MoversSound(a.x) && MoversSound(a.y)
        && MoversSound(b.x) && MoversSound(b.y) && MoversSound(width);
    float reach = 0.5f * abs(width) + 1.0f;
    float2 low = min(a, b) - reach, high = max(a, b) + reach;
    float2 footLow = min(foot.xy, foot.zw), footHigh = max(foot.xy, foot.zw);
    bool apart = footHigh.x < low.x || footLow.x > high.x || footHigh.y < low.y || footLow.y > high.y;

    return !sound || !apart;
}

// A LINE'S SHARE AS IT IS READ BACK FROM A PICTURE: 0 to 1; one that is no number, under nothing or over the whole is the line closed. THE SHARE OF A SIDE:
// the mean of its four lines so read. water_movers.h AvPxMovers_Share (told by range: snowSound.fxh says why a number that is none is never asked "less than")
float MoversLineRead(float share)
{
    return (share >= 0.0f && share <= 1.0f) ? share : 1.0f;
}

float MoversShare(float4 lines)
{
    return (MoversLineRead(lines.x) + MoversLineRead(lines.y) + MoversLineRead(lines.z) + MoversLineRead(lines.w)) * 0.25f;
}

#endif
