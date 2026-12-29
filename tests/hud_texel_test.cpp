// The test for avpx/renderer/shared/hud_texel.h: THE HUD'S UNFILTERED PICTURES, READ AWAY FROM THEIR TEXELS' EDGES. What must hold: for every quad the HUD
// draws unfiltered in a level (the digits, the motion tracker's fonts and the gunsight at every screen height and HUD size, the fonts at one pixel a texel),
// and for the font on the menus' 640 x 480 places at the usual screens, no pixel reads a texel's edge and every pixel reads a texel of the quad's own (the last
// one too, at the largest scales); each place is half a step from the nearest edge, as far as one shift can be; a fixed quarter of a texel, the first try,
// fails some of them; the across and down sums are WPos2DC's and HPos2DC's; and the game's HUD quad asks the shift for an unfiltered quad only. Written
// 2026-12-29 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "hud_texel.h"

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

// One of the game's source files as text, found from this file's own place, with Windows line ends made plain. A file that can't be read is empty, and the checks on it fail
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		for (char const letter : all.str())
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	return plain;
}

// What one side of a quad reads, as the card covers and samples it: its corner at corner / over pixels, its side side / over long, spanning texels (below 0
// running backwards), moved by shift. Each whole pixel p from the first at or past the corner to the last before its far end reads shift + (p - corner) x texels
// / side texels past the corner's texel. Gives the nearest any read comes to a texel's edge, and whether every read lies inside the side's own texels
struct SideRead
{
	double nearest = 1.0;
	bool inside = true;
	int pixels = 0;
};

static SideRead ReadSide(long long corner, long long side, long long over, long long texels, double shift)
{
	SideRead read;
	double const span = texels < 0 ? (double)-texels : (double)texels;
	long long const first = corner >= 0 ? (corner + over - 1) / over : -((-corner) / over);

	for (long long p = first; p * over < corner + side; p++)
	{
		double const along = (double)(p * over - corner) * span / (double)side + (texels < 0 ? -shift : shift);
		double const fraction = along - floor(along);

		read.nearest = fraction < read.nearest ? fraction : read.nearest;
		read.nearest = 1.0 - fraction < read.nearest ? 1.0 - fraction : read.nearest;
		read.inside = read.inside && along > 0.0 && along < span;
		read.pixels++;
	}

	return read;
}

// The quads the HUD draws unfiltered in a level, each T texels on w pixels: the digits (14 x 22), the motion tracker's small and big fonts (8 x 12, 14 x 24) and
// the gunsight (13) at w = MUL_FIXED(scale, T) for the HUD's scale at each screen height and size (hud_scale.h: height x 61440 x size / 48000), and the fonts
// at one pixel a texel (15, 17)
static std::vector<std::pair<int, int> > TheHudsQuads()
{
	int const heights[] = { 480, 600, 720, 768, 800, 864, 900, 960, 1024, 1050, 1080, 1200, 1440, 1600, 2160, 2880 };
	int const texels[] = { 8, 12, 13, 14, 22, 24 };
	std::vector<std::pair<int, int> > quads = { { 15, 15 }, { 17, 17 } };

	for (int const height : heights)
	{
		for (int size = 50; size <= 150; size += 10)
		{
			long long const scale = (long long)height * 61440LL * size / 48000LL;

			for (int const t : texels)
			{
				int const w = (int)((scale * t) >> 16);
				bool known = false;

				for (const std::pair<int, int> &q : quads)
				{
					known = known || (q.first == t && q.second == w);
				}

				if (w > 0 && !known)
				{
					quads.push_back(std::make_pair(t, w));
				}
			}
		}
	}

	return quads;
}

