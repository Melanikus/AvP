// plain_read_test.cpp: tries plain_write.h's PlainRead_Open on Linux (its body is avpx/platform/linux/plain_write_posix.h), which the OpenGL
// renderer reads every shader file through (render_gl.cpp, ReadTheText and TheCardLayerHasIt). Written 2026-12-18 for the AvP port. Windows'
// body is tried by tests/plain_write_test.cpp. tests/linux/run-gl-hostile-tests.sh runs it, and with "mutations" breaks the body one line at
// a time, to show that a check here fails when what it checks is gone.
//
// THE RULE: a file is read only when it is a plain file inside its folder, with one name. Each case is made in a new folder, plain-read-<six
// letters>, in the folder the test is run from (the runner runs it from its own scratch folder), never in one an outside setting names, and the
// folder is taken away at the end. The folder "shaders" stands for the game's shaders/glsl:
//   shaders/plain.glsl       a plain file: given, and its bytes read through the handle are the ones written
//   shaders/empty.glsl       a plain file of no bytes: given (a shader file can be empty; the renderer says so itself)
//   outside.glsl             a file beside the shaders folder, outside it, that a hostile folder would lead the read to
//   shaders/link-out.glsl    a symbolic link to ../outside.glsl: refused, and the why says it is a link
//   shaders/link-in.glsl     a symbolic link to plain.glsl, inside the folder: refused too (on Linux no link at the name is followed)
//   shaders/dangling.glsl    a symbolic link to nothing: refused as a link, never taken for a file that isn't there
//   shaders/second.glsl      a second name (a hard link) of outside.glsl: refused
//   shaders/pipe.glsl        a named pipe with nobody writing: refused at once. An open that waits for a writer would wait for ever, and the
//                            runner's time limit says so
//   shaders/folder.glsl      a folder: refused
//   shaders/up -> ..         a link to the folder above, and the name "up/outside.glsl" through it: refused, as is any name with a / in it,
//                            and "." and ".."
//   shaders/missing.glsl     nothing there: not given, and why left empty, so a file that isn't there is told from one refused
//   a folder not there       not given, why left empty; and a folder that is a plain file: refused, with why
//   a linked folder         the FOLDER itself being a link (to the folder holding the cases): its files are read, where the player put it (the open of the folder
//                           follows a link, which the write body's does not); a row so that this is written down by a test, and a mutation that breaks it
// EVERY CASE leaves no descriptor open: the count of the test's open descriptors (/proc/self/fd) is the same after each read as before it, so that a close
// dropped from any way out of PlainRead_Open is seen.
// A PIPE SWAPPED IN AFTER THE LOOK (added 2026-12-18 for the AvP port, the review of the shader reads, AvP #488): PlainWrite_Open looks at a name (fstatat), and
// then opens it. Between the two a pipe can be put where the plain file was, and an open of a pipe with nobody on its other end waits for ever unless it is
// told not to (O_NONBLOCK). This test is put between the two: fstatat, as PlainWrite_Open calls it, is TestFstatat here, which calls the real one and then, once,
// takes the file away and puts a pipe at its name. With the flag the open gives nothing, at once, and says so; without it the open waits, and the runner's time
// limit says so. Tried to write (the file is judged by what is open: a pipe is no plain file) and to read.
// THE FLAGS of the opens are also read out of the header's own text (the way tests/input_file_size_test.cpp reads a source), CODE only: what follows a // on a line
// is never read, as a flag named in a comment is no flag, and each open must be the exact line, O_NOFOLLOW, O_NONBLOCK and O_NOCTTY in it, PlainWrite_Open's
// and PlainRead_Open's. O_NOCTTY (a terminal's device becoming the game's) can't be tried here, so for it the text is what is checked.
// NO MEMORY TO HOLD THE OPEN FILE (added 2026-12-18 for the AvP port), for PlainRead_Open and for PlainWrite_Open (plain_write_posix.h's other
// body): os_compat_posix.cpp's Posix_HandleOfDescriptor makes the HANDLE with new(std::nothrow), which this test makes fail for one call each.
// Neither is given, the why says so, and the count of the test's open descriptors (/proc/self/fd) is what it was: the descriptor was closed.
// Prints "N ok, M failed".

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <new>
#include <string>

