#ifndef _os_header_h_
#define _os_header_h_

#ifdef _WIN32
	#define WIN32_LEAN_AND_MEAN
	#define NOMINMAX

	#include <windows.h>
	#include <mmsystem.h>
#else
	// Microsoft's text functions, with Microsoft's answers, where the C library has none (Modified 2026-12-15 for the AvP port)
	#include "platform_text.h"
#endif

#ifdef _XBOX
	#include <xtl.h>
#endif

#endif
