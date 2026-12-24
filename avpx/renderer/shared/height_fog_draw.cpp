// height_fog_draw.cpp: THE HEIGHT FOG drawn on the card (avpx/game/weather-water/height_fog.h says what it is and when; shaders/hlsl/heightFog.fxh has its sums
// and floodSnowFog.psh draws it). Written 2026-12-22 for the AvP port (the rain and snow proof of concept). Direct3D 9 only, for now.
//
// THE DEPTH THE FOG READS. A pixel's fog is summed along the line from the eye to what the pixel shows, so the pass needs each pixel's depth. Direct3D 9 can't
// read the game's own depth buffer, so while the fog is on, each frame starts (HeightFog_BeforeClear, from R_BeginScene, before the frame's clear) on a depth
// buffer of ours that the card CAN read as a picture: the kind the cards call INTZ, 24 bits of depth and 8 of stencil, as the game's own (D24S8), so the
// shadows' and the snow's stencil work the same on it. It is the screen's size. The frame is drawn on it as on the game's own; the fog pass reads it; what
// follows the fog (the rain, the flakes, the particles, the gun) is drawn on it too. When the fog goes off, the game's own is put back at the next frame's start.
// A card without INTZ, or an anti-aliased screen (the game never asks for one, d3_func.cpp; a depth picture can't be anti-aliased): no fog, and the log says why,
// once. (A depth pass of our own into a picture would serve such a card; it comes only if a card in the test lacks INTZ.)
//
// THE CEILING. The fog's thick layer lies under each raining module's top. A picture over the level seen from above holds, at each place, the top of the
// highest raining module there and a tenth of its height (the layer), blurred over about 10 m so where two modules meet the fog has no seam. The pass reads it
// at the place each pixel shows and at the eye, and takes the two halfway.
//
// SAFETY. Every box is a level's own (avpx_data.h AvPxRainModules, from the level file: hostile, Tao 3), so each is checked and its size held before use, and the
// picture is held at 512 a side. Everything the card makes is checked as made; what it refuses turns the fog off for the run and says so once. Nothing is read
// back from the card. What lives on the card alone (our depth buffer) is let go before a reset (device_reset_hooks.h) and made again after.
// READ FIRST: HeightFog_BeforeClear (each frame's start), then DrawThePass (the fog itself).

#ifndef USE_D3D9
// no other renderer draws the fog yet
#else

#include <math.h>
#include <string>
#include <vector>
#include "d3_func.h"
#include "renderer.h"
#include "device_reset_hooks.h"
#include "logstring.h"
#include "avpx_data.h"     // the level's raining modules: their boxes
#include "snow_tint.h"     // the developer tint: the fog's amount shown in white instead of its look
#include "height_fog.h"
#include "3dc.h"
#include "view.h"          // Global_VDB_Ptr: the eye's place in the world

extern float ViewMatrix[12];   // the camera's view of the level for this frame, set once by TranslationSetup (kshape.cpp)

namespace
{
	// THE FOG'S LOOK. The thin fog everywhere: 1 over this many mm (so 150 m of it hides two thirds of what is behind it). The layer's strength: looking
	// straight up from under it, the fog it holds is a third of this (9: 95 of every 100 parts hidden), and past the module's top it is solid.
	const float kThinFogPerMm = 1.0f / 150000.0f;
	const float kLayerStrength = 9.0f;
	const float kLayerShare = 0.1f;          // the layer: this share of the module's height, under its top
	// THE FOG'S COLOUR IS THE SKY'S (the backdrop's fill, d3d_render.cpp SkyLook_Colour: the sun's sky while a sun is up, else the level's black), never
	// darker than this. With nothing in the sky it is NIGHT, and the fog is dark (asked for in these words, relayed: "Ok dark fog, not gray", "It's night if
	// there is nothing in the sky"): a very dark night blue, so what is lit (a lamp, a flare, the snow's own light) shows through it by its distance and the
	// fog adds no grey veil of its own. The one knob for how dark a night fog is (it was a blue-grey 0.20, 0.22, 0.26: a grey veil)
	const float kFogFloor[3] = { 0.025f, 0.03f, 0.045f };

