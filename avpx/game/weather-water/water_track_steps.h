// water_track_steps.h: THE STEPS ALONG A MOVER'S TRACK that its places on the water's map are made ready for. Written 2026-12-30 for the AvP port.
//
// WHY. A door goes along a track the level gives it, so every place it can stand is known when the level starts. The water's map is made for a few of them, the
// STEPS, before the game runs (water_ready_places.h), and while it runs a door is taken to stand at the step nearest to where it is.
//
// HOW CLOSE TOGETHER. No corner of the mover goes the reach or more between two steps, by the same sum that says a mover moved (water_movers_frame.h
// AvPxMoversFrame_Moved: a quarter of the map's cell, its place and its turn both asked). A section of a track goes its way in time, not evenly in place (a
// smoothed one speeds up and slows down), so a section is cut into equal times, more and more of them, until every two side by side are that near. Both ends of
// every section are steps, so a door at rest at an end stands exactly on one.
//
// A TRACK THAT NEEDS TOO MANY STEPS, or has none, gives no steps: its mover stays on the map as the level starts, and whoever asked says so in the log. The
// sections' lengths are the level's own numbers and are checked here before any is used.
//
// Nothing of the game is in here: the pose at a time is asked of the caller (track.h Track_PoseAt). Its rows: tests/water_track_steps_test.cpp.

#ifndef WATER_TRACK_STEPS_H
#define WATER_TRACK_STEPS_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <functional>
#include <vector>

#include "water_movers_frame.h"

struct AvPxTrackPose
{
	int place[3] = { 0, 0, 0 };
	int turn[9] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };   // the nine numbers of its turn's matrix, as the game keeps them
};

struct AvPxTrackStep
{
	int section = 0, timer = 0;   // where the track is: its section, and the time into it
	AvPxTrackPose pose;
};

typedef std::function<AvPxTrackPose(int section, int timer)> AvPxTrackPoseAt;

// THE STEPS of a track, in the order it plays: lengths holds each section's time. radius: the farthest corner of the mover from its place; reach: how far a corner may
// go between two steps. False, and none given: no section, a section with no length, a reach that is none, or more than `most` steps. The last step of a section
// and the first of the next are one step where the mover stands the same at both (on a track that is joined end to end), and two where it jumps
inline bool AvPxTrackSteps_Make(std::vector<int> const &lengths, double radius, double reach, int most, AvPxTrackPoseAt const &poseAt, std::vector<AvPxTrackStep> *steps)
{
	steps->clear();

	if (lengths.empty() || most < 2 || lengths.size() > (size_t)most || !(reach > 0.0) || !(radius >= 0.0))
	{
		return false;
	}

	for (size_t s = 0; s < lengths.size(); s++)
	{
		std::vector<AvPxTrackStep> ofSection;
		bool close = false;

		if (lengths[s] < 1)
		{
			steps->clear();
			return false;
		}

		for (int parts = 1; parts < most && parts <= lengths[s] && !close; parts++)
		{
			ofSection.clear();
			close = true;

			for (int i = 0; i <= parts && close; i++)
			{
				AvPxTrackStep step;

				step.section = (int)s;
				step.timer = (int)((int64_t)lengths[s] * (int64_t)i / (int64_t)parts);
				step.pose = poseAt(step.section, step.timer);
				close = i == 0 || !AvPxMoversFrame_Moved(step.pose.place, step.pose.turn, ofSection.back().pose.place, ofSection.back().pose.turn, radius, reach);
				ofSection.push_back(step);
			}
		}

		if (!close)
		{
			steps->clear();
			return false;
		}

		size_t const from = (!steps->empty() && AvPxMoversFrame_Kept(steps->back().pose.place, steps->back().pose.turn, ofSection[0].pose.place, ofSection[0].pose.turn)) ? 1u : 0u;

		if (steps->size() + ofSection.size() - from > (size_t)most)
		{
			steps->clear();
			return false;
		}

		steps->insert(steps->end(), ofSection.begin() + (ptrdiff_t)from, ofSection.end());
	}

	return true;
}

// THE STEP A MOVER STANDS NEAREST TO: of the steps its corners are within the reach of, the one its corners are least far from; -1 when it is within the reach of
// none (it is off its track: something else moved it, or its track is not the one the steps were made of). By where it stands, never by its track's clock, so the
// answer is right whatever set its place
inline int AvPxTrackSteps_Nearest(std::vector<AvPxTrackStep> const &steps, AvPxTrackPose const &now, double radius, double reach)
{
	int nearest = -1;
	double least = 0.0;

	for (size_t i = 0; i < steps.size(); i++)
	{
		if (AvPxMoversFrame_Moved(now.place, now.turn, steps[i].pose.place, steps[i].pose.turn, radius, reach))
		{
			continue;
		}

		double apart = AvPxMoversFrame_Carried(now.turn, steps[i].pose.turn, radius);

		for (int a = 0; a < 3; a++)
		{
			apart += fabs((double)now.place[a] - (double)steps[i].pose.place[a]);
		}

		if (nearest < 0 || apart < least)
		{
			nearest = (int)i;
			least = apart;
		}
	}

	return nearest;
}

#endif
