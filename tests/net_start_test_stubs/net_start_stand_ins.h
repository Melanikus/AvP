// What networking.cpp needs from the rest of the game, so that tests/net_start_test.cpp can run the real file with nothing else. Written 2026-11-06 by Melanikus for the AvP port.
// tests/net_start_test.args puts this at the top of every file it compiles. Its #pragma include_alias lines, below, send each header of the game that the test leaves out to its stand-in.

#ifndef NET_START_STAND_INS_H
#define NET_START_STAND_INS_H

// THE GAME'S HEADERS THIS TEST LEAVES OUT, AND THE STAND-IN IT TAKES FOR EACH (added 2026-12-18 for the AvP port, before the folder move).
// The compiler looks for a name in quotes first in the folder of the file that asks for it, and only then in the folders this test's settings
// list, in their order. So a stand-in that only had the game's file name was taken only while the game's own file sat somewhere else: after
// the move, networking.h's "pldnet.h" would have found the game's own pldnet.h beside it. And a game file that is taken in place of its
// stand-in doesn't always break the build: with the game's module.h or mp_config.h beside networking.cpp, the test built and passed every
// check (tried 2026-12-18). Until then, console.h, ConfigFile.h and logstring.h were the game's own, read and skipped because this file set
// the marks they look for; a mark the game renamed would have let the whole file in, and the test passed that way too.
// Each line below tells the compiler, before it looks anywhere, to take the stand-in in place of that name, so the game's own file is never
// read, wherever it is. The stand-ins are in net_start_stand_in_for/, a folder name no folder of the game has, and each one sets a mark of
// its own: net_start_test.cpp doesn't build if one of them is missing. A line that asks for one of these headers by any other name isn't sent
// here, so tests/build.ps1 reads the compiler's own list of the files it opened for each file of this test, and fails on a file with one of
// these names that isn't its stand-in, and on a stand-in that nothing opened.
// #pragma include_alias is Microsoft's compiler's own: this test is built only with it (it needs Windows' bcrypt).
#pragma include_alias("3dc.h", "net_start_stand_in_for/3dc.h")
#pragma include_alias("ConfigFile.h", "net_start_stand_in_for/ConfigFile.h")
#pragma include_alias("console.h", "net_start_stand_in_for/console.h")
#pragma include_alias("enet/enet.h", "net_start_stand_in_for/enet/enet.h")
#pragma include_alias(<enet/enet.h>, <net_start_stand_in_for/enet/enet.h>)
#pragma include_alias("equipment.h", "net_start_stand_in_for/equipment.h")
#pragma include_alias("logstring.h", "net_start_stand_in_for/logstring.h")
#pragma include_alias("menus.h", "net_start_stand_in_for/menus.h")
#pragma include_alias("module.h", "net_start_stand_in_for/module.h")
#pragma include_alias("mp_config.h", "net_start_stand_in_for/mp_config.h")
#pragma include_alias("net_relay_v2.h", "net_start_stand_in_for/net_relay_v2.h")
#pragma include_alias("pldnet.h", "net_start_stand_in_for/pldnet.h")
#pragma include_alias("strategy_def.h", "net_start_stand_in_for/strategy_def.h")

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sstream>
#include <string>

// Modified 2026-11-09 by Melanikus for the AvP port (protocol version 2): the test now builds the game's real cryptography too
// (net_crypto_cng.cpp, pq_key_exchange.cpp), which needs Windows' own headers. So GUID and IsEqualGUID are Windows' own now, from the
// smallest windows.h (no COM, no multimedia, no min and max), and the stand-ins below that share a name with a Windows function are
// renamed after it, so the game's calls reach the stand-ins and nothing clashes.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

void LogString(const std::string &logString);

typedef uint32_t NetID;

// Modified 2026-12-18 for the AvP port: the game's files now take in Windows' COM and multimedia headers themselves (networking.cpp asks
// for objbase.h, for CoCreateGuid; net_crypto_cng.cpp and pq_key_exchange.cpp ask for os_header.h, which takes in mmsystem.h, for
// timeGetTime). So both are read here first, with Windows' own declarations of the two, and the two stand-ins below get names of their
// own, mapped on further down the way Sleep's is: the game's calls still reach the stand-ins, and no name is declared two ways.
#include <objbase.h>
#include <mmsystem.h>

// The stand-in for CoCreateGuid: the id it makes is all zeros
inline long NetStartTestCoCreateGuid(GUID *guid)
{
	memset(guid, 0, sizeof(GUID));
	return 0;
}

