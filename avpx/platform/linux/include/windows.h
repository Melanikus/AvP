// windows.h (POSIX stand-in): the Windows names the game still uses outside the renderer, so a Linux build can compile and link the game
// before each use has moved behind a platform_*.h function. Written 2026-12-15 for the AvP port (proof of concept, the first Linux headless).
//
// THIS IS A STAND-IN, NOT THE DESIGN. The design (tools: the platform interface) wants no Windows function under its Windows name outside
// the Windows files; each call here is to move to a platform_*.h function, one step at a time, and its line below then goes. Which names
// are shimmed is in avpx/platform/linux/POC-SHIMS.md. On Windows this folder is not used at all: the Visual Studio project never sees it.
//
// What is here: the Windows TYPES (the sizes of a 32-bit Windows game: on a 32-bit Linux build a DWORD is an unsigned long, as there),
// the constants of the file, thread and error calls, and the declarations of the calls themselves. Their bodies are in
// avpx/platform/linux/os_compat_posix.cpp.

#ifndef POSIX_WINDOWS_H
#define POSIX_WINDOWS_H

// Says that this is the POSIX stand-in, so the few places in the game that need a Linux way of their own can say so
#define AVPX_POSIX_STAND_IN 1

// Windows' start of a program, WinMain, is the game's start here under another name (avpx/platform/linux/platform_start_posix.cpp calls it from main)
#define WinMain AvpxGameMain

#ifdef _WIN32
#error "avpx/platform/linux/include/windows.h is for the POSIX build only: the Windows build must not have this folder on its include path"
#endif

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <wchar.h>

// Files are measured in 64 bits (a 32-bit build needs -D_FILE_OFFSET_BITS=64, so fseeko and the file calls below see the whole file)
static_assert(sizeof(off_t) == 8, "build with -D_FILE_OFFSET_BITS=64: the game's files can pass 2 GB");

// Microsoft's keywords that mean nothing here
#define __cdecl
#define __stdcall
#define __fastcall
#define WINAPI
#define CALLBACK
#define APIENTRY
#define NTAPI
#define PASCAL
#define __forceinline inline __attribute__((always_inline))
#define __declspec(x)
#define FAR
#define NEAR
#define CONST const
#define VOID void
#define IN
#define OUT
#define OPTIONAL
#define UNALIGNED
#define __int64 long long
#define __int32 int
#define __int16 short
#define __int8 char
#define __unaligned
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define _MAX_PATH 260
#define MAX_COMPUTERNAME_LENGTH 15
#define UNLEN 256
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)

