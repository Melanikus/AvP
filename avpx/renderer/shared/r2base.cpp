/*******************************************************************
 *
 *    DESCRIPTION: 	r2base.cpp
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 14/11/97
 *
 *******************************************************************/
// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   a function with nothing to do no longer holds two empty blocks; the compiled code is the same

/* Includes ********************************************************/
#include "3dc.h"
#include "r2base.h"
#include "inline.h"

	
	#define UseLocalAssert TRUE
	#include "ourasert.h"

/* Version settings ************************************************/

/* Constants *******************************************************/

/* Macros **********************************************************/

/* Imported function prototypes ************************************/

/* Imported data ***************************************************/

// Which Direct3D driver mode is set (the game's own record)
extern int D3DDriverMode;

/* Exported globals ************************************************/
	/*static*/ const r2pos r2pos :: Origin = r2pos(0,0);
	/*static*/ r2rect r2rect :: R2Rect_PhysicalScreen = r2rect(0,0,640,480);

/* Internal type definitions ***************************************/

/* Internal function prototypes ************************************/

/* Internal globals ************************************************/

/* Exported function definitions ***********************************/
r2pos r2pos :: FixP_Scale
(
	int FixP_ScaleFactor
) const
{
	// assumes the position to be in 16:16 fixed point,
	// returns the position scaled by the fixed pt factor

	return r2pos
	(
		MUL_FIXED(x, FixP_ScaleFactor),
		MUL_FIXED(y, FixP_ScaleFactor)
	);
}

// The two positions added, number by number
r2pos operator+ (const r2pos& R2Pos_1, const r2pos& R2Pos_2)
{
	return r2pos
	(
		R2Pos_1.x + R2Pos_2.x,
		R2Pos_1.y + R2Pos_2.y
	);
}


// Called before a screen mode change: nothing to do
extern void R2BASE_ScreenModeChange_Setup(void)
{
	// nothing to do before the screen mode changes
}

// The game's record of the screen: its size is what R2BASE_ScreenModeChange_Cleanup reads
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

// Called after a screen mode change: the physical screen's rectangle takes the screen's new width and height
extern void R2BASE_ScreenModeChange_Cleanup(void)
{
	/* PRECONDITION */
	{
	}

	/* CODE */
	{

		r2rect::R2Rect_PhysicalScreen.x1 = ScreenDescriptorBlock.SDB_Width;
		r2rect::R2Rect_PhysicalScreen.y1 = ScreenDescriptorBlock.SDB_Height;
	}
}


/* Internal function definitions ***********************************/
