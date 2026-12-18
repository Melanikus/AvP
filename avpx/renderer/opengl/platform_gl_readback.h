// platform_gl_readback.h: reading back the frame OpenGL has drawn, for a film. Written 2026-12-15 for the AvP port.
//
// The Linux game films itself (avpx/platform/linux/hudson_film_raw_posix.cpp). Each filmed frame is read from the window's back buffer, after the game has drawn it and
// before the buffers are swapped (the back buffer is whatever the driver likes once they are), with OpenGL 1.1's glReadPixels and nothing else. It is
// given back as hudson_video_writer.h wants a picture: four bytes a pixel, blue, green, red, one byte not used, the top row first, rows width x 4 bytes apart.
// Like platform_gl.h, only the game's main thread asks.

#ifndef PLATFORM_GL_READBACK_H
#define PLATFORM_GL_READBACK_H

#include <stdint.h>

// Reads the whole window's picture into out, which has room for width x height x 4 bytes. False, with nothing written, when there is no window with a
// context, the window is not width x height pixels now (a film is the size it started at), or OpenGL refuses.
bool PlatformGL_ReadFrame(int width, int height, uint8_t *out);

#endif
