// The rows of water_track_steps.h: the steps along a mover's track, and the step a mover stands nearest to. Written 2026-12-30 for the AvP port.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "water_track_steps.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	checksFailed += good ? 0 : 1;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());
}

static int const kOne = 65536;

static AvPxTrackPose At(int x, int y, int z, double turned = 0.0)
{
	AvPxTrackPose pose;
	int const c = (int)lround(cos(turned) * kOne), s = (int)lround(sin(turned) * kOne);
	int const turn[9] = { c, 0, s, 0, kOne, 0, -s, 0, c };

	pose.place[0] = x;
	pose.place[1] = y;
	pose.place[2] = z;
	memcpy(pose.turn, turn, sizeof(turn));
	return pose;
}

// every two steps side by side of one section nearer than the reach
static bool AllNear(std::vector<AvPxTrackStep> const &steps, double radius, double reach)
{
	for (size_t i = 1; i < steps.size(); i++)
	{
		if (steps[i].section == steps[i - 1u].section
			&& AvPxMoversFrame_Moved(steps[i].pose.place, steps[i].pose.turn, steps[i - 1u].pose.place, steps[i - 1u].pose.turn, radius, reach))
		{
			return false;
		}
	}

	return true;
}

int main()
{
	std::vector<AvPxTrackStep> steps;

	printf("a door that slides\n");
	{
		AvPxTrackPoseAt const slide = [](int, int timer) { return At((int)(1520LL * timer / 65536), 0, 0); };

		Check(AvPxTrackSteps_Make({ 65536 }, 900.0, 250.0, 64, slide, &steps) && steps.size() == 8u, "1,520 along with a reach of 250: eight steps, seven parts of under 250 each");
		Check(steps.front().timer == 0 && steps.back().timer == 65536 && steps.back().pose.place[0] == 1520, "both ends are steps, exactly");
		Check(AllNear(steps, 900.0, 250.0), "no two side by side the reach or more apart");

		bool all = true;

		for (int t = 0; t <= 65536; t += 37)
		{
			int const step = AvPxTrackSteps_Nearest(steps, slide(0, t), 900.0, 250.0);

			all = all && step >= 0 && abs(steps[(size_t)step].pose.place[0] - slide(0, t).place[0]) <= 1520 / 14 + 2;
		}

		Check(all, "wherever it stands along the way, its nearest step is within half a part of it");
		Check(AvPxTrackSteps_Nearest(steps, At(1520, 0, 0), 900.0, 250.0) == 7 && AvPxTrackSteps_Nearest(steps, At(0, 0, 0), 900.0, 250.0) == 0, "at rest at an end it stands on the end's own step");
		Check(AvPxTrackSteps_Nearest(steps, At(700, 0, 400), 900.0, 250.0) == -1 && AvPxTrackSteps_Nearest(steps, At(0, 0, 0, 1.0), 900.0, 250.0) == -1, "off its track, by its place or by its turn: no step");
		Check(AvPxTrackSteps_Nearest(std::vector<AvPxTrackStep>(), At(0, 0, 0), 900.0, 250.0) == -1, "no steps: none is near");
	}

	printf("a door that turns where it stands\n");
	{
		AvPxTrackPoseAt const swing = [](int, int timer) { return At(5000, 0, 5000, 1.5707963 * timer / 65536.0); };

		Check(AvPxTrackSteps_Make({ 65536 }, 1000.0, 250.0, 64, swing, &steps) && steps.size() > 6u && AllNear(steps, 1000.0, 250.0), "its place never changes, and it has steps by its turn");
		Check(AvPxTrackSteps_Nearest(steps, swing(0, 65536), 1000.0, 250.0) == (int)steps.size() - 1, "open, it stands on the last");
	}

	printf("a section that goes its way unevenly\n");
	{
		AvPxTrackPoseAt const uneven = [](int, int timer) { double const u = timer / 65536.0; return At((int)(2000.0 * u * u * u), 0, 0); };

		Check(AvPxTrackSteps_Make({ 65536 }, 100.0, 250.0, 64, uneven, &steps) && AllNear(steps, 100.0, 250.0) && steps.size() > 20u, "cut until its fastest part is near enough too");
	}

	printf("two sections\n");
	{
		AvPxTrackPoseAt const joined = [](int section, int timer) { return section == 0 ? At((int)(400LL * timer / 1000), 0, 0) : At(400, 0, (int)(400LL * timer / 1000)); };
		AvPxTrackPoseAt const apart = [](int section, int timer) { return At(section * 5000 + (int)(400LL * timer / 1000), 0, 0); };

		Check(AvPxTrackSteps_Make({ 1000, 1000 }, 100.0, 250.0, 64, joined, &steps) && steps.size() == 5u, "joined end to end: the shared end is one step");
		Check(AvPxTrackSteps_Make({ 1000, 1000 }, 100.0, 250.0, 64, apart, &steps) && steps.size() == 6u, "a jump between them: both ends are steps");
		Check(!AvPxTrackSteps_Make({ 1000, 1000 }, 100.0, 250.0, 5, apart, &steps) && steps.empty(), "more steps in all than the most: none given");
	}

	printf("what a level's numbers may not be\n");
	{
		int asked = 0;
		AvPxTrackPoseAt const counted = [&asked](int, int timer) { asked++; return At(timer, 0, 0); };

		Check(!AvPxTrackSteps_Make({}, 100.0, 250.0, 64, counted, &steps) && !AvPxTrackSteps_Make({ 0 }, 100.0, 250.0, 64, counted, &steps)
			&& !AvPxTrackSteps_Make({ -5 }, 100.0, 250.0, 64, counted, &steps) && !AvPxTrackSteps_Make({ 100 }, 100.0, 0.0, 64, counted, &steps) && asked == 0, "no section, no length, a length under 0, no reach: none, and no pose asked");
		Check(!AvPxTrackSteps_Make(std::vector<int>(65u, 100), 100.0, 250.0, 64, counted, &steps) && asked == 0, "more sections than the most steps: none, and no pose asked");
		Check(!AvPxTrackSteps_Make({ 2000000000 }, 100.0, 250.0, 64, counted, &steps) && asked < 64 * 64, "a way too long for the most steps: none, after a bounded search");
		Check(AvPxTrackSteps_Make({ 65536 }, 100.0, 250.0, 64, [](int, int) { return At(7, 7, 7); }, &steps) && steps.size() == 2u, "a track that goes nowhere: its two ends");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
