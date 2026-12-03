// The test of the Online page: one row for every servers.cfg line, each decided the same way (beta.2, the owner's "UNIFY THE UI" and
// "SAME CODE, FOR 2 OR MORE SERVERS"). Written 2026-11-11 by Melanikus for the AvP port.
//
// WHAT IT'S FOR: the page shows up to 64 lines and up to 64 lines the game can't use, on the menus' 640 by 480 grid, so nothing may be
// drawn off it or over anything else, and every line must be reachable. Every row's state is said in words, decided only by what
// relay_list.cpp says of its line, so one line's row can't differ from another's but by what's true of it. The yes comes first for every
// line, and Enter never sends a request to a line without its yes, nor twice in a minute. The page's rules (online_page_rules.h) are tried
// here directly, with 1, 2, 9 and 64 lines.
//
// Nothing here uses the network or the disk.

#include <stdio.h>
#include <string.h>
#include <string>

#include "online_page_rules.h"

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

// Every number of lines, every chosen row: each shown line's row is on the page, inside the rows' room, under the one before, and the
// chosen line is always among those shown
static void TheRowsFit(int count, const char *what)
{
	bool fits = true;
	bool chosenShown = true;

	for (int chosen = -1; chosen <= count + kOnlinePageOwnRows; chosen++)
	{
		OnlinePageView const view = OnlineLines_View(count, chosen, NULL);
		int lastBottom = kOnlinePageRowsTop;

		for (int place = 0; place < count; place++)
		{
			int const top = OnlineLines_RowTop(place, view, NULL);

			if (top < 0)
			{
				continue;
			}

			fits = fits && top >= lastBottom && top + kOnlinePageRowHeight <= kOnlinePageCountTop;
			lastBottom = top + kOnlinePageRowHeight;
		}

		// (A line past servers.cfg's 64 is never read, so there's no row for it to show: modified 2026-11-11 by Melanikus for the AvP port)
		if (chosen >= 0 && chosen < count && chosen < kOnlinePageMostLines)
		{
			chosenShown = chosenShown && OnlineLines_RowTop(chosen, view, NULL) >= 0;
		}

		fits = fits && view.shown <= kOnlinePageMostShown && view.first >= 0 && view.first + view.shown <= (count < kOnlinePageMostLines ? count : kOnlinePageMostLines);
	}

	std::string const said = std::string(what) + ": every shown row fits under the one before, inside the rows' room, and the chosen line is always shown";
	Check(fits && chosenShown, said.c_str());
}

// THE PASSWORD ROW (added 2026-12-02, the open servers): with some lines asking for a password, in a pattern made from pattern's bits (bit
// place % 8), every chosen row: each shown block fits under the one before, inside the lines' room, its Password field inside its own
// block; the chosen line is always shown; screenfuls follow on with no line left out
static void TheRowsFitAsking(int count, unsigned pattern, const char *what)
{
	bool asks[kOnlinePageMostLines] = {};

	for (int place = 0; place < kOnlinePageMostLines; place++)
	{
		asks[place] = ((pattern >> (place % 8)) & 1) != 0;
	}

	bool fits = true;
	bool chosenShown = true;
	bool covered = true;
	int const lines = count < kOnlinePageMostLines ? count : kOnlinePageMostLines;
	int nextFirst = 0;

	for (int chosen = -1; chosen <= count + kOnlinePageOwnRows; chosen++)
	{
		OnlinePageView const view = OnlineLines_View(count, chosen, asks);
		int lastBottom = kOnlinePageRowsTop;

		for (int place = 0; place < lines; place++)
		{
			int const top = OnlineLines_RowTop(place, view, asks);
			int const password = OnlineLines_PasswordTop(place, view, asks);

			if (top < 0)
			{
				fits = fits && password < 0;
				continue;
			}

			int const bottom = top + OnlineLines_BlockHeight(asks[place]);
			fits = fits && top >= lastBottom && bottom <= kOnlinePageRowsTop + kOnlinePageLinesRoom && bottom <= kOnlinePageCountTop;
			fits = fits && (asks[place] ? password == top + 2 * kOnlinePageSmallLine && password + kOnlinePageSmallLine <= bottom : password < 0);
			lastBottom = bottom;
		}

		if (chosen >= 0 && chosen < lines)
		{
			chosenShown = chosenShown && OnlineLines_RowTop(chosen, view, asks) >= 0;

			// Each new screenful starts where the last one ended, so walking the chosen line through every line shows every one
			if (chosen > 0 && chosen == view.first)
			{
				covered = covered && view.first == nextFirst;
			}

			nextFirst = view.first + view.shown;
		}

		fits = fits && (lines == 0 ? view.shown == 0 : view.shown >= 1) && view.first >= 0 && view.first + view.shown <= lines;
	}

	std::string const said = std::string(what) + ": every shown block and its Password field fit, in the lines' room, the chosen line is shown, and no line is left out";
	Check(fits && chosenShown && covered && nextFirst == lines, said.c_str());
}

