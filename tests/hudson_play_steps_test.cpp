// The test of the thinking behind Hudson playing a level on foot. Written 2026-11-06 by Melanikus for the AvP port.
//
// WHAT IT TESTS
//
// 3dc/avp/hudson_play_steps.h: reading a level's list of steps, which comes from outside the code, and the sums for steering and for getting stuck. Every refusal of a
// bad file is checked by its exact reason, so a later check can't hide a missing one. It also reads the real list of each of the 32 levels.
//
// WHAT IT DOESN'T TEST
//
// Whether he really gets through a level, or whether the lists are right about the levels. hudson_play.cpp is too tied to the rest of the game to compile here, so only the
// game building checks it, and only a run shows what it does. In particular a sum here being right doesn't show the game turns the way the sum says it does.

#include <stdio.h>
#include <string>
#include <vector>

#include "hudson_play_steps.h"
#include "hudson_net_other.h"

static int checksFailed = 0;

static void Check(bool passed, char const *what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

// A list that has to be refused, for exactly this reason, and with nothing kept from it
static void Refused(std::string const &text, std::string const &reason)
{
	std::vector<HudsonPlayStep> steps;
	std::string whyNot;
	bool const read = HudsonPlay_ReadSteps(text, &steps, &whyNot);

	if (read || whyNot != reason)
	{
		printf("    wanted \"%s\", got \"%s\"\n", reason.c_str(), read ? "(it was read)" : whyNot.c_str());
	}

	Check(!read && whyNot == reason && steps.empty(), reason.c_str());
}

static std::vector<HudsonPlayStep> Read(std::string const &text, char const *what)
{
	std::vector<HudsonPlayStep> steps;
	std::string whyNot;
	bool const read = HudsonPlay_ReadSteps(text, &steps, &whyNot);

	if (!read)
	{
		printf("    refused: %s\n", whyNot.c_str());
	}

	Check(read, what);
	return steps;
}

static void TestAGoodList()
{
	printf("A good list\n");

	std::vector<HudsonPlayStep> const steps = Read("# a comment\n\npress 1 2 3 | one\r\nwalk -4 5 -6 | two words  \npickup 7 8 9 | three\ndestroy 10 11 12 | four\nkill 13 14 15 | five", "every kind of step is read, with its comments, blank lines and line ends");

	Check(steps.size() == 5, "five steps");

	if (steps.size() == 5)
	{
		Check(steps[0].kind == kHudsonPlayPress && steps[0].x == 1 && steps[0].y == 2 && steps[0].z == 3 && steps[0].name == "one", "press, with its place and name");
		Check(steps[1].kind == kHudsonPlayWalkInto && steps[1].x == -4 && steps[1].y == 5 && steps[1].z == -6 && steps[1].name == "two words", "walk, numbers below nothing, a name of two words and the spaces after it gone");
		Check(steps[2].kind == kHudsonPlayPickUp, "pickup");
		Check(steps[3].kind == kHudsonPlayDestroy, "destroy");
		Check(steps[4].kind == kHudsonPlayKill, "kill");
	}

	// goto: a place and nothing else, no object of that name (the lane probe v3's list, Frost 2026-11-20: a "walk" step with no switch of its name was gone past unwalked)
	std::vector<HudsonPlayStep> const places = Read("goto 52902 595 15587 | gold 1 of 10: gencor05\n", "a goto line is read");

	Check(places.size() == 1 && places[0].kind == kHudsonPlayGoTo && places[0].x == 52902 && places[0].y == 595 && places[0].z == 15587 && places[0].name == "gold 1 of 10: gencor05",
		"goto, a place with a name for the log");

	// teleport: a logged cheat to a place, for a lift he can't board (the full Genshd1 run, Frost 2026-11-20: liftcar01's car has no landing at its foot, so he stood
	// below it; Bishop: "ride it if he can, otherwise teleport to its far stop, and log it")
	std::vector<HudsonPlayStep> const moves = Read("teleport -105091 -1949 -25315 | liftcar01's top: no landing at its foot\n", "a teleport line is read");

	Check(moves.size() == 1 && moves[0].kind == kHudsonPlayMoveTo && moves[0].x == -105091 && moves[0].y == -1949 && moves[0].z == -25315 &&
		moves[0].name == "liftcar01's top: no landing at its foot", "teleport, a place and why, for the log");

	// FLARES (flares=yes, the lane probe; the owner 11-20: "throwing flares when aliens approach him"): one at an alien he can see within 8 m, once he faces it, and not
	// again for a while
	Check(HudsonPlay_FlareIsDue(7999, true, 0, false), "an alien he sees 8 m away or nearer: a flare, the first");
	Check(!HudsonPlay_FlareIsDue(8000, true, 0, false) && !HudsonPlay_FlareIsDue(3000, false, 0, false), "not one further off, nor one he can't see");
	Check(!HudsonPlay_FlareIsDue(3000, true, kHudsonPlayFlareEvery - 1, true) && HudsonPlay_FlareIsDue(3000, true, kHudsonPlayFlareEvery, true), "and not again until the wait is over");
	Check(HudsonPlay_FacesItToThrow(kHudsonPlayFlareFacing) && HudsonPlay_FacesItToThrow(-kHudsonPlayFlareFacing) && !HudsonPlay_FacesItToThrow(kHudsonPlayFlareFacing + 1),
		"thrown once he faces it, either side");

	std::vector<HudsonPlayStep> reused;
	std::string whyNot;

	HudsonPlay_ReadSteps("press 1 2 3 | one\n", &reused, &whyNot);
	Check(HudsonPlay_ReadSteps("kill 4 5 6 | two\n", &reused, &whyNot) && reused.size() == 1 && reused[0].name == "two", "nothing is left over from a file read earlier");

	// The most that's allowed of everything
	Check(Read("press 64000000 -64000000 0 | a\n", "the furthest place there is").size() == 1, "and it's one step");
	Check(Read("press 1 2 3 | " + std::string(80, 'n') + "\n", "the longest name").size() == 1, "and it's one step");
	Check(Read("press 1 2 3 | ~ !\n", "the first and last plain characters are fine in a name").size() == 1, "and it's one step");

	std::string fullList;

	for (int i = 0; i < 256; i++)
	{
		fullList += "press 1 2 3 | a\n";
	}

	Check(Read(fullList, "the most steps").size() == 256, "and all of them are kept");
	Read("# " + std::string(298, 'x') + "\npress 1 2 3 | a\n", "the longest line");
	Read(std::string(256 * 1024 - 17, '\n') + "press 1 2 3 | a\n\n", "the biggest file");
}

static void TestBadFiles()
{
	printf("Bad files\n");

	Refused("", "there are no steps");
	Refused("# only a comment\n\n", "there are no steps");
	Refused(std::string(256 * 1024 + 1, '\n'), "the file is too big");
	Refused("# " + std::string(299, 'x') + "\n", "line 1: the line is too long");
	Refused("press 1 2 3\n", "line 1: a step needs a bar and a name");
	Refused("press 1 2 3 |\n", "line 1: a step needs a bar and a name");
	Refused("press 1 2 3 | " + std::string(81, 'n') + "\n", "line 1: that can't be a name");
	Refused("press 1 2 3 | a\tb\n", "line 1: that can't be a name");
	Refused(std::string("press 1 2 3 | a\x7f" "b\n"), "line 1: that can't be a name");
	Refused(std::string("press 1 2 3 | a\xc3\xa9\n"), "line 1: that can't be a name");
	Refused("press 1 2 3 | a | b\n", "line 1: that can't be a name");
	Refused("leap 1 2 3 | a\n", "line 1: this file doesn't use that word");   // ("jump" is a step now: the bypass dais, Frost 2026-11-20)
	Refused("Press 1 2 3 | a\n", "line 1: this file doesn't use that word");
	Refused(" | a\n", "line 1: this file doesn't use that word");
	Refused(std::string("\xef\xbb\xbfpress 1 2 3 | a\n"), "line 1: this file doesn't use that word");
	Refused("press 1 2 | a\n", "line 1: a step needs a place");
	Refused("press 1 2 3 4 | a\n", "line 1: a step needs a place");
	Refused("press  1 2 3 | a\n", "line 1: a step needs a place");
	Refused("press | a\n", "line 1: a step needs a place");
	Refused("press  1 2 | a\n", "line 1: that isn't a place");
	Refused("press x 2 3 | a\n", "line 1: that isn't a place");
	Refused("press 1 x 3 | a\n", "line 1: that isn't a place");
	Refused("press 1 2 x | a\n", "line 1: that isn't a place");
	Refused("press 1a 2 3 | a\n", "line 1: that isn't a place");
	Refused("press 1 2 3/ | a\n", "line 1: that isn't a place");
	Refused("press - 2 3 | a\n", "line 1: that isn't a place");
	Refused("press 64000001 2 3 | a\n", "line 1: that isn't a place");
	Refused("press 1 -64000001 3 | a\n", "line 1: that isn't a place");
	Refused("press 99999999 2 3 | a\n", "line 1: that isn't a place");

	// This one wraps round to 1 in a whole number of the usual size, so without the limit on digits it would look like a good place
	Refused("press 4294967297 2 3 | a\n", "line 1: that isn't a place");

	std::string tooMany;

	for (int i = 0; i < 257; i++)
	{
		tooMany += "press 1 2 3 | a\n";
	}

	Refused(tooMany, "line 257: too many steps");

	// Nothing is kept from a file with one bad line in it, and the reason gives the right line
	Refused("press 1 2 3 | a\n\n# comment\nnope\n", "line 4: a step needs a bar and a name");
}

static void TestSteering()
{
	printf("Steering\n");

	Check(HudsonPlay_AngleToTurn(0, 65536, 0, 100) == 0, "facing it: no turn");
	Check(HudsonPlay_AngleToTurn(0, 65536, 100, 0) == 1024, "it's on his right: a quarter of a turn to the right");
	Check(HudsonPlay_AngleToTurn(0, 65536, -100, 0) == -1024, "it's on his left: a quarter of a turn to the left");
	Check(HudsonPlay_AngleToTurn(65536, 0, 0, 100) == -1024, "facing the other way, the same sum");

	// Facing almost straight back, a hair to one side, so that the plain sum comes to three quarters of a turn one way. The short way is a quarter of a turn the other.
	Check(HudsonPlay_AngleToTurn(-1, -65536, 100, 0) > -1030 && HudsonPlay_AngleToTurn(-1, -65536, 100, 0) < -1020, "the short way round, to the left, when the plain sum says three quarters to the right");
	Check(HudsonPlay_AngleToTurn(1, -65536, -100, 0) > 1020 && HudsonPlay_AngleToTurn(1, -65536, -100, 0) < 1030, "the short way round, to the right, when the plain sum says three quarters to the left");
	Check(HudsonPlay_AngleToTurn(0, 0, 100, 0) == 0, "facing nowhere: no turn");
	Check(HudsonPlay_AngleToTurn(65536, 0, 0, 0) == 0, "going nowhere: no turn");

	// A frame of a sixtieth of a second turns 2000 x 1092 / 65536 = 33 units at full
	Check(HudsonPlay_TurnControl(4000, 2000, 1092) == 65536, "further than a frame can turn: full to the right");
	Check(HudsonPlay_TurnControl(-4000, 2000, 1092) == -65536, "further than a frame can turn: full to the left");

	int const control = HudsonPlay_TurnControl(10, 2000, 1092);
	int const turned = (int)((double)control / 65536.0 * 2000.0 * 1092.0 / 65536.0 + 0.5);

	Check(control > 0 && control < 65536 && turned == 10, "just enough to turn the rest of the way, and no further");
	Check(HudsonPlay_TurnControl(-10, 2000, 1092) < 0, "and the same to the left");
	Check(HudsonPlay_TurnControl(0, 2000, 1092) == 0, "nothing to turn: no control");
	Check(HudsonPlay_TurnControl(100, 2000, 0) == 0, "a frame that takes no time can't turn");
	Check(HudsonPlay_TurnControl(100, 2000, -5) == 0, "nor one that takes less than none");
	Check(HudsonPlay_TurnControl(100, 0, 1092) == 0, "nor can a player who has no turning speed");

	Check(HudsonPlay_MayWalk(0) && HudsonPlay_MayWalk(511) && HudsonPlay_MayWalk(-511), "roughly facing the way: he walks");
	Check(!HudsonPlay_MayWalk(512), "too far to the right: he turns first");
	Check(!HudsonPlay_MayWalk(-512), "too far to the left: he turns first");
	Check(HudsonPlay_AimedWell(0) && HudsonPlay_AimedWell(59) && HudsonPlay_AimedWell(-59), "aimed: he fires");
	Check(!HudsonPlay_AimedWell(60), "too far to the right: he doesn't fire yet");
	Check(!HudsonPlay_AimedWell(-60), "too far to the left: he doesn't fire yet");

	Check(HudsonPlay_ReachedPoint(0, 0, 0, 700, 2500), "standing on it");
	Check(HudsonPlay_ReachedPoint(700, 0, 0, 700, 2500), "just close enough across");
	Check(!HudsonPlay_ReachedPoint(701, 0, 0, 700, 2500), "too far along one way");
	Check(!HudsonPlay_ReachedPoint(0, 701, 0, 700, 2500), "too far along the other");
	Check(!HudsonPlay_ReachedPoint(600, 600, 0, 700, 2500), "too far on the slant, though close along each way");
	Check(HudsonPlay_ReachedPoint(0, 0, 2500, 700, 2500) && HudsonPlay_ReachedPoint(0, 0, -2500, 700, 2500), "just close enough up and down");
	Check(!HudsonPlay_ReachedPoint(0, 0, 2501, 700, 2500), "the floor below isn't reached");
	Check(!HudsonPlay_ReachedPoint(0, 0, -2501, 700, 2500), "nor is the floor above");
	Check(!HudsonPlay_ReachedPoint(65536, 65536, 0, 700, 2500), "a distance whose square is too big for a whole number doesn't wrap round to nothing");
}

// WHO HE FIGHTS among the other players, and WHO GOES OVER for the smoke test (hudson_net_other.h). Added 2026-12-04 for the AvP port,
// for a deathmatch with a dedicated server's idle marine, or with a Hudson host that plays.
static void TestTheOtherPlayers()
{
	printf("Who he fights, and who goes over for the look\n");

	uint32_t const host = 7, joiner = 12, secondJoiner = 13;

	// The fight in a deathmatch with the host's marine idle (idlehost=yes): the other joiner, never the host's marine
	Check(HudsonNet_FightsThisPlayer(true, joiner, host, true), "in a deathmatch he fights the other joiner");
	Check(!HudsonNet_FightsThisPlayer(true, host, host, true), "but never an idle host's marine, which nobody plays on a dedicated server");
	Check(!HudsonNet_FightsThisPlayer(true, joiner, 0, true), "and with an idle host, until he's told which body is the host's, nobody");

	// With a host that plays (a Hudson host): every other player, the host too
	Check(HudsonNet_FightsThisPlayer(true, host, host, false), "a host that plays is fought like anyone else");
	Check(HudsonNet_FightsThisPlayer(true, joiner, 0, false), "and on that host itself, every joiner is");

	// Nobody in co-op, and nobody without an ID
	Check(!HudsonNet_FightsThisPlayer(false, joiner, host, false), "in co-op nobody: the other players are on his side, as before");
	Check(!HudsonNet_FightsThisPlayer(false, joiner, host, true), "nor in co-op with an idle host");
	Check(!HudsonNet_FightsThisPlayer(true, 0, host, false), "and a player with no ID is nobody");

	// The look: a joiner goes over to the host, as in every pair; of two joiners only one goes
	Check(HudsonNet_GoesOverForTheLook(joiner, host, host), "a joiner whose other player is the host goes over to him, as in every pair");
	Check(HudsonNet_GoesOverForTheLook(joiner, secondJoiner, 0), "told no host yet, he goes, as before");
	Check(HudsonNet_GoesOverForTheLook(secondJoiner, joiner, host), "of two joiners, the one with the higher ID goes over");
	Check(!HudsonNet_GoesOverForTheLook(joiner, secondJoiner, host), "and the one with the lower ID waits where he started");
	Check(HudsonNet_GoesOverForTheLook(joiner, secondJoiner, host) != HudsonNet_GoesOverForTheLook(secondJoiner, joiner, host), "so exactly one of the two goes");
}

// WHICH OTHER PLAYER he goes by (hudson_net_other.h). Added 2026-12-04 for the AvP port, for two joiners of a dedicated server, and for
// three marines with a Hudson host.
static void TestTheOtherOne()
{
	printf("The other player he goes by\n");

	uint32_t const host = 7;

	// A pair: the joiner's only other player is the host, and the host (told no host) has only the joiner
	uint32_t const justTheHost[] = { host };
	Check(HudsonNet_TheOtherOne(justTheHost, 1, host, false) == 0, "a joiner whose only other player is the host goes by the host, as every pair has");
	Check(HudsonNet_TheOtherOne(justTheHost, 1, host, true) == -1, "but never an idle one, even with nobody else there: he waits for another joiner");
	uint32_t const justTheJoiner[] = { 12 };
	Check(HudsonNet_TheOtherOne(justTheJoiner, 1, 0, false) == 0, "the host, told no host's ID, goes by the joiner");

	// A dedicated server (idlehost=yes): its idle marine and the other joiner, in either order
	uint32_t const hostFirst[] = { host, 12 };
	Check(HudsonNet_TheOtherOne(hostFirst, 2, host, true) == 1, "with the server's marine listed first, he goes by the other joiner");
	uint32_t const hostLast[] = { 12, host };
	Check(HudsonNet_TheOtherOne(hostLast, 2, host, true) == 0, "with it listed last, he goes by the other joiner too");
	uint32_t const hostBetween[] = { host, 12, 13 };
	Check(HudsonNet_TheOtherOne(hostBetween, 3, host, true) == 1, "never the server's marine, wherever it is in the list");

	// A host that plays (three marines: a Hudson host and two joiners): a joiner goes by the host, as in every pair
	Check(HudsonNet_TheOtherOne(hostLast, 2, host, false) == 1, "a joiner goes by a host that plays, wherever he's listed");
	Check(HudsonNet_TheOtherOne(hostFirst, 2, host, false) == 0, "listed first too");
	uint32_t const twoJoiners[] = { 12, 13 };
	Check(HudsonNet_TheOtherOne(twoJoiners, 2, host, false) == 0, "and while the host's body isn't there yet, the first");

	// Before the joiner is told who hosts: with a host that plays, the first, as before; with an idle host, nobody, since the first may
	// be its marine. A joiner is told the host's ID in the same message as his own (networking.cpp, NET_SETPLAYERID), before he's in
	// the game, so in a game this doesn't happen; it's here so that it can't go wrong if it ever does
	Check(HudsonNet_TheOtherOne(hostFirst, 2, 0, false) == 0, "told no host yet, he goes by the first");
	Check(HudsonNet_TheOtherOne(hostFirst, 2, 0, true) == -1, "but with an idle host, by nobody until he's told which body is the host's");

	// Nobody else, or nothing given
	Check(HudsonNet_TheOtherOne(hostFirst, 0, host, true) == -1, "with no other player, nobody");
	Check(HudsonNet_TheOtherOne(NULL, 2, host, true) == -1, "and with no list, nobody");
}

static void TestThePlayGatesMinute()
{
	printf("When the minute a player who plays gives the other Hudson starts\n");

	Check(HudsonNet_PlayGateMinuteHasStarted(false, true), "a joiner's starts at once: his host is in the game before him");
	Check(HudsonNet_PlayGateMinuteHasStarted(false, false), "even before he sees anyone else listed");
	Check(!HudsonNet_PlayGateMinuteHasStarted(true, false), "a host alone waits, however long, for his first joiner");
	Check(HudsonNet_PlayGateMinuteHasStarted(true, true), "and his minute starts once someone else is in the game");
}

static void TestGettingStuck()
{
	printf("Getting stuck\n");

	// THE ORDER (the owner 22:30: "he should just try to nudge himself left and right first before running back or move backward less"; both of the 22:26 run's falls
	// into liftplt's shaft came from a first back-up): small nudges left and right first, a back-up last, and only with floor behind him (FloorBehindHim)
	// Modified 2026-12-04 for the AvP port: the jump comes FIRST, after half a second stuck (HudsonPlay_StuckAfter). In play he was seen
	// stuck most at a stair's first step, and a jump got him onto it; the others keep their order behind it
	Check(HudsonPlay_NextRescue(0) == kHudsonPlayJump, "first he jumps");
	Check(HudsonPlay_NextRescue(1) == kHudsonPlayStepLeft, "then he nudges left");
	Check(HudsonPlay_NextRescue(2) == kHudsonPlayStepRight, "then right");
	Check(HudsonPlay_NextRescue(3) == kHudsonPlayFindTheWayAgain, "then he looks for the way again");
	Check(HudsonPlay_NextRescue(4) == kHudsonPlayCrouch, "then he crouches");
	Check(HudsonPlay_NextRescue(5) == kHudsonPlayBackUp, "and only then backs up a little");
	Check(HudsonPlay_NextRescue(6) == kHudsonPlayStepRight, "a second go: right first this time");
	Check(HudsonPlay_NextRescue(7) == kHudsonPlayStepLeft, "then left");
	Check(HudsonPlay_NextRescue(8) == kHudsonPlayFindTheWayAgain, "looking again");
	Check(HudsonPlay_NextRescue(9) == kHudsonPlayBackUp, "and backing up");
	Check(HudsonPlay_NextRescue(10) == kHudsonPlayTeleport, "and only then is he moved on, which is a cheat");
	Check(kHudsonPlayStuckAfter <= 1000, "pushing and getting nowhere is noticed within a second");
	Check(HudsonPlay_StuckAfter(0) == 500, "the first time, half a second of getting nowhere is enough: then he jumps");
	Check(HudsonPlay_StuckAfter(1) == kHudsonPlayStuckAfter && HudsonPlay_StuckAfter(5) == kHudsonPlayStuckAfter,
		"each try after that is given the full second before the next");
	Check(HudsonPlay_StuckAfter(1000) == kHudsonPlayStuckAfter, "however long he's stuck");
	int jumps = 0;
	for (int times = 0; times < 10; times++)
	{
		jumps += HudsonPlay_NextRescue(times) == kHudsonPlayJump ? 1 : 0;
	}
	Check(jumps == 1, "he jumps once in the ten tries, the first, as before he jumped once (the fifth)");
	Check(HudsonPlay_NextRescue(1000) == kHudsonPlayTeleport, "and that goes on for as long as he's stuck");

	// The log is how anyone finds out what he did, so each has to say something different
	HudsonPlayRescue const all[] = { kHudsonPlayBackUp, kHudsonPlayFindTheWayAgain, kHudsonPlayStepLeft, kHudsonPlayStepRight, kHudsonPlayCrouch, kHudsonPlayJump, kHudsonPlayTeleport };
	bool allDifferent = true;

	for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++)
	{
		for (size_t j = i + 1; j < sizeof(all) / sizeof(all[0]); j++)
		{
			allDifferent = allDifferent && std::string(HudsonPlay_RescueWords(all[i])) != HudsonPlay_RescueWords(all[j]);
		}
	}

	Check(allDifferent, "the log says something different for each");
	Check(std::string(HudsonPlay_RescueWords(kHudsonPlayTeleport)) == "he's moved on along his way", "and says when he's moved");
}