	// THE CEILING'S PICTURE: one texel this many mm (at least), at most this many texels a side; blurred this far each way (mm), twice
	const float kLeastCellMm = 1000.0f;
	const int kMostCells = 512;
	const float kBlurMm = 5000.0f;
	const int kMostBoxCoordinate = 10000000;   // 10 km: a box past this is no level's
	const int kMostBoxHeight = 2000000;        // 2 km

	// OUR DEPTH BUFFER (made on the frame's start while the fog is on)
	IDirect3DDevice9 *depthDevice = nullptr;
	IDirect3DTexture9 *depthPicture = nullptr;
	IDirect3DSurface9 *depthSurface = nullptr;
	IDirect3DSurface9 *gameDepth = nullptr;   // the game's own, held while ours is set, to be put back
	UINT depthWidth = 0, depthHeight = 0;
	int resetHolder = 0;
	bool hookAdded = false;
	bool refused = false;          // this card can't draw the fog: off for the run (the log said why)
	bool toldMade = false;
	bool toldNotOurs = false;
	bool toldNoEffect = false;
	bool toldNoCeiling = false;

	// THE CEILING'S PICTURE and the processor's copy of it (to read it at the eye)
	IDirect3DDevice9 *ceilingDevice = nullptr;
	IDirect3DTexture9 *ceilingPicture = nullptr;
	unsigned ceilingKey = 0;       // the boxes it was made from (BoxesKey), 0: none made
	bool ceilingFailed = false;
	int cellsX = 0, cellsZ = 0;
	float cellMm = 0.0f, lowX = 0.0f, lowZ = 0.0f;
	float ceilingLow = 0.0f, ceilingRange = 1.0f, layerLow = 0.0f, layerRange = 1.0f;
	std::vector<float> ceilingAt, layerAt;   // mm, cellsX * cellsZ each, row by row along z

	// whether the fog is drawn this frame (for the flakes, which come after it)
	bool drawnThisFrame = false;
	float eyeCeiling = 0.0f, eyeLayer = 1000.0f;

	void Release(IUnknown *thing)
	{
		if (thing)
		{
			thing->Release();
		}
	}

	// Ours let go of. The game's own depth buffer is set back first if ours is the frame's, so nothing is left pointing at a surface that's gone
	void LetGoOfTheDepth(void *)
	{
		if (depthSurface && depthDevice && depthDevice == d3d.lpD3DDevice && gameDepth)
		{
			IDirect3DSurface9 *current = nullptr;

			if (SUCCEEDED(depthDevice->GetDepthStencilSurface(&current)) && current == depthSurface)
			{
				depthDevice->SetDepthStencilSurface(gameDepth);
			}

			Release(current);
		}

		Release(depthSurface);
		Release(depthPicture);
		Release(gameDepth);
		depthSurface = nullptr;
		depthPicture = nullptr;
		gameDepth = nullptr;
		depthDevice = nullptr;
		depthWidth = depthHeight = 0;
	}

	void Refuse(std::string const &why)
	{
		LetGoOfTheDepth(nullptr);
		refused = true;
		LogString("height fog: off for this run: " + why);
	}

	D3DFORMAT const kReadableDepth = (D3DFORMAT)MAKEFOURCC('I', 'N', 'T', 'Z');

	// Ours made at the screen's size: false (and the reason said, the fog off) when the card can't
	bool MakeTheDepth(IDirect3DDevice9 *device, UINT width, UINT height)
	{
		LetGoOfTheDepth(nullptr);

		IDirect3D9 *direct3D = nullptr;
		D3DDEVICE_CREATION_PARAMETERS made;
		D3DDISPLAYMODE mode;
		bool const can = SUCCEEDED(device->GetDirect3D(&direct3D)) && direct3D && SUCCEEDED(device->GetCreationParameters(&made)) &&
		                 SUCCEEDED(device->GetDisplayMode(0, &mode)) &&
		                 SUCCEEDED(direct3D->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_TEXTURE, kReadableDepth));

		Release(direct3D);

		if (!can)
		{
			Refuse("this card has no depth buffer it can read as a picture (INTZ)");
			return false;
		}

		if (FAILED(device->CreateTexture(width, height, 1, D3DUSAGE_DEPTHSTENCIL, kReadableDepth, D3DPOOL_DEFAULT, &depthPicture, NULL)) || !depthPicture ||
		    FAILED(depthPicture->GetSurfaceLevel(0, &depthSurface)) || !depthSurface)
		{
			Refuse("the card wouldn't make a readable depth buffer of " + std::to_string(width) + " x " + std::to_string(height));
			return false;
		}

