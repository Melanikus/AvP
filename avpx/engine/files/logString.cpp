// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// Modified 2026-11-03 for the AvP port:
//   adds DxErrorToString, which turns a DirectX error code into readable text (it replaces an old DirectX
//   SDK library), and LogErrorStringC, which writes a log line from code that does not use C++ strings
// Modified 2026-11-04 for the AvP port:
//   lines are written by a thread of their own, so a slow disk or a virus scanner can't hold up the game
// Modified 2026-11-05 for the AvP port:
//   if the save folder couldn't be found or made, the log says why as soon as it can write
// Modified 2026-11-07 for the AvP port:
//   the last logs are kept as avp_log.1.txt to avp_log.5.txt, and only a plain file is ever written to (log_files.h); a crash writes what
//   it was and the places on the stack, as file names and distances, straight to the file without waiting for a lock
//   every line, and the crash lines, leave out the player's Windows user name, computer name, folders and network addresses
//   every line is handed to the level's own log too, once the player is left out of it; the level's log keeps lines only while a level
//   is loading (level_log.h)
// Modified 2026-12-06 for the AvP port:
//   a line is written only if the level's log says it goes in: while one file is copied into the game, only its first lines are,
//   errors too, and the rest are counted (level_log.h kFileMostLogLines)
// Modified 2026-12-15 for the AvP port:
//   the writer's locks, wake-up and thread are the C++ library's (std::recursive_mutex, std::condition_variable, std::thread), not Windows' own,
//   so the same code runs on every system; the crash writer below is still the Windows one

#include "logstring.h"
#include "renderer.h"
#ifdef USE_D3D9
#include "d3_func.h"   // DxErrorToString reads Direct3D 9's own error numbers (Modified 2026-12-15 for the AvP port: renderer.h no longer takes it in)
#endif
#include "utilities.h"
#include "frame_timing.h"
#include "level_log.h"
#include "log_files.h"
#include "platform_time.h"

#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#endif

#include <condition_variable>
#include <mutex>
#include <system_error>
#include <thread>

#ifdef _XBOX
	#include "D3dx8core.h"
	// The log file's name on the Xbox: avp_log.txt on drive d.
	std::string logFilename = "d:\\avp_log.txt";
#else
	// The name of the log file, avp_log.txt, inside the save folder.
	std::string logFilename = "avp_log.txt";
#endif

// The last error line that was logged, kept for GetLastErrorMessage.
static std::string lastError;

