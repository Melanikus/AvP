// utf8_convert_test.cpp: tries MultiByteToWideChar and WideCharToMultiByte of the Linux compatibility layer (avpx/platform/linux/os_compat_posix.cpp) on every hostile way a text can
// be written wrong. Written 2026-12-20 for the AvP port. It needs no window and no X server. Prints "N ok, M failed".
//
// WHY. A name that reads as one thing in its bytes and opens as another is the classic hole: a lax UTF-8 reader turned the overlong "C0 AF" into "/", so a name checked as bytes could be opened
// as another one. The layer holds Windows' own rules now, for UTF-8 (every code page is UTF-8 on Linux):
//   MultiByteToWideChar: only the shortest way of writing a letter, no surrogate, nothing above U+10FFFF, no half or stray letter. With MB_ERR_INVALID_CHARS a text that breaks that is
//   refused (0, and GetLastError() is ERROR_NO_UNICODE_TRANSLATION); without it, each wrong stretch (the longest part of a bad sequence that could still be the start of a letter, one
//   byte at the least) becomes ONE U+FFFD and nothing else: never a "/" or a "." that the bytes did not write. A buffer too small gives 0 and ERROR_INSUFFICIENT_BUFFER and is not written.
//   WideCharToMultiByte: a surrogate or a number above U+10FFFF is refused with WC_ERR_INVALID_CHARS (0 and ERROR_NO_UNICODE_TRANSLATION), and without it becomes U+FFFD (and a given
//   *usedDefault says TRUE); an embedded zero is a letter like the rest when the count is given; a buffer too small gives 0 and ERROR_INSUFFICIENT_BUFFER and is not written.
// The wide letters are 32 bits wide here (one a letter, never a pair): a surrogate in them is always wrong.
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "os_header.h"
#include <windows.h>

#ifndef WC_ERR_INVALID_CHARS
#define WC_ERR_INVALID_CHARS 0x00000080
#endif
#ifndef WC_NO_BEST_FIT_CHARS
#define WC_NO_BEST_FIT_CHARS 0x00000400
#endif
#ifndef ERROR_NO_UNICODE_TRANSLATION
#define ERROR_NO_UNICODE_TRANSLATION 1113L
#endif

static int checksRun = 0, checksFailed = 0;

static void Check(bool holds, const std::string &words)
{
	checksRun++;

	if (!holds)
	{
		checksFailed++;
		printf("  FAILED %s\n", words.c_str());
	}
}

typedef std::vector<unsigned long> Letters;

static std::string Show(const Letters &letters)
{
	std::string text;
	char piece[16];

	for (size_t i = 0; i < letters.size(); i++)
	{
		snprintf(piece, sizeof(piece), "%s%lX", i ? " " : "", letters[i]);
		text += piece;
	}

	return "[" + text + "]";
}

// One conversion to wide letters: the size the first call says, the letters the second gives, the error code of each; *error is the first call's
static bool Wide(const std::string &bytes, DWORD flags, Letters *out, DWORD *error, int fromBytes = -2)
{
	int const given = fromBytes == -2 ? (int)bytes.size() : fromBytes;

	SetLastError(0);

	int const need = MultiByteToWideChar(CP_UTF8, flags, bytes.c_str(), given, nullptr, 0);

	*error = GetLastError();
	out->clear();

	if (need <= 0)
	{
		return false;
	}

	std::vector<WCHAR> wide((size_t)need + 2, (WCHAR)0x7777);
	int const got = MultiByteToWideChar(CP_UTF8, flags, bytes.c_str(), given, wide.data(), need);

	if (got != need || wide[(size_t)need] != (WCHAR)0x7777)
	{
		out->push_back(0xDEAD0000ul);   // the size said and the letters given disagree, or a letter was written past the room: shown as a failure
		return true;
	}

	for (int i = 0; i < need; i++)
	{
		out->push_back((unsigned long)wide[(size_t)i]);
	}

	return true;
}

