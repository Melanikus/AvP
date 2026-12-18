// shader_bake: builds the game's shaders into the game. Written 2026-12-12 by Melanikus for the AvP port.
//
// WHY: the game used to compile every shader from its text each time it started, which took most of every start (measured 2026-12-12
// in 5 timed runs: 3.5 to 5.2 s of a 4.9 to 7.5 s start to the menus; built in, the shaders took 0.01 to 0.05 s). Compiling them
// once, while the game is built, and keeping the compiled code inside AvPx.exe takes that away. The text files stay in the shaders
// folder, and they still win: the game uses a built-in shader only when every file it was made from is still the same, byte for byte
// (avpx/renderer/direct3d9/d3_func.cpp, TakeTheBuiltInShader). A shader someone changed is compiled from its text, as it always was.
//
// HOW: the game's build (projects/windows/AvP.vcxproj, target BakeShaders) runs it with no arguments. It works from its own folder, which its project
// gives it (tools\shader_bake\<platform>\<configuration>\): D3DX9_43.dll and D3DCompiler_43.dll beside it, which the build copies there first;
// the repository's avpx\shaders\hlsl folder, found four folders up; and the header it writes beside it, which the build then copies into its own folder. No path
// comes from outside the program, so nothing handed to it can point it at another DLL or another file.
// For each .vsh and .psh in the shaders folder, in name order, it:
//   1. compiles the text with D3DX's own D3DXCompileShader, with the same entry, profile and flags as the game (vs_main or ps_main;
//      avpx/renderer/direct3d9/shader_model.h for the profile; no flags), and notes each file the shader includes;
//   2. compiles the same file with D3DXCompileShaderFromFile, D3DX reading the file and its includes itself (the game's own call until
//      2026-12-18), and stops the build if the two codes differ in a single byte. So the code built in is, by construction and by test,
//      the code the game would have compiled at its start. (Since 2026-12-18 the game compiles a shader itself as step 1 does: avpx/renderer/direct3d9/
//      d3_func.cpp's CompileTheShader reads the file and each file it includes, and hands D3DXCompileShader the bytes.)
//   3. writes the code, and the SHA-256 of each file the shader was made from, into the header, which avpx/renderer/direct3d9/shader_built_in.cpp
//      compiles into the game.
// It stops the build (exit 1, and says why) when a shader doesn't compile, when the two codes differ, or when a file can't be read.
//
// D3DX isn't linked: it's loaded from beside the program, by its full path, so the build uses the very copy the game ships (vcpkg's
// dxsdk-d3dx, copied there by the build), never another one that happens to be on this computer. D3DX then loads D3DCompiler_43.dll from the
// same folder.
//
// Nothing here is hostile input in the usual sense: the shaders are the repository's own. Still, a name the compiler asks to include
// is taken only if it's a plain file name in the shaders folder (no folder, no drive, no ".."), and every file is read whole, once,
// with its size checked first.

#include <windows.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include <d3dx9shader.h>   // the types only: D3DX itself is loaded while this runs (above)

#include "shader_model.h"   // which shader model a file needs, the game's own rule
#include "sha256_stream.h"  // the game's own SHA-256, so the build and the game sum a file the same way

namespace
{
	// The folder this program is in, with a backslash on the end, from Windows itself. Its
	// project puts it in tools\shader_bake\<platform>\<configuration>\ (shader_bake.vcxproj, OutDir), so the repository's top is four folders up.
	// Empty if Windows can't say, or the path is longer than MAX_PATH.
	std::string OwnFolder()
	{
		char path[MAX_PATH + 1];
		DWORD const length = GetModuleFileNameA(NULL, path, sizeof(path));

		// A path that fills the whole buffer was cut short
		if (length == 0 || length >= sizeof(path))
		{
			return std::string();
		}

		std::string const whole(path, length);
		size_t const slash = whole.find_last_of('\\');
		return slash == std::string::npos ? std::string() : whole.substr(0, slash + 1);
	}

	// The biggest shader file this takes. The biggest the game has is about 40 KB; this is room for far more, and a file past it isn't a shader.
	size_t const kMostShaderFileBytes = 4 * 1024 * 1024;