static void TestWalkingHard()
{
	printf("How hard he walks\n");

	Check(HudsonPlay_WalkControl(0) == 65536, "facing it, flat out");
	Check(HudsonPlay_WalkControl(kHudsonPlayFacingItWithin) == 65536, "and nearly facing it, the same");
	Check(HudsonPlay_WalkControl(kHudsonPlayFacingItWithin + 1) < 65536, "and any more than that, slower");
	Check(HudsonPlay_WalkControl(512) == kHudsonPlaySlowestWalk, "as far off as he may walk, the slowest");
	Check(HudsonPlay_WalkControl(5000) == kHudsonPlaySlowestWalk, "and never less");
	Check(HudsonPlay_WalkControl(-512) == HudsonPlay_WalkControl(512) && HudsonPlay_WalkControl(-200) == HudsonPlay_WalkControl(200), "turning left is the same as right");
	Check(HudsonPlay_WalkControl(100) > HudsonPlay_WalkControl(300) && HudsonPlay_WalkControl(300) > HudsonPlay_WalkControl(500), "the further off, the slower, all the way");
	Check(HudsonPlay_WalkControl(511) >= kHudsonPlaySlowestWalk, "and it doesn't go below the slowest on the way there");
}

static void TestHowFarOff()
{
	printf("How far he is from the way\n");

	Check(HudsonPlay_HowFarOffTheLine(0, 0, 1000, 0, 500, 0) == 0, "on the line, nothing");
	Check(HudsonPlay_HowFarOffTheLine(0, 0, 1000, 0, 500, 300) == 300, "beside it, how far");
	Check(HudsonPlay_HowFarOffTheLine(0, 0, 1000, 0, 500, -300) == 300, "the other side, the same");
	Check(HudsonPlay_HowFarOffTheLine(0, 0, 1000, 0, -300, 400) == 500, "before its start, how far from the start");
	Check(HudsonPlay_HowFarOffTheLine(0, 0, 1000, 0, 1300, 400) == 500, "past its end, how far from the end");
	Check(HudsonPlay_HowFarOffTheLine(100, 100, 100, 100, 400, 500) == 500, "two points in one place are just a point, with nothing divided by nothing");

	double along = -1.0;

	HudsonPlay_HowFarOffTheLine(0, 0, 1000, 0, 250, 100, &along);
	Check(along == 0.25, "it says how far along the line the nearest place is");
	HudsonPlay_HowFarOffTheLine(0, 0, 1000, 0, -500, 100, &along);
	Check(along == 0.0, "from nothing, before its start");
	HudsonPlay_HowFarOffTheLine(0, 0, 1000, 0, 1500, 100, &along);
	Check(along == 1.0, "to all of it, past its end");
}

