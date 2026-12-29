// star_globe.cpp: see star_globe.h, and avpx/shaders/hlsl/starGlobe.psh for how its stars and clouds are made. Written 2026-12-08 for the AvP port.
//
// HOW IT IS DRAWN. A sphere of kGlobeRows by kGlobeColumns faces round the eye, seen from inside (a globe round the system with no back
// faces): of its faces, only those turned toward the inside are drawn. Its corners are fixed ways in the world,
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
#include "logstring.h"
#include "star_globe_data.h"   // the numbers it shares with OpenGL's globe: the kinds' colours, the noise, the globe's faces
#include "star_globe.h"

#include <math.h>
#include <stdint.h>

#include <vector>

extern float ViewMatrix[12];   // the eye's view of the level for this frame, set once by TranslationSetup (kshape.cpp)

// What the globe keeps on the card between drawings, seen by this file only.
namespace
{
	effectID_t globeEffect = kNullEffectID;   // starGlobe.vsh with starGlobe.psh
	bool globeTried = false;                  // tried once a card; one that can't be made is said once
	IDirect3DTexture9 *kindsPicture = 0;      // the star kinds' colours (MakeTheKindsPicture)
	IDirect3DVolumeTexture9 *noiseVolume = 0; // the clouds' noise (MakeTheNoise)

	// MakeTheKindsPicture: makes the picture of the star kinds' colours (one texel a kind, StarGlobeData::KindsColours) once; false when the card won't.
	bool MakeTheKindsPicture(LPDIRECT3DDEVICE9 device)
	{
		if (kindsPicture)
		{
			return true;
		}

		if (FAILED(device->CreateTexture(StarGlobeData::kKindsAcross, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &kindsPicture, NULL)) || !kindsPicture)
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

		uint8_t colours[StarGlobeData::kKindsAcross][3];

		StarGlobeData::KindsColours(colours);

		for (int at = 0; at < StarGlobeData::kKindsAcross; at++)
		{
			texels[at] = D3DCOLOR_ARGB(255, colours[at][0], colours[at][1], colours[at][2]);
		}

		kindsPicture->UnlockRect(0);
		return true;
	}

	// MakeTheNoise: makes the clouds' noise volume once (kNoiseTexels each way, StarGlobeData::NoiseBytes), each row where the card says it starts;
	// false when the card won't.
	bool MakeTheNoise(LPDIRECT3DDEVICE9 device)
	{
		if (noiseVolume)
		{
			return true;
		}

		if (FAILED(device->CreateVolumeTexture(StarGlobeData::kNoiseTexels, StarGlobeData::kNoiseTexels, StarGlobeData::kNoiseTexels, 1, 0, D3DFMT_L8, D3DPOOL_MANAGED, &noiseVolume, NULL)) || !noiseVolume)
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

		// each texel by its own place (StarGlobeData::NoiseBytes); the rows and slices as far apart as the card says
		std::vector<uint8_t> noise(StarGlobeData::kNoiseBytes);

		StarGlobeData::NoiseBytes(noise.data());

		for (int z = 0; z < StarGlobeData::kNoiseTexels; z++)
		{
			for (int y = 0; y < StarGlobeData::kNoiseTexels; y++)
			{
				unsigned char *const row = (unsigned char *)locked.pBits + (size_t)z * (size_t)locked.SlicePitch + (size_t)y * (size_t)locked.RowPitch;

				for (int x = 0; x < StarGlobeData::kNoiseTexels; x++)
				{
					row[x] = noise[((size_t)z * StarGlobeData::kNoiseTexels + y) * StarGlobeData::kNoiseTexels + x];
				}
			}
		}

		noiseVolume->UnlockBox(0);
		return true;
	}

	// ShaderMade: makes the globe's effect on first asking (said once in the log when it cannot be made); whether it is there.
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

	// Corner: one corner of the globe at a place in the eye's view, white, with no shine and no picture place.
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
		// one pixel's width on the sky is worked out from the viewport's height
		D3DVIEWPORT9 viewport;

		if (FAILED(device->GetViewport(&viewport)))
		{
			return false;
		}

		// the globe's faces and the numbers for its shader (star_globe_data.h): the same ones OpenGL's globe is drawn from
		StarGlobeData::Drawing made;

		if (!StarGlobeData::Make(seed, ViewMatrix, d3d.matProjection._11, d3d.matProjection._22, d3d.matProjection._33, d3d.matProjection._43, viewport.Height, &made))
		{
			return false;
		}

		static std::vector<D3DLVERTEX> vertices;
		vertices.clear();
		vertices.reserve(made.corners.size() / 3);

		for (size_t at = 0; at + 2 < made.corners.size(); at += 3)
		{
			double const corner[3] = { made.corners[at], made.corners[at + 1], made.corners[at + 2] };

			vertices.push_back(Corner(corner));
		}

		// the cull: from how the first face wholly in front of the eye turns as seen on the screen (star_globe_data.cpp): the card culls by the turn as it is SEEN
		DWORD const cull = (made.turn > 0) ? D3DCULL_CW : (made.turn < 0) ? D3DCULL_CCW : D3DCULL_NONE;

		float const *const globe = made.globe;
		float const *const clouds = made.clouds;
		float const (*const toWorld)[4] = made.toWorld;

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

// StarGlobe_Draw: see star_globe.h. Keeps every setting of the card first and puts it back after.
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

// StarGlobe_LetGo: see star_globe.h. Lets go of both pictures and forgets the effect, so all are made again.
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
