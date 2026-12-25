// AvP port by Barry Duncan.
// Modified 2026-11-23 for the AvP port (Tao 1 and 3):
//   a settings file's name is used only if it's a plain file name (plain_file_name.h): the player types it, Ctrl+V pastes it, and
//   "Previous Game" comes from language.txt, so "..\..\x" chose where the game wrote. The settings and the IP addresses are written
//   through FileStream's judged write (plain_write.h), never through a link, and a refusal says why in the log.
// Modified 2026-11-06 for the AvP port:
//   the level lists have the 32 single player levels on them, between the multiplayer levels and the custom ones
//   the settings for the new classes and Allow Staff come last in the file, checked, so older files read the same
// Modified 2026-11-03 for the AvP port:
//   multiplayer level and settings names and paths have size limits, and so do the texts read from a settings
//   file; a path that does not fit counts as a missing file, a name with dots in it stays whole, the custom
//   level name list is freed in full, a negative level number in a settings file counts as 0, and a byte below the
//   space in a description becomes a space
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "pldnet.h"
#include "menu_data.h"
#include "mp_config.h"
#include "env_info.h"
#include "level_lists.h"
#include "menus.h"
#include "list_tem.hpp"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "FileStream.h"
#include "logstring.h"
#include "marine_classes.h"
#include "plain_file_name.h"

extern void SetDefaultMultiplayerConfig();   // puts some multiplayer settings back to their defaults: the score and time limits, falling damage and the pistols' rules
extern char MP_SessionName[];   // Defined in menu_data.cpp: the name of a game being hosted
extern char MP_Config_Description[];   // Defined in menu_data.cpp: the description typed for a multiplayer configuration
extern char IPAddressString[];   // Defined in menu_data.cpp: the address typed to join a game at

#define MP_CONFIG_DIR "MPConfig"
#define MP_CONFIG_WILDCARD "MPConfig/*.cfg"

#define SKIRMISH_CONFIG_WILDCARD "MPConfig/*.skirmish_cfg"

static List<char*> ConfigurationFilenameList;   // the saved configurations found in MPConfig, by their file names without the extension
static List<char*> ConfigurationLocalisedFilenameList;   // the same, as the load page shows them (the language file's name for a stock Config1 to Config7)
char* LastDescriptionFile = 0;   // the configuration whose description was read last
char* LastDescriptionText = 0;   // its description, kept so it is read only once

AVPMENU_ELEMENT* AvPMenu_Multiplayer_LoadConfig=0;   // the rows of the page that loads a saved multiplayer configuration, made by BuildLoadMPConfigMenu

// Builds a settings file's path, "<folder><dir>/<name><extension>", in a buffer of MAX_PATH (260) bytes.
// The name is one found in the folder, up to 259 characters long, or one the player typed, so the whole path may not
// fit. A path cut short could name a different file, so in that case nothing is used: one line goes to the log, the
// buffer is left empty, FALSE comes back, and the caller acts as if the file were missing.
// The name comes from outside (typed, pasted, a file found in the folder, or language.txt's "Previous Game"), so first it must be a
// plain file name (plain_file_name.h): never a way into another folder, a device, or a hidden part of a file. A name that isn't makes
// no path at all, the same way, and the log says why, with the name shown so that it can't break the log's lines.
static BOOL BuildConfigPath(char *buffer, const char *folder, const char *dir, const char *name, const char *extension)
{
	std::string const whyNot = PlainFileName_Why(name);

	if (!whyNot.empty())
	{
		LogErrorString("configuration file name not used (" + whyNot + "): " + PlainFileName_Printable(name));
		buffer[0] = 0;
		return FALSE;
	}

	if (_snprintf(buffer, MAX_PATH - 1, "%s%s/%s%s", folder, dir, name, extension) < 0)
	{
		LogErrorString(std::string("configuration file path too long: ") + folder + dir + "/" + name + extension);
		buffer[0] = 0;
		return FALSE;
	}
	buffer[MAX_PATH - 1] = 0;
	return TRUE;
}

// Makes a copy of a text in new memory. The file name lists below keep these copies and free them later.
static char* NewStringCopy(const char* str)
{
	size_t const size = strlen(str) + 1;
	char* copy = new char[size];
	memcpy(copy, str, size);
	return copy;
}

// Makes a copy of a found file's name without its extension. It is cut at the last '.', so my.game.cfg keeps the
// whole name "my.game", and the path built from that name later finds the same file.
static char* NewNameWithoutExtension(const char* fileName)
{
	char* name = NewStringCopy(fileName);
	char* dotpos = strrchr(name, '.');
	if (dotpos) {
		*dotpos = 0;
	}
	return name;
}