// The look PlainWrite_Open takes at a name before it opens it is TestFstatat here (below), so that the test can put something between the look and the open.
// The header sys/stat.h is in already, so the real fstatat is as it was declared; only the calls written after this line are the test's.
static int TestFstatat(int folder, const char *name, struct stat *what, int how);
#define fstatat TestFstatat
#include "plain_write.h"
#undef fstatat

// While swapName is set, the look at that name is followed by the file there being taken away and a pipe put at its name: what happens between a look and an
// open, which nothing else in a test can be put into. swaps counts the swaps made.
static const char *swapName = NULL;
static int swaps = 0;

static int TestFstatat(int folder, const char *name, struct stat *what, int how)
{
	int const answer = fstatat(folder, name, what, how);

	if (swapName && strcmp(name, swapName) == 0)
	{
		swapName = NULL;
		swaps += (unlinkat(folder, name, 0) == 0 && mkfifoat(folder, name, 0644) == 0) ? 1 : 0;
	}

	return answer;
}

// While this is true, every new(std::nothrow) fails, as when no memory is left (the no-memory case in the head). Otherwise it is the standard
// library's own: the plain new, with a failure given back as no memory.
static bool noMemory = false;

void *operator new(std::size_t size, const std::nothrow_t &) noexcept
{
	if (noMemory)
	{
		return NULL;
	}

	try
	{
		return ::operator new(size);
	}
	catch (...)
	{
		return NULL;
	}
}

// How many descriptors the test has open: the entries of /proc/self/fd (the folder's own one, ".", and ".." each time too, so two counts compare)
static int OpenDescriptors()
{
	DIR *const folder = opendir("/proc/self/fd");

	if (!folder)
	{
		return -1;
	}

	int count = 0;

	while (readdir(folder))
	{
		count++;
	}

	closedir(folder);
	return count;
}

static int passed = 0;
static int failed = 0;

static void Check(const std::string &name, bool held)
{
	if (held)
	{
		passed++;
	}
	else
	{
		failed++;
		printf("  FAILED  %s\n", name.c_str());
	}
}

// What PlainRead_Open(folder, name) gives: "read:<the file's bytes>", "refused:<why>", or "not there" when it gives nothing and says no why
static std::string ReadWhole(const std::string &folder, const std::string &name)
{
	std::string why = "(left from before)";
	HANDLE const file = PlainRead_Open(folder, name, &why);

	if (file == INVALID_HANDLE_VALUE)
	{
		return why.empty() ? std::string("not there") : "refused:" + why;
	}

	std::string bytes;
	char some[64];
	DWORD got = 0;

	while (ReadFile(file, some, sizeof some, &got, NULL) && got > 0 && bytes.size() < 4096)
	{
		bytes.append(some, got);
	}

	CloseHandle(file);
	return "read:" + bytes;
}

// The same, and a check that it left no descriptor open, whatever it gave (given and closed, or refused)
static std::string Read(const std::string &folder, const std::string &name)
{
	int const before = OpenDescriptors();
	std::string const answer = ReadWhole(folder, name);
	int const after = OpenDescriptors();
	Check("no descriptor is left open by reading '" + name + "' (" + std::to_string(before) + " open before, " + std::to_string(after) + " after)", before > 0 && after == before);
	return answer;
}

static bool Write(const std::string &path, const char *bytes)
{
	FILE *const file = fopen(path.c_str(), "wb");

	if (!file)
	{
		return false;
	}

	bool const wrote = fwrite(bytes, 1, strlen(bytes), file) == strlen(bytes);
	return fclose(file) == 0 && wrote;
}

