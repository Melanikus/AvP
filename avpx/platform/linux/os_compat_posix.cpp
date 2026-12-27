// os_compat_posix.cpp: the bodies of avpx/platform/linux/include/windows.h's file, time and thread calls, for the POSIX build only. Written 2026-12-15 for the
// AvP port (proof of concept). A STAND-IN for the platform interface's own functions: avpx/platform/linux/POC-SHIMS.md says what is shimmed and what replaces it.
//
// Files: every path goes through the name finder first (avpx/platform/linux/platform_name_finder.h), so "avp_rifs/als-dm.rif" opens Steam's "Als-dm.RIF". Only
// regular files are opened (a folder, a pipe or a device named by a level is refused: input is hostile). Threads and locks are the C++ ones.

#include <windows.h>

#include "platform_name_finder.h"
#include "corecrt_io.h"

#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <limits.h>
#include <pwd.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <new>
#include <set>
#include <string>
#include <thread>
#include <vector>

// The game's log, when this program has one (see SayRefusalInTheLog below)
void LogErrorStringC(const char *errorString) __attribute__((weak));

// What the Windows calls below keep for themselves: the last error, the kinds of handle and the name finder
namespace
{
	// The last error of this thread, as GetLastError gives it
	thread_local DWORD lastError = 0;

	// Sets the last error to the Windows error that matches a POSIX errno
	void ErrorFromErrno(int number)
	{
		switch (number)
		{
			case 0: lastError = ERROR_SUCCESS; break;
			case ENOENT: lastError = ERROR_FILE_NOT_FOUND; break;
			case ENOTDIR: lastError = ERROR_PATH_NOT_FOUND; break;
			case EACCES:
			case EPERM:
			case EISDIR:
			case ELOOP: lastError = ERROR_ACCESS_DENIED; break;
			case EEXIST: lastError = ERROR_FILE_EXISTS; break;
			case ENOMEM: lastError = ERROR_NOT_ENOUGH_MEMORY; break;
			case EBADF: lastError = ERROR_INVALID_HANDLE; break;
			case EINVAL: lastError = ERROR_INVALID_PARAMETER; break;
			default: lastError = ERROR_ACCESS_DENIED; break;
		}
	}

	// What a HANDLE points at: its first member says which kind it is
	enum HandleKind { kHandleFile = 0x46494c45, kHandleFind = 0x46494e44, kHandleEvent = 0x4556454e, kHandleThread = 0x54485244 };

	// What a Windows handle points at here: its first member says which kind it is
	struct OsHandle
	{
		int kind;
	};

	// A file handle: the POSIX file number
	struct FileHandle : OsHandle
	{
		int fd = -1;
	};

	// A folder search handle: the entries found, and which comes next
	struct FindHandle : OsHandle
	{
		std::vector<WIN32_FIND_DATAA> entries;
		size_t next = 0;
	};

	// An event handle: its lock, its signal, whether it is set and whether it stays set until reset
	struct EventHandle : OsHandle
	{
		std::mutex lock;
		std::condition_variable changed;
		bool isSet = false;
		bool manualReset = false;
	};

	// What a thread and the one waiting for it share: the lock, the signal and whether it is done
	struct ThreadState
	{
		std::mutex lock;
		std::condition_variable changed;
		bool done = false;
	};

	// A thread handle: the shared state and the thread itself
	struct ThreadHandle : OsHandle
	{
		std::shared_ptr<ThreadState> state;
		std::thread thread;
	};

	// ---- the name finder, on the real disk

	// A folder or file's change mark: its last-change time in nanoseconds
	uint64_t MarkOf(const struct stat &about)
	{
		return (uint64_t)about.st_mtim.tv_sec * 1000000000ull + (uint64_t)about.st_mtim.tv_nsec;
	}

	// Reads the names in a folder, and its change mark, for the name finder; false when the folder cannot be opened
	bool ReadFolderNames(const std::string &folder, std::vector<std::string> *names, uint64_t *changeMark)
	{
		DIR *directory = opendir(folder.c_str());
		struct stat about;

		if (!directory)
		{
			return false;
		}

		*changeMark = (stat(folder.c_str(), &about) == 0) ? MarkOf(about) : 0;

		while (struct dirent *entry = readdir(directory))
		{
			if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0)
			{
				names->push_back(entry->d_name);
			}
		}

