// AvP port by Barry Duncan.
// Modified 2026-11-06 for the AvP port:
//   the queue of lines waiting to go on the screen has a limit, because anyone can send chat as fast as they like
//   it counts the lines that went straight on and those that waited, for a Hudson run's log
// Modified 2026-11-03 for the AvP port:
//   removed two switched-off blocks of placeholder code that could never run
/*******************************************************************
 *
 *    DESCRIPTION: 	trepgadg.cpp - text report gadget
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 14/11/97
 *
 *******************************************************************/

/* Includes ********************************************************/
#include "3dc.h"
#include "text_report_gadget.hpp"
#include "teletype.hpp"
#include "coord_strategies.hpp"
#include "trig666.hpp"
#include "io.h"
#include "index_font.hpp"
#include "wrap_string.hpp"
#include "inline.h"
#include "iofocus.h"
#include "consolelog.hpp"

// In pldnet.cpp
extern void Net_NoteRefused(const char *why);

// The most lines that may wait to be shown. Chat lines can arrive faster than they can be shown, so the line that would be the 65th is refused.
static const int kMostLinesWaitingForTheScreen = 64;

// How many lines went straight on the screen, and how many had to wait. A Hudson test run writes these in its log.
int TextReport_LinesStraightOn = 0;
// How many lines had to wait before they could be shown; a Hudson test run writes it in its log.
int TextReport_LinesWaited = 0;


	#include "root_gadget.hpp"
	#include "hud_gadget.hpp"
		// for ClearTheQueue()

	#define UseLocalAssert TRUE
	#include "ourasert.h"

/* Version settings ************************************************/

/* Constants *******************************************************/
	#define MAX_MESSAGES_TO_DISPLAY		(20)
	#define PARTIAL_MESSAGES_TO_DISPLAY	(5)

	#define FIXP_SECONDS_UNTIL_TEXT_REPORTS_DISAPPEAR (ONE_FIXED * 5)
	#define FIXP_CHEESY_FLASH_RATE		(ONE_FIXED * 6)
	#define INT_CHEESY_FLASH_DURATION	(1)

/* Macros **********************************************************/

/* Imported function prototypes ************************************/

/* Imported data ***************************************************/

// How many lines are being shown now, for the scroll place.
static int NumberOfLinesToDisplay=0;

/* Exported globals ************************************************/

/* Internal type definitions ***************************************/
	#if UseGadgets
	// The coordinate that scrolls the message area, homing in on the place it should be at.
	class TextReportDaemon_Scroll : public AcyclicHomingCoordinate
	{
	public:
		// TextReportDaemon_Scroll::TextReportDaemon_Scroll: Makes the scroll coordinate at the place where the area is off the screen.
		TextReportDaemon_Scroll
		(
			TextReportGadget* pTextReportGadg
		);
		// TextReportDaemon_Scroll::~TextReportDaemon_Scroll: Does nothing of its own (defined further down).
		~TextReportDaemon_Scroll();
	private:
	};
	// The daemon that triggers after a few seconds to make the message area disappear.
	class TextReportDaemon_Disappear : public PulsingTriggerDaemon
	{
	public:
		// TextReportDaemon_Disappear::TextReportDaemon_Disappear: Makes the daemon, on, with a period of five seconds.
		TextReportDaemon_Disappear
		(
			TextReportGadget* pTextReportGadg
		);

		// TextReportDaemon_Disappear::~TextReportDaemon_Disappear: Does nothing of its own (defined further down).
		~TextReportDaemon_Disappear();

		// TextReportDaemon_Disappear::Triggered: Makes the message area disappear off the screen (defined further down).
		void Triggered(void);

	private:
		TextReportGadget* pTextReportGadg_Val;
	};
	// The coordinate that makes a new line flash, going between 0 and 1 at six times a second.
	class CheesyDaemon_Flash : public CyclicPulsingCoordinate
	{
	public:
		// CheesyDaemon_Flash::CheesyDaemon_Flash: Makes the flash coordinate, running (defined further down).
		CheesyDaemon_Flash();
	private:
	};

	// The coordinate that counts down how long a new line keeps flashing.
	class CheesyDaemon_Lifetime : public AcyclicFixedSpeedHoming
	{
	public:
		// CheesyDaemon_Lifetime::CheesyDaemon_Lifetime: Makes the countdown start at the flash duration, aiming at 0 at one a second (defined further down).
		CheesyDaemon_Lifetime();
		// CheesyDaemon_Lifetime::bStillAlive: Says whether the countdown has not yet reached 0 (defined further down).
		bool bStillAlive(void);
		// CheesyDaemon_Lifetime::Reset: Starts the countdown again from the flash duration (defined further down).
		void Reset(void);
	};

	#endif // UseGadgets

