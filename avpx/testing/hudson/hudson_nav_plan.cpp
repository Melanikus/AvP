// Hudson's navigation: the sums, with nothing of the game in them, so that a test can run them. Written 2026-11-05 for the AvP port. hudson_nav.cpp says what navigation is.

#include "hudson_nav_plan.h"

#include <math.h>
#include <stdint.h>

// How much of a whole length is left along each axis after turning 45 degrees: one over the square root of two.
static int const kOneEighthOfATurn = 46341;

// The words for a refused route: it is longer than any route can be.
const char *const kHudsonNavRouteTooLong = "it's longer than any route can be";
// The words for a refused route: it has no steps.
const char *const kHudsonNavRouteEmpty = "it has no steps in it";
// The words for a refused route: it has more steps than a route can have.
const char *const kHudsonNavRouteTooManySteps = "it has more steps than a route can have";
// The words for a refused route: a line is longer than a line can be.
const char *const kHudsonNavRouteLineTooLong = "a line is longer than a line can be";
// The words for a refused route: a line starts with a word that is not one of the step words.
const char *const kHudsonNavRouteUnknownWord = "a line starts with a word that isn't walk, press, walkinto or other";
// The words for a refused route: a line's place is not three whole numbers within the world.
const char *const kHudsonNavRouteBadNumber = "a line's place isn't three whole numbers within the world";
// The words for a refused route: a line's name is empty, too long, or has a character a name cannot have.
const char *const kHudsonNavRouteBadName = "a line's name is empty, too long, or has a character a name can't have";

// Which module to head for next, from the list of which module links to which: the nearest one he has not been to, by how many modules he would pass. Gives the neighbour of from that starts the way there, or -1 when there is nowhere new.
int HudsonNav_NextModule(const std::vector<std::vector<int> > &links, int from, const std::vector<char> &beenThere)
{
	int const count = (int)links.size();

	if (from < 0 || from >= count || beenThere.size() != links.size())
	{
		return -1;
	}

	// For each module reached, which neighbour of "from" the way there starts with. -1 means it hasn't been reached yet, and each module joins the list only once, so this always ends.
	std::vector<int> startedWith(links.size(), -1);
	std::vector<int> toLookAt;

	toLookAt.reserve(links.size());
	startedWith[from] = from;
	toLookAt.push_back(from);

	// The list only grows at its end, so the modules come in order of how far they are from where he stands: nearest first.
	for (size_t next = 0; next < toLookAt.size(); next++)
	{
		int const module = toLookAt[next];

		for (size_t i = 0; i < links[module].size(); i++)
		{
			int const neighbour = links[module][i];

			if (neighbour < 0 || neighbour >= count || startedWith[neighbour] != -1)
			{
				continue;
			}

			startedWith[neighbour] = (module == from) ? neighbour : startedWith[module];

			if (!beenThere[neighbour])
			{
				return startedWith[neighbour];
			}

			toLookAt.push_back(neighbour);
		}
	}

	return -1;
}

// Starts measuring whether he is getting anywhere, from this spot.
void HudsonNav_StartProgress(HudsonNavProgress *progress, int x, int y, int z)
{
	progress->x = x;
	progress->y = y;
	progress->z = z;
	progress->timeHere = 0;
}

// Called once a frame with where he is and how long the frame took. True when he has got nowhere for too long; moving away from the spot starts the measuring again from where he has got to.
bool HudsonNav_IsStuck(HudsonNavProgress *progress, int x, int y, int z, int frameTime)
{
	// As doubles, because the square of a long way wouldn't fit in a whole number, even 64 bits of one. They're exact for any distance near enough to matter here.
	double const dx = (double)x - progress->x;
	double const dy = (double)y - progress->y;
	double const dz = (double)z - progress->z;
	double const reach = (double)kHudsonNavProgressIsAtLeast * kHudsonNavProgressIsAtLeast;

	if (dx * dx + dy * dy + dz * dz >= reach)
	{
		HudsonNav_StartProgress(progress, x, y, z);
		return false;
	}

	// A frame can't take away from the time, and the time stops growing once it's said he's stuck, so it can't overflow however long this goes on.
	if (frameTime > 0 && progress->timeHere < kHudsonNavStuckAfter)
	{
		progress->timeHere += (frameTime < kHudsonNavStuckAfter) ? frameTime : kHudsonNavStuckAfter;
	}

	return progress->timeHere >= kHudsonNavStuckAfter;
}

// As doubles for the same reason as above
static double HowFar(int dx, int dy, int dz)
{
	double const x = dx;
	double const y = dy;
	double const z = dz;

	return sqrt(x * x + y * y + z * z);
}

