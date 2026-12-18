// The test for what a shader compiled from the game's shaders folder may #include (avpx/renderer/direct3d9/shader_include.h). Written 2026-12-18 for the AvP
// port (the review of AvP #477).
//
// THE BUG. A shader file that isn't the one the game was built with (a mod's, say) was compiled by D3DX from the file itself, and D3DX read
// every file it #included by name, with no size asked and no folder kept to: "../../x", "C:/x" and "\\server\x" were all opened.
//
// WHAT IT TESTS
//
//   1. ShaderInclude_WhyRefused: the game's own kind of name, a plain name in the shaders folder or a folder in it, is opened; a name that
//      climbs out of the folder (".." or what Windows reads as ".."), starts at the top of a disk or names a server, names a drive or a second
//      stream, holds a control character or an empty part, or is a device's name, isn't;
//   2. ShaderIncludeReader, with a reader of the test's own that counts what it is asked: a refused name is never read; at most
//      kMostShaderIncludesOpen included files are open at once, and one more is refused until one is closed; the shader and its includes
//      together hold at most kMostShaderBytesInAll bytes, and one byte more is refused; a file that can't be read is refused; the log's line
//      names the file, a control character in it as '?';
//   3. by reading avpx/renderer/direct3d9/d3_func.cpp: a shader that isn't built in is read through ReadShaderBytes and compiled from its bytes with FileInclude,
//      which reads through ShaderIncludeReader, and no D3DX call reads a shader file by its name.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles it with the settings in tests/shader_include_test.args. Run it from the top of the repository: part 3 reads the
// source from there. It needs no D3DX: the rules are handed the function that reads a file.
//
// RED FIRST: with the rules taken out of shader_include.h (ShaderInclude_WhyRefused always empty, and both mosts as big as a size_t), as
// D3DX's own reading was, every refusal in parts 1 and 2 fails; with d3_func.cpp as it was, part 3 fails.

#include "shader_include.h"

#include <stdint.h>
#include <stdio.h>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

static int checksMade = 0;
static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("%s: %s\n", passed ? "ok" : "FAILED", what.c_str());
	checksMade++;

	if (!passed)
	{
		checksFailed++;
	}
}

// ---- 1. The names

static void TestTheNames()
{
	printf("1. which names may be included\n");

	const char *const opened[] = { "lightShapes.fxh", "sub/x.fxh", "sub\\x.fxh", "a.b.c", "CONSOLE.fxh", "COM10.fxh", "comA.fxh", "nul_x.fxh" };

	for (const char *name : opened)
	{
		Check(ShaderInclude_WhyRefused(name) == 0, std::string("\"") + name + "\" is opened");
	}

	struct Refused
	{
		const char *name;
		const char *word;   // a word the reason holds
	};

	const Refused refused[] = {
		{ "", "no name" },
		{ "../x.fxh", "dot" },
		{ "..\\x.fxh", "dot" },
		{ "a/../../x.fxh", "dot" },
		{ ".. /x.fxh", "dot or a space" },
		{ "...", "dot" },
		{ "./x.fxh", "dot" },
		{ "x.fxh.", "dot" },
		{ "x.fxh ", "space" },
		{ "/x.fxh", "top of a disk" },
		{ "\\x.fxh", "top of a disk" },
		{ "\\\\server\\share\\x.fxh", "server" },
		{ "C:/x.fxh", "drive" },
		{ "C:x.fxh", "drive" },
		{ "x.fxh:hidden", "second stream" },
		{ "a//x.fxh", "no name" },
		{ "a/", "no name" },
		{ "CON", "device" },
		{ "con.fxh", "device" },
		{ "sub/NUL.txt", "device" },
		{ "COM1", "device" },
		{ "lpt9.fxh", "device" },
		{ "CONOUT$", "device" },
		{ "x\ty.fxh", "control character" },
		{ "x\x7f.fxh", "control character" },
	};

	for (const Refused &r : refused)
	{
		const char *const why = ShaderInclude_WhyRefused(r.name);
		Check(why != 0 && strstr(why, r.word) != 0, std::string("\"") + ShaderInclude_ShownName(r.name) + "\" isn't: " + (why ? why : "(opened)"));
	}

	Check(ShaderInclude_WhyRefused(0) != 0, "nor is a name that isn't there");
}

// ---- 2. The reader

// The test's files, by name, and how many times the reader was asked for any
static std::map<std::string, std::vector<char>> files;
static int readsAsked = 0;

static bool ReadTestFile(const char *name, std::vector<char> *bytes)
{
	readsAsked++;
	const auto found = files.find(name);

	if (found == files.end())
	{
		return false;
	}

	*bytes = found->second;
	return true;
}

