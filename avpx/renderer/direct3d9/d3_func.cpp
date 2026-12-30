// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// d3_func.cpp: THE DIRECT3D 9 RENDERER. It starts Direct3D 9 (InitialiseDirect3D), shows each frame (FlipBuffers), and answers the R_ calls
// of avpx/renderer/shared/renderer.h with the card: pictures, buffers, shaders, draws and the card's settings. Without it the Windows game built
// with USE_D3D9 draws nothing. READ FIRST: avpx/renderer/shared/renderer.h, then the folder's README. The values from outside that reach it are
// the settings file's (the screen size) and the game's own pictures and shader files.

// Modified 2026-11-03 for the AvP port:
//   the debug text that prints a matrix is written with a size limit, so it always fits;
//   DirectX error codes are turned into text by our own DxErrorToString (the DirectX SDK library is gone);
//   the menu font's letters are limited to what its texture can hold
// Modified 2026-11-05 for the AvP port:
//   a square picture with all its smaller copies, for a hand-made relief map, which asks the card first and looks at what it made
// Modified 2026-11-04 for the AvP port:
//   makes the list and the shader for shadow prisms kept between frames
//   waiting for the graphics card to come back asks it again each time round, so it can't wait forever, and the wait ends if
//   the player closes the game. A buffer that couldn't be made can't be locked
// Modified 2026-11-04 for the AvP port:
//   a texture smaller than a picture or film needs is refused, because writing the picture into it ran past its end

// Modified 2026-11-05 for the AvP port:
//   the settings file can't say where shaders come from
//   in a Hudson run, the log says which pixel shader file was compiled
// Modified 2026-11-06 for the AvP port:
//   the marine's shoulder lamp has a shader of its own, and a way of blending that brightens what's already there
//   the painted lamp's glint has a shader of its own
//   the log says where a Hudson run's window went
// Modified 2026-11-07 for the AvP port:
//   error messages name this file by hand, from the top of the repository, instead of with __FILE__, which put the whole folder
//   it was built in, with the name of whoever built it, into the game
// Modified 2026-11-09 for the AvP port:
//   with -dev -windowed, a test copy draws at the largest of the screen's modes that fits its half of the screen (window_slot.h),
//   not at the settings' size, which stays as it is
// Modified 2026-11-14 for the AvP port:
//   the chosen video adapter is stored before the video mode and the depth formats are looked up on it, so they're asked of that
//   adapter and not of adapter 0
// Modified 2026-11-18 for the AvP port:
//   the screen list's buffers hold 65536 corners, 16384 quads, the most its 16-bit index numbers reach: the level editor draws every letter of
//   its panels as a quad, and at 2560 x 1440 they filled the 4096 the game had, so letters and boxes were left out. The game draws as it did.
// Modified 2026-12-06 for the AvP port:
//   the gun and the hands with the sun on them load a pair of shaders of their own (d3d_render.cpp, THE SUN ON THE GUN)
// Modified 2026-12-12 for the AvP port:
//   a shader the game was built with is taken from the game itself (shader_built_in.h), not compiled at the start, when every file it was
//   made from is still the same; a changed one is compiled from its text, as before
// Modified 2026-12-09 for the AvP port:
//   R_ForgetTexture leaves a stage's record at "not known" (kTextureNotKnown, an id no picture has), where it left NO_TEXTURE, the white
//   picture's own id: a forgotten stage then asked for the white picture was never given it, and kept what other code had put there
// Modified 2026-12-18 for the AvP port:
//   the console commands r_togglewireframe, r_setfov, r_texlist and fcull are gone with the console they were typed into, which was never
//   shown, and so are ToggleWireframe, SetFov and ToggleFrustumCull, which only they ran
#include "d3_func.h"
#include "render_start.h"   // what every renderer makes when it starts: the declarations, the effects and the buffers (moved out of this file 2026-12-15 for the AvP port)
#include "plain_write_picture.h"   // a picture is written only through plain_write.h, never through a link (card 6, Tao 1)
#include "underwater_view.h"   // the look under AvPx's water: its pair of shaders, loaded with the others (added 2026-12-05 for the AvP port)
#include "device_reset_hooks.h"   // what else lives on the card alone, let go in ReleaseVolatileResources
#include "height_fog.h"   // the height fog's readable depth buffer, set at a frame's start (added 2026-12-22 for the AvP port)
#include "snow_tint.h"    // the snow's alpha test: the frame right after the snow, put back at the scene's end (added 2026-12-22 for the AvP port)
#include "hudson.h"
#include "window_slot.h"
#include "surface_normals.h"
#include "shadow_volumes_card.h"
#include "frame_timing.h"
#include "shadow_debug.h"
#include "surface_pictures.h"
#include "texture_relief.h"
#include "shader_model.h"
#include "shader_built_in.h"   // the shaders compiled while the game was built (TakeTheBuiltInShader)
#include "card_shader_limits.h"   // the one line the log says about what the card says it can run (added 2026-12-24 for the AvP port)
#include "shader_folder.h"   // which shaders folder this exe reads: its own shaders-<name> beside the game, or shaders (added 2026-12-23 for the AvP port)
#include "shader_refuse.h"   // the developer's word that makes the game take some shaders as refused by the card (-rendershaderrefuse=; added 2026-12-23 for the AvP port)
#include "shader_include.h"   // what a shader compiled from the shaders folder may #include (FileInclude; added 2026-12-18 for the AvP port)
#include "FileStream.h"   // a picture file read by name (R_CreateTextureFromFile; added 2026-12-18 for the AvP port)
#include "sha256_stream.h"
#include "FmvCutscenes.h"
#include "chunk_load.hpp" // c++ header which ignores class definitions/member functions if __cplusplus is not defined ?
#include "logstring.h"
#include "ConfigFile.h"
#include "Fonts.h"
#include <XInput.h> // XInput API
#include "user_profile.h"
#include "console.h"
#include "texture_size_check.h"
#include "render_seam.h"
#include "render_tripwire.h"
#include "screen_size.h"   // the settings' screen size, held to what a screen can be (added 2026-12-24 for the AvP port)
#include "platform_gl.h"   // -rendergl: an OpenGL context on the window in place of the device (added 2026-12-15 for the AvP port)
#include "one_pixel_picture.h"
#include "echo_sense.h"
#include "editor_sky_map.h"   // EditorSkyMap_LetGo: the level editor's Sky Map's shaders and picture, let go with the card

// This file's name in the error log, written by hand. __FILE__ would give the whole folder it was built in (C:\Users\<name>\...),
// and that would go into the game for anyone to read. tools/check-package-imports.ps1 refuses a package that names any such folder.
static const char kThisFile[] = "avpx/renderer/direct3d9/d3_func.cpp";

// RenderListInit: makes the render lists the frame's polygons are gathered in (avpx/renderer/shared/d3d_render.cpp).
extern void RenderListInit();
// RenderListDeInit: lets go of them when the renderer stops (the same file).
extern void RenderListDeInit();
// ThisFramesRenderingHasBegun: the drawing code's start of a frame (avpx/renderer/shared/d3d_render.cpp).
extern void ThisFramesRenderingHasBegun(void);
// ThisFramesRenderingHasFinished: and its end.
extern void ThisFramesRenderingHasFinished(void);
// hWndMain: the game's main window.
extern HWND hWndMain;
// WindowMode: WindowModeFullScreen or WindowModeSubWindow (a window), as avpx/platform/shared/platform.h names them.
extern int WindowMode;
// ChangeWindowsSize: makes the game's window this many pixels across and down (avpx/platform/windows/win_proj.cpp).
extern void ChangeWindowsSize(uint32_t width, uint32_t height);
// IsDemoVersion: whether this is the demo of the game (avpx/game/main/game.cpp).
extern bool IsDemoVersion();

// IntroFont_Light: the menus' light font (avpx/game/menus/menu_gfx.cpp).
extern AVPIndexedFont IntroFont_Light;

// The size of the vertex and index buffers is in render_start.h (modified 2026-12-15 for the AvP port: it was here), and a corner's size in render_common.h

// LastError: Direct3D's last answer this file checked, kept for the log line that names it.
static HRESULT LastError;
// NO_TEXTURE: the id of the plain white picture, set when a polygon has no picture of its own.
texID_t NO_TEXTURE = 0;
// MISSING_TEXTURE: the id of the stand-in picture drawn where a picture is missing.
texID_t MISSING_TEXTURE = 1;

// keep track of set render states
static bool	D3DAlphaBlendEnable;
// D3DSrcBlend: the source blend last set on the card, so ChangeTranslucencyMode sets it only when it changes.
D3DBLEND D3DSrcBlend;
// D3DDestBlend: the same for the destination blend.
D3DBLEND D3DDestBlend;
// CurrentRenderStates: the game's record of the card's settings (renderStates.h), so a setting is sent only when it changes.
RENDERSTATES CurrentRenderStates;
// D3DAlphaTestEnable: whether the alpha test is on, as last set. No code reads it now.
bool D3DAlphaTestEnable = FALSE;
// D3DStencilEnable: whether the stencil test is on, as last set.
static bool D3DStencilEnable;
// D3DStencilFunc: the stencil test last set. No code reads it now.
D3DCMPFUNC D3DStencilFunc;
// D3DZFunc: the depth test last set (SetRenderStateDefaults).
static D3DCMPFUNC D3DZFunc;

// VideoModeColourDepth: the colour depth, in bits, of the video mode in use (read by avpx/game/hud/davehook.cpp).
int	VideoModeColourDepth;
// NumAvailableVideoModes: how many video modes the card offers.
int	NumAvailableVideoModes;
// d3d: the renderer's record (buffers, shaders, matrices, the view) with Direct3D 9's own parts: the device and the list of adapters.
D3DINFO d3d;
// usingStencil: no code reads it now.
bool usingStencil = false;

// The shaders folder is "shaders/" beside the game, or "shaders-<name>/" for an exe named AvPx-<name>.exe, when that folder is there (shader_folder.h). It used to come from
// the settings file, and a file someone shared could point it at another computer, so that the game fetched shaders from there and ran them. It is worked out from the exe's
// own file name alone, and tests/settings_file_test.cpp keeps the settings file, the command line and the environment out of it. Each function that needs it asks for it
// when it runs (ShaderFolder_ForThisExe), after the switch to the game folder.

// R_SetShaderTextSource (renderer.h): null in the game, so shaders come from the shaders folder; the level editor sets it to its own baked-in text
static R_ShaderTextSource shaderTextSource = nullptr;

// R_SetShaderTextSource: see renderer.h and the line above.
void R_SetShaderTextSource(R_ShaderTextSource source)
{
	shaderTextSource = source;
}

// R_SetBuiltInShaders (renderer.h): none in the level editor; the game's own start gives the list its build made (shader_built_in.h)
static const BuiltInShader *builtInShaders = nullptr;
// builtInShaderCount: how many shaders builtInShaders holds (0 with none).
static size_t builtInShaderCount = 0;

// R_SetBuiltInShaders: see renderer.h and the line above. A null list holds none.
void R_SetBuiltInShaders(const BuiltInShader *shaders, size_t count)
{
	builtInShaders = shaders;
	builtInShaderCount = shaders ? count : 0;
}

// What this file keeps to itself: the two ways a shader's #include is served, and the shader made from the game's own built-in copy.
namespace
{
	// #include "x.fxh" in a shader compiled from text: served by the same source, as D3DX's own handler reads it beside a shader file. Nothing from the disk.
	class TextSourceInclude : public ID3DXInclude
	{
	public:
		// Open: D3DX asks for an included file: served from the same source text, by the include rules (shader_include.h).
		STDMETHOD(Open)(D3DXINCLUDE_TYPE, LPCSTR fileName, LPCVOID, LPCVOID *data, UINT *bytes)
		{
			const char *text = nullptr;
			size_t length = 0;

			if (!shaderTextSource || !fileName || !data || !bytes || !shaderTextSource(fileName, &text, &length) || !text || length > 0x7fffffffu)
			{
				return E_FAIL;
			}

			*data = text;
			*bytes = (UINT)length;
			return S_OK;
		}

		// Close: nothing to give back: the text is the source's own.
		STDMETHOD(Close)(LPCVOID)
		{
			return S_OK;   // the text is the source's own, never freed here
		}
	};

	// The biggest shader file the game reads, to check it against its built-in copy or to compile it from its text. The biggest it has is
	// about 40 KB. A file past this isn't read at all, so its shader isn't compiled, and the log says so.
	size_t const kMostShaderFileBytes = 4 * 1024 * 1024;

	// The bytes of <name>, a shader or a file one includes, as the compile would read them: the source's text when one is set, else the file
	// shaders/<name>, read whole if it's a plain file inside the shaders folder, with one name, no bigger than kMostShaderFileBytes. False
	// when there are none to be had. The file is opened by plain_write.h's PlainRead_Open, which judges what is open, never the name: a
	// link or a junction inside the shaders folder that leads out of it, or a second name (a hard link) of a file elsewhere, is refused, and
	// the log says why. (Changed 2026-12-18 for the AvP port, the second review of AvP #477: a plain CreateFile followed them to any file.)
	bool ReadShaderBytes(const char *name, std::vector<char> *bytes)
	{
		if (shaderTextSource)
		{
			const char *text = nullptr;
			size_t length = 0;

			if (!shaderTextSource(name, &text, &length) || !text || length > kMostShaderFileBytes)
			{
				return false;
			}

			bytes->assign(text, text + length);
			return true;
		}

		std::string const &shaderPath = ShaderFolder_ForThisExe();
		std::string why;
		HANDLE const file = PlainRead_Open(shaderPath.substr(0, shaderPath.size() - 1), name, &why);   // the folder: shaderPath without its /

		if (file == INVALID_HANDLE_VALUE)
		{
			if (!why.empty())
			{
				LogErrorString("A shader file isn't read: " + shaderPath + ShaderInclude_ShownName(name) + ": " + why, __LINE__, kThisFile);
			}

			return false;
		}

		// The file is closed however this returns: bytes->assign throws when memory runs out, and ShaderIncludeBlocks takes that as an answer
		// the game goes on from (changed 2026-12-18 for the AvP port, the review on PR #482: the handle was left open on that path)
		struct ClosedAtTheEnd
		{
			HANDLE handle;
			~ClosedAtTheEnd() { CloseHandle(handle); }
		} const held = { file };

		LARGE_INTEGER size = {};
		bool read = GetFileType(file) == FILE_TYPE_DISK && GetFileSizeEx(file, &size) && size.QuadPart >= 0 && (unsigned long long)size.QuadPart <= kMostShaderFileBytes;

		if (read)
		{
			bytes->assign((size_t)size.QuadPart, 0);
			DWORD got = 0;
			read = bytes->empty() || (ReadFile(file, &(*bytes)[0], (DWORD)bytes->size(), &got, NULL) && got == bytes->size());
		}

		return read;
	}

	// #include "x.fxh" in a shader compiled from the shaders folder: each file read through ReadShaderBytes (a plain file inside the folder, with
	// one name, its size asked of the open file, at most kMostShaderFileBytes) and held first to shader_include.h's rules (a plain name inside the folder, at most
	// so many open at once, at most so many bytes in all). A refused include fails the compile, and the log says which file and why. D3DX
	// reads nothing from the disk itself. (Added 2026-12-18 for the AvP port: D3DX's own reading opened any name an #include gave.)
	// The blocks D3DX is handed are shader_include.h's ShaderIncludeBlocks: each is freed once, when D3DX gives it back or when this goes, and
	// no exception goes back through D3DX's code. (Changed 2026-12-18 for the AvP port, the second review of AvP #477: Close freed whatever
	// address it was handed, and running out of memory threw through D3DX.)
	class FileInclude : public ID3DXInclude
	{
	public:
		FileInclude(ShaderIncludeReader::ReadFileFunction read, size_t shaderBytes) : blocks(read, shaderBytes) {}   // reads the included files with read, a shader of shaderBytes bytes at most

		// Open: D3DX asks for an included file: served by ShaderIncludeBlocks, by its rules (shader_include.h); a refusal is said in the log, and
		// running out of memory is an answer, never an exception through D3DX.
		STDMETHOD(Open)(D3DXINCLUDE_TYPE, LPCSTR fileName, LPCVOID, LPCVOID *data, UINT *bytes)
		{
			try
			{
				std::string why;
				ShaderIncludeBlocks::Answer const answer = blocks.Open(fileName, data, bytes, &why);

				if (answer == ShaderIncludeBlocks::kServed)
				{
					return S_OK;
				}

				if (answer == ShaderIncludeBlocks::kOutOfMemory)
				{
					why = "A shader include isn't read: there's no memory left for it";
				}

				LogErrorString(why, __LINE__, kThisFile);
				return answer == ShaderIncludeBlocks::kOutOfMemory ? E_OUTOFMEMORY : E_FAIL;
			}
			catch (const std::bad_alloc &)
			{
				return E_OUTOFMEMORY;   // the log's line couldn't be made: no line, rather than an exception through D3DX
			}
		}

		// Close: D3DX gives a block back.
		STDMETHOD(Close)(LPCVOID data)
		{
			blocks.Close(data);   // freed only if it is a block handed out here and not yet given back
			return S_OK;
		}

	private:
		ShaderIncludeBlocks blocks;
	};

	// The shader <fileName>'s code, taken from the game itself (shader_built_in.h) and not compiled, when the game was built with it for this
	// profile and every file it was made from is still the same, by SHA-256: its own file and each one it includes. The code is then exactly
	// what compiling those files gives (tools/shader_bake proves that, byte for byte, every time the game is built). False, with nothing made,
	// when there's no such shader or a file has changed: the caller then compiles it from its text, as the game always did, and the log says why.
	bool TakeTheBuiltInShader(const std::string &fileName, const char *profile, LPD3DXBUFFER *code)
	{
		const BuiltInShader *shader = nullptr;

		for (size_t i = 0; i < builtInShaderCount && !shader; i++)
		{
			if (fileName == builtInShaders[i].name && strcmp(profile, builtInShaders[i].profile) == 0)
			{
				shader = &builtInShaders[i];
			}
		}

		if (!shader)
		{
			if (builtInShaderCount)
			{
				LogString("shader " + fileName + ": the game wasn't built with it, so it's compiled from its text");
			}

			return false;
		}

		std::vector<char> bytes;

		for (size_t f = 0; f < shader->fileCount; f++)
		{
			unsigned char sum[32];
			Sha256Stream stream;
			bool const got = ReadShaderBytes(shader->files[f].name, &bytes);

			if (got)
			{
				Sha256_Start(&stream);
				Sha256_Add(&stream, bytes.empty() ? nullptr : &bytes[0], bytes.size());
				Sha256_Finish(&stream, sum);
			}

			if (!got || memcmp(sum, shader->files[f].sha256, sizeof(sum)) != 0)
			{
				LogString("shader " + fileName + ": " + shader->files[f].name + " isn't the file the game was built with, so it's compiled from its text");
				return false;
			}
		}

		// The buffer is handed back only once it holds the code, so a false answer never leaves one in *code for the caller to lose
		LPD3DXBUFFER made = nullptr;

		if (shader->codeBytes > 0xffffffffu || FAILED(D3DXCreateBuffer((DWORD)shader->codeBytes, &made)) || !made)
		{
			return false;
		}

		// A buffer with no room in it can't happen, but if it did, it's let go here
		if (!made->GetBufferPointer())
		{
			made->Release();
			return false;
		}

		memcpy(made->GetBufferPointer(), shader->code, shader->codeBytes);
		*code = made;
		LogString("shader " + fileName + ": built in, unchanged");
		return true;
	}

