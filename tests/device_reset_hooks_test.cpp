// The test of the hooks that let go of what else lives on the card alone before the device is reset (avpx/renderer/shared/device_reset_hooks.cpp). Written 2026-11-23 by
// Melanikus (Frost) for the AvP port.
//
// WHAT IT TESTS
//
// Direct3D refuses to reset a device while anything on the card alone is held, and the game then stays lost (Drake's second hole in the level editor's live
// picker panes' safety case). The hooks are how a part of the program the game knows nothing of (the editor's live panes) lets go of its own in time:
//   (1) every hook added is called once by DeviceReset_ReleaseAll, with its own owner, the last added first; called again at each reset
//   (2) refused, nothing added: no owner, no hook, an owner already added
//   (3) a hook that adds one while the hooks are being called is refused, and every hook is still called once
//   (4) at most kMostDeviceResetHooks at once: one more is refused
// A hook stays for the rest of the program (the one owner, the editor's panes, lives as long as it), so each part goes on from the list the part before
// left, and what is held is read from the calls a reset makes.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles it with device_reset_hooks.cpp alone. The program gives back a non-zero result if anything failed.
//
// RED FIRST: on the stand-in that keeps no hook, every check fails (nothing is ever called).
// Modified 2026-12-01 by Melanikus (Frost) for the AvP port: DeviceReset_Remove and DeviceReset_Count are gone (nothing but this test called them), so
// the parts that took hooks away are gone, and what is held is counted from the calls.

#include <stdio.h>
#include <algorithm>
#include <string>
#include <vector>

#include "device_reset_hooks.h"

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// each owner is a number; a hook writes the owner's number into the list of calls
static std::vector<int> calls;

static void Note(void *owner)
{
	calls.push_back(*static_cast<int *>(owner));
}

static int owners[kMostDeviceResetHooks + 2];

// a hook that tries to add owner 90 while the hooks are being called
static int meddler = 99;
static int ninety = 90;
static bool addedDuring = true;

static void Meddle(void *owner)
{
	calls.push_back(*static_cast<int *>(owner));
	addedDuring = DeviceReset_Add(&ninety, Note);
}

// one reset: the owners called, in order, and the list emptied for the next
static std::string Reset()
{
	DeviceReset_ReleaseAll();

	std::string all;

	for (int one : calls)
	{
		all += (all.empty() ? "" : " ") + std::to_string(one);
	}

	calls.clear();
	return all.empty() ? "none" : all;
}

int main()
{
	printf("device_reset_hooks_test: what else lives on the card alone, let go before the device is reset\n");

	for (size_t i = 0; i < kMostDeviceResetHooks + 2; i++)
	{
		owners[i] = (int)i;
	}

	// ---- (1) every hook called once, with its own owner, the last added first; and again at the next reset
	bool const added1 = DeviceReset_Add(&owners[1], Note);
	bool const added2 = DeviceReset_Add(&owners[2], Note);
	std::string const first = Reset();
	std::string const second = Reset();

	Check(added1 && added2, "(1) two owners' hooks added");
	Check(first == "2 1", "(1) a reset calls each once, with its own owner, the last added first (called: " + first + ")");
	Check(second == "2 1", "(1) and the next reset calls them again (called: " + second + ")");

	// ---- (2) refused, nothing added
	bool const noOwner = DeviceReset_Add(nullptr, Note);
	bool const noHook = DeviceReset_Add(&owners[3], nullptr);
	bool const twice = DeviceReset_Add(&owners[1], Note);
	std::string const afterRefused = Reset();

	Check(!noOwner && !noHook && !twice && afterRefused == "2 1", "(2) no owner, no hook, and an owner already added: each refused, nothing added (called: " +
		afterRefused + ")");

	// ---- (3) a hook that adds one while the hooks are being called is refused; every hook is still called once, and the one it tried to add never is
	DeviceReset_Add(&meddler, Meddle);
	std::string const meddled = Reset();
	bool const refusedDuring = !addedDuring;
	std::string const afterMeddle = Reset();

	Check(meddled == "99 2 1" && refusedDuring && afterMeddle == "99 2 1", "(3) a hook adding owner 90 while the hooks are called is refused, and each hook is "
		"called once (called: " + meddled + ", then " + afterMeddle + ")");

	// ---- (4) at most kMostDeviceResetHooks: three are held (1, 2 and the meddler), so the rest up to the most are added, and one more is refused
	size_t addedRest = 0;

	for (size_t i = 3; i < kMostDeviceResetHooks; i++)
	{
		addedRest += DeviceReset_Add(&owners[i], Note) ? 1 : 0;
	}

	bool const oneMore = DeviceReset_Add(&owners[kMostDeviceResetHooks], Note);
	std::string const full = Reset();
	size_t const calledAtFull = full == "none" ? 0 : (size_t)std::count(full.begin(), full.end(), ' ') + 1;

	Check(addedRest == kMostDeviceResetHooks - 3 && !oneMore && calledAtFull == kMostDeviceResetHooks, "(4) " + std::to_string((unsigned long long)kMostDeviceResetHooks) +
		" owners held, and one more refused (" + std::to_string((unsigned long long)calledAtFull) + " called at a reset)");

	// ---- (5) a loss asked for at a frame: that frame alone, and only for a whole number of frames in range
	{
		int asked = 0, at = 0;
		bool const none = DeviceReset_AskedNow();
		bool refused = true;

		for (char const *wrong : { "", "0", "-3", "+3", "3x", "3.5", " 3", "1000001", "99999999", "123456789", "4294967299" })
		{
			refused = refused && !DeviceReset_AskAt(wrong) && !DeviceReset_AskedNow();
		}

		bool const read = DeviceReset_AskAt("3 -renderweather=rain");

		for (int frame = 1; frame <= 10; frame++)
		{
			if (DeviceReset_AskedNow())
			{
				asked++;
				at = frame;
			}
		}

		Check(!none && refused && !DeviceReset_AskAt(nullptr), "(5) no loss is asked for with no word, nor for one that is no whole number of 1 to 1,000,000 frames");
		Check(read && asked == 1 && at == 3, "(5) asked at frame 3: that frame alone (" + std::to_string(asked) + " times, last at " + std::to_string(at) + ")");
		Check(DeviceReset_AskAt("1000000"), "(5) the most is read");
	}

	printf(checksFailed ? "device_reset_hooks_test: %d checks FAILED\n" : "device_reset_hooks_test: all checks passed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
