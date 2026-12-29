// render_gl_screen.cpp: the OpenGL renderer's calls about the SCREEN as a whole: filling it with a colour, saving a picture of it, and the list of sizes it can be.
// Written 2026-12-15 for the AvP port (the OpenGL build).
//
// WHAT IS HERE (renderer.h names each; avpx/renderer/direct3d9/d3_func.cpp answers them for Direct3D 9, which cannot be built here):
//   ColourFillBackBuffer     the whole picture one colour (glClearColor and glClear: OpenGL 3.3 core has nothing older to do it with, and needs nothing)
//   CreateScreenShotImage    the picture on the screen read back (platform_gl_readback.h) and made into a PNG file by our own code (png_write.h), in the game's save
//                            folder as AvP_<day>-<month>-<year>_<hour>-<minute>-<second>.png, written the way every file of the game's is: as a new file, never through a link
//   R_GetNumVideoModes, R_NextVideoMode, R_PreviousVideoMode, R_GetVideoModeDescription, R_GetDeviceName, R_SetCurrentVideoMode, R_ChangeResolution
//                            the sizes the player can choose in the video menu. A window has no list of modes the way a card has, so the list is the usual sizes that fit
//                            the desktop, the window's own and the desktop's (render_gl_screen.h); choosing one writes it to the settings file and sizes the window
//
// WHAT COMES IN IS CHECKED (Tao 3). The desktop's size comes from the X server and the window's from the settings file; each is held to 64 to 16384 a side before it
// is on the list, and the text of the card's name, which the driver writes, is cut to what a person can read on a line.
//
// Built only into the program that draws with OpenGL (cmake/avp_sources.cmake, AVP_SOURCES_RENDERER_GL).

#ifdef _WIN32
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>

#include "3dc.h"
#include "vdb.h"               // ScreenDescriptorBlock: the screen's size, which the game reads
#include "render_gl_surface.h"   // RenderGL_SetHalfPixelFor: the size of the surface drawn on
#include "renderer.h"
#include "ConfigFile.h"
#include "console.h"
#include "logstring.h"
#include "plain_write.h"
#include "platform_gl.h"
#include "platform_gl_readback.h"
#include "platform_time.h"
#include "png_write.h"
#include "render_common.h"     // d3d: the renderer's record
#include "render_gl_screen.h"
#include "utilities.h"         // GetSaveFolderPath

#include <stdio.h>
#include <string>
#include <vector>

// The game's own call to size the window (the window file answers it)
extern void ChangeWindowsSize(uint32_t width, uint32_t height);

// ---- THE LEVEL EDITOR'S BOXES (renderer.h: R_StraightBoxViewport, R_StraightWholeViewport, R_StraightClearBox) ----
// Direct3D 9 sets its viewport object to the box the editor draws its 3D view in, and puts the whole window's back; the card's own rows start at the BOTTOM in OpenGL, and the
// box's y counts from the top, so the box is turned over by the window's height. The half pixel (render_gl_surface.h) is for the surface drawn on: the box's size while the box
// is the viewport, as a smaller viewport has smaller pixels' halves in clip space. Only OpenGL 1.0's names (glViewport, glScissor, glClear) are used.

// What the screen's viewport keeps: whether the level editor has put its box on the screen, and where
namespace
{
	// the box the editor last asked for, for RenderGL_ApplyTheScreenViewport
	bool boxOn = false;
	// The box the editor last asked for, in screen pixels: left, top, width, height
	int boxPlace[4] = { 0, 0, 0, 0 };
}

// Draws into a box of the screen only (the level editor's views): sets the viewport and the half-pixel shift to the box's size and keeps the box. Does nothing with no window or a box under 1 pixel.
void R_StraightBoxViewport(int x, int y, int width, int height)
{
	if (!PlatformGL_IsReady() || width < 1 || height < 1)
	{
		return;
	}

	boxOn = true;
	boxPlace[0] = x;
	boxPlace[1] = y;
	boxPlace[2] = width;
	boxPlace[3] = height;
	glViewport(x, (int)ScreenDescriptorBlock.SDB_Height - (y + height), width, height);
	RenderGL_SetHalfPixelFor(width, height, (int)ScreenDescriptorBlock.SDB_Width, (int)ScreenDescriptorBlock.SDB_Height);
}

// Sets the box's viewport again, when the editor has one; used after something drew into a picture of its own and the window was bound again
void RenderGL_ApplyTheScreenViewport()
{
	if (!PlatformGL_IsReady())
	{
		return;
	}

	// with no box the window's own bind (GLTarget_BindScreen) has set the whole window, and the game's drawing is as it was
	if (boxOn)
	{
		R_StraightBoxViewport(boxPlace[0], boxPlace[1], boxPlace[2], boxPlace[3]);
	}
}

