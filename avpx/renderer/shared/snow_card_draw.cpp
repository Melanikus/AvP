// snow_card_draw.cpp: THE SNOW'S BUILD-UP ON THE CARD. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words: "I want our vertex shader to be a vertex shader and do all this stuff on GPU and we just send data to update and never
// download back". The processor's steps of the snow (avpx_weather_buildup.cpp StepNow: it falls, it spreads, it falls off the lips) are taken again here on
// the card, as passes over pictures a texel a cell of the build-up's one map (snowCard.fxh says how they are laid out):
//   SENT ONCE A LEVEL (AvPxBuildUpCard, made by the build-up): each cell's open, share, hold and ground (cells), and the lips' table (lips).
//   EACH FRAME: only how many steps to take (the build-up counts them by the same clock as its own). For each step, two passes: the fall and the spread
//   (snowCardFall.psh) from state into scratch, then the lips (snowCardLips.psh) from scratch back into state. Then the picture the drawing reads, the
//   snow carried two cells under the cover, in two passes (snowCardRead.psh) through scratch into read.
//   NEVER READ BACK by the game: its drawing and its steps lock no picture the card wrote. THE ONE DOWNLOAD is the developer's measure (AvPxSnowCard_TellWaterFlow,
//   at the end of this file): asked for by hand under -dev, it copies the water and its flux off the card once to add them up for the log, and gives nothing back to
//   the game. Asked whether a developer-only read-back for measurements was allowed, the answer, relayed 2026-12-23: "a of course, do what you need to debug".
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
#include "card_material.h"   // the water's flow view (the little map is larger with it)
#include "card_sent_sound.h" // the numbers sent to the card are looked at as they go in: one that is none or endless makes its cell no cell
#include "avpx_rain_doors.h" // how shut each door is, as the rain is sent it: an open door's cells let their water fall (snowCardDoors.psh)
#include "snow_card_draw.h"
#include "snow_tint.h"        // the probe's place (-dev -rendersnowprobe=x,z): a run made with it measures the water's flow there
#include "water_flow_tell.h"  // the measure itself: the card's water and flux added up, against a weir
#include "module.h"   // what kshape.h needs first
#include "kshape.h"   // the view (Global_VDB_Ptr): the player's place on the little map

extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;   // the view: where the eye is

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
	int const kMostStartAgainSteps = 1800;   // a start again takes at most this many steps on top of the seed (a minute, at 30 steps a second)
	int const kMostTrailSize = 1024;         // the trails' window, texels a side at most (the build-up's is 512)

	struct Card
	{
		LPDIRECT3DDEVICE9 device = nullptr;   // the device the pictures belong to
		int able = 0;                         // whether this card can: 0 not asked yet, 1 yes, -1 no (said once)
		bool hooked = false;                  // the lost device's hook added
		unsigned inputsVersion = 0;           // the build-up's version the inputs were sent for (0: none)
		int cellsX = 0, cellsZ = 0;
		IDirect3DTexture9 *state = nullptr;   // the snow now (R32F, on the card alone)
		IDirect3DTexture9 *scratch = nullptr; // after a step's fall and spread; then the read's first ring (R32F, on the card alone)
		IDirect3DTexture9 *read = nullptr;    // what the drawing reads (on the card alone): R32F, the depth; for water on a card that can, A32B32G32R32F: the depth and
		                                      // the second number, whether a pool may stand in the cell (snowCardRead.psh); read1 is made the same
		bool readTwo = false;                 // read (and read1) hold the second number
		bool toldReadTwo = false;
		IDirect3DTexture9 *flux[2] = { nullptr, nullptr };   // the water's flux (A32B32G32R32F, on the card alone): the one holding the last step's and the one a step writes (snowCardFlux.psh)
		int fluxNow = 0;                      // which of the two holds the last step's
		bool fluxOn = false;                  // the water's flux is stepped this level (the inputs ask for it and both pictures are made)
		bool fluxRefused = false;             // the card wouldn't make them (said once): the water keeps the pair rule
		IDirect3DTexture9 *waves[2] = { nullptr, nullptr };   // the waves bodies make in the water (snowCardWaves.psh; on the card alone): the one holding the last step's and the one a step writes
		int wavesNow = 0;                     // which of the two holds the last step's
		int wavesSize = 0;                    // their texels a side
		bool wavesStarted = false;            // both were written at rest, and stepped since
		bool wavesRefused = false;            // the card wouldn't make them, or the pass didn't load (said once): no waves
		bool wavesSmooth = false;             // the card blends their format between texels (else the drawing reads them by the nearest: rings in 6 cm steps up close)
		bool wavesInVertex = false;           // a vertex shader can read their format (the ground's corners then rise and fall with them; else only its light)
		IDirect3DTexture9 *shed = nullptr;    // the snow shed over each lip's edge in the last step, mm a second: the dusty stream's flow (R32F, on the card alone; snowCardShed.psh)
		bool shedMade = false;                // shed holds a step's flow (none before the first step after a start)
		bool shedRefused = false;             // the card wouldn't make it, or the pass didn't load: no stream (said once)
		IDirect3DTexture9 *cells = nullptr;   // sent: open, share, hold, ground (A32B32G32R32F)
		IDirect3DTexture9 *lips = nullptr;    // sent: the lips' table (A32B32G32R32F)
		IDirect3DTexture9 *next = nullptr;    // sent, for the water's flux alone: the table of neighbours (A32B32G32R32F; AvPxBuildUpCard next), else none
		// THE SECOND SHEET (water under cover: water_under_cover.h). The ground under a deck or a roof has its OWN pictures, each the map's size, so the first sheet's
		// pictures keep their size, their layout and every reader. Sent: its cells and its table. On the card alone: its water now, the scratch a step writes, what the
		// drawing reads, and its two flux pictures (fluxNow says which holds the last step's, as for the first sheet: the two sheets' flux always swap together)
		IDirect3DTexture9 *cells1 = nullptr, *next1 = nullptr;
		IDirect3DTexture9 *state1 = nullptr, *scratch1 = nullptr, *read1 = nullptr;
		// THE DOORS' CELLS (snowCardDoors.psh): sent, one number a cell (AvPxBuildUpCard doors), when the level has any; and two pictures on the card alone that the
		// pass writes into, one for each sheet, each then changed places with that sheet's fallen water (like for like: R32F, the map's size)
		IDirect3DTexture9 *doors = nullptr;
		IDirect3DTexture9 *doorAside[2] = { nullptr, nullptr };
		IDirect3DTexture9 *flux1[2] = { nullptr, nullptr };
		// THE STEP WITH A FLOW THAT KEEPS GOING (a proof: card_material.h -rendercardstep=inertial): before each step a small pass writes what each cell knows of
		// its four pairs (snowCardPairs.psh): their flows of the last step, and their kinds (each kind's number is the water standing at the pair, over 0 for a
		// wet pair and under 0 for a fall: the step takes a pair's speed from it), a picture each for each sheet ([0] the first sheet's, [1] the
		// second's; A32B32G32R32F, on the card alone). Made only when that step is asked; a card that won't make them keeps the table's step, said once
		IDirect3DTexture9 *pairs[2] = { nullptr, nullptr }, *kinds[2] = { nullptr, nullptr };
		bool keepsRefused = false;
		bool sheet1On = false;                // the second sheet is stepped this level
		bool sheet1Refused = false;           // the card wouldn't make its pictures (said once): the water stays under the sky
		bool read1Made = false;               // read1 holds this frame's water
		// THE FLOW THE DRAWING READS (snowCardFlow.psh), one picture a sheet, on the card alone, made each frame after the steps from the flux of the last step:
		// each cell's net outflow along x and z, and in the second sheet's a GHOST's cell holds the first sheet's (the join: snowPools.fxh)
		IDirect3DTexture9 *flow = nullptr, *flow1 = nullptr;
		bool flowMade = false, flow1Made = false;   // each holds this frame's
		bool flowRefused = false;                    // the pass or its pictures are not there (said once): the water is drawn all still
		IDirect3DTexture9 *twin = nullptr;    // sent: the processor's snow, for the check (R32F)
		unsigned twinVersion = 0xFFFFFFFFu;   // the processor's map version the twin was sent for
		bool passNoneTold = false;            // the log has said that a pass was given a number that is none or endless, and was not drawn (once)
		unsigned noneToldFor = 0;             // the build-up's version for which the log has said that the processor's snow or trail held a number that is none (once a level)
		IDirect3DStateBlock9 *kept = nullptr; // the card's settings, kept round the passes and put back after
		bool started = false;                 // the snow now has been started (at the level's start, or again after a lost device)
		bool readMade = false;                // read holds this frame's snow
		long long steps = 0, startsAgain = 0, frames = 0;   // for the log (counted here, never read from the card)

		// THE TRAILS (the prints and the objects' places, snowCardTrail.psh): two pictures of the trail's window, the one holding it now and the one a
		// pass draws into, swapped after each whole pass (R32F, on the card alone), and the processor's own trail sent for the check
		IDirect3DTexture9 *trail[2] = { nullptr, nullptr };
		int trailNow = 0;                     // which of the two holds the trail now
		int trailSize = 0;
		bool trailStarted = false;            // cleared at the level's start (and after a lost device: the prints made before it are gone)
		bool trailMade = false;               // the trail now holds this frame's
		IDirect3DTexture9 *trailTwin = nullptr;
		unsigned trailTwinVersion = 0xFFFFFFFFu;
		long long stamps = 0, stampsOff = 0;  // presses drawn, and left out for lying off the window or the map (for the log)
	};

	Card card;

	void ReleaseOnCardAlone(Card &c)
	{
		if (c.state) { c.state->Release(); c.state = nullptr; }
		if (c.scratch) { c.scratch->Release(); c.scratch = nullptr; }
		if (c.read) { c.read->Release(); c.read = nullptr; }
		if (c.shed) { c.shed->Release(); c.shed = nullptr; }
		for (int f = 0; f < 2; f++) { if (c.flux[f]) { c.flux[f]->Release(); c.flux[f] = nullptr; } }
		c.fluxOn = false;
		c.fluxNow = 0;
		if (c.state1) { c.state1->Release(); c.state1 = nullptr; }
		if (c.scratch1) { c.scratch1->Release(); c.scratch1 = nullptr; }
		if (c.read1) { c.read1->Release(); c.read1 = nullptr; }
		for (int f = 0; f < 2; f++) { if (c.flux1[f]) { c.flux1[f]->Release(); c.flux1[f] = nullptr; } }
		for (int f = 0; f < 2; f++) { if (c.pairs[f]) { c.pairs[f]->Release(); c.pairs[f] = nullptr; } if (c.kinds[f]) { c.kinds[f]->Release(); c.kinds[f] = nullptr; } }
		for (int f = 0; f < 2; f++) { if (c.doorAside[f]) { c.doorAside[f]->Release(); c.doorAside[f] = nullptr; } }
		if (c.flow) { c.flow->Release(); c.flow = nullptr; }
		if (c.flow1) { c.flow1->Release(); c.flow1 = nullptr; }
		c.flowMade = c.flow1Made = false;
		c.sheet1On = false;
		c.read1Made = false;
		for (int f = 0; f < 2; f++) { if (c.waves[f]) { c.waves[f]->Release(); c.waves[f] = nullptr; } }
		c.wavesStarted = false;
		c.wavesNow = 0;
		if (c.kept) { c.kept->Release(); c.kept = nullptr; }
		if (c.trail[0]) { c.trail[0]->Release(); c.trail[0] = nullptr; }
		if (c.trail[1]) { c.trail[1]->Release(); c.trail[1] = nullptr; }
		c.started = false;
		c.readMade = false;
		c.shedMade = false;
		c.trailStarted = false;
		c.trailMade = false;
	}

	void ReleaseAll(Card &c)
	{
		ReleaseOnCardAlone(c);

		if (c.cells) { c.cells->Release(); c.cells = nullptr; }
		if (c.lips) { c.lips->Release(); c.lips = nullptr; }
		if (c.next) { c.next->Release(); c.next = nullptr; }
		if (c.cells1) { c.cells1->Release(); c.cells1 = nullptr; }
		if (c.next1) { c.next1->Release(); c.next1 = nullptr; }
		if (c.doors) { c.doors->Release(); c.doors = nullptr; }
		if (c.twin) { c.twin->Release(); c.twin = nullptr; }
		if (c.trailTwin) { c.trailTwin->Release(); c.trailTwin = nullptr; }
		c.inputsVersion = 0;
		c.twinVersion = 0xFFFFFFFFu;
		c.trailTwinVersion = 0xFFFFFFFFu;
		c.cellsX = c.cellsZ = 0;
		c.trailSize = 0;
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

	// The format for the waves' pictures (snowCardWaves.psh): four 16-bit numbers when the card draws into it AND blends it between texels (the drawing then reads
	// smooth rings), else four 32-bit ones read by the nearest texel, else none. Asked once
	// (*inVertex: whether a vertex shader can read that format too)
	bool WavesFormat(LPDIRECT3DDEVICE9 device, D3DFORMAT *format, bool *smooth, bool *inVertex)
	{
		static int answer = 0;   // 0 not asked, 1 the 16-bit one, 2 the 32-bit one, -1 none
		static bool vertexReads = false;

		if (answer == 0)
		{
			IDirect3D9 *direct3d = nullptr;
			D3DDEVICE_CREATION_PARAMETERS made;
			D3DDISPLAYMODE mode;
			bool const asked = SUCCEEDED(device->GetDirect3D(&direct3d)) && direct3d && SUCCEEDED(device->GetCreationParameters(&made)) && SUCCEEDED(direct3d->GetAdapterDisplayMode(made.AdapterOrdinal, &mode));
			bool const half = asked && SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_FILTER, D3DRTYPE_TEXTURE, D3DFMT_A16B16G16R16F));
			bool const whole = asked && SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_A32B32G32R32F));
			vertexReads = asked && (half || whole) && SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_QUERY_VERTEXTEXTURE, D3DRTYPE_TEXTURE, half ? D3DFMT_A16B16G16R16F : D3DFMT_A32B32G32R32F));

			if (direct3d)
			{
				direct3d->Release();
			}

			answer = half ? 1 : (whole ? 2 : -1);
		}

		*format = answer == 1 ? D3DFMT_A16B16G16R16F : D3DFMT_A32B32G32R32F;
		*smooth = answer == 1;
		*inVertex = answer > 0 && vertexReads;
		return answer > 0;
	}

	// Whether this card can draw into a four-number 32-bit picture (the water's flux): asked once
	bool CanDrawFlux(LPDIRECT3DDEVICE9 device)
	{
		static int answer = 0;   // 0 not asked, 1 yes, -1 no

		if (answer == 0)
		{
			IDirect3D9 *direct3d = nullptr;
			D3DDEVICE_CREATION_PARAMETERS made;
			D3DDISPLAYMODE mode;
			bool const can = SUCCEEDED(device->GetDirect3D(&direct3d)) && direct3d && SUCCEEDED(device->GetCreationParameters(&made)) && SUCCEEDED(direct3d->GetAdapterDisplayMode(made.AdapterOrdinal, &mode)) &&
			                 SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_A32B32G32R32F));

			if (direct3d)
			{
				direct3d->Release();
			}

			answer = can ? 1 : -1;
		}

		return answer > 0;
	}

	// Whether this card can draw into a four-number 32-bit picture AND read it in a vertex shader (the water's read picture with its second number: the ground's
	// corners read it): asked once. A card that can't keeps the one-number read picture, and every cell then reads as one where a pool may stand, as before
	bool CanReadFourInVertex(LPDIRECT3DDEVICE9 device)
	{
		static int answer = 0;   // 0 not asked, 1 yes, -1 no

		if (answer == 0)
		{
			IDirect3D9 *direct3d = nullptr;
			D3DDEVICE_CREATION_PARAMETERS made;
			D3DDISPLAYMODE mode;
			bool const can = SUCCEEDED(device->GetDirect3D(&direct3d)) && direct3d && SUCCEEDED(device->GetCreationParameters(&made)) && SUCCEEDED(direct3d->GetAdapterDisplayMode(made.AdapterOrdinal, &mode)) &&
			                 SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_A32B32G32R32F)) &&
			                 SUCCEEDED(direct3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, D3DUSAGE_QUERY_VERTEXTEXTURE, D3DRTYPE_TEXTURE, D3DFMT_A32B32G32R32F));

			if (direct3d)
			{
				direct3d->Release();
			}

			answer = can ? 1 : -1;
		}

		return answer > 0;
	}

	// A picture on the card alone to draw into: one 32-bit number a texel
	IDirect3DTexture9 *MakeTarget(LPDIRECT3DDEVICE9 device, int x, int z, D3DFORMAT format = D3DFMT_R32F)
	{
		IDirect3DTexture9 *made = nullptr;

		if (FAILED(device->CreateTexture((UINT)x, (UINT)z, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &made, NULL)))
		{
			return nullptr;
		}

		return made;
	}

	// A sent picture of x by z texels of `numbers` 32-bit numbers each (1 or 4), filled from from (x by z by numbers of them, row by row).
	// EVERY NUMBER IS LOOKED AT AS IT GOES IN (card_sent_sound.h: the numbers come from the level's file, which is input from outside): a texel holding a number
	// that is none, endless or past the largest anything sent can be gets noCell: that picture's own numbers for a cell that is not there. *laid is added the
	// texels that were. THIS IS THE ONLY WAY a picture of 32-bit numbers is sent to the card, so no pass and no drawing can read such a number from a sent
	// picture (tests/card_sent_sound_test.cpp reads this file for that). The map's own lists are made sound together before they come here (Ready, below)
	IDirect3DTexture9 *Send(LPDIRECT3DDEVICE9 device, int x, int z, int numbers, const float *from, const float *noCell, long long *laid)
	{
		IDirect3DTexture9 *made = nullptr;

		if ((numbers != 1 && numbers != 4) || x < 1 || z < 1 || !from || !noCell || !laid)
		{
			return nullptr;
		}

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
			float *const to = (float *)((uint8_t *)locked.pBits + (size_t)row * (size_t)locked.Pitch);

			memcpy(to, from + (size_t)row * (size_t)x * (size_t)numbers, (size_t)x * (size_t)numbers * sizeof(float));
			*laid += AvPxSent_LayNoCell(to, (size_t)x, numbers, noCell, nullptr);
		}

		made->UnlockRect(0);
		return made;
	}

	// A PICTURE THE CARD WROTE, COPIED OFF IT, for the developer's measure alone (the top of this file; water_flow_tell.h says what it is for): x by z texels of
	// `numbers` 32-bit numbers each (1 or 4), row by row into `into`. False, and nothing, for a picture of another size or format than asked, or when the card
	// refuses any step of it
	bool ReadBack(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *from, int x, int z, int numbers, std::vector<float> *into)
	{
		D3DFORMAT const format = numbers == 4 ? D3DFMT_A32B32G32R32F : D3DFMT_R32F;
		D3DSURFACE_DESC is;

		into->clear();

		if (!device || !from || x < 1 || z < 1 || (numbers != 1 && numbers != 4) || FAILED(from->GetLevelDesc(0, &is)) || is.Width != (UINT)x || is.Height != (UINT)z || is.Format != format)
		{
			return false;
		}

		IDirect3DSurface9 *onCard = nullptr, *copy = nullptr;
		bool done = false;

		if (SUCCEEDED(from->GetSurfaceLevel(0, &onCard)) && onCard && SUCCEEDED(device->CreateOffscreenPlainSurface((UINT)x, (UINT)z, format, D3DPOOL_SYSTEMMEM, &copy, NULL)) && copy
			&& SUCCEEDED(device->GetRenderTargetData(onCard, copy)))
		{
			D3DLOCKED_RECT locked;

			if (SUCCEEDED(copy->LockRect(&locked, NULL, D3DLOCK_READONLY)))
			{
				size_t const row = (size_t)x * (size_t)numbers * sizeof(float);

				// (a row shorter than the picture's is no picture of ours: nothing is copied past what the card says it gave)
				if (locked.pBits && locked.Pitch > 0 && (size_t)locked.Pitch >= row)
				{
					into->resize((size_t)x * (size_t)z * (size_t)numbers);

					for (int r = 0; r < z; r++)
					{
						memcpy(into->data() + (size_t)r * (size_t)x * (size_t)numbers, (const uint8_t *)locked.pBits + (size_t)r * (size_t)locked.Pitch, row);
					}

					done = true;
				}

				copy->UnlockRect();
			}
		}

		if (copy) { copy->Release(); }
		if (onCard) { onCard->Release(); }
		return done;
	}

	// ONE PASS through the seam: into `into`, with this pass's shader, the size in c0 and its own numbers from c1, reading the pictures on their stages
	struct Read
	{
		uint32_t stage;
		IDirect3DTexture9 *picture;
	};

	// (sizeX by sizeZ: the picture's texels, the map's cells when 0; only: the texels it draws over, all of them when null)
	bool Pass(effectID_t effect, IDirect3DTexture9 *into, std::initializer_list<Read> reading, uint32_t firstNumbers, const float *numbers, uint32_t registers,
		int sizeX = 0, int sizeZ = 0, RECT const *only = nullptr)
	{
		RenderBackend &seam = RenderSeam_Direct3D9();
		IDirect3DSurface9 *surface = nullptr;

		// THE PASS'S OWN NUMBERS ARE LOOKED AT AS THE PICTURES' ARE (card_sent_sound.h): they are made from the game's state and the launch words each frame. A pass
		// given a number that is none or endless IS NOT DRAWN: the picture it would have written keeps what it held, so nothing is made from such a number
		if (registers > 0 && !AvPxSent_AllNumbers(numbers, numbers ? (size_t)registers * 4u : 0u))
		{
			if (!card.passNoneTold)
			{
				LogString("AvPx snow card: A PASS WAS GIVEN A NUMBER THAT IS NO NUMBER OR ENDLESS, and was not drawn: its picture keeps what it held (said once; the frame's line says the passes failed)");
				card.passNoneTold = true;
			}

			return false;
		}

		if (!into || FAILED(into->GetSurfaceLevel(0, &surface)) || !surface)
		{
			return false;
		}

		int const x = sizeX > 0 ? sizeX : card.cellsX, z = sizeZ > 0 ? sizeZ : card.cellsZ;
		float const size[4] = { (float)x, (float)z, 1.0f / (float)x, 1.0f / (float)z };
		seam.ScreenTarget(surface);
		seam.ScreenShader(effect);
		seam.ScreenState(false, false);

		if (only)
		{
			seam.ScreenScissorPart(*only);
		}

		seam.ScreenScissorOn(only != nullptr);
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
		seam.ScreenStopReading(10);   // every stage a pass may read (the flux pass of the step that keeps its flow reads ten), so no picture stays bound when a later pass draws into it
		seam.ScreenScissorOn(false);
		surface->Release();
		return drawn;
	}

	// THE TRAILS' FRAME (snowCardTrail.psh), in the processor's order: the window's move, each press (drawn into the other picture over its own texels,
	// and copied back), then the filling back. Reads the snow now (state) for each press's depth. A press off the window or off the map is left out
	// (counted), as the processor's finds no snow there
	bool TrailFrame(AvPxBuildUpCard &inputs)
	{
		int const size = card.trailSize;
		AvPxTrailMap const &window = AvPxTrail;
		AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
		float const place[4] = { (float)window.originX, (float)window.originZ, (float)window.cellSize, 0.0f };
		int const shiftX = inputs.trailShiftX, shiftZ = inputs.trailShiftZ;
		float const fill = (float)inputs.trailFill;
		std::vector<AvPxBuildUpCardStamp> const stamps = inputs.stamps;
		inputs.trailShiftX = inputs.trailShiftZ = 0;
		inputs.trailFill = 0.0;
		inputs.stamps.clear();
		bool done = true;

		if (shiftX != 0 || shiftZ != 0)
		{
			float const mode[4] = { 0.0f, (float)shiftX, (float)shiftZ, 0.0f };
			done = Pass(d3d.snowCardTrailEffect, card.trail[1 - card.trailNow], { { 0, card.trail[card.trailNow] } }, 1, mode, 1, size, size);
			card.trailNow = done ? 1 - card.trailNow : card.trailNow;
		}

		for (AvPxBuildUpCardStamp const &s : stamps)
		{
			if (!done)
			{
				break;
			}

			// its texels: as far out as its rim reaches (the processor's own reach), held to the window
			double const reach = (s.kind == 0 ? std::max(s.halfA, s.halfB) * 1.45 : (double)s.halfA + (double)s.halfB + 150.0) + window.cellSize;
			long const tx0 = std::max(0L, (long)std::floor((s.x - reach - window.originX) / window.cellSize)), tx1 = std::min((long)size - 1, (long)std::floor((s.x + reach - window.originX) / window.cellSize));
			long const tz0 = std::max(0L, (long)std::floor((s.z - reach - window.originZ) / window.cellSize)), tz1 = std::min((long)size - 1, (long)std::floor((s.z + reach - window.originZ) / window.cellSize));
			long const cx = (long)std::floor((s.x - m.originX) / (double)m.cellSize), cz = (long)std::floor((s.z - m.originZ) / (double)m.cellSize);

			if (tx0 > tx1 || tz0 > tz1 || cx < 0 || cz < 0 || cx >= card.cellsX || cz >= card.cellsZ)
			{
				card.stampsOff++;
				continue;
			}

			RECT const only = { tx0, tz0, tx1 + 1, tz1 + 1 };
			float const numbers[6][4] =
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ place[0], place[1], place[2], 0.0f },
				{ s.x, s.z, (float)s.kind, s.least },
				{ s.ax, s.az, s.bx, s.bz },
				{ s.halfA, s.halfB, s.pressShare, s.pressAdd },
				{ s.rimShare, s.rimMost, ((float)cx + 0.5f) / (float)card.cellsX, ((float)cz + 0.5f) / (float)card.cellsZ }
			};
			float const copy[4] = { 2.0f, 0.0f, 0.0f, 0.0f };
			IDirect3DTexture9 *const now = card.trail[card.trailNow], *const other = card.trail[1 - card.trailNow];
			done = Pass(d3d.snowCardTrailEffect, other, { { 0, now }, { 1, card.state }, { 2, card.cells } }, 1, &numbers[0][0], 6, size, size, &only)
				&& Pass(d3d.snowCardTrailEffect, now, { { 0, other } }, 1, copy, 1, size, size, &only);
			card.stamps++;
		}

		if (done && fill > 0.0f)
		{
			float const mode[4] = { 3.0f, 0.0f, 0.0f, fill };
			done = Pass(d3d.snowCardTrailEffect, card.trail[1 - card.trailNow], { { 0, card.trail[card.trailNow] } }, 1, mode, 1, size, size);
			card.trailNow = done ? 1 - card.trailNow : card.trailNow;
		}

		return done;
	}

	// THE WATER'S FLUX AND FALL OVER BOTH SHEETS, IN THE ONE ORDER THAT LOSES NO WATER (water under cover). A pipe between the two sheets is one number that both its
	// ends read. So within a step:
	//   1. THE FLUX of sheet 0 and of sheet 1, each from the depths BOTH sheets ended the last step with (neither sheet's depth has been written yet);
	//   2. the flux pictures swap, both together;
	//   3. THE FALL of sheet 0 and of sheet 1, each from the new flux of BOTH.
	// Interleaved (a sheet's fall before the other's flux), a pipe between the sheets would be worked out from one step's depth at one end and the next step's at
	// the other, or one end would add the last step's flux while the other took off this step's: water made or lost at every way in, with nothing on the screen
	// to show it. tests/water_under_cover_test.cpp reads this function's text and holds the order.
	// The first sheet's fall goes into scratch and it has no swap here: the lips pass, after this (OneStep), writes its water back into state, as before. The second
	// sheet has no lips: its fall is its water, so state1 and scratch1 swap here.
	// A STEP THAT FAILS PART WAY IS DROPPED WHOLE (false), and no water is made or lost by it: neither sheet's water has been written when a pass fails (the first
	// sheet's waits for the lips, the second's swap comes after its own fall). Only the flux pictures may have moved on, and the next step reads those as momentum alone
	// WATER FALLS THROUGH AN OPEN DOOR'S CELLS (snowCardDoors.psh says what and why), between the second sheet's fall and its swap in FluxAndFall. Each sheet's
	// new water is drawn into a picture of its own, from the same two fallen pictures as they stand (so both work out the same amount); only when BOTH draws are done do the pictures change places with the
	// fallen ones (two pointers each, nothing drawn). So a draw that fails leaves every picture that counts as it was, and the step is dropped whole, as FluxAndFall
	// promises. Nothing is drawn while every door is shut, or on a level with no doors' cells: true, and the step goes on as it always did
	bool DoorsLetTheirWaterFall()
	{
		if (!card.sheet1On || !card.doors || !card.doorAside[0] || !card.doorAside[1] || d3d.snowCardDoorsEffect == kNullEffectID)
		{
			return true;
		}

		// c1: which sheet the draw writes; c2 to c33: how shut each door is, as the rain is sent it this frame (a slot with no door reads shut)
		float numbers[1 + AvPxRainDoors::kMost][4] = {};
		bool anyOpen = false;

		AvPxRainDoors_Fill(&numbers[1], AvPxRainDoors::kMost);

		for (int d = 0; d < AvPxRainDoors::kMost; d++)
		{
			anyOpen = anyOpen || numbers[1 + d][0] < 0.5f;
		}

		if (!anyOpen)
		{
			return true;
		}

		numbers[0][0] = 0.0f;   // the sheet under: it takes

		if (!Pass(d3d.snowCardDoorsEffect, card.doorAside[1], { { 0, card.scratch1 }, { 1, card.scratch }, { 2, card.doors }, { 3, card.cells1 } }, 1, &numbers[0][0], 1 + AvPxRainDoors::kMost))
		{
			return false;
		}

		numbers[0][0] = 1.0f;   // the sheet the doors lie on: it gives

		if (!Pass(d3d.snowCardDoorsEffect, card.doorAside[0], { { 0, card.scratch1 }, { 1, card.scratch }, { 2, card.doors }, { 3, card.cells1 } }, 1, &numbers[0][0], 1 + AvPxRainDoors::kMost))
		{
			return false;
		}

		std::swap(card.doorAside[1], card.scratch1);
		std::swap(card.doorAside[0], card.scratch);
		return true;
	}

	bool FluxAndFall(AvPxBuildUpCard const &inputs, const float *step)
	{
		float const cellsInASheet = card.sheet1On ? (float)card.cellsX * (float)card.cellsZ : 0.0f;   // 0: one sheet, and a neighbour's number past the map is none
		// c1: c, damp, the pipe limit, Manning's n; c2: 0 not the start, the cell mm, the step's seconds, the fastest a pipe sends; c3: the cells in a sheet (0: one sheet), which sheet this pass writes;
		// c4: 1 for the step with a flow that keeps going (a proof: card_material.h -rendercardstep=inertial, water_step.h), and the most of its weighting
		// (only with its pairs' pictures for every sheet there is: snowCardPairs.psh writes them just before each step, below)
		bool const keepsGoing = inputs.fluxKeeps && d3d.snowCardPairsEffect != kNullEffectID && card.pairs[0] && card.kinds[0] && (!card.sheet1On || (card.pairs[1] && card.kinds[1]));
		float const keeps = keepsGoing ? 1.0f : 0.0f;
		float const flow0[16] = { inputs.fluxSpread, inputs.fluxDamp, inputs.stepUp, inputs.fluxRoughness, 0.0f, inputs.cellMm, inputs.stepSeconds, inputs.fluxSpeedCap, cellsInASheet, 0.0f, 0.0f, 0.0f, keeps, inputs.fluxCalm, 0.0f, 0.0f };
		float const flow1[16] = { inputs.fluxSpread, inputs.fluxDamp, inputs.stepUp, inputs.fluxRoughness, 0.0f, inputs.cellMm, inputs.stepSeconds, inputs.fluxSpeedCap, cellsInASheet, 1.0f, 0.0f, 0.0f, keeps, inputs.fluxCalm, 0.0f, 0.0f };
		// c1: the step's numbers (OneStep); c2: the cells in a sheet (0: one sheet), which sheet this pass writes
		// (c2.z: what the back of a ceiling keeps of its water over this step: snowCardFall.psh; card_material.h RAIN ONLY WHERE THERE IS SKY)
		float const fall0[8] = { step[0], step[1], step[2], step[3], cellsInASheet, 0.0f, inputs.backKeeps, 0.0f };
		float const fall1[8] = { step[0], step[1], step[2], step[3], cellsInASheet, 1.0f, inputs.backKeeps, 0.0f };
		int const last = card.fluxNow, next = 1 - card.fluxNow;

		// WHAT EACH CELL KNOWS OF ITS FOUR PAIRS, before the step that keeps its flow: the flows of the last step and the kinds as the water stands now, each sheet's
		// from both sheets' last flux and water (c1: 0 the flows or 1 the kinds, the pipe's limit; c2: the cells in a sheet, which sheet)
		if (keepsGoing)
		{
			for (int s = 0; s < (card.sheet1On ? 2 : 1); s++)
			{
				IDirect3DTexture9 *const sent = s == 0 ? card.flux[last] : card.flux1[last], *const otherSent = s == 0 ? (card.sheet1On ? card.flux1[last] : nullptr) : card.flux[last];
				IDirect3DTexture9 *const cells = s == 0 ? card.cells : card.cells1, *const otherCells = s == 0 ? (card.sheet1On ? card.cells1 : nullptr) : card.cells;
				IDirect3DTexture9 *const water = s == 0 ? card.state : card.state1, *const otherWater = s == 0 ? (card.sheet1On ? card.state1 : nullptr) : card.state;
				float const flows[8] = { 0.0f, inputs.stepUp, 0.0f, 0.0f, cellsInASheet, (float)s, 0.0f, 0.0f }, theKinds[8] = { 1.0f, inputs.stepUp, 0.0f, 0.0f, cellsInASheet, (float)s, 0.0f, 0.0f };

				if (!Pass(d3d.snowCardPairsEffect, card.pairs[s], { { 0, sent }, { 1, cells }, { 2, water }, { 3, s == 0 ? card.next : card.next1 }, { 4, otherSent }, { 5, otherCells }, { 6, otherWater } }, 1, flows, 2)
					|| !Pass(d3d.snowCardPairsEffect, card.kinds[s], { { 0, sent }, { 1, cells }, { 2, water }, { 3, s == 0 ? card.next : card.next1 }, { 4, otherSent }, { 5, otherCells }, { 6, otherWater } }, 1, theKinds, 2))
				{
					return false;
				}
			}
		}

		if (!Pass(d3d.snowCardFluxEffect, card.flux[next], { { 0, card.state }, { 1, card.cells }, { 2, card.flux[last] }, { 3, card.next }, { 4, card.sheet1On ? card.state1 : nullptr }, { 5, card.sheet1On ? card.cells1 : nullptr }, { 6, keepsGoing ? card.pairs[0] : nullptr }, { 7, keepsGoing ? card.kinds[0] : nullptr },
			{ 8, keepsGoing && card.sheet1On ? card.pairs[1] : nullptr }, { 9, keepsGoing && card.sheet1On ? card.kinds[1] : nullptr } }, 1, flow0, 4))
		{
			return false;
		}

		if (card.sheet1On && !Pass(d3d.snowCardFluxEffect, card.flux1[next], { { 0, card.state1 }, { 1, card.cells1 }, { 2, card.flux1[last] }, { 3, card.next1 }, { 4, card.state }, { 5, card.cells }, { 6, keepsGoing ? card.pairs[1] : nullptr }, { 7, keepsGoing ? card.kinds[1] : nullptr },
			{ 8, keepsGoing ? card.pairs[0] : nullptr }, { 9, keepsGoing ? card.kinds[0] : nullptr } }, 1, flow1, 4))
		{
			return false;
		}

		card.fluxNow = next;

		if (!Pass(d3d.snowCardFallEffect, card.scratch, { { 0, card.state }, { 1, card.cells }, { 2, card.flux[next] }, { 3, card.next }, { 4, card.sheet1On ? card.flux1[next] : nullptr } }, 1, fall0, 2))
		{
			return false;
		}

		if (card.sheet1On)
		{
			if (!Pass(d3d.snowCardFallEffect, card.scratch1, { { 0, card.state1 }, { 1, card.cells1 }, { 2, card.flux1[next] }, { 3, card.next1 }, { 4, card.flux[next] } }, 1, fall1, 2))
			{
				return false;
			}

			// an open door's cells let their water fall to the ground under them, after both falls and before the second sheet's water is swapped in
			if (!DoorsLetTheirWaterFall())
			{
				return false;
			}

			IDirect3DTexture9 *const fallen = card.scratch1;
			card.scratch1 = card.state1;
			card.state1 = fallen;
		}

		return true;
	}

	// One step: the fall and the spread into scratch, the lips back into state; then, while scratch still holds the step's fall, what each lip shed, as a flow
	// (the dusty stream's: snowCardShed.psh), when there is a picture for it. A shed pass that fails leaves the snow's step done and the stream without a flow
	bool OneStep(AvPxBuildUpCard const &inputs)
	{
		float const material[4] = { inputs.water ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };   // snowCardLips.psh c1: 1 for water (a lip sheds by the two cells' surfaces)
		// w: 1 for water by the surface rule between pairs, 2 for water by the flux (snowCardFall.psh)
		float const step[4] = { inputs.addedPerStep, inputs.spread, inputs.stepUp, inputs.water ? (card.fluxOn ? 2.0f : 1.0f) : 0.0f };
		// WATER BY THE FLUX: the flux, then the fall that reads it, over one sheet or two (FluxAndFall says the order). Snow and the pair rule: the fall alone
		bool const stepped = (card.fluxOn ? FluxAndFall(inputs, step) : Pass(d3d.snowCardFallEffect, card.scratch, { { 0, card.state }, { 1, card.cells } }, 1, step, 1))
			&& Pass(d3d.snowCardLipsEffect, card.state, { { 0, card.scratch }, { 1, card.cells }, { 2, card.lips } }, 1, material, 1);

		if (stepped && card.shed && inputs.stepSeconds > 0.0f)
		{
			float const perSecond[4] = { 1.0f / inputs.stepSeconds, inputs.water ? 1.0f : 0.0f, 0.0f, 0.0f };   // y: 1 for water (snowCardShed.psh reads the cells' grounds then)
			card.shedMade = Pass(d3d.snowCardShedEffect, card.shed, { { 0, card.scratch }, { 1, card.lips }, { 2, card.cells } }, 1, perSecond, 1);
		}

		return stepped;
	}

	// THE START: the snow fallen by `seconds` (snowCardSeed.psh), then the last minute's steps taken again (at the level's start, none)
	bool Start(AvPxBuildUpCard const &inputs)
	{
		double const again = inputs.seconds < 60.0 ? inputs.seconds : 60.0;
		int const steps = inputs.stepSeconds > 0.0f ? (int)(again / (double)inputs.stepSeconds) : 0;
		int const taken = steps < kMostStartAgainSteps ? steps : kMostStartAgainSteps;
		double const seedAt = inputs.seconds - (double)taken * (double)inputs.stepSeconds;
		// the flux begins at rest: both pictures written nothing (the start, and again after a lost device)
		if (card.fluxOn)
		{
			float const rest[8] = { inputs.fluxSpread, inputs.fluxDamp, inputs.stepUp, inputs.fluxRoughness, 1.0f, inputs.cellMm, inputs.stepSeconds, inputs.fluxSpeedCap };   // c2.x 1: write nothing (asked before the step's kind: c4 is not read)

			for (int f = 0; f < 2; f++)
			{
				if (!Pass(d3d.snowCardFluxEffect, card.flux[f], { { 0, card.state }, { 1, card.cells }, { 2, card.flux[1 - f] }, { 3, card.next } }, 1, rest, 2))
				{
					return false;
				}
			}

			card.fluxNow = 0;

			// THE SECOND SHEET begins dry and at rest: its water and both its flux pictures written nothing (the flux pass's start writes 0 whatever it is given)
			if (card.sheet1On)
			{
				IDirect3DTexture9 *const dry[4] = { card.state1, card.scratch1, card.flux1[0], card.flux1[1] };

				for (int p = 0; p < 4; p++)
				{
					if (!Pass(d3d.snowCardFluxEffect, dry[p], {}, 1, rest, 2))
					{
						return false;
					}
				}
			}
		}

		// (WATER after a lost device: the card's pictures are gone and nothing was ever read back, so a pool is not put back as it stood. Every cell starts again from the rain
		// fallen by then, a lip's high cell from none, and the pools fill again by the steps taken after)
		float const fallen[4] = { inputs.stepSeconds > 0.0f ? (float)(seedAt * (double)inputs.addedPerStep / (double)inputs.stepSeconds) : 0.0f, inputs.water ? 1.0f : 0.0f, 0.0f, 0.0f };   // y: 1 for water (snowCardSeed.psh)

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

namespace
{
	// THE CARD READY for this level's map: a new device lets go of the old one's pictures; the lost device's hook added once; the formats asked once;
	// a new level's map sent (its pictures, and the snow started again). For the steps and for the little map alike
	bool Ready(LPDIRECT3DDEVICE9 device, AvPxBuildUpCard const &inputs)
	{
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
			return false;
		}

		if (card.inputsVersion != inputs.version || card.cellsX != inputs.cellsX || card.cellsZ != inputs.cellsZ)
		{
			ReleaseAll(card);
			card.cellsX = inputs.cellsX;
			card.cellsZ = inputs.cellsZ;
			// the table of neighbours (none for snow; a flux without it is refused, below); the second sheet's cells and table, when the level has grounds under cover
			// (both, with the first sheet's table, or neither); the doors' cells, when the level has any
			size_t const count = (size_t)card.cellsX * (size_t)card.cellsZ;
			bool const table = inputs.next.size() == inputs.cells.size();
			bool const under = table && inputs.cells1.size() == inputs.cells.size() && inputs.next1.size() == inputs.cells.size();
			bool const doors = under && inputs.doors.size() * 4u == inputs.cells.size();
			// THE MAP'S NUMBERS ARE LOOKED AT BEFORE THE CARD HAS THEM (card_sent_sound.h; a level is hostile input). The build-up's lists are copied, and the copies
			// made sound together: a place with a number that is none, endless or OUTSIDE WHAT THE LEVEL CAN HOLD in ANY of its lists is NO CELL in ALL of them (no
			// ground, no neighbours, no lip, no door), and no other cell's list names it. What the level can hold: a ground between its own lowest and highest
			// corner, a hold within the cap, a table and a lip that name a place of the map, a door the game keeps. ONLY THE COPIES ARE SENT
			AvPxSentLists lists;
			AvPxSentLevel level;
			AvPxSentFound found;

			level.cells = count;
			level.leastY = inputs.leastY;
			level.mostY = inputs.mostY;
			level.water = inputs.water;
			level.mostDoors = AvPxRainDoors::kMost;
			lists.cells.push_back(inputs.cells);
			lists.lips = inputs.lips;

			if (under) { lists.cells.push_back(inputs.cells1); }
			if (table) { lists.next.push_back(inputs.next); }
			if (under) { lists.next.push_back(inputs.next1); }
			if (doors) { lists.doors = inputs.doors; }

			bool const sound = AvPxSent_MakeSound(level, &lists, &found);
			long long laid = 0;

			card.cells = sound ? Send(device, card.cellsX, card.cellsZ, 4, lists.cells[0].data(), kAvPxSentNoCell, &laid) : nullptr;
			card.lips = sound ? Send(device, card.cellsX, card.cellsZ, 4, lists.lips.data(), kAvPxSentNone, &laid) : nullptr;
			card.next = sound && table ? Send(device, card.cellsX, card.cellsZ, 4, lists.next[0].data(), kAvPxSentNone, &laid) : nullptr;
			card.cells1 = sound && under ? Send(device, card.cellsX, card.cellsZ, 4, lists.cells[1].data(), kAvPxSentNoCell, &laid) : nullptr;
			card.next1 = sound && under && card.cells1 ? Send(device, card.cellsX, card.cellsZ, 4, lists.next[1].data(), kAvPxSentNone, &laid) : nullptr;
			// (a card that won't take the doors' picture has no door's fall: the water stays on the face, as before)
			card.doors = (sound && doors && card.next1) ? Send(device, card.cellsX, card.cellsZ, 1, lists.doors.data(), kAvPxSentNothing, &laid) : nullptr;
			card.inputsVersion = inputs.version;

			if (found.numbers > 0 || laid > 0)
			{
				LogString("AvPx snow card: THE MAP'S NUMBERS HELD " + std::to_string(found.numbers) + " THAT ARE NO NUMBER, ENDLESS OR PAST WHAT THE LEVEL CAN HOLD, in " + std::to_string(found.grounds)
					+ " of its grounds: each of those is sent to the card as no cell, and " + std::to_string(found.names) + " names of them in other cells' lists as none ("
					+ std::to_string(laid) + " more texels laid as they were sent), so nothing stands there and nothing is sent there");
			}

			if (!card.cells || !card.lips)
			{
				LogString("AvPx snow card: the card wouldn't take the map's pictures (" + std::to_string(card.cellsX) + " x " + std::to_string(card.cellsZ) + "), so the snow stays on the processor");
				card.able = -1;
				ReleaseAll(card);
				return false;
			}
		}

		return true;
	}
}

