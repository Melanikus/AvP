// A test of the test build for a sandboxed host (sandboxed_host.h). Written 2026-12-04 for the AvP port.
//
// This test is compiled as that build is: with the define it gets (tests/sandboxed_host_build_test.args), which only the MSBuild
// property for it gives the game (win32/VS2026/AvP.vcxproj). tests/sandboxed_host_test.cpp is a released game's side: compiled without
// the define, it checks that a released game never goes on, and that no workflow and no tool of this repository asks for the property.
//
// Nothing of the game runs here but sandboxed_host.h, a header alone.
#include <stdio.h>
#include <string.h>
#include <string>
#include "sandboxed_host.h"

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("%s  %s\n", good ? "ok    " : "FAILED", what.c_str());
	checksFailed += good ? 0 : 1;
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // every line out at once, so a test that stops still shows how far it got
	puts("A test build for a sandboxed host goes on without the no-chain settings, in a Hudson run alone");

	// The mark is put together here, so a search for it finds only the file that really holds it
	std::string const mark = std::string("AVPX-SANDBOXED-") + "HOST-TEST-BUILD: ";

	Check(kSandboxedHost_ThisBuildIsOne, "this is such a build");
	Check(SandboxedHost_GoesOnWithoutTheNoChainSettings(true), "a Hudson run of it goes on where neither no-chain setting can be set");
	Check(!SandboxedHost_GoesOnWithoutTheNoChainSettings(false), "any other run of it doesn't: it sends nothing there, as a released game");
	Check(strncmp(kSandboxedHost_Words, mark.c_str(), mark.size()) == 0,
		"its log words start with the mark a check of a program file can look for");
	Check(strlen(kSandboxedHost_Words) > mark.size() && strlen(kSandboxedHost_Words) < 256,
		"and say more than the mark, and fit whole in one piece of the list's news (relay_list.cpp, kMostNewsLetters: 256)");

	if (checksFailed > 0)
	{
		printf("%d check%s FAILED\n", checksFailed, checksFailed == 1 ? "" : "s");
		return 1;
	}

	printf("Every check passed\n");
	return 0;
}