	// The shader <fileName> compiled: from the source's text when one is set (D3DXCompileShader, the in-memory form of the call below), else from its file as always.
	//
	// Its constant table (where each of the shader's settings goes) is then asked for on its own, with D3DXCONSTTABLE_LARGEADDRESSAWARE (added
	// 2026-12-12 for the AvP port). WHY: the game may use 4 GB of addresses, not 2 (Large Address Aware). D3DX hands out a "handle" for each setting,
	// and a handle may also be a setting's name; D3DX tells the two apart by the top bit of the address. So a table that lands above 2 GB gave handles
	// D3DX itself then read as names, and the game crashed in GetConstantDesc (a test build that kept every address below 2 GB taken did, every run).
	// With the flag a handle is always a handle, and a name can't be used in its place: the game never does, it asks for each setting by its number.
	HRESULT CompileTheShader(const std::string &fileName, const std::string &actualPath, const char *entry, const char *profile, LPD3DXBUFFER *code, LPD3DXBUFFER *errors,
		LPD3DXCONSTANTTABLE *constants)
	{
		HRESULT compiled = E_FAIL;

		if (TakeTheBuiltInShader(fileName, profile, code))
		{
			compiled = S_OK;   // the code the game was built with, for files that haven't changed
		}
		else if (shaderTextSource)
		{
			const char *text = nullptr;
			size_t length = 0;

			if (!shaderTextSource(fileName.c_str(), &text, &length) || !text || length > 0x7fffffffu)
			{
				LogErrorString("No shader '" + fileName + "' among the ones built in", __LINE__, kThisFile);
				return E_FAIL;
			}

			TextSourceInclude include;

			compiled = D3DXCompileShader(text, (UINT)length, NULL, &include, entry, profile, 0, code, errors, NULL);
		}
		else
		{
			// A shader file that isn't the one the game was built with (a mod's, say): its bytes read through ReadShaderBytes, and each file it
			// includes through FileInclude, so no file past kMostShaderFileBytes, no include outside the shaders folder, and no more than
			// kMostShaderBytesInAll in all is read. (Changed 2026-12-18 for the AvP port: D3DXCompileShaderFromFile read the file, and each it
			// included, by name, with no size asked.)
			std::vector<char> text;

			if (!ReadShaderBytes(fileName.c_str(), &text))
			{
				LogErrorString("The shader file '" + actualPath + "' isn't compiled: it can't be read as a plain file inside the shaders folder, with one name, of at most " +
					std::to_string(kMostShaderFileBytes) + " bytes", __LINE__, kThisFile);
				return E_FAIL;
			}

			FileInclude include(ReadShaderBytes, text.size());

			compiled = D3DXCompileShader(text.empty() ? "" : &text[0], (UINT)text.size(), NULL, &include, entry, profile, 0, code, errors, NULL);
		}

		if (FAILED(compiled) || !constants)
		{
			return compiled;
		}

		*constants = NULL;

		HRESULT const table = (*code && (*code)->GetBufferPointer()) ?
			D3DXGetShaderConstantTableEx((const DWORD *)(*code)->GetBufferPointer(), D3DXCONSTTABLE_LARGEADDRESSAWARE, constants) : E_FAIL;

		if (FAILED(table) || !*constants)
		{
			// no table: the shader isn't used, as when it doesn't compile (the caller then sees the failure)
			LogErrorString("No constant table for the shader '" + fileName + "'", __LINE__, kThisFile);

			if (*code)
			{
				(*code)->Release();
				*code = NULL;
			}

			return FAILED(table) ? table : E_FAIL;
		}

		return S_OK;
	}
}
// videoModeDescription: the chosen video mode, in words for the options menu.
std::string videoModeDescription;

// CreateVolatileResources: defined below.
bool CreateVolatileResources();
// ReleaseVolatileResources: defined below.
bool ReleaseVolatileResources();
// SetRenderStateDefaults: defined below.
bool SetRenderStateDefaults();
// bRunning: false once the game is being closed (avpx/game/main/winmain.cpp).
extern bool bRunning;

// kMaxTextureStages: how many texture stages setTextureArray keeps a record of.
const int kMaxTextureStages = 8;
// setTextureArray: the picture this file last set on each stage, by R_SetTexture; kTextureNotKnown where it can't say.
std::vector<texID_t> setTextureArray;
// What the record above says of a stage when it can't say what the card holds there (R_ForgetTexture): an id no picture has. A picture's id is
// its place in the texture manager's list, which never reaches the largest number a size_t holds, so R_SetTexture always gives that stage the
// picture it is asked for next, the white NO_TEXTURE one too.
static texID_t const kTextureNotKnown = (texID_t)-1;

// should really not be here, use MARINE_FOV from vision.cpp instead
const int kDefaultFOV = 75;

// nDrawIndexedPrimCalls: the indexed draws made this frame, put back to 0 when a frame starts. No code reads it now (its line in
// R_EndScene is commented out).
uint32_t nDrawIndexedPrimCalls = 0;

// byte order macros for A8R8G8B8 d3d texture
enum
{
	BO_BLUE,
	BO_GREEN,
	BO_RED,
	BO_ALPHA
};

// list of allowed display formats
const D3DFORMAT DisplayFormats[] =
{
	D3DFMT_X8R8G8B8,
	D3DFMT_A8R8G8B8,
	D3DFMT_R8G8B8/*,
	D3DFMT_A1R5G5B5,
	D3DFMT_X1R5G5B5,
	D3DFMT_R5G6B5*/
};

// 16 bit formats
const D3DFORMAT DisplayFormats16[] =
{
	D3DFMT_R8G8B8/*,
	D3DFMT_A1R5G5B5,
	D3DFMT_X1R5G5B5,
	D3DFMT_R5G6B5*/
};

// 32 bit formats
const D3DFORMAT DisplayFormats32[] =
{
	D3DFMT_X8R8G8B8,
	D3DFMT_A8R8G8B8
};

// list of allowed depth buffer formats, best first. The first two have the stencil bits that shadows need. With any of the others
// shadows turn themselves off, and the game runs as it always has.
const D3DFORMAT DepthFormats[] =
{
	D3DFMT_D24S8,
	D3DFMT_D24FS8,
	D3DFMT_D32,
	D3DFMT_D24X8,
	D3DFMT_D16
};

// TGA header structure
#pragma pack(1)
// TGA_HEADER: the 18-byte head of a TGA picture file, packed as the file holds it.
struct TGA_HEADER
{
	char		idlength;
	char		colourmaptype;
	char		datatypecode;
	int16_t		colourmaporigin;
	int16_t 	colourmaplength;
	char		colourmapdepth;
	int16_t		x_origin;
	int16_t		y_origin;
	int16_t		width;
	int16_t		height;
	char		bitsperpixel;
	char		imagedescriptor;
};
#pragma pack()

// TgaHeader: a TGA head, all zeros.
static TGA_HEADER TgaHeader = {0};

// IsPowerOf2: whether i is a power of two (0 counts as one).
bool IsPowerOf2(int i)
{
	if ((i & -i) == i) {
		return true;
	}
	else return false;
}

// NearestSuperiorPow2: twice the largest power of two in i: the power of two above i (5 gives 8, and 8 gives 16, not 8); 0 gives 0.
int NearestSuperiorPow2(int i)
{
	int x = ((i - 1) & i);
	return x ? NearestSuperiorPow2(x) : i << 1;
}

// XPercentToScreen: a percent of the screen's width, in pixels.
uint32_t XPercentToScreen(float percent)
{
	return ((((float)ScreenDescriptorBlock.SDB_Width) / 100) * percent);
}

// YPercentToScreen: a percent of the screen's height, in pixels.
uint32_t YPercentToScreen(float percent)
{
	return ((((float)ScreenDescriptorBlock.SDB_Height) / 100) * percent);
}

// R_GetScreenWidth: the screen's width in pixels.
uint32_t R_GetScreenWidth()
{
	return ScreenDescriptorBlock.SDB_Width;
}

// ReleaseVolatileResources: lets go of everything kept on the card alone (the editor's, the timing's, the shadows', the dynamic pictures and
// the dynamic buffers), so the device can be reset.
bool ReleaseVolatileResources()
{
	// first, what parts of the program outside the game keep on the card alone (device_reset_hooks.h: the level editor's live picker panes' depth surface and
	// state block), before the game's own textures they may hold are let go: a reset with any of it held is refused
	DeviceReset_ReleaseAll();

	extern void ReleaseEditorGroupQueries();
	ReleaseEditorGroupQueries();   // the editor's occlusion queries (R_SetEditorWorldTriangles groups): default-pool, outstanding between frames
	extern void ReleaseEditorPictures();
	ReleaseEditorPictures();   // the editor's pictures on the card (R_SetEditorPicture): made again from their kept copies when next drawn
	FrameTiming_Release();
	ShadowCapture_GiveUp();
	extern void ToyShadows_ReleaseTargets();
	ToyShadows_ReleaseTargets();

	Tex_ReleaseDynamicTextures();

	SAFE_DELETE(d3d.mainVB);
	SurfaceNormals_Release();
	ShadowVolumesCard_Release();
	SAFE_DELETE(d3d.mainIB);

	SAFE_DELETE(d3d.orthoVB);
	SAFE_DELETE(d3d.orthoIB);

	SAFE_DELETE(d3d.particleVB);
	SAFE_DELETE(d3d.particleIB);

	SAFE_DELETE(d3d.decalVB);
	SAFE_DELETE(d3d.decalIB);

	return true;
}
/*
bool IsSphereInFrustum(Sphere_t &sphere)
{
	// calculate our distances to each of the planes
	for (int i = 0; i < 6; ++i) 
	{
		if (D3DXPlaneDotCoord(&d3d.frustumPlanes[i], &sphere.position) + sphere.radius < 0)
		{
			// Outside the frustum, reject it!
			return false;
		}
	}

	// otherwise we are fully in view
	return true;
}
*/
bool CheckPointIsInFrustum(D3DXVECTOR3 *point)
{
	// check if point is in front of each plane
	for (int i = 0; i < 6; i++)
	{
		if (D3DXPlaneDotCoord(&d3d.frustumPlanes[i], point) < 0.0f)
		{
			// its outside
			return false;
		}
	}

	// return here if the point is entirely within
	return true;
}

// call per frame after we've updated view and projection matrixes
void BuildFrustum()
{
	D3DXMATRIX viewProjection;
	D3DXMatrixMultiply(&viewProjection, &d3d.matView, &d3d.matProjection);

	// Left plane
	d3d.frustumPlanes[0].a = viewProjection._14 + viewProjection._11;
	d3d.frustumPlanes[0].b = viewProjection._24 + viewProjection._21;
	d3d.frustumPlanes[0].c = viewProjection._34 + viewProjection._31;
	d3d.frustumPlanes[0].d = viewProjection._44 + viewProjection._41;

	// Right plane
	d3d.frustumPlanes[1].a = viewProjection._14 - viewProjection._11;
	d3d.frustumPlanes[1].b = viewProjection._24 - viewProjection._21;
	d3d.frustumPlanes[1].c = viewProjection._34 - viewProjection._31;
	d3d.frustumPlanes[1].d = viewProjection._44 - viewProjection._41;

	// Top plane
	d3d.frustumPlanes[2].a = viewProjection._14 - viewProjection._12;
	d3d.frustumPlanes[2].b = viewProjection._24 - viewProjection._22;
	d3d.frustumPlanes[2].c = viewProjection._34 - viewProjection._32;
	d3d.frustumPlanes[2].d = viewProjection._44 - viewProjection._42;

	// Bottom plane
	d3d.frustumPlanes[3].a = viewProjection._14 + viewProjection._12;
	d3d.frustumPlanes[3].b = viewProjection._24 + viewProjection._22;
	d3d.frustumPlanes[3].c = viewProjection._34 + viewProjection._32;
	d3d.frustumPlanes[3].d = viewProjection._44 + viewProjection._42;

	// Near plane
	d3d.frustumPlanes[4].a = viewProjection._13;
	d3d.frustumPlanes[4].b = viewProjection._23;
	d3d.frustumPlanes[4].c = viewProjection._33;
	d3d.frustumPlanes[4].d = viewProjection._43;

	// Far plane
	d3d.frustumPlanes[5].a = viewProjection._14 - viewProjection._13;
	d3d.frustumPlanes[5].b = viewProjection._24 - viewProjection._23;
	d3d.frustumPlanes[5].c = viewProjection._34 - viewProjection._33;
	d3d.frustumPlanes[5].d = viewProjection._44 - viewProjection._43;

	// Normalize planes
	for (int i = 0; i < 6; i++)
	{
		D3DXPlaneNormalize(&d3d.frustumPlanes[i], &d3d.frustumPlanes[i]);
	}
}

// R_BeginScene: starts a frame. A lost device is waited for and reset (with what lives on the card made again); false when this frame must
// not be drawn. A run with no screen only puts the draw count back.
bool R_BeginScene()
{
	ProcessorStageClock clock(kProcessorBeginScene);

	// A run with no screen (-renderheadless, render_tripwire.h) has no card to lose, no scene and nothing to clear: the frame starts
	// with only the game's own count put back. Added 2026-12-03 for the AvP port.
	if (Headless)
	{
		nDrawIndexedPrimCalls = 0;
		return true;
	}

	// check for lost device
	LastError = d3d.lpD3DDevice->TestCooperativeLevel();

	// (a test's loss, asked for at this frame: device_reset_hooks.h. Everything on the card alone is let go of and the device truly reset, so one thing still held is
	// refused here as it would be then; a refusal goes on into the wait below, as a real one)
	if (DeviceReset_AskedNow() && SUCCEEDED(LastError))
	{
		ReleaseVolatileResources();
		LastError = d3d.lpD3DDevice->Reset(&d3d.d3dpp);
		LogDebugString(SUCCEEDED(LastError) ? "A device loss was asked for (-renderloseat=): the device is reset" : "A device loss was asked for (-renderloseat=): THE RESET WAS REFUSED, something on the card is still held");
	}

	if (FAILED(LastError))
	{
		// release dynamic vertex and index buffers and dynamic textures
		ReleaseVolatileResources();

		// disable XInput
		XInputEnable(false);

		// these are so that a long wait says each thing once, and doesn't fill the log 20 times a second
		bool saidLost = false;
		bool saidResetting = false;
		bool saidCantReset = false;

		while (1)
		{
			CheckForWindowsMessages();

			// The player closed the game while waiting. The frame doesn't start, and the game's main loop ends.
			if (!bRunning)
			{
				return false;
			}

			// The answer changes as the wait goes on, so it has to be asked again each time round
			LastError = d3d.lpD3DDevice->TestCooperativeLevel();

			if (SUCCEEDED(LastError))
			{
				// It came back by itself, and only needs what was let go of above. That's done below.
				break;
			}
			else if (D3DERR_DEVICENOTRESET == LastError)
			{
				if (!saidResetting)
				{
					LogDebugString("Releasing resources for a device reset...");
					saidResetting = true;
				}

				if (FAILED(d3d.lpD3DDevice->Reset(&d3d.d3dpp)))
				{
					if (!saidCantReset)
					{
						LogDebugString("Couldn't reset device");
						saidCantReset = true;
					}
				}
				else
				{
					LogDebugString("We have reset the device. recreating resources...");
					break;
				}
			}
			else if (D3DERR_DEVICELOST == LastError)
			{
				if (!saidLost)
				{
					LogDebugString("D3D device lost");
					saidLost = true;
				}
			}
			else
			{
				// Microsoft's advice for this is to shut down, so the game is asked to close. This frame doesn't start.
				static bool saidCantGoOn = false;

				if (!saidCantGoOn)
				{
					Con_PrintError("need to close avp as a display adapter error occured");
					saidCantGoOn = true;
				}

				bRunning = false;
				return false;
			}
			Sleep(50);
		}
	}

	// What was let go of has to be made again before a frame can start. That's the wait above. A failed change of resolution also leaves the buffers gone.
	if (!d3d.mainVB)
	{
		CreateVolatileResources();

		SetTransforms();

		// re-enable XInput
		XInputEnable(true);
	}

	// A frame that can't start usually goes on not starting, so each of these says so once, until a frame gets through. Otherwise the log would gain a line every frame for as
	// long as that lasted.
	static bool saidBeginFailed = false;
	static bool saidClearFailed = false;

	LastError = d3d.lpD3DDevice->BeginScene();
	if (FAILED(LastError))
	{
		if (!saidBeginFailed)
		{
			LogDxError(LastError, __LINE__, kThisFile);
			saidBeginFailed = true;
		}

		return false;
	}

	saidBeginFailed = false;

	// The height fog's depth buffer, one the card can read as a picture, set as the frame's while the fog is on (height_fog.h), so the frame is cleared
	// and drawn on it; the game's own is put back when the fog is off. Added 2026-12-22 for the AvP port (the rain and snow proof of concept)
	HeightFog_BeforeClear();

	LastError = d3d.lpD3DDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB(0,0,0), 1.0f, 0);
	if (FAILED(LastError))
	{
		if (!saidClearFailed)
		{
			LogDxError(LastError, __LINE__, kThisFile);
			saidClearFailed = true;
		}

		// This frame stops here, so nothing else will close the scene opened just above. The card refuses to open a scene while one
		// is open, so if this one stayed open, no frame could ever start again.
		R_EndScene();
		return false;
	}

	saidClearFailed = false;

	nDrawIndexedPrimCalls = 0;

	return true;
}

// R_EndScene: ends the frame's scene on the card; false when the card refuses. A run with no screen has none to end.
bool R_EndScene()
{
	// A run with no screen opened no scene (R_BeginScene), so there's none to close
	if (Headless)
	{
		return true;
	}

	// The snow's alpha test (snow_tint.h, -dev -rendersnowalphatest): the frame as it stood right after the snow, put back over all that was drawn
	// after it (the fog, the flakes, the particles, the gun, the HUD), so the picture shows only the red level and the blue snow. Nothing otherwise
	AvPxSnowAlphaTest_PutTheFrameBack();

	LastError = d3d.lpD3DDevice->EndScene();
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}
/*
	char buf[100];
	sprintf(buf, "nDrawIndexedPrimCalls: %d\n", nDrawIndexedPrimCalls);
	OutputDebugString(buf);
*/
	return true;
}

