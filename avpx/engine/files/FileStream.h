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

// Modified 2026-11-04 by Melanikus for the AvP port:
//   adds RanOutOfData, which says that a read reached the end of the file
// Modified 2026-11-23 by Melanikus (Drake) for the AvP port (card 6):
//   adds WhyNotOpened, which says in words why a file couldn't be opened to be written (a link, a second name, a device, ...)
// Modified 2026-11-23 by Melanikus (Frost) for the AvP port:
//   adds ReadsMade, how many reads the stream has asked Windows for (rim_test counts the reads a picture takes)
//   adds Identity, which file the stream has open (the placement picker's picture cache keys by it)
// Modified 2026-12-18 for the AvP port (Windows x64, AvP #471):
//   adds InputFile_SizeIsReadable, which the game's ways of opening a file to read ask before any of it is read (input_file_size.h)

#ifndef _FileStream_h_
#define _FileStream_h_

// open - read and write mode (text or just binary?)

// read and write functions

// search directories?

// handle SaveFolderPath for win32?

// append "D:/" for xbox?

// delete file?

#include "os_header.h"

#include <stdio.h>
#include <string>
#include <vector>
#include <stdint.h>

// WHICH FILE A STREAM HAS OPEN (added 2026-11-23 by Melanikus (Frost) for the AvP port; Bishop 2's rule for the editor's placement picker, which keeps each
// picture it has read for the sitting: "key each entry by the judged file itself, its path as judged plus its identity, never by the name alone"). The disk's
// serial number and the file's own number on that disk, asked of the very handle the stream reads (GetFileInformationByHandle), and, for a file inside a
// fastfile, where in the archive it starts and how long it is, and the time the file (or the archive) was last written, so the same file written again in
// place is another. Two streams on the same file give the same; two different files never do, even with the same bytes or the same name. known is false for
// a stream that has nothing open, or when Windows won't say, and one that isn't known equals none, not even itself: it says nothing about which file it is.
struct FileStreamIdentity
{
	bool known = false;
	bool inFastFile = false;
	uint32_t volume = 0;    // the disk's serial number
	uint64_t index = 0;     // the file's own number on it (an archive's, for a file inside one)
	uint32_t offset = 0;    // inside a fastfile: where it starts in the archive; else 0
	uint32_t size = 0;      // its size in bytes
	uint64_t written = 0;   // when it was last written, as Windows keeps it (100-nanosecond steps): a file saved again in place, even at the same size, is another

	bool operator==(FileStreamIdentity const &other) const
	{
		return known && other.known && inFastFile == other.inFastFile && volume == other.volume && index == other.index && offset == other.offset &&
			size == other.size && written == other.written;
	}

	bool operator!=(FileStreamIdentity const &other) const { return !(*this == other); }
};

class FileStream
{
	public:
		
		enum eAccess
		{
			FileRead,
			FileWrite,
			FileReadWrite
		};

		enum eSeek
		{
			SeekCurrent,
			SeekStart,
			SeekEnd
		};

		enum eFastFileCheck
		{
			DoFastFileCheck,
			SkipFastFileCheck
		};

		FileStream()
		{
			fileHandle = 0;
			isGood = false;
			fromFastFile = false;
			fileOffset = 0;
			fileSize = 0;
			memberBytesLeft = 0;
			ranOutOfData = false;
		}
		~FileStream();

		// pass true for skipFastFileCheck to skip fast file check, for accessing files we know aren't in a fast file
		bool Open(const std::string &fileName, eAccess accessType, eFastFileCheck skipFastFileCheck = DoFastFileCheck);
		void Close();
		bool IsGood();

		// True once a read has asked for more than the file had left, or failed. It stays true after that. A loop
		// reading a file that says its own length has to ask this, or a damaged file can keep it going for ever.
		bool RanOutOfData();

		// Why the last Open to write refused the file, in words for the log (avpx/engine/files/plain_write.h); empty when it opened, or for a read
		const std::string &WhyNotOpened() const { return whyNotOpened; }

		DWORD ReadBytes(uint8_t *buffer, size_t nBytes);

		// How many reads this stream has asked Windows for, one a ReadBytes: each is a call into the system, so a reader that takes one byte at a time
		// pays one for each byte (rim_test counts the reads a picture takes)
		size_t ReadsMade() const { return readsMade; }
		bool WriteBytes(const uint8_t *buffer, size_t nBytes);

		uint8_t  GetByte();
		uint16_t GetUint16LE();
		uint16_t GetUint16BE();
		int32_t GetInt32LE();
		uint32_t GetUint32LE();
		uint32_t GetUint32BE();
		uint64_t GetUint64LE();
//		uint64_t GetUint64BE();

		uint8_t PeekByte();

		void PutByte(uint8_t value);
		void PutUint16LE(uint16_t value);
		void PutUint16BE(uint16_t value);
		void PutInt32LE(int32_t value);
		void PutUint32LE(uint32_t value);
		void PutUint32BE(uint32_t value);
		void PutUint64LE(uint64_t value);
		void PutUint64BE(uint64_t value);

		bool WriteString(const std::string &theString);
		bool WriteString(const char *theString);
		uint32_t GetFileSize();
		FileStreamIdentity Identity();   // which file it has open (see FileStreamIdentity)
		uint64_t BytesLeft();
		bool Seek(int64_t offset, eSeek seekType);
		bool SkipBytes(int64_t nBytes);
		int64_t GetCurrentPos();

	private:
		HANDLE fileHandle;
		bool isGood;
		bool ranOutOfData;
		size_t readsMade = 0;

		// fast file specific stuff
		bool fromFastFile;
		uint32_t fileOffset;
		uint32_t fileSize;
		uint32_t memberBytesLeft;    // how much of a file inside a fastfile is still to be read

		std::string whyNotOpened;    // why the last Open to write refused its file (WhyNotOpened)

		bool OpenActual(const std::string &fileName, eAccess accessType);
};

bool DoesFileExist(const std::string &fileName);
bool FindFiles(const std::string &fileName, std::vector<std::string> &filesFound);

// WHETHER A FILE OPENED TO BE READ MAY BE READ (added 2026-12-18 for the AvP port; input_file_size.h says why, and where it is asked).
// False, with the file's name in the game's log, when it holds more than 2147483647 bytes or the system won't say how big it is. The
// first two ask the file that is open, never its name; the third takes a size the caller has asked of its own open file.
bool InputFile_SizeIsReadable(const char *name, HANDLE file);
bool InputFile_SizeIsReadable(const char *name, FILE *file);
bool InputFile_SizeIsReadable(const char *name, bool sizeKnown, uint64_t bytes);

#endif
