// net_alone_test.cpp: CAN NOBODY ELSE BE IN THIS GAME? The rule the developer's views ask before they act or draw (avpx/engine/network/net_alone.h), and the
// places in the game's source that must ask it. Written 2026-12-23 for the AvP port.
// The developer's views show what walls hide, so with any other person in the game they are a wallhack and stay off (Tao 1). Tried: single player; a skirmish
// alone; a skirmish's flag with a socket open or with another player in the list (the flag alone must never be enough); a real network game; numbers that
// can't be real. Then SOURCE rows: the network's own function hands the rule the socket and the list, and each developer's view asks that function.
//
// Each check prints "ok" or "FAILED"; the test gives back 1 when any failed.

#include <stdio.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "net_alone.h"
#include "source_slice.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());
	checksRun++;

	if (!good)
	{
		checksFailed++;
	}
}

// One source file, with Windows line ends made plain so the text below can say what it means. A file that can't be read is a failed check
static std::string ReadSourceFile(char const *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		std::string const text = all.str();
		plain.reserve(text.size());

		for (char const letter : text)
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	Check(!plain.empty(), std::string("the source file ") + name + " can be read");
	return plain;
}

// The text from one marker up to the next (source_slice.h). A marker that isn't there is a failed check of its own, named by the marker.
static std::string Between(std::string const &text, std::string const &from, std::string const &to)
{
	return SourceSlice(text, from, to, kSliceEndAfterTheStart, [](const std::string &why) { Check(false, why.c_str()); });
}

static bool Has(std::string const &text, std::string const &part)
{
	return text.find(part) != std::string::npos;
}

// How many times a piece of text is in another
static int CountOf(std::string const &text, std::string const &part)
{
	int count = 0;

	for (std::string::size_type at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size()))
	{
		count++;
	}

	return count;
}

