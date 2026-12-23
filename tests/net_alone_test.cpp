// net_alone_test.cpp: CAN NOBODY ELSE BE IN THIS GAME? The rule the developer's views ask before they act or draw (avpx/engine/network/net_alone.h), and the
// places in the game's source that must ask it. Written 2026-12-23 for the AvP port.
// The developer's views show what walls hide, so with any other person in the game they are a wallhack and stay off (Tao 1). Tried: single player; a skirmish
// alone; a skirmish's flag with a socket open or with another player in the list (the flag alone must never be enough); a real network game; numbers that
// can't be real. Then SOURCE rows: the network's own function hands the rule the socket and the list, and each developer's view asks that function.
//
// Each check prints "ok" or "FAILED"; the test gives back 1 when any failed.

#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>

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

	printf("\nSOURCE: every developer's view asks it\n");
	std::string const render = ReadSourceFile("avpx/renderer/shared/d3d_render.cpp");

	Check(Has(Between(render, "static bool DevKeysCanAct()", "\n}"), "return DevMode && Net_NobodyElseCanBeHere() && PlayerKeysCanAct();"), "the developer's keys (the dev views' key, F7, F8, the shoot tool's)");
	Check(Has(Between(render, "static void KeepDeveloperToolsOutOfNetworkGames()", "\n}"), "if (Net_NobodyElseCanBeHere())\n\t{\n\t\treturn;"), "what puts the developer's tools back each frame");
	Check(Has(Between(render, "static void KeepTheSnowColourViewOutOfNetworkGames()", "\n}"), "if (!Net_NobodyElseCanBeHere() && AvPxSnowAlphaTest_On())"), "the snow's colour view, whatever the launch said");
	Check(Has(render, "if (!AlienWaysViewSwitchedOn || !Net_NobodyElseCanBeHere())"), "the alien ways' view's own drawing");
	Check(Has(render, "if (!NormalLinesOn || ToyShadowsMode != kToyViewFinal || !Net_NobodyElseCanBeHere())"), "the normal lines' own drawing");
	Check(Has(Between(render, "static bool ReliefToolsCanAct(char const *name)", "\n}"), "if (DevMode && Net_NobodyElseCanBeHere())"), "the relief's tools");
	Check(!Has(Between(render, "static bool DevKeysCanAct()", "\n}"), "skirmishMode") && !Has(render, "netGameData.skirmishMode"), "and none of them reads the skirmish's flag itself: the flag alone is never enough");

	printf("\n%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
