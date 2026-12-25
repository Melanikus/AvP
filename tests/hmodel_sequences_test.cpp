// A test of the model lookups that must not crash on a model that is not there (avpx/engine/world/hmodel_sequences.h, and InitHModelSequence in hmodel.cpp).
// Written 2026-12-20 for the AvP port.
//
// WHAT WENT WRONG. The player's weapon model comes from a HUD file of the game's (avp_huds/marwep.rif and its kin). A file that is damaged, is another file under that name, or has no hierarchy
// leaves the weapon's controller empty, and the first weapon state asked InitHModelSequence for a sequence of it: GetSequencePointer read a number out of a section that was not there (address 0x38
// of nothing) and the game, or the editor drawing a level, ended with a segmentation fault. A release build leaves out the GLOBALASSERT that stood on the way.
//
// WHAT THIS RUNS. The game's real InitHModelSequence (hmodel.cpp is built into this test) on models made by hand in memory, no game file read:
//   - a controller with no model at all (what a HUD file without the hierarchy leaves): refused, the controller is left exactly as it was, and the words (which name the sequence and say the model was
//     never made) reach the log, once for each kind of sequence however many times it is asked;
//   - a model whose section has no sequences, and one whose sequence has no frames: the same;
//   - a model that can play (the control: the refusals are not an InitHModelSequence that refuses everything): the controller starts its sequence;
//   - the pure lookups of hmodel_sequences.h: HModel_FindSequence (none for no section, none for a section without sequences, the number asked for, the first one for a number the file lacks),
//     HModel_WhyNotStarted, and HModel_WhyItCannotPlay (a section far down that lacks a sequence is found and named; a chain too deep is refused).
//   - the same for a model that is not there at all (a NULL root, as GetNamedHierarchyFromLibrary gives for a hierarchy its file lacks): Create_HModel, InitHModelSequence (above), InitHModelTweening,
//     Transmogrify_HModels, TrimToTemplate and ProveHModel_Far each leave an empty controller as it was and say so once for the place that asked;
//   - the loader (projload.cpp, which is not built here: its text is read): a section with no animation sequence, and a sequence with no frames, are refused as the model is built;
//   - the delta starters, Add_Delta_Sequence and Start_Delta_Sequence, on an empty controller and on a dispelled one (it still names its old root section, with no section data): the delta is made and linked, never NULL,
//     and is inert (Active and Playing 0, no frame or time read, the time asked for or a whole second for -1, timer_increment to match), and the words reach the log once for each starter; a model that can play is the control;
//   - Dispel_HModel run twice on a controller that has a delta: the list is freed once, and the controller no longer names it.
// RED BEFORE THE FIX: on the code as it was, the first InitHModelSequence on the empty controller ends the test with the segmentation fault (no line after "empty controller" is printed).
// The same for the delta starters: the first Add_Delta_Sequence on the empty controller ends the test with a segmentation fault. And without the NULL at the end of Dispel_HModel, "Dispel_HModel leaves Deltas NULL" fails and the second Dispel frees the list again.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "3dc.h"
#include "hmodel.h"
#include "dynblock.h"
#include "hmodel_sequences.h"
#include "strategy_def.h"
#include "level_numbers.h"
#include "logstring.h"
#include "save_checks.h"   // Save_TakeName and SaveName: a delta named by a name taken out of a save (added 2026-12-22 for the AvP port)

static int checksFailed = 0;
static int checksRun = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// the game's log, which the refusal writes its words to: here it keeps them
static std::vector<std::string> logged;

void LogErrorString(const std::string &errorString)
{
	logged.push_back(errorString);
}

// the one fixed-point call the started sequence makes (the real one is in the game's maths files, which this test does not build): 16.16 numbers
int DIV_FIXED(int a, int b)
{
	return b ? (int)(((long long)a << 16) / b) : 0;
}

// the game's memory calls (mem3dc.h declares them C; the game's own are in the memory files, which this test does not build): malloc and free, each COUNTED, so the
// delta rows can say a repeat load allocates nothing and a removed delta frees all it took (added 2026-12-22 for the AvP port)
static int allocations = 0;
static int frees = 0;
extern "C" void *AllocMem(size_t size) { allocations++; return malloc(size ? size : 1); }
extern "C" void DeallocMem(void *at) { if (at) { frees++; } free(at); }

static KEYFRAME_DATA oneFrame;

