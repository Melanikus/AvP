// The names of files that need Direct3D 9, answered plainly for a program without it. Written 2026-12-15 by Melanikus for the AvP port.
//
// Every program that draws with OpenGL (avp_gl on Linux, AvPxGL.exe on Windows) leaves out the files that talk to Direct3D 9 itself (AVP_SOURCES_RENDERER_D3D
// in cmake/avp_sources.cmake). The game calls a few of their names from files that are built; each is answered here, and says in its comment what it stands in
// for. Nothing here pretends a card, a picture or a snapshot exists. When one of those files is built without Direct3D, its stand-in goes from this file.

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
// nothing set the real function draws nothing, so this one, which draws nothing, answers the same
void EditorSkyMap_Draw(int)
{
}
