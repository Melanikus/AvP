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

// Modified 2026-11-04 for the AvP port:
//   reading past the end of a file gives zero, not whatever was in memory
// Modified 2026-11-05 for the AvP port:
//   a file inside a fastfile stops at the end of its own bytes, whoever reads it
//   RanOutOfData says a read came up short, and PeekByte steps back only after it really read a byte
// Modified 2026-11-23 for the AvP port (Tao 1 and 3):
//   a file opened to be written is opened through PlainWrite_Open (plain_write.h), so it never writes through a link, into a
//   second name of another file, or to a device; WhyNotOpened says why one was refused. FileReadWrite opens the named file
//   itself, as FileWrite does, never a fast file archive in its place.
// Modified 2026-11-23 for the AvP port:
//   ReadBytes counts its reads (ReadsMade)
// Modified 2026-12-18 for the AvP port (Windows x64, AvP #471):
//   WriteBytes says it wrote only when every byte was written, and ReadBytes and WriteBytes refuse more bytes at once than Windows'
//   ReadFile and WriteFile can be asked for (a DWORD: on the 64-bit build a size_t can be bigger, and it would be cut short without a word)
//   Open doesn't read a file of more than 2147483647 bytes, and says so in the log (InputFile_SizeIsReadable, input_file_size.h)

#include "FileStream.h"
#include "FastFile.h"
#include "input_file_size.h"
#include "logstring.h"
#include "plain_write.h"
#include "utilities.h"
#include <sys/stat.h>
#include <algorithm>
#include <limits>

// The most bytes one ReadFile or WriteFile can be asked for: its size is a DWORD, 32 bits on every build (the posix stand-ins pin it so too)
static const size_t kMostBytesAtOnce = (std::numeric_limits<DWORD>::max)();

// Gives a number with its bytes in the opposite order.
template <class T>
T swapBytes(T a) {
	
	T result;
	int32_t nBytes = sizeof(a);

	uint8_t *src  = reinterpret_cast<uint8_t*>(&a) + (nBytes - 1);
	uint8_t *dest = reinterpret_cast<uint8_t*>(&result);

	while (nBytes) {
		*dest++ = *src--;
		nBytes--;
	}

	return result;
}

// Closes the file if it is still open.
FileStream::~FileStream()
{
	Close();
}

// Whether a file is open and ready to be read or written.
bool FileStream::IsGood()
{
	return isGood;
}

// True once a read has asked for more than the file had left, or failed. It stays true.
bool FileStream::RanOutOfData()
{
	return ranOutOfData;
}

// Opens a file. For reading, a loose copy comes first, then (unless told to skip it) the fast file archives. For writing, the named file itself, never an archive. A file the game would not read, by its size, is refused. A member of a fast file is seeked to its start.
bool FileStream::Open(const std::string &fileName, eAccess accessType, eFastFileCheck skipFastFileCheck)
{
	// TODO - write this properly. Also, add write append mode
	std::string realFileName;

	ranOutOfData = false;
	whyNotOpened.clear();

	// handle write mode: the named file itself, never a fast file archive found in its place (which CREATE_ALWAYS would empty)
	if (accessType == FileStream::FileWrite || accessType == FileStream::FileReadWrite) {
		if (!OpenActual(fileName, accessType)) {
			fileHandle = 0;
			return false;
		}

		isGood = true;
		return true;
	}

	// check for local version first
	if (DoesFileExist(fileName)) {
		realFileName = fileName;
	}
	else
	{
		// we haven't found a local copy of the file. Do we do the fast file check?
		if (SkipFastFileCheck == skipFastFileCheck) {
			return false;
		}

		// try find the file in a fast file archive
		FastFileHandle *ffHandle = FF_Find(fileName);
		if (ffHandle)
		{
			fromFastFile = true;
			fileOffset = ffHandle->fileOffset;
			fileSize   = ffHandle->fileSize;

			// a .FFL file name
			realFileName = FF_GetFastFileName(ffHandle->fastFileIndex);
		}
		else {
			// no local or fast file copy of the file exists
			return false;
		}
	}

	// open the .ffl archive containing the file we want to access
	if (!OpenActual(realFileName, accessType)) {
		fileHandle = 0;
		return false;
	}

	// A file too big for the game's reading isn't read at all (input_file_size.h). It's asked of the file just opened: for a file inside
	// a fast file, the archive itself, whose places are counted in 32 bits.
	if (!InputFile_SizeIsReadable(realFileName.c_str(), fileHandle)) {
		::CloseHandle(fileHandle);
		fileHandle = 0;
		return false;
	}

	if (fromFastFile) {
		// seek to the start of the file we want within the fast file archive
		Seek(fileOffset, SeekStart);
	}

	// set flag to indicate read/write is now ok to do
	isGood = true;
	
	return true;
}