static OnlinePageWords TheWords(void)
{
	OnlinePageWords words = {};
	words.before[kOnlinePageSaysNoYes] = "No yes yet: press Enter to see this server and say yes or no";
	words.before[kOnlinePageSaysRefused] = "Refused: its owner hasn't let this PC in";
	words.before[kOnlinePageSaysAsking] = "Asking...";
	words.before[kOnlinePageSaysWaiting] = "Waiting for its owner to let you in. Enter checks again";
	words.before[kOnlinePageSaysNoAnswer] = "Didn't answer: ";
	words.after[kOnlinePageSaysNoAnswer] = ". Enter tries again";
	words.before[kOnlinePageSaysNotAsked] = "Not asked yet: press Enter to ask its owner to let this PC in";
	words.before[kOnlinePageSaysApprovedGames] = "Approved: ";
	words.after[kOnlinePageSaysApprovedGames] = " games";
	words.before[kOnlinePageSaysApprovedFinding] = "Approved: asking for games...";
	words.before[kOnlinePageSaysApprovedNoGames] = "Approved: didn't answer: ";
	words.before[kOnlinePageSaysApprovedNotVisited] = "Approved: not asked for games (more than ";
	words.after[kOnlinePageSaysApprovedNotVisited] = " servers)";
	return words;
}

