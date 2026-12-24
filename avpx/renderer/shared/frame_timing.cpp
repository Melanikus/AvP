// How long each part of a frame takes, on the graphics card and on the processor. Written 2026-11-04 by Melanikus for the AvP port.
//
// WHY THIS IS HERE
//
// To speed up a frame, you have to know where it goes, and guessing keeps being wrong. Asking the card how long something took used to mean
// waiting for it to finish, which itself made the game stutter. Nothing here ever waits.
//
// THE CARD
//
// The card works through its list of jobs some time after the game hands them over, so a clock on the processor can't time them. Instead the game
// puts a "note the time" job between other jobs: that's a mark. Once every few seconds a frame is given a mark between each of its parts. The times
// come back a frame or two later, and each new frame asks whether they've arrived, without stopping if they haven't. Taking one time from the next
// says how long the part between them took. Without Direct3D 9 the renderer puts the marks in the card's list and reads them back (CardClock_* in
// frame_timing.h; OpenGL's are in render_gl.cpp), at the same places and with the same rule: nothing waits. (Added 2026-12-15 for the AvP port.)
//
// THE PROCESSOR
//
// Every frame adds up its time in a few places, using the processor's own clock, which takes almost no time to read. Every few seconds the averages
// go to the log.
//
// THE STALL LIST
//
// An average can't show a frame that stuck. So every frame is timed from end to end, and one that took too long goes in a short list in memory: what
// each part took, and what else was going on, such as textures or effects used for the first time. The list goes to the log later, so writing it
// can't cause what it's measuring. A frame's time runs from when the last frame was shown to when this one is, so a frame includes its own wait.

#include "frame_timing.h"

#include "os_header.h"
#include <stdio.h>
#include <string.h>
#include <string>

#include "logstring.h"
#include "platform_time.h"
#include "render_tripwire.h"   // Headless: a run with no screen times no card (added 2026-12-03 for the AvP port)

static const int kFramesBetweenReports = 300;

// A frame's fixed parts, plus five for each pass of up to about 60. Past this, the last mark takes everything that's left.
static const int kMostMarks = kFrameTimingMostMarks;

// How long to go on asking before giving up on an answer. It would only come to this if the device had a problem.
static const int kMostFramesToWait = 60;

#ifdef USE_D3D9   // the card's own timing queries are Direct3D's; a system with no card times no card (Modified 2026-12-15 for the AvP port: was not there)
static IDirect3DQuery9 *marks[kMostMarks];
static IDirect3DQuery9 *clockChanged = 0;      // says whether the card's clock changed speed, which would spoil the times
static IDirect3DQuery9 *clockSpeed = 0;
#else
static bool cardClockMade = false;             // the renderer has made its places for the marks (CardClock_Make). Added 2026-12-15 for the AvP port
#endif
static FrameStage markStage[kMostMarks];
static UINT64 markTime[kMostMarks];
static int marksUsed = 0;
static int marksRead = 0;
static bool timingThisFrame = false;
static bool waitingForAnswers = false;
static int framesWaited = 0;
static int framesUntilTimed = kFramesBetweenReports / 2;
static int cornersSent = 0;
static int cornersKept = 0;
static int marksRefused = 0;         // the frame being timed: marks that found no place (FrameTiming_MarkPlaceFree), and so are not in its times
static int curtainDraws = 0, curtainTriangles = 0;   // the frame being timed: the stream's curtains drawn (FrameTiming_CountCurtainDraw)
static int weatherPassesDrawn = 0;   // the card's passes drawn in the frame being timed (FrameTiming_CountWeatherPassDrawn)

// THE NAMES OF THE STAGES, as the log says them, in the order of the enums (frame_timing.h). A stage added to an enum with no name here is found by the test that walks both lists
static char const *const frameStageNames[] =
{
	"scene", "surface pictures", "light total", "prisms sent", "prisms kept", "clearing the stencil", "shading", "softening", "dimming", "adding lights", "AvPx water", "after",
	"the card's step outside its passes", "flood and snow", "height fog", "rain", "drips", "the card's check view",
	"pairs", "flux", "fall", "lips", "shed", "doors", "read", "flow", "waves", "trail", "seed"
};

