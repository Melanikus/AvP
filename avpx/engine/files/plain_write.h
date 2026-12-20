// A PLAIN WRITE: opening a file to write it in a way that never writes through a link. Written 2026-11-23 by Melanikus (Drake) for
// the AvP port (card 6, Tao 1 and 3; Vasquez found that FileStream opened its files with a plain CreateFile, and the sweep that followed
// found the same in every way the game writes a file).
//
// WHY: a plain CreateFile or fopen follows whatever is at the name. If something put a link there (a symbolic link to another file),
// or made the name a second name of another file (a hard link), or made the folder a junction to another folder, the game emptied and
// wrote THAT file instead, wherever it was. The game writes its settings, profiles, saves and logs in the player's Documents and in its
// own folder, where other programs write too, so anything there may have been put there by someone else.
//
// HOW (PlainWrite_Open):
//   1. The folder it goes in is opened as itself (never followed), looked at, and held while the file is opened: it must be a folder and
//      not a link. Holding it (no FILE_SHARE_DELETE) means nobody can rename it, or swap it for a junction, meanwhile.
//   2. The name is opened as itself, only to look at it.
//      - Nothing there: a new file is made, as itself (CREATE_NEW, which never follows a link and fails if anything at all appeared).
//      - Something there: it must be a file on a disk, not a folder, not a link, with exactly one name. Then it's opened for writing,
//        and that open file must be the very same file (the same disk and file number), still with one name. Only then, if it's to be
//        emptied, is it emptied. So a file swapped for a link in between, or given a second name, is never emptied or written.
//   3. The file opened must lie in the folder held: its final path's folder (asked of its own handle) is the held folder's final path
//      (asked of the held handle), the whole of it, in any capitals as NTFS compares them (PlainWrite_SameFolder). Opening by a name reads
//      the path again from its top, so a folder ABOVE the one held, swapped for a junction between the two opens, would lead elsewhere;
//      that open is refused (and a new file it made there is taken away again). (Frost's review of #294, MUST 1.)
//   4. Everything is written through that one handle.
//      A NEW file is held with DELETE access too until it is closed (so that one made in the wrong place, step 3, can be taken away through
//      its own handle): another program may read it meanwhile only if it asks to share deleting (FILE_SHARE_DELETE). Notepad and PowerShell's
//      Get-Content don't, so they can't open such a file until the game closes it (Frost's nit on c8af6ba2).
//
// WHAT IS GUARDED, AND WHAT ISN'T (Bishop 2 and Frost, 2026-11-23): the folder a file goes in, and the file itself, are judged; the folders
// above them are followed as they are. That is on purpose: a player may have their Documents moved by a junction, or kept in OneDrive,
// and the game must save there. Those folders are the player's own. What this guards against is hostile game data: a map pack, a
// language.txt, a settings file, a picture in a folder the game writes in. Such data can put a FILE where the game writes (a link, a second
// name), and that is refused; it can't make a junction out of the player's own folders above. And a swap above while a file is being
// opened is caught by step 3.
//
// WHAT COUNTS AS A LINK: a reparse point that stands for another name, a symbolic link or a junction (or a mount point). Windows calls
// these "name surrogates", and the handle says so. A hard link is a file with more than one name, and it's refused too. OTHER reparse
// points are not links, and are written as usual: OneDrive keeps the files of a synced Documents folder as reparse points of its own,
// and the save folder is in Documents, so refusing every reparse point would stop OneDrive's players saving anything. (The player's
// yeses to servers.cfg lines avoid the question by living in %LOCALAPPDATA%, which OneDrive doesn't sync (servers_yes_store.h). The
// save folder can't move there: players look for their saves in Documents.)
//
// PlainWrite_FOpen does the same for the C library's FILE, so that fopen's "w", "a" and "+" modes go through it too.
// IT WRITES IN PLACE (what is true today, and a rule we keep for now: decided 2026-12-20): the file is opened and written where it stands, not written beside and renamed into place (a FILE can't be
// renamed when it is closed), so a program that ends while it writes leaves a SHORT FILE under the name. This is the writing open of: the game's own config (ConfigFile.cpp, the two writers), every
// writing mode of avp_open_userfile and avp_fopen (utilities.cpp: a player's profile data, config files, screenshots), the film recorder (hudson_film_raw_posix.cpp), shadow_debug.cpp and the Hudson test
// code. So a player's config and profile ARE written in place, as the game always did them, now safe against links. A file the EDITOR keeps for its user (a saved level, its settings file) is put in place by
// PutInPlace (the editor's put_in_place.h): written beside and moved over, never by this. Writing the game's config and profile that way too is a card of its own.
//
// PlainRead_Open holds a READ to the same rules, inside one folder: the file read must be a plain file inside that folder, with one name,
// so that no link, junction or second name inside the folder leads the read to a file somewhere else (added 2026-12-18 for the AvP port,
// the second review of AvP #477, for the game's shaders folder). Both renderers read their shader files through it (d3_func.cpp's
// ReadShaderBytes, render_gl.cpp's ReadTheText); its Linux body is in avpx/platform/linux/plain_write_posix.h, and refuses every link at
// the file's name, and a pipe or a device, without waiting in the open.
//
// tests/plain_write_test.cpp tries both, and FileStream's write, on plain files, folders and a device, and on GitHub's machines (where
// making links is allowed: antivirus programs watch for it) on symbolic links, hard links and junctions.
#ifndef PLAIN_WRITE_H
#define PLAIN_WRITE_H

