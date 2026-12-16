// render_gl_passes.h: what a pass drawn with OpenGL sets on the renderer itself, as Direct3D 9's passes set them on the card. Written 2026-12-15
// for the AvP port.
//
// WHY. The game's whole-screen passes (the per-pixel lights in pixel_lights.cpp, and the like) talk to Direct3D 9 in two ways that the rest of
// the game doesn't:
// - They set a shader's numbers by Direct3D's REGISTER number (SetPixelShaderConstantF(25, ...)), not by the constant's place among the shader's
//   names. A register belongs to the card, not to one shader: a number set once is read by every shader that has a constant there, until it is
//   set again (pixel_lights.cpp sets c200 and c26-c27 once, then draws with several shaders). render_gl.cpp keeps the registers the same way, one
//   set for vertex shaders and one for pixel shaders, and a GLSL uniform that says its register in a comment (THE RULES FOR A GLSL FILE, in
//   render_gl.cpp) reads them.
// - They set a picture on a stage that is not one of the game's pictures: a picture the frame drew into (render_gl_targets.h). Here that is an
//   OpenGL texture, and it is read in place of the game's picture on that stage until it is taken off.
#ifndef RENDER_GL_PASSES_H
#define RENDER_GL_PASSES_H

#include <stdint.h>

// Sets count registers of 4 numbers each, from register first on, as Direct3D 9's SetVertexShaderConstantF and SetPixelShaderConstantF do.
// False, and nothing changed, for registers past Direct3D 9's own (256 for vertex shaders, 224 for pixel shaders) or no numbers.
bool RenderGL_SetVertexRegisters(uint32_t first, const float *values, uint32_t count);
bool RenderGL_SetPixelRegisters(uint32_t first, const float *values, uint32_t count);

// The same for the int registers a loop counts by, 4 ints each, as SetVertexShaderConstantI and SetPixelShaderConstantI do (a loop's are its
// count, where it starts, and its step; a GLSL "int" reads the first). False, and nothing changed, past Direct3D 9's 16 or with no numbers.
bool RenderGL_SetVertexIntRegisters(uint32_t first, const int *values, uint32_t count);
bool RenderGL_SetPixelIntRegisters(uint32_t first, const int *values, uint32_t count);

// Reads this OpenGL texture on a stage, from the next draw on, in place of the game's own picture there: smooth or point sampled, clamped at its
// edges or repeated. False, and nothing changed, for a stage the renderer hasn't got (16: 0 to 15; a stage past the game's own 8 reads only a
// picture set here). picture 0 reads as no picture.
bool RenderGL_SetStagePicture(uint32_t stage, unsigned int picture, bool smooth, bool clamped);

// The same, with the picture repeated across and held at its top and bottom edges (Direct3D's ADDRESSU WRAP with ADDRESSV CLAMP: a black hole's
// gas, round its disc and across it; a sky body and its clouds, round its globe). Added 2026-12-15 for the AvP port.
bool RenderGL_SetStagePictureHeldDown(uint32_t stage, unsigned int picture, bool smooth);

// The same, smooth, read through the picture's smaller copies, blended (Direct3D's MIPFILTER LINEAR): a sky body's picture and its clouds'. Added
// 2026-12-15 for the AvP port.
bool RenderGL_SetStagePictureHeldDownWithCopies(uint32_t stage, unsigned int picture);

// The game's own picture on this stage is read through its smaller copies, blended (Direct3D's MIPFILTER_LINEAR), from the next draw on, smooth or point sampled as the stage's filtering says;
// false puts it back to the biggest copy only, as every stage starts. Only for a picture that has all its copies down to one texel (a relief map).
void RenderGL_SetStageReadsSmallerCopies(uint32_t stage, bool on);

// The stage reads the game's own picture again (R_StraightTakePictureOff does this too, and every frame starts with no stage taken over)
void RenderGL_TakeStagePictureOff(uint32_t stage);

// Every stage reads the game's own picture again
void RenderGL_TakeEveryStagePictureOff();

#endif   // RENDER_GL_PASSES_H
