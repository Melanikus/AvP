// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   removed the module list command, which nothing could reach, and the teleport request message is
//   written with a size limit, so it always fits
/*******************************************************************
 *
 *    DESCRIPTION: 	modcmds.cpp
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 27/11/97
 *
 *******************************************************************/

/* Includes ********************************************************/
#include "3dc.h"
#include "gadget.h"

	#if UseGadgets
		#include "module.h"
		#include "module_commands.hpp"
		#include "strategy_def.h"
		#include "dynblock.h"
	#endif
	
	#define UseLocalAssert TRUE
	#include "ourasert.h"

/* Version settings ************************************************/

/* Constants *******************************************************/

/* Macros **********************************************************/

/* Imported function prototypes ************************************/

/* Imported data ***************************************************/
		#if UseGadgets
		// Defined in the engine: the list of scenes' modules.
		extern SCENEMODULE **Global_ModulePtr;
		// Defined in map.cpp: the display block of the player's own body, which the HUD reads the player's place and strategy block from.
		extern DISPLAYBLOCK* Player;
		#endif

/* Exported globals ************************************************/

/* Internal type definitions ***************************************/

/* Internal function prototypes ************************************/

/* Internal globals ************************************************/

/* Exported function definitions ***********************************/

#if UseGadgets
// namespace ModuleCommands
void ModuleCommands :: TryToTeleport(char* UpperCasePotentialModuleName)
{
	// the test name is in upper case (since its been typed in)
	// we must test against the module names without actually
	// converting them to upper case

	// If we find a match we try to teleport the player...

	/* PRECONDITION */
	{
		GLOBALASSERT( UpperCasePotentialModuleName );
	}

	/* CODE */
	{
		char Msg[256];

		{
			_snprintf
			(
				Msg,
				sizeof(Msg) - 1,
				"TELEPORT REQUEST TO MODULE \"%s\"",
				UpperCasePotentialModuleName
			);
			Msg[sizeof(Msg) - 1] = '\0';
			
			GADGET_NewOnScreenMessage( Msg );
		}

		MODULE* pModule_Targ = FindModule( UpperCasePotentialModuleName );

		if ( !pModule_Targ )
		{
			GADGET_NewOnScreenMessage( "UNRECOGNISED MODULE" );
			return;
		}

		GLOBALASSERT( pModule_Targ );

		#if 1
		GADGET_NewOnScreenMessage( "(FOUND THE MODULE)" );
		#endif

		TeleportPlayerToModule
		(
			pModule_Targ
		);
	}
}

// ModuleCommands::FindModule: Gives the module of the level whose name matches the one typed (the case does not matter), or 0 when there is none; the screen says when the level has no module list.
MODULE* ModuleCommands :: FindModule(char* UpperCasePotentialModuleName)
{
	// allowed to return NULL if no match
	GLOBALASSERT( UpperCasePotentialModuleName );

	MODULE* pModule_Found = NULL;

	if
	(
		Global_ModulePtr
	)
	{
		SCENEMODULE* pSceneModule = Global_ModulePtr[0];

		if ( pSceneModule )
		{
			MODULE** ppModule_I = pSceneModule -> sm_marray;

			if ( ppModule_I )
			{
				int Index=0;

				// Iterate through NULL-terminated list of MODULE*s
				while ( *ppModule_I )
				{
					MODULE* pModule = *ppModule_I;

					// Diagnostic on pModule:
					{
						if
						(
							pModule -> name
						)
						{
							//use a case insensitive comparison instead of converting
							//to upper case
							#if 0
							// Get upper-case module name:
							char TempName[256];
							char* pCh_Dst = &TempName[0];
							char* pCh_Src = pModule -> name;
							int CharCount = 0;
							while ( (*pCh_Src) && (CharCount < 255) )
							{
								*(pCh_Dst++) = toupper( *(pCh_Src++));
								CharCount++;
							}

							*pCh_Dst = 0;
							#endif

							#if 1
							if
							(
								0 == _stricmp
								(
									pModule -> name,
									UpperCasePotentialModuleName
								)
							)
							{
								// Got a match:
								pModule_Found = pModule;
							}
							#else
							sprintf
							(
								Msg,
								"MODULE:%3i \"%s\"",
								Index,
								TempName
							);
							#endif
						}
					}

					// Advance to next MODULE*
					(ppModule_I++);
					Index++;

				}
			}
			else
			{
				GADGET_NewOnScreenMessage( "CANNOT FIND MODULES; SM_MARRAY IS NULL" );
			}
		}
		else
		{
			GADGET_NewOnScreenMessage( "CANNOT FIND MODULES; GLOBALMODULEPTR[0] IS NULL" );
		}
	}
	else
	{
		GADGET_NewOnScreenMessage( "CANNOT FIND MODULES; GLOBALMODULEPTR IS NULL" );
	}	

	return pModule_Found;
}

// ModuleCommands::TeleportPlayerToModule: Moves the player to the middle of the module given, if the player has a strategy block and dynamics.
void ModuleCommands :: TeleportPlayerToModule(MODULE* pModule_Dst)
{
	/* PRECONDITION */
	{
		GLOBALASSERT( pModule_Dst );
	}

	/* CODE */
	{
		if (Player )
		{
			if ( Player -> ObStrategyBlock )
			{
				// Code based around fn EmergencyPlaceObjectInModule() in PVISIBLE.C:

				if ( Player -> ObStrategyBlock -> DynPtr ) 
				{
					DYNAMICSBLOCK* dynPtr = Player -> ObStrategyBlock -> DynPtr;

					dynPtr -> Position.vx = pModule_Dst -> m_world.vx;
					dynPtr -> Position.vy = pModule_Dst -> m_world.vy;
					dynPtr -> Position.vz = pModule_Dst -> m_world.vz;
					dynPtr->LinImpulse.vx = 0;
					dynPtr->LinImpulse.vy = 0;
					dynPtr->LinImpulse.vz = 0;
					dynPtr -> PrevPosition = dynPtr -> Position;
				   
				}

				/* finally, update the sb's module */
				Player -> ObStrategyBlock -> containingModule = pModule_Dst;
			}
		}
		
	}
}
#endif // UseGadgets



/* Internal function definitions ***********************************/