// R_CreateVertexBuffer: makes the card's buffer for one of the game's vertex buffers; false when the card can't (the log says why).
bool R_CreateVertexBuffer(class VertexBuffer &vertexBuffer)
{
	// A run with no screen (-renderheadless, render_tripwire.h) has no card to hold a buffer: none is made, as a card that refused one.
	// The same in R_CreateIndexBuffer, the shaders, the vertex declarations and the render state below. Added 2026-12-03 for the AvP port.
	if (Headless)
	{
		return false;
	}

	D3DPOOL vbPool;
	DWORD	vbUsage;

	switch (vertexBuffer._usage)
	{
		case USAGE_STATIC:
			vbUsage = 0;
			vbPool  = D3DPOOL_MANAGED;
			break;
		case USAGE_DYNAMIC:
			vbUsage = D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY;
			vbPool  = D3DPOOL_DEFAULT;
			break;
		default:
			// error and return
			Con_PrintError("Unknown vertex buffer usage type");
			return false;
			break;
	}

	LastError = d3d.lpD3DDevice->CreateVertexBuffer(vertexBuffer._sizeInBytes, vbUsage, 0, vbPool, &vertexBuffer._vertexBuffer.vertexBuffer, NULL);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't create vertex buffer");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_ReleaseVertexBuffer: lets go of the card's buffer of that vertex buffer.
bool R_ReleaseVertexBuffer(class VertexBuffer &vertexBuffer)
{
	if (vertexBuffer._vertexBuffer.vertexBuffer)
	{
		vertexBuffer._vertexBuffer.vertexBuffer->Release();
	}

	return true;
}

// R_CreateIndexBuffer: makes the card's buffer for one of the game's index buffers; false when the card can't.
bool R_CreateIndexBuffer(class IndexBuffer &indexBuffer)
{
	// none in a run with no screen (R_CreateVertexBuffer says why)
	if (Headless)
	{
		return false;
	}

	D3DPOOL ibPool;
	DWORD	ibUsage;

	switch (indexBuffer._usage)
	{
		case USAGE_STATIC:
			ibUsage = 0;
			ibPool  = D3DPOOL_MANAGED;
			break;
		case USAGE_DYNAMIC:
			ibUsage = D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY;
			ibPool  = D3DPOOL_DEFAULT;
			break;
		default:
			// error and return
			Con_PrintError("Unknown index buffer usage type");
			return false;
			break;
	}
	
	// create index buffer
	LastError = d3d.lpD3DDevice->CreateIndexBuffer(indexBuffer._sizeInBytes, ibUsage, D3DFMT_INDEX16, ibPool, &indexBuffer._indexBuffer.indexBuffer, NULL);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't create index buffer");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_ReleaseIndexBuffer: lets go of the card's buffer of that index buffer.
bool R_ReleaseIndexBuffer(class IndexBuffer &indexBuffer)
{
	if (indexBuffer._indexBuffer.indexBuffer)
	{
		indexBuffer._indexBuffer.indexBuffer->Release();
	}

	return true;
}

// R_GetNumVideoModes: how many video modes the adapter in use offers.
uint32_t R_GetNumVideoModes()
{
	return d3d.Driver[d3d.CurrentDriver].NumModes;
}

// The place on the mode list moves round it, and stays 0 when the adapter has no modes, so it's never below 0 or past the end
// (d3_enumerate.cpp). (Modified 2026-11-14, #252: with no modes, Previous used to make it -1, and the two
// functions below then read the mode before the list.)
void R_NextVideoMode()
{
	d3d.CurrentVideoMode = D3D_NextVideoMode(d3d.CurrentVideoMode, R_GetNumVideoModes());
}

// R_PreviousVideoMode: the options menu's choice goes to the mode before (D3D_PreviousVideoMode).
void R_PreviousVideoMode()
{
	d3d.CurrentVideoMode = D3D_PreviousVideoMode(d3d.CurrentVideoMode, R_GetNumVideoModes());
}

// R_GetVideoModeDescription: the menu's chosen mode, in words.
std::string& R_GetVideoModeDescription()
{
	// The list is read only at a place on it (#252)
	if (!D3D_VideoModeIsListed(d3d.CurrentVideoMode, R_GetNumVideoModes()))
	{
		videoModeDescription = "no display mode";
		return videoModeDescription;
	}

	videoModeDescription = Util::IntToString(d3d.Driver[d3d.CurrentDriver].DisplayMode[d3d.CurrentVideoMode].Width)
						   + "x" +
						   Util::IntToString(d3d.Driver[d3d.CurrentDriver].DisplayMode[d3d.CurrentVideoMode].Height);

	return videoModeDescription;
}

// R_GetDeviceName: the name of the adapter in use.
char* R_GetDeviceName()
{
	return d3d.Driver[d3d.CurrentDriver].AdapterInfo.Description;
}

// R_SetCurrentVideoMode: makes the menu's chosen mode the one in use, and keeps it in the settings file.
void R_SetCurrentVideoMode()
{
	// With no mode on the list there's nothing to change to, and the list is never read outside it (#252)
	if (!D3D_VideoModeIsListed(d3d.CurrentVideoMode, R_GetNumVideoModes()))
	{
		Con_PrintError("No display mode to change to: this adapter listed none of 640 by 480 or more");
		return;
	}

	uint32_t currentWidth  = d3d.Driver[d3d.CurrentDriver].DisplayMode[d3d.CurrentVideoMode].Width;
	uint32_t currentHeight = d3d.Driver[d3d.CurrentDriver].DisplayMode[d3d.CurrentVideoMode].Height;

	// set the new values in the config file
	Config_SetInt("[VideoMode]", "Width" , currentWidth);
	Config_SetInt("[VideoMode]", "Height", currentHeight);

	// save the changes to the config file
	Config_Save();

	// and actually change the resolution on the device
	R_ChangeResolution(currentWidth, currentHeight);
}

// For the stall list: the first time a texture is used is when the card gets its copy of it. RenderList.cpp binds relief pictures directly, so it calls this too.
void NoteTextureUse(texID_t textureID)
{
	if (FrameTiming_TextureIsNew(textureID))
	{
		uint32_t width = 0, height = 0;
		Tex_GetDimensions(textureID, width, height);
		FrameTiming_NoteNewTexture(Tex_GetName(textureID).c_str(), width * height * 4);
	}
}

// R_SetTexture: puts a picture on a stage, unless the record says it is there already; false for a stage past the last, or when the
// card refuses.
bool R_SetTexture(uint32_t stage, texID_t textureID)
{
	// check that the stage value is within range
	if (stage > kMaxTextureStages-1)
	{
		Con_PrintError("Invalid texture stage: " + Util::IntToString(stage) + " set for texture: " + Tex_GetName(textureID));
		return false;
	}

	// check if the texture is already set
	if (setTextureArray[stage] == textureID)
	{
		// already set, just return
		return true;
	}

	NoteTextureUse(textureID);

	// we need to set it
	LastError = d3d.lpD3DDevice->SetTexture(stage, Tex_GetTexture(textureID));
	if (FAILED(LastError))
	{
		Con_PrintError("Unable to set texture: " + Tex_GetName(textureID));
		return false;
	}
	else
	{
		// ok, update set texture array
		setTextureArray[stage] = textureID;
	}

	return true;
}

// For a stage that other code draws with directly, past R_SetTexture, so what R_SetTexture remembers about it can't be trusted: the record says
// "not known", and the next R_SetTexture on that stage gives the card its picture, whatever it is. It once said NO_TEXTURE, the white picture's
// own id, so a stage asked for the white picture next was never given it: over a level drawn as lines the level editor's Untextured left the
// stage with no picture at all, and the panels' boxes, which ask for the white one, came out black (2026-12-09).
void R_ForgetTexture(uint32_t stage)
{
	if (stage < kMaxTextureStages)
	{
		setTextureArray[stage] = kTextureNotKnown;
	}
}

// R_UnsetTexture: forgets a picture on every stage the record says holds it (the record says NO_TEXTURE there); the card itself is not
// told.
void R_UnsetTexture(texID_t textureID)
{
	// unbind this texture if it's set to any stage
	for (uint32_t i = 0; i < kMaxTextureStages; i++)
	{
		if (setTextureArray[i] == textureID) {
			setTextureArray[i] = NO_TEXTURE;
		}
	}
}

// R_DrawPrimitive: draws this many triangles from the vertex buffer set; false when the card refuses.
bool R_DrawPrimitive(uint32_t numPrimitives)
{
	LastError = d3d.lpD3DDevice->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, numPrimitives);
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_LockVertexBuffer: opens part of a vertex buffer for writing and gives its place in *data; false when it is locked already, was never
// made, or the card refuses.
bool R_LockVertexBuffer(class VertexBuffer &vertexBuffer, uint32_t offsetToLock, uint32_t sizeToLock, void **data, enum R_USAGE usage)
{
	if (vertexBuffer._isLocked) {
		Con_PrintError("Vertex buffer already locked!");
		assert(0);
		return false;
	}

	// if making the buffer failed, there's nothing to lock. The failure was logged when it happened
	if (!vertexBuffer._vertexBuffer.vertexBuffer) {
		return false;
	}

	DWORD vbFlags = 0;
	if (usage == USAGE_DYNAMIC) {
		vbFlags = D3DLOCK_DISCARD;
	}

	LastError = vertexBuffer._vertexBuffer.vertexBuffer->Lock(offsetToLock, sizeToLock, data, vbFlags);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't lock vertex buffer");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	vertexBuffer._isLocked = true;

	return true;
}

// R_DrawIndexedPrimitive: draws triangles from the vertex and index buffers set, counting it in nDrawIndexedPrimCalls; false when the card
// refuses.
bool R_DrawIndexedPrimitive(uint32_t baseVertexIndex, uint32_t minIndex, uint32_t numVerts, uint32_t startIndex, uint32_t numPrimitives)
{
	LastError = d3d.lpD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,
			baseVertexIndex,    // BaseVertexIndex - Offset from the start of the vertex buffer to the first vertex
			minIndex,           // MinIndex - Minimum vertex index for vertices used during this call. This is a zero based index relative to BaseVertexIndex.
			numVerts,           // total num vertices in VB
			startIndex,
			numPrimitives);

	if (FAILED(LastError))
	{
		Con_PrintError("Can't draw indexed primitive");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	nDrawIndexedPrimCalls++;
	FrameTiming_CountDraw();

	return true;
}

// THE MOST TRIANGLES THE CARD DRAWS IN ONE CALL: its D3DCAPS9 MaxPrimitiveCount. A card from Direct3D 9's own time gives 65,535; a modern one gives
// 1,048,575 or more. A call over it fails, and what it held goes undrawn, so RenderList draws a batch in parts of at most this many
// (RenderList.cpp, DrawWholeTriangles), as the game's other draws do (d3d_render.cpp, static_level_card.cpp).
// The card is asked the first time a draw needs it, and the answer kept. It's forgotten where this file makes the device and where it releases it,
// so each new device is asked afresh, whatever card it's on. A device is never told apart by its address, which a new one can reuse (found in a
// review, 2026-11-30): a laptop that moves from a big card to a small one would keep the big card's count. While the card can't be asked: 65,535,
// the same number the other draws fall back on.
static uint32_t mostTrianglesAsked = 0;   // the card's answer; 0 until it's asked after the device is made

// ForgetMostTrianglesInOneDraw: forgets the card's answer, so a new device is asked again.
static void ForgetMostTrianglesInOneDraw()
{
	mostTrianglesAsked = 0;
}

// R_MostTrianglesInOneDraw: the most triangles the card takes in one draw, asked once a device; 65,535 while it can't be asked.
uint32_t R_MostTrianglesInOneDraw()
{
	if (mostTrianglesAsked == 0 && d3d.lpD3DDevice)
	{
		D3DCAPS9 caps;

		if (SUCCEEDED(d3d.lpD3DDevice->GetDeviceCaps(&caps)) && caps.MaxPrimitiveCount > 0)
		{
			mostTrianglesAsked = caps.MaxPrimitiveCount;
		}
	}

	return mostTrianglesAsked > 0 ? mostTrianglesAsked : 65535;
}

// R_LockIndexBuffer: the same as R_LockVertexBuffer, for an index buffer.
bool R_LockIndexBuffer(class IndexBuffer &indexBuffer, uint32_t offsetToLock, uint32_t sizeToLock, uint16_t **data, enum R_USAGE usage)
{
	if (indexBuffer._isLocked) {
		Con_PrintError("Index buffer is already locked!");
		assert(0);
		return false;
	}

	// if making the buffer failed, there's nothing to lock. The failure was logged when it happened
	if (!indexBuffer._indexBuffer.indexBuffer) {
		return false;
	}

	DWORD ibFlags = 0;
	if (usage == USAGE_DYNAMIC) {
		ibFlags = D3DLOCK_DISCARD;
	}

	LastError = indexBuffer._indexBuffer.indexBuffer->Lock(offsetToLock, sizeToLock, (void**)data, ibFlags);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't lock index buffer");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	indexBuffer._isLocked = true;

	return true;
}

// R_SetVertexBuffer: makes this the vertex buffer the card draws from; false when the card refuses.
bool R_SetVertexBuffer(class VertexBuffer &vertexBuffer)
{
	LastError = d3d.lpD3DDevice->SetStreamSource(0, vertexBuffer._vertexBuffer.vertexBuffer, 0, vertexBuffer._stride);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't set vertex buffer");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_SetIndexBuffer: makes this the index buffer the card draws from; false when the card refuses.
bool R_SetIndexBuffer(class IndexBuffer &indexBuffer)
{
	LastError = d3d.lpD3DDevice->SetIndices(indexBuffer._indexBuffer.indexBuffer);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't set index buffer");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_UnlockVertexBuffer: closes a vertex buffer opened for writing, so the card can draw from it.
bool R_UnlockVertexBuffer(class VertexBuffer &vertexBuffer)
{
	if (vertexBuffer._isLocked == false) {
		return false;
	}

	LastError = vertexBuffer._vertexBuffer.vertexBuffer->Unlock();
	if (FAILED(LastError))
	{
		Con_PrintError("Can't unlock vertex buffer");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	vertexBuffer._isLocked = false;

	return true;
}

// R_UnlockIndexBuffer: the same for an index buffer.
bool R_UnlockIndexBuffer(class IndexBuffer &indexBuffer)
{
	if (indexBuffer._isLocked == false) {
		return false;
	}

	LastError = indexBuffer._indexBuffer.indexBuffer->Unlock();
	if (FAILED(LastError))
	{
		Con_PrintError("Can't unlock index buffer");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	indexBuffer._isLocked = false;

	return true;
}

// What the card makes for the surface pictures, after the main list's vertex buffer (modified 2026-12-15 for the AvP port: it was in CreateVolatileResources)
static void MakeTheSurfacePictures()
{
	// This list is filled and emptied every frame, and only the surface pictures read it, so a card that can't draw them skips it.
	if (SurfacePictures_CardCanDrawThem(d3d.lpD3DDevice))
	{
		SurfaceNormals_Create(kMainListCorners);   // one for each of the main list's corners: the same room
		// off means off: nothing is made on the card
		extern int KeptPrismsOff;

		if (!KeptPrismsOff)
		{
			ShadowVolumesCard_Create();
		}
	}
	else
	{
		// relief pictures are only ever read by the surface pictures, so this card would make them for nothing
		textureRelief.TurnOff();
	}
}

// CreateVolatileResources: makes again what lives on the card alone, after the device is made or reset.
bool CreateVolatileResources()
{
	Tex_ReloadDynamicTextures();

	// the lists' buffers: render_start.cpp, the same for every renderer (modified 2026-12-15 for the AvP port: they were made here). The surface pictures' own are made after the main list's
	// vertex buffer, as they always were
	RenderStart_MakeTheBuffers(MakeTheSurfacePictures);

	SetRenderStateDefaults();

	// going to clear texture stages too (a run with no screen has no card whose stages to clear: added 2026-12-03 for the AvP port)
	for (int stage = 0; !Headless && stage < kMaxTextureStages; stage++)
	{
		LastError = d3d.lpD3DDevice->SetTexture(stage, Tex_GetTexture(NO_TEXTURE));
		if (FAILED(LastError))
		{
			Con_PrintError("Unable to reset texture stage: " + stage);
			return false;
		}

		setTextureArray[stage] = NO_TEXTURE;
	}

	return true;
}

// R_LockTexture: opens a picture for writing and gives its place and row length; false when it can't be opened.
bool R_LockTexture(Texture &texture, uint8_t **data, uint32_t *pitch, enum TextureLock lockType)
{
	D3DLOCKED_RECT lock;
	uint32_t lockFlag;

	switch (lockType)
	{
		case TextureLock_Normal:
			lockFlag = 0;
			break;
		case TextureLock_Discard:
			lockFlag = D3DLOCK_DISCARD;
			break;
		default:
			Con_PrintError("Unknown texture lock type");
			return false;
			break;
	}

	LastError = texture.texture->LockRect(0, &lock, NULL, lockFlag);
	if (FAILED(LastError))
	{
		Con_PrintError("Unable to lock texture");
		*data = 0;
		*pitch = 0;
		return false;
	}
	else
	{
		*data = static_cast<uint8_t*>(lock.pBits);
		*pitch = lock.Pitch;
		return true;
	}
}

// R_UnlockTexture: closes a picture opened for writing.
bool R_UnlockTexture(Texture &texture)
{
	LastError = texture.texture->UnlockRect(0);
	if (FAILED(LastError))
	{
		Con_PrintError("Unable to unlock texture");
		return false;
	}

	return true;
}

// ColourFillBackBuffer: clears the back buffer to one colour (nothing in a run with no screen).
void ColourFillBackBuffer(int FillColour)
{
	// A run with no screen (-renderheadless) has no picture to fill: the stand-in device would refuse, so no card is asked. Added
	// 2026-12-03 for the AvP port.
	if (Headless)
	{
		return;
	}

	d3d.lpD3DDevice->Clear(0, NULL, D3DCLEAR_TARGET, FillColour, 1.0f, 0);
}

// CheckWireFrameMode: polygons drawn as lines or filled, as asked, sent only when it changes.
void CheckWireFrameMode(int shouldBeOn)
{
	if (shouldBeOn) {
		shouldBeOn = 1;
	}

	if (CurrentRenderStates.WireFrameModeIsOn != shouldBeOn)
	{
		CurrentRenderStates.WireFrameModeIsOn = shouldBeOn;

		if (shouldBeOn) {
			d3d.lpD3DDevice->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
		}
		else {
			d3d.lpD3DDevice->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
		}
	}
}

// R_SetFov: the field of view, in degrees, the game's projection is made with next.
void R_SetFov(uint32_t fov)
{
	d3d.fieldOfView = fov;
}

// A strip of triangles from memory, with the layout given (renderer.h; added 2026-12-15 for the AvP port): the DrawPrimitiveUP the tall font
// and the film called themselves (d3d_render.cpp), moved here with the layout's Set, so their callers are the same with any renderer
bool R_DrawStripFromMemory(VertexDeclaration &decl, const void *corners, uint32_t triangles, uint32_t stride)
{
	if (!corners || triangles == 0 || stride == 0 || !decl.Set())
	{
		return false;
	}

	LastError = d3d.lpD3DDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, triangles, corners, stride);
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_ClearZBuffer: clears the depth buffer.
void R_ClearZBuffer()
{
	d3d.lpD3DDevice->Clear(0, NULL, D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB(0,0,0), 1.0f, 0);
}

// PrintD3DMatrix: writes a matrix, under its name, to the debugger's output (OutputDebugString), never past its 300 letters.
void PrintD3DMatrix(const char* name, D3DXMATRIX &mat)
{
	char buf[300];
	_snprintf(buf, sizeof(buf) - 1, "Printing D3D Matrix: - %s\n"
	"\t %f \t %f \t %f \t %f\n"
	"\t %f \t %f \t %f \t %f\n"
	"\t %f \t %f \t %f \t %f\n"
	"\t %f \t %f \t %f \t %f\n", name,
	mat._11, mat._12, mat._13, mat._14,
	mat._21, mat._22, mat._23, mat._24,
	mat._31, mat._32, mat._33, mat._34,
	mat._41, mat._42, mat._43, mat._44);
	buf[sizeof(buf) - 1] = '\0';

	OutputDebugString(buf);
}

// CreateScreenShotImage: saves a picture of the screen (asked by avpx/renderer/shared/screenshot.cpp).
void CreateScreenShotImage()
{
	SYSTEMTIME systemTime;
	LPDIRECT3DSURFACE9 frontBuffer = NULL;

	std::ostringstream fileName(GetSaveFolderPath());

	// get current system time
	GetSystemTime(&systemTime);

	//	creates filename from date and time, adding a prefix '0' to seconds value
	//	otherwise 9 seconds appears as '9' instead of '09'
	bool prefixSeconds = false;
	if (systemTime.wYear < 10) {
		prefixSeconds = true;
	}

	fileName << "AvP_" << systemTime.wDay << "-" << systemTime.wMonth << "-" << systemTime.wYear << "_" << systemTime.wHour << "-" << systemTime.wMinute << "-";

	if (systemTime.wSecond < 10) {
		fileName << "0" << systemTime.wSecond;
	}
	else {
		fileName << systemTime.wSecond;
	}

	fileName << ".jpg";

	// create surface to copy screen to
	if (FAILED(d3d.lpD3DDevice->CreateOffscreenPlainSurface(ScreenDescriptorBlock.SDB_Width, ScreenDescriptorBlock.SDB_Height, D3DFMT_A8R8G8B8, D3DPOOL_SCRATCH, &frontBuffer, NULL)))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		LogErrorString("Couldn't create screenshot surface");
		return;
	}

	// copy front buffer screen to surface
	if (FAILED(d3d.lpD3DDevice->GetFrontBufferData(0, frontBuffer)))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		LogErrorString("Couldn't get a copy of the front buffer");
		SAFE_RELEASE(frontBuffer);
		return;
	}

	// save surface to image file
	// made in memory and written through plain_write.h, never through a link put at its name (a date and time, a name anyone can guess)
	if (!PlainWrite_SurfaceToFile(fileName.str(), D3DXIFF_JPG, frontBuffer, NULL))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		LogErrorString("Save Surface to file failed");
	}

	// release surface
	SAFE_RELEASE(frontBuffer);
}

/*
 * This function is responsible for creating the large sized font texture, as used in the game menu system. Originally this
 * texture was only handled by DirectDraw, and has a resolution of 30 x 7392, which cannot be loaded as a standard Direct3D texture.
 * The original image (IntroFont.RIM) is a bitmap font, containing one letter per row (width of 30px). The below function takes this
 * bitmap font and rearranges it into a square texture, now containing more letters per row (as a standard bitmap font would be)
 * which can be used by Direct3D without issue.
 */
bool R_CreateTallFontTexture(AVPTEXTURE &tex, enum TextureUsage usageType, Texture &texture)
{
	// default colour format
	D3DFORMAT colourFormat = D3DFMT_A8R8G8B8;

	D3DPOOL texturePool;
	uint32_t textureUsage;

	// ensure this will be NULL unless we successfully create it
	texture.texture = 0;

	switch (usageType)
	{
		case TextureUsage_Normal:
		{
			texturePool  = D3DPOOL_MANAGED;
			textureUsage = 0;
			break;
		}
		case TextureUsage_Dynamic:
		{
			texturePool  = D3DPOOL_DEFAULT;
			textureUsage = D3DUSAGE_DYNAMIC;
			break;
		}
		default:
		{
			Con_PrintError("Invalid texture usageType value in R_CreateTallFontTexture");
			return false;
		}
	}

	uint32_t width, height;
	uint32_t padWidth, padHeight;
	uint32_t charWidth, charHeight;

	if (IsDemoVersion())
	{	
		width  = 240;
		height = 160;

		padWidth  = 256;
		padHeight = 256;

		charWidth  = 30;
		charHeight = 21;
	}
	else
	{
		width  = 450;
		height = 495;

		padWidth  = 512;
		padHeight = 512;

		charWidth  = 30;
		charHeight = 33;
	}

	uint32_t numTotalChars = tex.height / charHeight;

	// The letters go into the texture in rows, nRows letters to a row, from the top down. How many letters there are
	// comes from the size of the font picture, so a very tall picture would be written past the bottom of the texture.
	// Any letters with no row left are left out. The game's own font fits: 224 letters, with room for 225.
	const uint32_t maxChars = IntroFont_Light.nRows * (padHeight / charHeight);

	if (numTotalChars > maxChars)
	{
		Con_PrintError("The menu font has more letters than its texture can hold. Leaving the last ones out");
		numTotalChars = maxChars;
	}

	// A run with no screen (-renderheadless) makes the font's picture in memory (render_tripwire.h), so its letters are still read and
	// written as on a card. Added 2026-12-03 for the AvP port.
	if (Headless)
	{
		texture.texture = Tripwire_MemoryPicture(padWidth, padHeight, 4);
		LastError = texture.texture ? D3D_OK : E_OUTOFMEMORY;
	}
	else
	{
		LastError = d3d.lpD3DDevice->CreateTexture(padWidth, padHeight, 1, textureUsage, colourFormat, texturePool, &texture.texture, NULL);
	}
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	D3DLOCKED_RECT lock;

	LastError = texture.texture->LockRect(0, &lock, NULL, NULL);
	if (FAILED(LastError))
	{
		texture.texture->Release();
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	uint8_t *destPtr, *srcPtr;

	srcPtr = (uint8_t*)tex.buffer;

	D3DCOLOR padColour = D3DCOLOR_ARGB(255, 255, 0, 255);

	// lets pad the whole thing black first
	for (uint32_t y = 0; y < padHeight; y++)
	{
		destPtr = (((uint8_t*)lock.pBits) + y*lock.Pitch);

		for (uint32_t x = 0; x < padWidth; x++)
		{
			// >> 3 for red and blue in a 16 bit texture, 2 for green
			*(D3DCOLOR*)destPtr = D3DCOLOR_RGBA(padColour, padColour, padColour, padColour);

			destPtr += sizeof(uint32_t); // move over an entire 4 byte pixel
		}
	}

	for (uint32_t i = 0; i < numTotalChars; i++)
	{
		uint32_t row = i / IntroFont_Light.nRows;       // get row
		uint32_t column = i % IntroFont_Light.nColumns; // get column from remainder value

		uint32_t offset = ((column * charWidth) * sizeof(uint32_t)) + ((row * charHeight) * lock.Pitch);

		destPtr = (((uint8_t*)lock.pBits + offset));

		for (uint32_t y = 0; y < charHeight; y++)
		{
			destPtr = (((uint8_t*)lock.pBits + offset) + (y*lock.Pitch));

			for (uint32_t x = 0; x < charWidth; x++)
			{
				if (srcPtr[0] == 0x00 && srcPtr[1] == 0x00 && srcPtr[2] == 0x00)
				{
					*(D3DCOLOR*)destPtr = D3DCOLOR_RGBA(srcPtr[0], srcPtr[1], srcPtr[2], 0x00);
				}
				else
				{
					*(D3DCOLOR*)destPtr = D3DCOLOR_RGBA(srcPtr[0], srcPtr[1], srcPtr[2], 0xff);
				}

				destPtr += sizeof(uint32_t); // move over an entire 4 byte pixel
				srcPtr  += sizeof(uint32_t);
			}
		}
	}

	LastError = texture.texture->UnlockRect(0);
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}
	
	// fill out newTexture struct
	texture.bitsPerPixel = 32;
	texture.width  = width;
	texture.height = height;
	texture.realWidth  = padWidth;
	texture.realHeight = padHeight;
	texture.usage = usageType;

	return true;
}

// VD_USAGEtoD3DDECLUSAGE: the game's name for what a part of a corner is for, as Direct3D 9 names it.
static BYTE VD_USAGEtoD3DDECLUSAGE(VD_USAGE usage)
{
	BYTE d3dUsage;

	switch (usage)
	{
		case VDUSAGE_POSITION:
			d3dUsage = D3DDECLUSAGE_POSITION;
			break;
		case VDUSAGE_BLENDWEIGHT:
			d3dUsage = D3DDECLUSAGE_BLENDWEIGHT;
			break;
		case VDUSAGE_BLENDINDICES:
			d3dUsage = D3DDECLUSAGE_BLENDINDICES;
			break;
		case VDUSAGE_NORMAL:
			d3dUsage = D3DDECLUSAGE_NORMAL;
			break;
		case VDUSAGE_PSIZE:
			d3dUsage = D3DDECLUSAGE_PSIZE;
			break;
		case VDUSAGE_TEXCOORD:
			d3dUsage = D3DDECLUSAGE_TEXCOORD;
			break;
		case VDUSAGE_TANGENT:
			d3dUsage = D3DDECLUSAGE_TANGENT;
			break;
		case VDUSAGE_BINORMAL:
			d3dUsage = D3DDECLUSAGE_BINORMAL;
			break;
		case VDUSAGE_TESSFACTOR:
			d3dUsage = D3DDECLUSAGE_TESSFACTOR;
			break;
		case VDUSAGE_POSITIONT:
			d3dUsage = D3DDECLUSAGE_POSITIONT;
			break;
		case VDUSAGE_COLOR:
			d3dUsage = D3DDECLUSAGE_COLOR;
			break;
		case VDUSAGE_FOG:
			d3dUsage = D3DDECLUSAGE_FOG;
			break;
		case VDUSAGE_DEPTH:
			d3dUsage = D3DDECLUSAGE_DEPTH;
			break;
		case VDUSAGE_SAMPLE:
			d3dUsage = D3DDECLUSAGE_SAMPLE;
			break;
		default:
			assert (1==0);
			break;
	}

	return d3dUsage;
}

// VD_TYPEtoD3DDECLTYPE: the game's name for a part's kind of number, as Direct3D 9 names it.
static BYTE VD_TYPEtoD3DDECLTYPE(VD_TYPE type)
{
	BYTE d3dType;

	switch (type)
	{
		case VDTYPE_FLOAT1:
			d3dType = D3DDECLTYPE_FLOAT1;
			break;
		case VDTYPE_FLOAT2:
			d3dType = D3DDECLTYPE_FLOAT2;
			break;
		case VDTYPE_FLOAT3:
			d3dType = D3DDECLTYPE_FLOAT3;
			break;
		case VDTYPE_FLOAT4:
			d3dType = D3DDECLTYPE_FLOAT4;
			break;
		case VDTYPE_COLOR:
			d3dType = D3DDECLTYPE_D3DCOLOR;
			break;
		case VDTYPE_SHORT4:
			d3dType = D3DDECLTYPE_SHORT4;   // four 16-bit whole numbers, a type every vs_2_0 card reads (added 2026-12-05 for the AvP port)
			break;
		default:
			assert (1==0);
			break;
	}

	return d3dType;
}

// R_CreateVertexDeclaration: makes the card's declaration of a layout of corners from the game's; false when it can't.
bool R_CreateVertexDeclaration(class VertexDeclaration *vertexDeclaration)
{
	// none in a run with no screen (R_CreateVertexBuffer says why)
	if (Headless)
	{
		return false;
	}

	// take a local copy of this to aid in keeping the code below a bit tidier..
	size_t elementsSize = vertexDeclaration->elements.size();

	std::vector<D3DVERTEXELEMENT9> d3dElement;
	d3dElement.resize(elementsSize+1); // +1 for DECL_END()

	for (size_t i = 0; i < elementsSize; i++)
	{
		vertexElement &thisElement = vertexDeclaration->elements[i];
		d3dElement[i].Stream = thisElement.stream;
		d3dElement[i].Offset = thisElement.offset;
		d3dElement[i].Type   = VD_TYPEtoD3DDECLTYPE(thisElement.type);
		d3dElement[i].Method = D3DDECLMETHOD_DEFAULT; // TODO
		d3dElement[i].Usage  = VD_USAGEtoD3DDECLUSAGE(thisElement.usage);
		d3dElement[i].UsageIndex = thisElement.usageIndex;
	}

	// add D3DDECL_END() which is {0xFF,0,D3DDECLTYPE_UNUSED,0,0,0}
	d3dElement[elementsSize].Stream = 0xFF;
	d3dElement[elementsSize].Offset = 0;
	d3dElement[elementsSize].Type   = D3DDECLTYPE_UNUSED;
	d3dElement[elementsSize].Method = 0;
	d3dElement[elementsSize].Usage  = 0;
	d3dElement[elementsSize].UsageIndex = 0;

	// try and create it now
	LastError = d3d.lpD3DDevice->CreateVertexDeclaration(&d3dElement[0], &vertexDeclaration->declaration);
	if (FAILED(LastError))
	{
		Con_PrintError("Could not create vertex declaration");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}
	return true;
}

// R_SetVertexDeclaration: makes this the layout the card reads corners by.
bool R_SetVertexDeclaration(class VertexDeclaration &declaration)
{
	LastError = d3d.lpD3DDevice->SetVertexDeclaration(declaration.declaration);
	if (FAILED(LastError))
	{
		Con_PrintError("Could not set vertex declaration");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}
	return true;
}

// R_ReleaseVertexDeclaration: lets go of the card's declaration of that layout.
bool R_ReleaseVertexDeclaration(class VertexDeclaration &declaration)
{
	// One the card never made has nothing to let go of: releasing it was a crash, at the game's end. Once let go of, it's forgotten, so
	// it's never let go of twice (VertexDeclaration::Release does the same). Added 2026-12-03 for the AvP port.
	if (!declaration.declaration)
	{
		return true;
	}

	LastError = declaration.declaration->Release();
	declaration.declaration = 0;
	if (FAILED(LastError))
	{
		Con_PrintError("Could not release vertex declaration");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}
	return true;
}

// R_CreateVertexShader: makes a vertex shader from its file: the game's built-in copy when it is made from those very bytes, else compiled
// from the text (the shaders folder's, or the level editor's own), as model 3 or 2 by its name (shader_model.h); false when it can't, and the
// log says why.
bool R_CreateVertexShader(const std::string &fileName, r_VertexShader &vertexShader, VertexDeclaration *vertexDeclaration)
{
	std::string const &shaderPath = ShaderFolder_ForThisExe();

	// none in a run with no screen (R_CreateVertexBuffer says why): nothing is compiled
	if (Headless)
	{
		return false;
	}

	LPD3DXBUFFER pErrors = NULL;
	LPD3DXBUFFER pCode = NULL;
	std::string actualPath = shaderPath + fileName;

	// test that the path to the file is valid first (d3dx doesn't give a specific error message for this); not when the text comes from a source (renderer.h)
	if (!shaderTextSource)
	{
		std::ifstream fileOpenTest(actualPath.c_str(), std::ifstream::in | std::ifstream::binary);
		if (!fileOpenTest.good())
		{
			LogErrorString("Can't open vertex shader file '" + actualPath + "'", __LINE__, kThisFile);
			return false;
		}
		// close the file
		fileOpenTest.close();
	}

	// set up vertex shader (from the file, or the source's text: CompileTheShader)
	LastError = CompileTheShader(fileName, actualPath, "vs_main", ShaderNeedsModel3(fileName) ? "vs_3_0" : "vs_2_0", &pCode, &pErrors, &vertexShader.constantTable);

	if (FAILED(LastError))
	{
		LogErrorString("Compiling the shader failed for '" + actualPath + "'", __LINE__, kThisFile);
		LogErrorString("DX Error- " + DxErrorToString(LastError));

		if (pErrors)
		{
			// shader didn't compile for some reason. D3DX's message quotes the shader's text, so it is cleaned first (shader_include.h,
			// ShaderCompile_ShownMessage; changed 2026-12-18 for the AvP port: it was logged as it came)
			LogErrorString("Shader compile errors found for '" + actualPath + "'", __LINE__, kThisFile);
			LogErrorString(ShaderCompile_ShownMessage((const char *)pErrors->GetBufferPointer(), pErrors->GetBufferSize()));

			pErrors->Release();
		}

		return false;
	}

	// -dev -rendershaderrefuse= (shader_refuse.h): a shader on the developer's list is not asked of the device, and what follows is what a card that refuses it
	// gets (the failure, the log line and the two things let go of below), so a run can show the level drawn without what the shader makes
	bool const refusedByTheWord = ShaderRefuse_Asks(ShaderRefuse_Asked(), fileName);
	LastError = refusedByTheWord ? D3DERR_NOTAVAILABLE : d3d.lpD3DDevice->CreateVertexShader((DWORD*)pCode->GetBufferPointer(), &vertexShader.shader);
	if (FAILED(LastError))
	{
		LogErrorString(refusedByTheWord ? "CreateVertexShader refused for '" + actualPath + "' (the developer's -rendershaderrefuse= word: the device was not asked)" : "CreateVertexShader failed for '" + actualPath + "'", __LINE__, kThisFile);

		// A card with no shader model 3 ends up here, once for each shader that needs it, so these two are given back.
		pCode->Release();
		vertexShader.constantTable->Release();
		vertexShader.constantTable = 0;
		return false;
	}

	// no longer need pCode
	pCode->Release();

	// now find out how many constant registers our shader uses. The count starts at 0 and this call's own answer is read: the list below is sized by
	// that count. A table that can't describe itself: the shader isn't used, and what was made of it is let go of, as when the card refuses it
	D3DXCONSTANTTABLE_DESC constantTableDesc = {};
	LastError = vertexShader.constantTable->GetDesc(&constantTableDesc);
	if (FAILED(LastError))
	{
		LogErrorString("CreateVertexShader failed getting constant table description for '" + actualPath + "'", __LINE__, kThisFile);

		if (vertexShader.shader)
		{
			vertexShader.shader->Release();
			vertexShader.shader = 0;
		}

		vertexShader.constantTable->Release();
		vertexShader.constantTable = 0;
		return false;
	}

	// we're going to store handles to each register in our std::vector so make it the right size
	vertexShader.constantsArray.resize(constantTableDesc.Constants);
/*
	std::stringstream message;
	message << "Processing constants for vertex shader '" << fileName << "' which has " << constantTableDesc.Constants << " constant(s)\n";
	LogDebugString(message.str());
*/
	D3DXCONSTANT_DESC constantDesc;

	// we just want to get one constantDesc at a time
	uint32_t constArraySize = 1;

    // loop, getting and storing a handle to each shader constant
	for (uint32_t i = 0; i < constantTableDesc.Constants; i++)
	{
		vertexShader.constantsArray[i] = vertexShader.constantTable->GetConstant(NULL, i);
		vertexShader.constantTable->GetConstantDesc(vertexShader.constantsArray[i], &constantDesc, &constArraySize);

		assert(constArraySize == 1);
#if 0
		std::stringstream constantInfo;
		constantInfo << "\t Name: " << constantDesc.Name << ", Register Index: " << constantDesc.RegisterIndex << /*", Register Index: " << constantDesc.RegisterIndex <<*/ "\n";
		LogDebugString(constantInfo.str());
#endif
	}

	return true;
}

// R_CreatePixelShader: the same for a pixel shader.
bool R_CreatePixelShader(const std::string &fileName, r_PixelShader &pixelShader)
{
	std::string const &shaderPath = ShaderFolder_ForThisExe();

	// none in a run with no screen (R_CreateVertexBuffer says why): nothing is compiled
	if (Headless)
	{
		return false;
	}

	LPD3DXBUFFER pErrors = NULL;
	LPD3DXBUFFER pCode = NULL;
	std::string actualPath = shaderPath + fileName;

    // test that the path to the file is valid first (d3dx doesn't give a specific error message for this); not when the text comes from a source (renderer.h)
	if (!shaderTextSource)
	{
		std::ifstream fileOpenTest(actualPath.c_str(), std::ifstream::in | std::ifstream::binary);
		if (!fileOpenTest.good())
		{
			LogErrorString("Can't open pixel shader file '" + actualPath + "'", __LINE__, kThisFile);
			return false;
		}
		// close the file
		fileOpenTest.close();
	}

	// set up pixel shader (from the file, or the source's text: CompileTheShader)
	LastError = CompileTheShader(fileName, actualPath, "ps_main", ShaderNeedsModel3(fileName) ? "ps_3_0" : "ps_2_0", &pCode, &pErrors, &pixelShader.constantTable);

	if (FAILED(LastError))
	{
		LogErrorString("Compiling the shader failed for '" + actualPath + "'", __LINE__, kThisFile);
		LogErrorString("DX Error- " + DxErrorToString(LastError));

		if (pErrors)
		{
			// shader didn't compile for some reason. D3DX's message quotes the shader's text, so it is cleaned first (shader_include.h,
			// ShaderCompile_ShownMessage; changed 2026-12-18 for the AvP port: it was logged as it came)
			LogErrorString("Shader compile errors found for '" + actualPath + "'", __LINE__, kThisFile);
			LogErrorString(ShaderCompile_ShownMessage((const char *)pErrors->GetBufferPointer(), pErrors->GetBufferSize()));

			pErrors->Release();
		}

		return false;
	}

	// as for the vertex shader above
	bool const refusedByTheWord = ShaderRefuse_Asks(ShaderRefuse_Asked(), fileName);
	LastError = refusedByTheWord ? D3DERR_NOTAVAILABLE : d3d.lpD3DDevice->CreatePixelShader((DWORD*)pCode->GetBufferPointer(), &pixelShader.shader);
	if (FAILED(LastError))
	{
		LogErrorString(refusedByTheWord ? "CreatePixelShader refused for '" + actualPath + "' (the developer's -rendershaderrefuse= word: the device was not asked)" : "CreatePixelShader failed for '" + actualPath + "'", __LINE__, kThisFile);

		// the same as for a vertex shader, above
		pCode->Release();
		pixelShader.constantTable->Release();
		pixelShader.constantTable = 0;
		return false;
	}

	// no longer need pCode
	pCode->Release();

	Hudson_SayWhichShaderWasCompiled(actualPath.c_str());

	// now find out how many constant registers our shader uses (as for a vertex shader, above: the count starts at 0, this call's own answer is read,
	// and a table that can't describe itself is let go of with the shader)
	D3DXCONSTANTTABLE_DESC constantTableDesc = {};
	LastError = pixelShader.constantTable->GetDesc(&constantTableDesc);
	if (FAILED(LastError))
	{
		LogErrorString("CreatePixelShader failed getting constant table description for '" + actualPath + "'", __LINE__, kThisFile);

		if (pixelShader.shader)
		{
			pixelShader.shader->Release();
			pixelShader.shader = 0;
		}

		pixelShader.constantTable->Release();
		pixelShader.constantTable = 0;
		return false;
	}

	// we're going to store handles to each register in our std::vector so make it the right size
	pixelShader.constantsArray.resize(constantTableDesc.Constants);
/*
	std::stringstream message;
	message << "Processing constants for pixel shader '" << fileName << "' which has " << constantTableDesc.Constants << " constant(s)\n";
	LogDebugString(message.str());
*/
	D3DXCONSTANT_DESC constantDesc;

	// we just want to get one constantDesc at a time
	uint32_t constArraySize = 1;

	// loop, getting and storing a handle to each shader constant
	for (uint32_t i = 0; i < constantTableDesc.Constants; i++)
	{
		pixelShader.constantsArray[i] = pixelShader.constantTable->GetConstant(NULL, i);
		pixelShader.constantTable->GetConstantDesc(pixelShader.constantsArray[i], &constantDesc, &constArraySize);

		assert(constArraySize == 1);
#if 0
		std::stringstream constantInfo;
		constantInfo << "\t Name: " << constantDesc.Name << ", Register Index: " << constantDesc.RegisterIndex << /*", Register Index: " << constantDesc.RegisterIndex <<*/ "\n";
		LogDebugString(constantInfo.str());
#endif
	}

	return true;
}

// R_SetVertexShader: makes this the vertex shader the card runs.
bool R_SetVertexShader(r_VertexShader &vertexShader)
{
	LastError = d3d.lpD3DDevice->SetVertexShader(vertexShader.shader);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't set vertex shader " + vertexShader.shaderName);
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_UnsetVertexShader: takes the vertex shader off the card (nothing to take off in a run with no screen).
bool R_UnsetVertexShader()
{
	// A run with no screen (-renderheadless) has no shader set on any card: nothing to unset. The same in R_UnsetPixelShader. Added
	// 2026-12-03 for the AvP port.
	if (Headless)
	{
		return true;
	}

	LastError = d3d.lpD3DDevice->SetVertexShader(NULL);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't set vertex shader to NULL");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_SetPixelShaderConstant: puts numbers (an int, a float, three, four or a matrix) in the pixel shader's register named at that place
// of its list; false when they can't be put there.
bool R_SetPixelShaderConstant(r_PixelShader &pixelShader, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	uint32_t sizeInBytes = 0;

	// REFUSED, NEVER READ PAST: a shader with no constant table (one that was let go of: R_ReleasePixelShader empties it; or one that never had
	// one), a register number past the shader's own list of constants, or nothing to set. Each was only an assert, which the game players run leaves out:
	// the table was then called through an empty pointer, or the list read past its end
	if (!pixelShader.constantTable || !constantData || registerIndex >= pixelShader.constantsArray.size())
	{
		return false;
	}

	switch (type)
	{
		case CONST_INT:
			sizeInBytes = 4; // sizeof(float);
			break;

		case CONST_FLOAT:
			sizeInBytes = 4; // sizeof(float);
			break;

		case CONST_VECTOR3:
			sizeInBytes = 12; // sizeof(float) * 3;
			break;

		case CONST_VECTOR4:
			sizeInBytes = 16; // sizeof(float) * 4;
			break;

		case CONST_MATRIX:
			sizeInBytes = 64; // sizeof(float) * 16;
			break;

		default:
			LogErrorString("Unknown shader constant type");
			return false;
			break;
	}

	LastError = pixelShader.constantTable->SetValue(d3d.lpD3DDevice, pixelShader.constantsArray[registerIndex], constantData, sizeInBytes);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't SetValue for pixel shader " + pixelShader.shaderName);
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_SetVertexShaderConstant: the same for a vertex shader.
bool R_SetVertexShaderConstant(r_VertexShader &vertexShader, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	uint32_t sizeInBytes = 0;

	// REFUSED, NEVER READ PAST: a shader with no constant table (one that was let go of: R_ReleaseVertexShader empties it; or one that never had
	// one), a register number past the shader's own list of constants, or nothing to set. Each was only an assert, which the game players run leaves out:
	// the table was then called through an empty pointer, or the list read past its end
	if (!vertexShader.constantTable || !constantData || registerIndex >= vertexShader.constantsArray.size())
	{
		return false;
	}

	switch (type)
	{
		case CONST_INT:
			sizeInBytes = 4; // sizeof(float);
			break;

		case CONST_FLOAT:
			sizeInBytes = 4; // sizeof(float);
			break;

		case CONST_VECTOR3:
			sizeInBytes = 12; // sizeof(float) * 3;
			break;

		case CONST_VECTOR4:
			sizeInBytes = 16; // sizeof(float) * 4;
			break;

		case CONST_MATRIX:
			sizeInBytes = 64; // sizeof(float) * 16;
			break;

		default:
			LogErrorString("Unknown shader constant type");
			return false;
			break;
	}

	LastError = vertexShader.constantTable->SetValue(d3d.lpD3DDevice, vertexShader.constantsArray[registerIndex], constantData, sizeInBytes);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't SetValue for vertex shader " + vertexShader.shaderName);
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_SetPixelShader: makes this the pixel shader the card runs.
bool R_SetPixelShader(r_PixelShader &pixelShader)
{
	LastError = d3d.lpD3DDevice->SetPixelShader(pixelShader.shader);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't set pixel shader " + pixelShader.shaderName);
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// R_UnsetPixelShader: takes the pixel shader off the card.
bool R_UnsetPixelShader()
{
	// none in a run with no screen (R_UnsetVertexShader says why)
	if (Headless)
	{
		return true;
	}

	LastError = d3d.lpD3DDevice->SetPixelShader(NULL);
	if (FAILED(LastError))
	{
		Con_PrintError("Can't set pixel shader to NULL");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// removes pure red colour from a texture. used to remove red outline grid on small font texture.
// we remove the grid as it can sometimes bleed onto text when we use texture filtering. maybe add params for passing width/height?
void DeRedTexture(Texture &texture)
{
	uint8_t *srcPtr = NULL;
	uint8_t *destPtr = NULL;
	uint32_t pitch = 0;

	// lock texture
	if (!R_LockTexture(texture, &srcPtr, &pitch, TextureLock_Normal))
	{
		Con_PrintError("DeRedTexture call failed - can't lock texture");
		return;
	}

	// loop, setting all full red pixels to black
	for (uint32_t y = 0; y < texture.height; y++)
	{
		destPtr = (srcPtr + y*pitch);

		for (uint32_t x = 0; x < texture.width; x++)
		{
			if ((destPtr[BO_RED] == 255) && (destPtr[BO_BLUE] == 0) && (destPtr[BO_GREEN] == 0))
			{
				destPtr[BO_RED] = 0; // set to black
			}

			destPtr += sizeof(uint32_t); // move over an entire 4 byte pixel
		}
	}

	R_UnlockTexture(texture);
}

// A picture with all its smaller copies, in this format (square for a relief map, twice as wide as high for a planet's). The size comes from a stranger's file, so this asks the card first, and then looks at what it really made. A texture that
// comes out any other size or format is given back: unlike a picture of the game's own, nothing here can make do with a different one, because its bytes are copied in as they are.
static bool CreateWithCopies(uint32_t width, uint32_t height, uint32_t levels, D3DFORMAT format, uint8_t bitsPerPixel, Texture &texture)
{
	texture.texture = NULL;

	D3DCAPS9 caps;

	if (FAILED(d3d.lpD3DDevice->GetDeviceCaps(&caps)) || width > caps.MaxTextureWidth || height > caps.MaxTextureHeight || !(caps.TextureCaps & D3DPTEXTURECAPS_MIPMAP))
	{
		return false;
	}

	LPDIRECT3DTEXTURE9 made = NULL;

	LastError = d3d.lpD3DDevice->CreateTexture(width, height, levels, 0, format, D3DPOOL_MANAGED, &made, NULL);
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	D3DSURFACE_DESC description;

	if (made->GetLevelCount() != levels || FAILED(made->GetLevelDesc(0, &description)) || description.Width != width || description.Height != height || description.Format != format)
	{
		made->Release();
		return false;
	}

	texture.bitsPerPixel = bitsPerPixel;
	texture.width  = width;
	texture.height = height;
	texture.realWidth  = width;
	texture.realHeight = height;
	texture.usage   = TextureUsage_Normal;
	texture.texture = made;
	texture.isValid = true;

	return true;
}

// At four bytes a pixel, for a hand-made relief map (texture_relief.cpp)
bool R_CreateTextureWithCopies(uint32_t side, uint32_t levels, Texture &texture)
{
	return CreateWithCopies(side, side, levels, D3DFMT_A8R8G8B8, 32, texture);
}

// In DXT5, which the card unpacks itself, for a planet's or a moon's picture (planet_picture.cpp). DXT5 takes a byte a pixel, so it says 8 bits a
// pixel: the texture manager's count of memory is right, and the relief maps, which read only pictures of 32, never take it for one of theirs.
bool R_CreateDxt5TextureWithCopies(uint32_t width, uint32_t height, uint32_t levels, Texture &texture)
{
	return CreateWithCopies(width, height, levels, D3DFMT_DXT5, 8, texture);
}

// R_LockTextureCopy: opens one of a picture's smaller copies for writing and gives its place and row length.
bool R_LockTextureCopy(Texture &texture, uint32_t level, uint8_t **data, uint32_t *pitch)
{
	D3DLOCKED_RECT lock;

	LastError = texture.texture->LockRect(level, &lock, NULL, 0);
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	*data = static_cast<uint8_t*>(lock.pBits);
	*pitch = lock.Pitch;
	return true;
}

// R_UnlockTextureCopy: closes that copy.
bool R_UnlockTextureCopy(Texture &texture, uint32_t level)
{
	LastError = texture.texture->UnlockRect(level);
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// The most bytes a picture file read by name may hold: a 4096 x 4096 picture at 32 bits (64 MiB, bmp_picture.h's most too), and room for a
// picture file's heading, notes and footer
static const uint32_t kPictureFileMostBytes = 64u * 1024u * 1024u + 64u * 1024u;

// A picture from a file, by its name: today the console's font, console_font.tga (Font_Load, avpx/engine/text/Fonts.cpp). The file is read through
// FileStream, which asks its size of the open file before anything is read (input_file_size.h), and only a file no bigger than
// kPictureFileMostBytes is read at all. D3DX then makes the picture from those bytes, with the same settings as before. Only a file of that name
// itself is used, as before, never one inside a fast file. (Changed 2026-12-18 for the AvP port: D3DXCreateTextureFromFileEx read the file by
// its name, with no size asked.)
bool R_CreateTextureFromFile(const std::string &fileName, Texture &texture)
{
	D3DXIMAGE_INFO imageInfo;

	// ensure this will be NULL unless we successfully create it
	texture.texture = NULL;

	FileStream file;

	if (!file.Open(fileName, FileStream::FileRead, FileStream::SkipFastFileCheck) || !file.IsGood())
	{
		LogErrorString("The picture file '" + fileName + "' couldn't be opened", __LINE__, kThisFile);
		return false;
	}

	uint32_t const size = file.GetFileSize();

	if (size == 0 || size == INVALID_FILE_SIZE || size > kPictureFileMostBytes)
	{
		LogErrorString("The picture file '" + fileName + "' isn't read: it holds " + std::to_string(size) + " bytes, and a picture file may hold 1 to " +
			std::to_string(kPictureFileMostBytes), __LINE__, kThisFile);
		return false;
	}

	std::vector<uint8_t> bytes(size);

	if (file.ReadBytes(&bytes[0], size) != size || file.RanOutOfData())
	{
		LogErrorString("The picture file '" + fileName + "' couldn't be read whole", __LINE__, kThisFile);
		return false;
	}

	LastError = D3DXCreateTextureFromFileInMemoryEx(d3d.lpD3DDevice,
		&bytes[0],
		size,
		D3DX_DEFAULT,			// width
		D3DX_DEFAULT,			// height
		1,						// mip levels
		0,						// usage
		D3DFMT_UNKNOWN,			// format
		D3DPOOL_MANAGED,
		D3DX_FILTER_NONE,
		D3DX_FILTER_NONE,
		0,
		&imageInfo,
		NULL,
		&texture.texture
		);

	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		texture.texture = NULL;
		return false;
	}

	// check to see if D3D resized our texture
	D3DSURFACE_DESC surfaceDescription;
	texture.texture->GetLevelDesc(0, &surfaceDescription);

	texture.realWidth  = surfaceDescription.Width;
	texture.realHeight = surfaceDescription.Height;

	// save the original width and height
	texture.width  = imageInfo.Width;
	texture.height = imageInfo.Height;
	texture.bitsPerPixel = 32; // this should be ok?
	texture.usage = TextureUsage_Normal;

	return true;
}

// R_CreateTextureFromAvPTexture: makes a picture on the card from one of the game's own, for the usage named; false when it can't.
bool R_CreateTextureFromAvPTexture(AVPTEXTURE &AvPTexture, enum TextureUsage usageType, Texture &texture)
{
	D3DPOOL texturePool;
	uint32_t textureUsage;
	LPDIRECT3DTEXTURE9 d3dTexture = NULL;

	// ensure this will be NULL unless we successfully create it
	texture.texture = NULL;

	switch (usageType)
	{
		case TextureUsage_Normal:
		{
			texturePool  = D3DPOOL_MANAGED;
			textureUsage = 0;
			break;
		}
		case TextureUsage_Dynamic:
		{
			texturePool  = D3DPOOL_DEFAULT;
			textureUsage = D3DUSAGE_DYNAMIC;
			break;
		}
		default:
		{
			Con_PrintError("Invalid texture usageType value in R_CreateTextureFromAvPTexture()");
			return false;
		}
	}

	// fill tga header
	TgaHeader.idlength = 0;
	TgaHeader.x_origin = AvPTexture.width;
	TgaHeader.y_origin = AvPTexture.height;
	TgaHeader.colourmapdepth	= 0;
	TgaHeader.colourmaplength	= 0;
	TgaHeader.colourmaporigin	= 0;
	TgaHeader.colourmaptype		= 0;
	TgaHeader.datatypecode		= 2;		// RGB
	TgaHeader.bitsperpixel		= 32;
	TgaHeader.imagedescriptor	= 0x20;		// set origin to top left
	TgaHeader.width = AvPTexture.width;
	TgaHeader.height = AvPTexture.height;

	// size of raw image data
	uint32_t imageSize = AvPTexture.height * AvPTexture.width * sizeof(uint32_t);

	// create new buffer for header and image data
	uint8_t *buffer = new uint8_t[sizeof(TGA_HEADER) + imageSize];

	// copy header and image data to buffer
	memcpy(buffer, &TgaHeader, sizeof(TGA_HEADER));

	uint8_t *imageData = buffer + sizeof(TGA_HEADER);

	// loop, converting RGB to BGR for D3DX function
	for (uint32_t i = 0; i < imageSize; i+=4)
	{
		// ARGB
		// BGR
		imageData[i+2] = AvPTexture.buffer[i];
		imageData[i+1] = AvPTexture.buffer[i+1];
		imageData[i]   = AvPTexture.buffer[i+2];
		imageData[i+3] = AvPTexture.buffer[i+3];
	}

	if (FAILED(D3DXCreateTextureFromFileInMemoryEx(d3d.lpD3DDevice,
		buffer,
		sizeof(TGA_HEADER) + imageSize,
		AvPTexture.width,
		AvPTexture.height,
		1, // mips
		textureUsage,
		D3DFMT_A8R8G8B8,
		texturePool,
		D3DX_FILTER_NONE,
		D3DX_FILTER_NONE,
		0,
		NULL,
		0,
		&d3dTexture)))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		delete[] buffer;
		texture.texture = NULL;
		return false;
	}

	// check to see if D3D resized our texture
	D3DSURFACE_DESC surfaceDescription;
	d3dTexture->GetLevelDesc(0, &surfaceDescription);

	texture.realWidth  = surfaceDescription.Width;
	texture.realHeight = surfaceDescription.Height;

	// set texture struct members
	texture.bitsPerPixel = 32; // set to 32 for now
	texture.width   = AvPTexture.width;
	texture.height  = AvPTexture.height;
	texture.usage   = usageType;
	texture.texture = d3dTexture;

	delete[] buffer;
	return true;
}

// IsPowerOfTwo: whether value is a power of two.
bool IsPowerOfTwo(uint32_t value)
{
	return ((value & (value - 1)) == 0);
}

// RoundUpToNextPowerOfTwo: the smallest power of two that is not under value.
uint32_t RoundUpToNextPowerOfTwo(uint32_t value)
{
	value--;
	value |= value >> 1;  // handle  2 bit numbers
	value |= value >> 2;  // handle  4 bit numbers
	value |= value >> 4;  // handle  8 bit numbers
	value |= value >> 8;  // handle 16 bit numbers
	value |= value >> 16; // handle 32 bit numbers
	value++;

	return value;
}

// R_CreateTexture: makes an empty picture of this size and depth for the usage named; false when it can't.
bool R_CreateTexture(uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usageType, Texture &texture)
{
	D3DPOOL texturePool;
	D3DFORMAT textureFormat;
	uint32_t textureUsage;
	LPDIRECT3DTEXTURE9 d3dTexture = NULL;

	// ensure this will be NULL unless we successfully create it
	texture.texture = NULL;

	switch (usageType)
	{
		case TextureUsage_Normal:
		{
			texturePool  = D3DPOOL_MANAGED;
			textureUsage = 0;
			break;
		}
		case TextureUsage_Dynamic:
		{
			texturePool  = D3DPOOL_DEFAULT;
			textureUsage = D3DUSAGE_DYNAMIC;
			break;
		}
		// A PICTURE DRAWN INTO ON THE CARD (TextureManager.h; added 2026-11-23 for the level editor's live picker panes): on the card alone,
		// so the texture manager releases it for a reset of the device and makes it again after; 32 bits a pixel with its see-through kept (below)
		case TextureUsage_RenderTarget:
		{
			texturePool  = D3DPOOL_DEFAULT;
			textureUsage = D3DUSAGE_RENDERTARGET;

			if (bitsPerPixel != 32)
			{
				Con_PrintError("A texture drawn into (" + texture.name + ") is 32 bits a pixel only, so it's left out");
				return false;
			}

			break;
		}
		default:
		{
			Con_PrintError("Invalid texture usageType value in R_CreateTexture()");
			return false;
		}
	}

	switch (bitsPerPixel)
	{
		case 32:
		{
			textureFormat = D3DFMT_A8R8G8B8;
			break;
		}
		case 16:
		{
			textureFormat = D3DFMT_A1R5G5B5;
			break;
		}
		case 8:
		{
			textureFormat = D3DFMT_L8;
			break;
		}
		default:
		{
			Con_PrintError("Invalid bitsPerPixel value in R_CreateTexture()");
			return false;
		}
	}

	// A run with no screen (-renderheadless, render_tripwire.h) has no card to ask or to hold a picture: it's made in memory at the size
	// asked (Tripwire_MemoryPicture), so its file is still read, decoded and checked as on a card, and it keeps its own id. Added 2026-12-03
	// for the AvP port.
	if (Headless)
	{
		IDirect3DTexture9 *const picture = Tripwire_MemoryPicture(width, height, bitsPerPixel / 8);

		if (!picture)
		{
			Con_PrintError("A run with no screen can't hold texture " + texture.name + " at " + std::to_string(width) + " x " + std::to_string(height) + ", so it's left out");
			return false;
		}

		texture.bitsPerPixel = bitsPerPixel;
		texture.width  = width;
		texture.height = height;
		texture.realWidth  = width;
		texture.realHeight = height;
		texture.usage   = usageType;
		texture.texture = picture;
		texture.isValid = true;

		return true;
	}

	uint32_t realWidth  = width;
	uint32_t realHeight = height;

	D3DXCheckTextureRequirements(d3d.lpD3DDevice, &realWidth, &realHeight, NULL, textureUsage, &textureFormat, texturePool);

	// A picture drawn into keeps its see-through, or its owner's drawing would cover what lies under it: a card that offers another format for it
	// (D3DXCheckTextureRequirements changes the format to one it can make) can't make one, and says so
	if (usageType == TextureUsage_RenderTarget && textureFormat != D3DFMT_A8R8G8B8)
	{
		Con_PrintError("This graphics card can't draw into a picture with see-through (" + texture.name + "), so it's left out");
		return false;
	}

	// That can answer with less than was asked for, and whoever asked is going to write the size they asked for. See texture_size_check.h
	if (!TextureSize_IsEnough(width, height, bitsPerPixel, realWidth, realHeight, TextureSize_BitsPerPixel(textureFormat)))
	{
		Con_PrintError("This graphics card can't hold texture " + texture.name + " at " + std::to_string(width) + " x " + std::to_string(height) + ", so it's left out");
		return false;
	}

	// create the d3d9 texture
	LastError = d3d.lpD3DDevice->CreateTexture(realWidth, realHeight, 1, textureUsage, textureFormat, texturePool, &d3dTexture, NULL);
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	// set texture struct members
	texture.bitsPerPixel = bitsPerPixel;
	texture.width  = width;
	texture.height = height;
	texture.realWidth  = realWidth;
	texture.realHeight = realHeight;
	texture.usage   = usageType;
	texture.texture = d3dTexture;
	texture.isValid = true;

	return true;
}

// R_ReleaseTexture: lets go of a picture's copy on the card.
void R_ReleaseTexture(Texture &texture)
{
	if (texture.texture) {
		texture.texture->Release();
		texture.texture = NULL;
	}
}

// R_ReleaseVertexShader: lets go of a vertex shader.
void R_ReleaseVertexShader(r_VertexShader &vertexShader)
{
	if (vertexShader.shader) {
		vertexShader.shader->Release();
		vertexShader.shader = 0;
	}

	// release the constant table too
	if (vertexShader.constantTable) {
		vertexShader.constantTable->Release();
		vertexShader.constantTable = 0;
	}
}

// R_ReleasePixelShader: lets go of a pixel shader.
void R_ReleasePixelShader(r_PixelShader &pixelShader)
{
	if (pixelShader.shader) {
		pixelShader.shader->Release();
		pixelShader.shader = 0;
	}

	// release the constant table too
	if (pixelShader.constantTable) {
		pixelShader.constantTable->Release();
		pixelShader.constantTable = 0;
	}
}

// R_ChangeResolution: resets the device to a new screen size, letting go of what lives on the card first and making it again after;
// false when it can't.
bool R_ChangeResolution(uint32_t width, uint32_t height)
{
	// don't bother resetting device if we're already using the requested settings
	if ((width == d3d.d3dpp.BackBufferWidth) && (height == d3d.d3dpp.BackBufferHeight)) {
		return true;
	}

	ThisFramesRenderingHasFinished();

	ReleaseVolatileResources();

	d3d.d3dpp.BackBufferWidth  = width;
	d3d.d3dpp.BackBufferHeight = height;

	// try reset the device
	LastError = d3d.lpD3DDevice->Reset(&d3d.d3dpp);
	if (FAILED(LastError))
	{
		// log an error message
		std::stringstream sstream;
		sstream << "Can't set resolution " << width << " x " << height << ". Setting default safe values";
		Con_PrintError(sstream.str());

		// this'll occur if the resolution width and height passed aren't usable on this device
		if (D3DERR_INVALIDCALL == LastError)
		{
			// set some default, safe resolution?
			width  = 800;
			height = 600;

			d3d.d3dpp.BackBufferWidth  = width;
			d3d.d3dpp.BackBufferHeight = height;

			// try reset again, if it doesnt work, bail out
			LastError = d3d.lpD3DDevice->Reset(&d3d.d3dpp);
			if (FAILED(LastError)) {
				LogDxError(LastError, __LINE__, kThisFile);
				return false;
			}
		}
		else {
			LogDxError(LastError, __LINE__, kThisFile);
			return false;
		}
	}

	// change the window size
	ChangeWindowsSize(width, height);

	d3d.D3DViewport.Width  = width;
	d3d.D3DViewport.Height = height;

	LastError = d3d.lpD3DDevice->SetViewport(&d3d.D3DViewport);
	if (FAILED(LastError)) {
		LogDxError(LastError, __LINE__, kThisFile);
	}

	ScreenDescriptorBlock.SDB_Width     = width;
	ScreenDescriptorBlock.SDB_Height    = height;
//	ScreenDescriptorBlock.SDB_Depth		= colourDepth;
	ScreenDescriptorBlock.SDB_Size      = width*height;
	ScreenDescriptorBlock.SDB_CentreX   = width/2;
	ScreenDescriptorBlock.SDB_CentreY   = height/2;

	ScreenDescriptorBlock.SDB_ProjX     = width/2;
	ScreenDescriptorBlock.SDB_ProjY     = height/2;

	ScreenDescriptorBlock.SDB_ClipLeft  = 0;
	ScreenDescriptorBlock.SDB_ClipRight = width;
	ScreenDescriptorBlock.SDB_ClipUp    = 0;
	ScreenDescriptorBlock.SDB_ClipDown  = height;

	// aspect ratio
	d3d.aspectRatio = (float)width / (float)height;

	CreateVolatileResources();

	SetTransforms();

	d3d.effectSystem->Reset();

	ThisFramesRenderingHasBegun();

	return true;
}

// need to redo all the enumeration code here, as it's not very good..
// The card's own device, made as the settings ask: the adapter, its display mode and formats, the window's size, and the presentation
// (d3dpp). width and height come in as the settings' and go out as the mode chosen. False, with the reason in the console, when there's
// no Direct3D or no device. (Moved out of InitialiseDirect3D 2026-12-03 for the AvP port, so that a run with no
// screen can take another way: its lines are as they were, d3dpp now given to it.)
static bool MakeTheCardsDevice(uint32_t &width, uint32_t &height, bool useTripleBuffering, bool useVSync, D3DPRESENT_PARAMETERS &d3dpp)
{
	// set some defaults
	uint32_t defaultDevice = D3DADAPTER_DEFAULT;
	bool windowed = false;
	D3DFORMAT SelectedDepthFormat = D3DFMT_D24S8;
	D3DFORMAT SelectedAdapterFormat = D3DFMT_X8R8G8B8;
	D3DFORMAT SelectedBackbufferFormat = D3DFMT_X8R8G8B8; // back buffer format

	if (WindowMode == WindowModeSubWindow) {
		windowed = true;
	}

	// Set up Direct3D interface object
	d3d.lpD3D = Direct3DCreate9(D3D_SDK_VERSION);
	if (!d3d.lpD3D)
	{
		Con_PrintError("Could not create Direct3D9 object");
		return false;
	}

	// The video cards in the system, each one's name, and its display modes and their formats, in lists that each have a most
	// (d3_enumerate.cpp). (Modified 2026-11-14, D3D-ENUM-1: this was read here, into lists with no bound.)
	uint32_t numDisplayFormats = sizeof(DisplayFormats) / sizeof(DisplayFormats[0]);
	D3DEnumeration enumeration;
	bool const described = D3D_EnumerateAdapters(d3d.lpD3D, DisplayFormats, numDisplayFormats, d3d.Driver, &d3d.NumDrivers, &enumeration);

	Con_PrintMessage("\t Found " + Util::IntToString(enumeration.adaptersFound) + " video adapter(s)");

	if (!described)
	{
		LastError = enumeration.failure;
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	if (enumeration.adaptersFound > MAX_D3D_DRIVERS)
	{
		Con_PrintMessage("\t Keeping the first " + Util::IntToString(MAX_D3D_DRIVERS) + " of them, the most the list holds");
	}

	if (enumeration.modesLeftOut > 0)
	{
		Con_PrintMessage("\t " + Util::IntToString(enumeration.modesLeftOut) + " display mode(s) left out: each adapter's list holds " +
			Util::IntToString(MAX_D3D_DISPLAY_MODES));
	}

	if (enumeration.formatsLeftOut > 0)
	{
		Con_PrintMessage("\t " + Util::IntToString(enumeration.formatsLeftOut) + " display format(s) left out: each adapter's list holds " +
			Util::IntToString(MAX_D3D_FORMATS));
	}

	Con_PrintMessage("\t Using device: " + std::string(d3d.Driver[defaultDevice].AdapterInfo.Description) + " on display " + std::string(d3d.Driver[defaultDevice].AdapterInfo.DeviceName));

	// store the index of the driver we want to use, before anything below asks about "the" adapter: the video mode's place is looked up
	// on its list, and its depth formats are checked on it. (Modified 2026-11-14 for the AvP port, D3D-ENUM-1: this
	// was set only after those, so on a PC whose chosen adapter isn't adapter 0 they asked adapter 0.)
	d3d.CurrentDriver = defaultDevice;

	// chose an adapter format. take from desktop if windowed.
	if (windowed)
	{
		D3DDISPLAYMODE d3ddm;
		LastError = d3d.lpD3D->GetAdapterDisplayMode(defaultDevice, &d3ddm);
		if (FAILED(LastError))
		{
			Con_PrintError("GetAdapterDisplayMode call failed");
			LogDxError(LastError, __LINE__, kThisFile);
			return false;
		}
		else
		{
			SelectedAdapterFormat = d3ddm.Format;
		}
	}
	else
	{
		// i assume we shouldn't be guessing this?
		SelectedAdapterFormat = D3DFMT_X8R8G8B8;
	}

	// set CurrentVideoMode variable to index display mode that matches user requested settings
	for (uint32_t i = 0; i < d3d.Driver[d3d.CurrentDriver].NumModes; i++)
	{
		if ((width == d3d.Driver[d3d.CurrentDriver].DisplayMode[i].Width)
		 &&(height == d3d.Driver[d3d.CurrentDriver].DisplayMode[i].Height))
		{
			d3d.CurrentVideoMode = i;
			break;
		}
	}

	// -dev -windowed: a test copy's window has a picture size of its own, the largest of this screen's modes that fits its half of the
	// screen, so two copies can run side by side (window_slot.h). The settings' size is left as it is. It's chosen from the modes found
	// above, so the check below always finds it.
	if (windowed)
	{
		int modeWidths[sizeof(d3d.Driver[0].DisplayMode) / sizeof(d3d.Driver[0].DisplayMode[0])];
		int modeHeights[sizeof(d3d.Driver[0].DisplayMode) / sizeof(d3d.Driver[0].DisplayMode[0])];
		int const most = (int)(sizeof(modeWidths) / sizeof(modeWidths[0]));
		int modes = 0;

		for (uint32_t j = 0; j < d3d.Driver[defaultDevice].NumModes && modes < most; j++)
		{
			modeWidths[modes] = (int)d3d.Driver[defaultDevice].DisplayMode[j].Width;
			modeHeights[modes] = (int)d3d.Driver[defaultDevice].DisplayMode[j].Height;
			modes++;
		}

		WindowSlot slot;

		if (WindowSlot_ForThisScreen((unsigned long)::GetWindowLongPtr(hWndMain, GWL_STYLE), modeWidths, modeHeights, modes, &slot))
		{
			width = (uint32_t)slot.pictureWidth;
			height = (uint32_t)slot.pictureHeight;
			Con_PrintMessage("windowed: this copy draws at " + Util::IntToString(width) + " x " + Util::IntToString(height) + ", in its half of the screen");
		}
	}

	// check that the resolution and colour depth the player wants is supported
	bool gotOne = false;
	bool gotValidFormats = false;

	for (uint32_t i = 0; i < (sizeof(DisplayFormats) / sizeof(DisplayFormats[0])); i++)
	{
		for (uint32_t j = 0; j < d3d.Driver[defaultDevice].NumModes; j++)
		{
			// found a usable mode
			if ((d3d.Driver[defaultDevice].DisplayMode[j].Width == width) && (d3d.Driver[defaultDevice].DisplayMode[j].Height == height))
			{
				// try find a matching depth buffer format
				for (uint32_t d = 0; d < (sizeof(DepthFormats) / sizeof(DepthFormats[0])); d++)
				{
					LastError = d3d.lpD3D->CheckDeviceFormat( d3d.CurrentDriver,
												D3DDEVTYPE_HAL,
												SelectedAdapterFormat,
												D3DUSAGE_DEPTHSTENCIL,
												D3DRTYPE_SURFACE,
												DepthFormats[d]);

					// if the format wont work with this depth buffer, try another format
					if (FAILED(LastError))
						continue;

					LastError = d3d.lpD3D->CheckDepthStencilMatch( d3d.CurrentDriver,
											D3DDEVTYPE_HAL,
											SelectedAdapterFormat,
											DisplayFormats[i],
											DepthFormats[d]);

					// we got valid formats
					if (!FAILED(LastError))
					{
						SelectedDepthFormat = DepthFormats[d];
						SelectedBackbufferFormat = DisplayFormats[i];
						gotValidFormats = true;
						gotOne = true;

						// fix this..
						goto gotValidFormats;
					}
				}
			}
		}
	}

	// we jump to here when we have picked all valid formats
	gotValidFormats:

	if (!gotOne)
	{
		Con_PrintError("Couldn't find match for user requested resolution");

		// set some default values?
		width = 800;
		height = 600;
		SelectedBackbufferFormat = DisplayFormats32[0]; // use the first in the list
	}

	// set up the presentation parameters
	ZeroMemory (&d3dpp, sizeof(D3DPRESENT_PARAMETERS));
	d3dpp.hDeviceWindow = hWndMain;
	d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;

	d3dpp.EnableAutoDepthStencil = TRUE;
	d3dpp.AutoDepthStencilFormat = SelectedDepthFormat;
	d3dpp.BackBufferFormat = SelectedBackbufferFormat;

	d3dpp.Windowed = (windowed) ? TRUE : FALSE;

	d3dpp.BackBufferWidth  = width;
	d3dpp.BackBufferHeight = height;

	// setting this to interval one will cap the framerate to monitor refresh
	// the timer goes a bit mad if this isnt capped!
	if (useVSync)
	{
		d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
		Con_PrintMessage("V-Sync is on");
	}
	else
	{
		d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
		Con_PrintMessage("V-Sync is off");
	}

	// resize the win32 window to match our d3d backbuffer size
	ChangeWindowsSize(d3dpp.BackBufferWidth, d3dpp.BackBufferHeight);
	Hudson_SayWhereTheWindowWent();

	d3dpp.BackBufferCount = 1;

	if (useTripleBuffering)
	{
		d3dpp.BackBufferCount = 2;
		d3dpp.SwapEffect = D3DSWAPEFFECT_FLIP;
		Con_PrintMessage("Using triple buffering");
	}

	d3dpp.FullScreen_RefreshRateInHz = D3DPRESENT_RATE_DEFAULT;

#if 0 // NVidia PerfHUD
	UINT adapter_to_use;

	for (UINT Adapter = 0; Adapter < d3d.lpD3D->GetAdapterCount(); Adapter++)
	{
		D3DADAPTER_IDENTIFIER9 Identifier;
		HRESULT Res;

		Res = d3d.lpD3D->GetAdapterIdentifier(Adapter, 0, &Identifier);

		if (strstr(Identifier.Description, "PerfHUD") != 0)
		{
			adapter_to_use = Adapter;

			d3d.lpD3D->CreateDevice(Adapter, D3DDEVTYPE_REF, hWndMain,
			D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3dpp, &d3d.lpD3DDevice);
		}
		else
		{
			LastError = d3d.lpD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWndMain,
			D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3dpp, &d3d.lpD3DDevice);
		}
	}
#endif

//#define USEREFDEVICE

#ifdef USEREFDEVICE
	LastError = d3d.lpD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_REF, hWndMain,
		D3DCREATE_SOFTWARE_VERTEXPROCESSING, &d3dpp, &d3d.lpD3DDevice);
#else

	// Not a pure device (D3DCREATE_PUREDEVICE), which can't be relied on to give a state block, and the shadow pass needs one each frame.
	LastError = d3d.lpD3D->CreateDevice(defaultDevice, D3DDEVTYPE_HAL, hWndMain,
		D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3dpp, &d3d.lpD3DDevice);

	if (FAILED(LastError))
	{
		LastError = d3d.lpD3D->CreateDevice(defaultDevice, D3DDEVTYPE_HAL, hWndMain,
			D3DCREATE_MIXED_VERTEXPROCESSING, &d3dpp, &d3d.lpD3DDevice);
	}
	if (FAILED(LastError))
	{
		LastError = d3d.lpD3D->CreateDevice(defaultDevice, D3DDEVTYPE_HAL, hWndMain,
			D3DCREATE_SOFTWARE_VERTEXPROCESSING, &d3dpp, &d3d.lpD3DDevice);
	}
#endif
	ForgetMostTrianglesInOneDraw();   // a new device, or none: its card's count is asked afresh (R_MostTrianglesInOneDraw)

	if (FAILED(LastError))
	{
		Con_PrintError("Could not create Direct3D device");
		LogDxError(LastError, __LINE__, kThisFile);
		return false;
	}

	return true;
}

// The two pictures every renderer has (renderer.h): a hot pink one for a picture that can't be loaded and a white one for what is drawn with none, and the
// record of the pictures set on the card's stages. render_start.cpp calls this between the vertex declarations and the effects, where the block always was
// (modified 2026-12-15 for the AvP port: it was in InitialiseDirect3D)
static void MakeTheTwoPictures()
{
	// a hot pink picture for one that can't be loaded, and a white one sampled where nothing is textured (what was a NULL texture in the fixed
	// function pipeline), each 1 pixel (one_pixel_picture.cpp)
	// A run with no screen gives both their ids with no texture behind them, as for a card that won't make them (added 2026-12-03 for
	// the AvP port)
	if (Headless)
	{
		MISSING_TEXTURE = Tex_AddTexture("missing", NULL, 1, 1, 32, TextureUsage_Normal);
		NO_TEXTURE = Tex_AddTexture("white", NULL, 1, 1, 32, TextureUsage_Normal);
	}
	else
	{
		MakeOnePixelPicture(d3d.lpD3DDevice, "missing", D3DCOLOR_XRGB(255, 0, 255), MISSING_TEXTURE, "Could not create missing texture signifying texture",
			"Could not lock missing texture signifying texture");
		MakeOnePixelPicture(d3d.lpD3DDevice, "white", D3DCOLOR_XRGB(255, 255, 255), NO_TEXTURE, "Could not create white texture for shader sampling",
			"Could not lock white texture for shader sampling");
	}

	setTextureArray.resize(kMaxTextureStages);
}

// InitialiseDirect3D: starts Direct3D 9: the adapters and their modes, the device (or the stand-in in a run with no screen), then what
// every renderer makes at its start (render_start.cpp); false when the game can't draw.
bool InitialiseDirect3D()
{
	// clear log file first, then write header text
//	ClearLog();
	Con_PrintMessage("Starting to initialise Direct3D9");

	// The screen size the settings file asks for. The file is outside input: a size no screen can have (0, a minus number, too large) is refused here
	// and 800 x 600 is used, with a screen or without one (screen_size.h). A size that can be a screen still has to be one of the card's modes
	// (MakeTheCardsDevice)
	int heldWidth = 0, heldHeight = 0;

	if (!ScreenSize_FromSettings(Config_GetInt("[VideoMode]", "Width", kScreenWidthByDefault), Config_GetInt("[VideoMode]", "Height", kScreenHeightByDefault), &heldWidth, &heldHeight))
	{
		LogErrorString("Direct3D can't use the screen size in the settings, so it uses 800 x 600");
	}

	uint32_t width       = (uint32_t)heldWidth;
	uint32_t height      = (uint32_t)heldHeight;
//	uint32_t colourDepth = Config_GetInt("[VideoMode]", "ColourDepth", 32);
	bool useTripleBuffering = Config_GetBool("[VideoMode]", "UseTripleBuffering", false);
	bool useVSync = Config_GetBool("[VideoMode]", "UseVSync", true);

	// Zero d3d structure
	ZeroMemory(&d3d, sizeof(D3DINFO));

	// The presentation's settings: what the card's device is made with, or, in a run with no screen, only the size and formats the rest
	// of this reads
	D3DPRESENT_PARAMETERS d3dpp;
	ZeroMemory(&d3dpp, sizeof(D3DPRESENT_PARAMETERS));

	// A run with no screen (-renderheadless, render_tripwire.h): no Direct3D and no card's device. The stand-in takes the device's place, so
	// everything below that would use one is counted, and answered with a failure. Added 2026-12-03 for the AvP port.
	if (Headless)
	{
		d3d.lpD3DDevice = Tripwire_Device();
		d3dpp.BackBufferWidth = width;
		d3dpp.BackBufferHeight = height;
		d3dpp.BackBufferFormat = D3DFMT_X8R8G8B8;
		d3dpp.AutoDepthStencilFormat = D3DFMT_D24S8;
		Con_PrintMessage("Headless: no Direct3D9 and no device; a stand-in counts every call made to one (render_tripwire.h)");

		// -rendergl: the window gets an OpenGL context (platform_gl.h). If it can't be made, the game stops, as it does for a card that gives no device.
		if (PlatformGL_Asked() && !PlatformGL_MakeContext())
		{
			Con_PrintError("OpenGL: the window could not be given a context (-rendergl); the log says why");
			return false;
		}
	}
	else if (!MakeTheCardsDevice(width, height, useTripleBuffering, useVSync, d3dpp))
	{
		return false;
	}

	// get device capabilities (a run with no screen has none: all zeros, as the stand-in gave; added 2026-12-03 for the AvP port)
	D3DCAPS9 d3dCaps;
	ZeroMemory(&d3dCaps, sizeof(d3dCaps));

	if (!Headless)
	{
		d3d.lpD3DDevice->GetDeviceCaps(&d3dCaps);
	}

	// what the card says it can run, in one plain line (a run with no screen gives the zeros it was made with: "none given"); nothing is decided from it here
	LogString(CardShaderLimits_Line(d3dCaps.VertexShaderVersion, d3dCaps.PixelShaderVersion, d3dCaps.MaxVertexShader30InstructionSlots, d3dCaps.MaxPixelShader30InstructionSlots, d3dCaps.MaxTextureWidth, d3dCaps.MaxTextureHeight));

	// set this to true initially
	d3d.supportsShaders = true;

	// check pixel shader support
	if (d3dCaps.PixelShaderVersion < (D3DPS_VERSION(2,0)))
	{
		Con_PrintError("Device does not support Pixel Shader version 2.0 or greater");
		d3d.supportsShaders = false;
	}

	// check vertex shader support
	if (d3dCaps.VertexShaderVersion < (D3DVS_VERSION(2,0)))
	{
		Con_PrintError("Device does not support Vertex Shader version 2.0 or greater");
		d3d.supportsShaders = false;
	}

	// check and remember if we have dynamic texture support
	if (d3dCaps.Caps2 & D3DCAPS2_DYNAMICTEXTURES)
	{
		d3d.supportsDynamicTextures = true;
	}
	else
	{
		d3d.supportsDynamicTextures = false;
		Con_PrintError("Device does not support D3DUSAGE_DYNAMIC");
	}

	// check texture support
	if (d3dCaps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
	{
		Con_PrintError("Device requires square textures");
	}

	if (d3dCaps.TextureCaps & D3DPTEXTURECAPS_POW2)
	{
		Con_PrintError("Device requires power of two textures");

		// check conditonal support
		if (d3dCaps.TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL)
		{
			Con_PrintError("Device has conditional power of two textures support");
		}
	}

	// check max texture size
	Con_PrintMessage("Max texture size: " + Util::IntToString(d3dCaps.MaxTextureWidth));

	// Log resolution set
	Con_PrintMessage("\t Resolution set: " + Util::IntToString(d3dpp.BackBufferWidth) + " x " + Util::IntToString(d3dpp.BackBufferHeight));

	// Log format set
	switch (d3dpp.BackBufferFormat)
	{
		case D3DFMT_A8R8G8B8:
			Con_PrintMessage("\t Format set: 32bit - D3DFMT_A8R8G8B8");
			break;
		case D3DFMT_X8R8G8B8:
			Con_PrintMessage("\t Format set: 32bit - D3DFMT_X8R8G8B8");
			break;
		case D3DFMT_R8G8B8:
			Con_PrintMessage("\t Format set: 32bit - D3DFMT_R8G8B8");
			break;
		case D3DFMT_A1R5G5B5:
			Con_PrintMessage("\t Format set: 16bit - D3DFMT_A1R5G5B5");
			break;
		case D3DFMT_R5G6B5:
			Con_PrintMessage("\t Format set: 16bit - D3DFMT_R5G6B5");
			break;
		case D3DFMT_X1R5G5B5:
			Con_PrintMessage("\t Format set: 16bit - D3DFMT_X1R5G5B5");
			break;
		default:
			Con_PrintMessage("\t Format set: Unknown");
			break;
	}

	// Log depth buffer format set
	switch (d3dpp.AutoDepthStencilFormat)
	{
		case D3DFMT_D24S8:
			Con_PrintMessage("\t Depth Format set: 24bit and 8bit stencil - D3DFMT_D24S8");
			break;
		case D3DFMT_D24X8:
			Con_PrintMessage("\t Depth Format set: 24bit and 0bit stencil - D3DFMT_D24X8");
			break;
		case D3DFMT_D24FS8:
			Con_PrintMessage("\t Depth Format set: 24bit and 8bit stencil - D3DFMT_D24FS8");
			break;
		case D3DFMT_D32:
			Con_PrintMessage("\t Depth Format set: 32bit and 0bit stencil - D3DFMT_D32");
			break;
		default:
			Con_PrintMessage("\t Depth Format set: Unknown");
			break;
	}
	
	// TODO - this isn't needed with HLSL?
	ZeroMemory (&d3d.D3DViewport, sizeof(d3d.D3DViewport));
	d3d.D3DViewport.X = 0;
	d3d.D3DViewport.Y = 0;
	d3d.D3DViewport.Width = width;
	d3d.D3DViewport.Height = height;
	d3d.D3DViewport.MinZ = 0.0f;
	d3d.D3DViewport.MaxZ = 1.0f;

	// A run with no screen keeps the viewport's numbers, which the game reads, and tells no card (added 2026-12-03 for the AvP port)
	LastError = Headless ? D3D_OK : d3d.lpD3DDevice->SetViewport(&d3d.D3DViewport);
	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
	}

	ScreenDescriptorBlock.SDB_Width     = width;
	ScreenDescriptorBlock.SDB_Height    = height;
//	ScreenDescriptorBlock.SDB_Depth		= colourDepth;
	ScreenDescriptorBlock.SDB_Size      = width*height;
	ScreenDescriptorBlock.SDB_CentreX   = width/2;
	ScreenDescriptorBlock.SDB_CentreY   = height/2;

	ScreenDescriptorBlock.SDB_ProjX     = width/2;
	ScreenDescriptorBlock.SDB_ProjY     = height/2;

	ScreenDescriptorBlock.SDB_ClipLeft  = 0;
	ScreenDescriptorBlock.SDB_ClipRight = width;
	ScreenDescriptorBlock.SDB_ClipUp    = 0;
	ScreenDescriptorBlock.SDB_ClipDown  = height;

	// use an offset for hud items to account for tv safe zones. just use width for now. 15%?
	if (0)
	{
		ScreenDescriptorBlock.SDB_SafeZoneWidthOffset = (width / 100) * 15;
		ScreenDescriptorBlock.SDB_SafeZoneHeightOffset = (height / 100) * 15;
	}
	else
	{
		ScreenDescriptorBlock.SDB_SafeZoneWidthOffset  = 0;
		ScreenDescriptorBlock.SDB_SafeZoneHeightOffset = 0;
	}

	// save a copy of the presentation parameters for use later (device reset, resolution/depth change)
	d3d.d3dpp = d3dpp;

	// set field of view (this needs to be set differently for alien but 77 seems ok for marine and predator
	d3d.fieldOfView = kDefaultFOV;

	// set aspect ratio
	d3d.aspectRatio = (float)width / (float)height;

	// (SetTransforms is the first thing render_start.cpp's start-up does, below)

	// the vertex declarations, the two pictures, the effect manager and every effect: render_start.cpp, the same for every renderer (modified 2026-12-15 for the AvP port: it was here, in this order)
	// A run with no screen has no shader to load, and draws nothing (-renderheadless)
	if (!RenderStart_MakeDeclarationsAndEffects(MakeTheTwoPictures, !Headless))
	{
		return false;
	}


	// create vertex and index buffers
	CreateVolatileResources();

	RenderListInit();

	Con_PrintMessage("Initialised Direct3D9 succesfully");

	return true;
}

// SetTransforms is in render_start.cpp (modified 2026-12-15 for the AvP port: it was here), the same for every renderer
void FlipBuffers()
{
	// The headless run's control (render_tripwire.h): one deliberate call to the stand-in, on the first frame, only with -renderheadlesscontrol
	Tripwire_TheControl();

	// A run with no screen shows nothing and saves no screen: only the frame's timing goes on, as for a frame shown
	if (Headless)
	{
		PlatformGL_ClearAndSwap();   // only with -rendergl: one colour on the window, until the renderer swaps for itself
		FrameTiming_FrameShown();
		return;
	}

	// The render seam's whole-screen picture, for comparing two runs (render_seam.h): nothing unless -dev asked for it. Added 2026-12-03
	// for the AvP port.
	RenderSeam_ScreenBeforeItsShown();

	{
		ProcessorStageClock clock(kProcessorPresent);

		LastError = d3d.lpD3DDevice->Present(NULL, NULL, NULL, NULL);
	}

	if (FAILED(LastError))
	{
		LogDxError(LastError, __LINE__, kThisFile);
	}

	FrameTiming_FrameShown();
}

// ReleaseDirect3D: lets go of everything Direct3D 9 made, the device last.
void ReleaseDirect3D()
{
	// A run with no screen writes how many calls the stand-in had, and from where (render_tripwire.h), before anything is released
	if (Headless)
	{
		Tripwire_Report();
	}

	PlatformGL_FreeContext();   // only with -rendergl

	Font_Release();

	Tex_DeInit();

	// release dynamic vertex buffers, index buffers and textures
	ReleaseVolatileResources();

	// release vertex declarations
	delete d3d.mainDecl;
	delete d3d.surfaceDecl;
	delete d3d.surfaceReliefDecl;
	delete d3d.surfaceStaticDecl;
	delete d3d.surfaceSceneDecl;
	delete d3d.waterDecl;
	delete d3d.waterEdgeDecl;
	delete d3d.rainDecl;
	delete d3d.floodSnowDecl;
	delete d3d.waterSurfaceDecl;
	delete d3d.snowCurtainDecl;

	delete d3d.volumeDecl;
	delete d3d.volumeCutDecl;
	delete d3d.orthoDecl;
	delete d3d.decalDecl;
	delete d3d.fmvDecl;
	delete d3d.tallTextDecl;
	delete d3d.particleDecl;
	delete d3d.rhwDecl;

	// clean up render list classes
	RenderListDeInit();

	delete d3d.effectSystem;
	EditorSkyMap_LetGo();   // the level editor's Sky Map's shaders went with it, and its picture goes before the device (editor_sky_map.h)

	// release device
	SAFE_RELEASE(d3d.lpD3DDevice);
	ForgetMostTrianglesInOneDraw();   // the next device, on whatever card, is asked afresh
	LogString("Releasing Direct3D9 device...");

	// release object
	SAFE_RELEASE(d3d.lpD3D);
	LogString("Releasing Direct3D9 object...");

	// release Direct Input stuff
	ReleaseDirectKeyboard();
	ReleaseDirectMouse();
	ReleaseDirectInput();

	// find a better place to put this
	Config_Save();
}

// ChangeTranslucencyMode: sets the card's blending for the kind of see-through asked for, only when it changes.
void ChangeTranslucencyMode(enum TRANSLUCENCY_TYPE translucencyRequired)
{
	if (CurrentRenderStates.TranslucencyMode == translucencyRequired) {
		return;
	}

	CurrentRenderStates.TranslucencyMode = translucencyRequired;

	switch (CurrentRenderStates.TranslucencyMode)
	{
	 	case TRANSLUCENCY_OFF:
		{
			if (TRIPTASTIC_CHEATMODE || MOTIONBLUR_CHEATMODE)
			{
				if (D3DAlphaBlendEnable != TRUE)
				{
					d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
					D3DAlphaBlendEnable = TRUE;
				}
				if (D3DSrcBlend != D3DBLEND_INVSRCALPHA)
				{
					d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_INVSRCALPHA);
					D3DSrcBlend = D3DBLEND_INVSRCALPHA;
				}
				if (D3DDestBlend != D3DBLEND_SRCALPHA)
				{
					d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
					D3DDestBlend = D3DBLEND_SRCALPHA;
				}
			}
			else
			{
				if (D3DAlphaBlendEnable != FALSE)
				{
					d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
					D3DAlphaBlendEnable = FALSE;
				}
				if (D3DSrcBlend != D3DBLEND_ONE)
				{
					d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
					D3DSrcBlend = D3DBLEND_ONE;
				}
				if (D3DDestBlend != D3DBLEND_ZERO)
				{
					d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
					D3DDestBlend = D3DBLEND_ZERO;
				}
			}
			break;
		}
	 	case TRANSLUCENCY_NORMAL:
		{
			if (D3DAlphaBlendEnable != TRUE)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
				D3DAlphaBlendEnable = TRUE;
			}
			if (D3DSrcBlend != D3DBLEND_SRCALPHA)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				D3DSrcBlend = D3DBLEND_SRCALPHA;
			}
			if (D3DDestBlend != D3DBLEND_INVSRCALPHA)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				D3DDestBlend = D3DBLEND_INVSRCALPHA;
			}
			break;
		}
	 	case TRANSLUCENCY_COLOUR:
		{
			if (D3DAlphaBlendEnable != TRUE)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
				D3DAlphaBlendEnable = TRUE;
			}
			if (D3DSrcBlend != D3DBLEND_ZERO)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
				D3DSrcBlend = D3DBLEND_ZERO;
			}
			if (D3DDestBlend != D3DBLEND_SRCCOLOR)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
				D3DDestBlend = D3DBLEND_SRCCOLOR;
			}
			break;
		}
	 	case TRANSLUCENCY_INVCOLOUR:
		{
			if (D3DAlphaBlendEnable != TRUE)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
				D3DAlphaBlendEnable = TRUE;
			}
			if (D3DSrcBlend != D3DBLEND_ZERO)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
				D3DSrcBlend = D3DBLEND_ZERO;
			}
			if (D3DDestBlend != D3DBLEND_INVSRCCOLOR)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
				D3DDestBlend = D3DBLEND_INVSRCCOLOR;
			}
			break;
		}
  		case TRANSLUCENCY_GLOWING:
		{
			if (D3DAlphaBlendEnable != TRUE)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
				D3DAlphaBlendEnable = TRUE;
			}
			if (D3DSrcBlend != D3DBLEND_SRCALPHA)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				D3DSrcBlend = D3DBLEND_SRCALPHA;
			}
			if (D3DDestBlend != D3DBLEND_ONE)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
				D3DDestBlend = D3DBLEND_ONE;
			}
			break;
		}
		// The picture's own colour times what's drawn, added to the picture, so it can make something up to twice as bright, and black stays black
		case TRANSLUCENCY_BRIGHTEN:
		{
			if (D3DAlphaBlendEnable != TRUE)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
				D3DAlphaBlendEnable = TRUE;
			}
			if (D3DSrcBlend != D3DBLEND_DESTCOLOR)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
				D3DSrcBlend = D3DBLEND_DESTCOLOR;
			}
			if (D3DDestBlend != D3DBLEND_ONE)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
				D3DDestBlend = D3DBLEND_ONE;
			}
			break;
		}
  		case TRANSLUCENCY_DARKENINGCOLOUR:
		{
			if (D3DAlphaBlendEnable != TRUE)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
				D3DAlphaBlendEnable = TRUE;
			}
			if (D3DSrcBlend != D3DBLEND_INVDESTCOLOR)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
				D3DSrcBlend = D3DBLEND_INVDESTCOLOR;
			}

			if (D3DDestBlend != D3DBLEND_ZERO)
			{
				d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
				D3DDestBlend = D3DBLEND_ZERO;
			}
			break;
		}
		default: break;
	}
}