/* Internal function prototypes ************************************/
#if UseGadgets
// TestStringRender_Unclipped: Not compiled (inside #if 0): test code that draws a string in one line with a font, from the place R2Pos_Cursor, and moves the place on past it.
void TestStringRender_Unclipped
(
	r2pos& R2Pos_Cursor,
		// start position for string;
		// gets written back to with final position

		// Renders as a single line; it is asserted that the result is fully within
		// the physical screen (i.e. already clipped)
	const SCString& SCStr
);
#endif

/* Internal globals ************************************************/

/* Exported function definitions ***********************************/
#if UseGadgets
// class TextReportGadget : public Gadget
// public:
void TextReportGadget :: Render
(
	const struct r2pos& R2Pos,
	const struct r2rect& R2Rect_Clip,
	int FixP_Alpha
)
{
	/* PRECONDITION */
	{
	}

	/* CODE */
	{
		#if 0
		BLTFontOffsetToHUD
		(
			// PFFONT* font , 
			400, // int xdest, 
			100, // int ydest, 
			0 // int offset
		);
		#endif

		#if 0
		BLTWholeFont
		(
			3, // int fontnum,
			30, // int x ,
			130, // int y,
			100 // int win_width
		);
		#endif

		#if 0
		textprint
		(
			"TextReportGadget :: Render at (%i,%i) clipped (%i,%i,%i,%i) alpha=%i\n",
			R2Pos . x,
			R2Pos . y,
			R2Rect_Clip . x0,
			R2Rect_Clip . y0,
			R2Rect_Clip . x1,
			R2Rect_Clip . y1,
			FixP_Alpha
		);
		#endif

		IndexedFont* pLetterFont = IndexedFont :: GetFont( I_Font_TeletypeLettering );
		GLOBALASSERT( pLetterFont );

		int FontHeight = pLetterFont -> GetHeight();

		struct r2rect R2Rect_ClipForText = r2rect
		(
			R2Pos,
			TEXT_REPORT_MAX_W,
			( MAX_MESSAGES_TO_DISPLAY * FontHeight )
		);

		// Clip this rectangle with the passed clip rectangle:
		R2Rect_Clip . Clip( R2Rect_ClipForText );

		// Alpha mounting poly:
		{
			R2Rect_ClipForText . AlphaFill
			(
				0,
				64,
				0,
				(FixP_Alpha * 2 / (256 * 3)) 
					// unsigned char translucency
			);
		}


		// Calculate y-displacement based upon number of lines:
		int HeightOfLines = (List_pTeletypeGadg_Displaying . size() * FontHeight);

		struct r2pos R2Pos_Teletype = R2Pos;

		// displace up so that last line is just at bottom of view:
		R2Pos_Teletype . y -= (HeightOfLines - ( MAX_MESSAGES_TO_DISPLAY * FontHeight ) );
		
		// Iterate through the teletype gadgets:
		{
			for
			(
				List_Iterator_Forward<TeletypeGadget*> oi(&(List_pTeletypeGadg_Displaying));
				!oi.done();
				oi.next()
			)
			{
				#if 1
				oi() -> Render
				(
					R2Pos_Teletype, // const struct r2pos& R2Pos,
					R2Rect_ClipForText, // const struct r2rect& R2Rect_Clip,
					FixP_Alpha // int FixP_Alpha
				);
				R2Pos_Teletype . y += FontHeight;
				#else
				textprint
				(
					"Textline:\"%s\"\n",
					oi() -> pProjCh()
				);
				#endif
			}
		}

		// If the last one has finished; add a cheesy flashing cursor:
		if ( List_pTeletypeGadg_Displaying . size() > 0)
		{
			TeletypeGadget* pLast = List_pTeletypeGadg_Displaying . last_entry();

			GLOBALASSERT( pLast );

			if ( pLast -> HasFinishedPrinting() )
			{

				if ( p666_CheeseLifetime -> bStillAlive() )
				{
					pLast -> DirectRenderCursor
					(
						r2pos(R2Pos_Teletype.x,R2Pos_Teletype.y-FontHeight),
						R2Rect_ClipForText,
						MUL_FIXED( FixP_Alpha, p666_CheeseFlash -> GetCoord_FixP() )
					);
				}
			}
		}


		#if 0
		// Diagnostic on queuing messages:
		{
			textprint("Text report queue:\n");
			for
			(
				List_Iterator_Forward<SCString*> oi(&(List_pSCString_ToAppear));
					// a _pointer_ 
					// to the list.
				!oi.done();
				oi.next()
			)
			{
				textprint
				(
					"Queuing:\"%s\"\n",
					oi() -> pProjCh()
				);
			}
		}
		#endif

	}
}

