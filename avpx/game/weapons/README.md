# avpx/game/weapons: guns, claws and what they fire

This folder holds every weapon of the three species and its ammunition: the numbers that describe each one, the steps a weapon goes
through (idle, firing, reloading, being swapped), the things that fly once fired, and working out what a gun is aimed at.

| File | What it does |
|---|---|
| `avpx/game/weapons/weapon_hooks.h` | Says how a gun with a file of its own joins the common weapon code. Short, and the best place to start. |
| `avpx/game/weapons/weapons.cpp` | The common weapon code. A weapon is a "state machine": at each moment it is in one state (idle, firing, reloading and so on), and `UpdateWeaponStateMachine` moves it to the next. Firing along a line of sight, close-up attacks and doing damage are here too. The largest file. |
| `avpx/game/weapons/equipment.cpp` | The data of every weapon and every kind of ammunition as tables: its damage at each difficulty, the rounds in a magazine, its timings, and which functions fire it. |
| `avpx/game/weapons/equipment.h` | The records those tables are made of, and the lists that number the weapons (`WEAPON_ID`) and ammunition (`AMMO_ID`). |
| `avpx/game/weapons/bh_weapon.cpp` | Projectiles: the behaviours of things that fly after being fired, such as rockets, grenades, plasma bolts, the flamethrower's fire and the Predator's disc. |
| `avpx/game/weapons/targeting.cpp` | Works out where the gun points and what the player is aiming at, and the smart gun's lock on a target. |
| `avpx/game/weapons/weapon_shotgun.cpp` | The marine's shotgun joined to the game. Its sums are in `shotgun.h`. |
| `avpx/game/weapons/weapon_sniper.cpp` | The sniper rifle joined to the game. Its zoom and its steps are in `weapon_sniper_sums.h`. |
| `avpx/game/weapons/weapon_revolver.cpp` | The marine's revolver, with a cylinder that turns and rounds loaded one at a time. Its sums are in `revolver.h`. |
| `avpx/game/weapons/weapon_m79.cpp` | The M79 grenade launcher, which holds one grenade of three kinds. Its sums are in `m79.h`. |
| `avpx/game/weapons/weapon_staff.cpp` | The Predator's staff. Its numbers are in `staff.h`. |
| `avpx/game/weapons/weapon_scope.cpp` | Draws the scope picture over the screen for the sniper rifle and the revolver. |
| `avpx/game/weapons/weapon_slots.h` | The marine's 14 weapon slots, and how a save made when there were 11 is still read. |
| `avpx/game/weapons/wristblade_strike.h` | Which mark of the Predator's wristblade animation a strike number looks for, and which strike numbers a saved game may hold. |

## Good to know

- **Two layers.** The 1999 weapons are rows in the tables of `equipment.cpp`, run by the common code in `weapons.cpp`. Five
  later guns (shotgun, sniper rifle, revolver, M79, staff) each have a `weapon_...cpp` file of their own and join in through a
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