// ChangeZWriteEnable: whether drawing writes to the depth buffer, sent only when it changes.
void ChangeZWriteEnable(enum ZWRITE_ENABLE zWriteEnable)
{
	if (CurrentRenderStates.ZWriteEnable == zWriteEnable) {
		return;
	}

	if (zWriteEnable == ZWRITE_ENABLED)
	{
		LastError = d3d.lpD3DDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
		if (FAILED(LastError))
		{
			LogDebugString("D3DRS_ZWRITEENABLE D3DZB_TRUE failed");
		}
	}
	else if (zWriteEnable == ZWRITE_DISABLED)
	{
		LastError = d3d.lpD3DDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		if (FAILED(LastError))
		{
			LogDebugString("D3DRS_ZWRITEENABLE D3DZB_FALSE failed");
			LogDebugString("DISABLING Z WRITES");
		}
	}
	else
	{
		LOCALASSERT("Unrecognized ZWriteEnable mode"==0);
	}

	CurrentRenderStates.ZWriteEnable = zWriteEnable;
}

// ChangeTextureAddressMode: what a stage does past a picture's edge, sent only when it changes.
void ChangeTextureAddressMode(uint32_t samplerIndex, enum TEXTURE_ADDRESS_MODE textureAddressMode)
{
	if (CurrentRenderStates.TextureAddressMode[samplerIndex] == textureAddressMode) {
		return;
	}

	CurrentRenderStates.TextureAddressMode[samplerIndex] = textureAddressMode;

	if (textureAddressMode == TEXTURE_WRAP)
	{
		// wrap texture addresses
		LastError = d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		if (FAILED(LastError))
		{
			LogDebugString("D3DSAMP_ADDRESSU Wrap fail\n");
		}

		LastError = d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		if (FAILED(LastError))
		{
			LogDebugString("D3DSAMP_ADDRESSV Wrap fail\n");
		}

		LastError = d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP);
		if (FAILED(LastError))
		{
			LogDebugString("D3DSAMP_ADDRESSW Wrap fail\n");
		}
	}
	else if (textureAddressMode == TEXTURE_CLAMP)
	{
		// clamp texture addresses
		LastError = d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		if (FAILED(LastError))
		{
			LogDebugString("D3DSAMP_ADDRESSU Clamp fail\n");
		}

		LastError = d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		if (FAILED(LastError))
		{
			LogDebugString("D3DSAMP_ADDRESSV Clamp fail\n");
		}

		LastError = d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		if (FAILED(LastError))
		{
			LogDebugString("D3DSAMP_ADDRESSW Clamp fail\n");
		}
	}
}