// The size of the area the game draws in now: the box when there is one, else the window. False with no window or a size under 1.
bool RenderGL_ScreenViewportSize(int *width, int *height)
{
	if (!PlatformGL_IsReady() || !width || !height)
	{
		return false;
	}

	if (boxOn)
	{
		*width = boxPlace[2];
		*height = boxPlace[3];
	}
	else
	{
		*width = (int)ScreenDescriptorBlock.SDB_Width;
		*height = (int)ScreenDescriptorBlock.SDB_Height;
	}

	return *width > 0 && *height > 0;
}

// Goes back to drawing into the whole window: forgets the box, sets the viewport and the half-pixel shift to the window's size
void R_StraightWholeViewport()
{
	if (!PlatformGL_IsReady())
	{
		return;
	}

	boxOn = false;
	glViewport(0, 0, (GLsizei)ScreenDescriptorBlock.SDB_Width, (GLsizei)ScreenDescriptorBlock.SDB_Height);
	RenderGL_SetHalfPixelFor((int)ScreenDescriptorBlock.SDB_Width, (int)ScreenDescriptorBlock.SDB_Height);
}

// Clears a box of the screen to a colour, and its depth too when depthToo. The box is cut to the window in 64 bits; the clear colours, the writes and the scissor are put back as they were.
void R_StraightClearBox(int x, int y, int width, int height, unsigned int colour, bool depthToo)
{
	if (!PlatformGL_IsReady())
	{
		return;
	}

	// the box cut to the window, in 64 bits so a box far off cannot wrap round
	long long const windowWidth = (long long)ScreenDescriptorBlock.SDB_Width;
	long long const windowHeight = (long long)ScreenDescriptorBlock.SDB_Height;
	long long const left = x > 0 ? (long long)x : 0;
	long long const top = y > 0 ? (long long)y : 0;
	long long const right = (long long)x + width < windowWidth ? (long long)x + width : windowWidth;
	long long const bottom = (long long)y + height < windowHeight ? (long long)y + height : windowHeight;

	if (right <= left || bottom <= top)
	{
		return;
	}

	float rgba[4];

	RenderGLScreen_ColourOfFill((int)colour, rgba);

	// what a pass before this one left is put back after it: the clear colours, the writes, the scissor
	GLfloat clearBefore[4] = { 0, 0, 0, 0 };
	GLboolean maskBefore[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
	GLboolean depthWriteBefore = GL_TRUE;
	GLdouble depthClearBefore = 1.0;
	GLint scissorBefore[4] = { 0, 0, 0, 0 };
	GLboolean const scissorWas = glIsEnabled(GL_SCISSOR_TEST);

	glGetFloatv(GL_COLOR_CLEAR_VALUE, clearBefore);
	glGetBooleanv(GL_COLOR_WRITEMASK, maskBefore);
	glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWriteBefore);
	glGetDoublev(GL_DEPTH_CLEAR_VALUE, &depthClearBefore);
	glGetIntegerv(GL_SCISSOR_BOX, scissorBefore);

	glEnable(GL_SCISSOR_TEST);
	glScissor((GLint)left, (GLint)(windowHeight - bottom), (GLsizei)(right - left), (GLsizei)(bottom - top));
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearColor(rgba[0], rgba[1], rgba[2], rgba[3]);

	if (depthToo)
	{
		glDepthMask(GL_TRUE);   // depth is only cleared where it may be written, in OpenGL
		glClearDepth(1.0);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		glDepthMask(depthWriteBefore);
	}
	else
	{
		glClear(GL_COLOR_BUFFER_BIT);
	}

	glClearColor(clearBefore[0], clearBefore[1], clearBefore[2], clearBefore[3]);
	glClearDepth(depthClearBefore);
	glColorMask(maskBefore[0], maskBefore[1], maskBefore[2], maskBefore[3]);
	glScissor(scissorBefore[0], scissorBefore[1], scissorBefore[2], scissorBefore[3]);

	if (!scissorWas)
	{
		glDisable(GL_SCISSOR_TEST);
	}
}

// ---- THE WHOLE PICTURE ONE COLOUR ----

// Fills the whole picture with one colour, as the game's fill colour says (glClearColor and glClear). Does nothing with no window.
void ColourFillBackBuffer(int FillColour)
{
	// With no window there is no picture to fill (no context to draw in)
	if (!PlatformGL_IsReady())
	{
		return;
	}

	float colour[4];

	RenderGLScreen_ColourOfFill(FillColour, colour);

	// What a pass before this one left is put back after it: the colour the next clear uses, and which colours may be written (a clear writes only those)
	GLfloat clearBefore[4] = { 0, 0, 0, 0 };
	GLboolean maskBefore[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };

	glGetFloatv(GL_COLOR_CLEAR_VALUE, clearBefore);
	glGetBooleanv(GL_COLOR_WRITEMASK, maskBefore);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearColor(colour[0], colour[1], colour[2], colour[3]);
	glClear(GL_COLOR_BUFFER_BIT);
	glClearColor(clearBefore[0], clearBefore[1], clearBefore[2], clearBefore[3]);
	glColorMask(maskBefore[0], maskBefore[1], maskBefore[2], maskBefore[3]);
}