// The clock is the test's, so that a five-second wait takes no time
extern uint32_t fakeTime;

inline uint32_t NetStartTestTimeGetTime()
{
	return fakeTime;
}

inline void NetStartTestSleep(unsigned long)
{
}

inline void NetStartTestOutputDebugString(const char *)
{
}

#undef Sleep
#define Sleep NetStartTestSleep
#undef OutputDebugString
#define OutputDebugString NetStartTestOutputDebugString
#undef CoCreateGuid
#define CoCreateGuid NetStartTestCoCreateGuid
#undef timeGetTime
#define timeGetTime NetStartTestTimeGetTime

// console.h

void Con_PrintError(const std::string &errorString);
void Con_PrintMessage(const std::string &messageString);
void Con_PrintDebugMessage(const std::string &messageString);

// ConfigFile.h
int Config_GetInt(const std::string &heading, const std::string &variable, int defaultValue);

// gamedef.h and pldnet.h
enum I_NETWORK
{
	I_No_Network,
	I_Host,
	I_Peer
};

struct FakeAvP
{
	I_NETWORK Network;
};

extern FakeAvP AvP;

enum
{
	JOINNETGAME_WAITFORDESC = 1,
	AVPMENU_MULTIPLAYER_CONFIG_JOIN = 1234,
	KEY_ESCAPE = 0,
	LobbiedGame_Server = 1,
	LobbiedGame_Client = 2
};

#define NET_MESSAGEBUFFERSIZE 3072
#define NET_MAXPLAYERS 8   // pldnet.h: the most players a game holds

// One player's place in the game's list, as pldnet.h has it: only the id is read here (Net_NobodyElseCanBeHere counts the other players by it)
struct FakeNetPlayer
{
	NetID playerId;
};

struct FakeNetGameData
{
	int skirmishMode;
	int needGameDescription;
	int levelNumber;
	int joiningGameStatus;
	FakeNetPlayer playerData[NET_MAXPLAYERS];   // the game's players, as pldnet.h's list (0 an empty place); last, so the test's { 0, 0, 0, 0 } still sets the four above
};

extern FakeNetGameData netGameData;
extern int LobbiedGame;

// menus.h. Modified 2026-11-08 by Melanikus for the AvP port: a game from the relays' list, as menus.h has it (relay_list_text.h's sizes)
// Modified 2026-11-09 by Melanikus for the AvP port: the games page's columns, as menus.h has them (Fourth's 562cf963)
#include "relay_list_text.h"

typedef struct
{
	char Name[40];
	int levelIndex;
	char coopLobby;
	uint32_t host;
	uint16_t port;
	GUID Guid;
	bool AllowedToJoin;
	bool throughRelay;
	char relayCode[kRelayCodeLetters];
	char relayRegion[kRelayListRegionLetters + 1];
	char levelName[kRelayListLevelLetters + 1];
	uint16_t gameStyle;
	uint8_t players;
	uint8_t maxPlayers;
	uint8_t relayHostId[kNetIdentityIdBytes];   // added 2026-11-09 by Melanikus for the AvP port: as menus.h has it (protocol version 2; the whole id since item 6)
	int serverLine;   // added 2026-11-11 by Melanikus for the AvP port: which good servers.cfg line listed the game, as menus.h has it (one model for every line)
} SESSION_DESC;

#define MAX_NO_OF_SESSIONS 10
extern SESSION_DESC SessionData[];
extern uint32_t NumberOfSessionsFound;

// mp_config.h
bool IsCustomLevel(int index, int gameType);
int GetLocalMultiplayerLevelIndex(int index, char *levelName, int gameType);

// Added 2026-11-09 by Melanikus for the AvP port (step 7): THE STAND-IN FOR THE CHANNEL TO THE RELAY, IN EVERY FILE THIS TEST BUILDS.
// networking.cpp asks for "net_relay_v2.h", and the compiler looks for a name in quotes first in the folder of the file that asks: 3dc,
// where the real session is. So networking.cpp got the real one while this test got the stand-in (net_start_test_stubs), which then
// couldn't link (handshake A's functions aren't in this test), and would have been two different sessions in one program if it had.
// Asked for here, from this folder, the stand-in is found first; it has the real one's guard (NET_RELAY_V2_H), so 3dc's is never
// read after it, in any file. GitHub's test run found it, as that link error.
// Modified 2026-12-18 for the AvP port: the include_alias line at the top now sends every "net_relay_v2.h" to the stand-in by name, so
// the game's own is never even opened. It is still asked for here, so that every file this test builds has it, as before.
#include "net_relay_v2.h"

#endif
