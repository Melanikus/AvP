// platform.h: the game's old platform header: its own numbers for every key and mouse button, the names of the window and input calls that each system answers, and the small
// types the game's code shares (a text line waiting to be written, a scale, how the window is shown). WITHOUT IT the game's files would not agree on a key's number or
// on the names of the calls their system answers. READ FIRST: the key list (KEY_ID), then the function names at the end.

#ifndef PLATFORM_INCLUDED
#define PLATFORM_INCLUDED

// Modified 2026-11-06 for the AvP port:
//   GetSin and GetCos come from circle_tables.h, so no step number can read past the end of a table

/*

 Platform Specific Header Include

*/

#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>

#include "os_header.h"

// A player's number in a network game
typedef uint32_t NetID;

#include "aw.h"

/*

 Types

*/

// The game's name for a rectangle of the system's own
typedef RECT RECT_AVP;


/* Watcom C 64-bit values */

// A 64-bit number held as two halves, as the Watcom compiler the 1999 code was written for kept them
typedef struct LONGLONGCH {

	unsigned int lo32;
	int hi32;

// The type's name: a 64-bit number as two halves
} LONGLONGCH;


/*

 Sine and Cosine

*/

#include "circle_tables.h"

/*
	#defines, structures etc for
	textprint system
*/

#define MaxMsgChars 100
#define MaxMessages 20

/* Font description */

#define CharWidth   8 /* In PIXELS, not bytes */
#define CharHeight  10 /* In PIXELS, not bytes */
#define CharVertSep (CharHeight + 0) /* In PIXELS, not bytes */

#define FontStart 33 // random squiggle in standard ASCII
#define FontEnd 127 // different random squiggle in standard ASCII

#define FontInvisValue 0x00 // value to be colour keyed out of font blit

// One line of text waiting to be written on the screen: its words, length and place
typedef struct printqueueitem {
	
	char text[MaxMsgChars];
	int text_length;
	int x;
	int y;
		
// The type's name: one line of text waiting to be written on the screen
} PRINTQUEUEITEM;



/* KJL 12:30:05 9/9/97 - new keyboard, mouse etc. enum */
enum KEY_ID
{
	KEY_ESCAPE,

	KEY_0,			
	KEY_1,			
	KEY_2,			
	KEY_3,			
	KEY_4,			
	KEY_5,			
	KEY_6,			
	KEY_7,			
	KEY_8,			
	KEY_9,			

	KEY_A,			
	KEY_B,			
	KEY_C,			
	KEY_D,			
	KEY_E,			
	KEY_F,			
	KEY_G,			
	KEY_H,			
	KEY_I,			
	KEY_J,			
	KEY_K,			
	KEY_L,			
	KEY_M,			
	KEY_N,			
	KEY_O,			
	KEY_P,			
	KEY_Q,			
	KEY_R,			
	KEY_S,			
	KEY_T,			
	KEY_U,			
	KEY_V,			
	KEY_W,			
	KEY_X,			
	KEY_Y,			
	KEY_Z,			

	KEY_LEFT,
	KEY_RIGHT,
	KEY_UP,
	KEY_DOWN,
	KEY_CR,
	KEY_TAB,
	KEY_INS,
	KEY_DEL,
	KEY_END,
	KEY_HOME,
	KEY_PAGEUP,
	KEY_PAGEDOWN,
	KEY_BACKSPACE,	
	KEY_COMMA,		
	KEY_FSTOP,		
	KEY_SPACE,

	KEY_LEFTSHIFT,	
	KEY_RIGHTSHIFT,  
	KEY_LEFTALT,     
	KEY_RIGHTALT,    
	KEY_LEFTCTRL,	
	KEY_RIGHTCTRL,   
	
	KEY_CAPS,		
	KEY_NUMLOCK,		
	KEY_SCROLLOK,	

	KEY_NUMPAD0,     
	KEY_NUMPAD1,     
	KEY_NUMPAD2,     
	KEY_NUMPAD3,     
	KEY_NUMPAD4,     
	KEY_NUMPAD5,     
	KEY_NUMPAD6,     
	KEY_NUMPAD7,     
	KEY_NUMPAD8,     
	KEY_NUMPAD9,     
	KEY_NUMPADSUB,   
	KEY_NUMPADADD,   
	KEY_NUMPADDEL,
	KEY_NUMPADENTER,
	KEY_NUMPADDIVIDE,
	KEY_NUMPADMULTIPLY,

	KEY_LBRACKET,	
	KEY_RBRACKET,	
	KEY_SEMICOLON,	
	KEY_APOSTROPHE,	
	KEY_GRAVE,		
	KEY_BACKSLASH,	
	KEY_SLASH,
	KEY_CAPITAL,
	KEY_MINUS,
	KEY_EQUALS,
	KEY_LWIN,
	KEY_RWIN,
	KEY_APPS,


	KEY_F1,
	KEY_F2,
	KEY_F3,
	KEY_F4,
	KEY_F5,
	KEY_F6,
	KEY_F7,
	KEY_F8,								 
	KEY_F9,
	KEY_F10,
	KEY_F11,
	KEY_F12,