// ---- THE SCREEN SAVED AS A PICTURE ----

// Called from the screenshot key's handling (screenshot.cpp). It saves what OpenGL's back buffer holds when it is called: the frame the renderer has just drawn and not
// yet shown, which is what a screenshot is of when it is called between the drawing and the showing (as a film's frames are read). Called at another moment, the back buffer
// is whatever the driver left there, and the picture shows it. There is no sound or message to the player: the console says where the file went, or why none was made.
void CreateScreenShotImage()
{
	int width = 0;
	int height = 0;

	if (!PlatformGL_IsReady() || !PlatformGL_Size(&width, &height) || width < 1 || height < 1 || width > kPngWriteMostSide || height > kPngWriteMostSide)
	{
		LogErrorString("Couldn't make a screenshot: there is no window picture to read");
		return;
	}

	std::vector<uint8_t> frame;
	std::vector<uint8_t> png;

	try
	{
		frame.resize((size_t)width * height * 4);
	}
	catch (...)
	{
		LogErrorString("Couldn't make a screenshot: not enough memory for the picture");
		return;
	}

	if (!PlatformGL_ReadFrame(width, height, &frame[0]))
	{
		LogErrorString("Couldn't make a screenshot: OpenGL would not give the picture");
		return;
	}

	const char *why = 0;

	if (!PngWrite_Encode(&frame[0], (uint32_t)width, (uint32_t)height, (size_t)width * 4, &png, &why))
	{
		LogErrorString(std::string("Couldn't make a screenshot: ") + (why ? why : "the picture can't be made into a file"));
		return;
	}

	// AvP_<day>-<month>-<year>_<hour>-<minute>-<second>.png, the name Windows' screenshot has (it ends .jpg there), with the seconds given two figures
	PlatformLocalTime now;

	Platform_LocalTime(&now);

	char stamp[64];

	snprintf(stamp, sizeof(stamp), "AvP_%d-%d-%d_%d-%d-%02d.png", now.day, now.month, now.year, now.hour, now.minute, now.second);

	// With no folder to keep it in the screenshot is not made: a file with no folder in front of its name would be written into whatever folder the game was started in
	// (the repository's top folder, when a test of this file did that and its pictures were committed by mistake)
	char const *folder = GetSaveFolderPath();

	if (folder == NULL || folder[0] == 0)
	{
		LogErrorString("Couldn't save the screenshot: the game has no folder to keep it in");
		return;
	}

	std::string const path = std::string(folder) + stamp;
	std::string whyNot;

	if (!PlainWrite_WriteWholeFile(path, &png[0], png.size(), &whyNot))
	{
		LogErrorString("Couldn't save the screenshot " + path + ": " + whyNot);
		return;
	}

	LogString("Screenshot saved: " + path);
}

// ---- THE SIZES THE PLAYER CAN CHOOSE ----

// The list of sizes the player can choose in the video menu, and the place on it
namespace
{
	// The sizes, built by RenderGLScreen_BuildModes
	RenderGLMode modes[kRenderGLMostModes];
	// How many sizes are on the list
	int modeCount = 0;
	// Which of them the player is at now
	int currentMode = 0;
	// Whether the list was built with a window to take the sizes from (one built before is built again once there is one)
	bool builtWithWindow = false;

	// The text of the size the player is at, kept so a reference to it stays good
	std::string modeDescription;
	// The card's name as shown in the menu, cut to what a person can read on a line
	char deviceName[128] = "OpenGL";

	// Makes the list, once there is a window to take the sizes from; before that, from the usual sizes alone. The place the player is at on it is the window's own size.
	void EnsureModes()
	{
		bool const ready = PlatformGL_IsReady();

		if (modeCount > 0 && (builtWithWindow || !ready))
		{
			return;
		}

		int desktopWidth = 0;
		int desktopHeight = 0;
		int windowWidth = 0;
		int windowHeight = 0;

		if (ready)
		{
			if (!PlatformGL_DesktopSize(&desktopWidth, &desktopHeight))
			{
				desktopWidth = desktopHeight = 0;
			}

			if (!PlatformGL_Size(&windowWidth, &windowHeight))
			{
				windowWidth = windowHeight = 0;
			}
		}

		modeCount = RenderGLScreen_BuildModes(desktopWidth, desktopHeight, windowWidth, windowHeight, modes, kRenderGLMostModes);
		builtWithWindow = ready;

		int place = RenderGLScreen_FindMode(modes, modeCount, windowWidth, windowHeight);

		if (place < 0)
		{
			place = RenderGLScreen_FindMode(modes, modeCount, Config_GetInt("[VideoMode]", "Width", 800), Config_GetInt("[VideoMode]", "Height", 600));
		}

		currentMode = place < 0 ? 0 : place;
	}
}

