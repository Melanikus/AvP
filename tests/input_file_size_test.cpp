// The test for the most bytes a file the game reads may hold (avpx/engine/files/input_file_size.h). Written 2026-12-18 for the AvP port (Windows x64,
// AvP #471).
//
// THE BUG. Much of the game's reading keeps a file's size, or a place in it, in an int. On the 64-bit build a file of more than 2147483647
// bytes can be held in memory, and its size then turns negative or wraps round in those ints. And FileStream::GetFileSize, which gives only
// the low 32 bits of a size, read a file of 4 GB and 100 bytes as 100 bytes long.
//
// WHAT IT TESTS
//
//   1. InputFile_WhyNotReadable at its edges: files of 0, 1 and 2147483647 bytes can be read; 2147483648, 4294967295, 4294967296 and the
//      most a 64-bit number holds can't, nor one whose size isn't known. A refusal names the file, its size and the most; a control
//      character in a name shows as '?', a name is cut to 260 bytes, and no name says so;
// and on real files of 2147483647 bytes, 2147483648 bytes, and 4 GB and 100 bytes (sparse: input_file_size_files.h), each opened through:
//   2. FileStream::Open, a file on its own: the first is read (and its size is all of it), the other two aren't, and the log (here a
//      stand-in that keeps its lines) says so by the file's name;
//   3. FileStream::Open, a file inside a fast file: what is asked is the size of the archive the file is in;
//   4. InputFile_SizeIsReadable on a CreateFile handle (avp_CreateFile's way) and on an fopen FILE (avp_fopen's and avp_open_userfile's);
// and, by reading the source, because utilities.cpp and ConfigFile.cpp need the whole game to run:
//   5. avp_fopen and avp_open_userfile hand the FILE they opened to read (with "r", or with "+", which reads as well as writes) to
//      OpenedIfReadable, which asks; avp_CreateFile asks of the handle it opened to read; Config_Load asks of the stream it opened, and
//      reads nothing when the answer is no;
//   6. every other way of opening a file, in all the game's source (the folders tools/game-folders.txt names for this test): each fopen
//      (and its kin), CreateFile (and its kin), standard file stream, POSIX or C library open, D3DX function that reads a file by its name,
//      and other loader handed a file's name (LoadLibrary, dlopen and the like) is in a file on the list below (kReaders), as many times as
//      the list says, with why its size is safe. A new one fails the test, by the file's name, until it goes through a door or is listed
//      with its own bound (input_file_size.h, THE OTHER WAYS IN). A name is counted wherever the code writes it, called or not (a #define
//      or a pointer to it opens a file too), and in a string that holds just that name (one fetched with GetProcAddress or dlsym). The code
//      is read as the compiler reads it: a line that ends in a backslash goes on to the next, and a comment stands between two words as a
//      space. Every file of those folders is read, whatever its ending, but for the few kinds that aren't code (kNotCode); one that isn't
//      plain text (a zero byte, or UTF-16's mark) fails, as its names can't be read. The rows that say a file only writes, or only sees
//      whether a file is there, have that checked too, in the code's own words.
//      WHAT IT DOESN'T SEE: a name made while the game runs, or pasted together by the preprocessor (##); a file opened some other way than
//      by a name on its lists (a handle reopened or handed over, ReadFile or MapViewOfFile on a handle from elsewhere); and code outside
//      the folders tools/game-folders.txt names for it (the game's own, and the libraries' source folders under dependencies/).
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with avpx/engine/files/FileStream.cpp, with the settings in tests/input_file_size_test.args. Run it from the top of the
// repository: the source it reads is found from there, and its three files are made there and taken away at its end.
//
// RED FIRST: with FileStream.cpp as it was before the cap (no InputFile_SizeIsReadable in Open), the opens of the two files too big in
// check 2 and the archive in check 3 are let through; and with utilities.cpp and ConfigFile.cpp as they were, check 5 fails. With
// avpx/renderer/direct3d9/d3_func.cpp as it was before 2026-12-18's change (the console's font and a changed shader read by D3DX, by name), check 6 fails and
// names it.
//
// Modified 2026-12-18 for the AvP port, for the folder move: part 6 no longer names the game's folders itself. It reads the lines of
// tools/game-folders.txt that name it, input-file-size, the one list of where the game's code is, which the move wrote for every check.
//
// Modified 2026-12-18 for the AvP port, the review of PR #477's fixes: part 6 counts more of each kind (fopen64, _open, openat,
// basic_ifstream, OpenFile and their like) and a new kind, the other loaders handed a name; a name wherever it is written, and in a string
// of its own; the code read as the compiler reads it; every file read, whatever its ending; and the words of the rows that say a file only
// writes, or only looks, checked.
//
// Modified 2026-12-18 for the AvP port: part 5 also checks that avp_fopen and avp_open_userfile ask the size of a file they open with "+"
// (it reads as well as writes); before this change they didn't, and that check fails on utilities.cpp as it was.
//
// Modified 2026-12-18 for the AvP port: part 6 reads the libraries' source folders under dependencies/ as well (tools/game-folders.txt
// names them for it), with their rows: the film decoders, which refuse a file too big themselves.

#include "FileStream.h"
#include "FastFile.h"
#include "input_file_size.h"
#include "input_file_size_files.h"

#include <stdint.h>
#include <stdio.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

// ---- The game's log, here: FileStream.cpp says in it why a file isn't read. The lines are kept, so a check can see what it said.

static std::vector<std::string> logLines;

void LogString(const std::string &logString)
{
	logLines.push_back(logString);
}

// Whether the log has had one line since it was emptied, holding every one of the words given
static bool LoggedOnce(const std::string &a, const std::string &b)
{
	return logLines.size() == 1 && logLines[0].find(a) != std::string::npos && logLines[0].find(b) != std::string::npos;
}

// ---- The fast files, here: one archive, the big file the test names, holding one file. The checks with a file on its own never ask.

static std::string archiveName;
static FastFileHandle packedFile;

FastFileHandle *FF_Find(const std::string &fileName)
{
	if (fileName != "packed/inside.wav" || archiveName.empty())
	{
		return 0;
	}

	packedFile.fastFileIndex = 0;
	packedFile.fileOffset = 100;
	packedFile.fileSize = 10;
	packedFile.fileName = fileName;
	return &packedFile;
}

const std::string &FF_GetFastFileName(int32_t)
{
	return archiveName;
}

// ---- 1. The answer at its edges