// Makes the load page's rows from the configurations in MPConfig (skirmish ones in a skirmish), a stock one by its language file's name; FALSE when there are none.
BOOL BuildLoadMPConfigMenu()
{
	//delete the old list of filenames
	while (ConfigurationFilenameList.size())
	{
		delete[] ConfigurationFilenameList.first_entry();
		ConfigurationFilenameList.delete_first_entry();
	}
	while (ConfigurationLocalisedFilenameList.size())
	{
		ConfigurationLocalisedFilenameList.delete_first_entry();
	}

	// grab the home directory path
	char filePath[MAX_PATH];

	// do a search for all the configuration in the configuration directory
	const char *load_name = MP_CONFIG_WILDCARD;
	if (netGameData.skirmishMode) {
		load_name = SKIRMISH_CONFIG_WILDCARD;
	}

	// (A save folder path too long to hold the search pattern finds nothing, as if the folder were empty.)
	if (_snprintf(filePath, sizeof(filePath) - 1, "%s%s", GetSaveFolderPath(), load_name) < 0)
	{
		LogErrorString(std::string("configuration search path too long: ") + GetSaveFolderPath() + load_name);
		return FALSE;
	}
	filePath[sizeof(filePath) - 1] = 0;

	// allow a wildcard search
	WIN32_FIND_DATA wfd;

	HANDLE hFindFile = avp_FindFirstFile(filePath, &wfd);
	
	if (INVALID_HANDLE_VALUE == hFindFile) {
		return FALSE;
	}
	
	// get any path in the load_name
	ptrdiff_t nPathLen = 0;
	const char *pColon = strrchr(load_name,':');
	if (pColon) nPathLen = pColon - load_name + 1;
	const char *pBackSlash = strrchr(load_name,'/');
	if (pBackSlash)
	{
		ptrdiff_t nLen = pBackSlash - load_name + 1;
		if (nLen > nPathLen) nPathLen = nLen;
	}
	const char *pSlash = strrchr(load_name,'/');
	if (pSlash)
	{
		ptrdiff_t nLen = pSlash - load_name + 1;
		if (nLen > nPathLen) nPathLen = nLen;
	}

	do
	{
		if
		(
			!(wfd.dwFileAttributes &
				(FILE_ATTRIBUTE_DIRECTORY
				|FILE_ATTRIBUTE_SYSTEM
				|FILE_ATTRIBUTE_HIDDEN))
				// not a directory, hidden or system file
		)
		{
			char *name = NewNameWithoutExtension(wfd.cFileName);

			ConfigurationFilenameList.add_entry(name);

			BOOL localisedFilename = FALSE;
			
			//seeif this is one of the default language localised configurations
			if (!strncmp(name, "Config", 6))
			{
				if (name[6] >= '1' && name[6] <= '7' && name[7] == '\0')
				{
					TEXTSTRING_ID string_index = (TEXTSTRING_ID)(TEXTSTRING_MPCONFIG1_FILENAME+(name[6]-'1'));
					ConfigurationLocalisedFilenameList.add_entry(GetTextString(string_index));
					localisedFilename = TRUE;
				}
			}
			if (!localisedFilename)
			{
				ConfigurationLocalisedFilenameList.add_entry(name);
			}
		}
	
	} while (::FindNextFile(hFindFile, &wfd));
	
	
	if (ERROR_NO_MORE_FILES != GetLastError()) {
		printf("Error finding next file\n");
	}
	
	::FindClose(hFindFile);

	//delete the old menu
	if (AvPMenu_Multiplayer_LoadConfig) {
		delete[] AvPMenu_Multiplayer_LoadConfig;
	}

	AvPMenu_Multiplayer_LoadConfig = 0;

	if (!ConfigurationFilenameList.size()) {
		return FALSE;
	}

	//create a new menu from the list of filenames
	AvPMenu_Multiplayer_LoadConfig = new AVPMENU_ELEMENT[ConfigurationFilenameList.size()+1];

	int i;
	for (i = 0;i < ConfigurationFilenameList.size(); i++)
	{
		AvPMenu_Multiplayer_LoadConfig[i].ElementID = AVPMENU_ELEMENT_LOADMPCONFIG;
		AvPMenu_Multiplayer_LoadConfig[i].TextDescription = TEXTSTRING_BLANK;
		AvPMenu_Multiplayer_LoadConfig[i].MenuToGoTo = AVPMENU_MULTIPLAYER_CONFIG;
		AvPMenu_Multiplayer_LoadConfig[i].TextPtr = ConfigurationLocalisedFilenameList[i];
		AvPMenu_Multiplayer_LoadConfig[i].HelpString = TEXTSTRING_LOADMULTIPLAYERCONFIG_HELP;
	}

	AvPMenu_Multiplayer_LoadConfig[i].ElementID = AVPMENU_ELEMENT_ENDOFMENU;	

	return TRUE;
}

// The small font has no letters below the space, so a byte like that in a description would be drawn from the wrong
// place in the font picture. The game never writes one: only a damaged or edited settings file has them, and a space
// takes the place of each one. text must end with the usual zero byte.
static void ReplaceBytesBelowSpace(char *text)
{
	for (; *text; text++)
	{
		if ((unsigned char)*text < ' ')
		{
			*text = ' ';
		}
	}
}