static void TestFollowingTheWay()
{
	printf("Following the way\n");

	struct Point { int x, y, z; };
	std::vector<Point> const way = { { 0, 1000, 0 }, { 1000, 1000, 0 }, { 2000, 1000, 0 }, { 3000, 1000, 0 }, { 4000, 1000, 0 }, { 5000, 1000, 0 } };

	HudsonPlayAim aim = HudsonPlay_AimAlongTheWay(way, 0, 500, 1000, 0);

	Check(aim.x == 500 + kHudsonPlayAimAhead && aim.z == 0 && aim.y == 1000, "on the line, he aims a little way further along it");
	Check(aim.nextPoint == 1 && aim.off == 0 && aim.onTheWay, "and he knows which point is next, and that he's on the way");
	Check(aim.furtherX == 500 + kHudsonPlayLookFurther, "and which way it's going further on");

	aim = HudsonPlay_AimAlongTheWay(way, 1, 1500, 1000, 700);
	Check(aim.x == 1500 + kHudsonPlayAimAhead && aim.z == 0 && aim.off == 700, "off to one side, he aims back at the line ahead of him, not straight across to it");
	Check(aim.nextPoint == 2, "and it's found where he is along the line");

	// The heart of it: having gone past a point, he never aims back at it
	aim = HudsonPlay_AimAlongTheWay(way, 1, 2500, 1000, 200);
	Check(aim.x > 2500 && aim.nextPoint == 3, "having passed points, he never aims back at them");
	aim = HudsonPlay_AimAlongTheWay(way, 3, 500, 1000, 0);
	Check(aim.nextPoint == 3 && aim.x >= 2000, "and a part of the way behind where he's got to isn't looked at, even if he's next to it");

	// The way turns
	std::vector<Point> const corner = { { 0, 0, 0 }, { 1000, 0, 0 }, { 2000, 0, 0 }, { 2000, 0, 1000 }, { 2000, 0, 2000 } };

	aim = HudsonPlay_AimAlongTheWay(corner, 1, 1500, 0, 0);
	Check(aim.x == 2000 && aim.z == 1000 - (2000 - 1500) + 0 + 0 && aim.nextPoint == 2, "the place he aims for goes round a corner, by the distance along the way");
	Check(aim.furtherX == 2000 && aim.furtherZ == 2000, "and it stops at the way's end, however far it's asked to look");

	// The way's end is reached 400 mm across from its last point, and not from further off. The numbers are written out, not taken from
	// kHudsonPlayPointReachedAcross, so that a change to that is seen here.
	aim = HudsonPlay_AimAlongTheWay(way, 4, 5000 - 400, 1000, 0);
	Check(aim.nextPoint == way.size() && aim.x == 5000 - 400 && aim.onTheWay, "400 mm short of the way's end he's there, and makes for where he stands");
	aim = HudsonPlay_AimAlongTheWay(way, 4, 5000 - 500, 1000, 0);
	Check(aim.nextPoint == way.size() - 1, "but 500 mm short of it he isn't, and still makes for its last point");

	// Asked from past the way's last point, there's nowhere more to go, however far past: he's at the end, where he stands
	aim = HudsonPlay_AimAlongTheWay(way, way.size(), 0, 1000, 0);
	Check(aim.nextPoint == way.size() && aim.x == 0 && aim.z == 0 && aim.onTheWay, "asked from just past the way's end, he's at its end");
	aim = HudsonPlay_AimAlongTheWay(way, way.size() + 5, 0, 1000, 0);
	Check(aim.nextPoint == way.size() && aim.x == 0 && aim.onTheWay, "and from well past it, the same");

	// The stair on invasion, 2026-11-06: on the low floor beside it, with the way on the treads above him
	std::vector<Point> const stair = { { 5804, 3868, 10989 }, { 6104, 3478, 10989 }, { 6404, 3478, 11289 }, { 6704, 3088, 11589 }, { 6704, 2699, 12489 } };

	aim = HudsonPlay_AimAlongTheWay(stair, 4, 6704, 3999, 11600);
	Check(!aim.onTheWay && aim.nextPoint == 4, "a part of the way more than two treads above him isn't on his level, even right beside him, and it says so");
	aim = HudsonPlay_AimAlongTheWay(stair, 1, 5804, 3868, 10989);
	Check(aim.onTheWay && aim.nextPoint == 1, "from the floor at the foot of the first tread he's on it");

	std::vector<Point> const level = { { 0, 2000, 0 }, { 1000, 2000, 0 }, { 2000, 2000, 0 } };

	Check(HudsonPlay_AimAlongTheWay(level, 1, 500, 2000 + kHudsonPlayOnTheSameLevel, 0).onTheWay, "so far below is still the same level");
	Check(!HudsonPlay_AimAlongTheWay(level, 1, 500, 2000 + kHudsonPlayOnTheSameLevel + 1, 0).onTheWay, "and a little more isn't");
	Check(HudsonPlay_AimAlongTheWay(level, 1, 500, 2000 - kHudsonPlayOnTheSameLevel, 0).onTheWay, "so far above, the same");
	Check(!HudsonPlay_AimAlongTheWay(level, 1, 500, 2000 - kHudsonPlayOnTheSameLevel - 1, 0).onTheWay, "and a little more isn't");

	// The end of the way
	Check(HudsonPlay_AimAlongTheWay(way, 5, 5000, 1000, 0).nextPoint == way.size(), "at the last point, he's at the end");
	Check(HudsonPlay_AimAlongTheWay(way, 5, 5000 - kHudsonPlayPointReachedAcross, 1000, 0).nextPoint == way.size(), "and just close enough counts");
	Check(HudsonPlay_AimAlongTheWay(way, 5, 5000 - kHudsonPlayPointReachedAcross - 1, 1000, 0).nextPoint == 5, "and just too far doesn't");
	Check(HudsonPlay_AimAlongTheWay(way, 5, 5000, 1000 + kHudsonPlayPointReachedUpOrDown + 1, 0).nextPoint == 5, "and nor does right under it, more than a step down");
	Check(HudsonPlay_AimAlongTheWay(way, 6, 5000, 1000, 0).nextPoint == way.size(), "past the end he stays at the end, and reads nothing he shouldn't");

	std::vector<Point> const nothing;

	Check(HudsonPlay_AimAlongTheWay(nothing, 0, 1, 2, 3).nextPoint == 0, "no way at all is the end of it");

	std::vector<Point> const onePoint = { { 7000, 0, 0 } };

	aim = HudsonPlay_AimAlongTheWay(onePoint, 0, 0, 0, 0);
	Check(aim.x == 7000 && aim.nextPoint == 0, "a way of one point is just that point");
	Check(HudsonPlay_AimAlongTheWay(onePoint, 0, 7000, 0, 0).nextPoint == 1, "and being there is the end of it");

	// A way that comes back past him, far along: it mustn't be taken for where he is
	std::vector<Point> far;

	for (int i = 0; i < 30; i++)
	{
		Point const point = { 0, 0, i < 15 ? i * 1000 : (29 - i) * 1000 };

		far.push_back(point);
	}

	aim = HudsonPlay_AimAlongTheWay(far, 1, 0, 0, 100);
	Check(aim.nextPoint == 1, "a way that comes back past him further on doesn't make him skip what's between");
	Check(kHudsonPlayPartsToLookAhead < 15, "it only looks a little way ahead");

	Point const endOfFar = far[29];

	Check(HudsonPlay_AimAlongTheWay(far, 1, endOfFar.x, endOfFar.y, endOfFar.z).nextPoint == 1, "and nor does being right by its far end");

	Check(kHudsonPlayPointReachedUpOrDown == 450, "one step is what the game lifts him");
	Check(kHudsonPlayAimAhead <= 1000, "and he aims close enough ahead that he cuts little off a corner");
}

