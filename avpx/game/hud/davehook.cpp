// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   temporary text objects are let go automatically when the code using them ends, instead of by hand;
//   the message font is made by a small function that hands it back (it works the same as before);
//   deleted the reference-tracking debug code, which was switched off and never compiled
/*******************************************************************
 *
 *    DESCRIPTION: 	davehook.cpp
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 18/11/97
 *
 *******************************************************************/

/* Includes ********************************************************/
#include "3dc.h"
#include "davehook.h"
#include "r2base.h"
// hooks to R2 code
#include "gadget.h"
// hooks to gadgets code
#include "daemon.h"
// hooks to daemon code
#include "reentrant_queue.h"
#include "iofocus.h"
#include "hud_gadget.hpp"
#include "console_variable.hpp"
#include "console_command.hpp"
#include "missions.hpp"
#include "index_font.hpp"
// Includes for console variables:
#include "text_expansion.hpp"
// Includes for console commands:
#include "console_variable.hpp"
#include "module_commands.hpp"
#include "text_report_gadget.hpp"
#include "console_bind.hpp"
#include "console_batch.hpp"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "menus.h"

/* Version settings ************************************************/

/* Constants *******************************************************/

/* Macros **********************************************************/

/* Imported function prototypes ************************************/

/* Imported data ***************************************************/

	// Defined in io.cpp: which keys are down now, one byte for each key.
	extern unsigned char KeyboardInput[];

	// Defined in vdb.cpp: the size of the screen (SDB_Width and SDB_Height) and where the view sits on it.
	extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

	// Defined in io.cpp: not 0 when text written with textprint is shown.
	extern int bEnableTextprint;
	// Defined in io.cpp: not 0 when text written with textprint at a place is shown.
	extern int bEnableTextprintXY;

/* Exported globals ************************************************/
	#if 0
	// Not compiled (inside #if 0): a test number of 0.5 in fixed point.
	int FixP_Test = (ONE_FIXED/2);
	#endif

/* Internal type definitions ***************************************/

/* Internal function prototypes ************************************/
	namespace Testing
	{
		// VVTest: Prints a line to the debugging text, for trying the console's calls of functions with no argument and no answer (defined further down).
		void VVTest(void);
		// VITest: Prints a line with its number to the debugging text, for trying the console's calls of functions that take a number (defined further down).
		void VITest(int);
		// IVTest: Prints a line to the debugging text and gives 180, for trying the console's calls of functions that give a number (defined further down).
		int IVTest(void);
		// IITest: Prints a line with its number to the debugging text and gives twice the number, for trying the console's calls of functions that take and give a number (defined further down).
		int IITest(int);

		// DumpRefCounts: Writes out the reference counts of the console's objects: it only says on the screen that the information is switched off when the game is built (defined further down).
		void DumpRefCounts(void);
//		void DumpVideoMode(void);
	};
	// True from a screen mode change until the first frame after it, when the keys pressed in the menu are thrown away so that they cannot open the typing line.
	static int bFirstFrame = FALSE;

/* Internal globals ************************************************/

