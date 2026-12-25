// pointer_motion.h: how far the mouse moved, from where X11 says the pointer is. Written 2026-12-15 for the AvP port (the Linux game's mouse look).
//
// WHY IT EXISTS. On Windows the game reads the mouse's own movement (raw input: how far, never where) and keeps the pointer in the middle of the window with a
// thread that moves it back every 10 ms (avpx/platform/windows/mousecentreing.cpp). X11 with libX11 alone says only WHERE the pointer is, so the movement is the difference of
// two positions, and to keep the pointer in the window the game asks X11 to put it back in the middle (XWarpPointer) when it has strayed. That asking is the hard part:
//   - the pointer's move back is itself a motion event, and it must NOT count as the player's movement;
//   - events made before X11 did the move are still on their way, with positions that mean nothing after it, and they must not count either (counting them would
//     turn the player round by the distance the pointer was taken back);
//   - a window system that never does the move (some do not) must not leave the mouse dead: after a few moves that did not happen the game stops asking, and goes on
//     with the plain difference (the mouse then stops at the window's edge, as before).
//
// This file knows nothing of X11 or of the game: numbers in, numbers out, so a test can try every one of those cases with positions no X server gives (tests/
// pointer_motion_test.cpp). WHAT COMES IN IS NOT TRUSTED (Tao 3): a position is any int a program on the same X server can send, so one step is held to the most a
// person moves the mouse between two events, and the total of a frame is held by the caller (AddHeld in platform_window_x11_game.cpp).

#ifndef POINTER_MOTION_H
#define POINTER_MOTION_H

// What is kept of the pointer between events: where it last was, whether it was asked to go to the middle, how many events were passed over, and the failures
struct PointerMotion
{
	bool known = false;        // x and y are where the pointer was at the last motion that counted
	int x = 0;
	int y = 0;
	bool warpPending = false;  // the pointer was asked to go to the middle and has not been seen there yet
	int ignored = 0;           // the motion events passed over since it was asked
	int failures = 0;          // asked, and the middle never came, in a row
	bool warpsWork = true;     // false after kMostFailures of those: the game stops asking
};

// The most the mouse is taken to move between two events: a pointer that jumps (a window moved under it, a hostile event) can't turn the player round many times
int const kPointerMostStepPerEvent = 2000;

// How many events that were made before the move are passed over before the game decides the move is not coming, and how many moves in a row that never came end the asking
int const kPointerMostIgnoredAfterAWarp = 64;
// How many moves in a row that never came end the asking
int const kPointerMostFailures = 4;

// What one motion event comes to
struct PointerStep
{
	int dx;            // how far to add to the player's mouse movement (0 when the event is not movement)
	int dy;
	bool wantsWarp;    // the pointer has strayed: ask X11 to put it back in the middle, then it is waiting for it (the caller says if asking was not possible: PointerMotion_WarpNotAsked)
};

// Forgets where the pointer was: the next event starts again from nowhere (the window lost the keyboard, the pointer left, the grab began)
inline void PointerMotion_Forget(PointerMotion &m)
{
	m.known = false;
	m.warpPending = false;
	m.ignored = 0;
}

// The game asked X11 to move the pointer to the middle, and X11 was asked. Until that move is seen, the events that come are passed over.
inline void PointerMotion_WarpAsked(PointerMotion &m)
{
	m.warpPending = true;
	m.ignored = 0;
	m.known = false;
}

// The game wanted to ask and could not (no grab, no window): nothing is waiting for the middle
inline void PointerMotion_WarpNotAsked(PointerMotion &m)
{
	m.warpPending = false;
}

// A step held to the most a person moves between two events
inline int PointerMotion_Clamped(int step)
{
	return step > kPointerMostStepPerEvent ? kPointerMostStepPerEvent : (step < -kPointerMostStepPerEvent ? -kPointerMostStepPerEvent : step);
}

// The distance between two positions, worked out in 64 bits so no pair overflows
inline int PointerMotion_Distance(int a, int b)
{
	// a position is any int: the difference is made in 64 bits so that no pair can overflow
	long long const d = (long long)a - (long long)b;
	return d < 0 ? (int)(-d > 2000000000LL ? 2000000000LL : -d) : (int)(d > 2000000000LL ? 2000000000LL : d);
}

// One motion event, at (x, y) in the window. (centreX, centreY) is the middle of the window and (reachX, reachY) how far from it the pointer may go before it is put
// back (both only mean something when grabbed is true: a pointer that is not grabbed is the player's and is never moved). Gives what to add and whether to ask X11.
inline PointerStep PointerMotion_Move(PointerMotion &m, int x, int y, bool grabbed, int centreX, int centreY, int reachX, int reachY)
{
	PointerStep step = { 0, 0, false };

	if (m.warpPending)
	{
		if (x == centreX && y == centreY)
		{
			// The move the game asked for: where the pointer is now, and not movement
			m.warpPending = false;
			m.ignored = 0;
			m.failures = 0;
			m.known = true;
			m.x = x;
			m.y = y;
			return step;
		}

		// Made before the move was done: its position is from where the pointer was, so it is passed over. A move that never comes is given up on.
		if (++m.ignored > kPointerMostIgnoredAfterAWarp)
		{
			m.warpPending = false;
			m.ignored = 0;
			m.known = false;

			if (++m.failures >= kPointerMostFailures)
			{
				m.warpsWork = false;
			}
		}

		return step;
	}

	if (m.known)
	{
		step.dx = PointerMotion_Clamped((int)(x > m.x ? PointerMotion_Distance(x, m.x) : -PointerMotion_Distance(x, m.x)));
		step.dy = PointerMotion_Clamped((int)(y > m.y ? PointerMotion_Distance(y, m.y) : -PointerMotion_Distance(y, m.y)));
	}

	m.known = true;
	m.x = x;
	m.y = y;

	if (grabbed && m.warpsWork && (PointerMotion_Distance(x, centreX) > reachX || PointerMotion_Distance(y, centreY) > reachY))
	{
		step.wantsWarp = true;
	}

	return step;
}

#endif