// Opens the named file on the disk, for reading, for writing or for both, with the sharing described in the comment inside. False if it cannot.
bool FileStream::OpenActual(const std::string &fileName, eAccess accessType)
{
	DWORD desiredAccess;       // GENERIC_READ, GENERIC_WRITE, or both (GENERIC_READ | GENERIC_WRITE). 
	DWORD creationDisposition; // An action to take on a file or device that exists or does not exist.

	switch (accessType)
	{
		case FileRead:
			desiredAccess = GENERIC_READ;
			creationDisposition = OPEN_EXISTING;
			break;
		case FileWrite:
			desiredAccess = GENERIC_WRITE;
			creationDisposition = CREATE_ALWAYS;
			break;
		case FileReadWrite:
			desiredAccess = GENERIC_READ | GENERIC_WRITE;
			creationDisposition = CREATE_ALWAYS;
			break;
		default:
			return false;
			break;
	}

#ifdef _XBOX
	std::string tempString("D:\\");
	tempString += fileName;
	Util::FtoBslash(tempString);

	fileHandle = ::CreateFile(tempString.c_str(), desiredAccess, 0, NULL, creationDisposition, FILE_ATTRIBUTE_NORMAL, NULL);

#else
	// try open the file. A file opened only for reading lets other readers in (FILE_SHARE_READ): editors run side by side read the same fast files (.FFL), and with no
	// sharing the second reader's open failed and that fast file's textures were missing. A file opened for writing keeps share mode 0: nobody else may read it while it is
	// written. (Added 2026-11-16 for the AvP port.)
	if (desiredAccess == GENERIC_READ)
	{
		fileHandle = ::CreateFile(fileName.c_str(), desiredAccess, FILE_SHARE_READ, NULL, creationDisposition, FILE_ATTRIBUTE_NORMAL, NULL);
	}
	else
	{
		// Written only as a plain file with one name, judged on its own handle, its folder not a link (plain_write.h says how and why)
		fileHandle = PlainWrite_Open(fileName, desiredAccess, 0, creationDisposition, FILE_ATTRIBUTE_NORMAL, &whyNotOpened);
	}
#endif

	if (INVALID_HANDLE_VALUE == fileHandle)
	{
		fileHandle = 0;
		return false;
	}

	return true;
}

// Closes the file, if one is open.
void FileStream::Close()
{
	// avoid closing handle twice if user calls Close() and then destructor runs
	if (fileHandle)
	{
		CloseHandle(fileHandle);
		fileHandle = 0;
	}

	isGood = false;
}

// The place in the file, or -1 if it cannot be found.
int64_t FileStream::GetCurrentPos()
{
	LARGE_INTEGER theOffset;
	theOffset.QuadPart = 0;

	LARGE_INTEGER theOffset2;

	if (::SetFilePointerEx(fileHandle, theOffset, &theOffset2, FILE_CURRENT) == 0) {
		return -1;
	}

	return theOffset2.QuadPart;
}

// Moves the place of reading or writing, counted from the current place, the start or the end. False if it cannot. In a fast file's member the bytes left are worked out again.
bool FileStream::Seek(int64_t offset, eSeek seekType)
{
	DWORD moveMethod = FILE_CURRENT;

	switch (seekType)
	{
		case SeekCurrent:
			moveMethod = FILE_CURRENT;
			break;
		case SeekStart:
			moveMethod = FILE_BEGIN;
			break;
		case SeekEnd:
			moveMethod = FILE_END;
			break;
		default:
			return 0;
			break;
	}

	// TODO: check this is correct
	LARGE_INTEGER theOffset;
	theOffset.QuadPart = offset;

	if (::SetFilePointerEx(fileHandle, theOffset, 0, moveMethod) == 0) {
		return false;
	}

	// reading from a new place leaves a different amount of a fastfile's file to read
	if (fromFastFile) {
		memberBytesLeft = (uint32_t)BytesLeft();
	}

	return true;
}

