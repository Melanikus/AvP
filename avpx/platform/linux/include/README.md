# platform/linux/include: stand-ins for Windows' own headers

The game's older files still include Windows' own headers (`windows.h`, `direct.h`, `shlobj.h` and others) and call Windows' own
functions by their Windows names. On Linux there are no such headers. These ten files stand in for them, so those game files
compile and link on Linux. They are a stand-in, not the design: each name here is meant to go the day its use in the game moves
behind a header in `avpx/platform/shared/`. `avpx/platform/linux/POC-SHIMS.md` lists what is stood in for and what is meant to
replace it.

| File | What it does |
|---|---|
| `avpx/platform/linux/include/windows.h` | The one that matters. Windows' types (`DWORD`, `HANDLE`, `RECT`, `FILETIME` and the rest, sized as on a 32-bit Windows game), the constants of its file, thread and error calls, and the declarations of those calls. The bodies are in `avpx/platform/linux/os_compat_posix.cpp`. It stops the build with an error if it is ever on a Windows build's include path. |
| `avpx/platform/linux/include/windows_small_poc.h` | The small Windows calls that nobody has moved yet: a line for a debugger and the message box (both written to the error output), the size of a block from `malloc`, and a random 16-byte id (`CoCreateGuid`). `windows.h` includes it at its end. |
| `avpx/platform/linux/include/corecrt_io.h` | The C library's file listing (`_findfirst64`, `_findnext64`, `_findclose`) which the game's custom map list uses. It is answered with the same folder lister as `FindFirstFileA`, so a folder reads in the same order and spelling rules as on Windows. |
| `avpx/platform/linux/include/direct.h` | Only includes `windows.h`: what Windows' header gives is in it already. |
| `avpx/platform/linux/include/mmsystem.h` | Only includes `windows.h` (the timer calls are in it). |
| `avpx/platform/linux/include/objbase.h` | Only includes `windows.h` (`CoCreateGuid` comes through `windows_small_poc.h`). |
| `avpx/platform/linux/include/process.h` | Only includes `windows.h` (the thread calls are in it). |
| `avpx/platform/linux/include/psapi.h` | Only includes `windows.h` (the memory counters are in it). |
| `avpx/platform/linux/include/shlobj.h` | Only includes `windows.h`. |
| `avpx/platform/linux/include/shlwapi.h` | Only includes `windows.h`. |

A good file to start with is `avpx/platform/linux/include/windows.h`: its top comment says what it holds and why it is only a stand-in.

## How it runs

Nothing here runs. A game file that includes `<windows.h>` (or one of the small headers, which all lead to it) is given the types and
the declarations of this folder, and calls Windows' names. The build links `avpx/platform/linux/os_compat_posix.cpp`, which holds the
bodies. Where a Windows file call shares its name with a call the code-scanning rules ask us not to define, `windows.h` maps the
Windows name onto a name of the shim's own (`CreateFileA` becomes `PosixShim_CreateFileA`), as Windows' own headers map `CreateFile` to
`CreateFileW`.

```
game file ---- #include <windows.h> ---->  avpx/platform/linux/include/windows.h
                                              |  types, constants, declarations
                                              |  (and windows_small_poc.h at its end)
 direct.h, process.h, shlobj.h ... ------>    |  each only includes windows.h
 corecrt_io.h --------------------------->    |  _findfirst64 and friends
                                              v
                              bodies: avpx/platform/linux/os_compat_posix.cpp
                              (files through the name finder, time, threads, events)
```

## Good to know

- This folder must never be on a Windows build's include path. `windows.h` refuses with an error if it is.
- Files are measured in 64 bits: a 32-bit build needs `-D_FILE_OFFSET_BITS=64` or the build stops.
- `DWORD` and `LONG` are the 32-bit types of the same name on Windows: on a 32-bit Linux build `long` is 32 bits as there, and on a
  64-bit build the fixed-size types are used instead.
- Do not add to `windows.h` what could be a call of a header in `avpx/platform/shared/`.
