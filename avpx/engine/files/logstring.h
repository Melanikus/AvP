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
//   declares DxErrorToString and LogErrorStringC (see logString.cpp)

#ifndef LOGSTRING_H
#define LOGSTRING_H

#include <string>
#include <sstream>
#include <fstream>
#include "os_header.h"

// Starts the log afresh: the logs of earlier runs move along by one and this run's file is empty. If the save folder could not be found or made, the log says why now that it can write.
void ClearLog();
// Puts one line in the log. It goes on a waiting list in memory and is written by the log's own thread.
void WriteToLog(const std::string &logLine);
void WriteErrorToLog(const std::string &logLine);   // writes this and everything waiting ahead of it, here and now, so that a crash can't lose them
void LogTakeWriteTimes(int *writes, float *slowestMilliseconds, int *linesLost);   // since the last time this was asked
// Logs a Direct3D result with its name and the line and file where it was found, as an error.
void LogDxError(HRESULT hr, int LINE, const char* FILE);
std::string DxErrorToString(HRESULT hr); // name + system message of a Direct3D / D3DX / COM result (replaces dxerr)
// Logs an error line; with a line and file when they are given.
void LogErrorString(const std::string &errorString, int LINE, const char* FILE);
// Logs an error line; with a line and file when they are given.
void LogErrorString(const std::string &errorString);
void LogErrorStringC(const char *errorString); // same, for files that do not include the C++ string headers
// Logs a debug message: with a line and file when they are given.
void LogDebugString(const std::string &debugString, int LINE, const char* FILE);
// Logs a debug message: with a line and file when they are given.
void LogDebugString(const std::string &debugString);
// The last error line that was logged.
const std::string& GetLastErrorMessage();
// Logs one line of the game's story, with a new line added.
void LogString(const std::string &logString);

#ifndef _WIN32
// LINUX: a crash writes the lines still waiting in memory first, as Windows' crash filter does, but a signal handler may take no lock, so a thread of the log does it for the handler.
// This starts that thread. It waits on a pipe: a byte on *wakeDescriptor makes it write what is waiting (it only TRIES the locks, for a moment: whatever crashed may hold one),
// and it then puts a byte on *answerDescriptor. The descriptors are the program's to keep open for good; the wake one is made non-blocking, so writing to it never waits. False when
// the log could not be made, it was started already, or the system gave no pipe or thread. Call it once, from the main thread, at the program's start: it is not guarded against two threads calling it at once.
bool LogStartCrashFlush(int *wakeDescriptor, int *answerDescriptor);
#endif

#endif // include guard
