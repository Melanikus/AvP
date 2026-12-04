// A TEST BUILD FOR A SANDBOXED HOST. Written 2026-12-04 for the AvP port.
//
// Before the game sends anything to a relay server's list, it tells Windows not to fetch anything while the server's certificate is
// read (relay_list.cpp, CallChecked: the no-chain settings). A certificate can name addresses to fetch its issuer from, and without
// those settings Windows may go there: somewhere the servers.cfg line never named. Some systems that run the game take neither setting
// (Wine 9 and 10 don't know them), and there a game sends nothing at all to the list, and says why.
//
// A test build of our own goes on there instead, but only in a Hudson run (-dev -hudson). It is for one kind of machine alone: a test
// server of ours whose own system lets the game reach the relay's address and nothing else, so nothing can be fetched, whatever a
// certificate names. The certificate's key is still checked against the line, as in every build (CheckTheKey); only the no-chain
// settings are done without. Such a build says so in its log, once a run, in the words below, which only such a build's program holds,
// so a check of a program file can tell one apart.
//
// Such a build is made by hand, outside this repository, with the MSBuild property that gives the define asked about here
// (win32/VS2026/AvP.vcxproj, its one group for it). No build GitHub makes, released or not, asks for it: tests/sandboxed_host_test.cpp
// checks that, and that nothing else in the game's code names the define. tests/sandboxed_host_build_test.cpp is compiled as such a
// build is.
#pragma once

#if defined(AVPX_SANDBOXED_HOST)
constexpr bool kSandboxedHost_ThisBuildIsOne = true;
constexpr char kSandboxedHost_Words[] = "AVPX-SANDBOXED-HOST-TEST-BUILD: this system can't be told to fetch nothing for the relay "
	"server's certificate, and this test build goes on: only the host's own network rules stop any fetch";
#else
constexpr bool kSandboxedHost_ThisBuildIsOne = false;
constexpr char kSandboxedHost_Words[] = "";
#endif

// Whether a call to a relay server's list goes on when neither no-chain setting can be set: in such a build, in a Hudson run, alone
inline bool SandboxedHost_GoesOnWithoutTheNoChainSettings(bool hudsonRunIsOn)
{
	return kSandboxedHost_ThisBuildIsOne && hudsonRunIsOn;
}
