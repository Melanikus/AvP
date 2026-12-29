// render_held.cpp: what AvPx's held features answer, for every renderer but Direct3D 9. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. AvPx's shadows, fixed-buffer walls, surface pictures and per-pixel lights are drawn by
// files that talk to Direct3D 9: shadow_shoot.cpp, shadow_volumes_card.cpp, shadow_debug.cpp, static_scene.cpp,
// static_level_card.cpp, surface_static.cpp, surface_pictures.cpp and pixel_lights.cpp. Those features are held for now: the
// OpenGL renderer draws stock AvP's look first, and they come after. The game's own code still asks them things every frame, so each one's
// questions are answered here, with the answer its own file gives while it is off: nothing is drawn, nothing is kept, and the game draws what
// stock AvP draws. None of these answers touches the game's play: they are all about drawing.
//
// WITHOUT IT a renderer without Direct3D 9 would not link: the game asks these questions every frame. READ FIRST: any one function; they all say "no" or "nothing".
//
// WHAT IS NOT HERE. The fixed-buffer walls a level chooses while it loads, and the counts it reads back, are render_null_sky.cpp's. The sun, its
// sky and the sky's bodies are sun_light.cpp's own, and the look under the water is underwater_view.cpp's own: both are built with every renderer
// since 2026-12-15. When one of the held files is built for a renderer, its answers go from this file.

#include "3dc.h"
#include "shadow_shoot.h"
#include "shadow_volumes_card.h"
#include "shadow_debug.h"
#include "static_level.h"
#include "static_scene.h"
#include "sun_casters.h"
#include "surface_static.h"
#include "surface_pictures.h"
#include "module.h"   // MODULE, which kshape.h's own headers name
#include "kshape.h"   // RENDERVERTEX, which pixel_lights.h names
#include "pixel_lights.h"

#include <stddef.h>
#include <string>

extern int KeptSnap;   // -keptsnap: 0, 1 or 2 (avpx/platform/linux/not_on_this_system_posix.cpp)

// ---- THE SHOT OF THE SHADOWS (shadow_shoot.h): -shadowshoot, the tester's pictures of which polygons stop a light. Off, nothing is kept ----

// -shadowshoot is off: nothing is kept
int ShadowShootOn = 0;
// Whether this frame is one the shot of the shadows is taken in: never
bool ShadowShootFrame = false;

// Whether a polygon stops a light: none does, as nothing is kept
bool ShadowShoot_IsStopped(const void *, int)
{
	return false;
}

// Whether a shape has polygons that stop a light: none has
bool ShadowShoot_ShapeHasStops(const void *)
{
	return false;
}

// How many polygons stopped a light: 0
int ShadowShoot_NumStopped()
{
	return 0;
}

// The level ended: nothing was kept, so nothing to let go
void ShadowShoot_LevelEnded()
{
}

// A pass of the shot starts: nothing is kept
void ShadowShoot_StartPass(int, const float *, const float *, bool)
{
}

// A crossing on a list is noted: nothing is kept
void ShadowShoot_CrossOnList(const float *, int, int, const void *, int)
{
}

// A crossing in the world is noted: nothing is kept
void ShadowShoot_CrossInWorld(const float *, const float *, int, int, const void *, int, ShootRoute, bool)
{
}

// The mark of the crossings noted so far: 0
size_t ShadowShoot_CrossingMark()
{
	return 0;
}

// Forgets the crossings after a mark: there are none
void ShadowShoot_ForgetCrossings(size_t)
{
}

// A group of kept polygons is noted: nothing is kept
void ShadowShoot_NoteKeptGroup(int, int, bool)
{
}

// ---- THE SHADOW VOLUMES KEPT ON THE CARD (shadow_volumes_card.h): there is no store, so nothing is written to one ----

// Whether the card holds the shadow prisms: no, there is no store
bool ShadowVolumesCard_Ready()
{
	return false;
}

// The view the prisms are cut by: nothing is kept
void ShadowVolumesCard_SetView(const float *)
{
}

// The light the prisms are cut for: nothing is kept
void ShadowVolumesCard_SetLight(const float *)
{
}

// Whether the prisms' corners are cut to the -keptsnap grid: no
bool ShadowVolumesCard_CornersAreCut()
{
	return false;
}

// The words shadow_volumes_card.cpp gives when the corners are not cut, for the same -keptsnap
const char *ShadowVolumesCard_CornerWords()
{
	return (KeptSnap != 0) ? "corners exact, because the shader for -keptsnap isn't there" : "corners exact";
}

// The tag put after the shadow prisms' line in the log for -keptsnap: none when it is off, else the words that say the snap shader is missing
const char *ShadowVolumesCard_TagWords()
{
	return (KeptSnap == 0) ? "" : " SNAP MISSING";
}

// Writes a light's prisms into the store: there is none, so no
bool ShadowVolumesCard_Write(int, const float *, const float *, int)
{
	return false;
}

// ---- THE PICTURES OF THE SHADOWS (shadow_debug.h): no capture is ever on ----

// Whether a capture of the shadows' numbers is on: never
bool ShadowCapture_IsOn()
{
	return false;
}

// A line of the capture's numbers is offered: nothing is kept
void ShadowCapture_AddNumbers(const std::string &)
{
}

// ---- THE WALLS FROM THE FIXED BUFFER (static_scene.h, static_level.h, surface_static.h): -staticscene and -staticsurface. Nothing is built,
// so the main list draws every wall, as it does without those launch words ----

// Whether the fixed buffer took a module: no, so the main list draws every wall
bool StaticScene_TookModule(int)
{
	return false;
}

// Whether the fixed buffer took any module: no
bool StaticScene_TookAny()
{
	return false;
}

// Whether this frame's walls are due from the fixed buffer: no
bool StaticScene_WallsAreDue()
{
	return false;
}

// The fixed buffer of this level is built: nothing is built
void StaticLevel_BuildThisLevel()
{
}

// The sun's casters are made from the level's walls, so they go with the level too, as static_level_card.cpp's own release lets them go
// (sun_casters.cpp makes them again when the next level's sun first asks for them)
void StaticLevel_Release()
{
	SunCasters_Release();
}

// Whether a polygon is in the fixed buffer: no
bool StaticLevel_PolygonIsIn(int, int)
{
	return false;
}

// The corners kept in the fixed buffer: none, and *count is 0
const StaticVertex *StaticLevel_KeptVertices(size_t *count)
{
	if (count)
	{
		*count = 0;
	}

	return 0;
}

// The index numbers kept in the fixed buffer: none, and *count is 0
const uint32_t *StaticLevel_KeptIndices(size_t *count)
{
	if (count)
	{
		*count = 0;
	}

	return 0;
}

// The ranges of the fixed buffer drawn this frame: none, and *count is 0
const StaticRange *SurfaceStatic_FrameRanges(int *count)
{
	if (count)
	{
		*count = 0;
	}

	return 0;
}

// ---- THE SURFACE PICTURES (surface_pictures.h) are not here: the renderer that draws with OpenGL has its own (render_gl_surface_pictures.cpp), and the renderer that draws nothing answers
// them in render_null_headless.cpp ----
