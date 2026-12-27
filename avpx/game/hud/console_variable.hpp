// AvP port by Barry Duncan.
// Modified 2026-11-07 for the AvP port:
//   a variable can be refused in some games, such as TIMESCALE in a network game
/*
	
	consvar.hpp

	Console variables : i.e. values that can be adjusted at the console

*/

#ifndef _consvar_hpp
#define _consvar_hpp 1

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

	// Abstract base class of console variable
	// It's abstract because the Get/SetValue functions are pure virtual.
	// There's a "standard" derived class defined within CONSVAR.CPP
	// which has a direct link to a global int, and allows direct set/get
	// For other variables (which might require additional processing),
	// derive another class from the base and implement the Set/Get pairs

	// Use single words only as symbols; the command interpreter looks
	// for spaces

	// A named number of the game that can be shown and set at the console, within a smallest and largest value. It is abstract; the kinds below keep a plain whole number or a fixed-point one, and others can do more work when set.
	class ConsoleVariable : public ConsoleSymbol
	{
	public:
		// Factory method:
		static ConsoleVariable* MakeSimpleConsoleVariable_Int
		(
			int& Value_ToUse,
			ProjChar* pProjCh_Symbol_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			int MinVal_New,
			int MaxVal_New,
			bool Cheat = false
		);
		// Makes a console variable that is directly a fixed-point variable of the game, typed as a whole number or a decimal, with a name, a help line, and a smallest and largest value in fixed point.
		static ConsoleVariable* MakeSimpleConsoleVariable_FixP
		(
			int& Value_ToUse,
			ProjChar* pProjCh_Symbol_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			int MinVal_New, // fixed point value
			int MaxVal_New,	// fixed point value
			bool Cheat = false
		);

		// Lets go of the help line and takes the variable off the list.
		~ConsoleVariable();

		// Gives the variable's value.
		virtual int GetValue(void) const = 0;
		// Sets the variable to a whole number (kept inside its smallest and largest value).
		virtual void SetValue(int Val_New) = 0;
		// Sets the variable to a decimal number (kept inside its smallest and largest value; "not a number" leaves it as it was).
		virtual void SetValue(float Val_New) = 0;

		// Takes a typed line: the name alone shows the variable, and the name and a number sets it (a number with a point is a decimal); says whether the line was a variable. A cheat's name must match in capitals.
		static bool Process( ProjChar* pProjCh_In );
			// used for proccesing input text.  Could decide that the player
			// was requesting the value of a variable, or was setting a new
			// value etc; if so, acts accordingly.
			// return value = was any processing performed?

		// Shows every variable on the screen.
		static void ListAllVariables(void);

		// Defined in davehook.cpp: makes the console's own variables (EXPV, TEXT, TEXTXY, HUDALPHA, FIXPTEST, IO-TIME, ECHO-BIND and ECHO-BATCH); the game's own are made by CreateGameSpecificConsoleVariables and CreateMoreGameSpecificConsoleVariables, which game.cpp calls.
		static void CreateAll(void);
			// hook to create all the console variables
			// (to make it easy to add new ones)

		// A variable that some games mustn't change, such as TIMESCALE in a network game. refusedNow says whether it's refused at this
		// moment, and the words say why, on the screen, when someone tries. Its value stays as it was.
		void RefuseWhen(bool (*refusedNow)(void), ProjChar* pProjCh_Why);

	protected:
		// Makes the variable with its name, help line, smallest and largest value, and whether it is a cheat, and adds it to the list.
		ConsoleVariable
		(
			ProjChar* pProjCh_Symbol_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			int MinVal_New,
			int MaxVal_New,
			bool Cheat = false
		);

	private:
		// Shows the variable's name, value, range and help line on the screen.
		void Display(void);
			// used by the list display and to interrogate an individual variable

		// Sets a whole number typed at the console and says what it changed on the screen, unless the variable is refused now.
		void ProcessSetValue
		(
			int Val_New
		);
		// Sets a decimal typed at the console and says what it changed on the screen, unless the variable is refused now.
		void ProcessSetValue
		(
			float Val_New
		);
			// used by command processor; sets the value and outputs
			// a message

		// Shows the old and the new value on the screen after a variable was set.
		void OutputResultOfSetValue( int OldVal );

		// Says why, and gives back true, when RefuseWhen's test says no
		bool IsRefusedNow(void);

		// Gives a new string that says the variable's smallest and largest value.
		virtual SCString* MakeRangeString(void) = 0;
		// Gives a new string that says a value of the variable.
		virtual SCString* MakeValueString(int Val) = 0;


	// Data:
	protected:
		int MinVal;
		int MaxVal;

	private:		
		SCString* pSCString_Description;

		// The function that says whether the variable cannot be changed now, or 0.
		bool (*pRefusedNow)(void);
		ProjChar* pProjCh_RefusedWhy;

		static List <ConsoleVariable*> List_pConsoleVar;
	};	// suggested naming: "ConsoleVar"

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
