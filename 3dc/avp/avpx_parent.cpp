// avpx_parent.cpp: SET PARENT, a placed object that follows a track object (avpx_parent.h says what and why). Written 2026-12-08 for the
// AvP port.

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "dynblock.h"
#include "bh_types.h"
#include "bh_sounds.h"
#include "psnd.h"
#include "pvisible.h"
#include "logstring.h"
#include "chunk_object_name.hpp"   // OBJECT_NAME_BYTES: how long a room's name can be (RoomName)
#include "avpx_parent.h"

#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

namespace
{
	// One link: as the level's record gave it, and once bound, its two strategy blocks
	struct Link
	{
		char childId[SB_NAME_LENGTH];
		char parentId[SB_NAME_LENGTH];
		std::string named;               // the link as the log names it (avpx_data_rules.h ParentNamed)
		VECTORCH offset = { 0, 0, 0 };   // the child's place from its parent, in the parent's own frame (stored in the level)
		MATRIXCH turn = {};              // the child's turn in the parent's own frame (stored in the level)

		STRATEGYBLOCK *child = nullptr;  // 0 until bound, and again once dropped: then nothing is ever done with it
		STRATEGYBLOCK *parent = nullptr;
		bool turns = false;              // whether the child has a turn of its own (a placed sound has a place only)
		bool none = false;               // no parent (AvP #430): put once at the level's start, then let be
	};

	std::vector<Link> links;

	// The children of the bound links, sorted, for AvPxParent_IsChild: a carrying track asks it for everything it meets, each step
	std::vector<STRATEGYBLOCK const *> children;

	// The objects the level's links put once with no parent, by index and name (AvPxParent_SetNoParentChildren)
	std::vector<std::pair<int, std::string> > noParentChildren;

	void SortChildren()
	{
		children.clear();

		for (Link const &one : links)
		{
			if (one.child)
			{
				children.push_back(one.child);
			}
		}

		std::sort(children.begin(), children.end());
	}

	// What a child is, as the follow pass moves it: its dynamics block, or (a placed sound) its sound's place
	enum class Kind
	{
		None,       // a kind that doesn't follow (yet): left out at the level's start
		Dynamics,   // a video screen or a pick-up: its DynPtr, and its display block when it has one
		Sound,      // a placed sound: SOUND_BEHAV_BLOCK::position, and its playing sound's place
	};

	Kind KindOf(STRATEGYBLOCK const *sb)
	{
		switch (sb->I_SBtype)
		{
			case I_BehaviourVideoScreen:
			case I_BehaviourInanimateObject:
			case I_BehaviourPlacedLight:   // its light goes where its display block goes (avpx_parent.h)
				return sb->DynPtr ? Kind::Dynamics : Kind::None;

			case I_BehaviourPlacedSound:
				return sb->SBdataptr ? Kind::Sound : Kind::None;

			default:
				return Kind::None;
		}
	}

	// The display block made from the dynamics block: dynamics.cpp's UpdateDisplayBlockData does this for what the dynamics move, but a static
	// object (a video screen) or a pick-up with no gravity is never moved by them, so the follow pass does it for its own children. The same
	// sums: the display block's place is its dynamics block's, raised by its collision radius along its own up for a sphere
	void ToDisplay(STRATEGYBLOCK *sb)
	{
		DISPLAYBLOCK *const display = sb->SBdptr;
		DYNAMICSBLOCK const *const dyn = sb->DynPtr;

		if (!display || !dyn)
		{
			return;   // far from the player: the game makes its display block when it is near again, from its dynamics block
		}

		display->ObWorld = dyn->Position;

		if (dyn->CollisionRadius)
		{
			int const radius = dyn->CollisionRadius;

			display->ObWorld.vy -= radius;
			display->ObWorld.vx += MUL_FIXED(dyn->OrientMat.mat21, radius);
			display->ObWorld.vy += MUL_FIXED(dyn->OrientMat.mat22, radius);
			display->ObWorld.vz += MUL_FIXED(dyn->OrientMat.mat23, radius);
		}

		display->ObMat = dyn->OrientMat;
		display->ObEuler = dyn->OrientEuler;
	}

