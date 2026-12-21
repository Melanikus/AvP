// log_crash_flush_test.cpp: tries LogStartCrashFlush (avpx/engine/files/logString.cpp), the thread of the log that writes the lines still waiting in memory when a Linux crash handler
// asks it to. Written 2026-12-20 for the AvP port. Built and run on Linux with g++ (64 or 32 bit, as CMakeLists.txt) from logString.cpp, utilities.cpp, os_compat_posix.cpp, platform_text_posix.cpp, platform_time_posix.cpp and this file, in a scratch folder (it makes its own folder there).
//
// THE PROTOCOL (what the editor's crash record does, in a signal handler that may take no lock): one byte on the wake descriptor, then wait for one byte on the answer descriptor, at most
// 300 ms; the log's lines that were waiting are in the file by then. The editor's own crash-record test covers the handler's side with a stand-in thread; this covers the real thread.
//
// THE CASES, in a save folder this test makes (a new folder in the folder the test is run from, never one an outside setting names, taken away at the end):
//   nothing asked          LogStartCrashFlush with no place for the descriptors says no, and starts nothing
//   a start                it says yes, and gives two descriptors: the wake end is non-blocking (a full pipe never makes the handler wait), both close when the program runs another
//   once only              a second start says no, and gives the first one's descriptors still working
//   a line comes out       LogString("..."), then a byte on the wake one: a byte comes back within a second, and the line is in avp_log.txt
//   again                  a second line, a second byte: both lines are in the file (the thread goes on after its first answer)
//   a stopped reader       the wake end is written to many times with nobody reading the answers: no write ever waits, the thread still takes wakes when the answer pipe is full, and answers again once it is read
// Each case says what it checked on its own line, "ok" or "FAILED"; the last line is "N ok, M failed".
#include "logstring.h"
#include "utilities.h"
#include "save_folder.h"
#include "frame_timing.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

// WHAT THIS PROGRAM DOES NOT HAVE: logString.cpp and utilities.cpp are the real ones, linked here. The rest of the game they call into is not (the Hudson test harness, the level log, the
// frame timer, the input-file size check): a stand-in of each that does nothing is here, so only the log's own protocol is tried. None of them is on the way of what the cases check.
bool HudsonRunIsOn = false;
bool Hudson_RunFolder(char *, size_t) { return false; }
void Hudson_StopIfTheGameWantsToAsk(const char *) {}
bool LevelLog_NoteLine(const std::string &, bool) { return true; }
bool InputFile_SizeIsReadable(const char *, HANDLE) { return true; }
bool InputFile_SizeIsReadable(const char *, FILE *) { return true; }
ProcessorStageClock::ProcessorStageClock(ProcessorStage which) : stage(which), started(0) {}
ProcessorStageClock::~ProcessorStageClock() {}

static int logTestOk = 0, logTestFailed = 0;

static void LogTestCheck(bool holds, const char *what)
{
	printf("  %s %s\n", holds ? "ok" : "FAILED", what);
	(holds ? logTestOk : logTestFailed)++;
}

