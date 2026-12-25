// The Online page's rules, with nothing of the game's in them, so a test can try every case (online_page_test). Written 2026-11-11 by
// Melanikus for the AvP port (beta.2, the owner's "UNIFY THE UI" and "SAME CODE, FOR 2 OR MORE SERVERS"). online_page.h says what the
// page is for.
//
// ONE PAGE, EVERY LINE THE SAME WAY. Every servers.cfg line the game can use has a row here, the lines the game ships with too, and every
// row is decided by the same functions below from what relay_list.cpp says of its line (RelayList_LineNow): nothing here asks which line
// it is, so whatever is true of one row is true of every row.
//
// WHERE THINGS GO, top to bottom, on the menus' 640 by 480 grid, under the title (drawn at 70):
//   the page's answer to the last thing pressed, when there is one ("Asking every server again...");
//   the lines, at most kOnlinePageMostShown at a time, each two small lines: its name and what's true of it, then where its row stands,
//   in words. The page shows them a screenful at a time, and the screenful follows the chosen row, so every line can be reached;
//   when there are more than that, which of them are shown ("5-8 / 9");
//   the lines of servers.cfg the game doesn't use, each by its number and the game's own words, at most kOnlinePageMostRefused lines.
//   With more, the last says how many more there are: the game's log names every one;
//   then the page's own row, Back, above the help line (which starts at 420).
// Nothing is ever drawn past those: online_page_test tries every number of lines and refused lines up to 64, and every chosen row.
// THE OPEN SERVERS (modified 2026-12-02): the page shows no access code and has no Copy access code row any more, as no owner approves a
// player by hand. Modified 2026-12-03 for the AvP port (version 118: approval is gone; every server is open, with a password where it
// asks): no access request is sent at all. A line with the yes is approved once its own visit has answered, and its relay checks the
// player, and its ban, itself as a player hosts or joins.

#ifndef ONLINE_PAGE_RULES_H
#define ONLINE_PAGE_RULES_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "relay_list.h"   // what a line's row is read from: kRelayLine..., the find's

int const kOnlinePageMostLines = 64;          // servers.cfg's own limit (servers_cfg.h): a line more than that is never read
int const kOnlinePageLineRowFirst = 300;      // a line row's MaxValue is this plus its place: far from every other page's rows

int const kOnlinePageSmallLine = 15;          // the small font's height (HUD_FONT_HEIGHT; online_page.cpp checks it)
int const kOnlinePageBigLine = 21;            // the big font's (MENU_FONT_HEIGHT)
int const kOnlinePageTitleTop = 70;           // every page's title (menus.cpp, RenderMenu)
int const kOnlinePageTitleGap = 12;          // between the title and the page's first line (they were almost touching)
int const kOnlinePageFirstLineTop = kOnlinePageTitleTop + kOnlinePageBigLine + kOnlinePageTitleGap;   // the first line under the title
int const kOnlinePageStatusTop = kOnlinePageFirstLineTop;   // the page's answer to the last press: its first line, where the access code was
// Where the first line's two small lines start: just under the page's answer line.
int const kOnlinePageRowsTop = kOnlinePageStatusTop + kOnlinePageSmallLine + 4;
int const kOnlinePageRowHeight = 2 * kOnlinePageSmallLine + 4;   // a line's two small lines and a gap
// How many lines are shown at a time; the screenful follows the chosen row.
int const kOnlinePageMostShown = 4;
// Where the line that says which lines are shown ("5-8 / 9") goes, under the lines' room.
int const kOnlinePageCountTop = kOnlinePageRowsTop + kOnlinePageMostShown * kOnlinePageRowHeight + 2;
// Where the lines of servers.cfg that the game doesn't use start, under the count's line.
int const kOnlinePageRefusedTop = kOnlinePageCountTop + kOnlinePageSmallLine + 3;
int const kOnlinePageMostRefused = 1;        // one line, and "N more" past it: the room went to the title's gap (2026-11-11)
// Where the page's own rows (Back) start, under the refused lines.
int const kOnlinePageOwnRowsTop = kOnlinePageRefusedTop + kOnlinePageMostRefused * kOnlinePageSmallLine + 4;
int const kOnlinePageOwnRows = 1;             // Back (version 118: the name to send and Make a new identity went)
// How high each of the page's own rows is: the big font's height and a gap.
int const kOnlinePageOwnRowHeight = kOnlinePageBigLine + 3;
int const kOnlinePageHelpTop = 420;           // where the menus' help line starts
int const kOnlinePageLeft = 30;               // the menus' edges (MENU_LEFTXEDGE, MENU_RIGHTXEDGE)
// The right edge of the page's drawing (the menus' own, MENU_RIGHTXEDGE).
int const kOnlinePageRight = 610;
int const kOnlinePageRowNotChosenOutOf100 = 60;   // a row not chosen, brighter than the menus' quarter, so it's read against the starfield

