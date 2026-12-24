// compiled_shader_listing.h: A SHADER COMPILED BY THE GAME'S OWN COMPILER, its code handed over as a listing a test can run. Written 2026-12-24 for the AvP port.
//
// WHY. The game's shader code is made by Microsoft's old D3DX (D3DX9_43: tools/shader_bake compiles every shader with it while the game is built, and a shader
// file that differs from the built-in one is compiled with it when the game starts). What that compiler makes of a right source is not always what the source
// says: a vertex shader has no instruction that picks one of two numbers, so every "this or that", and every small `if`, becomes both sides worked out and
// mixed by 0 or 1, and a side that was "not taken" still spoils the result when it divides by nothing. Reading the source does not show that. So a test
// compiles the shader BY THAT COMPILER, exactly as the game does (the same library, the same call, the same settings), has the code written out as a listing,
// and runs the listing on numbers (tests/shader_listing_run.h).
//
// HOW. CompiledShader_Load once; then CompiledShader_ListingOfFile for a shader of the shaders folder, or CompiledShader_ListingOfText for a few lines that
// call one function of it. Like tests/shader_test.cpp this loads D3DX once it is running, from where the build puts it (that file says why it is loaded from
// there and not linked), so the test must be run from the top of the repository.

#ifndef COMPILED_SHADER_LISTING_H
#define COMPILED_SHADER_LISTING_H

#include <windows.h>
#include <unknwn.h>
#include <stdio.h>
#include <string.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "shader_listing_run.h"

inline char const *const kCompiledShaderLibraryFolder = sizeof(void *) == 8 ? "vcpkg_installed\\x64-windows\\bin" : "vcpkg_installed\\x86-windows\\bin";
inline char const *const kCompiledShaderFolder = "avpx/shaders/hlsl";
inline size_t const kCompiledShaderMostBytes = 1024 * 1024;   // ours: no shader file is near this

// The part of D3DX's buffer that is needed here, in Microsoft's order
struct CompiledShaderBuffer : public IUnknown
{
	virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
	virtual DWORD STDMETHODCALLTYPE GetBufferSize() = 0;
};

// The whole of one file of the shaders folder; empty when it is not there, cannot be read, or is over kCompiledShaderMostBytes
inline std::string CompiledShader_FileText(char const *name)
{
	std::ifstream file((std::filesystem::path(kCompiledShaderFolder) / name).string().c_str(), std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();

	std::string const text = all.str();

	return ((!file.good() && !file.eof()) || text.size() > kCompiledShaderMostBytes) ? std::string() : text;
}

// What D3DX asks for a file a shader takes in (#include), in Microsoft's order. Only a plain name inside the shaders folder is given: the name comes out of
// shader text, which is input
struct CompiledShaderIncludes
{
	virtual HRESULT STDMETHODCALLTYPE Open(int, char const *name, void const *, void const **data, UINT *bytes)
	{
		if (!name || !data || !bytes || !*name || strlen(name) > 64 || strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.") != strlen(name) || strstr(name, ".."))
		{
			return E_FAIL;
		}

		std::string const text = CompiledShader_FileText(name);

		if (text.empty())
		{
			return E_FAIL;
		}

		char *const copy = new char[text.size()];

		memcpy(copy, text.data(), text.size());
		*data = copy;
		*bytes = (UINT)text.size();
		return S_OK;
	}

	virtual HRESULT STDMETHODCALLTYPE Close(void const *data)
	{
		delete[] (char const *)data;
		return S_OK;
	}
};

// D3DXCompileShader (the call the game makes: avpx/renderer/direct3d9/d3_func.cpp) and D3DXDisassembleShader, written out by hand because their header only
// exists after the game has been built
typedef HRESULT (WINAPI *CompiledShaderCompile)(char const *text, UINT length, void const *macros, CompiledShaderIncludes *includes, char const *function, char const *profile,
	DWORD flags, CompiledShaderBuffer **code, CompiledShaderBuffer **messages, IUnknown **constants);
typedef HRESULT (WINAPI *CompiledShaderDisassemble)(DWORD const *code, BOOL colours, char const *comments, CompiledShaderBuffer **text);

inline CompiledShaderCompile compiledShaderCompile = NULL;
inline CompiledShaderDisassemble compiledShaderDisassemble = NULL;

// Loads the compiler. False, and says why, when the library is not where the build puts it
inline bool CompiledShader_Load()
{
	std::string const folder = std::filesystem::absolute(std::filesystem::path(kCompiledShaderLibraryFolder)).string();
	HMODULE const compilerLibrary = LoadLibraryExA((folder + "\\D3DCompiler_43.dll").c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
	HMODULE const d3dx = LoadLibraryExA((folder + "\\D3DX9_43.dll").c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);

	if (!compilerLibrary || !d3dx)
	{
		printf("Couldn't load D3DX9_43.dll from %s. Build the game first, or fetch it as tests.yml does, and run this from the top of the repository.\n", kCompiledShaderLibraryFolder);
		return false;
	}

	compiledShaderCompile = (CompiledShaderCompile)GetProcAddress(d3dx, "D3DXCompileShader");
	compiledShaderDisassemble = (CompiledShaderDisassemble)GetProcAddress(d3dx, "D3DXDisassembleShader");

	if (!compiledShaderCompile || !compiledShaderDisassemble)
	{
		puts("The library has not D3DXCompileShader and D3DXDisassembleShader");
		return false;
	}

	return true;
}

// One shader's text compiled by the game's compiler with the game's settings (flags 0), and the code it made read as a listing. False when any step fails
inline bool CompiledShader_ListingOfText(char const *text, char const *function, char const *profile, ShaderListing *listing)
{
	if (!compiledShaderCompile || !compiledShaderDisassemble)
	{
		return false;
	}

	CompiledShaderIncludes includes;
	CompiledShaderBuffer *code = NULL, *messages = NULL, *written = NULL;
	HRESULT const made = compiledShaderCompile(text, (UINT)strlen(text), NULL, &includes, function, profile, 0, &code, &messages, NULL);
	bool good = SUCCEEDED(made) && code;

	if (messages)
	{
		printf("the compiler says: %.*s\n", (int)messages->GetBufferSize(), (char const *)messages->GetBufferPointer());
		messages->Release();
	}

	if (good)
	{
		good = SUCCEEDED(compiledShaderDisassemble((DWORD const *)code->GetBufferPointer(), FALSE, NULL, &written)) && written;
	}

	if (good)
	{
		std::string why;

		// (the library's own text, taken by its size and no further than its closing zero, so a missing end can't be read past)
		char const *const from = (char const *)written->GetBufferPointer();

		good = ShaderListing_Read(std::string(from, strnlen(from, written->GetBufferSize())), listing, &why);

		if (!good)
		{
			printf("the listing is not run: %s\n", why.c_str());
		}
	}

	if (written)
	{
		written->Release();
	}

	if (code)
	{
		code->Release();
	}

	return good;
}

// A whole shader file of the shaders folder, compiled as the game's own shaders are
inline bool CompiledShader_ListingOfFile(char const *file, char const *function, char const *profile, ShaderListing *listing)
{
	std::string const text = CompiledShader_FileText(file);

	return !text.empty() && CompiledShader_ListingOfText(text.c_str(), function, profile, listing);
}

#endif