// The description of configuration index, for the load page: the language file's for a stock one, else read from the file (at most 202 bytes, letters below a space made spaces); kept until another configuration's is wanted; 0 for none.
const char* GetMultiplayerConfigDescription(int index)
{
	if (index < 0 || index >= ConfigurationFilenameList.size()) {
		return 0;
	}

	const char* name = ConfigurationFilenameList[index];

	//see if we have already got the description for this file
	if (LastDescriptionFile)
	{
		if (!strcmp(LastDescriptionFile, name))
		{
			return LastDescriptionText;
		}
		else
		{
			delete[] LastDescriptionFile;
			delete[] LastDescriptionText;
			LastDescriptionFile = 0;
			LastDescriptionText = 0;
		}
	}

	// Copy the name into memory made exactly big enough for it: its length plus
	// one byte for the end marker (the zero byte that marks where a text stops).
	size_t const nameSize = strlen(name) + 1;
	LastDescriptionFile = new char[nameSize];
	memcpy(LastDescriptionFile, name, nameSize);
	
	// see if this is one of the default language localised configurations
	if (!strncmp(name, "Config", 6))
	{
		if (name[6] >= '1' && name[6] <= '7' && name[7] == '\0')
		{
			TEXTSTRING_ID string_index = (TEXTSTRING_ID)(TEXTSTRING_MPCONFIG1_DESCRIPTION+(name[6]-'1'));
			const char *descriptionText = GetTextString(string_index);
			size_t const descriptionSize = strlen(descriptionText)+1;
			LastDescriptionText = new char[descriptionSize];
			memcpy(LastDescriptionText,descriptionText,descriptionSize);
			
			return LastDescriptionText;
		}
	}

	char filename[MAX_PATH];
	if (!BuildConfigPath(filename, "", MP_CONFIG_DIR, name, netGameData.skirmishMode ? ".skirmish_cfg" : ".cfg")) {
		return 0;
	}

	// TODO - fixme
	FILE* file = avp_open_userfile(filename, "rb");
	if (!file)
	{
		return 0;
	}

	// skip to the part of the file containing the description
	fseek(file, 169, SEEK_SET);

	int description_length = 0;
	if (fread(&description_length,sizeof(int),1,file) != 1) {
		description_length = 0;
	}
	
	// The length comes from the file, so it cannot be trusted. A normal file holds the description (up to 202 bytes) with
	// its end marker, the zero byte that marks where a text stops. A length of zero or less means no description, a longer
	// one keeps the first 202 bytes, and the text always gets an end marker after the bytes read.
	if (description_length > 0)
	{
		size_t toRead = ((size_t)description_length < sizeof(MP_Config_Description)) ? (size_t)description_length : sizeof(MP_Config_Description);
		// Ask for the memory without the "crash if there is none" behaviour of a plain new (std::nothrow): if the
		// allocation fails, LastDescriptionText stays empty (0) and the menu simply shows no description, as for a file
		// with no description, instead of the game ending.
		LastDescriptionText = new(std::nothrow) char[toRead + 1];
		if (LastDescriptionText)
		{
			size_t bytesRead = fread(LastDescriptionText, 1, toRead, file);
			LastDescriptionText[bytesRead] = 0;
			ReplaceBytesBelowSpace(LastDescriptionText);
		}
	}
	fclose(file);
	
	return LastDescriptionText;
}

// Reads a text from a settings file. length is how many bytes the file says the text takes, with its end marker (the
// zero byte that marks where a text stops). A text that fits in buffer is read as it was written. A longer one, which
// only a damaged or edited file has, keeps the first bufferSize bytes and the rest is skipped, so that the values after
// it are still read from the right place. The last byte of buffer is always set to 0, so the text ends inside it.
static void ReadConfigString(FileStream &file, char *buffer, size_t bufferSize, int length)
{
	if (length > 0)
	{
		size_t toRead = ((size_t)length < bufferSize) ? (size_t)length : bufferSize;
		file.ReadBytes((uint8_t*)buffer, toRead);
		if ((size_t)length > toRead)
		{
			file.SkipBytes((int64_t)length - (int64_t)toRead);
		}
	}
	buffer[bufferSize - 1] = 0;
}

// The settings for the newer classes come last in the file, after the custom level name, so that a file from before they
// existed reads just as it always did. If the file stops before one of them, that setting keeps the default it already has.
// (Reading a number the plain way would give 0 there, not the default: no limit, and nothing allowed.)
static void ReadLaterSetting(FileStream &file, int *setting, int lowest, int highest)
{
	int32_t number = 0;

	if (file.ReadBytes((uint8_t*)&number, sizeof(number)) == sizeof(number))
	{
		*setting = Setting_FromFile(number, lowest, highest, *setting);
	}
}

// Loads the configuration at index on the load page's list (LoadMultiplayerConfiguration).
void LoadMultiplayerConfigurationByIndex(int index)
{
	if (index < 0 || index >= ConfigurationFilenameList.size()) {
		return;
	}

	LoadMultiplayerConfiguration(ConfigurationFilenameList[index]);	
}