static void TestTheAnswer()
{
	printf("1. which sizes can be read, and what the log says of one that can't\n");

	Check(InputFile_WhyNotReadable("a.rif", true, 0).empty(), "a file of 0 bytes can be read");
	Check(InputFile_WhyNotReadable("a.rif", true, 1).empty(), "a file of 1 byte can be read");
	Check(InputFile_WhyNotReadable("a.rif", true, 2147483647ULL).empty(), "a file of 2147483647 bytes, the most, can be read");

	const uint64_t tooMany[] = { 2147483648ULL, 4294967295ULL, 4294967296ULL, UINT64_MAX };

	for (uint64_t bytes : tooMany)
	{
		Check(!InputFile_WhyNotReadable("a.rif", true, bytes).empty(), "a file of " + std::to_string(bytes) + " bytes can't");
	}

	Check(!InputFile_WhyNotReadable("a.rif", false, 0).empty(), "nor one whose size the system won't say (and then the size given means nothing)");

	const std::string said = InputFile_WhyNotReadable("avp_rifs/Custom/Big.rif", true, 2147483648ULL);
	Check(said == "The file avp_rifs/Custom/Big.rif wasn't read: it holds 2147483648 bytes, and the game reads no file of more than 2147483647",
		"the log names the file, its size and the most: " + said);

	const std::string unknown = InputFile_WhyNotReadable("x.ffl", false, 0);
	Check(unknown.find("x.ffl") != std::string::npos && unknown.find("wouldn't say") != std::string::npos,
		"and, for a size not known, names the file and says so: " + unknown);

	const std::string hostile = InputFile_WhyNotReadable("bad\nname\x01\x7f.rif", true, 4294967296ULL);
	Check(hostile.find("bad?name??.rif") != std::string::npos && hostile.find('\n') == std::string::npos,
		"a control character in a name shows as '?', so a name can't break the log's lines");

	const std::string longName(300, 'n');
	const std::string cut = InputFile_WhyNotReadable(longName.c_str(), true, 4294967296ULL);
	Check(cut.find(std::string(260, 'n')) != std::string::npos && cut.find(std::string(261, 'n')) == std::string::npos,
		"a name is shown at most 260 bytes long");

	Check(InputFile_WhyNotReadable(NULL, true, 4294967296ULL).find("(no name)") != std::string::npos, "and no name says so");
}

// ---- 2. FileStream, a file on its own

static void TestFileStream(const BigFiles &files)
{
	printf("2. FileStream::Open reads a file of the most bytes, and not one more\n");

	{
		logLines.clear();
		FileStream stream;
		const bool opened = files.made && stream.Open(files.most, FileStream::FileRead);
		Check(opened, "a file of 2147483647 bytes is opened");
		Check(opened && stream.GetFileSize() == 2147483647u, "and its size is all of it");
		Check(logLines.empty(), "and the log says nothing");
	}

	{
		logLines.clear();
		FileStream stream;
		Check(files.made && !stream.Open(files.oneTooMany, FileStream::FileRead), "a file of 2147483648 bytes isn't opened");
		Check(!stream.IsGood(), "and the stream reads nothing");
		Check(LoggedOnce(files.oneTooMany, "2147483648 bytes"), "and the log says so once, by its name and size");
	}

	{
		logLines.clear();
		FileStream stream;
		Check(files.made && !stream.Open(files.fourGigabytes, FileStream::FileRead),
			"a file of 4 GB and 100 bytes isn't opened (GetFileSize, which gives the low 32 bits, would have said 100)");
		Check(LoggedOnce(files.fourGigabytes, "4294967396 bytes"), "and the log says so by its name and whole size");
	}

	{
		FileStream stream;
		const bool written = stream.Open("input_file_size_test_written.tmp", FileStream::FileWrite);
		Check(written, "a file opened to be written isn't asked: it is the game's own output");
		stream.Close();
		RemoveFile("input_file_size_test_written.tmp");
	}
}

// ---- 3. FileStream, a file inside a fast file

static void TestFastFile(const BigFiles &files)
{
	printf("3. a file inside a fast file: the archive's size is what is asked\n");

	archiveName = files.most;
	{
		logLines.clear();
		FileStream stream;
		Check(files.made && stream.Open("packed/inside.wav", FileStream::FileRead), "a file inside an archive of 2147483647 bytes is opened");
		Check(stream.GetFileSize() == 10, "and its size is its own, 10 bytes");
	}

	archiveName = files.oneTooMany;
	{
		logLines.clear();
		FileStream stream;
		Check(files.made && !stream.Open("packed/inside.wav", FileStream::FileRead),
			"a file of 10 bytes inside an archive of 2147483648 isn't, as the places in an archive are counted in 32 bits");
		Check(LoggedOnce(files.oneTooMany, "2147483648 bytes"), "and the log names the archive");
	}

	archiveName.clear();
}

// ---- 4. A CreateFile handle and an fopen FILE

