// The sun's sums (avpx/game/weather-water/sun_light.h): the pulsar's flashing held under the rate that can give people seizures, its jets with one beam
// toward this world a turn, the sun's tables read only inside their ends, the show of suns pairing each star bare and from under a
// lattice, each kind of star's real size in the sky and its size from under a lattice, and every number the sums give for the sky and
// the light in its range, at every height of the sun from straight under the ground to straight overhead. Written 2026-12-06 for the
// AvP port.
// Added 2026-12-06 for the AvP port: how thick a lattice is (sun_light.h, HOW THICK A LATTICE IS): the thickness held, how much closer
// it puts the world, how much of the layer a ray crosses and what it leaves of the sun, which airs are lattices, the air made at every
// thickness and under the mirror kind (at thickness 1 every row as it is), the widest disc, and the sky under any of them in range.
// Added 2026-12-06: the star's disc never faded as a whole (no alpha on the stars), only coloured by what the air leaves of it; the
// cargo list, how much of a cargo shows and what it adds to the sky (its own light, its afterglow); the label's kilometres.
// Added 2026-12-06 for the AvP port: the dots that tune a sky (sun_light.h, DOTS THAT TUNE A SKY): the dots' number held, the
// wavelength it stands for, the colour of a wavelength, and the dots' lattice's air at every size, with every other air left as it is.
// Added 2026-12-06 for the AvP port: the sky a level chose, kept and given back (sun_light.h, SkyKeeper): nothing given back before any
// level chose one; the sky before a level's given back whole at the next read; a second Keep never keeps a level's own sky; a level
// with none after one with a sky plays with the sky as it was before both. sun_light.cpp's copy out and back is not reached here: that
// file needs the card and the level, so this test has the keeper alone.
// Added 2026-12-06 for the AvP port: the typed words' readers (sun_light.h: NumbersFromWords, SunFromWords, PlaceFromLaunchWord,
// ColourFromWords, ClockFromWords, PulsarTurnsFromWords), each with good words and the words it must refuse, every number PULSAR
// takes, 100 to 120 too, read as itself; the shortest running day (HeldDaySeconds); and the sky under a height that is not a number.
//
// WHY THE PULSAR IS HERE. A pulsar sun (PULSAR, -renderpulsar=, the show of suns) flashes the whole screen, sky and level, blue. Light
// that flashes three times a second or faster can give some people seizures. The game flashes once for each turn of the star and
// holds the turns to kMostPulsarTurns a minute, so it flashes twice a second at the most. This test fails if that limit is raised to
// three flashes a second or more, if a turn ever has more than one flash, if the hold on the turns (ClampPulsarTurns) lets any number
// past it, if the jets' other beam ever sweeps across this world (a second flash in the turn), or if the show of suns' own table asks
// for more turns than the limit. A safety limit is tested like a security rule: it must stay true long after the people who set it
// have gone.
//
// WHAT THIS CAN'T TEST. That SunLight_SetPulsar (avpx/game/weather-water/sun_light.cpp), which the console's PULSAR, the launch word -renderpulsar= and the
// show of suns go through, holds the turns with ClampPulsarTurns: that file draws with the graphics card and reads the level, so a test
// can't build it on its own. ClampPulsarTurns itself is pinned here, and both words also refuse more than kMostPulsarTurns themselves
// before they ask (avpx/renderer/shared/d3d_render.cpp PulsarCommand, through PulsarTurnsFromWords, pinned here too, and avpx/game/main/winmain.cpp).
// What the screen looks like needs the game.

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>

#include "sun_light.h"
#include "star_system.h"   // layout 3's airs are the game's own: kMostAir is SunSums::kAirs (below)

static int checksDone = 0;
static int checksFailed = 0;

// One check: a line that says ok or FAILED and what was checked, and for a failure the first case that went wrong
static void Check(bool good, const char *what, const char *firstWrong = "")
{
	bool const sayWhich = !good && firstWrong && *firstWrong;

	checksDone++;
	printf("  %s  %s%s%s\n", good ? "ok" : "FAILED", what, sayWhich ? ": first wrong " : "", sayWhich ? firstWrong : "");

	if (!good)
	{
		checksFailed++;
	}
}

// Keeps the first case that went wrong out of many, so a check over thousands of cases says which one
struct FirstWrong
{
	bool any = false;
	char said[160] = "";

	void Note(bool good, const char *firstName, double first, const char *secondName, double second)
	{
		if (!good && !any)
		{
			any = true;
			snprintf(said, sizeof(said), "%s %g, %s %g", firstName, first, secondName, second);
		}
	}
};

// ---- The pulsar

// THE FLASHING IS SLOW ENOUGH. A turn has one flash (the next check), so the fastest flashing is kMostPulsarTurns over 60 a second.
// LAYOUT 3 of a star system (star_system.h, 2026-12-08): a planet's air is 1 to kMostAir, the game's airs in their table's order, so the two counts
// must be the one count
static_assert(StarSystem::kMostAir == SunSums::kAirs, "a star system's airs are the game's own: kMostAir is SunSums::kAirs");

// The airKind (1 up, as a star system's record holds it) of the air of this name
static int AirKindNamed(const char *name)
{
	for (int i = 0; i < SunSums::kAirs; i++)
	{
		if (strcmp(SunSums::AirOf(i).name, name) == 0)
		{
			return i + 1;
		}
	}

	return 0;
}

// THE HALO OF ITS AIR, SEEN FROM SPACE (SunSums::HaloLookOf): the air's own fog scaled down to its ball (asked 2026-12-14, relayed: "our shader
// creates actual fog right, that should be scaled down and reflect on the planets"). Its colour is the fog's: the air's horizon by day, as the
// ground's haze is (sunPass.fxh THE LATTICE'S HAZE), or its tint; and a thicker air has a wider, brighter halo. In thickness: EARTH (all the
// rays kept) is thinner than ICE (0.85), than DUST (0.60), than a lattice of an element (SODIUM, 1 tenfold), than the lattice that bears the
// most (TIO2-ZNO, 3)
static void TestTheHaloFollowsTheFog()
{
	char const *const thinToThick[] = { "EARTH", "ICE", "DUST", "SODIUM", "TIO2-ZNO" };
	float lastReach = 1.0f, lastBright = 0.0f;
	bool wider = true, brighter = true, found = true;

	for (char const *name : thinToThick)
	{
		int const kind = AirKindNamed(name);
		float look[4] = {}, bright = 0.0f;

		found = found && kind > 0;
		SunSums::HaloLookOf(kind, 0, look, &bright);
		wider = wider && look[3] > lastReach;
		brighter = brighter && bright > lastBright;
		lastReach = look[3];
		lastBright = bright;
	}

	Check(found, "the five airs of the halo's test are all on the list");
	Check(wider, "a thicker air's halo reaches farther: EARTH, ICE, DUST, SODIUM, TIO2-ZNO");
	Check(brighter, "and is brighter, every one past 0");
	Check(lastReach > 1.0f && lastReach < 1.5f, "the thickest reaches past its edge and under half its radius again");

	float look[4] = {}, bright = 0.0f;
	SunSums::Air const &dust = SunSums::AirOf(AirKindNamed("DUST") - 1);
	SunSums::HaloLookOf(AirKindNamed("DUST"), 0, look, &bright);
	bool colour = true;

	for (int i = 0; i < 3; i++)
	{
		colour = colour && fabsf(look[i] - (float)dust.horizonByDay[i] / 255.0f) < 0.001f;
	}

	Check(colour, "its colour is the air's horizon by day, as the ground's haze is lit");
	SunSums::HaloLookOf(AirKindNamed("DUST"), 0x00336699, look, &bright);
	Check(fabsf(look[0] - 0x33 / 255.0f) < 0.001f && fabsf(look[1] - 0x66 / 255.0f) < 0.001f && fabsf(look[2] - 0x99 / 255.0f) < 0.001f, "a tinted air's halo is its tint");
	SunSums::HaloLookOf(0, 0, look, &bright);
	Check(look[0] == 0.0f && look[3] == 0.0f && bright == 0.0f, "no air: no halo");
	SunSums::HaloLookOf(SunSums::kAirs + 1, 0, look, &bright);
	Check(look[3] == 0.0f && bright == 0.0f, "an air past the list: no halo");
}

static void TestTheFlashingIsSlowEnough()
{
	float const mostASecond = (float)SunSums::kMostPulsarTurns / 60.0f;

	printf("  the fastest pulsar turns %d times a minute: %.2f flashes a second, and the line for seizures is 3\n", SunSums::kMostPulsarTurns,
		mostASecond);
	Check(mostASecond < 3.0f, "the fastest pulsar flashes fewer than 3 times a second");
}

// ONE FLASH A TURN, ITS LIGHT IN RANGE. Over one turn the light only rises while the flash comes up (the first kPulseRise of the turn)
// and only falls after it: one flash, and no second one inside the turn to double the rate. And it stays between kPulseBetween and full,
// never 0: the jets' second look divides by it (sun_light.cpp, SunLight_SetJetsLook).
static void TestOneFlashATurn()
{
	int const steps = 100000;
	FirstWrong range;
	FirstWrong once;
	float before = SunSums::PulseAt(0.0f);

	for (int step = 0; step < steps; step++)
	{
		float const turned = (float)((double)step / (double)steps);
		float const light = SunSums::PulseAt(turned);

		range.Note(isfinite(light) && light >= SunSums::kPulseBetween - 1e-6f && light <= 1.0f + 1e-6f, "turned", turned, "light x 1000",
			light * 1000.0);

		if (step > 0)
		{
			bool const comingUp = turned <= SunSums::kPulseRise;

			once.Note(comingUp ? light >= before : light <= before, "turned", turned, "light x 1000", light * 1000.0);
		}

		before = light;
	}

	Check(!range.any, "over a turn the pulsar's light stays between kPulseBetween and full", range.said);
	Check(!once.any, "a turn has one flash: the light rises only while the flash comes up, and only falls after it", once.said);
}

// THE SHOW'S PULSARS ARE UNDER THE LIMIT TOO. The show of suns takes each arc's turns from its own table (SunSums::ShowSunNumber).
static void TestTheShowsPulsarsAreUnderTheLimit()
{
	FirstWrong wrong;

	for (int which = 0; which < SunSums::kShowSuns; which++)
	{
		int const turns = SunSums::ShowSunNumber(which).pulsarTurns;

		wrong.Note(turns >= 0 && turns <= SunSums::kMostPulsarTurns, "arc", which, "turns a minute", turns);
	}

	Check(!wrong.any, "every arc of the show of suns turns 0 to kMostPulsarTurns times a minute", wrong.said);
}

// THE TURNS ARE HELD. SunLight_SetPulsar keeps whatever turns it is asked for through ClampPulsarTurns (sun_light.cpp), the last hold
// before the screen flashes: any number a console word, a launch word or a sum gone wrong could give is held to 0 (a star that doesn't
// flash) to kMostPulsarTurns, and one already inside is kept as it is.
static void TestTheTurnsAreHeld()
{
	int const farOut[] = { INT_MIN, INT_MIN + 1, -1000000, 1000000, INT_MAX - 1, INT_MAX };
	FirstWrong held;
	FirstWrong kept;

	for (int asked = -1000; asked <= 1000; asked++)
	{
		int const turns = SunSums::ClampPulsarTurns(asked);
		int const meant = (asked < 0) ? 0 : (asked > SunSums::kMostPulsarTurns) ? SunSums::kMostPulsarTurns : asked;

		held.Note(turns >= 0 && turns <= SunSums::kMostPulsarTurns, "asked", asked, "held to", turns);
		kept.Note(turns == meant, "asked", asked, "held to", turns);
	}

	for (int asked : farOut)
	{
		int const turns = SunSums::ClampPulsarTurns(asked);

		held.Note(turns >= 0 && turns <= SunSums::kMostPulsarTurns, "asked", asked, "held to", turns);
		kept.Note(turns == ((asked < 0) ? 0 : SunSums::kMostPulsarTurns), "asked", asked, "held to", turns);
	}

	Check(!held.any, "ClampPulsarTurns gives 0 to kMostPulsarTurns for any number asked, an int's ends too", held.said);
	Check(!kept.any, "a number inside is kept as it is; under 0 is 0, over kMostPulsarTurns is kMostPulsarTurns", kept.said);
}

// A PULSAR'S JETS (sun_light.h). Two beams, opposite each other, sweep round a cone kJetFromAxis degrees off the line the star spins
// about, set so that one beam points straight at this world once a turn. The flash peaks (at kPulseRise of the turn) when the beams
// lie square across our view, kJetAcrossAtFlash of a turn after that: ruled for the look, 2026-12-06. The other
// beam must never sweep across this world: a turn would show a second flash, twice the rate. Looked at from every way to the star,
// every 15 degrees round and every 5 up (straight up and down included), at 720 moments of a turn.
static void TestThePulsarsJets()
{
	// a beam is "on this world" when its cosine to it is 0.99 or more: within about 8 degrees. The other beam is held to that by a fixed
	// line, not one worked out from kJetFromAxis, so that a kJetFromAxis of 90 or more (the other beam swept across this world too) fails
	float const onThisWorld = 0.99f;
	// the moment of its turn a beam points at us, kJetAcrossAtFlash of a turn before the flash peaks, taken round into 0 to 1: a
	// kPulseRise past kJetAcrossAtFlash would otherwise put it past the turn's end, where every moment would count as near it
	float const pointsAtUs = (SunSums::kPulseRise - SunSums::kJetAcrossAtFlash) - floorf(SunSums::kPulseRise - SunSums::kJetAcrossAtFlash);
	FirstWrong length;
	FirstWrong atTheFlash;
	FirstWrong straightAtUs;
	FirstWrong otherBeam;
	FirstWrong onceATurn;

	for (int round = 0; round < 360; round += 15)
	{
		for (int up = -90; up <= 90; up += 5)
		{
			float toStar[3];

			SunSums::WayToSun((float)round, (float)up, toStar);

			float const toUs[3] = { -toStar[0], -toStar[1], -toStar[2] };

			for (int moment = 0; moment < 720; moment++)
			{
				float const turned = (float)moment / 720.0f;
				float jet[3] = { NAN, NAN, NAN };

				SunSums::JetWay(toStar, turned, jet);

				float const size = sqrtf(jet[0] * jet[0] + jet[1] * jet[1] + jet[2] * jet[2]);
				float const atUs = jet[0] * toUs[0] + jet[1] * toUs[1] + jet[2] * toUs[2];
				float const fromTheFlash = fabsf(turned - pointsAtUs);
				float const apart = (fromTheFlash < 0.5f) ? fromTheFlash : 1.0f - fromTheFlash;

				length.Note(isfinite(size) && fabsf(size - 1.0f) < 0.001f, "round", round, "up", up);
				otherBeam.Note(-atUs < onThisWorld, "round", round, "up", up);

				// more than a twentieth of a turn from that moment (18 degrees round), the beam is off this world
				onceATurn.Note(apart < 0.05f || atUs < onThisWorld, "round", round, "up", up);
			}

			float jet[3] = { NAN, NAN, NAN };

			SunSums::JetWay(toStar, SunSums::kPulseRise, jet);
			atTheFlash.Note(fabsf(jet[0] * toUs[0] + jet[1] * toUs[1] + jet[2] * toUs[2]) < 0.002f, "round", round, "up", up);
			SunSums::JetWay(toStar, pointsAtUs, jet);
			straightAtUs.Note(jet[0] * toUs[0] + jet[1] * toUs[1] + jet[2] * toUs[2] >= 0.9999f, "round", round, "up", up);
		}
	}

	float const nowhere[3] = { 0.0f, 0.0f, 0.0f };
	float none[3] = { NAN, NAN, NAN };

	SunSums::JetWay(nowhere, 0.5f, none);

	Check(!length.any, "a jet's way is a number and of length 1, from every way to the star at every moment", length.said);
	Check(!atTheFlash.any, "as the flash peaks, the jets lie square across our view", atTheFlash.said);
	Check(!straightAtUs.any, "once a turn, kJetAcrossAtFlash of a turn before the flash peaks, a jet points straight at this world", straightAtUs.said);
	Check(!onceATurn.any, "a jet points at this world once a turn: more than a twentieth of a turn from that moment, it is off this world", onceATurn.said);
	Check(!otherBeam.any, "the other beam never comes within 8 degrees of this world: one flash a turn", otherBeam.said);
	Check(none[0] == 0.0f && none[1] == 0.0f && none[2] == 0.0f, "a way to the star of no length gives no jets, and no division by 0");
}

// ---- The tables

// A TABLE IS READ ONLY INSIDE ITS ENDS. A number from outside (a console word, a launch word, a sum gone wrong) that is past either end
// of a table gives its first row, never memory past it.
static void TestTheTablesHoldTheirEnds()
{
	int const outsideAll[] = { -1, INT_MIN, INT_MAX };
	FirstWrong airs;
	FirstWrong stars;
	FirstWrong shows;

	for (int outside : outsideAll)
	{
		airs.Note(&SunSums::AirOf(outside) == &SunSums::AirOf(0), "asked", outside, "of", SunSums::kAirs);
		stars.Note(&SunSums::StarNumber(outside) == &SunSums::StarNumber(0), "asked", outside, "of", SunSums::kStars);
		shows.Note(&SunSums::ShowSunNumber(outside) == &SunSums::ShowSunNumber(0), "asked", outside, "of", SunSums::kShowSuns);
	}

	airs.Note(&SunSums::AirOf(SunSums::kAirs) == &SunSums::AirOf(0), "asked", SunSums::kAirs, "of", SunSums::kAirs);
	stars.Note(&SunSums::StarNumber(SunSums::kStars) == &SunSums::StarNumber(0), "asked", SunSums::kStars, "of", SunSums::kStars);
	shows.Note(&SunSums::ShowSunNumber(SunSums::kShowSuns) == &SunSums::ShowSunNumber(0), "asked", SunSums::kShowSuns, "of", SunSums::kShowSuns);

	Check(!airs.any, "an air asked for past either end of the airs' table is Earth's (AirOf)", airs.said);
	Check(!stars.any, "a star asked for past either end of the stars' table is the first (StarNumber)", stars.said);
	Check(!shows.any, "an arc asked for past either end of the show's table is the first (ShowSunNumber)", shows.said);
}

// EVERY ROW IS FILLED IN. A table's length is its number (kAirs, kStars, kShowSuns), and a row the list leaves out is all zeros: a name
// that is no text at all, which the console's AIR, the show and the sun's label would read. So a number raised without its row fails here.
static void TestEveryRowIsFilledIn()
{
	FirstWrong wrong;

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		const char *const name = SunSums::AirOf(which).name;

		wrong.Note(name && *name, "air", which, "of", SunSums::kAirs);
	}

	for (int which = 0; which < SunSums::kStars; which++)
	{
		const char *const name = SunSums::StarNumber(which).name;

		wrong.Note(name && *name, "star", which, "of", SunSums::kStars);
	}

	for (int which = 0; which < SunSums::kShowSuns; which++)
	{
		SunSums::ShowSun const &show = SunSums::ShowSunNumber(which);

		wrong.Note(show.name && *show.name && show.air && *show.air, "arc", which, "of", SunSums::kShowSuns);
	}

	Check(!wrong.any, "every row of the airs', the stars' and the show's tables has its name", wrong.said);
}

// EVERY AIR IS FOUND BY ITS NAME. The console's AIR and the show of suns find an air by its name: two airs with one name would hide the
// second, and a show's air that is no air's name would leave the arc before's air on. A row with no name is read as an empty one here
// (the check before fails for it), so a table left short fails, and doesn't stop the test.
static const char *NameOrEmpty(const char *name)
{
	return name ? name : "";
}

