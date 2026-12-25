#ifndef _included_debuglog_h_
#define _included_debuglog_h_

#include <stdarg.h>

// A log file that writes through the save folder. A line goes in at once; when the file cannot be opened the lines wait and are written as soon as it can be, or when the log is let go of.
typedef struct LogFile LOGFILE;

// Writes a formatted line, with the arguments as a list, to a log file.
int vlfprintf(LOGFILE * lfp, char const * format, va_list args );

// Writes a formatted line to a log file.
int lfprintf(LOGFILE * lfp, char const * format, ... );

// Writes text to a log file.
int lfputs(LOGFILE * lfp, char const * str);

// Opens a log file of this name in the save folder, and gives it, or none.
LOGFILE * lfopen(char const * fname);

// Closes a log file and lets it go.
void lfclose(LOGFILE * lfp);

#endif /* ! _included_debuglog_h_ */
