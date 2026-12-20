// Opening a file by name never waits for another program: a pipe or a terminal named as a file is refused at once. Written 2026-12-20 for the AvP port.
//
// WHAT WENT WRONG: CreateFileA on Linux (avpx/platform/linux/os_compat_posix.cpp, PosixShim_CreateFileA) opened the name with open(2) and only then looked at what it was
// (fstat). A named pipe (a FIFO) opened for reading waits until another program opens it for writing, and one opened for writing waits for a reader, so a level, a settings file
// or a save named as a pipe hung the editor for good (a save over a pipe did). The name of a terminal would also have become the program's own terminal. The open now asks not to
// wait (O_NONBLOCK) and not to take a terminal (O_NOCTTY); the fstat check below it then refuses what is not a plain file.
//
// WHAT THIS TESTS, on Linux, in a folder made here (in the temporary folder) and taken away afterwards. Each case runs in a CHILD process with a time limit of 5 seconds, so a call that waits is a failed
// test and never a hung one:
//   1. a pipe nobody writes to, opened for reading: refused at once (not a plain file), and no descriptor is left open;
//   2. a pipe nobody reads, opened for writing: refused at once, and no descriptor is left open;
//   3. a pipe that HAS a writer (this test holds one), opened for reading: opened by the system, then refused as not a plain file, and the descriptor is let go;
//   4. CONTROL, a plain file: opens and gives its bytes back (so a call that refuses everything cannot pass);
//   5. CONTROL, the time limit: a child that opens the same pipe with the plain system call and waits there is stopped by the limit (so a limit that never fires cannot pass);
// On Windows this test says so and passes: the pipe is Linux's way of naming a program, and the call there is Windows' own.
// Run this from the top of the repository. Non-zero if any check failed.
#include <stdio.h>

#ifdef _WIN32

int main()
{
	printf("  (Windows: CreateFile there is Windows' own call; this test is for the Linux stand-in)\n");
	return 0;
}

#else

#include <windows.h>

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <string>

static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok" : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// How many descriptors this process holds now (the entries of /proc/self/fd, less the one the listing itself uses), so a descriptor an error path forgot to close shows
static int OpenDescriptors()
{
	namespace fs = std::filesystem;
	int count = 0;
	std::error_code ignored;

	for (fs::directory_iterator it("/proc/self/fd", ignored), end; !ignored && it != end; it.increment(ignored))
	{
		count++;
	}

	return count - 1;
}

// What a case's child says: 0 it held, 1 it did not, and a signal when the 5 seconds were up
enum { kHeld = 0, kNotHeld = 1 };

static int const kSecondsAllowed = 5;

// Runs one case in a child process with the time limit; gives back the child's way of ending: its exit code, or 128 + the signal that stopped it
static int InAChild(int (*theCase)(const std::string &, int), const std::string &pipePath, int holderDescriptor)
{
	fflush(stdout);
	pid_t const child = fork();

	if (child < 0)
	{
		return -1;
	}

	if (child == 0)
	{
		alarm(kSecondsAllowed);
		int const answer = theCase(pipePath, holderDescriptor);

		fflush(stdout);
		_exit(answer);
	}

	int status = 0;

	if (waitpid(child, &status, 0) != child)
	{
		return -1;
	}

	if (WIFEXITED(status))
	{
		return WEXITSTATUS(status);
	}

	return WIFSIGNALED(status) ? 128 + WTERMSIG(status) : -1;
}

static int const kHung = 128 + SIGALRM;

// A case's answer in words, for the line of its check
static std::string Said(int answer)
{
	if (answer == kHeld) return "it held";
	if (answer == kNotHeld) return "it did not hold";
	if (answer == 128 + SIGALRM) return "IT WAITED: the " + std::to_string(kSecondsAllowed) + " second limit stopped it";
	return "it ended with " + std::to_string(answer);
}

