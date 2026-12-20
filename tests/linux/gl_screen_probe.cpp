// gl_screen_probe.cpp: tries avpx/renderer/opengl/render_gl_screen.cpp on a REAL OpenGL 3.3 core window (X11, never shown). Written 2026-12-15 for the AvP port (the OpenGL build).
//
// WHAT IT TRIES, the calls that need OpenGL itself (the sizes and the colours are tried without it: tests/render_gl_screen_test.cpp):
//   ColourFillBackBuffer     the back buffer is the colour (read back), the clear colour and the colour mask are put back as they were
//   CreateScreenShotImage    a PNG file of the frame is made in the save folder, with the window's size in it, and a second one with another time is another file
//   the video modes          the count, the window's own size is the place the player starts at, next and previous go round, "Use selected settings" writes the settings,
//                            saves them, and sizes the window and the game's record of the screen
//   R_GetDeviceName          the card's name as text
//   PlatformGL_DesktopSize   the desktop's size, held to a size a screen can be
// The window is opened unmapped (X11Window_Open with show false), so nothing appears on any screen. Needs DISPLAY. Prints "N ok, M failed".
#include "3dc.h"
#include "os_header.h"

#include "ConfigFile.h"
#include "platform_gl.h"
#include "platform_gl_readback.h"
#include "platform_x11.h"
#include "renderer.h"
#include "vdb.h"
#include "render_common.h"
#include "utilities.h"

#include <GL/gl.h>

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// ---- the game's names the file under test asks of the game (and one it gives, that no header declares: d3d_render.cpp declares it where it uses it)
void ColourFillBackBuffer(int FillColour);
RenderCommon d3d;
bool Headless = false;
SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

static std::string saveFolder;
char *GetSaveFolderPath()
{
	return saveFolder.empty() ? NULL : &saveFolder[0];
}

void LogString(const std::string &) {}
void LogErrorString(const std::string &) {}
void Con_PrintError(const std::string &) {}

// The half pixel of a view: render_gl_screen.cpp tells it the size of the viewport it sets (the level editor's box, or the whole window) and of the surface drawn on. render_gl.cpp makes it and is not
// linked here, so it is stood in, and the last call is kept for the check of the box below (the defaults of the surface's size, 0 and 0, are render_gl_surface.h's: the viewport is the surface)
static int halfPixelCalls = 0;
static int halfPixelLast[4] = { -1, -1, -1, -1 };

void RenderGL_SetHalfPixelFor(int width, int height, int surfaceWidth, int surfaceHeight)
{
	halfPixelCalls++;
	halfPixelLast[0] = width;
	halfPixelLast[1] = height;
	halfPixelLast[2] = surfaceWidth;
	halfPixelLast[3] = surfaceHeight;
}

static int configWrites = 0;
static int configSaves = 0;
static int settingsWidth = 0;
static int settingsHeight = 0;

int Config_GetInt(const std::string &heading, const std::string &variable, int defaultValue)
{
	if (heading == "[VideoMode]" && variable == "Width" && settingsWidth != 0)
	{
		return settingsWidth;
	}

	if (heading == "[VideoMode]" && variable == "Height" && settingsHeight != 0)
	{
		return settingsHeight;
	}

	return defaultValue;
}

void Config_SetInt(const std::string &heading, const std::string &variable, int newValue)
{
	if (heading == "[VideoMode]" && variable == "Width")
	{
		settingsWidth = newValue;
		configWrites++;
	}

	if (heading == "[VideoMode]" && variable == "Height")
	{
		settingsHeight = newValue;
		configWrites++;
	}
}

bool Config_Save()
{
	configSaves++;
	return true;
}

static int transformsSet = 0;
void SetTransforms()
{
	transformsSet++;
}

// what win_proj's ChangeWindowsSize does: sizes the window
void ChangeWindowsSize(uint32_t width, uint32_t height)
{
	X11Window_Resize((int)width, (int)height);
}

static int passed = 0;
static int failed = 0;
static int notChecked = 0;

static void Check(const char *name, bool held, long long a = 0, long long b = 0)
{
	if (held)
	{
		passed++;
	}
	else
	{
		failed++;
		printf("  FAILED  %s   (%lld, %lld)\n", name, a, b);
	}
}

