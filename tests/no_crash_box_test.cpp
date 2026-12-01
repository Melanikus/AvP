// A test that crashes puts up no box: it ends at once, with its crash's own code. Written 2026-12-01 by Melanikus (Drake) for the AvP port, Bishop's
// order after the owner found Windows' "the memory could not be read" box on his desktop, from a take-out row's test (fmv_test row #11).
//
// WHAT IT TESTS
//
// A test can crash: by its own bug, or because a take-out row (tests/takeouts) broke the code on purpose, which is how a row is noticed. Windows then
// puts up a box and holds the crashed test until someone closes it, so the run waits out its time limit and the box waits on the desktop. Every test
// reads tests/every_test/every_test.h first, and that tells Windows, as each test starts, to put up no box (SetErrorMode: SEM_NOGPFAULTERRORBOX for a
// crash, SEM_FAILCRITICALERRORS and SEM_NOOPENFILEERRORBOX for a disk or a file it can't read), as hudson.cpp does for a Hudson run. Then a crash ends
// the test at once, with its own code, and the run says it failed.
//   1. This test starts with those set.
//   2. A copy of itself that reads a page no one may read (an access violation, the owner's box) ends at once, with 0xC0000005.
// The copy is only started once 1 holds: with the box still on, it would put one on the desktop, which is what this is here to stop. Until then 2 is
// NOT RUN, and counts as a failure.
//
// It runs the copy with _spawnl and waits for it, as tests/stl_bounds_canary_test does, so it needs nothing from the script that runs the tests.
//
// UNDER THE ADDRESS SANITIZER (tests/takeouts/sanitize.ps1, which runs every test so), the copy is told to leave its crash to Windows
// (ASAN_OPTIONS handle_segv=0, for the copy alone), so it ends as it does in a plain build, with 0xC0000005 and no box, and says nothing this
// test's run could take for its own. A build without the sanitizer reads no ASAN_OPTIONS. (Added 2026-12-01 by Melanikus (Drake), PR #331.)
//
// RED FIRST: on drake-fmvindex 3b76c512, before every_test.h said so, 1 fails and 2 is not run. Under the sanitizer, on b9203bae, before the
// copy was told so, 2's code is the sanitizer's and its report is read as this test's.

#include <windows.h>

#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

static int checksFailed = 0;

static void Check(bool good, const char *what)
{
	printf("%s  %s\n", good ? "ok    " : "FAILED", what);
	checksFailed += good ? 0 : 1;
}

// What the copy does: asks Windows for a page of memory no one may read (PAGE_NOACCESS), then reads it. Windows refuses the read, which is an access
// violation: the crash the owner's box was about. Nothing else in the program is touched.
static int ReadAClosedPage()
{
	volatile unsigned char const *const closed = static_cast<unsigned char const *>(VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS));

	if (!closed)
	{
		printf("Windows gave no page to read\n");
		return 2;
	}

	printf("the closed page's first byte is %u\n", (unsigned)closed[0]);
	return 0;   // only reached if nothing stopped it
}

int main(int argc, char **argv)
{
	if (argc > 1 && strcmp(argv[1], "read-a-closed-page") == 0)
	{
		return ReadAClosedPage();
	}

	UINT const mode = GetErrorMode();

	Check((mode & SEM_NOGPFAULTERRORBOX) != 0, "the test starts with Windows told to put up no box when it crashes (SEM_NOGPFAULTERRORBOX, every_test.h)");
	Check((mode & SEM_FAILCRITICALERRORS) != 0 && (mode & SEM_NOOPENFILEERRORBOX) != 0, "nor one for a disk or a file it can't read");

	if ((mode & SEM_NOGPFAULTERRORBOX) == 0)
	{
		printf("NOT RUN  a copy that crashes: with the box still on, it would put one on the desktop\n");
		checksFailed++;
	}
	else
	{
		// This program's own path, from Windows, whatever the folder it was started from
		char self[MAX_PATH] = { 0 };
		DWORD const length = GetModuleFileNameA(NULL, self, MAX_PATH);
		Check(length > 0 && length < MAX_PATH, "the test knows where it is");

		// The copy leaves its crash to Windows under the address sanitizer too: its options as this run gave them, with handle_segv=0 last, so it wins.
		// This test's own options were read as it started, so they stay as they were; and they are put back as they were once the copy is started
		char *given = NULL;
		size_t givenLength = 0;
		std::string const asanOptions = (_dupenv_s(&given, &givenLength, "ASAN_OPTIONS") == 0 && given) ? std::string(given) : std::string();
		free(given);
		std::string const forTheCopy = (asanOptions.empty() ? std::string() : asanOptions + ":") + "handle_segv=0";

		Check(_putenv_s("ASAN_OPTIONS", forTheCopy.c_str()) == 0, "the copy is told to leave its crash to Windows, under the address sanitizer too (handle_segv=0)");

		intptr_t const started = _spawnl(_P_NOWAIT, self, self, "read-a-closed-page", NULL);

		_putenv_s("ASAN_OPTIONS", asanOptions.c_str());   // as it was (an empty value takes it away)
		Check(started != -1, "it starts a copy of itself that reads a page no one may read");

		if (started != -1)
		{
			HANDLE const copy = reinterpret_cast<HANDLE>(started);
			DWORD const waited = WaitForSingleObject(copy, 20000);
			DWORD code = 0;

			if (waited != WAIT_OBJECT_0)
			{
				TerminateProcess(copy, 1);
				WaitForSingleObject(copy, 5000);
			}

			GetExitCodeProcess(copy, &code);
			CloseHandle(copy);

			Check(waited == WAIT_OBJECT_0, "the copy ends at once, in under 20 seconds: no box holds it");
			Check(code == 0xC0000005u, "with its crash's own code, 0xC0000005 (a read Windows refused), which a run, or a take-out row, reports as a failure");

			if (code != 0xC0000005u)
			{
				printf("         the copy gave back 0x%08X\n", (unsigned)code);
			}
		}
	}

	if (checksFailed)
	{
		printf("no_crash_box_test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	printf("no_crash_box_test: all checks passed\n");
	return 0;
}
