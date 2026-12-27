// render_gl_textures.h: what the OpenGL renderer's pictures give to the rest of it. Written 2026-12-15 for the AvP port (the R_ texture calls in GL).
//
// The game makes, writes and sets its pictures through renderer.h (R_CreateTexture, R_LockTexture, R_SetTexture and the rest: render_gl_textures.cpp answers
// them for OpenGL, in the picture of gl_picture.h). The renderer that draws needs one more thing: which OpenGL texture a picture is, to bind it as it draws.

#ifndef RENDER_GL_TEXTURES_H
#define RENDER_GL_TEXTURES_H

#include <stdint.h>

#include "renderer.h"

// The OpenGL texture's name of a picture the texture manager holds, or 0 for no picture (a number that isn't one, a picture that was never made, or one let go).
unsigned int RenderGL_PictureName(texID_t picture);

// The picture the game last set on a stage with R_SetTexture or R_StraightSetPicture, and how it wraps: the texture's name (0 for none) and whether it is clamped
// (the other is repeated). Only stage 0 reaches OpenGL 1.1's fixed pipeline; the others are kept for the renderer that has more.
unsigned int RenderGL_StagePictureName(uint32_t stage);
// Whether the picture last set on a stage is clamped at its edges (true) or repeated (false)
bool RenderGL_StageIsClamped(uint32_t stage);

// The level editor's plain picture (R_SetPlainPicture) given back: the renderer's end calls it with the OpenGL context still there
void RenderGL_ReleasePlainPicture();

#endif