		closedir(directory);
		return true;
	}

	// The change mark of a folder alone, for the name finder; false when it is not there
	bool MarkOfFolder(const std::string &folder, uint64_t *changeMark)
	{
		struct stat about;

		if (stat(folder.c_str(), &about) != 0)
		{
			return false;
		}

		*changeMark = MarkOf(about);
		return true;
	}

	// The one name finder (platform_name_finder.h) over the real disk
	PlatformNameFinder &Finder()
	{
		static PlatformNameFinder finder(ReadFolderNames, MarkOfFolder);
		return finder;
	}

	// A refusal of a name (two names in a folder that differ only in capitals) is said in the game's log, once for each. The log is LogErrorStringC (avpx/engine/files/logString.cpp), named WEAK at the
	// top of this file: a test program, which never links the log, has none and says it on stderr only. A refusal found while the log itself opens its file would say itself in the log
	// again, so a refusal said from inside this function is not said again.
	void SayRefusalInTheLog(const std::string &why)
	{
		static std::mutex sayLock;
		static std::set<std::string> alreadySaid;
		thread_local bool saying = false;

		if (LogErrorStringC == NULL || saying)
		{
			return;
		}

		{
			std::lock_guard<std::mutex> hold(sayLock);

			if (!alreadySaid.insert(why).second)
			{
				return;
			}
		}

		saying = true;
		LogErrorStringC(("name refused, nothing is opened under any spelling of it: " + why).c_str());
		saying = false;
	}

	// The path as the disk spells it (or as given, from the first part that isn't there). False when the finder refuses it.
	bool Spell(const char *path, std::string *spelled)
	{
		std::string why;

		if (!path || !path[0])
		{
			lastError = ERROR_PATH_NOT_FOUND;
			return false;
		}

		if (Finder().Find(path, spelled, &why) == PlatformNameFinder::kRefused)
		{
			fprintf(stderr, "os: %s\n", why.c_str());
			SayRefusalInTheLog(why);
			lastError = ERROR_ACCESS_DENIED;
			return false;
		}

		return true;
	}

	// UTF-8 FOR THE WIDE LETTERS (written 2026-12-20; tests/linux/utf8_convert_test.cpp): the wide letters here are 32 bits wide, one a letter and never a pair, so a surrogate (U+D800 to U+DFFF) or a number
	// above U+10FFFF is never a letter. Appends the letter `code` to *out in its shortest way (1 to 4 bytes) and says true; for one that is not a letter it appends U+FFFD (EF BF BD, as Windows does)
	// and says false, so that a caller can refuse it. Returns how many bytes it appended through *added.
	bool AppendUtf8(std::string *out, unsigned long code, size_t *added)
	{
		bool good = true;

		if ((code >= 0xD800 && code <= 0xDFFF) || code > 0x10FFFF)
		{
			code = 0xFFFD;
			good = false;
		}

		size_t const before = out->size();

		if (code < 0x80)
		{
			*out += (char)code;
		}
		else if (code < 0x800)
		{
			*out += (char)(0xC0 | (code >> 6));
			*out += (char)(0x80 | (code & 0x3F));
		}
		else if (code < 0x10000)
		{
			*out += (char)(0xE0 | (code >> 12));
			*out += (char)(0x80 | ((code >> 6) & 0x3F));
			*out += (char)(0x80 | (code & 0x3F));
		}
		else
		{
			*out += (char)(0xF0 | (code >> 18));
			*out += (char)(0x80 | ((code >> 12) & 0x3F));
			*out += (char)(0x80 | ((code >> 6) & 0x3F));
			*out += (char)(0x80 | (code & 0x3F));
		}

		*added = out->size() - before;
		return good;
	}

	// A wide NAME as UTF-8 bytes, for a call that opens, makes, moves, deletes or asks about a file or folder by it (no name is the empty name). FALSE when a letter of it is none (a surrogate, a number
	// above U+10FFFF): the call must then fail with ERROR_NO_UNICODE_TRANSLATION (set here) and go on with nothing, because the bytes that U+FFFD would make of it are the name of ANOTHER file
	// (tests/linux/utf8_convert_test.cpp, "the file calls made with a wide name that has a letter that is none")
	bool Narrow(LPCWSTR text, std::string *made)
	{
		made->clear();

		for (; text && *text; text++)
		{
			size_t added = 0;

			if (!AppendUtf8(made, (unsigned long)(unsigned int)*text, &added))
			{
				made->clear();
				lastError = ERROR_NO_UNICODE_TRANSLATION;
				return false;
			}
		}

		return true;
	}

	// ONE LETTER READ FROM UTF-8, STRICTLY (the standard's well-formed forms and nothing else): the letter starting at bytes[at] of `length` bytes. True with the letter in *code and the bytes it took in
	// *used. False for a bad sequence, with *used the length of its longest part that could still have been the start of a letter (1 at the least): each such part is ONE bad stretch, as the Unicode
	// standard and Windows take it, so what follows a bad byte is read again from there and never swallowed or glued on. What is refused: a byte that starts no letter (80 to C1, F5 to FF), the longer-than-
	// needed ways of writing a letter (C0 AF is not a slash), the surrogates (ED A0 80 to ED BF BF), anything above U+10FFFF, a letter cut short by the text's end or by a byte that is not a continuation.
	bool ReadUtf8Letter(const unsigned char *bytes, size_t length, size_t at, unsigned long *code, size_t *used)
	{
		unsigned char const first = bytes[at];
		size_t more = 0;
		unsigned long value = first;
		unsigned char low = 0x80;    // what the byte after the first may be, from low to high (the later ones are always 80 to BF)
		unsigned char high = 0xBF;

		if (first < 0x80)
		{
			*code = first;
			*used = 1;
			return true;
		}

		if (first >= 0xC2 && first <= 0xDF)
		{
			more = 1;
			value = first & 0x1F;
		}
		else if (first >= 0xE0 && first <= 0xEF)
		{
			more = 2;
			value = first & 0x0F;
			if (first == 0xE0) low = 0xA0;    // not the longer way of a letter below U+0800
			if (first == 0xED) high = 0x9F;   // not a surrogate
		}
		else if (first >= 0xF0 && first <= 0xF4)
		{
			more = 3;
			value = first & 0x07;
			if (first == 0xF0) low = 0x90;    // not the longer way of a letter below U+10000
			if (first == 0xF4) high = 0x8F;   // not above U+10FFFF
		}
		else
		{
			*used = 1;   // starts no letter: a stray continuation byte, C0, C1, F5 to FF
			return false;
		}

		for (size_t k = 1; k <= more; k++)
		{
			if (at + k >= length)
			{
				*used = k;   // cut short by the end of the text
				return false;
			}

			unsigned char const next = bytes[at + k];

			if (next < (k == 1 ? low : (unsigned char)0x80) || next > (k == 1 ? high : (unsigned char)0xBF))
			{
				*used = k;   // cut short by a byte that does not go on the letter (it is read again as itself)
				return false;
			}

			value = (value << 6) | (next & 0x3F);
		}

		*code = value;
		*used = more + 1;
		return true;
	}

	// Fills a Windows file time (100 nanoseconds since 1601) from a POSIX time
	void FillTime(FILETIME *to, const struct timespec &when)
	{
		uint64_t const value = ((uint64_t)when.tv_sec + 11644473600ull) * 10000000ull + (uint64_t)when.tv_nsec / 100u;

		to->dwLowDateTime = (DWORD)(value & 0xFFFFFFFFu);
		to->dwHighDateTime = (DWORD)(value >> 32);
	}

	// The Windows attributes of a file: directory or normal, and read-only when no one may write it
	DWORD AttributesOf(const struct stat &about)
	{
		DWORD attributes = S_ISDIR(about.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;

		if ((about.st_mode & 0222) == 0)
		{
			attributes |= FILE_ATTRIBUTE_READONLY;
		}

		return attributes;
	}

	// Fills a Windows find record (attributes, times, size, name) from what stat says
	void FillFind(WIN32_FIND_DATAA *to, const struct stat &about, const char *name)
	{
		memset(to, 0, sizeof(*to));
		to->dwFileAttributes = AttributesOf(about);
		FillTime(&to->ftCreationTime, about.st_ctim);
		FillTime(&to->ftLastAccessTime, about.st_atim);
		FillTime(&to->ftLastWriteTime, about.st_mtim);
		to->nFileSizeHigh = (DWORD)((uint64_t)about.st_size >> 32);
		to->nFileSizeLow = (DWORD)((uint64_t)about.st_size & 0xFFFFFFFFu);
		strncpy(to->cFileName, name, sizeof(to->cFileName) - 1);
	}

	// The text with its capital letters made small
	std::string Small(const char *text)
	{
		std::string made = text;

		for (char &letter : made)
		{
			letter = (letter >= 'A' && letter <= 'Z') ? (char)(letter - 'A' + 'a') : letter;
		}

		return made;
	}

	// The file behind a handle, or NULL for a handle that is not a file
	FileHandle *FileOf(HANDLE handle)
	{
		OsHandle *any = (OsHandle *)handle;

		return (any && handle != INVALID_HANDLE_VALUE && any->kind == kHandleFile) ? static_cast<FileHandle *>(any) : NULL;
	}

	// The POSIX seek origin for a Windows move method
	int WhenceOf(DWORD method)
	{
		return method == FILE_CURRENT ? SEEK_CUR : (method == FILE_END ? SEEK_END : SEEK_SET);
	}
}

// Windows' GetLastError: this thread's last error
DWORD GetLastError()
{
	return lastError;
}

// Windows' SetLastError
void SetLastError(DWORD error)
{
	lastError = error;
}

// Windows' CreateFileA: opens a plain file only: a folder only when the caller asks to hold one (FILE_FLAG_BACKUP_SEMANTICS), and a pipe or a
// device never. The path goes through the name finder; the disposition and the access become the POSIX open flags; a link is followed
// unless the caller asks for the link itself (FILE_FLAG_OPEN_REPARSE_POINT).
HANDLE PosixShim_CreateFileA(LPCSTR path, DWORD access, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD flags, HANDLE)
{
	std::string spelled;
	int open_flags = O_CLOEXEC;
	bool const reads = (access & (GENERIC_READ | FILE_READ_DATA)) != 0;
	bool const writes = (access & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA)) != 0;

	if (!Spell(path, &spelled))
	{
		return INVALID_HANDLE_VALUE;
	}

	open_flags |= (reads && writes) ? O_RDWR : (writes ? O_WRONLY : O_RDONLY);

	switch (disposition)
	{
		case CREATE_NEW: open_flags |= O_CREAT | O_EXCL; break;
		case CREATE_ALWAYS: open_flags |= O_CREAT | O_TRUNC; break;
		case OPEN_ALWAYS: open_flags |= O_CREAT; break;
		case TRUNCATE_EXISTING: open_flags |= O_TRUNC; break;
		default: break;
	}

	// a link put at the name is opened as itself, never followed, when the caller says so
	if (flags & FILE_FLAG_OPEN_REPARSE_POINT)
	{
		open_flags |= O_NOFOLLOW;
	}

	// NEVER WAITED FOR. A pipe named as a level or a settings file, opened for reading, waits until another program opens it for writing, which may never come, and a terminal's name would become the
	// program's own terminal. So the open is made without waiting (O_NONBLOCK: a pipe with no writer opens at once, and is refused below) and without taking a terminal (O_NOCTTY). Neither flag
	// changes how a plain file is opened or read. (Fixed 2026-12-20: a save over a pipe hung the editor. tests/linux/put_in_place_linux_test.cpp and level_save_linux_test.cpp, in the editor's repository.)
	open_flags |= O_NONBLOCK | O_NOCTTY;

	int const fd = open(spelled.c_str(), open_flags, 0644);

	if (fd < 0)
	{
		ErrorFromErrno(errno);
		return INVALID_HANDLE_VALUE;
	}

	// only a plain file: a folder, a pipe or a device named by a level is refused (a folder only when the caller asked to hold a folder)
	struct stat about;

	if (fstat(fd, &about) != 0 || !(S_ISREG(about.st_mode) || (S_ISDIR(about.st_mode) && (flags & FILE_FLAG_BACKUP_SEMANTICS))))
	{
		close(fd);
		lastError = ERROR_ACCESS_DENIED;
		return INVALID_HANDLE_VALUE;
	}

	FileHandle *made = new(std::nothrow) FileHandle();

	if (!made)
	{
		close(fd);
		lastError = ERROR_NOT_ENOUGH_MEMORY;
		return INVALID_HANDLE_VALUE;
	}

	made->kind = kHandleFile;
	made->fd = fd;
	lastError = ERROR_SUCCESS;
	return made;
}