static void TestTheReader()
{
	printf("2. what one shader's compile may read\n");

	files.clear();
	files["a.fxh"] = std::vector<char>(100, 'a');
	files["../outside.txt"] = std::vector<char>(10, 'o');   // there to be read, if the reader were asked for it
	files["empty.fxh"] = std::vector<char>();

	std::vector<char> bytes;
	std::string why;

	{
		ShaderIncludeReader reader(ReadTestFile, 1000);
		readsAsked = 0;
		Check(!reader.Open("../outside.txt", &bytes, &why) && bytes.empty() && readsAsked == 0,
			"an include of a file outside the shaders folder is refused, and never read");
		Check(why.find("../outside.txt") != std::string::npos && why.find("isn't read") != std::string::npos, "and the log's line names it: " + why);
		Check(reader.OpenNow() == 0 && reader.BytesInAll() == 1000, "and nothing is counted for it");
	}

	{
		ShaderIncludeReader reader(ReadTestFile, 1000);
		bool all = true;

		for (size_t i = 0; i < kMostShaderIncludesOpen; i++)
		{
			all = all && reader.Open("a.fxh", &bytes, &why) && bytes.size() == 100;
		}

		Check(all && reader.OpenNow() == kMostShaderIncludesOpen, "includes inside includes, " + std::to_string(kMostShaderIncludesOpen) + " deep, are read");
		readsAsked = 0;
		Check(!reader.Open("a.fxh", &bytes, &why) && readsAsked == 0 && why.find("open at once") != std::string::npos,
			"one more inside them is refused, and not read: " + why);
		reader.Close();
		Check(reader.Open("a.fxh", &bytes, &why), "and once one is closed, another may be opened");
	}

	{
		ShaderIncludeReader reader(ReadTestFile, 1000);
		files["big.fxh"] = std::vector<char>(kMostShaderBytesInAll - 1000, 'b');
		Check(reader.Open("big.fxh", &bytes, &why) && reader.BytesInAll() == kMostShaderBytesInAll,
			"a shader and its includes of exactly the most bytes in all are read");
		reader.Close();
		Check(!reader.Open("a.fxh", &bytes, &why) && bytes.empty() && why.find("more bytes in all") != std::string::npos,
			"an include past the most in all is refused: " + why);
		Check(reader.Open("empty.fxh", &bytes, &why) && bytes.empty(), "and an empty one still isn't past it");
		Check(reader.BytesInAll() == kMostShaderBytesInAll, "and the count stays at the most");
	}

	{
		ShaderIncludeReader reader(ReadTestFile, kMostShaderBytesInAll + 1);
		Check(!reader.Open("empty.fxh", &bytes, &why), "a shader already past the most in all may include nothing");
	}

	{
		ShaderIncludeReader reader(ReadTestFile, 0);
		Check(!reader.Open("missing.fxh", &bytes, &why) && why.find("can't be read") != std::string::npos, "a file that can't be read is refused: " + why);
		Check(!reader.Open("x\ty/../z", &bytes, &why) && why.find("x?y") != std::string::npos, "a control character in a name shows in the log as '?'");
	}

	{
		ShaderIncludeReader reader(0, 0);
		Check(!reader.Open("a.fxh", &bytes, &why), "with no reader, nothing is read");
	}
}

// ---- 3. d3_func.cpp

static std::string ReadSource(const std::string &name)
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

// The text from a line to the "}" that closes it at the start of a line indented as given
static std::string Stretch(const std::string &source, const std::string &first, const std::string &closing)
{
	const size_t at = source.find(first);
	const size_t end = at == std::string::npos ? std::string::npos : source.find(closing, at);
	return end == std::string::npos ? std::string() : source.substr(at, end - at);
}

static void TestTheRenderer()
{
	printf("3. the Direct3D 9 renderer reads a shader and its includes only this way\n");

	const std::string source = ReadSource("avpx/renderer/direct3d9/d3_func.cpp");
	Check(source.size() > 10000, "avpx/renderer/direct3d9/d3_func.cpp is read (the test runs from the top of the repository)");

	const std::string compile = Stretch(source, "HRESULT CompileTheShader(", "\n\t}\n");
	const std::string include = Stretch(source, "class FileInclude : public ID3DXInclude", "\n\t};\n");

	Check(Count(compile, "ReadShaderBytes(fileName.c_str(), &text)") == 1 && Count(compile, "FileInclude include(ReadShaderBytes, text.size());") == 1 &&
		Count(compile, "&include, entry, profile") == 2, "CompileTheShader reads a shader that isn't built in through ReadShaderBytes, and compiles it with FileInclude");
	Check(Count(include, "reader.Open(fileName, &read, &why)") == 1 && Count(include, "reader.Close();") == 1,
		"FileInclude reads each include through ShaderIncludeReader, and tells it when one is closed");
	Check(Count(source, "D3DXCompileShaderFromFile(") == 0 && Count(source, "D3DXCreateTextureFromFileEx(") == 0,
		"no D3DX call in d3_func.cpp reads a file by its name");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // each line out at once, so a test that stops dead still shows how far it got

	TestTheNames();
	TestTheReader();
	TestTheRenderer();

	printf("%d checks, %d failed\n", checksMade, checksFailed);

	if (checksFailed)
	{
		printf("The shader include test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The shader include test passed");
	return 0;
}
