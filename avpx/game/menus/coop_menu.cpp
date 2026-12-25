// The pages of the co-op campaign: see coop_menu.h. Written 2026-11-07 by Melanikus for the AvP port. Credit: Melanikus and Bobblen
// (the co-op campaign system follows Bobblen's avp-forever, rewritten).

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "pldnet.h"
#include "coop_in_game.h"
#include "menus.h"
#include "menu_data.h"
#include "env_info.h"
#include "level_lists.h"
#include "mp_config.h"
#include "custom_maps.h"
#include "coop_menu.h"
#include "networking.h"
#include "ourasert.h"
#include "language.h"

#include <stdio.h>
#include <string.h>

#include <vector>

// Defined in menu_data.cpp: the rows of the co-op host's page.
extern AVPMENU_ELEMENT AvPMenu_CoopHost[];
// Defined in menu_data.cpp: the rows of the co-op joiner's page, the same as the host's but unable to change.
extern AVPMENU_ELEMENT AvPMenu_CoopJoin[];
// Defined in menu_data.cpp: the rows of the page for a player the co-op game has ended for.
extern AVPMENU_ELEMENT AvPMenu_CoopOut[];
// Defined in menu_data.cpp: the rows of the pause menu in a co-op campaign.
extern AVPMENU_ELEMENT AvPMenu_InCoopGame[];
// Defined in menu_data.cpp: the rows of the co-op Players page.
extern AVPMENU_ELEMENT AvPMenu_CoopPlayers[];
// MinimalNetCollectMessages: Defined in pldnet.cpp: reads the messages that have arrived from the other machines, with nothing else done.
extern void MinimalNetCollectMessages(void);
// SetDefaultMultiplayerConfig: Defined in pldnet.cpp: puts the multiplayer settings back to their defaults.
extern void SetDefaultMultiplayerConfig();
// Defined in d3_func.cpp (and render_null.cpp): the number a picture that can't be found is given.
extern texID_t MISSING_TEXTURE;
// Defined in menu_gfx.cpp: the picture of the marine's level 1; the next levels' pictures follow it.
extern texID_t AVPMENUGFX_MARINE_EPISODE1;
// Defined in menu_gfx.cpp: the picture of the marine's level 7, which the bonus levels share.
extern texID_t AVPMENUGFX_MARINE_EPISODE7;
// Defined in menu_gfx.cpp: the picture of the predator's level 1; the next levels' pictures follow it.
extern texID_t AVPMENUGFX_PREDATOR_EPISODE1;
// Defined in menu_gfx.cpp: the picture of the alien's level 1; the next levels' pictures follow it.
extern texID_t AVPMENUGFX_ALIEN_EPISODE1;

// Which campaign the page's campaign row shows: 0 the marine's, 1 the predator's, 2 the alien's, 3 a custom map.
int CoopRowCampaign = 0;
// Which place in the campaign the Start at row shows.
int CoopRowPlace = 0;
// Which species the page's species row shows; only a custom map leaves it to choose.
int CoopRowSpecies = 0;
// The words of the players row: how many have joined.
char CoopRowPlayers[kCoopRowTextBytes] = "";
// The words of the row that names who has not reported having the map.
char CoopRowNoMap[kCoopRowTextBytes] = "";
// The words of the map line on the joiner's page and the page for a player who is out: whether the map is here, or the map or campaign that ended.
char CoopRowMapLine[kCoopRowTextBytes] = "";

// The game's list of levels gives a custom level this number, so a game's description is the same for every custom level
static const uint16_t kLevelNumberOfACustomLevel = 100;

// The names on the Start at row. It holds pointers, and everything it points at stays where it is while the page is open.
static std::vector<char *> placeNames;
// The campaign whose levels the Start at row lists now, so the list is made again only when the campaign changes.
static int campaignOnTheRow = kCampaignNone;

// What the page after a co-op game says, noted before the game is wiped. kCoopLastWordNone means nothing to say.
static CoopLastWord lastWord = kCoopLastWordNone;