// Windows' CreateFileW: the wide path turned to text, then CreateFileA
HANDLE PosixShim_CreateFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags, HANDLE templateFile)
{
	std::string name;

	if (!Narrow(path, &name))
	{
		return INVALID_HANDLE_VALUE;
	}

	return PosixShim_CreateFileA(name.c_str(), access, share, security, disposition, flags, templateFile);
}

// Windows' ReadFile: reads up to the bytes asked for from the file; gives how many were read
BOOL PosixShim_ReadFile(HANDLE file, LPVOID into, DWORD bytes, LPDWORD got, LPOVERLAPPED)
{
	FileHandle *handle = FileOf(file);
	DWORD done = 0;

	if (got)
	{
		*got = 0;
	}

	if (!handle)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	while (done < bytes)
	{
		ssize_t const now = read(handle->fd, (char *)into + done, bytes - done);

		if (now < 0)
		{
			if (errno == EINTR)
			{
				continue;
			}

			ErrorFromErrno(errno);

			if (got)
			{
				*got = done;
			}

			return FALSE;
		}

		if (now == 0)
		{
			break;
		}

		done += (DWORD)now;
	}

	if (got)
	{
		*got = done;
	}

	return TRUE;
}

// Windows' WriteFile: writes the bytes to the file; gives how many were written
BOOL PosixShim_WriteFile(HANDLE file, LPCVOID from, DWORD bytes, LPDWORD written, LPOVERLAPPED)
{
	FileHandle *handle = FileOf(file);
	DWORD done = 0;

	if (written)
	{
		*written = 0;
	}

	if (!handle)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	while (done < bytes)
	{
		ssize_t const now = write(handle->fd, (const char *)from + done, bytes - done);

		if (now < 0)
		{
			if (errno == EINTR)
			{
				continue;
			}

			ErrorFromErrno(errno);

			if (written)
			{
				*written = done;
			}

			return FALSE;
		}

		done += (DWORD)now;
	}

	if (written)
	{
		*written = done;
	}

	return TRUE;
}

// Windows' CloseHandle: lets any kind of handle go (a file is closed, a search let go, an event destroyed, a thread joined or let go)
BOOL CloseHandle(HANDLE handle)
{
	OsHandle *any = (OsHandle *)handle;

	if (!any || handle == INVALID_HANDLE_VALUE)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	switch (any->kind)
	{
		case kHandleFile:
			close(static_cast<FileHandle *>(any)->fd);
			delete static_cast<FileHandle *>(any);
			return TRUE;
		case kHandleFind:
			delete static_cast<FindHandle *>(any);
			return TRUE;
		case kHandleEvent:
			delete static_cast<EventHandle *>(any);
			return TRUE;
		case kHandleThread:
		{
			ThreadHandle *thread = static_cast<ThreadHandle *>(any);

			// closing a thread's handle doesn't wait for the thread, as on Windows
			if (thread->thread.joinable())
			{
				thread->thread.detach();
			}

			delete thread;
			return TRUE;
		}
		default:
			lastError = ERROR_INVALID_HANDLE;
			return FALSE;
	}
}

// Windows' GetFileSize: the file's size, low half (and the high half when asked)
DWORD GetFileSize(HANDLE file, LPDWORD high)
{
	FileHandle *handle = FileOf(file);
	struct stat about;

	if (!handle || fstat(handle->fd, &about) != 0)
	{
		lastError = ERROR_INVALID_HANDLE;
		return INVALID_FILE_SIZE;
	}

	if (high)
	{
		*high = (DWORD)((uint64_t)about.st_size >> 32);
	}

	return (DWORD)((uint64_t)about.st_size & 0xFFFFFFFFu);
}

// Windows' GetFileSizeEx: the file's size in one number
BOOL GetFileSizeEx(HANDLE file, PLARGE_INTEGER size)
{
	FileHandle *handle = FileOf(file);
	struct stat about;

	if (!handle || fstat(handle->fd, &about) != 0)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	size->QuadPart = about.st_size;
	return TRUE;
}

// Windows' SetFilePointer: moves the file's place by the distance from the start, the place or the end; gives the new low half
DWORD SetFilePointer(HANDLE file, LONG low, PLONG high, DWORD method)
{
	FileHandle *handle = FileOf(file);
	int64_t const distance = high ? (((int64_t)*high << 32) | (uint32_t)low) : (int64_t)low;

	if (!handle)
	{
		lastError = ERROR_INVALID_HANDLE;
		return INVALID_SET_FILE_POINTER;
	}

	off_t const place = lseek(handle->fd, (off_t)distance, WhenceOf(method));

	if (place < 0)
	{
		ErrorFromErrno(errno);
		return INVALID_SET_FILE_POINTER;
	}

	if (high)
	{
		*high = (LONG)((uint64_t)place >> 32);
	}

	return (DWORD)((uint64_t)place & 0xFFFFFFFFu);
}

// Windows' SetFilePointerEx: the same with a 64-bit distance, giving the new place
BOOL SetFilePointerEx(HANDLE file, LARGE_INTEGER distance, PLARGE_INTEGER newPlace, DWORD method)
{
	FileHandle *handle = FileOf(file);

	if (!handle)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	off_t const place = lseek(handle->fd, (off_t)distance.QuadPart, WhenceOf(method));

	if (place < 0)
	{
		ErrorFromErrno(errno);
		return FALSE;
	}

	if (newPlace)
	{
		newPlace->QuadPart = place;
	}

	return TRUE;
}

// Windows' SetEndOfFile: cuts the file at its place
BOOL SetEndOfFile(HANDLE file)
{
	FileHandle *handle = FileOf(file);
	off_t const place = handle ? lseek(handle->fd, 0, SEEK_CUR) : -1;

	if (place < 0 || ftruncate(handle->fd, place) != 0)
	{
		ErrorFromErrno(errno);
		return FALSE;
	}

	return TRUE;
}

// Windows' FlushFileBuffers: writes what the system holds of the file out to the disk
BOOL FlushFileBuffers(HANDLE file)
{
	FileHandle *handle = FileOf(file);

	return handle && fsync(handle->fd) == 0;
}

// Windows' GetFileType: a disk file for any file handle, else unknown
DWORD GetFileType(HANDLE file)
{
	return FileOf(file) ? FILE_TYPE_DISK : FILE_TYPE_UNKNOWN;
}

// Windows' GetFileInformationByHandle: fills the file's attributes, times and size
BOOL GetFileInformationByHandle(HANDLE file, LPBY_HANDLE_FILE_INFORMATION information)
{
	FileHandle *handle = FileOf(file);
	struct stat about;

	if (!handle || fstat(handle->fd, &about) != 0)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	memset(information, 0, sizeof(*information));
	information->dwFileAttributes = AttributesOf(about);
	FillTime(&information->ftCreationTime, about.st_ctim);
	FillTime(&information->ftLastAccessTime, about.st_atim);
	FillTime(&information->ftLastWriteTime, about.st_mtim);
	information->dwVolumeSerialNumber = (DWORD)about.st_dev;
	information->nFileSizeHigh = (DWORD)((uint64_t)about.st_size >> 32);
	information->nFileSizeLow = (DWORD)((uint64_t)about.st_size & 0xFFFFFFFFu);
	information->nNumberOfLinks = (DWORD)about.st_nlink;
	information->nFileIndexHigh = (DWORD)((uint64_t)about.st_ino >> 32);
	information->nFileIndexLow = (DWORD)((uint64_t)about.st_ino & 0xFFFFFFFFu);
	return TRUE;
}

// Windows' GetFileTime: the file's creation, access and write times
BOOL GetFileTime(HANDLE file, LPFILETIME created, LPFILETIME accessed, LPFILETIME written)
{
	BY_HANDLE_FILE_INFORMATION information;

	if (!GetFileInformationByHandle(file, &information))
	{
		return FALSE;
	}

	if (created) { *created = information.ftCreationTime; }
	if (accessed) { *accessed = information.ftLastAccessTime; }
	if (written) { *written = information.ftLastWriteTime; }
	return TRUE;
}

