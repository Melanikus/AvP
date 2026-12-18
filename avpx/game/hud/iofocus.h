/*
	
	iofocus.h

	Created 21/11/97 by DHM: is input focus set to normal controls,
	or to typing?

	Modified 2026-12-18 for the AvP port:
	  IOFOCUS_Set, IOFOCUS_Get and the focus they kept (IOFOCUS_GAME, IOFOCUS_OLDCONSOLE, IOFOCUS_OSK) are gone: only the
	  second console, which was never shown, set it, and that console is gone, so the focus never changed. The 1999
	  console's typing switch (IOFOCUS_AcceptControls, IOFOCUS_AcceptTyping, IOFOCUS_Toggle) stays
*/

#ifndef _iofocus
#define _iofocus 1

	#ifndef _gadget
	#include "gadget.h"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/
	#if UseGadgets
		extern bool IOFOCUS_AcceptControls(void);
		extern bool IOFOCUS_AcceptTyping(void);

		extern void IOFOCUS_Toggle(void);
	#else
		/* Otherwise: the functions collapse to macros: */
		#define IOFOCUS_AcceptControls() (1)
		#define IOFOCUS_AcceptTyping() (0)

		#define IOFOCUS_Toggle() ((void) 0)
	#endif /* UseGadgets */

/* End of the header ****************************************************/
#endif
