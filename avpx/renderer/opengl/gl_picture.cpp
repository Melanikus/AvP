// gl_picture.cpp: see gl_picture.h. Written 2026-12-15 for the AvP port (the R_ texture calls in GL).

#ifdef _WIN32
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>

#include "gl_picture.h"
#include "render_gl_binds.h"   // RenderGL_ForgetTheBinds: a let-go picture may be bound in the renderer's memory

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
#ifndef GL_NUM_EXTENSIONS   // OpenGL 3.0's: how many extensions the context has, each then asked for by its number (glGetStringi)
#define GL_NUM_EXTENSIONS 0x821D
#endif
#ifndef GL_COMPRESSED_RGBA_S3TC_DXT5_EXT   // GL_EXT_texture_compression_s3tc's DXT5
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif
#ifndef APIENTRY   // a system whose GL/gl.h names no APIENTRY calls OpenGL the plain C way
#define APIENTRY
#endif

#include <string.h>
#include <new>
#include <vector>

#include "platform_gl.h"   // PlatformGL_ProcAddress: the three calls a DXT5 picture needs that OpenGL 1.1 hasn't got

// Those three calls' types: glCompressedTexImage2D and glCompressedTexSubImage2D (OpenGL 1.3) send DXT5's blocks as they are, glGetStringi (OpenGL 3.0)
// names the context's extensions one by one
typedef void (APIENTRY *Dxt5ImageCall)(GLenum target, GLint level, GLenum format, GLsizei width, GLsizei height, GLint border, GLsizei bytes, const void *data);
// The card's call that sends part of one DXT5 copy as it is (glCompressedTexSubImage2D)
typedef void (APIENTRY *Dxt5SubImageCall)(GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLsizei bytes, const void *data);
// The card's call that names one of the context's extensions by its number (glGetStringi)
typedef const GLubyte *(APIENTRY *ExtensionNameCall)(GLenum name, GLuint index);

// One picture the renderer keeps: the bytes the game writes, the OpenGL texture they are sent to, and which copies the game has locked right now
struct GLPicture
{
	GLuint name;
	uint32_t realWidth, realHeight;
	uint32_t bitsPerPixel;
	std::vector<std::vector<uint8_t> > levels;   // each copy's bytes, in the game's order
	std::vector<bool> locked;                      // which copies the game has locked
	bool dxt5;                                     // the bytes are DXT5's blocks (GLPicture_MakeDxt5); bitsPerPixel is then 0
	Dxt5ImageCall dxt5Image;                       // the card's two calls that take DXT5 as it is, when it does; both 0 when each copy is sent unpacked
	Dxt5SubImageCall dxt5SubImage;
	// A picture starts with no texture, no size, no bytes and no card calls; GLPicture_Make fills them in
	GLPicture() : name(0), realWidth(0), realHeight(0), bitsPerPixel(0), dxt5(false), dxt5Image(0), dxt5SubImage(0) {}
};

// Small helpers for the sizes of a picture, used only in this file
namespace
{
	// The smallest power of two that is at least value (1 for 0)
	uint32_t NextPowerOfTwo(uint32_t value)
	{
		uint32_t made = 1;

		while (made < value)
		{
			made <<= 1;
		}

		return made;
	}

	// True when value is 1, 2, 4, 8 ... and false for 0 and for any other number
	bool IsPowerOfTwo(uint32_t value)
	{
		return value != 0 && (value & (value - 1)) == 0;
	}

	// The side of one smaller copy: the real side halved level times, never below 1
	uint32_t SideOfLevel(uint32_t real, uint32_t level)
	{
		uint32_t const side = real >> level;

		return side ? side : 1;
	}

	// Writes words into *why when the caller gave a place for it, so a refusal can say what it was
	void Say(std::string *why, const std::string &words)
	{
		if (why)
		{
			*why = words;
		}
	}

	// DXT5 keeps a picture in blocks of 4 x 4 pixels, 16 bytes a block: a copy smaller than 4 across or down is still one block across or down
	uint32_t Dxt5BlocksAcross(uint32_t side)
	{
		return (side + 3) / 4;
	}

	// The bytes of one DXT5 copy of width x height: its rows and columns of blocks, 16 bytes each
	uint64_t Dxt5Bytes(uint32_t width, uint32_t height)
	{
		return (uint64_t)Dxt5BlocksAcross(width) * Dxt5BlocksAcross(height) * 16;
	}

