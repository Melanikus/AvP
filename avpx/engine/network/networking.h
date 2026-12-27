// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   notes that Net_Receive's buffer must hold NET_MESSAGEBUFFERSIZE bytes
// Modified 2026-11-06 for the AvP port:
//   the build now stops if a message changes while the multiplayer version does not: see net_version_check.h
//   the page of games found can stop the search, so that nothing stays open on the network
//   a message's header says whether it's a system message in a byte, because any number can arrive from another machine
//   a level load answers other machines all the way through
//   the multiplayer version is 103, and the build now stops if a message changes without it: see net_version_check.h
// Modified 2026-11-07 for the AvP port:
//   the list of versions has 105 and 106, which raised the number without a line
//   Net_DescribeConnections, each connection's number and round trip for a tester's mark
// Modified 2026-11-08 for the AvP port:
//   the multiplayer version is 113: a player's state says whether his shoulder lamp is on. The message keeps its size, so only the number tells
//   an older build it can't read that bit
//   Net_NoteFrame and Net_NoteFigureWait, for the report's lines on frames and figures

#ifndef _NETWORKING_H_
#define _NETWORKING_H_

#include "module.h"
#include "strategy_def.h"
#include "equipment.h"
#include "pldnet.h"

// What a network call gives back: NET_OK when it's done, NET_FAIL when it couldn't be, NET_NO_MESSAGES when Net_Receive has nothing more to give. The NET_ERR_ names are DirectPlay's old answers: pldnet.cpp still has a case for each, but no call here gives one back.
enum NetResult
{
	NET_OK,
	NET_FAIL,
	NET_NO_MESSAGES,
	NET_ERR_BUSY,
	NET_ERR_CONNECTIONLOST,
	NET_ERR_INVALIDPARAMS,
	NET_ERR_INVALIDPLAYER,
	NET_ERR_NOTLOGGEDIN,
	NET_ERR_SENDTOOBIG,
	NET_ERR_BUFFERTOOSMALL
};

NetResult Net_Initialise();   // starts ENet and reads the settings file's port and speeds; nothing is opened on the network
void      Net_Deinitialise();   // leaves any game, wipes the game identities and stops ENet; the game exits without it, and net_start_test calls it
void      Net_Disconnect();   // leaves the game: what's waiting goes first, each connection closes with the other end told, the relay's room closes, every key is wiped
// Whether nobody else can be in this game: single player, or a skirmish with no socket open and no other player in the game's list (net_alone.h has the rule
// and says why). The developer's views ask this before they act or draw: with anyone else here they are a wallhack
bool      Net_NobodyElseCanBeHere();
// Whether nobody else can be in this game: single player, or a skirmish with no socket open and no other player in the game's list (net_alone.h has the rule
// and says why). The developer's views ask this before they act or draw: with anyone else here they are a wallhack
bool      Net_NobodyElseCanBeHere();
NetID     Net_HostPlayerID();     // who the host is, as far as this machine has been told; 0 before that, and on the host itself

void      Net_FindAvPSessions();   // empties the list of games found, for the games page to fill from the online list; nothing on this network is asked
int       Net_ConnectingToSession();   // asked each frame while a joiner waits for the game's description: NET_OK to wait on, AVPMENU_MULTIPLAYER_CONFIG_JOIN once it has come, NET_FAIL after Esc or with the host gone
NetID     Net_GetNextPlayerID();   // the host's next player ID: a count from 1, so no two players ever share one
NetResult Net_Send(uint32_t messageType, NetID fromID, NetID toID, uint8_t *messageData, size_t dataSize);   // a game message behind its header: a host sends it to every player it has let in, a joiner to its host
NetResult Net_Receive(uint8_t *messageData, size_t &dataSize); // messageData must hold kMostMessageBytes bytes. Only game messages come out of this: see WHO IS WHO in networking.cpp
NetResult Net_SendSystemMessage(uint32_t messageType, NetID fromID, NetID toID, const void *messageData, size_t dataSize);   // a system message to the host, the one connection a joiner has; NET_FAIL with no host to send to
int       Net_InitLobbiedGame();   // for a game a lobby started (-server, -client): there's no lobby code any more, so it gives back 0, and the game exits
void      Net_ServiceNetwork();   // each frame: ENet's sends and receives, the log's network numbers, the relay's and the handshakes' turns, and a host's upkeep
bool      Net_GameGoesOnWhileInactive(void);   // a network game is going, so it goes on behind another window (win_func.cpp)

