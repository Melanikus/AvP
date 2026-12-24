// Tests for the clock a Hudson run's timed steps count on (avpx/testing/hudson/hudson_clock.h, and how hudson.cpp uses it). Written 2026-12-15 for the AvP port.
//
// The sum itself: the wall clock as it was without -renderfixedtime, frames of 16 ms with it, never 0, never going back. And the use: every timed step of hudson.cpp (a gun= run's
// seconds, the crouch's, the mirror pictures, and each hold's length under holdseconds=) reads HudsonRunClock, and none of them still reads the wall clock directly, because one
// that did would put its step at a different frame in a Direct3D run and an OpenGL one. A run of each with the same words, their logs' frame numbers equal, is its proof.
#include "hudson_clock.h"

#include <fstream>
#include <sstream>
#include <stdio.h>
#include <string.h>
#include <string>

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("%s  %s\n", good ? "ok    " : "FAILED", what.c_str());
	checksFailed += good ? 0 : 1;
}

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so everything else can be found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string text = all.str(), plain;

	for (char const c : text)
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

static size_t CountOf(const std::string &text, const char *what)
{
	size_t count = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

static void TestTheSum()
{
	puts("The clock itself:");

	uint32_t last = 0;

	Check(HudsonClock::Now(false, 500, 123456u, &last) == 123456u, "without -renderfixedtime it is the wall clock, whatever the frame count says");
	Check(last == 0, "and it keeps nothing then");

	last = 0;
	Check(HudsonClock::Now(true, 0, 999999u, &last) == 1u, "under -renderfixedtime the first frame is 1 ms: never 0, which a step uses for \"not started\"");
	Check(HudsonClock::Now(true, 1, 999999u, &last) == 17u, "each frame counts 16 ms");
	Check(HudsonClock::Now(true, 625, 5u, &last) == 10001u, "frame 625 is ten seconds and a millisecond, whatever the wall clock reads");

	// the same frames give the same answers, however the wall clock went: the whole of why it exists
	uint32_t lastA = 0, lastB = 0;

	Check(HudsonClock::Now(true, 287, 10u, &lastA) == HudsonClock::Now(true, 287, 987654321u, &lastB), "two programs at the same frame read the same time, though their wall clocks differ");

	last = 0;
	HudsonClock::Now(true, 100, 0, &last);
	Check(HudsonClock::Now(true, 90, 0, &last) == 1601u, "it never goes back, if the frame count were set back");
	Check(HudsonClock::Now(true, -5, 0, &last) == 1601u, "a frame count below 0 is taken as 0, and is no step back");
	Check(HudsonClock::Now(true, 101, 0, &last) == 1617u, "and it goes on from where it was");

	// a step "at second 9" lands on one frame: the first whose time is a whole 9 seconds past the start
	uint32_t l = 0;
	int frameAt9 = -1;

	for (int frame = 1; frame < 2000 && frameAt9 < 0; frame++)
	{
		if (HudsonClock::Now(true, frame, 0, &l) - 1u >= 9000u)
		{
			frameAt9 = frame;
		}
	}

	Check(frameAt9 == 563, "second 9 of a run that started at frame 0 is frame 563 (9000 / 16, rounded up)");
}

static void TestTheUse()
{
	puts("How hudson.cpp uses it:");

	std::string const hudson = ReadSourceFile("avpx/testing/hudson/hudson.cpp");

	Check(hudson.find("static DWORD HudsonRunClock()") != std::string::npos, "hudson.cpp has HudsonRunClock, which is HudsonClock::Now");
	Check(hudson.find("HudsonClock::Now(RenderSeam_FixedTime, GlobalFrameCounter,") != std::string::npos, "and gives it the fixed-time switch and the game's frame count");
	Check(CountOf(hudson, "DWORD const now = HudsonRunClock();") == 3, "the gun= run's steps, the crouch's and the walk's (WalkHim) read it");
	Check(CountOf(hudson, "DWORD const clock = HudsonRunClock();") == 1, "and the mirror pictures");
	Check(CountOf(hudson, "holdStartedAt = HudsonRunClock();") == 1, "a hold starts by it");
	Check(CountOf(hudson, "HudsonRunClock() - holdStartedAt >= (DWORD)plan.holdSeconds") == 3, "and ends, and takes its picture and its vision check by it");
	Check(hudson.find("Platform_TickCount() - holdStartedAt") == std::string::npos, "no hold reads the wall clock any more");
	Check(hudson.find("DWORD const now = Platform_TickCount();\n\n	if (started == 0)\n	{\n		started = now;\n	}\n\n	DWORD const seconds = (now - started) / 1000;") == std::string::npos,
		"nor does the gun= run");
}

int main()
{
	TestTheSum();
	TestTheUse();

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
