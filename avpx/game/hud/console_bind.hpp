// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   key bindings are made by a small function that hands them back (it works the same as before);
//   a comment now says correctly who frees them
/*
	
	consbind.hpp

	Created 6/4/98 by DHM:
	
	Ability to bind strings to a key.  When the key is pressed, the string
	is passed to the console as if it had been typed.
*/

#ifndef _consbind_hpp
#define _consbind_hpp 1

	#if ( defined( __WATCOMC__ ) || defined( _MSC_VER ) )
		#pragma once
	#endif

	#ifdef __cplusplus
		#ifndef _scstring
			#include "scstring.hpp"
		#endif

		#ifndef _reflist_hpp
			#include "reflist.hpp"
		#endif
	#endif /* __cplusplus */

/* Version settings *****************************************************/
#ifdef __cplusplus
	#define KeyBindingUses_WM_KEYDOWN	FALSE
		// if this is set to yes, the system works off the WM_KEYDOWN
		// messages, which provide a system for getting at the keyboard
		// which is guaranteed to work for the codes in pp247-9 of
		// Petzold 4th Edition, across all locales.
		// It also:
		// 	- debounces for free, then gives a typematic action
		//	- won't lose keystrokes, even at low framerates
		//	- provides ordering between all the keystrokes

	#define KeyBindingUses_KEY_ID	TRUE
		// if this is set, the system accesses the KeyboardInput[] array
		// in IO.C  Currently (7/4/98) this comes from DirectInput, via
		// DI_FUNC.CPP
		// I have been told that this has the advantage of allowing us to treat
		// mouse/joystick buttons in an analagous way.  However it has
		// the following disadvantages:
		//	- it will lose keystrokes at low framerates (below 60Hz at the
		// rate I type)
		//	- it loses the ordering of keystrokes that come in the same frame
		//	- I believe it is locale-dependent; I believe there's no guarantee
		// it will remap according to settings in the Control Panel.
		// 
		// There's no debouncing at present.
#endif /* __cplusplus */


/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
#ifdef __cplusplus
	#if KeyBindingUses_KEY_ID
	// The kind of number a key is given in a binding: the game's own key numbers (the key id).
	typedef enum KEY_ID BindableKey;
	#endif

	#if KeyBindingUses_WM_KEYDOWN
	// The kind of number a key is given in a binding: the code the window gave when the key went down.
	typedef WPARAM BindableKey;
	#endif

	// A key tied to a line of console text, which is run when the key is pressed. All the bindings are in one list; the console's BIND, UNBIND and key list commands make, remove and show them.
	class KeyBinding
	{
	public:
		// Takes the words of a bind command, a key and the text for it, and makes the binding (replacing one the key had); says on the screen when the key is not known.
		static void ParseBindCommand
		(
			ProjChar* pProjCh_ToParse
		);
		// Takes the words of an unbind command, a key, and removes the binding that key has.
		static void ParseUnbindCommand
		(
			ProjChar* pProjCh_ToParse
		);

		// Removes every key binding.
		static void UnbindAll(void);

		// Shows every key binding on the screen.
		static void ListAllBindings(void);

		// Writes a file of console lines that make every present binding again, and removes the bindings, so that the next time into the game they are not made twice.
		static void WriteToConfigFile(char* Filename);
			// overwrites the file with a batch file that'll
			// restore current bindings
			// Also destroys all current bindings, so that
			// next time into the game you don't get a second
			// lot when the config file is processed

		#if KeyBindingUses_WM_KEYDOWN
		// Takes a key that went down: if it has a binding, its text is queued to run.
		static void Process_WM_KEYDOWN
		(
			WPARAM wParam
		);
		#endif

		#if KeyBindingUses_KEY_ID
		// Looks at which keys went down this frame, and queues the text of each one that has a binding.
		static void Maintain(void);
		#endif

	public:
		static int bEcho;
		
	private:
		// Private ctor/dtor; to be called only by static fns of the class:
		KeyBinding
		(
			BindableKey theKey_ToUse,
			SCString* pSCString_ToBind
		);
		// Lets go of the console text the key was bound to.
		~KeyBinding();

		// creates a binding, which adds itself to List_pKeyBindings. The list only holds a pointer and frees nothing:
		// ParseUnbindCommand, UnbindAll and WriteToConfigFile each delete the bindings they remove
		static KeyBinding* Make
		(
			BindableKey theKey_ToUse,
			SCString* pSCString_ToBind
		)
		{
			return new KeyBinding(theKey_ToUse, pSCString_ToBind);
		}

		// Says on the screen that the word given is not a key.
		static void ErrorDontRecogniseKey( SCString* pSCString_Key );

		// Shows this binding on the screen, as the key's name and the text bound to it.
		void ListThis(void) const;
			// used by ListAllBindings()

		// Gives a new string with the name of a key.
		static SCString* MakeStringForKey
		(
			BindableKey theKey
		);

		static bool ParseBindCommand
		(
			BindableKey& theKey_Out,
			ProjChar** ppProjCh_Out,
				// returns where in the input string to continue processing

			ProjChar* pProjCh_In
		);	// returns TRUE if it understands the binding and fills out the output


	private:
		BindableKey theKey;
		SCString* pSCString_ToOutput;

		// Maintain a static list of all of objects of the class:
		static List<KeyBinding*> List_pKeyBindings;

		// A list that ought to be local to Process_WM_KEYDOWN()
		// and the Maintain() functions
		// but has been made static to the class as an optimisation:
		static RefList<SCString> PendingList;
		

	};
		// Should the binding be debounced/undebounced?
		// Should the string appear to be typed?

		// Algorithm for processing?

		// Perhaps should just look at Windows messages for key down,
		// like we should have been doing all along...
#endif /* __cplusplus */

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/
		void CONSBIND_WriteKeyBindingsToConfigFile(void);


/* End of the header ****************************************************/



#endif
