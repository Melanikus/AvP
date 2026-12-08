// pulsar_stand_in.h: THE PULSAR'S STAND-IN, and the sums of its own lens. Written 2026-12-08 for the AvP port.
//
// WHY A STAND-IN. A star system's record (star_system.h, layout 2) says what a body is (a star, a planet, a moon) but not what KIND of
// star: nothing in a level says which star is a pulsar. That comes with the record's next layout. Until then, a test run names one with
// two launch words, read only under -dev (winmain.cpp), and checked here as hostile (Tao 3: the launch line is typed, so every character of
// it is looked at before it is used):
//   -rendersystempulsar=NAME      the body that is the pulsar, by its name in the record, with _ for each space (a launch word has no
//                                 spaces): at most kNameBytes - 1 letters, each a printable one, else refused and said
//   -rendersystempulsarturns=N    how many times a minute it turns, 1 to SunSums::kMostPulsarTurns (the same limit as a pulsar sun's
//                                 flashing); kDefaultTurns when not asked
// When the level's system is put on, the name is matched against its bodies (PulsarIn): it must be a body of the system, a star, and not
// the system's sun, else it is refused and the log says why. Layout 3 will change only where the answer comes from: what it drives stays
// (sun_light.cpp, THE PULSAR: its beams, its own picture and lens, and its flashes on the map).
//
// THE SUMS OF ITS OWN LENS (sun_light.cpp, THE PULSAR'S OWN LENS; shaders/lightLensBody.psh). Light from behind a black hole is bent by an
// amount that grows with how far behind the hole its source is, from nothing at the hole's own distance. The pulsar's lens is worked out
// from f: how far behind the hole it is along our line of sight to the hole, over the most it reaches there in one turn of the pair
// (MostBehindKm, from the pair's own orbits). f is 1 at its farthest, so there it is bent as the far sky is, the look picked for it; the
// shadow and gas hide it from nothing at f 0 to all of it at kCoverRamp. A beam of it is a straight line in space, so along it f changes
// evenly: BeamSlope says how much for each shadow radius along it on the sky.
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>

#include <string>
#include <vector>

#include "command_line_word.h"
#include "star_system.h"

namespace PulsarStandIn
{
	// How many times a minute the pulsar turns when no word asks: chosen on 2026-12-08 by watching it (20 was too slow to see the lens at
	// work, 120 too fast)
	int const kDefaultTurns = 60;
	// The most it may turn a minute: the same limit as a pulsar sun's flashing (sun_light.h, SunSums::kMostPulsarTurns), under the rate that
	// can give some people seizures
	int const kMostTurns = 120;

	// How many places round one turn of the pulsar MostBehindKm looks at, for the most it reaches behind the hole
	int const kSamples = 72;
	// How far behind the hole (as f) the pulsar must be for the shadow and gas to hide all of it: from nothing at f 0 (lightLensBody.psh, the
	// same number)
	double const kCoverRamp = 0.05;
	// The most f may be, or change for each shadow radius along a beam: so no sum runs away, whatever the record's numbers
	double const kMostF = 1000.0;

	struct Words
	{
		bool asked = false;            // -rendersystempulsar= was there and read
		std::string name;              // the body's name as the record has it (each _ read as a space)
		int turns = kDefaultTurns;     // turns a minute
		std::vector<std::string> lines;   // what the log says about the words that were there, in the order read
	};

	// Reads the two words. `find` gives back where a word is on the launch line, or 0 when it isn't there: winmain.cpp's devNumber (which also
	// says in the log when a word was asked for without -dev)
	template <typename Find>
	inline Words Read(const Find &find)
	{
		Words words;
		char const *const named = find("-rendersystempulsar=");

		if (named)
		{
			char const *const start = named + sizeof("-rendersystempulsar=") - 1;
			std::string name;
			bool good = true;
			char const *at = start;

			for (; *at != 0 && !CommandLineIsGap(*at); at++)
			{
				unsigned char const letter = (unsigned char)*at;

				// a printable letter, 33 to 126 (a space ends the word; _ stands for one)
				if (letter < 33 || letter > 126)
				{
					good = false;
					break;
				}

				name += (letter == '_') ? ' ' : (char)letter;

				if ((int)name.size() > StarSystem::kNameBytes - 1)
				{
					good = false;
					break;
				}
			}

			if (!good || name.empty())
			{
				words.lines.push_back("sun: -rendersystempulsar= takes a body's name, 1 to " + std::to_string(StarSystem::kNameBytes - 1) +
					" printable letters with _ for each space, so no star is taken for a pulsar");
			}
			else
			{
				words.asked = true;
				words.name = name;
				words.lines.push_back("sun: the star system's body \"" + name + "\" is asked for as a pulsar, for a test (-rendersystempulsar)");
			}
		}

		char const *const turns = find("-rendersystempulsarturns=");

		if (turns)
		{
			long times = 0;

			if (!CommandLineWholeNumber(turns + sizeof("-rendersystempulsarturns=") - 1, &times) || times < 1 || times > kMostTurns)
			{
				words.lines.push_back("sun: -rendersystempulsarturns= takes a whole number, 1 to " + std::to_string(kMostTurns) + ", so the pulsar turns " +
					std::to_string(kDefaultTurns) + " times a minute");
			}
			else
			{
				words.turns = (int)times;
				words.lines.push_back("sun: the pulsar turns " + std::to_string(times) + " times a minute (-rendersystempulsarturns)");
			}
		}

		return words;
	}