	// A file of the shaders folder, read whole. False if it can't be opened, isn't a plain file, or is bigger than kMostShaderFileBytes.
	bool ReadWholeFile(std::string const &path, std::vector<char> *bytes)
	{
		HANDLE const file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

		if (file == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		LARGE_INTEGER size = {};
		bool good = GetFileType(file) == FILE_TYPE_DISK && GetFileSizeEx(file, &size) && size.QuadPart >= 0 && (unsigned long long)size.QuadPart <= kMostShaderFileBytes;

		if (good)
		{
			bytes->assign((size_t)size.QuadPart, 0);
			DWORD got = 0;
			good = bytes->empty() || (ReadFile(file, bytes->data(), (DWORD)bytes->size(), &got, NULL) && got == bytes->size());
		}

		CloseHandle(file);
		return good;
	}

	// A name the compiler may include: a plain file name, with no folder, drive or ".." in it.
	bool IsPlainFileName(char const *name)
	{
		return name && *name && !strchr(name, '/') && !strchr(name, '\\') && !strchr(name, ':') && !strstr(name, "..");
	}

	// One file a shader was made from, with the SHA-256 of its bytes
	struct MadeFrom
	{
		std::string name;
		unsigned char sha256[32];
	};

	void Sum(std::vector<char> const &bytes, unsigned char out[32])
	{
		Sha256Stream sum;
		Sha256_Start(&sum);
		Sha256_Add(&sum, bytes.data(), bytes.size());
		Sha256_Finish(&sum, out);
	}

	// Gives the compiler each file a shader includes, from the shaders folder, and notes it (once, in the order the compiler first asked).
	class NotingInclude : public ID3DXInclude
	{
	public:
		NotingInclude(std::string const &folder, std::vector<MadeFrom> *files) : folder(folder), files(files), failed(false) {}

		STDMETHOD(Open)(D3DXINCLUDE_TYPE, LPCSTR name, LPCVOID, LPCVOID *data, UINT *bytes)
		{
			std::vector<char> text;

			if (!IsPlainFileName(name) || !data || !bytes || !ReadWholeFile(folder + "\\" + name, &text))
			{
				failed = true;
				fprintf(stderr, "shader_bake: the include '%s' isn't a file of the shaders folder that can be read\n", name ? name : "(no name)");
				return E_FAIL;
			}

			bool seen = false;

			for (MadeFrom const &file : *files)
			{
				seen = seen || file.name == name;
			}

			if (!seen)
			{
				MadeFrom file;
				file.name = name;
				Sum(text, file.sha256);
				files->push_back(file);
			}

			open.push_back(text);
			*data = open.back().data();
			*bytes = (UINT)open.back().size();
			return S_OK;
		}

		STDMETHOD(Close)(LPCVOID)
		{
			return S_OK;   // every text stays in open until the compile is over
		}

		bool Failed() const
		{
			return failed;
		}

	private:
		std::string folder;
		std::vector<MadeFrom> *files;
		std::vector<std::vector<char>> open;   // a vector of vectors: a text's bytes don't move when another is added
		bool failed;
	};

	typedef decltype(&D3DXCompileShader) CompileText;
	typedef decltype(&D3DXCompileShaderFromFileA) CompileFile;

	// A shader as it's built in
	struct Baked
	{
		std::string name;
		std::string profile;
		std::vector<MadeFrom> files;
		std::vector<unsigned char> code;
	};

	// What a compile said, for the build's log
	std::string Messages(ID3DXBuffer *messages)
	{
		if (!messages || !messages->GetBufferPointer() || !messages->GetBufferSize())
		{
			return std::string();
		}

		char const *const text = (char const *)messages->GetBufferPointer();
		return std::string(text, strnlen(text, messages->GetBufferSize()));
	}

	// Compiles one shader both ways (step 1 and 2 above). False, having said why, if either fails or the codes differ.
	bool Bake(CompileText compileText, CompileFile compileFile, std::string const &folder, std::string const &name, Baked *baked)
	{
		bool const vertex = name.size() > 4 && _stricmp(name.c_str() + name.size() - 4, ".vsh") == 0;
		char const *const entry = vertex ? "vs_main" : "ps_main";
		baked->name = name;
		baked->profile = std::string(vertex ? "vs" : "ps") + (ShaderNeedsModel3(name) ? "_3_0" : "_2_0");

		std::string const path = folder + "\\" + name;
		std::vector<char> text;

		if (!ReadWholeFile(path, &text) || text.size() > 0x7fffffffu)
		{
			fprintf(stderr, "shader_bake: %s can't be read\n", path.c_str());
			return false;
		}

		MadeFrom own;
		own.name = name;
		Sum(text, own.sha256);
		baked->files.push_back(own);

		NotingInclude include(folder, &baked->files);
		ID3DXBuffer *code = NULL;
		ID3DXBuffer *messages = NULL;
		HRESULT const fromText = compileText(text.data(), (UINT)text.size(), NULL, &include, entry, baked->profile.c_str(), 0, &code, &messages, NULL);
		std::string const said = Messages(messages);

		if (messages)
		{
			messages->Release();
		}

		if (FAILED(fromText) || include.Failed() || !code || !code->GetBufferPointer())
		{
			fprintf(stderr, "shader_bake: %s doesn't compile (D3DXCompileShader, %s): %s\n", name.c_str(), baked->profile.c_str(), said.c_str());

			if (code)
			{
				code->Release();
			}

			return false;
		}

		unsigned char const *const bytes = (unsigned char const *)code->GetBufferPointer();
		baked->code.assign(bytes, bytes + code->GetBufferSize());
		code->Release();

		// Step 2: D3DX's own reading, on the file itself (the game's own call until 2026-12-18)
		ID3DXBuffer *gameCode = NULL;
		ID3DXBuffer *gameMessages = NULL;
		HRESULT const fromFile = compileFile(path.c_str(), NULL, NULL, entry, baked->profile.c_str(), 0, &gameCode, &gameMessages, NULL);

		if (gameMessages)
		{
			gameMessages->Release();
		}

		bool const same = SUCCEEDED(fromFile) && gameCode && gameCode->GetBufferSize() == baked->code.size() &&
			memcmp(gameCode->GetBufferPointer(), baked->code.data(), baked->code.size()) == 0;

		if (gameCode)
		{
			gameCode->Release();
		}

		if (!same)
		{
			fprintf(stderr, "shader_bake: %s: D3DXCompileShader's code isn't the same as D3DXCompileShaderFromFile's (D3DX's own reading), so it isn't built in\n", name.c_str());
			return false;
		}

		return true;
	}

	// A name that's safe as part of a C++ name: letters and digits as they are, anything else as an underscore
	std::string CppName(std::string const &name)
	{
		std::string out;

		for (char c : name)
		{
			out += ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) ? c : '_';
		}

		return out;
	}