static char const *const processorStageNames[] =
{
	"shapes", "locks", "drawing", "shadow pass", "present", "saving the card's settings", "starting the scene", "game", "messages", "views", "display", "menus", "finishing", "lamp beams", "log",
	"build-up step", "the card's step", "flood and snow", "height fog", "rain", "drips", "the card's check view",
	"the whole level start", "alien ways", "roof maps", "build-up maps", "sky volumes", "snow cut", "flood and snow on the card", "rain on the card", "water", "alien ways in a frame"
};

char const *FrameTiming_StageName(int stage)
{
	return (stage >= 0 && stage < (int)(sizeof(frameStageNames) / sizeof(frameStageNames[0]))) ? frameStageNames[stage] : 0;
}

char const *FrameTiming_ProcessorStageName(int stage)
{
	return (stage >= 0 && stage < (int)(sizeof(processorStageNames) / sizeof(processorStageNames[0]))) ? processorStageNames[stage] : 0;
}

void FrameTiming_CountCurtainDraw(int triangles)
{
	if (timingThisFrame && triangles > 0)
	{
		curtainDraws++;
		curtainTriangles += triangles;
	}
}

void FrameTiming_CountWeatherPassDrawn()
{
	weatherPassesDrawn += timingThisFrame ? 1 : 0;
}

// A frame slower than this is about two frames of 60 a second, so it goes in the stall list.
static const float kStallMilliseconds = 33.0f;
static float stallMilliseconds = kStallMilliseconds;   // FrameTiming_SetStallMilliseconds: the level editor asks for more

static const int kMostStalls = 64;
static const int kFirstUseTextLength = 48;
static const int kEffectsTextLength = 400;   // the effects first used in a frame, by name (the list was cut at 48 letters, and said nothing of how many)

struct StallEntry
{
	int frame;
	float milliseconds;
	float stage[kNumProcessorStages];
	char room[16];
	int placesChanged;
	int keptGroupsMade;
	int polygonsCollected;
	int texturesNew;
	uint32_t textureBytesNew;
	char firstNewTexture[kFirstUseTextLength];
	char effectsNew[kEffectsTextLength];
	int effectsNewCount;
	bool deviceReset;
};

static StallEntry stalls[kMostStalls];
static int stallsHeld = 0;
static int stallsLost = 0;

static StallEntry thisFrame;
static int64_t processorThisFrame[kNumProcessorStages];
static int framesShown = 0;
static int64_t lastFrameShown = 0;

// one bit for each texture
static const uint32_t kTexturesKept = 65536;
static uint8_t textureSeen[kTexturesKept / 8];

static const uint32_t kEffectsKept = 256;
static bool effectSeen[kEffectsKept];

static int64_t processorTotal[kNumProcessorStages];
static int64_t mainVerticesTotal = 0;

// Only frames with a beam count, so a game with no lamps says nothing about them
static int lampBeamFrames = 0;
static int64_t lampBeamsTotal = 0;
static int64_t lampBeamWallsTotal = 0;
static int lampBeamMostWalls = 0;
static int64_t lampBeamWallsLeftOutTotal = 0;
static int64_t drawsTotal = 0;
static int texturesFirstUsedTotal = 0;
static int64_t textureBytesFirstUsedTotal = 0;
static int effectsFirstUsedTotal = 0;
static int framesCounted = 0;
static int64_t lastReportClock = 0;

static int64_t ClockNow()
{
	return Platform_Ticks();   // (Modified 2026-12-15 for the AvP port: was the performance counter, which this is
}

static double ClockMilliseconds(int64_t ticks)
{
	return (double)ticks * 1000.0 / (double)Platform_TicksPerSecond();
}

ProcessorStageClock::ProcessorStageClock(ProcessorStage stageToCount)
{
	stage = stageToCount;
	started = ClockNow();
}

ProcessorStageClock::~ProcessorStageClock()
{
	int64_t const taken = ClockNow() - started;

	processorTotal[stage] += taken;
	processorThisFrame[stage] += taken;
}

void FrameTiming_SetRoom(const char *room)
{
	_snprintf(thisFrame.room, sizeof(thisFrame.room) - 1, "%s", room);
	thisFrame.room[sizeof(thisFrame.room) - 1] = 0;
}

void FrameTiming_SetPolygonsCollected(int polygons)
{
	thisFrame.polygonsCollected = polygons;
}

