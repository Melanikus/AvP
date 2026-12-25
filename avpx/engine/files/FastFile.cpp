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
//   every packed file's name is checked when a file is looked up, so a damaged archive cannot hand back the
//   wrong file; reading the list of packed files stops at the end of the archive, whatever count it claims
// Modified 2026-11-05 for the AvP port:
//   FF_FileIsThere asks whether a file is there and writes nothing, for a file that's allowed not to be
//   a packed file that says it runs past the end of its archive is left out
// Modified 2026-12-18 for the AvP port (Windows x64, AvP #471):
//   a packed file's name is held to kLongestPackedName letters, and a name asked for that is longer can't be packed

#include "FastFile.h"
#include "FileStream.h"
#include "utilities.h"
#include "console.h"
#include <algorithm>
#include "MurmurHash3.h" 

// Fast file signature
const int RFFL = 'RFFL';

// How many places the table of files in the fast files has.
const int hashTableSize = 2600;

// hash table to store fast file entries
std::vector<std::vector<FastFileHandle> > fastFileHandles;

// store the names of all .fll files available
std::vector<std::string> fastFiles;
// The folder the fast files are kept in, fastfile/.
static const std::string directoryName = "fastfile/";

// the size of the main fast file header, consisting of DWORDS (signature, version, nFiles, nHeaderBytes, nDataBytes)
const int kMainHeaderSize = 20;

// The longest name a packed file may have: a path that fits Windows' MAX_PATH (260 with its ending zero). The game's own 2,831 packed files
// have names of 68 letters at most (Tex47.FFL, measured 2026-12-18). A name comes from the archive, which can come from anywhere: with no
// limit, a name with no end grows until memory runs out, and on the 64-bit build, past 2 GB, it reaches MurmurHash3_x86_32, whose length is an int.
static const size_t kLongestPackedName = 259;

// total number of files found within all fast files
static uint32_t fileCount = 0;

// True once at least one fast file has been found and read.
static bool isInited = false;

// Opens one fast file, checks its signature and version, and adds the name of each file in it, with where its data is, to the table. A name that runs on past what a packed file's can be ends the reading of that archive, and the files before it stay.
static bool FF_Open(const std::string &fastFileName, int32_t fastFileIndex);

// pass this function the name of a file within a fast file you want to find (eg comp1.wav) and it'll return
// a handle to the file if it exists in a known fast file, or a null handle if file doesn't exist in a known fast file,
// or also null if the fast file system hasn't been initialised. sayIfNotThere is whether a missing file matters enough to write an error.
static FastFileHandle* FF_Search(const std::string &fileName, bool sayIfNotThere)
{
	if (!isInited) {
		return NULL;
	}

	// there can be many variations on the case of a filename (either hardcoded in code or in a RIF file, so we always force our filenames to lowercase
	// before we store them in our file list, and then lowercase our search filename so we'll get a match regardless of the cases.
	// e.g. so 'TEST.RIM' gets changed to 'test.rim' will match our stored 'test.rim' in the file list map but might actually have been "Test.Rim"
	std::string lowercaseFileName = fileName;
	std::transform(lowercaseFileName.begin(), lowercaseFileName.end(), lowercaseFileName.begin(), tolower);

	// a name longer than any packed file's can't be one, and its length then always fits MurmurHash3_x86_32's int
	if (lowercaseFileName.length() > kLongestPackedName) {
		return NULL;
	}

	// hash the file name
	uint32_t hash;
	MurmurHash3_x86_32(lowercaseFileName.c_str(), static_cast<int>(lowercaseFileName.length()), 0, &hash);

	// mod with table size
	hash = hash % hashTableSize;

	int32_t nEntries = fastFileHandles[hash].size();

	// no entry in hash table for this file
	if (nEntries == 0) {
		return NULL;
	}

	/*
		* We use separate chaining to resolve collisions. Every entry stores its file name (FF_Open), so search
		* backwards through the chain (the last match wins, as before) and check the name of every entry.
		* Entry 0 used to be stored without a name and returned unchecked, so a file that is not in any
		* fast file but hashes to a used location got entry 0, i.e. some other file.
	*/
	for (int i = (nEntries-1); i >= 0; i--)
	{
		if (fastFileHandles[hash][i].fileName == lowercaseFileName) {
			return &fastFileHandles[hash][i];
		}
	}

	// not in any fast file. The old code returned entry 0 here: log what it would have returned
	if (sayIfNotThere)
	{
		Con_PrintError("FF_Find - '" + fileName + "' is not in a fast file (before, this lookup returned '" + fastFileHandles[hash][0].fileName + "' from " + FF_GetFastFileName(fastFileHandles[hash][0].fastFileIndex) + ")");
	}

	return NULL;
}

// The place of a file in the fast files, found by its name in lower case through the hash table, or none if it is not in one, or if the fast files have not been started. A name longer than any packed file's is not looked for.
FastFileHandle* FF_Find(const std::string &fileName)
{
	return FF_Search(fileName, true);
}

// Whether a file is there to be read, loose in the game's folder or in a fast file. It writes nothing to the log either way.
bool FF_FileIsThere(const std::string &fileName)
{
	return DoesFileExist(fileName) || FF_Search(fileName, false) != NULL;
}