static void Row(const char *name, const std::string &bytes, const Letters &wantLoose)
{
	Letters got;
	DWORD error = 0;

	// the strict reading: refused, with Windows' error
	bool const taken = Wide(bytes, MB_ERR_INVALID_CHARS, &got, &error);

	Check(!taken && error == (DWORD)ERROR_NO_UNICODE_TRANSLATION, std::string(name) + ": MB_ERR_INVALID_CHARS refuses it with ERROR_NO_UNICODE_TRANSLATION (took " + Show(got) + ", error " + std::to_string((unsigned long long)error) + ")");

	// the loose reading: one U+FFFD for each bad stretch
	Wide(bytes, 0, &got, &error);
	Check(got == wantLoose, std::string(name) + ": without the flag " + Show(wantLoose) + " (got " + Show(got) + ")");

	bool slash = false;

	for (unsigned long letter : got)
	{
		slash = slash || letter == '/' || letter == '\\' || letter == '.';
	}

	bool wroteSlash = false;

	for (unsigned char byte : bytes)
	{
		wroteSlash = wroteSlash || byte == '/' || byte == '\\' || byte == '.';
	}

	Check(!slash || wroteSlash, std::string(name) + ": no / \\ or . that the bytes did not write");
}

static void TestBytesToWide()
{
	Letters got;
	DWORD error = 0;

	// the good ways, and their edges
	Check(Wide("", 0, &got, &error, -1) && got == Letters{ 0 }, "an empty text, with its end (count -1): one zero letter");
	Check(Wide("/tmp/a.png", MB_ERR_INVALID_CHARS, &got, &error) && got.size() == 10 && got[0] == '/' && got[9] == 'g', "plain ASCII is itself");
	Check(Wide("\xC2\x80", MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 0x80 }, "U+0080, the first two-byte letter");
	Check(Wide("\xDF\xBF", MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 0x7FF }, "U+07FF, the last two-byte letter");
	Check(Wide("\xE0\xA0\x80", MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 0x800 }, "U+0800, the first three-byte letter");
	Check(Wide("\xED\x9F\xBF", MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 0xD7FF }, "U+D7FF, the last letter before the surrogates");
	Check(Wide("\xEE\x80\x80", MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 0xE000 }, "U+E000, the first letter after the surrogates");
	Check(Wide("\xEF\xBF\xBF", MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 0xFFFF }, "U+FFFF, the last three-byte letter");
	Check(Wide("\xF0\x90\x80\x80", MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 0x10000 }, "U+10000, the first four-byte letter");
	Check(Wide("\xF4\x8F\xBF\xBF", MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 0x10FFFF }, "U+10FFFF, the last letter");
	Check(Wide(std::string("a\0b", 3), MB_ERR_INVALID_CHARS, &got, &error) && got == Letters{ 'a', 0, 'b' }, "a zero inside, with the count given: a letter like the rest");
	Check(Wide("ab", 0, &got, &error, -1) && got == Letters{ 'a', 'b', 0 }, "count -1 takes the text to its end and the end with it");

	// the hostile ways (each: refused with the flag; one U+FFFD for each bad stretch without it)
	Row("overlong slash C0 AF", "\xC0\xAF", { 0xFFFD, 0xFFFD });
	Row("overlong C1 BF", "\xC1\xBF", { 0xFFFD, 0xFFFD });
	Row("overlong slash E0 80 AF", "\xE0\x80\xAF", { 0xFFFD, 0xFFFD, 0xFFFD });
	Row("overlong slash F0 80 80 AF", "\xF0\x80\x80\xAF", { 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD });
	Row("overlong in a name: ..%C0%AF", "..\xC0\xAF" "x", { '.', '.', 0xFFFD, 0xFFFD, 'x' });
	Row("surrogate ED A0 80", "\xED\xA0\x80", { 0xFFFD, 0xFFFD, 0xFFFD });
	Row("surrogate ED BF BF", "\xED\xBF\xBF", { 0xFFFD, 0xFFFD, 0xFFFD });
	Row("above U+10FFFF F4 90 80 80", "\xF4\x90\x80\x80", { 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD });
	Row("F5 80 80 80", "\xF5\x80\x80\x80", { 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD });
	Row("FF", "\xFF", { 0xFFFD });
	Row("FE and FF in a name", "a\xFE" "b\xFF" "c", { 'a', 0xFFFD, 'b', 0xFFFD, 'c' });
	Row("a stray continuation byte 80", "\x80", { 0xFFFD });
	Row("a stray continuation byte after text", "a\xBF" "b", { 'a', 0xFFFD, 'b' });
	Row("two stray continuation bytes", "\x80\xBF", { 0xFFFD, 0xFFFD });
	Row("a two-byte letter cut short at the end", "a\xC3", { 'a', 0xFFFD });
	Row("a three-byte letter cut short at the end", "a\xE2\x82", { 'a', 0xFFFD });
	Row("a four-byte letter cut short at the end", "\xF0\x9F\x98", { 0xFFFD });
	Row("a letter cut short by an ASCII byte", "\xC3\x28", { 0xFFFD, '(' });
	Row("a three-byte letter cut short by ASCII", "\xE2\x82" "(", { 0xFFFD, '(' });
	Row("a good letter after a bad one", "\xC0\xC3\xA9", { 0xFFFD, 0xE9 });

	// a letter cut short by the COUNT given, not by the text's end (the bytes after it are good and must not be taken in)
	Check(!Wide(std::string("a\xE2\x82\xAC"), MB_ERR_INVALID_CHARS, &got, &error, 3) && error == (DWORD)ERROR_NO_UNICODE_TRANSLATION, "a three-byte letter whose last byte lies past the count: refused with the flag");
	Check(Wide(std::string("a\xE2\x82\xAC"), 0, &got, &error, 3) && got == Letters{ 'a', 0xFFFD }, "and one U+FFFD without it, the byte past the count never read");

	// the sizes
	WCHAR room[8];
	WCHAR canary[8];

	for (int i = 0; i < 8; i++)
	{
		room[i] = canary[i] = (WCHAR)0x5A5A;
	}

	SetLastError(0);
	Check(MultiByteToWideChar(CP_UTF8, 0, "abcd", 4, room, 3) == 0 && GetLastError() == (DWORD)ERROR_INSUFFICIENT_BUFFER && memcmp(room, canary, sizeof(room)) == 0,
		"a room of 3 for 4 letters: 0, ERROR_INSUFFICIENT_BUFFER, and not a letter written");
	Check(MultiByteToWideChar(CP_UTF8, 0, "abcd", 4, room, 4) == 4 && room[3] == 'd' && room[4] == (WCHAR)0x5A5A, "a room of exactly 4 holds the 4");
	SetLastError(0);
	Check(MultiByteToWideChar(CP_UTF8, 0, nullptr, 4, room, 8) == 0 && GetLastError() == (DWORD)ERROR_INVALID_PARAMETER, "no text: 0 and ERROR_INVALID_PARAMETER");
	SetLastError(0);
	Check(MultiByteToWideChar(CP_UTF8, 0, "abc", 0, room, 8) == 0 && GetLastError() == (DWORD)ERROR_INVALID_PARAMETER, "a count of 0: 0 and ERROR_INVALID_PARAMETER");
	SetLastError(0);
	Check(MultiByteToWideChar(CP_UTF8, 0, "abc", 3, room, -1) == 0 && GetLastError() == (DWORD)ERROR_INVALID_PARAMETER, "a room of -1: 0 and ERROR_INVALID_PARAMETER");
	SetLastError(0);
	Check(MultiByteToWideChar(CP_UTF8, 0, "abc", -5, room, 8) == 0 && GetLastError() == (DWORD)ERROR_INVALID_PARAMETER, "a count of -5: 0 and ERROR_INVALID_PARAMETER");

	// the size asked for and the letters given agree on every hostile text (a caller that asks, then fills, never writes past what it made room for)
	const char *const hostile[] = { "\xC0\xAF", "\xE0\x80\xAF", "\xED\xA0\x80", "\xF4\x90\x80\x80", "a\xE2\x82", "\xFF\xFE", "\x80\x80\x80", "\xF0\x9F\x98\x80\xF0\x9F", "\xC3\xA9\xC3" };

	for (const char *text : hostile)
	{
		Letters letters;

		Check(Wide(text, 0, &letters, &error) && (letters.empty() || letters[0] != 0xDEAD0000ul), std::string("the size asked and the letters given agree for ") + Show(Letters(1, (unsigned char)text[0])));
	}
}

