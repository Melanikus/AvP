// The test for the most bytes a file the game reads may hold (3dc/input_file_size.h). Written 2026-12-18 for the AvP port (Windows x64,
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
//      it opened to read; Config_Load asks of the stream it opened.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with 3dc/FileStream.cpp, with the settings in tests/input_file_size_test.args. Run it from the top of the
// repository: the source it reads is found from there, and its three files are made there and taken away at its end.
//
// RED FIRST: with FileStream.cpp as it was before the cap (no InputFile_SizeIsReadable in Open), the opens of the two files too big in
// check 2 and the archive in check 3 are let through; and with utilities.cpp and ConfigFile.cpp as they were, check 5 fails.

#include "FileStream.h"
#include "FastFile.h"
#include "input_file_size.h"
#include "input_file_size_files.h"

#include <stdint.h>
#include <stdio.h>
#include <fstream>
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

	const std::string utilities = ReadSource("3dc/utilities.cpp");
	Check(!utilities.empty(), "3dc/utilities.cpp is read (the test runs from the top of the repository)");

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

	const std::string config = ReadSource("3dc/ConfigFile.cpp");
	const std::string load = FunctionBody(config, "bool Config_Load()");
	const size_t asks = load.find("if (!InputFile_SizeIsReadable(filePath.c_str(), size >= 0, size >= 0 ? (uint64_t)size : 0))");
	const size_t reads = load.find("while (getline(file, tempLine))");
	Check(asks != std::string::npos && reads != std::string::npos && asks < reads, "Config_Load asks of the stream it opened before it reads a line");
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

	return EndOfTest();
}
