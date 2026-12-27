// Copyright (C) 2011 Barry Duncan. All Rights Reserved.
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
//   each packed file keeps its name, so a lookup can check it (see FastFile.cpp)
// Modified 2026-11-05 for the AvP port:
//   adds FF_FileIsThere

#ifndef _FastFile_h_
#define _FastFile_h_

#include <stdint.h>
#include <string>

// Where a file is in a fast file: which fast file, where its data starts, how long it is, and its name in lower case with forward slashes.
struct FastFileHandle
{
	int32_t  fastFileIndex;
	uint32_t fileOffset;    // nBytes offset into fast file where actual file data starts
	uint32_t fileSize;

	std::string fileName;   // the file's name in the fast file (lowercase, '/' separators), checked by FF_Find
};

// Finds the fast files, those named *.FFL in the fast file folder, leaving out common.ffl, and reads the list of files in each into the table. False if none were found.
bool FF_Init();
// The place of a file in the fast files, found by its name in lower case through the hash table, or none if it is not in one, or if the fast files have not been started. A name longer than any packed file's is not looked for.
FastFileHandle* FF_Find(const std::string &fileName);

// Is this file there to be read, loose in the game's folder or packed in a fast file? Those are the two places FileStream::Open looks. It writes nothing either way, so it's the way to ask about a file that's allowed
// not to be there, such as a texture's hand-made map. Use FF_Find, or just open it, for a file that should be there, so that the log says if it isn't.
bool FF_FileIsThere(const std::string &fileName);
// The name of the fast file that has this number.
const std::string & FF_GetFastFileName(int32_t fastFileIndex);

#endif
