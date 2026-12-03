// The test of the host page: where a host chooses the server their game is hosted on (beta.2). Written 2026-11-11 by Melanikus for the
// AvP port.
//
// WHAT IT'S FOR: the owner's rulings "they will choose their friends' server", "Not 'least'" [ping], "No auto choice, they choose" and
// "Yes 'host' <ny - ping>, <eu - ping>, <we - ping> on host screen". The page shows every servers.cfg line on the menus' 640 by 480 grid,
// so nothing may be drawn off it or over anything else, and every line must be reachable. Only a line that can be hosted on (yes,
// answered; no approval since version 118, modified 2026-12-03 for the AvP port) is ever chosen, and only by Enter on its own row: the
// page's own question chooses nothing. What a host sent (its players) is hostile and is held to its limits. The words are never a
// printf form. The page's rules (host_page_rules.h) are tried here directly, with 0, 1, 2, 8, 9 and 64 lines, and every chosen row. The
// game's half (host_page.cpp, menus.cpp) is read as text below, as other tests do.
//
// Nothing here uses the network or the disk, but for reading the game's own source files.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <fstream>
#include <sstream>

#include "host_page_rules.h"

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

// Every number of lines, every chosen line: each shown row is inside the rows' room, under the one before, and the chosen line is
// always among those shown, so every line can be reached
static void TheRowsFit(int count, const char *what)
{
	bool fits = true;
	bool chosenShown = true;
	int const lines = count < kHostPageMostLines ? count : kHostPageMostLines;

	for (int chosen = -1; chosen <= count + 1; chosen++)
	{
		HostPageView const view = HostPage_View(count, chosen);
		int lastBottom = kHostPageRowsTop;
		int shown = 0;

		for (int place = 0; place < lines; place++)
		{
			int const top = HostPage_RowTop(place, view);

			if (top < 0)
			{
				continue;
			}

			shown++;
			fits = fits && top >= lastBottom && top + kHostPageSmallLine <= kHostPageCountTop;
			lastBottom = top + kHostPageRowStep;
		}

		if (chosen >= 0 && chosen < lines)
		{
			chosenShown = chosenShown && HostPage_RowTop(chosen, view) >= 0;
		}

		fits = fits && shown == view.shown && view.shown <= kHostPageMostShown && view.first >= 0 && view.first + view.shown <= lines &&
			(lines == 0 || view.shown > 0);
	}

	Check(fits, what);
	Check(chosenShown, "and whichever line is chosen, it's among those shown");
}

// Reads one of the game's files as text, from the repository's top (where the tests run)
static std::string FileText(const char *path)
{
	std::ifstream in(path, std::ios::binary);
	std::stringstream all;
	all << in.rdbuf();
	std::string text = all.str();
	std::string plain;

	for (char c : text)
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

// The text from the line that starts with start to the first end after it, or "" when start isn't there exactly once
static std::string Slice(const std::string &text, const std::string &start, const std::string &end)
{
	size_t const at = text.find(start);

	if (at == std::string::npos || text.find(start, at + 1) != std::string::npos)
	{
		return "";
	}

	size_t const stop = text.find(end, at + start.size());
	return stop == std::string::npos ? "" : text.substr(at, stop - at);
}

static bool Has(const std::string &text, const std::string &part)
{
	return text.find(part) != std::string::npos;
}

static int Count(const std::string &text, const std::string &part)
{
	int n = 0;

	for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1))
	{
		n++;
	}

	return n;
}