// Called all the way through a level load. It answers the other machines, and leaves what they sent waiting for when the level is ready.
void      Net_KeepAnsweringWhileLoading();

// At the end of a load: says in the log how long the longest gap between answers was, because that's what the patience below has to be longer than.
void      Net_SayLongestGapWhileLoading();

uint32_t  Net_JoinGame();   // how many games the list holds; 0 before networking has started
NetResult Net_ConnectToSession(int sessionNumber, char *playerName);   // joins the game at that place on the list, through its relay, sealed; NET_OK once connected, with the request to join sent
NetResult Net_HostGame(char *playerName, char *sessionName, int species, uint16_t gameStyle, uint16_t level);   // hosts a game online (SEALED OR NOTHING, below), or starts a skirmish, which opens no network

// SEALED OR NOTHING (#188). Added 2026-11-10 for the AvP port, for the boundary set 2026-11-09: beyond the home
// network a game is sealed, through the relay, or it doesn't happen. For every game (#175 PR 3a).
//   Modified 2026-11-10 for the AvP port (for beta.2, every game goes over a server's relay): there's no plain game, at home or anywhere.
//   - Net_HostGame hosts online, through the relay of the servers.cfg line the player chose on the host page (RelayList_HostLine, relay_list.h), sealed, or not at
//     all. It never opens on this network instead, and never opens the search port. With no server named, nothing is hosted. A skirmish
//     opens no network at all.
//   - Net_HostFailedWhy: why the last Net_HostGame gave NET_FAIL for one of online play's reasons, in the game's own fixed words. NULL if it
//     didn't fail, or failed for one of the game's older reasons (networking not started, the session or player not made), which the
//     screen says in its own words. When it's only that the server hasn't answered yet, Net_ServerState says kNetServerAsking: the screen
//     waits for it, then hosts again.
const char *Net_HostFailedWhy(void);

// Where the line the player chose to host on stands (relay_list.h's RelayList_HostLine, RelayListLineNow), for a host's screen before
// it hosts, and while it waits. It only reads, so a screen can ask every frame. Modified 2026-11-11 for the AvP port (one
// model for every line).
int const kNetServerNone = 0;      // no server chosen to host on: nothing is hosted until the player chooses one
int const kNetServerAsking = 1;    // the server is being asked, or hasn't been yet, and hasn't answered: wait, then host
int const kNetServerReady = 2;     // the server answered, and it's the one its line names: a host goes online through it
int const kNetServerCantUse = 3;   // the server can't be used just now: why says why (it couldn't be reached, said no, or its keys don't
                                   // match its line), in the game's own fixed words
int const kNetServerNeedsYes = 4;  // the player hasn't said yes to the server in servers.cfg yet (#175's last part, added 2026-11-10): it's
                                   // never asked: the yes is said on the line's own row of the Online page (RelayList_AgreeToTheLineAt)
int Net_ServerState(const char **why);

// Why the last Net_ConnectToSession gave NET_FAIL before it opened anything: a game not through a server's relay, which is plain (modified
// 2026-11-10: every game goes through one). The game's own fixed words, or NULL if it wasn't refused that way.
const char *Net_JoinRefusedWhy(void);


// What a search for games is told about this one, for a game from the co-op campaign page, whose level changes as the host changes its rows.
void Net_SayWhatTheGameIs(uint16_t level, const char *levelName, const char *sessionName, uint8_t coopLobby);

// A host takes this player out of the game, and their address can't come back until the game closes. See coop_lobby.h.
void Net_RemoveThisPlayer(NetID id);

// Was this machine told, as it was let go, that the host had removed it?
bool Net_WasRemovedByTheHost();
int       Net_ConnectingToLobbiedGame(char *playerName);   // a join from a lobby: there's no lobby code any more, so always NET_FAIL

// For a tester's mark (mark_key.cpp): each connection this machine has, by number, with its round trip, such as
// "connection 1 at 45 ms, connection 2 at 120 ms". Never an address. words has room for size characters and always ends with a 0;
// it's empty out of a network game.
void      Net_DescribeConnections(char *words, size_t size);

