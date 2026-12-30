// The test for avpx/testing/hudson/hudson_plan.cpp, which reads what a Hudson run has been asked to do from the command line. Written 2026-11-04 by Melanikus for the AvP port.
//
// WHAT IT TESTS
//
// The command line comes from outside the game, so nothing on it is believed. Each bad thing here has to be refused for its own reason, and the test names that reason, because a later check could otherwise
// catch what an earlier one missed, and hide that it's missing. And a normal game has to stay a normal game: without both -dev and -hudson, each as a word on its own, no run is asked for.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files, and it only runs the code that reads the command line.
//
// The last part reads a few of the game's source files, for what can't be run here: that a run in the wrong folder ends before anything is written, that its settings work in a new folder, and that it loads what the
// menus load. Each of those went wrong once. /FC in this test's settings makes __FILE__ the whole path of this file, which is how the source files are found.

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

#include "hudson_plan.h"
#include "join_films_reads.h"

static int checksFailed = 0;

static void Check(bool good, const char *what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what);

	if (!good)
	{
		checksFailed++;
	}
}

static void Refused(const char *commandLine, const char *reason)
{
	HudsonPlan plan;
	const char *const got = HudsonPlan_Read(commandLine, &plan);
	char words[300];

	_snprintf(words, sizeof(words) - 1, "[%s] is refused: %s", commandLine, reason);
	words[sizeof(words) - 1] = 0;
	Check(got != 0 && strcmp(got, reason) == 0, words);
}

static void TestWhoAsked()
{
	Check(HudsonPlan_IsAskedFor("-dev -hudson level=derelict frames=1"), "both words ask for a run");
	Check(HudsonPlan_IsAskedFor("-hudson level=derelict frames=1 -dev"), "in either order");
	Check(HudsonPlan_IsAskedFor("-w\t-dev\t-hudson"), "with tabs, and other switches beside them");

	Check(!HudsonPlan_IsAskedFor(""), "a normal game asks for no run");
	Check(!HudsonPlan_IsAskedFor(0), "nor does no command line at all");
	Check(!HudsonPlan_IsAskedFor("-w -dev"), "-dev alone asks for no run");
	Check(!HudsonPlan_IsAskedFor("-hudson level=derelict frames=1"), "-hudson without -dev asks for no run");
	Check(!HudsonPlan_IsAskedFor("-dev -hudsonx"), "a longer word isn't -hudson");
	Check(!HudsonPlan_IsAskedFor("-dev x-hudson"), "nor is a word that ends with it");
	Check(!HudsonPlan_IsAskedFor("-developer -hudson"), "a longer word isn't -dev");
}

static void TestGoodPlans()
{
	HudsonPlan plan;

	Check(HudsonPlan_Read("-dev -hudson level=derelict frames=300", &plan) == 0, "the least a run can ask for");
	Check(strcmp(plan.level, "derelict") == 0 && plan.frames == 300, "it reads the level and the frames");
	Check(plan.seconds == kHudsonDefaultSeconds, "and what isn't asked for has its default");

	Check(HudsonPlan_Read("-hudson frames=5 seconds=10 level=stat101_m -dev -w", &plan) == 0, "any order, stopping at the next switch");
	Check(strcmp(plan.level, "stat101_m") == 0 && plan.frames == 5 && plan.seconds == 10, "and each goes where it should");

	Check(HudsonPlan_Read("-hudson level=invasion_p frames=5 gun=7 species=predator", &plan) == 0 && plan.playAsPredator && plan.gunSlot == 7, "a gun run can play as a Predator");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=7", &plan) == 0 && !plan.playAsPredator, "and a gun run is a marine unless it asks");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=7 gunalien=yes", &plan) == 0 && plan.gunAlien, "gunalien=yes gives a gun run something to hit");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=10 gunmarine=yes", &plan) == 0 && plan.gunMarine, "gunmarine=yes gives a gun run a marine to look at");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=7", &plan) == 0 && !plan.gunMarine, "and a gun run has none unless it says so");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=7", &plan) == 0 && !plan.gunAlien, "and a gun run has nothing to hit unless it says so");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=1 class=shotgun", &plan) == 0 && plan.classSlider == 11, "class=shotgun is the shotgun's place on the class menu");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=12 class=revolver", &plan) == 0 && plan.classSlider == 12, "class=revolver is the revolver's");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=13 class=m79", &plan) == 0 && plan.classSlider == 13, "class=m79 is the M79's");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 gun=7", &plan) == 0 && plan.classSlider == 0, "and a gun run has no class unless it says so");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 play=yes playgun=10", &plan) == 0 && plan.playGunSlot == 10 && plan.gunSlot == 0, "playgun= gives a playing Hudson the gun in that slot, and isn't a gun run");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 play=yes", &plan) == 0 && plan.playGunSlot == 0, "and without it he has what the level gives him");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 play=yes playgun=14", &plan) == 0 && plan.playGunSlot == 14, "and the highest slot is 14");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 play=yes", &plan) == 0 && plan.playStepSeconds == 0, "without stepseconds=, a step has the usual time");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 play=yes stepseconds=10", &plan) == 0 && plan.playStepSeconds == 10, "stepseconds= can be as short as 10 s");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 play=yes stepseconds=600", &plan) == 0 && plan.playStepSeconds == 600, "and as long as 600 s");

	Check(HudsonPlan_Read("-hudson level=a frames=1000000 seconds=14400", &plan) == 0, "the highest each can be");
	Check(HudsonPlan_Read("-hudson   level=a\t frames=1  ", &plan) == 0, "extra spaces and tabs are nothing");

	// A longer word that holds -hudson comes first in both of these, and what follows it isn't for a run. What's read has to be what follows the word itself.
	Check(HudsonPlan_Read("-hudsonx level=wrong frames=9 -hudson level=right frames=1", &plan) == 0 && strcmp(plan.level, "right") == 0 && plan.frames == 1, "a word that starts with -hudson isn't where the plan is");
	Check(HudsonPlan_Read("x-hudson level=wrong frames=9 -hudson level=right frames=1", &plan) == 0 && strcmp(plan.level, "right") == 0 && plan.frames == 1, "nor is a word that ends with it");

	char longest[kHudsonLongestLevelName + 1];
	char line[128];

	memset(longest, 'a', kHudsonLongestLevelName);
	longest[kHudsonLongestLevelName] = 0;
	sprintf(line, "-hudson level=%s frames=1", longest);
	Check(HudsonPlan_Read(line, &plan) == 0 && strcmp(plan.level, longest) == 0, "the longest name there's room for");
}

static void TestBadPlans()
{
	Refused("-dev -hudson", kHudsonRefusedNoLevel);
	Refused("-hudson frames=1", kHudsonRefusedNoLevel);
	Refused("-hudson level= frames=1", kHudsonRefusedNoLevel);
	Refused("-hudson level=a", kHudsonRefusedNoFrames);
	// a word after a switch is not read, and now says so aloud, naming it (it used to leave the run to be refused for the frames it never read)
	Refused("-hudson level=a -w frames=1", "frames= comes after a -switch, so the run does not read it: Hudson's words go right after -hudson, before any other -switch");

	Refused("-hudson derelict frames=1", kHudsonRefusedNotNameAndValue);
	Refused("-hudson level=a frames=1 extra", kHudsonRefusedNotNameAndValue);
	Refused("-hudson level=a frames=1 weather=3", kHudsonRefusedUnknownName);
	Refused("-hudson =a frames=1", kHudsonRefusedUnknownName);
	Refused("-hudson LEVEL=a frames=1", kHudsonRefusedUnknownName);
	Refused("-hudson levelx=a frames=1", kHudsonRefusedUnknownName);

	Refused("-hudson level=a level=b frames=1", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 frames=2", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 seconds=10 seconds=20", kHudsonRefusedAskedTwice);

	Refused("-hudson level=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa frames=1", kHudsonRefusedLevelTooLong);
	Refused("-hudson level=..\\secret frames=1", kHudsonRefusedLevelCharacter);
	Refused("-hudson level=a/b frames=1", kHudsonRefusedLevelCharacter);
	Refused("-hudson level=a.rif frames=1", kHudsonRefusedLevelCharacter);
	Refused("-hudson level=Derelict.rif frames=1", kHudsonRefusedLevelCharacter);
	Refused("-hudson level=avp_rifs\\Derelict frames=1", kHudsonRefusedLevelCharacter);
	Refused("-hudson level=Custom/Derelict frames=1", kHudsonRefusedLevelCharacter);
	Refused("-hudson level=a=b frames=1", kHudsonRefusedLevelCharacter);
	Refused("-hudson level=a%s frames=1", kHudsonRefusedLevelCharacter);

	Refused("-hudson level=a frames=", kHudsonRefusedFramesNotANumber);
	Refused("-hudson level=a frames=-1", kHudsonRefusedFramesNotANumber);
	Refused("-hudson level=a frames=+1", kHudsonRefusedFramesNotANumber);
	Refused("-hudson level=a frames=1x", kHudsonRefusedFramesNotANumber);
	Refused("-hudson level=a frames=0x10", kHudsonRefusedFramesNotANumber);
	Refused("-hudson level=a frames=1234567890", kHudsonRefusedFramesNotANumber);
	Refused("-hudson level=a frames=99999999999999999999", kHudsonRefusedFramesNotANumber);
	Refused("-hudson level=a frames=0", kHudsonRefusedFramesOutOfRange);
	Refused("-hudson level=a frames=1000001", kHudsonRefusedFramesOutOfRange);

	Refused("-hudson level=a frames=1 seconds=x", kHudsonRefusedSecondsNotANumber);
	Refused("-hudson level=a frames=1 seconds=9", kHudsonRefusedSecondsOutOfRange);
	Refused("-hudson level=a frames=1 seconds=14401", kHudsonRefusedSecondsOutOfRange);

	// idle= is gone (2026-12-01, the owner: "JUST RUN THE TESTS"): no run waits for the machine to be left alone. An older script's idle= is refused as
	// any word the run doesn't know, never quietly dropped, so the script can't think it was obeyed
	Refused("-hudson level=a frames=1 idle=120", kHudsonRefusedUnknownName);
	Refused("-hudson level=a frames=1 idle=0", kHudsonRefusedUnknownName);

	Refused("-hudson level=a frames=1 rooms=x", kHudsonRefusedRoomsNotANumber);
	Refused("-hudson level=a frames=1 rooms=-1", kHudsonRefusedRoomsNotANumber);
	Refused("-hudson level=a frames=1 rooms=1001", kHudsonRefusedRoomsOutOfRange);
	Refused("-hudson level=a frames=1 machine=nobody", kHudsonRefusedMachineUnknown);
	Refused("-hudson level=a frames=1 machine=shared show=no", kHudsonRefusedShowNotYes);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=maybe", kHudsonRefusedVisionUnknown);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check break=light", kHudsonRefusedBreakUnknown);
	Refused("-hudson level=a frames=1 rooms=1 lamp=dim", kHudsonRefusedLampUnknown);
	Refused("-hudson level=a frames=1 rooms=1 lamp=", kHudsonRefusedLampUnknown);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lamp=off", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 lampkind=glow", kHudsonRefusedLampKindUnknown);
	Refused("-hudson level=a frames=1 rooms=1 lampkind=real lampkind=real", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 lampkind=real lampat=hat", kHudsonRefusedLampAtUnknown);
	Refused("-hudson level=a frames=1 rooms=1 lampkind=real lampat=wide lampat=wide", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 lampat=wide", kHudsonRefusedLampWordsWithoutReal);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check lamp=on", kHudsonRefusedLampSpoilsComparing);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check lamp=blink", kHudsonRefusedLampSpoilsComparing);
	Refused("-hudson level=a frames=1 rooms=1 views=3 wall=hive01 wallroom=hole compare=relief record=pictures lighting=relief lamp=on", kHudsonRefusedLampSpoilsComparing);
	Refused("-hudson level=a frames=1 rooms=1 lampbeam=yes", kHudsonRefusedUnknownName);
	Refused("-hudson level=a frames=1 rooms=1 record=video", kHudsonRefusedVideoMeasuresTime);
	Refused("-hudson level=a frames=1 rooms=1 machine=alone record=video", kHudsonRefusedVideoMeasuresTime);
	Refused("-hudson level=a frames=1 machine=shared net=both", kHudsonRefusedNetUnknown);
	Refused("-hudson level=a frames=1 machine=shared net=", kHudsonRefusedNetUnknown);
	Refused("-hudson level=a frames=1 machine=shared net=host net=host", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 net=host", kHudsonRefusedNetMeasuresTime);
	Refused("-hudson level=a frames=1 machine=alone net=join", kHudsonRefusedNetMeasuresTime);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared net=host", kHudsonRefusedNetNotAlone);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared net=join", kHudsonRefusedNetNotAlone);
	Refused("-hudson level=a frames=1 machine=shared net=host strategies=list", kHudsonRefusedNetNotAlone);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=no break=video", kHudsonRefusedBreakVideoWithoutVideo);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=yes", kHudsonRefusedFilmUnknown);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=maybe", kHudsonRefusedFilmUnknown);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=", kHudsonRefusedFilmUnknown);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=no film=no", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared record=video film=no", kHudsonRefusedFilmBothWays);
	// film=menus and pagehold= (added 2026-11-10 by Melanikus (Third) for the AvP port): a film that starts at the menus needs a run with a
	// film, and pagehold= needs film=menus
	Refused("-hudson level=a frames=1 rooms=1 film=menus", kHudsonRefusedFilmMenusWithoutFilm);
	Refused("-hudson level=a frames=1 rooms=1 machine=alone film=menus", kHudsonRefusedFilmMenusWithoutFilm);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared record=numbers film=menus", kHudsonRefusedFilmMenusWithoutFilm);
	Refused("-hudson level=a frames=1 rooms=1 record=video film=menus", kHudsonRefusedVideoMeasuresTime);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=menus film=no", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=Menus", kHudsonRefusedFilmUnknown);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared pagehold=4", kHudsonRefusedPageHoldWithoutFilmMenus);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=no pagehold=4", kHudsonRefusedPageHoldWithoutFilmMenus);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=menus pagehold=0", kHudsonRefusedPageHoldOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=menus pagehold=11", kHudsonRefusedPageHoldOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=menus pagehold=-1", kHudsonRefusedPageHoldNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=menus pagehold=x", kHudsonRefusedPageHoldNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=menus pagehold=", kHudsonRefusedPageHoldNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared film=menus pagehold=4 pagehold=4", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 machine=shared record=numbers break=video", kHudsonRefusedBreakVideoWithoutVideo);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check bright=no", kHudsonRefusedBrightNotYes);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check bright=yes bright=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief bright=yes", kHudsonRefusedBrightWithoutVision);
	Refused("-hudson level=a frames=1 record=pictures", kHudsonRefusedPicturesWithoutRooms);
	Refused("-hudson level=a frames=1 gun=0", kHudsonRefusedGunNotASlot);
	Refused("-hudson level=a frames=1 gun=16", kHudsonRefusedGunNotASlot);
	Refused("-hudson level=a frames=1 play=yes playgun=0", kHudsonRefusedGunNotASlot);
	Refused("-hudson level=a frames=1 play=yes playgun=15", kHudsonRefusedGunNotASlot);
	Refused("-hudson level=a frames=1 play=yes stepseconds=9", kHudsonRefusedStepSeconds);
	Refused("-hudson level=a frames=1 play=yes stepseconds=601", kHudsonRefusedStepSeconds);
	Refused("-hudson level=a frames=1 play=yes stepseconds=0", kHudsonRefusedStepSeconds);
	Refused("-hudson level=a frames=1 play=yes stepseconds=-30", kHudsonRefusedStepSeconds);
	Refused("-hudson level=a frames=1 play=yes stepseconds=thirty", kHudsonRefusedStepSeconds);
	Refused("-hudson level=a frames=1 play=yes stepseconds=", kHudsonRefusedStepSeconds);
	Refused("-hudson level=a frames=1 play=yes stepseconds=30 stepseconds=30", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 stepseconds=30", kHudsonRefusedStepSecondsWithoutPlay);
	Refused("-hudson level=a frames=1 play=yes playgun=ten", kHudsonRefusedGunNotASlot);
	Refused("-hudson level=a frames=1 play=yes playgun=10 playgun=10", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 gun=x", kHudsonRefusedGunNotASlot);
	Refused("-hudson level=a frames=1 gun=10 gun=10", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 gun=10", kHudsonRefusedGunWithAMarine);
	Refused("-hudson level=a frames=1 gun=7 species=queen", kHudsonRefusedSpeciesNotPredator);
	Refused("-hudson level=a frames=1 gun=7 species=alien", kHudsonRefusedAlienWithGun);
	Refused("-hudson level=a frames=1 species=alien", kHudsonRefusedSpeciesWithoutGun);
	Refused("-hudson level=a frames=1 meets=no", kHudsonRefusedMeetsNotYes);
	Refused("-hudson level=a frames=1 meets=yes meets=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 meets=yes meetsagain=0", kHudsonRefusedMeetsAgainNotANumber);
	Refused("-hudson level=a frames=1 meets=yes meetsagain=3601", kHudsonRefusedMeetsAgainNotANumber);
	Refused("-hudson level=a frames=1 meets=yes meetsagain=-5", kHudsonRefusedMeetsAgainNotANumber);
	Refused("-hudson level=a frames=1 meets=yes meetsagain=ten", kHudsonRefusedMeetsAgainNotANumber);
	Refused("-hudson level=a frames=1 meets=yes meetsagain=", kHudsonRefusedMeetsAgainNotANumber);
	Refused("-hudson level=a frames=1 meets=yes meetsagain=99999999999999999999", kHudsonRefusedMeetsAgainNotANumber);
	Refused("-hudson level=a frames=1 meets=yes meetsagain=10 meetsagain=10", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 meetsagain=10", kHudsonRefusedMeetsAgainWithoutMeets);
	Refused("-hudson level=a frames=1 listplace=x", kHudsonRefusedListPlaceNotANumber);
	Refused("-hudson level=a frames=1 listplace=-1", kHudsonRefusedListPlaceNotANumber);
	Refused("-hudson level=a frames=1 listplace=1000", kHudsonRefusedListPlaceNotANumber);
	Refused("-hudson level=a frames=1 listplace=13 listplace=13", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 listplace=13 species=alien", kHudsonRefusedListPlaceWithSpecies);
	Refused("-hudson level=a frames=1 listplace=13 species=predator", kHudsonRefusedListPlaceWithSpecies);
	Refused("-hudson level=a frames=1 listplace=13 gun=10 class=shotgun", kHudsonRefusedListPlaceWithClass);
	Refused("-hudson level=a frames=1 machine=shared listplace=13 net=host", kHudsonRefusedListPlaceWithNet);
	Refused("-hudson level=a frames=1 dieat=0", kHudsonRefusedDieAtNotANumber);
	Refused("-hudson level=a frames=1 dieat=3601", kHudsonRefusedDieAtNotANumber);
	Refused("-hudson level=a frames=1 dieat=x", kHudsonRefusedDieAtNotANumber);
	Refused("-hudson level=a frames=1 save=0", kHudsonRefusedSaveNotANumber);
	Refused("-hudson level=a frames=1 save=3601", kHudsonRefusedSaveNotANumber);
	Refused("-hudson level=a frames=1 save=x", kHudsonRefusedSaveNotANumber);
	Refused("-hudson level=a frames=1 save=-5", kHudsonRefusedSaveNotANumber);
	Refused("-hudson level=a frames=1 save=5 save=5", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=host save=5", kHudsonRefusedSaveInANetGame);
	Refused("-hudson level=invasion frames=5 machine=shared net=join save=5", kHudsonRefusedSaveInANetGame);
	Refused("-hudson level=derelict frames=5 custommap=My_map save=5 loadat=5", kHudsonRefusedLoadAtWithoutSave);
	Refused("-hudson level=derelict frames=5 loadat=9", kHudsonRefusedLoadAtWithoutSave);
	// saveafterload=: a second save, that many seconds after loadat='s load, so the state a load made can be read (added 2026-12-22): it needs loadat= (and so save=),
	// and a number of seconds from 1 to 3600, once
	Refused("-hudson level=derelict frames=5 saveafterload=5", kHudsonRefusedSaveAfterLoadWithoutLoad);
	Refused("-hudson level=derelict frames=5 save=5 saveafterload=5", kHudsonRefusedSaveAfterLoadWithoutLoad);
	Refused("-hudson level=derelict frames=5 save=5 loadat=9 saveafterload=0", kHudsonRefusedSaveAfterLoadNotANumber);
	Refused("-hudson level=derelict frames=5 save=5 loadat=9 saveafterload=-5", kHudsonRefusedSaveAfterLoadNotANumber);
	Refused("-hudson level=derelict frames=5 save=5 loadat=9 saveafterload=3601", kHudsonRefusedSaveAfterLoadNotANumber);
	Refused("-hudson level=derelict frames=5 save=5 loadat=9 saveafterload=x", kHudsonRefusedSaveAfterLoadNotANumber);
	Refused("-hudson level=derelict frames=5 save=5 loadat=9 saveafterload=5 saveafterload=5", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 restartat=0", kHudsonRefusedRestartAtNotANumber);
	Refused("-hudson level=a frames=1 restartat=3601", kHudsonRefusedRestartAtNotANumber);
	Refused("-hudson level=a frames=1 restartat=x", kHudsonRefusedRestartAtNotANumber);
	Refused("-hudson level=a frames=1 restartat=5 restartat=5", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=host restartat=5", kHudsonRefusedRestartAtInANetGame);
	// Drake's MUST 1 on f3b96f12: class= and listplace= start a skirmish, which the game plays as a network game (AvP.Network = I_Host), so it saves none
	Refused("-hudson level=invasion frames=5 gun=1 class=shotgun save=5", kHudsonRefusedSaveInASkirmish);
	Refused("-hudson level=a frames=1 listplace=13 save=5", kHudsonRefusedSaveInASkirmish);
	// loadatstart= (added 2026-12-29): the save an EARLIER run made is loaded at the first frame; only yes, once, alone of the other saves and loads, and in single player
	Refused("-hudson level=a frames=1 loadatstart=no", kHudsonRefusedLoadAtStartNotYes);
	Refused("-hudson level=a frames=1 loadatstart=1", kHudsonRefusedLoadAtStartNotYes);
	Refused("-hudson level=a frames=1 loadatstart=", kHudsonRefusedLoadAtStartNotYes);
	Refused("-hudson level=a frames=1 loadatstart=yes loadatstart=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 save=5 loadatstart=yes", kHudsonRefusedLoadAtStartWithOtherSave);
	Refused("-hudson level=a frames=1 loadat=9 loadatstart=yes", kHudsonRefusedLoadAtStartWithOtherSave);
	Refused("-hudson level=a frames=1 save=5 loadat=9 loadatstart=yes", kHudsonRefusedLoadAtStartWithOtherSave);
	Refused("-hudson level=a frames=1 save=5 loadat=9 saveafterload=5 loadatstart=yes", kHudsonRefusedLoadAtStartWithOtherSave);
	Refused("-hudson level=a frames=1 restartat=5 loadatstart=yes", kHudsonRefusedLoadAtStartWithOtherSave);
	Refused("-hudson level=invasion frames=5 machine=shared net=host loadatstart=yes", kHudsonRefusedLoadAtStartInAGame);
	Refused("-hudson level=invasion frames=5 gun=1 class=shotgun loadatstart=yes", kHudsonRefusedLoadAtStartInAGame);
	Refused("-hudson level=a frames=1 listplace=13 loadatstart=yes", kHudsonRefusedLoadAtStartInAGame);
	Refused("-hudson level=a frames=1 levelfilms=no", kHudsonRefusedLevelFilmsNotYes);
	Refused("-hudson level=a frames=1 levelfilms=yes levelfilms=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 levelfilms=yes filmskip=0", kHudsonRefusedFilmSkipNotANumber);
	Refused("-hudson level=a frames=1 levelfilms=yes filmskip=3601", kHudsonRefusedFilmSkipNotANumber);
	Refused("-hudson level=a frames=1 levelfilms=yes filmskip=x", kHudsonRefusedFilmSkipNotANumber);
	Refused("-hudson level=a frames=1 levelfilms=yes filmskip=1 filmskip=1", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 filmskip=5", kHudsonRefusedFilmSkipWithoutFilms);
	Refused("-hudson level=a frames=1 screen=left", kHudsonRefusedScreenWord);
	Refused("-hudson level=a frames=1 screen=main screen=main", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 windowsof=0", kHudsonRefusedWindowsOf);
	Refused("-hudson level=a frames=1 windowsof=5", kHudsonRefusedWindowsOf);
	Refused("-hudson level=a frames=1 windowsof=x", kHudsonRefusedWindowsOf);
	Refused("-hudson level=a frames=1 windowsof=2 windowsof=2", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 windowslot=4 windowsof=4", kHudsonRefusedWindowSlot);
	Refused("-hudson level=a frames=1 windowslot=x windowsof=4", kHudsonRefusedWindowSlot);
	Refused("-hudson level=a frames=1 windowslot=-1 windowsof=4", kHudsonRefusedWindowSlot);
	Refused("-hudson level=a frames=1 windowslot=2 windowsof=2", kHudsonRefusedWindowSlot);
	Refused("-hudson level=a frames=1 windowslot=1", kHudsonRefusedWindowSlot);
	Refused("-hudson level=a frames=1 windowslot=0 windowslot=0", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 screen=main windowsof=2", kHudsonRefusedWindowPartsOnMain);
	Refused("-hudson level=a frames=1 screen=main windowslot=0", kHudsonRefusedWindowPartsOnMain);
	Refused("-hudson level=a frames=1 screen=main windowsof=2 windowbig=1", kHudsonRefusedWindowPartsOnMain);
	// windowbig= on its own: it's the main screen that refuses it, before windowbig= is asked whether there are two windows
	Refused("-hudson level=a frames=1 screen=main windowbig=1", kHudsonRefusedWindowPartsOnMain);
	// screen=away: nothing that shares out the second screen, or brings the window forward, goes with it (added 2026-12-05 for the AvP port)
	Refused("-hudson level=a frames=1 screen=away windowsof=2", kHudsonRefusedWindowPartsAway);
	Refused("-hudson level=a frames=1 screen=away windowslot=0", kHudsonRefusedWindowPartsAway);
	Refused("-hudson level=a frames=1 screen=away windowbig=1", kHudsonRefusedWindowPartsAway);
	Refused("-hudson level=a frames=1 screen=away machine=shared show=yes", kHudsonRefusedShowAway);
	Refused("-hudson level=a frames=1 screen=away screen=main", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 windowsof=2 windowbig=2", kHudsonRefusedWindowBig);
	Refused("-hudson level=a frames=1 windowsof=2 windowbig=-1", kHudsonRefusedWindowBig);
	Refused("-hudson level=a frames=1 windowsof=2 windowbig=x", kHudsonRefusedWindowBig);
	Refused("-hudson level=a frames=1 windowsof=3 windowbig=1", kHudsonRefusedWindowBig);
	Refused("-hudson level=a frames=1 windowbig=0", kHudsonRefusedWindowBig);
	Refused("-hudson level=a frames=1 windowsof=2 windowbig=1 windowbig=1", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=", kHudsonRefusedSiegeEmpty);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", kHudsonRefusedSiegeTooLong);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a.b", kHudsonRefusedSiegeCharacter);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siege=a", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 siege=base", kHudsonRefusedSiegeNeedsAPair);
	Refused("-hudson level=invasion frames=5 machine=shared net=host siege=base", kHudsonRefusedSiegeNeedsAPair);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes botfight=marine siege=base", kHudsonRefusedSiegeNeedsAPair);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siegefrom=", kHudsonRefusedSiegeFromEmpty);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siegefrom=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", kHudsonRefusedSiegeFromTooLong);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siegefrom=a.b", kHudsonRefusedSiegeFromCharacter);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siegefrom=a siegefrom=a", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siegefrom=a", kHudsonRefusedSiegeFromWithoutSiege);

	// access= and answer= (the presses a player makes, for the local rehearsal of beta.2's flow, 2026-11-09)
	{
		HudsonPlan plan;
		Check(HudsonPlan_Read("-hudson level=invasion frames=5", &plan) == 0 && plan.accessPress == kHudsonAccessNone &&
			plan.answerPress == kHudsonAnswerNone, "a run presses nothing on the menus unless it asks");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 access=request", &plan) == 0 && plan.accessPress == kHudsonAccessRequest &&
			plan.accessWaitSeconds == kHudsonDefaultAccessWaitSeconds, "access=request presses Request access");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 access=check accesswait=90", &plan) == 0 && plan.accessPress == kHudsonAccessCheck &&
			plan.accessWaitSeconds == 90, "access=check presses Check again, accesswait= seconds later");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host answer=letin", &plan) == 0 &&
			plan.answerPress == kHudsonAnswerLetIn && plan.answerAfterSeconds == kHudsonDefaultAnswerAfterSeconds, "answer=letin: the host presses Let in");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host answer=no answerafter=10", &plan) == 0 &&
			plan.answerPress == kHudsonAnswerSayNo && plan.answerAfterSeconds == 10, "answer=no presses Say no, answerafter= seconds after the rows come");
	}
	Refused("-hudson level=invasion frames=5 access=yes", kHudsonRefusedAccessWord);
	// access=newid made a new identity; no identity is kept since version 118, so there's none to make (modified 2026-12-03 for the AvP port)
	Refused("-hudson level=invasion frames=5 access=newid", kHudsonRefusedAccessWord);
	Refused("-hudson level=invasion frames=5 access=request access=check", kHudsonRefusedAskedTwice);
	// An access run stays at the menus: it never starts a network game
	Refused("-hudson level=invasion frames=5 machine=shared net=host access=request", kHudsonRefusedAccessWithNet);
	Refused("-hudson level=invasion frames=5 machine=shared net=join access=check", kHudsonRefusedAccessWithNet);
	// The list takes one call a minute from one address, so Check again is never pressed within it
	Refused("-hudson level=invasion frames=5 access=check accesswait=60", kHudsonRefusedAccessWaitOutOfRange);
	Refused("-hudson level=invasion frames=5 access=check accesswait=3601", kHudsonRefusedAccessWaitOutOfRange);
	Refused("-hudson level=invasion frames=5 access=check accesswait=soon", kHudsonRefusedAccessWaitNotANumber);
	Refused("-hudson level=invasion frames=5 access=check accesswait=90 accesswait=90", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 access=request accesswait=90", kHudsonRefusedAccessWaitWithoutCheck);
	Refused("-hudson level=invasion frames=5 accesswait=90", kHudsonRefusedAccessWaitWithoutCheck);

	// menus=pictures (added 2026-11-10 by Melanikus for the AvP port): four of the menus' pages pictured, for comparing how they're drawn
	{
		HudsonPlan plan;
		Check(HudsonPlan_Read("-hudson level=invasion frames=5", &plan) == 0 && !plan.menuPictures, "a run pictures the menus only when it asks");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 menus=pictures", &plan) == 0 && plan.menuPictures && plan.accessPress == kHudsonAccessNone &&
			plan.netMode == kHudsonNetNone, "menus=pictures pictures the menus, and presses nothing on the access page");
	}
	Refused("-hudson level=invasion frames=5 menus=yes", kHudsonRefusedMenusWord);
	Refused("-hudson level=invasion frames=5 menus=pictures menus=pictures", kHudsonRefusedAskedTwice);
	// It stays at the menus and only pictures them: never a network run, nor an access run
	Refused("-hudson level=invasion frames=5 machine=shared net=host menus=pictures", kHudsonRefusedMenusWithOthers);
	Refused("-hudson level=invasion frames=5 menus=pictures access=request", kHudsonRefusedMenusWithOthers);
	Refused("-hudson level=invasion frames=5 machine=shared net=host answer=maybe", kHudsonRefusedAnswerWord);
	Refused("-hudson level=invasion frames=5 machine=shared net=host answer=letin answer=no", kHudsonRefusedAskedTwice);
	// #195 (added 2026-11-10 by Melanikus (Third)): -relayhost lets every joiner in without asking, so answer='s rows would never come.
	// The nyc3 pair of 2026-11-10 had both, and its host answered nobody. -askjoiners hosts the same way and asks.
	Refused("-dev -relayhost -netv2 -hudson level=invasion frames=5 machine=shared net=host answer=letin", kHudsonRefusedAnswerWithRelayHost);
	Refused("-dev -relayhost -hudson level=invasion frames=5 machine=shared net=host answer=no", kHudsonRefusedAnswerWithRelayHost);
	{
		HudsonPlan plan;
		Check(HudsonPlan_Read("-dev -askjoiners -netv2 -hudson level=invasion frames=5 machine=shared net=host answer=letin", &plan) == 0 && plan.answerPress == kHudsonAnswerLetIn,
			"#195: a host started with -askjoiners may answer");
		Check(HudsonPlan_Read("-dev -relayhost -askjoiners -hudson level=invasion frames=5 machine=shared net=host answer=letin", &plan) == 0,
			"and so may one with -relayhost and -askjoiners, which asks too (relay_auto.h)");
		Check(HudsonPlan_Read("-dev -relayhost -hudson level=invasion frames=5 machine=shared net=host", &plan) == 0 && plan.answerPress == kHudsonAnswerNone,
			"and -relayhost alone, with no answer=, still lets every joiner in, as before");
		Check(HudsonPlan_Read("-dev -relayhostx -hudson level=invasion frames=5 machine=shared net=host answer=letin", &plan) == 0,
			"only -relayhost as a word of its own counts, as the game reads it");
	}
	// The answer is a host's
	Refused("-hudson level=invasion frames=5 machine=shared net=join answer=letin", kHudsonRefusedAnswerWithoutHost);
	Refused("-hudson level=invasion frames=5 answer=letin", kHudsonRefusedAnswerWithoutHost);
	// Well inside the 20 s a Hudson joiner waits for the host's word
	Refused("-hudson level=invasion frames=5 machine=shared net=host answer=letin answerafter=0", kHudsonRefusedAnswerAfterOutOfRange);
	Refused("-hudson level=invasion frames=5 machine=shared net=host answer=letin answerafter=16", kHudsonRefusedAnswerAfterOutOfRange);
	Refused("-hudson level=invasion frames=5 machine=shared net=host answer=letin answerafter=x", kHudsonRefusedAnswerAfterNotANumber);
	Refused("-hudson level=invasion frames=5 machine=shared net=host answerafter=3", kHudsonRefusedAnswerAfterWithoutAnswer);
	// findgames=yes: a joiner's way in, as a player's, through Find Games
	{
		HudsonPlan plan;
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=join findgames=yes", &plan) == 0 && plan.findGames,
			"findgames=yes: the joiner presses Find Games and the list's game");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=join", &plan) == 0 && !plan.findGames,
			"and without it the list's game is joined from the code, as before");
	}
	Refused("-hudson level=invasion frames=5 machine=shared net=join findgames=no", kHudsonRefusedFindGamesWord);
	Refused("-hudson level=invasion frames=5 machine=shared net=join findgames=yes findgames=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=host findgames=yes", kHudsonRefusedFindGamesWithoutJoin);
	Refused("-hudson level=invasion frames=5 findgames=yes", kHudsonRefusedFindGamesWithoutJoin);

	// yespage= and hostrow= (added 2026-11-10 by Melanikus (Third) for the AvP port): the yes page an access run's first press opens, and
	// a host through the Multiplayer page's Host row
	{
		HudsonPlan plan;
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 access=request yespage=yes", &plan) == 0 && plan.yesPage == kHudsonYesPageYes,
			"yespage=yes: an access run sees the yes page and presses Yes");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 access=check yespage=no", &plan) == 0 && plan.yesPage == kHudsonYesPageNo,
			"yespage=no: and No, with access=check too");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 access=request", &plan) == 0 && plan.yesPage == kHudsonYesPageNone,
			"and without it a run's line needs no yes, as before");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=New_York", &plan) == 0 && plan.hostRow == kHudsonHostRowOnline,
			"hostrow=online: the host hosts online through the Host row");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host", &plan) == 0 && plan.hostRow == kHudsonHostRowNone,
			"and without it the host hosts from the code, as before");
	}
	Refused("-hudson level=invasion frames=5 access=request yespage=maybe", kHudsonRefusedYesPageWord);
	Refused("-hudson level=invasion frames=5 access=request yespage=yes yespage=no", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 yespage=yes", kHudsonRefusedYesPageWithoutAccess);
	Refused("-hudson level=invasion frames=5 machine=shared net=join yespage=yes", kHudsonRefusedYesPageWithoutAccess);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=away", kHudsonRefusedHostRowWord);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=athome", kHudsonRefusedHostRowWord);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hostrow=online", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=join typed=yes", kHudsonRefusedUnknownName);
	Refused("-hudson level=invasion frames=5 machine=shared net=join hostrow=online", kHudsonRefusedHostRowWithoutHost);
	Refused("-hudson level=invasion frames=5 hostrow=online", kHudsonRefusedHostRowWithoutHost);
	Refused("-dev -relayhost -hudson level=invasion frames=5 machine=shared net=host hostrow=online", kHudsonRefusedHostRowWithRelayAuto);
	Refused("-dev -askjoiners -hudson level=invasion frames=5 machine=shared net=host hostrow=online", kHudsonRefusedHostRowWithRelayAuto);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes hostrow=online", kHudsonRefusedHostRowWithCoop);

	// hoston= and joinon= (added 2026-11-11 by Melanikus (Third) for the AvP port): the server a host through the rows chooses, and the one
	// whose game a Find games run joins, each by its servers.cfg name with _ for a space; a host through the rows always names one
	{
		HudsonPlan plan;
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=New_York", &plan) == 0 &&
			strcmp(plan.hostOn, "New York") == 0 && plan.joinOn[0] == 0,
			"hoston=New_York: the host chooses \"New York\", its _ a space again, and joins nothing");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=Friends", &plan) == 0 && strcmp(plan.hostOn, "Friends") == 0,
			"hoston=Friends: a one-word name is itself");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=eu-1.b_c", &plan) == 0 && strcmp(plan.hostOn, "eu-1.b c") == 0,
			"hoston= takes -, . and digits as they are");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=abcdefghijklmnopqrstuvwxyz01234", &plan) == 0 &&
			strcmp(plan.hostOn, "abcdefghijklmnopqrstuvwxyz01234") == 0,
			"hoston= takes a name of 31, servers.cfg's longest");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=join findgames=yes joinon=New_York", &plan) == 0 &&
			strcmp(plan.joinOn, "New York") == 0 && plan.hostOn[0] == 0,
			"joinon=New_York: Find games joins only a game New York listed");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=join findgames=yes", &plan) == 0 && plan.joinOn[0] == 0,
			"and without joinon= any game it may join, as before");
	}
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online", kHudsonRefusedHostRowWithoutHostOn);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hoston=New_York", kHudsonRefusedHostOnWithoutHostRow);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=", kHudsonRefusedHostOnName);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=_York", kHudsonRefusedHostOnName);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=New_", kHudsonRefusedHostOnName);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=New__York", kHudsonRefusedHostOnName);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=New/York", kHudsonRefusedHostOnName);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=abcdefghijklmnopqrstuvwxyz012345", kHudsonRefusedHostOnName);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostrow=online hoston=New_York hoston=Friends", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=join joinon=New_York", kHudsonRefusedJoinOnWithoutFindGames);
	Refused("-hudson level=invasion frames=5 machine=shared net=join findgames=yes joinon=New%York", kHudsonRefusedJoinOnName);
	Refused("-hudson level=invasion frames=5 machine=shared net=join findgames=yes joinon=New_York joinon=New_York", kHudsonRefusedAskedTwice);

	// remoterelay= (server #14's run through a relay on another machine, 2026-11-09): its address, once, with net=. Modified 2026-11-10 by
	// Melanikus for the AvP port (#175): an address's digits and dots, as a servers.cfg line has only an address; a name is refused. Each
	// of these is 15 letters at most, so it's the letter that's refused and not the length, which is looked at first (above)
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=", kHudsonRefusedRemoteRelayEmpty);
	Refused(("-hudson level=invasion frames=5 machine=shared net=host remoterelay=" + std::string(kHudsonLongestRelayAddress + 1, '1')).c_str(), kHudsonRefusedRemoteRelayTooLong);
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=virginia.relay.avpx.test", kHudsonRefusedRemoteRelayTooLong);
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=relay.avpx.test", kHudsonRefusedRemoteRelayCharacter);
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=203.0.113.5a", kHudsonRefusedRemoteRelayCharacter);
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=203.0.113.5:443", kHudsonRefusedRemoteRelayCharacter);
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=-203.0.113.5", kHudsonRefusedRemoteRelayCharacter);
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=203.0.113.50 remoterelay=203.0.113.50", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 remoterelay=203.0.113.50", kHudsonRefusedRemoteRelayWithoutNet);
	// No hostile kind of run ever goes through a relay beyond this machine
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=203.0.113.50 hostile=yes", kHudsonRefusedRemoteRelayHostile);
	Refused("-hudson level=invasion frames=5 machine=shared net=join remoterelay=203.0.113.50 hostile=drain", kHudsonRefusedRemoteRelayHostile);
	Refused("-hudson level=invasion frames=5 machine=shared net=host remoterelay=203.0.113.50 hostile=watch", kHudsonRefusedRemoteRelayHostile);
	Refused("-hudson level=invasion frames=5 machine=shared net=join remoterelay=203.0.113.50 hostile=hold", kHudsonRefusedRemoteRelayHostile);
	Refused("-hudson level=invasion frames=5 machine=shared net=join remoterelay=203.0.113.50 hostile=flood", kHudsonRefusedRemoteRelayHostile);
	Refused("-hudson level=invasion frames=5 machine=shared net=host hostile=yes remoterelay=203.0.113.50", kHudsonRefusedRemoteRelayHostile);
	{
		HudsonPlan plan;

		Check(HudsonPlan_Read("-hudson level=derelict frames=5 custommap=My_map", &plan) == 0 && strcmp(plan.customMap, "My_map") == 0, "custommap= keeps a name a custom map can have");
	}

	Refused("-hudson level=derelict frames=5 custommap=", kHudsonRefusedCustomMapEmpty);
	Refused("-hudson level=derelict frames=5 custommap=..\\Maps", kHudsonRefusedCustomMapName);
	Refused("-hudson level=derelict frames=5 custommap=a.b", kHudsonRefusedCustomMapName);
	Refused("-hudson level=derelict frames=5 custommap=CON", kHudsonRefusedCustomMapName);
	Refused("-hudson level=derelict frames=5 custommap=1234567890123456789012345678901234567890", kHudsonRefusedCustomMapName);
	Refused("-hudson level=derelict frames=5 custommap=a custommap=b", kHudsonRefusedAskedTwice);
	// #229 (RIF-HOSTILE-1): menuread=all and levelstart= (Frost 2026-11-27)
	{
		HudsonPlan plan;

		Check(HudsonPlan_Read("-hudson level=derelict frames=600 custommap=My_map menuread=all levelstart=60", &plan) == 0 && plan.menuReadAll &&
			plan.levelStartSeconds == 60, "menuread=all and levelstart=60 with custommap=: the page reads every map, and the level has 60 s to start");
		Check(HudsonPlan_Read("-hudson level=derelict frames=5", &plan) == 0 && !plan.menuReadAll && plan.levelStartSeconds == 0,
			"without them: no reading of the page, and no limit on the level's start");
		Check(HudsonPlan_Read("-hudson level=derelict frames=5 levelstart=10", &plan) == 0 && plan.levelStartSeconds == 10,
			"levelstart= goes with any run, not only a custom map's: 10 is the least");
		Check(HudsonPlan_Read("-hudson level=derelict frames=5 levelstart=600", &plan) == 0 && plan.levelStartSeconds == 600, "and 600 the most");
	}

	Refused("-hudson level=derelict frames=5 custommap=My_map menuread=yes", kHudsonRefusedMenuReadValue);
	Refused("-hudson level=derelict frames=5 custommap=My_map menuread=", kHudsonRefusedMenuReadValue);
	Refused("-hudson level=derelict frames=5 menuread=all", kHudsonRefusedMenuReadWithoutCustomMap);
	Refused("-hudson level=derelict frames=5 custommap=My_map menuread=all menuread=all", kHudsonRefusedAskedTwice);

	// mapstarts=any (2026-12-23): custommap= may name a map with multiplayer starts
	{
		HudsonPlan plan;

		Check(HudsonPlan_Read("-hudson level=derelict frames=5 custommap=My_map mapstarts=any", &plan) == 0 && plan.mapStartsAny && strcmp(plan.customMap, "My_map") == 0,
			"mapstarts=any with custommap=: the map may be one with multiplayer starts");
		Check(HudsonPlan_Read("-hudson level=derelict frames=5 custommap=My_map", &plan) == 0 && !plan.mapStartsAny, "and without the word it may not");
	}

	Refused("-hudson level=derelict frames=5 custommap=My_map mapstarts=yes", kHudsonRefusedMapStartsValue);
	Refused("-hudson level=derelict frames=5 custommap=My_map mapstarts=", kHudsonRefusedMapStartsValue);
	Refused("-hudson level=derelict frames=5 custommap=My_map mapstarts=anything", kHudsonRefusedMapStartsValue);
	Refused("-hudson level=derelict frames=5 mapstarts=any", kHudsonRefusedMapStartsWithoutCustomMap);
	Refused("-hudson level=derelict frames=5 custommap=My_map mapstarts=any mapstarts=any", kHudsonRefusedAskedTwice);
	Refused("-hudson level=derelict frames=5 levelstart=9", kHudsonRefusedLevelStart);
	Refused("-hudson level=derelict frames=5 levelstart=601", kHudsonRefusedLevelStart);
	Refused("-hudson level=derelict frames=5 levelstart=0", kHudsonRefusedLevelStart);
	Refused("-hudson level=derelict frames=5 levelstart=-5", kHudsonRefusedLevelStart);
	Refused("-hudson level=derelict frames=5 levelstart=", kHudsonRefusedLevelStart);
	Refused("-hudson level=derelict frames=5 levelstart=6x", kHudsonRefusedLevelStart);
	Refused("-hudson level=derelict frames=5 levelstart=60 levelstart=60", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siegefar=", kHudsonRefusedSiegeFarEmpty);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siegefar=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", kHudsonRefusedSiegeFarTooLong);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siegefar=a.b", kHudsonRefusedSiegeFarCharacter);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siege=a siegefar=a siegefar=a", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes siegefar=a", kHudsonRefusedSiegeFarWithoutSiege);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes look=maybe", kHudsonRefusedLookNotYesOrNo);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes look=yes look=no", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 look=yes", kHudsonRefusedLookNeedsAPair);
	Refused("-hudson level=invasion frames=5 machine=shared net=host look=no", kHudsonRefusedLookNeedsAPair);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes coopwalk=yes look=yes", kHudsonRefusedLookNeedsAPair);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes hostile=yes look=yes", kHudsonRefusedLookNeedsAPair);
	Refused("-hudson level=a frames=1 dieat=5 dieat=5", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 difficulty=impossible", kHudsonRefusedDifficultyUnknown);
	Refused("-hudson level=a frames=1 difficulty=", kHudsonRefusedDifficultyUnknown);
	Refused("-hudson level=a frames=1 difficulty=hard difficulty=hard", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 coopend=5", kHudsonRefusedCoopWithoutNet);
	{
		HudsonPlan plan;
		Check(HudsonPlan_Read("-hudson level=a frames=1 listplace=13", &plan) == 0 && plan.listPlaceAsked && plan.listPlace == 13 && plan.meets, "listplace= is read, and it says what he meets");
		Check(HudsonPlan_Read("-hudson level=a frames=1 meets=yes species=alien", &plan) == 0 && plan.playAsAlien && plan.meets && !plan.listPlaceAsked, "an alien can be asked for, to say what he meets");
		Check(HudsonPlan_Read("-hudson level=a frames=1 meets=yes meetsagain=10", &plan) == 0 && plan.meets && plan.meetsAgainSeconds == 10, "meetsagain= is read");
		Check(HudsonPlan_Read("-hudson level=a frames=1 meets=yes meetsagain=1", &plan) == 0 && plan.meetsAgainSeconds == 1, "from 1 second");
		Check(HudsonPlan_Read("-hudson level=a frames=1 meets=yes meetsagain=3600", &plan) == 0 && plan.meetsAgainSeconds == 3600, "to an hour");
		Check(HudsonPlan_Read("-hudson level=a frames=1 meets=yes", &plan) == 0 && plan.meetsAgainSeconds == 0, "and he isn't read again unless asked");
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.difficulty == 1 && plan.dieAtSeconds == 0, "Medium, and he doesn't die, unless asked");
		Check(HudsonPlan_Read("-hudson level=a frames=1 difficulty=easy", &plan) == 0 && plan.difficulty == 0, "easy is the game's 0");
		Check(HudsonPlan_Read("-hudson level=a frames=1 difficulty=medium", &plan) == 0 && plan.difficulty == 1, "medium is 1");
		Check(HudsonPlan_Read("-hudson level=a frames=1 difficulty=hard", &plan) == 0 && plan.difficulty == 2, "hard is 2");
		Check(HudsonPlan_Read("-hudson level=a frames=1 dieat=12", &plan) == 0 && plan.dieAtSeconds == 12, "dieat= is read");
		// restartat= (added 2026-12-18 for the AvP port, AvP #468): the level started again as the in-game menu's Restart Level starts it
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.restartAtSeconds == 0, "a run starts no level again unless asked");
		Check(HudsonPlan_Read("-hudson level=a frames=1 restartat=9", &plan) == 0 && plan.restartAtSeconds == 9, "restartat= is read");
		Check(HudsonPlan_Read("-hudson level=a frames=1 restartat=1", &plan) == 0 && plan.restartAtSeconds == 1, "restartat= from 1 second");
		Check(HudsonPlan_Read("-hudson level=a frames=1 restartat=3600", &plan) == 0 && plan.restartAtSeconds == 3600, "restartat= to an hour");
		Check(HudsonPlan_Read("-hudson level=a frames=1 save=5 loadat=9 restartat=20", &plan) == 0 && plan.loadAtSeconds == 9 && plan.restartAtSeconds == 20,
			"restartat= goes with save= and loadat=");
		Check(HudsonPlan_Read("-hudson level=a frames=1 save=5 loadat=9 saveafterload=5", &plan) == 0 && plan.saveAfterLoadSeconds == 5,
			"saveafterload= goes with save= and loadat=, and is read");
		Check(HudsonPlan_Read("-hudson level=a frames=1 save=5 loadat=9", &plan) == 0 && plan.saveAfterLoadSeconds == 0, "without saveafterload= there is no second save");
		Check(HudsonPlan_Read("-hudson level=a frames=1 loadatstart=yes", &plan) == 0 && plan.loadAtStart && plan.loadAtSeconds == 0 && plan.saveAtSeconds == 0, "loadatstart=yes is read, alone: no seconds of its own");
		Check(HudsonPlan_Read("-hudson level=a frames=1 custommap=My_map mapstarts=any loadatstart=yes", &plan) == 0 && plan.loadAtStart, "loadatstart=yes goes with a custom map");
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && !plan.loadAtStart, "a run loads nothing at its start unless asked");
		// save= (Frost 2026-11-23, Bishop 2's card for #294's Hudson round): the game saved as the console's QUICKSAVE saves it, that many seconds in
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.saveAtSeconds == 0, "a run saves nothing unless asked");
		Check(HudsonPlan_Read("-hudson level=a frames=1 save=5", &plan) == 0 && plan.saveAtSeconds == 5, "save= is read");
		Check(HudsonPlan_Read("-hudson level=a frames=1 save=1", &plan) == 0 && plan.saveAtSeconds == 1, "save= from 1 second");
		Check(HudsonPlan_Read("-hudson level=a frames=1 save=3600", &plan) == 0 && plan.saveAtSeconds == 3600, "save= to an hour");
		Check(HudsonPlan_Read("-hudson level=a frames=1 save=5 dieat=12", &plan) == 0 && plan.saveAtSeconds == 5 && plan.dieAtSeconds == 12, "save= goes with dieat=");
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && !plan.levelFilms && plan.filmSkipSeconds == 0, "a run skips a level's films unless asked");
		Check(HudsonPlan_Read("-hudson level=a frames=1 levelfilms=yes filmskip=7", &plan) == 0 && plan.levelFilms && plan.filmSkipSeconds == 7, "levelfilms= and filmskip= are read");
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && !plan.lookAllTheTime, "a run that isn't a pair doesn't go on looking");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host", &plan) == 0 && !plan.lookAllTheTime, "nor does a pair with no campaign");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=join coop=yes", &plan) == 0 && !plan.lookAllTheTime, "a pair with no fight only has its smoke test");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes botfight=marine coopwalk=yes", &plan) == 0 && !plan.lookAllTheTime, "a walk turns him itself");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes botfight=marine", &plan) == 0 && plan.lookAllTheTime, "a fight goes on looking");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes botfight=marine look=no", &plan) == 0 && !plan.lookAllTheTime, "unless it's told not to");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes look=yes", &plan) == 0 && plan.lookAllTheTime, "and any pair on the campaign can be told to");
		{
			HudsonSmokeFacts facts;
			const char *why = "";

			memset(&facts, 0, sizeof(facts));
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeWaiting, "the smoke test waits for a body that hasn't come");
			facts.millisecondsWaiting = kHudsonSmokeMostWaitForABody - 1;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeWaiting, "as long as a joiner can be loading");
			facts.millisecondsWaiting = kHudsonSmokeMostWaitForABody;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeFailed && strcmp(why, "the other player's body never came") == 0, "and no longer");
			facts.bodyHere = true;
			facts.facing = true;
			facts.drawn = true;
			facts.wayClear = true;
			facts.millisecondsSeen = kHudsonSmokeLeastLook - 1;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeWaiting, "they look at each other for a while, even if it's all there at once");
			facts.millisecondsSeen = kHudsonSmokeLeastLook;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokePassed && why[0] == 0, "and then it passes");
			facts.facing = false;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeWaiting, "it's given time for what isn't true yet");
			facts.millisecondsSeen = kHudsonSmokeMostLook;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeFailed && strcmp(why, "he never came to face the other player") == 0, "but not for ever, and it says why");
			facts.facing = true;
			facts.drawn = false;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeFailed && strcmp(why, "the other player's body never came up on the screen") == 0, "a body that isn't drawn fails it");
			facts.drawn = true;
			facts.wayClear = false;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeFailed && strcmp(why, "something stands between them") == 0, "and so does a wall between them");
			facts.wayClear = true;
			facts.dead = true;
			facts.millisecondsSeen = 1;
			Check(HudsonPlan_SmokeVerdict(facts, &why) == kHudsonSmokeFailed && strcmp(why, "he died before it was done") == 0, "dying fails it at once");
		}
		// #203: a spot beside the other player, for a joiner that started too far away, needs floor, room and a clear view. Added 2026-11-10
		// by Melanikus (Third) for the AvP port
		Check(HudsonPlan_SmokeSpotIsGood(true, 1000, true, 1500, true), "#203: a spot with floor 1 m below, room above and a clear view will do");
		Check(HudsonPlan_SmokeSpotIsGood(true, 0, false, 0, true) && HudsonPlan_SmokeSpotIsGood(true, kHudsonSmokeMostDrop, true, kHudsonSmokeLeastHeadroom, true),
			"and so will one on the floor under open sky, or with the most drop and the least room");
		Check(!HudsonPlan_SmokeSpotIsGood(false, 0, false, 0, true), "but not one over nothing, where he'd fall out of the level");
		Check(!HudsonPlan_SmokeSpotIsGood(true, kHudsonSmokeMostDrop + 1, false, 0, true), "nor one over a drop deeper than 2.5 m");
		Check(!HudsonPlan_SmokeSpotIsGood(true, -1, false, 0, true), "nor one whose floor ray says less than nothing");
		Check(!HudsonPlan_SmokeSpotIsGood(true, 1000, true, kHudsonSmokeLeastHeadroom - 1, true), "nor one under a ceiling nearer than 1 m");
		Check(!HudsonPlan_SmokeSpotIsGood(true, 1000, false, 0, false), "nor one with something between it and the other player");
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && !plan.windowOnMainScreen && plan.windowSlot == 0 && plan.windowsTogether == 1, "a run's window goes on the second screen unless it says otherwise, alone there");
		Check(HudsonPlan_Read("-hudson level=a frames=1 screen=main", &plan) == 0 && plan.windowOnMainScreen, "screen=main keeps it on the main screen");
		Check(HudsonPlan_Read("-hudson level=a frames=1 screen=second", &plan) == 0 && !plan.windowOnMainScreen, "and screen=second is the same as saying nothing");
		// screen=away (added 2026-12-05 for the AvP port)
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && !plan.windowAway, "a run's window isn't sent away unless it says so");
		Check(HudsonPlan_Read("-hudson level=a frames=1 screen=away", &plan) == 0 && plan.windowAway && !plan.windowOnMainScreen, "screen=away sends it past every screen");
		Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared screen=away", &plan) == 0 && plan.vsyncOff, "and it doesn't wait for a screen, having none (half the frames if it did)");
		Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared screen=second", &plan) == 0 && !plan.vsyncOff, "a window on a screen still waits for it");
		{
			int left = 0, top = 0;

			// This machine's two screens: the second, 2560 wide, left of the main one, 2560 wide too (the log's "the window is at -2560 0")
			HudsonPlan_WindowAway(-2560, 0, 2560, 1936, &left, &top);
			Check(left == 2560 + 64 && top == 0, "screen=away: the window goes a gap past the right edge of every screen, at their top");
			HudsonPlan_WindowAway(-1920, -300, 1920, 1936, &left, &top);
			Check(left == 1920 + 64 && top == -300, "and at the top of the highest screen, not at 0");
			HudsonPlan_WindowAway(0, 0, 31000, 1936, &left, &top);
			Check(left == -64 - 1936, "screens reaching near the largest place a window can have: it goes past their left edge instead");
			HudsonPlan_WindowAway(0, 0, 1920, -5, &left, &top);
			Check(left == 1920 + 64, "a width that isn't more than 0 counts as none");
		}
		Check(HudsonPlan_Read("-hudson level=a frames=1 windowslot=3 windowsof=4", &plan) == 0 && plan.windowSlot == 3 && plan.windowsTogether == 4, "windowslot= and windowsof= are read");
		{
			int left = 0, top = 0, width = 1936, height = 1119;

			HudsonPlan_WindowPlace(-2560, 0, 1707, 1019, 0, 2, &left, &top, &width, &height);
			Check(left == -2560 && top == 0 && width == 853 && height == 493, "the host of a pair has the left half, made smaller and the same shape");
			width = 1936;
			height = 1119;
			HudsonPlan_WindowPlace(-2560, 0, 1707, 1019, 1, 2, &left, &top, &width, &height);
			Check(left == -1707 && top == 0 && width == 853 && height == 493, "and the joiner has the right half");
			width = 1936;
			height = 1119;
			HudsonPlan_WindowPlace(-2560, 0, 1707, 1019, 2, 3, &left, &top, &width, &height);
			Check(left == -2560 && top == 509 && width == 853 && height == 493, "a third game goes below the first");
			width = 1936;
			height = 1119;
			HudsonPlan_WindowPlace(-2560, 0, 1707, 1019, 3, 4, &left, &top, &width, &height);
			Check(left == -1707 && top == 509, "and a fourth beside it");
			width = 1296;
			height = 759;
			HudsonPlan_WindowPlace(-2560, 0, 1707, 1019, 0, 1, &left, &top, &width, &height);
			Check(left == -2560 && top == 0 && width == 1296 && height == 759, "a window that fits stays the size it is");
			width = 1000;
			height = 1000;
			HudsonPlan_WindowPlace(0, 0, 1707, 509, 0, 1, &left, &top, &width, &height);
			Check(width == 509 && height == 509, "if it's too tall, its height decides");
			width = -5;
			height = -5;
			HudsonPlan_WindowPlace(-2560, 0, 1707, 1019, 1, 2, &left, &top, &width, &height);
			Check(width == 853 && height == 1019, "a window that doesn't know its size yet has the whole of its part");
		}
		Check(HudsonPlan_Read("-hudson level=a frames=1 windowslot=1 windowsof=2 windowbig=1", &plan) == 0 && plan.windowBig == 1, "windowbig= is read");
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.windowBig == -1, "and without it, neither window is the big one");
		{
			int left = 0, top = 0, width = 0, height = 0;

			HudsonPlan_WindowPart(-2560, 0, 1707, 1019, true, &left, &top, &width, &height);
			Check(left == -2560 && top == 0 && width == 1280 && height == 1019, "the big part is the left three quarters, the whole height");
			HudsonPlan_WindowPart(-2560, 0, 1707, 1019, false, &left, &top, &width, &height);
			Check(left == -1280 && top == 0 && width == 427 && height == 1019, "and the small part is the rest, beside it");

			int windowLeft = 0, windowTop = 0, windowWidth = 1936, windowHeight = 1119;

			HudsonPlan_WindowPart(-2560, 0, 1707, 1019, true, &left, &top, &width, &height);
			HudsonPlan_WindowPlace(left, top, width, height, 0, 1, &windowLeft, &windowTop, &windowWidth, &windowHeight);
			Check(windowLeft == -2560 && windowWidth == 1280 && windowHeight == 739, "a 1920x1080 window in the big part is made 1280 wide on this screen, which is about 1920 real pixels");
			windowWidth = 2576;
			windowHeight = 1479;
			HudsonPlan_WindowPlace(left, top, width, height, 0, 1, &windowLeft, &windowTop, &windowWidth, &windowHeight);
			Check(windowLeft == -2560 && windowWidth == 1280 && windowHeight == 734, "and so is a 2560x1440 one, which goes on drawing at its own size");
			windowWidth = 1296;
			windowHeight = 759;
			HudsonPlan_WindowPart(-2560, 0, 1707, 1019, false, &left, &top, &width, &height);
			HudsonPlan_WindowPlace(left, top, width, height, 0, 1, &windowLeft, &windowTop, &windowWidth, &windowHeight);
			Check(windowLeft == -1280 && windowWidth == 427 && windowHeight == 250, "and a 1280x720 window in the small part is a quarter of the screen wide");
		}
		Check(HudsonPlan_Read("-hudson level=kens-co-op frames=5 machine=shared net=join coop=yes siege=base", &plan) == 0 && strcmp(plan.siegeRoom, "base") == 0, "siege= is read");
		Check(plan.noFriendlyFire, "and in a siege their shots are for the enemy");
		Check(HudsonPlan_PlayersCannotDie(plan), "and its players can't be hurt");
		Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && !HudsonPlan_PlayersCannotDie(plan), "but a plain run's players can");
		Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes botfight=marine", &plan) == 0 && !HudsonPlan_PlayersCannotDie(plan), "and so can a pair's without a siege");
		{
			HudsonPlan nothingAsked;

			memset(&nothingAsked, 0, sizeof(nothingAsked));
			Check(!HudsonPlan_PlayersCannotDie(nothingAsked), "and a plan nobody filled in, as a game that isn't a run has, never turns a blow away");
		}
		Check(HudsonPlan_Read("-hudson level=kens-co-op frames=5 machine=shared net=join coop=yes siege=base siegefrom=canyon_01", &plan) == 0 && strcmp(plan.siegeFrom, "canyon_01") == 0, "siegefrom= is read");
		Check(HudsonPlan_Read("-hudson level=kens-co-op frames=5 machine=shared net=join coop=yes siege=base siegefar=canyon_02", &plan) == 0 && strcmp(plan.siegeFar, "canyon_02") == 0, "siegefar= is read");
		Check(plan.remoteRelay[0] == 0, "a plan with no remoterelay= has no relay beyond this machine");
		Check(HudsonPlan_Read("-hudson level=derelict frames=5 machine=shared net=host remoterelay=203.0.113.50", &plan) == 0 && strcmp(plan.remoteRelay, "203.0.113.50") == 0,
			"remoterelay= is read");
		Check(HudsonPlan_Read("-hudson level=derelict frames=5 machine=shared net=join remoterelay=255.255.255.255", &plan) == 0
			&& strlen(plan.remoteRelay) == static_cast<size_t>(kHudsonLongestRelayAddress), "and an address as long as one can be fits (networking.cpp refuses that one: it's everyone's)");
		Check(!plan.lookAllTheTime, "and it aims for itself, so nothing else looks");
		{
			static const int kWide = 200, kTall = 40;
			static unsigned char picture[kWide * kTall * 4 + 8];
			int const pitch = kWide * 4;
			unsigned char *const at = picture;
			#define PIXEL_IS_LIT(x, y) (at[(y) * pitch + (x) * 4] == 255)

			HudsonPlan_StampNumber(picture, pitch, kWide, kTall, 0);
			Check(PIXEL_IS_LIT(8, 8) && PIXEL_IS_LIT(16, 8) && !PIXEL_IS_LIT(12, 12), "a stamped 0 has its corners lit, and its middle isn't");
			HudsonPlan_StampNumber(picture, pitch, kWide, kTall, 1000000000UL);
			Check(!PIXEL_IS_LIT(8, 8) && PIXEL_IS_LIT(12, 8), "the highest figure of a number comes first: a 1 is its middle column");
			HudsonPlan_StampNumber(picture, pitch, kWide, kTall, 9UL);
			Check(PIXEL_IS_LIT(152, 12) && !PIXEL_IS_LIT(156, 12) && PIXEL_IS_LIT(160, 12), "and the lowest comes last: a 9's second row has a gap in it");
			#undef PIXEL_IS_LIT

			memset(picture, 77, sizeof(picture));
			HudsonPlan_StampNumber(picture, 40, 10, 10, 1234567890UL);
			Check(picture[9 * 40 + 9 * 4 + 4] == 77 && picture[8 * 40 + 8 * 4] != 77, "it only writes where the picture has room, across");
			Check(picture[10 * 40 + 8 * 4] == 77, "and down");
			{
				unsigned long readBack = 0;

				memset(picture, 77, sizeof(picture));
				HudsonPlan_StampNumber(picture, pitch, kWide, kTall, 1762043219UL);
				Check(JoinFilms_ReadStampedNumber(picture, pitch, kWide, kTall, &readBack) && readBack == 1762043219UL, "a stamped clock reads back as it was written");

				// A film blurs it: every lit pixel a little darker and every dark one a little lighter still reads
				for (size_t i = 0; i < sizeof(picture); i++)
				{
					picture[i] = picture[i] > 127 ? (unsigned char)200 : (unsigned char)60;
				}

				Check(JoinFilms_ReadStampedNumber(picture, pitch, kWide, kTall, &readBack) && readBack == 1762043219UL, "and still does after a film has blurred it");
				memset(picture, 0, sizeof(picture));
				Check(!JoinFilms_ReadStampedNumber(picture, pitch, kWide, kTall, &readBack), "a picture with no clock in its corner doesn't read as one");
				// A clock really there, but the picture is said to be smaller than it is: reading it would go past the picture's edge
				HudsonPlan_StampNumber(picture, pitch, kWide, kTall, 1762043219UL);
				Check(!JoinFilms_ReadStampedNumber(picture, pitch, 50, 10, &readBack), "nor does one too small to hold it");
			}
			memset(picture, 77, sizeof(picture));
			HudsonPlan_StampNumber(picture, 39, 10, 10, 0);
			Check(picture[8 * 39 + 8 * 4] == 77, "and a picture whose rows are too short for its width isn't touched");
		}
		Check(HudsonPlan_LookStep(0, 100, 23) == 13, "a look moves an eighth of what's left, and one more");
		Check(HudsonPlan_LookStep(0, 1024, 23) == 23, "but never more than this frame's most");
		Check(HudsonPlan_LookStep(4090, 10, 100) == 4093, "it goes the short way round, across the top of the circle");
		Check(HudsonPlan_LookStep(10, 4090, 100) == 7, "and back the other way");
		Check(HudsonPlan_LookStep(0, 2049, 23) == 4073, "just past halfway is shorter going backwards");
		Check(HudsonPlan_LookStep(100, 100, 23) == 100, "and it stays still once it's there");
		Check(HudsonPlan_Read("-hudson level=a frames=1 listplace=13 coopend=5", &plan) == 0 && plan.coopEndSeconds == 5, "and a skirmish from the level row can reach a level's end");
	}
	Refused("-hudson level=a frames=1 gun=7 species=", kHudsonRefusedSpeciesNotPredator);
	Refused("-hudson level=a frames=1 gun=7 species=Predator", kHudsonRefusedSpeciesNotPredator);
	Refused("-hudson level=a frames=1 gun=7 species=predator species=predator", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 species=predator", kHudsonRefusedSpeciesWithoutGun);
	Refused("-hudson level=a frames=1 gun=7 gunalien=no", kHudsonRefusedGunAlienNotYes);
	Refused("-hudson level=a frames=1 gun=7 gunalien=", kHudsonRefusedGunAlienNotYes);
	Refused("-hudson level=a frames=1 gun=7 gunalien=yes gunalien=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 gunalien=yes", kHudsonRefusedGunAlienWithoutGun);
	HudsonPlan playPlan;

	Check(HudsonPlan_Read("-hudson level=invasion frames=5", &playPlan) == 0 && !playPlan.play, "unless it's asked for, he doesn't play the level himself");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 play=yes", &playPlan) == 0 && playPlan.play, "play=yes has him play the level himself");
	Check(HudsonPlan_Read("-hudson level=fall frames=5 play=yes species=predator", &playPlan) == 0 && playPlan.play && playPlan.playAsPredator, "as a Predator");
	Check(HudsonPlan_Read("-hudson level=temple frames=5 play=yes species=alien", &playPlan) == 0 && playPlan.play && playPlan.playAsAlien, "or as an Alien");
	Refused("-hudson level=a frames=1 play=no", kHudsonRefusedPlayNotYes);
	Refused("-hudson level=a frames=1 play=", kHudsonRefusedPlayNotYes);
	Refused("-hudson level=a frames=1 play=yes play=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 play=yes rooms=3", kHudsonRefusedPlayWithSomethingElse);
	Refused("-hudson level=a frames=1 play=yes gun=7", kHudsonRefusedPlayWithSomethingElse);
	Refused("-hudson level=a frames=1 machine=shared net=host play=yes", kHudsonRefusedPlayNetWithoutCoop);
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes play=yes", &playPlan) == 0 && playPlan.play && playPlan.netMode == kHudsonNetHost, "two Hudsons can play a level together, and the host is one");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=join coop=yes play=yes", &playPlan) == 0 && playPlan.play && playPlan.netMode == kHudsonNetJoin, "and the other joins him");
	Refused("-hudson level=a frames=1 botfight=queen botsingle=yes play=yes", kHudsonRefusedPlayWithSomethingElse);
	Refused("-hudson level=a frames=1 gun=7 gunmarine=no", kHudsonRefusedGunMarineNotYes);
	Refused("-hudson level=a frames=1 gun=7 gunmarine=", kHudsonRefusedGunMarineNotYes);
	Refused("-hudson level=a frames=1 gun=7 gunmarine=yes gunmarine=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 gunmarine=yes", kHudsonRefusedGunMarineWithoutGun);
	Refused("-hudson level=a frames=1 gun=1 class=sniper", kHudsonRefusedClassNotOne);
	Refused("-hudson level=a frames=1 gun=1 class=", kHudsonRefusedClassNotOne);
	Refused("-hudson level=a frames=1 gun=1 class=Shotgun", kHudsonRefusedClassNotOne);
	Refused("-hudson level=a frames=1 gun=1 class=shotgun class=shotgun", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 class=shotgun", kHudsonRefusedClassWithoutGun);
	Refused("-hudson level=a frames=1 gun=7 species=predator class=m79", kHudsonRefusedClassAsPredator);
	Refused("-hudson level=a frames=1 rooms=1 flare=no", kHudsonRefusedFlareNotYes);
	Refused("-hudson level=a frames=1 rooms=1 flare=", kHudsonRefusedFlareNotYes);
	Refused("-hudson level=a frames=1 rooms=1 flare=yes flare=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check flare=yes", kHudsonRefusedFlareSpoilsComparing);
	Refused("-hudson level=a frames=1 rooms=1 views=3 wall=hive01 wallroom=hole compare=relief record=pictures lighting=relief flare=yes", kHudsonRefusedFlareSpoilsComparing);
	Refused("-hudson level=a frames=1 flare=yes", kHudsonRefusedFlareWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien flare=yes", kHudsonRefusedFlareWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 nav=3 flare=yes", kHudsonRefusedFlareWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 route=a flare=yes", kHudsonRefusedFlareWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a flare=yes", kHudsonRefusedFlareWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 strategies=list flare=yes", kHudsonRefusedFlareWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 cloak=no", kHudsonRefusedCloakNotYes);
	Refused("-hudson level=a frames=1 rooms=1 cloak=", kHudsonRefusedCloakNotYes);
	Refused("-hudson level=a frames=1 rooms=1 cloak=yes cloak=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check cloak=yes", kHudsonRefusedCloakSpoilsComparing);
	Refused("-hudson level=a frames=1 rooms=1 views=3 wall=hive01 wallroom=hole compare=relief record=pictures lighting=relief cloak=yes", kHudsonRefusedCloakSpoilsComparing);
	Refused("-hudson level=a frames=1 cloak=yes", kHudsonRefusedCloakWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien cloak=yes", kHudsonRefusedCloakWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 nav=3 cloak=yes", kHudsonRefusedCloakWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 strategies=list cloak=yes", kHudsonRefusedCloakWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 plotfilm=", kHudsonRefusedPlotFilmNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 plotfilm=abc", kHudsonRefusedPlotFilmNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 plotfilm=12x", kHudsonRefusedPlotFilmNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 plotfilm=0", kHudsonRefusedPlotFilmOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 plotfilm=1000", kHudsonRefusedPlotFilmOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 plotfilm=121 plotfilm=121", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 plotfilm=121", kHudsonRefusedPlotFilmWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien plotfilm=121", kHudsonRefusedPlotFilmWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 route=a plotfilm=121", kHudsonRefusedPlotFilmWithoutHolds);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check break=prisms break=prisms", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief break=prisms", kHudsonRefusedBreakWithoutVision);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief vision=check vision=check", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 lighting=relief vision=check", kHudsonRefusedVisionWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=1 vision=check", kHudsonRefusedVisionWithoutPictures);
	Refused("-hudson level=a frames=1 rooms=1 lighting=gouraud vision=check", kHudsonRefusedVisionWithoutPictures);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief record=pictures compare=relief vision=check", kHudsonRefusedVisionWithoutViews);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief strategy=a vision=check", kHudsonRefusedVisionWithoutViews);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief nav=3 vision=check", kHudsonRefusedVisionWithoutViews);
	Refused("-hudson level=a frames=1 rooms=1 lighting=relief route=a vision=check", kHudsonRefusedVisionWithoutViews);
	Refused("-hudson level=a frames=1 size=", kHudsonRefusedSizeUnknown);
	Refused("-hudson level=a frames=1 size=1x1", kHudsonRefusedSizeUnknown);
	Refused("-hudson level=a frames=1 size=1920", kHudsonRefusedSizeUnknown);
	Refused("-hudson level=a frames=1 size=1920x1080x", kHudsonRefusedSizeUnknown);
	Refused("-hudson level=a frames=1 size=-1920x1080", kHudsonRefusedSizeUnknown);
	Refused("-hudson level=a frames=1 size=99999999999999x1", kHudsonRefusedSizeUnknown);
	Refused("-hudson level=a frames=1 size=1920x1080 size=1920x1080", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 machine=shared show=yes show=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 show=yes", kHudsonRefusedShowWithoutSharing);
	Refused("-hudson level=a frames=1 machine=alone show=yes", kHudsonRefusedShowWithoutSharing);
	Refused("-hudson level=a frames=1 rooms=2 strategy=a", kHudsonRefusedOneJobAtATime);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a combat=alien", kHudsonRefusedOneJobAtATime);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a nav=3", kHudsonRefusedOneJobAtATime);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien nav=3", kHudsonRefusedOneJobAtATime);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien route=a", kHudsonRefusedOneJobAtATime);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a route=a", kHudsonRefusedOneJobAtATime);
	Refused("-hudson level=a frames=1 rooms=1 holdseconds=x", kHudsonRefusedHoldSecondsNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 holdseconds=0", kHudsonRefusedHoldSecondsOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 holdseconds=3601", kHudsonRefusedHoldSecondsOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 holdseconds=3 holdseconds=3", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 hold=100 holdseconds=3", kHudsonRefusedHoldTwoWays);
	Refused("-hudson level=a frames=1 holdseconds=3", kHudsonRefusedHoldWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=2 tourfrom=", kHudsonRefusedTourFromEmpty);
	Refused("-hudson level=a frames=1 rooms=2 tourfrom=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", kHudsonRefusedTourFromTooLong);
	Refused("-hudson level=a frames=1 rooms=2 tourfrom=a.b", kHudsonRefusedTourFromCharacter);
	Refused("-hudson level=a frames=1 rooms=2 tourfrom=a tourfrom=a", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 tourfrom=a", kHudsonRefusedTourFromWithoutATour);
	Refused("-hudson level=a frames=1 steam=no", kHudsonRefusedSteamNotYes);
	Refused("-hudson level=a frames=1 steam=yes steam=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 machine=shared machine=shared", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=2 wall=a", kHudsonRefusedWallInManyRooms);
	Refused("-hudson level=a frames=1 rooms=1 rooms=1", kHudsonRefusedAskedTwice);

	Refused("-hudson level=a frames=1 rooms=1 views=x", kHudsonRefusedViewsNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 views=0", kHudsonRefusedViewsOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 views=9", kHudsonRefusedViewsOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 views=2 views=2", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 views=2", kHudsonRefusedViewsWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=0 views=2", kHudsonRefusedViewsWithoutRooms);

	Refused("-hudson level=a frames=1 rooms=1 hold=", kHudsonRefusedHoldNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 hold=x", kHudsonRefusedHoldNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 hold=29", kHudsonRefusedHoldOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 hold=100001", kHudsonRefusedHoldOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 nav=x", kHudsonRefusedNavNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 nav=", kHudsonRefusedNavNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 nav=0", kHudsonRefusedNavOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 nav=1001", kHudsonRefusedNavOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 nav=1", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 nav=1", kHudsonRefusedNavWithoutOneRoom);
	Refused("-hudson level=a frames=1 rooms=2 nav=1", kHudsonRefusedNavWithoutOneRoom);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 wall=hive01", kHudsonRefusedNavWithWall);
	Refused("-hudson level=a frames=1 rooms=1 route=", kHudsonRefusedRouteEmpty);
	Refused("-hudson level=a frames=1 rooms=1 route=123456789012345678901234567890123", kHudsonRefusedRouteTooLong);
	Refused("-hudson level=a frames=1 rooms=1 route=..\\up", kHudsonRefusedRouteCharacter);
	Refused("-hudson level=a frames=1 rooms=1 route=a/b", kHudsonRefusedRouteCharacter);
	Refused("-hudson level=a frames=1 rooms=1 route=a.txt", kHudsonRefusedRouteCharacter);
	Refused("-hudson level=a frames=1 rooms=1 route=a route=b", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 route=a", kHudsonRefusedRouteWithoutOneRoom);
	Refused("-hudson level=a frames=1 rooms=2 route=a", kHudsonRefusedRouteWithoutOneRoom);
	Refused("-hudson level=a frames=1 rooms=1 route=a wall=hive01", kHudsonRefusedRouteWithWall);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 pace=", kHudsonRefusedPaceUnknown);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 pace=crawl", kHudsonRefusedPaceUnknown);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 pace=runs", kHudsonRefusedPaceUnknown);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 pace=run pace=walk", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 pace=run", kHudsonRefusedPaceWithoutWalking);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 map=", kHudsonRefusedMapUnknown);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 map=grids", kHudsonRefusedMapUnknown);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 map=grid map=grid", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 map=grid", kHudsonRefusedMapWithoutWalking);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 framehold=on", kHudsonRefusedFrameHoldNotOff);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 framehold=", kHudsonRefusedFrameHoldNotOff);
	Refused("-hudson level=a frames=1 rooms=1 nav=1 framehold=off framehold=off", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 framehold=off", kHudsonRefusedFrameHoldWithoutWalking);
	{
		HudsonPlan holdPlan;

		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 nav=1", &holdPlan) == 0 && !holdPlan.frameHoldOff, "a walk is held at 60 frames a second unless it's told otherwise");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 route=a framehold=off", &holdPlan) == 0 && holdPlan.frameHoldOff, "and it can be told otherwise");
	}
	{
		HudsonPlan pacePlan;

		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 nav=1", &pacePlan) == 0 && !pacePlan.paceRun, "he walks unless he's told otherwise");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 nav=1 pace=walk", &pacePlan) == 0 && !pacePlan.paceRun, "and when he's told to walk");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 route=a pace=run", &pacePlan) == 0 && pacePlan.paceRun, "and he runs when he's told to");
	}
	{
		HudsonPlan mapPlan;

		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 nav=1", &mapPlan) == 0 && !mapPlan.mapGrid, "he finds his way by rays unless he's told otherwise");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 nav=1 map=rays", &mapPlan) == 0 && !mapPlan.mapGrid, "and when he's told to");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 route=a map=grid", &mapPlan) == 0 && mapPlan.mapGrid, "and by the grid when he's told to");
	}
	{
		HudsonPlan routePlan;

		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 route=12345678901234567890123456789012", &routePlan) == 0 && strcmp(routePlan.route, "12345678901234567890123456789012") == 0, "a route's name as long as it can be is read whole");
		Check(routePlan.navModules == kHudsonMostNavModules, "and a route with no nav= goes on until it ends");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 route=derelict_a-1 nav=3", &routePlan) == 0 && strcmp(routePlan.route, "derelict_a-1") == 0 && routePlan.navModules == 3, "a route with nav= stops sooner if it says so");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 nav=20 route=b lighting=relief shadows=on machine=shared", &routePlan) == 0, "and all of that goes with a mode and shadows, sharing the machine");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1", &routePlan) == 0 && routePlan.route[0] == 0 && routePlan.navModules == 0, "nothing asked for, he doesn't walk and has no route");
	}
	Refused("-hudson level=a frames=1 rooms=1 hold=600 hold=600", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 hold=600", kHudsonRefusedHoldWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=0 hold=600", kHudsonRefusedHoldWithoutRooms);

	Refused("-hudson level=a frames=1 lighting=", kHudsonRefusedLightingUnknown);
	Refused("-hudson level=a frames=1 lighting=classic", kHudsonRefusedLightingUnknown);
	Refused("-hudson level=a frames=1 lighting=NORMALS", kHudsonRefusedLightingUnknown);
	Refused("-hudson level=a frames=1 lighting=normal", kHudsonRefusedLightingUnknown);
	Refused("-hudson level=a frames=1 lighting=normalsx", kHudsonRefusedLightingUnknown);
	Refused("-hudson level=a frames=1 lighting=normals lighting=normals", kHudsonRefusedAskedTwice);

	Refused("-hudson level=a frames=1 shadows=", kHudsonRefusedShadowsUnknown);
	Refused("-hudson level=a frames=1 shadows=1", kHudsonRefusedShadowsUnknown);
	Refused("-hudson level=a frames=1 shadows=ON", kHudsonRefusedShadowsUnknown);
	Refused("-hudson level=a frames=1 shadows=on shadows=off", kHudsonRefusedAskedTwice);

	Refused("-hudson level=a frames=1 rooms=1 record=", kHudsonRefusedRecordUnknown);
	Refused("-hudson level=a frames=1 rooms=1 record=flicker", kHudsonRefusedRecordUnknown);
	Refused("-hudson level=a frames=1 rooms=1 record=numbers record=numbers", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 record=pictures", kHudsonRefusedPicturesWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=0 record=pictures", kHudsonRefusedPicturesWithoutRooms);
}

static void TestMarinePlans()
{
	HudsonPlan plan;

	Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.rooms == 0 && plan.views == kHudsonDefaultViews, "no rooms asked for means no marine");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=0", &plan) == 0 && plan.rooms == 0, "and so does asking for none");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1", &plan) == 0 && plan.rooms == 1 && plan.views == kHudsonDefaultViews, "one room, looking the default number of ways");
	Check(HudsonPlan_Read("-hudson level=a frames=1 views=1 rooms=1", &plan) == 0 && plan.rooms == 1 && plan.views == 1, "in either order, and the fewest views");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 views=8", &plan) == 0 && plan.views == 8, "and the most");

	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1", &plan) == 0 && plan.holdFrames == kHudsonDefaultHoldFrames && plan.holdFrames == 300, "a hold is as long as one of the game's reports, unless it's asked for");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 hold=600", &plan) == 0 && plan.holdFrames == 600, "hold= says how long");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 hold=30", &plan) == 0 && plan.holdFrames == 30, "down to the shortest");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 hold=100000", &plan) == 0 && plan.holdFrames == 100000, "and up to the longest");

	Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.lighting == kHudsonLightingAsItIs && plan.shadows == kHudsonShadowsAsTheyAre && !plan.pictures, "asking for nothing leaves the mode as it is, with no pictures");
	Check(HudsonPlan_Read("-hudson level=a frames=1 lighting=gouraud", &plan) == 0 && plan.lighting == kHudsonLightingGouraud, "lighting= reads gouraud");
	Check(HudsonPlan_Read("-hudson level=a frames=1 lighting=perpixel", &plan) == 0 && plan.lighting == kHudsonLightingPerPixel, "and perpixel");
	Check(HudsonPlan_Read("-hudson level=a frames=1 lighting=normals", &plan) == 0 && plan.lighting == kHudsonLightingNormals, "and normals");
	Check(HudsonPlan_Read("-hudson level=a frames=1 lighting=relief", &plan) == 0 && plan.lighting == kHudsonLightingRelief, "and relief");
	Check(HudsonPlan_Read("-hudson level=a frames=1 shadows=on", &plan) == 0 && plan.shadows == kHudsonShadowsOn, "shadows= reads on");
	Check(HudsonPlan_Read("-hudson level=a frames=1 shadows=off", &plan) == 0 && plan.shadows == kHudsonShadowsOff, "and off");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 record=pictures", &plan) == 0 && plan.pictures, "record= reads pictures");
	Check(HudsonPlan_Read("-hudson level=a frames=1 record=numbers", &plan) == 0 && !plan.pictures, "and numbers, which needs no rooms");

	int x = 0, z = 0;

	HudsonPlan_ViewDirection(0, 2, &x, &z);
	Check(x == 0 && z == kHudsonViewDistance, "the first view looks along z");
	HudsonPlan_ViewDirection(1, 2, &x, &z);
	Check(x == 0 && z == -kHudsonViewDistance, "and the second of two is the other way");
	HudsonPlan_ViewDirection(1, 4, &x, &z);
	Check(x == kHudsonViewDistance && z == 0, "the second of four is a quarter of the way round");
	HudsonPlan_ViewDirection(3, 4, &x, &z);
	Check(x == -kHudsonViewDistance && z == 0, "and the fourth is three quarters");
	HudsonPlan_ViewDirection(1, 8, &x, &z);
	Check(x == 2121 && z == 2121, "the second of eight is half way between, the same distance away");
	HudsonPlan_ViewDirection(2, 7, &x, &z);
	Check(x == 2925 && z == -668, "and each is rounded to the nearest whole number, up or down");

	Check(HudsonPlan_IsFacing(0, 65536, 0, 3000), "facing the same way, whatever the lengths");
	Check(HudsonPlan_IsFacing(1000, 65536, 0, 3000), "a little off still counts");
	Check(!HudsonPlan_IsFacing(4000, 65536, 0, 3000), "three and a half degrees off doesn't");
	Check(!HudsonPlan_IsFacing(0, -65536, 0, 3000), "nor does the opposite way");
	Check(!HudsonPlan_IsFacing(65536, 0, 0, 3000), "nor a quarter turn");
	Check(!HudsonPlan_IsFacing(0, 0, 0, 3000), "having no direction isn't facing anywhere");
	Check(!HudsonPlan_IsFacing(0, 65536, 0, 0), "and nor is being asked to face nowhere");
}

static void TestWallPlans()
{
	HudsonPlan plan;

	Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.wall[0] == 0 && plan.wallRank == 1 && !plan.compareRelief, "no wall and no comparing unless they're asked for");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 wall=Hive01", &plan) == 0 && strcmp(plan.wall, "Hive01") == 0 && plan.wallRank == 1, "wall= reads the picture's name, and the biggest wall is the first");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 wall=a_b-9 wallrank=1000", &plan) == 0 && strcmp(plan.wall, "a_b-9") == 0 && plan.wallRank == 1000, "and wallrank= says which, up to the most");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 wall=a", &plan) == 0 && plan.wallRoom[0] == 0, "every room, unless one is asked for");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 wall=a wallroom=JOCKEY-01_x", &plan) == 0 && strcmp(plan.wallRoom, "JOCKEY-01_x") == 0, "wallroom= reads a room's name");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 record=pictures compare=relief", &plan) == 0 && plan.compareRelief, "compare= reads relief");

	char longest[kHudsonLongestWallName + 1];
	char line[128];

	memset(longest, 'a', kHudsonLongestWallName);
	longest[kHudsonLongestWallName] = 0;
	sprintf(line, "-hudson level=a frames=1 rooms=1 wall=%s", longest);
	Check(HudsonPlan_Read(line, &plan) == 0 && strcmp(plan.wall, longest) == 0, "the longest name there's room for");

	sprintf(line, "-hudson level=a frames=1 rooms=1 wall=%sa", longest);
	Refused(line, kHudsonRefusedWallTooLong);
	Refused("-hudson level=a frames=1 rooms=1 wall=", kHudsonRefusedWallEmpty);
	Refused("-hudson level=a frames=1 rooms=1 strategies=all", kHudsonRefusedStrategiesUnknown);
	Refused("-hudson level=a frames=1 strategies=list", kHudsonRefusedStrategiesWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=1 strategy=", kHudsonRefusedStrategyEmpty);
	Refused("-hudson level=a frames=1 rooms=1 strategy=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", kHudsonRefusedStrategyTooLong);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a.b", kHudsonRefusedStrategyCharacter);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a%s", kHudsonRefusedStrategyCharacter);
	Refused("-hudson level=a frames=1 strategy=a", kHudsonRefusedStrategyWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a wall=b", kHudsonRefusedStrategyWithWall);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyseconds=x", kHudsonRefusedStrategySecondsNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyseconds=0", kHudsonRefusedStrategySecondsOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyseconds=301", kHudsonRefusedStrategySecondsOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategyseconds=5", kHudsonRefusedStrategySecondsWithoutStrategy);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategy=b", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyseconds=5 strategyseconds=6", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=x", kHudsonRefusedStrategyAgainNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=-5", kHudsonRefusedStrategyAgainNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=0", kHudsonRefusedStrategyAgainOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=601", kHudsonRefusedStrategyAgainOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategyagain=5", kHudsonRefusedStrategyAgainWithoutStrategy);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 strategyagain=6", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 strategyagainwater=x waterwatch=0,0", kHudsonRefusedStrategyAgainWaterNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 strategyagainwater=0 waterwatch=0,0", kHudsonRefusedStrategyAgainWaterOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 strategyagainwater=100001 waterwatch=0,0", kHudsonRefusedStrategyAgainWaterOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagainwater=5 waterwatch=0,0", kHudsonRefusedStrategyAgainWaterWithoutAgain);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 strategyagainwater=5", kHudsonRefusedStrategyAgainWaterWithoutWatch);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 strategyagainwater=5 strategyagainwater=6 waterwatch=0,0", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=", kHudsonRefusedWaterWatchNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1", kHudsonRefusedWaterWatchNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2,3", kHudsonRefusedWaterWatchNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2/", kHudsonRefusedWaterWatchNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=/1,2", kHudsonRefusedWaterWatchNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2//3,4", kHudsonRefusedWaterWatchNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=a,2", kHudsonRefusedWaterWatchNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,--2", kHudsonRefusedWaterWatchNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2/3,4/5,6/7,8/9,10", kHudsonRefusedWaterWatchTooMany);
	Refused("-hudson level=a frames=1 rooms=1 waterwatch=1,2", kHudsonRefusedWaterWatchWithoutStrategy);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 waterwatch=3,4", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 watersoon=30", kHudsonRefusedWaterSoonNotNumbers);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 watersoon=30,x", kHudsonRefusedWaterSoonNotNumbers);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 watersoon=9,300", kHudsonRefusedWaterSoonOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 watersoon=301,3000", kHudsonRefusedWaterSoonOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 watersoon=30,3001", kHudsonRefusedWaterSoonOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 watersoon=30,20", kHudsonRefusedWaterSoonOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 watersoon=-30,300", kHudsonRefusedWaterSoonOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a watersoon=30,300", kHudsonRefusedWaterSoonWithoutWatch);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2 watersoon=30,300 watersoon=30,300", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=", kHudsonRefusedShotPlacesNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5", kHudsonRefusedShotPlacesNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6,7", kHudsonRefusedShotPlacesNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6/", kHudsonRefusedShotPlacesNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,x", kHudsonRefusedShotPlacesNotPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6/1,2,3,4,5,6/1,2,3,4,5,6/1,2,3,4,5,6/1,2,3,4,5,6", kHudsonRefusedShotPlacesTooMany);
	Refused("-hudson level=a frames=1 rooms=1 shotplaces=1,2,3,4,5,6", kHudsonRefusedShotPlacesWithoutStrategy);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotplaces=1,2,3,4,5,6", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotsfirst=", kHudsonRefusedShotsNotSeconds);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotsfirst=3//5", kHudsonRefusedShotsNotSeconds);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotsfirst=3,5", kHudsonRefusedShotsNotSeconds);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotsfirst=1/2/3/4/5/6/7/8/9", kHudsonRefusedShotsTooMany);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotsfirst=601", kHudsonRefusedShotsOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotsfirst=-1", kHudsonRefusedShotsOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotsfirst=3", kHudsonRefusedShotsWithoutPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 shotsagain=0", kHudsonRefusedShotsWithoutPlaces);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotsagain=0", kHudsonRefusedShotsAgainWithoutAgain);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a shotplaces=1,2,3,4,5,6 shotsfirst=3 shotsfirst=4", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 shotplaces=1,2,3,4,5,6 shotsagain=0 shotsagain=2", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=5 shotplaces=1,2,3,4,5,6 shotsagain=0/2/601", kHudsonRefusedShotsOutOfRange);
	{
		HudsonPlan againPlan;
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=600 strategyagainwater=100000 waterwatch=500,11500/-500,9500/0,-5500/1,2", &againPlan) == 0
			&& againPlan.strategyAgainSeconds == 600 && againPlan.strategyAgainWaterMm == 100000 && againPlan.waterWatches == 4 && againPlan.waterWatchX[0] == 500 && againPlan.waterWatchZ[0] == 11500
			&& againPlan.waterWatchX[1] == -500 && againPlan.waterWatchZ[2] == -5500 && againPlan.waterWatchX[3] == 1 && againPlan.waterWatchZ[3] == 2,
			"strategyagain=, strategyagainwater= at their most and waterwatch='s four places, below zero too, are all read");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=1 waterwatch=7,8", &againPlan) == 0 && againPlan.strategyAgainSeconds == 1 && againPlan.strategyAgainWaterMm == 0
			&& againPlan.waterWatches == 1, "the fewest seconds, by the clock alone, with one place watched");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=7,8 watersoon=10,3000", &againPlan) == 0 && againPlan.waterSoonEvery == 10 && againPlan.waterSoonFrames == 3000
			&& HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=7,8 watersoon=300,300", &againPlan) == 0 && againPlan.waterSoonEvery == 300 && againPlan.waterSoonFrames == 300,
			"watersoon= at its most often and longest, and at its least often and shortest, is read");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=a strategyagain=150 shotplaces=0,-288,14000,0,-958,10622/0,-288,6500,0,-958,10622 shotsfirst=3 shotsagain=0/2/5/10/600", &againPlan) == 0
			&& againPlan.shotPlaces == 2 && againPlan.shotPlace[0][1] == -288 && againPlan.shotPlace[0][2] == 14000 && againPlan.shotPlace[1][2] == 6500 && againPlan.shotPlace[1][4] == -958
			&& againPlan.shotPlace[1][5] == 10622 && againPlan.shotsFirst == 1 && againPlan.shotFirstSeconds[0] == 3 && againPlan.shotsAgain == 5 && againPlan.shotAgainSeconds[0] == 0
			&& againPlan.shotAgainSeconds[4] == 600, "shotplaces=, shotsfirst= and shotsagain= are read, below zero and up to the latest second too");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=a waterwatch=1,2/3,4/5,6/7,8", &againPlan) == 0 && againPlan.waterWatches == 4 && againPlan.waterWatchX[3] == 7 && againPlan.waterWatchZ[3] == 8,
			"waterwatch= reads its places through the same groups as the shots, all four of them");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=a", &againPlan) == 0 && againPlan.strategyAgainSeconds == 0 && againPlan.waterWatches == 0, "a strategy is asked once, and no water is watched, unless they are asked for");
	}
	{
		HudsonPlan strategyPlan;
		Check(HudsonPlan_Read("-hudson level=a frames=1", &strategyPlan) == 0 && strategyPlan.strategy[0] == 0 && strategyPlan.strategyLook[0] == 0 && !strategyPlan.listStrategies && strategyPlan.strategySeconds == 12, "no strategy, unless one is asked for, and 12 seconds to watch one");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategies=list", &strategyPlan) == 0 && strategyPlan.listStrategies, "strategies=list asks for the list");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=DR-a_9 strategylook=sw_1 strategyseconds=300", &strategyPlan) == 0 && strcmp(strategyPlan.strategy, "DR-a_9") == 0 && strcmp(strategyPlan.strategyLook, "sw_1") == 0 && strategyPlan.strategySeconds == 300, "strategy=, strategylook= and the most seconds are all read");
		Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 strategy=a strategyseconds=1", &strategyPlan) == 0 && strategyPlan.strategySeconds == 1, "and the fewest seconds");
	}
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategylook=", kHudsonRefusedStrategyLookEmpty);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategylook=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", kHudsonRefusedStrategyLookTooLong);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategylook=a.b", kHudsonRefusedStrategyLookCharacter);
	Refused("-hudson level=a frames=1 rooms=1 strategylook=a", kHudsonRefusedStrategyLookWithoutStrategy);
	Refused("-hudson level=a frames=1 rooms=1 strategy=a strategylook=b strategylook=c", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 strategies=list strategies=list", kHudsonRefusedAskedTwice);
	Check(HudsonPlan_NameMatches("DR-VAENT01", "dr-vaent01"), "a strategy's name matches in capitals or not");
	Check(HudsonPlan_NameMatches("V timer2 airlock 1", "V_timer2_airlock_1"), "a _ in the word stands for a space in the name");
	Check(!HudsonPlan_NameMatches("DR-VAENT01", "DR-VAENT0"), "a word that stops early doesn't match");
	Check(!HudsonPlan_NameMatches("DR-VAENT0", "DR-VAENT01"), "a word that goes on doesn't match");
	Check(!HudsonPlan_NameMatches("V timer", "V-timer"), "a - in the word doesn't stand for a space");
	Refused("-hudson level=a frames=1 rooms=1 wall=a.b", kHudsonRefusedWallCharacter);
	Refused("-hudson level=a frames=1 rooms=1 wall=a/b", kHudsonRefusedWallCharacter);
	Refused("-hudson level=a frames=1 rooms=1 wall=a\\b", kHudsonRefusedWallCharacter);
	Refused("-hudson level=a frames=1 rooms=1 wall=a%s", kHudsonRefusedWallCharacter);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wall=b", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 wall=a", kHudsonRefusedWallWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=0 wall=a", kHudsonRefusedWallWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallrank=x", kHudsonRefusedWallRankNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallrank=0", kHudsonRefusedWallRankOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallrank=1001", kHudsonRefusedWallRankOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallrank=1 wallrank=1", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 wallrank=1", kHudsonRefusedWallRankWithoutWall);

	sprintf(line, "-hudson level=a frames=1 rooms=1 wall=a wallroom=%s", longest);
	Check(HudsonPlan_Read(line, &plan) == 0 && strcmp(plan.wallRoom, longest) == 0, "the longest room name there's room for");
	sprintf(line, "-hudson level=a frames=1 rooms=1 wall=a wallroom=%sa", longest);
	Refused(line, kHudsonRefusedWallRoomTooLong);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallroom=", kHudsonRefusedWallRoomEmpty);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallroom=a.b", kHudsonRefusedWallRoomCharacter);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallroom=a/b", kHudsonRefusedWallRoomCharacter);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallroom=a%s", kHudsonRefusedWallRoomCharacter);
	Refused("-hudson level=a frames=1 rooms=1 wall=a wallroom=a wallroom=a", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 wallroom=a", kHudsonRefusedWallRoomWithoutWall);
	Refused("-hudson level=a frames=1 rooms=1 record=pictures compare=", kHudsonRefusedCompareUnknown);
	Refused("-hudson level=a frames=1 rooms=1 record=pictures compare=normals", kHudsonRefusedCompareUnknown);
	Refused("-hudson level=a frames=1 rooms=1 record=pictures compare=relief compare=relief", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 compare=relief", kHudsonRefusedCompareWithoutPictures);
	Refused("-hudson level=a frames=1 rooms=1 record=numbers compare=relief", kHudsonRefusedCompareWithoutPictures);

	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1", &plan) == 0 && !plan.combatAlien, "no fight unless it's asked for");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien", &plan) == 0 && plan.combatAlien, "combat= reads alien");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 views=1 combat=alien record=pictures", &plan) == 0 && plan.combatAlien && plan.pictures, "with one view and pictures as well");
	Refused("-hudson level=a frames=1 rooms=1 combat=", kHudsonRefusedCombatUnknown);
	Refused("-hudson level=a frames=1 rooms=1 combat=predator", kHudsonRefusedCombatUnknown);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien combat=alien", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 combat=alien", kHudsonRefusedCombatWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=1 views=2 combat=alien", kHudsonRefusedCombatNotAlone);
	Refused("-hudson level=a frames=1 rooms=1 hold=30 combat=alien", kHudsonRefusedCombatNotAlone);
	Refused("-hudson level=a frames=1 rooms=1 wall=hive01 combat=alien", kHudsonRefusedCombatNotAlone);
	Refused("-hudson level=a frames=1 rooms=1 record=pictures compare=relief combat=alien", kHudsonRefusedCombatNotAlone);
	Refused("-hudson level=a frames=1 rooms=1 holdseconds=3 combat=alien", kHudsonRefusedCombatNotAlone);
	Refused("-hudson level=a frames=1 rooms=2 combat=alien", kHudsonRefusedCombatNotAlone);

	// watch=alien: a fight he doesn't take part in, for filming the way an alien takes to him
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien", &plan) == 0 && !plan.watchAlien && !plan.holdFire && !plan.alienAtSaid && !plan.standAtSaid, "a fight is watched only if it asks");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien", &plan) == 0 && plan.watchAlien && !plan.holdFire, "watch=alien goes with a fight");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien holdfire=yes alienat=-43880,5490,-310070 standat=-50790,5490,-267890", &plan) == 0
		&& plan.holdFire && plan.alienAtSaid && plan.alienAtX == -43880 && plan.alienAtY == 5490 && plan.alienAtZ == -310070
		&& plan.standAtSaid && plan.standAtX == -50790 && plan.standAtY == 5490 && plan.standAtZ == -267890, "with its two places, in the level's own millimetres, below zero too");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien alienat=0,-1,2", &plan) == 0 && plan.alienAtSaid && plan.alienAtX == 0 && plan.alienAtY == -1 && plan.alienAtZ == 2, "and a place can go with a fight that isn't watched");
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=marine", kHudsonRefusedWatchUnknown);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=", kHudsonRefusedWatchUnknown);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien holdfire=no", kHudsonRefusedHoldFireNotYes);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien holdfire=yes", kHudsonRefusedHoldFireWithoutWatch);
	Refused("-hudson level=a frames=1 rooms=1 watch=alien", kHudsonRefusedWatchWordsWithoutCombat);
	Refused("-hudson level=a frames=1 rooms=1 holdfire=yes", kHudsonRefusedWatchWordsWithoutCombat);
	Refused("-hudson level=a frames=1 rooms=1 alienat=1,2,3", kHudsonRefusedWatchWordsWithoutCombat);
	Refused("-hudson level=a frames=1 rooms=1 standat=1,2,3", kHudsonRefusedWatchWordsWithoutCombat);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien aliens=2", kHudsonRefusedWatchWithAliens);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien alienat=1,2", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien alienat=1,2,3,4", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien standat=1,,3", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien standat=1,2,3x", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien standat=1,2,9999999999", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien standat=+1,2,3", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien watch=alien", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien holdfire=yes holdfire=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien alienat=1,2,3 alienat=1,2,3", kHudsonRefusedAskedTwice);
	// watchfrom=: where a watched fight is filmed from. eyes is his own, as a player standing there would see the alien come
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien", &plan) == 0 && !plan.watchFromEyes, "a watched fight is filmed from beside the alien unless it says");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien watchfrom=side", &plan) == 0 && plan.watchAlien && !plan.watchFromEyes, "and watchfrom=side says that");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien holdfire=yes watchfrom=eyes", &plan) == 0 && plan.watchAlien && plan.holdFire && plan.watchFromEyes, "watchfrom=eyes films it from his own eyes");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien watchfrom=eyes", &plan) == 0 && !plan.lampOn && !plan.lampBlink, "and a watched fight has no lamp unless it asks, wherever it is filmed from");
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien watchfrom=above", kHudsonRefusedWatchFromUnknown);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien watchfrom=", kHudsonRefusedWatchFromUnknown);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien watchfrom=Eyes", kHudsonRefusedWatchFromUnknown);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watchfrom=eyes", kHudsonRefusedWatchFromWithoutWatch);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watchfrom=side", kHudsonRefusedWatchFromWithoutWatch);
	Refused("-hudson level=a frames=1 rooms=1 watchfrom=eyes", kHudsonRefusedWatchWordsWithoutCombat);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien watchfrom=eyes watchfrom=side", kHudsonRefusedAskedTwice);
	// together=: a watched fight with several aliens at once
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5", &plan) == 0 && plan.watchTogether == 5, "together=5 has five aliens at once");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=8", &plan) == 0 && plan.watchTogether == 8, "and eight is the most");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien", &plan) == 0 && plan.watchTogether == 0, "a run that doesn't say has one");
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=1", kHudsonRefusedTogetherNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=9", kHudsonRefusedTogetherNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=x", kHudsonRefusedTogetherNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=", kHudsonRefusedTogetherNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien together=3", kHudsonRefusedTogetherWithoutWatch);
	Refused("-hudson level=a frames=1 rooms=1 together=3", kHudsonRefusedWatchWordsWithoutCombat);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=3 together=3", kHudsonRefusedAskedTwice);
	// alienat= with several places: one for each of together='s aliens
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien alienat=1,2,3/-4,5,-6/7,-8,9", &plan) == 0 && plan.alienAtPlaces == 3 && plan.watchTogether == 3
		&& plan.alienAtX == 1 && plan.alienAtY == 2 && plan.alienAtZ == 3 && plan.alienAtMore[0][0] == -4 && plan.alienAtMore[0][1] == 5 && plan.alienAtMore[0][2] == -6
		&& plan.alienAtMore[1][0] == 7 && plan.alienAtMore[1][1] == -8 && plan.alienAtMore[1][2] == 9, "alienat= can name a place for each alien, and that many come");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=2 every=0.5 alienat=1,2,3/4,5,6", &plan) == 0 && plan.watchTogether == 2 && plan.watchEveryMs == 500, "and goes with together= when they agree, and with every=");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien alienat=1,2,3", &plan) == 0 && plan.alienAtPlaces == 1 && plan.watchTogether == 0, "one place is one alien, as before");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien alienat=1,1,1/2,2,2/3,3,3/4,4,4/5,5,5/6,6,6/7,7,7/8,8,8", &plan) == 0 && plan.alienAtPlaces == 8 && plan.alienAtMore[6][2] == 8, "up to eight places");
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien alienat=1,1,1/2,2,2/3,3,3/4,4,4/5,5,5/6,6,6/7,7,7/8,8,8/9,9,9", kHudsonRefusedTooManyPlaces);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien alienat=1,2,3/", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien alienat=1,2,3//4,5,6", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien alienat=1,2,3/4,5", kHudsonRefusedPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien alienat=1,2,3/4,5,6", kHudsonRefusedPlacesWithoutWatch);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=3 alienat=1,2,3/4,5,6", kHudsonRefusedTogetherNotThePlaces);
	// every=: the others one at a time, as a generator sends them
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=0.5", &plan) == 0 && plan.watchEveryMs == 500, "every=0.5 is half a second between them");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=2", &plan) == 0 && plan.watchEveryMs == 2000, "every=2 is two seconds");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=10", &plan) == 0 && plan.watchEveryMs == 10000, "and 10 is the most");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=0.1", &plan) == 0 && plan.watchEveryMs == 100, "and 0.1 the least");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5", &plan) == 0 && plan.watchEveryMs == 0, "without it they all come at once");
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=0", kHudsonRefusedEveryNotASecond);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=10.1", kHudsonRefusedEveryNotASecond);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=0.55", kHudsonRefusedEveryNotASecond);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=0,5", kHudsonRefusedEveryNotASecond);
	// ":" isn't a figure, though it counts as 10 in the reading's sum, which would make it 100 tenths: only the check of its shape refuses it
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=:", kHudsonRefusedEveryNotASecond);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=.5", kHudsonRefusedEveryNotASecond);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=5.", kHudsonRefusedEveryNotASecond);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=", kHudsonRefusedEveryNotASecond);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=x.5", kHudsonRefusedEveryNotASecond);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien every=0.5", kHudsonRefusedEveryWithoutTogether);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien every=0.5 alienat=1,2,3", kHudsonRefusedEveryWithoutTogether);
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien watch=alien every=0.5 alienat=1,2,3/4,5,6/7,8,9", &plan) == 0 && plan.watchTogether == 3 && plan.watchEveryMs == 500, "every= goes with several places in alienat= too");
	Refused("-hudson level=a frames=1 rooms=1 combat=alien watch=alien together=5 every=1 every=1", kHudsonRefusedAskedTwice);
	// lampsize=, as LAMPSPOTSIZE takes it: a scale on the cone's size, 1 as built, from 0.25 to 2 (modified 2026-12-21 for the AvP port: it was a part of the screen's
	// height, from 0.05 to 0.35, written "0." and one or two digits)
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on lampsize=2", &plan) == 0 && plan.lampOn && plan.lampSizeHundredths == 200, "lampsize=2 is the most the spot goes to");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on lampsize=0.25", &plan) == 0 && plan.lampSizeHundredths == 25, "and 0.25 the least");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=blink lampsize=1.5", &plan) == 0 && plan.lampSizeHundredths == 150, "one digit after the dot is tenths, and a blinking lamp has a size too");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on", &plan) == 0 && plan.lampSizeHundredths == 0, "without it the spot is as built");
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=2.01", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=0.24", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=3", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=0,35", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=.35", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=0.355", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=1.", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=0.3x", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=", kHudsonRefusedLampSizeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lampsize=1", kHudsonRefusedLampSizeWithoutLamp);
	Refused("-hudson level=a frames=1 rooms=1 lamp=off lampsize=1", kHudsonRefusedLampSizeWithoutLamp);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampsize=1 lampsize=1", kHudsonRefusedAskedTwice);
	// lampcone= and lamphalf=, as LAMPCONE and LAMPHALFDISTANCE take them, so a run can show a cone or a reach a player set (added 2026-12-21 for the AvP port)
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on lampcone=0.96,0.94", &plan) == 0 && plan.lampConeInside == 0.96 && plan.lampConeOutside == 0.94, "lampcone= takes inside then outside");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on", &plan) == 0 && plan.lampConeInside == 0.0 && plan.lampHalfDistance == 0.0, "and without them the lamp is as built");
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampcone=0.94,0.96", kHudsonRefusedLampConeNotTwoNumbers);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampcone=0.96,0.955", kHudsonRefusedLampConeNotTwoNumbers);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampcone=0.96,0.5", kHudsonRefusedLampConeNotTwoNumbers);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampcone=0.96", kHudsonRefusedLampConeNotTwoNumbers);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampcone=0.96,", kHudsonRefusedLampConeNotTwoNumbers);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampcone=,0.94", kHudsonRefusedLampConeNotTwoNumbers);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampcone=1e9,0.94", kHudsonRefusedLampConeNotTwoNumbers);
	Refused("-hudson level=a frames=1 rooms=1 lampcone=0.96,0.94", kHudsonRefusedLampConeWithoutLamp);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampcone=0.96,0.94 lampcone=0.96,0.94", kHudsonRefusedAskedTwice);
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on lamphalf=18000", &plan) == 0 && plan.lampHalfDistance == 18000.0, "lamphalf= takes millimetres");
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lamphalf=999", kHudsonRefusedLampHalfNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lamphalf=20001", kHudsonRefusedLampHalfNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lamphalf=nan", kHudsonRefusedLampHalfNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamphalf=18000", kHudsonRefusedLampHalfWithoutLamp);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lamphalf=18000 lamphalf=18000", kHudsonRefusedAskedTwice);
	// lamprange= and lampauto=, as LAMPRANGE and LAMPAUTOBYRANGE take them (added 2026-12-21 for the AvP port)
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on lamprange=40000", &plan) == 0 && plan.lampRange == 40000.0, "lamprange= takes millimetres");
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lamprange=4999", kHudsonRefusedLampRangeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lamprange=40001", kHudsonRefusedLampRangeNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamprange=20000", kHudsonRefusedLampRangeWithoutLamp);
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on lampauto=5", &plan) == 0 && plan.lampAuto == 5.0, "lampauto= takes metres");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on", &plan) == 0 && plan.lampAuto == 0.0 && plan.lampRange == 0.0, "and without them the lamp is as built");
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampauto=0", kHudsonRefusedLampAutoNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampauto=41", kHudsonRefusedLampAutoNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampauto=2.5", kHudsonRefusedLampAutoNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 lampauto=20", kHudsonRefusedLampAutoWithoutLamp);
	Refused("-hudson level=a frames=1 rooms=1 lamp=on lampauto=20 lampauto=20", kHudsonRefusedAskedTwice);
	// #126: follow= names one thing in the level whose place and state the log says once a second
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 follow=hugger1", &plan) == 0 && strcmp(plan.follow, "hugger1") == 0, "follow= names one thing to follow");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 follow=locker_area_switch", &plan) == 0 && strcmp(plan.follow, "locker_area_switch") == 0, "with _ for a space in its name");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 follow=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", &plan) == 0 && strlen(plan.follow) == 59, "up to 59 letters");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1", &plan) == 0 && plan.follow[0] == 0, "and a run that doesn't say follows nothing");
	Refused("-hudson level=a frames=1 rooms=1 follow=", kHudsonRefusedFollowName);
	Refused("-hudson level=a frames=1 rooms=1 follow=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", kHudsonRefusedFollowName);
	Refused("-hudson level=a frames=1 rooms=1 follow=hug.ger", kHudsonRefusedFollowName);
	Refused("-hudson level=a frames=1 rooms=1 follow=hug/ger", kHudsonRefusedFollowName);
	Refused("-hudson level=a frames=1 rooms=1 follow=hugger1 follow=hugger1", kHudsonRefusedAskedTwice);
	// #126: a walk, as a player walks, through a walk-in switch, and where he looks once he's there
	Check(HudsonPlan_Read("-hudson level=a frames=1 dieat=5 walkfrom=-45280,5363,8000 walkto=-45280,5363,11000 lookat=-51005,4671,17506", &plan) == 0 && plan.walkSaid && plan.lookAtSaid
		&& plan.walkFromX == -45280 && plan.walkFromY == 5363 && plan.walkFromZ == 8000 && plan.walkToX == -45280 && plan.walkToY == 5363 && plan.walkToZ == 11000
		&& plan.lookAtX == -51005 && plan.lookAtY == 4671 && plan.lookAtZ == 17506 && plan.dieAtSeconds == 5, "a walk from one place to another, and a place to look at after it, in the level's own millimetres");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6", &plan) == 0 && plan.walkSaid && !plan.lookAtSaid, "a walk doesn't need a place to look at");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1", &plan) == 0 && !plan.walkSaid && !plan.lookAtSaid, "and a run that doesn't say has no walk");
	Refused("-hudson level=a frames=1 walkfrom=1,2,3", kHudsonRefusedWalkNeedsBoth);
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 still=yes", &plan) == 0 && plan.still, "a walk can keep the level's creatures still");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6", &plan) == 0 && !plan.still, "and doesn't unless asked");
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 still=no", kHudsonRefusedStillNotYes);
	Refused("-hudson level=a frames=1 still=yes", kHudsonRefusedStillWithoutWalk);
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 looksun=90", &plan) == 0 && plan.lookSunSeconds == 90, "at the end of a walk he can follow the sun for a while");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6", &plan) == 0 && plan.lookSunSeconds == 0, "and doesn't unless asked");
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 looksun=0", kHudsonRefusedLookSun);
	Check(HudsonPlan_Read("-hudson level=a frames=1 looksun=1", &plan) == 0 && plan.lookSunSeconds == 1, "a look can be as short as one second");
	// up to 30 minutes (raised from 10 on 2026-12-08), so a memory run of 20 minutes or more faces the sun, or a pair's middle, all the way
	Check(HudsonPlan_Read("-hudson level=a frames=1 looksun=1800", &plan) == 0 && plan.lookSunSeconds == 1800, "a look can last as long as 1800 seconds");
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 looksun=1801", kHudsonRefusedLookSun);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 looksun=x", kHudsonRefusedLookSun);
	Refused("-hudson level=a frames=1 looksun=90 looksun=60", kHudsonRefusedAskedTwice);
	Check(HudsonPlan_Read("-hudson level=a frames=1 looksun=90", &plan) == 0 && plan.lookSunSeconds == 90 && !plan.walkSaid, "or follow it with no walk, from where the level starts him");
	Check(HudsonPlan_Read("-hudson level=a frames=1 looksun=90 still=yes", &plan) == 0 && plan.still, "and that can keep the level's creatures still too");
	// looksystem=pair (added 2026-12-08): the look follows the middle a star system's pair goes round instead of the sun ("All tests for binaries
	// must face the gravity midpoint")
	Check(HudsonPlan_Read("-hudson level=a frames=1 looksun=90 looksystem=pair", &plan) == 0 && plan.lookSystemPair && plan.lookSunSeconds == 90,
		"the look at the sun can follow the middle a star system's pair goes round instead (looksystem=pair)");
	Check(HudsonPlan_Read("-hudson level=a frames=1 looksun=90", &plan) == 0 && !plan.lookSystemPair, "and doesn't unless asked");
	Refused("-hudson level=a frames=1 looksystem=pair", kHudsonRefusedLookSystemWithoutLookSun);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 looksystem=pair", kHudsonRefusedLookSystemWithoutLookSun);
	Refused("-hudson level=a frames=1 looksun=90 looksystem=sun", kHudsonRefusedLookSystem);
	Refused("-hudson level=a frames=1 looksun=90 looksystem=pairs", kHudsonRefusedLookSystem);
	Refused("-hudson level=a frames=1 looksun=90 looksystem=pair looksystem=pair", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 still=yes still=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 walkto=1,2,3", kHudsonRefusedWalkNeedsBoth);
	Refused("-hudson level=a frames=1 lookat=1,2,3", kHudsonRefusedLookAtWithoutWalk);
	Refused("-hudson level=a frames=1 walkfrom=1,2 walkto=1,2,3", kHudsonRefusedWalkPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=1,2,3,4", kHudsonRefusedWalkPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 lookat=x,y,z", kHudsonRefusedWalkPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkfrom=1,2,3 walkto=4,5,6", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walkto=4,5,6", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien walkfrom=1,2,3 walkto=4,5,6", kHudsonRefusedWalkNotAlone);
	Refused("-hudson level=a frames=1 rooms=1 walkfrom=1,2,3 walkto=4,5,6", kHudsonRefusedWalkNotAlone);
	// holdat= (added 2026-12-29): a hold is a walk that never walks: he's put at holdat= and held there, with what a walk does once he's there
	Check(HudsonPlan_Read("-hudson level=a frames=1 holdat=1,2,3", &plan) == 0 && plan.holdSaid && plan.walkSaid && !plan.holdOnCeiling
		&& plan.walkFromX == 1 && plan.walkFromY == 2 && plan.walkFromZ == 3 && plan.walkToX == 1 && plan.walkToY == 2 && plan.walkToZ == 3,
		"holdat= is read as a walk from that place to the same place, and held");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6", &plan) == 0 && !plan.holdSaid, "and a walk is no hold");
	Refused("-hudson level=a frames=1 holdat=1,2,3 walkfrom=4,5,6 walkto=7,8,9", kHudsonRefusedHoldWithWalk);
	Refused("-hudson level=a frames=1 holdat=1,2,3 walkto=7,8,9", kHudsonRefusedHoldWithWalk);
	Refused("-hudson level=a frames=1 holdat=1,2", kHudsonRefusedWalkPlaceNotThreeNumbers);
	Refused("-hudson level=a frames=1 holdat=1,2,3 holdat=1,2,3", kHudsonRefusedAskedTwice);
	Check(HudsonPlan_Read("-hudson level=a frames=3000 seconds=60 holdat=1,2,3 lookat=4,5,6 walklook=30 walkwait=10 still=yes record=pictures", &plan) == 0 && plan.holdSaid
		&& plan.lookAtSaid && plan.walkLookSeconds == 30 && plan.walkWaitSeconds == 10 && plan.still && plan.pictures,
		"a hold takes the words a walk takes once he's there: lookat=, walklook=, walkwait=, still= and its pictures");
	Refused("-hudson level=a frames=1 rooms=1 holdat=1,2,3", kHudsonRefusedWalkNotAlone);
	Check(HudsonPlan_Read("-hudson level=a frames=2400 seconds=40 holdat=1,2,3 walkwait=10 walklook=30", &plan) == 0, "a hold walks for no time, so its wait and its look are all the run needs");
	Check(HudsonPlan_Read("-hudson level=a frames=2400 seconds=40 walkfrom=1,2,3 walkto=4,5,6 walkwait=10 walklook=30", &plan) != 0, "where a walk of up to 30 s needs more");
	Check(HudsonPlan_Read("-hudson level=a frames=1 holdat=1,2,3 species=alien", &plan) == 0 && plan.playAsAlien, "a hold can be an alien's");
	Check(HudsonPlan_Read("-hudson level=a frames=1 holdat=1,2,3 species=predator", &plan) == 0 && plan.playAsPredator, "or a Predator's");
	Refused("-hudson level=a frames=1 species=alien", kHudsonRefusedSpeciesWithoutGun);
	Check(HudsonPlan_Read("-hudson level=a frames=1 holdat=1,2,3 species=alien holdon=ceiling", &plan) == 0 && plan.holdOnCeiling, "an alien can be held on a ceiling");
	Refused("-hudson level=a frames=1 holdon=ceiling species=alien", kHudsonRefusedHoldOnWithoutHold);
	Refused("-hudson level=a frames=1 holdat=1,2,3 holdon=ceiling", kHudsonRefusedHoldOnNotAlien);
	Refused("-hudson level=a frames=1 holdat=1,2,3 species=predator holdon=ceiling", kHudsonRefusedHoldOnNotAlien);
	Refused("-hudson level=a frames=1 holdat=1,2,3 species=alien holdon=floor", kHudsonRefusedHoldOn);
	Refused("-hudson level=a frames=1 holdat=1,2,3 species=alien holdon=ceiling holdon=ceiling", kHudsonRefusedAskedTwice);
	// walklook=: how long he looks once he's there (added 2026-12-05 for the AvP port)
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walklook=60", &plan) == 0 && plan.walkLookSeconds == 60, "he can look for longer once he's there");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walklook=6", &plan) == 0 && plan.walkLookSeconds == 6, "as short as the 6 seconds of before");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6", &plan) == 0 && plan.walkLookSeconds == 0, "and with nothing said, the 6 seconds of before");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkburst=30", &plan) == 0 && plan.walkBurst == 30, "a row of pictures every 200 ms: up to 30");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkburst=31", &plan) != 0, "but not 31");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walkburst=5", &plan) != 0, "nor without record=pictures");
	Check(HudsonPlan_Read("-hudson level=a frames=1 record=pictures walkburst=5", &plan) != 0, "nor without a walk");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walkmark=yes", &plan) == 0 && plan.walkMark, "walkmark=yes presses the mark key once he has walked");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walkmark=no", &plan) != 0 && HudsonPlan_Read("-hudson level=a frames=1 walkmark=yes", &plan) != 0, "walkmark= says only yes, and needs a walk");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkburst=5 walkburststep=100", &plan) == 0 && plan.walkBurstStepMs == 100, "a step between them of 100 ms");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkburst=5 walkburststep=10", &plan) != 0, "but not under 50");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkburststep=100", &plan) != 0, "nor without walkburst");
	// walkdwell=: the walk's first picture waits this many seconds after he gets there; 0 or no word is today's
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=60", &plan) == 0 && plan.walkDwellSeconds == 60, "the first picture can wait 60 seconds");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures", &plan) == 0 && plan.walkDwellSeconds == 0 && !plan.walkDwellSaid, "with no word there is no dwell, as before");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=0", &plan) == 0 && plan.walkDwellSeconds == 0 && plan.walkDwellSaid, "walkdwell=0 is the same as no word");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkdwell=0", &plan) == 0 && plan.walkDwellSeconds == 0, "and 0 asks nothing of the walk, so it can stand alone");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=1 walklook=11", &plan) == 0 && plan.walkDwellSeconds == 1, "as short as 1 second");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=595 walklook=600", &plan) == 0 && plan.walkDwellSeconds == 595, "a long dwell with a look that ends after the pictures");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=600", &plan) == 0 && plan.walkDwellSeconds == 600, "600 is the most, with no walklook= to end the run early");
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=601", kHudsonRefusedWalkDwellNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=-5", kHudsonRefusedWalkDwellNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=ten", kHudsonRefusedWalkDwellNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=2.5", kHudsonRefusedWalkDwellNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=", kHudsonRefusedWalkDwellNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=1000000000", kHudsonRefusedWalkDwellNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=10 walkdwell=10", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=0 walkdwell=10", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walkdwell=10", kHudsonRefusedWalkDwellWithoutWalk);
	Refused("-hudson level=a frames=1 rooms=1 record=pictures walkdwell=10", kHudsonRefusedWalkDwellWithoutWalk);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=10 looksun=90", kHudsonRefusedWalkDwellWithLookSun);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=60 walklook=64", kHudsonRefusedWalkDwellPastLook);
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkdwell=60 walklook=65", &plan) == 0, "the two pictures (the last 5 s after the first's start) fit in a look of 65 s after 60");
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkburst=5 walkburststep=1000 walkdwell=60 walklook=63", kHudsonRefusedWalkDwellPastLook);
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkburst=5 walkburststep=1000 walkdwell=60 walklook=64", &plan) == 0, "a row of 5 pictures a second apart ends 4 s after its first: 64 is enough");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 record=pictures walkburst=5 walkdwell=60 walklook=61", &plan) == 0, "a row's default 200 ms step: 5 pictures end 0.8 s after the first, 61 is enough");

	// walkwait=: the walk starts this many seconds after the level starts, not 3. A hidden walk can wait N seconds after the level starts before the marine moves, so he walks through water that has had time to stand
	Check(HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=190", &plan) == 0 && plan.walkWaitSeconds == 190 && plan.walkWaitSaid, "the walk can wait 190 seconds");
	Check(HudsonPlan_WalkStartsAfterMs(&plan) == 190000, "and starts at 190 seconds, not at 3");
	Check(HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6", &plan) == 0 && !plan.walkWaitSaid && plan.walkWaitSeconds == 0 && HudsonPlan_WalkStartsAfterMs(&plan) == 3000, "with no word the walk starts at 3000 ms, as before");
	Check(HudsonPlan_Read("-hudson level=a frames=1 seconds=10 walkfrom=1,2,3 walkto=4,5,6", &plan) == 0 && HudsonPlan_WalkStartsAfterMs(&plan) == 3000, "and a short plan with no word is not held to anything new");
	Check(HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=0", &plan) == 0 && plan.walkWaitSaid && HudsonPlan_WalkStartsAfterMs(&plan) == 0, "walkwait=0 starts the walk at once");
	Check(HudsonPlan_Read("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walkwait=0", &plan) == 0, "and asks nothing of a short run");
	Check(HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=600 seconds=700", &plan) == 0 && plan.walkWaitSeconds == 600 && HudsonPlan_WalkStartsAfterMs(&plan) == 600000, "600 is the most");
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=601", kHudsonRefusedWalkWaitNotANumber);
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=-1", kHudsonRefusedWalkWaitNotANumber);
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=2.5", kHudsonRefusedWalkWaitNotANumber);
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=abc", kHudsonRefusedWalkWaitNotANumber);
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=", kHudsonRefusedWalkWaitNotANumber);
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=1000000000", kHudsonRefusedWalkWaitNotANumber);
	Check(HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=abc", &plan) != 0 && plan.walkWaitSeconds == 0 && !plan.walkWaitSaid && HudsonPlan_WalkStartsAfterMs(&plan) == 3000, "a refused number leaves the walk its 3 seconds");
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=10 walkwait=10", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=0 walkwait=10", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=100000 walkwait=10", kHudsonRefusedWalkWaitWithoutWalk);
	Refused("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=10 dieat=30", kHudsonRefusedWalkWaitWithDieAt);
	// the run has to be long enough for the wait, a walk of up to 30 s and the look: 190 + 30 + 6 (no walklook=, no dwell) = 226
	Check(HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=190 seconds=226", &plan) == 0, "226 seconds hold 190 s of wait, 30 of walk and 6 of looking");
	{
		const char *const got = HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=190 seconds=225", &plan);
		Check(got != 0 && strstr(got, "walkwait= 190 s") && strstr(got, "a walk of up to 30 s") && strstr(got, "6 s of looking") && strstr(got, "take 226 s") && strstr(got, "seconds= is 225") && strstr(got, "at least 226"), "one second short is refused, with the wait, the walk, the look, the total and seconds= said");
	}
	Check(HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=190 walklook=20 seconds=240", &plan) == 0, "with walklook= 20 the total is 240, and 240 seconds hold it");
	{
		const char *const got = HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=190 walklook=20 seconds=239", &plan);
		Check(got != 0 && strstr(got, "20 s of looking") && strstr(got, "take 240 s") && strstr(got, "seconds= is 239"), "and 239 do not");
	}
	Check(HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=190 record=pictures walkburst=12 walkburststep=1000 seconds=233", &plan) == 0, "a row of 12 pictures a second apart looks 12 + 1 s: 190 + 30 + 13 = 233");
	{
		const char *const got = HudsonPlan_Read("-hudson level=a frames=100000 walkfrom=1,2,3 walkto=4,5,6 walkwait=190 record=pictures walkburst=12 walkburststep=1000 seconds=232", &plan);
		Check(got != 0 && strstr(got, "13 s of looking") && strstr(got, "take 233 s"), "and 232 do not");
	}
	{
		const char *const got = HudsonPlan_Read("-hudson level=a frames=1000 walkfrom=1,2,3 walkto=4,5,6 walkwait=190", &plan);
		Check(got != 0 && strstr(got, "frames= is 1000") && strstr(got, "13560 frames at 60 a second"), "frames= under the total at 60 a second is refused, with its numbers: 226 s is 13560 frames");
	}
	Check(HudsonPlan_Read("-hudson level=a frames=13560 walkfrom=1,2,3 walkto=4,5,6 walkwait=190", &plan) == 0, "13560 frames hold it");
	Check(HudsonPlan_Read("-hudson level=a frames=2000 fps=uncapped walkfrom=1,2,3 walkto=4,5,6 walkwait=190", &plan) == 0, "an uncapped run says nothing of frames a second, so only seconds= is held");
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walklook=5", kHudsonRefusedWalkLookNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walklook=601", kHudsonRefusedWalkLookNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walklook=ten", kHudsonRefusedWalkLookNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walklook=-10", kHudsonRefusedWalkLookNotANumber);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walklook=10 walklook=10", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 walklook=10", kHudsonRefusedWalkLookWithoutWalk);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 walklook=60 looksun=90", kHudsonRefusedWalkLookWithLookSun);
	Refused("-hudson level=a frames=1 walkfrom=1,2,3 walkto=4,5,6 looksun=90 walklook=60", kHudsonRefusedWalkLookWithLookSun);
	Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared record=pictures walkfrom=1,2,3 walkto=4,5,6", &plan) == 0 && plan.pictures && plan.walkSaid, "a walk can ask for its pictures without rooms=");
	Refused("-hudson level=a frames=1 machine=shared record=pictures walkfrom=1,2,3", kHudsonRefusedPicturesWithoutRooms);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien standat=1,2,3 standat=1,2,3", kHudsonRefusedAskedTwice);

	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien", &plan) == 0 && plan.combatAliens == 1, "one alien unless it says");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien aliens=5", &plan) == 0 && plan.combatAliens == 5, "aliens= says how many");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 combat=alien aliens=50", &plan) == 0 && plan.combatAliens == 50, "up to the most");
	Refused("-hudson level=a frames=1 rooms=1 combat=alien aliens=", kHudsonRefusedAliensNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien aliens=five", kHudsonRefusedAliensNotANumber);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien aliens=0", kHudsonRefusedAliensOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien aliens=51", kHudsonRefusedAliensOutOfRange);
	Refused("-hudson level=a frames=1 rooms=1 combat=alien aliens=2 aliens=2", kHudsonRefusedAskedTwice);
	Refused("-hudson level=a frames=1 rooms=1 aliens=2", kHudsonRefusedAliensWithoutCombat);
}

static void TestPicturesNames()
{
	Check(HudsonPlan_PictureIsNamed("graphics/Envrnmts/Derelict/Hive01.RIM", "hive01"), "a picture is known by the last part of its path, in capitals or not");
	Check(HudsonPlan_PictureIsNamed("graphics\\Envrnmts\\Derelict\\HIVE01.rim", "Hive01"), "whichever way its slashes go");
	Check(HudsonPlan_PictureIsNamed("Hive01", "hive01"), "with or without a folder or an ending");
	Check(!HudsonPlan_PictureIsNamed("graphics/Hive011.RIM", "hive01"), "a longer name isn't it");
	Check(!HudsonPlan_PictureIsNamed("graphics/Hive0.RIM", "hive01"), "nor is a shorter one");
	Check(!HudsonPlan_PictureIsNamed("hive01/other.rim", "hive01"), "and a folder of that name doesn't count");
	Check(!HudsonPlan_PictureIsNamed("graphics/Hive01_Normal.rim", "hive01"), "nor does its map");
	Check(!HudsonPlan_PictureIsNamed(0, "hive01") && !HudsonPlan_PictureIsNamed("a", 0) && !HudsonPlan_PictureIsNamed("a", ""), "and nothing matches nothing");
}

static void TestWallSpots()
{
	// a wall 4 metres wide and 3 tall, from x = 0, at z = 0, facing along z. y goes up as it gets smaller, as in the game
	int const wall[4][3] = { { 0, -3000, 0 }, { 4000, -3000, 0 }, { 4000, 0, 0 }, { 0, 0, 0 } };
	HudsonWallSpot spot;

	Check(HudsonPlan_WallSpot(wall, 4, 0.0, 0.0, 65536.0, &spot), "an upright polygon is a wall");
	Check(spot.wide == 4000.0 && spot.tall == 3000.0, "it knows how wide it is along the wall, and how tall");
	Check(spot.size == 12000000.0, "its size is one of those times the other");
	Check(spot.x == 2000 && spot.y == -1500 && spot.z == kHudsonWallDistance, "he stands straight out from its middle, on the side it faces");
	Check(spot.towardsX == 0 && spot.towardsZ == -kHudsonViewDistance, "and the way to the wall is back along that");

	Check(HudsonPlan_WallSpot(wall, 4, 0.0, 0.0, -65536.0, &spot) && spot.z == -kHudsonWallDistance && spot.towardsZ == kHudsonViewDistance, "facing the other way, he stands on the other side");

	int const sideWall[4][3] = { { 0, -3000, 0 }, { 0, -3000, 4000 }, { 0, 0, 4000 }, { 0, 0, 0 } };

	Check(HudsonPlan_WallSpot(sideWall, 4, 65536.0, 0.0, 0.0, &spot) && spot.x == kHudsonWallDistance && spot.z == 2000 && spot.size == 12000000.0, "a wall along z is measured along z");

	Check(HudsonPlan_WallSpot(wall, 4, 0.0, 0.4848, 0.8746, &spot), "one leaning 29 degrees is still a wall");
	Check(!HudsonPlan_WallSpot(wall, 4, 0.0, 0.5150, 0.8572, &spot), "one leaning 31 degrees isn't");
	Check(HudsonPlan_WallSpot(wall, 4, 0.0, -0.4848, 0.8746, &spot), "and it's the same leaning the other way");
	Check(!HudsonPlan_WallSpot(wall, 4, 0.0, -0.5150, 0.8572, &spot), "both ways");
	Check(!HudsonPlan_WallSpot(wall, 4, 0.0, 65536.0, 65536.0, &spot), "one leaning 45 degrees isn't");
	Check(!HudsonPlan_WallSpot(wall, 4, 0.0, 65536.0, 0.0, &spot), "a floor isn't");
	Check(!HudsonPlan_WallSpot(wall, 4, 0.0, -65536.0, 0.0, &spot), "a ceiling isn't");
	Check(!HudsonPlan_WallSpot(wall, 4, 0.0, 0.0, 0.0, &spot), "something facing no way at all isn't");

	// wide and tall enough, so only the number of corners can be what refuses it
	int const twoCorners[2][3] = { { 0, -3000, 0 }, { 4000, 0, 0 } };

	Check(!HudsonPlan_WallSpot(twoCorners, 2, 0.0, 0.0, 65536.0, &spot), "and two corners don't make a polygon");

	int const narrow[4][3] = { { 0, -3000, 0 }, { 499, -3000, 0 }, { 499, 0, 0 }, { 0, 0, 0 } };
	int const justWideEnough[4][3] = { { 0, -3000, 0 }, { 500, -3000, 0 }, { 500, 0, 0 }, { 0, 0, 0 } };
	int const low[4][3] = { { 0, -499, 0 }, { 4000, -499, 0 }, { 4000, 0, 0 }, { 0, 0, 0 } };
	int const justTallEnough[4][3] = { { 0, -500, 0 }, { 4000, -500, 0 }, { 4000, 0, 0 }, { 0, 0, 0 } };

	Check(!HudsonPlan_WallSpot(narrow, 4, 0.0, 0.0, 65536.0, &spot), "too narrow to judge anything by");
	Check(HudsonPlan_WallSpot(justWideEnough, 4, 0.0, 0.0, 65536.0, &spot), "half a metre wide is enough");
	Check(!HudsonPlan_WallSpot(low, 4, 0.0, 0.0, 65536.0, &spot), "too low");
	Check(HudsonPlan_WallSpot(justTallEnough, 4, 0.0, 0.0, 65536.0, &spot), "half a metre tall is enough");
}

static void TestWallViews()
{
	int x = 0, z = 0;

	Check(HudsonPlan_WallViewDegrees(0) == 0 && HudsonPlan_WallViewStep(0) == 0, "the first view looks straight at the wall");
	Check(HudsonPlan_WallViewDegrees(1) == 35 && HudsonPlan_WallViewStep(1) == 0, "the second is turned, from the same place");
	Check(HudsonPlan_WallViewDegrees(2) == 0 && HudsonPlan_WallViewStep(2) == 1000, "the third looks straight at it from a metre along it");
	Check(HudsonPlan_WallViewDegrees(3) == -35 && HudsonPlan_WallViewStep(3) == 0, "then turned the other way");
	Check(HudsonPlan_WallViewDegrees(4) == 0 && HudsonPlan_WallViewStep(4) == -1000, "and a step the other way");
	Check(HudsonPlan_WallViewDegrees(7) == 0 && HudsonPlan_WallViewStep(7) == 2000, "and there's one for as many views as a run can ask for");
	Check(kHudsonMostViews == 8, "which is 8");
	Check(HudsonPlan_WallViewDegrees(-1) == 0 && HudsonPlan_WallViewStep(-1) == 0 && HudsonPlan_WallViewDegrees(8) == 0 && HudsonPlan_WallViewStep(8) == 0, "and a number past either end can't read past the list");

	HudsonPlan_WallViewDirection(0, 0, -3000, &x, &z);
	Check(x == 0 && z == -3000, "straight at it is the way to the wall, exactly");

	HudsonPlan_WallViewDirection(1, 0, -3000, &x, &z);
	Check(x == -1721 && z == -2457, "turned 35 degrees it's still the same length, and still towards the wall");

	HudsonPlan_WallViewDirection(3, 0, -3000, &x, &z);
	Check(x == 1721 && z == -2457, "and the other way is the same on the other side");

	HudsonPlan_WallViewDirection(2, 0, -3000, &x, &z);
	Check(x == 0 && z == -3000, "from the step it faces the same way as the first, so the two can be compared");

	HudsonPlan_WallViewPlace(0, 0, -3000, &x, &z);
	Check(x == 0 && z == 0, "the first view is from where he first stood");

	HudsonPlan_WallViewPlace(2, 0, -3000, &x, &z);
	Check(x == -1000 && z == 0, "the step is along the wall, so he stays the same distance from it");

	HudsonPlan_WallViewPlace(4, 0, -3000, &x, &z);
	Check(x == 1000 && z == 0, "and the other step goes the other way");

	HudsonPlan_WallViewPlace(2, 3000, 0, &x, &z);
	Check(x == 0 && z == -1000, "whichever way the wall runs");

	HudsonPlan_WallViewPlace(2, 2121, 2121, &x, &z);
	Check(x == 707 && z == -707, "and it's a metre on a slant too");

	HudsonPlan_WallViewPlace(2, 0, 0, &x, &z);
	Check(x == 0 && z == 0, "with no way to the wall there's no step");

	Check(HudsonPlan_OnePictureCovers(4540.0, 64.0, 128.0) == 9080.0, "a wall 4.54 m wide showing half a picture means one picture covers 9.08 m");
	Check(HudsonPlan_OnePictureCovers(4540.0, 0.0, 128.0) == 0.0, "and a wall showing none of it says 0, and doesn't divide by nothing");
}

static void TestTheWaysOfDrawing()
{
	int const count = HudsonPlan_CompareCaseCount();
	std::string names;
	bool allDifferent = true;

	for (int i = 0; i < count; i++)
	{
		std::string const name = std::string("[") + HudsonPlan_CompareCase(i).name + "]";

		allDifferent = allDifferent && names.find(name) == std::string::npos;
		names += name;
	}

	Check(count == 9 && allDifferent, "there are 9 ways of drawing a view, each with a name of its own");

	// Each of these is what the comparison afterwards relies on: tools/hudson/compare-pictures.ps1 compares them by name.
	struct Expected { const char *name; int lighting; bool heightFlipped; bool tiltFlipped; bool noDepth; };

	static const Expected kExpected[] =
	{
		{ "gouraud",       kHudsonLightingGouraud,  false, false, false },
		{ "perpixel",      kHudsonLightingPerPixel, false, false, false },
		{ "normals",       kHudsonLightingNormals,  false, false, false },
		{ "relief",        kHudsonLightingRelief,   false, false, false },
		{ "relief-flip",   kHudsonLightingRelief,   true,  false, false },
		{ "relief-tilt",   kHudsonLightingRelief,   false, true,  false },
		{ "relief-depth0", kHudsonLightingRelief,   false, false, true  },
		{ "relief-again",  kHudsonLightingRelief,   false, false, false },
		{ "normals-again", kHudsonLightingNormals,  false, false, false }
	};

	bool allRight = count == (int)(sizeof(kExpected) / sizeof(kExpected[0]));

	for (int i = 0; allRight && i < count; i++)
	{
		HudsonCompareCase const &drawing = HudsonPlan_CompareCase(i);
		Expected const &wanted = kExpected[i];

		allRight = strcmp(drawing.name, wanted.name) == 0 && drawing.lighting == wanted.lighting && drawing.heightFlipped == wanted.heightFlipped && drawing.tiltFlipped == wanted.tiltFlipped && drawing.noDepth == wanted.noDepth;
	}

	Check(allRight, "and each is exactly what its name says");
	Check(strcmp(HudsonPlan_CompareCase(-1).name, "gouraud") == 0 && strcmp(HudsonPlan_CompareCase(count).name, "gouraud") == 0, "and a number past either end can't read past the list");
}

static void TestFolders()
{
	Check(!HudsonPlan_FolderIsRefused("C:\\Users\\someone\\source\\AvP-run-hudson\\AvPx.exe"), "a test copy of the game is fine");
	Check(HudsonPlan_FolderIsRefused("C:\\Program Files (x86)\\Steam\\steamapps\\common\\Aliens versus Predator Classic\\AvPx.exe"), "the Steam folder isn't");
	Check(HudsonPlan_FolderIsRefused("D:\\SteamApps\\common\\AvP\\AvPx.exe"), "whatever its capitals");
	Check(HudsonPlan_FolderIsRefused(0), "and a folder nobody can find isn't either");

	char const *const steam = "C:\\Program Files (x86)\\Steam\\steamapps\\common\\AvP\\bin\\AvP_Classic.exe";
	char const *const testCopy = "C:\\Users\\someone\\source\\AvP-run-tour\\AvPx.exe";
	HudsonPlan without, with;

	char const *const readWithout = HudsonPlan_Read("-hudson level=a frames=1", &without);
	char const *const readWith = HudsonPlan_Read("-hudson level=a frames=1 steam=yes", &with);

	Check(readWithout == 0 && !without.steamFolderAllowed, "a run isn't let into a Steam folder unless it asks");
	Check(readWith == 0 && with.steamFolderAllowed, "and steam=yes asks");
	Check(!HudsonPlan_FolderIsAllowed(steam, readWithout, without), "without the word, a Steam folder stays refused");
	Check(HudsonPlan_FolderIsAllowed(steam, readWith, with), "with it, a Steam folder is allowed");
	Check(!HudsonPlan_FolderIsAllowed(steam, kHudsonRefusedNoLevel, with), "but not if anything else on the command line was refused");
	Check(!HudsonPlan_FolderIsAllowed(0, readWith, with), "and a folder nobody can find never is");
	Check(HudsonPlan_FolderIsAllowed(testCopy, readWithout, without), "a test copy needs no word");
	Check(HudsonPlan_FolderIsAllowed(testCopy, kHudsonRefusedNoLevel, without), "and a refused command line in one still gets as far as saying why");
}

static std::string ReadSourceFile(const char *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	// Windows line endings are taken out, because a copy of the repository can have them or not. In ONE pass: taking them out one at a time, each with its own erase,
	// moved all the text after it again, so a file of 12,000 lines (hudson.cpp) was shifted 12,000 times on every one of the 79 times it is read, and the test took two minutes.
	std::string text = all.str();

	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());

	return text;
}

// The text from one marker up to the next one after it. Empty if either isn't there, so a check looking inside it fails instead of passing on nothing.
static std::string Between(const std::string &text, const char *from, const char *to)
{
	std::string::size_type const start = text.find(from);

	if (start == std::string::npos)
	{
		return "";
	}

	std::string::size_type const end = text.find(to, start);

	return (end == std::string::npos) ? "" : text.substr(start, end - start);
}

static bool Has(const std::string &text, const char *words)
{
	return text.find(words) != std::string::npos;
}

// How many times these words are in the text
static int CountOf(const std::string &text, const char *words)
{
	int count = 0;

	for (size_t at = text.find(words); at != std::string::npos; at = text.find(words, at + 1))
	{
		count++;
	}

	return count;
}

// Both are there, and the first comes first
static bool ComesBefore(const std::string &text, const char *first, const char *second)
{
	std::string::size_type const one = text.find(first);
	std::string::size_type const two = text.find(second);

	return one != std::string::npos && two != std::string::npos && one < two;
}

// A HOLD IN THE GAME (holdat=, holdon=ceiling; hudson.cpp A HOLD), read from the code: the custom maps page takes the run's species before its Start is pressed,
// the put and every frame of a hold hold him, and the camera's tidy of his turn is left out for an alien on a ceiling, whose turn the game's wall-walk turns over
static void TestTheHoldInTheGame()
{
	std::string const hudson = ReadSourceFile("avpx/testing/hudson/hudson.cpp");
	std::string const menus = ReadSourceFile("avpx/game/menus/menus.cpp");
	std::string const page = Between(menus, "static void ShowTheCustomMapsPageForHudsonRun(void)", "// The page's own Start row, pressed the way a player does");
	std::string const camera = Between(hudson, "void Hudson_PointTheCamera(VECTORCH *place, MATRIXCH *turn)", "bool Hudson_KeepsStill(STRATEGYBLOCK *block)");
	std::string const walk = Between(hudson, "static void WalkHim(PLAYER_STATUS *status)", "void Hudson_NetInput(void *playerStatus)");

	Check(page.find("CustomMapSpecies = Hudson_PlayAsAlien() ? 2 : Hudson_PlayAsPredator() ? 1 : 0;") != std::string::npos,
		"a custommap= run's species= is the page's own species row, before its Start is pressed (else it played as a marine)");
	Check(ComesBefore(camera, "if (!(plan.holdSaid && plan.holdOnCeiling))", "HudsonNav_TidyHisTurn(marine);"),
		"the camera's tidy of his turn is left out for an alien held on a ceiling (it made him upright, his eye over his body)");
	Check(walk.find("HoldHim(status, me, true, 0);") != std::string::npos && walk.find("HoldHim(status, me, false, now - walkStageSince);") != std::string::npos,
		"a hold holds him at the put and every frame after it");
	Check(hudson.find("status->Mvt_InputRequests.Flags.Rqst_Crouch = CrouchIsToggleKey ? 0 : 1;") != std::string::npos,
		"the ceiling hold asks the crouch as the player's toggle-crouch setting reads it (with it on, a crouch held every frame is a press to stand up)");
	Check(hudson.find("the game moved him at most %d mm across and %d mm up or down before he was put back") != std::string::npos,
		"the hold's line says how far the game moved him before each put-back, so a hold the game would lose says so");
}

static void TestTheRealGame()
{
	std::string const winmain = ReadSourceFile("avpx/game/main/winmain.cpp");
	std::string const hudson = ReadSourceFile("avpx/testing/hudson/hudson.cpp");
	std::string const menus = ReadSourceFile("avpx/game/menus/menus.cpp");

	std::string const reading = Between(hudson, "void Hudson_ReadCommandLine(const char *commandLine)", "int Hudson_CheckBeforeStarting()");

	Check(ComesBefore(winmain, "Hudson_ReadCommandLine(lpCmdLine);", "ClearLog();"), "the game finds out it's a run before the log starts");
	Check(ComesBefore(reading, "HudsonPlan_IsAskedFor", "HudsonPlan_FolderIsAllowed"), "only a run has its folder looked at");
	Check(ComesBefore(reading, "HudsonPlan_FolderIsAllowed", "TerminateProcess"), "and the wrong folder ends the game there");
	Check(ComesBefore(reading, "TerminateProcess", "HudsonRunIsOn = true"), "before anything can take this for a run and use its folder");
	Check(Has(reading, "kHudsonExitWrongFolder"), "with its own exit code");
	Check(!reading.empty() && !Has(reading, "WriteResult") && !Has(reading, "GetSaveFolderPath") && !Has(reading, "LogString") && !Has(reading, "LogErrorString") && !Has(reading, "fopen"), "and nothing is written on the way out");
	Check(ComesBefore(reading, "HudsonPlan_IsAskedFor", "SetErrorMode("), "only a run tells Windows not to ask anyone about errors");
	Check(Has(reading, "SEM_NOGPFAULTERRORBOX") && Has(reading, "SEM_FAILCRITICALERRORS") && Has(reading, "SEM_NOOPENFILEERRORBOX"), "and that covers all three kinds of box");

	std::string const video = Between(hudson, "void Hudson_SetVideoSettings()", "int Hudson_MarineEpisode()");

	Check(ComesBefore(video, "Config_GetInt(\"[VideoMode]\", \"Width\"", "Config_SetInt(\"[VideoMode]\", \"Width\""), "in a new folder the width is put there, then set");
	Check(ComesBefore(video, "Config_GetInt(\"[VideoMode]\", \"Height\"", "Config_SetInt(\"[VideoMode]\", \"Height\""), "and the height");
	Check(ComesBefore(video, "Config_GetBool(\"[VideoMode]\", \"UseVSync\"", "Config_SetBool(\"[VideoMode]\", \"UseVSync\""), "and waiting for the screen");
	Check(Has(hudson, "size=%ux%u vsync=%s") && Has(hudson, "ScreenWidthGiven(), ScreenHeightGiven()") && Has(hudson, "return d3d.d3dpp.BackBufferWidth;") && Has(hudson, "return d3d.d3dpp.BackBufferHeight;"), "and the result says what the graphics card really got");

	std::string const window = ReadSourceFile("avpx/platform/windows/win_proj.cpp");

	Check(Has(window, "Hudson_StaysOutOfTheWay() ? SW_SHOWNOACTIVATE : (HudsonRunIsOn ? SW_SHOW : nCmdShow)"), "a run's window opens without asking for the focus");
	Check(Has(window, "Hudson_StaysOutOfTheWay() ? WS_EX_NOACTIVATE : 0"), "and can't be activated, which a normal game's can");
	Check(Has(window, "SWP_SHOWWINDOW | (Hudson_StaysOutOfTheWay() ? (SWP_NOACTIVATE | SWP_NOZORDER) : 0)"), "and sizing it doesn't take the focus or bring it to the front, as it does in a normal game");

	std::string const writing = Between(hudson, "static void WriteResult(const char *howItEnded, int code)", "static void EndAtOnce(");

	Check(ComesBefore(writing, "code == kHudsonExitFinished", "LogString(std::string(\"hudson: \") + line)"), "a run that finished logs an ordinary line");
	Check(Has(Between(writing, "else\n", "\n}\n"), "LogErrorString"), "and any other ending logs an error, which goes to the disk at once");

	Check(Has(winmain, "if (HudsonRunIsOn)\n\t{\n\t\tHudson_SetVideoSettings();\n\t}\n\telse\n\t{\n\t\tMusic_Init();"),
		"a run doesn't start the level music, which it won't play (Music_Init only outside a run)");

	std::string const settings = ReadSourceFile("tools/hudson/AliensVsPredator.cfg");
	std::string const script = ReadSourceFile("tools/hudson/run-hudson.ps1");

	Check(Has(settings, "Width = 1280") && Has(settings, "Height = 720") && Has(settings, "UseVSync = false"), "the known settings are the size and the waiting a run uses");
	Check(Has(script, "Clear-HudsonRunFolder $folder"), "the script clears what the last run left");
	Check(ComesBefore(script, "Clear-HudsonRunFolder $folder", "Copy-Item -LiteralPath $settings"), "before it puts the known settings there");
	Check(ComesBefore(script, "Copy-Item -LiteralPath $settings", "Start-Process"), "before the game starts");
	Check(ComesBefore(script, "$folder -match 'steamapps'", "Clear-HudsonRunFolder $folder"), "and only after refusing a Steam folder");
	Check(Has(script, "if ($refusal) { Stop-Here"), "and if it can't clear them, the game doesn't start");
	Check(Has(script, "settings_sha256="), "and it records which settings they were");
	// THE EXE'S DLLS BEFORE IT STARTS (added 2026-12-03: a run whose folder lacked a DLL put Windows' "not found" box on the screen).
	// The script reads the exe's own import tables by their bytes, starting and loading nothing, and refuses in words a DLL that is in neither
	// the game folder nor Windows' own folder for that kind of program, before anything starts.
	Check(Has(script, "function Get-MissingDlls([string]$exe)") && Has(script, "[System.IO.File]::ReadAllBytes($exe)") &&
		!Has(script, "Add-Type") && !Has(script, "DllImport") && !Has(script, "LoadLibrary"),
		"the script reads the exe's imports from its bytes, with nothing compiled or loaded to do it");
	Check(Has(script, "Join-Path $env:SystemRoot 'SysWOW64'") && Has(script, "$missingDlls = @(Get-MissingDlls $exePath)") &&
		Has(script, "if ($missingDlls.Count -gt 0) { Stop-Here"), "a DLL in neither the game folder nor Windows' own folder for it refuses the run in words");
	Check(ComesBefore(script, "if (-not (Test-Path -LiteralPath $exePath))", "$missingDlls = @(Get-MissingDlls $exePath)") &&
		ComesBefore(script, "$missingDlls = @(Get-MissingDlls $exePath)", "Start-Process"), "and that is checked before the game starts, so no box can reach the screen");

	std::string const camera = Between(ReadSourceFile("avpx/renderer/shared/view.cpp"), "void UpdateCamera(void)", "void AVPGetInViewVolumeList");

	Check(ComesBefore(camera, "Global_VDB_Ptr->VDB_Mat = dptr_s->ObMat;", "if (HudsonMarineIsOn)"), "the camera takes the player's place first, as it always has");
	Check(ComesBefore(camera, "Hudson_PointTheCamera(&Global_VDB_Ptr->VDB_World, &Global_VDB_Ptr->VDB_Mat);", "MatrixMultiply(&Global_VDB_Ptr->VDB_Mat"), "and only a run with a marine moves it, before anything else reads it");

	std::string const game = ReadSourceFile("avpx/game/main/game.cpp");

	// a lane probe (lanes=yes, hudson_lanes.h) keeps them still as well (2026-11-19, Frost)
	std::string const stoppedInARun = Between(game, "if ((!HudsonMarineIsOn && !HudsonLanesAreOn && !HudsonWalkKeepsStill) || HudsonWorldIsLive)", "\n\t}\n");

	Check(Has(stoppedInARun, "DoHive();") && Has(stoppedInARun, "DoSquad();"), "only a run with a marine, a lane probe, or a walk asked to keep them still, stops the hive and the squad");

	std::string const behaviours = Between(ReadSourceFile("avpx/game/level-objects/bh_types.cpp"), "void ExecuteBehaviour(STRATEGYBLOCK* sbptr)", "switch(sbptr->I_SBtype)");

	Check(Has(behaviours, "if ((HudsonMarineIsOn || HudsonLanesAreOn || HudsonWalkKeepsStill) && Hudson_KeepsStill(sbptr))"), "and only such a run keeps anyone still");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "\tif (HudsonLanes_IsTheAlien(block))\n\t{\n\t\treturn false;\n\t}\n") || Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "\tif (HudsonLanes_IsTheAlien(block))\r\n\t{\r\n\t\treturn false;\r\n\t}\r\n"), "and a lane probe's own alien is the one thing it lets move");

	std::string const keepsStill = Between(hudson, "bool Hudson_KeepsStill(STRATEGYBLOCK *block)", "void Hudson_EndOfFrame()");

	Check(Has(keepsStill, "case I_BehaviourAlien:") && Has(keepsStill, "case I_BehaviourPredator:") && Has(keepsStill, "case I_BehaviourGenerator:") && Has(keepsStill, "default:\n\t\t\treturn false;"), "it's the people and what makes them, and nothing else");
	Check(Has(keepsStill, "NAME_ISEQUAL(block->SBname, marineName)"), "and not the marine himself");

	std::string const marineCode = ReadSourceFile("avpx/game/creatures/bh_marine.cpp");

	Check(Has(Between(hudson, "if (plan.combatAlien)\n\t\t{\n\t\t\tHudsonWorldIsLive = true;", "\n\t\t}\n"), "ForceLoad_Alien = TRUE;"), "only a run that asked for a fight has the world running, and it loads the alien it needs");
	Check(Has(keepsStill, "if (HudsonWorldIsLive)\n\t{\n\t\treturn false;"), "and then nobody's kept still");
	Check(Has(Between(hudson, "static void MakeTheMarine(LONG frame)", "VECTORCH place"), "EndTheLevel(\"combat= is refused in a network game\", kHudsonExitBadArguments);\n\t\treturn;"), "a network game refuses a fight, before anything is made");
	Check(Has(hudson, "part->current_damage.SB_H_flags.Indestructable = 1;") && Has(Between(hudson, "static void WatchTheFight(STRATEGYBLOCK *marine, LONG frame)", "framesInThisStage++"), "MakeEveryPartUnbreakable(status->HModelController.section_data);"), "he lasts, part by part, because the flag on his whole body doesn't stop a blow to a part");
	Check(Has(hudson, "block->DynPtr->DynamicsType = DYN_TYPE_NO_COLLISIONS;") && Has(ReadSourceFile("avpx/engine/world/los.cpp"), "if(sbPtr->DynPtr->DynamicsType == DYN_TYPE_NO_COLLISIONS)"), "and the player can't stand in the way of a look or a shot: the game's look along a line counts him unless he has no collisions");
	Check(Has(Between(hudson, "static const char *HowTheFightRanOut()", "static void WatchTheMarine"), "he never took the alien as a target"), "a marine who never targets it is said in as many words, because that's the finding");
	Check(Has(Between(hudson, "static void WatchTheFight(STRATEGYBLOCK *marine, LONG frame)", "static const char *HowTheFightRanOut()"), "if (!hurtThisFrame)\n\t\t{\n\t\t\tInterlockedIncrement(&timesItWasHurt);"), "the blow that kills it counts, when it's no longer an alien to be seen being hurt");

	// SOURCE: what a watched fight does in the game. These only show the lines are there; a run shows what they do.
	{
		std::string const watchCode = ReadSourceFile("avpx/testing/hudson/hudson.cpp");
		std::string const marineCode = ReadSourceFile("avpx/game/creatures/bh_marine.cpp");

		Check(Has(marineCode, "if (HudsonMarineIsOn && (!HudsonWorldIsLive || HudsonMarineHoldsFire)) {"), "SOURCE: a marine holding his fire takes nothing as a target");
		Check(Has(Between(marineCode, "void WarnMarineOfAttack(STRATEGYBLOCK *marine,STRATEGYBLOCK *attacker) {", "/* Test? */"), "if (HudsonMarineIsOn && HudsonMarineHoldsFire) {\n\t\treturn;"), "SOURCE: not even an alien charging him, which would make it his target without the filter");
		Check(Has(watchCode, "HudsonMarineHoldsFire = plan.holdFire;"), "SOURCE: and holdfire= is what tells him to");
		Check(Has(Between(watchCode, "static void MakeTheAlien(STRATEGYBLOCK *marine, LONG frame)", "\n}\n"), "spot.vy = plan.alienAtY - kAlienStartsAboveTheFloor;"), "SOURCE: alienat= makes the alien just above the place");
		Check(Has(Between(watchCode, "static void MakeTheAlien(STRATEGYBLOCK *marine, LONG frame)", "\n}\n"), "alienat= isn't in any of this level's rooms"), "SOURCE: and refuses a place in no room");
		Check(Has(watchCode, "standat= isn't in any of this level's rooms"), "SOURCE: so does standat=");
		Check(ComesBefore(Between(watchCode, "static void WatchTheFight(STRATEGYBLOCK *marine, LONG frame)", "static const char *HowTheFightRanOut()"), "if (plan.watchAlien)\n\t{\n\t\tif (!WatchTheAlien(marine, alien, frame)", "kMillisecondsBeforeAFightHasStalled"), "SOURCE: a watched fight is never taken away as stalled");
		Check(Has(watchCode, "bool const besideTheAlien = plan.watchAlien && !fromHisEyes && PutTheCameraBesideTheAlien(marine, place, turn);"), "SOURCE: the camera goes beside a watched alien");
		Check(Has(watchCode, "bool const fromHisEyes = plan.watchAlien && plan.watchFromEyes;"), "SOURCE: unless watchfrom=eyes keeps it at his eyes");
		Check(Has(watchCode, "if (fromHisEyes)\n\t{\n\t\tLookFromHisEyesAtTheAlien(marine, place, turn);"), "SOURCE: and turns them to the alien");
		Check(Has(watchCode, "if (plan.combatAlien && !besideTheAlien && !fromHisEyes)"), "SOURCE: and doesn't move it behind him");
		Check(Has(Between(watchCode, "static void LookFromHisEyesAtTheAlien(const STRATEGYBLOCK *marine, VECTORCH *place, MATRIXCH *turn)", "\n}\n"), "int const eyeHeight = CollisionExtents[CE_MARINE].StandingTop + 200;"), "SOURCE: looking from where the game will put his eyes, not his feet");
		Check(Has(Between(watchCode, "static void LookFromHisEyesAtTheAlien(const STRATEGYBLOCK *marine, VECTORCH *place, MATRIXCH *turn)", "\n}\n"), "MakeMatrixFromDirection(&look, turn);"), "SOURCE: and the look is what turns the camera");
		Check(Has(Between(watchCode, "static void LookFromHisEyesAtTheAlien(const STRATEGYBLOCK *marine, VECTORCH *place, MATRIXCH *turn)", "\n}\n"), "if (distance > 0 && ModuleFromPosition(&inFrontOfHim, marine->containingModule))\n\t\t{\n\t\t\t*place = inFrontOfHim;"), "SOURCE: from a little in front of them, so that his own helmet and gun aren't in the way, but only inside a room");
		Check(Has(Between(watchCode, "static void LookFromHisEyesAtTheAlien(const STRATEGYBLOCK *marine, VECTORCH *place, MATRIXCH *turn)", "\n}\n"), "LOS_Lambda - kCameraOffAWall < distance"), "SOURCE: and short of a wall");
		Check(Has(Between(watchCode, "static void LookFromHisEyesAtTheAlien(const STRATEGYBLOCK *marine, VECTORCH *place, MATRIXCH *turn)", "\n}\n"), "int distance = Approximate3dMagnitude(&ahead) / 2;"), "SOURCE: and never past half the way to the alien");
		Check(Has(watchCode, "%d mm above what's below it, animation %s %d, crouched %d, %d mm from him, his feet at y %d"), "SOURCE: each second says how high the alien is, what it's playing and where his feet are");
		Check(Has(watchCode, "HeightAboveWhatsBelow(alien), AlienAnimationWord(status->HModelController.Sequence_Type), status->HModelController.Sub_Sequence, status->IAmCrouched,"), "SOURCE: from the alien's own animation and crouch");
		Check(Has(Between(watchCode, "static int HeightAboveWhatsBelow(const STRATEGYBLOCK *alien)", "\n}\n"), "VECTORCH down = { 0, ONE_FIXED, 0 };"), "SOURCE: the height is measured straight down, where y gets bigger");
		Check(Has(watchCode, "if (plan.pictures)\n\t\t{\n\t\t\tchar what[32] = { 0 };"), "SOURCE: record=pictures takes a picture each second of a watch");
		Check(Has(watchCode, "_snprintf(what, sizeof(what) - 1, \"watch-second-%03d\", seconds);\n\t\t\tAskForAFightPicture(what);"), "SOURCE: named by its second");
		Check(ComesBefore(watchCode, "hudson: a run starts: level %s", "hudson: the shoulder lamp is off in this run, as it is unless a run asks"), "SOURCE: every run's log says whether the lamp is on, as it starts");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($WatchFrom) { $arguments += \" watchfrom=$WatchFrom\" }"), "SOURCE: the script can ask for watchfrom=");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($MapStartsAny) { $arguments += \" mapstarts=any\" }"), "SOURCE: the script can ask for mapstarts=any (its switch -MapStartsAny, with -CustomMap)");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "-notmatch '^-render[a-z]+(=(-?\\d+(\\.\\d+)?(,-?\\d+(\\.\\d+)?)*|[a-z]+(,[a-z]+)*))?"), "SOURCE: a render switch's numbers may be negative and may have a decimal point, as -rendersnowprobe=-222,31505 and -rendercardroughness=0.013 need");
		Check(Has(watchCode, "ShoulderLamp_SetSpotSize(plan.lampSizeHundredths / 100.0);"), "SOURCE: lampsize= sets the lamp's spot");
		Check(Has(watchCode, "int const lampSize = (int)(ShoulderLamp_SpotSize() * 100.0 + 0.5);"), "SOURCE: and the result says the size the lamp really had, in hundredths, the same in any language");
		Check(Has(watchCode, "\tDieIfItIsTime();\n\tFollowTheNamedThing();"), "SOURCE: follow= is looked at every frame");
		Check(Has(Between(watchCode, "static void FollowTheNamedThing()", "\n}\n"), "if (lastSaid != 0 && now - lastSaid < 1000)"), "SOURCE: and said once a second");
		// save= (Frost 2026-11-23): looked at every frame; the save asked for as the console's QUICKSAVE asks, carried out by the game's own frame,
		// and then the slot's file looked at, its first block checked as the game's own loader checks it (menus.cpp, the save slots' scan); the script
		// asks for it and keeps the save file with the run
		std::string const saveCode = Between(watchCode, "static void SaveIfItIsTime()", "\n}\n");
		// the slot's file is looked at in SaveSlotFileSaid, which save= and saveafterload= share (moved out of SaveIfItIsTime 2026-12-22, unchanged)
		std::string const slotFileCode = Between(watchCode, "static const char *SaveSlotFileSaid(int slot, char *fileName, size_t fileNameSize)", "\n}\n");
		Check(Has(saveCode, "saveSaid = SaveSlotFileSaid(0, saveFileName, sizeof(saveFileName));"), "SOURCE: save='s file is the first slot's, looked at by SaveSlotFileSaid");
		Check(Has(watchCode, "\tSayWhereHeIsAgainIfItIsTime();\n\tSaveIfItIsTime();"), "SOURCE: save= is looked at every frame");
		Check(Has(saveCode, "QuickSave();"), "SOURCE: and the game is asked to save as the console's QUICKSAVE asks");
		Check(Has(saveCode, "if (SaveGameRequest != SAVELOAD_REQUEST_NONE)"), "SOURCE: and the answer is read only once the game has carried the request out");
		Check(Has(slotFileCode, "std::string(path) + \".new\""), "SOURCE: and a save is written only when no <file>.new is left beside it (save_file_write.h makes that first)");
		Check(Has(watchCode, "fprintf(file, \"save=%s save_file=%s\\n\", saveSaid, saveFileName[0] ? saveFileName : \"none\");"), "SOURCE: the result says what came of it");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($SaveAt -gt 0) { $arguments += \" save=$SaveAt\" }"), "SOURCE: the script can ask for save=");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "Copy-Item -LiteralPath $save.FullName -Destination $kept"), "SOURCE: and keeps the save file with the run");
		// Drake's SHOULD 2 and nit on f3b96f12: "written" means a file of the game's own shape (its first block as SaveLevelHeader makes it), with no
		// clock compared (the run's clear empties User_Profiles first, so a save there is this run's); SHOULD 1: a run that ends before save='s time
		// says not-yet, never not-asked
		Check(Has(slotFileCode, "((block.header.size == sizeof(block) && strncmp(block.AvP_Save_String, \"AVPSAVE0\", 8) == 0) ||") &&
			Has(slotFileCode, "(block.header.size == (int)sizeof(LEVEL_SAVE_BLOCK_CUSTOM) && strncmp(block.AvP_Save_String, \"AVPSAVE1\", 8) == 0));"),
			"SOURCE: a save is written only when its first block is the game's own, a stock level's or a custom map's (AvP #419), checked as the loader checks it");
		Check(!Has(slotFileCode, "CompareFileTime"), "SOURCE: and no clock is compared");
		// The result names the save by its last part only, never the player's folders (their Windows user name): the game's path is written with '/', and
		// the first version looked only for '\\', so the whole path went into hudson-result.txt (found 2026-12-01 re-proving #296)
		Check(Has(slotFileCode, "if (*letter == '\\\\' || *letter == '/')\n\t\t{\n\t\t\tlastPart = letter + 1;"), "SOURCE: the save's name in the result is what comes after the last \\ or /");
		Check(Has(watchCode, "static const char *saveSaid = \"not-yet\";") && !Has(watchCode, "not-asked"), "SOURCE: a run that ends before save='s time says not-yet");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "not-yet"), "SOURCE: and -SaveAt's help lists it");
		// loadatstart= (added 2026-12-29): the load of the first slot is asked at the run's first call, with no seconds to wait, by the same stages and the same load= answer as loadat=
		{
			std::string const hudson = ReadSourceFile("avpx/testing/hudson/hudson.cpp");
			std::string::size_type const from = hudson.find("static void LoadIfItIsTime()");
			std::string::size_type const to = from == std::string::npos ? std::string::npos : hudson.find("\n}", from);
			std::string const loadCode = to == std::string::npos ? std::string() : hudson.substr(from, to - from);

			Check(!loadCode.empty() && Has(loadCode, "if ((plan.loadAtSeconds == 0 && !plan.loadAtStart) || stage == 2)"), "SOURCE: LoadIfItIsTime works for loadatstart= as for loadat=");
			Check(Has(loadCode, "if (!plan.loadAtStart && now - started < (DWORD)plan.loadAtSeconds * 1000)"), "SOURCE: and waits for no seconds when it is loadatstart=");
			Check(Has(loadCode, "(loadatstart=)"), "SOURCE: and its log line says which word asked");
			Check(Has(hudson, "if (plan.loadAtSeconds != 0 || plan.loadAtStart)\n\t\t{\n\t\t\tfprintf(file, \"load=%s\\n\", loadSaid);"), "SOURCE: the result says load= for loadatstart= too");
			std::string const script = ReadSourceFile("tools/hudson/run-hudson.ps1");
			std::string::size_type const clear = script.find("$refusal = Clear-HudsonRunFolder $folder");
			std::string::size_type const copy = script.find("Copy-Item -LiteralPath $LoadSaveFile");
			std::string::size_type const start = script.find("$arguments += \" loadatstart=yes\"");

			Check(Has(script, "[string]$LoadSaveFile = ''"), "SOURCE: run-hudson.ps1 takes -LoadSaveFile");
			Check(clear != std::string::npos && copy != std::string::npos && clear < copy, "SOURCE: and copies the save in AFTER the run folder is cleared");
			Check(start != std::string::npos && Has(script, "if ($LoadSaveFile) { $arguments += \" loadatstart=yes\" }"), "SOURCE: and puts the word on the command line only through -LoadSaveFile");
			Check(Has(script, "-LoadSaveFile takes a plain file") && Has(script, "-LoadSaveFile can't go with"), "SOURCE: and refuses a link, a folder, a wrong name, and the other save and load words");
		}
		// saveafterload= (added 2026-12-22): looked at every frame after loadat=; a second save into the SECOND slot, its own file, never over save='s; only after a
		// load that ended well; its file looked at as save='s is; the result says what came of it; the script asks for it and keeps its file with the run
		std::string const afterCode = Between(watchCode, "static void SaveAfterLoadIfItIsTime()", "\n}\n");
		Check(Has(watchCode, "\tLoadIfItIsTime();\n\tSaveAfterLoadIfItIsTime();"), "SOURCE: saveafterload= is looked at every frame, after loadat=");
		Check(Has(afterCode, "SaveGameRequest = 1;") && !Has(afterCode, "QuickSave();"), "SOURCE: and saves into the second slot, never the first (save='s file)");
		Check(Has(afterCode, "if (strcmp(loadSaid, \"loaded\") != 0)"), "SOURCE: and only after a load that ended well");
		Check(Has(afterCode, "saveAfterLoadSaid = SaveSlotFileSaid(1, saveAfterLoadFileName, sizeof(saveAfterLoadFileName));"), "SOURCE: and its file is looked at as save='s is");
		Check(Has(watchCode, "fprintf(file, \"saveafterload=%s saveafterload_file=%s\\n\", saveAfterLoadSaid, saveAfterLoadFileName[0] ? saveAfterLoadFileName : \"none\");"),
			"SOURCE: the result says what came of it, and its file");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($SaveAfterLoad -gt 0) { $arguments += \" saveafterload=$SaveAfterLoad\" }"), "SOURCE: the script can ask for saveafterload=");
		Check(Has(Between(watchCode, "static void FollowTheNamedThing()", "\n}\n"), "STRATEGYBLOCK const *const thing = HudsonStrategies_Find(plan.follow);"), "SOURCE: and found afresh each time, because a restart makes it again");
		Check(Has(Between(watchCode, "static void FollowTheNamedThing()", "\n}\n"), "\n\tSTRATEGYBLOCK const *const thing = HudsonStrategies_Find(plan.follow);"), "SOURCE: and found afresh each time, never kept from the first");
		Check(Has(watchCode, "if (HudsonRunIsOn && (plan.walkSaid || plan.lookSunSeconds > 0) && !levelHasEnded)\n\t{\n\t\tWalkHim((PLAYER_STATUS *)playerStatus);"), "SOURCE: a walk, or a look at the sun, is the player's own input");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "\t\tstatus->Mvt_InputRequests.Flags.Rqst_Forward = 1;\n\t\tstatus->Mvt_MotionIncrement = ONE_FIXED;"), "SOURCE: facing walkto=, with the forward key, as a person walks: the request and the motion it sets");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "Hudson_FaceThePlace(status, to);"), "SOURCE: and he turns to walkto= every frame");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "bool const there = away <= kWalkCloseEnough;"), "SOURCE: until he's close to it");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "if (walkStage == kWalkDone || walkMayStartAt == 0 || now < walkMayStartAt"), "SOURCE: only once it may start");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "me->SBDamageBlock.Health <= 0 || !status->IsAlive)"), "SOURCE: and he's alive, which a co-op restart makes him later than single player does");
		Check(Has(Between(watchCode, "bool Hudson_PressesAKeyAfterHeDied()", "\n}\n"), "if (pressedThisTime || now - sawHimOutAt < 3000)"), "SOURCE: one key press each time he goes out");
		Check(Has(Between(watchCode, "bool Hudson_PressesAKeyAfterHeDied()", "\n}\n"), "if (lastAsked == 0 || now - lastAsked > 1000)\n\t{\n\t\tsawHimOutAt = now;\n\t\tpressedThisTime = false;"), "SOURCE: and a gap in the asking is a new time out");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "if (walkMayStartAt == 0 && plan.dieAtSeconds == 0)"), "SOURCE: which is soon after the start without dieat=");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "(DWORD)HudsonPlan_WalkStartsAfterMs(&plan)"), "SOURCE: and the walk's wait is the plan's own, 3 seconds or walkwait=");
		Check(!Has(watchCode, "kWalkWaitAfterAStart") && Has(watchCode, "static const DWORD kWalkLongest = (DWORD)kHudsonWalkLongestMs;"), "SOURCE: the 3 seconds are the plan's number and the longest walk is the plan's too, not a second copy");
		Check(Has(watchCode, "if (plan.walkSaid && plan.dieAtSeconds != 0)\n\t{\n\t\twalkMayStartAt = Platform_TickCount() + 3000;"), "SOURCE: and after the restart with it");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "_snprintf(walkPictureName, sizeof(walkPictureName) - 1, sunLook ? \"middle\" : \"2s\");"), "SOURCE: a picture 2 seconds after he gets there, or at the middle of a look at the sun");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "_snprintf(walkPictureName, sizeof(walkPictureName) - 1, sunLook ? \"low\" : \"5s\");"), "SOURCE: and 5, or with the sun low");
		Check(Has(watchCode, "else if ((plan.walkSaid || plan.lookSunSeconds > 0) && walkPictureName[0])\n\t{\n\t\t_snprintf(name, sizeof(name) - 1, \"walk-%s.png\", walkPictureName);"), "SOURCE: named for the walk or the look at the sun, and only theirs");
		Check(Has(Between(watchCode, "static void WalkHim(PLAYER_STATUS *status)", "\n}\n"), "EndTheLevel(\"the walk is done, and he has looked\", kHudsonExitFinished);"), "SOURCE: and then the run ends");
		Check(Has(watchCode, "if (!plan.walkSaid)\n\t\t\t{\n\t\t\t\tendAfterLookingAt"), "SOURCE: meets= doesn't end a walk's run before the walk");
		Check(Has(Between(watchCode, "static void SayWhereHeIsAgainIfItIsTime()", "\n}\n"), "if (plan.meetsAgainSeconds == 0 || saidAlready)"), "SOURCE: meetsagain= reads him again once, only when asked");
		Check(Has(Between(watchCode, "static void SayWhereHeIsAgainIfItIsTime()", "\n}\n"), "if (now - started >= (DWORD)plan.meetsAgainSeconds * 1000)"), "SOURCE: that many seconds after the first frame's reading");
		Check(Has(Between(watchCode, "static void SayWhereHeIsAgainIfItIsTime()", "\n}\n"), "\"meets-again: he's at %d %d %d\""), "SOURCE: and says where he is, as the first reading does");
		Check(Has(watchCode, "\tReachTheEndIfItIsTime();\n\tSayWhereHeIsAgainIfItIsTime();\n"), "SOURCE: each frame");
		Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_strategies.cpp"), "\t\tcase I_BehaviourFaceHugger:\n\t\t{\n\t\t\tstatic const char *const states[] = { \"approaching\", \"attacking\", \"waiting\", \"avoiding\", \"dying\", \"floating\", \"jumping\", \"about to jump\" };"), "SOURCE: a facehugger's state is said in words");
		Check(Has(ReadSourceFile("avpx/game/creatures/bh_facehugger.h"), "\tFHNS_Approach,\n\tFHNS_Attack,\n\tFHNS_Wait,\n\tFHNS_Avoidance,\n\tFHNS_Dying,\n\tFHNS_Floating,\n\tFHNS_Jumping,\n\tFHNS_AboutToJump,"), "SOURCE: in the order the game has them");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($LampSize) { $arguments += \" lampsize=$LampSize\" }"), "SOURCE: the script can ask for lampsize=");
		Check(Has(watchCode, "if (plan.watchTogether > 1)\n\t{\n\t\ttogetherFirst = spot;\n\t\ttogetherFirstAt = Platform_TickCount();"), "SOURCE: together= makes the others round the first, from when it was made");
		Check(Has(Between(watchCode, "static void MakeTheOtherAliens(LONG frame)\n{", "\n}\n"), "if (!ModuleFromPosition(&spot, (MODULE *)0))"), "SOURCE: only where there's a room");
		Check(Has(Between(watchCode, "static void MakeTheOtherAliens(LONG frame)\n{", "\n}\n"), "while (togetherTried < plan.watchTogether - 1 && togetherTried < kHudsonMostTogether - 1 && now - togetherFirstAt >= (DWORD)(togetherTried + 1) * (DWORD)plan.watchEveryMs)"), "SOURCE: never more than there are names for, and each only once its turn has come");
		Check(Has(watchCode, "if (plan.alienAtPlaces > 1)\n\t\t{\n\t\t\tspot.vx = plan.alienAtMore[i][0];\n\t\t\tspot.vy = plan.alienAtMore[i][1] - kAlienStartsAboveTheFloor;"), "SOURCE: the others go at alienat='s places when it names them, just above, as the first does");
		Check(Has(watchCode, "\tif (plan.watchTogether > 1)\n\t{\n\t\tMakeTheOtherAliens(frame);\n\t}\n\n\tint const seconds"), "SOURCE: and the watch asks each frame whose turn it is");
		Check(Has(Between(watchCode, "static void MakeTheAlien(STRATEGYBLOCK *marine, LONG frame)", "\n}\n"), "togetherSaidHowMany = false;\n\t\tMakeTheOtherAliens(frame);"), "SOURCE: together= makes the others as soon as the first alien is made");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Every) { $arguments += \" every=$Every\" }"), "SOURCE: the script can ask for every=");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($AlienWaysAim -ge 0) { $alienWaysSwitch += \" -alienwaysaim=$AlienWaysAim\" }"), "SOURCE: and the game's -alienwaysaim=");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($AlienWaysAim -ge 0 -and (-not $AlienWays -or $AlienWaysAim -gt 10000))"), "SOURCE: only from 0 to 10000, and only with -AlienWays");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($AlienWaysWatch -ge 0) { $alienWaysSwitch += \" -alienwayswatch=$AlienWaysWatch\" }"), "SOURCE: and the game's -alienwayswatch=");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($AlienWaysWatch -ge 0 -and (-not $AlienWays -or $AlienWaysWatch -gt 63))"), "SOURCE: only from 0 to 63, and only with -AlienWays");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($AlienWaysSwitches) { $alienWaysSwitch += \" $AlienWaysSwitches\" }"), "SOURCE: and other -alienways switches");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "$AlienWaysSwitches -notmatch '^-alienways[a-z]+(=\\d+)?( -alienways[a-z]+(=\\d+)?)*$'"), "SOURCE: only -alienways switches, letters and an optional number, nothing else on the command line");
		Check(Has(watchCode, "		WatchTheOtherAliens(marine, seconds);"), "SOURCE: and follows each of them once a second");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Together -gt 0) { $arguments += \" together=$Together\" }"), "SOURCE: the script can ask for together=");
		Check(Has(ReadSourceFile("avpx/engine/network/pldnet.cpp"), "if (DebouncedGotAnyKey || timeIsUp || Hudson_PressesAKeyAfterHeDied())"), "SOURCE: a host who is out alone starts the level again after dieat=, as single player does");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Follow) { $arguments += \" follow=$Follow\" }"), "SOURCE: and follow=");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($WalkFrom) { $arguments += \" walkfrom=$($WalkFrom -replace 'm', '-')\" }"), "SOURCE: and a walk");
		// Added 2026-11-10 by Melanikus (Third) for the AvP port: the presses reach a run through both scripts, each to Hudson's own words and
		// ranges, so a bad one stops at the script with its reason rather than at the game
		std::string const runHudson = ReadSourceFile("tools/hudson/run-hudson.ps1");
		std::string const runPair = ReadSourceFile("tools/hudson/run-net-pair.ps1");
		Check(Has(runHudson, "if ($Access) { $arguments += \" access=$Access\" }"), "SOURCE: the script can ask for access=");
		Check(Has(runHudson, "if ($Access -and $Access -cnotmatch '\\A(request|check)\\z')"), "SOURCE: only request or check, in small letters as Hudson takes them");
		Check(Has(runHudson, "if ($Access -and $Net) {"), "SOURCE: and only in a run with no -Net, as Hudson says");
		Check(Has(runHudson, "if ($AccessWait -ne 0) { $arguments += \" accesswait=$AccessWait\" }"), "SOURCE: and accesswait=");
		Check(Has(runHudson, "if ($AccessWait -ne 0 -and ($AccessWait -lt 61 -or $AccessWait -gt 3600))"), "SOURCE: only from 61 to 3600 seconds, Hudson's range");
		Check(Has(runHudson, "if ($Answer) { $arguments += \" answer=$Answer\" }"), "SOURCE: and answer=");
		Check(Has(runHudson, "if ($Answer -and $Answer -cnotmatch '\\A(letin|no)\\z')"), "SOURCE: only letin or no");
		Check(Has(runHudson, "if ($AnswerAfter -ne 0) { $arguments += \" answerafter=$AnswerAfter\" }"), "SOURCE: and answerafter=");
		Check(Has(runHudson, "if ($AnswerAfter -ne 0 -and ($AnswerAfter -lt 1 -or $AnswerAfter -gt 15))"), "SOURCE: only from 1 to 15 seconds, Hudson's range");
		Check(Has(runHudson, "if ($FindGames) { $arguments += \" findgames=yes\" }"), "SOURCE: and findgames=");
		Check(Has(runHudson, "$relaySwitch = if (-not $Relay -or -not $Net) { '' }"), "SOURCE: an -Access run gets the list's lines, and neither -relayhost nor -relayjoin");
		Check(Has(runPair, "if ($word -eq 'host' -and $HostAnswer) { $words += @('-Answer', $HostAnswer) }"), "SOURCE: the pair's host gets its answer");
		Check(Has(runPair, "if ($HostAnswer -and $HostAnswer -cnotmatch '\\A(letin|no)\\z')"), "SOURCE: only letin or no");
		Check(Has(runPair, "if ($word -eq 'join' -and $JoinFindGames) { $words += '-FindGames' }"), "SOURCE: and the pair's joiner Find Games");
		// Added 2026-11-10 by Melanikus (Third): a host that answers gets -askjoiners, never -relayhost, which lets every joiner in without
		// asking (relay_auto.cpp), so the page -Answer presses, and its check code, would never show (the nyc3 pair of 2026-11-10)
		Check(Has(runHudson, "elseif ($Net -eq 'host' -and $Answer) { ' -askjoiners' } elseif ($Net -eq 'host') { ' -relayhost' }"),
			"SOURCE: a host with -Answer hosts with -askjoiners, so it's asked about each joiner and the answer can be pressed");
		Check(Has(ReadSourceFile("avpx/engine/network/relay_auto.cpp"), "if (mode == kRelayAutoHost && RelayAuto_AsksJoiners(commandLine, developer))") &&
			Has(ReadSourceFile("avpx/engine/network/relay_auto.cpp"), "else if (mode == kRelayAutoHost)\n\t{\n\t\tLogString(\"relay auto: -dev -relayhost: this copy hosts by itself through the relay, and lets every joiner in without asking\");\n\t\tNet_LetEveryJoinerIn(true);"),
			"SOURCE: and that's because -relayhost alone lets every joiner in, and -askjoiners doesn't");
		// coop=yes's game is numbered on the co-op list, as the host's own menu numbers it (coop_menu.cpp), never the deathmatch list's,
		// where a campaign level has no place: the showcase of 2026-11-10 hosted derelict as level 0, and the games page named it
		// "Stranded". Added 2026-11-10 by Melanikus (Third) for the AvP port, from Secondary's trace.
		std::string const hosting = Between(ReadSourceFile("avpx/game/menus/menus.cpp"), "static void StartNetworkGameForHudsonRun(void)", "netGameData.levelNumber = level;");
		Check(ComesBefore(hosting, "netGameData.gameType = NGT_Coop;", "int const coopPlace = LevelList_PlaceOf(MAX_NO_OF_COOPERATIVE_EPISODES, netGameData.coopCampaign, netGameData.coopCampaignLevel);") &&
			Has(hosting, "if (coopPlace >= 0)\n\t\t{\n\t\t\tlevel = coopPlace;"),
			"SOURCE: a Hudson host's co-op game is numbered by its campaign level's place on the co-op list, as a player's host menu numbers it");
		Check(Has(ReadSourceFile("avpx/game/menus/coop_menu.cpp"), "netGameData.levelNumber = LevelList_PlaceOf(MAX_NO_OF_COOPERATIVE_EPISODES, netGameData.coopCampaign, netGameData.coopCampaignLevel);"),
			"SOURCE: and that's the number the player's own co-op host menu gives");
		// #203: the smoke test's spot beside the other player, and the pair's DirectX error lines. Added 2026-11-10 by Melanikus (Third)
		std::string const goOver = Between(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "static void Hudson_SmokeGoOver(STRATEGYBLOCK *me, STRATEGYBLOCK *other)", "\n}\n");
		Check(Has(goOver, "static const int kSides[8][2]") && Has(goOver, "static const int kDistances[2] = { 3000, 5000 };"), "SOURCE: a far joiner tries eight directions beside the host, at 3 m and then 5 m");
		Check(Has(goOver, "VECTORCH down = { 0, ONE_FIXED, 0 };") && Has(goOver, "VECTORCH up = { 0, -ONE_FIXED, 0 };"), "SOURCE: looking down for floor and up for room, y going down");
		Check(Has(goOver, "bool const wayClear = !LOS_ObjectHitPtr || LOS_ObjectHitPtr == other->SBdptr || LOS_Lambda >= howFar;"), "SOURCE: and at the host's middle, the host alone counting as no wall");
		Check(ComesBefore(goOver, "if (!HudsonPlan_SmokeSpotIsGood(floorHit, floorBelow, ceilingHit, ceilingAbove, wayClear))", "MoveThePlayerTo(place);"), "SOURCE: and goes only to a spot the rule passes");
		Check(Has(runPair, "$errors = @(Get-Content -LiteralPath $gameLog | Where-Object { $_ -like '*DirectX Error!*' })") && Has(runPair, "$lines += \"d3d_errors_$game=$($errors.Count)\"")
			&& Has(runPair, "$lines += \"d3d_first_$game=$($errors[0].Trim())\""), "SOURCE: the pair counts each game's DirectX error lines in pair.txt, with the first word for word");
		Check(ComesBefore(runPair, "if ($smokeFailed) { exit 111 }", "if ($directXErrors -gt 0) { exit 112 }"), "SOURCE: and any of them fails the pair, 112, after the smoke test's 111");
		// film=menus and pagehold= reach a run through both scripts (the owner's showcase, 2026-11-10)
		Check(Has(runHudson, "if ($FilmMenus) { $arguments += \" film=menus\" }") && Has(runHudson, "if ($PageHold -ne 0) { $arguments += \" pagehold=$PageHold\" }"),
			"SOURCE: the script can ask for film=menus and pagehold=");
		Check(Has(runHudson, "if ($FilmMenus -and -not $WhileInUse) {") && Has(runHudson, "if ($FilmMenus -and ($NoFilm -or $Record -eq 'numbers')) {") &&
			Has(runHudson, "if ($PageHold -ne 0 -and -not $FilmMenus) {") && Has(runHudson, "if ($PageHold -ne 0 -and ($PageHold -lt 1 -or $PageHold -gt 10)) {"),
			"SOURCE: only in a run with a film, and pagehold= only with it, from 1 to 10, as Hudson says");
		Check(Has(runPair, "if ($FilmMenus) { $words += '-FilmMenus' }") && Has(runPair, "if ($PageHold -ne 0) { $words += @('-PageHold', \"$PageHold\") }"),
			"SOURCE: and the pair gives both games the same");
		Check(Has(watchCode, "place->vy -= CollisionExtents[CE_MARINE].StandingTop + 200;"), "SOURCE: and allows for the eye height the game adds afterwards");
		Check(Has(watchCode, "if (plan.watchAlien && watchFirstBlowAt == 0 && marineStage == kMarineFighting && theWatchedAliensOwn)"), "SOURCE: its first blow on him is noted, its own alien's");
		Check(Has(watchCode, "if (watchFirstBlowAt != 0 && now - watchFirstBlowAt >= kMillisecondsAfterTheKill)"), "SOURCE: and ends the run a few seconds later");
	}
	Check(Has(Between(hudson, "static void WatchTheFight(STRATEGYBLOCK *marine, LONG frame)", "static const char *HowTheFightRanOut()"), "if (aliensMade < plan.combatAliens)"), "the next alien comes until there have been as many as were asked for");
	Check(Has(Between(hudson, "static void WatchTheFight(STRATEGYBLOCK *marine, LONG frame)", "static const char *HowTheFightRanOut()"), "status->Courage = ONE_FIXED << 1;"), "he keeps his courage, because someone who can't die would otherwise only ever try to run");
	Check(Has(Between(hudson, "static void WatchTheFight(STRATEGYBLOCK *marine, LONG frame)", "static const char *HowTheFightRanOut()"), "if (Platform_TickCount() - alienLastHurtAt >= kMillisecondsBeforeAFightHasStalled)"), "a fight where the alien isn't being hurt moves on, so a run can't hang on it");
	Check(ComesBefore(Between(hudson, "if (Platform_TickCount() - alienLastHurtAt >= kMillisecondsBeforeAFightHasStalled)", "static const char *HowTheFightRanOut()"), "status->Target = NULL;", "DestroyAnyStrategyBlock(alien);"), "and nothing is left pointing at the alien it takes away");
	Check(Has(hudson, "killed=%ld/%d stalled=%ld enemy=%s"), "and the result line counts those, so it can't be mistaken for a win");
	Check(Has(Between(marineCode, "void MarineIsDamaged(STRATEGYBLOCK *sbPtr", "LOCALASSERT(sbPtr);"), "if (HudsonWorldIsLive) {\n\t\tHudson_HeWasHit(sbPtr, damage->Id);"), "a blow on a marine is told to a run with a fight, and only to that");
	Check(Has(Between(hudson, "void Hudson_HeWasHit(STRATEGYBLOCK *block, int kind)", "static const char *HowTheFightRanOut()"), "NAME_ISEQUAL(block->SBname, marineName)"), "and only a blow on him counts, not on a marine the level placed");
	Check(Has(hudson, "CreateMarineBot(&place, MNPCW_PulseRifle + 1);"), "he's sure to have a rifle: CreateMarineBot counts from 1, and 0 means a random weapon");
	Check(Has(marineCode, "if ( (weapon<=0)||(weapon>(int)MNPCW_End)) {") && Has(marineCode, "marineStatus->My_Weapon=GetThisNPCMarineWeapon(weapon-1);"), "which is what that plus 1 is for, so if the game's rule ever changes this says so");
	Check(ComesBefore(Between(hudson, "void Hudson_HeWasHit(STRATEGYBLOCK *block, int kind)", "static const char *HowTheFightRanOut()"), "if (kind == AMMO_ALIEN_FRAG)", "InterlockedIncrement(&blowsOnHim)"), "acid is counted apart, before it could count as a blow, because a drop counts every frame it touches him");
	Check(Has(hudson, "blows=%ld acid=%ld killed="), "and the result line says both");
	Check(Has(Between(marineCode, "int Marine_TargetFilter(STRATEGYBLOCK *candidate) {", "switch (candidate->I_SBtype)"), "if (HudsonMarineIsOn && (!HudsonWorldIsLive || HudsonMarineHoldsFire))"), "with nobody fighting back, a marine has nothing to aim at");
	Check(Has(Between(marineCode, "STRATEGYBLOCK *CreateMarineBot(VECTORCH *Position, int weapon)\n{", "void Marine_GuardAndFace"), "return sbPtr;"), "CreateMarineBot gives back who it made");
	Check(!Has(Between(marineCode, "STRATEGYBLOCK *CreateMarineBot(VECTORCH *Position, int weapon)\n{", "void Marine_GuardAndFace"), "return;"), "and every way out of it gives back something");

	std::string const observer = Between(ReadSourceFile("avpx/game/hud/hud.cpp"), "if (Observer)", "return;");

	Check(ComesBefore(observer, "GADGET_Render();", "gunLayer = false;"), "an Observer's world isn't drawn as if it were the gun, and what's drawn before that keeps the flag it always had");

	std::string const started = Between(hudson, "int Hudson_CheckBeforeStarting()", "bool Hudson_RunFolder(");

	Check(Has(started, "if (plan.rooms > 0)") && ComesBefore(started, "if (plan.rooms > 0)", "HudsonMarineIsOn = true;"), "a marine only comes from asking for rooms");
	Check(Has(started, "ForceLoad_Marine = TRUE;"), "and his models get loaded, which a level might not do");
	Check(Has(started, "Observer = 1;"), "and the player steps aside");
	Check(Has(hudson, "rooms_asked=%d rooms_reached=%ld views_done=%ld"), "and the result says how far he got");

	std::string const render = ReadSourceFile("avpx/renderer/shared/d3d_render.cpp");
	std::string const frameEnd = Between(render, "void ThisFramesRenderingHasFinished()", "Tex_CheckMemoryUsage();");

	Check(ComesBefore(frameEnd, "R_EndScene();", "Hudson_TakePictureIfDue();"), "a picture is taken when the frame is finished");
	Check(Has(frameEnd, "if (HudsonRunIsOn)\n\t\t{\n\t\t\tHudson_TakePictureIfDue();"), "and only in a run");

	std::string const picture = Between(hudson, "void Hudson_TakePictureIfDue()", "void Hudson_PointTheCamera");

	std::string const saving = Between(hudson, "static bool SaveTheScreen(std::string const &path)", "void Hudson_SaveThePage(");

	Check(ComesBefore(picture, "if (!pictureIsDue)", "SaveTheScreen(path)"), "only when one is due");
	Check(ComesBefore(picture, "pictureIsDue = false;", "SaveTheScreen(path)"), "and only once");
	Check(Has(saving, "D3DXIFF_PNG"), "as a file that loses nothing");
	Check(Has(picture, "\"room%ld-view%d.png\""), "named for its view, so that two runs can be compared");
	Check(Has(saving, "copy->Release();") && Has(saving, "screen->Release();"), "and nothing is left held");
	Check(Has(hudson, "if (plan.pictures && !pictureTakenThisHold && (plan.holdSeconds > 0 ? HudsonRunClock() - holdStartedAt >= (DWORD)plan.holdSeconds * 500 : framesInThisStage == plan.holdFrames / 2))"), "and only a run that asked for pictures has one due, in the middle of a hold");

	Check(Has(hudson, "pictures=%ld%s lighting=%s shadows=%s static_frames=%ld/%ld"), "the result says how many pictures, what was drawn, and how many frames took the fixed walls");
	Check(Has(hudson, "WordForShadowsDrawn(), staticFramesWithWalls, staticFramesAsked,"), "with the frames that drew them first, then the frames that asked");
	Check(Has(Between(hudson, "void Hudson_EndOfFrame()", "void Hudson_StopIfTheGameWantsToAsk"), "InterlockedExchange(&staticFramesWithWalls, StaticScene_FramesWithWallsThisLevel());"), "read at the end of each frame, by the thread that draws");
	Check(Has(Between(hudson, "void Hudson_EndOfFrame()", "void Hudson_StopIfTheGameWantsToAsk"), "InterlockedExchange(&staticFramesAsked, StaticScene_FramesAskedThisLevel());"), "both of them");
	Check(!Has(Between(hudson, "static void WriteResult(const char *howItEnded, int code)", "static void EndAtOnce("), "StaticScene_"), "and never where the watchdog can be writing");
	Check(Has(Between(hudson, "void Hudson_EndOfFrame()", "void Hudson_StopIfTheGameWantsToAsk"), "InterlockedExchange(&lightingDrawn, LightingReallyDrawn());"), "which is read on the thread that draws");
	Check(!Has(Between(hudson, "static void WriteResult(const char *howItEnded, int code)", "static void EndAtOnce("), "LightingReallyDrawn"), "and never where the watchdog can be writing the result");
	Check(Has(Between(hudson, "void Hudson_EndOfFrame()", "void Hudson_StopIfTheGameWantsToAsk"), "if (done == 1 && !GotTheModeItAskedFor())"), "a run that can't have the mode it asked for ends on its first frame");
	Check(Has(Between(hudson, "static bool GotTheModeItAskedFor()", "void Hudson_TakePictureIfDue()"), "plan.lighting == kHudsonLightingAsItIs ||"), "and one that didn't ask doesn't mind");
	Check(Has(Between(hudson, "void Hudson_EndOfFrame()", "void Hudson_StopIfTheGameWantsToAsk"), "\"hudson: the level's first frame is drawn %.1f s after the run started\", (double)(Platform_TickCount() - startedAt) / 1000.0"),
		"the level's first frame says how long after the run's start it came, so a level's start is measured in all");

	std::string const settingMode = Between(hudson, "void Hudson_SetTheMode()", "static bool GotTheModeItAskedFor()");

	std::string const gameLighting = Between(hudson, "static int GameLighting(int word, int asItIs)", "static void DrawThisCase()");

	Check(Has(gameLighting, "case kHudsonLightingGouraud:\n\t\t\treturn kLightingGouraud;"), "gouraud means Gouraud");
	Check(Has(gameLighting, "case kHudsonLightingPerPixel:\n\t\t\treturn kLightingPerPixel;"), "perpixel means per pixel");
	Check(Has(gameLighting, "case kHudsonLightingNormals:\n\t\t\treturn kLightingNormals;"), "normals means normals");
	Check(Has(gameLighting, "case kHudsonLightingRelief:\n\t\t\treturn kLightingRelief;"), "relief means relief");
	Check(Has(settingMode, "(plan.shadows == kHudsonShadowsAsTheyAre) ? ShadowVolumesOn :"), "and shadows only change if the run asked");
	Check(Has(settingMode, "GameLighting(plan.lighting, LightingNow)") && Has(gameLighting, "default:\n\t\t\treturn asItIs;"), "and the lighting too");
	Check(ComesBefore(settingMode, "plan.lighting == kHudsonLightingAsItIs && plan.shadows == kHudsonShadowsAsTheyAre", "ViewSwitches_SetAtStart(lighting, volumes);"), "a run that asks for neither changes nothing, and any other sets the view with them");

	std::string const atStart = Between(render, "void ViewSwitches_SetAtStart(int lighting, int volumes)", "static void SaySwitch");

	Check(Has(atStart, "switchesWereAllOff = lighting == kLightingGouraud && !volumes;"), "setting the switches at the start says whether they're all off");
	Check(Has(atStart, "ToyShadowsMode = switchesWereAllOff ? kToyViewOff : kToyViewFinal;"), "and moves the view with them, so they can't disagree");

	Check(Has(Between(hudson, "static bool GotTheModeItAskedFor()", "void Hudson_TakePictureIfDue()"), "(ToyShadowsMode == 0) == (lightingDrawn == kLightingGouraud && shadowsDrawn == 0)"), "and the check fails if the view is OFF when it shouldn't be, or the other way round");

	Check(Has(script, "lighting=$Lighting") && Has(script, "shadows=$Shadows") && Has(script, "record=$Record"), "the script passes on the mode and the recording");
	Check(Has(script, "hold=$Hold"), "and how long a hold is");
	Check(Has(script, "if ($Break) { $arguments += \" break=$Break\" }"), "SOURCE: the script passes on break=, so a run can break the prisms on purpose");
	Check(Has(script, "if ($Bright) { $arguments += \" bright=yes\" }"), "SOURCE: and bright=yes, so a run can ask for the world fully lit");
	Check(Has(hudson, "EndTheLevel(\"strategies aren't looked at or asked in a network game\", kHudsonExitNetworkGame);"), "strategies are refused in a network game");
	Check(Has(hudson, "if ((plan.strategy[0] || plan.listStrategies) && WatchTheStrategy(frame))"), "a run with a strategy word goes that way, and no other run does");
	Check(Has(Between(hudson, "static bool WatchTheStrategy(LONG frame)", "\n}\n"), "WatchEveryStrategy(0, false);\n\t\tRequestState(target, 1, 0);"), "it's asked the way a switch asks, as soon as every strategy is being watched");
	Check(Has(Between(hudson, "static bool WatchTheStrategy(LONG frame)", "\n}\n"), "strategyStateAtSecondAsk = state;\n\t\tRequestState(target, 1, 0);"), "SOURCE: strategyagain= asks it again by the same request, a second press of the switch");
	Check(Has(Between(hudson, "static bool WatchTheStrategy(LONG frame)", "\n}\n"), "waterMeasureSaid > waterMeasureAtFirstAsk && waterFirstDeepest >= (double)plan.strategyAgainWaterMm"),
		"SOURCE: and strategyagainwater= waits on a measure made after the first ask, never one from before it");
	Check(Has(Between(hudson, "static bool WatchTheStrategy(LONG frame)", "\n}\n"), "if (strategyAskedAgain && !strategyAgainChanged)\n\t{\n\t\tEndTheLevel(\"the strategy was asked again and its state never changed\", kHudsonExitStrategyDidNothing);"),
		"SOURCE: a second ask that changes nothing ends the run as a strategy that did nothing");
	Check(Has(Between(hudson, "static bool WatchTheStrategy(LONG frame)", "\n}\n"), "AvPxSnowCard_TellWaterFlow(true, (double)plan.waterWatchX[0], (double)plan.waterWatchZ[0]);\n\t\tWatchTheWater(true, now - strategyStageStarted, frame);")
		&& Has(Between(hudson, "static bool WatchTheStrategy(LONG frame)", "\n}\n"), "strategyAskedAgainAt = now;\n\t\twaterSoonFrom = frame;"),
		"SOURCE: watersoon= asks the measure at waterwatch='s first place and writes its water at once, counting from each ask, the second too");
	{
		std::string const watch = Between(hudson, "static bool WatchTheStrategy(LONG frame)", "\n}\n");
		size_t const before = watch.find("AvPxSnowCard_TellWaterFlow(true, (double)plan.waterWatchX[0], (double)plan.waterWatchZ[0]);\n\t\t\tWatchTheWater(false, 0, frame);");

		Check(before != std::string::npos && before < watch.find("WatchEveryStrategy(0, false);\n\t\tRequestState(target, 1, 0);"), "SOURCE: and once before the first ask, so a run has the water as it stood before the strategy was touched");
	}
	Check(Has(script, "if ($WaterSoon) { $arguments += \" watersoon=$WaterSoon\" }"), "SOURCE: the script passes on watersoon=");
	Check(Has(script, "if ($ShotPlaces) { $arguments += \" shotplaces=$($ShotPlaces -replace 'm', '-')\" }") && Has(script, "if ($ShotsFirst) { $arguments += \" shotsfirst=$ShotsFirst\" }")
		&& Has(script, "if ($ShotsAgain) { $arguments += \" shotsagain=$ShotsAgain\" }"), "SOURCE: the script passes on shotplaces=, shotsfirst= and shotsagain=");
	{
		std::string const watch = Between(hudson, "static bool WatchTheStrategy(LONG frame)", "\n}\n");
		std::string const shots = Between(hudson, "static bool TakeTheShots(STRATEGYBLOCK *marine, LONG frame, DWORD sinceFirst, DWORD sinceAgain)", "\n}\n");
		Check(watch.find("if (plan.shotAgainSeconds[i] == 0 && !shotAgainTaken[i])") != std::string::npos && watch.find("if (plan.shotAgainSeconds[i] == 0 && !shotAgainTaken[i])") < watch.find("strategyStateAtSecondAsk = state;\n\t\tRequestState(target, 1, 0);"),
			"SOURCE: a set of shots at 0 s after the second ask is taken before the second ask, which waits for it");
		Check(Has(shots, "AvPxSnowAlphaTest_On() = true;") && Has(shots, "AvPxSnowAlphaTest_On() = shotColourWas;") && Has(shots, "ShotStand(marine, shotBackPlace, looksAt);"),
			"SOURCE: each place's colour picture puts the colour view on and back as it was, and he goes back to where the strategy stood him");
		Check(Has(hudson, "	if (shotPictureName[0])\n	{\n		memcpy(name, shotPictureName, sizeof(name) - 1);"), "SOURCE: a picture the shots asked for is saved under their name");
	}
	Check(Has(script, "if ($StrategyAgain -gt 0) { $arguments += \" strategyagain=$StrategyAgain\" }") && Has(script, "if ($StrategyAgainWater -gt 0) { $arguments += \" strategyagainwater=$StrategyAgainWater\" }")
		&& Has(script, "if ($WaterWatch) { $arguments += \" waterwatch=$($WaterWatch -replace 'm', '-')\" }"), "SOURCE: the script passes on strategyagain=, strategyagainwater= and waterwatch=");
	{
		std::string const card = ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp");
		std::string const kept = Between(card, "bool AvPxSnowCard_MeasuredWaterAt(double atX, double atZ, AvPxFlowWaterAt *found, long long *measure, long long *steps)", "\n}\n");
		Check(Has(kept, "return AvPxFlow_WaterAt(atX, atZ, measuredKept.originX") && !Has(kept, "ReadBack") && Has(card, "measuredKept.sheets.water = held.water;"),
			"SOURCE: waterwatch= reads the copy the developer's measure kept, and nothing more off the card");
	}
	Check(Has(script, "'scene' { $staticSwitches = ' -staticscene' }"), "-Static scene turns the route on");
	Check(Has(script, "'compare' { $staticSwitches = ' -staticscene -staticcompare' }"), "and compare turns on both switches, because it needs the route");
	Check(Has(script, "'drop' { $staticSwitches = ' -staticscene -staticcompare -staticcomparedrop' }"), "and drop breaks the new route on purpose, to prove the comparison finds holes");
	Check(Has(script, "default { Stop-Here \"-Static has to be scene, compare or drop"), "and anything else stops the script, and isn't passed on");

	std::string const wholeRender = ReadSourceFile("avpx/renderer/shared/d3d_render.cpp");

	Check(ComesBefore(wholeRender, "SurfaceStatic_SetFrame(frameRanges, numFrameRanges / 2);", "CompareSurfaceRoutes(device, worldAxes, toyFrame);"), "half the ranges go before the comparison");
	Check(ComesBefore(wholeRender, "CompareSceneRoutes(device, toyFrame);", "// every range again, for the frame's real pictures"), "and they all come back before the frame's real pictures");
	Check(Has(Between(wholeRender, "static void KeepDeveloperToolsOutOfNetworkGames()", "toldThem"), "StaticCompareDropsHalf = 0;"), "a network game turns it off");
	Check(Has(ReadSourceFile("avpx/game/main/winmain.cpp"), "if (devSwitch(\"-staticcomparedrop\"))"), "and it needs -dev");
	Check(ComesBefore(script, "-dev -statusoff$staticSwitches", "-hudson level=$Level"), "and they go before -hudson, because the game refuses anything after it that isn't name=value");
	Check(ComesBefore(script, "switch ($Static)", "-dev -statusoff$staticSwitches"), "once they've been worked out");
	Check(Has(hudson, "if (plan.compareRelief || (plan.holdSeconds > 0 ? HudsonRunClock() - holdStartedAt >= (DWORD)plan.holdSeconds * 1000 : framesInThisStage >= plan.holdFrames))"), "a hold lasts as long as was asked for");
	Check(ComesBefore(script, "Copy-Item -LiteralPath $picture.FullName", "'run.txt'"), "and keeps the pictures with the run, before the next run clears them");

	std::string const making = Between(hudson, "static void MakeTheMarine(LONG frame)", "static int GameLighting");

	Check(ComesBefore(making, "ChooseTheWall(&spot)", "MoveThePlayerTo(place);"), "a run with a wall finds it first");
	Check(Has(making, "wallStandZ = spot.z;\n\t\tMoveThePlayerTo(place);"), "and the player goes to that wall, and not only on a walk, which moves him as well");
	Check(Has(making, "HudsonNav_MiddleOfRoom(room->m_aimodule->m_index, &place, &away)"), "a walk starts in the middle of the room the level put the player in");
	Check(ComesBefore(making, "MoveThePlayerTo(place);", "CreateMarineBot(&place, MNPCW_PulseRifle + 1)"), "and moves the player there before making the marine, so the game draws that room and thinks about him");
	Check(Has(making, "EndTheLevel(\"the level hasn't the wall that was asked for\", kHudsonExitNoSuchWall);\n\t\t\treturn;"), "and if there's no such wall the run says so and goes no further");
	Check(Has(making, "if (plan.wall[0])"), "and without wall= none of that happens");

	std::string const finding = Between(hudson, "static void FindWallsInRoom(MODULE *room, int roomNumber, std::vector<WallChoice> *walls)", "static bool ChooseTheWall");

	Check(ComesBefore(finding, "Tex_GetRealSize(texture, &width, &height)", "Tex_GetTextureDetails(texture)"), "a polygon's texture number is checked before it's looked up");
	Check(Has(finding, "polygon->PolyItemType == I_ZB_GouraudPolygon"), "and a polygon with only a colour is left out, because that number isn't a texture");
	Check(Has(finding, "iflag_notvis | iflag_transparent | iflag_txanim"), "and one that isn't drawn, or is see-through and so doesn't go through the depth maps, or is animated and so changes by itself");
	Check(Has(finding, "!room->m_mapptr || room->m_sbptr"), "and a room with a behaviour of its own, like a door, which can move");
	Check(Has(finding, "place < 0 || place > (shape->numitems - 1) * 3"), "a polygon's place in the list of normals is checked");
	Check(Has(finding, "cornerNumbers[count] < 0 || cornerNumbers[count] >= shape->numpoints"), "and so is each of its corners");
	Check(Has(finding, "count < kMostCornersOfAWall"), "and how many it can have");
	Check(Has(finding, "ModuleFromPosition(&standHere, (MODULE *)0) == room"), "and the place to stand has to be in the same room");

	std::string const choosing = Between(hudson, "static bool ChooseTheWall(HudsonWallSpot *chosen)", "static void MoveThePlayerTo");

	Check(Has(choosing, "(int)walls.size() < plan.wallRank"), "a wall number past the end is no such wall");
	Check(Has(choosing, "(!plan.wallRoom[0] || (room->name && _stricmp(room->name, plan.wallRoom) == 0))"), "and a room asked for by name is the only one looked in, and one with no name is never it");
	Check(ComesBefore(choosing, "std::stable_sort(walls.begin(), walls.end(), ComesFirst);", "wall number %d is the biggest in room %s"), "and the log says each room's biggest wall by the number that would choose it, once they're in order");
	Check(ComesBefore(choosing, "std::stable_sort(walls.begin(), walls.end(), ComesFirst);", "walls[plan.wallRank - 1]"), "and the walls are in order before one is chosen, biggest first");

	std::string const moving = Between(hudson, "static void MoveThePlayerTo(const VECTORCH &place)", "static void StartThisView");

	Check(Has(moving, "block->containingModule = ModuleFromPosition(&Player->ObWorld, (MODULE *)0);") && Has(moving, "playerPherModule = block->containingModule;") && Has(moving, "AllNewModuleHandler();"), "moving the player is the same steps the game takes in a network game");

	std::string const measuring = Between(hudson, "static void MeasureThePicture(const SHAPEHEADER *shape, const POLYHEADER *polygon, int corners, WallChoice *wall)", "static bool ComesFirst");

	Check(ComesBefore(measuring, "listNumber >= (uint32_t)shape->sh_numuvlists", "shape->sh_textures[listNumber]"), "a polygon's list of picture coordinates is checked before it's looked up");
	Check(Has(measuring, "shape->sh_uvlistlengths[listNumber] < corners"), "and it has to be long enough for its corners");
	Check(Has(choosing, "one picture covers about %.0f across and %.0f down"), "the log says how much of the wall one picture covers");

	std::string const standing = Between(hudson, "static bool StandForThisView(STRATEGYBLOCK *marine)", "static void StartThisView");

	Check(ComesBefore(standing, "if (!room)", "marine->DynPtr->Position = place;"), "a step that leaves the level isn't taken");
	Check(Has(standing, "marine->DynPtr->PrevPosition = place;") && Has(standing, "marine->containingModule = room;"), "he's moved the way the player is, and into the room he's now in");
	Check(Has(standing, "marinePlaceLastFrame = place;"), "and the step doesn't count as him moving during a hold");
	Check(Has(standing, "MoveThePlayerTo(place);"), "and the player goes with him, so the game goes on drawing what he's looking at");
	Check(Has(standing, "marine->DynPtr->Position.vy"), "and he keeps the height he's standing at");
	Check(Has(standing, "wallStandX + stepX") && Has(standing, "wallStandZ + stepZ"), "each view's step is from where he first stood, so the steps don't add up");
	Check(Has(making, "wallStandX = spot.x;") && Has(making, "wallStandZ = spot.z;"), "which is the place the wall search gave");
	Check(Has(hudson, "MeasureThePicture(shape, polygon, count, &wall);"), "and each wall has its picture measured");

	std::string const startingView = Between(hudson, "static void StartThisView(STRATEGYBLOCK *marine)", "static void MakeTheMarine");

	Check(Has(startingView, "EndTheLevel(\"a view's step along the wall goes outside the level\", kHudsonExitNoSuchWall);\n\t\t\treturn;"), "and the run says so, and goes no further");
	Check(ComesBefore(startingView, "StandForThisView(marine)", "Marine_GuardAndFace"), "he's put in place before he's told where to look");

	std::string const drawingCase = Between(hudson, "static void DrawThisCase()", "static void WatchTheMarine");

	Check(Has(drawingCase, "ViewSwitches_AskLighting(GameLighting(drawing.lighting, LightingNow));"), "the lighting of a way of drawing is asked for the way the game's commands do it");
	Check(Has(drawingCase, "ReliefDepth_Clamped(drawing.noDepth ? 0.0f : kReliefDepthAtStart)"), "and its depth goes through the same limit as the command");
	Check(Has(drawingCase, "ReliefHeightFlipped = drawing.heightFlipped;") && Has(drawingCase, "ReliefTiltFlipped = drawing.tiltFlipped;"), "and each says its own flips, so none depends on the one before");

	std::string const watching = Between(hudson, "static void WatchTheMarine(LONG frame)", "void Hudson_SetTheMode()");

	Check(ComesBefore(watching, "lightingDrawn != GameLighting(drawing.lighting, lightingDrawn)", "pictureIsDue = true;"), "a way of drawing this machine can't do ends the run before a picture has the wrong name on it");
	Check(Has(watching, "EndTheLevel(\"this machine can't draw one of the ways it was asked to compare\", kHudsonExitModeNotThere);\n\t\t\t\t\treturn;"), "and says so");
	Check(Has(watching, "if (caseNow < HudsonPlan_CompareCaseCount())"), "the ways of drawing stop at the end of the list");
	Check(ComesBefore(watching, "if (!stoodStill || !facing)", "if (plan.compareRelief)\n\t\t{\n\t\t\tif (framesInThisStage == kFramesForACase / 2)"), "and he still has to stand still through all of them");
	Check(Has(hudson, "\"room%ld-view%d-%s.png\", roomsReached, viewNow + 1, HudsonPlan_CompareCase(caseNow).name"), "each picture is named for its view and its way of drawing");

	std::string const message = Between(ReadSourceFile("avpx/game/hud/hud.cpp"), "extern void NewOnScreenMessage(char *messagePtr)", "static void AimGunSight");

	Check(ComesBefore(message, "if (HudsonRunIsOn && !Hudson_NetIsHostile())", "GADGET_NewOnScreenMessage(messagePtr);"), "a run has no messages on the screen, so its pictures can match");

	Check(Has(script, "wall=$Wall") && Has(script, "wallrank=$WallRank") && Has(script, "wallroom=$WallRoom") && Has(script, "compare=$Compare") && Has(script, "combat=$Combat") && Has(script, "aliens=$Aliens"), "the script passes on the wall and the comparing");
	Check(!Has(settings, "ShaderPath"), "the known settings don't say where shaders come from, which the game no longer reads");
	Check(Has(settings, "[Video]\nAutoGenerateMaps = false\nDevViewsKey = 20\nRendering = GOURAUD\nRenderingKey = 22\nShadows = false\nShadowsKey = 18"), "and they start as a new player does, with no maps worked out, so the only map on a wall is one that's in a file");

	std::string const levelStart = Between(menus, "static int StartLevelForHudsonRun(void)", "int AvP_MainMenus(void)");

	Check(ComesBefore(levelStart, "MENUSSTATE_STARTGAME;", "Hudson_SetTheMode();"), "the mode is set just before the level loads");

	Check(ComesBefore(levelStart, "LoadAllAvPMenuGfx();", "ReleaseAllAvPMenuGfx();"), "a run loads and lets go of the menu pictures, as the menus do");
}

// A run going through a level room by room, and a run sharing the machine with someone. These read the code, because they're about what the game does while it runs.
static void TestTourAndSharedMachine()
{
	HudsonPlan plan;

	Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && !plan.machineShared, "a run has the machine to itself unless it says otherwise");
	Check(HudsonPlan_Read("-hudson level=a frames=1 machine=alone", &plan) == 0 && !plan.machineShared, "machine=alone says so");
	Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared", &plan) == 0 && plan.machineShared, "machine=shared shares it");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1000", &plan) == 0 && plan.rooms == 1000, "a tour can ask for as many rooms as any level has");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 holdseconds=3600", &plan) == 0 && plan.holdSeconds == 3600, "the longest hold in seconds");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 holdseconds=1", &plan) == 0 && plan.holdSeconds == 1, "and the shortest");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=2 tourfrom=VIEWD-05", &plan) == 0 && strcmp(plan.tourFrom, "VIEWD-05") == 0, "a tour can say which room it starts from");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=2", &plan) == 0 && plan.tourFrom[0] == 0, "or start where the player does");

	std::string const hudson = ReadSourceFile("avpx/testing/hudson/hudson.cpp");
	std::string const watchdog = Between(hudson, "static unsigned __stdcall WatchdogThread", "void Hudson_ReadCommandLine");

	Check(Has(watchdog, "it went past its time limit"), "the time limit stands for every run");
	// Since 2026-12-01 nothing in a run asks Windows when the machine was last touched: no run waits for it to be left alone, and a touch ends none
	Check(!Has(hudson, "GetLastInputInfo"), "SOURCE: no run looks at when the machine was last touched");
	Check(Has(hudson, "sound=%s machine=%s ended=%s"), "the result line says whether it was sharing");
	Check(Has(hudson, "plan.machineShared ? \"shared\" : \"alone\", howItEnded"), "and it gets them in that order");

	std::string const video = Between(hudson, "void Hudson_SetVideoSettings()", "int Hudson_MarineEpisode()");

	Check(Has(video, "bool const waitsForTheScreen = (plan.machineShared || plan.navModules > 0) && !plan.vsyncOff;"), "only a run someone may be watching waits for the screen");
	Check(Has(video, "Config_SetBool(\"[VideoMode]\", \"UseVSync\", waitsForTheScreen);"), "and that's what it asks for");

	std::string const reading = Between(hudson, "void Hudson_ReadCommandLine", "int Hudson_CheckBeforeStarting");

	Check(ComesBefore(reading, "refusalFromReading = HudsonPlan_Read(commandLine, &plan);", "!HudsonPlan_FolderIsAllowed(exePath, refusalFromReading, plan)"), "the folder's answer goes by what the words said, and whether they were refused");

	std::string const making = Between(hudson, "static void MakeTheMarine(LONG frame)", "static int GameLighting");

	Check(Has(making, "made->SBDamageBlock.SB_H_flags.Indestructable = 1;"), "nothing kills him");
	Check(ComesBefore(making, "PlanTheTour();", "CreateMarineBot"), "the tour is planned before he's made");

	std::string const watching = Between(hudson, "static void WatchTheMarine(LONG frame)", "void Hudson_SetTheMode()");

	Check(ComesBefore(watching, "SayWhyHeHasGone(frame);", "NextPlaceOnTheTour(&next)"), "the log says why he went before anything else happens");
	Check(Has(watching, "plan.rooms > 1 && NextPlaceOnTheTour(&next)"), "and only a tour carries on without him");
	Check(Has(watching, "marineStage = kMarineNotMade;"), "with a new marine");
	Check(ComesBefore(watching, "if (stoodStill && !facing)", "Marine_GuardAndFace(marine, &point);"), "he's told again which way to face from where he came to rest, because he may not be where he was put");
	Check(Has(watching, "VECTORCH const point = { place.vx + wantedX, place.vy, place.vz + wantedZ };"), "and it's from where he is now");
	Check(Has(watching, "HeCantStayHere(marine, \"he never settled facing the way he was told\");"), "a room he won't settle in goes through the same door");
	Check(ComesBefore(watching, "if (abs(place.vx - toldToFaceFrom.vx) > kStillIsWithin", "Marine_GuardAndFace(marine, &point);"), "he's only told again if he's somewhere new, because being told every frame stops him ever turning");
	Check(Has(watching, "if (abs(place.vx - toldToFaceFrom.vx) > kStillIsWithin || abs(place.vz - toldToFaceFrom.vz) > kStillIsWithin)"), "SOURCE: somewhere new means moved either way, along x or along z");
	Check(Has(hudson, "toldToFaceFrom = marine->DynPtr->Position;"), "and each view starts from where he stands");
	Check(Has(watching, "MillisecondsSettling() > (plan.rooms > 1 ? kMostMillisecondsToSettleOnATour : kMostMillisecondsToSettle)"), "a run that won't settle ends in seconds, not when frames= runs out");
	Check(Has(hudson, "return RenderSeam_FixedTime ? (DWORD)framesSettling * 16u : Platform_TickCount() - settlingSince;"), "SOURCE: with -renderfixedtime those seconds are frames at 16 ms each, so a slow machine takes its holds at the same frames as a fast one");
	Check(Has(hudson, "framesSettling = 0;\n\tsettlingSince = Platform_TickCount();"), "SOURCE: and the frames start again at each view, with the clock");
	Check(Has(watching, "if (marineStage == kMarineSettling)\n\t{\n\t\tframesSettling++;"), "SOURCE: and count every frame he settles");
	Check(Has(watching, "SayWhySettlingIsTakingSoLong(marine, frame, stoodStill, facing);"), "and it says why as it goes");
	Check(Has(watching, "SayWhySettlingIsTakingSoLong(marine, frame, stoodStill, facing);\n\t\t\tSayWhereHeIs(\"he won't settle\", frame, marine);"), "SOURCE: and when he never settles, it says why before it says where he is");
	Check(Has(watching, "HeCantStayHere(marine, \"he moved while he was meant to hold still\");"), "and so does one he moves in");
	Check(Has(watching, "else if (!MoveHimToTheNextRoom(marine))"), "when the views run out he goes to the next room");

	std::string const cantStay = Between(hudson, "static void HeCantStayHere(STRATEGYBLOCK *marine, const char *howItEnds)", "// Which of the things TheMarine looks for");

	Check(ComesBefore(cantStay, "plan.rooms <= 1", "kHudsonExitMarineStuck"), "a run that isn't a tour still ends with its own number");
	Check(Has(cantStay, "kHudsonExitFinished"), "and a tour that's run out of rooms has finished");

	std::string const placing = Between(ReadSourceFile("avpx/testing/hudson/hudson_nav.cpp"), "bool HudsonNav_MiddleOfRoom(int room, VECTORCH *place, int *away)", "static void MakeTheLinks()");

	Check(ComesBefore(placing, "FarLoc_IsAPlaceToStand(biggest, &here)", "FALLP_AuxLocs[room]"), "he tries the middle of the room before the game's list of places");
	Check(Has(placing, "(!found || distance < nearest)"), "and takes the nearest on the list if he has to");
	Check(Has(placing, "here.vy -= kJustAboveTheFloor;"), "he goes a little above a floor he found");

	std::string const planning = Between(hudson, "static void PlanTheTour()", "static int awayFromTheMiddle");

	Check(Has(planning, "room >= 0 && room < AIModuleArraySize && !seen[room]"), "a room joined to another is checked before it's used, and visited once");
	Check(Has(planning, "start->m_aimodule->m_index < 0 || start->m_aimodule->m_index >= AIModuleArraySize"), "and so is the first");

	std::string const moving = Between(hudson, "static bool MoveHimToTheNextRoom(STRATEGYBLOCK *marine)", "static void HeCantStayHere");

	Check(ComesBefore(moving, "marinePlaceLastFrame = place;", "StartThisView(marine);"), "a move doesn't count as him moving during a view");
	Check(Has(moving, "MoveThePlayerTo(place);"), "and the player moves with him");
	Check(Has(moving, "InterlockedIncrement(&roomsReached);"), "and it counts as a room reached");

	std::string const marineCode = ReadSourceFile("avpx/game/creatures/bh_marine.cpp");
	std::string const guard = Between(marineCode, "void Marine_GuardAndFace(STRATEGYBLOCK *sbPtr, const VECTORCH *point)", "void InitMarineBehaviour");

	Check(Has(guard, "marineStatus->my_spot = sbPtr->DynPtr->Position;"), "where he's told to guard from is where he stands");
	Check(Has(guard, "marineStatus->missionmodule = sbPtr->containingModule"), "and in the room he's in");
	// A fall hurts nobody in a run, but it doesn't go unnoticed: the game's own rule decides, and a walk that's told of a fatal one ends there, with its own reason
	std::string const fallCode = Between(marineCode, "Marine_ConsiderFallingDamage(STRATEGYBLOCK *sbPtr) {", "CauseDamageToObject");

	Check(ComesBefore(fallCode, "IsInContactWithFloor", "if (HudsonMarineIsOn)"), "a run looks at a fall the way everyone else does, when he lands");
	Check(ComesBefore(fallCode, "Hudson_MarineLanded(sbPtr, marineStatusPointer->lastframe_fallingspeed, wouldKillHim);", "else if (wouldKillHim)"), "a run is told of it, and isn't hurt by it");
	Check(Has(fallCode, "wouldKillHim = marineStatusPointer->lastframe_fallingspeed>Marine_Terminal_Velocity;"), "and it's the game's own rule that says whether it kills");
	// Outside a run the fall is the game's own, exactly as it was: the same damage and the same blood, only when it would kill. And a run
	// tracks the fall as everyone else's (no early way out), or a fatal one couldn't be told
	std::string const stockFall = Between(marineCode, "} else if (wouldKillHim) {", "/* Crunching sound optional. */");
	Check(Has(stockFall, "CauseDamageToObject(sbPtr,&FallingDamage, (50*ONE_FIXED), NULL);") && Has(stockFall, "MakeBloodExplosion(&point2,127,&point,50,blood_type);"),
		"outside a run, a fall that would kill does the game's own damage and blood, exactly as before");
	Check(!Has(Between(marineCode, "Marine_ConsiderFallingDamage(STRATEGYBLOCK *sbPtr) {", "IsInContactWithFloor"), "return;"), "and nothing leaves before the fall is looked at, in a run or out of one");

	// stepseconds=: the play code uses it, and only when it's given
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (plan.playStepSeconds > 0)\n\t\t{\n\t\t\tHudsonPlay_SetStepSeconds(plan.playStepSeconds);"), "a step's time is only changed when stepseconds= asks");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "if (!movedToThisStep && now - stepStartedAt >= aStepHasTakenTooLong)"), "and the step's time limit is the one it set");

	// The chain files are read whole, with limits: a file too big, or a line too long, is refused, never cut into steps it doesn't have
	std::string const chainReader = Between(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "static void Hudson_NetLoadWalk()", "static void Hudson_NetWalk()");
	Check(Has(chainReader, "std::string all(kChainMostBytes + 1, '\\0');") && Has(chainReader, "if (all.size() > kChainMostBytes)"), "a chain file bigger than its limit is refused, read one byte past it to know");
	Check(Has(chainReader, "if (line.size() > kChainLongestLine)\n\t\t{\n\t\t\twalkSteps.clear();"), "and a line too long refuses the whole file, rather than being cut into another step");
	Check(CountOf(chainReader, "fclose(file);") == 1, "and the file is closed once");

	// ghostlog=yes keeps an entry for every NPC the other machine names, so it has a limit: a hostile host could name new ones for ever
	std::string const ghostLog = Between(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "static GhostLogEntry *GhostLogEntryFor(int guid)", "// The number the messages use for this block");
	Check(ComesBefore(ghostLog, "if (ghostLogEntries.size() >= kGhostLogMostNpcs)", "return &ghostLogEntries.insert("), "the ghost log adds no NPC past its limit");
	Check(CountOf(ghostLog, "if (!entry)\n\t{\n\t\treturn;\n\t}") == 1 && Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (!kept)\n\t\t{\n\t\t\tcontinue;\n\t\t}"), "and both of its writers skip one it didn't keep");

	std::string const walkCode = ReadSourceFile("avpx/testing/hudson/hudson_nav.cpp");
	std::string const frameCode = Between(walkCode, "bool HudsonNav_EndOfFrame(STRATEGYBLOCK *marine, long frame)", "int HudsonNav_ModulesWalkedInto()");

	Check(ComesBefore(frameCode, "WatchThePlayer(marine, frame);", "ItsOverWhateverHeWasDoing(marine, frame)"), "a walk looks at the player before it decides whether it's over");
	Check(ComesBefore(frameCode, "ItsOverWhateverHeWasDoing(marine, frame)", "LookAround(marine, frame);"), "and that comes before he does anything else, so that nothing walks a body around");
	Check(Has(walkCode, "HudsonNav_WhichEnding(fellTooFar, !playerWasAlive, AvP.LevelCompleted != 0, onTheLastStep, false, false)"), "it's told about the fall, the player, the level, and whether he's got there");
	Check(Has(walkCode, "bool const onTheLastStep = !route.empty() && routeStep + 1 >= route.size();"), "and being there means the last step of a route");
	Check(ComesBefore(walkCode, "wouldKillHim && (!HudsonNav_ThatWasARealFall(distanceFallen, timeInTheAir) || distanceFallen < kHudsonNavShortestFatalFall)", "fellTooFar = true;"), "a jump in position doesn't count as a fall, and nor does a short fall that one slow frame made look fast");
	Check(ComesBefore(walkCode, "topOfHisFall = lastFloorHeight;\n\t\t\ttimeInTheAir = 0;", "timeInTheAir += NormalFrameTime;"), "and his time in the air starts when he leaves the floor");
	Check(Has(walkCode, "rays.Cast(target.vx, target.vy, target.vz, 0, kHudsonNavOneWhole, 0, kFloorIsNoFurtherDownThan)"), "and the floor under a route's spot can be further down than he could drop");
	Check(Has(walkCode, "bool const pushedOut = movedX * movedX + movedZ * movedZ > (double)kPushedOutIsOver * kPushedOutIsOver;"), "a rescue that the game pushed him out of doesn't count");
	Check(Has(walkCode, "playerBlock->SBDamageBlock.SB_H_flags.Indestructable = 1;"), "the player can't be killed on a walk, so that the fall rule is what notices it");

	// At the end of a way he stands, because his spot is kept ahead of him and he'd go past it and back for ever. And going back and forth counts as stuck.
	std::string const steerCode = Between(walkCode, "static void SteerAlongTheWay(STRATEGYBLOCK *marine)", "// Does the map's part of each frame.");

	Check(ComesBefore(steerCode, "theMap.HasComeToTheEnd(place.vx, place.vz)", "SteerFeelingHisWay(marine, theMap.Way()"), "the end of the way is looked for before steering him along it");
	Check(ComesBefore(steerCode, "Marine_GuardThisSpot(marine, &place, hisModule);", "wayState = kWayLeftAlone;"), "and there he stands, and nothing steers him");
	Check(Has(steerCode, "!lastSearchFoundAWay && howFar + kWorthAnotherLook <= howFarAtTheLastSearch"), "it only looks again if the map found no way, and what it found got him nearer, so that it can't go on for ever");
	Check(Has(frameCode, "HudsonNav_NotGettingNearer(&towards,"), "and a walk asks whether he's getting any nearer");
	Check(Has(frameCode, "stuck = true;"), "and if he isn't, he's stuck");

	// A rescue looks before it leaves him, because a route's spot can be in mid-air, and that once dropped him further than he could survive
	std::string const rescueCode = Between(walkCode, "static bool PutHimDown(STRATEGYBLOCK *marine, long frame)", "static void CrossOff");

	Check(Has(rescueCode, "framesToCheckTheRescue = kFramesForARoomToLoad;"), "every rescue gets looked at");
	Check(Has(rescueCode, "rays.Cast(place.vx, place.vy, place.vz, 0, kHudsonNavOneWhole, 0, kHudsonNavMostDrop)"), "as far down as he could survive");
	Check(ComesBefore(rescueCode, "if (down.hit && !pushedOut)", "movedOn--;"), "and it only takes the rescue back if he can't stay there");
	Check(ComesBefore(frameCode, "ItsOverWhateverHeWasDoing(marine, frame)", "PutHimBackIfHeCantStayThere(marine, frame)"), "a death comes before looking at a rescue");
	Check(ComesBefore(frameCode, "PutHimBackIfHeCantStayThere(marine, frame)", "LookAround(marine, frame);"), "and looking at a rescue comes before anything else he does");
	Check(Has(frameCode, "if (framesToCheckTheRescue > 0 || PutHimBackIfHeCantStayThere(marine, frame))"), "and nothing else happens until the room has had time to load");
	Check(Has(walkCode, "Marine_GuardThisSpot(marine, &target, room->m_aimodule);"), "and his post goes with him, or he'd walk back to it");

	// At a route's spot is there, whichever room he's in, because a spot is just inside the next room. And how far he's walked is along the ground, because the game lifts him up each stair all at once.
	Check(Has(walkCode, "abs(place.vy - floorOfTheSpot) <= kHudsonNavGoalHeight"), "he's arrived at a spot when he's at it");
	Check(Has(walkCode, "double const metres = sqrt(x * x + z * z) / 1000.0;"), "and going up stairs or falling doesn't count as walking further");

	// A stair's lip costs him a shuffle, counted, and not the whole leg. And the stuck rule goes by whether he's really falling.
	Check(ComesBefore(walkCode, "HudsonNav_BoxIsCaughtOnALip(report->ObstacleNormal.vy, againstHisWay, floorAhead)", "shuffled++;"), "he's only shuffled if his box really is caught on a lip");
	Check(ComesBefore(walkCode, "if (report->ObstacleSBPtr)", "HudsonNav_BoxIsCaughtOnALip(report->ObstacleNormal.vy, againstHisWay, floorAhead)"), "and only by the room itself, and not by something in the room");
	Check(Has(frameCode, "!marine->DynPtr->IsInContactWithFloor && place.vy >= heightLastFrame + kFallingIsAtLeast"), "and only really falling stops the rule for being stuck");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonNav_TimesShuffled()"), "and the result says how many times he was shuffled");

	// He feels his way wherever he's walking, except the one time he's meant to go over an edge. And he tries for himself before anyone moves him.
	std::string const steerCode2 = Between(walkCode, "static void SteerAlongTheWay(STRATEGYBLOCK *marine)", "// Does the map's part of each frame.");

	Check(Has(steerCode2, "SteerFeelingHisWay(marine, theMap.Way()[point].x, theMap.Way()[point].z);"), "following the map's way, he feels as he goes");
	Check(Has(walkCode, "SteerFeelingHisWay(marine, target.vx, target.vz);\n\t\treturn;"), "and on a straight line");
	Check(ComesBefore(walkCode, "if (goingOverTheEdgeOnPurpose)", "SteerFeelingHisWay(marine, target.vx, target.vz);\n\t\t\t}\n\t\t}\n\n\t\treturn;"), "and only the test that walks him off an edge doesn't");
	Check(ComesBefore(walkCode, "StepHimAside(marine, frame))\n\t\t\t{\n\t\t\t\tstepsAsideOnThisStep++;", "if (PutHimDown(marine, frame))\n\t\t\t{\n\t\t\t\tHudsonNav_StartProgress"), "he tries a step aside before anyone moves him");
	Check(Has(walkCode, "stepsAsideOnThisStep < (lastSearchFoundAWay ? kMostStepsAside : kMostStepsAsideWithNoWay)"), "and only so many times on one step, so that it can't go on for ever");
	Check(Has(walkCode, "stepsAsideOnThisStep = 0;\n\tgoingOverTheEdgeOnPurpose = false;"), "and each step starts again, and the test's going over the edge ends with its step");

	// The map's goal is the floor under a route's spot
	Check(Has(Between(walkCode, "static void LookForAWay(STRATEGYBLOCK *marine, long frame)", "// In a straight line, up and down as well."), "theMap.StartSearch(place.vx, place.vy, place.vz, target.vx, goalHeight, target.vz);") || Has(walkCode, "theMap.StartSearch(place.vx, place.vy, place.vz, target.vx, goalHeight, target.vz);"), "the map goes to the floor under a route's spot");
	Check(Has(walkCode, "underTheSpot.hit && !underTheSpot.door && underTheSpot.normalY <= -kHudsonNavWalkable"), "if there's one he could stand on");

	std::string const runCode = ReadSourceFile("avpx/testing/hudson/hudson.cpp");

	Check(Has(runCode, "EndTheLevel(kHudsonNavEndedFatalFall, kHudsonExitFatalFall);"), "a fatal fall has its own reason and code");
	Check(Has(runCode, "EndTheLevel(kHudsonNavEndedPlayerDied, kHudsonExitPlayerDied);"), "so does the player dying");
	Check(Has(runCode, "EndTheLevel(kHudsonNavEndedLevelDidntEnd, kHudsonExitLevelDidntEnd);"), "so does a route that doesn't end the level");
	Check(Has(runCode, "EndTheLevel(kHudsonNavEndedRouteStoppedShort, kHudsonExitLevelDidntEnd);"), "and one that stops short of its end");
	Check(Has(runCode, "EndTheLevel(kHudsonNavEndedLevelEndedEarly, kHudsonExitLevelEndedEarly);"), "and a level that ended without him has its own too");
	Check(Has(runCode, "HudsonNav_StepNow(), HudsonNav_StepsInTheRoute()"), "and the result says which step he'd got to");
	Check(Has(runCode, "EndTheLevel(kHudsonNavEndedCrossedTheMap, kHudsonExitFinished);"), "and only a crossing finishes");
	Check(Has(runCode, "marineStage == kMarineWalking && marine == TheMarine()"), "only the marine who's walking counts, so a tour's marine dropped into a room doesn't end it");
	Check(ComesBefore(Between(runCode, "HudsonNavEnding const ending = HudsonNav_HowItEnded();\n\n\t\t\t// These have", "he didn't walk into a single new module"), "kHudsonExitFatalFall", "\"it finished\""), "the endings are looked at before anything can read as finished");

	// A marine on guard turns to what the squad suspects, ahead of the way he was told. On Invasion that held him for a whole run. A game can only show what it does to him.
	std::string const squadSuspicion = Between(marineCode, "/* Squad level suspicion? */", "/* Use squad suspicion. */");
	std::string const noNotice = Between(marineCode, "void Marine_TakesNoNoticeOfTheSquad(STRATEGYBLOCK *sbPtr)", "void Marine_WhatHeAndHisSquadSuspect");
	std::string const onlyLooks = Between(hudson, "static bool ThisRunOnlyLooksRound()", "}");
	std::string const suspects = Between(marineCode, "void Marine_WhatHeAndHisSquadSuspect", "// Gives a marine on guard");
	std::string const startingView = Between(hudson, "static void StartThisView(STRATEGYBLOCK *marine)\n{", "static void MakeTheMarine");

	Check(Has(squadSuspicion, "(sbPtr!=marineWhoTakesNoNotice)"), "the marine told to take no notice doesn't catch the squad's suspicion");
	Check(Has(noNotice, "marineWhoTakesNoNotice = sbPtr;"), "and telling him is what does it");
	Check(Has(noNotice, "marineStatus->suspicious = 0;"), "and what he was already worrying about goes, or it would hold him for as long as a tour waits");
	Check(Has(noNotice, "marineStatus->previous_suspicion = 0;"), "and what he'd go back to worrying about after losing a target");
	Check(Has(noNotice, "marineStatus->using_squad_suspicion = 0;"), "and he no longer counts it as the squad's");
	Check(Has(suspects, "*hisTime = marineStatus->suspicious;") && Has(suspects, "*hisPoint = marineStatus->suspect_point;"), "what he suspects can be read");
	Check(Has(suspects, "*squadTime = NpcSquad.Squad_Suspicion;") && Has(suspects, "*squadPoint = NpcSquad.squad_suspect_point;"), "and what the squad does");
	Check(Has(onlyLooks, "!plan.combatAlien"), "a fight wants him hearing what the squad hears");
	Check(Has(onlyLooks, "!plan.navModules") && Has(onlyLooks, "!plan.route[0]"), "and a walk");
	Check(Has(onlyLooks, "!plan.strategy[0]") && Has(onlyLooks, "!plan.listStrategies"), "and a strategy");
	Check(ComesBefore(startingView, "if (ThisRunOnlyLooksRound())", "Marine_TakesNoNoticeOfTheSquad(marine)"), "so only a run that just looks round tells him");
	Check(ComesBefore(startingView, "Marine_TakesNoNoticeOfTheSquad(marine)", "Marine_GuardAndFace(marine, &point)"), "and it does so before each view's telling, so nothing's left over from the last room");
	Check(Has(startingView, "SayIfTheSquadSuspectsAnything(marine)"), "and the log says what he's not looking at");
	Check(Has(Between(hudson, "static void SayWhySettlingIsTakingSoLong", "static void WatchTheMarine"), "Marine_WhatHeAndHisSquadSuspect(marine, &hisTime, &hisPoint, &squadTime, &squadPoint)"), "and a marine who won't turn has it in the log too");

	std::string const window = ReadSourceFile("avpx/platform/windows/win_proj.cpp");
	std::string const hands = Between(window, "static bool IsSomeonesHand(UINT message)", "LRESULT CALLBACK WindowProc");

	Check(ComesBefore(window, "if (HudsonRunIsOn && IsSomeonesHand(message))", "switch (message)\n\t{\n\t\tcase WM_MOUSEWHEEL:\n\t\t{"), "what someone does stops before the game sees it");
	Check(Has(hands, "case WM_KEYDOWN:") && Has(hands, "case WM_SYSKEYDOWN:") && Has(hands, "case WM_CHAR:"), "keys are someone's hand");
	Check(Has(hands, "case WM_MOUSEWHEEL:") && Has(hands, "case WM_LBUTTONDOWN:") && Has(hands, "case WM_RBUTTONDOWN:") && Has(hands, "case WM_MBUTTONDOWN:") && Has(hands, "case WM_XBUTTONDOWN:"), "and so are the mouse's buttons and wheel");
	Check(Has(hands, "case WM_SETCURSOR:"), "and the game doesn't hide the pointer over a run's window");
	Check(ComesBefore(window, "if (!HudsonRunIsOn)\n\t{\n\t\t::RegisterRawInputDevices", "BOOL ExitWindowsSystem"), "a run doesn't listen to the mouse at all");
	Check(Has(ReadSourceFile("avpx/platform/windows/di_func.cpp"), "GotXPad = HudsonRunIsOn ? 0 : UpdateControllerState();"), "or read the game pads");

	std::string const systemCommands = Between(window, "case WM_SYSCOMMAND:", "case WM_CONTEXTMENU:");

	Check(ComesBefore(systemCommands, "if (HudsonRunIsOn)", "return 0;"), "only a run's window ignores being held");
	Check(Has(systemCommands, "case SC_MOVE:") && Has(systemCommands, "case SC_SIZE:"), "by its title bar or its edge, which would stop its frames for as long as they're held");
	Check(Has(systemCommands, "case SC_KEYMENU:") && Has(systemCommands, "case SC_MOUSEMENU:"), "and the menu on it won't open, which would stop them until it's closed");
	Check(ComesBefore(Between(window, "case WM_CONTEXTMENU:", "case WM_ERASEBKGND:"), "if (HudsonRunIsOn)", "return 0;"), "and nor will the one from the right button");

	Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.width == 1280 && plan.height == 720 && !plan.sizeAsked, "a run is 1280x720, so that it compares with the last");
	Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared", &plan) == 0 && plan.width == 1920 && plan.height == 1080 && !plan.sizeAsked, "a run sharing the machine is bigger, because someone may be watching");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=pictures", &plan) == 0 && plan.width == 1280 && plan.height == 720, "but not if it saves pictures, which have to compare");
	Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared size=1280x720", &plan) == 0 && plan.width == 1280 && plan.height == 720 && plan.sizeAsked, "and it can say otherwise");
	Check(HudsonPlan_Read("-hudson level=a frames=1 size=1600x900", &plan) == 0 && plan.width == 1600 && plan.height == 900 && plan.sizeAsked, "1600x900 can be asked for");
	Check(HudsonPlan_Read("-hudson level=a frames=1 size=1920x1080", &plan) == 0 && plan.width == 1920 && plan.height == 1080, "and 1920x1080");
	Check(HudsonPlan_Read("-hudson level=a frames=1 size=2560x1440", &plan) == 0 && plan.width == 2560 && plan.height == 1440, "and 2560x1440");
	Check(HudsonPlan_Read("-hudson level=a frames=1 size=640x480", &plan) == 0 && plan.width == 640 && plan.height == 480 && plan.sizeAsked, "and, for the HUD's pictures, 640x480");
	Check(HudsonPlan_Read("-hudson level=a frames=1 size=1024x768", &plan) == 0 && plan.width == 1024 && plan.height == 768, "and 1024x768");
	Check(HudsonPlan_Read("-hudson level=a frames=1 size=3440x1440", &plan) == 0 && plan.width == 3440 && plan.height == 1440, "and 3440x1440");
	Check(HudsonPlan_Read("-hudson level=a frames=1 size=320x240", &plan) == 0 && plan.width == 320 && plan.height == 240 && plan.sizeAsked, "and 320x240, for a film of a whole level in the film file's 2 GB");
	Refused("-hudson level=a frames=1 size=320x241", kHudsonRefusedSizeUnknown);
	Refused("-hudson level=a frames=1 size=3440x1080", kHudsonRefusedSizeUnknown);
	Refused("-hudson level=a frames=1 size=640x4800", kHudsonRefusedSizeUnknown);
	Check(HudsonPlan_SizeFits(1920, 1080, 2560, 1440), "1920x1080 fits on a 2560x1440 screen");
	Check(HudsonPlan_SizeFits(1920, 1080, 1920, 1160), "with exactly enough room for the window's frame");
	Check(!HudsonPlan_SizeFits(1920, 1080, 1920, 1159), "and not with one row less");
	Check(!HudsonPlan_SizeFits(1920, 1080, 1919, 1440), "or one column less");

	Check(HudsonPlan_Read("-hudson level=Co-op_Meat_Factory frames=1", &plan) == 0 && strcmp(plan.level, "Co-op_Meat_Factory") == 0, "a level's name can have capitals and hyphens, as the game's own do");

	std::string const levels = ReadSourceFile("avpx/game/levels/env_info.cpp");
	std::string const finding = Between(levels, "int BuiltInEnvironmentNamed(const char *name)", "void SetLevelToLoadForMarine(int episode)");

	Check(Has(finding, "{ MarineEpisodes, PredatorEpisodes, AlienEpisodes, MultiplayerEpisodes, CooperativeEpisodes }"), "every list of the game's own levels is looked in");
	Check(Has(finding, "strcmp(RifNamesForEnvironments[lists[list][episode]], name) == 0"), "for exactly that name");
	Check(Has(finding, "return -1;"), "and anything else is none of them");

	std::string const before = Between(hudson, "int Hudson_CheckBeforeStarting()", "bool Hudson_RunFolder");

	Check(ComesBefore(before, "environment = BuiltInEnvironmentNamed(plan.level);", "isn't the exact name of one of the game's own levels\", kHudsonExitNoSuchLevel);"), "a name that's on none of the lists is refused, with its own reason");
	Check(Has(before, "if (environment < 0)"), "whenever it's not found");

	std::string const levelStart = Between(ReadSourceFile("avpx/game/menus/menus.cpp"), "static int StartLevelForHudsonRun(void)", "int AvP_MainMenus(void)");

	Check(Has(levelStart, "SetLevelToLoad((enum AVP_ENVIRONMENT_ID)Hudson_Environment());"), "the name that's loaded is the list's, by its number, and not what the command line said");
	Check(Has(levelStart, "AvP.PlayerType = Hudson_PlayAsPredator() ? I_Predator : I_Marine;"), "and he's a marine wherever he is, unless a gun run asks for a Predator");

	std::string const makeHim = Between(hudson, "static void MakeTheMarine(LONG frame)", "static int GameLighting");

	Check(ComesBefore(makeHim, "if (!ModuleFromPosition(&place, (MODULE *)0))", "CreateMarineBot"), "a marine isn't made in no room at all");
	Check(Has(hudson, "bool const playerIsNowhere = !start;"), "a tour copes with a level that puts the player nowhere");

	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lighting=relief", &plan) == 0 && !plan.vision, "a run only reads its pictures if it's asked");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lighting=perpixel vision=check", &plan) == 0 && plan.vision, "vision=check asks, in perpixel");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lighting=normals vision=check", &plan) == 0 && plan.vision, "in normals");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=3 views=4 holdseconds=3 lighting=relief vision=check machine=shared", &plan) == 0 && plan.vision, "and in relief, on a tour");

	std::string const looking = Between(hudson, "static void LookAtThisFrame()", "void Hudson_TakePictureIfDue()");
	std::string const hole = Between(hudson, "static RayFound WhatARayFound(const ShootTarget &target)", "static void LookAtThisFrame()");

	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lighting=relief vision=check bright=yes", &plan) == 0 && plan.brightWorld, "bright=yes asks for the world fully lit");
	Check(Has(Between(hudson, "void Hudson_EndOfFrame()", "void Hudson_StopIfTheGameWantsToAsk"), "if (plan.brightWorld && AvP.Network == I_No_Network)\n\t{\n\t\tDrawFullBright = 1;"), "and only then does it light it, and never in a network game");
	Check(Has(looking, "doorsCompared++;\n\t\t\tdoorsAgree += agrees ? 1 : 0;"), "a door has its own count, so that one on the move isn't held against the rest");
	Check(Has(looking, "compared++;\n\t\t\tagree += agrees ? 1 : 0;"), "and everything else has the other");
	Check(Has(looking, "a ray and the distance picture disagree at %d %d: the picture says %.0f, and the ray went %d"), "every ray that disagrees says what it hit");
	Check(Has(looking, "if (!agrees)\n\t\t{\n\t\t\t_snprintf"), "and only those say it");
	Check(Has(looking, "a ray found nothing at %d %d") && Has(looking, "// The picture has a surface here and the ray found nothing at all, which is as far from agreeing as it gets\n\t\t\tcompared++;"), "a ray that finds nothing where there's a surface counts as not agreeing");
	Check(Has(Between(hudson, "static bool RayStoppedAtABack", "static void LookAtThisFrame()"), "target.hasPlane && !(target.flags & iflag_no_bfc) && HudsonVision_SeenFromBehind(direction, target.plane)"), "a ray stopped at a back only if the polygon has a side that isn't drawn");
	Check(Has(looking, "atBacks += atItsBack ? 1 : 0;") && Has(looking, "InterlockedExchangeAdd(&visionRaysAtBacks, atBacks);"), "rays that stopped at a back are counted");
	Check(Has(looking, "if (kind == kRayFoundAHole && RayStoppedAtABack(target, direction))\n\t\t{\n\t\t\tholesAtBacks++;") && Has(looking, "InterlockedExchangeAdd(&visionHolesAtBacks, holesAtBacks);"), "and so are holes that did");
	Check(Has(hudson, "vision_door_rays_agree=%ld vision_door_rays_compared=%ld vision_rays_at_backs=%ld vision_holes_at_backs=%ld vision_screen_differs=%ld vision_screen_too_dark=%ld"), "the result says all that, and how many pixels were too dark to tell");
	// Which runs have the shoulder lamp: none unless it asks, by the user's word on 2026-11-08, and never a run it would spoil
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared", &plan) == 0 && !plan.lampOn && !plan.lampBlink && !plan.lampReal && !plan.lampWide, "a shared run has the lamp off unless it asks, by the user's word");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lamp=on", &plan) == 0 && plan.lampOn && !plan.lampBlink && !plan.lampReal && !plan.lampWide, "and lamp=on has it, painted");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lamp=off", &plan) == 0 && !plan.lampOn && !plan.lampBlink, "and lamp=off turns it off");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1", &plan) == 0 && !plan.lampOn, "a run that measures time doesn't have it, so its numbers can be compared with older runs");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lamp=on", &plan) == 0 && plan.lampOn, "unless it asks");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lighting=relief vision=check", &plan) == 0 && !plan.lampOn, "a run comparing what's on the screen doesn't have it");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lighting=relief vision=check lamp=off", &plan) == 0 && !plan.lampOn, "and it can say so");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared views=3 wall=hive01 wallroom=hole record=pictures lighting=relief", &plan) == 0 && !plan.lampOn, "a run judging how a wall is drawn doesn't have it");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared views=3 wall=hive01 wallroom=hole record=pictures lighting=relief lamp=on", &plan) == 0 && plan.lampOn, "unless it asks");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lamp=blink", &plan) == 0 && plan.lampBlink && !plan.lampOn, "lamp=blink switches it on and off");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lampkind=real", &plan) == 0 && plan.lampReal && !plan.lampWide, "lampkind=real asks for the real light");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lampkind=painted", &plan) == 0 && !plan.lampReal, "and lampkind=painted for the other");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lampkind=real lampat=wide", &plan) == 0 && plan.lampWide, "lampat=wide sits it further out");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lampkind=real lampat=shoulder", &plan) == 0 && !plan.lampWide, "and lampat=shoulder at his shoulder");
	// A flare for each hold, for seeing what a flare's light does
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared flare=yes", &plan) == 0 && plan.flareEachHold, "flare=yes throws one as each hold starts");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared", &plan) == 0 && !plan.flareEachHold, "and a run that doesn't ask has none");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared cloak=yes", &plan) == 0 && plan.cloakedPredator && plan.plotFilm == 0, "cloak=yes makes a cloaked predator as each hold starts, and asks no film");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 wall=triggered_plot plotfilm=121", &plan) == 0 && plan.plotFilm == 121 && !plan.cloakedPredator, "plotfilm=121 fires plot message 121 as the first hold starts, and goes with wall=");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 plotfilm=999", &plan) == 0 && plan.plotFilm == 999, "999 is the most");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared", &plan) == 0 && !plan.cloakedPredator && plan.plotFilm == 0, "and a run that doesn't ask for either has neither");
	Check(Has(hudson, "Hudson_ShowWhatThisRunAsksFor(marine);   // cloak= and plotfilm="), "both are asked as a hold starts");
	Check(Has(hudson, "visionTakenThisHold = false;\n\n\t\t\tif (plan.flareEachHold)\n\t\t\t{\n\t\t\t\tThrowFlareForThisHold();"), "it's thrown as a hold starts");
	Check(Has(Between(hudson, "static void ThrowFlareForThisHold()", "// Is all he's doing standing in places"), "if (AvP.PlayerType == I_Marine)\n\t{\n\t\tThrowAFlare();"), "by a marine only, through the same call as the key");
	Check(Has(Between(hudson, "static void ThrowFlareForThisHold()", "// Is all he's doing standing in places"), "if (NumberOfFlaresActive > before)\n\t{\n\t\tflaresThrown++;"), "and only the ones that really went are counted");
	Check(Has(hudson, "fprintf(file, \"flares_thrown=%ld\\n\", flaresThrown);"), "the result always says how many");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Flare) { $arguments += \" flare=yes\" }"), "the script can ask for it");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Look) { $arguments += \" look=$Look\" }"), "the script can ask for look=");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Screen -eq 'main') { $arguments += \" screen=main\" }"), "the script can keep the window on the main screen");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Screen -eq 'away') { $arguments += \" screen=away\" }"), "and send it past every screen (added 2026-12-05 for the AvP port)");
	Check(ComesBefore(Between(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "bool Hudson_PlaceTheWindow(", "void Hudson_SayWhereTheWindowWent()"), "if (plan.windowAway)", "Hudson_FindTheSecondScreen(&area)"),
		"screen=away is placed before the second screen is looked for, so it never lands there (added 2026-12-05 for the AvP port)");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "\" windowslot=$WindowSlot windowsof=$WindowsTogether\""), "and it says which part of the second screen is this game's");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "'-WindowSlot', $slot, '-WindowsTogether'"), "and the pair gives each game its own part");
	Check(Has(ReadSourceFile("avpx/platform/windows/win_proj.cpp"), "Hudson_PlaceTheWindow(&startLeft, &startTop, &startWidth, &startHeight);"), "a run's window starts where it's going to stay");
	Check(Has(ReadSourceFile("avpx/platform/windows/win_proj.cpp"), "if (WindowMode == WindowModeSubWindow && !Hudson_PlaceTheWindow(&left, &top, &wide, &tall) && WindowSlot_Last(&slot))"),
		"and the game's own sizing doesn't send it back to the main screen: a run places its window before -windowed's slot is asked");
	Check(Has(ReadSourceFile("avpx/platform/windows/win_proj.cpp"), "::SetWindowPos(hWndMain, 0, left, top, wide, tall, howToSize)"), "which is what it uses to size it");
	Check(Has(ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp"), "Hudson_SayWhereTheWindowWent();"), "the log says where it went");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "if ($Look) { $words += @('-Look', $Look) }"), "and the pair passes it on");
	Check(Has(Between(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "static void Hudson_FaceThePlace(PLAYER_STATUS *status, VECTORCH const &middle)\n{", "\n}\n"), "aimedThisFrame = true;"), "a fight's own aim stops the look on that frame");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "Hudson_LookAtWhatMatters(status, me, other);"), "the look runs on each frame of a pair");
	Check(ComesBefore(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (Hudson_SmokeTest(status, me, other, now))", "Hudson_Siege(status, me, other, now);"), "a siege waits for the smoke test");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if ((!nearest || distance < nearestDistance) && Hudson_WayIsClear(me, block))"), "a siege only fires at what he can really see");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "(needsView && !Hudson_WayIsClearTo(me, place, NULL))"), "and enemies in the players' own room are only made where they can be seen coming");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (isHost && room && now >= nextEnemy && close < kMostAtOnce)"), "and the level's own, a long way off, don't stop them being made");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "(isHost ? 0 : kHostBehindTheJoiner)"), "and the joiner stands behind the host");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "Marine_GuardAndFace(made, &lookingAt);"), "the friendly marines stand on guard");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "predator->CloakStatus = PCLOAK_Activating;"), "a predator starts cloaked");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_facehugger.cpp"), "sbPtr->maintainVisibility = 1;"), "and a new facehugger can get a body");
	Check(Has(ReadSourceFile("avpx/game/levels/env_info.cpp"), "Hudson_IsASiege() ? Hudson_Environment() : Campaign_Environment"), "a siege loads the level its run named");
	Check(Has(ReadSourceFile("avpx/game/menus/menus.cpp"), "if (Hudson_IsASiege() && netGameData.coopCampaign == kCampaignNone)"), "and plays it the way a campaign is played");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Siege) { $arguments += \" siege=$Siege\" }"), "the script can ask for a siege");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($SiegeFrom) { $arguments += \" siegefrom=$SiegeFrom\" }"), "and say where its enemies come from");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "if ($SiegeFrom) { $words += @('-SiegeFrom', $SiegeFrom) }"), "and the pair passes that on");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "$SiegeFrom = 'canyon_01'"), "the Stranded test is one word");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "$SiegeFar = 'canyon_02'"), "and its xenoborgs start round the canyon's corner");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (Hudson_OneOfOursIsInTheWay(me, nearest))"), "a siege's players don't fire through one of their own");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (off < kNearTheLine && off > -kNearTheLine)"), "or close past one of them, nearer than the target");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "Hudson_SiegeTheFinale(me)"), "and the run ends with a ring of facehuggers");
	Check(!Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "siege: the picture for clock"), "a siege takes no pictures during the fight, which stopped the game each time");
	Check(Has(ReadSourceFile("avpx/game/weapons/weapons.cpp"), "return;\n\t\t}\n\n\t\t// A test run's siege: its players can't be hurt even while they fire, which ends the protection above. Outside one this is always false.\n\t\tif (Hudson_SiegeTurnsAwayHit(sbPtr, damage, multiple))\n\t\t{\n\t\t\treturn;"), "a blow on a whole player is turned away in a siege");
	Check(Has(ReadSourceFile("avpx/game/weapons/weapons.cpp"), "if (Hudson_SiegeTurnsAwayHit(sbPtr, damage, multiple))\n\t\t{\n\t\t\treturn(NULL);"), "and so is one on a part of him");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (!HudsonRunIsOn || !HudsonPlan_PlayersCannotDie(plan) || !player || !damage)"), "and only in a run, whose plan says so");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "Hudson_SiegeSayWhatWasTurnedAway();"), "and every blow turned away is logged");
	// six places a siege makes something, and the one cloaked Predator cloak= makes (Hudson_MakeACloakedPredatorAhead, added 2026-12-15): all of them put on a floor the game can find, each with its answer used
	Check(CountOf(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "Hudson_SiegePutOnTheFloor(&place, me)") == 7, "everything a siege makes, and the cloaked Predator cloak= makes, is put on a floor the game can find");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (!LOS_ObjectHitPtr || LOS_Lambda > kLookFromAbove + kLookBelow)"), "and nothing is made where there is none");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (maxstblocks - NumActiveStBlocks < kBlocksKeptFree)"), "which leaves the level room for everything else");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "kHudsonBotFightXenoborg)\n\t\t{\n\t\t\tCreateXenoborg(&place, 0);\n\t\t\tHudson_SiegeWakeTheXenoborgAt(place);"), "and a xenoborg the siege makes starts waking");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($SiegeFar) { $arguments += \" siegefar=$SiegeFar\" }"), "the script can say where xenoborgs come from");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "if ($SiegeFar) { $words += @('-SiegeFar', $SiegeFar) }"), "and the pair passes it on");
	Check(Has(ReadSourceFile("avpx/game/weapons/weapons.cpp"), "GLOBALASSERT(damage);\n\n\t// A test run notes what hit what. Outside one this does nothing.\n\tHudson_NoteDamage(sbPtr, damage->Id);"), "a blow on a whole thing is noted");
	Check(Has(ReadSourceFile("avpx/game/weapons/weapons.cpp"), "frag=NULL;\n\n\t// A test run notes what hit what. Outside one this does nothing.\n\tHudson_NoteDamage(sbPtr, damage->Id);"), "and so is a blow on a part of one");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "void Hudson_NoteDamage(STRATEGYBLOCK *target, int ammunition)\n{\n\tif (!HudsonRunIsOn)\n\t{\n\t\treturn;")
		&& Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "\tif (!plan.siegeRoom[0] || !target ||"), "and the note does nothing outside a run, and its siege part nothing outside a siege");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "ForceLoad_Hugger = TRUE;"), "a siege loads the facehugger's model");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "ForceLoad_SentryGun = TRUE;"), "and the sentry gun's");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "CreateSentrygun(&place, 0);"), "and the host makes the guns");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (count == marines)"), "and the players leave the friendly marines alone");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "if ($Siege) { $words += @('-Siege', $Siege) }"), "and the pair passes it on");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (Hudson_SmokeTest(status, me, other, now))"), "the smoke test comes before anything else a pair run does");
	Check(ComesBefore(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (Hudson_SmokeTest(status, me, other, now))", "Hudson_NetBotFight(status, other);\n\t}\n\n\tif (plan.killKind"), "before a fight, too");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (plan.netMode != kHudsonNetNone && !smokeIsOver)"), "and before he dies, if a run wants him to");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "smoke=failed: the run ended before it was done"), "a run that never got that far doesn't pass");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "'smoke: failed: this run wrote nothing about it'"), "run.txt says so when a game wrote nothing");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "$lines += \"smoke_$game=$verdict\""), "the pair's record says how each game's went");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "if ($smokeFailed) { exit 111 }"), "and a failed one is a failed pair");
	{
		std::string const frames = Between(hudson, "void Hudson_EndOfFrame()", "void Hudson_StopIfTheGameWantsToAsk");
		std::string const lampScript = ReadSourceFile("tools/hudson/run-hudson.ps1");
		std::string const comparing = ReadSourceFile("tools/hudson/compare-pictures.ps1");

		Check(Has(frames, "bool const wanted = plan.lampOn || (plan.lampBlink && (Platform_TickCount() / 1500) % 2 == 0);\n\n\t\tif (wanted != ShoulderLamp_IsOn())\n\t\t{\n\t\t\tShoulderLamp_Toggle();"), "a run switches the lamp through the same call as the key");
		Check(Has(frames, "ShoulderLamp_SetRealLightWanted(plan.lampReal);"), "and asks for the real light");
		Check(Has(frames, "if (plan.lampWide)\n\t\t{\n\t\t\tShoulderLamp_SetPlaceFromEyes(kHudsonLampWideAcross, kHudsonLampWideUp, 0.0f);"), "and moves it");
		Check(Has(hudson, "\"lamp=%s lamp_kind=%s lamp_at=%s lamp_frames=%ld lamp_real_frames=%ld lamp_size=%d.%02d\\n\""), "the result always says whether a run had the lamp");
		{
			std::string const shapes = ReadSourceFile("avpx/renderer/shared/kshape.cpp");
			std::string const noting = Between(shapes, "void ShadowLights_NoteFrame(int frame, int passes, float milliseconds)", "// The same numbers, for a Hudson run's result.");
			std::string const forResult = Between(shapes, "void ShadowLights_ForTheResult(char *line, int size)", "// Two lines for each report");
			std::string const resultLines = Between(hudson, "static void WriteResult(const char *howItEnded, int code)", "// A run that finished is no error,");

			Check(Has(resultLines, "ShadowLights_ForTheResult(shadowLights, (int)sizeof(shadowLights));\n\t\tfprintf(file, \"%s\\n\", shadowLights);"), "the result always gives the most shadow lights there have been");
			Check(Has(forResult, "shadow_light_frames=%d") && ComesBefore(forResult, "shadow_light_frames=%d", "most_in_reach=%d"), "with how many frames that's from, first, because none and no shadow pass would read the same");
			Check(Has(forResult, "most_steady=%d most_brief=%d") && Has(forResult, "allowed_steady=%d allowed_brief=%d"), "and steady and brief apart, with what's allowed");
			Check(Has(forResult, "most_shadow_passes=%d most_shadow_ms=%.1f"), "and what the shadow passes cost");
			Check(Has(forResult, "most_in_reach_room=%s\"") && Has(forResult, "line[size - 1] = 0;"), "and the room, last because it's a name, and the line always ends");
			Check(Has(noting, "framesNoted++;"), "the frames are counted");
			Check(Has(noting, "(lightsThisFrame.steadyChosen > mostSteady) ? lightsThisFrame.steadyChosen : mostSteady") && Has(noting, "(lightsThisFrame.briefChosen > mostBrief) ? lightsThisFrame.briefChosen : mostBrief"), "and the most steady and brief are kept apart");
		}
		Check(Has(lampScript, "if ($Lamp) { $arguments += \" lamp=$Lamp\" }") && Has(lampScript, "if ($LampKind) { $arguments += \" lampkind=$LampKind\" }") && Has(lampScript, "if ($LampAt) { $arguments += \" lampat=$LampAt\" }"), "the script can ask for all of it");
		Check(Has(comparing, "'(^| )lamp=(on|blink)( |$)'") && ComesBefore(comparing, "'(^| )lamp=(on|blink)( |$)'", "$folder = Join-Path $runFolderHere 'pictures'"), "and comparing pictures refuses a run that had the lamp on, because it flickers, so no two pictures of it match");
	}
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=video", &plan) == 0 && plan.recordVideo && !plan.breakVideo && !plan.pictures, "record=video asks for a film, and nothing else");
	Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && plan.netMode == kHudsonNetNone, "a run isn't a network game unless it says");
	Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared net=host", &plan) == 0 && plan.netMode == kHudsonNetHost, "net=host is the host");
	Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared net=join", &plan) == 0 && plan.netMode == kHudsonNetJoin, "net=join is the other one");
	{
		std::string const networking = ReadSourceFile("avpx/engine/network/networking.cpp");
		std::string const hudsonFile = ReadSourceFile("avpx/testing/hudson/hudson.cpp");
		std::string const pairScript = ReadSourceFile("tools/hudson/run-net-pair.ps1");
		std::string const oneRun = ReadSourceFile("tools/hudson/run-hudson.ps1");
		std::string const menusFile = ReadSourceFile("avpx/game/menus/menus.cpp");
		std::string const winmainFile = ReadSourceFile("avpx/game/main/winmain.cpp");

		Check(ComesBefore(hudsonFile, "NetLoopbackOnly = true;", "void Hudson_EndOfFrame") && ComesBefore(winmainFile, "Hudson_CheckBeforeStarting();", "Net_Initialise();"), "a run with net= says it's loopback only before the game's networking starts");
		Check(Has(networking, "if (NetLoopbackOnly)\n\t\t\t{\n\t\t\t\tLoopbackOnlyAddress(&ServerAddress);") && Has(networking, "static void LoopbackOnlyAddress(ENetAddress *address)\n{\n\tenet_address_set_host_ip(address, \"127.0.0.1\");"),
			"the host then has this machine's own address (or, given one relay beyond it, this machine's address towards that relay)");
		Check(Has(networking, "LoopbackOnlyAddress(&ourAddress);\n\tourAddress.port = 0;") && Has(networking, "host = Net_MakeENetHost(NetLoopbackOnly ? &ourAddress : NULL, 1,"),
			"and the client too, on any free port, because the host has the game's port");
		Check(Has(networking, "&& mine.host != ENET_HOST_ANY && mine.host != ENET_HOST_BROADCAST)\n\t\t\t{\n\t\t\t\tremoteRelayRoute = mine.host;"),
			"server #14 beyond this machine: the address towards the one relay is a real one of this machine's, never 0.0.0.0");
		Check(Has(networking, "if (OnTheRemoteRoute(on->address) && on->receivedAddress.host != remoteRelayAddress)\n\t{\n\t\trelayStrangersDropped++;\n\t\treturn 1;"),
			"and every socket there drops whatever isn't from that relay, before ENet reads it");
		// Modified 2026-11-09 by Melanikus for the AvP port (Fifth, merging Fourth's presses): unless the run answers as a player does (answer=)
		Check(Has(hudsonFile, "\t\t// A run is a test with nobody at the host to answer, so the host lets every joiner in without asking (the request to join, version 114).")
			&& Has(hudsonFile, "\t\tNet_LetEveryJoinerIn(plan.answerPress == kHudsonAnswerNone);")
			&& ComesBefore(hudsonFile, "NetLoopbackOnly = true;", "\t\tNet_LetEveryJoinerIn(plan.answerPress == kHudsonAnswerNone);"),
			"a run's host lets every joiner in without asking, as nobody is there to answer, unless the run answers as a player does (answer=)");
		Check(Has(hudsonFile, "if (plan.remoteRelay[0] && !Net_AllowOneRemoteRelay(plan.remoteRelay))") && Has(hudsonFile, "fprintf(file, \"remote_relay_address=%u.%u.%u.%u\\n\""),
			"remoterelay= goes to the networking code, and the result says which one address it let through");
		Check(Has(networking, "if (!SessionData[sessionNumber].throughRelay)\n\t{\n\t\tjoinRefusedWhy = kNotThroughTheList;") && !Has(networking, "Net_ConnectToThisMachine("),
			"and it joins no game but one through the relay, as a player does: there's no plain join, to this machine or anywhere");
		Check(Has(networking, "if (NetLoopbackOnly && !IsThisMachinesOwnAddress(address) && !TheRemoteRelay(address))\n\t{\n\t\tLogString(\"net: a Hudson run with net= uses only a relay on this machine, so a relay elsewhere is left out\");\n\t\treturn false;"),
			"and, through the relay (hosting or joining), it uses only a relay on this machine, or the one beyond it the run was given by its address, checked before anything is sent to one");
		Check(!Has(networking, "broadcastSocket") && !Has(networking, "AskAboutGames(") && !Has(networking, "NetLoopbackSearch"),
			"and there's no socket for finding games at all, for a run or a player: nothing on this network is asked or answered");
		Check(Has(networking, "\treturn (address & 0xFF) == 127;"), "this machine's own addresses are the 127 ones");
		Check(Has(networking, "LogString(\"net: \" + sstream.str());") && Has(networking, "arrived << \"net: message \" << messagesArrived << \" arrived, \" << dataSize << \" bytes\";") && Has(networking, "LogString(\"net: the other player has left\");"),
			"a run's log says who joins, by connection number and never an address, what arrives, and who leaves");
		Check(Has(networking, "bool NetLoopbackOnly = false;"), "and an ordinary game doesn't get any of that");
		Check(hudsonFile.find("NetLoopbackOnly = true;") == hudsonFile.rfind("NetLoopbackOnly = true;") && !Has(networking, "NetLoopbackOnly = true;") && !Has(menusFile, "NetLoopbackOnly ="), "and only a run with net= can change that");
		Check(Has(hudsonFile, "if (plan.netMode != kHudsonNetNone)\n\t{\n\t\tNetLoopbackOnly = true;\n\n\t\tif (MultiplayerEpisodeForEnvironment(environment) < 0 && !plan.coop)"), "and a level that isn't on the multiplayer list is refused");
		Check(Has(hudsonFile, "\"net=%s net_stage=%s\\n\""), "the result says how far it got");
		Check(Has(menusFile, "if (Hudson_NetIsOn())\n\t{\n\t\tStartNetworkGameForHudsonRun();"), "the menus' part goes this way");
		Check(Has(menusFile, "Hudson_NetStopBecause(\"the client connected, and the host never told it who it is\");"), "a join that stops says where");
		Check(Has(pairScript, "$thisMachine = '^(127\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}|::1|::ffff:127\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3})$'"),
			"the pair script looks at what each game really has open (this machine is 127.anything, ::1, or ::ffff:127.anything)");
		Check(Has(pairScript, "Off = (Test-SocketIsOffThisMachine 'udp' '' \"$($_.LocalAddress)\" '' '' $remoteRelayAddress $remoteRelayRoute)")
			&& Has(pairScript, "Off = (Test-SocketIsOffThisMachine 'tcp' \"$($_.State)\" \"$($_.LocalAddress)\" \"$($_.RemoteAddress)\" \"$($_.RemotePort)\" $remoteRelayAddress $remoteRelayRoute)"),
			"every UDP and TCP socket goes through the watch's one rule");
		// Server #14 beyond this machine (-RemoteRelay): exactly the games' UDP on this machine's address towards the one relay, and HTTPS to that relay's own address
		Check(Has(pairScript, "if ($protocol -eq 'udp' -and $localAddress -eq $allowedRoute)") && Has(pairScript, "if ($protocol -eq 'tcp' -and $state -ne 'Listen' -and $remoteAddress -eq $allowedRelay -and $remotePort -eq '443')"),
			"with -RemoteRelay, the watch lets through only the games' UDP on the way to that relay, and HTTPS to the relay itself");
		// Modified 2026-11-10 by Melanikus for the AvP port (#175): the relay is given by its address, its servers.cfg line's, never a name
		Check(Has(pairScript, "    $remoteRelayAddress = $RemoteRelay\n") && !Has(pairScript, "GetHostAddresses") && !Has(pairScript, "Resolve-DnsName")
			&& Has(pairScript, "if ($RemoteRelay) { $lines += @(\"remote_relay=$RemoteRelay\", \"remote_relay_address=$remoteRelayAddress\", \"remote_relay_route=$remoteRelayRoute\") }"),
			"whose address is given, as its servers.cfg line has it, so nothing is looked up, and goes in the record with this machine's address towards it");
		Check(Has(pairScript, "@('udp', '', $exampleRoute, '', '', $false)") && Has(pairScript, "@('tcp', 'Established', $exampleRoute, $exampleRelay, '8443', $true)")
			&& Has(pairScript, "@('tcp', 'Established', $exampleRoute, '203.0.113.51', '443', $true)") && Has(pairScript, "@('tcp', 'Listen', $exampleRoute, '0.0.0.0', '0', $true)"),
			"and -CheckTheWatch tries that too: the relay's HTTPS and the games' UDP on the way to it are fine, and another port, another machine or a listener is a finding");
		Check(Has(oneRun, "if ($RemoteRelay -and $Net) { $arguments += \" remoterelay=$RemoteRelay\" }") && Has(oneRun, "$serversRefusal = if ($ShippedServers) { Get-HudsonShippedServersRefusal $folder $ServersSha $RemoteRelay } else { Set-HudsonServersFile $folder $ServersLine }\nif ($serversRefusal) { Stop-Here $serversRefusal }")
			&& ComesBefore(oneRun, "$serversRefusal = if ($ShippedServers) { Get-HudsonShippedServersRefusal $folder $ServersSha $RemoteRelay } else { Set-HudsonServersFile $folder $ServersLine }", "$process = Start-Process -FilePath $exePath"),
			"and each game is told the relay's address (remoterelay=, which Hudson takes only with net=, so an -Access run has the list alone), and has the server's one line in its servers.cfg before it starts");
		// Added 2026-11-09 by Melanikus (Fifth) for the AvP port: a pair through the relay. The joiner is the second copy (before -hudson, as
		// the game's own switches go), so the two have their own identity each. Modified 2026-11-10 by Melanikus for the AvP port (#175 PR 3a):
		// -NetV2 and the game's -netv2 went with the v2 draft's switch, as every relay game is version 2
		Check(!Has(oneRun, "NetV2") && !Has(oneRun, "-netv2") && Has(oneRun, "if ($SecondCopy) { $relaySwitch += ' -secondcopy' }")
			&& ComesBefore(oneRun, "if ($SecondCopy) { $relaySwitch += ' -secondcopy' }", "$arguments = \"-dev -statusoff$staticSwitches$tryingOut$alienWaysSwitch$relaySwitch -hudson"),
			"SOURCE: -SecondCopy is the game's own switch, -secondcopy, before -hudson, and there's no -NetV2 any more");
		// Modified 2026-11-10 by Melanikus for the AvP port (#175): the server is the run's one servers.cfg line, so no relay setting is written
		Check(!Has(oneRun, "RelayKey = ") && !Has(oneRun, "RelayServer = ") && !Has(oneRun, "RelayListPin = ") && !Has(oneRun, "[Network]")
			&& Has(oneRun, "'HudsonRun\\My Games\\Aliens versus Predator (second copy)'"),
			"SOURCE: no relay setting goes in the run's settings, and the second copy's files are read from its own folder");
		Check(Has(oneRun, "if ($Relay -and -not $ServersLine -and -not $ShippedServers) { Stop-Here") && Has(pairScript, "if ($Relay -and $word -eq 'join') { $words += '-SecondCopy' }")
			&& Has(pairScript, "$said = Get-HudsonServersLineRefusal $case[0] $case[1]") && Has(pairScript, "$said = Get-HudsonRemoteRelayRefusal $case[0]"),
			"SOURCE: -Relay needs the server's line, the pair's joiner is always the second copy, and -CheckTheWatch tries every refusal of -RemoteRelay and -ServersLine");
		// Added 2026-11-10 by Melanikus for the AvP port (#175): a run writes servers.cfg only into a copy made for Hudson's runs (PO's
		// condition), never through a link or over a file it didn't write, and the tests workflow runs -CheckTheWatch, which tries it all
		{
			std::string const relayWords = ReadSourceFile("tools/hudson/relay-words.ps1");
			std::string const testsWorkflow = ReadSourceFile(".github/workflows/tests.yml");
			Check(Has(relayWords, "if (-not (Test-Path -LiteralPath $mark -PathType Leaf)) { return") && Has(relayWords, "$copyRefusal = Get-HudsonRunCopyRefusal $folder\n        if ($copyRefusal) { return $copyRefusal }")
				&& Has(relayWords, "if ($place.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { return")
				&& Has(relayWords, "if (Test-HudsonServersTextNamesAServer $text) { return"),
				"SOURCE: a run writes servers.cfg only into a copy with the mark beside bin, with no link on the way, and never over a file naming a server that it didn't write");
			Check(Has(testsWorkflow, "        shell: powershell\n        run: ./tools/hudson/run-net-pair.ps1 -CheckTheWatch"),
				"SOURCE: the tests workflow runs -CheckTheWatch, which tries the words and the servers.cfg a run writes");
		}
		Check(Has(pairScript, "if ($protocol -eq 'tcp' -and $state -ne 'Listen')\n    {\n        return $remoteAddress -notmatch $thisMachine\n    }\n\n    return $localAddress -notmatch $thisMachine"),
			"a TCP connection the game made is judged by its far end, and UDP and a TCP listener by their own address (server #14: the relays' list's HTTPS shows :: while it's connecting)");
		Check(Has(pairScript, "$noAddress = '^(0\\.0\\.0\\.0|::)$'") && Has(pairScript, "if ($protocol -eq 'tcp' -and $state -eq 'Bound' -and $remoteAddress -match $noAddress)\n    {\n        return $false\n    }"),
			"and a TCP socket only bound, with no far end yet, is fine, because it can't take a connection (server #14's second run: the same HTTPS socket, the moment before it connects)");
		Check(Has(pairScript, "@('tcp', 'SynSent', '::', '::1', $false)") && Has(pairScript, "@('tcp', 'Bound', '::', '::', $false)") && Has(pairScript, "@('udp', '', '0.0.0.0', '', $true)") && Has(pairScript, "@('tcp', 'Listen', '::', '::', $true)")
			&& Has(pairScript, "@('tcp', 'SynSent', '0.0.0.0', '203.0.113.7', $true)") && Has(pairScript, "@('tcp', 'Bound', '::', '203.0.113.7', $true)"),
			"and -CheckTheWatch tries the rule on both sides: a connection to this machine and a socket only bound are fine, and a UDP or TCP socket open to every network, or a connection to another machine, is a finding");
		Check(Has(pairScript, "if ($word -eq 'host' -and $HostSpareSeconds -gt 0)\n    {\n        $thisFrames = $Frames + $HostSpareSeconds * $(if ($Uncapped) { 300 } else { $Fps })\n        $thisSeconds = $Seconds + $HostSpareSeconds")
			&& Has(pairScript, "'-Frames', $thisFrames, '-Seconds', $thisSeconds"),
			"the pair's host plays longer than its joiner, so the joiner ends its own run and isn't ended by the host leaving (server #14: exit 37)");
		Check(Has(pairScript, "exit 110") && Has(pairScript, "Stop-TheGames\n    $lines += @($offTheMachine"), "and ends both if anything is off this machine");
		Check(Has(pairScript, "Get-Process -Name 'claude'"), "and won't start with nobody here");
		Check(ComesBefore(pairScript, "$rulesBefore = @(Get-FirewallRulesForThese)", "$hostRun = Start-OneRun") && Has(pairScript, "$rulesAfter = @(Get-FirewallRulesForThese)"), "and compares the firewall's rules before and after");
		Check(Has(pairScript, "$hostFull -eq $joinFull") && Has(pairScript, "$hostFull -match 'steamapps' -or $joinFull -match 'steamapps'"), "and needs two folders, neither of them Steam's");
		Check(Has(oneRun, "-and -not ($partner -and $_.Path -like \"$partner\\*\")"), "a run only ever starts alongside that one other folder's game");
		Check(Has(oneRun, "if ($Net) { $arguments += \" net=$Net\" }"), "and the script can ask for net=");
		Check(Has(oneRun, "if ($Net -and -not $WhileInUse) { Stop-Here"), "and only with -WhileInUse");
	}
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=video break=video", &plan) == 0 && plan.recordVideo && plan.breakVideo && !plan.breakPrisms, "break=video breaks the film on purpose");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared break=video", &plan) == 0 && plan.recordVideo && plan.breakVideo, "and it doesn't have to ask for the film, because the run has one anyway");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared", &plan) == 0 && plan.recordVideo && !plan.pictures, "a run that shares the machine films itself, without asking");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=numbers", &plan) == 0 && !plan.recordVideo, "and record=numbers says not to");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared film=no", &plan) == 0 && !plan.recordVideo, "and so does film=no");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=numbers film=no", &plan) == 0 && !plan.recordVideo, "and saying it both ways is fine");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=pictures", &plan) == 0 && plan.recordVideo && plan.pictures, "a run with pictures keeps a film as well");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=pictures film=no", &plan) == 0 && !plan.recordVideo && plan.pictures, "unless it says not to, and it still has its pictures");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared lighting=relief vision=check", &plan) == 0 && plan.recordVideo, "a run that checks what's drawn films too, because a film only reads it");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=pictures compare=relief", &plan) == 0 && plan.recordVideo, "and so does one that compares pictures");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1", &plan) == 0 && !plan.recordVideo, "a run that measures time has no film");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=alone", &plan) == 0 && !plan.recordVideo, "whichever way it says so");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 record=pictures", &plan) == 0 && !plan.recordVideo && plan.pictures, "not even one with pictures");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=alone film=no", &plan) == 0 && !plan.recordVideo, "and it can say so, which changes nothing");
	// film=menus (added 2026-11-10 by Melanikus (Third) for the AvP port): a film that starts at the menus, which is still a film
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared film=menus", &plan) == 0 && plan.recordVideo && plan.filmMenus && plan.pageHoldSeconds == 0,
		"film=menus: a run that shares the machine films from the menus on, holding no page unless asked");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=video film=menus", &plan) == 0 && plan.recordVideo && plan.filmMenus,
		"and record=video agrees with it, since both ask for a film");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared record=pictures film=menus", &plan) == 0 && plan.recordVideo && plan.filmMenus && plan.pictures,
		"and a run with pictures keeps them");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared film=menus pagehold=1", &plan) == 0 && plan.pageHoldSeconds == 1, "pagehold= from 1");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared film=menus pagehold=10", &plan) == 0 && plan.pageHoldSeconds == 10, "to 10 seconds");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 machine=shared", &plan) == 0 && !plan.filmMenus && plan.pageHoldSeconds == 0,
		"and a run that doesn't ask has its film from the level, as before");
	{
		// SOURCE: where film=menus changes the film (hudson.cpp), and the clip's name (hudson_video.cpp)
		std::string const taking = Between(hudson, "static void TakeVideoFrame()", "// The other game of the pair starts once this file is there");
		std::string const page = Between(hudson, "void Hudson_SaveThePage(const char *name)", "// ---- The presses a player makes");
		std::string const cut = Between(hudson, "static bool CutTheFilm(const char *step, D3DSURFACE_DESC *filmSize)", "static void TakeVideoFrame()");
		std::string const naming = Between(hudson, "static void NameTheClip(const char *step)", "static bool CutTheFilm(");
		std::string const menusFrame = Between(ReadSourceFile("avpx/game/menus/menus.cpp"), "static void MenuFrameForARun(const char *picture, bool holdFirst = true)", "CheckForWindowsMessages();");

		Check(Has(taking, "if (framesDone < 1 && !plan.filmMenus)\n\t{\n\t\treturn;"), "SOURCE: a film starts at the level, unless film=menus starts it at the first frame drawn");
		Check(Has(taking, "if (plan.filmMenus && framesDone >= 1 && !levelClipCut)") && Has(taking, "CutTheFilm(\"before-level\", &filmSize)"),
			"SOURCE: with film=menus the level's first frame ends the menus' clip");
		Check(ComesBefore(taking, "GiveTheFilmThisFrame(filmSize, seconds);", "if (clipEndsAt[0])"), "SOURCE: a picture's clip ends after the frames up to it are in it");
		Check(Has(page, "if (plan.filmMenus && plan.recordVideo)\n\t{\n\t\t_snprintf(clipEndsAt, sizeof(clipEndsAt) - 1, \"%s\", name);"),
			"SOURCE: and only a picture of the menus ends a clip, only with film=menus");
		Check(Has(cut, "if (!facts.started || facts.written == 0)\n\t{\n\t\treturn false;"), "SOURCE: a clip with nothing in it isn't cut, so no clip is empty");
		Check(Has(cut, "HudsonVideoWriter_Finish(kHudsonVideoCutWaitMilliseconds);") && Has(cut, "if (!facts.finishedInTime)\n\t{\n\t\tfilmGivenUp = true;"),
			"SOURCE: a cut waits a little for the clip to be finished, and one that isn't ends the run's film there, as the writer can't start again");
		Check(ComesBefore(cut, "NameTheClip(step);", "StartTheVideo(filmSize);"), "SOURCE: the clip is named before the next one starts");
		Check(Has(naming, "!HudsonVideo_ClipName(videoName, step, clipName, sizeof(clipName))") && Has(naming, "if (!MoveFileA("),
			"SOURCE: its name is made by the checked rule, and MoveFileA never replaces a file that's there");
		Check(Has(naming, "memcpy(videoName, clipName, clipLength);\n\tvideoName[clipLength] = 0;"),
			"SOURCE: the new name is copied by its letters, then ended with a 0 of its own, so the film's name is always ended");
		Check(Has(hudson, "_snprintf(videoName, sizeof(videoName) - 1, \"hudson-video-%s-clip%02d\" kFilmFileEnd, filmStamp, clipNumber);"),
			"SOURCE: each clip has its own number, so none has another's name even if it can't be renamed");
		Check(Has(hudson, "if (copy && (copySize.Width != filmSize.Width || copySize.Height != filmSize.Height || copySize.Format != filmSize.Format))"),
			"SOURCE: a clip of another size gets a copy of its own size");
		Check(Has(menusFrame, "if (picture && holdFirst && Hudson_PageHoldSeconds() > 0)"), "SOURCE: pagehold= holds a page to be pictured first");
		Check(Has(ReadSourceFile("avpx/game/menus/menus.cpp"), "MenuFrameForARun(picture, !letIn);"), "SOURCE: but never the joiner's let in, which the host is waiting on");
		Check(Has(hudson, "return (HudsonRunIsOn && plan.filmMenus) ? plan.pageHoldSeconds : 0;"), "SOURCE: and only in a run with film=menus");
	}
	{
		// SOURCE: yespage= and hostrow= (added 2026-11-10 by Melanikus (Third) for the AvP port, for the owner's rehearsal of beta.2's
		// screens). The yes a Hudson run gives on the page holds for that run alone, never in this PC's servers-trusted.cfg (PO's ruling)
		std::string const list = ReadSourceFile("avpx/engine/network/relay_list.cpp");
		std::string const agreed = Between(list, "bool TheLineIsAgreed(const ServersCfgServer &line)", "bool Start(void)");
		// (Modified 2026-11-11 by Melanikus for the AvP port, one model for every line: the run's Yes is each line's own, by its hash)
		std::string const agreeing = Between(list, "bool RelayList_AgreeToTheLineAt(int place)", "int RelayList_LineCount(void)");
		Check(Has(agreed, "if (HudsonRunIsOn)\n\t\t{\n\t\t\tuint8_t runHash[kServersTrustHashBytes];\n\t\t\treturn !hudsonRunShowsTheYesPage || "
			"(LineHash(line, runHash) && ServersTrust_Has(hudsonRunYeses, runHash));\n\t\t}"),
			"SOURCE: yespage=: a Hudson run's line is agreed at once, unless it asked for the yes page, and then only after its own Yes to that line");
		std::string const runsYes = Between(agreeing, "if (HudsonRunIsOn)\n\t{", "\telse\n\t{");
		std::string const playersYes = Between(agreeing, "\telse\n\t{", "// The list may have started");
		Check(Has(runsYes, "ServersTrust_Add(&hudsonRunYeses, hash);") && !Has(runsYes, "&yeses") && !Has(runsYes, "ServersYesStore_Keep") &&
			Has(playersYes, "ServersTrust_Add(&yeses, hash);") && Has(playersYes, "ServersYesStore_Keep(yeses)") &&
			CountOf(list, "ServersYesStore_Keep(") == 1 && CountOf(list, "ServersTrust_Add(&hudsonRunYeses, hash);") == 1,
			"SOURCE: and that Yes holds for the run alone: it goes into the run's own yeses, never the kept ones, so servers-trusted.cfg never gets it");
		Check(Has(list, "void HudsonTest_RelayListShowsTheYesPage(void)\n{\n\thudsonRunShowsTheYesPage = true;\n}") && CountOf(list, "hudsonRunShowsTheYesPage = true;") == 1
			&& Has(list, "bool hudsonRunShowsTheYesPage = false;") && Has(list, "ServersTrustYeses hudsonRunYeses = {};"),
			"SOURCE: both start off (false, and no yes), and the page's flag is set in one place only");
		Check(ComesBefore(hudson, "if (refusalFromReading)\n\t{\n\t\tWriteResult(refusalFromReading, kHudsonExitBadArguments);",
			"if (plan.yesPage != kHudsonYesPageNone)\n\t{\n\t\tHudsonTest_RelayListShowsTheYesPage();\n\t}") && CountOf(hudson, "HudsonTest_RelayListShowsTheYesPage();") == 1,
			"SOURCE: the run asks for the page once, with yespage=, before the menus");
		std::string const menus = ReadSourceFile("avpx/game/menus/menus.cpp");
		std::string const access = Between(menus, "static void RunTheAccessPagesForHudson(void)", "static int StartLevelForHudsonRun(void)");
		// Modified 2026-11-11 by Melanikus for the AvP port (one model for every line): the Online page, then each line's own yes page, opened
		// from that line's row, pictured and its row pressed, before that line's row is pressed (modified 2026-12-03 for the AvP port,
		// version 118: that press asks every line again; it sent an access request)
		Check(ComesBefore(access, "PressTheRowForARun(AVPMENU_ELEMENT_GOTOMENU, AVPMENU_ONLINE, \"Online\")", "for (int place = 0; asAsked && place < lines; place++)")
			&& ComesBefore(access, "if (Hudson_YesPagePress() != kHudsonYesPageNone && OnlineLines_NeedsTheYes(place))", "AvPMenus.CurrentMenu == AVPMENU_SERVER_YES;")
			&& ComesBefore(access, "snprintf(picture, sizeof(picture), \"server-yes-%d.png\", place + 1);", "PressTheRowForARun(AVPMENU_ELEMENT_ONLINE_ACCESS, yes ? kServerYesRowYes : kServerYesRowNo,")
			&& ComesBefore(access, "kServerYesRowNo,", "\"a line's row, to ask every line again\""),
			"SOURCE: each line's yes page, opened from that line's row on the Online page, is pictured and its row pressed, before that line's row asks again");
		// access=newid made a new identity (added 2026-11-11); no identity is kept since version 118, so the run presses no such row, and
		// the page has none (modified 2026-12-03 for the AvP port)
		Check(!Has(access, "Make a new identity") && !Has(access, "OnlineLines_SaysTheNewIdentityWasMade") &&
			!Has(ReadSourceFile("avpx/testing/hudson/hudson_plan.h"), "kHudsonAccessNewId") && !Has(ReadSourceFile("avpx/testing/hudson/hudson_plan.cpp"), "newid") &&
			!Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "newid"),
			"SOURCE: no run makes a new identity: access= is request or check, and nothing presses Make a new identity");
		std::string const rows = Between(menus, "static bool HostThroughTheRowsForARun(int level)\n{", "extern void AvP_UpdateMenus(void)");
		Check(!Has(rows, "InteractWithMenuElement(AVPMENU_ELEMENT_INTERACTION_INCREASE);") && ComesBefore(rows, "MenuFrameForARun(\"multiplayer.png\");", "\"Start game\")")
			&& ComesBefore(rows, "\"Start game\")", "\"Start, to the species page\")") && ComesBefore(rows, "\"Start, to the species page\")", "PressTheRowForARun(AVPMENU_ELEMENT_STARTMPGAME, 0, \"Start\")"),
			"SOURCE: hostrow=: the Multiplayer page pictured (there's no Host row to move), then Start game, the species page and its Start row, pressed as a player does");
		Check(Has(rows, "MenuFrameForARun(picture, false);") && Has(rows, "picture = \"host-asking.png\";") && Has(rows, "noAnswer ? \"host-gaveup.png\" : \"host-failed.png\"")
			&& !Has(rows, "PressTheStartRowAgain") && !Has(rows, "Net_HostGame"),
			"SOURCE: and the server's wait is the page's own, pictured asking and giving up, with nothing pressed and nothing hosted but by the page");
		Check(Has(menus, "if (Hudson_NetIsHost() && Hudson_HostRow() != kHudsonHostRowNone)\n\t{")
			&& ComesBefore(menus, "if (!HostThroughTheRowsForARun(level))", "else if (Hudson_NetIsHost())\n\t{\n\t\t// -dev -relayhost"),
			"SOURCE: and a host with hostrow= hosts that way, never from the code");
		std::string const runScript = ReadSourceFile("tools/hudson/run-hudson.ps1");
		std::string const pairRun = ReadSourceFile("tools/hudson/run-net-pair.ps1");
		Check(Has(runScript, "if ($YesPage) { $arguments += \" yespage=$YesPage\" }") && Has(runScript, "if ($HostRow) { $arguments += \" hostrow=$HostRow\" }")
			&& Has(runScript, "elseif ($Net -eq 'host' -and $HostRow) { '' }") && Has(runScript, "elseif ($Net -eq 'host') { ' -relayhost' } else { ' -relayjoin' }") && !Has(runScript, "$Typed"),
			"SOURCE: run-hudson.ps1 asks for both, gives a host through the rows no host switch, and every joiner -relayjoin");
		Check(Has(pairRun, "if ($word -eq 'host' -and $HostRow) { $words += @('-HostRow', $HostRow) }")
			&& Has(pairRun, "if ($HostRow -and $HostRow -cnotmatch '\\A(online)\\z') { Stop-Here") && !Has(pairRun, "$Typed") && !Has(pairRun, "athome"),
			"SOURCE: run-net-pair.ps1 passes it to the host, online only, with no joiner by a typed address");
	}
	{
		// SOURCE: the host's "ready" for run-net-pair.ps1, which starts the joiner on it (added 2026-11-10 by Melanikus (Third) for the AvP
		// port). It's asked at the end of every frame (Hudson_TakePictureIfDue, from d3d_render.cpp), the menus' too, so it waits for a frame
		// of the level: before, a host through the Multiplayer page's rows wasn't listed yet when its joiner looked, and the joiner found
		// no game (the full-stack pair's step 3, 2026-11-10 23:13)
		std::string const ready = Between(hudson, "static void SayTheHostIsReady()", "Hudson_NetSay(\"the host is in its level, and answering\");");
		Check(Has(ready, "if (said || plan.netMode != kHudsonNetHost || framesDone < 1)\n\t{\n\t\treturn;\n\t}"),
			"SOURCE: the host says it's ready for its joiner only once it has drawn a frame of its level, never at the menus");
		Check(ComesBefore(hudson, "static void SayTheHostIsReady()", "void Hudson_TakePictureIfDue()") && Has(Between(hudson, "void Hudson_TakePictureIfDue()", "if (plan.recordVideo)"), "SayTheHostIsReady();"),
			"SOURCE: and it's asked every frame, where the frames of the menus come too");
	}
	// #198, a clean early stop (added 2026-11-10 by Melanikus (Third) for the AvP port): which hudson-stop files end a run
	Check(HudsonPlan_StopFileCounts(true, false, false, 100, 100), "#198: a plain hudson-stop written as the run started ends it");
	Check(HudsonPlan_StopFileCounts(true, false, false, 101, 100), "and so does one written after");
	Check(!HudsonPlan_StopFileCounts(false, false, false, 101, 100), "none there ends nothing");
	Check(!HudsonPlan_StopFileCounts(true, true, false, 101, 100), "a folder of that name doesn't");
	Check(!HudsonPlan_StopFileCounts(true, false, true, 101, 100), "nor a link, which could be anyone's file");
	Check(!HudsonPlan_StopFileCounts(true, false, false, 99, 100), "nor one older than the run, left from an earlier one");
	{
		std::string const watchdog = Between(hudson, "static unsigned __stdcall WatchdogThread(void *)", "void Hudson_ReadCommandLine(const char *commandLine)");
		std::string const looking = Between(hudson, "static bool AStopFileAsksToEnd()", "static unsigned __stdcall WatchdogThread(void *)");
		std::string const stopFile = ReadSourceFile("tools/hudson/stop-file.ps1");

		Check(Has(watchdog, "if (AStopFileAsksToEnd())\n\t\t\t{\n\t\t\t\tEndAtOnce(\"it was stopped by hand: a hudson-stop file asked it to end\", kHudsonExitStoppedByHand);"),
			"SOURCE: a stop file ends the run as its time limit does, through EndAtOnce, so the result is written and the film finished");
		Check(Has(Between(hudson, "static void EndAtOnce(const char *howItEnded, int code)", "TerminateProcess"), "WriteResult(howItEnded, code);"), "SOURCE: and EndAtOnce writes the result, which finishes the film, before the game ends");
		Check(Has(watchdog, "if (Platform_TickCount() - stopLookedAt >= 1000)"), "SOURCE: it's looked for once a second, not every turn");
		Check(Has(looking, "if (!folder || folder[0] == 0 || runStartedFileTime == 0)"), "SOURCE: and never before the run's start is known");
		Check(Has(looking, "GetFileAttributesExA((std::string(folder) + kHudsonStopFileName).c_str(), GetFileExInfoStandard, &file)") && !Has(looking, "CreateFile") && !Has(looking, "fopen"),
			"SOURCE: only its kind and date are read, in the run's own folder, never what's in it");
		Check(Has(looking, "(file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0") && Has(looking, "HudsonPlan_StopFileCounts(true, isFolder, isLink, writtenAt, runStartedFileTime)"),
			"SOURCE: and a link or a folder is told apart, and the rule above decides");
		Check(Has(hudson, "runStartedFileTime = ((long long)now.dwHighDateTime << 32) | now.dwLowDateTime;"), "SOURCE: the run's start is noted as Windows dates a file");
		Check(ComesBefore(stopFile, "if ($targets.Count -eq 0)", "[IO.File]::WriteAllText($stop, '')"), "SOURCE: stop-file.ps1 writes nothing until every folder on the way is looked at");
		Check(Has(ReadSourceFile("tools/hudson/stop-run.ps1"), ". (Join-Path $PSScriptRoot 'stop-file.ps1')"), "SOURCE: and stop-run.ps1 uses it, the one tests/hudson_clear_folder_test.ps1 tries");
		Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "  38       stopped by hand"), "SOURCE: run-hudson.ps1 says what exit 38 means");
	}
	{
		std::string const taking = Between(hudson, "void Hudson_TakePictureIfDue()", "if (visionIsDue)");
		std::string const ending = Between(hudson, "static void WriteResult(const char *howItEnded, int code)", "// A run that finished is no error,");
		std::string const scriptForFilm = ReadSourceFile("tools/hudson/run-hudson.ps1");
		std::string const writer = ReadSourceFile("avpx/testing/hudson/hudson_video_writer.cpp");

		Check(Has(taking, "if (plan.recordVideo)\n\t{\n\t\tTakeVideoFrame();"), "a film's pictures are only taken when the run has a film, and only in a run, because d3d_render.cpp only comes here in one");
		Check(Has(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"), "if (HudsonRunIsOn)\n\t\t{\n\t\t\tHudson_TakePictureIfDue();"), "and it only comes here in a run");
		Check(Has(ending, "if (plan.recordVideo)\n\t{\n\t\tFinishTheVideo(&videoFacts);"), "every way a run ends finishes the film");
		Check(ComesBefore(ending, "FinishTheVideo(&videoFacts);", "video_file=%s video_size=%dx%d video_frames=%ld video_dropped=%ld video_no_frame=%ld video_bytes=%lld video_stopped=%s video_grab_ms_average=%.2f video_grab_ms_worst=%.2f"), "before the result says what became of it");
		Check(Has(hudson, "HudsonVideoWriter_Finish(kHudsonVideoFinishWaitMilliseconds);"), "and it waits a limited time, so a stuck writer can't hold the end of a run up");
		Check(Has(hudson, "video: this is not a clean recording: %ld pictures were dropped") && Has(hudson, "if (facts->dropped > 0)\n\t{\n\t\t_snprintf"), "a film with pictures dropped says it isn't clean");
		Check(Has(hudson, "LogErrorString(std::string(\"video: \") + facts.why);"), "a film that stops says why, as an error");
		Check(Has(hudson, "plan.breakVideo ? kHudsonVideoBreakAtPicture : 0, kHudsonVideoMostBytes);"), "break=video reaches the writer, and every film has the size limit");
		Check(ComesBefore(Between(hudson, "static void TakeVideoFrame()", "void Hudson_TakePictureIfDue()"), "if (HudsonVideoWriter_WantsPictureFor(seconds))", "GiveTheFilmThisFrame(filmSize, seconds);"), "a frame is only read back if the film wants it");
		Check(Has(ending, "fprintf(file, \"film=%s\\n\", videoFacts.written > 0 ? (std::string(folder ? folder : \"\") + videoName).c_str() : \"none\");") && ComesBefore(ending, "FinishTheVideo(&videoFacts);", "\"film=%s\\n\""), "the result always says where the film is, or that there's none, once it's known");
		Check(Has(scriptForFilm, "$filmLine = if ($filmKept) { \"film=$filmKept\" } else { 'film=none' }") && Has(scriptForFilm, "if ($_ -like 'film=*') { $filmLine } else { $_ }"), "and the script changes that to where it really is");
		Check(ComesBefore(scriptForFilm, "$filmKept = Join-Path $kept $film.Name", "$filmLine = if ($filmKept)") && ComesBefore(scriptForFilm, "Copy-Item -LiteralPath $file -Destination $kept", "$filmLine = if ($filmKept)"), "after it's moved the film and copied the result");
		Check(Has(scriptForFilm, "if ($NoFilm) { $arguments += \" film=no\" }"), "it can say film=no");
		Check(Has(hudson, "video_grab_ms_average") && Has(hudson, "Reading a frame back from the card took %.2f ms on average"), "what it costs a frame goes in the result and the log");
		Check(Has(hudson, "size.Width != filmSize.Width || size.Height != filmSize.Height || size.Format != filmSize.Format"), "a screen that changes size can't be read into a film of another");
		Check(Has(writer, "LoadLibraryExA(\"mfplat.dll\", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)") && Has(writer, "LoadLibraryExA(\"mfreadwrite.dll\", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)"), "the video writer only comes from Windows' own folder, so a file planted beside the game can't be picked up");
		Check(!Has(ReadSourceFile("projects/windows/AvP.vcxproj"), "mfplat") && !Has(ReadSourceFile("projects/windows/AvP.vcxproj"), "mfreadwrite"), "and the game doesn't link to it, so a normal game never loads it");
		Check(Has(scriptForFilm, "if ($Record -eq 'video' -and -not ($TimingsDontMatter -and $WhileInUse)) { Stop-Here"), "the script won't make a film of a run that measures time");
		Check(Has(scriptForFilm, "Move-Item -LiteralPath $film.FullName -Destination $kept"), "and it keeps the film with the run, because the next run clears what's left");
		Check(Has(scriptForFilm, "-Filter 'hudson-video-*.mp4'") && Has(hudson, "\"hudson-video-%04d-%02d-%02d-%02d%02d%02d\" kFilmFileEnd") && Has(hudson, "#define kFilmFileEnd \".mp4\""), "and it looks for the name the game gives it");
		Check(Has(scriptForFilm, "$pictureLines += \"video=$($film.Name) sha256="), "with its fingerprint in run.txt");
	}
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lighting=relief vision=check", &plan) == 0 && !plan.breakPrisms && !plan.brightWorld, "nothing is broken on purpose unless it's asked");
	Check(HudsonPlan_Read("-hudson level=a frames=1 rooms=1 lighting=relief vision=check break=prisms", &plan) == 0 && plan.breakPrisms, "break=prisms asks");
	Check(Has(hudson, "HudsonBreaksPrisms = plan.breakPrisms;"), "and the game is told");
	Check(ComesBefore(Between(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"), "static HRESULT ToyDrawVolumes(D3DCOLOR colour)", "static int toyQueriesUnanswered"), "if (HudsonBreaksPrisms)", "visionShadows.corners += toyNumVerts;"), "a broken run sends no prisms, and counts none");
	Check(Has(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"), "visionShadows.corners += numWorldCorners + keptCornersThisPass;"), "the corners counted include the ones kept on the card");
	Check(Has(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"), "visionShadows.corners = 0;"), "and start from nothing each frame");
	Check(Has(hudson, "ShadowShoot_FindTarget(ray, target, marine ? marine->SBdptr : 0);"), "a ray goes through the marine, because the camera looks out from inside him");
	Check(Has(ReadSourceFile("avpx/renderer/shared/kshape.cpp"), "FindPolygonInLineOfSight_TwoIgnores(&aim, &place, 0, Player, (DISPLAYBLOCK *)alsoIgnore);"), "as well as the player");
	Check(Has(looking, "HudsonVision_RayAgrees(counts.checkDistance[i], target.distance, direction, view.view)"), "rays are checked against the distance picture");
	Check(Has(looking, "if (HudsonVision_ShadowsAreMissing(view.shadows))"), "missing shadows are said");
	Check(ComesBefore(looking, "if (MirroringActive)", "SurfacePictures_LookAtThisFrame"), "a mirrored frame isn't judged");
	Check(Has(looking, "InterlockedIncrement(&visionReadsFailed);"), "pictures that can't be read are counted");
	Check(Has(looking, "SayWhatsMissing(\"colour and no normal\", counts.noNormal, view);"), "colour with no normal is said");
	Check(Has(looking, "SayWhatsMissing(\"colour and no distance\", counts.noDistance, view);"), "and colour with no distance");
	Check(Has(looking, "RayFound const kind = WhatARayFound(target);"), "what a ray through nothing found is sorted");
	Check(Has(hole, "target.isPartOfAModel || target.moduleNumber < 0"), "only a part of the level can be a hole, because models come and go");
	Check(Has(hole, "iflag_transparent | iflag_ignore0 | iflag_notvis"), "and not one that can have gaps, can be seen through, or isn't drawn");
	Check(Has(hole, "target.isMorphing ? kRayFoundADoor : kRayFoundAHole"), "or a door between two shapes, which the ray only sees one of");
	Check(Has(looking, "if (target.isMorphing)\n\t\t{\n\t\t\tdoorsCompared++;"), "SOURCE: a ray that met a door between two shapes is held to the picture, and counted as a door");
	Check(ComesBefore(Between(hudson, "void Hudson_TakePictureIfDue()", "pictureIsDue = false;"), "if (visionIsDue)", "LookAtThisFrame();"), "it looks when it's due, in the same place as a picture, after the frame is drawn");
	Check(Has(hudson, "if (plan.vision && !visionTakenThisHold &&"), "once in each hold, and only if asked");
	Check(Has(hudson, "pictureTakenThisHold = false;\n\t\t\tvisionTakenThisHold = false;"), "and it's due again in the next hold");
	Check(Has(hudson, "vision_screen_too_dark=%ld vision_screen_compared=%ld"), "the result says how many empty pixels differ on the screen");
	Check(Has(looking, "differs += view.screen[i].differs ? 1 : 0;"), "and it counts them");
	Check(ComesBefore(Between(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"), "bool SurfacePictures_LookAtThisFrame", "// Draws the pictures both ways and compares them."), "counts->samples > 0 &&", "finished.description.Format == D3DFMT_X8R8G8B8 || finished.description.Format == D3DFMT_A8R8G8B8"), "the screen is only read if there's something to compare, and only in a shape of pixel it understands");
	Check(Has(hudson, "vision_views=%ld vision_mirrored=%ld vision_reads_failed=%ld vision_no_normal=%ld vision_no_distance=%ld vision_holes=%ld vision_nothing_drawn=%ld vision_no_shadows=%ld vision_rays_agree=%ld vision_rays_compared=%ld vision_door_rays_agree=%ld vision_door_rays_compared=%ld vision_rays_at_backs=%ld vision_holes_at_backs=%ld vision_screen_differs=%ld vision_screen_too_dark=%ld vision_screen_compared=%ld vision_shader=%s"), "the result says what it found, and with which shader");
	Check(Has(looking, "drawn with shaders/%s") && Has(looking, "SurfacePictures_ShaderUsedLast()"), "and so does the log, for each view");
	Check(ComesBefore(Between(hudson, "void Hudson_SayWhichShaderWasCompiled(const char *path)", "bool Hudson_StaysOutOfTheWay()"), "if (!HudsonRunIsOn)", "fopen(path"), "only a run reads a shader back to say which it was");
	Check(Has(hudson, "hudson: compiled %s, %lu bytes, check %08X"), "the log says which shader was compiled, how big it is, and a check of its bytes");

	std::string const surfacePictures = ReadSourceFile("avpx/renderer/direct3d9/surface_pictures.cpp");

	Check(ComesBefore(surfacePictures, "effectID_t const effect = withRelief ? d3d.surfaceReliefEffect : d3d.surfaceEffect;", "shaderUsedLast = withRelief ? \"surfaceRelief.psh\" : \"surface.psh\";"), "what's said to be used is the same choice the drawing makes");

	std::string const compiling = Between(ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp"), "CreatePixelShader failed for", "CreatePixelShader failed getting constant table");

	Check(Has(compiling, "Hudson_SayWhichShaderWasCompiled(actualPath.c_str());"), "and it's said when a pixel shader has really been made");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Vision) { $arguments += \" vision=$Vision\" }"), "and the script can ask");

	std::string const lookInMemory = Between(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"), "bool SurfacePictures_LookAtThisFrame", "// Draws the pictures both ways and compares them.");

	Check(Has(lookInMemory, "!toyDepthSurface || !SurfacePictures_Normal() || !SurfacePictures_Colour() || !pictures.Read(d3d.lpD3DDevice, toyDepthSurface)"), "pictures that aren't there are a failed read, not a crash");
	Check(Has(lookInMemory, "pictures.normal.description.Format == D3DFMT_A2R10G10B10"), "and the normal's ten bits are allowed for");

	std::string const settingUp = Between(hudson, "void Hudson_SetVideoSettings()", "int Hudson_MarineEpisode()");

	Check(Has(settingUp, "(fits || plan.sizeAsked) ? plan.width : kHudsonDefaultWidth"), "a size nobody asked for gives way if it doesn't fit");
	Check(Has(settingUp, "(fits || plan.sizeAsked) ? plan.height : kHudsonDefaultHeight"), "both ways");
	Check(Has(settingUp, "Config_SetInt(\"[VideoMode]\", \"Width\", width);") && Has(settingUp, "Config_SetInt(\"[VideoMode]\", \"Height\", height);"), "and the game is told the size");
	Check(ComesBefore(Between(hudson, "int Hudson_CheckBeforeStarting()", "bool Hudson_RunFolder"), "if (plan.sizeAsked && !HudsonPlan_SizeFits(", "wouldn't fit on the main screen\", kHudsonExitBadArguments);"), "one somebody asked for is refused if it doesn't fit");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Size) { $arguments += \" size=$Size\" }"), "the script can ask for a size");

	Check(HudsonPlan_Read("-hudson level=a frames=1", &plan) == 0 && !plan.showWindow, "a run's window stays out of the way unless it's asked");
	Check(HudsonPlan_Read("-hudson level=a frames=1 machine=shared show=yes", &plan) == 0 && plan.showWindow, "show=yes asks");

	std::string const forward = Between(hudson, "void Hudson_BringTheWindowForward()", "static void SayWhereTheWindowIs");

	Check(Has(hudson, "return HudsonRunIsOn && !plan.showWindow;"), "a window stays out of the way only in a run that hasn't asked to show it");
	Check(ComesBefore(forward, "!plan.showWindow", "ShowWindow("), "only show=yes brings a window forward");
	Check(Has(forward, "IsIconic(hWndMain) ? SW_RESTORE : SW_SHOW"), "it's shown again, because the first time can be ignored, and restored if it's minimised");
	Check(Has(forward, "MonitorFromWindow(hWndMain, MONITOR_DEFAULTTONULL)"), "and put back if it's on no monitor");
	Check(ComesBefore(forward, "HWND_TOPMOST", "HWND_NOTOPMOST"), "and lifted over the others for a moment, without staying on top");
	Check(Has(forward, "SetForegroundWindow(hWndMain);"), "and asked to the front");
	Check(ComesBefore(window, "::UpdateWindow(hWndMain);", "Hudson_BringTheWindowForward();"), "when the window opens");

	std::string const endOfFrame = Between(hudson, "void Hudson_EndOfFrame()", "void Hudson_StopIfTheGameWantsToAsk");

	Check(ComesBefore(endOfFrame, "if (plan.showWindow)", "SayWhereTheWindowIs(done);"), "only show=yes says where the window is");
	Check(Has(endOfFrame, "if (done == 1)\n\t\t{\n\t\t\tHudson_BringTheWindowForward();"), "and it's brought forward again once the level is up, once only");
	Check(Has(hudson, "kWindowFileName).c_str(), frame == 1 ? \"w\" : \"a\")"), "it goes in its own file straight away, new for each run");
	Check(ComesBefore(Between(hudson, "int Hudson_CheckBeforeStarting()", "bool Hudson_RunFolder"), "ended=it hasn't ended", "HudsonMarineIsOn = true;"), "a run says it's running, so that the last run's result can't be taken for this one's");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Show) { $arguments += \" show=yes\" }"), "the script can ask");

	std::string const lastThing = Between(hudson, "int Hudson_LastThingBeforeExit()", "shutdown=clean");

	Check(ComesBefore(lastThing, "if (!resultIsWritten)", "exitCode = kHudsonExitStoppedEarly;"), "a run nothing ended has stopped early, and doesn't look like one that finished");
	Check(ComesBefore(lastThing, "exitCode = kHudsonExitStoppedEarly;", "WriteResult("), "and it says so in the result");
	Check(Has(lastThing, "WaitForTheResultToBeOnDisk();"), "the game doesn't end from under whoever is still writing the result");

	std::string const writingTheResult = Between(hudson, "static void WriteResult(const char *howItEnded, int code)", "// Ends the run where it stands,");

	Check(Has(writingTheResult, "if (!isTheFirst)\n\t{\n\t\tWaitForTheResultToBeOnDisk();"), "a second to end the run waits for the first's result, so that it can't be lost, and its own line goes after it");
	Check(ComesBefore(writingTheResult, "fclose(file);", "InterlockedExchange(&resultIsOnDisk, 1);"), "and that wait ends once the result really is written");
	Check(Has(hudson, "DWORD const most = kHudsonVideoFinishWaitMilliseconds + 5000;") && Has(hudson, "while (!resultIsOnDisk && Platform_TickCount() - started < most)"), "and it has a limit longer than finishing a film can take");

	std::string const afterTheFilm = Between(ReadSourceFile("avpx/testing/hudson/hudson_video_writer.cpp"), "HRESULT const finished = sink->Finalize();", "InterlockedExchange(&video.goingOn, 0);");

	Check(Has(afterTheFilm, "NoteTheSizeOfTheFile();") && !Has(afterTheFilm, "StopIfThereIsNoRoom();"), "a finished film has its size noted, and can't be said to have stopped");

	std::string const script = ReadSourceFile("tools/hudson/run-hudson.ps1");

	Check(Has(script, "if ($WhileInUse -and -not $TimingsDontMatter) { Stop-Here"), "the script won't share the machine unless the timings don't matter");
	Check(Has(script, "if ($WhileInUse) { $arguments += \" machine=shared\" }"), "and it passes the word on");
	Check(Has(script, "holdseconds=$HoldSeconds") && Has(script, "tourfrom=$TourFrom"), "and how long a hold is, and where a tour starts");
	Check(!Has(script, "steam=yes\""), "and the script never asks to go in a Steam folder, because it empties folders");
	Check(Has(script, "if ($folder -match 'steamapps') { Stop-Here"), "it refuses them itself");
}

static void CheckBotFight()
{
	puts("botfight=");

	HudsonPlan plan;
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes botfight=marine", &plan) == 0 && plan.botFight == kHudsonBotFightMarine, "marine is understood");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=join coop=yes botfight=xenoborg", &plan) == 0 && plan.botFight == kHudsonBotFightXenoborg, "and xenoborg, on the joiner");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared net=host coop=yes botfight=queen", &plan) == 0 && plan.botFight == kHudsonBotFightQueen, "queen is understood");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared net=host coop=yes botfight=facehugger", &plan) == 0 && plan.botFight == kHudsonBotFightFacehugger, "and facehugger");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared net=host coop=yes botfight=sentry", &plan) == 0 && plan.botFight == kHudsonBotFightSentry, "and sentry");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared net=host coop=yes botfight=plasma", &plan) == 0 && plan.botFight == kHudsonBotFightPlasma, "and a Predator with a plasma caster");
	Check(HudsonPlan_Read("-hudson level=fall frames=5 machine=shared net=host coop=yes botfight=flame", &plan) == 0 && plan.botFight == kHudsonBotFightFlame, "and a marine with a flamethrower");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared net=host coop=yes botfight=queen botstay=yes", &plan) == 0 && plan.botStay, "the host can stay beside the joiner");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 botfight=queen botsingle=yes", &plan) == 0 && plan.botSingle, "the same fight can be had in single player, to compare");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5", &plan) == 0 && plan.framesPerSecond == 60, "a run is held to 60 frames a second unless it asks");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 fps=30", &plan) == 0 && plan.framesPerSecond == 30, "a run can ask for another rate");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 fps=uncapped", &plan) == 0 && plan.framesPerSecond == 0, "and for none, but only by name");
	Refused("-hudson level=hangar frames=5 fps=0", kHudsonRefusedFramesPerSecond);

	// The cap has to reach its number on the kind of screen that makes it hard. This plays frames on a pretend 240 Hz screen, in millionths of a second: each frame takes a millisecond of work, the wait for its turn, then the wait for the screen's next refresh.
	{
		long long const refresh = 4167;
		long long const askedFrame = 16667; // 60 a second
		long long now = 0, due = 0;
		int const frames = 100000;

		for (int i = 0; i < frames; i++)
		{
			now += 1000;
			due = HudsonNextFrameDue(due, now, askedFrame);

			while (now < due)
			{
				now += 1000; // Sleep(1)
			}

			now = (now / refresh + 1) * refresh;
		}

		double const reached = (double)frames * 1000000.0 / (double)now;

		Check(reached > 59.5 && reached < 60.5, "60 a second on a 240 Hz screen is really 60, because a late frame is made up by the next");
	}

	Check(HudsonNextFrameDue(1000, 1000 + 16667 + 100, 16667) == 1000 + 16667, "a frame a little late doesn't move the count");
	Check(HudsonNextFrameDue(1000, 5000000, 16667) == 5000000, "a very late one, like a level loading, starts it again, so there's no burst of frames after");

	{
		std::string const rateScript = ReadSourceFile("tools/hudson/run-hudson.ps1");
		std::string const ratePairScript = ReadSourceFile("tools/hudson/run-net-pair.ps1");
		std::string const rateLevelsScript = ReadSourceFile("tools/hudson/run-campaign-levels.ps1");
		std::string const rateHudson = ReadSourceFile("avpx/testing/hudson/hudson.cpp");

		Check(Has(rateScript, "[int]$Fps = 60,") && Has(ratePairScript, "[int]$Fps = 60,") && Has(rateLevelsScript, "[int]$Fps = 60,"), "the run scripts ask for 60 unless told otherwise");
		Check(Has(rateScript, "if ($Uncapped) { $arguments += \" fps=uncapped\" }") && Has(ratePairScript, "$words += '-Uncapped'") && Has(rateLevelsScript, "$arguments += '-Uncapped'"), "and each can ask for no cap by name");
		Check(Has(rateScript, "$_ -like 'frames_each_second_asked=*'"), "a run's own record says what rate it reached");
		Check(Has(rateHudson, "frames_each_second_asked=%d frames_each_second_reached=%.1f"), "and so does its result");
		Check(Has(rateHudson, "hudson: frames each second: asked for %d, reached %.1f"), "and its log");
		Check(Has(rateHudson, "HoldToTheFrameRate();\n\tNoteHowFastThisFrameWent();"), "every frame is timed, whatever the cap");
	}
	Refused("-hudson level=hangar frames=5 fps=9", kHudsonRefusedFramesPerSecond);

	// A pair run can take no pictures of its own, to show what a stall is without them
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared net=host pictures=no", &plan) == 0 && plan.noNetPictures, "a pair run can take no pictures");
	Refused("-hudson level=hangar frames=5 pictures=no", kHudsonRefusedPicturesWord);
	Refused("-hudson level=hangar frames=5 machine=shared net=host pictures=yes", kHudsonRefusedPicturesWord);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (!plan.noNetPictures)\n\t{\n\t\tnetPictureIsDue = true;"), "and that word stops them");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($NoPictures) { $arguments += \" pictures=no\" }") && Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "if ($NoPictures) { $words += '-NoPictures' }"), "and the scripts can say it");

	// Each player keeps looking at the body until after the picture that's meant to show it, on the host and on the joiner
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (diedAt != 0 && now - diedAt < kLooksAtTheBodyFor)\n\t\t{\n\t\t\tHudson_FaceThePlace(status, whereItWas);"), "the host keeps looking at the body");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (ghostWentAt != 0 && now - ghostWentAt < kLooksAtTheBodyFor)\n\t{\n\t\tHudson_FaceThePlace(status, whereItWas);"), "and so does the joiner");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "kLooksAtTheBodyFor = 5500;") && Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "kPictureLongAfterTheDeath = 5000;"), "for longer than the last picture takes to come");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (diedAt != 0 && !saidLongAfter && now - diedAt >= kPictureLongAfterTheDeath)") && Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (ghostWentAt != 0 && !saidLongAfter && now - ghostWentAt >= kPictureLongAfterTheDeath)"), "each machine takes the later picture");
	Check(!Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "diedAt = now;\n\t\t\tHudson_AskForAPicture();") && !Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "ghostWentAt = now;\n\t\tHudson_AskForAPicture();"), "and neither stops the game for a picture at the death");

	// Killing a level's own named NPC
	{
		char const *const allOfIt = "-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killat=-69532,893,-45326 killer=join";

		Check(HudsonPlan_Read(allOfIt, &plan) == 0 && plan.killKind == kHudsonBotFightQueen && plan.killX == -69532 && plan.killY == 893 && plan.killZ == -45326 && !plan.killerIsHost, "a run can be asked to have the joiner kill a level's own NPC, at a place that's below zero");
		Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=marine killat=1,2,3 killer=host", &plan) == 0 && plan.killKind == kHudsonBotFightMarine && plan.killerIsHost, "or the host");
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killat=1,2,3", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killer=host", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killat=1,2,3 killer=host", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 killkind=queen killat=1,2,3 killer=host", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 machine=shared net=host killkind=queen killat=1,2,3 killer=host", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=alien killat=1,2,3 killer=host", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killat=1,2,3 killer=both", kHudsonRefusedKillWords);
		Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killat=1,2,3 killer=nobody", &plan) == 0 && plan.killerIsNobody && !plan.killerIsHost, "killer=nobody watches a level's own NPC with nobody firing");
		Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "bool const iAmTheKiller = !plan.killerIsNobody && isHost == plan.killerIsHost;"), "and then neither machine is the killer");
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killat=1,2 killer=host", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killat=1,2,3,4 killer=host", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killat=a,b,c killer=host", kHudsonRefusedKillWords);
		Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes killkind=queen killat=1,,3 killer=host", kHudsonRefusedKillWords);
		// A kind that isn't one is refused where it's read, with no other kill word given, so "all three or none" can't be what refuses it
		Refused("-hudson level=hangar frames=5 killkind=nonsense", kHudsonRefusedKillWords);

		std::string const killScript = ReadSourceFile("tools/hudson/run-hudson.ps1");
		std::string const killPairScript = ReadSourceFile("tools/hudson/run-net-pair.ps1");

		Check(Has(killScript, "killat=$($KillAt -replace 'm', '-') killer=$Killer"), "the script says all three words");
		Check(Has(killPairScript, "'-KillAt', $KillAt, '-Killer', $Killer"), "and the pair's script passes them on");
	}

	Refused("-hudson level=hangar frames=5 fps=1001", kHudsonRefusedFramesPerSecond);
	Refused("-hudson level=hangar frames=5 fps=fast", kHudsonRefusedFramesPerSecond);
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 ratetest=fall", &plan) == 0 && plan.rateTest == kHudsonRateTestFall, "a run can measure a fall");
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 ratetest=flame", &plan) == 0 && plan.rateTest == kHudsonRateTestFlame, "a run can measure a flamethrower");
	Refused("-hudson level=hangar frames=5 ratetest=walk", kHudsonRefusedRateTest);
	Check(HudsonPlan_Read("-hudson level=fall_m frames=5 machine=shared net=host coop=yes ghostlog=yes", &plan) == 0 && plan.ghostLog, "a run can log every NPC ghost");
	Refused("-hudson level=fall_m frames=5 ghostlog=no", kHudsonRefusedBotFightUnknown);
	Check(HudsonPlan_Read("-hudson level=fall frames=5 machine=shared net=host coop=yes botfight=marine botown=yes botstay=yes botweapon=plasma", &plan) == 0 && plan.botOwn && plan.botWeapon == kHudsonBotWeaponPlasma, "a fight can be with the level's own NPC, with a Predator's own weapon");
	Refused("-hudson level=fall frames=5 machine=shared net=host coop=yes botfight=marine botweapon=rifle", kHudsonRefusedBotWeapon);
	Check(HudsonPlan_Read("-hudson level=fall_m frames=5 machine=shared net=host coop=yes", &plan) == 0 && plan.deathWay == -1, "nobody has to die any special way");
	Check(HudsonPlan_Read("-hudson level=fall_m frames=5 machine=shared net=host coop=yes deathway=3", &plan) == 0 && plan.deathWay == 3, "a run can ask for one way of dying");
	Refused("-hudson level=fall_m frames=5 deathway=100", kHudsonRefusedDeathWay);
	Refused("-hudson level=fall_m frames=5 deathway=fast", kHudsonRefusedDeathWay);
	Check(HudsonPlan_Read("-hudson level=hangar frames=5 machine=shared vsync=off", &plan) == 0 && plan.vsyncOff, "a run sharing the machine can still leave the screen out of it");
	Refused("-hudson level=hangar frames=5 vsync=on", kHudsonRefusedVsync);
	Refused("-hudson level=hangar frames=5 botsingle=yes", kHudsonRefusedBotFightWithoutCoop);
	Refused("-hudson level=hangar frames=5 machine=shared net=host coop=yes botfight=queen botsingle=yes", kHudsonRefusedBotFightWithoutCoop);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes botfight=wombat", kHudsonRefusedBotFightUnknown);
	Refused("-hudson level=invasion frames=5 machine=shared net=host botfight=marine", kHudsonRefusedBotFightWithoutCoop);
	Refused("-hudson level=invasion frames=5 botfight=marine", kHudsonRefusedBotFightWithoutCoop);
}

static void CheckFriendlyFire()
{
	puts("friendlyfire=");

	HudsonPlan plan;
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes friendlyfire=off", &plan) == 0 && plan.noFriendlyFire, "the host can turn it off");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=join coop=yes friendlyfire=off", &plan) == 0 && plan.noFriendlyFire, "and a joiner can be told it's meant to be off, to read in its log");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 machine=shared net=host coop=yes", &plan) == 0 && !plan.noFriendlyFire, "without the word, it stays on");
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes friendlyfire=on", kHudsonRefusedFriendlyFireNotOff);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes friendlyfire=", kHudsonRefusedFriendlyFireNotOff);
	Refused("-hudson level=invasion frames=5 machine=shared net=host coop=yes friendlyfire=off friendlyfire=off", kHudsonRefusedAskedTwice);
	Refused("-hudson level=invasion frames=5 machine=shared net=host friendlyfire=off", kHudsonRefusedFriendlyFireWithoutCoop);
	Refused("-hudson level=invasion frames=5 friendlyfire=off", kHudsonRefusedFriendlyFireWithoutCoop);
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($NoFriendlyFire) { $arguments += \" friendlyfire=off\" }"), "the run script can ask for it");
	Check(Has(ReadSourceFile("tools/hudson/run-net-pair.ps1"), "if ($NoFriendlyFire) { $words += '-NoFriendlyFire' }"), "and so can the pair script");
}

// floorislava=off: 1999's aliens, for the other side of a film since the flip (#109, F5). Added 2026-11-11 by Melanikus (Third) for the AvP port.
static void CheckFloorIsLavaWord()
{
	puts("floorislava=");

	HudsonPlan plan;
	Check(HudsonPlan_Read("-hudson level=invasion frames=5 floorislava=off", &plan) == 0 && plan.floorIsLavaOff, "a run can play 1999's aliens");
	Check(HudsonPlan_Read("-hudson level=invasion frames=5", &plan) == 0 && !plan.floorIsLavaOff, "without the word, the alien ways are on, as for every player");
	Refused("-hudson level=invasion frames=5 floorislava=on", kHudsonRefusedFloorIsLavaNotOff);
	Refused("-hudson level=invasion frames=5 floorislava=", kHudsonRefusedFloorIsLavaNotOff);
	Refused("-hudson level=invasion frames=5 floorislava=off floorislava=off", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($FloorIsLavaOff) { $arguments += \" floorislava=off\" }"), "the run script can ask for it");
	Check(!Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "' -alienways'"), "and passes no -alienways, which the game no longer has");
}

// lanes=yes: the lane probe (hudson_lanes.h), one alien at alienat= coming for the player standing still at standat=, as 1999's game.
// Added 2026-11-19 by Melanikus (Frost) for the AvP port (the owner's ceiling lanes).
static void CheckLanesWord()
{
	puts("lanes=");

	HudsonPlan plan;
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 lanes=yes alienat=-1000,2000,-3000 standat=4000,-5000,6000", &plan) == 0 && plan.lanes, "a run can be a lane probe");
	Check(plan.alienAtSaid && plan.alienAtPlaces == 1 && plan.alienAtX == -1000 && plan.alienAtY == 2000 && plan.alienAtZ == -3000, "its alien's place is alienat='s");
	Check(plan.standAtSaid && plan.standAtX == 4000 && plan.standAtY == -5000 && plan.standAtZ == 6000, "and the player's standat='s");
	Check(plan.floorIsLavaOff, "a lane probe plays 1999's aliens: the alien ways are off, as floorislava=off asks");
	Check(plan.rooms == 0 && !plan.combatAlien, "with no marine of Hudson's and no fight");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000", &plan) == 0 && !plan.lanes, "without the word, it isn't one");
	Refused("-hudson level=genshd1 frames=9000 lanes=no alienat=1,2,3 standat=4,5,6", kHudsonRefusedLanesNotYes);
	Refused("-hudson level=genshd1 frames=9000 lanes= alienat=1,2,3 standat=4,5,6", kHudsonRefusedLanesNotYes);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes lanes=yes alienat=1,2,3 standat=4,5,6", kHudsonRefusedAskedTwice);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes", kHudsonRefusedLanesNeedsPlaces);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3", kHudsonRefusedLanesNeedsPlaces);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes standat=4,5,6", kHudsonRefusedLanesNeedsPlaces);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3/7,8,9 standat=4,5,6", kHudsonRefusedLanesNeedsPlaces);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3 standat=4,5,6 rooms=1", kHudsonRefusedLanesNotAlone);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3 standat=4,5,6 rooms=1 combat=alien", kHudsonRefusedLanesNotAlone);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3 standat=4,5,6 play=yes", kHudsonRefusedLanesNotAlone);
	Refused("-hudson level=genshd1 frames=9000 alienat=1,2,3 standat=4,5,6", kHudsonRefusedWatchWordsWithoutCombat);
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Lanes) { $arguments += \" lanes=yes\" }"), "the run script can ask for it");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "$laneNotes = Join-Path $saves 'hudson-lanes.txt'"), "and keeps what it wrote with the run");

	// alienon=: where its alien is made (added 2026-11-19 by Melanikus (Frost), Drake's run of the lane alone)
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3 standat=4,5,6", &plan) == 0 && !plan.alienOnCeiling, "a lane probe's alien is made on the floor unless it says");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 lanes=yes alienon=ceiling alienat=1,2,3 standat=4,5,6", &plan) == 0 && plan.alienOnCeiling, "alienon=ceiling hangs it from the ceiling");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 lanes=yes alienon=floor alienat=1,2,3 standat=4,5,6", &plan) == 0 && !plan.alienOnCeiling, "alienon=floor is the floor");
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienon=wall alienat=1,2,3 standat=4,5,6", kHudsonRefusedAlienOnNotFloorOrCeiling);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienon= alienat=1,2,3 standat=4,5,6", kHudsonRefusedAlienOnNotFloorOrCeiling);
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienon=ceiling alienon=floor alienat=1,2,3 standat=4,5,6", kHudsonRefusedAskedTwice);
	Refused("-hudson level=genshd1 frames=9000 alienon=ceiling", kHudsonRefusedAlienOnWithoutLanes);
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($AlienOn) { $arguments += \" alienon=$AlienOn\" }"), "the run script can ask for it");

	// lanes=watch: the level as he plays it, every alien a line a frame, nothing kept still and no alien made (Bishop 11-20: in the owner's Steam play the aliens ran at
	// the walls and never reached a ceiling). Added 2026-11-20 by Melanikus (Frost) for the AvP port.
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 lanes=watch standat=4000,-5000,6000", &plan) == 0 && plan.lanes && plan.lanesWatch, "a lane probe can watch the level as it plays");
	Check(plan.standAtSaid && plan.standAtX == 4000 && !plan.alienAtSaid, "the player at standat=, and no alien of its own");
	Check(plan.floorIsLavaOff, "1999's aliens, as lanes=yes");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3 standat=4,5,6", &plan) == 0 && !plan.lanesWatch, "lanes=yes is still the one alien");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch", kHudsonRefusedLanesWatchNeedsStand);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch alienat=1,2,3 standat=4,5,6", kHudsonRefusedLanesWatchNoAlien);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch alienon=floor standat=4,5,6", kHudsonRefusedLanesWatchNoAlien);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch standat=4,5,6 rooms=1", kHudsonRefusedLanesNotAlone);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch standat=4,5,6 play=yes", kHudsonRefusedLanesPlayNoStand);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch lanes=yes standat=4,5,6", kHudsonRefusedAskedTwice);
	Refused("-hudson level=genshd1 frames=9000 lanes=Watch standat=4,5,6", kHudsonRefusedLanesNotYes);
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($LanesWatch) { $arguments += \" lanes=watch\" }"), "the run script can ask for it");

	// lanes=watch with play=yes (probe v3, the owner 11-20: "get hudson to walk it", "with shoulder lamp on so we can see stuff"): Hudson plays the level from its own start,
	// on foot, by his grid's ways to each place of his list (hudson_play.cpp), holding his fire, the level live and him unable to die; every lane probe is stock (stock=yes,
	// stock_flags.h); the watch ends when his list is done or he makes no headway for 15 s. Added 2026-11-20 by Melanikus (Frost) for the AvP port.
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes lamp=on lampkind=real", &plan) == 0 && plan.lanes && plan.lanesWatch && plan.play,
		"a lane probe can watch Hudson play the level");
	Check(plan.lampOn && plan.lampReal && !plan.standAtSaid, "the shoulder lamp on, a real light; from the level's own start");
	Check(plan.stock && plan.floorIsLavaOff, "stock: every flag of stock_flags.h off");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3 standat=4,5,6", &plan) == 0 && plan.stock, "every lane probe is stock");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 lanes=watch standat=4,5,6", &plan) == 0 && plan.stock, "lanes=watch standing still is stock too");
	Refused("-hudson level=genshd1 frames=9000 lanes=yes alienat=1,2,3 standat=4,5,6 play=yes", kHudsonRefusedLanesNotAlone);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes gun=3", kHudsonRefusedLanesNotAlone);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_HoldFire(plan.lanesWatch);"), "under lanes=watch he holds his fire: the aliens are what is watched");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "if (holdingFire)"), "holding his fire, nothing is a fight");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonLanes_HePlays();"), "the probe is told he plays");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "HudsonPlay_FinishedTheList()"), "the watch ends when his list is done");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\"MODE \" + StockFlags_Words()"), "its first line reads every flag back");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "ShoulderLamp_IsOn()"), "and the lamp");
	// flares=yes (the owner 11-20: "hudson to walk with lamp on, throwing flares when aliens approach him"): Hudson's own switch, playing only
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes flares=yes", &plan) == 0 && plan.playFlares, "he can throw flares at aliens as he plays");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes", &plan) == 0 && !plan.playFlares, "and doesn't unless asked");
	Refused("-hudson level=genshd1 frames=9000 flares=yes", kHudsonRefusedFlaresWithoutPlay);
	Refused("-hudson level=genshd1 frames=9000 play=yes flares=no", kHudsonRefusedFlaresNotYes);
	Refused("-hudson level=genshd1 frames=9000 play=yes flares=yes flares=yes", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_ThrowFlares(plan.playFlares);"), "the run tells play");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "HudsonPlay_FlareIsDue(") && Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "ThrowAFlare();"),
		"the player's own flare action, when one is due");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Flares) { $arguments += \" flares=yes\" }"), "the run script can ask for it");
	// aimnearest=yes (the owner 11-20: "I want hudson to run backwards pointing (but not firing) always at the nearest alien") and holdground=yes (Bishop 11-20, the
	// snowplow: an alien close ahead on his way, and he holds his ground or backs off instead of walking through it): Hudson's own switches, playing only, off unless asked
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes aimnearest=yes holdground=yes", &plan) == 0 && plan.playAimNearest && plan.playHoldGround,
		"he can aim at the nearest alien and hold his ground as he plays");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes", &plan) == 0 && !plan.playAimNearest && !plan.playHoldGround, "and does neither unless asked");
	Refused("-hudson level=genshd1 frames=9000 aimnearest=yes", kHudsonRefusedAimNearestWithoutPlay);
	Refused("-hudson level=genshd1 frames=9000 holdground=yes", kHudsonRefusedHoldGroundWithoutPlay);
	Refused("-hudson level=genshd1 frames=9000 play=yes aimnearest=no", kHudsonRefusedAimNearestNotYes);
	Refused("-hudson level=genshd1 frames=9000 play=yes holdground=no", kHudsonRefusedHoldGroundNotYes);
	Refused("-hudson level=genshd1 frames=9000 play=yes aimnearest=yes aimnearest=yes", kHudsonRefusedAskedTwice);
	Refused("-hudson level=genshd1 frames=9000 play=yes holdground=yes holdground=yes", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_AimAtTheNearest(plan.playAimNearest);") && Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_HoldHisGround(plan.playHoldGround);"),
		"the run tells play");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($AimNearest) { $arguments += \" aimnearest=yes\" }") &&
		Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($HoldGround) { $arguments += \" holdground=yes\" }"), "the run script can ask for them");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "Write(\"AIM f=\""), "the lane probe logs whom he aims at, and his hold, each frame");
	// and his view's tilt in degrees (down is plus, as the game's own look-down limit reads it) and whether he's crouched (the owner 11-20: "What's hudson doing dying
	// looking up?")
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\" pitch=\"") && Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\" crouched=\""), "with his view's tilt and his crouch");
	// and the shot's crosshair: off=degrees off the alien's chest (- with none in shooting range), on=ms on it of the delay (Bishop 22:4x: "Why no shot?")
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\" off=\"") && Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\" on=\""), "with his crosshair's miss and its time on");
	// each A line has the alien's own extents, its display block's ObMinX..ObMaxX, Y and Z of the current pose, relative to its place, as NPCContainsPoint reads them
	// (bh_waypoint.cpp 392; Bishop 23:3x: Drake's candidate 4 rests on a body model, 450 half-width and about 1,030 off the face, that the game should confirm)
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\" ext=\" + ExtentWords(alien)"), "an A line has the alien's extents");
	// and an A line tells no search this frame (in=? tgtin=? npcboxes=? tgtboxes=?) from a search that found it in no box (in=- npcboxes=0) (Bishop 00:5x: Dietrich
	// withdrew a rule built on in=- npcboxes=0, when 881 of its 897 frames had had no search at all)
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "Keep(w->in, sizeof(w->in), \"?\");") &&
		Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\" npcboxes=\" + (w->searched ? std::to_string(w->npcBoxes) : std::string(\"?\"))"),
		"no search this frame reads ?, a search in no box -");
	// HUNT'S WAY (Bishop 04:0x, Dietrich's read of SHED04's Hunt freeze: with Hudson in SHED06's pit, the marine scent can't reach SHED04, so Hunt takes SHED04 itself
	// as its target, "arrives" and returns with no move every frame, bh_near.cpp's AlienNearState_Hunt, FarNPC_GetTargetAIModuleForGlobalHunt: stock, not a waypoint
	// stall): an A line in Hunt says hunt=arrived (the scent's module is its own), hunt=target (it goes for a module), or hunt=wander (no module by the scent)
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_near.cpp"), "HudsonLanes_HuntWent(sbPtr, kHudsonHuntArrived);") &&
		Has(ReadSourceFile("avpx/game/creatures/bh_near.cpp"), "HudsonLanes_HuntWent(sbPtr, kHudsonHuntTarget);") &&
		Has(ReadSourceFile("avpx/game/creatures/bh_near.cpp"), "HudsonLanes_HuntWent(sbPtr, kHudsonHuntWander);"), "Hunt tells the probe which way it went");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\" hunt=\" + HuntWords("), "and an A line says it");
	// facehuggers (the owner 22:51): a LATCH line when one gets onto his face (a death in the real game, whatever his health), a hit by it, a refill it caused, and a
	// SHOT line naming the kind
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "Write(\"LATCH f=\"") && Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\"facehugger (on his face)\"") &&
		Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\" cause=facehugger\"") && Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "std::string(\"facehugger\")"),
		"the lane probe names a facehugger's latch, hits, refills and the bursts at one");
	// supplygate=ceiling (the owner 21:13: "if we don't have 1 alien crawling ceiling let's not spawn a second"): the supply's next alien only once the last one made
	// has been on a ceiling (its on=ceiling frames, the reading the scorecard counts), or is dead; a SUPPLY GATE line each time it holds or opens
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes supply=4 supplyat=around supplygate=ceiling", &plan) == 0 && plan.supplyGate, "the supply can wait for a ceiling");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes supply=4 supplyat=around", &plan) == 0 && !plan.supplyGate, "and doesn't unless asked");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supplygate=ceiling", kHudsonRefusedSupplyGateWithoutSupply);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=4 supplyat=around supplygate=floor", kHudsonRefusedSupplyGateNotCeiling);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=4 supplyat=around supplygate=ceiling supplygate=ceiling", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonLanes_SupplyGate(plan.supplyGate);"), "the run tells the probe");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "Write(\"SUPPLY GATE f=\"") && Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "lastMade->ceilingFrames > 0"),
		"which makes the next one only once the last one made has been on a ceiling, and says so");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($SupplyGate) { $arguments += \" supplygate=ceiling\" }"), "the run script can ask for it");
	// shootwithin=MM shootdelay=MS (the owner 21:27: "I want hudson to start shooting only if he's less than 4m away with a delay of 500ms"): he fires at the nearest alien
	// once one has been that close for that long, and holds his fire otherwise; a SHOT line a burst
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes shootwithin=4000 shootdelay=500", &plan) == 0 && plan.shootWithin == 4000 && plan.shootDelay == 500,
		"he can shoot what comes within 4 m, after half a second");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes", &plan) == 0 && plan.shootWithin == 0, "and doesn't unless asked");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes shootwithin=999", kHudsonRefusedShootWithinOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes shootwithin=20001", kHudsonRefusedShootWithinOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes shootwithin=4000 shootdelay=5001", kHudsonRefusedShootDelayOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes shootdelay=500", kHudsonRefusedShootDelayWithoutWithin);
	Refused("-hudson level=genshd1 frames=9000 shootwithin=4000", kHudsonRefusedShootWithinWithoutPlay);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes shootwithin=4000 shootwithin=4000", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_ShootWithin(plan.shootWithin, plan.shootDelay);"), "the run tells play");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "Write(\"SHOT f=\""), "the lane probe writes a SHOT line a burst");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($ShootWithin -gt 0) { $arguments += \" shootwithin=$ShootWithin shootdelay=$ShootDelay\" }"), "the run script can ask for it");
	// crouchanywhere=yes (Frost 11-20: shft21's crouch-only walkway, and no duct marked with Airduct off): his grid has a place wherever a crouched marine fits
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes crouchanywhere=yes", &plan) == 0 && plan.playCrouchAnywhere, "his way can go wherever he fits crouched");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes", &plan) == 0 && !plan.playCrouchAnywhere, "and doesn't unless asked");
	Refused("-hudson level=genshd1 frames=9000 crouchanywhere=yes", kHudsonRefusedCrouchAnywhereWithoutPlay);
	Refused("-hudson level=genshd1 frames=9000 play=yes crouchanywhere=no", kHudsonRefusedCrouchAnywhereNotYes);
	Refused("-hudson level=genshd1 frames=9000 play=yes crouchanywhere=yes crouchanywhere=yes", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_CrouchAnywhere(plan.playCrouchAnywhere);"), "the run tells play");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "HudsonNav_TheGridToSearch().SetCrouchAnywhere(crouchingAnywhere);"), "which tells his grid before it's built");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($CrouchAnywhere) { $arguments += \" crouchanywhere=yes\" }"), "the run script can ask for it");
	// watchmost=S (Bishop 11-20, the owner: "have him run the level, identify genshd's triggers, go hit them all"): the full-level run plays as long as the level takes,
	// so the watch's 3 minutes of play can be asked longer: 60 to 7200 s of game time
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=500000 lanes=watch play=yes watchmost=3600", &plan) == 0 && plan.watchMost == 3600, "the watch can play for an hour");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes", &plan) == 0 && plan.watchMost == 0, "and for 3 minutes unless asked");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes watchmost=59", kHudsonRefusedWatchMostOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes watchmost=7201", kHudsonRefusedWatchMostOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 play=yes watchmost=600", kHudsonRefusedWatchMostWithoutWatch);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes watchmost=600 watchmost=600", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonLanes_PlayMost(plan.watchMost);"), "the run tells the probe");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "gameTime >= playMost ?"), "which ends his play there, not at 3 minutes");
	// and with watchmost= the probe doesn't end the run on 15 s of no headway (the first full run ended at 26 s, stood below liftcar01): his own step limit
	// (stepseconds=) moves him on, a logged cheat, so the probe waits longer than it
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "long long const noHeadway = playMost == 180LL * 65536 ? kPlayNoHeadway : kPlayNoHeadwayFull;"),
		"a full run's no-headway end waits past his own step limit");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($WatchMost -gt 0) { $arguments += \" watchmost=$WatchMost\" }"), "the run script can ask for it");
	// THE LEVEL'S OWN NPCs in a watch run (Bishop 11-20, the snowplow: the level's own "alieninoffice", a placed alien in Wait, was kept still and shoved down Object07
	// in every supply run; Drake: no trigger wakes it, its own near state does): they act as stock; only the generators stay still, so the supply is the only one made
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (HudsonLanes_Watching() && block->I_SBtype != I_BehaviourGenerator)"), "in a watch run, only the level's generators are kept still");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "bool HudsonLanes_Watching()"), "the probe says whether it watches");
	Check(!Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), " made; the level's own NPCs, generators and hive kept still") &&
		!Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "the console's own); the level's own NPCs, generators and hive kept still"),
		"and its SUPPLY lines no longer say the level's NPCs are (lanes=yes, the one-alien probe, still keeps them all)");
	// dieroll=N (Bishop 11-20: "on every A/B and every full run", Drake: alieninoffice has 3 places, one rolled per run): the game's own QUANTUM_ROLL console variable,
	// QuantumObjectDieRollOveride, set before the level loads, so every alternate-location group takes place N mod its count and two runs have the same layout
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes dieroll=2", &plan) == 0 && plan.dieRollAsked && plan.dieRoll == 2, "the level's layout can be fixed");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes", &plan) == 0 && !plan.dieRollAsked, "and is the game's own random one unless asked");
	Refused("-hudson level=genshd1 frames=9000 play=yes dieroll=65536", kHudsonRefusedDieRollOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 play=yes dieroll=two", kHudsonRefusedDieRollOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 play=yes dieroll=1 dieroll=1", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "QuantumObjectDieRollOveride = plan.dieRoll;"), "the run sets the game's own roll before the level loads");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\"; quantum roll \""), "and the probe's MODE line reads it back");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($DieRoll -ge 0) { $arguments += \" dieroll=$DieRoll\" }"), "the run script can ask for it");
	// normals=yes, wireframe=yes (Bishop 11-20 for the owner: "when testing with hudson, can we turn on some wireframe or debug mode that allows me to see the aliens in
	// the dark?", "Showing normals would be enough/look cool"): the debug views, render only, off unless asked (avpx/renderer/shared/debug_view.h; Drake). They change how a pixel looks,
	// never what the game decides, so a stock run stays one: each is a renderer flag set before any level and read back in the run's first lines beside the stock flags
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes normals=yes", &plan) == 0 && plan.viewNormals && !plan.viewWireframe, "a run can ask for the normals view");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 wireframe=yes", &plan) == 0 && plan.viewWireframe && !plan.viewNormals, "or the wireframe, with or without play");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes", &plan) == 0 && !plan.viewNormals && !plan.viewWireframe, "and has neither unless it asks");
	Refused("-hudson level=genshd1 frames=9000 normals=no", kHudsonRefusedNormalsNotYes);

	// asplayer=yes: a run that plays as a player's game after its start. The gate itself is the first block's rows ("-hudson without -dev asks for no run"), unchanged
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 asplayer=yes", &plan) == 0 && plan.asPlayer, "a run can play as a player's game after its start (asplayer=yes)");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000", &plan) == 0 && !plan.asPlayer, "and plays with -dev unless it asks");
	Refused("-hudson level=genshd1 frames=9000 asplayer=no", kHudsonRefusedAsPlayerNotYes);
	Refused("-hudson level=genshd1 frames=9000 asplayer=yes asplayer=yes", kHudsonRefusedAskedTwice);
	Check(!HudsonPlan_IsAskedFor("-hudson level=genshd1 frames=9000 asplayer=yes"), "asplayer opens no run without -dev: the gate is the same");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes asplayer=yes normals=yes", kHudsonRefusedAsPlayerWithDebugView);
	Refused("-hudson level=genshd1 frames=9000 asplayer=yes wireframe=yes", kHudsonRefusedAsPlayerWithDebugView);
	Refused("-hudson level=genshd1 frames=9000 asplayer=yes normalcolours=yes", kHudsonRefusedAsPlayerWithDebugView);
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 asplayer=yes devkeytry=yes", &plan) == 0 && plan.asPlayer && plan.devKeyTry, "devkeytry=yes beside it, for the proof");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=9000 devkeytry=yes", &plan) == 0 && plan.devKeyTry && !plan.asPlayer, "and alone, for the control");
	Refused("-hudson level=genshd1 frames=9000 devkeytry=no", kHudsonRefusedDevKeyTryNotYes);
	Refused("-hudson level=genshd1 frames=9000 devkeytry=yes devkeytry=yes", kHudsonRefusedAskedTwice);
	{
		std::string const winmain = ReadSourceFile("avpx/game/main/winmain.cpp"), driver = ReadSourceFile("avpx/testing/hudson/hudson.cpp");

		Check(CountOf(winmain, "Hudson_AsPlayer()") == 1 && Has(winmain, "\t\tDevMode = 0;   // asplayer: a player's game from here"), "SOURCE: one place reads it, and it puts DevMode to 0");
		Check(ComesBefore(winmain, "devNumber(\"-shadowcasters=\")", "if (Hudson_AsPlayer())") && ComesBefore(winmain, "if (Hudson_AsPlayer())", "CommandLineHasWord(command_line, \"-intro\")"),
			"SOURCE: after the start's last -dev word is read, and before the menus or a level");
		Check(Has(winmain, "the launch words the start read with -dev:"), "SOURCE: and the log names the launch words the start read with -dev");
		Check(!Has(driver, "DevMode =") && !Has(driver, "extern int DevMode"), "SOURCE: the driver itself neither reads nor sets DevMode: its gate is the command line");
		Check(Has(driver, "DebouncedKeyboardInput[KEY_F7] = 1;") && ComesBefore(driver, "void Hudson_NetInput(void *playerStatus)", "DebouncedKeyboardInput[KEY_F7] = 1;"), "SOURCE: devkeytry presses F7 in the frame's own input");
	}
	Refused("-hudson level=genshd1 frames=9000 wireframe=on", kHudsonRefusedWireframeNotYes);
	Refused("-hudson level=genshd1 frames=9000 normals=yes normals=yes", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "DebugView_Set(plan.viewNormals, plan.viewNormalColours, plan.viewWireframe);"), "the run sets the views before any level");
	// the owner's correction 11-20: "When I said normal mode I meant display normals like we did on debugging shaders, not the ugly normal maps view": normals=yes is the
	// NORMAL LINES view (normal_lines.h, J with -dev: each polygon's normals stood up as lines over the lit scene), and the colours are their own word
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (plan.viewNormals)\n\t{\n\t\tNormalLinesOn = 1;"), "normals=yes switches the NORMAL LINES view on");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 normalcolours=yes", &plan) == 0 && plan.viewNormalColours && !plan.viewNormals, "normalcolours=yes is the colours, alone");
	Refused("-hudson level=genshd1 frames=9000 normalcolours=no", kHudsonRefusedNormalColoursNotYes);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "StockFlags_Words() + \"; \" + DebugView_Words()"), "the run's first log line reads them back beside the stock flags");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "\"MODE \" + StockFlags_Words() + \"; \" + DebugView_Words()"), "and the lane probe's MODE line");
	Check(Has(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"), "DebugView_NormalColours() && d3d.debugNormalsEffect != kNullEffectID ? d3d.debugNormalsEffect : d3d.mainEffect"),
		"the main list is drawn with the normals view's shaders only when asked, and they loaded");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Normals) { $arguments += \" normals=yes\" }") &&
		Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Wireframe) { $arguments += \" wireframe=yes\" }") &&
		Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($NormalColours) { $arguments += \" normalcolours=yes\" }"), "the run script can ask for them");

	// supply= (Bishop 11-20: "the probe makes a FIXED supply per run ... so two plots compare fairly in one run each"): with lanes=watch play=yes, the probe makes that many
	// aliens at supplyat=, one every supplyevery= seconds (10 without it), the console's own way, awake; the level's own NPCs, generators and hive are kept still
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes supply=4 supplyat=11000,1628,26302", &plan) == 0 && plan.supply == 4 && plan.supplyAtX == 11000 &&
		plan.supplyAtZ == 26302 && plan.supplyEvery == 10, "a fixed supply: 4 aliens at a place, one every 10 s");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes supply=2 supplyat=1,2,3 supplyevery=30", &plan) == 0 && plan.supplyEvery == 30, "every 30 s if asked");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes", &plan) == 0 && plan.supply == 0, "none unless asked: the level's own");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch standat=4,5,6 supply=4 supplyat=1,2,3", kHudsonRefusedSupplyWithoutPlay);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=4", kHudsonRefusedSupplyNeedsPlace);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supplyat=1,2,3", kHudsonRefusedSupplyNeedsPlace);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=0 supplyat=1,2,3", kHudsonRefusedSupplyOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=9 supplyat=1,2,3", kHudsonRefusedSupplyOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=4 supplyat=1,2,3 supplyevery=0", kHudsonRefusedSupplyOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=4 supply=4 supplyat=1,2,3", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonLanesAreOn = !plan.lanesWatch || plan.supply > 0;"), "with a supply the level's own are kept still, the supply's aliens move");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonLanes_Supply(plan.supply, plan.supplyAtX, plan.supplyAtY, plan.supplyAtZ, plan.supplyEvery, plan.supplyAround);"), "the probe is told the supply");
	// supplyat=around (Bishop 11-20, the owner's second stretch: "while you guys spawn aliens around him"): made around Hudson as he moves, in a room he can't see 15 to
	// 25 m from him, one every supplyevery= seconds while fewer than supply= are alive
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes supply=3 supplyat=around supplyevery=8", &plan) == 0 && plan.supply == 3 && plan.supplyAround &&
		plan.supplyEvery == 8, "aliens around him: up to 3 alive, one every 8 s");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes supply=3 supplyat=1,2,3", &plan) == 0 && !plan.supplyAround, "a place is a place");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=3 supplyat=Around", kHudsonRefusedPlaceNotThreeNumbers);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "ModuleCurrVisArray"), "a room he can't see: the game's own list of the rooms in his view");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "HudsonNav_MiddleOfRoom("), "the middle of a room, where a marine can stand (the game's own test)");
	// on his level, by his route ahead (hudson_supply.h; the first around run made them a storey up), and a far-away one frees its slot
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "HudsonSupply_Pick(") && Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "HudsonSupply_HoldsASlot("),
		"the room is chosen by hudson_supply.h's rule, and a slot freed by it");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "HudsonPlay_PlaceAhead("), "the places he walks to next come from his list");
	// supplyin= (the owner 11-20: "We need the extra alien spawners on those corridors"): made only in the named rooms of his route, out of his sight, on his level
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes supply=6 supplyin=pipes05,Object03,OPEN?11 supplyevery=5", &plan) == 0 && plan.supply == 6 &&
		std::string(plan.supplyIn) == "pipes05,Object03,OPEN?11" && plan.supplyEvery == 5, "aliens in the named rooms: up to 6, one every 5 s");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=6 supplyin=pipes05 supplyat=1,2,3", kHudsonRefusedSupplyInAndAt);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supplyin=pipes05", kHudsonRefusedSupplyNeedsPlace);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=6 supplyin=pipes05;del", kHudsonRefusedSupplyInName);
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=6 supplyin=", kHudsonRefusedSupplyInName);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonLanes_SupplyIn(plan.supplyIn);"), "the probe is told the rooms");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "HudsonSupply_PickIn("), "and picks among them by hudson_supply.h's rule");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($SupplyIn) { $arguments += \" supplyin=$SupplyIn\" }"), "the run script can ask for it");
	// supplyat=ahead (Bishop 22:3x, the moving full-run supply): in rooms on his way 15 to 40 m ahead along it; supplyopensky=<rooms>: where the gate times out at 30 s
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 lanes=watch play=yes supply=4 supplyat=ahead supplygate=ceiling supplyopensky=yard19,OPEN?11", &plan) == 0 &&
		plan.supplyAhead && !plan.supplyAround && std::string(plan.supplyOpenSky) == "yard19,OPEN?11", "aliens ahead on his way, the gate timing out in the open-sky rooms");
	Refused("-hudson level=genshd1 frames=9000 lanes=watch play=yes supply=4 supplyat=ahead supplyopensky=yard19;del", kHudsonRefusedSupplyInName);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonLanes_SupplyAhead(plan.supplyAhead, plan.supplyOpenSky);"), "the probe is told");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "HudsonSupply_PickAhead(") && Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "HudsonSupply_GateTimesOut("),
		"and picks by hudson_supply.h's rule, the gate timing out by it");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($SupplyOpenSky) { $arguments += \" supplyopensky=$SupplyOpenSky\" }"), "the run script can ask for it");
	// play's own flares in the run's result (the result's flares_thrown is flare='s, the holds' flares: it read 0 on runs that threw 16)
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "play_flares=%d"), "the run's result counts the flares he threw at aliens");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "Write(\"SUPPLY \""), "and says it, a SUPPLY line");
	// every hit on Hudson and every refill, a line each (the owner 11-20: "more ceiling crawling aliens him faster"; "hudson's getting more and more hurt")
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "Write(\"HIT f=\""), "each frame his health or armour goes down is a HIT line, with the alien nearest him");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "Write(\"REFILL f=\""), "and each time his health is filled up again, a REFILL line");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Supply -gt 0) { $arguments += \" supply=$Supply\" }"), "the run script can ask for it");
	// doorwalls=yes (Frost 11-20, Bishop for the owner: "He's choosing a closed door again, not shooting the galss"): a shut door is a wall on his grid till it opens,
	// and a prop he breaks gets him a new grid, built on its own thread; off unless asked
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes doorwalls=yes", &plan) == 0 && plan.playDoorWalls, "his way can keep to open doors");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes", &plan) == 0 && !plan.playDoorWalls, "and doesn't unless asked");
	Refused("-hudson level=genshd1 frames=9000 doorwalls=yes", kHudsonRefusedDoorWallsWithoutPlay);
	Refused("-hudson level=genshd1 frames=9000 play=yes doorwalls=no", kHudsonRefusedDoorWallsNotYes);
	Refused("-hudson level=genshd1 frames=9000 play=yes doorwalls=yes doorwalls=yes", kHudsonRefusedAskedTwice);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_DoorWalls(plan.playDoorWalls);"), "the run tells play");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "LookAtTheDoors(now);") && Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "HudsonNav_TheGridToSearch().SetShut(boxes);"),
		"which looks at the doors and shuts them on his grid");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "HudsonNav_StartANewGrid(") && Has(ReadSourceFile("avpx/testing/hudson/hudson_nav.cpp"), "bool HudsonNav_TookTheNewGrid("),
		"and gets a new grid after a prop breaks, swapped in when it's built");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_grid_level.cpp"), "object->SBflags.please_destroy_me"), "which leaves out a prop the game is about to take away");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($DoorWalls) { $arguments += \" doorwalls=yes\" }"), "the run script can ask for it");
	// ribbon=off (Bishop 11-20, the films for the public): his route isn't drawn on the floor
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes ribbon=off", &plan) == 0 && plan.playRibbonOff, "his ribbon can be left off a film");
	Refused("-hudson level=genshd1 frames=9000 play=yes ribbon=on", kHudsonRefusedRibbonNotOff);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_RibbonOff(plan.playRibbonOff);"), "the run tells play");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($RibbonOff) { $arguments += \" ribbon=off\" }"), "the run script can ask for it");
	// status=on (Bishop 11-20, the owner: "He got stuck now and I have no feedback why"): one line on the screen, his step, its kind and target, and what he's doing
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes status=on", &plan) == 0 && plan.playStatus, "his play can say what he's doing on the screen");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes", &plan) == 0 && !plan.playStatus, "and doesn't unless asked");
	Refused("-hudson level=genshd1 frames=9000 play=yes status=off", kHudsonRefusedStatusNotOn);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_ShowStatus(plan.playStatus);"), "the run tells play");
	Check(Has(ReadSourceFile("avpx/renderer/shared/d3d_render.cpp"), "HudsonPlay_StatusLine()"), "the renderer draws his line");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "char const *HudsonPlay_StatusLine()"), "which his play writes");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($Status) { $arguments += \" status=on\" }"), "the run script can ask for it");
	// rearguard=MM (the owner 22:24 and 22:27: "keep moving", "sprint to the end and just look back (and turn fast, 3x faster ...) if an alien comes within 5 meters
	// and shoot him in 300ms", "run backwards ... following his plotted course focusing the closest wall crawling item? Focus on the ceiling ones")
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes rearguard=5000", &plan) == 0 && plan.rearGuard == 5000, "he can sprint his way and look back at aliens within 5 m");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes", &plan) == 0 && plan.rearGuard == 0, "and doesn't unless asked");
	Refused("-hudson level=genshd1 frames=9000 play=yes rearguard=999", kHudsonRefusedRearGuardOutOfRange);
	Refused("-hudson level=genshd1 frames=9000 rearguard=5000", kHudsonRefusedRearGuardWithoutPlay);
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "HudsonPlay_RearGuard(plan.rearGuard);"), "the run tells play");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($RearGuard -gt 0) { $arguments += \" rearguard=$RearGuard\" }"), "the run script can ask for it");
	// filmclock=off (Bishop 11-20, the films for the public: the machine's clock stamped in the corner of a playing Hudson's film, for join-films, isn't wanted in a
	// solo film): no stamp; a siege's or a net pair's film keeps it unless asked
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes filmclock=off", &plan) == 0 && plan.filmClockOff, "the clock can be left out of a film");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=90000 play=yes", &plan) == 0 && !plan.filmClockOff, "and is in it unless asked");
	Refused("-hudson level=genshd1 frames=9000 play=yes filmclock=on", kHudsonRefusedFilmClockNotOff);
	// A pair's films are clocked too since 2026-12-03 (clockFilm), and the frame number goes under the clock
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "bool const clockFilm = plan.siegeRoom[0] || plan.play || plan.netMode != kHudsonNetNone;") &&
		Has(ReadSourceFile("avpx/testing/hudson/hudson.cpp"), "if (clockFilm && !plan.filmClockOff &&"), "the film writer leaves the stamp out");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($FilmClockOff) { $arguments += \" filmclock=off\" }"), "the run script can ask for it");
	Check(Has(ReadSourceFile("tools/hudson/run-hudson.ps1"), "if ($SupplyAt) { $arguments += \" supplyat=$($SupplyAt -replace 'm', '-')\" }"),
		"and supplyat= only when it's said (an empty one ended a supplyin= batch with exit 21), a minus written m as -StandAt's (a word starting with - would read as a parameter's name)");

	// his laps of the stretch for at most 3 minutes (Bishop 11-20, with Drake's test generator)
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_lanes.cpp"), "long long playMost = 180LL * 65536;"), "he plays for at most 3 minutes of game time, unless watchmost= says longer");
	// his list is goto lines (hudson_play_steps.h): the first v3 run (11-20 16:08) went past every "walk" step unwalked, as no switch had its name
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "if (!target && step.kind != kHudsonPlayGoTo)"), "a goto needs no object of its name: he walks there");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "case kHudsonPlayGoTo:"), "and the step is done when he gets there");
	// he crouches by the measured ceiling, not by a room's airduct flag (the owner 11-20: "he's crouching like aliens"; "hudson doesn't need to follow that flag")
	Check(!Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "MODULEFLAG_AIRDUCT"), "playing, he never reads a room's airduct flag");
	Check(Has(ReadSourceFile("avpx/testing/hudson/hudson_play.cpp"), "OnlyCrouchedFits("), "he crouches where only a crouched marine fits, measured on his grid");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_marine.cpp"), "MODULEFLAG_AIRDUCT"), "the game's own marines still crawl by the flag (bh_marine.cpp unchanged)");

	// what each alien read, told to the probe by the alien's own code at the moment it read it (one alien's route is gone by the frame's end when several search)
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_near.cpp"), "HudsonLanes_AlienBefore(sbPtr);") && Has(ReadSourceFile("avpx/game/creatures/bh_near.cpp"), "HudsonLanes_AlienAfter(sbPtr);"), "the near alien tells the probe before and after its state runs");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_ais.cpp"), "HudsonLanes_Searched(sbPtr, targetPosition, velocityDirection, found);"), "and each waypoint search what it found");
}

// stock=yes: every flag of stock_flags.h off before any level, 1999's aliens for the lane probe (the owner 2026-11-20, through Bishop: "we need any new
// behavior we added behind a flag in AVPX or these tests mean nothing"). Added 2026-11-20 by Melanikus (Vasquez) for the AvP port.
static void CheckStockWord()
{
	puts("stock=");

	HudsonPlan plan;
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=5 stock=yes", &plan) == 0 && plan.stock, "a run can play with every flag off");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=5", &plan) == 0 && !plan.stock, "without the word, every flag is on, as for every player");
	Check(HudsonPlan_Read("-hudson level=genshd1 frames=5 stock=yes floorislava=off", &plan) == 0 && plan.stock && plan.floorIsLavaOff,
		"and with floorislava=off beside it (the switch turns that one off too, through the same OFF)");
	Refused("-hudson level=genshd1 frames=5 stock=no", kHudsonRefusedStockNotYes);
	Refused("-hudson level=genshd1 frames=5 stock=", kHudsonRefusedStockNotYes);
	Refused("-hudson level=genshd1 frames=5 stock=YES!", kHudsonRefusedStockNotYes);
	Refused("-hudson level=genshd1 frames=5 stock=yes stock=yes", kHudsonRefusedAskedTwice);
}

// What tools/hudson/join-films believes about its command line and about a film, which are both from outside
static void SecondsAre(const char *text, long expected)
{
	long got = -1;
	char words[200];

	_snprintf(words, sizeof(words) - 1, "[%s] is read as %ld ms", text, expected);
	words[sizeof(words) - 1] = 0;
	Check(JoinFilms_ReadSeconds(text, &got) == 0 && got == expected, words);
}

static void SecondsRefused(const char *text, const char *reason)
{
	long got = -1;
	char words[300];

	_snprintf(words, sizeof(words) - 1, "[%s] is refused: %s", text ? text : "nothing", reason);
	words[sizeof(words) - 1] = 0;
	const char *const why = JoinFilms_ReadSeconds(text, &got);
	Check(why != 0 && strcmp(why, reason) == 0 && got == -1, words);
}

static void TestFilmJoining()
{
	printf("What join-films believes:\n");

	SecondsAre("7.4", 7400);
	SecondsAre("7.053", 7053);
	SecondsAre("85.97", 85970);
	SecondsAre("0", 0);
	SecondsAre("12", 12000);
	SecondsAre("3600", 3600000);
	SecondsRefused("", kJoinFilmsSecondsMissing);
	SecondsRefused(0, kJoinFilmsSecondsMissing);
	SecondsRefused("7,4", kJoinFilmsSecondsHaveAComma);
	SecondsRefused("00001", kJoinFilmsSecondsTooManyFigures);
	SecondsRefused("7.4567", kJoinFilmsSecondsTooManyFigures);
	SecondsRefused(".5", kJoinFilmsSecondsNotANumber);
	SecondsRefused("-7", kJoinFilmsSecondsNotANumber);
	SecondsRefused("7.", kJoinFilmsSecondsNotANumber);
	SecondsRefused("7.4x", kJoinFilmsSecondsNotANumber);
	SecondsRefused("7.4.1", kJoinFilmsSecondsNotANumber);
	SecondsRefused(" 7", kJoinFilmsSecondsNotANumber);
	SecondsRefused("3600.001", kJoinFilmsSecondsTooMany);

	// A picture of ten rows of 40 bytes, in a buffer of 400 that starts at 1000
	Check(JoinFilms_RowsFit(1000, 40, 10, 40, 1000, 400), "rows stored top down that fill their buffer exactly fit");
	Check(!JoinFilms_RowsFit(1000, 40, 10, 40, 1000, 399), "but not with one byte fewer");
	Check(!JoinFilms_RowsFit(999, 40, 10, 40, 1000, 400), "nor starting one byte before the buffer");
	Check(JoinFilms_RowsFit(1360, -40, 10, 40, 1000, 400), "rows stored bottom up fit, counted down from the last row in the buffer");
	Check(!JoinFilms_RowsFit(1359, -40, 10, 40, 1000, 400), "but not if the last one starts a byte before the buffer");
	Check(!JoinFilms_RowsFit(1361, -40, 10, 40, 1000, 400), "nor if the first goes a byte past its end");
	Check(!JoinFilms_RowsFit(1000, 39, 10, 40, 1000, 400), "rows longer than the step between them don't fit");
	Check(!JoinFilms_RowsFit(1000, 40, 0, 40, 1000, 400), "and a picture of no rows isn't one");

	Check(JoinFilms_ApertureFits(0, 0, 1920, 1080, 1920, 1088), "a film's shown part can be smaller than its picture");
	Check(JoinFilms_ApertureFits(0, 8, 1920, 1080, 1920, 1088), "and lower down in it");
	Check(!JoinFilms_ApertureFits(0, 9, 1920, 1080, 1920, 1088), "but not going past its bottom");
	Check(!JoinFilms_ApertureFits(1, 0, 1920, 1080, 1920, 1088), "nor past its right side");
	Check(!JoinFilms_ApertureFits(-1, 0, 1920, 1080, 1920, 1088), "nor starting left of it");
	Check(!JoinFilms_ApertureFits(0, -1, 1920, 1080, 1920, 1088), "nor above it");
	Check(!JoinFilms_ApertureFits(0, 0, 0, 1080, 1920, 1088), "and a shown part of no size isn't one");

	std::string const join = ReadSourceFile("tools/hudson/join-films.cpp");

	Check(Has(join, "JoinFilms_ReadSeconds(picture ? argv[3] : argv[2], &milliseconds)") && !Has(join, "atof("), "join-films reads its seconds with that, and with nothing else");
	Check(Has(join, "bool const fits = JoinFilms_RowsFit(") && Has(join, "if (fits)") && ComesBefore(join, "bool const fits = JoinFilms_RowsFit(", "memcpy("), "it reads no picture until its rows are known to fit");
	Check(Has(join, "!= INVALID_FILE_ATTRIBUTES") && CountOf(join, "if (AlreadyThere(outPath))") == 2, "and it writes over no file that's already there, a source film included");
}

static void TestTheGridInTheGame()
{
	// Only the game can show this works. These read the source for the lines it depends on.
	std::string const navCode = ReadSourceFile("avpx/testing/hudson/hudson_nav.cpp");
	std::string const gridLevel = ReadSourceFile("avpx/testing/hudson/hudson_grid_level.cpp");

	Check(navCode.find("uintptr_t const thread = _beginthreadex(NULL, 0, GridThread, NULL, 0, NULL);") != std::string::npos, "the grid is built on a thread of its own, off the frame path");
	Check(navCode.find("if (navUsesTheGrid)\n\t{\n\t\tStartBuildingTheGrid();") != std::string::npos, "and only if the run asked for it, so a normal game pays nothing");
	Check(navCode.find("if (StillWaitingForTheGrid())\n\t{\n\t\treturn true;") != std::string::npos, "and he waits for it, not wandering off without a map");
	Check(navCode.find("(navUsesTheGrid && mapHasHadItsTurn && lastSearchFoundAWay && theMap.HasComeToTheEnd(place.vx, place.vz))") != std::string::npos, "and the end of a way it found is arriving, but only for a way found on this leg");
	Check(navCode.find("SaveThisWay(frame, search == kHudsonNavFound);") != std::string::npos, "every way it plans is kept");
	Check(navCode.find("SaveHisTrail(marine, frame);") != std::string::npos, "and the trail he really walked");
	Check(gridLevel.find("corners[count] >= shape->numpoints") != std::string::npos, "a polygon's corner that isn't one of its shape's points isn't trusted");
	Check(gridLevel.find("normalPlace >= 0 && (int64_t)normalPlace + 3 <= (int64_t)shape->numitems * 3") != std::string::npos, "and nor is a normal outside its list");
	Check(gridLevel.find("type == I_BehaviourLift || type == I_BehaviourPlatform || type == I_BehaviourTrackObject") != std::string::npos, "a lift's car or anything on a track doesn't count as where it stands");
	Check(gridLevel.find("status->typeId == IOT_Static || status->typeId == IOT_Furniture") != std::string::npos, "and nor do things to pick up");
	Check(gridLevel.find("(module->m_flags & MODULEFLAG_AIRDUCT) != 0") != std::string::npos, "and a room marked as an air duct is where he crawls");
}

// Each alien's own blows (added 2026-11-11 by Melanikus (Third) for the AvP port, #109): a blow on him is put down to the alien whose claw it
// is, by its name, and never to whichever alien a run watches; and in play=yes every alien that comes for him has lines of its own. Only the
// game can show it works; these read the source for the lines it depends on.
static void TestEachAliensOwnBlows()
{
	std::string const nearCode = ReadSourceFile("avpx/game/creatures/bh_near.cpp");
	std::string const hudson = ReadSourceFile("avpx/testing/hudson/hudson.cpp");
	std::string const strikes = Between(hudson, "void Hudson_AlienStrikes(const STRATEGYBLOCK *alien)\n{", "\n}\n");
	std::string const noted = Between(hudson, "void Hudson_NoteDamage(STRATEGYBLOCK *target, int ammunition)\n{", "\n}\n");
	std::string const played = Between(hudson, "void Hudson_PlayInput(void *playerStatus)\n{", "static bool started = false;");

	Check(Has(nearCode, "\t\t\t\t\tHudson_AlienStrikes(sbPtr);\n\n\t\t\t\t\tif (alienStatusPointer->Target->SBdptr->HModelControlBlock) {")
		&& Has(nearCode, "\t\t\t\t\t}\n\n\t\t\t\t\tHudson_AlienStrikes(NULL);\n")
		&& Has(nearCode, "\t\t\t\t\tHudson_AlienStrikes(sbPtr);   // Hudson's runs only, as above (added 2026-11-11)\n\t\t\t\t\tCauseDamageToObject(alienStatusPointer->Target,"),
		"both of an alien's claws say which alien it is, just before the damage, and clear it just after");
	Check(Has(strikes, "\n{\n\tif (!HudsonRunIsOn)\n\t{\n\t\treturn;\n\t}\n\n\tstrikingAlien = alien;"),
		"which alien a claw is is kept only in a run, and nothing else is done with it there");
	Check(Has(hudson, "bool const theWatchedAliensOwn = strikingAlien && watchAlienNamed && NAME_ISEQUAL(strikingAlien->SBname, watchAlienName);")
		&& Has(hudson, "if (plan.watchAlien && watchFirstBlowAt == 0 && marineStage == kMarineFighting && theWatchedAliensOwn)"),
		"a watch's first blow is only its own alien's, by its name, never any blow after it was made");
	Check(Has(noted, "if (plan.play && strikingAlien && target && Player && target == Player->ObStrategyBlock)\n\t{\n\t\tAlienComingStruck(strikingAlien);"),
		"in play=yes, a claw on him is that alien's first blow, if it's its first");
	Check(Has(played, "TrackTheAliensComing(Player ? Player->ObStrategyBlock : 0);"),
		"and every alien that comes for him is followed, once a frame of play=yes");
}

// A word after a switch is refused aloud, named (added 2026-12-15 for the AvP port): it was dropped without a word, and a run asked for lamp=on after -renderscreenat=200 had no lamp
static void CheckWordsAfterASwitch()
{
	printf("Words after a switch:\n");

	HudsonPlan plan;

	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300 lamp=on", &plan) == 0 && plan.lampOn, "a word before any switch is read as it was");
	Check(HudsonPlan_Read("-dev -renderscreenat=200 -hudson level=genshd1 frames=300 lamp=on", &plan) == 0 && plan.lampOn, "and a switch BEFORE -hudson changes nothing");
	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300 -renderscreenat=200", &plan) == 0, "a switch after the words, with nothing after it, is the game's own and is let through");
	Check(HudsonPlan_Read("-hudson frames=5 seconds=10 level=stat101_m -dev -w", &plan) == 0, "a switch and a lone letter after it are still no word");
	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300 -simchecksum=50 -renderscreenat=200", &plan) == 0, "switches with = of their own are no words");

	Refused("-dev -hudson level=genshd1 frames=300 -renderscreenat=200 lamp=on", "lamp= comes after a -switch, so the run does not read it: Hudson's words go right after -hudson, before any other -switch");
	Refused("-dev -hudson level=genshd1 -simchecksum=50 frames=300", "frames= comes after a -switch, so the run does not read it: Hudson's words go right after -hudson, before any other -switch");
	Refused("-dev -hudson level=genshd1 frames=300 -rendersun   visionmode=thermal  visionat=150", "visionmode= comes after a -switch, so the run does not read it: Hudson's words go right after -hudson, before any other -switch");
	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300 -w 640 =x", &plan) == 0, "a token with no name before its = is no word");
	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300 -w abc= -x", &plan) == 0, "nor one with nothing after it");
}

// visionmode= and visionat= (added 2026-12-15 for the AvP port): the game's vision modes put on at a frame, with no key
static void CheckVisionWords()
{
	printf("The vision words:\n");

	HudsonPlan plan;
	char const *const names[6] = { "normal", "alien", "image", "thermal", "seealiens", "predtech" };

	for (int n = 0; n < 6; n++)
	{
		char words[200];

		_snprintf(words, sizeof(words) - 1, "-dev -hudson level=genshd1 frames=300 visionmode=%s", names[n]);
		words[sizeof(words) - 1] = 0;
		Check(HudsonPlan_Read(words, &plan) == 0 && plan.visionMode == n + 1 && plan.visionAtFrame == 0, (std::string("visionmode=") + names[n] + " is mode " + std::to_string(n + 1) + ", at the default frame").c_str());
	}

	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300 visionmode=thermal visionat=150", &plan) == 0 && plan.visionMode == 4 && plan.visionAtFrame == 150, "visionat= says the frame");
	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300 visionat=1 visionmode=alien", &plan) == 0 && plan.visionAtFrame == 1 && plan.visionMode == 2, "in either order, the first frame too");
	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300 visionmode=predtech visionat=100000", &plan) == 0 && plan.visionAtFrame == 100000, "and the last");
	Check(HudsonPlan_Read("-dev -hudson level=genshd1 frames=300", &plan) == 0 && plan.visionMode == 0 && plan.visionAtFrame == 0, "no word asks for nothing");

	Refused("-dev -hudson level=genshd1 frames=300 visionmode=banana", "visionmode= isn't normal, alien, image, thermal, seealiens or predtech");
	Refused("-dev -hudson level=genshd1 frames=300 visionmode=", "visionmode= isn't normal, alien, image, thermal, seealiens or predtech");
	Refused("-dev -hudson level=genshd1 frames=300 visionmode=thermal visionmode=alien", "something after -hudson is there twice");
	Refused("-dev -hudson level=genshd1 frames=300 visionmode=thermal visionat=0", "visionat= isn't a frame number from 1 to 100000");
	Refused("-dev -hudson level=genshd1 frames=300 visionmode=thermal visionat=100001", "visionat= isn't a frame number from 1 to 100000");
	Refused("-dev -hudson level=genshd1 frames=300 visionmode=thermal visionat=soon", "visionat= isn't a frame number from 1 to 100000");
	Refused("-dev -hudson level=genshd1 frames=300 visionmode=thermal visionat=5 visionat=6", "something after -hudson is there twice");
	Refused("-dev -hudson level=genshd1 frames=300 visionat=150", "visionat= is the frame visionmode= puts its mode on, so it needs visionmode=");
}

int main()
{
	CheckWordsAfterASwitch();
	CheckVisionWords();
	CheckBotFight();
	CheckFriendlyFire();
	CheckFloorIsLavaWord();
	CheckLanesWord();
	CheckStockWord();
	TestTheGridInTheGame();
	TestEachAliensOwnBlows();
	TestTheHoldInTheGame();
	printf("What a Hudson run has been asked to do:\n");

	TestWhoAsked();
	TestGoodPlans();
	TestBadPlans();
	TestFolders();
	TestMarinePlans();
	TestWallPlans();
	TestPicturesNames();
	TestWallSpots();
	TestWallViews();
	TestTheWaysOfDrawing();
	TestTheRealGame();
	TestTourAndSharedMachine();
	TestFilmJoining();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "All checks passed");

	return checksFailed ? 1 : 0;
}
