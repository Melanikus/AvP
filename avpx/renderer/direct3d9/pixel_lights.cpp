// Lighting each pixel from the surface pictures. Written 2026-11-04 for the AvP port.
// Modified 2026-11-07 for the AvP port: each lamp is aimed its own way, from its place on the light list.
// Modified 2026-11-14 for the AvP port: every light pass is sent the lamp's look, its strength, half-distance, cone
// and spill, which the console can change playing alone (R-LAMP-1, shoulder_lamp.h).
//
// surface_pictures.cpp draws the frame's solid polygons once, so three pictures say how far away each pixel is, which way it faces and what
// colour its texture is. Everything here reads those. No light draws a polygon: each one is a rectangle on the screen, and the pictures say
// what's under it. So the work that belongs to the surface is done once a frame, and the work that belongs to a light is done once a light.
//
// THE LIGHT TOTAL: to keep every shadow visible, each light only takes its share of all the light on a pixel, which means knowing all the
// light on that pixel. That sum was the same for every light, so it's now worked out once and kept as a picture of its own. It holds two
// numbers a pixel. Lights baked into the walls are in the first, and are taken out by the mask. Lights added per pixel are in the second.
// A light is in one or the other, never both. Each light adds itself to this picture in a pass of its own, on only the part of the screen it
// can reach. One shader adding up every light at once would cost every pixel every light, whether it reached that pixel or not, so that's
// not what happens: the compiler can't look a light up by its number, and so it would have to look through the whole list for each light.
//
// WHAT THE PICTURES CAN'T DO: they hold one surface a pixel, so a polygon you can see through isn't in them, and per-pixel lights can't reach
// it. So a light left out of the game's lighting for an object is remembered, and each see-through corner of that object gets it back at
// the end of this file. That's the game's own sum. Glass keeps the light it always had, and takes no shadow, as in the original game.
//
// avpx/shaders/hlsl/lightShapes.fxh holds the sums the shaders share. The numbers come from shaders written earlier for the same job, and the look of
// flares and lamps depends on them, so change them only on purpose.

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "kshape.h"
#include "d3_func.h"
#include "d3d_render.h"
#include "logstring.h"
#include "light_reach.h"    // LightReach_Box: a planet's ring's part of the screen, as a light's reach (DrawSkyRingHalf)
#include "sky_ring.h"       // SkyRing::Bound (DrawSkyRingHalf)
#include "pixel_lights.h"
#include "sun_light.h"     // SunSums::kSkyLookNumbers, how many numbers the sky's look is
#include "pixel_look.h"
#include "shoulder_lamp.h"
#include "light_total_picture.h"
#include "surface_pictures.h"
#include "render_seam.h"
#include "light_passes.h"   // the light list's numbers, the samplers, and the four passes through the seam
#include "echo_sense.h"   // the Alien's echo mode: its own one-light shader (lightOneEcho.psh)
#include "hole_gas.h"     // the picture of a black hole's turning gas, made in code (HoleGas::Make)
#include <string.h>       // memcpy, for filling that picture

// Global_ShapePoints: the corners of the shape being drawn, as the game worked them out (avpx/renderer/shared/kshape.cpp).
extern VECTORCH *Global_ShapePoints;
// Global_ShapeVNormals: the same shape's corner normals.
extern VECTORCH *Global_ShapeVNormals;
// ShadowsPretendNoFloatBlend: -shadownofloatblend: the game does what it does on a card that can't add on a picture of numbers past 1, on any card
// (avpx/renderer/shared/d3d_render.cpp).
extern int ShadowsPretendNoFloatBlend;

// Where each number is in a light on the list, what a light's kind and look mean, and which sampler each picture goes on: light_passes.h,
// which every renderer's passes share (moved there 2026-12-15 for the AvP port)

// The sun's pass reads one picture more, on the sampler after the last of those: the game's cloud picture (lightSun.psh)
static const int kSamplerSunClouds = kNumSamplers;
texID_t SkyCloudsPicture();   // avpx/game/hud/d3d_hud.cpp: THE SKY'S CLOUDS (d3d_hud.h)

// THE FRAME AS IT IS, FOR A BLACK HOLE'S BENDING (added 2026-12-06 for the AvP port). A black hole bends the light of the sky behind it
// (avpx/shaders/hlsl/lightBend.fxh): a pixel near it shows what lies a little way off across the sky. The surface pictures can't give that, as a
// pixel of sky stays empty in them (surface_pictures.cpp), so the hole's pass reads a copy of the frame as drawn so far, on the sampler
// after the clouds', made just before the pass: one copy of the whole screen a frame, and only while the star is a black hole whose
// bending is on. The copy lives on the card alone, so PixelLights_Release lets it go before the device is reset, and the next frame that
// needs it makes it again. A frame the copy can't be made or filled on has its bending switched off (c20's last number sent as 0), so the
// shader never reads an old or empty copy.
static const int kSamplerFrameNow = kSamplerSunClouds + 1;
// frameNow: the copy of the frame (above); 0 until it is made.
static IDirect3DTexture9 *frameNow = 0;
static UINT frameNowWidth = 0;   // the copy's width
static UINT frameNowHeight = 0;   // and its height
static D3DFORMAT frameNowFormat = D3DFMT_UNKNOWN;   // and its kind, so a screen of another size or kind makes it again
// frameNowToldNo: the log has been told the copy could not be made (said once).
static bool frameNowToldNo = false;
// THE FRAME FOR A BODY IN FRONT OF THE SUN (2026-12-08: an eclipse drew the covered star black): while a body covers
// a star system's sun (SunLight_SunCovered), the frame is copied, and the bodies' pass reads it where a body hides the sun's disc, so the
// body's face there is the sky the frame held, as the rest of its face by day. The copy is made AFTER the sun's pass (the same day: a copy
// from before it lacked the sky light the sun's pass adds round the sun, so the covered disc read darker than the face round it near the
// contacts), and the shader reads it just outside the disc's edge (lightSkyBody.psh), where there is that sky light but none of the disc.
// A black hole's own copy, made before its pass for its lens, is used as it is. True for the frame the copy was made in
static bool frameNowForBodies = false;
// frameNowForBodiesToldNo: the same, for the bodies' copy.
static bool frameNowForBodiesToldNo = false;
// frameNowToldSize: the log has been told the copy's size (said once).
static bool frameNowToldSize = false;

// Lets the copy of the frame go; the next frame that needs it makes it again
static void ReleaseFrameNow()
{
	if (frameNow)
	{
		frameNow->Release();
		frameNow = 0;
	}
}

// Copies the frame as drawn so far, the picture the card draws on now, into frameNow, which is made (or made again at a new size or
// kind) when needed. width and height are the size the light total was made at, which the shaders find a pixel's place on a picture
// from (Screen, SetScreenConstant): a frame of any other size would be read in the wrong places, so it isn't copied. False, and the
// log says so once for each reason, when the frame is another size or the card can't make or fill the copy
static bool CopyTheFrameNow(LPDIRECT3DDEVICE9 device, UINT width, UINT height)
{
	IDirect3DSurface9 *target = 0;
	D3DSURFACE_DESC size = {};

	if (FAILED(device->GetRenderTarget(0, &target)) || !target)
	{
		return false;
	}

	bool done = SUCCEEDED(target->GetDesc(&size)) && size.Width > 0 && size.Height > 0;

	if (done && (size.Width != width || size.Height != height))
	{
		target->Release();

		if (!frameNowToldSize)
		{
			LogString("sun: the frame isn't the size the lights were made at, so a black hole's sky isn't bent (said once)");
			frameNowToldSize = true;
		}

		return false;
	}

	if (done && (!frameNow || frameNowWidth != size.Width || frameNowHeight != size.Height || frameNowFormat != size.Format))
	{
		ReleaseFrameNow();

		// a picture the card can draw on, in the frame's own size and kind, so the card copies the frame into it as it is
		done = SUCCEEDED(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, size.Format, D3DPOOL_DEFAULT, &frameNow, NULL)) && frameNow;

		if (done)
		{
			frameNowWidth = size.Width;
			frameNowHeight = size.Height;
			frameNowFormat = size.Format;
		}
		else
		{
			ReleaseFrameNow();
		}
	}

	IDirect3DSurface9 *into = 0;

	done = done && frameNow && SUCCEEDED(frameNow->GetSurfaceLevel(0, &into)) && into && SUCCEEDED(device->StretchRect(target, NULL, into, NULL, D3DTEXF_NONE));

	if (into)
	{
		into->Release();
	}

	target->Release();

	if (!done && !frameNowToldNo)
	{
		LogString("sun: the card couldn't copy the frame for a black hole's bending, so the sky behind it isn't bent (said once)");
		frameNowToldNo = true;
	}

	return done;
}