		// with no hook, a reset would find it still held and be refused (device_reset_hooks.h), so none is kept
		if (!hookAdded)
		{
			hookAdded = DeviceReset_Add(&resetHolder, LetGoOfTheDepth);
		}

		if (!hookAdded)
		{
			Refuse("no room for its hook to let go of it before a reset");
			return false;
		}

		depthDevice = device;
		depthWidth = width;
		depthHeight = height;

		if (!toldMade)
		{
			LogString("height fog: the frame's depth is now a picture the card reads (INTZ, " + std::to_string(width) + " x " + std::to_string(height) + ")");
			toldMade = true;
		}

		return true;
	}

	// The game's own depth buffer back as the frame's, and ours let go of
	void PutTheGameDepthBack()
	{
		if (depthPicture || gameDepth)
		{
			LetGoOfTheDepth(nullptr);
		}
	}

	// A number for the level's boxes as they are, so a picture made for one level is never taken for another's
	unsigned BoxesKey()
	{
		unsigned key = 2166136261u;

		for (int i = 0; i < AvPxRainModuleCount && i < kAvPxRainMostModules; i++)
		{
			AvPxRainModule const &m = AvPxRainModules[i];
			int const values[6] = { m.xMin, m.yMin, m.zMin, m.xMax, m.yMax, m.zMax };

			for (int v = 0; v < 6; v++)
			{
				key = (key ^ (unsigned)values[v]) * 16777619u;
			}
		}

		return key == 0 ? 1u : key;
	}

	bool BoxIsSound(AvPxRainModule const &m)
	{
		int const values[6] = { m.xMin, m.yMin, m.zMin, m.xMax, m.yMax, m.zMax };

		for (int v = 0; v < 6; v++)
		{
			if (values[v] < -kMostBoxCoordinate || values[v] > kMostBoxCoordinate)
			{
				return false;
			}
		}

		return m.xMax > m.xMin && m.zMax > m.zMin && m.yMax > m.yMin && m.yMax - m.yMin <= kMostBoxHeight;
	}

	// One pass of a box blur along x (alongX) or z, radius cells each way, the edges held
	void Blur(std::vector<float> &values, bool alongX, int radius)
	{
		std::vector<float> was = values;

		for (int z = 0; z < cellsZ; z++)
		{
			for (int x = 0; x < cellsX; x++)
			{
				float sum = 0.0f;

				for (int k = -radius; k <= radius; k++)
				{
					int const sx = alongX ? (x + k < 0 ? 0 : (x + k >= cellsX ? cellsX - 1 : x + k)) : x;
					int const sz = alongX ? z : (z + k < 0 ? 0 : (z + k >= cellsZ ? cellsZ - 1 : z + k));
					sum += was[(size_t)sz * (size_t)cellsX + (size_t)sx];
				}

				values[(size_t)z * (size_t)cellsX + (size_t)x] = sum / (float)(2 * radius + 1);
			}
		}
	}

	// THE CEILING'S PICTURE made from the level's raining modules (and again when they change): false when there is none to make or the card won't
	bool MakeTheCeiling(IDirect3DDevice9 *device)
	{
		unsigned const key = BoxesKey();

		if (ceilingPicture && ceilingDevice == device && ceilingKey == key)
		{
			return true;
		}

		if (ceilingFailed && ceilingKey == key)
		{
			return false;
		}

		Release(ceilingPicture);
		ceilingPicture = nullptr;
		ceilingDevice = nullptr;
		ceilingKey = key;
		ceilingFailed = true;   // until made

		// the boxes' reach seen from above, and the highest top (y grows down: the least yMin)
		bool any = false;
		int boxes = 0, badBoxes = 0;
		float x0 = 0.0f, x1 = 0.0f, z0 = 0.0f, z1 = 0.0f, highestTop = 0.0f, highestLayer = 0.0f;

		for (int i = 0; i < AvPxRainModuleCount && i < kAvPxRainMostModules; i++)
		{
			AvPxRainModule const &m = AvPxRainModules[i];

			if (!BoxIsSound(m))
			{
				badBoxes++;
				continue;
			}

			float const top = (float)m.yMin;
			float const layer = kLayerShare * (float)(m.yMax - m.yMin);

			if (!any || top < highestTop)
			{
				highestTop = top;
				highestLayer = layer;
			}

			x0 = any ? fminf(x0, (float)m.xMin) : (float)m.xMin;
			x1 = any ? fmaxf(x1, (float)m.xMax) : (float)m.xMax;
			z0 = any ? fminf(z0, (float)m.zMin) : (float)m.zMin;
			z1 = any ? fmaxf(z1, (float)m.zMax) : (float)m.zMax;
			any = true;
			boxes++;
		}

		if (!any)
		{
			if (!toldNoCeiling)
			{
				LogString("height fog: the level has no raining module" + std::string(badBoxes ? " with a sound box" : "") + ", so no fog is drawn");
				toldNoCeiling = true;
			}

			return false;
		}

		// a margin of the blur's reach round them, so the picture's edge is past where the blur reaches
		x0 -= 2.0f * kBlurMm;
		z0 -= 2.0f * kBlurMm;
		x1 += 2.0f * kBlurMm;
		z1 += 2.0f * kBlurMm;
		float const widest = fmaxf(x1 - x0, z1 - z0);
		cellMm = fmaxf(kLeastCellMm, widest / (float)(kMostCells - 1));
		cellsX = (int)ceilf((x1 - x0) / cellMm);
		cellsZ = (int)ceilf((z1 - z0) / cellMm);
		cellsX = cellsX < 1 ? 1 : (cellsX > kMostCells ? kMostCells : cellsX);
		cellsZ = cellsZ < 1 ? 1 : (cellsZ > kMostCells ? kMostCells : cellsZ);
		lowX = x0;
		lowZ = z0;

		// each cell: the highest top of the boxes over its middle, and that box's layer; under none, the level's highest
		size_t const cells = (size_t)cellsX * (size_t)cellsZ;
		ceilingAt.assign(cells, highestTop);
		layerAt.assign(cells, highestLayer);
		std::vector<unsigned char> covered(cells, 0);

		for (int i = 0; i < AvPxRainModuleCount && i < kAvPxRainMostModules; i++)
		{
			AvPxRainModule const &m = AvPxRainModules[i];

			if (!BoxIsSound(m))
			{
				continue;
			}

			int const cx0 = (int)floorf(((float)m.xMin - lowX) / cellMm), cx1 = (int)floorf(((float)m.xMax - lowX) / cellMm);
			int const cz0 = (int)floorf(((float)m.zMin - lowZ) / cellMm), cz1 = (int)floorf(((float)m.zMax - lowZ) / cellMm);
			float const top = (float)m.yMin;
			float const layer = kLayerShare * (float)(m.yMax - m.yMin);

			for (int z = cz0 < 0 ? 0 : cz0; z <= cz1 && z < cellsZ; z++)
			{
				for (int x = cx0 < 0 ? 0 : cx0; x <= cx1 && x < cellsX; x++)
				{
					size_t const at = (size_t)z * (size_t)cellsX + (size_t)x;

					if (!covered[at] || top < ceilingAt[at])
					{
						ceilingAt[at] = top;
						layerAt[at] = layer;
						covered[at] = 1;
					}
				}
			}
		}

		int const radius = (int)(kBlurMm / cellMm + 0.5f);

		for (int pass = 0; pass < 2 && radius > 0; pass++)
		{
			Blur(ceilingAt, true, radius);
			Blur(ceilingAt, false, radius);
			Blur(layerAt, true, radius);
			Blur(layerAt, false, radius);
		}

		// the values' reach, so 8 bits a value span only what the level has
		ceilingLow = ceilingAt[0];
		float ceilingHigh = ceilingAt[0];
		layerLow = layerAt[0];
		float layerHigh = layerAt[0];

		for (size_t c = 0; c < cells; c++)
		{
			ceilingLow = fminf(ceilingLow, ceilingAt[c]);
			ceilingHigh = fmaxf(ceilingHigh, ceilingAt[c]);
			layerLow = fminf(layerLow, layerAt[c]);
			layerHigh = fmaxf(layerHigh, layerAt[c]);
		}

		ceilingRange = ceilingHigh - ceilingLow > 1.0f ? ceilingHigh - ceilingLow : 1.0f;
		layerRange = layerHigh - layerLow > 1.0f ? layerHigh - layerLow : 1.0f;

		// the picture: red the ceiling, green the layer, each as a share of its reach (A8R8G8B8: every card has it, and filters it)
		if (FAILED(device->CreateTexture((UINT)cellsX, (UINT)cellsZ, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &ceilingPicture, NULL)) || !ceilingPicture)
		{
			ceilingPicture = nullptr;
			LogString("height fog: the card wouldn't make the ceiling's picture, so no fog is drawn this level");
			return false;
		}

		D3DLOCKED_RECT locked;

		if (FAILED(ceilingPicture->LockRect(0, &locked, NULL, 0)) || !locked.pBits || locked.Pitch < cellsX * 4)
		{
			Release(ceilingPicture);
			ceilingPicture = nullptr;
			LogString("height fog: the card wouldn't let the ceiling's picture be written, so no fog is drawn this level");
			return false;
		}

		for (int z = 0; z < cellsZ; z++)
		{
			unsigned char *const row = (unsigned char *)locked.pBits + (size_t)z * (size_t)locked.Pitch;

			for (int x = 0; x < cellsX; x++)
			{
				size_t const at = (size_t)z * (size_t)cellsX + (size_t)x;
				float const c = (ceilingAt[at] - ceilingLow) / ceilingRange;
				float const l = (layerAt[at] - layerLow) / layerRange;

				row[x * 4 + 0] = 0;                                                                  // blue
				row[x * 4 + 1] = (unsigned char)(l < 0.0f ? 0 : (l > 1.0f ? 255 : (int)(l * 255.0f + 0.5f)));   // green: the layer
				row[x * 4 + 2] = (unsigned char)(c < 0.0f ? 0 : (c > 1.0f ? 255 : (int)(c * 255.0f + 0.5f)));   // red: the ceiling
				row[x * 4 + 3] = 255;
			}
		}

		ceilingPicture->UnlockRect(0);
		ceilingDevice = device;
		ceilingFailed = false;

		LogString("height fog: the ceiling's picture from " + std::to_string(boxes) + " raining modules (" + std::to_string(badBoxes) + " boxes refused): " +
		          std::to_string(cellsX) + " x " + std::to_string(cellsZ) + " of " + std::to_string((int)cellMm) + " mm, tops " + std::to_string((int)ceilingLow) + " to " +
		          std::to_string((int)(ceilingLow + ceilingRange)) + ", layers " + std::to_string((int)layerLow) + " to " + std::to_string((int)(layerLow + layerRange)) + " mm");
		return true;
	}

	// The ceiling and the layer at a place, read from the processor's copy as the card reads its picture (the four nearest texels blended)
	void CeilingAt(float x, float z, float *ceiling, float *layer)
	{
		float const u = (x - lowX) / cellMm - 0.5f;
		float const v = (z - lowZ) / cellMm - 0.5f;
		float const fu = floorf(u), fv = floorf(v);
		float const su = u - fu, sv = v - fv;
		float c = 0.0f, l = 0.0f;

		for (int k = 0; k < 4; k++)
		{
			int cx = (int)fu + (k & 1), cz = (int)fv + (k >> 1);
			cx = cx < 0 ? 0 : (cx >= cellsX ? cellsX - 1 : cx);
			cz = cz < 0 ? 0 : (cz >= cellsZ ? cellsZ - 1 : cz);
			float const w = ((k & 1) ? su : 1.0f - su) * ((k >> 1) ? sv : 1.0f - sv);
			size_t const at = (size_t)cz * (size_t)cellsX + (size_t)cx;
			c += w * ceilingAt[at];
			l += w * layerAt[at];
		}

		*ceiling = c;
		*layer = l;
	}
}