	// One DXT5 block unpacked to its 16 pixels (red, green, blue, alpha; a row of 4, then the next). Its first 8 bytes are its alpha: two alphas, then a choice
	// of 3 bits for each pixel among them and the ones between (six between when the first is above the second; otherwise four, then 0 and 255). Its last 8
	// are its colour: two colours of 16 bits (red 5, green 6, blue 5), widened to 8 bits as a card widens them (the top bits copied into the bottom), then a
	// choice of 2 bits for each pixel among them and the two a third and two thirds of the way from the first to the second. DXT5 always takes those four,
	// whichever of the two is larger (the extension's rule; the game's own planet files are made so either reading gives the same: tools/rimpng/planet_maker.h).
	void UnpackDxt5Block(const uint8_t *block, uint8_t (*pixels)[4])
	{
		uint32_t const alpha0 = block[0], alpha1 = block[1];
		uint32_t alphas[8] = { alpha0, alpha1, 0, 0, 0, 0, 0, 0 };

		if (alpha0 > alpha1)
		{
			for (uint32_t place = 2; place < 8; place++)
			{
				alphas[place] = ((8 - place) * alpha0 + (place - 1) * alpha1) / 7;
			}
		}
		else
		{
			for (uint32_t place = 2; place < 6; place++)
			{
				alphas[place] = ((6 - place) * alpha0 + (place - 1) * alpha1) / 5;
			}

			alphas[6] = 0;
			alphas[7] = 255;
		}

		uint64_t alphaChoices = 0;

		for (int at = 0; at < 6; at++)
		{
			alphaChoices |= (uint64_t)block[2 + at] << (8 * at);
		}

		uint32_t colours[4][3];

		for (int which = 0; which < 2; which++)
		{
			uint32_t const colour = block[8 + 2 * which] | ((uint32_t)block[9 + 2 * which] << 8);
			uint32_t const red = (colour >> 11) & 31, green = (colour >> 5) & 63, blue = colour & 31;

			colours[which][0] = (red << 3) | (red >> 2);
			colours[which][1] = (green << 2) | (green >> 4);
			colours[which][2] = (blue << 3) | (blue >> 2);
		}

		for (int channel = 0; channel < 3; channel++)
		{
			colours[2][channel] = (2 * colours[0][channel] + colours[1][channel]) / 3;
			colours[3][channel] = (colours[0][channel] + 2 * colours[1][channel]) / 3;
		}

		uint32_t const colourChoices = block[12] | ((uint32_t)block[13] << 8) | ((uint32_t)block[14] << 16) | ((uint32_t)block[15] << 24);

		for (uint32_t pixel = 0; pixel < 16; pixel++)
		{
			uint32_t const *const colour = colours[(colourChoices >> (2 * pixel)) & 3];

			pixels[pixel][0] = (uint8_t)colour[0];
			pixels[pixel][1] = (uint8_t)colour[1];
			pixels[pixel][2] = (uint8_t)colour[2];
			pixels[pixel][3] = (uint8_t)alphas[(alphaChoices >> (3 * pixel)) & 7];
		}
	}

	// A copy's blocks unpacked to width x height pixels of 32 bits, red, green, blue, alpha, as OpenGL is given them. The blocks are the picture's own bytes,
	// made for this copy's size; they are checked to be exactly that long before one is read (Tao 3: a planet file's numbers made them). Only the pixels inside
	// the copy are written: of a block past its edge (in a copy 2 x 1), the part inside. False, with nothing unpacked, when the length is wrong.
	bool UnpackDxt5(const std::vector<uint8_t> &blocks, uint32_t width, uint32_t height, std::vector<uint8_t> &pixels)
	{
		if ((uint64_t)blocks.size() != Dxt5Bytes(width, height))
		{
			return false;
		}

		pixels.assign((size_t)width * height * 4, 0);

		uint32_t const across = Dxt5BlocksAcross(width), down = Dxt5BlocksAcross(height);
		uint8_t unpacked[16][4];

		for (uint32_t blockY = 0; blockY < down; blockY++)
		{
			for (uint32_t blockX = 0; blockX < across; blockX++)
			{
				UnpackDxt5Block(&blocks[((size_t)blockY * across + blockX) * 16], unpacked);

				for (uint32_t pixel = 0; pixel < 16; pixel++)
				{
					uint32_t const x = blockX * 4 + pixel % 4, y = blockY * 4 + pixel / 4;

					if (x < width && y < height)
					{
						memcpy(&pixels[((size_t)y * width + x) * 4], unpacked[pixel], 4);
					}
				}
			}
		}

		return true;
	}

