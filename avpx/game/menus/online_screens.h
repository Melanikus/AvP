// The online-play screens' own sums and words: the spinning alien tail, the names from the network made safe to draw, the rows of the
// games page kept steady while it refreshes, and the fixed words every screen says. Written 2026-11-09 by Melanikus for the AvP port.
//
// Nothing in here draws, reads a file or touches the network. It only works things out, so tests/online_screens_test.cpp can check all of it
// without the game. online_screens_page.cpp is the part that draws, with the game's own fonts and pictures.
//
// The screens, by the short names the code and its comments use for them (docs/online-play.md says what a player sees on each):
//   J1 looking for games, J2 the list of games, J3 joining through a relay, J4 asking the host, J5 the host's answer: the joiner's.
//   H1 someone asks to join, H2 the relay's news: the host's.
//
// Everything that comes from the network (a game's name, a player's name) is hostile until it's been through OnlineScreens_SafeName.
//
// Modified 2026-11-09 by Melanikus for the AvP port: the check code's words, and the words for a host that's another v2 test build.

#ifndef ONLINE_SCREENS_H
#define ONLINE_SCREENS_H

#include <stddef.h>
#include <stdint.h>

#include "relay_list_text.h"

// ---- The spinning tail

// The tail's measures. kOnlineTailPieces is how many pieces it is made of (piece 0 the blade, the rest the bones behind it); kOnlineTailTurnMs how long one turn takes; kOnlineTailSmallest and kOnlineTailBiggest the sizes it is kept between; kOnlineTailFarthest how far from the screen's middle its middle may be.
enum
{
	kOnlineTailPieces = 16,        // piece 0 is the blade at the tip, and 1 to 15 are the bones behind it, from the tip back
	kOnlineTailTurnMs = 1500,      // one whole turn takes this long, by the clock, so it turns as fast at any frame rate
	kOnlineTailSmallest = 4,       // the tail's size, in the menus' 640 by 480: a size outside these is taken as the nearest of them
	kOnlineTailBiggest = 200,
	kOnlineTailFarthest = 10000    // and its middle is kept this close to the screen, so no sum can overflow
};

// One corner, where the screen's pixel grid has it. Whole numbers, because that's what the game's HUD quads take (VertexTag).
struct OnlineTailCorner
{
	int x, y;
};

// One piece of the tail: four corners, in order round its edge, so the two triangles the game splits a quad into (corners 0, 1 and 2, and
// 2, 1 and 3, as the HUD's quad hands them over) cover it whole. And how bright it is, 0 to 255: the tip is brightest, the base dimmest.
struct OnlineTailPiece
{
	OnlineTailCorner corner[4];
	int brightness;
};

// The tail as it is ms milliseconds into its turning, curled round (centreX, centreY), size pixels out from it. It's an alien's tail curled
// into a ring, the blade leading and the bones trailing behind it round about five sixths of the circle, so a turning ring with a gap
// reads as "waiting", the way a loading circle does. ms can be any value: only where it is in the turn matters.
void OnlineTail_Shape(uint32_t ms, int centreX, int centreY, int size, OnlineTailPiece pieces[kOnlineTailPieces]);

// ---- Names from the network

// Copies a name from the network into to (which holds toSize bytes), reading at most mostBytes of from, and stopping at its first 0.
// Only the letters the game's fonts have are kept, the printable ones from the space (32) to the tilde (126); every other byte becomes a
// question mark, so a name can't draw a letter from outside the font's picture, or move the text with a control character. to always ends
// with a 0. A toSize of 0 writes nothing.
void OnlineScreens_SafeName(const char *from, size_t mostBytes, char *to, size_t toSize);

// Shortens text, where it is, until it's no wider than mostWidth, by the game's own letter widths (widthOf). Text that had to be shortened
// ends with two dots, so nobody takes a shortened name for the whole one. widthOf gets each letter as a number from 0 to 255.
void OnlineScreens_FitToWidth(char *text, int mostWidth, int (*widthOf)(int letter));