// WHAT WINDOWS' CALL DOES, AND THIS NOW DOES: it does not follow the LAST part of the name. A symbolic link is asked about as itself, and says FILE_ATTRIBUTE_REPARSE_POINT (and
// FILE_ATTRIBUTE_DIRECTORY too when it leads to a folder, as Windows says of a directory link, so a caller that asks "is this a folder?" through a link still gets yes). A link to nothing is
// there: its name is taken. Before, this asked stat(), which follows the link, so the reparse bit was never set and save_folder.h's "that's a link" refusal never fired on Linux.
// The parts BEFORE the last are followed, as on Windows: a game folder reached through a link is normal.
DWORD GetFileAttributesA(LPCSTR path)
{
	std::string spelled;
	struct stat about;

	if (!Spell(path, &spelled))
	{
		return INVALID_FILE_ATTRIBUTES;
	}

	if (lstat(spelled.c_str(), &about) != 0)
	{
		ErrorFromErrno(errno);
		return INVALID_FILE_ATTRIBUTES;
	}

	if (!S_ISLNK(about.st_mode))
	{
		return AttributesOf(about);
	}

	struct stat behind;
	DWORD attributes = FILE_ATTRIBUTE_REPARSE_POINT;   // alone, not with NORMAL: NORMAL is only for a file with no other attribute

	if (stat(spelled.c_str(), &behind) == 0 && S_ISDIR(behind.st_mode))
	{
		attributes |= FILE_ATTRIBUTE_DIRECTORY;
	}

	return attributes;
}

// Windows' GetFileAttributesW: the wide path turned to text, then GetFileAttributesA
DWORD GetFileAttributesW(LPCWSTR path)
{
	std::string name;

	if (!Narrow(path, &name))
	{
		return INVALID_FILE_ATTRIBUTES;
	}

	return GetFileAttributesA(name.c_str());
}

// Windows' GetFileAttributesExA: the attributes, times and size of a path
BOOL GetFileAttributesExA(LPCSTR path, GET_FILEEX_INFO_LEVELS, LPVOID information)
{
	std::string spelled;
	struct stat about;
	LPWIN32_FILE_ATTRIBUTE_DATA data = (LPWIN32_FILE_ATTRIBUTE_DATA)information;

	if (!Spell(path, &spelled))
	{
		return FALSE;
	}

	if (stat(spelled.c_str(), &about) != 0)
	{
		ErrorFromErrno(errno);
		return FALSE;
	}

	memset(data, 0, sizeof(*data));
	data->dwFileAttributes = AttributesOf(about);
	FillTime(&data->ftCreationTime, about.st_ctim);
	FillTime(&data->ftLastAccessTime, about.st_atim);
	FillTime(&data->ftLastWriteTime, about.st_mtim);
	data->nFileSizeHigh = (DWORD)((uint64_t)about.st_size >> 32);
	data->nFileSizeLow = (DWORD)((uint64_t)about.st_size & 0xFFFFFFFFu);
	return TRUE;
}

// Windows' GetFileAttributesExW: the wide path turned to text, then the same
BOOL GetFileAttributesExW(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID information)
{
	std::string name;

	if (!Narrow(path, &name))
	{
		return FALSE;
	}

	return GetFileAttributesExA(name.c_str(), level, information);
}

// Windows' MoveFileExA: renames a file or folder; both paths go through the name finder
BOOL PosixShim_MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags)
{
	std::string source;
	std::string target;

	if (!Spell(from, &source) || !Spell(to, &target))
	{
		return FALSE;
	}

	// without MOVEFILE_REPLACE_EXISTING nothing that is there is replaced (link() fails if the name is taken; rename() would replace it)
	if (!(flags & MOVEFILE_REPLACE_EXISTING))
	{
		struct stat there;

		if (lstat(target.c_str(), &there) == 0)
		{
			lastError = ERROR_ALREADY_EXISTS;
			return FALSE;
		}
	}

	if (rename(source.c_str(), target.c_str()) != 0)
	{
		ErrorFromErrno(errno);
		return FALSE;
	}

	return TRUE;
}

// Windows' MoveFileExW: the wide paths turned to text, then MoveFileExA
BOOL PosixShim_MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD flags)
{
	std::string fromName, toName;

	if (!Narrow(from, &fromName) || !Narrow(to, &toName))
	{
		return FALSE;
	}

	return PosixShim_MoveFileExA(fromName.c_str(), toName.c_str(), flags);
}

// Windows' DeleteFileA: removes a file; the path goes through the name finder
BOOL PosixShim_DeleteFileA(LPCSTR path)
{
	std::string spelled;

	if (!Spell(path, &spelled))
	{
		return FALSE;
	}

	if (unlink(spelled.c_str()) != 0)
	{
		ErrorFromErrno(errno);
		return FALSE;
	}

	return TRUE;
}

// Windows' DeleteFileW: the wide path turned to text, then DeleteFileA
BOOL PosixShim_DeleteFileW(LPCWSTR path)
{
	std::string name;

	if (!Narrow(path, &name))
	{
		return FALSE;
	}

	return PosixShim_DeleteFileA(name.c_str());
}

// Windows' CreateDirectoryA: makes a folder
BOOL CreateDirectoryA(LPCSTR path, LPSECURITY_ATTRIBUTES)
{
	std::string spelled;

	if (!Spell(path, &spelled))
	{
		return FALSE;
	}

	if (mkdir(spelled.c_str(), 0755) != 0)
	{
		if (errno == EEXIST)
		{
			lastError = ERROR_ALREADY_EXISTS;
		}
		else
		{
			ErrorFromErrno(errno);
		}

		return FALSE;
	}

	return TRUE;
}

// Windows' CreateDirectoryW: the wide path turned to text, then CreateDirectoryA
BOOL CreateDirectoryW(LPCWSTR path, LPSECURITY_ATTRIBUTES security)
{
	std::string name;

	if (!Narrow(path, &name))
	{
		return FALSE;
	}

	return CreateDirectoryA(name.c_str(), security);
}

// Windows' SetCurrentDirectoryW: makes the folder the current one
BOOL SetCurrentDirectoryW(LPCWSTR path)
{
	std::string spelled, name;

	if (!Narrow(path, &name))
	{
		return FALSE;
	}

	if (!Spell(name.c_str(), &spelled) || chdir(spelled.c_str()) != 0)
	{
		ErrorFromErrno(errno);
		return FALSE;
	}

	Finder().ForgetAll();
	return TRUE;
}

// Windows' FindFirstFileA: lists the folder the pattern names (with * and ? in the last part) and gives the first match; a handle to the rest
HANDLE FindFirstFileA(LPCSTR pattern, LPWIN32_FIND_DATAA found)
{
	std::string text = pattern ? pattern : "";

	for (char &letter : text)
	{
		letter = (letter == '\\') ? '/' : letter;
	}

	size_t const slash = text.rfind('/');
	std::string const folder = (slash == std::string::npos) ? std::string(".") : (slash == 0 ? std::string("/") : text.substr(0, slash));
	std::string const mask = (slash == std::string::npos) ? text : text.substr(slash + 1);
	std::string spelled;

	if (!Spell(folder.c_str(), &spelled))
	{
		return INVALID_HANDLE_VALUE;
	}

	DIR *directory = opendir(spelled.c_str());

	if (!directory)
	{
		ErrorFromErrno(errno);
		lastError = ERROR_PATH_NOT_FOUND;
		return INVALID_HANDLE_VALUE;
	}

	FindHandle *made = new(std::nothrow) FindHandle();

	if (!made)
	{
		closedir(directory);
		lastError = ERROR_NOT_ENOUGH_MEMORY;
		return INVALID_HANDLE_VALUE;
	}

	made->kind = kHandleFind;

	// "*.*" means every name on Windows
	std::string const wanted = (mask == "*.*") ? std::string("*") : mask;

	while (struct dirent *entry = readdir(directory))
	{
		if (fnmatch(wanted.c_str(), entry->d_name, FNM_CASEFOLD) == 0)
		{
			struct stat about;
			WIN32_FIND_DATAA one;

			if (stat((spelled + "/" + entry->d_name).c_str(), &about) == 0)
			{
				FillFind(&one, about, entry->d_name);
				made->entries.push_back(one);
			}
		}
	}

	closedir(directory);

	// in the order a Windows disk gives: by name, capitals ignored ("." and ".." first)
	std::sort(made->entries.begin(), made->entries.end(), [](const WIN32_FIND_DATAA &a, const WIN32_FIND_DATAA &b)
	{
		return Small(a.cFileName) < Small(b.cFileName);
	});

	if (made->entries.empty())
	{
		delete made;
		lastError = ERROR_FILE_NOT_FOUND;
		return INVALID_HANDLE_VALUE;
	}

	*found = made->entries[0];
	made->next = 1;
	return made;
}