// For the 10-second report's two lines on frames and figures (net_watch.h). pldnet.cpp tells it each frame's time, in the game's own frame
// time (65536 to a second), and pldghost.cpp tells it each time a figure waited more than 100 ms for news, with how far it then moved.
void      Net_NoteFrame(int frameTime);
void      Net_NoteFigureWait(unsigned int waitedMs, unsigned int jumpMm, bool aPlayer);   // a figure waited waitedMs for news, then moved jumpMm; aPlayer says whether it was a player's or an NPC's

extern NetID AvPNetID;   // this machine's player ID in the game: 0 until it has one (a host takes one from the count, a joiner is given its own, a skirmish uses 100)

static const int kMarker = 'xPvA'; // AvPx

// What goes in front of every message: kMarker, whether it's a system message, its type, and who it's from and for. A host goes by the connection a message came on, never by fromID alone (WHO IS WHO, in networking.cpp).
struct MessageHeader
{
	int marker;
	uint8_t isSystemMessage; // 1 for a system message. A byte rather than a bool, because any number can arrive here from another machine
	uint32_t messageType;
	NetID fromID;
	NetID toID;
};

/*
Version 0 - Original multiplayer + save patch
Version 100 - Added pistol,skeeter (and new levels)
Version 102 - A host answers each client itself, and the game description has the players' names
Version 103 - Two builds made apart from each other both used 103, for different things:
              on the co-op branch, the mode that plays like single player: its own messages and level lists;
              on main, every packet has a checksum, and ENet refuses the kinds of message the game never sends
Version 104 - The host says what each NPC is doing, for that mode (the co-op branch)
Version 105 - An NPC's voice is heard on every machine, for that mode (the co-op branch)
Version 106 - The host says where each platform lift's car is, for that mode (the co-op branch)
Version 107 - Used by builds of the co-op lobby, before it landed. Not this code, and never to be used again
Version 108 - Used by builds of the in-game pages, before they landed. Not this code, and never to be used again
Version 109 - Used by rehearsal builds of the co-op landing, before it landed: the co-op branch with main's network fixes. Never to be used again
Version 110 - 109, and a search's question as big as its answer, so an answer is never bigger than its question
Version 111 - 110, and the co-op campaign lobby: the host's choice, a joiner's answer about the map, and a byte in a game's description
Version 112 - 111, and the in-game co-op pages: who the host is waiting for, in a game's description
Version 113 - 112, and whether a marine player's shoulder lamp is on, in a spare bit after landingNoise in a player's state, for the mode that plays like single player
Version 114 - 113, and a joiner asks the host first: its request to join (its "let me in", with its name) is held until the host answers yes, or closes it with no, busy or no answer
Version 115 - a -dev v2 draft (-dev -netv2), for good: two 115 copies play only if they're the same build (JBLD); never a players' number. Players' v2 will take the next free number (116 or later).
Version 116 - version 2 for every game (#175 PR 3a): through a relay, only its sealed channel, handshakes A and B and sealed datagrams, the listing carrying the host's 48-byte id; no plain game beyond the home network; no same-commit word in the CONNECT
Version 117 - 116, and the open servers (2026-12-02): no access code; a relay only for friends asks for a password ("password":1 with its keys), sent sealed as a PASSWORD message (type 16) before each HOST_OPEN and JOIN
Version 118 - 117, and no approval and no kept identity (2026-12-03): every server open, a password still its own choice; no access request, and a relay's keys that still say "open" refused; a relay whose keys say "playerId":1 gets the player's ID sealed as a PLAYER_ID message (type 17) before each PASSWORD, HOST_OPEN and JOIN (not yet: until the game works the ID out, such a relay is refused); handshake A's keys made fresh for each handshake and each game's identity for each game, none kept

A number any build has ever used, a local test copy included, is never used again for a different protocol. A change takes
the next free number when it lands, not when it's written.
*/
const int kMultiplayerVersion = 118; // this build's network version, not DirectPlay compatible

// Modified 2026-11-10 for the AvP port (#175 PR 3a): protocol version 2's draft, which only -dev -netv2 turned on and which spoke
// 115, is now every game's protocol, at 116 (above). Its switch (Net_V2DraftOn, NetV2DraftAsked, -netv2) is gone, and with it beta.1's
// version 1 relay path and the draft's same-commit rule (JBLD): the version is what two builds must share.

struct MessageHeader; // forward declare the structure
extern const uint32_t kMessageHeaderSize;   // sizeof(MessageHeader), for code that has only the declaration above

