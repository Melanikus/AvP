// star_globe.cpp: see star_globe.h, and shaders/starGlobe.psh for how its stars and clouds are made. Written 2026-12-08 for the AvP port.
//
// HOW IT IS DRAWN. A sphere of kGlobeRows by kGlobeColumns faces round the eye, seen from inside (asked for as "a 'globe' with no
// backfacing holding the system"): of its faces, only those turned toward the inside are drawn. Its corners are fixed ways in the world,
// turned into the eye's view each frame (view_ways.h), so its stars and clouds keep their places as the view turns, and it is round the
// eye, so it never comes nearer as the eye moves. Which way round a face turns on the screen depends on the view (the game's turns up over),
// so the card's cull is chosen each frame from how one face in front of the eye turns there: the card culls by the turn as it is SEEN on the
// screen, up being up there, as in the projection's own x and y. (The first cut took the card's rows, y down, for the screen, and culled every
// face: its stills had not one pixel of the globe.)
//
// ITS TWO PICTURES, made in code once a card, on the managed pool so they outlive a reset:
// - THE STAR KINDS' COLOURS (kKindRows), which the shader tints its nearly white stars with;
// - THE NOISE VOLUME the gas clouds are made from: kNoiseTexels each way of random numbers, each from its own place by a fixed mix of bits
//   (NoiseAt: never the C library's rand, never the time), so it is the same on every run and every card. The card smooths between its
//   texels and wraps at its edges, so the clouds have no seam. Each system's clouds are another part of the same volume (CloudsAt).

#include "3dc.h"
#include "d3_func.h"
#include "logString.h"
#include "star_system.h"   // the star kinds' colours (StarSystem::StarKindNumber)
#include "view_ways.h"
#include "star_globe.h"

#include <math.h>
#include <stdint.h>

#include <vector>

extern float ViewMatrix[12];   // the eye's view of the level for this frame, set once by TranslationSetup (kshape.cpp)

namespace
{
	effectID_t globeEffect = kNullEffectID;   // starGlobe.vsh with starGlobe.psh
	bool globeTried = false;                  // tried once a card; one that can't be made is said once
	IDirect3DTexture9 *kindsPicture = 0;      // the star kinds' colours (MakeTheKindsPicture)
	IDirect3DVolumeTexture9 *noiseVolume = 0; // the clouds' noise (MakeTheNoise)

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
	int const kKindsAcross = 16;
	int const kKindRows[kKindsAcross] =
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

	// THE NOISE VOLUME (starGlobe.psh kNoiseTexels): its size each way, and the fixed number its bits are mixed with (picked once; any other
	// gives other clouds, the same on every run)
	int const kNoiseTexels = 32;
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

	// Where in the noise this system's clouds are, in texels: three numbers from its seed's bits, each 0 to under kNoiseTexels
	void CloudsAt(unsigned int seed, float out[3])
	{
		out[0] = (float)((seed >> 0) & 1023u) / 1024.0f * (float)kNoiseTexels;
		out[1] = (float)((seed >> 10) & 1023u) / 1024.0f * (float)kNoiseTexels;
		out[2] = (float)((seed >> 20) & 1023u) / 1024.0f * (float)kNoiseTexels;
	}

	bool MakeTheKindsPicture(LPDIRECT3DDEVICE9 device)
	{
		if (kindsPicture)
		{
			return true;
		}

		if (FAILED(device->CreateTexture(kKindsAcross, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &kindsPicture, NULL)) || !kindsPicture)
		{
			kindsPicture = 0;
			return false;
		}

		D3DLOCKED_RECT locked;

		if (FAILED(kindsPicture->LockRect(0, &locked, NULL, 0)) || !locked.pBits)
		{
			kindsPicture->Release();
			kindsPicture = 0;
			return false;
		}

		D3DCOLOR *const texels = (D3DCOLOR *)locked.pBits;

		for (int at = 0; at < kKindsAcross; at++)
		{
			StarSystem::StarKind const &kind = StarSystem::StarKindNumber(kKindRows[at]);

			texels[at] = D3DCOLOR_ARGB(255, kind.red & 255, kind.green & 255, kind.blue & 255);
		}

		kindsPicture->UnlockRect(0);
		return true;
	}

