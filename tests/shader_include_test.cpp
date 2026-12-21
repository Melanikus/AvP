// The test for what a shader compiled from the game's shaders folder may #include (avpx/renderer/direct3d9/shader_include.h). Written 2026-12-18 for the AvP
// port (the review of AvP #477).
// Modified 2026-12-18 for the AvP port (the second review of AvP #477): part 4 drives ShaderIncludeBlocks through D3DX itself; part 1 tries
// device names with spaces before their ending, every byte above 127, the longest name and the log's shown names; part 2 prints each check's
// own reason.
//
// THE BUG. A shader file that isn't the one the game was built with (a mod's, say) was compiled by D3DX from the file itself, and D3DX read
// every file it #included by name, with no size asked and no folder kept to: "../../x", "C:/x" and "\\server\x" were all opened.
//
// WHAT IT TESTS
//
//   1. ShaderInclude_WhyRefused: the game's own kind of name, a plain name of one file in the shaders folder, is opened; a name with a / or a \ in it
//      (below the folder, up out of it, the top of a disk, a server: PlainRead_Open's own words, "its name isn't the name of a file in the folder
//      itself"), ".." or what Windows reads as "..", a name that names a drive or a second stream, holds a control character, is a device's name
//      (spaces before its ending too), or is longer than kMostShaderIncludeNameBytes, isn't; the rule of what a name may hold is plain_name.h's
//      (the same one PlainRead_Open holds every name to), and a row asks both the same; ShaderInclude_ShownName shows every byte past the plain letters as '?', and a cut name's length;
//   2. ShaderIncludeReader, with a reader of the test's own that counts what it is asked: a refused name is never read; at most
//      kMostShaderIncludesOpen included files are open at once, and one more is refused until one is closed; the shader and its includes
//      together hold at most kMostShaderBytesInAll bytes, and one byte more is refused; a file that can't be read is refused; the log's line
//      names the file, a control character in it as '?';
//   3. by reading avpx/renderer/direct3d9/d3_func.cpp: a shader that isn't built in is read through ReadShaderBytes and compiled from its
//      bytes with FileInclude, which hands D3DX ShaderIncludeBlocks' blocks, and no D3DX call reads a shader file by its name; ReadShaderBytes
//      opens a file only through plain_write.h's PlainRead_Open (tests/plain_write_test.cpp tries it), so nothing outside the shaders folder
//      is read through a link in it; D3DX's message is cleaned before the log has it;
//   4. ShaderIncludeBlocks, driven by Microsoft's D3DX itself, with an include handler that does what d3_func.cpp's FileInclude does: a
//      shader with includes inside includes compiles to the very same code as D3DX's own reading of the same files on a disk; every block
//      handed to D3DX comes back exactly once, none is left, and none D3DX didn't get is freed, also when an include is refused, when one
//      doesn't compile, when they go too deep, and when the reader runs out of memory (no exception reaches D3DX); a refusal leaves nothing
//      in D3DX's answer; ShaderCompile_ShownMessage cleans D3DX's own message of a shader whose #include names a file with a carriage return
//      and an escape in its name.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles it with the settings in tests/shader_include_test.args. Run it from the top of the repository: part 3 reads the
// source from there, and part 4 loads D3DX from where the build puts it (vcpkg_installed\x86-windows\bin), as tests/shader_test does.
// Parts 1 to 3 need no D3DX: the rules are handed the function that reads a file. Part 4 writes its few small files in a folder of its own
// under the temporary folder, for D3DX's own reading, and takes it away after.
//
// RED FIRST: with the rules taken out of shader_include.h (ShaderInclude_WhyRefused always empty, and both mosts as big as a size_t), as
// D3DX's own reading was, every refusal in parts 1 and 2 fails; with d3_func.cpp as it was, part 3 fails. Part 4 fails with Close freeing
// whatever it is handed, or with Open leaving D3DX's answer as it was on a refusal.

#include "shader_include.h"
#include "plain_name.h"

#include <windows.h>
#include <unknwn.h>
#include <stdint.h>
#include <stdio.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

