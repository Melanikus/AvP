// render_gl_compare.cpp: the whole screen saved at a frame, for comparing two runs, with OpenGL (-renderscreenat=N, -renderscreenevery=K). Written 2026-12-15 for the AvP port.
//
// Direct3D 9 does this in render_compare.cpp: FlipBuffers calls RenderSeam_ScreenBeforeItsShown() right before it shows the frame, and the back buffer, finished, is saved as
// render-screen-f<frame>-old.png in the pictures folder. This is the same call with OpenGL's answer, at the same moment (render_gl.cpp's FlipBuffers calls it right before it swaps
// the buffers; the back buffer is only the frame until then, which is why the call has to be there). The frame is chosen by the same test on the same count
// (GlobalFrameCounter), the file has the same name, and the log says the same line, so a Direct3D run and an OpenGL run asked for the same frame give two pictures of it side
// by side, which a picture taken at so many seconds can't (each program is at its own frame by then).
//
// THE SAVING is not written again here: Hudson's own save of the screen (hudson.cpp SaveTheScreen) already reads the frame back, makes the PNG and writes it as a new file, and
// is given a path.

#include "3dc.h"
#include "render_seam.h"
#include "hudson.h"
#include "logstring.h"
#include "utilities.h"   // GetSaveFolderPath

#include <stdio.h>
#include <string>

extern int GlobalFrameCounter;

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

	bool const saved = Hudson_SaveScreenTo(where + name);

	LogString(std::string("render screen: ") + (saved ? "saved " : "couldn't save ") + name);
}
