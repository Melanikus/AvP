#ifndef _included_showcmds_h_ /* Is this your first time? */
#define _included_showcmds_h_ 1

/* KJL 14:42:10 29/03/98 - ShowCmds.h

	defines the variables that describe the status of the debugging text


	eg. if ShowDebuggingText.FPS == 1, then the frame-rate show be displayed.

*/

// One switch for each kind of debugging text the game can show: the frame rate, the environment, the coordinates, the module, the target, networking, dynamics, the gun's place, tears, the polygon count and sounds.
struct DEBUGGINGTEXTOPTIONS
{
	unsigned int FPS :1;
	unsigned int Environment :1;
	unsigned int Coords :1;
	unsigned int Module :1;
	unsigned int Target :1;

	unsigned int Networking: 1;
	unsigned int Dynamics :1;
	unsigned int GunPos :1;
	unsigned int Tears :1;
	unsigned int PolyCount :1;
	unsigned int Sounds :1;
};

// Which kinds of debugging text are shown now; the commands below switch them.
extern struct DEBUGGINGTEXTOPTIONS ShowDebuggingText;

#ifdef AVP_DEBUG_VERSION
	#define DEBUGGING_TEXT_ON 1
#else
	#define DEBUGGING_TEXT_ON 0
#endif

// Defined in io.cpp: writes a formatted line to the debugging text, as PrintDebuggingText does, in the release build too.
extern int ReleasePrintDebuggingText(const char* t, ...);

#endif