	// The header: one array of code and one list of files a shader, then the table of them all. Its text depends only on the shaders, so
	// the same shaders always give the same header, and the same game.
	std::string Header(std::vector<Baked> const &shaders)
	{
		std::string out = "// Written by tools/shader_bake while the game was built: the game's shaders, compiled. Not in the repository; every build writes\n"
			"// it again from the shaders folder. avpx/renderer/direct3d9/shader_built_in.cpp compiles it into the game.\n\n";
		char number[16];

		for (size_t i = 0; i < shaders.size(); i++)
		{
			std::string const id = CppName(shaders[i].name);
			out += "static const unsigned char kCode_" + id + "[] =\n{";

			for (size_t b = 0; b < shaders[i].code.size(); b++)
			{
				sprintf_s(number, "%s0x%02x,", b % 16 ? " " : "\n\t", shaders[i].code[b]);
				out += number;
			}

			out += "\n};\n\nstatic const BuiltInShaderFile kFiles_" + id + "[] =\n{\n";

			for (MadeFrom const &file : shaders[i].files)
			{
				out += "\t{ \"" + file.name + "\", {";

				for (int b = 0; b < 32; b++)
				{
					sprintf_s(number, "%s0x%02x", b ? ", " : " ", file.sha256[b]);
					out += number;
				}

				out += " } },\n";
			}

			out += "};\n\n";
		}

		out += "static const BuiltInShader kBuiltInShaderList[] =\n{\n";

		for (Baked const &shader : shaders)
		{
			std::string const id = CppName(shader.name);
			out += "\t{ \"" + shader.name + "\", \"" + shader.profile + "\", kFiles_" + id + ", sizeof(kFiles_" + id + ") / sizeof(kFiles_" + id + "[0]), kCode_" + id +
				", sizeof(kCode_" + id + ") },\n";
		}

		out += "};\n";
		return out;
	}

