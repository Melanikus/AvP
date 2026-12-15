// shadow_marks.h: the shadow pass's drawing, asked of a renderer other than Direct3D 9. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The shadow pass (d3d_render.cpp, ToyShadows_Draw) works out each light's shadow prisms on the processor: for every polygon a
// light falls on, the space behind it, out to the light's range. Then it asks the card to mark the pixels inside those prisms in the stencil (a
// number the card keeps for each pixel), and to darken the marked pixels, because the light can't reach them. With Direct3D 9 it asks the card
// itself. With any other renderer it asks through the calls below, which each renderer answers in its own file:
// - render_gl_shadows.cpp, with OpenGL;
// - render_null_shadows.cpp, for the game with no screen, which has nothing to draw on and says so.
//
// THE ORDER, on each frame the pass draws:
//   ShadowMarks_Begin
//   for each light: ShadowMarks_Mark, then ShadowMarks_DarkenMarked
//   ShadowMarks_DimWorld
//   ShadowMarks_End
// Begin keeps every setting of the card that the others change, and End puts them all back as they were. The game keeps its own record of the
// card's settings (renderStates.h), and that record must stay true; Direct3D 9's pass does the same with a state block.
//
// THE COLOURS are numbers as Direct3D packs them: alpha, red, green and blue, a byte each, alpha in the top byte. They are handed on as the
// game made them, so each renderer turns them into the same 256 steps.

#ifndef SHADOW_MARKS_H
#define SHADOW_MARKS_H

#include <stdint.h>

#include "light_reach.h"   // LightReachBox: the part of the screen a light can reach

// Can this renderer mark shadows now? False with no screen, with a stencil of fewer than 8 bits, or with a shader the marks need held. The pass
// then stays off, as Direct3D 9's pass does when its depth buffer has no stencil.
bool ShadowMarks_CanRun();

// Keeps the card's settings that the calls below change. False if it can't: the pass then draws nothing on this frame.
bool ShadowMarks_Begin();

// Clears the stencil, then marks every pixel inside the prisms. corners holds three numbers for each corner (x, y and z, in the numbers of the
// game's list, where the camera is at 0 and looks down z), three corners to each triangle, count corners in all. Only the part of the screen in
// reach is marked: a light gives nothing past its range.
void ShadowMarks_Mark(const float *corners, int count, const LightReachBox &reach);

// Mixes black into the marked pixels in reach: alpha out of 255 of black, the rest of what is there. colour is black with that alpha.
void ShadowMarks_DarkenMarked(uint32_t colour, const LightReachBox &reach);

// Multiplies every pixel the level was drawn on by colour (its red, green and blue, out of 255), and leaves the sky alone: the sky is drawn with
// no depth, so its pixels still hold the farthest depth there is.
void ShadowMarks_DimWorld(uint32_t colour);

// Puts back every setting Begin kept.
void ShadowMarks_End();

// THE PICTURES' WAY. With a card that can draw the surface pictures, Direct3D 9's pass takes the chosen lights out of the game's own lighting
// and adds them per pixel instead, each one less what its shadows block. The three calls below are the places that way's light pass goes with
// any other renderer, each named for the Direct3D 9 call it stands in for. OpenGL draws them once its surface pictures are made, with no
// shadows' mask yet (render_gl_shadows.cpp says what that leaves out); the game with no screen never does.

// Can this renderer add the lights per pixel now? (ToyPicturesCanRun's place.) Not before its surface pictures are made; never with no screen.
bool ShadowMarks_PicturesCanRun();

// Adds up all the lights at each pixel, once a frame, before any light reads that total (PixelLights_DrawTotal's place). lights is the frame's
// list of chosen lights, kToyLightFloats numbers each; reachesScreen says which of them reach the screen at all, and reach which part of it
// each of those can light. Gives back how many screens' worth of pixels all the lights' parts came to, for the frame's report.
float ShadowMarks_LightTotal(const float *lights, int count, const LightReachBox *reach, const bool *reachesScreen);

// Adds one light added per pixel to the picture, in the part of the screen it reaches, less what its shadows block (ToyAddLight's place).
void ShadowMarks_AddLight(const float *light, const LightReachBox &reach);

// THE MASK ROUTE (added 2026-12-15 for the AvP port). With the surface pictures drawn, Direct3D 9's pass does not darken the screen by a flat share for each light's shadow: it adds, for
// each shadow, that light's share of all the light there to a MASK (a picture, one number for each pixel: how much of the light that reaches it is blocked), softens the mask and multiplies it into
// the screen. A light added per pixel has a mask of its own, painted white where its shadow is. The calls below are the places of that, each named for the Direct3D 9 call it stands in for.
// The order on a frame that has the pictures:
//   ShadowMarks_MaskBegin
//   for each light the game lights: ShadowMarks_Mark, then ShadowMarks_MaskAddShare   (instead of ShadowMarks_DarkenMarked)
//   ShadowMarks_MaskApply
//   ShadowMarks_DimWorld
//   for each light added per pixel: ShadowMarks_MaskDrawInto(true), ShadowMarks_Mark, ShadowMarks_MaskPaintFlare, ShadowMarks_MaskDrawInto(false), ShadowMarks_AddLight   (AddLight reads the mask)
//   ShadowMarks_End

// Makes the mask ready (the world's depth and stencil in it, nothing blocked) and the picture drawn into from now on (ToyShadows_Draw clearing toyMaskSurface). False when this renderer can't: the
// pass then takes the flat route, with no mask.
bool ShadowMarks_MaskBegin();

// The picture the next calls draw into: the mask (true; the prisms are marked in ITS stencil) or the screen (false).
void ShadowMarks_MaskDrawInto(bool mask);

// The stencil now marks the pixels light can't reach: adds the light's share of all the light there to the mask, in reach (ToyShadeLevel's place). strength is 1 for an ordinary shadow.
void ShadowMarks_MaskAddShare(const float *light, float strength, const LightReachBox &reach);

// Paints the pixels the stencil marked white in the mask, in reach (ToyPaintFlareMask's place): amount of full white, on top of what is there when addToMask, else on an emptied mask.
void ShadowMarks_MaskPaintFlare(bool addToMask, float amount, const LightReachBox &reach);

// Softens the mask and multiplies it into the screen, or shows it alone (ToyApplySoftenedMask's place). darkness is how much of a pixel goes when all its light is blocked, 0 to 1.
void ShadowMarks_MaskApply(bool showMaskAlone, float darkness);

#endif