void FrameTiming_SetFrameNumber(int frame)
{
	thisFrame.frame = frame;
}

// This frame's number as the log gives it: the shadow pass's, or on a frame with no shadow pass, the one FrameTiming_FrameShown will give it (the
// frames shown, this one counted). Added 2026-12-05 for the AvP port, so the look under the water's log can say which frame it means
int FrameTiming_FrameNumber()
{
	return thisFrame.frame != 0 ? thisFrame.frame : framesShown + 1;
}

void FrameTiming_CountPlacesChanged(int places)
{
	thisFrame.placesChanged += places;
}

void FrameTiming_CountKeptGroupsMade()
{
	thisFrame.keptGroupsMade++;
}

bool FrameTiming_TextureIsNew(uint32_t texture)
{
	if (texture >= kTexturesKept)
	{
		return false;
	}

	uint8_t const bit = (uint8_t)(1 << (texture & 7));

	if (textureSeen[texture >> 3] & bit)
	{
		return false;
	}

	textureSeen[texture >> 3] |= bit;
	return true;
}

void FrameTiming_NoteNewTexture(const char *name, uint32_t bytes)
{
	if (thisFrame.texturesNew == 0)
	{
		_snprintf(thisFrame.firstNewTexture, kFirstUseTextLength - 1, "%s", name);
		thisFrame.firstNewTexture[kFirstUseTextLength - 1] = 0;
	}

	thisFrame.texturesNew++;
	thisFrame.textureBytesNew += bytes;
	texturesFirstUsedTotal++;
	textureBytesFirstUsedTotal += bytes;
}

void FrameTiming_NoteEffectUsed(uint32_t effect, const char *name)
{
	if (effect >= kEffectsKept || effectSeen[effect])
	{
		return;
	}

	effectSeen[effect] = true;
	effectsFirstUsedTotal++;

	thisFrame.effectsNewCount++;

	size_t const used = strlen(thisFrame.effectsNew);

	if (used + 2 < (size_t)kEffectsTextLength)
	{
		_snprintf(thisFrame.effectsNew + used, kEffectsTextLength - 1 - used, "%s ", name);
		thisFrame.effectsNew[kEffectsTextLength - 1] = 0;
	}
}

void FrameTiming_Release()
{
#ifdef USE_D3D9
	for (int i = 0; i < kMostMarks; i++)
	{
		if (marks[i])
		{
			marks[i]->Release();
			marks[i] = 0;
		}
	}

	if (clockChanged)
	{
		clockChanged->Release();
		clockChanged = 0;
	}

	if (clockSpeed)
	{
		clockSpeed->Release();
		clockSpeed = 0;
	}
#else
	CardClock_Release();   // the renderer's places for the marks (added 2026-12-15 for the AvP port)
	cardClockMade = false;
#endif

	timingThisFrame = false;
	waitingForAnswers = false;
	thisFrame.deviceReset = true;
}

#ifdef USE_D3D9
// These are made the first time they're needed, and again after a device reset. If the card can't do it, nothing is timed.
static bool MakeQueries(LPDIRECT3DDEVICE9 device)
{
	// A run with no screen (-renderheadless) has no card to time: nothing is timed, as for a card that can't. Added 2026-12-03 for the
	// AvP port.
	if (Headless)
	{
		return false;
	}

	if (clockChanged)
	{
		return true;
	}

	if (FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMPDISJOINT, &clockChanged)) || FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMPFREQ, &clockSpeed)))
	{
		FrameTiming_Release();
		return false;
	}

	for (int i = 0; i < kMostMarks; i++)
	{
		if (FAILED(device->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &marks[i])))
		{
			FrameTiming_Release();
			return false;
		}
	}

	return true;
}

#endif   // USE_D3D9

