// star_globe_data.cpp: the numbers of the star globe (see star_globe_data.h).
//
// WHAT IT IS FOR. The sums here were the Direct3D 9 globe's own; they are moved so that OpenGL draws the same globe. READ FIRST: StarGlobeData::Make.

#include "star_globe_data.h"

#include "star_system.h"   // the star kinds' colours (StarSystem::StarKindNumber)
#include "view_ways.h"

#include <math.h>

// The globe's own constants and the noise's mix, private to this file.
namespace
{
	// THE GLOBE'S SIZE: kGlobeRows bands from pole to pole, each cut into kGlobeColumns faces round, two triangles each. Enough that its
	// faces' straight edges never show: each pixel finds its own way from them (starGlobe.vsh), and the stars are made from that way
	int const kGlobeRows = 24;
	int const kGlobeColumns = 48;

	// THE STARS (starGlobe.psh says how they are made). Picked for the look: kGlobeCells cells from the middle of a ball of one unit to its
	// edge, about one cell to a degree on the sky, and a star in kGlobeShare of them: few, as the films' space has them ("Match the film")
	float const kGlobeCells = 60.0f;
	float const kGlobeShare = 0.10f;

	// THE STAR KINDS' COLOURS (the Kinds picture, kKindsAcross texels: starGlobe.psh kKindsAcross). Each kind of the game's table (star_system.h,
	// StarKindNumber) is put in as many texels as how often its stars are among those the eye sees in a night sky: mostly hot blue-white and
	// white stars and orange giants, which are bright enough to be seen from far off. The red dwarfs, the commonest stars there are, are too
	// faint to see; a white dwarf and a brown dwarf too. Real in kind; the counts are picked. The shader takes only a little of each colour
	int const kKindRows[StarGlobeData::kKindsAcross] =
	{
		0,              // O, the hottest, blue
		1, 1, 1,        // B, blue-white
		2, 2, 2,        // A, white
		3, 3,           // F, yellow-white
		4, 4,           // G, our sun's kind
		5,              // K, orange
		8, 8,           // an orange giant
		9,              // a red giant
		11,             // a blue supergiant
	};

	// THE NOISE VOLUME (starGlobe.psh kNoiseTexels): the fixed number its bits are mixed with (picked once; any other gives other clouds, the same on every run)
	uint32_t const kNoiseSeed = 0x5A17C10Du;

	// A number 0 to 255 for a texel of the noise volume, from its place: its index mixed by a fixed mix of bits (multiply and shift, the
	// "lowbias32" mix), so neighbouring texels share no pattern the eye finds
	unsigned char NoiseAt(uint32_t index)
	{
		uint32_t x = index ^ kNoiseSeed;

		x ^= x >> 16;
		x *= 0x7feb352du;
		x ^= x >> 15;
		x *= 0x846ca68bu;
		x ^= x >> 16;
		return (unsigned char)(x >> 24);
	}
}

// The red, green and blue (0 to 255) of each of the Kinds picture's texels, from the game's table of star kinds (star_system.h). Writes 16 rows of 3.
void StarGlobeData::KindsColours(uint8_t out[kKindsAcross][3])
{
	for (int at = 0; at < kKindsAcross; at++)
	{
		StarSystem::StarKind const &kind = StarSystem::StarKindNumber(kKindRows[at]);

		out[at][0] = (uint8_t)(kind.red & 255);
		out[at][1] = (uint8_t)(kind.green & 255);
		out[at][2] = (uint8_t)(kind.blue & 255);
	}
}

// The noise volume's bytes, one for each of the 32 x 32 x 32 texels, from a fixed seed and the texel's own place (the same on every run and every card).
// `out` must hold kNoiseBytes bytes.
void StarGlobeData::NoiseBytes(uint8_t *out)
{
	for (int z = 0; z < kNoiseTexels; z++)
	{
		for (int y = 0; y < kNoiseTexels; y++)
		{
			for (int x = 0; x < kNoiseTexels; x++)
			{
				out[((size_t)z * kNoiseTexels + y) * kNoiseTexels + x] = NoiseAt((uint32_t)((z * kNoiseTexels + y) * kNoiseTexels + x));
			}
		}
	}
}

// Where in the noise this system's clouds are, in texels: three numbers from its seed's bits, each 0 to under kNoiseTexels
void StarGlobeData::CloudsAt(unsigned int seed, float out[3])
{
	out[0] = (float)((seed >> 0) & 1023u) / 1024.0f * (float)kNoiseTexels;
	out[1] = (float)((seed >> 10) & 1023u) / 1024.0f * (float)kNoiseTexels;
	out[2] = (float)((seed >> 20) & 1023u) / 1024.0f * (float)kNoiseTexels;
}