// TextReportGadget::GetPos_Rel: Gives where the message area is inside its parent: centred across, and down by its scroll.
struct r2pos TextReportGadget :: GetPos_Rel
(
	const struct r2rect& R2Rect_Parent
) const
{
	return r2pos
	(
		(R2Rect_Parent . Width() - TEXT_REPORT_MAX_W)/2,
		p666_Scroll -> GetCoord_Int()
	);
}

// TextReportGadget::GetSize: Gives the size of the message area: its largest width, and the height of the most lines it can show.
r2size TextReportGadget :: GetSize
(
	const struct r2rect& // R2Rect_Parent
) const
{
	IndexedFont* pLetterFont = IndexedFont :: GetFont( I_Font_TeletypeLettering );
	GLOBALASSERT( pLetterFont );

	return r2size
	(
		TEXT_REPORT_MAX_W,
		( MAX_MESSAGES_TO_DISPLAY * pLetterFont -> GetHeight() )
	);
}


// TextReportGadget::TextReportGadget: Makes the message area with its queue of waiting lines empty and its daemons for scrolling, for disappearing, and for the flash and life of a new line.
TextReportGadget :: TextReportGadget
(
) : Gadget
	(
		#if debug
		"TextReportGadget"
		#endif
	),
	RefList_SCString_ToAppear(),
	List_pTeletypeGadg_Displaying()
{
	/* PRECONDITION */
	{
	}

	/* CODE */
	{
		#if 0
		pSCString_Current = NULL;
		#endif

		p666_Scroll = new TextReportDaemon_Scroll
		(
			this
		);
		p666_Disappear = new TextReportDaemon_Disappear
		(
			this
		);

		p666_CheeseFlash = new CheesyDaemon_Flash();
		p666_CheeseLifetime = new CheesyDaemon_Lifetime();
	}
}

// TextReportGadget::~TextReportGadget: Deletes the lines that are being shown and the daemons.
TextReportGadget :: ~TextReportGadget()
{
	/* PRECONDITION */
	{
	}

	/* CODE */
	{
		#if 1
		{
			for
			(
				List_Iterator_Forward<TeletypeGadget*> oi(&(List_pTeletypeGadg_Displaying));
				!oi.done();
				oi.next()
			)
			{
				// Delete the teletype objects:
				delete( oi() );
			}
		}
		#else
		if ( pSCString_Current )
		{
			pSCString_Current -> R_Release();
		}
		#endif

		delete p666_Scroll;
		delete p666_Disappear;
		delete p666_CheeseFlash;
		delete p666_CheeseLifetime;

	}
	NumberOfLinesToDisplay=0;
}