	// The body the words name in this system, or -1 with why in `why`: no name was asked for, or no body of the system has that name, or it
	// is not a star, or it is the system's sun (sun, from StarSystem::SunOf)
	inline int PulsarIn(const StarSystem::System &system, int sun, const Words &words, std::string *why)
	{
		why->clear();

		if (!words.asked)
		{
			*why = "no body was named";
			return -1;
		}

		for (int which = 0; which < system.count && which < StarSystem::kMostBodies; which++)
		{
			StarSystem::Body const &body = system.bodies[which];
			size_t const length = strnlen(body.name, StarSystem::kNameBytes);

			if (!body.used || words.name.size() != length || memcmp(words.name.data(), body.name, length) != 0)
			{
				continue;
			}

			if (body.kind != StarSystem::kStar)
			{
				*why = "\"" + words.name + "\" is not a star";
				return -1;
			}

			if (which == sun)
			{
				*why = "\"" + words.name + "\" is the system's sun";
				return -1;
			}

			return which;
		}

		*why = "the system has no body named \"" + words.name + "\"";
		return -1;
	}

	// How far behind the hole the pulsar is at this clock, along `sight` (the way from the eye to the hole, one unit long), in km: under 0 in
	// front of it
	inline double BehindKm(const StarSystem::System &system, int64_t clock, int pulsar, int hole, StarSystem::Way sight)
	{
		StarSystem::Way places[StarSystem::kMostBodies];

		StarSystem::PlacesAt(system, clock, places);
		return StarSystem::DotOf(StarSystem::Minus(places[pulsar], places[hole]), sight);
	}

	// The most it reaches behind the hole along `sight` over one turn of it (its turn times the system's pace, in clock steps), at kSamples
	// places, from this clock. 0 when it never goes behind, or its turn is none. The clock's step between two places is a whole share of the
	// turn, so no sum can run past the clock's own numbers
	inline double MostBehindKm(const StarSystem::System &system, int64_t clock, int pulsar, int hole, StarSystem::Way sight)
	{
		int64_t const whole = (int64_t)system.bodies[pulsar].turn * (int64_t)system.pace;
		int64_t const step = whole / kSamples;
		double most = 0.0;

		for (int sample = 0; step > 0 && sample < kSamples; sample++)
		{
			double const behind = BehindKm(system, clock + step * sample, pulsar, hole, sight);

			most = (behind > most) ? behind : most;
		}

		return most;
	}

	// f, before it is held: behind over most, kept within kMostF either way; 0 when most is none or a sum is not a number
	inline double FBefore(double behindKm, double mostKm)
	{
		double const f = (mostKm > 0.0) ? behindKm / mostKm : 0.0;

		return !(f > -kMostF) ? (f < 0.0 ? -kMostF : 0.0) : (f > kMostF) ? kMostF : f;
	}

	// f held to 0 to 1: the share of the far sky's lens the pulsar gets (its ring is the far sky's times the square root of f)
	inline double F(double behindKm, double mostKm)
	{
		double const f = FBefore(behindKm, mostKm);

		return (f < 0.0) ? 0.0 : (f > 1.0) ? 1.0 : f;
	}

	// How much the hole's shadow and gas hide the pulsar: from nothing at f 0 to all of it at kCoverRamp, smoothly (a shader's smoothstep)
	inline double Hidden(double f)
	{
		double const ramp = f / kCoverRamp;
		double const held = (ramp < 0.0) ? 0.0 : (ramp > 1.0) ? 1.0 : ramp;

		return held * held * (3.0 - 2.0 * held);
	}

	// How much f grows for each shadow radius along a beam on the sky: a point that far along it on the sky is that far across, and as much
	// deeper as the beam points away from us (away, the beam's way dotted with the way to the pulsar: + away from the eye) over how much of it
	// shows across the sky (shows, 0 to 1), at the pulsar's distance (km), over the most it reaches behind the hole. 0 when the beam points
	// straight at or away from us (it shows nothing across the sky), or a number is none; kept within kMostF
	inline double BeamSlope(double away, double shows, double distanceKm, double shadowRadians, double mostKm)
	{
		if (!(shows > 0.0001) || !(mostKm > 0.0) || !(distanceKm > 0.0) || !(shadowRadians > 0.0))
		{
			return 0.0;
		}

		double const slope = away * distanceKm * shadowRadians / (shows * mostKm);

		return !(slope > -kMostF) ? (slope < 0.0 ? -kMostF : 0.0) : (slope > kMostF) ? kMostF : slope;
	}
}