#if defined(USE_D3D9) && !defined(_XBOX)   // the Direct3D 9 error names: only where there is Direct3D 9 (Modified 2026-12-15 for the AvP port: it was _WIN32)
// Replacement for the DirectX SDK's dxerr library (DXGetErrorString / DXGetErrorDescription), which is not part
// of the Windows 10 SDK: the symbolic name of the common Direct3D 9, D3DX9 and COM results (or the hex value),
// followed by the system's message for the code when Windows has one.
std::string DxErrorToString(HRESULT hr)
{
	const char *name = 0;
	switch (hr)
	{
#define DXERR_CASE(x) case x: name = #x; break;
		DXERR_CASE(D3DERR_WRONGTEXTUREFORMAT)
		DXERR_CASE(D3DERR_UNSUPPORTEDCOLOROPERATION)
		DXERR_CASE(D3DERR_UNSUPPORTEDCOLORARG)
		DXERR_CASE(D3DERR_UNSUPPORTEDALPHAOPERATION)
		DXERR_CASE(D3DERR_UNSUPPORTEDALPHAARG)
		DXERR_CASE(D3DERR_TOOMANYOPERATIONS)
		DXERR_CASE(D3DERR_CONFLICTINGTEXTUREFILTER)
		DXERR_CASE(D3DERR_UNSUPPORTEDFACTORVALUE)
		DXERR_CASE(D3DERR_CONFLICTINGRENDERSTATE)
		DXERR_CASE(D3DERR_UNSUPPORTEDTEXTUREFILTER)
		DXERR_CASE(D3DERR_CONFLICTINGTEXTUREPALETTE)
		DXERR_CASE(D3DERR_DRIVERINTERNALERROR)
		DXERR_CASE(D3DERR_NOTFOUND)
		DXERR_CASE(D3DERR_MOREDATA)
		DXERR_CASE(D3DERR_DEVICELOST)
		DXERR_CASE(D3DERR_DEVICENOTRESET)
		DXERR_CASE(D3DERR_NOTAVAILABLE)
		DXERR_CASE(D3DERR_OUTOFVIDEOMEMORY)
		DXERR_CASE(D3DERR_INVALIDDEVICE)
		DXERR_CASE(D3DERR_INVALIDCALL)
		DXERR_CASE(D3DERR_DRIVERINVALIDCALL)
		DXERR_CASE(D3DERR_WASSTILLDRAWING)
		DXERR_CASE(D3DXERR_CANNOTMODIFYINDEXBUFFER)
		DXERR_CASE(D3DXERR_INVALIDMESH)
		DXERR_CASE(D3DXERR_CANNOTATTRSORT)
		DXERR_CASE(D3DXERR_SKINNINGNOTSUPPORTED)
		DXERR_CASE(D3DXERR_TOOMANYINFLUENCES)
		DXERR_CASE(D3DXERR_INVALIDDATA)
		DXERR_CASE(D3DXERR_LOADEDMESHASNODATA)
		DXERR_CASE(D3DXERR_DUPLICATENAMEDFRAGMENT)
		DXERR_CASE(D3DXERR_CANNOTREMOVELASTITEM)
		DXERR_CASE(E_OUTOFMEMORY)
		DXERR_CASE(E_INVALIDARG)
		DXERR_CASE(E_NOTIMPL)
		DXERR_CASE(E_FAIL)
#undef DXERR_CASE
		default:
			break;
	}

	std::ostringstream out;
	if (name) {
		out << name;
	}
	else {
		out << "HRESULT 0x" << std::hex << std::uppercase << (unsigned long)hr;
	}

	char *message = 0;
	DWORD length = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
	                              NULL, (DWORD)hr, 0, (LPSTR)&message, 0, NULL);
	if (length && message)
	{
		std::string text(message, length);
		while (!text.empty() && (text[text.size() - 1] == '\r' || text[text.size() - 1] == '\n' || text[text.size() - 1] == ' ')) {
			text.erase(text.size() - 1);
		}
		out << " - " << text;
	}
	if (message) {
		LocalFree(message);
	}

	return out.str();
}
#else
// No Direct3D 9, so no Direct3D 9 error names: the number is said, in hex (Added 2026-12-15 for the AvP port: the OpenGL programs, on Linux and on Windows)
#include <stdio.h>
// The words for a Direct3D, D3DX or COM result: its name, or its number in hex when it has none, and the system's own message for it if Windows has one. A program with no Direct3D 9 gives the number only.
std::string DxErrorToString(HRESULT hr)
{
	char text[48];

	snprintf(text, sizeof(text), "result 0x%08X", (unsigned int)hr);
	return std::string(text);
}
#endif

// The last error line that was logged.
const std::string& GetLastErrorMessage()
{
	return lastError;
}

#ifdef _XBOX

// The Xbox build's: empties the log file.
void ClearLog()
{
	std::string filePath(GetSaveFolderPath());
	filePath += logFilename;

	std::ofstream file(filePath.c_str(), std::ios::out);
}

// The Xbox build's: appends the line to the log file, opening and closing the file each time.
void WriteToLog(const std::string &logLine)
{
	std::string filePath(GetSaveFolderPath());
	filePath += logFilename;

	std::ofstream file(filePath.c_str(), std::ios::out | std::ios::app);

	file << logLine;
#if _DEBUG
	OutputDebugString(logLine.c_str());
#endif
	file.close();
}

// The Xbox build's: the same as WriteToLog.
void WriteErrorToLog(const std::string &logLine)
{
	WriteToLog(logLine);
}

// The Xbox build's: says nothing was measured, with no writes, no time and no lines lost.
void LogTakeWriteTimes(int *writes, float *slowestMilliseconds, int *linesLost)
{
	*writes = 0;
	*slowestMilliseconds = 0.0f;
	*linesLost = 0;
}

#else

