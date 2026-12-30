// star_clock_keep.h: THE STAR SYSTEM'S CLOCK, KEPT WHEN THE EDITOR'S VIEW IS LOADED AGAIN (SK-5). Written 2026-12-28 for the AvP port. Pure: no renderer.
//
// SunLight_SetSystem puts a level's star system on, which starts its clock from the system's start, running (sun_light.cpp). The level editor loads the same level's view again after an edit or a
// screen change (the game's own load takes the old system off, SetSystem(0), and puts the level's own on again, both inside that one load), and that sent the star clock back to the start and let go a
// held clock. The editor asks, just before such a load, that the next set that puts a system on keep the clock, and takes the ask back when the load has returned, found a system or not. That set keeps
// the clock ONLY if a system is on at the unload (the first set after the ask) and the system put on is the SAME one (every number of it and of its bodies); the put-on ends the ask, kept or not, so one level's clock never
// goes onto another's. Only the editor's code asks (SunLight_KeepClockOnNextSet): nothing a level or a save says can, and a game run never does, so the game's own behaviour is as it was.
#pragma once

#include <stdint.h>
#include <string.h>

#include "star_system.h"

namespace StarClockKeep
{
	// The ask: made by the editor just before the view's load, ended by the next set that puts a system on (or by the editor, when the load has returned)
	inline bool &AskedFlag()
	{
		static bool asked = false;

		return asked;
	}

	inline bool Asked()
	{
		return AskedFlag();
	}

	// SameBody and SameSystem below name EVERY field of the two records by hand. These sizes are the records' shape today: when a field is added or taken away the build stops here, and whoever
	// changed the record must put the new field into the comparison (or say why it is not part of what makes a system the same) and then change the number. Without this, a new field would be
	// ignored silently and the clock would be carried across a system that differs in it.
	static_assert(sizeof(StarSystem::Body) == 504, "StarSystem::Body changed: SameBody must name every field of it (star_clock_keep.h)");
	static_assert(sizeof(StarSystem::System) == 8124, "StarSystem::System changed: SameSystem must name every field of it (star_clock_keep.h)");

	// Whether two systems are the same: their numbers, and the numbers of the bodies they count (a body beyond the count is not part of the system)
	inline bool SameBody(StarSystem::Body const &a, StarSystem::Body const &b)
	{
		return a.kind == b.kind && memcmp(a.name, b.name, sizeof(a.name)) == 0 && a.parent == b.parent && a.sizeKm == b.sizeKm && a.red == b.red && a.green == b.green && a.blue == b.blue &&
			a.closest == b.closest && a.farthest == b.farthest && a.turn == b.turn && a.day == b.day && a.startAngle == b.startAngle && a.closestAngle == b.closestAngle && a.tilt == b.tilt &&
			a.node == b.node && a.axisTilt == b.axisTilt && a.heat == b.heat && a.realTurn == b.realTurn && memcmp(a.picture, b.picture, sizeof(a.picture)) == 0 && a.pulseTurns == b.pulseTurns &&
			a.beams == b.beams && a.airKind == b.airKind && a.airTint == b.airTint && a.tidalLock == b.tidalLock && a.field == b.field && a.fieldStrength == b.fieldStrength &&
			a.cloudStrength == b.cloudStrength && StarSystem::SameRing(a.ring, b.ring) && a.used == b.used;
	}

	inline bool SameSystem(StarSystem::System const &a, StarSystem::System const &b)
	{
		if (memcmp(a.name, b.name, sizeof(a.name)) != 0 || a.systemVersion != b.systemVersion || a.count != b.count || a.standsOn != b.standsOn || a.latitude != b.latitude ||
			a.longitude != b.longitude || a.start != b.start || a.pace != b.pace || a.count < 0 || a.count > StarSystem::kMostBodies)
		{
			return false;
		}

		for (int which = 0; which < a.count; which++)
		{
			if (!SameBody(a.bodies[which], b.bodies[which]))
			{
				return false;
			}
		}

		return true;
	}

	// What SetSystem remembers before it zeroes the old system
	struct Memory
	{
		bool valid = false;
		StarSystem::System system = {};
		int64_t clock = 0;
		bool held = false;

		bool KeepsFor(StarSystem::System const &now) const
		{
			return valid && SameSystem(system, now);
		}
	};

	// THE LEVEL LOAD UNSETS THE SYSTEM FIRST (projload.cpp: SunLight_SetSystem(0) when the level goes, then, later in the same load, the next level's own is put on): so what the
	// unload finds on is remembered here, between the unload and the put-on that comes after it, and not given up at the unload
	inline Memory &PendingMemory()
	{
		static Memory pending;

		return pending;
	}

	// The editor's ask, and taking it back (which drops what was remembered for it too)
	inline void Ask(bool keep)
	{
		AskedFlag() = keep;

		if (!keep)
		{
			PendingMemory() = Memory();
		}
	}

	// At the start of every SetSystem. While the ask stands, what an unload (a set that puts no system on) finds on is remembered. A set that puts a system on gives that memory back and ends the
	// ask, whether the clock is then kept or not (it is kept only when the system put on is the same one: Memory::KeepsFor), so one level's clock never reaches another's
	inline Memory Take(bool wasOn, StarSystem::System const &old, int64_t clock, bool held, bool putsASystemOn)
	{
		Memory &pending = PendingMemory();

		if (AskedFlag() && wasOn)
		{
			pending.valid = true;
			pending.system = old;
			pending.clock = clock;
			pending.held = held;
		}

		Memory given;

		if (putsASystemOn)
		{
			given = pending;
			pending = Memory();
			AskedFlag() = false;   // one put-on only, kept or not
		}

		return given;
	}
}
