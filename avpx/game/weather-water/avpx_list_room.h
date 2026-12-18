// avpx_list_room.h: HOW MUCH ROOM AvPx's RAIN AND WATERFALL SHEETS LEAVE IN THE MAIN LIST FOR WHAT THE FRAME DRAWS AFTER THEM (Frost, 2026-11-30;
// Drake's Q1 on fd324c69, Bishop's order). A pure sum, so render_list_test can try it at its edges.
//
// WHY: AvPx's rain and waterfall sheets go into the main list after the landscape (d3d_render.cpp PostLandscapeRendering). After them the game
// still adds the see-through polygons, then the weapon and the HUD's models (MaintainHUD, hud.cpp). Those are the game's own writers: when they
// find the list full they draw it out early, and a mid-frame flush draws the walls before their lights and shadows (the 11-29 dark walls). A
// Colony storm did exactly that, 6 early flushes in 300 frames (frost-proofs/colony-storm-20261130-125835). So AvPx leaves room: the glass's
// exact corners (counted when the rain draws) and this ALLOWANCE for the weapon and the HUD, which can't be counted yet because they come later.
//
// THE ALLOWANCE LEARNS from each frame's own last drawing (ExecuteBuffer), because each species and weapon has its own models:
// - a frame that still drew the lists out early after the rain doubles it (the list was emptied, so what came after can't be measured);
// - a frame that didn't sets it to at least a quarter more than what it really drew after the rain and its glass;
// - it never shrinks, and it stays from kLeast to kMost, so the rain always keeps some of the list.
#pragma once

#include <stdint.h>

namespace AvPxListRoom
{
	// Before any frame is measured. The marine's pulse rifle and HUD drew 1,072 corners after a Colony storm (frost-proofs/colony-storm-20261130-130659)
	uint32_t const kLeast = 2048;

	// The most: a fixed allowance, not a share of the list. A fifth of the main list's 40,960 corners (kMainListCorners, avpx/renderer/direct3d9/d3_func.cpp; it was
	// 40% of the old 20,480), and about 5 times the most measured after AvPx's writers (the Predator's weapon and HUD, 1,674; Frost, 2026-11-30),
	// so the rain and the waterfalls always keep the rest
	uint32_t const kMost = 8192;

	// The allowance for the next frame. allowance: this frame's; measured: the frame's last drawing could measure what came after the rain;
	// rest: those corners, after the rain and its glass; flushedEarly: the lists were drawn out early after the rain anyway
	inline uint32_t Next(uint32_t allowance, bool measured, uint32_t rest, bool flushedEarly)
	{
		uint64_t next = allowance < kLeast ? kLeast : allowance;   // 64 bits: twice kMost, or rest and a quarter of it, never wraps

		if (flushedEarly)
		{
			next *= 2;
		}
		else if (measured)
		{
			uint64_t const wanted = (uint64_t)rest + rest / 4;

			next = wanted > next ? wanted : next;
		}

		return (uint32_t)(next < kMost ? next : kMost);
	}
}
