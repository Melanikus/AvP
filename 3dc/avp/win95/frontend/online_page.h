// The Online page: every server servers.cfg names, each on its own row, and everything the player does about one there: its yes, its
// password where it asks for one, and where it stands. Written 2026-11-11 for the AvP port (beta.2), in place of the Servers page and
// the one-server Online access page; modified 2026-12-03 (version 118: no access request is sent any more).
//
// WHY ONE PAGE. The owner, 2026-11-11: "They don't PICK a server, all authorized ones show up", "UNIFY THE UI", "SAME CODE, FOR 2 OR MORE
// SERVERS". There's no server "in use" and no pick: Find games shows the games of every server that answered, and a host chooses where
// to host on the host page (host_page.h). So this page is where the player meets each server once: says yes to it, types its password
// where it asks for one, and sees where it stands. Every row is drawn and pressed by the same code (online_page_rules.h), whichever line it
// is, the lines the game ships with too: a server is added by adding a line, and nothing else.
//
// WHAT ENTER ON A ROW DOES (OnlineLines_Pressed, online_page_rules.h): a line without the player's yes opens the yes page for that line
// (server_yes_page.h), which comes back here. Modified 2026-12-03 for the AvP port (version 118: approval is gone; every server is open,
// with a password where it asks, so no access request is sent): a line with the yes asks every line again (relay_list.h,
// RelayList_FindGames); nothing while the line is being asked. Nothing goes to any server just from opening the page.
//
// WHAT IS ONCE ON THE PAGE, NEVER ON A ROW. This PC has one identity, the same for every server (R-SRV-P1), so Make a new identity is
// one row, with its help under it (R-SRV-P4), and a new identity asks first, on a page of its own. (Modified 2026-12-03 for the AvP port:
// the access code shown at the top, and the row that copied it, went with the open servers on 2026-12-02.)
//
// The page is on the Multiplayer page always, so that even a servers.cfg the game can't use at all can be seen, with the game's own words
// for why (as the Servers page did).

#ifndef ONLINE_PAGE_H
#define ONLINE_PAGE_H

#include "menus.h"
#include "online_page_rules.h"

// The rows of the question before a new identity: No comes first, so an Enter pressed by chance keeps the identity (their MaxValue)
enum
{
	kOnlineNewIdentityNo = 10,
	kOnlineNewIdentityYes = 11
};

// The room the page needs for its rows: one for each line and one for its Password field (a line whose relay asks for a password; added
// 2026-12-02, the open servers), its own two (one fewer since version 118), and the end
int const kOnlinePageRowRoom = 2 * kOnlinePageMostLines + kOnlinePageOwnRows + 1;

// The page has opened: its rows are written into rows, which has room for kOnlinePageRowRoom. False if there's no room, and then
// menus.cpp goes back to the Multiplayer page.
bool OnlineLines_Opened(AVPMENU_ELEMENT *rows, int room);

// The question before a new identity has opened
bool OnlineLines_QuestionOpened(void);

// Each frame of the page: the servers' answers that have come, each to its own row. Nothing is sent from here. Modified 2026-12-02 (the
// open servers): a line found to ask for a password gets its Password row. When chosen isn't NULL (the Online page itself, with nothing
// being typed), the rows are written again then, and *chosen moved to the same row's new place: true, so the menus count the rows again.
// With chosen NULL, that waits for a frame that may.
bool OnlineLines_Frame(int *chosen);

// A row was pressed (its MaxValue). True when the menus should go to another page, and then page says which.
bool OnlineLines_Pressed(int row, enum AVPMENU_ID *page);

// The page's words around its rows: the code, the answer to the last press, which lines are shown, and the lines not used. chosen is the
// menus' chosen row.
void OnlineLines_DrawTop(int chosen);

// A line's row, drawn in its place in the screenful shown: true when the row is a line's or a line's Password row (drawn, or not shown),
// false for one of the page's own rows, which the menus draw at OnlineLines_OwnRowTopOf. typing: the row is the one being typed into.
bool OnlineLines_DrawLineRow(const AVPMENU_ELEMENT *row, int brightness, int chosen, bool typing);

// Whether a row is a line's Password row (added 2026-12-02): the page draws it, a * for each character, so the menus give it the room to
// type in that its own drawing would have worked out
bool OnlineLines_IsPasswordRow(const AVPMENU_ELEMENT *row);

// Where one of the page's own rows goes
int OnlineLines_OwnRowTopOf(const AVPMENU_ELEMENT *row);

// The question's words, above its two rows. Gives back where the first row goes.
int OnlineLines_DrawQuestion(int menuHeight);

// For a Hudson run pressing the rows (hudson_plan.h's access=): how many lines there are, and whether a line is being asked (modified
// 2026-12-03 for the AvP port, version 118: its find, as no access request is sent)
int OnlineLines_LineCount(void);
bool OnlineLines_AskingOn(int place);

// Whether the page's last answer is that a new identity was made (for a Hudson run's access=newid, which must end with a fresh one)
bool OnlineLines_SaysTheNewIdentityWasMade(void);

// Whether a line still needs the player's yes (for a Hudson run's yespage=)
bool OnlineLines_NeedsTheYes(int place);

#endif
