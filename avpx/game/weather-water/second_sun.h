// second_sun.h: the second sun, and the light of every star but the sun.
//
// WHAT IT IS FOR. A level's star system (star_system.h) can put more than one star in the map's sky. What each one does to the map:
// - THE SUN (StarSystem::SunOf: the star giving the map the most light as the system starts) lights the map and casts its shadows, as any sun does
//   (sun_light.h).
// - THE SECOND SUN, the star giving the most light after it, casts its own shadows too, and lights the map exactly as the sun's rays do: as squarely
//   as a surface faces it, where its own shadow picture says its ray got to.
// - EVERY STAR AFTER THOSE TWO adds a soft light with no shadows, only on what is under the open sky.
// Each by its SHARE of the sun's light: the light it gives the map over the light the sun gives (StarSystem::LightOf, its width as seen, squared, times
// its heat to the fourth). A star giving a sixth of the sun's light lights the map a sixth as much. How a star's light is drawn (soft, its shadows'
// edges) is sun_light.cpp's and shaders/lightSkyBody.psh's. Without this file the other stars would light nothing, or without a measure.
//
// Plain sums with nothing of the renderer or the game, so tests/second_sun_test.cpp tries them with no game running. sun_light.cpp uses them every
// frame (DrawTheSystemsBodies), and winmain.cpp reads the launch words. READ FIRST: ShareOf, then PickIn.

#pragma once

#include <string>
#include <vector>

#include "command_line_word.h"
#include "star_system.h"

// Everything about the stars but the sun is in this namespace: the share of a star, which star is the second sun, and the three launch words. No game
// state is held.
namespace SecondSun
{
	// The most a star's share is drawn at. The sun is picked once, as the system starts, so as the stars go round another can come to give
	// more light than it does; a hundred times is drawn as it is, and more is held there, so a share that runs away (a star passing very
	// near) is never drawn as a light without end. Picked
	double const kMostShare = 100.0;

	// Whether a body number is one of the system's, and that body is used (read and understood, star_system.h). Nothing past the list is
	// ever read (Tao 3)
	inline bool IsABody(const StarSystem::System &system, int body)
	{
		return body >= 0 && body < system.count && body < StarSystem::kMostBodies && system.bodies[body].used;
	}

	// A star's share of the sun's light on the map, both as the map sees them (their places in its sky: StarSystem::SkyFrom), 0 to kMostShare.
	// 0 when either isn't a body of the system, when the sun gives no light from where it is (a distance of 0 or not a number: LightOf gives
	// 0), or when the sum isn't a number. Never a division by 0
	inline double ShareOf(const StarSystem::System &system, const StarSystem::InTheSky &star, const StarSystem::InTheSky &sun)
	{
		if (!IsABody(system, star.body) || !IsABody(system, sun.body))
		{
			return 0.0;
		}

		double const sunLight = StarSystem::LightOf(system.bodies[sun.body], sun.distanceKm);

		if (!(sunLight > 0.0))
		{
			return 0.0;
		}

		double const share = StarSystem::LightOf(system.bodies[star.body], star.distanceKm) / sunLight;

		// written so a share that isn't a number is 0 too
		return !(share >= 0.0) ? 0.0 : (share > kMostShare) ? kMostShare : share;
	}

	// WHICH IS THE SECOND SUN: its place in the sky's list (StarSystem::SkyFrom gives it, the farthest first), the star that isn't the sun
	// (sun: its body number, StarSystem::SunOf) giving the map the most light; the first of the brightest, when two give the same. -1 for none:
	// a system with one star, an empty sky, or no list. Never a planet or a moon, and never a body outside the system
	inline int PickIn(const StarSystem::System &system, const StarSystem::InTheSky *sky, int count, int sun)
	{
		int second = -1;
		double most = 0.0;

		for (int which = 0; sky && which < count; which++)
		{
			StarSystem::InTheSky const &one = sky[which];

			if (one.body == sun || !IsABody(system, one.body) || system.bodies[one.body].kind != StarSystem::kStar)
			{
				continue;
			}

			double const light = StarSystem::LightOf(system.bodies[one.body], one.distanceKm);

			if (second < 0 || light > most)
			{
				second = which;
				most = light;
			}
		}

		return second;
	}

	// THE LAUNCH WORDS, for a test run's controls (winmain.cpp reads them with -dev, as every -render word):
	//   -rendersecondsunoff          no star but the sun lights the map
	//   -rendersecondsunshadowsoff   the second sun casts no shadows: it gives the soft light of the stars after it
	//   -rendersecondsunboost=N      every star but the sun lights the map N times as strongly, 1 to 100. A test's positive control: a light
	//                                a sixth of the sun's, on a wall turned from the eye, can't be told from none in a film
	struct Words
	{
		bool light = true;      // the stars but the sun light the map
		bool shadows = true;    // the second sun casts its shadows
		float boost = 1.0f;     // how many times as strongly they light it
		std::vector<std::string> lines;   // what the log says about the words that were there, in the order read
	};

	// Reads the three words. `find` gives back where a word is on the launch line, or 0 when it isn't there: winmain.cpp's devNumber (which
	// also says in the log when a word was asked for without -dev). A boost that isn't a whole number from 1 to 100 is refused and said
	// (Tao 3: the launch line is typed, so it is hostile until each character has been looked at)
	template <typename Find>
	inline Words Read(const Find &find)
	{
		Words words;

		if (find("-rendersecondsunoff"))
		{
			words.light = false;
			words.lines.push_back("sun: the star system's stars but the sun give no light on the map (-rendersecondsunoff)");
		}

		if (find("-rendersecondsunshadowsoff"))
		{
			words.shadows = false;
			words.lines.push_back("sun: the star system's second sun casts no shadows; it gives the soft light of the stars after it (-rendersecondsunshadowsoff)");
		}

		char const *const boost = find("-rendersecondsunboost=");

		if (boost)
		{
			long times = 0;

			if (!CommandLineWholeNumber(boost + sizeof("-rendersecondsunboost=") - 1, &times) || times < 1 || times > 100)
			{
				words.lines.push_back("sun: -rendersecondsunboost= takes a whole number, 1 to 100, so the stars' light is left as it is");
			}
			else
			{
				words.boost = (float)times;
				words.lines.push_back("sun: the star system's stars but the sun give " + std::to_string(times) + " times their light on the map (-rendersecondsunboost)");
			}
		}

		return words;
	}
}
