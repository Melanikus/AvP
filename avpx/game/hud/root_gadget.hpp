/*
	
	rootgadg.hpp

*/
// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   added Make, a small function that makes the root gadget and hands it back

#ifndef _rootgadg
#define _rootgadg 1

	#ifndef _gadget
	#include "gadget.h"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/

	#if UseGadgets
	class HUDGadget; // fully declared in HUDGADG.HPP

	// The gadget at the top of the others: it draws the HUD gadget, if there is one, over the whole screen with the HUD's transparency. Only GADGET_Init and GADGET_UnInit can make and delete it.
	class RootGadget : public Gadget
	{
		friend void GADGET_Init(void);
		friend void GADGET_UnInit(void);
			// friend functions: these get permission in order to allow
			// construction/destruction

	public:
		// Draws the HUD gadget, if there is one, over the whole screen at the HUD's transparency.
		void Render
		(
			const struct r2pos& R2Pos,
			const struct r2rect& R2Rect_Clip,
			int FixP_Alpha
		);

		// Gives the one root gadget, or 0 before the game has made it.
		static RootGadget* GetRoot(void);

		// Gives the HUD gadget, or 0 when there is none (when not in a game).
		HUDGadget* GetHUD(void);

		// Deletes the HUD gadget and, in a level, makes a new one for the player's species.
		void RefreshHUD(void);

	private:
		// Makes the root gadget and records it as the one there is.
		RootGadget();
		// Deletes the HUD gadget and forgets the root gadget.
		~RootGadget();

		// Makes the one and only RootGadget. Its constructor records it in pSingleton and GADGET_UnInit deletes it at
		// shutdown, so a caller has no need to keep the pointer this hands back.
		static RootGadget* Make(void)
		{
			return new RootGadget;
		}

	private:
		static RootGadget* pSingleton;

		HUDGadget* pHUDGadg;
			// allowed to be NULL if no head-up-display e.g. when not in a game

	};
	
	// Inline methods:
		inline /*static*/ RootGadget* RootGadget::GetRoot(void)
		{
			return pSingleton;
		}
		// Gives the HUD gadget, or 0 when there is none (when not in a game).
		inline HUDGadget* RootGadget::GetHUD(void)
		{
			return pHUDGadg;
		}
	#endif // UseGadgets

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
