// gammacontrol.h: the game's gamma setting: see gammacontrol.cpp.

#ifndef _included_GammaControl_h_
#define _included_GammaControl_h_ 1

// Starts the gamma at the setting given and makes the table
extern void InitialiseGammaSettings(int gamma);
// Makes the table again when the setting asked for has changed
extern void UpdateGammaSettings();
// The gamma setting asked for
extern int RequestedGammaSetting;


#endif
