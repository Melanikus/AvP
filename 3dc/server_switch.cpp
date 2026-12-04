// THE DEDICATED SERVER'S SWITCH, what it turns on (server_switch.h). Written 2026-12-04 for the AvP port.
//
// Each line of ServerSwitch_TurnOnTheProvenMoves is what winmain.cpp's own block for one of the proven switches turns on, so a dedicated
// server's game plays as a game given those switches with -dev does. tests/server_switch_test.cpp reads those blocks and checks that
// this sets exactly the same, no more and no less. After it, the server's frame rate (server_switch.h), which the test runs on a clock
// of its own.
#include "server_switch.h"

#include "fast_random.h"
#include "game_clock.h"

// The render seam's moves (render_seam.cpp, where they are explained)
extern bool RenderSeam_RoomsInTheTick;
extern bool RenderSeam_WaterInTheTick;
extern bool RenderSeam_LightsInTheTick;
extern bool RenderSeam_ModelsInTheTick;
extern bool RenderSeam_ParticlesInTheTick;
extern bool RenderSeam_GunInTheTick;
extern bool RenderSeam_FireInTheTick;
extern bool RenderSeam_PlayerRandom;
extern bool RenderSeam_FixedDetail;

void ServerSwitch_TurnOnTheProvenMoves(void)
{
	// -renderownrandom: the drawing's random numbers come from a ring of its own, so whatever is or isn't drawn never moves the sim's
	FastRandom_DrawingRingOn(true);

	// -renderroomsinthetick: which rooms are in play is decided by the sim's step, not by what the camera sees
	RenderSeam_RoomsInTheTick = true;

	// -renderwaterinthetick: every water of the level is checked by the step
	RenderSeam_WaterInTheTick = true;

	// -renderlightsinthetick: where every light is is set by the step
	RenderSeam_LightsInTheTick = true;

	// -rendermodelsinthetick: every animated model is updated by the step
	RenderSeam_ModelsInTheTick = true;

	// -renderparticlesinthetick: the particles, ripples, scent trails, explosions and decals move in the step
	RenderSeam_ParticlesInTheTick = true;

	// -rendergunintick: the player's weapon model is worked out in the step
	RenderSeam_GunInTheTick = true;

	// -renderfireinthetick: a burning thing's fire and glow are made by the step
	RenderSeam_FireInTheTick = true;

	// -renderplayerrandom: the player's weapon draws its random numbers from the sim's rings
	RenderSeam_PlayerRandom = true;

	// -renderfixeddetail: the game's own effects take the starting detail setting, the same on every machine
	RenderSeam_FixedDetail = true;
}

// ---- The frame rate (server_switch.h). Added 2026-12-04 for the AvP port.

bool ServerSwitch_IsOn = false;

void ServerSwitch_HoldToTheFrameRate(void)
{
	static int64_t countsEachSecond = 0;
	static int64_t frameDue = 0;

	// The first time, the clock's rate is read, and this frame counts as due now
	if (countsEachSecond <= 0)
	{
		GameClock_CounterPerSecond(&countsEachSecond);
		GameClock_Counter(&frameDue);
	}

	// A clock that gives no rate can't be held to one: the frames then go as they come
	if (countsEachSecond <= 0)
	{
		return;
	}

	int64_t const countsEachFrame = countsEachSecond / kServerSwitchFramesPerSecond;
	int64_t now = 0;

	GameClock_Counter(&now);
	frameDue = ServerSwitch_NextFrameDue(frameDue, now, countsEachFrame);

	while (now < frameDue)
	{
		GameClock_Sleep(1);
		GameClock_Counter(&now);
	}
}
