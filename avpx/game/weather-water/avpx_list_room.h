// avpx_list_room.h: how many corners of the frame's main list the rain's and the waterfalls' sheets leave empty for what is drawn after them.
//
// WHAT IT IS FOR. AvPx's rain and waterfall sheets go into the main list after the landscape (d3d_render.cpp PostLandscapeRendering). After them
// the game still adds the see-through polygons, then the weapon and the HUD's models (MaintainHUD, hud.cpp). Those are the game's own writers:
// when they find the list full they draw it out early, and a draw in the middle of a frame puts the walls on the screen before their lights and
// shadows, so the walls come out dark. So AvPx leaves room: the see-through polygons' exact corners (counted when the rain draws) and an
// ALLOWANCE for the weapon and the HUD, which cannot be counted yet because they come later. This file is the sum that learns the allowance.
// It is a pure sum, so tests/render_list_test.cpp can try it at its edges.
//
// THE ALLOWANCE LEARNS from each frame's own last drawing (ExecuteBuffer), because each species and weapon has its own models:
// - a frame that still drew the lists out early after the rain doubles it (the list was emptied, so what came after cannot be measured);
// - a frame that did not sets it to at least a quarter more than what it really drew after the rain and its glass;
// - it stays from kLeast to kMost, so the rain always keeps some of the list. (It does not shrink while it is inside that range.)
#pragma once

#include <stdint.h>

// Everything about the allowance is in this namespace: its two ends and the one sum that gives the next frame's allowance.
namespace AvPxListRoom
{
	// kLeast: corners (one corner is one vertex in the main list). The allowance before any frame is measured, and the least it is ever held to.
	// A marine's pulse rifle and HUD drew 1,072 corners after a storm on one level. Read by Next and by the renderer's first frame.
	uint32_t const kLeast = 2048;

	// kMost: corners. The most the allowance is ever held to: a fixed allowance, not a share of the list. A fifth of the main list's 40,960
	// corners (kMainListCorners, avpx/renderer/direct3d9/d3_func.cpp), and about 5 times the most measured after AvPx's writers (the Predator's
	// weapon and HUD, 1,674), so the rain and the waterfalls always keep the rest. Read by Next.
	uint32_t const kMost = 8192;

	// The allowance for the next frame, in corners. allowance: this frame's; measured: whether the frame's last drawing could measure what came
	// after the rain; rest: those corners, after the rain and its glass; flushedEarly: whether the lists were drawn out early after the rain
	// anyway. Gives the new allowance, held from kLeast to kMost. Every number comes from the game's own last frame, not from a file.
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
