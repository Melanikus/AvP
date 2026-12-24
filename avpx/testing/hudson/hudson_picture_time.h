// hudson_picture_time.h: THE LOG LINE A HUDSON PICTURE GETS, WITH ITS BUILD-UP TIME. Written 2026-12-24 for the AvP port.
//
// INTENT: no picture is read without its time. The weather's build-up (rain and snow lying deeper the longer it falls) is what a run's pictures show, and a picture taken before the
// build-up has had its time shows a level that is not yet what the run asked for: a run that asked for 120 seconds and took its picture at 5 read as a result before it was one.
// The game's own step reports are one line in 300 frames, which a reader had to count by hand and could count wrong (a frame's length varies with the machine). So the runner says it:
// for every picture it keeps, one line after the "hudson: saved" line, with the picture's name, the seconds the build-up has been stepped (the sum of the same `seconds` the step is
// given every frame, from the level's start: AvPxBuildUp_SecondsStepped), how many of the 300-frame step reports had been printed by then, and the wait the run asked for (walkdwell=)
// when it asked for one. A picture younger than that wait says so, in capitals, on the same line.
//
// THE LINE ONLY, with nothing of the game's in it, so a test can try it (tests/hudson_picture_time_test.cpp): hudson.cpp gives it the numbers. The tools that read a run's pictures
// (the picture-times tool of the project's docs) read this line back, so its words are a contract: "hudson: picture <name> at <seconds> s of build-up, <n> step reports before it".

#ifndef HUDSON_PICTURE_TIME_H
#define HUDSON_PICTURE_TIME_H

#include <string>

#include "real_numbers.h"

namespace HudsonPictureTime
{
	// seconds as a decimal with one place, written by whole tenths so that no locale's comma can come into it; a number that is no number is said so
	inline std::string Seconds(double seconds)
	{
		if (!IsRealNumberFrom(seconds, 0.0, 1.0e9))
		{
			return "no number";
		}

		long long const tenths = (long long)(seconds * 10.0 + 0.5);

		return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
	}

	// A picture is YOUNG when the run asked for a wait and the build-up had not run that long. No wait asked, no build-up to count it by, or a clock that is no number: not young
	inline bool IsYoung(bool buildUpOn, double seconds, int askedSeconds)
	{
		return buildUpOn && askedSeconds > 0 && IsRealNumberFrom(seconds, 0.0, 1.0e9) && seconds < (double)askedSeconds;
	}

	// The line: buildUpOn is whether the build-up was stepping at all (a level with no weather, or a run with none asked, has none: no seconds to give)
	inline std::string Line(char const *name, bool buildUpOn, double seconds, int reports, int askedSeconds)
	{
		std::string const picture = std::string("hudson: picture ") + (name ? name : "?");

		if (!buildUpOn)
		{
			return picture + " at no build-up: this level has none running" + (askedSeconds > 0 ? ", and the run asked for a wait of " + std::to_string(askedSeconds) + " s that nothing counts" : std::string());
		}

		std::string line = picture + " at " + Seconds(seconds) + " s of build-up, " + std::to_string(reports) + " step reports before it";

		if (askedSeconds > 0)
		{
			line += ", the run asked for a wait of " + std::to_string(askedSeconds) + " s";

			if (IsYoung(buildUpOn, seconds, askedSeconds))
			{
				line += ": TOO YOUNG: THIS PICTURE IS " + Seconds(seconds) + " s OF BUILD-UP AND THE RUN ASKED FOR " + std::to_string(askedSeconds) + " s";
			}
		}

		return line;
	}
}

#endif