// TextReportGadget::AddTextReport: Adds a message: it is cut into lines that fit the area, each line is added in turn, and the area scrolls on to the screen.
void TextReportGadget :: AddTextReport
(
	SCString* pSCString_ToAdd
)
{
	/* PRECONDITION */
	{
		GLOBALASSERT( pSCString_ToAdd );
	}

	/* CODE */
	{
		#if 1
		IndexedFont* pLetterFont = IndexedFont :: GetFont( I_Font_TeletypeLettering );
		GLOBALASSERT( pLetterFont );

		List<SCString*>* pList_pSCString_Wrapped = WordWrap :: DeprecatedMake
		(
			*pSCString_ToAdd, // const SCString& SCString_In,

			*pLetterFont, // const IndexedFont& IndexedFnt_In,

			TEXT_REPORT_MAX_W, // int W_FirstLine_In,
			TEXT_REPORT_MAX_W // int W_Subsequently_In
		);

		// Iterate through list of strings, adding each as teletype gadgets to the report,
		// then releasing the strings:
//		NumberOfLinesToDisplay=0;
		for
		(
			LIF<SCString*> oi( pList_pSCString_Wrapped );
			!oi.done();
			oi.next()
		)
		{
			GLOBALASSERT( oi() );
		    AddTeletypeLine( oi() );
			oi() -> R_Release();
			NumberOfLinesToDisplay++;
		}
		{
			p666_Scroll -> SetTarget_Int
			(
				( IOFOCUS_AcceptTyping() )
				?
				( GetFullyOnScreenScrollCoord() )
				:
				( GetPartiallyOnScreenScrollCoord() )
			);
			p666_Disappear -> Stop();
		}


		delete pList_pSCString_Wrapped;
		#else
		AddTeletypeLine
		(
			pSCString_ToAdd
		);
		#endif
	}
}

// TextReportGadget::ClearQueue: Throws away the lines that are waiting to be shown.
void TextReportGadget :: ClearQueue(void)
{
	// clears the queue of buffered messages; could be handy if you've
	// started a listing of 300 module names

	RefList_SCString_ToAppear . EmptyYourself();
}

/*static*/ void TextReportGadget :: ClearTheQueue(void)
{
	// tries to find the (singleton) queue and clears it

	GLOBALASSERT( RootGadget :: GetRoot() );

	if ( RootGadget :: GetRoot() -> GetHUD() )
	{
		RootGadget :: GetRoot() -> GetHUD() -> ClearTheTextReportQueue();
	}
}


// TextReportGadget::TeletypeCompletionHook: Called when a line has finished typing out itself: the next waiting line, if there is one, is added as a new line; if not, the area is set to disappear after a few seconds.
void TextReportGadget :: TeletypeCompletionHook(void)
{
	// If the queue is non-empty, add first string as new teletype object:

	// Destructive read the first string in the queue:
	SCString* pSCString_FirstInQueue = RefList_SCString_ToAppear . GetYourFirst();

	if
	(
		pSCString_FirstInQueue
	)
	{
		DirectAddTeletypeLine
		(
			pSCString_FirstInQueue
		);

		// GetYourFirst() leaves us holding the reference...
		pSCString_FirstInQueue -> R_Release();
	}
	else
	{
		// FALSE more messages;
		// Reset disappearance time, and "arm" the disappearance:
		p666_Disappear -> SetFuse_FixP
		(
			FIXP_SECONDS_UNTIL_TEXT_REPORTS_DISAPPEAR	// int FixP_Fuse // time until it next triggers; doesn't change the period
		);

		p666_Disappear -> Start();

		p666_CheeseLifetime -> Reset();
	}

	//add a timer for this line of text
	LineTimes.add_entry(FIXP_SECONDS_UNTIL_TEXT_REPORTS_DISAPPEAR);
}

// TextReportGadget::GetFullyOnScreenScrollCoord: Gives the scroll place of the area when it is all on the screen (0).
int TextReportGadget :: GetFullyOnScreenScrollCoord(void)
{
	return 0;
}

// TextReportGadget::GetPartiallyOnScreenScrollCoord: Gives the scroll place of the area when only the lines being shown are on the screen.
int TextReportGadget :: GetPartiallyOnScreenScrollCoord(void)
{
	IndexedFont* pLetterFont = IndexedFont :: GetFont( I_Font_TeletypeLettering );
	GLOBALASSERT( pLetterFont );

	
	return -((MAX_MESSAGES_TO_DISPLAY - NumberOfLinesToDisplay) * pLetterFont -> GetHeight() );
}

// TextReportGadget::GetOffScreenScrollCoord: Gives the scroll place of the area when it is all off the screen.
int TextReportGadget :: GetOffScreenScrollCoord(void)
{
	IndexedFont* pLetterFont = IndexedFont :: GetFont( I_Font_TeletypeLettering );
	GLOBALASSERT( pLetterFont );
	
	return -(MAX_MESSAGES_TO_DISPLAY * pLetterFont -> GetHeight() );
}

