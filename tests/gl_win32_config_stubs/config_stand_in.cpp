// config_stand_in.cpp: a stand-in for the game's config file (avpx/engine/files/ConfigFile.cpp), for the unit tests that compile avpx/platform/windows/platform_gl_win32.cpp. Written 2026-12-15 for the AvP port.
//
// WHY: since 2026-12-15 platform_gl_win32.cpp asks Config_GetBool for the setting both renderers wait for the screen by ([VideoMode] UseVSync). The real ConfigFile.cpp needs the game's
// save-folder path, its string helpers and its file writer, none of which these tests have, so they stop at the link. These tests draw nothing that depends on the setting: the answer
// they get is the default the caller gave, as with a config file that says nothing. (The real file's own answers are tried where the real file is: the game.)

#include "ConfigFile.h"

bool Config_GetBool(const std::string &heading, const std::string &variable, bool defaultValue)
{
	(void)heading;
	(void)variable;
	return defaultValue;
}