static void TestEveryAirIsFoundByItsName()
{
	FirstWrong twice;
	FirstWrong missing;

	for (int one = 0; one < SunSums::kAirs; one++)
	{
		for (int other = one + 1; other < SunSums::kAirs; other++)
		{
			twice.Note(strcmp(NameOrEmpty(SunSums::AirOf(one).name), NameOrEmpty(SunSums::AirOf(other).name)) != 0, "air", one, "and air", other);
		}
	}

	for (int which = 0; which < SunSums::kShowSuns; which++)
	{
		int found = 0;

		for (int air = 0; air < SunSums::kAirs; air++)
		{
			found += (strcmp(NameOrEmpty(SunSums::AirOf(air).name), NameOrEmpty(SunSums::ShowSunNumber(which).air)) == 0) ? 1 : 0;
		}

		missing.Note(found == 1, "arc", which, "airs with its air's name", found);
	}

	Check(!twice.any, "no two airs have the same name", twice.said);
	Check(!missing.any, "every arc of the show names one air of the airs' table", missing.said);

	// THE PLANETARY SHIELD'S NAMES (renamed from PULSAR 2026-12-14): the console's AIR and a level's sun record find an air by its name
	// or its old one (AirOldName), so an old name that is another air's name, or another air's old name, would pick the wrong air
	FirstWrong clash;
	int shield = -1;
	int oldNames = 0;

	for (int one = 0; one < SunSums::kAirs; one++)
	{
		shield = (strcmp(SunSums::AirOf(one).name, SunSums::kShieldAir) == 0) ? one : shield;
		oldNames += (strcmp(SunSums::AirOldName(one), SunSums::AirOf(one).name) != 0) ? 1 : 0;

		for (int other = 0; other < SunSums::kAirs; other++)
		{
			bool const apart = strcmp(SunSums::AirOldName(one), SunSums::AirOf(other).name) != 0 &&
				strcmp(SunSums::AirOldName(one), SunSums::AirOldName(other)) != 0;

			clash.Note(one == other || apart, "the old name of air", one, "is a name of air", other);
		}
	}

	Check(shield == 8 && strcmp(SunSums::AirOldName(shield), "PULSAR") == 0 && oldNames == 1,
		"the planetary shield is air 8, where PULSAR was, its old name is PULSAR, and no other air has an old name");
	Check(!clash.any, "no air's old name is another air's name or old name", clash.said);
}

// EVERY ARC NAMES A STAR. An arc of the show names its star by its number in the stars' table, or kShowPulsar for a pulsar, which has a
// colour of its own and no row there. Any other number would put the stars' first row on in its place without a word.
static void TestEveryArcNamesAStar()
{
	FirstWrong wrong;

	for (int which = 0; which < SunSums::kShowSuns; which++)
	{
		int const star = SunSums::ShowSunNumber(which).star;

		wrong.Note(star == SunSums::kShowPulsar || (star >= 0 && star < SunSums::kStars), "arc", which, "star", star);
	}

	Check(!wrong.any, "every arc of the show names a row of the stars' table, or kShowPulsar", wrong.said);
}

// The air an arc names, found by its name as the show finds it; Earth's for a name that is no air's (the check above fails for that)
static SunSums::Air const &AirNamed(const char *name)
{
	for (int air = 0; air < SunSums::kAirs; air++)
	{
		if (strcmp(NameOrEmpty(SunSums::AirOf(air).name), NameOrEmpty(name)) == 0)
		{
			return SunSums::AirOf(air);
		}
	}

	return SunSums::AirOf(0);
}

static bool EndsWith(const char *text, const char *end)
{
	size_t const textLength = strlen(text);
	size_t const endLength = strlen(end);

	return textLength >= endLength && strcmp(text + textLength - endLength, end) == 0;
}

// THE SHOW PAIRS EACH STAR (sun_light.h, THE SHOW OF SUNS): each strange star bare, from as far off as a world could live, then the same
// star from under a lattice, closer and bigger. An arc's name is said on the screen as it begins, so it must be true: one that says
// BARE is under an air with no lattice, one that says FROM UNDER is under a lattice's air (where the game draws the star wider), a bare
// arc is followed straight away by the same star from under a lattice, and every star but our own, and the pulsar, is shown bare once.
static void TestTheShowPairsEachStar()
{
	int bareTimes[SunSums::kStars + 1] = { 0 };   // the last for the pulsar
	FirstWrong bare;
	FirstWrong under;
	FirstWrong pair;
	FirstWrong once;

	for (int which = 0; which < SunSums::kShowSuns; which++)
	{
		SunSums::ShowSun const &show = SunSums::ShowSunNumber(which);
		const char *const name = NameOrEmpty(show.name);
		// whether its air is a lattice's, by the game's own test (sun_light.h AirIsALattice: it lets less than all of some colour through)
		bool const lattice = SunSums::AirIsALattice(AirNamed(show.air));

		if (strstr(name, "FROM UNDER") != 0)
		{
			under.Note(lattice, "arc", which, "under a lattice", lattice);
		}

		if (EndsWith(name, ", BARE"))
		{
			SunSums::ShowSun const &next = SunSums::ShowSunNumber(which + 1);
			int const star = (show.star == SunSums::kShowPulsar) ? SunSums::kStars : show.star;

			bare.Note(!lattice, "arc", which, "under a lattice", lattice);
			pair.Note(which + 1 < SunSums::kShowSuns && next.star == show.star && strstr(NameOrEmpty(next.name), "FROM UNDER") != 0 &&
				SunSums::AirIsALattice(AirNamed(next.air)), "arc", which, "the next arc's star", next.star);

			if (star >= 0 && star <= SunSums::kStars)
			{
				bareTimes[star]++;
			}
		}
	}

	for (int star = 0; star <= SunSums::kStars; star++)
	{
		// our own sun is the one whose width is 1: widths are in times our sun's
		bool const ours = star < SunSums::kStars && SunSums::StarNumber(star).width == 1.0f;

		once.Note(bareTimes[star] == (ours ? 0 : 1), "star (the pulsar last)", star, "bare arcs", bareTimes[star]);
	}

	Check(!bare.any, "an arc that says BARE is under an air with no lattice", bare.said);
	Check(!under.any, "an arc that says FROM UNDER is under a lattice's air", under.said);
	Check(!pair.any, "a bare arc is followed by the same star from under a lattice", pair.said);
	Check(!once.any, "every star but our own, and the pulsar, is shown bare once", once.said);
}

// HOW BIG A STAR LOOKS (sun_light.h). The sun's disc in the sky reaches kDiscInsideDegrees to kDiscOutsideDegrees (1.5 to 1.8) times
// the star's width from its middle (avpx/shaders/hlsl/lightSun.psh), as cosines of those angles. A width of 0 would make the two the same, and
// the disc a division by 0; past 50 the disc would cover more than half the sky, and past 100 all of it (the angles go round). The
// real kinds of star are inside 4: the widest, a red dwarf, is 3.7.
// A star narrower than kSmallestDisc is drawn at that, and one narrower than kPinpointUnder gets a halo: so the smallest disc is over
// 0 and under the line for a halo, and that line is under our own sun's width, 1, which gets none.
static void TestHowBigAStarLooks()
{
	FirstWrong wrong;

	for (int which = 0; which < SunSums::kStars; which++)
	{
		float const width = SunSums::StarNumber(which).width;

		wrong.Note(width > 0.0f && width <= 4.0f, "star", which, "width x 100", width * 100.0);
	}

	Check(!wrong.any, "every star's width in the sky is over 0 and at most 4 times our sun's", wrong.said);
	Check(SunSums::kSmallestDisc > 0.0f && SunSums::kSmallestDisc < SunSums::kPinpointUnder && SunSums::kPinpointUnder < 1.0f,
		"the smallest disc drawn is over 0 and under the line for a halo, and that line is under our sun's width");
}

// THE EDGES OF THE SUN'S DISC (sun_light.h, DiscEdges; worked out once a frame for lightSun.psh since 2026-12-14). With no lattice our
// sun's disc fades from 1.5 to 1.8 degrees out, as the shader did it; a thick lattice spreads it all it can (a share of 1) and no
// further; a thickness that is not a number spreads it not at all; and the last number is 1 / (1.0000001 - the outer edge), never a
// division by 0, even with no width.
static void TestTheDiscsEdges()
{
	float const degree = 3.14159265358979f / 180.0f;
	float plain[4] = {}, thick[4] = {}, notANumber[4] = {}, none[4] = {};

	SunSums::DiscEdges(0.0f, 1.0f, plain);
	SunSums::DiscEdges(10.0f, 1.0f, thick);
	SunSums::DiscEdges(NAN, 1.0f, notANumber);
	SunSums::DiscEdges(0.0f, 0.0f, none);

	Check(plain[0] == 0.0f && fabsf(plain[1] - cosf(1.8f * degree)) < 1e-7f && fabsf(plain[2] - cosf(1.5f * degree)) < 1e-7f,
		"with no lattice our sun's disc fades from 1.5 to 1.8 degrees out");
	Check(thick[0] == 1.0f && fabsf(thick[1] - cosf(1.8f * 1.6f * degree)) < 1e-7f && fabsf(thick[2] - cosf(1.5f * 0.6f * degree)) < 1e-7f,
		"a thick lattice spreads the disc all it can and no further: from 0.6 of the inner edge to 1.6 of the outer");
	Check(notANumber[0] == 0.0f && notANumber[1] == plain[1] && notANumber[2] == plain[2], "a thickness that is not a number spreads nothing");
	Check(isfinite(none[3]) && none[3] > 0.0f && fabsf(plain[3] * (1.0000001f - plain[1]) - 1.0f) < 1e-3f,
		"the last number is 1 / (1.0000001 - the outer edge), and stays a number with no width");
}

// THE WIDTHS ARE THE REAL ONES (ruled 2026-12-06: "real thing"; a squashed list, every star a disc, was tried and ruled out). For the
// same daylight a star's width goes as (our sun's heat / the star's heat) squared, with the typical heats sun_light.h gives each kind,
// here in the table's order. The table rounds them: each within 5 percent.
static void TestTheWidthsAreTheRealOnes()
{
	float const heats[] = { 40000.0f, 20000.0f, 9000.0f, 6500.0f, 5800.0f, 4500.0f, 3000.0f, 3500.0f, 12000.0f };
	int const heatsGiven = (int)(sizeof(heats) / sizeof(heats[0]));
	FirstWrong wrong;

	for (int which = 0; which < SunSums::kStars && which < heatsGiven; which++)
	{
		float const real = (5800.0f / heats[which]) * (5800.0f / heats[which]);
		float const width = SunSums::StarNumber(which).width;

		wrong.Note(fabsf(width - real) <= 0.05f * real, "star", which, "width x 1000", width * 1000.0);
	}

	Check(heatsGiven == SunSums::kStars, "a heat here for every star of the table");
	Check(!wrong.any, "every star's width is (our sun's heat / its heat) squared, within 5 percent", wrong.said);
}

// A DISC IS DRAWN BY THE SQUARE ROOT OF ITS TRUE WIDTH (sun_light.h): our sun stays where it was put, a wider star is drawn wider but
// by less, the widest there can be (a red dwarf from under the thickest lattice) still fits under the widest disc, and a width that
// is no width is drawn as nothing.
static void TestDiscDrawnByTheRoot()
{
	Check(SunSums::DiscDrawnFor(1.0f) == SunSums::kDiscDrawn, "our sun is drawn at the size picked for it");
	Check(fabsf(SunSums::DiscDrawnFor(4.0f) - 2.0f * SunSums::kDiscDrawn) < 0.0001f, "a star four times as wide is drawn twice as wide");
	Check(SunSums::DiscDrawnFor(0.02f) < SunSums::DiscDrawnFor(0.08f) && SunSums::DiscDrawnFor(3.7f) < SunSums::DiscDrawnFor(37.0f), "a wider star is always drawn wider");
	Check(SunSums::DiscDrawnFor(3.7f * SunSums::CloserUnderThickness(SunSums::kThickestLattice)) < SunSums::kWidestDisc, "the widest star from the closest world fits under the widest disc");
	Check(SunSums::DiscDrawnFor(0.0f) == 0.0f && SunSums::DiscDrawnFor(-1.0f) == 0.0f && SunSums::DiscDrawnFor(nanf("")) == 0.0f, "no width, a width under 0 and one that is not a number are drawn as nothing");
}

// THE WIDEST SHADOW EDGE (sun_light.h). A shadow's edge widens with the star up to kWidestShadowEdge and no further. Our sun's (1) is
// never held, so its shadows stay as they were; and no bare star is as wide.
static void TestTheWidestShadowEdge()
{
	FirstWrong bare;

	for (int which = 0; which < SunSums::kStars; which++)
	{
		float const width = SunSums::StarNumber(which).width;

		bare.Note(width < SunSums::kWidestShadowEdge, "star", which, "width x 1000", width * 1000.0);
	}

	Check(SunSums::kWidestShadowEdge >= 1.0f, "our sun's shadow edges are never held");
	Check(!bare.any, "no bare star is as wide as kWidestShadowEdge", bare.said);
}

// THE WIDEST DISC (kWidestDisc): however close its lattice puts the world, a star is drawn no wider than this, times our sun
// (sun_light.cpp, THE SKY'S LOOK). Our own sun and every bare star are drawn whole; and the widest disc is still a disc, under half the
// sky.
static void TestTheWidestDisc()
{
	FirstWrong bare;

	for (int which = 0; which < SunSums::kStars; which++)
	{
		float const width = SunSums::StarNumber(which).width;

		bare.Note(width <= SunSums::kWidestDisc, "star", which, "width x 1000", width * 1000.0);
	}

	Check(SunSums::kWidestDisc >= 1.0f, "our sun is drawn whole");
	Check(!bare.any, "every bare star is drawn whole", bare.said);
	Check(SunSums::kWidestDisc * 1.8f < 90.0f, "the widest disc is still a disc, under half the sky");
}

// ---- How thick a lattice is (sun_light.h, HOW THICK A LATTICE IS)

// THE THICKNESS IS HELD, AND HOW MUCH CLOSER IT PUTS THE WORLD. The console's LATTICE and the launch word give the thickness in
// hundredths, 0 to 300 (SunLight_SetLattice), and HeldThickness keeps any number from 0 to kThickestLattice: one under 0, or one that
// is no number at all, is no lattice. The thickness is counted in tenfolds of light, and light falls off with the square of the
// distance, so the world sits CloserUnderThickness times closer, where closer squared is ten to the thickness: its ground still gets
// our daylight. Under 1 that is 3.16 times (the square root of 10), as before there was a thickness; under 2, 10 times.
static void TestTheThicknessIsHeld()
{
	float const given[] = { -1.0f, 0.0f, 0.5f, 1.0f, 3.0f, 3.5f, 1e30f, INFINITY, -INFINITY, NAN };
	float const held[] = { 0.0f, 0.0f, 0.5f, 1.0f, 3.0f, 3.0f, 3.0f, 3.0f, 0.0f, 0.0f };
	float const strange[] = { -5.0f, 10.0f, INFINITY, -INFINITY, NAN };
	FirstWrong holds;
	FirstWrong squared;
	FirstWrong rises;
	FirstWrong inRange;
	float closerBefore = 0.0f;

	for (int at = 0; at < (int)(sizeof(given) / sizeof(given[0])); at++)
	{
		holds.Note(SunSums::HeldThickness(given[at]) == held[at], "thickness", given[at], "held at", SunSums::HeldThickness(given[at]));
	}

	for (int hundredths = 0; hundredths <= 300; hundredths++)
	{
		float const closer = SunSums::CloserUnderThickness((float)hundredths / 100.0f);
		double const tenfolds = pow(10.0, (double)hundredths / 100.0);

		squared.Note(fabs((double)closer * (double)closer - tenfolds) <= 0.001 * tenfolds, "thickness x 100", hundredths, "closer x 1000", closer * 1000.0);
		rises.Note(closer >= closerBefore, "thickness x 100", hundredths, "closer x 1000", closer * 1000.0);
		closerBefore = closer;
	}

	for (float const thick : strange)
	{
		float const closer = SunSums::CloserUnderThickness(thick);

		inRange.Note(isfinite(closer) && closer >= 1.0f && closer <= 31.7f, "thickness", thick, "closer x 1000", closer * 1000.0);
	}

	Check(SunSums::kThickestLattice == 3.0f, "the thickest lattice is 3, SunLight_SetLattice's 300 hundredths");
	Check(!holds.any, "HeldThickness keeps a thickness from 0 to 3; under 0, or no number at all, is no lattice", holds.said);
	Check(SunSums::CloserUnderThickness(0.0f) == 1.0f, "with no lattice the world sits where it would");
	Check(fabsf(SunSums::CloserUnderThickness(1.0f) - 3.16f) <= 0.002f * 3.16f,
		"under 1 the world sits 3.16 times closer (the square root of 10), as before there was a thickness");
	Check(fabsf(SunSums::CloserUnderThickness(2.0f) - 10.0f) <= 0.001f * 10.0f, "under 2 it sits 10 times closer");
	Check(!squared.any, "closer squared is ten to the thickness: the ground still gets our daylight", squared.said);
	Check(!rises.any, "a thicker lattice never puts the world farther off", rises.said);
	Check(!inRange.any, "any thickness at all puts the world 1 to 31.6 times closer", inRange.said);
}

// HOW MUCH OF THE LAYER A RAY CROSSES (LatticeCrossed). The lattice is a thin shell kLatticeHeightKm up (sun_light.h: about 60 to 100
// km) round a world of Earth's size (6371 km to its middle). A ray from straight overhead crosses it once, and a lower one slants
// through more of it: nearly twice as much at 30 degrees up and about six times on the horizon, as sun_light.h says. A sun under the
// horizon counts as on it, and one past straight overhead as overhead; and any height at all, even no number, gives a number.
static void TestTheLatticeCrossed()
{
	FirstWrong inRange;
	FirstWrong held;
	FirstWrong falls;
	float before = INFINITY;

	for (int step = -180; step <= 360; step++)
	{
		float const height = (float)step * 0.5f;
		float const crossed = SunSums::LatticeCrossed(height);

		inRange.Note(isfinite(crossed) && crossed >= 1.0f && crossed <= 6.5f, "height", height, "crossed x 1000", crossed * 1000.0);
		held.Note((height > 0.0f || crossed == SunSums::LatticeCrossed(0.0f)) && (height < 90.0f || crossed == SunSums::LatticeCrossed(90.0f)),
			"height", height, "crossed x 1000", crossed * 1000.0);

		if (height >= 0.0f && height <= 90.0f)
		{
			// (a millionth of room for the rounding of a float)
			falls.Note(crossed <= before * 1.000001f, "height", height, "crossed x 1000", crossed * 1000.0);
			before = crossed;
		}
	}

	float const overhead = SunSums::LatticeCrossed(90.0f);
	float const at30 = SunSums::LatticeCrossed(30.0f);
	float const onTheHorizon = SunSums::LatticeCrossed(0.0f);

	Check(fabsf(overhead - 1.0f) <= 0.0001f, "straight overhead a ray crosses the layer once");
	Check(at30 >= 1.85f && at30 < 2.0f, "at 30 degrees up nearly twice as much");
	Check(onTheHorizon >= 6.0f && onTheHorizon <= 6.5f, "on the horizon about six times");
	Check(isfinite(SunSums::LatticeCrossed(NAN)) && SunSums::LatticeCrossed(NAN) >= 1.0f, "a height that is no number still gives a number");
	Check(SunSums::kWorldRadiusKm == 6371.0f, "the world is Earth's size, 6371 km to its middle");
	Check(SunSums::kLatticeHeightKm >= 60.0f && SunSums::kLatticeHeightKm <= 100.0f, "the lattice lies 60 to 100 km up");
	Check(!inRange.any, "LatticeCrossed is 1 to 6.5 at every height", inRange.said);
	Check(!held.any, "a sun under the horizon counts as on it, one past straight overhead as overhead", held.said);
	Check(!falls.any, "a higher sun's rays never cross more of the layer", falls.said);
}

// WHAT THE LATTICE LEAVES OF THE SUN'S RAYS (LeftByTheLattice), against the sun straight overhead: how the sun goes out above the
// horizon under a lattice (sun_light.cpp). Each time a ray crosses the layer once more than overhead's does, the lattice takes another
// tenfold of its thickness, so what is left is ten to the minus (thickness times (crossed - 1)). Nothing is taken with no lattice, or
// from straight overhead; under thickness 1 the rays are about a fiftieth at 20 degrees and gone at 10, as sun_light.h says. So it is
// 0 to 1 at every height and thickness, and never more for a lower sun or a thicker lattice.
static void TestLeftByTheLattice()
{
	FirstWrong inRange;
	FirstWrong untouched;
	FirstWrong tenfolds;
	FirstWrong lower;
	FirstWrong thicker;

	for (int quarter = -4; quarter <= 20; quarter++)
	{
		float const thick = (float)quarter * 0.25f;   // -1 to 5: past both ends of the held thickness
		float before = 1.0f;

		// from past straight overhead down to under the horizon: the sun sinks
		for (int step = 360; step >= -180; step--)
		{
			float const height = (float)step * 0.5f;
			float const left = SunSums::LeftByTheLattice(height, thick);
			double const crossed = (double)SunSums::LatticeCrossed(height);
			double const wanted = pow(10.0, -(double)SunSums::HeldThickness(thick) * (crossed - 1.0));

			inRange.Note(isfinite(left) && left >= 0.0f && left <= 1.0f, "thickness", thick, "height", height);
			untouched.Note((thick > 0.0f && height < 90.0f) || fabsf(left - 1.0f) <= 0.0001f, "thickness", thick, "height", height);
			tenfolds.Note(fabs((double)left - wanted) <= 0.001 * wanted + 1e-9, "thickness", thick, "height", height);
			lower.Note(left <= before * 1.000001f, "thickness", thick, "height", height);
			thicker.Note(SunSums::LeftByTheLattice(height, thick + 0.25f) <= left * 1.000001f, "thickness", thick, "height", height);
			before = left;
		}
	}

	float const at20 = SunSums::LeftByTheLattice(20.0f, 1.0f);

	Check(at20 >= 1.0f / 70.0f && at20 <= 1.0f / 35.0f, "under thickness 1 the rays at 20 degrees are about a fiftieth");
	Check(SunSums::LeftByTheLattice(10.0f, 1.0f) < 0.001f, "and gone at 10 degrees");
	Check(SunSums::LeftByTheLattice(45.0f, NAN) == 1.0f, "a thickness that is no number takes nothing");
	Check(!inRange.any, "LeftByTheLattice is 0 to 1 at every height and thickness", inRange.said);
	Check(!untouched.any, "nothing is taken with no lattice, or from straight overhead", untouched.said);
	Check(!tenfolds.any, "each crossing past overhead's takes a tenfold of the thickness", tenfolds.said);
	Check(!lower.any, "a lower sun is never left more", lower.said);
	Check(!thicker.any, "a thicker lattice never leaves more", thicker.said);
}