// The text of each joiner's row on the host's page
static char removeRowText[NET_MAXPLAYERS - 1][kCoopRowTextBytes];
// How many Remove rows the host's page has now, one for each joiner.
static int removeRowsShown = 0;
// Whether the game being played is a custom map played with others, which decides the page to go back to when it ends.
static bool playingACustomMapWithOthers = false;

// RowOf: The row of a page whose text is this one; the rows are in menu_data.cpp, and a test checks they are all there.
static AVPMENU_ELEMENT *RowOf(AVPMENU_ELEMENT *page, int textOfTheRow)
{
	for (AVPMENU_ELEMENT *row = page; row->ElementID != AVPMENU_ELEMENT_ENDOFMENU; row++)
	{
		if (row->TextDescription == (uint32_t)textOfTheRow)
		{
			return row;
		}
	}

	// The rows are in menu_data.cpp, and coop_lobby_test checks they're all there
	GLOBALASSERT(0);
	return page;
}

// CoopMenu_LevelName: A level's name in a campaign, as the Start at row shows it; a custom map's name for the custom campaign, and an empty text for a place outside the campaign.
char *CoopMenu_LevelName(int campaign, int place)
{
	if (campaign == kCampaignCustom)
	{
		return netGameData.coopCustomMap;
	}

	// A place outside the campaign has no name. Every caller has checked it, so this is only the last word on it.
	if (place < 0 || place >= Campaign_LevelCount(campaign))
	{
		return GetTextString(TEXTSTRING_BLANK);
	}

	int const firstName = campaign == kCampaignPredator ? TEXTSTRING_PREDATORLEVELS_1 : campaign == kCampaignAlien ? TEXTSTRING_ALIENLEVELS_1 : TEXTSTRING_MARINELEVELS_1;

	return GetTextString((enum TEXTSTRING_ID)(firstName + place));
}

// Fills the Start at row for this campaign. A joiner has only the one map the host named.
static void FillPlaceNames(AVPMENU_ELEMENT *page, int campaign, bool isTheHostsPage)
{
	placeNames.clear();

	if (campaign == kCampaignCustom)
	{
		if (!isTheHostsPage)
		{
			placeNames.push_back(netGameData.coopCustomMap);
		}

		for (int map = 0; isTheHostsPage && map < CustomMaps_Count(); map++)
		{
			placeNames.push_back(const_cast<char *>(CustomMaps_Name(map)));
		}
	}
	else
	{
		for (int place = 0; place < Campaign_LevelCount(campaign); place++)
		{
			placeNames.push_back(CoopMenu_LevelName(campaign, place));
		}
	}

	// A joiner who hasn't heard the host's choice yet has nothing to show
	if (placeNames.empty())
	{
		placeNames.push_back(GetTextString(TEXTSTRING_BLANK));
	}

	AVPMENU_ELEMENT *const row = RowOf(page, TEXTSTRING_COOP_START_AT);

	row->TextSliderStringPointer = placeNames.data();
	row->MaxSliderValue = (int)placeNames.size() - 1;
	campaignOnTheRow = campaign;
}

// ---- The host's page

