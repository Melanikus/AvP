// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   temporary text objects are let go automatically when the code using them ends, instead of by hand;
//   console commands are made by a small function that hands them back (it works the same as before)
// Modified 2026-11-07 for the AvP port:
//   a command's typed number is read with strtoll and kept to an int, so digits that go on too long can't go wrong
/*******************************************************************
 *
 *    DESCRIPTION: 	conscmnd.cpp
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 28/1/98
 *
 *******************************************************************/

/* Includes ********************************************************/
#include "3dc.h"
#include "console_command.hpp"
#include "console_value.h"

#include <stdlib.h>
#include "strutil.h"

	#define UseLocalAssert TRUE
	#include "ourasert.h"

/* Version settings ************************************************/

/* Constants *******************************************************/

/* Macros **********************************************************/

/* Imported function prototypes ************************************/

/* Imported data ***************************************************/

/* Exported globals ************************************************/
	/*static*/ List<ConsoleCommand*> ConsoleCommand :: List_pConsoleCommand;

/* Internal type definitions ***************************************/

	// A command that calls a function with no argument and nothing given back.
	class ConsoleCommand_VoidVoid : public ConsoleCommand
	{
	public:
		// ConsoleCommand_VoidVoid::ConsoleCommand_VoidVoid: Makes the command for the function f.
		ConsoleCommand_VoidVoid
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			void (*f) (void),
			bool Cheat = false
		);
		// ConsoleCommand_VoidVoid::Execute: Calls the function (defined further down).
		void Execute(ProjChar* pProjCh_In);

	private:
		// ConsoleCommand_VoidVoid::theFn: The function this command calls (defined further down).
		void (*theFn) (void);
	};
	// A command that calls a function with a number and nothing given back.
	class ConsoleCommand_VoidInt : public ConsoleCommand
	{
	public:
		// ConsoleCommand_VoidInt::ConsoleCommand_VoidInt: Makes the command for the function f.
		ConsoleCommand_VoidInt
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			void (*f) (int),
			bool Cheat = false
		);
		// ConsoleCommand_VoidInt::Execute: Calls the function with the number typed after the name (defined further down).
		void Execute(ProjChar* pProjCh_In);
	private:
		// ConsoleCommand_VoidInt::theFn: The function this command calls (defined further down).
		void (*theFn) (int);
	};
	// A command that calls a function with no argument and shows the number it gives back.
	class ConsoleCommand_IntVoid : public ConsoleCommand
	{
	public:
		// ConsoleCommand_IntVoid::ConsoleCommand_IntVoid: Makes the command for the function f.
		ConsoleCommand_IntVoid
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			int (*f) (void),
			bool Cheat = false
		);
		// ConsoleCommand_IntVoid::Execute: Calls the function and shows the number it gives (defined further down).
		void Execute(ProjChar* pProjCh_In);
	private:
		// ConsoleCommand_IntVoid::theFn: The function this command calls (defined further down).
		int (*theFn) (void);
	};
	// A command that calls a function with a number and shows the number it gives back.
	class ConsoleCommand_IntInt : public ConsoleCommand
	{
	public:
		// ConsoleCommand_IntInt::ConsoleCommand_IntInt: Makes the command for the function f.
		ConsoleCommand_IntInt
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			int (*f) (int),
			bool Cheat = false
		);
		// ConsoleCommand_IntInt::Execute: Calls the function with the number typed after the name and shows the number it gives (defined further down).
		void Execute(ProjChar* pProjCh_In);
	private:
		// ConsoleCommand_IntInt::theFn: The function this command calls (defined further down).
		int (*theFn) (int);
	};
	// A command that calls a function with the rest of the line as text and nothing given back.
	class ConsoleCommand_VoidCharP : public ConsoleCommand
	{
	public:
		// ConsoleCommand_VoidCharP::ConsoleCommand_VoidCharP: Makes the command for the function f.
		ConsoleCommand_VoidCharP
		(
			ProjChar* pProjCh_ToUse,
			ProjChar* pProjCh_Description_ToUse,
			void (*f) (char*),
			bool Cheat = false
		);
		// ConsoleCommand_VoidCharP::Execute: Calls the function with the text typed after the name (defined further down).
		void Execute(ProjChar* pProjCh_In);
	private:
		// ConsoleCommand_VoidCharP::theFn: The function this command calls (defined further down).
		void (*theFn) (char*);
	};


