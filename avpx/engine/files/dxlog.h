#ifndef _included_dxlog_h_
#define _included_dxlog_h_

#include "system.h"

#if debug

// Would log a Direct3D error. It opens the log and writes nothing.
void dx_err_log(HRESULT error, int line, char const * file);
// Writes a line to dx_error.log: the line and the file it was found in, and the words.
void dx_str_log(char const * str, int line, char const * file);
// Writes the line and the file it was found in to dx_error.log.
void dx_line_log(int line, char const * file);
// Writes a formatted line to dx_error.log, followed by a blank line.
void dx_strf_log(char const * fmt, ...);

#define LOGDXERR(error) dx_err_log(error,__LINE__,__FILE__)
#define LOGDXSTR(str) dx_str_log(str,__LINE__,__FILE__)
#define LOGDXFMT(args) (dx_line_log(__LINE__,__FILE__),dx_strf_log args)

#else

#define LOGDXERR(error) (void)0
#define LOGDXSTR(str) (void)0
#define LOGDXFMT(args) (void)0

#endif

#endif /* ! _included_dxlog_h_ */