// 1 and 2: a pipe with nobody on the other end, opened the way a level reader or a writer would
static int RefusedAtOnce(const std::string &pipePath, int)
{
	int const before = OpenDescriptors();
	HANDLE const reading = CreateFileA(pipePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	bool const readRefused = reading == INVALID_HANDLE_VALUE;
	int const afterRead = OpenDescriptors();

	HANDLE const writing = CreateFileA(pipePath.c_str(), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	bool const writeRefused = writing == INVALID_HANDLE_VALUE;
	int const afterWrite = OpenDescriptors();

	if (!readRefused)
	{
		CloseHandle(reading);
	}

	if (!writeRefused)
	{
		CloseHandle(writing);
	}

	printf("    (a read gave %s, descriptors %d -> %d; a write gave %s, descriptors -> %d)\n", readRefused ? "a refusal" : "a handle", before, afterRead, writeRefused ? "a refusal" : "a handle", afterWrite);
	return (readRefused && writeRefused && afterRead == before && afterWrite == before) ? kHeld : kNotHeld;
}

// 3: a pipe that has a writer (the holder descriptor, inherited): the system opens it at once, the call refuses it as not a plain file, and lets go of the descriptor
static int RefusedOnceOpened(const std::string &pipePath, int)
{
	int const before = OpenDescriptors();
	HANDLE const reading = CreateFileA(pipePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	bool const refused = reading == INVALID_HANDLE_VALUE;
	DWORD const why = GetLastError();
	int const after = OpenDescriptors();

	if (!refused)
	{
		CloseHandle(reading);
	}

	printf("    (gave %s, error %lu, descriptors %d -> %d)\n", refused ? "a refusal" : "a handle", (unsigned long)why, before, after);
	return (refused && why == ERROR_ACCESS_DENIED && after == before) ? kHeld : kNotHeld;
}

// 4: the control, a plain file
static int PlainFileOpens(const std::string &filePath, int)
{
	HANDLE const reading = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (reading == INVALID_HANDLE_VALUE)
	{
		return kNotHeld;
	}

	char got[16] = {};
	DWORD done = 0;
	bool const read = ReadFile(reading, got, sizeof(got) - 1, &done, NULL) && done == 5 && memcmp(got, "hello", 5) == 0;

	CloseHandle(reading);
	return read ? kHeld : kNotHeld;
}

// 5: the control of the time limit: the system's own open, as the call made it before, waits on a pipe nobody writes to
static int WaitsInThePlainCall(const std::string &pipePath, int)
{
	int const fd = open(pipePath.c_str(), O_RDONLY);   // waits here: the limit's signal ends this child

	if (fd >= 0)
	{
		close(fd);
	}

	return kHeld;
}

int main()
{
	namespace fs = std::filesystem;

	setvbuf(stdout, NULL, _IONBF, 0);

	// in the system's temporary folder, not the repository's: a folder of a Windows disk seen from WSL cannot hold a pipe
	// a folder made by mkdtemp: a name of its own that no other run can have, and mode 0700
	std::string folderName = (fs::temp_directory_path() / "open-never-waits-XXXXXX").string();

	if (mkdtemp(&folderName[0]) == NULL)
	{
		Check(false, "a folder of this test's own is made in the temporary folder");
		printf("%d check(s) failed\n", checksFailed);
		return 1;
	}

	const fs::path top = folderName;
	std::error_code ignored;

	std::string const pipePath = (top / "a-pipe").string(), emptyPipe = (top / "a-pipe-nobody-uses").string(), filePath = (top / "a-file.txt").string();

	{
		std::ofstream(filePath) << "hello";
	}

	bool const made = mkfifo(pipePath.c_str(), 0600) == 0 && mkfifo(emptyPipe.c_str(), 0600) == 0;

	Check(made, "two pipes (FIFOs) and a plain file are made in a folder of this test's own");

	if (!made)
	{
		fs::remove_all(top, ignored);
		printf("%d check(s) failed\n", checksFailed);
		return 1;
	}

	int const atOnce = InAChild(RefusedAtOnce, emptyPipe, -1);
	int const plain = InAChild(PlainFileOpens, filePath, -1);

	Check(atOnce == kHeld, "a pipe nobody writes to or reads: opened for reading and for writing, it is refused at once, and no descriptor is left open (" + Said(atOnce) + ")");
	Check(plain == kHeld, "control: a plain file opens and gives its bytes back (" + Said(plain) + ")");

	// a writer for the pipe, held here and inherited by the child: it keeps the system's own open of the pipe from waiting, so only the call's check can refuse it
	int const holder = open(pipePath.c_str(), O_RDWR | O_NONBLOCK);

	Check(holder >= 0, "a descriptor holding the pipe open for writing");
	int const opened = InAChild(RefusedOnceOpened, pipePath, holder);

	Check(opened == kHeld, "a pipe that has a writer: the system opens it, the call refuses it as not a plain file, and lets go of the descriptor (" + Said(opened) + ")");

	if (holder >= 0)
	{
		close(holder);
	}

	int const control = InAChild(WaitsInThePlainCall, emptyPipe, -1);

	Check(control == kHung, "control: the system's own open of a pipe nobody writes to waits, and the " + std::to_string(kSecondsAllowed) + " second limit stops it (the child ended with " + std::to_string(control) + ")");

	fs::remove_all(top, ignored);

	printf("%d check(s) failed\n", checksFailed);
	return checksFailed ? 1 : 0;
}

#endif
