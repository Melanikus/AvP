#ifndef _ConfigFile_h_
#define _ConfigFile_h_

#include <string>

// Reads the settings file AliensVsPredator.cfg from the save folder into memory. If there is none, makes one with the default values. False if it cannot.
bool Config_Load();
// Writes the settings in memory to the settings file, put together first and then written through the plain write, never through a link at the file's name. False if it cannot.
bool Config_Save();
// The whole number a setting holds, or the default given if the setting is not there.
int Config_GetInt(const std::string &heading, const std::string &variable, int defaultValue);
// Sets a setting to a whole number.
void Config_SetInt(const std::string &heading, const std::string &variable, int newValue);
// Sets a setting to text.
void Config_SetString(const std::string &heading, const std::string &variable, const std::string &newValue);
// The text a setting holds, with its quotes taken off, or the default given if the setting is not there.
std::string Config_GetString(const std::string &heading, const std::string &variable, const std::string &defaultString);
// The yes or no a setting holds, or the default given if it is not there or is not a yes or no.
bool Config_GetBool(const std::string &heading, const std::string &variable, bool defaultValue);
// Sets a setting to yes or no.
void Config_SetBool(const std::string &heading, const std::string &variable, bool newValue);

#endif
