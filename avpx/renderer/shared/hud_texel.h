// hud_texel.h: THE HUD'S UNFILTERED PICTURES, READ AWAY FROM THEIR TEXELS' EDGES. Written 2026-12-29 for the AvP port.
//
// WHAT WAS WRONG: the HUD's digits, its font and the motion tracker's marks are drawn unfiltered: each pixel shows the one texel its texture place falls in.
// Direct3D 9 reads a pixel at its corner, and the OpenGL renderer is moved to read it there too (render_gl.cpp, THE HALF PIXEL). So a quad of T texels drawn
// w pixels wide, its corner on a whole pixel, reads pixel k at the place U0 + k x T / w. Those places fall exactly on a texel's edge at k = 0 and every Q pixels
// after, where Q is w over the greatest number dividing both T and w, and at an edge the two renderers' arithmetic chose different texels: a digit a row taller
// or shorter, a letter's foot cut off.
//
// THE SHIFT: every place of the quad is moved along by one part of a texel, the same for all its pixels. Across the quad the places' fractions are a + j / Q
// (a set by where the corner lies in its pixel), so the shift that makes them (j + 1/2) / Q leaves every place half a step from the nearest edge, as far as any
// one shift can: half a texel when a texel is one pixel (its centre), a quarter at two pixels, a sixth at one and a half. The first place is then past the
// quad's first edge and the last short of its far one, so no pixel reads a texel of its neighbour in the picture, at any scale. The sum is in whole numbers,
// so it is exact (HudTexelShift).
// ITS LIMIT: with a large Q (a big scale whose numbers share no factor) half a step is small: 1/370 of a texel for 22 texels on 185 pixels. A card places a
// texel to about 1/256 of one, so there the two renderers may still differ, by one pixel at a texel's edge, at that magnification.
// A filtered quad is not moved: it blends its texels and has no edge to fall on.

#ifndef HUD_TEXEL_H
#define HUD_TEXEL_H

long long const kHudTexelLargest = 1LL << 24;   // the largest side, texels or "over" the shift's sum takes: far past any screen, far inside what its products hold

// Where the HUD's places lie on the screen, as d3d_render.cpp's WPos2DC and HPos2DC put them (a SOURCE row in tests/hud_texel_test.cpp holds the two together)
struct HudScreen
{
	bool inPixels;    // in a level, or drawing to the editor's own chain: a place is a pixel
	int width, height;   // the screen, in pixels
	bool fullWidth;   // in the menus, the grid takes the whole width (the starfield, or a screen no wider than 4:3), not the 4:3 part in the middle
};

// A place across the screen as a fraction, *at / *over pixels. In pixels: itself. In the menus a place is on a 640 x 480 grid: over the whole width, X x W / 640;
// over the 4:3 part in the middle of a wider screen (menu_shape.h, 4H / 3 wide), W / 2 + (X - 320) x H / 480
inline void HudAcross(HudScreen const &screen, long long place, long long *at, long long *over)
{
	// (as MenuShape_WidthShare: a screen of no size, or past 65535, keeps the whole width)
	bool const wide = !screen.fullWidth && screen.width > 0 && screen.height > 0 && screen.width <= 65535 && screen.height <= 65535
		&& (long long)screen.width * 3 > (long long)screen.height * 4;

	*at = screen.inPixels ? place : wide ? 240LL * screen.width + (place - 320) * screen.height : place * screen.width;
	*over = screen.inPixels ? 1 : wide ? 480 : 640;
}

// A place down the screen as a fraction, *at / *over pixels: in pixels itself; in the menus Y x H / 480 (the grid always takes the whole height)
inline void HudDown(HudScreen const &screen, long long place, long long *at, long long *over)
{
	*at = screen.inPixels ? place : place * screen.height;
	*over = screen.inPixels ? 1 : 480;
}

// The greatest number dividing both (both above 0)
inline long long HudGreatestDivisor(long long a, long long b)
{
	while (b != 0)
	{
		long long const rest = a % b;
		a = b;
		b = rest;
	}

	return a;
}

// THE SHIFT FOR ONE SIDE OF AN UNFILTERED QUAD, in texels. Its corner lies at corner / over pixels and its side is side / over pixels long; texels: how many
// texels the side spans, below 0 when they run backwards. A pixel is covered from the first whole pixel at or past the corner (the card's rule for a left or
// top edge), and pixel p reads (p - corner) x texels / side past the corner's texel: step / side texels more each pixel, first / side at the first. Every
// place is then a whole step of g / side from the first, g the greatest number dividing step and side, and the shift moves them to half way between two
// such steps. 0 for a side of no length, no texels, or numbers past kHudTexelLargest
inline double HudTexelShift(long long corner, long long side, long long over, long long texels)
{
	long long const span = texels < 0 ? -texels : texels;

	if (over < 1 || side < 1 || span < 1 || over > kHudTexelLargest || side > kHudTexelLargest || span > kHudTexelLargest || corner > kHudTexelLargest * 1024
		|| corner < -kHudTexelLargest * 1024)
	{
		return 0.0;
	}

	long long const firstPixel = corner >= 0 ? (corner + over - 1) / over : -((-corner) / over);
	long long const step = span * over, first = span * (firstPixel * over - corner);
	long long const g = HudGreatestDivisor(step, side);
	double const shift = (double)(g - 2 * (first % g)) / (double)(2 * side);

	return texels < 0 ? -shift : shift;
}

// The shift for the side of a quad from place a0 (at texel t0) to place a1 (at texel t1), whichever way it runs on the screen (as HudAcross or HudDown give them)
inline double HudSideShift(long long a0, long long a1, long long over, long long t0, long long t1)
{
	return a1 >= a0 ? HudTexelShift(a0, a1 - a0, over, t1 - t0) : HudTexelShift(a1, a0 - a1, over, t0 - t1);
}

#endif