// A game's name as the LAN's search gives it is "Name (2/4)", or "Name (V 1.13)" for another version. This splits it into the name and the
// part in brackets, without the brackets. A name with no brackets at the end has an empty second part. Both are made safe as above.
void OnlineScreens_SplitName(const char *sessionName, size_t mostBytes, char *name, size_t nameSize, char *players, size_t playersSize);

// ---- The rows of the games page

// What tells one game from another across refreshes: its relay code, for a game from the list, or its address and port, for one on this
// network. The address is only compared here, never shown or written down.
struct OnlineGameKey
{
	bool throughRelay;
	char code[kRelayCodeLetters];   // the 8 letters, with no 0 after them
	uint32_t host;
	uint16_t port;
};

// Whether two keys name the same game: the same relay code for a game through a relay, or the same address and port for one on this network.
bool OnlineScreens_SameGame(const OnlineGameKey &a, const OnlineGameKey &b);

// One row of the page, as it's drawn
enum { kOnlineRowLetters = 40 };

// One row of the page as it is drawn: the game's key, its place in the networking code's list (SessionData) or -1, whether it has gone or can be joined, and its cells' words.
struct OnlineRow
{
	OnlineGameKey key;
	int session;                            // its place in the networking code's list (SessionData), or -1 for a game that's gone
	bool gone;                              // it was there on the last refresh, and isn't now: shown once more, and can't be joined
	bool canJoin;                           // not full, not another version, not gone
	char name[kOnlineRowLetters];
	char level[kOnlineRowLetters];
	char players[16];
	char region[kRelayListRegionLetters + 1];
	char ping[16];
};

// How many rows the page has room for.
enum { kOnlineMostRows = 16 };

// The page's rows after a refresh: every game now, in the order the networking code has them, then each game that was there before and
// isn't now, marked gone. A game that was gone already doesn't come back, so a gone game is shown for one refresh only. At most mostOut
// rows are written, the games there now first. Gives back how many there are.
int OnlineScreens_MergeRows(const OnlineRow *before, int beforeCount, const OnlineRow *now, int nowCount, OnlineRow *out, int mostOut);

// Where the selection goes when the rows have changed: the row with the selected game, wherever it moved, or, when that game isn't there
// any more, the same row number as before, kept inside the rows there are. -1 when there are no rows. The games page uses it while the
// list is shown, as answers change the rows, and when the list comes back after a Refresh, for the game the selection was last on
// (online_screens_page.cpp, OnlinePage_Frame).
int OnlineScreens_SelectAgain(const OnlineGameKey &selected, int selectedRow, const OnlineRow *rows, int count);

// ---- The list page's Search box (J2)

// What the player types to show only some games. It's hostile all the same: only the letters the fonts have count (SafeName), and at
// most this many. It filters the games already fetched, on this PC, and is never sent anywhere.
enum { kOnlineSearchLetters = 20 };

// The Search box's text as it's used: made safe, and cut to its 20 letters. typedBytes is the most of typed that's read.
void OnlineScreens_SearchText(const char *typed, size_t typedBytes, char *safe, size_t size);

// Whether a game's name (made safe already) has the search in it, as capitals or not. An empty search, or none, takes every game.
bool OnlineScreens_NameMatches(const char *safeName, const char *safeSearch);

// ---- The fetching screen (J1): the tail, while the games are fetched from the server the game dialled

// "Fetching localhost's open sessions"; "Connected: 3 sessions open" (and "1 session", and "no sessions"); "Couldn't connect to localhost";
// "Connected to localhost, but couldn't fetch its open sessions". The server's name is the one this game dialled (its servers.cfg line's name, or
// "this network"), never one a server sent, and comes made safe already; it's cut to a host name's 63 letters. words always ends with a 0.
void OnlineScreens_FetchingWords(const char *safeServer, char *words, size_t size);
// Writes "Connected: N sessions open" (or "1 session", or "no sessions") for the fetching screen.
void OnlineScreens_ConnectedWords(int sessions, char *words, size_t size);
// Writes "Couldn't connect to NAME" for a fetch that reached no server.
void OnlineScreens_CantConnectWords(const char *safeServer, char *words, size_t size);
// Writes "Connected to NAME, but couldn't fetch its open sessions" for a server that was reached but gave no games.
void OnlineScreens_CantFetchWords(const char *safeServer, char *words, size_t size);

