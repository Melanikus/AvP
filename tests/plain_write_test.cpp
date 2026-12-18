// The plain write test. Written 2026-11-23 by Melanikus (Drake) for the AvP port (card 6, Tao 1 and 3).
//
// WHAT IT TESTS
//
// avpx/engine/files/plain_write.h opens a file to write it without ever writing through a link: a symbolic link, a junction for its folder, or a
// second name (a hard link) of another file. Before it, the game wrote its settings, profiles, saves and logs with a plain CreateFile or
// fopen, which follows whatever is at the name, so a link put there by anyone made the game empty and write some other file.
//
// It tries PlainWrite_Open in each of its ways (made, emptied, kept, only new, only there), PlainWrite_FOpen in fopen's writing modes,
// and FileStream's write, which the multiplayer settings are saved with. Each on a plain file, on a folder where the file should be, in
// a folder that isn't there, and on a device's name (NUL), which a plain CreateFile opens as the device: writes vanish there, and the
// game thinks it saved. Then, by reading the source, that every way the game writes a file goes through it.
//
// It tries PlainRead_Open too (added 2026-12-18 for the AvP port, the second review of AvP #477), the same rules for a read inside one folder,
// which the game's shaders are read with: a file in the folder is read; a name that is not one file's name in the folder itself (empty, ".", "..",
// or with a /, a \ or a : in it: as on Linux, the same words), a device's name (CON, NUL, COM1 and the like: refused before anything is opened, with or without an
// ending or spaces before it), a name ending in a dot or a space (Windows would read "one.fxh." as "one.fxh"), a control character or a byte above 127 in it, and
// a folder's name are refused, and every read leaves the process's handle count as it was (GetProcessHandleCount, before and after each); PlainWrite_InsideFolder, which judges what
// was opened, is tried by itself on files opened the plain way (a file outside, one in a folder beside it whose name starts the same, one below); and,
// where links are made, a second name of a file outside, and a symbolic link that leads out of the folder, are refused, while a link that stays inside
// it is read, and the same is asked of a junction through PlainWrite_InsideFolder.
//
// The links themselves (a hard link, a symbolic link to a file and to nothing, a junction for the folder) are only made on GitHub's
// machines, where GITHUB_ACTIONS is set, because making links is what antivirus programs watch for. Anywhere else the test says they
// were skipped.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles it with tests/plain_write_test.args, together with the game's real FileStream.cpp. Run it from the top of
// the repository: it makes its files in a folder of its own there, and reads the source from there. Non-zero if any check failed.
#include "plain_write.h"
#include "FileStream.h"
#include "FastFile.h"

#include <windows.h>
#include <winioctl.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <initializer_list>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// FileStream can also read from the game's archives. This test uses plain files, so these two are stand-ins that are never asked for anything.
FastFileHandle* FF_Find(const std::string &)
{
	return 0;
}

const std::string & FF_GetFastFileName(int32_t)
{
	static const std::string noName;
	return noName;
}

