// second_sun.h: THE SECOND SUN, and the light of every star but the sun. Written 2026-12-08 for the AvP port.
//
// STUB FOR THE RED ROWS (tests/second_sun_test.cpp): every answer here is the wrong one on purpose, until the code is written.

#pragma once

#include <string>
#include <vector>

#include "command_line_word.h"
#include "star_system.h"

namespace SecondSun
{
	double const kMostShare = 100.0;

	inline double ShareOf(const StarSystem::System &, const StarSystem::InTheSky &, const StarSystem::InTheSky &)
	{
		return -1.0;
	}

	inline int PickIn(const StarSystem::System &, const StarSystem::InTheSky *, int, int)
	{
		return -2;
	}

	struct Words
	{
		bool light = false;
		bool shadows = false;
		float boost = 0.0f;
		std::vector<std::string> lines;
	};

	template <typename Find>
	inline Words Read(const Find &)
	{
		return Words();
	}
}
