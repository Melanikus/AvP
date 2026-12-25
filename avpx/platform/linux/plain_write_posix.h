// plain_write_posix.h: the POSIX bodies of PlainWrite_Open and PlainRead_Open (plain_write.h says what each is for and why). Written 2026-12-15
// for the AvP port (proof of concept). Windows has its own bodies in plain_write.h, and nothing here is built there. Modified 2026-12-18 for the
// AvP port: PlainRead_Open's body added, at the end, for the OpenGL renderer's shaders folder.
//
// The same four guarantees, in POSIX's own words:
//   1. The folder the file goes in is opened as itself (O_DIRECTORY | O_NOFOLLOW, so a link in its place is refused) and held while the file is opened.
//   2. A new file is made with O_CREAT | O_EXCL | O_NOFOLLOW, which fails if anything at all is there. A name that is there must be a plain file with one
//      name (not a folder, not a link, not a second name of another file); it is opened with O_NOFOLLOW, and the file opened must be the very same one
//      (the same disk and file number), still with one name, before it is emptied (ftruncate, never O_TRUNC on the open).
//   3. The file is opened relative to the held folder (openat), so it lies in that folder and nowhere else.
//   4. Everything is written through that one descriptor, which the HANDLE of avpx/platform/linux/include/windows.h holds.
// The folders above the held one are followed as they are, as on Windows. The path is first spelled as the disk spells it (the name finder), so a
// folder or a file that is there in other capitals is the one written.

#ifndef PLAIN_WRITE_POSIX_H
#define PLAIN_WRITE_POSIX_H

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>

// The words for a refusal: what was refused and the error number
inline std::string PlainWrite_Error(const char *what, DWORD error)
{
	return std::string(what) + " (error " + std::to_string((unsigned long long)error) + ")";
}

