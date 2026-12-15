// The sky and the water's look, for the renderer that draws nothing (USE_NULL_RENDERER). Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. sun_light.cpp, static_scene.cpp and underwater_view.cpp draw the sun, the sky, the walls from the fixed buffer and the look under the
// water, and so they talk to Direct3D 9 and are not built here. The game's own code, though, sets them while a level loads (projload.cpp), asks them
// what they hold, and puts them back at the next level. This file is those calls and nothing of the drawing: each answers what it answers in a
// Windows run with -renderheadless (render_tripwire.h), where the same files run but nothing they draw reaches a card.
//
// WHAT IS KEPT. Every setting a level puts on and reads back: the sun's day and show, the air, the lattice, the dots, the share of the sky left, the
// pulsar and the black hole, the star system. They start where sun_light.cpp's own start, and are held to the same limits (SunSums). The sun itself
// (SunLight_Now, SunLight_Set) is render_null.cpp's.
//
// WHAT IS NOT. A running day moves the sun by the machine's clock, and a star system's bodies move by it, to be drawn. Nothing is drawn here and the
// game's own run never reads a clock, so the sun stands where the level put it and no body moves; the way to the system's middle is never found.
// The share of the sky an eclipse takes is never worked out (it is worked out where the sky is drawn), so it is none.

#include "3dc.h"
#include "star_system.h"
#include "sun_light.h"
#include "logstring.h"
#include "ship_record.h"
#include "avpx_data.h"
#include "gamedef.h"
#include "view_switches.h"   // SwitchWords_Trim, SwitchWords_Are: the words of a console command

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

extern void NewOnScreenMessage(char *messagePtr);   // hud.cpp

// ---- THE SUN AND THE SKY (sun_light.h) ----

namespace
{
	// sun_light.cpp's own starting values, one for one
	float daySeconds = 0.0f;
	int dayLatitude = 32;
	double dayStartMinutes = 0.0;
	unsigned long long dayStartedAt = 0;
	bool dayHeld = false;
	bool showRuns = false;
	int showArc = -1;
	int airNow = 0;
	float latticeThick = -1.0f;
	bool latticeMirror = false;
	int dotsNow = -1;
	float skyLeft = 1.0f;
	bool holeAsked = false;
	bool holeByRecord = false;
	int pulsarTurns = 0;
	int jetsLook = 1;
	int banksLook = 1;
	bool labelShown = false;

	// the star system on, and whether the sun of it is a pulsar
	bool systemOn = false;
	StarSystem::System systemNow;
	int systemSun = -1;
	bool pulsarIsSun = false;

	// the sky the last level chose, kept to be given back (sun_light.h, THE SKY A LEVEL CHOSE)
	SunSums::SkyKeeper skyKeeper;

	// The home ship of a system: the level's own ship that its parent body is in, or none. As sun_light.cpp finds it.
	int HomeShipIn(const StarSystem::System &system)
	{
		std::vector<ShipRecord::Ship> const &ships = AvPxData_Ships();
		int const home = ShipRecord::HomeIndex(ships);

		return (home >= 0 && ships[(size_t)home].parent >= 0 && ships[(size_t)home].parent < system.count && system.bodies[ships[(size_t)home].parent].used) ? home : -1;
	}

	// The map's sun: the star that gives the most light where the map is as the clock starts, the home ship's place when the level has one. As sun_light.cpp.
	int SunForTheMap(const StarSystem::System &system)
	{
		int const home = HomeShipIn(system);

		if (home < 0)
		{
			return StarSystem::SunOf(system);
		}

		StarSystem::Way places[StarSystem::kMostBodies];
		int64_t const clock = StarSystem::ClockAt(system, 0);

		StarSystem::PlacesAt(system, clock, places);

		StarSystem::Way const eye = ShipRecord::HomeGroundAt(AvPxData_Ships()[(size_t)home], system, clock, places).eye;

		return StarSystem::SunOf(system, &eye);
	}