static_assert(kOnlinePageStatusTop >= kOnlinePageTitleTop + kOnlinePageBigLine + kOnlinePageTitleGap, "the answer's line starts a gap under the title");
static_assert(kOnlinePageRowsTop >= kOnlinePageStatusTop + kOnlinePageSmallLine, "the first line's row starts under the answer's line");
static_assert(kOnlinePageCountTop + kOnlinePageSmallLine <= kOnlinePageRefusedTop, "the count's line ends before the refused lines start");
static_assert(kOnlinePageRefusedTop + kOnlinePageMostRefused * kOnlinePageSmallLine <= kOnlinePageOwnRowsTop, "the refused lines end before the page's own rows");
static_assert(kOnlinePageOwnRowsTop + kOnlinePageOwnRows * kOnlinePageOwnRowHeight <= kOnlinePageHelpTop, "the page's own rows end before the help line starts");
static_assert(kOnlinePageLineRowFirst + kOnlinePageMostLines < 1000, "a line row's MaxValue stays a small number");

// The page's own rows, after the lines' rows: their MaxValue. (Modified 2026-12-03 for the AvP port, version 118: the name sent with an
// access request, the first of them, went with that request, and Make a new identity with the identity file: Back is the one left.)
enum
{
	kOnlinePageRowBack = 0
};

// Which lines are shown: a screenful of at most kOnlinePageMostShown, the one that holds the chosen line. A chosen row past the lines
// (one of the page's own) shows the last screenful. With no lines, none.
struct OnlinePageView
{
	int first;   // the first line shown, counted from 0
	int shown;   // how many, from it
};

// THE PASSWORD ROW (added 2026-12-02; the open servers: a line's row gets a Password field, shown when that line asks for a password). A
// line whose relay asks for one (RelayListLineNow.asksPassword) has a third small line under its two, its Password field: a row of its own
// right after the line's, so Down from the line reaches it. It shows a * for each character, never the password. A screenful is as many
// lines as fit in the room four lines without one take (kOnlinePageLinesRoom), so nothing under the lines moves, and with no line asking
// it's four lines, as before.
int const kOnlinePageLinesRoom = kOnlinePageMostShown * kOnlinePageRowHeight;
static_assert(kOnlinePageRowsTop + kOnlinePageLinesRoom <= kOnlinePageCountTop, "the lines' room ends before the count's line starts");

// How tall a line's block is: its two small lines and a gap, and its Password field's line when it has one
inline int OnlineLines_BlockHeight(bool asks)
{
	return kOnlinePageRowHeight + (asks ? kOnlinePageSmallLine : 0);
}

// Which lines are shown: screenfuls made from the first line on, each as many lines as fit in kOnlinePageLinesRoom (always at least one),
// and the one that holds the chosen line. A chosen row past the lines (one of the page's own) shows the last screenful. asks says which
// lines have a Password field, by place; NULL for none.
inline OnlinePageView OnlineLines_View(int count, int chosen, const bool *asks)
{
	OnlinePageView view = { 0, 0 };

	if (count <= 0)
	{
		return view;
	}

	if (count > kOnlinePageMostLines)
	{
		count = kOnlinePageMostLines;
	}

	int const place = chosen < 0 ? 0 : chosen >= count ? count - 1 : chosen;
	int first = 0;

	while (first < count)
	{
		int used = 0;
		int shown = 0;

		while (first + shown < count)
		{
			int const height = OnlineLines_BlockHeight(asks && asks[first + shown]);

			if (shown > 0 && used + height > kOnlinePageLinesRoom)
			{
				break;
			}

			used += height;
			shown++;
		}

		if (place < first + shown)
		{
			view.first = first;
			view.shown = shown;
			return view;
		}

		first += shown;
	}

	return view;
}