static bool StartsWith(const std::string &text, const char *start)
{
	return text.compare(0, strlen(start), start) == 0;
}

// THE HEADER'S OWN TEXT, for the flags of its opens. The runner gives the path of the header the test is built against (a mutated copy, when it mutates);
// built by hand, the header in the repository is read
#ifndef PLAIN_WRITE_POSIX_H_PATH
#define PLAIN_WRITE_POSIX_H_PATH "avpx/platform/linux/plain_write_posix.h"
#endif

static std::string WholeFile(const char *path)
{
	FILE *const file = fopen(path, "rb");
	std::string text;

	if (file)
	{
		char some[4096];
		size_t got;

		while ((got = fread(some, 1, sizeof some, file)) > 0)
		{
			text.append(some, got);
		}

		fclose(file);
	}

	return text;
}

// the text of one function of the header: from the line that begins it to the first line that is only a }
static std::string FunctionText(const std::string &text, const char *begins)
{
	size_t const from = text.find(begins);

	if (from == std::string::npos)
	{
		return std::string();
	}

	size_t const to = text.find("\n}\n", from);
	return text.substr(from, to == std::string::npos ? std::string::npos : to - from);
}

// the code of a line: what comes before a //, without the tabs and spaces at its start and end (a flag named only in a comment after the line is no flag)
static std::string CodeOf(const std::string &line)
{
	std::string const code = line.substr(0, line.find("//"));
	size_t const from = code.find_first_not_of(" \t");

	if (from == std::string::npos)
	{
		return std::string();
	}

	return code.substr(from, code.find_last_not_of(" \t\r") - from + 1);
}

// the code of the one line of a text whose code starts with <start> ("" when none does, or when more than one does)
static std::string OnlyCodeLineStarting(const std::string &text, const std::string &start)
{
	std::string found;
	int count = 0;
	size_t at = 0;

	while (at < text.size())
	{
		size_t end = text.find('\n', at);

		if (end == std::string::npos)
		{
			end = text.size();
		}

		std::string const code = CodeOf(text.substr(at, end - at));

		if (code.compare(0, start.size(), start) == 0)
		{
			found = code;
			count++;
		}

		at = end + 1;
	}

	return count == 1 ? found : std::string();
}

