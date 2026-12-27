/*
	
	t_ingadg.hpp

*/

#ifndef _t_ingadg_hpp
#define _t_ingadg_hpp 1

	#if ( defined( __WATCOMC__ ) || defined( _MSC_VER ) )
		#pragma once
	#endif

	#ifndef _gadget
	#include "gadget.h"
	#endif

	#if UseGadgets
		#ifndef _textin_hpp
		#include "text_input.hpp"
		#endif

		#ifndef _scstring
		#include "scstring.hpp"
		#endif
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	#if UseGadgets
	class AcyclicFixedSpeedHoming; // fully declared in COORDSTR.HPP

	// The console's typing line: a typing line that makes everything upper case and, at Enter, runs what was typed as a console command or variable (ProcessAnyCheatCodes). Up and Down walk the history and Tab goes through the names it can finish.
	class AVPTextInputState : public TextInputState
	{
	public:
		// Makes an empty typing line that makes everything typed upper case.
		AVPTextInputState() :
			TextInputState
			(
				TRUE, // bool bForceUpperCase,
				"" // const char* pProjCh_Init
			)
		{
		}

		// Replaces the line with the previous line of the history, if the history is switched on.
		void Key_Up(void);
		// Replaces the line with the next line of the history, if the history is switched on.
		void Key_Down(void);
		// Replaces the line with the next console name it can finish to, if completion is switched on.
		void Key_Tab(void);

	// Virtual function implementations:
	public:
		// Takes the line, empties it, keeps it in the history, and runs it as a console command or variable.
		void ProcessCarriageReturn(void);
	protected:
		// Called when a key cannot be taken; it only writes to the debugging text.
		void TextEntryError(void);
	};


	// The gadget that draws the console's typing line over the screen: a box that fades in, with the typed characters, the cursor, and up to 5 lines.
	class TextEntryGadget : public Gadget
	{
	private:
		AcyclicFixedSpeedHoming* p666_FadeIn;
			// Add an alpha channeled-box; with a fade-up
			// The daemon has a fixed point "relative" alpha value
		
		AVPTextInputState theState;

	public:
		// Draws the typing line: a translucent box under it that fades in, the characters, wrapped onto up to 5 lines to fit, and the cursor, a bar before the character it is on or a block when typing over.
		void Render
		(
			const struct r2pos& R2Pos,
			const struct r2rect& R2Rect_Clip,
			int FixP_Alpha
		);
		// Tells the gadget it is not being drawn, so that it fades out again.
		void DontRender(void);
			// inform it that it's not being rendered (so it can fade out)

		// Makes the gadget with its fade-in at 0 and no text.
		TextEntryGadget();

		// Deletes the gadget's fade-in.
		~TextEntryGadget();

		// Gives a new string with the line typed so far.
		SCString& GetCurrentState(void);
			// returns a ref to a copy of the "string under construction" in its current state
	
		// Gives a typed character to the typing line.
		void CharTyped
		(
			char Ch
				// note that this _is _ a char
		)
		{
			theState . CharTyped( Ch );
		}		
		// Gives the Backspace key to the typing line.
		void Key_Backspace(void)
		{
			theState . Key_Backspace();
		}
		// Gives the End key to the typing line.
		void Key_End(void)
		{
			theState . Key_End();
		}
		// Gives the Home key to the typing line.
		void Key_Home(void)
		{
			theState . Key_Home();
		}
		// Gives the Left key to the typing line.
		void Key_Left(void)
		{
			theState . Key_Left();
		}
		// Gives the Up key to the typing line.
		void Key_Up(void)
		{
			theState . Key_Up();
		}
		// Gives the Right key to the typing line.
		void Key_Right(void)
		{
			theState . Key_Right();
		}
		// Gives the Down key to the typing line.
		void Key_Down(void)
		{
			theState . Key_Down();
		}
		// Gives the Delete key to the typing line.
		void Key_Delete(void)
		{
			theState . Key_Delete();
		}
		// Gives the Tab key to the typing line.
		void Key_Tab(void)
		{
			theState . Key_Tab();
		}

		// Replaces the typing line with the text of a string.
		void SetString(SCString& SCString_ToUse)
		{
			theState . SetString(SCString_ToUse);
		}
	};
	#endif // UseGadgets

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