	SunSums::SkyChoices ChoicesNow()
	{
		SunSums::SkyChoices now = {};

		now.sun = SunLight_Now();
		now.direction = (float)now.sun.direction;
		now.height = (float)now.sun.height;
		now.daySeconds = daySeconds;
		now.dayLatitude = dayLatitude;
		now.dayStartMinutes = dayStartMinutes;
		now.dayStartedAt = dayStartedAt;
		now.showRuns = showRuns;
		now.showArc = showArc;
		now.air = airNow;
		now.latticeThick = latticeThick;
		now.latticeMirror = latticeMirror;
		now.dots = dotsNow;
		now.skyLeft = skyLeft;
		now.pulsarTurns = pulsarTurns;
		now.hole = holeAsked;
		now.jetsLook = jetsLook;
		now.banksLook = banksLook;
		now.label = labelShown;
		return now;
	}

	void PutChoices(SunSums::SkyChoices const &choices)
	{
		SunLight_Set(choices.sun);
		daySeconds = choices.daySeconds;
		dayLatitude = choices.dayLatitude;
		dayStartMinutes = choices.dayStartMinutes;
		dayStartedAt = choices.dayStartedAt;
		showRuns = choices.showRuns;
		showArc = choices.showArc;
		airNow = choices.air;
		latticeThick = choices.latticeThick;
		latticeMirror = choices.latticeMirror;
		dotsNow = choices.dots;
		skyLeft = choices.skyLeft;
		pulsarTurns = choices.pulsarTurns;
		holeAsked = choices.hole;
		holeByRecord = false;   // a sky given back is never a record's hole: the sun record that asked for one went with its level
		jetsLook = choices.jetsLook;
		banksLook = choices.banksLook;
		labelShown = choices.label;
	}
}

bool SunLight_IsOn()
{
	return SunLight_Now().strength > 0;
}

void SunLight_SetAir(int which)
{
	airNow = (which < 0 || which >= SunSums::kAirs) ? 0 : which;
}

void SunLight_SetLattice(int hundredths)
{
	latticeThick = (hundredths < 0) ? -1.0f : SunSums::HeldThickness((float)hundredths / 100.0f);
}

void SunLight_SetLatticeMirror(bool mirror)
{
	latticeMirror = mirror;
}

void SunLight_SetDots(int dots)
{
	dotsNow = SunSums::HeldDots(dots);
}

void SunLight_SetSkyLeft(float share)
{
	// written so a share that is not a number gets 1
	skyLeft = (share >= 0.0f && share <= 1.0f) ? share : 1.0f;
}

float SunLight_SkyLeft()
{
	// sun_light.cpp takes the share of all the stars' light an eclipse leaves as well; nothing here eclipses anything, so that share is 1
	return skyLeft;
}

void SunLight_SetPulsar(int turnsAMinute)
{
	pulsarTurns = SunSums::ClampPulsarTurns(turnsAMinute);

	// a star is a pulsar or a black hole, never both: a pulsar ends the black hole
	if (pulsarTurns > 0)
	{
		holeAsked = false;
	}
}

void SunLight_SetHole(bool hole)
{
	holeAsked = hole;
	holeByRecord = false;   // the level's own sun record's from now on

	// and a black hole stops a pulsar's flashing
	if (hole)
	{
		pulsarTurns = 0;
	}
}

void SunLight_SetJetsLook(int which)
{
	jetsLook = (which == 2) ? 2 : 1;
}

void SunLight_SetBanksLook(int which)
{
	banksLook = (which == 2) ? 2 : 1;
}

void SunLight_ShowLabel(bool shown)
{
	labelShown = shown;
}

// ---- the day, and the show of suns: kept, and never run (no clock moves the sun here)

