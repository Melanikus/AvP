// The test of the R_ texture calls in OpenGL (avpx/renderer/opengl/render_gl_textures.cpp). Written 2026-12-15 for the AvP port.
//
// WHAT IT'S FOR: the game makes its pictures with R_CreateTexture and the rest, writes their pixels by locking them in Direct3D's byte order, and sets them for
// drawing with R_SetTexture. For OpenGL those calls make OpenGL textures (gl_picture.h); a call that does something different from d3_func.cpp's is a wrong
// picture on the screen. This makes pictures on this machine's own OpenGL, on a window that is never shown, through the game's own calls, and reads each back
// with glGetTexImage: the Texture the game is given says what d3_func.cpp's says (the size asked for, the size made, the bits, the usage), what the game
// writes is what OpenGL holds (blue, green, red, alpha as red, green, blue, alpha), R_SetTexture really binds the picture (and not twice, and not past the
// eighth stage), the wrap the game asks for is the wrap the picture has, a picture from the game's own red, green, blue, alpha bytes is the same colours, the
// menu font's letters are laid where they go with their black see-through, DeRedTexture takes pure red out, a picture with all its smaller copies has each
// copy, a picture in DXT5 is made, and what OpenGL 1.1 can't make (a picture drawn into, a picture from a file, 24 bits, a size outside the range) is refused with a message and
// leaves no texture. And a picture let go is gone from OpenGL.
//
// The texture manager is stood in (the test's own Tex_GetTexture and the rest), so the game's numbers for pictures are the test's.
#include <stdio.h>
#include <string>
#include <vector>

#include "renderer.h"
#include "TextureManager.h"
#include "aw.h"
#include "renderStates.h"
#include "menu_gfx.hpp"
#include "platform_gl.h"
#include "gl_machine.h"   // NOT RUN on a machine with no OpenGL 3
#include "render_gl_textures.h"

#include <GL/gl.h>

// ---- what the game side gives the renderer, stood in
HWND hWndMain = NULL;
texID_t NO_TEXTURE = 0;
texID_t MISSING_TEXTURE = 1;
AVPIndexedFont IntroFont_Light;
bool IsDemoVersion() { return false; }

static std::vector<Texture> manager(16);   // the texture manager's list: a picture's number is its place in it
// The names a core profile context uses that Windows' own GL/gl.h (OpenGL 1.1) doesn't have
#ifndef GL_RED
#define GL_RED 0x1903
#endif
#ifndef GL_TEXTURE_SWIZZLE_R
#define GL_TEXTURE_SWIZZLE_R 0x8E42
#define GL_TEXTURE_SWIZZLE_G 0x8E43
#define GL_TEXTURE_SWIZZLE_B 0x8E44
#define GL_TEXTURE_SWIZZLE_A 0x8E45
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_CONTEXT_PROFILE_MASK
#define GL_CONTEXT_PROFILE_MASK 0x9126
#define GL_CONTEXT_CORE_PROFILE_BIT 0x00000001
#endif

// Whether the context in use is a core profile one: no fixed pipeline, no luminance formats, no GL_CLAMP
static bool TheContextIsCore()
{
	GLint mask = 0;

	glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &mask);
	return glGetError() == GL_NO_ERROR && (mask & GL_CONTEXT_CORE_PROFILE_BIT) != 0;
}

static int errorsSaid = 0;
static std::string lastError;

const r_Texture &Tex_GetTexture(texID_t number) { static r_Texture none = 0; return number < manager.size() ? manager[number].texture : none; }
std::string &Tex_GetName(texID_t number) { static std::string none; return number < manager.size() ? manager[number].name : none; }
void Tex_GetDimensions(texID_t number, uint32_t &width, uint32_t &height) { width = number < manager.size() ? manager[number].width : 0; height = number < manager.size() ? manager[number].height : 0; }
void Con_PrintError(const std::string &words) { errorsSaid++; lastError = words; }
void Con_PrintMessage(const std::string &) {}
void LogString(const std::string &) {}
// The renderer remembers what it has bound (render_gl_binds.h); this test draws nothing, so it has nothing to forget
void RenderGL_ForgetTheBinds() {}
void RenderGL_NoteStageZeroPicture(unsigned int) {}
// The level editor's plain picture is put on a stage as a picture the renderer holds itself, and taken off again (render_gl_textures.cpp calls these two; render_gl.cpp makes them). This test links
// no renderer, so they are stood in, and they RECORD their calls: the check at the end of main reads which were made, and in what order
struct StagePictureCall
{
	char what;   // 'S': set on the stage, 'T': taken off it
	uint32_t stage;
	unsigned int picture;
	bool smooth;
	bool clamped;
};

