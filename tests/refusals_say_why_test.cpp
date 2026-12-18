// The test that every refusal of a level says why in the level's log. Written 2026-12-12 for the AvP port.
//
// WHY
//
// A level file the game refuses stops with "Error loading", and its log is where a map maker finds out what to change. About a hundred
// of the checks that refuse a level said nothing at all: they set the file's error_code, and the log was silent. Each now says what was
// refused and why, through RefuseTheLevelFor or RefuseTheLevel (chunk.hpp), and a file refused before its chunks are read says it in its
// own line (mishchnk.cpp). This test holds the game's code to that, so a new check can't refuse a level in silence again.
//
// WHAT IT TESTS
//
// It reads the game's own source, every .cpp, .c, .h, .hpp and .inl under 3dc and win32. Each line that refuses a level by setting
// error_code to one of the CHUNK_FAILED_ codes has to be RefuseTheLevel's own (chunk.cpp, which writes the line it's given), or come
// right after a line that writes the reason to the log (LogErrorStringC, or SayWhyTheFileCantBeRead in mishchnk.cpp), one or two lines
// up. Each one that isn't is named with its file and line. What's after // on a line is a comment, and isn't looked at.
//
// What each line says is tested by running the code: Rebecca's test, test 57, and the tests of each check.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this on its own. The program gives back a non-zero result if anything failed.

#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <stdio.h>
#include <string>
#include <system_error>
#include <vector>

static int checks = 0;
static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	checks++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// The repository's top: /FC in this test's settings makes __FILE__ the whole path of this file, which is in tests
static std::string Top()
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	return tests == std::string::npos ? std::string() : path.substr(0, tests);
}

