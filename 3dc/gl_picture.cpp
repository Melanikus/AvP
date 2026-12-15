// gl_picture.cpp: see gl_picture.h. Written 2026-12-15 for the AvP port (the R_ texture calls in GL).

#ifdef _WIN32
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>

#include "gl_picture.h"

// The names a core profile context uses that Windows' own GL/gl.h (OpenGL 1.1) doesn't have; the same numbers every system's gl.h gives them
#ifndef GL_R8
#define GL_R8 0x8229
#endif
#ifndef GL_RED
#define GL_RED 0x1903
#endif
#ifndef GL_TEXTURE_SWIZZLE_R
#define GL_TEXTURE_SWIZZLE_R 0x8E42
#define GL_TEXTURE_SWIZZLE_G 0x8E43
#define GL_TEXTURE_SWIZZLE_B 0x8E44
#define GL_TEXTURE_SWIZZLE_A 0x8E45
#define GL_TEXTURE_SWIZZLE_RGBA 0x8E46
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_TEXTURE_MAX_LEVEL   // OpenGL 1.2's: Windows' own GL/gl.h is 1.1
#define GL_TEXTURE_MAX_LEVEL 0x813D
#endif
#ifndef GL_CONTEXT_PROFILE_MASK
#define GL_CONTEXT_PROFILE_MASK 0x9126
#define GL_CONTEXT_CORE_PROFILE_BIT 0x00000001
#endif

#include <string.h>
#include <new>
#include <vector>

struct GLPicture
{
	GLuint name;
	uint32_t realWidth, realHeight;
	uint32_t bitsPerPixel;
	std::vector<std::vector<uint8_t> > levels;   // each copy's bytes, in the game's order
	std::vector<bool> locked;                      // which copies the game has locked
	GLPicture() : name(0), realWidth(0), realHeight(0), bitsPerPixel(0) {}
};

namespace
{
	uint32_t NextPowerOfTwo(uint32_t value)
	{
		uint32_t made = 1;

		while (made < value)
		{
			made <<= 1;
		}

		return made;
	}

	bool IsPowerOfTwo(uint32_t value)
	{
		return value != 0 && (value & (value - 1)) == 0;
	}

	uint32_t SideOfLevel(uint32_t real, uint32_t level)
	{
		uint32_t const side = real >> level;

		return side ? side : 1;
	}

	void Say(std::string *why, const std::string &words)
	{
		if (why)
		{
			*why = words;
		}
	}

	// The game's bytes for a copy, as OpenGL 1.1 is given them: 32 bits blue, green, red, alpha become red, green, blue, alpha; 16 bits (alpha 1, red 5, green 5,
	// blue 5) become four bytes, each 5 bits spread over 8; 8 bits are sent as they are, as grey
	void ForOpenGL(const std::vector<uint8_t> &from, uint32_t bitsPerPixel, std::vector<uint8_t> &to)
	{
		if (bitsPerPixel == 32)
		{
			to.resize(from.size());

			for (size_t at = 0; at + 3 < from.size(); at += 4)
			{
				to[at] = from[at + 2];
				to[at + 1] = from[at + 1];
				to[at + 2] = from[at];
				to[at + 3] = from[at + 3];
			}
		}
		else if (bitsPerPixel == 16)
		{
			to.resize(from.size() * 2);

			for (size_t pixel = 0; pixel + 1 < from.size(); pixel += 2)
			{
				uint32_t const value = (uint32_t)from[pixel] | ((uint32_t)from[pixel + 1] << 8);
				uint32_t const red = (value >> 10) & 31, green = (value >> 5) & 31, blue = value & 31;

				to[pixel * 2] = (uint8_t)((red << 3) | (red >> 2));
				to[pixel * 2 + 1] = (uint8_t)((green << 3) | (green >> 2));
				to[pixel * 2 + 2] = (uint8_t)((blue << 3) | (blue >> 2));
				to[pixel * 2 + 3] = (value & 0x8000) ? 255 : 0;
			}
		}
		else
		{
			to = from;
		}
	}

