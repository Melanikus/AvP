// The custom maps you can play in single player. Written 2026-11-07 by Melanikus for the AvP port. Credit: Melanikus and Bobblen (the custom
// single-player maps follow Bobblen's avp-forever, rewritten).
//
// A custom map is a level file someone has put in avp_rifs/Custom. The single-player menu lists the ones made for single player
// (see avpx/game/levels/level_kind.h for how that's told) whose names keep to the rule in avpx/game/levels/custom_map_name.h. Each one is read when the list is
// made, as hostile input: a file that's too big, can't be unpacked or doesn't add up is left out, with one line in the log saying why.
//
// A map can come with a picture for the menu: a .RIM picture with the map's name, either beside the map (avp_rifs/Custom/<name>.rim)
// or where Bobblen's avp-forever keeps them (graphics/Menus/<name>_briefing.rim). Both paths are built from the checked name, inside
// fixed folders, and the picture is read with the game's checked picture reader (RimLoader).

#pragma once

#include "TextureManager.h"

// Finds the custom maps made for single player, sorted by name, the whole list before it returns. Each call looks in the folder afresh, so a
// map added while the game runs shows up the next time the menu is opened. A map checked before while the game runs, whose file has the same
// size and time of writing, isn't read again (see THE SESSION'S CHECKS below).
void CustomMaps_Find(void);

// THE LIST MADE WHILE THE PAGE IS UP (added 2026-12-12 for the AvP port). Each map is read whole and unpacked to tell what it is, which is
// slow: 207 maps, 315 MB, took 1.9 s (measured 2026-12-12), and the page stood still that long each time it opened. So the Custom maps page
// uses these two in place of CustomMaps_Find:
// - CustomMaps_StartFinding looks in the folder (a few ms), and puts every map checked before on the list at once. The rest are read and
//   checked on a thread of their own.
// - CustomMaps_KeepFinding, called each frame the page is up, adds the maps checked since. True when the list changed: the maps' numbers may
//   have moved, and the names CustomMaps_Name gave may have moved in memory, so anything holding them asks again.
// - CustomMaps_StillFinding: whether maps are still being checked, or checked and not yet added.
// - CustomMaps_CheckAhead: the main menus call it as they come up. It looks in the folder and checks the maps not checked yet on the same
//   thread, with no list made, so the page has them all when it opens. Nothing happens while the thread is still checking.
// - CustomMaps_StopChecking: the main menus call it as they close, for a level or for the game's end (added 2026-12-12). The thread stops
//   after the map it's on, and is waited for, so no map is read, and none of its bytes held, while a level plays. What it checked is kept
//   for the session; CustomMaps_CheckAhead starts it again for the rest as the menus come back, and CustomMaps_StartFinding as the page opens.
// THE SESSION'S CHECKS: what a map was found to be is kept while the game runs, with its file's size and time of writing (to the second,
// as the C library's listing gives it), and a file with the same name, size and time isn't read again. Nothing is kept between runs of the
// game, and playing a map still reads and checks it whole.
void CustomMaps_StartFinding(void);

// The Custom maps page's choice, kept by the map's name (added 2026-12-14 for the AvP port). The page holds the map it chose as a number in the
// list, and the list is made again each time the page opens: a map taken away, or added, since the last time moves the numbers, and the number
// then names another map. This finds the chosen map's name in the list as the page left it, makes the list as CustomMaps_StartFinding does, and
// gives that map's number in the new list. It gives 0 when the map isn't on it: gone, or changed and not checked yet. And 0 when chosen isn't
// a number of the list as the page left it.
int CustomMaps_StartFindingKeeping(int chosen);

// The page's choice kept as a name of its own (added 2026-12-14). The list is made again by other pages too (the co-op host page, a saved
// game's load: CustomMaps_Find), so the list as the page left it may be another list by the time it opens again, and the number it holds
// then names another map. The name at the number given is kept, here, where no other list can change it (the page says the player's own
// moves of its slider with CustomMaps_ChoiceIs, below, which calls this). A number that isn't one of the list leaves what was kept as it was. CustomMaps_StartFindingKeeping
// then looks for the kept name, and only for want of one takes the name at the number it is given. A kept name that the new list doesn't
// have, once its checking is done, is let go: the map is gone.
void CustomMaps_RememberChoice(int which);