// How many sizes there are to choose from
uint32_t R_GetNumVideoModes()
{
	EnsureModes();
	return (uint32_t)modeCount;
}

// Moves to the next size, round to the first at the end
void R_NextVideoMode()
{
	EnsureModes();
	currentMode = RenderGLScreen_NextPlace(currentMode, modeCount);
}

// Moves to the size before, round to the last from the first
void R_PreviousVideoMode()
{
	EnsureModes();
	currentMode = RenderGLScreen_PreviousPlace(currentMode, modeCount);
}

// The words for the size the player is at, width x height ('no display mode' for a place that is not on the list)
std::string& R_GetVideoModeDescription()
{
	EnsureModes();

	if (currentMode < 0 || currentMode >= modeCount)
	{
		modeDescription = "no display mode";
		return modeDescription;
	}

	modeDescription = std::to_string(modes[currentMode].width) + "x" + std::to_string(modes[currentMode].height);
	return modeDescription;
}

// The name of the graphics card, as the driver gives it, cut to what a person can read on a line
char* R_GetDeviceName()
{
	snprintf(deviceName, sizeof(deviceName), "OpenGL");

	if (PlatformGL_IsReady())
	{
		const char *renderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
		size_t at = 0;

		for (; renderer != NULL && renderer[at] != 0 && at + 1 < sizeof(deviceName); at++)
		{
			deviceName[at] = (renderer[at] >= 32 && renderer[at] < 127) ? renderer[at] : '?';
		}

		if (at > 0)
		{
			deviceName[at] = 0;
		}
	}

	return deviceName;
}

// Sets the screen to this size: the game's own record of it, the window, and OpenGL's viewport. (Windows' also resets the device and makes its pictures again; an
// OpenGL context keeps its pictures when the window is another size.)
bool R_ChangeResolution(uint32_t width, uint32_t height)
{
	if (width < (uint32_t)kRenderGLLeastSide || height < (uint32_t)kRenderGLLeastSide || width > (uint32_t)kRenderGLMostSide || height > (uint32_t)kRenderGLMostSide)
	{
		Con_PrintError("Can't set resolution " + std::to_string(width) + " x " + std::to_string(height) + ": that is not a size a window can be");
		return false;
	}

	ChangeWindowsSize(width, height);

	if (PlatformGL_IsReady())
	{
		glViewport(0, 0, (GLsizei)width, (GLsizei)height);
	}

	ScreenDescriptorBlock.SDB_Width     = width;
	ScreenDescriptorBlock.SDB_Height    = height;
	ScreenDescriptorBlock.SDB_Size      = width * height;
	ScreenDescriptorBlock.SDB_CentreX   = width / 2;
	ScreenDescriptorBlock.SDB_CentreY   = height / 2;

	ScreenDescriptorBlock.SDB_ProjX     = width / 2;
	ScreenDescriptorBlock.SDB_ProjY     = height / 2;

	ScreenDescriptorBlock.SDB_ClipLeft  = 0;
	ScreenDescriptorBlock.SDB_ClipRight = width;
	ScreenDescriptorBlock.SDB_ClipUp    = 0;
	ScreenDescriptorBlock.SDB_ClipDown  = height;

	// aspect ratio
	d3d.aspectRatio = (float)width / (float)height;

	// the projection is made again from the new size
	SetTransforms();

	return true;
}

// "Use selected settings" in the video menu: the chosen size is written to the settings file, and the screen is set to it
void R_SetCurrentVideoMode()
{
	EnsureModes();

	if (currentMode < 0 || currentMode >= modeCount)
	{
		Con_PrintError("No display mode to change to: this window has none on its list");
		return;
	}

	uint32_t const currentWidth = (uint32_t)modes[currentMode].width;
	uint32_t const currentHeight = (uint32_t)modes[currentMode].height;

	// set the new values in the config file
	Config_SetInt("[VideoMode]", "Width", (int)currentWidth);
	Config_SetInt("[VideoMode]", "Height", (int)currentHeight);

	// save the changes to the config file
	Config_Save();

	// and actually change the resolution
	R_ChangeResolution(currentWidth, currentHeight);
}