static int checksMade = 0;
static int checksFailed = 0;

static bool Check(bool passed, const std::string &what)
{
	printf("%s: %s\n", passed ? "ok" : "FAILED", what.c_str());
	checksMade++;

	if (!passed)
	{
		checksFailed++;
	}

	return passed;
}

// ---- 1. The names

static void TestTheNames()
{
	printf("1. which names may be included\n");

	const char *const opened[] = { "lightShapes.fxh", "a.b.c", "CONSOLE.fxh", "COM10.fxh", "comA.fxh", "nul_x.fxh",
		" NULL.fxh", "PRN x.fxh" };

	for (const char *name : opened)
	{
		Check(ShaderInclude_WhyRefused(name) == 0, std::string("\"") + ShaderInclude_ShownName(name) + "\" is opened");
	}

	struct Refused
	{
		const char *name;
		const char *word;   // a word the reason holds
	};

	const Refused refused[] = {
		{ "", "no name" },
		// a / or a \ in a name: below the folder, up out of it, or a folder in it, said in PlainRead_Open's words
		{ "sub/x.fxh", "name of a file in the folder itself" },
		{ "sub\\x.fxh", "name of a file in the folder itself" },
		{ "../x.fxh", "name of a file in the folder itself" },
		{ "..\\x.fxh", "name of a file in the folder itself" },
		{ "a/../../x.fxh", "name of a file in the folder itself" },
		{ ".. /x.fxh", "name of a file in the folder itself" },
		{ "./x.fxh", "name of a file in the folder itself" },
		{ ".", "name of a file in the folder itself" },
		{ "..", "name of a file in the folder itself" },
		{ ".. ", "dot or a space" },
		{ "...", "dot" },
		{ "x.fxh.", "dot" },
		{ "x.fxh ", "space" },
		{ "/x.fxh", "name of a file in the folder itself" },
		{ "\\x.fxh", "name of a file in the folder itself" },
		{ "\\\\server\\share\\x.fxh", "name of a file in the folder itself" },
		{ "C:/x.fxh", "drive" },
		{ "C:x.fxh", "drive" },
		{ "x.fxh:hidden", "second stream" },
		{ "a//x.fxh", "name of a file in the folder itself" },
		{ "a/", "name of a file in the folder itself" },
		{ "CON", "device" },
		{ "con.fxh", "device" },
		{ "sub/NUL.txt", "name of a file in the folder itself" },
		{ "COM1", "device" },
		{ "lpt9.fxh", "device" },
		{ "CONOUT$", "device" },
		{ "PRN", "device" },
		{ "AUX", "device" },
		{ "CONIN$", "device" },
		{ "COM0", "device" },
		{ "LPT0", "device" },
		{ "NUL .fxh", "device" },
		{ "con  .fxh", "device" },
		{ "COM1 .fxh", "device" },
		{ "sub/AUX .txt", "name of a file in the folder itself" },
		{ "AUX  .x", "device" },
		{ "conin$ .x", "device" },
		// a byte above 127: a raised 1, 2 or 3 after COM or LPT in the code pages that have one (Western European, Korean, UTF-8), an
		// acute accent (0xB4, no device in any), and a plain letter in UTF-8 (an e with an accent): each refused before its part is looked
		// at, whatever the code page
		{ "COM\xb9", "above 127" },
		{ "lpt\xb2.fxh", "above 127" },
		{ "LPT\xb3 .fxh", "above 127" },
		{ "COM\xb4.fxh", "above 127" },
		{ "COM\xA9\xF6.fxh", "above 127" },
		{ "LPT\xA9\xF8.fxh", "above 127" },
		{ "COM\xA9\xF7 .fxh", "above 127" },
		{ "sub/COM\xA9\xF7 .fxh", "name of a file in the folder itself" },
		{ "COM\xC2\xB9.fxh", "above 127" },
		{ "LPT\xC2\xB2", "above 127" },
		{ "caf\xC3\xA9.fxh", "above 127" },
		{ "x\ty.fxh", "control character" },
		{ "x\x7f.fxh", "control character" },
	};

	for (const Refused &r : refused)
	{
		const char *const why = ShaderInclude_WhyRefused(r.name);
		Check(why != 0 && strstr(why, r.word) != 0, std::string("\"") + ShaderInclude_ShownName(r.name) + "\" isn't: " + (why ? why : "(opened)"));
	}

	Check(ShaderInclude_WhyRefused(0) != 0, "nor is a name that isn't there");

	// the rule is plain_name.h's, the one PlainRead_Open holds every name to: where an include's name has no ':' and is not too long, both say the same
	for (const char *name : { "x.fxh", "con", "NUL .fxh", "x.", ".. ", "..", "a/b", "a\\b", "COM\xb9", "x\ty", "sub/NUL" })
	{
		const char *const rule = PlainName_WhyRefused(name, strlen(name));
		const char *const here = ShaderInclude_WhyRefused(name);
		Check((rule == 0) == (here == 0) && (rule == 0 || strcmp(rule, here) == 0), std::string("\"") + ShaderInclude_ShownName(name) + "\" is judged the same by plain_name.h and by the include rules: " + (rule ? rule : "(opened)"));
	}

	// The game's own shaders: every #include "<name>" in avpx/shaders/hlsl is let in (the test runs from the top of the repository)
	size_t includesFound = 0;
	std::string includesRefused;
	std::error_code error;

	for (std::filesystem::directory_iterator at("avpx/shaders/hlsl", error), end; !error && at != end; at.increment(error))
	{
		std::ifstream file(at->path(), std::ios::binary);
		std::string line;

		while (std::getline(file, line))
		{
			const size_t hash = line.find_first_not_of(" \t");

			if (hash == std::string::npos || line.compare(hash, 1, "#") != 0 || line.find("include", hash) != line.find_first_not_of(" \t", hash + 1))
			{
				continue;
			}

			const size_t open = line.find('"');
			const size_t close = open == std::string::npos ? std::string::npos : line.find('"', open + 1);

			if (close != std::string::npos)
			{
				const std::string name = line.substr(open + 1, close - open - 1);
				includesFound++;
				includesRefused += ShaderInclude_WhyRefused(name.c_str()) ? " " + name : std::string();
			}
		}
	}

	Check(!error && includesFound > 40 && includesRefused.empty(), "every #include of the game's own shaders is let in (" + std::to_string(includesFound) +
		" found" + (includesRefused.empty() ? std::string() : "; refused:" + includesRefused) + ")");

	// The longest name, and one byte past it: the reason names the most. A device's name at the start doesn't change which is found.
	std::string const longest(kMostShaderIncludeNameBytes, 'a');
	std::string const tooLong = longest + "a";
	std::string const deviceThenMore = "nul" + std::string(65536, 'a');
	const char *const whyTooLong = ShaderInclude_WhyRefused(tooLong.c_str());
	Check(ShaderInclude_WhyRefused(longest.c_str()) == 0, "a name of exactly " + std::to_string(kMostShaderIncludeNameBytes) + " bytes is opened");
	Check(whyTooLong != 0 && strstr(whyTooLong, std::to_string(kMostShaderIncludeNameBytes).c_str()) != 0,
		"one byte longer isn't, and the reason says the most: " + std::string(whyTooLong ? whyTooLong : "(opened)"));
	Check(ShaderInclude_WhyRefused(deviceThenMore.c_str()) != 0, "nor is \"nul\" and 65536 letters after it");

	// The names as the log shows them
	Check(ShaderInclude_ShownName("x\xe2\x80\xa8y") == "x???y", "a name's bytes above 127 (U+2028, a line break to some viewers) show as '?'");
	Check(ShaderInclude_ShownName("x\ry\x1b") == "x?y?", "and so do its control characters");
	Check(ShaderInclude_ShownName(std::string(260, 'b').c_str()) == std::string(260, 'b'), "a name of 260 bytes is shown whole");
	std::string const shownLong = ShaderInclude_ShownName((std::string(260, 'b') + "c").c_str());
	Check(shownLong.compare(0, 260, std::string(260, 'b')) == 0 && shownLong.find("c") == std::string::npos &&
		shownLong.find("261 bytes in all") != std::string::npos, "a longer one is cut at 260, and says how long it was: ..." +
		shownLong.substr(shownLong.size() > 30 ? shownLong.size() - 30 : 0));
	Check(ShaderInclude_ShownName(0) == "(no name)", "and no name shows as that");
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
		bool const refused = !reader.Open("a.fxh", &bytes, &why) && readsAsked == 0 && why.find("open at once") != std::string::npos;
		Check(refused, "one more inside them is refused, and not read: " + why);
		reader.Close();
		Check(reader.Open("a.fxh", &bytes, &why), "and once one is closed, another may be opened");
	}

	{
		ShaderIncludeReader reader(ReadTestFile, 1000);
		files["big.fxh"] = std::vector<char>(kMostShaderBytesInAll - 1000, 'b');
		Check(reader.Open("big.fxh", &bytes, &why) && reader.BytesInAll() == kMostShaderBytesInAll,
			"a shader and its includes of exactly the most bytes in all are read");
		reader.Close();
		bool const refused = !reader.Open("a.fxh", &bytes, &why) && bytes.empty() && why.find("more bytes in all") != std::string::npos;
		Check(refused, "an include past the most in all is refused: " + why);
		Check(reader.Open("empty.fxh", &bytes, &why) && bytes.empty(), "and an empty one still isn't past it");
		Check(reader.BytesInAll() == kMostShaderBytesInAll, "and the count stays at the most");
	}

	{
		ShaderIncludeReader reader(ReadTestFile, kMostShaderBytesInAll + 1);
		Check(!reader.Open("empty.fxh", &bytes, &why), "a shader already past the most in all may include nothing");
	}

	{
		ShaderIncludeReader reader(ReadTestFile, 0);
		bool const refused = !reader.Open("missing.fxh", &bytes, &why) && why.find("can't be read") != std::string::npos;
		Check(refused, "a file that can't be read is refused: " + why);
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
	const std::string read = Stretch(source, "bool ReadShaderBytes(const char *name, std::vector<char> *bytes)", "\n\t}\n");

	Check(Count(compile, "ReadShaderBytes(fileName.c_str(), &text)") == 1 && Count(compile, "FileInclude include(ReadShaderBytes, text.size());") == 1 &&
		Count(compile, "&include, entry, profile") == 2, "CompileTheShader reads a shader that isn't built in through ReadShaderBytes, and compiles it with FileInclude");
	Check(Count(include, "ShaderIncludeBlocks blocks;") == 1 && Count(include, "blocks.Open(fileName, data, bytes, &why)") == 1 &&
		Count(include, "blocks.Close(data);") == 1 && Count(include, "delete") == 0 && Count(include, "catch (const std::bad_alloc &)") == 1,
		"FileInclude hands D3DX ShaderIncludeBlocks' blocks, gives each back through it, frees nothing itself, and lets no exception through");
	Check(Count(read, "~ClosedAtTheEnd() { CloseHandle(handle); }") == 1 && Count(read, "} const held = { file };") == 1 &&
		Count(read, "CloseHandle(") == 1, "ReadShaderBytes closes its file however it returns (a guard's destructor), also when memory runs out "
		"in bytes->assign, and never closes it a second time");
	Check(Count(read, "PlainRead_Open(shaderPath.substr(0, shaderPath.size() - 1), name, &why)") == 1 && Count(read, "CreateFile") == 0 &&
		Count(read, "ReadFile(file,") == 1, "ReadShaderBytes opens a shader file only through PlainRead_Open, which refuses a link, a junction or a second "
		"name that leads out of the shaders folder, and reads through the handle it gives back, never by a plain CreateFile");
	Check(Count(source, "D3DXCompileShaderFromFile(") == 0 && Count(source, "D3DXCreateTextureFromFileEx(") == 0,
		"no D3DX call in d3_func.cpp reads a file by its name");
	Check(Count(source, "LogErrorString(ShaderCompile_ShownMessage((const char *)pErrors->GetBufferPointer(), pErrors->GetBufferSize()));") == 2 &&
		Count(source, "pErrors->GetBufferPointer()") == 2, "both of D3DX's messages are cleaned before the log has them, and none is logged as it came");
}