// Starts measuring whether he is getting nearer to where he is going, given how far he is from it now.
void HudsonNav_StartTowards(HudsonNavTowards *towards, int dx, int dy, int dz)
{
	towards->nearest = HowFar(dx, dy, dz);
	towards->timeSinceThen = 0;
}

// Whether he is getting any nearer to where he is going: true when he has not got nearer for kHudsonNavNoNearerAfter. A way round can take him further off for a while, so this is slower than the stuck rule.
bool HudsonNav_NotGettingNearer(HudsonNavTowards *towards, int dx, int dy, int dz, int frameTime)
{
	double const now = HowFar(dx, dy, dz);

	if (now <= towards->nearest - kHudsonNavNearerIsAtLeast)
	{
		HudsonNav_StartTowards(towards, dx, dy, dz);
		return false;
	}

	if (frameTime > 0 && towards->timeSinceThen < kHudsonNavNoNearerAfter)
	{
		towards->timeSinceThen += (frameTime < kHudsonNavNoNearerAfter) ? frameTime : kHudsonNavNoNearerAfter;
	}

	return towards->timeSinceThen >= kHudsonNavNoNearerAfter;
}

// Whether how far he came down fits how long he was in the air, under gravity. The game's own sum for his speed can be fooled by a slow frame or by being put somewhere else; the time in the air cannot.
bool HudsonNav_ThatWasARealFall(int distanceFallen, int timeInTheAir)
{
	if (distanceFallen <= 0 || timeInTheAir <= 0)
	{
		return false;
	}

	double const seconds = (double)timeInTheAir / kHudsonNavOneWhole;
	double const furthestItCouldBe = 0.5 * kHudsonNavGravity * seconds * seconds * kHudsonNavFallCanBeOverBy;

	return distanceFallen <= furthestItCouldBe;
}

// Whether his box has caught on the lip of a stair, so that it counts as a wall to him although he is already standing on the next one (see the comment above).
bool HudsonNav_BoxIsCaughtOnALip(int normalY, int againstHisWay, int floorAhead)
{
	return abs(normalY) < kHudsonNavLipIsUpright && againstHisWay >= kHudsonNavLipFacesHim && abs(floorAhead) <= kHudsonNavLipIsWithin;
}

// Whether he is within a distance of a spot, counting height for a quarter, as the game's marines do.
bool HudsonNav_IsAtSpot(int dx, int dy, int dz, int within)
{
	double const x = dx;
	double const y = dy / 4.0;
	double const z = dz;

	return x * x + y * y + z * z <= (double)within * within;
}

// Makes a clean turn matrix, nine numbers row by row, from the way he is facing, so that the game's slowly drifting one does not stretch what the camera sees. False if he is not facing any way.
bool HudsonNav_UprightTurn(int facingX, int facingZ, int *turn)
{
	double const x = facingX;
	double const z = facingZ;
	double const length = sqrt(x * x + z * z);

	if (length <= 0.0)
	{
		return false;
	}

	// Rounded, not cut off, so that it doesn't always come out a little short
	int const forwardX = (int)floor(x * kHudsonNavOneWhole / length + 0.5);
	int const forwardZ = (int)floor(z * kHudsonNavOneWhole / length + 0.5);

	// His right, then down, then forward. y goes down in this game, so straight down never changes, and his right is straight ahead turned a quarter of the way round.
	turn[0] = forwardZ;
	turn[1] = 0;
	turn[2] = -forwardX;
	turn[3] = 0;
	turn[4] = kHudsonNavOneWhole;
	turn[5] = 0;
	turn[6] = forwardX;
	turn[7] = 0;
	turn[8] = forwardZ;

	return true;
}

// One whole number, moving *place on past it and the spaces after it. False if it isn't one, or is outside the world.
static bool ReadPlaceNumber(const char **place, const char *end, int *number)
{
	const char *here = *place;
	bool const negative = here < end && *here == '-';

	if (negative)
	{
		here++;
	}

	if (here >= end || *here < '0' || *here > '9')
	{
		return false;
	}

	int64_t value = 0;

	while (here < end && *here >= '0' && *here <= '9')
	{
		value = value * 10 + (*here - '0');

		// stops at once, so that any number of digits can't overflow
		if (value > kHudsonNavFurthestPlace)
		{
			return false;
		}

		here++;
	}

	if (here < end && *here != ' ')
	{
		return false;
	}

	while (here < end && *here == ' ')
	{
		here++;
	}

	*number = (int)(negative ? -value : value);
	*place = here;
	return true;
}

