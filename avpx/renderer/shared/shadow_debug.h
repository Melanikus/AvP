// Tools for finding out what the shadows are doing. Written 2026-11-04 for the AvP port.
// See shadow_debug.cpp for how they work. These are for finding problems. They're kept for whoever works on the shadows next, and they need -dev, so a player never meets them.

#ifndef SHADOW_DEBUG_H
#define SHADOW_DEBUG_H

#ifdef USE_D3D9
#include <d3d9.h>
#else
// No Direct3D here: the card's things are named so that the declarations below read, and nothing more (modified 2026-12-15 for the AvP port)
struct IDirect3DDevice9;
// A pointer to the Direct3D 9 device; here it is only named so the declarations below read
typedef struct IDirect3DDevice9 *LPDIRECT3DDEVICE9;
struct IDirect3DSurface9;
#endif
#include <string>
#include <vector>

// THE CAPTURE: one press saves the next 16 frames as images, with their numbers. frame is the number the frame has in the log.
void ShadowCapture_Start(int frame);
// True while a capture is saving frames
bool ShadowCapture_IsOn();

// This frame's numbers, as lines of text, for the capture's numbers.txt.
void ShadowCapture_AddNumbers(const std::string &numbers);

// The shadow mask as it is now. It's only a copy, and nothing about the picture changes.
void ShadowCapture_TakeMask(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *mask);

// The end of a frame, once it's all drawn. When the last frame has been taken, this saves everything, and the game stops for a few seconds.
void ShadowCapture_EndFrame(LPDIRECT3DDEVICE9 device, int frame);

// Drops a capture that's under way. The device is about to be reset, and a capture across that would mean nothing.
void ShadowCapture_GiveUp();

// THE FLICKER NUMBER, with -shadowflicker: see flicker_meter.cpp. A picture is a list of samples, taken from every second pixel each way.
enum FlickerPicture
{
	kFlickerMask,      // the lamps' shadows, before softening
	kFlickerScreen,    // the world at the end of the shadow pass, with nothing on top of it yet
	kNumFlickerPictures
};

// How far ahead of the camera each sample is, for the pictures that follow. They all have to be the same size. An empty list means the distances couldn't be
// read, and then those pictures aren't counted by distance at all.
void Flicker_SetDistances(const std::vector<float> &distances);

// Adds one picture's samples to the flicker meters
void Flicker_AddPicture(FlickerPicture picture, const std::vector<float> &samples);

// The end of a frame. cameraPlace is three numbers, and cameraAxes is nine: together they say whether the camera moved.
void Flicker_EndFrame(int frame, const float *cameraPlace, const float *cameraAxes);

// Writes what's been counted so far to the log, so that the end of a level isn't lost.
void Flicker_WriteReport();

#endif