// The rows are the truth: what they say goes into the game's own numbers, and from there into the host's choice.
static void HostRowsToTheGame(void)
{
	// A custom map is only offered if there is one to play
	int const mostCampaignRow = CustomMaps_Count() > 0 ? 3 : 2;

	RowOf(AvPMenu_CoopHost, TEXTSTRING_CAMPAIGN_LEVEL)->MaxSliderValue = mostCampaignRow;

	if (CoopRowCampaign < 0 || CoopRowCampaign > mostCampaignRow)
	{
		CoopRowCampaign = 0;
	}

	int const campaign = kCampaignMarine + CoopRowCampaign;
	bool const isCustom = campaign == kCampaignCustom;

	if (campaign != campaignOnTheRow)
	{
		FillPlaceNames(AvPMenu_CoopHost, campaign, true);
		CoopRowPlace = 0;
	}

	if (CoopRowPlace < 0 || CoopRowPlace >= (int)placeNames.size())
	{
		CoopRowPlace = 0;
	}

	netGameData.gameType = NGT_Coop;
	netGameData.coopCampaign = campaign;
	netGameData.coopCampaignLevel = isCustom ? 0 : CoopRowPlace;

	memset(netGameData.coopCustomMap, 0, sizeof(netGameData.coopCustomMap));
	memset(netGameData.coopCustomMapSum, 0, sizeof(netGameData.coopCustomMapSum));
	netGameData.coopCustomMapSize = 0;

	AVPMENU_ELEMENT *const speciesRow = RowOf(AvPMenu_CoopHost, TEXTSTRING_CUSTOMMAPS_SPECIES);

	if (isCustom)
	{
		// Names on the list have been checked, and they fit: kCoopMapNameBytes is the longest a name can be, with its end marker
		strncpy(netGameData.coopCustomMap, CustomMaps_Name(CoopRowPlace), sizeof(netGameData.coopCustomMap) - 1);
		CustomMaps_SizeAndSum(CoopRowPlace, &netGameData.coopCustomMapSize, netGameData.coopCustomMapSum);

		// Only a custom map leaves this to choose: each campaign has its own species
		speciesRow->ElementID = AVPMENU_ELEMENT_TEXTSLIDER;

		if (CoopRowSpecies < 0 || CoopRowSpecies > kCoopChoiceMostSpecies)
		{
			CoopRowSpecies = 0;
		}
	}
	else
	{
		speciesRow->ElementID = AVPMENU_ELEMENT_DUMMYTEXTSLIDER;
		CoopRowSpecies = campaign - kCampaignMarine;
	}

	netGameData.coopCustomSpecies = CoopRowSpecies;
}

// Tells anyone searching what's chosen now, so a game on someone's list never names an old choice
static void HostSaysWhatTheGameIs(int lobbyState)
{
	if (netGameData.coopCampaign == kCampaignCustom)
	{
		Net_SayWhatTheGameIs(kLevelNumberOfACustomLevel, netGameData.coopCustomMap, MP_SessionName, (uint8_t)lobbyState);
		return;
	}

	netGameData.levelNumber = LevelList_PlaceOf(MAX_NO_OF_COOPERATIVE_EPISODES, netGameData.coopCampaign, netGameData.coopCampaignLevel);
	Net_SayWhatTheGameIs((uint16_t)netGameData.levelNumber, GetCustomMultiplayerLevelName(netGameData.levelNumber, NGT_Coop), MP_SessionName, (uint8_t)lobbyState);
}

// How many are here, and who hasn't said they have the map, so the host knows before pressing Start who'll be left on the page
static void HostPlayerLines(void)
{
	int joined = 0;
	const char *names[NET_MAXPLAYERS];
	int count = 0;

	for (int place = 0; place < NET_MAXPLAYERS; place++)
	{
		NetID const id = netGameData.playerData[place].playerId;

		if (id == 0)
		{
			continue;
		}

		joined++;

		if (id != AvPNetID && !Net_CoopPlayerHasTheMap(place))
		{
			names[count++] = netGameData.playerData[place].name;
		}
	}

	// As many as fit on the row, and how many more there are
	CoopNames_Line(CoopRowNoMap, sizeof(CoopRowNoMap), names, count, NET_PLAYERNAMELENGTH, GetTextString(TEXTSTRING_COOP_AND_MORE), kCoopRowMostLetters);

	_snprintf(CoopRowPlayers, sizeof(CoopRowPlayers) - 1, "%d", joined);
	CoopRowPlayers[sizeof(CoopRowPlayers) - 1] = 0;

	if (CoopRowNoMap[0] == 0)
	{
		strncpy(CoopRowNoMap, GetTextString(TEXTSTRING_COOP_NOBODY), sizeof(CoopRowNoMap) - 1);
	}
}

