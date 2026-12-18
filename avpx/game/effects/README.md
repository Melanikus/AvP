# avpx/game/effects: blood, sparks, smoke and marks on walls

This folder holds the short-lived things the game shows when something happens: a shot hits a wall, a creature bleeds, a grenade
goes off. None of it decides anything in the game; it is what the player sees of what was decided elsewhere.

| File | What it does |
|---|---|
| `avpx/game/effects/particle.h` | The list of every kind of particle (blood of each species, sparks, smoke, steam, flame, beams, tracers) and what one particle holds. Read this first. |
| `avpx/game/effects/particle.cpp` | The particle system: makes particles, moves and fades them each frame, and draws them. It also holds explosions, rocket and grenade trails, the 1999 rain, and ripples on water. |
| `avpx/game/effects/decal.h` | The list of every kind of decal (a mark drawn flat on a surface: a scorch, a bullet hole, blood of each species) and what one decal holds. |
| `avpx/game/effects/decal.cpp` | The decal system: puts a mark where something hit, keeps the marks of a level, and draws them. The Predator's three laser dots are here too. |
| `avpx/game/effects/decal_offset.h` | Checks one number of a decal that a level file places: which of several pictures side by side it shows. |
| `avpx/game/effects/lighting.h` | The list of light effects: explosion, muzzle flash, rocket jet, flare, plasma bolt, an object on fire. |
| `avpx/game/effects/lighting.cpp` | Gives a moving thing its light (a flare glows, a rocket lights the corridor) and runs small lights that live for a moment, such as an explosion's. |
| `avpx/game/effects/sfx.cpp` | "Special effect" objects that are drawn in their own way and not from a model: muzzle flashes and the Predator's plasma bolts. It also handles an object that is on fire. |
| `avpx/game/effects/paintball.cpp` | Paintball mode, switched on by the console command `PAINTBALL`: it places a chosen decal on whatever the player is aiming at. |

## Good to know

- **Words used here.** A "particle" is one small picture that moves and fades, such as a single spark. A "decal" is a flat mark
  left on a wall or floor.
- **Each kind is a row in a table.** To see how a kind of particle or decal looks, find its name in the list in `particle.h` or
  `decal.h`, then its row in the description table in the matching `.cpp` file.
- **Other folders make the effects; this one runs them.** Weapons, creatures and level objects call functions such as
  `MakeParticle` and `MakeImpactSparks` in `particle.cpp`. The sparks, steam and smoke a level's maker places are in
  `avpx/game/level-objects/bh_particle_generator.cpp`.
- **Later rain and water are elsewhere.** The rain and water surfaces added after 1999 are in `avpx/game/weather-water/`.
- **Particles, lights and decals are saved.** `particle.cpp`, `lighting.cpp` and `decal.cpp` each write their part of a saved
  game and read it back.