// Where a line's row starts, or -1 when it isn't in the screenful shown: under every block shown before it
inline int OnlineLines_RowTop(int place, OnlinePageView view, const bool *asks)
{
	if (place < view.first || place >= view.first + view.shown)
	{
		return -1;
	}

	int top = kOnlinePageRowsTop;

	for (int before = view.first; before < place; before++)
	{
		top += OnlineLines_BlockHeight(asks && asks[before]);
	}

	return top;
}

// Where a line's Password field is drawn: its block's third small line; -1 when it has none, or isn't shown
inline int OnlineLines_PasswordTop(int place, OnlinePageView view, const bool *asks)
{
	int const top = OnlineLines_RowTop(place, view, asks);
	return top >= 0 && asks && asks[place] ? top + 2 * kOnlinePageSmallLine : -1;
}


// Where one of the page's own rows starts
inline int OnlineLines_OwnRowTop(int row)
{
	int const at = row < 0 ? 0 : row >= kOnlinePageOwnRows ? kOnlinePageOwnRows - 1 : row;
	return kOnlinePageOwnRowsTop + at * kOnlinePageOwnRowHeight;
}

// How many refused lines are shown by their number and words: all of them, up to kOnlinePageMostRefused; with more, one fewer, and the
// last line says how many more there are
inline int OnlineLines_RefusedShown(int refused)
{
	if (refused <= 0)
	{
		return 0;
	}

	return refused <= kOnlinePageMostRefused ? refused : kOnlinePageMostRefused - 1;
}

// A line's Password field, in words (added 2026-12-02, the open servers): the label, then a * for each character typed, never the
// characters themselves (this is never given them), at most kOnlinePagePasswordMostStars; a _ while it's being typed; and the rule's words
// when what's typed can't be sent (12 to 52 printable ASCII). With nothing typed and no typing: the words for none, or, when the relay
// refused the last one sent, its refusal's words.
int const kOnlinePagePasswordMostStars = 52;   // net_relay.h's kNetRelayPasswordMost (online_page.cpp checks it)

// The words a line's Password field is worded with: the label before it all, and what follows for nothing typed, for a password that can't be sent, and for one the relay refused.
struct OnlinePagePasswordWords
{
	const char *label;     // before it all
	const char *none;      // nothing typed yet
	const char *notGood;   // what's typed can't be sent
	const char *refused;   // the relay refused the last one sent
};

// Writes a line's Password field into out: the label, then a * for each character typed (never the characters), a _ while it is being typed, and the rule's words when what is typed can't be sent; with nothing typed and no typing, the words for none, or the relay's refusal when it refused the last one.
inline void OnlineLines_PasswordLine(const OnlinePagePasswordWords &words, size_t typed, bool good, bool refused, bool typing, char *out, size_t room)
{
	if (!out || room == 0)
	{
		return;
	}

	out[0] = '\0';
	const char *const label = words.label ? words.label : "";

	if (typed == 0 && !typing)
	{
		const char *const after = refused ? words.refused : words.none;
		snprintf(out, room, "%s%s", label, after ? after : "");
		return;
	}

	char stars[kOnlinePagePasswordMostStars + 2];
	size_t const shown = typed > static_cast<size_t>(kOnlinePagePasswordMostStars) ? kOnlinePagePasswordMostStars : typed;
	memset(stars, '*', shown);
	stars[shown] = typing ? '_' : '\0';
	stars[shown + 1] = '\0';
	const char *const rule = good || !words.notGood ? "" : words.notGood;
	snprintf(out, room, "%s%s%s%s", label, stars, rule[0] ? " " : "", rule);
}