static std::vector<StagePictureCall> stagePictureCalls;

bool RenderGL_SetStagePicture(uint32_t stage, unsigned int picture, bool smooth, bool clamped)
{
	StagePictureCall const call = { 'S', stage, picture, smooth, clamped };

	stagePictureCalls.push_back(call);
	return true;
}

void RenderGL_TakeStagePictureOff(uint32_t stage)
{
	StagePictureCall const call = { 'T', stage, 0, false, false };

	stagePictureCalls.push_back(call);
}
void LogErrorString(const std::string &) {}
bool FrameTiming_TextureIsNew(uint32_t) { return false; }
void FrameTiming_NoteNewTexture(const char *, uint32_t) {}

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

static uint8_t Pattern(uint32_t x, uint32_t y, uint32_t channel, uint32_t seed)
{
	return (uint8_t)((x * 7 + y * 13 + channel * 29 + seed * 53 + 5) & 0xFF);
}

static std::vector<uint8_t> ReadBack(texID_t number, int level, int width, int height)
{
	std::vector<uint8_t> bytes((size_t)width * height * 4, 0xEE);

	glBindTexture(GL_TEXTURE_2D, RenderGL_PictureName(number));
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glGetTexImage(GL_TEXTURE_2D, level, GL_RGBA, GL_UNSIGNED_BYTE, &bytes[0]);
	return bytes;
}

