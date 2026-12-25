/*
	
	modcmds.hpp

*/
// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   removed the module list command, which nothing could reach

#ifndef _modcmds
#define _modcmds 1

	#ifndef MODULE_INCLUDED
	#include "module.h"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/
	namespace ModuleCommands
	{
		// Looks for the module whose name was typed (in capitals), and moves the player into it; says on the screen when it cannot be found.
		void TryToTeleport(char* UpperCasePotentialModuleName);

		// Gives the module whose name matches the one typed (the case does not matter), or 0 when there is none.
		MODULE* FindModule(char* UpperCasePotentialModuleName);
			// allowed to return NULL if no match

		// Moves the player into the module given, to a place inside it.
		void TeleportPlayerToModule(MODULE* pModule_Dst);
	};
	


/* End of the header ****************************************************/

#endif
