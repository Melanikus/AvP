// gl_picture.h: a picture the OpenGL renderer keeps, made with OpenGL 1.1's calls only. Written 2026-12-15 for the AvP port (the R_ texture calls in GL).
//
// WHAT IT IS. The game makes its pictures through renderer.h (R_CreateTexture and the rest), writes their bytes by locking them, and hands them back to the
// renderer to draw with. This is what the OpenGL renderer keeps for one of them: the bytes the game writes (in Direct3D's order, which the game's own code
// writes in: blue, green, red, alpha for 32 bits a pixel), and the OpenGL texture they are sent to when the game unlocks them. It knows nothing of the game's
// own types, so a test can try it on its own (tests/gl_picture_test.cpp).
//
// CORE PROFILE 3.3, and only what OpenGL 1.1 already had: glGenTextures, glBindTexture, glTexImage2D, glTexSubImage2D, glTexParameteri(v), glDeleteTextures and the ones that ask. No luminance
// format (a grey is GL_R8 with a swizzle), no clamp (GL_CLAMP_TO_EDGE), no texture environment. A size has to be a power of two there, so
// a picture is made at the next power of two that holds what was asked for, and says so (RealWidth, RealHeight), as Direct3D's does when a card wants it. The
// three formats the game uses: 32 bits (blue, green, red, alpha), 16 bits (alpha 1, red 5, green 5, blue 5; sent as 32) and 8 bits (one grey, sent as one red that samples as grey).
//
// WHAT COMES IN IS CHECKED (Tao 3). The sizes, the bits and the number of smaller copies come from the level's own files. Each is held to a range before
// anything is made, and the whole of what it would take is worked out in 64 bits and held to a sum, so no number from a file can make a picture that does
// not fit, or one that is not what it said. A picture that can't be made says why, and nothing is left half made.
//
// NEEDS A CONTEXT. Every call is made with an OpenGL context current on the calling thread (the game's main thread).

#ifndef GL_PICTURE_H
#define GL_PICTURE_H

#include <stdint.h>
#include <string>

struct GLPicture;

// The most a side of a picture may be, the most smaller copies it may have, and the most memory (all its copies, in the game's byte order) it may take
static const uint32_t kGLPictureMostSide = 16384;
static const uint32_t kGLPictureMostLevels = 15;
static const uint64_t kGLPictureMostBytes = 512ull * 1024 * 1024;

// Makes a picture of width x height at 8, 16 or 32 bits a pixel with levels copies (1 is the picture alone). Its sides are rounded up to a power of two unless
// exactSize is true, which refuses a size that isn't one (a relief map, whose copies are written as they are). Every byte starts at 0. Gives back 0 and says
// why in *why when it can't be made.
GLPicture *GLPicture_Make(uint32_t width, uint32_t height, uint32_t bitsPerPixel, uint32_t levels, bool exactSize, std::string *why);

// Lets it go: the OpenGL texture and the bytes. Safe with 0.
void GLPicture_Free(GLPicture *picture);

// The OpenGL texture's name, to bind it with. 0 for no picture.
uint32_t GLPicture_Name(const GLPicture *picture);

// What was really made: the sides it has, and how many bits a pixel
uint32_t GLPicture_RealWidth(const GLPicture *picture);
uint32_t GLPicture_RealHeight(const GLPicture *picture);
uint32_t GLPicture_Levels(const GLPicture *picture);

// The bytes of one copy (0 is the picture), to write, and the bytes from one row to the next. False for a copy it hasn't, or one locked already.
bool GLPicture_Lock(GLPicture *picture, uint32_t level, uint8_t **data, uint32_t *pitch);

// Sends the locked copy's bytes to OpenGL. False if that copy wasn't locked, or OpenGL refused them. A picture's size, format and number of copies never change
// after it is made, so the bytes are written into the texture OpenGL already has (glTexSubImage2D) and it is not made again (glTexImage2D is for GLPicture_Make
// alone). changed = false is for a copy that was only read: it is let go, and nothing is sent.
bool GLPicture_Unlock(GLPicture *picture, uint32_t level, bool changed = true);

#endif