// Writes nBytes from buffer, in one call to Windows, so no more than a DWORD's worth. True only when every byte was written.
bool FileStream::WriteBytes(const uint8_t *buffer, size_t nBytes)
{
	DWORD nBytesWritten = 0;

	// WriteFile takes a DWORD: a bigger size would be cut short, and only part of it written
	if (nBytes > kMostBytesAtOnce) {
		return false;
	}

	if (::WriteFile(fileHandle, static_cast<LPCVOID>(buffer), static_cast<DWORD>(nBytes), &nBytesWritten, NULL) == 0) {
		return false;
	}

	// A write that took fewer bytes than it was given (a full disk) is not a write
	return nBytesWritten == nBytes;
}

// Reads up to nBytes into buffer and gives how many came in. A member of a fast file ends where its own bytes end. A read of more than a DWORD can hold, a failed read or a short read sets RanOutOfData.
DWORD FileStream::ReadBytes(uint8_t *buffer, size_t nBytes)
{
	DWORD nBytesRead = 0;

	readsMade++;

	// What was asked for, before the limit below. Reaching the end of a file inside a fastfile counts as running out,
	// and the limit would hide that, because at the end of the file it's 0, and nothing would ever look short.
	size_t const nBytesAsked = nBytes;

	// A file inside a fastfile ends where its own bytes end. What comes next is some other file, so reading there gives nothing, as it would at the end of any file.
	if (fromFastFile) {
		nBytes = (std::min)(nBytes, (size_t)memberBytesLeft);
	}

	// ReadFile takes a DWORD: a bigger size would be cut short. It is refused as running out, as a read that came up short is.
	if (nBytes > kMostBytesAtOnce) {
		ranOutOfData = true;
		return 0;
	}

	if (::ReadFile(fileHandle, static_cast<LPVOID>(buffer), static_cast<DWORD>(nBytes), &nBytesRead, NULL) == 0) {
		ranOutOfData = true;
		return 0;
	}

	if (fromFastFile) {
		memberBytesLeft -= nBytesRead;
	}

	if (nBytesRead < nBytesAsked) {
		ranOutOfData = true;
	}

	return nBytesRead;
}

// writes an STL string to the file
bool FileStream::WriteString(const std::string &theString)
{
	return WriteBytes(reinterpret_cast<const uint8_t*>(theString.c_str()), theString.size()); 
}

// writes a C style string to the file
bool FileStream::WriteString(const char *theString)
{
	return WriteBytes(reinterpret_cast<const uint8_t*>(theString), strlen(theString));
}

// How much of this file is left to read. A file inside a fastfile ends where it ends, not where the fastfile does.
uint64_t FileStream::BytesLeft()
{
	int64_t const place = GetCurrentPos();
	int64_t const start = fromFastFile ? (int64_t)fileOffset : 0;
	int64_t const end = (fromFastFile ? (int64_t)fileOffset : 0) + (int64_t)GetFileSize();

	return (place < start || place > end) ? 0 : (uint64_t)(end - place);
}

// The size of the file in bytes: for a member of a fast file, its own size and not the archive's. A loose file's size is the low 32 bits, which is all of it for a file Open accepted.
uint32_t FileStream::GetFileSize()
{
	if (fromFastFile) {
		return fileSize;
	}
	else {
		// ::GetFileSize gives only the low 32 bits of a size. That is all of it: Open reads no file of more than 2147483647 bytes.
		return ::GetFileSize(fileHandle, NULL);
	}
}

// The three ways of asking whether a file opened to be read may be read (FileStream.h; input_file_size.h says why). This one says no in
// the game's log, by the file's name.
bool InputFile_SizeIsReadable(const char *name, bool sizeKnown, uint64_t bytes)
{
	std::string const why = InputFile_WhyNotReadable(name, sizeKnown, bytes);

	if (why.empty())
	{
		return true;
	}

	LogString(why);
	return false;
}