void SunLight_RunDay(float secondsADay, int latitude, int startMinutes)
{
	// never shorter than the shortest day, and 0 (stopped) for none (sun_light.h, THE SHORTEST DAY)
	daySeconds = SunSums::HeldDaySeconds(secondsADay);
	dayLatitude = latitude;
	dayStartMinutes = (double)startMinutes;
	dayStartedAt = 0;

	// a day set going by hand ends a show
	showRuns = false;
	showArc = -1;
}

void SunLight_RunShow(float secondsADay)
{
	if (secondsADay <= 0.0f)
	{
		SunLight_RunDay(0.0f, dayLatitude, 0);
		return;
	}

	if (!SunLight_IsOn())
	{
		SunLight_Set(SunSums::HumanSun());
	}

	SunLight_RunDay(secondsADay, 32, SunSums::kShowArcStarts);
	showRuns = true;
}

bool SunLight_ShowRuns()
{
	return showRuns;
}

void SunLight_HoldDay(bool held)
{
	dayHeld = held;
}

// ---- where the sun stands: where the level put it

float SunLight_HeightNow()
{
	return (float)SunLight_Now().height;
}

void SunLight_WayNow(float *way)
{
	SunSums::Sun const sun = SunLight_Now();

	SunSums::WayToSun((float)sun.direction, (float)sun.height, way);
}

// The way to the middle of the star system comes from where its bodies are at the machine's clock, which nothing here reads: no way is found
bool SunLight_WayToSystemMiddle(float *)
{
	return false;
}

void SunLight_WayToSystemMiddle_Check(const float *, char *line, int room)
{
	if (!line || room <= 0)
	{
		return;
	}

	snprintf(line, (size_t)room, "no sky is drawn here, so there is no middle to aim at");
}

// ---- the sky a level chose, kept and given back

bool SunLight_GiveBackSky()
{
	SunSums::SkyChoices given = {};

	if (!skyKeeper.GiveBack(&given))
	{
		return false;
	}

	PutChoices(given);
	LogString("sun: the last level's own sky is taken off: the sky is as it was before that level");
	return true;
}

void SunLight_KeepSky()
{
	skyKeeper.Keep(ChoicesNow());
}

// ---- the star system

void SunLight_SetSystem(const StarSystem::System *system)
{
	systemOn = false;
	systemSun = -1;
	pulsarIsSun = false;

	if (!system || SunForTheMap(*system) < 0)
	{
		return;
	}

	systemNow = *system;
	systemSun = SunForTheMap(systemNow);
	systemOn = true;
	pulsarIsSun = systemNow.bodies[systemSun].kind == StarSystem::kPulsar;

	// A BLACK HOLE BY THE RECORD: its sun of kind kBlackHole is a hole as the level's own sun record's BLACK HOLE is; a hole only an earlier system's record
	// asked for is given back
	if (holeByRecord)
	{
		holeAsked = false;
		holeByRecord = false;
	}

	if (systemNow.bodies[systemSun].kind == StarSystem::kBlackHole)
	{
		holeAsked = true;
		holeByRecord = true;
		pulsarTurns = 0;   // a black hole doesn't flash
		LogString("sun: the star system's sun is the black hole \"" + std::string(systemNow.bodies[systemSun].name,
			strnlen(systemNow.bodies[systemSun].name, sizeof(systemNow.bodies[systemSun].name))) + "\" (its record's own kind)");
	}

	// the sun has its star's colour; its strength stays as the level or the launch words put it. A black hole keeps the colour the level's own sun
	// record gave it, unless the hole is the system's record's own (its gas's colour is the record's)
	StarSystem::Body const &star = systemNow.bodies[systemSun];

	if (!holeAsked || holeByRecord)
	{
		SunSums::Sun sun = SunLight_Now();

		sun.red = star.red;
		sun.green = star.green;
		sun.blue = star.blue;
		SunLight_Set(sun);
	}
}

const StarSystem::System *SunLight_SystemInUse()
{
	return systemOn ? &systemNow : nullptr;
}