/* Exported function definitions ***********************************/
/*static*/ void ConsoleVariable :: CreateAll(void)
{
	// hook to create all the console variables
	// (to make it easy to add new ones)


	MakeSimpleConsoleVariable_Int
	(
		TextExpansion ::  bVerbose, // int& Value_ToUse,
		"EXPV", // ProjChar* pProjCh_ToUse,
		"(VERBOSE REPORTS OF TEXT EXPANSIONS)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1  // int MaxVal_New
	);

	#if 0
	MakeSimpleConsoleVariable_Int
	(
		bEnableTextprint, // int& Value_ToUse,
		"TEXT", // ProjChar* pProjCh_ToUse,
		"(ENABLE/DISABLE DIAGNOSTIC TEXT)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1  // int MaxVal_New
	);

	MakeSimpleConsoleVariable_Int
	(
		bEnableTextprintXY, // int& Value_ToUse,
		"TEXTXY", // ProjChar* pProjCh_ToUse,
		"(ENABLE/DISABLE POSITIONED TEXT)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1  // int MaxVal_New
	);
	MakeSimpleConsoleVariable_Int
	(
		HUDTranslucencyLevel, // int& Value_ToUse,
		"HUDALPHA", // ProjChar* pProjCh_ToUse,
		"(OPACITY OF HEAD-UP-DISPLAY)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		255  // int MaxVal_New
	);

	MakeSimpleConsoleVariable_FixP
	(
		FixP_Test, // int& Value_ToUse,
		"FIXPTEST", // ProjChar* pProjCh_ToUse,
		"(A TEST)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	MakeSimpleConsoleVariable_FixP
	(
		Daemon :: DaemonTimeScale, // int& Value_ToUse,
		"IO-TIME", // ProjChar* pProjCh_ToUse,
		"TIMESCALE FOR USER INTERFACE", // ProjChar* pProjCh_Description_ToUse
		655, // int MinVal_New,
		65536  // int MaxVal_New
	);

	MakeSimpleConsoleVariable_Int
	(
		KeyBinding :: bEcho,
		"ECHO-BIND",
		"(ENABLES ECHOING OF STRINGS BOUND TO KEYS)",
		0,
		1
	);

	MakeSimpleConsoleVariable_Int
	(
		BatchFileProcessing :: bEcho,
		"ECHO-BATCH",
		"(ENABLES ECHOING OF BATCH FILES)",
		0,
		1
	);
	#endif
}

/*static*/ void ConsoleCommand :: CreateAll(void)
{
	Make
	(
		"LISTCMD",
		"LIST ALL CONSOLE COMMANDS",
		ConsoleCommand :: ListAll
	);

	Make
	(
		"LISTEXP",
		"LIST ALL TEXT EXPANSIONS",
		TextExpansion :: ListAll
	);

	Make
	(
		"LISTVAR",
		"LIST ALL CONSOLE VARIABLES",
		ConsoleVariable :: ListAllVariables
	);

	// Need to add
	#if 0
		static void AttemptToBind
		(
			SCString* pSCString_Key, // description of key
			SCString* pSCString_ToBind // string to be bound
		);
		static void AttemptToUnbind
		(
			SCString* pSCString_Key // description of key
		);
	#endif


	Make
	(
		"LISTBIND",
		"LIST ALL KEY BINDINGS",
		KeyBinding::ListAllBindings
	);
	Make
	(
		"UNBIND-ALL",
		"GET RID OF ALL KEY BINDINGS",
		KeyBinding::UnbindAll
	);
	#if 0
	Make
	(
		"C-KILL",
		"CLEAR TEXT REPORT QUEUE",
		TextReportGadget :: ClearTheQueue
	);

	Make
	(
		"D-REFDUMP",
		"DIAGNOSTICS ON REFERENCE COUNTS",
		Testing :: DumpRefCounts
	);

	Make
	(
		"VIDMODE",
		"DUMP INFO ON VIDEO MODE",
		Testing :: DumpVideoMode
	);
	#endif
	#if 0
	Make
	(
		"VVTEST",
		"TEST COMMAND",
		Testing :: VVTest
	);
	Make
	(
		"VITEST",
		"TEST COMMAND",
		Testing :: VITest
	);
	Make
	(
		"IVTEST",
		"TEST COMMAND",
		Testing :: IVTest
	);
	Make
	(
		"IITEST",
		"TEST COMMAND",
		Testing :: IITest
	);
	#endif


}

// DAVEHOOK_Init: Starts the daemons, loads the message font, makes the gadgets, and makes the console's own variables and commands (the CreateAll functions).
void DAVEHOOK_Init(void)
{
	{
		DAEMON_Init();

//		AmmoDaemon :: Init();
	}

	IndexedFont_HUD :: Load(DATABASE_MESSAGE_FONT);
	
	GADGET_Init();

	#if UseGadgets
	ConsoleVariable :: CreateAll();
	ConsoleCommand :: CreateAll();
	#endif

}

// DAVEHOOK_UnInit: Lets go of the message font and unmakes the gadgets.
void DAVEHOOK_UnInit(void)
{
	IndexedFont :: UnloadFont(DATABASE_MESSAGE_FONT);

	GADGET_UnInit();
}

// DAVEHOOK_Maintain: Runs the daemons for the frame and handles the keys the window sent: the first frame after a screen mode change throws them away, and later ones are given out.
void DAVEHOOK_Maintain(void)
{
	{
//		AmmoDaemon :: Maintain();

		DAEMON_Maintain();
	}

	#if KeyBindingUses_KEY_ID
	{
		KeyBinding :: Maintain();
	}
	#endif

	// Hacked in input support:
	{
		#if 0
		if ( KeyboardInput[ KEY_J ] )
		{
			// Test jitter hack
			HUDGadget* pHUD = HUDGadget :: GetHUD();

			if ( pHUD )
			{
				pHUD -> Jitter(ONE_FIXED);
			}

		}
		#endif

		#if 0
		if ( KeyboardInput[ KEY_CR ] )
		{
			IOFOCUS_Toggle();

			#if 0
			// toggle typing/control mode
			textprint("\n\n\n\nTOGGLE TYPING MODE\n");
			#endif
		}
		#endif
	}

	if ( bFirstFrame )
	{
		RE_ENTRANT_QUEUE_WinMain_FlushMessagesWithoutProcessing();
		// this is a hack to ensure that none of the keypresses used
		// in the menu get through to the first frame of the game and 
		// for example, switch to typing mode (for CR presses)
		
		bFirstFrame = FALSE;
	}
	else
	{
		// Flush the WinProc messages:
		RE_ENTRANT_QUEUE_WinMain_FlushMessages();
	}
}

// DAVEHOOK_ScreenModeChange_Setup: Called just before the screen mode changes; it does nothing.
void DAVEHOOK_ScreenModeChange_Setup(void)
{
}

// DAVEHOOK_ScreenModeChange_Cleanup: Called after the screen mode changed: has the drawing and the gadgets set up again, throws the keys away on the next frame, and runs the files CONFIG.CFG and STARTUP.CFG of console lines.
void DAVEHOOK_ScreenModeChange_Cleanup(void)
{
	R2BASE_ScreenModeChange_Cleanup();
	GADGET_ScreenModeChange_Cleanup();

	bFirstFrame = TRUE;
		// to ensure a flush without processing of messages in first frame, so as to
		// avoid carriage returns/enter from menu selections triggering typing mode

	// Run program-generated batch file:
	#if !(PREDATOR_DEMO|MARINE_DEMO||ALIEN_DEMO||DEATHMATCH_DEMO)
	BatchFileProcessing :: Run("CONFIG.CFG");

	// Run user-generated batch file:
	BatchFileProcessing :: Run("STARTUP.CFG");
	#endif
}


/* Internal function definitions ***********************************/
void Testing :: VVTest(void)
{
	textprint("Testing :: VVTest()\n");
}
// Testing::VITest: Prints a line with its number to the debugging text.
void Testing :: VITest(int i)
{
	textprint("Testing :: VITest(%i)\n",i);
}
// Testing::IVTest: Prints a line to the debugging text and gives 180.
int Testing :: IVTest(void)
{
	textprint("Testing :: IVTest()\n");

	return 180;
}
// Testing::IITest: Prints a line with its number to the debugging text and gives twice the number.
int Testing :: IITest(int i)
{
	textprint("Testing :: IITest(%i)\n",i);

	return (i*2);
}


// Diagnostic hook for reference counting system:
void Testing :: DumpRefCounts(void)
{
	{
		RefHolder<SCString> pSCString_Feedback(new SCString("REFCOUNT INFO DISABLED AT COMPILE-TIME"));
		pSCString_Feedback -> SendToScreen();
	}
}

/*
void Testing :: DumpVideoMode(void)
{
	char msg[256];
	sprintf
	(
		msg,
		"VIDEO MODE:%iX%iX%i",
		ScreenDescriptorBlock . SDB_Width,
		ScreenDescriptorBlock . SDB_Height,
		VideoModeColourDepth
	);
	
	SCString* pSCString_Feedback = new SCString(msg);
	pSCString_Feedback -> SendToScreen();
	pSCString_Feedback -> R_Release();
}
*/