// ---- 4. ShaderIncludeBlocks, driven by D3DX

// Where the build puts Microsoft's libraries for the 32-bit game, as tests/shader_test.cpp finds them. D3DX loads the second one itself.
// (added 2026-12-21: a 64-bit program cannot load a 32-bit DLL, so the 64-bit test, built by sanitize.ps1 -Platform x64 or tests/build.ps1 -Platform x64, loads the 64-bit D3DX that the same port installs in vcpkg_installed\\x64-windows\\bin)
static char const *const LibraryFolder = sizeof(void *) == 8 ? "vcpkg_installed\\x64-windows\\bin" : "vcpkg_installed\\x86-windows\\bin";

// D3DX's types, written out by hand as tests/shader_test.cpp does (their header only exists after the game has been built). The part of
// ID3DXBuffer that's needed here, and ID3DXInclude's two calls, each in Microsoft's order.
struct CompilerBuffer : public IUnknown
{
	virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
	virtual DWORD STDMETHODCALLTYPE GetBufferSize() = 0;
};

struct IncludeForD3DX
{
	virtual HRESULT STDMETHODCALLTYPE Open(int type, const char *name, const void *parent, const void **data, UINT *bytes) = 0;
	virtual HRESULT STDMETHODCALLTYPE Close(const void *data) = 0;
};