// The game fills a buffer of NET_MESSAGEBUFFERSIZE, and the header goes in front of that, so this is the most a message can be.
const size_t kMostMessageBytes = NET_MESSAGEBUFFERSIZE + sizeof(MessageHeader);

// The two kinds of message, by name only: nothing uses them, as the header's isSystemMessage byte says which kind a message is.
enum NetMessageTypes
{
	NET_SYSTEM_MESSAGE,
	NET_GAME_MESSAGE
};

// The system messages' types, by DirectPlay's names. Only two are ever sent: a joiner's NET_CREATEPLAYERORGROUP, its request to join, and the host's NET_SETPLAYERID, its answer; each end refuses any other (HostHearsFromClient, ClientHearsFromHost). NET_PLAYERTYPE_PLAYER is a player's type, NET_ID_ALLPLAYERS a message's "for everyone", and the rest are named only in Net_MessageTypeToString.
enum NetSystemMessages
{
	NETSYS_REQUEST_SESSION_INFO,
	NETSYS_SESSION_INFO,
	NET_CREATEPLAYERORGROUP,

	NET_SETPLAYERID,

	NET_DESTROYPLAYERORGROUP,
	NET_ADDPLAYERTOGROUP,
	NET_DELETEPLAYERFROMGROUP,
	NET_SESSIONLOST,
	NET_HOST,
//	NET_SETPLAYERORGROUPDATA,
//	NET_SETPLAYERORGROUPNAME,
//	NET_SETSESSIONDESC,
//	NET_ADDGROUPTOGROUP,
//	NET_DELETEGROUPFROMGROUP,
//	NET_SECUREMESSAGE,
//	NET_STARTSESSION,
//	NET_CHAT,
//	NET_SETGROUPOWNER,
//	NET_SENDCOMPLETE,
//	NET_PLAYERTYPE_GROUP,
	NET_PLAYERTYPE_PLAYER,
//	NET_RECEIVE_ALL,
	NET_ID_ALLPLAYERS
//	NET_ID_SERVERPLAYER,
};

const int kPlayerNameSize  = 40;   // the room for a player's name, its 0 included
const int kLevelNameSize   = 40;   // the room for a level's name in a game's description, its 0 included
const int kSessionNameSize = 40;   // the room for a game's name in its description, its 0 included

#pragma pack(1)

// What a game says about itself: its host keeps it (netSession, in networking.cpp) and gives it to the online list (relay_list.h). Its size is part of the format, so the line after it stops the build if the size changes.
struct SessionDescription
{
	GUID      guidInstance;
	GUID      guidApplication;
	uint32_t  host;
	uint16_t  port;
	uint32_t  version;
	uint16_t  gameStyle;
	uint16_t  level;
	uint8_t   nPlayers;
	uint8_t   maxPlayers;
	char      levelName[kLevelNameSize];
	char      sessionName[kSessionNameSize];
	uint8_t   coopLobby;   // kCoopLobbyNone, Open or UnderWay: see coop_lobby.h
};
static_assert(sizeof(SessionDescription) == 129, "SessionDescription is kept in a file or sent over the network: its size is part of the format");

// A player as the game knows it: its ID, its type, its name and the network version it speaks. A joiner sends its own to ask to be let in, and the host checks it before anything is made for the joiner (LetClientIn, in networking.cpp).
struct PlayerDetails
{
	NetID	ID;
	uint8_t	type;
	char	name[kPlayerNameSize];
	int		version;   // kMultiplayerVersion: a host won't let in a game that doesn't speak what it speaks
};
static_assert(sizeof(PlayerDetails) == 49, "PlayerDetails is kept in a file or sent over the network: its size is part of the format");

#pragma pack()

extern PlayerDetails thisClientPlayer;   // this machine's own player (Net_CreatePlayer, in networking.cpp, fills it)

// Modified 2026-11-08 for the AvP port: why the last join through the relay failed, in words for the menu's page. Always one of
// the game's own fixed sentences (NetRelay_WhyText, net_relay.h), never text from the network.
const char *Net_RelayJoinFailedWhy();

// Modified 2026-11-08 for the AvP port: the join through a relay waits up to about 26 s, in 50 ms slices. The hook is asked once
// each slice. It keeps the game's window answering Windows, so it isn't marked "Not responding", and gives back false when the player has
// given up (Esc): the join stops at once, and Net_RelayJoinFailedWhy says "the join was given up". The menus set it (a review's
// finding 2). With none set, the wait goes on to its limit.
typedef bool (*NetRelayJoinWaitHook)(void);
void Net_SetRelayJoinWaitHook(NetRelayJoinWaitHook hook);   // sets the hook, or takes it off with NULL