// TextReportGadget::Disappear: Scrolls the area off the screen and clears the times kept for its lines; only the disappear daemon calls it.
void TextReportGadget :: Disappear(void)
{
	// to be called only by TextReportDaemon_Disappear
	//clear the list of timers for when individual lines should disappear
	NumberOfLinesToDisplay = 0;
	while(LineTimes.size()) LineTimes.delete_first_entry();

	p666_Scroll -> SetTarget_Int
	(
		GetOffScreenScrollCoord()
			// int Int_TargetCoord
	);
	p666_Disappear -> Stop();
}

// TextReportGadget::ForceOnScreen: Scrolls the area fully on to the screen and stops it from disappearing; the HUD gadget does it while the typing line is open.
void TextReportGadget :: ForceOnScreen(void)
{
	// called by the marine HUD gadget if input focus set to typing
	// to stop the object scrolling away
	p666_Scroll -> SetTarget_Int
	(
		GetFullyOnScreenScrollCoord()
			// int Int_TargetCoord
	);
	p666_Disappear -> Stop();	
}



//private:
void TextReportGadget :: AddTeletypeLine
(
	SCString* pSCString_ToAdd
)
{
	// Either to queue, or direct

	/* PRECONDITION */
	{
		GLOBALASSERT( pSCString_ToAdd );
	}

	/* CODE */
	{
		/* KJL 11:33:13 30/03/98 - duplicate output to log file */
		OutputToConsoleLogfile( pSCString_ToAdd -> pProjCh() );

		// If finished displaying last message; immediately display this one, otherwise
		// add to list.  The message display daemon should process the queue:
		if ( List_pTeletypeGadg_Displaying . size() > 0 )
		{
			if
			(
				!List_pTeletypeGadg_Displaying . last_entry() -> HasFinishedPrinting()
			)
			{
				// Can't add a new teletype object yet; there's an existing one which
				// hasn't finished yet; add to queue:

				// The lines already waiting were sent first, so it's the new one that goes
				if (RefList_SCString_ToAppear . NumEntries() >= kMostLinesWaitingForTheScreen)
				{
					Net_NoteRefused("too many lines are waiting to go on the screen");
					return;
				}

				TextReport_LinesWaited++;

				RefList_SCString_ToAppear . AddToEnd
				(
					*pSCString_ToAdd
				);

				return;
			}
		}

		// Otherwise you can add the teletype object:
		{
			TextReport_LinesStraightOn++;

			DirectAddTeletypeLine
			(
				pSCString_ToAdd
			);
		}
	}
}

// TextReportGadget::DirectAddTeletypeLine: Starts typing a line out at once, as a new teletype gadget at the end of the lines being shown.
void TextReportGadget :: DirectAddTeletypeLine
(
	SCString* pSCString_ToAdd
)
{
	/* PRECONDITION */
	{
		GLOBALASSERT( pSCString_ToAdd );
	}

	/* CODE */
	{
		// You no longer own a reference to this string
		#if 0
		{
			IndexedFont* pLetterFont = IndexedFont :: GetFont( I_Font_TeletypeLettering );
			GLOBALASSERT( pLetterFont );

			List<SCString*>* pList_pSCString_Wrapped = WordWrap :: Make
			(
				*pSCString_ToAdd, // const SCString& SCString_In,

				*pLetterFont, // const IndexedFont& IndexedFnt_In,

				TEXT_REPORT_MAX_W, // int W_FirstLine_In,
				TEXT_REPORT_MAX_W // int W_Subsequently_In
			);

			pSCString_ToAdd -> R_Release();

			// Iterate through list of strings, adding each as teletype gadgets to the report,
			// then releasing the strings:
			for
			(
				LIF<SCString*> oi( pList_pSCString_Wrapped );
				!oi.done();
				oi.next()
			)
			{
			    List_pTeletypeGadg_Displaying . add_entry_end
			    (
					new TeletypeGadget
					(
						this, // TextReportGadget* pTextReportGadg,
						oi() // SCString* pSCString
					)
				);
				oi() -> R_Release();
			}

			delete pList_pSCString_Wrapped;
		}
		#else
		{
		    List_pTeletypeGadg_Displaying . add_entry_end
		    (
				new TeletypeGadget
				(
					this, // TextReportGadget* pTextReportGadg,
					pSCString_ToAdd // SCString* pSCString
				)
			);
		}
		#endif

		PostprocessForAddingTeletypeLine();
	}
}

