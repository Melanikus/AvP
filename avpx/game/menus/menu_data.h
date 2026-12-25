// Modified 2026-11-06 by Melanikus for the AvP port:
//   the sidearm a player chose
#ifndef _AvP_MenuData_h_
#define _AvP_MenuData_h_

#include "pldnet.h"

#define MAX_MULTIPLAYER_NAME_LENGTH 10

extern int MP_Species;   // Defined in menu_data.cpp: the species, or marine kind, chosen for a network game
extern int MP_Sidearm;   // Defined in menu_data.cpp: the sidearm this player chose (kSidearmPistol or kSidearmRevolver), kept on this machine only
extern int MP_GameStyle;   // Defined in menu_data.cpp: the game style chosen for a network game
extern int MP_LevelNumber;   // Defined in menu_data.cpp: the level chosen for a network game

extern char MP_Config_Description[202];   // Defined in menu_data.cpp: the description typed for a multiplayer configuration to be saved
extern char MP_PlayerName[NET_PLAYERNAMELENGTH+3];   // Defined in menu_data.cpp: the player's name for a network game
extern char MP_SessionName[MAX_MULTIPLAYER_NAME_LENGTH+23];   // Defined in menu_data.cpp: the name of a game being hosted

// Writes the Multiplayer page's rows, each time it opens: the player's name; the Online row (online_page.h); then Start game, Co-op
// campaign and Join game, as in 1999. Added 2026-11-10 by Melanikus for the AvP port, in place of MenuData_ShowOnlineAccessRow; modified
// 2026-11-11 (the owner's rulings: "they will choose their friends' server", "No auto choice, they choose"): there's no Host on row any
// more, as Start game and Co-op campaign open the host page, where the player chooses the server (host_page.h).
void MenuData_SetMultiplayerRows(void);

#endif