static void TestWalkControls()
{
	printf("Forward and sidestep together\n");

	int forward = 0, side = 0;

	HudsonPlay_WalkControls(1.0, 0.0, 65536, &forward, &side);
	Check(forward == 65536 && side == 0, "facing it, all forward");
	HudsonPlay_WalkControls(0.0, 1.0, 65536, &forward, &side);
	Check(forward == 0 && side == 65536, "with it on his right, all sidestep");
	HudsonPlay_WalkControls(0.0, -1.0, 65536, &forward, &side);
	Check(forward == 0 && side == -65536, "and on his left, the other way");
	HudsonPlay_WalkControls(-1.0, 0.0, 65536, &forward, &side);
	Check(forward == -65536 && side == 0, "behind him, he backs along it without turning round");
	HudsonPlay_WalkControls(0.6, 0.8, 32768, &forward, &side);
	Check(forward == 19660 && side == 26214, "and how hard is shared between them");
}

static void TestHopping()
{
	printf("A hop along his way\n");

	struct Point { int x, y, z; };
	std::vector<Point> const way = { { 0, 0, 0 }, { 1000, 0, 0 }, { 2000, 0, 0 }, { 3000, 0, 0 }, { 4000, 0, 0 }, { 4000, 0, 3000 } };

	Check(HudsonPlay_PointToHopTo(way, 0, 3000) == 3, "it lands on the first point that far along");
	Check(HudsonPlay_PointToHopTo(way, 1, 3000) == 4, "counted from the one he's going to");
	Check(HudsonPlay_PointToHopTo(way, 0, 2500) == 3, "and it's at least that far, not nearly");
	Check(HudsonPlay_PointToHopTo(way, 4, 3000) == 5, "a turn in the way counts, and so does a point exactly that far");
	Check(HudsonPlay_PointToHopTo(way, 2, 100000) == 5, "a way that's too short lands him on its last point");
	Check(HudsonPlay_PointToHopTo(way, 5, 3000) == 5, "and from the last point he stays on it");

	std::vector<Point> const oneOnly = { { 7, 8, 9 } };

	Check(HudsonPlay_PointToHopTo(oneOnly, 0, 3000) == 0, "a way of one point has only that to land on");

	// Up and down isn't how far along he's got
	std::vector<Point> const stairs = { { 0, 0, 0 }, { 0, 5000, 0 }, { 3000, 5000, 0 } };

	Check(HudsonPlay_PointToHopTo(stairs, 0, 3000) == 2, "going up or down doesn't count");

	Check(kHudsonPlayHopAtLeast == 3000, "a hop is at least 3 m, which is more than a door is thick");
}

