// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   the log lines not yet written are kept in a list that cleans up after itself

#include <string.h>
#include <stdlib.h>
#include "os_header.h"
#include "debuglog.hpp"
#include "platform_time.h"

// Makes a log: empties the file of this name in the save folder, or, if that cannot be done, in the TEMP folder. Where there is no Windows it opens nothing and keeps no name, so nothing is written.
LogFile::LogFile(char const * const _fname) : fname(0) , ever_written(0)
{
#ifdef _WIN32
	FILE * fp = avp_open_userfile(_fname, "w");
	if (fp)
	{
		fclose(fp);
		fname = new char[strlen(_fname)+1];
		strcpy(fname,_fname);
		return;
	}
	char const * path = getenv("TEMP");
	if (!path) path = getenv("TMP");
	if (!path) return;
	fname = new char[strlen(path)+1+strlen(_fname)+1];
	strcpy(fname,path);
	strncat(fname,"/",1);
	strcat(fname,_fname);
	fp = avp_open_userfile(fname, "w");
	if (fp)
		fclose(fp);
	else
	{
		delete[] fname;
		fname = 0;
	}
#endif
}

// Writes any lines still waiting, trying ten times a tenth of a second apart, and lets go of the file's name.
LogFile::~LogFile()
{
	if (unwritten.size())
	{
		FILE * fp = avp_open_userfile(fname, "a");
		for (int attempt=0; !fp && attempt<10; ++attempt)
		{
			Platform_Sleep(100);
			fp = avp_open_userfile(fname, "a");
		}
		if (fp)
		{
			FlushOut(fp);
			fclose(fp);
		}
	}
	delete[] fname;
}

// Copies a log: its name, its waiting lines and whether it ever wrote, letting go of the name it had.
LogFile & LogFile::operator = (LogFile const & l)
{
	if (&l != this)
	{
		delete[] fname;
		if (l.fname)
		{
			fname = new char[strlen(l.fname)+1];
			strcpy(fname,l.fname);
		}
		else
			fname = 0;
			
		unwritten = l.unwritten;
		ever_written = l.ever_written;
	}
	return *this;
}

// Makes a log: empties the file of this name in the save folder, or, if that cannot be done, in the TEMP folder. Where there is no Windows it opens nothing and keeps no name, so nothing is written.
LogFile::LogFile(LogFile const & l)
: unwritten(l.unwritten)
, ever_written(l.ever_written)
{
	if (l.fname)
	{
		fname = new char[strlen(l.fname)+1];
		strcpy(fname,l.fname);
	}
	else
		fname = 0;
}

// Writes the lines that were waiting to the open file, and forgets them.
void LogFile::FlushOut(FILE * fp)
{
	for (size_t i = 0; i < unwritten.size(); ++i)
	{
		fputs(unwritten[i].c_str(),fp);
	}
	unwritten.clear();
}

// Writes a formatted line, with the arguments as a list, to a log file.
int vlfprintf(LOGFILE * lfp, char const * format, va_list args )
{
	return lfp->vlprintf(format,args);
}

// Writes a formatted line to a log file.
int lfprintf(LOGFILE * lfp, char const * format, ... )
{
	va_list ap;
	va_start(ap, format);
	int rv = lfp->vlprintf(format,ap);
	va_end(ap);
	return rv;
}

// Writes text to a log file.
int lfputs(LOGFILE * lfp, char const * str)
{
	return lfp->lputs(str);
}

// Opens a log file of this name in the save folder, and gives it, or none.
LOGFILE * lfopen(char const * fname)
{
	return new LogFile(fname);
}

// Closes a log file and lets it go.
void lfclose(LOGFILE * lfp)
{
	delete lfp;
}
