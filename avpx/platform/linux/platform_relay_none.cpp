// platform_relay_none.cpp: the relay server's list, for a game with no network. Written 2026-12-15 for the AvP port (proof of concept: the headless game
// on Linux).
//
// On Windows relay_list.cpp keeps the list of servers.cfg's lines, asks each server for the games it lists, puts a host's game on the list, and gets a
// relay's keys, all over HTTPS (WinHTTP, Windows' own). The headless game on Linux plays no network game yet and has no HTTPS here, so this file gives
// the names the game asks of the list, and each says what is true with no network: no server line is good, no game is listed, no relay is known and no
// keys can be had. Nothing is asked of anyone, and nothing is listed.
//
// A call that asks for something (a relay's keys, a game's relay, a line's yes) is refused in the library's own way: false, an answer of "refused" with
// its why in fixed words of the game's own, or an empty result with every output wiped, as relay_list.h says for a place out of range. A call that tells
// the list something (a room opened, kept, changed or closed) has nothing to tell, so it does nothing. Whether this build plays online is false.
//
// (The two lists the menus keep of the games found, SessionData and NumberOfSessionsFound, were here until menus.cpp was built on Linux: it defines them.)
// The day relay_list.cpp is built here, the linker will say the names are defined twice: take this file out then.

#include "os_header.h"

#include "net_crypto.h"
#include "relay_list.h"

#include <string.h>

// The words a refusal gives: this build has no network
static const char kNoNetworkWords[] = "this build has no network";

// ---- A host's game: nothing is listed, so there is nothing to tell the list and nothing to take off it
void RelayList_HostIdentity(const uint8_t[kNetIdentityIdBytes])
{
}

// A host's room is opened: nothing is listed, so nothing is told
void RelayList_HostRoomOpened(const char *, const char[kRelayCodeLetters], const uint8_t[kRelayListSecretBytes], uint64_t, int, const SessionDescription &)
{
}

// A host's room is kept: nothing is listed, so nothing is told
void RelayList_HostKept(const uint8_t[kRelayListSecretBytes], uint64_t, int)
{
}

// A host's session changed: nothing is listed, so nothing is told
void RelayList_HostSessionNow(const SessionDescription &)
{
}

// A host's room is closed: nothing is listed, so nothing is taken off
void RelayList_HostRoomClosed(void)
{
}

// The game is quitting: nothing is listed, so nothing to take off
void RelayList_BeforeQuitting(unsigned int)
{
}

// ---- servers.cfg's lines: none is good, and none was refused (the file was never read)
int RelayList_LineCount(void)
{
	return 0;
}

// No line of servers.cfg was refused: 0
int RelayList_RefusedLineCount(void)
{
	return 0;
}

// There is no refused line to give; the outputs are cleared
bool RelayList_RefusedLineAt(int, int *lineNumber, const char **words)
{
	if (lineNumber != NULL)
	{
		*lineNumber = 0;
	}

	if (words != NULL)
	{
		*words = NULL;
	}

	return false;
}

// Why no line is used at all, in the game's own words
const char *RelayList_FileWords(void)
{
	return kNoNetworkWords;
}

// This build does not play online: false
bool RelayList_PlaysOnline(void)
{
	return false;
}

// ---- Finding games: nothing is asked, and no answer ever comes
void RelayList_FindGames(void)
{
}

// No game is found: none listed, the count is 0
bool RelayList_FoundAllGames(RelayListServerGame *, int *count)
{
	if (count != NULL)
	{
		*count = 0;
	}

	return false;
}

// ---- One line, as the pages show it: there is none, so a place is always out of range (false, with out wiped)
bool RelayList_LineNow(int, RelayListLineNow *out)
{
	if (out != NULL)
	{
		memset(out, 0, sizeof(*out));
	}

	return false;
}

// No password: NULL
char *RelayList_PasswordTextOn(int)
{
	return NULL;
}

// Nothing to say about a refused password
void RelayList_PasswordRefusedOn(int)
{
}

// No line to agree to: the output is wiped, false
bool RelayList_LineToAgreeAt(int, RelayListLineToAgree *out)
{
	if (out != NULL)
	{
		memset(out, 0, sizeof(*out));
	}

	return false;
}

// Nothing is agreed to: false
bool RelayList_AgreeToTheLineAt(int)
{
	return false;
}

// ---- Joining: no line, so no relay, and no keys to ask for
bool RelayList_RelayOf(int, uint32_t *address, int *port)
{
	if (address != NULL)
	{
		*address = 0;
	}

	if (port != NULL)
	{
		*port = 0;
	}

	return false;
}

// No relay keys can be had: false
bool RelayList_AskForRelayKeysOn(int, const char *)
{
	return false;
}

// The newest asking has an answer, and it is a refusal in the game's own words: p384 and kem are all 0, as relay_list.h says they are unless the keys came
int RelayList_RelayKeysCameOn(int *place, char region[kRelayListRegionLetters + 1], uint8_t p384[kNetCryptoP384PublicBytes], uint8_t kem[kNetPqKemPublicBytes],
	bool *asksPassword, bool *wantsPlayerId, const char **why)
{
	if (place != NULL)
	{
		*place = -1;
	}

	if (region != NULL)
	{
		region[0] = 0;
	}

	// written with NetCrypto_Wipe, as anything that holds a key is: the compiler can't leave the 0s out (modified 2026-12-17 for the AvP port)
	if (p384 != NULL)
	{
		NetCrypto_Wipe(p384, kNetCryptoP384PublicBytes);
	}

	if (kem != NULL)
	{
		NetCrypto_Wipe(kem, kNetPqKemPublicBytes);
	}

	if (asksPassword != NULL)
	{
		*asksPassword = false;
	}

	if (wantsPlayerId != NULL)
	{
		*wantsPlayerId = false;
	}

	if (why != NULL)
	{
		*why = kNoNetworkWords;
	}

	return kRelayKeysRefused;
}

// ---- Hosting: no line has answered, so none can be chosen, and none is the room's
int RelayList_AnsweredLines(int *, int)
{
	return 0;
}

// This build hosts nothing: false
bool RelayList_HostOn(int)
{
	return false;
}

// No hosting line: -1
int RelayList_HostLine(void)
{
	return -1;
}

// "Never got a connection to the list's server": the why is compared with the library's own words, and ours is neither of its two, so false
bool RelayList_WhyIsNoConnection(const char *)
{
	return false;
}