// One row for each joiner, from this row on, so that the rows above stay where they are as players come and go. Says true if the rows have
// changed. The lobby's page and the Players page each keep a count of their own.
static bool HostRemoveRows(AVPMENU_ELEMENT *firstRow, int &rowsShownBefore)
{
	int rows = 0;

	for (int place = 0; place < NET_MAXPLAYERS && rows < NET_MAXPLAYERS - 1; place++)
	{
		NetID const id = netGameData.playerData[place].playerId;

		if (id == 0 || id == AvPNetID)
		{
			continue;
		}

		_snprintf(removeRowText[rows], sizeof(removeRowText[rows]) - 1, "%s %s", GetTextString(TEXTSTRING_COOP_REMOVE), netGameData.playerData[place].name);
		removeRowText[rows][sizeof(removeRowText[rows]) - 1] = 0;

		firstRow[rows].ElementID = AVPMENU_ELEMENT_COOP_REMOVE;
		firstRow[rows].TextPtr = removeRowText[rows];
		firstRow[rows].MaxValue = place;
		rows++;
	}

	bool const changed = rows != rowsShownBefore;

	rowsShownBefore = rows;

	for (int row = rows; row < NET_MAXPLAYERS - 1; row++)
	{
		firstRow[row].ElementID = AVPMENU_ELEMENT_ENDOFMENU;
	}

	return changed;
}

// CoopMenu_HostRemoves: The host has pressed a player's Remove row: the player is put out of the game. The number is their place on the list of players.
void CoopMenu_HostRemoves(int place)
{
	if (place >= 0 && place < NET_MAXPLAYERS)
	{
		Net_RemoveThisPlayer(netGameData.playerData[place].playerId);
	}
}

// CoopMenu_HostPageOpens: The host's page opens the game: finds the custom maps again, sets the campaign's own settings, hosts the game and writes the rows from the choices. False if the game couldn't be opened.
bool CoopMenu_HostPageOpens(void)
{
	campaignOnTheRow = kCampaignNone;
	removeRowsShown = 0;

	// Found afresh each time the page opens, so a map added while the game runs shows up
	CustomMaps_Find();

	// The campaign's own settings. The page the host came from puts back whatever else was set up, when the host goes back to it.
	SetDefaultMultiplayerConfig();
	netGameData.gameType = NGT_Coop;
	netGameData.coopCampaign = kCampaignMarine;
	netGameData.coopCampaignLevel = 0;

	// Online, through the server servers.cfg names, or not at all (modified 2026-11-10 by Melanikus for the AvP port, the owner's ruling for beta.2: "Everything over nyc3")
	uint16_t const firstLevel = (uint16_t)LevelList_PlaceOf(MAX_NO_OF_COOPERATIVE_EPISODES, kCampaignMarine, 0);
	NetResult const hosted = Net_HostGame(MP_PlayerName, MP_SessionName, 0, NGT_Coop, firstLevel);

	if (hosted == NET_FAIL)
	{
		return false;
	}

	netGameData.disableFriendlyFire = TRUE;
	netGameData.coopKeepKit = 1;
	netGameData.coopDifficulty = I_Medium;

	Net_CoopLobbyOpens();
	HostRowsToTheGame();

	return true;
}

// HostEveryFrame: One frame of the host's page: reads the messages, writes the rows into the game's numbers, counts who has joined, tells anyone searching what is chosen, and sends. Says whether the Remove rows changed.
static CoopPageAnswer HostEveryFrame(void)
{
	MinimalNetCollectMessages();

	HostRowsToTheGame();
	HostPlayerLines();
	HostSaysWhatTheGameIs(kCoopLobbyOpen);

	Net_CoopHostSays();
	NetSendMessages();

	return HostRemoveRows(RowOf(AvPMenu_CoopHost, TEXTSTRING_LEVELSELECT_START) + 1, removeRowsShown) ? kCoopPageRowsChanged : kCoopPageStays;
}