void HeightFog_BeforeClear()
{
	IDirect3DDevice9 *const device = d3d.lpD3DDevice;
	drawnThisFrame = false;

	if (!device)
	{
		return;
	}

	// (the snow's alpha test reads the same depth, to paint the level by its distance: snow_tint.h)
	if ((!HeightFog_On() && !AvPxSnowAlphaTest_On()) || refused)
	{
		PutTheGameDepthBack();
		return;
	}

	if (d3d.d3dpp.MultiSampleType != D3DMULTISAMPLE_NONE)
	{
		Refuse("the screen is anti-aliased, and a depth picture can't be");
		return;
	}

	// the screen's size: the back buffer's
	IDirect3DSurface9 *screen = nullptr;
	D3DSURFACE_DESC size;
	bool const sized = SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen)) && screen && SUCCEEDED(screen->GetDesc(&size));

	Release(screen);

	if (!sized || size.Width == 0 || size.Height == 0 || size.MultiSampleType != D3DMULTISAMPLE_NONE)
	{
		return;   // no frame of ours this time: the game's own depth stays
	}

	if (!depthPicture || depthDevice != device || depthWidth != size.Width || depthHeight != size.Height)
	{
		if (!MakeTheDepth(device, size.Width, size.Height))
		{
			return;
		}
	}

	IDirect3DSurface9 *current = nullptr;

	if (FAILED(device->GetDepthStencilSurface(&current)))
	{
		current = nullptr;
	}

	if (current != depthSurface)
	{
		// the game's own, kept to be put back (the first frame; after that it is held already)
		if (!gameDepth && current)
		{
			gameDepth = current;
			current = nullptr;
		}

		if (gameDepth)
		{
			device->SetDepthStencilSurface(depthSurface);
		}
	}

	Release(current);
}

