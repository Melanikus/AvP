// snow_card_draw.cpp: THE SNOW'S BUILD-UP ON THE CARD. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words: "I want our vertex shader to be a vertex shader and do all this stuff on GPU and we just send data to update and never
// download back". The processor's steps of the snow (avpx_weather_buildup.cpp StepNow: it falls, it spreads, it falls off the lips) are taken again here on
// the card, as passes over pictures a texel a cell of the build-up's one map (snowCard.fxh says how they are laid out):
//   SENT ONCE A LEVEL (AvPxBuildUpCard, made by the build-up): each cell's open, share, hold and ground (cells), and the lips' table (lips).
//   EACH FRAME: only how many steps to take (the build-up counts them by the same clock as its own). For each step, two passes: the fall and the spread
//   (snowCardFall.psh) from state into scratch, then the lips (snowCardLips.psh) from scratch back into state. Then the picture the drawing reads, the
//   snow carried two cells under the cover, in two passes (snowCardRead.psh) through scratch into read.
//   NEVER READ BACK. Nothing here locks a picture the card wrote.
// THE CHECK (-dev -rendersnowcard turns all of this on, snow_card.h): the processor's steps still run, and its snow is sent as data each time it moves;
// a view in the screen's top-left corner draws the card's snow, red where it has more than the processor's and blue where less (snowCardCheck.psh).
// A LOST DEVICE (another program takes the screen, the window resized): the three pictures live on the card alone, so they are let go (the hook below)
// and made again at the next frame, started from the build-up's own time (snowCardSeed.psh) with the last minute's steps taken again on top.
// THE PASSES go through the renderer's seam (render_seam.h: a picture to draw into, a shader pair, numbers, pictures to read, one rectangle), so another
// renderer can take them as they are; only making the pictures, keeping the card's settings round the passes and the lost device are Direct3D 9's own.
// CAPS (a level is hostile input): the map is at most kFloodSnowMostCellsAside a side (the build-up makes nothing past it); a frame takes at most the
// build-up's most steps; a start again takes at most a minute of steps.

#ifndef USE_D3D9
// no other renderer steps the snow on the card yet (snow_card.h: the processor's steps are the snow there)
#else