// Whether a name between two places of a text is one a route step may have: not empty, not too long, and only characters a name can have.
static bool NameIsGood(const char *name, const char *end)
{
	size_t const length = (size_t)(end - name);

	if (length == 0 || length > kHudsonNavLongestStepName)
	{
		return false;
	}

	for (const char *c = name; c < end; c++)
	{
		bool const fine = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == ' ' || *c == '-' || *c == '_' || *c == '.';

		if (!fine)
		{
			return false;
		}
	}

	return true;
}

// The words the result file says when he crossed the map.
const char *const kHudsonNavEndedCrossedTheMap = "he crossed the map";
// The words the result file says when he came to the end of the route and the level did not end.
const char *const kHudsonNavEndedLevelDidntEnd = "he came to the end of the route, and the level didn't end";
// The words the result file says when the level ended before he got to the end of the route.
const char *const kHudsonNavEndedLevelEndedEarly = "the level ended before he got there";
// The words the result file says when the route stopped at a step he cannot do.
const char *const kHudsonNavEndedRouteStoppedShort = "the route stopped before its end";
// The words the result file says when he fell further than a marine can survive.
const char *const kHudsonNavEndedFatalFall = "he fell further than a marine can survive";
// The words the result file says when the player died.
const char *const kHudsonNavEndedPlayerDied = "the player died";

// Which ending a walk has, given what happened. A death comes first, then whether the game says the level is over.
HudsonNavEnding HudsonNav_WhichEnding(bool fellTooFar, bool playerDied, bool levelComplete, bool onTheLastStep, bool cameToTheEnd, bool routeStoppedShort)
{
	if (fellTooFar)
	{
		return kHudsonNavEndingFatalFall;
	}

	if (playerDied)
	{
		return kHudsonNavEndingPlayerDied;
	}

	if (levelComplete)
	{
		return onTheLastStep ? kHudsonNavEndingCrossedTheMap : kHudsonNavEndingLevelEndedEarly;
	}

	if (cameToTheEnd)
	{
		return kHudsonNavEndingLevelDidntEnd;
	}

	if (routeStoppedShort)
	{
		return kHudsonNavEndingRouteStoppedShort;
	}

	return kHudsonNavEndingNothingSpecial;
}

// The result file's words for an ending, or nothing for the ending that has none.
const char *HudsonNav_EndingInWords(HudsonNavEnding ending)
{
	switch (ending)
	{
		case kHudsonNavEndingCrossedTheMap: return kHudsonNavEndedCrossedTheMap;
		case kHudsonNavEndingLevelDidntEnd: return kHudsonNavEndedLevelDidntEnd;
		case kHudsonNavEndingLevelEndedEarly: return kHudsonNavEndedLevelEndedEarly;
		case kHudsonNavEndingRouteStoppedShort: return kHudsonNavEndedRouteStoppedShort;
		case kHudsonNavEndingFatalFall: return kHudsonNavEndedFatalFall;
		case kHudsonNavEndingPlayerDied: return kHudsonNavEndedPlayerDied;
		default: return "";
	}
}

// Reads a whole route text into steps. Gives 0 when it is good and otherwise the words that say what is wrong. Nothing in the text is believed: a route with any line wrong is not used at all.
const char *HudsonNav_ReadRoute(const char *text, size_t size, std::vector<HudsonNavStep> *steps)
{
	steps->clear();

	if (size > kHudsonNavMostRouteBytes)
	{
		return kHudsonNavRouteTooLong;
	}

	const char *place = text;
	const char *const finish = text + size;

	while (place < finish)
	{
		const char *lineEnd = place;

		while (lineEnd < finish && *lineEnd != '\n')
		{
			lineEnd++;
		}

		const char *const nextLine = (lineEnd < finish) ? lineEnd + 1 : lineEnd;

		// A file written on Windows has this at the end of each line
		if (lineEnd > place && lineEnd[-1] == '\r')
		{
			lineEnd--;
		}

		if ((size_t)(lineEnd - place) > kHudsonNavLongestRouteLine)
		{
			return kHudsonNavRouteLineTooLong;
		}

		if (lineEnd == place || *place == '#')
		{
			place = nextLine;
			continue;
		}

		if (steps->size() >= kHudsonNavMostRouteSteps)
		{
			return kHudsonNavRouteTooManySteps;
		}

		const char *wordEnd = place;

		while (wordEnd < lineEnd && *wordEnd != ' ')
		{
			wordEnd++;
		}

		std::string const word(place, wordEnd);
		const char *rest = wordEnd;

		while (rest < lineEnd && *rest == ' ')
		{
			rest++;
		}

		HudsonNavStep step;

		step.x = step.y = step.z = 0;

		if (word == "other")
		{
			step.kind = kHudsonNavStepOther;
		}
		else if (word == "killtheplayer")
		{
			step.kind = kHudsonNavStepKillThePlayer;
		}
		else
		{
			if (word == "walk")
			{
				step.kind = kHudsonNavStepWalk;
			}
			else if (word == "press")
			{
				step.kind = kHudsonNavStepPress;
			}
			else if (word == "walkinto")
			{
				step.kind = kHudsonNavStepWalkInto;
			}
			else if (word == "putat")
			{
				step.kind = kHudsonNavStepPutAt;
			}
			else if (word == "walkoff")
			{
				step.kind = kHudsonNavStepWalkOff;
			}
			else
			{
				return kHudsonNavRouteUnknownWord;
			}

			if (!ReadPlaceNumber(&rest, lineEnd, &step.x) || !ReadPlaceNumber(&rest, lineEnd, &step.y) || !ReadPlaceNumber(&rest, lineEnd, &step.z))
			{
				return kHudsonNavRouteBadNumber;
			}
		}

		if (!NameIsGood(rest, lineEnd))
		{
			return kHudsonNavRouteBadName;
		}

		step.name.assign(rest, lineEnd);
		steps->push_back(step);

		place = nextLine;
	}

	return steps->empty() ? kHudsonNavRouteEmpty : 0;
}

