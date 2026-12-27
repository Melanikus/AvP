/*******************************************************************
 *
 *    DESCRIPTION: 	rootgadg.cpp
 *
 *    AUTHOR: David Malcolm
 *
 *    HISTORY:  Created 14/11/97
 *
 *******************************************************************/

/* Includes ********************************************************/
#include "3dc.h"
#include "root_gadget.hpp"
#include "d3d_hud.h"

#if UseGadgets
	#include "hud_gadget.hpp"
		
	#define UseLocalAssert TRUE
	#include "ourasert.h"

/* Version settings ************************************************/

/* Constants *******************************************************/

/* Macros **********************************************************/

/* Imported function prototypes ************************************/

/* Imported data ***************************************************/

		#if 0
		// Not compiled (inside #if 0): a debugging switch of the old interface code; nothing defines it.
		extern bool			DaveDebugOn;
		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
		extern FDIEXTENSIONTAG	FDIET_Dummy;
		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
		extern IFEXTENSIONTAG	IFET_Dummy;
		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
		extern FDIQUAD			FDIQuad_WholeScreen;
		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
		extern FDIPOS			FDIPos_Origin;
		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
		extern FDIPOS			FDIPos_ScreenCentre;
		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
		extern IFOBJECTLOCATION IFObjLoc_Origin;
		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
		extern UncompressedGlobalPlotAtomID UGPAID_StandardNull;
		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
		extern IFCOLOUR			IFColour_Dummy;
 		// Not compiled (inside #if 0): a name from the old interface code; nothing defines it.
 		extern IFVECTOR			IFVec_Zero;
		#endif

/* Exported globals ************************************************/

	// private:
	/*static*/ RootGadget* RootGadget :: pSingleton = NULL;

/* Internal type definitions ***************************************/

/* Internal function prototypes ************************************/

/* Internal globals ************************************************/

/* Exported function definitions ***********************************/
// class RootGadget : public Gadget
// friend extern void GADGET_Init(void);
// friend extern void GADGET_UnInit(void);
	// friend functions: these get permission in order to allow
	// construction/destruction

// public:
void RootGadget :: Render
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
		textprint
		(
			"RootGadget :: Render at (%i,%i) clipped (%i,%i,%i,%i) alpha=%i\n",
			R2Pos . x,
			R2Pos . y,
			R2Rect_Clip . x0,
			R2Rect_Clip . y0,
			R2Rect_Clip . x1,
			R2Rect_Clip . y1,
			FixP_Alpha
		);
		#endif

		if ( pHUDGadg )
		{
			// HUDTranslucencyLevel ranges from 0 to 255 inclusive ; convert to fixed point...

			GLOBALASSERT( HUDTranslucencyLevel >= 0);
			GLOBALASSERT( HUDTranslucencyLevel <= 255 );

			pHUDGadg -> Render
			(
				R2Pos,
				R2Rect_Clip,
				(HUDTranslucencyLevel << 8) // int FixP_Alpha
			);
		}
	}
}

// RootGadget::RefreshHUD: Deletes the HUD gadget and, in a level, makes a new one for the player's species.
void RootGadget :: RefreshHUD(void)
{
	/* PRECONDITION */
	{
	}

	/* CODE */
	{
		// For the moment, destroy any HUD:
		if ( pHUDGadg )
		{
			delete pHUDGadg;
			pHUDGadg = NULL;
		}

		GLOBALASSERT( NULL == pHUDGadg );

		// And then recreate if necessary:
		{
			extern AVP_GAME_DESC AvP;		 /* game description */

			if
			(
				AvP.GameMode == I_GM_Playing
			)
			{
				pHUDGadg = HUDGadget :: MakeHUD
				(
					AvP.PlayerType // I_PLAYER_TYPE IPlayerType_ToMake
				);
			}
		}
	}
}



// private:
RootGadget :: RootGadget
(
) : Gadget
	(
		#if debug
		"RootGadget"
		#endif
	)		
{
	/* PRECONDITION */
	{
		GLOBALASSERT( pSingleton == NULL );
	}

	/* CODE */
	{
		pHUDGadg = NULL;

		pSingleton = this;
	}
}

// RootGadget::~RootGadget: Deletes the HUD gadget and forgets the root gadget.
RootGadget :: ~RootGadget()
{
	/* PRECONDITION */
	{
		GLOBALASSERT( pSingleton == this );
	}

	/* CODE */
	{
		pSingleton = NULL;

		if ( pHUDGadg )
		{
			delete pHUDGadg;
		}
	}
}



/* Internal function definitions ***********************************/



#endif // UseGadgets