#include "3dc.h"
#include "logstring.h"
#include "render_common.h"    // d3d: the effects and the device
#include "ShaderManager.h"    // kNullEffectID
#include "VertexDeclaration.h"
#include "d3_func.h"
#include "render_seam.h"      // RenderSeam_Direct3D9: the whole-screen passes
#include "device_reset_hooks.h"
#include "avpx_data.h"
#include "avpx_weather_buildup.h"
#include "snow_card.h"
#include "snow_card_draw.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
	int const kMostStartAgainSteps = 1800;   // a start again takes at most this many steps on top of the seed (a minute, at 30 steps a second)

	struct Card
	{
		LPDIRECT3DDEVICE9 device = nullptr;   // the device the pictures belong to
		int able = 0;                         // whether this card can: 0 not asked yet, 1 yes, -1 no (said once)
		bool hooked = false;                  // the lost device's hook added
		unsigned inputsVersion = 0;           // the build-up's version the inputs were sent for (0: none)
		int cellsX = 0, cellsZ = 0;
		IDirect3DTexture9 *state = nullptr;   // the snow now (R32F, on the card alone)
		IDirect3DTexture9 *scratch = nullptr; // after a step's fall and spread; then the read's first ring (R32F, on the card alone)
		IDirect3DTexture9 *read = nullptr;    // what the drawing reads (R32F, on the card alone)
		IDirect3DTexture9 *cells = nullptr;   // sent: open, share, hold, ground (A32B32G32R32F)
		IDirect3DTexture9 *lips = nullptr;    // sent: the lips' table (A32B32G32R32F)
		IDirect3DTexture9 *twin = nullptr;    // sent: the processor's snow, for the check (R32F)
		unsigned twinVersion = 0xFFFFFFFFu;   // the processor's map version the twin was sent for
		IDirect3DStateBlock9 *kept = nullptr; // the card's settings, kept round the passes and put back after
		bool started = false;                 // the snow now has been started (at the level's start, or again after a lost device)
		bool readMade = false;                // read holds this frame's snow
		long long steps = 0, startsAgain = 0, frames = 0;   // for the log (counted here, never read from the card)
	};

	Card card;

	void ReleaseOnCardAlone(Card &c)
	{
		if (c.state) { c.state->Release(); c.state = nullptr; }
		if (c.scratch) { c.scratch->Release(); c.scratch = nullptr; }
		if (c.read) { c.read->Release(); c.read = nullptr; }
		if (c.kept) { c.kept->Release(); c.kept = nullptr; }
		c.started = false;
		c.readMade = false;
	}

	void ReleaseAll(Card &c)
	{
		ReleaseOnCardAlone(c);

		if (c.cells) { c.cells->Release(); c.cells = nullptr; }
		if (c.lips) { c.lips->Release(); c.lips = nullptr; }
		if (c.twin) { c.twin->Release(); c.twin = nullptr; }
		c.inputsVersion = 0;
		c.twinVersion = 0xFFFFFFFFu;
		c.cellsX = c.cellsZ = 0;
	}

	// THE LOST DEVICE'S HOOK (device_reset_hooks.h): what lives on the card alone is let go before the reset; the sent pictures are the managed kind and
	// stay. The snow is started again at the next frame.
	void ReleaseForReset(void *cardItself)
	{
		Card *const c = (Card *)cardItself;

		if (c->state || c->read)
		{
			c->startsAgain++;
		}

		ReleaseOnCardAlone(*c);
	}

	// Whether this card can step the snow: the passes' shaders, a 32-bit one-number picture to draw into, the same read by a vertex shader (the drawing's),
	// and a four-number 32-bit picture to send. Said once either way.
	bool CanStep(LPDIRECT3DDEVICE9 device)
	{
		if (card.able != 0)
		{
			return card.able > 0;
		}

		card.able = -1;

		if (d3d.snowCardFallEffect == kNullEffectID || d3d.snowCardLipsEffect == kNullEffectID || d3d.snowCardReadEffect == kNullEffectID
			|| d3d.snowCardSeedEffect == kNullEffectID || d3d.snowCardCheckEffect == kNullEffectID || !d3d.mainDecl)
		{
			LogString("AvPx snow card: snowCard*.psh didn't load, so the snow stays on the processor");
			return false;
		}

		IDirect3D9 *direct3d = nullptr;
		D3DDEVICE_CREATION_PARAMETERS made;
		D3DDISPLAYMODE mode;

		if (FAILED(device->GetDirect3D(&direct3d)) || !direct3d)
		{
			LogString("AvPx snow card: couldn't ask what the card can do, so the snow stays on the processor");
			return false;
		}

		bool const asked = SUCCEEDED(device->GetCreationParameters(&made)) && SUCCEEDED(direct3d->GetAdapterDisplayMode(made.AdapterOrdinal, &mode));
		bool const target = asked && SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_R32F));
		bool const vertexRead = asked && SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_QUERY_VERTEXTEXTURE, D3DRTYPE_TEXTURE, D3DFMT_R32F));
		bool const four = asked && SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, 0, D3DRTYPE_TEXTURE, D3DFMT_A32B32G32R32F));
		direct3d->Release();

		if (!target || !vertexRead || !four)
		{
			LogString(std::string("AvPx snow card: this card can't (") + (!asked ? "couldn't ask" : !target ? "no 32-bit picture to draw into" : !vertexRead
				? "a vertex shader can't read a 32-bit picture" : "no four-number 32-bit picture") + "), so the snow stays on the processor");
			return false;
		}

		card.able = 1;
		LogString("AvPx snow card: this card can step the snow (32-bit pictures to draw into, read by a vertex shader, and sent)");
		return true;
	}

	// A picture on the card alone to draw into: one 32-bit number a texel
	IDirect3DTexture9 *MakeTarget(LPDIRECT3DDEVICE9 device, int x, int z)
	{
		IDirect3DTexture9 *made = nullptr;

		if (FAILED(device->CreateTexture((UINT)x, (UINT)z, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT, &made, NULL)))
		{
			return nullptr;
		}

		return made;
	}

	// A sent picture of x by z texels of `numbers` 32-bit numbers each (1 or 4), filled from from (x by z by numbers of them, row by row)
	IDirect3DTexture9 *Send(LPDIRECT3DDEVICE9 device, int x, int z, int numbers, const float *from)
	{
		IDirect3DTexture9 *made = nullptr;

		if (FAILED(device->CreateTexture((UINT)x, (UINT)z, 1, 0, numbers == 4 ? D3DFMT_A32B32G32R32F : D3DFMT_R32F, D3DPOOL_MANAGED, &made, NULL)))
		{
			return nullptr;
		}

		D3DLOCKED_RECT locked;

		if (FAILED(made->LockRect(0, &locked, NULL, 0)) || !locked.pBits)
		{
			made->Release();
			return nullptr;
		}

		for (int row = 0; row < z; row++)
		{
			memcpy((uint8_t *)locked.pBits + (size_t)row * (size_t)locked.Pitch, from + (size_t)row * (size_t)x * (size_t)numbers, (size_t)x * (size_t)numbers * sizeof(float));
		}

		made->UnlockRect(0);
		return made;
	}

	// ONE PASS through the seam: into `into`, with this pass's shader, the size in c0 and its own numbers from c1, reading the pictures on their stages
	struct Read
	{
		uint32_t stage;
		IDirect3DTexture9 *picture;
	};

	bool Pass(effectID_t effect, IDirect3DTexture9 *into, std::initializer_list<Read> reading, uint32_t firstNumbers, const float *numbers, uint32_t registers)
	{
		RenderBackend &seam = RenderSeam_Direct3D9();
		IDirect3DSurface9 *surface = nullptr;

		if (!into || FAILED(into->GetSurfaceLevel(0, &surface)) || !surface)
		{
			return false;
		}

		float const size[4] = { (float)card.cellsX, (float)card.cellsZ, 1.0f / (float)card.cellsX, 1.0f / (float)card.cellsZ };
		seam.ScreenTarget(surface);
		seam.ScreenShader(effect);
		seam.ScreenState(false, false);
		seam.ScreenScissorOn(false);
		seam.ScreenConstants(0, size, 1);

		if (numbers && registers > 0)
		{
			seam.ScreenConstants(firstNumbers, numbers, registers);
		}

		for (Read const &r : reading)
		{
			seam.ScreenPicture(r.stage, r.picture);
		}

		bool const drawn = SUCCEEDED(seam.ScreenRectangle());
		seam.ScreenStopReading(4);
		surface->Release();
		return drawn;
	}

	// One step: the fall and the spread into scratch, the lips back into state
	bool OneStep(AvPxBuildUpCard const &inputs)
	{
		float const step[4] = { inputs.addedPerStep, inputs.spread, inputs.stepUp, 0.0f };
		return Pass(d3d.snowCardFallEffect, card.scratch, { { 0, card.state }, { 1, card.cells } }, 1, step, 1)
			&& Pass(d3d.snowCardLipsEffect, card.state, { { 0, card.scratch }, { 1, card.cells }, { 2, card.lips } }, 1, nullptr, 0);
	}

	// THE START: the snow fallen by `seconds` (snowCardSeed.psh), then the last minute's steps taken again (at the level's start, none)
	bool Start(AvPxBuildUpCard const &inputs)
	{
		double const again = inputs.seconds < 60.0 ? inputs.seconds : 60.0;
		int const steps = inputs.stepSeconds > 0.0f ? (int)(again / (double)inputs.stepSeconds) : 0;
		int const taken = steps < kMostStartAgainSteps ? steps : kMostStartAgainSteps;
		double const seedAt = inputs.seconds - (double)taken * (double)inputs.stepSeconds;
		float const fallen[4] = { inputs.stepSeconds > 0.0f ? (float)(seedAt * (double)inputs.addedPerStep / (double)inputs.stepSeconds) : 0.0f, 0.0f, 0.0f, 0.0f };

		if (!Pass(d3d.snowCardSeedEffect, card.state, { { 1, card.cells }, { 2, card.lips } }, 3, fallen, 1))
		{
			return false;
		}

		for (int k = 0; k < taken; k++)
		{
			if (!OneStep(inputs))
			{
				return false;
			}
		}

		card.steps += taken;
		LogString("AvPx snow card: the snow started on the card at " + std::to_string(inputs.seconds) + " s (seeded at " + std::to_string(seedAt) + " s, "
			+ std::to_string(taken) + " steps taken again)");
		return true;
	}

	// The card's own settings kept, and the picture drawn into and the depth's surface taken off for the passes; Put back after
	struct Kept
	{
		IDirect3DSurface9 *target = nullptr;
		IDirect3DSurface9 *depth = nullptr;
		bool kept = false;
	};

	bool Keep(LPDIRECT3DDEVICE9 device, Kept &k)
	{
		if (!card.kept && FAILED(device->CreateStateBlock(D3DSBT_ALL, &card.kept)))
		{
			card.kept = nullptr;
			return false;
		}

		if (FAILED(card.kept->Capture()) || FAILED(device->GetRenderTarget(0, &k.target)))
		{
			return false;
		}

		device->GetDepthStencilSurface(&k.depth);   // none is fine
		device->SetDepthStencilSurface(NULL);       // a picture smaller or larger than the screen's depth: none is bound while the passes draw
		k.kept = true;
		return true;
	}

	void PutBack(LPDIRECT3DDEVICE9 device, Kept &k)
	{
		if (k.target)
		{
			device->SetRenderTarget(0, k.target);
			k.target->Release();
		}

		device->SetDepthStencilSurface(k.depth);

		if (k.depth)
		{
			k.depth->Release();
		}

		if (k.kept && card.kept)
		{
			card.kept->Apply();
		}
	}
}

