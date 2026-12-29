# avpx/game/weapons: guns, claws and what they fire

This folder holds every weapon of the three species and its ammunition: the numbers that describe each one, the steps a weapon goes
through (idle, firing, reloading, being swapped), the things that fly once fired, and working out what a gun is aimed at.

## How it runs

**Each frame.** The renderer's frame (`avpx/renderer/shared/view.cpp`) calls `UpdateWeaponStateMachine` in `weapons.cpp`. It works out what the
player is aiming at (`CalculatePlayersTarget` in `targeting.cpp`), runs the timer of the weapon's state down, and when it is out moves the
weapon on to its next state (firing, reloading, swapping, recoil, waiting, unreadying, readying, back to idle). Each state has a function in
the weapon's row of `TemplateWeapon` (`equipment.cpp`) that plays the model's move. A gun with a file of its own is asked first, through
its hooks (`weapon_hooks.h`), and the common code does what it does for any gun only when the hooks leave it to it. When an idle weapon is
fired, the row's fire function runs: a shot along the line of sight goes to `HandleWeaponImpact` (damage, blood, marks), and a thing that
flies is made by `FireProjectileAmmo` in `bh_weapon.cpp`.

**Things that fly.** A rocket, grenade, bolt, disc or globule is an object with its own behaviour in `bh_weapon.cpp`. Each frame the game
runs that behaviour: it moves, leaves its trail, bounces or sticks, and when it hits something or its time is up it harms what is near,
plays its sound, tells the other machines in a network game and removes itself. Each has a save and a load function.

**Saves.** `Save_WeaponsCGlobals` and `Load_WeaponsCGlobals` (`weapons.cpp`) keep the common state; each later gun's own numbers are kept by
`Guns_SaveOwnStates` and the ones after it (`weapon_hooks.cpp`); each flying thing has its own block. A save is a file anybody may have
changed, so each number read from it is checked before it is used, and a block that fails is left out.

```
the renderer's frame -> UpdateWeaponStateMachine (weapons.cpp)
   |-- CalculatePlayersTarget (targeting.cpp): what the gun is aimed at, the smart gun's lock
   |-- the state's timer runs; when out, the next state (idle, firing, reloading, swapping ...)
   |-- the gun's hooks first (weapon_hooks.h, the later guns' own files), else the common code
   |-- the state's function from the weapon's row: TemplateWeapon / TemplateAmmo (equipment.cpp)
   |-- fire: FirePrimaryFunction of the row
   |       |-- line of sight -> HandleWeaponImpact (damage, effects)
   |       |-- a thing that flies -> FireProjectileAmmo (bh_weapon.cpp) -> its behaviour every frame
   |-- PositionPlayersWeapon: the model goes where the player is
saves: weapons.cpp (common) + weapon_hooks.cpp (each gun's own) + bh_weapon.cpp (each flying thing)
```

## The files

