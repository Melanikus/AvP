// The names of files that need Direct3D 9, answered plainly for a program without it. Written 2026-12-15 by Melanikus for the AvP port.
//
// Every program that draws with OpenGL (avp_gl on Linux, AvPxGL.exe on Windows) leaves out the files that talk to Direct3D 9 itself (AVP_SOURCES_RENDERER_D3D
// in cmake/avp_sources.cmake). The game calls a few of their names from files that are built; each is answered here, and says in its comment what it stands in
// for. Nothing here pretends a card, a picture or a snapshot exists. When one of those files is built without Direct3D, its stand-in goes from this file.

#include "renderer.h"    // EditorBall, the editor's sky map hooks
#include "star_globe.h"  // StarGlobe_Draw

// ---- the snapshot a level keeps of its static scene (winmain.cpp, avpx/renderer/direct3d9/d3_func.cpp): 0 is "none kept", which is what a run that has not made one reads
int KeptSnap = 0;

// ---- avpx/testing/support/mark_key.cpp (the tester's mark key): a mark saves the picture of the frame as a PNG made with Direct3D's own library, which this program does not
// have, so no mark is made here: the key does nothing, and a mark of a menu page says it did nothing (false), as mark_key.h says it does when it can't mark
void Mark_ReadKey()
{
}

bool Mark_ThisPage(const char *)
{
	return false;
}

// ---- avpx/renderer/direct3d9/editor_sky_map.cpp (the level editor's sky map, drawn on the card): the game never sets the editor's balls or star globe (editor_sky_map.h), and with
// nothing set the real function draws nothing, so this one answers the same. THE STAR GLOBE is drawn here for a renderer that has one (OpenGL's StarGlobe_Draw, render_gl_star_globe.cpp:
// the same stars and gas clouds from the same numbers; the renderer that draws nothing answers false): in the main view's drawing (slot 0), as Direct3D 9's does, with no depth, before the
// editor's own triangles and lines. THE BALLS (the little spheres of the system's bodies) are not drawn on a renderer but Direct3D 9 yet: the hooks keep nothing, a ball's picture is refused,
// and R_EditorSkyMapDrawable says false, which sky_map_balls.cpp asks at every frame (it then draws no balls and says so).
static bool editorGlobeOn = false;
static unsigned int editorGlobeSeed = 0;

void R_SetEditorStarGlobe(bool on, unsigned int seed)
{
	editorGlobeOn = on;
	editorGlobeSeed = seed;
}

void R_SetEditorBalls(const EditorBall *, int)
{
}

bool R_SetEditorBallWrap(int, const unsigned char *, size_t)
{
	return false;
}

bool R_EditorSkyMapDrawable(void)
{
	return false;
}

void EditorSkyMap_Draw(int linesSlot)
{
	if (linesSlot == 0 && editorGlobeOn)
	{
		StarGlobe_Draw(NULL, editorGlobeSeed);
	}
}
