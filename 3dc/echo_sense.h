// THE ALIEN'S ECHO SENSE: the Alien's third vision mode, which shows the world by its sounds. Written 2026-12-03 for the AvP port.
//
// The Alien's THIRD VISION MODE, after normal and the sense mode, on for every player: the vision key goes normal, sense, echo, and back to
// normal (vision.cpp). [Gameplay] AlienEchoSense = false in the settings file, or -dev -renderechooff (the switch a test plays stock with), turns
// it off: the key then goes normal, sense, normal, as it always has. The echo mode is a blind
// man's radar sense: the world is black, and only two kinds of sound show it, each from where it is in the world:
//   - her own call, the taunt: it lights the whole place while she calls, one wave at full strength timed by the call's own length, so it
//     reaches the furthest a light reaches just as the call ends, and leaves what it passed lit, fading slowly once she's quiet;
//   - the room's ambient sounds that loop, gently: slow drips, a small ring every two seconds, as in a pool;
//   - and her own heartbeat, always: every three quarters of a second a long, low wave from her eyes, going out far (a fifth of full
//     strength), and the walls pulse with it; with her clicks on (T, her taunt, switches them), each heartbeat she also clicks, heard
//     (sound/echo_click.wav, made by tools/echo_click.js) and seen as a faint high-pitched wave from her mouth. Her taunt itself sends its
//     wave at full strength.
// What a wave passes shows as see-through pale blue shapes, their edges bright and their texture faint, and with each heartbeat a layer of
// the walls' texture throbs off them and drifts out, faintly, further in a room that rings longer and for lower notes
// (shaders/lightOneEcho.psh). Every other sound (gunfire, other
// creatures) shows nothing, and so does a sound with no place in the world. How loud a call is comes from its samples, worked out once
// when it's loaded, with its low, middle and high notes.
// Everything else is pitch black: no level light, no sky, nothing the sense mode itself lights.
//
// WHY IT ISN'T A NEW VISION_MODE_ NUMBER: the game reads colour tables by the vision mode's number (particle.h, decal.h: one entry for each
// of NUMBER_OF_VISION_MODES), counts time in each mode by it (game_statistics.cpp), and a save keeps it and checks it against that count
// (save_checks.cpp). A seventh number would read past every one of those tables and write saves no other copy of the game can load. So the
// echo mode is kept beside the vision mode: the game itself sees the sense mode, and this file adds what's different.
//
// Drawing only: nothing here changes what happens in the game, and with it off nothing here runs and nothing is drawn differently.
#pragma once

#include <stdint.h>

struct lightblock;          // LIGHTBLOCK, in prototyp.h

// The echo mode is in the Alien's vision key's round (winmain.cpp): on for every player, off with [Gameplay] AlienEchoSense = false in the
// settings file or -dev -renderechooff, the switch a test plays stock with
extern bool EchoSense_On;

// That setting, in the settings file
static const char kEchoSenseHeading[] = "[Gameplay]";
static const char kEchoSenseName[] = "AlienEchoSense";

// The echo mode is on: the sense mode, moved on once more by the vision key (vision.cpp)
extern bool EchoSense_ModeOn;

// Her heartbeat's sound travels at this many metres a second, and each wall throbs when it reaches it, the further ones later: 172, half of
// sound in air, unless -dev -renderechosoundspeed=N (winmain.cpp) says otherwise; 0: every wall throbs at once
extern float EchoSense_SoundSpeed;

// -renderechoalways (winmain.cpp, a test's own switch): the Alien sees in the echo mode all the run, with her clicks on, as after two
// presses of the vision key and a taunt, so a scripted run sees it with no key pressed (vision.cpp)
extern bool EchoSense_Always;

// On, and the player is seeing in the echo mode just now
bool EchoSense_IsShowing();

// A sound's samples, just loaded (openal_audio.cpp): its notes and loudness are worked out once and kept, if the echo sense is on. The
// samples are read as they came from the file, which anyone could have changed, so every size is checked again here.
void EchoSense_NoteSample(int sound, const uint8_t *samples, uint32_t bytes, int channels, int bitsPerSample, int samplesPerSecond);

// The sound is unloaded: what was kept for it goes
void EchoSense_ForgetSample(int sound);

// This frame's lights, at most most of them: her pulse first, from the camera (her eyes, in the world's own numbers), every three quarters
// of a second at a fifth of her call's strength; then the sounds, the brightest first. Gives back how many it put in lights. Once a second the log says
// which sounds lit, and how strongly.
int EchoSense_Lights(struct lightblock **lights, int most, int cameraX, int cameraY, int cameraZ);

// The light a point of the world gets without the sounds: intensity as it is, except in the echo mode, where it's 0, pitch black.
int EchoSense_WorldLight(int intensity);

// HOW THE WAVES LOOK (shaders/lightOneEcho.psh, in the light pass's one-light place, only in the echo mode). The echo is drawn once a
// frame, whole, on the frame's first light pass: first all the frame's waves are added up once at each pixel, each with its sign, into
// the wave picture (shaders/lightOneEchoWaves.psh), so they interfere as waves in water do (brighter where crests meet, dark where a crest
// meets a trough); then the echo reads them there. Every other light's pass draws nothing.
//
// The most waves at once, three registers each from c32: a wave for each of up to 8 lights, and her heartbeat's two extra sources
static const int kEchoWavesMost = 12;

// The frame's chosen lights (kToyLightFloats numbers each, in the order the light pass has them), noted once a frame as soon as they're
// chosen (d3d_render.cpp), for the frame's one echo pass
void EchoSense_NoteFrameLights(const float *lights, int count);

// The echo is drawn once a frame (pixel_lights.cpp): true for the first light pass after the frame's lights were noted, which draws the
// whole echo, and false for every other light's pass, which then draws nothing
bool EchoSense_TakeFramePass();

// For the frame's echo pass: echo, the shader's register c6 (x: how many pixels a layer pulsing off a wall goes out in one heartbeat, from
// how long the room the player is in rings; y: not used, 0; z: how many waves; w: how far through her heartbeat it is, 0 to 1); sound, its
// register c7 (x: how many heartbeats each mm from her eyes holds a wall's throb back, from EchoSense_SoundSpeed, 0 for every wall at once);
// waveRegisters, its registers from c32: for each wave, its place in the shaders' numbers and one over its reach; its front, thickness and
// trail in mm, and its strength; its wavelength in mm, how bright its trail stays, its light's notes (how far its walls' layers go out:
// 0.6 for all high notes, 1.4 for all low), and where its ripple starts (in turns).
void EchoSense_WaveNumbers(float echo[4], float sound[4], float waveRegisters[kEchoWavesMost * 12]);