// Loads a saved multiplayer configuration by its name: the defaults first, then each setting in the file's order, its texts held to their buffers, the later settings held to their ranges, and a custom level found again by its name (or the first level when it has gone).
void LoadMultiplayerConfiguration(const char* name)
{
	char filename[MAX_PATH];
	if (!BuildConfigPath(filename, GetSaveFolderPath(), MP_CONFIG_DIR, name, netGameData.skirmishMode ? ".skirmish_cfg" : ".cfg")) {
		return;
	}

	FileStream file;
	file.Open(filename, FileStream::FileRead, FileStream::SkipFastFileCheck);
	if (!file.IsGood()) {
		return;
	}

	// set defaults first, in case there are entries not set by this file
	SetDefaultMultiplayerConfig();

	netGameData.gameType    = (NETGAME_TYPE)file.GetUint32LE();
	netGameData.levelNumber = file.GetInt32LE();
	// (bounded: the number indexes the level name and episode arrays, and the menu only reduces it with %=, which
	// keeps a negative number negative; SaveMultiplayerConfiguration never writes a negative one)
	if (netGameData.levelNumber < 0) {
		netGameData.levelNumber = 0;
	}
	netGameData.scoreLimit  = file.GetInt32LE();
	netGameData.timeLimit   = file.GetInt32LE();
	netGameData.invulnerableTime = file.GetInt32LE();
	netGameData.characterKillValues[0] = file.GetInt32LE();
	netGameData.characterKillValues[1] = file.GetInt32LE();
	netGameData.characterKillValues[2] = file.GetInt32LE();
	netGameData.baseKillValue          = file.GetInt32LE();
	netGameData.useDynamicScoring      = file.GetInt32LE();
	netGameData.useCharacterKillValues = file.GetInt32LE();

	netGameData.maxMarine   = file.GetInt32LE();
	netGameData.maxAlien    = file.GetInt32LE();
	netGameData.maxPredator = file.GetInt32LE();
	netGameData.maxMarineGeneral    = file.GetInt32LE();
	netGameData.maxMarinePulseRifle = file.GetInt32LE();
	netGameData.maxMarineSmartgun   = file.GetInt32LE();
	netGameData.maxMarineFlamer     = file.GetInt32LE();
	netGameData.maxMarineSadar      = file.GetInt32LE();
	netGameData.maxMarineGrenade    = file.GetInt32LE();
	netGameData.maxMarineMinigun    = file.GetInt32LE();

	netGameData.allowSmartgun = file.GetInt32LE();
	netGameData.allowFlamer   = file.GetInt32LE();
	netGameData.allowSadar    = file.GetInt32LE();
	netGameData.allowGrenadeLauncher = file.GetInt32LE();
	netGameData.allowMinigun  = file.GetInt32LE();
	netGameData.allowDisc     = file.GetInt32LE();
	netGameData.allowPistol   = file.GetInt32LE();
	netGameData.allowPlasmaCaster = file.GetInt32LE();
	netGameData.allowSpeargun = file.GetInt32LE();
	netGameData.allowMedicomp = file.GetInt32LE();

	file.ReadBytes((uint8_t*)MP_SessionName, 13); // BJD - TODO (limit size of MP_SessionName or increase this value (will break compatability..)

	netGameData.maxLives         = file.GetInt32LE();
	netGameData.useSharedLives   = file.GetInt32LE();
	netGameData.pointsForRespawn = file.GetInt32LE();
	netGameData.timeForRespawn   = file.GetInt32LE();
	
	netGameData.aiKillValues[0] = file.GetInt32LE();
	netGameData.aiKillValues[1] = file.GetInt32LE();
	netGameData.aiKillValues[2] = file.GetInt32LE();

	netGameData.gameSpeed = file.GetInt32LE();

	// the length comes from the file, so the read stops at the 202 bytes of MP_Config_Description
	int description_length = file.GetInt32LE();
	ReadConfigString(file, MP_Config_Description, sizeof(MP_Config_Description), description_length);
	ReplaceBytesBelowSpace(MP_Config_Description);

	netGameData.preDestroyLights    = file.GetInt32LE();
	netGameData.disableFriendlyFire = file.GetInt32LE();
	netGameData.fallingDamage       = file.GetInt32LE();

#if LOAD_NEW_MPCONFIG_ENTRIES
	netGameData.maxMarineSmartDisc = file.GetInt32LE();
	netGameData.maxMarinePistols   = file.GetInt32LE();
	netGameData.allowSmartDisc     = file.GetInt32LE();
	netGameData.allowPistols       = file.GetInt32LE();
	netGameData.pistolInfiniteAmmo = file.GetInt32LE();
	netGameData.specialistPistols  = file.GetInt32LE();
#endif

	// read the custom level name: the length comes from the file, so the read stops at customLevelName's 40 bytes
	int length = file.GetInt32LE();
	if (length > 0) {
		ReadConfigString(file, netGameData.customLevelName, sizeof(netGameData.customLevelName), length);
	}
	else {
		netGameData.customLevelName[0] = 0;
	}

	ReadLaterSetting(file, &netGameData.maxMarineShotgun, 0, 8);
	ReadLaterSetting(file, &netGameData.maxMarineRevolver, 0, 8);
	ReadLaterSetting(file, &netGameData.maxMarineM79, 0, 8);
	ReadLaterSetting(file, &netGameData.allowShotgun, 0, 1);
	ReadLaterSetting(file, &netGameData.allowRevolver, 0, 1);
	ReadLaterSetting(file, &netGameData.allowM79, 0, 1);
	ReadLaterSetting(file, &netGameData.allowStaff, 0, 1);
	ReadLaterSetting(file, &netGameData.coopDifficulty, 0, 2);

	file.Close();

	//if the custom level name has been set , we need to find the index
	if (netGameData.customLevelName[0])
	{
		netGameData.levelNumber = GetCustomMultiplayerLevelIndex(netGameData.customLevelName,netGameData.gameType);

		if (netGameData.levelNumber < 0)
		{
			//we don't have the level
			netGameData.levelNumber = 0;
			netGameData.customLevelName[0] = 0;
		}
	}
}