// THE BLACK HOLE'S GAS (added 2026-12-06 for the AvP port): the picture of its turning gas (avpx/game/weather-water/hole_gas.h, avpx/shaders/hlsl/holeGas.fxh), made
// once in code and put on the sampler after the frame's copy while the hole is drawn. It is HoleGas::kAround texels round the disc by
// HoleGas::kAcross rows across it, sized from those two, as they have changed before. It lives in the managed pool, which the card
// keeps through a reset, but PixelLights_Release lets it go with the pixel lights' other pictures, and the next frame with a hole makes
// it again. If it can't be made, a picture of one texel stands in: red 128 of 255 and alpha 255, which holeGas.fxh reads as the gas
// exactly as bright as it is without a picture (white would make it three times as bright, and no picture at all reads as 0.15 of it
// on most cards). If even that can't be made, the log says so once.
static const int kSamplerHoleGas = kSamplerFrameNow + 1;

// THE SECOND SUN'S SHADOW PICTURE in the stars' pass (PixelLights_AddSkyBodies; added 2026-12-08 for the AvP port, star system slice 5): a
// sampler of its own, 8, past the eight the game's R_SetTexture keeps track of (d3_func.cpp kMaxTextureStages), so putting the picture on
// it never leaves that list wrong. It is taken off again after the pass, since the picture is drawn on again next frame (StopReadingPictures
// clears only the first kNumSamplers)
static const int kSamplerSecondSun = 8;
static const uint32_t kHoleGasPlain = 0xFF800000u;   // alpha 255, red 128, green 0, blue 0: no streaks and no knots
// holeGasPicture: the black hole's gas picture on the card; 0 until made.
static IDirect3DTexture9 *holeGasPicture = 0;
// holeGasTried: whether it has been tried on this card.
static bool holeGasTried = false;
// holeGasToldNo: the log has been told it could not be made (said once).
static bool holeGasToldNo = false;

// Lets the gas picture go, so the next frame with a black hole makes it again
static void ReleaseHoleGas()
{
	if (holeGasPicture)
	{
		holeGasPicture->Release();
		holeGasPicture = 0;
	}

	holeGasTried = false;
}

// A managed picture of width x height 32-bit texels with alpha, filled from texels row by row. 0, with nothing kept, if the card can't
// make or fill it, or texels isn't that many
static IDirect3DTexture9 *MadePicture(LPDIRECT3DDEVICE9 device, UINT width, UINT height, std::vector<uint32_t> const &texels)
{
	IDirect3DTexture9 *picture = 0;
	D3DLOCKED_RECT locked = {};

	if (width == 0 || height == 0 || texels.size() != (size_t)width * height ||
		FAILED(device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &picture, NULL)) || !picture)
	{
		return 0;
	}

	// each row as the card lays it out: a row can take more room than its texels (its pitch), never less
	if (FAILED(picture->LockRect(0, &locked, NULL, 0)) || !locked.pBits || locked.Pitch < 0 || (UINT)locked.Pitch < width * sizeof(uint32_t))
	{
		picture->Release();
		return 0;
	}

	for (UINT row = 0; row < height; row++)
	{
		memcpy((unsigned char *)locked.pBits + (size_t)row * (size_t)locked.Pitch, &texels[(size_t)row * width], width * sizeof(uint32_t));
	}

	picture->UnlockRect(0);
	return picture;
}

// The gas's picture, made the first time it is asked for after a release: the real one, or the plain texel in its place
static IDirect3DTexture9 *HoleGasPicture(LPDIRECT3DDEVICE9 device)
{
	if (!holeGasTried)
	{
		std::vector<uint32_t> texels;

		holeGasTried = true;
		HoleGas::Make(texels);
		holeGasPicture = MadePicture(device, (UINT)HoleGas::kAround, (UINT)HoleGas::kAcross, texels);

		if (!holeGasPicture)
		{
			holeGasPicture = MadePicture(device, 1, 1, std::vector<uint32_t>(1, kHoleGasPlain));
		}

		if (!holeGasPicture && !holeGasToldNo)
		{
			LogString("sun: the card couldn't make the picture of a black hole's gas, so its gas is drawn faint (said once)");
			holeGasToldNo = true;
		}
	}

	return holeGasPicture;
}

// The echo mode's light (lightOneEcho.psh) reads no mask: the echo's wave picture goes on the mask's sampler instead
static const int kSamplerWaves = kSamplerMask;

// totalTexture, totalSurface: the picture of the total light at each pixel (light_total_picture.h says its kind), as a picture and as
// the surface drawn into; 0 until made.
static IDirect3DTexture9 *totalTexture = 0;
static IDirect3DSurface9 *totalSurface = 0;   // the total, as the surface drawn into
// totalFailed: the card couldn't make the total, so the lights per pixel stay off until the device resets.
static bool totalFailed = false;
// totalWidth, totalHeight: the total's size: the screen's.
static UINT totalWidth = 0;
static UINT totalHeight = 0;   // the total's height

// THE ECHO'S WAVE PICTURE (avpx/shaders/hlsl/lightOneEchoWaves.psh): the frame's sound waves added up once at each pixel, which the echo mode's light
// (lightOneEcho.psh) then reads at the 37 places it looks at for each pixel. Made with the total, the same size and kind, and only while
// the echo sense is on (both its shaders made). If the card won't make it, the echo mode shows the ordinary lights instead.
static IDirect3DTexture9 *waveTexture = 0;
static IDirect3DSurface9 *waveSurface = 0;   // the wave picture, as the surface drawn into

// ReleaseWavePicture: lets go of the echo's wave picture.
static void ReleaseWavePicture()
{
	if (waveSurface)
	{
		waveSurface->Release();
		waveSurface = 0;
	}

	if (waveTexture)
	{
		waveTexture->Release();
		waveTexture = 0;
	}
}

static void ReleaseBodyPicture();   // THE PULSAR'S OWN LENS's picture (after PixelLights_AddSkyBodies, below)

// PixelLights_Release: see pixel_lights.h. Lets go of every picture this file made on the card.
void PixelLights_Release()
{
	ReleaseWavePicture();
	ReleaseFrameNow();
	ReleaseBodyPicture();
	ReleaseHoleGas();

	if (totalSurface)
	{
		totalSurface->Release();
		totalSurface = 0;
	}

	if (totalTexture)
	{
		totalTexture->Release();
		totalTexture = 0;
	}

	// a reset can change what the card can do, such as the screen's size, so it's worth trying again
	totalFailed = false;
}

// The total only needs two numbers a pixel, and it can go well over 1, so it needs a float picture, and each light adds itself to what's already
// there, so the card has to be able to add on one. Gives back D3DFMT_UNKNOWN if it can't, on either kind.
static D3DFORMAT BestTotalFormat(LPDIRECT3DDEVICE9 device)
{
	static D3DFORMAT const pictures[2] = { D3DFMT_G16R16F, D3DFMT_A16B16G16R16F };

	bool canAdd[2] = { false, false };
	IDirect3D9 *direct3D = 0;
	D3DDEVICE_CREATION_PARAMETERS created;
	D3DDISPLAYMODE mode;

	if (SUCCEEDED(device->GetDirect3D(&direct3D)))
	{
		if (SUCCEEDED(device->GetCreationParameters(&created)) && SUCCEEDED(device->GetDisplayMode(0, &mode)))
		{
			for (int i = 0; i < 2; i++)
			{
				canAdd[i] = !ShadowsPretendNoFloatBlend && direct3D->CheckDeviceFormat(created.AdapterOrdinal, created.DeviceType, mode.Format,
					D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING, D3DRTYPE_TEXTURE, pictures[i]) == D3D_OK;
			}
		}

		direct3D->Release();
	}

	switch (LightTotal_BestPicture(canAdd[0], canAdd[1]))
	{
		case kLightTotalTwoNumbers:
			return pictures[0];

		case kLightTotalFourNumbers:
			return pictures[1];

		default:
			return D3DFMT_UNKNOWN;
	}
}

