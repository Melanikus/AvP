// The test of how far the Linux game's mouse moved (avpx/platform/linux/pointer_motion.h). Written 2026-12-15 for the AvP port.
//
// WHAT IT'S FOR: X11 says where the pointer is, not how far it moved, and the game keeps the pointer in the middle of its window by asking X11 to move it back. This
// tries every case that goes wrong with that, with positions no X server gives, and no X server: the plain movement; the pointer's own move back (which is a motion
// event, and must not count as movement); events made before X11 did that move (their positions are from where the pointer was, and must not count either); a move that
// never comes (some window systems do not do it) and the game giving up asking after a few; a pointer that is the player's (not taken) and is never asked to move;
// and positions a hostile program on the same X server could send (huge, negative, the extremes of an int), which must not overflow or turn the player round.
//
// Nothing here uses X11, Windows or the game.

#include "pointer_motion.h"

#include <limits.h>
#include <stdio.h>

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

// The window is 800 x 600: the middle is 400, 300, and the pointer may go 200 and 150 from it before it is put back
static int const kCentreX = 400;
static int const kCentreY = 300;
static int const kReachX = 200;
static int const kReachY = 150;

static PointerStep Move(PointerMotion &m, int x, int y, bool grabbed)
{
	return PointerMotion_Move(m, x, y, grabbed, kCentreX, kCentreY, kReachX, kReachY);
}

static void TestPlainMovement()
{
	PointerMotion m;

	PointerStep step = Move(m, 100, 100, false);
	Check(step.dx == 0 && step.dy == 0 && !step.wantsWarp, "the first position starts from nowhere: no movement");

	step = Move(m, 110, 95, false);
	Check(step.dx == 10 && step.dy == -5 && !step.wantsWarp, "the next is the difference of the two positions (10 right, 5 up)");

	step = Move(m, 110, 95, false);
	Check(step.dx == 0 && step.dy == 0, "the same place again is no movement");

	step = Move(m, 700, 590, false);
	Check(step.dx == 590 && step.dy == 495 && !step.wantsWarp, "a pointer that is not taken is the player's: far from the middle it is never asked to move");

	PointerMotion_Forget(m);
	step = Move(m, 50, 50, false);
	Check(step.dx == 0 && step.dy == 0, "forgotten (the window lost the keyboard, the pointer left): the next position starts again from nowhere");
}

static void TestTheMoveBack()
{
	PointerMotion m;

	// taken: the pointer is in the middle and moves a little, then strays
	PointerMotion_Forget(m);
	Move(m, kCentreX, kCentreY, true);
	PointerStep step = Move(m, kCentreX + 50, kCentreY, true);
	Check(step.dx == 50 && step.dy == 0 && !step.wantsWarp, "taken and near the middle: movement counts and the pointer is left");

	step = Move(m, kCentreX + 201, kCentreY + 10, true);
	Check(step.dx == 151 && step.dy == 10 && step.wantsWarp, "past the reach in x: the movement still counts and the pointer is asked back");

	PointerMotion_WarpAsked(m);

	// events that were made before X11 did the move: positions from where the pointer was
	step = Move(m, kCentreX + 230, kCentreY + 10, true);
	Check(step.dx == 0 && step.dy == 0 && !step.wantsWarp, "an event made before the move is passed over (its position is from where the pointer was)");
	step = Move(m, kCentreX + 260, kCentreY + 12, true);
	Check(step.dx == 0 && step.dy == 0 && !step.wantsWarp, "and the next one too");

	// the move's own event
	step = Move(m, kCentreX, kCentreY, true);
	Check(step.dx == 0 && step.dy == 0 && !step.wantsWarp, "THE POINTER'S OWN MOVE BACK IS NOT MOVEMENT (400,300 after 660 px away: no step)");
	Check(!m.warpPending && m.known && m.x == kCentreX && m.y == kCentreY, "and the pointer is known to be in the middle now");

	step = Move(m, kCentreX + 3, kCentreY - 2, true);
	Check(step.dx == 3 && step.dy == -2 && !step.wantsWarp, "the next event counts from the middle: 3 right, 2 up, with nothing of the way back in it");
}