	// Whether this context takes DXT5 as it is: GL_EXT_texture_compression_s3tc among its extensions, and the two calls that send it found. Asked as each
	// DXT5 picture is made, so a picture made on a new context asks that one. A context older than OpenGL 3.0 has no count of its extensions (asking is an
	// error, cleared here): none is read, and each copy is unpacked. Both calls are 0 when it doesn't.
	void FindTheDxt5Calls(GLPicture *picture)
	{
		picture->dxt5Image = 0;
		picture->dxt5SubImage = 0;

		ExtensionNameCall const extensionName = reinterpret_cast<ExtensionNameCall>(PlatformGL_ProcAddress("glGetStringi"));
		GLint count = 0;

		glGetIntegerv(GL_NUM_EXTENSIONS, &count);

		while (glGetError() != GL_NO_ERROR)
		{
			// an older context's answer to the count, cleared: count stays 0
		}

		bool takesDxt5 = false;

		for (GLint index = 0; extensionName && index < count && !takesDxt5; index++)
		{
			const GLubyte *const extension = extensionName(GL_EXTENSIONS, (GLuint)index);

			takesDxt5 = extension && strcmp(reinterpret_cast<const char *>(extension), "GL_EXT_texture_compression_s3tc") == 0;
		}

		if (takesDxt5)
		{
			Dxt5ImageCall const image = reinterpret_cast<Dxt5ImageCall>(PlatformGL_ProcAddress("glCompressedTexImage2D"));
			Dxt5SubImageCall const subImage = reinterpret_cast<Dxt5SubImageCall>(PlatformGL_ProcAddress("glCompressedTexSubImage2D"));

			if (image && subImage)
			{
				picture->dxt5Image = image;
				picture->dxt5SubImage = subImage;
			}
		}
	}

