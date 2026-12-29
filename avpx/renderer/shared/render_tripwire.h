// render_tripwire.h: a stand-in for the Direct3D 9 device, for a game run with no screen (-renderheadless), that counts every call made
// to it. Written 2026-12-03 for the AvP port.
//
// WHAT IT IS FOR. A game with no screen (a dedicated server, a test that loads every level) must load and tick with no device at all. The
// render seam (render_seam.h) takes the game's drawing to a renderer that draws nothing; but a lot of the game still reaches the device
// itself: textures, the per-pixel lights, shadows, the screen's flip. To know what's left, a run with -renderheadless puts this stand-in
// where the device would be. Every call it gets is counted, by which call and by who called it, and answered with a failure, so nothing is
// drawn and nothing is read back. The run's end writes the count to the log: 0 is the bar, and each call still made is a line saying
// where it comes from.
//
// THE CONTROL. A count that reads 0 has to be shown able to read more: -renderheadlesscontrol makes exactly one call to the stand-in, from
// a place of its own (Tripwire_TheControl), on the first frame. With it, the report must name that place, once.
//
// THE SWITCHES (each needs -dev):
//   -renderheadless          no Direct3D, the stand-in instead; the render lists go to the renderer that draws nothing
//   -renderheadlesscontrol   with -renderheadless: the one deliberate call above

#ifndef RENDER_TRIPWIRE_H
#define RENDER_TRIPWIRE_H

#include <stdint.h>

struct IDirect3DDevice9;
struct IDirect3DTexture9;

// -renderheadless and -renderheadlesscontrol, read once at the start (winmain.cpp)
// A run with no screen shouldn't ask the run tool (hudson.cpp) for pictures by name (Hudson_SaveThePage, and a plan's room, gun, combat and walk pictures):
// it has no screen to read, so each one still asks the stand-in device, which refuses it and counts the call. Added 2026-12-03 for the
// AvP port.
extern bool Headless;
// -renderheadlesscontrol: one deliberate call is made to the stand-in device to show that its count works
extern bool HeadlessControl;

// The stand-in device. It's one for the whole run, never released: its own AddRef and Release are counted like any other call
IDirect3DDevice9 *Tripwire_Device();

// A picture made in memory for a run with no card (R_CreateTexture, headless): it holds nothing until it's locked, when it hands out a
// buffer of width x height x bytesPerPixel, let go of when it's unlocked. Null for a side of 0 or past 16384, a bytesPerPixel not 1, 2
// or 4, or no memory. It's let go of as any texture is (Release). Added 2026-12-03 for the AvP port.
IDirect3DTexture9 *Tripwire_MemoryPicture(uint32_t width, uint32_t height, uint32_t bytesPerPixel);

// The control's one call, from a place of its own, made once (FlipBuffers calls it every frame; it calls only the first time)
void Tripwire_TheControl();

// The count, written to the log: the total, then a line for each place that called and how often, the most first (at most
// kTripwireMostLinesWritten), each place named by its file, line and function when the game's symbols can be read
void Tripwire_Report();

#endif