static void TestTheMoveNeverComes()
{
	PointerMotion m;

	PointerMotion_Forget(m);
	Move(m, kCentreX, kCentreY, true);
	PointerStep step = Move(m, kCentreX + 300, kCentreY, true);
	Check(step.wantsWarp, "strayed: asked back");

	for (int failure = 1; failure <= kPointerMostFailures; failure++)
	{
		PointerMotion_WarpAsked(m);

		int passedOver = 0;

		for (int event = 0; event < kPointerMostIgnoredAfterAWarp; event++)
		{
			step = Move(m, kCentreX + 300 + event, kCentreY, true);

			if (step.dx == 0 && step.dy == 0 && !step.wantsWarp)
			{
				passedOver++;
			}
		}

		Check(passedOver == kPointerMostIgnoredAfterAWarp && m.warpPending, "events with no move back in them are passed over, up to the most");

		// the one after the most: given up on this time, and nothing counts of it
		step = Move(m, kCentreX + 300, kCentreY, true);
		Check(step.dx == 0 && step.dy == 0 && !m.warpPending && !m.known, "past the most the move is given up on: no movement, and the next event starts again from nowhere");
		Check(m.warpsWork == (failure < kPointerMostFailures), failure < kPointerMostFailures ? "the game still asks" : "after a few moves that never came the game stops asking");

		if (failure < kPointerMostFailures)
		{
			Move(m, kCentreX + 300, kCentreY, true);
			step = Move(m, kCentreX + 301, kCentreY, true);
			Check(step.wantsWarp, "(it asks again at the next stray)");
		}
	}

	// not asking any more: the mouse works as it did before the grab (it stops at the window's edge)
	Move(m, kCentreX + 300, kCentreY, true);
	step = Move(m, kCentreX + 349, kCentreY, true);
	Check(step.dx == 49 && !step.wantsWarp, "no longer asked back: the plain difference goes on and the pointer is left where it is");

	// a move that does come clears the count of failures
	PointerMotion n;

	PointerMotion_Forget(n);
	Move(n, kCentreX, kCentreY, true);
	Move(n, kCentreX + 300, kCentreY, true);
	PointerMotion_WarpAsked(n);
	n.failures = kPointerMostFailures - 1;
	Move(n, kCentreX, kCentreY, true);
	Check(n.failures == 0 && n.warpsWork, "a move that did come puts the count of failures back to nothing");
}

static void TestNotAsked()
{
	PointerMotion m;

	PointerMotion_Forget(m);
	Move(m, kCentreX, kCentreY, true);
	PointerStep step = Move(m, kCentreX + 300, kCentreY, true);
	Check(step.wantsWarp, "strayed: wants to ask");

	// the game could not ask (no grab, no window): nothing is waited for
	PointerMotion_WarpNotAsked(m);
	step = Move(m, kCentreX + 310, kCentreY, true);
	Check(step.dx == 10 && !m.warpPending, "asking was not possible: the events go on counting, and nothing waits for a move that was never asked");
}

static void TestHostilePositions()
{
	PointerMotion m;

	PointerMotion_Forget(m);
	Move(m, 0, 0, false);

	PointerStep step = Move(m, INT_MAX, INT_MAX, false);
	Check(step.dx == kPointerMostStepPerEvent && step.dy == kPointerMostStepPerEvent, "a position at the top of an int is held to the most one event can move (INT_MAX)");

	step = Move(m, INT_MIN, INT_MIN, false);
	Check(step.dx == -kPointerMostStepPerEvent && step.dy == -kPointerMostStepPerEvent, "and from the top of an int to the bottom, no overflow, held to the most the other way (INT_MIN)");

	step = Move(m, INT_MAX, INT_MIN, false);
	Check(step.dx == kPointerMostStepPerEvent && step.dy == 0, "a jump of a whole int range in one axis is held too, the other axis is not moved");

	step = Move(m, -32768, 32767, false);
	Check(step.dx >= -kPointerMostStepPerEvent && step.dx <= kPointerMostStepPerEvent && step.dy >= -kPointerMostStepPerEvent && step.dy <= kPointerMostStepPerEvent, "positions at the ends of X11's 16 bits stay inside the most too");

	// taken, with the middle of the window itself an extreme: no overflow in the distance from it either
	PointerMotion_Forget(m);
	PointerStep taken = PointerMotion_Move(m, INT_MIN, INT_MAX, true, INT_MAX, INT_MIN, 8, 8);
	Check(taken.wantsWarp && taken.dx == 0 && taken.dy == 0, "a window's middle and a position at opposite ends of an int: the distance does not overflow, it is far, and the first event is no movement");

	// a hostile event at exactly the middle, with no move asked: it is only a position
	PointerMotion_Forget(m);
	Move(m, kCentreX + 100, kCentreY, true);
	step = Move(m, kCentreX, kCentreY, true);
	Check(step.dx == -100 && step.dy == 0 && !m.warpPending, "an event at the middle with no move asked for is only a position: the difference counts, nothing is skipped");

	// a hostile event at exactly the middle, while a move IS asked: taken for it, it can only make the pointer known to be in the middle (no movement)
	PointerMotion_WarpAsked(m);
	step = Move(m, kCentreX, kCentreY, true);
	Check(step.dx == 0 && step.dy == 0 && m.known, "an event at the middle while a move is asked for is taken for the move: no movement, and nothing worse than that");
}

int main()
{
	TestPlainMovement();
	TestTheMoveBack();
	TestTheMoveNeverComes();
	TestNotAsked();
	TestHostilePositions();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		return 1;
	}

	puts("All checks passed");
	return 0;
}