static bool ReadWholeFile(std::string const &path, std::string *text)
{
	FILE *const file = fopen(path.c_str(), "rb");

	if (!file)
	{
		return false;
	}

	char buffer[4096];
	size_t got;

	text->clear();

	while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
	{
		text->append(buffer, got);
	}

	fclose(file);
	return true;
}

static void TestTheRealLists()
{
	printf("The real lists\n");

	static char const *const levels[] =
	{
		"derelict", "genshd1", "invasion", "odobenus", "sulaco", "hangar", "temple_m", "vaults_m", "nost03_m", "stat101_m", "fall_m",
		"fall", "area52", "vaults", "furyall", "caverns", "battle", "invasion_p", "escape_p", "temple_p", "breakout_p", "sulaco_p",
		"temple", "escape", "nost03", "stat101", "breakout", "invasion_a", "derelict_a", "sulaco_a", "caverns_a", "furyall_a"
	};

	int stepsInAll = 0;

	for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); i++)
	{
		std::string const path = std::string("tools/hudson/chains/") + levels[i] + ".play";
		std::string text;

		Check(ReadWholeFile(path, &text), (path + " is there").c_str());
		stepsInAll += (int)Read(text, (path + " is read").c_str()).size();
	}

	// So that losing a level's steps, or a whole level's, doesn't pass unnoticed. It changes when the routes do.
	Check(stepsInAll == 159, "159 steps in all");
}

// A fight he can't win from here mustn't stop him walking (hudson_play_steps.h, 2026-11-09, from the owner watching a run)
static void TestFightsThatCantStopHim()
{
	printf("Fights that can't stop him\n");

	Check(HudsonPlay_IsTheSameFight(true, 0), "the same threat, never out of sight: the same fight");
	Check(HudsonPlay_IsTheSameFight(true, 2999), "out of sight for just under 3 s and back: still the same fight, on the same clock");
	Check(!HudsonPlay_IsTheSameFight(true, 3000), "out of sight for 3 s: the fight was over, and seeing it again starts a new one");
	Check(!HudsonPlay_IsTheSameFight(false, 0), "another threat is always another fight");

	Check(!HudsonPlay_CantHurtIt(0, 100, 100), "a fight that has just begun goes on");
	Check(!HudsonPlay_CantHurtIt(7999, 100, 100), "just under 8 s of firing without hurting it: he goes on fighting");
	Check(HudsonPlay_CantHurtIt(8000, 100, 100), "8 s of firing and not hurt at all: he can't hit it from here, and leaves it");
	Check(HudsonPlay_CantHurtIt(8000, 100, 101), "nor if it's somehow healthier than when he began");
	Check(!HudsonPlay_CantHurtIt(8000, 100, 99), "but any harm done means he can hit it, so he goes on");
	Check(!HudsonPlay_CantHurtIt(60000, 100, 1), "however long, as long as he's hurting it");

	// And the game's fight uses both, so these sums are what decides it: a moment out of sight doesn't start the fight again, and a
	// threat he can't hurt is left alone
	std::string play;

	Check(ReadWholeFile("3dc/avp/hudson_play.cpp", &play), "3dc/avp/hudson_play.cpp is there");
	Check(play.find("if (lastThreat && !HudsonPlay_IsTheSameFight(true, now - lastSawItAt))") != std::string::npos, "the fight only ends after a while out of sight");
	Check(play.find("if (!HudsonPlay_IsTheSameFight(threat == lastThreat, now - lastSawItAt))") != std::string::npos, "and only a new fight resets its clock");
	// Modified 2026-12-04 for the AvP port: except another player's ghost, whose health this machine never sees go down
	Check(play.find("if (!IsAPlayersGhost(threat) && HudsonPlay_CantHurtIt(now - fightingItSince, healthAtStart, threat->SBDamageBlock.Health))") != std::string::npos, "a threat he can't hurt is judged by its health since the fight began, but never another player, whose health this machine can't see");
}