// The Windows TYPES. On a 32-bit build `long` is 32 bits, as on Windows, so DWORD and LONG are the same types as there (a `long` and a LONG
// meet in the game's calls). On a 64-bit build `long` is 64 bits, so they are the fixed-size types instead.
#ifdef __LP64__
// A 32-bit number, unsigned (a 64-bit build)
typedef uint32_t DWORD;
// A 32-bit number (a 64-bit build)
typedef int32_t LONG;
// A 32-bit unsigned number (a 64-bit build)
typedef uint32_t ULONG;
#else
// A 32-bit number, unsigned (a 32-bit build, where long is 32 bits as on Windows)
typedef unsigned long DWORD;
// A 32-bit number (a 32-bit build)
typedef long LONG;
// A 32-bit unsigned number (a 32-bit build)
typedef unsigned long ULONG;
#endif
#ifdef __LP64__
// Windows' __time64_t, a time that is 64 bits (custom_maps.cpp keeps a file's time of writing in one). glibc names the type only for a 32-bit system, where time_t is made 64 bits
// with _TIME_BITS=64; on a 64-bit one time_t is 64 bits already and the name is not there.
typedef int64_t __time64_t;
#endif
// A 16-bit unsigned number
typedef uint16_t WORD;
// A byte
typedef uint8_t BYTE;
// A whole number used as true or false
typedef int BOOL;
// An unsigned whole number
typedef unsigned int UINT;
// A whole number
typedef int INT;
// A 16-bit number
typedef short SHORT;
// A 16-bit unsigned number
typedef unsigned short USHORT;
// A floating-point number
typedef float FLOAT;
// A character
typedef char CHAR;
// An unsigned character
typedef unsigned char UCHAR;
// A true or false byte
typedef unsigned char boolean;
// A wide character
typedef wchar_t WCHAR;
// A 64-bit number
typedef long long LONGLONG;
// A 64-bit unsigned number
typedef unsigned long long ULONGLONG;
// A 64-bit number
typedef int64_t INT64;
// A 64-bit unsigned number
typedef uint64_t UINT64;
// A 32-bit number
typedef int32_t INT32;
// A 32-bit unsigned number
typedef uint32_t UINT32;
// A 16-bit number
typedef int16_t INT16;
// A 16-bit unsigned number
typedef uint16_t UINT16;
// An 8-bit number
typedef int8_t INT8;
// An 8-bit unsigned number
typedef uint8_t UINT8;
// Handles and pointers: every kind of Windows handle is a plain pointer here
typedef void *PVOID, *LPVOID, *HANDLE, *HWND, *HINSTANCE, *HMODULE, *HDC, *HBITMAP, *HFONT, *HCURSOR, *HICON, *HKEY, *HMONITOR, *HGLOBAL, *HLOCAL;
// A pointer to something that is not changed
typedef const void *LPCVOID;
// The answer of a call: a 32-bit number
typedef int32_t HRESULT;
// A pointer to text
typedef char *LPSTR, *PSTR;
// A pointer to text that is not changed
typedef const char *LPCSTR, *PCSTR;
// A pointer to wide text
typedef WCHAR *LPWSTR, *PWSTR;
// A pointer to wide text that is not changed
typedef const WCHAR *LPCWSTR, *PCWSTR;
// A character of text
typedef char TCHAR;
// A pointer to text
typedef char *LPTSTR;
// A pointer to text that is not changed
typedef const char *LPCTSTR;
// Numbers the size of a pointer, signed
typedef intptr_t LPARAM, LRESULT, LONG_PTR, INT_PTR, SSIZE_T;
// Numbers the size of a pointer, unsigned
typedef uintptr_t WPARAM, ULONG_PTR, DWORD_PTR, UINT_PTR, SIZE_T;
// Pointers to a 32-bit unsigned number
typedef DWORD *LPDWORD, *PDWORD;
// Pointers to a byte
typedef BYTE *LPBYTE, *PBYTE;
// Pointers to a true or false number
typedef BOOL *LPBOOL, *PBOOL;
// Pointers to a 32-bit number
typedef LONG *PLONG, *LPLONG;
// A pointer to a 16-bit number
typedef WORD *LPWORD;
// A locale number
typedef DWORD LCID;
// A language number
typedef WORD LANGID;
// An atom number
typedef WORD ATOM;

// A 64-bit number that can also be read as a low and a high half
typedef union _LARGE_INTEGER
{
	// The two halves of the number above
	struct { DWORD LowPart; LONG HighPart; };
	LONGLONG QuadPart;
// The names of the 64-bit number and its pointer
} LARGE_INTEGER, *PLARGE_INTEGER;

// An unsigned 64-bit number that can also be read as a low and a high half
typedef union _ULARGE_INTEGER
{
	// The two halves of the number above
	struct { DWORD LowPart; DWORD HighPart; };
	ULONGLONG QuadPart;
// The names of the unsigned 64-bit number and its pointer
} ULARGE_INTEGER, *PULARGE_INTEGER;

// A rectangle: its left, top, right and bottom
typedef struct _RECT { LONG left, top, right, bottom; } RECT, *LPRECT;
// A point: x and y
typedef struct _POINT { LONG x, y; } POINT, *LPPOINT;
// A size: width and height
typedef struct _SIZE { LONG cx, cy; } SIZE;
// A time as Windows keeps files': 100-nanosecond steps since 1601, in two halves
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME, *LPFILETIME;
// A date and time in parts
typedef struct _SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME, *LPSYSTEMTIME;
// A 16-byte id
typedef struct _GUID { uint32_t Data1; uint16_t Data2, Data3; uint8_t Data4[8]; } GUID;
// The security record of a Windows call (never looked at here)
typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; void *lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;
// The record of a Windows overlapped call (never used here)
typedef struct _OVERLAPPED { ULONG_PTR Internal, InternalHigh; DWORD Offset, OffsetHigh; HANDLE hEvent; } OVERLAPPED, *LPOVERLAPPED;
// A Windows message: window, number, two parameters, time and place
typedef struct tagMSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;