// Saves the multiplayer settings as a configuration under name, in the order LoadMultiplayerConfiguration reads them; the load page's kept description is forgotten.
void SaveMultiplayerConfiguration(const char* name)
{
	char filename[MAX_PATH];
	if (!BuildConfigPath(filename, GetSaveFolderPath(), MP_CONFIG_DIR, name, netGameData.skirmishMode ? ".skirmish_cfg" : ".cfg")) {
		return;
	}
	
	::CreateDirectory(MP_CONFIG_DIR, 0);

	FileStream file;
	file.Open(filename, FileStream::FileWrite, FileStream::SkipFastFileCheck);
	if (!file.IsGood()) {
		LogErrorString(std::string("multiplayer settings not saved to ") + filename + ": " + file.WhyNotOpened());
		return;
	}

	file.PutUint32LE((uint32_t)netGameData.gameType);
	file.PutInt32LE(netGameData.levelNumber);
	file.PutInt32LE(netGameData.scoreLimit);
	file.PutInt32LE(netGameData.timeLimit);
	file.PutInt32LE(netGameData.invulnerableTime);
	file.PutInt32LE(netGameData.characterKillValues[0]);
	file.PutInt32LE(netGameData.characterKillValues[1]);
	file.PutInt32LE(netGameData.characterKillValues[2]);
	file.PutInt32LE(netGameData.baseKillValue);
	file.PutInt32LE(netGameData.useDynamicScoring);
	file.PutInt32LE(netGameData.useCharacterKillValues);

	file.PutInt32LE(netGameData.maxMarine);
	file.PutInt32LE(netGameData.maxAlien);
	file.PutInt32LE(netGameData.maxPredator);
	file.PutInt32LE(netGameData.maxMarineGeneral);
	file.PutInt32LE(netGameData.maxMarinePulseRifle);
	file.PutInt32LE(netGameData.maxMarineSmartgun);
	file.PutInt32LE(netGameData.maxMarineFlamer);
	file.PutInt32LE(netGameData.maxMarineSadar);
	file.PutInt32LE(netGameData.maxMarineGrenade);
	file.PutInt32LE(netGameData.maxMarineMinigun);

	file.PutInt32LE(netGameData.allowSmartgun);
	file.PutInt32LE(netGameData.allowFlamer);
	file.PutInt32LE(netGameData.allowSadar);
	file.PutInt32LE(netGameData.allowGrenadeLauncher);
	file.PutInt32LE(netGameData.allowMinigun);
	file.PutInt32LE(netGameData.allowDisc);
	file.PutInt32LE(netGameData.allowPistol);
	file.PutInt32LE(netGameData.allowPlasmaCaster);
	file.PutInt32LE(netGameData.allowSpeargun);
	file.PutInt32LE(netGameData.allowMedicomp);

	file.WriteBytes((uint8_t*)&MP_SessionName[0], 13); // BJD - TODO (limit size of MP_SessionName or increase this value (will break compatability..)

	file.PutInt32LE(netGameData.maxLives);
	file.PutInt32LE(netGameData.useSharedLives);
	file.PutInt32LE(netGameData.pointsForRespawn);
	file.PutInt32LE(netGameData.timeForRespawn);
	
	file.PutInt32LE(netGameData.aiKillValues[0]);
	file.PutInt32LE(netGameData.aiKillValues[1]);
	file.PutInt32LE(netGameData.aiKillValues[2]);

	file.PutInt32LE(netGameData.gameSpeed);

	// write the description of the config
	// first the length
	int length = strlen(MP_Config_Description) + 1;
	file.PutInt32LE(length);

	// and now the string
	file.WriteBytes((uint8_t*)MP_Config_Description, length);

	file.PutInt32LE(netGameData.preDestroyLights);
	file.PutInt32LE(netGameData.disableFriendlyFire);
	file.PutInt32LE(netGameData.fallingDamage);

#if SAVE_NEW_MPCONFIG_ENTRIES
	file.PutInt32LE(netGameData.maxMarineSmartDisc);
	file.PutInt32LE(netGameData.maxMarinePistols);
	file.PutInt32LE(netGameData.allowSmartDisc);
	file.PutInt32LE(netGameData.allowPistols);
	file.PutInt32LE(netGameData.pistolInfiniteAmmo);
	file.PutInt32LE(netGameData.specialistPistols);
#endif

	// write the custom level name (if relevant)
	// first the length
	length = strlen(netGameData.customLevelName) + 1;
	file.PutInt32LE(length);

	// and now the string
	file.WriteBytes((uint8_t*)netGameData.customLevelName, length);

	// the newer classes' settings come last: see ReadLaterSetting
	file.PutInt32LE(netGameData.maxMarineShotgun);
	file.PutInt32LE(netGameData.maxMarineRevolver);
	file.PutInt32LE(netGameData.maxMarineM79);
	file.PutInt32LE(netGameData.allowShotgun);
	file.PutInt32LE(netGameData.allowRevolver);
	file.PutInt32LE(netGameData.allowM79);
	file.PutInt32LE(netGameData.allowStaff);
	file.PutInt32LE(netGameData.coopDifficulty);

	file.Close();

	//clear the last description stuff
	delete[] LastDescriptionFile;
	delete[] LastDescriptionText;
	LastDescriptionFile = 0;
	LastDescriptionText = 0;
}

// Deletes the configuration file at index on the load page's list.
void DeleteMultiplayerConfigurationByIndex(int index)
{
	if (index < 0 || index >= ConfigurationFilenameList.size()) {
		return;
	}

	char filename[MAX_PATH];
	if (!BuildConfigPath(filename, GetSaveFolderPath(), MP_CONFIG_DIR, ConfigurationFilenameList[index], netGameData.skirmishMode ? ".skirmish_cfg" : ".cfg")) {
		return;
	}

	::DeleteFile(filename);
}


#define IP_ADDRESS_DIR "IP_Address"
#define IP_ADDRESS_WILDCARD "IP_Address/*.IP Address"

static List<char*> IPAddFilenameList;   // the saved addresses found in IP_Address, by their names

AVPMENU_ELEMENT* AvPMenu_Multiplayer_LoadIPAddress = 0;   // the rows of the page that loads a saved address, made by BuildLoadIPAddressMenu

