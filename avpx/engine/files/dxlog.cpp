// AvP port by Barry Duncan.
// Modified 2026-11-04 for the AvP port:
//   a failed assert in a run says so and ends it, because nobody is there to press a key
#include "3dc.h"

#if debug

#include "ourasert.h"
#include "hudson.h"
#include "dxlog.h"
#include "debuglog.h"

/*
 * D3DAppErrorToString
 */
static char* D3DAppErrorToString(HRESULT error)
{
	return "D3DAppErrorToString function in Dxlog.c";
}

// The name of the file the assert and error lines go in, dx_error.log.
static const char *LOGFILE_NAME = "dx_error.log";

// The open dx_error.log, or none until the first line.
static LOGFILE *dxlog = 0;
// True once an assert has fired and closed the log, after which nothing is written.
static bool closed_once = false;

// In a debug build, stops in the debugger as the game ends. Defined in winmain.cpp.
extern void exit_break_point_function();

// Would log a Direct3D error. It opens the log and writes nothing.
void dx_err_log(HRESULT error, int line, char const * file)
{
	if (closed_once)
		return;
	
	if (!dxlog)
		dxlog = lfopen(LOGFILE_NAME);

//	lfprintf(dxlog,"Line %d of %s:\n%s\n\n",line,file,D3DAppErrorToString(error));
}

// Writes a line to dx_error.log: the line and the file it was found in, and the words.
void dx_str_log(char const * str, int line, char const * file)
{
	if (closed_once)
		return;

	if (!dxlog)
		dxlog = lfopen(LOGFILE_NAME);

	lfprintf(dxlog, "Line %d of %s:\n%s\n\n", line, file, str);
}

// Writes the line and the file it was found in to dx_error.log.
void dx_line_log(int line, char const * file)
{
	if (closed_once)
		return;

	if (!dxlog)
		dxlog = lfopen(LOGFILE_NAME);

	lfprintf(dxlog, "Line %d of %s:\n", line, file);
}

// Writes a formatted line to dx_error.log, followed by a blank line.
void dx_strf_log(char const * fmt, ... )
{
	if (closed_once)
		return;

	if (!dxlog) dxlog = lfopen(LOGFILE_NAME);
	{
		va_list ap;
		va_start(ap, fmt);
		vlfprintf(dxlog,fmt,ap);
		va_end(ap);
	}
	lfputs(dxlog,"\n\n");
}

// Closes dx_error.log if it is open.
void dx_log_close()
{
	if (dxlog)
		lfclose(dxlog);
}

#undef exit
// A global assert failed: writes the line, file and condition to dx_error.log, prints them, waits for a key, shuts the game down and ends it with 0xffff. A Hudson run is told first and ends without waiting.
int GlobalAssertFired(char * Filename, int LineNum,char * Condition)
{
	exit_break_point_function();

	if (closed_once)
		return 0;

	if (!dxlog) 
		dxlog = lfopen(LOGFILE_NAME);

	Hudson_StopIfAnAssertFailed(Filename, LineNum, Condition);

	lfprintf(dxlog, "Line %d of %s:\nGAF: %s\n", LineNum, Filename, Condition);
	lfclose(dxlog);
	closed_once = true;
	textprint("Line %d of %s:\nGAF: %s\n", LineNum, Filename, Condition);
	WaitForReturn();

	ExitSystem();
	exit(0xffff);
}

// A local assert failed: does what GlobalAssertFired does, and ends with 0xfffe.
int LocalAssertFired(char * Filename, int LineNum,char * Condition)
{
	exit_break_point_function();

	if (closed_once)
		return 0;

	if (!dxlog)
		dxlog = lfopen(LOGFILE_NAME);

	Hudson_StopIfAnAssertFailed(Filename, LineNum, Condition);

	lfprintf(dxlog, "Line %d of %s:\nLAF: %s\n", LineNum, Filename, Condition);
	lfclose(dxlog);
	closed_once = true;
	textprint("Line %d of %s:\nLAF: %s\n", LineNum, Filename, Condition);
	WaitForReturn();

	ExitSystem();
	exit(0xfffe);
}

// The game is leaving through an exit call: writes the line, the file and the code to dx_error.log, closes it and ends the game with that code.
void ExitFired(char* Filename, int LineNum, int ExitCode)
{
	exit_break_point_function();

	if (closed_once)
		return;

	if (!dxlog)
		dxlog = lfopen(LOGFILE_NAME);

	lfprintf(dxlog, "Line %d of %s:\nExit: %x\n", LineNum, Filename, ExitCode);
	lfclose(dxlog);
	closed_once = true;

	exit(ExitCode);
}

#endif