// What a folder search finds: the file's attributes, times, size and name
typedef struct _WIN32_FIND_DATAA
{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
	CHAR cFileName[MAX_PATH];
	CHAR cAlternateFileName[14];
// The names of that record
} WIN32_FIND_DATAA, WIN32_FIND_DATA, *LPWIN32_FIND_DATAA, *LPWIN32_FIND_DATA;

// What GetFileAttributesEx gives: attributes, times and size
typedef struct _WIN32_FILE_ATTRIBUTE_DATA
{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow;
// The names of that record
} WIN32_FILE_ATTRIBUTE_DATA, *LPWIN32_FILE_ATTRIBUTE_DATA;

// What GetFileInformationByHandle gives: attributes, times, size, links and index
typedef struct _BY_HANDLE_FILE_INFORMATION
{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD dwVolumeSerialNumber, nFileSizeHigh, nFileSizeLow, nNumberOfLinks, nFileIndexHigh, nFileIndexLow;
// The names of that record
} BY_HANDLE_FILE_INFORMATION, *LPBY_HANDLE_FILE_INFORMATION;

// A critical section is a recursive lock, as on Windows. Its room is private to avpx/platform/linux/os_compat_posix.cpp.
typedef struct _CRITICAL_SECTION { void *room[8]; } CRITICAL_SECTION, *LPCRITICAL_SECTION;

// File calls: constants
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define GENERIC_EXECUTE 0x20000000UL
#define GENERIC_ALL 0x10000000UL
#define FILE_READ_DATA 0x0001
#define FILE_WRITE_DATA 0x0002
#define FILE_APPEND_DATA 0x0004
#define FILE_READ_EA 0x0008
#define FILE_WRITE_EA 0x0010
#define FILE_READ_ATTRIBUTES 0x0080
#define FILE_WRITE_ATTRIBUTES 0x0100
#define FILE_LIST_DIRECTORY 0x0001
#define DELETE 0x00010000L
#define READ_CONTROL 0x00020000L
#define SYNCHRONIZE 0x00100000L
#define FILE_ALL_ACCESS 0x1F01FFL
#define FILE_SHARE_READ 0x00000001
#define FILE_SHARE_WRITE 0x00000002
#define FILE_SHARE_DELETE 0x00000004
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_ATTRIBUTE_READONLY 0x00000001
#define FILE_ATTRIBUTE_HIDDEN 0x00000002
#define FILE_ATTRIBUTE_SYSTEM 0x00000004
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010
#define FILE_ATTRIBUTE_ARCHIVE 0x00000020
#define FILE_ATTRIBUTE_NORMAL 0x00000080
#define FILE_ATTRIBUTE_REPARSE_POINT 0x00000400
#define FILE_FLAG_WRITE_THROUGH 0x80000000UL
#define FILE_FLAG_OVERLAPPED 0x40000000
#define FILE_FLAG_RANDOM_ACCESS 0x10000000
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000
#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000
#define FILE_FLAG_BACKUP_SEMANTICS 0x02000000
#define FILE_FLAG_POSIX_SEMANTICS 0x01000000
#define FILE_FLAG_OPEN_REPARSE_POINT 0x00200000
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_FILE_SIZE ((DWORD)0xFFFFFFFF)
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define FILE_TYPE_UNKNOWN 0x0000
#define FILE_TYPE_DISK 0x0001
#define FILE_TYPE_CHAR 0x0002
#define FILE_TYPE_PIPE 0x0003
// The one kind of information GetFileAttributesEx can give
typedef enum _GET_FILEEX_INFO_LEVELS { GetFileExInfoStandard, GetFileExMaxInfoLevel } GET_FILEEX_INFO_LEVELS;

// Errors
#define ERROR_SUCCESS 0L
#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_PATH_NOT_FOUND 3L
#define ERROR_ACCESS_DENIED 5L
#define ERROR_INVALID_HANDLE 6L
#define ERROR_NOT_ENOUGH_MEMORY 8L
#define ERROR_NO_MORE_FILES 18L
#define ERROR_SHARING_VIOLATION 32L
#define ERROR_FILE_EXISTS 80L
#define ERROR_INVALID_PARAMETER 87L
#define ERROR_INSUFFICIENT_BUFFER 122L
#define ERROR_NO_UNICODE_TRANSLATION 1113L
#define ERROR_BUFFER_OVERFLOW 111L
#define ERROR_MOD_NOT_FOUND 126L
#define ERROR_ENVVAR_NOT_FOUND 203L
#define ERROR_ALREADY_EXISTS 183L
#define ERROR_FILE_TOO_LARGE 223L
#define ERROR_WINHTTP_TIMEOUT 12002L
#define ERROR_WINHTTP_SECURE_FAILURE 12175L

