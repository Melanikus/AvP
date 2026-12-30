// The test for avpx/game/weather-water/star_clock_keep.h: the star system's clock kept when the editor's view is loaded again (SK-5). Written 2026-12-28 for the AvP port. Pure: no renderer.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

#include "star_clock_keep.h"

using StarSystem::System;

static int checks = 0;
static int failed = 0;

static void Check(bool good, char const *what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what);
	checks++;
	failed += good ? 0 : 1;
}

static System Pair()
{
	System system;

	memset(&system, 0, sizeof(system));
	strcpy_s(system.name, "A BLACK HOLE AND A PULSAR");
	system.systemVersion = 6;
	system.count = 2;
	system.standsOn = 1;
	system.latitude = 40;
	system.longitude = 10;
	system.start = 10991;
	system.pace = 3600000;
	system.bodies[0].kind = 1;
	system.bodies[0].used = true;
	system.bodies[0].sizeKm = 700000;
	strcpy_s(system.bodies[0].name, "SUN");
	system.bodies[1].kind = 3;
	system.bodies[1].used = true;
	system.bodies[1].parent = 0;
	system.bodies[1].closest = 1000;
	strcpy_s(system.bodies[1].name, "PULSAR");
	return system;
}

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();

	std::string text = all.str();

	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

int main()
{
	using namespace StarClockKeep;

	puts("whether two systems are the same");
	{
		System a = Pair(), b = Pair();

		Check(SameSystem(a, b), "the same numbers: the same system");
		b.count = 1;
		Check(!SameSystem(a, b), "another body count: another system");
		b = Pair();
		b.pace += 1;
		Check(!SameSystem(a, b), "another pace");
		b = Pair();
		b.latitude += 1;
		Check(!SameSystem(a, b), "another place to stand");
		b = Pair();
		b.start += 1;
		Check(!SameSystem(a, b), "another start hour");
		b = Pair();
		b.bodies[1].closest += 1;
		Check(!SameSystem(a, b), "a body's number differs");
		b = Pair();
		strcpy_s(b.bodies[1].name, "PULSAR2");
		Check(!SameSystem(a, b), "a body's name differs");
		b = Pair();
		b.bodies[1].used = false;
		Check(!SameSystem(a, b), "a body that is not used now");
		b = Pair();
		b.bodies[1].ring.tilt = 1;
		Check(!SameSystem(a, b), "a body's ring differs");
		b = Pair();
		b.bodies[1].ring.bands[StarSystem::kMostRingBands - 1].gap = true;
		Check(!SameSystem(a, b), "the last band of a body's ring differs");
		b = Pair();
		b.bodies[5].sizeKm = 12345;
		Check(SameSystem(a, b), "a body past the count is no part of the system");
	}

	puts("what a set keeps (a set that puts a system on, with no unload before it)");
	{
		System old = Pair(), same = Pair(), other = Pair();

		other.pace = 7200000;
		Ask(true);
		Memory const kept = Take(true, old, 8123456789, false, true);
		Check(kept.valid && kept.clock == 8123456789 && !kept.held, "asked, a system on: the clock is remembered");
		Check(kept.KeepsFor(same), "asked + the same system: the clock is kept");
		Check(!kept.KeepsFor(other), "asked + another system: restarted");
		Check(!Asked(), "the ask ends at the put-on");

		Ask(true);
		Memory const holding = Take(true, old, 5000, true, true);
		Check(holding.KeepsFor(same) && holding.held && holding.clock == 5000, "a held clock is kept held, at its place");

		Ask(false);
		Memory const none = Take(true, old, 5000, false, true);
		Check(!none.valid && !none.KeepsFor(same), "no ask: restarted");

		Ask(true);
		Memory const first = Take(true, old, 6000, false, true);
		Memory const second = Take(true, old, 6000, false, true);
		Check(first.KeepsFor(same) && !second.KeepsFor(same), "the ask lasts one put-on: the second restarts");

		Ask(true);
		Memory const nothingOn = Take(false, old, 0, false, true);
		Check(!nothingOn.valid && !nothingOn.KeepsFor(same), "asked, but no system was on: nothing to keep");
		Check(!Asked(), "and the ask ends all the same");

		Ask(true);
		Ask(false);
		Check(!Asked() && !Take(true, old, 1, false, true).KeepsFor(same), "an ask taken back is no ask");
	}

	puts("what the level load does: an unload (no system put on), then the put-on later in the same load");
	{
		System old = Pair(), same = Pair(), other = Pair();

		other.pace = 7200000;
		Ask(true);
		Memory const unloaded = Take(true, old, 777, true, false);
		Check(!unloaded.valid && !unloaded.KeepsFor(same), "the unload gives nothing back");
		Check(Asked(), "and the ask still stands after it");
		Memory const putOn = Take(false, System(), 0, false, true);
		Check(putOn.valid && putOn.KeepsFor(same) && putOn.clock == 777 && putOn.held, "the put-on after it gets what the unload found: the same system keeps its clock, held");
		Check(!Asked(), "and the put-on ends the ask");
		Check(!Take(false, System(), 0, false, true).valid, "nothing is left over for the put-on after that");

		Ask(true);
		Take(true, old, 888, false, false);
		Memory const another = Take(false, System(), 0, false, true);
		Check(another.valid && !another.KeepsFor(other) && !Asked() && !Take(false, System(), 0, false, true).valid, "another level's system after the unload: restarted, and the memory is gone");

		Take(true, old, 999, false, false);
		Check(!Take(false, System(), 0, false, true).valid, "an unload with no ask remembers nothing");

		Ask(true);
		Take(true, old, 555, false, false);
		Ask(false);
		Check(!Take(false, System(), 0, false, true).valid, "an ask taken back after the unload drops what it found");

		Ask(true);
		Take(true, old, 444, false, false);
		Take(false, System(), 0, false, false);
		Check(Asked() && Take(false, System(), 0, false, true).clock == 444, "a second unload with nothing on keeps what the first found");
	}

	puts("SOURCE: sun_light.cpp's SetSystem asks star_clock_keep.h before it zeroes and puts the clock back at its end");
	{
		std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
		std::string::size_type const from = sun.find("void SunLight_SetSystem(");
		std::string::size_type const to = from == std::string::npos ? std::string::npos : sun.find("\n}", from);
		std::string const body = to == std::string::npos ? std::string() : sun.substr(from, to - from);
		std::string::size_type const take = body.find("StarClockKeep::Take(");
		std::string::size_type const zero = body.find("systemStartedAt = 0;");
		std::string::size_type const put = body.find("keep.KeepsFor(systemNow)");
		std::string::size_type const set = body.find("SunLight_SystemClockSet(keep.clock);");

		Check(!body.empty(), "avpx/game/weather-water/sun_light.cpp is read and holds SunLight_SetSystem");
		Check(take != std::string::npos && zero != std::string::npos && take < zero, "the ask is taken BEFORE the clock is zeroed");
		Check(put != std::string::npos && set != std::string::npos && put < set && body.find("systemOn = true;") < put, "the clock is put back only when keep.KeepsFor(systemNow), after systemOn = true");
		Check(sun.find("systemClockHeld, system != nullptr);") != std::string::npos, "the unload (no system put on) is told apart from a put-on");
		Check(sun.find("void SunLight_KeepClockOnNextSet(bool keep)") != std::string::npos && sun.find("StarClockKeep::Ask(keep);") != std::string::npos, "SunLight_KeepClockOnNextSet is the editor's one way to ask");
	}

	printf("%d checks, %d failed\n", checks, failed);

	return failed == 0 ? 0 : 1;
}
