/*******************************************************************
 *
 *    DESCRIPTION: 	gadget.cpp
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 13/11/97 
 *
 *******************************************************************/
// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   a function with nothing to do no longer holds two empty blocks, and switched-off test code is removed;
//   the root gadget is made by a small function that hands it back (it works the same as before)

/* Includes ********************************************************/
#include "3dc.h"
#include "gadget.h"
#include "root_gadget.hpp"
#include "r2base.h"
#include "hud_gadget.hpp"
#include "alien_hud_gadget.hpp"
#include "index_font.hpp"
#include "text_report_gadget.hpp"
	#define UseLocalAssert TRUE
	#include "ourasert.h"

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

// class Gadget
// public:

/*virtual*/ Gadget :: ~Gadget()
{
	// ensure virtual destructor

	// empty
}

#if debug
// Gadget::Render_Report: Writes to the debugging text where and how a gadget was asked to draw: its name, its place, its clip and its alpha, in a debugging build.
void Gadget :: Render_Report
(
	const struct r2pos& R2Pos,
	const struct r2rect& R2Rect_Clip,
	int FixP_Alpha			
)
{
	// use to textprint useful information about a call to "Render"
	textprint
	(
		"%s::Render at(%i,%i) clip(%i,%i,%i,%i) a=%i\n",
		DebugName,
		R2Pos . x,
		R2Pos . y,
		R2Rect_Clip . x0,
		R2Rect_Clip . y0,
		R2Rect_Clip . x1,
		R2Rect_Clip . y1,
		FixP_Alpha
	);
}
#endif

// protected:

// end of class Gadget

// GADGET_Init: Called when the game starts: makes the root gadget.
extern void GADGET_Init(void)
{
	/* expects to be called at program boot-up time */

	/* PRECONDITION */
	{
		GLOBALASSERT( RootGadget :: GetRoot() == NULL );
	}

	/* CODE */
	{
		RootGadget :: Make();
	}
}


// GADGET_UnInit: Called when the game ends: deletes the root gadget.
extern void GADGET_UnInit(void)
{
	/* expects to be called at program shutdown time */

	/* PRECONDITION */
	{
		GLOBALASSERT( RootGadget :: GetRoot() );
	}

	/* CODE */
	{
		delete RootGadget :: GetRoot();
	}
}


// GADGET_Render: Draws all the gadgets, from the root, over the whole screen.
extern void GADGET_Render(void)
{
	/* expects to be called within the rendering part of the main loop */

	/* PRECONDITION */
	{
	}

	/* CODE */
	{
		// under construction...
		GLOBALASSERT( RootGadget :: GetRoot() );
		RootGadget :: GetRoot() -> Render
		(
			r2pos :: Origin, // const struct r2pos& R2Pos,
			r2rect :: PhysicalScreen(), // const struct r2rect& R2Rect_Clip,
			ONE_FIXED // int FixP_Alpha
		);
	}
}


// GADGET_ScreenModeChange_Setup: Called just before the screen mode changes; it does nothing.
extern void GADGET_ScreenModeChange_Setup(void)
{
	/* expects to be called immediately before anything happens to the screen
	mode */

	// nothing to do before the screen mode changes
}


// GADGET_ScreenModeChange_Cleanup: Called just after the screen mode changes: has the HUD gadgets made again.
extern void GADGET_ScreenModeChange_Cleanup(void)
{
	/* expects to be called immediately after anything happens to the screen
	mode */


	/* PRECONDITION */
	{
		GLOBALASSERT( RootGadget :: GetRoot() );
	}

	/* CODE */
	{
		RootGadget :: GetRoot() -> RefreshHUD();
	}
}

// GADGET_NewOnScreenMessage: Shows the text messagePtr as a new message in the message area of the HUD, if there is a HUD.
extern void GADGET_NewOnScreenMessage( ProjChar* messagePtr )
{
	/* PRECONDITION */
	{
		GLOBALASSERT( messagePtr );
		GLOBALASSERT( RootGadget :: GetRoot() );
	}

	/* CODE */
	{
		if ( RootGadget :: GetRoot() -> GetHUD() )
		{
			SCString* pSCString_New = new SCString( messagePtr );

			RootGadget :: GetRoot() -> GetHUD() -> AddTextReport
			(
				pSCString_New
			);

			pSCString_New -> R_Release();
		}
	}
}										

// RemoveTheConsolePlease: Makes the alien HUD's message area disappear.
extern void RemoveTheConsolePlease(void)
{
	AlienHUDGadget *HUD = (AlienHUDGadget*)RootGadget::GetRoot()->GetHUD();
	HUD->pTextReportGadg->Disappear();
}


#endif // UseGadgets

// SCString::SendToScreen: Shows this text as a new message in the message area of the HUD, if there is one.
void SCString :: SendToScreen(void)
{
	// adds this as a new on-screen message
	#if UseGadgets
	/* PRECONDITION */
	{
		GLOBALASSERT( RootGadget :: GetRoot() );
	}

	/* CODE */
	{
		if ( RootGadget :: GetRoot() -> GetHUD() )
		{
			RootGadget :: GetRoot() -> GetHUD() -> AddTextReport
			(
				this
			);
		}
	}
	#else
	{
		// do nothing
	}
	#endif // UseGadgets
}





/* Internal function definitions ***********************************/