static void TestHandleAndFile(const BigFiles &files)
{
	printf("4. asked of a CreateFile handle (avp_CreateFile's way) and of an fopen FILE (avp_fopen's and avp_open_userfile's)\n");

	const std::string *const names[] = { &files.most, &files.oneTooMany, &files.fourGigabytes };

	for (const std::string *name : names)
	{
		const bool readable = name == &files.most;
		const std::string should = readable ? " can be read" : " can't";

		logLines.clear();
		HANDLE const handle = ::CreateFileA(name->c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		Check(handle != INVALID_HANDLE_VALUE && InputFile_SizeIsReadable(name->c_str(), handle) == readable, "a handle to " + *name + should);
		Check(readable ? logLines.empty() : LoggedOnce(*name, "wasn't read"), readable ? "and the log says nothing" : "and the log says so by its name");

		if (handle != INVALID_HANDLE_VALUE)
		{
			::CloseHandle(handle);
		}

		logLines.clear();
		FILE *const file = fopen(name->c_str(), "rb");
		Check(file && InputFile_SizeIsReadable(name->c_str(), file) == readable, "an fopen FILE of " + *name + should);
		Check(readable ? logLines.empty() : LoggedOnce(*name, "wasn't read"), readable ? "and the log says nothing" : "and the log says so by its name");

		if (file)
		{
			fclose(file);
		}
	}
}

// ---- Where the game's code is (added 2026-12-18 for the AvP port, for the folder move)
//
// Part 6 reads the game's code where tools/game-folders.txt says it is: the lines that name this test, input-file-size. The folder move
// wrote that file for every check that reads the game by folder, so this test's reading moves with theirs. The file's own first lines say
// how a line is written: a folder (or one single file), a tab, then the names of the checks that read it, with one space between them. The
// file is input to this test, so a line is read only when it is plainly that, and its path plainly a path inside the repository: parts of
// letters, digits, _ . and -, each starting with a letter, a digit or _, split by single /. Any other line is refused, and named in the
// test's failure, and nothing it names is ever opened.

struct GameFolders
{
	std::vector<std::string> entries;   // the folders and single files of this test, as the file names them
	std::string refused;                // each line refused, with its number
	int refusedLines = 0;
};

static bool IsPlainPath(const std::string &path)
{
	bool partStarts = true;

	for (char c : path)
	{
		const bool letterDigitOrLine = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';

		if (c == '/' && !partStarts)
		{
			partStarts = true;
		}
		else if (letterDigitOrLine || (!partStarts && (c == '.' || c == '-')))
		{
			partStarts = false;
		}
		else
		{
			return false;
		}
	}

	return !path.empty() && !partStarts;
}

static GameFolders GameFoldersOfThisTest(const std::string &list)
{
	GameFolders folders;
	std::istringstream lines(list);
	std::string line;
	int number = 0;

	while (std::getline(lines, line))
	{
		number++;

		if (line.empty() || line[0] == '#')
		{
			continue;
		}

		// The columns, split at each tab, and the names in the second, split at each space
		std::vector<std::string> columns(1);

		for (char c : line)
		{
			if (c == '\t')
			{
				columns.emplace_back();
			}
			else
			{
				columns.back() += c;
			}
		}

		if (columns.size() != 2 || !IsPlainPath(columns[0]))
		{
			folders.refused += "\n    line " + std::to_string(number) + ": " + line;
			folders.refusedLines++;
			continue;
		}

		bool mine = false;
		std::string name;

		for (char c : columns[1] + " ")
		{
			if (c != ' ')
			{
				name += c;
				continue;
			}

			mine = mine || name == "input-file-size";
			name.clear();
		}

		if (mine)
		{
			folders.entries.push_back(columns[0]);
		}
	}

	return folders;
}

// ---- 5. The doors that need the whole game, read as source

static std::string ReadSource(const char *name)
{
	std::ifstream file(name, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string plain;

	for (char letter : all.str())
	{
		if (letter != '\r')
		{
			plain += letter;
		}
	}

	return plain;
}

static size_t Count(const std::string &text, const std::string &words)
{
	size_t found = 0;

	for (size_t at = text.find(words); at != std::string::npos; at = text.find(words, at + 1))
	{
		found++;
	}

	return found;
}

// The text of a function, from its first line to the "}" that closes it at the start of a line
static std::string FunctionBody(const std::string &source, const std::string &firstLine)
{
	const size_t at = source.find(firstLine + "\n{");
	const size_t end = at == std::string::npos ? std::string::npos : source.find("\n}", at);
	return end == std::string::npos ? std::string() : source.substr(at, end - at);
}

static void TestTheOtherDoors()
{
	printf("5. utilities.cpp's three doors and the settings file ask before they read\n");

	const std::string utilities = ReadSource("avpx/engine/files/utilities.cpp");
	Check(!utilities.empty(), "avpx/engine/files/utilities.cpp is read (the test runs from the top of the repository)");

	const std::string userFile = FunctionBody(utilities, "FILE *avp_open_userfile(const char *fileName, const char *mode)");
	const std::string fopenDoor = FunctionBody(utilities, "FILE *avp_fopen(const char *fileName, const char *mode)");
	const std::string createDoor = FunctionBody(utilities, "HANDLE avp_CreateFile(LPCTSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile)");
	const std::string opened = FunctionBody(utilities, "static FILE *OpenedIfReadable(FILE *file, const std::string &name)");

	Check(Count(userFile, "return OpenedIfReadable(fopen(spelled.c_str(), mode), spelled);") == 1 && Count(userFile, "return fopen(spelled") == 0,
		"avp_open_userfile gives back a FILE opened to read only through OpenedIfReadable");
	Check(Count(fopenDoor, "return OpenedIfReadable(fopen(spelled.c_str(), mode), spelled);") == 1 && Count(fopenDoor, "return fopen(spelled") == 0,
		"and so does avp_fopen");
	Check(Count(userFile, "FILE *const file = PlainWrite_FOpen(finalPath, mode);") == 1 &&
		Count(userFile, "return strchr(mode, '+') ? OpenedIfReadable(file, finalPath) : file;") == 1 && Count(userFile, "return PlainWrite_FOpen(") == 0,
		"avp_open_userfile hands a FILE it opened with \"+\" (which reads as well as writes) to OpenedIfReadable too");
	Check(Count(fopenDoor, "FILE *const file = PlainWrite_FOpen(finalPath, mode);") == 1 &&
		Count(fopenDoor, "return strchr(mode, '+') ? OpenedIfReadable(file, finalPath) : file;") == 1 && Count(fopenDoor, "return PlainWrite_FOpen(") == 0,
		"and so does avp_fopen");
	Check(Count(opened, "!InputFile_SizeIsReadable(name.c_str(), file)") == 1 && Count(opened, "fclose(file);") == 1 && Count(opened, "return NULL;") == 1,
		"OpenedIfReadable asks, and closes a file that can't be read and gives back NULL");
	Check(Count(createDoor, "!InputFile_SizeIsReadable(lpFileName, file)") == 1 && Count(createDoor, "return CreateFile(lpFileName") == 0 &&
		Count(createDoor, "CloseHandle(file);") == 1 && Count(createDoor, "return INVALID_HANDLE_VALUE;") == 1,
		"avp_CreateFile asks of the handle it opened to read, and closes one that can't be read and gives back INVALID_HANDLE_VALUE");

	const std::string config = ReadSource("avpx/engine/files/ConfigFile.cpp");
	const std::string load = FunctionBody(config, "bool Config_Load()");
	const size_t asks = load.find("if (!InputFile_SizeIsReadable(filePath.c_str(), size >= 0, size >= 0 ? (uint64_t)size : 0))");
	const size_t reads = load.find("while (getline(file, tempLine))");
	Check(asks != std::string::npos && reads != std::string::npos && asks < reads, "Config_Load asks of the stream it opened before it reads a line");
	const size_t refuses = asks == std::string::npos ? std::string::npos : load.find("return false;", asks);
	Check(refuses != std::string::npos && reads != std::string::npos && refuses < reads, "and gives back false, reading nothing, when the answer is no");
}

// ---- 6. Every other reader, read as source

// How many times one file of the game's source names each way of opening a file that isn't a door
struct ReaderCounts
{
	int fopens;        // fopen and its kin (kFopens, below)
	int createFiles;   // CreateFile and its kin (kCreateFiles)
	int streams;       // a standard stream that may read a file (kStreams): a type, or its ::in and ::binary
	int d3dxFiles;     // a D3DX function that reads a file by its name (D3DX...FromFile..., not ...InMemory...)
	int opens;         // open called on its own (POSIX's, not a stream's .open or ->open), and its kin (kOpens)
	int loaders;       // another loader handed a file's name (kLoaders, GetPrivateProfile..., D3DXLoad...FromX...)
	int rawStrings;    // R"(...)" strings, which this check can't read past: a file that holds one fails until the check is taught them
};

// The names of each kind. Each is counted wherever the code writes it, called or not, and in a string that holds just that name. open
// itself, a common word, is counted only when it is called on its own, and never in a string (a relay's list has an "open" field).
static const char *const kFopens[] = { "fopen", "_wfopen", "fopen_s", "_wfopen_s", "_fsopen", "_wfsopen", "freopen", "_wfreopen", "freopen_s",
	"_wfreopen_s", "fopen64", "freopen64", "_tfopen", "_tfopen_s", "_tfsopen", "_tfreopen", "_tfreopen_s", "fdopen", "_fdopen", "_wfdopen", "_tfdopen" };
static const char *const kCreateFiles[] = { "CreateFile", "CreateFileA", "CreateFileW", "CreateFile2", "CreateFile3", "CreateFileTransacted",
	"CreateFileTransactedA", "CreateFileTransactedW", "OpenFile", "_lopen", "_lcreat", "NtCreateFile", "NtOpenFile", "ZwCreateFile", "ZwOpenFile",
	"PosixShim_CreateFileA", "PosixShim_CreateFileW" };
static const char *const kStreams[] = { "ifstream", "wifstream", "fstream", "wfstream", "basic_ifstream", "basic_fstream", "filebuf", "wfilebuf",
	"basic_filebuf" };
static const char *const kOpens[] = { "_open", "_wopen", "_sopen", "_wsopen", "_sopen_s", "_wsopen_s", "_topen", "_tsopen", "_tsopen_s", "open64",
	"openat", "openat64" };
static const char *const kLoaders[] = { "LoadLibrary", "LoadLibraryA", "LoadLibraryW", "LoadLibraryEx", "LoadLibraryExA", "LoadLibraryExW",
	"LoadPackagedLibrary", "LoadImage", "LoadImageA", "LoadImageW", "dlopen", "D3DCompileFromFile", "D3DReadFileToBlob", "D3DXF_FILELOAD_FROMFILE",
	"mmioOpen", "mmioOpenA", "mmioOpenW", "AddFontResource", "AddFontResourceA", "AddFontResourceW", "AddFontResourceEx", "AddFontResourceExA",
	"AddFontResourceExW", "SHCreateStreamOnFile", "SHCreateStreamOnFileA", "SHCreateStreamOnFileW", "SHCreateStreamOnFileEx", "URLDownloadToFile",
	"URLDownloadToFileA", "URLDownloadToFileW" };

// Which count a name belongs to, or NULL when it names none of these ways (open itself is CountReaders' own: see above)
static int *CountOf(ReaderCounts *counts, const std::string &name)
{
	for (const char *kin : kFopens)
	{
		if (name == kin)
		{
			return &counts->fopens;
		}
	}

	for (const char *kin : kCreateFiles)
	{
		if (name == kin)
		{
			return &counts->createFiles;
		}
	}

	for (const char *kin : kStreams)
	{
		if (name == kin)
		{
			return &counts->streams;
		}
	}

	for (const char *kin : kOpens)
	{
		if (name == kin)
		{
			return &counts->opens;
		}
	}

	for (const char *kin : kLoaders)
	{
		if (name == kin)
		{
			return &counts->loaders;
		}
	}

	if (name.compare(0, 4, "D3DX") == 0 && name.find("FromFile") != std::string::npos && name.find("InMemory") == std::string::npos)
	{
		return &counts->d3dxFiles;
	}

	if (name.compare(0, 17, "GetPrivateProfile") == 0 || (name.compare(0, 8, "D3DXLoad") == 0 && name.find("FromX") != std::string::npos))
	{
		return &counts->loaders;
	}

	return NULL;
}

static bool SameCounts(const ReaderCounts &a, const ReaderCounts &b)
{
	return a.fopens == b.fopens && a.createFiles == b.createFiles && a.streams == b.streams && a.d3dxFiles == b.d3dxFiles && a.opens == b.opens &&
		a.loaders == b.loaders && a.rawStrings == b.rawStrings;
}

static std::string CountsText(const ReaderCounts &c)
{
	return std::to_string(c.fopens) + " fopen, " + std::to_string(c.createFiles) + " CreateFile, " + std::to_string(c.streams) + " stream, " +
		std::to_string(c.d3dxFiles) + " D3DX by name, " + std::to_string(c.opens) + " open, " + std::to_string(c.loaders) + " other loader" +
		(c.rawStrings ? ", " + std::to_string(c.rawStrings) + " raw string" : std::string());
}

// THE LIST: every file of the game's code (tools/game-folders.txt) that opens a file without a door, as of 2026-12-18, how many times, and why the size of
// what it reads is safe (input_file_size.h says the same in words). A file joins it only with its own bound.
struct Reader
{
	const char *file;   // from the top of the repository, with '/'
	ReaderCounts counts;
	const char *why;
};

static const Reader kReaders[] = {
	{ "avpx/engine/files/ConfigFile.cpp",                { 0, 0, 1, 0, 0, 0, 0 }, "the settings file: Config_Load asks InputFile_SizeIsReadable of the stream it opened (part 5)" },
	{ "avpx/engine/files/FileStream.cpp",                { 0, 2, 0, 0, 0, 0, 0 }, "FileStream::Open, a door itself (parts 2 and 3)" },
	{ "avpx/testing/hudson/hudson.cpp",                { 0, 1, 0, 0, 0, 0, 0 }, "a test run's check of a save: reads one block of a fixed size" },
	{ "avpx/game/main/winmain.cpp",         { 1, 0, 0, 0, 0, 0, 0 }, "freopen of CONOUT$, the debug console, to write to it" },
	{ "avpx/engine/core/build_identity.cpp",            { 0, 1, 0, 0, 0, 0, 0 }, "a file's sum: read in 64 KB pieces, counted in a 64-bit number" },
	{ "avpx/engine/files/level_log.cpp",                 { 0, 1, 0, 0, 0, 0, 0 }, "a file's sum: read in 64 KB pieces, counted in a 64-bit number" },
	{ "avpx/engine/files/level_log.h",                   { 0, 1, 0, 0, 0, 0, 0 }, "reads only its own first line back" },
	{ "avpx/engine/files/log_files.h",                   { 0, 3, 0, 0, 0, 0, 0 }, "opens only to write, append, or ask a file's attributes" },
	{ "avpx/testing/support/mark_files.h",                  { 0, 1, 0, 0, 0, 0, 0 }, "opens only to write, append, or ask a file's attributes" },
	{ "avpx/engine/files/plain_write.h",                 { 2, 7, 0, 0, 0, 0, 0 }, "PlainWrite_FOpen's FILE (_fdopen, fdopen) and PlainWrite_Open write (with a mode holding + they read too: the doors ask that size, part 5, and no other code asks one); PlainWrite_CopyFile reads in 64 KB pieces, counted in a 64-bit number; PlainRead_Open opens a folder only to hold it, and hands its file back unread: the caller bounds the read (ReadShaderBytes, at most kMostShaderFileBytes)" },
	{ "avpx/platform/linux/plain_write_posix.h",           { 0, 0, 0, 0, 5, 0, 0 }, "the Linux body of PlainWrite_Open: the folder's handle (O_DIRECTORY), then openat in it, to write (to read too only for a mode with +, as plain_write.h's row says); and of PlainRead_Open: the folder's handle, then openat in it (O_NOFOLLOW, O_NONBLOCK), its file handed back unread: the caller bounds the read (render_gl.cpp's ReadTheText asks its size)" },
	{ "avpx/engine/network/servers_cfg_file.cpp",          { 0, 1, 0, 0, 0, 0, 0 }, "reads at most kServersCfgMostBytes + 1 bytes" },
	{ "avpx/engine/network/servers_yes_store.cpp",         { 0, 2, 0, 0, 0, 0, 0 }, "reads at most the room its caller gives; the other makes a new file (CREATE_NEW) to write" },
	{ "avpx/engine/files/utilities.cpp",                 { 4, 2, 0, 0, 0, 0, 0 }, "avp_fopen, avp_open_userfile and avp_CreateFile, the doors themselves (part 5)" },
	{ "avpx/renderer/direct3d9/d3_func.cpp",                 { 0, 0, 6, 0, 0, 0, 0 }, "ReadShaderBytes opens through plain_write.h's PlainRead_Open, then asks the open file its size and reads at most kMostShaderFileBytes (4 MB); its two streams only see whether a file is there" },
	{ "avpx/platform/linux/include/windows_small_poc.h", { 1, 0, 0, 0, 0, 0, 0 }, "/dev/urandom, a fixed count of bytes" },
	{ "avpx/platform/linux/os_compat_posix.cpp",         { 1, 3, 0, 0, 1, 0, 0 }, "/proc/self/status a line at a time into 256 bytes; PosixShim_CreateFileA and W, and their open, are the Linux body of the doors" },
	{ "avpx/platform/linux/include/windows.h", { 0, 8, 0, 0, 0, 0, 0 }, "the #defines that make CreateFile, CreateFileA and CreateFileW the Linux shim's (os_compat_posix.cpp's PosixShim_CreateFileA and W), and their declarations: no open of its own" },
	{ "avpx/platform/linux/platform_sound_posix.cpp", { 0, 0, 0, 0, 0, 1, 0 }, "dlopen of libasound.so.2, a fixed name: the system's loader reads it, the game reads none of its bytes" },
	{ "avpx/testing/hudson/hudson_video_writer.cpp", { 0, 0, 0, 0, 0, 2, 0 }, "LoadLibraryExA of mfplat.dll and mfreadwrite.dll, fixed names, from Windows' own folder only: the system's loader reads them, the game reads none of their bytes" },
	{ "avpx/renderer/direct3d9/render_tripwire.cpp", { 0, 0, 0, 0, 0, 1, 0 }, "LoadLibraryExA of dbghelp.dll, a fixed name, from Windows' own folder only: the system's loader reads it, the game reads none of its bytes" },
	{ "dependencies/libbinkdec/include/FileStream.h", { 0, 0, 1, 0, 0, 0, 0 }, "libbinkdec's FileStream (a library that knows nothing of the game): Open refuses a file of more than 2147483647 bytes itself (BK-P24, tests/bink_file_size_test.cpp)" },
	{ "dependencies/libbinkdec/src/FileStream.cpp", { 0, 0, 2, 0, 0, 0, 0 }, "libbinkdec's FileStream (a library that knows nothing of the game): Open refuses a file of more than 2147483647 bytes itself (BK-P24, tests/bink_file_size_test.cpp)" },
	{ "dependencies/libsmackerdec/include/FileStream.h", { 0, 0, 1, 0, 0, 0, 0 }, "libsmackerdec's FileStream (a library that knows nothing of the game): Open refuses a file of more than 2147483647 bytes itself (SM-P20, tests/smacker_file_size_test.cpp)" },
	{ "dependencies/libsmackerdec/src/FileStream.cpp", { 0, 0, 2, 0, 0, 0, 0 }, "libsmackerdec's FileStream (a library that knows nothing of the game): Open refuses a file of more than 2147483647 bytes itself (SM-P20, tests/smacker_file_size_test.cpp)" },
};

static bool IsLetter(unsigned char c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool IsLetterOrDigit(unsigned char c)
{
	return IsLetter(c) || (c >= '0' && c <= '9');
}

// The source as the compiler reads it, with what isn't code taken out. First a line that ends in a backslash is joined to the next, as the
// compiler joins them before anything else ("fo\" and "pen(" on two lines are fopen( to it, and a // comment that ends in a backslash goes
// on over the next line). Then comments, "..." and '...', numbers, and #include lines each become one space, so a word inside them is never
// taken for a call, and two words a comment stood between stay two words; the other lines are kept. The text of each "..." string is put
// in *strings, when it is given (a reader fetched by its name, GetProcAddress(library, "fopen"), is counted from it). *rawStrings counts
// the R"(...)" strings, which this can't read past.
static std::string CodeOnly(const std::string &written, int *rawStrings, std::vector<std::string> *strings)
{
	std::string source;
	source.reserve(written.size());

	for (size_t at = 0; at < written.size(); at++)
	{
		if (written[at] == '\\' && at + 1 < written.size() && written[at + 1] == '\n')
		{
			at++;   // the backslash and the line's end are taken out (ReadSource has taken out every '\r')
		}
		else
		{
			source += written[at];
		}
	}

	std::string code;
	size_t i = 0;
	const size_t n = source.size();
	bool lineStart = true;

	while (i < n)
	{
		if (lineStart)
		{
			lineStart = false;
			size_t j = i;

			while (j < n && (source[j] == ' ' || source[j] == '\t'))
			{
				j++;
			}

			if (j < n && source[j] == '#')
			{
				size_t k = j + 1;

				while (k < n && (source[k] == ' ' || source[k] == '\t'))
				{
					k++;
				}

				if (source.compare(k, 7, "include") == 0)
				{
					while (i < n && source[i] != '\n')
					{
						i++;
					}

					continue;
				}
			}
		}

		const unsigned char c = (unsigned char)source[i];
		const unsigned char before = i > 0 ? (unsigned char)source[i - 1] : '\n';

		if (c == '\n')
		{
			code += '\n';
			lineStart = true;
			i++;
		}
		else if (c == '/' && i + 1 < n && source[i + 1] == '/')
		{
			while (i < n && source[i] != '\n')
			{
				i++;
			}

			code += ' ';
		}
		else if (c == '/' && i + 1 < n && source[i + 1] == '*')
		{
			code += ' ';

			for (i += 2; i < n && !(source[i] == '*' && i + 1 < n && source[i + 1] == '/'); i++)
			{
				if (source[i] == '\n')
				{
					code += '\n';
				}
			}

			i += 2;
		}
		else if (c == '"' || c == '\'')
		{
			if (c == '"')
			{
				size_t b = i;

				while (b > 0 && IsLetterOrDigit((unsigned char)source[b - 1]))
				{
					b--;
				}

				const std::string prefix = source.substr(b, i - b);

				if (prefix == "R" || prefix == "LR" || prefix == "uR" || prefix == "UR" || prefix == "u8R")
				{
					(*rawStrings)++;
				}
			}

			code += ' ';
			std::string text;

			for (i++; i < n && source[i] != (char)c && source[i] != '\n'; i++)
			{
				text += source[i];

				if (source[i] == '\\' && i + 1 < n)
				{
					i++;
					text += source[i];
				}
			}

			i++;

			if (c == '"' && strings)
			{
				strings->push_back(text);
			}
		}
		else if (c >= '0' && c <= '9' && !IsLetterOrDigit(before))
		{
			// a number, with any digit separators (1'000) in it
			while (i < n && (IsLetterOrDigit((unsigned char)source[i]) || source[i] == '.' || source[i] == '\''))
			{
				i++;
			}

			code += ' ';
		}
		else
		{
			code += (char)c;
			i++;
		}
	}

	return code;
}

// How many times the code (CodeOnly's) names each way of opening a file that isn't a door, and how many of its strings hold just one of
// those names
static ReaderCounts CountReaders(const std::string &code, int rawStrings, const std::vector<std::string> &strings)
{
	ReaderCounts counts = { 0, 0, 0, 0, 0, 0, rawStrings };

	// a string that holds just one of the names: a reader fetched by its name (GetProcAddress, dlsym)
	for (const std::string &text : strings)
	{
		int *const count = CountOf(&counts, text);

		if (count)
		{
			(*count)++;
		}
	}

	const size_t n = code.size();

	for (size_t i = 0; i < n; )
	{
		if (!IsLetter((unsigned char)code[i]))
		{
			i++;
			continue;
		}

		const size_t start = i;

		while (i < n && IsLetterOrDigit((unsigned char)code[i]))
		{
			i++;
		}

		const std::string word = code.substr(start, i - start);

		size_t next = i;

		while (next < n && (code[next] == ' ' || code[next] == '\t' || code[next] == '\n'))
		{
			next++;
		}

		const bool called = next < n && code[next] == '(';

		size_t back = start;

		while (back > 0 && (code[back - 1] == ' ' || code[back - 1] == '\t'))
		{
			back--;
		}

		const bool member = back > 0 && (code[back - 1] == '.' || (code[back - 1] == '>' && back > 1 && code[back - 2] == '-'));
		int *const count = CountOf(&counts, word);

		if (count)
		{
			(*count)++;
		}
		else if (called && word == "open" && !member)
		{
			counts.opens++;
		}
	}

	return counts;
}

static ReaderCounts CountReadersIn(const std::string &source)
{
	int rawStrings = 0;
	std::vector<std::string> strings;
	const std::string code = CodeOnly(source, &rawStrings, &strings);
	return CountReaders(code, rawStrings, strings);
}

// The code of one file of the repository (CodeOnly's), its strings left out
static std::string CodeOnlyOf(const char *name)
{
	int rawStrings = 0;
	return CodeOnly(ReadSource(name), &rawStrings, NULL);
}

// The text with each run of spaces, tabs and line ends made one space
static std::string Squeezed(const std::string &text)
{
	std::string squeezed;

	for (char c : text)
	{
		if (c != ' ' && c != '\t' && c != '\n')
		{
			squeezed += c;
		}
		else if (squeezed.empty() || squeezed.back() != ' ')
		{
			squeezed += ' ';
		}
	}

	return squeezed;
}

// How many times a word stands on its own in a text (not as a part of a longer word)
static size_t CountWord(const std::string &text, const std::string &word)
{
	size_t found = 0;

	for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1))
	{
		const bool startsWord = at == 0 || !IsLetterOrDigit((unsigned char)text[at - 1]);
		const bool endsWord = at + word.size() >= text.size() || !IsLetterOrDigit((unsigned char)text[at + word.size()]);

		if (startsWord && endsWord)
		{
			found++;
		}
	}

	return found;
}

// The endings of the files in the game's folders that aren't code, which part 6 doesn't read (a project's files, a resource script, an
// icon, words). Every other file is read, whatever its ending: a .inc or a .hxx can be #included as well as a .h.
static const char *const kNotCode[] = { ".vcxproj", ".filters", ".sln", ".props", ".rc", ".ico", ".md" };

static bool IsReadAsCode(const std::filesystem::path &file)
{
	std::string extension = file.extension().string();

	for (char &letter : extension)
	{
		if (letter >= 'A' && letter <= 'Z')
		{
			letter = (char)(letter - 'A' + 'a');
		}
	}

	for (const char *notCode : kNotCode)
	{
		if (extension == notCode)
		{
			return false;
		}
	}

	return true;
}

// Why a file the compiler could read can't be read here for its names, or NULL when it can: UTF-16's mark at its start, or a zero byte
// (UTF-16 or UTF-32 text puts one after every plain letter, so no name would be found)
static const char *WhyNotPlainText(const std::string &source)
{
	if (source.size() >= 2 && (((unsigned char)source[0] == 0xFF && (unsigned char)source[1] == 0xFE) ||
		((unsigned char)source[0] == 0xFE && (unsigned char)source[1] == 0xFF)))
	{
		return "it starts with UTF-16's mark";
	}

	if (source.find('\0') != std::string::npos)
	{
		return "it holds a zero byte";
	}

	return NULL;
}

static void TestEveryOtherReader()
{
	printf("6. every other way of opening a file in the game's source is on the list, with its bound\n");

	// The counting itself, on a text whose answer is known: what is in a comment, a string or a #include isn't counted, a stream's .open isn't
	const ReaderCounts known = CountReadersIn(
		"#include \"fopen(.h\"\n"
		"FILE *f = fopen (name, \"rb\"); // CreateFile(\n"
		"/* D3DXCreateTextureFromFileExA( */ const char *s = \"CreateFileW(\"; char q = '\\'';\n"
		"HANDLE h = CreateFileW\n(name); std::ifstream in(name); in.open(name); p->open(name);\n"
		"D3DXCreateTextureFromFileExA(device, name); D3DXCreateTextureFromFileInMemoryEx(device, bytes);\n"
		"int fd = open(name, 0); int n = 1'000; int fopenCount = 0;\n");
	Check(known.fopens == 1 && known.createFiles == 1 && known.streams == 1 && known.d3dxFiles == 1 && known.opens == 1 && known.loaders == 0 &&
		known.rawStrings == 0, "the count of a known text: 1 of each, as it should be (" + CountsText(known) + ")");
	const ReaderCounts raw = CountReadersIn("const char *s = R\"(fopen()\";\n");
	Check(raw.rawStrings == 1, "and an R\"(...)\" string is seen, so a file that holds one fails until the check is taught them");

	// And on a known text with the other shapes: a name not called (a #define, a pointer), split over two lines by a backslash, or with a
	// comment just before it; a string that holds just a name (fetched by GetProcAddress), and one that only holds it among other words,
	// which isn't counted; the kin; a // comment that ends in a backslash, so its next line is comment too; open, not called, isn't counted
	const ReaderCounts more = CountReadersIn(
		"#define OPEN_TO_READ fopen\n"
		"FILE *(*opener)(const char *, const char *) = &fopen; FILE *g = fo\\\npen(name, \"rb\"); // goes on \\\nHANDLE k = CreateFileW(name);\n"
		"FARPROC p = GetProcAddress(d3dx, \"D3DXCompileShaderFromFileA\"); const char *said = \"fopen failed\"; bool open = false;\n"
		"auto create = CreateFileA; int fd = 0; fd = /* the file */_open(name, 0); return/* it */openat(held, name, 0);\n"
		"std::basic_ifstream<char> in(name); std::filebuf buffer; buffer.open(name, std::ios::in);\n"
		"HMODULE m = LoadLibraryExA(name, NULL, 0); void *l = dlopen(name, 0); GetPrivateProfileStringA(a, b, c, d, e, name);\n"
		"D3DXLoadMeshFromXA(name, 0, device, 0, 0, 0, 0, &mesh);\n");
	Check(more.fopens == 3 && more.createFiles == 1 && more.streams == 2 && more.d3dxFiles == 1 && more.opens == 2 && more.loaders == 4 &&
		more.rawStrings == 0, "and of a known text with the other shapes: 3 fopen, 1 CreateFile, 2 stream, 1 D3DX by name, 2 open, 4 other loader (" +
		CountsText(more) + ")");

	// Which files are read, on known answers: every ending but those that aren't code; and a file that holds a zero byte, or starts with
	// UTF-16's mark, can't be read for its names, while one with UTF-8's mark, or an empty one, can
	Check(IsReadAsCode("a/b.cpp") && IsReadAsCode("a/b.inc") && IsReadAsCode("a/b.HXX") && IsReadAsCode("a/readers") && !IsReadAsCode("a/b.md") &&
		!IsReadAsCode("a/AvP.ICO"), "every file is read as code, whatever its ending (.inc, .HXX, none), but those that aren't code (.md, .ICO)");
	Check(WhyNotPlainText(std::string("f\0o\0p\0e\0n\0(\0", 12)) != NULL && WhyNotPlainText("\xFF\xFE" "f") != NULL && WhyNotPlainText("\xFE\xFF") != NULL &&
		WhyNotPlainText("\xEF\xBB\xBF" "FILE *f = fopen(name, \"rb\");") == NULL && WhyNotPlainText("") == NULL,
		"a file that holds a zero byte, or starts with UTF-16's mark, isn't plain text; one with UTF-8's mark, or an empty one, is");

	// The reading of tools/game-folders.txt, on a text whose answer is known: of these lines only avpx/engine and avpx/platform/linux/game.cpp
	// are this test's, a name that only looks like its own isn't, and each line that isn't plainly "a path, a tab, the names" is refused and
	// named, never read
	const GameFolders knownList = GameFoldersOfThisTest(
		"# a note, and an empty line\n"
		"\n"
		"avpx/engine\thudson-asleep input-file-size\n"
		"avpx/platform/windows\tnew-functions\n"
		"avpx/platform/linux/game.cpp\tinput-file-size\n"
		"notes\tinput-file-sizes\n"
		"../outside\tinput-file-size\n"
		"/root\tinput-file-size\n"
		"C:/drive\tinput-file-size\n"
		"avpx//engine\tinput-file-size\n"
		".hidden\tinput-file-size\n"
		"avpx\\engine\tinput-file-size\n"
		"avpx/engine input-file-size\n"
		"avpx/engine\tinput-file-size\tmore\n");
	Check(knownList.entries == std::vector<std::string>{ "avpx/engine", "avpx/platform/linux/game.cpp" },
		"the lines of a known list for this test are read: avpx/engine and avpx/platform/linux/game.cpp, and no other");
	Check(knownList.refusedLines == 8, "and its 8 lines that aren't plain are refused, each named (" + std::to_string(knownList.refusedLines) + "):" + knownList.refused);

	// The game's code, where tools/game-folders.txt says it is (the test runs from the top of the repository)
	const GameFolders listed = GameFoldersOfThisTest(ReadSource("tools/game-folders.txt"));
	Check(listed.refusedLines == 0, "every line of tools/game-folders.txt is plainly a path, a tab and the names of the checks that read it" +
		(listed.refused.empty() ? std::string() : ", but these aren't, and nothing they name is read:" + listed.refused));
	Check(!listed.entries.empty(), "and it names the game's code for this test, input-file-size");

	std::string twice;

	for (const std::string &outer : listed.entries)
	{
		for (const std::string &inner : listed.entries)
		{
			if (&inner != &outer && (inner == outer || inner.rfind(outer + "/", 0) == 0))
			{
				twice += " " + inner;
			}
		}
	}

	Check(twice.empty(), "and none of it twice, or inside another of its own" + (twice.empty() ? std::string() : " (twice:" + twice + ")"));

	std::map<std::string, ReaderCounts> found;
	size_t filesRead = 0;
	std::string notPlain;   // the files read that aren't plain text, each with why

	// Reads one file of the game's code, if it is one (IsReadAsCode), and keeps its count of ways to open a file. Gives back whether it was read.
	const auto readOne = [&](const std::filesystem::path &file)
	{
		if (!IsReadAsCode(file))
		{
			return false;
		}

		const std::string name = file.generic_string();
		const std::string source = ReadSource(name.c_str());
		filesRead++;
		const char *const why = WhyNotPlainText(source);

		if (why)
		{
			notPlain += "\n    " + name + ": " + why;
			return true;
		}

		const ReaderCounts counts = CountReadersIn(source);

		if (counts.fopens || counts.createFiles || counts.streams || counts.d3dxFiles || counts.opens || counts.loaders || counts.rawStrings)
		{
			found[name] = counts;
		}

		return true;
	};

	for (const std::string &entry : listed.entries)
	{
		std::error_code error;

		// A line names a folder, read with everything under it, or one single file of code
		if (std::filesystem::is_regular_file(entry, error))
		{
			Check(readOne(entry), "the file " + entry + " is code, and is read");
			continue;
		}

		Check(std::filesystem::is_directory(entry, error), "the folder " + entry + " is there" + (error ? ": " + error.message() : std::string()));

		for (std::filesystem::recursive_directory_iterator at(entry, error), end; !error && at != end; at.increment(error))
		{
			if (at->is_regular_file())
			{
				readOne(at->path());
			}
		}

		Check(!error, "the folder " + entry + " is read whole" + (error ? ": " + error.message() : std::string()));
	}

	Check(filesRead > 900, "the game's source is read (" + std::to_string(filesRead) + " files; the test runs from the top of the repository)");
	Check(notPlain.empty(), "and every file of it is plain text, so its names can be read" + (notPlain.empty() ? std::string() :
		", but these aren't:" + notPlain));

	for (const Reader &reader : kReaders)
	{
		const std::map<std::string, ReaderCounts>::const_iterator at = found.find(reader.file);
		const ReaderCounts none = { 0, 0, 0, 0, 0, 0, 0 };
		const ReaderCounts &counts = at == found.end() ? none : at->second;
		Check(SameCounts(counts, reader.counts), std::string(reader.file) + ": " + CountsText(counts) + ", as the list says (" + CountsText(reader.counts) + "): " +
			reader.why);
	}

	std::string unlisted;

	for (const std::pair<const std::string, ReaderCounts> &file : found)
	{
		bool listed = false;

		for (const Reader &reader : kReaders)
		{
			listed = listed || file.first == reader.file;
		}

		if (!listed)
		{
			unlisted += "\n    " + file.first + ": " + CountsText(file.second);
		}
	}

	Check(unlisted.empty(), "no file off the list opens a file without a door" + (unlisted.empty() ? std::string() :
		", but these do; each goes through a door, or onto the list with its own bound:" + unlisted));

	// The rows whose reason is that a file only writes, or only sees whether a file is there. The list counts how many times a file names
	// a way to open one, not what it does with what it opened, so these reasons are checked here, in the code's own words (CodeOnly's,
	// each run of spaces made one)
	const std::string d3d = Squeezed(CodeOnlyOf("avpx/renderer/direct3d9/d3_func.cpp"));
	Check(CountWord(d3d, "fileOpenTest") == 6 && Count(d3d, "std::ifstream fileOpenTest(") == 2 && Count(d3d, "if (!fileOpenTest.good())") == 2 &&
		Count(d3d, "fileOpenTest.close();") == 2, "avpx/renderer/direct3d9/d3_func.cpp's two other streams (fileOpenTest) are only opened, asked "
		"whether they are good, and closed: they read nothing, as its row says");

	// render_gl.cpp has no row: it opens a shader file only through plain_write.h's PlainRead_Open (whose row counts its opens) and reads
	// through the handle given back, which the list doesn't count, so its bound is checked here
	const std::string gl = Squeezed(CodeOnlyOf("avpx/renderer/opengl/render_gl.cpp"));
	// (CodeOnly makes each number and each "..." one space, so the words checked hold neither)
	Check(Count(gl, "PlainRead_Open(") == 2 && Count(gl, "HANDLE const file = PlainRead_Open(folder, glslName, &refused);") == 1 &&
		Count(gl, "HANDLE const file = PlainRead_Open(std::string(kShaderFolder) +") == 1 && Count(gl, "glslName, &refused);") == 2 &&
		Count(gl, "if ((unsigned long long)size.QuadPart > kMostShaderFileBytes)") == 1 && Count(gl, "ReadFile(") == 1 &&
		Count(gl, "(DWORD)text.size(), &got, NULL)") == 1,
		"avpx/renderer/opengl/render_gl.cpp opens a shader file only through PlainRead_Open: ReadTheText asks the open file its size, refuses one bigger "
		"than kMostShaderFileBytes (256 KB) and reads that size through the handle; TheCardLayerHasIt reads nothing");

	for (const char *writer : { "avpx/engine/files/log_files.h", "avpx/testing/support/mark_files.h" })
	{
		const std::string code = CodeOnlyOf(writer);
		std::string asks;

		for (const char *reading : { "GENERIC_READ", "GENERIC_ALL", "FILE_READ_DATA", "FILE_GENERIC_READ", "FILE_ALL_ACCESS", "MAXIMUM_ALLOWED" })
		{
			if (CountWord(code, reading) != 0)
			{
				asks += std::string(" ") + reading;
			}
		}

		Check(!code.empty() && asks.empty(), std::string(writer) + " is read, and never asks to read a file (no GENERIC_READ or the like), as its row says" +
			(asks.empty() ? std::string() : ", but it asks:" + asks));
	}

	Check(CountWord(CodeOnlyOf("avpx/game/main/winmain.cpp"), "freopen") == 1 &&
		Count(ReadSource("avpx/game/main/winmain.cpp"), "freopen(\"CONOUT$\", \"wb\", stdout)") == 1,
		"avpx/game/main/winmain.cpp's one freopen opens the debug console (CONOUT$) to write (\"wb\"), as its row says");
}

int main()
{
	TestTheAnswer();

	BigFiles const files = MakeBigFiles("input_file_size_test");
	TestFileStream(files);
	TestFastFile(files);
	TestHandleAndFile(files);
	RemoveBigFiles(files);

	TestTheOtherDoors();
	TestEveryOtherReader();

	return EndOfTest();
}