// ---- The level column. Added 2026-11-10 by Melanikus for the AvP port (PO's ruling: a campaign level is named from its number).
// campaignName is the game's own name for the level (the co-op pages' list, CoopMenu_LevelName) when the game is a co-op game on one of the
// 32 campaign places (level_lists.h), or NULL for any other game. When it's given, it's what the column says, made safe, and the name the
// host sent is never shown, whatever it says. Otherwise the host's name is shown, made safe. Either way an empty name shows as "-". (The
// game's own names are never NULL once language.txt is read: language.cpp gives a text the file lacks an empty one.) words always ends
// with a 0.
void OnlineScreens_LevelWords(const char *campaignName, const char *hostsName, size_t hostsNameBytes, char *words, size_t size);

// ---- The ping column

// "about N ms" for a game through a relay: the joiner's own time to that game's relay, and the host's (hostMs, 0 when the host didn't
// measure it), because every packet goes host, relay, joiner (PROTOCOL.md, "How the game uses it"). "?" while the joiner's time isn't
// known yet (joinerMs below 0). "-" for a game on this network. Times above 9999 ms are taken as 9999, as the list caps them.
// Modified 2026-11-10 by Melanikus for the AvP port (PO's ruling): "..." while the joiner's time is being measured (joinerMs is
// kOnlineJoinerMsMeasuring: the games page's own timing of the relay, networking.h's Net_RelayBeingTimed).
int const kOnlineJoinerMsMeasuring = -2;
// Writes the ping column: "about N ms" for a game through a relay (the joiner's time to the relay plus the host's), "?" while the joiner's is not known, "..." while it is being measured, and "-" for a game on this network.
void OnlineScreens_PingWords(bool throughRelay, int joinerMs, int hostMs, char *words, size_t size);

// ---- Joining, and being asked (J3, J4, J5, H1)

enum { kOnlineAnswerMs = 30000 };  // a request to join that the host hasn't answered in 30 s counts as no, on both sides

// How many whole seconds are left of a wait that began at startedAt and lasts mostMs: 0 once it's over. The clock wrapping is handled.
int OnlineScreens_SecondsLeft(uint32_t startedAt, uint32_t now, uint32_t mostMs);

// The words of each screen, fixed, in the game's own voice. Nothing from the network is ever part of these: a name goes in only through
// the functions below, after OnlineScreens_SafeName.
enum OnlineWords
{
	kOnlineWordsEscBack,              // J1: under the fetching line
	kOnlineWordsTryAgain,             //     under a failure
	kOnlineWordsNoSessions,           // J2: an empty table
	kOnlineWordsNoneMatch,            //     a table the search has emptied
	kOnlineWordsColumnGame,           // J2's column headings
	kOnlineWordsColumnLevel,
	kOnlineWordsColumnPlayers,
	kOnlineWordsColumnRegion,
	kOnlineWordsColumnPing,
	kOnlineWordsGone,                 //     in the players column of a game that's gone
	kOnlineWordsFull,                 //     and of a full one
	kOnlineWordsThisNetwork,          //     in the region column of a game on this network
	kOnlineWordsReachingRelay,        // J3
	kOnlineWordsRelayIntroducing,
	kOnlineWordsEscGivesUp,
	kOnlineWordsGaveUp,
	kOnlineWordsAsking,               // J4
	kOnlineWordsLetIn,                // J5
	kOnlineWordsSaidNo,
	kOnlineWordsNoAnswer,
	kOnlineWordsBackToList,
	kOnlineWordsCouldNotJoin,         //     the start of a failed join's line, before the networking code's own words
	kOnlineWordsGameHasGone,          //     why a game that's gone can't be joined
	kOnlineWordsHostBusy,             // J5: the host was answering someone else
	kOnlineWordsEscToAnswer,          // H1: in play, after the asking line, how the host gets to the answer
	kOnlineWordsHostingThrough,       // the line kept up in play: a host's start, "HOST, Relay:"
	kOnlineWordsJoinedThrough,        //     and a joiner's, "CLIENT, Relay:"
	kOnlineWordsARelay,               //     in place of a region that isn't known
	kOnlineWordsRelayFinding,         // H2
	kOnlineWordsRelayListed,
	kOnlineWordsRelayNone,
	kOnlineWordsRelayGone,
		kOnlineWordsCheckCodeMeans,       // J4 and J5: what the check code is for, under it (CRYPTO.md section 8, added 2026-11-09)
	kOnlineWordsCheckCodeMeansHost,   // H1: the same, on the host's screen
	kOnlineWordsCheckCodeSkipped,     // on both, under that: what not comparing it means, for strangers (the owner's ruling, beta.2)
	kOnlineWordsCount
};

