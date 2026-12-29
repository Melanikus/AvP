/*
	
	hudgadg.hpp

*/

#ifndef _hudgadg
#define _hudgadg 1

	#ifndef _gadget
	#include "gadget.h"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	#if UseGadgets

		#ifndef GAMEDEF_INCLUDED

			#ifndef MODULE_INCLUDED
			#include "module.h"
			#endif
				// irritatingly, GAMEDEF.H assumes MODULE.H has already been included...

		#include "gamedef.h"
		#endif

		#ifndef _scstring
			#ifdef __cplusplus
				extern "C++" {
					// JH 140298 - C++ header can only be included in C++ source and must have C++ linkage
					#include "scstring.hpp"
				}
			#endif
		#endif

		#ifndef _status_panel_h
		#include "status_panel.h"
		#endif

	class TextReportGadget; // fully declared in TREPGADG.HPP

	// HUD Gadget is an abstract base class for 3 types of HUD; one for each species
	// It's abstract because the Render() method remains pure virtual
	class HUDGadget : public Gadget
	{
	public:
		// Gives the one HUD gadget there is, or 0 when there is none.
		static HUDGadget* GetHUD(void);

		// Factory method:
		static HUDGadget* MakeHUD
		(
			I_PLAYER_TYPE IPlayerType_ToMake
		);

		// Adds a message to the message area.
		virtual void AddTextReport
		(
			SCString* pSCString_ToAdd
				// ultimately turn into an MCString
		) = 0;

		// Throws away the messages waiting to be shown.
		virtual void ClearTheTextReportQueue(void) = 0;

		
		#if EnableStatusPanels
		// Asks for a status panel to be shown (only when status panels are switched on).
		virtual void RequestStatusPanel
		(
			enum StatusPanelIndex I_StatusPanel
		) = 0;
		// Says no status panel is asked for, so that it goes away (only when status panels are switched on).
		virtual void NoRequestedPanel(void) = 0;
		#endif

		// Takes a character typed at the console.
		virtual void CharTyped
		(
			char Ch
				// note that this _is _ a char
		) = 0;

		// Takes the Backspace key at the console.
		virtual void Key_Backspace(void) = 0;
		// Takes the End key at the console.
		virtual void Key_End(void) = 0;
		// Takes the Home key at the console.
		virtual void Key_Home(void) = 0;
		// Takes the Left key at the console.
		virtual void Key_Left(void) = 0;
		// Takes the Up key at the console.
		virtual void Key_Up(void) = 0;
		// Takes the Right key at the console.
		virtual void Key_Right(void) = 0;
		// Takes the Down key at the console.
		virtual void Key_Down(void) = 0;
		// Takes the Delete key at the console.
		virtual void Key_Delete(void) = 0;
		// Takes the Tab key at the console.
		virtual void Key_Tab(void) = 0;

		// Shakes the HUD by an amount in fixed point.
		virtual void Jitter(int FixP_Magnitude) = 0;


		// Destructor:
		virtual ~HUDGadget();

	protected:
		// Constructor is protected since an abstract class
		HUDGadget
		(
			#if debug
			char* DebugName
			#endif
		);

	private:
		static HUDGadget* pSingleton;
	};

	// Inline methods:
		inline /*static*/ HUDGadget* HUDGadget::GetHUD(void)
		{
			return pSingleton;
		}
	#endif // UseGadgets

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