static std::string Narrow(const std::vector<WCHAR> &wide, DWORD flags, DWORD *error, bool *usedDefault, int count = -2, bool *taken = nullptr)
{
	int const given = count == -2 ? (int)wide.size() : count;
	BOOL used = FALSE;

	SetLastError(0);

	int const need = WideCharToMultiByte(CP_UTF8, flags, wide.data(), given, nullptr, 0, nullptr, usedDefault ? &used : nullptr);

	*error = GetLastError();

	if (taken)
	{
		*taken = need > 0;
	}

	if (need <= 0)
	{
		return std::string();
	}

	std::string bytes((size_t)need + 2, '\x5A');
	int const got = WideCharToMultiByte(CP_UTF8, flags, wide.data(), given, &bytes[0], need, nullptr, usedDefault ? &used : nullptr);

	if (usedDefault)
	{
		*usedDefault = used != FALSE;
	}

	if (got != need || bytes[(size_t)need] != '\x5A')
	{
		return "(the size said and the bytes given disagree)";
	}

	bytes.resize((size_t)need);
	return bytes;
}

static std::string Hex(const std::string &bytes)
{
	std::string text;
	char piece[8];

	for (unsigned char byte : bytes)
	{
		snprintf(piece, sizeof(piece), "%s%02X", text.empty() ? "" : " ", byte);
		text += piece;
	}

	return "[" + text + "]";
}