// The words, or "" for a number that isn't one of them
const char *OnlineScreens_Words(OnlineWords which);

// One of the words above with the seconds left after it, as "Asking the host to let you in (25 s)". words always ends with a 0.
void OnlineScreens_WordsWithSeconds(OnlineWords which, int secondsLeft, char *words, size_t size);

// "NAME asks to join (25 s)", "Let NAME in" and "Say no to NAME", with a name that has already been made safe. A name longer than a row's
// is cut at kOnlineRowLetters - 1 letters. words always ends with a 0.
void OnlineScreens_AskingWords(const char *safeName, int secondsLeft, char *words, size_t size);
// Writes "Let NAME in", the row the host presses to say yes.
void OnlineScreens_LetInWords(const char *safeName, char *words, size_t size);
// Writes "Say no to NAME", the row the host presses to say no.
void OnlineScreens_SayNoWords(const char *safeName, char *words, size_t size);

// H2's two lines with more than fixed words: "Your game is on the list, through saopaulo, 41 ms" (the relay's region, made safe already, and
// the host's round trip to it, taken as 0 to 9999; no region gives the line without it), and "Your game's room on the relay has gone: the
// relay didn't answer" (the networking code's own words for why, made safe already; none gives the line without them). words always
// ends with a 0.
void OnlineScreens_ListedWords(const char *safeRegion, int ms, char *words, size_t size);
// Writes "Your game's room on the relay has gone", and after it why, made safe already, when given.
void OnlineScreens_RoomGoneWords(const char *safeWhy, char *words, size_t size);

// The line kept on the screen for as long as a game is played through a relay, in the owner's words (2026-11-09), each time saying what
// it measures:
//   the host:   "HOST, Relay: nyc3, 145 ms (round trip, host to server)", ms being its keep's time to the relay server and back;
//   a joiner:   "CLIENT, Relay: nyc3, 290 ms (round trip, client to host through server)", ms being ENet's time to the host and back,
//               through the server, then ", 146 ms round trip to server" when serverMs isn't below 0: its own time to the server and
//               back, as the games page measured it before the join.
// safeRegion is the name people see for the server (its servers.cfg line's name, RelayList_LineNow's line.name) when it has one, otherwise the relay's
// region. It comes made safe already, and is cut to a shown name's 32 letters; with none it says "a relay". ms below 0 (nothing measured
// yet) leaves the times out, and a time above 9999 is 9999. words always ends with a 0, cut short if it has to be.
// Modified 2026-11-09 by Melanikus for the AvP port: the owner's words, serverMs, and the server's shown name.
void OnlineScreens_PlayLineWords(bool isHost, const char *safeRegion, int ms, int serverMs, char *words, size_t size);

// THE CHECK CODE (protocol version 2, CRYPTO.md section 8: "always shown on the join screen"). Added 2026-11-09 by Melanikus for the AvP
// port. Through a relay, the joiner and its host each work out the same 6 digits from their handshake (networking.h's
// Net_RelayCheckCodeNow and Net_JoinRequestCheckCode). The two players read them to each other: if they're the same, nobody sat in the
// middle. This writes "Check code: 123 456", in two threes so it's easy to read out. Anything that isn't exactly 6 digits gives "", so
// nothing half-made is ever shown as a code. words always ends with a 0.
void OnlineScreens_CheckCodeWords(const char *digits, char *words, size_t size);

