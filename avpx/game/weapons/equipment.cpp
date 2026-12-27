// Modified 2026-11-06 for the AvP port:
//   the marine has 14 weapon slots, with the cudgel last, and the new guns have their own files. See weapon_hooks.h
/*****************************************************************************************************//*KJL*****************************************************************************
* Equipmnt.c - contains the data for all equipment that can be used in the game. *
*                                                                                *
*****************************************************************************KJL*/
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "equipment.h"
#include "hmodel.h"
#include "sequences.h"
#include "weapons.h"
#include "shotgun.h"
#include "weapon_shotgun.h"
#include "weapon_sniper.h"
#include "weapon_pulse_counter.h"
#include "weapon_revolver.h"
#include "weapon_m79.h"
#include "weapon_staff.h"

#define USE_ENCUMBERANCE 0

/* Weapon Functions */

// AlienClawTrajectory: Defined in weapons.cpp: The alien claw's swipe, on the HUD: from pointing sideways to forward, moving out, down and forward as the state's time passes; turned round to face the other way.
extern void AlienClawTrajectory(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienClawEndTrajectory: Defined in weapons.cpp: The end of the alien claw's swipe: it keeps pointing forward and moves back to where it started.
extern void AlienClawEndTrajectory(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MeleeWeaponNullTrajectory: Defined in weapons.cpp: A melee weapon with nothing to show: it is moved far out of sight.
extern void MeleeWeaponNullTrajectory(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienTailTrajectory: Defined in weapons.cpp: The alien tail's strike, on the HUD: from pointing down to forward and to the side, and pushed out and forward, as the state's time passes (and back, after it).
extern void AlienTailTrajectory(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredDiscThrowTrajectory: Defined in weapons.cpp: The predator's disc being thrown, on the HUD: it moves from the right to the left and back, and turns, as the state's time passes.
extern void PredDiscThrowTrajectory(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredWristbladeTrajectory: Defined in weapons.cpp: The predator wristblade's strike, on the HUD: from pointing forward to forward, up and to the side, pushed forward as the state's time passes (and back, after it).
extern void PredWristbladeTrajectory(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// ParticleBeamSwapping: Defined in weapons.cpp: The particle beam's swap: its shape animation starts, forwards, once, at 36 frames a second.
extern void ParticleBeamSwapping(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PulseRifleSwapIn: Defined in weapons.cpp: The pulse rifle being brought out: its HUD model plays its coming animation, once, and a new burst starts.
extern void PulseRifleSwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PulseRifleSwapOut: Defined in weapons.cpp: The pulse rifle being put away: its HUD model plays its going animation, once.
extern void PulseRifleSwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PulseRifleGrenadeRecoil: Defined in weapons.cpp: The pulse rifle's grenade: its HUD model plays its second fire animation, once.
extern void PulseRifleGrenadeRecoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PulseRifleReloadClip: Defined in weapons.cpp: The pulse rifle reloading: its HUD model plays its reload animation, once.
extern void PulseRifleReloadClip(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PulseRifleFidget: Defined in weapons.cpp: The pulse rifle's fidget: the model stands still, and now and then plays its fidget animation, if it has one, and comes back.
extern void PulseRifleFidget(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// ParticleBeamReadying: Defined in weapons.cpp: The particle beam readying: its shape animation runs on.
extern void ParticleBeamReadying(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// ParticleBeamUnreadying: Defined in weapons.cpp: The particle beam unreadying: its shape animation starts backwards, once, then runs on.
extern void ParticleBeamUnreadying(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MinigunStartSpin: Defined in weapons.cpp: The minigun being readied: it spins at its idle speed, a new burst starts, the head's jolt is cleared, and its HUD model plays its firing animation at the idle spin.
extern void MinigunStartSpin(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MinigunStopSpin: Defined in weapons.cpp: The minigun spinning down: the spin slows each frame and the state holds until it reaches the idle speed; the animation's speed follows the spin, and the wind-down sound plays, or no sound once it has stopped.
extern void MinigunStopSpin(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// Maintain_Minigun: Defined in weapons.cpp: Keeps the minigun up each frame when it isn't firing: it spins down, the burst and the jolt end, and the wind-down sound plays until it has stopped.
extern void Maintain_Minigun(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncherRecoil: Defined in weapons.cpp: The grenade launcher's recoil: its HUD model plays its firing animation, once.
extern void GrenadeLauncherRecoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncherIdle: Defined in weapons.cpp: The grenade launcher idle: the bullets shown match its rounds, and the model stands still.
extern void GrenadeLauncherIdle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncherFidget: Defined in weapons.cpp: The grenade launcher's fidget: the model stands still, and now and then plays its fidget animation, if it has one, and comes back.
extern void GrenadeLauncherFidget(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncherNull: Defined in weapons.cpp: The grenade launcher's state with nothing to do: the round in the breach is hidden (it's shown again at the next update), and the model stands still.
extern void GrenadeLauncherNull(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncherReload: Defined in weapons.cpp: The grenade launcher reloading: its HUD model plays its reload animation; at the animation's key frame the drum is filled ahead of the state's end, a magazine is used, and the bullets shown match.
extern void GrenadeLauncherReload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncherReload_Change: Defined in weapons.cpp: The grenade launcher reloading for a change of grenades: the same, but the drum is filled only when it's empty.
extern void GrenadeLauncherReload_Change(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncher_SwapIn: Defined in weapons.cpp: The grenade launcher being brought out: its HUD model plays its coming animation, once.
extern void GrenadeLauncher_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncher_SwapOut: Defined in weapons.cpp: The grenade launcher being put away: its HUD model plays its going animation, once.
extern void GrenadeLauncher_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristBlade_Idle: Defined in weapons.cpp: The wristblade idle: its HUD model stands, runs while the player moves (if it has a running animation), and now and then fidgets.
extern void WristBlade_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristBlade_Strike: Defined in weapons.cpp: The wristblade's strike: its animation plays (GoGoGadgetWristbladePrimaryAttackAnimation), the state held until it ends; at its key frame it hits what's in front with the slash's sound. The older body in the #if 0 is left out.
extern void WristBlade_Strike(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristBlade_Strike_Secondary: Defined in weapons.cpp: The wristblade's second strike: the primary or secondary animation at random, then the same as the strike.
extern void WristBlade_Strike_Secondary(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristBlade_Readying: Defined in weapons.cpp: The wristblade being brought out: the model changes to its own hierarchy and plays its coming animation.
extern void WristBlade_Readying(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristBlade_Unreadying: Defined in weapons.cpp: The wristblade being put away: its going animation plays.
extern void WristBlade_Unreadying(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredPistol_SwapIn: Defined in weapons.cpp: The predator pistol being brought out: its coming animation plays, the state held until it ends.
extern void PredPistol_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredPistol_SwapOut: Defined in weapons.cpp: The predator pistol being put away: its going animation plays, the state held until it ends.
extern void PredPistol_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredPistol_Idle: Defined in weapons.cpp: The predator pistol idle: its model stands, runs while the player moves, and now and then fidgets.
extern void PredPistol_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredPistol_Firing: Defined in weapons.cpp: The predator pistol firing: its firing animation plays.
extern void PredPistol_Firing(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienClaw_Idle: Defined in weapons.cpp: The alien's claws idle: the claw repeats while the alien is on the floor, not while it jumps or falls; with the tail shown, the tail's two aiming animations are centred.
extern void AlienClaw_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienClaw_Recoil: Defined in weapons.cpp: After a claw swipe: each claw key frame passed is a hit on what is in front (MeleeWeapon_180Degree_Front_Core, 4000 out), with the swipe sound; then as when idle.
extern void AlienClaw_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienClaw_Strike: Defined in weapons.cpp: The alien's claw strike: a bite when something can be bitten (GetBitingTarget), landing halfway through the strike when its head is still in reach (CheckBiteIntegrity); otherwise the claws are brought out and a swipe picked by the alien's speed and stance: both claws standing still, a pounce with extra damage in a fast jump, else the hands in turn; the swipe's key frames are hits on what is in front.
extern void AlienClaw_Strike(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienClaw_SwapIn: Defined in weapons.cpp: The alien's claws being brought out: the left swipe is made ready on the HUD model without playing, the left hand strikes next, and the claws are the weapon shown.
extern void AlienClaw_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienClaw_SwapOut: Defined in weapons.cpp: The alien's claws being put away: nothing to do.
extern void AlienClaw_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienTail_Poise: Defined in weapons.cpp: The alien's tail being poised: the tail is brought out with its two aiming animations, centred; its damage is only penetrative, starting at 30 and growing while the poise move plays, about 65 a second, and held once the tail is poised.
extern void AlienTail_Poise(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienTail_Strike: Defined in weapons.cpp: The alien's tail strike: on its first frame the target is picked (AlienTail_TargetSelect) and aimed at, or the aim is centred; after that the target is dropped once gone or not drawn, the aim follows it, and at the key frame it takes the tail's damage, doubled from behind.
extern void AlienTail_Strike(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienGrab_Idle: Defined in weapons.cpp: The eating jaws idle: nothing to do.
extern void AlienGrab_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienGrab_SwapIn: Defined in weapons.cpp: The alien's eating jaws being brought out: made ready as the claws are (AlienClaw_SwapIn).
extern void AlienGrab_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienGrab_SwapOut: Defined in weapons.cpp: The eating jaws being put away: nothing to do.
extern void AlienGrab_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// AlienGrab_Strike: Defined in weapons.cpp: The alien's eating attack: only standing still on solid ground with gravity about straight down, the jaws are brought out and the eating animation plays; each of its two key frames passed is an eating hit (PC_Alien_Eat_Attack).
extern void AlienGrab_Strike(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PlasmaCaster_Idle: Defined in weapons.cpp: The plasma caster idle: its charge is topped up from the field charge, at once to Caster_Jumpstart when the field has enough for all of it, then slowly up to Caster_TrickleLevel; once any firing animation ends, the stand, run or an occasional fidget plays, and the weapon's sound is stopped.
extern void PlasmaCaster_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristConsole_Idle: Defined in weapons.cpp: The medicomp idle: the stand plays, the run when the player moves (if the model has it), and an occasional fidget when still.
extern void WristConsole_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristConsole_Use: Defined in weapons.cpp: Nothing calls it: the wrist display's use animation, in a line left out of equipment.cpp's table.
extern void WristConsole_Use(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// TemplateHands_SwapIn: Defined in weapons.cpp: The predator's hands being brought out, for the wristblade, the plasma caster and the medicomp: the hands come, the predator HUD's sound is stopped, and the plasma caster's damage starts at none.
extern void TemplateHands_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// TemplateHands_SwapOut: Defined in weapons.cpp: The predator's hands being put away: the model changes to pred_HUD's template, to have the right sections, and plays its going animation.
extern void TemplateHands_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristConsole_Readying: Defined in weapons.cpp: The wrist display being brought up, for the plasma caster and the medicomp: the display's model from the predator HUD file, refused in words when the file has none or it can't play; the model is changed to it and it comes in over 2.1 seconds.
extern void WristConsole_Readying(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristConsole_Unreadying: Defined in weapons.cpp: The wrist display being put away: it goes in 1.6 seconds.
extern void WristConsole_Unreadying(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// SADAR_SwapIn: Defined in weapons.cpp: The rocket launcher being brought out (also the frisbee launcher): it comes in a second.
extern void SADAR_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// SADAR_SwapOut: Defined in weapons.cpp: The rocket launcher being put away: it goes in a second.
extern void SADAR_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// SADAR_Idle: Defined in weapons.cpp: The rocket launcher's other states: it stands still.
extern void SADAR_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// SADAR_Fidget: Defined in weapons.cpp: The rocket launcher idle: it stands still, and now and then fidgets when idle for more than a second.
extern void SADAR_Fidget(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// SADAR_Recoil: Defined in weapons.cpp: The rocket launcher's recoil: its firing animation plays in a sixth of a second.
extern void SADAR_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// SADAR_Reload: Defined in weapons.cpp: The rocket launcher being reloaded: its reload plays in 1.5 seconds.
extern void SADAR_Reload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericMarineWeapon_SwapIn: Defined in weapons.cpp: A marine weapon being brought out: it comes in its template's swap-in time; a new burst, the flame timer and the staff attack cleared.
extern void GenericMarineWeapon_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericMarineWeapon_SwapOut: Defined in weapons.cpp: A marine weapon being put away: it goes in its template's swap-out time.
extern void GenericMarineWeapon_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericMarineWeapon_Idle: Defined in weapons.cpp: A marine weapon idle: its own idle animation, and now and then a fidget when idle for more than a second; the flame timer and the staff attack cleared.
extern void GenericMarineWeapon_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericMarineWeapon_Firing: Defined in weapons.cpp: A marine weapon firing (the smartgun, the flamethrower): its firing animation loops.
extern void GenericMarineWeapon_Firing(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericMarineWeapon_Reload: Defined in weapons.cpp: A marine weapon being reloaded: its reload plays in its template's reload time.
extern void GenericMarineWeapon_Reload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericPredatorWeapon_SwapIn: Defined in weapons.cpp: A predator weapon being brought out: it comes in its template's swap-in time; the flame timer cleared.
extern void GenericPredatorWeapon_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericPredatorWeapon_SwapOut: Defined in weapons.cpp: A predator weapon being put away: it goes in its template's swap-out time.
extern void GenericPredatorWeapon_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericPredatorWeapon_Idle: Defined in weapons.cpp: A predator weapon idle: its own idle animation, the run when the player moves (if the model has it), and an occasional fidget when still.
extern void GenericPredatorWeapon_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericPredatorWeapon_Firing: Defined in weapons.cpp: The speargun firing: its firing animation loops in its template's firing time.
extern void GenericPredatorWeapon_Firing(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericPredatorWeapon_Firing_Secondary: Defined in weapons.cpp: Nothing calls it: a predator weapon's second firing animation, looped in its template's time.
extern void GenericPredatorWeapon_Firing_Secondary(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// GenericPredatorWeapon_Reload: Defined in weapons.cpp: The speargun being reloaded: the predator's wrist programming animation plays in the reload time.
extern void GenericPredatorWeapon_Reload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredatorDisc_Throwing: Defined in weapons.cpp: Left out of the build (#if 0): an older throw of the predator's disc, timed by the firing state.
extern void PredatorDisc_Throwing(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredatorDisc_Reload: Defined in weapons.cpp: The disc being reloaded: the hand goes, the disc shows on it again, and the hand comes back.
extern void PredatorDisc_Reload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PredatorDisc_Recoil: Defined in weapons.cpp: After the disc's throw: as when a predator weapon is idle, and a disc still on the hand leaves it at the key frame.
extern void PredatorDisc_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// PlasmaCaster_Recoil: Defined in weapons.cpp: The plasma caster's shot: under Caster_MinCharge only the empty sound; else an energy bolt whose damage grows with the charge (up to the NPC-killing damage at Caster_NPCKill, then towards the player-killing one at Caster_PCKill), and the charge back to Caster_Jumpstart from the field charge, or what it holds.
extern void PlasmaCaster_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristBlade_WindUp: Defined in weapons.cpp: The wristblade's wind-up: the pull-back starts and the base damage is set; each key frame passed in the pull-back counts one step further (Wristblade_StrikeType); at its end the blade is held, and after 4 seconds held it is let down again and the wind-up ends.
extern void WristBlade_WindUp(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// WristBlade_WindUpStrike: Defined in weapons.cpp: The wristblade's strike once the fire key is let go after its wind-up.
extern void WristBlade_WindUpStrike(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// SpikeyThing_Use: Defined in weapons.cpp: The medicomp's healing: the predator decloaks; at its first key frame a fire on the player is put out; at its second the player's health goes back to the start, with a roar and a green flash, and the weapon before it is taken up again (the wristblade if none).
extern void SpikeyThing_Use(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// Extinguisher_Use: Defined in weapons.cpp: The medicomp putting out a fire: the predator decloaks, and at its key frame the fire on the player is put out.
extern void Extinguisher_Use(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// Secondary_PlasmaCaster_Recoil: Defined in weapons.cpp: After the plasma caster's second key: the animation goes on and the weapon's sound is stopped.
extern void Secondary_PlasmaCaster_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// Minigun_SwapIn: Defined in weapons.cpp: The minigun being brought out: its readying sound, a new burst, and the flame timer cleared.
extern void Minigun_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// SpearGun_Recoil: Defined in weapons.cpp: The speargun's recoil: its firing animation plays once in the recoil time.
extern void SpearGun_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarinePistol_Firing: Defined in weapons.cpp: The one pistol firing: its stock-back delta is taken away; the fire (or, with the last round, the other fire) plays, and a casing flies out.
extern void MarinePistol_Firing(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarinePistol_Fidget: Defined in weapons.cpp: The one pistol idle: the stock-back delta taken away; it stands still while it has rounds, and now and then fidgets when idle for more than a second.
extern void MarinePistol_Fidget(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarinePistol_Reload: Defined in weapons.cpp: The one pistol being reloaded: the stock-back delta taken away; the reload plays in the template's time; in a network game with the pistol's endless rounds, a magazine is given back.
extern void MarinePistol_Reload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarinePistol_SwapOut: Defined in weapons.cpp: The one pistol being put away: it goes in the template's time, its stock held back when empty; the two pistols' rounds and magazines set from it.
extern void MarinePistol_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarinePistol_SwapIn: Defined in weapons.cpp: The one pistol being brought out: its stock held back when it is empty; it comes in the template's time; a new burst, the flame timer and the staff attack cleared.
extern void MarinePistol_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// Cudgel_Strike: Defined in weapons.cpp: The cudgel's strike: its swing plays, the state held until the swing ends; at its key frame it hits what's in front (MeleeWeapon_90Degree_Front_Core) with its sound.
extern void Cudgel_Strike(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarineTwoPistols_Firing: Defined in weapons.cpp: The two pistols firing the first key: the hand that just fired (LastHand) plays its fire, or its slide back on the last round, and throws a casing; then the stand.
extern void MarineTwoPistols_Firing(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarineTwoPistols_SecondaryFiring: Defined in weapons.cpp: The two pistols firing the second key: as the first, then the crossover animation.
extern void MarineTwoPistols_SecondaryFiring(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarineTwoPistols_Fidget: Defined in weapons.cpp: The two pistols idle: nothing while a hand still fires or the crossover is still on; then the stand, and now and then a fidget when idle for more than a second.
extern void MarineTwoPistols_Fidget(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarineTwoPistols_Reload: Defined in weapons.cpp: The two pistols being reloaded: the reload plays in the template's time; in a network game with the pistols' endless rounds, a magazine each is given back.
extern void MarineTwoPistols_Reload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarineTwoPistols_SwapOut: Defined in weapons.cpp: The two pistols being put away: they go in the template's time; the one pistol's magazines (at most 99) and rounds set from theirs.
extern void MarineTwoPistols_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// MarineTwoPistols_SwapIn: Defined in weapons.cpp: The two pistols being brought out: they come in the template's time, an empty hand's slide held back; a new burst, the flame timer and the staff attack cleared.
extern void MarineTwoPistols_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// Frisbee_Recoil: Defined in weapons.cpp: The frisbee launcher's recoil: the launch sound, the fire animation, and the frisbee fired (FireNonAutomaticWeapon).
extern void Frisbee_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// Frisbee_Firing: Defined in weapons.cpp: The frisbee launcher firing: a muzzle flash on the player and its other fire animation.
extern void Frisbee_Firing(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);

// GrenadeLauncherInit: Defined in weapons.cpp: Finds the grenade launcher's six bullet sections in its HUD model and shows those its rounds fill.
extern void GrenadeLauncherInit(PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncherFire: Defined in weapons.cpp: Fires one grenade (FireNonAutomaticWeapon).
extern int GrenadeLauncherFire(PLAYER_WEAPON_DATA *weaponPtr);

// WeaponSetStartFrame: Defined in weapons.cpp: Does nothing: its old shape animation body is left out (#if 0).
extern void WeaponSetStartFrame(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);

// FireBurstWeapon: Defined in weapons.cpp: fires a gun whose rate of fire is as fast as the frame rate or faster, by working out how many shots fall in this frame.
extern int FireBurstWeapon(PLAYER_WEAPON_DATA *weaponPtr);
// FireMinigun: Defined in weapons.cpp: Fires the minigun for one frame: it spins up while the player stands on the floor (it spins down, firing nothing, while the player moves); at full speed it fires (FireAutomaticWeapon), pushes a moving player back and jolts the head. Gives 1 when it fired.
extern int FireMinigun(PLAYER_WEAPON_DATA *weaponPtr);
// FireAutomaticWeapon: Defined in weapons.cpp: Fires an automatic weapon for one frame: as many rounds go as its firing rate gives in the frame's time, the rounds kept as a 16.16 number; each whole round makes a projectile or a line-of-sight shot. Gives the number fired.
extern int FireAutomaticWeapon(PLAYER_WEAPON_DATA *weaponPtr);
// FireNonAutomaticWeapon: Defined in weapons.cpp: Fires one round of the weapon's primary ammunition: a projectile or a line-of-sight shot. Gives 1.
extern int FireNonAutomaticWeapon(PLAYER_WEAPON_DATA *weaponPtr);
// FireNonAutomaticSecondaryAmmo: Defined in weapons.cpp: Fires one round of the weapon's secondary ammunition: a projectile or a line-of-sight shot. Gives 1.
extern int FireNonAutomaticSecondaryAmmo(PLAYER_WEAPON_DATA *weaponPtr);
// GrenadeLauncherChangeAmmo: Defined in weapons.cpp: The grenade launcher's change of grenades: the next kind round the list that it has rounds or magazines of; nothing happens if it has none of any other.
extern int GrenadeLauncherChangeAmmo(PLAYER_WEAPON_DATA *weaponPtr);
// PredDiscChangeMode: Defined in weapons.cpp: The predator disc's second fire: changing the disc's mode, left out (#if 0), so it does nothing. Gives 0.
extern int PredDiscChangeMode(PLAYER_WEAPON_DATA *weaponPtr);
// PredatorDisc_Prefiring: Defined in weapons.cpp: The disc's and the frisbee launcher's fire key: nothing to do, the throw is the firing state's.
extern int PredatorDisc_Prefiring(PLAYER_WEAPON_DATA *weaponPtr);
// SmartgunSecondaryFire: Defined in weapons.cpp: The smart gun's second fire: it switches between tracking and free aim, says which on the screen with a sound, and waits.
extern int SmartgunSecondaryFire(PLAYER_WEAPON_DATA *weaponPtr);
// DamageObjectInLineOfSight: Defined in weapons.cpp: A melee hit on whatever is drawn just in front of the player: each object drawn within the activation ranges is pushed along the player's facing by the weapon's cutting damage and its mass, and damaged by the weapon's primary ammunition. Gives 1.
extern int DamageObjectInLineOfSight(PLAYER_WEAPON_DATA *weaponPtr);
// MeleeWeapon_180Degree_Front: Defined in weapons.cpp: A 180-degree melee strike with the weapon's primary ammunition (MeleeWeapon_180Degree_Front_Core).
extern int MeleeWeapon_180Degree_Front(PLAYER_WEAPON_DATA *weaponPtr);
// MeleeWeapon_90Degree_Front: Defined in weapons.cpp: A 90-degree melee strike with the weapon's primary ammunition (MeleeWeapon_90Degree_Front_Core).
extern int MeleeWeapon_90Degree_Front(PLAYER_WEAPON_DATA *weaponPtr);
// PlayerFireFlameThrower: Defined in weapons.cpp: Fires the flamethrower for one frame: its rounds go at its firing rate; with a muzzle flash section and the target further than 2500, the flame goes from the muzzle, and otherwise from just in front of the player. Gives 1.
extern int PlayerFireFlameThrower(PLAYER_WEAPON_DATA *weaponPtr);
// FirePCPlasmaCaster: Defined in weapons.cpp: Nothing calls it: an older plasma caster shot, named only in a line left out of equipment.cpp's table; with at least Caster_Jumpstart of charge, a bolt whose damage grows with the charge, and the charge back to Caster_Jumpstart from the field charge.
extern int FirePCPlasmaCaster(PLAYER_WEAPON_DATA *weaponPtr);
// SecondaryFirePCPlasmaCaster: Defined in weapons.cpp: The plasma caster's fire function, used for both of its fire keys: the aim animation starts and stops at its key frame, and while the key is held the caster charges from the field charge, fully in Caster_Chargetime, with the charging sound; the shot itself is PlasmaCaster_Recoil's.
extern int SecondaryFirePCPlasmaCaster(PLAYER_WEAPON_DATA *weaponPtr);
// FirePredPistol: Defined in weapons.cpp: Nothing calls it: a predator pistol shot named only in a line left out of equipment.cpp's table; with enough field charge, a projectile, and the charge taken.
extern int FirePredPistol(PLAYER_WEAPON_DATA *weaponPtr);
// FireSpeargun: Defined in weapons.cpp: The speargun's shot: a spear taken (not in pig-sticking mode, which fires a spread of them instead); the thing aimed at is struck at once (HandleSpearImpact), and the player is pushed back unless they stand still on the floor.
extern int FireSpeargun(PLAYER_WEAPON_DATA *weaponPtr);
// FireSpikeyThing: Defined in weapons.cpp: The medicomp's first fire key, to heal: only with more than MEDICOMP_USE_THRESHOLD of field charge and the player hurt or burning; decloaks, takes MEDICOMP_DRAIN_BLOCK of the charge and starts the healing animation.
extern int FireSpikeyThing(PLAYER_WEAPON_DATA *weaponPtr);
// FireExtinguisher: Defined in weapons.cpp: The medicomp's second fire key, to put out a fire: only with more than EXTINGUISHER_USE_THRESHOLD of field charge and the player on fire; decloaks, takes EXTINGUISHER_DRAIN_BLOCK and starts the animation that puts the fire out.
extern int FireExtinguisher(PLAYER_WEAPON_DATA *weaponPtr);
// PlayerFirePredPistolFlechettes: Defined in weapons.cpp: The predator pistol's flechettes, while the key is held: they take field charge for the frame's time and fly from the muzzle's flash point (or the gun's middle); none once the charge is gone.
extern int PlayerFirePredPistolFlechettes(PLAYER_WEAPON_DATA *weaponPtr);
// PredPistolSecondaryFire: Defined in weapons.cpp: The predator pistol's second fire key: with PredPistol_ShotCost of field charge, one projectile shot, and the charge taken.
extern int PredPistolSecondaryFire(PLAYER_WEAPON_DATA *weaponPtr);
// FireMarineTwoPistolsPrimary: Defined in weapons.cpp: The two pistols' first fire key (FireMarineTwoPistols).
extern int FireMarineTwoPistolsPrimary(PLAYER_WEAPON_DATA *weaponPtr);
// FireMarineTwoPistolsSecondary: Defined in weapons.cpp: The two pistols' second fire key (FireMarineTwoPistols).
extern int FireMarineTwoPistolsSecondary(PLAYER_WEAPON_DATA *weaponPtr);

/*KJL****************************************************************************************
*  										G L O B A L S 	            					    *
****************************************************************************************KJL*/
/* CDF 2/10/97 Key for weapons vs. slots... */
// Each list says how long it is itself, so that one left short can't quietly fill up with zeros, because 0 is the pulse rifle. The compiler checks each against the length in equipment.h.
enum WEAPON_ID MarineWeaponKey[] = {
	WEAPON_PULSERIFLE,
	WEAPON_SMARTGUN,
    WEAPON_FLAMETHROWER,
    WEAPON_SADAR,
    WEAPON_GRENADELAUNCHER,
    WEAPON_MINIGUN,	 
	WEAPON_FRISBEE_LAUNCHER,
	WEAPON_MARINE_PISTOL,
	WEAPON_TWO_PISTOLS,
	WEAPON_AUTOSHOTGUN,
	WEAPON_SONICCANNON, // the sniper rifle
	WEAPON_BEAMCANNON, // the revolver
	WEAPON_MYSTERYGUN, // the M79
	WEAPON_CUDGEL
};

// Which weapon belongs in each slot of a Predator, in slot order, with none for the slots it does not use.
enum WEAPON_ID PredatorWeaponKey[] = {
    WEAPON_PRED_WRISTBLADE,
	WEAPON_PRED_RIFLE,
	WEAPON_PRED_SHOULDERCANNON,
	WEAPON_PRED_MEDICOMP,
	WEAPON_PRED_PISTOL,
	WEAPON_PRED_DISC,
	WEAPON_PRED_STAFF,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON
};

// Which weapon belongs in each slot of an Alien, in slot order, with none for the slots it does not use.
enum WEAPON_ID AlienWeaponKey[] = {
    WEAPON_ALIEN_CLAW,
	WEAPON_ALIEN_GRAB,
    WEAPON_ALIEN_SPIT,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON,
	NULL_WEAPON
};

/* KJL 10:45:56 09/20/96 - contains all the generic weapon info */
TEMPLATE_WEAPON_DATA	TemplateWeapon[MAX_NO_OF_WEAPON_TEMPLATES] =
{

	/*KJL**************
	* 	PULSE RIFLE   *
	**************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_10MM_CULW,
		/* SecondaryAmmoID; */
		AMMO_PULSE_GRENADE,

		FireBurstWeapon, /* FirePrimaryFunction */
		FireNonAutomaticSecondaryAmmo, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */
		   
	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,							/* WEAPONSTATE_IDLE	*/
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			65536,						/* WEAPONSTATE_RELOAD_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_FIRING_SECONDARY	*/
			65536,					/* WEAPONSTATE_RECOIL_SECONDARY	*/
			65536,						/* WEAPONSTATE_RELOAD_SECONDARY	*/
			65536*8,  					/* WEAPONSTATE_SWAPPING_IN	*/
			65536*8,  					/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			PulseRifleFidget,  /* WEAPONSTATE_IDLE	*/
			WeaponSetStartFrame,  /* WEAPONSTATE_FIRING_PRIMARY */
			NULL,  /* WEAPONSTATE_RECOIL_PRIMARY */
			PulseRifleReloadClip,  /* WEAPONSTATE_RELOAD_PRIMARY */
			WeaponSetStartFrame,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			PulseRifleGrenadeRecoil,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			PulseRifleSwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			PulseRifleSwapOut,  /* WEAPONSTATE_SWAPPING_OUT */
			NULL,  /* WEAPONSTATE_JAMMED */
			NULL,  /* WEAPONSTATE_WAITING */
			NULL,  /* WEAPONSTATE_READYING */
			NULL,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1000*65536/60,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius */
	    0,
		/* RestPosition; */
		//{300,400,800},
		{0,0,0},
		
		/* RecoilMaxZ; */
		90, //0, //60,
		/* RecoilMaxRandomZ; */
		60, //0, //31,
		/* RecoilMaxXTilt; */
		30, //0, //31,
		/* RecoilMaxYTilt; */
		30, //0, //15,

		/* StrikePosition */
		{0,0,0},
		
		/* Name; */
		TEXTSTRING_INGAME_PULSERIFLE,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Pulse Rifle",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif		
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		1,
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
		&PulseCounter_Hooks, /* the two digits on its model. See weapon_pulse_counter.cpp */
	},
	
	/*KJL*********************
	* 	WEAPON_AUTOSHOTGUN   *
	*********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_PLAYER_SHOTGUN,
		/* SecondaryAmmoID; */
		AMMO_NONE,

		FireShotgun, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		Shotgun_WhenBroughtUp, /* WeaponInitFunction */

		/* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
			65536, /* WEAPONSTATE_RECOIL_PRIMARY */
			65536, /* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RELOAD_SECONDARY */

			65536*5/4, /* WEAPONSTATE_SWAPPING_IN */
			65536*5/4, /* WEAPONSTATE_SWAPPING_OUT */
			65536, /* WEAPONSTATE_JAMMED */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

			65536*10/3, /* kShotgunState_Lift */
			65536*10/3, /* kShotgunState_LoadShell */
			65536*10/3, /* kShotgunState_Lower */
			65536*10/7, /* kShotgunState_Pump */
			65536, /* kShotgunState_StockOpening */
			65536*40/7, /* kShotgunState_ZoomIn */
			65536*40/7, /* kShotgunState_ZoomOut */
			65536, /* kShotgunState_StockClosing */
			65536*40/7, /* kShotgunState_ZoomOutToLoad */
			65536*40/7, /* kShotgunState_ZoomInAfterLoad */
			65536*40/7, /* kShotgunState_ZoomOutToPutAway */
			65536, /* kShotgunState_ClosingToPutAway */
		},
		{
			Shotgun_Idle, /* WEAPONSTATE_IDLE */

			NULL, /* WEAPONSTATE_FIRING_PRIMARY */
			Shotgun_Recoil, /* WEAPONSTATE_RECOIL_PRIMARY */
			NULL, /* WEAPONSTATE_RELOAD_PRIMARY: the gun goes straight on to its own loading */

			NULL, /* WEAPONSTATE_FIRING_SECONDARY */
			NULL, /* WEAPONSTATE_RECOIL_SECONDARY */
			NULL, /* WEAPONSTATE_RELOAD_SECONDARY */

			Shotgun_SwapIn, /* WEAPONSTATE_SWAPPING_IN */
			Shotgun_SwapOut, /* WEAPONSTATE_SWAPPING_OUT */
			NULL, /* WEAPONSTATE_JAMMED */

			NULL, /* WEAPONSTATE_WAITING */
			NULL, /* WEAPONSTATE_READYING */
			NULL, /* WEAPONSTATE_UNREADYING */

			Shotgun_Lift, /* kShotgunState_Lift */
			Shotgun_LoadShell, /* kShotgunState_LoadShell */
			Shotgun_Lower, /* kShotgunState_Lower */
			Shotgun_Pump, /* kShotgunState_Pump */
			Shotgun_StockMoves, /* kShotgunState_StockOpening */
			NULL, /* kShotgunState_ZoomIn */
			NULL, /* kShotgunState_ZoomOut */
			Shotgun_StockMoves, /* kShotgunState_StockClosing */
			NULL, /* kShotgunState_ZoomOutToLoad */
			NULL, /* kShotgunState_ZoomInAfterLoad */
			NULL, /* kShotgunState_ZoomOutToPutAway */
			Shotgun_StockMoves, /* kShotgunState_ClosingToPutAway */
		},

		/* ProbabilityOfJamming; */
		32,
		/* FiringRate; */
		1*65536,

		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
		/* GunCrosshairSpeed; integer, how fast the gun moves. */
		160,
		/* SmartTargetRadius in pixels */
		0,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		0,
		/* RecoilMaxRandomZ; */
		0,
		/* RecoilMaxXTilt; */
		0,
		/* RecoilMaxYTilt; */
		0,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_SHOTGUN,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
		"Sntrymuz",
		/* RiffName */
		"MelPyth_MarHUD",
		/* HierarchyName */
		"Shotgun",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple */
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			kShotgunFiringSlowdown, /* MovementMultiple */
			kShotgunFiringSlowdown, /* TurningMultiple */
			kShotgunFiringSlowdown, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple */
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},

		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire :1; */
		0,
		/* PrimaryIsAutomatic :1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,

		/* SecondaryIsRapidFire :1; */
		0,
		/* SecondaryIsAutomatic :1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,

		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		1,

		/* Hooks */
		&Shotgun_Hooks,
	},
	/*KJL******************
	* 	WEAPON_SMARTGUN   *
	******************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_SMARTGUN,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		FireBurstWeapon, /* FirePrimaryFunction */
		SmartgunSecondaryFire, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			65536,						/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536*4,					/* WEAPONSTATE_SWAPPING_IN	 was 2/3? */
			65536*4,					/* WEAPONSTATE_SWAPPING_OUT	 was 2/3? */
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_IDLE	*/
			GenericMarineWeapon_Firing,  /* WEAPONSTATE_FIRING_PRIMARY */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RECOIL_PRIMARY */
			GenericMarineWeapon_Reload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			GenericMarineWeapon_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			GenericMarineWeapon_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_JAMMED */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_WAITING */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_READYING */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    50*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    55000,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		60, //60,
		/* RecoilMaxRandomZ; */
		31, //31,
		/* RecoilMaxXTilt; */
		15, //31,
		/* RecoilMaxYTilt; */
		15, //15,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_SMARTGUN,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Smart Gun",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			3*ONE_FIXED/4, /* MovementMultiple	*/
			3*ONE_FIXED/4, /* TurningMultiple */
			3*ONE_FIXED/4, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED/2, /* MovementMultiple	*/
			ONE_FIXED/2, /* TurningMultiple */
			ONE_FIXED/2, /* JumpingMultiple */
			1, /* CanCrouch */
			0, /* CanRun */
		},
		{ /* Encum_FireSec */
			3*ONE_FIXED/4, /* MovementMultiple	*/
			3*ONE_FIXED/4, /* TurningMultiple */
			3*ONE_FIXED/4, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif

		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		1,
		/* PrimaryIsRapidFire   :1; */   
		1,
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,	
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},
	/*KJL**********************
	*   WEAPON_FLAMETHROWER   *
	**********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_FLAMETHROWER,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		PlayerFireFlameThrower, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			65536,						/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_IDLE	*/
			GenericMarineWeapon_Firing,  /* WEAPONSTATE_FIRING_PRIMARY */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RECOIL_PRIMARY */
			GenericMarineWeapon_Reload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			GenericMarineWeapon_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			GenericMarineWeapon_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_JAMMED */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_WAITING */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_READYING */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    15*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{-350,0,0},
		
		/* RecoilMaxZ; */
		0, //60,
		/* RecoilMaxRandomZ; */
		0, //31,
		/* RecoilMaxXTilt; */
		0, //31,
		/* RecoilMaxYTilt; */
		0, //15,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_FLAMETHROWER,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    NULL,/* ie. no muzzle flash */
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Flamethrower",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif

		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		1,  
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		1,
		/* FireSecondaryLate */
		1,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	/*KJL*******************
	*   WEAPON_PLASMAGUN   *
	*******************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_PLASMA,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		NULL, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			0,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			65536,						/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			NULL,  /* WEAPONSTATE_IDLE	*/
			NULL,  /* WEAPONSTATE_FIRING_PRIMARY */
			NULL,  /* WEAPONSTATE_RECOIL_PRIMARY */
			NULL,  /* WEAPONSTATE_RELOAD_PRIMARY */
			NULL,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			NULL,  /* WEAPONSTATE_SWAPPING_IN	*/
			NULL,  /* WEAPONSTATE_SWAPPING_OUT	*/
			NULL,  /* WEAPONSTATE_JAMMED */
			NULL,  /* WEAPONSTATE_WAITING */
			NULL,  /* WEAPONSTATE_READYING */
			NULL,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    5500,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		0,
		/* RecoilMaxRandomZ; */
		0,
		/* RecoilMaxXTilt; */
		0,
		/* RecoilMaxYTilt; */
		0,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_BLANK,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		NULL,
		/* HierarchyName */
		NULL,
		/* InitialSequenceType */
		-1,
		/* InitialSubSequence */
		-1,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif

		/* UseStateMovement :1; */
		1,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	/*KJ****************
	*   WEAPON_SADAR   *
	****************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_SADAR_TOW,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		FireNonAutomaticWeapon, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	65536*6, 					/* WEAPONSTATE_RECOIL_PRIMARY */
			65536*2/3,					/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			SADAR_Fidget,  /* WEAPONSTATE_IDLE	*/
			SADAR_Idle,  /* WEAPONSTATE_FIRING_PRIMARY */
			SADAR_Recoil,  /* WEAPONSTATE_RECOIL_PRIMARY */
			SADAR_Reload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			SADAR_Idle,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			SADAR_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			SADAR_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			SADAR_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			SADAR_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			SADAR_Idle,  /* WEAPONSTATE_JAMMED */
			SADAR_Idle,  /* WEAPONSTATE_WAITING */
			SADAR_Idle,  /* WEAPONSTATE_READYING */
			SADAR_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		0, //200,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //24,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_SADAR,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Rocket Launcher",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			0, /* MovementMultiple	*/
			0, /* TurningMultiple */
			0, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif
		
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},
	/*KJL*************************
	*   WEAPON_GRENADELAUNCHER   *
	*************************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_GRENADE,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		GrenadeLauncherFire, /* FirePrimaryFunction */
		GrenadeLauncherChangeAmmo, /* FireSecondaryFunction */
		GrenadeLauncherInit,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	(65536*3)/4, // Was *6...		/* WEAPONSTATE_RECOIL_PRIMARY */
			(65536*3)/4,	/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			(65536*3)/4,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536*4,					/* WEAPONSTATE_SWAPPING_IN	*/
			65536*4,					/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			GrenadeLauncherFidget,  /* WEAPONSTATE_IDLE	*/
			GrenadeLauncherNull,  /* WEAPONSTATE_FIRING_PRIMARY */
			GrenadeLauncherRecoil,  /* WEAPONSTATE_RECOIL_PRIMARY */
			GrenadeLauncherReload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			NULL,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			GrenadeLauncherReload_Change,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			GrenadeLauncherIdle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			GrenadeLauncher_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			GrenadeLauncher_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			GrenadeLauncherIdle,  /* WEAPONSTATE_JAMMED */
			GrenadeLauncherIdle,  /* WEAPONSTATE_WAITING */
			GrenadeLauncherIdle,  /* WEAPONSTATE_READYING */
			GrenadeLauncherIdle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		0, //60,
		/* RecoilMaxRandomZ; */
		0, //31,
		/* RecoilMaxXTilt; */
		0, //31,
		/* RecoilMaxYTilt; */
		0, //15,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_GRENADELAUNCHER,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Grenade Launcher",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			2*ONE_FIXED/3, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			2*ONE_FIXED/3, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			2*ONE_FIXED/3, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif

		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		1,
	},
	/*KJL*****************
	*   WEAPON_MINIGUN   *
	*****************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_MINIGUN,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		FireMinigun, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			65536*2,	/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536*4,					/* WEAPONSTATE_SWAPPING_IN	*/
			65536*4,					/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			65536, /* WEAPONSTATE_UNREADYING */

		},
		{
			Maintain_Minigun,  /* WEAPONSTATE_IDLE	*/
			Maintain_Minigun,  /* WEAPONSTATE_FIRING_PRIMARY */
			Maintain_Minigun,  /* WEAPONSTATE_RECOIL_PRIMARY */
			Maintain_Minigun,  /* WEAPONSTATE_RELOAD_PRIMARY */
			Maintain_Minigun,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			Maintain_Minigun,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			Maintain_Minigun,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			Minigun_SwapIn,		/* WEAPONSTATE_SWAPPING_IN	*/
			NULL,  /* WEAPONSTATE_SWAPPING_OUT	*/
			Maintain_Minigun,  /* WEAPONSTATE_JAMMED */
			Maintain_Minigun,  /* WEAPONSTATE_WAITING */
			MinigunStartSpin,  /* WEAPONSTATE_READYING */
			MinigunStopSpin,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    //60*65536,
	    100*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		60, //60, //0,
		/* RecoilMaxRandomZ; */
		31, //31, //0,
		/* RecoilMaxXTilt; */
		31, //31, //31, //0,
		/* RecoilMaxYTilt; */
		31, //15, //15, //0,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_MINIGUN,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Minigun",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,
		
		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			2*ONE_FIXED/3, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			0, /* MovementMultiple	*/
			2*ONE_FIXED/3, /* TurningMultiple */
			0, /* JumpingMultiple */
			1, /* CanCrouch */
			0, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			0, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			#if FORCE_MINIGUN_STOP
			0, 			   /* MovementMultiple	*/
			#else
			2*ONE_FIXED/3, /* MovementMultiple	*/
			#endif
			7*ONE_FIXED/8, /* TurningMultiple */
			#if FORCE_MINIGUN_STOP
			0, 			   /* JumpingMultiple */
			#else
			2*ONE_FIXED/3, /* JumpingMultiple */
			#endif
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif

		/* UseStateMovement :1; */
		1,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		1,  
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},
	/*KJL*********************
	*   WEAPON_SONICCANNON   *
	*********************KJL*/
	/* Modified 2026-11-06 for the AvP port: this row is now the sniper rifle. See weapon_sniper.cpp */
	{
		/* PrimaryAmmoID; */
		AMMO_SNIPER,
		/* SecondaryAmmoID; */
		AMMO_NONE,

		FireSniperRifle, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL, /* WeaponInitFunction */

		/* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536, /* WEAPONSTATE_IDLE */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
			65536*2, /* WEAPONSTATE_RECOIL_PRIMARY: half a second */
			65536, /* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RELOAD_SECONDARY */

			65536*10/7, /* WEAPONSTATE_SWAPPING_IN: 0.7 seconds */
			65536*2, /* WEAPONSTATE_SWAPPING_OUT: half a second */
			65536, /* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

			65536*10/7, /* kSniperState_Bolt: 0.7 seconds */
			65536*10, /* kSniperState_ScopeRising: a tenth of a second */
			65536*10, /* kSniperState_ScopeLowering: a tenth of a second */
			WEAPONSTATE_INSTANTTIMEOUT, /* kSniperState_WaitingForTrigger: Sniper_MayLeaveState says when */
			WEAPONSTATE_INSTANTTIMEOUT, /* kSniperState_ZoomingIn: the same */
			WEAPONSTATE_INSTANTTIMEOUT, /* kSniperState_ZoomingBack: the same */
			WEAPONSTATE_INSTANTTIMEOUT, /* kSniperState_ZoomingOut: the same */
		},
		{
			GenericMarineWeapon_Idle, /* WEAPONSTATE_IDLE */
			NULL, /* WEAPONSTATE_FIRING_PRIMARY */
			Sniper_Recoil, /* WEAPONSTATE_RECOIL_PRIMARY */
			Sniper_Reload, /* WEAPONSTATE_RELOAD_PRIMARY */
			NULL, /* WEAPONSTATE_FIRING_SECONDARY */
			NULL, /* WEAPONSTATE_RECOIL_SECONDARY */
			NULL, /* WEAPONSTATE_RELOAD_SECONDARY */
			Sniper_SwapIn, /* WEAPONSTATE_SWAPPING_IN */
			Sniper_SwapOut, /* WEAPONSTATE_SWAPPING_OUT */
			NULL, /* WEAPONSTATE_JAMMED */
			NULL, /* WEAPONSTATE_WAITING */
			NULL, /* WEAPONSTATE_READYING */
			NULL, /* WEAPONSTATE_UNREADYING */
			Sniper_Bolt, /* kSniperState_Bolt */
			Sniper_ScopeRising, /* kSniperState_ScopeRising */
			Sniper_ScopeLowering, /* kSniperState_ScopeLowering */
		},
		/* ProbabilityOfJamming; */
		0,
		/* FiringRate; */
		1*65536,

		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
		/* GunCrosshairSpeed; integer, how fast the gun moves. */
		160,
		/* SmartTargetRadius in pixels */
		0,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		0,
		/* RecoilMaxRandomZ; */
		0,
		/* RecoilMaxXTilt; */
		0,
		/* RecoilMaxYTilt; */
		0,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_SNIPER,

		/* WeaponShapeName; */
		"Shell",
		/* MuzzleFlashShapeName; */
		"Sntrymuz",
		/* RiffName */
		"MelPyth_MarHUD",
		/* HierarchyName */
		"Sniper",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple */
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED/4, /* MovementMultiple */
			ONE_FIXED/4, /* TurningMultiple */
			ONE_FIXED/4, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple */
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},

		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire :1; */
		0,
		/* PrimaryIsAutomatic :1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,
		/* SecondaryIsRapidFire :1; */
		0,
		/* SecondaryIsAutomatic :1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		1,
		&Sniper_Hooks,
	},
	/*KJL********************
	*   WEAPON_BEAMCANNON   *
	********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_REVOLVER,
		/* SecondaryAmmoID; */
		AMMO_NONE,

		FireRevolver, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction: secondary fire is the scope, which the gun's own hooks deal with */
		Revolver_ModelIsReady, /* WeaponInitFunction */

		/* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
			65536*2, /* WEAPONSTATE_RECOIL_PRIMARY */
			65536, /* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RELOAD_SECONDARY */

			65536, /* WEAPONSTATE_SWAPPING_IN */
			65536*10/7, /* WEAPONSTATE_SWAPPING_OUT */
			65536, /* WEAPONSTATE_JAMMED */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

			65536, /* kRevolverState_ThrowOut */
			65536*5/4, /* kRevolverState_Open */
			65536*20/7, /* kRevolverState_LoadRound */
			65536*10/7, /* kRevolverState_Close */
			65536*8, /* kRevolverState_ScopeStartsUp */
			65536*6, /* kRevolverState_ScopeRises */
			65536*6, /* kRevolverState_ScopeComesDown */
			65536*8, /* kRevolverState_ScopeLastBitDown */
		},
		{
			Revolver_Idle, /* WEAPONSTATE_IDLE */

			NULL, /* WEAPONSTATE_FIRING_PRIMARY */
			Revolver_Recoil, /* WEAPONSTATE_RECOIL_PRIMARY */
			NULL, /* WEAPONSTATE_RELOAD_PRIMARY: the gun goes straight on to its own way of loading */

			NULL, /* WEAPONSTATE_FIRING_SECONDARY */
			NULL, /* WEAPONSTATE_RECOIL_SECONDARY */
			NULL, /* WEAPONSTATE_RELOAD_SECONDARY */

			Revolver_SwapIn, /* WEAPONSTATE_SWAPPING_IN */
			Revolver_SwapOut, /* WEAPONSTATE_SWAPPING_OUT */
			NULL, /* WEAPONSTATE_JAMMED */

			NULL, /* WEAPONSTATE_WAITING */
			NULL, /* WEAPONSTATE_READYING */
			NULL, /* WEAPONSTATE_UNREADYING */

			Revolver_ThrowOut, /* kRevolverState_ThrowOut */
			Revolver_Open, /* kRevolverState_Open */
			Revolver_LoadRound, /* kRevolverState_LoadRound */
			Revolver_Close, /* kRevolverState_Close */
			Revolver_ScopeStartsUp, /* kRevolverState_ScopeStartsUp */
			NULL, /* kRevolverState_ScopeRises */
			NULL, /* kRevolverState_ScopeComesDown */
			Revolver_ScopeLastBitDown, /* kRevolverState_ScopeLastBitDown */
		},

		/* ProbabilityOfJamming; */
		0,
		/* FiringRate; */
		1*65536,

		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
		/* GunCrosshairSpeed; integer, how fast the gun moves. */
		160,
		/* SmartTargetRadius in pixels */
		0,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		0,
		/* RecoilMaxRandomZ; */
		0,
		/* RecoilMaxXTilt; */
		0,
		/* RecoilMaxYTilt; */
		0,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_REVOLVER,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
		"Sntrymuz",
		/* RiffName */
		"MelPyth_MarHUD",
		/* HierarchyName */
		"Taurus",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple */
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			kRevolverFiringSlowdown, /* MovementMultiple */
			kRevolverFiringSlowdown, /* TurningMultiple */
			kRevolverFiringSlowdown, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple */
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},

		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire :1; */
		0,
		/* PrimaryIsAutomatic :1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,

		/* SecondaryIsRapidFire :1; */
		0,
		/* SecondaryIsAutomatic :1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,

		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		1,

		/* Hooks */
		&Revolver_Hooks,
	},
	/*KJL********************
	*   WEAPON_MYSTERYGUN   *
	********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_M79_STANDARD,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		FireM79, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		M79_WhenBroughtUp,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
			65536*4/3, /* WEAPONSTATE_RECOIL_PRIMARY */
			65536*2/3, /* WEAPONSTATE_RELOAD_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RELOAD_SECONDARY */
			65536*4/3, /* WEAPONSTATE_SWAPPING_IN */
			65536*4/3, /* WEAPONSTATE_SWAPPING_OUT */
			65536, /* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */
			65536*2/3, /* kM79State_ChangeKind */
		},
		{
			M79_Idle, /* WEAPONSTATE_IDLE */
			NULL, /* WEAPONSTATE_FIRING_PRIMARY */
			M79_Recoil, /* WEAPONSTATE_RECOIL_PRIMARY */
			M79_Reload, /* WEAPONSTATE_RELOAD_PRIMARY */
			NULL, /* WEAPONSTATE_FIRING_SECONDARY */
			NULL, /* WEAPONSTATE_RECOIL_SECONDARY */
			NULL, /* WEAPONSTATE_RELOAD_SECONDARY */
			M79_SwapIn, /* WEAPONSTATE_SWAPPING_IN */
			M79_SwapOut, /* WEAPONSTATE_SWAPPING_OUT */
			NULL, /* WEAPONSTATE_JAMMED */
			NULL, /* WEAPONSTATE_WAITING */
			NULL, /* WEAPONSTATE_READYING */
			NULL, /* WEAPONSTATE_UNREADYING */
			M79_ChangingKind, /* kM79State_ChangeKind */
		},
		/* ProbabilityOfJamming; */
	    0,
	    /* FiringRate;	*/
	   	1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    // 0, so the crosshair stays in the middle, as the grenade launcher's. WEAPON_MYSTERYGUN was Rebellion's unused copy of the smartgun, and its
	    // 55000 made the M79's crosshair drift onto targets like the smartgun's (changed 2026-11-30 for the AvP
	    // port). The M79 is no smart gun: IsSmartTarget is 0 below
	    /* SmartTargetRadius */
	    0,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		60,
		/* RecoilMaxRandomZ; */
		31,
		/* RecoilMaxXTilt; */
		31,
		/* RecoilMaxYTilt; */
		15,

		/* StrikePosition */
		{0,0,0},
		
		/* Name; */
		TEXTSTRING_INGAME_M79,

		/* WeaponShapeName; */
	    "Shell",
		/* MuzzleFlashShapeName; */
	    NULL,
		/* RiffName */
		"MelPyth_MarHUD",
		/* HierarchyName */
		"M79",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,
		
		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED/4, /* MovementMultiple */
			ONE_FIXED/4, /* TurningMultiple */
			ONE_FIXED/4, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif

		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		1,

		/* Hooks */
		&M79_Hooks,
	},
	

	/*KJL**********************************
	*   PPP	RRR	EEE	DD	 A	TTT	OOO	RRR   *
	*   P P	R R	E	D D	A A	 T	O O	R R   *
	*   PPP	RRR	EEE	D D	AAA	 T	O O	RRR   *
	*   P	RR	E	D D	A A	 T	O O	RR	  *
	*   P	R R	EEE	DD	A A	 T	OOO	R R   *
	**********************************KJL*/

	/*KJL*************************
	*   WEAPON_PRED_WRISTBLADE   *
	*************************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_PRED_WRISTBLADE,
		/* SecondaryAmmoID; */
		AMMO_HEAVY_PRED_WRISTBLADE,
		   
		//MeleeWeapon_90Degree_Front, /* FirePrimaryFunction */
		NULL, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			65536>>2, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			65536>>2,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536*3,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536*3,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			65536*2, 						/* WEAPONSTATE_READYING */
			65536*2, 						/* WEAPONSTATE_UNREADYING */

		},
		{
			WristBlade_Idle,  /* WEAPONSTATE_IDLE	*/
			WristBlade_Strike,  /* WEAPONSTATE_FIRING_PRIMARY */
			WristBlade_Idle,  /* WEAPONSTATE_RECOIL_PRIMARY */
			WristBlade_Idle,  /* WEAPONSTATE_RELOAD_PRIMARY */
			WristBlade_WindUp,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			WristBlade_WindUpStrike,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			WristBlade_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			TemplateHands_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			TemplateHands_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			WristBlade_Idle,  /* WEAPONSTATE_JAMMED */
			WristBlade_Idle,  /* WEAPONSTATE_WAITING */
			WristBlade_Readying,  /* WEAPONSTATE_READYING */
			WristBlade_Unreadying,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    0,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		0, //-1024,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //0,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{300,350,0},

		/* Name; */
		TEXTSTRING_INGAME_WRISTBLADE,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    0,
		/* RiffName */
		"pred_HUD",
		/* HierarchyName */
		"Template",
		/* InitialSequenceType */
		(int)HMSQT_PredatorHUD,
		/* InitialSubSequence */
		(int)PHSS_Come,
		
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		1,  
		/* SecondaryIsRapidFire   :1; */   
		1,  
		/* SecondaryIsAutomatic	:1; */
		1,
		/* SecondaryIsMeleeWeapon :1; */
		1,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		0,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},

	/*KJL*********************
	*   WEAPON_PRED_PISTOL   *
	*********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_PRED_PISTOL,
		/* SecondaryAmmoID; */
		AMMO_PRED_PISTOL,
		   
		//FirePredPistol, /* FirePrimaryFunction */
		PredPistolSecondaryFire, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		//PlayerFirePredPistolFlechettes, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_FIRING_PRIMARY */
			(65536*2), 					/* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_PRIMARY */
										
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY */
			65536,						/* WEAPONSTATE_RELOAD_SECONDARY */

			((65536*5)/6),				/* WEAPONSTATE_SWAPPING_IN	*/ /* Was >>2 */
			((65536*5)/6), 				/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			PredPistol_Idle,  /* WEAPONSTATE_IDLE	*/
			PredPistol_Firing,  /* WEAPONSTATE_FIRING_PRIMARY */
			PredPistol_Idle,  /* WEAPONSTATE_RECOIL_PRIMARY */
			PredPistol_Idle,  /* WEAPONSTATE_RELOAD_PRIMARY */
			PredPistol_Firing,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			PredPistol_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			PredPistol_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			GenericPredatorWeapon_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			GenericPredatorWeapon_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			PredPistol_Idle,  /* WEAPONSTATE_JAMMED */
			PredPistol_Idle,  /* WEAPONSTATE_WAITING */
			PredPistol_Idle,  /* WEAPONSTATE_READYING */
			PredPistol_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    16*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0, //55000,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		0, //31,
		/* RecoilMaxRandomZ; */
		0, //15,
		/* RecoilMaxXTilt; */
		0, //15,
		/* RecoilMaxYTilt; */
		0, //7,

		/* StrikePosition */
		{0,0,0},
		
		/* Name; */
		TEXTSTRING_INGAME_PISTOL,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"pred_HUD",
		/* HierarchyName */
		"pistol",
		/* InitialSequenceType */
		(int)HMSQT_PredatorHUD,
		//-1,
		/* InitialSubSequence */
		(int)PHSS_Stand,
		//-1,

		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		1,  
		/* SecondaryIsAutomatic	:1; */
		1,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		0,
		/* FireInChangeVision */
		0,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		1,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},

	/*KJL********************
	*   WEAPON_PRED_RIFLE   *
	********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_PRED_RIFLE,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		FireSpeargun, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			#if 0
			65536*2,					/* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			#else
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_FIRING_PRIMARY */
			65536*2,					/* WEAPONSTATE_RECOIL_PRIMARY */
			#endif
			65536*4,					/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_IDLE	*/
			#if 0
			GenericPredatorWeapon_Firing,  /* WEAPONSTATE_FIRING_PRIMARY */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_RECOIL_PRIMARY */
			#else
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_FIRING_PRIMARY */
			SpearGun_Recoil,  /* WEAPONSTATE_RECOIL_PRIMARY */
			#endif
			GenericPredatorWeapon_Reload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			GenericPredatorWeapon_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			GenericPredatorWeapon_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_JAMMED */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_WAITING */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_READYING */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    640,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		0, //80,
		/* RecoilMaxRandomZ; */
		0, //31,
		/* RecoilMaxXTilt; */
		0, //31,	//-31?
		/* RecoilMaxYTilt; */
		0, //15,

		/* StrikePosition */
		{0,0,0},
		
		/* Name; */
		TEXTSTRING_INGAME_RIFLE,

		/* WeaponShapeName; */
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"pred_HUD",
		/* HierarchyName */
		"Speargun",
		/* InitialSequenceType */
		(int)HMSQT_PredatorHUD,
		/* InitialSubSequence */
		(int)PHSS_Stand,
		
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		0,
		/* FireInChangeVision */
		0,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},
	/*KJL*****************************
	*   WEAPON_PRED_SHOULDERCANNON   *
	*****************************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_PRED_ENERGY_BOLT,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		//FirePCPlasmaCaster, /* FirePrimaryFunction */
		SecondaryFirePCPlasmaCaster, /* FirePrimaryFunction */
		SecondaryFirePCPlasmaCaster, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	65536*8,					/* WEAPONSTATE_RECOIL_PRIMARY */
			65536*4,					/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			65536*8,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536*3,					/* WEAPONSTATE_SWAPPING_IN	*/
			65536*3,					/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			31208, /* (2.1s) */ /* WEAPONSTATE_READYING */
			40960, /* (1.6s) */ /* WEAPONSTATE_UNREADYING */

		},
		{
			PlasmaCaster_Idle,  /* WEAPONSTATE_IDLE	*/
			//WristConsole_Use,  /* WEAPONSTATE_FIRING_PRIMARY */
			PlasmaCaster_Idle,  /* WEAPONSTATE_FIRING_PRIMARY */
			PlasmaCaster_Recoil,  /* WEAPONSTATE_RECOIL_PRIMARY */
			PlasmaCaster_Idle,  /* WEAPONSTATE_RELOAD_PRIMARY */
			PlasmaCaster_Idle,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			Secondary_PlasmaCaster_Recoil,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			PlasmaCaster_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			TemplateHands_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			TemplateHands_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			PlasmaCaster_Idle,  /* WEAPONSTATE_JAMMED */
			PlasmaCaster_Idle,  /* WEAPONSTATE_WAITING */
			WristConsole_Readying,  /* WEAPONSTATE_READYING */
			WristConsole_Unreadying,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		0,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    0,
	    /* SmartTargetRadius in pixels */
	    65000,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		0, //-1024,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //0,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{300,350,0},
		/* Name; */
		TEXTSTRING_INGAME_SHOULDERCANNON,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    NULL,/* ie. no muzzle flash */
		/* RiffName */
		"pred_HUD",
		/* HierarchyName */
		"Template",
		/* InitialSequenceType */
		(int)HMSQT_PredatorHUD,
		/* InitialSubSequence */
		(int)PHSS_Come,
		
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		1,
		/* PrimaryIsRapidFire   :1; */   
		1, //0
		/* PrimaryIsAutomatic	:1; */
		1, //0
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		1,  
		/* SecondaryIsAutomatic	:1; */
		1,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		1,
		/* FireSecondaryLate */
		1,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},

	/*CDF*******************
	*   WEAPON_PRED_DISC   *
	*******************CDF*/
	{
		/* PrimaryAmmoID; */
		AMMO_PRED_DISC,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		PredatorDisc_Prefiring, /* FirePrimaryFunction */
		NULL, 	/* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			65536*2, 					/* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_PRIMARY */
			65536*2,					/* WEAPONSTATE_RELOAD_PRIMARY */

			65536*2, 					/* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536*8,					/* WEAPONSTATE_SWAPPING_IN	*/
			65536*8,					/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_IDLE	*/
			PredatorDisc_Throwing,  /* WEAPONSTATE_FIRING_PRIMARY */
			PredatorDisc_Recoil,  /* WEAPONSTATE_RECOIL_PRIMARY */
			PredatorDisc_Reload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			GenericPredatorWeapon_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			GenericPredatorWeapon_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_JAMMED */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_WAITING */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_READYING */
			GenericPredatorWeapon_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    0,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    20000,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		0, //-1024,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //0,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{300,350,0},

		/* Name; */
		TEXTSTRING_INGAME_DISC,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    0,
		/* RiffName */
		"pred_HUD",
		/* HierarchyName */
		"disk",
		/* InitialSequenceType */
		(int)HMSQT_PredatorHUD,
		/* InitialSubSequence */
		(int)PHSS_Stand,
		
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		1,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		0,
		/* FireInChangeVision */
		0,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	/*KJL*****************************
	*   WEAPON_PRED_MEDICOMP		 *
	*****************************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_NONE,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		FireSpikeyThing, /* FirePrimaryFunction */
		FireExtinguisher, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			65536>>2, /* WEAPONSTATE_FIRING_PRIMARY */
			//65536*2, 					/* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_PRIMARY */

			65536>>2, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536*3,					/* WEAPONSTATE_SWAPPING_IN	*/
			65536*3,					/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			31208, /* (2.1s) */ /* WEAPONSTATE_READYING */
			40960, /* (1.6s) */ /* WEAPONSTATE_UNREADYING */

		},
		{
			WristConsole_Idle,  /* WEAPONSTATE_IDLE	*/
			SpikeyThing_Use,  /* WEAPONSTATE_FIRING_PRIMARY */
			WristConsole_Idle,  /* WEAPONSTATE_RECOIL_PRIMARY */
			WristConsole_Idle,  /* WEAPONSTATE_RELOAD_PRIMARY */
			Extinguisher_Use,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			WristConsole_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			WristConsole_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			TemplateHands_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			TemplateHands_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			WristConsole_Idle,  /* WEAPONSTATE_JAMMED */
			WristConsole_Idle,  /* WEAPONSTATE_WAITING */
			WristConsole_Readying,  /* WEAPONSTATE_READYING */
			WristConsole_Unreadying,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		0,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    0,
	    /* SmartTargetRadius in pixels */
	    65000,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		0, //-1024,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //0,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{300,350,0},
		/* Name; */
		TEXTSTRING_INGAME_MEDICOMP,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    NULL,/* ie. no muzzle flash */
		/* RiffName */
		"pred_HUD",
		/* HierarchyName */
		"Template",
		/* InitialSequenceType */
		(int)HMSQT_PredatorHUD,
		/* InitialSubSequence */
		(int)PHSS_Come,
		
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		0,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		1,
		/* FireSecondaryLate */
		1,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	/*KJL*****************************
	*   WEAPON_PRED_STAFF			 *
	*****************************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_PRED_STAFF,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		NULL, /* FirePrimaryFunction */
		PredStaff_StartThrow, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536, /* WEAPONSTATE_IDLE */
			65536*2/3, /* WEAPONSTATE_FIRING_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RELOAD_PRIMARY */
			65536/2, /* WEAPONSTATE_FIRING_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RELOAD_SECONDARY */
			65536, /* WEAPONSTATE_SWAPPING_IN */
			65536*5/6, /* WEAPONSTATE_SWAPPING_OUT */
			65536, /* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */
		},
		{
			PredStaff_Idle, /* WEAPONSTATE_IDLE */
			PredStaff_Swing, /* WEAPONSTATE_FIRING_PRIMARY */
			PredStaff_Idle, /* WEAPONSTATE_RECOIL_PRIMARY */
			PredStaff_Idle, /* WEAPONSTATE_RELOAD_PRIMARY */
			PredStaff_Throw, /* WEAPONSTATE_FIRING_SECONDARY */
			PredStaff_Idle, /* WEAPONSTATE_RECOIL_SECONDARY */
			PredStaff_Idle, /* WEAPONSTATE_RELOAD_SECONDARY */
			PredStaff_SwapIn, /* WEAPONSTATE_SWAPPING_IN */
			PredStaff_SwapOut, /* WEAPONSTATE_SWAPPING_OUT */
			PredStaff_Idle, /* WEAPONSTATE_JAMMED */
			PredStaff_Idle, /* WEAPONSTATE_WAITING */
			PredStaff_Idle, /* WEAPONSTATE_READYING */
			PredStaff_Idle, /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    0,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		0, //-1024,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //0,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{300,350,0},

		/* Name; */
		TEXTSTRING_INGAME_STAFF,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    0,
		/* RiffName */
		"Staff_Hud",
		/* HierarchyName */
		"Staff",
		/* InitialSequenceType */
		(int)HMSQT_PredatorHUD,
		/* InitialSubSequence */
		(int)PHSS_Come,
		
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		1,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		1,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		0,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},

	/*KJL********************
	*   WEAPON_ALIEN_CLAW   *
	********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_ALIEN_CLAW,
		/* SecondaryAmmoID; */
		AMMO_ALIEN_TAIL,
		   
		//MeleeWeapon_180Degree_Front, /* FirePrimaryFunction */
		NULL, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			0,/* WEAPONSTATE_IDLE	*/
			
			//65536*4, /* WEAPONSTATE_FIRING_PRIMARY */
			65536*6, /* WEAPONSTATE_FIRING_PRIMARY */
		   	//65536*2, /* WEAPONSTATE_RECOIL_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			65536*2,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_SWAPPING_IN	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_SWAPPING_OUT	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			AlienClaw_Idle,  /* WEAPONSTATE_IDLE	*/
			AlienClaw_Strike,  /* WEAPONSTATE_FIRING_PRIMARY */
			AlienClaw_Recoil,  /* WEAPONSTATE_RECOIL_PRIMARY */
			AlienClaw_Idle,  /* WEAPONSTATE_RELOAD_PRIMARY */
			AlienTail_Poise,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			AlienTail_Strike,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			AlienClaw_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			AlienClaw_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			AlienClaw_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			AlienClaw_Idle,  /* WEAPONSTATE_JAMMED */
			AlienClaw_Idle,  /* WEAPONSTATE_WAITING */
			AlienClaw_Idle,  /* WEAPONSTATE_READYING */
			AlienClaw_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    0,
	    /* FiringRate;	*/
	    1*65536,
	    
		///* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		//4,
	    ///* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    //160,
	    ///* SmartTargetRadius in pixels */
	    //0,
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		0,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    1500,
	    /* SmartTargetRadius in pixels */
	    55000,
		/* RestPosition; */
		{0,0,0},
		   
		/* RecoilMaxZ; */
		0, //-1024,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //0,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{600,-100,400},

		/* Name; */
		TEXTSTRING_INGAME_CLAW,

		/* WeaponShapeName; */
	    "Shell",
		/* MuzzleFlashShapeName; */
	    NULL,
		/* RiffName */
		"alien_HUD",
		/* HierarchyName */
		"claws",
		/* InitialSequenceType */
		(int)HMSQT_AlienHUD,
		/* InitialSubSequence */
		(int)AHSS_LeftSwipeDown,
		
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		1,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		1,  
		/* SecondaryIsRapidFire   :1; */   
		1,  
		/* SecondaryIsAutomatic	:1; */
		1,
		/* SecondaryIsMeleeWeapon :1; */
		1,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	/*KJL********************
	*   WEAPON_ALIEN_GRAB   *
	********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_ALIEN_TAIL,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		//MeleeWeapon_90Degree_Front, /* FirePrimaryFunction */
		NULL, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			0,/* WEAPONSTATE_IDLE	*/
			
			65536*6, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			65536*2,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_SWAPPING_IN	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_SWAPPING_OUT	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			AlienGrab_Idle,  /* WEAPONSTATE_IDLE	*/
			AlienGrab_Strike,  /* WEAPONSTATE_FIRING_PRIMARY */
			AlienGrab_Idle,  /* WEAPONSTATE_RECOIL_PRIMARY */
			AlienGrab_Idle,  /* WEAPONSTATE_RELOAD_PRIMARY */
			AlienGrab_Idle,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			AlienGrab_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			AlienGrab_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			AlienGrab_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			AlienGrab_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			AlienGrab_Idle,  /* WEAPONSTATE_JAMMED */
			AlienGrab_Idle,  /* WEAPONSTATE_WAITING */
			AlienGrab_Idle,  /* WEAPONSTATE_READYING */
			AlienGrab_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    0,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		0, //0,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //0,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{300,0,500},

		/* Name; */
		TEXTSTRING_INGAME_TAIL,

		/* WeaponShapeName; */
	    "claw",
		/* MuzzleFlashShapeName; */
	    NULL,
		/* RiffName */
		"alien_HUD",
		/* HierarchyName */
		"eat",
		/* InitialSequenceType */
		(int)HMSQT_AlienHUD,
		/* InitialSubSequence */
		(int)AHSS_Eat,
		
		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		1,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		1,  
		/* SecondaryIsRapidFire   :1; */   
		1,  
		/* SecondaryIsAutomatic	:1; */
		1,
		/* SecondaryIsMeleeWeapon :1; */
		1,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	/*KJ*********************
	*   WEAPON_ALIEN_SPIT   *
	********************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_ALIEN_SPIT,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		NULL, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			0,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	65536*6, 					/* WEAPONSTATE_RECOIL_PRIMARY */
			65536*2/3,						/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			NULL,  /* WEAPONSTATE_IDLE	*/
			NULL,  /* WEAPONSTATE_FIRING_PRIMARY */
			NULL,  /* WEAPONSTATE_RECOIL_PRIMARY */
			NULL,  /* WEAPONSTATE_RELOAD_PRIMARY */
			NULL,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			NULL,  /* WEAPONSTATE_SWAPPING_IN	*/
			NULL,  /* WEAPONSTATE_SWAPPING_OUT	*/
			NULL,  /* WEAPONSTATE_JAMMED */
			NULL,  /* WEAPONSTATE_WAITING */
			NULL,  /* WEAPONSTATE_READYING */
			NULL,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    55000,
		/* RestPosition; */
		{0,0,0},
		
		/* RecoilMaxZ; */
		0, //200,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //24,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_BLANK,

		/* WeaponShapeName; */
	    NULL,
		/* MuzzleFlashShapeName; */
	    NULL,
		/* RiffName */
		NULL,
		/* HierarchyName */
		NULL,
		/* InitialSequenceType */
		-1,
		/* InitialSubSequence */
		-1,

		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		1,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	/*CDF*************************
	*   WEAPON_CUDGEL            *
	*************************CDF*/
	{
		/* PrimaryAmmoID; */
		AMMO_CUDGEL,
		/* SecondaryAmmoID; */
		AMMO_CUDGEL,
		   
		//MeleeWeapon_90Degree_Front, /* FirePrimaryFunction */
		NULL, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			65536>>2, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_PRIMARY */

			65536>>2, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536*3,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536*3,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			65536*2, 						/* WEAPONSTATE_READYING */
			65536*2, 						/* WEAPONSTATE_UNREADYING */

		},
		{
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_IDLE	*/
			Cudgel_Strike, /* WEAPONSTATE_FIRING_PRIMARY */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RECOIL_PRIMARY */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RELOAD_PRIMARY */
			Cudgel_Strike, /* WEAPONSTATE_FIRING_SECONDARY */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			GenericMarineWeapon_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			GenericMarineWeapon_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_JAMMED */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_WAITING */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_READYING */
			GenericMarineWeapon_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    0,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{0,0,0},

		/* RecoilMaxZ; */
		0, //-1024,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //0,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{0,0,0}, //{300,350,0}, ???

		/* Name; */
		TEXTSTRING_INGAME_PULSERIFLE,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    0,
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Cudgel",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,
		
		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif		
		
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		1,
		/* PrimaryIsMeleeWeapon :1; */
		1,  
		/* SecondaryIsRapidFire   :1; */   
		1,  
		/* SecondaryIsAutomatic	:1; */
		1,
		/* SecondaryIsMeleeWeapon :1; */
		1,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		0,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	/*KJL**************
	*  MARINE PISTOL  *
	**************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_MARINE_PISTOL_PC,
		/* SecondaryAmmoID; */
		AMMO_MARINE_PISTOL_PC,

		FireNonAutomaticWeapon, /* FirePrimaryFunction */
		FireNonAutomaticWeapon, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */
		   
	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_FIRING_PRIMARY */
			(65536*5),					/* WEAPONSTATE_RECOIL_PRIMARY */
			((65536*2)/3),						/* WEAPONSTATE_RELOAD_PRIMARY */
										
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY */
		   	(65536*5),					/* WEAPONSTATE_RECOIL_SECONDARY */
			65536,						/* WEAPONSTATE_RELOAD_SECONDARY */

			(65536),					/* WEAPONSTATE_SWAPPING_IN	*/ /* Was >>2 */
			(65536), 					/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			MarinePistol_Fidget,  /* WEAPONSTATE_IDLE	*/
			MarinePistol_Firing,  /* WEAPONSTATE_FIRING_PRIMARY */
			NULL,  /* WEAPONSTATE_RECOIL_PRIMARY */
			MarinePistol_Reload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			MarinePistol_Firing,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			MarinePistol_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			MarinePistol_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT */
			NULL,  /* WEAPONSTATE_JAMMED */
			NULL,  /* WEAPONSTATE_WAITING */
			NULL,  /* WEAPONSTATE_READYING */
			NULL,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    //1000*65536/60,
		12*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius */
	    0,
		/* RestPosition; */
		//{300,400,800},
		{0,0,0},
		
		/* RecoilMaxZ; */
		90, //0, //60,
		/* RecoilMaxRandomZ; */
		60, //0, //31,
		/* RecoilMaxXTilt; */
		30, //0, //31,
		/* RecoilMaxYTilt; */
		30, //0, //15,

		/* StrikePosition */
		{0,0,0},
		
		/* Name; */
		TEXTSTRING_INGAME_MARINE_PISTOL,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Pistol",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif		
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		1,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},
	/*CDF**************************
	*   WEAPON_FRISBEE_LAUNCHER   *
	**************************CDF*/
	{
		/* PrimaryAmmoID; */
		AMMO_FRISBEE,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		PredatorDisc_Prefiring, /* FirePrimaryFunction.  It's empty. */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			//WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
			//((65536*1000)/1625), /* WEAPONSTATE_FIRING_PRIMARY */
			((65536*2000)/1625), /* WEAPONSTATE_FIRING_PRIMARY */
		   	(65000), 						/* WEAPONSTATE_RECOIL_PRIMARY */
			65536*2/3,					/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			SADAR_Fidget,  /* WEAPONSTATE_IDLE	*/
			Frisbee_Firing,  /* WEAPONSTATE_FIRING_PRIMARY */
			Frisbee_Recoil,  /* WEAPONSTATE_RECOIL_PRIMARY */
			SADAR_Reload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			SADAR_Idle,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			SADAR_Idle,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			SADAR_Idle,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			SADAR_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			SADAR_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT	*/
			SADAR_Idle,  /* WEAPONSTATE_JAMMED */
			SADAR_Idle,  /* WEAPONSTATE_WAITING */
			SADAR_Idle,  /* WEAPONSTATE_READYING */
			SADAR_Idle,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    0,
		/* RestPosition; */
		{200,0,0},
		
		/* RecoilMaxZ; */
		0, //200,
		/* RecoilMaxRandomZ; */
		0, //0,
		/* RecoilMaxXTilt; */
		0, //24,
		/* RecoilMaxYTilt; */
		0, //0,

		/* StrikePosition */
		{0,0,0},

		/* Name; */
		TEXTSTRING_INGAME_SKEETER,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"SD",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			0, /* MovementMultiple	*/
			0, /* TurningMultiple */
			0, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif
		
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},
	/*KJL************
	*  TWO PISTOLS  *
	************KJL*/
	{
		/* PrimaryAmmoID; */
		AMMO_MARINE_PISTOL_PC,
		/* SecondaryAmmoID; */
		AMMO_MARINE_PISTOL_PC,

		FireMarineTwoPistolsPrimary, /* FirePrimaryFunction */
		FireMarineTwoPistolsSecondary, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */
		   
	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			65536,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_FIRING_PRIMARY */
			//(65536*5),					/* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			((65536)/3),						/* WEAPONSTATE_RELOAD_PRIMARY */
										
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_RECOIL_SECONDARY */
		   	//(65536*5),					/* WEAPONSTATE_RECOIL_SECONDARY */
			65536,						/* WEAPONSTATE_RELOAD_SECONDARY */

			(65536),					/* WEAPONSTATE_SWAPPING_IN	*/ /* Was >>2 */
			(65536), 					/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			MarineTwoPistols_Fidget,  /* WEAPONSTATE_IDLE	*/
			MarineTwoPistols_Firing,  /* WEAPONSTATE_FIRING_PRIMARY */
			NULL,  /* WEAPONSTATE_RECOIL_PRIMARY */
			MarineTwoPistols_Reload,  /* WEAPONSTATE_RELOAD_PRIMARY */
			MarineTwoPistols_SecondaryFiring,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			MarineTwoPistols_SwapIn,  /* WEAPONSTATE_SWAPPING_IN	*/
			MarineTwoPistols_SwapOut,  /* WEAPONSTATE_SWAPPING_OUT */
			NULL,  /* WEAPONSTATE_JAMMED */
			NULL,  /* WEAPONSTATE_WAITING */
			NULL,  /* WEAPONSTATE_READYING */
			NULL,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    //1000*65536/60,
		12*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius */
	    0,
		/* RestPosition; */
		//{300,400,800},
		{0,0,0},
		
		/* RecoilMaxZ; */
		90, //0, //60,
		/* RecoilMaxRandomZ; */
		60, //0, //31,
		/* RecoilMaxXTilt; */
		30, //0, //31,
		/* RecoilMaxYTilt; */
		30, //0, //15,

		/* StrikePosition */
		{0,0,0},
		
		/* Name; */
		TEXTSTRING_INGAME_TWOPISTOLS,

		/* WeaponShapeName; */
		/* dummy shape*/
		"Shell",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		"MarineWeapons",
		/* HierarchyName */
		"Two pistol",
		/* InitialSequenceType */
		(int)HMSQT_MarineHUD,
		/* InitialSubSequence */
		(int)MHSS_Stationary,

		#if USE_ENCUMBERANCE
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#else
		{ /* Encum_Idle */
			7*ONE_FIXED/8, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			7*ONE_FIXED/8, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			2*ONE_FIXED/3, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED/2, /* MovementMultiple	*/
			7*ONE_FIXED/8, /* TurningMultiple */
			2*ONE_FIXED/3, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		#endif		
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,  
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		1,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		1,
		/* SecondaryMuzzleFlash */
		1,
		/* LogAccuracy */
		1,
		/* LogShots */
		1,
	},

	#if 0
	/*KJL***********
	* 	TEMPLATE   *
	***********KJL*/
	{
		/* PrimaryAmmoID; */
		/* SecondaryAmmoID; */
		AMMO_NONE,
		/* SecondaryAmmoID; */
		AMMO_NONE,
		   
		NULL, /* FirePrimaryFunction */
		NULL, /* FireSecondaryFunction */
		NULL,	/* WeaponInitFunction */

	    /* TimeOutRateForState[MAX_NO_OF_WEAPON_STATES]; in 16.16 */
		{
			0,/* WEAPONSTATE_IDLE	*/
			
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_PRIMARY */
		   	WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_PRIMARY */
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_PRIMARY */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_FIRING_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RECOIL_SECONDARY	*/
			WEAPONSTATE_INSTANTTIMEOUT,	/* WEAPONSTATE_RELOAD_SECONDARY	*/
										
			65536,						/* WEAPONSTATE_SWAPPING_IN	*/
			65536,						/* WEAPONSTATE_SWAPPING_OUT	*/
			65536,						/* WEAPONSTATE_JAMMED */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_WAITING */

			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_READYING */
			WEAPONSTATE_INSTANTTIMEOUT, /* WEAPONSTATE_UNREADYING */

		},
		{
			NULL,  /* WEAPONSTATE_IDLE	*/
			NULL,  /* WEAPONSTATE_FIRING_PRIMARY */
			NULL,  /* WEAPONSTATE_RECOIL_PRIMARY */
			NULL,  /* WEAPONSTATE_RELOAD_PRIMARY */
			NULL,  /* WEAPONSTATE_FIRING_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RECOIL_SECONDARY	*/
			NULL,  /* WEAPONSTATE_RELOAD_SECONDARY	*/
			NULL,  /* WEAPONSTATE_SWAPPING_IN	*/
			NULL,  /* WEAPONSTATE_SWAPPING_OUT	*/
			NULL,  /* WEAPONSTATE_JAMMED */
			NULL,  /* WEAPONSTATE_WAITING */
			NULL,  /* WEAPONSTATE_READYING */
			NULL,  /* WEAPONSTATE_UNREADYING */
		},
		/* ProbabilityOfJamming; */
	    32,
	    /* FiringRate;	*/
	    1*65536,
	    
		/* SmartTargetSpeed; signed int, how fast the crosshair moves. */
		4,
	    /* GunCrosshairSpeed;  integer, how fast the gun moves. */
	    160,
	    /* SmartTargetRadius in pixels */
	    50,
		/* RestPosition; */
		{300,400,800},
		
		/* RecoilMaxZ; */
		60,
		/* RecoilMaxRandomZ; */
		31,
		/* RecoilMaxXTilt; */
		31,
		/* RecoilMaxYTilt; */
		15,

		/* Name; */
		TEXTSTRING_INGAME_BLANK,

		/* WeaponShapeName; */
	    "Plasma",
		/* MuzzleFlashShapeName; */
	    "Sntrymuz",
		/* RiffName */
		NULL,
		/* HierarchyName */
		NULL,
		/* InitialSequenceType */
		-1,
		/* InitialSubSequence */
		-1,

		{ /* Encum_Idle */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FirePrime */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		{ /* Encum_FireSec */
			ONE_FIXED, /* MovementMultiple	*/
			ONE_FIXED, /* TurningMultiple */
			ONE_FIXED, /* JumpingMultiple */
			1, /* CanCrouch */
			1, /* CanRun */
		},
		/* UseStateMovement :1; */
		0,
		/* IsSmartTarget :1; */
		0,
		/* PrimaryIsRapidFire   :1; */   
		0,  
		/* PrimaryIsAutomatic	:1; */
		0,
		/* PrimaryIsMeleeWeapon :1; */
		0,
		/* SecondaryIsRapidFire   :1; */   
		0,  
		/* SecondaryIsAutomatic	:1; */
		0,
		/* SecondaryIsMeleeWeapon :1; */
		0,  
		/* HasShapeAnimation */
		0,
		/* HasTextureAnimation */
		0,
		/* FireWhenCloaked */
		1,
		/* FireInChangeVision */
		1,
		/* FirePrimaryLate */
		0,
		/* FireSecondaryLate */
		0,
		/* PrimaryMuzzleFlash */
		0,
		/* SecondaryMuzzleFlash */
		0,
		/* LogAccuracy */
		0,
		/* LogShots */
		0,
	},
	#endif
};

// The table of every kind of ammunition, in the order of the ammunition ids.
TEMPLATE_AMMO_DATA		TemplateAmmo[MAX_NO_OF_AMMO_TEMPLATES] =
{
	/* AMMO_10MM_CULW */
	{
		99*65536,		/* AmmoPerMagazine */
		{
			{
				2,0,8,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_10MM_CULW,
			},
			{
				2,0,8,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_10MM_CULW,
			},
			{
				2,0,8,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_10MM_CULW,
			},
			{
				2,0,8,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_10MM_CULW,
			},
		},				
		0,				/* MaxRange */
		TEXTSTRING_AMMO_SHORTNAME_10MM_CULW, /* ShortName */
		0,				/* CreatesProjectile */
		0,
	},
	/* AMMO_SHOTGUN */
	{
		20*65536,
		{
			{
				20,10,0,0,0,0,	/* Impact point damage */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SHOTGUN,
			},
			{
				20,10,0,0,0,0,	/* Impact point damage */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SHOTGUN,
			},
			{
				20,10,0,0,0,0,	/* Impact point damage */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SHOTGUN,
			},
			{
				20,10,0,0,0,0,	/* Impact point damage */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SHOTGUN,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_SHOTGUN, /* ShortName */
		0,
		0,
	},
	/* AMMO_SMARTGUN */
	{
		500*65536,
		{
			//6,0,6,0,0,0,
			{
				8,0,2,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SMARTGUN,
			},
			{
				8,0,2,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SMARTGUN,
			},
			{
				8,0,2,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SMARTGUN,
			},
			{
				8,0,2,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SMARTGUN,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_SMARTGUN, /* ShortName */
		0,
		0,
	},
	/* AMMO_FLAMETHROWER */
	{
		100*65536,
		{
			{
				0,0,0,25,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FLAMETHROWER,
			},
			{
				0,0,0,25,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FLAMETHROWER,
			},
			{
				0,0,0,25,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FLAMETHROWER,
			},
			{
				0,0,0,25,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FLAMETHROWER,
			},
		},
		500,
		TEXTSTRING_AMMO_SHORTNAME_FLAMETHROWER, /* ShortName */
		1,
		0,
	},
	/* AMMO_PLASMA */
	{
		10*65536,		 /* AmmoPerMagazine */
		{
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMA,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMA,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMA,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMA,
			},
		},  /* MaxDamage */
		5000,			 /* MaxRange */
		TEXTSTRING_BLANK, /* ShortName */
		1,				 /* CreatesProjectile */
		0,
	},
	/* AMMO_SADAR_TOW */
	{
		1*65536,
		{
			{
				0,0,500,0,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SADAR_TOW,
			},
			{
				0,0,500,0,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SADAR_TOW,
			},
			{
				0,0,500,0,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SADAR_TOW,
			},
			{
				0,0,500,0,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SADAR_TOW,
			},
		},
		14000, //Was 7500,
		TEXTSTRING_AMMO_SHORTNAME_SADAR_TOW, /* ShortName */
		1,
		0
	},
	/* AMMO_GRENADE */ 
	{
		6*65536,
		{
			{
				110,0,1,5,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_GRENADE,
			},
			{
				110,0,1,5,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_GRENADE,
			},
			{
				110,0,1,5,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_GRENADE,
			},
			{
				110,0,1,5,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_GRENADE,
			},
		},
		10000,
		TEXTSTRING_AMMO_SHORTNAME_GRENADE, /* ShortName */
		1,
		1
	},
	/* AMMO_MINIGUN */
	{
		800*65536,
		{
			//11,0,1,0,0,0,
			{
				20,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MINIGUN,
			},
			{
				20,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MINIGUN,
			},
			{
				20,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MINIGUN,
			},
			{
				20,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MINIGUN,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_MINIGUN, /* ShortName */
		0,
		0
	},
	/* AMMO_PULSE_GRENADE */
	{
		5*65536,
		{
			{
				50,0,1,0,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PULSE_GRENADE,
			},
			{
				50,0,1,0,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PULSE_GRENADE,
			},
			{
				50,0,1,0,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PULSE_GRENADE,
			},
			{
				50,0,1,0,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PULSE_GRENADE,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_PULSE_GRENADE, /* ShortName */
		1,
		1
	},
	/* AMMO_FLARE_GRENADE */
	{
		6*65536,
		{
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FLARE_GRENADE,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FLARE_GRENADE,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FLARE_GRENADE,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FLARE_GRENADE,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_FLARE_GRENADE, /* ShortName */
		1,
		0
	},
	/* AMMO_FRAGMENTATION_GRENADE */
	{
		6*65536,
		{	
			{
				40,10,1,10,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRAGMENTATION_GRENADE,
			},
			{
				40,10,1,10,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRAGMENTATION_GRENADE,
			},
			{
				40,10,1,10,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRAGMENTATION_GRENADE,
			},
			{
				40,10,1,10,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRAGMENTATION_GRENADE,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_FRAGMENTATION_GRENADE, /* ShortName */
		1,
		1
	},
	/* AMMO_PROXIMITY_GRENADE */
	{
		6*65536,
		{
			{
				40,0,1,5,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PROXIMITY_GRENADE,
			},
			{
				40,0,1,5,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PROXIMITY_GRENADE,
			},
			{
				40,0,1,5,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PROXIMITY_GRENADE,
			},
			{
				40,0,1,5,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PROXIMITY_GRENADE,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_PROXIMITY_GRENADE, /* ShortName */
		1,
		1
	},
	/* AMMO_PARTICLE_BEAM */
	{
		100*65536,
		{
			{
				0,0,0,0,15,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PARTICLE_BEAM,
			},
			{
				0,0,0,0,15,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PARTICLE_BEAM,
			},
			{
				0,0,0,0,15,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PARTICLE_BEAM,
			},
			{
				0,0,0,0,15,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PARTICLE_BEAM,
			},
		},
		0,
		TEXTSTRING_BLANK, /* ShortName */
		0,
		0
	},
	/* AMMO_SONIC_PULSE */
	{
		100*65536,	 /* AmmoPerMagazine */
		{
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SONIC_PULSE,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SONIC_PULSE,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SONIC_PULSE,
			},
			{
				0,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SONIC_PULSE,
			},
		},			 /* MaxDamage */
		0,			 /* MaxRange */
		TEXTSTRING_BLANK, /* ShortName */
		1,			 /* CreatesProjectile */
		0
	},
	
	/* PREDATOR */

	/* AMMO_PRED_WRISTBLADE */
	{
		0,
		{
			{
				0,10,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_WRISTBLADE,
			},
			{
				0,10,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_WRISTBLADE,
			},
			{
				0,10,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_WRISTBLADE,
			},
			{
				0,10,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_WRISTBLADE,
			},
		},
		2500,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	#if 0
	/* AMMO_PRED_PISTOL */
	{
		100*65536,		/* AmmoPerMagazine */
		{
			{
				20,0,0,5,2,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_PISTOL,
			},
			{
				20,0,0,5,2,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_PISTOL,
			},
			{
				20,0,0,5,2,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_PISTOL,
			},
			{
				20,0,0,5,2,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_PISTOL,
			},
		},				/* MaxDamage */
		5000,			/* MaxRange */
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,				/* CreatesProjectile */
		0				
	},
	#else
	/* AMMO_PRED_PISTOL */
	{
		100*65536,		/* AmmoPerMagazine */
		{
			{
				0,0,0,0,20,0,
				3,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_PISTOL,
			},
			{
				0,0,0,0,20,0,
				3,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_PISTOL,
			},
			{
				0,0,0,0,20,0,
				3,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_PISTOL,
			},
			{
				0,0,0,0,20,0,
				3,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_PISTOL,
			},
		},				/* MaxDamage */
		5000,			/* MaxRange */
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,				/* CreatesProjectile */
		0				/* ExplosionIsFlat */
	},
	#endif
	/* AMMO_PRED_RIFLE */
	{
		20*65536,		/* AmmoPerMagazine */
		{
			{
				//0,0,40,0,10,0,  //That's just wuss!
				0,0,200,0,20,0,
				0,	/* ExplosivePower */
				2,	/* Slicing */
				1,	/* ProduceBlood */
				1,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_PRED_RIFLE,
			},
			{
				0,0,200,0,20,0,
				0,	/* ExplosivePower */
				2,	/* Slicing */
				1,	/* ProduceBlood */
				1,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_PRED_RIFLE,
			},
			{
				0,0,200,0,20,0,
				0,	/* ExplosivePower */
				2,	/* Slicing */
				1,	/* ProduceBlood */
				1,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_PRED_RIFLE,
			},
			{
				0,0,200,0,20,0,
				0,	/* ExplosivePower */
				2,	/* Slicing */
				1,	/* ProduceBlood */
				1,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_PRED_RIFLE,
			},
		},				/* MaxDamage */
		0,				/* MaxRange */
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,				/* CreatesProjectile */
		0
	},
	/* AMMO_PRED_ENERGY_BOLT */
	{
		99*65536,
		{
			{
				50,0,300,50,100,0,
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_ENERGY_BOLT,
			},
			{
				50,0,300,50,100,0,
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_ENERGY_BOLT,
			},
			{
				50,0,300,50,100,0,
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_ENERGY_BOLT,
			},
			{
				50,0,300,50,100,0,
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_ENERGY_BOLT,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},
	/* AMMO_PRED_DISC */
	{
		1*65536,
		{
			{
				0,300,0,0,0,0,
				0,	/* ExplosivePower */
				3,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_DISC,
			},
			{
				0,300,0,0,0,0,
				0,	/* ExplosivePower */
				3,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_DISC,
			},
			{
				0,300,0,0,0,0,
				0,	/* ExplosivePower */
				3,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_DISC,
			},
			{
				0,300,0,0,0,0,
				0,	/* ExplosivePower */
				3,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_DISC,
			},
		},
		1000,
		TEXTSTRING_INGAME_DISC,
//		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		1
	},


	/* ALIEN */

	/* AMMO_ALIEN_CLAW */
	{
		0,
		{
			{
				0,21,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_CLAW,
			},
			{
				0,21,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_CLAW,
			},
			{
				0,21,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_CLAW,
			},
			{
				0,21,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_CLAW,
			},
		},
		4000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_ALIEN_TAIL */
	{
		0,
		{
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_TAIL,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_TAIL,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_TAIL,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_TAIL,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_ALIEN_SPIT */
	{
		10,
		{
			{
				0,30,0,0,0,20,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_SPIT,
			},
			{
				0,30,0,0,0,20,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_SPIT,
			},
			{
				0,30,0,0,0,20,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_SPIT,
			},
			{
				0,30,0,0,0,20,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_SPIT,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},

	/* MISC AND OUT OF SEQUENCE THINGS */

	/* AMMO_AUTOGUN */
	{
		0,
		{
			{
				2,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_AUTOGUN,
			},
			{
				2,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_AUTOGUN,
			},
			{
				2,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_AUTOGUN,
			},
			{
				2,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_AUTOGUN,
			},
		},
		0,
		TEXTSTRING_BLANK, /* ShortName */
		0,
		0
	},
	/* AMMO_XENOBORG */
	{
		0,
		{
			{
				0,10,0,0,10,0, // A bit wuss. Placeholder.
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_XENOBORG,
			},
			{
				0,10,0,0,10,0, // A bit wuss. Placeholder.
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_XENOBORG,
			},
			{
				0,10,0,0,10,0, // A bit wuss. Placeholder.
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_XENOBORG,
			},
			{
				0,10,0,0,10,0, // A bit wuss. Placeholder.
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_XENOBORG,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_FACEHUGGER */
	{
		0,
		{
			{
				0,40,0,0,0,20,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FACEHUGGER,
			},
			{
				0,40,0,0,0,20,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FACEHUGGER,
			},
			{
				0,40,0,0,0,20,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FACEHUGGER,
			},
			{
				0,40,0,0,0,20,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FACEHUGGER,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_OBSTACLE_CLEAR */
	{
		0,
		{
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_OBSTACLE_CLEAR,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_OBSTACLE_CLEAR,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_OBSTACLE_CLEAR,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_OBSTACLE_CLEAR,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_ALIEN_FRAG */
	{
		0,
		{
			{
				0,0,0,0,0,10, // Change me!
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_FRAG,
			},
			{
				0,0,0,0,0,10, // Change me!
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_FRAG,
			},
			{
				0,0,0,0,0,10, // Change me!
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_FRAG,
			},
			{
				0,0,0,0,0,10, // Change me!
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_FRAG,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_ALIEN_DEATH */
	{
		0,
		{
			{
				0,0,0,0,0,10,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_DEATH,
			},
			{
				0,0,0,0,0,10,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_DEATH,
			},
			{
				0,0,0,0,0,10,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_DEATH,
			},
			{
				0,0,0,0,0,10,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_DEATH,
			},
		},
		3000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_SHOTGUN_BLAST */
	{
		20*65536,
		{
			{
				10,0,0,5,0,0,	/* Blast damage */
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SHOTGUN_BLAST,
			},
			{
				10,0,0,5,0,0,	/* Blast damage */
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SHOTGUN_BLAST,
			},
			{
				10,0,0,5,0,0,	/* Blast damage */
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SHOTGUN_BLAST,
			},
			{
				10,0,0,5,0,0,	/* Blast damage */
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SHOTGUN_BLAST,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_SADAR_BLAST */
	{
		1*65536,
		{
			{
				60,0,0,10,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SADAR_BLAST,
			},
			{
				60,0,0,10,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SADAR_BLAST,
			},
			{
				60,0,0,10,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SADAR_BLAST,
			},
			{
				60,0,0,10,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_SADAR_BLAST,
			},
		},
		10000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},
	/* AMMO_ALIEN_BITE_KILLSECTION */
	{
		1*65536,
		{
			/*Make the damage 501 instead of 500 , so it can be identified as different from all other damage types*/
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_BITE_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_BITE_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_BITE_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_BITE_KILLSECTION,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},

	/* AMMO_PRED_DISC_PM */
	{
		1*65536,
		{
			{
				100,0,0,20,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_DISC_PM,
			},
			{
				100,0,0,20,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_DISC_PM,
			},
			{
				100,0,0,20,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_DISC_PM,
			},
			{
				100,0,0,20,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_DISC_PM,
			},
		},
		12000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		1
	},
	/* AMMO_NPC_ALIEN_CLAW */
	{
		0,
		{
			{
				0,10,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_CLAW,
			},
			{
				0,10,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_CLAW,
			},
			{
				0,10,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_CLAW,
			},
			{
				0,10,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_CLAW,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_PAQ_CLAW */
	{
		0,
		{
			{
				0,70,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PAQ_CLAW,
			},
			{
				0,70,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PAQ_CLAW,
			},
			{
				0,70,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PAQ_CLAW,
			},
			{
				0,70,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PAQ_CLAW,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_PULSE_GRENADE_STRIKE */
	{
		0,
		{
			{
				50,0,30,10,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PULSE_GRENADE_STRIKE,
			},
			{
				50,0,30,10,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PULSE_GRENADE_STRIKE,
			},
			{
				50,0,30,10,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PULSE_GRENADE_STRIKE,
			},
			{
				50,0,30,10,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PULSE_GRENADE_STRIKE,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_ALIEN_TAIL */
	{
		0,
		{
			{
				0,10,30,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_TAIL,
			},
			{
				0,10,30,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_TAIL,
			},
			{
				0,10,30,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_TAIL,
			},
			{
				0,10,30,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_TAIL,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_ALIEN_BITE */
	{
		0,
		{	
			{
				0,20,10,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_BITE,
			},
			{
				0,20,10,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_BITE,
			},
			{
				0,20,10,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_BITE,
			},
			{
				0,20,10,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_ALIEN_BITE,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_PREDALIEN_CLAW */
	{
		0,
		{
			{
				20,20,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_CLAW,
			},
			{
				20,20,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_CLAW,
			},
			{
				20,20,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_CLAW,
			},
			{
				20,20,0,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_CLAW,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_PREDALIEN_BITE */
	{
		0,
		{
			{
				0,20,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_BITE,
			},
			{
				0,20,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_BITE,
			},
			{
				0,20,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_BITE,
			},
			{
				0,20,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_BITE,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_PREDALIEN_TAIL */
	{
		0,
		{
			{
				10,10,40,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_TAIL,
			},
			{
				10,10,40,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_TAIL,
			},
			{
				10,10,40,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_TAIL,
			},
			{
				10,10,40,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PREDALIEN_TAIL,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_PRAETORIAN_CLAW */
	{
		0,
		{
			{
				0,20,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_CLAW,
			},
			{
				0,20,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_CLAW,
			},
			{
				0,20,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_CLAW,
			},
			{
				0,20,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_CLAW,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_PRAETORIAN_BITE */
	{
		0,
		{
			{
				0,30,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_BITE,
			},
			{
				0,30,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_BITE,
			},
			{
				0,30,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_BITE,
			},
			{
				0,30,20,0,0,2,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_BITE,
			},
		},	 		
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_PRAETORIAN_TAIL */
	{
		0,
		{
			{
				0,10,60,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_TAIL,
			},
			{
				0,10,60,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_TAIL,
			},
			{
				0,10,60,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_TAIL,
			},
			{
				0,10,60,0,0,2,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRAETORIAN_TAIL,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_PRED_STAFF */
	{
		1*65536, /* it holds one, which a throw looks for */
		{
			{
				0,20,20,0,0,0, /* the staff: 20 cutting, 20 penetrating */
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_STAFF,
			},
			{
				0,20,20,0,0,0, /* the staff: 20 cutting, 20 penetrating */
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_STAFF,
			},
			{
				0,20,20,0,0,0, /* the staff: 20 cutting, 20 penetrating */
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_STAFF,
			},
			{
				0,20,20,0,0,0, /* the staff: 20 cutting, 20 penetrating */
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_STAFF,
			},
		},
		4200, /* how far the staff reaches */
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_NPC_PRED_STAFF */
	{
		0,
		{
			{
				0,80,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRED_STAFF,
			},
			{
				0,80,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRED_STAFF,
			},
			{
				0,80,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRED_STAFF,
			},
			{
				0,80,0,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_NPC_PRED_STAFF,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_PC_ALIEN_BITE */
	{
		0,
		{
			{
				0,0,45,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PC_ALIEN_BITE,
			},
			{
				0,0,45,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PC_ALIEN_BITE,
			},
			{
				0,0,45,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PC_ALIEN_BITE,
			},
			{
				0,0,45,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PC_ALIEN_BITE,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_HEAVY_PRED_WRISTBLADE */
	{
		0,
		{
			{
				0,80,0,0,0,60,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_HEAVY_PRED_WRISTBLADE,
			},
			{
				0,80,0,0,0,60,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_HEAVY_PRED_WRISTBLADE,
			},
			{
				0,80,0,0,0,60,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_HEAVY_PRED_WRISTBLADE,
			},
			{
				0,80,0,0,0,60,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_HEAVY_PRED_WRISTBLADE,
			},
		},
		2500,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_MARINE_PISTOL */
	{
		12*65536,		/* AmmoPerMagazine */
		{
			{
				4,0,16,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MARINE_PISTOL,
			},
			{
				4,0,16,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MARINE_PISTOL,
			},
			{
				4,0,16,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MARINE_PISTOL,
			},
			{
				4,0,16,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MARINE_PISTOL,
			},
		},				
		0,				/* MaxRange */
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,				/* CreatesProjectile */
		0
	},
	/* AMMO_PREDPISTOL_STRIKE */
	{
		100*65536,		/* AmmoPerMagazine */
		{
			{
				0,0,0,0,30,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PREDPISTOL_STRIKE,
			},
			{
				0,0,0,0,30,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PREDPISTOL_STRIKE,
			},
			{
				0,0,0,0,30,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PREDPISTOL_STRIKE,
			},
			{
				0,0,0,0,30,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PREDPISTOL_STRIKE,
			},
		},				/* MaxDamage */
		5000,			/* MaxRange */
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,				/* CreatesProjectile */
		0				/* ExplosionIsFlat */
	},
	/* AMMO_PLASMACASTER_NPCKILL */
	{
		99*65536,
		{
			{
				0,0,12,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMACASTER_NPCKILL,
			},
			{
				0,0,12,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMACASTER_NPCKILL,
			},
			{
				0,0,12,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMACASTER_NPCKILL,
			},
			{
				0,0,12,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMACASTER_NPCKILL,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},
	/* AMMO_PLASMACASTER_PCKILL */
	{
		99*65536,
		{
			{
				15,0,65,15,25,0,	/* MaxDamage - I,C,P,F,E,A */
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMACASTER_PCKILL,
			},
			{
				15,0,65,15,25,0,	/* MaxDamage - I,C,P,F,E,A */
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMACASTER_PCKILL,
			},
			{
				15,0,65,15,25,0,	/* MaxDamage - I,C,P,F,E,A */
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMACASTER_PCKILL,
			},
			{
				15,0,65,15,25,0,	/* MaxDamage - I,C,P,F,E,A */
				4,	/* ExplosivePower */
				0,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PLASMACASTER_PCKILL,
			},
		},
		2000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},
	/* AMMO_10MM_CULW_NPC */
	{
		99*65536,		/* AmmoPerMagazine */
		{
			{
				2,0,8,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_10MM_CULW_NPC,
			},
			{
				2,0,8,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_10MM_CULW_NPC,
			},
			{
				2,0,8,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_10MM_CULW_NPC,
			},
			{
				2,0,8,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_10MM_CULW_NPC,
			},
		},				
		0,				/* MaxRange */
		TEXTSTRING_AMMO_SHORTNAME_10MM_CULW, /* ShortName */
		0,				/* CreatesProjectile */
		0,
	},
	/* AMMO_SMARTGUN_NPC */
	{
		500*65536,
		{
			//6,0,6,0,0,0,
			{
				8,0,2,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SMARTGUN_NPC,
			},
			{
				8,0,2,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SMARTGUN_NPC,
			},
			{
				8,0,2,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SMARTGUN_NPC,
			},
			{
				8,0,2,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_SMARTGUN_NPC,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_SMARTGUN, /* ShortName */
		0,
		0,
	},
	/* AMMO_MINIGUN_NPC */
	{
		800*65536,
		{
			//11,0,1,0,0,0,
			{
				20,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MINIGUN_NPC,
			},
			{
				20,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MINIGUN_NPC,
			},
			{
				20,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MINIGUN_NPC,
			},
			{
				20,0,8,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MINIGUN_NPC,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_MINIGUN, /* ShortName */
		0,
		0
	},
	/* AMMO_MOLOTOV */ 
	{
		6*65536,
		{
			{
				1,0,1,5,0,0,
				5,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_MOLOTOV,
			},
			{
				1,0,1,5,0,0,
				5,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_MOLOTOV,
			},
			{
				1,0,1,5,0,0,
				5,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_MOLOTOV,
			},
			{
				1,0,1,5,0,0,
				5,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_MOLOTOV,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_GRENADE, /* ShortName */
		1,
		1
	},
	/* AMMO_ALIEN_OBSTACLE_CLEAR */
	{
		0,
		{
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_OBSTACLE_CLEAR,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_OBSTACLE_CLEAR,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_OBSTACLE_CLEAR,
			},
			{
				0,30,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_OBSTACLE_CLEAR,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_PRED_TROPHY_KILLSECTION */
	{
		1*65536,
		{
			/*Make the damage 501 instead of 500 , so it can be identified as different from all other damage types*/
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_TROPHY_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_TROPHY_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_TROPHY_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_PRED_TROPHY_KILLSECTION,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},
	/* AMMO_CUDGEL */
	{
		0,
		{
			{
				10,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_CUDGEL,
			},
			{
				10,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_CUDGEL,
			},
			{
				10,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_CUDGEL,
			},
			{
				10,0,0,0,0,0,
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_CUDGEL,
			},
		},
		2500,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0
	},
	/* AMMO_ALIEN_BITE_KILLSECTION_SUPER */
	{
		1*65536,
		{
			/*Make the damage 501 instead of 500 , so it can be identified as different from all other damage types*/
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_BITE_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_BITE_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_BITE_KILLSECTION,
			},
			{
				0,0,501,0,0,0,
				0,	/* ExplosivePower */
				1,	/* Slicing */
				1,	/* ProduceBlood */
				0,	/* ForceBoom */
				1,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_ALIEN_BITE_KILLSECTION,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},
	/* AMMO_MARINE_PISTOL_PC */
	{
		12*65536,		/* AmmoPerMagazine */
		{
			{
				4,0,16,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MARINE_PISTOL_PC,
			},
			{
				4,0,16,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MARINE_PISTOL_PC,
			},
			{
				4,0,16,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MARINE_PISTOL_PC,
			},
			{
				4,0,16,0,0,0,	/* MaxDamage - I,C,P,F,E,A */
				0,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				1,	/* MakeExitWounds */
				AMMO_MARINE_PISTOL_PC,
			},
		},				
		0,				/* MaxRange */
		TEXTSTRING_AMMO_SHORTNAME_MARINE_PISTOL, /* ShortName */
		0,				/* CreatesProjectile */
		0
	},
	/* AMMO_FRISBEE */
	{
		1*65536,
		{
			{
				0,0,500,0,0,0,
				6,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE,
			},
			{
				0,0,500,0,0,0,
				6,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE,
			},
			{
				0,0,500,0,0,0,
				6,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE,
			},
			{
				0,0,500,0,0,0,
				6,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE,
			},
		},
		14000, //Was 7500,
		TEXTSTRING_AMMO_SHORTNAME_SKEETER, /* ShortName */
		1,
		0
	},
	/* AMMO_FRISBEE_BLAST */
	{
		1*65536,
		{
			{
				60,0,0,10,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE_BLAST,
			},
			{
				60,0,0,10,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE_BLAST,
			},
			{
				60,0,0,10,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE_BLAST,
			},
			{
				60,0,0,10,0,0,
				2,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE_BLAST,
			},
		},
		10000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		0
	},
	/* AMMO_FRISBEE_FIRE */
	{
		5*65536,
		{
			{
				50,0,1,0,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE_FIRE,
			},
			{
				50,0,1,0,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE_FIRE,
			},
			{
				50,0,1,0,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE_FIRE,
			},
			{
				50,0,1,0,0,0,
				1,	/* ExplosivePower */
				0,	/* Slicing */
				0,	/* ProduceBlood */
				0,	/* ForceBoom */
				0,	/* BlowUpSections */
				0,	/* Special */
				0,	/* MakeExitWounds */
				AMMO_FRISBEE_FIRE,
			},
		},
		5000,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		1,
		1
	},
	/* AMMO_PLAYER_SHOTGUN */
	{
		kShotgunShells*65536,
		{
			{
				kShotgunPelletImpact,0,kShotgunPelletPenetrating,0,0,0, /* for each pellet */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_PLAYER_SHOTGUN,
			},
			{
				kShotgunPelletImpact,0,kShotgunPelletPenetrating,0,0,0, /* for each pellet */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_PLAYER_SHOTGUN,
			},
			{
				kShotgunPelletImpact,0,kShotgunPelletPenetrating,0,0,0, /* for each pellet */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_PLAYER_SHOTGUN,
			},
			{
				kShotgunPelletImpact,0,kShotgunPelletPenetrating,0,0,0, /* for each pellet */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_PLAYER_SHOTGUN,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_SHOTGUN, /* ShortName */
		0,
		0,
	},
	/* AMMO_SNIPER */
	{
		6*65536,
		{
			{
				500,0,500,0,0,0, /* one hit stops nearly anything */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				1, /* ForceBoom */
				1, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_SNIPER,
			},
			{
				500,0,500,0,0,0, /* one hit stops nearly anything */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				1, /* ForceBoom */
				1, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_SNIPER,
			},
			{
				500,0,500,0,0,0, /* one hit stops nearly anything */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				1, /* ForceBoom */
				1, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_SNIPER,
			},
			{
				500,0,500,0,0,0, /* one hit stops nearly anything */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				1, /* ForceBoom */
				1, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_SNIPER,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_SNIPER, /* ShortName */
		0,
		0,
	},
	/* AMMO_REVOLVER */
	{
		5*65536,
		{
			{
				500,0,500,0,0,0, /* one hit stops nearly anything */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				1, /* ForceBoom */
				1, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_REVOLVER,
			},
			{
				500,0,500,0,0,0, /* one hit stops nearly anything */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				1, /* ForceBoom */
				1, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_REVOLVER,
			},
			{
				500,0,500,0,0,0, /* one hit stops nearly anything */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				1, /* ForceBoom */
				1, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_REVOLVER,
			},
			{
				500,0,500,0,0,0, /* one hit stops nearly anything */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				1, /* ForceBoom */
				1, /* BlowUpSections */
				0, /* Special */
				1, /* MakeExitWounds */
				AMMO_REVOLVER,
			},
		},
		10000,
		TEXTSTRING_AMMO_SHORTNAME_REVOLVER, /* ShortName */
		0,
		0,
	},
	/* AMMO_M79_STANDARD */
	{
		1*65536,
		{
			{
				70,0,2,0,0,0, /* the grenade */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_STANDARD,
			},
			{
				70,0,2,0,0,0, /* the grenade */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_STANDARD,
			},
			{
				70,0,2,0,0,0, /* the grenade */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_STANDARD,
			},
			{
				70,0,2,0,0,0, /* the grenade */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_STANDARD,
			},
		},
		7000,
		TEXTSTRING_AMMO_SHORTNAME_M79_STANDARD, /* ShortName */
		1,
		1,
	},
	/* AMMO_M79_FIRE */
	{
		1*65536,
		{
			{
				50,0,2,5,0,0, /* the fire grenade */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FIRE,
			},
			{
				50,0,2,5,0,0, /* the fire grenade */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FIRE,
			},
			{
				50,0,2,5,0,0, /* the fire grenade */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FIRE,
			},
			{
				50,0,2,5,0,0, /* the fire grenade */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FIRE,
			},
		},
		3000,
		TEXTSTRING_AMMO_SHORTNAME_M79_FIRE, /* ShortName */
		1,
		1,
	},
	/* AMMO_M79_FRAG */
	{
		1*65536,
		{
			{
				0,0,0,0,0,0, /* the frag grenade has no damage of its own */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FRAG,
			},
			{
				0,0,0,0,0,0, /* the frag grenade has no damage of its own */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FRAG,
			},
			{
				0,0,0,0,0,0, /* the frag grenade has no damage of its own */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FRAG,
			},
			{
				0,0,0,0,0,0, /* the frag grenade has no damage of its own */
				0, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FRAG,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_M79_FRAG, /* ShortName */
		0,
		0,
	},
	/* AMMO_M79_DIRECT_HIT */
	{
		0,
		{
			{
				50,0,30,10,0,0, /* M5 row 67 */
				2, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_DIRECT_HIT,
			},
			{
				50,0,30,10,0,0, /* M5 row 67 */
				2, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_DIRECT_HIT,
			},
			{
				50,0,30,10,0,0, /* M5 row 67 */
				2, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_DIRECT_HIT,
			},
			{
				50,0,30,10,0,0, /* M5 row 67 */
				2, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_DIRECT_HIT,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0,
	},
	/* AMMO_M79_FIRE_DIRECT_HIT */
	{
		0,
		{
			{
				50,0,30,10,0,0, /* M5 row 68 */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FIRE_DIRECT_HIT,
			},
			{
				50,0,30,10,0,0, /* M5 row 68 */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FIRE_DIRECT_HIT,
			},
			{
				50,0,30,10,0,0, /* M5 row 68 */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FIRE_DIRECT_HIT,
			},
			{
				50,0,30,10,0,0, /* M5 row 68 */
				1, /* ExplosivePower */
				0, /* Slicing */
				0, /* ProduceBlood */
				0, /* ForceBoom */
				0, /* BlowUpSections */
				0, /* Special */
				0, /* MakeExitWounds */
				AMMO_M79_FIRE_DIRECT_HIT,
			},
		},
		0,
		TEXTSTRING_AMMO_SHORTNAME_UNKNOWN, /* ShortName */
		0,
		0,
	},

};

/* CDF 4/8/98 - placing these here to centralise all DAMAGE_PROFILEs */

// A damage that is enough to kill anything.
DAMAGE_PROFILE certainDeath = {0,0,10000,0,0,0, 0,0,0,0,0,0,0,AMMO_NONE};
// The damage of the console's cheat that kills everything near.
DAMAGE_PROFILE console_nuke = {0,0,0,0,1000,0, 0,0,0,0,0,0,0,AMMO_NONE}; 
// The damage of fire, as a burning creature takes it.
DAMAGE_PROFILE firedamage 	= {0,0,0,5,0,0, 0,0,0,0,0,0,0,AMMO_FIREDAMAGE_POSTMAX}; 

//Deamage caused by placed objects that explode when destroyed
DAMAGE_PROFILE SmallExplosionDamage = {50,0,1,0,0,0, 1,0,0,0,0,0,AMMO_NONE};
// The damage of a big explosion.
DAMAGE_PROFILE BigExplosionDamage = {60,0,10,0,0,0, 2,0,0,0,0,0,AMMO_NONE};

/* KJL 17:05:19 27/08/98 - Flechette damage */
DAMAGE_PROFILE FlechetteDamage={0,10,0,0,0,0,0,0,0,0,0,0,1,AMMO_FLECHETTE_POSTMAX};

/* CDF 16:45 9/11/98 - Fan damage, from bh_fan.c */
DAMAGE_PROFILE fan_damage={0,100,0,0,0,0,2,1,1,0,0,0,AMMO_NONE};

/* KJL 18:29:27 10/11/98 - Falling damage */
/* CDF 17:52:00 22/2/99 Changed to Pen from Electrical, to fix NPC death selection */
DAMAGE_PROFILE FallingDamage={0,0,1,0,0,0,0,0,0,0,0,0,0,AMMO_FALLING_POSTMAX};

/* CDF 7/12/98 Pred Pistol Flechette Damage */
DAMAGE_PROFILE PredPistol_FlechetteDamage={0,0,0,0,1,0,0,0,0,0,0,0,1,AMMO_NONE};

/*Damage profiles related to queen level*/
DAMAGE_PROFILE QueenButtDamage={40,0,0,0,0,0,0,0,0,0,0,0,AMMO_NONE};
//the impact damage entry is filled in when the damage is done
DAMAGE_PROFILE QueenImpactDamage={0,0,0,0,0,0,0,0,0,0,0,0,AMMO_NONE}; 
// The damage of the vacuum in the hangar level when its airlock doors are open: an electrical damage of 20 (bh_queen.cpp).
DAMAGE_PROFILE VacuumDamage={0,0,0,0,20,0,0,0,0,0,0,0,AMMO_NONE};


//Damage for death volumes that do damage per second
DAMAGE_PROFILE DeathVolumeDamage={0,0,1,0,0,0,0,0,0,0,0,0,0,AMMO_NONE};

/* KJL 11:23:25 04/07/97 - hackette for the grenade launcher which has 4 ammo types */
GRENADE_LAUNCHER_DATA GrenadeLauncherData;
// The mode the player's disc is in.
PRED_DISC_MODES ThisDiscMode;
// The mode the player's smart gun is in.
SMARTGUN_MODES SmartgunMode;
/*KJL****************************************************************************************
*                                    P R O T O T Y P E S	                                *
****************************************************************************************KJL*/

/*KJL****************************************************************************************
*                                     F U N C T I O N S	                                    *
****************************************************************************************KJL*/

/*KJL**********************************************************
* Initialise the generic data used for weapon templates, etc. *
**********************************************************KJL*/
void InitialiseEquipment(void)
{
	#if 0
    int i = MAX_NO_OF_WEAPON_TEMPLATES;

	while(i--)
	{
		TemplateWeapon[i].RestPosition.vx = 0;	
		TemplateWeapon[i].RestPosition.vy = 0;	
		TemplateWeapon[i].RestPosition.vz = 0;	
	}
	#endif
	/* KJL 15:47:30 03/19/97 - not much happening here */	
}





/*
	10 mm culw rounds   (Ceramic - Ultra Light Weight) 0.05 Kg each. (1.5 oz!!)
	20 mm culw rounds   (Ceramic - Ultra Light Weight) 0.08 Kg each. (1.5 oz!!)
	standard grenades 0.2 Kg each .
	Heavy grenades 0.4 Kg each.
	shotgun rounds 0.1 each	

	0	standard grenade					1  Kg
	1  	99x10 mm magizines of culw rounds.  5  Kg 
 	2  	500x10 mm magazines of culw rounds.	25 Kg
	3	5xstandard grenades					1  Kg
	4   5 Heavy grenades HE		            2  Kg
	5	5 Heavy grenades Napalm				2  Kg
	6 5 HEavy grenades Canister			2  Kg
	7	5 Heavy Grenades Cluster			2  Kg
	8	5 Heavy Grenades WP					2  Kg						
	9	20x shotgun rounds					2  Kg
	10   20 litres of fuel					18 Kg
	11	500x20 mm magizines of culw rounds	40 Kg
	12	Sonic Gun Power Packs				5  Kg


*/
#if 0
/* Prototype HModel for minigun */

// The first frame of the prototype minigun's handle: it stays where it is. This prototype is switched off.
KEYFRAME_DATA Handle_First_Frame = {
	{0,0,0},	/* Offset */
	{0,0,0}, /* Deltas */
	{ONE_FIXED,0,0,0}, /* Quat? */
	{0,0,0,0,}, /* Next quat */
	0,	/* Omega */
	0,	/* oneoversinomega */
	0,  /* oneoversequencelength */
	65535, /* Time to next frame */
	NULL, /* Pointer to next frame */
};

// The second frame of the prototype minigun's barrel: turned half way round. This prototype is switched off.
KEYFRAME_DATA Barrel_Second_Frame = {
	{129,50,674},	/* Offset */
	{0,0,0}, /* Deltas */
	{ONE_FIXED>>1,0,0,56756}, /* Quat? */
	{0,0,0,0,}, /* Next quat */
	0,	/* Omega */
	0,	/* oneoversinomega */
	0,  /* oneoversequencelength */
	ONE_FIXED, /* Time to next frame */
	NULL, /* Pointer to next frame */
};

// The first frame of the prototype minigun's barrel, which leads to the second. This prototype is switched off.
KEYFRAME_DATA Barrel_First_Frame = {
	{129,50,674},	/* Offset */
	{0,0,0}, /* Deltas */
	{ONE_FIXED,0,0,0}, /* Quat? */
	{0,0,0,0,}, /* Next quat */
	0,	/* Omega */
	0,	/* oneoversinomega */
	0,  /* oneoversequencelength */
	ONE_FIXED, /* Time to next frame */
	&Barrel_Second_Frame, /* Pointer to next frame */
};

// The prototype minigun's handle move, made of one frame. This prototype is switched off.
SEQUENCE Handle_Sequence = {
	0,
	&Handle_First_Frame	
};

// The prototype minigun's barrel move, made of two frames. This prototype is switched off.
SEQUENCE Barrel_Sequence = {
	0,
	&Barrel_First_Frame
};

// The prototype minigun's barrel as a part of a model: its name, move and strength. This prototype is switched off.
SECTION H_Minigun_Barrel = {
	0,
	NULL,
	"Hminibar",
	"MinigunBarrel",
	NULL,
	1,
	&Barrel_Sequence,
	{
		100,	/* Health */
		50,		/* Armour */
		0, /* IsOnFire */
		{
			0,	/* Acid Resistant */
			1,	/* Fire Resistant */
			1,	/* Electric Resistant */
			1,	/* Perfect Armour */
			0,	/* Electric Sensitive */
			0,	/* Combustability */
		},
	},
	{0,0,0,},
	0
};

// The parts that hang off the prototype minigun's handle: the barrel. This prototype is switched off.
SECTION *Handle_Branches[] = {
	&H_Minigun_Barrel,
	NULL
};

// The prototype minigun's handle as the root part of a model, with the barrel hanging off it. This prototype is switched off.
SECTION H_Minigun_Handle = {
	0,
	NULL,
	"Hminihan",
	"MinigunHandle",
	Handle_Branches,
	1,
	&Handle_Sequence,
	{
		100,	/* Health */
		50,		/* Armour */
		0, /* IsOnFire */
		{
			0,	/* Acid Resistant */
			1,	/* Fire Resistant */
			1,	/* Electric Resistant */
			1,	/* Perfect Armour */
			0,	/* Electric Sensitive */
			0,	/* Combustability */
		},
	},
	{0,0,0,},
	section_is_master_root
};

#endif




// AreDamageProfilesEqual: Whether two damage profiles are the same in every number and flag. Gives 1 if so.
BOOL AreDamageProfilesEqual(DAMAGE_PROFILE* profile1,DAMAGE_PROFILE* profile2)
{
	if(!profile1) return FALSE;
	if(!profile2) return FALSE;

	if(profile1->Impact==profile2->Impact &&	
	   profile1->Cutting==profile2->Cutting &&
	   profile1->Penetrative==profile2->Penetrative &&
	   profile1->Fire==profile2->Fire &&
	   profile1->Electrical==profile2->Electrical &&
	   profile1->Acid==profile2->Acid &&
	   profile1->ExplosivePower==profile2->ExplosivePower &&
	   profile1->Slicing==profile2->Slicing &&
	   profile1->ProduceBlood==profile2->ProduceBlood &&
	   profile1->ForceBoom==profile2->ForceBoom &&
	   profile1->BlowUpSections==profile2->BlowUpSections &&
	   profile1->Special==profile2->Special &&
	   profile1->MakeExitWounds==profile2->MakeExitWounds &&
	   profile1->Id==profile2->Id)
	{
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}