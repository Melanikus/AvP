/*
	
	davehook.h


	Created 18/11/97 by DHM:
		Contains all the hooks for my code
*/

#ifndef _davehook
#define _davehook 1

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/
	extern void DAVEHOOK_Init(void);
	// Lets go of the message font and unmakes the gadgets.
	extern void DAVEHOOK_UnInit(void);
	// Runs the daemons for the frame and handles the keys the window sent: the first frame after a screen mode change throws them away, and later ones are given out.
	extern void DAVEHOOK_Maintain(void);

	// Called just before the screen mode changes; it does nothing.
	extern void DAVEHOOK_ScreenModeChange_Setup(void);
	// Called after the screen mode changed: has the drawing and the gadgets set up again, throws the keys away on the next frame, and runs the files CONFIG.CFG and STARTUP.CFG of console lines.
	extern void DAVEHOOK_ScreenModeChange_Cleanup(void);




/* End of the header ****************************************************/

#endif
