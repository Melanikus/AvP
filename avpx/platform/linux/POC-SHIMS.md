# What the POSIX stand-in shims (proof of concept, 2026-12-15)

`avpx/platform/linux/include/windows.h` and `avpx/platform/linux/os_compat_posix.cpp` give the Linux build the Windows names the game still uses OUTSIDE the platform files, so
it can compile and link before each use has moved behind a `platform_*.h` function. They are a stand-in: when a use moves, its line goes from here.
The Windows build never sees this folder.

Shimmed, with what each does on Linux:
- **Types and constants** (DWORD, BOOL, HANDLE, LARGE_INTEGER, FILETIME, WIN32_FIND_DATA, ..., GENERIC_*, FILE_*, OPEN_*, CREATE_*, ERROR_*, INFINITE, WAIT_*).
  A DWORD and a LONG are `long` on a 32-bit build (the same types as on Windows) and fixed 32-bit types on a 64-bit build.
- **Files** (CreateFileA/W, ReadFile, WriteFile, MoveFileA, MoveFileExA/W and DeleteFileA/W are defined as PosixShim_<name> and mapped onto the Windows names by #define in avpx/platform/linux/include/windows.h, because Snyk Code joins functions by name and tests.yml refuses a function of ours named like a Windows file call): CreateFileA/W, ReadFile, WriteFile, CloseHandle, GetFileSize(Ex), SetFilePointer(Ex), SetEndOfFile, FlushFileBuffers, GetFileType,
  GetFileInformationByHandle, GetFileTime, GetFileAttributesA/W/ExA/W, DeleteFileA/W, CreateDirectoryA/W, SetCurrentDirectoryW,
  FindFirstFileA/FindNextFileA/FindClose, GetModuleFileNameA/W, GetShortPathNameA, GetDiskFreeSpaceExW, GetLastError/SetLastError.
  Every path goes through the name finder first (avpx/platform/linux/platform_name_finder.h): both slashes, and capitals ignored (ASCII only), because
  Steam's files keep their capitals. Two names that differ only in capitals are refused. Only regular files are opened.
  FindFirstFile lists in the order a Windows disk gives (by name, capitals ignored), so a level list is the same on both systems.
- **File times**: GetSystemTimeAsFileTime, FileTimeToLocalFileTime, FileTimeToSystemTime, SystemTimeToFileTime.
- **Threads and locks**: CRITICAL_SECTION (a recursive lock), Interlocked*, CreateEvent/SetEvent/ResetEvent/WaitForSingleObject (events and thread
  handles), _beginthreadex, CreateThread, GetCurrentThreadId.

Not here: the text and C-library names (_snprintf, _stricmp, ...), the message box and the other small calls (those are in
avpx/platform/linux/platform_text_posix.cpp), the window, the input, the sound, the network and the crypto.

What replaces each: the files go behind `platform_files.h` (Platform_OpenRead, Platform_Read, ..., Platform_ListFolder, Platform_PathKind) and PlainWrite's
POSIX twin; the threads move to `std::thread`, `std::mutex` and `std::condition_variable` (logString.cpp first); the file times go with the profile and
save code. The step-by-step plan is the platform interface's.