	KEY_JOYSTICK_BUTTON_1,
	KEY_JOYSTICK_BUTTON_2,
	KEY_JOYSTICK_BUTTON_3,
	KEY_JOYSTICK_BUTTON_4,
	KEY_JOYSTICK_BUTTON_5,
	KEY_JOYSTICK_BUTTON_6,
	KEY_JOYSTICK_BUTTON_7,
	KEY_JOYSTICK_BUTTON_8,
	KEY_JOYSTICK_BUTTON_9,
	KEY_JOYSTICK_BUTTON_10,
	KEY_JOYSTICK_BUTTON_11,
	KEY_JOYSTICK_BUTTON_12,
	KEY_JOYSTICK_BUTTON_13,
	KEY_JOYSTICK_BUTTON_14,
	KEY_JOYSTICK_BUTTON_15,
	KEY_JOYSTICK_BUTTON_16,
	
	KEY_LMOUSE,
	KEY_MMOUSE,
	KEY_RMOUSE,

	KEY_MOUSEBUTTON4,
	KEY_MOUSEWHEELUP,
	KEY_MOUSEWHEELDOWN,

	// Dutch
	KEY_ORDINAL,
	KEY_LESSTHAN,
	KEY_PLUS,

	// French
	KEY_RIGHTBRACKET,
	KEY_ASTERISK,
	KEY_DOLLAR,
	KEY_U_GRAVE,
	KEY_EXCLAMATION,
	KEY_COLON,

	// German
	KEY_BETA,
	KEY_A_UMLAUT,
	KEY_O_UMLAUT,
	KEY_U_UMLAUT,
	KEY_HASH,

	// Spanish
	KEY_UPSIDEDOWNEXCLAMATION,
	KEY_C_CEDILLA,
	KEY_N_TILDE,

	// accents & diacritics
	KEY_DIACRITIC_GRAVE,
	KEY_DIACRITIC_ACUTE,
	KEY_DIACRITIC_CARET,
	KEY_DIACRITIC_UMLAUT,


	KEY_VOID=255, // used to indicate a blank spot in the key config
	MAX_NUMBER_OF_INPUT_KEYS,
};
/* 
	Mouse handler modes (velocity mode is for
	interfacing to input functions that need
	to read the mouse velocity, e.g. WeRequest
	functions, while poistion mode is for menus
	and similar problems).

    The initial mode is defined as a compiled in
	global in game.c
*/

// How the mouse is read: as a speed (in the game) or as a place (in the menus)
typedef enum {

	MouseVelocityMode,
	MousePositionMode

// The type's name: how the mouse is read
} MOUSEMODES;


/* Defines for the purpose of familiarity of name only */

#define		LeftButton		0x0001
#define		RightButton		0x0002
#define		MiddleButton	0x0004

#define		LeftMouse		0
#define		MiddleMouse		1
#define		RightMouse		2
#define		ExtraMouse1		3
#define		ExtraMouse2		4

// A pair of numbers that scale across and down
typedef struct WinScaleXY {

	float x;
	float y;

// The type's name: a scale across and down
} WINSCALEXY;

// How the window system is started: for the first time, or again with a change
typedef enum {

	WinInitFull,
	WinInitChange

// The type's name: how the window system is started
} WININITMODES;

// How the game's window is shown: full screen, or as a sub-window
typedef enum {

	WindowModeFullScreen,
	WindowModeSubWindow

// The type's name: how the window is shown
} WINDOWMODES;

/*
	Function prototypes
*/

/* 
	Windows functionality.  Note current
	DirectInput functions are also here since
	they are really part of the Win32 multimedia
	library.
*/

// Takes every waiting message from the window system and hands it on; each system answers it in its own window file
void CheckForWindowsMessages(void);
// Closes the game's window
BOOL ExitWindowsSystem(void);
// Reads the old joystick; answers FALSE on Windows, where only game pads are read
BOOL ReadJoystick(void); 
// Checks for the old joystick; answers FALSE on Windows
BOOL CheckForJoystick(void);


/* Direct 3D */
void FlipBuffers(void);
// Lets go of the renderer; the renderer answers it
void ReleaseDirect3D(void);

/* KJL 11:28:31 9/9/97 - Direct Input prototypes */
BOOL InitialiseDirectInput(void);
// Lets go of DirectInput; only Windows has it, and it is not made
void ReleaseDirectInput(void);
// Starts the keyboard device (Windows' old DirectInput; the other systems answer it with their own input)
BOOL InitialiseDirectKeyboard();
// Reads the keyboard (and the pads) once a frame into the game's arrays of keys
void DirectReadKeyboard(void);
// Lets go of the keyboard device (Windows' old DirectInput)
void ReleaseDirectKeyboard(void);
// Starts the mouse device
BOOL InitialiseDirectMouse();
// Reads the mouse's movement once a frame
void DirectReadMouse(void);
// Lets go of the mouse device
void ReleaseDirectMouse(void);

/*
	Internal
*/
#ifdef AVP_DEBUG_VERSION
// Writes a line of text on the screen, in a debug build only; nothing otherwise
int textprint(const char* t, ...);
#else
// A call can have any number of arguments, and all of them are dropped (written 2026-12-15 for the AvP port: the macro took one, and gcc
// refuses a call with more, where Microsoft's compiler dropped the rest with warning C4002)
#define textprint(...)
#endif

// Writes a line of text at a place on the screen
int textprintXY(int x, int y, const char* t, ...);
// Writes out the lines waiting
void FlushTextprintBuffer(void);
// Empties the queue of lines waiting
void InitPrintQueue(void);
// Starts the game pads
void InitJoysticks(void);
// Reads the game pads once a frame
void ReadJoysticks(void);
// Ends the game
void ExitGame(void);

#endif
