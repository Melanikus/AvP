// pulsar_lens.h: the sums of a pulsar's own lens.
//
// WHAT IT IS FOR. A pulsar that goes behind a black hole should be seen through the hole's lens, as the far sky is. These are the plain sums for that,
// so that the sky's code (sun_light.cpp) and the shader (lightLensBody.psh) use one definition. They hold no game state; tests/pulsar_lens_test.cpp
// tries them. READ FIRST: THE SUMS OF ITS OWN LENS, below, then F and BeamSlope.
//
// WHERE THE PULSAR COMES FROM. A star system's record says what a body is (a star, a planet, a moon, a pulsar). Layout 3 of the record
// (star_system.h) carries a body of kind kPulsar with its turns a minute and its beams, range-checked where the record is read; a system whose record
// has no pulsar has none. Launch words no longer name a pulsar or its turns.
//
// THE SUMS OF ITS OWN LENS (sun_light.cpp, THE PULSAR'S OWN LENS; shaders/lightLensBody.psh). Light from behind a black hole is bent by an
// amount that grows with how far behind the hole its source is, from nothing at the hole's own distance. The pulsar's lens is worked out
// from f: how far behind the hole it is along our line of sight to the hole, over the most it reaches there in one turn of the pair
// (MostBehindKm, from the pair's own orbits). f is 1 at its farthest, so there it is bent as the far sky is, the look picked for it; the
// shadow and gas hide it from nothing at f 0 to all of it at kCoverRamp. A beam of it is a straight line in space, so along it f changes
// evenly: BeamSlope says how much for each shadow radius along it on the sky.
#pragma once

#include <stdint.h>

#include "star_system.h"

// Everything about a pulsar's lens is in this namespace: its limits, the sums of how far behind the hole it is, and the share of the lens it gets. No
// game state is held.
namespace PulsarLens
{
	// kDefaultTurns: how many times a minute a pulsar turns when nothing gives its turns (chosen by watching it: 20 was too slow to see the lens at work, 120
	// too fast). A record's pulsar always gives its own (star_system.h kFewestPulseTurns to kMostPulseTurns), so this is only what a sum starts from before
	// a system is put on.
	int const kDefaultTurns = 60;
	// kMostTurns: the most it may turn a minute: the same limit as a pulsar sun's flashing (sun_light.h, SunSums::kMostPulsarTurns, held equal by a
	// static_assert in sun_light.cpp), under the rate that can give some people seizures.
	int const kMostTurns = 120;

	// How many places round one turn of the pulsar MostBehindKm looks at, for the most it reaches behind the hole
	int const kSamples = 72;
	// How far behind the hole (as f) the pulsar must be for the shadow and gas to hide all of it: from nothing at f 0 (lightLensBody.psh, the
	// same number)
	double const kCoverRamp = 0.05;
	// The most f may be, or change for each shadow radius along a beam: so no sum runs away, whatever the record's numbers
	double const kMostF = 1000.0;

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