// THE LOG'S WRITER
//
// The log used to open its file, write one line and close it, every line, on the game's own thread. A report is about 25 lines, and a virus scanner
// can look at a file each time it's closed, so writing the log could stop the game. Now a line only goes into a waiting list in memory, which takes
// next to no time, and a thread of its own writes the list out, with the file left open.
//
// A line in memory is lost if the game dies, and those can be the lines that matter most. So errors are written at once, on the spot, along with
// everything waiting ahead of them. And if the game crashes, or ends, the list is written then. What's written goes to Windows, which keeps it even
// if the game's gone. If the disk stops altogether, the list stops growing at kMostWaiting, and the log says how much it lost.
class LogWriter
{
public:
	// Finds where the log goes and what every line leaves out about the player, then starts the log's own thread; with no thread to be had, lines are written as they come.
	LogWriter() : wakeIsSet(false), hasThread(false), file(INVALID_HANDLE_VALUE), writes(0), slowest(0.0), linesLost(0)
	{
		ticksPerSecond = Platform_TicksPerSecond();

		// no folder means the current one: the log is only worth so much, and it mustn't be why the game won't start
		filePath = GetSaveFolderPath();
		filePath += logFilename;

		// What every line leaves out about the player: their folders, names and addresses (log_files.h). Found before any line is written.
		LogFiles_PrivateGather(privateThings, GetSaveFolderPath());

		// The thread runs for as long as the game does, and nothing waits for it at the end. With no thread to be had, a line is written on the spot (Add).
		try
		{
			std::thread(&LogWriter::WriterThread, this).detach();
			hasThread = true;
		}
		catch (const std::system_error &)
		{
		}
	}

	// mustGoIn is for errors, which go on the list even if it's full. Every line that reaches the file comes through here, and the player is
	// left out of it first, before it waits anywhere.
	void Add(const std::string &line, bool mustGoIn)
	{
		std::string const written = LogFiles_LeaveOutThePlayer(line, privateThings);

		// The level's own log gets the line as it's written here, with the player already left out (level_log.h). An error is one that must go in.
		// It also says whether the line goes in this log: while one file is copied into the game, only its first lines do, errors too, and
		// the rest are counted (level_log.h kFileMostLogLines), because a file can repeat what makes a line as often as it likes.
		bool const goesInTheLog = LevelLog_NoteLine(written, mustGoIn);

		if (!goesInTheLog)
		{
			return;
		}

		listLock.lock();

		if (!mustGoIn && waiting.size() + written.size() > kMostWaiting)
		{
			linesLost++;
		}
		else
		{
			waiting += written;
		}

		listLock.unlock();

		// with no thread to do it, this is the old way: write it here and now
		if (hasThread)
		{
			Wake();
		}
		else
		{
			WriteWaiting();
		}
	}

	// Writes out what is waiting in the list: the list is swapped for an empty one and the file is written from it, with the file's lock held.
	void WriteWaiting()
	{
		fileLock.lock();
		WriteListToFile();
		fileLock.unlock();
	}

	// For a crash. Whatever crashed may be holding a lock, and waiting for it for ever would hang the crash, so this only tries, for a moment, in case
	// the writer thread is halfway through a write. The list's lock is kept once it's been won: if it were let go, another thread could take it and
	// stop on the same broken memory that caused the crash. It's fine to take it again below, because these locks are recursive: a thread can hold one twice over.
	void WriteWaitingIfFree()
	{
		for (int tries = 0; tries < kCrashTries; tries++)
		{
			if (fileLock.try_lock())
			{
				if (listLock.try_lock())
				{
					WriteListToFile();
					listLock.unlock();
					fileLock.unlock();
					return;
				}

				fileLock.unlock();
			}

			Platform_Sleep(1);
		}
	}

	// Starts the run's log: moves the earlier logs along by one, and opens a fresh, empty file.
	void Empty()
	{
		fileLock.lock();

		listLock.lock();
		waiting.clear();
		listLock.unlock();

		if (file != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
		}

		// The last run's log, and the ones before it, are kept: they move along by one, and this run starts a fresh one (log_files.h)
		LogFiles_MoveAlong(filePath);
		LogFiles_Empty(filePath);

		fileLock.unlock();
	}