	// Sends one copy's bytes. The texture binding and the row alignment OpenGL had are put back, so a drawing that has set them is not upset by a picture being written.
	// makeStorage is true only when the picture is made: it gives the copy its size (glTexImage2D, which makes new storage for the copy every time it is called).
	// Every write after that has the same size and format, so it only fills the storage that is there (glTexSubImage2D), and a film's frame written
	// every frame no longer makes a new picture every frame.
	bool Send(GLPicture *picture, uint32_t level, bool makeStorage)
	{
		GLint boundBefore = 0;
		GLint alignmentBefore = 4;

		glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundBefore);
		glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignmentBefore);
		glBindTexture(GL_TEXTURE_2D, picture->name);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

		std::vector<uint8_t> sent;

		ForOpenGL(picture->levels[level], picture->bitsPerPixel, sent);

		// a core profile context has no luminance format: one grey is one red (GL_R8), which the picture's swizzle (GLPicture_Make) gives out as red, green and blue
		GLenum const format = (picture->bitsPerPixel == 8) ? GL_RED : GL_RGBA;
		GLint const inside = (picture->bitsPerPixel == 8) ? GL_R8 : GL_RGBA8;

		if (makeStorage)
		{
			glTexImage2D(GL_TEXTURE_2D, (GLint)level, inside, (GLsizei)SideOfLevel(picture->realWidth, level), (GLsizei)SideOfLevel(picture->realHeight, level), 0, format,
				GL_UNSIGNED_BYTE, sent.empty() ? 0 : &sent[0]);
		}
		else
		{
			glTexSubImage2D(GL_TEXTURE_2D, (GLint)level, 0, 0, (GLsizei)SideOfLevel(picture->realWidth, level), (GLsizei)SideOfLevel(picture->realHeight, level), format,
				GL_UNSIGNED_BYTE, sent.empty() ? 0 : &sent[0]);
		}

		bool const sentOk = glGetError() == GL_NO_ERROR;

		glPixelStorei(GL_UNPACK_ALIGNMENT, alignmentBefore);
		glBindTexture(GL_TEXTURE_2D, (GLuint)boundBefore);
		return sentOk;
	}
}

