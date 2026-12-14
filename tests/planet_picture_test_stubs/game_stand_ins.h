// What planet_picture.cpp needs from the game, made small enough for a test. Written 2026-12-08 for the AvP port.
//
// The compiler puts this ahead of everything else in planet_picture.cpp (/FI in the .args file). These guards are the names the real headers
// check to see if they've been read already, so when planet_picture.cpp asks for the real ones, the compiler skips them, and the test's own
// list of textures takes the graphics card's place (as tests/texture_relief_test_stubs does for texture_relief.cpp).

#ifndef _TextureManager_h_
#define _TextureManager_h_
#define _included_d3_func_h_
#define _renderer_h_

#include <stddef.h>
#include <stdint.h>
#include <string>

typedef size_t texID_t;

extern texID_t NO_TEXTURE;
extern texID_t MISSING_TEXTURE;

texID_t Tex_CreateDxt5WithCopies(const std::string &textureName, uint32_t width, uint32_t height, uint32_t levels);
bool Tex_LockCopy(texID_t textureID, uint32_t level, uint8_t **data, uint32_t *pitch);
bool Tex_UnlockCopy(texID_t textureID, uint32_t level);
void Tex_Release(texID_t textureID);

#endif

#ifndef LOGSTRING_H
#define LOGSTRING_H
#include <string>
void LogString(const std::string &text);
#endif
