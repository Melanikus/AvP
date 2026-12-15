// The walls from the fixed buffer, for every renderer but Direct3D 9 (the renderer that draws nothing, and OpenGL). Written 2026-12-15 for the
// AvP port.
//
// WHAT IT IS. static_scene.cpp draws the walls from the fixed buffer, and so it talks to Direct3D 9 and is not built here. The game's own code,
// though, sets it while a level loads (projload.cpp), asks it what it holds, and puts it back at the next level. This file is those calls and
// nothing of the drawing: each answers what it answers in a Windows run with -renderheadless (render_tripwire.h), where the same file runs but
// nothing it draws reaches a card.
//
// The sun, the sky and the look under the water had stand-ins here too, until sun_light.cpp and underwater_view.cpp were built with every
// renderer (2026-12-15): they keep their own settings now. The sun draws its pictures through sun_pictures.h.

#include "3dc.h"   // DISPLAYBLOCK


// ---- THE STATIC SCENE (static_scene.h) ----

// -staticscene and -staticnolivelights, set from the launch words
int StaticSceneOn = 0;
int StaticSceneNoLiveLights = 0;

// What a Windows run with no screen counts: static_scene.cpp counts a frame asked for when the switch is on, whether or not a card could take the route,
// and a frame with walls only when it could (it never can with no card). A level is started (StaticScene_StartLevel) only once the card has its walls,
// which it never has here, so the count goes on from level to level.
static int framesAskedInAllLevel = 0;
static int framesWithWallsInAllLevel = 0;

int StaticScene_FramesAskedThisLevel()
{
	return framesAskedInAllLevel;
}

int StaticScene_FramesWithWallsThisLevel()
{
	return framesWithWallsInAllLevel;
}

void StaticScene_StartChoosing()
{
	if (StaticSceneOn)
	{
		framesAskedInAllLevel++;
	}
}

void StaticScene_OfferModule(const DISPLAYBLOCK *)
{
}

void StaticScene_FinishChoosing()
{
}