	// For a crash: these words go straight to the file, with a handle of their own, so no lock is needed. Whatever crashed may be holding one.
	// They're only file names and numbers, but they go through the same leaving out as every other line, in a buffer kept for it, so that
	// nothing is asked of memory while the game is crashing.
	void WriteCrashWords(const char *words)
	{
		LogFiles_LeaveOutThePlayer(words, privateThings, crashWritten, sizeof(crashWritten));

		HANDLE const crashFile = LogFiles_OpenToAdd(filePath);

		if (crashFile != INVALID_HANDLE_VALUE)
		{
			DWORD written = 0;
			WriteFile(crashFile, crashWritten, (DWORD)strlen(crashWritten), &written, NULL);
			CloseHandle(crashFile);
		}
	}

	// Gives the count of writes, the slowest write in milliseconds and the lines lost, and starts counting again.
	void TakeWriteTimes(int *writesDone, float *slowestMilliseconds, int *lost)
	{
		listLock.lock();
		*writesDone = writes;
		*slowestMilliseconds = (float)slowest;
		*lost = linesLost;
		writes = 0;
		slowest = 0.0;
		linesLost = 0;
		listLock.unlock();
	}

private:
	static const size_t kMostWaiting = 4 * 1024 * 1024;
	static const int kCrashTries = 200;   // a millisecond each

	// Tells the writer thread there is something waiting. Like a Windows event that resets itself: a wake-up that comes while the writer is busy is
	// kept, and one wake-up answers any number of lines.
	void Wake()
	{
		{
			std::lock_guard<std::mutex> hold(wakeLock);
			wakeIsSet = true;
		}

		wakeSignal.notify_one();
	}

	// The log's own thread: it waits until a line is waiting, writes the list out, and goes back to waiting, for as long as the game runs.
	void WriterThread()
	{
		for (;;)
		{
			{
				std::unique_lock<std::mutex> hold(wakeLock);
				wakeSignal.wait(hold, [this] { return wakeIsSet; });
				wakeIsSet = false;
			}

			WriteWaiting();
		}
	}

	// The file lock has to be held. Swapping the two lists takes no time, so the game never waits for the disk through the list's lock.
	void WriteListToFile()
	{
		listLock.lock();
		beingWritten.swap(waiting);
		listLock.unlock();

		if (beingWritten.empty())
		{
			return;
		}

		int64_t started, finished;
		started = Platform_Ticks();

		// Only a plain file is written to: a folder or a link in the log's place gets nothing
		if (file == INVALID_HANDLE_VALUE)
		{
			file = LogFiles_OpenToAdd(filePath);
		}

		if (file != INVALID_HANDLE_VALUE)
		{
			DWORD written = 0;
			WriteFile(file, beingWritten.data(), (DWORD)beingWritten.size(), &written, NULL);
		}

#if _DEBUG
		OutputDebugString(beingWritten.c_str());
#endif
		beingWritten.clear();

		finished = Platform_Ticks();

		double const milliseconds = (double)(finished - started) * 1000.0 / (double)ticksPerSecond;

		listLock.lock();
		writes++;
		slowest = (milliseconds > slowest) ? milliseconds : slowest;
		listLock.unlock();
	}

	std::recursive_mutex listLock;   // guards the waiting list and the counts (a recursive lock: the crash writer takes it twice)
	std::recursive_mutex fileLock;   // guards the file and the list being written
	std::mutex wakeLock;             // guards wakeIsSet
	std::condition_variable wakeSignal;
	bool wakeIsSet;                  // something is waiting and the writer thread hasn't been told yet
	bool hasThread;
	std::string waiting;
	std::string beingWritten;
	std::string filePath;
	LogFiles_Private privateThings;   // found once, before any line, and only read after that, so no lock is needed for it
	char crashWritten[8192];          // the crash words with the player left out: they can come out longer than they went in
	HANDLE file;
	int64_t ticksPerSecond;
	int writes;
	double slowest;
	int linesLost;
};

// The one writer of the log. It is made on first use and never given back, because it has to outlive everything that may still write to the log as the game ends.
static LogWriter *logWriter = 0;