// CoopMenu_HostStarts: The host has pressed Start: takes the choice and the campaign, tells the others, and starts. False if there is nothing to start, because a custom map's file has gone.
bool CoopMenu_HostStarts(void)
{
	HostRowsToTheGame();

	unsigned int size = 0;
	unsigned char sum[kCoopMapSumBytes];

	if (netGameData.coopCampaign == kCampaignCustom && !CustomMaps_SizeAndSum(CoopRowPlace, &size, sum))
	{
		return false;
	}

	Campaign_ChooseRollNumber();
	Net_CoopTakeTheCampaign();
	HostSaysWhatTheGameIs(kCoopLobbyUnderWay);
	Net_CoopHostStarts();

	playingACustomMapWithOthers = netGameData.coopCampaign == kCampaignCustom;
	CustomMaps_SetPlaying(playingACustomMapWithOthers);
	CustomMaps_ForgetPictures();

	return true;
}

// ---- The joiner's page

// A joiner's rows only ever show what the host's choice said, which pldnet.cpp has already checked
static void JoinerRowsFromTheChoice(void)
{
	int const campaign = netGameData.coopCampaign;

	if (campaign != campaignOnTheRow)
	{
		FillPlaceNames(AvPMenu_CoopJoin, campaign, false);
	}

	bool const isCustom = campaign == kCampaignCustom;

	CoopRowCampaign = campaign >= kCampaignMarine ? campaign - kCampaignMarine : 0;
	CoopRowPlace = isCustom ? 0 : netGameData.coopCampaignLevel;
	CoopRowSpecies = netGameData.coopCustomSpecies;

	// Checked as it arrived. This row of pointers is the one thing here that would read past its end if that ever changed.
	if (CoopRowPlace < 0 || CoopRowPlace >= (int)placeNames.size())
	{
		CoopRowPlace = 0;
	}

	if (CoopRowSpecies < 0 || CoopRowSpecies > kCoopChoiceMostSpecies)
	{
		CoopRowSpecies = 0;
	}

	enum TEXTSTRING_ID line = TEXTSTRING_COOP_WAITING;

	if (Net_CoopChoiceIsHeard())
	{
		int const answer = Net_CoopMyMapAnswer();

		line = answer == kCoopMapIsHere ? TEXTSTRING_COOP_MAP_HERE : answer == kCoopMapIsDifferent ? TEXTSTRING_COOP_MAP_DIFFERENT : TEXTSTRING_COOP_MAP_MISSING;
	}

	strncpy(CoopRowMapLine, GetTextString(line), sizeof(CoopRowMapLine) - 1);
	CoopRowMapLine[sizeof(CoopRowMapLine) - 1] = 0;

	int joined = 0;

	for (int place = 0; place < NET_MAXPLAYERS; place++)
	{
		joined += netGameData.playerData[place].playerId != 0 ? 1 : 0;
	}

	_snprintf(CoopRowPlayers, sizeof(CoopRowPlayers) - 1, "%d", joined);
	CoopRowPlayers[sizeof(CoopRowPlayers) - 1] = 0;
}

// CoopMenu_JoinPageOpens: The joiner's page opens: finds the custom maps again, the list a host's words are looked up in, and writes the rows from the host's choice.
void CoopMenu_JoinPageOpens(void)
{
	campaignOnTheRow = -1;

	// The list a host's words are looked up in. A name is never used for anything but finding one of these.
	CustomMaps_Find();
	JoinerRowsFromTheChoice();
}

// What each way of being out says: the sentence, its help line, and the second row, which names what was finished or the map that's
// missing. A removed player, who may have been turned away at the door, and one whose host left need only the sentence.
struct CoopOutPage
{
	CoopLastWord word;
	enum TEXTSTRING_ID sentence;
	enum TEXTSTRING_ID help;
	enum TEXTSTRING_ID secondRow;  // TEXTSTRING_BLANK for none
};