// HRESULTs
#define S_OK ((HRESULT)0)
#define S_FALSE ((HRESULT)1)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define E_INVALIDARG ((HRESULT)0x80070057L)
#define E_NOTIMPL ((HRESULT)0x80004001L)
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)

// Waits
#define INFINITE 0xFFFFFFFFUL
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258L
#define WAIT_FAILED ((DWORD)0xFFFFFFFF)

// Calls
extern DWORD GetLastError();
// Sets this thread's last error
extern void SetLastError(DWORD error);

// Windows' CreateFileA (the name is the shim's own; see the #define below)
extern HANDLE PosixShim_CreateFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags, HANDLE templateFile);
// The same for a wide path
extern HANDLE PosixShim_CreateFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags, HANDLE templateFile);
#define CreateFile CreateFileA
// Windows' ReadFile
extern BOOL PosixShim_ReadFile(HANDLE file, LPVOID into, DWORD bytes, LPDWORD got, LPOVERLAPPED overlapped);
// Windows' WriteFile
extern BOOL PosixShim_WriteFile(HANDLE file, LPCVOID from, DWORD bytes, LPDWORD written, LPOVERLAPPED overlapped);
// Windows' CloseHandle: lets any handle go
extern BOOL CloseHandle(HANDLE handle);
// Windows' GetFileSize
extern DWORD GetFileSize(HANDLE file, LPDWORD high);
// Windows' GetFileSizeEx
extern BOOL GetFileSizeEx(HANDLE file, PLARGE_INTEGER size);
// Windows' SetFilePointer
extern DWORD SetFilePointer(HANDLE file, LONG low, PLONG high, DWORD method);
// Windows' SetFilePointerEx
extern BOOL SetFilePointerEx(HANDLE file, LARGE_INTEGER distance, PLARGE_INTEGER newPlace, DWORD method);
// Windows' SetEndOfFile
extern BOOL SetEndOfFile(HANDLE file);
// Windows' FlushFileBuffers
extern BOOL FlushFileBuffers(HANDLE file);
// Windows' GetFileType
extern DWORD GetFileType(HANDLE file);
// Windows' GetFileInformationByHandle
extern BOOL GetFileInformationByHandle(HANDLE file, LPBY_HANDLE_FILE_INFORMATION information);
// Windows' GetFileTime
extern BOOL GetFileTime(HANDLE file, LPFILETIME created, LPFILETIME accessed, LPFILETIME written);
// Windows' GetFileAttributesA
extern DWORD GetFileAttributesA(LPCSTR path);
// Windows' GetFileAttributesW
extern DWORD GetFileAttributesW(LPCWSTR path);
#define GetFileAttributes GetFileAttributesA
// Windows' GetFileAttributesExA
extern BOOL GetFileAttributesExA(LPCSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID information);
// Windows' GetFileAttributesExW
extern BOOL GetFileAttributesExW(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID information);
#define MOVEFILE_REPLACE_EXISTING 0x00000001
#define MOVEFILE_COPY_ALLOWED 0x00000002
#define MOVEFILE_WRITE_THROUGH 0x00000008
// Windows' MoveFileExA
extern BOOL PosixShim_MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags);
// Windows' MoveFileExW
extern BOOL PosixShim_MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD flags);
// Windows' DeleteFileA
extern BOOL PosixShim_DeleteFileA(LPCSTR path);
// Windows' DeleteFileW
extern BOOL PosixShim_DeleteFileW(LPCWSTR path);
#define DeleteFile DeleteFileA
// Windows' CreateDirectoryA
extern BOOL CreateDirectoryA(LPCSTR path, LPSECURITY_ATTRIBUTES security);
// Windows' CreateDirectoryW
extern BOOL CreateDirectoryW(LPCWSTR path, LPSECURITY_ATTRIBUTES security);
#define CreateDirectory CreateDirectoryA
// Windows' SetCurrentDirectoryW
extern BOOL SetCurrentDirectoryW(LPCWSTR path);
// Windows' FindFirstFileA
extern HANDLE FindFirstFileA(LPCSTR pattern, LPWIN32_FIND_DATAA found);
// Windows' FindNextFileA
extern BOOL FindNextFileA(HANDLE search, LPWIN32_FIND_DATAA found);
// Windows' FindClose
extern BOOL FindClose(HANDLE search);
#define FindFirstFile FindFirstFileA
#define FindNextFile FindNextFileA
// Windows' GetModuleFileNameA
extern DWORD GetModuleFileNameA(HMODULE module, LPSTR into, DWORD room);
// Windows' GetModuleFileNameW
extern DWORD GetModuleFileNameW(HMODULE module, LPWSTR into, DWORD room);