// WHICH AIRS ARE LATTICES (AirIsALattice, the game's own test: sun_light.cpp puts the sun out above the horizon only under a lattice,
// and the show's arcs that say FROM UNDER are under one, above). A lattice's shield takes some of the star's light, so it lets less
// than all of some colour through, and any one colour is enough. The lattices are the 30 cargoes sun_light.h names, the pulsar's
// among them; Earth, dust, ice, methane and the thin airs (helium, neon, argon) are none.
static void TestWhichAirsAreLattices()
{
	const char *const lattices[] = { "SODIUM", "POTASSIUM", "BARIUM", "LITHIUM", SunSums::kShieldAir, "COPPER", "STRONTIUM", "CAESIUM", "INDIUM", "CALCIUM",
		"CE-YAG", "SRAL-EU", "RUBY", "CDSE-QDOT", "HAN-PURPLE", "CHLOROPHYLL", "C60-FULLERENE", "TIO2-ZNO", "LN-MOF", "ZNS-PHOSPHOR", "CSI-HFO2",
		"INGAN-ITO", "O-AIRGLOW", "N2-AURORA", "H-ALPHA", "C2-SWAN", "ALO-TRAIL", "S2-FLAME", "BORATE", "K-ALUM-CR" };
	int const latticesNamed = (int)(sizeof(lattices) / sizeof(lattices[0]));
	FirstWrong named;
	FirstWrong oneColour;
	int found = 0;

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		SunSums::Air const &air = SunSums::AirOf(which);
		bool listed = false;

		for (const char *const name : lattices)
		{
			listed = listed || strcmp(NameOrEmpty(air.name), name) == 0;
		}

		found += listed ? 1 : 0;
		named.Note(SunSums::AirIsALattice(air) == listed, "air", which, "a lattice", SunSums::AirIsALattice(air));
	}

	named.Note(found == latticesNamed, "lattices found", found, "of", latticesNamed);

	SunSums::Air whole = SunSums::AirOf(0);

	for (int colour = 0; colour < 3; colour++)
	{
		whole.through[colour] = 1.0f;
	}

	for (int colour = 0; colour < 3; colour++)
	{
		SunSums::Air one = whole;

		one.through[colour] = 0.99f;
		oneColour.Note(SunSums::AirIsALattice(one), "colour", colour, "let through x 100", 99);
	}

	Check(!named.any, "the lattices are the 30 cargoes sun_light.h names, and no other air", named.said);
	Check(!SunSums::AirIsALattice(whole), "an air that lets every colour through whole is no lattice");
	Check(!oneColour.any, "one colour let through less than whole makes a lattice, whichever it is", oneColour.said);
}

static bool SameThree(const float *a, const float *b)
{
	return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

static bool SameThree(const int *a, const int *b)
{
	return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

// Which number of an air first differs from another's: 0 for none, else its place in SunSums::Air (1 the name, 2 through, 3
// lossInOneAir, 4 raysKept, 5 shadeMore, 6 daySky, 7 horizonByDay, 8 horizonAtSunset, 9 glowAtSunset, 10 ring). Every field of
// SunSums::Air is here: one added there must be added here too.
static int AirDiffers(SunSums::Air const &a, SunSums::Air const &b)
{
	bool const same[] =
	{
		a.name == b.name,
		SameThree(a.through, b.through),
		SameThree(a.lossInOneAir, b.lossInOneAir),
		a.raysKept == b.raysKept,
		a.shadeMore == b.shadeMore,
		SameThree(a.daySky, b.daySky),
		SameThree(a.horizonByDay, b.horizonByDay),
		SameThree(a.horizonAtSunset, b.horizonAtSunset),
		SameThree(a.glowAtSunset, b.glowAtSunset),
		a.ring == b.ring,
	};

	for (int field = 0; field < (int)(sizeof(same) / sizeof(same[0])); field++)
	{
		if (!same[field])
		{
			return field + 1;
		}
	}

	return 0;
}

// Whether two airs are nearly the same: every fraction within 0.002, every colour within 1 of 255, the glow and the name the same
static bool AirsNear(SunSums::Air const &a, SunSums::Air const &b)
{
	bool alike = a.name == b.name && fabsf(a.raysKept - b.raysKept) <= 0.002f && fabsf(a.shadeMore - b.shadeMore) <= 0.002f &&
		fabsf(a.ring - b.ring) <= 0.002f && SameThree(a.glowAtSunset, b.glowAtSunset);

	for (int colour = 0; colour < 3; colour++)
	{
		alike = alike && fabsf(a.through[colour] - b.through[colour]) <= 0.002f && fabsf(a.lossInOneAir[colour] - b.lossInOneAir[colour]) <= 0.002f &&
			abs(a.daySky[colour] - b.daySky[colour]) <= 1 && abs(a.horizonByDay[colour] - b.horizonByDay[colour]) <= 1 &&
			abs(a.horizonAtSunset[colour] - b.horizonAtSunset[colour]) <= 1;
	}

	return alike;
}

// Whether a number lies between two others, either way round, with a millionth of room for the rounding of a float
static bool Between(float number, float one, float other)
{
	float const least = (one < other) ? one : other;
	float const most = (one < other) ? other : one;

	return number >= least - 0.000001f && number <= most + 0.000001f;
}

// Whether every number of an air is in its range: what it lets through and keeps 0 to 1, what one air takes and the ring not below 0,
// the sky's colours 0 to 255, and the glow's too, or -1 in its red (the sun's own colour)
static bool AirInRange(SunSums::Air const &air)
{
	bool good = isfinite(air.raysKept) && air.raysKept >= 0.0f && air.raysKept <= 1.0f && isfinite(air.shadeMore) && air.shadeMore >= 0.0f &&
		air.shadeMore <= 1.0f && isfinite(air.ring) && air.ring >= 0.0f;

	for (int colour = 0; colour < 3; colour++)
	{
		good = good && isfinite(air.through[colour]) && air.through[colour] >= 0.0f && air.through[colour] <= 1.0f && isfinite(air.lossInOneAir[colour]) &&
			air.lossInOneAir[colour] >= 0.0f && air.daySky[colour] >= 0 && air.daySky[colour] <= 255 && air.horizonByDay[colour] >= 0 &&
			air.horizonByDay[colour] <= 255 && air.horizonAtSunset[colour] >= 0 && air.horizonAtSunset[colour] <= 255 &&
			((air.glowAtSunset[colour] >= 0 && air.glowAtSunset[colour] <= 255) || (colour == 0 && air.glowAtSunset[0] == -1));
	}

	return good;
}

// THE AIR UNDER A LATTICE OF ANY THICKNESS (AirAtThickness), or under its mirror kind. Thickness 1 is a lattice as its row in the
// airs' table has it, so at 1 every row comes back as it is, number for number. With no thickness asked for, the game takes 1 for
// every star but a point (sun_light.cpp, ThicknessNow; a point's is 2), so under those stars every lattice looks as it did before
// there was a thickness. An air that is no lattice comes back as it is at any thickness, either kind. Under 1 a
// lattice's look is part way from Earth's air to its own (Earth's at 0, with its own name and ring), the glow at sunset its own from a
// half on, and just under 1 meets 1. Past 1 its colour deepens: the light keeps its strongest colour and loses more of the others, the
// sky likewise, and the haze passes fewer rays and fills in more of the shade. The thickness is held (past 3 is 3; under 0, or no
// number, is 0). The mirror kind is a white overcast, with hardly any rays, the shade filled and no ring, whatever the thickness. And
// every number stays in its range.
static void TestTheAirAtThickness()
{
	float const anyThickness[] = { -1.0f, 0.0f, 0.25f, 0.5f, 0.75f, 0.999f, 1.0f, 1.5f, 2.0f, 3.0f, 5.0f, INFINITY, NAN };
	float const underOne[] = { 0.25f, 0.5f, 0.75f };
	float const pastOne[] = { 1.5f, 2.0f, 3.0f };
	float const pastThree[] = { 5.0f, 1e30f, INFINITY };
	float const underNone[] = { -1.0f, -INFINITY, NAN };
	SunSums::Air const &earth = SunSums::AirOf(0);
	FirstWrong asItIs;
	FirstWrong notALattice;
	FirstWrong inRange;
	FirstWrong earthsAtNone;
	FirstWrong partWay;
	FirstWrong glow;
	FirstWrong meets;
	FirstWrong deepens;
	FirstWrong held;
	FirstWrong mirror;
	FirstWrong overcast;

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		SunSums::Air const &air = SunSums::AirOf(which);
		bool const lattice = SunSums::AirIsALattice(air);
		SunSums::Air made;

		SunSums::AirAtThickness(air, 1.0f, false, &made);
		asItIs.Note(AirDiffers(made, air) == 0, "air", which, "first number that differs (its place in Air)", AirDiffers(made, air));

		for (float const thick : anyThickness)
		{
			for (int kind = 0; kind < 2; kind++)
			{
				SunSums::AirAtThickness(air, thick, kind == 1, &made);
				inRange.Note(AirInRange(made), "air (a mirror's + 100)", which + 100 * kind, "thickness", thick);
				notALattice.Note(lattice || AirDiffers(made, air) == 0, "air (a mirror's + 100)", which + 100 * kind, "thickness", thick);
			}
		}

		if (!lattice)
		{
			continue;
		}

		// thickness 0: Earth's air, with the lattice's own name and ring
		SunSums::Air earths = earth;

		earths.name = air.name;
		earths.ring = air.ring;
		SunSums::AirAtThickness(air, 0.0f, false, &made);
		earthsAtNone.Note(AirDiffers(made, earths) == 0, "air", which, "first number that differs (its place in Air)", AirDiffers(made, earths));

		for (float const thick : underOne)
		{
			SunSums::AirAtThickness(air, thick, false, &made);

			bool between = Between(made.raysKept, earth.raysKept, air.raysKept) && Between(made.shadeMore, earth.shadeMore, air.shadeMore);

			for (int colour = 0; colour < 3; colour++)
			{
				between = between && Between(made.through[colour], earth.through[colour], air.through[colour]) &&
					Between(made.lossInOneAir[colour], earth.lossInOneAir[colour], air.lossInOneAir[colour]) &&
					Between((float)made.daySky[colour], (float)earth.daySky[colour], (float)air.daySky[colour]) &&
					Between((float)made.horizonByDay[colour], (float)earth.horizonByDay[colour], (float)air.horizonByDay[colour]) &&
					Between((float)made.horizonAtSunset[colour], (float)earth.horizonAtSunset[colour], (float)air.horizonAtSunset[colour]);
			}

			partWay.Note(between, "air", which, "thickness", thick);
			glow.Note(SameThree(made.glowAtSunset, (thick < 0.5f) ? earth.glowAtSunset : air.glowAtSunset), "air", which, "thickness", thick);
		}

		SunSums::Air atOne;

		SunSums::AirAtThickness(air, 0.999f, false, &made);
		SunSums::AirAtThickness(air, 1.0f, false, &atOne);
		meets.Note(AirsNear(made, atOne), "air", which, "thickness", 0.999);

		// past 1: each step thicker lets no colour through more and makes no sky colour brighter, and the strongest of each is kept
		float strongest = 0.0f;
		int strongestSky = 0;
		int strongestHorizon = 0;

		for (int colour = 0; colour < 3; colour++)
		{
			strongest = (air.through[colour] > strongest) ? air.through[colour] : strongest;
			strongestSky = (air.daySky[colour] > strongestSky) ? air.daySky[colour] : strongestSky;
			strongestHorizon = (air.horizonByDay[colour] > strongestHorizon) ? air.horizonByDay[colour] : strongestHorizon;
		}

		for (float const thick : pastOne)
		{
			SunSums::Air thinner;

			SunSums::AirAtThickness(air, thick, false, &made);
			SunSums::AirAtThickness(air, thick - 0.5f, false, &thinner);

			bool deeper = made.raysKept <= air.raysKept && made.shadeMore >= air.shadeMore;

			for (int colour = 0; colour < 3; colour++)
			{
				deeper = deeper && made.through[colour] <= thinner.through[colour] && made.daySky[colour] <= thinner.daySky[colour] &&
					made.horizonByDay[colour] <= thinner.horizonByDay[colour] && (air.through[colour] != strongest || made.through[colour] == strongest) &&
					(air.daySky[colour] != strongestSky || made.daySky[colour] == strongestSky) &&
					(air.horizonByDay[colour] != strongestHorizon || made.horizonByDay[colour] == strongestHorizon);
			}

			deepens.Note(deeper, "air", which, "thickness", thick);
		}

		SunSums::Air atThree;
		SunSums::Air atNone;

		SunSums::AirAtThickness(air, 3.0f, false, &atThree);
		SunSums::AirAtThickness(air, 0.0f, false, &atNone);

		for (float const thick : pastThree)
		{
			SunSums::AirAtThickness(air, thick, false, &made);
			held.Note(AirDiffers(made, atThree) == 0, "air", which, "thickness", thick);
		}

		for (float const thick : underNone)
		{
			SunSums::AirAtThickness(air, thick, false, &made);
			held.Note(AirDiffers(made, atNone) == 0, "air", which, "thickness", thick);
		}

		// the mirror kind
		SunSums::Air mirrorAtOne;

		SunSums::AirAtThickness(air, 1.0f, true, &mirrorAtOne);

		for (float const thick : anyThickness)
		{
			SunSums::AirAtThickness(air, thick, true, &made);
			mirror.Note(AirDiffers(made, mirrorAtOne) == 0, "air", which, "thickness", thick);
		}

		// white: a little of the cargo's colour in the light, and a pale sky, its colours close together
		bool white = mirrorAtOne.raysKept <= 0.05f && mirrorAtOne.shadeMore == 1.0f && mirrorAtOne.ring == 0.0f;
		int palest = 255;
		int brightest = 0;

		for (int colour = 0; colour < 3; colour++)
		{
			white = white && mirrorAtOne.through[colour] >= 0.85f;
			palest = (mirrorAtOne.daySky[colour] < palest) ? mirrorAtOne.daySky[colour] : palest;
			brightest = (mirrorAtOne.daySky[colour] > brightest) ? mirrorAtOne.daySky[colour] : brightest;
		}

		overcast.Note(white && palest >= 140 && brightest - palest <= 90, "air", which, "its day sky's darkest colour", palest);
	}

	Check(!asItIs.any, "at thickness 1, a lattice as its row has it, every row of the airs' table comes back as it is", asItIs.said);
	Check(!notALattice.any, "an air that is no lattice comes back as it is at any thickness, either kind", notALattice.said);
	Check(!inRange.any, "every number of the air made is in its range at any thickness, either kind", inRange.said);
	Check(!earthsAtNone.any, "at thickness 0 a lattice's air is Earth's, with its own name and ring", earthsAtNone.said);
	Check(!partWay.any, "under 1 every number is part way from Earth's to the lattice's own", partWay.said);
	Check(!glow.any, "the glow at sunset is Earth's under a half, the lattice's own from a half", glow.said);
	Check(!meets.any, "just under 1 meets 1", meets.said);
	Check(!deepens.any, "past 1 the colour deepens: the strongest kept, the others less, fewer rays and more of the shade filled", deepens.said);
	Check(!held.any, "the thickness is held: past 3 is 3, under 0 or no number is 0", held.said);
	Check(!mirror.any, "the mirror kind is the same whatever the thickness", mirror.said);
	Check(!overcast.any, "the mirror kind is a white overcast: hardly any rays, the shade filled, no ring, a pale sky", overcast.said);
}

// ---- The sky and the light, at every height of the sun

// SkyLook's own numbers: the first four lines of four (lightSun.psh c11 to c14). The lines after them are written by sun_light.cpp
// after it: the fifth (c15) the way a pulsar's jets point, the sixth (c16) the lattice's thickness for its haze, the seventh and
// eighth (c17, c18) the clouds' two ways across the ground and how far they have drifted, and the ninth (c19) how the sky is drawn:
// which kind of bank, the second ring, and how far the banks made in the shader have drifted
static int const kSkyLooksOwn = 4 * 4;

// From 90 degrees under the horizon to 90 over it, every half degree, under every air: with a black star, a white one, one as strong as
// SUN allows (300 percent), single colours and a faint one. Nothing may come out as no number at all (a division by 0, say), or out of
// its range.
static void TestTheSkyAtEveryHeight()
{
	float const stars[][3] = { { 0, 0, 0 }, { 1, 1, 1 }, { 3, 3, 3 }, { 1, 0, 0 }, { 0, 0, 1 }, { 0.001f, 0, 0 } };
	int const suns[][3] = { { 0, 0, 0 }, { 255, 255, 255 }, { 255, 0, 0 }, { 0, 0, 255 }, { 1, 0, 0 } };
	FirstWrong twilight;
	FirstWrong twilightFalls;
	FirstWrong direct;
	FirstWrong shade;
	FirstWrong left;
	FirstWrong leftUnder;
	FirstWrong sky;
	FirstWrong look;
	FirstWrong fifth;
	float twilightBefore = 0.0f;

	for (int step = -180; step <= 180; step++)
	{
		float const height = (float)step * 0.5f;
		float const dusk = SunSums::Twilight(height);
		float const rays = SunSums::DirectLeft(height);
		float const shadeShare = SunSums::ShadeShare(height);

		twilight.Note(isfinite(dusk) && dusk >= 0.0f && dusk <= 1.0f, "height", height, "x 1000", dusk * 1000.0);
		twilightFalls.Note(dusk >= twilightBefore - 1e-6f, "height", height, "x 1000", dusk * 1000.0);
		direct.Note(isfinite(rays) && rays >= 0.0f && rays <= 1.0f, "height", height, "x 1000", rays * 1000.0);
		shade.Note(isfinite(shadeShare) && shadeShare >= 0.0f, "height", height, "x 1000", shadeShare * 1000.0);
		twilightBefore = dusk;

		for (int which = 0; which < SunSums::kAirs; which++)
		{
			SunSums::Air const &air = SunSums::AirOf(which);
			float kept[3];

			float onTheHorizon[3];

			SunSums::LeftByTheAir(height, air.lossInOneAir, kept);
			SunSums::LeftByTheAir(0.0f, air.lossInOneAir, onTheHorizon);

			for (int colour = 0; colour < 3; colour++)
			{
				left.Note(isfinite(kept[colour]) && kept[colour] > 0.0f && kept[colour] <= 1.0f, "height", height, "air", which);

				// a sun under the horizon is seen through as much air as one on it: the glow round a sun just set stays as red as at
				// sunset (SkyLook), and doesn't turn white
				leftUnder.Note(height >= 0.0f || kept[colour] == onTheHorizon[colour], "height", height, "air", which);
			}

			for (auto const &colours : suns)
			{
				SunSums::Sun const sun = { 0, 37, 100, colours[0], colours[1], colours[2] };
				int overhead[3] = { -1, -1, -1 };

				SunSums::SkyUnder(sun, height, air.daySky, overhead);

				for (int colour = 0; colour < 3; colour++)
				{
					sky.Note(overhead[colour] >= 0 && overhead[colour] <= 255, "height", height, "air", which);
				}

				for (auto const &star : stars)
				{
					float numbers[SunSums::kSkyLookNumbers];

					for (float &number : numbers)
					{
						number = NAN;
					}

					SunSums::SkyLook(air, star, height, overhead, numbers);

					// the first three are which way is up, which the caller fills in
					for (int at = 3; at < kSkyLooksOwn && at < SunSums::kSkyLookNumbers; at++)
					{
						look.Note(isfinite(numbers[at]) && numbers[at] >= 0.0f, "height", height, "air", which);
					}

					// and the lines after its own, the jets', the lattice's, the clouds' and how the sky is drawn, are the caller's:
					// SkyLook leaves them as they were
					for (int at = kSkyLooksOwn; at < SunSums::kSkyLookNumbers; at++)
					{
						fifth.Note(isnan(numbers[at]), "height", height, "number", at);
					}
				}
			}
		}
	}

	Check(!twilight.any, "Twilight is 0 to 1 at every height", twilight.said);
	Check(!twilightFalls.any, "Twilight never falls as the sun rises", twilightFalls.said);
	Check(!direct.any, "DirectLeft is 0 to 1 at every height", direct.said);
	Check(!shade.any, "ShadeShare is a number and not below 0 at every height", shade.said);
	Check(!left.any, "LeftByTheAir leaves more than 0 and at most all of each colour, at every height, under every air", left.said);
	Check(!leftUnder.any, "LeftByTheAir under the horizon leaves what it leaves on the horizon, under every air", leftUnder.said);
	Check(!sky.any, "SkyUnder gives 0 to 255 at every height, under every air, for every sun", sky.said);
	Check(!look.any, "SkyLook gives numbers not below 0 at every height, under every air, for every star", look.said);
	Check(!fifth.any, "SkyLook leaves the lines after its own (the jets, the lattice, the clouds, how the sky is drawn) to the caller",
		fifth.said);
	Check(SunSums::kSkyLookNumbers >= kSkyLooksOwn + 24, "the sky's look has room for the lines sun_light.cpp writes after it: its numbers 16 to 39");
}

// A BLACK HOLE'S GAS (sun_light.h, A BLACK HOLE FOR A SUN; added 2026-12-06 for the AvP port). How far the gas has turned is the
// clock's remainder over one turn: 0 at the start of each turn, half way at half a turn, under 1 at the last millisecond, and exactly 0
// again a whole turn on, however long the clock has run (the machine's clock counts milliseconds since it started, so it can be very
// large). And the gas turns no faster than a pulsar may flash, so a ring with one bright side brightens and dims at most twice a second.
// THE SKY A LEVEL CHOSE (sun_light.h, SkyKeeper): the order every read keeps, GiveBack then (with a sky of its own) Keep and the level's
// choices put on, run over three levels: one with a sky, one with another, one with none.
static SunSums::SkyChoices SkyWith(int air, int pulsarTurns, bool hole, unsigned long long dayStartedAt)
{
	SunSums::SkyChoices sky = {};

	sky.sun = SunSums::HumanSun();
	sky.direction = 242.0f;
	sky.height = 37.0f;
	sky.dayLatitude = 32;
	sky.dayStartedAt = dayStartedAt;
	sky.showArc = -1;
	sky.air = air;
	sky.latticeThick = -1.0f;
	sky.dots = -1;
	sky.skyLeft = 1.0f;
	sky.pulsarTurns = pulsarTurns;
	sky.hole = hole;
	sky.jetsLook = 1;
	sky.banksLook = 1;
	return sky;
}

static bool SameSky(SunSums::SkyChoices const &a, SunSums::SkyChoices const &b)
{
	return a.sun.direction == b.sun.direction && a.sun.height == b.sun.height && a.sun.strength == b.sun.strength && a.sun.red == b.sun.red
		&& a.sun.green == b.sun.green && a.sun.blue == b.sun.blue && a.direction == b.direction && a.height == b.height
		&& a.daySeconds == b.daySeconds && a.dayLatitude == b.dayLatitude && a.dayStartMinutes == b.dayStartMinutes
		&& a.dayStartedAt == b.dayStartedAt && a.showRuns == b.showRuns && a.showArc == b.showArc && a.air == b.air
		&& a.latticeThick == b.latticeThick && a.latticeMirror == b.latticeMirror && a.dots == b.dots && a.skyLeft == b.skyLeft
		&& a.pulsarTurns == b.pulsarTurns && a.hole == b.hole && a.jetsLook == b.jetsLook && a.banksLook == b.banksLook && a.label == b.label;
}

static void TestTheSkyKept()
{
	SunSums::SkyKeeper keeper;
	SunSums::SkyChoices const asLaunched = SkyWith(0, 0, false, 1234ULL);   // the sky as the launch words and the console left it
	SunSums::SkyChoices live = asLaunched;

	Check(!keeper.GiveBack(&live) && SameSky(live, asLaunched) && !keeper.Kept(), "the first level's read gives nothing back: no level chose a sky yet");

	// level 1 has a sky of its own: what was there is kept, then its choices go on
	Check(keeper.Keep(live) && keeper.Kept(), "a level with a sky of its own keeps the sky before it");
	live = SkyWith(4, 0, true, 5678ULL);

	// a second Keep while one is kept (a read that forgot its GiveBack) keeps nothing new: the level's own sky is never the one kept
	Check(!keeper.Keep(live), "a second Keep keeps nothing new");

	// level 2 has another sky: level 1's is taken off first, then the sky before level 1 is kept again, and level 2's goes on
	Check(keeper.GiveBack(&live) && SameSky(live, asLaunched) && !keeper.Kept(), "the next read gives back the sky as it was before the last level's, whole");
	Check(keeper.Keep(live), "and keeps it again for a level with a sky of its own");
	live = SkyWith(7, 20, false, 9999ULL);

	// level 3 has none: level 2's is taken off, nothing is kept, and the level plays with the sky as launched
	Check(keeper.GiveBack(&live) && SameSky(live, asLaunched), "a level with no sky after two with one plays with the sky as it was before both");
	Check(!keeper.Kept() && !keeper.GiveBack(&live) && SameSky(live, asLaunched), "and the read after it gives nothing back");

	// the editor's read again of a level's sky: GiveBack, Keep, put on, as a load does, so a choice taken out in the editor leaves the sky
	// as it was before the level
	keeper.Keep(live);
	live = SkyWith(3, 0, false, 1ULL);
	Check(keeper.GiveBack(&live) && SameSky(live, asLaunched), "a read again gives back the sky before the level before it puts the level's on again");
}

static void TestTheHolesGas()
{
	unsigned long long const oneTurn = 60000ULL / (unsigned long long)SunSums::kHoleTurnsAMinute;
	unsigned long long const starts[] = { 0ULL, oneTurn * 7ULL, oneTurn * 1000003ULL, (18446744073709551615ULL / oneTurn - 1ULL) * oneTurn };
	FirstWrong inRange;
	FirstWrong rounds;
	FirstWrong grows;

	for (unsigned long long start : starts)
	{
		float before = -1.0f;

		for (unsigned long long into = 0; into < oneTurn; into += 7)
		{
			float const turned = SunSums::HoleTurnedAt(start + into);

			inRange.Note(turned >= 0.0f && turned < 1.0f, "ms into the turn", (double)into, "turned", turned);
			grows.Note(turned > before, "ms into the turn", (double)into, "turned", turned);
			before = turned;
		}

		float const last = SunSums::HoleTurnedAt(start + oneTurn - 1ULL);

		inRange.Note(last >= 0.0f && last < 1.0f, "the last ms of a turn", (double)(oneTurn - 1ULL), "turned", last);
		rounds.Note(SunSums::HoleTurnedAt(start) == 0.0f && SunSums::HoleTurnedAt(start + oneTurn) == 0.0f, "a turn from", (double)start, "turned",
			SunSums::HoleTurnedAt(start + oneTurn));
		rounds.Note(fabsf(SunSums::HoleTurnedAt(start + oneTurn / 2ULL) - 0.5f) < 1.0e-6f, "half a turn from", (double)start, "turned",
			SunSums::HoleTurnedAt(start + oneTurn / 2ULL));
	}

	Check(!inRange.any, "a black hole's gas has turned 0 to under 1, the last millisecond of a turn and a clock near its end too", inRange.said);
	Check(!rounds.any, "it is 0 at the start of a turn, half way at half a turn, and exactly 0 again a whole turn on", rounds.said);
	Check(!grows.any, "and it only grows through a turn", grows.said);
	Check(SunSums::kHoleTurnsAMinute >= 1 && SunSums::kHoleTurnsAMinute <= SunSums::kMostPulsarTurns,
		"the gas turns at least once a minute, and no faster than a pulsar may flash");
}

// THE SKY UNDER A LATTICE OF ANY THICKNESS. sun_light.cpp hands the sky's sums the air AirAtThickness makes, not the table's row, so
// as for the table's own airs (above), LeftByTheAir, SkyUnder and SkyLook give numbers in their ranges under every lattice at every
// thickness, and under its mirror, at every whole degree of the sun from 90 under the horizon to 90 over it.
static void TestTheSkyUnderAnyThickness()
{
	float const thicknesses[] = { 0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f };
	int const kinds = (int)(sizeof(thicknesses) / sizeof(thicknesses[0])) + 1;   // the last, the mirror
	float const star[3] = { 1.0f, 1.0f, 1.0f };
	SunSums::Sun const sun = { 0, 37, 100, 255, 255, 255 };
	FirstWrong wrong;

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		if (!SunSums::AirIsALattice(SunSums::AirOf(which)))
		{
			continue;
		}

		for (int kind = 0; kind < kinds; kind++)
		{
			bool const mirror = kind == kinds - 1;
			SunSums::Air made;

			SunSums::AirAtThickness(SunSums::AirOf(which), mirror ? 1.0f : thicknesses[kind], mirror, &made);

			for (int height = -90; height <= 90; height++)
			{
				float kept[3] = { -1.0f, -1.0f, -1.0f };
				int overhead[3] = { -1, -1, -1 };
				float numbers[SunSums::kSkyLookNumbers] = {};
				bool good = true;

				SunSums::LeftByTheAir((float)height, made.lossInOneAir, kept);
				SunSums::SkyUnder(sun, (float)height, made.daySky, overhead);
				SunSums::SkyLook(made, star, (float)height, overhead, numbers);

				for (int colour = 0; colour < 3; colour++)
				{
					good = good && isfinite(kept[colour]) && kept[colour] > 0.0f && kept[colour] <= 1.0f && overhead[colour] >= 0 && overhead[colour] <= 255;
				}

				for (int at = 3; at < kSkyLooksOwn && at < SunSums::kSkyLookNumbers; at++)
				{
					good = good && isfinite(numbers[at]) && numbers[at] >= 0.0f;
				}

				wrong.Note(good, "air (its mirror's + 100)", which + (mirror ? 100 : 0), "height x 10 + the thickness kind", height * 10.0 + kind);
			}
		}
	}

	Check(!wrong.any, "the sky and the light under a lattice of any thickness, or its mirror, stay in range at every height", wrong.said);
}

