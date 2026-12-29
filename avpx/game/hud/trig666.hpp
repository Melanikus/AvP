/*
	
	trig666.hpp

*/

#ifndef _trig666
#define _trig666 1

	#ifndef _daemon
	#include "daemon.h"
	#endif

/* Version settings *****************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	class TriggerDaemon : public Daemon
	{
	public:
		// Makes the daemon, on or off as fActive says.
		TriggerDaemon
		(
			bool fActive
		);
		// Does nothing of its own.
		~TriggerDaemon();
		// What happens when the daemon goes off; each kind gives its own.
		virtual void Triggered(void) = 0;
			// called by the daemon's activity whenever the daemon decides to
			// trigger it.
	private:
	};

	// A daemon which fires at regular intervals (potentially more than once per frame)
	class PulsingTriggerDaemon : public TriggerDaemon
	{
	public:
		// Makes the daemon with its period in seconds (above 0), on or off.
		PulsingTriggerDaemon
		(
			bool fActive,
			int FixP_Period // interval between triggers in seconds
		);

		// Does nothing of its own.
		~PulsingTriggerDaemon();

		// Uses up the frame's time: each time a whole period has gone it goes off, and what is left of the frame is counted towards the next.
		ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT);
			// never causes callback hooks to fire

		// Sets the time until the next time it goes off (above 0), without changing the period.
		void SetFuse_FixP
		(
			int FixP_Fuse // time until it next triggers; doesn't change the period
		);

		// void Triggered(void) remains pure virtual
	private:
		int FixP_Period_Val;
		int FixP_TimeToNextPulse;
	};

	// A countdown daemon which DESTROYS ITSELF after it triggers
	class CountdownDaemon : public TriggerDaemon
	{
	public:
		// Makes the daemon with the time until it goes off, on or off.
		CountdownDaemon
		(
			bool fActive,
			int FixP_Fuse // time until it triggers
		);

		// Does nothing of its own.
		~CountdownDaemon();

		// Counts down by the frame's time; when the time is up it goes off and deletes itself.
		ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT);
			// never causes callback hooks to fire
		
		// Sets the time until it goes off.
		void SetFuse_FixP
		(
			int FixP_Fuse // time until it triggers
		);

		// void Triggered(void) remains pure virtual
	private:
		int FixP_TimeRemaining;
	};

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
