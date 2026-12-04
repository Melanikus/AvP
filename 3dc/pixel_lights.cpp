// Lighting each pixel from the surface pictures. Written 2026-11-04 by Melanikus for the AvP port.
// Modified 2026-11-07 by Melanikus for the AvP port: each lamp is aimed its own way, from its place on the light list.
// Modified 2026-11-14 by Melanikus (Dietrich) for the AvP port: every light pass is sent the lamp's look, its strength, half-distance, cone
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
// shaders/lightShapes.fxh holds the sums the shaders share. The numbers come from shaders written earlier for the same job, and the look of
// flares and lamps depends on them, so change them only on purpose.

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "kshape.h"
#include "d3_func.h"
#include "d3d_render.h"
#include "logString.h"
#include "pixel_lights.h"
#include "pixel_look.h"
#include "shoulder_lamp.h"
#include "light_total_picture.h"
#include "surface_pictures.h"
#include "render_seam.h"
#include "echo_sense.h"   // the Alien's echo mode: its own one-light shader (lightOneEcho.psh)

extern VECTORCH *Global_ShapePoints;
extern VECTORCH *Global_ShapeVNormals;
extern int ShadowsPretendNoFloatBlend;

// Where each number is in a light on the list. See kToyLightFloats.
enum
{
	kLightRange = 3,
	kLightRed = 4,
	kLightGreen = 5,
	kLightBlue = 6,
	kLightKind = 7,
	kLightLook = 8
};

// What a light's kind number means for one added per pixel, and the shapes in lightShapes.fxh.
static const float kKindAddedPerPixel = 2.0f;

// What a light's look says: 0 is a flare, 1 is any other light, and this is the marine's shoulder lamp
static const float kLookCone = 2.0f;
static const float kShapeGame = 1.0f;
static const float kShapeFlare = 2.0f;
static const float kShapeCone = 3.0f;

// Which sampler each picture goes on, as lightShapes.fxh, lightShare.psh and lightOne.psh expect.
enum
{
	kSamplerDepth = 0,
	kSamplerNormals = 1,
	kSamplerColours = 2,
	kSamplerTotals = 3,
	kSamplerMask = 4,
	kNumSamplers = 5
};

// The echo mode's light (lightOneEcho.psh) reads no mask: the echo's wave picture goes on the mask's sampler instead
static const int kSamplerWaves = kSamplerMask;

static IDirect3DTexture9 *totalTexture = 0;
static IDirect3DSurface9 *totalSurface = 0;
static bool totalFailed = false;
static UINT totalWidth = 0;
static UINT totalHeight = 0;

// THE ECHO'S WAVE PICTURE (shaders/lightOneEchoWaves.psh): the frame's sound waves added up once at each pixel, which the echo mode's light
// (lightOneEcho.psh) then reads at the 37 places it looks at for each pixel. Made with the total, the same size and kind, and only while
// the echo sense is on (both its shaders made). If the card won't make it, the echo mode shows the ordinary lights instead.
static IDirect3DTexture9 *waveTexture = 0;
static IDirect3DSurface9 *waveSurface = 0;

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