static void WideRow(const char *name, const std::vector<WCHAR> &wide)
{
	DWORD error = 0;
	bool taken = true;
	bool used = false;

	Narrow(wide, WC_ERR_INVALID_CHARS, &error, nullptr, -2, &taken);
	Check(!taken && error == (DWORD)ERROR_NO_UNICODE_TRANSLATION, std::string(name) + ": WC_ERR_INVALID_CHARS refuses it with ERROR_NO_UNICODE_TRANSLATION (error " + std::to_string((unsigned long long)error) + ")");

	std::string const loose = Narrow(wide, 0, &error, &used);

	bool replaced = false;

	for (size_t i = 0; i + 2 < loose.size() + 0 && !replaced; i++)
	{
		replaced = loose.compare(i, 3, "\xEF\xBF\xBD") == 0;
	}

	Check(replaced, std::string(name) + ": without the flag a bad letter becomes U+FFFD (got " + Hex(loose) + ")");
	Check(used, std::string(name) + ": a given *usedDefault says TRUE");
}

static void TestWideToBytes()
{
	DWORD error = 0;
	bool used = false;

	// the good ways: the shortest way of writing each letter, and back
	unsigned long const edges[] = { 0x01, 0x7F, 0x80, 0x7FF, 0x800, 0xD7FF, 0xE000, 0xFFFD, 0xFFFF, 0x10000, 0x10FFFF };

	for (unsigned long letter : edges)
	{
		std::vector<WCHAR> one(1, (WCHAR)letter);
		std::string const bytes = Narrow(one, WC_ERR_INVALID_CHARS, &error, nullptr);
		Letters back;
		DWORD backError = 0;
		char name[48];

		snprintf(name, sizeof(name), "U+%04lX written and read back", letter);
		Check(Wide(bytes, MB_ERR_INVALID_CHARS, &back, &backError) && back == Letters{ letter }, std::string(name) + " (bytes " + Hex(bytes) + ")");
	}

	Check(Narrow(std::vector<WCHAR>{ 0x2F }, 0, &error, nullptr) == "/", "a slash is a slash");
	Check(Narrow(std::vector<WCHAR>{ 0xE9 }, 0, &error, nullptr) == "\xC3\xA9", "U+00E9 is C3 A9");
	Check(Narrow(std::vector<WCHAR>{ 0x20AC }, 0, &error, nullptr) == "\xE2\x82\xAC", "U+20AC is E2 82 AC");
	Check(Narrow(std::vector<WCHAR>{ 0x10000 }, 0, &error, nullptr) == "\xF0\x90\x80\x80", "U+10000 is F0 90 80 80");
	Check(Narrow(std::vector<WCHAR>{ 'a', 0, 'b' }, 0, &error, nullptr, 3) == std::string("a\0b", 3), "a zero inside, with the count given: three bytes, not one");
	Check(Narrow(std::vector<WCHAR>{ 'a', 'b', 0 }, 0, &error, nullptr, -1) == std::string("ab\0", 3), "count -1 takes the text to its end and the end with it");
	Check(Narrow(std::vector<WCHAR>{ 'a', 'b' }, WC_NO_BEST_FIT_CHARS, &error, &used) == "ab" && !used, "the Windows flag WC_NO_BEST_FIT_CHARS is accepted and changes nothing for good text");

	// the hostile ways
	WideRow("a lone high surrogate D800", std::vector<WCHAR>{ 'a', (WCHAR)0xD800, 'b' });
	WideRow("a lone low surrogate DFFF", std::vector<WCHAR>{ (WCHAR)0xDFFF });
	WideRow("a pair of surrogates as two letters (D83D DE00)", std::vector<WCHAR>{ (WCHAR)0xD83D, (WCHAR)0xDE00 });
	WideRow("a letter above U+10FFFF (110000)", std::vector<WCHAR>{ (WCHAR)0x110000 });
	WideRow("the largest letter FFFFFFFF", std::vector<WCHAR>{ (WCHAR)0xFFFFFFFFu });

	// the sizes
	char room[8];
	char canary[8];

	memset(room, 'Z', sizeof(room));
	memcpy(canary, room, sizeof(room));
	SetLastError(0);

	std::vector<WCHAR> const four{ 'a', 'b', 'c', 'd' };

	Check(WideCharToMultiByte(CP_UTF8, 0, four.data(), 4, room, 3, nullptr, nullptr) == 0 && GetLastError() == (DWORD)ERROR_INSUFFICIENT_BUFFER && memcmp(room, canary, sizeof(room)) == 0,
		"a room of 3 for 4 bytes: 0, ERROR_INSUFFICIENT_BUFFER, and not a byte written");
	Check(WideCharToMultiByte(CP_UTF8, 0, four.data(), 4, room, 4, nullptr, nullptr) == 4 && memcmp(room, "abcd", 4) == 0 && room[4] == 'Z', "a room of exactly 4 holds the 4");
	SetLastError(0);
	Check(WideCharToMultiByte(CP_UTF8, 0, nullptr, 4, room, 8, nullptr, nullptr) == 0 && GetLastError() == (DWORD)ERROR_INVALID_PARAMETER, "no text: 0 and ERROR_INVALID_PARAMETER");
	SetLastError(0);
	Check(WideCharToMultiByte(CP_UTF8, 0, four.data(), 0, room, 8, nullptr, nullptr) == 0 && GetLastError() == (DWORD)ERROR_INVALID_PARAMETER, "a count of 0: 0 and ERROR_INVALID_PARAMETER");
	SetLastError(0);
	Check(WideCharToMultiByte(CP_UTF8, 0, four.data(), 4, room, -1, nullptr, nullptr) == 0 && GetLastError() == (DWORD)ERROR_INVALID_PARAMETER, "a room of -1: 0 and ERROR_INVALID_PARAMETER");
}