// PixelLights_Ready: see pixel_lights.h. Makes the total (and the echo's wave picture) the first time, once the surface pictures are there.
bool PixelLights_Ready(LPDIRECT3DDEVICE9 device)
{
	if (totalSurface)
	{
		return true;
	}

	if (totalFailed || !SurfacePictures_Ready(device))
	{
		return false;
	}

	if (d3d.lightTotalEffect == kNullEffectID || d3d.lightShareEffect == kNullEffectID || d3d.lightOneEffect == kNullEffectID)
	{
		LogString("pixel lights: a shader is missing, so lights stay in the game's own lighting");
		totalFailed = true;
		return false;
	}

	IDirect3DSurface9 *screen = 0;
	D3DSURFACE_DESC size;

	if (FAILED(device->GetRenderTarget(0, &screen)))
	{
		totalFailed = true;
		return false;
	}

	HRESULT const measured = screen->GetDesc(&size);
	screen->Release();

	if (FAILED(measured))
	{
		totalFailed = true;
		return false;
	}

	D3DFORMAT const format = BestTotalFormat(device);

	// Nothing else is needed for the game to go on. Whoever asks gets a no, and shadows are drawn the way they are without the pictures.
	if (format == D3DFMT_UNKNOWN)
	{
		totalFailed = true;
		LogString("pixel lights: the card can't add to a float picture, so lights stay in the game's own lighting, and shadows are drawn without the surface pictures");
		return false;
	}

	if (FAILED(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &totalTexture, NULL))
		|| FAILED(totalTexture->GetSurfaceLevel(0, &totalSurface)))
	{
		PixelLights_Release();
		totalFailed = true;
		LogString("pixel lights: the card wouldn't make the light total, so lights stay in the game's own lighting");
		return false;
	}

	totalWidth = size.Width;
	totalHeight = size.Height;

	// The echo's wave picture, only while both its shaders were made. Without it the echo mode shows the ordinary lights; nothing else needs it.
	if (d3d.lightOneEchoEffect != kNullEffectID && d3d.lightOneEchoWavesEffect != kNullEffectID)
	{
		if (FAILED(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &waveTexture, NULL))
			|| FAILED(waveTexture->GetSurfaceLevel(0, &waveSurface)))
		{
			ReleaseWavePicture();
			LogString("echo sense: the card wouldn't make the wave picture, so the echo mode shows the ordinary lights");
		}
	}

	return true;
}

// Tells the shaders what they need to turn a pixel into a place: see PositionHere in lightShapes.fxh. The projection is read every time,
// because zooming changes it.
bool R_EditorLaterViewBox(int box[4]);   // d3d_render.cpp (renderer.h): added 2026-12-08 for the AvP port, for the level editor's ground inset
// SetScreenConstant: sends c0, what the shaders turn a pixel into a place with (one over the total's size, one over the projection's two
// scales), and the editor's later view's box when one is drawn.
static void SetScreenConstant(LPDIRECT3DDEVICE9 device)
{
	float screen[4] =
	{
		1.0f / (float)totalWidth, 1.0f / (float)totalHeight,
		1.0f / d3d.matProjection._11, 1.0f / d3d.matProjection._22,
	};

	// Added 2026-12-08 for the AvP port (the level editor's ground inset): a view drawn after the main one, into a box at (L, T) W by H, turns its
	// pixels into rays across ITS box, not the window: the shaders' sum (lightShapes.fxh PositionHere: across = (x * s.x * 2 - 1) * s.z, up =
	// (1 - y * s.y * 2) * s.w) gives exactly that with s.x = 1 / (W + 2L), s.z = tanX (W + 2L) / W, and the same down the box. Their reads of
	// the surface pictures then land elsewhere, so that view's pictures are emptied whole (d3d_render.cpp, as the view's box is cleared)
	// And a look turned back into a place (lightShapes.fxh PlacesOfLook) lands on that stand-in picture: ViewOnPicture (c200) turns it into the true
	// picture's and says where the box's own edges are, so a read never lands on the main view drawn round the box (the hole's bend read the main
	// view's lines into the inset's sky). 1, 1, 1, 1 for every other drawing: the sums are then exactly the game's own
	int box[4];
	float view[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

	if (R_EditorLaterViewBox(box))
	{
		float const across = (float)box[2] + 2.0f * (float)box[0], down = (float)box[3] + 2.0f * (float)box[1];

		screen[0] = 1.0f / across;
		screen[1] = 1.0f / down;
		screen[2] = screen[2] * across / (float)box[2];
		screen[3] = screen[3] * down / (float)box[3];

		view[0] = across / (float)totalWidth;
		view[1] = down / (float)totalHeight;
		view[2] = (float)box[2] / across;
		view[3] = (float)box[3] / down;
	}

	device->SetPixelShaderConstantF(0, screen, 1);
	device->SetPixelShaderConstantF(200, view, 1);   // lightShapes.fxh ViewOnPicture
}

// Puts a picture where a shader can read it. Every pixel is read exactly, with no blending between neighbours.
static void ReadPicture(LPDIRECT3DDEVICE9 device, int sampler, IDirect3DTexture9 *picture)
{
	device->SetTexture(sampler, picture);
	device->SetSamplerState(sampler, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	device->SetSamplerState(sampler, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	device->SetSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	device->SetSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	device->SetSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

// A picture can't be read and drawn on at once, and the mask is drawn on again after this, so nothing stays on a sampler.
static void StopReadingPictures(LPDIRECT3DDEVICE9 device)
{
	for (int sampler = 0; sampler < kNumSamplers; sampler++)
	{
		device->SetTexture(sampler, NULL);
	}
}

// The Alien's echo mode (echo_sense.h) has its own one-light shader (lightOneEcho.psh): a sound's colour standing out of the walls, instead of
// the walls' pictures lit. Only while that mode is showing, and only if its shaders and its wave picture were made.
static bool EchoLightNow()
{
	return EchoSense_IsShowing() && d3d.lightOneEchoEffect != kNullEffectID && waveSurface != 0;
}

// Everything a rectangle needs. Nothing tests depth, because the pictures already say what's on each pixel. onMarksOnly limits it to the pixels
// the stencil has marked, and adding means what it writes goes on top of what's there.
static void SetRectangleState(LPDIRECT3DDEVICE9 device, bool onMarksOnly, bool adding)
{
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
	device->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, onMarksOnly ? TRUE : FALSE);
	device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
	device->SetRenderState(D3DRS_STENCILREF, 0);
	device->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
	device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, adding ? TRUE : FALSE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
}

// THE SKY ALONE (added 2026-12-14 for the AvP port; d3d_render.cpp DrawTheSkyBehindTheEditor): a picture of what is drawn, black with alpha 1
// there and 0 on the sky, which the sun's side reads in place of the surface pictures while it is set. Never set in the game
static IDirect3DTexture9 *skyOnlyDrawn = 0;

// PixelLights_SkyOnly: see pixel_lights.h; 0 sets it back.
void PixelLights_SkyOnly(IDirect3DTexture9 *drawn)
{
	skyOnlyDrawn = drawn;
}

// SunColours: the colours the sun's pass reads: the editor's picture of what is drawn while it is set, else the surface pictures' colours.
static IDirect3DTexture9 *SunColours()
{
	return skyOnlyDrawn ? skyOnlyDrawn : SurfacePictures_Colour();
}

// SunNormals: the same for the normals.
static IDirect3DTexture9 *SunNormals()
{
	return skyOnlyDrawn ? skyOnlyDrawn : SurfacePictures_Normal();
}

// The whole screen, or as much of it as the scissor lets through. shadowBlur.vsh leaves these corners where they are.
static HRESULT DrawRectangle(LPDIRECT3DDEVICE9 device)
{
	D3DLVERTEX const corners[4] =
	{
		{ -1.0f,  1.0f, 0.0f, 0, 0, 0.0f, 0.0f },
		{  1.0f,  1.0f, 0.0f, 0, 0, 1.0f, 0.0f },
		{ -1.0f, -1.0f, 0.0f, 0, 0, 0.0f, 1.0f },
		{  1.0f, -1.0f, 0.0f, 0, 0, 1.0f, 1.0f },
	};

	d3d.mainDecl->Set();

	return device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(D3DLVERTEX));
}

// Largest: the largest of three numbers.
static float Largest(float a, float b, float c)
{
	float const larger = (a > b) ? a : b;
	return (larger > c) ? larger : c;
}

// A lamp's own aim, from its place on the light list (see kToyLightAim). The same register in both shaders, because lightShapes.fxh says so.
static void SetLampAimConstant(LPDIRECT3DDEVICE9 device, const float *light)
{
	device->SetPixelShaderConstantF(25, &light[kToyLightAim], 1);
}

// The lamp's look, for every lamp drawn as a real light: LampCone and LampFall in lightShapes.fxh, the two registers after the aim's. Each of the three light shaders
// that draws a lamp's cone is sent them as it's made ready, so none can be drawn with numbers left from something else. They come from shoulder_lamp.cpp, which keeps
// every one inside its limits. Added 2026-11-14 for the AvP port (R-LAMP-1).
static void SetLampLookConstants(LPDIRECT3DDEVICE9 device)
{
	float look[8];

	ShoulderLamp_LightNumbers(look);
	device->SetPixelShaderConstantF(26, look, 2);
}

// The same lamp's look for the water lit per pixel (pixel_lights.h; added 2026-12-05 for the AvP port), so it too is sent from this one place
void PixelLights_SetLampLook(LPDIRECT3DDEVICE9 device)
{
	SetLampLookConstants(device);
}

// The same four passes through the render seam, at the end of this file (render_seam.h): each function below asks for them first, with
// -dev -rendernew. Added 2026-12-03 for the AvP port.
static float SeamDrawTotal(const float *lights, int numLights, const RECT *reach, const bool *reachesScreen, IDirect3DTexture9 *depth);
// SeamAddShareToMask: PixelLights_AddShareToMask through the seam (defined at the end of this file).
static HRESULT SeamAddShareToMask(const float *light, float strength, IDirect3DTexture9 *depth);
// SeamAddLight: PixelLights_AddLight through the seam.
static void SeamAddLight(const float *light, IDirect3DTexture9 *mask, IDirect3DTexture9 *depth, float softWidth, float softStaysWideTo);
// SeamAddLampGlint: the lamp's glint through the seam.
static void SeamAddLampGlint(IDirect3DTexture9 *depth, const float *lampSwingSpotPlace);

// PixelLights_DrawTotal: see pixel_lights.h. Through the seam with -dev -rendernew.
float PixelLights_DrawTotal(LPDIRECT3DDEVICE9 device, const float *lights, int numLights, const RECT *reach, const bool *reachesScreen, IDirect3DTexture9 *depth)
{
	if (RenderSeam_New)
	{
		return SeamDrawTotal(lights, numLights, reach, reachesScreen, depth);
	}

	device->SetRenderTarget(0, totalSurface);

	// Every pixel starts with no light on it, and one that no light reaches stays that way. A clear only reaches what the scissor lets through, so that's off first.
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);

	d3d.effectSystem->SetActive(d3d.lightTotalEffect);
	SetScreenConstant(device);
	SetLampLookConstants(device);

	ReadPicture(device, kSamplerDepth, depth);
	ReadPicture(device, kSamplerNormals, SurfacePictures_Normal());
	ReadPicture(device, kSamplerColours, SurfacePictures_Colour());

	SetRectangleState(device, false, true);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);

	double pixelsAsked = 0.0;

	for (int i = 0; i < numLights && i < kToyMostLights; i++)
	{
		float const *light = &lights[i * kToyLightFloats];

		if (LightOnListIsDark(light) || !reachesScreen[i] || reach[i].right <= reach[i].left || reach[i].bottom <= reach[i].top)
		{
			continue;
		}

		bool const perPixel = light[kLightKind] == kKindAddedPerPixel;

		// see lightTotal.psh for what each of these is. A light's three colours hold its colour times its brightness, so the brightest of them is its
		// brightness. For a baked light, the average of the three is what a wall's picture really holds of it.
		float const constants[2 * 4] =
		{
			light[0], light[1], light[2], 1.0f / light[kLightRange],
			perPixel ? Largest(light[kLightRed], light[kLightGreen], light[kLightBlue]) : (light[kLightRed] + light[kLightGreen] + light[kLightBlue]) / 3.0f,
			perPixel ? ((light[kLightLook] == 0.0f) ? kShapeFlare : (light[kLightLook] == kLookCone) ? kShapeCone : kShapeGame) : light[kLightKind],
			perPixel ? 1.0f : 0.0f,
			0.0f,
		};

		device->SetScissorRect(&reach[i]);
		device->SetPixelShaderConstantF(1, constants, 2);

		// Each lamp points its own way
		if (perPixel && light[kLightLook] == kLookCone)
		{
			SetLampAimConstant(device, light);
		}

		DrawRectangle(device);

		pixelsAsked += (double)(reach[i].right - reach[i].left) * (double)(reach[i].bottom - reach[i].top);
	}

	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	StopReadingPictures(device);

	return (float)(pixelsAsked / ((double)totalWidth * (double)totalHeight));
}