// THE DISC IS NEVER FADED AS A WHOLE (sun_light.h SkyLook, ruled 2026-12-06: "no alpha on the stars ... the last bright spot is
// bright until the last minute"). SkyLook's disc line, its numbers 12 to 14, no longer falls with DirectLeft. A disc drawn on top of the
// sky and dimmed as a whole turns see-through, so the disc takes the air's reddening as a change of colour: each colour is the star's,
// times the air's raysKept, times what the air leaves of that colour against the colour it leaves most of, times that most to the
// power kDiscDimsLow (only a little of the loss). At every tenth of a degree from 6 under the horizon to straight overhead, under every
// air of the table and every lattice at thickness 0, 1.5 and 3 and its mirror, for every kind of star and some made up:
//   - the disc is that sum, in every colour;
//   - its hue is what the air leaves of the star, each colour against the one it leaves most of;
//   - it is never brighter than the star through the air's raysKept, and never 0 above the horizon for a star with any light;
//   - under the horizon it is as it is on the horizon: what hides it there is the ground, in the shader (sunPass.fxh, NO FADE ON THE STAR), not this sum.
// And our sun through Earth's air keeps at least a third of its brightness on the horizon (0.48 now; the faded disc kept a twentieth).
static void TestTheDiscIsNeverFaded()
{
	float stars[SunSums::kStars + 6][3] = { { 1, 1, 1 }, { 3, 3, 3 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0.001f, 0, 0 } };
	int const starsMade = SunSums::kStars + 6;
	SunSums::Air airs[SunSums::kAirs * 5];
	int airsMade = 0;
	FirstWrong sum;
	FirstWrong hue;
	FirstWrong notBrighter;
	FirstWrong neverOut;
	FirstWrong underTheHorizon;

	for (int which = 0; which < SunSums::kStars; which++)
	{
		SunSums::Star const &kind = SunSums::StarNumber(which);

		stars[6 + which][0] = (float)kind.red / 255.0f;
		stars[6 + which][1] = (float)kind.green / 255.0f;
		stars[6 + which][2] = (float)kind.blue / 255.0f;
	}

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		SunSums::Air const &air = SunSums::AirOf(which);

		airs[airsMade++] = air;

		if (SunSums::AirIsALattice(air))
		{
			SunSums::AirAtThickness(air, 0.0f, false, &airs[airsMade++]);
			SunSums::AirAtThickness(air, 1.5f, false, &airs[airsMade++]);
			SunSums::AirAtThickness(air, 3.0f, false, &airs[airsMade++]);
			SunSums::AirAtThickness(air, 1.0f, true, &airs[airsMade++]);
		}
	}

	for (int step = -60; step <= 900; step++)
	{
		float const height = (float)step * 0.1f;

		for (int which = 0; which < airsMade; which++)
		{
			SunSums::Air const &air = airs[which];
			int const overhead[3] = { 0, 0, 0 };
			float left[3];

			SunSums::LeftByTheAir(height, air.lossInOneAir, left);

			float mostLeft = (left[0] > left[1]) ? left[0] : left[1];

			mostLeft = (left[2] > mostLeft) ? left[2] : mostLeft;

			for (int kind = 0; kind < starsMade; kind++)
			{
				float const *const star = stars[kind];
				float look[SunSums::kSkyLookNumbers] = {};
				float onTheHorizon[SunSums::kSkyLookNumbers] = {};
				float discLargest = 0.0f;
				float starLargest = 0.0f;
				float leftLargest = 0.0f;

				SunSums::SkyLook(air, star, height, overhead, look);
				SunSums::SkyLook(air, star, 0.0f, overhead, onTheHorizon);

				for (int colour = 0; colour < 3; colour++)
				{
					float const disc = look[12 + colour];
					float const wanted = star[colour] * air.raysKept * (left[colour] / mostLeft) * powf(mostLeft, SunSums::kDiscDimsLow);

					sum.Note(isfinite(disc) && fabsf(disc - wanted) <= 1e-6f + 1e-4f * wanted, "height", height, "air x 100 + star", which * 100 + kind);
					notBrighter.Note(disc <= star[colour] * air.raysKept * 1.0001f, "height", height, "air x 100 + star", which * 100 + kind);
					underTheHorizon.Note(height >= 0.0f || disc == onTheHorizon[12 + colour], "height", height, "air x 100 + star", which * 100 + kind);
					discLargest = (disc > discLargest) ? disc : discLargest;
					starLargest = (star[colour] > starLargest) ? star[colour] : starLargest;
					leftLargest = (star[colour] * left[colour] > leftLargest) ? star[colour] * left[colour] : leftLargest;
				}

				neverOut.Note(height < 0.0f || starLargest <= 0.0f || discLargest > 0.0f, "height", height, "air x 100 + star", which * 100 + kind);

				for (int colour = 0; colour < 3 && discLargest > 0.0f && leftLargest > 0.0f; colour++)
				{
					float const shown = look[12 + colour] / discLargest;
					float const wanted = star[colour] * left[colour] / leftLargest;

					hue.Note(fabsf(shown - wanted) <= 1e-4f,"height", height, "air x 100 + star", which * 100 + kind);
				}
			}
		}
	}

	// our sun through Earth's air, straight overhead and on the horizon
	float sun[3] = { 0, 0, 0 };
	float discOverhead = 0.0f;
	float discOnTheHorizon = 0.0f;

	for (int which = 0; which < SunSums::kStars; which++)
	{
		SunSums::Star const &kind = SunSums::StarNumber(which);

		if (strcmp(NameOrEmpty(kind.name), "G, OUR SUN") == 0)
		{
			sun[0] = (float)kind.red / 255.0f;
			sun[1] = (float)kind.green / 255.0f;
			sun[2] = (float)kind.blue / 255.0f;
		}
	}

	{
		int const overhead[3] = { 0, 0, 0 };
		float high[SunSums::kSkyLookNumbers] = {};
		float low[SunSums::kSkyLookNumbers] = {};

		SunSums::SkyLook(SunSums::AirOf(0), sun, 90.0f, overhead, high);
		SunSums::SkyLook(SunSums::AirOf(0), sun, 0.0f, overhead, low);

		for (int colour = 0; colour < 3; colour++)
		{
			discOverhead = (high[12 + colour] > discOverhead) ? high[12 + colour] : discOverhead;
			discOnTheHorizon = (low[12 + colour] > discOnTheHorizon) ? low[12 + colour] : discOnTheHorizon;
		}
	}

	Check(airsMade > SunSums::kAirs, "the disc's rows run under the lattices made at other thicknesses too");
	Check(!sum.any, "the disc is the star times raysKept times what the air leaves against its most, times that most to kDiscDimsLow", sum.said);
	Check(!hue.any, "the disc's hue is what the air leaves of the star, each colour against the one it leaves most of", hue.said);
	Check(!notBrighter.any, "the disc is never brighter than the star through the air's raysKept", notBrighter.said);
	Check(!neverOut.any, "the disc of a star with any light is never 0 above the horizon, under any air", neverOut.said);
	Check(!underTheHorizon.any, "under the horizon the disc is as it is on the horizon: the ground hides it, not the sum", underTheHorizon.said);
	Check(discOverhead > 0.0f && discOnTheHorizon >= discOverhead / 3.0f, "our sun through Earth's air keeps a third of its disc on the horizon");
}

// ---- What a lattice's cargo does besides its colour

// A cargo that does nothing: no share of any effect, no thickness of its own to bear, and no second ring
static bool DoesNothing(SunSums::CargoEffects const &row)
{
	return row.ownLight == 0.0f && row.iridescence == 0.0f && row.sparkle == 0.0f && row.acrossSky == 0.0f && row.afterglow == 0.0f &&
		row.bears == 0.0f && row.secondRing == 0.0f;
}

static bool AShare(float share)
{
	return isfinite(share) && share >= 0.0f && share <= 1.0f;
}

