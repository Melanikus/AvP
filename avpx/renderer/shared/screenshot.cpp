// AvP port by Barry Duncan.
//
// screenshot.cpp: the keys that take a screen shot (F8) and run the module-link tool (F7), both in a debug build only. WITHOUT IT a developer would have no key for
// a screen shot. The saving itself is the renderer's (CreateScreenShotImage). READ FIRST: HandleScreenShot.
//
// Modified 2026-11-03 for the AvP port:
//   the module-link file path is written with a size limit; if it does not fit, an error is logged and
//   no file is written;
//   the camera log file path (debug builds only) is built with a size limit
#include "3dc.h"
#include <avp_string.hpp>
#include "screenshot.hpp"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "ourasert.h"
#include "renderer.h"
#include "pheromone.h"
#include "logstring.h"

#include "menus.h"

// The game's record of the screen
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;
// The video mode type in use
extern int VideoModeTypeScreen;
// The keys held now
extern unsigned char KeyboardInput[];
// The keys pressed since the last look, each once
extern unsigned char DebouncedKeyboardInput[];
// The view being drawn
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;

// Loads the modules' data; used by the module-link tool
extern void LoadModuleData();

// For the module-link tool: checks that the player is in a module with a name, and does nothing more
void LogCameraPosForModuleLinking()
{
	if (!playerPherModule) return;
	if (!playerPherModule->name) return;

	char Filename[MAX_PATH];

	// LevelName can hold up to 259 characters for a custom level, so the whole path may not fit. If so, stop here.
	if (_snprintf(Filename, sizeof(Filename) - 1, "avp_rifs/%s.mlf", Env_List[AvP.CurrentEnv]->main) < 0)
	{
		LogErrorString(std::string("module link file path too long: avp_rifs/") + Env_List[AvP.CurrentEnv]->main + ".mlf");
		return;
	}
	Filename[sizeof(Filename) - 1] = '\0';

	// The line: the module's name, ended and padded to a whole 4 bytes, then three places. (Fixed 2026-11-26 for the AvP
	// port: the name comes from the level file, and it was copied in whole, so a name of about 236 letters or more wrote past the 300 bytes.)
	// A name too long for the line is said and left out, before the file is even opened.
	char output_buffer[300];
	size_t const nameLength = strlen(playerPherModule->name);
	size_t const nameRoom = (nameLength + 4) & ~(size_t)3;

	if (nameRoom + sizeof(VECTORCH) + sizeof(MATRIXCH) + sizeof(VECTORCH) > sizeof(output_buffer))
	{
		LogErrorString("the camera's place for module linking: the module's name is too long for its line, so it isn't written");
		return;
	}

	FILE* file = avp_open_userfile(Filename, "ab");
	if (!file )return;

	int length = 0;

	memset(output_buffer, 0, nameRoom);
	memcpy(output_buffer, playerPherModule->name, nameLength);
	length += (int)nameRoom;

	*(VECTORCH*)&output_buffer[length] = playerPherModule->m_world;
	length += sizeof(VECTORCH);
	*(MATRIXCH*)&output_buffer[length] = Global_VDB_Ptr->VDB_Mat;
	length += sizeof(MATRIXCH);
	*(VECTORCH*)&output_buffer[length] = Global_VDB_Ptr->VDB_World;
	length += sizeof(VECTORCH);

	if (length%4 !=0) {
		GLOBALASSERT(0);
	}

	fwrite(&output_buffer[0], 4, length / 4, file);
	fclose(file);
	textprint("Saving camera for module links");
}

// Whether the module-link key (F7) is held, so a press counts once
int SaveCameraPosKeyPressed = 0;
// Whether the module-link helper is on: set by a shift-F7 in a debug build
static BOOL ModuleLinkAssist = FALSE;

// Reads the screen-shot and module-link keys: F8 takes a screen shot, F7 the module-link keys; only in a debug build
void HandleScreenShot()
{
	#ifdef AVP_DEBUG_VERSION

	if (DebouncedKeyboardInput[KEY_F8]) {
		ScreenShot();
	}

	if (KeyboardInput[KEY_F7])
	{
		if (!SaveCameraPosKeyPressed)
		{
			if (KeyboardInput[KEY_LEFTSHIFT] || KeyboardInput[KEY_RIGHTSHIFT])
			{
				ModuleLinkAssist = TRUE;
				DeleteFile("avp_rifs/module.aaa");
			}
			else
			{
				LogCameraPosForModuleLinking();
				SaveCameraPosKeyPressed = 1;
			}
		}
	}
	else {
		SaveCameraPosKeyPressed = 0;
	}
	
	if (AvP.MainLoopRunning && ModuleLinkAssist) {
		LoadModuleData();
	}

	#endif
}

// Defined with the renderer: saves the screen
extern void CreateScreenShotImage();

// Takes a screen shot through the renderer
void ScreenShot()
{
	// in d3_func.cpp
	CreateScreenShotImage();
}
