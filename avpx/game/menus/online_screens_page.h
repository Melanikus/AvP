// The online-play screens, drawn with the game's own fonts and its menu glow, and the games page's rows kept steady while it refreshes.
// Written 2026-11-09 by Melanikus for the AvP port.
//
// online_screens.h has the sums and the fixed words, and its test checks them. This file is the part that needs the game: it draws them,
// and it reads the networking code's list of games found (SessionData). menus.cpp calls it, from the games page and the join's wait.
//
// The screens, by online_screens.h's short names: J1 looking for games, J2 the list, J3 joining through a relay, J4 and J5 asking the host
// and its answer, the host's H1, and the made-up run of every screen that -dev -onlinescreens shows for pictures. H2, the relay's news on
// the host's screen in play, is in that run only for now: the game itself says it in the log (the "net:" lines).

#ifndef ONLINE_SCREENS_PAGE_H
#define ONLINE_SCREENS_PAGE_H

#include "relay_list_text.h"

// ---- The games page (the user's design): J1, the tail while the open sessions are fetched from the server the game dialled, then
// "Connected: N sessions open", then J2, the list, with a Search box and a Refresh row. A failure to connect, or to fetch, stays on J1,
// and Enter tries again.

// The page has just been opened (not set up again): the rows start empty, the fetching starts, and the relays are timed again
void OnlinePage_Opened(void);

// The relay server's list has answered with these games. The page keeps each one's hostMs, for its ping column. why is NULL for a good
// answer, or the list code's own fixed words for one that failed (RelayList_FoundGames), which J1's failure shows, dim.
void OnlinePage_RelayGamesCame(const RelayListGame *games, int count, const char *why);

// Where one servers.cfg line stands, in words, for the games page's lines under the list (added 2026-11-11 by Melanikus for the AvP port)
bool OnlineScreens_LineStandsWords(int place, char *out, size_t size);

// Each frame of the page, before OnlinePage_Frame: whether to fetch again, because Refresh was pressed or Enter on a failure. menus.cpp
// does the asking, as it does when the page opens.
bool OnlinePage_TimeToAskAgain(void);

// Refresh on the list, or Enter on a failure (the menus' AVPMENU_ELEMENT_FINDAGAIN row): fetches again. Not while a fetch is going.
void OnlinePage_FindAgain(void);

// Each frame of the page. listChanged says the networking code's list of games may have changed. selectedRow is the menu's selected row
// on the way in, and where it goes on the way out (the same game, if it's still there). True when the rows have changed, so the menu's
// rows must be made again.
bool OnlinePage_Frame(bool listChanged, int *selectedRow);

// Whether the page is showing the list (J2), and so has its Search box and Refresh row; otherwise it's on J1
bool OnlinePage_ShowsTheList(void);

// The Search box's own buffer, for the menus' text field, and how many letters it takes (it has room for those and a 0)
char *OnlinePage_SearchBox(void);
// How many letters the Search box takes (it has room for those and a 0).
int OnlinePage_SearchLetters(void);

// The games the search lets through, and each one's name for the menu's own row (made safe already). The menu's rows are the Search box
// (row 0), the Refresh row (1), then these.
int OnlinePage_RowCount(void);
// The name to give the menu's row for a game, made safe already; an empty one for a row that isn't a game's.
char *OnlinePage_RowName(int row);

// Where the game on one of the menu's rows is in the networking code's list right now, found by its relay code or its address, never by
// its row number: the list is emptied and filled again by each search. -1 when the game has gone, or the row isn't a game's.
int OnlinePage_SessionForRow(int menuRow);

// A join failed, for these words (the networking code's own fixed words, or the page's), or was given up with Esc. The page shows a
// line saying so for a few seconds.
void OnlinePage_JoinFailed(const char *why);
// The player gave up a join with Esc: puts up the line that says so.
void OnlinePage_JoinGivenUp(void);

// The check code's two grey help lines under its own line at codeTop, each wrapped to the words' box and spaced by its height, nothing
// below limit (online_screens.h, OnlineScreens_HelpLines): for the joining page here, and for the host's "asks to join" rows in
// menus.cpp. Added 2026-11-10 by Melanikus for the AvP port, after the two lines were drawn on top of each other.
void OnlinePage_DrawCheckCodeHelp(const char *first, const char *second, int codeTop, int limit);

// Two of the online pages' own measures, shared with the yes page (server_yes_page.cpp) since 2026-11-10, so neither is copied:
// - the small font's width for a letter, as OnlineScreens_FitToWidth takes it;
// - the narrowest width, at most widest, that keeps text to as many lines of the small font as widest gives it, so a text of two lines
//   comes out as two of about the same length, never a full line and a last word on its own.
int OnlinePage_SmallWidth(int letter);
// The narrowest width, at most widest, that keeps the text to as many lines of the small font as widest gives it, so that a text of two lines comes out as two of about the same length.
int OnlinePage_BalancedWidth(const char *text, int widest);