// TextReportGadget::PostprocessForAddingTeletypeLine: After a line is added: drops the oldest line when more than the most are shown, scrolls the area on to the screen, and stops it from disappearing.
void TextReportGadget :: PostprocessForAddingTeletypeLine(void)
{
	if ( List_pTeletypeGadg_Displaying . size() > MAX_MESSAGES_TO_DISPLAY )
	{
		TeletypeGadget* pTeletypeGadg = List_pTeletypeGadg_Displaying . first_entry();
		
		GLOBALASSERT( pTeletypeGadg );

		delete pTeletypeGadg;

		List_pTeletypeGadg_Displaying . delete_first_entry();
	}

	// Make it visible, either fully or partially, depending on input focus:
	{
		p666_Scroll -> SetTarget_Int
		(
			( IOFOCUS_AcceptTyping() )
			?
			( GetFullyOnScreenScrollCoord() )
			:
			( GetPartiallyOnScreenScrollCoord() )
		);
	}

	p666_Disappear -> Stop();
}


// need a daemon for handling scrolling, disposal of old messages, etc.

// TextReportGadget::MinYDisplacement: Gives the least the area may be moved down; 0 for now.
int TextReportGadget :: MinYDisplacement(void)
{
	return 0;
		// for now
}

// TextReportGadget::MaxYDisplacement: Gives the most the area may be moved down; 0 for now.
int TextReportGadget :: MaxYDisplacement(void)
{
	return 0;
		// for now
}

// TextReportGadget::UpdateLineTimes: Counts down the time each line has left, takes away the lines whose time has run out, and moves the area to the scroll place that fits what is left.
void TextReportGadget :: UpdateLineTimes()
{
	int time;
	
	//if we are currently displaying to many lines, get rid of the earliest ones
	while(NumberOfLinesToDisplay > MAX_MESSAGES_TO_DISPLAY)
	{
		if(LineTimes.size()) LineTimes.delete_first_entry();
		NumberOfLinesToDisplay--; 
	}
	
	//go through the list of timers for each line , updating them
	for(LIF<int> timelif(&LineTimes);!timelif.done();)
	{
		time=timelif()-RealFrameTime;
		if(time<=0)
		{
			//this timer has expired , so reduce the number of lines displayed by one
			//also delete this timer from the list
			timelif.delete_current();
			NumberOfLinesToDisplay--;
			if(NumberOfLinesToDisplay<0)
			{
				NumberOfLinesToDisplay=0;
			}
			
			//update the sceen coordinates (assuming the console isn't off screen)
			{
				p666_Scroll -> SetTarget_Int
				(
					( IOFOCUS_AcceptTyping() )
					?
					( GetFullyOnScreenScrollCoord() )
					:
					( GetPartiallyOnScreenScrollCoord() )
				);
			}
			
		}
		else
		{
			//update this timer
			timelif.change_current(time);
			timelif.next();
		}
	}
}

#endif //UseGadgets

/* Internal function definitions ***********************************/
#if UseGadgets
// class TextReportDaemon_Scroll : public AcyclicHomingCoordinate
// public:
TextReportDaemon_Scroll :: TextReportDaemon_Scroll
(
	TextReportGadget* pTextReportGadg
) : AcyclicHomingCoordinate
	(
		pTextReportGadg -> GetOffScreenScrollCoord(), //int Int_InitialCoord,
		pTextReportGadg -> GetOffScreenScrollCoord() // int Int_TargetCoord
	)
{
}