// Whether the frame is drawn on our depth (*ours), and on a picture of its size (*fits)
static void FrameOnOurs(IDirect3DDevice9 *device, bool *ours, bool *fits)
{
	IDirect3DSurface9 *current = nullptr, *target = nullptr;
	D3DSURFACE_DESC targetSize;

	*ours = SUCCEEDED(device->GetDepthStencilSurface(&current)) && current == depthSurface;
	*fits = SUCCEEDED(device->GetRenderTarget(0, &target)) && target && SUCCEEDED(target->GetDesc(&targetSize)) && targetSize.Width == depthWidth &&
	        targetSize.Height == depthHeight;

	Release(current);
	Release(target);
}

// The fog's pass, or (distanceRed) the snow's alpha test's level painted red by its distance from the eye (snow_tint.h): the same pass over the whole
// screen, reading the same depth, but writing a solid red, 1 near the eye down to 0.3 at 5 m and past, where the fog would lay its colour. True when drawn
static bool DrawThePass(int skyColour, bool distanceRed)
{
	IDirect3DDevice9 *const device = d3d.lpD3DDevice;

	if (!device || !(distanceRed ? AvPxSnowAlphaTest_On() : HeightFog_On()) || refused || !depthPicture || !depthSurface || depthDevice != device || !Global_VDB_Ptr)
	{
		return false;
	}

	if (d3d.heightFogEffect == kNullEffectID || !d3d.mainDecl)
	{
		if (!toldNoEffect)
		{
			LogString("height fog: shadowBlur.vsh or floodSnowFog.psh didn't load, so no fog is drawn");
			toldNoEffect = true;
		}

		return false;
	}

	// the frame must be on ours, and the picture it draws on the same size (a frame drawn elsewhere, such as the level editor's panes, gets no fog)
	bool ours = false, fits = false;

	FrameOnOurs(device, &ours, &fits);

	if (!ours || !fits)
	{
		if (!toldNotOurs)
		{
			LogString(std::string("height fog: this frame isn't drawn on the fog's depth") + (ours ? " at its size" : "") + ", so it has no fog (said once)");
			toldNotOurs = true;
		}

		return false;
	}

	if (!distanceRed && !MakeTheCeiling(device))   // (the level by distance reads no ceiling)
	{
		return false;
	}

	// THE PLACE ON THE SCREEN BACK TO THE WORLD. The game places a point (x, y, z, 1) on the screen as its shaders do (floodSnowVolume.vsh): the view's three
	// lines, y turned over, then the projection read down its columns. That is one 4 x 4 matrix; its inverse takes the screen's place and depth back.
	D3DXMATRIX projectionDown;
	D3DXMatrixTranspose(&projectionDown, &d3d.matProjection);
	float view[4][4] = {};

	for (int r = 0; r < 3; r++)
	{
		for (int c = 0; c < 4; c++)
		{
			view[r][c] = ViewMatrix[r * 4 + c] * (r == 1 ? -1.0f : 1.0f);
		}
	}

	view[3][3] = 1.0f;
	D3DXMATRIX toScreen;

	for (int r = 0; r < 4; r++)
	{
		for (int c = 0; c < 4; c++)
		{
			float sum = 0.0f;

			for (int k = 0; k < 4; k++)
			{
				sum += projectionDown.m[r][k] * view[k][c];
			}

			toScreen.m[r][c] = sum;
		}
	}

	D3DXMATRIX back, backColumns;

	if (!D3DXMatrixInverse(&back, NULL, &toScreen))
	{
		return false;   // a view that can't be turned back (none the game makes): no fog this frame
	}

	D3DXMatrixTranspose(&backColumns, &back);   // the shader takes it a column to a register

	D3DVIEWPORT9 viewport;

	if (FAILED(device->GetViewport(&viewport)) || viewport.Width == 0 || viewport.Height == 0)
	{
		return false;
	}

	float const eyeX = (float)Global_VDB_Ptr->VDB_World.vx, eyeY = (float)Global_VDB_Ptr->VDB_World.vy, eyeZ = (float)Global_VDB_Ptr->VDB_World.vz;
	if (!distanceRed)
	{
		CeilingAt(eyeX, eyeZ, &eyeCeiling, &eyeLayer);
	}

	float const eye[4] = { eyeX, eyeY, eyeZ, 0.0f };
	float const screen[4] = { 1.0f / (float)depthWidth, 1.0f / (float)depthHeight, (float)viewport.X, (float)viewport.Y };
	float const fieldPlace[4] = { lowX, lowZ, 1.0f / ((float)cellsX * cellMm), 1.0f / ((float)cellsZ * cellMm) };
	float const fieldRange[4] = { ceilingLow, ceilingRange, layerLow, layerRange };
	float const fogLook[4] = { kThinFogPerMm, kLayerStrength, eyeCeiling, eyeLayer };
	float const colour[4] = { fmaxf((float)((skyColour >> 16) & 255) / 255.0f, kFogFloor[0]), fmaxf((float)((skyColour >> 8) & 255) / 255.0f, kFogFloor[1]),
	                          fmaxf((float)(skyColour & 255) / 255.0f, kFogFloor[2]), 1.0f };
	float const viewSize[4] = { 2.0f / (float)viewport.Width, 2.0f / (float)viewport.Height, 0.0f, 0.0f };
	float const tint[4] = { AvPxSnowTint_On() ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };

	d3d.effectSystem->SetActive(d3d.heightFogEffect);
	device->SetPixelShaderConstantF(0, eye, 1);
	device->SetPixelShaderConstantF(1, (const float *)&backColumns, 4);
	device->SetPixelShaderConstantF(5, screen, 1);
	device->SetPixelShaderConstantF(6, fieldPlace, 1);
	device->SetPixelShaderConstantF(7, fieldRange, 1);
	device->SetPixelShaderConstantF(8, fogLook, 1);
	device->SetPixelShaderConstantF(9, colour, 1);
	device->SetPixelShaderConstantF(10, viewSize, 1);
	device->SetPixelShaderConstantF(30, tint, 1);
	float const mode[4] = { distanceRed ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };   // floodSnowFog.psh's Mode: 1, the level red by its distance
	device->SetPixelShaderConstantF(11, mode, 1);

	// THE CARD'S SETTINGS for the pass, each put back after as it was: no depth test (the pass reads the depth instead), blended over the picture by the fog's
	// share, no stencil, both sides; the depth picture read texel for texel, the ceiling's blended
	D3DRENDERSTATETYPE const states[] = { D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP, D3DRS_ALPHATESTENABLE,
	                                      D3DRS_STENCILENABLE, D3DRS_CULLMODE, D3DRS_COLORWRITEENABLE, D3DRS_SEPARATEALPHABLENDENABLE, D3DRS_SCISSORTESTENABLE };
	DWORD const want[] = { D3DZB_FALSE, FALSE, TRUE, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, D3DBLENDOP_ADD, FALSE, FALSE, D3DCULL_NONE, 0xF, FALSE, FALSE };
	int const stateCount = (int)(sizeof(states) / sizeof(states[0]));
	DWORD was[sizeof(states) / sizeof(states[0])];

	for (int s = 0; s < stateCount; s++)
	{
		device->GetRenderState(states[s], &was[s]);
		device->SetRenderState(states[s], want[s]);
	}

	D3DSAMPLERSTATETYPE const samplerStates[] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV };
	DWORD const samplerWant[2][5] = { { D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP },
	                                  { D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP } };
	DWORD samplerWas[2][5];

	// (the game's record of stages 0 and 1 says "not known": they are given their pictures directly below and left with none. It once said NO_TEXTURE, which is the
	// white picture's own name, so the rain, drawn next and asking for white, was given nothing and fell black: flood_snow_draw.cpp says the whole of it)
	R_ForgetTexture(0);
	R_ForgetTexture(1);

	for (DWORD stage = 0; stage < 2; stage++)
	{
		for (int k = 0; k < 5; k++)
		{
			device->GetSamplerState(stage, samplerStates[k], &samplerWas[stage][k]);
			device->SetSamplerState(stage, samplerStates[k], samplerWant[stage][k]);
		}
	}

	// The depth is read while no depth buffer is set: a card may not read the one it is drawing with
	device->SetDepthStencilSurface(NULL);
	device->SetTexture(0, depthPicture);
	device->SetTexture(1, ceilingPicture);

	// the whole screen, as the light passes draw it (render_seam.cpp ScreenRectangle; shadowBlur.vsh leaves the corners where they are)
	D3DLVERTEX const corners[4] =
	{
		{ -1.0f,  1.0f, 0.0f, 0, 0, 0.0f, 0.0f },
		{  1.0f,  1.0f, 0.0f, 0, 0, 1.0f, 0.0f },
		{ -1.0f, -1.0f, 0.0f, 0, 0, 0.0f, 1.0f },
		{  1.0f, -1.0f, 0.0f, 0, 0, 1.0f, 1.0f },
	};

	d3d.mainDecl->Set();
	bool const drawn = SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(D3DLVERTEX)));
	drawnThisFrame = drawnThisFrame || (drawn && !distanceRed);   // (the flakes fade into the fog only)

	device->SetTexture(0, NULL);
	device->SetTexture(1, NULL);
	device->SetDepthStencilSurface(depthSurface);

	for (DWORD stage = 0; stage < 2; stage++)
	{
		for (int k = 0; k < 5; k++)
		{
			device->SetSamplerState(stage, samplerStates[k], samplerWas[stage][k]);
		}
	}

	for (int s = 0; s < stateCount; s++)
	{
		device->SetRenderState(states[s], was[s]);
	}
	return drawn;
}