#ifdef _WIN32
// The crash writer is Windows' (its exception filter and its stack walk). A Linux one, from the signals a crash raises, comes with the platform step for it.
static LPTOP_LEVEL_EXCEPTION_FILTER filterBeforeOurs = 0;

// Kept here rather than on the stack, because a crash can be the stack running out
static void *crashPlaces[kLogFilesMostCrashPlaces];
// Room for the words a crash writes, kept here and not on the stack, since a crash can be the stack running out.
static char crashWords[4096];

// Windows' crash filter: writes what was waiting in the log, then what crashed and where, as file names and distances to look up in the .map kept with the build, and then passes the crash on to the filter that was there before.
static LONG WINAPI WriteLogBeforeCrash(EXCEPTION_POINTERS *crash)
{
	if (logWriter)
	{
		// What was waiting first, so the lines stay in order, then what crashed and where
		logWriter->WriteWaitingIfFree();

		// Windows gives the places on this thread's stack, starting here, so they go back through the code that crashed. Each is written
		// as a file name and a distance into it, to be looked up in the .map kept beside the build.
		USHORT const count = RtlCaptureStackBackTrace(0, kLogFilesMostCrashPlaces, crashPlaces, NULL);
		LogFiles_DescribeCrash(crash->ExceptionRecord->ExceptionCode, crash->ExceptionRecord->ExceptionAddress, crashPlaces, count, crashWords, sizeof(crashWords));
		logWriter->WriteCrashWords(crashWords);
	}

	return filterBeforeOurs ? filterBeforeOurs(crash) : EXCEPTION_CONTINUE_SEARCH;
}
#endif

#ifndef _WIN32
// The Linux crash writer's half that is in this file (the signal handler is the program's own: the editor's, in its crash record). A thread waits for one byte, then writes what the log has waiting
// (the same try-and-give-up as Windows' filter) and sends one byte back. Its work is the same whoever wakes it.
static void CrashFlushThread(int wakeRead, int answerWrite)
{
	for (;;)
	{
		char byte;
		ssize_t const got = read(wakeRead, &byte, 1);

		if (got < 0 && errno == EINTR)
		{
			continue;
		}

		if (got <= 0)
		{
			return;   // the other end is gone
		}

		if (logWriter)
		{
			logWriter->WriteWaitingIfFree();
		}

		ssize_t const wrote = write(answerWrite, "k", 1);

		(void)wrote;
	}
}
#endif

// Writes what is still waiting in the log as the game ends.
static void WriteLogAtExit()
{
	logWriter->WriteWaiting();
}

// It's never given back: it has to outlive everything that might still write to the log as the game ends. It can give back nothing, while it's being
// made, so that a line written from inside that doesn't come straight back here. Such a line would be lost, so finding the save folder keeps what went wrong, and ClearLog says it.
static LogWriter *TheLogWriter()
{
	static bool beingMade = false;

	if (!logWriter && !beingMade)
	{
		beingMade = true;
		logWriter = new LogWriter;
#ifdef _WIN32
		filterBeforeOurs = SetUnhandledExceptionFilter(WriteLogBeforeCrash);
#endif
		atexit(WriteLogAtExit);
	}

	return logWriter;
}

#ifndef _WIN32
// For a program that is not Windows: makes the two pipes a crash handler uses to tell the log's thread to write what is waiting. Gives the descriptor to write to and the one to read the answer from. False if it was done before or the pipes cannot be made.
bool LogStartCrashFlush(int *wakeDescriptor, int *answerDescriptor)
{
	static bool started = false;   // read and set without a lock: called once, from the main thread, at the program's start (logstring.h)

	if (started || !wakeDescriptor || !answerDescriptor || !TheLogWriter())
	{
		return false;
	}

	int wake[2], answer[2];

	if (pipe2(wake, O_CLOEXEC) != 0)
	{
		return false;
	}

	if (pipe2(answer, O_CLOEXEC | O_NONBLOCK) != 0)
	{
		close(wake[0]);
		close(wake[1]);
		return false;
	}

	fcntl(wake[1], F_SETFL, O_NONBLOCK);   // the writing end never waits: a full pipe is a thread that is not reading, and the handler goes on

	try
	{
		std::thread(CrashFlushThread, wake[0], answer[1]).detach();
	}
	catch (const std::system_error &)
	{
		close(wake[0]);
		close(wake[1]);
		close(answer[0]);
		close(answer[1]);
		return false;
	}

	started = true;
	*wakeDescriptor = wake[1];
	*answerDescriptor = answer[0];
	return true;
}
#endif

