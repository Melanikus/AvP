/*
	
	coordstr.hpp

*/

#ifndef coordstr
#define coordstr 1

	#ifndef _daemon
	#include "daemon.h"
	#endif

/* Type definitions *****************************************************/

	// A whole-number coordinate (such as a gadget's place on the screen) that a daemon moves by a strategy while it is active: each frame its Activity changes the coordinate. The ones below move it at a speed, back and forth between two places, or towards a target.
	class CoordinateWithStrategy : public Daemon
	{
		public:
			// Makes the coordinate with its starting value, and active or not as fActive says.
			CoordinateWithStrategy
			(
				int Int_InitialCoord,
				bool fActive
			);

			// Takes the coordinate's daemon out of the list of active daemons, through the Daemon destructor.
			virtual ~CoordinateWithStrategy();

			// Gives the coordinate as a whole number.
			int GetCoord_Int(void);
			// Sets the coordinate to a new whole number.
			virtual void SetCoord_Int(int Int_NewCoord);

			// What the coordinate does each frame while it is active; each kind of coordinate gives its own.
			virtual ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT) = 0;
				// the strategy to run when active...

		protected:
			int Int_CurrentCoord_Val;
	};

	// A coordinate that also has a place and a speed in fixed point, so that it can move by less than a whole number in a frame: the whole number is the place rounded.
	class CoordinateWithVelocity : public CoordinateWithStrategy
	{
		protected:
			// Moves the place by the speed times the time FixP_Time, and updates the whole-number coordinate from it.
			void ApplyVelocity(int FixP_Time);
			int FixP_Velocity_Val;
			int FixP_Position_Val;
			
		public:
			// Makes the coordinate with its starting whole number, its speed in fixed point, and active or not.
			CoordinateWithVelocity
			(
				int Int_InitialCoord,
				int FixP_Velocity,
				bool fActive
			);

			// Does nothing of its own; the base classes' destructors do the work.
			virtual ~CoordinateWithVelocity();

			// Sets the coordinate to a whole number, and the fixed-point place to match.
			virtual void SetCoord_Int(int Int_NewCoord);
			// Sets the fixed-point place, and the whole-number coordinate to match.
			virtual void SetCoord_FixP(int FixP_NewCoord);

			// Sets the speed, in fixed point.
			void SetVelocity_FixP(int FixP_NewVelocity);

			// What the coordinate does each frame while it is active; each kind gives its own.
			virtual ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT) = 0;

			// Gives the place in fixed point.
			int GetCoord_FixP(void) {return FixP_Position_Val;}
			// Gives the whole-number coordinate rounded up when the place has a fraction.
			int GetCoord_Int_RoundedUp(void);

	};

	// A coordinate that moves between two places (a start and a second one) at a speed.
	class PulsingCoordinate : public CoordinateWithVelocity
	{
		public:
			// Makes the coordinate with its starting whole number, the second place, the speed and active or not.
			PulsingCoordinate
			(
				int Int_InitialCoord,
				int Int_SecondCoord,
				int FixP_Velocity,
				bool fActive
			);

			// Does nothing of its own.
			virtual ~PulsingCoordinate();

			// What the coordinate does each frame while it is active; the two kinds below give theirs.
			virtual ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT) = 0;

		protected:
			int Int_Target0_Val;
			int FixP_Target0_Val;

			int Int_Target1_Val;
			int FixP_Target1_Val;
	};

	// A pulsing coordinate that goes from the first place to the second once and stops there.
	class AcyclicPulsingCoordinate : public PulsingCoordinate
	{
		public:
			// Makes the coordinate with its two places, its speed and active or not.
			AcyclicPulsingCoordinate
			(
				int Int_InitialCoord,
				int Int_SecondCoord,
				int FixP_Velocity,
				bool fActive
			);

			// Does nothing of its own.
			virtual ~AcyclicPulsingCoordinate();

			// Moves the coordinate for the frame, and stops it when it has reached the second place.
			virtual ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT);
				// base class activity; derived classes should call this
	};

	// A pulsing coordinate that goes from one place to the other and back again for as long as it is active.
	class CyclicPulsingCoordinate : public PulsingCoordinate
	{
		public:
			// Makes the coordinate with its two places, its speed and active or not.
			CyclicPulsingCoordinate
			(
				int Int_InitialCoord,
				int Int_SecondCoord,
				int FixP_Velocity,
				bool fActive
			);

			// Does nothing of its own.
			virtual ~CyclicPulsingCoordinate();

			// Moves the coordinate for the frame, and turns it round at each of the two places.
			ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT);
		private:
			bool fGoingForSecondCoord;
	};

	// A coordinate with a target that it homes in on: its speed is set so that it would get there in a fixed time.
	class HomingCoordinate : public CoordinateWithVelocity
	{
		protected:
			int Int_TargetCoord_Val;
			int FixP_TargetCoord_Val;

			int FixP_IdealVelocity_Val;

		public:
			// Makes the coordinate with its starting value and its target, with no speed yet.
			HomingCoordinate
			(
				int Int_InitialCoord,
				int Int_TargetCoord
			);

			// Gives the target as a whole number.
			int GetTarget_Int(void) const;

			// Sets the coordinate to a whole number, and active only if that is not the target.
			void SetCoord_Int(int Int_NewCoord);
			// Sets the coordinate's fixed-point place, and active only if the whole number is not the target.
			void SetCoord_FixP(int FixP_NewCoord);
	};

		// Inline fns:
		inline int HomingCoordinate::GetTarget_Int(void) const {return Int_TargetCoord_Val;}



	// A homing coordinate that moves to its target once and stops there.
	class AcyclicHomingCoordinate : public HomingCoordinate
	{
		public:
			// Makes the coordinate with its starting value and its target.
			AcyclicHomingCoordinate
			(
				int Int_InitialCoord,
				int Int_TargetCoord
			);

			// Moves the coordinate towards its target for the frame, and stops it when the target is within what this frame's speed would cover.
			virtual ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT);

			// Sets a new target, works out the speed to home in on it, and makes the coordinate active when it is not already there.
			void SetTarget_Int
			(
				int Int_TargetCoord
			);
	};

	// A coordinate that homes in on a target between a smallest and a largest value, going round the other way when that is shorter. Nothing makes one.
	class CyclicHomingCoordinate : public CoordinateWithStrategy
	{
		public:
			// Declared with the coordinate's start, its target and its smallest and largest value; nothing defines it.
			CyclicHomingCoordinate
			(
				int Int_InitialCoord,
				int Int_TargetCoord,
				int Int_MinVal,
				int Int_MaxVal
			);

			// Declared to set a new target; nothing defines it.
			void SetTarget_Int
			(
				int Int_TargetCoord
			);
			
		private:
			int Int_TargetCoord_Val;
	};

	// A coordinate that moves towards a target at a fixed speed (never negative) and stops there.
	class AcyclicFixedSpeedHoming : public CoordinateWithVelocity
	{
	public:
		// Makes the coordinate with its starting value, its target and its speed, active when it is not at the target.
		AcyclicFixedSpeedHoming
		(
			int Int_InitialCoord,
			int Int_TargetCoord,
			int FixP_Speed
				// must be >= zero
		);
		// Does nothing of its own.
		~AcyclicFixedSpeedHoming();

		// Moves the coordinate towards its target at the fixed speed for the frame, and stops it when the target is within what the frame's move covers.
		virtual ACTIVITY_RETURN_TYPE Activity(ACTIVITY_INPUT);

		// Gives the target as a whole number.
		int GetTarget_Int(void) const;

		// Sets a new target as a whole number, turns the speed towards it, and makes the coordinate active when it is not already there.
		void SetTarget_Int
		(
			int Int_TargetCoord
		);
		// Sets a new target in fixed point, turns the speed towards it, and makes the coordinate active when it is not already there.
		void SetTarget_FixP
		(
			int FixP_TargetCoord
		);

		// Sets the speed, which must not be negative, keeping its direction towards the target.
		void SetSpeed_FixP
		(
			int FixP_Speed
				// must be >= zero
		);

	protected:
		int Int_TargetCoord_Val;
		int FixP_TargetCoord_Val;

		int FixP_Speed_Val;
		
	};
		// Gives the target as a whole number.
		inline int AcyclicFixedSpeedHoming::GetTarget_Int(void) const {return Int_TargetCoord_Val;}

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/


/* End of the header ****************************************************/

#endif