static double LogTestNow()
{
	timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

// is there something to read on this descriptor within `milliseconds`?
static bool LogTestReadable(int descriptor, int milliseconds)
{
	pollfd one = { descriptor, POLLIN, 0 };

	return poll(&one, 1, milliseconds) == 1 && (one.revents & POLLIN) != 0;
}

// one byte from the answer descriptor within `seconds`: true when one came
static bool LogTestAnswerWithin(int answer, double seconds)
{
	pollfd one = { answer, POLLIN, 0 };
	char byte = 0;

	return poll(&one, 1, (int)(seconds * 1000)) == 1 && (one.revents & POLLIN) && read(answer, &byte, 1) == 1;
}

static std::string LogTestFileText(const std::string &path)
{
	std::string text;
	FILE *file = fopen(path.c_str(), "rb");

	if (!file)
	{
		return text;
	}

	char block[4096];
	size_t got;

	while ((got = fread(block, 1, sizeof(block), file)) > 0)
	{
		text.append(block, got);
	}

	fclose(file);
	return text;
}

int main()
{
	// the save folder: a new one of the test's own, made here, taken away at the end
	char place[64] = "log-crash-flush-XXXXXX";

	if (!mkdtemp(place))
	{
		printf("  FAILED a folder for the test could not be made\n");
		return 1;
	}

	char cwd[1024];

	if (!getcwd(cwd, sizeof(cwd)))
	{
		printf("  FAILED the test's own folder is not known\n");
		return 1;
	}

	std::string const saveFolder = std::string(cwd) + "/" + place + "/";
	bool const folderTaken = SaveFolder_UseThisFolder(saveFolder.c_str());

	LogTestCheck(folderTaken, "the test's folder is taken as the save folder (so the log is written there, nowhere else)");

	if (!folderTaken)
	{
		return 1;
	}

	std::string const logPath = std::string(GetSaveFolderPath()) + "avp_log.txt";

	puts("Nothing asked:");
	{
		int wake = -1, answer = -1;

		LogTestCheck(!LogStartCrashFlush(nullptr, &answer) && !LogStartCrashFlush(&wake, nullptr), "no place for a descriptor: no, and nothing started");
	}

	puts("A start:");
	int wake = -1, answer = -1;

	LogTestCheck(LogStartCrashFlush(&wake, &answer) && wake >= 0 && answer >= 0 && wake != answer, "it says yes and gives two descriptors");
	LogTestCheck((fcntl(wake, F_GETFL) & O_NONBLOCK) != 0, "the wake end never waits: it is non-blocking");
	LogTestCheck((fcntl(wake, F_GETFD) & FD_CLOEXEC) != 0 && (fcntl(answer, F_GETFD) & FD_CLOEXEC) != 0, "both close when the program runs another");

	puts("Once only:");
	{
		int otherWake = -1, otherAnswer = -1;

		LogTestCheck(!LogStartCrashFlush(&otherWake, &otherAnswer) && otherWake == -1 && otherAnswer == -1, "a second start says no and gives nothing");
	}

	puts("A line comes out:");
	LogString("crash flush test: first line");
	LogTestCheck(write(wake, "w", 1) == 1, "a byte went in on the wake end");
	LogTestCheck(LogTestAnswerWithin(answer, 1.0), "a byte came back within a second");
	LogTestCheck(LogTestFileText(logPath).find("crash flush test: first line") != std::string::npos, "the line is in avp_log.txt");

	puts("Again:");
	LogString("crash flush test: second line");
	LogTestCheck(write(wake, "w", 1) == 1 && LogTestAnswerWithin(answer, 1.0), "a second byte went in and an answer came back");

	std::string const text = LogTestFileText(logPath);

	LogTestCheck(text.find("crash flush test: first line") != std::string::npos && text.find("crash flush test: second line") != std::string::npos, "both lines are in the file");

	puts("A stopped reader:");
	{
		// many bytes with nobody taking the answers: the answer pipe fills, the thread's own write then gives up (it is non-blocking too), and no write here ever waits
		double const began = LogTestNow();
		int wrote = 0;

		for (int i = 0; i < 100000; i++)
		{
			if (write(wake, "w", 1) == 1)
			{
				wrote++;
			}
		}

		LogTestCheck(LogTestNow() - began < 20.0 && wrote > 0, "100000 wakes with no answer read: none of them waited");

		// the answers are still not read: the answer pipe is full, and the thread has to give up writing to it (not wait on it) to go on taking wakes. A thread that waited there would leave the
		// wake pipe full, and one more byte would not go in
		usleep(300 * 1000);
		LogTestCheck(write(wake, "w", 1) == 1, "with the answers not read, the thread still takes wakes (it does not wait to write an answer)");

		// then all the answers are taken: the thread is still alive and answers a new wake
		char drain[4096];

		while (LogTestReadable(answer, 200) && read(answer, drain, sizeof(drain)) > 0)
		{
		}

		LogTestCheck(write(wake, "w", 1) == 1 && LogTestAnswerWithin(answer, 1.0), "the thread goes on: a new wake is answered");
	}

	std::string const clean = std::string("rm -rf ") + cwd + "/" + place;

	if (system(clean.c_str()) != 0)
	{
		printf("  (the test's folder %s could not be taken away)\n", place);
	}

	printf("%d ok, %d failed\n", logTestOk, logTestFailed);
	return logTestFailed == 0 ? 0 : 1;
}