// THE CARGO LIST (sun_light.h, WHAT A CARGO DOES BESIDES ITS COLOUR). Each of its kCargoes rows has a name of its own, which EffectsOf
// finds it by, and that name is an air's: the list goes by the air's name, so a row named for no air does nothing anywhere. Each share
// is 0 to 1, as the sky's fill and the shader take it. The thickness a cargo bears is 0 to kThickestLattice, the thickest the
// lattice's sums are made for (ThicknessNow hands it on as it is), and its second ring is 1 or 0, a ring or none. A number outside
// the list, no name, an empty one and a name not in the list all get the one row that does nothing, and so does every air the game
// had before the compounds (ruled 2026-12-06: "our current are baseline"), so their skies stay as they were.
static void TestTheCargoList()
{
	const char *const baseline[] = { "EARTH", "DUST", "ICE", "METHANE", "HELIUM", "NEON", "ARGON", "SODIUM", "POTASSIUM", "BARIUM", "LITHIUM",
		SunSums::kShieldAir, "COPPER", "STRONTIUM", "CAESIUM", "INDIUM", "CALCIUM" };
	const char *const strangers[] = { nullptr, "", "NO SUCH AIR" };
	int const outside[] = { -1, SunSums::kCargoes, SunSums::kCargoes + 1, INT_MIN, INT_MAX };
	SunSums::CargoEffects const &none = SunSums::CargoOf(-1);
	FirstWrong named;
	FirstWrong shares;
	FirstWrong bears;
	FirstWrong rings;
	FirstWrong twice;
	FirstWrong itself;
	FirstWrong anAir;
	FirstWrong nothing;
	FirstWrong plain;
	bool allNamed = true;

	for (int which = 0; which < SunSums::kCargoes; which++)
	{
		SunSums::CargoEffects const &row = SunSums::CargoOf(which);
		bool const hasName = row.air && *row.air;

		named.Note(hasName, "cargo", which, "of", SunSums::kCargoes);
		shares.Note(AShare(row.ownLight) && AShare(row.iridescence) && AShare(row.sparkle) && AShare(row.acrossSky) && AShare(row.afterglow),
			"cargo", which, "of", SunSums::kCargoes);
		bears.Note(row.bears >= 0.0f && row.bears <= SunSums::kThickestLattice, "cargo", which, "bears x 100", row.bears * 100.0);
		rings.Note(row.secondRing == 0.0f || row.secondRing == 1.0f, "cargo", which, "second ring x 100", row.secondRing * 100.0);
		allNamed = allNamed && hasName;
	}

	// EffectsOf compares every row's name with the one asked for, so it is asked only once every row has a name: a row with none would
	// hand strcmp no string at all
	if (allNamed)
	{
		for (int which = 0; which < SunSums::kCargoes; which++)
		{
			SunSums::CargoEffects const &row = SunSums::CargoOf(which);
			bool isAnAir = false;

			for (int other = which + 1; other < SunSums::kCargoes; other++)
			{
				twice.Note(strcmp(row.air, SunSums::CargoOf(other).air) != 0, "cargo", which, "and cargo", other);
			}

			for (int air = 0; air < SunSums::kAirs; air++)
			{
				isAnAir = isAnAir || strcmp(NameOrEmpty(SunSums::AirOf(air).name), row.air) == 0;
			}

			itself.Note(&SunSums::EffectsOf(row.air) == &row, "cargo", which, "of", SunSums::kCargoes);
			anAir.Note(isAnAir, "cargo", which, "of", SunSums::kCargoes);
		}

		for (int which = 0; which < (int)(sizeof(strangers) / sizeof(strangers[0])); which++)
		{
			nothing.Note(&SunSums::EffectsOf(strangers[which]) == &none, "name (0 none, 1 empty, 2 not in the list)", which, "of", 3);
		}

		for (int which = 0; which < (int)(sizeof(baseline) / sizeof(baseline[0])); which++)
		{
			bool isAnAir = false;

			for (int air = 0; air < SunSums::kAirs; air++)
			{
				isAnAir = isAnAir || strcmp(NameOrEmpty(SunSums::AirOf(air).name), baseline[which]) == 0;
			}

			plain.Note(isAnAir && &SunSums::EffectsOf(baseline[which]) == &none, "air before the compounds", which, "an air", isAnAir);
		}
	}

	for (int which = 0; which < (int)(sizeof(outside) / sizeof(outside[0])); which++)
	{
		nothing.Note(&SunSums::CargoOf(outside[which]) == &none, "number", outside[which], "of", SunSums::kCargoes);
	}

	Check(SunSums::kCargoes > 0 && allNamed && !named.any, "every row of the cargo list has a name", named.said);
	Check(!shares.any, "every share in the cargo list is 0 to 1", shares.said);
	Check(!bears.any, "every cargo bears a thickness of 0 to kThickestLattice, the thickest the lattice's sums are made for", bears.said);
	Check(!rings.any, "every cargo's second ring is 1 or 0: a ring or none", rings.said);
	Check(allNamed && !twice.any, "no name is in the cargo list twice", twice.said);
	Check(allNamed && !itself.any, "EffectsOf finds every row of the cargo list by its own name", itself.said);
	Check(allNamed && !anAir.any, "every name in the cargo list is an air's, so every row does something somewhere", anAir.said);
	Check(!nothing.any && DoesNothing(none) && none.air && !*none.air,
		"no name, an empty one, one not in the list and a number outside it all get the cargo that does nothing", nothing.said);
	Check(allNamed && !plain.any, "the airs the game had before the compounds do nothing besides their colour", plain.said);
}

// WHAT THE CARGO ADDS TO THE SKY (sun_light.h, CargoShows and SkyWithCargo; SunLight_SkyFill fills the sky with them, then flashes it
// under a pulsar). How much of a cargo shows: none with no lattice, under the mirror kind, or at a thickness of 0, under 0 or no number;
// the thickness itself up to 1; all of it past 1. The sky with a cargo, at every half degree of the star from 90 over the horizon to 90
// under it, under every air, for every row of the list, the row that does nothing and two made up (all own light; all afterglow), at
// four shares shown, with every kind of star and some made up:
//   - every colour is 0 to 255, and never brighter than the air's day sky;
//   - with nothing shown, or a cargo that does nothing, it is SkyUnder's sky exactly;
//   - all own light, all shown, gives the sky of a white star as bright as the star's brightest colour;
//   - the afterglow only ever brightens the sky, and is afterglow x shown x kAfterglowBright of the day sky while the star is up,
//     less as it sinks under the horizon: a floor at every height, which shows only where the sky without it is darker, near dusk;
//   - the sky never brightens as the star sinks, and never as it crosses the horizon (ruled 2026-12-06: no jump at sunset);
//   - a full afterglow is kAfterglowBright of the day sky as the star sets, and half of that kAfterglowLasts degrees under (sun_light.h,
//     A GLOWING AIR'S LONG TAIL).
static void TestTheSkyWithCargo()
{
	float const odd[] = { NAN, INFINITY, -INFINITY, 3e38f, -3e38f };
	float const oddShown[] = { 0.0f, 1.0f, 0.0f, 1.0f, 0.0f };
	float const shown[] = { 0.0f, 0.25f, 0.5f, 1.0f };
	int suns[SunSums::kStars + 5][3] = { { 255, 255, 255 }, { 0, 0, 0 }, { 255, 0, 0 }, { 0, 0, 255 }, { 1, 0, 0 } };
	SunSums::CargoEffects rows[SunSums::kCargoes + 3];
	int rowsMade = 0;
	FirstWrong held;
	FirstWrong noLattice;
	FirstWrong range;
	FirstWrong asSkyUnder;
	FirstWrong ownLight;
	FirstWrong glowFloor;
	FirstWrong sinking;
	FirstWrong crossing;
	FirstWrong starts;
	FirstWrong third;

	for (int step = -500; step <= 500; step++)
	{
		float const thick = (float)step * 0.01f;
		float const wanted = (thick <= 0.0f) ? 0.0f : (thick >= 1.0f) ? 1.0f : thick;
		float const asLattice = SunSums::CargoShows(true, false, thick);

		held.Note(asLattice == wanted, "thickness x 100", step, "shown x 1000", asLattice * 1000.0);
		noLattice.Note(SunSums::CargoShows(false, false, thick) == 0.0f && SunSums::CargoShows(true, true, thick) == 0.0f &&
			SunSums::CargoShows(false, true, thick) == 0.0f, "thickness x 100", step, "of", 500);
	}

	for (int which = 0; which < (int)(sizeof(odd) / sizeof(odd[0])); which++)
	{
		float const asLattice = SunSums::CargoShows(true, false, odd[which]);

		held.Note(asLattice == oddShown[which], "odd thickness (0 no number, 1 and 2 endless, 3 and 4 the largest)", which, "shown x 1000", asLattice * 1000.0);
		noLattice.Note(SunSums::CargoShows(false, false, odd[which]) == 0.0f && SunSums::CargoShows(true, true, odd[which]) == 0.0f, "odd thickness", which, "of", 5);
	}

	for (int which = 0; which < SunSums::kStars; which++)
	{
		SunSums::Star const &kind = SunSums::StarNumber(which);

		suns[5 + which][0] = kind.red;
		suns[5 + which][1] = kind.green;
		suns[5 + which][2] = kind.blue;
	}

	for (int which = 0; which < SunSums::kCargoes; which++)
	{
		rows[rowsMade++] = SunSums::CargoOf(which);
	}

	rows[rowsMade++] = SunSums::CargoOf(-1);
	rows[rowsMade++] = { "ALL OWN LIGHT", 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	rows[rowsMade++] = { "ALL AFTERGLOW", 0.0f, 0.0f, 0.0f, 0.0f, 1.0f };

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		SunSums::Air const &air = SunSums::AirOf(which);

		for (int row = 0; row < rowsMade; row++)
		{
			SunSums::CargoEffects noAfterglow = rows[row];

			noAfterglow.afterglow = 0.0f;

			for (int shareAt = 0; shareAt < (int)(sizeof(shown) / sizeof(shown[0])); shareAt++)
			{
				float const share = shown[shareAt];

				for (int sun = 0; sun < SunSums::kStars + 5; sun++)
				{
					int const *const colours = suns[sun];
					SunSums::Sun const star = { 0, 37, 100, colours[0], colours[1], colours[2] };
					int largest = (colours[0] > colours[1]) ? colours[0] : colours[1];

					largest = (colours[2] > largest) ? colours[2] : largest;

					SunSums::Sun const white = { 0, 37, 100, largest, largest, largest };
					int higher[3] = { 0, 0, 0 };

					for (int step = 180; step >= -180; step--)
					{
						float const height = (float)step * 0.5f;
						int sky[3] = { -1, -1, -1 };
						int plain[3] = { -1, -1, -1 };
						int noGlow[3] = { -1, -1, -1 };
						int whiteSky[3] = { -1, -1, -1 };
						int const at = which * 10000 + row * 100 + shareAt * 20 + sun;

						SunSums::SkyWithCargo(star, height, air, rows[row], share, sky);
						SunSums::SkyUnder(star, height, air.daySky, plain);
						SunSums::SkyUnder(white, height, air.daySky, whiteSky);
						SunSums::SkyWithCargo(star, height, air, noAfterglow, share, noGlow);

						// the afterglow's floor, as SkyWithCargo has it; and whether the star is within 2 degrees of the horizon
						float const sunk = (height < 0.0f) ? -height : 0.0f;
						float const glowLeft = rows[row].afterglow * share * SunSums::kAfterglowBright / (1.0f + sunk / SunSums::kAfterglowLasts);
						bool const nearTheHorizon = step >= -4 && step <= 4;

						for (int colour = 0; colour < 3; colour++)
						{
							int const glows = (rows[row].afterglow * share > 0.0f) ? (int)((float)air.daySky[colour] * glowLeft) : 0;
							int const floored = (glows > noGlow[colour]) ? glows : noGlow[colour];

							range.Note(sky[colour] >= 0 && sky[colour] <= 255 && sky[colour] <= air.daySky[colour], "height", height, "air x 10000 + row x 100 + share x 20 + sun", at);
							asSkyUnder.Note((share > 0.0f && !DoesNothing(rows[row])) || sky[colour] == plain[colour], "height", height, "air x 10000 + row x 100 + share x 20 + sun", at);
							ownLight.Note(row != rowsMade - 2 || share < 1.0f || sky[colour] == whiteSky[colour], "height", height, "air x 10000 + row x 100 + share x 20 + sun", at);
							glowFloor.Note(sky[colour] >= noGlow[colour] && abs(sky[colour] - floored) <= 1, "height", height, "air x 10000 + row x 100 + share x 20 + sun", at);
							sinking.Note(step == 180 || nearTheHorizon || sky[colour] <= higher[colour], "height", height, "air x 10000 + row x 100 + share x 20 + sun", at);
							crossing.Note(step == 180 || !nearTheHorizon || sky[colour] <= higher[colour], "height", height, "air x 10000 + row x 100 + share x 20 + sun", at);
							higher[colour] = sky[colour];
						}
					}
				}
			}
		}

		// a full afterglow, all shown, just under the horizon and kAfterglowLasts degrees under
		int justUnder[3] = { -1, -1, -1 };
		int lastsUnder[3] = { -1, -1, -1 };
		SunSums::Sun const ours = { 0, 37, 100, 255, 255, 255 };

		SunSums::SkyWithCargo(ours, -0.01f, air, rows[rowsMade - 1], 1.0f, justUnder);
		SunSums::SkyWithCargo(ours, -SunSums::kAfterglowLasts, air, rows[rowsMade - 1], 1.0f, lastsUnder);

		for (int colour = 0; colour < 3; colour++)
		{
			float const full = (float)air.daySky[colour] * SunSums::kAfterglowBright;

			starts.Note(fabsf((float)justUnder[colour] - full) <= 1.5f, "air", which, "colour", colour);
			third.Note(fabsf((float)lastsUnder[colour] - full / 2.0f) <= 1.5f, "air", which, "colour", colour);
		}
	}

	Check(!held.any, "CargoShows under a lattice is the thickness held 0 to 1, and 0 for no number", held.said);
	Check(!noLattice.any, "CargoShows is 0 with no lattice or under the mirror kind, at any thickness", noLattice.said);
	Check(!range.any, "the sky with a cargo is 0 to 255 and never brighter than the day sky, at every height", range.said);
	Check(!asSkyUnder.any, "with nothing shown, or a cargo that does nothing, the sky is SkyUnder's exactly", asSkyUnder.said);
	Check(!ownLight.any, "all own light gives the sky of a white star as bright as the star's brightest colour", ownLight.said);
	Check(!glowFloor.any, "the afterglow only brightens the sky, to its share of the day sky while the star is up and less as it sinks", glowFloor.said);
	Check(!sinking.any, "the sky with a cargo never brightens as the star sinks", sinking.said);
	Check(!crossing.any, "the sky never brightens as the star crosses the horizon", crossing.said);
	Check(!starts.any, "a full afterglow is kAfterglowBright of the day sky as the star sets", starts.said);
	Check(SunSums::kAfterglowLasts > 0.0f && !third.any, "a full afterglow is half of that kAfterglowLasts degrees under", third.said);
}

// ---- The label's kilometres

// HOW FAR, HOW WIDE, IN KILOMETRES (sun_light.h, for the star's label: "1.5 X 10^8 KM AWAY"). InPowersOfTen gives a number of
// kilometres as tenths, 10 to 99, and a power of ten: our sun's 150 million kilometres are 15 and 8, 9.96 rounds up to 10 and the next
// power, and under one kilometre, no number, an endless one and 10^30 or more give 0 and 0. At every fiftieth of a power of ten from 1
// to 10^29 kilometres the tenths are 10 to 99, the power 0 to 29, and the figure the number to within half a tenth. StarAway is 1 for
// our sun and our sun's for a number outside the stars; a world under a lattice sits closer, never farther; a star as wide in a bare
// world's sky as ours is wider by how much further off it is; and no named star nor the pulsar, bare or under a lattice of any
// thickness, has a label that reads 0.
static void TestTheLabelsKilometres()
{
	int tenths = -1;
	int power = -1;

	SunSums::InPowersOfTen(150000000.0f, &tenths, &power);
	Check(tenths == 15 && power == 8, "InPowersOfTen: 150 million kilometres are 1.5 x 10^8");
	SunSums::InPowersOfTen(9.96f, &tenths, &power);
	Check(tenths == 10 && power == 1, "9.96 rounds up to 1.0 of the next power, 10^1");
	SunSums::InPowersOfTen(1.0f, &tenths, &power);
	Check(tenths == 10 && power == 0, "one kilometre is 1.0 x 10^0");

	float const nothingToSay[] = { 0.999f, 0.0f, -1.0f, -INFINITY, INFINITY, NAN, 1e30f, 3e38f };
	FirstWrong nothing;

	for (int which = 0; which < (int)(sizeof(nothingToSay) / sizeof(nothingToSay[0])); which++)
	{
		tenths = -1;
		power = -1;
		SunSums::InPowersOfTen(nothingToSay[which], &tenths, &power);
		nothing.Note(tenths == 0 && power == 0, "kilometres, in the list", which, "tenths", tenths);
	}

	Check(!nothing.any, "under one kilometre, no number, an endless one and 10^30 or more give 0 and 0", nothing.said);

	FirstWrong figure;

	for (int step = 0; step <= 29 * 50; step++)
	{
		float const km = powf(10.0f, (float)step / 50.0f);

		SunSums::InPowersOfTen(km, &tenths, &power);

		float const shown = (float)tenths / 10.0f * powf(10.0f, (float)power);

		figure.Note(tenths >= 10 && tenths <= 99 && power >= 0 && power <= 29 && fabsf(shown - km) <= 0.051f * km, "power of ten x 50", step,
			"tenths", tenths);
	}

	Check(!figure.any, "from 1 to 10^29 kilometres the tenths are 10 to 99 and the figure the number to within half a tenth", figure.said);

	int ours = -1;

	for (int which = 0; which < SunSums::kStars; which++)
	{
		ours = (strcmp(NameOrEmpty(SunSums::StarNumber(which).name), "G, OUR SUN") == 0) ? which : ours;
	}

	int const outside[] = { -1, SunSums::kStars, INT_MIN, INT_MAX };
	FirstWrong oursOutside;

	for (int which : outside)
	{
		oursOutside.Note(SunSums::StarAway(which) == 1.0f, "star", which, "away x 100", SunSums::StarAway(which) * 100.0);
	}

	Check(ours >= 0 && SunSums::StarAway(ours) == 1.0f, "StarAway is 1 for our sun: a bare world sits as far from it as we do");
	Check(!oursOutside.any, "and a number outside the stars gets our sun's", oursOutside.said);

	float const closers[] = { NAN, -1.0f, 0.0f, 0.5f, 1.0f, 3.16f, 10.0f, 31.6f };
	FirstWrong closerNotFarther;

	for (int which = 0; which < SunSums::kStars; which++)
	{
		float const bare = SunSums::StarAway(which) * SunSums::kSunAwayKm;

		for (float closer : closers)
		{
			float const km = SunSums::StarAwayKm(SunSums::StarAway(which), closer);
			float const wanted = (closer > 1.0f) ? bare / closer : bare;

			closerNotFarther.Note(isfinite(km) && fabsf(km - wanted) <= 1e-5f * wanted, "star", which, "closer x 100", closer * 100.0);
		}
	}

	Check(!closerNotFarther.any, "StarAwayKm is the bare distance over how much closer, and never farther than bare", closerNotFarther.said);
	Check(SunSums::StarAcrossKm(1.0f, 1.0f) == SunSums::kSunAcrossKm && fabsf(SunSums::StarAcrossKm(1.0f, 2.0f) - 2.0f * SunSums::kSunAcrossKm) <= 1.0f &&
		fabsf(SunSums::StarAcrossKm(2.0f, 1.0f) - 2.0f * SunSums::kSunAcrossKm) <= 1.0f,
		"StarAcrossKm: a star as wide as ours and as far is our sun's size, and twice as far or twice as wide in the sky is twice it");

	int awayTenths = 0;
	int awayPower = 0;
	int acrossTenths = 0;
	int acrossPower = 0;

	SunSums::InPowersOfTen(SunSums::StarAwayKm(1.0f, 1.0f), &awayTenths, &awayPower);
	SunSums::InPowersOfTen(SunSums::StarAcrossKm(1.0f, 1.0f), &acrossTenths, &acrossPower);
	Check(awayTenths == 15 && awayPower == 8 && acrossTenths == 14 && acrossPower == 6, "our sun reads 1.5 x 10^8 km away and 1.4 x 10^6 across");

	float const thicknesses[] = { 0.0f, 0.5f, 1.0f, 2.0f, 3.0f };
	FirstWrong readsSomething;

	for (int which = 0; which <= SunSums::kStars; which++)
	{
		// the last is the pulsar, which has its own distance and size
		bool const pulsar = which == SunSums::kStars;
		float const bareAway = pulsar ? SunSums::kPulsarAway : SunSums::StarAway(which);
		float const acrossKm = pulsar ? SunSums::kPulsarAcrossKm : SunSums::StarAcrossKm(SunSums::StarNumber(which).width, bareAway);

		for (int kind = 0; kind <= (int)(sizeof(thicknesses) / sizeof(thicknesses[0])); kind++)
		{
			// the first is a bare world, the rest a lattice of each thickness
			float const closer = (kind == 0) ? 1.0f : SunSums::CloserUnderThickness(thicknesses[kind - 1]);

			SunSums::InPowersOfTen(SunSums::StarAwayKm(bareAway, closer), &awayTenths, &awayPower);
			SunSums::InPowersOfTen(acrossKm, &acrossTenths, &acrossPower);
			readsSomething.Note(awayTenths >= 10 && awayTenths <= 99 && acrossTenths >= 10 && acrossTenths <= 99, "star (the pulsar last)", which,
				"bare 0, else the thickness's place + 1", kind);
		}
	}

	Check(!readsSomething.any, "no named star nor the pulsar, bare or under a lattice of any thickness, has a label that reads 0", readsSomething.said);
}

// ---- A black hole (sun_light.h, A BLACK HOLE)

// The ring's inner edge round a hole turning at spin, 0 to 1, circled the way it turns, in G M / c^2: the standard sum (sun_light.h,
// A BLACK HOLE, THE RING'S INNER EDGE). The game doesn't need it, so it is worked here only, to check the table's rows against it
static double InnerEdgeOfTheRing(double spin)
{
	double const one = 1.0 + cbrt(1.0 - spin * spin) * (cbrt(1.0 + spin) + cbrt(1.0 - spin));
	double const two = sqrt(3.0 * spin * spin + one * one);
	double const under = (3.0 - one) * (3.0 + one + 2.0 * two);

	// the part under the root is 0 exactly for a spin of 0; a rounding that took it a hair under 0 counts as 0
	return 3.0 + two - sqrt((under > 0.0) ? under : 0.0);
}

