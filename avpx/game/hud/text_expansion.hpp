// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   text expansions are made by a small function that hands them back (it works the same as before)
/*
	
	textexp.hpp

	Text Expansions for typing

*/

#ifndef _textexp
#define _textexp 1

	#ifndef _scstring
	#include "scstring.hpp"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	// When typing, whenever space is pressed, the program searches
	// the last word typed to see if it matches one of the expansions
	// If it does, then the word is replaced by the expanded version
	// E.g. "SG" could be defined to expand to "SENTRYGUN"

	class TextInputState; // fully declared in TEXTIN.HPP

	// A short word that expands to a longer text when the player types it and a space: "SG" could expand to "SENTRYGUN". All the expansions are in one list.
	class TextExpansion
	{
	public:
		// Lets go of the expansion's words and takes it out of the list.
		~TextExpansion();

		// Shows the expansion on the screen, as the short word and what it expands to.
		void Display(void);
			// sends info on this expansion to the screen

		// Makes an expansion from the two words typed (the short word and its expansion) and says so on the screen; with other than two words it says it expected two.
		static void AddExpansion
		(
			ProjChar* pProjCh_ToParse
		);
		// Removes the expansion of the word typed, if there is one, and says so on the screen.
		static void TryToRemoveExpansion
		(
			ProjChar* pProjCh_ToParse
		);

		// Looks at the last word typed in a typing line, and swaps it for its expansion if it has one.
		static void TestForExpansions
		(
			TextInputState* pTextInputState_In
		);
			// Called by the typing code whenever a word is completed
			// This function is a friend to the class TextInputState

		// Shows every expansion on the screen.
		static void ListAll(void);

		static int bVerbose;
			// public global so it can be accessed via a console variable

	private:
		// Makes the expansion for a short word and its text, and adds it to the list.
		TextExpansion
		(
			SCString* pSCString_Short,
			SCString* pSCString_Expansion
		);

		// creates an expansion; it adds itself to List_pTextExp, and TryToRemoveExpansion deletes it
		static TextExpansion* Make
		(
			SCString* pSCString_Short,
			SCString* pSCString_Expansion
		)
		{
			return new TextExpansion(pSCString_Short, pSCString_Expansion);
		}

		// Removes the expansion of the word typed, if there is one, and says so on the screen.
		static void TryToRemoveExpansion
		(
			SCString* pSCString_Word
		);
			// assumed the word is already parsed/doesn't contain whitespace

		SCString* pSCString_Short_Val;
		SCString* pSCString_Expansion_Val;

		SCString* pSCString_Description_Val;
			// a string of the form: "<shortform>" -> "<longform>"

		static List<TextExpansion*> List_pTextExp;

	};  // suggested naming: TextExp

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/





/* End of the header ****************************************************/

#endif
