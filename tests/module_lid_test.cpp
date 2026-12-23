// module_lid_test.cpp: A MODULE'S LID, the pure rule (avpx/game/weather-water/module_lid.h). Written 2026-12-23 for the AvP port.
// Tried: a face on the top of a module the level's own record makes rain is a lid; the same face on a module that only has weather because it was put on every
// module is not (a room's ceiling); how near the top counts; a place outside the box; counts that can't be real; a place that is no number.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>

#include <limits>
#include <string>

#include "module_lid.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// A level's weathered modules as the build-up asks about them: boxes in a row, the first byRecord of them named by the level's own records
struct Box
{
	int xMin, zMin, xMax, zMax, top;
};

static bool IsLid(Box const *boxes, int byRecord, int count, double x, double z, double y)
{
	for (int r = 0; r < AvPxModuleLid_Makers(byRecord, count); r++)
	{
		if (AvPxModuleLid_OnTop(boxes[r].xMin, boxes[r].zMin, boxes[r].xMax, boxes[r].zMax, boxes[r].top, x, z, y))
		{
			return true;
		}
	}

	return false;
}

int main()
{
	// a yard the level's maker ticked (its top 14 m over the ground at y 0), and beside it a closed room that only has weather because every module got it
	Box const boxes[2] = { { 0, 0, 10000, 10000, -14000 }, { 10000, 0, 20000, 10000, -3000 } };

	printf("A module's lid\n");
	Check(IsLid(boxes, 1, 2, 5000.0, 5000.0, -14000.0), "a face on the ticked yard's box top is its lid");
	Check(IsLid(boxes, 1, 2, 5000.0, 5000.0, -13980.0) && IsLid(boxes, 1, 2, 5000.0, 5000.0, -14020.0), "20 units under or over the top still lies on it");
	Check(!IsLid(boxes, 1, 2, 5000.0, 5000.0, -13979.0) && !IsLid(boxes, 1, 2, 5000.0, 5000.0, -14021.0), "21 units off does not: a roof inside the box is a roof");
	Check(!IsLid(boxes, 1, 2, 15000.0, 5000.0, -3000.0), "the room's ceiling lies on its own box top, but nobody ticked the room: a ceiling, not a lid");
	Check(IsLid(boxes, 2, 2, 15000.0, 5000.0, -3000.0), "the same face when the level's record does name that module: a lid");
	Check(!IsLid(boxes, 0, 2, 5000.0, 5000.0, -14000.0), "a level with no record of its own (weather on every module alone) has no lids at all");
	Check(!IsLid(boxes, 1, 2, 5000.0, 10001.0, -14000.0) && !IsLid(boxes, 1, 2, -1.0, 5000.0, -14000.0), "a place outside the box's x and z is on no top");
	Check(IsLid(boxes, 1, 2, 0.0, 0.0, -14000.0) && IsLid(boxes, 1, 2, 10000.0, 10000.0, -14000.0), "the box's own edges count");

	printf("\nNumbers that can't be real\n");
	Check(AvPxModuleLid_Makers(1, 2) == 1 && AvPxModuleLid_Makers(2, 2) == 2 && AvPxModuleLid_Makers(0, 2) == 0, "as many as the records named");
	Check(AvPxModuleLid_Makers(7, 2) == 2 && AvPxModuleLid_Makers(2147483647, 2) == 2, "never more than the list holds");
	Check(AvPxModuleLid_Makers(-1, 2) == 0 && AvPxModuleLid_Makers(1, -5) == 0 && AvPxModuleLid_Makers(-2147483647 - 1, 0) == 0, "never fewer than none");
	Check(!IsLid(boxes, 2, 2, std::numeric_limits<double>::quiet_NaN(), 5000.0, -14000.0) && !IsLid(boxes, 2, 2, 5000.0, 5000.0, std::numeric_limits<double>::quiet_NaN()),
		"a place or a height that is no number is on no top");
	Check(!IsLid(boxes, 2, 2, std::numeric_limits<double>::infinity(), 5000.0, -14000.0), "nor one without end");

	printf("\nThe back of a ceiling whose water is not drawn\n");
	Check(AvPxModuleLid_BackIsHidden(true, 0), "a roof met from behind on a level with no record of its own (all indoors): its water is not drawn");
	Check(!AvPxModuleLid_BackIsHidden(true, 1) && !AvPxModuleLid_BackIsHidden(true, 66), "the same roof on a level whose own records name raining modules: a shelter under an open sky, its water and veils stay");
	Check(!AvPxModuleLid_BackIsHidden(false, 0) && !AvPxModuleLid_BackIsHidden(false, 3), "a floor met from above is a floor, on any level");
	Check(AvPxModuleLid_BackIsHidden(true, -5) && AvPxModuleLid_BackIsHidden(true, -2147483647 - 1), "a count that can't be real reads as none");

	printf("\n%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