// The name of the fast file that has this number.
const std::string & FF_GetFastFileName(int32_t fastFileIndex)
{
	return fastFiles[fastFileIndex];
}

// initialise the fast file system. searches the current folder for all .FFL files and parses their
// contents for all files available within.
// TODO: should be passing a string containing the folder to search within, eg standard AvP folder "fastfile" ?
bool FF_Init()
{
	Con_PrintMessage("Initialising Fast File system...");

	fastFileHandles.resize(hashTableSize);

	if (FindFiles(directoryName + "*.FFL", fastFiles))
	{
		// common.ffl isn't a real fast file, so lets remove it
		if (fastFiles[0] == "common.ffl") {
			fastFiles.erase(fastFiles.begin());
		}

		for (size_t i = 0; i < fastFiles.size(); i++)
		{
			fastFiles[i] = directoryName + fastFiles[i];
			FF_Open(fastFiles[i], i);
		}

		// only set to true if some fast files were found and loaded
		isInited = true;

		Con_PrintMessage("Found " + Util::IntToString(fastFiles.size()) + " Fast Files, containing " + Util::IntToString(fileCount) + " files");

		return true;
	}

	Con_PrintMessage("No Fast Files found");

	// if we got here, we found no fast files to load
	return false;
}

// takes in the file name of a fast file, opens it and parses header information and adds all file entries to an std::map
static bool FF_Open(const std::string &fastFileName, int32_t fastFileIndex)
{
	FileStream file;
	file.Open(fastFileName, FileStream::FileRead, FileStream::SkipFastFileCheck);

	if (!file.IsGood()) {
		return false;
	}

	// read and check file signature
	uint32_t signature = file.GetUint32BE();
	if (signature != RFFL) {
		// report error
		return false;
	}

	uint32_t version = file.GetUint32LE();
	if (version > 0) {
		// we don't support versions other than 0 (and I don't think they actually exist..)
		return false;
	}

	// number of files available within the fast file
	uint32_t nFiles = file.GetUint32LE();

	fileCount += nFiles;

	uint32_t nHeaderBytes = file.GetUint32LE(); // total bytes of file data header in fast file
	uint32_t nDataBytes   = file.GetUint32LE(); // we don't need this

	uint64_t const archiveBytes = file.GetFileSize();
	bool saidSomeRunPast = false;

	std::string requestedFile;

	// nFiles comes from the file, so a damaged archive can claim billions of files. Stop when the file runs out, or
	// this would go on adding empty entries long after there was anything left to read.
	for (uint32_t i = 0; i < nFiles && !file.RanOutOfData(); i++)
	{
		// read file header
		uint32_t dataOffset = file.GetUint32LE();
		uint32_t fileLength = file.GetUint32LE(); // size of the file data

		// read in the file name until we hit the null terminator, or it is longer than any packed file's may be
		while (file.PeekByte() != '\0' && requestedFile.size() <= kLongestPackedName)	{
			requestedFile += file.GetByte();
		}

		// Where a name runs on, the list can't be read any further: where the next file starts isn't known. The files before it stay.
		if (requestedFile.size() > kLongestPackedName)
		{
			Con_PrintError(fastFileName + " lists a file whose name is longer than " + std::to_string(kLongestPackedName) + " letters, so the rest of its list is left out");
			break;
		}

		// skip string null terminator
		file.GetByte();

		size_t stringLength = requestedFile.size();
		uint32_t alignedStringLength = (stringLength + 4) &~3;
		uint32_t bytesToSkip = alignedStringLength - stringLength - 1;

		// skip the 4 byte align pad bytes
		while (bytesToSkip) {
			file.GetByte();
			bytesToSkip--;
		}

		// Where it is and how long it is come from the archive, which can come from anywhere. Added up in a number too large to wrap round, one that can't be there is left out here, so that
		// nothing can ask for it later. The game's own 2,548 packed files are all inside their archives, and the last in each ends exactly at its end.
		if (kMainHeaderSize + (uint64_t)nHeaderBytes + dataOffset + fileLength > archiveBytes)
		{
			if (!saidSomeRunPast)
			{
				saidSomeRunPast = true;
				Con_PrintError(fastFileName + " lists a file that runs past its end, so it's left out, along with any more like it: " + requestedFile);
			}

			requestedFile.clear();
			continue;
		}

		// the actual data offset - skip past main header plus total bytes for all file headers
		uint32_t realFileOffset = kMainHeaderSize + nHeaderBytes + dataOffset;

		// add file handle to map
		FastFileHandle newHandle;
		newHandle.fastFileIndex = fastFileIndex;
		newHandle.fileOffset = realFileOffset;
		newHandle.fileSize   = fileLength;

		// make the whole filename string lowercase and change '\\' to '/'
		std::transform(requestedFile.begin(), requestedFile.end(), requestedFile.begin(), Util::LowercaseAndChangeSlash);

		// hash the file name
		uint32_t hash;
		MurmurHash3_x86_32(requestedFile.c_str(), static_cast<int>(requestedFile.length()), 0, &hash);

		// mod with table size
		hash = hash % hashTableSize;

		// store the file name for every entry (it used to be stored only for the 2nd and later entries of a location),
		// so FF_Find can check the name of each one
		newHandle.fileName = requestedFile;

		fastFileHandles[hash].push_back(newHandle);

		requestedFile.clear();
	}

	return true;
}
