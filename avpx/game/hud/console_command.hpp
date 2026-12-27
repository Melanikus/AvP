// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   console commands are made by a small function that hands them back (it works the same as before)
/*
	
	conscmnd.hpp

*/

#ifndef _conscmnd
#define _conscmnd 1

	#if ( defined( __WATCOMC__ ) || defined( _MSC_VER ) )
		#pragma once
	#endif

	#ifndef _conssym_hpp
	#include "console_symbol.hpp"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	class ConsoleCommand : public ConsoleSymbol
	{
	public:
		// Defined in davehook.cpp: makes the console's own commands (LISTCMD, LISTEXP, LISTVAR, LISTBIND, UNBIND-ALL, C-KILL and D-REFDUMP); the game's own are made by CreateGameSpecificConsoleCommands, which game.cpp calls.
		static void CreateAll(void);

		// Various factory methods:
		static ConsoleCommand* Make
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			void (&f) (void),
			bool Cheat = false
		);
		// Makes a console command with a name, a help line and a function; it is a cheat when Cheat is true. This one takes a function with no argument.
		static ConsoleCommand* Make
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			void (&f) (int),
			bool Cheat = false
		);
		// Makes a console command with a name, a help line and a function that takes a number.
		static ConsoleCommand* Make
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			int (&f) (void),
			bool Cheat = false
		);
		// Makes a console command with a name, a help line and a function that takes no argument and gives a number, which is shown on the screen.
		static ConsoleCommand* Make
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			int (&f) (int),
			bool Cheat = false
		);
		// Makes a console command with a name, a help line and a function that takes a number and gives one, which is shown on the screen.
		static ConsoleCommand* Make
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			void (&f) (char*),
			bool Cheat = false
		);

		// Takes a typed line: its first word is looked up among the commands (a cheat's name must match in capitals, any other any case), and the command is run with the rest of the line; says whether one was found.
		static bool Process( ProjChar* pProjCh_In );
			// used for proccesing input text.
			// return value = was any processing performed?

		// Shows every command and its help line on the screen.
		static void ListAll(void);

		// Runs the command with the rest of the line typed after its name; each kind gives its own.
		virtual void Execute( ProjChar* pProjCh_In ) = 0;

		// Lets go of the help line.
		virtual ~ConsoleCommand();

		// Shows the command's name and its help line on the screen.
		void Display(void) const;


	protected:
		// Makes the command with its name and help line, and says whether it is a cheat.
		ConsoleCommand
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			bool Cheat = false
		);

		// Shows a number a command gave back on the screen.
		void EchoResult(int Result);
		// Reads the number typed after the name; one that is too long to hold is kept at the largest or smallest the game can hold.
		int GetArg(ProjChar* pProjCh_Arg);

	private:		
		SCString* pSCString_Description;

		static List <ConsoleCommand*> List_pConsoleCommand;

	};
	

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
