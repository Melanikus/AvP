// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   temporary text objects are let go automatically when the code using them ends, instead of by hand
/*******************************************************************
 *
 *    DESCRIPTION: 	ahudgadg.cpp
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 14/11/97
 *
 *******************************************************************/

/* Includes ********************************************************/
#include "3dc.h"
#include "alien_hud_gadget.hpp"

	#if UseGadgets
		#include "text_report_gadget.hpp"
		#include "text_in_gadget.hpp"
		#include "iofocus.h"
	#endif

	#define UseLocalAssert TRUE
	#include "ourasert.h"

	#include "prototyp.h"
	// Defined in vdb.cpp: the size of the screen (SDB_Width and SDB_Height) and where the view sits on it.
	extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

/* Version settings ************************************************/

/* Constants *******************************************************/

/* Macros **********************************************************/

/* Imported function prototypes ************************************/

/* Imported data ***************************************************/



/* Exported globals ************************************************/

/* Internal type definitions ***************************************/

/* Internal function prototypes ************************************/

/* Internal globals ************************************************/

/* Exported function definitions ***********************************/
#if UseGadgets
// class AlienHUDGadget : public HUDGadget
// public:
void AlienHUDGadget :: Render
(
	const struct r2pos& R2Pos,
	const struct r2rect& R2Rect_Clip,
	int FixP_Alpha
)
{
	#if 0
	textprint
	(
		"AlienHUDGadget :: Render at (%i,%i) clipped (%i,%i,%i,%i) alpha=%i\n",
		R2Pos . x,
		R2Pos . y,
		R2Rect_Clip . x0,
		R2Rect_Clip . y0,
		R2Rect_Clip . x1,
		R2Rect_Clip . y1,
		FixP_Alpha
	);
	#endif

	pTextReportGadg->UpdateLineTimes();

	struct r2pos R2Pos_TextReport = pTextReportGadg->GetPos_Rel( R2Rect_Clip );

//	char buf[100];
//	sprintf(buf, "x: %d y: %d clip %d %d %d %d\n", R2Pos_TextReport.x, R2Pos_TextReport.y, R2Rect_Clip . x0, R2Rect_Clip . y0, R2Rect_Clip . x1, R2Rect_Clip . y1);
//	OutputDebugString(buf);

//	if (R2Pos_TextReport.y == 0)
	{
		R2Pos_TextReport.y += ScreenDescriptorBlock.SDB_SafeZoneHeightOffset * 2;
	}

	GLOBALASSERT( pTextReportGadg );
	{
		pTextReportGadg -> Render
		(
			R2Pos_TextReport,
			R2Rect_Clip,
			FixP_Alpha
		);
	}

	// Render the text entry line iff input focus is set to text entry:
	GLOBALASSERT( pTextEntryGadg );
	if
	(
		IOFOCUS_AcceptTyping()
	)
	{
		// Force the text report gadget onto the screen
	   	pTextReportGadg	-> ForceOnScreen();

		// Render the text entry gadget:
		pTextEntryGadg -> Render
		(
			r2pos
			(
				R2Pos_TextReport . x,
				R2Pos_TextReport . y +  pTextReportGadg -> GetSize
				(
					R2Rect_Clip
				) . h
			),
			R2Rect_Clip,
			FixP_Alpha
		);
	}
	else
	{
		// Tell the text entry gadget it's not being rendered
		// (so it can fade out internally; however nothing will appear on-screen)
		pTextEntryGadg -> DontRender();
	}

}

// AlienHUDGadget::AlienHUDGadget: Makes the HUD gadget with its message area and its typing line.
AlienHUDGadget :: AlienHUDGadget
(
) : HUDGadget
	(
		#if debug
		"AlienHUDGadget"
		#endif
	)
{
	pTextReportGadg = new TextReportGadget();

	pTextEntryGadg = new TextEntryGadget();

}


// AlienHUDGadget::~AlienHUDGadget: Deletes the message area and the typing line.
AlienHUDGadget :: ~AlienHUDGadget()
{
	delete pTextEntryGadg;
	delete pTextReportGadg;
}

