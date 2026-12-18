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
#include "bh_track.h"      // TRACK_OBJECT_BEHAV_BLOCK: a track object that carries riders, and the frame it gives the dynamics (carryToPosition)
#include "bh_binary_switch.h"   // BINARY_SWITCH_BEHAV_BLOCK: a switch that moves on its own track
#include "bh_link_switch.h"     // LINK_SWITCH_BEHAV_BLOCK
#include "psnd.h"
#include "pvisible.h"
#include "logstring.h"
#include "chunk_object_name.hpp"   // OBJECT_NAME_BYTES: how long a room's name can be (RoomName)
#include "avpx_data_rules.h"   // AvPxRules::kParentMostDepth: how many links a chain walk may take
#include "avpx_parent.h"
#include "avpx_parent_track.h"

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

		// A SMALL TRACK OBJECT that rides (avpx_parent_track.h): its own track writes its place and turn each frame, and the follow pass carries them
		bool ownMotion = false;
		VECTORCH carrierStartPlace = { 0, 0, 0 };   // where its parent stood at the level's start
		MATRIXCH carrierStartTurn = {};
		VECTORCH ownPlace = { 0, 0, 0 };            // its own place and turn: what its own track wrote this frame
		MATRIXCH ownTurn = {};
		VECTORCH putPlace = { 0, 0, 0 };            // where the follow pass put it last (the dynamics and the walls see it there)
		MATRIXCH putTurn = {};

		// A track object that carries riders and is itself carried: the behaviours give the dynamics its frame in the WORLD (where its parent takes it and
		// its own track moves it, in one move), and the dynamics move it in their small steps, carrying what stands on it; the follow pass then only reads
		// where it got to
		bool movedByDynamics = false;
		VECTORCH endPlace = { 0, 0, 0 };            // where it ends this frame, as the behaviours' end made it (its own children are carried from there)
		MATRIXCH endTurn = {};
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
		Dynamics,   // a video screen, a pick-up or a prop: its DynPtr, and its display block when it has one
		Sound,      // a placed sound: SOUND_BEHAV_BLOCK::position, and its playing sound's place
		TrackOwn,   // a small track object: its DynPtr as its own track writes it, carried by its parent (avpx_parent_track.h)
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

			case I_BehaviourTrackObject:
				// one that carries riders follows too: its own frame for the dynamics is worked out in the world (AvPxParent_BehavioursEnd)
				return sb->DynPtr && sb->SBdataptr ? Kind::TrackOwn : Kind::None;

			// a switch that moves on its own track (its track writes its place and turn, as a track object's does); one with no track, or one set off by a
			// walk-in box (whose box stays where the level put it), doesn't follow
			case I_BehaviourBinarySwitch:
				return sb->DynPtr && sb->SBdataptr && ((BINARY_SWITCH_BEHAV_BLOCK const *)sb->SBdataptr)->bs_track &&
				       !(((BINARY_SWITCH_BEHAV_BLOCK const *)sb->SBdataptr)->switch_flags & SwitchFlag_UseTriggerVolume) ? Kind::TrackOwn : Kind::None;

			case I_BehaviourLinkSwitch:
				return sb->DynPtr && sb->SBdataptr && ((LINK_SWITCH_BEHAV_BLOCK const *)sb->SBdataptr)->ls_track &&
				       !(((LINK_SWITCH_BEHAV_BLOCK const *)sb->SBdataptr)->switch_flags & SwitchFlag_UseTriggerVolume) ? Kind::TrackOwn : Kind::None;

			default:
				return Kind::None;
		}
	}

	// The track of a switch that moves on its own track, or none (KindOf has said it follows only when it has one)
	TRACK_CONTROLLER *SwitchTrackOf(STRATEGYBLOCK const *sb)
	{
		if (sb->I_SBtype == I_BehaviourBinarySwitch && sb->SBdataptr)
		{
			return ((BINARY_SWITCH_BEHAV_BLOCK const *)sb->SBdataptr)->bs_track;
		}

		if (sb->I_SBtype == I_BehaviourLinkSwitch && sb->SBdataptr)
		{
			return ((LINK_SWITCH_BEHAV_BLOCK const *)sb->SBdataptr)->ls_track;
		}

		return nullptr;
	}

	// What a child is, for the log, when it is one that never follows (asked for on 2026-12-17: doors, lifts, platform lifts, modules, consoles,
	// teleports and generators never follow; the port adds, and it was confirmed: fans, hierarchies, enemies and autoguns, trigger volumes,
	// messages, and the Binary, Linked, Multiple-target and Area switch strategies), or "" for a kind the game has no word for
	char const *NeverFollows(AVP_BEHAVIOUR_TYPE type)
	{
		switch (type)
		{
			case I_BehaviourProximityDoor:
			case I_BehaviourLiftDoor:
			case I_BehaviourSwitchDoor:
				return "a door";
			case I_BehaviourLift:
				return "a lift";
			case I_BehaviourPlatform:
				return "a platform lift";
			case I_BehaviourDatabase:
				return "a console";
			case I_BehaviourGenerator:
				return "a generator";
			case I_BehaviourFan:
				return "a fan";
			case I_BehaviourPlacedHierarchy:
				return "a hierarchy";
			case I_BehaviourAutoGun:
				return "an autogun";
			case I_BehaviourDeathVolume:
				return "a volume";
			case I_BehaviourMessage:
				return "a message";
			case I_BehaviourBinarySwitch:
			case I_BehaviourLinkSwitch:
				return "a switch with no track of its own (or one set off by a walk-in box)";
			case I_BehaviourAlien:
			case I_BehaviourQueenAlien:
			case I_BehaviourFaceHugger:
			case I_BehaviourPredator:
			case I_BehaviourXenoborg:
			case I_BehaviourMarine:
			case I_BehaviourSeal:
			case I_BehaviourPredatorAlien:
			case I_BehaviourDormantPredator:
				return "an enemy";
			default:
				return "";
		}
	}

	// Why a child can't follow, in words, for the log: what it is, if the game has a word for it, and what does follow
	std::string CantFollowWhy(STRATEGYBLOCK const *sb)
	{
		std::string const what = NeverFollows(sb->I_SBtype);

		return (what.empty() ? "the child is of a kind that doesn't follow (behaviour " + std::to_string((int)sb->I_SBtype) + ")"
		                     : "the child is " + what + ", and " + what + " never follows") +
		       "; video screens, pick-ups, props, placed lights, placed sounds, track objects and switches that move on their own track follow";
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
		MATRIXCH turn = {};

		if (one.ownMotion)
		{
			// a small track object: where its own track puts it, carried as a child standing still there would be (avpx_parent_track.h)
			AvPxParent_TrackChildInWorld(one.carrierStartPlace, one.carrierStartTurn, parentDyn->Position, parentDyn->OrientMat, one.ownPlace, one.ownTurn,
			                             &place, &turn);
		}
		else
		{
			RotateVector(&place, &parentDyn->OrientMat);
			AddVector(&parentDyn->Position, &place);

			if (one.turns)
			{
				MatrixMultiply(&one.turn, &parentDyn->OrientMat, &turn);
			}
		}

		// its room: the one its new place is in, looked for from its parent's (the game draws a room's objects when the room is seen, so a child
		// carried out of its first room is drawn from the next). Outside every room: its parent's, as the particle generator's is
		MODULE *const room = ModuleFromPosition(&place, one.parent->containingModule);

		one.child->containingModule = room ? room : one.parent->containingModule;

		if (one.turns)
		{
			DYNAMICSBLOCK *const dyn = one.child->DynPtr;

			dyn->OrientMat = turn;
			MatrixToEuler(&dyn->OrientMat, &dyn->OrientEuler);
			dyn->Position = place;

			// where it was is where it is, and it has no speed: nothing reads a speed into a move that is a bolt's
			dyn->PrevPosition = place;
			dyn->PrevOrientMat = dyn->OrientMat;
			dyn->PrevOrientEuler = dyn->OrientEuler;
			dyn->LinVelocity.vx = dyn->LinVelocity.vy = dyn->LinVelocity.vz = 0;
			dyn->LinImpulse.vx = dyn->LinImpulse.vy = dyn->LinImpulse.vz = 0;
			one.putPlace = dyn->Position;
			one.putTurn = dyn->OrientMat;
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

void AvPxParent_LetGoOfObjects()
{
	for (Link &one : links)
	{
		// what the level's record gave stays; everything a bind worked out goes back to how AvPxParent_Add left it
		Link asRead;

		memcpy(asRead.childId, one.childId, SB_NAME_LENGTH);
		memcpy(asRead.parentId, one.parentId, SB_NAME_LENGTH);
		asRead.named = one.named;
		asRead.offset = one.offset;
		asRead.turn = one.turn;
		asRead.none = one.none;
		one = asRead;
	}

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

namespace
{
	// How many links a link's chain has, from it up to the chain's root: 1 for a link whose parent follows nothing. The walk is never longer than
	// kParentMostDepth + 1 steps whatever the level holds: the loader leaves out a loop and a chain past kParentMostDepth (avpx_data_rules.h
	// ParentChainsWhy), and this walk doesn't trust that
	int DepthOfLink(size_t first)
	{
		int depth = 1;
		size_t at = first;

		while (depth <= AvPxRules::kParentMostDepth)
		{
			size_t up = links.size();

			for (size_t j = 0; j < links.size(); j++)
			{
				if (!links[j].none && j != at && memcmp(links[j].childId, links[at].parentId, SB_NAME_LENGTH) == 0)
				{
					up = j;
					break;
				}
			}

			if (up == links.size())
			{
				break;
			}

			depth++;
			at = up;
		}

		return depth;
	}

	// PARENT FIRST: the links put in the order of their depth (the stable sort keeps the level's own order among links of one depth), so a link
	// whose parent is itself a child comes after the link that carries that parent, at the level's start and in every frame's follow pass
	void SortLinksParentFirst()
	{
		std::vector<int> depths;
		std::vector<size_t> order;

		for (size_t i = 0; i < links.size(); i++)
		{
			depths.push_back(DepthOfLink(i));
			order.push_back(i);
		}

		std::stable_sort(order.begin(), order.end(), [&depths](size_t a, size_t b) { return depths[a] < depths[b]; });

		std::vector<Link> sorted;

		for (size_t i : order)
		{
			sorted.push_back(links[i]);
		}

		links.swap(sorted);
	}
}

void AvPxParent_BindAtLevelStart()
{
	int bound = 0;
	int noParent = 0;   // links with no parent (AvP #430), and how many of them were put
	int put = 0;

	SortLinksParentFirst();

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
			why = CantFollowWhy(child);
		}

		if (!why.empty())
		{
			LogString("AvPx data, Set Parent: " + one.named + ": " + why + "; it stays where it was placed");
			continue;
		}

		Kind const kind = KindOf(child);

		one.turns = kind != Kind::Sound;
		one.ownMotion = kind == Kind::TrackOwn;

		// a small track object: where its parent stands now is where its parent stands at the start (the level's first frame, nothing has moved
		// yet), and its own place and turn are where its own track put it at its start
		if (one.ownMotion)
		{
			// a switch that moves on its own track stands, until it is pressed, where the level file put it, which a level made for AvPx parks in the
			// storage cube: its own place is where its track puts it as it rests (as a track object's init does, bh_track.cpp)
			TRACK_CONTROLLER *const switchTrack = SwitchTrackOf(child);

			if (switchTrack)
			{
				Update_Track_Position_Only(switchTrack);
			}

			one.carrierStartPlace = parent->DynPtr->Position;
			one.carrierStartTurn = parent->DynPtr->OrientMat;
			one.ownPlace = child->DynPtr->Position;
			one.ownTurn = child->DynPtr->OrientMat;
		}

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

		LogString("AvPx data, Set Parent: " + one.named + ": follows it, " + (one.ownMotion ? std::string("moving along its own track")
		          : std::to_string(one.offset.vx) + " " + std::to_string(one.offset.vy) + " " + std::to_string(one.offset.vz) + " from it in its own frame")
		          + ", now in room " + RoomName(room, "(none)"));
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
		if (!one.child)
		{
			continue;
		}

		if (one.movedByDynamics)
		{
			// the dynamics moved it (a track object that carries riders): where it got to, crushed or not, is where it stands
			one.putPlace = one.child->DynPtr->Position;
			one.putTurn = one.child->DynPtr->OrientMat;
		}
		else
		{
			Place(one);
		}
	}
}

void AvPxParent_BehavioursBegin()
{
	for (Link &one : links)
	{
		if (one.child && one.ownMotion)
		{
			// its own place and turn back, as its own track last wrote them: the track gives the next ones from its own state, and a track that
			// leaves the turn alone (a track with no rotation) or doesn't move this frame must find what it wrote, not where the carrier put it
			one.child->DynPtr->Position = one.ownPlace;
			one.child->DynPtr->OrientMat = one.ownTurn;
		}
	}
}

namespace
{
	// Where a parent ends this frame, as far as the behaviours know it (nothing has been moved by the dynamics yet): a parent that is a child of a link
	// (the links are in parent-first order, so its link was worked out already) has its end pose; a track object that carries riders and gave the dynamics
	// its frame ends where it asked to go; any other stands where its behaviour left it
	void EndPoseOf(STRATEGYBLOCK const *parent, VECTORCH *place, MATRIXCH *turn)
	{
		for (Link const &other : links)
		{
			if (other.child == parent && other.ownMotion)
			{
				*place = other.endPlace;
				*turn = other.endTurn;
				return;
			}
		}

		TRACK_OBJECT_BEHAV_BLOCK const *const track = (TRACK_OBJECT_BEHAV_BLOCK const *)parent->SBdataptr;

		if (parent->I_SBtype == I_BehaviourTrackObject && track && track->carriesRiders && track->carryReady && parent->SBdptr)
		{
			*place = track->carryToPosition;
			*turn = track->carryToMat;
			return;
		}

		*place = parent->DynPtr->Position;
		*turn = parent->DynPtr->OrientMat;
	}
}

void AvPxParent_BehavioursEnd()
{
	for (Link &one : links)
	{
		if (!one.child || !one.ownMotion)
		{
			continue;
		}

		DYNAMICSBLOCK *const dyn = one.child->DynPtr;
		TRACK_OBJECT_BEHAV_BLOCK *const track = one.child->I_SBtype == I_BehaviourTrackObject ? (TRACK_OBJECT_BEHAV_BLOCK *)one.child->SBdataptr : nullptr;
		bool const gaveAFrame = track && track->carriesRiders && track->carryReady && one.child->SBdptr;

		// what its own track wrote this frame is its own place and turn (a track object that carries riders keeps where its track put it in the frame it
		// gives the dynamics, and leaves its own block where it was)
		one.ownPlace = gaveAFrame ? track->carryToPosition : dyn->Position;
		one.ownTurn = gaveAFrame ? track->carryToMat : dyn->OrientMat;

		// where it ends this frame, carried by where its parent ends
		VECTORCH parentPlace;
		MATRIXCH parentTurn;

		EndPoseOf(one.parent, &parentPlace, &parentTurn);
		AvPxParent_TrackChildInWorld(one.carrierStartPlace, one.carrierStartTurn, parentPlace, parentTurn, one.ownPlace, one.ownTurn, &one.endPlace, &one.endTurn);

		// a track object that carries riders is moved by the dynamics, in their small steps, from where it stood to where the frame asks it to go: it
		// is asked for the end pose in the world
		one.movedByDynamics = gaveAFrame;

		if (gaveAFrame)
		{
			track->carryToPosition = one.endPlace;
			track->carryToMat = one.endTurn;
		}

		// it goes back to where the follow pass put it, which is where the dynamics and the walls see it until it is moved again
		dyn->Position = one.putPlace;
		dyn->OrientMat = one.putTurn;
	}
}

namespace
{
	// The track a small track object moves along: a track object's own, or a switch's (KindOf has said it has one)
	TRACK_CONTROLLER *OwnTrackOf(STRATEGYBLOCK const *sb)
	{
		if (sb->I_SBtype == I_BehaviourTrackObject && sb->SBdataptr)
		{
			return ((TRACK_OBJECT_BEHAV_BLOCK const *)sb->SBdataptr)->to_track;
		}

		return SwitchTrackOf(sb);
	}
}

void AvPxParent_AfterLoad()
{
	// parent first (SortLinksParentFirst): a parent that rides something is put before what rides it
	for (Link &one : links)
	{
		if (!one.child)
		{
			continue;
		}

		if (one.ownMotion)
		{
			// The save's track block moved it along its own track (track.cpp LoadTrackPosition) as if nothing carried it, so its own place is
			// worked out again from there. It is given its own turn from the level's start first, which a track with no rotation never changes
			TRACK_CONTROLLER *const track = OwnTrackOf(one.child);
			DYNAMICSBLOCK *const dyn = one.child->DynPtr;

			dyn->Position = one.ownPlace;
			dyn->OrientMat = one.ownTurn;

			if (track && track->sections && track->sbptr == one.child)
			{
				Update_Track_Position_Only(track);
			}

			one.ownPlace = dyn->Position;
			one.ownTurn = dyn->OrientMat;
			one.movedByDynamics = false;
		}

		Place(one);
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
