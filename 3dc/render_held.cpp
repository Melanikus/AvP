// render_held.cpp: what AvPx's held features answer, for every renderer but Direct3D 9. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. AvPx's shadows, sun, sky bodies, fixed-buffer walls, surface pictures, per-pixel lights and look under the water are drawn by
// files that talk to Direct3D 9: shadow_shoot.cpp, shadow_volumes_card.cpp, shadow_debug.cpp, sun_light.cpp, static_scene.cpp,
// static_level_card.cpp, surface_static.cpp, surface_pictures.cpp, pixel_lights.cpp and underwater_view.cpp. Those features are held for now: the
// OpenGL renderer draws stock AvP's look first, and they come after. The game's own code still asks them things every frame, so each one's
// questions are answered here, with the answer its own file gives while it is off: nothing is drawn, nothing is kept, and the game draws what
// stock AvP draws. None of these answers touches the game's play: they are all about drawing.
//
// WHAT IS NOT HERE. The settings a level puts on the sun, the sky and the water, and reads back, are render_null_sky.cpp's; the sun itself is
// render_null.cpp's. When one of the held files is built for a renderer, its answers go from this file.

#include "3dc.h"
#include "star_system.h"
#include "sun_light.h"
#include "shadow_shoot.h"
#include "shadow_volumes_card.h"
#include "shadow_debug.h"
#include "static_level.h"
#include "static_scene.h"
#include "surface_static.h"
#include "surface_pictures.h"
#include "module.h"   // MODULE, which kshape.h's own headers name
#include "kshape.h"   // RENDERVERTEX, which pixel_lights.h names
#include "pixel_lights.h"
#include "underwater_view.h"

#include <stddef.h>
#include <string>

extern int KeptSnap;   // -keptsnap: 0, 1 or 2 (posix/not_on_this_system_posix.cpp)

// ---- THE SHOT OF THE SHADOWS (shadow_shoot.h): -shadowshoot, the tester's pictures of which polygons stop a light. Off, nothing is kept ----

int ShadowShootOn = 0;
bool ShadowShootFrame = false;

bool ShadowShoot_IsStopped(const void *, int)
{
	return false;
}

bool ShadowShoot_ShapeHasStops(const void *)
{
	return false;
}

int ShadowShoot_NumStopped()
{
	return 0;
}

void ShadowShoot_LevelEnded()
{
}

void ShadowShoot_StartPass(int, const float *, const float *, bool)
{
}

void ShadowShoot_CrossOnList(const float *, int, int, const void *, int)
{
}

void ShadowShoot_CrossInWorld(const float *, const float *, int, int, const void *, int, ShootRoute, bool)
{
}

size_t ShadowShoot_CrossingMark()
{
	return 0;
}

void ShadowShoot_ForgetCrossings(size_t)
{
}

void ShadowShoot_NoteKeptGroup(int, int, bool)
{
}

// ---- THE SHADOW VOLUMES KEPT ON THE CARD (shadow_volumes_card.h): there is no store, so nothing is written to one ----

bool ShadowVolumesCard_Ready()
{
	return false;
}

void ShadowVolumesCard_SetView(const float *)
{
}

void ShadowVolumesCard_SetLight(const float *)
{
}

bool ShadowVolumesCard_CornersAreCut()
{
	return false;
}

// The words shadow_volumes_card.cpp gives when the corners are not cut, for the same -keptsnap
const char *ShadowVolumesCard_CornerWords()
{
	return (KeptSnap != 0) ? "corners exact, because the shader for -keptsnap isn't there" : "corners exact";
}

const char *ShadowVolumesCard_TagWords()
{
	return (KeptSnap == 0) ? "" : " SNAP MISSING";
}

bool ShadowVolumesCard_Write(int, const float *, const float *, int)
{
	return false;
}

// ---- THE PICTURES OF THE SHADOWS (shadow_debug.h): no capture is ever on ----

