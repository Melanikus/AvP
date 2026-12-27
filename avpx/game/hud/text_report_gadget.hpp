/*
	
	trepgadg.hpp

	TextReportGadget : a class for the text report area of the HUD
*/

#ifndef _trepgadg
#define _trepgadg 1

	#ifndef _gadget
	#include "gadget.h"
	#endif

	#if UseGadgets
		#ifndef list_template_hpp
		#include "list_tem.hpp"
		#endif

		#ifndef _scstring
		#include "scstring.hpp"
		#endif

		#ifndef _reflist_hpp
		#include "reflist.hpp"
		#endif

	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/
	#define TEXT_REPORT_MAX_W (300)

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	#if UseGadgets


	class TeletypeGadget; // fully declared in TELETYPE.HPP

	class TextReportDaemon_Scroll; // fully declared in MHUDGADG.HPP
	class TextReportDaemon_Disappear; // fully declared in MHUDGADG.HPP

	class CheesyDaemon_Flash; // fully declared in TREPGADG.CPP
	class CheesyDaemon_Lifetime; // fully declared in TREPGADG.CPP

	// The message area of the HUD, where messages and chat lines appear: lines are typed out one after another by teletype gadgets, scroll in from the top of the screen, and scroll away again a few seconds after the last line has been typed, unless the typing line is open.
	class TextReportGadget : public Gadget
	{
	public:
		// Draws the lines of the message area that are being shown, one under the other, each in its own teletype gadget.
		void Render
		(
			const struct r2pos& R2Pos,
			const struct r2rect& R2Rect_Clip,
			int FixP_Alpha
		);

		struct r2pos GetPos_Rel
		(
			const struct r2rect& R2Rect_Parent
		) const;

		// Gives the size of the message area: its largest width, and the height of the most lines it can show.
		r2size GetSize
		(
			const struct r2rect& R2Rect_Parent
		) const;

		// Makes the message area with its queue of waiting lines empty and its daemons for scrolling, for disappearing, and for the flash and life of a new line.
		TextReportGadget();
		// Deletes the lines that are being shown and the daemons.
		~TextReportGadget();

		// Adds a message: it is cut into lines that fit the area, each line is added in turn, and the area scrolls on to the screen.
		void AddTextReport
		(
			SCString* pSCString_ToAdd
		);

		// Throws away the lines that are waiting to be shown.
		void ClearQueue(void);
			// clears the queue of buffered messages; could be handy if you've
			// started a listing of 300 module names

		// Clears the queue of the message area of the HUD, if there is one.
		static void ClearTheQueue(void);
			// tries to find the (singleton) queue and clears it

		// Called when a line has finished typing out itself: the next waiting line, if there is one, is added as a new line; if not, the area is set to disappear after a few seconds.
		void TeletypeCompletionHook(void);
			// called by the teletyp object when it has finished displaying itself

		// Gives the scroll place of the area when it is all on the screen (0).
		int GetFullyOnScreenScrollCoord(void);			
		// Gives the scroll place of the area when only the lines being shown are on the screen.
		int GetPartiallyOnScreenScrollCoord(void);			
		// Gives the scroll place of the area when it is all off the screen.
		int GetOffScreenScrollCoord(void);
			// coordinates for scroll daemons for putting the text report either on the screen
			// or off it ( in integer rather than not fixed point)

		// Scrolls the area off the screen and clears the times kept for its lines; only the disappear daemon calls it.
		void Disappear(void);
			// to be called only by TextReportDaemon_Disappear

		// Scrolls the area fully on to the screen and stops it from disappearing; the HUD gadget does it while the typing line is open.
		void ForceOnScreen(void);
			// called by the marine HUD gadget if input focus set to typing
			// to stop the object scrolling away

		// Counts down the time each line has left, takes away the lines whose time has run out, and moves the area to the scroll place that fits what is left.
		void UpdateLineTimes();
	private:
		// Adds a line of a message: it is put on the queue when the last line is still being typed out, or at once when it is not, with a limit of 64 waiting lines.
		void AddTeletypeLine
		(
			SCString* pSCString_ToAdd
		);

		// Starts typing a line out at once, as a new teletype gadget at the end of the lines being shown.
		void DirectAddTeletypeLine
		(
			SCString* pSCString_ToAdd
		);

		// After a line is added: drops the oldest line when more than the most are shown, scrolls the area on to the screen, and stops it from disappearing.
		void PostprocessForAddingTeletypeLine(void);

		// need a daemon for handling scrolling, disposal of old messages, etc.

		// Gives the least the area may be moved down; 0 for now.
		int MinYDisplacement(void);
		// Gives the most the area may be moved down; 0 for now.
		int MaxYDisplacement(void);

		// Queue of messages waiting to appear:
		RefList<SCString> RefList_SCString_ToAppear;

		// Queue of messages that are being displayed:
		List<TeletypeGadget*> List_pTeletypeGadg_Displaying;

		//time left to display each teletype line thingy
		List<int> LineTimes;

		CheesyDaemon_Flash* p666_CheeseFlash;
		CheesyDaemon_Lifetime* p666_CheeseLifetime;

		TextReportDaemon_Scroll* p666_Scroll;
			// scrolling the text box, making it appear and disappear

		TextReportDaemon_Disappear* p666_Disappear;
			// countdown for making the text box disappear

	};
	#endif //UseGadgets

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