// The card's times of the frame that was timed, to the log, one line. Every renderer's (Modified 2026-12-15 for the AvP port: was Direct3D 9's
// alone): Direct3D 9's clock counts at its own speed, which it says; OpenGL's counts nanoseconds.
static void ReportCardTimes(UINT64 ticksPerSecond)
{
	double stageTotal[kNumFrameStages] = { 0.0 };
	double allOfIt = 0.0;

	for (int i = 1; i < marksUsed; i++)
	{
		double const milliseconds = (double)(markTime[i] - markTime[i - 1]) * 1000.0 / (double)ticksPerSecond;

		stageTotal[markStage[i]] += milliseconds;
		allOfIt += milliseconds;
	}

	char line[512];
	_snprintf(line, sizeof(line) - 1,
		"card: %.1f ms: scene %.1f, surface pictures %.1f, light total %.1f, prisms sent %.1f for %d corners, prisms kept %.1f for %d corners, clearing the stencil %.1f, shading %.1f, softening %.1f, dimming %.1f, adding lights %.1f, after %.1f, AvPx water %.0f us",
		allOfIt, stageTotal[kStageScene], stageTotal[kStageSurfacePictures], stageTotal[kStageLightTotal], stageTotal[kStagePrismsSent], cornersSent,
		stageTotal[kStagePrismsKept], cornersKept, stageTotal[kStageClearing], stageTotal[kStageShading], stageTotal[kStageSoftening], stageTotal[kStageDimming],
		stageTotal[kStageAddingLights], stageTotal[kStageAfter], stageTotal[kStageWater] * 1000.0);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	// AVPX'S WEATHER ON THE CARD, in microseconds (the line above is in milliseconds with one decimal, which hides a pass of 300): the six calls, then the passes inside the card's step, and
	// how many passes were drawn in the frame
	std::string weather = "card, AvPx weather in the frame timed, us: ";
	std::string passes = "card, AvPx weather's passes in the frame timed, us: ";
	double weatherAll = 0.0, passesAll = 0.0;

	for (int stage = kStageWeatherStep; stage < kNumFrameStages; stage++)
	{
		bool const isPass = stage >= kStagePassPairs;
		std::string &into = isPass ? passes : weather;
		double const us = stageTotal[stage] * 1000.0;
		char number[64];

		_snprintf(number, sizeof(number) - 1, "%s%s %.0f", into.back() == ' ' ? "" : ", ", FrameTiming_StageName(stage), us);
		number[sizeof(number) - 1] = 0;
		into += number;
		(isPass ? passesAll : weatherAll) += us;
	}

	{
		// the places the frame's marks had (the card's step's own is what lies outside its passes: the passes took their own time out of it, so the two lines are added once, not twice). A frame
		// that refused a mark has times that sit under the wrong stage: its lines say so, and it is not used for a number
		char tail[320];   // room for the longest of the numbers and for the refused text, which must never be cut
		char refused[120];

		if (marksRefused > 0)
		{
			_snprintf(refused, sizeof(refused) - 1, "; %d MARKS REFUSED: THIS FRAME IS NOT TO BE USED FOR A NUMBER", marksRefused);
			refused[sizeof(refused) - 1] = 0;
		}
		else
		{
			refused[0] = 0;
		}

		_snprintf(tail, sizeof(tail) - 1, "; the calls %.0f; curtains drawn %d times, %d triangles; marks %d of %d%s", weatherAll, curtainDraws, curtainTriangles, marksUsed, kMostMarks, refused);
		tail[sizeof(tail) - 1] = 0;
		weather += tail;
		_snprintf(tail, sizeof(tail) - 1, "; the passes %.0f, %d passes drawn; marks %d of %d%s", passesAll, weatherPassesDrawn, marksUsed, kMostMarks, refused);
		tail[sizeof(tail) - 1] = 0;
		passes += tail;
	}

	LogString(weather);
	LogString(passes);
}

#ifdef USE_D3D9
// Reads whatever has arrived, and comes back to the rest on the next frame. Passing no flag to GetData is what stops it making the card hurry.
static void CheckForAnswers()
{
	while (marksRead < marksUsed)
	{
		HRESULT const answer = marks[marksRead]->GetData(&markTime[marksRead], sizeof(UINT64), 0);

		if (answer != S_OK)
		{
			if (FAILED(answer) || ++framesWaited > kMostFramesToWait)
			{
				waitingForAnswers = false;
			}

			return;
		}

		marksRead++;
	}

	BOOL changed = TRUE;
	UINT64 ticksPerSecond = 0;

	if (clockChanged->GetData(&changed, sizeof(changed), 0) != S_OK || clockSpeed->GetData(&ticksPerSecond, sizeof(ticksPerSecond), 0) != S_OK)
	{
		if (++framesWaited > kMostFramesToWait)
		{
			waitingForAnswers = false;
		}

		return;
	}

	waitingForAnswers = false;

	if (changed || !ticksPerSecond)
	{
		LogString("card: the card's clock changed speed during this frame, so its times can't be trusted");
		return;
	}

	ReportCardTimes(ticksPerSecond);
}