bool ShadowCapture_IsOn()
{
	return false;
}

void ShadowCapture_AddNumbers(const std::string &)
{
}

// ---- THE SUN'S LIGHT, ITS SKY AND THE SKY'S BODIES (sun_light.h) ----
// Each answer is sun_light.cpp's for a level with no sun and no star system: stock AvP's sky. The sun a level sets is still kept
// (render_null.cpp, render_null_sky.cpp); it is only not drawn yet.

bool SunLight_LightsNow()
{
	return false;
}

bool SunLight_SkyBodiesUp()
{
	return false;
}

bool SunLight_DayIsRunning()
{
	// render_null_sky.cpp never moves the sun by the clock, so no day runs
	return false;
}

// The clouds keep the level's own colour: a light of full white takes nothing from it
void SunLight_CloudLight(int *light)
{
	for (int colour = 0; colour < 3; colour++)
	{
		light[colour] = 255;
	}
}

// The colour behind the sky: black, as stock AvP fills it
void SunLight_SkyFill(int *sky)
{
	for (int colour = 0; colour < 3; colour++)
	{
		sky[colour] = 0;
	}
}

// As much of the clouds as the sky's share of light leaves: with no star system to cover the star, the share the level set
float SunLight_CloudsLeft()
{
	return SunLight_SkyLeft();
}

// All the level's stars, as on a night: no sun is up to hide them
float SunLight_StarsShow()
{
	return 1.0f;
}

bool SunLight_HidesTheStars()
{
	return false;
}

// With no star system there is no air of one's own to dim them, and no body in the sky to stand in front of one
float SunLight_StarsThroughTheAir()
{
	return 1.0f;
}

bool SunLight_HidesTheStar(const float *)
{
	return false;
}

// No sun's name on the screen
const char *SunLight_Label()
{
	return 0;
}

// ---- THE WALLS FROM THE FIXED BUFFER (static_scene.h, static_level.h, surface_static.h): -staticscene and -staticsurface. Nothing is built,
// so the main list draws every wall, as it does without those launch words ----

bool StaticScene_TookModule(int)
{
	return false;
}

bool StaticScene_TookAny()
{
	return false;
}

bool StaticScene_WallsAreDue()
{
	return false;
}

void StaticLevel_BuildThisLevel()
{
}

void StaticLevel_Release()
{
}

bool StaticLevel_PolygonIsIn(int, int)
{
	return false;
}

const StaticVertex *StaticLevel_KeptVertices(size_t *count)
{
	if (count)
	{
		*count = 0;
	}

	return 0;
}

const uint32_t *StaticLevel_KeptIndices(size_t *count)
{
	if (count)
	{
		*count = 0;
	}

	return 0;
}

const StaticRange *SurfaceStatic_FrameRanges(int *count)
{
	if (count)
	{
		*count = 0;
	}

	return 0;
}

// ---- THE SURFACE PICTURES (surface_pictures.h): Relief and the per-pixel lights read them. None is made ----

bool SurfacePictures_ReliefCouldRun()
{
	return false;
}

bool SurfacePictures_ReliefCanRun()
{
	return false;
}

IDirect3DTexture9 *SurfacePictures_Colour()
{
	return 0;
}

// The words surface_pictures.cpp gives before its first frame
const char *SurfacePictures_ShaderUsedLast()
{
	return "nothing yet";
}

// ---- THE PER-PIXEL LIGHTS (pixel_lights.h): no light is left out of the corners' own lighting for them, so a see-through corner gets
// nothing more ----

void PixelLights_ForgetLeftOut()
{
}

void PixelLights_NoteLeftOut(LIGHTBLOCK *)
{
}

void PixelLights_LightSeeThroughCorner(RENDERVERTEX *, int)
{
}

// ---- THE LOOK UNDER THE WATER (underwater_view.h): its settings are render_null_sky.cpp's; nothing is drawn ----

void Underwater_Draw(IDirect3DTexture9 *, bool)
{
}