// Makes the load page's rows from the addresses saved in IP_Address; FALSE when there are none.
BOOL BuildLoadIPAddressMenu()
{
	//delete the old list of filenames
	while (IPAddFilenameList.size())
	{
		delete[] IPAddFilenameList.first_entry();
		IPAddFilenameList.delete_first_entry();
	}

	//do a search for all the addresses in the address directory
	const char* load_name = IP_ADDRESS_WILDCARD;
	// allow a wildcard search
	WIN32_FIND_DATA wfd;

	HANDLE hFindFile = avp_FindFirstFile(load_name, &wfd);

	if (INVALID_HANDLE_VALUE == hFindFile) {
		return FALSE;
	}
	
	// get any path in the load_name
	ptrdiff_t nPathLen = 0;
	const char * pColon = strrchr(load_name,':');
	if (pColon) nPathLen = pColon - load_name + 1;
	const char * pBackSlash = strrchr(load_name,'/');
	if (pBackSlash)
	{
		ptrdiff_t nLen = pBackSlash - load_name + 1;
		if (nLen > nPathLen) nPathLen = nLen;
	}
	const char * pSlash = strrchr(load_name,'/');
	if (pSlash)
	{
		ptrdiff_t nLen = pSlash - load_name + 1;
		if (nLen > nPathLen) nPathLen = nLen;
	}

	do
	{
		if
		(
			!(wfd.dwFileAttributes &
				(FILE_ATTRIBUTE_DIRECTORY
				|FILE_ATTRIBUTE_SYSTEM
				|FILE_ATTRIBUTE_HIDDEN))
				// not a directory, hidden or system file
		)
		{
			char *name = NewNameWithoutExtension(wfd.cFileName);
			IPAddFilenameList.add_entry(name);
		}
	
	} while (::FindNextFile(hFindFile, &wfd));
	
	::FindClose(hFindFile);

	//delete the old menu
	if (AvPMenu_Multiplayer_LoadIPAddress) {
		delete[] AvPMenu_Multiplayer_LoadIPAddress;
	}

	//create a new menu from the list of filenames
	AvPMenu_Multiplayer_LoadIPAddress = new AVPMENU_ELEMENT[IPAddFilenameList.size()+1];

	int i;
	for (i = 0; i < IPAddFilenameList.size(); i++)
	{
		AvPMenu_Multiplayer_LoadIPAddress[i].ElementID = AVPMENU_ELEMENT_LOADIPADDRESS;	
		AvPMenu_Multiplayer_LoadIPAddress[i].TextDescription = TEXTSTRING_BLANK;	
		AvPMenu_Multiplayer_LoadIPAddress[i].MenuToGoTo = AVPMENU_MULTIPLAYERSELECTSESSION;	
		AvPMenu_Multiplayer_LoadIPAddress[i].TextPtr = IPAddFilenameList[i];	
		AvPMenu_Multiplayer_LoadIPAddress[i].HelpString = TEXTSTRING_MULTIPLAYER_LOADADDRESS_HELP;	
	}

	AvPMenu_Multiplayer_LoadIPAddress[i].ElementID = AVPMENU_ELEMENT_ENDOFMENU;	

	return (IPAddFilenameList.size() > 0); 
}


// Saves address under name, in IP_Address; nothing for an empty name or address.
void SaveIPAddress(const char* name, const char* address)
{
	if (!name) return;
	if (!address) return;
	if (!strlen(name)) return;
	if (!strlen(address)) return;

	char filename[MAX_PATH];
	if (!BuildConfigPath(filename, "", IP_ADDRESS_DIR, name, ".IP Address")) {
		return;
	}
	
	::CreateDirectory(IP_ADDRESS_DIR, 0);

	// the address and the 0 after it, as before, through FileStream's judged write (never through a link)
	FileStream file;
	file.Open(filename, FileStream::FileWrite, FileStream::SkipFastFileCheck);
	if (!file.IsGood()) {
		LogErrorString(std::string("IP address not saved to ") + filename + ": " + file.WhyNotOpened());
		return;
	}

	file.WriteBytes((const uint8_t *)address, strlen(address) + 1);
	file.Close();
}

// Reads the address saved under name into IPAddressString (16 bytes, the last made 0).
void LoadIPAddress(const char* name)
{
	if (!name) return;

	char filename[MAX_PATH];
	if (!BuildConfigPath(filename, "", IP_ADDRESS_DIR, name, ".IP Address")) {
		return;
	}

	FILE* file = avp_fopen(filename,"rb");
	if (!file) return;
	
	fread(IPAddressString,1,16,file);
	IPAddressString[15] = 0;
	
	fclose(file);
}

extern AVPMENU_ELEMENT AvPMenu_Multiplayer_Config[];   // Defined in menu_data.cpp: the host's multiplayer settings page
extern AVPMENU_ELEMENT AvPMenu_Skirmish_Config[];   // Defined in menu_data.cpp: the skirmish settings page
extern AVPMENU_ELEMENT AvPMenu_Multiplayer_Config_Join[];   // Defined in menu_data.cpp: a joiner's settings page


int NumCustomLevels = 0;   // how many custom levels were found in avp_rifs/custom
int NumMultiplayerLevels = 0;   // how many levels the multiplayer level row lists, stock and custom
int NumCoopLevels = 0;   // how many the co-operative level row lists

char** MultiplayerLevelNames = 0;   // the multiplayer level row's names
char** CoopLevelNames = 0;   // the co-operative level row's names

List<char*> CustomLevelNameList;   // the custom levels' file names, without .rif

// Lets go of the level rows' names and the custom levels' list.
void ClearMultiplayerLevelNameArray()
{
	// (This goes by the list's size because each step takes a name off the list. Counting up to the size instead would
	// stop halfway, and leave about half the names in memory.)
	while (CustomLevelNameList.size())
	{
		delete[] CustomLevelNameList.first_entry();
		CustomLevelNameList.delete_first_entry();
	}
}

// The name of a single player level for the level row: the level, then whose it is, so that the same
// place in two campaigns can be told apart. "Campaign" goes in front on the co-op list, because there
// choosing it starts the mode that plays as single player does.
static char *NewSinglePlayerLevelName(int place, int isCoopList)
{
	int campaign = kCampaignNone;
	int campaignLevel = 0;
	char buffer[200];

	LevelList_CampaignAt(place, 0, &campaign, &campaignLevel);

	int nameText = TEXTSTRING_MARINELEVELS_1;
	int speciesText = TEXTSTRING_MULTIPLAYER_MARINE;

	if (campaign == kCampaignPredator)
	{
		nameText = TEXTSTRING_PREDATORLEVELS_1;
		speciesText = TEXTSTRING_MULTIPLAYER_PREDATOR;
	}
	else if (campaign == kCampaignAlien)
	{
		nameText = TEXTSTRING_ALIENLEVELS_1;
		speciesText = TEXTSTRING_MULTIPLAYER_ALIEN;
	}

	const char *levelName = GetTextString((TEXTSTRING_ID)(nameText + campaignLevel));
	const char *speciesName = GetTextString((TEXTSTRING_ID)speciesText);

	if (isCoopList)
	{
		_snprintf(buffer, sizeof(buffer) - 1, "%s - %s (%s)", GetTextString(TEXTSTRING_CAMPAIGN_LEVEL), levelName, speciesName);
	}
	else
	{
		_snprintf(buffer, sizeof(buffer) - 1, "%s (%s)", levelName, speciesName);
	}

	buffer[sizeof(buffer) - 1] = 0;

	// Copy the name into memory made exactly big enough for it: its length plus one byte for the end marker.
	size_t const nameSize = strlen(buffer) + 1;
	char *name = (char*) AllocateMem(nameSize);
	memcpy(name, buffer, nameSize);
	return name;
}