// Opens a file to write as plain_write.h asks: the folder is opened as itself and held, a new file is made only if nothing is there, a file that is there must be a plain file with one name and is cut with ftruncate, everything through the held folder. Gives a handle, or INVALID_HANDLE_VALUE with why.
inline HANDLE PlainWrite_Open(const std::string &path, DWORD access, DWORD share, DWORD disposition, DWORD flags, std::string *why)
{
	(void)share;
	(void)flags;

	std::string ignored;
	std::string &whyNot = why ? *why : ignored;
	char spelled[4096];

	whyNot.clear();

	if (!Posix_SpellPath(path.c_str(), spelled, sizeof(spelled)))
	{
		whyNot = "the path is refused or too long";
		SetLastError(ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}

	std::string const whole = spelled;
	size_t const slash = whole.find_last_of('/');
	std::string const folder = (slash == std::string::npos) ? std::string(".") : (slash == 0 ? std::string("/") : whole.substr(0, slash));
	std::string const name = (slash == std::string::npos) ? whole : whole.substr(slash + 1);

	if (name.empty() || name == "." || name == "..")
	{
		whyNot = "there is no file name";
		SetLastError(ERROR_INVALID_PARAMETER);
		return INVALID_HANDLE_VALUE;
	}

	// 1. the folder, as itself
	int const held = open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

	if (held < 0)
	{
		whyNot = PlainWrite_Error(errno == ELOOP ? "the folder is a link" : (errno == ENOENT ? "the folder is not there" : "the folder can't be opened as a folder"), (DWORD)errno);
		SetLastError(errno == ENOENT ? ERROR_PATH_NOT_FOUND : ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}

	bool const writes = (access & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA)) != 0;
	bool const reads = (access & (GENERIC_READ | FILE_READ_DATA)) != 0;
	int const how = (reads && writes) ? O_RDWR : (writes ? O_WRONLY : O_RDONLY);
	struct stat before;
	bool const there = fstatat(held, name.c_str(), &before, AT_SYMLINK_NOFOLLOW) == 0;
	int file = -1;

	if (!there)
	{
		if (disposition == OPEN_EXISTING || disposition == TRUNCATE_EXISTING)
		{
			close(held);
			whyNot = "the file is not there";
			SetLastError(ERROR_FILE_NOT_FOUND);
			return INVALID_HANDLE_VALUE;
		}

		// 2. nothing there: a new file, which fails if anything at all appears meanwhile
		file = openat(held, name.c_str(), how | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
	}
	else
	{
		if (disposition == CREATE_NEW)
		{
			close(held);
			whyNot = "a file is there already";
			SetLastError(ERROR_FILE_EXISTS);
			return INVALID_HANDLE_VALUE;
		}

		if (!S_ISREG(before.st_mode) || before.st_nlink != 1)
		{
			close(held);
			whyNot = S_ISLNK(before.st_mode) ? "the name is a link" : (S_ISDIR(before.st_mode) ? "the name is a folder" : (S_ISREG(before.st_mode) ? "the file has more than one name" : "the name is not a plain file"));
			SetLastError(ERROR_ACCESS_DENIED);
			return INVALID_HANDLE_VALUE;
		}

		// O_NONBLOCK: if the plain file looked at above is taken away and a pipe is put at its name in between, an open to write would wait for ever for a
		// reader (an open to read, for a writer). With it the open of a pipe with no reader fails at once, and one that succeeds is refused just below
		// (S_ISREG); for the plain file this is, it changes nothing. O_NOCTTY: never a terminal, if a terminal's device is what is there (changed 2026-12-18 for
		// the AvP port, the review of the shader reads: a pipe swapped in between the look and the open waited for ever).
		file = openat(held, name.c_str(), how | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);

		struct stat now;

		if (file >= 0 && (fstat(file, &now) != 0 || !S_ISREG(now.st_mode) || now.st_nlink != 1 || now.st_dev != before.st_dev || now.st_ino != before.st_ino))
		{
			close(file);
			close(held);
			whyNot = "the file was changed while it was opened";
			SetLastError(ERROR_ACCESS_DENIED);
			return INVALID_HANDLE_VALUE;
		}

		// only now, when it is the very file looked at, is it emptied
		if (file >= 0 && (disposition == CREATE_ALWAYS || disposition == TRUNCATE_EXISTING) && ftruncate(file, 0) != 0)
		{
			whyNot = PlainWrite_Error("the file can't be emptied", (DWORD)errno);
			close(file);
			close(held);
			SetLastError(ERROR_ACCESS_DENIED);
			return INVALID_HANDLE_VALUE;
		}
	}

	close(held);

	if (file < 0)
	{
		whyNot = PlainWrite_Error("the file can't be opened", (DWORD)errno);
		SetLastError(errno == EEXIST ? ERROR_FILE_EXISTS : ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}

	// The HANDLE that holds the descriptor. When there is no memory for it, the descriptor is closed, never left open with nothing to close it
	// (changed 2026-12-18 for the AvP port: it was left open). A file made or emptied above stays so, as on Windows when a later step fails.
	HANDLE const handle = Posix_HandleOfDescriptor(file);

	if (handle == INVALID_HANDLE_VALUE)
	{
		close(file);
		whyNot = "there is no memory to hold the open file";
		SetLastError(ERROR_NOT_ENOUGH_MEMORY);
	}

	return handle;
}

// PlainRead_Open (plain_write.h: a READ only of a plain file inside one folder, with one name), in POSIX's own words:
//   1. The folder is opened as itself (O_DIRECTORY) and held while the file is opened by its name in it (openat), so the file is in that
//      folder. The folder itself is followed as it is, as on Windows: if it is a link, that is where the player put it.
//   2. The file is opened with O_NOFOLLOW, so a link at its name is refused wherever it leads (on Windows a link that stays inside the folder
//      is let through; here none is), with O_NONBLOCK, so that a pipe or a device at its name can't keep the game waiting in the open
//      (for a plain file, the only kind kept, it changes nothing), and with O_NOCTTY, so that a terminal's device can't become the game's.
//   3. What is open is judged: a plain file (not a folder, a pipe or a device) with one name (not a second name, a hard link, of a file
//      somewhere else).
// A name is one file's name in the folder itself: a name with a / in it, "." or ".." is refused (no caller names a file below the folder).
// Gives back the open file as the HANDLE of avpx/platform/linux/include/windows.h, or INVALID_HANDLE_VALUE with why set and the last error set;
// why is left empty when nothing is at the name or the folder isn't there, as on Windows, so that a caller can tell a file that isn't there
// from one refused. why is never null. Nothing is read here: the caller reads through the handle, and bounds how much.
// tests/linux/plain_read_test.cpp tries each case. (Added 2026-12-18 for the AvP port.)
inline HANDLE PlainRead_Open(const std::string &folder, const std::string &name, std::string *why)
{
	why->clear();

	if (name.empty() || name == "." || name == ".." || name.find('/') != std::string::npos)
	{
		*why = "its name isn't the name of a file in the folder itself";
		SetLastError(ERROR_INVALID_PARAMETER);
		return INVALID_HANDLE_VALUE;
	}

	// 1. the folder, held while the file is opened in it
	int const held = open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);

	if (held < 0)
	{
		int const error = errno;

		if (error != ENOENT)
		{
			*why = PlainWrite_Error("its folder can't be opened as a folder", (DWORD)error);
		}

		SetLastError(error == ENOENT ? ERROR_PATH_NOT_FOUND : ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}

	// 2. the file, by its name in that folder, never through a link, and never waited on
	int const file = openat(held, name.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);
	int const error = errno;

	close(held);

	if (file < 0)
	{
		if (error != ENOENT)
		{
			*why = PlainWrite_Error(error == ELOOP ? "the name is a link" : "it can't be opened", (DWORD)error);
		}

		SetLastError(error == ENOENT ? ERROR_FILE_NOT_FOUND : ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}

	// 3. what is open: a plain file with one name
	struct stat what;
	char const *const whyNot = fstat(file, &what) != 0 ? "what is open can't be asked what it is" : S_ISDIR(what.st_mode) ? "the name is a folder" :
		!S_ISREG(what.st_mode) ? "the name is not a plain file" : what.st_nlink != 1 ? "the file has more than one name" : NULL;

	if (whyNot)
	{
		close(file);
		*why = whyNot;
		SetLastError(ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}

	HANDLE const handle = Posix_HandleOfDescriptor(file);

	if (handle == INVALID_HANDLE_VALUE)
	{
		close(file);
		*why = "there is no memory to hold the open file";
		SetLastError(ERROR_NOT_ENOUGH_MEMORY);
	}

	return handle;
}

#endif