void FrameTiming_StartFrame(LPDIRECT3DDEVICE9 device)
{
	if (waitingForAnswers)
	{
		CheckForAnswers();
	}

	if (--framesUntilTimed > 0 || waitingForAnswers || timingThisFrame)
	{
		return;
	}

	framesUntilTimed = kFramesBetweenReports;

	if (!MakeQueries(device))
	{
		return;
	}

	marksUsed = 0;
	cornersSent = 0;
	cornersKept = 0;
	weatherPassesDrawn = 0;
	curtainDraws = 0;
	curtainTriangles = 0;
	marksRefused = 0;
	timingThisFrame = true;

	clockChanged->Issue(D3DISSUE_BEGIN);
	marks[marksUsed++]->Issue(D3DISSUE_END);
}

void FrameTiming_Mark(FrameStage stage)
{
	if (!timingThisFrame)
	{
		return;
	}

	// one place is always left for the end of the frame, and none is ever taken past the last: since 2026-12-05 a frame has a second kStageAfter mark,
	// before AvPx's water, and two of them could otherwise both take the last place, the second past the end of marks
	if (!FrameTiming_MarkPlaceFree(marksUsed, stage))
	{
		marksRefused++;
		return;
	}

	markStage[marksUsed] = stage;
	marks[marksUsed++]->Issue(D3DISSUE_END);
}
#else
// ANY OTHER RENDERER (Modified 2026-12-15 for the AvP port: was nothing, so a frame drawn with OpenGL was never timed on the card). The same marks
// at the same places as Direct3D 9's above. Each is a job the renderer puts in the card's list (CardClock_Mark), and each time is read back only
// once the card says it is there (CardClock_Read), so nothing waits. The times are in nanoseconds. OpenGL has no answer to "did the card's clock
// change speed during the frame", as Direct3D 9 has (its time is meant to be real time whatever the card's speed), so none is asked.

// The places are made the first time they're needed, and again after FrameTiming_Release. A run with no screen has no card to time, as above.
static bool MakeCardClock()
{
	if (Headless)
	{
		return false;
	}

	if (!cardClockMade)
	{
		cardClockMade = CardClock_Make(kMostMarks);
	}

	return cardClockMade;
}

// Reads whatever has arrived, and comes back to the rest on the next frame
static void CheckForAnswers()
{
	while (marksRead < marksUsed)
	{
		uint64_t nanoseconds = 0;
		int const answer = CardClock_Read(marksRead, &nanoseconds);

		if (answer != 1)
		{
			if (answer < 0 || ++framesWaited > kMostFramesToWait)
			{
				waitingForAnswers = false;
			}

			return;
		}

		markTime[marksRead++] = nanoseconds;
	}

	waitingForAnswers = false;

	// A time earlier than the one before it would make its step a huge number (the times are unsigned): each such step counts as 0 instead, and
	// the log says how many there were. OpenGL's times are meant never to run backwards, so any here is the card's or the driver's own.
	int stepsBackwards = 0;

	for (int i = 1; i < marksUsed; i++)
	{
		if (markTime[i] < markTime[i - 1])
		{
			markTime[i] = markTime[i - 1];
			stepsBackwards++;
		}
	}

	ReportCardTimes(1000000000);   // nanoseconds in a second

	if (stepsBackwards > 0)
	{
		char line[160];
		snprintf(line, sizeof(line), "card: %d of that frame's times came back earlier than the time before them, and each of those steps was counted as 0 ms", stepsBackwards);
		LogString(line);
	}
}

void FrameTiming_StartFrame(LPDIRECT3DDEVICE9)
{
	if (waitingForAnswers)
	{
		CheckForAnswers();
	}

	if (--framesUntilTimed > 0 || waitingForAnswers || timingThisFrame)
	{
		return;
	}

	framesUntilTimed = kFramesBetweenReports;

	if (!MakeCardClock())
	{
		return;
	}

	marksUsed = 0;
	cornersSent = 0;
	cornersKept = 0;
	weatherPassesDrawn = 0;
	curtainDraws = 0;
	curtainTriangles = 0;
	marksRefused = 0;
	timingThisFrame = true;

	CardClock_Mark(marksUsed++);
}