// PixelLights_AddShareToMask: see pixel_lights.h. Through the seam with -dev -rendernew.
HRESULT PixelLights_AddShareToMask(LPDIRECT3DDEVICE9 device, const float *light, float strength, IDirect3DTexture9 *depth)
{
	if (RenderSeam_New)
	{
		return SeamAddShareToMask(light, strength, depth);
	}

	// see lightShare.psh for what each of these is
	float const constants[2 * 4] =
	{
		light[0], light[1], light[2], 1.0f / light[kLightRange],
		(light[kLightRed] + light[kLightGreen] + light[kLightBlue]) / 3.0f, light[kLightKind], strength, 0.0f,
	};

	d3d.effectSystem->SetActive(d3d.lightShareEffect);
	SetScreenConstant(device);
	SetLampLookConstants(device);
	device->SetPixelShaderConstantF(1, constants, 2);

	ReadPicture(device, kSamplerDepth, depth);
	ReadPicture(device, kSamplerNormals, SurfacePictures_Normal());
	ReadPicture(device, kSamplerColours, SurfacePictures_Colour());
	ReadPicture(device, kSamplerTotals, totalTexture);

	SetRectangleState(device, true, true);
	HRESULT const result = DrawRectangle(device);

	StopReadingPictures(device);

	return result;
}

// THE ECHO'S FIRST PASS: the frame's sound waves added up once at each pixel, into the wave picture (lightOneEchoWaves.psh). echo is the echo's
// numbers and waves its waves (EchoSense_WaveNumbers). It draws on the wave picture, then puts back the picture being drawn on with its
// viewport, scissor and scissor rectangle, which changing the picture resets. Says whether the wave picture was drawn.
static bool DrawWavePicture(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, const float echo[4], const float *waves)
{
	IDirect3DSurface9 *drawingOn = 0;

	if (FAILED(device->GetRenderTarget(0, &drawingOn)))
	{
		return false;
	}

	D3DVIEWPORT9 viewport;
	RECT scissor;
	DWORD scissorWas = FALSE;

	device->GetViewport(&viewport);
	device->GetScissorRect(&scissor);
	device->GetRenderState(D3DRS_SCISSORTESTENABLE, &scissorWas);

	// If the card won't draw on the wave picture (a lost device, say), nothing is drawn: the pass would land on the light total instead.
	// Nothing has been changed yet, so there's nothing to put back.
	if (FAILED(device->SetRenderTarget(0, waveSurface)))
	{
		drawingOn->Release();
		return false;
	}

	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);

	d3d.effectSystem->SetActive(d3d.lightOneEchoWavesEffect);
	SetScreenConstant(device);
	device->SetPixelShaderConstantF(6, echo, 1);
	device->SetPixelShaderConstantF(32, waves, kEchoWavesMost * 3);

	ReadPicture(device, kSamplerDepth, depth);
	ReadPicture(device, kSamplerColours, SurfacePictures_Colour());

	// Every pixel written, nothing added to what was there: the picture holds only this frame's waves
	SetRectangleState(device, false, false);
	HRESULT const drawn = DrawRectangle(device);

	StopReadingPictures(device);

	device->SetRenderTarget(0, drawingOn);
	device->SetViewport(&viewport);
	device->SetScissorRect(&scissor);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, scissorWas);
	drawingOn->Release();

	return SUCCEEDED(drawn);
}