// Windows' FindNextFileA: the next match
BOOL FindNextFileA(HANDLE search, LPWIN32_FIND_DATAA found)
{
	OsHandle *any = (OsHandle *)search;

	if (!any || search == INVALID_HANDLE_VALUE || any->kind != kHandleFind)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	FindHandle *handle = static_cast<FindHandle *>(any);

	if (handle->next >= handle->entries.size())
	{
		lastError = ERROR_NO_MORE_FILES;
		return FALSE;
	}

	*found = handle->entries[handle->next++];
	return TRUE;
}

// Windows' FindClose: lets the search go
BOOL FindClose(HANDLE search)
{
	return CloseHandle(search);
}

// Windows' GetModuleFileNameA: the path of the program (from /proc/self/exe), or of a module the loader gave out
DWORD GetModuleFileNameA(HMODULE module, LPSTR into, DWORD room)
{
	char path[4096];
	ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);

	// readlink puts no 0 after the name it writes: the 0 is put here, so path is a whole text whatever comes below (an empty one when readlink
	// failed). Modified 2026-12-17 for the AvP port.
	path[length > 0 ? length : 0] = 0;

	// a module the loader handed out (GetModuleHandleExA) is named by the loader; none given means the program itself
	Dl_info about;

	if (module && dladdr(module, &about) && about.dli_fname)
	{
		size_t const named = strlen(about.dli_fname);   // measured once, on the loader's own text

		if (named < sizeof(path))
		{
			strcpy(path, about.dli_fname);
			length = (ssize_t)named;
		}
	}

	if (length <= 0 || room == 0)
	{
		lastError = ERROR_INSUFFICIENT_BUFFER;
		return 0;
	}

	if ((size_t)length >= room)
	{
		memcpy(into, path, room - 1);
		into[room - 1] = 0;
		lastError = ERROR_INSUFFICIENT_BUFFER;
		return room;
	}

	memcpy(into, path, (size_t)length);
	into[length] = 0;
	return (DWORD)length;
}

// Windows' GetModuleHandleExA: the module that holds an address (only by address)
BOOL GetModuleHandleExA(DWORD flags, LPCSTR nameOrAddress, HMODULE *module)
{
	Dl_info about;

	if (!module || !(flags & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS) || !dladdr(nameOrAddress, &about) || !about.dli_fbase)
	{
		lastError = ERROR_MOD_NOT_FOUND;
		return FALSE;
	}

	*module = about.dli_fbase;
	return TRUE;
}

// The setting asked for, or the nearest one this system has: Windows' names for the player's folders and names are what the log's leaving-out asks for
static const char *SettingOfThisSystem(const char *name, std::string *made)
{
	if (strcmp(name, "USERPROFILE") == 0)
	{
		return getenv("HOME");
	}

	if (strcmp(name, "USERNAME") == 0)
	{
		const char *user = getenv("USER");
		return user ? user : getenv("LOGNAME");
	}

	if (strcmp(name, "COMPUTERNAME") == 0)
	{
		char host[256];

		if (gethostname(host, sizeof(host) - 1) != 0)
		{
			return NULL;
		}

		host[sizeof(host) - 1] = 0;
		*made = host;
		return made->c_str();
	}

	if (strcmp(name, "LOCALAPPDATA") == 0)
	{
		char folder[4096];
		*made = Posix_PlayersFolder(folder, sizeof(folder)) ? folder : "";
		return made->empty() ? NULL : made->c_str();
	}

	if (strcmp(name, "TEMP") == 0 || strcmp(name, "TMP") == 0)
	{
		const char *temp = getenv("TMPDIR");
		return temp ? temp : "/tmp";
	}

	return getenv(name);
}

// Windows' GetEnvironmentVariableA: the value of a setting of this system
DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR into, DWORD room)
{
	std::string made;
	const char *const value = name ? SettingOfThisSystem(name, &made) : NULL;

	if (!value)
	{
		lastError = ERROR_ENVVAR_NOT_FOUND;
		return 0;
	}

	size_t const length = strlen(value);

	// Windows' answer: the text's length when it fits, and the room it needs (with the end mark) when it doesn't
	if (!into || length + 1 > room)
	{
		return (DWORD)(length + 1);
	}

	memcpy(into, value, length + 1);
	return (DWORD)length;
}

// Windows' timeBeginPeriod: nothing to do here; says it worked
UINT timeBeginPeriod(UINT)
{
	return TIMERR_NOERROR;
}

// Windows' timeEndPeriod: nothing to do here; says it worked
UINT timeEndPeriod(UINT)
{
	return TIMERR_NOERROR;
}

// Windows' GetCurrentProcess: a stand-in handle that always means this process
HANDLE GetCurrentProcess(void)
{
	return (HANDLE)(intptr_t)-1;   // Windows' own answer: a stand-in handle that always means this process
}

// Windows' TerminateProcess: ends this process at once, with nothing else run; refuses any other handle
BOOL TerminateProcess(HANDLE process, UINT code)
{
	if (process != GetCurrentProcess())
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	// as Windows ends a process: at once, with nothing else run
	_exit((int)code);
}

// Windows' SetErrorMode: nothing to do here
UINT SetErrorMode(UINT)
{
	return 0;   // no box from the system asks anyone anything here
}

// Windows' GetForegroundWindow: there is no window here, so none
HWND GetForegroundWindow(void)
{
	return NULL;
}

// Windows' MoveFileA: MoveFileExA with no flags
BOOL PosixShim_MoveFileA(LPCSTR from, LPCSTR to)
{
	return PosixShim_MoveFileExA(from, to, 0);
}

// Windows' K32GetProcessMemoryInfo: fills the memory counters from /proc/self/status; only for this process
BOOL K32GetProcessMemoryInfo(HANDLE process, PROCESS_MEMORY_COUNTERS *counters, DWORD size)
{
	if (process != GetCurrentProcess() || !counters || size < sizeof(PROCESS_MEMORY_COUNTERS))
	{
		lastError = ERROR_INVALID_PARAMETER;
		return FALSE;
	}

	// /proc/self/status says each in kilobytes: VmRSS is what the program holds in memory, VmHWM the most it has held, VmData what it has asked for
	// and not given back, and VmPeak the most of that and the program's files and libraries it has had mapped
	unsigned long long inMemory = 0, mostInMemory = 0, data = 0, mostMapped = 0;
	FILE *const status = fopen("/proc/self/status", "r");

	if (!status)
	{
		lastError = ERROR_ACCESS_DENIED;
		return FALSE;
	}

	char line[256];

	while (fgets(line, sizeof(line), status))
	{
		sscanf(line, "VmRSS: %llu", &inMemory);
		sscanf(line, "VmHWM: %llu", &mostInMemory);
		sscanf(line, "VmData: %llu", &data);
		sscanf(line, "VmPeak: %llu", &mostMapped);
	}

	fclose(status);
	memset(counters, 0, size);
	counters->cb = size;
	counters->WorkingSetSize = (SIZE_T)(inMemory * 1024);
	counters->PeakWorkingSetSize = (SIZE_T)(mostInMemory * 1024);
	counters->PagefileUsage = (SIZE_T)(data * 1024);
	counters->PeakPagefileUsage = (SIZE_T)(mostMapped * 1024);

	if (size >= sizeof(PROCESS_MEMORY_COUNTERS_EX))
	{
		((PROCESS_MEMORY_COUNTERS_EX *)counters)->PrivateUsage = (SIZE_T)(data * 1024);
	}

	return TRUE;
}

// Windows' GetCursorPos: refused here
BOOL GetCursorPos(LPPOINT)
{
	lastError = ERROR_ACCESS_DENIED;
	return FALSE;
}