// The player's own move of the page's slider, kept at once (added 2026-12-14). The page says each frame what number its slider holds
// (CustomMaps_ChoiceIs). A number other than the one the page was last given (CustomMaps_StartFindingKeeping's answer, or the number it says
// it put there itself with CustomMaps_PlaceGiven, as the list changes under it) is the player's, and its name is kept, whether the list is
// whole or still filling: a page left before its list is whole still keeps the choice. The page's own first row, which it takes while the kept
// map isn't on the list yet, is never taken for a choice.
void CustomMaps_ChoiceIs(int number);
void CustomMaps_PlaceGiven(int number);
bool CustomMaps_KeepFinding(void);
bool CustomMaps_StillFinding(void);
void CustomMaps_CheckAhead(void);
void CustomMaps_StopChecking(void);

// How many were found, and each one's name: NULL for a number that isn't one of them
int CustomMaps_Count(void);
const char *CustomMaps_Name(int which);

// A TEST RUN'S MAP WITH MULTIPLAYER STARTS (added 2026-12-23 for the AvP port). The list leaves out every map that has a multiplayer start
// (level_kind.h), and for a player it always does. A test run started with the -dev word may name ONE such map (the hudson's custommap= with
// mapstarts=any), and that one map is then listed with the rest for as long as the game runs, so the run starts it the way the page starts any
// map. Nothing else changes for it: the same rule for its name, the same sizes, the same unpacker, the same read of the file as hostile input,
// and a named map that can't be read is left out with its line in the log like any other. The first time it is listed the log says so.
// False, with nothing changed, without the -dev word (devWordGiven) or for a name that breaks the rule (custom_map_name.h).
// The list is made again by the caller afterwards (CustomMaps_Find). Nothing switches it off: a test run ends with the game, and a run that comes
// back to the menus goes on listing the map until then.
bool CustomMaps_ATestRunAlsoLists(const char *name, size_t room, bool devWordGiven);

// Whether the custom map being played is that one. Its level may have no single-player start, and the level loader then starts the player at
// one of its multiplayer starts (projload.cpp, StartAtAMultiplayerStart).
bool CustomMaps_PlayingATestRunsMap(void);

// Where the level loader started the player on a test run's map (test_run_start.h's kTestRunStarted numbers), kept for the run's result;
// kTestRunStartedNowhereYet until such a map has been loaded. A number that is none of them is kept as that too.
void CustomMaps_ATestRunsMapStartedAt(int started);
int CustomMaps_ATestRunsMapStart(void);

// Which of them has this name, in any case, or -1. The name is checked against the rule first, and only ever compared with the list: it's
// never used to build a path itself.
int CustomMaps_Named(const char *name, size_t room);

// Puts "Custom/<name>" into LevelName, for the game to load. False, with LevelName unchanged, for a number that isn't one of them.
bool CustomMaps_SetLevelToLoad(int which);

// The map's own picture, or MISSING_TEXTURE if it has none or its picture can't be read. The picture stays loaded until
// CustomMaps_ForgetPictures.
texID_t CustomMaps_Picture(int which);
void CustomMaps_ForgetPictures(void);

// The size of a map's file and its MD5, so that two players can see if they have the same map. See coop_lobby.h: they're only ever compared.
// False for a number that isn't one of the maps, or a file that can't be read. Each map's file is read once, however often this is asked.
bool CustomMaps_SizeAndSum(int which, unsigned int *size, unsigned char sum[16]);

// Whether the level being played is a custom map, so that finishing it opens no next level and unlocks nothing. Set as one is started,
// cleared as a stock level is.
void CustomMaps_SetPlaying(bool playing);
bool CustomMaps_Playing(void);

// The name of the custom map being played, as CustomMaps_SetLevelToLoad last put it in LevelName: "" when none is (a stock level, or a custom
// map played with others, which is never started that way). A save made on it names it (savegame.cpp, AvP #419; added 2026-12-08 for the AvP
// port). Never longer than custom_map_name.h's kCustomMapNameMost letters, and always one that passed its rule.
const char *CustomMaps_PlayingName(void);