	// Writes the header under another name first, then puts it in place, so a build stopped half way never leaves half a header.
	bool WriteHeader(std::string const &path, std::string const &text)
	{
		std::string const part = path + ".part";
		FILE *file = NULL;

		if (fopen_s(&file, part.c_str(), "wb") != 0 || !file)
		{
			return false;
		}

		bool const written = fwrite(text.data(), 1, text.size(), file) == text.size();
		bool const closed = fclose(file) == 0;
		return written && closed && MoveFileExA(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
	}
}

int main(int argc, char **)
{
	if (argc != 1)
	{
		fprintf(stderr, "shader_bake: takes no arguments: it works from its own folder (shader_bake.cpp, HOW)\n");
		return 1;
	}

	std::string const own = OwnFolder();

	if (own.empty())
	{
		fprintf(stderr, "shader_bake: can't tell which folder it's in\n");
		return 1;
	}

	std::string const folder = own + "..\\..\\..\\..\\avpx\\shaders\\hlsl";
	std::string const header = own + "shader_built_in_data.h";

	// The full path, and the folder's own copy of D3DCompiler_43.dll for D3DX (LOAD_WITH_ALTERED_SEARCH_PATH: its own folder first)
	std::string const d3dxPath = own + "D3DX9_43.dll";
	HMODULE const d3dx = LoadLibraryExA(d3dxPath.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
	CompileText const compileText = d3dx ? (CompileText)GetProcAddress(d3dx, "D3DXCompileShader") : NULL;
	CompileFile const compileFile = d3dx ? (CompileFile)GetProcAddress(d3dx, "D3DXCompileShaderFromFileA") : NULL;

	if (!compileText || !compileFile)
	{
		fprintf(stderr, "shader_bake: %s can't be loaded, or isn't D3DX\n", d3dxPath.c_str());
		return 1;
	}

	std::vector<std::string> names;
	WIN32_FIND_DATAA found;
	HANDLE const search = FindFirstFileA((folder + "\\*").c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
	{
		fprintf(stderr, "shader_bake: the shaders folder %s can't be read\n", folder.c_str());
		return 1;
	}

	do
	{
		std::string const name = found.cFileName;
		bool const shader = name.size() > 4 && (_stricmp(name.c_str() + name.size() - 4, ".vsh") == 0 || _stricmp(name.c_str() + name.size() - 4, ".psh") == 0);

		if (shader && !(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
		{
			names.push_back(name);
		}
	} while (FindNextFileA(search, &found));

	FindClose(search);
	std::sort(names.begin(), names.end());   // name order, so the header is the same whatever order the folder lists them in

	std::vector<Baked> shaders(names.size());

	for (size_t i = 0; i < names.size(); i++)
	{
		if (!Bake(compileText, compileFile, folder, names[i], &shaders[i]))
		{
			return 1;
		}
	}

	if (shaders.empty() || !WriteHeader(header, Header(shaders)))
	{
		fprintf(stderr, "shader_bake: %s\n", shaders.empty() ? "the shaders folder has no shader" : ("the header " + header + " can't be written").c_str());
		return 1;
	}

	size_t codeBytes = 0;

	for (Baked const &shader : shaders)
	{
		codeBytes += shader.code.size();
	}

	printf("shader_bake: %zu shaders built in (%zu bytes of code); each one's code is the same, byte for byte, as D3DXCompileShaderFromFile's, D3DX's own reading\n",
		shaders.size(), codeBytes);
	return 0;
}
