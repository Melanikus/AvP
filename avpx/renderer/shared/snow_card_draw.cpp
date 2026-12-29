// snow_card_draw.cpp: THE SNOW'S BUILD-UP ON THE CARD. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// THE CARD DOES THE WORK: the vertex shader stays a vertex shader, the steps run on the card, and the game only sends it data and never reads
// anything back. The processor's steps of the snow (avpx_weather_buildup.cpp StepNow: it falls, it spreads, it falls off the lips) are taken again here on
// the card, as passes over pictures a texel a cell of the build-up's one map (snowCard.fxh says how they are laid out):
//   SENT ONCE A LEVEL (AvPxBuildUpCard, made by the build-up): each cell's open, share, hold and ground (cells), and the lips' table (lips).
//   (For WATER BY THE FLUX a step is more passes than the two below: what each cell knows of its pairs, twice (snowCardPairs.psh), the flux
//   (snowCardFlux.psh), the fall that adds up what was sent (snowCardFall.psh), the water sources and drains on a level that has any (snowCardTaps.psh;
//   water_taps.h), the open doors (snowCardDoors.psh), the lips and the shed (FluxAndFall,
//   OneStep); after the steps the read, the flow the drawing reads (snowCardFlow.psh) and the bodies' waves (snowCardWaves.psh). The sent pictures are then
//   the table of neighbours, its landings and widths, the doors' cells and the ghosts' sources too. READ FIRST: AvPxSnowCard_Step, then Ready and OneStep.)
//   EACH FRAME: only how many steps to take (the build-up counts them by the same clock as its own). For each step, two passes: the fall and the spread
//   (snowCardFall.psh) from state into scratch, then the lips (snowCardLips.psh) from scratch back into state. Then the picture the drawing reads, the
//   snow carried two cells under the cover, in two passes (snowCardRead.psh) through scratch into read.
//   NEVER READ BACK by the game: its drawing and its steps lock no picture the card wrote. THE ONE DOWNLOAD is the developer's measure (AvPxSnowCard_TellWaterFlow,
//   at the end of this file): asked for by hand under -dev, it copies the water and its flux off the card once to add them up for the log, and gives nothing back to
//   the game. A read-back for a developer's measure is allowed (2026-12-23); nothing a player runs reads back.
// EVERY PICTURE OF THE MAP IS TALL (water_tall.h; snowCard.fxh): the water lies on sheets (the ground under the sky, the ground under a cover), and each
// picture, sent or on the card alone, holds every sheet, one under the other with an empty row between. Every pass is ONE draw over it. The game's lists stay
// a list a sheet; they are laid into the tall pictures here as they are sent, and the places their tables name become the card's names for them (a texel).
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
#include "frame_timing.h"       // the card's passes are marked in the frame's clock
#include "snow_card_draw.h"
#include "snow_tint.h"        // the probe's place (-dev -rendersnowprobe=x,z): a run made with it measures the water's flow there
#include "water_flow_tell.h"  // the measure itself: the card's water and flux added up, against a weir
#include "water_tall.h"       // the tall picture: where each sheet lies in it, and a place's name on the card
#include "water_taps.h"       // the water sources and drains: whether the level's picture holds any (AvPxWaterTaps::Any)
#include "card_movers.h"      // how the movers' feet go to the card, a batch of them a draw
#include "water_movers_list.h" // the movers' feet this frame, at the places the game has them now (AvPxMovers_Feet)
#include "real_numbers.h"     // IsRealNumberFrom, by the bits (the game is built with /fp:fast): the waves read back by the probe
#include "shadow_shoot_sums.h" // Shoot_HalfFloat: a 16-bit float of a picture read back widened (its rows in tests/shadow_shoot_test.cpp)
#include "water_under_cover.h" // the ghosts' sources: which cell each cell with no floor on its sheet is the copy of
#include "flood_snow_view.h"  // kFloodSnowMostCellsAside
#include "module.h"   // what kshape.h needs first
#include "kshape.h"   // the view (Global_VDB_Ptr): the player's place on the little map
#include "fluid_minimap.h"   // the little map's grid: every sheet of the water as a panel of its own, its number written on it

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
	uint32_t const kTallRegister = 60;       // where every pass finds the tall picture's own numbers (snowCard.fxh Tall: past the doors' 32 registers)

	// (the tall picture's sums are made for maps to this size: a larger map than they fit would have no pictures at all)
	static_assert(kFloodSnowMostCellsAside <= kAvPxTallMostCellsAside, "the build-up makes no map larger than the tall picture lays out");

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
		                                      // the second number, whether a pool may stand in the cell (snowCardRead.psh)
		bool readTwo = false;                 // read holds the second number
		bool toldReadTwo = false;
		IDirect3DTexture9 *flux = nullptr;    // the water's flux (A32B32G32R32F, on the card alone): what each cell sent toward its four sides in the last step (snowCardFlux.psh).
		                                      // ONE picture: a step first writes what each cell knows of its pairs from it (pairs, kinds, below), and then writes the new sends over it
		bool fluxOn = false;                  // the water's flux is stepped this level (the inputs ask for it and its pictures are made)
		bool fluxRefused = false;             // the card wouldn't make them (said once): the water keeps the pair rule
		IDirect3DTexture9 *waves[2] = { nullptr, nullptr };   // the waves bodies make in the water (snowCardWaves.psh; on the card alone): the one holding the last step's and the one a step writes
		int wavesNow = 0;                     // which of the two holds the last step's
		int wavesSize = 0;                    // their texels a side
		bool wavesStarted = false;            // both were written at rest, and stepped since
		bool wavesRefused = false;            // the card wouldn't make them, or the pass didn't load (said once): no waves
		bool wavesSmooth = false;             // the card blends their format between texels (else the drawing reads them by the nearest: rings in 6 cm steps up close)
		bool wavesInVertex = false;           // a vertex shader can read their format (the ground's corners then rise and fall with them; else only its light)
		int wavesSheetStepped = 0;            // the sheet the waves were made on at the last step TAKEN (snowCardWaves.psh Sheet.y): the drawing lays them on its water
		int wavesSheetChanges = 0;            // how many times they moved to another sheet (said for the first few)
		IDirect3DTexture9 *shed = nullptr;    // the snow shed over each lip's edge in the last step, mm a second: the dusty stream's flow (R32F, on the card alone; snowCardShed.psh)
		bool shedMade = false;                // shed holds a step's flow (none before the first step after a start)
		bool shedRefused = false;             // the card wouldn't make it, or the pass didn't load: no stream (said once)
		// THE CELLS: open, share, hold, ground (A32B32G32R32F). cellsLevel is the level's own, sent (it owns the picture). cells is the one every pass and the
		// one surface read: the level's, or on a frame the movers' tops were drawn THE GROUND NOW (cellsNow, on the card alone: each place's ground raised to the
		// mover's top over it; snowCardCellsNow.psh). It is set back to the level's at the start of every frame (AvPxSnowCard_Step)
		IDirect3DTexture9 *cells = nullptr;
		IDirect3DTexture9 *cellsLevel = nullptr;
		IDirect3DTexture9 *cellsNow = nullptr;
		bool cellsNowSaid = false;            // the log has said why the movers' tops raise no ground (once)
		IDirect3DTexture9 *lips = nullptr;    // sent: the lips' table (A32B32G32R32F)
		IDirect3DTexture9 *next = nullptr;    // sent, for the water's flux alone: the table of neighbours (A32B32G32R32F; AvPxBuildUpCard next), else none
		IDirect3DTexture9 *landings = nullptr; // sent with it: each cell's LANDINGS (snowCardFall.psh: the cells whose water falls here by a fall of its own, and the
		                                      // side each sends on). No level's table has such a fall yet: every cell's is "none"
		// THE SHEETS (water under cover: water_under_cover.h; water_tall.h THE TALL PICTURE). Every picture here that holds the map, sent or on the card alone, is
		// TALL: it holds every sheet, the ground under the sky first and the ground under a deck or a roof after it, with an empty row between. One sheet for
		// snow, for water on a level with no cover, and where the card won't make the taller pictures for this level's map (said once a level: the water then
		// stays under the sky)
		int sheets = 1;                       // the sheets the pictures made now hold
		unsigned sheetsRefusedFor = 0;        // the build-up's version (a level's map) the card wouldn't make more than one sheet's pictures for (0: none)
		// THE DOORS' CELLS (snowCardDoors.psh): sent, one number a cell (AvPxBuildUpCard doors), when the level has any; and a picture on the card alone that the
		// pass writes into, then changed places with the fallen water (like for like: R32F, the tall picture's size)
		IDirect3DTexture9 *doors = nullptr;
		// THE GHOSTS' SOURCES (snowCardRead.psh, snowCardFlow.psh): sent, one number a cell: the name of the cell it is the copy of, or none
		IDirect3DTexture9 *ghosts = nullptr;
		IDirect3DTexture9 *doorAside = nullptr;
		// THE WATER SOURCES AND DRAINS (snowCardTaps.psh; water_taps.h): sent, four numbers a cell (AvPxBuildUpCard taps), only when the level has a source or a drain; and a
		// picture on the card alone that the pass writes into, then changed places with the fallen water (like for like: R32F, the tall picture's size)
		IDirect3DTexture9 *taps = nullptr;
		IDirect3DTexture9 *tapAside = nullptr;
		bool tapsSaidOff = false;             // the log has said why the taps do nothing on this card (said once)
		// THE WATER'S STEP KEEPS EACH PAIR'S FLOW (water_step.h): before each step a small pass writes what each cell knows of its four pairs
		// (snowCardPairs.psh): their flows of the last step, and their kinds (each kind's number is the water standing at the pair, over 0 for a wet pair
		// and under 0 for a fall: the step takes a pair's speed from it), a picture each (A32B32G32R32F, on the card alone). Made with the flux's picture
		IDirect3DTexture9 *pairs = nullptr, *kinds = nullptr;
		// THE WAYS' WIDTHS (sent with the table, four numbers a cell as it is: the share of its side each way has): the step sends through them (snowCardFlux.psh)
		IDirect3DTexture9 *widths = nullptr;
		// THE MOVERS' SLICE (water_movers.h says what it is, card_movers.h how the feet go to the card), on the card alone, made on the first frame a mover's foot is
		// sent and only then: a level with no mover makes none. For the side toward +x and the side toward +z, two pictures each (A32B32G32R32F, a texel a place,
		// the four lines' shares): each batch of feet draws from the one its batch before drew into the other, so the larger share is kept with no blending of
		// floating pictures asked of the card. And THIS FRAME'S WIDTHS: the table's, each side's times 1 less the movers' share of it (snowCardWidths.psh), which
		// the flux reads in place of the table's on a frame the movers were drawn
		// THE MOVERS' TOP (card_movers.h, snowCardMoverTop.psh), on the card alone, made on the first frame a mover's ground quad is sent and only then: for each
		// place (a sheet's cell), the highest mover face over its cell in its own room, as world y (R32F, the tall grid: every sheet has its own); two pictures,
		// each batch of quads drawn from the one its batch before drew into the other. The water's ground is raised to it (snowCardCellsNow.psh)
		IDirect3DTexture9 *moversTop[2] = {};
		int moversTopNow = 0;
		IDirect3DTexture9 *moversTopDrawn = nullptr;   // this frame's top, or null when it was not drawn
		bool moversTopSaidOff = false, moversTopSaidMade = false, moversTopSaidFailed = false;   // (each once)
		IDirect3DTexture9 *moversX[2] = {}, *moversZ[2] = {};
		int moversXNow = 0, moversZNow = 0;   // which of each side's two holds its slice now
		IDirect3DTexture9 *moverWidths = nullptr;
		// A WAY THAT NARROWS WHILE THE WATER RUNS (water_step.h): the step reads its kept flow over the widths the LAST step sent through, so those are kept
		// whole: a second picture of this frame's widths (the widths pass draws into whichever of the two the last step did not read), and which picture the
		// last step read (the table's or one of the two; none after a start: then this step's)
		IDirect3DTexture9 *moverWidthsOther = nullptr;
		IDirect3DTexture9 *widthsSent = nullptr;
		bool moversDrawn = false;             // the slice and the widths were drawn this frame: the flux reads moverWidths
		bool moversSaidOff = false, moversSaidMade = false, moversSaidFailed = false;   // the log has said why the movers hold no water, that they do, or that a draw failed (each once)
		// THE FLOW THE DRAWING READS (snowCardFlow.psh), on the card alone, made each frame after the steps from the flux of the last step: each cell's net
		// outflow along x and z, and a GHOST's cell holds the first sheet's (the join: snowPools.fxh)
		IDirect3DTexture9 *flow = nullptr;
		bool flowMade = false;                // it holds this frame's
		bool flowRefused = false;             // the pass or its picture is not there (said once): the water is drawn all still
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
		if (c.cellsNow) { c.cellsNow->Release(); c.cellsNow = nullptr; }
		c.cells = c.cellsLevel;   // (the ground now is gone with the card's own pictures: the level's ground until it is drawn again)
		if (c.state) { c.state->Release(); c.state = nullptr; }
		if (c.scratch) { c.scratch->Release(); c.scratch = nullptr; }
		if (c.read) { c.read->Release(); c.read = nullptr; }
		if (c.shed) { c.shed->Release(); c.shed = nullptr; }
		if (c.flux) { c.flux->Release(); c.flux = nullptr; }
		c.fluxOn = false;
		if (c.pairs) { c.pairs->Release(); c.pairs = nullptr; }
		if (c.kinds) { c.kinds->Release(); c.kinds = nullptr; }
		if (c.doorAside) { c.doorAside->Release(); c.doorAside = nullptr; }
		if (c.tapAside) { c.tapAside->Release(); c.tapAside = nullptr; }
		if (c.flow) { c.flow->Release(); c.flow = nullptr; }
		c.flowMade = false;
		for (int f = 0; f < 2; f++) { if (c.moversX[f]) { c.moversX[f]->Release(); c.moversX[f] = nullptr; } if (c.moversZ[f]) { c.moversZ[f]->Release(); c.moversZ[f] = nullptr; } }
		if (c.moverWidths) { c.moverWidths->Release(); c.moverWidths = nullptr; }
		for (int f = 0; f < 2; f++) { if (c.moversTop[f]) { c.moversTop[f]->Release(); c.moversTop[f] = nullptr; } }
		c.moversTopNow = 0;
		c.moversTopDrawn = nullptr;
		if (c.moverWidthsOther) { c.moverWidthsOther->Release(); c.moverWidthsOther = nullptr; }
		c.widthsSent = nullptr;   // (the flux begins at rest after this: nothing is kept to read over them)
		c.moversXNow = c.moversZNow = 0;
		c.moversDrawn = false;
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

		if (c.cellsLevel) { c.cellsLevel->Release(); c.cellsLevel = nullptr; }
		c.cells = nullptr;
		if (c.lips) { c.lips->Release(); c.lips = nullptr; }
		if (c.next) { c.next->Release(); c.next = nullptr; }
		if (c.widths) { c.widths->Release(); c.widths = nullptr; }
		if (c.landings) { c.landings->Release(); c.landings = nullptr; }
		if (c.taps) { c.taps->Release(); c.taps = nullptr; }
		if (c.doors) { c.doors->Release(); c.doors = nullptr; }
		if (c.ghosts) { c.ghosts->Release(); c.ghosts = nullptr; }
		if (c.twin) { c.twin->Release(); c.twin = nullptr; }
		if (c.trailTwin) { c.trailTwin->Release(); c.trailTwin = nullptr; }
		c.inputsVersion = 0;
		c.twinVersion = 0xFFFFFFFFu;
		c.trailTwinVersion = 0xFFFFFFFFu;
		c.cellsX = c.cellsZ = 0;
		c.sheets = 1;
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
	// (four numbers a texel of 16-bit floats, the waves' picture where the card blends it, WavesFormat, are read the same way, each widened: Shoot_HalfFloat; a
	// number whose size bits are all set, endless or no number, is given as -1e30, which no measure takes for a real one)
	bool ReadBack(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *from, int x, int z, int numbers, std::vector<float> *into)
	{
		D3DSURFACE_DESC is;

		into->clear();

		if (!device || !from || x < 1 || z < 1 || (numbers != 1 && numbers != 4) || FAILED(from->GetLevelDesc(0, &is)) || is.Width != (UINT)x || is.Height != (UINT)z)
		{
			return false;
		}

		bool const halves = numbers == 4 && is.Format == D3DFMT_A16B16G16R16F;
		D3DFORMAT const format = halves ? D3DFMT_A16B16G16R16F : (numbers == 4 ? D3DFMT_A32B32G32R32F : D3DFMT_R32F);

		if (is.Format != format)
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
				size_t const values = (size_t)x * (size_t)numbers;
				size_t const row = values * (halves ? sizeof(unsigned short) : sizeof(float));

				// (a row shorter than the picture's is no picture of ours: nothing is copied past what the card says it gave)
				if (locked.pBits && locked.Pitch > 0 && (size_t)locked.Pitch >= row)
				{
					into->resize(values * (size_t)z);

					for (int r = 0; r < z; r++)
					{
						const uint8_t *const line = (const uint8_t *)locked.pBits + (size_t)r * (size_t)locked.Pitch;

						if (!halves)
						{
							memcpy(into->data() + (size_t)r * values, line, row);
							continue;
						}

						unsigned short const *const half = (unsigned short const *)line;

						for (size_t i = 0; i < values; i++)
						{
							(*into)[(size_t)r * values + i] = ((half[i] >> 10) & 31) == 31 ? -1.0e30f : Shoot_HalfFloat(half[i]);
						}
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

	void TellWaves(LPDIRECT3DDEVICE9 device);   // (the waves counted: made below, beside the probe's tell)

	// THE ROWS OF EVERY PICTURE OF THE MAP: all the sheets', and an empty row between two (water_tall.h). With one sheet, the map's cells along z
	int TallRows()
	{
		return AvPxTall_Rows(card.cellsZ, card.sheets);
	}

	// A PICTURE OF THE MAP SENT, TALL (water_tall.h): each sheet's list laid at its own rows (a sheet given no list keeps the filler), an empty row's cells
	// the filler. names: which of a cell's numbers are places' numbers (bit k: the k-th): those are sent as the card's names for the places (their texels).
	// THE NUMBERS ARE LOOKED AT HERE ONCE MORE (card_sent_sound.h; the map's lists come sound from Ready): a cell holding a number that may not be sent gets
	// noCell, this picture's numbers for a cell that is not there, BEFORE the places are named, so no name is worked out from such a number. laid is added the
	// texels that were. nullptr when a list is not the map's size, the map does not fit, or the card won't take the picture
	// (namesMayBeFalls: the table of neighbours, where a number under -1 is a fall of its own and keeps its mark on the name: water_tall.h)
	IDirect3DTexture9 *SendTall(LPDIRECT3DDEVICE9 device, std::vector<std::vector<float> const *> const &lists, size_t numbersACell, std::vector<float> const &filler, unsigned names,
		const float *noCell, long long &laid, bool namesMayBeFalls = false)
	{
		std::vector<float> tall;
		int sheet = 0;

		if (!noCell || numbersACell != filler.size() || !AvPxTall_Start(card.cellsX, card.cellsZ, card.sheets, filler, &tall))
		{
			return nullptr;
		}

		for (std::vector<float> const *list : lists)
		{
			if (list && sheet < card.sheets && !AvPxTall_Lay(*list, card.cellsX, card.cellsZ, card.sheets, sheet, numbersACell, &tall))
			{
				return nullptr;
			}

			sheet++;
		}

		laid += AvPxSent_LayNoCell(tall.data(), tall.size() / numbersACell, (int)numbersACell, noCell, nullptr);

		if (names != 0u && !AvPxTall_NameThePlaces(card.cellsX, card.cellsZ, card.sheets, numbersACell, names, &tall, namesMayBeFalls))
		{
			return nullptr;
		}

		return Send(device, card.cellsX, TallRows(), (int)numbersACell, tall.data(), noCell, &laid);
	}

	// THE MOST ROWS THIS CARD MAKES A PICTURE (0: it would not say), held lower by the developer's word when asked (card_material.h AvPxCardMaterial_MostRowsOf)
	int MostRows(LPDIRECT3DDEVICE9 device)
	{
		D3DCAPS9 caps;

		return AvPxCardMaterial_MostRowsOf(SUCCEEDED(device->GetDeviceCaps(&caps)) ? (int)std::min<DWORD>(caps.MaxTextureHeight, 1u << 20) : 0);
	}

	// THE FRAME CLOCK'S STAGE OF A PASS (frame_timing.h): the stage the card's time of a pass with this shader goes under. A shader that is none of the passes' goes under the step's own
	FrameStage StageOfPass(effectID_t effect)
	{
		struct Known
		{
			effectID_t effect;
			FrameStage stage;
		};

		Known const known[] =
		{
			{ d3d.snowCardPairsEffect, kStagePassPairs }, { d3d.snowCardFluxEffect, kStagePassFlux }, { d3d.snowCardFallEffect, kStagePassFall }, { d3d.snowCardLipsEffect, kStagePassLips },
			{ d3d.snowCardShedEffect, kStagePassShed }, { d3d.snowCardDoorsEffect, kStagePassDoors }, { d3d.snowCardTapsEffect, kStagePassTaps }, { d3d.snowCardReadEffect, kStagePassRead }, { d3d.snowCardFlowEffect, kStagePassFlow },
			{ d3d.snowCardWavesEffect, kStagePassWaves }, { d3d.snowCardTrailEffect, kStagePassTrail }, { d3d.snowCardSeedEffect, kStagePassSeed }
		};

		for (Known const &k : known)
		{
			if (k.effect == effect)
			{
				return k.stage;
			}
		}

		return kStageWeatherStep;
	}

	// ONE PASS through the seam: into `into`, with this pass's shader, the size in c0, the tall picture's own numbers in c60 and the pass's numbers from c1,
	// reading the pictures on their stages
	struct Read
	{
		uint32_t stage;
		IDirect3DTexture9 *picture;
	};

	// (sizeX by sizeZ: the picture's texels, the map's cells when 0; only: the texels it draws over, all of them when null)
	// (more: a second block of the pass's numbers from register firstMore, moreRegisters of them: the movers' feet from c64)
	bool Pass(effectID_t effect, IDirect3DTexture9 *into, std::initializer_list<Read> reading, uint32_t firstNumbers, const float *numbers, uint32_t registers,
		int sizeX = 0, int sizeZ = 0, RECT const *only = nullptr, uint32_t firstMore = 0, const float *more = nullptr, uint32_t moreRegisters = 0)
	{
		RenderBackend &seam = RenderSeam_Direct3D9();
		IDirect3DSurface9 *surface = nullptr;

		// THE PASS'S OWN NUMBERS ARE LOOKED AT AS THE PICTURES' ARE (card_sent_sound.h): they are made from the game's state and the launch words each frame. A pass
		// given a number that is none or endless IS NOT DRAWN: the picture it would have written keeps what it held, so nothing is made from such a number
		if ((registers > 0 && !AvPxSent_AllNumbers(numbers, numbers ? (size_t)registers * 4u : 0u)) || (moreRegisters > 0 && !AvPxSent_AllNumbers(more, more ? (size_t)moreRegisters * 4u : 0u)))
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

		// (snowCard.fxh Tall: the rows from one sheet's first to the next's, the sheets, the picture's rows and 1 over them)
		float const rows = (float)TallRows();
		float const tall[4] = { (float)(card.cellsZ + 1), (float)card.sheets, rows, rows > 0.0f ? 1.0f / rows : 0.0f };
		seam.ScreenConstants(kTallRegister, tall, 1);

		if (numbers && registers > 0)
		{
			seam.ScreenConstants(firstNumbers, numbers, registers);
		}

		if (more && moreRegisters > 0)
		{
			seam.ScreenConstants(firstMore, more, moreRegisters);
		}

		for (Read const &r : reading)
		{
			seam.ScreenPicture(r.stage, r.picture);
		}

		bool const drawn = SUCCEEDED(seam.ScreenRectangle());

		// the pass's card time is between the last mark and this one: it goes under the pass's own stage (a pass run several times a frame adds up there)
		if (drawn)
		{
			FrameTiming_Mark(StageOfPass(effect));
			FrameTiming_CountWeatherPassDrawn();
		}

		seam.ScreenStopReading(10);   // every stage a pass may read (the flux pass of the step that keeps its flow reads six), so no picture stays bound when a later pass draws into it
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
				{ s.rimShare, s.rimMost, ((float)cx + 0.5f) / (float)card.cellsX, ((float)cz + 0.5f) / (float)TallRows() }   // (its cell's middle in the snow's picture: the first sheet's rows are the picture's first)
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

	// THE WATER'S FLUX AND FALL, IN THE ONE ORDER THAT LOSES NO WATER (water under cover). What passes between two cells, on one sheet or across two, is one
	// number that both its ends read. So within a step:
	//   1. WHAT EACH CELL KNOWS OF ITS PAIRS (their flows of the last step, their kinds), from the last step's flux and the depths it ended with;
	//   2. THE FLUX of every cell, from those and the same depths (no depth has been written yet), written over the last step's;
	//   3. THE FALL of every cell, from the new flux.
	// Every sheet lies in the one tall picture (water_tall.h), so each of these is ONE draw and the order holds by itself: no cell's fall can come before another
	// cell's flux. (With a set of pictures a sheet it was kept by hand: a sheet's fall before the other's flux made or lost water at every way in, with nothing on
	// the screen to show it.) tests/water_under_cover_test.cpp reads this function's text and holds the order.
	// The fall goes into scratch and has no swap here: the lips pass, after this (OneStep), writes the water back into state. (A sheet under a cover has no lips:
	// that pass writes its water as the fall left it.)
	// A STEP THAT FAILS PART WAY IS DROPPED WHOLE (false), and no water is made or lost by it: the water (state) has not been written when a pass fails. Only the
	// flux may have moved on, and the next step reads it as its pairs' flows of the last step alone
	// WATER FALLS THROUGH AN OPEN DOOR'S CELLS (snowCardDoors.psh says what and why), after the fall and before the lips. The new water of a door's face and of the
	// cell under it is drawn in ONE draw into a picture of its own, from the fallen water as it stands (so both work out the same amount); only when the draw is
	// done do the two pictures change places (two pointers, nothing drawn). So a draw that fails leaves every picture that counts as it was, and the step is dropped
	// whole, as FluxAndFall promises. Nothing is drawn while every door is shut, or on a level with no doors' cells: true, and the step goes on as it always did
	bool DoorsLetTheirWaterFall()
	{
		if (card.sheets < 2 || !card.doors || !card.doorAside || d3d.snowCardDoorsEffect == kNullEffectID)
		{
			return true;
		}

		// c1 to c32: how shut each door is, as the rain is sent it this frame (a slot with no door reads shut)
		float numbers[AvPxRainDoors::kMost][4] = {};
		bool anyOpen = false;

		AvPxRainDoors_Fill(&numbers[0], AvPxRainDoors::kMost);

		for (int d = 0; d < AvPxRainDoors::kMost; d++)
		{
			anyOpen = anyOpen || numbers[d][0] < 0.5f;
		}

		if (!anyOpen)
		{
			return true;
		}

		if (!Pass(d3d.snowCardDoorsEffect, card.doorAside, { { 0, card.scratch }, { 1, card.doors }, { 2, card.cells } }, 1, &numbers[0][0], AvPxRainDoors::kMost))
		{
			return false;
		}

		std::swap(card.doorAside, card.scratch);
		return true;
	}

	// THE WATER SOURCES POUR AND THE DRAINS TAKE (snowCardTaps.psh says what and why), after the fall and before the doors and the lips. Drawn in one draw into a
	// picture of its own, from the fallen water as it stands; only when the draw is done do the two pictures change places (two pointers, nothing drawn). So a draw
	// that fails leaves every picture that counts as it was, and the step is dropped whole, as FluxAndFall promises. Nothing is drawn on a level with no source and
	// no drain: true, and the step goes on as it always did
	bool TapsPourAndDrain(AvPxBuildUpCard const &inputs)
	{
		if (!card.taps || !card.tapAside || d3d.snowCardTapsEffect == kNullEffectID)
		{
			return true;
		}

		float const numbers[4] = { inputs.stepSeconds, 0.0f, 0.0f, 0.0f };   // c1: the step's length, seconds

		if (!Pass(d3d.snowCardTapsEffect, card.tapAside, { { 0, card.scratch }, { 1, card.cells }, { 2, card.taps } }, 1, numbers, 1))
		{
			return false;
		}

		std::swap(card.tapAside, card.scratch);
		return true;
	}

	// THE MOVERS' TOP (card_movers.h, snowCardMoverTop.psh), once a frame before the slice and the steps: every mover's ground faces at the place the game has
	// them now (water_movers_list.h AvPxMovers_Quads), drawn from above on the water's tall grid, each place's highest in its own room. Gives the picture it drew;
	// null, and nothing raised, on a level where no quad was ever sent (no picture is made), without the flux and its table, without the pass in the shaders
	// folder, or when the card would not make or draw it (each said once). It reads the LEVEL's cells, never the raised ones, for each place's room
	IDirect3DTexture9 *MoversTopFrame()
	{
		std::vector<AvPxMoverQuad> const &quads = AvPxMovers_Quads();

		if (quads.empty() && !card.moversTop[0])
		{
			return nullptr;   // a level where no quad was ever sent: no picture is made, nothing changes
		}

		if (AvPxBuildUpModules.size() != 1)
		{
			return nullptr;   // (the level's one map gives the cell and the origin: none, or more than one, and nothing is drawn)
		}

		if (!card.fluxOn || !card.next || d3d.snowCardMoverTopEffect == kNullEffectID)
		{
			if (!card.moversTopSaidOff)
			{
				card.moversTopSaidOff = true;
				LogString(std::string("AvPx water movers: the level has moving ground, but it raises no water's ground on this card: ") + ((!card.fluxOn || !card.next)
					? "the water does not run by the flux and its table here" : "the shaders folder has no snowCardMoverTop.psh") + " (said once)");
			}

			return nullptr;
		}

		if (!card.moversTop[0])
		{
			LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

			card.moversTop[0] = MakeTarget(device, card.cellsX, TallRows());
			card.moversTop[1] = MakeTarget(device, card.cellsX, TallRows());
			card.moversTopNow = 0;

			if (!card.moversTop[0] || !card.moversTop[1])
			{
				for (int f = 0; f < 2; f++) { if (card.moversTop[f]) { card.moversTop[f]->Release(); card.moversTop[f] = nullptr; } }

				if (!card.moversTopSaidOff)
				{
					card.moversTopSaidOff = true;
					LogString("AvPx water movers: the card wouldn't make the movers' top, so no moving ground raises the water's (said once)");
				}

				return nullptr;
			}

			if (!card.moversTopSaidMade)
			{
				card.moversTopSaidMade = true;
				LogString("AvPx water movers: the movers' top is on the card, a sheet at a time: 2 pictures of R32F, " + std::to_string(card.cellsX) + " x " + std::to_string(TallRows()) +
					"; " + std::to_string(quads.size()) + " ground quads this frame, in " + std::to_string(AvPxMovers_QuadBatches(quads.size())) + " draws of up to " +
					std::to_string(kAvPxMoversQuadsABatch) + " (said once)");
			}
		}

		AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
		float numbers[8], batchQuads[kAvPxMoversQuadsABatch * 12];
		bool drawn = true;

		for (size_t batch = 0; batch < AvPxMovers_QuadBatches(quads.size()) && drawn; batch++)
		{
			AvPxMovers_FillQuadBatch(quads, batch, (double)m.cellSize, m.originX, m.originZ, numbers, batchQuads);
			drawn = Pass(d3d.snowCardMoverTopEffect, card.moversTop[1 - card.moversTopNow], { { 0, card.moversTop[card.moversTopNow] }, { 1, card.cells } }, 1, numbers, 2,
				0, 0, nullptr, kAvPxMoversFirstFootRegister, batchQuads, (uint32_t)kAvPxMoversQuadsABatch * kAvPxMoversQuadRegisters);

			if (drawn)
			{
				card.moversTopNow = 1 - card.moversTopNow;
			}
		}

		if (!drawn)
		{
			if (!card.moversTopSaidFailed)
			{
				card.moversTopSaidFailed = true;
				LogString("AvPx water movers: a draw of the movers' top failed, so that frame no moving ground raised the water's (said once)");
			}

			return nullptr;
		}

		return card.moversTop[card.moversTopNow];
	}

	// THE MOVERS' SLICE AND THIS FRAME'S WIDTHS (card_movers.h says how the feet go to the card), once a frame before the steps: every mover face's foot at the
	// place the game has it now (water_movers_list.h AvPxMovers_Feet) closes its share of each side it stands across (snowCardMovers.psh), and this frame's widths
	// are the table's less those shares (snowCardWidths.psh), which the flux sends through. True when both were drawn; false, and the flux reads the table's
	// widths as it always did, on a level where no foot was ever sent (no picture is made), without the flux and its table, without the two passes in the
	// shaders folder, or when the card would not make or draw them (each said once)
	// THE GROUND NOW (snowCardCellsNow.psh says what and why): the level's cells made again for this frame with each place's ground raised to the movers' top
	// over it, and the card's cells pointed at them, so every pass of the step and the one surface read the raised ground with nothing of theirs changed. top:
	// this frame's top picture (the tall grid, world y, 1.0e30 for none); null when none was drawn: the level's own cells stand. Said once when it can't be drawn
	void AvPxSnowCard_CellsNow(IDirect3DTexture9 *top)
	{
		card.cells = card.cellsLevel;

		if (!top || !card.cellsLevel)
		{
			return;
		}

		auto const sayOnce = [](char const *why)
		{
			if (!card.cellsNowSaid)
			{
				card.cellsNowSaid = true;
				LogString(std::string("AvPx water movers: the movers' tops raise no ground on this card: ") + why + " (said once)");
			}
		};

		if (d3d.snowCardCellsNowEffect == kNullEffectID)
		{
			sayOnce("the shaders folder has no snowCardCellsNow.psh");
			return;
		}

		if (!card.cellsNow)
		{
			card.cellsNow = MakeTarget(d3d.lpD3DDevice, card.cellsX, TallRows(), D3DFMT_A32B32G32R32F);

			if (!card.cellsNow)
			{
				sayOnce("the card wouldn't make the picture of the ground now");
				return;
			}
		}

		if (Pass(d3d.snowCardCellsNowEffect, card.cellsNow, { { 0, card.cellsLevel }, { 1, top }, { 2, card.state } }, 1, nullptr, 0))   // (the water now: no room is made less than it)
		{
			card.cells = card.cellsNow;
		}
		else
		{
			sayOnce("its draw failed");
		}
	}

	bool MoversFrame()
	{
		std::vector<AvPxMoverFoot> const &feet = AvPxMovers_Feet();

		if (feet.empty() && !card.moversX[0])
		{
			return false;   // a level where no foot was ever sent: no picture is made, nothing changes
		}

		if (!card.fluxOn || !card.next || !card.widths || d3d.snowCardMoversEffect == kNullEffectID || d3d.snowCardWidthsEffect == kNullEffectID || AvPxBuildUpModules.size() != 1)
		{
			if (!card.moversSaidOff)
			{
				card.moversSaidOff = true;
				LogString(std::string("AvPx water movers: the level has moving things, but they hold no water on this card: ") + ((!card.fluxOn || !card.next || !card.widths)
					? "the water does not run by the flux and its table here" : "the shaders folder has no snowCardMovers.psh or no snowCardWidths.psh") + " (said once)");
			}

			return false;
		}

		LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;

		if (!card.moversX[0])
		{
			for (int f = 0; f < 2; f++)
			{
				card.moversX[f] = MakeTarget(device, card.cellsX, TallRows(), D3DFMT_A32B32G32R32F);
				card.moversZ[f] = MakeTarget(device, card.cellsX, TallRows(), D3DFMT_A32B32G32R32F);
			}

			card.moverWidths = MakeTarget(device, card.cellsX, TallRows(), D3DFMT_A32B32G32R32F);
			card.moverWidthsOther = MakeTarget(device, card.cellsX, TallRows(), D3DFMT_A32B32G32R32F);
			card.moversXNow = card.moversZNow = 0;

			if (!card.moversX[0] || !card.moversX[1] || !card.moversZ[0] || !card.moversZ[1] || !card.moverWidths || !card.moverWidthsOther)
			{
				for (int f = 0; f < 2; f++) { if (card.moversX[f]) { card.moversX[f]->Release(); card.moversX[f] = nullptr; } if (card.moversZ[f]) { card.moversZ[f]->Release(); card.moversZ[f] = nullptr; } }
				if (card.moverWidths) { card.moverWidths->Release(); card.moverWidths = nullptr; }
				if (card.moverWidthsOther) { card.moverWidthsOther->Release(); card.moverWidthsOther = nullptr; }

				if (!card.moversSaidOff)
				{
					card.moversSaidOff = true;
					LogString("AvPx water movers: the card wouldn't make the movers' slice, so the moving things hold no water (said once)");
				}

				return false;
			}

			if (!card.moversSaidMade)
			{
				card.moversSaidMade = true;
				LogString("AvPx water movers: the movers' slice is on the card: 5 pictures of A32B32G32R32F, " + std::to_string(card.cellsX) + " x " + std::to_string(TallRows()) + " (" +
					std::to_string((double)card.cellsX * (double)TallRows() * 16.0 * 5.0 / 1048576.0) + " MB); " + std::to_string(feet.size()) + " feet this frame, in " +
					std::to_string(AvPxMovers_Batches(feet.size())) + " draws a side of up to " + std::to_string(kAvPxMoversFeetABatch) + " (said once)");
			}
		}

		AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
		float numbers[8], batchFeet[kAvPxMoversFeetABatch * 8];
		bool drawn = true;

		for (int side = 0; side < 2 && drawn; side++)
		{
			IDirect3DTexture9 **const pictures = side == 0 ? card.moversX : card.moversZ;
			int &now = side == 0 ? card.moversXNow : card.moversZNow;

			for (size_t batch = 0; batch < AvPxMovers_Batches(feet.size()) && drawn; batch++)
			{
				AvPxMovers_FillBatch(feet, batch, side, (double)m.cellSize, m.originX, m.originZ, numbers, batchFeet);
				drawn = Pass(d3d.snowCardMoversEffect, pictures[1 - now], { { 0, card.state }, { 1, card.cells }, { 2, card.next }, { 3, pictures[now] } }, 1, numbers, 2,
					0, 0, nullptr, kAvPxMoversFirstFootRegister, batchFeet, (uint32_t)kAvPxMoversFeetABatch * kAvPxMoversFootRegisters);

				if (drawn)
				{
					now = 1 - now;
				}
			}
		}

		float const widthsNumbers[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		// (never over the widths the last step read: the next step reads its kept flow over them)
		if (card.widthsSent == card.moverWidths)
		{
			std::swap(card.moverWidths, card.moverWidthsOther);
		}

		drawn = drawn && Pass(d3d.snowCardWidthsEffect, card.moverWidths, { { 0, card.widths }, { 1, card.moversX[card.moversXNow] }, { 2, card.moversZ[card.moversZNow] }, { 3, card.next } }, 1,
			widthsNumbers, 1);

		if (!drawn && !card.moversSaidFailed)
		{
			card.moversSaidFailed = true;
			LogString("AvPx water movers: a draw of the movers' slice or of this frame's widths failed, so that frame's flux took the table's widths (said once)");
		}

		return drawn;
	}

	bool FluxAndFall(AvPxBuildUpCard const &inputs, const float *step)
	{
		// c1: the cell mm, the step's seconds, Manning's roughness, the fastest water runs; c2: 0 not the start, the most of the step's weighting, the share a jump asks of
		// the weighting for this step's length (AvPxStep_JumpShare, the header's own sum, worked out here once for the step so the shader has no power in it), and the most
		// two grounds may differ for a pair to be stepped by this pass
		float const flow[8] = { inputs.cellMm, inputs.stepSeconds, inputs.fluxRoughness, inputs.fluxSpeedCap, 0.0f, inputs.fluxCalm, AvPxStep_JumpShare(inputs.stepSeconds), inputs.stepUp };
		// c1: the step's numbers (OneStep); c2: what the back of a ceiling keeps of its water over this step (snowCardFall.psh; card_material.h RAIN ONLY WHERE THERE IS SKY)
		float const fall[8] = { step[0], step[1], step[2], step[3], inputs.backKeeps, 0.0f, 0.0f, 0.0f };

		// WHAT EACH CELL KNOWS OF ITS FOUR PAIRS, before the step: the flows of the last step and the kinds as the water stands now
		// (c1: 0 the flows or 1 the kinds, the pipe's limit). Then the step itself writes the new sends over the last step's: it reads the pairs' pictures, not the flux
		float const flows[4] = { 0.0f, inputs.stepUp, 0.0f, 0.0f }, theKinds[4] = { 1.0f, inputs.stepUp, 0.0f, 0.0f };

		// the ways' widths: this step's (the table's, or on a frame the movers were drawn the table's less what they close), the ones the last step sent through
		// (the kept flow is read over them), and the table's own (a side narrower than it is a gap a mover narrows: snowCardFlux.psh)
		IDirect3DTexture9 *const widthsNow = card.moversDrawn ? card.moverWidths : card.widths;
		IDirect3DTexture9 *const widthsSent = card.widthsSent ? card.widthsSent : widthsNow;

		if (!Pass(d3d.snowCardPairsEffect, card.pairs, { { 0, card.flux }, { 1, card.cells }, { 2, card.state }, { 3, card.next } }, 1, flows, 1)
			|| !Pass(d3d.snowCardPairsEffect, card.kinds, { { 0, card.flux }, { 1, card.cells }, { 2, card.state }, { 3, card.next } }, 1, theKinds, 1)
			|| !Pass(d3d.snowCardFluxEffect, card.flux, { { 0, card.state }, { 1, card.cells }, { 2, widthsNow }, { 3, card.next }, { 4, card.pairs }, { 5, card.kinds }, { 6, widthsSent },
				{ 7, card.widths } }, 1, flow, 2))
		{
			return false;
		}

		card.widthsSent = widthsNow;

		if (!Pass(d3d.snowCardFallEffect, card.scratch, { { 0, card.state }, { 1, card.cells }, { 2, card.flux }, { 3, card.next }, { 4, card.landings } }, 1, fall, 2))
		{
			return false;
		}

		// the water sources pour and the drains take, on the fallen water (a level with neither draws nothing here)
		if (!TapsPourAndDrain(inputs))
		{
			return false;
		}

		// an open door's cells let their water fall to the ground under them, after the fall and before the lips write the water back
		return DoorsLetTheirWaterFall();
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
		// the flux begins at rest: its picture written nothing (the start, and again after a lost device)
		if (card.fluxOn)
		{
			float const rest[8] = { inputs.cellMm, inputs.stepSeconds, inputs.fluxRoughness, inputs.fluxSpeedCap, 1.0f, 0.0f, 0.0f, 0.0f };   // c2.x 1: write nothing (asked before anything is read)

			if (!Pass(d3d.snowCardFluxEffect, card.flux, { { 0, card.state }, { 1, card.cells }, { 3, card.next } }, 1, rest, 2))
			{
				return false;
			}

			// (a sheet under a cover begins dry and at rest too: this draw writes its rows of the flux nothing, and the seed below writes its water nothing)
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
			// HOW MANY SHEETS: the level's own, when it has more than one (its lists are a list a sheet, with a table a sheet) and the water runs by the flux on
			// this card (nothing else steps more than one), and the card makes a picture that tall; else one, as for snow. A CARD THAT MAKES SHORTER PICTURES
			// HOLDS THE FIRST SHEETS THAT FIT (water_tall.h AvPxTall_SheetsThatFit), worked out from the device's own most BEFORE any picture is asked of it: the
			// sheets past them are left out, said with how many cells' floors they hold. Everything the card makes is made from card.sheets (the lists laid by
			// sheet, a table's partners and the ghosts' sources within it), so a place on a sheet left out is no place: water beside it meets a wall
			size_t const count = (size_t)card.cellsX * (size_t)card.cellsZ;
			int const levelSheets = (int)inputs.cells.size();
			bool const table = !inputs.next.empty();
			bool const under = table && levelSheets > 1;
			bool const byTheFlux = inputs.flux && !card.fluxRefused && d3d.snowCardFluxEffect != kNullEffectID && d3d.snowCardPairsEffect != kNullEffectID && CanDrawFlux(device);
			int const rowsOfAll = AvPxTall_Rows(card.cellsZ, levelSheets), mostRows = MostRows(device);
			int const sheetsThatFit = AvPxTall_SheetsThatFit(card.cellsZ, levelSheets, mostRows);

			card.sheets = 1;

			if (under && byTheFlux && card.sheetsRefusedFor != inputs.version)
			{
				if (sheetsThatFit >= 2)
				{
					card.sheets = sheetsThatFit;

					if (sheetsThatFit < levelSheets)
					{
						// (the cells with a floor on each sheet left out: their water is not stepped, and nothing is drawn of it)
						size_t const cellsCount = (size_t)card.cellsX * (size_t)card.cellsZ;
						long long leftOut = 0;

						for (size_t s = (size_t)sheetsThatFit; s < inputs.cells.size(); s++)
						{
							for (size_t c = 0; inputs.cells[s].size() == cellsCount * 4u && c < cellsCount; c++)
							{
								leftOut += inputs.cells[s][c * 4u] > 0.5f ? 1 : 0;
							}
						}

						LogString("AvPx card material: water under cover: the " + std::to_string(levelSheets) + " sheets of this map need pictures " + std::to_string(rowsOfAll) + " rows tall and this card makes them "
							+ std::to_string(mostRows) + " at most, so it holds the first " + std::to_string(sheetsThatFit) + " (" + std::to_string(AvPxTall_Rows(card.cellsZ, sheetsThatFit)) + " rows): "
							+ std::to_string(levelSheets - sheetsThatFit) + (levelSheets - sheetsThatFit == 1 ? " sheet" : " sheets") + " left out, " + std::to_string(leftOut) + " cells' floors on them, whose water is not stepped");
					}
				}
				else
				{
					card.sheetsRefusedFor = inputs.version;
					LogString("AvPx card material: water under cover: the " + std::to_string(levelSheets) + " sheets of this map need pictures " + std::to_string(rowsOfAll) + " rows tall and this card makes them "
						+ std::to_string(mostRows) + " at most, not even two sheets, so on this level the water stays under the sky");
				}
			}

			size_t const sheets = (size_t)card.sheets;
			bool const stacked = sheets > 1u;
			// (a door's cell is the first sheet's ground over a floor under it: on the second sheet with two; with a sheet a floor the build-up says which, a sheet
			// a cell: the look at it is in the doors' loop below)
			std::vector<float> const doorUnder = inputs.doorUnder.size() == count ? inputs.doorUnder : std::vector<float>();
			bool const doors = stacked && inputs.doors.size() == count && (!doorUnder.empty() || levelSheets == 2);
			// (an empty row's cells: no ground, the most they hold under nothing (their mark: snowCard.fxh), a ground's y far from any floor; no neighbour, no
			// lip, no landing, no door, no source)
			std::vector<float> const rowCells = { 0.0f, 0.0f, -1.0f, 1.0e9f }, rowNone = { -1.0f, -1.0f, -1.0f, -1.0f }, rowLanding = { -1.0f, -1.0f, -1.0f, 0.0f },
				rowDoor = { 0.0f, -1.0f, 0.0f, 0.0f }, rowSource = { -1.0f };
			// THE MAP'S NUMBERS ARE LOOKED AT BEFORE THE CARD HAS THEM (card_sent_sound.h; a level is hostile input). The build-up's lists are copied, and the copies
			// made sound together: a place with a number that is none, endless or OUTSIDE WHAT THE LEVEL CAN HOLD in ANY of its lists is NO CELL in ALL of them (no
			// ground, no neighbours, no lip, no door), and no other cell's list names it. What the level can hold: a ground between its own lowest and highest
			// corner, a hold within the cap, a table and a lip that name a place of the map, a door the game keeps.
			// The lists are looked at in the LEVEL'S OWN SHAPE, every sheet it has, whether or not this card steps them all: the first sheet's table names places
			// of the others, and they are places of the level.
			// MORE THAN THE PICTURES IS MADE OF THE MAP'S NUMBERS HERE (the doors' two cells, the ghosts' sources, the ghosts' grounds): EVERYTHING BELOW IS MADE
			// FROM THE COPIES, never from the build-up's own lists
			AvPxSentLists lists;
			AvPxSentLevel level;
			AvPxSentFound found;
			std::vector<std::vector<uint8_t> > noCells;   // a sheet each, a byte a cell: 1 where the place was made no cell

			level.cells = count;
			level.leastY = inputs.leastY;
			level.mostY = inputs.mostY;
			level.water = inputs.water;
			level.mostDoors = AvPxRainDoors::kMost;
			level.fallsOfTheirOwn = true;   // (this line's table may mark a fall of its own: water_under_cover.h)
			lists.cells = inputs.cells;
			lists.lips = inputs.lips;

			if (table) { lists.next = inputs.next; }
			if (doors) { lists.doors = inputs.doors; }

			if (!AvPxSent_MakeSound(level, &lists, &found, &noCells))
			{
				LogString("AvPx snow card: the map's lists are not the size the map says (" + std::to_string(card.cellsX) + " x " + std::to_string(card.cellsZ) + "), so nothing is sent and the snow stays on the processor");
				card.able = -1;
				ReleaseAll(card);
				return false;
			}

			// (the sheets this card steps, of a list a sheet: what the tall sender lays, a sheet at its own rows)
			auto sent = [&](std::vector<std::vector<float> > const &listsOfSheets)
			{
				std::vector<std::vector<float> const *> these;

				for (size_t s = 0; s < sheets && s < listsOfSheets.size(); s++)
				{
					these.push_back(&listsOfSheets[s]);
				}

				return these;
			};
			long long laid = 0;

			// (each picture's sender looks once more at what it is given, with that picture's numbers for no cell, so a number that may not be sent made on the way,
			// of which there is none today, is stopped there too)
			// The tables name a cell by its texel (water_tall.h A PLACE'S NAME ON THE CARD): every number of the table of neighbours; of the lips' table the high
			// cells that land in a cell, and for water the low cell a lip falls to as well (for snow that number is a hold in mm, and stays)
			card.cellsLevel = SendTall(device, sent(lists.cells), 4u, rowCells, 0u, kAvPxSentNoCell, laid);
			card.cells = card.cellsLevel;
			card.lips = SendTall(device, { &lists.lips }, 4u, rowNone, inputs.water ? 15u : 14u, kAvPxSentNone, laid);
			// (no table for snow; a flux without it is refused, below)
			// THE TABLE AND THE LANDINGS OF ITS FALLS OF THEIR OWN (water_under_cover.h AvPxUnderCover_Landings): the landings are made from the table itself, of the
			// sheets this card steps, and a fall with no landing (no room at its foot, or a foot on a sheet this card does not step) is made none in the table
			// first: a high place never sends to a foot that does not add it
			std::vector<std::vector<float> > tableSent, landingsSent;
			long long landingsMade = 0, fallsDropped = 0;

			for (size_t s = 0; table && s < sheets && s < lists.next.size(); s++)
			{
				tableSent.push_back(lists.next[s]);
			}

			bool const landed = table && AvPxUnderCover_Landings(card.cellsX, card.cellsZ, &tableSent, &landingsSent, &landingsMade, &fallsDropped);

			card.next = landed ? SendTall(device, sent(tableSent), 4u, rowNone, 15u, kAvPxSentNone, laid, true) : nullptr;
			card.landings = card.next ? SendTall(device, sent(landingsSent), 4u, rowLanding, 7u, rowLanding.data(), laid) : nullptr;

			// THE WAYS' WIDTHS, laid as the table (a list a sheet from the build-up; with none given, or lists that are not the table's size, every way of the
			// table sent has its whole side, as it had before widths were told). A number that may not be sent is no width: no way
			{
				std::vector<std::vector<float> > widthSent;
				std::vector<float> const rowNoWidth = { 0.0f, 0.0f, 0.0f, 0.0f };
				bool const given = inputs.width.size() >= tableSent.size();

				for (size_t s = 0; s < tableSent.size(); s++)
				{
					std::vector<float> ofSheet(tableSent[s].size(), 0.0f);
					bool const fits = given && inputs.width[s].size() == tableSent[s].size();

					for (size_t i = 0; i < ofSheet.size(); i++)
					{
						bool const aWay = tableSent[s][i] >= -0.5f || tableSent[s][i] <= -1.5f;   // (the table as it is sent: a fall made none above has no way)

						ofSheet[i] = !aWay ? 0.0f : (fits ? inputs.width[s][i] : 1.0f);
					}

					widthSent.push_back(ofSheet);
				}

				card.widths = card.next ? SendTall(device, sent(widthSent), 4u, rowNoWidth, 0u, rowNoWidth.data(), laid) : nullptr;
			}

			// THE WATER SOURCES AND DRAINS (water_taps.h), laid as the cells are (a list a sheet from the build-up), only when the level has one and its lists are a
			// list for every sheet of the level. A number that may not be sent is no tap: nothing poured, nothing taken. A place the map's numbers made no cell has
			// no ground in the cells' picture, and the pass pours nothing into a cell that is not there
			if (card.next && inputs.taps.size() == lists.cells.size() && AvPxWaterTaps::Any(inputs.taps))
			{
				std::vector<float> const rowNoTap = { 0.0f, 0.0f, 0.0f, 0.0f };

				card.taps = SendTall(device, sent(inputs.taps), 4u, rowNoTap, 0u, rowNoTap.data(), laid);
				LogString(std::string("AvPx water taps: the sources' and drains' picture is ") + (card.taps ? "sent to the card" : "not taken by the card, so no source pours and no drain takes on this level"));
			}

			if (landingsMade > 0 || fallsDropped > 0)
			{
				LogString("AvPx card material: the falls of their own: " + std::to_string(landingsMade) + " landings sent beside the table; " + std::to_string(fallsDropped)
					+ " falls made none (a fourth onto one place, or a foot the card does not step)");
			}
			// the doors' cells, when the level has any (a card that won't take it has no door's fall: the water stays on the face, as before)
			// Each of a door's two cells is sent the other's NAME and which of the two it is (snowCardDoors.psh): the face, on the first sheet, gives; the
			// cell under it, on the second, takes
			card.doors = nullptr;

			if (doors && card.next)
			{
				// (every cell of every sheet starts as no door's: no door, no other cell, neither of the two)
				std::vector<std::vector<float> > doorCells(sheets, std::vector<float>(count * 4u, 0.0f));
				AvPxSentRange const underIn = { 1.0f, (float)(sheets - 1u), true };   // the sheet under a face: one this card steps, and never the first

				for (size_t s = 0; s < sheets; s++)
				{
					for (size_t c = 0; c < count; c++)
					{
						doorCells[s][c * 4u + 1u] = -1.0f;
					}
				}

				for (size_t c = 0; c < count; c++)
				{
					float const underAsked = doorUnder.empty() ? 1.0f : doorUnder[c];

					// (a door the game keeps; the sheet under its face a real one; and neither of its two places made no cell)
					if (!(lists.doors[c] >= 0.5f && lists.doors[c] <= (float)AvPxRainDoors::kMost + 0.5f) || !AvPxSent_InRange(underAsked, underIn))
					{
						continue;
					}

					size_t const under = (size_t)underAsked;

					if (noCells[0][c] != 0 || noCells[under][c] != 0)
					{
						continue;
					}

					doorCells[0][c * 4u + 0u] = doorCells[under][c * 4u + 0u] = lists.doors[c];
					doorCells[0][c * 4u + 1u] = (float)(under * count + c);   // (a place's number: sheet x cells + cell; made a name as it is sent)
					doorCells[under][c * 4u + 1u] = (float)c;
					doorCells[0][c * 4u + 2u] = 1.0f;       // the face: it gives
					doorCells[under][c * 4u + 2u] = 2.0f;   // the cell under it: it takes
				}

				card.doors = SendTall(device, sent(doorCells), 4u, rowDoor, 2u, rowDoor.data(), laid);
			}

			// THE GHOSTS' SOURCES (water_under_cover.h AvPxUnderCover_GhostSources): found once from the sheets' floors and the table of neighbours, and sent
			// as names. With one sheet there are none
			card.ghosts = nullptr;

			if (card.next)
			{
				AvPxUnderCoverFloors floors;
				std::vector<int32_t> partners(count * sheets * 4u, kAvPxUnderCoverNone), sources;
				std::vector<std::vector<float> > named(sheets, std::vector<float>(count, -1.0f));

				floors.sheets = card.sheets;
				floors.has.assign(sheets, std::vector<uint8_t>(count, 0));
				floors.ground.assign(sheets, std::vector<float>(count, 0.0f));
				floors.part.assign(sheets, std::vector<int32_t>(count, -1));   // (no parts known: none is larger than another)

				// (with a sheet a floor the build-up names each floor's part; a list that is not the map's is no list)
				for (size_t s = 0; s < sheets && inputs.parts.size() >= sheets; s++)
				{
					if (inputs.parts[s].size() == count)
					{
						floors.part[s] = inputs.parts[s];
					}
				}
				floors.sky.assign(count, -1);

				for (size_t s = 0; s < sheets; s++)
				{
					for (size_t c = 0; c < count; c++)
					{
						float const share = lists.cells[s][c * 4u + 1u];

						floors.has[s][c] = lists.cells[s][c * 4u] > 0.5f ? 1 : 0;
						floors.ground[s][c] = lists.cells[s][c * 4u + 3u];

						// (the cell's first face under the sky is its ground with a share of the rain: 1 on real ground, -1 on a ceiling's back; under cover it is 0)
						if (floors.has[s][c] && floors.sky[c] < 0 && !(share >= -0.5f && share <= 0.5f))
						{
							floors.sky[c] = (int32_t)s;
						}
					}

					for (size_t i = 0; i < count * 4u; i++)
					{
						float const partner = tableSent[s][i];

						// (a partner only: a fall of its own, none, or a number that is no place of these sheets is none here)
						partners[s * count * 4u + i] = (partner >= 0.0f && partner < (float)(count * sheets)) ? (int32_t)partner : kAvPxUnderCoverNone;
					}
				}

				// (the limit is the pipe's: a source within it is taken before one past it; and held to at least a millimetre, so a level with none still has sources)
				if (AvPxUnderCover_GhostSources(card.cellsX, card.cellsZ, floors, partners, std::max(1.0, (double)inputs.stepUp), &sources) && sources.size() == count * sheets)
				{
					for (size_t i = 0; i < sources.size(); i++)
					{
						// (a cell sent as no cell copies nobody: it is no ghost, and keeps no other cell's ground below)
						if (noCells[i / count][i % count] != 0)
						{
							sources[i] = kAvPxUnderCoverNone;
						}

						named[i / count][i % count] = (float)sources[i];
					}
				}

				card.ghosts = SendTall(device, sent(named), 1u, rowSource, 1u, kAvPxSentNone, laid);

				// A GHOST'S GROUND IS ITS SOURCE'S (water_under_cover.h AvPxUnderCover_GhostGrounds): the cells are sent again with it where the game's own
				// lists do not hold it already (with two sheets they do: the build-up writes the first sheet's ground into the second sheet's cells with none)
				if (stacked && sources.size() == count * sheets)
				{
					std::vector<std::vector<float> > withGrounds(lists.cells.begin(), lists.cells.begin() + (ptrdiff_t)sheets);
					long long changed = 0;

					if (AvPxUnderCover_GhostGrounds(count, sources, &withGrounds, &changed) && changed > 0)
					{
						IDirect3DTexture9 *const again = SendTall(device, sent(withGrounds), 4u, rowCells, 0u, kAvPxSentNoCell, laid);

						if (again)
						{
							card.cellsLevel->Release();
							card.cellsLevel = again;
							card.cells = again;
						}

						LogString("AvPx card material: water under cover: " + std::to_string(changed) + " cells with no floor on their sheet were given the ground of the floor they copy");
					}
				}
			}

			card.inputsVersion = inputs.version;

			if (found.numbers > 0 || laid > 0)
			{
				LogString("AvPx snow card: THE MAP'S NUMBERS HELD " + std::to_string(found.numbers) + " THAT ARE NO NUMBER, ENDLESS OR PAST WHAT THE LEVEL CAN HOLD, in " + std::to_string(found.grounds)
					+ " of its grounds: each of those is sent to the card as no cell, and " + std::to_string(found.names) + " names of them in other cells' lists as none ("
					+ std::to_string(laid) + " more texels laid as they were sent), so nothing stands there and nothing is sent there");
			}

			// (the sheets' pictures refused: let go, and sent again next frame as one sheet's)
			if (stacked && (!card.cells || !card.lips || !card.next))
			{
				card.sheetsRefusedFor = inputs.version;
				LogString("AvPx card material: water under cover: the card wouldn't take the " + std::to_string(card.sheets) + " sheets' pictures (" + std::to_string(card.cellsX) + " x " + std::to_string(TallRows())
					+ "), so on this level the water stays under the sky");
				ReleaseAll(card);
				return false;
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

int AvPxSnowCard_SheetsReady()
{
	return (AvPxSnowCard_On() && card.readMade) ? card.sheets : 0;
}

int AvPxSnowCard_TallRows()
{
	return (AvPxSnowCard_On() && card.readMade) ? TallRows() : 0;
}

IDirect3DTexture9 *AvPxSnowCard_Cells()
{
	return (AvPxSnowCard_On() && card.readMade) ? card.cells : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_Flow()
{
	return (AvPxSnowCard_On() && card.readMade && card.fluxOn && card.flowMade) ? card.flow : nullptr;
}

IDirect3DTexture9 *AvPxSnowCard_Flux()
{
	return (AvPxSnowCard_On() && card.readMade && card.fluxOn) ? card.flux : nullptr;
}

// THE SHEET THE WAVES LIE ON, as the card last stepped them (the player's, or the first when the card does not hold the player's): the drawing lays them on that sheet's
// floors alone (flood_snow_draw.cpp; waterSurface.fxh WaterNameOnSheet)
int AvPxSnowCard_WavesSheet()
{
	return card.wavesSheetStepped;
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

	if (!AvPxSnowCard_On() || !device || !inputs.made || inputs.cellsX < 1 || inputs.cellsZ < 1 || !AvPxBuildUpCard_ListsWhole(inputs))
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
		card.state = MakeTarget(device, card.cellsX, TallRows());
		card.scratch = MakeTarget(device, card.cellsX, TallRows());
		card.read = MakeTarget(device, card.cellsX, TallRows(), card.readTwo ? D3DFMT_A32B32G32R32F : D3DFMT_R32F);

		if (inputs.water && !card.toldReadTwo)
		{
			card.toldReadTwo = true;
			LogString(std::string("AvPx card material: the picture the drawing reads ") + (card.readTwo ? "carries a second number a cell (four 32-bit numbers a texel): whether a pool may stand there, or its water runs off (a stair, a spillway): a run is drawn on its steps and as one sloping sheet when deep, not as a slab a cell"
				: "has one number a texel (this card can't draw into a four-number picture and read it in a vertex shader): every cell reads as one where a pool may stand, as before"));
		}

		if (!card.state || !card.scratch || !card.read)
		{
			if (card.sheets > 1)
			{
				// (two sheets' pictures refused: everything let go, and made again next frame for one sheet)
				card.sheetsRefusedFor = inputs.version;
				LogString("AvPx card material: water under cover: the card wouldn't make the two sheets' pictures to draw into, so on this level the water stays under the sky");
				ReleaseAll(card);
				return;
			}

			LogString("AvPx snow card: the card wouldn't make its pictures to draw into, so the snow stays on the processor this frame");
			ReleaseOnCardAlone(card);
			return;
		}

		// the dusty stream's flow: optional, the snow steps the same without it
		if (!card.shedRefused)
		{
			card.shed = d3d.snowCardShedEffect != kNullEffectID ? MakeTarget(device, card.cellsX, TallRows()) : nullptr;

			if (!card.shed)
			{
				card.shedRefused = true;
				LogString(std::string("AvPx snow card: ") + (d3d.snowCardShedEffect == kNullEffectID ? "snowCardShed.psh didn't load" : "the card wouldn't make the shed's picture")
					+ ", so there is no dusty stream (the snow builds up the same)");
			}
		}
	}

	// THE WATER'S FLUX (card_material.h): asked by the inputs (water with momentum); made once for the level: the flux's picture and the two the step writes
	// of each cell's pairs, each A32B32G32R32F as a target. A card that can't, or a shader that didn't load, leaves the water on the pair rule, said once; the
	// log says the memory when they are made
	if (inputs.flux && !card.fluxRefused && (!card.flux || !card.pairs || !card.kinds))
	{
		bool const loaded = d3d.snowCardFluxEffect != kNullEffectID && d3d.snowCardPairsEffect != kNullEffectID;
		bool const can = loaded && CanDrawFlux(device) && card.next != nullptr && card.widths != nullptr;   // (the flux reads its neighbours and their widths from the table's two pictures: none, no flux)

		for (IDirect3DTexture9 **picture : { &card.flux, &card.pairs, &card.kinds })
		{
			if (can && !*picture)
			{
				*picture = MakeTarget(device, card.cellsX, TallRows(), D3DFMT_A32B32G32R32F);
			}
		}

		if (!can || !card.flux || !card.pairs || !card.kinds)
		{
			for (IDirect3DTexture9 **picture : { &card.flux, &card.pairs, &card.kinds })
			{
				if (*picture) { (*picture)->Release(); *picture = nullptr; }
			}

			card.fluxRefused = true;
			LogString(std::string("AvPx card material: the water's flux is refused (") + (!loaded ? "snowCardFlux.psh or snowCardPairs.psh didn't load" : (!card.next ? "the card has no table of neighbours for it" : !can ? "this card can't draw into a four-number 32-bit picture" : "the card wouldn't make the pictures")) +
			          "), so the water runs the pair rule on the 1000 mm pipes with the lips already pruned, with no momentum and no running-or-still reading");

			// (nothing steps a sheet under a cover without the flux: everything let go, and made again next frame for one sheet)
			if (card.sheets > 1)
			{
				ReleaseAll(card);
				return;
			}
		}
		else
		{
			card.started = false;   // the flux begins at rest, with the snow's start
			LogString("AvPx card material: the water's flux is made: 3 pictures of A32B32G32R32F (what each cell sends, and its pairs' flows and kinds), " + std::to_string(card.cellsX) + " x " + std::to_string(TallRows()) + " texels, " +
			          std::to_string((double)card.cellsX * (double)TallRows() * 16.0 * 3.0 / 1048576.0) + " MB of the card's memory"
			          + (card.sheets > 1 ? "; water under cover: every picture of the map holds " + std::to_string(card.sheets) + " sheets, one under the other" : ""));
		}
	}

	card.fluxOn = inputs.flux && card.flux && card.pairs && card.kinds && card.next && card.widths;

	// the taps' picture to draw into, only when the level sent sources or drains, the water runs by the flux and the pass loaded; without it nothing pours and
	// nothing drains (said once for each making: after a lost device it is made again, and the sources go on)
	if (card.taps && !card.tapAside)
	{
		if (card.fluxOn && d3d.snowCardTapsEffect != kNullEffectID)
		{
			card.tapAside = MakeTarget(device, card.cellsX, TallRows());
		}

		if (!card.tapAside && !card.tapsSaidOff)
		{
			card.tapsSaidOff = true;
			LogString(std::string("AvPx water taps: no source pours and no drain takes: ") + (!card.fluxOn ? "the water does not run by the flux on this card"
				: (d3d.snowCardTapsEffect == kNullEffectID ? "the shaders folder has no snowCardTaps.psh" : "the card wouldn't make the pass's picture")));
		}
		else if (card.tapAside)
		{
			LogString("AvPx water taps: the pass's picture is made: the sources pour and the drains take, each step of the card");
		}
	}

	// the doors' picture, with a sheet under a cover and only when the level has doors' cells and the pass loaded; without it an open door's water stays on its face
	if (card.fluxOn && card.sheets > 1 && card.doors && d3d.snowCardDoorsEffect != kNullEffectID && !card.doorAside)
	{
		card.doorAside = MakeTarget(device, card.cellsX, TallRows());
		LogString(std::string("AvPx card material: water under cover: the doors' cells are on the card") + (card.doorAside ? ": an open door's water falls to the ground under it"
			: ", but the card wouldn't make the pass's picture, so an open door's water stays on its faces"));
	}

	Kept kept;

	if (!Keep(device, kept))
	{
		PutBack(device, kept);
		return;
	}

	bool done = true;

	// the level's own ground until the movers' tops raise it this frame (AvPxSnowCard_CellsNow)
	card.cells = card.cellsLevel;

	// the movers' top (read against the level's own cells), the ground raised to it, then their slice and this frame's widths, once a frame before the steps
	// (MoversTopFrame, AvPxSnowCard_CellsNow and MoversFrame say when they are not drawn)
	card.moversTopDrawn = MoversTopFrame();
	AvPxSnowCard_CellsNow(card.moversTopDrawn);
	card.moversDrawn = MoversFrame();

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
	// (snowCardRead.psh: whether a pool may stand in each cell), from the water as it stands now. Every sheet in the one draw
	float const askTheSecond = (card.readTwo && card.fluxOn && card.next) ? 1.0f : 0.0f;
	float const firstRing[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	// (the second ring also writes THE GHOSTS, the first sheet's cells across each way in, into the rows of a sheet under a cover: snowCardRead.psh; only into
	// a picture of four numbers, and only with the table of neighbours)
	float const askTheGhosts = (askTheSecond > 0.5f && card.sheets > 1 && card.ghosts) ? 1.0f : 0.0f;
	float const secondRing[4] = { 1.0f, askTheSecond, askTheGhosts, 0.0f };
	done = done && Pass(d3d.snowCardReadEffect, card.scratch, { { 0, card.state }, { 1, card.cells } }, 2, firstRing, 1)
		&& Pass(d3d.snowCardReadEffect, card.read, { { 0, card.scratch }, { 1, card.cells }, { 2, card.state }, { 3, card.next }, { 4, card.ghosts } }, 2, secondRing, 1);
	card.readMade = done;

	// THE FLOW THE DRAWING READS (snowCardFlow.psh): each cell's net outflow in the last step, and the GHOSTS' from the first sheet (asked as the read picture's
	// are, so the two pictures always name the same cells). A card that can't make the picture, or a folder without the pass: the water is drawn all still, said once
	card.flowMade = false;

	if (done && card.fluxOn && !card.flowRefused)
	{
		if (!card.flow) { card.flow = MakeTarget(device, card.cellsX, TallRows(), D3DFMT_A32B32G32R32F); }

		if (d3d.snowCardFlowEffect == kNullEffectID || !card.flow)
		{
			card.flowRefused = true;
			LogString(std::string("AvPx card material: the water's flow is not read by the drawing (") + (d3d.snowCardFlowEffect == kNullEffectID ? "snowCardFlow.psh didn't load" : "the card wouldn't make its picture")
				+ "): the water is drawn all still");
		}
		else
		{
			float const ask[4] = { askTheGhosts, 0.0f, 0.0f, 0.0f };

			card.flowMade = Pass(d3d.snowCardFlowEffect, card.flow, { { 0, card.flux }, { 1, card.cells }, { 2, card.ghosts } }, 1, ask, 1);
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
			float numbers[22][4] = {};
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
			numbers[2][3] = TallRows() > 0 ? 1.0f / (float)TallRows() : 0.0f;   // (1 over the card's pictures' ROWS: they hold every sheet, and the waves read one, below)
			// THE SHEET THE WAVES LIE ON (snowCardWaves.psh Sheet, c22): the player's (AvPxBuildUpCard wavesSheet), when the card holds it; else the first, and no body
			// pushes. WHEN IT CHANGES the first step taken after compares the two sheets' water a texel at a time (WavesKeptAcrossTheChange): a doorway's pool keeps its
			// ripples, other water starts at rest. The change waits for a step TAKEN (a frame may take none), and compares the sheet of the last step taken with the newest
			// (water_tall.h AvPxTall_WavesSheetsForAStep: which rows, whether to compare, whether to start again; its rows in tests/water_tall_test.cpp)
			AvPxTallWavesSheets const wavesSheets = AvPxTall_WavesSheetsForAStep(card.cellsZ, card.sheets, inputs.wavesSheet, card.wavesSheetStepped, card.wavesStarted);
			bool const wavesSheetHeld = wavesSheets.held;
			int const wavesSheetNow = wavesSheetHeld ? inputs.wavesSheet : 0;

			if (wavesSheets.restart)
			{
				card.wavesStarted = false;   // (the sheet they lay on is no longer the card's: nothing to compare, so they start again at rest)
			}

			numbers[21][0] = wavesSheets.now;
			numbers[21][1] = wavesSheets.was;
			numbers[21][2] = wavesSheets.changed ? 1.0f : 0.0f;
			size_t const bodies = !wavesSheetHeld ? 0u : (inputs.bodies.size() < (size_t)kAvPxCardMostBodies ? inputs.bodies.size() : (size_t)kAvPxCardMostBodies);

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
					wavesDone = Pass(d3d.snowCardWavesEffect, card.waves[f], { { 0, card.waves[1 - f] }, { 1, card.state }, { 2, card.cells } }, 1, &numbers[0][0], 22, card.wavesSize, card.wavesSize);
				}

				numbers[3][2] = 0.0f;
				card.wavesStarted = wavesDone;
				card.wavesNow = 0;
				card.wavesSheetStepped = wavesSheetNow;   // (made at rest on the sheet they lie on now)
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
				wavesDone = Pass(d3d.snowCardWavesEffect, card.waves[1 - card.wavesNow], { { 0, card.waves[card.wavesNow] }, { 1, card.state }, { 2, card.cells } }, 1, &numbers[0][0], 22, card.wavesSize, card.wavesSize);

				if (wavesDone)
				{
					card.wavesNow = 1 - card.wavesNow;

					// (a step ran with the change: the waves lie on the new sheet now, and the steps after it compare nothing)
					if (numbers[21][2] > 0.5f)
					{
						card.wavesSheetChanges++;

						if (card.wavesSheetChanges <= 8)
						{
							LogString("AvPx card material: the waves bodies make moved from sheet " + std::to_string(card.wavesSheetStepped) + " to sheet " + std::to_string(wavesSheetNow) +
							          " (change " + std::to_string(card.wavesSheetChanges) + "; the first 8 are said): where the water is the same, by its level, they go on; elsewhere they start at rest");
						}

						card.wavesSheetStepped = wavesSheetNow;
						numbers[21][1] = numbers[21][0];
						numbers[21][2] = 0.0f;
					}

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

	// (a run that counts the waves every N frames, -dev -rendercardwavescount=N: a developer's read-back, beside the probe's beat)
	int const wavesEvery = AvPxCardMaterial_WavesCountAsked();

	if (wavesEvery >= 10 && wavesEvery <= 300 && inputs.water && (card.frames % (long long)wavesEvery) == 0)
	{
		TellWaves(device);
	}
}

namespace
{
	// THE WAVES BODIES MAKE, COUNTED, for a run that measures them (the waves on the water at the player's feet): how many texels of their picture stand off
	// their water's level by more than half a millimetre, the most, and the sheet they lie on. A developer's read-back: asked by the probe's tell (below) and,
	// with -dev -rendercardwavescount=N, every N frames (card_material.h)
	void TellWaves(LPDIRECT3DDEVICE9 device)
	{
		std::vector<float> waves;

		if (!device || !card.wavesStarted || !card.waves[card.wavesNow] || card.wavesSize <= 0)
		{
			return;
		}

		if (!ReadBack(device, card.waves[card.wavesNow], card.wavesSize, card.wavesSize, 4, &waves))
		{
			LogString("AvPx water waves: not told: their picture could not be read back");
			return;
		}

		long long moved = 0;
		float most = 0.0f;

		for (size_t i = 0; i + 3u < waves.size(); i += 4u)
		{
			float const off = waves[i];

			if (IsRealNumberFrom((double)off, -1.0e4, 1.0e4) && std::fabs(off) > 0.5f)
			{
				moved++;
				most = std::max(most, std::fabs(off));
			}
		}

		LogString("AvPx water waves: " + std::to_string(moved) + " of " + std::to_string((long long)card.wavesSize * (long long)card.wavesSize) +
		          " texels stand off their water's level by over half a millimetre, the most " + std::to_string(most) + " mm; they lie on sheet " +
		          std::to_string(card.wavesSheetStepped) + " (" + std::to_string(card.wavesSheetChanges) + " sheet changes so far)");
	}
}

// THE DEVELOPER'S MEASURE (avpx_data.h; water_flow_tell.h has the sums and says what they are for). The one place the card's pictures are downloaded
bool AvPxSnowCard_TellWaterFlow(bool atAPlace, double atX, double atZ)
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	AvPxBuildUpCard const &inputs = AvPxBuildUpCardInputs;

	if (!AvPxSnowCard_On() || !device || !inputs.made || !inputs.water || !card.fluxOn || !card.started || !card.state || !card.flux || AvPxBuildUpModules.size() != 1)
	{
		LogString("AvPx water flow: nothing to measure: no water with a flux on the card this level, or it has not started");
		return false;
	}

	// (the card's pictures are tall and hold every sheet: copied off whole, and each sheet's numbers taken out for the sums: water_tall.h)
	// (as many sheets as the card steps and the level's own lists hold)
	int const sheets = (card.sheets > 1 && (int)inputs.cells.size() >= card.sheets && inputs.next.size() == inputs.cells.size()) ? card.sheets : 1, rows = TallRows();
	std::vector<float> water, flux;
	AvPxFlowSheets held;
	bool taken = ReadBack(device, card.state, card.cellsX, rows, 1, &water) && ReadBack(device, card.flux, card.cellsX, rows, 4, &flux);

	for (int s = 0; taken && s < sheets; s++)
	{
		std::vector<float> sheetsWater, sheetsFlux;

		taken = AvPxTall_Take(water, card.cellsX, card.cellsZ, card.sheets, s, 1u, &sheetsWater) && AvPxTall_Take(flux, card.cellsX, card.cellsZ, card.sheets, s, 4u, &sheetsFlux);
		held.cells.push_back(inputs.cells[(size_t)s]);
		held.next.push_back(inputs.next[(size_t)s]);
		held.water.push_back(sheetsWater);
		held.flux.push_back(sheetsFlux);
	}

	if (!taken)
	{
		LogString("AvPx water flow: the card did not give its water back (a picture of another size or format, or the copy refused): nothing measured");
		return false;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	double const cellMm = (double)inputs.cellMm, stepSeconds = (double)inputs.stepSeconds;
	AvPxFlowTotals totals;

	if (!AvPxFlow_Measure(card.cellsX, card.cellsZ, cellMm, stepSeconds, (double)inputs.addedPerStep, (double)inputs.backKeeps, held, &totals))
	{
		LogString("AvPx water flow: the card's pictures and the level's map are not one size: nothing measured");
		return false;
	}

	LogString("AvPx water flow: measured after " + std::to_string(card.steps) + " steps of " + AvPxFlow_Number(stepSeconds, 4) + " s (the developer's measure: the card's water and flux copied off it once)");

	for (std::string const &line : AvPxFlow_Lines(totals, card.cellsX, cellMm, (double)m.originX, (double)m.originZ))
	{
		LogString(line);
	}

	// each sheet by itself (with the level's own floors there are up to eight): what it holds, and what passes between two sheets now
	for (std::string const &line : AvPxFlow_SheetLines(card.cellsX, card.cellsZ, cellMm, stepSeconds, held))
	{
		LogString(line);
	}

	// the water sources and drains: what each pours or takes at this instant from the same copy, and the balance against the water's change since the last tell (water_flow_tell.h AvPxFlow_TapLines)
	static AvPxFlowTapMemory tapsBefore;

	for (std::string const &line : AvPxFlow_TapLines(card.cellsX, card.cellsZ, cellMm, stepSeconds, (long long)card.steps, inputs.version, held, totals, AvPxWaterTaps::LaidNow().asked, AvPxWaterTaps::LaidNow().laid, &tapsBefore))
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

			for (std::string const &line : AvPxFlow_PlaceLines((int)inX, (int)inZ, card.cellsX, card.cellsZ, cellMm, stepSeconds, held))
			{
				LogString(line);
			}

			// the body of water the probe stands in, and what flows into it and out of it (the same lists as held)
			for (std::string const &line : AvPxFlow_BodyLines((int)inX, (int)inZ, card.cellsX, card.cellsZ, cellMm, stepSeconds, (double)inputs.addedPerStep, held))
			{
				LogString(line);
			}

			// and the pictures the drawing reads there, when they hold four numbers a cell (the second number and the ghost's mark: snowCardRead.psh)
			std::vector<float> read;
			std::vector<std::vector<float> > reads((size_t)sheets);
			bool readTaken = card.readTwo && card.readMade && ReadBack(device, card.read, card.cellsX, rows, 4, &read);

			for (int s = 0; readTaken && s < sheets; s++)
			{
				readTaken = AvPxTall_Take(read, card.cellsX, card.cellsZ, card.sheets, s, 4u, &reads[(size_t)s]);
			}

			if (readTaken)
			{
				for (std::string const &line : AvPxFlow_ReadLines((int)inX, (int)inZ, card.cellsX, card.cellsZ, reads))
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

	TellWaves(device);

	return true;
}

IDirect3DTexture9 *AvPxSnowCard_Trail()
{
	return (AvPxSnowCard_On() && card.trailMade) ? card.trail[card.trailNow] : nullptr;
}

// THE LITTLE MAP, after the snow and the drips are drawn (d3d_render.cpp; -dev -renderminimap, or with -rendersnowcard): the level's snow from above in
// the screen's top-left corner, the player a yellow dot, the trails' window under it. With the card on, the card's snow, checked against the
// processor's (sent as data; with what is still in the air over the lips counted as landed, as the card lands it at once): red where the card has more,
// blue where less (snowCardCheck.psh). Without the card, the processor's snow
void AvPxSnowCard_DrawCheck()
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	AvPxBuildUpCard const &inputs = AvPxBuildUpCardInputs;

	bool const waterView = inputs.water;   // WATER: the card's depth by intensity, no twin to check against (card_material.h)

	if (!AvPxSnowMap_On() || !device || AvPxBuildUpModules.size() != 1 || !inputs.made || inputs.cellsX < 1 || inputs.cellsZ < 1
		|| !AvPxBuildUpCard_ListsWhole(inputs) || !Ready(device, inputs))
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
	// THE BOX ASKED, -dev -renderminimapsize= (fluid_minimap.h): the map's size comes from it in place of the thirds above and the flow view's three times (one
	// panel: the most pixels a cell that fit, by the grid's own rule; more panels are laid in the box below)
	int boxWidth = 0, boxHeight = 0;
	bool const sized = AvPxFluidMinimap_Box((int)screen.Width, (int)screen.Height, AvPxFluidMinimap_SizeAsked(), &boxWidth, &boxHeight);

	if (sized)
	{
		AvPxFluidMinimap one;

		scale = AvPxFluidMinimap_Lay(16, 16, boxWidth, boxHeight, card.cellsX, card.cellsZ, 1, 8, &one) ? one.scale : scale;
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
	seam.ScreenScissorOn(true);
	// (the pictures shown are tall: snowCard.fxh Tall; c7: which sheet's rows the view shows)
	float const tallRows = (float)TallRows();
	float const tall[4] = { (float)(card.cellsZ + 1), (float)card.sheets, tallRows, tallRows > 0.0f ? 1.0f / tallRows : 0.0f };
	float const firstSheet[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, noLabel[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	seam.ScreenConstants(0, size, 1);
	seam.ScreenConstants(kTallRegister, tall, 1);
	seam.ScreenConstants(5, check, 1);
	seam.ScreenConstants(8, noLabel, 1);   // (c8: no number written, but on a sheet's panel)

	// THE WATER'S SHEETS, EVERY ONE (fluid_minimap.h): with more than one sheet on the card, each sheet is a panel of its own, the first to the last in reading
	// order, inside the box asked (-renderminimapsize=, above), or else the rectangle the first sheet and the second beside it took (two maps' width and the 8
	// pixels between them, held to the screen; one map's height), each panel as large as they all fit. Each is the sheet's water the same way (its depth by intensity, on its own cells), so the water under a
	// bridge, in a room or on a lower storey can be seen from above; its number is written on it, and the yellow dot is on the panel of the sheet the eye is in
	// (the look under the water's own ask: water_under_cover.h AvPxPlaceAsk_OfABody; none known: the first). The snow's map, and water on one sheet, is the one panel
	AvPxFluidMinimap grid;
	int const gridWidth = sized ? boxWidth : std::min(2 * (int)width + 8, (int)screen.Width - 32), gridHeight = sized ? boxHeight : (int)height;
	bool const gridded = waterView && withCard && card.sheets > 1 && AvPxFluidMinimap_Lay(16, 16, gridWidth, gridHeight, card.cellsX, card.cellsZ, card.sheets, 8, &grid);

	if (gridded)
	{
		int eyeSheet = Global_VDB_Ptr ? AvPxBuildUp_WaterSheetAt((double)Global_VDB_Ptr->VDB_World.vx, (double)Global_VDB_Ptr->VDB_World.vy, (double)Global_VDB_Ptr->VDB_World.vz, AvPxPlaceAsk_OfABody()) : -1;

		eyeSheet = eyeSheet >= 0 && eyeSheet < card.sheets ? eyeSheet : 0;

		for (int s = 0; s < card.sheets && (size_t)s < grid.panels.size(); s++)
		{
			AvPxFluidMinimapPanel const &panel = grid.panels[(size_t)s];
			RECT const panelPart = { panel.left, panel.top, panel.right, panel.bottom };
			float const sheetShown[4] = { (float)s, 0.0f, 0.0f, 0.0f };
			float const youHere[4] = { you[0], you[1], you[2], s == eyeSheet ? you[3] : 0.0f };
			float label[4];

			AvPxFluidMinimap_Label(panel, s, label);   // (its number, written by the shader in this same draw: fluid_minimap.h says why not as text)

			seam.ScreenScissorPart(panelPart);
			seam.ScreenConstants(4, panel.corner, 1);
			seam.ScreenConstants(6, youHere, 1);
			seam.ScreenConstants(7, sheetShown, 1);
			seam.ScreenConstants(8, label, 1);
			seam.ScreenPicture(0, card.state);
			seam.ScreenPicture(1, card.state);
			seam.ScreenPicture(2, card.cells);
			seam.ScreenRectangle();
			seam.ScreenStopReading(3);
		}

		seam.ScreenConstants(7, firstSheet, 1);
		seam.ScreenConstants(8, noLabel, 1);
	}
	else
	{
		seam.ScreenScissorPart(part);
		seam.ScreenConstants(4, corner, 1);
		seam.ScreenConstants(6, you, 1);
		seam.ScreenConstants(7, firstSheet, 1);
		seam.ScreenPicture(0, withCard ? card.state : card.twin);   // without the card, the processor's against itself: grey, never red or blue
		seam.ScreenPicture(1, waterView ? card.state : card.twin);
		seam.ScreenPicture(2, card.cells);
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
			// (the trails' window is a picture with no sheets: its own rows)
			float const trailTall[4] = { (float)(trailSize + 1), 1.0f, (float)trailSize, 1.0f / (float)trailSize };
			seam.ScreenConstants(0, trailSizes, 1);
			seam.ScreenConstants(kTallRegister, trailTall, 1);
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

		// (and with more than one sheet, where each sheet's panel lies: the same rule for a cell's pixel, each panel's own left and top, at the grid's pixels a cell)
		if (gridded)
		{
			std::string panels;

			for (size_t s = 0; s < grid.panels.size(); s++)
			{
				panels += std::string(s ? "; " : "") + "sheet " + std::to_string(s) + " x " + std::to_string(grid.panels[s].left) + " to " + std::to_string(grid.panels[s].right) + ", y " + std::to_string(grid.panels[s].top) + " to " + std::to_string(grid.panels[s].bottom);
			}

			LogString("AvPx card material: the water's little map shows its " + std::to_string(card.sheets) + " sheets as a grid of " + std::to_string(grid.columns) + " by " + std::to_string(grid.rows) + " panels, " + std::to_string(grid.scale) + " pixels a cell: " + panels);
		}
	}

	seam.ScreenScissorOn(false);
	PutBack(device, kept);
}

#endif   // USE_D3D9