// TextReportDaemon_Scroll::~TextReportDaemon_Scroll: Does nothing of its own.
TextReportDaemon_Scroll :: ~TextReportDaemon_Scroll()
{
}
// private:
// class TextReportDaemon_Disappear : public PulsingTriggerDaemon
// public:
TextReportDaemon_Disappear :: TextReportDaemon_Disappear
(
	TextReportGadget* pTextReportGadg
) : PulsingTriggerDaemon
	(
		true, // bool fActive,
		FIXP_SECONDS_UNTIL_TEXT_REPORTS_DISAPPEAR // int FixP_Period // interval between triggers in seconds			
	)
{
	GLOBALASSERT( pTextReportGadg );
	pTextReportGadg_Val = pTextReportGadg;
}

// TextReportDaemon_Disappear::~TextReportDaemon_Disappear: Does nothing of its own.
TextReportDaemon_Disappear :: ~TextReportDaemon_Disappear()
{
}

// TextReportDaemon_Disappear::Triggered: Makes the message area disappear off the screen.
void TextReportDaemon_Disappear :: Triggered(void)
{
	// Set the homing coordinate for the text report gadget so it disappears off the screen
	// again

	
	pTextReportGadg_Val -> Disappear();
}


// class CheesyFlashDaemon : public CyclicPulsingCoordinate
// public:
CheesyDaemon_Flash :: CheesyDaemon_Flash
(
) : CyclicPulsingCoordinate
	(
		0, // int Int_InitialCoord,
		1, // int Int_SecondCoord,
		(ONE_FIXED * 4), // int FixP_Velocity,
		true // bool fActive
	)
{
	// empty
}

// class CheesyDaemon_Lifetime : public AcyclicFixedSpeedHoming
// public:
CheesyDaemon_Lifetime :: CheesyDaemon_Lifetime
(
) : AcyclicFixedSpeedHoming
	(
		INT_CHEESY_FLASH_DURATION, // int Int_InitialCoord,
		0, // int Int_TargetCoord,
		ONE_FIXED // int FixP_Speed
	)
{
	// empty
}

// CheesyDaemon_Lifetime::bStillAlive: Says whether the countdown has not yet reached 0.
bool CheesyDaemon_Lifetime :: bStillAlive(void)
{
	return ( GetCoord_FixP() > 0);
}

// CheesyDaemon_Lifetime::Reset: Starts the countdown again from the flash duration.
void CheesyDaemon_Lifetime :: Reset(void)
{
	SetCoord_Int( INT_CHEESY_FLASH_DURATION );
}



#endif // UseGadgets








#if UseGadgets && 0
	// test code
	#define FONT_INDEX (3)

// TestStringRender_Unclipped: Not compiled (inside #if 0): test code that draws a string in one line with a font, from the place R2Pos_Cursor, and moves the place on past it.
void TestStringRender_Unclipped
(
	r2pos& R2Pos_Cursor,
		// start position for string;
		// gets written back to with final position

		// Renders as a single line; it is asserted that the result is fully within
		// the physical screen (i.e. already clipped)
	const SCString& SCStr
)
{
	/* PRECONDITION */
	{
	}

	/* CODE */
	{
		// GetOffset:
		const pffont& PFFont = AvpFonts[FONT_INDEX];

		ProjChar* pProjChar_I = SCStr . pProjCh();

		while ( *pProjChar_I )
		{
			const ProjChar ProjCh = *pProjChar_I;

			if
			(
				PFFont . bPrintable( ProjCh )
			)
			{
				#if 0
				textprint("printable \'%c\'\n",ProjCh);
				#endif

				R2Pos_Cursor . x += 1+BLTFontOffsetToHUD
				(
					(PFFONT*)&PFFont, // PFFONT* font,
						// "cast away the const-ness" for the moment
					R2Pos_Cursor . x, // int xdest,
					R2Pos_Cursor . y, // int ydest,
					PFFont . ProjCharToOffset( ProjCh ) // int offset
				);
				// appears to return the width of the character...
			}
			else
			{
				#if 0
				textprint("unprintable \'%c\'\n",ProjCh);
				#endif
			}

			pProjChar_I++;
		}
	}
}

// TestStringRender_Clipped: Not compiled (inside #if 0): test code that draws a string like TestStringRender_Unclipped but inside the clip rectangle R2Rect_Clip.
void TestStringRender_Clipped
(
	r2pos& R2Pos_Cursor,
	const r2rect& R2Rect_Clip,
	const SCString& SCStr
)
{
}
#endif // test code
