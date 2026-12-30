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
#include "card_window.h"      // a window of the map sent again in place, and the water re-placed (the movers made part of the map)
#include "platform_time.h"    // Platform_Ticks: the windows' frames timed for the log
#include "water_taps.h"       // the water sources and drains: whether the level's picture holds any (AvPxWaterTaps::Any)
#include "real_numbers.h"     // IsRealNumberFrom, by the bits (the game is built with /fp:fast): the waves read back by the probe
#include "shadow_shoot_sums.h" // Shoot_HalfFloat: a 16-bit float of a picture read back widened (its rows in tests/shadow_shoot_test.cpp)
#include "water_under_cover.h" // the ghosts' sources: which cell each cell with no floor on its sheet is the copy of
#include "flood_snow_view.h"  // kFloodSnowMostCellsAside
#include "module.h"   // what kshape.h needs first
#include "kshape.h"   // the view (Global_VDB_Ptr): the player's place on the little map
#include "fluid_minimap.h"   // the little map's grid: every sheet of the water as a panel of its own, its number written on it

extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;   // the view: where the eye is

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

namespace
{
	int const kMostStartAgainSteps = 1800;   // a start again takes at most this many steps on top of the seed (a minute, at 30 steps a second)
	int const kMostTrailSize = 1024;         // the trails' window, texels a side at most (the build-up's is 512)
	uint32_t const kTallRegister = 60;       // where every pass finds the tall picture's own numbers (snowCard.fxh Tall: past the doors' 32 registers)

	// (the tall picture's sums are made for maps to this size: a larger map than they fit would have no pictures at all)
	static_assert(kFloodSnowMostCellsAside <= kAvPxTallMostCellsAside, "the build-up makes no map larger than the tall picture lays out");

	// A PICTURE THE PROCESSOR FILLS IS TWO: the card's own, which every pass and every drawing reads, and its copy in plain memory, the only one written here (Lay). What is
	// written is then copied to the card's own, the part that changed alone (CopyToTheCard). WHY: Direct3D's own managed pictures did both at once and cost the card about
	// 1 ms a frame when a door moved; a part's copy costs under a fifth of it (measured 2026-12-30). A LOST DEVICE takes the card's own and leaves the copy, which holds
	// everything written so far: the picture is put back whole from it (PutTheSentBack). Used where a picture is read, it is the card's own (none: nullptr)
	struct SentPicture
	{
		IDirect3DTexture9 *onCard = nullptr;
		IDirect3DTexture9 *kept = nullptr;