// A BLACK HOLE IN A STAR SYSTEM IS DRAWN TO ITS DISTANCE (sun_light.h): kHoleWidth at the calibration, the square of the ratio away from it
// (its size on the screen goes by the ratio itself: twice as far, half as big), held to a sixteenth to sixteen times kHoleWidth, and a size
// that is not a number, or none, drawn at the calibration's
static void TestTheHoleDrawnToItsDistance()
{
	float const atCalibration = SunSums::HoleWidthInASystem(SunSums::kHoleCalibrationDegrees);
	float const halfAsWide = SunSums::HoleWidthInASystem(SunSums::kHoleCalibrationDegrees / 2.0);
	float const twiceAsWide = SunSums::HoleWidthInASystem(SunSums::kHoleCalibrationDegrees * 2.0);

	Check(atCalibration == SunSums::kHoleWidth, "a hole as wide on the sky as the calibration is drawn kHoleWidth wide, as the gold standard was");
	Check(fabsf(halfAsWide - SunSums::kHoleWidth / 4.0f) < 1.0e-5f && fabsf(twiceAsWide - SunSums::kHoleWidth * 4.0f) < 1.0e-5f,
		"half as wide on the sky: a quarter of the width, half the size on the screen; twice as wide: four times, twice the size");
	Check(fabsf(SunSums::HoleWidthInASystem(SunSums::kHoleCalibrationDegrees / 100.0) - SunSums::kHoleWidth / 16.0f) < 1.0e-5f &&
		fabsf(SunSums::HoleWidthInASystem(SunSums::kHoleCalibrationDegrees * 100.0) - SunSums::kHoleWidth * 16.0f) < 1.0e-5f,
		"held to a quarter to four times the calibration's size on the screen: a sixteenth to sixteen times its width");
	Check(SunSums::HoleWidthInASystem(NAN) == SunSums::kHoleWidth && SunSums::HoleWidthInASystem(INFINITY) == SunSums::kHoleWidth &&
		SunSums::HoleWidthInASystem(0.0) == SunSums::kHoleWidth && SunSums::HoleWidthInASystem(-8.5) == SunSums::kHoleWidth,
		"a size that is not a number, not finite, none or under 0 draws the hole at the calibration's width");
}

// THE BODIES BEHIND A BLACK HOLE ARE DRAWN BEFORE ITS PASS (sun_light.h): only under a hole, only a body farther than it; a distance that is
// not a number is drawn after the pass, as every body was before
static void TestTheBodiesBehindTheHole()
{
	Check(SunSums::DrawnBeforeTheSunsPass(2.0e8, 1.0e8, true), "under a hole, a body farther than it is drawn before its pass, so its lens bends it");
	Check(!SunSums::DrawnBeforeTheSunsPass(0.5e8, 1.0e8, true) && !SunSums::DrawnBeforeTheSunsPass(1.0e8, 1.0e8, true),
		"a body nearer than the hole, or at its distance, is drawn after its pass, over it");
	Check(!SunSums::DrawnBeforeTheSunsPass(2.0e8, 1.0e8, false), "under any other sun every body is drawn after its pass, as before");
	Check(!SunSums::DrawnBeforeTheSunsPass(NAN, 1.0e8, true) && !SunSums::DrawnBeforeTheSunsPass(2.0e8, NAN, true),
		"a distance that is not a number is drawn after the pass");
}

// A BLACK HOLE'S SUMS AND ITS LABEL. G M / c^2 for our sun is 1.477 km, and a hole that doesn't turn has a shadow 2 sqrt(27) of those
// across: 153 km for ten suns. A clock circling at 6 round a hole that doesn't turn runs at sqrt(1 - 3/6), at the inner edge round
// one at spin 0.99 at a sixth, far out as a far clock does, and faster the further out it is; with no orbit there, or no number, it
// gives 0. Then the two rows: each filled in, each world's distance where its ring's light is our daylight, each ring's coolest heat
// where it is drawn to end, the huge one gentle and the small one not, and a world under the thickest lattice still outside the ring.
// And what the label says round the huge one (sun_light.cpp, SunLight_Label, which a test can't build): 1.5 x 10^9 km across, 5.4 x
// 10^10 km away from a bare world and 1.7 x 10^9 from under the thickest lattice, and time running at 1.00, 0.99, 0.96 and 0.87 for a
// lattice of thickness 0 to 3, its second line fitting the label's 80 letters at every thickness.
static void TestTheHoles()
{
	double const lightSpeed = 2.998e8;            // metres a second
	double const gravityTimesSun = 1.32712e20;    // G times our sun's mass, cubic metres a second each second
	double const glowConstant = 5.670e-8;         // watts a square metre for each kelvin to the 4th
	double const sunsLight = 3.828e26;            // watts
	double const pi = 3.14159265358979;

	Check(fabs(SunSums::kKmPerSunOfHole - gravityTimesSun / (lightSpeed * lightSpeed) / 1000.0) < 0.001, "G M / c^2 for our sun is 1.477 km");

	SunSums::Hole const &hugeHole = SunSums::HoleOf(SunSums::kHugeHole);
	SunSums::Hole const &smallHole = SunSums::HoleOf(SunSums::kSmallHole);

	Check(smallHole.suns == 10.0f && smallHole.spin == 0.0f &&
		fabsf(SunSums::HoleShadowAcrossKm(smallHole) - 2.0f * sqrtf(27.0f) * SunSums::kKmPerSunOfHole * smallHole.suns) < 0.01f &&
		fabsf(SunSums::HoleShadowAcrossKm(smallHole) - 153.5f) < 0.2f, "ten suns that don't turn: a shadow 2 sqrt(27) G M / c^2 across, 153 km");
	Check(fabs(InnerEdgeOfTheRing(0.0) - 6.0) < 1.0e-9 && fabs(InnerEdgeOfTheRing(0.99) - 1.4545) < 0.001 && fabs(InnerEdgeOfTheRing(1.0) - 1.0) <
		1.0e-9, "the test's own sum for the ring's inner edge: 6 at spin 0, 1.45 at 0.99 and 1 at 1");

	// Clocks on an orbit
	Check(fabsf(SunSums::HoleClockRate(6.0f, 0.0f) - sqrtf(0.5f)) < 0.0001f, "a clock at 6 round a hole that doesn't turn runs at sqrt(1 - 3/6)");
	Check(fabsf(SunSums::HoleClockRate((float)InnerEdgeOfTheRing(0.99), 0.99f) - 1.0f / 6.081f) < 0.002f,
		"at the inner edge round a hole at spin 0.99 it runs at a sixth");
	Check(SunSums::HoleClockRate(1.0e6f, 0.0f) > 0.99999f && SunSums::HoleClockRate(INFINITY, 0.99f) == 1.0f, "far out it runs as a far clock does");
	Check(SunSums::HoleClockRate(2.9f, 0.0f) == 0.0f && SunSums::HoleClockRate(NAN, 0.0f) == 0.0f && SunSums::HoleClockRate(-6.0f, 0.0f) == 0.0f &&
		SunSums::HoleClockRate(0.0f, 0.5f) == 0.0f, "with no orbit there, or no number, or not over 0, it gives 0");
	Check(SunSums::HoleClockRate(6.0f, NAN) == SunSums::HoleClockRate(6.0f, 0.0f) && SunSums::HoleClockRate(6.0f, -1.0f) ==
		SunSums::HoleClockRate(6.0f, 0.0f) && SunSums::HoleClockRate(6.0f, 2.0f) == SunSums::HoleClockRate(6.0f, 1.0f),
		"a spin that is no number or under 0 counts as 0, and one over 1 as 1");

	// At spin 1 the inner edge and the hole's edge meet, so the spins go to 0.99. Far out the rate is a hair under 1, where a float's
	// last place can come out a millionth lower than the step before, so that much is allowed
	FirstWrong clockRises;
	double const spins[] = { 0.0, 0.3, 0.6, 0.9, 0.99 };

	for (double const spin : spins)
	{
		float r = (float)InnerEdgeOfTheRing(spin);
		float last = 0.0f;

		for (int step = 0; step < 400; step++)
		{
			float const rate = SunSums::HoleClockRate(r, (float)spin);

			clockRises.Note(rate > 0.0f && rate <= 1.0f && rate >= last - 1.0e-6f, "spin", spin, "r", r);
			last = rate;
			r *= 1.05f;
		}
	}

	Check(!clockRises.any, "from the inner edge out, at spins 0 to 0.99, a clock runs faster the further out it is, 0 to 1", clockRises.said);

	// The rows
	Check(&SunSums::HoleOf(-1) == &hugeHole && &SunSums::HoleOf(SunSums::kHoles) == &hugeHole && &SunSums::HoleOf(INT_MIN) == &hugeHole,
		"a number outside the holes gets the huge one, the one shown");
	Check(strcmp(hugeHole.name, smallHole.name) != 0 && strcmp(hugeHole.name, "A BLACK HOLE") == 0,
		"the two holes have their own names, and the one shown is A BLACK HOLE");

	FirstWrong filled;
	FirstWrong itsDaylight;
	FirstWrong itsEnd;

	// The hottest place of a thin ring is at 49/36 of its inner edge; there T^4 is this much of 3 G M Mdot / (8 pi sigma inner^3)
	double const hottestAt = 49.0 / 36.0;
	double const peak = (1.0 - sqrt(1.0 / hottestAt)) / (hottestAt * hottestAt * hottestAt);

	for (int which = 0; which < SunSums::kHoles; which++)
	{
		SunSums::Hole const &hole = SunSums::HoleOf(which);

		filled.Note(hole.name && hole.name[0] && strlen(hole.name) <= 20 && hole.suns > 0.0f && hole.spin >= 0.0f && hole.spin <= 1.0f &&
			hole.hottest > hole.coolest && hole.coolest > 0.0f && hole.outerEdge > (float)hottestAt && hole.away > 0.0f, "hole", which, "suns",
			hole.suns);

		// Its light from its hottest heat: L = G M Mdot / (2 inner), with G M Mdot from T^4 at the hottest place
		double const inner = InnerEdgeOfTheRing(hole.spin) * SunSums::kKmPerSunOfHole * 1000.0 * hole.suns;
		double const fourth = (double)hole.hottest * hole.hottest * hole.hottest * hole.hottest;
		double const pullTimesFeed = fourth * 8.0 * pi * glowConstant * inner * inner * inner / (3.0 * peak);
		double const suns = pullTimesFeed / (2.0 * inner) / sunsLight;

		itsDaylight.Note(fabs(sqrt(suns) / hole.away - 1.0) < 0.01, "hole", which, "daylight this many times our distance away", sqrt(suns));

		// Its heat where it is drawn to end
		double const x = hole.outerEdge;
		double const atTheEnd = hole.hottest * pow((1.0 - sqrt(1.0 / x)) / (x * x * x) / peak, 0.25);

		itsEnd.Note(fabs(atTheEnd / hole.coolest - 1.0) < 0.01, "hole", which, "kelvin at its outer edge", atTheEnd);
	}

	Check(!filled.any, "every hole has a short name, a mass, a spin 0 to 1, a ring hottest within it and a distance", filled.said);
	Check(!itsDaylight.any, "a bare world sits where its ring's light, from its hottest heat, is our daylight", itsDaylight.said);
	Check(!itsEnd.any, "its ring has cooled to its coolest heat where it is drawn to end", itsEnd.said);

	// The stretch across 2 metres at each hole's edge (2 G M / c^2 from its middle): 2 G M d / r^3, which is c^2 d / (4 (G M / c^2)^2)
	double const hugeMetres = SunSums::kKmPerSunOfHole * 1000.0 * hugeHole.suns;
	double const smallMetres = SunSums::kKmPerSunOfHole * 1000.0 * smallHole.suns;

	Check(lightSpeed * lightSpeed * 2.0 / (4.0 * hugeMetres * hugeMetres) < 1.0e-5 &&
		lightSpeed * lightSpeed * 2.0 / (4.0 * smallMetres * smallMetres) > 1.0e8,
		"the huge one is gentle: across 2 metres at its edge it stretches by millionths of a metre a second each second, the small one by millions");

	float const underThickest = SunSums::StarAwayKm(hugeHole.away, SunSums::CloserUnderThickness(SunSums::kThickestLattice));

	Check(underThickest > InnerEdgeOfTheRing(hugeHole.spin) * hugeHole.outerEdge * SunSums::kKmPerSunOfHole * hugeHole.suns,
		"a world round the huge one, even under the thickest lattice, sits outside its ring");

	// What the label says round the huge one, with its sums and its rounding (sun_light.cpp, SunLight_Label)
	int tenths = -1;
	int power = -1;

	SunSums::InPowersOfTen(SunSums::HoleShadowAcrossKm(hugeHole), &tenths, &power);
	Check(tenths == 15 && power == 9, "the label: the huge one's shadow is 1.5 x 10^9 km across");
	SunSums::InPowersOfTen(SunSums::StarAwayKm(hugeHole.away, 1.0f), &tenths, &power);
	Check(tenths == 54 && power == 10, "a bare world is 5.4 x 10^10 km away");
	SunSums::InPowersOfTen(underThickest, &tenths, &power);
	Check(tenths == 17 && power == 9, "and one under the thickest lattice 1.7 x 10^9 km");

	int const wanted[] = { 100, 99, 96, 87 };
	bool asWanted = true;

	for (int thick = 0; thick <= 3; thick++)
	{
		float const closer = (thick == 0) ? 1.0f : SunSums::CloserUnderThickness((float)thick);

		asWanted = asWanted && (int)(SunSums::HoleClockRateAt(hugeHole, closer) * 100.0f + 0.5f) == wanted[thick];
	}

	Check(asWanted, "time runs at 1.00, 0.99, 0.96 and 0.87 for a bare world and lattices of thickness 1 to 3");

	FirstWrong fits;

	for (int hundredths = 0; hundredths <= 100 * (int)SunSums::kThickestLattice; hundredths++)
	{
		float const closer = SunSums::CloserUnderThickness((float)hundredths / 100.0f);
		int const clockHundredths = (int)(SunSums::HoleClockRateAt(hugeHole, closer) * 100.0f + 0.5f);
		int away = 0;
		int awayPower = 0;
		int across = 0;
		int acrossPower = 0;
		char line[200];

		SunSums::InPowersOfTen(SunSums::StarAwayKm(hugeHole.away, closer), &away, &awayPower);
		SunSums::InPowersOfTen(SunSums::HoleShadowAcrossKm(hugeHole), &across, &acrossPower);
		snprintf(line, sizeof(line), "\n%d.%d X 10^%d KM AWAY, %d.%d X 10^%d KM DIAMETER, TIME RUNS %d.%02dX", away / 10, away % 10, awayPower,
			across / 10, across % 10, acrossPower, clockHundredths / 100, clockHundredths % 100);
		fits.Note(strlen(line) < 80 && clockHundredths >= 80 && clockHundredths <= 100 && away >= 10, "thickness in hundredths", hundredths,
			"letters", (double)strlen(line));
	}

	Check(!fits.any, "at every thickness up to the thickest, the second line fits the label's 80 letters, time running at 0.80 to 1.00", fits.said);
}

// ---- The dots that tune a sky (sun_light.h, DOTS THAT TUNE A SKY)

// THE DOTS' NUMBER AND THE COLOUR IT STANDS FOR. HeldDots keeps -1 (none asked for) or 0 to kLargestDots, whatever it is given.
// DotsWavelength goes evenly from 480 nanometres at the smallest dots to 640 at the largest, and a number outside counts as the nearest
// end. WavelengthColour gives every part 0 to 1, its largest part 1 and one part 0, across the whole visible range; blue at the
// smallest dots, green half way and red at the largest; and black outside the visible range or for something that is not a number.
static void TestTheDotsColour()
{
	Check(SunSums::HeldDots(-1) == -1 && SunSums::HeldDots(INT_MIN) == -1 && SunSums::HeldDots(0) == 0 && SunSums::HeldDots(37) == 37 &&
		SunSums::HeldDots(100) == 100 && SunSums::HeldDots(101) == 100 && SunSums::HeldDots(INT_MAX) == 100,
		"HeldDots: under 0 is none (-1), 0 to 100 stay as they are, past 100 is 100");
	Check(SunSums::kLargestDots == 100 && SunSums::DotsWavelength(0) == 480.0f && SunSums::DotsWavelength(50) == 560.0f &&
		SunSums::DotsWavelength(100) == 640.0f, "DotsWavelength: the smallest dots (0) glow at 480 nanometres, 50 at 560, the largest (100) at 640");
	Check(SunSums::DotsWavelength(-1) == 480.0f && SunSums::DotsWavelength(INT_MIN) == 480.0f && SunSums::DotsWavelength(101) == 640.0f &&
		SunSums::DotsWavelength(INT_MAX) == 640.0f, "and a number outside 0 to 100 counts as the nearest end");

	FirstWrong evenly;

	for (int dots = 0; dots < SunSums::kLargestDots; dots++)
	{
		float const step = SunSums::DotsWavelength(dots + 1) - SunSums::DotsWavelength(dots);

		evenly.Note(fabsf(step - 1.6f) < 0.001f, "dots", dots, "step x 1000", step * 1000.0);
	}

	Check(!evenly.any, "and goes evenly, 1.6 nanometres for each step of the number", evenly.said);

	FirstWrong range;
	FirstWrong largest;
	FirstWrong none;

	for (int quarter = 380 * 4; quarter <= 780 * 4; quarter++)
	{
		float const nm = (float)quarter / 4.0f;
		float rgb[3] = { -1.0f, -1.0f, -1.0f };

		SunSums::WavelengthColour(nm, rgb);

		float const most = fmaxf(rgb[0], fmaxf(rgb[1], rgb[2]));
		float const least = fminf(rgb[0], fminf(rgb[1], rgb[2]));

		for (int colour = 0; colour < 3; colour++)
		{
			range.Note(isfinite(rgb[colour]) && rgb[colour] >= 0.0f && rgb[colour] <= 1.0f, "nm", nm, "part", colour);
		}

		largest.Note(most == 1.0f, "nm", nm, "largest part x 1000", most * 1000.0);
		none.Note(least == 0.0f, "nm", nm, "least part x 1000", least * 1000.0);
	}

	Check(!range.any, "WavelengthColour gives every part 0 to 1, from 380 to 780 nanometres", range.said);
	Check(!largest.any, "its largest part is 1", largest.said);
	Check(!none.any, "and one part is 0", none.said);

	float blue[3];
	float green[3];
	float red[3];

	SunSums::WavelengthColour(SunSums::DotsWavelength(0), blue);
	SunSums::WavelengthColour(SunSums::DotsWavelength(50), green);
	SunSums::WavelengthColour(SunSums::DotsWavelength(100), red);
	Check(blue[2] == 1.0f && blue[2] > blue[1] && blue[0] == 0.0f, "the smallest dots glow blue: blue its largest part, and no red");
	Check(green[1] == 1.0f && green[1] > green[0] && green[2] == 0.0f, "half way they glow green: green its largest part, and no blue");
	Check(red[0] == 1.0f && red[1] < 0.1f && red[2] == 0.0f, "the largest glow red: red its largest part, almost no green and no blue");

	float const outside[] = { 379.9f, 780.1f, 0.0f, -1.0f, -1e30f, 1e30f, NAN, INFINITY, -INFINITY };
	FirstWrong black;

	for (float nm : outside)
	{
		float rgb[3] = { -1.0f, -1.0f, -1.0f };

		SunSums::WavelengthColour(nm, rgb);
		black.Note(rgb[0] == 0.0f && rgb[1] == 0.0f && rgb[2] == 0.0f, "nm", nm, "red x 1000", rgb[0] * 1000.0);
	}

	Check(!black.any, "outside 380 to 780 nanometres, for infinities and for something that is not a number, it gives black", black.said);
}

// The darkest and the brightest part of a colour, and how red it leans: its red part less its blue part, against the spread between those
// two. For a colour made by DotsTint that is the red less the blue of the dots' colour itself, which only grows from 440 nanometres on
static void DarkestAndBrightest(const int *colour, int *darkest, int *brightest)
{
	*darkest = colour[0];
	*brightest = colour[0];

	for (int part = 1; part < 3; part++)
	{
		*darkest = (colour[part] < *darkest) ? colour[part] : *darkest;
		*brightest = (colour[part] > *brightest) ? colour[part] : *brightest;
	}
}

static float HowRed(const int *colour)
{
	int darkest = 0;
	int brightest = 0;

	DarkestAndBrightest(colour, &darkest, &brightest);
	return (brightest > darkest) ? (float)(colour[0] - colour[2]) / (float)(brightest - darkest) : 0.0f;
}