// The ships in the sky are sent to the card again: there is no card
void SunLight_ShipsChanged()
{
}

// ---- THE STATIC SCENE (static_scene.h) ----

// -staticscene and -staticnolivelights, set from the launch words
int StaticSceneOn = 0;
int StaticSceneNoLiveLights = 0;

// What a Windows run with no screen counts: static_scene.cpp counts a frame asked for when the switch is on, whether or not a card could take the route,
// and a frame with walls only when it could (it never can with no card). A level is started (StaticScene_StartLevel) only once the card has its walls,
// which it never has here, so the count goes on from level to level.
static int framesAskedInAllLevel = 0;
static int framesWithWallsInAllLevel = 0;

int StaticScene_FramesAskedThisLevel()
{
	return framesAskedInAllLevel;
}

int StaticScene_FramesWithWallsThisLevel()
{
	return framesWithWallsInAllLevel;
}

void StaticScene_StartChoosing()
{
	if (StaticSceneOn)
	{
		framesAskedInAllLevel++;
	}
}

void StaticScene_OfferModule(const DISPLAYBLOCK *)
{
}

void StaticScene_FinishChoosing()
{
}

// ---- THE LOOK UNDER THE WATER (underwater_view.h) ----

namespace
{
	bool underwaterOn = true;      // the console's UNDERWATER, as underwater_view.cpp starts it
	bool underwaterLineOn = false; // the console's UNDERWATERLINE

	// What the console says back: on the screen while the game's main loop runs, and always in the log, as underwater_view.cpp says it
	void Say(char const *words)
	{
		static char message[120];

		snprintf(message, sizeof(message), "%s", words);

		if (AvP.MainLoopRunning)
		{
			NewOnScreenMessage(message);
		}

		LogString(message);
	}

	// A word of ON or OFF (or 1 or 0), or nothing to switch it over. False if it was none of those, with the switch left as it was.
	bool SwitchByWords(char *words, bool *which)
	{
		char const *start = "";
		size_t length = 0;

		SwitchWords_Trim(words ? words : "", &start, &length);

		if (length == 0)
		{
			*which = !*which;
		}
		else if (SwitchWords_Are(start, length, "ON") || SwitchWords_Are(start, length, "1"))
		{
			*which = true;
		}
		else if (SwitchWords_Are(start, length, "OFF") || SwitchWords_Are(start, length, "0"))
		{
			*which = false;
		}
		else
		{
			return false;
		}

		return true;
	}
}

// The look under the water has a pair of shaders, made with the others when the renderer starts (render_start.cpp): there is no shader to make here, so none is
void Underwater_LoadEffect()
{
}

void Underwater_Set(bool lookWanted)
{
	underwaterOn = lookWanted;
}

void UnderwaterLine_Set(bool lineWanted)
{
	underwaterLineOn = lineWanted;
}

void Underwater_LevelStarts()
{
}

void UnderwaterCommand(char *words)
{
	if (!SwitchByWords(words, &underwaterOn))
	{
		Say("UNDERWATER TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	Say(underwaterOn ? "UNDERWATER ON: THE LOOK UNDER AVPX'S WATER IS DRAWN" : "UNDERWATER OFF: NO LOOK UNDER AVPX'S WATER");
}

void UnderwaterLineCommand(char *words)
{
	if (!SwitchByWords(words, &underwaterLineOn))
	{
		Say("UNDERWATERLINE TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	Say(underwaterLineOn ? "UNDERWATERLINE ON: A BRIGHT LINE ON THE WATER'S EDGE AT THE EYE" : "UNDERWATERLINE OFF: NO LINE ON THE WATER'S EDGE AT THE EYE");
}

// The tone of the water's look is how the water is drawn: this renderer draws none, so there is no tone to set or to say
void UnderwaterToneCommand(char *)
{
	Say("UNDERWATERTONE: THIS RENDERER DRAWS NO WATER");
}