IDirect3DTexture9 *AvPxSnowCard_Read()
{
	return (AvPxSnowCard_On() && card.readMade) ? card.read : nullptr;
}

// EACH FRAME, before the snow is drawn (d3d_render.cpp): the steps the build-up counted, then the picture the drawing reads
void AvPxSnowCard_Step()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	AvPxBuildUpCard &inputs = AvPxBuildUpCardInputs;
	card.readMade = false;

	if (!AvPxSnowCard_On() || !device || !inputs.made || inputs.cellsX < 1 || inputs.cellsZ < 1
		|| inputs.cells.size() != (size_t)inputs.cellsX * (size_t)inputs.cellsZ * 4u || inputs.lips.size() != inputs.cells.size())
	{
		return;
	}

	if (card.device && card.device != device)
	{
		ReleaseAll(card);
		card.able = 0;
	}

	card.device = device;

	if (!card.hooked)
	{
		card.hooked = DeviceReset_Add(&card, ReleaseForReset);
	}

	if (!CanStep(device))
	{
		return;
	}

	// a new level's map: its pictures sent, and the snow started again
	if (card.inputsVersion != inputs.version || card.cellsX != inputs.cellsX || card.cellsZ != inputs.cellsZ)
	{
		ReleaseAll(card);
		card.cellsX = inputs.cellsX;
		card.cellsZ = inputs.cellsZ;
		card.cells = Send(device, card.cellsX, card.cellsZ, 4, inputs.cells.data());
		card.lips = Send(device, card.cellsX, card.cellsZ, 4, inputs.lips.data());
		card.inputsVersion = inputs.version;

		if (!card.cells || !card.lips)
		{
			LogString("AvPx snow card: the card wouldn't take the map's pictures (" + std::to_string(card.cellsX) + " x " + std::to_string(card.cellsZ) + "), so the snow stays on the processor");
			card.able = -1;
			ReleaseAll(card);
			return;
		}
	}

	if (!card.state || !card.scratch || !card.read)
	{
		ReleaseOnCardAlone(card);
		card.state = MakeTarget(device, card.cellsX, card.cellsZ);
		card.scratch = MakeTarget(device, card.cellsX, card.cellsZ);
		card.read = MakeTarget(device, card.cellsX, card.cellsZ);

		if (!card.state || !card.scratch || !card.read)
		{
			LogString("AvPx snow card: the card wouldn't make its pictures to draw into, so the snow stays on the processor this frame");
			ReleaseOnCardAlone(card);
			return;
		}
	}

	Kept kept;

	if (!Keep(device, kept))
	{
		PutBack(device, kept);
		return;
	}

	bool done = true;

	if (!card.started)
	{
		done = Start(inputs);
		card.started = done;
		inputs.stepsOwed = 0;   // the start covers them
	}
	else
	{
		int const steps = inputs.stepsOwed < inputs.mostSteps ? inputs.stepsOwed : inputs.mostSteps;
		inputs.stepsOwed = 0;

		for (int k = 0; k < steps && done; k++)
		{
			done = OneStep(inputs);
		}

		card.steps += steps;
	}

	// the picture the drawing reads: two rings carried under the cover
	float const firstRing[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, secondRing[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
	done = done && Pass(d3d.snowCardReadEffect, card.scratch, { { 0, card.state }, { 1, card.cells } }, 2, firstRing, 1)
		&& Pass(d3d.snowCardReadEffect, card.read, { { 0, card.scratch }, { 1, card.cells } }, 2, secondRing, 1);
	PutBack(device, kept);
	card.readMade = done;

	if ((++card.frames % 300) == 0 || (card.frames == 1))
	{
		LogString("AvPx snow card: " + std::to_string(card.steps) + " steps taken on the card so far over " + std::to_string(card.frames) + " frames, started again "
			+ std::to_string(card.startsAgain) + " times after a lost device" + (done ? "" : "; this frame's passes FAILED"));
	}
}

// THE CHECK, after the snow and the drips are drawn (d3d_render.cpp): the processor's snow sent when it moved, and the card's drawn beside it in the
// screen's top-left corner, red where the card has more and blue where less (snowCardCheck.psh)
void AvPxSnowCard_DrawCheck()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

	if (!AvPxSnowCard_On() || !device || !card.readMade || card.able <= 0 || AvPxBuildUpModules.size() != 1)
	{
		return;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)card.cellsX * (size_t)card.cellsZ;

	if (m.cellsX != card.cellsX || m.cellsZ != card.cellsZ || m.snow.size() != cells)
	{
		return;
	}

	if (!card.twin || card.twinVersion != m.version)
	{
		std::vector<float> snow(cells);

		for (size_t c = 0; c < cells; c++)
		{
			snow[c] = (float)m.snow[c];
		}

		if (card.twin)
		{
			card.twin->Release();
		}

		card.twin = Send(device, card.cellsX, card.cellsZ, 1, snow.data());
		card.twinVersion = m.version;

		if (!card.twin)
		{
			return;
		}
	}

	Kept kept;

	if (!Keep(device, kept) || !kept.target)
	{
		PutBack(device, kept);
		return;
	}

	D3DSURFACE_DESC screen;

	if (FAILED(kept.target->GetDesc(&screen)) || screen.Width < 64 || screen.Height < 64)
	{
		PutBack(device, kept);
		return;
	}

	// the view: at most a third of the screen's width and half its height, a cell to a whole number of pixels where it fits
	float const most = (float)screen.Width / 3.0f, mostDown = (float)screen.Height / 2.0f;
	float scale = most / (float)card.cellsX;
	scale = scale * (float)card.cellsZ > mostDown ? mostDown / (float)card.cellsZ : scale;
	scale = scale >= 1.0f ? (float)(int)scale : scale;
	float const width = scale * (float)card.cellsX, height = scale * (float)card.cellsZ;
	RECT const part = { 16, 16, 16 + (LONG)width, 16 + (LONG)height };
	float const size[4] = { (float)card.cellsX, (float)card.cellsZ, 1.0f / (float)card.cellsX, 1.0f / (float)card.cellsZ };
	float const corner[4] = { 16.0f, 16.0f, width, height };
	float const check[4] = { (float)kAvPxBuildUpShownStep + 2.0f, 0.0f, 0.0f, 0.0f };
	RenderBackend &seam = RenderSeam_Direct3D9();
	device->SetDepthStencilSurface(kept.depth);   // the screen's own, back for the screen
	seam.ScreenTarget(kept.target);
	seam.ScreenShader(d3d.snowCardCheckEffect);
	seam.ScreenState(false, false);
	seam.ScreenScissorPart(part);
	seam.ScreenScissorOn(true);
	seam.ScreenConstants(0, size, 1);
	seam.ScreenConstants(4, corner, 1);
	seam.ScreenConstants(5, check, 1);
	seam.ScreenPicture(0, card.state);
	seam.ScreenPicture(1, card.twin);
	seam.ScreenPicture(2, card.cells);
	seam.ScreenRectangle();
	seam.ScreenStopReading(3);
	seam.ScreenScissorOn(false);
	PutBack(device, kept);
}

#endif   // USE_D3D9