// THE CHECK CODE'S TWO HELP LINES, under it on the joining page and on the host's "asks to join" rows. Added 2026-11-10 by Melanikus for
// the AvP port, after the owner's showcase pictures: the two grey lines were drawn 10 apart in the small font, which is 15 high, so they
// lay on top of each other, and the host's ran almost from one edge of the screen to the other. Now each is wrapped to the menus' own
// edges (30 to 610 on their 640-wide grid, MENU_LEFTXEDGE and MENU_RIGHTXEDGE: the owner, "so each text fits whole") and placed under the
// one before by its own height, with a gap. A text that still needs more than one line is wrapped to the narrowest width that keeps that
// many lines, in the middle (online_screens_page.cpp, BalancedWidth), so its lines come out about the same length: never a full line and
// a last word on its own. If they don't both fit above the limit given, the second is cut to the lines that fit first, then the first:
// they never run into what's below. The limit is the joining page's, where the menus' help line starts (420), or the top of the host's
// answer rows. The grid is the same at every screen size, so this holds at 4:3 and at 16:9 alike.
int const kOnlineHelpLineHeight = 15;    // the small font's height, HUD_FONT_HEIGHT (online_screens_page.cpp checks it when the game is built)
int const kOnlineHelpCodeGap = 5;        // between the check code's own line and the first help text
int const kOnlineHelpGap = 4;            // between the two help texts
int const kOnlineHelpLeft = 30;          // the widest both may be: the menus' own edges, MENU_LEFTXEDGE and MENU_RIGHTXEDGE
// The right edge of the widest box the check code's help lines may fill, with kOnlineHelpLeft the left (the menus' own edges).
int const kOnlineHelpRight = 610;
int const kOnlineHelpPageBottom = 420;   // the joining page's limit: menus.cpp draws the help line from 420

// Where a box of this width starts, in the middle of the widest one: a text wrapped narrower than the edges is centred. A width wider
// than the edges, or none, gets the edges themselves.
inline int OnlineScreens_HelpBoxLeft(int width)
{
	int const widest = kOnlineHelpRight - kOnlineHelpLeft;
	return width <= 0 || width >= widest ? kOnlineHelpLeft : kOnlineHelpLeft + (widest - width) / 2;
}

// Where the check code's two help texts go: the top of each, how many of its lines are drawn, and the height under the last.
struct OnlineHelpLines
{
	int firstTop;      // the first help text's first line
	int firstLines;    // how many of its lines are drawn: all of them, unless there's no room
	int secondTop;     // the second's
	int secondLines;
	int bottom;        // under the last line drawn
};

// Where the two help texts go, under the check code's line at codeTop. firstLines and secondLines are how many lines each takes in the
// box (SmallFontString_WrappedLines); limit is the most the last may reach.
inline OnlineHelpLines OnlineScreens_HelpLines(int codeTop, int firstLines, int secondLines, int limit)
{
	OnlineHelpLines at;

	firstLines = firstLines < 0 ? 0 : firstLines;
	secondLines = secondLines < 0 ? 0 : secondLines;

	at.firstTop = codeTop + kOnlineHelpLineHeight + kOnlineHelpCodeGap;

	// How many lines fit for both, with the gap between them; the first takes what it needs of them, and the second the rest
	int room = (limit - at.firstTop - kOnlineHelpGap) / kOnlineHelpLineHeight;
	room = room < 0 ? 0 : room;
	at.firstLines = firstLines > room ? room : firstLines;
	at.secondLines = secondLines > room - at.firstLines ? room - at.firstLines : secondLines;

	at.secondTop = at.firstTop + at.firstLines * kOnlineHelpLineHeight + kOnlineHelpGap;
	at.bottom = at.secondTop + at.secondLines * kOnlineHelpLineHeight;
	return at;
}

#endif
