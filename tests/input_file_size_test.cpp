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
//   5. avp_fopen and avp_open_userfile hand the FILE they opened to read to OpenedIfReadable, which asks; avp_CreateFile asks of the handle
//      it opened to read; Config_Load asks of the stream it opened, and reads nothing when the answer is no;
//   6. every other way of opening a file, in all the game's source (the folders tools/game-folders.txt names for this test): each fopen
//      (and its kin), CreateFile, standard file stream, POSIX open and D3DX function that reads a file by its name is in a file on the list
//      below (kReaders), as many times as the list says, with why its size is safe. A new one fails the test, by the file's name, until it
//      goes through a door or is listed with its own bound (input_file_size.h, THE OTHER WAYS IN).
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
	int fopens;        // fopen, _wfopen, fopen_s, _wfopen_s, _fsopen, _wfsopen, freopen, _wfreopen, freopen_s or _wfreopen_s, called
	int createFiles;   // CreateFile, CreateFileA, CreateFileW or CreateFile2, called
	int streams;       // ifstream, wifstream, fstream or wfstream, named at all (a type, or its ::in and ::binary)
	int d3dxFiles;     // a D3DX function that reads a file by its name (D3DX...FromFile..., not ...InMemory...), called
	int opens;         // open, called on its own: POSIX's, not a stream's .open or ->open
	int rawStrings;    // R"(...)" strings, which this check can't read past: a file that holds one fails until the check is taught them
};

static bool SameCounts(const ReaderCounts &a, const ReaderCounts &b)
{
	return a.fopens == b.fopens && a.createFiles == b.createFiles && a.streams == b.streams && a.d3dxFiles == b.d3dxFiles && a.opens == b.opens &&
		a.rawStrings == b.rawStrings;
}

static std::string CountsText(const ReaderCounts &c)
{
	return std::to_string(c.fopens) + " fopen, " + std::to_string(c.createFiles) + " CreateFile, " + std::to_string(c.streams) + " stream, " +
		std::to_string(c.d3dxFiles) + " D3DX by name, " + std::to_string(c.opens) + " open" +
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
	{ "avpx/engine/files/ConfigFile.cpp",                { 0, 0, 1, 0, 0, 0 }, "the settings file: Config_Load asks InputFile_SizeIsReadable of the stream it opened (part 5)" },
	{ "avpx/engine/files/FileStream.cpp",                { 0, 2, 0, 0, 0, 0 }, "FileStream::Open, a door itself (parts 2 and 3)" },
	{ "avpx/testing/hudson/hudson.cpp",                { 0, 1, 0, 0, 0, 0 }, "a test run's check of a save: reads one block of a fixed size" },
	{ "avpx/game/main/winmain.cpp",         { 1, 0, 0, 0, 0, 0 }, "freopen of CONOUT$, the debug console, to write to it" },
	{ "avpx/engine/core/build_identity.cpp",            { 0, 1, 0, 0, 0, 0 }, "a file's sum: read in 64 KB pieces, counted in a 64-bit number" },
	{ "avpx/engine/files/level_log.cpp",                 { 0, 1, 0, 0, 0, 0 }, "a file's sum: read in 64 KB pieces, counted in a 64-bit number" },
	{ "avpx/engine/files/level_log.h",                   { 0, 1, 0, 0, 0, 0 }, "reads only its own first line back" },
	{ "avpx/engine/files/log_files.h",                   { 0, 3, 0, 0, 0, 0 }, "opens only to write, append, or ask a file's attributes" },
	{ "avpx/testing/support/mark_files.h",                  { 0, 1, 0, 0, 0, 0 }, "opens only to write, append, or ask a file's attributes" },
	{ "avpx/engine/files/plain_write.h",                 { 0, 5, 0, 0, 0, 0 }, "writes; PlainWrite_CopyFile reads in 64 KB pieces, counted in a 64-bit number" },
	{ "avpx/platform/linux/plain_write_posix.h",           { 0, 0, 0, 0, 1, 0 }, "a folder's handle (O_DIRECTORY), to write in it: reads nothing" },
	{ "avpx/renderer/opengl/render_gl.cpp",                 { 0, 0, 6, 0, 0, 0 }, "the shaders, at most its kMostShaderFileBytes (256 KB); its other stream only sees whether a file is there" },
	{ "avpx/engine/network/servers_cfg_file.cpp",          { 0, 1, 0, 0, 0, 0 }, "reads at most kServersCfgMostBytes + 1 bytes" },
	{ "avpx/engine/network/servers_yes_store.cpp",         { 0, 2, 0, 0, 0, 0 }, "reads at most the room its caller gives; the other makes a new file (CREATE_NEW) to write" },
	{ "avpx/engine/files/utilities.cpp",                 { 4, 2, 0, 0, 0, 0 }, "avp_fopen, avp_open_userfile and avp_CreateFile, the doors themselves (part 5)" },
	{ "avpx/renderer/direct3d9/d3_func.cpp",                 { 0, 1, 6, 0, 0, 0 }, "ReadShaderBytes: a plain file on a disk, its size asked of the open file, at most kMostShaderFileBytes (4 MB); its two streams only see whether a file is there" },
	{ "avpx/platform/linux/include/windows_small_poc.h", { 1, 0, 0, 0, 0, 0 }, "/dev/urandom, a fixed count of bytes" },
	{ "avpx/platform/linux/os_compat_posix.cpp",         { 1, 0, 0, 0, 1, 0 }, "/proc/self/status a line at a time into 256 bytes; open is the Linux body of the doors" },
};