void FrameTiming_Mark(FrameStage stage)
{
	if (!timingThisFrame)
	{
		return;
	}

	// one place is always left for the end of the frame, and none is ever taken past the last (as Direct3D 9's above says why)
	if (!FrameTiming_MarkPlaceFree(marksUsed, stage))
	{
		marksRefused++;
		return;
	}

	markStage[marksUsed] = stage;
	CardClock_Mark(marksUsed++);
}
#endif

void FrameTiming_CountPrismCorners(int sent, int kept)
{
	if (timingThisFrame)
	{
		cornersSent += sent;
		cornersKept += kept;
	}
}

void FrameTiming_CountMainVertices(int vertices)
{
	mainVerticesTotal += vertices;
}

void FrameTiming_CountDraw()
{
	drawsTotal++;
}

void FrameTiming_CountLampBeams(int beams, int wallsKept, int wallsLeftOut)
{
	lampBeamFrames++;
	lampBeamsTotal += beams;
	lampBeamWallsTotal += wallsKept;
	lampBeamMostWalls = wallsKept > lampBeamMostWalls ? wallsKept : lampBeamMostWalls;
	lampBeamWallsLeftOutTotal += wallsLeftOut;
}

// What the clocks that don't overlap add up to. Anything left of a frame is in none of them.
static double ClockedPartsOf(double const *stage)
{
	return stage[kProcessorMessages] + stage[kProcessorGame] + stage[kProcessorViews] + stage[kProcessorHud] + stage[kProcessorMenus] + stage[kProcessorLocks]
		+ stage[kProcessorDrawing] + stage[kProcessorBeginScene] + stage[kProcessorEndScene] + stage[kProcessorPresent];
}