// PixelLights_AddLight: see pixel_lights.h. Through the seam with -dev -rendernew.
void PixelLights_AddLight(LPDIRECT3DDEVICE9 device, const float *light, IDirect3DTexture9 *mask, IDirect3DTexture9 *depth, float softWidth, float softStaysWideTo)
{
	// -rendernew (render_seam.h): the seam's renderer draws the light. It has no echo mode, so with it the echo mode shows the ordinary
	// lights, and this frame's echo pass isn't taken
	if (RenderSeam_New)
	{
		SeamAddLight(light, mask, depth, softWidth, softStaysWideTo);
		return;
	}

	// The echo mode draws its echo once a frame, whole, on the frame's first light pass (echo_sense.h): every other light's pass draws nothing
	bool echoPass = EchoLightNow();

	if (echoPass && !EchoSense_TakeFramePass())
	{
		return;
	}

	// The echo's numbers for this frame, read once: its waves are added up into the wave picture first, and the echo reads them there
	float echo[4] = {};
	float sound[4] = {};
	float waves[kEchoWavesMost * 12] = {};

	if (echoPass)
	{
		EchoSense_WaveNumbers(echo, sound, waves);

		// If the wave picture couldn't be drawn, it's let go, as when the card wouldn't make it: this light, and every light after it, is
		// drawn the ordinary way, until the device is reset and the picture is made again (PixelLights_Ready). So the log says it once for
		// each picture made, never once a frame.
		if (!DrawWavePicture(device, depth, echo, waves))
		{
			ReleaseWavePicture();
			LogString("echo sense: the card wouldn't draw the wave picture, so the echo mode shows the ordinary lights");
			echoPass = false;
		}
	}

	// A light's three colours hold its colour times its brightness, so dividing by the brightest gives its colour alone.
	float const bright = Largest(light[kLightRed], light[kLightGreen], light[kLightBlue]);
	float const perBright = (bright > 0.0f) ? 1.0f / bright : 0.0f;

	// how the light looks, for this run of the game. See pixel_look.h
	float look[4];
	PixelLook_Numbers(look);

	// see lightOne.psh for what each of these is
	float const constants[5 * 4] =
	{
		light[0], light[1], light[2], 1.0f / light[kLightRange],
		light[kLightRed] * perBright, light[kLightGreen] * perBright, light[kLightBlue] * perBright, 0.0f,
		softWidth, softStaysWideTo, 0.0f, 0.0f,
		bright, (light[kLightLook] == 0.0f) ? 0.0f : 1.0f, (light[kLightLook] == kLookCone) ? 1.0f : 0.0f, 0.0f,
		look[0], look[1], look[2], 0.0f,
	};

	d3d.effectSystem->SetActive(echoPass ? d3d.lightOneEchoEffect : d3d.lightOneEffect);
	SetScreenConstant(device);
	SetLampLookConstants(device);
	device->SetPixelShaderConstantF(1, constants, 5);

	if (echoPass)
	{
		device->SetPixelShaderConstantF(6, echo, 1);
		device->SetPixelShaderConstantF(7, sound, 1);
	}
	SetLampAimConstant(device, light);

	ReadPicture(device, kSamplerDepth, depth);
	ReadPicture(device, kSamplerNormals, SurfacePictures_Normal());
	ReadPicture(device, kSamplerColours, SurfacePictures_Colour());
	ReadPicture(device, kSamplerTotals, totalTexture);
	ReadPicture(device, kSamplerMask, mask);

	if (echoPass)
	{
		ReadPicture(device, kSamplerWaves, waveTexture);
	}

	SetRectangleState(device, false, true);

	// The echo covers the whole picture, not only the part this light reaches: the scissor the caller set is off for its one draw, then
	// put back as it was
	DWORD scissorWas = FALSE;

	if (echoPass)
	{
		device->GetRenderState(D3DRS_SCISSORTESTENABLE, &scissorWas);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	}

	DrawRectangle(device);

	if (echoPass)
	{
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, scissorWas);
	}

	StopReadingPictures(device);
}

// The glint where the painted shoulder lamp lands. See avpx/shaders/hlsl/lightLampShine.psh for what these are. The caller puts back the card's settings afterwards.
void PixelLights_AddLampGlint(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, const float *lampSwingSpotPlace)
{
	if (RenderSeam_New)
	{
		SeamAddLampGlint(depth, lampSwingSpotPlace);
		return;
	}

	if (d3d.lightLampShineEffect == kNullEffectID)
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.lightLampShineEffect);
	SetScreenConstant(device);
	device->SetPixelShaderConstantF(1, lampSwingSpotPlace, 4);

	ReadPicture(device, kSamplerDepth, depth);
	ReadPicture(device, kSamplerNormals, SurfacePictures_Normal());
	ReadPicture(device, kSamplerColours, SurfacePictures_Colour());

	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	SetRectangleState(device, false, true);
	DrawRectangle(device);

	StopReadingPictures(device);
}

// The sun's light over the whole screen (sun_light.h; added 2026-12-05 for the AvP port). See avpx/shaders/hlsl/lightSun.psh for what the six lines
// of numbers are. sunPicture is the sun's shadow picture, read exactly like the others: the shader does its own softening. With -dev
// -rendernew it is drawn through the render seam (light_passes.cpp LightPasses_AddSun; modified 2026-12-15 for the AvP port: until then the
// new route had no sun), without a black hole's own shader, its copy of the frame and the pictures of the clouds and the gas, and without the
// copy of the frame for a body in front of the sun (that route draws no bodies: PixelLights_AddSkyBodies). The caller puts back the card's
// settings afterwards.
static void SeamAddSun(IDirect3DTexture9 *depth, IDirect3DTexture9 *sunPicture, IDirect3DTexture9 *skyPicture, const float *waysColourPictureLines, const float *skyLook);

