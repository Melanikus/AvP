/*
	
	teletype.hpp

	Created 17/11/97 by David Malcolm

*/

#ifndef _teletype
#define _teletype 1

	#ifndef _gadget
	#include "gadget.h"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/
	#define I_Font_TeletypeLettering	(DATABASE_MESSAGE_FONT)

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	#if UseGadgets

		#ifndef _scstring
		#include "scstring.hpp"
		#endif

// moved wrapper here since scstring.hpp is a C++ header and templates can't have C linkage

	class TeletypeDaemon; // fully declared in TELETYPE.CPP
	class TextReportGadget; // fully declared in TREPGADG.HPP

	// One line of a message in the message area, which is typed out letter by letter (by its daemon) with a cursor running ahead of the text.
	class TeletypeGadget : public Gadget
	{
	public:
		// Draws the part of the line typed so far, and a cursor after it while it is still being typed.
		void Render
		(
			const struct r2pos& R2Pos,
			const struct r2rect& R2Rect_Clip,
			int FixP_Alpha
		);
		// Makes the line for a string, holding a reference to the string, and starts typing it out.
		TeletypeGadget
		(
			TextReportGadget* pTextReportGadg,
				// parent
			SCString* pSCString
		);
		// Lets go of the string.
		~TeletypeGadget();

		// Says whether the line has been typed out all the way, so that the next line knows when to begin.
		bool HasFinishedPrinting(void);
			// so that the next line knows when to begin

		// Gives the line's string without counting a new reference to it.
		SCString* GetStringWithoutReference(void);
			// Doesn't bother adding to reference count:

		// Tells the message area that this line has finished typing, so that it can start the next waiting line.
		void InformParentOfTeletypeCompletion(void);

		// Draws the cursor of the line even when it has finished typing, so that the last message keeps a flashing cursor.
		void DirectRenderCursor
		(
			const struct r2pos& R2Pos,
			const struct r2rect& R2Rect_Clip,
			int FixP_Alpha
		);
			// called by parent so that it can render its cursor even if 
			// it's finished printing - so that the last message can have
			// a flashing cursor

	private:
		TextReportGadget* pTextReportGadg_Val;
			// so that when the daemon finishes it can inform the parent; the
			// parent can then start displaying any further lines in the queue...

		SCString* pSCString_Val;

		TeletypeDaemon* p666;

	};
	
		// Gives the line's string without counting a new reference to it.
		inline SCString* TeletypeGadget::GetStringWithoutReference(void)
		{
			// Doesn't bother adding to reference count:
			return pSCString_Val;
		}

	#endif // UseGadgets

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