// Windows' GetUserNameA: the name of the user running the game
BOOL GetUserNameA(LPSTR into, LPDWORD size)
{
	struct passwd *const user = getpwuid(geteuid());
	const char *const name = (user && user->pw_name) ? user->pw_name : getenv("USER");

	if (!into || !size || !name)
	{
		lastError = ERROR_INVALID_PARAMETER;
		return FALSE;
	}

	size_t const length = strlen(name);

	if (length + 1 > *size)
	{
		*size = (DWORD)(length + 1);
		lastError = ERROR_INSUFFICIENT_BUFFER;
		return FALSE;
	}

	memcpy(into, name, length + 1);
	*size = (DWORD)(length + 1);
	return TRUE;
}

// Windows' GetComputerNameA: the machine's name
BOOL GetComputerNameA(LPSTR into, LPDWORD size)
{
	char host[256];

	if (!into || !size || gethostname(host, sizeof(host) - 1) != 0)
	{
		lastError = ERROR_INVALID_PARAMETER;
		return FALSE;
	}

	host[sizeof(host) - 1] = 0;
	size_t const length = strlen(host);

	if (length + 1 > *size)
	{
		*size = (DWORD)(length + 1);
		lastError = ERROR_BUFFER_OVERFLOW;
		return FALSE;
	}

	memcpy(into, host, length + 1);
	*size = (DWORD)length;
	return TRUE;
}

// Windows' GetModuleFileNameW: the same as GetModuleFileNameA, in wide letters
DWORD GetModuleFileNameW(HMODULE module, LPWSTR into, DWORD room)
{
	char narrow[4096];
	DWORD const length = GetModuleFileNameA(module, narrow, sizeof(narrow));
	DWORD put = 0;

	if (length == 0 || room == 0)
	{
		return 0;
	}

	for (; put < length && put + 1 < room; put++)
	{
		into[put] = (unsigned char)narrow[put];
	}

	into[put] = 0;
	return put;
}

// Windows' GetShortPathNameA: the path as it is (there are no short names here)
DWORD GetShortPathNameA(LPCSTR path, LPSTR into, DWORD room)
{
	size_t const length = strlen(path);

	if (length + 1 > room)
	{
		return (DWORD)(length + 1);
	}

	memcpy(into, path, length + 1);
	return (DWORD)length;
}

// Windows' GetDiskFreeSpaceExW: the free and total space of the disk holding the folder
BOOL GetDiskFreeSpaceExW(LPCWSTR folder, PULARGE_INTEGER available, PULARGE_INTEGER total, PULARGE_INTEGER free)
{
	struct statvfs about;
	std::string path = ".";

	if (folder && !Narrow(folder, &path))
	{
		return FALSE;
	}

	if (statvfs(path.empty() ? "." : path.c_str(), &about) != 0)
	{
		ErrorFromErrno(errno);
		return FALSE;
	}

	if (available) { available->QuadPart = (ULONGLONG)about.f_bavail * about.f_frsize; }
	if (total) { total->QuadPart = (ULONGLONG)about.f_blocks * about.f_frsize; }
	if (free) { free->QuadPart = (ULONGLONG)about.f_bfree * about.f_frsize; }
	return TRUE;
}

// ---- file times

// Windows' GetSystemTimeAsFileTime: the time now as a file time
void GetSystemTimeAsFileTime(LPFILETIME now)
{
	struct timespec real;

	clock_gettime(CLOCK_REALTIME, &real);
	FillTime(now, real);
}

// Windows' FileTimeToLocalFileTime: a file time moved to the machine's own zone
BOOL FileTimeToLocalFileTime(const FILETIME *from, LPFILETIME to)
{
	uint64_t const value = ((uint64_t)from->dwHighDateTime << 32) | from->dwLowDateTime;
	time_t const seconds = (time_t)(value / 10000000ull - 11644473600ull);
	struct tm local;

	if (!localtime_r(&seconds, &local))
	{
		return FALSE;
	}

	uint64_t const shifted = value + (uint64_t)((int64_t)local.tm_gmtoff * 10000000ll);

	to->dwLowDateTime = (DWORD)(shifted & 0xFFFFFFFFu);
	to->dwHighDateTime = (DWORD)(shifted >> 32);
	return TRUE;
}

// Windows' FileTimeToSystemTime: a file time as a date and time (UTC)
BOOL FileTimeToSystemTime(const FILETIME *from, LPSYSTEMTIME to)
{
	uint64_t const value = ((uint64_t)from->dwHighDateTime << 32) | from->dwLowDateTime;
	time_t const seconds = (time_t)(value / 10000000ull - 11644473600ull);
	struct tm broken;

	if (!gmtime_r(&seconds, &broken))
	{
		return FALSE;
	}

	to->wYear = (WORD)(broken.tm_year + 1900);
	to->wMonth = (WORD)(broken.tm_mon + 1);
	to->wDayOfWeek = (WORD)broken.tm_wday;
	to->wDay = (WORD)broken.tm_mday;
	to->wHour = (WORD)broken.tm_hour;
	to->wMinute = (WORD)broken.tm_min;
	to->wSecond = (WORD)broken.tm_sec;
	to->wMilliseconds = (WORD)((value / 10000ull) % 1000ull);
	return TRUE;
}

// Windows' SystemTimeToFileTime: a date and time as a file time
BOOL SystemTimeToFileTime(const SYSTEMTIME *from, LPFILETIME to)
{
	struct tm broken;

	memset(&broken, 0, sizeof(broken));
	broken.tm_year = from->wYear - 1900;
	broken.tm_mon = from->wMonth - 1;
	broken.tm_mday = from->wDay;
	broken.tm_hour = from->wHour;
	broken.tm_min = from->wMinute;
	broken.tm_sec = from->wSecond;

	uint64_t const value = (((uint64_t)timegm(&broken) + 11644473600ull) * 1000ull + from->wMilliseconds) * 10000ull;

	to->dwLowDateTime = (DWORD)(value & 0xFFFFFFFFu);
	to->dwHighDateTime = (DWORD)(value >> 32);
	return TRUE;
}

// ---- threads, locks and events

// Windows' InitializeCriticalSection: makes a lock that the same thread can take again
void InitializeCriticalSection(LPCRITICAL_SECTION section)
{
	section->room[0] = new std::recursive_mutex();
}

// Windows' DeleteCriticalSection: lets the lock go
void DeleteCriticalSection(LPCRITICAL_SECTION section)
{
	delete static_cast<std::recursive_mutex *>(section->room[0]);
	section->room[0] = NULL;
}

// Windows' EnterCriticalSection: takes the lock, waiting if another thread has it
void EnterCriticalSection(LPCRITICAL_SECTION section)
{
	static_cast<std::recursive_mutex *>(section->room[0])->lock();
}

// Windows' LeaveCriticalSection: gives the lock back
void LeaveCriticalSection(LPCRITICAL_SECTION section)
{
	static_cast<std::recursive_mutex *>(section->room[0])->unlock();
}

// Windows' CreateEventA: makes an event, set or not, that stays set until reset or is let through one waiter at a time
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manualReset, BOOL initiallySet, LPCSTR)
{
	EventHandle *made = new(std::nothrow) EventHandle();

	if (!made)
	{
		lastError = ERROR_NOT_ENOUGH_MEMORY;
		return NULL;
	}

	made->kind = kHandleEvent;
	made->manualReset = manualReset != 0;
	made->isSet = initiallySet != 0;
	return made;
}

// Windows' CreateEventW: CreateEventA
HANDLE CreateEventW(LPSECURITY_ATTRIBUTES security, BOOL manualReset, BOOL initiallySet, LPCWSTR)
{
	return CreateEventA(security, manualReset, initiallySet, NULL);
}

// Windows' SetEvent: sets the event and wakes the waiters
BOOL SetEvent(HANDLE event)
{
	OsHandle *any = (OsHandle *)event;

	if (!any || event == INVALID_HANDLE_VALUE || any->kind != kHandleEvent)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	EventHandle *handle = static_cast<EventHandle *>(any);

	{
		std::lock_guard<std::mutex> hold(handle->lock);
		handle->isSet = true;
	}

	handle->changed.notify_all();
	return TRUE;
}

// Windows' ResetEvent: clears the event
BOOL ResetEvent(HANDLE event)
{
	OsHandle *any = (OsHandle *)event;

	if (!any || event == INVALID_HANDLE_VALUE || any->kind != kHandleEvent)
	{
		lastError = ERROR_INVALID_HANDLE;
		return FALSE;
	}

	EventHandle *handle = static_cast<EventHandle *>(any);

	std::lock_guard<std::mutex> hold(handle->lock);
	handle->isSet = false;
	return TRUE;
}