| File | What it does |
|---|---|
| `avpx/game/weapons/weapon_hooks.h` | Says how a gun with a file of its own joins the common weapon code. Short, and the best place to start. |
| `avpx/game/weapons/weapon_hooks.cpp` | What the common code offers those guns: telling a gun it has entered a new state, throwing a spent case out, the model file of each later gun and whether it can be drawn, which weapon belongs in a slot, and keeping each gun's own numbers in a save and from one level of a co-op campaign to the next. |
| `avpx/game/weapons/weapons.cpp` | The common weapon code. A weapon is a "state machine": at each moment it is in one state (idle, firing, reloading and so on), and `UpdateWeaponStateMachine` moves it to the next. Firing along a line of sight, close-up attacks and doing damage are here too. The largest file. |
| `avpx/game/weapons/weapons.h` | What the rest of the game may call in `weapons.cpp`: running the player's weapon each frame, placing it and its muzzle flash, what a shot or a thrown spear does where it hits, and doing damage to a thing or a part of its model. |
| `avpx/game/weapons/wristblade_strike.h` | Which mark of the Predator's wristblade animation a strike number looks for, and which strike numbers a saved game may hold. |
| `avpx/game/weapons/equipment.cpp` | The data of every weapon and every kind of ammunition as tables: its damage at each difficulty, the rounds in a magazine, its timings, and which functions fire it. Also the weapon keys of each species and the game's named damages. |
| `avpx/game/weapons/equipment.h` | The records those tables are made of, and the lists that number the weapons (`WEAPON_ID`), the weapon slots (`WEAPON_SLOT`) and the ammunition (`AMMO_ID`). |
| `avpx/game/weapons/equipment_util.cpp` | Gives the words the screen shows for a weapon's "rounds" and "magazines" (the flamethrower has its own). |
| `avpx/game/weapons/equipment_util.hpp` | The declarations of `equipment_util.cpp`. |
| `avpx/game/weapons/bh_weapon.cpp` | Projectiles: the behaviours of things that fly after being fired, such as rockets, grenades, plasma bolts, the flamethrower's fire and the Predator's disc, with their saves. |
| `avpx/game/weapons/bh_weapon.h` | The behaviours and the blocks of state of those flying things, and what fires them. |
| `avpx/game/weapons/targeting.cpp` | Works out where the gun points and what the player is aiming at, and the smart gun's lock on a target. |
| `avpx/game/weapons/targeting.h` | What the rest of the game may call in `targeting.cpp`: where to aim at an object, and the player's target. |
| `avpx/game/weapons/weapon_shotgun.cpp` | The marine's shotgun joined to the game: its states, its stock, its loading. Its sums are in `shotgun.h`. |
| `avpx/game/weapons/weapon_shotgun.h` | What the game's tables need to know about the shotgun: its own states, its firing and state functions and its hooks. |
| `avpx/game/weapons/shotgun.h` | The shotgun's sums with no game in them: its pellets and their spread, the slowdown, the stock, how many shells go in. |
| `avpx/game/weapons/weapon_sniper.cpp` | The sniper rifle joined to the game: its scope, its bolt, its zoom. Its zoom and its steps are in `weapon_sniper_sums.h`. |
| `avpx/game/weapons/weapon_sniper.h` | What the game's tables need to know about the sniper rifle: its own states, its firing and state functions and its hooks. |
| `avpx/game/weapons/weapon_sniper_sums.h` | The sniper rifle's thinking with no game in it: how far the scope is zoomed, how that slows the player and what the rifle does next. |
| `avpx/game/weapons/weapon_revolver.cpp` | The marine's revolver, with a cylinder that turns and rounds loaded one at a time, and a scope on secondary fire. |
| `avpx/game/weapons/weapon_revolver.h` | What the game's tables need to know about the revolver: its own states, its firing and state functions and its hooks. |
| `avpx/game/weapons/revolver.h` | The revolver's sums with no game in them: the chambers, what comes out when it is opened, how many rounds go in and the zoom of the scope. |
| `avpx/game/weapons/weapon_m79.cpp` | The M79 grenade launcher, which holds one grenade of three kinds, and the grenades once they have left the gun. |
| `avpx/game/weapons/weapon_m79.h` | What the game's tables need to know about the M79: its own state, its firing and state functions, its ammunition and its hooks. |
| `avpx/game/weapons/m79.h` | The M79's sums with no game in them: the three kinds, their spares, the tap that picks the next kind and taking in a box of ammunition. |
| `avpx/game/weapons/weapon_staff.cpp` | The Predator's staff: its swings, its throw and the thrown staff that flies, lands or stays in a body, with its save. |
| `avpx/game/weapons/weapon_staff.h` | What the game's tables need to know about the staff: its swing, throw and swap functions. |
| `avpx/game/weapons/staff.h` | The staff's numbers and sums with no game in them: its times, its swings and the checks of a saved staff. |
| `avpx/game/weapons/weapon_pulse_counter.cpp` | Puts the two-digit round counter on the pulse rifle's model. |
| `avpx/game/weapons/weapon_pulse_counter.h` | What the game's tables need to know about the counter: its hooks. |
| `avpx/game/weapons/weapon_pulse_counter_sums.h` | What the counter should say: its digits, how it spins down in a reload and when it follows the screen's number. |
| `avpx/game/weapons/weapon_scope.cpp` | Draws the scope picture over the screen for the sniper rifle and the revolver. |
| `avpx/game/weapons/weapon_scope.h` | The one call that draws the scope's picture. |
| `avpx/game/weapons/weapon_slots.h` | The marine's 14 weapon slots, how a save made when there were 11 is still read, and which weapons a search for the next one may stay on. |
| `avpx/game/weapons/weapon_reload.h` | Keeps the rounds left in a magazine when the player reloads early, so none is lost. |
| `avpx/game/weapons/weapon_pickups.h` | How a map asks, by an object's name, for a pick-up of a later gun or its ammunition, or of a Predator's weapon. |
| `avpx/game/weapons/weapon_sound_bank.h` | Checks one entry of the later guns' own sound file before it is used, on any bytes at all. |

## Good to know

- **Two layers.** The 1999 weapons are rows in the tables of `equipment.cpp`, run by the common code in `weapons.cpp`. Five
  later guns (shotgun, sniper rifle, revolver, M79, staff) each have a file of their own (`weapon_shotgun.cpp` and the others) and join in through a
  `WEAPON_HOOKS` record that their row in `equipment.cpp` points at. A gun with no hooks works as it always did. The
  pulse rifle's round counter (`weapon_pulse_counter.cpp`) joins in through hooks too.
- **To add a gun,** read `weapon_hooks.h`, then follow one of the five from its row in `equipment.cpp` to its own file.
- **Sums apart from the game.** `shotgun.h`, `revolver.h`, `m79.h`, `staff.h`, `weapon_sniper_sums.h`,
  `weapon_pulse_counter_sums.h`, `weapon_reload.h`, `weapon_slots.h` and `wristblade_strike.h` hold plain rules that need no level, model or graphics
  card, so tests such as `tests/revolver_test.cpp` and `tests/weapon_sniper_test.cpp` can try every path. Keep the game's
  types out of them.
- **The later guns' models and sounds are files of their own** that may be missing. `Weapon_CanBeDrawn` in `weapon_hooks.cpp`
  says whether a gun can be shown, and `weapon_sound_bank.h` checks each entry of the guns' sound file before it is used.
- **Pick-ups by name.** `weapon_pickups.h` says how a map asks for a pick-up of a later gun or its ammunition through an
  object's name.
- **Smaller files.** `weapon_pulse_counter.cpp` puts the two-digit round counter on the pulse rifle's model,
  `weapon_reload.h` keeps the rounds left in a magazine when the player reloads early, and `equipment_util.cpp` gives the text
  for a weapon's "rounds" and "magazines" words.
- **The weapons of computer-played creatures** are fired from `avpx/game/creatures/`; the effects of a hit (sparks, blood,
  marks) are made in `avpx/game/effects/`.