// FileStream says in the game's log why a file too big to read isn't read (avpx/engine/files/input_file_size.h). Every file this test opens is small,
// so it never says anything there; this stand-in for the game's log writes nowhere.
void LogString(const std::string &)
{
}

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static std::string ReadWholeFile(const std::string &name)
{
	std::ifstream file(name.c_str(), std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

static void WriteWholeFile(const std::string &name, const std::string &bytes)
{
	std::ofstream file(name.c_str(), std::ios::binary | std::ios::trunc);
	file << bytes;
}

// The whole path of a name in the folder the test runs in, as a link's target must be given (see TestLinks)
static std::string WholePath(const std::string &name)
{
	char whole[MAX_PATH];
	DWORD const length = ::GetFullPathNameA(name.c_str(), MAX_PATH, whole, NULL);
	return length > 0 && length < MAX_PATH ? std::string(whole) : name;
}

static bool IsThere(const std::string &name)
{
	return ::GetFileAttributesA(name.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static bool IsAFolder(const std::string &name)
{
	DWORD const what = ::GetFileAttributesA(name.c_str());
	return what != INVALID_FILE_ATTRIBUTES && (what & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

// Writes bytes through an open handle and closes it; true if all of them went
static bool WriteAndClose(HANDLE file, const std::string &bytes)
{
	DWORD written = 0;
	bool const ok = ::WriteFile(file, bytes.data(), (DWORD)bytes.size(), &written, NULL) && written == bytes.size();
	::CloseHandle(file);
	return ok;
}

// This run's own folder, inside the folder the test runs in, named by nothing but this program's number
static std::string TestFolder()
{
	return "plain_write_test_" + std::to_string(::GetCurrentProcessId());
}

// A source file, with its line ends written \n whatever the checkout made them
static std::string ReadSource(const std::string &name)
{
	std::string out;

	for (char c : ReadWholeFile(name))
	{
		if (c != '\r')
		{
			out += c;
		}
	}

	return out;
}

// The text of a function, from the line that starts it to the first line that is only "}"
static std::string FunctionText(const std::string &source, const std::string &start)
{
	size_t const from = source.find(start);

	if (from == std::string::npos)
	{
		return std::string();
	}

	size_t const to = source.find("\n}\n", from);
	return source.substr(from, to == std::string::npos ? std::string::npos : to + 3 - from);
}

// ---- PlainWrite_Open on plain files --------------------------------------------------------------------------------------------------

static void TestOpenWays(const std::string &base)
{
	puts("PlainWrite_Open, each way, on plain files");

	std::string const name = base + "\\file.txt";
	std::string why;

	HANDLE file = PlainWrite_Open(name, GENERIC_WRITE, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file != INVALID_HANDLE_VALUE && WriteAndClose(file, "new") && ReadWholeFile(name) == "new", "CREATE_ALWAYS makes a file that isn't there");

	WriteWholeFile(name, "old old old");
	file = PlainWrite_Open(name, GENERIC_WRITE, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file != INVALID_HANDLE_VALUE && WriteAndClose(file, "x") && ReadWholeFile(name) == "x", "CREATE_ALWAYS empties a plain file that is there");

	WriteWholeFile(name, "kept");
	file = PlainWrite_Open(name, GENERIC_WRITE, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file != INVALID_HANDLE_VALUE && WriteAndClose(file, "") && ReadWholeFile(name) == "kept", "OPEN_ALWAYS keeps a plain file as it is");

	file = PlainWrite_Open(name, GENERIC_WRITE, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file == INVALID_HANDLE_VALUE && ReadWholeFile(name) == "kept" && !why.empty(), "CREATE_NEW refuses a name that's taken, and says why");

	file = PlainWrite_Open(name, GENERIC_WRITE, 0, TRUNCATE_EXISTING, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file != INVALID_HANDLE_VALUE && WriteAndClose(file, "") && ReadWholeFile(name).empty(), "TRUNCATE_EXISTING empties a plain file that is there");

	std::string const missing = base + "\\missing.txt";
	file = PlainWrite_Open(missing, GENERIC_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file == INVALID_HANDLE_VALUE && !IsThere(missing), "OPEN_EXISTING refuses a name with nothing there, and makes nothing");

	file = PlainWrite_Open(missing, GENERIC_WRITE, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file != INVALID_HANDLE_VALUE && WriteAndClose(file, "made") && ReadWholeFile(missing) == "made", "CREATE_NEW makes a file that isn't there");

	::DeleteFileA(name.c_str());
	::DeleteFileA(missing.c_str());
}

static void TestOpenRefusals(const std::string &base)
{
	puts("PlainWrite_Open refuses what isn't a plain file");

	std::string why;
	std::string const folder = base + "\\a folder";
	::CreateDirectoryA(folder.c_str(), NULL);

	HANDLE file = PlainWrite_Open(folder, GENERIC_WRITE, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file == INVALID_HANDLE_VALUE && IsAFolder(folder) && !why.empty(), "a folder where the file should be is refused, and left a folder");

	std::string const inNothing = base + "\\no such folder\\file.txt";
	file = PlainWrite_Open(inNothing, GENERIC_WRITE, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file == INVALID_HANDLE_VALUE && !IsThere(base + "\\no such folder"), "a file in a folder that isn't there is refused, and no folder is made");

	// A plain CreateFile opens a path ending in \NUL as the device: what's written vanishes, and the writer thinks it saved
	file = PlainWrite_Open(base + "\\NUL", GENERIC_WRITE, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, &why);
	Check(file == INVALID_HANDLE_VALUE, "a device's name (NUL) is refused: it isn't a file on a disk");

	if (file != INVALID_HANDLE_VALUE)
	{
		::CloseHandle(file);
	}

	::RemoveDirectoryA(folder.c_str());
}

// ---- PlainWrite_FOpen --------------------------------------------------------------------------------------------------------------

static void TestFOpen(const std::string &base)
{
	puts("PlainWrite_FOpen, fopen's writing modes");

	std::string const name = base + "\\stream.txt";
	std::string why;

	FILE *file = PlainWrite_FOpen(name, "w", &why);
	Check(file && fputs("line\n", file) >= 0 && fclose(file) == 0 && ReadWholeFile(name) == "line\r\n", "\"w\" makes a text file, as fopen does (\\n written as \\r\\n)");

	file = PlainWrite_FOpen(name, "wb", &why);
	Check(file && fwrite("ab\n", 1, 3, file) == 3 && fclose(file) == 0 && ReadWholeFile(name) == "ab\n", "\"wb\" empties it and writes the bytes as they are");

	file = PlainWrite_FOpen(name, "ab", &why);
	Check(file && fwrite("cd", 1, 2, file) == 2 && fclose(file) == 0 && ReadWholeFile(name) == "ab\ncd", "\"ab\" adds to its end");

	file = PlainWrite_FOpen(name, "r+b", &why);
	Check(file && fwrite("X", 1, 1, file) == 1 && fclose(file) == 0 && ReadWholeFile(name) == "Xb\ncd", "\"r+b\" opens it as it is, to write over its start");

	file = PlainWrite_FOpen(base + "\\missing.txt", "r+", &why);
	Check(!file && !IsThere(base + "\\missing.txt"), "\"r+\" refuses a file that isn't there");

	file = PlainWrite_FOpen(name, "rb", &why);
	Check(!file && !why.empty(), "a mode that only reads is refused: that's fopen's job");

	if (file)
	{
		fclose(file);
	}

	file = PlainWrite_FOpen(base + "\\NUL", "w", &why);
	Check(!file, "\"w\" on a device's name (NUL) is refused");

	if (file)
	{
		fclose(file);
	}

	::DeleteFileA(name.c_str());
}

// ---- The file opened is the one in the folder held (Frost's review of #294, MUST 1) ----------------------------------------------------

// A folder opened as PlainWrite_Open holds it, and a file opened only to be looked at
static HANDLE OpenFolder(const std::string &folder)
{
	return ::CreateFileA(folder.c_str(), FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
		FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
}

static HANDLE OpenToLook(const std::string &file)
{
	return ::CreateFileA(file.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
}

static void TestSameFolder(const std::string &base)
{
	puts("PlainWrite_SameFolder: the file opened lies in the folder held");

	// A folder above the one held could be swapped for a junction between the folder's open and the file's (FILE_FLAG_OPEN_REPARSE_POINT
	// stops only a path's last part being followed): then the file opened lies somewhere else. That swap can't be timed in a test, so the
	// check itself is tried on two real folders: the file in A, A held, is in it; the file in B, A held, isn't (a "bc" beside "b" too).
	std::string const a = base + "\\b", b = base + "\\bc";
	::CreateDirectoryA(a.c_str(), NULL);
	::CreateDirectoryA(b.c_str(), NULL);
	WriteWholeFile(a + "\\x.cfg", "in b");
	WriteWholeFile(b + "\\x.cfg", "in bc");

	HANDLE const heldA = OpenFolder(a);
	HANDLE const inA = OpenToLook(a + "\\x.cfg");
	HANDLE const inB = OpenToLook(b + "\\x.cfg");
	bool const opened = heldA != INVALID_HANDLE_VALUE && inA != INVALID_HANDLE_VALUE && inB != INVALID_HANDLE_VALUE;
	Check(opened, "(the two folders and their files are made and opened)");
	Check(opened && PlainWrite_SameFolder(heldA, inA), "a file in the folder held is in it");
	Check(opened && !PlainWrite_SameFolder(heldA, inB), "a file in another folder isn't, though its name is the same and its folder's name starts the same (b, bc)");

	// any capitals: the folder's name written in other capitals is the same folder (the final paths are compared as NTFS does, CompareStringOrdinal)
	HANDLE const heldUpper = OpenFolder(base + "\\B");
	Check(heldUpper != INVALID_HANDLE_VALUE && PlainWrite_SameFolder(heldUpper, inA), "the same folder named in other capitals is the same folder");

	// the fallback (Frost's SHOULD 1 on c8af6ba2): where Windows can't give the names as they are on the disk, both are asked as they were
	// opened. That form must tell the two apart as well: the file in b's folder is b's, the file in bc's isn't
	std::wstring heldOpened, inAOpened, inBOpened;
	DWORD const howOpened = FILE_NAME_OPENED | VOLUME_NAME_DOS;
	bool const asOpened = heldA != INVALID_HANDLE_VALUE && PlainWrite_FinalPath(heldA, &heldOpened, howOpened) && PlainWrite_FinalPath(inA, &inAOpened, howOpened)
		&& PlainWrite_FinalPath(inB, &inBOpened, howOpened);
	std::wstring const parentA = inAOpened.substr(0, inAOpened.find_last_of(L'\\'));
	std::wstring const parentB = inBOpened.substr(0, inBOpened.find_last_of(L'\\'));
	Check(asOpened && ::CompareStringOrdinal(parentA.c_str(), (int)parentA.size(), heldOpened.c_str(), (int)heldOpened.size(), TRUE) == CSTR_EQUAL
		&& ::CompareStringOrdinal(parentB.c_str(), (int)parentB.size(), heldOpened.c_str(), (int)heldOpened.size(), TRUE) != CSTR_EQUAL,
		"asked as they were opened (the fallback), the folders still tell the file in b from the file in bc");

	for (HANDLE h : { heldA, inA, inB, heldUpper })
	{
		if (h != INVALID_HANDLE_VALUE)
		{
			::CloseHandle(h);
		}
	}

	::DeleteFileA((a + "\\x.cfg").c_str());
	::DeleteFileA((b + "\\x.cfg").c_str());
	::RemoveDirectoryA(a.c_str());
	::RemoveDirectoryA(b.c_str());
}

// ---- PlainRead_Open: a read only inside its folder (added 2026-12-18 for the AvP port, the second review of AvP #477) --------------------

// What a read through PlainRead_Open(folder, name) gives: the file's first bytes, or "(refused: <why>)", or "(not there)" when it gives back
// no file and no words
static std::string PlainReadWhole(const std::string &folder, const std::string &name)
{
	std::string why;
	HANDLE const file = PlainRead_Open(folder, name, &why);

	if (file == INVALID_HANDLE_VALUE)
	{
		return why.empty() ? "(not there)" : "(refused: " + why + ")";
	}

	char bytes[256];
	DWORD got = 0;
	bool const read = ::ReadFile(file, bytes, sizeof(bytes), &got, NULL) != 0;
	::CloseHandle(file);
	return read ? std::string(bytes, got) : "(not read)";
}

// A name as a line of the test can show it: every byte that isn't a plain letter, digit, space or mark as ?
static std::string Shown(const std::string &name)
{
	std::string shown = name;

	for (char &c : shown)
	{
		if ((unsigned char)c < 32 || (unsigned char)c >= 127)
		{
			c = '?';
		}
	}

	return shown;
}

// The same, and a check that it left no handle open (GetProcessHandleCount of this process: the same after as before), whatever it gave, a file given and closed or a refusal
static std::string PlainRead(const std::string &folder, const std::string &name)
{
	DWORD before = 0, after = 0;
	bool const countedBefore = ::GetProcessHandleCount(::GetCurrentProcess(), &before) != 0;
	std::string const answer = PlainReadWhole(folder, name);
	bool const countedAfter = ::GetProcessHandleCount(::GetCurrentProcess(), &after) != 0;
	Check(countedBefore && countedAfter && before == after, ("no handle is left open by reading '" + Shown(name) + "' (" + std::to_string((unsigned long long)before) + " open before, " + std::to_string((unsigned long long)after) + " after)").c_str());
	return answer;
}

static bool Refused(const std::string &read)
{
	return read.compare(0, 9, "(refused:") == 0;
}

// PlainWrite_InsideFolder by itself: the folder held as PlainRead_Open holds it, and the file opened the plain way, by any path, so that Windows follows ".." or a
// junction as it would for a name that PlainRead_Open no longer lets through. "inside", or "(outside: <why>)", or "(not opened)"
static std::string InsideBy(const std::string &folder, const std::string &path)
{
	HANDLE const held = ::CreateFileA(folder.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
	HANDLE const file = ::CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	std::string answer = "(not opened)";

	if (held != INVALID_HANDLE_VALUE && file != INVALID_HANDLE_VALUE)
	{
		std::string why;
		answer = PlainWrite_InsideFolder(held, file, &why) ? std::string("inside") : "(outside: " + why + ")";
	}

	if (held != INVALID_HANDLE_VALUE)
	{
		::CloseHandle(held);
	}

	if (file != INVALID_HANDLE_VALUE)
	{
		::CloseHandle(file);
	}

	return answer;
}

static void TestPlainRead(const std::string &base)
{
	puts("PlainRead_Open: a file is read only when it is a plain file inside its folder");

	// a folder (the game's shaders, say), a folder below it, a folder beside it whose name starts the same, and a file outside
	std::string const folder = base + "\\shaders", below = folder + "\\sub", beside = base + "\\shaders2", outside = base + "\\outside.fxh";
	::CreateDirectoryA(folder.c_str(), NULL);
	::CreateDirectoryA(below.c_str(), NULL);
	::CreateDirectoryA(beside.c_str(), NULL);
	WriteWholeFile(folder + "\\one.fxh", "in the folder");
	WriteWholeFile(below + "\\two.fxh", "one below");
	WriteWholeFile(beside + "\\three.fxh", "beside it");
	WriteWholeFile(outside, "outside");

	Check(PlainRead(folder, "one.fxh") == "in the folder", "a file in the folder is read");
	Check(InsideBy(folder, below + "\\two.fxh") == "inside", "PlainWrite_InsideFolder: a file in a folder below the folder is inside it");
	Check(PlainRead(base + "\\SHADERS", "ONE.fxh") == "in the folder", "the folder and the file named in other capitals are the same ones");

	// Windows opens these paths (".." is read as the folder above), so what PlainRead_Open does about them is two things: a name that is not one file's
	// name in the folder is refused before anything is opened (as on Linux), and PlainWrite_InsideFolder, which judges what was opened, refuses what lies outside
	Check(ReadWholeFile(folder + "\\..\\outside.fxh") == "outside", "(a plain open of ../outside.fxh from the folder reads the file outside)");
	std::string const up = InsideBy(folder, folder + "\\..\\outside.fxh");
	Check(up.compare(0, 9, "(outside:") == 0 && up.find("outside the folder") != std::string::npos, ("PlainWrite_InsideFolder: a file outside the folder is refused: " + up).c_str());
	std::string const sideways = InsideBy(folder, folder + "\\..\\shaders2\\three.fxh");
	Check(sideways.compare(0, 9, "(outside:") == 0 && sideways.find("outside the folder") != std::string::npos,
		("PlainWrite_InsideFolder: a file in the folder beside it, whose name starts the same (shaders, shaders2), is refused: " + sideways).c_str());

	for (const char *bad : { "", ".", "..", "sub/two.fxh", "sub\\two.fxh", "../outside.fxh", "..\\outside.fxh", "../shaders2/three.fxh", "one.fxh:stream", "C:one.fxh", "/one.fxh", "\\one.fxh" })
	{
		std::string const read = PlainRead(folder, bad);
		Check(Refused(read) && read.find("its name isn't the name of a file in the folder itself") != std::string::npos, (std::string("the name '") + bad + "' is refused: a name is one file's in the folder itself (" + read + ")").c_str());
	}

	Check(PlainRead(folder, "none.fxh") == "(not there)", "a file that isn't there is not there, with no words for the log");
	Check(PlainRead(base + "\\no folder", "one.fxh") == "(not there)", "and so is a file in a folder that isn't there");
	std::string const folderNamed = PlainRead(folder, "sub");
	Check(Refused(folderNamed), ("a folder's name is refused: " + folderNamed).c_str());
	std::string const device = PlainRead(folder, "NUL");
	Check(Refused(device) && device.find("opens in any folder") != std::string::npos, ("a device's name (NUL) is refused by its name, before anything is opened: " + device).c_str());

	// every device's name, with or without an ending and spaces before it: refused by the name rule (plain_name.h), so nothing is opened. Before, such a name reached
	// CreateFileA and was refused only after the open, by what it turned out to be, and opening a device can do something
	for (const char *name : { "NUL", "nul.fxh", "CON", "con.txt", "PRN", "AUX", "aux.fxh", "COM1", "com9.fxh", "COM0", "LPT1", "lpt9.fxh", "LPT0", "CONIN$", "CONOUT$", "conout$.fxh", "NUL .fxh", "con  .x", "COM1 .fxh" })
	{
		std::string const read = PlainRead(folder, name);
		Check(Refused(read) && read.find("opens in any folder") != std::string::npos, ("the device name '" + Shown(name) + "' is refused by its name: " + read).c_str());
	}

	// a name Windows takes the ending off: "one.fxh." is "one.fxh" to it, so a plain open would read the file in the folder under a name that isn't its own
	Check(ReadWholeFile(folder + "\\one.fxh.") == "in the folder", "(a plain open of one.fxh. from the folder reads the file one.fxh)");
	for (const char *name : { "one.fxh.", "one.fxh ", "one.fxh..", "one.fxh . ", "ONE.FXH.", "x..." })
	{
		std::string const read = PlainRead(folder, name);
		Check(Refused(read) && read.find("dot or a space") != std::string::npos, ("the name '" + Shown(name) + "' ends in a dot or a space and is refused, never read as the file without it: " + read).c_str());
	}

	// a byte above 127 (a raised 1, 2 or 3 after COM or LPT is a device in the code pages that have one), and a control character (CreateFileA stops reading a name at a zero)
	for (const char *name : { "COM\xb9", "lpt\xb2.fxh", "LPT\xb3 .fxh", "caf\xe9.fxh", "COM\xc2\xb9.fxh", "one.fxh\xc2\xb9" })
	{
		std::string const read = PlainRead(folder, name);
		Check(Refused(read) && read.find("above 127") != std::string::npos, ("the name '" + Shown(name) + "' holds a byte above 127 and is refused: " + read).c_str());
	}

	for (const std::string &name : { std::string("one.fxh\0x", 9), std::string("one.fxh\0", 8), std::string("one\tfxh"), std::string("one.fxh\x7f"), std::string("\0one.fxh", 8) })
	{
		std::string const read = PlainRead(folder, name);
		Check(Refused(read) && read.find("control character") != std::string::npos, ("the name '" + Shown(name) + "' holds a control character and is refused (CreateFileA would stop reading it at a zero): " + read).c_str());
	}

	// and the plain names the game uses are still read
	Check(PlainRead(folder, "one.fxh") == "in the folder", "a plain name is read as before");
	std::string const fileAsFolder = PlainRead(outside, "one.fxh");
	Check(Refused(fileAsFolder) || fileAsFolder == "(not there)", ("a file given as the folder is no folder: " + fileAsFolder).c_str());
	Check(ReadWholeFile(outside) == "outside", "and nothing was changed outside");

	::DeleteFileA((folder + "\\one.fxh").c_str());
	::DeleteFileA((below + "\\two.fxh").c_str());
	::DeleteFileA((beside + "\\three.fxh").c_str());
	::DeleteFileA(outside.c_str());
	::RemoveDirectoryA(below.c_str());
	::RemoveDirectoryA(folder.c_str());
	::RemoveDirectoryA(beside.c_str());
}

// ---- A whole file at once, and a copy (Frost's review of #294: the D3DX pictures, the level backup) ----------------------------------------

static void TestWholeFileAndCopy(const std::string &base)
{
	puts("PlainWrite_WriteWholeFile and PlainWrite_CopyFile");

	std::string why;
	std::string const name = base + "\\picture.png";

	Check(PlainWrite_WriteWholeFile(name, "picture", 7, &why) && ReadWholeFile(name) == "picture", "a whole file is written");
	Check(PlainWrite_WriteWholeFile(name, "pic", 3, &why) && ReadWholeFile(name) == "pic", "and written again, emptied first");
	Check(!PlainWrite_WriteWholeFile(base + "\\NUL", "lost", 4, &why), "a device's name (NUL) is refused, never \"saved\" into nothing");

	std::string const source = base + "\\level.rif";
	std::string const copy = base + "\\level B9.rif";
	WriteWholeFile(source, "the level's bytes");
	Check(PlainWrite_CopyFile(source, copy, false, &why) && ReadWholeFile(copy) == "the level's bytes", "a copy is made");
	WriteWholeFile(source, "changed");
	Check(PlainWrite_CopyFile(source, copy, false, &why) && ReadWholeFile(copy) == "changed", "and made again over the old copy");
	Check(!PlainWrite_CopyFile(source, copy, true, &why) && ReadWholeFile(copy) == "changed", "a copy asked to be new is refused over one that is there");
	Check(!PlainWrite_CopyFile(source, base + "\\NUL", false, &why), "a copy onto a device's name (NUL) is refused");
	Check(!PlainWrite_CopyFile(base + "\\no such level.rif", base + "\\nothing.rif", false, &why) && !IsThere(base + "\\nothing.rif"),
		"a copy of a file that isn't there makes nothing");

	::DeleteFileA(name.c_str());
	::DeleteFileA(source.c_str());
	::DeleteFileA(copy.c_str());
}

// C11's "x" (only a new file): "wx" must never empty a file that is there (Frost's nit on #294)
static void TestExclusiveMode(const std::string &base)
{
	puts("PlainWrite_FOpen's \"x\"");

	std::string why;
	std::string const name = base + "\\only new.txt";
	WriteWholeFile(name, "there before");

	FILE *file = PlainWrite_FOpen(name, "wx", &why);
	Check(!file && ReadWholeFile(name) == "there before", "\"wx\" refuses a file that is there, and leaves it as it was");

	if (file)
	{
		fclose(file);
	}

	::DeleteFileA(name.c_str());
	file = PlainWrite_FOpen(name, "wbx", &why);
	Check(file && fwrite("new", 1, 3, file) == 3 && fclose(file) == 0 && ReadWholeFile(name) == "new", "\"wbx\" makes a file that isn't there");
	::DeleteFileA(name.c_str());
}

// ---- FileStream's write ------------------------------------------------------------------------------------------------------------

static bool StreamWrite(const std::string &name, const std::string &bytes)
{
	FileStream stream;

	if (!stream.Open(name, FileStream::FileWrite, FileStream::SkipFastFileCheck) || !stream.IsGood())
	{
		return false;
	}

	bool const ok = stream.WriteBytes((const uint8_t *)bytes.data(), bytes.size());
	stream.Close();
	return ok;
}

static void TestFileStream(const std::string &base)
{
	puts("FileStream's write (the multiplayer settings are saved with it)");

	std::string const name = base + "\\settings.cfg";

	Check(StreamWrite(name, "first") && ReadWholeFile(name) == "first", "it makes a file that isn't there");
	Check(StreamWrite(name, "2nd") && ReadWholeFile(name) == "2nd", "and empties a plain one that is there before it writes");

	std::string const folder = base + "\\settings folder";
	::CreateDirectoryA(folder.c_str(), NULL);
	Check(!StreamWrite(folder, "x") && IsAFolder(folder), "a folder where the file should be is refused");
	::RemoveDirectoryA(folder.c_str());

	Check(!StreamWrite(base + "\\NUL", "lost"), "a device's name (NUL) is refused, never \"saved\" into nothing");

	::DeleteFileA(name.c_str());
}

// ---- Links: only on GitHub's machines -----------------------------------------------------------------------------------------------

// The layout Windows reads a junction from (REPARSE_DATA_BUFFER's mount point part, which only the driver kit's headers have)
struct JunctionData
{
	DWORD ReparseTag;
	WORD ReparseDataLength;
	WORD Reserved;
	WORD SubstituteNameOffset;
	WORD SubstituteNameLength;
	WORD PrintNameOffset;
	WORD PrintNameLength;
	WCHAR PathBuffer[1024];
};

// Makes folder a junction to target (a folder that is there). True if it worked.
static bool MakeJunction(const std::string &folder, const std::string &target)
{
	wchar_t full[MAX_PATH];
	std::wstring const wideTarget(target.begin(), target.end());

	if (!::GetFullPathNameW(wideTarget.c_str(), MAX_PATH, full, NULL) || !::CreateDirectoryA(folder.c_str(), NULL))
	{
		return false;
	}

	std::wstring const print(full);
	std::wstring const substitute = L"\\??\\" + print;
	JunctionData data = {};

	if ((substitute.size() + 1 + print.size() + 1) > sizeof(data.PathBuffer) / sizeof(WCHAR))
	{
		return false;
	}

	data.ReparseTag = IO_REPARSE_TAG_MOUNT_POINT;
	data.SubstituteNameOffset = 0;
	data.SubstituteNameLength = (WORD)(substitute.size() * sizeof(WCHAR));
	data.PrintNameOffset = (WORD)((substitute.size() + 1) * sizeof(WCHAR));
	data.PrintNameLength = (WORD)(print.size() * sizeof(WCHAR));
	memcpy(data.PathBuffer, substitute.c_str(), (substitute.size() + 1) * sizeof(WCHAR));
	memcpy(data.PathBuffer + substitute.size() + 1, print.c_str(), (print.size() + 1) * sizeof(WCHAR));
	data.ReparseDataLength = (WORD)(8 + (substitute.size() + 1 + print.size() + 1) * sizeof(WCHAR));

	HANDLE const handle = ::CreateFileA(folder.c_str(), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);

	if (handle == INVALID_HANDLE_VALUE)
	{
		::RemoveDirectoryA(folder.c_str());
		return false;
	}

	DWORD returned = 0;
	bool const made = ::DeviceIoControl(handle, FSCTL_SET_REPARSE_POINT, &data, data.ReparseDataLength + 8, NULL, 0, &returned, NULL) != 0;
	::CloseHandle(handle);

	if (!made)
	{
		::RemoveDirectoryA(folder.c_str());
	}

	return made;
}

// Each way the game writes, tried on one name: true if none of them opened it
static bool EveryWayRefuses(const std::string &name)
{
	std::string why;
	HANDLE const file = PlainWrite_Open(name, GENERIC_WRITE, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, &why);
	bool refused = file == INVALID_HANDLE_VALUE;

	if (file != INVALID_HANDLE_VALUE)
	{
		WriteAndClose(file, "written through it");
	}

	FILE *const stream = PlainWrite_FOpen(name, "wb", &why);
	refused = refused && !stream;

	if (stream)
	{
		fputs("written through it", stream);
		fclose(stream);
	}

	// a whole file written at once (the D3DX pictures, made in memory first), and a copy made onto the name (the level backup)
	bool const wholeRefused = !PlainWrite_WriteWholeFile(name, "written through it", 18, &why);
	std::string const source = name + ".source";
	WriteWholeFile(source, "copied through it");
	bool const copyRefused = !PlainWrite_CopyFile(source, name, false, &why);
	::DeleteFileA(source.c_str());

	return !StreamWrite(name, "written through it") && refused && wholeRefused && copyRefused;
}

static void TestLinks(const std::string &base)
{
	puts("links (made only on GitHub's machines)");

	if (!getenv("GITHUB_ACTIONS"))
	{
		puts("  (links not tried here: they only run on GitHub's machines, where GITHUB_ACTIONS is set)");
		return;
	}

	std::string const other = base + "\\someone elses.txt";
	std::string const second = base + "\\second name.cfg";
	WriteWholeFile(other, "someone else's");

	if (::CreateHardLinkA(second.c_str(), other.c_str(), NULL))
	{
		Check(EveryWayRefuses(second), "a second name (a hard link) of another file is refused, every way");
		Check(ReadWholeFile(other) == "someone else's", "and the other file is just as it was");
		::DeleteFileA(second.c_str());
	}
	else
	{
		Check(false, "a second name for a file can be made on this disk, so that it can be tried");
	}

	// A symbolic link's target is given as a WHOLE path: a relative one is read from the link's own folder, so "<test folder>\target.txt" would point at
	// <test folder>\<test folder>\target.txt, a file that isn't there, and a plain CreateFile would fail on it too, so the check would prove nothing (the
	// first red run on GitHub's machine, 2026-11-23, passed both symbolic link checks on the old code that way). Each link is first shown to lead where meant.
	std::string const link = base + "\\link.cfg";
	std::string const target = base + "\\target.txt";
	WriteWholeFile(target, "what a link points to");

	if (::CreateSymbolicLinkA(link.c_str(), WholePath(target).c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
	{
		Check(ReadWholeFile(link) == "what a link points to", "(the symbolic link leads to the file)");
		Check(EveryWayRefuses(link), "a symbolic link to a file is refused, every way");
		Check(ReadWholeFile(target) == "what a link points to", "and what it points to is just as it was");
		::DeleteFileA(link.c_str());
	}
	else
	{
		Check(false, "a symbolic link can be made on GitHub's machine, so that it can be tried");
	}

	std::string const dangling = base + "\\dangling.cfg";
	std::string const nothing = base + "\\nothing yet.txt";

	if (::CreateSymbolicLinkA(dangling.c_str(), WholePath(nothing).c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
	{
		// shown to lead there: a file put there for a moment is read through it, then taken away, so the link points at nothing
		WriteWholeFile(nothing, "for a moment");
		Check(ReadWholeFile(dangling) == "for a moment", "(the symbolic link leads to the name it was made for)");
		::DeleteFileA(nothing.c_str());
		Check(!IsThere(nothing), "(and nothing is there now)");
		Check(EveryWayRefuses(dangling), "a symbolic link to nothing is refused, every way");
		Check(!IsThere(nothing), "and nothing is made where it points (a plain CreateFile made it)");
		::DeleteFileA(dangling.c_str());
	}
	else
	{
		Check(false, "a symbolic link to nothing can be made on GitHub's machine");
	}

	// The folder itself a junction to another folder: MPConfig, say, pointed somewhere else
	std::string const real = base + "\\real folder";
	std::string const junction = base + "\\junction folder";
	::CreateDirectoryA(real.c_str(), NULL);

	if (MakeJunction(junction, real))
	{
		WriteWholeFile(real + "\\marker.txt", "in the real folder");
		Check(ReadWholeFile(junction + "\\marker.txt") == "in the real folder", "(the junction leads into the real folder)");
		::DeleteFileA((real + "\\marker.txt").c_str());
		Check(EveryWayRefuses(junction + "\\settings.cfg"), "a file in a folder that is a junction is refused, every way");
		Check(!IsThere(real + "\\settings.cfg"), "and nothing is made in the folder it leads to");
		::RemoveDirectoryA(junction.c_str());   // takes the junction itself away, never what it leads to
	}
	else
	{
		Check(false, "a junction can be made on GitHub's machine, so that it can be tried");
	}

	::RemoveDirectoryA(real.c_str());
	::DeleteFileA(other.c_str());
	::DeleteFileA(target.c_str());
	::DeleteFileA(nothing.c_str());
}

// PlainRead_Open with links (made only on GitHub's machines, as above): each leads from inside the folder to a file outside it, and is first
// shown to lead there, so a refusal is the check's and not a link that was never made
static void TestPlainReadLinks(const std::string &base)
{
	puts("PlainRead_Open with links (made only on GitHub's machines)");

	if (!getenv("GITHUB_ACTIONS"))
	{
		puts("  (links not tried here: they only run on GitHub's machines, where GITHUB_ACTIONS is set)");
		return;
	}

	std::string const folder = base + "\\read folder", inner = folder + "\\sub", away = base + "\\away";
	::CreateDirectoryA(folder.c_str(), NULL);
	::CreateDirectoryA(inner.c_str(), NULL);
	::CreateDirectoryA(away.c_str(), NULL);
	WriteWholeFile(folder + "\\plain.fxh", "plain");
	WriteWholeFile(inner + "\\below.fxh", "below");
	WriteWholeFile(away + "\\secret.fxh", "from outside");

	// a second name, inside the folder, of a file outside it
	std::string const second = folder + "\\second.fxh";

	if (::CreateHardLinkA(second.c_str(), (away + "\\secret.fxh").c_str(), NULL))
	{
		Check(ReadWholeFile(second) == "from outside", "(the second name reads the file outside)");
		std::string const read = PlainRead(folder, "second.fxh");
		Check(Refused(read) && read.find("names of the same file") != std::string::npos, ("a second name (a hard link) of a file outside is refused: " + read).c_str());
		::DeleteFileA(second.c_str());
	}
	else
	{
		Check(false, "a second name for a file can be made on GitHub's machine, so that a read of it can be tried");
	}

	// symbolic links (a WHOLE path as the target, as above): one leading out of the folder, and one that stays inside it
	std::string const out = folder + "\\out.fxh", stays = folder + "\\stays.fxh";

	if (::CreateSymbolicLinkA(out.c_str(), WholePath(away + "\\secret.fxh").c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE) &&
		::CreateSymbolicLinkA(stays.c_str(), WholePath(folder + "\\plain.fxh").c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
	{
		Check(ReadWholeFile(out) == "from outside", "(the symbolic link leads out of the folder)");
		std::string const read = PlainRead(folder, "out.fxh");
		Check(Refused(read) && read.find("outside the folder") != std::string::npos, ("a symbolic link leading out of the folder is refused: " + read).c_str());
		Check(PlainRead(folder, "stays.fxh") == "plain", "a symbolic link to a file inside the folder is read: what it leads to is inside");
	}
	else
	{
		Check(false, "symbolic links can be made on GitHub's machine, so that reads through them can be tried");
	}

	::DeleteFileA(out.c_str());
	::DeleteFileA(stays.c_str());

	// junctions: one in the folder leading to a folder outside, one leading to a folder inside, and the folder itself one (the player's)
	std::string const link = folder + "\\link", within = folder + "\\within", whole = base + "\\whole junction";

	if (MakeJunction(link, away) && MakeJunction(within, inner) && MakeJunction(whole, folder))
	{
		Check(ReadWholeFile(link + "\\secret.fxh") == "from outside", "(the junction leads out of the folder)");
		std::string const through = InsideBy(folder, link + "\\secret.fxh");
		Check(through.compare(0, 9, "(outside:") == 0 && through.find("outside the folder") != std::string::npos,
			("PlainWrite_InsideFolder: a file through a junction leading out of the folder is outside it: " + through).c_str());
		Check(InsideBy(folder, within + "\\below.fxh") == "inside", "and a file through a junction to a folder inside it is inside");
		std::string const named = PlainRead(folder, "link/secret.fxh");
		Check(Refused(named) && named.find("its name isn't the name of a file in the folder itself") != std::string::npos, ("and no name goes through the junction: " + named).c_str());
		Check(PlainRead(whole, "plain.fxh") == "plain", "and when the folder itself is a junction, its files are read (where the player put it)");
	}
	else
	{
		Check(false, "junctions can be made on GitHub's machine, so that reads through them can be tried");
	}

	::RemoveDirectoryA(link.c_str());   // each takes the junction itself away, never what it leads to
	::RemoveDirectoryA(within.c_str());
	::RemoveDirectoryA(whole.c_str());
	::DeleteFileA((folder + "\\plain.fxh").c_str());
	::DeleteFileA((inner + "\\below.fxh").c_str());
	::DeleteFileA((away + "\\secret.fxh").c_str());
	::RemoveDirectoryA(inner.c_str());
	::RemoveDirectoryA(folder.c_str());
	::RemoveDirectoryA(away.c_str());
}

// ---- By reading: every way the game writes goes through it ------------------------------------------------------------------------

// Every source file (.cpp .c .h .hpp) under folder, by walking it. A folder that is a link is never walked into.
static void FindSources(const std::string &folder, std::vector<std::string> *found)
{
	WIN32_FIND_DATAA entry;
	HANDLE const search = ::FindFirstFileA((folder + "\\*").c_str(), &entry);

	if (search == INVALID_HANDLE_VALUE)
	{
		return;
	}

	do
	{
		std::string const name = entry.cFileName;

		if (name == "." || name == "..")
		{
			continue;
		}

		std::string const path = folder + "/" + name;

		if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
		{
			if ((entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
			{
				FindSources(path, found);
			}

			continue;
		}

		size_t const dot = name.find_last_of('.');
		std::string const ending = dot == std::string::npos ? std::string() : name.substr(dot);

		if (ending == ".cpp" || ending == ".c" || ending == ".h" || ending == ".hpp")
		{
			found->push_back(path);
		}
	}
	while (::FindNextFileA(search, &entry));

	::FindClose(search);
}

// The files that judge what they open themselves, so a CreateFile asking to write is right there
static bool IsJudgedItself(const std::string &name)
{
	static const char *const judged[] =
	{
		"avpx/engine/files/plain_write.h",            // this: the folder held, the name opened as itself and judged, the same file written
		"avpx/engine/files/log_files.h",              // the game's log: FILE_FLAG_OPEN_REPARSE_POINT, then LogFiles_HandleIsPlainFile, before anything is written
		"avpx/engine/files/level_log.h",              // the level log: the same, on its own handle
		"avpx/testing/support/mark_files.h",             // the editor's marks: CREATE_NEW with FILE_FLAG_OPEN_REPARSE_POINT, so only a new file, made as itself
		"avpx/engine/network/servers_yes_store.cpp",   // the player's yeses: CREATE_NEW in %LOCALAPPDATA%\AVPx, and its reads refuse links (servers_yes_store.h)
	};

	for (const char *one : judged)
	{
		if (name == one)
		{
			return true;
		}
	}

	return false;
}

// The code alone, as the compiler for Windows reads it: every // and /* */ comment blanked (so a comment that names fopen isn't taken for a
// call), every #include line, and every line of an Xbox part (the Xbox build is never made): "#ifdef _XBOX" or "#if defined(_XBOX)" to its
// #else, #elif or #endif, an "#elif" naming _XBOX to the next, and an "#ifndef _XBOX"'s #else part. Its line breaks are kept, so a line
// number found in it is the file's own.
static std::string CodeOnly(const std::string &text)
{
	std::string code = text;
	size_t i = 0;

	while (i < code.size())
	{
		if (code.compare(i, 2, "//") == 0)
		{
			while (i < code.size() && code[i] != '\n')
			{
				code[i++] = ' ';
			}
		}
		else if (code.compare(i, 2, "/*") == 0)
		{
			while (i < code.size() && code.compare(i, 2, "*/") != 0)
			{
				code[i] = code[i] == '\n' ? '\n' : ' ';
				i++;
			}

			for (int k = 0; k < 2 && i < code.size(); k++)
			{
				code[i++] = ' ';
			}
		}
		else if (code[i] == '"')
		{
			// a string's words stay (a mode is in one), but a // or /* inside one is never taken for a comment
			i++;

			while (i < code.size() && code[i] != '"' && code[i] != '\n')
			{
				i += code[i] == '\\' ? 2 : 1;
			}

			i++;
		}
		else
		{
			i++;
		}
	}

	// the #if parts: 1 inside an Xbox part, 0 another, 2 an "#ifndef _XBOX" (whose #else part is the Xbox one)
	std::vector<int> stack;
	size_t lineStart = 0;

	while (lineStart < code.size())
	{
		size_t lineEnd = code.find('\n', lineStart);
		lineEnd = lineEnd == std::string::npos ? code.size() : lineEnd;
		size_t const first = code.find_first_not_of(" \t", lineStart);
		std::string const line = first != std::string::npos && first < lineEnd ? code.substr(first, lineEnd - first) : std::string();
		bool const namesXbox = line.find("_XBOX") != std::string::npos;

		if (line.compare(0, 7, "#ifndef") == 0)
		{
			stack.push_back(namesXbox ? 2 : 0);
		}
		else if (line.compare(0, 3, "#if") == 0)
		{
			stack.push_back(namesXbox && line.find('!') == std::string::npos ? 1 : 0);
		}
		else if (line.compare(0, 5, "#elif") == 0 && !stack.empty())
		{
			stack.back() = namesXbox && line.find('!') == std::string::npos ? 1 : 0;
		}
		else if (line.compare(0, 5, "#else") == 0 && !stack.empty())
		{
			stack.back() = stack.back() == 1 ? 0 : stack.back() == 2 ? 1 : 0;
		}
		else if (line.compare(0, 6, "#endif") == 0 && !stack.empty())
		{
			stack.pop_back();
		}
		else if (line.compare(0, 8, "#include") == 0 || std::find(stack.begin(), stack.end(), 1) != stack.end())   // an #include names a header, never a write
		{
			for (size_t k = lineStart; k < lineEnd; k++)
			{
				code[k] = ' ';
			}
		}

		lineStart = lineEnd + 1;
	}

	return code;
}

// How a call or a type is told to write a file
enum class WriteRule
{
	Mode,        // fopen and its kin: a mode in a string with w, a or +
	Reopen,      // freopen and its kin: as Mode, but the console (CONOUT$, CONIN$) is a device, not a file
	OpenFlags,   // _open and its kin: an _O_ flag that writes or makes (_O_WRONLY, _O_RDWR, _O_CREAT, _O_TRUNC, _O_APPEND)
	Access,      // CreateFile and its kin: an access that writes or changes the file, or a way that makes or empties one
	OpenFile,    // OpenFile: OF_CREATE, OF_WRITE, OF_READWRITE or OF_DELETE
	Always       // a write whatever its words: a stream that writes, a copy, _creat, CreateFile2
};

struct WriteName
{
	const char *name;
	WriteRule rule;
};

// Every way the C library, C++ and Windows give to open a file to write it, by its whole name (a name only part of another, avp_fopen or
// ifstream say, is another name). D3DX's pictures saved straight to a file are found by their names' own form, below.
static const WriteName kWriteNames[] =
{
	{ "fopen", WriteRule::Mode }, { "_wfopen", WriteRule::Mode }, { "fopen_s", WriteRule::Mode }, { "_wfopen_s", WriteRule::Mode },
	{ "_fsopen", WriteRule::Mode }, { "_wfsopen", WriteRule::Mode },
	{ "freopen", WriteRule::Reopen }, { "_wfreopen", WriteRule::Reopen }, { "freopen_s", WriteRule::Reopen }, { "_wfreopen_s", WriteRule::Reopen },
	{ "_open", WriteRule::OpenFlags }, { "_wopen", WriteRule::OpenFlags }, { "_sopen", WriteRule::OpenFlags }, { "_wsopen", WriteRule::OpenFlags },
	{ "_sopen_s", WriteRule::OpenFlags }, { "_wsopen_s", WriteRule::OpenFlags },
	{ "_creat", WriteRule::Always }, { "_wcreat", WriteRule::Always },
	{ "OpenFile", WriteRule::OpenFile },
	{ "CreateFile", WriteRule::Access }, { "CreateFileA", WriteRule::Access }, { "CreateFileW", WriteRule::Access },
	{ "CreateFileTransacted", WriteRule::Access }, { "CreateFileTransactedA", WriteRule::Access }, { "CreateFileTransactedW", WriteRule::Access },
	{ "CreateFile2", WriteRule::Always },
	{ "CopyFile", WriteRule::Always }, { "CopyFileA", WriteRule::Always }, { "CopyFileW", WriteRule::Always }, { "CopyFileEx", WriteRule::Always },
	{ "CopyFileExA", WriteRule::Always }, { "CopyFileExW", WriteRule::Always }, { "CopyFile2", WriteRule::Always },
	{ "CopyFileTransactedA", WriteRule::Always }, { "CopyFileTransactedW", WriteRule::Always },
	{ "ofstream", WriteRule::Always }, { "wofstream", WriteRule::Always }, { "basic_ofstream", WriteRule::Always },
	{ "fstream", WriteRule::Always }, { "wfstream", WriteRule::Always }, { "basic_fstream", WriteRule::Always },
};

static bool IsNameLetter(char c)
{
	return c == '_' || isalnum((unsigned char)c);
}

// The whole names (letters, digits and _) in a stretch of code, each once
static std::vector<std::string> NamesIn(const std::string &code)
{
	std::vector<std::string> names;

	for (size_t i = 0; i < code.size();)
	{
		if (IsNameLetter(code[i]))
		{
			size_t const start = i;

			while (i < code.size() && IsNameLetter(code[i]))
			{
				i++;
			}

			names.push_back(code.substr(start, i - start));
		}
		else
		{
			i++;
		}
	}

	return names;
}

static bool Holds(const std::vector<std::string> &names, std::initializer_list<const char *> any)
{
	for (const char *one : any)
	{
		if (std::find(names.begin(), names.end(), one) != names.end())
		{
			return true;
		}
	}

	return false;
}

// How much statement text RawWrites has copied and read, in characters: TestTheSweepsWork counts it, so the sweep's work is checked by
// what it does and not by a clock, which a busy machine slows
static size_t statementWork = 0;

// The lines in text that write a file without plain_write.h (kWriteNames, each by its rule, and a D3DX picture saved straight to a file:
// D3DXSave...ToFile, never ...ToFileInMemory)
static std::vector<size_t> RawWrites(const std::string &text)
{
	std::string const code = CodeOnly(text);
	std::vector<size_t> lines;

	for (size_t at = 0; at < code.size();)
	{
		if (!IsNameLetter(code[at]) || (at > 0 && IsNameLetter(code[at - 1])))
		{
			at++;
			continue;
		}

		size_t end = at;

		while (end < code.size() && IsNameLetter(code[end]))
		{
			end++;
		}

		std::string const name = code.substr(at, end - at);
		bool const savesAPicture = name.compare(0, 8, "D3DXSave") == 0;
		const WriteName *write = 0;

		for (const WriteName &one : kWriteNames)
		{
			write = name == one.name ? &one : write;
		}

		// Only a write's name has the statement after it read. Reading it after every name made the sweep's work grow as the square of a
		// long stretch with no ';' in it: the game's old data tables are such stretches (env_info.cpp has one of 147,534 characters, and
		// secstats.cpp, tables.cpp and equipment.cpp have long ones too), and those four files took 98 of the test's 108 seconds. A long
		// stretch full of write names (a table of { fopen, _wfopen, ... }) would still cost the square, each name reading to the same far ';';
		// there is none in the game today: the whole sweep of every source file takes about a second
		if (!savesAPicture && !write)
		{
			at = end;
			continue;
		}

		size_t const statementEnd = code.find(';', end);
		std::string const call = code.substr(end, statementEnd == std::string::npos ? std::string::npos : statementEnd - end);
		statementWork += call.size();
		std::vector<std::string> const words = NamesIn(call);
		bool writes = false;

		if (savesAPicture)
		{
			writes = name.find("ToFile") != std::string::npos && name.find("InMemory") == std::string::npos;
		}
		else if (write)
		{
			bool const modeWrites = call.find("\"w") != std::string::npos || call.find("\"a") != std::string::npos || call.find("+\"") != std::string::npos;

			switch (write->rule)
			{
			case WriteRule::Mode: writes = modeWrites; break;
			case WriteRule::Reopen: writes = modeWrites && call.find("CONOUT$") == std::string::npos && call.find("CONIN$") == std::string::npos; break;
			case WriteRule::OpenFlags: writes = Holds(words, { "_O_WRONLY", "_O_RDWR", "_O_CREAT", "_O_TRUNC", "_O_APPEND", "O_WRONLY", "O_RDWR", "O_CREAT",
				"O_TRUNC", "O_APPEND" }); break;
			case WriteRule::Access: writes = Holds(words, { "GENERIC_WRITE", "GENERIC_ALL", "FILE_WRITE_DATA", "FILE_APPEND_DATA", "FILE_WRITE_ATTRIBUTES",
				"FILE_WRITE_EA", "DELETE", "WRITE_DAC", "WRITE_OWNER", "MAXIMUM_ALLOWED", "CREATE_ALWAYS", "CREATE_NEW", "OPEN_ALWAYS", "TRUNCATE_EXISTING" }); break;
			case WriteRule::OpenFile: writes = Holds(words, { "OF_CREATE", "OF_WRITE", "OF_READWRITE", "OF_DELETE" }); break;
			case WriteRule::Always: writes = true; break;
			}
		}

		if (writes)
		{
			lines.push_back((size_t)std::count(code.begin(), code.begin() + at, '\n') + 1);
		}

		at = end;
	}

	return lines;
}

// The sweep's work grows as the code does, not as its square. The game's old data tables are long stretches of names with no ';' in them
// (env_info.cpp has one of 147,534 characters, with 16,061 names in it), and a sweep that read the rest of such a stretch again for every
// name in it took 52 seconds on that one file, and the whole test near its time limit. Here a table of 2,000 names must cost no more than
// its own length.
static void TestTheSweepsWork()
{
	puts("the sweep's work, on a long table with no ';' in it");

	std::string table = "static int const kTable[] =\n{\n";

	for (int i = 0; i < 2000; i++)
	{
		table += "\tNAME_" + std::to_string(i) + ",\n";
	}

	table += "};\n";

	statementWork = 0;
	Check(RawWrites(table).empty(), "a table of 2,000 names is no write");
	Check(statementWork <= table.size(), "and the sweep's work on it is no more than the table's own length, not that length once for every name in it");

	std::string const withAWrite = table + "FILE *f = fopen(\"x.txt\", \"w\");\n";
	statementWork = 0;
	std::vector<size_t> const found = RawWrites(withAWrite);
	Check(found.size() == 1 && found[0] == 2004, "a write after the table is still found, on its own line");
	Check(statementWork <= withAWrite.size(), "and the work is still no more than the code's own length");
}

// The sweep itself, on code made up here (Frost's SHOULD 2 on c8af6ba2): each way of writing a file it must find, and each way it must
// not take for one. None of the first kind is in the game today, so this is how the sweep is shown to catch the next one.
static void TestTheSweepItself()
{
	puts("the sweep itself, on made-up code");

	const char *const writes[] =
	{
		"_wfopen(L\"x.txt\", L\"w\");",
		"fopen_s(&f, \"x.txt\", \"wb\");",
		"_wfopen_s(&f, L\"x\", L\"a\");",
		"_fsopen(\"x\", \"w\", _SH_DENYNO);",
		"int d = _open(\"x\", _O_WRONLY | _O_CREAT);",
		"int d = _wopen(L\"x\", _O_RDWR);",
		"_sopen_s(&d, \"x\", _O_CREAT | _O_WRONLY, _SH_DENYNO, 0);",
		"int d = _creat(\"x\", 0);",
		"OpenFile(\"x\", &of, OF_CREATE);",
		"CreateFileTransactedA(\"x\", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL, tx, NULL, NULL);",
		"std::wofstream f(L\"x\");",
		"std::basic_ofstream<char> f(\"x\");",
		"HANDLE h = CreateFileA(\"x\", GENERIC_READ, 0, NULL, CREATE_ALWAYS, 0, NULL);",
		"#ifdef _XBOX\nint a;\n#elif defined(X)\nFILE *f = fopen(\"x\", \"w\");\n#endif\n",
	};

	const char *const notWrites[] =
	{
		"avp_fopen(\"x\", \"w\");",
		"std::ifstream f(\"x\");",
		"FILE *f = fopen(\"x\", \"rb\");",
		"int d = _open(\"x\", _O_RDONLY);",
		"HANDLE h = CreateFileA(\"x\", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);",
		"// fopen(\"x\", \"w\");",
		"#ifdef _XBOX\nFILE *f = fopen(\"x\", \"w\");\n#endif\n",
		"D3DXSaveSurfaceToFileInMemory(&b, D3DXIFF_PNG, s, NULL, NULL);",
		"freopen(\"CONOUT$\", \"wb\", stdout);",
		"MoveFileExA(\"a\", \"b\", 0);",
	};

	int caught = 0, missed = 0;

	for (const char *code : writes)
	{
		bool const found = !RawWrites(code).empty();
		caught += found ? 1 : 0;

		if (!found)
		{
			missed++;
			printf("    not found: %s\n", code);
		}
	}

	Check(missed == 0, (std::to_string(caught) + " of " + std::to_string(sizeof(writes) / sizeof(writes[0])) + " ways of writing found (each one missed is named above)").c_str());

	int wrong = 0;

	for (const char *code : notWrites)
	{
		if (!RawWrites(code).empty())
		{
			wrong++;
			printf("    taken for a write: %s\n", code);
		}
	}

	Check(wrong == 0, "and none of the ways that don't write is taken for one (each one is named above)");
}

static void TestTheGameUsesIt()
{
	puts("where the game writes, by reading");

	std::string const utilities = ReadSource("avpx/engine/files/utilities.cpp");
	Check(!utilities.empty(), "avpx/engine/files/utilities.cpp is read (run from the top of the repository)");

	std::string const userfile = FunctionText(utilities, "FILE *avp_open_userfile(");
	std::string const plainfile = FunctionText(utilities, "FILE *avp_fopen(");
	std::string const createfile = FunctionText(utilities, "HANDLE avp_CreateFile(");
	Check(userfile.find("PlainWrite_ModeWrites(mode)") != std::string::npos && userfile.find("PlainWrite_FOpen(") != std::string::npos,
		"avp_open_userfile writes only through PlainWrite_FOpen");
	Check(plainfile.find("PlainWrite_ModeWrites(mode)") != std::string::npos && plainfile.find("PlainWrite_FOpen(") != std::string::npos,
		"avp_fopen writes only through PlainWrite_FOpen");
	Check(createfile.find("PlainWrite_Open(") != std::string::npos, "avp_CreateFile opens a file to write only through PlainWrite_Open");
	Check(createfile.find("dwCreationDisposition != OPEN_EXISTING") != std::string::npos && createfile.find("(dwDesiredAccess & ~reads) != 0") != std::string::npos,
		"and anything but a plain read of a file that is there (OPEN_ALWAYS makes one; DELETE, WRITE_DAC and the like change one) goes through it too");

	std::string const stream = FunctionText(ReadSource("avpx/engine/files/FileStream.cpp"), "bool FileStream::OpenActual(");
	Check(stream.find("PlainWrite_Open(") != std::string::npos, "FileStream opens a file to write only through PlainWrite_Open");

	std::string const save = ReadSource("avpx/game/levels/save_file_write.h");
	Check(save.find("PlainWrite_Open(") != std::string::npos && save.find("::CreateFileA(") == std::string::npos, "a saved game's new file is made through PlainWrite_Open");

	std::string const rif = ReadSource("avpx/engine/files/mishchnk.cpp");
	Check(rif.find("CreateFileA (temp_name, GENERIC_WRITE") == std::string::npos, "a level's new file (mishchnk.cpp) is never made with a plain CreateFileA");

	// No other raw way to write, anywhere in the game's own code (every file under 3dc): no plain fopen in a writing mode, and no plain
	// CreateFile asking to write. The only ones left are in the files that judge what they open themselves.
	std::vector<std::string> sources;
	FindSources("avpx", &sources);   // the Direct3D code there (d3_func.cpp) writes the screenshot
	FindSources("projects", &sources);
	Check(sources.size() > 500, "the game's source files under 3dc and win32 are found to be read");

	std::vector<std::string> raw;

	for (const std::string &name : sources)
	{
		if (IsJudgedItself(name))
		{
			continue;
		}

		std::string const text = ReadSource(name);

		for (size_t line : RawWrites(text))
		{
			raw.push_back(name + ":" + std::to_string((unsigned long long)line));
		}
	}

	for (const std::string &where : raw)
	{
		printf("    a raw write at %s\n", where.c_str());
	}

	Check(raw.empty(), "no file under 3dc or win32 writes without plain_write.h: no plain fopen, CreateFile, ofstream, fstream, D3DXSave...ToFile, CopyFile or freopen (each raw write is named above)");
}

int main()
{
	std::string const base = TestFolder();
	::CreateDirectoryA(base.c_str(), NULL);

	TestOpenWays(base);
	TestOpenRefusals(base);
	TestFOpen(base);
	TestSameFolder(base);
	TestPlainRead(base);
	TestWholeFileAndCopy(base);
	TestExclusiveMode(base);
	TestFileStream(base);
	TestLinks(base);
	TestPlainReadLinks(base);
	TestTheSweepItself();
	TestTheSweepsWork();
	TestTheGameUsesIt();

	::RemoveDirectoryA(base.c_str());

	if (checksFailed)
	{
		printf("The plain write test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The plain write test passed");
	return 0;
}