// Windows' WaitForSingleObject: waits for an event to be set or a thread to end, for the milliseconds given (or without end); gives what ended the wait
DWORD WaitForSingleObject(HANDLE object, DWORD milliseconds)
{
	OsHandle *any = (OsHandle *)object;

	if (!any || object == INVALID_HANDLE_VALUE)
	{
		lastError = ERROR_INVALID_HANDLE;
		return WAIT_FAILED;
	}

	if (any->kind == kHandleEvent)
	{
		EventHandle *handle = static_cast<EventHandle *>(any);
		std::unique_lock<std::mutex> hold(handle->lock);

		if (milliseconds == INFINITE)
		{
			handle->changed.wait(hold, [handle] { return handle->isSet; });
		}
		else if (!handle->changed.wait_for(hold, std::chrono::milliseconds(milliseconds), [handle] { return handle->isSet; }))
		{
			return WAIT_TIMEOUT;
		}

		if (!handle->manualReset)
		{
			handle->isSet = false;
		}

		return WAIT_OBJECT_0;
	}

	if (any->kind == kHandleThread)
	{
		std::shared_ptr<ThreadState> state = static_cast<ThreadHandle *>(any)->state;
		std::unique_lock<std::mutex> hold(state->lock);

		if (milliseconds == INFINITE)
		{
			state->changed.wait(hold, [&state] { return state->done; });
		}
		else if (!state->changed.wait_for(hold, std::chrono::milliseconds(milliseconds), [&state] { return state->done; }))
		{
			return WAIT_TIMEOUT;
		}

		return WAIT_OBJECT_0;
	}

	lastError = ERROR_INVALID_HANDLE;
	return WAIT_FAILED;
}

// Windows' _beginthreadex: starts a thread on the function, with the argument; gives its handle
uintptr_t _beginthreadex(void *, unsigned, unsigned (*start)(void *), void *argument, unsigned, unsigned *threadId)
{
	ThreadHandle *made = new(std::nothrow) ThreadHandle();

	if (!made)
	{
		return 0;
	}

	made->kind = kHandleThread;
	made->state = std::make_shared<ThreadState>();

	std::shared_ptr<ThreadState> state = made->state;

	if (threadId)
	{
		*threadId = 0;
	}

	try
	{
		made->thread = std::thread([start, argument, state]
		{
			start(argument);

			{
				std::lock_guard<std::mutex> hold(state->lock);
				state->done = true;
			}

			state->changed.notify_all();
		});
	}
	catch (...)
	{
		delete made;
		return 0;
	}

	return (uintptr_t)made;
}

// Windows' CreateThread: the same, with the function's answer thrown away
HANDLE CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T, DWORD (*start)(LPVOID), LPVOID argument, DWORD, LPDWORD threadId)
{
	// the same thread, with the start function's answer thrown away
	struct Call
	{
		DWORD (*start)(LPVOID);
		LPVOID argument;
	};

	Call *call = new(std::nothrow) Call{ start, argument };

	if (!call)
	{
		return NULL;
	}

	uintptr_t const made = _beginthreadex(NULL, 0, [](void *given) -> unsigned
	{
		Call *each = (Call *)given;
		DWORD const answer = each->start(each->argument);

		delete each;
		return (unsigned)answer;
	}, call, 0, NULL);

	if (made == 0)
	{
		delete call;
		return NULL;
	}

	if (threadId)
	{
		*threadId = 0;
	}

	return (HANDLE)made;
}

// Windows' GetCurrentThreadId: the number of this thread
DWORD GetCurrentThreadId()
{
	return (DWORD)syscall(SYS_gettid);
}

// Windows' SystemParametersInfoA: refused here (no window or screen to ask about)
BOOL SystemParametersInfoA(UINT, UINT, PVOID, UINT)
{
	// no window, no monitors, no accessibility settings: Windows would answer for a screen; here there is none
	lastError = ERROR_INVALID_PARAMETER;
	return FALSE;
}

// UTF-8 to the wide letters (the letters are 32 bits wide here). Windows' own rules for UTF-8 (rewritten 2026-12-20, tests/linux/utf8_convert_test.cpp; before it a lax reader made C0 AF a slash, so a name
// checked as bytes could be opened as another): only well-formed text (ReadUtf8Letter). A bad stretch makes the call fail with MB_ERR_INVALID_CHARS in the flags (0, and ERROR_NO_UNICODE_TRANSLATION);
// without it, each bad stretch is ONE U+FFFD. A count of 0 or less than -1, no text, or a room of less than 0 is ERROR_INVALID_PARAMETER; a room of 0 asks how many letters it takes; a room too small
// is ERROR_INSUFFICIENT_BUFFER and nothing is written. The code page is ignored: every one is UTF-8 on Linux, and the flags other than MB_ERR_INVALID_CHARS are ignored as they were.
int MultiByteToWideChar(UINT, DWORD flags, LPCSTR from, int fromBytes, LPWSTR to, int toRoom)
{
	if (from == NULL || fromBytes == 0 || fromBytes < -1 || toRoom < 0 || (to == NULL && toRoom > 0))
	{
		lastError = ERROR_INVALID_PARAMETER;
		return 0;
	}

	size_t const length = (fromBytes < 0) ? strlen(from) + 1 : (size_t)fromBytes;

	if (length > (size_t)INT_MAX)
	{
		lastError = ERROR_INVALID_PARAMETER;
		return 0;
	}

	const unsigned char *const bytes = (const unsigned char *)from;
	size_t put = 0;

	// two passes when there is a room: the first counts (and refuses what has to be refused), the second writes, so that a room too small is told before a letter is written
	for (int pass = 0; pass < (toRoom > 0 ? 2 : 1); pass++)
	{
		put = 0;

		for (size_t at = 0; at < length;)
		{
			unsigned long code = 0xFFFD;
			size_t used = 1;

			if (!ReadUtf8Letter(bytes, length, at, &code, &used))
			{
				if (flags & MB_ERR_INVALID_CHARS)
				{
					lastError = ERROR_NO_UNICODE_TRANSLATION;
					return 0;
				}

				code = 0xFFFD;
			}

			if (pass == 1)
			{
				to[put] = (WCHAR)code;
			}

			put++;
			at += used;
		}

		if (pass == 0 && toRoom > 0 && put > (size_t)toRoom)
		{
			lastError = ERROR_INSUFFICIENT_BUFFER;
			return 0;
		}
	}

	return (int)put;
}

// The wide letters to UTF-8, with Windows' rules (rewritten 2026-12-20, the same test): a letter that is none (a surrogate, a number above U+10FFFF) fails the call with WC_ERR_INVALID_CHARS in the flags
// (0, and ERROR_NO_UNICODE_TRANSLATION); without it it becomes U+FFFD and a given *usedDefault says TRUE (so a caller that checks it refuses the name). A zero inside is a letter like the others when the
// count is given. Count, room and text as MultiByteToWideChar's. The other flags (WC_NO_BEST_FIT_CHARS ...) are ignored as they were.
int WideCharToMultiByte(UINT, DWORD flags, LPCWSTR from, int fromChars, LPSTR to, int toBytes, LPCSTR, LPBOOL usedDefault)
{
	if (usedDefault)
	{
		*usedDefault = FALSE;
	}

	if (from == NULL || fromChars == 0 || fromChars < -1 || toBytes < 0 || (to == NULL && toBytes > 0))
	{
		lastError = ERROR_INVALID_PARAMETER;
		return 0;
	}

	size_t const count = (fromChars < 0) ? wcslen(from) + 1 : (size_t)fromChars;

	if (count > (size_t)INT_MAX / 4)
	{
		lastError = ERROR_INVALID_PARAMETER;
		return 0;
	}

	size_t put = 0;

	// two passes when there is a room, as MultiByteToWideChar: counted first, written only when it all fits
	for (int pass = 0; pass < (toBytes > 0 ? 2 : 1); pass++)
	{
		put = 0;

		for (size_t i = 0; i < count; i++)
		{
			std::string letter;
			size_t added = 0;

			if (!AppendUtf8(&letter, (unsigned long)(unsigned int)from[i], &added))
			{
				if (flags & WC_ERR_INVALID_CHARS)
				{
					lastError = ERROR_NO_UNICODE_TRANSLATION;
					return 0;
				}

				if (usedDefault)
				{
					*usedDefault = TRUE;
				}
			}

			if (pass == 1)
			{
				memcpy(to + put, letter.data(), added);
			}

			put += added;
		}

		if (pass == 0 && toBytes > 0 && put > (size_t)toBytes)
		{
			lastError = ERROR_INSUFFICIENT_BUFFER;
			return 0;
		}
	}

	return (int)put;
}

