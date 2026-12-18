// plain_write_posix.h: the POSIX body of PlainWrite_Open (plain_write.h says what a plain write is and why). Written 2026-12-15 for the AvP port
// (proof of concept). Windows has its own body in plain_write.h, and nothing here is built there.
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

inline std::string PlainWrite_Error(const char *what, DWORD error)
{
	return std::string(what) + " (error " + std::to_string((unsigned long long)error) + ")";
}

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

		file = openat(held, name.c_str(), how | O_NOFOLLOW | O_CLOEXEC);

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

	return Posix_HandleOfDescriptor(file);
}

#endif