// Who the player is and which machine this is, for what the log leaves out (log_files.h). GetEnvironmentVariableA answers Windows' own setting names
// (USERPROFILE, USERNAME, COMPUTERNAME, LOCALAPPDATA, TEMP, TMP) with this system's nearest ones, so the same words are left out on Linux too.
extern DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR into, DWORD room);

// Where the mouse is on the screen. A run with no screen has no mouse to ask: this says FALSE, as Windows does while the screen is locked.
extern BOOL GetCursorPos(LPPOINT where);
// Windows' GetUserNameA
extern BOOL GetUserNameA(LPSTR into, LPDWORD size);
// Windows' GetComputerNameA
extern BOOL GetComputerNameA(LPSTR into, LPDWORD size);

// How finely the system's timer ticks. Linux's already ticks finely and needs no asking: both answer "no error".
#define TIMERR_NOERROR 0
// Windows' timeBeginPeriod: nothing to do here
extern UINT timeBeginPeriod(UINT milliseconds);
// Windows' timeEndPeriod: nothing to do here
extern UINT timeEndPeriod(UINT milliseconds);

// A file read and sought with 64-bit places: the C library's names for them are Microsoft's, and Linux has the same calls under others
#ifndef _fseeki64
#define _fseeki64 fseeko64
#define _ftelli64 ftello64
#endif

// The program itself: ending it, and how much memory it holds (hudson.cpp). The memory numbers are read from /proc/self/status.
extern HANDLE GetCurrentProcess(void);
// Windows' TerminateProcess
extern BOOL TerminateProcess(HANDLE process, UINT code);
#define SEM_FAILCRITICALERRORS 0x0001
#define SEM_NOGPFAULTERRORBOX 0x0002
#define SEM_NOOPENFILEERRORBOX 0x8000
// Windows' SetErrorMode: nothing to do here
extern UINT SetErrorMode(UINT mode);

// The memory counters of a process
typedef struct _PROCESS_MEMORY_COUNTERS
{
	DWORD cb;
	DWORD PageFaultCount;
	SIZE_T PeakWorkingSetSize;
	SIZE_T WorkingSetSize;
	SIZE_T QuotaPeakPagedPoolUsage;
	SIZE_T QuotaPagedPoolUsage;
	SIZE_T QuotaPeakNonPagedPoolUsage;
	SIZE_T QuotaNonPagedPoolUsage;
	SIZE_T PagefileUsage;
	SIZE_T PeakPagefileUsage;
// The names of that record
} PROCESS_MEMORY_COUNTERS, *PPROCESS_MEMORY_COUNTERS;

// The same with the private usage added
typedef struct _PROCESS_MEMORY_COUNTERS_EX
{
	DWORD cb;
	DWORD PageFaultCount;
	SIZE_T PeakWorkingSetSize;
	SIZE_T WorkingSetSize;
	SIZE_T QuotaPeakPagedPoolUsage;
	SIZE_T QuotaPagedPoolUsage;
	SIZE_T QuotaPeakNonPagedPoolUsage;
	SIZE_T QuotaNonPagedPoolUsage;
	SIZE_T PagefileUsage;
	SIZE_T PeakPagefileUsage;
	SIZE_T PrivateUsage;
// The name of that record
} PROCESS_MEMORY_COUNTERS_EX;

// Windows' K32GetProcessMemoryInfo
extern BOOL K32GetProcessMemoryInfo(HANDLE process, PROCESS_MEMORY_COUNTERS *counters, DWORD size);