int main()
{
	printf("Online page\n");

	// THE OPEN SERVERS (added 2026-12-02): no access code on the page, and no Copy access code row. The request for access still goes by
	// itself (the Multiplayer page opening, OnlineLines_AskTheAgreedLines), and an open server answers it at once.
	Check(kOnlinePageOwnRows == 3 && kOnlinePageRowName == 0 && kOnlinePageRowNewIdentity == 1 && kOnlinePageRowBack == 2,
		"the page's own rows are the name to send, Make a new identity and Back: no Copy access code");
	Check(kOnlinePageStatusTop == kOnlinePageTitleTop + kOnlinePageBigLine + kOnlinePageTitleGap,
		"the page's answer is its first line under the title, where the access code's line was");

	// WHERE THINGS GO
	Check(kOnlinePageOwnRowsTop + kOnlinePageOwnRows * kOnlinePageOwnRowHeight <= kOnlinePageHelpTop && OnlineLines_OwnRowTop(kOnlinePageRowBack) + kOnlinePageBigLine <= kOnlinePageHelpTop,
		"the page's own rows, Back the last, end before the help line");
	Check(OnlineLines_OwnRowTop(-5) == OnlineLines_OwnRowTop(0) && OnlineLines_OwnRowTop(99) == OnlineLines_OwnRowTop(kOnlinePageRowBack),
		"and a row out of range is drawn in range, never off the page");
	TheRowsFit(0, "no lines");
	TheRowsFit(1, "1 line");
	TheRowsFit(2, "2 lines");
	TheRowsFit(9, "9 lines");
	TheRowsFit(64, "64 lines");
	TheRowsFit(500, "more lines than servers.cfg is ever read for");

	// THE PASSWORD ROW (added 2026-12-02, the open servers)
	bool sameAsBefore = true;

	for (int count = 0; count <= 70; count++)
	{
		for (int chosen = -1; chosen <= count + kOnlinePageOwnRows; chosen++)
		{
			OnlinePageView const none = OnlineLines_View(count, chosen, NULL);
			int const place = chosen < 0 ? 0 : chosen;
			int const lines = count < kOnlinePageMostLines ? count : kOnlinePageMostLines;
			int const want = lines == 0 ? 0 : ((place >= lines ? lines - 1 : place) / kOnlinePageMostShown) * kOnlinePageMostShown;
			sameAsBefore = sameAsBefore && none.first == want && none.shown == (lines - want < kOnlinePageMostShown ? lines - want : kOnlinePageMostShown) &&
				(lines == 0 || OnlineLines_RowTop(none.first, none, NULL) == kOnlinePageRowsTop);
		}
	}

	Check(sameAsBefore, "with no line asking for a password, the screenfuls are four lines each, as before");
	unsigned const patterns[] = { 0x00u, 0xFFu, 0x55u, 0xAAu, 0x01u, 0x80u, 0x49u, 0xB6u };

	for (unsigned pattern : patterns)
	{
		for (int count : { 1, 2, 3, 5, 9, 17, 64, 500 })
		{
			char what[64];
			snprintf(what, sizeof(what), "%d lines, those asking 0x%02X", count, pattern);
			TheRowsFitAsking(count, pattern, what);
		}
	}

	bool allAsk[kOnlinePageMostLines];
	memset(allAsk, 1, sizeof(allAsk));
	OnlinePageView const two = OnlineLines_View(9, 0, allAsk);
	Check(two.first == 0 && two.shown == 2 && OnlineLines_PasswordTop(1, two, allAsk) == kOnlinePageRowsTop + OnlineLines_BlockHeight(true) + 2 * kOnlinePageSmallLine,
		"with every line asking, two fit a screenful, each with its Password field as its third small line");
	bool noneAsk[kOnlinePageMostLines] = {};
	Check(OnlineLines_PasswordTop(0, OnlineLines_View(9, 0, noneAsk), noneAsk) == -1 && OnlineLines_PasswordTop(5, two, allAsk) == -1,
		"a line that doesn't ask has no Password field, and a line not shown has none drawn");

	OnlinePagePasswordWords const passwordWords = { "Password: ", "none yet: Enter to type it", "(12 to 52 letters, digits and signs)",
		"The server refused you: a wrong password, a ban, or it's full." };
	char field[260];
	OnlineLines_PasswordLine(passwordWords, 0, false, false, false, field, sizeof(field));
	Check(strcmp(field, "Password: none yet: Enter to type it") == 0, "a Password field with nothing typed says so");
	OnlineLines_PasswordLine(passwordWords, 0, false, true, false, field, sizeof(field));
	Check(strcmp(field, "Password: The server refused you: a wrong password, a ban, or it's full.") == 0,
		"and after the relay refused the last one, it says that, in the row");
	OnlineLines_PasswordLine(passwordWords, 12, true, false, false, field, sizeof(field));
	Check(strcmp(field, "Password: ************") == 0, "12 characters typed show as 12 stars, never the characters");
	OnlineLines_PasswordLine(passwordWords, 5, false, true, true, field, sizeof(field));
	Check(strcmp(field, "Password: *****_ (12 to 52 letters, digits and signs)") == 0, "while it's typed, a _ after the stars, and the rule while it can't be sent");
	OnlineLines_PasswordLine(passwordWords, 0, false, true, true, field, sizeof(field));
	Check(strcmp(field, "Password: _ (12 to 52 letters, digits and signs)") == 0, "typing again after a refusal shows the field, not the refusal");
	OnlineLines_PasswordLine(passwordWords, 500, true, false, false, field, sizeof(field));
	Check(strlen(field) == strlen("Password: ") + kOnlinePagePasswordMostStars, "never more stars than a password can have");
	char cramped[4];
	OnlineLines_PasswordLine(passwordWords, 12, true, false, false, cramped, sizeof(cramped));
	Check(strcmp(cramped, "Pas") == 0, "and a field with too little room is cut short, never written past");

	OnlinePageView const nine = OnlineLines_View(9, 8, NULL);
	char count[32];
	OnlineLines_CountLine(9, nine, count, sizeof(count));
	Check(nine.first == 8 && nine.shown == 1 && strcmp(count, "9-9 / 9") == 0, "with 9 lines, the 9th chosen shows the last screenful, and says which");
	OnlineLines_CountLine(2, OnlineLines_View(2, 0, NULL), count, sizeof(count));
	Check(count[0] == 0, "and with 2, there's no count: they all fit");

	Check(OnlineLines_RefusedShown(0) == 0 && OnlineLines_RefusedShown(kOnlinePageMostRefused) == kOnlinePageMostRefused &&
		OnlineLines_RefusedShown(64) == kOnlinePageMostRefused - 1, "refused lines: all of them while they fit, else one fewer and a line saying how many more");

	// WHAT A ROW SAYS: the yes first, for every line; then access; then, once approved, the last find
	int const accesses[] = { kRelayAccessNotAsked, kRelayAccessAsking, kRelayAccessWaitingApproval, kRelayAccessIsApproved, kRelayAccessIsRefused, kRelayAccessNoAnswer };
	bool noYesFirst = true;

	for (int access : accesses)
	{
		noYesFirst = noYesFirst && OnlineLines_Says(kRelayLineNoYes, access) == kOnlinePageSaysNoYes;
	}

	Check(noYesFirst, "a line without the yes says so, whatever access says");

	bool accessNext = true;
	int const lineStates[] = { kRelayLineAsking, kRelayLineAnswered, kRelayLineNoAnswer, kRelayLineNotAsked };

	for (int state : lineStates)
	{
		accessNext = accessNext && OnlineLines_Says(state, kRelayAccessIsRefused) == kOnlinePageSaysRefused &&
			OnlineLines_Says(state, kRelayAccessAsking) == kOnlinePageSaysAsking && OnlineLines_Says(state, kRelayAccessWaitingApproval) == kOnlinePageSaysWaiting &&
			OnlineLines_Says(state, kRelayAccessNoAnswer) == kOnlinePageSaysNoAnswer && OnlineLines_Says(state, kRelayAccessNotAsked) == kOnlinePageSaysNotAsked;
	}

	Check(accessNext, "with the yes, a line not yet approved says where its access stands, whatever the find found");
	Check(OnlineLines_Says(kRelayLineAnswered, kRelayAccessIsApproved) == kOnlinePageSaysApprovedGames &&
		OnlineLines_Says(kRelayLineAsking, kRelayAccessIsApproved) == kOnlinePageSaysApprovedFinding &&
		OnlineLines_Says(kRelayLineNoAnswer, kRelayAccessIsApproved) == kOnlinePageSaysApprovedNoGames &&
		OnlineLines_Says(kRelayLineNotAsked, kRelayAccessIsApproved) == kOnlinePageSaysApprovedNotVisited,
		"and an approved line says what the last find found there");
	Check(OnlineLines_Says(kRelayLineAnswered, 77) == kOnlinePageSaysNotAsked, "an access state the page doesn't know is never called approved");

	// THE WORDS: the game's own, with the why or a number put between their two parts, never used as a printf form
	OnlinePageWords const words = TheWords();
	char line[256];
	OnlineLines_StateLine(words, kOnlinePageSaysWaiting, NULL, 0, line, sizeof(line));
	Check(strcmp(line, "Waiting for its owner to let you in. Enter checks again") == 0, "a waiting line (a server that still approves by hand) names no code: there is none");
	OnlineLines_StateLine(words, kOnlinePageSaysNoAnswer, "its keys don't match its line in servers.cfg", 0, line, sizeof(line));
	Check(strcmp(line, "Didn't answer: its keys don't match its line in servers.cfg. Enter tries again") == 0, "a line that didn't answer says why");
	OnlineLines_StateLine(words, kOnlinePageSaysApprovedGames, NULL, 3, line, sizeof(line));
	Check(strcmp(line, "Approved: 3 games") == 0, "an approved line says how many games");
	OnlineLines_StateLine(words, kOnlinePageSaysApprovedNotVisited, NULL, 0, line, sizeof(line));
	Check(strcmp(line, "Approved: not asked for games (more than 8 servers)") == 0, "and one past the find's first 8 says so");

	OnlinePageWords hostile = {};
	hostile.before[kOnlinePageSaysNoAnswer] = "%s%s%s%n%x";
	hostile.after[kOnlinePageSaysNoAnswer] = "%d";
	OnlineLines_StateLine(hostile, kOnlinePageSaysNoAnswer, "no answer", 0, line, sizeof(line));
	Check(strcmp(line, "%s%s%s%n%xno answer%d") == 0, "words with % in them, from a changed text file, are only letters: they're never a printf form");

	char tiny[8];
	OnlineLines_StateLine(words, kOnlinePageSaysNoYes, NULL, 0, tiny, sizeof(tiny));
	Check(strlen(tiny) == sizeof(tiny) - 1, "a line longer than its room is cut, and ended");
	OnlineLines_StateLine(words, static_cast<OnlinePageSays>(99), NULL, 0, line, sizeof(line));
	Check(strlen(line) < sizeof(line), "and a state out of range is read in range, never past the words");

	char name[128];
	OnlineLines_NameLine("New York", true, 42, "ours", "not ours", "ms", "no ping yet", name, sizeof(name));
	Check(strcmp(name, "New York (ours) - 42 ms") == 0, "a line's first line: its name, ours, and its ping");
	OnlineLines_NameLine("Friends", false, -1, "ours", "not ours", "ms", "Asking...", name, sizeof(name));
	Check(strcmp(name, "Friends (not ours) - Asking...") == 0, "and not ours, being asked, with no ping yet");

	// THE PING (added 2026-11-11 by Melanikus for the AvP port, the owner: "show the server ping to the user if no games are up"): a line
	// with a ping shows it, whatever its games; without one, "Asking..." only while it's asked, "no answer" once it didn't answer, and
	// nothing for a line never visited, whose second line says why
	OnlineLines_NameLine("Friends", false, -1, "ours", "not ours", "ms", "", name, sizeof(name));
	Check(strcmp(name, "Friends (not ours)") == 0, "a line with no ping and nothing to say in its place ends with whether it's ours, never with \" - \"");
	bool neverVisited = true;

	for (int access : accesses)
	{
		neverVisited = neverVisited && OnlineLines_PingSays(kRelayLineNoYes, access) == kOnlinePagePingNothing &&
			OnlineLines_PingSays(kRelayLineNotAsked, access) == kOnlinePagePingNothing;
	}

	Check(neverVisited, "a line never visited (no yes, or past the find's first 8) says nothing in its ping's place, whatever access says");
	Check(OnlineLines_PingSays(kRelayLineNoAnswer, kRelayAccessIsApproved) == kOnlinePagePingNoAnswer &&
		OnlineLines_PingSays(kRelayLineAsking, kRelayAccessNoAnswer) == kOnlinePagePingNoAnswer,
		"a line that didn't answer, its find or its request, says \"no answer\" there");
	Check(OnlineLines_PingSays(kRelayLineAsking, kRelayAccessAsking) == kOnlinePagePingAsking && OnlineLines_PingSays(kRelayLineAsking, kRelayAccessNotAsked) == kOnlinePagePingAsking,
		"and a line being asked says \"Asking...\" there");

	// THE TITLE'S GAP (the title was almost touching the line under it): the page's first line starts at least the gap under the title's
	// box
	Check(kOnlinePageTitleGap >= 10 && kOnlinePageFirstLineTop - (kOnlinePageTitleTop + kOnlinePageBigLine) >= kOnlinePageTitleGap,
		"the page's first line starts at least 10 pixels under the title's box");

	char refused[128];
	OnlineLines_RefusedLine("servers.cfg line", 4, "its fingerprint isn't 64 small hex digits", refused, sizeof(refused));
	Check(strcmp(refused, "servers.cfg line 4: its fingerprint isn't 64 small hex digits") == 0, "a refused line: its number and the game's own words");

	// WHAT ENTER DOES: the yes page for a line without the yes. Modified 2026-12-03 for the AvP port (version 118: approval is gone; every
	// server is open, with a password where it asks, so there's no access request to send): nothing while the line is being asked, and
	// otherwise every line is asked again, as the host page's Enter on a server that didn't answer asks them
	bool yesFirst = true;

	for (int access : accesses)
	{
		yesFirst = yesFirst && OnlineLines_Pressed(OnlineLines_Says(kRelayLineNoYes, access)) == kOnlinePageOpenTheYes;
	}

	Check(yesFirst, "Enter on a line without the yes opens its yes page, and sends nothing");
	Check(OnlineLines_Pressed(kOnlinePageSaysAsking) == kOnlinePageNothing && OnlineLines_Pressed(kOnlinePageSaysApprovedFinding) == kOnlinePageNothing,
		"nothing while the line is being asked");
	bool askAgain = true;

	for (int says = kOnlinePageSaysNoYes + 1; says <= kOnlinePageSaysApprovedNotVisited; says++)
	{
		if (says != kOnlinePageSaysAsking && says != kOnlinePageSaysApprovedFinding)
		{
			askAgain = askAgain && OnlineLines_Pressed(static_cast<OnlinePageSays>(says)) == kOnlinePageAskAgain;
		}
	}

	Check(askAgain, "with the yes, Enter asks every line again: no request goes to a server, and there's no minute to wait");

	printf(checksFailed ? "Online page: %d FAILED\n" : "Online page: all passed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
