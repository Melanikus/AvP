// avpx_parent.h: SET PARENT, a placed object that follows a track object, as if it were bolted on. Written 2026-12-08 for the AvP
// port. As asked for on 2026-12-08: "I would make the trolley, put a screen/smoke effects/whatever aligned to it and set 'parent' and pick up the
// carrying track object and everything on it works but gets carried/rotated with it", and "They'll act just like they would static, just you move
// them around". The record: AVPXDATA's AVPXPRNT, one link per item (avpx_data_rules.h ParentRecordWhy), read by projload.cpp TakeParent.
//
// HOW IT FOLLOWS. Each link stores the child's place and turn from its parent as the parent stands at its track's start (its OFFSET; the
// storage cube asked for: in the level file the child may stand far away, so where the level placed it says nothing). When the level starts,
// the child is put at its offset from its parent, and each frame after the dynamics have moved everything (game.cpp, after ObjectDynamics),
// again from wherever its parent is now: turned with it as the game's particle generator is with a parent object (bh_particle_generator.cpp),
// and in the room its new place is in, so it is drawn from the next room once the parent has carried it out of its first one.
//
// WHAT FOLLOWS (2026-12-17, AvP #468, asked for as "all placeable objects", then narrowed): a PROP (any placed object: the game makes each an inanimate
// object with a dynamics block), a TRACK OBJECT that keeps moving along its own track (one that carries riders too: it is carried, and carries what stands on
// it), and a SWITCH THAT MOVES ON ITS OWN TRACK (its own track writes its place and turn, as a track object's does; it stays usable while carried, for the
// player's use key reads its display block). Their own place and turn are kept apart from the carried ones: avpx_parent_track.h says how, and
// AvPxParent_BehavioursBegin and AvPxParent_BehavioursEnd round the behaviours. The kinds that NEVER follow, named in the log: doors, lifts, platform lifts,
// modules, consoles, teleports and generators (asked for), and fans, hierarchies, enemies and autoguns, trigger volumes, messages, a switch with no track
// of its own and one set off by a walk-in box (added, and confirmed). CHAINS are allowed (a carried track object may carry riders of its own): the links are
// worked parent first, a loop and a chain of more than AvPxRules::kParentMostDepth links are left out by the loader (avpx_data_rules.h ParentChainsWhy).
// The rest of this heading is the first version's (2026-12-08):
//
// WHAT FOLLOWS (2026-12-08): a video screen (it keeps playing), a
// pick-up (its gravity off and its velocity held at 0, so it stays where it is bolted, and never one of the track's riders: dynamics.cpp asks
// AvPxParent_IsChild), a placed sound (a playing sound moves with it) and a PLACED LIGHT (a PLOBJLIT object: its light's place is its display
// block's, every frame, view.cpp UpdateObjectLights, and it is never prelit, object_setup.cpp setup_placed_light_data; the level editor leaves a
// parented one out of the light it bakes into the rooms). A light of the level's light set (prelit into its room) is no placed object, so a
// link can't name it. Any other kind is left out at the level's start, in words. A link
// whose child or parent the game lets go of (a pick-up picked up, a screen destroyed) is dropped at that moment (AvPxParent_Gone, from
// strategy_def.cpp), so nothing is ever moved through a strategy block that is gone.
//
// NO PARENT (added 2026-12-09 for the AvP port, AvP #430: a pick-up only AvPx shows, as the Predator's weapons): a link with no parent stores the
// child's own place and turn in the level. At the level's start the child is put there once, in the room that place is in (never the storage
// cube's cage, and never outside every room: then it stays where the level placed it, in words), and is then let be: it is no child for the
// follow pass or a track's riders, and a pick-up keeps its own gravity.
//
// SINGLE PLAYER, for now: in a network game projload.cpp keeps no link, and everything stays where the level placed it.
//
// Needs 3dc.h first (VECTORCH, MATRIXCH), and strategy_def.h (STRATEGYBLOCK), as the game's other headers do.
#pragma once

#include <string>
#include <utility>
#include <vector>

