// Read first by every C++ file of every test. Written 2026-11-08 by Melanikus for the AvP port (#140, card STL-HARDEN-1), from the
// same guard on the unmerged branch stl-harden (28767cc3, 2026-11-07).
//
// Every test's settings (tests/*.args) say /Itests/every_test /FIevery_test.h, which makes the compiler read this file ahead of each of
// the test's source files, and /D_MSVC_STL_HARDENING=1, which turns on the standard library's own bounds checks. tests/build.ps1
// refuses to build a test whose settings don't say all three.
//
// THE STANDARD LIBRARY'S BOUNDS CHECKS. With them on, looking past the end of a std::vector, a std::string or another of the standard
// library's containers stops the program at once, with exit code 0xC0000409. Without them, it reads whatever is in memory there, and a
// test's check can pass by luck. That's how a take-out row went unnoticed on GitHub's machine: texture_relief_test row 38 took out a
// bound, the test looked one place past the end, and the memory there happened to be zero, which read as "nothing here". So a test
// refuses to build if the checks aren't on, rather than pass quietly. That also catches a setting that turns them off again later on the
// same line, and a compiler too old to know them. tests/stl_bounds_canary_test proves, by running, that they really stop a program.
//
// NO CRASH BOX, EVER (added 2026-12-01 by Melanikus (Drake), Bishop's order after the owner found Windows' "the memory could not be read" box
// on his desktop, from a take-out row's test). A test can crash: by its own bug, or because a take-out row broke the code on purpose
// (tests/takeouts), which is how that row is noticed. Windows then puts up a box and holds the crashed test until someone closes it, so the run
// waits out its time limit, and the box waits on the desktop. Whether it does depended on who started the test: one started by PowerShell's
// Start-Process (the take-out runner) got the box, one started from Git Bash didn't. So every test tells Windows itself, as it starts, to put up
// no box for a crash, nor for a disk or a file it can't read, as hudson.cpp does for a Hudson run; a crash then ends the test at once with its
// own code, which the run reports as a failure. Each C++ file of a test says it once (a value of its own in each, so the linker can't drop it,
// as it may a shared one nobody reads). tests/no_crash_box_test proves it by running.
//
// C files skip this: they don't use the standard library's containers.
//
// ON LINUX (modified 2026-12-15 for the AvP port: tests/build-linux.sh builds the tests there with gcc). gcc's standard library has bounds
// checks of its own, turned on by _GLIBCXX_ASSERTIONS: looking past the end of a container stops the program at once (an "Assertion ... failed"
// line, then the abort signal). build-linux.sh gives every test that switch in place of /D_MSVC_STL_HARDENING=1, and the same refusal stands
// here: no checks, no build. There is no crash box to turn off on Linux: a crashed program ends at once with its signal, and nothing waits.

#pragma once

#ifdef __cplusplus

#include <vector>   // brings in the standard library's own settings, which say whether its checks are on

#ifdef _WIN32

#if !defined(_MSVC_STL_HARDENING_VECTOR) || !_MSVC_STL_HARDENING_VECTOR
#error "Every test is built with the standard library's bounds checks: its .args needs /D_MSVC_STL_HARDENING=1 (tests/every_test/every_test.h says why)"
#endif

// Windows' own SetErrorMode (errhandlingapi.h), said here as windows.h says it, so no test has to bring in windows.h for it. The numbers are
// SEM_FAILCRITICALERRORS (1), SEM_NOGPFAULTERRORBOX (2) and SEM_NOOPENFILEERRORBOX (0x8000).
extern "C" __declspec(dllimport) unsigned int __stdcall SetErrorMode(unsigned int mode);
static unsigned int const everyTestErrorModeBefore = SetErrorMode(0x0001u | 0x0002u | 0x8000u);

#else

#if !defined(_GLIBCXX_ASSERTIONS)
#error "Every test is built with the standard library's bounds checks: on Linux that is -D_GLIBCXX_ASSERTIONS (tests/build-linux.sh gives it)"
#endif

#endif

#endif