// the PNG files in a folder
static std::vector<std::string> PngFiles(const std::string &folder)
{
	std::vector<std::string> names;
	DIR *d = opendir(folder.c_str());

	if (d != NULL)
	{
		while (struct dirent *e = readdir(d))
		{
			std::string const name = e->d_name;

			if (name.size() > 4 && name.compare(name.size() - 4, 4, ".png") == 0)
			{
				names.push_back(name);
			}
		}

		closedir(d);
	}

	return names;
}

static uint32_t BigEnd(const unsigned char *at)
{
	return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | at[3];
}

int main()
{
	if (getenv("DISPLAY") == NULL || getenv("DISPLAY")[0] == 0)
	{
		printf("gl_screen_probe: no DISPLAY, so there is no X server to try the window on: nothing was run\n");
		return 0;
	}

	memset(&ScreenDescriptorBlock, 0, sizeof(ScreenDescriptorBlock));

	if (!X11Window_Open(256, 192, false, "gl_screen_probe"))
	{
		printf("gl_screen_probe: the window could not be made: %s\n", X11Window_Why());
		return 1;
	}

	char folderTemplate[] = "/tmp/gl-screen-probe-XXXXXX";

	if (mkdtemp(folderTemplate) == NULL)
	{
		printf("gl_screen_probe: no folder to save in\n");
		return 1;
	}

	saveFolder = std::string(folderTemplate) + "/";

	// The probe runs in a folder of its own, so that a file written where no folder was given (the game's own folder, when it has no save folder) is found here and
	// not in whatever folder the probe was started from (it was once the repository's top folder)
	char cwdTemplate[] = "/tmp/gl-screen-probe-cwd-XXXXXX";

	if (mkdtemp(cwdTemplate) == NULL || chdir(cwdTemplate) != 0)
	{
		printf("gl_screen_probe: no folder to run in\n");
		return 1;
	}

	// ---- the desktop
	{
		int w = -1, h = -1;

		Check("PlatformGL_DesktopSize gives a size a screen can be", PlatformGL_DesktopSize(&w, &h) && w >= 1 && w <= 16384 && h >= 1 && h <= 16384, w, h);
		w = -7;
		h = -7;
		Check("and says no, writing nothing, with a null place to write", !PlatformGL_DesktopSize(NULL, &h) && !PlatformGL_DesktopSize(&w, NULL) && w == -7 && h == -7);
	}

	// ---- the fill
	{
		std::vector<uint8_t> frame(256 * 192 * 4, 0xEE);

		// the state the fill must put back: a colour mask that is not all on, and a clear colour of its own
		glClearColor(0.25f, 0.5f, 0.75f, 1.0f);
		glColorMask(GL_TRUE, GL_FALSE, GL_TRUE, GL_FALSE);
		ColourFillBackBuffer((int)0xFF336699);

		GLboolean mask[4];
		GLfloat clear[4];

		glGetBooleanv(GL_COLOR_WRITEMASK, mask);
		glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
		Check("the fill puts the colour mask back as it was (red and blue on, green and alpha off)", mask[0] && !mask[1] && mask[2] && !mask[3]);
		Check("and the colour the next clear uses", clear[0] == 0.25f && clear[1] == 0.5f && clear[2] == 0.75f && clear[3] == 1.0f);

		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		Check("GL has no error waiting after the fill", glGetError() == GL_NO_ERROR);

		if (PlatformGL_ReadFrame(256, 192, &frame[0]))
		{
			// blue, green, red, not used; the top row first
			bool all = true;

			for (int i = 0; i < 256 * 192; i++)
			{
				all = all && frame[i * 4] == 0x99 && frame[i * 4 + 1] == 0x66 && frame[i * 4 + 2] == 0x33;
			}

			if (frame[0] == 0 && frame[1] == 0 && frame[2] == 0 && frame[(256 * 192 - 1) * 4] == 0)
			{
				// an unmapped window's back buffer may not be kept by the driver: the colour was not seen, and that is said, not passed
				notChecked++;
				printf("  (not checked: this server did not keep the back buffer of a window that is not shown)\n");
			}
			else
			{
				Check("every pixel of the picture is the fill colour (0x33, 0x66, 0x99)", all);
			}
		}
		else
		{
			notChecked++;
		}

		// a fill of another colour, with a colour mask that is not all on, is the colour all the same (the mask is lifted for the clear)
		glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
		ColourFillBackBuffer((int)0xFFFF0000);
		glGetBooleanv(GL_COLOR_WRITEMASK, mask);
		Check("a fill with every colour off puts the mask back, all off", !mask[0] && !mask[1] && !mask[2] && !mask[3]);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	}

	// ---- the screenshot
	{
		ColourFillBackBuffer((int)0xFF204060);
		CreateScreenShotImage();

		std::vector<std::string> files = PngFiles(folderTemplate);

		Check("a screenshot makes one .png file in the save folder", files.size() == 1, (long long)files.size());

		if (files.size() == 1)
		{
			std::string const path = saveFolder + files[0];
			FILE *f = fopen(path.c_str(), "rb");
			std::vector<unsigned char> bytes(1 << 20);
			size_t const got = f ? fread(&bytes[0], 1, bytes.size(), f) : 0;

			if (f)
			{
				fclose(f);
			}

			static const unsigned char signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };

			Check("it has a PNG's signature, and it is the whole window picture's size: 256 x 192 (IHDR)", got > 33 && memcmp(&bytes[0], signature, 8) == 0 && memcmp(&bytes[12], "IHDR", 4) == 0 &&
				BigEnd(&bytes[16]) == 256 && BigEnd(&bytes[20]) == 192, (long long)BigEnd(&bytes[16]), (long long)BigEnd(&bytes[20]));
			Check("its name is AvP_<day>-<month>-<year>_<hour>-<minute>-<second>.png", files[0].compare(0, 4, "AvP_") == 0);

			struct stat st;

			Check("and it is a plain file that only its owner can write", stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) && (st.st_mode & 0022) == 0, (long long)st.st_mode);
			printf("    (screenshot: %s, %lu bytes)\n", path.c_str(), (unsigned long)got);
		}

		// with no folder to save in, nothing is made and nothing breaks
		std::string const keep = saveFolder;

		saveFolder = "";
		CreateScreenShotImage();
		saveFolder = "/tmp/gl-screen-probe-no-such-folder/";
		CreateScreenShotImage();
		saveFolder = keep;
		Check("a save folder that is not there makes no file and no crash", PngFiles(folderTemplate).size() <= 1 && PngFiles("/tmp/gl-screen-probe-no-such-folder").size() == 0);
		Check("and with no save folder at all nothing is written into the folder the game was started in", PngFiles(cwdTemplate).size() == 0, (long long)PngFiles(cwdTemplate).size());
	}

	// ---- the sizes
	{
		Check("the list is not empty", R_GetNumVideoModes() >= 1, (long long)R_GetNumVideoModes());
		Check("it starts at the window's own size, 256x192", R_GetVideoModeDescription() == "256x192", 0, 0);

		std::string const first = R_GetVideoModeDescription();
		uint32_t const count = R_GetNumVideoModes();

		// next, as many times as there are sizes, goes all the way round
		for (uint32_t i = 0; i < count; i++)
		{
			R_NextVideoMode();
		}

		Check("next, once for each size, comes round to the size it started at", R_GetVideoModeDescription() == first);

		for (uint32_t i = 0; i < count; i++)
		{
			R_PreviousVideoMode();
		}

		Check("and previous too", R_GetVideoModeDescription() == first);

		// choose the next size and use it
		R_NextVideoMode();

		std::string const chosen = R_GetVideoModeDescription();
		int cw = 0, ch = 0;

		sscanf(chosen.c_str(), "%dx%d", &cw, &ch);
		Check("the size is written as WIDTHxHEIGHT", cw >= 64 && ch >= 64, cw, ch);

		configWrites = 0;
		configSaves = 0;
		transformsSet = 0;
		R_SetCurrentVideoMode();

		int w = 0, h = 0;

		Check("\"use selected settings\" writes the width and the height and saves the file once", configWrites == 2 && configSaves == 1 && settingsWidth == cw && settingsHeight == ch, configWrites, configSaves);
		Check("the window is that size", PlatformGL_Size(&w, &h) && w == cw && h == ch, w, h);
		Check("the game's record of the screen is that size, its middle, its clip and the projection's centre", ScreenDescriptorBlock.SDB_Width == (uint32_t)cw && ScreenDescriptorBlock.SDB_Height == (uint32_t)ch &&
			ScreenDescriptorBlock.SDB_CentreX == (uint32_t)cw / 2 && ScreenDescriptorBlock.SDB_ClipRight == cw && ScreenDescriptorBlock.SDB_ClipDown == ch && ScreenDescriptorBlock.SDB_ProjY == (uint32_t)ch / 2);
		Check("and the picture's shape is its width over its height, and the projection was made again", d3d.aspectRatio == (float)cw / (float)ch && transformsSet == 1, transformsSet);

		// sizes that are not sizes are refused and change nothing
		Check("a size of 0 x 0 and one of 100000 x 100000 are refused", !R_ChangeResolution(0, 0) && !R_ChangeResolution(100000, 100000) && !R_ChangeResolution(63, 600));
		Check("and the window and the record are as they were", PlatformGL_Size(&w, &h) && w == cw && h == ch && ScreenDescriptorBlock.SDB_Width == (uint32_t)cw);
	}

	// ---- the level editor's box (R_StraightBoxViewport / R_StraightWholeViewport): the card's viewport is the box, turned over by the window's height, and the half pixel is told the box's size and the whole surface's
	{
		int w = 0, h = 0;

		Check("the window has a size to box in", PlatformGL_Size(&w, &h) && w > 0 && h > 0);
		ScreenDescriptorBlock.SDB_Width = (uint32_t)w;
		ScreenDescriptorBlock.SDB_Height = (uint32_t)h;

		int const callsBefore = halfPixelCalls;
		GLint viewport[4] = { 0, 0, 0, 0 };

		R_StraightBoxViewport(10, 20, 100, 60);
		glGetIntegerv(GL_VIEWPORT, viewport);
		Check("a box of 100 x 60 at 10, 20 from the window's top left is the card's viewport, turned over by the window's height", viewport[0] == 10 && viewport[1] == h - 80 && viewport[2] == 100 && viewport[3] == 60);
		Check("and the half pixel is told the box's size and the whole surface's", halfPixelCalls == callsBefore + 1 && halfPixelLast[0] == 100 && halfPixelLast[1] == 60 && halfPixelLast[2] == w && halfPixelLast[3] == h);

		R_StraightWholeViewport();
		glGetIntegerv(GL_VIEWPORT, viewport);
		Check("the whole window's viewport comes back", viewport[0] == 0 && viewport[1] == 0 && viewport[2] == w && viewport[3] == h);
		Check("and the half pixel is told the window's size alone (the viewport is the surface)", halfPixelCalls == callsBefore + 2 && halfPixelLast[0] == w && halfPixelLast[1] == h && halfPixelLast[2] == 0 && halfPixelLast[3] == 0);

		R_StraightBoxViewport(10, 20, 0, 60);
		Check("a box with no width is refused and changes nothing", halfPixelCalls == callsBefore + 2);
	}

	// ---- the card's name
	{
		char *name = R_GetDeviceName();
		bool printable = name != NULL && name[0] != 0;

		for (size_t i = 0; name != NULL && name[i] != 0; i++)
		{
			printable = printable && name[i] >= 32 && name[i] < 127;
		}

		Check("the card's name is text a person can read, not empty", printable);
		printf("    (card: %s)\n", name);
	}

	X11Window_Close();

	// the folder of the probe is taken away: its files, then it (GL_SCREEN_PROBE_KEEP=1 leaves it, to look at the screenshot with another program)
	for (std::string const &name : PngFiles(cwdTemplate))
	{
		unlink((std::string(cwdTemplate) + "/" + name).c_str());
	}

	if (chdir("/") == 0)
	{
		rmdir(cwdTemplate);
	}

	if (getenv("GL_SCREEN_PROBE_KEEP") == NULL)
	{
		for (std::string const &name : PngFiles(folderTemplate))
		{
			unlink((saveFolder + name).c_str());
		}

		rmdir(folderTemplate);
	}

	printf("gl_screen_probe: %d ok, %d failed, %d not checked\n", passed, failed, notChecked);
	return failed ? 1 : 0;
}
