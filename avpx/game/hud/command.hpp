/*
	
	command.hpp

	An object for encapsulating requests; see pp233-242 of
 	"Design Patterns"

*/

#ifndef _command
#define _command 1

	#ifndef _refobj
	#include "refobj.hpp"
	#endif

/* Version settings *****************************************************/

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	class Command : public RefCountObject
	{
	public:
		// Does what the command does, and says whether it was done successfully; every kind of command has its own.
		virtual bool Execute(void) = 0;
			// return value is "was command completed successfully?"

	protected:
		// Empty constructor:
		Command() : RefCountObject() {}
		
	protected:
		// Protected destructor; Release() is the only method allowed to 
		// delete it...
		virtual ~Command()
		{
		 	// empty
		}
	};
	
/* Exported globals *****************************************************/

/* Function prototypes **************************************************/



/* End of the header ****************************************************/

#endif