	// One child put at its offset from where its parent is now, as the particle generator follows a parent object (bh_particle_generator.cpp):
	// its turn is its own turn times the parent's, its place the offset turned by the parent's turn, from the parent's place
	void Place(Link &one)
	{
		DYNAMICSBLOCK *const parentDyn = one.parent->DynPtr;
		VECTORCH place = one.offset;

		RotateVector(&place, &parentDyn->OrientMat);
		AddVector(&parentDyn->Position, &place);

		// its room: the one its new place is in, looked for from its parent's (the game draws a room's objects when the room is seen, so a child
		// carried out of its first room is drawn from the next). Outside every room: its parent's, as the particle generator's is
		MODULE *const room = ModuleFromPosition(&place, one.parent->containingModule);

		one.child->containingModule = room ? room : one.parent->containingModule;

		if (one.turns)
		{
			DYNAMICSBLOCK *const dyn = one.child->DynPtr;

			MatrixMultiply(&one.turn, &parentDyn->OrientMat, &dyn->OrientMat);
			MatrixToEuler(&dyn->OrientMat, &dyn->OrientEuler);
			dyn->Position = place;

			// where it was is where it is, and it has no speed: nothing reads a speed into a move that is a bolt's
			dyn->PrevPosition = place;
			dyn->PrevOrientMat = dyn->OrientMat;
			dyn->PrevOrientEuler = dyn->OrientEuler;
			dyn->LinVelocity.vx = dyn->LinVelocity.vy = dyn->LinVelocity.vz = 0;
			dyn->LinImpulse.vx = dyn->LinImpulse.vy = dyn->LinImpulse.vz = 0;
			ToDisplay(one.child);
		}
		else
		{
			// a placed sound: its place, which its behaviour reads to start and stop it by the player's distance (bh_sounds.cpp), and the
			// playing sound's own place
			SOUND_BEHAV_BLOCK *const sound = (SOUND_BEHAV_BLOCK *)one.child->SBdataptr;

			sound->position = place;

			if (sound->activ_no != SOUND_NOACTIVEINDEX)
			{
				Sound_Update3d(sound->activ_no, &sound->position);
			}
		}
	}
}

namespace
{
	// A ROOM'S NAME for a log line, read no further than a room's name can reach. The loader copies each room's name from its object
	// chunk's name (chunk_load.cpp, MainScene.sm_module[...].name), and that name always ends within OBJECT_NAME_BYTES (CopyObjectName,
	// chunk_object_name.hpp): 63 characters at most. So the name is copied into a buffer of its own up to its end or its 63rd character,
	// whichever comes first, and the zero byte that ends it is written after it there.
	// A room that is missing, or has no name, gives the words "none" asks for.
	std::string RoomName(MODULE const *room, char const *none)
	{
		if (!room || !room->name)
		{
			return none;
		}

		char text[OBJECT_NAME_BYTES];
		size_t const length = strnlen(room->name, OBJECT_NAME_BYTES - 1);

		memcpy(text, room->name, length);
		text[length] = '\0';
		return text;
	}

	// A link with NO PARENT (AvP #430): the child put once where the link stores it, its own place and turn in the level, in the room that place is
	// in, as Place puts a child that follows; then let be (it is never bound, so the follow pass, a track's riders and a pick-up's gravity leave
	// it as the game's own). Not put, in words, when the game made no object from it, when it is of a kind that has no dynamics block of its own
	// to put (a placed sound always has a parent: avpx_data_rules.h), or when its place is in no room or in the storage cube's cage
	bool PutOnce(Link const &one, STRATEGYBLOCK *child)
	{
		VECTORCH place = one.offset;
		MODULE *const room = child ? ModuleFromPosition(&place, nullptr) : nullptr;
		std::string why;

		if (!child)
		{
			why = "the game made no object from it (one it leaves out at this difficulty or for this species?)";
		}
		else if (KindOf(child) != Kind::Dynamics)
		{
			why = "it is of a kind that can't be put once yet (behaviour " + std::to_string((int)child->I_SBtype)
			      + "; for now video screens, pick-ups and placed lights)";
		}
		else if (!room)
		{
			why = "its stored place, " + std::to_string(place.vx) + " " + std::to_string(place.vy) + " " + std::to_string(place.vz) + ", is in no room";
		}
		else if (room->name && strcmp(room->name, "AVPXCAGE") == 0)
		{
			why = "its stored place is in the storage cube's cage, which no player ever reaches";
		}

		if (!why.empty())
		{
			LogString("AvPx data, Set Parent: " + one.named + ": " + why + "; it stays where the level placed it");
			return false;
		}

		DYNAMICSBLOCK *const dyn = child->DynPtr;

		dyn->OrientMat = one.turn;
		MatrixToEuler(&dyn->OrientMat, &dyn->OrientEuler);
		dyn->Position = place;
		dyn->PrevPosition = place;
		dyn->PrevOrientMat = dyn->OrientMat;
		dyn->PrevOrientEuler = dyn->OrientEuler;
		dyn->LinVelocity.vx = dyn->LinVelocity.vy = dyn->LinVelocity.vz = 0;
		dyn->LinImpulse.vx = dyn->LinImpulse.vy = dyn->LinImpulse.vz = 0;
		child->containingModule = room;
		ToDisplay(child);

		LogString("AvPx data, Set Parent: " + one.named + ": put once at " + std::to_string(place.vx) + " " + std::to_string(place.vy) + " "
		          + std::to_string(place.vz) + ", now in room " + RoomName(room, "(no name)"));
		return true;
	}
}

void AvPxParent_Forget()
{
	links.clear();
	children.clear();
}

