/*
	
	daemon.h

*/

#ifndef _daemon
#define _daemon 1

/* Version settings *****************************************************/
	#define SupportCallbackHooks	FALSE

	#define IndividualTiming		FALSE
		/*
			Should daemons get individually passed a time to run for,
			or do they all share the same timing information?
		*/
/* Constants  ***********************************************************/

/* Macros ***************************************************************/
	#if SupportCallbackHooks
		#define ACTIVITY_RETURN_TYPE	bool

		#define ACTIVITY_RVAL_CHANGE	{return TRUE;}
		#define ACTIVITY_RVAL_NOCHANGE	{return FALSE;}
		#define ACTIVITY_RVAL_BOOL(b)	{return b;}
	#else
		#define ACTIVITY_RETURN_TYPE		void

		#define ACTIVITY_RVAL_CHANGE		{return;}
		#define ACTIVITY_RVAL_NOCHANGE		{return;}
		#define ACTIVITY_RVAL_BOOL(ignore)	{return;}
	#endif

	#if IndividualTiming
		#define ACTIVITY_INPUT			int FixP_Time
	#else
		#define ACTIVITY_INPUT			void
			/* note that int FixP_Time is still available to the activity
			functions, but in the form of a protected member rather than
			an actual parameter
			*/
	#endif

/* Type definitions *****************************************************/
	#ifdef __cplusplus
	class Daemon;

	#if SupportCallbackHooks
	// A hook, only when callback hooks are switched on (they are not), that is called each time its daemon has been active.
	class CallbackHook
	{
		public:
			// What a hook does each time its daemon has been active; each kind of hook gives its own.
			virtual void OnActivity(void) = 0;

			// Makes the hook and puts it on its daemon's list of hooks.
			CallbackHook
			(
				Daemon* p666_New,
				void* pUser_New
			);
			// Takes the hook off its daemon's list of hooks.
			virtual ~CallbackHook();

		// ought to be private:
			CallbackHook* pNxtHook;
			CallbackHook* pPrvHook;
			Daemon* p666_Val; 
			void* pUser_Val;
	};
	#endif // SupportCallbackHooks

	// A small object that is run every frame (its Activity) while it is switched on, from a list of the active ones; DAEMON_Maintain runs them all. The moving coordinates and the typing line's blink are daemons.
	class Daemon
	{
		// Constructors etc:
		public:
			// Makes the daemon and, when fActive is true, switches it on at once.
			Daemon
			(
				bool fActive
			);

			// Switches the daemon off if it is on, and, if it is the one being run just now, lets the loop know it has gone.
			virtual ~Daemon();

		// Per object stuff:
		public:
			// Switches the daemon on: puts it first in the list of active daemons.
			void Start(void);
			// Switches the daemon off: takes it out of the list of active daemons, keeping the loop that is running them from stepping onto it.
			void Stop(void);
			// Switches the daemon on or off as fActive says.
			void SetActive(bool fActive);
			// Says whether the daemon is switched on.
			bool bActive(void) const;

			// What the daemon does each frame while it is on; each kind gives its own.
			virtual ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT) = 0;
				// the strategy to run when active; returns TRUE if linked screen objects/gadgets will
				// need updating
			
			#if SupportCallbackHooks
			// Calls every hook the daemon has, only when callback hooks are switched on.
			void ForceHookActivity(void);
				// a way to call the OnActivity() method for all attached hooks
			#endif

		// Static stuff:
		public:
			static Daemon* p666_FirstActive;
			static Daemon* p666_Iteration_Current;
			static Daemon* p666_Iteration_Next;

			// Runs the Activity of every active daemon, once each, taking care of a daemon being switched off or deleted in the middle of the run.
			static void Maintain(int FixP_Time);

			static int DaemonTimeScale;

		// Private stuff:
		private:
			bool fIsActive_Val;
			Daemon* p666_NextActive;  // only valid if fIsActive
			Daemon* p666_PrevActive;  // only valid if fIsActive

		#if !IndividualTiming
		protected:
			// if all Daemon activity calls share one timing; this is it:
			static int FixP_Time;
		#endif

		#if SupportCallbackHooks
		public: // but probably ought to be private:
			CallbackHook* pFirstHook;
		#endif
	};
	#endif // ifdef __cplusplus

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/
	extern void DAEMON_Init(void);
	// Runs all the active daemons for the frame, with the frame's time scaled by the daemons' own time scale and kept to at most 32768.
	extern void DAEMON_Maintain(void);


/* End of the header ****************************************************/

#endif