// WHAT A LINE'S ROW SAYS, from what relay_list.cpp says of its line. The yes comes first: a line added by hand asks the player once, and
// the servers the game ships with need none (since 2026-12-02; relay_list.cpp TheLineIsAgreed), so their rows never say it. Then where
// the last find stands with it. Modified 2026-12-03 for the AvP port (version 118: approval is gone, and every server is open, with a
// password where it asks): a line's own state says it all, so nothing is refused, waited for or approved.
enum OnlinePageSays
{
	kOnlinePageSaysNoYes,      // no yes yet: Enter shows the line and asks
	kOnlinePageSaysAsking,     // a find is asking it now
	kOnlinePageSaysNoAnswer,   // the last find got no answer it could use from it: why
	kOnlinePageSaysNotAsked,   // the last find didn't ask it: it's past the first kRelayListMostVisits lines with the yes
	kOnlinePageSaysGames,      // the last find's answer from it: these games (it may have none); its games can be joined, and hosted on
	kOnlinePageSaysCount       // how many things a row can say
};

// What a line's row says for the line's state: no yes yet, being asked, no answer, answered (its games), or, for any other state, not asked.
inline OnlinePageSays OnlineLines_Says(int lineState)
{
	if (lineState == kRelayLineNoYes)
	{
		return kOnlinePageSaysNoYes;
	}

	if (lineState == kRelayLineAsking)
	{
		return kOnlinePageSaysAsking;
	}

	if (lineState == kRelayLineNoAnswer)
	{
		return kOnlinePageSaysNoAnswer;
	}

	if (lineState == kRelayLineAnswered)
	{
		return kOnlinePageSaysGames;
	}

	// Past the find's first lines, or a state the page doesn't know, which is never called answered
	return kOnlinePageSaysNotAsked;
}

// WHAT ENTER DOES on a line's row, the same for every line: the yes first (the yes page, for that line). Modified 2026-12-03 for the AvP
// port (version 118: no access request any more): with the yes, every line is asked again, as the host page's Enter on a server that
// didn't answer asks them; nothing while the line is being asked, as its answer is on its way.
enum OnlinePagePress
{
	kOnlinePageOpenTheYes,   // open the yes page for this line
	kOnlinePageAskAgain,     // ask every line again (RelayList_FindGames)
	kOnlinePageNothing       // the line is being asked
};

// What Enter does on a row that says this: open the yes page for a line with no yes, nothing for a line being asked, and ask every line again for any other.
inline OnlinePagePress OnlineLines_Pressed(OnlinePageSays says)
{
	if (says == kOnlinePageSaysNoYes)
	{
		return kOnlinePageOpenTheYes;
	}

	if (says == kOnlinePageSaysAsking)
	{
		return kOnlinePageNothing;
	}

	return kOnlinePageAskAgain;
}

// The words each state is said with: the game's own, filled in by online_page.cpp (GetTextString), so a test can give its own. A state with
// something of its own in it (the why, how many games, or kRelayListMostVisits) has it put between its two parts, before and after. The
// words are never used as a printf form: the text file is outside the code, so a % in it is only a letter (input is hostile).
struct OnlinePageWords
{
	const char *before[kOnlinePageSaysCount];
	const char *after[kOnlinePageSaysCount];
};

// A line's second line: its state in words. why is the game's own fixed words for a line that didn't answer (RelayList_LineNow's why,
// never anything a server sent); games how many of the last find's games are the line's. Cut short at out's end, always ended.
// (The access code it once named in a waiting line went with the open servers, 2026-12-02.)
inline void OnlineLines_StateLine(const OnlinePageWords &words, OnlinePageSays says, const char *why, int games, char *out, size_t room)
{
	if (!out || room == 0)
	{
		return;
	}

	int const at = says < 0 ? 0 : says >= kOnlinePageSaysCount ? kOnlinePageSaysCount - 1 : says;
	const char *const before = words.before[at] ? words.before[at] : "";
	const char *const after = words.after[at] ? words.after[at] : "";

	if (at == kOnlinePageSaysNoAnswer)
	{
		snprintf(out, room, "%s%s%s", before, why ? why : "", after);
	}
	else if (at == kOnlinePageSaysGames)
	{
		snprintf(out, room, "%s%d%s", before, games < 0 ? 0 : games, after);
	}
	else if (at == kOnlinePageSaysNotAsked)
	{
		snprintf(out, room, "%s%d%s", before, kRelayListMostVisits, after);
	}
	else
	{
		snprintf(out, room, "%s%s", before, after);
	}

	out[room - 1] = 0;
}