// Windows' GetLocalTime: the date and time now in the machine's zone
void GetLocalTime(LPSYSTEMTIME now)
{
	struct timespec real;
	struct tm local;

	memset(now, 0, sizeof(*now));
	clock_gettime(CLOCK_REALTIME, &real);

	time_t const seconds = real.tv_sec;

	if (localtime_r(&seconds, &local))
	{
		now->wYear = (WORD)(local.tm_year + 1900);
		now->wMonth = (WORD)(local.tm_mon + 1);
		now->wDayOfWeek = (WORD)local.tm_wday;
		now->wDay = (WORD)local.tm_mday;
		now->wHour = (WORD)local.tm_hour;
		now->wMinute = (WORD)local.tm_min;
		now->wSecond = (WORD)local.tm_sec;
		now->wMilliseconds = (WORD)(real.tv_nsec / 1000000L);
	}
}

// Windows' CompareFileTime: -1, 0 or 1 as the first is before, the same or after the second
LONG CompareFileTime(const FILETIME *first, const FILETIME *second)
{
	uint64_t const a = ((uint64_t)first->dwHighDateTime << 32) | first->dwLowDateTime;
	uint64_t const b = ((uint64_t)second->dwHighDateTime << 32) | second->dwLowDateTime;

	return a < b ? -1 : (a > b ? 1 : 0);
}

// ---- _findfirst64 and its friends (corecrt_io.h): the folder lister again, in the C library's shape

// The C library's folder lister (_findfirst64 and the others) made from FindFirstFileA
namespace
{
	// What _findfirst64 gives back: the search handle
	struct CFindSearch
	{
		HANDLE search;
	};

	// Fills the C library's find record from a Windows one
	void FromFindData(const WIN32_FIND_DATAA &from, struct __finddata64_t *to)
	{
		to->attrib = 0;

		if (from.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			to->attrib |= _A_SUBDIR;
		}

		if (from.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)
		{
			to->attrib |= _A_HIDDEN;
		}

		if (from.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)
		{
			to->attrib |= _A_SYSTEM;
		}

		if (from.dwFileAttributes & FILE_ATTRIBUTE_READONLY)
		{
			to->attrib |= _A_RDONLY;
		}

		// a file time is 100 nanoseconds since 1601; the C library says seconds since 1970
		int64_t const written = ((int64_t)from.ftLastWriteTime.dwHighDateTime << 32) | from.ftLastWriteTime.dwLowDateTime;
		int64_t const unixSeconds = written / 10000000 - 11644473600LL;

		to->time_create = unixSeconds;
		to->time_access = unixSeconds;
		to->time_write = unixSeconds;
		to->size = ((int64_t)from.nFileSizeHigh << 32) | from.nFileSizeLow;
		strncpy(to->name, from.cFileName, sizeof(to->name) - 1);
		to->name[sizeof(to->name) - 1] = 0;
	}
}

// The C library's _findfirst64: starts a search for the mask; -1 when there is nothing
intptr_t _findfirst64(const char *mask, struct __finddata64_t *found)
{
	WIN32_FIND_DATAA data;
	HANDLE const search = FindFirstFileA(mask, &data);

	if (search == INVALID_HANDLE_VALUE)
	{
		return -1;
	}

	CFindSearch *const made = new(std::nothrow) CFindSearch();

	if (!made)
	{
		FindClose(search);
		return -1;
	}

	made->search = search;
	FromFindData(data, found);
	return (intptr_t)made;
}

// The C library's _findnext64: the next match; -1 at the end
int _findnext64(intptr_t search, struct __finddata64_t *found)
{
	WIN32_FIND_DATAA data;

	if (search == -1 || !FindNextFileA(((CFindSearch *)search)->search, &data))
	{
		return -1;
	}

	FromFindData(data, found);
	return 0;
}

// The C library's _findclose: lets the search go
int _findclose(intptr_t search)
{
	if (search == -1)
	{
		return -1;
	}

	CFindSearch *const closed = (CFindSearch *)search;

	FindClose(closed->search);
	delete closed;
	return 0;
}

// ---- the stand-in's own helpers

// A folder made if it is not there, with no one but the player able to open it (XDG's rule for the folders it names). Only the last part of the
// path is made: its parent has to be there already, so a path that points far from anything the player has made nothing at all.
static bool FolderIsThereOrMade(const char *path)
{
	struct stat about;

	if (stat(path, &about) == 0)
	{
		return S_ISDIR(about.st_mode);
	}

	return errno == ENOENT && mkdir(path, 0700) == 0;
}

// The folder the player's data goes in, by the XDG rule ($XDG_DATA_HOME if it is a whole path, else $HOME/.local/share), made if it is not there; false when it cannot be, or is too long
bool Posix_PlayersFolder(char *into, size_t room)
{
	// The player's data folder, by the XDG rule: $XDG_DATA_HOME if it is set to a whole path (one that starts at the root: a relative one is
	// refused, as the rule says), else $HOME/.local/share, made if it is not there (.local first). The game then makes its own folder in it.
	// A path too long to leave the game room for its own folder name is refused, and the game falls back as it does when Windows has no Documents.
	const char *const data = getenv("XDG_DATA_HOME");
	const char *const home = getenv("HOME");
	std::string folder;

	if (data && data[0] == '/')
	{
		folder = data;

		while (folder.size() > 1 && folder[folder.size() - 1] == '/')
		{
			folder.erase(folder.size() - 1);
		}

		// room is MAX_PATH on Windows terms: the folder has to leave the game's own folder name (and its files) a place under it
		if (folder.size() + 64 > room || !FolderIsThereOrMade(folder.c_str()))
		{
			return false;
		}
	}
	else if (home && home[0] == '/')
	{
		std::string const local = std::string(home) + "/.local";

		folder = local + "/share";

		if (folder.size() + 64 > room || !FolderIsThereOrMade(local.c_str()) || !FolderIsThereOrMade(folder.c_str()))
		{
			return false;
		}
	}
	else
	{
		return false;
	}

	// The copy is told the room it has and always ends with a 0; the length was checked above, so the whole folder fits with room to spare.
	// (Modified 2026-12-17 for the AvP port: the folder comes from the environment, and a copy that knows its room can't write past it.)
	int const wrote = snprintf(into, room, "%s", folder.c_str());
	return wrote >= 0 && (size_t)wrote < room;
}

// The path as the name finder spells it on the real disk; false when it cannot be found or does not fit
bool Posix_SpellPath(const char *path, char *spelled, size_t room)
{
	std::string made;

	if (!Spell(path, &made) || made.size() + 1 > room)
	{
		return false;
	}

	memcpy(spelled, made.c_str(), made.size() + 1);
	return true;
}

// A handle for a POSIX file number, so the game's Windows code can read and write it
HANDLE Posix_HandleOfDescriptor(int descriptor)
{
	FileHandle *made = new(std::nothrow) FileHandle();

	if (!made)
	{
		return INVALID_HANDLE_VALUE;
	}

	made->kind = kHandleFile;
	made->fd = descriptor;
	return made;
}

// TAKES THE HANDLE AWAY: the descriptor comes out, and the HANDLE is freed, so it must never be used or closed again (the
// descriptor is now the caller's to close). For a caller that hands the file over to something else, as _open_osfhandle does on
// Windows (plain_write.h gives it to the C library's FILE). Only to look at the descriptor, use Posix_PeekDescriptor.
int Posix_DescriptorOfHandle(HANDLE handle)
{
	FileHandle *file = FileOf(handle);
	int descriptor = -1;

	if (file)
	{
		descriptor = file->fd;
		delete file;
	}

	return descriptor;
}

// ONLY LOOKS: the descriptor of an open file's HANDLE, and the HANDLE stays as it was, still the caller's to use and to close.
// -1 when the HANDLE is not an open file's. For a question asked of an open file (its number, its path, a rename).
int Posix_PeekDescriptor(HANDLE handle)
{
	FileHandle const *file = FileOf(handle);

	return file ? file->fd : -1;
}