#include "os_header.h"
#ifdef _WIN32
// _open_osfhandle and _close: the C library's <io.h> says them by including <corecrt_io.h>, which is included here by its own name,
// because the game has an io.h of its own (avpx/engine/core/io.h) that comes first on the include path and hides the C library's
#include <corecrt_io.h>
#endif
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "plain_name.h"   // PlainName_WhyRefused: which names PlainRead_Open opens at all (Windows)

#ifdef _WIN32
// Does this open file or folder stand for another name (a symbolic link, a junction or a mount point)? Asked of the handle itself. When
// Windows can't say, it's taken as a link.
inline bool PlainWrite_HandleIsLink(HANDLE handle)
{
	FILE_ATTRIBUTE_TAG_INFO tag = {};

	if (!::GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &tag, sizeof(tag)))
	{
		return true;
	}

	return (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && IsReparseTagNameSurrogate(tag.ReparseTag);
}

// "" when the open handle is a file on a disk, not a folder, not a link, with exactly one name; else why not. what is filled in.
inline std::string PlainWrite_FileWhy(HANDLE file, BY_HANDLE_FILE_INFORMATION *what)
{
	if (::GetFileType(file) != FILE_TYPE_DISK)
	{
		return "it isn't a file on a disk (it is a device's name)";
	}

	if (!::GetFileInformationByHandle(file, what))
	{
		return "Windows can't say what it is";
	}

	if ((what->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
	{
		return "a folder has that name";
	}

	if (PlainWrite_HandleIsLink(file))
	{
		return "it is a link to somewhere else";
	}

	if (what->nNumberOfLinks != 1)
	{
		return "it is one of " + std::to_string((unsigned long long)what->nNumberOfLinks) + " names of the same file (a hard link)";
	}

	return std::string();
}

// The folder a path's file goes in: all before its last \ or /, or "." (the folder the game runs in) when it has none
inline std::string PlainWrite_FolderOf(const std::string &path)
{
	size_t const slash = path.find_last_of("\\/");

	if (slash == std::string::npos)
	{
		return ".";
	}

	if (slash == 0 || (slash == 2 && path[1] == ':'))
	{
		return path.substr(0, slash + 1);   // the top of a disk: "\" or "C:\"
	}

	return path.substr(0, slash);
}

inline std::string PlainWrite_Error(const char *what, DWORD error)
{
	return std::string(what) + " (Windows error " + std::to_string((unsigned long long)error) + ")";
}

// An open file's or folder's final path, as Windows has it (every link on the way followed), asked of the handle itself, never of a name.
// how: FILE_NAME_NORMALIZED (the names as they are on the disk, which reads each folder above) or FILE_NAME_OPENED (as they were opened),
// with VOLUME_NAME_DOS. The room grows to what Windows says it needs, so a long path is never cut short. False if it can't, Windows' last
// error set.
inline bool PlainWrite_FinalPath(HANDLE handle, std::wstring *path, DWORD how = FILE_NAME_NORMALIZED | VOLUME_NAME_DOS)
{
	std::wstring room(MAX_PATH, L'\0');

	for (int tries = 0; tries < 3; tries++)
	{
		DWORD const length = ::GetFinalPathNameByHandleW(handle, &room[0], (DWORD)room.size(), how);

		if (length == 0)
		{
			return false;
		}

		if (length < room.size())
		{
			path->assign(room.c_str(), length);
			return true;
		}

		room.assign((size_t)length + 1, L'\0');   // it said how much it needs, the 0 at its end included
	}

	return false;
}

// Does the open file lie in the open folder? The file's final path, its last name taken off, must be the folder's final path: the whole
// of it (so C:\a\b is never taken for C:\a\bc), in any capitals as NTFS compares names (CompareStringOrdinal, which knows every letter, not
// only a to z, so a Documents path with accents compares right). Asked of the two handles, never of names (plain_write.h, step 3).
// The names as they are on the disk are asked first; where Windows can't give those (normalizing reads each folder above, and a share
// may not let the player list one), both are asked again as they were opened, which is still the path after every link, so the compare
// stays sound (Frost's SHOULD 1 on c8af6ba2). why (when it isn't): either words that Windows couldn't say where they are, with its error,
// or that the file isn't in the folder.
inline bool PlainWrite_SameFolder(HANDLE folder, HANDLE file, std::string *why = NULL)
{
	std::string ignored;
	std::string &whyNot = why ? *why : ignored;
	std::wstring folderPath, filePath;

	if (!PlainWrite_FinalPath(folder, &folderPath) || !PlainWrite_FinalPath(file, &filePath))
	{
		DWORD const how = FILE_NAME_OPENED | VOLUME_NAME_DOS;

		if (!PlainWrite_FinalPath(folder, &folderPath, how) || !PlainWrite_FinalPath(file, &filePath, how))
		{
			whyNot = PlainWrite_Error("Windows can't say where the file or its folder is, so it can't be shown to be in the folder held", ::GetLastError());
			return false;
		}
	}

	size_t const slash = filePath.find_last_of(L'\\');

	if (slash == std::wstring::npos)
	{
		whyNot = "Windows gave the file no folder";
		return false;
	}

	std::wstring const fileFolder = filePath.substr(0, slash);

	// the top of a disk is "\\?\C:\" for the folder and "\\?\C:\x" for a file in it: the folder's last \ goes, so the two compare alike
	while (folderPath.size() > 1 && folderPath.back() == L'\\')
	{
		folderPath.pop_back();
	}

	if (::CompareStringOrdinal(fileFolder.c_str(), (int)fileFolder.size(), folderPath.c_str(), (int)folderPath.size(), TRUE) != CSTR_EQUAL)
	{
		whyNot = "it isn't in the folder held (a folder above was swapped while it was being opened)";
		return false;
	}

	return true;
}

// Does the open file lie inside the open folder: in it, or in a folder below it? The folder's final path and a \ must begin the file's final
// path, in any capitals as NTFS compares names. Both are asked of the handles, never of names, and asked again as they were opened where
// Windows can't give them as they are on the disk, as PlainWrite_SameFolder does. why (when it isn't): words that Windows couldn't say where
// they are, with its error, or that the file lies outside the folder. (Added 2026-12-18 for the AvP port, for PlainRead_Open.)
inline bool PlainWrite_InsideFolder(HANDLE folder, HANDLE file, std::string *why = NULL)
{
	std::string ignored;
	std::string &whyNot = why ? *why : ignored;
	std::wstring folderPath, filePath;

	if (!PlainWrite_FinalPath(folder, &folderPath) || !PlainWrite_FinalPath(file, &filePath))
	{
		DWORD const how = FILE_NAME_OPENED | VOLUME_NAME_DOS;

		if (!PlainWrite_FinalPath(folder, &folderPath, how) || !PlainWrite_FinalPath(file, &filePath, how))
		{
			whyNot = PlainWrite_Error("Windows can't say where the file or its folder is, so it can't be shown to be inside the folder", ::GetLastError());
			return false;
		}
	}

	// the top of a disk is "\\?\C:\": its last \ goes, so that "\\?\C:" and a \ begin every file on it, as for any other folder
	while (folderPath.size() > 1 && folderPath.back() == L'\\')
	{
		folderPath.pop_back();
	}

	// the folder's whole path, then a \, then at least one letter of a name: so C:\a\bc\x is never taken to be inside C:\a\b
	if (filePath.size() <= folderPath.size() + 1 || filePath[folderPath.size()] != L'\\' ||
		::CompareStringOrdinal(filePath.c_str(), (int)folderPath.size(), folderPath.c_str(), (int)folderPath.size(), TRUE) != CSTR_EQUAL)
	{
		whyNot = "it lies outside the folder (where it really is, after every link and junction, isn't inside it)";
		return false;
	}

	return true;
}

// Opens folder/name to READ it, only when it is a plain file inside folder with one name (the top of this file, PlainRead_Open):
//   0. The name is one file's name in the folder itself, and one that Windows opens as just a file (plain_name.h, the rule shader_include.h holds an #include
//      to as well): not empty, not "." or "..", with no /, \ or : in it (so that no name leads below the folder, up out of it, to a drive or into a file's
//      other stream; no caller names a file below the folder), no control character, no byte above 127, no ending in a dot or a space (Windows takes those
//      off, so what is opened isn't what was named), and not a device's name (CON, NUL, COM1 and the like, which Windows opens as the device in any
//      folder). Nothing is opened for a name that isn't. (Added 2026-12-18 for the AvP port, the review of the shader reads: Windows had no such rule, and
//      Linux has its own. The device names, the endings and the bytes were added in the review of that change: before it, only PlainWrite_FileWhy refused a
//      device, after it was open, and a name ending in a dot was read as the file without it.)
//   1. The folder is opened and held while the file is opened, without FILE_SHARE_DELETE, so that it can't be renamed, or swapped for a
//      junction, meanwhile. The folder itself is followed as it is: if it is a junction, that is where the player put it, as for a write
//      (WHAT IS GUARDED, above).
//   2. The file is opened by its name in that folder, to read (GENERIC_READ, shared only for reading), following whatever Windows follows.
//   3. What is open is judged, never the name: a file on a disk, not a folder, with exactly one name (PlainWrite_FileWhy), and its final
//      path inside the held folder's (PlainWrite_InsideFolder). So a symbolic link inside the folder that leads out of it, a junction in it
//      to another folder, and a second name (a hard link) of a file elsewhere are each refused, and nothing is read from them.
// Nothing is read here: the caller reads through the handle given back, and bounds how much (ReadShaderBytes and render_gl.cpp's ReadTheText
// ask its size first).
// Gives back the open file, or INVALID_HANDLE_VALUE with why set (words for the log) and Windows' last error set. why is left empty when
// nothing is at the name, or the folder isn't there (Windows' ERROR_FILE_NOT_FOUND or ERROR_PATH_NOT_FOUND), so that a caller can tell a
// file that isn't there from one refused. why is never null.
inline HANDLE PlainRead_Open(const std::string &folder, const std::string &name, std::string *why)
{
	why->clear();

	const char *const badName = PlainName_WhyRefused(name.data(), name.size());

	if (badName)
	{
		*why = badName;
		::SetLastError(ERROR_INVALID_PARAMETER);
		return INVALID_HANDLE_VALUE;
	}

	HANDLE const held = ::CreateFileA(folder.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
		FILE_FLAG_BACKUP_SEMANTICS, NULL);

	if (held == INVALID_HANDLE_VALUE)
	{
		DWORD const error = ::GetLastError();

		if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
		{
			*why = PlainWrite_Error("its folder can't be opened", error);
		}

		::SetLastError(error);
		return INVALID_HANDLE_VALUE;
	}

	BY_HANDLE_FILE_INFORMATION aboutFolder = {};

	if (!::GetFileInformationByHandle(held, &aboutFolder) || (aboutFolder.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
	{
		::CloseHandle(held);
		*why = "what should be its folder isn't a folder";
		::SetLastError(ERROR_DIRECTORY);
		return INVALID_HANDLE_VALUE;
	}

	HANDLE file = ::CreateFileA((folder + "/" + name).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	DWORD error = ::GetLastError();

	if (file == INVALID_HANDLE_VALUE)
	{
		if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
		{
			*why = PlainWrite_Error("it can't be opened", error);
		}
	}
	else
	{
		BY_HANDLE_FILE_INFORMATION what = {};
		std::string whyNot = PlainWrite_FileWhy(file, &what);

		if (whyNot.empty())
		{
			PlainWrite_InsideFolder(held, file, &whyNot);
		}

		if (!whyNot.empty())
		{
			::CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
			*why = whyNot;
			error = ERROR_ACCESS_DENIED;
		}
	}

	::CloseHandle(held);

	if (file == INVALID_HANDLE_VALUE)
	{
		::SetLastError(error);
	}

	return file;
}

// Opens path to write it, as the top of this file says. access, share and flags are CreateFile's (flags: its attributes and FILE_FLAG_s
// for the open file; never a flag that follows or skips a link, which this decides). disposition is CreateFile's too:
//   CREATE_ALWAYS     made if it isn't there, and emptied if it is (fopen's "w")
//   OPEN_ALWAYS       made if it isn't there, kept as it is if it is (fopen's "a")
//   CREATE_NEW        made, only if nothing is there
//   OPEN_EXISTING     opened, only if it is there, kept as it is (fopen's "r+")
//   TRUNCATE_EXISTING opened, only if it is there, and emptied
// Gives back the open file, or INVALID_HANDLE_VALUE with why set (words for the log) and Windows' last error set. Nothing that was there
// is written or emptied unless it is the plain file judged here.
inline HANDLE PlainWrite_Open(const std::string &path, DWORD access, DWORD share, DWORD disposition, DWORD flags, std::string *why)
{
	std::string ignored;
	std::string &whyNot = why ? *why : ignored;
	whyNot.clear();
	DWORD error = ERROR_ACCESS_DENIED;

	flags &= ~(DWORD)(FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_DELETE_ON_CLOSE | FILE_FLAG_POSIX_SEMANTICS);

	if ((flags & 0xFFFF) == 0)
	{
		flags |= FILE_ATTRIBUTE_NORMAL;
	}

	// 1. The folder, held: others may read and write in it, but not rename or delete it (no FILE_SHARE_DELETE) while it's held
	std::string const folderPath = PlainWrite_FolderOf(path);
	HANDLE const folder = ::CreateFileA(folderPath.c_str(), FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
		OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);

	if (folder == INVALID_HANDLE_VALUE)
	{
		error = ::GetLastError();
		whyNot = PlainWrite_Error("the folder it goes in can't be opened", error);
		::SetLastError(error);
		return INVALID_HANDLE_VALUE;
	}

	BY_HANDLE_FILE_INFORMATION aboutFolder;

	if (!::GetFileInformationByHandle(folder, &aboutFolder) || (aboutFolder.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
	{
		whyNot = "what it goes in isn't a folder";
	}
	else if (PlainWrite_HandleIsLink(folder))
	{
		whyNot = "the folder it goes in is a link to somewhere else (a junction or a symbolic link)";
	}

	HANDLE file = INVALID_HANDLE_VALUE;
	bool madeHere = false;   // the file was made by this call: if it is then refused, it is taken away again

	// 2. The name, opened as itself only to be looked at (a folder too, so that it can be seen to be one)
	if (whyNot.empty())
	{
		HANDLE const looked = ::CreateFileA(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
			OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);

		if (looked == INVALID_HANDLE_VALUE)
		{
			DWORD const lookError = ::GetLastError();

			if (lookError != ERROR_FILE_NOT_FOUND)
			{
				error = lookError;
				whyNot = PlainWrite_Error("what has that name can't be looked at", lookError);
			}
			else if (disposition == OPEN_EXISTING || disposition == TRUNCATE_EXISTING)
			{
				error = ERROR_FILE_NOT_FOUND;
				whyNot = "it isn't there";
			}
			else
			{
				// Nothing there: a new file, made as itself. CREATE_NEW fails if anything appeared there meanwhile, a link included. (DELETE too,
				// so that a file made in the wrong place, step 3, can be taken away through this handle.)
				file = ::CreateFileA(path.c_str(), access | FILE_READ_ATTRIBUTES | DELETE, share, NULL, CREATE_NEW, flags | FILE_FLAG_OPEN_REPARSE_POINT, NULL);

				if (file == INVALID_HANDLE_VALUE)
				{
					error = ::GetLastError();
					whyNot = PlainWrite_Error("it can't be made", error);
				}
				else
				{
					madeHere = true;
					BY_HANDLE_FILE_INFORMATION what;
					whyNot = PlainWrite_FileWhy(file, &what);

					// 3. the file made lies in the folder held
					if (whyNot.empty())
					{
						PlainWrite_SameFolder(folder, file, &whyNot);   // (its own words when it isn't: where, or why Windows can't say)
					}
				}
			}
		}
		else
		{
			BY_HANDLE_FILE_INFORMATION before;

			if (disposition == CREATE_NEW)
			{
				error = ERROR_FILE_EXISTS;
				whyNot = "something is already there";
			}
			else
			{
				whyNot = PlainWrite_FileWhy(looked, &before);
			}

			if (whyNot.empty())
			{
				// Opened to be written, without emptying it yet (OPEN_EXISTING). OneDrive's own reparse points are followed here, as usual.
				file = ::CreateFileA(path.c_str(), access | FILE_READ_ATTRIBUTES, share, NULL, OPEN_EXISTING, flags, NULL);

				if (file == INVALID_HANDLE_VALUE)
				{
					error = ::GetLastError();
					whyNot = PlainWrite_Error("it can't be opened to be written", error);
				}
				else
				{
					BY_HANDLE_FILE_INFORMATION now;
					whyNot = PlainWrite_FileWhy(file, &now);

					if (whyNot.empty() && (now.dwVolumeSerialNumber != before.dwVolumeSerialNumber || now.nFileIndexHigh != before.nFileIndexHigh
						|| now.nFileIndexLow != before.nFileIndexLow))
					{
						whyNot = "it was swapped for another file while it was being opened";
					}

					// 3. the file opened lies in the folder held
					if (whyNot.empty())
					{
						PlainWrite_SameFolder(folder, file, &whyNot);   // (its own words when it isn't: where, or why Windows can't say)
					}

					// Only now, the very file judged above, is it emptied
					if (whyNot.empty() && (disposition == CREATE_ALWAYS || disposition == TRUNCATE_EXISTING) && !::SetEndOfFile(file))
					{
						error = ::GetLastError();
						whyNot = PlainWrite_Error("it can't be emptied", error);
					}
				}
			}

			::CloseHandle(looked);
		}
	}

	::CloseHandle(folder);

	if (!whyNot.empty())
	{
		if (file != INVALID_HANDLE_VALUE)
		{
			// a file this call made, then refused, is taken away through its own handle (never by its name, which may lead elsewhere now)
			if (madeHere)
			{
				FILE_DISPOSITION_INFO gone = {};
				gone.DeleteFile = TRUE;
				::SetFileInformationByHandle(file, FileDispositionInfo, &gone, sizeof(gone));
			}

			::CloseHandle(file);
		}

		::SetLastError(error);
		return INVALID_HANDLE_VALUE;
	}

	return file;
}

#else
// The POSIX body (proof of concept): the same four guarantees with openat and O_NOFOLLOW
#include "plain_write_posix.h"
#endif

// Is this fopen mode one that writes ("w", "a", or any with "+")?
inline bool PlainWrite_ModeWrites(const char *mode)
{
	return mode && (mode[0] == 'w' || mode[0] == 'a' || strchr(mode, '+') != NULL);
}

// A FILE made on a file descriptor, and a descriptor closed: Windows' C library names these _fdopen and _close, the others fdopen and close.
// A FILE that is made owns its descriptor, and fclose closes both. (Written 2026-12-17 for the AvP port: one name for each, so the code that
// uses them says it once.)
inline FILE *PlainWrite_StreamOn(int descriptor, const char *mode)
{
#ifdef _WIN32
	return _fdopen(descriptor, mode);
#else
	return fdopen(descriptor, mode);
#endif
}

inline void PlainWrite_CloseDescriptor(int descriptor)
{
#ifdef _WIN32
	_close(descriptor);
#else
	close(descriptor);
#endif
}

// fopen for a writing mode, through PlainWrite_Open: "w" empties (or makes) the file, "a" adds to its end (or makes it), "r+" opens one
// that is there; "b" for bytes as they are, else text, as fopen. Others may read and write the file while it's open, as with fopen.
// NULL, with why set, when it's refused or can't be opened. A mode that only reads is refused: that's fopen's job.
inline FILE *PlainWrite_FOpen(const std::string &path, const char *mode, std::string *why = NULL)
{
	std::string ignored;
	std::string &whyNot = why ? *why : ignored;

	if (!PlainWrite_ModeWrites(mode))
	{
		whyNot = "PlainWrite_FOpen only opens files to write them";
		return NULL;
	}

	// C11's "x" (with "w" only): a new file, never one that is there, which "w" alone would empty (Frost's nit on #294)
	bool const onlyNew = strchr(mode, 'x') != NULL;

	if (onlyNew && mode[0] != 'w')
	{
		whyNot = "\"x\" goes only with \"w\"";
		return NULL;
	}

	bool const both = strchr(mode, '+') != NULL;
	DWORD const access = both ? (GENERIC_READ | GENERIC_WRITE) : GENERIC_WRITE;
	DWORD const disposition = onlyNew ? CREATE_NEW : mode[0] == 'w' ? CREATE_ALWAYS : mode[0] == 'a' ? OPEN_ALWAYS : OPEN_EXISTING;
	std::string cMode;   // the mode as the C library takes it, without the "x", which this has done already

	for (const char *c = mode; *c && cMode.size() < 8; c++)
	{
		if (*c != 'x')
		{
			cMode += *c;
		}
	}
#ifdef _WIN32
	int ioFlags = (both ? _O_RDWR : _O_WRONLY) | (strchr(mode, 'b') ? _O_BINARY : _O_TEXT);

	if (mode[0] == 'a')
	{
		ioFlags |= _O_APPEND;
	}
#endif

	HANDLE const file = PlainWrite_Open(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, disposition, FILE_ATTRIBUTE_NORMAL, &whyNot);

	if (file == INVALID_HANDLE_VALUE)
	{
		return NULL;
	}

	// The C library takes the handle over: closing the FILE closes it
#ifdef _WIN32
	int const descriptor = _open_osfhandle((intptr_t)file, ioFlags);
#else
	int const descriptor = Posix_DescriptorOfHandle(file);   // the descriptor leaves the HANDLE
#endif

	if (descriptor == -1)
	{
		::CloseHandle(file);
		whyNot = "the C library can't take the file";
		return NULL;
	}

	FILE *const stream = PlainWrite_StreamOn(descriptor, cMode.c_str());

	if (!stream)
	{
		PlainWrite_CloseDescriptor(descriptor);   // no FILE took it, so it is still ours to close
		whyNot = "the C library can't take the file";
		return NULL;
	}

	return stream;   // the caller's to fclose, which closes the file under it too
}


// A whole file written at once, through PlainWrite_Open (made, or emptied first): a picture D3DX made in memory, say. False, with why set,
// when it's refused, or not all of it could be written.
inline bool PlainWrite_WriteWholeFile(const std::string &path, const void *bytes, size_t size, std::string *why)
{
	std::string ignored;
	std::string &whyNot = why ? *why : ignored;
	HANDLE const file = PlainWrite_Open(path, GENERIC_WRITE, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, &whyNot);

	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	const unsigned char *at = (const unsigned char *)bytes;
	size_t left = size;
	bool written = true;

	while (written && left > 0)
	{
		DWORD const part = left > 0x10000000 ? 0x10000000 : (DWORD)left;   // (WriteFile takes at most a DWORD at a time)
		DWORD put = 0;
		written = ::WriteFile(file, at, part, &put, NULL) && put == part;
		at += part;
		left -= part;
	}

	if (!written)
	{
		whyNot = PlainWrite_Error("it couldn't be written whole", ::GetLastError());
	}

	if (!::CloseHandle(file) && written)
	{
		written = false;
		whyNot = "it couldn't be closed";
	}

	return written;
}

// A copy of the file from, made at to through PlainWrite_Open (onlyNew: only if nothing is there; else what is there is emptied first, if
// it is a plain file with one name). A plain CopyFile follows a link at to, and writes what it points at. The file copied is read as it is
// (it is the game's own, the level being saved; card 6's read side judges reads). False, with why set, when either can't be opened, or the
// copy isn't whole.
inline bool PlainWrite_CopyFile(const std::string &from, const std::string &to, bool onlyNew, std::string *why)
{
	std::string ignored;
	std::string &whyNot = why ? *why : ignored;
	whyNot.clear();
	HANDLE const source = ::CreateFileA(from.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);

	if (source == INVALID_HANDLE_VALUE)
	{
		whyNot = PlainWrite_Error("the file to copy can't be opened", ::GetLastError());
		return false;
	}

	HANDLE const copy = PlainWrite_Open(to, GENERIC_WRITE, 0, onlyNew ? CREATE_NEW : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, &whyNot);

	if (copy == INVALID_HANDLE_VALUE)
	{
		::CloseHandle(source);
		return false;
	}

	std::string buffer(64 * 1024, '\0');
	bool copied = true;

	for (;;)
	{
		DWORD got = 0;

		if (!::ReadFile(source, &buffer[0], (DWORD)buffer.size(), &got, NULL))
		{
			copied = false;
			whyNot = PlainWrite_Error("the file to copy couldn't be read", ::GetLastError());
			break;
		}

		if (got == 0)
		{
			break;   // its end
		}

		DWORD put = 0;

		if (!::WriteFile(copy, buffer.data(), got, &put, NULL) || put != got)
		{
			copied = false;
			whyNot = PlainWrite_Error("the copy couldn't be written whole", ::GetLastError());
			break;
		}
	}

	::CloseHandle(source);

	if (!::CloseHandle(copy) && copied)
	{
		copied = false;
		whyNot = "the copy couldn't be closed";
	}

	return copied;
}

#endif