// A line's first line: its name (made safe already), then whether it's one of the servers the game ships with, then its last round trip,
// as "New York (ours) - 42 ms" or "Friends' server (not ours) - no ping yet". The ours/not ours label is the one way the rows differ by
// which line it is, and it comes from what the game holds, never from the file (RelayList_LineNow's ours). msWords follows the number
// ("ms"); as above, no words are ever a printf form.
inline void OnlineLines_NameLine(const char *safeName, bool ours, int pingMs, const char *oursWords, const char *notOursWords,
	const char *msWords, const char *noPingWords, char *out, size_t room)
{
	if (!out || room == 0)
	{
		return;
	}

	char ping[48];

	if (pingMs >= 0)
	{
		snprintf(ping, sizeof(ping), "%d %s", pingMs, msWords ? msWords : "");
	}
	else
	{
		snprintf(ping, sizeof(ping), "%s", noPingWords ? noPingWords : "");
	}

	ping[sizeof(ping) - 1] = 0;
	const char *const which = ours ? (oursWords ? oursWords : "") : (notOursWords ? notOursWords : "");

	// A line never visited has no ping, and its second line says why: its first line ends with whether it's ours (2026-11-11)
	if (ping[0])
	{
		snprintf(out, room, "%s (%s) - %s", safeName ? safeName : "", which, ping);
	}
	else
	{
		snprintf(out, room, "%s (%s)", safeName ? safeName : "", which);
	}

	out[room - 1] = 0;
}

// What a line's first line says in its ping's place while it has no ping (added 2026-11-11 by Melanikus for the AvP port, the owner:
// "show the server ping to the user if no games are up"; the same words as the host page's and Find games'): nothing for a line
// never visited (no yes, or past the first kRelayListMostVisits), its second line says why; "no answer" for one that didn't answer;
// "Asking..." only while it's really being asked. A line with a ping shows the ping, whatever its games.
enum OnlinePagePingSays
{
	kOnlinePagePingNothing,
	kOnlinePagePingAsking,
	kOnlinePagePingNoAnswer
};

// What a line's first line says in its ping's place while it has no ping: nothing for a line never visited, "no answer" for one that didn't answer, and "Asking..." for any other.
inline OnlinePagePingSays OnlineLines_PingSays(int lineState)
{
	if (lineState == kRelayLineNoYes || lineState == kRelayLineNotAsked)
	{
		return kOnlinePagePingNothing;
	}

	if (lineState == kRelayLineNoAnswer)
	{
		return kOnlinePagePingNoAnswer;
	}

	return kOnlinePagePingAsking;
}

// A refused line, as "servers.cfg line 4: its fingerprint isn't 64 small hex digits": the line's number and the game's own words for why,
// never anything of the line itself
inline void OnlineLines_RefusedLine(const char *lineWords, int lineNumber, const char *why, char *out, size_t room)
{
	if (!out || room == 0)
	{
		return;
	}

	snprintf(out, room, "%s %d: %s", lineWords ? lineWords : "", lineNumber, why ? why : "");
	out[room - 1] = 0;
}

// Which lines the screenful shows, as "5-8 / 9", only when they don't all fit: otherwise nothing
inline void OnlineLines_CountLine(int count, OnlinePageView view, char *out, size_t room)
{
	if (!out || room == 0)
	{
		return;
	}

	out[0] = 0;

	if (count > kOnlinePageMostShown && view.shown > 0)
	{
		snprintf(out, room, "%d-%d / %d", view.first + 1, view.first + view.shown, count);
		out[room - 1] = 0;
	}
}

#endif