	// Sends one copy of a DXT5 picture, as Send does any other: its blocks as they are when the card takes DXT5, or unpacked to 32 bits a pixel when it
	// doesn't. The texture binding and the row alignment OpenGL had are put back. False when OpenGL refuses it, or there is no memory to unpack it in.
	bool SendDxt5(GLPicture *picture, uint32_t level, bool makeStorage)
	{
		uint32_t const width = SideOfLevel(picture->realWidth, level), height = SideOfLevel(picture->realHeight, level);
		std::vector<uint8_t> const &blocks = picture->levels[level];
		std::vector<uint8_t> pixels;

		if (!picture->dxt5Image)
		{
			try
			{
				if (!UnpackDxt5(blocks, width, height, pixels))
				{
					return false;
				}
			}
			catch (const std::bad_alloc &)
			{
				return false;
			}
		}

		GLint boundBefore = 0;
		GLint alignmentBefore = 4;

		glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundBefore);
		glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignmentBefore);
		glBindTexture(GL_TEXTURE_2D, picture->name);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

		if (picture->dxt5Image && makeStorage)
		{
			picture->dxt5Image(GL_TEXTURE_2D, (GLint)level, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, (GLsizei)width, (GLsizei)height, 0, (GLsizei)blocks.size(), &blocks[0]);
		}
		else if (picture->dxt5Image)
		{
			picture->dxt5SubImage(GL_TEXTURE_2D, (GLint)level, 0, 0, (GLsizei)width, (GLsizei)height, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, (GLsizei)blocks.size(), &blocks[0]);
		}
		else if (makeStorage)
		{
			glTexImage2D(GL_TEXTURE_2D, (GLint)level, GL_RGBA8, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
		}
		else
		{
			glTexSubImage2D(GL_TEXTURE_2D, (GLint)level, 0, 0, (GLsizei)width, (GLsizei)height, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
		}

		bool const sentOk = glGetError() == GL_NO_ERROR;

		glPixelStorei(GL_UNPACK_ALIGNMENT, alignmentBefore);
		glBindTexture(GL_TEXTURE_2D, (GLuint)boundBefore);
		return sentOk;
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
		if (picture->dxt5)
		{
			return SendDxt5(picture, level, makeStorage);
		}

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

// GLPicture_Make and GLPicture_MakeDxt5 (gl_picture.h): a DXT5 picture is asked for with dxt5 true, bitsPerPixel 0 and exactSize true
static GLPicture *MakePicture(uint32_t width, uint32_t height, uint32_t bitsPerPixel, bool dxt5, uint32_t levels, bool exactSize, std::string *why)
{
	// every number is held to its range before any is used
	if (width < 1 || height < 1 || width > kGLPictureMostSide || height > kGLPictureMostSide)
	{
		Say(why, "a picture " + std::to_string(width) + " x " + std::to_string(height) + " is outside 1 to " + std::to_string(kGLPictureMostSide) + " a side");
		return 0;
	}

	if (!dxt5 && bitsPerPixel != 8 && bitsPerPixel != 16 && bitsPerPixel != 32)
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

	// the whole of it, in 64 bits (a DXT5 picture at the 32 bits a pixel it takes unpacked, which is more than its blocks)
	uint64_t total = 0;

	for (uint32_t level = 0; level < levels; level++)
	{
		total += (uint64_t)SideOfLevel(realWidth, level) * SideOfLevel(realHeight, level) * (dxt5 ? 4 : bitsPerPixel / 8);
	}

	if (total > kGLPictureMostBytes)
	{
		Say(why, "a picture of " + std::to_string(realWidth) + " x " + std::to_string(realHeight) + " at " + (dxt5 ? std::string("DXT5") : std::to_string(bitsPerPixel) + " bits")
			+ " would take more than " + std::to_string(kGLPictureMostBytes / (1024 * 1024)) + " MB");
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
	picture->dxt5 = dxt5;

	try
	{
		picture->levels.resize(levels);
		picture->locked.assign(levels, false);

		for (uint32_t level = 0; level < levels; level++)
		{
			uint32_t const levelWidth = SideOfLevel(realWidth, level), levelHeight = SideOfLevel(realHeight, level);

			picture->levels[level].assign(dxt5 ? (size_t)Dxt5Bytes(levelWidth, levelHeight) : (size_t)levelWidth * levelHeight * (bitsPerPixel / 8), 0);
		}
	}
	catch (const std::bad_alloc &)
	{
		delete picture;
		Say(why, "no memory for the picture's bytes");
		return 0;
	}

	// a DXT5 picture asks the context whether it takes DXT5 as it is, before anything is sent
	if (dxt5)
	{
		FindTheDxt5Calls(picture);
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
		RenderGL_ForgetTheBinds();   // the name may be bound, and OpenGL gives it to the next picture
		glDeleteTextures(1, &picture->name);
		delete picture;
		Say(why, "OpenGL refused the picture's size");
		return 0;
	}

	return picture;
}

// Makes an 8, 16 or 32 bit picture. Its sides are held to a range and rounded up to a power of two unless exactSize; gives back 0 and the reason in *why when it cannot be made.
GLPicture *GLPicture_Make(uint32_t width, uint32_t height, uint32_t bitsPerPixel, uint32_t levels, bool exactSize, std::string *why)
{
	return MakePicture(width, height, bitsPerPixel, false, levels, exactSize, why);
}

// Makes a DXT5 picture of width x height (both a power of two) with levels copies, for a planet's or a moon's picture. Gives back 0 and the reason in *why when it cannot be made.
GLPicture *GLPicture_MakeDxt5(uint32_t width, uint32_t height, uint32_t levels, std::string *why)
{
	return MakePicture(width, height, 0, true, levels, true, why);
}

// True when the card holds this picture as DXT5 blocks; false when each copy was unpacked to 32 bits for it, and for any other picture
bool GLPicture_KeptAsDxt5(const GLPicture *picture)
{
	return picture && picture->dxt5 && picture->dxt5Image;
}

// Lets the picture go: its OpenGL texture (after the renderer forgets what it had bound) and its bytes. Safe with 0.
void GLPicture_Free(GLPicture *picture)
{
	if (!picture)
	{
		return;
	}

	if (picture->name)
	{
		RenderGL_ForgetTheBinds();   // the name may be bound, and OpenGL gives it to the next picture
		glDeleteTextures(1, &picture->name);
	}

	delete picture;
}

// The OpenGL texture's name to bind; 0 when there is no picture
uint32_t GLPicture_Name(const GLPicture *picture)
{
	return picture ? picture->name : 0;
}

// The width the picture really has after rounding up; 0 when there is no picture
uint32_t GLPicture_RealWidth(const GLPicture *picture)
{
	return picture ? picture->realWidth : 0;
}

// The height the picture really has after rounding up; 0 when there is no picture
uint32_t GLPicture_RealHeight(const GLPicture *picture)
{
	return picture ? picture->realHeight : 0;
}

// How many copies the picture has (1 is the picture alone); 0 when there is no picture
uint32_t GLPicture_Levels(const GLPicture *picture)
{
	return picture ? (uint32_t)picture->levels.size() : 0;
}

// Opens one copy for writing: gives its bytes and the bytes from one row to the next. False for a copy it does not have, or one already open.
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
	// a DXT5 copy's rows are rows of blocks, 16 bytes a block, as Direct3D gives them
	*pitch = picture->dxt5 ? Dxt5BlocksAcross(SideOfLevel(picture->realWidth, level)) * 16 : SideOfLevel(picture->realWidth, level) * (picture->bitsPerPixel / 8);
	return true;
}

// Closes a copy and, when it was changed, sends its bytes to the texture. False for a copy that was not open or that OpenGL refused.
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