// The game's own source files (avpx, .cpp .h .hpp) that hold a piece of text, by their names from avpx on, with / between; at most kMostFiles are looked at
static std::vector<std::string> GameFilesWith(char const *part, int *looked)
{
	int const kMostFiles = 20000;
	std::vector<std::string> found;
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	*looked = 0;

	if (tests == std::string::npos)
	{
		return found;
	}

	std::filesystem::path const top = std::filesystem::path(path.substr(0, tests)) / "avpx";
	std::error_code problem;

	for (std::filesystem::recursive_directory_iterator at(top, problem), end; !problem && at != end && *looked < kMostFiles; at.increment(problem))
	{
		std::string const kind = at->path().extension().string();

		if (!at->is_regular_file(problem) || (kind != ".cpp" && kind != ".h" && kind != ".hpp"))
		{
			continue;
		}

		(*looked)++;
		std::ifstream file(at->path(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		if (all.str().find(part) != std::string::npos)
		{
			found.push_back(std::filesystem::relative(at->path(), top, problem).generic_string());
		}
	}

	return found;
}

static bool OnlyThese(std::vector<std::string> const &found, std::vector<std::string> const &allowed)
{
	for (std::string const &name : found)
	{
		bool known = false;

		for (std::string const &one : allowed)
		{
			known = known || name == one;
		}

		if (!known)
		{
			printf("        (found in %s)\n", name.c_str());
			return false;
		}
	}

	return true;
}

int main()
{
	printf("The rule\n");
	Check(NetAlone_NobodyElseCanBeHere(true, false, false, 0), "single player: nobody else can be here");
	Check(NetAlone_NobodyElseCanBeHere(false, true, false, 0), "a skirmish with no socket open and nobody else in the list: nobody else can be here");
	Check(!NetAlone_NobodyElseCanBeHere(false, true, true, 0), "A PEER CAN BE PRESENT = OFF: the skirmish's flag with a socket open is not alone");
	Check(!NetAlone_NobodyElseCanBeHere(false, true, false, 1), "A PEER PRESENT = OFF: the skirmish's flag with another player in the list is not alone");
	Check(!NetAlone_NobodyElseCanBeHere(false, true, true, 3), "nor with both");
	Check(!NetAlone_NobodyElseCanBeHere(false, false, false, 0), "a network game that is no skirmish is never alone, even before anyone has joined and with its socket gone");
	Check(!NetAlone_NobodyElseCanBeHere(false, false, true, 0) && !NetAlone_NobodyElseCanBeHere(false, false, true, 7), "a hosted or joined game: someone can be here");
	Check(!NetAlone_NobodyElseCanBeHere(false, true, false, -1) && !NetAlone_NobodyElseCanBeHere(false, true, false, 2147483647), "a count that can't be real is not none");

	printf("\nSOURCE: the network gives the rule its own numbers\n");
	std::string const networking = ReadSourceFile("avpx/engine/network/networking.cpp");
	std::string const asks = Between(networking, "bool Net_NobodyElseCanBeHere()", "\n}\n");

	Check(Has(asks, "return NetAlone_NobodyElseCanBeHere(AvP.Network == I_No_Network, netGameData.skirmishMode != 0, host != NULL || ServerPeer != NULL, others);"),
		"whether it is a network game, the skirmish's flag, whether the host object or a server's peer is there, and the others in the list");
	Check(Has(asks, "for (int i = 0; i < NET_MAXPLAYERS; i++)") && Has(asks, "others += (id != 0 && id != AvPNetID) ? 1 : 0;"), "the others are every place of the list that holds an id that is not this machine's");
	Check(Has(networking, "static ENetHost *host = NULL;"), "one host object for the game's socket, a host's and a joiner's alike");

	std::string const hosting = Between(networking, "NetResult Net_HostGame(", "\n}\n");

	Check(Has(hosting, "\tif (!netGameData.skirmishMode)\n\t{\n\t\tif (!LobbiedGame)") && Has(hosting, "// fake multiplayer (skirmish mode) - need to set the id to an non zero value"),
		"and a skirmish is hosted in the branch that makes no host object");

	printf("\nSOURCE: the one host object is the only way two machines meet\n");
	Check(CountOf(networking, "Net_MakeENetHost(") == 2 && CountOf(networking, "host = Net_MakeENetHost(") == 2, "the network makes a host in two places, a game's host and a joiner, and both keep it in the one host object");
	Check(!Has(networking, "enet_host_create("), "and never makes one any other way");

	int looked = 0;
	std::vector<std::string> const creators = GameFilesWith("enet_host_create(", &looked);

	Check(looked > 500 && looked < 20000, "the game's source files could be walked");
	Check(creators.size() >= 1 && OnlyThese(creators, { "engine/network/net_host.cpp", "platform/linux/platform_enet_none.cpp" }),
		"in the whole game only net_host.cpp makes a network host (and the stand-in for a machine with no network): a second way in must come through net_alone.h first");

	std::vector<std::string> const makers = GameFilesWith("Net_MakeENetHost(", &looked);

	Check(OnlyThese(makers, { "engine/network/net_host.cpp", "engine/network/net_host.h", "engine/network/networking.cpp" }), "and only the network asks net_host.cpp for one");

	printf("\nSOURCE: every developer's view asks it\n");
	std::string const render = ReadSourceFile("avpx/renderer/shared/d3d_render.cpp");

	Check(Has(Between(render, "static bool DevKeysCanAct()", "\n}"), "return DevMode && Net_NobodyElseCanBeHere() && PlayerKeysCanAct();"), "the developer's keys (the dev views' key, F7, F8, the shoot tool's)");
	Check(Has(Between(render, "static void KeepDeveloperToolsOutOfNetworkGames()", "\n}"), "if (Net_NobodyElseCanBeHere())\n\t{\n\t\treturn;"), "what puts the developer's tools back each frame");
	Check(Has(Between(render, "static void KeepTheSnowColourViewOutOfNetworkGames()", "\n}"), "if (!Net_NobodyElseCanBeHere() && AvPxSnowAlphaTest_On())"), "the snow's colour view, whatever the launch said");
	Check(Has(render, "if (!AlienWaysViewSwitchedOn || !Net_NobodyElseCanBeHere())"), "the alien ways' view's own drawing");
	Check(Has(render, "if (!NormalLinesOn || ToyShadowsMode != kToyViewFinal || !Net_NobodyElseCanBeHere())"), "the normal lines' own drawing");
	Check(Has(Between(render, "static bool ReliefToolsCanAct(char const *name)", "\n}"), "if (DevMode && Net_NobodyElseCanBeHere())"), "the relief's tools");
	Check(!Has(Between(render, "static bool DevKeysCanAct()", "\n}"), "skirmishMode") && !Has(render, "netGameData.skirmishMode"), "and none of them reads the skirmish's flag itself: the flag alone is never enough");
	Check(Has(Between(render, "static void ToyShadows_Draw()\n{", "\n}\n"), "KeepDeveloperToolsOutOfNetworkGames();"), "it is asked every frame: what puts the tools back runs with the frame's shadows, not once at a level's start");

	printf("\n%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
