#ifndef _included_AvP_MP_Config_h_
#define _included_AvP_MP_Config_h_

BOOL BuildLoadMPConfigMenu();   // makes the load page's rows from the configurations in MPConfig (skirmish ones in a skirmish), a stock one by its language file's name; FALSE when there are none
void LoadMultiplayerConfigurationByIndex(int index);   // loads the configuration at index on the load page's list (LoadMultiplayerConfiguration)
void LoadMultiplayerConfiguration(const char* name);   // loads a saved multiplayer configuration by its name
void SaveMultiplayerConfiguration(const char* name);   // saves the multiplayer settings as a configuration under name, in the order LoadMultiplayerConfiguration reads them; the load page's kept description is forgotten
const char* GetMultiplayerConfigDescription(int index);   // the description of configuration index, for the load page
void DeleteMultiplayerConfigurationByIndex(int index);   // deletes the configuration file at index on the load page's list

BOOL BuildLoadIPAddressMenu();   // makes the load page's rows from the addresses saved in IP_Address; FALSE when there are none
void SaveIPAddress(const char* name,const char* address);   // saves address under name, in IP_Address; nothing for an empty name or address
void LoadIPAddress(const char* name);   // reads the address saved under name into IPAddressString (16 bytes, the last made 0)

#define LOAD_NEW_MPCONFIG_ENTRIES  (1)
#define SAVE_NEW_MPCONFIG_ENTRIES  (1)

extern int NumCustomLevels;   // Defined in mp_config.cpp: how many custom levels were found
extern int NumMultiplayerLevels;   // Defined in mp_config.cpp: how many levels the multiplayer level row lists
extern int NumCoopLevels;   // Defined in mp_config.cpp: how many the co-operative level row lists

// list of all multiplayer level names as they appear in the menus
extern char** MultiplayerLevelNames;
extern char** CoopLevelNames;   // Defined in mp_config.cpp: the co-operative level row's names

extern void BuildMultiplayerLevelNameArray();   // makes the level rows' names once
void ClearMultiplayerLevelNameArray();   // lets go of the level rows' names and the custom levels' list

bool IsCustomLevel(int index, int gameType);   // whether a level row's place is a custom level, for the game type

// returns local index of a custom level (if it is a custom level)
int GetCustomMultiplayerLevelIndex(char* name, int gameType);

// returns name of custom level (without stuff tacked on the end)
char *GetCustomMultiplayerLevelName(int index, int gameType);

int GetLocalMultiplayerLevelIndex(int index, char *levelName, int gameType);   // this machine's place for a level a host named: a stock level's own number when it is on the list, a custom level's place found by its name, or -1

#endif // _included_AvP_MP_Config_h_
