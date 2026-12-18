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
// NO MEMORY TO HOLD THE OPEN FILE (added 2026-12-18 for the AvP port), for PlainRead_Open and for PlainWrite_Open (plain_write_posix.h's other
// body): os_compat_posix.cpp's Posix_HandleOfDescriptor makes the HANDLE with new(std::nothrow), which this test makes fail for one call each.
// Neither is given, the why says so, and the count of the test's open descriptors (/proc/self/fd) is what it was: the descriptor was closed.
// Prints "N ok, M failed".

#include "plain_write.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <new>
#include <string>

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
static std::string Read(const std::string &folder, const std::string &name)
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
		mkdir((shaders + "/folder.glsl").c_str(), 0755) == 0 && symlink("..", (shaders + "/up").c_str()) == 0;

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
	}

	for (const char *name : { "plain.glsl", "empty.glsl", "link-out.glsl", "link-in.glsl", "dangling.glsl", "second.glsl", "pipe.glsl", "up" })
	{
		unlink((shaders + "/" + name).c_str());
	}

	rmdir((shaders + "/folder.glsl").c_str());
	rmdir(shaders.c_str());
	unlink((top + "/outside.glsl").c_str());
	unlink((top + "/written.txt").c_str());
	Check("the folder made is taken away", rmdir(top.c_str()) == 0);

	printf("%d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