// The window that has the keyboard. There is no window here, so there is none.
extern HWND GetForegroundWindow(void);

// A file moved or renamed
extern BOOL PosixShim_MoveFileA(LPCSTR from, LPCSTR to);

// WHY THESE FILE CALLS HAVE NAMES OF THEIR OWN (added 2026-12-18 for the AvP port). Snyk Code joins functions by name across the whole repository, so no function of ours may carry the name
// of a Windows file call: tests.yml's "Refuse a function of ours named like a Windows file call" checks it. The Linux versions of these calls are therefore declared and defined as
// PosixShim_<name>, and the Windows names are mapped onto them here, one #define each, the way Windows' own headers map CreateFile to CreateFileW: on Linux the game's calls to CreateFileA,
// ReadFile and the others reach the PosixShim_ functions through the names below.
#define CreateFileA PosixShim_CreateFileA
#define CreateFileW PosixShim_CreateFileW
#define ReadFile PosixShim_ReadFile
#define WriteFile PosixShim_WriteFile
#define MoveFileExA PosixShim_MoveFileExA
#define MoveFileExW PosixShim_MoveFileExW
#define DeleteFileA PosixShim_DeleteFileA
#define DeleteFileW PosixShim_DeleteFileW
#define MoveFileA PosixShim_MoveFileA

// Which program or library an address is in (the crash lines of log_files.h). Only the "from an address" kind is answered.
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 0x00000002
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 0x00000004
// Windows' GetModuleHandleExA
extern BOOL GetModuleHandleExA(DWORD flags, LPCSTR nameOrAddress, HMODULE *module);
// Windows' GetShortPathNameA
extern DWORD GetShortPathNameA(LPCSTR path, LPSTR into, DWORD room);
// Windows' GetDiskFreeSpaceExW
extern BOOL GetDiskFreeSpaceExW(LPCWSTR folder, PULARGE_INTEGER available, PULARGE_INTEGER total, PULARGE_INTEGER free);

// Time of day and file times
extern void GetSystemTimeAsFileTime(LPFILETIME now);
// Windows' GetLocalTime
extern void GetLocalTime(LPSYSTEMTIME now);
// Windows' CompareFileTime
extern LONG CompareFileTime(const FILETIME *first, const FILETIME *second);
// Windows' FileTimeToLocalFileTime
extern BOOL FileTimeToLocalFileTime(const FILETIME *from, LPFILETIME to);
// Windows' FileTimeToSystemTime
extern BOOL FileTimeToSystemTime(const FILETIME *from, LPSYSTEMTIME to);
// Windows' SystemTimeToFileTime
extern BOOL SystemTimeToFileTime(const SYSTEMTIME *from, LPFILETIME to);

// Threads, locks and events
extern void InitializeCriticalSection(LPCRITICAL_SECTION section);
// Windows' DeleteCriticalSection
extern void DeleteCriticalSection(LPCRITICAL_SECTION section);
// Windows' EnterCriticalSection
extern void EnterCriticalSection(LPCRITICAL_SECTION section);
// Windows' LeaveCriticalSection
extern void LeaveCriticalSection(LPCRITICAL_SECTION section);
// Windows' CreateEventA
extern HANDLE CreateEventA(LPSECURITY_ATTRIBUTES security, BOOL manualReset, BOOL initiallySet, LPCSTR name);
// Windows' CreateEventW
extern HANDLE CreateEventW(LPSECURITY_ATTRIBUTES security, BOOL manualReset, BOOL initiallySet, LPCWSTR name);
#define CreateEvent CreateEventA
// Windows' SetEvent
extern BOOL SetEvent(HANDLE event);
// Windows' ResetEvent
extern BOOL ResetEvent(HANDLE event);
// Windows' WaitForSingleObject
extern DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds);
// Windows' _beginthreadex
extern uintptr_t _beginthreadex(void *security, unsigned stackBytes, unsigned (*start)(void *), void *argument, unsigned flags, unsigned *threadId);
// Windows' CreateThread
extern HANDLE CreateThread(LPSECURITY_ATTRIBUTES security, SIZE_T stackBytes, DWORD (*start)(LPVOID), LPVOID argument, DWORD flags, LPDWORD threadId);
// Windows' GetCurrentThreadId
extern DWORD GetCurrentThreadId();