GLPicture *GLPicture_Make(uint32_t width, uint32_t height, uint32_t bitsPerPixel, uint32_t levels, bool exactSize, std::string *why)
{
	// every number is held to its range before any is used
	if (width < 1 || height < 1 || width > kGLPictureMostSide || height > kGLPictureMostSide)
	{
		Say(why, "a picture " + std::to_string(width) + " x " + std::to_string(height) + " is outside 1 to " + std::to_string(kGLPictureMostSide) + " a side");
		return 0;
	}

	if (bitsPerPixel != 8 && bitsPerPixel != 16 && bitsPerPixel != 32)
	{
		Say(why, std::to_string(bitsPerPixel) + " bits a pixel is not 8, 16 or 32");
		return 0;
	}

	if (levels < 1 || levels > kGLPictureMostLevels)
	{
		Say(why, std::to_string(levels) + " copies is outside 1 to " + std::to_string(kGLPictureMostLevels));
		return 0;
	}

	if (exactSize && (!IsPowerOfTwo(width) || !IsPowerOfTwo(height)))
	{
		Say(why, "a picture of " + std::to_string(width) + " x " + std::to_string(height) + " with its copies can't be made as it is: OpenGL 1.1 takes powers of two");
		return 0;
	}

	uint32_t const realWidth = NextPowerOfTwo(width);
	uint32_t const realHeight = NextPowerOfTwo(height);

	// no copy is more than the size has halvings for (down to 1 x 1)
	uint32_t halvings = 0;

	while (((realWidth > realHeight ? realWidth : realHeight) >> halvings) > 1)
	{
		halvings++;
	}

	if (levels > halvings + 1)
	{
		Say(why, std::to_string(levels) + " copies is more than a picture of " + std::to_string(realWidth) + " x " + std::to_string(realHeight) + " has");
		return 0;
	}

	GLint mostSide = 0;

	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &mostSide);

	if (mostSide <= 0 || realWidth > (uint32_t)mostSide || realHeight > (uint32_t)mostSide)
	{
		Say(why, "this OpenGL holds pictures to " + std::to_string(mostSide) + " a side, and this one is " + std::to_string(realWidth) + " x " + std::to_string(realHeight));
		return 0;
	}

	// the whole of it, in 64 bits
	uint64_t total = 0;

	for (uint32_t level = 0; level < levels; level++)
	{
		total += (uint64_t)SideOfLevel(realWidth, level) * SideOfLevel(realHeight, level) * (bitsPerPixel / 8);
	}

	if (total > kGLPictureMostBytes)
	{
		Say(why, "a picture of " + std::to_string(realWidth) + " x " + std::to_string(realHeight) + " at " + std::to_string(bitsPerPixel) + " bits would take more than "
			+ std::to_string(kGLPictureMostBytes / (1024 * 1024)) + " MB");
		return 0;
	}

	GLPicture *const picture = new(std::nothrow) GLPicture();

	if (!picture)
	{
		Say(why, "no memory for the picture");
		return 0;
	}

	picture->realWidth = realWidth;
	picture->realHeight = realHeight;
	picture->bitsPerPixel = bitsPerPixel;

	try
	{
		picture->levels.resize(levels);
		picture->locked.assign(levels, false);

		for (uint32_t level = 0; level < levels; level++)
		{
			picture->levels[level].assign((size_t)SideOfLevel(realWidth, level) * SideOfLevel(realHeight, level) * (bitsPerPixel / 8), 0);
		}
	}
	catch (const std::bad_alloc &)
	{
		delete picture;
		Say(why, "no memory for the picture's bytes");
		return 0;
	}

	while (glGetError() != GL_NO_ERROR)
	{
		// OpenGL's own record of an earlier error is cleared, so the answers below are about this picture
	}

	glGenTextures(1, &picture->name);

	if (picture->name == 0)
	{
		delete picture;
		Say(why, "OpenGL gave no texture");
		return 0;
	}

	// the settings a picture of the game's has: bilinear, the smaller copies blended when it has them, repeating
	GLint boundBefore = 0;

	glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundBefore);
	glBindTexture(GL_TEXTURE_2D, picture->name);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);

	// The last copy this picture has. Without it a card counts a chain as whole only if it runs down to one texel, and reads a picture with fewer copies, through
	// its smaller copies, as no picture at all (black): a relief map that is made without copies is read that way (render_gl.cpp, RenderGL_SetStageReadsSmallerCopies).
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, (GLint)levels - 1);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

	// one grey is sampled as red, green and blue all that grey, and fully opaque (as Direct3D's L8 is)
	if (bitsPerPixel == 8)
	{
		GLint const grey[4] = { GL_RED, GL_RED, GL_RED, GL_ONE };

		glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, grey);
	}

	glBindTexture(GL_TEXTURE_2D, (GLuint)boundBefore);

	// every copy is given its size now, all zero, so a picture is whole before the game writes any of it
	bool whole = true;

	for (uint32_t level = 0; level < levels && whole; level++)
	{
		whole = Send(picture, level, true);
	}

	if (!whole)
	{
		glDeleteTextures(1, &picture->name);
		delete picture;
		Say(why, "OpenGL refused the picture's size");
		return 0;
	}

	return picture;
}

void GLPicture_Free(GLPicture *picture)
{
	if (!picture)
	{
		return;
	}

	if (picture->name)
	{
		glDeleteTextures(1, &picture->name);
	}

	delete picture;
}

uint32_t GLPicture_Name(const GLPicture *picture)
{
	return picture ? picture->name : 0;
}

uint32_t GLPicture_RealWidth(const GLPicture *picture)
{
	return picture ? picture->realWidth : 0;
}

uint32_t GLPicture_RealHeight(const GLPicture *picture)
{
	return picture ? picture->realHeight : 0;
}

uint32_t GLPicture_Levels(const GLPicture *picture)
{
	return picture ? (uint32_t)picture->levels.size() : 0;
}

bool GLPicture_Lock(GLPicture *picture, uint32_t level, uint8_t **data, uint32_t *pitch)
{
	if (data)
	{
		*data = 0;
	}

	if (pitch)
	{
		*pitch = 0;
	}

	if (!picture || !data || !pitch || level >= picture->levels.size() || picture->locked[level])
	{
		return false;
	}

	picture->locked[level] = true;
	*data = &picture->levels[level][0];
	*pitch = SideOfLevel(picture->realWidth, level) * (picture->bitsPerPixel / 8);
	return true;
}

bool GLPicture_Unlock(GLPicture *picture, uint32_t level, bool changed)
{
	if (!picture || level >= picture->levels.size() || !picture->locked[level])
	{
		return false;
	}

	picture->locked[level] = false;

	// a copy that was only read has nothing new to send
	return changed ? Send(picture, level, false) : true;
}