	bool MakeTheNoise(LPDIRECT3DDEVICE9 device)
	{
		if (noiseVolume)
		{
			return true;
		}

		if (FAILED(device->CreateVolumeTexture(kNoiseTexels, kNoiseTexels, kNoiseTexels, 1, 0, D3DFMT_L8, D3DPOOL_MANAGED, &noiseVolume, NULL)) || !noiseVolume)
		{
			noiseVolume = 0;
			return false;
		}

		D3DLOCKED_BOX locked;

		if (FAILED(noiseVolume->LockBox(0, &locked, NULL, 0)) || !locked.pBits)
		{
			noiseVolume->Release();
			noiseVolume = 0;
			return false;
		}

		// each texel by its own place; the rows and slices as far apart as the card says
		for (int z = 0; z < kNoiseTexels; z++)
		{
			for (int y = 0; y < kNoiseTexels; y++)
			{
				unsigned char *const row = (unsigned char *)locked.pBits + (size_t)z * (size_t)locked.SlicePitch + (size_t)y * (size_t)locked.RowPitch;

				for (int x = 0; x < kNoiseTexels; x++)
				{
					row[x] = NoiseAt((uint32_t)((z * kNoiseTexels + y) * kNoiseTexels + x));
				}
			}
		}

		noiseVolume->UnlockBox(0);
		return true;
	}

	bool ShaderMade()
	{
		if (!globeTried && d3d.effectSystem && d3d.mainDecl)
		{
			globeTried = true;
			globeEffect = d3d.effectSystem->Add("starGlobe", "starGlobe.vsh", "starGlobe.psh", d3d.mainDecl);

			if (globeEffect == kNullEffectID)
			{
				LogString("the star globe: its shader (starGlobe.vsh, starGlobe.psh) couldn't be made, so no stars or clouds are drawn round the system");
			}
		}

		return globeEffect != kNullEffectID;
	}

	D3DLVERTEX Corner(double const at[3])
	{
		D3DLVERTEX made;

		made.x = (float)at[0];
		made.y = (float)at[1];
		made.z = (float)at[2];
		made.color = 0xFFFFFFFFu;
		made.specular = 0;
		made.u = 0.0f;
		made.v = 0.0f;
		return made;
	}