// One folder up from this file's, the game's source files (/FC in the .args makes __FILE__ the whole path); empty if one can't be read
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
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

// a hierarchy that can play, to hand to the template calls
static SEQUENCE ghostSequence[1];
static SECTION playableRootForGhosts;

// A section with the given number of sequences (each starting at oneFrame, or at nothing), no children
static SECTION MadeSection(int sequences, SEQUENCE *array, SECTION **children = NULL)
{
	SECTION section;
	memset(&section, 0, sizeof(section));
	section.num_sequences = sequences;
	section.sequence_array = array;
	section.Children = children;
	section.Section_Name = const_cast<char *>("made");
	return section;
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);

	ghostSequence[0].first_frame = &oneFrame;
	playableRootForGhosts.num_sequences = 1;
	playableRootForGhosts.sequence_array = ghostSequence;   // a crash must not take the lines before it with it

	// ---- the pure lookups
	puts("The lookups:");
	SEQUENCE good[2];
	memset(good, 0, sizeof(good));
	good[0].sequence_id = 7;
	good[0].first_frame = &oneFrame;
	good[1].sequence_id = 9;
	good[1].first_frame = &oneFrame;
	SECTION withTwo = MadeSection(2, good);
	SECTION none = MadeSection(0, NULL);
	SECTION countButNoArray = MadeSection(3, NULL);

	Check(HModel_FindSequence(NULL, 7) == NULL, "no section: no sequence");
	Check(HModel_FindSequence(&none, 7) == NULL, "a section with no sequences: none");
	Check(HModel_FindSequence(&countButNoArray, 7) == NULL, "a count with no array behind it: none");
	Check(HModel_FindSequence(&withTwo, 9) == &good[1], "the number asked for is found");
	Check(HModel_FindSequence(&withTwo, 1234) == &good[0], "a number the section lacks gives its first sequence (as the game has always taken it)");

	HMODELCONTROLLER empty;
	memset(&empty, 0, sizeof(empty));
	Check(HModel_WhyNotStarted(NULL, &good[0]) != NULL, "no controller: refused in words");
	Check(HModel_WhyNotStarted(&empty, &good[0]) != NULL && strstr(HModel_WhyNotStarted(&empty, &good[0]), "never made") != NULL, "an empty controller (no model): refused, and the words say the model was never made");

	// ---- the game's own InitHModelSequence on the empty controller: the crash
	puts("InitHModelSequence on a controller with no model (the empty controller):");
	empty.Sequence_Type = 55;
	empty.Playing = 0;
	empty.Looped = 0;
	HMODELCONTROLLER const before = empty;
	InitHModelSequence(&empty, 10, 3, ONE_FIXED >> 3);
	Check(memcmp(&before, &empty, sizeof(empty)) == 0, "the empty controller is left exactly as it was (and the program is still running)");
	Check(logged.size() == 1 && logged[0].find("type 10, number 3") != std::string::npos && logged[0].find("never made") != std::string::npos, "one line in the log names the sequence and says why: " + (logged.empty() ? std::string("(none)") : logged[0]));
	InitHModelSequence(&empty, 10, 3, ONE_FIXED >> 3);
	InitHModelSequence(&empty, 10, 3, ONE_FIXED);
	Check(logged.size() == 1, "the same sequence asked twice more adds no line (said once)");
	InitHModelSequence(&empty, 10, 4, ONE_FIXED);
	Check(logged.size() == 2, "another sequence of the same model is said again, once");

	// ---- a model whose section has no sequences, one whose sequence has no frames
	puts("A model with no sequence, a sequence with no frames:");
	HMODELCONTROLLER noSequences;
	memset(&noSequences, 0, sizeof(noSequences));
	noSequences.Root_Section = &none;
	SECTION_DATA aData;
	memset(&aData, 0, sizeof(aData));
	noSequences.section_data = &aData;
	HMODELCONTROLLER const noSequencesBefore = noSequences;
	InitHModelSequence(&noSequences, 11, 5, ONE_FIXED);
	Check(memcmp(&noSequencesBefore, &noSequences, sizeof(noSequences)) == 0 && logged.size() == 3 && logged[2].find("no animation sequences") != std::string::npos, "a section with no sequences: refused, left as it was, said");

	SEQUENCE noFrames[1];
	memset(noFrames, 0, sizeof(noFrames));
	noFrames[0].sequence_id = LevelNumbers_SequenceID(12, 6);
	SECTION withNoFrames = MadeSection(1, noFrames);
	HMODELCONTROLLER noFramesController;
	memset(&noFramesController, 0, sizeof(noFramesController));
	noFramesController.Root_Section = &withNoFrames;
	noFramesController.section_data = &aData;
	HMODELCONTROLLER const noFramesBefore = noFramesController;
	InitHModelSequence(&noFramesController, 12, 6, ONE_FIXED);
	Check(memcmp(&noFramesBefore, &noFramesController, sizeof(noFramesController)) == 0 && logged.size() == 4 && logged[3].find("no frames") != std::string::npos, "a sequence with no frames: refused, left as it was, said");

	// ---- the whole hierarchy
	puts("The whole hierarchy (HModel_WhyItCannotPlay):");
	SEQUENCE leafSequence[1];
	memset(leafSequence, 0, sizeof(leafSequence));
	leafSequence[0].first_frame = &oneFrame;
	SECTION leafGood = MadeSection(1, leafSequence);
	SECTION leafBad = MadeSection(0, NULL);
	leafBad.Section_Name = const_cast<char *>("the camera");
	SECTION *childrenOk[] = { &leafGood, NULL };
	SECTION *childrenBad[] = { &leafGood, &leafBad, NULL };
	SECTION rootOk = MadeSection(1, leafSequence, childrenOk);
	SECTION rootBad = MadeSection(1, leafSequence, childrenBad);
	char const *named = NULL;
	Check(HModel_WhyItCannotPlay(&rootOk, &named) == NULL && named == NULL, "a hierarchy whose every section has a sequence with a frame can play");
	char const *const why = HModel_WhyItCannotPlay(&rootBad, &named);
	Check(why != NULL && named != NULL && strcmp(named, "the camera") == 0, "a section below the root that has no sequence is found and NAMED (the camera)");
	Check(HModel_WhyItCannotPlay(NULL, &named) != NULL, "no hierarchy at all: refused");

	std::vector<SECTION> chain(70);
	std::vector<SECTION *> links(70 * 2);

	for (size_t i = 0; i < chain.size(); i++)
	{
		chain[i] = MadeSection(1, leafSequence);
		links[i * 2] = (i + 1 < chain.size()) ? &chain[i + 1] : NULL;
		links[i * 2 + 1] = NULL;
		chain[i].Children = (i + 1 < chain.size()) ? &links[i * 2] : NULL;
	}

	char const *const deep = HModel_WhyItCannotPlay(&chain[0], &named);
	Check(deep != NULL && strstr(deep, "too deep") != NULL, "sections nested 70 deep are refused (a bound: nothing from a file can make the walk run away)");

	// ---- a model that is not there at all (NULL root): the five other ways in
	puts("A model that is not there (a NULL root):");
	HMODELCONTROLLER gone;
	memset(&gone, 0xA5, sizeof(gone));   // a controller in memory that held something else (a corpse's block comes from malloc), not a zeroed static
	size_t const goneLogged = logged.size();
	Create_HModel(&gone, NULL);
	Check(gone.Root_Section == NULL && gone.section_data == NULL && gone.Playing == 0, "Create_HModel with no root leaves the controller with no model, not playing");
	Check(gone.Deltas == NULL && gone.keyframe_flags == 0 && gone.FrameStamp == -1 && gone.Tweening == 0 && gone.Looped == 0 && gone.LoopAfterTweening == 0 && gone.DisableSounds == 0 && gone.Seconds_For_Sequence == ONE_FIXED, "and EVERY field of it is set, not only those three (Deltas NULL, flags 0, frame stamps -1: none is what the memory held)");
	Check(logged.size() == goneLogged + 1 && logged.back().find("Create_HModel") != std::string::npos, "and says so, naming Create_HModel");
	Create_HModel(&gone, NULL);
	Check(logged.size() == goneLogged + 1, "the same place asking again adds no line");

	{
		// what every thing made from a controller ends with: Dispel_HModel frees what Deltas names and the section data; on a controller that was never given a model it must free nothing
		HMODELCONTROLLER copy = gone;
		Dispel_HModel(&copy);
		Check(copy.Deltas == NULL && copy.section_data == NULL, "Dispel_HModel on it frees nothing and comes back (it did free what the heap had left in Deltas)");
	}

	// ---- a delta sequence asked of a controller that has no model: the delta is made, inert; it must not read a sequence that is not there (the game ended with a segmentation fault)
	puts("A delta added to and started on a controller with no model:");
	{
		auto const linesAbout = [](char const *place) { size_t n = 0; for (std::string const &line : logged) { if (line.find(place) != std::string::npos) { n++; } } return n; };

		HMODELCONTROLLER noModel;
		memset(&noModel, 0, sizeof(noModel));
		DELTA_CONTROLLER *const added = Add_Delta_Sequence(&noModel, const_cast<char *>("TailX"), 10, 3, ONE_FIXED >> 1);
		Check(added != NULL && Get_Delta_Sequence(&noModel, const_cast<char *>("TailX")) == added, "Add_Delta_Sequence on an empty controller gives a delta, and it is found by its name");
		Check(added != NULL && added->Active == 0 && added->Playing == 0 && added->timer == 0 && added->lastframe_timer == -1 && added->Looped == 0 && added->my_hmodel_controller == &noModel, "it is inert: not active, not playing, timer 0, the frame stamp -1, not looped, and it names its controller");
		Check(added != NULL && added->seconds_for_sequence == (ONE_FIXED >> 1) && added->timer_increment == DIV_FIXED(ONE_FIXED, ONE_FIXED >> 1), "it takes the time it was asked for");
		Check(added != NULL && added->sequence_type == 10 && added->sub_sequence == 3 && strcmp(added->id, "TailX") == 0, "and the kind and name it was asked for");

		DELTA_CONTROLLER *const owns = Add_Delta_Sequence(&noModel, const_cast<char *>("TailY"), 10, 4, -1);
		Check(owns != NULL && owns->seconds_for_sequence == ONE_FIXED && owns->timer_increment == DIV_FIXED(ONE_FIXED, ONE_FIXED), "asking for the sequence's own time (-1) gives a whole second, as no sequence is there to ask");
		DELTA_CONTROLLER *const instant = Add_Delta_Sequence(&noModel, const_cast<char *>("TailZ"), 10, 5, 0);
		Check(instant != NULL && instant->seconds_for_sequence == 0 && instant->timer_increment == 0, "0 seconds is still 0 seconds, with no step to take");
		Check(linesAbout("Add_Delta_Sequence") == 1, "the log says Add_Delta_Sequence's model is not there once over three calls");

		// a controller dispelled: it still names the root section it had, but its section data is gone (Dispel_HModel), so the root section must not be read
		SEQUENCE withFrame[1];
		memset(withFrame, 0, sizeof(withFrame));
		withFrame[0].sequence_id = LevelNumbers_SequenceID(10, 3);
		withFrame[0].first_frame = &oneFrame;
		withFrame[0].Time = ONE_FIXED * 3;
		SECTION modelSection = MadeSection(1, withFrame);
		HMODELCONTROLLER dispelledModel;
		memset(&dispelledModel, 0, sizeof(dispelledModel));
		dispelledModel.Root_Section = &modelSection;
		Check(HModel_HasModel(&dispelledModel) == false && HModel_HasModel(&noModel) == false && HModel_HasModel(NULL) == false, "HModel_HasModel: no model for a controller with no section data, even if it names a root section, and none for no controller");
		DELTA_CONTROLLER *const staleAdded = Add_Delta_Sequence(&dispelledModel, const_cast<char *>("Stale"), 10, 3, -1);
		Check(staleAdded != NULL && staleAdded->Active == 0 && staleAdded->Playing == 0 && staleAdded->seconds_for_sequence == ONE_FIXED, "on a dispelled controller the delta is inert too, and does not take the time of the sequence the root section names");

		// starting it
		staleAdded->Playing = 1;
		staleAdded->Active = 0;
		Start_Delta_Sequence(staleAdded, 10, 3, ONE_FIXED >> 2);
		Check(staleAdded->Playing == 0 && staleAdded->Active == 0 && staleAdded->timer == 0 && staleAdded->seconds_for_sequence == (ONE_FIXED >> 2) && staleAdded->timer_increment == DIV_FIXED(ONE_FIXED, ONE_FIXED >> 2),
			"Start_Delta_Sequence on it leaves it stopped, as the function does at its top, with the time asked for, and does not touch Active");
		staleAdded->Active = 1;
		Start_Delta_Sequence(staleAdded, 10, 3, -1);
		Check(staleAdded->Playing == 0 && staleAdded->Active != 0 && staleAdded->seconds_for_sequence == ONE_FIXED, "asking for the sequence's own time gives a whole second, and Active, which it did not touch, is as it was");
		Check(linesAbout("Start_Delta_Sequence") == 1, "the log says Start_Delta_Sequence's model is not there once over two calls");
		Dispel_HModel(&noModel);
		Dispel_HModel(&dispelledModel);

		// the control: a model that can play (its section data is there) gives a delta that is active, with the sequence's own time
		SECTION_DATA playingData;
		memset(&playingData, 0, sizeof(playingData));
		HMODELCONTROLLER plays;
		memset(&plays, 0, sizeof(plays));
		plays.Root_Section = &modelSection;
		plays.section_data = &playingData;
		Check(HModel_HasModel(&plays) == true, "HModel_HasModel: a controller with its root section and its section data has a model");
		size_t const linesBefore = logged.size();
		DELTA_CONTROLLER *const real = Add_Delta_Sequence(&plays, const_cast<char *>("Fire"), 10, 3, -1);
		Check(real != NULL && real->Active != 0 && real->Playing == 0 && real->seconds_for_sequence == ONE_FIXED * 3 && real->timer_increment == DIV_FIXED(ONE_FIXED, ONE_FIXED * 3) && logged.size() == linesBefore,
			"the control: a model that can play gives an active delta with the sequence's own time (-1), and says nothing");
		DELTA_CONTROLLER *const asked = Add_Delta_Sequence(&plays, const_cast<char *>("Hold"), 10, 3, ONE_FIXED);
		Check(asked != NULL && asked->Active != 0 && asked->seconds_for_sequence == ONE_FIXED, "and the time asked for when one is asked");
		Start_Delta_Sequence(real, 10, 3, -1);
		Check(real->Playing == 0 && real->seconds_for_sequence == ONE_FIXED * 3 && real->timer == 0 && logged.size() == linesBefore, "Start_Delta_Sequence on it takes the sequence's own time, and says nothing");
		Remove_Delta_Sequence(&plays, const_cast<char *>("Fire"));
		Remove_Delta_Sequence(&plays, const_cast<char *>("Hold"));
	}

	// ---- Dispel_HModel leaves no list of deltas behind: the next one to dispel the controller must not free it again
	puts("Dispel_HModel and the delta list it frees:");
	{
		SEQUENCE withFrame[1];
		memset(withFrame, 0, sizeof(withFrame));
		withFrame[0].sequence_id = LevelNumbers_SequenceID(10, 3);
		withFrame[0].first_frame = &oneFrame;
		SECTION modelSection = MadeSection(1, withFrame);
		HMODELCONTROLLER dispelled;
		memset(&dispelled, 0, sizeof(dispelled));
		dispelled.Root_Section = &modelSection;   // a model's section with a sequence, and no section data: Dispel_HModel has no section data to take apart
		int const freesBeforeDispel = frees;
		DELTA_CONTROLLER *const one = Add_Delta_Sequence(&dispelled, const_cast<char *>("PistolFire"), 10, 3, ONE_FIXED);
		Check(one != NULL && dispelled.Deltas == one, "a controller holding one delta");
		Dispel_HModel(&dispelled);
		Check(dispelled.Deltas == NULL, "Dispel_HModel leaves Deltas NULL (it freed the list, and the pointer to it was left behind)");
		Check(frees - freesBeforeDispel == 2, "and freed the delta and its name once");
		Dispel_HModel(&dispelled);
		Check(frees - freesBeforeDispel == 2 && dispelled.Deltas == NULL, "a second Dispel_HModel runs and frees nothing more");
	}

	HMODELCONTROLLER goneBefore = gone;
	InitHModelTweening(&gone, ONE_FIXED >> 3, 10, 3, ONE_FIXED, 0);
	Check(memcmp(&goneBefore, &gone, sizeof(gone)) == 0, "InitHModelTweening on it changes nothing");
	Transmogrify_HModels(NULL, &gone, NULL, 0, 0, 0);
	Transmogrify_HModels(NULL, &gone, &playableRootForGhosts, 1, 0, 0);
	Check(memcmp(&goneBefore, &gone, sizeof(gone)) == 0, "Transmogrify_HModels changes nothing, with no new template and with one (its controller has no model)");
	TrimToTemplate(NULL, &gone, &playableRootForGhosts, 0);
	Check(memcmp(&goneBefore, &gone, sizeof(gone)) == 0, "TrimToTemplate changes nothing");
	static STRATEGYBLOCK block;
	static DYNAMICSBLOCK dynamics;
	memset(&block, 0, sizeof(block));
	memset(&dynamics, 0, sizeof(dynamics));
	block.DynPtr = &dynamics;
	ProveHModel_Far(&gone, &block);
	Check(memcmp(&goneBefore, &gone, sizeof(gone)) == 0, "ProveHModel_Far has nothing to verify, and comes back");
	static DISPLAYBLOCK display;
	memset(&display, 0, sizeof(display));
	ProveHModel(&gone, &display);
	Check(memcmp(&goneBefore, &gone, sizeof(gone)) == 0, "ProveHModel (the near one, which MakeCorpseNear calls) has nothing to verify either, and comes back");

	// ---- the loader: projload.cpp is not built into this test, so its text is read (as sequence_places_test does)
	puts("The loader refuses what cannot play (projload.cpp: A PIN ON ITS TEXT, NOT A RUN: it fails if the lines are taken out, not if a return moves to another branch):");
	std::string const projload = ReadSourceFile("avpx/game/levels/projload.cpp");
	Check(!projload.empty(), "projload.cpp could be read");
	std::string::size_type const noFramesAt = projload.find("if (seq->num_frames == 0)");
	std::string::size_type const noSequencesAt = projload.find("if (currsection->num_sequences <= 0 || currsection->sequence_array == 0)");
	std::string::size_type const childrenStart = projload.find("currsection->Children = 0;");
	Check(noFramesAt != std::string::npos && projload.find("return 0;", noFramesAt) < noFramesAt + 400, "TEXT PIN: a sequence with no frames (the first reader) is refused, as the second reader refuses it");
	Check(noSequencesAt != std::string::npos && childrenStart != std::string::npos && noSequencesAt < childrenStart && projload.find("return 0;", noSequencesAt) < noSequencesAt + 200, "TEXT PIN: a section with no animation sequence is refused where the sections are built, before its children are");

	// ---- the corpse: pldghost.cpp and bh_corpse.cpp are not built here, so their text is read
	puts("A corpse with no model is not made, and not drawn (pldghost.cpp and bh_corpse.cpp: A PIN ON THEIR TEXT, NOT A RUN: it fails if the guards are taken out or moved after what they guard):");
	std::string const ghosts = ReadSourceFile("avpx/engine/network/pldghost.cpp");
	std::string const corpses = ReadSourceFile("avpx/game/creatures/bh_corpse.cpp");
	std::string::size_type const noModelAt = ghosts.find("if (corpseData->HModelController.section_data == NULL)");
	std::string::size_type const provedAt = ghosts.find("ProveHModel_Far(&corpseData->HModelController,sbPtr);\r\n\tMakeCorpseNear(sbPtr);");
	std::string::size_type const provedAtLf = ghosts.find("ProveHModel_Far(&corpseData->HModelController,sbPtr);\n\tMakeCorpseNear(sbPtr);");
	std::string::size_type const provedHere = provedAt != std::string::npos ? provedAt : provedAtLf;
	Check(noModelAt != std::string::npos && provedHere != std::string::npos && noModelAt < provedHere && ghosts.find("return NULL;", noModelAt) < noModelAt + 400, "TEXT PIN: the corpse maker refuses a corpse with no model BEFORE it proves the model and makes the corpse near");
	std::string::size_type const clearAt = ghosts.find("memset(&corpseData->HModelController, 0, sizeof(corpseData->HModelController));");
	std::string::size_type const setDataAt = ghosts.find("sbPtr->SBdataptr = (void *)corpseData;");
	Check(clearAt != std::string::npos && setDataAt != std::string::npos && clearAt < setDataAt, "TEXT PIN: a new corpse's model controller is cleared where its block is made (malloc), before anything can give the corpse up");
	std::string::size_type const nearAt = corpses.find("void MakeCorpseNear(STRATEGYBLOCK *sbPtr)");
	std::string::size_type const nearGuard = corpses.find("if (corpseData->HModelController.section_data == NULL)", nearAt);
	std::string::size_type const nearAlloc = corpses.find("AllocateModuleObject(&tempModule);", nearAt);
	Check(nearAt != std::string::npos && nearGuard != std::string::npos && nearAlloc != std::string::npos && nearGuard < nearAlloc, "TEXT PIN: MakeCorpseNear leaves a corpse with no model far, before it makes a display block for it");

	// ---- the control: a model that can play is started
	puts("The control (a model that can play):");
	SEQUENCE playable[1];
	memset(playable, 0, sizeof(playable));
	playable[0].sequence_id = LevelNumbers_SequenceID(10, 3);
	playable[0].first_frame = &oneFrame;
	playable[0].Time = ONE_FIXED;
	SECTION playableSection = MadeSection(1, playable);
	HMODELCONTROLLER ok;
	memset(&ok, 0, sizeof(ok));
	ok.Root_Section = &playableSection;
	SECTION_DATA okData;
	memset(&okData, 0, sizeof(okData));
	okData.sempai = &playableSection;
	ok.section_data = &okData;
	size_t const loggedBefore = logged.size();
	InitHModelSequence(&ok, 10, 3, ONE_FIXED);
	Check(ok.Playing == 1 && ok.Sequence_Type == 10 && ok.Sub_Sequence == 3 && okData.current_sequence == &playable[0] && logged.size() == loggedBefore, "a model that can play starts its sequence and says nothing");

	// ---- a delta sequence named by a name taken out of a save (added 2026-12-22 for the AvP port): LoadHierarchyDelta takes the name once, with its length
	// (Save_TakeName), then looks it up and copies it by that length, never as a string; a load of a delta the controller has already finds it, so it is not
	// added, nor its name stored, a second time
	puts("A delta named by a save's name:");
	{
		HMODELCONTROLLER deltas;
		memset(&deltas, 0, sizeof(deltas));
		deltas.Root_Section = &playableSection;
		deltas.section_data = &okData;   // a model that is there: an inert delta (no model) is the block above

		char const field[] = { 'G', 'u', 'n', 'P', 'a', 'n', 0, 'x', 'y', 'z' };   // a save block's bytes: the name, its 0, and more of the block after it
		SaveName id;
		Check(Save_TakeName(field, sizeof(field), &id) && id.text == field && id.length == 6, "the name is taken with its length, up to its 0");

		int const allocationsBefore = allocations;
		int const freesBefore = frees;
		DELTA_CONTROLLER *const added = Add_Delta_Sequence(&deltas, id, 10, 3, ONE_FIXED);
		int const allocationsOfOne = allocations - allocationsBefore;
		Check(added != NULL && deltas.Deltas == added && strcmp(added->id, "GunPan") == 0, "a delta added by it holds exactly the name and a 0 of its own, nothing of the block after the 0");
		Check(Get_Delta_Sequence(&deltas, id) == added, "and is found by it");

		SaveName const shorter = { field, 5 };   // "GunPa"
		char const longerField[] = "GunPanX";
		SaveName longer;
		Check(Save_TakeName(longerField, sizeof(longerField), &longer) && Get_Delta_Sequence(&deltas, shorter) == NULL && Get_Delta_Sequence(&deltas, longer) == NULL,
			"a shorter name and a longer one are other names: neither finds it");

		char gamesOwn[] = "GunPan";
		Check(Get_Delta_Sequence(&deltas, gamesOwn) == added, "the game's own name finds the same delta (the char * lookup, unchanged)");

		// a load done twice, as LoadHierarchyDelta does it: look the name up, add it only if there is none
		int const allocationsBeforeLoads = allocations;
		for (int load = 0; load < 2; load++)
		{
			if (!Get_Delta_Sequence(&deltas, id))
			{
				Add_Delta_Sequence(&deltas, id, 10, 3, ONE_FIXED);
			}
		}

		int count = 0;
		for (DELTA_CONTROLLER *delta = deltas.Deltas; delta; delta = delta->next_controller)
		{
			count++;
		}
		Check(count == 1 && deltas.Deltas == added && strcmp(added->id, "GunPan") == 0 && allocations == allocationsBeforeLoads,
			"a repeat load finds that delta: none is added, its name is not stored again, and nothing is allocated");

		Remove_Delta_Sequence(&deltas, gamesOwn);
		Check(deltas.Deltas == NULL && allocationsOfOne == 2 && allocations - allocationsBefore == 2 && frees - freesBefore == 2,
			"removing it frees both things adding it took (the delta and its name): nothing is left behind");

		// SOURCE: LoadHierarchyDelta takes the name once and uses only what it took
		std::string hmodel = ReadSourceFile("avpx/engine/world/hmodel.cpp");
		hmodel.erase(std::remove(hmodel.begin(), hmodel.end(), '\r'), hmodel.end());   // a Windows checkout ends its lines with \r\n: read the same either way
		size_t const loaderAt = hmodel.find("static void LoadHierarchyDelta(SAVE_BLOCK_HEADER *header, HMODELCONTROLLER *controller)\n");
		size_t const loaderEnd = loaderAt == std::string::npos ? std::string::npos : hmodel.find("\n\t}\n", loaderAt);
		std::string const loader = loaderEnd == std::string::npos ? std::string() : hmodel.substr(loaderAt, loaderEnd - loaderAt);
		Check(loader.find("Save_TakeName((const char *)(block + 1), header->size - sizeof(*block), &id)") != std::string::npos &&
			loader.find("Get_Delta_Sequence(controller, id)") != std::string::npos && loader.find("Add_Delta_Sequence(controller, id,") != std::string::npos &&
			loader.find("memchr(") == std::string::npos && loader.find("char *name") == std::string::npos,
			"SOURCE: LoadHierarchyDelta takes the name with Save_TakeName and looks it up and adds it by what it took, with no memchr and no raw name left");
	}

	// ---- the game's text of hmodel.cpp: what the rows above cannot run
	puts("The text of hmodel.cpp (A PIN ON ITS TEXT: it fails if the lines are taken out or moved):");
	{
		std::string source = ReadSourceFile("avpx/engine/world/hmodel.cpp");
		source.erase(std::remove(source.begin(), source.end(), '\r'), source.end());
		size_t const dispelAt = source.find("void Dispel_HModel(HMODELCONTROLLER *controller)\n{");
		size_t const dispelEnd = dispelAt == std::string::npos ? std::string::npos : source.find("\nvoid RemoveAllDeltas", dispelAt);
		std::string const dispel = dispelEnd == std::string::npos ? std::string() : source.substr(dispelAt, dispelEnd - dispelAt);
		size_t const freedAt = dispel.find("Delete_Deltas_Recursion(controller->Deltas);");
		size_t const nulledAt = dispel.find("controller->Deltas = NULL;");
		Check(freedAt != std::string::npos && nulledAt != std::string::npos && freedAt < nulledAt, "SOURCE: Dispel_HModel ends with the NULL, after it frees the list");
		auto const startersAsk = [&source](char const *signature, char const *place, char const *what)
		{
			size_t const from = source.find(signature);
			size_t const to = from == std::string::npos ? std::string::npos : source.find("\n}\n", from);
			std::string const body = (from == std::string::npos || to == std::string::npos) ? std::string() : source.substr(from, to - from);
			size_t const hasAt = body.find("HModel_HasModel(");
			size_t const asksAt = body.find("HModel_WhyNotStarted(");
			size_t const readsAt = body.find("->first_frame");
			size_t const saysAt = body.find(place);
			Check(hasAt != std::string::npos && asksAt != std::string::npos && readsAt != std::string::npos && saysAt != std::string::npos && hasAt < asksAt && asksAt < readsAt, what);
		};
		startersAsk("static DELTA_CONTROLLER *AddDeltaSequenceNamed(", "HModel_SayModelIsNotThere(\"Add_Delta_Sequence\")", "SOURCE: AddDeltaSequenceNamed looks the sequence up only in a model that is there, asks HModel_WhyNotStarted, and only then reads the first frame");
		startersAsk("void Start_Delta_Sequence(", "HModel_SayModelIsNotThere(\"Start_Delta_Sequence\")", "SOURCE: Start_Delta_Sequence does the same");
		std::string header = ReadSourceFile("avpx/engine/world/hmodel_sequences.h");
		header.erase(std::remove(header.begin(), header.end(), '\r'), header.end());
		size_t const whyAt = header.find("inline char const *HModel_WhyNotStarted(");
		Check(whyAt != std::string::npos && header.find("HModel_HasModel(controller)", whyAt) != std::string::npos, "SOURCE: HModel_WhyNotStarted asks HModel_HasModel, so the test of a model is in one place");
	}

	printf("%d checks run, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
