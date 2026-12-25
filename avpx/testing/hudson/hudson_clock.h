// hudson_clock.h: the clock a Hudson run's timed steps count their seconds on. Written 2026-12-15 for the AvP port.
//
// WHY IT'S ITS OWN FILE. A run's steps are timed in seconds: a gun= run gives a gun at second 2 and fires from second 9, holdseconds= holds each view for so many seconds, crouchat= crouches
// at second N. They counted on the wall clock, which under -renderfixedtime (every frame counts as 16 ms: render_seam.h) put the same step at a different FRAME in each program: a run
// of the Direct3D game and a run of the OpenGL one, asked for the same words, fired the same gun at frames that were 15 apart, and the drift grew with each hold. So under
// -renderfixedtime the steps count frames, each as 16 ms, exactly as the game's own clock does, and two programs decide the same things at the same frames. Without it the wall
// clock is used as it always was, because a run that measures time must measure real time.
//
// THE ONE SUM, with nothing of the game's in it, so a test can try it (tests/hudson_clock_test.cpp): hudson.cpp gives it the frame count, the wall clock and the last answer.
// The answer under fixed time is never 0, because the steps use 0 for "not started yet", and never goes back, even if the frame count were set back.

#ifndef HUDSON_CLOCK_H
#define HUDSON_CLOCK_H

#include <stdint.h>

// The clock a run's timers use, as a plain function of its inputs so that a test can try it. Under fixed time it is the frames, never 0 and never going back.
namespace HudsonClock
{
	// How long a frame counts under -renderfixedtime, in milliseconds
	uint32_t const kFrameMilliseconds = 16;

	// fixed: -renderfixedtime is on. frames: the game's frame count. wall: the wall clock's milliseconds. last: the answer this gave before (kept by the caller, 0 to start).
	inline uint32_t Now(bool fixed, int frames, uint32_t wall, uint32_t *last)
	{
		if (!fixed)
		{
			return wall;
		}

		uint32_t const fromFrames = (uint32_t)(frames > 0 ? frames : 0) * kFrameMilliseconds + 1u;

		if (fromFrames > *last)
		{
			*last = fromFrames;
		}

		return *last;
	}
}

#endif   // HUDSON_CLOCK_H
