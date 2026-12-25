/*
	
	ahudgadg.hpp

	Alien HUD gadget; a concrete derived class of abstract class "HUDGadget"

*/

#ifndef _ahudgadg
#define _ahudgadg

	#ifndef _hudgadg
	#include "hud_gadget.hpp"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	#if UseGadgets
	class TextEntryGadget; // fully declared in TEXTIN.HPP

	// The HUD gadget of every species: it holds the message area and the typing line, draws them, and passes messages and keys on to them. (The alien's name is a leftover: the same one is made for the marine and the predator.)
	class AlienHUDGadget : public HUDGadget
	{
	public:
		// Draws the message area and, while the console is down, the typing line; when it is not down the typing line is told it is not being drawn, so that it fades out.
		void Render
		(
			const struct r2pos& R2Pos,
			const struct r2rect& R2Rect_Clip,
			int FixP_Alpha
		);

		// Makes the HUD gadget with its message area and its typing line.
		AlienHUDGadget();
		// Deletes the message area and the typing line.
		~AlienHUDGadget();

		// Adds a message to the message area.
		void AddTextReport
		(
			SCString* pSCString_ToAdd
				// ultimately turn into an MCString
		);
		// Throws away the messages waiting in the message area.
		void ClearTheTextReportQueue(void);

		#if EnableStatusPanels
		// Does nothing: status panels are not used.
		void RequestStatusPanel
		(
			enum StatusPanelIndex I_StatusPanel
		);

		// Does nothing: status panels are not used.
		void NoRequestedPanel(void);
		#endif

		// Gives a typed character to the typing line.
		void CharTyped
		(
			char Ch
				// note that this _is _ a char
		);
		// Gives the Backspace key to the typing line.
		void Key_Backspace(void);
		// Gives the End key to the typing line.
		void Key_End(void);
		// Gives the Home key to the typing line.
		void Key_Home(void);
		// Gives the Left key to the typing line.
		void Key_Left(void);
		// Gives the Up key to the typing line.
		void Key_Up(void);
		// Gives the Right key to the typing line.
		void Key_Right(void);
		// Gives the Down key to the typing line.
		void Key_Down(void);
		// Gives the Delete key to the typing line.
		void Key_Delete(void);
		// Gives the Tab key to the typing line.
		void Key_Tab(void);

		// Replaces the typing line with this text.
		void SetString(const char* text);

		// Does nothing.
		void Jitter(int FixP_Magnitude);

		TextReportGadget* pTextReportGadg;
	private:
			// not allowed to be NULL

		TextEntryGadget* pTextEntryGadg;
			// not allowed to be NULL
	};
	#endif // UseGadgets

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/
void BringDownConsoleWithSayTypedIn();
// Opens the typing line, if it is not open, with the word SAY_SPECIES already typed in, so that the player can speak to their own species.
void BringDownConsoleWithSaySpeciesTypedIn();


/* End of the header ****************************************************/

#endif