int main()
{
	printf("The host page's rules (host_page_rules.h)\n");

	// THE LAYOUT: every number of lines up to servers.cfg's 64, and more
	TheRowsFit(0, "with no line, no row is shown");
	TheRowsFit(1, "with 1 line, its row fits");
	TheRowsFit(2, "with 2 lines (New York and one added by hand), both rows fit");
	TheRowsFit(8, "with 8 lines, the most one find asks, all 8 rows fit at once");
	TheRowsFit(9, "with 9 lines, a screenful at a time, every row fits");
	TheRowsFit(64, "with 64 lines, servers.cfg's limit, every row fits");
	TheRowsFit(500, "and a count past the limit is held to it");

	HostPageView const eight = HostPage_View(8, -1);
	Check(eight.first == 0 && eight.shown == 8, "8 lines are all shown at once, with the question chosen");
	HostPageView const ninth = HostPage_View(9, 8);
	Check(ninth.first == 8 && ninth.shown == 1, "the ninth line, chosen, shows on a screenful of its own");

	bool columnsFit = true;
	int lastRight = kHostPageLeft;

	for (int c = 0; c < kHostPageColumns; c++)
	{
		HostPageColumn const column = HostPage_Column(c);
		columnsFit = columnsFit && column.x >= lastRight && column.width > 6 && column.x + column.width <= kHostPageRight;
		lastRight = column.x + column.width;
	}

	Check(columnsFit, "the five columns are inside the menus' edges, left to right, and none overlaps the next");
	HostPageColumn const why = HostPage_WhyColumn();
	Check(why.x == HostPage_Column(kHostPageColumnGames).x && why.x + why.width <= kHostPageRight && why.x >= HostPage_Column(kHostPageColumnPing).x +
		HostPage_Column(kHostPageColumnPing).width, "a line that can't be chosen says why after its name and its ping, inside the right edge");
	Check(HostPage_Column(-5).x == HostPage_Column(0).x && HostPage_Column(99).x == HostPage_Column(kHostPageColumns - 1).x,
		"a column number out of range is held to the first or the last");

	char countLine[48];
	HostPage_CountLine(8, HostPage_View(8, 3), countLine, sizeof(countLine));
	Check(countLine[0] == 0, "with every line shown, no count line");
	HostPage_CountLine(20, HostPage_View(20, 10), countLine, sizeof(countLine));
	Check(strcmp(countLine, "9-16 / 20") == 0, "with more, which lines are shown: \"9-16 / 20\"");

	// WHAT A ROW SAYS: only a line with its yes that answered can be hosted on; every other line says why. Modified 2026-12-03 for the
	// AvP port (version 118: approval is gone, so a line's state alone says it)
	int const states[] = { kRelayLineNoYes, kRelayLineAsking, kRelayLineAnswered, kRelayLineNoAnswer, kRelayLineNotAsked, -1, 99 };
	bool onlyAnswered = true;

	for (int state : states)
	{
		onlyAnswered = onlyAnswered && (HostPage_Says(state) == kHostPageSaysCanHost) == (state == kRelayLineAnswered);
	}

	Check(onlyAnswered, "of every state, only a line that answered can be hosted on");
	Check(HostPage_Says(kRelayLineNoYes) == kHostPageSaysNoYes && HostPage_Says(kRelayLineNoAnswer) == kHostPageSaysNoAnswer &&
		HostPage_Says(kRelayLineAsking) == kHostPageSaysAsking && HostPage_Says(kRelayLineNotAsked) == kHostPageSaysNotAsked,
		"a line without the yes, that didn't answer, that is being asked, or that wasn't asked, says which");
	Check(HostPage_Says(99) == kHostPageSaysAsking && kHostPageSaysCount == 5,
		"a state the page doesn't know can't be hosted on, and those five are all a row can say");

	// WHAT ENTER DOES: the question chooses nothing; only a line that can be hosted on is chosen
	bool questionChoosesNothing = true;
	bool onlyCanHostChosen = true;

	for (int says = kHostPageSaysCanHost; says < kHostPageSaysCount; says++)
	{
		HostPageSays const s = static_cast<HostPageSays>(says);
		questionChoosesNothing = questionChoosesNothing && HostPage_Pressed(true, s) == kHostPageSayChoose;
		onlyCanHostChosen = onlyCanHostChosen && ((HostPage_Pressed(false, s) == kHostPageChooseIt) == (s == kHostPageSaysCanHost));
	}

	Check(questionChoosesNothing, "NOTHING IS CHOSEN FOR THE PLAYER: Enter on the page's question never chooses a line, whatever the lines say");
	Check(onlyCanHostChosen, "Enter chooses a line only when it can be hosted on");
	Check(HostPage_Pressed(false, kHostPageSaysNoAnswer) == kHostPageAskAgain, "Enter on a line that didn't answer asks again");

	// THE PLAYERS: the host's number is hostile, held to its limits
	Check(HostPage_AddPlayers(0, 3) == 3 && HostPage_AddPlayers(3, 4) == 7, "the players of a line's games are added up");
	Check(HostPage_AddPlayers(0, -5) == 0 && HostPage_AddPlayers(0, 1000000) == kHostPageMostPlayersAGame,
		"a host saying fewer than none, or a million, counts as none, or the most a game can have");
	int sum = 0;

	for (int i = 0; i < 1000; i++)
	{
		sum = HostPage_AddPlayers(sum, 0x7FFFFFFF);
	}

	Check(sum == kHostPageMostPlayers, "and no number of games can make the sum overflow");

	// THE CELLS
	HostPageCells const good = HostPage_Cells(3, 7, true, "nyc");
	Check(strcmp(good.games, "3") == 0 && strcmp(good.players, "7") == 0 && strcmp(good.region, "\"nyc\"") == 0,
		"a line that can be chosen: its games, its players, and its region in quotes, as the server's own word");
	HostPageCells const early = HostPage_Cells(-4, 2, false, "");
	Check(strcmp(early.games, "0") == 0 && strcmp(early.players, "...") == 0 && strcmp(early.region, "-") == 0,
		"before they're known: \"...\" for the players, \"-\" for no region");
	HostPageCells const huge = HostPage_Cells(99999, 99999, true, "a-region-of-16ch-and-more");
	Check(atoi(huge.games) == kRelayListMostGames && atoi(huge.players) == kHostPageMostPlayers && strlen(huge.region) <= kRelayListRegionLetters + 2,
		"numbers past their limits are held to them, and a region to its 16 letters");

	// THE PING, on every line, games or none (the owner, 2026-11-11: "We should show the server ping to the user if no games are up")
	char ping[48];
	HostPage_PingWords(42, kRelayLineAnswered, "ms", "Asking...", ping, sizeof(ping));
	Check(strcmp(ping, "42 ms") == 0, "a line that answered shows its round trip, \"42 ms\", whatever its games");
	HostPage_PingWords(-1, kRelayLineAsking, "ms", "Asking...", ping, sizeof(ping));
	Check(strcmp(ping, "Asking...") == 0, "before its first answer: \"Asking...\" (PO's word)");
	HostPage_PingWords(57, kRelayLineAsking, "ms", "Asking...", ping, sizeof(ping));
	Check(strcmp(ping, "57 ms") == 0, "and while it's asked again, the round trip it had");
	bool noNumber = true;

	for (int state : { kRelayLineNoYes, kRelayLineNoAnswer, kRelayLineNotAsked, kRelayLineAnswered })
	{
		HostPage_PingWords(-1, state, "ms", "Asking...", ping, sizeof(ping));
		noNumber = noNumber && strcmp(ping, "-") == 0;
	}

	Check(noNumber, "a line with no round trip that isn't being asked shows \"-\", never \"Asking...\": its row says why");
	HostPage_PingWords(123456, kRelayLineAnswered, "ms", "Asking...", ping, sizeof(ping));
	Check(strcmp(ping, "9999 ms") == 0, "and a round trip past 9999 ms is taken as 9999");

	// THE WORDS: never a printf form (modified 2026-12-03 for the AvP port, version 118: no line is "not approved" any more, so no
	// why needs the line's name)
	HostPageWords words = {};
	words.before[kHostPageSaysNoAnswer] = "no answer: ";
	words.before[kHostPageSaysNotAsked] = "not asked: only the first ";
	words.after[kHostPageSaysNotAsked] = " servers in servers.cfg are asked";
	words.before[kHostPageSaysNoYes] = "100%s %n";
	char line[200];
	HostPage_WhyLine(words, kHostPageSaysNoAnswer, "the server couldn't be reached", line, sizeof(line));
	Check(strcmp(line, "no answer: the server couldn't be reached") == 0, "a line that didn't answer: the game's own why");
	HostPage_WhyLine(words, kHostPageSaysNotAsked, NULL, line, sizeof(line));
	Check(strcmp(line, "not asked: only the first 8 servers in servers.cfg are asked") == 0, "a line past the ones a find asks: how many are asked");
	HostPage_WhyLine(words, kHostPageSaysNoYes, NULL, line, sizeof(line));
	Check(strcmp(line, "100%s %n") == 0, "a % in the language file is only a letter, never a printf form");
	HostPage_WhyLine(words, kHostPageSaysCanHost, NULL, line, sizeof(line));
	Check(line[0] == 0, "a line that can be chosen has no why");
	char small[8];
	HostPage_WhyLine(words, kHostPageSaysNoAnswer, "the server couldn't be reached", small, sizeof(small));
	Check(strlen(small) == sizeof(small) - 1, "a why too long for its room is cut, and always ended");

	// THE WORDS SINCE VERSION 118 (modified 2026-12-03 for the AvP port: approval is gone): no page says a server approved or refused
	// this PC, or must let it in, or that a player asks one for access, and the host page says a server that answered can be chosen. An
	// identity kept on this PC that couldn't be used says to make a new one to play online.
	std::string const language = FileText("3dc/avp/language.cpp");
	Check(!Has(language, "\"Not approved on \"") && !Has(language, "refused this PC") && !Has(language, "approved you") &&
		!Has(language, "let this PC in") && !Has(language, "for access") &&
		Has(language, "\t\"The identity kept on this PC couldn't be used. Make a new one to play online.\",\n") &&
		Has(language, "\t\"Host your game on this server: players join it through its relay. Only a server that answered can be chosen.\",\n") &&
		Has(language, "\t\"No server can be hosted on now: each row says why.\",\n"),
		"no page's words say a server approved or refused this PC, must let it in, or is asked for access; the host page says a server that "
		"answered can be chosen");
	// And a relay that doesn't answer a handshake (added 2026-12-03 for the AvP port, version 118): the relay answers no refusal, so its
	// words say what it may be and what the player can do, never to ask for access, which nothing does any more. A wrong password has
	// words of its own (NetRelay_WhyAfterPassword).
	std::string const networking = FileText("3dc/networking.cpp");
	Check(!Has(networking, "for access") && !Has(networking, "been approved") &&
		Has(networking, "case kNetRelayV2NoAnswer: return \"the relay didn't answer (it may be down or busy, or this PC's key may be banned there: try again in a moment)\";\n"),
		"a relay that didn't answer is told in words that say what it may be and to try again, never to ask for access");

	// THE GAME'S HALF, read as text: what the rules can't prove alone
	printf("The game's half (host_page.cpp, menus.cpp)\n");
	std::string const page = FileText("3dc/avp/win95/frontend/host_page.cpp");
	std::string const menus = FileText("3dc/avp/win95/frontend/menus.cpp");
	Check(!page.empty() && !menus.empty(), "the page's file and the menus' file are there");

	std::string const opened = Slice(page, "bool HostPage_Opened(AVPMENU_ELEMENT *rows, int room)\n{", "\n}\n");
	size_t const cleared = opened.find("(void)RelayList_HostOn(-1);");
	size_t const question = opened.find("rows[0] = question;");
	Check(cleared != std::string::npos && question != std::string::npos && cleared < question && cleared < opened.find("RelayList_FindGames();"),
		"NO AUTO CHOICE: the page clears the choice first thing, before it asks the lines or writes its rows");
	Check(Has(opened, "AVPMENU_ELEMENT const question = {AVPMENU_ELEMENT_HOSTLINE, {TEXTSTRING_HOSTPAGE_CHOOSE}, {static_cast<uint32_t>(kHostPageChooseRow)}"),
		"and its first row, where the cursor starts, is the question, which is no line");

	std::string const pressed = Slice(page, "bool HostPage_PressedRow(int row)\n{", "\n}\n");
	size_t const chooseCase = pressed.find("case kHostPageChooseIt:");
	size_t const hostOn = pressed.find("if (RelayList_HostOn(place))");
	Check(chooseCase != std::string::npos && hostOn != std::string::npos && chooseCase < hostOn && Count(pressed, "RelayList_HostOn(") == 1 &&
		pressed.find("switch (HostPage_Pressed(false, says))") < chooseCase, "a line is chosen only in Enter's kHostPageChooseIt, decided by the rules from what relay_list says of it");
	Check(Count(page, "RelayList_HostOn(") == 2, "and the page names RelayList_HostOn only there and to clear the choice");
	std::string const askAgain = Slice(pressed, "case kHostPageAskAgain:", "return false;");
	Check(Count(page, "RelayList_FindGames();") == 2 && Has(opened, "RelayList_FindGames();") && Has(askAgain, "RelayList_FindGames();"),
		"the page asks the lines only as it opens and when the player presses Enter on a line that didn't answer: never on a timer, never on each answer");
	std::string const drawRow = Slice(page, "void HostPage_DrawRow(const AVPMENU_ELEMENT *row, int brightness, int chosenElement)\n{", "\n}\n");
	size_t const pingDrawn = drawRow.find("Cell(ping, HostPage_Column(kHostPageColumnPing), top, light);");
	size_t const canHostOnly = drawRow.find("if (says == kHostPageSaysCanHost)\n\t{");
	Check(pingDrawn != std::string::npos && canHostOnly != std::string::npos && pingDrawn < canHostOnly && Count(drawRow, "Cell(ping,") == 1 &&
		Has(drawRow, "HostPage_PingWords(now.pingMs, now.state, "), "EVERY LINE SHOWS ITS OWN PING, games or none, whether or not it can be chosen (the owner's ask, 2026-11-11)");

	// The menus: Start game and Co-op campaign open the page, every time, and only a choice there goes on
	std::string const press = Slice(menus, "case AVPMENU_ELEMENT_GOTOMENU:\n\t\tcase AVPMENU_ELEMENT_GOTOMENU_GFX:\n\t\t{", "\n\t\t}\n");
	Check(Has(press, "hostPageGoesTo = static_cast<enum AVPMENU_ID>(elementPtr->MenuToGoTo);") && Has(press, "SetupNewMenu(AVPMENU_HOST_ON);") &&
		Has(press, "elementPtr->MenuToGoTo == AVPMENU_MULTIPLAYER_CONFIG || elementPtr->MenuToGoTo == AVPMENU_COOP_HOST"),
		"Start game and Co-op campaign open the host page, every time");
	std::string const lineRow = Slice(menus, "case AVPMENU_ELEMENT_HOSTLINE:\n\t\t{\n\t\t\tif (interactionID", "\n\t\t}\n");
	Check(Has(lineRow, "== AVPMENU_ELEMENT_INTERACTION_SELECT && HostPage_PressedRow(elementPtr->MaxValue))") && Has(lineRow, "SetupNewMenu(hostPageGoesTo);"),
		"and the menus go on from it, to where the host was going, only when HostPage_PressedRow chose a line");
	Check(!Has(menus, "MP_HostOnChoice") && !Has(menus, "HostOnChoices") && !Has(menus, "HostOnFollowsTheRow") && !Has(menus, "HostOnChoiceForARun"),
		"the Host on row is gone, so nothing on the Multiplayer page chooses a line");

	// A Hudson run (hostrow=online with hoston=, Third's): it presses the row of the line it names, as a player does, and never one by default
	std::string const run = Slice(menus, "static bool ChooseOnTheHostPageForARun(void)\n{", "\n}\n");
	Check(Has(run, "const char *const name = Hudson_HostOnName();") && Has(run, "!HostPage_RowCanBeChosen(row = HostPage_RowNamed(name))") &&
		Has(run, "PressTheRowForARun(AVPMENU_ELEMENT_HOSTLINE, row, ") && !Has(run, "RelayList_HostOn("),
		"a Hudson run presses the row of the line hoston= names, waited for, as a player does; it never chooses a line itself, nor the first by default");
	Check(Count(menus, "ChooseOnTheHostPageForARun()") == 1 && Has(Slice(menus, "static bool HostThroughTheRowsForARun(int level)\n{", "\n}\n"),
		"if (!ChooseOnTheHostPageForARun() || AvPMenus.CurrentMenu != AVPMENU_MULTIPLAYER_CONFIG)"), "and a run that chose nothing hosts nothing");

	// The Multiplayer page's rows: the player's name, the Online row, then the rows that host, and no Host on row (moved here from
	// server_yes_page_test, 2026-11-11)
	std::string const data = FileText("3dc/avp/win95/frontend/menu_data.cpp");
	std::string const setter = Slice(data, "void MenuData_SetMultiplayerRows(void)\n{", "\n}\n");
	size_t const nameRow = setter.find("= PlayerNameRow;");
	size_t const onlineRow = setter.find("= OnlineRow;");
	size_t const startRow = setter.find("= StartGameRow;");
	Check(nameRow != std::string::npos && onlineRow != std::string::npos && startRow != std::string::npos && nameRow < onlineRow && onlineRow < startRow &&
		!Has(data, "HostOnRow") && !Has(data, "MP_HostOnChoice"), "the Multiplayer page goes from the player's name and the Online row to Start game, with no Host on row");

	// WITH NO SERVERS.CFG LINE (added 2026-11-11, the owner's ruling R-GOAL-9, "Online off in beta.2", so it ships no servers.cfg, and his
	// "Hide them"): the page has only the player's name and the Online row, as Start game, Co-op campaign and Join game all need a server;
	// and the Online page, with no server, has only Back and one line: in a build that plays no online games, that it plays none, true
	// whether or not a servers.cfg is there (PO's A and B, 2026-11-11, after the check with a servers.cfg put in by hand)
	Check(Has(setter, "\tAvPMenu_Multiplayer[row++] = OnlineRow;\n\n") && Has(setter, "\tif (RelayList_LineCount() > 0)\n\t{\n"
		"\t\tAvPMenu_Multiplayer[row++] = StartGameRow;\n\t\tAvPMenu_Multiplayer[row++] = CoopRow;\n\t\tAvPMenu_Multiplayer[row++] = JoinGameRow;\n\t}\n") &&
		Count(setter, "AvPMenu_Multiplayer[row++] =") == 6, "with no good servers.cfg line, the Multiplayer page has no Start game, Co-op campaign or Join game");
	std::string const online = FileText("3dc/avp/win95/frontend/online_page.cpp");
	std::string const top = Slice(online, "void OnlineLines_DrawTop(int chosen)\n{", "\n}\n");
	size_t const off = top.find("\tif (!RelayList_PlaysOnline())\n\t{\n\t\tSmallLine(GetTextString(TEXTSTRING_ONLINE_OFF), kOnlinePageRefusedTop, ONE_FIXED / 2);\n\t\treturn;\n\t}\n");
	Check(off != std::string::npos && off < top.find("const char *const fileWords = RelayList_FileWords();") && Count(online, "TEXTSTRING_ONLINE_OFF") == 1 &&
		!Has(online, "RelayList_HasNoServersFile"), "and in a build that plays no online games, the Online page says so in one line, before any file's words");
	// Modified 2026-12-02 (the open servers): the page draws no access code at all now
	Check(!Has(top, "ourCode") && !Has(online, "ourCode") && Has(top, "\tif (lineCount > 0 && answer != TEXTSTRING_BLANK)\n"),
		"the Online page draws no access code at all, and WITH NO SERVER no answer of the identity's");
	// (Modified 2026-12-02, the open servers' password: the rows are written by WriteTheRows, which also gives a line that asks for a
	// password its Password row, and each row's line and kind)
	std::string const onlinePageOpened = Slice(online, "bool OnlineLines_Opened(AVPMENU_ELEMENT *rows, int room)\n{", "\n}\n");
	std::string const written = Slice(online, "void WriteTheRows(AVPMENU_ELEMENT *rows)\n\t{", "\n\t}\n");
	// (Modified 2026-12-03 for the AvP port, version 118: no name to send any more, as no access request is sent)
	Check(Has(onlinePageOpened, "\tWriteTheRows(rows);\n") && Has(written, "\t\tif (lineCount > 0)\n\t\t{\n\t\t\trowLines[row] = lineCount;\n\t\t\trowKinds[row] = kRowNewIdentity;\n\t\t\trows[row++] = newIdentity;\n\t\t}\n") &&
		Has(written, "rows[row++] = newIdentity;\n\t\t}\n\n\t\trowLines[row] = lineCount;\n\t\trowKinds[row] = kRowBack;\n\t\trows[row++] = back;\n") &&
		Count(written, "rows[row++] =") == 4 && !Has(written, "kRowName"),
		"and its rows are only Back: Make a new identity comes only with a server (no Copy access code since the open servers, no name to send since version 118)");
	// THE PASSWORD ROWS (added 2026-12-02, the open servers): a line that asks for a password gets a Password row right after its own,
	// typed into that line's own run-only text (relay_list.cpp), drawn by the page as a * for each character; the rows are written again
	// for a line found to ask later, never while something is being typed
	Check(Has(written, "char *const text = linesAsk[place] ? RelayList_PasswordTextOn(place) : NULL;") && Has(written, "{(int*)text}, {0}, TEXTSTRING_ONLINE_PASSWORD_HELP};") &&
		Has(written, "rowKinds[row] = kRowPassword;"), "a line that asks for a password gets a Password row, right after its own, typed into that line's own text");
	std::string const passwordRows = Slice(online, "bool OnlineLines_DrawLineRow(const AVPMENU_ELEMENT *row, int brightness, int chosen, bool typing)\n{", "\n}\n");
	Check(Has(passwordRows, "OnlineLines_PasswordLine(words, typed, NetRelay_PasswordIsGood(row->TextPtr, typed), refused, typing, field, sizeof(field));") &&
		Count(passwordRows, "row->TextPtr") == 2, "it's drawn as stars: what's typed is only measured and checked, never drawn");
	std::string const passwordMenus = FileText("3dc/avp/win95/frontend/menus.cpp");
	Check(Has(passwordMenus, "bool const mayRewrite = AvPMenus.CurrentMenu == AVPMENU_ONLINE && !AvPMenus.UserEnteringText;") &&
		Has(passwordMenus, "if (OnlineLines_Frame(mayRewrite ? &chosen : NULL))"), "the rows are written again for a line found to ask later, never while something is typed");
	Check(Has(online, "\tif (row->ElementID == AVPMENU_ELEMENT_TEXTFIELD)\n\t{\n\t\treturn -1;\n\t}") && !Has(online, "OnlinePageName"),
		"and no text field is drawn as one of the page's own rows: a Password row never is (version 118: the name to send was the one)");
	// AND IT NEITHER LOADS NOR MAKES THIS PC'S IDENTITY (PO's call, 2026-11-11, Tao 1): a private key on disk it would never use. Every way
	// the pages reach it asks first, and nothing else on them calls the identity's two doors. With online play the identity is loaded as before.
	std::string const take = Slice(online, "\tvoid TakeTheIdentity(void)\n\t{", "\n\t}\n");
	size_t const takeGate = take.find("\t\tif (!RelayList_PlaysOnline())\n\t\t{\n\t\t\thaveIdentity = false;\n\t\t\treturn;\n\t\t}\n");   // (no access code to clear since the open servers)
	Check(takeGate != std::string::npos && takeGate < take.find("\t\thaveIdentity = Net_OurIdentity(ourStatics, ourFingerprint);\n") && Count(online, "Net_OurIdentity(") == 1,
		"WITHOUT ONLINE PLAY the pages never load or make this PC's identity; with it, they load it as before");
	std::string const makeNew = Slice(online, "\t\tcase kOnlineNewIdentityYes:\n\t\t{", "\n\t\t}\n");
	size_t const makeGate = makeNew.find("\t\t\tif (!RelayList_PlaysOnline())\n\t\t\t{\n\t\t\t\t*page = AVPMENU_ONLINE;\n\t\t\t\treturn true;\n\t\t\t}\n");
	Check(makeGate != std::string::npos && makeGate < makeNew.find("Net_MakeNewIdentity()") && Count(online, "Net_MakeNewIdentity(") == 1,
		"and a new identity is never made without online play, even if its question were reached");
	Check(Has(FileText("3dc/avp/language.cpp"), "\t\"servers.cfg isn't used:\",\n\t\"This version of the game plays no online games: online play comes in a later release.\",\n") &&
		Has(FileText("3dc/avp/langenum.h"), "\tTEXTSTRING_SERVERS_FILE_NOT_USED,        // before the game's words for why no line is used (RelayList_FileWords)\n"
		"\tTEXTSTRING_ONLINE_OFF,"), "and those words are \"This version of the game plays no online games: online play comes in a later release.\", in their id's place");
	Check(Has(data, "static AVPMENU_ELEMENT AvPMenu_HostOn[kHostPageRowRoom] = { {AVPMENU_ELEMENT_ENDOFMENU} };") &&
		Has(data, "{AVPMENU_FONT_SMALL,\tTEXTSTRING_HOSTPAGE_TITLE,\t\t\tAvPMenu_HostOn,\t\t\t\t\tAVPMENU_MULTIPLAYER, 0},"),
		"the host page has room for every line's row, and Esc on it goes back to the Multiplayer page");

	printf(checksFailed ? "Host page: %d FAILED\n" : "Host page: all passed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