// Adds 1 to the number as one step no thread can cut, and gives the new value
static inline LONG InterlockedIncrement(volatile LONG *value) { return __atomic_add_fetch(value, 1, __ATOMIC_SEQ_CST); }
// Takes 1 from the number as one step, and gives the new value
static inline LONG InterlockedDecrement(volatile LONG *value) { return __atomic_sub_fetch(value, 1, __ATOMIC_SEQ_CST); }
// Puts a new value in the number as one step, and gives the old one
static inline LONG InterlockedExchange(volatile LONG *value, LONG with) { return __atomic_exchange_n(value, with, __ATOMIC_SEQ_CST); }
// Adds to the number as one step, and gives the old value
static inline LONG InterlockedExchangeAdd(volatile LONG *value, LONG add) { return __atomic_fetch_add(value, add, __ATOMIC_SEQ_CST); }

// The small calls of Windows start-up and of the text conversions the file layer and the game folder need
#define CP_ACP 0
#define CP_UTF8 65001
#define MB_ERR_INVALID_CHARS 0x00000008
#define WC_ERR_INVALID_CHARS 0x00000080   // WideCharToMultiByte (UTF-8): a letter that is none (a surrogate, above U+10FFFF) fails the call instead of becoming U+FFFD
// Windows' MultiByteToWideChar (UTF-8 and the plain code page)
extern int MultiByteToWideChar(UINT page, DWORD flags, LPCSTR from, int fromBytes, LPWSTR to, int toRoom);
// Windows' WideCharToMultiByte (UTF-8 and the plain code page)
extern int WideCharToMultiByte(UINT page, DWORD flags, LPCWSTR from, int fromChars, LPSTR to, int toBytes, LPCSTR defaultChar, LPBOOL usedDefault);

// Overwrites a secret in memory in a way the compiler may not leave out
static inline void SecureZeroMemory(void *where, size_t size)
{
	volatile unsigned char *p = static_cast<volatile unsigned char *>(where);

	while (size--)
	{
		*p++ = 0;
	}
}
#define ZeroMemory(at, bytes) memset((at), 0, (bytes))
#define CopyMemory(to, from, bytes) memcpy((to), (from), (bytes))
#define MoveMemory(to, from, bytes) memmove((to), (from), (bytes))
#define FillMemory(at, bytes, value) memset((at), (value), (bytes))

// The sticky keys and the work area: Windows start-up and the monitors, which a game with no window never has
#define SPI_SETSTICKYKEYS 0x003B
#define SPI_GETWORKAREA 0x0030
#define SKF_STICKYKEYSON 0x00000001
// The sticky keys setting (never changed here)
typedef struct tagSTICKYKEYS { UINT cbSize; DWORD dwFlags; } STICKYKEYS, *LPSTICKYKEYS;
// Windows' SystemParametersInfoA: refused here
extern BOOL SystemParametersInfoA(UINT action, UINT parameter, PVOID value, UINT winIni);
#define SystemParametersInfo SystemParametersInfoA

// Names of the POSIX stand-in's own (no Windows call has them): the player's data folder, a path as the disk spells it, and a file descriptor made into a HANDLE and back.
extern bool Posix_PlayersFolder(char *into, size_t room);
// A path as the disk spells it
extern bool Posix_SpellPath(const char *path, char *spelled, size_t room);
// A HANDLE made from a file number
extern HANDLE Posix_HandleOfDescriptor(int descriptor);
extern int Posix_DescriptorOfHandle(HANDLE handle);   // takes the HANDLE away (it is freed): the descriptor is the caller's now
extern int Posix_PeekDescriptor(HANDLE handle);       // only looks: the HANDLE stays open and the caller's

// The text and C-library names (_snprintf, _stricmp, strcpy_s, _byteswap_*, ...), the message box, OutputDebugString and the small rest of the
// process, machine and user calls are in other headers (avpx/platform/linux/platform_text_posix.cpp and what goes with it): none is declared here.

// The small calls the proof of concept needs before they move behind a platform_*.h function: the message box, OutputDebugString, the byte swaps,
// GetLocalTime, CompareFileTime and CoCreateGuid (windows_small_poc.h)
#include "windows_small_poc.h"

#endif