static bool IsLetter(unsigned char c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool IsLetterOrDigit(unsigned char c)
{
	return IsLetter(c) || (c >= '0' && c <= '9');
}

// The source with what isn't code taken out: comments, "..." and '...', numbers, and #include lines. Each becomes a space, and the lines
// are kept, so a word inside them is never taken for a call. *rawStrings counts the R"(...)" strings, which this can't read past.
static std::string CodeOnly(const std::string &source, int *rawStrings)
{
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
		}
		else if (c == '/' && i + 1 < n && source[i + 1] == '*')
		{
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

			for (i++; i < n && source[i] != (char)c && source[i] != '\n'; i++)
			{
				if (source[i] == '\\')
				{
					i++;
				}
			}

			i++;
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

// How many times the code (CodeOnly's) names each way of opening a file that isn't a door
static ReaderCounts CountReaders(const std::string &code, int rawStrings)
{
	static const char *const fopens[] = { "fopen", "_wfopen", "fopen_s", "_wfopen_s", "_fsopen", "_wfsopen", "freopen", "_wfreopen", "freopen_s", "_wfreopen_s" };
	static const char *const createFiles[] = { "CreateFile", "CreateFileA", "CreateFileW", "CreateFile2" };
	static const char *const streams[] = { "ifstream", "wifstream", "fstream", "wfstream" };

	ReaderCounts counts = { 0, 0, 0, 0, 0, rawStrings };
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

		bool counted = false;

		for (const char *name : fopens)
		{
			if (called && word == name)
			{
				counts.fopens++;
				counted = true;
			}
		}

		for (const char *name : createFiles)
		{
			if (!counted && called && word == name)
			{
				counts.createFiles++;
				counted = true;
			}
		}

		for (const char *name : streams)
		{
			if (!counted && word == name)
			{
				counts.streams++;
				counted = true;
			}
		}

		if (!counted && called && word.compare(0, 4, "D3DX") == 0 && word.find("FromFile") != std::string::npos && word.find("InMemory") == std::string::npos)
		{
			counts.d3dxFiles++;
			counted = true;
		}

		if (!counted && called && word == "open" && !member)
		{
			counts.opens++;
		}
	}

	return counts;
}

static ReaderCounts CountReadersIn(const std::string &source)
{
	int rawStrings = 0;
	const std::string code = CodeOnly(source, &rawStrings);
	return CountReaders(code, rawStrings);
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
	Check(known.fopens == 1 && known.createFiles == 1 && known.streams == 1 && known.d3dxFiles == 1 && known.opens == 1 && known.rawStrings == 0,
		"the count of a known text: 1 of each, as it should be (" + CountsText(known) + ")");
	const ReaderCounts raw = CountReadersIn("const char *s = R\"(fopen()\";\n");
	Check(raw.rawStrings == 1, "and an R\"(...)\" string is seen, so a file that holds one fails until the check is taught them");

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

	// Reads one file of the game's code, if it is one (by its ending), and keeps its count of ways to open a file. Gives back whether it was code.
	const auto readOne = [&](const std::filesystem::path &file)
	{
		std::string extension = file.extension().string();

		for (char &letter : extension)
		{
			if (letter >= 'A' && letter <= 'Z')
			{
				letter = (char)(letter - 'A' + 'a');
			}
		}

		if (extension != ".c" && extension != ".cc" && extension != ".cpp" && extension != ".cxx" && extension != ".h" && extension != ".hpp" &&
			extension != ".inl")
		{
			return false;
		}

		const std::string name = file.generic_string();
		const ReaderCounts counts = CountReadersIn(ReadSource(name.c_str()));
		filesRead++;

		if (counts.fopens || counts.createFiles || counts.streams || counts.d3dxFiles || counts.opens || counts.rawStrings)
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

	for (const Reader &reader : kReaders)
	{
		const std::map<std::string, ReaderCounts>::const_iterator at = found.find(reader.file);
		const ReaderCounts none = { 0, 0, 0, 0, 0, 0 };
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