	// THE GLOBE (above), its settings on the card already kept by the caller (StarGlobe_Draw)
	// colourOnly: StarGlobe_Draw's (star_globe.h)
	bool DrawIt(LPDIRECT3DDEVICE9 device, unsigned int seed, bool colourOnly)
	{
		float toWorld[3][4];

		if (!ViewWays_BackToWorld(ViewMatrix, toWorld))
		{
			return false;
		}

		// its radius: between the projection's nearest and farthest, so no corner is cut off by either (their geometric middle). The
		// projection's depth is _33 + _43 / z, so its nearest is -_43 / _33 and its farthest _43 / (1 - _33)
		double const a = d3d.matProjection._33, b = d3d.matProjection._43;
		double const nearest = (a != 0.0) ? -b / a : 0.0, farthest = (a != 1.0) ? b / (1.0 - a) : 0.0;

		if (!(nearest > 0.0 && farthest > nearest))
		{
			return false;
		}

		double const radius = sqrt(nearest * farthest);

		// its corners: fixed ways in the world (the level's own x, y and z), turned into the view, at its radius round the eye
		static std::vector<D3DLVERTEX> vertices;
		vertices.clear();
		vertices.reserve((size_t)kGlobeRows * kGlobeColumns * 6);

		auto cornerAt = [&](int row, int column, double out[3])
		{
			double const down = 3.14159265358979 * (double)row / (double)kGlobeRows;            // from the top pole
			double const round = 6.28318530717959 * (double)column / (double)kGlobeColumns;
			float const way[3] = { (float)(sin(down) * cos(round)), (float)-cos(down), (float)(sin(down) * sin(round)) };
			double inView[3];

			if (!ViewWays_Way(ViewMatrix, way, inView))
			{
				inView[0] = inView[1] = 0.0;
				inView[2] = 1.0;
			}

			out[0] = inView[0] * radius;
			out[1] = inView[1] * radius;
			out[2] = inView[2] * radius;
		};

		// the cull: from how the first face wholly in front of the eye turns as seen on the screen (above); on the projection's own x and y,
		// the sign of the cross of three corners says it
		DWORD cull = D3DCULL_NONE;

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

					vertices.push_back(Corner(p0));
					vertices.push_back(Corner(p1));
					vertices.push_back(Corner(p2));

					if (cull == D3DCULL_NONE && p0[2] > nearest && p1[2] > nearest && p2[2] > nearest)
					{
						double const x0 = p0[0] / p0[2] * d3d.matProjection._11, y0 = p0[1] / p0[2] * d3d.matProjection._22;
						double const x1 = p1[0] / p1[2] * d3d.matProjection._11, y1 = p1[1] / p1[2] * d3d.matProjection._22;
						double const x2 = p2[0] / p2[2] * d3d.matProjection._11, y2 = p2[1] / p2[2] * d3d.matProjection._22;
						double const turn = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);

						// counterclockwise as seen is kept by culling the clockwise faces (D3DCULL_CW); and the other way round. A face
						// seen edge-on (no turn) says nothing: the next one is asked
						cull = (turn > 1e-12) ? D3DCULL_CW : (turn < -1e-12) ? D3DCULL_CCW : D3DCULL_NONE;
					}
				}
			}
		}

		// one pixel's width on the sky at the screen's middle: the projection's _22 is one over the tangent of half the view's height
		D3DVIEWPORT9 viewport;

		if (FAILED(device->GetViewport(&viewport)) || viewport.Height == 0 || !(d3d.matProjection._22 > 0.0f))
		{
			return false;
		}

		float const pixel = 2.0f / (d3d.matProjection._22 * (float)viewport.Height);
		float const globe[4] = { (float)(seed & 0xFFFFu) / 65536.0f, kGlobeCells, kGlobeShare, pixel };
		float clouds[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

		CloudsAt(seed, clouds);

		d3d.effectSystem->SetActive(globeEffect);
		d3d.effectSystem->SetVertexShaderConstant(globeEffect, 0, CONST_MATRIX, &d3d.matProjection);
		d3d.mainDecl->Set();
		device->SetPixelShaderConstantF(0, globe, 1);
		device->SetPixelShaderConstantF(1, &toWorld[0][0], 3);
		device->SetPixelShaderConstantF(4, clouds, 1);

		// the kinds' colours, one texel each, never smoothed
		device->SetTexture(0, kindsPicture);
		device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

		// the noise, smoothed between texels and wrapped at its edges (above)
		device->SetTexture(1, noiseVolume);
		device->SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		device->SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		device->SetSamplerState(1, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP);

		// over whatever was there, with no depth: everything after it is in front of it; no fixed-function stage, fog or light
		device->SetRenderState(D3DRS_LIGHTING, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, colourOnly ? (D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE) : 0xF);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_CULLMODE, cull);

		return SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(vertices.size() / 3), vertices.data(), sizeof(D3DLVERTEX)));
	}
}

bool StarGlobe_Draw(IDirect3DDevice9 *device, unsigned int seed, bool colourOnly)
{
	if (!device || !ShaderMade() || !MakeTheKindsPicture(device) || !MakeTheNoise(device))
	{
		return false;
	}

	IDirect3DStateBlock9 *asItWas = 0;

	if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &asItWas)) || !asItWas)
	{
		return false;
	}

	bool const drawn = DrawIt(device, seed, colourOnly);

	asItWas->Apply();
	asItWas->Release();
	return drawn;
}

void StarGlobe_LetGo()
{
	if (kindsPicture)
	{
		kindsPicture->Release();
		kindsPicture = 0;
	}

	if (noiseVolume)
	{
		noiseVolume->Release();
		noiseVolume = 0;
	}

	globeEffect = kNullEffectID;
	globeTried = false;
}