IDirect3DTexture9 *AvPxSnowCard_Read()
{
	return (AvPxSnowCard_On() && card.readMade) ? card.read : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_Cells()
{
	return (AvPxSnowCard_On() && card.readMade) ? card.cells : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_ReadUnder()
{
	return (AvPxSnowCard_On() && card.readMade && card.sheet1On && card.read1Made) ? card.read1 : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_CellsUnder()
{
	return (AvPxSnowCard_On() && card.readMade && card.sheet1On && card.read1Made) ? card.cells1 : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_FlowUnder()
{
	return (AvPxSnowCard_On() && card.readMade && card.sheet1On && card.read1Made && card.flow1Made) ? card.flow1 : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_Flow()
{
	return (AvPxSnowCard_On() && card.readMade && card.fluxOn && card.flowMade) ? card.flow : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_Waves(bool *smooth, bool *inVertex)
{
	bool const there = AvPxSnowCard_On() && card.readMade && card.wavesStarted && card.waves[card.wavesNow] != nullptr;

	if (inVertex)
	{
		*inVertex = there && card.wavesInVertex;
	}

	if (smooth)
	{
		*smooth = there && card.wavesSmooth;
	}

	return there ? card.waves[card.wavesNow] : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_Shed()
{
	return (AvPxSnowCard_On() && card.readMade && card.shedMade) ? card.shed : nullptr;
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

	if (!Ready(device, inputs))
	{
		return;
	}

	if (!card.state || !card.scratch || !card.read)
	{
		ReleaseOnCardAlone(card);
		card.readTwo = inputs.water && CanReadFourInVertex(device);
		card.state = MakeTarget(device, card.cellsX, card.cellsZ);
		card.scratch = MakeTarget(device, card.cellsX, card.cellsZ);
		card.read = MakeTarget(device, card.cellsX, card.cellsZ, card.readTwo ? D3DFMT_A32B32G32R32F : D3DFMT_R32F);

		if (inputs.water && !card.toldReadTwo)
		{
			card.toldReadTwo = true;
			LogString(std::string("AvPx card material: the picture the drawing reads ") + (card.readTwo ? "carries a second number a cell (four 32-bit numbers a texel): whether a pool may stand there, or its water runs off (a stair, a spillway): a run is drawn on its steps and as one sloping sheet when deep, not as a slab a cell"
				: "has one number a texel (this card can't draw into a four-number picture and read it in a vertex shader): every cell reads as one where a pool may stand, as before"));
		}

		if (!card.state || !card.scratch || !card.read)
		{
			LogString("AvPx snow card: the card wouldn't make its pictures to draw into, so the snow stays on the processor this frame");
			ReleaseOnCardAlone(card);
			return;
		}

		// the dusty stream's flow: optional, the snow steps the same without it
		if (!card.shedRefused)
		{
			card.shed = d3d.snowCardShedEffect != kNullEffectID ? MakeTarget(device, card.cellsX, card.cellsZ) : nullptr;

			if (!card.shed)
			{
				card.shedRefused = true;
				LogString(std::string("AvPx snow card: ") + (d3d.snowCardShedEffect == kNullEffectID ? "snowCardShed.psh didn't load" : "the card wouldn't make the shed's picture")
					+ ", so there is no dusty stream (the snow builds up the same)");
			}
		}
	}

	// THE WATER'S FLUX (card_material.h): asked by the inputs (water with momentum); made once for the level, the flux pictures A32B32G32R32F as targets. A card that can't, or a shader that didn't load,
	// leaves the water on the pair rule, said once; the log says the memory when they are made
	if (inputs.flux && !card.fluxRefused && (!card.flux[0] || !card.flux[1]))
	{
		bool const can = d3d.snowCardFluxEffect != kNullEffectID && CanDrawFlux(device) && card.next != nullptr;   // (the flux reads its neighbours from the table: none, no flux)

		for (int f = 0; f < 2 && can; f++)
		{
			if (!card.flux[f])
			{
				card.flux[f] = MakeTarget(device, card.cellsX, card.cellsZ, D3DFMT_A32B32G32R32F);
			}
		}

		if (!can || !card.flux[0] || !card.flux[1])
		{
			for (int f = 0; f < 2; f++)
			{
				if (card.flux[f]) { card.flux[f]->Release(); card.flux[f] = nullptr; }
			}

			card.fluxRefused = true;
			LogString(std::string("AvPx card material: the water's flux is refused (") + (d3d.snowCardFluxEffect == kNullEffectID ? "snowCardFlux.psh didn't load" : (!card.next ? "the card has no table of neighbours for it" : !can ? "this card can't draw into a four-number 32-bit picture" : "the card wouldn't make the pictures")) +
			          "), so the water runs the pair rule on the 1000 mm pipes with the lips already pruned (a third behaviour: neither the flux nor the waterpairs control), with no momentum and no running-or-still reading");
		}
		else
		{
			card.started = false;   // the flux begins at rest, with the snow's start
			LogString("AvPx card material: the water's flux is made: 2 pictures of A32B32G32R32F, " + std::to_string(card.cellsX) + " x " + std::to_string(card.cellsZ) + " texels, " +
			          std::to_string((double)card.cellsX * (double)card.cellsZ * 16.0 * 2.0 / 1048576.0) + " MB of the card's memory");
		}
	}

	card.fluxOn = inputs.flux && card.flux[0] && card.flux[1] && card.next;

	// THE SECOND SHEET (water under cover): asked by the inputs (the level has grounds under cover, and the water runs by the flux); its five pictures made once for the
	// level. A card that won't make them leaves the water under the sky as before, said once: the first sheet's table then names neighbours on a sheet that is not
	// there, and its passes take those for none
	if (card.fluxOn && card.cells1 && card.next1 && !card.sheet1Refused && !(card.state1 && card.scratch1 && card.read1 && card.flux1[0] && card.flux1[1]))
	{
		if (!card.state1) { card.state1 = MakeTarget(device, card.cellsX, card.cellsZ); }
		if (!card.scratch1) { card.scratch1 = MakeTarget(device, card.cellsX, card.cellsZ); }
		if (!card.read1) { card.read1 = MakeTarget(device, card.cellsX, card.cellsZ, card.readTwo ? D3DFMT_A32B32G32R32F : D3DFMT_R32F); }

		for (int f = 0; f < 2; f++)
		{
			if (!card.flux1[f])
			{
				card.flux1[f] = MakeTarget(device, card.cellsX, card.cellsZ, D3DFMT_A32B32G32R32F);
			}
		}

		if (!(card.state1 && card.scratch1 && card.read1 && card.flux1[0] && card.flux1[1]))
		{
			if (card.state1) { card.state1->Release(); card.state1 = nullptr; }
			if (card.scratch1) { card.scratch1->Release(); card.scratch1 = nullptr; }
			if (card.read1) { card.read1->Release(); card.read1 = nullptr; }
			for (int f = 0; f < 2; f++) { if (card.flux1[f]) { card.flux1[f]->Release(); card.flux1[f] = nullptr; } }
			card.sheet1Refused = true;
			LogString("AvPx card material: water under cover: the card wouldn't make the second sheet's pictures, so the water stays under the sky (said once)");
		}
		else
		{
			card.started = false;   // the two sheets begin together, with the water's start
			LogString("AvPx card material: water under cover: the second sheet is made: 3 pictures of R32F and 2 of A32B32G32R32F, " + std::to_string(card.cellsX) + " x " + std::to_string(card.cellsZ)
			          + " texels, " + std::to_string((double)card.cellsX * (double)card.cellsZ * (3.0 * 4.0 + 2.0 * 16.0) / 1048576.0) + " MB of the card's memory");
		}
	}

	card.sheet1On = card.fluxOn && card.cells1 && card.next1 && card.state1 && card.scratch1 && card.read1 && card.flux1[0] && card.flux1[1];
	card.read1Made = false;

	// the pairs' pictures for the step with a flow that keeps going, when it is asked: two for each sheet there is. Without them (a card that won't make them, a
	// folder without the pass) the table's step runs, said once
	if (card.fluxOn && inputs.fluxKeeps && !card.keepsRefused)
	{
		int const sheets = card.sheet1On ? 2 : 1;
		bool have = d3d.snowCardPairsEffect != kNullEffectID;

		for (int s = 0; have && s < sheets; s++)
		{
			if (!card.pairs[s]) { card.pairs[s] = MakeTarget(device, card.cellsX, card.cellsZ, D3DFMT_A32B32G32R32F); }
			if (!card.kinds[s]) { card.kinds[s] = MakeTarget(device, card.cellsX, card.cellsZ, D3DFMT_A32B32G32R32F); }
			have = card.pairs[s] && card.kinds[s];
		}

		if (!have)
		{
			for (int s = 0; s < 2; s++) { if (card.pairs[s]) { card.pairs[s]->Release(); card.pairs[s] = nullptr; } if (card.kinds[s]) { card.kinds[s]->Release(); card.kinds[s] = nullptr; } }
			card.keepsRefused = true;
			LogString("AvPx card material: the step with a flow that keeps going was asked, but its pairs' pictures could not be made or its pass is not there: the water keeps the table's step (said once)");
		}
	}

	// the doors' two pictures, with the second sheet and only when the level has doors' cells and the pass loaded; without them an open door's water stays on its face
	if (card.sheet1On && card.doors && d3d.snowCardDoorsEffect != kNullEffectID && !(card.doorAside[0] && card.doorAside[1]))
	{
		for (int f = 0; f < 2; f++)
		{
			if (!card.doorAside[f])
			{
				card.doorAside[f] = MakeTarget(device, card.cellsX, card.cellsZ);
			}
		}

		if (!(card.doorAside[0] && card.doorAside[1]))
		{
			for (int f = 0; f < 2; f++) { if (card.doorAside[f]) { card.doorAside[f]->Release(); card.doorAside[f] = nullptr; } }
		}

		LogString(std::string("AvPx card material: water under cover: the doors' cells are on the card") + ((card.doorAside[0] && card.doorAside[1]) ? ": an open door's water falls to the ground under it"
			: ", but the card wouldn't make the pass's two pictures, so an open door's water stays on its faces"));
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

	// the picture the drawing reads: two rings carried under the cover; and for water with the table of neighbours, in the second ring, the second number
	// (snowCardRead.psh: whether a pool may stand in each cell), from the water as it stands now and the other sheet's
	float const askTheSecond = (card.readTwo && card.fluxOn && card.next) ? 1.0f : 0.0f;
	float const cellsInASheet = card.sheet1On ? (float)card.cellsX * (float)card.cellsZ : 0.0f;
	float const firstRing[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	// (the second sheet's second ring also writes THE GHOSTS, the first sheet's cells across each way in: snowCardRead.psh; only into a picture of four numbers,
	// and only with the first sheet's table and this frame's read of it)
	float const askTheGhosts = (askTheSecond > 0.5f && card.readTwo && card.next) ? 1.0f : 0.0f;
	float const secondRing[8] = { 1.0f, askTheSecond, 0.0f, 0.0f, cellsInASheet, 0.0f, 0.0f, 0.0f }, secondRingUnder[8] = { 1.0f, askTheSecond, askTheGhosts, 0.0f, cellsInASheet, 1.0f, 0.0f, 0.0f };
	done = done && Pass(d3d.snowCardReadEffect, card.scratch, { { 0, card.state }, { 1, card.cells } }, 2, firstRing, 1)
		&& Pass(d3d.snowCardReadEffect, card.read, { { 0, card.scratch }, { 1, card.cells }, { 2, card.state }, { 3, card.next }, { 4, card.sheet1On ? card.state1 : nullptr }, { 5, card.sheet1On ? card.cells1 : nullptr } }, 2, secondRing, 2);
	card.readMade = done;

	// the second sheet's, the same way with its own cells: its water where it has a ground, carried two rings out past its edge (at a bridge's shadow line the ground
	// under the deck is read a little way out into the yard, as the yard's water is read a little way in under the deck)
	if (done && card.sheet1On)
	{
		card.read1Made = Pass(d3d.snowCardReadEffect, card.scratch1, { { 0, card.state1 }, { 1, card.cells1 } }, 2, firstRing, 1)
			&& Pass(d3d.snowCardReadEffect, card.read1, { { 0, card.scratch1 }, { 1, card.cells1 }, { 2, card.state1 }, { 3, card.next1 }, { 4, card.state }, { 5, card.cells }, { 6, card.next }, { 7, card.read } }, 2, secondRingUnder, 2);
	}

	// THE FLOW THE DRAWING READS (snowCardFlow.psh): each sheet's cells' net outflow in the last step, and in the second sheet's picture the GHOSTS' from the
	// first sheet (only with the ghosts written into its read picture this frame, so the two pictures always name the same cells). A card that can't make the
	// pictures, or a folder without the pass: the water is drawn all still, said once
	card.flowMade = card.flow1Made = false;

	if (done && card.fluxOn && !card.flowRefused)
	{
		if (!card.flow) { card.flow = MakeTarget(device, card.cellsX, card.cellsZ, D3DFMT_A32B32G32R32F); }
		if (card.sheet1On && !card.flow1) { card.flow1 = MakeTarget(device, card.cellsX, card.cellsZ, D3DFMT_A32B32G32R32F); }

		if (d3d.snowCardFlowEffect == kNullEffectID || !card.flow || (card.sheet1On && !card.flow1))
		{
			card.flowRefused = true;
			LogString(std::string("AvPx card material: the water's flow is not read by the drawing (") + (d3d.snowCardFlowEffect == kNullEffectID ? "snowCardFlow.psh didn't load" : "the card wouldn't make its picture")
				+ "): the water is drawn all still");
		}
		else
		{
			float const noGhosts[8] = { 0.0f, 0.0f, 0.0f, 0.0f, cellsInASheet, 0.0f, 0.0f, 0.0f }, withGhosts[8] = { askTheGhosts, 0.0f, 0.0f, 0.0f, cellsInASheet, 0.0f, 0.0f, 0.0f };

			card.flowMade = Pass(d3d.snowCardFlowEffect, card.flow, { { 0, card.flux[card.fluxNow] }, { 1, card.cells } }, 1, noGhosts, 2);
			card.flow1Made = card.flowMade && card.sheet1On && card.read1Made
				&& Pass(d3d.snowCardFlowEffect, card.flow1, { { 0, card.flux1[card.fluxNow] }, { 1, card.cells1 }, { 2, card.flux[card.fluxNow] }, { 3, card.cells }, { 4, card.next } }, 1, withGhosts, 2);
		}
	}

	// THE WAVES BODIES MAKE IN THE WATER (snowCardWaves.psh; the processor sends the window, its move, the time and the bodies: AvPxBuildUpCard). Two pictures made
	// once for the window's size; a card that can't, or a pass that didn't load, has no waves, said once. Whole steps of 1/60 s only, at most 4 a frame (a long
	// frame's waves lag; one long step would blow up); the window's move goes into the first step, and is stepped at once even when no time is owed, so the
	// picture is never a frame behind the place the drawing is told
	if (done && inputs.water && inputs.wavesSize > 0 && inputs.wavesSize <= kMostTrailSize && !card.wavesRefused && AvPxBuildUpModules.size() == 1)
	{
		if (!card.waves[0] || !card.waves[1] || card.wavesSize != inputs.wavesSize)
		{
			D3DFORMAT format = D3DFMT_A32B32G32R32F;
			bool const can = d3d.snowCardWavesEffect != kNullEffectID && WavesFormat(device, &format, &card.wavesSmooth, &card.wavesInVertex);

			for (int f = 0; f < 2; f++)
			{
				if (card.waves[f]) { card.waves[f]->Release(); card.waves[f] = nullptr; }
				card.waves[f] = can ? MakeTarget(device, inputs.wavesSize, inputs.wavesSize, format) : nullptr;
			}

			card.wavesSize = inputs.wavesSize;
			card.wavesStarted = false;

			if (!card.waves[0] || !card.waves[1])
			{
				for (int f = 0; f < 2; f++)
				{
					if (card.waves[f]) { card.waves[f]->Release(); card.waves[f] = nullptr; }
				}

				card.wavesRefused = true;
				LogString(std::string("AvPx card material: the waves bodies make in the water are refused (") + (d3d.snowCardWavesEffect == kNullEffectID ? "snowCardWaves.psh didn't load" : (!can ? "this card can't draw into a four-number float picture" : "the card wouldn't make the pictures")) +
				          "), so the water is not moved by who walks in it");
			}
			else
			{
				LogString("AvPx card material: the waves bodies make in the water: 2 pictures of " + std::string(card.wavesSmooth ? "A16B16G16R16F (blended between texels)" : "A32B32G32R32F (read by the nearest texel: rings in steps up close)") + ", " +
				          std::to_string(card.wavesSize) + " x " + std::to_string(card.wavesSize) + " texels of " + std::to_string(kAvPxTrailCell) + " mm round the player; " + "a moving body carries a bump of " + std::to_string((int)inputs.waveMm) + " mm; " + (card.wavesInVertex ? "the ground's corners rise and fall with them" : "a vertex shader can't read that format here, so they show as light only"));
			}
		}

		if (card.waves[0] && card.waves[1])
		{
			AvPxBuildUpModule const &map = AvPxBuildUpModules[0];
			float const side = (float)map.cellSize;
			float numbers[21][4] = {};
			numbers[20][0] = inputs.waveMm >= 0.0f && inputs.waveMm <= (float)kAvPxCardMostWaveMm ? inputs.waveMm : 0.0f;   // c21, the bump a moving body carries, mm (held to its range here too)
			numbers[20][1] = (float)kAvPxCardMostWaveMm;   // and the most a bump or a texel of the wave picture may be, mm: the shader holds both by this one number
			numbers[0][0] = (float)inputs.wavesOriginX;
			numbers[0][1] = (float)inputs.wavesOriginZ;
			numbers[0][2] = (float)kAvPxTrailCell;
			numbers[0][3] = 1.0f / 60.0f;
			numbers[1][0] = (float)map.originX;
			numbers[1][1] = (float)map.originZ;
			numbers[1][2] = card.cellsX > 0 && side > 0.0f ? 1.0f / ((float)card.cellsX * side) : 0.0f;
			numbers[1][3] = card.cellsZ > 0 && side > 0.0f ? 1.0f / ((float)card.cellsZ * side) : 0.0f;
			numbers[2][0] = (float)card.cellsX;
			numbers[2][1] = (float)card.cellsZ;
			numbers[2][2] = card.cellsX > 0 ? 1.0f / (float)card.cellsX : 0.0f;
			numbers[2][3] = card.cellsZ > 0 ? 1.0f / (float)card.cellsZ : 0.0f;
			size_t const bodies = inputs.bodies.size() < (size_t)kAvPxCardMostBodies ? inputs.bodies.size() : (size_t)kAvPxCardMostBodies;

			for (size_t b = 0; b < bodies; b++)
			{
				AvPxBuildUpCardBody const &body = inputs.bodies[b];
				numbers[4 + 2 * b][0] = body.x;
				numbers[4 + 2 * b][1] = body.z;
				numbers[4 + 2 * b][2] = body.y;
				numbers[4 + 2 * b][3] = body.radius;
				numbers[5 + 2 * b][0] = body.vx;
				numbers[5 + 2 * b][1] = body.vz;
			}

			bool wavesDone = true;

			if (!card.wavesStarted)
			{
				numbers[3][2] = 1.0f;   // every texel at rest

				for (int f = 0; f < 2 && wavesDone; f++)
				{
					wavesDone = Pass(d3d.snowCardWavesEffect, card.waves[f], { { 0, card.waves[1 - f] }, { 1, card.state }, { 2, card.cells } }, 1, &numbers[0][0], 21, card.wavesSize, card.wavesSize);
				}

				numbers[3][2] = 0.0f;
				card.wavesStarted = wavesDone;
				card.wavesNow = 0;
				inputs.wavesShiftX = inputs.wavesShiftZ = 0;   // (a picture at rest has nothing to carry over)
			}

			bool const moved = inputs.wavesShiftX != 0 || inputs.wavesShiftZ != 0;
			int steps = (int)(inputs.wavesOwed * 60.0 + 1e-6);
			steps = steps > 4 ? 4 : (steps < 1 && moved ? 1 : steps);
			inputs.wavesOwed = inputs.wavesOwed - (double)steps / 60.0 > 0.0 ? inputs.wavesOwed - (double)steps / 60.0 : 0.0;

			for (int k = 0; k < steps && wavesDone && card.wavesStarted; k++)
			{
				numbers[3][0] = k == 0 ? (float)inputs.wavesShiftX : 0.0f;
				numbers[3][1] = k == 0 ? (float)inputs.wavesShiftZ : 0.0f;
				numbers[3][3] = (float)bodies;
				wavesDone = Pass(d3d.snowCardWavesEffect, card.waves[1 - card.wavesNow], { { 0, card.waves[card.wavesNow] }, { 1, card.state }, { 2, card.cells } }, 1, &numbers[0][0], 21, card.wavesSize, card.wavesSize);

				if (wavesDone)
				{
					card.wavesNow = 1 - card.wavesNow;

					if (k == 0)
					{
						inputs.wavesShiftX = inputs.wavesShiftZ = 0;
					}
				}
			}

			if (!wavesDone)
			{
				card.wavesStarted = false;   // a pass failed: start again at rest next frame
			}
		}
	}

	// THE TRAILS: their two pictures made for the window's size (at most kMostTrailSize a side), cleared at the start, then this frame's
	bool trailDone = false;
	int const trailSize = AvPxTrail.size;

	if (done && trailSize > 0 && trailSize <= kMostTrailSize)
	{
		if (!card.trail[0] || !card.trail[1] || card.trailSize != trailSize)
		{
			if (card.trail[0]) { card.trail[0]->Release(); card.trail[0] = nullptr; }
			if (card.trail[1]) { card.trail[1]->Release(); card.trail[1] = nullptr; }
			card.trail[0] = MakeTarget(device, trailSize, trailSize);
			card.trail[1] = MakeTarget(device, trailSize, trailSize);
			card.trailSize = trailSize;
			card.trailStarted = false;
		}

		if (card.trail[0] && card.trail[1])
		{
			if (!card.trailStarted)
			{
				// every texel no change: the window "moved" farther than it is wide, so nothing comes over
				float const clear[4] = { 0.0f, (float)(2 * trailSize), (float)(2 * trailSize), 0.0f };
				card.trailStarted = Pass(d3d.snowCardTrailEffect, card.trail[0], { { 0, card.trail[1] } }, 1, clear, 1, trailSize, trailSize);
				card.trailNow = 0;
			}

			trailDone = card.trailStarted && TrailFrame(inputs);
		}
	}

	card.trailMade = trailDone;
	PutBack(device, kept);

	if ((++card.frames % 300) == 0 || (card.frames == 1))
	{
		LogString("AvPx snow card: " + std::to_string(card.steps) + " steps taken on the card so far over " + std::to_string(card.frames) + " frames, started again "
			+ std::to_string(card.startsAgain) + " times after a lost device; the trails: " + std::to_string(card.stamps) + " presses drawn, " + std::to_string(card.stampsOff)
			+ " off the window or the map, " + std::to_string(inputs.stampsDropped) + " past a frame's cap" + (done ? "" : "; this frame's passes FAILED")
			+ (trailDone || trailSize <= 0 ? "" : "; the trails' passes FAILED"));

		// a run made with the probe's place (-dev -rendersnowprobe=x,z; a hidden run types no console command) measures the water's flow there at the same beat
		if (card.frames > 1 && inputs.water && card.fluxOn && AvPxSnowProbe().set)
		{
			AvPxSnowCard_TellWaterFlow(true, (double)AvPxSnowProbe().x, (double)AvPxSnowProbe().z);
		}
	}
}

// THE DEVELOPER'S MEASURE (avpx_data.h; water_flow_tell.h has the sums and says what they are for). The one place the card's pictures are downloaded
bool AvPxSnowCard_TellWaterFlow(bool atAPlace, double atX, double atZ)
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	AvPxBuildUpCard const &inputs = AvPxBuildUpCardInputs;

	if (!AvPxSnowCard_On() || !device || !inputs.made || !inputs.water || !card.fluxOn || !card.started || !card.state || !card.flux[card.fluxNow] || AvPxBuildUpModules.size() != 1)
	{
		LogString("AvPx water flow: nothing to measure: no water with a flux on the card this level, or it has not started");
		return false;
	}

	bool const two = card.sheet1On && card.state1 && card.flux1[card.fluxNow] && !inputs.cells1.empty();
	std::vector<float> water0, flux0, water1, flux1;
	std::vector<float> const none;

	if (!ReadBack(device, card.state, card.cellsX, card.cellsZ, 1, &water0) || !ReadBack(device, card.flux[card.fluxNow], card.cellsX, card.cellsZ, 4, &flux0)
		|| (two && (!ReadBack(device, card.state1, card.cellsX, card.cellsZ, 1, &water1) || !ReadBack(device, card.flux1[card.fluxNow], card.cellsX, card.cellsZ, 4, &flux1))))
	{
		LogString("AvPx water flow: the card did not give its water back (a picture of another size or format, or the copy refused): nothing measured");
		return false;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	double const cellMm = (double)inputs.cellMm, stepSeconds = (double)inputs.stepSeconds;
	AvPxFlowTotals totals;
	AvPxFlowStep step;

	step.share = inputs.fluxKeeps ? 0.0 : (double)inputs.fluxSpread;   // (the step with a flow that keeps going has no share of the drop: that count is left out, and said)
	step.roughness = (double)inputs.fluxRoughness;
	step.speedCapMms = (double)inputs.fluxSpeedCap;
	step.pipeLimitMm = (double)inputs.stepUp;

	if (!AvPxFlow_Measure(card.cellsX, card.cellsZ, cellMm, stepSeconds, (double)inputs.addedPerStep, (double)inputs.backKeeps, step, inputs.cells, two ? inputs.cells1 : none, inputs.next, two ? inputs.next1 : none,
		water0, flux0, water1, flux1, &totals))
	{
		LogString("AvPx water flow: the card's pictures and the level's map are not one size: nothing measured");
		return false;
	}

	LogString("AvPx water flow: measured after " + std::to_string(card.steps) + " steps of " + AvPxFlow_Number(stepSeconds, 4) + " s (the developer's measure: the card's water and flux copied off it once)"
		+ (inputs.fluxKeeps ? "; the step is the one with a flow that keeps going (-rendercardstep=inertial), so no pair is held by a share of its drop and that count is not taken" : ""));

	for (std::string const &line : AvPxFlow_Lines(totals, card.cellsX, cellMm, (double)m.originX, (double)m.originZ))
	{
		LogString(line);
	}

	if (atAPlace)
	{
		double const inX = (atX - (double)m.originX) / cellMm, inZ = (atZ - (double)m.originZ) / cellMm;

		if (!(inX >= 0.0) || !(inZ >= 0.0) || !(inX < (double)card.cellsX) || !(inZ < (double)card.cellsZ))
		{
			LogString("AvPx water flow: the place asked about is off the map");
		}
		else
		{
			LogString("AvPx water flow: at " + AvPxFlow_Number(atX, 0) + " " + AvPxFlow_Number(atZ, 0) + " (x, z):");

			for (std::string const &line : AvPxFlow_PlaceLines((int)inX, (int)inZ, card.cellsX, card.cellsZ, cellMm, stepSeconds, inputs.cells, two ? inputs.cells1 : none, water0, flux0, water1, flux1))
			{
				LogString(line);
			}

			// and the pictures the drawing reads there, when they hold four numbers a cell (the second number and the ghost's mark: snowCardRead.psh)
			std::vector<float> read0, read1;

			if (card.readTwo && card.readMade && ReadBack(device, card.read, card.cellsX, card.cellsZ, 4, &read0)
				&& (!two || (card.read1Made && ReadBack(device, card.read1, card.cellsX, card.cellsZ, 4, &read1))))
			{
				for (std::string const &line : AvPxFlow_ReadLines((int)inX, (int)inZ, card.cellsX, card.cellsZ, read0, two ? read1 : none))
				{
					LogString(line);
				}
			}
			else
			{
				LogString("AvPx water flow: what the drawing reads is not told: its pictures hold one number a cell on this card, or were not made this frame");
			}
		}
	}

	return true;
}

IDirect3DTexture9 *AvPxSnowCard_Trail()
{
	return (AvPxSnowCard_On() && card.trailMade) ? card.trail[card.trailNow] : nullptr;
}

// THE LITTLE MAP, after the snow and the drips are drawn (d3d_render.cpp; -dev -rendersnowmap, or with -rendersnowcard): the level's snow from above in
// the screen's top-left corner, the player a yellow dot, the trails' window under it. With the card on, the card's snow, checked against the
// processor's (sent as data; with what is still in the air over the lips counted as landed, as the card lands it at once): red where the card has more,
// blue where less (snowCardCheck.psh). Without the card, the processor's snow
void AvPxSnowCard_DrawCheck()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	AvPxBuildUpCard const &inputs = AvPxBuildUpCardInputs;

	bool const waterView = inputs.water;   // WATER: the card's depth by intensity, no twin to check against (card_material.h)

	if (!AvPxSnowMap_On() || !device || AvPxBuildUpModules.size() != 1 || !inputs.made || inputs.cellsX < 1 || inputs.cellsZ < 1
		|| inputs.cells.size() != (size_t)inputs.cellsX * (size_t)inputs.cellsZ * 4u || inputs.lips.size() != inputs.cells.size() || !Ready(device, inputs))
	{
		return;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)card.cellsX * (size_t)card.cellsZ;
	bool const withCard = AvPxSnowCard_On() && card.readMade;
	static long long mapFrames = 0;
	mapFrames++;

	if (m.cellsX != card.cellsX || m.cellsZ != card.cellsZ || (!waterView && m.snow.size() != cells) || (waterView && !withCard))
	{
		return;
	}

	// the processor's snow, sent when it moved and every 4 frames (what is in the air moves each step), with what is in the air counted as landed (none for water: nothing to check against)
	if (!waterView && (!card.twin || card.twinVersion != m.version || (mapFrames % 4) == 0))
	{
		std::vector<float> snow(cells), inTheAir;
		AvPxBuildUp_SnowInTheAir(&inTheAir);
		bool const air = inTheAir.size() == cells;
		long long falling = 0;
		float most = 0.0f;
		double all = 0.0;

		for (size_t c = 0; c < cells; c++)
		{
			float const up = air ? inTheAir[c] : 0.0f;
			snow[c] = (float)m.snow[c] + up;
			falling += up > 0.5f ? 1 : 0;
			most = up > most ? up : most;
			all += up;
		}

		if ((mapFrames % 300) == 4)
		{
			LogString("AvPx snow map: snow in the air over the lips now: " + std::to_string(falling) + " cells with more than 0.5 mm still falling onto them, the most "
				+ std::to_string(most) + " mm, " + std::to_string(all) + " mm in all (counted as landed in the check: the card lands it at once)");
		}

		if (card.twin)
		{
			card.twin->Release();
		}

		long long laid = 0;

		card.twin = Send(device, card.cellsX, card.cellsZ, 1, snow.data(), kAvPxSentNothing, &laid);
		card.twinVersion = m.version;

		if (laid > 0 && card.noneToldFor != inputs.version)
		{
			LogString("AvPx snow card: the processor's snow, sent for the check, held " + std::to_string(laid) + " cells that are no number, endless or past any real one: each is sent as no snow (said once a level)");
			card.noneToldFor = inputs.version;
		}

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

	// THE WATER'S FLOW VIEW (card_material.h): the little map three times as large a cell, as far as the screen holds it (a corner's 16 pixels and as much again to spare)
	if (waterView && AvPxCardView_Flow())
	{
		float larger = scale * 3.0f;
		float const fits = std::min(((float)screen.Width - 32.0f) / (float)card.cellsX, ((float)screen.Height - 32.0f) / (float)card.cellsZ);

		larger = larger > fits ? (float)(int)fits : larger;
		scale = larger > scale ? larger : scale;
	}
	float const width = scale * (float)card.cellsX, height = scale * (float)card.cellsZ;
	RECT const part = { 16, 16, 16 + (LONG)width, 16 + (LONG)height };
	float const size[4] = { (float)card.cellsX, (float)card.cellsZ, 1.0f / (float)card.cellsX, 1.0f / (float)card.cellsZ };
	float const corner[4] = { 16.0f, 16.0f, width, height };
	float const check[4] = { (float)kAvPxBuildUpShownStep + 2.0f, 0.0f, waterView ? 1.0f : 0.0f, inputs.capMm };
	// the player's place (the eye's), in cells: a yellow dot on the map
	float const you[4] = { Global_VDB_Ptr ? (float)(((double)Global_VDB_Ptr->VDB_World.vx - m.originX) / (double)m.cellSize) : -1000.0f,
		Global_VDB_Ptr ? (float)(((double)Global_VDB_Ptr->VDB_World.vz - m.originZ) / (double)m.cellSize) : -1000.0f, 1.5f, Global_VDB_Ptr ? 1.0f : 0.0f };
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
	seam.ScreenConstants(6, you, 1);
	seam.ScreenPicture(0, withCard ? card.state : card.twin);   // without the card, the processor's against itself: grey, never red or blue
	seam.ScreenPicture(1, waterView ? card.state : card.twin);
	seam.ScreenPicture(2, card.cells);
	seam.ScreenRectangle();
	seam.ScreenStopReading(3);

	// THE WATER UNDER COVER, beside it: the second sheet's water the same way (its depth by intensity, on its own cells), so the water under a bridge or in a room
	// can be seen from above, where the first map shows the deck's or the roof's
	if (waterView && card.sheet1On && card.read1Made && 16.0f + width + 8.0f + width <= (float)screen.Width)
	{
		RECT const underPart = { 16 + (LONG)width + 8, 16, 16 + (LONG)width + 8 + (LONG)width, 16 + (LONG)height };
		float const underCorner[4] = { 16.0f + width + 8.0f, 16.0f, width, height };
		seam.ScreenScissorPart(underPart);
		seam.ScreenConstants(4, underCorner, 1);
		seam.ScreenPicture(0, card.state1);
		seam.ScreenPicture(1, card.state1);
		seam.ScreenPicture(2, card.cells1);
		seam.ScreenRectangle();
		seam.ScreenStopReading(3);
	}

	// THE TRAILS' VIEW, under it: the trails' window (the player near its middle), the card's prints against the processor's (its trail sent as
	// data when it moved: its values less their offset), red where the card's is higher by past 4 mm and blue where lower (the processor presses by its
	// own snow, rounded to 4 mm for its readers)
	int const trailSize = AvPxTrail.size;

	if (!waterView && card.trailMade && trailSize == card.trailSize && AvPxTrail.top.size() == (size_t)trailSize * (size_t)trailSize)
	{
		if (!card.trailTwin || card.trailTwinVersion != AvPxTrail.version)
		{
			std::vector<float> change(AvPxTrail.top.size());

			for (size_t t = 0; t < change.size(); t++)
			{
				change[t] = (float)AvPxTrail.top[t] - (float)kAvPxTrailNoChange;
			}

			if (card.trailTwin)
			{
				card.trailTwin->Release();
			}

			long long laid = 0;

			card.trailTwin = Send(device, trailSize, trailSize, 1, change.data(), kAvPxSentNothing, &laid);
			card.trailTwinVersion = AvPxTrail.version;

			if (laid > 0 && card.noneToldFor != inputs.version)
			{
				LogString("AvPx snow card: the processor's trail, sent for the check, held " + std::to_string(laid) + " cells that are no number, endless or past any real one: each is sent as no change (said once a level)");
				card.noneToldFor = inputs.version;
			}
		}

		float const side = std::min(256.0f, (float)screen.Height / 3.0f);
		float const top = 16.0f + height + 8.0f;

		if (card.trailTwin && top + side < (float)screen.Height)
		{
			RECT const trailPart = { 16, (LONG)top, 16 + (LONG)side, (LONG)(top + side) };
			float const trailSizes[4] = { (float)trailSize, (float)trailSize, 1.0f / (float)trailSize, 1.0f / (float)trailSize };
			float const trailCorner[4] = { 16.0f, top, side, side };
			float const trailCheck[4] = { 4.0f, 1.0f, 0.0f, 0.0f };
			seam.ScreenScissorPart(trailPart);
			seam.ScreenConstants(0, trailSizes, 1);
			seam.ScreenConstants(4, trailCorner, 1);
			seam.ScreenConstants(5, trailCheck, 1);
			float const noDot[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			seam.ScreenConstants(6, noDot, 1);
			seam.ScreenPicture(0, card.trail[card.trailNow]);
			seam.ScreenPicture(1, card.trailTwin);
			seam.ScreenPicture(2, card.cells);
			seam.ScreenRectangle();
			seam.ScreenStopReading(3);
		}
	}

	// the water's little map, said once: where it is on the screen and which world it shows, so a cell's pixel can be found (pixel = the rectangle's left + (x - origin x) / cell x scale)
	static bool toldWaterMap = false;

	if (waterView && !toldWaterMap)
	{
		toldWaterMap = true;
		LogString("AvPx card material: the water's little map (from above, (255, 160, a blue by the depth) where the card has 0.1 mm or more, the yellow dot is the player): the screen's rectangle x " + std::to_string(part.left) + " to " +
		          std::to_string(part.right) + ", y " + std::to_string(part.top) + " to " + std::to_string(part.bottom) + " (" + std::to_string(scale) + " pixels a cell); the world box: origin " + std::to_string(m.originX) + ", " +
		          std::to_string(m.originZ) + ", a cell " + std::to_string(m.cellSize) + " mm, " + std::to_string(card.cellsX) + " cells across (x) and " + std::to_string(card.cellsZ) + " along (z); x grows to the right, z down the picture");
	}

	seam.ScreenScissorOn(false);
	PutBack(device, kept);
}

#endif   // USE_D3D9
