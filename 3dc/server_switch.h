// THE DEDICATED SERVER'S SWITCH: -dedicatedserver. Written 2026-12-04 for the AvP port.
//
// A dedicated server plays a game for players elsewhere, with nobody at it and no picture, on a machine that anyone on the internet can
// reach. (It is still one of the game's players, as every host in this game is: the host page's Start row makes the host a player, so
// the server's own marine stands idle where it starts, and the others can see it and, in a co-op game, kill it.)
// Its game therefore runs no developer tool: -dev counts as not given when this word is on the command line, at
// every place in the game that reads -dev, because every one of them asks CommandLineAsksForDev (command_line_word.h). That is what
// keeps Hudson, the saved screens and the rest of the developer tools off a server whatever its command line says. The game itself
// enforces it, not a setting of the program that starts it, so the rule holds for as long as the game does. And so this switch is a
// plain one, needing no -dev.
//
// What it turns on is only what a game that draws nothing needs to play exactly as a drawn one: the render seam's moves (render_seam.h),
// each proven on its own by a pair of runs on one PC, drawn against not drawn, compared frame by frame with the sim checksum
// (sim_checksum.h): equal with the move, parted without it. The rows named below are those measures' numbers in the project's desync
// table; each move's own commit says how it was proven. A game with -dev turns each on with its own switch; this one turns on all of
// them, the same way (ServerSwitch_TurnOnTheProvenMoves). Nothing else: none of the test harness's switches (a fixed frame time,
// skipping the drawing, saved screens, compares, counts), none of the controls that break a move on purpose (-render...wrong), not
// Hudson. tests/server_switch_test.cpp checks the list, flag by flag, against what winmain.cpp's own block for each switch turns on,
// and that nothing else reads -dev by itself.
//
// A server has no screen, so its game also makes no Direct3D device at all: winmain.cpp's block for this word turns on Headless
// (render_tripwire.h), a stand-in device that counts every call made to it, with the renderer that draws nothing, as -renderheadless
// does in a game with -dev, without that switch's control. It is not one of the proven moves above: whether a game with no device
// plays as a drawn one is what the null-renderer runs measure.
//
// The word "-server" was taken: it is the 1999 game's word for hosting a network game started from a lobby (winmain.cpp). It must
// never be given with this one: with no lobby, the game stops at once (Net_InitLobbiedGame, networking.cpp). A dedicated server hosts
// by itself (relay_auto.h).

#ifndef SERVER_SWITCH_H
#define SERVER_SWITCH_H

#include <stdint.h>

// The word itself, in one place: the command line's whole word (command_line_word.h), as every switch is read
constexpr char ServerSwitch_Word[] = "-dedicatedserver";

// The proven moves' own switches, the ones a game with -dev turns on one by one. The dedicated server's game turns on the same, together.
// Each is one row of the desync table, proven drawn against skipped with the sim checksum.
constexpr const char *ServerSwitch_TheProvenSwitches[] =
{
	"-renderownrandom",           // rows 2b and 4: the drawing draws its random numbers from a ring of its own
	"-renderroomsinthetick",      // row 5: the rooms in play are decided by the sim's step
	"-renderwaterinthetick",      // row 6: every water is checked by the step, not only the water on screen
	"-renderlightsinthetick",     // row 7: where every light is is set by the step
	"-rendermodelsinthetick",     // row 12: every animated model is updated by the step, and its gore with it
	"-renderparticlesinthetick",  // rows 8, 11 and 13: the particles, ripples, trails, explosions and decals move in the step
	"-rendergunintick",           // rows 14 and 21: the player's weapon model is worked out in the step, for every species
	"-renderfireinthetick",       // row 16: a burning thing's fire is made by the step
	"-renderplayerrandom",        // row 17: the player's weapon draws from the sim's rings
	"-renderfixeddetail",         // row 18: the game's own effects take the starting detail setting on every machine
};

constexpr int ServerSwitch_TheProvenSwitchCount = (int)(sizeof(ServerSwitch_TheProvenSwitches) / sizeof(ServerSwitch_TheProvenSwitches[0]));

// Turns on the proven moves, as winmain.cpp's block for each of those switches does, with the moves each one takes along with it. Once,
// at the start, before the first frame (winmain.cpp, right after -dev is read).
void ServerSwitch_TurnOnTheProvenMoves(void);

// THE FRAME RATE (added 2026-12-04 for the AvP port). A game with a screen waits for the screen at the end of every frame. A server
// draws nothing and has no screen to wait for, so with nothing else it would run its frames as fast as the processor goes, a core flat
// out with tiny frames. It holds its frames to a fixed rate of its own instead, the rate its players' test games keep: 60 a second.
int const kServerSwitchFramesPerSecond = 60;

// Whether this game is a dedicated server's: set once, by winmain.cpp's block for the word, before the first frame
extern bool ServerSwitch_IsOn;

// When is the frame after this one due, given when this one was due and what the clock says now, all in the clock's counts? It counts
// from when this frame was due, not from when it really went, so a late frame is made up by the next one and the rate holds on average.
// A frame later than a whole frame more (a level loading) starts the count again from now, instead of a burst of frames to catch up.
inline long long ServerSwitch_NextFrameDue(long long thisFrameWasDue, long long now, long long countsEachFrame)
{
	long long const next = thisFrameWasDue + countsEachFrame;

	return now - next > countsEachFrame ? now : next;
}

// Waits until the next frame is due (ServerSwitch_NextFrameDue), sleeping a millisecond at a time. Once at the end of every frame of a
// dedicated server's game (winmain.cpp), whose block for the word also turns the fine timer on (GameClock_FineTimer, game_clock.h):
// without it a 1 ms sleep on Windows is the ordinary timer step, about 16 ms, and the frames come unevenly.
void ServerSwitch_HoldToTheFrameRate(void);

// THE SERVERS IT USES (added 2026-12-04 for the AvP port). A player's game uses a line of servers.cfg that the game didn't ship with
// only once the player has said yes to it (relay_list.cpp, TheLineIsAgreed): servers.cfg is a file anyone can be told to replace, and a
// planted line would send the player's key and address to a stranger's server. A server has nobody at it to say yes, so the line of
// its own relay, which sits on the server's private network (New York's is 10.17.0.5), could never be used. So a server's game uses a
// line with no yes, but only one whose address is on a private network (10.x, 172.16.x to 172.31.x, 192.168.x) or this machine (127.x):
// never one out on the internet, which a planted line would need, to reach a stranger. A line's key is checked before a byte goes, as
// every line's is. The address is the line's, its first number in the highest byte (servers_cfg.h).
inline bool ServerSwitch_UsesWithoutAYes(uint32_t address)
{
	uint32_t const first = address >> 24;
	uint32_t const second = (address >> 16) & 0xFF;

	return first == 10 || (first == 172 && second >= 16 && second <= 31) || (first == 192 && second == 168) || first == 127;
}

#endif