int main()
{
	setvbuf(stdout, NULL, _IOLBF, 0);   // a line at a time, so that what a hang or a crash leaves is seen

	char made[] = "plain-read-XXXXXX";   // in the folder the test is run from

	if (!mkdtemp(made))
	{
		printf("  FAILED  no folder could be made in the folder the test is run from\n0 ok, 1 failed\n");
		return 1;
	}

	std::string const top = made;
	std::string const shaders = top + "/shaders";
	bool const setUp = mkdir(shaders.c_str(), 0755) == 0 && Write(shaders + "/plain.glsl", "void main() {}\n") &&
		Write(shaders + "/empty.glsl", "") && Write(top + "/outside.glsl", "SECRET outside the folder") &&
		symlink("../outside.glsl", (shaders + "/link-out.glsl").c_str()) == 0 && symlink("plain.glsl", (shaders + "/link-in.glsl").c_str()) == 0 &&
		symlink("nothing-here.glsl", (shaders + "/dangling.glsl").c_str()) == 0 &&
		link((top + "/outside.glsl").c_str(), (shaders + "/second.glsl").c_str()) == 0 && mkfifo((shaders + "/pipe.glsl").c_str(), 0644) == 0 &&
		mkdir((shaders + "/folder.glsl").c_str(), 0755) == 0 && symlink("..", (shaders + "/up").c_str()) == 0 &&
		symlink("shaders", (top + "/shaders-linked").c_str()) == 0;

	Check("the cases are made (a folder, files, links, a second name, a pipe)", setUp);

	if (setUp)
	{
		std::string got = Read(shaders, "plain.glsl");
		Check("a plain file is read, its bytes as written (" + got + ")", got == "read:void main() {}\n");
		got = Read(shaders, "empty.glsl");
		Check("a plain file of no bytes is given (" + got + ")", got == "read:");

		got = Read(shaders, "link-out.glsl");
		Check("a link leading out of the folder is refused as a link (" + got + ")", StartsWith(got, "refused:the name is a link"));
		got = Read(shaders, "link-in.glsl");
		Check("a link to a file inside the folder is refused too (" + got + ")", StartsWith(got, "refused:the name is a link"));
		got = Read(shaders, "dangling.glsl");
		Check("a link to nothing is refused as a link, not taken for a file that isn't there (" + got + ")", StartsWith(got, "refused:the name is a link"));
		got = Read(shaders, "second.glsl");
		Check("a second name of a file outside the folder is refused (" + got + ")", got == "refused:the file has more than one name");
		got = Read(shaders, "pipe.glsl");
		Check("a pipe is refused, at once (" + got + ")", got == "refused:the name is not a plain file");
		got = Read(shaders, "folder.glsl");
		Check("a folder is refused (" + got + ")", got == "refused:the name is a folder");

		for (const char *name : { "up/outside.glsl", "up/shaders/plain.glsl", "./plain.glsl", ".", "..", "" })
		{
			got = Read(shaders, name);
			Check(std::string("the name '") + name + "' is refused: a name is one file's in the folder itself (" + got + ")",
				got == "refused:its name isn't the name of a file in the folder itself");
		}

		// THE FOLDER A LINK: followed, as it is where the player put it (the open of the file in it is by its name, as for any folder)
		got = Read(top + "/shaders-linked", "plain.glsl");
		Check("a folder that is itself a link is followed, and its plain file is read (" + got + ")", got == "read:void main() {}\n");
		got = Read(top + "/shaders-linked", "link-in.glsl");
		Check("through a linked folder a link at the name is still refused (" + got + ")", StartsWith(got, "refused:the name is a link"));

		got = Read(shaders, "missing.glsl");
		Check("nothing at the name: not given, and no why (" + got + ")", got == "not there" && GetLastError() == ERROR_FILE_NOT_FOUND);
		got = Read(top + "/no-such-folder", "plain.glsl");
		Check("a folder that isn't there: not given, and no why (" + got + ")", got == "not there" && GetLastError() == ERROR_PATH_NOT_FOUND);
		got = Read(top + "/outside.glsl", "plain.glsl");
		Check("a folder that is a plain file is refused, with why (" + got + ")", StartsWith(got, "refused:its folder can't be opened as a folder"));

		// NO MEMORY TO HOLD THE OPEN FILE: each is tried once as usual first, so that anything made on a first call is there before the count
		std::string why;
		HANDLE file = PlainWrite_Open(top + "/written.txt", GENERIC_WRITE, 0, CREATE_ALWAYS, 0, &why);
		Check("PlainWrite_Open makes a file (" + why + ")", file != INVALID_HANDLE_VALUE);
		CloseHandle(file);
		int before = OpenDescriptors();
		noMemory = true;
		file = PlainWrite_Open(top + "/written.txt", GENERIC_WRITE, 0, CREATE_ALWAYS, 0, &why);
		noMemory = false;
		Check("PlainWrite_Open with no memory to hold the open file: not given, and said (" + why + ")",
			file == INVALID_HANDLE_VALUE && why == "there is no memory to hold the open file" && GetLastError() == ERROR_NOT_ENOUGH_MEMORY);
		Check("and its descriptor is closed (" + std::to_string(before) + " open before, " + std::to_string(OpenDescriptors()) + " after)",
			before > 0 && OpenDescriptors() == before);

		got = Read(shaders, "plain.glsl");
		before = OpenDescriptors();
		noMemory = true;
		file = PlainRead_Open(shaders, "plain.glsl", &why);
		noMemory = false;
		Check("PlainRead_Open with no memory to hold the open file: not given, and said (" + why + ")",
			file == INVALID_HANDLE_VALUE && why == "there is no memory to hold the open file" && GetLastError() == ERROR_NOT_ENOUGH_MEMORY);
		Check("and its descriptor is closed (" + std::to_string(before) + " open before, " + std::to_string(OpenDescriptors()) + " after)",
			before > 0 && OpenDescriptors() == before);

		// A PIPE SWAPPED IN AFTER THE LOOK (the head says how): to write, and to read. Without O_NONBLOCK the open to write waits for a reader for ever (and the open to read, for a writer)
		for (int reading = 0; reading < 2; reading++)
		{
			std::string const swapped = reading ? "swap-read.txt" : "swap-write.txt";
			Write(top + "/" + swapped, "plain");
			before = OpenDescriptors();
			swaps = 0;
			swapName = swapped.c_str();
			file = PlainWrite_Open(top + "/" + swapped, reading ? GENERIC_READ : GENERIC_WRITE, 0, OPEN_EXISTING, 0, &why);
			swapName = NULL;
			struct stat now;
			bool const isPipe = lstat((top + "/" + swapped).c_str(), &now) == 0 && S_ISFIFO(now.st_mode);
			std::string const how = reading ? "to read" : "to write";
			Check("a pipe put at the name after the look is really there (" + how + ")", swaps == 1 && isPipe);
			Check("PlainWrite_Open " + how + " a pipe swapped in after the look: not given, at once, and said (" + why + ")", file == INVALID_HANDLE_VALUE && !why.empty());
			Check("and its descriptor is closed (" + std::to_string(before) + " open before, " + std::to_string(OpenDescriptors()) + " after)", before > 0 && OpenDescriptors() == before);
			unlink((top + "/" + swapped).c_str());
		}
	}

	// THE FLAGS, as the header's text says them: the code of each open, a // comment never read, the whole line exact
	std::string const header = WholeFile(PLAIN_WRITE_POSIX_H_PATH);
	Check(std::string("the header's text is read (") + PLAIN_WRITE_POSIX_H_PATH + ")", !header.empty());
	std::string const writeFunction = FunctionText(header, "inline HANDLE PlainWrite_Open(");
	std::string const writeOpen = OnlyCodeLineStarting(writeFunction, "file = openat(held, name.c_str(), how | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);");
	Check("PlainWrite_Open opens a name found plain never through a link (O_NOFOLLOW), without waiting for a reader or a writer (O_NONBLOCK) and never as a terminal (O_NOCTTY): its open is that exact line, in code (" + writeOpen + ")",
		!writeOpen.empty() && writeFunction.find("/*") == std::string::npos);
	std::string const readFunction = FunctionText(header, "inline HANDLE PlainRead_Open(");
	std::string const readOpen = OnlyCodeLineStarting(readFunction, "int const file = openat(held, name.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);");
	Check("PlainRead_Open opens the file without following a link, without waiting, and never as a terminal: its open is that exact line, in code (" + readOpen + ")",
		!readOpen.empty() && readFunction.find("/*") == std::string::npos);

	for (const char *name : { "plain.glsl", "empty.glsl", "link-out.glsl", "link-in.glsl", "dangling.glsl", "second.glsl", "pipe.glsl", "up" })
	{
		unlink((shaders + "/" + name).c_str());
	}

	unlink((top + "/shaders-linked").c_str());
	rmdir((shaders + "/folder.glsl").c_str());
	rmdir(shaders.c_str());
	unlink((top + "/outside.glsl").c_str());
	unlink((top + "/written.txt").c_str());
	unlink((top + "/swap-write.txt").c_str());
	unlink((top + "/swap-read.txt").c_str());
	Check("the folder made is taken away", rmdir(top.c_str()) == 0);

	printf("%d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