// The drawing for a view: the globe's faces, turned into the eye's view at a radius between the projection's nearest and farthest, the numbers the pixel
// shader is given, the clouds' place from the seed, and how the faces turn on the screen (for culling). False, with nothing promised of `out`, when the view or
// the projection cannot give a globe.
bool StarGlobeData::Make(unsigned int seed, float const view[12], float p11, float p22, float p33, float p43, unsigned int viewportHeight, Drawing *out)
{
	if (!out || !view)
	{
		return false;
	}

	if (!ViewWays_BackToWorld(view, out->toWorld))
	{
		return false;
	}

	// its radius: between the projection's nearest and farthest, so no corner is cut off by either (their geometric middle). The
	// projection's depth is _33 + _43 / z, so its nearest is -_43 / _33 and its farthest _43 / (1 - _33)
	double const a = p33, b = p43;
	double const nearest = (a != 0.0) ? -b / a : 0.0, farthest = (a != 1.0) ? b / (1.0 - a) : 0.0;

	if (!(nearest > 0.0 && farthest > nearest))
	{
		return false;
	}

	double const radius = sqrt(nearest * farthest);

	// one pixel's width on the sky at the screen's middle: the projection's _22 is one over the tangent of half the view's height
	if (viewportHeight == 0 || !(p22 > 0.0f))
	{
		return false;
	}

	// its corners: fixed ways in the world (the level's own x, y and z), turned into the view, at its radius round the eye
	out->corners.clear();
	out->corners.reserve((size_t)kGlobeRows * kGlobeColumns * 6 * 3);
	out->turn = 0;

	auto cornerAt = [&](int row, int column, double at[3])
	{
		double const down = 3.14159265358979 * (double)row / (double)kGlobeRows;            // from the top pole
		double const round = 6.28318530717959 * (double)column / (double)kGlobeColumns;
		float const way[3] = { (float)(sin(down) * cos(round)), (float)-cos(down), (float)(sin(down) * sin(round)) };
		double inView[3];

		if (!ViewWays_Way(view, way, inView))
		{
			inView[0] = inView[1] = 0.0;
			inView[2] = 1.0;
		}

		at[0] = inView[0] * radius;
		at[1] = inView[1] * radius;
		at[2] = inView[2] * radius;
	};

	for (int row = 0; row < kGlobeRows; row++)
	{
		for (int column = 0; column < kGlobeColumns; column++)
		{
			double c[4][3];

			cornerAt(row, column, c[0]);
			cornerAt(row + 1, column, c[1]);
			cornerAt(row + 1, column + 1, c[2]);
			cornerAt(row, column + 1, c[3]);

			// two triangles: 0, 1, 2 and 0, 2, 3
			int const faces[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };

			for (int face = 0; face < 2; face++)
			{
				double const *p0 = c[faces[face][0]], *p1 = c[faces[face][1]], *p2 = c[faces[face][2]];

				for (int corner = 0; corner < 3; corner++)
				{
					double const *const p = (corner == 0) ? p0 : (corner == 1) ? p1 : p2;

					out->corners.push_back((float)p[0]);
					out->corners.push_back((float)p[1]);
					out->corners.push_back((float)p[2]);
				}

				// the cull, from how the first face wholly in front of the eye turns as seen on the screen; on the projection's own x and y, the sign of the cross of three corners says it
				if (out->turn == 0 && p0[2] > nearest && p1[2] > nearest && p2[2] > nearest)
				{
					double const x0 = p0[0] / p0[2] * p11, y0 = p0[1] / p0[2] * p22;
					double const x1 = p1[0] / p1[2] * p11, y1 = p1[1] / p1[2] * p22;
					double const x2 = p2[0] / p2[2] * p11, y2 = p2[1] / p2[2] * p22;
					double const turn = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);

					// counterclockwise as seen is kept by culling the clockwise faces; and the other way round. A face seen edge-on (no turn) says nothing: the next one is asked
					out->turn = (turn > 1e-12) ? 1 : (turn < -1e-12) ? -1 : 0;
				}
			}
		}
	}

	float const pixel = 2.0f / (p22 * (float)viewportHeight);

	out->globe[0] = (float)(seed & 0xFFFFu) / 65536.0f;
	out->globe[1] = kGlobeCells;
	out->globe[2] = kGlobeShare;
	out->globe[3] = pixel;

	out->clouds[0] = out->clouds[1] = out->clouds[2] = 0.0f;
	out->clouds[3] = 1.0f;
	CloudsAt(seed, out->clouds);
	return true;
}
