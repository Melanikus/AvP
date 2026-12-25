/*******************************************************************
 *
 *    DESCRIPTION: 	iofocus.cpp
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 21/11/97
 *              Modified 2026-12-18 for the AvP port: IOFOCUS_Get, IOFOCUS_Set and the focus they kept are gone (only
 *              the second console, which was never shown, set it, and that console is gone)
 *
 *******************************************************************/

/* Includes ********************************************************/
#include "3dc.h"
#include "iofocus.h"
#include "gadget.h"
#include "menus.h"
#include "psnd.h"
#define UseLocalAssert TRUE
#include "ourasert.h"

/* Version settings ************************************************/

/* Constants *******************************************************/

/* Macros **********************************************************/

/* Imported function prototypes ************************************/
extern int InGameMenusAreRunning(void);

/* Imported data ***************************************************/


/* Exported globals ************************************************/

/* Internal type definitions ***************************************/

/* Internal function prototypes ************************************/

/* Internal globals ************************************************/
static bool iofocus_AcceptTyping = false;

/* Exported function definitions ***********************************/
bool IOFOCUS_AcceptControls(void)
{
	return !iofocus_AcceptTyping;
}

// IOFOCUS_AcceptTyping: Says whether key presses go to the typing line (true) and not to the game's controls.
bool IOFOCUS_AcceptTyping(void)
{
	return iofocus_AcceptTyping;
}

// IOFOCUS_Toggle: Switches the keys between the game's controls and the typing line, unless the in-game menus are running.
void IOFOCUS_Toggle(void)
{
	#if CONSOLE_DEBUGGING_COMMANDS_ACTIVATED||!(PREDATOR_DEMO||MARINE_DEMO||ALIEN_DEMO)
	if (InGameMenusAreRunning()) return;;

	iofocus_AcceptTyping = !iofocus_AcceptTyping;
	if (iofocus_AcceptTyping)
	{
		Sound_Play(SID_CONSOLE_ACTIVATES,NULL);
	}
	else
	{
		Sound_Play(SID_CONSOLE_DEACTIVATES,NULL);
		RemoveTheConsolePlease();
	}
	#endif
}


/* Internal function definitions ***********************************/