// Makes the level rows' names once: the stock multiplayer and co-operative levels, then each custom level in avp_rifs/custom with the language file's note after it, every name held to its buffer.
void BuildMultiplayerLevelNameArray()
{
	// Holds a level's name for the menu: a custom level's file name (up to 259 characters) or a stock level's name, then a
	// note in brackets from language.txt. Every write into it below stops at its end.
	char buffer[MAX_PATH + 64];

	// only want to do this once
	if (MultiplayerLevelNames) {
		return;
	}

	// first do a search for custom level rifs
	// allow a wildcard search
	WIN32_FIND_DATA wfd;

	const char *load_name = "avp_rifs/custom/*.rif";

	HANDLE hFindFile = avp_FindFirstFile(load_name, &wfd);
	
	if (INVALID_HANDLE_VALUE != hFindFile)
	{
		char *custom_string = GetTextString(TEXTSTRING_CUSTOM_LEVEL); 
		do
		{
			if
			(
				!(wfd.dwFileAttributes &
					(FILE_ATTRIBUTE_DIRECTORY
					|FILE_ATTRIBUTE_SYSTEM
					|FILE_ATTRIBUTE_HIDDEN))
					// not a directory, hidden or system file
			)
			{
				strncpy(buffer, wfd.cFileName, sizeof(buffer) - 1);
				buffer[sizeof(buffer) - 1] = 0;
				char *dotpos = strrchr(buffer,'.'); // the last '.', as in NewNameWithoutExtension
				if (dotpos) {
					*dotpos = 0;
				}
				size_t used = strlen(buffer);
				_snprintf(buffer + used, sizeof(buffer) - 1 - used, " (%s)", custom_string);
				buffer[sizeof(buffer) - 1] = 0;

				char *name = NewStringCopy(buffer);

				CustomLevelNameList.add_entry(name);
			}
	
		} while (::FindNextFile(hFindFile, &wfd));

		::FindClose(hFindFile);
	}

	NumCustomLevels = CustomLevelNameList.size();

	NumMultiplayerLevels = LevelList_FirstCustom(MAX_NO_OF_MULTIPLAYER_EPISODES) + NumCustomLevels;
	NumCoopLevels = LevelList_FirstCustom(MAX_NO_OF_COOPERATIVE_EPISODES) + NumCustomLevels;

	MultiplayerLevelNames = (char**) AllocateMem(sizeof(char*)* NumMultiplayerLevels);

	// first the standard multiplayer levels
	for (int i = 0;i < MAX_NO_OF_MULTIPLAYER_EPISODES; i++)
	{
		char* level_name = GetTextString((TEXTSTRING_ID)(i+TEXTSTRING_MULTIPLAYERLEVELS_1));
		if (i >= 5)
		{
			// a new level
			char *new_string = GetTextString(TEXTSTRING_NEW_LEVEL);
			_snprintf(buffer, sizeof(buffer) - 1, "%s (%s)", level_name, new_string);
			buffer[sizeof(buffer) - 1] = 0;

			// Copy the name into memory made exactly big enough for it: its length plus
			// one byte for the end marker (the zero byte that marks where a text stops).
			size_t const nameSize = strlen(buffer) + 1;
			MultiplayerLevelNames[i] = (char*) AllocateMem(nameSize);
			memcpy(MultiplayerLevelNames[i], buffer, nameSize);
		}
		else {
			MultiplayerLevelNames[i] = level_name;
		}
	}

	CoopLevelNames = (char**) AllocateMem(sizeof(char*)* NumCoopLevels);

	//and the standard coop levels
	for (int i = 0; i < MAX_NO_OF_COOPERATIVE_EPISODES; i++)
	{
		char *level_name = GetTextString((TEXTSTRING_ID)(i+TEXTSTRING_COOPLEVEL_1));
		if (i >= 5)
		{
			//a new level
			char *new_string = GetTextString(TEXTSTRING_NEW_LEVEL);
			_snprintf(buffer, sizeof(buffer) - 1, "%s (%s)", level_name, new_string);
			buffer[sizeof(buffer) - 1] = 0;

			// Copy the name into memory made exactly big enough for it: its length plus
			// one byte for the end marker (the zero byte that marks where a text stops).
			size_t const nameSize = strlen(buffer) + 1;
			CoopLevelNames[i] = (char*) AllocateMem(nameSize);
			memcpy(CoopLevelNames[i], buffer, nameSize);
		}
		else {
			CoopLevelNames[i] = level_name;
		}
	}

	// then every single player level, on both lists
	for (int i = 0; i < kLevelListCampaignLevels; i++)
	{
		CoopLevelNames[MAX_NO_OF_COOPERATIVE_EPISODES + i] = NewSinglePlayerLevelName(i, TRUE);
		MultiplayerLevelNames[MAX_NO_OF_MULTIPLAYER_EPISODES + i] = NewSinglePlayerLevelName(i, FALSE);
	}

	// now add the custom level names
	for (int i = 0; i < NumCustomLevels; i++)
	{
		CoopLevelNames[i+LevelList_FirstCustom(MAX_NO_OF_COOPERATIVE_EPISODES)] = CustomLevelNameList[i];
		MultiplayerLevelNames[i+LevelList_FirstCustom(MAX_NO_OF_MULTIPLAYER_EPISODES)] = CustomLevelNameList[i];
	}

	// now initialise the environment name entries for the various configuration menus
	AVPMENU_ELEMENT *elementPtr;

	elementPtr = AvPMenu_Multiplayer_Config;

	// search for the level name element
	while (elementPtr->TextDescription != TEXTSTRING_MULTIPLAYER_ENVIRONMENT)
	{
		GLOBALASSERT(elementPtr->ElementID != AVPMENU_ELEMENT_ENDOFMENU);
		elementPtr++;
	}

	elementPtr->MaxSliderValue = NumMultiplayerLevels-1;
	elementPtr->TextSliderStringPointer = MultiplayerLevelNames;
	
	elementPtr = AvPMenu_Multiplayer_Config_Join;
	
	// search for the level name element
	while (elementPtr->TextDescription != TEXTSTRING_MULTIPLAYER_ENVIRONMENT)
	{
		GLOBALASSERT(elementPtr->ElementID != AVPMENU_ELEMENT_ENDOFMENU);
		elementPtr++;
	}
	elementPtr->MaxSliderValue = NumMultiplayerLevels-1;
	elementPtr->TextSliderStringPointer = MultiplayerLevelNames;

	elementPtr = AvPMenu_Skirmish_Config;
	
	// search for the level name element
	while (elementPtr->TextDescription != TEXTSTRING_MULTIPLAYER_ENVIRONMENT)
	{
		GLOBALASSERT(elementPtr->ElementID != AVPMENU_ELEMENT_ENDOFMENU);
		elementPtr++;
	}
	elementPtr->MaxSliderValue = NumMultiplayerLevels-1;
	elementPtr->TextSliderStringPointer = MultiplayerLevelNames;
}

