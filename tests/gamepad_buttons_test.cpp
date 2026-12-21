// The test of a game pad's buttons, as the game's sixteen (avpx/platform/shared/gamepad_buttons.h). Written 2026-12-21 for the AvP port.
//
// WHAT IT'S FOR: the game reads up to four pads. It looked at each one that was plugged in, but read the buttons and the triggers of the first
// pad every time, whichever it was looking at: a player whose only pad was in another slot had its sticks working and every button dead, and
// with two pads in, the first pad's buttons counted twice and the second's never. Now each pad's own buttons are read, and any pad's press
// counts. The sums are in the header, which needs nothing of Windows, so they're run here; how the game calls them is read in its source.

#include "gamepad_buttons.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include "source_slice.h"

static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

static void Fail(const std::string &why)
{
	Check(false, why);
}

// A source file, as text, from the top of the repository, with its CRs taken out. The names are this file's own, never from outside.
static std::string ReadSource(const char *name)
{
	FILE *file = fopen(name, "rb");
	std::string text;

	if (!file)
	{
		return text;
	}

	char block[4096];
	size_t got = 0;

	while ((got = fread(block, 1, sizeof(block), file)) > 0)
	{
		for (size_t i = 0; i < got; i++)
		{
			if (block[i] != '\r')
			{
				text += block[i];
			}
		}
	}

	fclose(file);
	return text;
}

static bool Has(const std::string &text, const char *words)
{
	return text.find(words) != std::string::npos;
}

static int CountHeld(unsigned char const *buttons)
{
	int held = 0;

	for (int i = 0; i < NUMPADBUTTONS; i++)
	{
		held += buttons[i] ? 1 : 0;
	}

	return held;
}

static void TestEachButton()
{
	struct OneButton
	{
		unsigned short bit;
		int button;
		char const *name;
	};

	OneButton const all[] =
	{
		{ kPadButtonX, X, "X" }, { kPadButtonA, A, "A" }, { kPadButtonY, Y, "Y" }, { kPadButtonB, B, "B" },
		{ kPadLeftShoulder, LB, "the left bumper" }, { kPadRightShoulder, RB, "the right bumper" }, { kPadBack, BACK, "Back" }, { kPadStart, START, "Start" },
		{ kPadLeftThumb, LEFTCLICK, "the left stick's click" }, { kPadRightThumb, RIGHTCLICK, "the right stick's click" },
		{ kPadDpadUp, DUP, "up" }, { kPadDpadDown, DDOWN, "down" }, { kPadDpadLeft, DLEFT, "left" }, { kPadDpadRight, DRIGHT, "right" }
	};

	for (OneButton const &one : all)
	{
		unsigned char buttons[NUMPADBUTTONS] = { 0 };

		GamePad_AddButtons(one.bit, 0, 0, buttons);
		Check(buttons[one.button] && CountHeld(buttons) == 1, std::string(one.name) + " held is that button, and only it");
	}

	unsigned char buttons[NUMPADBUTTONS] = { 0 };

	GamePad_AddButtons(0, kPadTriggerThreshold + 1, 0, buttons);
	Check(buttons[LT] && CountHeld(buttons) == 1, "the left trigger pressed past its threshold is LT, and only it");
	memset(buttons, 0, sizeof(buttons));
	GamePad_AddButtons(0, 0, 255, buttons);
	Check(buttons[RT] && CountHeld(buttons) == 1, "and the right trigger all the way is RT");
	memset(buttons, 0, sizeof(buttons));
	GamePad_AddButtons(0, kPadTriggerThreshold, kPadTriggerThreshold, buttons);
	Check(CountHeld(buttons) == 0, "a trigger only resting at its threshold is not pressed");
	memset(buttons, 0, sizeof(buttons));
	GamePad_AddButtons(0xFFFF, 255, 255, buttons);
	Check(CountHeld(buttons) == NUMPADBUTTONS, "everything at once is all sixteen, and no more (the bits no button has are left out)");
}

// The bug: with only the second pad in, its buttons were never seen. Each pad adds its own, and a press on any pad counts.
static void TestEveryPadCounts()
{
	unsigned char buttons[NUMPADBUTTONS] = { 0 };

	// The first pad plugged in and idle, the second pressing A and the right trigger
	GamePad_AddButtons(0, 0, 0, buttons);
	GamePad_AddButtons(kPadButtonA, 0, 200, buttons);
	Check(buttons[A] && buttons[RT] && CountHeld(buttons) == 2, "a press on the second pad counts, with the first idle");

	// The first pad pressing X, the second Start: both count
	memset(buttons, 0, sizeof(buttons));
	GamePad_AddButtons(kPadButtonX, 0, 0, buttons);
	GamePad_AddButtons(kPadStart, 0, 0, buttons);
	Check(buttons[X] && buttons[START] && CountHeld(buttons) == 2, "and with two pads pressing, both presses count");

	// Adding never takes away: a button one pad holds stays held whatever another does
	memset(buttons, 0, sizeof(buttons));
	GamePad_AddButtons(kPadButtonB, 0, 0, buttons);
	GamePad_AddButtons(0, 0, 0, buttons);
	Check(buttons[B], "an idle pad read after a pressing one doesn't let go of its press");
}

// How the game calls it, read in its source: inside the loop over the pads, only the pad being looked at is read for its buttons
static void TestTheGameReadsEachPad()
{
	std::string const input = ReadSource("avpx/platform/windows/di_func.cpp");
	std::string const loop = SourceSlice(input, "void ReadJoysticks(void)", "BOOL ReadJoystick(void)", kSliceEndFromTheStart, Fail);

	Check(Has(loop, "GamePad_AddButtons(g_Controllers[i].state.Gamepad.wButtons, g_Controllers[i].state.Gamepad.bLeftTrigger, g_Controllers[i].state.Gamepad.bRightTrigger, GamePadButtons);"),
		"SOURCE: each pad plugged in adds its own buttons and triggers");
	Check(loop.find("g_Controllers[0]") == std::string::npos, "SOURCE: and no pad's buttons are read from the first pad's");
	Check(Has(input, "static_assert(kPadButtonA == XINPUT_GAMEPAD_A") && Has(input, "static_assert(kPadTriggerThreshold == XINPUT_GAMEPAD_TRIGGER_THRESHOLD"),
		"SOURCE: and the header's copies of XInput's numbers are checked against XInput's own when the game is built");
}

int main()
{
	printf("A game pad's buttons:\n");

	TestEachButton();
	TestEveryPadCounts();
	TestTheGameReadsEachPad();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "All checks passed");

	return checksFailed ? 1 : 0;
}