// ChangeFilteringMode: how a stage smooths a picture, sent only when it changes.
void ChangeFilteringMode(uint32_t samplerIndex, enum FILTERING_MODE_ID filteringRequired)
{
	if (CurrentRenderStates.FilteringMode[samplerIndex] == filteringRequired) {
		return;
	}

	CurrentRenderStates.FilteringMode[samplerIndex] = filteringRequired;

	switch (CurrentRenderStates.FilteringMode[samplerIndex])
	{
		case FILTERING_BILINEAR_OFF:
		{
			d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
			d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_MINFILTER, D3DTEXF_POINT);
			break;
		}
		case FILTERING_BILINEAR_ON:
		{
			d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			d3d.lpD3DDevice->SetSamplerState(samplerIndex, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
			break;
		}
		default:
		{
			LogDebugString("Unrecognized filtering mode\n");
			break;
		}
	}
}

// STRAIGHT TO THE CARD (renderer.h; added 2026-12-15 for the AvP port). These are the calls RenderList.cpp made to Direct3D 9 itself, moved
// here unchanged and in the same order, so that file builds with any renderer. The game's record of the card's settings (CurrentRenderStates,
// setTextureArray) isn't touched: the callers put the card back themselves.
void R_StraightSetPicture(uint32_t stage, texID_t textureID, enum TEXTURE_ADDRESS_MODE addressing)
{
	DWORD const mode = (addressing == TEXTURE_WRAP) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP;

	d3d.lpD3DDevice->SetTexture(stage, Tex_GetTexture(textureID));
	d3d.lpD3DDevice->SetSamplerState(stage, D3DSAMP_ADDRESSU, mode);
	d3d.lpD3DDevice->SetSamplerState(stage, D3DSAMP_ADDRESSV, mode);
}