// Where a join through a relay has got to, for the menu's wait hook to say (the online screens): reaching the relay (asking it, and
// its cookie round), or the relay introducing the two ends (their hellos, until READY). None when no join is under way.
int const kNetRelayJoinStepNone = 0;
int const kNetRelayJoinStepReaching = 1;   // asking the relay, and its cookie round
int const kNetRelayJoinStepIntroducing = 2;   // the relay introducing the two ends: their hellos, until READY
int Net_RelayJoinStep();   // one of the three above, for the joining screen's line; it only reads

// The joiner's round trip to its relay, for the ping column and the line in play: in ms, from the channel's own timing once a join has made
// it, for that relay's region; -1 before, or for any other region (modified 2026-11-10 for the AvP port, #175 PR 3a: version
// 1's timing of every relay with plain echoes, before a join, went with version 1). Only reads. Modified again the same day:
// before a join, the games page's own timing of the relay (below).
int Net_JoinerMsToRelay(const char *region);

// (Removed 2026-11-11 for the AvP port, one model for every line: the games page's own timing of the one server's relay.
// Each line's round trip is the list's own visit's, relay_list.h's RelayListLineNow.pingMs.)

// A game from the relays' list (relay_list_text.h's RelayListGame) goes on the list of sessions, to be joined with Net_ConnectToSession like
// one found on this network. False if it isn't one this game can join, or it's on the list already, or the list is full (MAX_NO_OF_SESSIONS):
// nothing is ever written past it. Only on the game's main thread, like the list of sessions.
struct RelayListGame;
// line: the servers.cfg line whose server listed it, by its place (RelayListServerGame.line, which the list's code writes from its own
// visit). The game is joined through that line's relay, with that line's keys, and a game from no line is dropped (added 2026-11-11
// for the AvP port: one model for every line).
bool Net_AddRelaySession(const RelayListGame &game, int line);

// Where a game from the relays' list is on the list of sessions, by its region and its code's 8 letters; -1 if it isn't there
int Net_FindRelaySession(int line, const char *region, const char *code);   // by its line too (2026-11-11)

// THE REQUEST TO JOIN (version 114; networking.cpp says how it works). Every joiner asks the host first, and a person at the host answers.
// The host's side: the oldest request waiting, if there is one, with the joiner's name (as the joiner gave it: hostile, so the screen makes it
// safe to draw) and who it is; and the answer, which does nothing if that request has gone. A test's host lets everyone in without asking.
uint32_t const kNetJoinAnswerWithinMs = 30000;   // unanswered this long, a request counts as no answer
// Which joiner a request to join is: its connection's place and ENet's own number for that connection, so an answer can never reach somebody else who gets the same place later.
struct NetJoinWho
{
	int connection;
	unsigned int connectID;
};
bool Net_JoinRequestWaiting(char *nameOut, size_t nameRoom, NetJoinWho *who);   // true with the waiting joiner's name (nameRoom letters at most, its 0 included) and who it is; false when none waits
void Net_AnswerJoinRequest(NetJoinWho who, bool yes);   // yes lets the joiner in, no closes its connection with kNetJoinRefusedNo; an answer to a request that's gone does nothing
void Net_LetEveryJoinerIn(bool yes);   // for a test's host: yes lets every joiner in without asking

// Why a host closed a joiner's connection before letting it in: ENet's disconnect carries one of these, as kCoopRemovedByTheHost (coop_lobby.h)
unsigned int const kNetJoinRefusedNo = 0x4A4E4F2Eu;         // "JNO.": the host said no
unsigned int const kNetJoinRefusedBusy = 0x4A425359u;       // "JBSY": the host was answering another joiner
unsigned int const kNetJoinRefusedNoAnswer = 0x4A4E4141u;   // "JNAA": nobody answered in time

// The joiner's side: where its request has got to
int const kNetJoinAnswerNone = 0;       // no request: not joining, or not yet connected
int const kNetJoinAnswerWaiting = 1;   // its request has gone, and the host hasn't answered yet
int const kNetJoinAnswerYes = 2;        // let in: the host gave it its player ID
int const kNetJoinAnswerNo = 3;   // the host said no
int const kNetJoinAnswerBusy = 4;   // the host was answering another joiner
int const kNetJoinAnswerNoAnswer = 5;   // the host's limit passed, or the connection closed with no answer
int Net_JoinAnswerNow();   // one of the six above; Waiting becomes NoAnswer a little past the host's own limit

