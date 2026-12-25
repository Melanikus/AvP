// screen_save_gl.h: with OpenGL, what is on the screen now, saved as a PNG file. Written 2026-12-18 for the AvP port.
//
// WHO SAVES WITH IT. Two parts of the game save the whole screen. The picture asked for at a frame (-dev -renderscreenat, -renderscreenevery:
// render_gl_compare.cpp), which is a developer's tool of the game's own and needs no run of the run tool; and the run tool, for a run's pictures (hudson.cpp
// SaveTheScreen). Until 2026-12-18 the saving was written in hudson.cpp only, and the picture at a frame called the run tool for it: so with OpenGL a
// developer's tool ran the run tool's code without a run, which tools/check-hudson-asleep.ps1 (rule 4) rightly refuses. Direct3D 9's picture at a frame never
// did (render_compare.cpp saves it on its own). So the saving moved here, into the game's own code, and both call it.
//
// HOW. The back buffer as it is now, the frame the game has drawn so far, read the way a film's frame is (platform_gl_readback.h), made into a PNG by our
// own writer (png_write.h), and written as a new file, never through a link (plain_write.h). With no window there is no picture of one.
//
// Only the builds with no Direct3D 9 (OpenGL, and the program with no screen) include this: Direct3D 9 reads its own back buffer.

#ifndef SCREEN_SAVE_GL_H
#define SCREEN_SAVE_GL_H

#include "platform_gl.h"            // PlatformGL_IsReady, PlatformGL_Size: whether there is a window with a context to read a frame from
#include "platform_gl_readback.h"   // PlatformGL_ReadFrame: the frame OpenGL has drawn
#include "plain_write.h"            // PlainWrite_WriteWholeFile: a new file, never written through a link
#include "png_write.h"              // PngWrite_Encode: a picture made into a PNG file's bytes, with no library

#include <stdint.h>
#include <string>
#include <vector>

// Saves the screen as it is now in a PNG file at this path (the whole path, its folder already made). True when it was saved. When it wasn't, *why says
// what went wrong in a few words for the caller's log, or is left empty when there was simply no picture to take (no window, or OpenGL gave none).
inline bool ScreenSaveGL_ToFile(std::string const &path, std::string *why)
{
	int width = 0;
	int height = 0;

	why->clear();

	// A side past what a PNG of ours may have (png_write.h) is refused before any memory is taken for it, as the screenshot does (render_gl_screen.cpp)
	if (!PlatformGL_IsReady() || !PlatformGL_Size(&width, &height) || width < 1 || height < 1 || width > (int)kPngWriteMostSide ||
		height > (int)kPngWriteMostSide)
	{
		return false;
	}

	std::vector<uint8_t> frame;
	std::vector<uint8_t> png;

	try
	{
		frame.resize((size_t)width * height * 4);
	}
	catch (...)
	{
		return false;
	}

	if (!PlatformGL_ReadFrame(width, height, &frame[0]))
	{
		return false;
	}

	const char *encodeWhy = 0;

	if (!PngWrite_Encode(&frame[0], (uint32_t)width, (uint32_t)height, (size_t)width * 4, &png, &encodeWhy))
	{
		*why = std::string("no picture: ") + (encodeWhy ? encodeWhy : "it can't be made");
		return false;
	}

	std::string writeWhy;

	if (!PlainWrite_WriteWholeFile(path, &png[0], png.size(), &writeWhy))
	{
		*why = "couldn't write " + path + ": " + writeWhy;
		return false;
	}

	return true;
}

#endif
