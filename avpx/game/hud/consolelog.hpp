/* KJL 10:19:41 30/03/98 - ConsoleLog.hpp

	This file handles the mirroring of the console text 
	to a log file.
	
*/
#ifndef ConsoleLog_h_included
#define ConsoleLog_h_included

	// Would copy a line of the console's text to the console's log file when LogConsoleTextToFile is on; all its code is switched off, so it does nothing.
	extern void OutputToConsoleLogfile(char *messagePtr);
	// Would write a bug report with the environment, the player and the target to the console's log file; all its code is switched off, so it does nothing.
	extern void OutputBugReportToConsoleLogfile(char *messagePtr);

#endif