// R_StraightSetFiltering: a stage's filtering, straight on the card, for the level editor's own drawing.
void R_StraightSetFiltering(uint32_t stage, enum FILTERING_MODE_ID filtering)
{
	DWORD const filter = (filtering == FILTERING_BILINEAR_ON) ? D3DTEXF_LINEAR : D3DTEXF_POINT;

	d3d.lpD3DDevice->SetSamplerState(stage, D3DSAMP_MINFILTER, filter);
	d3d.lpD3DDevice->SetSamplerState(stage, D3DSAMP_MAGFILTER, filter);
}

// R_StraightTakePictureOff: takes the picture off a stage, straight on the card, for the editor.
void R_StraightTakePictureOff(uint32_t stage)
{
	d3d.lpD3DDevice->SetTexture(stage, NULL);
}

// R_StraightSetTint: the colour the editor's tint pass draws in (the card's texture factor).
void R_StraightSetTint(uint32_t colour)
{
	d3d.lpD3DDevice->SetRenderState(D3DRS_TEXTUREFACTOR, colour);
}

// R_StraightTintFilled: the tint pass fills polygons, the tint times the corner's colour (true), or draws their lines in the tint alone
// (false).
void R_StraightTintFilled(bool filled)
{
	if (filled)
	{
		d3d.lpD3DDevice->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
		d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
		d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	}
	else
	{
		d3d.lpD3DDevice->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
		d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	}
}