// Starts the log afresh: the logs of earlier runs move along by one and this run's file is empty. If the save folder could not be found or made, the log says why now that it can write.
void ClearLog()
{
	if (LogWriter *writer = TheLogWriter())
	{
		writer->Empty();
	}

	// Making the log asked for the save folder, and if that went wrong, there was no log yet to say so in. It's said here and not when the log is made, because this empties whatever came before it,
	// and it's the first thing the game does (WinMain in winmain.cpp).
	if (char const *const problem = GetSaveFolderProblem())
	{
		LogErrorString(problem);
	}
}

// Puts one line in the log. It goes on a waiting list in memory and is written by the log's own thread.
void WriteToLog(const std::string &logLine)
{
	ProcessorStageClock clock(kProcessorLog);

	if (LogWriter *writer = TheLogWriter())
	{
		writer->Add(logLine, false);
	}
}

// Puts one line in the log and writes it at once, with everything waiting before it, so that a crash cannot lose it.
void WriteErrorToLog(const std::string &logLine)
{
	ProcessorStageClock clock(kProcessorLog);

	if (LogWriter *writer = TheLogWriter())
	{
		writer->Add(logLine, true);
		writer->WriteWaiting();
	}
}

// Says how many writes the log's thread has done, the slowest one in milliseconds and how many lines were lost because the disk stopped, since the last time it was asked.
void LogTakeWriteTimes(int *writes, float *slowestMilliseconds, int *linesLost)
{
	*writes = 0;
	*slowestMilliseconds = 0.0f;
	*linesLost = 0;

	if (LogWriter *writer = TheLogWriter())
	{
		writer->TakeWriteTimes(writes, slowestMilliseconds, linesLost);
	}
}

#endif

// Logs a Direct3D result with its name and the line and file where it was found, as an error.
void LogDxError(HRESULT hr, int LINE, const char* FILE)
{
	std::string temp = "DirectX Error! : ";

#ifdef _XBOX
	char buffer[60];
	D3DXGetErrorString(hr, LPSTR(&buffer), 60);
	temp.append(buffer);
#else
	temp.append(DxErrorToString(hr));
#endif
	temp.append(" Line: ");
	temp.append(Util::IntToString(LINE));
	temp.append(" File: ");
	temp.append(FILE);
	temp.append("\n");
	WriteErrorToLog("\t" + temp);

	lastError = temp;
}

// logs a string to file, stating line number of error, and source file it occured in
void LogErrorString(const std::string &errorString, int LINE, const char* FILE)
{
	std::string temp = "Error: " + errorString + " Line: " + Util::IntToString(LINE) + " File: " + FILE + "\n";
	WriteErrorToLog("\t" + temp);

	lastError = temp;
}

// more basic version of above function. just log a string.
void LogErrorString(const std::string &errorString)
{
	std::string temp = "Error: " + errorString + "\n";
	WriteErrorToLog("\t" + temp);

	lastError = temp;
}

// the same for a C string, for callers that do not include <string>
void LogErrorStringC(const char *errorString)
{
	LogErrorString(std::string(errorString ? errorString : ""));
}

// Logs a debug message: with a line and file when they are given.
void LogDebugString(const std::string &debugString, int LINE, const char* FILE)
{
	std::string temp = "Debug message: " + debugString + " Line: " + Util::IntToString(LINE) + " File: " + FILE + "\n";
	WriteToLog("\t" + temp);
}

// Logs a debug message: with a line and file when they are given.
void LogDebugString(const std::string &debugString)
{
	// TODO - can specify a flag on cmd args to print these or not?
	std::string temp = debugString + "\n";
	WriteToLog(temp);
}

// Logs one line of the game's story, with a new line added.
void LogString(const std::string &logString)
{
	std::string temp = logString + "\n";
	WriteToLog(temp);
}
