// The player's yeses to servers.cfg lines, kept between runs: their file, read and written as servers_yes_store.h says. Written 2026-11-09
// for the AvP port, as the kept identity's store (#21). Modified 2026-12-03 for the AvP port, version 118: no identity is kept, so its
// sealing (DPAPI) went, the files took the yeses' name (they were net_identity_store), and the file's reading and writing, made for
// it, are the yeses' alone: %LOCALAPPDATA% rather than Documents, the
// file's owner checked and set, its data flushed to the disk before it's put in place, and a link at its place refused as a link.

#include "os_header.h"
#include <aclapi.h>
#include <shlobj.h>

#include <string.h>
#include <string>

#include "servers_yes_store.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

// Whether this is the game's second copy on this PC (-dev -secondcopy), and whether it's a Hudson run (-dev -hudson), both from
// utilities.cpp. Named here alone, rather than through utilities.h, so that servers_yes_store_test can build this file with stand-ins.
// Modified 2026-11-09 for the AvP port: the first had no definition in the game at all (only the test had one), so the
// game couldn't link; utilities.cpp defines both now, and the test checks it does.
bool SaveFolder_IsTheSecondCopy();
bool SaveFolder_IsAHudsonRun();   // whether this is a Hudson run, which keeps no yes (utilities.cpp)

// Reading and writing a kept file safely: only this Windows user's own plain file, read whole through one handle, and written whole beside it before it takes the old one's place.
namespace
{
	// The folder in %LOCALAPPDATA% the yeses' file is kept in (its names are below, with the yeses)
	const wchar_t *const kFolderName = L"AVPx";

	// Fixed words for why ReadWholeFile refused a file. The yeses' reader puts words of its own in their place (ReadKeptHashes), so these
	// are only ever compared, never shown.
	const char *const kNotThisUsers = "the file isn't owned by this Windows user, so it may not be theirs";
	const char *const kIsALink = "the file is a link, and the game only ever writes a plain file";   // a link or junction, never a file the game wrote

	// This Windows user's SID, from the game's own token, copied into sid, which has room for room bytes
	bool ThisUser(BYTE *sid, DWORD room)
	{
		HANDLE token = NULL;

		if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
		{
			return false;
		}

		// A TOKEN_USER and the SID it points to, kept in DWORDs so the TOKEN_USER is lined up as Windows needs
		DWORD answer[(sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE) / sizeof(DWORD) + 1];
		DWORD got = 0;
		bool const asked = GetTokenInformation(token, TokenUser, answer, sizeof(answer), &got) != FALSE;
		CloseHandle(token);

		if (!asked)
		{
			return false;
		}

		PSID const user = reinterpret_cast<TOKEN_USER *>(answer)->User.Sid;
		return user && IsValidSid(user) && CopySid(room, sid, user) != FALSE;
	}

	// Whether the open file's owner is this Windows user. It's asked of the handle the file is read through, so the file can't be swapped
	// for another between this check and the reading.
	bool OwnedByThisUser(HANDLE file)
	{
		BYTE user[SECURITY_MAX_SID_SIZE];

		if (!ThisUser(user, sizeof(user)))
		{
			return false;
		}

		PSID owner = NULL;
		PSECURITY_DESCRIPTOR descriptor = NULL;

		if (GetSecurityInfo(file, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, NULL, NULL, NULL, &descriptor) != ERROR_SUCCESS)
		{
			return false;
		}

		bool const same = owner && IsValidSid(owner) && EqualSid(owner, user);
		LocalFree(descriptor);
		return same;
	}