// ---- the file calls made with a wide name that has a letter that is none (a surrogate): they FAIL, with ERROR_NO_UNICODE_TRANSLATION, and never go on with the name U+FFFD would make of it
static bool Exists(const std::string &path)
{
	struct stat about;

	return lstat(path.c_str(), &about) == 0;
}

static std::vector<WCHAR> WidePath(const std::string &folder, const char *name, WCHAR badLetter)
{
	std::vector<WCHAR> wide;

	for (char c : folder)
	{
		wide.push_back((WCHAR)(unsigned char)c);
	}

	wide.push_back('/');

	for (const char *c = name; *c; c++)
	{
		wide.push_back(*c == '?' ? badLetter : (WCHAR)(unsigned char)*c);   // a "?" in the name is the place of the bad letter
	}

	wide.push_back(0);
	return wide;
}

static void TestBadNamesOpenNothing()
{
	char pattern[] = "utf8-names-XXXXXX";

	if (mkdtemp(pattern) == nullptr)
	{
		Check(false, "a folder to work in could not be made");
		return;
	}

	char full[4096];

	if (realpath(pattern, full) == nullptr)
	{
		Check(false, "the folder's own name could not be read");
		return;
	}

	std::string const folder = full;
	std::string const replaced = folder + "/a\xEF\xBF\xBD" "b";   // the name a bad letter would turn into if the call went on with U+FFFD
	WCHAR const surrogate = (WCHAR)0xD800;

	// the name with U+FFFD in it, a good letter, is a name like any other (the control: the calls below can succeed)
	FILE *const made = fopen(replaced.c_str(), "wb");

	if (made == nullptr)
	{
		Check(false, "the control file named with U+FFFD could not be made (" + std::string(strerror(errno)) + "), so the rows that need it are not tried");
		rmdir(folder.c_str());
		return;
	}

	fputs("x", made);
	fclose(made);

	std::vector<WCHAR> const good = WidePath(folder, "a?b", (WCHAR)0xFFFD);
	std::vector<WCHAR> const bad = WidePath(folder, "a?b", surrogate);

	Check(GetFileAttributesW(good.data()) != INVALID_FILE_ATTRIBUTES, "the control: a name with a real U+FFFD is found");

	SetLastError(0);
	Check(GetFileAttributesW(bad.data()) == INVALID_FILE_ATTRIBUTES && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION, "GetFileAttributesW of a name with a surrogate: invalid, ERROR_NO_UNICODE_TRANSLATION, not the U+FFFD file");

	WIN32_FILE_ATTRIBUTE_DATA data;

	memset(&data, 0, sizeof(data));
	Check(GetFileAttributesExW(good.data(), GetFileExInfoStandard, &data) != FALSE, "the control: GetFileAttributesExW of the real U+FFFD name works");
	SetLastError(0);
	Check(GetFileAttributesExW(bad.data(), GetFileExInfoStandard, &data) == FALSE && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION, "GetFileAttributesExW of a name with a surrogate: FALSE, ERROR_NO_UNICODE_TRANSLATION");

	SetLastError(0);
	HANDLE const opened = CreateFileW(bad.data(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);

	Check(opened == INVALID_HANDLE_VALUE && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION, "CreateFileW of a name with a surrogate: INVALID_HANDLE_VALUE, ERROR_NO_UNICODE_TRANSLATION");

	// ... and it did not truncate the U+FFFD file (CREATE_ALWAYS would have): its byte is still there
	struct stat about;

	Check(stat(replaced.c_str(), &about) == 0 && about.st_size == 1, "and the U+FFFD file was not opened and cut");

	std::vector<WCHAR> const target = WidePath(folder, "moved", (WCHAR)'m');

	SetLastError(0);
	Check(MoveFileExW(bad.data(), target.data(), 0) == FALSE && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION && Exists(replaced) && !Exists(folder + "/moved"), "MoveFileExW from a name with a surrogate: FALSE, nothing moved");

	std::vector<WCHAR> const other = WidePath(folder, "b?", surrogate);

	SetLastError(0);
	Check(MoveFileExW(good.data(), other.data(), 0) == FALSE && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION && Exists(replaced), "MoveFileExW to a name with a surrogate: FALSE, nothing moved");

	SetLastError(0);
	Check(DeleteFileW(bad.data()) == FALSE && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION && Exists(replaced), "DeleteFileW of a name with a surrogate: FALSE, the U+FFFD file stays");

	std::vector<WCHAR> const newFolder = WidePath(folder, "new?dir", surrogate);

	SetLastError(0);
	Check(CreateDirectoryW(newFolder.data(), nullptr) == FALSE && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION && !Exists(folder + "/new\xEF\xBF\xBD" "dir"), "CreateDirectoryW with a surrogate in the name: FALSE, no folder made");

	// SetCurrentDirectoryW: a folder named with U+FFFD exists; the call with a surrogate must not go into it
	std::string const replacedFolder = folder + "/d\xEF\xBF\xBD";

	mkdir(replacedFolder.c_str(), 0700);

	char before[4096] = "";

	getcwd(before, sizeof(before));

	std::vector<WCHAR> const goTo = WidePath(folder, "d?", surrogate);

	SetLastError(0);

	BOOL const went = SetCurrentDirectoryW(goTo.data());
	char after[4096] = "";

	getcwd(after, sizeof(after));
	Check(went == FALSE && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION && strcmp(before, after) == 0, "SetCurrentDirectoryW with a surrogate in the name: FALSE, the folder is the same");

	ULARGE_INTEGER freeBytes, totalBytes, available;

	SetLastError(0);
	Check(GetDiskFreeSpaceExW(goTo.data(), &available, &totalBytes, &freeBytes) == FALSE && GetLastError() == (DWORD)ERROR_NO_UNICODE_TRANSLATION, "GetDiskFreeSpaceExW with a surrogate in the name: FALSE");
	Check(GetDiskFreeSpaceExW(nullptr, &available, &totalBytes, &freeBytes) != FALSE, "the control: with no name, the folder it runs in is asked");

	unlink(replaced.c_str());
	rmdir(replacedFolder.c_str());
	rmdir(folder.c_str());
}

int main()
{
	TestBytesToWide();
	TestWideToBytes();
	TestBadNamesOpenNothing();
	printf("%d ok, %d failed\n", checksRun - checksFailed, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