// D3DXCompileShader (the game's call: the shader's text from memory, each include through the handler) and D3DXCompileShaderFromFileA
// (D3DX's own reading of the files on a disk, the game's call before AvP #477)
typedef HRESULT (WINAPI *CompileFromText)(char const *text, UINT length, void const *macros, IncludeForD3DX *includes, char const *function,
	char const *profile, DWORD flags, CompilerBuffer **code, CompilerBuffer **messages, IUnknown **constants);
typedef HRESULT (WINAPI *CompileFromFile)(char const *file, void const *macros, void *includes, char const *function, char const *profile,
	DWORD flags, CompilerBuffer **code, CompilerBuffer **messages, IUnknown **constants);

static HMODULE LoadFromBuild(char const *name)
{
	std::string const path = std::filesystem::absolute(std::filesystem::path(LibraryFolder) / name).string();

	return LoadLibraryExA(path.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
}

// What d3_func.cpp's FileInclude does with ShaderIncludeBlocks, and a count of each call D3DX makes
class TestInclude : public IncludeForD3DX
{
public:
	TestInclude(ShaderIncludeReader::ReadFileFunction read, size_t shaderBytes) : blocks(read, shaderBytes) {}

	HRESULT STDMETHODCALLTYPE Open(int, const char *name, const void *, const void **data, UINT *bytes) override
	{
		opens++;
		std::string why;
		ShaderIncludeBlocks::Answer const answer = blocks.Open(name, data, bytes, &why);

		if (answer == ShaderIncludeBlocks::kServed)
		{
			served++;
			return S_OK;
		}

		lastWhy = why;
		outOfMemory += answer == ShaderIncludeBlocks::kOutOfMemory ? 1 : 0;
		return answer == ShaderIncludeBlocks::kOutOfMemory ? E_OUTOFMEMORY : E_FAIL;
	}

	HRESULT STDMETHODCALLTYPE Close(const void *data) override
	{
		closes++;
		notOurs += blocks.Close(data) ? 0 : 1;
		return S_OK;
	}

	ShaderIncludeBlocks blocks;
	int opens = 0;
	int served = 0;
	int closes = 0;
	int notOurs = 0;       // Close called with a block that wasn't handed out, or was already given back
	int outOfMemory = 0;
	std::string lastWhy;
};

// A reader that has run out of memory
static bool ReadWithNoMemory(const char *, std::vector<char> *)
{
	throw std::bad_alloc();
}

// One compile of the test's file <name> through the handler; true when it compiled. Its code, if it compiled, in *code; D3DX's message in
// *message.
static bool CompileThroughBlocks(CompileFromText compile, TestInclude *include, const std::string &name, std::vector<char> *code, std::string *message)
{
	std::vector<char> const &text = files[name];
	CompilerBuffer *made = 0;
	CompilerBuffer *messages = 0;
	HRESULT const compiled = compile(text.empty() ? "" : &text[0], (UINT)text.size(), NULL, include, "ps_main", "ps_2_0", 0, &made, &messages, NULL);

	code->clear();
	message->clear();

	if (made)
	{
		code->assign((const char *)made->GetBufferPointer(), (const char *)made->GetBufferPointer() + made->GetBufferSize());
		made->Release();
	}

	if (messages)
	{
		message->assign((const char *)messages->GetBufferPointer(), messages->GetBufferSize());
		messages->Release();
	}

	return SUCCEEDED(compiled) && made != 0;
}

// Every block given back once, none left, and none given back that wasn't handed out
static bool AllBack(const TestInclude &include)
{
	return include.closes == include.served && include.notOurs == 0 && include.blocks.Held() == 0;
}

static std::string Counted(const TestInclude &include)
{
	return " (asked " + std::to_string(include.opens) + ", served " + std::to_string(include.served) + ", given back " +
		std::to_string(include.closes) + ", not ours " + std::to_string(include.notOurs) + ", still held " + std::to_string(include.blocks.Held()) + ")";
}

static void Put(const char *name, const char *text)
{
	files[name] = std::vector<char>(text, text + strlen(text));
}

static void TestTheBlocks()
{
	printf("4. the blocks handed to D3DX, with D3DX itself\n");

	HMODULE const compilerLibrary = LoadFromBuild("D3DCompiler_43.dll");   // first, so D3DX gets the build's own when it asks by name
	HMODULE const d3dx = LoadFromBuild("D3DX9_43.dll");
	CompileFromText const compile = d3dx ? (CompileFromText)GetProcAddress(d3dx, "D3DXCompileShader") : 0;
	CompileFromFile const compileFile = d3dx ? (CompileFromFile)GetProcAddress(d3dx, "D3DXCompileShaderFromFileA") : 0;

	if (!Check(compilerLibrary && compile && compileFile, std::string("D3DX and its two compiles are loaded from ") + LibraryFolder +
		" (build the game first, or fetch them as tests.yml does, and run this from the top of the repository)"))
	{
		return;
	}

	files.clear();
	readsAsked = 0;
	Put("main.psh", "#include \"a.fxh\"\n#include \"b.fxh\"\nfloat4 ps_main(float2 uv : TEXCOORD0) : COLOR\n{\n\treturn Shade(uv);\n}\n");
	Put("a.fxh", "#include \"b.fxh\"\nfloat4 Shade(float2 uv)\n{\n\treturn float4(Half(uv.x), Half(uv.y), 0, 1);\n}\n");
	Put("b.fxh", "#ifndef B_FXH\n#define B_FXH\nfloat Half(float x)\n{\n\treturn x * 0.5;\n}\n#endif\n");
	std::vector<char> code;
	std::string message;

	{
		TestInclude include(ReadTestFile, files["main.psh"].size());
		bool const compiled = CompileThroughBlocks(compile, &include, "main.psh", &code, &message);
		Check(compiled && include.served == 3, "a shader with an include inside an include, and one file included twice, compiles" + Counted(include));
		Check(AllBack(include), "every block handed to D3DX came back exactly once, and none is left" + Counted(include));

		// D3DX's own reading of the same three files on a disk, in a folder of the test's own
		std::filesystem::path const folder = std::filesystem::temp_directory_path() / ("avp_shader_include_test_" + std::to_string(GetCurrentProcessId()));
		std::error_code ignored;
		std::filesystem::create_directories(folder, ignored);

		for (const char *name : { "main.psh", "a.fxh", "b.fxh" })
		{
			std::ofstream((folder / name).string(), std::ios::binary).write(&files[name][0], (std::streamsize)files[name].size());
		}

		CompilerBuffer *theirs = 0;
		HRESULT const read = compileFile((folder / "main.psh").string().c_str(), NULL, NULL, "ps_main", "ps_2_0", 0, &theirs, NULL, NULL);
		bool const same = SUCCEEDED(read) && theirs && theirs->GetBufferSize() == code.size() && !code.empty() &&
			memcmp(theirs->GetBufferPointer(), &code[0], code.size()) == 0;
		Check(same, "and its code is the very same, byte for byte, as D3DX's own reading of the files on a disk gives (" + std::to_string(code.size()) +
			" bytes)");

		if (theirs)
		{
			theirs->Release();
		}

		std::filesystem::remove_all(folder, ignored);
	}

	{
		Put("outside.psh", "#include \"c.fxh\"\nfloat4 ps_main() : COLOR { return 0; }\n");
		Put("c.fxh", "#include \"../outside.txt\"\n");
		files["../outside.txt"] = std::vector<char>(10, 'o');   // there to be read, if the reader were asked for it
		TestInclude include(ReadTestFile, files["outside.psh"].size());
		readsAsked = 0;
		bool const compiled = CompileThroughBlocks(compile, &include, "outside.psh", &code, &message);
		Check(!compiled && include.served == 1 && readsAsked == 1 && include.lastWhy.find("../outside.txt") != std::string::npos,
			"an include of a file outside the folder, one deep, fails the compile and is never read: " + include.lastWhy);
		Check(AllBack(include), "and every block handed out came back, none for the refusal" + Counted(include));
	}

	{
		Put("stops.psh", "#include \"e1.fxh\"\nfloat4 ps_main() : COLOR { return 0; }\n");
		Put("e1.fxh", "#include \"e2.fxh\"\n");
		Put("e2.fxh", "#error made-up stop\n");
		TestInclude include(ReadTestFile, files["stops.psh"].size());
		bool const compiled = CompileThroughBlocks(compile, &include, "stops.psh", &code, &message);
		Check(!compiled && include.served == 2 && message.find("made-up stop") != std::string::npos,
			"an include two deep that doesn't compile fails the shader, and D3DX says why");
		Check(AllBack(include), "and its blocks all came back" + Counted(include));
	}

	{
		Put("deep.psh", "#include \"self.fxh\"\nfloat4 ps_main() : COLOR { return 0; }\n");
		Put("self.fxh", "#include \"self.fxh\"\n");
		TestInclude include(ReadTestFile, files["deep.psh"].size());
		bool const compiled = CompileThroughBlocks(compile, &include, "deep.psh", &code, &message);
		Check(!compiled && include.served == (int)kMostShaderIncludesOpen && include.lastWhy.find("open at once") != std::string::npos,
			"a file that includes itself is served " + std::to_string(kMostShaderIncludesOpen) + " deep, then refused: " + include.lastWhy);
		Check(AllBack(include), "and its blocks all came back" + Counted(include));
	}

	{
		TestInclude include(ReadWithNoMemory, files["main.psh"].size());
		bool const compiled = CompileThroughBlocks(compile, &include, "main.psh", &code, &message);
		Check(!compiled && include.outOfMemory == 1 && include.served == 0, "a reader out of memory fails the compile with no exception through D3DX" +
			Counted(include));
		Check(AllBack(include), "and nothing is held for it" + Counted(include));
	}

	{
		// Straight to the blocks, as D3DX would call them
		files["ten.fxh"] = std::vector<char>(10, 't');
		ShaderIncludeBlocks blocks(ReadTestFile, 0);
		std::string why;
		const void *data = (const void *)(uintptr_t)0xDEAD0001;   // an address no one handed out
		UINT bytes = 7;
		Check(blocks.Open("../x.fxh", &data, &bytes, &why) == ShaderIncludeBlocks::kRefused && data == 0 && bytes == 0,
			"a refused include leaves nothing in D3DX's answer, whatever was there");
		Check(!blocks.Close((const void *)(uintptr_t)0xDEAD0001) && blocks.Held() == 0, "a block that was never handed out isn't freed");
		Check(blocks.Open("ten.fxh", &data, &bytes, &why) == ShaderIncludeBlocks::kServed && bytes == 10 && ((const char *)data)[10] == 0 &&
			blocks.Held() == 1, "a served one holds the file and a zero after it");
		Check(blocks.Close(data) && !blocks.Close(data) && blocks.Held() == 0, "it is given back once; the second time, nothing is freed");
		Check(blocks.Open("ten.fxh", &data, 0, &why) == ShaderIncludeBlocks::kRefused && blocks.Held() == 0, "with nowhere for the count, nothing is read");
		Check(blocks.Open("ten.fxh", &data, &bytes, &why) == ShaderIncludeBlocks::kServed, "and a block D3DX never gives back is the blocks' own to free");
	}

	{
		// D3DX's own message, cleaned: an #include whose name holds a carriage return and a terminal's escape. The handler refuses it, and
		// D3DX's message quotes the name as it was written. (An #error's words don't do: D3DX drops a carriage return from them itself.)
		Put("message.psh", "#include \"x\rError: made-up line \x1b[2J.fxh\"\nfloat4 ps_main() : COLOR { return 0; }\n");
		TestInclude include(ReadTestFile, files["message.psh"].size());
		bool const compiled = CompileThroughBlocks(compile, &include, "message.psh", &code, &message);
		std::string const shown = ShaderCompile_ShownMessage(message.c_str(), message.size());
		bool clean = true;

		for (size_t i = 0; i < shown.size(); i++)
		{
			unsigned char const c = (unsigned char)shown[i];
			clean = clean && ((c >= 32 && c < 127) || c == '\n' || (c == '\r' && i + 1 < shown.size() && shown[i + 1] == '\n'));
		}

		Check(!compiled && include.served == 0 && message.find("x\rError") != std::string::npos && message.find('\x1b') != std::string::npos,
			"D3DX's own message holds the name's carriage return and escape as they were written");
		Check(clean && shown.find("x?Error: made-up line ?[2J.fxh") != std::string::npos, "and as the log shows it, neither is there: " +
			shown.substr(0, shown.find('\n')));
	}

	{
		std::vector<char> const noZero = { 'a', 'b', 'c', 'd', 'e' };   // a buffer with no zero after it: only its size is read
		Check(ShaderCompile_ShownMessage(&noZero[0], noZero.size()) == "abcde", "a message is read to its buffer's size, and no further");
		Check(ShaderCompile_ShownMessage("ab\0cd", 5) == "ab", "and to its first zero");
		Check(ShaderCompile_ShownMessage("a\r\nb\rc\x1b\xe2!", 9) == "a\r\nb?c??!", "its line ends stay; a lone carriage return, an escape and a byte above 127 show as '?'");
		std::string const longMessage(kMostShaderMessageBytes + 10, 'x');
		std::string const cut = ShaderCompile_ShownMessage(longMessage.c_str(), longMessage.size());
		Check(cut.compare(0, kMostShaderMessageBytes + 1, std::string(kMostShaderMessageBytes, 'x') + "\n") == 0 &&
			cut.find(std::to_string(kMostShaderMessageBytes + 10) + " bytes in all") != std::string::npos,
			"a message past the most is cut there, with a line that says how long it was");
		Check(ShaderCompile_ShownMessage(0, 10) == "(no message)", "and no message shows as that");
	}
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // each line out at once, so a test that stops dead still shows how far it got

	TestTheNames();
	TestTheReader();
	TestTheRenderer();
	TestTheBlocks();

	printf("%d checks, %d failed\n", checksMade, checksFailed);

	if (checksFailed)
	{
		printf("The shader include test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The shader include test passed");
	return 0;
}