int main()
{
	printf("The R_ texture calls in OpenGL\n");

	hWndMain = CreateWindowExA(0, "STATIC", "render_gl_textures_test", WS_POPUP, 0, 0, 64, 64, NULL, NULL, GetModuleHandleA(NULL), NULL);

	// A machine whose own OpenGL is below 3.0 (GitHub's Windows runners have no graphics card) cannot give the game's core 3.3 context, and every check here draws into one: the test
	// says so in one line and does not fail: ONLY when the context was refused AND the machine's own OpenGL says it is below 3.0 (tests/gl_machine/gl_machine.h). Anything else
	// that fails still fails, and on a machine that gives the context every check runs.
	bool const made = hWndMain && gl_machine::MakeContext();

	{
		std::string machine;

		if (!made && gl_machine::MachineHasNoOpenGL3(hWndMain, &machine))
		{
			gl_machine::SayNotRun(machine);
			printf("%d checks, %d failed\n", checksRun, checksFailed);
			return gl_machine::ExitCode(checksFailed);
		}
	}

	Check(made, "an OpenGL context on a window that is never shown");
	Check(TheContextIsCore(), "and it is a core profile context");

	if (!PlatformGL_IsReady())
	{
		printf("%d checks, %d failed\n", checksRun, checksFailed);
		return 1;
	}

	// a picture at 32 bits: the numbers the game is given, what is written, what OpenGL holds
	{
		Texture &texture = manager[3];

		texture.name = "made at 32 bits";
		Check(R_CreateTexture(100, 50, 32, TextureUsage_Normal, texture), "a 100 x 50 picture at 32 bits is made");
		Check(texture.width == 100 && texture.height == 50 && texture.realWidth == 128 && texture.realHeight == 64, "Texture says 100 x 50 asked and 128 x 64 made, as a card that wants powers of two does");
		Check(texture.bitsPerPixel == 32 && texture.usage == TextureUsage_Normal && texture.isValid && texture.texture != 0, "with its bits, its usage, valid, and a picture");
		Check(RenderGL_PictureName(3) != 0 && glIsTexture(RenderGL_PictureName(3)), "and the renderer can ask which OpenGL texture it is");

		uint8_t *data = 0;
		uint32_t pitch = 0;

		Check(R_LockTexture(texture, &data, &pitch, TextureLock_Normal) && pitch == 128 * 4, "it is locked, rows 128 pixels apart");

		for (uint32_t y = 0; y < 50 && data; y++)
		{
			for (uint32_t x = 0; x < 100; x++)
			{
				for (uint32_t channel = 0; channel < 4; channel++)
				{
					data[y * pitch + x * 4 + channel] = Pattern(x, y, channel, 1);
				}
			}
		}

		Check(R_UnlockTexture(texture), "written and unlocked");

		std::vector<uint8_t> const back = ReadBack(3, 0, 128, 64);
		bool same = back.size() == 128 * 64 * 4;

		for (uint32_t y = 0; y < 50 && same; y++)
		{
			for (uint32_t x = 0; x < 100 && same; x++)
			{
				same = back[(y * 128 + x) * 4] == Pattern(x, y, 2, 1) && back[(y * 128 + x) * 4 + 1] == Pattern(x, y, 1, 1) && back[(y * 128 + x) * 4 + 2] == Pattern(x, y, 0, 1) &&
					back[(y * 128 + x) * 4 + 3] == Pattern(x, y, 3, 1);
			}
		}

		Check(same, "OpenGL's texture is what was written, with red and blue where OpenGL has them (5000 pixels)");

		uint8_t *again = (uint8_t *)1;
		uint32_t pitchAgain = 1;

		Check(R_LockTexture(texture, &data, &pitch, TextureLock_Normal) && !R_LockTexture(texture, &again, &pitchAgain, TextureLock_Discard) && again == 0 && pitchAgain == 0, "a picture locked twice is refused the second time, and given nothing");
		R_UnlockTexture(texture);
		Check(!R_LockTexture(texture, &again, &pitchAgain, (enum TextureLock)7), "and an unknown kind of lock is refused");

		// setting it: really bound, and not twice, and not past the stages
		R_ForgetTexture(0);

		Check(R_SetTexture(0, 3), "it is set on stage 0");

		GLint bound = 0;

		glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
		Check((GLuint)bound == RenderGL_PictureName(3) && RenderGL_StagePictureName(0) == RenderGL_PictureName(3), "and OpenGL has it bound");

		glBindTexture(GL_TEXTURE_2D, 0);
		Check(R_SetTexture(0, 3), "set again, it is accepted");
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
		Check(bound == 0, "and not bound again, as the record says it is on the stage");

		int const errorsBefore = errorsSaid;

		Check(!R_SetTexture(8, 3) && errorsSaid == errorsBefore + 1, "a ninth stage is refused, with a message");

		// the wrap the game asks for is the wrap the picture has
		R_StraightSetPicture(0, 3, TEXTURE_CLAMP);

		GLint wrap = 0;

		glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, &wrap);
		Check(wrap == GL_CLAMP_TO_EDGE && RenderGL_StageIsClamped(0), "clamped on the stage, the picture clamps to the edge (a core context has no GL_CLAMP)");
		ChangeTextureAddressMode(0, TEXTURE_WRAP);
		glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, &wrap);
		Check(wrap == GL_REPEAT && !RenderGL_StageIsClamped(0), "and asked to wrap, it repeats");

		// let go of: gone from the stage and from OpenGL
		GLuint const name = RenderGL_PictureName(3);

		R_UnsetTexture(3);
		R_ReleaseTexture(texture);
		Check(texture.texture == 0 && !glIsTexture(name) && RenderGL_PictureName(3) == 0, "let go, it is gone from OpenGL, and no number gives its name");
		R_ReleaseTexture(texture);
		Check(true, "letting go twice is safe");
	}

	// 16 bits and 8 bits
	{
		Texture &sixteen = manager[4];
		Texture &eight = manager[5];

		sixteen.name = "16 bits";
		eight.name = "8 bits";
		Check(R_CreateTexture(16, 16, 16, TextureUsage_Dynamic, sixteen) && sixteen.bitsPerPixel == 16 && sixteen.usage == TextureUsage_Dynamic, "a 16-bit picture of the dynamic kind is made");
		Check(R_CreateTexture(32, 8, 8, TextureUsage_Normal, eight) && eight.bitsPerPixel == 8 && eight.realWidth == 32 && eight.realHeight == 8, "and an 8-bit one");

		uint8_t *data = 0;
		uint32_t pitch = 0;

		Check(R_LockTexture(sixteen, &data, &pitch, TextureLock_Discard) && pitch == 32, "the 16-bit one is locked, 2 bytes a pixel");

		if (data)
		{
			uint16_t const value = 0x8000 | (31 << 10) | (0 << 5) | 31;   // alpha 1, red 31, green 0, blue 31

			data[0] = (uint8_t)(value & 0xFF);
			data[1] = (uint8_t)(value >> 8);
		}

		Check(R_UnlockTexture(sixteen), "written and unlocked");

		std::vector<uint8_t> const sixteenBack = ReadBack(4, 0, 16, 16);

		Check(sixteenBack[0] == 255 && sixteenBack[1] == 0 && sixteenBack[2] == 255 && sixteenBack[3] == 255, "its first pixel is magenta and see-through-less in OpenGL");

		R_ReleaseTexture(sixteen);
		R_ReleaseTexture(eight);
	}

	// what OpenGL 1.1 can't make, or a number can't make, is refused with a message and leaves nothing
	{
		Texture &texture = manager[6];
		int const errorsBefore = errorsSaid;

		texture.name = "refused";
		Check(!R_CreateTexture(64, 64, 32, TextureUsage_RenderTarget, texture) && texture.texture == 0, "a picture drawn into is refused");
		Check(!R_CreateTexture(64, 64, 24, TextureUsage_Normal, texture) && texture.texture == 0, "24 bits a pixel is refused");
		Check(!R_CreateTexture(0, 64, 32, TextureUsage_Normal, texture) && texture.texture == 0, "no width is refused");
		Check(!R_CreateTexture(64, 99999, 32, TextureUsage_Normal, texture) && texture.texture == 0, "a height of 99999 is refused");
		Check(!R_CreateTexture(64, 64, 32, (enum TextureUsage)9, texture) && texture.texture == 0, "an unknown usage is refused");
		Check(errorsSaid >= errorsBefore + 5, "each with a message on the console");
		Check(R_CreateDxt5TextureWithCopies(64, 32, 7, texture) && texture.texture != 0 && texture.bitsPerPixel == 8, "a picture in DXT5 is made, at 8 bits a pixel as Direct3D's says");
		R_ReleaseTexture(texture);
		Check(!R_CreateDxt5TextureWithCopies(48, 32, 4, texture) && texture.texture == 0, "and one in DXT5 that isn't a power of two is refused");
		Check(!R_CreateTextureFromFile("graphics/font.tga", texture) && texture.texture == 0, "nor is a picture from an image file");
		Check(!R_CreateTextureWithCopies(24, 3, texture) && texture.texture == 0, "a picture with copies that isn't a power of two is refused");
		Check(!R_CreateTextureWithCopies(16, 9, texture) && texture.texture == 0, "and one with more copies than its size has");
		Check(glGetError() == GL_NO_ERROR, "OpenGL has no error left over");
	}

	// a picture from the game's own red, green, blue, alpha bytes
	{
		Texture &texture = manager[7];
		AVPTEXTURE source;
		std::vector<uint8_t> bytes(16 * 8 * 4);

		for (uint32_t y = 0; y < 8; y++)
		{
			for (uint32_t x = 0; x < 16; x++)
			{
				for (uint32_t channel = 0; channel < 4; channel++)
				{
					bytes[(y * 16 + x) * 4 + channel] = Pattern(x, y, channel, 4);
				}
			}
		}

		source.buffer = &bytes[0];
		source.width = 16;
		source.height = 8;
		texture.name = "from the game's bytes";
		Check(R_CreateTextureFromAvPTexture(source, TextureUsage_Normal, texture) && texture.width == 16 && texture.height == 8 && texture.realWidth == 16 && texture.bitsPerPixel == 32,
			"a 16 x 8 picture from the game's own bytes is made");

		std::vector<uint8_t> const back = ReadBack(7, 0, 16, 8);

		Check(back == bytes, "and OpenGL holds the same colours, red, green, blue, alpha, as the game had (128 pixels)");

		AVPTEXTURE empty;

		empty.buffer = 0;
		empty.width = 4;
		empty.height = 4;
		Check(!R_CreateTextureFromAvPTexture(empty, TextureUsage_Normal, manager[8]), "a picture with no bytes is refused");
		R_ReleaseTexture(texture);
	}

	// DeRedTexture: pure red goes black, the rest stays
	{
		Texture &texture = manager[9];

		texture.name = "red";
		R_CreateTexture(4, 2, 32, TextureUsage_Normal, texture);

		uint8_t *data = 0;
		uint32_t pitch = 0;

		R_LockTexture(texture, &data, &pitch, TextureLock_Normal);

		if (data)
		{
			// blue, green, red, alpha: the first pixel pure red, the second red with green in it
			data[0] = 0; data[1] = 0; data[2] = 255; data[3] = 255;
			data[4] = 0; data[5] = 9; data[6] = 255; data[7] = 255;
		}

		R_UnlockTexture(texture);
		DeRedTexture(texture);

		std::vector<uint8_t> const back = ReadBack(9, 0, 4, 2);

		Check(back[0] == 0 && back[1] == 0 && back[2] == 0 && back[3] == 255, "pure red is made black (alpha as it was)");
		Check(back[4] == 255 && back[5] == 9 && back[6] == 0, "and red with green in it is left");
		R_ReleaseTexture(texture);
	}

	// a picture with all its smaller copies
	{
		Texture &texture = manager[10];

		texture.name = "with copies";
		Check(R_CreateTextureWithCopies(32, 6, texture) && texture.width == 32 && texture.realWidth == 32 && texture.bitsPerPixel == 32, "a 32 x 32 picture with 6 copies is made");

		bool wrote = true;

		for (uint32_t level = 0; level < 6; level++)
		{
			uint8_t *data = 0;
			uint32_t pitch = 0;
			uint32_t const side = 32 >> level;

			wrote = wrote && R_LockTextureCopy(texture, level, &data, &pitch) && pitch == side * 4;

			for (uint32_t y = 0; y < side && data; y++)
			{
				for (uint32_t x = 0; x < side; x++)
				{
					for (uint32_t channel = 0; channel < 4; channel++)
					{
						data[y * pitch + x * 4 + channel] = Pattern(x, y, channel, 20 + level);
					}
				}
			}

			wrote = wrote && R_UnlockTextureCopy(texture, level);
		}

		Check(wrote, "each copy is locked, written and unlocked");

		bool same = true;

		for (uint32_t level = 0; level < 6; level++)
		{
			uint32_t const side = 32 >> level;
			std::vector<uint8_t> const back = ReadBack(10, (int)level, (int)side, (int)side);

			for (uint32_t y = 0; y < side && same; y++)
			{
				for (uint32_t x = 0; x < side && same; x++)
				{
					same = back[(y * side + x) * 4] == Pattern(x, y, 2, 20 + level) && back[(y * side + x) * 4 + 3] == Pattern(x, y, 3, 20 + level);
				}
			}
		}

		Check(same, "and OpenGL holds every copy as it was written");
		R_ReleaseTexture(texture);
	}

	// the menu font: letters laid in rows, black made see-through, the rest of the picture magenta
	{
		IntroFont_Light.nRows = 15;
		IntroFont_Light.nColumns = 15;

		std::vector<uint8_t> letters((size_t)30 * 33 * 3 * 4);   // three letters, each 30 x 33, as red, green, blue, alpha

		for (size_t at = 0; at < letters.size(); at += 4)
		{
			size_t const letter = at / (30 * 33 * 4);

			letters[at] = letter == 0 ? 0 : (letter == 1 ? 10 : 255);
			letters[at + 1] = letter == 0 ? 0 : (letter == 1 ? 20 : 0);
			letters[at + 2] = letter == 0 ? 0 : (letter == 1 ? 30 : 0);
			letters[at + 3] = 0;
		}

		AVPTEXTURE font;
		Texture &texture = manager[11];

		font.buffer = &letters[0];
		font.width = 30;
		font.height = 33 * 3;
		texture.name = "font";
		Check(R_CreateTallFontTexture(font, TextureUsage_Normal, texture) && texture.realWidth == 512 && texture.realHeight == 512 && texture.width == 450 && texture.height == 495, "the menu font's picture is made 512 x 512, as 450 x 495");

		std::vector<uint8_t> const back = ReadBack(11, 0, 512, 512);

		auto pixel = [&](int x, int y) { return &back[((size_t)y * 512 + x) * 4]; };

		Check(pixel(5, 5)[0] == 0 && pixel(5, 5)[1] == 0 && pixel(5, 5)[2] == 0 && pixel(5, 5)[3] == 0, "the first letter's black is see-through");
		Check(pixel(35, 5)[0] == 10 && pixel(35, 5)[1] == 20 && pixel(35, 5)[2] == 30 && pixel(35, 5)[3] == 255, "the second letter is where the second place is, with its colour and no see-through");
		Check(pixel(65, 5)[0] == 255 && pixel(65, 5)[1] == 0 && pixel(65, 5)[2] == 0 && pixel(65, 5)[3] == 255, "and the third in the third");
		Check(pixel(300, 300)[0] == 255 && pixel(300, 300)[1] == 0 && pixel(300, 300)[2] == 255 && pixel(300, 300)[3] == 255, "and the rest of the picture is magenta");

		AVPTEXTURE wrong;

		wrong.buffer = &letters[0];
		wrong.width = 31;
		wrong.height = 33;
		Check(!R_CreateTallFontTexture(wrong, TextureUsage_Normal, manager[12]) && manager[12].texture == 0, "a font picture that isn't one letter wide is refused");
		R_ReleaseTexture(texture);
	}

	// the level editor's plain picture (R_SetPlainPicture): one pixel of one colour, set on stage 0 as a picture the renderer holds itself, and taken off again when the game sets its own picture there
	{
		Texture &gamePicture = manager[13];

		gamePicture.name = "a game picture";
		Check(R_CreateTexture(4, 4, 32, TextureUsage_Normal, gamePicture), "a game picture to set beside the plain one");
		R_ForgetTexture(0);
		R_ForgetTexture(1);
		stagePictureCalls.clear();

		Check(R_SetPlainPicture(0xFF336699u), "the plain picture is made and set");
		Check(stagePictureCalls.size() == 1 && stagePictureCalls[0].what == 'S' && stagePictureCalls[0].stage == 0 && stagePictureCalls[0].picture != 0 && !stagePictureCalls[0].smooth && !stagePictureCalls[0].clamped, "it was set on stage 0, once, read point sampled and not held at its edges");

		unsigned int const plainName = stagePictureCalls.empty() ? 0 : stagePictureCalls[0].picture;

		Check(R_SetPlainPicture(0xFF996633u) && stagePictureCalls.size() == 2 && stagePictureCalls[1].what == 'S' && stagePictureCalls[1].picture == plainName, "a second colour is written into the same picture and set again, not taken off");
		Check(R_SetTexture(1, 13) && stagePictureCalls.size() == 2, "a game picture on another stage leaves it alone");
		Check(R_SetTexture(0, 13) && stagePictureCalls.size() == 3 && stagePictureCalls[2].what == 'T' && stagePictureCalls[2].stage == 0, "the game's picture set on stage 0 takes it off, after it was set (set, set, taken off)");

		stagePictureCalls.clear();
		RenderGL_ReleasePlainPicture();
		Check(stagePictureCalls.empty(), "given back after it was taken off, it takes nothing off again");
		R_UnsetTexture(13);
		R_ReleaseTexture(gamePicture);
	}

	PlatformGL_FreeContext();
	Check(!PlatformGL_IsReady(), "the context is let go");

	if (hWndMain)
	{
		DestroyWindow(hWndMain);
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