// A file opened by CreateFile: its size as a 64-bit number, asked of the handle
bool InputFile_SizeIsReadable(const char *name, HANDLE file)
{
	LARGE_INTEGER size;
	bool const known = ::GetFileSizeEx(file, &size) != 0 && size.QuadPart >= 0;

	return InputFile_SizeIsReadable(name, known, known ? (uint64_t)size.QuadPart : 0);
}

// A file opened by fopen: its size as a 64-bit number, asked of the file the FILE reads
bool InputFile_SizeIsReadable(const char *name, FILE *file)
{
#ifdef _WIN32
	struct _stat64 about;
	bool const known = _fstat64(_fileno(file), &about) == 0 && about.st_size >= 0;
#else
	struct stat about;
	bool const known = fstat(fileno(file), &about) == 0 && about.st_size >= 0;
#endif

	return InputFile_SizeIsReadable(name, known, known ? (uint64_t)about.st_size : 0);
}

// Which file it has open (FileStreamIdentity, FileStream.h): asked of the very handle it reads, never of a name, so a name that now leads elsewhere can't
// change the answer. Not known when nothing is open, or when Windows won't say.
FileStreamIdentity FileStream::Identity()
{
	FileStreamIdentity identity;
	BY_HANDLE_FILE_INFORMATION about;

	if (!isGood || fileHandle == 0 || fileHandle == INVALID_HANDLE_VALUE || !::GetFileInformationByHandle(fileHandle, &about)) {
		return identity;
	}

	identity.known = true;
	identity.inFastFile = fromFastFile;
	identity.volume = about.dwVolumeSerialNumber;
	identity.index = ((uint64_t)about.nFileIndexHigh << 32) | about.nFileIndexLow;
	identity.offset = fromFastFile ? fileOffset : 0;
	// (the low 32 bits of a loose file's size only: FileStream's own GetFileSize reads no more, and the disk, the number and the time last written already tell
	// any two files apart, so a file over 4 GB can't be taken for another)
	identity.size = fromFastFile ? fileSize : about.nFileSizeLow;
	identity.written = ((uint64_t)about.ftLastWriteTime.dwHighDateTime << 32) | about.ftLastWriteTime.dwLowDateTime;   // (a fastfile's: its archive's)
	return identity;
}

// Read
uint8_t FileStream::GetByte()
{
	uint8_t ret = 0; // stays zero if the file has nothing left to read
	ReadBytes(&ret, sizeof(ret));
	return ret;
}

// Reads a 16-bit number stored with its smaller byte first, or 0 if the file has nothing left.
uint16_t FileStream::GetUint16LE()
{
	uint16_t ret = 0; // stays zero if the file has nothing left to read
	ReadBytes(reinterpret_cast<uint8_t*>(&ret), sizeof(ret));
	return ret;
}

// Reads a 16-bit number stored with its bigger byte first, or 0 if the file has nothing left.
uint16_t FileStream::GetUint16BE()
{
	uint16_t ret = 0; // stays zero if the file has nothing left to read
	ReadBytes(reinterpret_cast<uint8_t*>(&ret), sizeof(ret));
//	return _byteswap_ushort(ret);
	return swapBytes<uint16_t>(ret);
}

// Reads a signed 32-bit number stored with its smallest byte first, or 0 if the file has nothing left.
int32_t FileStream::GetInt32LE()
{
	int32_t ret = 0; // stays zero if the file has nothing left to read
	ReadBytes(reinterpret_cast<uint8_t*>(&ret), sizeof(ret));
	return ret;
}

// Reads a 32-bit number stored with its smallest byte first, or 0 if the file has nothing left.
uint32_t FileStream::GetUint32LE()
{
	uint32_t ret = 0; // stays zero if the file has nothing left to read
	ReadBytes(reinterpret_cast<uint8_t*>(&ret), sizeof(ret));
	return ret;
}

// Reads a 32-bit number stored with its biggest byte first, or 0 if the file has nothing left.
uint32_t FileStream::GetUint32BE()
{
	uint32_t ret = 0; // stays zero if the file has nothing left to read
	ReadBytes(reinterpret_cast<uint8_t*>(&ret), sizeof(ret));
//	return _byteswap_ulong(ret);
	return swapBytes<uint32_t>(ret);
}