// What each way of being out says: its sentence, its help line and its second row.
static const CoopOutPage kOutPages[] =
{
	{kCoopLastWordLeftBehind, TEXTSTRING_COOP_LEFT_BEHIND, TEXTSTRING_COOP_MAP_LINE_HELP, TEXTSTRING_COOP_MAP_LINE},
	{kCoopLastWordRemoved, TEXTSTRING_COOP_REMOVED, TEXTSTRING_BLANK, TEXTSTRING_BLANK},
	{kCoopLastWordHostLeft, TEXTSTRING_COOP_HOST_LEFT, TEXTSTRING_BLANK, TEXTSTRING_BLANK},
	{kCoopLastWordCampaignComplete, TEXTSTRING_COOP_CAMPAIGN_COMPLETE, TEXTSTRING_BLANK, TEXTSTRING_CAMPAIGN_LEVEL},
	{kCoopLastWordMapComplete, TEXTSTRING_COOP_MAP_COMPLETE, TEXTSTRING_BLANK, TEXTSTRING_COOP_MAP_LINE},
};

// CoopMenu_OutPageOpens: The page for a player the co-op game has ended for: works out what to say from how it ended, once. False if nothing did, and there is nothing to say.
bool CoopMenu_OutPageOpens(void)
{
	// A removed player trying again comes straight here from the door, so that's asked first
	if (Net_WasRemovedByTheHost())
	{
		lastWord = kCoopLastWordRemoved;
	}

	CoopLastWord const word = lastWord;

	// Said once: the next game starts with nothing to say
	lastWord = kCoopLastWordNone;

	for (size_t i = 0; i < sizeof(kOutPages) / sizeof(kOutPages[0]); i++)
	{
		if (kOutPages[i].word == word)
		{
			AvPMenu_CoopOut[0].TextDescription = kOutPages[i].sentence;
			AvPMenu_CoopOut[0].HelpString = kOutPages[i].help;
			AvPMenu_CoopOut[1].TextDescription = kOutPages[i].secondRow;
			AvPMenu_CoopOut[1].ElementID = kOutPages[i].secondRow == TEXTSTRING_BLANK ? AVPMENU_ELEMENT_ENDOFMENU : AVPMENU_ELEMENT_DUMMYTEXTFIELD;
			return true;
		}
	}

	return false;
}

// CoopMenu_TheGameIsEnding: Called as a network game ends, before anything is wiped: notes why it ended, and what the second row will name, for the page after it.
void CoopMenu_TheGameIsEnding(void)
{
	int const campaign = netGameData.coopCampaign;
	bool const hostHasGone = AvP.Network == I_Peer && netGameData.myGameState == NGS_Error_HostLost;

	lastWord = CoopLastWord_AtTheEnd(campaign != kCampaignNone, campaign == kCampaignCustom, Coop_TheCampaignIsOver(), Net_WasRemovedByTheHost(), hostHasGone);

	// The second row names what was finished. The game's end wipes the names, so they're kept now.
	if (lastWord == kCoopLastWordMapComplete)
	{
		strncpy(CoopRowMapLine, netGameData.coopCustomMap, sizeof(CoopRowMapLine) - 1);
	}
	else if (lastWord == kCoopLastWordCampaignComplete)
	{
		int const row = campaign >= kCampaignMarine && campaign <= kCampaignAlien ? campaign - kCampaignMarine : 0;
		int const difficulty = netGameData.coopDifficulty >= 0 && netGameData.coopDifficulty <= 2 ? netGameData.coopDifficulty : 0;

		_snprintf(CoopRowMapLine, sizeof(CoopRowMapLine) - 1, "%s, %s", GetTextString((enum TEXTSTRING_ID)(TEXTSTRING_COOP_CAMPAIGN_MARINE + row)), GetTextString((enum TEXTSTRING_ID)(TEXTSTRING_DIFFICULTY_EASY + difficulty)));
	}

	CoopRowMapLine[sizeof(CoopRowMapLine) - 1] = 0;
}

// CoopMenu_HasALastWord: Whether there is something to tell the player about the game that just ended; the main menus go to that page first.
bool CoopMenu_HasALastWord(void)
{
	return lastWord != kCoopLastWordNone;
}

// ---- During the game