// returns local index of a custom level (if it is a custom level)
int GetCustomMultiplayerLevelIndex(char* name,int gameType)
{
	char buffer[256];
	// tack ( custom) onto the end of the name, before doing the string compare
	// (The names passed in are at most 39 characters, but the note in brackets comes from language.txt and could be long.
	// If the result does not fit, the level counts as not found.)
	char *custom_string = GetTextString(TEXTSTRING_CUSTOM_LEVEL); 
	if (_snprintf(buffer, sizeof(buffer) - 1, "%s (%s)", name, custom_string) < 0) {
		return -1;
	}
	buffer[sizeof(buffer) - 1] = 0;

	// find the index of a custom level from its name
	if (gameType == NGT_Coop)
	{
		for (int i = LevelList_FirstCustom(MAX_NO_OF_COOPERATIVE_EPISODES); i < NumCoopLevels; i++)
		{
			if (!_stricmp(buffer, CoopLevelNames[i])) {
				return i;
			}
		}
	}
	else
	{
		for (int i = LevelList_FirstCustom(MAX_NO_OF_MULTIPLAYER_EPISODES); i < NumMultiplayerLevels; i++)
		{
			if (!_stricmp(buffer, MultiplayerLevelNames[i])) {
				return i;
			}
		}
	}

	return -1;
}

// Whether a level row's place is a custom level, for the game type.
bool IsCustomLevel(int index, int gameType)
{
	return LevelList_IsCustom(index, gameType == NGT_Coop ? MAX_NO_OF_COOPERATIVE_EPISODES : MAX_NO_OF_MULTIPLAYER_EPISODES);
}

// returns name of custom level (without stuff tacked on the end)
char *GetCustomMultiplayerLevelName(int index, int gameType)
{
	bool const isCustom = IsCustomLevel(index, gameType);

	// Big enough for any name BuildMultiplayerLevelNameArray makes, and every copy into it stops at its end.
	// (At 100 bytes, a custom level file name of about 90 characters or more would not fit.)
	static char return_string[MAX_PATH + 64];
	return_string[0] = 0;

	// A single player level is known by its place on the list, so it has no name here. This name is
	// looked for among the custom levels when a saved game setup is read back, and it wouldn't be found.
	if (LevelList_IsSinglePlayerLevel(index, gameType == NGT_Coop ? MAX_NO_OF_COOPERATIVE_EPISODES : MAX_NO_OF_MULTIPLAYER_EPISODES))
	{
		return return_string;
	}

	if (gameType == NGT_Coop)
	{
		strncpy(return_string, CoopLevelNames[index], sizeof(return_string) - 1);
	}
	else
	{
		strncpy(return_string, MultiplayerLevelNames[index], sizeof(return_string) - 1);
	}
	return_string[sizeof(return_string) - 1] = 0;

	// need to remove ' (custom)' from the end of the level name
	if (isCustom) {
		char *bracket_pos = strrchr(return_string,'(');
		if (bracket_pos)
		{
			bracket_pos--; //to get back to the space
			*bracket_pos = 0;
		}
	}

	return return_string;
}


// This machine's place for a level a host named: a stock level's own number when it is on the list, a custom level's place found by its name, or -1.
int GetLocalMultiplayerLevelIndex(int index, char* levelName, int gameType)
{
//	if (levelName[0] == 0)
	if (index < 100)
	{
		// not a custom level, just need to check to see if the level index is in range
		if (gameType == NGT_Coop)
		{
			if (index < LevelList_FirstCustom(MAX_NO_OF_COOPERATIVE_EPISODES)) {
				return index;
			}
		}
		else
		{
			if (index < LevelList_FirstCustom(MAX_NO_OF_MULTIPLAYER_EPISODES)) {
				return index;
			}
		}
 	}
	else
	{
		// see if we have the named level
		return GetCustomMultiplayerLevelIndex(levelName, gameType);
	}

	return -1;
}