void PixelLights_Release()
{
	ReleaseWavePicture();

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
static void SetScreenConstant(LPDIRECT3DDEVICE9 device)
{
	float const screen[4] =
	{
		1.0f / (float)totalWidth, 1.0f / (float)totalHeight,
		1.0f / d3d.matProjection._11, 1.0f / d3d.matProjection._22,
	};

	device->SetPixelShaderConstantF(0, screen, 1);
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
// every one inside its limits. Added 2026-11-14 by Melanikus (Dietrich) for the AvP port (R-LAMP-1).
static void SetLampLookConstants(LPDIRECT3DDEVICE9 device)
{
	float look[8];

	ShoulderLamp_LightNumbers(look);
	device->SetPixelShaderConstantF(26, look, 2);
}

// The same four passes through the render seam, at the end of this file (render_seam.h): each function below asks for them first, with
// -dev -rendernew. Added 2026-12-03 by Melanikus (Dietrich) for the AvP port.
static float SeamDrawTotal(const float *lights, int numLights, const RECT *reach, const bool *reachesScreen, IDirect3DTexture9 *depth);
static HRESULT SeamAddShareToMask(const float *light, float strength, IDirect3DTexture9 *depth);
static void SeamAddLight(const float *light, IDirect3DTexture9 *mask, IDirect3DTexture9 *depth, float softWidth, float softStaysWideTo);
static void SeamAddLampGlint(IDirect3DTexture9 *depth, const float *lampSwingSpotPlace);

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

// The glint where the painted shoulder lamp lands. See shaders/lightLampShine.psh for what these are. The caller puts back the card's settings afterwards.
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

// The lights left out of the object being lit. Each one's LocalLP has been set for that object, the same as a light that stayed in.
static LIGHTBLOCK *lightsLeftOut[kToyMostLights];
static int numLightsLeftOut = 0;

void PixelLights_ForgetLeftOut()
{
	numLightsLeftOut = 0;
}

void PixelLights_NoteLeftOut(LIGHTBLOCK *light)
{
	if (numLightsLeftOut < kToyMostLights)
	{
		lightsLeftOut[numLightsLeftOut++] = light;
	}
}

static unsigned char AddUpTo255(unsigned char value, int more)
{
	int const total = value + more;
	return (unsigned char)((total > 255) ? 255 : total);
}

// The game's own sum for one corner (kshape.cpp, VertexIntensity_Standard_Opt), for the lights left out. This adds to the corner, and not to the
// shape's list of finished corners, because a solid polygon can share this point and mustn't get these lights. A flare comes here at its
// dim cap, because ToyHoldFlaresToTheirCap has already set the number read here.
void PixelLights_LightSeeThroughCorner(RENDERVERTEX *corner, int vertexNumber)
{
	if (!numLightsLeftOut)
	{
		return;
	}

	VECTORCH const *point = Global_ShapePoints + vertexNumber;
	VECTORCH const *normal = Global_ShapeVNormals ? Global_ShapeVNormals + vertexNumber : 0;
	int red = 0, green = 0, blue = 0;
	int glowRed = 0, glowGreen = 0, glowBlue = 0;

	for (int i = 0; i < numLightsLeftOut; i++)
	{
		LIGHTBLOCK const *light = lightsLeftOut[i];

		VECTORCH toLight;
		toLight.vx = light->LocalLP.vx - point->vx;
		toLight.vy = light->LocalLP.vy - point->vy;
		toLight.vz = light->LocalLP.vz - point->vz;

		int const distance = Approximate3dMagnitude(&toLight);

		if (distance >= light->LightRange)
		{
			continue;
		}

		int amount = MUL_FIXED(light->LightRange - distance, light->BrightnessOverRange);

		if (distance > 0 && normal)
		{
			int const facing = MUL_FIXED(normal->vx, toLight.vx) + MUL_FIXED(normal->vy, toLight.vy) + MUL_FIXED(normal->vz, toLight.vz);

			amount = (facing > 0) ? (WideMulNarrowDiv(amount, facing, distance) + amount / 4) / 2 : amount / 8;
		}

		int const r = MUL_FIXED(amount, light->RedScale);
		int const g = MUL_FIXED(amount, light->GreenScale);
		int const b = MUL_FIXED(amount, light->BlueScale);

		red += r;
		green += g;
		blue += b;

		if (!(light->LightFlags & LFlag_PreLitSource) && !(light->LightFlags & LFlag_NoSpecular))
		{
			glowRed += r;
			glowGreen += g;
			glowBlue += b;
		}
	}

	corner->R = AddUpTo255(corner->R, red >> 8);
	corner->G = AddUpTo255(corner->G, green >> 8);
	corner->B = AddUpTo255(corner->B, blue >> 8);
	corner->SpecularR = AddUpTo255(corner->SpecularR, glowRed >> 10);
	corner->SpecularG = AddUpTo255(corner->SpecularG, glowGreen >> 10);
	corner->SpecularB = AddUpTo255(corner->SpecularB, glowBlue >> 10);
}

// THE SAME FOUR PASSES THROUGH THE RENDER SEAM (render_seam.h), with -dev -rendernew. The same numbers in the same order as the four above,
// every call to the card asked of the seam's renderer instead: these are what a renderer other than Direct3D 9 would be asked for. The four
// above stay as they are, the reference the compares measure these against. -renderdroplight leaves every other light out of the total,
// so the compare must find a difference. Added 2026-12-03 by Melanikus (Dietrich) for the AvP port.
static void SeamScreenConstant(RenderBackend &renderer)
{
	float const screen[4] =
	{
		1.0f / (float)totalWidth, 1.0f / (float)totalHeight,
		1.0f / d3d.matProjection._11, 1.0f / d3d.matProjection._22,
	};

	renderer.ScreenConstants(0, screen, 1);
}

static void SeamLampLookConstants(RenderBackend &renderer)
{
	float look[8];

	ShoulderLamp_LightNumbers(look);
	renderer.ScreenConstants(26, look, 2);
}

static void SeamSayTheLightsGoThrough()
{
	static bool said = false;

	if (!said)
	{
		said = true;
		LogString(std::string("render seam: the per-pixel lights go through the seam") +
			(RenderSeam_DropLight ? " (-renderdroplight: every other light left out of the total)" : ""));
	}
}

static float SeamDrawTotal(const float *lights, int numLights, const RECT *reach, const bool *reachesScreen, IDirect3DTexture9 *depth)
{
	RenderBackend &renderer = RenderSeam_Direct3D9();

	SeamSayTheLightsGoThrough();
	renderer.ScreenTarget(totalSurface);
	renderer.ScreenScissorOn(false);
	renderer.ScreenClear();
	renderer.ScreenShader(d3d.lightTotalEffect);
	SeamScreenConstant(renderer);
	SeamLampLookConstants(renderer);
	renderer.ScreenPicture(kSamplerDepth, depth);
	renderer.ScreenPicture(kSamplerNormals, SurfacePictures_Normal());
	renderer.ScreenPicture(kSamplerColours, SurfacePictures_Colour());
	renderer.ScreenState(false, true);
	renderer.ScreenScissorOn(true);

	double pixelsAsked = 0.0;
	unsigned int lightsSeen = 0;

	for (int i = 0; i < numLights && i < kToyMostLights; i++)
	{
		float const *light = &lights[i * kToyLightFloats];

		if (LightOnListIsDark(light) || !reachesScreen[i] || reach[i].right <= reach[i].left || reach[i].bottom <= reach[i].top)
		{
			continue;
		}

		if (RenderSeam_DropLight && (lightsSeen++ & 1u))
		{
			continue;
		}

		bool const perPixel = light[kLightKind] == kKindAddedPerPixel;
		float const constants[2 * 4] =
		{
			light[0], light[1], light[2], 1.0f / light[kLightRange],
			perPixel ? Largest(light[kLightRed], light[kLightGreen], light[kLightBlue]) : (light[kLightRed] + light[kLightGreen] + light[kLightBlue]) / 3.0f,
			perPixel ? ((light[kLightLook] == 0.0f) ? kShapeFlare : (light[kLightLook] == kLookCone) ? kShapeCone : kShapeGame) : light[kLightKind],
			perPixel ? 1.0f : 0.0f,
			0.0f,
		};

		renderer.ScreenScissorPart(reach[i]);
		renderer.ScreenConstants(1, constants, 2);

		if (perPixel && light[kLightLook] == kLookCone)
		{
			renderer.ScreenConstants(25, &light[kToyLightAim], 1);
		}

		renderer.ScreenRectangle();
		pixelsAsked += (double)(reach[i].right - reach[i].left) * (double)(reach[i].bottom - reach[i].top);
	}

	renderer.ScreenScissorOn(false);
	renderer.ScreenStopReading(kNumSamplers);

	return (float)(pixelsAsked / ((double)totalWidth * (double)totalHeight));
}

static HRESULT SeamAddShareToMask(const float *light, float strength, IDirect3DTexture9 *depth)
{
	RenderBackend &renderer = RenderSeam_Direct3D9();
	float const constants[2 * 4] =
	{
		light[0], light[1], light[2], 1.0f / light[kLightRange],
		(light[kLightRed] + light[kLightGreen] + light[kLightBlue]) / 3.0f, light[kLightKind], strength, 0.0f,
	};

	renderer.ScreenShader(d3d.lightShareEffect);
	SeamScreenConstant(renderer);
	SeamLampLookConstants(renderer);
	renderer.ScreenConstants(1, constants, 2);
	renderer.ScreenPicture(kSamplerDepth, depth);
	renderer.ScreenPicture(kSamplerNormals, SurfacePictures_Normal());
	renderer.ScreenPicture(kSamplerColours, SurfacePictures_Colour());
	renderer.ScreenPicture(kSamplerTotals, totalTexture);
	renderer.ScreenState(true, true);

	HRESULT const result = (HRESULT)renderer.ScreenRectangle();

	renderer.ScreenStopReading(kNumSamplers);
	return result;
}

static void SeamAddLight(const float *light, IDirect3DTexture9 *mask, IDirect3DTexture9 *depth, float softWidth, float softStaysWideTo)
{
	RenderBackend &renderer = RenderSeam_Direct3D9();
	float const bright = Largest(light[kLightRed], light[kLightGreen], light[kLightBlue]);
	float const perBright = (bright > 0.0f) ? 1.0f / bright : 0.0f;
	float look[4];

	PixelLook_Numbers(look);

	float const constants[5 * 4] =
	{
		light[0], light[1], light[2], 1.0f / light[kLightRange],
		light[kLightRed] * perBright, light[kLightGreen] * perBright, light[kLightBlue] * perBright, 0.0f,
		softWidth, softStaysWideTo, 0.0f, 0.0f,
		bright, (light[kLightLook] == 0.0f) ? 0.0f : 1.0f, (light[kLightLook] == kLookCone) ? 1.0f : 0.0f, 0.0f,
		look[0], look[1], look[2], 0.0f,
	};

	renderer.ScreenShader(d3d.lightOneEffect);
	SeamScreenConstant(renderer);
	SeamLampLookConstants(renderer);
	renderer.ScreenConstants(1, constants, 5);
	renderer.ScreenConstants(25, &light[kToyLightAim], 1);
	renderer.ScreenPicture(kSamplerDepth, depth);
	renderer.ScreenPicture(kSamplerNormals, SurfacePictures_Normal());
	renderer.ScreenPicture(kSamplerColours, SurfacePictures_Colour());
	renderer.ScreenPicture(kSamplerTotals, totalTexture);
	renderer.ScreenPicture(kSamplerMask, mask);
	renderer.ScreenState(false, true);
	renderer.ScreenRectangle();
	renderer.ScreenStopReading(kNumSamplers);
}

static void SeamAddLampGlint(IDirect3DTexture9 *depth, const float *lampSwingSpotPlace)
{
	if (d3d.lightLampShineEffect == kNullEffectID)
	{
		return;
	}

	RenderBackend &renderer = RenderSeam_Direct3D9();

	renderer.ScreenShader(d3d.lightLampShineEffect);
	SeamScreenConstant(renderer);
	renderer.ScreenConstants(1, lampSwingSpotPlace, 4);
	renderer.ScreenPicture(kSamplerDepth, depth);
	renderer.ScreenPicture(kSamplerNormals, SurfacePictures_Normal());
	renderer.ScreenPicture(kSamplerColours, SurfacePictures_Colour());
	renderer.ScreenScissorOn(false);
	renderer.ScreenState(false, true);
	renderer.ScreenRectangle();
	renderer.ScreenStopReading(kNumSamplers);
}