bool AvPxParent_Add(char const childId[8], char const parentId[8], VECTORCH const &place, MATRIXCH const &turn, bool noParent, std::string const &named)
{
	if ((int)links.size() >= kAvPxParentMost)
	{
		return false;
	}

	Link one;

	memcpy(one.childId, childId, SB_NAME_LENGTH);
	memcpy(one.parentId, parentId, SB_NAME_LENGTH);
	one.offset = place;
	one.turn = turn;
	one.none = noParent;
	one.named = named;
	links.push_back(one);
	return true;
}

void AvPxParent_BindAtLevelStart()
{
	int bound = 0;
	int noParent = 0;   // links with no parent (AvP #430), and how many of them were put
	int put = 0;

	for (Link &one : links)
	{
		// FindSBWithName changes nothing in the name it is given, but isn't declared const: copies are given
		char childId[SB_NAME_LENGTH];
		char parentId[SB_NAME_LENGTH];

		memcpy(childId, one.childId, SB_NAME_LENGTH);
		memcpy(parentId, one.parentId, SB_NAME_LENGTH);

		STRATEGYBLOCK *const child = NumActiveStBlocks ? FindSBWithName(childId) : nullptr;

		if (one.none)
		{
			noParent++;
			put += PutOnce(one, child) ? 1 : 0;
			continue;
		}

		STRATEGYBLOCK *const parent = NumActiveStBlocks ? FindSBWithName(parentId) : nullptr;
		std::string why;

		if (!child)
		{
			why = "the game made no object from the child (one it leaves out at this difficulty or for this species?)";
		}
		else if (!parent)
		{
			why = "the game made no object from the parent";
		}
		else if (parent->I_SBtype != I_BehaviourTrackObject || !parent->DynPtr)
		{
			why = "the game didn't make the parent a track object";
		}
		else if (child == parent)
		{
			why = "the child and the parent are one object";
		}
		else if (KindOf(child) == Kind::None)
		{
			why = "the child is of a kind that doesn't follow yet (behaviour " + std::to_string((int)child->I_SBtype)
			      + "; for now video screens, pick-ups, placed lights and placed sounds)";
		}

		if (!why.empty())
		{
			LogString("AvPx data, Set Parent: " + one.named + ": " + why + "; it stays where it was placed");
			continue;
		}

		one.turns = KindOf(child) == Kind::Dynamics;

		// A child that isn't static (a pick-up, a placed light made to move) stays where it is bolted: no gravity (a pick-up's dynamics then leave
		// it alone, dynamics.cpp ObjectDynamics), and Place holds its velocity at 0 and puts it back after the dynamics every frame
		if (one.turns && !child->DynPtr->IsStatic)
		{
			child->DynPtr->GravityOn = 0;
		}

		one.child = child;
		one.parent = parent;
		Place(one);   // where it belongs from the first frame, out of the storage cube's cage if the level parked it there
		bound++;

		MODULE const *const room = child->containingModule;

		LogString("AvPx data, Set Parent: " + one.named + ": follows it, " + std::to_string(one.offset.vx) + " " + std::to_string(one.offset.vy) + " "
		          + std::to_string(one.offset.vz) + " from it in its own frame, now in room " + RoomName(room, "(none)"));
	}

	SortChildren();

	if (!links.empty())
	{
		LogString("AvPx data, Set Parent: " + std::to_string(bound) + " of " + std::to_string((int)links.size() - noParent) + " links follow their track objects"
		          + (noParent ? "; " + std::to_string(put) + " of " + std::to_string(noParent) + " with no parent put once" : std::string()));
	}
}

void AvPxParent_Follow()
{
	for (Link &one : links)
	{
		if (one.child)
		{
			Place(one);
		}
	}
}

void AvPxParent_Gone(STRATEGYBLOCK const *sb)
{
	bool dropped = false;

	for (Link &one : links)
	{
		if (one.child && (one.child == sb || one.parent == sb))
		{
			LogString("AvPx data, Set Parent: " + one.named + ": " + (one.child == sb ? "the child" : "the parent") + " is gone; the link is dropped");
			one.child = nullptr;
			one.parent = nullptr;
			dropped = true;
		}
	}

	if (dropped)
	{
		SortChildren();
	}
}

void AvPxParent_SetNoParentChildren(std::vector<std::pair<int, std::string> > const &children)
{
	noParentChildren = children;
}

bool AvPxParent_HasNoParent(int index, char const *name, size_t nameBytes)
{
	size_t const length = name ? strnlen(name, nameBytes) : 0;

	for (std::pair<int, std::string> const &one : noParentChildren)
	{
		if (one.first == index && one.second.size() == length && memcmp(one.second.data(), name, length) == 0)
		{
			return true;
		}
	}

	return false;
}

bool AvPxParent_IsChild(STRATEGYBLOCK const *sb)
{
	return !children.empty() && std::binary_search(children.begin(), children.end(), sb);
}
