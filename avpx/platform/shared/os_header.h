// The Windows names a game file uses as plain data (DWORD, BOOL, MAX_PATH ...), so that a file need not include windows.h itself.
// Modified 2026-12-15 for the AvP port: the POSIX side, and AVP_MS_LAYOUT.
#ifndef _os_header_h_
#define _os_header_h_

// A struct that is saved to a file or sent over the network keeps Microsoft's layout on every compiler, so the same bytes mean the same thing
// on every machine. It is written right after the struct keyword: struct AVP_MS_LAYOUT Name { ... }. gcc's default layout differs from
// Microsoft's for a bit-field that follows one of another type, and for a double or a long long inside a struct on a 32-bit build; Microsoft's own
// compiler lays them out this way already, so the macro is empty there. Not a build-wide switch (-mms-bitfields): that would change the C library's
// own structs (struct stat) as the game sees them.
#if defined(__GNUC__)
	#define AVP_MS_LAYOUT __attribute__((ms_struct))
#else
	#define AVP_MS_LAYOUT
#endif

#ifdef _WIN32
	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif

	#ifndef NOMINMAX
		#define NOMINMAX
	#endif

	#include <windows.h>
	#include <mmsystem.h>
#else
	// Microsoft's text functions, with Microsoft's answers, where the C library has none (Modified 2026-12-15 for the AvP port)
	#include "platform_text.h"

	// Linux and the other POSIX systems: the same names, from avpx/platform/linux/include/windows.h. It is a stand-in for the time being (see
	// avpx/platform/linux/POC-SHIMS.md): each name in it goes when the use of it moves behind a platform_*.h function.
	#include <windows.h>

	// The flags avp_MessageBox is given, with Windows' values (they are passed on as plain numbers)
	#ifndef MB_OK
		#define MB_OK 0x00000000L
	#endif

	#ifndef MB_SYSTEMMODAL
		#define MB_SYSTEMMODAL 0x00001000L
	#endif
#endif

#ifdef _XBOX
	#include <xtl.h>
#endif

#endif
