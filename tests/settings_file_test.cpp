// The settings file must not be able to point the game at anything. Written 2026-11-05 by Melanikus for the AvP port.
//
// AliensVsPredator.cfg is a text file people share, and anyone can edit it. The game used to take the folder its shaders come from out of that file. Point it at another computer on a
// network, and the game would go and fetch shaders from there and run them on the graphics card. So that setting has gone. This test reads the game's source, because a setting like
// that is easy to add back without anyone noticing: any new setting holding text has to be added to the list below, by someone who has thought about what it does with that text.

#include <stdio.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// The top of the repository. /FC in this test's settings makes __FILE__ the whole path of this file.
static std::filesystem::path Top()
{
	return std::filesystem::path(__FILE__).parent_path().parent_path();
}

static std::string SettingsTestFileText(std::filesystem::path const &path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

// The text with its letters made small, so a name looked for in it is found whatever capitals the file spells it with. A source file that said
// #include "configFile.h" was not found by a search for "ConfigFile.h", and an include that Linux would not find either hid from this test.
static std::string SettingsTestSmall(std::string text)
{
	for (char &letter : text)
	{
		if (letter >= 'A' && letter <= 'Z')
		{
			letter = static_cast<char>(letter - 'A' + 'a');
		}
	}

	return text;
}

int main()
{
	std::string const render = SettingsTestFileText(Top() / "avpx" / "renderer" / "direct3d9" / "d3_func.cpp");
	std::string const utilities = SettingsTestFileText(Top() / "avpx" / "engine" / "files" / "utilities.cpp");

	Check(render.find("shaderPath") != std::string::npos, "this test is reading the file that uses the shaders' folder");
	Check(render.find("\"ShaderPath\"") == std::string::npos, "the shaders' folder doesn't come from the settings file");
	// The shaders' folder is "shaders/" beside the game, or "shaders-<name>/" for an exe named AvPx-<name>.exe (shader_folder.h). It is worked out from the exe's own file name alone:
	// the three functions that read a shader each ask shader_folder.cpp for it, and that file reads no setting, no command line and no environment.
	std::string const shaderFolder = SettingsTestSmall(SettingsTestFileText(Top() / "avpx" / "engine" / "files" / "shader_folder.cpp"));
	size_t asks = 0;

	for (size_t at = render.find("std::string const &shaderPath = ShaderFolder_ForThisExe();"); at != std::string::npos; at = render.find("std::string const &shaderPath = ShaderFolder_ForThisExe();", at + 1))
	{
		asks++;
	}

	Check(shaderFolder.find("shaderfolder_choose") != std::string::npos, "this test is reading the file that picks the shaders' folder");
	Check(asks == 3 && render.find("static const std::string shaderPath") == std::string::npos, "the three functions that read a shader take the folder from the exe's own file name");
	Check(shaderFolder.find("config_get") == std::string::npos && shaderFolder.find("configfile.h") == std::string::npos, "and that choice reads no setting");
	Check(shaderFolder.find("getcommandline") == std::string::npos && shaderFolder.find("getenv") == std::string::npos, "no command line and no environment");
	Check(utilities.find("\"CommandLine\"") == std::string::npos, "and a command line doesn't come from there either");

	// Every file that reads text from the settings. A number or a yes or no can't name a place, but text can.
	// view_settings.cpp is on the list because it takes only four exact words, three keys' numbers and the HUD size's number (1 to 3 digits, hud_scale.cpp),
	// and no file or folder is named by them.
	// relay_list.cpp was on the list for -dev's RelayServer, until the server became a line of servers.cfg (modified 2026-11-10 by Melanikus for
	// the AvP port, #175): it reads no settings at all now, so it's off the list, and the check below holds it to that. servers.cfg is its own
	// file beside bin\, read by its own hostile reader (avpx/engine/network/servers_cfg.cpp), and nothing in it is ever a path.
	std::set<std::string> const allowed = { "ConfigFile.cpp", "ConfigFile.h", "view_settings.cpp" };
	int filesLookedAt = 0;
	std::string const relayList = SettingsTestFileText(Top() / "avpx" / "engine" / "network" / "relay_list.cpp");

	// (Modified 2026-11-11 by Melanikus for the AvP port: every line's own state, as the one server's name went, rule J)
	Check(relayList.find("bool RelayList_LineNow(int place, RelayListLineNow *out)") != std::string::npos, "this test is reading the file that finds the relay servers");
	// Looked for with small letters in the file's small letters, so a spelling of the include with other capitals can't hide from it
	std::string const relayListSmall = SettingsTestSmall(relayList);
	Check(relayListSmall.find(SettingsTestSmall("Config_Get")) == std::string::npos && relayListSmall.find(SettingsTestSmall("ConfigFile.h")) == std::string::npos,
		"and the relay server doesn't come from the settings file in any way: no setting of any kind is read there");

	for (char const *folder : { "avpx", "projects" })
	{
		for (auto const &entry : std::filesystem::recursive_directory_iterator(Top() / folder))
		{
			std::string const extension = entry.path().extension().string();

			if (!entry.is_regular_file() || (extension != ".cpp" && extension != ".c" && extension != ".h" && extension != ".hpp"))
			{
				continue;
			}

			filesLookedAt++;

			if (SettingsTestFileText(entry.path()).find("Config_GetString(") != std::string::npos)
			{
				std::string const name = entry.path().filename().string();

				Check(allowed.count(name) == 1, name + " reads text from the settings: it has to be on this test's list, once someone has checked what it does with that text");
			}
		}
	}

	Check(filesLookedAt > 100, "the search really went through the game's source");

	if (checksFailed)
	{
		printf("FAILED: %d checks\n", checksFailed);
		return 1;
	}

	printf("all settings file checks passed\n");
	return 0;
}