int main()
{
	std::vector<std::pair<int, int> > const quads = TheHudsQuads();

	printf("in a level: every quad the HUD draws unfiltered, its corner on a whole pixel\n");
	{
		long long const corners[] = { 0, 1, 7, 333, 1919 };
		bool offEdges = true, inside = true, halfAStep = true, largeScales = false;
		int edgesWithout = 0, quarterOnEdges = 0, quarterPast = 0;

		for (const std::pair<int, int> &q : quads)
		{
			long long const t = q.first, w = q.second;
			long long const steps = w / HudGreatestDivisor(t, w);

			largeScales = largeScales || w >= 4 * t;

			for (long long const corner : corners)
			{
				SideRead const read = ReadSide(corner, w, 1, t, HudTexelShift(corner, w, 1, t));
				SideRead const none = ReadSide(corner, w, 1, t, 0.0), quarter = ReadSide(corner, w, 1, t, 0.25);

				offEdges = offEdges && read.nearest > 1e-6;
				inside = inside && read.inside && read.pixels == (int)w;
				halfAStep = halfAStep && fabs(read.nearest - 0.5 / (double)steps) < 1e-9;
				edgesWithout += none.nearest < 1e-9 ? 1 : 0;
				quarterOnEdges += quarter.nearest < 1e-9 ? 1 : 0;
				quarterPast += quarter.inside ? 0 : 1;
			}
		}

		printf("    (%d quads, %s at four pixels a texel or more)\n", (int)quads.size(), largeScales ? "some" : "none");
		Check(quads.size() > 300 && largeScales, "the table holds the HUD's real quads, the largest scales among them");
		Check(offEdges, "no pixel of any of them reads within a millionth of a texel's edge");
		Check(inside, "and every pixel reads a texel of the quad's own, the last one too at the largest scales, never its neighbour's in the picture");
		Check(halfAStep, "each is half a step from the nearest edge, 1 / (2 Q), as far as one shift can be");
		Check(edgesWithout == (int)quads.size() * 5, "without a shift, every quad's first pixel reads exactly an edge (where the two renderers chose differently)");
		Check(quarterOnEdges > 0 && quarterPast > 0, "a fixed quarter of a texel (the first try) still lands some on an edge, and reads past the quad at four pixels a texel or more");
		printf("    (a fixed quarter: %d quad corners on an edge, %d past the quad)\n", quarterOnEdges, quarterPast);
		Check(HudTexelShift(0, 17, 1, 17) == 0.5 && HudTexelShift(5, 28, 1, 14) == 0.25 && fabs(HudTexelShift(9, 21, 1, 14) - 1.0 / 6.0) < 1e-12,
			"one pixel a texel is read at the texel's centre, two at a quarter and three quarters, one and a half at a sixth, a half and five sixths");
	}

	printf("in the menus: the font on the 640 x 480 grid's places, at the usual screens\n");
	{
		int const screens[][2] = { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 1024 }, { 1366, 768 }, { 1680, 1050 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };
		bool offEdges = true, inside = true;
		int fractional = 0;

		for (int const (&s)[2] : screens)
		{
			for (int full = 0; full < 2; full++)
			{
				HudScreen const screen = { false, s[0], s[1], full == 1 };

				for (long long place = 0; place + 17 <= 640; place++)
				{
					long long left = 0, right = 0, top = 0, bottom = 0, across = 1, down = 1;

					HudAcross(screen, place, &left, &across);
					HudAcross(screen, place + 17, &right, &across);
					HudDown(screen, place % 463, &top, &down);
					HudDown(screen, place % 463 + 17, &bottom, &down);
					fractional += (left % across != 0) ? 1 : 0;

					SideRead const x = ReadSide(left, right - left, across, 17, HudSideShift(left, right, across, 0, 17));
					SideRead const y = ReadSide(top, bottom - top, down, 17, HudSideShift(top, bottom, down, 0, 17));

					offEdges = offEdges && x.nearest > 1e-6 && y.nearest > 1e-6;
					inside = inside && x.inside && y.inside;
				}
			}
		}

		Check(fractional > 0, "the menus' corners fall between pixels at these screens (the case a fixed shift cannot judge)");
		Check(offEdges && inside, "and no pixel reads an edge, nor past the quad's own texels, across or down");
	}

	printf("a quad running backwards, and numbers that are no side\n");
	{
		SideRead const back = ReadSide(3, 31, 1, -14, HudTexelShift(3, 31, 1, -14));
		Check(HudTexelShift(3, 31, 1, -14) == -HudTexelShift(3, 31, 1, 14) && back.nearest > 1e-6 && back.inside, "texels running backwards are moved the other way, and still read inside");
		Check(HudSideShift(40, 9, 1, 16, 30) == HudTexelShift(9, 31, 1, -14) && HudSideShift(40, 9, 1, 30, 16) == HudTexelShift(9, 31, 1, 14),
			"a side whose second corner lies before its first is read from the one first on the screen, its texels running the way they run there");
		Check(HudTexelShift(0, 0, 1, 14) == 0.0 && HudTexelShift(0, 20, 1, 0) == 0.0 && HudTexelShift(0, 20, 0, 14) == 0.0 && HudTexelShift(0, kHudTexelLargest + 1, 1, 14) == 0.0
			&& HudTexelShift(0, 20, 1, -(kHudTexelLargest + 1)) == 0.0, "a side of no length, no texels, nothing to be over, or past the largest: not moved");
	}

	printf("the across and down sums are the game's own, and the HUD quad asks for the shift\n");
	{
		// WPos2DC's and HPos2DC's sums in floats, as the card takes them to pixels, against HudAcross and HudDown
		bool same = true;
		int const screens[][2] = { { 1280, 720 }, { 1920, 1080 }, { 1024, 768 }, { 800, 600 } };

		for (int const (&s)[2] : screens)
		{
			for (int full = 0; full < 2; full++)
			{
				float const share = (full == 0 && s[0] * 3 > s[1] * 4) ? (float)(s[1] * 4) / (float)(s[0] * 3) : 1.0f;

				for (int place = 0; place <= 640; place += 13)
				{
					long long at = 0, over = 1;
					HudScreen const screen = { false, s[0], s[1], full == 1 };
					float const device = ((float(place / (float)640) * 2) - 1) * share, deviceDown = (float(place / (float)480) * 2) - 1;

					HudAcross(screen, place, &at, &over);
					same = same && fabs((device + 1.0) / 2.0 * s[0] - (double)at / (double)over) < 1e-3;
					HudDown(screen, place, &at, &over);
					same = same && fabs((deviceDown + 1.0) / 2.0 * s[1] - (double)at / (double)over) < 1e-3;
				}
			}
		}

		Check(same, "the menus' places come out where WPos2DC and HPos2DC put them, within a thousandth of a pixel");

		std::string const render = ReadSourceFile("avpx/renderer/shared/d3d_render.cpp");
		std::string const shape = ReadSourceFile("avpx/game/menus/menu_shape.h");
		Check(render.find("return ((float(pos / (float)640) * 2) - 1) * MenuWidthShare();") != std::string::npos
			&& render.find("return (float(pos / (float)ScreenDescriptorBlock.SDB_Width) * 2) - 1;") != std::string::npos
			&& render.find("return (float(pos / (float)480) * 2) - 1;") != std::string::npos
			&& render.find("return (float(pos / (float)ScreenDescriptorBlock.SDB_Height)* 2) - 1;") != std::string::npos
			&& render.find("if (!drawingToChain && (GetAvPMenuState() != MENUSSTATE_STARTGAME)) {") != std::string::npos
			&& shape.find("if (backdrop || wide <= 0 || high <= 0 || wide > 65535 || high > 65535 || wide * 3 <= high * 4)") != std::string::npos
			&& shape.find("return (float)(high * 4) / (float)(wide * 3);") != std::string::npos,
			"SOURCE: WPos2DC, HPos2DC and the menus' width share are still the sums HudAcross and HudDown follow");

		size_t const start = render.find("void D3D_HUDQuad_Output(texID_t textureID");
		size_t const end = start == std::string::npos ? std::string::npos : render.find("\n}\n", start);
		std::string const quad = end == std::string::npos ? std::string() : render.substr(start, end - start);
		int movedU = 0, movedV = 0;

		for (size_t at = quad.find(" + shiftU) * RecipW;"); at != std::string::npos; at = quad.find(" + shiftU) * RecipW;", at + 1))
		{
			movedU++;
		}

		for (size_t at = quad.find(" + shiftV) * RecipH;"); at != std::string::npos; at = quad.find(" + shiftV) * RecipH;", at + 1))
		{
			movedV++;
		}

		Check(quad.find("if (filteringType == FILTERING_BILINEAR_OFF && quadVerticesPtr[0].Y == quadVerticesPtr[1].Y") != std::string::npos
			&& quad.find("HudScreen const screen = { drawingToChain || GetAvPMenuState() == MENUSSTATE_STARTGAME,") != std::string::npos && movedU == 4 && movedV == 4
			&& quad.find("].U * RecipW") == std::string::npos, "SOURCE: D3D_HUDQuad_Output moves all four corners' U and V by the shift, worked out only for an unfiltered quad");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