// The most links a level keeps (avpx_data_rules.h ParentRecordWhy's cap): one per placed object at most, and far past any level the game ships
int const kAvPxParentMost = 1024;

// The last level's links let go of: at every level read (projload.cpp AvPxData_ForgetLevel), before anything else
void AvPxParent_Forget();

// A link the level's AVPXPRNT record kept (projload.cpp TakeParent): the child's and the parent's names as the game names their strategy blocks
// (their object IDs, SB_NAME_LENGTH bytes each), the child's place from its parent in the parent's own frame (the game's units) and its turn
// in the parent's own frame (the game's matrix), and the link as the log names it. noParent: a link with no parent (parentId unused), its place
// and turn the child's own in the level. False when kAvPxParentMost are kept already
bool AvPxParent_Add(char const childId[8], char const parentId[8], VECTORCH const &place, MATRIXCH const &turn, bool noParent, std::string const &named);

// At the level's start, once its strategy blocks are made and named (game.cpp, after AssignAllSBNames), and again each time the level starts
// again (win95/system.cpp RestartLevel: a load, a death, the menu's Restart Level): each link's two strategy blocks found, its kind checked, and
// the child put at its offset from its parent. A link that can't follow is dropped, in the log's words
void AvPxParent_BindAtLevelStart();

// A RESTART KEEPS THE LINKS (added 2026-12-18 for the AvP port, AvP #468): as every strategy block is let go of (strategy_def.cpp
// DestroyAllStrategyBlocks: a restart, a load, and a level's end), the links let go of their objects and keep what the level's record gave, so
// RestartLevel can bind them again to the objects it makes. Before, the links themselves were let go of there, and after a load, a death or
// the menu's Restart Level nothing followed its parent any more. AvPxParent_Forget still lets the links go, at the next level's read
void AvPxParent_LetGoOfObjects();

// After a save is loaded (savegame.cpp LoadSavedGame, once every block is back and the ones the save destroyed are gone; added 2026-12-18 for
// the AvP port, AvP #468). The level was started again and its links bound to where everything stands at the start; the save then put each
// parent back where it was on its track, and each small track object's own track back where it was. So each small track object's own place
// and turn are taken again from its own track, and every child is put where its parent stands now
void AvPxParent_AfterLoad();

// Each frame, after ObjectDynamics: every child put at its offset from its parent, the links in the order of their chains (a parent's own
// link before the links of what rides it)
void AvPxParent_Follow();

// Each frame, round ObjectBehaviours (game.cpp): a small track object that rides (avpx_parent_track.h) is given back its own place and turn, as
// its own track last wrote them, before the behaviours run, and after them what its track wrote is kept as its own and the child goes back to
// where the follow pass last put it. Nothing else is moved by them
void AvPxParent_BehavioursBegin();
void AvPxParent_BehavioursEnd();

// A strategy block about to be let go of (strategy_def.cpp DestroyActiveStrategyBlock): every link it is in is dropped
void AvPxParent_Gone(STRATEGYBLOCK const *sb);

// Whether a strategy block follows a parent: a carrying track's step never takes it as a rider (dynamics.cpp)
bool AvPxParent_IsChild(STRATEGYBLOCK const *sb);

// THE OBJECTS PUT ONCE WITH NO PARENT, known before the level's objects are made (added 2026-12-09 for the AvP port, AvP #430): projload.cpp reads
// them from the level's AVPXPRNT links (index and name, by the same record rules as the links themselves) at the start of the level's copy, and
// object_setup.cpp asks, so a data tape becomes one of the Predator's weapons only when such a link names it (a name alone is never enough: a
// stock map's tape stays a tape). Each level's read replaces the last one's: every file the game copies sets it (the level's own file reads it,
// any other file sets none), so AvPxParent_Forget needn't clear it. In a network game it is always empty (no link is kept there)
void AvPxParent_SetNoParentChildren(std::vector<std::pair<int, std::string> > const &children);

// Whether a placed object (its index, and its name field nameBytes long, ended by a NUL or its end) is one a link puts once with no parent
bool AvPxParent_HasNoParent(int index, char const *name, size_t nameBytes);