// R_StraightDrawLines: the editor's straight drawing draws lines (true) or fills (false).
void R_StraightDrawLines(bool lines)
{
	d3d.lpD3DDevice->SetRenderState(D3DRS_FILLMODE, lines ? D3DFILL_WIREFRAME : D3DFILL_SOLID);
}

// The level editor's plain picture, and the colour it was made in
static IDirect3DTexture9 *editorPlainTexture = 0;
// editorPlainTextureColour: the colour of the editor's plain 1 by 1 picture.
static unsigned int editorPlainTextureColour = 0;

// R_SetPlainPicture: puts a 1 by 1 picture of this colour on stage 0, making it again only when the colour changes; false when the card
// can't make it.
bool R_SetPlainPicture(uint32_t colour)
{
	if (!editorPlainTexture || editorPlainTextureColour != colour)
	{
		if (editorPlainTexture)
		{
			editorPlainTexture->Release();
			editorPlainTexture = 0;
		}

		if (FAILED(d3d.lpD3DDevice->CreateTexture(1, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &editorPlainTexture, NULL)))
		{
			editorPlainTexture = 0;
			return false;
		}

		D3DLOCKED_RECT rect;

		if (SUCCEEDED(editorPlainTexture->LockRect(0, &rect, NULL, 0)))
		{
			*(unsigned int *)rect.pBits = colour;
			editorPlainTexture->UnlockRect(0);
		}

		editorPlainTextureColour = colour;
	}

	d3d.lpD3DDevice->SetTexture(0, editorPlainTexture);
	return true;
}