/* Internal function ProjChar* pProjCh_In*/

/* Internal globals ************************************************/

/* Exported function definitions ***********************************/
// class ConsoleCommand : public ConsoleSymbol
// public:

// Various factory methods:
/*static*/ ConsoleCommand* ConsoleCommand :: Make
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	void (&f) (void),
	bool Cheat
)
{
	return new ConsoleCommand_VoidVoid
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		f,
		Cheat
	);
}
/*static*/ ConsoleCommand* ConsoleCommand :: Make
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	void (&f) (int),
	bool Cheat
)
{
	return new ConsoleCommand_VoidInt
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		f,
		Cheat
	);
}
/*static*/ ConsoleCommand* ConsoleCommand :: Make
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	int (&f) (void),
	bool Cheat

)
{
	return new ConsoleCommand_IntVoid
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		f,
		Cheat
	);
}

/*static*/ ConsoleCommand* ConsoleCommand :: Make
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	int (&f) (int),
	bool Cheat
)
{
	return new ConsoleCommand_IntInt
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		f,
		Cheat
	);
}
/*static*/ ConsoleCommand* ConsoleCommand :: Make
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	void (&f) (char*),
	bool Cheat
)
{
	return new ConsoleCommand_VoidCharP
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		f,
		Cheat
	);
}

/*static*/ bool ConsoleCommand :: Process( ProjChar* pProjCh_In )
{
	// used for proccesing input text.
	// return value = was any processing performed?

	GLOBALASSERT( pProjCh_In );

	bool bProcessed = false;

	// Parse into words; find the first word.  Iterate through the commands
	// looking for a match:

	{
		ProjChar *commandPtr = pProjCh_In;
		ProjChar *argumentPtr = pProjCh_In;

		while(*argumentPtr!=0 && *argumentPtr!=' ')
		{
			argumentPtr++;	
		}

		// if we found a space at the end of the first word
		// change it to a terminator, and point to the text after it
		if (*argumentPtr) *argumentPtr++=0;	
		
		// otherwise we'll be pointing to a terminator anyway
		

		if ( *commandPtr )
		{
			// Iterate through the console commands; looking for a match
			{
				for
				(
					LIF<ConsoleCommand*> oi(&List_pConsoleCommand);
					!oi . done();
					oi . next()
				)
				{
					GLOBALASSERT(oi());
					GLOBALASSERT(oi()-> pSCString_Symbol );

					
					if
					(
						oi()->ThisIsACheat ? 

						STRUTIL_SC_Strequal //case sensitive comparisons for cheats
						(
							oi() -> pSCString_Symbol -> pProjCh(),
							commandPtr
						)
						:
						STRUTIL_SC_Strequal_Insensitive //case insensitive otherwise
						(
							oi() -> pSCString_Symbol -> pProjCh(),
							commandPtr
						)
					)
					{
						// Got match
						bProcessed = TRUE;

						// Execute the function:
						{
							oi() -> Execute(argumentPtr);
						}
					}
				}
			}
			if (*argumentPtr) *(--argumentPtr)=' ';
		}


	}

	return bProcessed;
}


/*static*/ void ConsoleCommand :: ListAll(void)
{
	RefHolder<SCString> pSCString_Temp(new SCString("LIST OF ALL CONSOLE COMMANDS:"));
		// LOCALISEME()

	pSCString_Temp -> SendToScreen();


	for
	(
		LIF<ConsoleCommand*> oi(&List_pConsoleCommand);
		!oi.done();
		oi.next()
	)
	{
		oi() -> Display();
	}	
}

/*virtual*/ ConsoleCommand :: ~ConsoleCommand()
{
	pSCString_Description -> R_Release();

	List_pConsoleCommand . delete_entry(this);

}

// ConsoleCommand::Display: Shows the command's name and its help line on the screen.
void ConsoleCommand :: Display(void) const
{
	SCString* pSCString_Temp1 = new SCString("\"");
	SCString* pSCString_Temp2 = new SCString("\" ");

	RefHolder<SCString> pSCString_Feedback(new SCString
	(
		pSCString_Temp1,
		pSCString_Symbol,
		pSCString_Temp2,
		pSCString_Description
	));

	pSCString_Temp2 -> R_Release();
	pSCString_Temp1 -> R_Release();

	pSCString_Feedback -> SendToScreen();

}