// AIM AT THE NEAREST (aimnearest=yes; the owner 11-20: "I want hudson to run backwards pointing (but not firing) always at the nearest alien") and HOLD HIS GROUND
// (holdground=yes; Bishop 11-20, the snowplow: an alien in Attack is held still by its own state, and he, unkillable, walked it 50 to 100 m down a corridor)
static void TestAimAndHold()
{
	printf("Aiming at the nearest, and holding his ground\n");

	std::vector<HudsonPlayAimCandidate> aliens = { { 0, 9000, true }, { 1, 6000, false }, { 2, 7000, true } };

	Check(HudsonPlay_PickTheNearest(aliens, -1) == 2, "the nearest he can see, before a nearer one he can't");
	aliens[1].seen = true;
	Check(HudsonPlay_PickTheNearest(aliens, -1) == 1, "the nearest of those he can see");
	Check(HudsonPlay_PickTheNearest(aliens, 2) == 2, "but he keeps the one he has unless another is clearly nearer (6 m against 7 m isn't), so his view doesn't flick");
	aliens[1].distance = 5000;
	Check(HudsonPlay_PickTheNearest(aliens, 2) == 1, "one under three quarters of the distance of his is clearly nearer");
	aliens[2].seen = false;
	aliens[1].distance = 6900;
	Check(HudsonPlay_PickTheNearest(aliens, 2) == 1, "and one he has lost sight of gives way to one he sees");
	std::vector<HudsonPlayAimCandidate> far = { { 0, kHudsonPlayAimWithin, true } };
	Check(HudsonPlay_PickTheNearest(far, -1) == -1 && HudsonPlay_PickTheNearest(std::vector<HudsonPlayAimCandidate>(), -1) == -1,
		"none near (20 m or more off): none, and he faces along his way as before");
	Check(HudsonPlay_PickTheNearest(far, 0) == -1, "nor does he keep one that has gone that far");

	Check(HudsonPlay_AlienAheadOnHisWay(1000, 100, 1, 0, 1005), "an alien 1 m ahead on his way blocks it");
	Check(!HudsonPlay_AlienAheadOnHisWay(-1000, 100, 1, 0, 1005), "one behind him doesn't");
	Check(!HudsonPlay_AlienAheadOnHisWay(1600, 0, 1, 0, kHudsonPlayHoldWithin + 1), "nor one over 1.5 m off");
	Check(HudsonPlay_Hold(true, 1200, 0, 1000000) == kHudsonPlayStand, "it ahead, 1.2 m: he stands his ground");
	Check(HudsonPlay_Hold(true, 900, 500, 1000000) == kHudsonPlayBackOff, "under 1 m: he backs off");
	Check(HudsonPlay_Hold(false, 900, 500, 1000000) == kHudsonPlayWalkOn, "nothing ahead: he walks on");
	Check(HudsonPlay_Hold(true, 1200, kHudsonPlayHoldMost, 1000000) == kHudsonPlayWalkOn,
		"after 4 s he walks on (a clawed player pushes past or dies, and the run mustn't stand still for good)");
	Check(HudsonPlay_Hold(true, 1200, 0, kHudsonPlayHoldRest - 1) == kHudsonPlayWalkOn && HudsonPlay_Hold(true, 1200, 0, kHudsonPlayHoldRest) == kHudsonPlayStand,
		"and holds again only after 2 s, under the snowplow check's 3 s");

	// SHOOTING (shootwithin=, shootdelay=; the owner 21:33, which replaces 21:27's 4 m: "his crosshair on top of an alien for more tha 500ms", "attack things tha are
	// really close ( less than say 2m) and attackihg him", "If they are not attacking hi keeps moving and observing"): he fires only at an alien nearer than shootwithin
	// that is attacking him (in Attack), once his crosshair has been on it for more than shootdelay
	Check(HudsonPlay_ShootNow(1900, true, 501, 2000, 500), "one 1.9 m off, attacking him, his crosshair on it for over half a second: he fires");
	Check(!HudsonPlay_ShootNow(1900, true, 500, 2000, 500), "not at half a second exactly: more than it");
	Check(!HudsonPlay_ShootNow(1900, false, 5000, 2000, 500), "not at one that isn't attacking him: he keeps moving and observing");
	Check(!HudsonPlay_ShootNow(2000, true, 5000, 2000, 500) && !HudsonPlay_ShootNow(-1, true, 5000, 2000, 500), "nor at one 2 m off or more, nor with none");
	Check(HudsonPlay_ShootNow(100, true, 1, 2000, 0), "with no delay asked, as soon as his crosshair is on it");

	std::string play;

	Check(ReadWholeFile("3dc/avp/hudson_play.cpp", &play), "3dc/avp/hudson_play.cpp is there");
	Check(play.find("if (HoldingHisGround(status, dyn, aim, now))") != std::string::npos, "his walk asks whether he holds before it steers");
	Check(play.find("AimAtTheNearest(status);") != std::string::npos, "and his view goes to the nearest each frame, before a flare's turn");
	Check(play.find("if (step.kind == kHudsonPlayMoveTo)") != std::string::npos, "a teleport step moves him, as a logged cheat, and goes on");
	// The full Genshd1 run, try 2 (Frost 2026-11-20): he stood at genlev04's place for 240 s and never pressed it, because the aim turned his view to an alien each
	// frame and a press waits until he faces the switch; and he walked off liftplt's moving car into a vent halfway up
	Check(play.find("!HudsonPlay_StepTakesHisView(") != std::string::npos, "the aim leaves his view to a press or a destroy for every other second, so the press isn't starved");
	Check(play.find("if (OnACarThatsMoving())") != std::string::npos, "and on a lift's car that's moving he doesn't walk, so he can't walk off it part way");
	Check(play.find("ShootTheCloseOne(status, now);") != std::string::npos, "each frame he may shoot the close one (shootwithin=), after the aim and before a flare");
	// The full run's try 5 (Frost 2026-11-20): stepping onto liftplt's car, a frame with no collision report with the car read as "the car went before he was on it",
	// so he went back to waiting and walked off the rising car into hole02. Over the car and at its top counts as on it
	Check(play.find("if (!CarIsStoppedAt(lift, rideFrom) && !OnTheCarNow(lift))") != std::string::npos, "getting on, he's on the car when he's over it at its top, touching or not");
	// The full run's try 5: RAMP-01AB's switch is beside the shut door MNDR01, inside its box, so his grid found no way to it and he was moved 75 m. A door whose box
	// holds the step's own place isn't shut for that step: he has to get to it
	Check(play.find("if (stepHere && InTheBox(box, stepPlace))") != std::string::npos, "a door beside the step's switch isn't a wall for that step");

	// THE LIFT RULE (the owner 22:03: "have him not teleport until he fails to get in the lift"; Bishop): he's moved past a lift, to the landing of the stop he needed,
	// only when he has failed it: 3 failed boardings, or 60 s at it without riding, or one ride without getting off at his stop
	Check(!HudsonPlay_RideFailed(2, 59999, false, false), "two failed boardings in under a minute: he goes on trying");
	Check(HudsonPlay_RideFailed(3, 1000, false, false), "the third failed boarding: he's moved");
	Check(HudsonPlay_RideFailed(0, 60000, false, false), "a minute at the lift without riding: he's moved");
	Check(HudsonPlay_RideFailed(0, 1000, true, false) && !HudsonPlay_RideFailed(0, 1000, true, true), "a ride without getting off at his stop: he's moved; one he got off: not");
	// A CAGE CAR (try 7, the owner: "HE had a valid path, probably would make the genshd lift"): liftcar01's car is 4.3 m tall, so its top isn't what he stands on, and
	// its foot had no landing; he stands on a cage's floor, its shape's bottom
	Check(HudsonPlay_CarStandOffset(-120, 0) == -120, "a flat car: he stands on its top");
	Check(HudsonPlay_CarStandOffset(-2337, 1941) == 1941, "a car taller than he is: on its floor");
	Check(play.find("at.standY = at.carY + HudsonPlay_CarStandOffset(shape->shapeminy, shape->shapemaxy);") != std::string::npos, "his lift finder stands him there");
	Check(play.find("HudsonPlay_RideFailed(boardFailures, now - atTheLiftSince, rodeOnce, false))") != std::string::npos, "and his rides follow the rule");

	// THE REAR GUARD (rearguard=; the owner 22:24 and 22:27): among the aliens within it, the nearest on a CEILING first, then on a WALL, then on the floor (the probe's
	// own reading of its down: ceiling under -46000, floor over 46000, the rest wall or slope); his view turns to it 3x as fast as the aim did, he runs his way
	// backwards as fast as forwards (a marine's backward run isn't halved: pmove.cpp halves a Predator's), and sprints, with no slowing for bends
	Check(HudsonPlay_SurfaceRank(-60000) == 0 && HudsonPlay_SurfaceRank(0) == 1 && HudsonPlay_SurfaceRank(30000) == 1 && HudsonPlay_SurfaceRank(60000) == 2,
		"ceiling first, then wall (and slope), then floor");
	std::vector<HudsonPlayRearCandidate> rear = { { 0, 1000, 2 }, { 1, 4000, 0 }, { 2, 3000, 1 } };
	Check(HudsonPlay_PickTheRearTarget(rear) == 1, "the one on the ceiling, though it's the furthest");
	rear[1].rank = 2;
	Check(HudsonPlay_PickTheRearTarget(rear) == 2, "with none on a ceiling, the one on a wall");
	rear[2].rank = 2;
	Check(HudsonPlay_PickTheRearTarget(rear) == 0 && HudsonPlay_PickTheRearTarget(std::vector<HudsonPlayRearCandidate>()) == -1, "all on the floor: the nearest; none: none");
	Check(HudsonPlay_AimTurnControl(100, true, 2000, 4369) == 3 * HudsonPlay_AimTurnControl(100, false, 2000, 4369) &&
		HudsonPlay_AimTurnControl(-1800, true, 2000, 4369) == 3 * HudsonPlay_AimTurnControl(-1800, false, 2000, 4369), "the rear guard turns three times as fast as the aim");
	Check(play.find("rearGuardWithin > 0 ? ONE_FIXED : HudsonPlay_WalkControl(bend)") != std::string::npos, "and sprints his way, no slowing for bends");
	// CHASERS (the owner 22:36: "run backwards faster always facing aliens chasing him"): an alien within the rear guard is chasing him when it's after him (Approach,
	// Hunt or Attack with him its target) or nearer than it was half a second ago; only chasers are faced
	Check(HudsonPlay_IsChasing(true, 9000, 9000) && HudsonPlay_IsChasing(false, 8000, 9000), "after him, or closing in: chasing");
	Check(!HudsonPlay_IsChasing(false, 9000, 9000) && !HudsonPlay_IsChasing(false, 9500, 9000), "not after him and not closing in: not chasing");
	Check(play.find("IsChasingHim(block, distance)") != std::string::npos, "the rear guard faces only chasers");
	// HIS SPEEDS (the owner 22:41: "he should move looking at aliens as fast as he can run forward"): each second he walks is forwards (his move within 45 degrees
	// of his facing), backwards (over 135) or sideways, and the log has what each came to
	Check(HudsonPlay_MoveKind(0, 65536, 0, 1000) == kHudsonPlayMovedForwards && HudsonPlay_MoveKind(0, 65536, 0, -1000) == kHudsonPlayMovedBackwards &&
		HudsonPlay_MoveKind(0, 65536, 1000, 0) == kHudsonPlayMovedSideways && HudsonPlay_MoveKind(65536, 0, 900, -500) == kHudsonPlayMovedForwards,
		"his move is forwards, backwards or sideways of his facing");
	Check(play.find("SayHisSpeeds(") != std::string::npos, "and his measured speeds each way go in the log");
	// (Bishop on 235943: "Backwards 8708 against forwards 11147 mm/s (78%) ... Inertia on turns, or steering?"): his turn in each second goes on the second's line, and the
	// speeds line has the backward seconds with a turn over 90 degrees apart, where the game's inertia starts a flipped component from nothing again
	Check(play.find(", turned %d deg") != std::string::npos && play.find(" of them turning over 90 deg") != std::string::npos, "his turns each second, and the backward seconds that turned");
	// (and 1: "why didn't he get there in 90 s?": the 90 s move put him 15 m from bypass's place in the list): a pickup step's start says where the pickup really is
	Check(play.find("\" is at \" + PlaceWords(where) + \", \"") != std::string::npos, "a pickup step says where its pickup really is, against the list's place");
	// THE AIM STAYS ON (Bishop 22:4x, from the 22:36 run: 35 of 46 hits on him came with his AIM "none", all in shft21 while he walked to liftplt's landing; the
	// aim was off for the whole walk to a lift): he aims while stuck, unsticking, waiting at a door, walking to a lift or waiting for its car. Only getting on, riding
	// and getting off a lift pause it
	// and through every step (Bishop 23:4x: the medlab section run 232611's facehugger latch came in the jump step, which had no aim): a jump and a drop walk straight at
	// their place whichever way he faces (WalkStraightAt), so his aim can be on the chaser; a press or a destroy has his view every other second (it has to face its
	// switch or its glass: the full run's try 2 stood at genlev04 240 s when the aim never let go), the aim the seconds between
	Check(play.find("if (rideStage != kGettingOn && rideStage != kRiding && rideStage != kGettingOff && !HudsonPlay_StepTakesHisView(") != std::string::npos,
		"his aim is on everywhere but on a lift's car, and every other second of a press or a destroy");
	Check(HudsonPlay_StepTakesHisView(true, 500) && !HudsonPlay_StepTakesHisView(true, 1500) && HudsonPlay_StepTakesHisView(true, 2400) && !HudsonPlay_StepTakesHisView(false, 500),
		"a press or a destroy has his view in the even seconds, the aim in the odd; any other step never takes it");
	Check(play.find("WalkStraightAt(status, dyn, toX, toZ, HudsonPlay_JumpWalk(across))") != std::string::npos && play.find("WalkStraightAt(status, dyn, toX, toZ, ONE_FIXED)") != std::string::npos,
		"a jump and a drop walk straight at their place whichever way he faces");
	Check(play.find("\"play: unaimed, with a chaser \"") != std::string::npos, "and a frame he's unaimed with a chaser near is logged, with its reason");
	// and in shooting range the rear guard keeps its own 3x turn: the shot's plain turn put him back to 1x just where it mattered most
	Check(play.find("bool const turnsHere = rearGuardWithin <= 0;") != std::string::npos, "the rear guard's turn isn't slowed by the shot");
	// and why there's no shot (Bishop: "Log the crosshair-on time against the 300 ms each frame he's aimed"): how far off his crosshair is, and for how long it's been on
	Check(play.find("void HudsonPlay_CrosshairFacts(int *offBy, int *onFor, int *delay)") != std::string::npos, "the shot's crosshair facts, for the AIM line");
	// A BURST THAT HOLDS (the full run 2026-11-20-235943: facer01 had his crosshair 328 ms at 3.2 m, the burst began, and ended the next frame when its leap put the
	// crosshair past the 5.3 degree window: "5.0 -> 5.0, alive"; the 300 ms began again at every wobble and it latched at 1.1 m): a burst goes on while his crosshair
	// is within 3 times the window, and he's on a target when the miss across is under its half-width at its distance, not only within the window
	Check(HudsonPlay_KeepsFiring(true, 170) && HudsonPlay_KeepsFiring(true, -170) && !HudsonPlay_KeepsFiring(true, 200) && !HudsonPlay_KeepsFiring(false, 10),
		"a burst holds within 3 times the window, and only one that has begun");
	Check(HudsonPlay_OnTarget(100, 1100, 200) && !HudsonPlay_OnTarget(100, 3200, 200) && HudsonPlay_OnTarget(50, 9000, 200) && !HudsonPlay_OnTarget(-300, 1100, 200),
		"on target: within the window, or a miss across under its half-width");
	Check(play.find("HudsonPlay_KeepsFiring(bursting && nearest == burstAt, angleToIt)") != std::string::npos &&
		play.find("HudsonPlay_OnTarget(angleToIt, nearestDistance, HalfWidthOf(nearest))") != std::string::npos, "and the shot uses both");
	// FACEHUGGERS (the owner 22:51: "we died to face huggers, we're cheating", "He must kill facehuggers"; the 22:52 run had 15 refills at step 20, seven in newhug02,
	// about a second apart: one on his face, killing him again each time): a hugger within 10 m comes first, before any alien, and he shoots it from there
	std::vector<HudsonPlayRearCandidate> withAHugger = { { 0, 3000, 0 }, { 1, 8000, kHudsonPlayHuggerRank } };
	Check(HudsonPlay_PickTheRearTarget(withAHugger) == 1, "a facehugger comes before any alien, even a nearer one on the ceiling");
	Check(HudsonPlay_ShootsFrom(true, 5000) == kHudsonPlayHuggerWithin && kHudsonPlayHuggerWithin == 10000 && HudsonPlay_ShootsFrom(false, 5000) == 5000,
		"he shoots a facehugger from 10 m, an alien from shootwithin=");
	Check(play.find("HuggerHeCanShoot(block)") != std::string::npos, "the rear guard's targets have the facehuggers in them, but not one already on his face");
	Check(play.find("bool HudsonPlay_AHuggerIsOnHim()") != std::string::npos, "whether one is on his face, for the lane probe");
	Check(play.find("\"a facehugger is on his face, and a player would be dead here\"") != std::string::npos, "and a refill says when that's what it's for");
	// The full run at 22:12 (the owner: "he's using lifts as teleports to advance the map"): the lift rescue moved him 127 m and 74 m to lifts he had never walked to
	// whenever his grid knew no way; and at liftplt's top, on the car at its stop, he counted "couldn't get onto the car" three times (Bishop's items 1-3)
	Check(play.find("PutHimWhereALiftGoesFrom") == std::string::npos, "no way on his grid no longer moves him to a lift he never walked to: the lift rescue is gone");
	Check(play.find("WaitForAWay(now);") != std::string::npos, "he waits at the end of his way and looks again (every 10 s, and at a door's change); the 90 s limit is the one long move");
	Check(play.find("if (rideStage != kGettingOff && rideStage != kWalkingToTheLift && OnTheCarNow(lift) && CarIsStoppedAt(lift, rideTo))") != std::string::npos,
		"on the car at the stop he needs, he steps off");
	Check(play.find("if (!CarIsStoppedAt(lift, rideFrom) && OnTheCarNow(lift))") != std::string::npos, "on the car as it moves, he's riding, wherever on the car he is");
	Check(play.find("rideStage != kGettingOn && rideStage != kRiding && rideStage != kGettingOff && ") != std::string::npos, "and the aim doesn't turn him while he gets on, rides or gets off");
	// a DROP step: straight at a point, no grid, till he has fallen 2 m or is there (the glass's drop, cheat 1 of 22:12)
	std::vector<HudsonPlayStep> const drops = Read("drop 22640 7792 -4500 | SHED06's lever floor, through the glass\n", "a drop line is read");

	Check(drops.size() == 1 && drops[0].kind == kHudsonPlayDrop && drops[0].y == 7792, "drop, a place to walk straight at and fall to");
	Check(play.find("case kHudsonPlayDrop:") != std::string::npos, "and it's done as a step of its own");
	// a JUMP step (Frost 2026-11-20; Drake 23:2x: bypass rests on a dais in med02, 780 mm tall with four vertical faces and no ramp, so a player jumps onto it, and every
	// full run ended that step with the 90 s move): straight at a place higher than a step, jumping when he's near its edge, till he's up there
	std::vector<HudsonPlayStep> const jumps = Read("jump -62200 -6624 57590 | onto the dais\n", "a jump line is read");

	Check(jumps.size() == 1 && jumps[0].kind == kHudsonPlayJumpUp && jumps[0].y == -6624, "jump, a place to jump up onto");
	Check(play.find("case kHudsonPlayJumpUp:") != std::string::npos && play.find("static void DoTheJump(") != std::string::npos, "and it's done as a step of its own");
	// and he doesn't fly over it (the medlab section run 2026-11-20-232611: he jumped at full speed 812 mm from the place, sailed over the 3.9 m dais and off its far side
	// into newhug03, where a facehugger got him): flat out till 1.5 m from the place, half speed nearer, nothing over it; up once he's on the floor within a step of its
	// height and 1.5 m across
	Check(HudsonPlay_JumpWalk(3000) == 65536 && HudsonPlay_JumpWalk(1000) == 32768 && HudsonPlay_JumpWalk(500) == 0, "flat out, then half speed, then nothing over the place");
	// and a pickup that goes while he's on his way to it is done (the medlab section run 2026-11-20-234549: he jumped up onto the dais, bypass went as he landed, and his
	// way, with nothing there to walk onto, took him off the dais and away until the 90 s move): checked each frame he walks, not only once he's there
	Check(play.find("if (PickedUpOnHisWay())") != std::string::npos, "a pickup gone on his way is done");
	Check(HudsonPlay_JumpedUp(1400, 20, true) && !HudsonPlay_JumpedUp(1400, 20, false) && !HudsonPlay_JumpedUp(1400, 778, true) && !HudsonPlay_JumpedUp(1600, 20, true),
		"up: on the floor, at its height, within 1.5 m");
	// A STEP HE CAN'T GET ONTO (shft21, three full runs: his grid joins the floor to the stair's first step across its side, 383 mm up, and the game stops him there:
	// Drake 23:0x, poly 99 and the step sides): stuck 3 times with the same way point ahead, a step up within 1.5 m, he leaves that step out of his grid (a learned
	// shut box, like a shut door's) and looks for the way again, round by the stair's foot
	Check(HudsonPlay_ShutsTheStepAhead(3, 870, 383) && !HudsonPlay_ShutsTheStepAhead(2, 870, 383), "a step up 870 mm ahead, stuck at it 3 times: left out");
	Check(!HudsonPlay_ShutsTheStepAhead(3, 870, 50) && !HudsonPlay_ShutsTheStepAhead(3, 2500, 383), "but not a point on his level, nor one far off");
	// and one 2.4 m ahead (the lap run 2026-11-21-004422: after the first step was left out, his way went onto the second from the side, 2142 mm across and 774 up,
	// and the probe's 15 s no-headway rule ended the run before anything got him out)
	Check(HudsonPlay_ShutsTheStepAhead(3, 2142, 774), "the second step, 2.1 m ahead and two steps up: left out too");
	Check(play.find("LearnAShutStep(point, now)") != std::string::npos && play.find("boxes.insert(boxes.end(), learnedShut.begin(), learnedShut.end());") != std::string::npos,
		"and the learned box goes on his grid with the doors' boxes");
	// a back-up only with floor behind him, and short; the nudges short too; and the step limit's move puts him by a switch, not on it (the 22:26 run: cheat 23 put
	// him at opslev01's own point, in its console, and nothing got him out)
	Check(play.find("if (rescue == kHudsonPlayBackUp && !FloorBehindHim())") != std::string::npos, "no back-up over an edge");
	Check(play.find("rescueUntil = now + (rescue == kHudsonPlayStepLeft || rescue == kHudsonPlayStepRight || rescue == kHudsonPlayBackUp ? kNudgeLasts : kRescueLasts);") !=
		std::string::npos, "a nudge or a back-up lasts only long enough for about half a metre");
	Check(play.find("NearTheSwitchNotOnIt(place, &floor)") != std::string::npos, "the step limit puts him on the floor by a switch, within the use key's reach");
	// The 22:20 run stopped at step 15 (the owner: "He got stuck now and I have no feedback why"): the lift planner's reach from each landing was worked out once, at
	// the start (9 doors shut, his first grid), and kept through a door's opening and seven new grids; so liftplt's foot "couldn't" reach topshed01
	size_t const forgets = play.find("reachedFromALanding.clear();   // the doors changed");
	Check(forgets != std::string::npos && play.find("reachedFromALanding.clear();   // a new grid", forgets + 1) != std::string::npos,
		"what each landing reaches is worked out again when a door changes and when a new grid comes in");
	// THE GLASS (the owner 22:15: "Kill it and fix glass shooting"; the 22:14 run): all seven SHED04 panes read "is gone" at once and were never shot, because a
	// one-hit Static (integrity 0) has no health to begin with; he touched SHED04A, D and E at the window. Gone is: not there, being taken away, or its health run
	// out from more than none
	Check(!HudsonPlay_TargetIsGone(true, false, 0, 0), "a pane with no health from the start, still there: not gone, he shoots it");
	Check(HudsonPlay_TargetIsGone(true, true, 0, 0) && HudsonPlay_TargetIsGone(false, false, 0, 0), "one being taken away, or not there: gone");
	Check(HudsonPlay_TargetIsGone(true, false, 100 << 16, 0) && !HudsonPlay_TargetIsGone(true, false, 100 << 16, 30 << 16), "one whose health ran out: gone; still some: not");
	Check(play.find("if (HudsonPlay_TargetIsGone(target != 0, target && target->SBflags.please_destroy_me, targetHealthAtStart, target ? target->SBDamageBlock.Health : 0))") !=
		std::string::npos, "the destroy and kill steps go by it");
	Check(play.find("return n >= 0 && OnTheCarNow(lifts[(size_t)n]) &&") != std::string::npos || play.find("OnTheCarNow(lift) && (CarOf(lift)->state == PLBS_GoingUp") != std::string::npos,
		"and on a moving car by the same test he doesn't walk");
	Check(play.find("bool const ahead = nearest && AttackingHim(nearest) && HudsonPlay_AlienAheadOnHisWay(") != std::string::npos,
		"and he holds his ground only while the one ahead is attacking him (the owner 21:33: else he keeps moving)");
	Check(play.find("Rqst_FirePrimaryWeapon") == std::string::npos || play.find("AimAtTheNearest never fires") != std::string::npos, "he never fires for it");
}