// The page's drawing, each frame: J1's tail and words, or on the list the column headings, "No open sessions" for an empty table, and a
// failed join's line. Then each game's row of the menu, as bright as the menu has it (BRIGHTNESS_OF_HIGHLIGHTED_ELEMENT for the
// selected one). The Search box and the Refresh row are drawn by the menus themselves, each at OnlinePage_ControlTop of its row.
void OnlinePage_DrawTop(void);
// Draws the game on a menu row, at the brightness the menu gives it; nothing for a row that isn't a game's.
void OnlinePage_DrawRow(int menuRow, int brightness);
// The height at which the menus draw the control on this row: the Search box for row 0 and the Refresh row for the other.
int OnlinePage_ControlTop(int menuRow);

// ---- Joining through a relay: J3

// One whole frame of the joining screen, drawn from inside the join's wait (menus.cpp's KeepTheWindowAliveWhileJoining, every 50 ms).
// region is the game's relay region from SessionData, made safe here. The wait is called from inside the menus' own frame, so the
// first of these closes that frame before drawing its own.
void OnlinePage_DrawJoining(const char *region);

// The join's wait is over, however it ended: if it drew frames of its own, a new frame is opened for the menus' loop to finish, as it
// expects. menus.cpp calls it straight after the join, every time.
void OnlinePage_JoinWaitOver(void);

// ---- Asking the host: J4 and J5 (the request to join: networking.h, Fifth's)

// The joiner is about to join the game on this row. The page remembers which game it was, so that when the join ends and the page opens
// again, the selection goes back to that game.
void OnlinePage_Joining(int row);

// The joining page, each frame: J4 while the request waits (the tail, its seconds and Esc), and "The host let you in" once the host has
// said yes and the game is on its way. False when there's no request, and the page shows its own row as before.
bool OnlinePage_DrawAsking(void);

// The joining page's connection has ended before the game was joined. True when that was the request's own end: the host said no, was
// answering someone else, didn't answer in time, or the player gave up with Esc while it waited. The games page then says which, and the
// menus go back to it.
bool OnlinePage_JoinEnded(void);

// ---- The host's side: H1

// The request waiting at this host, if there is one: its joiner's name made safe to draw, and how many seconds are left to answer it.
bool OnlineHost_AskWaiting(char *safeName, size_t size, int *secondsLeft);

// The check code for that request, as "Check code: 123 456" (OnlineScreens_CheckCodeWords), once the joiner's handshake through the relay
// is done. False, with "" in line, before then, for a joiner on this network (no handshake), or with no request waiting. Asked after
// OnlineHost_AskWaiting, each frame. Added 2026-11-09 by Melanikus for the AvP port (CRYPTO.md section 8).
bool OnlineHost_AskCheckCode(char *line, size_t size);

// The host's answer, from the menu's row. An answer for a request that's gone does nothing (Net_AnswerJoinRequest).
void OnlineHost_Answer(bool yes);

// ---- In play, on the host and on a joiner

// Each frame of play, from the game's loop, once the HUD is drawn:
// - on the host, while a player waits to be let in, a line every 5 s says who asks and how to answer (H1);
// - on the host, the relay's news as it comes (H2): finding the nearest relay, on the list through which relay, no relay, the room gone;
// - on both, for as long as the game is played through a relay, a line kept at the top right, in the HUD's font and at its size: "HOST,
//   Relay: nyc3, 145 ms (round trip, host to server)" or "CLIENT, Relay: nyc3, 290 ms (round trip, client to host through server)",
//   its time refreshed from the measured round trip (the user: "I want the Hudsons showing server name and ping"; the owner's words and
//   "Larger text", 2026-11-09). A line too wide for the picture goes on two, split before its bracket.
// - (added 2026-12-03 for the AvP port) in a test run, or with -dev -syncline, while the game goes through a relay, a line at the top
//   left: HOST or JOIN, the game's frame number and its round trip to the relay, so two games' films can be lined up frame by frame.
void OnlinePlay_Frame(void);

// Reads -syncline, once -dev has been read (winmain.cpp): a word only, which does nothing without -dev, and the log says which.
// Added 2026-12-03 for the AvP port.
void OnlinePlay_ReadCommandLine(const char *commandLine, bool developer);

// The relay's latest news for the co-op lobby page, where the host waits before play: true for 8 s after it came, with its words.
// held: a join request's rows are up. Then it's false, and the 8 s start again, so news that came meanwhile is shown in full once they've
// gone. The request's check code is drawn just there, and it's what the host must read then (CRYPTO.md section 8). Modified 2026-11-09
// by Melanikus for the AvP port: the news used to be drawn over it.
bool OnlineHost_NewsLine(char *line, size_t size, bool held);

// ---- -dev -findgames: the page of games found with nobody at the keyboard

// At the first menus the copy goes the player's own way, Multiplayer, Join Game, Find Games, to the page of games found, and stays there,
// so a test can show the listed games with nobody at the keyboard. winmain.cpp turns it on, only with -dev; the menus ask once, and it's
// off from then on.
void OnlinePage_FindGamesAtStart(void);
// Whether the first menus are to go straight to the page of games found; true once, then the menus open as usual.
bool OnlinePage_GoStraightToFindGames(void);

// ---- -dev -onlinescreens: every screen, with made-up games and no network, for pictures

// winmain.cpp turns it on, only with -dev
void OnlineDemo_TurnOn(void);

// The run itself, in frames of its own, from the main menus' start. F2 saves a picture of the screen (a mark, mark_key.h) and goes on to
// the next. Esc ends it, and the menus go on as usual. It runs once.
void OnlineDemo_Run(void);

#endif
