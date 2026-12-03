// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   the log lines not yet written are kept in a list that cleans up after itself

#include "game_clock.h"   // the game's one clock (added 2026-12-03 for the AvP port)
#include <string.h>
#include <stdlib.h>
#include "os_header.h"
#include "debuglog.hpp"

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

LogFile::~LogFile()
{
	if (unwritten.size())
	{
		FILE * fp = avp_open_userfile(fname, "a");
		for (int attempt=0; !fp && attempt<10; ++attempt)
		{
			GameClock_Sleep(100);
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

void LogFile::FlushOut(FILE * fp)
{
	for (size_t i = 0; i < unwritten.size(); ++i)
	{
		fputs(unwritten[i].c_str(),fp);
	}
	unwritten.clear();
}

int vlfprintf(LOGFILE * lfp, char const * format, va_list args )
{
	return lfp->vlprintf(format,args);
}

int lfprintf(LOGFILE * lfp, char const * format, ... )
{
	va_list ap;
	va_start(ap, format);
	int rv = lfp->vlprintf(format,ap);
	va_end(ap);
	return rv;
}

int lfputs(LOGFILE * lfp, char const * str)
{
	return lfp->lputs(str);
}

LOGFILE * lfopen(char const * fname)
{
	return new LogFile(fname);
}

void lfclose(LOGFILE * lfp)
{
	delete lfp;
}