// A search that ends short, and a lift (HudsonPlay_ShortWayTriesALift). Added 2026-12-04 for the AvP port, after a joiner's game
// crashed: his search ended in the frame the last other player's body was gone, and the lift try read where that body had been
static void TestAShortWayAndALift()
{
	printf("A search that ends short, and a lift\n");

	Check(!HudsonPlay_ShortWayTriesALift(false, false, true, false, false), "following, with no other player's body here, he tries no lift: there's nowhere to take it to");
	Check(!HudsonPlay_ShortWayTriesALift(false, false, true, false, true), "whatever is said of near");
	Check(HudsonPlay_ShortWayTriesALift(false, false, true, true, false), "following, with the other player here and not near, a lift may join the two");
	Check(!HudsonPlay_ShortWayTriesALift(false, false, true, true, true), "with the other near and on his level, he walks straight at him instead");
	Check(HudsonPlay_ShortWayTriesALift(false, false, false, false, false) && HudsonPlay_ShortWayTriesALift(false, false, false, true, true),
		"on a level's steps there's always the step to go to, whoever else is here");
	Check(!HudsonPlay_ShortWayTriesALift(true, false, false, true, false) && !HudsonPlay_ShortWayTriesALift(true, false, true, true, false),
		"a way that goes all the way needs no lift");
	Check(!HudsonPlay_ShortWayTriesALift(false, true, false, true, false) && !HudsonPlay_ShortWayTriesALift(false, true, true, true, false),
		"nor does he try one while he's on his way to a lift or riding one");

	// And the game asks it, and never reads where the other player is with nobody there
	std::string play;

	Check(ReadWholeFile("3dc/avp/hudson_play.cpp", &play), "3dc/avp/hudson_play.cpp is there");
	Check(play.find("if (HudsonPlay_ShortWayTriesALift(wayGoesAllTheWay, rideStage != kNotRiding, following, heIsHere, nearOnHisLevel))") != std::string::npos,
		"a search that ends short asks it");

	size_t const guard = play.find("if (following && (!otherPlayer || !otherPlayer->DynPtr))");
	size_t const spot = play.find("VECTORCH const there = TheSpotBehindHim();");

	Check(guard != std::string::npos && spot != std::string::npos && guard < spot, "a search for someone following starts only with the other player's body here");
	Check(play.find("if (!otherPlayer)") == std::string::npos, "and every check for the other player asks for his body too");
}

int main()
{
	TestAimAndHold();
	TestAGoodList();
	TestBadFiles();
	TestSteering();
	TestGettingStuck();
	TestTheOtherOne();
	TestTheOtherPlayers();
	TestThePlayGatesMinute();
	TestWalkingHard();
	TestHowFarOff();
	TestFollowingTheWay();
	TestWalkControls();
	TestHopping();
	TestTheRealLists();
	TestFightsThatCantStopHim();
	TestAShortWayAndALift();

	if (checksFailed > 0)
	{
		printf("%d checks failed\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
