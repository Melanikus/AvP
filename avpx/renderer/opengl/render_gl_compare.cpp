// render_gl_compare.cpp: the whole screen saved at a frame, for comparing two runs, with OpenGL (-renderscreenat=N, -renderscreenevery=K). Written 2026-12-15 for the AvP port.
//
// Direct3D 9 does this in render_compare.cpp: FlipBuffers calls RenderSeam_ScreenBeforeItsShown() right before it shows the frame, and the back buffer, finished, is saved as
// render-screen-f<frame>-old.png in the pictures folder. This is the same call with OpenGL's answer, at the same moment (render_gl.cpp's FlipBuffers calls it right before it swaps
// the buffers; the back buffer is only the frame until then, which is why the call has to be there). The frame is chosen by the same test on the same count
// (GlobalFrameCounter), the file has the same name, and the log says the same line, so a Direct3D run and an OpenGL run asked for the same frame give two pictures of it side
// by side, which a picture taken at so many seconds can't (each program is at its own frame by then).
//
// THE SAVING is the game's own (screen_save_gl.h): it reads the frame back, makes the PNG and writes it as a new file, and is given a path. The run tool (hudson.cpp) saves its pictures with it
// too. (Modified 2026-12-18 for the AvP port: this called the run tool's save, so a developer's tool ran the run tool's code with no run, which tools/check-hudson-asleep.ps1 refuses.)

#include "3dc.h"
#include "render_seam.h"
#include "screen_save_gl.h"   // ScreenSaveGL_ToFile
#include "logstring.h"
#include "utilities.h"   // GetSaveFolderPath

#include <stdio.h>
#include <string>

// The count of frames the game has drawn, the one render_compare.cpp counts by
extern int GlobalFrameCounter;

// Called by FlipBuffers right before the frame is shown: when this is the frame asked for (or every Kth), saves the screen as a PNG named for the frame and says so in the log
void RenderSeam_ScreenBeforeItsShown()
{
	bool const asked = (RenderSeam_ScreenAt > 0 && GlobalFrameCounter == RenderSeam_ScreenAt) ||
		(RenderSeam_ScreenEvery > 0 && GlobalFrameCounter > 0 && GlobalFrameCounter % RenderSeam_ScreenEvery == 0);

	if (!asked)
	{
		return;
	}

	char name[80];

	_snprintf(name, sizeof(name) - 1, "render-screen-f%d-%s.png", GlobalFrameCounter, RenderSeam_New ? "seam" : "old");
	name[sizeof(name) - 1] = 0;

	char const *const folder = GetSaveFolderPath();
	std::string const where = std::string(folder ? folder : "") + "pictures\\";

	CreateDirectoryA(where.c_str(), NULL);

	std::string why;
	bool const saved = ScreenSaveGL_ToFile(where + name, &why);

	if (!saved && !why.empty())
	{
		LogErrorString("render screen: " + why);
	}

	LogString(std::string("render screen: ") + (saved ? "saved " : "couldn't save ") + name);
}