// AlienHUDGadget::AddTextReport: Adds a message to the message area.
void AlienHUDGadget :: AddTextReport
(
	SCString* pSCString_ToAdd
		// ultimately turn into an MCString
)
{
	/* PRECONDITION */
	{
		GLOBALASSERT( pSCString_ToAdd );

		GLOBALASSERT( pTextReportGadg );
	}

	/* CODE */
	{
		pTextReportGadg -> AddTextReport
		(
			pSCString_ToAdd
		);
	}
}
// AlienHUDGadget::ClearTheTextReportQueue: Throws away the messages waiting in the message area.
void AlienHUDGadget :: ClearTheTextReportQueue(void)
{
	/* PRECONDITION */
	{
		GLOBALASSERT( pTextReportGadg );
	}

	/* CODE */
	{
		pTextReportGadg -> ClearQueue();
	}
}

#if EnableStatusPanels
// AlienHUDGadget::RequestStatusPanel: Does nothing: status panels are not used.
void AlienHUDGadget :: RequestStatusPanel
(
	enum StatusPanelIndex I_StatusPanel
)
{
	/* PRECONDITION */
	{
		GLOBALASSERT( I_StatusPanel < NUM_STATUS_PANELS );
	}

	/* CODE */
	{
		// empty for the moment
	}
}

// AlienHUDGadget::NoRequestedPanel: Does nothing: status panels are not used.
void AlienHUDGadget :: NoRequestedPanel(void)
{
	// empty for the moment
}
#endif // EnableStatusPanels

// AlienHUDGadget::CharTyped: Gives a typed character to the typing line.
void AlienHUDGadget :: CharTyped
(
	char Ch
		// note that this _is _ a char
)
{
	GLOBALASSERT( pTextEntryGadg );

	pTextEntryGadg -> CharTyped
	(
		Ch
	);
}

// AlienHUDGadget::Key_Backspace: Gives the Backspace key to the typing line.
void AlienHUDGadget :: Key_Backspace(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_Backspace();
}
// AlienHUDGadget::Key_End: Gives the End key to the typing line.
void AlienHUDGadget :: Key_End(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_End();
}
// AlienHUDGadget::Key_Home: Gives the Home key to the typing line.
void AlienHUDGadget :: Key_Home(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_Home();
}
// AlienHUDGadget::Key_Left: Gives the Left key to the typing line.
void AlienHUDGadget :: Key_Left(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_Left();
}
// AlienHUDGadget::Key_Up: Gives the Up key to the typing line.
void AlienHUDGadget :: Key_Up(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_Up();
}
// AlienHUDGadget::Key_Right: Gives the Right key to the typing line.
void AlienHUDGadget :: Key_Right(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_Right();
}
// AlienHUDGadget::Key_Down: Gives the Down key to the typing line.
void AlienHUDGadget :: Key_Down(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_Down();
}
// AlienHUDGadget::Key_Delete: Gives the Delete key to the typing line.
void AlienHUDGadget :: Key_Delete(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_Delete();
}
// AlienHUDGadget::Key_Tab: Gives the Tab key to the typing line.
void AlienHUDGadget :: Key_Tab(void)
{
	GLOBALASSERT( pTextEntryGadg );
	pTextEntryGadg -> Key_Tab();
}

// AlienHUDGadget::Jitter: Does nothing.
void AlienHUDGadget :: Jitter(int FixP_Magnitude)
{
	// empty for now
}

// AlienHUDGadget::SetString: Replaces the typing line with this text.
void AlienHUDGadget :: SetString(const char* text)
{
	RefHolder<SCString> string(new SCString(text));
	pTextEntryGadg -> SetString(*string);
}

// BringDownConsoleWithSayTypedIn: Opens the typing line, if it is not open, with the word SAY already typed in, so that the player can speak to everyone.
void BringDownConsoleWithSayTypedIn()
{
	//bring down console if it isn't already down
	if(!IOFOCUS_AcceptTyping()) IOFOCUS_Toggle();
		
	//put "SAY " in the console
	((AlienHUDGadget*)HUDGadget :: GetHUD())->SetString("SAY ");
}

// BringDownConsoleWithSaySpeciesTypedIn: Opens the typing line, if it is not open, with the word SAY_SPECIES already typed in, so that the player can speak to their own species.
void BringDownConsoleWithSaySpeciesTypedIn()
{
	//bring down console if it isn't already down
	if(!IOFOCUS_AcceptTyping()) IOFOCUS_Toggle();
		
	//put "SAY_SPECIES " in the console
	((AlienHUDGadget*)HUDGadget :: GetHUD())->SetString("SAY_SPECIES ");
}

// private:
#endif // UseGadgets

/* Internal function definitions ***********************************/
