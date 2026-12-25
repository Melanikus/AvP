
// mousecentreing.cpp: a thread that keeps putting the mouse cursor in the middle of the game's window while it is in front, so a click cannot land outside it.
// WITHOUT IT the cursor could leave the window and click on the desktop. Only for Windows.
#ifdef _WIN32
#include "os_header.h"
#include <process.h>
#include "platform_time.h"

// Whether the game's window is the one in front (win_proj.cpp)
extern bool bActive;
// The window's four edges on the screen (win_proj.cpp keeps them on every move and size)
extern int WinLeftX, WinRightX, WinTopY, WinBotY;

// The mouse thread's handle; 0 when there is none
static HANDLE mouseThreadHandle = 0;
// Set to make the thread end
static volatile bool EndMouseThread = false;
// Whether the thread was started
static bool threadInited = false;

// thread continually moves the mouse cursor to the centre of the window
// so you don't accidently click outside it.
unsigned __stdcall MouseThread(void*)
{
	while (!EndMouseThread)
	{
		Platform_Sleep(10);

		if (!bActive) { 
			continue;
		}

		::SetCursorPos((WinLeftX+WinRightX)>>1,(WinTopY+WinBotY)>>1);
	}
	EndMouseThread = false;
	_endthreadex(0);
	return 0;
}

// Starts the thread that keeps the mouse in the middle of the window
void InitCentreMouseThread()
{
	mouseThreadHandle = reinterpret_cast<HANDLE>(_beginthreadex(NULL, 0, &MouseThread, NULL, 0, NULL));
	threadInited = true;
}

// Tells the thread to end, waits for it and lets its handle go
void FinishCentreMouseThread()
{
	EndMouseThread = true;
	if (threadInited) {
		::WaitForSingleObject(mouseThreadHandle, INFINITE);
		::CloseHandle(mouseThreadHandle);
		threadInited = false;
	}
	mouseThreadHandle = 0;
}

#endif