// THE CHECK CODE. Added 2026-11-09 for the AvP port (protocol version 2, CRYPTO.md section 8: "always shown on the join
// screen"). Through a relay, the joiner and its host each work out the same 6 digits from their handshake. The two players read them to
// each other: if they match, nobody sat in the middle. Both calls only read, so a screen can ask every frame.
//   - Net_RelayCheckCodeNow: a joiner's own code, once its handshake with the host is done. False, with "" written, before, after, or
//     in a game that didn't come through a relay.
//   - Net_JoinRequestCheckCode: the host's code for the joiner whose request to join waits (who, as Net_JoinRequestWaiting gave it).
//     False, with "" written, for a joiner on this network (it has no handshake), or a request that's gone or somebody else's.
// out has room for the 6 digits and the 0 that ends them.
size_t const kNetRelayCheckCodeBytes = 7;
bool Net_RelayCheckCodeNow(char out[kNetRelayCheckCodeBytes]);   // the joiner's own code (above)
bool Net_JoinRequestCheckCode(NetJoinWho who, char out[kNetRelayCheckCodeBytes]);   // the host's code for the joiner whose request waits (above)

// THE RELAY ON THE SCREEN. Added 2026-11-09 for the AvP port, for the online screens: the host's news about its relay,
// and the line in play saying which relay the game goes through and how far away it is. Both are read only: asking changes nothing, so a
// screen can ask every frame. A region is the list's text, so the screen makes it safe (OnlineScreens_SafeName) before drawing it.
size_t const kNetRelayRegionLetters = 16;   // relay_list_text.h's kRelayListRegionLetters (networking.cpp checks they're the same)

// What a host going through a relay is doing, for a line on the host's screen each time it changes
int const kNetRelayHostNone = 0;       // not hosting through a relay
int const kNetRelayHostFinding = 1;    // timing the relays the list named, to open the game's room on the nearest
int const kNetRelayHostListed = 2;     // the room is open, and the game is going on the list: region and ms say through which relay, and how far
int const kNetRelayHostNoRelay = 3;    // no relay answered, or none could be used: the game is open on this network only
int const kNetRelayHostRoomGone = 4;   // the room on the relay has gone (why says why), so the game is open on this network instead
// Added 2026-11-10 for the AvP port (#188): an online game that loses its relay can't go on sealed, so it has ended (why says
// why). Nothing reaches the host any more, and nothing on this network can find or join it: the screen ends the game.
int const kNetRelayHostEnded = 5;
// What a host's screen is told about its relay (Net_RelayHostStateNow).
struct NetRelayHostState
{
	unsigned int changes;                     // goes up by one each time what changes, so the screen shows each change once
	int what;                                 // one of kNetRelayHost...
	char region[kNetRelayRegionLetters + 1];  // for Listed: the relay's region; "" otherwise
	int ms;                                   // for Listed: the host's round trip to that relay, from its echoes; 0 otherwise
	const char *why;                          // for RoomGone and Ended: why, in the game's own fixed words (NetRelay_WhyText); NULL otherwise
};
void Net_RelayHostStateNow(NetRelayHostState *state);   // copies the host's news about its relay into state; it only reads

// The relay this game is playing through now, and how far away it is, for the line kept on the screen in play
struct NetRelayPlayState
{
	bool throughRelay;                        // false: not playing through a relay, so no line, and the rest is empty
	bool isHost;
	int line;                                 // the servers.cfg line it's played through (relay_list.h's place), or -1 (added 2026-11-11)
	char region[kNetRelayRegionLetters + 1];  // the relay's region
	int ms;   // -1 while nothing is measured. The host: its round trip to its relay, from the last keep and its answer (one every 15 s), or
	          // from its echoes until the first. A joiner: ENet's round trip to the host, which goes through the relay, so it's what the player
	          // feels. That's -1 until ENet has timed its first acknowledgement, so ENet's starting guess (500 ms) is never shown.
};
void Net_RelayPlayStateNow(NetRelayPlayState *state);   // fills state for the line in play; it only reads

#endif // #ifndef _NETWORKING_