		operator IDirect3DTexture9 *() const { return onCard; }
	};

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
		SentPicture cells;   // sent: open, share, hold, ground (A32B32G32R32F)
		SentPicture lips;    // sent: the lips' table (A32B32G32R32F)
		SentPicture next;    // sent, for the water's flux alone: the table of neighbours (A32B32G32R32F; AvPxBuildUpCard next), else none
		SentPicture landings; // sent with it: each cell's LANDINGS (snowCardFall.psh: the cells whose water falls here by a fall of its own, and the
		                                      // side each sends on). No level's table has such a fall yet: every cell's is "none"
		// THE SHEETS (water under cover: water_under_cover.h; water_tall.h THE TALL PICTURE). Every picture here that holds the map, sent or on the card alone, is
		// TALL: it holds every sheet, the ground under the sky first and the ground under a deck or a roof after it, with an empty row between. One sheet for
		// snow, for water on a level with no cover, and where the card won't make the taller pictures for this level's map (said once a level: the water then
		// stays under the sky)
		int sheets = 1;                       // the sheets the pictures made now hold
		unsigned sheetsRefusedFor = 0;        // the build-up's version (a level's map) the card wouldn't make more than one sheet's pictures for (0: none)
		// THE DOORS' CELLS (snowCardDoors.psh): sent, one number a cell (AvPxBuildUpCard doors), when the level has any; and a picture on the card alone that the
		// pass writes into, then changed places with the fallen water (like for like: R32F, the tall picture's size)
		SentPicture doors;
		// THE GHOSTS' SOURCES (snowCardRead.psh, snowCardFlow.psh): sent, one number a cell: the name of the cell it is the copy of, or none
		SentPicture ghosts;
		IDirect3DTexture9 *doorAside = nullptr;
		// THE WATER SOURCES AND DRAINS (snowCardTaps.psh; water_taps.h): sent, four numbers a cell (AvPxBuildUpCard taps), only when the level has a source or a drain; and a
		// picture on the card alone that the pass writes into, then changed places with the fallen water (like for like: R32F, the tall picture's size)
		SentPicture taps;
		IDirect3DTexture9 *tapAside = nullptr;
		bool tapsSaidOff = false;             // the log has said why the taps do nothing on this card (said once)
		// THE WATER'S STEP KEEPS EACH PAIR'S FLOW (water_step.h): before each step a small pass writes what each cell knows of its four pairs
		// (snowCardPairs.psh): their flows of the last step, and their kinds (each kind's number is the water standing at the pair, over 0 for a wet pair
		// and under 0 for a fall: the step takes a pair's speed from it), a picture each (A32B32G32R32F, on the card alone). Made with the flux's picture
		IDirect3DTexture9 *pairs = nullptr, *kinds = nullptr;
		// THE WAYS' WIDTHS (sent with the table, four numbers a cell as it is: the share of its side each way has): the step sends through them (snowCardFlux.psh)
		SentPicture widths;
		// THE WAYS' WIDTHS WITH NO MOVER (sent with the widths, the same layout; snowCardFlux.psh s7): a side narrower now is a gap a mover narrows, and squirts.
		// None when the build-up gives none: the flux then takes this step's widths for them, so nothing is narrowed
		SentPicture widthsLevel;
		// THE WINDOWS (card_window.h; avpx_weather_buildup.h AvPxCardWindow): when a mover moves, the map's maker makes the cells it covers again and says which.
		// Ready writes those texels into the sent pictures above IN PLACE and lets go of nothing, so the water stays. What the steps need of them is drawn before
		// this frame's steps (WindowsBeforeTheSteps): the flux over them put at rest, and the water re-placed by their moves. Kept here from Ready until then
		int levelSheets = 0;                  // the level's own sheets when its pictures were made (a map of more or fewer is made again whole)
		std::vector<AvPxCardWindow> windowsTaken;   // this frame's windows, sent (more than kAvPxCardMostWindows came as one window over the whole map)
		bool movesTaken = false;              // this frame's moves were sent into the moves picture over them
		SentPicture moves;   // sent (A32B32G32R32F): for each place, the names of up to three places whose water it takes, and in a 1 where it keeps its
		                                      // own (snowCardMoves.psh); every texel takes none and keeps its own, but over a frame's windows while their moves are drawn
		bool windowsFailed = false;           // a window could not be written: the map is made again whole at the next frame (said each time)
		// THE WIDTHS THE LAST STEP SENT THROUGH (snowCardFlux.psh s6: each pair's kept flow is read over them): a copy of the ways' widths on the card alone
		// (A32B32G32R32F), made with the flux. A window writes the widths in place before the frame's steps, so the copy still holds the last step's; after the
		// next step it is copied again (snowCardCopy.psh). With no copy (none made, or no copy pass) the flux reads this step's widths for both
		IDirect3DTexture9 *widthsLast = nullptr;
		bool widthsLastBehind = false;        // the widths changed since the copy was made: it is made again after the next step
		bool movesSaidOff = false;            // the log has said why no water is re-placed (once)
		long long windowsSent = 0, windowFrames = 0, movesSent = 0, movesRefused = 0, windowsNotWritten = 0;   // for the log (not written: the map made again whole)
		double windowStageMs[7] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };   // and by stage: sound, table, widths, taps, doors, ghosts, the rest (the log's line)
		double windowSendMs = 0.0;   // of the windows' time, only the laying of their texels and the writing of them into the pictures: what a window made ready beforehand would still cost
		double windowMs = 0.0, windowMostMs = 0.0;   // the processor's time of the windows' frames (the lists made again and their texels written), for the log
		// THE FLOW THE DRAWING READS (snowCardFlow.psh), on the card alone, made each frame after the steps from the flux of the last step: each cell's net
		// outflow along x and z, and a GHOST's cell holds the first sheet's (the join: snowPools.fxh)
		IDirect3DTexture9 *flow = nullptr;
		bool flowMade = false;                // it holds this frame's
		bool flowRefused = false;             // the pass or its picture is not there (said once): the water is drawn all still
		SentPicture twin;    // sent: the processor's snow, for the check (R32F)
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
		SentPicture trailTwin;
		unsigned trailTwinVersion = 0xFFFFFFFFu;
		long long stamps = 0, stampsOff = 0;  // presses drawn, and left out for lying off the window or the map (for the log)
	};

	Card card;

	// Every sent picture of the card. A new one is added here too, or a lost device would take it for good (tests/card_sent_sound_test.cpp holds the list to the fields)
	std::array<SentPicture *, 12> AllSent(Card &c)
	{
		return { { &c.cells, &c.lips, &c.next, &c.widths, &c.widthsLevel, &c.landings, &c.taps, &c.doors, &c.ghosts, &c.moves, &c.twin, &c.trailTwin } };
	}

	// A sent picture let go of, the card's own and its copy
	void LetGoOf(SentPicture &p)
	{
		if (p.onCard) { p.onCard->Release(); }
		if (p.kept) { p.kept->Release(); }
		p = SentPicture();
	}

	void ReleaseOnCardAlone(Card &c)
	{
		if (c.state) { c.state->Release(); c.state = nullptr; }
		if (c.scratch) { c.scratch->Release(); c.scratch = nullptr; }
		if (c.read) { c.read->Release(); c.read = nullptr; }
		if (c.shed) { c.shed->Release(); c.shed = nullptr; }
		if (c.flux) { c.flux->Release(); c.flux = nullptr; }
		if (c.widthsLast) { c.widthsLast->Release(); c.widthsLast = nullptr; }
		c.widthsLastBehind = false;
		c.fluxOn = false;
		if (c.pairs) { c.pairs->Release(); c.pairs = nullptr; }
		if (c.kinds) { c.kinds->Release(); c.kinds = nullptr; }
		if (c.doorAside) { c.doorAside->Release(); c.doorAside = nullptr; }
		if (c.tapAside) { c.tapAside->Release(); c.tapAside = nullptr; }
		if (c.flow) { c.flow->Release(); c.flow = nullptr; }
		c.flowMade = false;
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

		for (SentPicture *const p : AllSent(c))
		{
			LetGoOf(*p);
		}

		c.windowsTaken.clear();
		c.movesTaken = false;
		c.windowsFailed = false;
		c.levelSheets = 0;
		c.inputsVersion = 0;
		c.twinVersion = 0xFFFFFFFFu;
		c.trailTwinVersion = 0xFFFFFFFFu;
		c.cellsX = c.cellsZ = 0;
		c.sheets = 1;
		c.trailSize = 0;
	}

	// THE LOST DEVICE'S HOOK (device_reset_hooks.h): what lives on the card alone is let go before the reset, the sent pictures' own on
	// the card with it (their copies in plain memory stay: SentPicture). The snow is started again at the next frame.
	void ReleaseForReset(void *cardItself)
	{
		Card *const c = (Card *)cardItself;

		if (c->state || c->read)
		{
			c->startsAgain++;
		}

		ReleaseOnCardAlone(*c);

		for (SentPicture *const p : AllSent(*c))
		{
			if (p->onCard)
			{
				p->onCard->Release();
				p->onCard = nullptr;
			}
		}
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

	// THE ONE WRITE INTO A SENT PICTURE: down rows of across texels of `numbers` 32-bit numbers each (1 or 4), from `from` row by row, into the picture `into`
	// (all of it when band is null; else that band of it). EVERY NUMBER IS LOOKED AT AS IT GOES IN (card_sent_sound.h: the numbers come from the level's file,
	// which is input from outside): a texel holding a number that is none, endless or past the largest anything sent can be gets noCell: that picture's own
	// numbers for a cell that is not there. *laid is added the texels that were. THIS IS THE ONLY PLACE this file opens a picture to write, so no pass and no
	// drawing can read such a number from a sent picture (tests/card_sent_sound_test.cpp reads this file for that). False when the card won't open it, or gives
	// a row shorter than the picture's (nothing is written past what the card gave). WHAT IS COPIED IS HELD TO WHAT IS OPENED, here at the write whatever the
	// caller worked out: the rows and texels are the band's own height and width, the band lies inside the picture, and with no band they are the picture's own;
	// the picture is of numbers 32-bit numbers a texel. Else nothing is opened
	bool Lay(IDirect3DTexture9 *into, RECT const *band, size_t across, size_t down, int numbers, const float *from, const float *noCell, long long *laid)
	{
		D3DSURFACE_DESC is;
		D3DLOCKED_RECT locked;

		if (!into || (numbers != 1 && numbers != 4) || across < 1 || down < 1 || !from || !noCell || !laid || FAILED(into->GetLevelDesc(0, &is))
			|| is.Format != (numbers == 4 ? D3DFMT_A32B32G32R32F : D3DFMT_R32F))
		{
			return false;
		}

		bool const fitsTheBand = band ? (band->left >= 0 && band->top >= 0 && band->right <= (LONG)is.Width && band->bottom <= (LONG)is.Height && band->right > band->left
			&& band->bottom > band->top && (size_t)(band->right - band->left) == across && (size_t)(band->bottom - band->top) == down) : (across == (size_t)is.Width && down == (size_t)is.Height);

		if (!fitsTheBand || FAILED(into->LockRect(0, &locked, band, 0)))
		{
			return false;
		}

		size_t const row = across * (size_t)numbers;
		bool const fits = locked.pBits && locked.Pitch > 0 && (size_t)locked.Pitch >= row * sizeof(float);

		for (size_t r = 0; fits && r < down; r++)
		{
			float *const to = (float *)((uint8_t *)locked.pBits + r * (size_t)locked.Pitch);

			memcpy(to, from + r * row, row * sizeof(float));
			*laid += AvPxSent_LayNoCell(to, across, numbers, noCell, nullptr);
		}

		into->UnlockRect(0);
		return fits;
	}

	// THE ONE COPY FROM PLAIN MEMORY TO THE CARD: a sent picture's copy into the card's own, the part `band` of it alone, or all of it with none. False, and nothing
	// copied, unless both are there, of one size and kind, and the part lies inside them; or when the card refuses
	bool CopyToTheCard(LPDIRECT3DDEVICE9 device, SentPicture const &p, RECT const *band)
	{
		D3DSURFACE_DESC kept, own;

		if (!device || !p.kept || !p.onCard || FAILED(p.kept->GetLevelDesc(0, &kept)) || FAILED(p.onCard->GetLevelDesc(0, &own))
			|| kept.Width != own.Width || kept.Height != own.Height || kept.Format != own.Format)
		{
			return false;
		}

		if (band && (band->left < 0 || band->top < 0 || band->right <= band->left || band->bottom <= band->top || band->right > (LONG)own.Width || band->bottom > (LONG)own.Height))
		{
			return false;
		}

		IDirect3DSurface9 *from = nullptr, *to = nullptr;
		POINT const at = { band ? band->left : 0, band ? band->top : 0 };
		bool const done = SUCCEEDED(p.kept->GetSurfaceLevel(0, &from)) && SUCCEEDED(p.onCard->GetSurfaceLevel(0, &to)) && SUCCEEDED(device->UpdateSurface(from, band, to, &at));

		if (from) { from->Release(); }
		if (to) { to->Release(); }
		return done;
	}

	// THE CARD'S OWN of a sent picture made, and filled whole from its copy: when it is first sent, and after a lost device. True with nothing to do for one that
	// stands. False, with none on the card, when there is no copy or the card won't make or fill it
	bool PutOnTheCard(LPDIRECT3DDEVICE9 device, SentPicture &p)
	{
		D3DSURFACE_DESC is;

		if (p.onCard)
		{
			return true;
		}

		if (!p.kept || FAILED(p.kept->GetLevelDesc(0, &is)) || FAILED(device->CreateTexture(is.Width, is.Height, 1, 0, is.Format, D3DPOOL_DEFAULT, &p.onCard, NULL)))
		{
			p.onCard = nullptr;
			return false;
		}

		if (!CopyToTheCard(device, p, nullptr))
		{
			p.onCard->Release();
			p.onCard = nullptr;
			return false;
		}

		return true;
	}

	// AFTER A LOST DEVICE: every sent picture whose own on the card went with it, put back from its copy. How many were; *all false when one could not be
	int PutTheSentBack(LPDIRECT3DDEVICE9 device, bool *all)
	{
		int back = 0;

		*all = true;

		for (SentPicture *const p : AllSent(card))
		{
			if (p->kept && !p->onCard)
			{
				bool const there = PutOnTheCard(device, *p);

				back += there ? 1 : 0;
				*all = *all && there;
			}
		}

		return back;
	}

	// A sent picture of x by z texels of `numbers` 32-bit numbers each (1 or 4), made and filled from from (x by z by numbers of them, row by row) by the one
	// write above, which looks at every number as it goes in (*laid is added the texels laid as no cell). THIS IS THE ONLY WAY a picture of 32-bit numbers is
	// made to be sent to the card; the map's own lists are made sound together before they come here (Ready, below)
	SentPicture Send(LPDIRECT3DDEVICE9 device, int x, int z, int numbers, const float *from, const float *noCell, long long *laid)
	{
		SentPicture made;

		if ((numbers != 1 && numbers != 4) || x < 1 || z < 1 || !from || !noCell || !laid)
		{
			return SentPicture();
		}

		if (FAILED(device->CreateTexture((UINT)x, (UINT)z, 1, 0, numbers == 4 ? D3DFMT_A32B32G32R32F : D3DFMT_R32F, D3DPOOL_SYSTEMMEM, &made.kept, NULL)))
		{
			return SentPicture();
		}

		if (!Lay(made.kept, nullptr, (size_t)x, (size_t)z, numbers, from, noCell, laid) || !PutOnTheCard(device, made))
		{
			LetGoOf(made);
			return SentPicture();
		}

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
	// texels that were. No picture when a list is not the map's size, the map does not fit, or the card won't take the picture
	// (namesMayBeFalls: the table of neighbours, where a number under -1 is a fall of its own and keeps its mark on the name: water_tall.h)
	SentPicture SendTall(LPDIRECT3DDEVICE9 device, std::vector<std::vector<float> const *> const &lists, size_t numbersACell, std::vector<float> const &filler, unsigned names,
		const float *noCell, long long &laid, bool namesMayBeFalls = false)
	{
		std::vector<float> tall;
		int sheet = 0;

		if (!noCell || numbersACell != filler.size() || !AvPxTall_Start(card.cellsX, card.cellsZ, card.sheets, filler, &tall))
		{
			return SentPicture();
		}

		for (std::vector<float> const *list : lists)
		{
			if (list && sheet < card.sheets && !AvPxTall_Lay(*list, card.cellsX, card.cellsZ, card.sheets, sheet, numbersACell, &tall))
			{
				return SentPicture();
			}

			sheet++;
		}

		laid += AvPxSent_LayNoCell(tall.data(), tall.size() / numbersACell, (int)numbersACell, noCell, nullptr);

		if (names != 0u && !AvPxTall_NameThePlaces(card.cellsX, card.cellsZ, card.sheets, numbersACell, names, &tall, namesMayBeFalls))
		{
			return SentPicture();
		}

		return Send(device, card.cellsX, TallRows(), (int)numbersACell, tall.data(), noCell, &laid);
	}

	// A MAP'S WINDOW AS card_window.h TAKES IT (both ends in): false for one off this map or turned round
	bool RectOf(AvPxCardWindow const &w, AvPxCardRect *rect)
	{
		rect->x0 = w.x0;
		rect->z0 = w.z0;
		rect->x1 = w.x1;
		rect->z1 = w.z1;
		return w.x0 >= 0 && w.z0 >= 0 && w.x1 >= w.x0 && w.z1 >= w.z0 && w.x1 < card.cellsX && w.z1 < card.cellsZ;
	}

	// THE SENDER'S WINDOW FORM: a window's texels written into a picture this file already sent, in place, each sheet's band of the window by the one write
	// above (Lay), which looks at every number as it goes in, as for a picture made whole (*laid is added the texels laid as no cell). card_window.h
	// AvPxCardWindow_Texels lays the texels, a sheet after a sheet, exactly as SendTall lays the whole picture there: into the
	// picture's copy, and that band alone copied to the card's own. False, with what was written kept, when the picture is not this map's tall picture of `numbers` numbers a texel (1 or 4), the texels are
	// not the window's, or the card won't open a band
	bool SendWindow(SentPicture const &into, AvPxCardRect const &w, int numbers, std::vector<float> const &from, const float *noCell, long long *laid)
	{
		D3DSURFACE_DESC is;

		if ((numbers != 1 && numbers != 4) || !into.kept || !into.onCard || !noCell || !laid || w.x0 < 0 || w.z0 < 0 || w.x1 < w.x0 || w.z1 < w.z0 || w.x1 >= card.cellsX || w.z1 >= card.cellsZ
			|| FAILED(into.kept->GetLevelDesc(0, &is)) || is.Format != (numbers == 4 ? D3DFMT_A32B32G32R32F : D3DFMT_R32F) || is.Width != (UINT)card.cellsX || is.Height != (UINT)TallRows())
		{
			return false;
		}

		size_t const across = (size_t)(w.x1 - w.x0 + 1), down = (size_t)(w.z1 - w.z0 + 1), row = across * (size_t)numbers;

		if (from.size() != (size_t)card.sheets * down * row)
		{
			return false;
		}

		for (int s = 0; s < card.sheets; s++)
		{
			int const top = AvPxTall_FirstRow(card.cellsZ, card.sheets, s);
			RECT const band = { (LONG)w.x0, (LONG)(top + w.z0), (LONG)(w.x1 + 1), (LONG)(top + w.z1 + 1) };

			if (top < 0 || !Lay(into.kept, &band, across, down, numbers, from.data() + (size_t)s * down * row, noCell, laid) || !CopyToTheCard(card.device, into, &band))
			{
				return false;
			}
		}

		return true;
	}

	// THE MOVES PICTURE OVER THE WINDOWS (snowCardMoves.psh): each place that takes the water of others is sent their names, up to three; each place that gives
	// its own away, a 0 for it; every other texel of a window takes none and keeps its own (so with no moves, the windows are written back to none: the picture
	// put back after the moves are drawn). Made the first time it is asked for, every texel so. NOT SENT, its water staying where it was, and counted in
	// refused: a move whose names are no places of the picture (card_window.h AvPxCardWindow_TexelOfName), or a place outside every window; a fourth giver to
	// one place. Not sent and not counted: a move from a place to itself, and a place given away a second time (it gives once, to the first move's place). The
	// same rule as card_window.h AvPxCardWindow_Replace, the windows and the three aside. sent adds the moves sent. False when the picture can't be made or written
	bool MovesSend(LPDIRECT3DDEVICE9 device, std::vector<AvPxCardWindow> const &windows, std::vector<AvPxCardMove> const &moves, long long *sent, long long *refused)
	{
		std::vector<float> const keeps = { -1.0f, -1.0f, -1.0f, 1.0f };
		std::array<float, 4> const keepsOne = { { -1.0f, -1.0f, -1.0f, 1.0f } };
		long long laid = 0;

		if (!card.moves)
		{
			card.moves = SendTall(device, {}, 4u, keeps, 0u, keeps.data(), laid);

			if (!card.moves)
			{
				return false;
			}
		}

		// (whether a place's texel lies inside a window, on any sheet)
		auto inAWindow = [&](int x, int row)
		{
			int const sheet = AvPxTall_SheetOfRow(card.cellsZ, card.sheets, row);
			int const z = sheet >= 0 ? row - AvPxTall_FirstRow(card.cellsZ, card.sheets, sheet) : -1;

			for (AvPxCardWindow const &w : windows)
			{
				if (z >= 0 && x >= w.x0 && x <= w.x1 && z >= w.z0 && z <= w.z1)
				{
					return true;
				}
			}

			return false;
		};
		std::map<size_t, std::array<float, 4> > said;   // a texel (its row x the cells across + its x) a move names, and what it is sent

		for (AvPxCardMove const &m : moves)
		{
			int fx = 0, fr = 0, tx = 0, tr = 0;

			if (!AvPxCardWindow_TexelOfName(m.from, card.cellsX, card.cellsZ, card.sheets, &fx, &fr) || !AvPxCardWindow_TexelOfName(m.to, card.cellsX, card.cellsZ, card.sheets, &tx, &tr)
				|| !inAWindow(fx, fr) || !inAWindow(tx, tr))
			{
				(*refused)++;
				continue;
			}

			size_t const from = (size_t)fr * (size_t)card.cellsX + (size_t)fx, to = (size_t)tr * (size_t)card.cellsX + (size_t)tx;
			bool const givenAlready = said.count(from) != 0 && said.at(from)[3] == 0.0f;

			if (from == to || givenAlready)
			{
				continue;
			}

			std::array<float, 4> &taker = said.emplace(to, keepsOne).first->second;
			int const slot = taker[0] < 0.0f ? 0 : (taker[1] < 0.0f ? 1 : (taker[2] < 0.0f ? 2 : -1));

			if (slot < 0)
			{
				(*refused)++;   // (a fourth giver to one place: this one keeps its water)
				continue;
			}

			taker[(size_t)slot] = m.from;
			said.emplace(from, keepsOne).first->second[3] = 0.0f;
			(*sent)++;
		}

		for (AvPxCardWindow const &w : windows)
		{
			AvPxCardRect rect;
			std::vector<float> texels;

			if (!RectOf(w, &rect))
			{
				return false;
			}

			texels.reserve((size_t)card.sheets * (size_t)(w.z1 - w.z0 + 1) * (size_t)(w.x1 - w.x0 + 1) * 4u);

			for (int s = 0; s < card.sheets; s++)
			{
				size_t const top = (size_t)AvPxTall_FirstRow(card.cellsZ, card.sheets, s);

				for (int z = w.z0; z <= w.z1; z++)
				{
					for (int x = w.x0; x <= w.x1; x++)
					{
						size_t const texel = (top + (size_t)z) * (size_t)card.cellsX + (size_t)x;
						std::array<float, 4> const &v = said.count(texel) != 0 ? said.at(texel) : keepsOne;

						texels.insert(texels.end(), v.begin(), v.end());
					}
				}
			}

			if (!SendWindow(card.moves, rect, 4, texels, keeps.data(), &laid))
			{
				return false;
			}
		}

		return true;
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

		// (snowCard.fxh Tall: the rows from one sheet's first to the next's, the sheets, the picture's rows and 1 over them)
		float const rows = (float)TallRows();
		float const tall[4] = { (float)(card.cellsZ + 1), (float)card.sheets, rows, rows > 0.0f ? 1.0f / rows : 0.0f };
		seam.ScreenConstants(kTallRegister, tall, 1);

		if (numbers && registers > 0)
		{
			seam.ScreenConstants(firstNumbers, numbers, registers);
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

	// THE WINDOWS BEFORE THE STEPS (Ready wrote their texels into the sent pictures): the flux over each window's band of each sheet put at rest (the flow it
	// kept went by the old ways: the start's rest, held to the band), then the water re-placed by their moves (snowCardMoves.psh): one draw over the tall
	// picture into the scratch, from the water as it stood, and the two change places; then the moves picture put back to none over the windows. draw false
	// (the start lays all the water again): nothing drawn, the moves picture put back all the same. A draw that fails re-places nothing: the water stays where
	// it was, said once. A moves picture that can't be put back makes the map again whole at the next frame (Ready says so)
	void WindowsBeforeTheSteps(LPDIRECT3DDEVICE9 device, AvPxBuildUpCard const &inputs, bool draw)
	{
		if (card.windowsTaken.empty())
		{
			return;
		}

		if (draw && card.fluxOn)
		{
			float const rest[8] = { inputs.cellMm, inputs.stepSeconds, inputs.fluxRoughness, inputs.fluxSpeedCap, 1.0f, 0.0f, 0.0f, 0.0f };   // c2.x 1: write nothing

			for (AvPxCardWindow const &w : card.windowsTaken)
			{
				// (only where a place's ways themselves changed, its cells or its table: a way that only narrowed or widened keeps its flow, read over the width it
				// was sent through, water_step.h A WAY THAT NARROWS WHILE THE WATER RUNS)
				for (int s = 0; (w.lists & (kAvPxCardWindowCells | kAvPxCardWindowNext)) != 0u && s < card.sheets; s++)
				{
					int const top = AvPxTall_FirstRow(card.cellsZ, card.sheets, s);
					RECT const band = { (LONG)w.x0, (LONG)(top + w.z0), (LONG)(w.x1 + 1), (LONG)(top + w.z1 + 1) };

					Pass(d3d.snowCardFluxEffect, card.flux, { { 0, card.state }, { 1, card.cells }, { 3, card.next } }, 1, rest, 2, 0, 0, &band);
				}
			}
		}

		if (card.movesTaken)
		{
			bool const can = d3d.snowCardMovesEffect != kNullEffectID;
			long long sentNow = 0, refusedNow = 0;

			if (draw && can && Pass(d3d.snowCardMovesEffect, card.scratch, { { 0, card.state }, { 1, card.moves }, { 2, card.cells } }, 1, nullptr, 0))
			{
				std::swap(card.state, card.scratch);
			}
			else if (draw && !card.movesSaidOff)
			{
				card.movesSaidOff = true;
				LogString(std::string("AvPx card windows: the water is not re-placed where a mover changed a cell's places (") + (can ? "the pass failed" : "the shaders folder has no snowCardMoves.psh")
					+ "): it stays where it was (said once)");
			}

			card.windowsFailed = !MovesSend(device, card.windowsTaken, {}, &sentNow, &refusedNow) || card.windowsFailed;
		}

		card.windowsTaken.clear();
		card.movesTaken = false;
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
		// (the ways' widths: this step's on s2, and on s6 the ones the last step sent through, over which each pair's kept flow is read: water_step.h A WAY THAT
		// NARROWS WHILE THE WATER RUNS. Their copy on the card alone, widthsLast, when there is one; else this step's for both)
		IDirect3DTexture9 *const widthsSent = card.widthsLast ? card.widthsLast : card.widths;
		// (and on s7 the widths with no mover in the level: a side narrower now squirts, snowCardFlux.psh. With none sent, this step's: nothing is narrowed)
		IDirect3DTexture9 *const widthsNoMover = card.widthsLevel ? card.widthsLevel : card.widths;

		if (!Pass(d3d.snowCardPairsEffect, card.pairs, { { 0, card.flux }, { 1, card.cells }, { 2, card.state }, { 3, card.next } }, 1, flows, 1)
			|| !Pass(d3d.snowCardPairsEffect, card.kinds, { { 0, card.flux }, { 1, card.cells }, { 2, card.state }, { 3, card.next } }, 1, theKinds, 1)
			|| !Pass(d3d.snowCardFluxEffect, card.flux, { { 0, card.state }, { 1, card.cells }, { 2, card.widths }, { 3, card.next }, { 4, card.pairs }, { 5, card.kinds }, { 6, widthsSent }, { 7, widthsNoMover } }, 1, flow, 2))
		{
			return false;
		}

		// (the widths this step sent through are the next step's s6: copied again only when a window changed them since; a copy that fails stays behind and is
		// asked again after the next step)
		if (card.widthsLast && card.widthsLastBehind)
		{
			card.widthsLastBehind = !Pass(d3d.snowCardCopyEffect, card.widthsLast, { { 0, card.widths } }, 1, nullptr, 0);
		}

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

			// (and the copy of the widths starts as the widths: nothing has been sent through any other)
			if (card.widthsLast)
			{
				card.widthsLastBehind = !Pass(d3d.snowCardCopyEffect, card.widthsLast, { { 0, card.widths } }, 1, nullptr, 0);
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

		// (a device lost and found again: the map's pictures put back from their copies, with every window written since. One that can't be: the map made again whole)
		bool allBack = true;
		int const back = PutTheSentBack(device, &allBack);

		if (back > 0 || !allBack)
		{
			card.windowsFailed = card.windowsFailed || !allBack;
			LogString("AvPx snow card: after a lost device " + std::to_string(back) + " of the map's pictures were put back on the card from their copies" + (allBack ? "" : "; the rest could not be, so the map is sent again whole"));
		}

		// A NEW MAP (a new level's, one of another size or of more or fewer sheets, or after a window that could not be written): every picture let go and made
		// again. THE SAME MAP WITH WINDOWS (a mover moved: avpx_weather_buildup.h AvPxCardWindow): the same lists made and looked at below exactly as for a new
		// map, and only the windows' texels written into the pictures the card has (put, below), so nothing is let go and the water stays
		bool const anew = card.windowsFailed || card.inputsVersion != inputs.version || card.cellsX != inputs.cellsX || card.cellsZ != inputs.cellsZ
			|| card.levelSheets != (int)inputs.cells.size();
		bool const windowed = !anew && !inputs.windows.empty() && card.cells && card.lips;

		if (anew || windowed)
		{
			int64_t const windowStarted = Platform_Ticks();

			if (anew)
			{
				ReleaseAll(card);
				card.cellsX = inputs.cellsX;
				card.cellsZ = inputs.cellsZ;
			}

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

			// (for windows the sheets stay the ones the pictures were made with)
			if (anew)
			{
				card.levelSheets = levelSheets;
				card.sheets = 1;
			}

			if (anew && under && byTheFlux && card.sheetsRefusedFor != inputs.version)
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
			// (the build-up's lips are the first sheet's alone, where every first face lies there, or every sheet's one after another: avpx_weather_buildup.h lipSheets.
			// Here a list a sheet, a sheet past the build-up's with no lip. A length that is neither leaves a list too short, and nothing is sent)
			lists.lips.assign(lists.cells.size(), std::vector<float>());

			for (size_t s = 0; s < lists.lips.size(); s++)
			{
				if (s >= 1u && inputs.lipSheets == 1)
				{
					lists.lips[s].assign(count * 4u, -1.0f);
				}
				else if (inputs.lips.size() == count * 4u * (size_t)std::max(1, inputs.lipSheets) && inputs.lips.size() >= (s + 1u) * count * 4u)
				{
					lists.lips[s].assign(inputs.lips.begin() + (ptrdiff_t)(s * count * 4u), inputs.lips.begin() + (ptrdiff_t)((s + 1u) * count * 4u));
				}
			}

			if (table) { lists.next = inputs.next; }
			if (doors) { lists.doors = inputs.doors; }
			if (doors) { lists.face = AvPxSent_FirstFaces(lists.cells, count); }   // (a door's face is its cell's first face, on whichever sheet)

			// (a window's frame timed by stage, for the log's windows line: each mark adds the time since the one before to its stage)
			int64_t stageFrom = windowStarted;
			auto const stageDone = [&](int stage)
			{
				int64_t const now = Platform_Ticks();

				if (windowed)
				{
					card.windowStageMs[stage] += 1000.0 * (double)(now - stageFrom) / (double)std::max<int64_t>(1, Platform_TicksPerSecond());
				}

				stageFrom = now;
			};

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
			// THE WINDOWS THIS FRAME TAKES: the game's; past kAvPxCardMostWindows of them, one window over the whole map with every list (the same, by more texels)
			std::vector<AvPxCardWindow> taken;

			if (windowed && inputs.windows.size() > (size_t)kAvPxCardMostWindows)
			{
				AvPxCardWindow whole;

				whole.x0 = 0;
				whole.z0 = 0;
				whole.x1 = card.cellsX - 1;
				whole.z1 = card.cellsZ - 1;
				whole.lists = ~0u;
				taken.push_back(whole);
			}
			else if (windowed)
			{
				taken = inputs.windows;
			}

			// EACH PICTURE SENT (put): for a new map, made from its lists (SendTall); for windows, the texels of every window whose lists name it, laid the same way
			// (card_window.h AvPxCardWindow_Texels), written into the picture the card has, which is kept (a picture the card has not got stays not got). A window
			// that can't be laid or written makes the map again whole at the next frame (said below, with the windows taken)
			// (border: cells more each way, for a picture the card makes of the lists, where a change reaches the cell beside: a fall's landing next door, a ghost)
			auto put = [&](SentPicture const &had, unsigned listsOfIt, int border, std::vector<std::vector<float> const *> const &these, size_t numbersACell,
				std::vector<float> const &filler, unsigned names, const float *noCell, bool fallsToo) -> SentPicture
			{
				if (anew)
				{
					return SendTall(device, these, numbersACell, filler, names, noCell, laid, fallsToo);
				}

				int64_t const sendStarted = Platform_Ticks();

				for (AvPxCardWindow const &w : taken)
				{
					AvPxCardRect rect;
					std::vector<float> texels;

					if (!had || (w.lists & listsOfIt) == 0u || card.windowsFailed)
					{
						continue;
					}

					// (a window off this map or turned round is refused before it is widened, so no window is ever made one by the border)
					bool const onTheMap = RectOf(w, &rect);

					rect.x0 = std::max(0, rect.x0 - border);
					rect.z0 = std::max(0, rect.z0 - border);
					rect.x1 = std::min(card.cellsX - 1, rect.x1 + border);
					rect.z1 = std::min(card.cellsZ - 1, rect.z1 + border);

					if (!onTheMap || !AvPxCardWindow_Texels(these, card.cellsX, card.cellsZ, card.sheets, numbersACell, filler, noCell, names, fallsToo, rect, &texels, &laid)
						|| !SendWindow(had, rect, (int)numbersACell, texels, noCell, &laid))
					{
						card.windowsFailed = true;
						continue;
					}

					card.windowsSent++;
				}

				card.windowSendMs += 1000.0 * (double)(Platform_Ticks() - sendStarted) / (double)std::max<int64_t>(1, Platform_TicksPerSecond());
				return had;
			};

			// (each picture's sender looks once more at what it is given, with that picture's numbers for no cell, so a number that may not be sent made on the way,
			// of which there is none today, is stopped there too)
			// The tables name a cell by its texel (water_tall.h A PLACE'S NAME ON THE CARD): every number of the table of neighbours; of the lips' table the high
			// cells that land in a cell, and for water the low cell a lip falls to as well (for snow that number is a hold in mm, and stays)
			card.cells = put(card.cells, kAvPxCardWindowCells, 0, sent(lists.cells), 4u, rowCells, 0u, kAvPxSentNoCell, false);
			card.lips = put(card.lips, kAvPxCardWindowLips, 0, sent(lists.lips), 4u, rowNone, inputs.water ? 15u : 14u, kAvPxSentNone, false);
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

			stageDone(0);   // (the lists made sound, and the cells' and the lips' pictures)
			bool const landed = table && AvPxUnderCover_Landings(card.cellsX, card.cellsZ, &tableSent, &landingsSent, &landingsMade, &fallsDropped);

			// (for windows, a table that no longer lands: the map is made again whole at the next frame)
			card.windowsFailed = card.windowsFailed || (windowed && table && !landed);
			card.next = landed ? put(card.next, kAvPxCardWindowNext, 0, sent(tableSent), 4u, rowNone, 15u, kAvPxSentNone, true) : (anew ? SentPicture() : card.next);
			card.landings = card.next ? put(card.landings, kAvPxCardWindowNext | kAvPxCardWindowLips, 1, sent(landingsSent), 4u, rowLanding, 7u, rowLanding.data(), false) : SentPicture();

			stageDone(1);   // (the table and its landings)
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

				card.widths = card.next ? put(card.widths, kAvPxCardWindowWidth | kAvPxCardWindowNext, 0, sent(widthSent), 4u, rowNoWidth, 0u, rowNoWidth.data(), false) : SentPicture();

				// THE WAYS' WIDTHS WITH NO MOVER (AvPxBuildUpCard widthLevel), laid as the widths over the same ways, only when the build-up gives a list for every
				// sheet of the table: a sheet's list that is not the table's size takes that sheet's widths (nothing narrowed there). Else none is sent
				bool const levelGiven = !tableSent.empty() && inputs.widthLevel.size() >= tableSent.size();
				std::vector<std::vector<float> > levelSent;

				for (size_t s = 0; levelGiven && s < tableSent.size(); s++)
				{
					std::vector<float> ofSheet(tableSent[s].size(), 0.0f);
					bool const fits = inputs.widthLevel[s].size() == tableSent[s].size();

					for (size_t i = 0; i < ofSheet.size(); i++)
					{
						bool const aWay = tableSent[s][i] >= -0.5f || tableSent[s][i] <= -1.5f;   // (the table as it is sent, as for the widths)

						ofSheet[i] = !aWay ? 0.0f : (fits ? inputs.widthLevel[s][i] : widthSent[s][i]);
					}

					levelSent.push_back(ofSheet);
				}

				card.widthsLevel = (card.next && levelGiven) ? put(card.widthsLevel, kAvPxCardWindowWidth | kAvPxCardWindowNext, 0, sent(levelSent), 4u, rowNoWidth, 0u,
					rowNoWidth.data(), false) : (anew ? SentPicture() : card.widthsLevel);
			}

			stageDone(2);   // (the widths, and with no mover)
			// THE WATER SOURCES AND DRAINS (water_taps.h), laid as the cells are (a list a sheet from the build-up), only when the level has one and its lists are a
			// list for every sheet of the level. A number that may not be sent is no tap: nothing poured, nothing taken. A place the map's numbers made no cell has
			// no ground in the cells' picture, and the pass pours nothing into a cell that is not there
			if (card.next && inputs.taps.size() == lists.cells.size() && AvPxWaterTaps::Any(inputs.taps))
			{
				std::vector<float> const rowNoTap = { 0.0f, 0.0f, 0.0f, 0.0f };

				card.taps = put(card.taps, kAvPxCardWindowTaps | kAvPxCardWindowCells, 0, sent(inputs.taps), 4u, rowNoTap, 0u, rowNoTap.data(), false);

				if (anew)
				{
					LogString(std::string("AvPx water taps: the sources' and drains' picture is ") + (card.taps ? "sent to the card" : "not taken by the card, so no source pours and no drain takes on this level"));
				}
			}

			if (anew && (landingsMade > 0 || fallsDropped > 0))
			{
				LogString("AvPx card material: the falls of their own: " + std::to_string(landingsMade) + " landings sent beside the table; " + std::to_string(fallsDropped)
					+ " falls made none (a fourth onto one place, or a foot the card does not step)");
			}
			// the doors' cells, when the level has any (a card that won't take it has no door's fall: the water stays on the face, as before)
			// Each of a door's two cells is sent the other's NAME and which of the two it is (snowCardDoors.psh): the face, on the sheet of the cell's first face,
			// gives; the ground under it, on the sheet the build-up says (the second with two), takes
			stageDone(3);   // (the taps)

			if (doors && card.next)
			{
				// (every cell of every sheet starts as no door's: no door, no other cell, neither of the two)
				std::vector<std::vector<float> > doorCells(sheets, std::vector<float>(count * 4u, 0.0f));
				AvPxSentRange const underIn = { 0.0f, (float)(sheets - 1u), true };   // the sheet under a face: one this card steps, and never the face's own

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

					// (a cell with no first face kept no door above)
					size_t const under = (size_t)underAsked, face = (size_t)std::max(0, lists.face[c]);

					if (face >= sheets || under == face || noCells[face][c] != 0 || noCells[under][c] != 0)
					{
						continue;
					}

					doorCells[face][c * 4u + 0u] = doorCells[under][c * 4u + 0u] = lists.doors[c];
					doorCells[face][c * 4u + 1u] = (float)(under * count + c);   // (a place's number: sheet x cells + cell; made a name as it is sent)
					doorCells[under][c * 4u + 1u] = (float)(face * count + c);
					doorCells[face][c * 4u + 2u] = 1.0f;       // the face: it gives
					doorCells[under][c * 4u + 2u] = 2.0f;   // the cell under it: it takes
				}

				card.doors = put(card.doors, kAvPxCardWindowDoors | kAvPxCardWindowCells, 0, sent(doorCells), 4u, rowDoor, 2u, rowDoor.data(), false);
			}

			stageDone(4);   // (the doors' cells)
			// THE GHOSTS' SOURCES (water_under_cover.h AvPxUnderCover_GhostSources): found once from the sheets' floors and the table of neighbours, and sent
			// as names. With one sheet there are none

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
				floors.sky = AvPxSent_FirstFaces(lists.cells, count, sheets);

				for (size_t s = 0; s < sheets; s++)
				{
					for (size_t c = 0; c < count; c++)
					{
						floors.has[s][c] = lists.cells[s][c * 4u] > 0.5f ? 1 : 0;
						floors.ground[s][c] = lists.cells[s][c * 4u + 3u];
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

				card.ghosts = put(card.ghosts, kAvPxCardWindowCells | kAvPxCardWindowNext, 1, sent(named), 1u, rowSource, 1u, kAvPxSentNone, false);

				// A GHOST'S GROUND IS ITS SOURCE'S (water_under_cover.h AvPxUnderCover_GhostGrounds): the cells are sent again with it where the game's own
				// lists do not hold it already (with two sheets they do: the build-up writes the first sheet's ground into the second sheet's cells with none)
				if (stacked && sources.size() == count * sheets)
				{
					std::vector<std::vector<float> > withGrounds(lists.cells.begin(), lists.cells.begin() + (ptrdiff_t)sheets);
					long long changed = 0;

					if (AvPxUnderCover_GhostGrounds(count, sources, &withGrounds, &changed) && changed > 0)
					{
						if (windowed)
						{
							put(card.cells, kAvPxCardWindowCells | kAvPxCardWindowNext, 0, sent(withGrounds), 4u, rowCells, 0u, kAvPxSentNoCell, false);   // (written over the cells in place)
						}
						else
						{
							SentPicture const again = SendTall(device, sent(withGrounds), 4u, rowCells, 0u, kAvPxSentNoCell, laid);

							// (the first cells' picture may not have been taken: then there is none to let go, and this one is the cells)
							if (again)
							{
								LetGoOf(card.cells);
								card.cells = again;
							}

							LogString("AvPx card material: water under cover: " + std::to_string(changed) + " cells with no floor on their sheet were given the ground of the floor they copy");
						}
					}
				}
			}

			stageDone(5);   // (the ghosts' sources and their grounds)
			card.inputsVersion = inputs.version;

			if (anew && (found.numbers > 0 || laid > 0))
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

			// THE WINDOWS TAKEN: their moves sent into the moves picture over them, and both kept for the passes before this frame's steps (WindowsBeforeTheSteps).
			// A window that could not be written makes the map again whole at the next frame: said, since its water then starts again
			if (windowed)
			{
				card.windowsTaken = taken;
				card.movesTaken = false;

				for (AvPxCardWindow const &w : taken)
				{
					card.widthsLastBehind = card.widthsLastBehind || (w.lists & (kAvPxCardWindowWidth | kAvPxCardWindowNext)) != 0u;
				}

				if (!card.windowsFailed && !inputs.moves.empty())
				{
					long long sentNow = 0, refusedNow = 0;

					card.windowsFailed = !MovesSend(device, taken, inputs.moves, &sentNow, &refusedNow);
					card.movesTaken = !card.windowsFailed && sentNow > 0;
					card.movesSent += sentNow;
					card.movesRefused += refusedNow;
				}

				if (card.windowsFailed)
				{
					card.windowsNotWritten++;
					card.windowsTaken.clear();
					card.movesTaken = false;
					LogString("AvPx card windows: a window of the map made again could not be written into the card's pictures, so the map is made again whole at the next frame and its water starts again");
				}

				stageDone(6);   // (the rest: the checks, the moves picture)
				double const ms = 1000.0 * (double)(Platform_Ticks() - windowStarted) / (double)Platform_TicksPerSecond();

				card.windowMs += ms;
				card.windowMostMs = std::max(card.windowMostMs, ms);

				// (the first frame with windows, and every 120th after it)
				if (++card.windowFrames % 120 == 1)
				{
					LogString("AvPx card windows: " + std::to_string(card.windowFrames) + " frames with windows, " + std::to_string(card.windowsSent) + " windows written into pictures, "
						+ std::to_string(card.movesSent) + " moves sent, " + std::to_string(card.movesRefused) + " refused (their water stays where it was), " + std::to_string(card.windowsNotWritten)
						+ " frames whose windows could not be written (the map made again whole and its water started again: 0 is right); the processor's time of such a frame: mean "
						+ std::to_string(card.windowMs / (double)card.windowFrames) + " ms, at most " + std::to_string(card.windowMostMs) + " ms; of it, laying and writing the windows' texels alone: mean " + std::to_string(card.windowSendMs / (double)card.windowFrames) + " ms; by stage, mean ms: sound " + std::to_string(card.windowStageMs[0] / (double)card.windowFrames)
						+ ", table " + std::to_string(card.windowStageMs[1] / (double)card.windowFrames) + ", widths " + std::to_string(card.windowStageMs[2] / (double)card.windowFrames) + ", taps "
						+ std::to_string(card.windowStageMs[3] / (double)card.windowFrames) + ", doors " + std::to_string(card.windowStageMs[4] / (double)card.windowFrames) + ", ghosts "
						+ std::to_string(card.windowStageMs[5] / (double)card.windowFrames) + ", the rest " + std::to_string(card.windowStageMs[6] / (double)card.windowFrames));
				}
			}
		}

		return true;
	}
}

IDirect3DTexture9 *AvPxSnowCard_Read()
{
	return (AvPxSnowCard_On() && card.readMade) ? card.read : nullptr;
}

bool AvPxSnowCard_ReadCarriesSides()
{
	return AvPxSnowCard_On() && card.readMade && card.readTwo;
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
	return (AvPxSnowCard_On() && card.readMade) ? card.cells.onCard : nullptr;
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

	// (the windows and moves the game made since the last frame are the card's now: Ready wrote them, or made the map whole)
	inputs.windows.clear();
	inputs.moves.clear();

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

		// (the copy of the widths the last step sent through, only with the pass that makes it: else the flux reads this step's widths for both, as before)
		if (can && !card.widthsLast && d3d.snowCardCopyEffect != kNullEffectID)
		{
			card.widthsLast = MakeTarget(device, card.cellsX, TallRows(), D3DFMT_A32B32G32R32F);
			card.widthsLastBehind = card.widthsLast != nullptr;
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

	if (!card.started)
	{
		WindowsBeforeTheSteps(device, inputs, false);   // (the start lays all the water again: nothing to re-place)
		done = Start(inputs);
		card.started = done;
		inputs.stepsOwed = 0;   // the start covers them
	}
	else
	{
		WindowsBeforeTheSteps(device, inputs, true);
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
	// (and in a picture of four numbers with the ways' widths, THE FOURTH NUMBER: how shut each side is now against the level with no mover, packed: snowCardRead.psh
	// SidesShut, waterShut.fxh. With no widths with no mover sent, this step's are read for both: every side open)
	float const askTheSides = (askTheSecond > 0.5f && card.widths) ? 1.0f : 0.0f;
	float const secondRing[4] = { 1.0f, askTheSecond, askTheGhosts, askTheSides };
	IDirect3DTexture9 *const readsLevel = card.widthsLevel ? card.widthsLevel : card.widths;
	done = done && Pass(d3d.snowCardReadEffect, card.scratch, { { 0, card.state }, { 1, card.cells } }, 2, firstRing, 1)
		&& Pass(d3d.snowCardReadEffect, card.read, { { 0, card.scratch }, { 1, card.cells }, { 2, card.state }, { 3, card.next }, { 4, card.ghosts }, { 5, card.widths }, { 6, readsLevel } }, 2, secondRing, 1);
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

namespace
{
	// THE LAST MEASURE'S WATER, KEPT for AvPxSnowCard_MeasuredWaterAt (avpx_data.h; hudson's waterwatch=): what the measure below copied off the card, its map's
	// place and size, and which measure it was. Only the cells and the water are kept: next and flux are left empty, as AvPxFlow_WaterAt reads neither
	struct MeasuredKept
	{
		long long measure = 0;   // which measure it was, counted from 1 as the game runs (0: none kept)
		long long steps = 0;     // the card's steps when it was taken
		unsigned version = 0;    // the map it was taken on (AvPxBuildUpCardInputs.version: a new number each level)
		int cellsX = 0, cellsZ = 0;
		double originX = 0.0, originZ = 0.0, cellMm = 0.0;
		AvPxFlowSheets sheets;
	};

	MeasuredKept measuredKept;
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

	// kept for AvPxSnowCard_MeasuredWaterAt (avpx_data.h; hudson's waterwatch=): the cells and the water of every sheet as they were copied off now, and where the map lies
	measuredKept.measure++;
	measuredKept.steps = (long long)card.steps;
	measuredKept.version = inputs.version;
	measuredKept.cellsX = card.cellsX;
	measuredKept.cellsZ = card.cellsZ;
	measuredKept.originX = (double)m.originX;
	measuredKept.originZ = (double)m.originZ;
	measuredKept.cellMm = cellMm;
	measuredKept.sheets.cells = held.cells;
	measuredKept.sheets.water = held.water;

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
			std::vector<std::string> ways;

			for (std::string const &line : AvPxFlow_BodyLines((int)inX, (int)inZ, card.cellsX, card.cellsZ, cellMm, stepSeconds, (double)inputs.addedPerStep, held, &ways))
			{
				LogString(line);
			}

			// and where that water passes: the largest ways in, and what joins two bodies of the place
			for (std::string const &line : ways)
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

long long AvPxCard_PictureBytes(IDirect3DTexture9 *picture)
{
	D3DSURFACE_DESC level;

	if (!picture || FAILED(picture->GetLevelDesc(0, &level)))
	{
		return 0;
	}

	long long const texel = level.Format == D3DFMT_A32B32G32R32F ? 16 : (level.Format == D3DFMT_A16B16G16R16F || level.Format == D3DFMT_G32R32F) ? 8
		: (level.Format == D3DFMT_L16 || level.Format == D3DFMT_R16F) ? 2 : 4;

	return (long long)level.Width * (long long)level.Height * texel;
}

// THE LEVEL'S END (avpx_data.h): every picture of the card let go of, the ones made on it and the ones sent; the next level's map is sent and started as a
// new one (ReleaseAll puts the inputs' number back to none). Gives back the bytes they held
long long AvPxSnowCard_LetGo()
{
	IDirect3DTexture9 *const pictures[] = { card.state, card.scratch, card.read, card.shed, card.flux, card.pairs, card.kinds, card.doorAside, card.tapAside, card.flow,
		card.waves[0], card.waves[1], card.trail[0], card.trail[1], card.cells, card.lips, card.next, card.widths, card.landings, card.taps, card.doors, card.ghosts,
		card.twin, card.trailTwin };
	long long bytes = 0;

	for (IDirect3DTexture9 *const picture : pictures)
	{
		bytes += AvPxCard_PictureBytes(picture);
	}

	ReleaseAll(card);
	return bytes;
}

// THE WATER AT A PLACE, AS THE LAST MEASURE READ IT (avpx_data.h): from the copy the measure above kept, never the card. None while no measure of this map is kept
bool AvPxSnowCard_MeasuredWaterAt(double atX, double atZ, AvPxFlowWaterAt *found, long long *measure, long long *steps)
{
	*found = AvPxFlowWaterAt();
	*measure = 0;
	*steps = 0;

	if (measuredKept.measure == 0 || measuredKept.version != AvPxBuildUpCardInputs.version)
	{
		return false;
	}

	*measure = measuredKept.measure;
	*steps = measuredKept.steps;
	return AvPxFlow_WaterAt(atX, atZ, measuredKept.originX, measuredKept.originZ, measuredKept.cellMm, measuredKept.cellsX, measuredKept.cellsZ, measuredKept.sheets, found);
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
			LetGoOf(card.twin);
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
				LetGoOf(card.trailTwin);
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