// Whether a colour the dots made keeps the darkest and brightest parts the air had (each within 1, for the rounding to whole numbers),
// and is 0 to 255
static bool KeepsItsEnds(const int *was, const int *made)
{
	int wasDarkest = 0;
	int wasBrightest = 0;
	int madeDarkest = 0;
	int madeBrightest = 0;

	DarkestAndBrightest(was, &wasDarkest, &wasBrightest);
	DarkestAndBrightest(made, &madeDarkest, &madeBrightest);
	return abs(madeDarkest - wasDarkest) <= 1 && abs(madeBrightest - wasBrightest) <= 1 && madeDarkest >= 0 && madeBrightest <= 255;
}

// THE DOTS' AIR (AirWithDots). Every air in the table but the one named kDotsAir comes back byte for byte at every size, and so does the
// dots' own with no size asked for (under 0), or with no name at all. The dots' lattice at every size, 0 to 100, and at sizes outside:
// only its colours move; each keeps its own darkest and brightest parts, so the sky is as bright and as strong in colour as before; the
// sky's largest part is the dots' (blue at 0, green at 50, red at 100); the sunset leans as red as the day or redder; a glow whose red
// part is -1 (the sun's own) is left so; it is still a lattice; and the thickness works on the dots' colour as on any lattice's: at 1
// it is as the dots made it, and at 0, no lattice, the sky is Earth's whatever the dots.
static void TestTheDotsAir()
{
	int const sizes[] = { -1, -2, INT_MIN, 0, 1, 25, 37, 50, 75, 99, 100, 101, INT_MAX };
	FirstWrong others;

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		const SunSums::Air &row = SunSums::AirOf(which);

		if (row.name && strcmp(row.name, SunSums::kDotsAir) == 0)
		{
			continue;
		}

		for (int dots : sizes)
		{
			SunSums::Air made;

			SunSums::AirWithDots(row, dots, &made);
			others.Note(memcmp(&made, &row, sizeof(row)) == 0, "air", which, "dots", dots);
		}
	}

	Check(!others.any, "AirWithDots leaves every other air in the table as it is, at every size", others.said);

	// The dots' lattice: its own row if the table has one, or else the first lattice's numbers under the dots' name (the sums read only
	// the name to know it)
	SunSums::Air dots = SunSums::AirOf(0);
	bool found = false;

	for (int which = 0; which < SunSums::kAirs && !found; which++)
	{
		const SunSums::Air &row = SunSums::AirOf(which);

		if (row.name && strcmp(row.name, SunSums::kDotsAir) == 0)
		{
			dots = row;
			found = true;
		}
	}

	for (int which = 0; which < SunSums::kAirs && !found; which++)
	{
		if (SunSums::AirIsALattice(SunSums::AirOf(which)))
		{
			dots = SunSums::AirOf(which);
			dots.name = SunSums::kDotsAir;
			found = true;
		}
	}

	printf("  the dots' lattice: %s\n", (found && dots.name == SunSums::kDotsAir) ? "a lattice's numbers under the dots' name" : "the table's own row");
	Check(found, "there is a lattice to give the dots' name to");

	SunSums::Air unchanged;

	SunSums::AirWithDots(dots, -1, &unchanged);
	Check(memcmp(&unchanged, &dots, sizeof(dots)) == 0, "the dots' lattice with no size asked for (-1) is as it is");
	SunSums::AirWithDots(dots, INT_MIN, &unchanged);
	Check(memcmp(&unchanged, &dots, sizeof(dots)) == 0, "and with any size under 0");

	SunSums::Air noName = dots;

	noName.name = nullptr;
	SunSums::AirWithDots(noName, 50, &unchanged);
	Check(memcmp(&unchanged, &noName, sizeof(noName)) == 0, "an air with no name is as it is, never read as the dots'");

	FirstWrong same;
	FirstWrong ends;
	FirstWrong through;
	FirstWrong redder;
	FirstWrong lattice;
	FirstWrong atOne;
	FirstWrong atNone;

	for (int size : sizes)
	{
		if (size < 0)
		{
			continue;
		}

		SunSums::Air made;

		SunSums::AirWithDots(dots, size, &made);

		bool const onlyColours = made.name == dots.name && made.raysKept == dots.raysKept && made.shadeMore == dots.shadeMore && made.ring == dots.ring &&
			memcmp(made.lossInOneAir, dots.lossInOneAir, sizeof(dots.lossInOneAir)) == 0;
		// a glow whose red part is -1 is the sun's own, with no colour of its own to keep (its own check is below)
		bool const ownGlow = dots.glowAtSunset[0] < 0;

		same.Note(onlyColours, "dots", size, "ring", made.ring);
		ends.Note(KeepsItsEnds(dots.daySky, made.daySky) && KeepsItsEnds(dots.horizonByDay, made.horizonByDay) &&
			KeepsItsEnds(dots.horizonAtSunset, made.horizonAtSunset) && (ownGlow || KeepsItsEnds(dots.glowAtSunset, made.glowAtSunset)), "dots", size,
			"sky red", made.daySky[0]);

		float const wasDarkest = fminf(dots.through[0], fminf(dots.through[1], dots.through[2]));
		float const wasBrightest = fmaxf(dots.through[0], fmaxf(dots.through[1], dots.through[2]));
		float const madeDarkest = fminf(made.through[0], fminf(made.through[1], made.through[2]));
		float const madeBrightest = fmaxf(made.through[0], fmaxf(made.through[1], made.through[2]));

		through.Note(fabsf(madeDarkest - wasDarkest) < 1e-5f && fabsf(madeBrightest - wasBrightest) < 1e-5f && madeDarkest >= 0.0f && madeBrightest <= 1.0f,
			"dots", size, "through's darkest x 1000", madeDarkest * 1000.0);
		redder.Note(HowRed(made.horizonAtSunset) >= HowRed(made.daySky) - 0.02f && (ownGlow || HowRed(made.glowAtSunset) >= HowRed(made.daySky) - 0.02f),
			"dots", size, "sunset's red lean x 1000", HowRed(made.horizonAtSunset) * 1000.0);
		lattice.Note(SunSums::AirIsALattice(made), "dots", size, "through's darkest x 1000", madeDarkest * 1000.0);

		SunSums::Air thick;

		SunSums::AirAtThickness(made, 1.0f, false, &thick);
		atOne.Note(memcmp(&thick, &made, sizeof(made)) == 0, "dots", size, "thickness", 1);
		SunSums::AirAtThickness(made, 0.0f, false, &thick);
		atNone.Note(memcmp(thick.daySky, SunSums::AirOf(0).daySky, sizeof(thick.daySky)) == 0 &&
			memcmp(thick.horizonByDay, SunSums::AirOf(0).horizonByDay, sizeof(thick.horizonByDay)) == 0 &&
			memcmp(thick.through, SunSums::AirOf(0).through, sizeof(thick.through)) == 0, "dots", size, "thickness", 0);
	}

	Check(!same.any, "the dots move only the lattice's colours: its name, rays, haze, losses and ring are as they were", same.said);
	Check(!ends.any, "each colour keeps its own darkest and brightest parts (within 1), 0 to 255", ends.said);
	Check(!through.any, "and so does the light let through, 0 to 1", through.said);
	Check(!redder.any, "the sunset and its glow lean as red as the day's sky or redder", redder.said);
	Check(!lattice.any, "the dots' lattice is still a lattice at every size", lattice.said);
	Check(!atOne.any, "at thickness 1 the dots' lattice is as the dots made it", atOne.said);
	Check(!atNone.any, "and at thickness 0, no lattice, its sky and light are Earth's whatever the dots", atNone.said);

	struct Leans
	{
		int dots;
		int part;
		const char *what;
	};
	Leans const leans[] = { { 0, 2, "the smallest dots (0) give a blue sky" }, { 50, 1, "half way (50) a green one" }, { 100, 0, "the largest (100) a red one" } };

	for (Leans const &lean : leans)
	{
		SunSums::Air made;

		SunSums::AirWithDots(dots, lean.dots, &made);

		bool const most = made.daySky[lean.part] >= made.daySky[(lean.part + 1) % 3] && made.daySky[lean.part] >= made.daySky[(lean.part + 2) % 3];

		Check(most && made.through[lean.part] >= made.through[(lean.part + 1) % 3] && made.through[lean.part] >= made.through[(lean.part + 2) % 3], lean.what);
	}

	SunSums::Air ownGlow = dots;
	SunSums::Air made;

	ownGlow.glowAtSunset[0] = -1;
	ownGlow.glowAtSunset[1] = 0;
	ownGlow.glowAtSunset[2] = 0;
	SunSums::AirWithDots(ownGlow, 30, &made);
	Check(made.glowAtSunset[0] == -1 && made.glowAtSunset[1] == 0 && made.glowAtSunset[2] == 0, "a glow that is the sun's own (-1) stays the sun's own");
}

// THE SUN BY THE CLOCK at every latitude, every minute of a day: a direction from 0 up to 360 degrees and a height from 90 under the
// horizon to 90 over it, for the running day and the show of suns to use.
static void TestTheSunByTheClock()
{
	FirstWrong direction;
	FirstWrong height;

	for (int latitude = 0; latitude <= 90; latitude++)
	{
		for (int minute = 0; minute < 24 * 60; minute++)
		{
			float way = NAN;
			float up = NAN;

			SunSums::SunByTheClockExact((double)minute, latitude, &way, &up);
			direction.Note(isfinite(way) && way >= 0.0f && way < 360.0f, "minute", minute, "latitude", latitude);
			height.Note(isfinite(up) && up >= -90.0f && up <= 90.0f, "minute", minute, "latitude", latitude);
		}
	}

	Check(!direction.any, "SunByTheClockExact's direction is 0 up to 360 degrees at every latitude and minute", direction.said);
	Check(!height.any, "SunByTheClockExact's height is -90 to 90 degrees at every latitude and minute", height.said);
}

// THE SHORTEST DAY (sun_light.h): what SunLight_RunDay keeps of the seconds a day is asked to last. 0, less, or a number that is not a
// number stops the day; anything above 0 is a day of kShortestDaySeconds or more, and a longer one is kept as it is. And at that
// shortest day, the show of suns' count of arcs (an int, sun_light.cpp PlaceTheSunNow) reaches an int's end only after 300 years and more
static void TestTheShortestDay()
{
	float const stops[] = { 0.0f, -0.0f, -1.0f, -FLT_MAX, -INFINITY, NAN };
	float const raised[] = { FLT_TRUE_MIN, FLT_MIN, 0.001f, 1.0f, 9.99f };
	float const kept[] = { SunSums::kShortestDaySeconds, 10.5f, 60.0f, 600.0f, 86400.0f, FLT_MAX, INFINITY };
	FirstWrong stopped;
	FirstWrong held;
	FirstWrong same;

	for (float asked : stops)
	{
		float const day = SunSums::HeldDaySeconds(asked);

		stopped.Note(day == 0.0f, "asked", asked, "kept", day);
	}

	for (float asked : raised)
	{
		float const day = SunSums::HeldDaySeconds(asked);

		held.Note(day == SunSums::kShortestDaySeconds, "asked", asked, "kept", day);
	}

	for (float asked : kept)
	{
		float const day = SunSums::HeldDaySeconds(asked);

		same.Note(day == asked, "asked", asked, "kept", day);
	}

	Check(!stopped.any, "HeldDaySeconds stops the day (0) for 0, less, and a number that is not a number", stopped.said);
	Check(!held.any, "a day shorter than kShortestDaySeconds lasts kShortestDaySeconds, the smallest float above 0 too", held.said);
	Check(!same.any, "and a day of kShortestDaySeconds or longer is kept as it is, the largest float and endless too", same.said);

	double const arcLasts = (double)(SunSums::kShowArcEnds - SunSums::kShowArcStarts);
	double const minutesASecond = 1440.0 / (double)SunSums::kShortestDaySeconds;
	double const years = (double)INT_MAX * arcLasts / minutesASecond / (365.25 * 86400.0);

	printf("  at the shortest day the show's count of arcs reaches an int's end after %.0f years\n", years);
	Check(SunSums::kShortestDaySeconds >= 10.0f && years > 300.0, "the shortest day is 10 seconds or more: over 300 years before the show's count of arcs passes an int's end");
}

// THE SKY WITH A HEIGHT THAT IS NO NUMBER. Making an int of a number that is not a number is undefined in C++, so SkyUnder is written to
// give 0 for such a colour, and a colour in range at every other end. Every caller gives it a real height today: this keeps a sum gone
// wrong from becoming undefined (added 2026-12-06 for the AvP port)
static void TestTheSkyWithNoNumber()
{
	float const heights[] = { NAN, -NAN, INFINITY, -INFINITY, FLT_MAX, -FLT_MAX };
	FirstWrong range;
	FirstWrong black;

	for (int which = 0; which < SunSums::kAirs; which++)
	{
		SunSums::Air const &air = SunSums::AirOf(which);

		for (float height : heights)
		{
			int sky[3] = { -7, -7, -7 };

			SunSums::SkyUnder(SunSums::HumanSun(), height, air.daySky, sky);

			for (int colour = 0; colour < 3; colour++)
			{
				range.Note(sky[colour] >= 0 && sky[colour] <= 255, "air", which, "colour", sky[colour]);
			}

			if (isnan(height))
			{
				black.Note(sky[0] == 0 && sky[1] == 0 && sky[2] == 0, "air", which, "red", sky[0]);
			}
		}
	}

	Check(!range.any, "SkyUnder gives 0 to 255 for a height that is not a number, endless or the largest float, under every air", range.said);
	Check(!black.any, "and a black sky for a height that is not a number", black.said);
}

// ---- The typed words (added 2026-12-06 for the AvP port)
//
// THE WORDS ARE READ WHOLE OR NOT AT ALL. The console's SUN, SKY, SUNTIME and PULSAR and the launch word -rendersunat= are typed by
// whoever plays, so each of their readers in sun_light.h looks at every character before it believes any (Tao 3). Each is handed good
// words here, and words it must refuse: none, junk, too many digits, a number past its limits, more or fewer numbers than it takes. A
// refusal leaves what a command was handed as it was. NumbersFromWords may have written some numbers before it refuses, but only into
// the most it was given room for, never past them; each command reads into its own and copies out only on success.

// Keeps the first words that went wrong out of many, as FirstWrong keeps the first case
struct FirstWrongWords
{
	bool any = false;
	char said[160] = "";

	void Note(bool good, const char *words)
	{
		if (!good && !any)
		{
			any = true;
			snprintf(said, sizeof(said), "\"%s\"", words ? words : "(no words at all)");
		}
	}
};

// THE PULSAR'S WORDS (the console's PULSAR): every number from 1 to kMostPulsarTurns, written as a whole number, is read as itself. Until
// 2026-12-06 the console read only one or two digits, so PULSAR 100 to 120 were refused while it said "1 TO 120".
static void TestThePulsarsWords()
{
	FirstWrong read;

	for (int turns = 1; turns <= SunSums::kMostPulsarTurns; turns++)
	{
		char words[8];

		snprintf(words, sizeof(words), "%d", turns);

		int const got = SunSums::PulsarTurnsFromWords(words, strlen(words));

		read.Note(got == turns, "words", turns, "read as", got);
	}

	Check(!read.any, "PulsarTurnsFromWords reads every number from 1 to kMostPulsarTurns as itself, 100 to 120 too", read.said);

	char const *const refused[] = { "0", "00", "121", "999", "1000", "0120", "", "2a", "a2", "-5", "+5", "20 30", " 20", "20 ", "1.5", "OFF" };
	FirstWrongWords wrong;

	for (char const *words : refused)
	{
		wrong.Note(SunSums::PulsarTurnsFromWords(words, strlen(words)) == 0, words);
	}

	wrong.Note(SunSums::PulsarTurnsFromWords(nullptr, 2) == 0, nullptr);

	Check(!wrong.any, "and gives 0 for 0, past kMostPulsarTurns, more than 3 digits, a sign, a gap, junk and no words at all", wrong.said);
}

// NumbersFromWords, which the other readers read their numbers with: up to `most` whole numbers of up to 3 digits, apart by spaces
static void TestTheNumbersInWords()
{
	int numbers[4] = { -7, -7, -7, -7 };

	Check(SunSums::NumbersFromWords("1 22\t333", strlen("1 22\t333"), numbers, 3) == 3 && numbers[0] == 1 && numbers[1] == 22 &&
		numbers[2] == 333 && numbers[3] == -7, "NumbersFromWords reads \"1 22 333\" (one gap a tab) as 1, 22 and 333, and writes nothing past them");

	int none[1] = { -7 };

	Check(SunSums::NumbersFromWords("", 0, none, 1) == 0 && SunSums::NumbersFromWords("  ", 2, none, 1) == 0 && none[0] == -7,
		"empty words, or only spaces, are no numbers at all (0), which every reader of them refuses");

	// each with how many numbers it may hold
	struct Refused
	{
		const char *words;
		int most;
	};

	Refused const refused[] = { { "1000", 3 }, { "1 2 1000", 3 }, { "12a", 3 }, { "a", 3 }, { "-5", 3 }, { "+5", 3 }, { "1,2", 3 }, { "1.5", 3 },
		{ "1 2 3 4", 3 }, { "1 2 3", 2 }, { "7", 0 } };
	FirstWrongWords wrong;

	for (Refused const &one : refused)
	{
		int held[5] = { -7, -7, -7, -7, -7 };

		wrong.Note(SunSums::NumbersFromWords(one.words, strlen(one.words), held, one.most) == -1, one.words);

		for (int past = one.most; past < 5; past++)
		{
			wrong.Note(held[past] == -7, one.words);
		}
	}

	Check(!wrong.any, "NumbersFromWords refuses (-1) 4 digits, a letter, a sign, a comma or a point, and more numbers than it may hold, "
		"and never writes past the numbers it may hold", wrong.said);
}

// SUN's words: "<direction> <height> <strength>", or the same and "<red> <green> <blue>"
static void TestTheSunsWords()
{
	SunSums::Sun sun = { 1, 2, 3, 4, 5, 6 };
	char const *const plain = "270 55 100";
	char const *const coloured = "0 90 300 255 0 128";

	Check(SunSums::SunFromWords(plain, strlen(plain), &sun) && sun.direction == 270 && sun.height == 55 && sun.strength == 100 &&
		sun.red == 4 && sun.green == 5 && sun.blue == 6, "SunFromWords reads \"270 55 100\", and with no colour typed keeps the sun's colour");
	Check(SunSums::SunFromWords(coloured, strlen(coloured), &sun) && sun.direction == 0 && sun.height == 90 && sun.strength == 300 &&
		sun.red == 255 && sun.green == 0 && sun.blue == 128, "and \"0 90 300 255 0 128\", colour and all, with numbers at the ends of their limits");

	char const *const refused[] = { "1000 1 1", "359 0 1", "360 45 100", "0 91 100", "0 45 301", "0 45 100 256 0 0", "0 45 100 0 256 0",
		"0 45 100 0 0 256", "0 45", "0 45 100 1", "0 45 100 1 2", "0 45 100 1 2 3 4", "", "x", "0 45 100x", "-1 45 100" };
	FirstWrongWords wrong;

	for (char const *words : refused)
	{
		SunSums::Sun kept = { 1, 2, 3, 4, 5, 6 };

		wrong.Note(!SunSums::SunFromWords(words, strlen(words), &kept) && kept.direction == 1 && kept.height == 2 && kept.strength == 3 &&
			kept.red == 4 && kept.green == 5 && kept.blue == 6, words);
	}

	Check(!wrong.any, "SunFromWords refuses a direction past 359, a height of 0 or past 90, a strength past 300, a colour past 255, "
		"a count of numbers but 3 or 6, and junk, and leaves the sun as it was", wrong.said);
}

// -rendersunat='s words: "<direction>,<height>", with no gaps
static void TestTheSunsPlace()
{
	int direction = -7;
	int height = -7;

	Check(SunSums::PlaceFromLaunchWord("270,55", strlen("270,55"), &direction, &height) && direction == 270 && height == 55,
		"PlaceFromLaunchWord reads \"270,55\" as 270 and 55");

	// the last two are longer than the 8 letters it copies the word into, so they are refused before anything is copied
	char const *const refused[] = { "270,55,1", "270,,55", ",55", "270,", "270, 55", "270 ,55", "270", "360,55", "270,0", "270,91", "2700,55",
		"270;55", "-1,55", "", "1234,567", "5555555555555555,5" };
	FirstWrongWords wrong;

	for (char const *words : refused)
	{
		int keptDirection = -7;
		int keptHeight = -7;

		wrong.Note(!SunSums::PlaceFromLaunchWord(words, strlen(words), &keptDirection, &keptHeight) && keptDirection == -7 && keptHeight == -7,
			words);
	}

	int keptDirection = -7;
	int keptHeight = -7;

	wrong.Note(!SunSums::PlaceFromLaunchWord(nullptr, 6, &keptDirection, &keptHeight) && keptDirection == -7 && keptHeight == -7, nullptr);

	Check(!wrong.any, "PlaceFromLaunchWord refuses more or fewer than one comma, a gap, a direction past 359, a height of 0 or past 90, "
		"4 digits, a word longer than its copy, and no word at all, and leaves both as they were", wrong.said);
}