// PixelLights_AddSun: see pixel_lights.h. The star's pass (lightSun.psh) or the black hole's (lightHole.psh), with the copy of the frame
// for the hole's bending; through the seam with -dev -rendernew.
void PixelLights_AddSun(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, IDirect3DTexture9 *sunPicture, IDirect3DTexture9 *skyPicture, const float *waysColourPictureLines, const float *skyLook)
{
	if (d3d.lightSunEffect == kNullEffectID || !totalSurface)
	{
		return;
	}

	if (RenderSeam_New)
	{
		SeamAddSun(depth, sunPicture, skyPicture, waysColourPictureLines, skyLook);
		return;
	}

	// a star that is a black hole is drawn with its own shader, lightHole.psh (sun_light.h, A BLACK HOLE FOR A SUN; added 2026-12-06 for
	// the AvP port), which reads the same numbers and pictures. If it could not be made, the sun's own is used, so the light on the level
	// is still there
	bool const hole = SunLight_IsHole() && d3d.lightHoleEffect != kNullEffectID;
	effectID_t const effect = hole ? d3d.lightHoleEffect : d3d.lightSunEffect;

	// a black hole whose bending is on reads the frame as drawn so far (THE FRAME AS IT IS, above), copied before the pass draws on it
	bool const copied = hole && skyLook[SunSums::kSkyLookHole + 3] > 0.0f && CopyTheFrameNow(device, totalWidth, totalHeight);

	// and for a body in front of a star system's sun (THE FRAME FOR A BODY IN FRONT OF THE SUN, above): a black hole's copy as it is, or else
	// one made after the pass, below
	frameNowForBodies = copied;

	d3d.effectSystem->SetActive(effect);
	SetScreenConstant(device);
	device->SetPixelShaderConstantF(1, waysColourPictureLines, 10);
	// the sky's look, c11 to c21, four numbers to a line: up, the horizon, the glow, the disc, the jets, the lattice, the clouds' two
	// ways, how the sky is drawn, the black hole, the disc's edges. Its length is sun_light.h's, so a line added there is sent here too
	device->SetPixelShaderConstantF(11, skyLook, SunSums::kSkyLookNumbers / 4);

	// a black hole with no copy of the frame this frame is drawn with its bending off: its line sent again with the last number 0
	if (hole && !copied)
	{
		float const noBending[4] = { skyLook[SunSums::kSkyLookHole], skyLook[SunSums::kSkyLookHole + 1], skyLook[SunSums::kSkyLookHole + 2], 0.0f };

		device->SetPixelShaderConstantF(11 + SunSums::kSkyLookHole / 4, noBending, 1);
	}

	ReadPicture(device, kSamplerDepth, depth);
	ReadPicture(device, kSamplerNormals, SunNormals());
	ReadPicture(device, kSamplerColours, SunColours());
	ReadPicture(device, kSamplerTotals, sunPicture);
	ReadPicture(device, kSamplerMask, skyPicture);

	// the sky's cloud picture (d3d_hud.h THE SKY'S CLOUDS) for the clouds in a lattice (sunPass.fxh, CLOUDS IN THE LATTICE): tiled and smoothed. It is an
	// ordinary texture, never drawn on, so it can stay on its sampler after the pass. It is put on the card directly, so the game's
	// own R_SetTexture, which remembers what it last put on each of the first 8 samplers (kMaxTextureStages), this one among them,
	// is told to forget this one: otherwise it could skip a texture later, thinking it was already on
	device->SetTexture(kSamplerSunClouds, Tex_GetTexture(SkyCloudsPicture()));
	R_ForgetTexture(kSamplerSunClouds);
	device->SetSamplerState(kSamplerSunClouds, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(kSamplerSunClouds, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(kSamplerSunClouds, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	device->SetSamplerState(kSamplerSunClouds, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
	device->SetSamplerState(kSamplerSunClouds, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);

	// the copy of the frame, smoothed and held at its edges, and forgotten by R_SetTexture as the clouds' picture is
	if (copied)
	{
		device->SetTexture(kSamplerFrameNow, frameNow);
		R_ForgetTexture(kSamplerFrameNow);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	}

	// the black hole's gas (THE BLACK HOLE'S GAS, above): smoothed, tiled round the disc and held across it, and forgotten by
	// R_SetTexture as the others are
	IDirect3DTexture9 *const gas = hole ? HoleGasPicture(device) : 0;

	if (gas)
	{
		device->SetTexture(kSamplerHoleGas, gas);
		R_ForgetTexture(kSamplerHoleGas);
		device->SetSamplerState(kSamplerHoleGas, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(kSamplerHoleGas, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(kSamplerHoleGas, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(kSamplerHoleGas, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		device->SetSamplerState(kSamplerHoleGas, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	}

	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	SetRectangleState(device, false, true);

	// THE HOLE'S PASS PUTS ITS SKY IN PLACE where its alpha says so, instead of only adding: what it gives, plus what is there times
	// (1 - its alpha). Its shadow (alpha 1) then hides the level's own sky behind it, and where its alpha is 0, the walls and the sky
	// away from the hole, it is the same as the adding the sun's pass does. Only red, green and blue are written, so the frame's own
	// alpha is left as it is
	if (hole)
	{
		device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	}

	DrawRectangle(device);

	StopReadingPictures(device);

	// StopReadingPictures takes off only the first five: the copy is taken off its sampler too, as a picture the card draws on, and
	// the gas's picture with it
	if (copied)
	{
		device->SetTexture(kSamplerFrameNow, NULL);
	}

	if (gas)
	{
		device->SetTexture(kSamplerHoleGas, NULL);
	}

	// the copy for a body in front of a star system's sun, made now the sun's pass has drawn (THE FRAME FOR A BODY IN FRONT OF THE SUN,
	// above), and for a body in front of another (since 2026-12-14: lightSkyBody.psh, A NEARER BODY HIDES A FARTHER ONE). With none, the
	// body's face over the sun's disc is its own dark side, and by day a farther body shows through a nearer one: said once
	if (!frameNowForBodies && (SunLight_SunCovered() > 0.0f || SunLight_BodiesOverlap()))
	{
		frameNowForBodies = CopyTheFrameNow(device, totalWidth, totalHeight);

		if (!frameNowForBodies && !frameNowForBodiesToldNo)
		{
			LogString("sun: a body in front of the sun or of another body is drawn without the sky the frame held behind it (its own dark side "
					  "over the sun, and by day a farther body through it): the frame couldn't be copied (said once)");
			frameNowForBodiesToldNo = true;
		}
	}
}

// A STAR SYSTEM'S OTHER BODIES ON THE SKY (sun_light.cpp, which works out their numbers; a proof, added 2026-12-08 for the AvP port, ported
// by hand from the planets proof of 2026-12-06, with no pictures). One pass over the whole screen for each body, after the sun's pass, by
// avpx/shaders/hlsl/lightSkyBody.psh, which reads the same surface pictures. A body adds its light, and hides what is behind it as far as the
// shader's alpha says: what is there times (1 - alpha), plus what it gives. Only red, green and blue are written, so the frame's own
// alpha is left as it is. Not on the new drawing route (-rendernew), which has the sun's own pass (since 2026-12-15) but no bodies yet. The
// caller puts back the card's settings.
// THE OTHER STARS' LIGHT ON THE MAP (second_sun.h; added 2026-12-08 for the AvP port, star system slice 5). Every star after the second sun
// lights what is under the open sky, so the pass reads the sky picture, with its sixteen numbers (c8 to c11); with no sky picture the caller
// gives every star a share of 0. The second sun casts its own shadows: its shadow picture on kSamplerSecondSun, with its sixteen numbers
// (c12 to c15), read by the one star the caller marks as lit like the sun; none (0) when no star casts shadows this frame.
// THE PULSAR'S OWN LENS (below): ownPicture, four numbers for c16, says whether this is the pulsar's own picture and the
// least radius it is drawn at (lightSkyPulsar.psh, OwnPicture); all 0 for every other drawing.
// A STAR SYSTEM'S PULSAR is drawn by its own shader, lightSkyPulsar.psh, and every other body by lightSkyBody.psh: pulsarsAt has one bit for
// each of the count bodies that is a pulsar, body n's bit 1 << n (a system may have any number of pulsars, 2026-12-14). The two read the same registers, and the card keeps them between shaders, so only the shader is
// changed for it. A pulsar whose shader couldn't be made is not drawn.
// THE ECLIPSE'S LOOK AS ITS OWN PASS (2026-12-08): lookAfter has one bit for each body after whose pass lightSkyEclipse.psh draws the look:
// the body covering the sun most, with the whole look, and any other in front of the sun whose disc reaches the sun's, its look's numbers
// 0, for the sky on its face over the sun's disc (EclipseSums::LookPassAfter). Straight after that body's own pass and before any nearer
// one, with its numbers still on the card, over the whole screen, ADDED to the frame (the blend ONE / ONE). The bodies' passes are drawn
// ONE / INVSRCALPHA (below): what a body gives (its light, and a star's light on the map) is added as it is, not times its alpha, so that
// plus what is there times (1 - its alpha), and then the look added, is the same sum the one pass of all of it together gave
// (lightSkyEclipse.psh says it in full). A look whose shader couldn't be made is not drawn, and the log says so once
// A PLANET'S RING, ONE HALF OF IT (avpx/game/weather-water/sky_ring.h; a proof, added 2026-12-29 for the AvP port): lightSkyRing.psh over the whole screen, on the
// bodies' own blend. The planet's numbers are on c1 to c7 already (sent for its own pass; the card keeps them between shaders); the ring's go to c40 to
// c66, c40.w saying which half: 0 the far one, drawn before the planet's own pass, 1 the near one, after it
// THE PART OF THE SCREEN IT CAN BE ON (sky_ring.h SkyRing::Bound, projected as a light's reach is, light_reach.h): the half is drawn only inside
// that box, the scissor on for it and off again after, as the bodies' pass leaves it. With no bound to be had (numbers that are no numbers) it is
// drawn over the whole screen as before; a ring whose box is wholly off the screen is not drawn. bodyWay: the planet's c1 (its way and its radius on
// the card)
static void DrawSkyRingHalf(LPDIRECT3DDEVICE9 device, const float *bodyWay, const float *ringNumbers, bool nearHalf)
{
	float numbers[SkyRing::kNumbers];

	memcpy(numbers, ringNumbers, sizeof(numbers));
	numbers[3] = nearHalf ? 1.0f : 0.0f;

	float centre[3] = { 0.0f, 0.0f, 0.0f }, radius = 0.0f;
	D3DVIEWPORT9 viewport;
	bool const bounded = SkyRing::Bound(bodyWay, ringNumbers[1], centre, &radius) && SUCCEEDED(device->GetViewport(&viewport));
	LightReachBox box = { -1.0f, 1.0f, -1.0f, 1.0f };

	if (bounded && !LightReach_Box(centre[0], centre[1], centre[2], radius, SkyRing::kNearest, d3d.matProjection._11, d3d.matProjection._22, &box))
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.skyRingEffect);
	device->SetPixelShaderConstantF(40, numbers, SkyRing::kNumbers / 4);

	if (bounded)
	{
		RECT part;

		part.left   = viewport.X + (LONG)floor((box.left + 1.0f) * 0.5f * viewport.Width);
		part.right  = viewport.X + (LONG)ceil((box.right + 1.0f) * 0.5f * viewport.Width);
		part.top    = viewport.Y + (LONG)floor((1.0f - box.top) * 0.5f * viewport.Height);
		part.bottom = viewport.Y + (LONG)ceil((1.0f - box.bottom) * 0.5f * viewport.Height);
		device->SetScissorRect(&part);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
	}

	DrawRectangle(device);

	if (bounded)
	{
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	}
}

void PixelLights_AddSkyBodies(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, const float *lines, int count, IDirect3DTexture9 *skyPicture, const float *skyNumbers,
	IDirect3DTexture9 *secondSunPicture, const float *secondSunNumbers, const float *ownPicture, unsigned int pulsarsAt, unsigned int lookAfter,
	IDirect3DTexture9 *const *wraps, IDirect3DTexture9 *const *clouds, unsigned int holesAt, const float *holeNumbers, unsigned int ringAt, const float *ringNumbers)
{
	// A PLANET'S OR A MOON'S PICTURE AND ITS CLOUDS' (added 2026-12-14 for the AvP port; lightSkyBody.psh BodyWrap and CloudWrap): on s3 and s5,
	// which this pass reads nothing else from, smoothed, wrapped round across and held at the poles
	int const kSamplerBodyWrap = 3, kSamplerCloudWrap = 5;

	if (count <= 0 || !lines || !wraps || !clouds || !depth || !skyNumbers || !secondSunNumbers || !ownPicture || RenderSeam_New || d3d.skyBodyEffect == kNullEffectID || !totalSurface)
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.skyBodyEffect);
	SetScreenConstant(device);

	ReadPicture(device, kSamplerDepth, depth);
	ReadPicture(device, kSamplerNormals, SunNormals());
	ReadPicture(device, kSamplerColours, SunColours());
	ReadPicture(device, kSamplerMask, skyPicture);
	device->SetPixelShaderConstantF(8, skyNumbers, 4);
	ReadPicture(device, kSamplerSecondSun, secondSunPicture);
	device->SetPixelShaderConstantF(12, secondSunNumbers, 4);
	device->SetPixelShaderConstantF(16, ownPicture, 1);

	// the frame as the sun's pass left it, for a body in front of the sun (THE FRAME FOR A BODY IN FRONT OF THE SUN, above), on the copy's
	// own sampler, and c21's first number 1 when it was made this frame
	float const frameCopy[4] = { frameNowForBodies && frameNow ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };

	if (frameCopy[0] > 0.0f)
	{
		device->SetTexture(kSamplerFrameNow, frameNow);
		R_ForgetTexture(kSamplerFrameNow);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(kSamplerFrameNow, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	}

	device->SetPixelShaderConstantF(21, frameCopy, 1);

	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	SetRectangleState(device, false, true);
	// the blend's sum a plain add and sRGB writing off, whatever an earlier pass left: a body's light and then the eclipse's look added
	// give the one pass's sum only so (a pass probe on the card, 2026-12-08: with them left reversed and on, the two differed by up to 6
	// steps where the frame was dark). The caller puts them back with the card's other settings
	device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);

	for (int body = 0; body < count; body++)
	{
		bool const pulsar = body < 32 && (pulsarsAt & (1u << body)) != 0u;

		if (pulsar && d3d.skyPulsarEffect == kNullEffectID)
		{
			static bool pulsarShaderToldNo = false;

			if (!pulsarShaderToldNo)
			{
				pulsarShaderToldNo = true;
				LogString("sky bodies: the pulsar's shader (lightSkyPulsar.psh) couldn't be made, so the pulsar isn't drawn (said once)");
			}

			continue;
		}

		// A SECOND BLACK HOLE (one that is not the map's sun; added 2026-12-14): its own shader, with its numbers on c16 in the pulsar's lens's
		// place; drawn as a body if that shader couldn't be made
		bool const hole = body < 32 && (holesAt & (1u << body)) != 0u && holeNumbers && d3d.skyHoleBodyEffect != kNullEffectID;

		d3d.effectSystem->SetActive(hole ? d3d.skyHoleBodyEffect : pulsar ? d3d.skyPulsarEffect : d3d.skyBodyEffect);
		device->SetPixelShaderConstantF(16, hole ? holeNumbers : ownPicture, 1);

		// its first seven lines to c1 to c7, and its last four, the sun's disc behind it and the eclipse's look, to c17 to c20 (lightSkyBody.psh)
		device->SetPixelShaderConstantF(1, lines + body * kSkyBodyNumbers, 7);
		device->SetPixelShaderConstantF(17, lines + body * kSkyBodyNumbers + 7 * 4, 4);
		// and c28 to c34, its picture's, air's, clouds' and halo's numbers, with its two pictures (above); past the lamp's c25 to c27
		device->SetPixelShaderConstantF(28, lines + body * kSkyBodyNumbers + 11 * 4, 7);

		int const samplers[2] = { kSamplerBodyWrap, kSamplerCloudWrap };

		for (int sampler : samplers)
		{
			device->SetTexture(sampler, (sampler == kSamplerBodyWrap) ? wraps[body] : clouds[body]);
			device->SetSamplerState(sampler, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(sampler, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
			device->SetSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		}

		// A PLANET'S RING (sky_ring.h): its far half first, so this body's own pass hides it where it is behind the ball, then the body's own shader again.
		// Only a planet wears one (sun_light.cpp), never the pulsar or a black hole. A ring whose shader couldn't be made is not drawn, said once
		bool const ringAsked = body < 32 && (ringAt & (1u << body)) != 0u && ringNumbers && !pulsar && !hole;
		bool const ringed = ringAsked && d3d.skyRingEffect != kNullEffectID;

		if (ringAsked && !ringed)
		{
			static bool ringShaderToldNo = false;

			if (!ringShaderToldNo)
			{
				ringShaderToldNo = true;
				LogString("sky bodies: the ring's shader (lightSkyRing.psh) couldn't be made, so the ring isn't drawn (said once)");
			}
		}

		if (ringed)
		{
			DrawSkyRingHalf(device, lines + body * kSkyBodyNumbers, ringNumbers + body * SkyRing::kNumbers, false);
			d3d.effectSystem->SetActive(d3d.skyBodyEffect);
		}

		DrawRectangle(device);

		// THE ECLIPSE'S LOOK after this body, if its bit is set (above): added, then the bodies' own blend back for the next
		if (body < 32 && (lookAfter & (1u << body)) != 0)
		{
			if (d3d.skyEclipseEffect == kNullEffectID)
			{
				static bool eclipseShaderToldNo = false;

				if (!eclipseShaderToldNo)
				{
					eclipseShaderToldNo = true;
					LogString("sky bodies: the eclipse's shader (lightSkyEclipse.psh) couldn't be made, so the eclipse's look isn't drawn (said once)");
				}
			}
			else
			{
				d3d.effectSystem->SetActive(d3d.skyEclipseEffect);
				device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
				DrawRectangle(device);
				device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			}
		}

		// and the ring's near half, over the ball and any look drawn on it (above)
		if (ringed)
		{
			DrawSkyRingHalf(device, lines + body * kSkyBodyNumbers, ringNumbers + body * SkyRing::kNumbers, true);
		}
	}

	StopReadingPictures(device);
	device->SetTexture(kSamplerSecondSun, NULL);

	// the two pictures were put on the card directly, so the game's own R_SetTexture, which remembers what it last put on each of the first 8
	// samplers, is told to forget them (StopReadingPictures took them off)
	R_ForgetTexture(kSamplerBodyWrap);
	R_ForgetTexture(kSamplerCloudWrap);

	if (frameCopy[0] > 0.0f)
	{
		device->SetTexture(kSamplerFrameNow, NULL);
	}

	frameNowForBodies = false;
}

// THE PULSAR'S OWN LENS (2026-12-08; avpx/game/weather-water/sun_light.cpp, THE PULSAR'S OWN LENS). The pulsar of a star system whose sun is a black hole is
// drawn on a picture of its own, the screen's size and the frame's kind, between PixelLights_BodyPictureBegin and PixelLights_BodyPictureEnd,
// and then bent round the hole by its own pass, PixelLights_LensBody (avpx/shaders/hlsl/lightLensBody.psh), which reads that picture on sampler 8 (the
// second sun's, free by then: the stars' pass takes its picture off when it ends) and adds what it gives to the frame. The picture lives on
// the card alone, so PixelLights_Release lets it go with the frame's copy, and the next frame that needs it makes it again. While it is drawn
// on, the screen drawn on before is held, with its view, and both are put back at the end
static const int kSamplerBodyPicture = kSamplerSecondSun;
// bodyPicture: the pulsar's own picture (above); 0 until made.
static IDirect3DTexture9 *bodyPicture = 0;
static UINT bodyPictureWidth = 0;   // its width
static UINT bodyPictureHeight = 0;   // its height
static D3DFORMAT bodyPictureFormat = D3DFMT_UNKNOWN;   // its kind
// bodyPictureScreen: the surface that was drawn on before the picture, held until it is put back (0 while none is held).
static IDirect3DSurface9 *bodyPictureScreen = 0;
// bodyPictureView: that surface's view, put back with it.
static D3DVIEWPORT9 bodyPictureView;
// bodyPictureToldNo: the log has been told the picture could not be made (said once).
static bool bodyPictureToldNo = false;

// Lets the pulsar's own picture go; the next frame that needs it makes it again
static void ReleaseBodyPicture()
{
	if (bodyPicture)
	{
		bodyPicture->Release();
		bodyPicture = 0;
	}
}

// PixelLights_BodyPictureBegin: see pixel_lights.h. Refused while one is under way, through the seam, without the lens's shader or the total.
bool PixelLights_BodyPictureBegin(LPDIRECT3DDEVICE9 device)
{
	if (bodyPictureScreen || RenderSeam_New || d3d.lensBodyEffect == kNullEffectID || !totalSurface)
	{
		return false;
	}

	IDirect3DSurface9 *screen = 0;
	D3DSURFACE_DESC size = {};

	if (FAILED(device->GetRenderTarget(0, &screen)) || !screen)
	{
		return false;
	}

	// the frame must be the size the lights were made at, as for the frame's copy (CopyTheFrameNow), and its view known, to put back
	bool done = SUCCEEDED(screen->GetDesc(&size)) && size.Width == totalWidth && size.Height == totalHeight && SUCCEEDED(device->GetViewport(&bodyPictureView));

	if (done && (!bodyPicture || bodyPictureWidth != size.Width || bodyPictureHeight != size.Height || bodyPictureFormat != size.Format))
	{
		ReleaseBodyPicture();
		done = SUCCEEDED(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, size.Format, D3DPOOL_DEFAULT, &bodyPicture, NULL)) && bodyPicture;

		if (done)
		{
			bodyPictureWidth = size.Width;
			bodyPictureHeight = size.Height;
			bodyPictureFormat = size.Format;
		}
		else
		{
			ReleaseBodyPicture();
		}
	}

	IDirect3DSurface9 *into = 0;

	done = done && bodyPicture && SUCCEEDED(bodyPicture->GetSurfaceLevel(0, &into)) && into && SUCCEEDED(device->SetRenderTarget(0, into));

	if (into)
	{
		into->Release();
	}

	if (!done)
	{
		screen->Release();

		if (!bodyPictureToldNo)
		{
			LogString("sun: the card couldn't make or draw on the pulsar's own picture, so it isn't bent by its own lens (said once)");
			bodyPictureToldNo = true;
		}

		return false;
	}

	// going over to a picture sets the view to the whole of it: it is cleared to nothing, then the screen's own view is put back, as for the
	// lamp beams' picture (d3d_render.cpp)
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_ARGB(0, 0, 0, 0), 1.0f, 0);
	device->SetViewport(&bodyPictureView);
	bodyPictureScreen = screen;
	return true;
}

// PixelLights_BodyPictureEnd: see pixel_lights.h. Puts the surface and its view back.
void PixelLights_BodyPictureEnd(LPDIRECT3DDEVICE9 device)
{
	if (!bodyPictureScreen)
	{
		return;
	}

	device->SetRenderTarget(0, bodyPictureScreen);
	device->SetViewport(&bodyPictureView);
	bodyPictureScreen->Release();
	bodyPictureScreen = 0;
}

// numbers: twenty-eight, for lightLensBody.psh's c1 to c7 (sun_light.cpp PulsarLensNumbers says what each is). Only red, green and blue are
// written, added to what is there, so the frame's own alpha is left as it is. The caller puts back the card's settings
void PixelLights_LensBody(LPDIRECT3DDEVICE9 device, const float *numbers)
{
	if (!numbers || !bodyPicture || bodyPictureScreen || RenderSeam_New || d3d.lensBodyEffect == kNullEffectID || !totalSurface)
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.lensBodyEffect);
	SetScreenConstant(device);
	device->SetPixelShaderConstantF(1, numbers, 7);

	ReadPicture(device, kSamplerColours, SunColours());

	// the pulsar's picture, smoothed (it is read between its pixels, where the bend moves the look) and held at its edges
	device->SetTexture(kSamplerBodyPicture, bodyPicture);
	device->SetSamplerState(kSamplerBodyPicture, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(kSamplerBodyPicture, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(kSamplerBodyPicture, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	device->SetSamplerState(kSamplerBodyPicture, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	device->SetSamplerState(kSamplerBodyPicture, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	SetRectangleState(device, false, true);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);

	DrawRectangle(device);

	StopReadingPictures(device);
	device->SetTexture(kSamplerBodyPicture, NULL);
}

// THE AURORA (avpx/game/weather-water/aurora_sums.h; sun_light.cpp, DrawTheAurora; added 2026-12-14 for the AvP port): one pass over the whole screen,
// by avpx/shaders/hlsl/lightSkyAurora.psh, after the star system's bodies, ADDED to the frame (the blend ONE / ONE): it gives light and hides nothing.
// The shader draws only on pixels of sky, from the surface pictures' colours. Only red, green and blue are written. The caller puts back the
// card's settings, as for the bodies
void PixelLights_AddAurora(LPDIRECT3DDEVICE9 device, const float *numbers)
{
	if (!numbers || RenderSeam_New || d3d.skyAuroraEffect == kNullEffectID || !totalSurface)
	{
		return;
	}

	d3d.effectSystem->SetActive(d3d.skyAuroraEffect);
	SetScreenConstant(device);
	device->SetPixelShaderConstantF(1, numbers, 8);

	ReadPicture(device, kSamplerColours, SunColours());

	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	SetRectangleState(device, false, true);
	// a plain add and sRGB writing off, whatever an earlier pass left (as PixelLights_AddSkyBodies does)
	device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);

	DrawRectangle(device);

	StopReadingPictures(device);
}

// The lights left out of the object being lit, and a see-through corner given them back (PixelLights_ForgetLeftOut, PixelLights_NoteLeftOut
// and PixelLights_LightSeeThroughCorner, pixel_lights.h), are in kshape.cpp: they are the game's own sums, which every renderer needs
// (moved there 2026-12-15 for the AvP port).

// THE SAME FOUR PASSES THROUGH THE RENDER SEAM (render_seam.h), with -dev -rendernew: light_passes.cpp's (moved there 2026-12-15 for the AvP
// port, so another renderer can draw them too), asked of the seam's Direct3D 9 renderer with this file's pictures. The same numbers in the same
// order as the four passes above, which stay as they are: the reference the compares measure these against. -renderdroplight leaves every
// other light out of the total, so the compare must find a difference. Added 2026-12-03 for the AvP port.
static LightPassPictures SeamPictures(IDirect3DTexture9 *depth)
{
	LightPassPictures pictures;

	pictures.depth = depth;
	pictures.normals = SurfacePictures_Normal();
	pictures.colours = SurfacePictures_Colour();
	pictures.totals = totalTexture;
	pictures.totalsTarget = totalSurface;
	pictures.width = totalWidth;
	pictures.height = totalHeight;
	return pictures;
}

// SeamDrawTotal: the light total drawn by the shared passes (light_passes.h), on Direct3D 9.
static float SeamDrawTotal(const float *lights, int numLights, const RECT *reach, const bool *reachesScreen, IDirect3DTexture9 *depth)
{
	return LightPasses_DrawTotal(RenderSeam_Direct3D9(), SeamPictures(depth), lights, numLights, reach, reachesScreen);
}

// SeamAddShareToMask: one light's share added to the mask by the shared passes.
static HRESULT SeamAddShareToMask(const float *light, float strength, IDirect3DTexture9 *depth)
{
	return (HRESULT)LightPasses_AddShareToMask(RenderSeam_Direct3D9(), SeamPictures(depth), light, strength);
}

// SeamAddLight: one light added by the shared passes.
static void SeamAddLight(const float *light, IDirect3DTexture9 *mask, IDirect3DTexture9 *depth, float softWidth, float softStaysWideTo)
{
	LightPasses_AddLight(RenderSeam_Direct3D9(), SeamPictures(depth), mask, light, softWidth, softStaysWideTo);
}

// SeamAddLampGlint: the lamp's glint added by the shared passes.
static void SeamAddLampGlint(IDirect3DTexture9 *depth, const float *lampSwingSpotPlace)
{
	LightPasses_AddLampGlint(RenderSeam_Direct3D9(), SeamPictures(depth), lampSwingSpotPlace);
}

// The sun's pass the same way (added 2026-12-15 for the AvP port), with the normals and colours PixelLights_AddSun reads: the level editor's
// picture of what is drawn, in place of the surface pictures, when it has one (PixelLights_SkyOnly)
static void SeamAddSun(IDirect3DTexture9 *depth, IDirect3DTexture9 *sunPicture, IDirect3DTexture9 *skyPicture, const float *waysColourPictureLines, const float *skyLook)
{
	LightPassPictures pictures = SeamPictures(depth);

	pictures.normals = SunNormals();
	pictures.colours = SunColours();
	LightPasses_AddSun(RenderSeam_Direct3D9(), pictures, sunPicture, skyPicture, waysColourPictureLines, skyLook);
}
