// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   the log lines not yet written are kept in a list that cleans up after itself (the old list could lose
//   memory, and two copies of a log could share it by mistake); the fallback log text is written with a size limit

#ifndef _included_debuglog_hpp_
#define _included_debuglog_hpp_

#include <string>
#include <vector>
//#include <stdio.h>
#include "utilities.h"
#include "debuglog.h"
#include "list_tem.hpp"

/*	Changed 27/1/98 by DHM:
	-----------------------
	
	Made LogFile derived from R_DumpContext rather than being a base class.

	This is in order to give a clean interface for debug dumps to e.g. the
	screen, with the same interface as to a log file.  This base class will
	perform an analagous role to the class CDumpContext in the Microsoft
	Foundation Class library.

	The virtual functions dputs(), dprintf() and vdprintf() will eventually replace
	lputs(), lprintf() and vlprintf().

	For the moment I've copied and pasted the implementations of both.  I would prefer
	in the short term to make one call the other, but this isn't easy with variable
	arguments.  In the long term I want to eliminate the l* functions (lputs() etc)
	but can't because of heritage code (and heritage libraries).
*/

	#ifndef _dump_context_hpp
		#include "dump_context.hpp"
	#endif

// A log file that writes through the save folder. A line goes in at once; when the file cannot be opened the lines wait and are written as soon as it can be, or when the log is let go of.
struct LogFile : public R_DumpContext
{
private:
	char * fname;
	std::vector<std::string> unwritten;
	int ever_written;
	// Writes the lines that were waiting to the open file, and forgets them.
	void FlushOut(FILE * fp);

public:
	LogFile(char const * const _fname);   // makes a log: empties the file of this name in the save folder, or in the TEMP folder
	// Writes any lines still waiting, trying ten times a tenth of a second apart, and lets go of the file's name.
	virtual ~LogFile();
	LogFile & operator = (LogFile const & l);
	// Copies a log: its name, its waiting lines and whether it ever wrote.
	LogFile(LogFile const & l);

	// {{{ Virtual dump implementations:
	inline int dputs(char const * const buf)
	{
		if (!fname) return EOF;
		FILE * fp = avp_open_userfile(fname, "a");
		if (!fp)
		{
			if (!ever_written) return EOF;
			unwritten.push_back(buf);
			return 0;
		}
		if (unwritten.size()) FlushOut(fp);
		ever_written = 1;
		int rv = fputs(buf,fp);
		fclose(fp);
		return rv;
	}

	// Writes a formatted line to the log: a dump function of R_DumpContext.
	inline int dprintf(char const * format, ... )
	{
		if (!fname) return -1;
		FILE * fp = avp_open_userfile(fname, "a");
		if (!fp && !ever_written) return -1;
		va_list ap;
		va_start(ap, format);
		int rv;
		if (fp)
		{
			if (unwritten.size()) FlushOut(fp);
			rv = vfprintf(fp,format,ap);
			ever_written = 1;
		}
		else
		{
			char buf[4096];
			rv = _vsnprintf(buf,sizeof(buf)-1,format,ap);
			buf[sizeof(buf)-1] = '\0';
			unwritten.push_back(buf);
		}
		va_end(ap);
		if (fp) fclose(fp);
		return rv;
	}

	// Writes a formatted line, with the arguments as a list, to the log: a dump function of R_DumpContext.
	inline int vdprintf(char const * format, va_list ap)
	{
		if (!fname) return -1;
		FILE * fp = avp_open_userfile(fname, "a");
		if (!fp && !ever_written) return -1;

		int rv;
		if (fp)
		{
			if (unwritten.size()) FlushOut(fp);
			rv = vfprintf(fp,format,ap);
			ever_written = 1;
			fclose(fp);
		}
		else
		{
			char buf[4096];
			rv = _vsnprintf(buf,sizeof(buf)-1,format,ap);
			buf[sizeof(buf)-1] = '\0';
			unwritten.push_back(buf);
		}
		return rv;
	}
	// }}}

	// {{{ Deprecated logging functions:
	inline int lputs(char const * const buf)
	{
		return dputs(buf);
	}

	// Older name: writes a formatted line to the log.
	inline int lprintf(char const * format, ... )
	{
		if (!fname) return -1;
		FILE * fp = avp_open_userfile(fname, "a");
		if (!fp && !ever_written) return -1;
		va_list ap;
		va_start(ap, format);
		int rv;
		if (fp)
		{
			if (unwritten.size()) FlushOut(fp);
			rv = vfprintf(fp,format,ap);
			ever_written = 1;
		}
		else
		{
			char buf[4096];
			rv = _vsnprintf(buf,sizeof(buf)-1,format,ap);
			buf[sizeof(buf)-1] = '\0';
			unwritten.push_back(buf);
		}
		va_end(ap);
		if (fp) fclose(fp);
		return rv;
	}

	// Older name: writes a formatted line, with the arguments as a list, to the log.
	inline int vlprintf(char const * format, va_list ap)
	{
		if (!fname) return -1;
		FILE * fp = avp_open_userfile(fname, "a");
		if (!fp && !ever_written) return -1;

		int rv;
		if (fp)
		{
			if (unwritten.size()) FlushOut(fp);
			rv = vfprintf(fp,format,ap);
			ever_written = 1;
			fclose(fp);
		}
		else
		{
			char buf[4096];
			rv = _vsnprintf(buf,sizeof(buf)-1,format,ap);
			buf[sizeof(buf)-1] = '\0';
			unwritten.push_back(buf);
		}
		return rv;
	}
	// }}}

};

#endif // ! _included_debuglog_hpp_