void FrameTiming_WriteStalls()
{
	for (int i = 0; i < stallsHeld; i++)
	{
		StallEntry const &stall = stalls[i];
		char line[1400];

		double stages[kNumProcessorStages];

		for (int stage = 0; stage < kNumProcessorStages; stage++)
		{
			stages[stage] = stall.stage[stage];
		}

		double const left = stall.milliseconds - ClockedPartsOf(stages);

		_snprintf(line, sizeof(line) - 1,
			"stall: frame %d took %.1f ms%s: messages %.1f, game %.1f, views %.1f of which shapes %.1f, display %.1f, menus %.1f, locks %.1f, drawing %.1f of which shadow pass %.1f, finishing %.1f, present %.1f, starting the scene %.1f, log %.1f, in no clock %.1f; room %s; %d places changed, %d kept groups made, %d polygons collected, %d textures first used (%u KB, first %s), first use of %d effects: %s",
			stall.frame, stall.milliseconds, stall.deviceReset ? " with a device reset" : "", stall.stage[kProcessorMessages], stall.stage[kProcessorGame], stall.stage[kProcessorViews], stall.stage[kProcessorShapes],
			stall.stage[kProcessorHud], stall.stage[kProcessorMenus], stall.stage[kProcessorLocks], stall.stage[kProcessorDrawing], stall.stage[kProcessorShadowPass], stall.stage[kProcessorEndScene],
			stall.stage[kProcessorPresent], stall.stage[kProcessorBeginScene], stall.stage[kProcessorLog], (left > 0.0) ? left : 0.0, stall.room,
			stall.placesChanged, stall.keptGroupsMade, stall.polygonsCollected, stall.texturesNew, stall.textureBytesNew / 1024, stall.firstNewTexture, stall.effectsNewCount, stall.effectsNew);
		line[sizeof(line) - 1] = 0;
		LogString(line);

		// what of that frame was AvPx's weather, on the processor, in the same milliseconds: a second line, only when it had any, so a stall with no weather in it is one line as before
		double weatherMs = 0.0;
		std::string weather;

		for (int stage = kFirstWeatherProcessorStage; stage < kFirstMakingProcessorStage; stage++)
		{
			char part[96];

			_snprintf(part, sizeof(part) - 1, "%s%s %.1f", weather.empty() ? "" : ", ", FrameTiming_ProcessorStageName(stage), stall.stage[stage]);
			part[sizeof(part) - 1] = 0;
			weather += part;
			weatherMs += stall.stage[stage];
		}

		if (weatherMs > 0.0)
		{
			_snprintf(line, sizeof(line) - 1, "stall: AvPx weather in frame %d, ms: %s (the calls are part of the drawing, the build-up's step part of the game)", stall.frame, weather.c_str());
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}

		// THE LEVEL'S MAKING in that frame, when it had any: each piece's milliseconds (they run before the first frame, outside every other clock, so the stall that follows them holds their time), the sum of
		// the pieces, the whole of StartGame, and what of the frame is still in no clock after the clocks above AND the whole level start. The alien ways' frame is a clock of every frame: it is said
		// when it had time, and is not taken off (it may lie in the game's clock already)
		double piecesMs = 0.0;
		std::string making;

		for (int stage = kFirstMakingProcessorStage; stage < kNumProcessorStages; stage++)
		{
			if (stall.stage[stage] <= 0.0f)
			{
				continue;
			}

			char part[96];

			_snprintf(part, sizeof(part) - 1, "%s%s %.1f", making.empty() ? "" : ", ", FrameTiming_ProcessorStageName(stage), stall.stage[stage]);
			part[sizeof(part) - 1] = 0;
			making += part;
			piecesMs += (stage != kProcessorMakeAll && stage != kProcessorAlienWaysFrame) ? stall.stage[stage] : 0.0;
		}

		if (!making.empty())
		{
			double const stillLeft = stall.milliseconds - ClockedPartsOf(stages) - stall.stage[kProcessorMakeAll];

			_snprintf(line, sizeof(line) - 1, "stall: the level's making in frame %d, ms: %s; the pieces add up to %.1f; the frame's %.1f ms, less the clocks above and the whole level start, leave %.1f in no clock", stall.frame, making.c_str(), piecesMs,
				stall.milliseconds, (stillLeft > 0.0) ? stillLeft : 0.0);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}

	if (stallsLost)
	{
		char line[100];

		_snprintf(line, sizeof(line) - 1, "stall: and %d more that the list had no room for", stallsLost);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	stallsHeld = 0;
	stallsLost = 0;
}

static void ReportProcessorTimes()
{
	int64_t const now = ClockNow();

	if (lastReportClock)
	{
		double const frames = (double)framesCounted;
		double stages[kNumProcessorStages];

		for (int stage = 0; stage < kNumProcessorStages; stage++)
		{
			stages[stage] = ClockMilliseconds(processorTotal[stage]) / frames;
		}

		double const whole = ClockMilliseconds(now - lastReportClock) / frames;
		double const left = whole - ClockedPartsOf(stages);
		char line[800];

		_snprintf(line, sizeof(line) - 1,
			"processor: ms a frame over %d frames: whole frame %.1f, messages %.1f, game %.1f, views %.1f of which shapes %.1f, display %.1f, menus %.1f, locks %.2f, drawing %.1f of which shadow pass %.1f and saving the card's settings %.2f, finishing %.1f, present %.1f, starting the scene %.1f, in no clock %.1f; %.0f vertices a frame, and %.0f indexed draws of the lists, counting the scene and the surface pictures, with no shadow draws in that; %d textures first used (%d KB), %d effects first used",
			framesCounted, whole, stages[kProcessorMessages], stages[kProcessorGame], stages[kProcessorViews], stages[kProcessorShapes], stages[kProcessorHud], stages[kProcessorMenus], stages[kProcessorLocks],
			stages[kProcessorDrawing], stages[kProcessorShadowPass], stages[kProcessorStateBlock], stages[kProcessorEndScene], stages[kProcessorPresent], stages[kProcessorBeginScene], (left > 0.0) ? left : 0.0,
			(double)mainVerticesTotal / frames, (double)drawsTotal / frames, texturesFirstUsedTotal, (int)(textureBytesFirstUsedTotal / 1024), effectsFirstUsedTotal);
		line[sizeof(line) - 1] = 0;
		LogString(line);

		// AvPx's weather on the processor, in microseconds a frame (the line above is in milliseconds with one decimal): the build-up's step in the game, and the six calls, each part of the drawing
		{
			std::string weather = "processor, AvPx weather: us a frame over " + std::to_string(framesCounted) + " frames: ";

			for (int stage = kFirstWeatherProcessorStage; stage < kFirstMakingProcessorStage; stage++)
			{
				char part[96];

				_snprintf(part, sizeof(part) - 1, "%s%s %.0f", stage == kProcessorBuildUpStep ? "" : ", ", FrameTiming_ProcessorStageName(stage), stages[stage] * 1000.0);
				part[sizeof(part) - 1] = 0;
				weather += part;
			}

			LogString(weather);
		}

		int writes = 0, linesLost = 0;
		float slowest = 0.0f;
		LogTakeWriteTimes(&writes, &slowest, &linesLost);

		_snprintf(line, sizeof(line) - 1, "log: %d writes to the disk, the slowest %.1f ms, and only an error is written on the game's thread; %d lines lost", writes, slowest, linesLost);
		line[sizeof(line) - 1] = 0;
		LogString(line);

		if (lampBeamFrames > 0)
		{
			double const beamFrames = (double)lampBeamFrames;

			_snprintf(line, sizeof(line) - 1, "lamp beams: %d frames had any: %.1f beams a frame, %.0f walls kept a frame, the most %d, %.0f left out a frame, %.2f ms a frame on the processor",
				lampBeamFrames, (double)lampBeamsTotal / beamFrames, (double)lampBeamWallsTotal / beamFrames, lampBeamMostWalls, (double)lampBeamWallsLeftOutTotal / beamFrames, ClockMilliseconds(processorTotal[kProcessorLampBeams]) / beamFrames);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}

	lastReportClock = now;
	memset(processorTotal, 0, sizeof(processorTotal));
	mainVerticesTotal = 0;
	lampBeamFrames = 0;
	lampBeamsTotal = 0;
	lampBeamWallsTotal = 0;
	lampBeamMostWalls = 0;
	lampBeamWallsLeftOutTotal = 0;
	drawsTotal = 0;
	texturesFirstUsedTotal = 0;
	textureBytesFirstUsedTotal = 0;
	effectsFirstUsedTotal = 0;
	framesCounted = 0;
}

void FrameTiming_EndFrame()
{
	if (timingThisFrame)
	{
#ifdef USE_D3D9
		clockSpeed->Issue(D3DISSUE_END);
		clockChanged->Issue(D3DISSUE_END);
#endif
		timingThisFrame = false;
		waitingForAnswers = true;
		marksRead = 0;
		framesWaited = 0;
	}
}

// Added 2026-12-14 for the AvP port (the level editor, whose frames are often slower than the game's without anything being wrong: at the
// game's 33 ms nearly every one of them was a "stall", and those lines were most of its log). A bound that is not a number, or under the
// game's own, is the game's own: the list is never made to take more.
void FrameTiming_SetStallMilliseconds(float milliseconds)
{
	stallMilliseconds = (milliseconds > kStallMilliseconds) ? milliseconds : kStallMilliseconds;
}

void FrameTiming_FrameShown()
{
	int64_t const now = ClockNow();

	framesShown++;

	if (lastFrameShown)
	{
		float const milliseconds = (float)ClockMilliseconds(now - lastFrameShown);

		if (milliseconds >= stallMilliseconds)
		{
			if (stallsHeld == kMostStalls)
			{
				stallsLost++;
			}
			else
			{
				// a frame with no shadow pass to number it, such as a film
				if (!thisFrame.frame)
				{
					thisFrame.frame = framesShown;
				}

				thisFrame.milliseconds = milliseconds;

				for (int i = 0; i < kNumProcessorStages; i++)
				{
					thisFrame.stage[i] = (float)ClockMilliseconds(processorThisFrame[i]);
				}

				stalls[stallsHeld++] = thisFrame;
			}
		}
	}

	memset(&thisFrame, 0, sizeof(thisFrame));
	memset(processorThisFrame, 0, sizeof(processorThisFrame));

	if (++framesCounted >= kFramesBetweenReports)
	{
		ReportProcessorTimes();
		FrameTiming_WriteStalls();
	}

	// taken after the report, so that the next frame's time starts from here
	lastFrameShown = ClockNow();
}