// SetRenderStateDefaults: sets every setting of the card the game uses to its starting value, and the record with it.
bool SetRenderStateDefaults()
{
	// none in a run with no screen (R_CreateVertexBuffer says why)
	if (Headless)
	{
		return true;
	}

	const int kNumStages = 8; // TODO, dont hardcode this?

	for (int i = 0; i < kNumStages; i++)
	{
		d3d.lpD3DDevice->SetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		d3d.lpD3DDevice->SetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		d3d.lpD3DDevice->SetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
	}

#if 0 // anisotropic
	d3d.lpD3DDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_ANISOTROPIC);
	d3d.lpD3DDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
	d3d.lpD3DDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_ANISOTROPIC);

	d3d.lpD3DDevice->SetSamplerState(0, D3DSAMP_MAXANISOTROPY, 16);
#endif

/*  // SetTextureStageState is ignored when using HLSL
	d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP,	D3DTOP_MODULATE);
	d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_COLORARG1,	D3DTA_TEXTURE);
	d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_COLORARG2,	D3DTA_DIFFUSE);

	d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAOP,	D3DTOP_MODULATE);
	d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1,	D3DTA_TEXTURE);
	d3d.lpD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2,	D3DTA_DIFFUSE);

	d3d.lpD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP,	D3DTOP_DISABLE);
	d3d.lpD3DDevice->SetTextureStageState(1, D3DTSS_ALPHAOP,	D3DTOP_DISABLE);

	d3d.lpD3DDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
	d3d.lpD3DDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	d3d.lpD3DDevice->SetSamplerState(0, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP);
*/
	float alphaRef = 0.5f;
	d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHAREF,			*((DWORD*)&alphaRef));//(DWORD)0.5);
	d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHAFUNC,		D3DCMP_GREATER);
	d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHATESTENABLE,	TRUE);

	d3d.lpD3DDevice->SetRenderState(D3DRS_CULLMODE,			D3DCULL_NONE);
	d3d.lpD3DDevice->SetRenderState(D3DRS_CLIPPING,			TRUE);
	d3d.lpD3DDevice->SetRenderState(D3DRS_LIGHTING,			FALSE);
	d3d.lpD3DDevice->SetRenderState(D3DRS_SPECULARENABLE,	FALSE);
	
	{
		// set transparency to TRANSLUCENCY_OFF
		d3d.lpD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		D3DAlphaBlendEnable = FALSE;
		
		d3d.lpD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
		D3DSrcBlend = D3DBLEND_ONE;
		
		d3d.lpD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		D3DDestBlend = D3DBLEND_ZERO;

		// make sure render state tracking reflects above setting
		CurrentRenderStates.TranslucencyMode = TRANSLUCENCY_OFF;
	}

	{
		// enable bilinear filtering (FILTERING_BILINEAR_ON)
		for (int i = 0; i < kNumStages; i++)
		{
			d3d.lpD3DDevice->SetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			d3d.lpD3DDevice->SetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);

			// make sure render state tracking reflects above setting
			CurrentRenderStates.FilteringMode[i] = FILTERING_BILINEAR_ON;
		}
	}

	{
		// set texture addressing mode to clamp (TEXTURE_CLAMP)
		for (int i = 0; i < kNumStages; i++)
		{
			d3d.lpD3DDevice->SetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
			d3d.lpD3DDevice->SetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
			d3d.lpD3DDevice->SetSamplerState(i, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);

			// make sure render state tracking reflects above setting
			CurrentRenderStates.TextureAddressMode[i] = TEXTURE_CLAMP;
		}
	}

	{
		// enable z-buffer
		d3d.lpD3DDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);

		// enable z writes (already on by default)
		d3d.lpD3DDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);

		// make sure render state tracking reflects above setting
		CurrentRenderStates.ZWriteEnable = ZWRITE_ENABLED;

		// set less + equal z buffer test
		d3d.lpD3DDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		D3DZFunc = D3DCMP_LESSEQUAL;
	}

	CurrentRenderStates.FogIsOn = 0;
	CurrentRenderStates.WireFrameModeIsOn = 0;

	return true;
}

// THE OLD ROUTE'S RECORD, KEPT AND PUT BACK, for the render seam's compare (render_compare.cpp, render_seam.h). The compare draws a render
// list twice more just before the game's own draw of it, and drawing it the old way changes what this file remembers about the card. Kept
// before and put back after, the record is true again for the game's own draw, as if the compare hadn't happened. One record at a time.
// Added 2026-12-03 for the AvP port.
static RENDERSTATES keptRenderStates;
// keptAlphaBlendEnable, keptSrcBlend, keptDestBlend, keptTextures: the record as R_KeepTheStateRecord kept it.
static bool keptAlphaBlendEnable = false;
static D3DBLEND keptSrcBlend = D3DBLEND_ONE;   // kept source blend
static D3DBLEND keptDestBlend = D3DBLEND_ZERO;   // kept destination blend
static std::vector<texID_t> keptTextures;   // the kept pictures on the stages

// R_KeepTheStateRecord: keeps the record of what is set on the card, before code that sets the card behind it.
void R_KeepTheStateRecord()
{
	keptRenderStates = CurrentRenderStates;
	keptAlphaBlendEnable = D3DAlphaBlendEnable;
	keptSrcBlend = D3DSrcBlend;
	keptDestBlend = D3DDestBlend;
	keptTextures = setTextureArray;
}

// R_PutBackTheStateRecord: puts the kept record back after it.
void R_PutBackTheStateRecord()
{
	CurrentRenderStates = keptRenderStates;
	D3DAlphaBlendEnable = keptAlphaBlendEnable;
	D3DSrcBlend = keptSrcBlend;
	D3DDestBlend = keptDestBlend;
	setTextureArray = keptTextures;
}

// For the render seam's walk (render_seam.cpp): the game's cheat modes that draw even solid polygons blended, as ChangeTranslucencyMode
// does above. The seam asks the game, and never looks at it. Added 2026-12-03 for the AvP port.
bool R_SolidsBlendForTheCheats()
{
	return TRIPTASTIC_CHEATMODE || MOTIONBLUR_CHEATMODE;
}