// CoopMenu_InGameMenuOpens: The pause menu in a campaign opens: on the host's machine Quit becomes a question, on any other it quits.
void CoopMenu_InGameMenuOpens(void)
{
	AVPMENU_ELEMENT *quit = AvPMenu_InCoopGame;

	while (quit[1].ElementID != AVPMENU_ELEMENT_ENDOFMENU)
	{
		quit++;
	}

	if (AvP.Network == I_Host)
	{
		quit->ElementID = AVPMENU_ELEMENT_GOTOMENU;
		quit->MenuToGoTo = AVPMENU_COOP_HOSTQUITS;
	}
	else
	{
		quit->ElementID = AVPMENU_ELEMENT_QUITGAME;
	}
}

// CoopMenu_PlayerLine: One player's line, as "NAME: alive". False if nobody is at that place on the list.
bool CoopMenu_PlayerLine(int place, char *line, size_t room)
{
	if (room == 0 || place < 0 || place >= NET_MAXPLAYERS || netGameData.playerData[place].playerId == 0)
	{
		return false;
	}

	NETGAME_PLAYERDATA const &player = netGameData.playerData[place];
	NetID const host = AvP.Network == I_Host ? AvPNetID : Net_HostPlayerID();
	CoopPlayerState const state = CoopPlayer_State(player.startFlag != 0, player.playerId == host, player.playerAlive != 0);
	const TEXTSTRING_ID words = state == kCoopPlayerAlive ? TEXTSTRING_COOP_ALIVE : state == kCoopPlayerOut ? TEXTSTRING_COOP_OUT : TEXTSTRING_COOP_JOINING;
	char name[NET_PLAYERNAMELENGTH + 1];

	// A name from another machine is copied up to its room, so a missing end can't run on into the line
	memcpy(name, player.name, NET_PLAYERNAMELENGTH);
	name[NET_PLAYERNAMELENGTH] = 0;

	_snprintf(line, room - 1, "%s: %s", name, GetTextString(words));
	line[room - 1] = 0;
	return true;
}

// The text of each player's line on the Players page
static char playerRowText[NET_MAXPLAYERS][100];
// How many Remove rows the Players page has now.
static int playerRemoveRowsShown = 0;

// CoopMenu_PlayersPageFrame: Each frame of the Players page: fills in its rows, a line for each player and on the host's machine the Remove rows after them. True if the number of rows changed.
bool CoopMenu_PlayersPageFrame(void)
{
	int rows = 0;

	for (int place = 0; place < NET_MAXPLAYERS; place++)
	{
		if (CoopMenu_PlayerLine(place, playerRowText[rows], sizeof(playerRowText[rows])))
		{
			AvPMenu_CoopPlayers[rows].ElementID = AVPMENU_ELEMENT_COOP_PLAYER;
			AvPMenu_CoopPlayers[rows].TextPtr = playerRowText[rows];
			rows++;
		}
	}

	bool changed = false;

	// The rest of the player rows, and on the host's machine the Remove rows after them
	if (AvP.Network == I_Host)
	{
		changed = HostRemoveRows(&AvPMenu_CoopPlayers[rows], playerRemoveRowsShown);
	}
	else
	{
		AvPMenu_CoopPlayers[rows].ElementID = AVPMENU_ELEMENT_ENDOFMENU;
	}

	static int playerRowsShown = 0;

	changed = changed || rows != playerRowsShown;
	playerRowsShown = rows;
	return changed;
}

// This joiner has the map, and the host has started. It's what the joiner's own Start does in every other kind of game.
static void JoinerGoesIntoTheLoad(void)
{
	Net_CoopLobbyEnds();
	Net_CoopTakeTheCampaign();

	netGameData.myStartFlag = 1;

	// The host has to hear this, or it never says this player has joined
	AddNetMsg_PlayerDescription();
	NetSendMessages();

	playingACustomMapWithOthers = netGameData.coopCampaign == kCampaignCustom;
	CustomMaps_SetPlaying(playingACustomMapWithOthers);
	CustomMaps_ForgetPictures();
}