// Says what kind of thing one ray of the lidar found, from whether it hit anything, whether that was a door, and which way what it hit faces.
HudsonNavRayKind HudsonNav_ReadRay(bool hitSomething, bool hitADoor, int normalY)
{
	if (!hitSomething)
	{
		return kHudsonNavRayOpen;
	}

	if (hitADoor)
	{
		return kHudsonNavRayDoor;
	}

	if (normalY <= -kHudsonNavFlatFloor)
	{
		return kHudsonNavRayFlatFloor;
	}

	if (normalY <= -kHudsonNavWalkable)
	{
		return kHudsonNavRaySlope;
	}

	if (normalY <= -kHudsonNavUpright)
	{
		return kHudsonNavRayTooSteep;
	}

	return (normalY < kHudsonNavUpright) ? kHudsonNavRayWall : kHudsonNavRayCeiling;
}

// The word for a kind of ray result, as the logs say it.
const char *HudsonNav_RayWord(HudsonNavRayKind kind)
{
	switch (kind)
	{
		case kHudsonNavRayOpen:      return "open";
		case kHudsonNavRayFlatFloor: return "flat";
		case kHudsonNavRaySlope:     return "slope";
		case kHudsonNavRayTooSteep:  return "too_steep";
		case kHudsonNavRayWall:      return "wall";
		case kHudsonNavRayCeiling:   return "ceiling";
		case kHudsonNavRayDoor:      return "door";
		default:                     return "?";
	}
}

// Turns a flat direction to his right by a number of eighths of a turn, any whole number.
void HudsonNav_TurnEighths(int x, int z, int eighths, int *turnedX, int *turnedZ)
{
	// How much of the old direction stays, and how much goes across, for each eighth of a turn
	static int const stays[8] = { kHudsonNavOneWhole, kOneEighthOfATurn, 0, -kOneEighthOfATurn, -kHudsonNavOneWhole, -kOneEighthOfATurn, 0, kOneEighthOfATurn };
	static int const across[8] = { 0, kOneEighthOfATurn, kHudsonNavOneWhole, kOneEighthOfATurn, 0, -kOneEighthOfATurn, -kHudsonNavOneWhole, -kOneEighthOfATurn };

	// What's left over after dividing by 8, made to come out from 0 to 7 for a number below zero as well
	int const which = ((eighths % 8) + 8) % 8;

	*turnedX = (int)(((int64_t)x * stays[which] + (int64_t)z * across[which]) / kHudsonNavOneWhole);
	*turnedZ = (int)(((int64_t)z * stays[which] - (int64_t)x * across[which]) / kHudsonNavOneWhole);
}

// The place to try number n when looking for somewhere to stand, going outward from the middle: across x and across z.
void HudsonNav_SpiralPlace(int number, int *acrossX, int *acrossZ)
{
	static int const wayX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
	static int const wayZ[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };

	if (number <= 0)
	{
		*acrossX = 0;
		*acrossZ = 0;
		return;
	}

	int const ring = (number - 1) / 8 + 1;
	int const way = (number - 1) % 8;

	*acrossX = wayX[way] * ring * kHudsonNavSpiralStep;
	*acrossZ = wayZ[way] * ring * kHudsonNavSpiralStep;
}
