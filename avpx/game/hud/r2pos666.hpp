/*
	
	r2pos666.hpp

*/

#ifndef _r2pos666
#define _r2pos666 1

	#ifndef _r2base
	#include "r2base.h"
	#endif

	#ifndef _daemon
	#include "daemon.h"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	class R2PosDaemon : public Daemon
	{
	public:
		// Makes the daemon with its starting place, on or off.
		R2PosDaemon
		(
			r2pos R2Pos_Int_Initial,
			bool bActive
		);

		// Does nothing.
		~R2PosDaemon()
		{
			// empty
		}

		// Gives the place as whole numbers.
		r2pos GetPos_Int(void) const;
		// Gives the place in fixed point.
		r2pos GetPos_FixP(void) const;

		// Sets the place from whole numbers, and the fixed-point one to match.
		void SetPos_Int(const r2pos &R2Pos_Int_New );
		// Sets the place in fixed point, and the whole numbers to match.
		void SetPos_FixP(const r2pos &R2Pos_FixP_New );

		// Activity remains pure virtual...

	private:
		r2pos R2Pos_Int_Current;
		r2pos R2Pos_FixP_Current;

	};
	// Inline methods:
		inline r2pos R2PosDaemon::GetPos_Int(void) const
		{
			return R2Pos_Int_Current;
		}
		// Gives the place in fixed point.
		inline r2pos R2PosDaemon::GetPos_FixP(void) const
		{
			return R2Pos_FixP_Current;
		}		

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