// protected:
ConsoleCommand :: ConsoleCommand
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	bool Cheat
) : ConsoleSymbol(pProjCh_ToUse),
	pSCString_Description( new SCString(pProjCh_Description_ToUse) )
{
	ThisIsACheat = Cheat;
	List_pConsoleCommand . add_entry(this);
}

// ConsoleCommand::EchoResult: Shows a number a command gave back on the screen.
void ConsoleCommand :: EchoResult(int Result)
{
	RefHolder<SCString> pSCString_Feedback(new SCString(Result));
	pSCString_Feedback -> SendToScreen();
}

// ConsoleCommand::GetArg: Reads the number typed after the name; one that is too long to hold is kept at the largest or smallest the game can hold.
int ConsoleCommand :: GetArg(ProjChar* pProjCh_Arg)
{
	GLOBALASSERT( pProjCh_Arg );

	// strtoll stops at the largest or smallest number it can hold, where atoi's answer for digits that go on too long isn't defined
	return ConsoleValue_ToInt(strtoll(pProjCh_Arg, NULL, 10));
}


/* Internal function definitions ***********************************/
// class ConsoleCommand_VoidVoid : public ConsoleCommand
// public:
ConsoleCommand_VoidVoid :: ConsoleCommand_VoidVoid
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	void (*f) (void),
	bool Cheat

) : ConsoleCommand
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		Cheat
	),
	theFn(f)
{
}
// ConsoleCommand_VoidVoid::Execute: Calls the function.
void ConsoleCommand_VoidVoid :: Execute(ProjChar* pProjCh_In)
{
	GLOBALASSERT(theFn);
	GLOBALASSERT(pProjCh_In);
	(*theFn)();
}
// class ConsoleCommand_VoidInt : public ConsoleCommand
// public:
ConsoleCommand_VoidInt :: ConsoleCommand_VoidInt
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	void (*f) (int),
	bool Cheat

) : ConsoleCommand
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		Cheat
	),
	theFn(f)
{
}
// ConsoleCommand_VoidInt::Execute: Calls the function with the number typed after the name.
void ConsoleCommand_VoidInt :: Execute(ProjChar* pProjCh_In)
{
	GLOBALASSERT(theFn);
	GLOBALASSERT(pProjCh_In);
	(*theFn)
	(
		GetArg(pProjCh_In)
	);
}
// class ConsoleCommand_IntVoid : public ConsoleCommand
// public:
ConsoleCommand_IntVoid :: ConsoleCommand_IntVoid
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	int (*f) (void),
	bool Cheat

) : ConsoleCommand
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		Cheat
	),
	theFn(f)
{
}
// ConsoleCommand_IntVoid::Execute: Calls the function and shows the number it gives.
void ConsoleCommand_IntVoid :: Execute(ProjChar* pProjCh_In)
{
	GLOBALASSERT(theFn);
	GLOBALASSERT(pProjCh_In);
	EchoResult
	(
		(*theFn)()
	);
}
// class ConsoleCommand_IntInt : public ConsoleCommand
// public:
ConsoleCommand_IntInt :: ConsoleCommand_IntInt
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	int (*f) (int),
	bool Cheat
) : ConsoleCommand
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		Cheat
	),
	theFn(f)
{
}
// ConsoleCommand_IntInt::Execute: Calls the function with the number typed after the name and shows the number it gives.
void ConsoleCommand_IntInt :: Execute(ProjChar* pProjCh_In)
{
	GLOBALASSERT(theFn);
	GLOBALASSERT(pProjCh_In);

	EchoResult
	(
		(*theFn)
		(
			GetArg(pProjCh_In)
		)
	);
}


// ConsoleCommand_VoidCharP::ConsoleCommand_VoidCharP: Makes the command for the function f.
ConsoleCommand_VoidCharP :: ConsoleCommand_VoidCharP
(
	ProjChar* pProjCh_ToUse,
	ProjChar* pProjCh_Description_ToUse,
	void (*f) (char*),
	bool Cheat

) : ConsoleCommand
	(
		pProjCh_ToUse,
		pProjCh_Description_ToUse,
		Cheat
	),
	theFn(f)
{
}
// ConsoleCommand_VoidCharP::Execute: Calls the function with the text typed after the name.
void ConsoleCommand_VoidCharP :: Execute(ProjChar* pProjCh_In)
{
	GLOBALASSERT(theFn);
	GLOBALASSERT(pProjCh_In);
	(*theFn)
	(
		pProjCh_In
	);
}