// SKY's words: "<red> <green> <blue>"
static void TestTheColoursWords()
{
	int colour[3] = { -7, -7, -7 };

	Check(SunSums::ColourFromWords("255 128 0", strlen("255 128 0"), colour) && colour[0] == 255 && colour[1] == 128 && colour[2] == 0,
		"ColourFromWords reads \"255 128 0\"");

	char const *const refused[] = { "256 0 0", "0 256 0", "0 0 256", "1000 0 0", "1 2", "1 2 3 4", "1 2 x", "-1 0 0", "" };
	FirstWrongWords wrong;

	for (char const *words : refused)
	{
		int kept[3] = { -7, -7, -7 };

		wrong.Note(!SunSums::ColourFromWords(words, strlen(words), kept) && kept[0] == -7 && kept[1] == -7 && kept[2] == -7, words);
	}

	Check(!wrong.any, "ColourFromWords refuses a number past 255, more or fewer than three, and junk, and leaves the colour as it was", wrong.said);
}

// SUNTIME's words: "<hour>" or "<hour>:<minutes>", then "<latitude>", with an S after it for south (an N is allowed for north)
static void TestTheClocksWords()
{
	int minutes = -7;
	int latitude = -7;

	Check(SunSums::ClockFromWords("15 32", strlen("15 32"), &minutes, &latitude) && minutes == 15 * 60 && latitude == 32,
		"ClockFromWords reads \"15 32\" as 15:00 at 32 north");
	Check(SunSums::ClockFromWords("7:30 32S", strlen("7:30 32S"), &minutes, &latitude) && minutes == 7 * 60 + 30 && latitude == -32,
		"and \"7:30 32S\" as 7:30 at 32 south");

	char const *const refused[] = { "15:", "24 0", "15 91", "15 32X", "15:60 32", "15", "", "15 32 1", ":30 32", "100 32", "15 100", "15:30",
		"15 32SS", "15 -32", "15 32 S", "x 32" };
	FirstWrongWords wrong;

	for (char const *words : refused)
	{
		int keptMinutes = -7;
		int keptLatitude = -7;

		wrong.Note(!SunSums::ClockFromWords(words, strlen(words), &keptMinutes, &keptLatitude) && keptMinutes == -7 && keptLatitude == -7, words);
	}

	Check(!wrong.any, "ClockFromWords refuses an hour past 23, minutes past 59 or none after the colon, no latitude or one past 90, a "
		"letter but S or N after it, a third number, and junk, and leaves both as they were", wrong.said);
}

// THE AIR OF THE WORLD THE MAP STANDS ON (sun_light.h, SunSums::AirOfTheHome; added 2026-12-08). The record's numbers are the agreed table's
// (1 EARTH ... 5 SODIUM ... 37 K-ALUM-CR, AirOf taking the number less 1): a home that says none, or a number the record can't hold, keeps
// the level's own air, and so does any home once the launch words named an air
// A BODY'S FACE ON THE SKY (SunSums::BodyFace): the card it is drawn on, up and across, each one unit long and square to the way to it and
// to each other. A body STRAIGHT OVERHEAD has one too: a tidally locked moon's parent stands there for good, seen from the middle of the
// face turned to it (a moon with no axis tilt, from 0/0), and a body with no face isn't drawn at all
static void TestTheBodysFace()
{
	auto unit = [](const float *v) { return fabsf(sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) - 1.0f) < 1e-4f; };
	auto dot = [](const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
	auto square = [&](const float *way, const float *upFace, const float *across)
	{
		return unit(upFace) && unit(across) && fabsf(dot(upFace, way)) < 1e-4f && fabsf(dot(across, way)) < 1e-4f && fabsf(dot(upFace, across)) < 1e-4f;
	};
	float up[3], north[3];

	SunSums::WayToSun(0.0f, 90.0f, up);
	SunSums::WayToSun(0.0f, 0.0f, north);

	// a body 30 degrees up in the east: its face's up leans toward the sky's up, as drawn before
	float way[3], upFace[3], across[3];

	SunSums::WayToSun(90.0f, 30.0f, way);
	Check(SunSums::BodyFace(way, up, north, upFace, across) && square(way, upFace, across) && dot(upFace, up) > 0.8f,
		"a body 30 degrees up has a face: up and across one unit long, square to the way to it, its up toward the sky's");

	// straight overhead, and a hair from it on each side: a face every time
	float const heights[] = { 90.0f, 89.99f, 89.9f };
	bool everyOne = true;
	char wrong[96] = "";

	for (float height : heights)
	{
		for (float bearing = 0.0f; bearing < 360.0f; bearing += 45.0f)
		{
			SunSums::WayToSun(bearing, height, way);

			if (!(SunSums::BodyFace(way, up, north, upFace, across) && square(way, upFace, across)) && everyOne)
			{
				everyOne = false;
				snprintf(wrong, sizeof(wrong), "no face at bearing %.0f, height %.2f", (double)bearing, (double)height);
			}
		}
	}

	Check(everyOne, "a body straight overhead, or within a tenth of a degree of it, has a face square to the way to it", wrong);

	// straight overhead the way to it IS the sky's up: the face's up is then the way north on the sky, so the picture isn't turned at random
	SunSums::WayToSun(0.0f, 90.0f, way);
	Check(SunSums::BodyFace(way, up, north, upFace, across) && dot(upFace, north) > 0.999f, "straight overhead, the face's up is the way north");

	// a way that isn't a number has no face
	float const notANumber[3] = { NAN, 0.0f, 0.0f };

	Check(!SunSums::BodyFace(notANumber, up, north, upFace, across), "a way that is not a number has no face");
}

// THE CLOUDS IN A DAY ECLIPSE, DIM (sun_light.h): kEclipseCloudsLeast of the uncovered sky's light all covered, all of it uncovered,
// straight between, never under the least; numbers that are not numbers or out of 0 to 1 kept inside
static void TestTheCloudsInAnEclipse()
{
	Check(SunSums::CloudsInAnEclipse(0.0f) == SunSums::kEclipseCloudsLeast, "all covered: the clouds keep kEclipseCloudsLeast, dim, never gone");
	Check(SunSums::CloudsInAnEclipse(1.0f) == 1.0f, "nothing covered: all of the sky's light");
	Check(fabsf(SunSums::CloudsInAnEclipse(0.5f) - (SunSums::kEclipseCloudsLeast + 1.0f) / 2.0f) < 1e-6f, "half covered: half way");
	Check(SunSums::CloudsInAnEclipse(-3.0f) == SunSums::kEclipseCloudsLeast && SunSums::CloudsInAnEclipse(7.0f) == 1.0f,
		"under 0 counts as all covered, over 1 as nothing covered");
	Check(SunSums::CloudsInAnEclipse(NAN) == 1.0f, "a share that is not a number counts as nothing covered");

	bool rising = true;
	float before = 0.0f;

	for (float left = 0.0f; left <= 1.0f; left += 0.05f)
	{
		float const now = SunSums::CloudsInAnEclipse(left);

		rising = rising && now >= before && now >= SunSums::kEclipseCloudsLeast;
		before = now;
	}

	Check(rising, "as the star uncovers, the clouds only ever brighten, never under the least");
}

// THE CLOUDS UNDER A BLACK HOLE (sun_light.h): the clouds are seen in the glow of the hole's gas, its brightest part kHoleLightsClouds of full,
// in the gas's hue times the hole's own, and only while the hole is up; nothing for a colour with no light or numbers that are not numbers
static void TestTheCloudsUnderAHole()
{
	float const white[3] = { 1.0f, 1.0f, 1.0f };
	int light[3] = { -1, -1, -1 };
	int const full = (int)(255.0f * SunSums::kHoleLightsClouds + 0.5f);

	SunSums::HoleCloudLight(white, 1.0f, light);
	Check(light[0] == full && light[1] > 0 && light[1] < light[0] && light[2] > 0 && light[2] < light[1],
		"a white hole up: the clouds in the gas's fire colour, red brightest at kHoleLightsClouds of full, then green, then blue");

	// only the hue counts: a dim hole lights them the same
	float const dim[3] = { 0.01f, 0.01f, 0.01f };
	int dimLight[3] = { -1, -1, -1 };

	SunSums::HoleCloudLight(dim, 1.0f, dimLight);
	Check(dimLight[0] == light[0] && dimLight[1] == light[1] && dimLight[2] == light[2], "a dim hole the same: only its hue counts");

	// half up, half the light; set, none
	SunSums::HoleCloudLight(white, 0.5f, light);
	Check(light[0] == (int)(255.0f * SunSums::kHoleLightsClouds * 0.5f + 0.5f), "half the hole up: half the light");
	SunSums::HoleCloudLight(white, 0.0f, light);
	Check(light[0] == 0 && light[1] == 0 && light[2] == 0, "the hole set: no light on the clouds");
	SunSums::HoleCloudLight(white, 7.0f, light);
	Check(light[0] == full, "more than all of it up is all of it");

	// a blue hole: blue brightest, the gas's hue on it
	float const blue[3] = { 0.0f, 0.0f, 1.0f };

	SunSums::HoleCloudLight(blue, 1.0f, light);
	Check(light[0] == 0 && light[1] == 0 && light[2] == full, "a blue hole: blue clouds, at kHoleLightsClouds of full");

	// no light in it, and numbers that are not numbers (hostile input): none
	float const black[3] = { 0.0f, 0.0f, 0.0f };
	float const notNumbers[3] = { NAN, -1.0f, INFINITY };

	SunSums::HoleCloudLight(black, 1.0f, light);
	Check(light[0] == 0 && light[1] == 0 && light[2] == 0, "a hole with no colour: no light");
	SunSums::HoleCloudLight(notNumbers, 1.0f, light);
	Check(light[0] == 0 && light[1] == 0 && light[2] == 0, "a not-a-number, a below-0 and an infinite colour: no light");
	SunSums::HoleCloudLight(white, NAN, light);
	Check(light[0] == 0 && light[1] == 0 && light[2] == 0, "up that is not a number: no light");
}

// A LONE PULSAR AS THE SUN (asked 2026-12-14: "You pick the initial sun and pick pulsar, blackhole, red giant, etc"; "The 20k pulsar isn't
// supposed to give light, its beams just flash the atmosphere/shield, that's ok"; "if the pulsar is not aimed at the planet/close to its rays
// you just see the beacon spinning on a stary sky (much like the blackhole)"). Its beams sweep this world when its lean (its beam axis tilt,
// JetWay) is 0, and pass that many degrees off it as the lean grows: SunSums::BeamDirectness is 1 at lean 0, 0 from kBeamMisses degrees
// either way, smoothly between. The air flashes by that times the flash (PulseAt's part above kPulseBetween): nothing between two flashes
static void TestTheLonePulsarsFlash()
{
	Check(fabsf(SunSums::BeamDirectness(0.0f) - 1.0f) < 1e-6f, "a pulsar leaning 0 sweeps this world full on: directness 1");
	Check(SunSums::BeamDirectness(10.0f) == 0.0f && SunSums::BeamDirectness(-10.0f) == 0.0f && SunSums::BeamDirectness(40.0f) == 0.0f
		&& SunSums::BeamDirectness(180.0f) == 0.0f && SunSums::BeamDirectness(-180.0f) == 0.0f, "leaning 10 degrees or more either way, its beams miss this world: 0");
	Check(fabsf(SunSums::BeamDirectness(5.0f) - 0.5f) < 1e-4f && fabsf(SunSums::BeamDirectness(-5.0f) - 0.5f) < 1e-4f, "half way, 5 degrees either way: a half");

	bool smooth = true;
	float before = 1.0f;
	char wrong[96] = "";

	for (float lean = 0.0f; lean <= 12.0f; lean += 0.25f)
	{
		float const now = SunSums::BeamDirectness(lean);

		if ((now > before + 1e-6f || before - now > 0.06f || now < 0.0f || now > 1.0f) && smooth)
		{
			smooth = false;
			snprintf(wrong, sizeof(wrong), "at lean %.2f: %.4f after %.4f", (double)lean, (double)now, (double)before);
		}

		before = now;
	}

	Check(smooth, "the directness falls from 1 to 0 smoothly, never rising, no step over 0.06 a quarter degree", wrong);
	Check(SunSums::BeamDirectness(NAN) == 0.0f, "a lean that is not a number sweeps nothing");

	// the air's flash: full at the flash's top when the beams sweep this world, nothing between two flashes, nothing when they miss
	Check(fabsf(SunSums::PulsarAirFlash(0.0f, SunSums::kPulseRise) - 1.0f) < 1e-4f, "the air flashes full at the top of the flash, leaning 0");
	Check(SunSums::PulsarAirFlash(0.0f, 0.0f) < 1e-4f, "as a flash starts the air is dark: no glow between flashes");
	Check(SunSums::PulsarAirFlash(0.0f, 0.9f) < 0.01f, "late in the turn, long after the flash, the air is dark again");
	Check(fabsf(SunSums::PulsarAirFlash(5.0f, SunSums::kPulseRise) - 0.5f) < 1e-3f, "leaning 5, the air flashes half as bright");

	bool dark = true;

	for (float turned = 0.0f; turned < 1.0f; turned += 0.01f)
	{
		dark = dark && SunSums::PulsarAirFlash(20.0f, turned) == 0.0f;
	}

	Check(dark, "leaning 20, its beams miss this world: the air never flashes (a beacon on a starry sky)");
}

static void TestTheAirOfTheHome()
{
	Check(SunSums::AirOfTheHome(0, false) == -1, "a home that says no air keeps the level's own: the sky of today");
	Check(SunSums::AirOfTheHome(5, false) == 4 && strcmp(SunSums::AirOf(SunSums::AirOfTheHome(5, false)).name, "SODIUM") == 0,
		"a home of air 5 has the sky of SODIUM, the table's fifth");
	Check(SunSums::AirOfTheHome(1, false) == 0 && strcmp(SunSums::AirOf(0).name, "EARTH") == 0, "air 1 is EARTH, the first");
	Check(SunSums::AirOfTheHome(SunSums::kAirs, false) == SunSums::kAirs - 1 && strcmp(SunSums::AirOf(SunSums::kAirs - 1).name, "K-ALUM-CR") == 0,
		"the last air the record can name is the table's last, K-ALUM-CR");
	Check(SunSums::AirOfTheHome(5, true) == -1, "an air named by the launch words (-renderair=) wins over the home's");
	Check(SunSums::AirOfTheHome(SunSums::kAirs + 1, false) == -1 && SunSums::AirOfTheHome(-1, false) == -1 && SunSums::AirOfTheHome(INT_MIN, false) == -1,
		"a number past the list, under 1 or the least there is names no air: the level's own stands");
}

// THE SKY READS THE AIR IN USE (sun_light.cpp, AirInUse; added 2026-12-08). Every look of the sky at the air goes through the one place,
// which gives the level's own air (airNow, the one the sky is kept and given back with) whenever no home's air is set, so a level whose
// home says none draws the sky it drew before; the console's AIR clears the home's, and a star system put on, or taken off, sets it again.
// Lines as written, as the hole's are held (hole_gas_test): a change to one is looked at here again
static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();
	return all.str();
}

static void TestTheSkyReadsTheAirInUse()
{
	std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
	std::string::size_type const setAir = sun.find("void SunLight_SetAir(int which)");
	std::string::size_type const setAirEnds = (setAir == std::string::npos) ? std::string::npos : sun.find("\n}", setAir);
	std::string const setAirBody = (setAirEnds == std::string::npos) ? std::string() : sun.substr(setAir, setAirEnds - setAir);
	std::string::size_type const setSystem = sun.find("void SunLight_SetSystem(const StarSystem::System *system)");
	std::string::size_type const setSystemEnds = (setSystem == std::string::npos) ? std::string::npos : sun.find("\n}", setSystem);
	std::string const setSystemBody = (setSystemEnds == std::string::npos) ? std::string() : sun.substr(setSystem, setSystemEnds - setSystem);

	Check(!sun.empty(), "avpx/game/weather-water/sun_light.cpp is read");
	Check(sun.find("AirOf(airNow)") == std::string::npos && sun.find("AirOf(AirInUse())") != std::string::npos,
		"every look of the sky at the air is at the air in use, none at the level's own straight");
	Check(sun.find("return (homeAir >= 0 && !showRuns) ? homeAir : airNow;") != std::string::npos,
		"the air in use is the level's own whenever no home's air is set (and the show of suns keeps its own)");
	Check(setAirBody.find("homeAir = -1;") != std::string::npos, "an air asked for (the console's AIR, the level's record) clears the home's");
	Check(setSystemBody.find("homeAir = -1;") != std::string::npos &&
		setSystemBody.find("homeAir = SunSums::AirOfTheHome(systemNow.bodies[systemNow.standsOn].airKind, AirAskedByLaunchWords());") != std::string::npos,
		"a star system put on sets the home's air from the body the map stands on, and one taken off clears it");
}

// A CLOUD TURN OF A NUMBER THAT IS NONE, OR AN ENDLESS ONE, is 0 (2026-12-24), as CloudTurnOf's comment says. This test is built with the game's
// release flags (/O2 /fp:fast), under which the old guard, the count of rounds compared with itself, let a number that is none through; an endless
// count gave one too, by any flags
static void TestACloudTurnOfNoNumber()
{
	puts("a cloud turn of a wind that is no number, or endless");
	unsigned long long const noNumberBits = 0x7FF8000000000000ull;
	double noNumber = 0.0;
	memcpy(&noNumber, &noNumberBits, sizeof(noNumber));
	volatile double const held[2] = { noNumber, HUGE_VAL };
	Check(SunSums::CloudTurnOf(held[0], 1.0, 10.0) == 0.0f, "a wind that is no number turns the clouds by 0");
	Check(SunSums::CloudTurnOf(held[1], 1.0, 10.0) == 0.0f, "and so does an endless one");
	float const turn = SunSums::CloudTurnOf(10.0, 1.0, 10.0);
	Check(turn >= 0.0f && turn < 1.0f, "an ordinary wind turns them by a share of a round");
}

int main()
{
	TestACloudTurnOfNoNumber();
	TestTheFlashingIsSlowEnough();
	TestOneFlashATurn();
	TestTheShowsPulsarsAreUnderTheLimit();
	TestTheTurnsAreHeld();
	TestThePulsarsJets();
	TestTheTablesHoldTheirEnds();
	TestEveryRowIsFilledIn();
	TestEveryAirIsFoundByItsName();
	TestEveryArcNamesAStar();
	TestTheShowPairsEachStar();
	TestHowBigAStarLooks();
	TestTheDiscsEdges();
	TestTheWidthsAreTheRealOnes();
	TestDiscDrawnByTheRoot();
	TestTheWidestShadowEdge();
	TestTheWidestDisc();
	TestTheThicknessIsHeld();
	TestTheLatticeCrossed();
	TestLeftByTheLattice();
	TestWhichAirsAreLattices();
	TestTheAirAtThickness();
	TestTheSkyAtEveryHeight();
	TestTheSkyUnderAnyThickness();
	TestTheDiscIsNeverFaded();
	TestTheCargoList();
	TestTheSkyWithCargo();
	TestTheLabelsKilometres();
	TestTheHoles();
	TestTheDotsColour();
	TestTheDotsAir();
	TestTheSunByTheClock();
	TestTheHolesGas();
	TestTheHoleDrawnToItsDistance();
	TestTheBodiesBehindTheHole();
	TestTheSkyKept();
	TestTheShortestDay();
	TestTheSkyWithNoNumber();
	TestThePulsarsWords();
	TestTheNumbersInWords();
	TestTheHaloFollowsTheFog();
	TestTheSunsWords();
	TestTheSunsPlace();
	TestTheColoursWords();
	TestTheClocksWords();
	TestTheAirOfTheHome();
	TestTheSkyReadsTheAirInUse();
	TestTheBodysFace();
	TestTheLonePulsarsFlash();
	TestTheCloudsUnderAHole();
	TestTheCloudsInAnEclipse();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return (checksFailed == 0) ? 0 : 1;
}