void HeightFog_DrawOnCard(int skyColour)
{
	DrawThePass(skyColour, false);
}

// The snow's alpha test (snow_tint.h): the level painted red by its distance from the eye, over the whole screen, before the snow. False when it can't be
// (no readable depth: the caller then paints it flat red)
bool HeightFog_PaintTheLevelByDistance()
{
	return DrawThePass(0, true);
}

// THE DEPTH LENT to another pass (height_fog.h): only while the frame is on ours at its size, as for the fog's own pass, and once at a time
static bool depthLent = false;

IDirect3DTexture9 *HeightFog_LendDepth()
{
	IDirect3DDevice9 *const device = d3d.lpD3DDevice;

	if (!device || refused || depthLent || !depthPicture || !depthSurface || depthDevice != device)
	{
		return nullptr;
	}

	bool ours = false, fits = false;

	FrameOnOurs(device, &ours, &fits);

	if (!ours || !fits || FAILED(device->SetDepthStencilSurface(NULL)))
	{
		return nullptr;
	}

	depthLent = true;
	return depthPicture;
}

void HeightFog_TakeDepthBack()
{
	if (depthLent && depthSurface && depthDevice && depthDevice == d3d.lpD3DDevice)
	{
		depthDevice->SetDepthStencilSurface(depthSurface);
	}

	depthLent = false;
}

void HeightFog_FlakeLook(float look[8])
{
	for (int i = 0; i < 8; i++)
	{
		look[i] = 0.0f;
	}

	if (drawnThisFrame)
	{
		look[0] = eyeCeiling;
		look[1] = eyeLayer;
		look[2] = kThinFogPerMm;
		look[3] = kLayerStrength;
		look[4] = 1.0f;
	}
}

#endif   // USE_D3D9