// The game has gone on without this player, or the host has put them out, so they leave it. Staying would hold a seat, and hold the others
// up on the loading screen. Leaving wipes everything the rows of this page show, so the player moves to a page that shows none of it.
static CoopPageAnswer JoinerIsOut(void)
{
	// The one thing to keep from the wipe: the name of the map a player left behind would need
	strncpy(CoopRowMapLine, netGameData.coopCustomMap, sizeof(CoopRowMapLine) - 1);
	CoopRowMapLine[sizeof(CoopRowMapLine) - 1] = 0;

	lastWord = Net_WasRemovedByTheHost() ? kCoopLastWordRemoved : kCoopLastWordLeftBehind;

	CoopMenu_PageLeft();
	return kCoopPageJoinerIsOut;
}

// JoinerEveryFrame: One frame of the joiner's page: reads the messages, and says whether the page stays, the host has gone, the game starts for this joiner, or this joiner is out.
static CoopPageAnswer JoinerEveryFrame(void)
{
	MinimalNetCollectMessages();

	// Told why, so a page can say so, and this player can see it before going back
	if (Net_WasRemovedByTheHost())
	{
		return JoinerIsOut();
	}

	if (netGameData.myGameState == NGS_Error_HostLost)
	{
		return kCoopPageHostHasGone;
	}

	JoinerRowsFromTheChoice();

	if (Net_CoopHostHasStarted())
	{
		if (Net_CoopMyMapAnswer() == kCoopMapIsHere)
		{
			JoinerGoesIntoTheLoad();
			return kCoopPageGoesToTheLoad;
		}

		return JoinerIsOut();
	}

	Net_CoopJoinerSays();
	NetSendMessages();

	return kCoopPageStays;
}

// ---- Both

// CoopMenu_EveryFrame: One frame of either page, after which menus.cpp does what the answer says.
CoopPageAnswer CoopMenu_EveryFrame(bool isTheHostsPage)
{
	return isTheHostsPage ? HostEveryFrame() : JoinerEveryFrame();
}

// CoopMenu_PageLeft: Either page is being left, by the player or because the host has gone: closes or leaves the game and lets go of the custom maps' pictures.
void CoopMenu_PageLeft(void)
{
	if (AvP.Network != I_No_Network)
	{
		EndAVPNetGame();
	}

	CustomMaps_ForgetPictures();
}

// CoopMenu_Picture: A picture for the chosen level: the episode's own, or the custom map's; the bonus levels share one. MISSING_TEXTURE if it has none.
texID_t CoopMenu_Picture(void)
{
	int const campaign = netGameData.coopCampaign;

	if (campaign == kCampaignCustom)
	{
		// On either page, the map is found among this machine's own, by name
		return CustomMaps_Picture(CustomMaps_Named(netGameData.coopCustomMap, sizeof(netGameData.coopCustomMap)));
	}

	texID_t first = AVPMENUGFX_MARINE_EPISODE1;
	int basicLevels = MAX_NO_OF_BASIC_MARINE_EPISODES;

	if (campaign == kCampaignPredator)
	{
		first = AVPMENUGFX_PREDATOR_EPISODE1;
		basicLevels = MAX_NO_OF_BASIC_PREDATOR_EPISODES;
	}
	else if (campaign == kCampaignAlien)
	{
		first = AVPMENUGFX_ALIEN_EPISODE1;
		basicLevels = MAX_NO_OF_BASIC_ALIEN_EPISODES;
	}
	else if (campaign != kCampaignMarine)
	{
		return MISSING_TEXTURE;
	}

	int const place = netGameData.coopCampaignLevel;

	if (place < 0 || place >= Campaign_LevelCount(campaign))
	{
		return MISSING_TEXTURE;
	}

	// The bonus levels share one picture, as they do on the single player pages
	return place >= basicLevels ? AVPMENUGFX_MARINE_EPISODE7 : first + place;
}

// CoopMenu_PageAfterACustomMap: The page to go back to when a custom map ends, which depends on how it was started (an AVPMENU_ID): the multiplayer page for a map played with others, the custom maps page otherwise.
int CoopMenu_PageAfterACustomMap(void)
{
	int const page = playingACustomMapWithOthers ? AVPMENU_MULTIPLAYER : AVPMENU_CUSTOMMAPS;

	playingACustomMapWithOthers = false;
	return page;
}