// Reads a 64-bit number stored with its smallest byte first, or 0 if the file has nothing left.
uint64_t FileStream::GetUint64LE()
{
	uint64_t ret = 0; // stays zero if the file has nothing left to read
	ReadBytes(reinterpret_cast<uint8_t*>(&ret), sizeof(ret));
	return ret;
}
/*
uint64_t FileStream::GetUint64BE()
{
	uint64_t ret = 0; // stays zero if the file has nothing left to read
	ReadBytes(reinterpret_cast<uint8_t*>(&ret), sizeof(ret));
	return _byteswap_uint64(ret);
}
*/
uint8_t FileStream::PeekByte()
{
	uint8_t ret = 0; // stays zero if the file has nothing left to read

	// step back only if a byte really came in. At the end of the file none does, and stepping back anyway would
	// hand the caller the last byte again and again, for ever.
	if (ReadBytes(&ret, sizeof(ret)) == sizeof(ret)) {
		Seek(-1, SeekCurrent);
	}
	return ret;
}

// Moves the place on by nBytes, which may be negative. False if it cannot.
bool FileStream::SkipBytes(int64_t nBytes)
{
	return Seek(nBytes, SeekCurrent);
}

// Write
void FileStream::PutByte(uint8_t value)
{
	WriteBytes(&value, sizeof(value));
}

// Writes a 16-bit number with its smaller byte first.
void FileStream::PutUint16LE(uint16_t value)
{
	WriteBytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
}

// Writes a 16-bit number with its bigger byte first.
void FileStream::PutUint16BE(uint16_t value)
{
//	value = _byteswap_ushort(value);
	value = swapBytes<uint16_t>(value);
	WriteBytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
}

// Writes a 32-bit number with its smallest byte first.
void FileStream::PutUint32LE(uint32_t value)
{
	WriteBytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
}

// Writes a signed 32-bit number with its smallest byte first.
void FileStream::PutInt32LE(int32_t value)
{
	WriteBytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
}

// Writes a 32-bit number with its biggest byte first.
void FileStream::PutUint32BE(uint32_t value)
{
//	value = _byteswap_ulong(value);
	value = swapBytes<uint32_t>(value);
	WriteBytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
}

// Writes a 64-bit number with its smallest byte first.
void FileStream::PutUint64LE(uint64_t value)
{
	WriteBytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
}

// Writes a 64-bit number with its biggest byte first.
void FileStream::PutUint64BE(uint64_t value)
{
//	value = _byteswap_uint64(value);
	value = swapBytes<uint64_t>(value);
	WriteBytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
}

// Whether a loose file of this name exists.
bool DoesFileExist(const std::string &fileName)
{
	DWORD fileAttributes = ::GetFileAttributes(fileName.c_str());

	if (0xffffffff == fileAttributes || FILE_ATTRIBUTE_DIRECTORY & fileAttributes) {
		return false;
	}

	return true;
}

// Finds the loose files that match a name (it may have wildcards) and gives their names.
bool FindFiles(const std::string &fileName, std::vector<std::string> &filesFound)
{
	WIN32_FIND_DATA findData;
	HANDLE searchHandle;

#ifdef _XBOX
	std::string tempString("D:\\");
	tempString += fileName;
	Util::FtoBslash(tempString);

	searchHandle = ::FindFirstFile(tempString.c_str(), &findData);

#else
	searchHandle = ::FindFirstFile(fileName.c_str(), &findData);
#endif

	if (INVALID_HANDLE_VALUE == searchHandle)
	{
		// no files found?
		if (ERROR_FILE_NOT_FOUND == GetLastError())
		{
			// report no files found
		}
		else
		{
			// report other error
		}

		return false;
	}

	// we found a file
	filesFound.push_back(findData.cFileName);

	// try find more files
	while (::FindNextFile(searchHandle, &findData))
	{
		filesFound.push_back(findData.cFileName);
	}

	// The search is over: let go of it. Without this, every call left a handle open (Windows) or the search and its names in memory (Linux)
	::FindClose(searchHandle);

	return true;
}