	// Reads a file into bytes, which has room for room of them, and no more than that. A file bigger than room is read only as far as room,
	// which is one byte more than any good file, so the text's reader (servers_trust.h) refuses it as too big. False if it isn't
	// there (gone set), is refused (refused set to the words why: a link, or not this user's), or couldn't be read.
	bool ReadWholeFile(const wchar_t *path, uint8_t *bytes, size_t room, size_t *size, bool *gone, const char **refused)
	{
		*size = 0;
		*gone = false;
		*refused = NULL;

		// Others may read it while it's read here, but nobody may write it. A link is opened as itself, never followed to what it points at
		// (FILE_FLAG_OPEN_REPARSE_POINT), so that it can be seen to be one, just below.
		HANDLE const file = CreateFileW(path, GENERIC_READ | READ_CONTROL, FILE_SHARE_READ, NULL, OPEN_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);

		if (file == INVALID_HANDLE_VALUE)
		{
			// Gone only when Windows says there's no such file or folder: a file that's there but can't be opened (in use, a folder, or not
			// allowed) is never taken for the first run, which would replace it
			DWORD const error = GetLastError();
			*gone = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
			return false;
		}

		// The game only ever writes a plain file here. A link of any kind (a symbolic link, or another "reparse point") was put there by
		// something else, so it's refused as a link, whatever it points at (a review of 8b0dcf55, Tao 3).
		BY_HANDLE_FILE_INFORMATION about;

		if (!GetFileInformationByHandle(file, &about))
		{
			CloseHandle(file);
			return false;
		}

		if ((about.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
		{
			CloseHandle(file);
			*refused = kIsALink;
			return false;
		}

		if (!OwnedByThisUser(file))
		{
			CloseHandle(file);
			*refused = kNotThisUsers;
			return false;
		}

		size_t got = 0;
		bool failed = false;

		while (got < room)
		{
			DWORD read = 0;

			if (!ReadFile(file, bytes + got, static_cast<DWORD>(room - got), &read, NULL))
			{
				failed = true;
				break;
			}

			if (read == 0)
			{
				break;
			}

			got += read;
		}

		CloseHandle(file);

		if (failed)
		{
			return false;
		}

		*size = got;
		return true;
	}

	// Writes bytes to path, a new file, owned by this Windows user and readable and writable by this user alone, and makes sure they're on
	// the disk itself before saying yes
	bool WriteWholeFile(const wchar_t *path, const uint8_t *bytes, size_t size)
	{
		BYTE user[SECURITY_MAX_SID_SIZE];

		if (!ThisUser(user, sizeof(user)))
		{
			return false;
		}

		// Who may do what with the file: one entry, this user, everything. Protected, so nothing from the folder above is added to it.
		DWORD acl[(sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + SECURITY_MAX_SID_SIZE) / sizeof(DWORD) + 1];
		ACL *const list = reinterpret_cast<ACL *>(acl);
		SECURITY_DESCRIPTOR descriptor;

		if (!InitializeAcl(list, sizeof(acl), ACL_REVISION) ||
			!AddAccessAllowedAce(list, ACL_REVISION, FILE_ALL_ACCESS, user) ||
			!InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION) ||
			!SetSecurityDescriptorOwner(&descriptor, user, FALSE) ||
			!SetSecurityDescriptorDacl(&descriptor, TRUE, list, FALSE) ||
			!SetSecurityDescriptorControl(&descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED))
		{
			return false;
		}

		SECURITY_ATTRIBUTES attributes;
		attributes.nLength = sizeof(attributes);
		attributes.lpSecurityDescriptor = &descriptor;
		attributes.bInheritHandle = FALSE;

		// A new file only, since Windows gives a file its owner and its list only as it's made: one left over from before goes first
		DeleteFileW(path);
		HANDLE const file = CreateFileW(path, GENERIC_WRITE, 0, &attributes, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);

		if (file == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		DWORD written = 0;
		bool ok = WriteFile(file, bytes, static_cast<DWORD>(size), &written, NULL) != FALSE && written == size;

		// On the disk itself, not only in Windows' cache, before the file is put in place: so a power cut can't leave the kept file the right
		// size and full of zeros (finding 1 of the store's first review)
		ok = ok && FlushFileBuffers(file) != FALSE;
		ok = (CloseHandle(file) != FALSE) && ok;
		return ok;
	}

	// Keeps bytes at path: written whole under a name of its own beside it (WriteWholeFile), then put in place of whatever was at path in a
	// single step, so a crash or a full disk never leaves half a file. False, with path as it was and nothing left beside it, if any of
	// that was refused. (Added 2026-11-10 for the AvP port, #175's last part.)
	bool KeepWholeFile(const wchar_t *path, const uint8_t *bytes, size_t size)
	{
		std::wstring const fresh = std::wstring(path) + L".new";
		bool const kept = WriteWholeFile(fresh.c_str(), bytes, size) &&
			MoveFileExW(fresh.c_str(), path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;

		if (!kept)
		{
			DeleteFileW(fresh.c_str());
		}

		return kept;
	}

	// A file of this PC's own: %LOCALAPPDATA%\AVPx\ and its name. With makeFolder, the AVPx folder is made if it isn't there yet. An empty
	// path when Windows can't say where LocalAppData is. (Modified 2026-11-10 for the AvP port, #175's last part: the kept
	// yeses' file is found the same way, so this takes the file's name.)
	std::wstring KeptPath(const wchar_t *name, bool makeFolder)
	{
		PWSTR local = NULL;

		if (SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, NULL, &local) != S_OK || !local)
		{
			CoTaskMemFree(local);
			return std::wstring();
		}

		std::wstring const folder = std::wstring(local) + L"\\" + kFolderName;
		CoTaskMemFree(local);

		if (makeFolder && !CreateDirectoryW(folder.c_str(), NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
		{
			return std::wstring();
		}

		return folder + L"\\" + name;
	}

	// The kept yeses' file names, and the words for a file there that the game didn't write (#175's last part)
	const wchar_t *const kTrustFileName = L"servers-trusted.cfg";
	const wchar_t *const kTrustSecondCopyFileName = L"servers-trusted-second-copy.cfg";   // the second copy's, so two copies on one PC never write the same file
	const char *const kTrustNotThisUsers = "servers-trusted.cfg isn't owned by this Windows user, so it may not be theirs";   // the words for a yeses' file another user owns
	const char *const kTrustIsALink = "servers-trusted.cfg is a link, and the game only ever writes a plain file";   // for one that's a link
	const char *const kTrustCantRead = "servers-trusted.cfg couldn't be read";   // and for one that couldn't be read

}

// ---- The player's yeses to servers.cfg lines (#175's last part). Added 2026-11-10 for the AvP port: see servers_yes_store.h. Read
// and written as above, with the yeses' own rules (servers_trust.h) for what's inside.

// The kept yeses' file name (servers_yes_store.h): the player's own, or the second copy's.
const wchar_t *ServersYesStore_FileName(bool secondCopy)
{
	return secondCopy ? kTrustSecondCopyFileName : kTrustFileName;
}

// The words for a kept file of hashes that the game didn't write, or couldn't read: the yeses' file's
struct KeptHashesWords
{
	const char *notThisUsers;
	const char *isALink;
	const char *cantRead;
};

// The yeses' kept file of hashes, read whole into keptText: through one handle, a plain file owned by this Windows user. Read, with size
// set, or why not. (The pick's loader shared it from 2026-11-10 until the pick's file went, 2026-11-11.) Modified 2026-12-03 for the
// AvP port: the pick's words dropped.
// One byte more than the most a good file can be, so a bigger one is read only that far and refused as too big. Off the stack for its
// size; only the main thread reads it.
static uint8_t keptText[kServersTrustMostBytes + 1];

// Reads the yeses' kept file whole into keptText (above): Read, with size set; NoFile if there's none; or why not, in words's sentences.
static NetTrustStoreResult ReadKeptHashes(const wchar_t *path, const KeptHashesWords &words, size_t *size, const char **said)
{
	*size = 0;

	if (!path || !path[0])
	{
		*said = words.cantRead;
		return kNetTrustStoreCantRead;
	}

	bool gone = false;
	const char *refused = NULL;

	if (!ReadWholeFile(path, keptText, sizeof(keptText), size, &gone, &refused))
	{
		if (gone)
		{
			return kNetTrustStoreNoFile;
		}

		if (refused)
		{
			*said = refused == kIsALink ? words.isALink : words.notThisUsers;
			return kNetTrustStoreRefused;
		}

		*said = words.cantRead;
		return kNetTrustStoreCantRead;
	}

	return kNetTrustStoreRead;
}

// What servers_trust.cpp's reader made of a kept file's text, as this file says it: read, or refused with its words
static NetTrustStoreResult TextRead(ServersTrustRefusal read, const char **said)
{
	if (read != kServersTrustRead)
	{
		*said = ServersTrust_Words(read);
		return kNetTrustStoreRefused;
	}

	return kNetTrustStoreRead;
}

// Reads the yeses kept at path (servers_yes_store.h): the whole file by the rules above, then servers_trust.cpp's reader for what's in it.
NetTrustStoreResult ServersYesStore_LoadFrom(const wchar_t *path, ServersTrustYeses *out, const char **why)
{
	const char *unused = NULL;
	const char **const said = why ? why : &unused;
	*said = NULL;

	if (!out)
	{
		return kNetTrustStoreCantRead;
	}

	out->count = 0;
	KeptHashesWords const words = { kTrustNotThisUsers, kTrustIsALink, kTrustCantRead };
	size_t size = 0;
	NetTrustStoreResult const kept = ReadKeptHashes(path, words, &size, said);

	if (kept != kNetTrustStoreRead)
	{
		return kept;
	}

	return TextRead(ServersTrust_Read(reinterpret_cast<const char *>(keptText), size, out, NULL), said);
}

// Keeps yeses at path (servers_yes_store.h): written as text by servers_trust.cpp, then kept whole, as above.
bool ServersYesStore_KeepTo(const wchar_t *path, const ServersTrustYeses &yeses)
{
	if (!path || !path[0])
	{
		return false;
	}

	// The file's whole text, as servers_trust.h has it. Off the stack for its size; only the main thread keeps.
	static char text[kServersTrustMostBytes];
	size_t const size = ServersTrust_Write(yeses, text, sizeof(text));

	if (size == 0)
	{
		return false;
	}

	// Written whole under a name of its own, made sure of on the disk, then put in place of the old one in a single step
	return KeepWholeFile(path, reinterpret_cast<const uint8_t *>(text), size);
}

// This PC's own yeses (servers_yes_store.h); a Hudson run has none, as NoFile.
NetTrustStoreResult ServersYesStore_Load(ServersTrustYeses *out, const char **why)
{
	if (SaveFolder_IsAHudsonRun())
	{
		if (out)
		{
			out->count = 0;
		}

		return kNetTrustStoreNoFile;
	}

	return ServersYesStore_LoadFrom(KeptPath(ServersYesStore_FileName(SaveFolder_IsTheSecondCopy()), false).c_str(), out, why);
}

// Keeps this PC's own yeses (servers_yes_store.h); a Hudson run keeps nothing, and gives back false.
bool ServersYesStore_Keep(const ServersTrustYeses &yeses)
{
	return !SaveFolder_IsAHudsonRun() && ServersYesStore_KeepTo(KeptPath(ServersYesStore_FileName(SaveFolder_IsTheSecondCopy()), true).c_str(), yeses);
}