// Its name is its own on purpose (renamed from ReadFile 2026-12-12 for the AvP port): Snyk Code joins functions by name across the whole
// repository, so a helper named like a Windows call turns every one of the game's Windows ReadFile calls into this one
static std::string RefusalsTestFileText(std::string const &path)
{
	std::ifstream file(path.c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

// A line's code, without its line end and without a comment after //
static std::string CodeOf(std::string line)
{
	if (!line.empty() && line.back() == '\r')
	{
		line.pop_back();
	}

	std::string::size_type const comment = line.find("//");
	return comment == std::string::npos ? line : line.substr(0, comment);
}

// Whether a line's code sets error_code to a refusal: "error_code", then "=", then a CHUNK_FAILED_ code ("==" is a comparison, not this)
static bool Refuses(std::string const &code)
{
	static std::regex const refusal("error_code[ \t]*=[ \t]*CHUNK_FAILED");
	return std::regex_search(code, refusal);
}

// Whether a line's code writes a reason to the level's log
static bool SaysWhy(std::string const &code)
{
	return code.find("LogErrorStringC(") != std::string::npos || code.find("LogErrorStringC (") != std::string::npos ||
		code.find("SayWhyTheFileCantBeRead(") != std::string::npos;
}

// What a file's text holds: the refusals that say nothing, as "<name>:<line number>: <the line>", and how many are RefuseTheLevel's own
struct Found
{
	std::vector<std::string> silent;
	int refuseTheLevels = 0;
};

static void LookIn(std::string const &text, std::string const &name, Found *found)
{
	std::vector<std::string> codes;
	std::istringstream lines(text);
	std::string line;
	std::string function;

	while (std::getline(lines, line))
	{
		codes.push_back(CodeOf(line));
	}

	for (size_t i = 0; i < codes.size(); i++)
	{
		std::string const &code = codes[i];

		// a function starts at the first column with its name, as every function in the game's code does
		if (!code.empty() && code[0] != ' ' && code[0] != '\t' && code.find('(') != std::string::npos)
		{
			function = code;
		}

		if (!Refuses(code))
		{
			continue;
		}

		if (function.find("void RefuseTheLevel(Chunk * where, char const * line)") == 0)
		{
			found->refuseTheLevels++;
			continue;
		}

		bool const said = (i >= 1 && SaysWhy(codes[i - 1])) || (i >= 2 && SaysWhy(codes[i - 2]));

		if (!said)
		{
			found->silent.push_back(name + ":" + std::to_string(i + 1) + ": " + code.substr(0, 160));
		}
	}
}

static bool IsSource(std::filesystem::path const &path)
{
	std::string extension = path.extension().string();

	for (char &c : extension)
	{
		c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c | 0x20) : c;
	}

	return extension == ".cpp" || extension == ".c" || extension == ".h" || extension == ".hpp" || extension == ".inl";
}

// How many silent refusals a made-up text holds
static size_t SilentIn(std::string const &text)
{
	Found found;
	LookIn(text, "made up", &found);
	return found.silent.size();
}

int main()
{
	puts("The refusals the test looks for (so it can't pass by finding nothing):");
	Check(SilentIn("\tif (x)\n\t{\n\t\tParent_File->error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;\n\t}\n") == 1,
		"it finds a refusal that says nothing");
	Check(SilentIn("\t\terror_code=CHUNK_FAILED_ON_LOAD;\r\n") == 1 && SilentIn("\tGetRootChunk()->error_code =  CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;\n") == 1,
		"with no spaces round its =, or more than one, and through any chunk");
	Check(SilentIn("\t\tLogErrorStringC(line);\n\t\terror_code = CHUNK_FAILED_ON_LOAD;\n") == 0 &&
		SilentIn("\t\tSayWhyTheFileCantBeRead(file_name, \"why\");\n\t\tdelete[] buffer;\n\t\terror_code = CHUNK_FAILED_ON_LOAD;\n") == 0,
		"and not one that comes one or two lines after the log's line");
	Check(SilentIn("\t\tLogErrorStringC(line);\n\t\tx = 1;\n\t\ty = 2;\n\t\terror_code = CHUNK_FAILED_ON_LOAD;\n") == 1,
		"but does find one three lines after it");
	Check(SilentIn("\tif (file.error_code == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED)\n") == 0 &&
		SilentIn("\t// error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED was set here\n") == 0,
		"nor a comparison, nor a comment");
	Check(SilentIn("void RefuseTheLevel(Chunk * where, char const * line)\n{\n\troot->error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;\n}\n") == 0 &&
		SilentIn("void SomethingElse(Chunk * where, char const * line)\n{\n\troot->error_code = CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED;\n}\n") == 1,
		"and only RefuseTheLevel's own line is let through by where it is");

	puts("The game's source (3dc and win32):");

	std::string const top = Top();
	Found found;
	size_t sourceFiles = 0;

	for (char const *folder : { "avpx", "projects" })
	{
		std::error_code error;
		std::filesystem::recursive_directory_iterator walk(std::filesystem::path(top + folder), error);

		for (; !error && walk != std::filesystem::recursive_directory_iterator(); walk.increment(error))
		{
			std::error_code asked;

			if (!walk->is_regular_file(asked) || asked || !IsSource(walk->path()))
			{
				continue;
			}

			sourceFiles++;
			std::string const name = walk->path().lexically_relative(std::filesystem::path(top)).generic_string();
			LookIn(RefusalsTestFileText(walk->path().string()), name, &found);
		}

		Check(!error, std::string("the walk of ") + folder + " went through to its end");
	}

	Check(sourceFiles > 500, "it read the game's source files, " + std::to_string(sourceFiles) + " of them (more than 500, so it read the real tree)");
	Check(found.refuseTheLevels == 1, "it found RefuseTheLevel's own line in chunk.cpp, once (" + std::to_string(found.refuseTheLevels) + ")");

	for (std::string const &one : found.silent)
	{
		printf("    says nothing: %s\n", one.c_str());
	}

	Check(found.silent.empty(), "every refusal in the game says why: " + std::to_string(found.silent.size()) + " say nothing (each named above)");

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
