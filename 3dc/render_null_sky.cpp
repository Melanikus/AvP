// The walls from the fixed buffer and the water's look, for every renderer but Direct3D 9 (the renderer that draws nothing, and OpenGL). Written
// 2026-12-15 for the AvP port.
//
// WHAT IT IS. static_scene.cpp and underwater_view.cpp draw the walls from the fixed buffer and the look under the water, and so they talk to Direct3D 9
// and are not built here. The game's own code, though, sets them while a level loads (projload.cpp), asks them what they hold, and puts them back at
// the next level. This file is those calls and nothing of the drawing: each answers what it answers in a Windows run with -renderheadless
// (render_tripwire.h), where the same files run but nothing they draw reaches a card.
//
// The sun and the sky had stand-ins here too, until sun_light.cpp was built with every renderer (2026-12-15): it keeps its own settings now, and
// draws its pictures through sun_pictures.h.

#include "3dc.h"
#include "logstring.h"
#include "gamedef.h"
#include "view_switches.h"   // SwitchWords_Trim, SwitchWords_Are: the words of a console command

#include <stdio.h>

extern void NewOnScreenMessage(char *messagePtr);   // hud.cpp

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

// ---- THE LOOK UNDER THE WATER (underwater_view.h) ----

namespace
{
	bool underwaterOn = true;      // the console's UNDERWATER, as underwater_view.cpp starts it
	bool underwaterLineOn = false; // the console's UNDERWATERLINE

	// What the console says back: on the screen while the game's main loop runs, and always in the log, as underwater_view.cpp says it
	void Say(char const *words)
	{
		static char message[120];

		snprintf(message, sizeof(message), "%s", words);

		if (AvP.MainLoopRunning)
		{
			NewOnScreenMessage(message);
		}

		LogString(message);
	}

	// A word of ON or OFF (or 1 or 0), or nothing to switch it over. False if it was none of those, with the switch left as it was.
	bool SwitchByWords(char *words, bool *which)
	{
		char const *start = "";
		size_t length = 0;

		SwitchWords_Trim(words ? words : "", &start, &length);

		if (length == 0)
		{
			*which = !*which;
		}
		else if (SwitchWords_Are(start, length, "ON") || SwitchWords_Are(start, length, "1"))
		{
			*which = true;
		}
		else if (SwitchWords_Are(start, length, "OFF") || SwitchWords_Are(start, length, "0"))
		{
			*which = false;
		}
		else
		{
			return false;
		}

		return true;
	}
}

// The look under the water has a pair of shaders, made with the others when the renderer starts (render_start.cpp): there is no shader to make here, so none is
void Underwater_LoadEffect()
{
}

void Underwater_Set(bool lookWanted)
{
	underwaterOn = lookWanted;
}

void UnderwaterLine_Set(bool lineWanted)
{
	underwaterLineOn = lineWanted;
}

void Underwater_LevelStarts()
{
}

void UnderwaterCommand(char *words)
{
	if (!SwitchByWords(words, &underwaterOn))
	{
		Say("UNDERWATER TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	Say(underwaterOn ? "UNDERWATER ON: THE LOOK UNDER AVPX'S WATER IS DRAWN" : "UNDERWATER OFF: NO LOOK UNDER AVPX'S WATER");
}

void UnderwaterLineCommand(char *words)
{
	if (!SwitchByWords(words, &underwaterLineOn))
	{
		Say("UNDERWATERLINE TAKES ON OR OFF, OR NOTHING TO SWITCH IT");
		return;
	}

	Say(underwaterLineOn ? "UNDERWATERLINE ON: A BRIGHT LINE ON THE WATER'S EDGE AT THE EYE" : "UNDERWATERLINE OFF: NO LINE ON THE WATER'S EDGE AT THE EYE");
}

// The tone of the water's look is how the water is drawn: this renderer draws none, so there is no tone to set or to say
void UnderwaterToneCommand(char *)
{
	Say("UNDERWATERTONE: THIS RENDERER DRAWS NO WATER");
}
