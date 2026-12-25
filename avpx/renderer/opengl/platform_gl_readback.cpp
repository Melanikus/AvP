// platform_gl_readback.cpp: see platform_gl_readback.h. Written 2026-12-15 for the AvP port.

#ifdef _WIN32
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>

#include "platform_gl.h"
#include "platform_gl_readback.h"

#include <new>
#include <vector>

// Reads the window's back buffer into out (width x height x 4 bytes: blue, green, red, 255, top row first). False, with nothing written, when there is no window with a context, the window is not width x height now, or OpenGL refuses.
bool PlatformGL_ReadFrame(int width, int height, uint8_t *out)
{
	int windowWidth = 0;
	int windowHeight = 0;

	if (!out || width <= 0 || height <= 0 || !PlatformGL_IsReady() || !PlatformGL_Size(&windowWidth, &windowHeight) || windowWidth != width || windowHeight != height)
	{
		return false;
	}

	std::vector<uint8_t> read;

	try
	{
		read.resize((size_t)width * height * 4);
	}
	catch (const std::bad_alloc &)
	{
		return false;
	}

	// the buffer OpenGL reads and the row alignment are put back after, so a drawing that has set them is not upset
	GLint readBefore = GL_BACK;
	GLint alignmentBefore = 4;

	glGetIntegerv(GL_READ_BUFFER, &readBefore);
	glGetIntegerv(GL_PACK_ALIGNMENT, &alignmentBefore);
	glReadBuffer(GL_BACK);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, &read[0]);

	bool const read_ok = glGetError() == GL_NO_ERROR;

	glPixelStorei(GL_PACK_ALIGNMENT, alignmentBefore);
	glReadBuffer((GLenum)readBefore);

	if (!read_ok)
	{
		return false;
	}

	// OpenGL's rows run from the bottom, and its pixels are red, green, blue, alpha: the film wants the top row first and blue, green, red
	for (int row = 0; row < height; row++)
	{
		const uint8_t *from = &read[(size_t)(height - 1 - row) * width * 4];
		uint8_t *to = out + (size_t)row * width * 4;

		for (int pixel = 0; pixel < width; pixel++)
		{
			to[0] = from[2];
			to[1] = from[1];
			to[2] = from[0];
			to[3] = 255;
			from += 4;
			to += 4;
		}
	}

	return true;
}
