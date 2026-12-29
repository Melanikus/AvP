// THE WATER'S READERS BY THE GAME COMPILER'S OWN CODE. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// The level's read and the depth's read (avpx/shaders/hlsl/snowPools.fxh: ReadCardWaterTopWithin, ReadCardDepthOnGround) have their sums in C++ as well
// (avpx/game/weather-water/water_level_read.h), and tests/water_level_read_test.cpp runs those. That proves the sums, not the shader: on 2026-12-23 the game's
// own compiler (Microsoft's old D3DX) dropped one of four sums at the join of the water's two sheets, while the source read right and the C++ sums passed.
// So here each reader is compiled BY THAT COMPILER, exactly as the game's shaders are (the same library, the same call, the same settings), the code it made
// is written out as a listing, the listing is RUN on numbers (tests/shader_listing_run.h), and the result is held against the C++ sums at the same place:
//   - at a join, a ghost on each side of the place in turn and at ten places across a cell (the fault of 2026-12-23 was one side of four);
//   - at 400 places of any water, ground, ghost and floor (the level's tiers, a run, a pool, a cell with no ground);
//   - and the row is shown able to fail: the sums told a wrong scene differ from the code;
//   - and the runner itself: a number that is none, 1 over nothing, an instruction it does not know;
//   - THE GROUND'S OWN SHADERS, whole (they have no sums in C++ to be held against): compiled as the game compiles them and run on any settings and
//     pictures under both readings of what a card does with 1 over nothing: no try may write a number that is none under the harder one;
//   - THE FLAKES' VERTEX SHADER: the height fog's sum for a flake far over a low module's top, and a column of flakes that falls straight (no slant).
// The readers are functions, not shaders, so each is compiled through a few lines that only hand it its numbers (the two wrappers below).
//
// Like tests/shader_test.cpp this loads D3DX once it is running, from where the build puts it, and must be run from the top of the repository.
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <windows.h>
#include <unknwn.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "shader_listing_run.h"
#include "water_tall.h"
#include "water_level_read.h"
#include "water_corner_places.h"
#include "water_step.h"
#include "water_movers.h"

static int checks = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checks++;
	printf("  %s  %s\n", good ? "ok    " : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static std::string Num(double v, int decimals = 1)
{
	char text[64];

	snprintf(text, sizeof(text), "%.*f", decimals, v);
	return text;
}

// Where the build puts Microsoft's libraries (tests/shader_test.cpp says why they are loaded from there and not linked)
static char const *const LibraryFolder = sizeof(void *) == 8 ? "vcpkg_installed\\x64-windows\\bin" : "vcpkg_installed\\x86-windows\\bin";
static char const *const ShaderFolder = "avpx/shaders/hlsl";
size_t const kMostIncludeBytes = 1024 * 1024;   // ours: no file a shader takes in is near this

// AN INCLUDE'S NAME IS TAKEN AS A PATH ONLY IF IT IS A PLAIN FILE NAME OF THE SHADERS FOLDER. The name comes from a shader file's text, which is input like
// any file's: it is read here only as letters, digits and _, then one of the shaders' own endings (.fxh, .psh, .vsh), at most 64 letters in all. So no
// separator, no "..", no drive and no other folder can be named. Every file of the shaders folder that a shader includes has such a name
static bool ShaderIncludeNameIsPlain(std::string const &name)
{
	if (name.size() < 5 || name.size() > 64)
	{
		return false;
	}

	size_t const dot = name.size() - 4;
	std::string const ending = name.substr(dot);

	if (ending != ".fxh" && ending != ".psh" && ending != ".vsh")
	{
		return false;
	}

	for (size_t i = 0; i < dot; i++)
	{
		char const c = name[i];

		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
		{
			return false;
		}
	}

	return true;
}

// The part of D3DX's buffer that is needed here, in Microsoft's order
struct CompilerBuffer : public IUnknown
{
	virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
	virtual DWORD STDMETHODCALLTYPE GetBufferSize() = 0;
};

// What D3DX asks for a file a shader takes in (#include), in Microsoft's order. Only a plain name inside the shaders folder is given, and no file over
// kMostIncludeBytes: the wrappers are ours, but a file's name comes out of shader text (Tao 3)
struct IncludeFromTheShaderFolder
{
	virtual HRESULT STDMETHODCALLTYPE Open(int, char const *name, void const *, void const **data, UINT *bytes)
	{
		if (!name || !data || !bytes || !*name || strlen(name) > 64 || strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.") != strlen(name) || strstr(name, ".."))
		{
			return E_FAIL;
		}

		std::ifstream file((std::filesystem::path(ShaderFolder) / name).string().c_str(), std::ios::binary);
		std::stringstream all;

		all << file.rdbuf();

		std::string const text = all.str();

		if (!file.good() && !file.eof())
		{
			return E_FAIL;
		}

		if (text.empty() || text.size() > kMostIncludeBytes)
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

// D3DXCompileShader (the call the game makes: avpx/renderer/direct3d9/d3_func.cpp CompileTheShader) and D3DXDisassembleShader, written out by hand because
// their header only exists after the game has been built
typedef HRESULT (WINAPI *CompileFromText)(char const *text, UINT length, void const *macros, IncludeFromTheShaderFolder *includes, char const *function, char const *profile,
	DWORD flags, CompilerBuffer **code, CompilerBuffer **messages, IUnknown **constants);
typedef HRESULT (WINAPI *Disassemble)(DWORD const *code, BOOL colours, char const *comments, CompilerBuffer **text);

static CompileFromText compileFromText = NULL;
static Disassemble disassemble = NULL;

// One shader's text compiled by the game's compiler with the game's settings (flags 0), and the code it made read as a listing. False when any step fails
static bool CompiledListing(char const *text, char const *function, char const *profile, ShaderListing *listing)
{
	IncludeFromTheShaderFolder includes;
	CompilerBuffer *code = NULL, *messages = NULL, *written = NULL;
	HRESULT const made = compileFromText(text, (UINT)strlen(text), NULL, &includes, function, profile, 0, &code, &messages, NULL);
	bool good = SUCCEEDED(made) && code;

	if (messages)
	{
		printf("the compiler says: %.*s\n", (int)messages->GetBufferSize(), (char const *)messages->GetBufferPointer());
		messages->Release();
	}

	if (good)
	{
		good = SUCCEEDED(disassemble((DWORD const *)code->GetBufferPointer(), FALSE, NULL, &written)) && written;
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

// THE TWO WRAPPERS: each reader as the ground calls it, every number it takes a setting, so the listing is the reader's own code.
// The depth's read, as the ground's pixels call it: c0: the place on the map (x, y), the floor's y (z), use (w); c1: the map's texels and 1 over each; c2: the tall picture's rows
// (the map's cells along z, the sheet's first row, 1 over the rows, the rows; here one sheet, so the picture's own edge)
static char const *const depthWrapper =
	"#include \"snowPools.fxh\"\n"
	"sampler2D Pic : register(s0);\n"
	"sampler2D CellsPic : register(s1);\n"
	"float4 Where : register(c0);\n"
	"float4 Size : register(c1);\n"
	"float4 Rows : register(c2);\n"
	"float4 ps_main() : COLOR0\n"
	"{\n"
	"    float d = ReadCardDepthOnGround(Pic, CellsPic, Where.xy, Size, Rows, Where.z, float2(0.0f, 0.0f), 1000.0f, Where.w);\n"
	"    return float4(d, d, d, d);\n"
	"}\n";

// The level's read, as the ground's corners call it: c0: the place (x, y), the floor's y (z), the reach (w); c1: the map's size. It gives the level and `pooled`
static char const *const levelWrapper =
	"#include \"snowPools.fxh\"\n"
	"sampler2D Pic : register(s0);\n"
	"sampler2D CellsPic : register(s1);\n"
	"float4 Where : register(c0);\n"
	"float4 Size : register(c1);\n"
	"float4 Rows : register(c2);\n"
	"float4 vs_main() : POSITION\n"
	"{\n"
	"    float pooled;\n"
	"    float top = ReadCardWaterTopWithin(Pic, CellsPic, Where.xy, Size, Rows, Where.z, Where.w, pooled);\n"
	"    return float4(top, pooled, 0.0f, 1.0f);\n"
	"}\n";

// The flow's read, as the ground's pixels call it: the depth's read handing back its shares, and the flow picture blended by them. It gives the flow along x
// and along z, and the depth beside them
static char const *const flowWrapper =
	"#include \"snowPools.fxh\"\n"
	"sampler2D Pic : register(s0);\n"
	"sampler2D CellsPic : register(s1);\n"
	"sampler2D FlowPic : register(s2);\n"
	"float4 Where : register(c0);\n"
	"float4 Size : register(c1);\n"
	"float4 Rows : register(c2);\n"
	"float4 ps_main() : COLOR0\n"
	"{\n"
	"    float4 share;\n"
	"    float2 corner;\n"
	"    float d = ReadCardDepthOnGroundShares(Pic, CellsPic, Where.xy, Size, Rows, Where.z, float2(0.0f, 0.0f), 1000.0f, Where.w, share, corner);\n"
	"    float2 flow = ReadCardFlowByShares(FlowPic, corner, Size, Rows, share);\n"
	"    return float4(flow, d, 0.0f);\n"
	"}\n";

// FOUR CELLS as the card's two pictures hold them, a map of 2 by 2: the read picture (sampler 0: the water, how much a pool may stand, and 0.5 for a ghost)
// and the cells picture (sampler 1: 1 for a ground on this sheet, and the ground's y in its fourth number). The cells are in the readers' own order: the low
// cell, then +x, +z, both
static ListingSample PicturesOf(AvPxLevelCell const cells[4])
{
	std::vector<AvPxLevelCell> const four(cells, cells + 4);

	return [four](int sampler, float u, float v, float out[4])
	{
		int const x = u < 0.5f ? 0 : 1, z = v < 0.5f ? 0 : 1;
		AvPxLevelCell const &c = four[(size_t)(z * 2 + x)];

		if (sampler == 0)
		{
			out[0] = c.depth;
			out[1] = c.stands;
			out[2] = c.ghost ? 0.5f : 0.0f;
			out[3] = 0.0f;
		}
		else if (sampler == 1)
		{
			out[0] = c.hasGround ? 1.0f : 0.0f;
			out[1] = 0.0f;
			out[2] = 10000.0f;
			out[3] = c.ground;
		}
		else if (sampler == 2)
		{
			// the flow picture (snowCardFlow.psh): the cell's net outflow along x and along z
			out[0] = c.flowX;
			out[1] = c.flowZ;
			out[2] = 0.0f;
			out[3] = 0.0f;
		}
		else
		{
			// (a picture these three do not stand in for: numbers that are none, which no check takes for right, so a reader that grows a third picture fails here)
			out[0] = out[1] = out[2] = out[3] = std::numeric_limits<float>::quiet_NaN();
		}
	};
}

// The place a fraction (fx, fz) of the way between the four cells' middles, with the floor's y and one more number, as the wrappers' settings
static std::map<std::string, ListingNumbers> SettingsOf(float fx, float fz, float floorY, float last)
{
	std::map<std::string, ListingNumbers> settings;

	settings["c0"] = ListingNumbers{ (0.5f + fx) / 2.0f, (0.5f + fz) / 2.0f, floorY, last };
	settings["c1"] = ListingNumbers{ 2.0f, 2.0f, 0.5f, 0.5f };
	settings["c2"] = ListingNumbers{ 2.0f, 0.0f, 0.5f, 2.0f };   // the tall picture's rows (snowPools.fxh HoldToSheet): one sheet of 2 rows, the first at row 0: the picture's own edge
	return settings;
}

// The depth by the compiled code; and the level with *pooled. A run that fails gives a number that is none, which no check takes for right
// hard: the two harder readings of what a card does (shader_listing_run.h): a none spreads through min and max, and 1 over nothing is endless
static float DepthByTheCode(ShaderListing const &code, AvPxLevelCell const cells[4], float fx, float fz, float floorY, int use, bool hard = false)
{
	std::map<std::string, ListingNumbers> registers;
	std::string why;

	return ShaderListing_Run(code, SettingsOf(fx, fz, floorY, (float)use), PicturesOf(cells), &registers, &why, hard, hard) ? registers["oC0"][0] : std::numeric_limits<float>::quiet_NaN();
}

static float LevelByTheCode(ShaderListing const &code, AvPxLevelCell const cells[4], float fx, float fz, float floorY, float reach, float *pooled, bool hard = false)
{
	std::map<std::string, ListingNumbers> registers;
	std::string why;

	if (!ShaderListing_Run(code, SettingsOf(fx, fz, floorY, reach), PicturesOf(cells), &registers, &why, hard, hard))
	{
		*pooled = 0.0f;
		return std::numeric_limits<float>::quiet_NaN();
	}

	*pooled = registers["o0"][1];
	return registers["o0"][0];
}

// a number from 0 to 1, the same every time (so a failing place can be found again)
static unsigned long long chance = 88172645463325252ULL;

static float Chance()
{
	chance ^= chance << 13;
	chance ^= chance >> 7;
	chance ^= chance << 17;
	return (float)((chance >> 11) & 0xFFFFFFULL) / (float)0x1000000;
}

// A WHOLE SHADER FILE of the shaders folder, compiled by the game's compiler as the game's own shaders are, its code read as a listing
static bool FileListing(char const *file, char const *function, char const *profile, ShaderListing *listing)
{
	std::ifstream in((std::filesystem::path(ShaderFolder) / file).string().c_str(), std::ios::binary);
	std::stringstream all;

	all << in.rdbuf();

	std::string const text = all.str();

	return !text.empty() && text.size() <= kMostIncludeBytes && CompiledListing(text.c_str(), function, profile, listing);
}

// a number for a setting or an input: of every size a shader is handed, and never exactly 0 (so 1 over nothing can only come from a picture that reads
// nothing, which pictures do: dry ground, no snow, a cell with no water)
static float AnyNumber()
{
	static float const handy[5] = { 1.0f, 0.5f, 2.0f, 0.25f, 4.0f };
	float const kind = Chance();

	return kind < 0.35f ? Chance() + 0.001f : (kind < 0.5f ? (Chance() < 0.5f ? -1.0f : 1.0f) * (Chance() + 0.001f) : (kind < 0.7f ? handy[(int)(5.0f * Chance()) % 5]
		: (kind < 0.85f ? 1000.0f * Chance() + 1.0f : 100.0f * Chance() + 1.0f)));
}

static bool WritesANone(std::map<std::string, ListingNumbers> const &registers)
{
	for (std::pair<std::string const, ListingNumbers> const &one : registers)
	{
		if (one.first[0] == 'o')   // what a shader writes: its colour, its depth, a vertex shader's outputs
		{
			for (float const v : one.second)
			{
				if (!(v == v) || v > 1.0e30f || v < -1.0e30f)
				{
					return true;
				}
			}
		}
	}

	return false;
}

// ONE SHADER ON ANY NUMBERS, UNDER BOTH READINGS: every setting and input it asks for a number of any size, every picture a smooth wave of some height or
// nothing at all, run once as Microsoft describes 1 over nothing (the largest number) and once the harder way (endless, and a none spreading). Gives back in
// how many tries the harder reading writes a number that is none where the plain one writes numbers (a pixel thrown away is not counted). *noneByThePlain:
// tries the plain reading itself writes one; *withNothing: tries with at least one picture that reads nothing. hold (when given): called for each try with
// its settings and inputs, to set the ones a row is about to what the game sends
static int NoneOnAHarderCard(ShaderListing const &code, int tries, int *noneByThePlain, int *withNothing,
	std::function<void(int, std::map<std::string, ListingNumbers> &)> const &hold = nullptr)
{
	std::vector<std::string> asked;
	int harder = 0;

	*noneByThePlain = 0;
	*withNothing = 0;

	for (ListingOp const &op : code.ops)
	{
		for (ListingOperand const &from : op.src)
		{
			bool const setting = from.reg.size() > 1 && from.reg[0] == 'c' && from.reg[1] >= '0' && from.reg[1] <= '9' && code.own.count(from.reg) == 0;
			bool const input = !from.reg.empty() && from.reg[0] == 'v';
			bool isNew = setting || input;

			for (std::string const &have : asked)
			{
				isNew = isNew && have != from.reg;
			}

			if (isNew)
			{
				asked.push_back(from.reg);
			}

			// a setting asked by the address register is one of a row of them: every one of the row is given a number (the listing's own table says how many)
			const std::map<std::string, int>::const_iterator row = code.sizes.find(from.reg);

			for (int more = 1; setting && from.askedFrom >= 0 && row != code.sizes.end() && more < row->second && more < 256; more++)
			{
				std::string const next = "c" + std::to_string(atoi(from.reg.c_str() + 1) + more);
				bool have = code.own.count(next) != 0;

				for (std::string const &one : asked)
				{
					have = have || one == next;
				}

				if (!have)
				{
					asked.push_back(next);
				}
			}
		}
	}

	for (int t = 0; t < tries; t++)
	{
		std::map<std::string, ListingNumbers> settings, plain, hard;
		float wave[16][4][3], height[16];
		bool nothing[16], anyNothing = false;
		std::string why;

		for (std::string const &reg : asked)
		{
			settings[reg] = ListingNumbers{ AnyNumber(), AnyNumber(), AnyNumber(), AnyNumber() };
		}

		if (hold)
		{
			hold(t, settings);
		}

		for (int s = 0; s < 16; s++)
		{
			static float const heights[5] = { 1.0f, 1.0f, 300.0f, 1000.0f, 0.5f };

			for (int c = 0; c < 4; c++)
			{
				wave[s][c][0] = 6.0f * Chance() + 1.0f;
				wave[s][c][1] = 6.0f * Chance() + 1.0f;
				wave[s][c][2] = 6.28f * Chance();
			}

			height[s] = heights[(int)(5.0f * Chance()) % 5];
			nothing[s] = Chance() < 0.15f;
			anyNothing = anyNothing || nothing[s];
		}

		ListingSample const pictures = [&wave, &height, &nothing](int sampler, float u, float v, float out[4])
		{
			int const s = sampler & 15;

			for (int c = 0; c < 4; c++)
			{
				out[c] = nothing[s] ? 0.0f : height[s] * (0.5f + 0.5f * sinf(wave[s][c][0] * u + wave[s][c][1] * v + wave[s][c][2]));
			}
		};

		if (!ShaderListing_Run(code, settings, pictures, &plain, &why) || !ShaderListing_Run(code, settings, pictures, &hard, &why, true, true))
		{
			return tries;   // (a listing that does not run counts as every try wrong)
		}

		*withNothing += anyNothing ? 1 : 0;

		if (WritesANone(plain))
		{
			(*noneByThePlain)++;
		}
		else if (plain.count("killed") == 0 && WritesANone(hard))
		{
			harder++;
		}
	}

	return harder;
}

int main()
{
	std::string const folder = std::filesystem::absolute(std::filesystem::path(LibraryFolder)).string();
	HMODULE const compilerLibrary = LoadLibraryExA((folder + "\\D3DCompiler_43.dll").c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
	HMODULE const d3dx = LoadLibraryExA((folder + "\\D3DX9_43.dll").c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);

	if (!compilerLibrary || !d3dx)
	{
		printf("Couldn't load D3DX9_43.dll from %s. Build the game first, or fetch it as tests.yml does, and run this from the top of the repository.\n", LibraryFolder);
		return 1;
	}

	compileFromText = (CompileFromText)GetProcAddress(d3dx, "D3DXCompileShader");
	disassemble = (Disassemble)GetProcAddress(d3dx, "D3DXDisassembleShader");

	if (!compileFromText || !disassemble)
	{
		puts("The library has not D3DXCompileShader and D3DXDisassembleShader");
		return 1;
	}

	printf("the runner itself: what it does with a number that is none, with 1 over nothing, and with an instruction it does not know\n");
	{
		// a listing written by hand: the greater and the lesser of c0's first two numbers, asked both ways round, and 1 over its third
		char const *const byHand = "ps_3_0\nmax r0.x, c0.x, c0.y\nmax r0.y, c0.y, c0.x\nmin r0.z, c0.x, c0.y\nmin r0.w, c0.y, c0.x\nrcp r1.x, c0.z\nmov oC0, r0\nmov oC1, r1.x\n";
		ShaderListing listing, refused;
		std::string why, whyRefused;
		std::map<std::string, ListingNumbers> settings, plain, hard;
		float const none = std::numeric_limits<float>::quiet_NaN();
		ListingSample const noPictures = [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 0.0f; };

		settings["c0"] = ListingNumbers{ none, 5.0f, 0.0f, 0.0f };

		bool const ran = ShaderListing_Read(byHand, &listing, &why) && ShaderListing_Run(listing, settings, noPictures, &plain, &why) && ShaderListing_Run(listing, settings, noPictures, &hard, &why, true, true);

		Check(ran && plain["oC0"][0] == 5.0f && plain["oC0"][1] == 5.0f && plain["oC0"][2] == 5.0f && plain["oC0"][3] == 5.0f,
			"the greater and the lesser of a none and 5 are 5, whichever of the two the none is (the plain reading)");
		Check(ran && hard["oC0"][0] != hard["oC0"][0] && hard["oC0"][1] != hard["oC0"][1] && hard["oC0"][2] != hard["oC0"][2] && hard["oC0"][3] != hard["oC0"][3],
			"and all four are none by the harder reading");
		Check(ran && plain["oC1"][0] == FLT_MAX && hard["oC1"][0] > FLT_MAX, "1 over nothing is the largest number there is, and endless by the harder reading");
		Check(!ShaderListing_Read("ps_3_0\nm4x4 r0, c0, c1\nmov oC0, r0\n", &refused, &whyRefused) && whyRefused.find("m4x4 r0, c0, c1") != std::string::npos,
			"a listing with an instruction the runner does not know is refused, and the line is said");
	}

	float const kGround = 1000.0f;   // one flat floor's y for the join's rows
	float const kNear = 0.05f;       // mm: the code and the sums are the same sums in 32-bit numbers, in another order

	printf("the game's own compiler makes code of the two readers, and that code can be run\n");
	ShaderListing depthCode, levelCode;
	bool const haveDepth = CompiledListing(depthWrapper, "ps_main", "ps_3_0", &depthCode), haveLevel = CompiledListing(levelWrapper, "vs_main", "vs_3_0", &levelCode);

	Check(haveDepth && haveLevel, "the depth's read as a pixel shader and the level's read as a vertex shader: compiled, listed, and every instruction is one this test runs ("
		+ Num((double)depthCode.ops.size(), 0) + " and " + Num((double)levelCode.ops.size(), 0) + " instructions)");

	if (!haveDepth || !haveLevel)
	{
		printf("%d checks, %d failed\n", checks, checksFailed);
		return 1;
	}

	printf("at a join of the water's two sheets: a ghost beside the place's own cells\n");
	{
		// the second sheet's own cells hold 232 mm, the ghost (the first sheet's cell across a way in) 295 mm, all on one flat floor
		AvPxLevelCell const own = { 0.0f, 232.0f, kGround, true, 1.0f, false }, ghost = { 0.0f, 295.0f, kGround, false, 1.0f, true }, noGhost = { 0.0f, 295.0f, kGround, false, 1.0f, false };
		float worstDepth = 0.0f, worstLevel = 0.0f, mostControl = 0.0f;
		std::string told;
		int places = 0;

		// THE TEN PLACES of 2026-12-23: the ghosts on the +x side, the place from next to its own cell's middle to next to the line. The game's compiler's
		// code read 295.0 at all ten then, where the sums give 235.5 to 293.7
		AvPxLevelCell const line[4] = { own, ghost, own, ghost }, lineUntold[4] = { own, noGhost, own, noGhost };
		float const fxs[5] = { 0.05f, 0.1f, 0.25f, 0.4f, 0.49f }, fzs[2] = { 0.1f, 0.9f };

		for (float const fx : fxs)
		{
			for (float const fz : fzs)
			{
				float pooledCode = 0.0f, pooledSums = 0.0f;
				float const depthCodeSays = DepthByTheCode(depthCode, line, fx, fz, kGround, 2), depthSums = AvPxLevel_DepthOnGroundAt(line, fx, fz, kGround, 2);
				float const levelCodeSays = LevelByTheCode(levelCode, line, fx, fz, kGround, kAvPxLevelPoolUnder, &pooledCode), levelSums = AvPxLevel_ReadAt(line, fx, fz, kGround, kAvPxLevelPoolUnder, &pooledSums);
				float const apartDepth = fabsf(depthCodeSays - depthSums), apartLevel = fabsf(levelCodeSays - levelSums);

				worstDepth = !(apartDepth <= worstDepth) ? apartDepth : worstDepth;   // (a number that is none counts as the worst)
				worstLevel = !(apartLevel <= worstLevel) ? apartLevel : worstLevel;
				// the control: the same code against the sums NOT told of the ghosts
				mostControl = fmaxf(mostControl, fabsf(depthCodeSays - AvPxLevel_DepthOnGroundAt(lineUntold, fx, fz, kGround, 2)));
				places++;

				if (fz < 0.5f)
				{
					told += std::string(told.empty() ? "" : ", ") + Num(depthCodeSays);
				}
			}
		}

		Check(places == 10 && worstDepth <= kNear, "the depth's read at ten places across the cell is the sums' (" + told + " mm from the cell's middle to the line; the most apart " + Num(worstDepth, 4) + " mm)");
		Check(worstLevel <= kNear, "and the level's read at the same ten (the most apart " + Num(worstLevel, 4) + " mm)");
		Check(mostControl > 20.0f, "and this row can fail: against the sums not told of the ghosts the code differs by up to " + Num(mostControl) + " mm");

		// A GHOST ON EACH SIDE IN TURN (the fault was one side of the four: the cell at +x +z), read from each of the four quarters of the square
		float worst = 0.0f;
		int tried = 0;

		for (int side = 0; side < 4; side++)
		{
			AvPxLevelCell cells[4] = { own, own, own, own };

			cells[side] = ghost;

			for (int quarter = 0; quarter < 4; quarter++)
			{
				float const fx = (quarter & 1) ? 0.7f : 0.3f, fz = (quarter >> 1) ? 0.7f : 0.3f;
				float pooledCode = 0.0f, pooledSums = 0.0f;
				float const apartDepth = fabsf(DepthByTheCode(depthCode, cells, fx, fz, kGround, 2) - AvPxLevel_DepthOnGroundAt(cells, fx, fz, kGround, 2));
				float const apartLevel = fabsf(LevelByTheCode(levelCode, cells, fx, fz, kGround, kAvPxLevelPoolUnder, &pooledCode) - AvPxLevel_ReadAt(cells, fx, fz, kGround, kAvPxLevelPoolUnder, &pooledSums));

				worst = !(apartDepth <= worst) ? apartDepth : worst;
				worst = !(apartLevel <= worst) ? apartLevel : worst;
				tried++;
			}
		}

		Check(tried == 16 && worst <= kNear, "a ghost on each of the four sides in turn, read from each quarter of the square: both readers are the sums' at all 16 (the most apart " + Num(worst, 4) + " mm)");
	}

	printf("any water, any ground: the level's tiers, a run, a pool, a ghost, a cell with no ground\n");
	{
		int const kPlaces = 400;
		int apartDepth = 0, apartLevel = 0, apartPooled = 0, withALevel = 0, withAGhost = 0, running = 0, noneWhenHard = 0, dry = 0;
		float worstDepth = 0.0f, worstLevel = 0.0f;
		std::string firstApart;

		for (int k = 0; k < kPlaces; k++)
		{
			AvPxLevelCell cells[4];
			float const base = -4000.0f + 200.0f * Chance();
			bool anyGhost = false;

			for (int i = 0; i < 4; i++)
			{
				float const kind = Chance(), step = Chance();

				cells[i].across = 0.0f;
				cells[i].ground = base + (step < 0.5f ? 20.0f * Chance() : (step < 0.8f ? 300.0f * Chance() - 150.0f : 1600.0f * Chance() - 800.0f));
				cells[i].depth = kind < 0.2f ? 0.0f : (kind < 0.45f ? 40.0f * Chance() : (kind < 0.8f ? 40.0f + 260.0f * Chance() : 300.0f + 1200.0f * Chance()));
				cells[i].stands = Chance() < 0.6f ? 1.0f : (Chance() < 0.5f ? 0.0f : Chance());
				cells[i].ghost = Chance() < 0.12f;
				cells[i].hasGround = !cells[i].ghost && Chance() < 0.9f;
				anyGhost = anyGhost || cells[i].ghost;
				running += cells[i].stands < 0.5f ? 1 : 0;
			}

			// the place: never within a hundredth of a cell of a line between two cells (which cell it lies in is then a matter of the last bit)
			float const fx = 0.02f + 0.46f * Chance() + (Chance() < 0.5f ? 0.5f : 0.0f), fz = 0.02f + 0.46f * Chance() + (Chance() < 0.5f ? 0.5f : 0.0f);
			float const floorY = cells[(int)(4.0f * Chance()) & 3].ground + (Chance() < 0.5f ? 0.0f : 500.0f * Chance() - 250.0f);
			float const reach = Chance() < 0.5f ? kAvPxLevelPoolUnder : 150.0f;
			int const use = (int)(3.0f * Chance()) % 3;
			float pooledCode = 0.0f, pooledSums = 0.0f;
			float const depthCodeSays = DepthByTheCode(depthCode, cells, fx, fz, floorY, use), depthSums = AvPxLevel_DepthOnGroundAt(cells, fx, fz, floorY, use);
			float const levelCodeSays = LevelByTheCode(levelCode, cells, fx, fz, floorY, reach, &pooledCode), levelSums = AvPxLevel_ReadAt(cells, fx, fz, floorY, reach, &pooledSums);
			float const dDepth = fabsf(depthCodeSays - depthSums), dLevel = fabsf(levelCodeSays - levelSums);

			// THE SAME PLACE ON A HARDER CARD: 1 over nothing endless. Before 2026-12-23 the level's read was none there wherever no cell gave a level (the
			// compiler had made its "sum / weight, or the floor" a sum x (1 / weight) mixed in by 0 or 1): the readers now never divide by nothing
			float pooledHard = 0.0f;
			float const depthHard = DepthByTheCode(depthCode, cells, fx, fz, floorY, use, true), levelHard = LevelByTheCode(levelCode, cells, fx, fz, floorY, reach, &pooledHard, true);

			noneWhenHard += (!(fabsf(depthHard - depthSums) <= kNear) || !(fabsf(levelHard - levelSums) <= kNear)) ? 1 : 0;
			dry += pooledSums > 0.0001f ? 0 : 1;
			withALevel += pooledSums > 0.0001f ? 1 : 0;
			withAGhost += anyGhost ? 1 : 0;
			worstDepth = !(dDepth <= worstDepth) ? dDepth : worstDepth;
			worstLevel = !(dLevel <= worstLevel) ? dLevel : worstLevel;
			apartDepth += !(dDepth <= kNear) ? 1 : 0;
			apartLevel += !(dLevel <= kNear) ? 1 : 0;
			apartPooled += ((pooledCode > 0.0001f) != (pooledSums > 0.0001f)) ? 1 : 0;

			if (firstApart.empty() && (!(dDepth <= kNear) || !(dLevel <= kNear)))
			{
				firstApart = " (the first: place " + Num((double)k, 0) + ", f " + Num(fx, 3) + " " + Num(fz, 3) + ", floor " + Num(floorY) + ", use " + Num((double)use, 0) + ", reach " + Num(reach, 0) + ": depth "
					+ Num(depthCodeSays, 3) + " for " + Num(depthSums, 3) + ", level " + Num(levelCodeSays, 3) + " for " + Num(levelSums, 3) + ")";
			}
		}

		Check(apartDepth == 0, "the depth's read at " + Num((double)kPlaces, 0) + " places: " + Num((double)apartDepth, 0) + " apart from the sums by more than " + Num(kNear, 2) + " mm (the most " + Num(worstDepth, 4) + ")" + firstApart);
		Check(apartLevel == 0 && apartPooled == 0, "the level's read at the same places: " + Num((double)apartLevel, 0) + " apart (the most " + Num(worstLevel, 4) + " mm), and whether there is a level at all differs at " + Num((double)apartPooled, 0));
		Check(noneWhenHard == 0 && dry > 20, "and on a card where 1 over nothing is endless and a none spreads, both readers are still the sums' at every place (" + Num((double)noneWhenHard, 0) + " apart; " + Num((double)dry, 0)
			+ " of the places have no level at all, where a sum over a weight of nothing would be asked)");
		Check(withALevel > kPlaces / 5 && withALevel < kPlaces && withAGhost > kPlaces / 5 && running > kPlaces / 2,
			"(those places are of every kind: " + Num((double)withALevel, 0) + " have a level, " + Num((double)withAGhost, 0) + " a ghost among their four cells, and " + Num((double)running, 0) + " of the cells hold running water)");
	}

	printf("the water's flow, read by the shares its depth is read by\n");
	{
		ShaderListing flowCode;
		bool const haveFlow = CompiledListing(flowWrapper, "ps_main", "ps_3_0", &flowCode);

		Check(haveFlow, "the flow's read as a pixel shader: compiled, listed, and every instruction is one this test runs (" + Num((double)flowCode.ops.size(), 0) + " instructions)");

		if (haveFlow)
		{
			int const kPlaces = 400;
			int apart = 0, apartHard = 0, withAGhost = 0;
			float worst = 0.0f;

			for (int k = 0; k < kPlaces; k++)
			{
				AvPxLevelCell cells[4];
				float const base = -4000.0f + 200.0f * Chance();
				bool anyGhost = false;

				for (int i = 0; i < 4; i++)
				{
					float const kind = Chance(), step = Chance();

					cells[i].across = 0.0f;
					cells[i].ground = base + (step < 0.5f ? 20.0f * Chance() : (step < 0.8f ? 300.0f * Chance() - 150.0f : 3200.0f * Chance() - 1600.0f));
					cells[i].depth = kind < 0.2f ? 0.0f : (kind < 0.6f ? 300.0f * Chance() : 300.0f + 1200.0f * Chance());
					cells[i].stands = Chance() < 0.6f ? 1.0f : Chance();
					cells[i].ghost = Chance() < 0.2f;
					cells[i].hasGround = !cells[i].ghost && Chance() < 0.9f;
					cells[i].flowX = 80.0f * Chance() - 40.0f;
					cells[i].flowZ = 80.0f * Chance() - 40.0f;
					anyGhost = anyGhost || cells[i].ghost;
				}

				// (the place: on a ghost's line too, and anywhere else; never within a hundredth of a cell of a line between two cells)
				float const fx = 0.02f + 0.46f * Chance() + (Chance() < 0.5f ? 0.5f : 0.0f), fz = 0.02f + 0.46f * Chance() + (Chance() < 0.5f ? 0.5f : 0.0f);
				float const floorY = cells[(int)(4.0f * Chance()) & 3].ground + (Chance() < 0.5f ? 0.0f : 500.0f * Chance() - 250.0f);
				int const use = (int)(3.0f * Chance()) % 3;
				float sumsX = 0.0f, sumsZ = 0.0f;

				AvPxLevel_FlowOnGroundAt(cells, fx, fz, floorY, use, &sumsX, &sumsZ);

				for (int hard = 0; hard < 2; hard++)
				{
					std::map<std::string, ListingNumbers> registers;
					std::string why;
					bool const ran = ShaderListing_Run(flowCode, SettingsOf(fx, fz, floorY, (float)use), PicturesOf(cells), &registers, &why, hard != 0, hard != 0);
					float const dx = ran ? fabsf(registers["oC0"][0] - sumsX) : std::numeric_limits<float>::quiet_NaN(), dz = ran ? fabsf(registers["oC0"][1] - sumsZ) : std::numeric_limits<float>::quiet_NaN();
					float const dDepth = ran ? fabsf(registers["oC0"][2] - AvPxLevel_DepthOnGroundAt(cells, fx, fz, floorY, use)) : std::numeric_limits<float>::quiet_NaN();
					bool const isApart = !(dx <= kNear) || !(dz <= kNear) || !(dDepth <= kNear);

					(hard ? apartHard : apart) += isApart ? 1 : 0;

					if (!hard)
					{
						worst = !(dx <= worst) ? dx : worst;
						worst = !(dz <= worst) ? dz : worst;
					}
				}

				withAGhost += anyGhost ? 1 : 0;
			}

			Check(apart == 0, "the flow's read at " + Num((double)kPlaces, 0) + " places of any water, ground, ghost and flow: " + Num((double)apart, 0) + " apart from the sums by more than " + Num(kNear, 2)
				+ " mm a step (the most " + Num(worst, 4) + "), the depth beside it the depth's own");
			Check(apartHard == 0 && withAGhost > kPlaces / 4, "and on a card where 1 over nothing is endless and a none spreads: " + Num((double)apartHard, 0) + " apart (" + Num((double)withAGhost, 0) + " of the places have a ghost among their four cells)");
		}
	}

	printf("a place's name taken apart in the card's passes (snowCard.fxh), by the game compiler's own code\n");
	{
		// A PLACE'S NAME (its texel: row x 1024 + x) is the one sum every pass finds a neighbour by. Compiled by the game's compiler and its code run for the
		// first two and the last two names of EVERY row of the tallest picture there can be (eight sheets of 512 rows and their seven empty rows) and of two
		// smaller maps; and for what is no name
		static char const *const kNames =
			"#include \"snowCard.fxh\"\n"
			"float4 Ask : register(c1);\n"
			"float4 ps_name() : COLOR0 { float2 texel = TexelNamed(Ask.x); return float4(texel, IsNamed(Ask.x, texel) ? 1.0f : 0.0f, 0.0f); }\n";
		ShaderListing nameCode;
		bool const listed = CompiledListing(kNames, "ps_name", "ps_3_0", &nameCode);
		ListingSample const noPictures = [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 0.0f; };
		static int const maps[3][2] = { { 512, 512 }, { 264, 171 }, { 5, 3 } };   // cells across, cells along
		long long namesRun = 0, namesWrong = 0, noNames = 0, noNamesWrong = 0;

		Check(listed, "the sum is compiled by the game's compiler, and every instruction of its code is one this test runs");

		for (int m = 0; listed && m < 3; m++)
		{
			int const cellsX = maps[m][0], cellsZ = maps[m][1], sheets = kAvPxTallMostSheets, rows = AvPxTall_Rows(cellsZ, sheets);
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;

			settings["c0"] = ListingNumbers{ (float)cellsX, (float)cellsZ, 1.0f / (float)cellsX, 1.0f / (float)cellsZ };
			settings["c60"] = ListingNumbers{ (float)(cellsZ + 1), (float)sheets, (float)rows, 1.0f / (float)rows };

			for (int row = 0; row < rows; row++)
			{
				int const across[4] = { 0, 1, cellsX - 2, cellsX - 1 };

				for (int a = 0; a < 4; a++)
				{
					settings["c1"] = ListingNumbers{ (float)(row * kAvPxTallNameAcross + across[a]), 0.0f, 0.0f, 0.0f };

					bool const ran = ShaderListing_Run(nameCode, settings, noPictures, &registers, &why, true, true);

					namesRun++;
					namesWrong += (ran && registers["oC0"][0] == (float)across[a] && registers["oC0"][1] == (float)row && registers["oC0"][2] == 1.0f) ? 0 : 1;
				}
			}

			// and what is no name: under 0, not a number, endless, a texel past the map's last cell across, a row past the picture's last, a texel and a half
			float const noName[7] = { -1.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1.0e30f, (float)(kAvPxTallNameAcross + cellsX), (float)(rows * kAvPxTallNameAcross),
				(float)kAvPxTallNameAcross + 1.5f };

			for (int n = 0; n < 7; n++)
			{
				settings["c1"] = ListingNumbers{ noName[n], 0.0f, 0.0f, 0.0f };

				bool const ran = ShaderListing_Run(nameCode, settings, noPictures, &registers, &why, true, true);

				noNames++;
				noNamesWrong += (ran && registers["oC0"][2] == 0.0f) ? 0 : 1;
			}
		}

		Check(listed && namesRun == 4LL * (4103 + 1375 + 31) && namesWrong == 0, "a place's name taken apart, the first two and the last two of every row of eight sheets of a 512, a 171 and a 3 row map (" + Num((double)namesRun, 0)
			+ " names): not its own texel in " + Num((double)namesWrong, 0));
		Check(listed && noNames == 21 && noNamesWrong == 0, "and a name under 0, one that is no number, an endless one, a cell past the map across, a row past the picture's last and a texel and a half name nothing: taken for a cell in "
			+ Num((double)noNamesWrong, 0) + " of " + Num((double)noNames, 0));
	}

	printf("an empty row between two sheets: every pass's own code writes nothing there\n");
	{
		// The row between two sheets holds no cell: it is sent with no ground, its mark, no table and no lip (snow_card_draw.cpp Ready), and each pass must write nothing
		// into it WHATEVER its other pictures hold there (10 in every place, here), so that nothing ever comes to stand between two sheets. Two sheets of a 4 by
		// 4 map: 9 rows, the fifth (row 4) the empty one. Each pass compiled whole by the game's compiler, run at a pixel of that row, with its one switch
		// (snow or water, the first ring or the second, which step) either way, under both readings
		struct ARow
		{
			char const *file;
			int cells, lips, next;        // the stages of its cells, its lips' table and its table of neighbours (-1: it reads none)
			char const *switchAt;          // the setting that holds the pass's switch,
			int switchNumber;              // which of its four numbers,
			float switchOn;                // and what it is when on (0 when off)
		};

		static ARow const passes[] = { { "snowCardFall.psh", 1, -1, 3, "c1", 3, 2.0f }, { "snowCardFlux.psh", 1, -1, 3, "c2", 1, 0.1f }, { "snowCardPairs.psh", 1, -1, 3, "c1", 0, 1.0f }, { "snowCardLips.psh", 1, 2, -1, "c1", 0, 1.0f },
			{ "snowCardSeed.psh", 1, 2, -1, "c3", 1, 1.0f }, { "snowCardShed.psh", 2, 1, -1, "c1", 1, 1.0f }, { "snowCardDoors.psh", 2, -1, -1, "c40", 0, 1.0f }, { "snowCardTaps.psh", 1, -1, -1, "c1", 0, 1.0f / 60.0f }, { "snowCardFlow.psh", 1, -1, 2, "c1", 0, 1.0f }, { "snowCardRead.psh", 1, -1, 3, "c2", 0, 1.0f } };

		for (ARow const &pass : passes)
		{
			ShaderListing code;
			std::string const text = std::string("#include \"") + pass.file + "\"\n", name = pass.file;
			bool const have = CompiledListing(text.c_str(), "ps_main", "ps_3_0", &code);
			int runs = 0, wrote = 0;

			// (a picture's texel from where it is read: 4 across, 9 rows)
			ListingSample const pictures = [&pass](int sampler, float u, float v, float out[4])
			{
				int const row = (int)floorf(v * 9.0f);
				bool const empty = row == 4;

				out[0] = out[1] = out[2] = out[3] = 10.0f;
				(void)u;

				if (sampler == pass.cells)
				{
					out[0] = empty ? 0.0f : 1.0f;
					out[1] = empty ? 0.0f : 1.0f;
					out[2] = empty ? -1.0f : 2000.0f;   // (the most it holds, sent under nothing: the empty row's mark)
					out[3] = empty ? 1.0e9f : 100.0f;
				}
				else if (sampler == pass.lips)
				{
					out[0] = out[1] = out[2] = out[3] = -1.0f;
				}
				else if (sampler == pass.next)
				{
					out[0] = out[1] = out[2] = out[3] = empty ? -1.0f : (float)(1 * kAvPxTallNameAcross + 1);   // (every cell paired with the cell (1, 1))
				}
			};

			for (int way = 0; have && way < 2; way++)
			{
				for (int hard = 0; hard < 2; hard++)
				{
					std::map<std::string, ListingNumbers> settings, registers;
					std::string why;

					for (int c = 1; c < 41; c++)
					{
						settings["c" + std::to_string(c)] = name == "snowCardDoors.psh" ? ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f } : ListingNumbers{ 1.0f, 1.0f, 1.0f, 1.0f };   // (every door open)
					}

					if (name == "snowCardFlux.psh")
					{
						settings["c1"] = ListingNumbers{ 1000.0f, 1.0f / 60.0f, 0.025f, 3000.0f };   // (the cell, the step's seconds, the roughness, the fastest)
						settings["c2"] = ListingNumbers{ 0.0f, 0.1f, 0.5f, 1000.0f };                // (not the start: a step; its switch here is the weighting, on or off)
					}

					settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
					settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
					settings["vPos"] = ListingNumbers{ 1.5f, 4.5f, 0.0f, 0.0f };

					settings[pass.switchAt][(size_t)pass.switchNumber] = way == 0 ? 0.0f : pass.switchOn;   // (the fall's: snow, or water by the flux)

					bool const ran = ShaderListing_Run(code, settings, pictures, &registers, &why, hard == 1, hard == 1);
					// (the read's first ring marks the row "not given", -1, so no ring takes it for water; its second number says a pool may stand: 1)
					bool const read = name == "snowCardRead.psh";
					float const first = (read && way == 0) ? -1.0f : 0.0f, second = read ? 1.0f : 0.0f;

					runs++;
					wrote += (ran && registers["oC0"][0] == first && registers["oC0"][1] == second && registers["oC0"][2] == 0.0f && registers["oC0"][3] == 0.0f) ? 0 : 1;
				}
			}

			Check(have && runs == 4 && wrote == 0, name + ": at a pixel of the empty row, its switch either way and both readings: something written in " + Num((double)wrote, 0) + " of " + Num((double)runs, 0));
		}
	}

	printf("the start: the seed's own code gives a cell its share of what fell, and a floor under cover none\n");
	{
		// The ground under a cover begins dry and fills by the steps (snowCardSeed.psh): it has no share of the rain. Nothing is asked of which rows a cell
		// lies in: two cells of one row, the one with a share of 1 and the other with none; and a cell of a later sheet's rows with a share starts with it
		// too (with a sheet a floor, the ground under the sky lies on several sheets). 5 mm fallen by then
		ShaderListing code;
		bool const have = CompiledListing("#include \"snowCardSeed.psh\"\n", "ps_main", "ps_3_0", &code);
		ListingSample const pictures = [](int sampler, float u, float v, float out[4])
		{
			int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);

			out[0] = out[1] = out[2] = out[3] = sampler == 2 ? -1.0f : 1.0f;   // (the lips' table: none)

			if (sampler == 1)   // the cells: a ground everywhere; the cells of column 2 lie under cover (no share)
			{
				out[1] = x == 2 ? 0.0f : 1.0f;
				out[2] = row == 4 ? -1.0f : 2000.0f;
			}
		};
		int runs = 0, wrong = 0;

		for (int water = 0; have && water < 2; water++)
		{
			for (int hard = 0; hard < 2; hard++)
			{
				std::map<std::string, ListingNumbers> settings, sky, cover, skyOnALaterSheet;
				std::string why;

				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["c3"] = ListingNumbers{ 5.0f, (float)water, 0.0f, 0.0f };
				settings["vPos"] = ListingNumbers{ 1.5f, 1.5f, 0.0f, 0.0f };

				bool ran = ShaderListing_Run(code, settings, pictures, &sky, &why, hard == 1, hard == 1);

				settings["vPos"] = ListingNumbers{ 2.5f, 1.5f, 0.0f, 0.0f };
				ran = ran && ShaderListing_Run(code, settings, pictures, &cover, &why, hard == 1, hard == 1);
				settings["vPos"] = ListingNumbers{ 1.5f, 6.5f, 0.0f, 0.0f };
				ran = ran && ShaderListing_Run(code, settings, pictures, &skyOnALaterSheet, &why, hard == 1, hard == 1);

				runs++;
				wrong += (ran && sky["oC0"][0] == 5.0f && cover["oC0"][0] == 0.0f && skyOnALaterSheet["oC0"][0] == 5.0f) ? 0 : 1;
			}
		}

		Check(have && runs == 4 && wrong == 0, "snow and water, both readings: a cell with a share starts with the 5 mm fallen, on the first sheet's rows or a later one's, and a cell with none (under cover) dry, in all but " + Num((double)wrong, 0) + " of " + Num((double)runs, 0));
	}

	printf("an open door's water, by the doors' pass's own code: what the face gives, the cell under it takes\n");
	{
		// ONE DRAW writes both: the face's pixel and the pixel of the cell under it must come to the same amount. Each of the two is sent the OTHER's name and
		// which of the two it is. Two sheets of a 4 by 4 map, the faces on the first sheet's rows and the cells under them five rows down; the water in
		// sixty-fourths of a millimetre, so every sum here is exact and "the same" means to the bit. Every seventh door is NAMED WRONGLY (the cell under it
		// names the face beside): the two do not name each other, and nothing may move
		ShaderListing code;
		bool const have = CompiledListing("#include \"snowCardDoors.psh\"\n", "ps_main", "ps_3_0", &code);
		float const across = (float)kAvPxTallNameAcross;
		unsigned seed = 77u;
		auto Chance = [&seed]() { seed = seed * 1664525u + 1013904223u; return (float)((seed >> 8) & 0xFFFFu) / 65536.0f; };
		int tries = 0, lost = 0, moved = 0, shutMoved = 0, wronglyNamedMoved = 0;

		for (int t = 0; have && t < 210; t++)
		{
			float const onTop = floorf(Chance() * 64.0f * 300.0f) / 64.0f, most = 2000.0f;
			float const under = t % 3 == 0 ? most - floorf(Chance() * 64.0f * 20.0f) / 64.0f : floorf(Chance() * 64.0f * 300.0f) / 64.0f;   // (every third: nearly full under)
			bool const shut = t % 5 == 4, wronglyNamed = t % 7 == 6;
			ListingSample const pictures = [onTop, under, most, across, wronglyNamed](int sampler, float u, float v, float out[4])
			{
				int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);

				out[0] = out[1] = out[2] = out[3] = 0.0f;

				if (sampler == 0) { out[0] = row < 4 ? onTop : (row > 4 ? under : 0.0f); }   // the water after the fall

				if (sampler == 1)   // the doors' cells: door 3; a face names the cell five rows down, that cell names the face (or, named wrongly, the face beside it)
				{
					out[0] = row == 4 ? 0.0f : 3.0f;
					out[1] = row == 4 ? -1.0f : (row < 4 ? (float)(row + 5) * across + (float)x : (float)(row - 5) * across + (float)(wronglyNamed ? (x + 1) % 4 : x));
					out[2] = row == 4 ? 0.0f : (row < 4 ? 1.0f : 2.0f);
				}

				if (sampler == 2) { out[0] = row == 4 ? 0.0f : 1.0f; out[2] = row == 4 ? -1.0f : most; }
			};

			for (int hard = 0; hard < 2; hard++)
			{
				std::map<std::string, ListingNumbers> settings, face, below;
				std::string why;

				for (int c = 1; c < 33; c++)
				{
					settings["c" + std::to_string(c)] = ListingNumbers{ 1.0f, 0.0f, 0.0f, 0.0f };   // every door shut
				}

				settings["c3"] = ListingNumbers{ shut ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };           // door 3
				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["vPos"] = ListingNumbers{ 2.5f, 1.5f, 0.0f, 0.0f };

				bool ran = ShaderListing_Run(code, settings, pictures, &face, &why, hard == 1, hard == 1);

				settings["vPos"] = ListingNumbers{ 2.5f, 6.5f, 0.0f, 0.0f };
				ran = ran && ShaderListing_Run(code, settings, pictures, &below, &why, hard == 1, hard == 1);

				float const gave = ran ? onTop - face["oC0"][0] : -1.0f, took = ran ? below["oC0"][0] - under : -2.0f;
				float const should = (shut || wronglyNamed) ? 0.0f : (onTop < most - under ? onTop : most - under);

				tries++;
				lost += (gave == took && gave == should) ? 0 : 1;
				moved += (!shut && !wronglyNamed && gave > 0.0f) ? 1 : 0;
				shutMoved += (shut && (gave != 0.0f || took != 0.0f)) ? 1 : 0;
				wronglyNamedMoved += (wronglyNamed && (gave != 0.0f || took != 0.0f)) ? 1 : 0;
			}
		}

		Check(have && tries == 420 && lost == 0 && moved > 200 && shutMoved == 0, Num((double)tries, 0) + " doors, open and shut, the cell under roomy or nearly full, both readings: what the face gave is not what the cell under took, or not all there was room for, in "
			+ Num((double)lost, 0) + " (" + Num((double)moved, 0) + " moved water; a shut door moved some in " + Num((double)shutMoved, 0) + ")");
		Check(have && wronglyNamedMoved == 0, "and a door whose two cells do not name each other moves nothing (every seventh): moved in " + Num((double)wronglyNamedMoved, 0));
	}

	printf("a ghost's copy is what its source's own pixel writes, in the one draw (snowCardRead.psh)\n");
	{
		// A ghost (a cell with no ground on its sheet that the game names a source for) is written its source's water and second number. Both are written by
		// one draw, and the ghost's pixel works the two numbers out again for the source: they must be the very numbers the source's own pixel writes. Two
		// sheets of a 4 by 4 map, any water and grounds, the second ring; the ghost at (1, 6), its source (1, 1)
		ShaderListing code;
		bool const have = CompiledListing("#include \"snowCardRead.psh\"\n", "ps_main", "ps_3_0", &code);
		int tries = 0, apart = 0, noGhost = 0, running = 0;

		for (int t = 0; have && t < 300; t++)
		{
			// (every number of every picture from the texel and the try: the same texel always reads the same)
			auto Of = [t](int sampler, int x, int row, int k) { unsigned h = (unsigned)(t * 7919 + sampler * 104729 + x * 1299709 + row * 15485863 + k * 32452843) * 2654435761u; return (float)((h >> 8) & 0xFFFFu) / 65536.0f; };
			ListingSample const pictures = [&Of](int sampler, float u, float v, float out[4])
			{
				int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
				bool const empty = row == 4;

				out[0] = out[1] = out[2] = out[3] = 0.0f;

				if (sampler == 0 || sampler == 2)   // the first ring's picture; the water as it stands
				{
					out[0] = empty ? (sampler == 0 ? -1.0f : 0.0f) : floorf(Of(sampler, x, row, 0) * 400.0f) / 8.0f;
				}
				else if (sampler == 1)   // the cells: a ground at (1, 1), none at (1, 6); elsewhere either
				{
					out[0] = empty ? 0.0f : ((x == 1 && row == 1) ? 1.0f : ((x == 1 && row == 6) ? 0.0f : (Of(1, x, row, 0) < 0.7f ? 1.0f : 0.0f)));
					out[1] = 1.0f;
					out[2] = empty ? -1.0f : 2000.0f;
					out[3] = empty ? 1.0e9f : 1000.0f + floorf(Of(1, x, row, 3) * 40.0f) * 5.0f;   // grounds within 200 mm: some neighbours' water stands under this one's ground
				}
				else if (sampler == 3)   // the table: (1, 1) is paired with (2, 1) beside it, with the second sheet's (2, 6), and with two more of its own sheet
				{
					out[0] = (float)(1 * kAvPxTallNameAcross + 2);
					out[1] = (x == 1 && row == 1) ? (float)(6 * kAvPxTallNameAcross + 2) : (float)(row * kAvPxTallNameAcross + (x > 0 ? x - 1 : 1));
					out[2] = (float)(2 * kAvPxTallNameAcross + 1);
					out[3] = (float)(0 * kAvPxTallNameAcross + 1);
				}
				else if (sampler == 4)   // the ghosts' sources: (1, 6) is the copy of (1, 1)
				{
					out[0] = (x == 1 && row == 6) ? (float)(1 * kAvPxTallNameAcross + 1) : -1.0f;
				}
			};

			for (int hard = 0; hard < 2; hard++)
			{
				std::map<std::string, ListingNumbers> settings, first, ghost;
				std::string why;

				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["c2"] = ListingNumbers{ 1.0f, 1.0f, 1.0f, 0.0f };   // the second ring, with the second number, and the ghosts
				settings["vPos"] = ListingNumbers{ 1.5f, 1.5f, 0.0f, 0.0f };

				bool ran = ShaderListing_Run(code, settings, pictures, &first, &why, hard == 1, hard == 1);

				settings["vPos"] = ListingNumbers{ 1.5f, 6.5f, 0.0f, 0.0f };
				ran = ran && ShaderListing_Run(code, settings, pictures, &ghost, &why, hard == 1, hard == 1);

				tries++;
				noGhost += (ran && ghost["oC0"][2] == 0.5f && first["oC0"][2] == 0.0f) ? 0 : 1;
				apart += (ran && ghost["oC0"][0] == first["oC0"][0] && ghost["oC0"][1] == first["oC0"][1]) ? 0 : 1;
				running += (ran && first["oC0"][1] < 1.0f) ? 1 : 0;
			}
		}

		Check(have && tries == 600 && noGhost == 0 && apart == 0 && running > 60, Num((double)tries, 0) + " tries of any water and grounds, both readings: the ghost is marked (0.5) and its source is not in all but "
			+ Num((double)noGhost, 0) + "; its water and its second number are not its source's own pixel's, to the bit, in " + Num((double)apart, 0) + " (in " + Num((double)running, 0) + " the cell's water runs off: a second number under 1)");
	}

	printf("a ghost is made only by a source that is one, in the read and in the flow\n");
	{
		// The game names each ghost's source (water_under_cover.h AvPxUnderCover_GhostSources); the card writes the copy only when the name IS a cell of the
		// picture in the ghost's own column, the cell itself has no ground and the source has one. The list is the game's own, and still not trusted. Two sheets of a 4 by 4 map (rows 0
		// to 3, the empty row 4, rows 5 to 8); every cell a ground but (1, 6), (3, 3) and the empty row. The read marks a ghost 0.5 in its third number; the
		// flow gives a ghost its source's net flow (the first sheet's cells sent a net of 7 along x and 4 along z) and a cell with no ground nothing
		ShaderListing readCode, flowCode;
		bool const have = CompiledListing("#include \"snowCardRead.psh\"\n", "ps_main", "ps_3_0", &readCode) && CompiledListing("#include \"snowCardFlow.psh\"\n", "ps_main", "ps_3_0", &flowCode);
		float const across = (float)kAvPxTallNameAcross, none = std::numeric_limits<float>::quiet_NaN();
		// (the source named for the cell (1, 6), and whether it makes the ghost)
		struct AName { float name; bool ghost; char const *what; };
		AName const names[] = { { 1.0f * across + 1.0f, true, "the cell over it on the first sheet" }, { 2.0f * across + 1.0f, true, "another cell of its own column (the row is the game's to hold)" }, { 0.0f * across + 0.0f, false, "a cell of another column" },
			{ 2.0f * across + 3.0f, false, "another cell of another column" },
			{ -1.0f, false, "none" }, { 3.0f * across + 3.0f, false, "a cell with no ground" }, { 6.0f * across + 1.0f, false, "the cell itself" }, { 4.0f * across + 2.0f, false, "a cell of the empty row" },
			{ 9.0f * across + 1.0f, false, "a row past the picture" }, { 1.0f * across + 600.0f, false, "a column past the map" }, { 1.0f * across + 1.5f, false, "a texel and a half" },
			{ -(1.0f * across + 1.0f + 2.0f), false, "a fall's mark on a name" }, { 1.0e9f, false, "a thousand million" }, { none, false, "no number" }, { std::numeric_limits<float>::infinity(), false, "an endless one" } };
		int runs = 0, wrong = 0, withAGround = 0;
		std::string first;

		for (AName const &n : names)
		{
			for (int pass = 0; have && pass < 2; pass++)   // the read, then the flow
			{
				int const sourcesAt = pass == 0 ? 4 : 2;   // the stage of the ghosts' sources in each
				float const name = n.name;
				ListingSample const pictures = [=](int sampler, float u, float v, float out[4])
				{
					int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);

					out[0] = out[1] = out[2] = out[3] = 7.0f;   // (water)

					if (sampler == 0 && row < 4)   // (the flow's first picture: what the first sheet's cells sent; the read's: their water)
					{
						out[0] = 9.0f; out[1] = 2.0f; out[2] = 5.0f; out[3] = 1.0f;
					}

					if (sampler == 1)   // the cells
					{
						out[0] = (row == 4 || (x == 1 && row == 6) || (x == 3 && row == 3)) ? 0.0f : 1.0f;
						out[2] = row == 4 ? -1.0f : 2000.0f;
						out[3] = row == 4 ? 1.0e9f : 1000.0f;
					}
					else if (sampler == sourcesAt)   // the sources: the one name, at (1, 6) and at (2, 6) (which has a ground of its own)
					{
						out[0] = ((x == 1 || x == 2) && row == 6) ? name : -1.0f;
					}
					else if (pass == 0 && sampler == 3)   // the read's table of neighbours: no cell is paired
					{
						out[0] = out[1] = out[2] = out[3] = -1.0f;
					}
				};

				for (int hard = 0; hard < 2; hard++)
				{
					for (int own = 0; own < 2; own++)   // the cell with no ground, then the cell beside it that has one: never a ghost
					{
						std::map<std::string, ListingNumbers> settings, registers;
						std::string why;

						settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
						settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
						settings["c1"] = ListingNumbers{ 1.0f, 0.0f, 0.0f, 0.0f };   // the flow: the ghosts asked
						settings["c2"] = ListingNumbers{ 1.0f, 1.0f, 1.0f, 0.0f };   // the read: the second ring, the second number, the ghosts
						settings["vPos"] = ListingNumbers{ own ? 2.5f : 1.5f, 6.5f, 0.0f, 0.0f };

						bool const ran = ShaderListing_Run(pass == 0 ? readCode : flowCode, settings, pictures, &registers, &why, hard == 1, hard == 1);
						bool const isGhost = ran && (pass == 0 ? registers["oC0"][2] == 0.5f : (registers["oC0"][0] == 7.0f && registers["oC0"][1] == 4.0f));
						bool const should = n.ghost && own == 0;

						runs++;
						withAGround += own;

						if (!ran || isGhost != should)
						{
							wrong++;
							first = first.empty() ? std::string(" (the first: ") + n.what + (own ? ", the cell with a ground of its own" : "") + (pass == 0 ? ", the read" : ", the flow") + ")" : first;
						}
					}
				}
			}
		}

		Check(have && runs == 15 * 2 * 2 * 2 && wrong == 0 && withAGround == runs / 2, Num((double)runs, 0) + " runs (15 sources named, the read and the flow, both readings, a cell with no ground and one with its own): a ghost made by what is no source, or for a cell with a ground, or not made by a source that is one, in "
			+ Num((double)wrong, 0) + first);
	}

	printf("a fall of its own (a slot that names a cell which does not name back): what the high cell loses, the low cell gets\n");
	{
		// An atrium's floor has ONE partner a side; every other floor that falls onto it does so by A FALL OF ITS OWN (snowCard.fxh A SLOT OF THE TABLE): the
		// high cell's slot names it with the mark -(name + 2), and the low cell is sent its LANDINGS. The fall pass's own code, two sheets of a 4 by 4 map:
		// the foot (1, 6) with one partner toward +x and three landings (from three cells, each sending on another side). All water in sixty-fourths of a
		// millimetre, so every sum is exact: the foot's new water must be its own, plus what its partner sent back, plus each landing's very number, less what
		// it sent; and a high cell gets nothing back from the foot
		ShaderListing code;
		bool const have = CompiledListing("#include \"snowCardFall.psh\"\n", "ps_main", "ps_3_0", &code);
		float const across = (float)kAvPxTallNameAcross;
		int tries = 0, wrongFoot = 0, wrongTop = 0, tookAStranger = 0;

		for (int t = 0; have && t < 200; t++)
		{
			auto Of = [t](int sampler, int x, int row, int k) { unsigned h = (unsigned)(t * 7919 + sampler * 104729 + x * 1299709 + row * 15485863 + k * 32452843) * 2654435761u; return (float)((h >> 8) & 0x3FFu) / 64.0f; };
			// the three high cells, the side each sends on, and the foot's partner
			static int const topX[3] = { 0, 1, 2 }, topRow[3] = { 1, 2, 1 }, topSide[3] = { 0, 2, 1 };
			bool const stranger = t % 4 == 3;   // every fourth try: the third high cell's slot names ANOTHER cell: its water is not the foot's to take
			float const footFalls = -(6.0f * across + 1.0f + 2.0f);
			ListingSample const pictures = [&Of, footFalls, stranger, across](int sampler, float u, float v, float out[4])
			{
				int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
				bool const foot = x == 1 && row == 6;

				out[0] = out[1] = out[2] = out[3] = 0.0f;

				if (sampler == 0)        // the water
				{
					out[0] = 16.0f + Of(0, x, row, 0);
				}
				else if (sampler == 1)   // the cells: a ground everywhere but the empty row, no rain, room for all of it
				{
					out[0] = row == 4 ? 0.0f : 1.0f;
					out[2] = 2000.0f;
					out[3] = 1000.0f;
				}
				else if (sampler == 2)   // what each cell sent on its four sides
				{
					for (int k = 0; k < 4; k++) { out[k] = Of(2, x, row, k) / 16.0f; }
				}
				else if (sampler == 3)   // the table: the foot's partner toward +x and back; each high cell's fall of its own on its side
				{
					out[0] = out[1] = out[2] = out[3] = -1.0f;

					if (foot) { out[0] = 6.0f * across + 2.0f; }
					if (x == 2 && row == 6) { out[1] = 6.0f * across + 1.0f; }

					for (int l = 0; l < 3; l++)
					{
						if (x == topX[l] && row == topRow[l])
						{
							out[topSide[l]] = (l == 2 && stranger) ? -(7.0f * across + 3.0f + 2.0f) : footFalls;
						}
					}
				}
				else if (sampler == 4)   // the landings: the foot's three, and their sides packed
				{
					out[0] = foot ? (float)topRow[0] * across + (float)topX[0] : -1.0f;
					out[1] = foot ? (float)topRow[1] * across + (float)topX[1] : -1.0f;
					out[2] = foot ? (float)topRow[2] * across + (float)topX[2] : -1.0f;
					out[3] = foot ? (float)(topSide[0] + 4 * topSide[1] + 16 * topSide[2]) : 0.0f;
				}
			};

			for (int hard = 0; hard < 2; hard++)
			{
				std::map<std::string, ListingNumbers> settings, foot, top;
				std::string why;

				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["c1"] = ListingNumbers{ 0.0f, 0.2f, 1000.0f, 2.0f };   // water by the flux
				settings["c2"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };
				settings["vPos"] = ListingNumbers{ 1.5f, 6.5f, 0.0f, 0.0f };

				bool ran = ShaderListing_Run(code, settings, pictures, &foot, &why, hard == 1, hard == 1);

				settings["vPos"] = ListingNumbers{ 0.5f, 1.5f, 0.0f, 0.0f };   // the first high cell
				ran = ran && ShaderListing_Run(code, settings, pictures, &top, &why, hard == 1, hard == 1);

				float sentByFoot = 0.0f, sentByTop = 0.0f;

				for (int k = 0; k < 4; k++)
				{
					sentByFoot += Of(2, 1, 6, k) / 16.0f;
					sentByTop += Of(2, 0, 1, k) / 16.0f;
				}

				float const landed = Of(2, topX[0], topRow[0], topSide[0]) / 16.0f + Of(2, topX[1], topRow[1], topSide[1]) / 16.0f + (stranger ? 0.0f : Of(2, topX[2], topRow[2], topSide[2]) / 16.0f);
				float const shouldFoot = 16.0f + Of(0, 1, 6, 0) + Of(2, 2, 6, 1) / 16.0f + landed - sentByFoot;   // (its partner at +x sends it its -x)
				float const shouldTop = 16.0f + Of(0, 0, 1, 0) - sentByTop;

				tries++;
				wrongFoot += (ran && foot["oC0"][0] == shouldFoot) ? 0 : 1;
				wrongTop += (ran && top["oC0"][0] == shouldTop) ? 0 : 1;
				tookAStranger += (ran && stranger && foot["oC0"][0] != shouldFoot) ? 1 : 0;
			}
		}

		Check(have && tries == 400 && wrongFoot == 0, Num((double)tries, 0) + " tries, both readings: the foot's water is its own, its partner's send, each landing's own number and less what it sent, to the bit, in all but " + Num((double)wrongFoot, 0));
		Check(have && wrongTop == 0, "a high cell gets nothing back down its fall (its water is its own less what it sent): wrong in " + Num((double)wrongTop, 0));
		Check(have && tookAStranger == 0, "and a landing whose high cell's slot names another cell is not added (every fourth try): taken in " + Num((double)tookAStranger, 0));

		// A LANDING WRITTEN TWICE, AND THREE TIMES, IS ONE FALL: a foot holding 100 mm, one high cell beside it that sent 5 by a fall of its own
		{
			float const footFalls = -(6.0f * across + 1.0f + 2.0f), topName = 1.0f * across + 0.0f;
			float after[3] = { 0.0f, 0.0f, 0.0f };
			bool ran = have;

			for (int times = 1; times <= 3; times++)
			{
				ListingSample const pictures = [footFalls, topName, times](int sampler, float u, float v, float out[4])
				{
					int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
					bool const foot = x == 1 && row == 6, high = x == 0 && row == 1;

					out[0] = out[1] = out[2] = out[3] = 0.0f;

					if (sampler == 0) { out[0] = 100.0f; }
					if (sampler == 1) { out[0] = row == 4 ? 0.0f : 1.0f; out[2] = 2000.0f; out[3] = 1000.0f; }
					if (sampler == 2) { out[0] = high ? 5.0f : 0.0f; }
					if (sampler == 3) { out[0] = high ? footFalls : -1.0f; out[1] = out[2] = out[3] = -1.0f; }
					if (sampler == 4)   // the one landing, written once, twice or three times (its side 0 each time)
					{
						out[0] = foot ? topName : -1.0f;
						out[1] = (foot && times >= 2) ? topName : -1.0f;
						out[2] = (foot && times >= 3) ? topName : -1.0f;
						out[3] = 0.0f;
					}
				};
				std::map<std::string, ListingNumbers> settings, registers;
				std::string why;

				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["c1"] = ListingNumbers{ 0.0f, 0.2f, 1000.0f, 2.0f };
				settings["c2"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };
				settings["vPos"] = ListingNumbers{ 1.5f, 6.5f, 0.0f, 0.0f };
				ran = ran && ShaderListing_Run(code, settings, pictures, &registers, &why, true, true);
				after[times - 1] = ran ? registers["oC0"][0] : -1.0f;
			}

			Check(ran && after[0] == 105.0f && after[1] == 105.0f && after[2] == 105.0f, "a landing written once, twice and three times is one fall: the foot's 100 mm and the 5 that fell are " + Num((double)after[0], 0) + ", "
				+ Num((double)after[1], 0) + " and " + Num((double)after[2], 0));
		}
	}

	printf("a fall of its own is never sent up, and the passes that read the table know it\n");
	{
		// THE FLUX: a cell at (1, 1) whose side toward +x is a fall of its own onto (2, 6), three metres under it. While the low cell's surface lies under the
		// high cell's it sends; from the moment that surface stands over its own it sends NOTHING on that side, whatever it sent the step before (a partner
		// with the same numbers still sends by what it sent before: that is the difference the mark makes). With the step's weighting on and off
		ShaderListing flux, pairs, read;
		bool const have = CompiledListing("#include \"snowCardFlux.psh\"\n", "ps_main", "ps_3_0", &flux) && CompiledListing("#include \"snowCardPairs.psh\"\n", "ps_main", "ps_3_0", &pairs)
			&& CompiledListing("#include \"snowCardRead.psh\"\n", "ps_main", "ps_3_0", &read);
		float const across = (float)kAvPxTallNameAcross, lowName = 6.0f * across + 2.0f;
		int runs = 0, wrong = 0;
		std::string first;

		for (int weighted = 0; have && weighted < 2; weighted++)   // the step's weighting: none, or the table's
		{
			for (int drowned = 0; drowned < 2; drowned++)
			{
				for (int oneWay = 0; oneWay < 2; oneWay++)
				{
					for (int hard = 0; hard < 2; hard++)
					{
						float const lowDepth = drowned ? 3300.0f : 50.0f;   // the low cell's ground is 3 m under the high cell's: 3.3 m of water stands 200 mm over the high cell's surface
						float const slot = oneWay ? -(lowName + 2.0f) : lowName;
						ListingSample const pictures = [lowDepth, slot](int sampler, float u, float v, float out[4])
						{
							int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
							bool const low = x == 2 && row == 6, high = x == 1 && row == 1;

							out[0] = out[1] = out[2] = out[3] = 0.0f;

							if (sampler == 0) { out[0] = low ? lowDepth : (high ? 100.0f : 0.0f); }                                   // the water
							if (sampler == 1) { out[0] = (low || high) ? 1.0f : 0.0f; out[2] = 10000.0f; out[3] = low ? 4000.0f : 1000.0f; }   // the cells
							if (sampler == 2) { out[0] = out[1] = out[2] = out[3] = 1.0f; }                                           // the ways' widths: each has its whole side
							if (sampler == 3) { out[0] = out[1] = out[2] = out[3] = -1.0f; if (high) { out[0] = slot; } }             // the table
							if (sampler == 4) { out[0] = high ? 40.0f : 0.0f; }                                                       // the pairs' flows of the last step
							if (sampler == 5) { out[0] = high ? -100.0f : 0.0f; }                                                     // their kinds: a fall with 100 mm standing at it
						};
						std::map<std::string, ListingNumbers> settings, registers;
						std::string why;

						settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
						settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
						settings["c1"] = ListingNumbers{ 1000.0f, 1.0f / 60.0f, 0.025f, 3000.0f };
						settings["c2"] = ListingNumbers{ 0.0f, weighted ? 0.1f : 0.0f, 0.5f, 1000.0f };
						settings["vPos"] = ListingNumbers{ 1.5f, 1.5f, 0.0f, 0.0f };

						bool const ran = ShaderListing_Run(flux, settings, pictures, &registers, &why, hard == 1, hard == 1);
						float const sends = ran ? registers["oC0"][0] : -1.0f;
						// undrowned: it sends, a fall of its own or a partner; drowned: a fall of its own sends nothing (a partner is not asked here: it may)
						bool const right = ran && (drowned ? (oneWay ? sends == 0.0f : sends >= 0.0f) : sends > 0.0f);

						runs++;

						if (!right)
						{
							wrong++;
							first = first.empty() ? std::string(" (the first: ") + (weighted ? "with the weighting" : "with no weighting") + (drowned ? ", the low cell's water over the high cell's" : ", the low cell's water under it")
								+ (oneWay ? ", a fall of its own" : ", a partner") + ": sent " + Num((double)sends, 3) + ")" : first;
						}
					}
				}
			}
		}

		Check(have && runs == 16 && wrong == 0, "the flux, with and without its weighting, both readings: a fall of its own sends while the low cell's surface lies under the high cell's and nothing once it stands over it: wrong in " + Num((double)wrong, 0) + first);

		// THE PAIRS' PASS: a fall of its own's flow of the last step is what the cell sent, with NOTHING coming back (what the low cell sent on its own back
		// side went to its partner); a partner's is what was sent less what came back
		{
			float told[2] = { 0.0f, 0.0f };
			bool ran = have;

			for (int oneWay = 0; oneWay < 2; oneWay++)
			{
				float const slot = oneWay ? -(lowName + 2.0f) : lowName;
				ListingSample const pictures = [slot](int sampler, float u, float v, float out[4])
				{
					int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
					bool const low = x == 2 && row == 6, high = x == 1 && row == 1;

					out[0] = out[1] = out[2] = out[3] = 0.0f;

					if (sampler == 0) { out[0] = high ? 7.0f : 0.0f; out[1] = low ? 3.0f : 0.0f; }   // sent: the high cell 7 toward +x; the low cell 3 toward -x
					if (sampler == 1) { out[0] = (low || high) ? 1.0f : 0.0f; out[3] = low ? 4000.0f : 1000.0f; }
					if (sampler == 2) { out[0] = (low || high) ? 100.0f : 0.0f; }
					if (sampler == 3) { out[0] = out[1] = out[2] = out[3] = -1.0f; if (high) { out[0] = slot; } }
				};
				std::map<std::string, ListingNumbers> settings, registers;
				std::string why;

				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["c1"] = ListingNumbers{ 0.0f, 1000.0f, 0.0f, 0.0f };   // the flows
				settings["vPos"] = ListingNumbers{ 1.5f, 1.5f, 0.0f, 0.0f };
				ran = ran && ShaderListing_Run(pairs, settings, pictures, &registers, &why);
				told[oneWay] = ran ? registers["oC0"][0] : -1.0f;
			}

			Check(ran && told[0] == 4.0f && told[1] == 7.0f, "the pairs' pass: with a partner the flow is 7 sent less 3 back (" + Num((double)told[0], 1) + "); down a fall of its own it is the 7 sent, nothing back (" + Num((double)told[1], 1) + ")");
		}

		// WHETHER A POOL MAY STAND (the read's second number): a cell whose one way out is a fall of its own runs off like any other
		{
			float stands[2] = { -1.0f, -1.0f };
			bool ran = have;

			for (int oneWay = 0; oneWay < 2; oneWay++)
			{
				float const slot = oneWay ? -(lowName + 2.0f) : -1.0f;
				ListingSample const pictures = [slot](int sampler, float u, float v, float out[4])
				{
					int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
					bool const low = x == 2 && row == 6, high = x == 1 && row == 1;

					out[0] = out[1] = out[2] = out[3] = 0.0f;

					if (sampler == 0 || sampler == 2) { out[0] = (low || high) ? 30.0f : 0.0f; }   // the first ring's picture; the water
					if (sampler == 1) { out[0] = (low || high) ? 1.0f : 0.0f; out[3] = low ? 4000.0f : 1000.0f; }
					if (sampler == 3) { out[0] = out[1] = out[2] = out[3] = -1.0f; if (high) { out[0] = slot; } }
				};
				std::map<std::string, ListingNumbers> settings, registers;
				std::string why;

				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["c2"] = ListingNumbers{ 1.0f, 1.0f, 0.0f, 0.0f };   // the second ring, with the second number
				settings["vPos"] = ListingNumbers{ 1.5f, 1.5f, 0.0f, 0.0f };
				ran = ran && ShaderListing_Run(read, settings, pictures, &registers, &why);
				stands[oneWay] = ran ? registers["oC0"][1] : -1.0f;
			}

			Check(ran && stands[0] == 1.0f && stands[1] == 0.0f, "the read's \"may a pool stand\": with no way out, yes (" + Num((double)stands[0], 1) + "); with a fall of its own onto a floor 3 m under it, no: its water runs off (" + Num((double)stands[1], 1) + ")");
		}
	}

	printf("a look that two cells name each other holds against a number that is none\n");
	{
		// "THE SAME NUMBER" IS TOLD BY ITS RANGE (snowSound.fxh Same): written abs(a - b) < e it comes out TRUE against a number that is none in the compiled
		// code, and a door's face whose "other cell" was no number kept its water while the cell under it took that water too. Each number of a door's two
		// cells is made no number, and endless, in turn: a face holding 30 mm over a cell holding 10, the door open: NOTHING may move. And a fall of its own
		// whose high cell's slot is no number adds nothing at its foot
		ShaderListing doors, fall;
		bool const have = CompiledListing("#include \"snowCardDoors.psh\"\n", "ps_main", "ps_3_0", &doors) && CompiledListing("#include \"snowCardFall.psh\"\n", "ps_main", "ps_3_0", &fall);
		float const across = (float)kAvPxTallNameAcross;
		float const bad[2] = { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() };
		int runs = 0, moved = 0;
		std::string first;
		float goodFace = -1.0f, goodUnder = -1.0f;

		for (int field = -1; have && field < 6; field++)   // -1: every number right (the control); 0 to 2 the face's door, name and kind; 3 to 5 the cell under's
		{
			for (int b = 0; b < (field < 0 ? 1 : 2); b++)
			{
				for (int hard = 0; hard < 2; hard++)
				{
					float const wrong = bad[b];
					ListingSample const pictures = [field, wrong, across](int sampler, float u, float v, float out[4])
					{
						int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
						bool const face = x == 2 && row == 1, under = x == 2 && row == 6;

						out[0] = out[1] = out[2] = out[3] = 0.0f;

						if (sampler == 0) { out[0] = face ? 30.0f : (under ? 10.0f : 0.0f); }

						if (sampler == 1)
						{
							out[1] = -1.0f;

							if (face) { out[0] = 3.0f; out[1] = 6.0f * across + 2.0f; out[2] = 1.0f; }
							if (under) { out[0] = 3.0f; out[1] = 1.0f * across + 2.0f; out[2] = 2.0f; }
							if (face && field >= 0 && field < 3) { out[field] = wrong; }
							if (under && field >= 3) { out[field - 3] = wrong; }
						}

						if (sampler == 2) { out[0] = row == 4 ? 0.0f : 1.0f; out[2] = row == 4 ? -1.0f : 2000.0f; }
					};
					std::map<std::string, ListingNumbers> settings, onFace, onUnder;
					std::string why;

					for (int c = 1; c < 33; c++)
					{
						settings["c" + std::to_string(c)] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };   // every door open
					}

					settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
					settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
					settings["vPos"] = ListingNumbers{ 2.5f, 1.5f, 0.0f, 0.0f };

					bool ran = ShaderListing_Run(doors, settings, pictures, &onFace, &why, hard == 1, hard == 1);

					settings["vPos"] = ListingNumbers{ 2.5f, 6.5f, 0.0f, 0.0f };
					ran = ran && ShaderListing_Run(doors, settings, pictures, &onUnder, &why, hard == 1, hard == 1);

					if (field < 0)
					{
						goodFace = ran ? onFace["oC0"][0] : -1.0f;
						goodUnder = ran ? onUnder["oC0"][0] : -1.0f;
						continue;
					}

					runs++;

					if (!ran || onFace["oC0"][0] != 30.0f || onUnder["oC0"][0] != 10.0f)
					{
						moved++;
						first = first.empty() ? std::string(" (the first: ") + (field < 3 ? "the face's " : "the cell under's ") + (field % 3 == 0 ? "door" : (field % 3 == 1 ? "name of the other" : "kind"))
							+ (b == 0 ? " no number" : " endless") + ": " + Num(ran ? (double)onFace["oC0"][0] : -1.0, 0) + " + " + Num(ran ? (double)onUnder["oC0"][0] : -1.0, 0) + ")" : first;
					}
				}
			}
		}

		Check(have && goodFace == 0.0f && goodUnder == 40.0f, "the control: with every number right the door's 30 mm fall onto the 10 under it (" + Num((double)goodFace, 0) + " + " + Num((double)goodUnder, 0) + ")");
		Check(have && runs == 24 && moved == 0, Num((double)runs, 0) + " runs (each of the six numbers of a door's two cells no number, and endless; both readings): the 30 and the 10 are not what they were in " + Num((double)moved, 0) + first);

		// the landing: a foot holding 100, a high cell that sent 5; the high cell's slot right, no number, endless
		float foot[3] = { -1.0f, -1.0f, -1.0f };
		bool ran = have;

		for (int kind = 0; kind < 3; kind++)
		{
			float const slot = kind == 0 ? -(6.0f * across + 1.0f + 2.0f) : bad[kind - 1];
			ListingSample const pictures = [slot, across](int sampler, float u, float v, float out[4])
			{
				int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
				bool const isFoot = x == 1 && row == 6, high = x == 0 && row == 1;

				out[0] = out[1] = out[2] = out[3] = 0.0f;

				if (sampler == 0) { out[0] = 100.0f; }
				if (sampler == 1) { out[0] = row == 4 ? 0.0f : 1.0f; out[2] = 2000.0f; out[3] = 1000.0f; }
				if (sampler == 2) { out[0] = high ? 5.0f : 0.0f; }
				if (sampler == 3) { out[0] = high ? slot : -1.0f; out[1] = out[2] = out[3] = -1.0f; }
				if (sampler == 4) { out[0] = isFoot ? 1.0f * across + 0.0f : -1.0f; out[1] = out[2] = -1.0f; }
			};
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;

			settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
			settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
			settings["c1"] = ListingNumbers{ 0.0f, 0.2f, 1000.0f, 2.0f };
			settings["c2"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };
			settings["vPos"] = ListingNumbers{ 1.5f, 6.5f, 0.0f, 0.0f };
			ran = ran && ShaderListing_Run(fall, settings, pictures, &registers, &why, true, true);
			foot[kind] = ran ? registers["oC0"][0] : -1.0f;
		}

		Check(ran && foot[0] == 105.0f && foot[1] == 100.0f && foot[2] == 100.0f, "a fall of its own: the high cell's slot right, the foot's 100 and the 5 are " + Num((double)foot[0], 0) + "; the slot no number: " + Num((double)foot[1], 0)
			+ "; endless: " + Num((double)foot[2], 0));

		// AND THE RULE, HELD IN THE TEXT: no shader of the card tells "the same" by abs( ) < a number (what stands before a line's comment is read)
		int files = 0, found = 0;
		std::string where;

		for (std::filesystem::directory_entry const &entry : std::filesystem::directory_iterator(ShaderFolder))
		{
			std::string const name = entry.path().filename().string();

			if (!entry.is_regular_file() || name.rfind("snowCard", 0) != 0 || entry.file_size() > kMostIncludeBytes)
			{
				continue;
			}

			std::ifstream file(entry.path().string().c_str(), std::ios::binary);
			std::string line;
			int number = 0;

			files++;

			while (std::getline(file, line))
			{
				number++;
				line = line.substr(0, line.find("//"));

				for (size_t at = line.find("abs("); at != std::string::npos; at = line.find("abs(", at + 1))
				{
					// the bracket's own end, then " < " and a figure
					size_t close = at + 4;
					int depth = 1;

					while (close < line.size() && depth > 0)
					{
						depth += line[close] == '(' ? 1 : (line[close] == ')' ? -1 : 0);
						close++;
					}

					if (depth == 0 && line.compare(close, 3, " < ") == 0 && close + 3 < line.size() && line[close + 3] >= '0' && line[close + 3] <= '9')
					{
						found++;
						where += (where.empty() ? " (" : ", ") + name + " line " + std::to_string(number);
					}
				}
			}
		}

		Check(files >= 12 && found == 0, Num((double)files, 0) + " shader files of the card read: " + Num((double)found, 0) + " looks written abs( ) < a number" + (where.empty() ? "" : where + ")"));
	}

	printf("no pass of the card writes a number that is none, whatever one of its pictures holds\n");
	{
		// THE CARD'S PICTURES ARE STEPPED FROM THEMSELVES and never read back: a number that is none (or endless), once written, stays for ever and spreads to
		// its neighbours, and nothing would see it. So every pass must write real numbers whatever it reads. Each pass is compiled whole by the game's compiler
		// and its code run with one picture at a time holding a bad number in all four places (none, endless either way, and the largest number there is),
		// under the HARDER reading of the card (a none spreads through the greater and the lesser of two numbers, 1 over nothing is endless): what it writes
		// must be real numbers. A guard written as a test of a number against itself does not pass this: both compilers take such a test out
		char const *const passes[] = { "snowCardFall.psh", "snowCardFlux.psh", "snowCardLips.psh", "snowCardRead.psh", "snowCardSeed.psh", "snowCardShed.psh", "snowCardDoors.psh", "snowCardTaps.psh",
			"snowCardTrail.psh", "snowCardWaves.psh", "snowCardFlow.psh", "snowCardPairs.psh" };
		float const bad[4] = { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), FLT_MAX };
		char const *const badName[4] = { "none", "endless", "endless under nothing", "the largest number" };

		for (char const *const pass : passes)
		{
			ShaderListing code;
			std::string const text = std::string("#include \"") + pass + "\"\n";
			bool const have = CompiledListing(text.c_str(), "ps_main", "ps_3_0", &code);
			int wrote = 0, runs = 0;
			std::string first;

			if (have)
			{
				// which pictures the pass reads at all
				bool reads[16] = {};

				for (ListingOp const &op : code.ops)
				{
					if (op.sampler >= 0 && op.sampler < 16)
					{
						reads[op.sampler] = true;
					}
				}

				for (int hostile = 0; hostile < 16; hostile++)
				{
					for (int b = 0; reads[hostile] && b < 4; b++)
					{
						// every setting a plausible number (the map 4 cells by 4, the place its second cell each way), every other picture 10 in each place
						std::map<std::string, ListingNumbers> settings, registers;
						std::string why;

						for (int c = 0; c < 16; c++)
						{
							settings["c" + std::to_string(c)] = ListingNumbers{ 1.0f, 1.0f, 1.0f, 1.0f };
						}

						// (the flux pass with every setting 1 would be at its start, which writes nothing whatever it reads: it is given a step's own settings,
						// so its sums run on the bad number)
						if (std::string(pass) == "snowCardFlux.psh")
						{
							settings["c1"] = ListingNumbers{ 1000.0f, 1.0f / 60.0f, 0.025f, 3000.0f };
							settings["c2"] = ListingNumbers{ 0.0f, 0.1f, 0.5f, 1000.0f };
						}

						// (the card's pictures hold two sheets of that map, 9 rows: snowCard.fxh Tall; the place is on the first sheet in one run and on the second in the next)
						settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
						settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
						settings["vPos"] = ListingNumbers{ 1.5f, (runs % 2) == 0 ? 1.5f : 6.5f, 0.0f, 0.0f };

						float const held = bad[b];
						ListingSample const pictures = [hostile, held](int sampler, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = sampler == hostile ? held : 10.0f; };
						bool const ran = ShaderListing_Run(code, settings, pictures, &registers, &why, true, true);
						bool real = ran;

						for (int i = 0; ran && i < 4; i++)
						{
							float const v = registers["oC0"][(size_t)i];

							real = real && v == v && v > -1.0e30f && v < 1.0e30f;
						}

						runs++;

						if (!real)
						{
							wrote++;

							if (first.empty())
							{
								first = std::string(" (the first: picture ") + std::to_string(hostile) + " holding " + badName[b] + (ran ? "" : ": " + why) + ")";
							}
						}
					}
				}
			}

			Check(have && runs > 0 && wrote == 0, std::string(pass) + ": " + (have ? Num((double)runs, 0) + " runs, each with one picture holding a bad number: " + Num((double)wrote, 0) + " wrote a number that is none or past any real one" + first
				: "it did not compile, or has an instruction this test does not run"));
		}
	}

	printf("the flux pass: a pair by the step's own sum, at rest and running, through its way's width; and a full cell refuses\n");
	{
		// A cell at (1, 1) and its partner at (2, 1), toward +x and back, with no pair in line: at rest (nothing sent last step) in every other case, and in the
		// rest with a flow kept of the last step, toward the partner or back from it (the card keeps what PASSED: over the way's width it is the flow the sum
		// takes: water_step.h AvPxStep_PerOpenSide). What the pass's compiled code sends
		// toward +x is held against water_step.h's own sum for that pair, with each cell's most as the card has it: grounds up to 900 mm apart, water from
		// none to deep, and the taker's room none, a few tenths of a millimetre, or plenty. Where the room is the smaller, what is sent is a share of it, exactly.
		// The way between them has its whole side, two thirds of it, or a third: what is sent goes through that width (water_step.h AvPxStep_ThroughWidth)
		ShaderListing code;
		bool const have = CompiledListing("#include \"snowCardFlux.psh\"\n", "ps_main", "ps_3_0", &code);
		float const across = (float)kAvPxTallNameAcross;
		AvPxStepNumbers const numbers = { 1000.0f, 1.0f / 60.0f, 0.025f, 10000.0f, 0.1f };
		int runs = 0, apart = 0, heldByRoom = 0, refusedWhole = 0, sentFreely = 0, narrowSent = 0, running = 0;
		std::string first;
		unsigned long long chance = 0x9E3779B97F4A7C15ULL;
		auto const Near = [](float a, float b, float within) { return fabsf(a - b) <= within; };
		auto const Chance = [&chance]() { chance ^= chance << 13; chance ^= chance >> 7; chance ^= chance << 17; return (float)((chance >> 11) & 0xFFFFFFull) / (float)0x1000000; };

		for (int t = 0; have && t < 600; t++)
		{
			AvPxStepCell me, partner;

			me.has = partner.has = true;
			me.ground = 1000.0f + 2000.0f * Chance();
			partner.ground = me.ground + 1800.0f * Chance() - 900.0f;
			me.depth = floorf(4000.0f * Chance() * Chance() * 8.0f) / 8.0f;
			partner.depth = (t % 5 == 0) ? 0.0f : floorf(4000.0f * Chance() * Chance() * 8.0f) / 8.0f;
			me.most = me.depth + 5000.0f;
			partner.most = partner.depth + (t % 3 == 0 ? 0.0f : (t % 3 == 1 ? floorf(Chance() * 64.0f) / 64.0f : 5000.0f));   // its room: none, under a millimetre, plenty

			float const width = t % 7 == 3 ? 1.0f / 3.0f : (t % 7 == 5 ? 2.0f / 3.0f : 1.0f);
			float const kept = t % 2 == 1 ? floorf((3.0f * Chance() - 1.0f) * 64.0f) / 64.0f : 0.0f;   // mm of depth a step that passed last step, + toward the partner
			float const perOpenSide = AvPxStep_Pair(me, partner, AvPxStep_PerOpenSide(kept, width), 0.0f, 0.0f, 0.0f, 0.0f, false, numbers, false, false);
			float const wanted = AvPxStep_ThroughWidth(perOpenSide, width);
			float const sends = wanted > 0.0f ? (wanted < me.depth ? wanted : me.depth) : 0.0f;   // (never more than it has: one side sends here)
			float const room = AvPxStep_Takes(partner);
			ListingSample const pictures = [&me, &partner, width, kept](int sampler, float u, float v, float out[4])
			{
				int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
				bool const mine = x == 1 && row == 1, theirs = x == 2 && row == 1;
				AvPxStepCell const *const cell = mine ? &me : (theirs ? &partner : nullptr);

				out[0] = out[1] = out[2] = out[3] = 0.0f;

				if (sampler == 0) { out[0] = cell ? cell->depth : 0.0f; }                                                                 // the water
				if (sampler == 1) { out[0] = cell ? 1.0f : 0.0f; out[1] = 1.0f; out[2] = cell ? cell->most : 0.0f; out[3] = cell ? cell->ground : 0.0f; }   // the cells
				if (sampler == 2) { if (mine) { out[0] = width; } if (theirs) { out[1] = width; } }                                                         // the way's width, at both its ends
				if (sampler == 3) { out[0] = out[1] = out[2] = out[3] = -1.0f; if (mine) { out[0] = 1024.0f + 2.0f; } if (theirs) { out[1] = 1024.0f + 1.0f; } }   // the table
				if (sampler == 4) { if (mine) { out[0] = kept; } if (theirs) { out[1] = -kept; } }                                                          // the pair's flow of the last step, as each end keeps it
			};

			for (int hard = 0; hard < 2; hard++)
			{
				std::map<std::string, ListingNumbers> settings, registers;
				std::string why;

				running += (hard == 0 && kept != 0.0f && sends > 0.0f) ? 1 : 0;
				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["c1"] = ListingNumbers{ numbers.cellMm, numbers.stepSeconds, numbers.roughness, numbers.speedCapMms };
				settings["c2"] = ListingNumbers{ 0.0f, numbers.calm, AvPxStep_JumpShare(numbers.stepSeconds), 1000.0f };
				settings["vPos"] = ListingNumbers{ 1.5f, 1.5f, 0.0f, 0.0f };

				bool const ran = ShaderListing_Run(code, settings, pictures, &registers, &why, hard == 1, hard == 1);
				float const got = ran ? registers["oC0"][0] : -1.0f;
				float const larger = fabsf(got) > fabsf(sends) ? fabsf(got) : fabsf(sends);
				// (2 parts in 10,000: the code's powers are an exp of a log. Where the room holds it, the room's share to the bit)
				// (the room holds what passes a mm of open side; through a narrower way a share of that)
				bool const held = sends > 0.0f && perOpenSide == room && sends == AvPxStep_ThroughWidth(room, width);
				bool const right = ran && (held ? Near(got, sends, 0.000001f * sends + 0.0000001f) : (fabsf(got - sends) <= 0.0002f * larger + 0.00001f)) && got <= room + 0.0f;

				narrowSent += (hard == 0 && width < 0.99f && sends > 0.0f) ? 1 : 0;

				runs++;
				heldByRoom += (hard == 0 && held && room > 0.0f) ? 1 : 0;
				refusedWhole += (hard == 0 && wanted == 0.0f && room == 0.0f && me.depth > 0.0f && (partner.ground - partner.depth) > (me.ground - me.depth)) ? 1 : 0;
				sentFreely += (hard == 0 && sends > 0.0f && !held) ? 1 : 0;

				if (!right)
				{
					apart++;
					first = first.empty() ? " (the first: the sum " + Num((double)sends, 5) + ", the code " + Num((double)got, 5) + ", the taker's room's share " + Num((double)room, 5) + ")" : first;
				}
			}
		}

		Check(have && runs == 1200 && apart == 0, "600 pairs, at rest and running, both readings: the pass's compiled code sends what water_step.h's sum sends, and never more than the taker's share of room: apart in " + Num((double)apart, 0) + first);
		Check(heldByRoom >= 50 && refusedWhole >= 20 && sentFreely >= 50 && narrowSent >= 40 && running >= 100, "and the rows met each case: " + Num((double)heldByRoom, 0) + " held to a share of a small room, " + Num((double)refusedWhole, 0)
			+ " where a full cell lower down took nothing, " + Num((double)sentFreely, 0) + " sent as the flow asks, " + Num((double)narrowSent, 0) + " sent through a way a third or two thirds wide, " + Num((double)running, 0) + " with a flow kept of the last step");
	}

	printf("the fall pass: first what moves, then the rain\n");
	{
		// One cell at its most (10 m), with rain of 5 mm a step: it sent 3 mm and got none. What moved leaves it 3 mm of room, and the rain fills that in the
		// same step: it ends at its most again. With no rain it ends 3 mm under. And a cell 1 mm under its most that gets 1 mm (all its taker's share would
		// ever let through and less) and the same rain ends at its most: what arrived fitted, only rain was cut
		ShaderListing code;
		bool const have = CompiledListing("#include \"snowCardFall.psh\"\n", "ps_main", "ps_3_0", &code);
		float after[3] = { -1.0f, -1.0f, -1.0f };
		bool ran = have;

		for (int which = 0; have && which < 3; which++)
		{
			float const had = which == 2 ? 9999.0f : 10000.0f, sent = which == 2 ? 0.0f : 3.0f, gets = which == 2 ? 1.0f : 0.0f, rain = which == 1 ? 0.0f : 5.0f;
			ListingSample const pictures = [had, sent, gets](int sampler, float u, float v, float out[4])
			{
				int const x = (int)floorf(u * 4.0f), row = (int)floorf(v * 9.0f);
				bool const mine = x == 1 && row == 1, theirs = x == 2 && row == 1;

				out[0] = out[1] = out[2] = out[3] = 0.0f;

				if (sampler == 0) { out[0] = mine ? had : 0.0f; }                                                  // the water
				if (sampler == 1) { out[0] = (mine || theirs) ? 1.0f : 0.0f; out[1] = 1.0f; out[2] = 10000.0f; out[3] = 1000.0f; }   // the cells: its share of the rain 1, its most 10 m
				if (sampler == 2) { if (mine) { out[0] = sent; } if (theirs) { out[1] = gets; } }                   // what each sent: mine toward +x, its partner's toward -x
				if (sampler == 3) { out[0] = out[1] = out[2] = out[3] = -1.0f; if (mine) { out[0] = 1024.0f + 2.0f; } if (theirs) { out[1] = 1024.0f + 1.0f; } }   // the table
				if (sampler == 4) { out[0] = out[1] = out[2] = -1.0f; }                                           // no landings
			};
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;

			settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
			settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
			settings["c1"] = ListingNumbers{ rain, 0.2f, 1000.0f, 2.0f };   // water by the flux
			settings["c2"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };
			settings["vPos"] = ListingNumbers{ 1.5f, 1.5f, 0.0f, 0.0f };
			ran = ran && ShaderListing_Run(code, settings, pictures, &registers, &why, false, false);
			after[which] = ran ? registers["oC0"][0] : -1.0f;
		}

		Check(ran && after[0] == 10000.0f && after[1] == 9997.0f && after[2] == 10000.0f, "a full cell that sent 3 mm in the rain is full again (" + Num((double)after[0], 1) + "), with no rain it is 3 mm under (" + Num((double)after[1], 1)
			+ "), and one a millimetre under its most that gets a millimetre and the rain is at its most (" + Num((double)after[2], 1) + "): what arrives fits, and only rain is cut");
	}

	printf("the flux pass with the jump's share in c2.z, whatever number it is\n");
	{
		// The sender gives the pass the jump's share (water_step.h AvPxStep_JumpShare, 0 to 1, 0 for a step that is no number). A share that is none, endless or past 1 must still send
		// real numbers: the pass holds it between 0 and 1 itself. Every picture 10 in each place, the game compiler's own code run under the harder reading
		ShaderListing code;
		bool const have = CompiledListing("#include \"snowCardFlux.psh\"\n", "ps_main", "ps_3_0", &code);
		float const shares[6] = { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), FLT_MAX, -3.0f, 7.0f };
		int runs = 0, wrote = 0;

		for (int s = 0; have && s < 6; s++)
		{
			for (int sheet = 0; sheet < 2; sheet++)
			{
				std::map<std::string, ListingNumbers> settings, registers;
				std::string why;

				for (int c = 0; c < 16; c++)
				{
					settings["c" + std::to_string(c)] = ListingNumbers{ 1.0f, 1.0f, 1.0f, 1.0f };
				}

				settings["c0"] = ListingNumbers{ 4.0f, 4.0f, 0.25f, 0.25f };
				settings["c1"] = ListingNumbers{ 1000.0f, 1.0f / 60.0f, 1.0f, 3000.0f };   // (the cell, the step's seconds, the roughness, the fastest)
				settings["c2"] = ListingNumbers{ 0.0f, 0.1f, shares[s], 1.0f };            // (not the start: a step; the most of its weighting; the jump's share; the limit)
				settings["c60"] = ListingNumbers{ 5.0f, 2.0f, 9.0f, 1.0f / 9.0f };
				settings["vPos"] = ListingNumbers{ 1.5f, sheet == 0 ? 1.5f : 6.5f, 0.0f, 0.0f };

				ListingSample const pictures = [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 10.0f; };
				bool const ran = ShaderListing_Run(code, settings, pictures, &registers, &why, true, true);
				bool real = ran;

				for (int i = 0; ran && i < 4; i++)
				{
					float const v = registers["oC0"][(size_t)i];

					real = real && v == v && v > -1.0e30f && v < 1.0e30f;
				}

				runs++;
				wrote += real ? 0 : 1;
			}
		}

		Check(have && runs == 12 && wrote == 0, std::string("snowCardFlux.psh: ") + (have ? Num((double)runs, 0) + " runs with c2.z holding none, endless either way, the largest number, -3 and 7: " + Num((double)wrote, 0) + " wrote a number that is none or past any real one"
			: "it did not compile, or has an instruction this test does not run"));
	}

	printf("no shader guards a number by testing it against itself\n");
	{
		// Both shader compilers take a test of a number against itself out as "always true" (snowSound.fxh). Every shader file's code (what stands before a line's
		// comment) is read for one: a name, "==", and the same name again
		int files = 0, found = 0;
		std::string where;

		for (std::filesystem::directory_entry const &entry : std::filesystem::directory_iterator(ShaderFolder))
		{
			std::string const name = entry.path().filename().string(), ending = entry.path().extension().string();

			if (!entry.is_regular_file() || (ending != ".psh" && ending != ".vsh" && ending != ".fxh") || entry.file_size() > kMostIncludeBytes)
			{
				continue;
			}

			std::ifstream file(entry.path().string().c_str(), std::ios::binary);
			std::string line;
			int number = 0;

			files++;

			while (std::getline(file, line))
			{
				number++;
				line = line.substr(0, line.find("//"));

				for (size_t at = line.find(" == "); at != std::string::npos; at = line.find(" == ", at + 1))
				{
					// the name before it and the name after it: letters, digits, _ . [ ]
					auto const ofAName = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '[' || c == ']'; };
					size_t from = at, to = at + 4;

					while (from > 0 && ofAName(line[from - 1])) { from--; }
					while (to < line.size() && ofAName(line[to])) { to++; }

					// (the two names lie either side of the four letters, inside the line: said here before any length is worked out from the places)
					if (from > at || to < at + 4 || to > line.size())
					{
						continue;
					}

					std::string const before(line.begin() + (std::ptrdiff_t)from, line.begin() + (std::ptrdiff_t)at);
					std::string const after(line.begin() + (std::ptrdiff_t)(at + 4), line.begin() + (std::ptrdiff_t)to);

					if (!before.empty() && before == after && !(before[0] >= '0' && before[0] <= '9'))
					{
						found++;
						where += (where.empty() ? " (" : ", ") + name + " line " + std::to_string(number);
					}
				}
			}
		}

		Check(files > 50 && found == 0, Num((double)files, 0) + " shader files read: " + Num((double)found, 0) + " tests of a number against itself" + (where.empty() ? "" : where + ")"));
	}

	printf("an include's name is taken as a path only if it is a plain file name of the shaders folder\n");
	{
		char const *const refused[] = { "../snowCard.fxh", "..\\snowCard.fxh", "hlsl/snowCard.fxh", "C:snowCard.fxh", "..", "snowCard.txt", "snow Card.fxh", ".fxh", "",
			"a0123456789a0123456789a0123456789a0123456789a0123456789aaaaaa.fxh" };
		bool allRefused = true;

		for (char const *name : refused)
		{
			allRefused = allRefused && !ShaderIncludeNameIsPlain(name);
		}

		Check(allRefused, "a name that climbs out of the folder, names another folder or a drive, has another ending, a space, no name before its ending, or more than 64 letters: refused");
		Check(ShaderIncludeNameIsPlain("snowCard.fxh") && ShaderIncludeNameIsPlain("floodSnowGround.vsh") && ShaderIncludeNameIsPlain("snow_2.psh"),
			"and a shader's own file name is taken");
	}

	printf("no vertex shader takes the pixel shaders' guard in\n");
	{
		// snowSound.fxh's guard is a pick of one of two numbers, which only a pixel shader has: in a vertex shader the game's compiler mixes the two, and a
		// number that is none comes through (snowSound.fxh says what a vertex shader writes instead). So no vertex shader, and no file one takes in (whatever
		// takes it in), may use the guard: each one's text and the text of every file it includes, read through to the end
		int shaders = 0, uses = 0, notPlain = 0;
		std::string where, notPlainNames;

		// THE FOLDER'S OWN FILES, EACH READ ONCE, by the folder's own listing and by nothing else. An include is then followed among these texts in memory: a
		// name that shader text gives is only ever looked up here, and no file is opened by it (Tao 3: a name from outside is checked against what is present).
		// A file too big to be a shader is left out, and so is taken in by nobody
		std::map<std::string, std::string> folderTexts;

		for (std::filesystem::directory_entry const &entry : std::filesystem::directory_iterator(ShaderFolder))
		{
			std::error_code none;

			if (entry.is_regular_file() && std::filesystem::file_size(entry.path(), none) <= kMostIncludeBytes)
			{
				std::ifstream file(entry.path(), std::ios::binary);
				std::stringstream text;

				text << file.rdbuf();
				folderTexts[entry.path().filename().string()] = text.str();
			}
		}

		for (std::filesystem::directory_entry const &entry : std::filesystem::directory_iterator(ShaderFolder))
		{
			if (!entry.is_regular_file() || entry.path().extension().string() != ".vsh")
			{
				continue;
			}

			std::vector<std::string> names(1, entry.path().filename().string());

			shaders++;

			// (names grows as includes are found; a file is read once, and no more than 64 files for one shader: none takes in a tenth of that)
			for (size_t n = 0; n < names.size() && n < 64; n++)
			{
				if (names[n] == "snowSound.fxh")
				{
					continue;   // (the guard's own file)
				}

				if (!ShaderIncludeNameIsPlain(names[n]))
				{
					notPlain++;
					notPlainNames += (notPlainNames.empty() ? " (" : ", ") + names[0] + " takes in \"" + names[n].substr(0, 64) + "\"";
					continue;   // a name that is no plain file name of this folder is never taken as a path: refused, and said below
				}

				const std::map<std::string, std::string>::const_iterator listed = folderTexts.find(names[n]);

				if (listed == folderTexts.end())
				{
					continue;   // (not a file of this folder: there is no text of it to read)
				}

				std::istringstream file(listed->second);
				std::string line;
				int number = 0;

				while (std::getline(file, line))
				{
					number++;
					line = line.substr(0, line.find("//"));

					size_t const include = line.find("#include \"");
					size_t const ends = include == std::string::npos ? std::string::npos : line.find('"', include + 10);

					if (ends != std::string::npos)
					{
						std::string const taken = line.substr(include + 10, ends - include - 10);

						if (std::find(names.begin(), names.end(), taken) == names.end())
						{
							names.push_back(taken);
						}
					}

					if (line.find("Sound(") != std::string::npos || line.find("SoundOr(") != std::string::npos)
					{
						uses++;
						where += (where.empty() ? " (" : ", ") + names[0] + ": " + names[n] + " line " + std::to_string(number);
					}
				}
			}
		}

		Check(notPlain == 0, "every name a vertex shader or a file it takes in includes is a plain file name of the shaders folder: " + Num((double)notPlain, 0) + " refused" + (notPlainNames.empty() ? "" : notPlainNames + ")"));
		Check(shaders > 10 && uses == 0, Num((double)shaders, 0) + " vertex shaders and the files they take in: " + Num((double)uses, 0) + " uses of the guard" + (where.empty() ? "" : where + ")"));
	}

	printf("the ground's own shaders, whole, on a card where 1 over nothing is endless\n");
	{
		// The game's compiler makes "a sum over its weight, or a fallback when the weight is nothing" the sum times 1 over the weight, mixed in by 0 or 1: right
		// with the largest number, no number at all with endless. Each such division in these three is by no less than the least it is asked with
		struct Whole
		{
			char const *file, *function, *profile;
		};

		static Whole const wholes[] = { { "floodSnowGround.vsh", "vs_main", "vs_3_0" }, { "floodSnowSnow.psh", "ps_main", "ps_3_0" }, { "floodSnowWall.psh", "ps_main", "ps_3_0" },
			{ "floodSnow.vsh", "vs_main", "vs_3_0" }, { "floodSnowBalls.vsh", "vs_main", "vs_3_0" }, { "floodSnowCornice.vsh", "vs_main", "vs_3_0" }, { "floodSnowCurtain.vsh", "vs_main", "vs_3_0" },
			{ "floodSnowVolume.vsh", "vs_main", "vs_3_0" }, { "floodSnowWall.vsh", "vs_main", "vs_3_0" }, { "floodSnowWater.vsh", "vs_main", "vs_3_0" },
			{ "waterSurface.vsh", "vs_main", "vs_3_0" }, { "waterSurface.psh", "ps_main", "ps_3_0" },
			{ "floodSnowColumn.vsh", "vs_main", "vs_3_0" }, { "floodSnowColumn.psh", "ps_main", "ps_3_0" },
			{ "floodSnowSink.vsh", "vs_main", "vs_3_0" }, { "floodSnowSink.psh", "ps_main", "ps_3_0" }, { "floodSnowRings.psh", "ps_main", "ps_3_0" },
			{ "floodSnowSpray.vsh", "vs_main", "vs_3_0" }, { "floodSnowSpray.psh", "ps_main", "ps_3_0" }, { "floodSnowSinkSpray.vsh", "vs_main", "vs_3_0" } };

		for (Whole const &whole : wholes)
		{
			ShaderListing code;
			int const kTries = 300;
			int byThePlain = 0, withNothing = 0;
			bool const listed = FileListing(whole.file, whole.function, whole.profile, &code);
			int const harder = listed ? NoneOnAHarderCard(code, kTries, &byThePlain, &withNothing) : kTries;

			Check(listed && harder == 0 && byThePlain == 0 && withNothing > kTries / 2, std::string(whole.file) + ", " + Num((double)kTries, 0) + " tries of any settings and pictures (" + Num((double)withNothing, 0)
				+ " with a picture that reads nothing): a number that is none is written in " + Num((double)harder, 0) + " by the harder reading and in " + Num((double)byThePlain, 0) + " by the plain one");
		}
	}

	printf("the flakes' vertex shader: the height fog's sum, and a column that falls straight\n");
	{
		// THE FOG BETWEEN THE EYE AND A FLAKE (heightFog.fxh HeightFogAmount, asked by snow.vsh with the ceiling and the layer AT THE EYE): the same lines compiled
		// as a vertex shader, which has no instruction that picks one of two and works both sides of every "this or that" out, and as a pixel shader, which picks.
		// A flake high over a low module's top, seen from inside it, is a line wholly above the ceiling: written "the lower end under the ceiling ? a power : 0",
		// the vertex shader raised 2 to more than a number holds, and an endless number times 0 is no number at all (the flake's own colour and alpha)
		static char const *const kFogOfAFlake =
			"#include \"heightFog.fxh\"\n"
			"float4 Eye : register(c0);\n"
			"float4 Flake : register(c1);\n"
			"float4 Fog : register(c2);\n"
			"float Keeps() { return exp(-HeightFogAmount(Eye.xyz, Flake.xyz, Fog.x, Fog.y, Fog.z, Fog.w)); }\n"
			"float4 vs_main(float4 p : POSITION) : POSITION { float k = Keeps(); return float4(k, k, k, 1.0f); }\n"
			"float4 ps_main(float2 uv : TEXCOORD0) : COLOR0 { float k = Keeps(); return float4(k, k, k, 1.0f); }\n";
		ShaderListing asVertex, asPixel;
		bool const listed = CompiledListing(kFogOfAFlake, "vs_main", "vs_3_0", &asVertex) && CompiledListing(kFogOfAFlake, "ps_main", "ps_3_0", &asPixel);
		ListingSample const noPictures = [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 0.0f; };
		static float const moduleTall[4] = { 1000.0f, 3000.0f, 10000.0f, 30000.0f };                                   // the eye's module's height, mm: its layer is a tenth
		static float const flakeOverTop[8] = { -1500.0f, -1000.0f, 0.0f, 2000.0f, 8000.0f, 25000.0f, 60000.0f, 200000.0f };   // the flake over that module's top (-1500: level with the eye)
		static float const eyeUnderTop[2] = { 1500.0f, -10000.0f };                                                    // the eye under it (under 0: on a floor OVER a low module's top)
		int cases = 0, wrong = 0, notOne = 0;
		float worst = 0.0f;

		for (int m = 0; listed && m < 4; m++)
		{
			for (int f = 0; f < 8; f++)
			{
				for (int e = 0; e < 2; e++)
				{
					for (int hard = 0; hard < 2; hard++)
					{
						// (y grows down; the ceiling at 0, the flake 20 m off along x; the thin fog and the layer's strength are the game's own two: height_fog_draw.cpp)
						std::map<std::string, ListingNumbers> numbers, byVertex, byPixel;
						std::string why;

						numbers["c0"] = ListingNumbers{ 0.0f, eyeUnderTop[e], 0.0f, 0.0f };
						numbers["c1"] = ListingNumbers{ 20000.0f, -flakeOverTop[f], 0.0f, 0.0f };
						numbers["c2"] = ListingNumbers{ 0.0f, moduleTall[m] / 10.0f, 1.0f / 150000.0f, 9.0f };

						bool const ran = ShaderListing_Run(asVertex, numbers, noPictures, &byVertex, &why, hard == 1, hard == 1) && ShaderListing_Run(asPixel, numbers, noPictures, &byPixel, &why, hard == 1, hard == 1);
						float const v = ran ? byVertex["o0"][0] : -1.0f, p = ran ? byPixel["oC0"][0] : -1.0f;
						bool const aShare = v >= 0.0f && v <= 1.0f && p >= 0.0f && p <= 1.0f;

						cases++;
						wrong += aShare ? 0 : 1;
						notOne += (aShare && fabsf(v - p) > 1.0e-4f) ? 1 : 0;
						worst = aShare ? (fabsf(v - p) > worst ? fabsf(v - p) : worst) : worst;
					}
				}
			}
		}

		Check(listed && cases == 128 && wrong == 0 && notOne == 0, "how much of a flake the fog keeps, by the vertex shader's code and by the pixel shader's, " + Num((double)cases, 0)
			+ " cases (a flake to 200 m over the eye's module's top, the eye under it and over it, both readings): not a share from 0 to 1 in " + Num((double)wrong, 0) + ", the two apart in "
			+ Num((double)notOne, 0) + " (at most " + Num((double)worst, 6) + ")");

		// THE WHOLE VERTEX SHADER, on any settings and inputs, with the fog's two numbers the game's own, and in every second try a column that falls straight: no
		// slant along x or z (snow.vsh's Drop.w and Door.z, the listing's v1.w and v2.z), where the gust's way is 1 over the root of nothing unless it is held
		ShaderListing flakes;
		int byThePlain = 0, withNothing = 0;
		int const kTries = 300;
		bool const flakesListed = FileListing("snow.vsh", "vs_main", "vs_3_0", &flakes);
		bool asksThem = false;
		int const harder = flakesListed ? NoneOnAHarderCard(flakes, kTries, &byThePlain, &withNothing, [&asksThem](int t, std::map<std::string, ListingNumbers> &numbers)
		{
			asksThem = numbers.count("c57") == 1 && numbers.count("v1") == 1 && numbers.count("v2") == 1;

			if (asksThem)
			{
				numbers["c57"][2] = 1.0f / 150000.0f;
				numbers["c57"][3] = 9.0f;

				if (t % 2 == 1)
				{
					numbers["v1"][3] = 0.0f;
					numbers["v2"][2] = 0.0f;
				}
			}
		}) : kTries;

		Check(flakesListed && asksThem && harder == 0 && byThePlain == 0, "snow.vsh, " + Num((double)kTries, 0) + " tries of any settings and inputs, half of them a column with no slant: a number that is none is written in "
			+ Num((double)harder, 0) + " by the harder reading and in " + Num((double)byThePlain, 0) + " by the plain one");
	}

	printf("every read is held to its sheet (snowPools.fxh HoldToSheet), by the game compiler's own code\n");
	{
		// the tall picture's rows as the readers take them: x the map's cells along z, y the sheet's first row, z 1 over the rows, w the rows. A tap's v is held between the middles
		// of the sheet's first and last rows: the same texel the picture's edge gave, and never the empty row between two sheets
		static char const *const holdWrapper =
			"#include \"snowPools.fxh\"\n"
			"float4 Where : register(c0);\n"
			"float4 Rows : register(c2);\n"
			"float4 ps_main() : COLOR0\n"
			"{\n"
			"    float v = HoldToSheet(Where.x, Rows);\n"
			"    return float4(v, v, v, v);\n"
			"}\n";
		ShaderListing code;
		ListingSample const noPictures = [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 0.0f; };
		bool const listed = CompiledListing(holdWrapper, "ps_main", "ps_3_0", &code);

		Check(listed, "the hold is compiled by the game's compiler");

		auto Is = [](float a, float b) { return fabsf(a - b) < 1e-6f; };   // (the rows are worked in 32 bits: one part in a million)
		auto held = [&](float v, float cellsZ, float first, float rows) -> float
		{
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;
			settings["c0"] = ListingNumbers{ v, 0.0f, 0.0f, 0.0f };
			settings["c2"] = ListingNumbers{ cellsZ, first, 1.0f / rows, rows };
			return listed && ShaderListing_Run(code, settings, noPictures, &registers, &why) ? registers["oC0"][0] : std::numeric_limits<float>::quiet_NaN();
		};

		// one sheet of 4 rows: the picture's own edge, the middles of its first and last texel (1/8 and 7/8)
		Check(Is(held(-1.0f, 4.0f, 0.0f, 4.0f), 0.125f) && Is(held(0.0f, 4.0f, 0.0f, 4.0f), 0.125f) && Is(held(0.5f, 4.0f, 0.0f, 4.0f), 0.5f) && Is(held(1.0f, 4.0f, 0.0f, 4.0f), 0.875f) && Is(held(2.0f, 4.0f, 0.0f, 4.0f), 0.875f),
			"with one sheet a tap is held between the middles of the picture's first and last texel (1/8 and 7/8): the texel the picture's edge gave");
		// two sheets of 4 rows with one empty row between them: 9 rows; the first sheet's rows 0 to 3, the second's 5 to 8
		Check(Is(held(4.5f / 9.0f, 4.0f, 0.0f, 9.0f), 3.5f / 9.0f) && Is(held(4.0f / 9.0f, 4.0f, 0.0f, 9.0f), 3.5f / 9.0f) && Is(held(-0.5f, 4.0f, 0.0f, 9.0f), 0.5f / 9.0f) && Is(held(2.0f / 9.0f, 4.0f, 0.0f, 9.0f), 2.0f / 9.0f),
			"the first of two sheets never reads the empty row under it (row 4, 4.5 / 9): a tap there is held to the sheet's last row's middle, 3.5 / 9");
		Check(Is(held(4.5f / 9.0f, 4.0f, 5.0f, 9.0f), 5.5f / 9.0f) && Is(held(0.0f, 4.0f, 5.0f, 9.0f), 5.5f / 9.0f) && Is(held(1.0f, 4.0f, 5.0f, 9.0f), 8.5f / 9.0f) && Is(held(7.0f / 9.0f, 4.0f, 5.0f, 9.0f), 7.0f / 9.0f),
			"the second sheet never reads the empty row over it nor anything past its last row: held between 5.5 / 9 and 8.5 / 9, a tap inside it unchanged");
	}

	printf("the waves bodies make lie on one sheet, the player's (a sheet a floor), by the game compiler's own code\n");
	{
		// THE WAVES' STEP READS ONE SHEET'S ROWS (snowCardWaves.psh AtMapCell: the cell held inside the map, then that sheet's first row added, c22): two sheets of
		// 4 rows with the empty row between, 9 rows; the second sheet's first row is 5. A cell past the map's end is held to its last row, so a read never leaves the sheet
		static char const *const wavesWrapper =
			"#include \"snowCardWaves.psh\"\n"
			"float4 Ask : register(c30);\n"
			"float4 ask_main() : COLOR0\n"
			"{\n"
			"    return AtMapCell(Ask.xy);\n"
			"}\n";
		// WHICH CORNERS THE WAVES LIE ON (waterSurface.fxh WaterNameOnSheet): 1 for a corner whose own place is on the waves' sheet, or for every corner when the
		// waves' sheet is under 0 (every sheet, as without a sheet a floor); else 0
		static char const *const onSheetWrapper =
			"#include \"waterSurface.fxh\"\n"
			"float4 Ask : register(c0);\n"
			"float4 vs_main() : POSITION\n"
			"{\n"
			"    float on = WaterNameOnSheet(Ask.x, Ask.y, Ask.z);\n"
			"    return float4(on, on, on, 1.0f);\n"
			"}\n";
		ShaderListing wavesCode, onSheetCode;
		ListingSample const noPictures = [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 0.0f; };
		bool const wavesListed = CompiledListing(wavesWrapper, "ask_main", "ps_3_0", &wavesCode), onSheetListed = CompiledListing(onSheetWrapper, "vs_main", "vs_3_0", &onSheetCode);

		Check(wavesListed && onSheetListed, "the waves' read and the corner's sheet are compiled by the game's compiler");

		auto Is = [](float a, float b) { return fabsf(a - b) < 1e-6f; };
		auto atCell = [&](float x, float z, float firstRow) -> float
		{
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;
			settings["c3"] = ListingNumbers{ 10.0f, 4.0f, 1.0f / 10.0f, 1.0f / 9.0f };
			settings["c22"] = ListingNumbers{ firstRow, 0.0f, 0.0f, 0.0f };
			settings["c30"] = ListingNumbers{ x, z, 0.0f, 0.0f };
			return wavesListed && ShaderListing_Run(wavesCode, settings, noPictures, &registers, &why) ? registers["oC0"][1] : std::numeric_limits<float>::quiet_NaN();
		};

		Check(Is(atCell(3.0f, 2.0f, 0.0f), 2.5f / 9.0f) && Is(atCell(3.0f, 2.0f, 5.0f), 7.5f / 9.0f), "a cell of the first sheet reads its own row; of the second, that row on the second sheet (5 rows on)");
		Check(Is(atCell(3.0f, 7.0f, 5.0f), 8.5f / 9.0f) && Is(atCell(3.0f, -2.0f, 5.0f), 5.5f / 9.0f), "a cell past the map's end, or before it, is held to the sheet's last or first row: the read stays on its sheet");

		auto onSheet = [&](float name, float rowsASheet, float sheet) -> float
		{
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;
			settings["c0"] = ListingNumbers{ name, rowsASheet, sheet, 0.0f };
			return onSheetListed && ShaderListing_Run(onSheetCode, settings, noPictures, &registers, &why) ? registers["o0"][0] : std::numeric_limits<float>::quiet_NaN();
		};
		float const none = std::numeric_limits<float>::quiet_NaN();

		// (rows a sheet 5: the map's 4 cells along and the empty row. Sheet 0's rows are 0 to 3, sheet 1's 5 to 8, sheet 2's 10 to 13; a corner never names an
		// empty row; a name is its row x 1024 + x)
		Check(onSheet(6.0f * 1024.0f + 3.0f, 5.0f, 1.0f) == 1.0f && onSheet(5.0f * 1024.0f, 5.0f, 1.0f) == 1.0f && onSheet(8.0f * 1024.0f + 9.0f, 5.0f, 1.0f) == 1.0f,
			"a corner whose place is on the waves' sheet has the waves (that sheet's first, middle and last rows)");
		Check(onSheet(6.0f * 1024.0f + 3.0f, 5.0f, 0.0f) == 0.0f && onSheet(3.0f * 1024.0f, 5.0f, 1.0f) == 0.0f && onSheet(10.0f * 1024.0f, 5.0f, 1.0f) == 0.0f,
			"a corner on another sheet has none (the second sheet's place with the waves on the first; the first's and the third's with them on the second)");
		Check(onSheet(6.0f * 1024.0f + 3.0f, 5.0f, -1.0f) == 1.0f && onSheet(3.0f * 1024.0f, 5.0f, -1.0f) == 1.0f, "the waves' sheet under 0 is every sheet: every corner has them, as without a sheet a floor");
		Check(onSheet(none, 5.0f, 1.0f) == 0.0f && onSheet(6.0f * 1024.0f, none, 1.0f) == 0.0f && onSheet(6.0f * 1024.0f, 5.0f, none) == 0.0f, "a number that is none, in any of the three, is no sheet: no waves");

		// THE SAME WATER BY ITS LEVEL (waterSurface.fxh WaterSameLevelAs): a corner on another sheet takes the waves where the waves' sheet has water at its cell whose
		// top stands within 50 mm of its own (a doorway's pool lies on two sheets at one level); a roof's or a cellar's water metres away does not. The picture: the
		// waves' sheet is the second (first row 5), its cell (3, 2) a ground at y 1000 with 300 mm of water: its top at y 700 (y grows down)
		static char const *const levelWrapper =
			"#include \"waterSurface.fxh\"\n"
			"sampler2D LevelRead : register(s0);\n"
			"sampler2D LevelCells : register(s1);\n"
			"float4 Ask : register(c0);\n"
			"float4 Pictures : register(c1);\n"
			"float4 vs_main() : POSITION\n"
			"{\n"
			"    float same = WaterSameLevelAs(LevelRead, LevelCells, Ask.x, Ask.y, Ask.z, Pictures.xy, Ask.w);\n"
			"    return float4(same, same, same, 1.0f);\n"
			"}\n";
		ShaderListing levelCode;
		bool const levelListed = CompiledListing(levelWrapper, "vs_main", "vs_3_0", &levelCode);
		float poolDepth = 300.0f;
		ListingSample const onePool = [&poolDepth](int sampler, float u, float v, float out[4])
		{
			int const x = (int)floorf(u * 10.0f), row = (int)floorf(v * 9.0f);
			bool const thePool = x == 3 && row == 7;

			out[0] = sampler == 0 ? (thePool ? poolDepth : 0.0f) : (thePool ? 1.0f : 0.0f);
			out[1] = out[2] = 0.0f;
			out[3] = sampler == 1 ? (thePool ? 1000.0f : 0.0f) : 0.0f;
		};
		auto sameLevel = [&](float cellX, float cellZ, float firstRow, float ownTop) -> float
		{
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;
			settings["c0"] = ListingNumbers{ cellX, cellZ, firstRow, ownTop };
			settings["c1"] = ListingNumbers{ 1.0f / 10.0f, 1.0f / 9.0f, 0.0f, 0.0f };
			return levelListed && ShaderListing_Run(levelCode, settings, onePool, &registers, &why) ? registers["o0"][0] : std::numeric_limits<float>::quiet_NaN();
		};

		Check(levelListed, "the same water by its level is compiled by the game's compiler");
		Check(sameLevel(3.0f, 2.0f, 5.0f, 700.0f) == 1.0f && sameLevel(3.0f, 2.0f, 5.0f, 660.0f) == 1.0f && sameLevel(3.0f, 2.0f, 5.0f, 740.0f) == 1.0f,
			"a corner whose water stands at the waves' water's level at its cell, or within 50 mm of it, is the same water: it takes the waves (a doorway's pool)");
		Check(sameLevel(3.0f, 2.0f, 5.0f, -2300.0f) == 0.0f && sameLevel(3.0f, 2.0f, 5.0f, 3700.0f) == 0.0f && sameLevel(3.0f, 2.0f, 5.0f, 760.0f) == 0.0f,
			"a roof's water 3 m over it, a cellar's 3 m under it, or one 60 mm off, is other water: no waves");
		Check(sameLevel(4.0f, 2.0f, 5.0f, 700.0f) == 0.0f && sameLevel(3.0f, 2.0f, 0.0f, 700.0f) == 0.0f, "where the waves' sheet has no water at the cell (another cell, or the first sheet's rows): no waves");
		poolDepth = 0.5f;
		Check(sameLevel(3.0f, 2.0f, 5.0f, 999.5f) == 0.0f, "nor where it has less than a millimetre");
		poolDepth = 300.0f;
		Check(sameLevel(3.0f, 2.0f, 5.0f, none) == 0.0f && sameLevel(none, 2.0f, 5.0f, 700.0f) == 0.0f, "a top or a cell that is none is no water: no waves");
		float poolGround = 1000.0f;
		ListingSample const onePoolGround = [&poolGround](int sampler, float u, float v, float out[4])
		{
			int const x = (int)floorf(u * 10.0f), row = (int)floorf(v * 9.0f);
			bool const thePool = x == 3 && row == 7;

			out[0] = sampler == 0 ? (thePool ? 300.0f : 0.0f) : (thePool ? 1.0f : 0.0f);
			out[1] = out[2] = 0.0f;
			out[3] = sampler == 1 ? (thePool ? poolGround : 0.0f) : 0.0f;
		};
		auto sameLevelOnGround = [&](float ground) -> float
		{
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;
			poolGround = ground;
			settings["c0"] = ListingNumbers{ 3.0f, 2.0f, 5.0f, 700.0f };
			settings["c1"] = ListingNumbers{ 1.0f / 10.0f, 1.0f / 9.0f, 0.0f, 0.0f };
			float const got = levelListed && ShaderListing_Run(levelCode, settings, onePoolGround, &registers, &why) ? registers["o0"][0] : std::numeric_limits<float>::quiet_NaN();
			poolGround = 1000.0f;
			return got;
		};

		Check(sameLevelOnGround(none) == 0.0f && sameLevelOnGround(1.0e9f) == 0.0f, "a ground that is none, or the empty row's far mark, at the waves' cell: no waves, and the answer is a number");

		// THE GROUNDS A SHEET (snowPools.fxh WaterWavesHere): a corner of the draw of one sheet takes the waves when that draw's sheet is the waves' (its first row the
		// waves' sheet's), or when its water stands at the waves' sheet's water's level at its cell (a doorway's pool); else none. The same picture as above
		static char const *const groundWrapper =
			"#include \"snowPools.fxh\"\n"
			"sampler2D LevelRead : register(s0);\n"
			"sampler2D LevelCells : register(s1);\n"
			"float4 Ask : register(c0);\n"
			"float4 Rows : register(c1);\n"
			"float4 vs_main() : POSITION\n"
			"{\n"
			"    float here = WaterWavesHere(LevelRead, LevelCells, Ask.xy, float2(10.0f, 4.0f), Rows.x, Rows.y, float2(1.0f / 10.0f, 1.0f / 9.0f), Ask.z);\n"
			"    return float4(here, here, here, 1.0f);\n"
			"}\n";
		ShaderListing groundCode;
		bool const groundListed = CompiledListing(groundWrapper, "vs_main", "vs_3_0", &groundCode);
		// (asked at the corner's place on the map, 0 to 1 across its 10 by 4 cells; a cell's middle is (x + 0.5) / 10, (z + 0.5) / 4)
		auto groundHereAt = [&](float u, float v, float ownTop, float drawRow, float wavesRow) -> float
		{
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;
			settings["c0"] = ListingNumbers{ u, v, ownTop, 0.0f };
			settings["c1"] = ListingNumbers{ drawRow, wavesRow, 0.0f, 0.0f };
			return groundListed && ShaderListing_Run(groundCode, settings, onePool, &registers, &why) ? registers["o0"][0] : std::numeric_limits<float>::quiet_NaN();
		};
		auto groundHere = [&](float cellX, float cellZ, float ownTop, float drawRow, float wavesRow) -> float { return groundHereAt((cellX + 0.5f) / 10.0f, (cellZ + 0.5f) / 4.0f, ownTop, drawRow, wavesRow); };

		Check(groundListed, "the grounds a sheet's waves rule is compiled by the game's compiler");
		Check(groundHere(4.0f, 2.0f, 9999.0f, 5.0f, 5.0f) == 1.0f && groundHere(0.0f, 0.0f, -3000.0f, 0.0f, 0.0f) == 1.0f, "the draw of the waves' own sheet has them everywhere, dry cell or not");
		Check(groundHere(3.0f, 2.0f, 700.0f, 0.0f, 5.0f) == 1.0f && groundHere(3.0f, 2.0f, -2300.0f, 0.0f, 5.0f) == 0.0f,
			"another sheet's draw has them where its water is at the waves' water's level (a doorway's pool), not where it is 3 m over it");
		Check(groundHere(3.0f, 2.0f, 700.0f, none, 5.0f) == 1.0f && groundHere(3.0f, 2.0f, -2300.0f, none, 5.0f) == 0.0f && groundHere(3.0f, 2.0f, none, 0.0f, 5.0f) == 0.0f,
			"a draw's row that is none counts as another sheet (the level decides); a top that is none: none");

		// A DOORWAY'S LINE (the default's two grounds are shared out cell by cell, so where they meet is a cell's side): each mesh has a corner at the same place on
		// the line. The waves' sheet's corner takes them by its sheet; the other's must too, by the level of the pool beside it, though the cell that floor() picks
		// may be the room's side, whose first sheet is the roof: so the four cells nearest the corner are asked. The pool is cell (3, 2) of the waves' sheet
		Check(groundHereAt(0.4f, 2.5f / 4.0f, 700.0f, 5.0f, 5.0f) == 1.0f && groundHereAt(0.4f, 2.5f / 4.0f, 700.0f, 0.0f, 5.0f) == 1.0f,
			"two corners at one place on a line along z (x on the side between cells 3 and 4): the waves' sheet's and the room's both take the waves");
		Check(groundHereAt(0.35f, 0.75f, 700.0f, 5.0f, 5.0f) == 1.0f && groundHereAt(0.35f, 0.75f, 700.0f, 0.0f, 5.0f) == 1.0f,
			"and on a line along x (z on the side between cells 2 and 3): both take them");
		Check(groundHereAt(0.4f, 2.5f / 4.0f, -2300.0f, 0.0f, 5.0f) == 0.0f && groundHereAt(0.75f, 2.5f / 4.0f, 700.0f, 0.0f, 5.0f) == 0.0f,
			"a roof over the line, or a corner far from the pool, still takes none");

		// RIGHT AFTER THE WAVES' SHEET CHANGED (snowCardWaves.psh WavesKeptAcrossTheChange, Sheet.x the new sheet's first row, .y the old's): a texel keeps its waves only
		// where both sheets have water at its cell, at one level within 50 mm (a doorway's pool); anywhere else it starts at rest. Sheet 0's rows 0 to 3, sheet 1's 5 to 8
		static char const *const keptWrapper =
			"#include \"snowCardWaves.psh\"\n"
			"float4 Ask : register(c30);\n"
			"float4 ask_main() : COLOR0\n"
			"{\n"
			"    float kept = WavesKeptAcrossTheChange(Ask.xy);\n"
			"    return float4(kept, kept, kept, kept);\n"
			"}\n";
		ShaderListing keptCode;
		bool const keptListed = CompiledListing(keptWrapper, "ask_main", "ps_3_0", &keptCode);
		struct TwoPools { float groundA, depthA, groundB, depthB; };
		auto kept = [&](TwoPools p) -> float
		{
			ListingSample const pools = [p](int sampler, float u, float v, float out[4])
			{
				int const x = (int)floorf(u * 10.0f), row = (int)floorf(v * 9.0f);
				bool const a = x == 3 && row == 2, b = x == 3 && row == 7;   // (cell (3, 2) on the first sheet, and on the second)

				out[0] = sampler == 1 ? (a ? p.depthA : (b ? p.depthB : 0.0f)) : ((a || b) ? 1.0f : 0.0f);
				out[1] = out[2] = 0.0f;
				out[3] = sampler == 2 ? (a ? p.groundA : (b ? p.groundB : 0.0f)) : 0.0f;
			};
			std::map<std::string, ListingNumbers> settings, registers;
			std::string why;
			settings["c3"] = ListingNumbers{ 10.0f, 4.0f, 1.0f / 10.0f, 1.0f / 9.0f };
			settings["c22"] = ListingNumbers{ 5.0f, 0.0f, 1.0f, 0.0f };
			settings["c30"] = ListingNumbers{ 3.0f, 2.0f, 0.0f, 0.0f };
			return keptListed && ShaderListing_Run(keptCode, settings, pools, &registers, &why) ? registers["oC0"][0] : std::numeric_limits<float>::quiet_NaN();
		};

		Check(keptListed, "the waves' keep across a sheet change is compiled by the game's compiler");
		Check(kept({ 1000.0f, 300.0f, 1020.0f, 320.0f }) == 1.0f && kept({ 1000.0f, 300.0f, 1000.0f, 340.0f }) == 1.0f,
			"a doorway's pool: both sheets wet at the texel's cell, their tops within 50 mm (700 and 700; 700 and 660): the waves go on");
		Check(kept({ 1000.0f, 300.0f, 4000.0f, 300.0f }) == 0.0f && kept({ 1000.0f, 300.0f, 1000.0f, 0.0f }) == 0.0f && kept({ 1000.0f, 0.0f, 1000.0f, 300.0f }) == 0.0f,
			"another floor's water 3 m under, the new sheet dry there, or the old one dry: the texel starts at rest");
		Check(kept({ none, 300.0f, 1000.0f, 300.0f }) == 0.0f && kept({ 1000.0f, none, 1000.0f, 300.0f }) == 0.0f && kept({ 1000.0f, 300.0f, 1.0e9f, 300.0f }) == 0.0f,
			"a ground or a depth that is none, or the empty row's far mark: at rest, and a number");
	}

	printf("the one water surface: a corner reads the four places it names\n");
	{
		// waterSurface.fxh as the surface's vertex shader calls it. c0: the four names; c1: the shares toward x and toward z, the floor's y, the reach; c2: 1 over the
		// pictures' texels across and 1 over their rows; c3.x: 1 for a corner with no film of its own. It gives the level, pooled and the depth on its own floor
		static char const *const namesWrapper =
			"#include \"waterSurface.fxh\"\n"
			"sampler2D Pic : register(s0);\n"
			"sampler2D CellsPic : register(s1);\n"
			"float4 Names : register(c0);\n"
			"float4 Where : register(c1);\n"
			"float4 OneOver : register(c2);\n"
			"float4 Only : register(c3);\n"
			"float4 vs_main() : POSITION\n"
			"{\n"
			"    WaterFour four = WaterFourOf(Pic, CellsPic, Names, OneOver.xy);\n"
			"    float pooled;\n"
			"    float4 shares;\n"
			"    float top = WaterTopByNames(four, Where.xy, Where.z, Where.w, pooled);\n"
			"    float depth = WaterDepthByNames(four, Where.xy, float4(Where.z, Where.z, Where.z, Where.z), Only.x, shares);\n"
			"    return float4(top, pooled, depth, 1.0f);\n"
			"}\n";
		// The cell of a name (c0: four names; c1.x: the rows a sheet). plain is the sum as it was first written, with no half: the control
		static char const *const cellsWrapper =
			"#include \"waterSurface.fxh\"\n"
			"float4 Names : register(c0);\n"
			"float4 Rows : register(c1);\n"
			"float4 vs_main() : POSITION\n"
			"{\n"
			"    float4 cellX, cellZ;\n"
			"    WaterCellsOf(Names, Rows.x, cellX, cellZ);\n"
			"    float row = floor(max(Names.x, 0.0f) * (1.0f / 1024.0f));\n"
			"    float plain = row - floor(row / max(Rows.x, 1.0f)) * max(Rows.x, 1.0f);\n"
			"    return float4(cellX.x, cellZ.x, plain, cellZ.w);\n"
			"}\n";
		ShaderListing namesCode, cellsCode;
		bool const haveNames = CompiledListing(namesWrapper, "vs_main", "vs_3_0", &namesCode), haveCells = CompiledListing(cellsWrapper, "vs_main", "vs_3_0", &cellsCode);

		Check(haveNames && haveCells, "the game's compiler makes the read by names and the cell of a name");

		if (haveNames && haveCells)
		{
			// a small tall picture: 16 texels across, 12 rows; a place's name is its row x 1024 + x
			int const kAcross = 16, kRows = 12, kPlaces = 400;
			float const kNearNames = 0.05f;
			auto picturesByName = [kAcross, kRows](std::map<int, AvPxLevelCell> const &places) -> ListingSample
			{
				return [places, kAcross, kRows](int sampler, float u, float v, float out[4])
				{
					int const x = (int)floorf(u * (float)kAcross), row = (int)floorf(v * (float)kRows);
					const std::map<int, AvPxLevelCell>::const_iterator found = places.find(row * 1024 + x);
					AvPxLevelCell const none = { 0.0f, 0.0f, 0.0f, false, 0.0f, false, 0.0f, 0.0f };
					AvPxLevelCell const &c = found != places.end() ? found->second : none;

					if (sampler == 0)
					{
						out[0] = c.depth;
						out[1] = c.stands;
						out[2] = out[3] = 0.0f;
					}
					else if (sampler == 1)
					{
						out[0] = c.hasGround ? 1.0f : 0.0f;
						out[1] = 0.0f;
						out[2] = 10000.0f;
						out[3] = c.ground;
					}
					else
					{
						out[0] = out[1] = out[2] = out[3] = std::numeric_limits<float>::quiet_NaN();
					}
				};
			};
			int apartLevel = 0, apartPooled = 0, apartDepth = 0, apartDry = 0, apartHard = 0, withALevel = 0, running = 0, repeated = 0, controlApart = 0;
			float worst = 0.0f;

			for (int k = 0; k < kPlaces; k++)
			{
				// four places anywhere on the picture (sheets apart or side by side: a name is all the reader has), any water, any ground; a side with no
				// partner names the corner's own place again, as water_corner_places.h gives it
				std::map<int, AvPxLevelCell> places;
				int names[4] = { 0, 0, 0, 0 };
				AvPxLevelCell four[4], overOnly[4];
				float const base = 1000.0f + 4000.0f * Chance();

				for (int i = 0; i < 4; i++)
				{
					bool const again = i > 0 && Chance() < 0.25f;

					names[i] = again ? names[0] : ((int)(Chance() * (float)kRows) % kRows) * 1024 + (int)(Chance() * (float)kAcross) % kAcross;
					repeated += again ? 1 : 0;

					if (!places.count(names[i]))
					{
						float const kind = Chance();
						AvPxLevelCell c = { 0.0f, 0.0f, 0.0f, true, 0.0f, false, 0.0f, 0.0f };

						c.ground = base + (kind < 0.4f ? 0.0f : (kind < 0.7f ? 500.0f * Chance() - 250.0f : 3000.0f * Chance() - 1500.0f));
						c.depth = Chance() < 0.2f ? 0.0f : 500.0f * Chance() * Chance();
						c.stands = Chance() < 0.4f ? 1.0f : (Chance() < 0.5f ? 0.0f : Chance());
						places[names[i]] = c;
					}
				}

				float const sx = 0.5f * Chance(), sz = 0.5f * Chance();
				float const weights[4] = { (1.0f - sx) * (1.0f - sz), sx * (1.0f - sz), (1.0f - sx) * sz, sx * sz };
				float const floorY = places[names[0]].ground + (Chance() < 0.5f ? 0.0f : 900.0f * Chance() - 450.0f);
				float const reach = Chance() < 0.5f ? kAvPxLevelPoolUnder : 150.0f;

				for (int i = 0; i < 4; i++)
				{
					four[i] = places[names[i]];
					four[i].across = weights[i];
					overOnly[i] = four[i];
					overOnly[i].stands = 1.0f;   // a corner with no film of its own: only what stands over its floor, pool or run
					running += four[i].stands < 0.5f ? 1 : 0;
				}

				float pooledSums = 0.0f, pooledControl = 0.0f;
				float const levelSums = AvPxLevel_Read(four, 0, floorY, reach, &pooledSums), depthSums = AvPxLevel_DepthOnGround(four, floorY, 2), drySums = AvPxLevel_DepthOnGround(overOnly, floorY, 2);
				std::map<std::string, ListingNumbers> settings, film, dry, hard;
				std::string why;

				settings["c0"] = ListingNumbers{ (float)names[0], (float)names[1], (float)names[2], (float)names[3] };
				settings["c1"] = ListingNumbers{ sx, sz, floorY, reach };
				settings["c2"] = ListingNumbers{ 1.0f / (float)kAcross, 1.0f / (float)kRows, 0.0f, 0.0f };
				settings["c3"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };

				bool const ranFilm = ShaderListing_Run(namesCode, settings, picturesByName(places), &film, &why), ranHard = ShaderListing_Run(namesCode, settings, picturesByName(places), &hard, &why, true, true);

				settings["c3"] = ListingNumbers{ 1.0f, 0.0f, 0.0f, 0.0f };

				bool const ranDry = ShaderListing_Run(namesCode, settings, picturesByName(places), &dry, &why);
				float const dLevel = ranFilm ? fabsf(film["o0"][0] - levelSums) : 1.0e9f, dDepth = ranFilm ? fabsf(film["o0"][2] - depthSums) : 1.0e9f, dDry = ranDry ? fabsf(dry["o0"][2] - drySums) : 1.0e9f;

				apartLevel += !(dLevel <= kNearNames) ? 1 : 0;
				apartPooled += (!ranFilm || (film["o0"][1] > 0.0001f) != (pooledSums > 0.0001f)) ? 1 : 0;
				apartDepth += !(dDepth <= kNearNames) ? 1 : 0;
				apartDry += !(dDry <= kNearNames) ? 1 : 0;
				apartHard += (!ranHard || !(fabsf(hard["o0"][0] - levelSums) <= kNearNames) || !(fabsf(hard["o0"][2] - depthSums) <= kNearNames)) ? 1 : 0;
				withALevel += pooledSums > 0.0001f ? 1 : 0;
				worst = !(dLevel <= worst) ? dLevel : worst;
				worst = !(dDepth <= worst) ? dDepth : worst;
				// (the control: the sums with the shares toward x and toward z changed over, as a reader that took the names in another order would blend them)
				AvPxLevelCell changedOver[4] = { four[0], four[1], four[2], four[3] };

				changedOver[1].across = four[2].across;
				changedOver[2].across = four[1].across;
				controlApart += (ranFilm && fabsf(film["o0"][0] - AvPxLevel_Read(changedOver, 0, floorY, reach, &pooledControl)) > kNearNames) ? 1 : 0;
			}

			Check(apartLevel == 0 && apartPooled == 0, "the level by names at " + Num((double)kPlaces, 0) + " corners: " + Num((double)apartLevel, 0) + " apart from the processor's sums by more than " + Num(kNearNames, 2)
				+ " mm, and whether there is a level at all apart at " + Num((double)apartPooled, 0) + " (the most " + Num(worst, 4) + " mm)");
			Check(apartDepth == 0 && apartDry == 0, "the depth on the corner's own floor by names: " + Num((double)apartDepth, 0) + " apart with the film, " + Num((double)apartDry, 0)
				+ " for a corner wet only by what stands over it");
			Check(apartHard == 0, "and on a card where 1 over nothing is endless and a none spreads, the same at every corner (" + Num((double)apartHard, 0) + " apart)");
			Check(withALevel > kPlaces / 8 && withALevel < kPlaces && running > kPlaces / 2 && repeated > kPlaces / 4 && controlApart > 0,
				"(those corners are of every kind: " + Num((double)withALevel, 0) + " have a level, " + Num((double)running, 0) + " of their places run off, " + Num((double)repeated, 0)
				+ " sides name the corner's own place again; and the row can fail: against sums with the two shares changed over, " + Num((double)controlApart, 0) + " differ)");

			// NO PLACE AT ALL (a corner whose floor has none within a metre: every name under 0): dry, at its floor, on both cards
			{
				std::map<int, AvPxLevelCell> places;
				std::map<std::string, ListingNumbers> settings, plain, hard;
				std::string why;
				AvPxLevelCell const wet = { 0.0f, 300.0f, 1000.0f, true, 1.0f, false, 0.0f, 0.0f };

				places[0] = wet;   // (the first texel, which a name under 0 is read at, holds a pool: it must count for nothing)
				settings["c0"] = ListingNumbers{ -1.0f, -1.0f, -1.0f, -1.0f };
				settings["c1"] = ListingNumbers{ 0.2f, 0.3f, 1000.0f, kAvPxLevelPoolUnder };
				settings["c2"] = ListingNumbers{ 1.0f / (float)kAcross, 1.0f / (float)kRows, 0.0f, 0.0f };
				settings["c3"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };

				bool const ran = ShaderListing_Run(namesCode, settings, picturesByName(places), &plain, &why) && ShaderListing_Run(namesCode, settings, picturesByName(places), &hard, &why, true, true);

				Check(ran && fabsf(plain["o0"][0] - 1000.0f) <= kNearNames && plain["o0"][1] <= 0.0001f && fabsf(plain["o0"][2]) <= kNearNames && fabsf(hard["o0"][0] - 1000.0f) <= kNearNames
					&& fabsf(hard["o0"][2]) <= kNearNames, "a corner that names no place is dry and at its floor, though the texel a name under 0 is read at holds a pool");
			}

			// A NAME PAST THE PICTURE (a card that holds fewer sheets than the level has: water_tall.h AvPxTall_SheetsThatFit; its pictures end before the sheets past
			// them, and the device reads a picture CLAMPED, so such a name's texel is the last row's): dry and at its floor, though the last row holds a pool. The
			// same corner naming the last row's own places reads that pool (the control: the clamped read is real)
			{
				std::map<int, AvPxLevelCell> places;
				std::map<std::string, ListingNumbers> settings, past, hard, inside;
				std::string why;
				AvPxLevelCell const wet = { 0.0f, 300.0f, 1000.0f, true, 1.0f, false, 0.0f, 0.0f };
				int const lastRow = kRows - 1;

				for (int x = 0; x < kAcross; x++)
				{
					places[lastRow * 1024 + x] = wet;
				}

				ListingSample const byName = picturesByName(places);
				ListingSample const clamped = [byName, kRows](int sampler, float u, float v, float out[4])
				{
					float const last = ((float)kRows - 0.5f) / (float)kRows;

					byName(sampler, u, v > last ? last : (v < 0.0f ? 0.0f : v), out);
				};

				settings["c0"] = ListingNumbers{ (float)(kRows * 1024 + 2), (float)((kRows + 1) * 1024 + 3), (float)((kRows + 6) * 1024 + 2), (float)((kRows + 12) * 1024 + 5) };
				settings["c1"] = ListingNumbers{ 0.2f, 0.3f, 1000.0f, kAvPxLevelPoolUnder };
				settings["c2"] = ListingNumbers{ 1.0f / (float)kAcross, 1.0f / (float)kRows, 0.0f, 0.0f };
				settings["c3"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };

				bool const ranPast = ShaderListing_Run(namesCode, settings, clamped, &past, &why) && ShaderListing_Run(namesCode, settings, clamped, &hard, &why, true, true);

				settings["c0"] = ListingNumbers{ (float)(lastRow * 1024 + 2), (float)(lastRow * 1024 + 3), (float)(lastRow * 1024 + 2), (float)(lastRow * 1024 + 5) };

				bool const ranInside = ShaderListing_Run(namesCode, settings, clamped, &inside, &why);

				Check(ranPast && fabsf(past["o0"][0] - 1000.0f) <= kNearNames && past["o0"][1] <= 0.0001f && fabsf(past["o0"][2]) <= kNearNames && fabsf(hard["o0"][0] - 1000.0f) <= kNearNames
					&& fabsf(hard["o0"][2]) <= kNearNames, "a corner whose names lie past the picture (a sheet the card left out) is dry and at its floor, on both cards, though the picture is read clamped and its last row holds a pool");
				Check(ranInside && inside["o0"][2] > 100.0f, "and the same corner naming the last row's own places reads that pool (the control: " + Num(ranInside ? (double)inside["o0"][2] : -1.0, 1) + " mm)");
			}

			// THE CELL OF A NAME: every sheet's first row, its second and its last, at twelve sizes of map. A later sheet's first row is a whole number of sheets,
			// where a division made of 1 over the number can come out a hair under it: it does at 74 of the 512 sizes a map can have (41, 47, 55, 61, 82 and 83
			// rows a sheet are six of them: 41 x 1 over 41 is 0.99999994 in a 32-bit number), and those are in the row so the sum without the half is seen to fail
			{
				int const sizes[12] = { 3, 13, 41, 47, 55, 61, 82, 83, 100, 257, 300, 513 };
				int asked = 0, wrong = 0, plainWrong = 0;

				for (int size : sizes)
				{
					for (int sheet = 0; sheet < 8; sheet++)
					{
						int const rowsIn[3] = { 0, 1, size - 2 };

						for (int z : rowsIn)
						{
							int const x = (sheet * 37 + z) % 512, name = (sheet * size + z) * 1024 + x;
							std::map<std::string, ListingNumbers> settings, registers;
							std::string why;

							settings["c0"] = ListingNumbers{ (float)name, 0.0f, 0.0f, (float)name };
							settings["c1"] = ListingNumbers{ (float)size, 0.0f, 0.0f, 0.0f };

							bool const ran = ShaderListing_Run(cellsCode, settings, [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 0.0f; }, &registers, &why);

							asked++;
							wrong += (!ran || registers["o0"][0] != (float)x || registers["o0"][1] != (float)z || registers["o0"][3] != (float)z) ? 1 : 0;
							plainWrong += (ran && registers["o0"][2] != (float)z) ? 1 : 0;
						}
					}
				}

				Check(asked == 288 && wrong == 0, "the cell of a name is its x and its row within its sheet at " + Num((double)asked, 0) + " names (every sheet's first, second and last row, twelve sizes of map): "
					+ Num((double)wrong, 0) + " wrong");
				Check(plainWrong > 0, "and the row can fail: the sum without the half, as it was first written, is wrong at " + Num((double)plainWrong, 0) + " of them");
			}
		}
	}

	printf("the one water surface at a side a mover holds shut: the corner keeps that side's share on its own place\n");
	{
		// waterSurface.fxh as the surface's vertex shader calls it, against water_corner_places.h's twin (AvPxCorner_Open, AvPxCorner_OpenWeights) and the
		// processor's sums by names (water_level_read.h). c0: the four names; c1: the shares toward x and toward z, the floor's y, the reach; c2: 1 over the
		// pictures' texels across and 1 over their rows; c3: x, y 1 for the corner's + side along x and along z, z 1 when the read carries the sides. Three
		// wrappers, each giving four numbers: the three open shares; the four weights for three open shares given in c3; the level, pooled and the depth
		static char const *const head =
			"#include \"waterSurface.fxh\"\n"
			"sampler2D Pic : register(s0);\n"
			"sampler2D CellsPic : register(s1);\n"
			"float4 Names : register(c0);\n"
			"float4 Where : register(c1);\n"
			"float4 OneOver : register(c2);\n"
			"float4 Sides : register(c3);\n";
		std::string const openText = std::string(head) +
			"float4 vs_main() : POSITION\n"
			"{\n"
			"    WaterFour four = WaterFourOf(Pic, CellsPic, Names, OneOver.xy);\n"
			"    return float4(WaterOpenOfNames(four, Names, Sides.xy, Sides.z), 0.0f);\n"
			"}\n";
		std::string const weightsText = std::string(head) +
			"float4 vs_main() : POSITION\n"
			"{\n"
			"    return WaterOpenSharesOf(Where.xy, Sides.xyz);\n"
			"}\n";
		std::string const levelText = std::string(head) +
			"float4 vs_main() : POSITION\n"
			"{\n"
			"    WaterFour four = WaterFourOf(Pic, CellsPic, Names, OneOver.xy);\n"
			"    float pooled;\n"
			"    float4 shares;\n"
			"    four.open = WaterOpenOfNames(four, Names, Sides.xy, Sides.z);\n"
			"    float top = WaterTopByNames(four, Where.xy, Where.z, Where.w, pooled);\n"
			"    float depth = WaterDepthByNames(four, Where.xy, float4(Where.z, Where.z, Where.z, Where.z), 0.0f, shares);\n"
			"    return float4(top, pooled, depth, 1.0f);\n"
			"}\n";
		ShaderListing openCode, weightsCode, levelCode;
		bool const haveOpen = CompiledListing(openText.c_str(), "vs_main", "vs_3_0", &openCode), haveWeights = CompiledListing(weightsText.c_str(), "vs_main", "vs_3_0", &weightsCode);
		bool const haveLevel = CompiledListing(levelText.c_str(), "vs_main", "vs_3_0", &levelCode);

		Check(haveOpen && haveWeights && haveLevel, "the game's compiler makes the corner's open shares, its weights and its level with them");

		if (haveOpen && haveWeights && haveLevel)
		{
			int const kAcross = 16, kRows = 12, kCorners = 400;
			struct ShutPlace
			{
				AvPxLevelCell cell;
				AvPxCornerShut sides;
			};
			auto pictures = [kAcross, kRows](std::map<int, ShutPlace> const &places, float sidesNone) -> ListingSample
			{
				return [places, kAcross, kRows, sidesNone](int sampler, float u, float v, float out[4])
				{
					int const x = (int)floorf(u * (float)kAcross), row = (int)floorf(v * (float)kRows);
					const std::map<int, ShutPlace>::const_iterator found = places.find(row * 1024 + x);
					ShutPlace none = {};

					none.cell = AvPxLevelCell{ 0.0f, 0.0f, 0.0f, false, 0.0f, false, 0.0f, 0.0f };

					ShutPlace const &p = found != places.end() ? found->second : none;

					if (sampler == 0)
					{
						out[0] = p.cell.depth;
						out[1] = p.cell.stands;
						out[2] = sidesNone != 0.0f ? sidesNone : p.sides.sidesX;
						out[3] = sidesNone != 0.0f ? sidesNone : p.sides.sidesZ;
					}
					else if (sampler == 1)
					{
						out[0] = p.cell.hasGround ? 1.0f : 0.0f;
						out[1] = 0.0f;
						out[2] = 10000.0f;
						out[3] = p.cell.ground;
					}
					else
					{
						out[0] = out[1] = out[2] = out[3] = std::numeric_limits<float>::quiet_NaN();
					}
				};
			};
			int openApart = 0, weightsApart = 0, levelApart = 0, depthApart = 0, hardApart = 0, shutSeen = 0, controlApart = 0, offApart = 0;
			float worst = 0.0f;

			for (int k = 0; k < kCorners; k++)
			{
				std::map<int, ShutPlace> places;
				int names[4] = { 0, 0, 0, 0 };
				float const base = 1000.0f + 4000.0f * Chance();

				for (int i = 0; i < 4; i++)
				{
					bool const again = i > 0 && Chance() < 0.25f;

					names[i] = again ? names[0] : ((int)(Chance() * (float)kRows) % kRows) * 1024 + (int)(Chance() * (float)kAcross) % kAcross;

					if (!places.count(names[i]))
					{
						float const kind = Chance();
						ShutPlace p = {};

						p.cell = AvPxLevelCell{ 0.0f, 0.0f, 0.0f, true, 0.0f, false, 0.0f, 0.0f };
						p.cell.ground = base + (kind < 0.4f ? 0.0f : (kind < 0.7f ? 500.0f * Chance() - 250.0f : 3000.0f * Chance() - 1500.0f));
						p.cell.depth = Chance() < 0.2f ? 0.0f : 500.0f * Chance() * Chance();
						p.cell.stands = Chance() < 0.4f ? 1.0f : (Chance() < 0.5f ? 0.0f : Chance());
						// each side open half the time, else shut by any share (a door on its way, half open, shut)
						p.sides.sidesX = AvPxCorner_PackShut(Chance() < 0.5f ? 0.0f : Chance(), Chance() < 0.5f ? 0.0f : Chance());
						p.sides.sidesZ = AvPxCorner_PackShut(Chance() < 0.5f ? 0.0f : Chance(), Chance() < 0.5f ? 0.0f : Chance());
						places[names[i]] = p;
					}
				}

				bool const plusX = Chance() < 0.5f, plusZ = Chance() < 0.5f, carries = Chance() < 0.85f;
				AvPxCornerPlaces corner = {};
				float open[3] = { 1.0f, 1.0f, 1.0f }, w[4], plain[4];

				corner.shareX = 0.5f * Chance();
				corner.shareZ = 0.5f * Chance();

				if (carries)
				{
					AvPxCorner_Open(places[names[0]].sides, places[names[1]].sides, places[names[2]].sides, plusX, plusZ, names[1] != names[0], names[2] != names[0], open);
				}

				AvPxCorner_OpenWeights(corner, open, w);
				AvPxCorner_Weights(corner, plain);
				shutSeen += (open[0] < 1.0f || open[1] < 1.0f || open[2] < 1.0f) ? 1 : 0;

				float const floorY = places[names[0]].cell.ground + (Chance() < 0.5f ? 0.0f : 900.0f * Chance() - 450.0f);
				float const reach = Chance() < 0.5f ? kAvPxLevelPoolUnder : 150.0f;
				AvPxLevelCell four[4], asBefore[4];

				for (int i = 0; i < 4; i++)
				{
					four[i] = places[names[i]].cell;
					four[i].across = w[i];
					asBefore[i] = four[i];
					asBefore[i].across = plain[i];
				}

				float pooledSums = 0.0f, pooledBefore = 0.0f;
				float const levelSums = AvPxLevel_Read(four, 0, floorY, reach, &pooledSums), depthSums = AvPxLevel_DepthOnGround(four, floorY, 2);
				float const levelBefore = AvPxLevel_Read(asBefore, 0, floorY, reach, &pooledBefore);
				std::map<std::string, ListingNumbers> settings, gotOpen, gotWeights, gotLevel, gotHard, gotOff;
				std::string why;

				settings["c0"] = ListingNumbers{ (float)names[0], (float)names[1], (float)names[2], (float)names[3] };
				settings["c1"] = ListingNumbers{ corner.shareX, corner.shareZ, floorY, reach };
				settings["c2"] = ListingNumbers{ 1.0f / (float)kAcross, 1.0f / (float)kRows, 0.0f, 0.0f };
				settings["c3"] = ListingNumbers{ plusX ? 1.0f : 0.0f, plusZ ? 1.0f : 0.0f, carries ? 1.0f : 0.0f, 0.0f };

				bool const ranOpen = ShaderListing_Run(openCode, settings, pictures(places, 0.0f), &gotOpen, &why);
				bool const ranLevel = ShaderListing_Run(levelCode, settings, pictures(places, 0.0f), &gotLevel, &why);
				bool const ranHard = ShaderListing_Run(levelCode, settings, pictures(places, 0.0f), &gotHard, &why, true, true);

				openApart += (!ranOpen || fabsf(gotOpen["o0"][0] - open[0]) > 1.0e-5f || fabsf(gotOpen["o0"][1] - open[1]) > 1.0e-5f || fabsf(gotOpen["o0"][2] - open[2]) > 1.0e-5f) ? 1 : 0;

				std::map<std::string, ListingNumbers> withOpen = settings;

				withOpen["c3"] = ListingNumbers{ open[0], open[1], open[2], 0.0f };

				bool const ranWeights = ShaderListing_Run(weightsCode, withOpen, pictures(places, 0.0f), &gotWeights, &why);

				for (int i = 0; i < 4 && ranWeights; i++)
				{
					weightsApart += fabsf(gotWeights["o0"][i] - w[i]) > 1.0e-5f ? 1 : 0;
				}

				weightsApart += ranWeights ? 0 : 1;

				float const dLevel = ranLevel ? fabsf(gotLevel["o0"][0] - levelSums) : 1.0e9f, dDepth = ranLevel ? fabsf(gotLevel["o0"][2] - depthSums) : 1.0e9f;

				levelApart += !(dLevel <= 0.05f) ? 1 : 0;
				depthApart += !(dDepth <= 0.05f) ? 1 : 0;
				hardApart += (!ranHard || !(fabsf(gotHard["o0"][0] - levelSums) <= 0.05f) || !(fabsf(gotHard["o0"][2] - depthSums) <= 0.05f)) ? 1 : 0;
				worst = !(dLevel <= worst) ? dLevel : worst;
				worst = !(dDepth <= worst) ? dDepth : worst;
				// (the control: the level with the shares as they were, as a corner that knew nothing of shut sides would read it)
				controlApart += (ranLevel && fabsf(gotLevel["o0"][0] - levelBefore) > 0.05f) ? 1 : 0;

				// A PICTURE OF ONE NUMBER reads b and a as 1: with c3.z 0 the corner reads every place open, the shares as they were
				std::map<std::string, ListingNumbers> off = settings;

				off["c3"] = ListingNumbers{ plusX ? 1.0f : 0.0f, plusZ ? 1.0f : 0.0f, 0.0f, 0.0f };

				bool const ranOff = ShaderListing_Run(levelCode, off, pictures(places, 1.0f), &gotOff, &why);

				offApart += (!ranOff || !(fabsf(gotOff["o0"][0] - levelBefore) <= 0.05f)) ? 1 : 0;
			}

			Check(openApart == 0 && weightsApart == 0, "the open shares and the weights at " + Num((double)kCorners, 0) + " corners: " + Num((double)openApart, 0) + " and "
				+ Num((double)weightsApart, 0) + " apart from the processor's twin (water_corner_places.h)");
			Check(levelApart == 0 && depthApart == 0 && hardApart == 0, "the level and the depth by names with those weights: " + Num((double)levelApart, 0) + " and " + Num((double)depthApart, 0)
				+ " apart from the processor's sums, " + Num((double)hardApart, 0) + " on a card where a none spreads (the most " + Num(worst, 4) + " mm)");
			Check(offApart == 0, "a read picture of one number (b and a read as 1) with the sides not carried: every corner as it was (" + Num((double)offApart, 0) + " apart)");
			Check(shutSeen > kCorners / 2 && controlApart > 0, "(" + Num((double)shutSeen, 0) + " of those corners have a side shut; and the row can fail: against the shares as they were, "
				+ Num((double)controlApart, 0) + " levels differ)");

			// A DOOR SHUT ON A FLOODED YARD: the corner's own place deep, its x place across the shut door dry, both on one floor; the corner a third of a cell toward it
			{
				std::map<int, ShutPlace> places;
				ShutPlace yard = {}, room = {};
				std::map<std::string, ListingNumbers> settings, shut, open;
				std::string why;

				yard.cell = AvPxLevelCell{ 0.0f, 400.0f, 1000.0f, true, 1.0f, false, 0.0f, 0.0f };
				room.cell = AvPxLevelCell{ 0.0f, 0.0f, 1000.0f, true, 1.0f, false, 0.0f, 0.0f };
				yard.sides.sidesX = AvPxCorner_PackShut(1.0f, 0.0f);   // its +x side: the door, shut
				room.sides.sidesX = AvPxCorner_PackShut(0.0f, 1.0f);   // and the same door from the room: its -x side
				places[0 * 1024 + 4] = yard;
				places[0 * 1024 + 5] = room;
				settings["c0"] = ListingNumbers{ 4.0f, 5.0f, 4.0f, 4.0f };
				settings["c1"] = ListingNumbers{ 1.0f / 3.0f, 0.0f, 1000.0f, kAvPxLevelPoolUnder };
				settings["c2"] = ListingNumbers{ 1.0f / (float)kAcross, 1.0f / (float)kRows, 0.0f, 0.0f };
				settings["c3"] = ListingNumbers{ 1.0f, 1.0f, 1.0f, 0.0f };

				bool const ranShut = ShaderListing_Run(levelCode, settings, pictures(places, 0.0f), &shut, &why);

				places[0 * 1024 + 4].sides.sidesX = 0.0f;
				places[0 * 1024 + 5].sides.sidesX = 0.0f;

				bool const ranOpen = ShaderListing_Run(levelCode, settings, pictures(places, 0.0f), &open, &why);

				Check(ranShut && fabsf(shut["o0"][2] - 400.0f) <= 0.05f && fabsf(shut["o0"][0] - 600.0f) <= 0.05f,
					"the door shut: the corner by it shows the yard's own water, 400 mm, its top at the yard's level (600), standing against the door (got "
					+ Num(ranShut ? shut["o0"][2] : -1.0f, 2) + " mm, top " + Num(ranShut ? shut["o0"][0] : -1.0f, 2) + ")");
				Check(ranOpen && shut["o0"][2] - open["o0"][2] > 100.0f, "the door open: the same corner blends the dry room's place, less water at the door (got " + Num(ranOpen ? open["o0"][2] : -1.0f, 2) + " mm)");
			}
		}
	}

	printf("the read pass's packing of how shut each side is (waterShut.fxh), held to water_corner_places.h\n");
	{
		// c0: the four sides' widths now (+x, -x, +z, -z); c1: their widths with nothing moving. o0: the two packed numbers, and each side's shut number
		static char const *const packText =
			"#include \"waterShut.fxh\"\n"
			"float4 Now : register(c0);\n"
			"float4 Away : register(c1);\n"
			"float4 ps_main() : COLOR0\n"
			"{\n"
			"    float2 packed = WaterSidesShutPacked(Now, Away);\n"
			"    return float4(packed, WaterShutOfSide(packed.x, 1.0f), WaterShutOfSide(packed.y, 0.0f));\n"
			"}\n";
		ShaderListing packCode;
		bool const havePack = CompiledListing(packText, "ps_main", "ps_3_0", &packCode);

		Check(havePack, "the game's compiler makes the read pass's packing");

		if (havePack)
		{
			int apart = 0, oneStep = 0, shutSeen = 0;
			ListingSample const noPictures = [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 0.0f; };

			for (int k = 0; k < 2000; k++)
			{
				float away[4], now[4];

				for (int i = 0; i < 4; i++)
				{
					float const kind = Chance();

					away[i] = kind < 0.15f ? 0.0f : (kind < 0.5f ? 1.0f : (kind < 0.75f ? 2.0f / 3.0f : 1.0f / 3.0f));
					now[i] = Chance() < 0.5f ? away[i] : away[i] * (Chance() < 0.3f ? 0.0f : Chance());
				}

				AvPxCornerShut const twin = AvPxCorner_SidesShutOfWidths(now, away);
				std::map<std::string, ListingNumbers> settings, got;
				std::string why;

				settings["c0"] = ListingNumbers{ now[0], now[1], now[2], now[3] };
				settings["c1"] = ListingNumbers{ away[0], away[1], away[2], away[3] };

				bool const ran = ShaderListing_Run(packCode, settings, noPictures, &got, &why);
				float const dx = ran ? fabsf(got["oC0"][0] - twin.sidesX) : 1.0e9f, dz = ran ? fabsf(got["oC0"][1] - twin.sidesZ) : 1.0e9f;

				// (a shut share that lands on a step's half can round either way between the two compilers' divisions: one step, said apart)
				bool const same = dx == 0.0f && dz == 0.0f, byAStep = (dx == 0.0f || dx == 1.0f || dx == kAvPxCornerShutPack) && (dz == 0.0f || dz == 1.0f || dz == kAvPxCornerShutPack);

				apart += same ? 0 : (byAStep ? 0 : 1);
				oneStep += (!same && byAStep) ? 1 : 0;
				shutSeen += (twin.sidesX != 0.0f || twin.sidesZ != 0.0f) ? 1 : 0;
			}

			Check(apart == 0 && oneStep <= 20 && shutSeen > 2000 / 4, "the two packed numbers at 2000 places: " + Num((double)apart, 0) + " apart from the processor's twin, " + Num((double)oneStep, 0)
				+ " a step apart on a half (" + Num((double)shutSeen, 0) + " of them have a side shut)");
		}
	}

	printf("the one water surface's pixels: a number from the corner that is none\n");
	{
		// waterSurface.psh takes the water's depth and its flow from the corner (its last input, TEXCOORD5: x the depth, y and z the flow). The corner read them
		// off card pictures that nothing reads back, so a number that is none there reaches the pixel. Each is taken only inside the range a real one can lie in,
		// by a real pick: fed a none in each of the three in turn, on any other settings and pictures, the pixel must write numbers on both readings of a card
		ShaderListing pixels;
		bool const listed = FileListing("waterSurface.psh", "ps_main", "ps_3_0", &pixels);
		int inputs = 0, last = -1;

		for (ListingOp const &op : pixels.ops)
		{
			for (ListingOperand const &from : op.src)
			{
				if (from.reg.size() == 2 && from.reg[0] == 'v' && from.reg[1] >= '0' && from.reg[1] <= '9')
				{
					inputs |= 1 << (from.reg[1] - '0');
					last = from.reg[1] - '0' > last ? from.reg[1] - '0' : last;
				}
			}
		}

		// (its inputs are TEXCOORD0, 1, 2, 3 and 5, in that order: the corner's numbers are the last register, v4. A shader that grew or lost an input fails here,
		// so the none below is never fed to another number by mistake)
		Check(listed && inputs == 31 && last == 4, "the surface's pixel shader reads five inputs, the corner's water the last (v4)");

		if (listed && last == 4)
		{
			// (the fourth: the water standing at the corner as it was lifted, TEXCOORD3, the register before: v3)
			static char const *const which[4] = { "its depth", "its flow along x", "its flow along z", "the water the corner stands at" };

			for (int number = 0; number < 4; number++)
			{
				int const kTries = 200;
				int byThePlain = 0, withNothing = 0;
				int const harder = NoneOnAHarderCard(pixels, kTries, &byThePlain, &withNothing, [number](int, std::map<std::string, ListingNumbers> &settings)
				{
					settings[number < 3 ? "v4" : "v3"][number < 3 ? (size_t)number : 0u] = std::numeric_limits<float>::quiet_NaN();
				});

				Check(harder == 0 && byThePlain == 0, std::string("a none for ") + which[number] + ", " + Num((double)kTries, 0) + " tries of any other settings and pictures: a number that is none is written in "
					+ Num((double)harder, 0) + " by the harder reading and in " + Num((double)byThePlain, 0) + " by the plain one");
			}

			// THE CONTROL: a pixel shader that takes the corner's numbers with no guard writes the none straight out, so the rows above can fail. (It takes that one
			// input alone, so its register is v0: the compiler numbers only the inputs a shader uses)
			static char const *const kNoGuard =
				"float4 ps_main(float4 water : TEXCOORD5) : COLOR0\n"
				"{\n"
				"    return float4(water.x, water.y, water.z, 1.0f);\n"
				"}\n";
			ShaderListing noGuard;
			int byThePlain = 0, withNothing = 0;
			bool const made = CompiledListing(kNoGuard, "ps_main", "ps_3_0", &noGuard);
			int const harder = made ? NoneOnAHarderCard(noGuard, 50, &byThePlain, &withNothing, [](int, std::map<std::string, ListingNumbers> &settings)
			{
				settings["v0"][0] = std::numeric_limits<float>::quiet_NaN();
			}) : 0;

			Check(made && byThePlain == 50, "and the row can fail: a shader that takes the same number with no guard writes a none in " + Num((double)byThePlain, 0) + " of 50 tries (the harder reading alone: "
				+ Num((double)harder, 0) + ")");
		}
	}

	printf("the movers' slice: the line shares a foot closes, by the game compiler's own code, against water_movers.h's sums\n");
	{
		static char const *const moversWrapper =
			"#include \"waterMovers.fxh\"\n"
			"float4 Foot : register(c0);\n"
			"float4 Heights : register(c1);\n"
			"float4 Ways : register(c2);\n"
			"float4 Span : register(c3);\n"
			"float4 ps_main() : COLOR0\n"
			"{\n"
			"    return MoversLineShares(Foot, Heights.xy, Ways.xy, Ways.zw, Heights.z, Span.x, Span.y);\n"
			"}\n";
		ShaderListing code;
		bool const have = CompiledListing(moversWrapper, "ps_main", "ps_3_0", &code);
		ListingSample const noPictures = [](int, float, float, float out[4]) { out[0] = out[1] = out[2] = out[3] = 0.0f; };

		Check(have, "the movers' line shares as a pixel shader: compiled, listed, and every instruction is one this test runs (" + Num((double)code.ops.size(), 0) + " instructions)");

		if (have)
		{
			int const kPlaces = 400;
			int apart = 0, wrongApart = 0, ran = 0, closing = 0;
			std::string first;

			for (int k = 0; k < kPlaces; k++)
			{
				// a place far from the level's origin, its partner toward +x or +z, and a door's foot across or aslant their way, its ends kept a millimetre or
				// more off every line and both middles (where 32-bit numbers and 64-bit ones may decide a touch apart)
				bool const alongX = Chance() < 0.5f;
				double const ax = 1000.0 * (double)(int)(300.0f * Chance()) - 150000.0 + 500.0, az = 1000.0 * (double)(int)(300.0f * Chance()) - 150000.0 + 500.0;
				double const bx = ax + (alongX ? 1000.0 : 0.0), bz = az + (alongX ? 0.0 : 1000.0);
				AvPxMoverFoot foot;
				bool fine = false;

				for (int tries = 0; tries < 20 && !fine; tries++)
				{
					double const along = -100.0 + 1200.0 * Chance(), from = -600.0 + 1200.0 * Chance(), to = -600.0 + 1200.0 * Chance(), lean = Chance() < 0.7f ? 0.0 : 400.0 * Chance() - 200.0;
					double const u0 = along, u1 = along + lean, v0 = from, v1 = to;   // (along the way, and across it)
					auto offLines = [](double v) { for (double line : { -375.0, -125.0, 125.0, 375.0 }) { if (fabs(v - line) < 1.0) { return false; } } return true; };

					fine = offLines(v0) && offLines(v1) && fabs(u0) > 1.0 && fabs(u1) > 1.0 && fabs(u0 - 1000.0) > 1.0 && fabs(u1 - 1000.0) > 1.0 && fabs(v1 - v0) > 1.0;
					foot.x0 = alongX ? ax + u0 : ax - v0;
					foot.z0 = alongX ? az + v0 : az + u0;
					foot.x1 = alongX ? ax + u1 : ax - v1;
					foot.z1 = alongX ? az + v1 : az + u1;
				}

				if (!fine)
				{
					continue;
				}

				double const floorY = -2000.0 + 4000.0 * Chance(), depth = Chance() < 0.2f ? 0.0 : 1500.0 * Chance(), waterTop = floorY - depth;
				foot.bottom = floorY + 300.0 - 1500.0 * Chance();
				foot.top = foot.bottom - 100.0 - 2500.0 * Chance();

				double sums[kAvPxMoverLines];
				AvPxMovers_LineShares(foot, ax, az, bx, bz, 1000.0, floorY, waterTop, sums);

				// (the wrong scene: the same foot 300 mm along the way, which crosses other lines or none)
				AvPxMoverFoot moved = foot;
				moved.x0 += alongX ? 300.0 : 0.0;
				moved.x1 += alongX ? 300.0 : 0.0;
				moved.z0 += alongX ? 0.0 : 300.0;
				moved.z1 += alongX ? 0.0 : 300.0;
				double wrong[kAvPxMoverLines];
				AvPxMovers_LineShares(moved, ax, az, bx, bz, 1000.0, floorY, waterTop, wrong);

				std::map<std::string, ListingNumbers> settings, registers;
				std::string why;

				settings["c0"] = ListingNumbers{ (float)foot.x0, (float)foot.z0, (float)foot.x1, (float)foot.z1 };
				settings["c1"] = ListingNumbers{ (float)foot.top, (float)foot.bottom, 1000.0f, 0.0f };
				settings["c2"] = ListingNumbers{ (float)ax, (float)az, (float)bx, (float)bz };
				settings["c3"] = ListingNumbers{ (float)floorY, (float)waterTop, 0.0f, 0.0f };

				if (!ShaderListing_Run(code, settings, noPictures, &registers, &why, true, true))
				{
					apart++;
					first = first.empty() ? "a run refused: " + why : first;
					continue;
				}

				ran++;
				bool isApart = false, wrongDiffers = false, closes = false;

				for (int i = 0; i < kAvPxMoverLines; i++)
				{
					float const got = registers["oC0"][i];
					isApart = isApart || !(fabs((double)got - sums[i]) <= 1e-3);
					wrongDiffers = wrongDiffers || !(fabs((double)got - wrong[i]) <= 1e-3);
					closes = closes || sums[i] > 0.0;
				}

				closing += closes ? 1 : 0;
				wrongApart += wrongDiffers ? 1 : 0;

				if (isApart)
				{
					apart++;
					first = first.empty() ? "at " + Num(ax, 0) + " " + Num(az, 0) + (alongX ? " toward +x" : " toward +z") + ": the code " + Num(registers["oC0"][0], 3) + " " + Num(registers["oC0"][1], 3)
						+ " " + Num(registers["oC0"][2], 3) + " " + Num(registers["oC0"][3], 3) + ", the sums " + Num(sums[0], 3) + " " + Num(sums[1], 3) + " " + Num(sums[2], 3) + " " + Num(sums[3], 3) : first;
				}
			}

			Check(ran >= kPlaces * 9 / 10 && apart == 0 && closing > kPlaces / 10, "at " + Num((double)ran, 0) + " places far from the origin, a door's foot across or aslant the way toward +x or +z, its face "
				"at any height over any water: the code's four shares are the sums', within a thousandth (" + Num((double)closing, 0) + " of them close a line)" + (first.empty() ? std::string() : "; first apart " + first));
			Check(wrongApart > kPlaces / 10, "and the row can fail: the sums of the same foot moved 300 mm along the way differ from the code at " + Num((double)wrongApart, 0) + " places");

			// a foot that is no number reads every line wholly closed, under both readings of what a card does with one
			std::map<std::string, ListingNumbers> settings, plain, hard;
			std::string why;
			float const noNumber = std::numeric_limits<float>::quiet_NaN();

			settings["c0"] = ListingNumbers{ noNumber, 500.0f, 1000.0f, 1500.0f };
			settings["c1"] = ListingNumbers{ -2000.0f, 0.0f, 1000.0f, 0.0f };
			settings["c2"] = ListingNumbers{ 500.0f, 500.0f, 1500.0f, 500.0f };
			settings["c3"] = ListingNumbers{ 0.0f, -300.0f, 0.0f, 0.0f };
			bool const both = ShaderListing_Run(code, settings, noPictures, &plain, &why) && ShaderListing_Run(code, settings, noPictures, &hard, &why, true, true);
			Check(both && plain["oC0"][0] == 1.0f && plain["oC0"][3] == 1.0f && hard["oC0"][0] == 1.0f && hard["oC0"][1] == 1.0f && hard["oC0"][2] == 1.0f && hard["oC0"][3] == 1.0f,
				"a foot with a number that is none: every line wholly closed, by the plain reading and the harder one");
		}
	}

	printf("the movers' slice pass and the widths pass, by the game compiler's own code, against water_movers.h's sums\n");
	{
		// A SMALL TALL MAP: 4 places across, two sheets of 4 rows with the empty row between (rows 0 to 3, 4 empty, 5 to 8), far from the level's origin, a
		// place 1000 mm. Every number of every picture comes from the try, the picture, the texel and the place in it, so a failing try can be found again
		ShaderListing movers, widths;
		bool const haveMovers = CompiledListing("#include \"snowCardMovers.psh\"\n", "ps_main", "ps_3_0", &movers);
		bool const haveWidths = CompiledListing("#include \"snowCardWidths.psh\"\n", "ps_main", "ps_3_0", &widths);
		float const across = (float)kAvPxTallNameAcross;
		double const originX = -150000.0, originZ = 230000.0, cellMm = 1000.0;
		int const kRows = 9, kAcross = 4, kSheetRows = 5;
		float const noNumber = std::numeric_limits<float>::quiet_NaN();
		auto const Of = [](int t, int picture, int x, int row, int k) { unsigned h = (unsigned)(t * 7919 + picture * 104729 + x * 1299709 + row * 15485863 + k * 32452843) * 2654435761u; return (float)((h >> 8) & 0xFFFFu) / 65536.0f; };
		auto const NameOf = [across](int x, int row) { return (float)row * across + (float)x; };
		auto const MiddleOf = [&](int x, int row, double *wx, double *wz) { *wx = originX + ((double)x + 0.5) * cellMm; *wz = originZ + ((double)(row % kSheetRows) + 0.5) * cellMm; };

		Check(haveMovers && haveWidths, "the movers' slice pass and the widths pass compile, list, and every instruction is one this test runs (" + Num((double)movers.ops.size(), 0) + " and " + Num((double)widths.ops.size(), 0) + " instructions)");
		Check(haveMovers && movers.sizes["c64"] == 2 * kAvPxMoversFeetABatch, "the slice pass takes " + Num((double)movers.sizes["c64"], 0) + " registers of feet from c64: two for each of water_movers.h's kAvPxMoversFeetABatch ("
			+ Num((double)kAvPxMoversFeetABatch, 0) + "), which the card sends a draw");

		// THE TABLE OF NEIGHBOURS of a try: each place paired with the one beside it toward +x and toward +z on its sheet, now and then across to the other
		// sheet, a slot now and then a fall of its own or none, and (untrusted) now and then a slot that names a place which does not name it back: a table the
		// game never makes (one way is a fall of its own), so a hostile one
		auto const TableOf = [&](int t, bool untrusted, std::vector<ListingNumbers> *table)
		{
			table->assign((size_t)(kAcross * kRows), ListingNumbers{ -1.0f, -1.0f, -1.0f, -1.0f });

			for (int row = 0; row < kRows; row++)
			{
				for (int x = 0; x < kAcross && row != 4; x++)
				{
					ListingNumbers &me = (*table)[(size_t)(row * kAcross + x)];

					if (x + 1 < kAcross && Of(t, 9, x, row, 0) < 0.85f)
					{
						me[0] = NameOf(x + 1, row);
						(*table)[(size_t)(row * kAcross + x + 1)][1] = NameOf(x, row);
					}

					if (row % kSheetRows + 1 < 4 && Of(t, 9, x, row, 2) < 0.85f)
					{
						me[2] = NameOf(x, row + 1);
						(*table)[(size_t)((row + 1) * kAcross + x)][3] = NameOf(x, row);
					}
				}
			}

			// (across the sheets: a place with no partner toward +x pairs with the place beside it on the other sheet, when that one has none toward -x)
			for (int row = 0; row < kRows; row++)
			{
				for (int x = 0; x + 1 < kAcross && row != 4; x++)
				{
					int const otherRow = (row + kSheetRows) % (2 * kSheetRows);
					ListingNumbers &me = (*table)[(size_t)(row * kAcross + x)];

					if (otherRow < kRows && otherRow != 4 && me[0] < 0.0f && (*table)[(size_t)(otherRow * kAcross + x + 1)][1] < 0.0f && Of(t, 9, x, row, 1) < 0.6f)
					{
						me[0] = NameOf(x + 1, otherRow);
						(*table)[(size_t)(otherRow * kAcross + x + 1)][1] = NameOf(x, row);
					}
				}
			}

			for (int row = 0; row < kRows; row++)
			{
				for (int x = 0; x < kAcross && row != 4; x++)
				{
					ListingNumbers &me = (*table)[(size_t)(row * kAcross + x)];
					int const k = (int)(Of(t, 10, x, row, 0) * 4.0f) & 3;
					float const roll = Of(t, 10, x, row, 1);

					if (roll < 0.06f)
					{
						// a fall of its own: the partner it had on that side, if any, no longer names it (the game makes a pair both ways or not at all)
						if (me[(size_t)k] >= 0.0f)
						{
							int const was = (int)me[(size_t)k];
							(*table)[(size_t)((was / 1024) * kAcross + was % 1024)][(size_t)(k ^ 1)] = -1.0f;
						}

						me[(size_t)k] = -(NameOf((x + 2) % kAcross, (row + 1) % 4) + 2.0f);
					}
					else if (roll < 0.12f && untrusted)
					{
						me[(size_t)k] = NameOf((x + 3) % kAcross, (row + 2) % 4);   // a name that is not named back (or, by chance, is)
					}
				}
			}
		};

		// ---- THE SLICE PASS ----
		// For a place and one side: what water_movers.h's sums say the pass writes. kept: the batch before's lines as read (a bad number closes its line);
		// over it the largest of each line any of the batch's feet closes within the pair's span. A place with no partner on that side keeps what it had,
		// an empty row's cell has nothing
		auto const LineRead = [](float v) { return (IsRealNumber((double)v) && v >= 0.0f && v <= 1.0f) ? (double)v : 1.0; };
		int tries = 0, apart = 0, wrongApart = 0, closing = 0, keptOnly = 0;
		std::string first;

		for (int t = 0; haveMovers && t < 360; t++)
		{
			std::vector<ListingNumbers> table;
			TableOf(t, true, &table);

			int const x = t % kAcross, row = (t / kAcross) % kRows;
			bool const alongZ = (t / 36) % 2 == 1, firstBatch = (t / 72) % 2 == 0;
			int const count = (t * 7 + t / 9) % (kAvPxMoversFeetABatch + 1);
			ListingNumbers const slots = table[(size_t)(row * kAcross + x)];
			float const slot = alongZ ? slots[2] : slots[0];
			bool const paired = row != 4 && slot >= 0.0f;
			int const otherX = paired ? (int)slot % 1024 : x, otherRow = paired ? (int)slot / 1024 : row;
			double ax, az, bx, bz;
			MiddleOf(x, row, &ax, &az);
			MiddleOf(otherX, otherRow, &bx, &bz);

			ListingSample const pictures = [&](int sampler, float u, float v, float out[4])
			{
				int const px = (int)floorf(u * (float)kAcross), prow = (int)floorf(v * (float)kRows);
				bool const empty = prow == 4 || px < 0 || px >= kAcross || prow < 0 || prow >= kRows;

				out[0] = out[1] = out[2] = out[3] = 0.0f;

				if (sampler == 0) { out[0] = (empty || Of(t, 0, px, prow, 0) < 0.3f) ? 0.0f : floorf(1500.0f * Of(t, 0, px, prow, 1)); }                    // the water, mm
				if (sampler == 1) { out[0] = empty ? 0.0f : 1.0f; out[1] = 1.0f; out[2] = empty ? -1.0f : 2000.0f; out[3] = floorf(-2000.0f + 4000.0f * Of(t, 1, px, prow, 0)); }   // the cells
				if (sampler == 2 && !empty) { for (int k = 0; k < 4; k++) { out[k] = table[(size_t)(prow * kAcross + px)][(size_t)k]; } }                    // the table
				if (sampler == 3)   // the batch before's slice: shares, now and then a bad one
				{
					for (int k = 0; k < 4; k++)
					{
						float const roll = Of(t, 3, px, prow, k);
						out[k] = roll < 0.05f ? noNumber : (roll < 0.1f ? 1.5f : (roll < 0.4f ? 0.0f : floorf(64.0f * Of(t, 3, px, prow, k + 4)) / 64.0f));
					}
				}
			};

			// the feet: each across or aslant this pair's way, its ends kept a millimetre or more off every line and both middles (where 32-bit numbers and
			// 64-bit ones may decide a touch apart); every third one moved 5 m to one side, where it closes nothing and the pass skips its sums
			AvPxMoverFoot feet[kAvPxMoversFeetABatch];
			double const wayX = bx - ax, wayZ = bz - az, wayLength = sqrt(wayX * wayX + wayZ * wayZ);
			double const alongUnitX = wayLength > 0.0 ? wayX / wayLength : 1.0, alongUnitZ = wayLength > 0.0 ? wayZ / wayLength : 0.0;
			double const leftX = -alongUnitZ, leftZ = alongUnitX;   // (the left of the way, as water_movers.h counts its lines)

			for (int i = 0; i < kAvPxMoversFeetABatch; i++)
			{
				bool fine = false;

				for (int g = 0; g < 40 && !fine; g++)
				{
					double const along = -100.0 + (wayLength + 200.0) * Chance(), from = -600.0 + 1200.0 * Chance(), to = -600.0 + 1200.0 * Chance(), lean = Chance() < 0.7f ? 0.0 : 400.0 * Chance() - 200.0;
					double const u0 = along, u1 = along + lean, v0 = from, v1 = to, aside = i % 3 == 2 ? 5000.0 : 0.0;
					auto offLines = [](double v) { for (double line : { -375.0, -125.0, 125.0, 375.0 }) { if (fabs(v - line) < 1.0) { return false; } } return true; };

					fine = offLines(v0) && offLines(v1) && fabs(u0) > 1.0 && fabs(u1) > 1.0 && fabs(u0 - wayLength) > 1.0 && fabs(u1 - wayLength) > 1.0 && fabs(v1 - v0) > 1.0;
					feet[i].x0 = ax + u0 * alongUnitX + (v0 + aside) * leftX;
					feet[i].z0 = az + u0 * alongUnitZ + (v0 + aside) * leftZ;
					feet[i].x1 = ax + u1 * alongUnitX + (v1 + aside) * leftX;
					feet[i].z1 = az + u1 * alongUnitZ + (v1 + aside) * leftZ;
				}

				feet[i].bottom = floor(1000.0 - 3000.0 * Chance());
				feet[i].top = feet[i].bottom - floor(100.0 + 2500.0 * Chance());
			}

			// what the sums say
			float pictureNumbers[4][4];
			for (int s = 0; s < 4; s++) { pictures(s, ((float)x + 0.5f) / (float)kAcross, ((float)row + 0.5f) / (float)kRows, pictureNumbers[s]); }
			float theirs[2][4];
			pictures(0, ((float)otherX + 0.5f) / (float)kAcross, ((float)otherRow + 0.5f) / (float)kRows, theirs[0]);
			pictures(1, ((float)otherX + 0.5f) / (float)kAcross, ((float)otherRow + 0.5f) / (float)kRows, theirs[1]);

			double kept[kAvPxMoverLines], should[kAvPxMoverLines], wrong[kAvPxMoverLines];
			for (int k = 0; k < kAvPxMoverLines; k++) { kept[k] = firstBatch ? 0.0 : LineRead(pictureNumbers[3][k]); should[k] = kept[k]; wrong[k] = kept[k]; }

			double floorY, waterTopY;
			AvPxMovers_PairSpan(pictureNumbers[1][3], pictureNumbers[1][3] - pictureNumbers[0][0], theirs[1][3], theirs[1][3] - theirs[0][0], &floorY, &waterTopY);

			for (int i = 0; paired && i < count; i++)
			{
				double one[kAvPxMoverLines], otherSide[kAvPxMoverLines];
				AvPxMovers_LineShares(feet[i], ax, az, bx, bz, cellMm, floorY, waterTopY, one);
				// (the wrong scene: the same feet against the pair of the other side, toward +z for +x and the other way)
				AvPxMovers_LineShares(feet[i], ax, az, ax + (alongZ ? cellMm : 0.0), az + (alongZ ? 0.0 : cellMm), cellMm, floorY, waterTopY, otherSide);

				for (int k = 0; k < kAvPxMoverLines; k++) { should[k] = one[k] > should[k] ? one[k] : should[k]; wrong[k] = otherSide[k] > wrong[k] ? otherSide[k] : wrong[k]; }
			}

			if (row == 4) { for (int k = 0; k < kAvPxMoverLines; k++) { should[k] = 0.0; } }

			for (int hard = 0; hard < 2; hard++)
			{
				std::map<std::string, ListingNumbers> settings, registers;
				std::string why;

				settings["c0"] = ListingNumbers{ (float)kAcross, 4.0f, 1.0f / (float)kAcross, 0.25f };
				settings["c60"] = ListingNumbers{ (float)kSheetRows, 2.0f, (float)kRows, 1.0f / (float)kRows };
				settings["c1"] = ListingNumbers{ alongZ ? 1.0f : 0.0f, firstBatch ? 1.0f : 0.0f, (float)count, (float)cellMm };
				settings["c2"] = ListingNumbers{ (float)originX, (float)originZ, 0.0f, 0.0f };
				settings["vPos"] = ListingNumbers{ (float)x + 0.5f, (float)row + 0.5f, 0.0f, 0.0f };

				for (int i = 0; i < kAvPxMoversFeetABatch; i++)
				{
					settings["c" + std::to_string(64 + 2 * i)] = ListingNumbers{ (float)feet[i].x0, (float)feet[i].z0, (float)feet[i].x1, (float)feet[i].z1 };
					settings["c" + std::to_string(65 + 2 * i)] = ListingNumbers{ (float)feet[i].top, (float)feet[i].bottom, 0.0f, 0.0f };
				}

				tries++;

				if (!ShaderListing_Run(movers, settings, pictures, &registers, &why, hard == 1, hard == 1))
				{
					apart++;
					first = first.empty() ? "a run refused: " + why : first;
					continue;
				}

				bool isApart = false, wrongDiffers = false, closes = false;

				for (int k = 0; k < kAvPxMoverLines; k++)
				{
					float const got = registers["oC0"][(size_t)k];
					isApart = isApart || !(fabs((double)got - should[k]) <= 1e-3);
					wrongDiffers = wrongDiffers || !(fabs((double)got - wrong[k]) <= 1e-3);
					closes = closes || should[k] > kept[k];
				}

				apart += isApart ? 1 : 0;
				wrongApart += wrongDiffers ? 1 : 0;
				closing += closes ? 1 : 0;
				keptOnly += (!paired && row != 4) ? 1 : 0;

				if (isApart && first.empty())
				{
					first = "try " + Num((double)t, 0) + (hard ? " (hard)" : "") + " at " + Num((double)x, 0) + " " + Num((double)row, 0) + (alongZ ? " +z" : " +x") + ", " + Num((double)count, 0) + " feet: the code "
						+ Num(registers["oC0"][0], 3) + " " + Num(registers["oC0"][1], 3) + " " + Num(registers["oC0"][2], 3) + " " + Num(registers["oC0"][3], 3) + ", the sums " + Num(should[0], 3) + " " + Num(should[1], 3) + " "
						+ Num(should[2], 3) + " " + Num(should[3], 3);
				}
			}
		}

		Check(haveMovers && tries == 720 && apart == 0 && closing > 100 && keptOnly > 20, Num((double)tries, 0) + " places and sides, both readings, any water, any batch before, 0 to " + Num((double)kAvPxMoversFeetABatch, 0)
			+ " feet near and 5 m off: the pass writes the sums' four lines within a thousandth (" + Num((double)closing, 0) + " closed a line, " + Num((double)keptOnly, 0) + " had no partner and kept their own)"
			+ (first.empty() ? std::string() : "; first apart " + first));
		Check(haveMovers && wrongApart > 100, "and the row can fail: the same feet against the place's other side differ from the code at " + Num((double)wrongApart, 0) + " of them");

		// HOSTILE NUMBERS, at a paired place (0, 0) toward +x with a door across its way: both readings
		if (haveMovers)
		{
			std::vector<ListingNumbers> table((size_t)(kAcross * kRows), ListingNumbers{ -1.0f, -1.0f, -1.0f, -1.0f });
			table[0] = ListingNumbers{ NameOf(1, 0), -1.0f, -1.0f, -1.0f };
			table[1] = ListingNumbers{ -1.0f, NameOf(0, 0), -1.0f, -1.0f };
			float groundHere = -500.0f;
			ListingSample const pictures = [&](int sampler, float u, float v, float out[4])
			{
				int const px = (int)floorf(u * (float)kAcross), prow = (int)floorf(v * (float)kRows);
				out[0] = out[1] = out[2] = out[3] = 0.0f;
				if (sampler == 0) { out[0] = 300.0f; }
				if (sampler == 1) { out[0] = 1.0f; out[1] = 1.0f; out[2] = prow == 4 ? -1.0f : 2000.0f; out[3] = (px == 0 && prow == 0) ? groundHere : -500.0f; }
				if (sampler == 2 && prow >= 0 && prow < kRows && px >= 0 && px < kAcross) { for (int k = 0; k < 4; k++) { out[k] = table[(size_t)(prow * kAcross + px)][(size_t)k]; } }
				if (sampler == 3) { out[0] = 0.25f; out[1] = noNumber; out[2] = 0.0f; out[3] = 0.0f; }
			};
			auto const RunAt = [&](float countSent, float firstSent, bool badFoot, bool doorAway, ListingNumbers *plainOut, ListingNumbers *hardOut)
			{
				std::map<std::string, ListingNumbers> settings, plain, hard;
				std::string why;
				double ax, az;
				MiddleOf(0, 0, &ax, &az);
				settings["c0"] = ListingNumbers{ (float)kAcross, 4.0f, 1.0f / (float)kAcross, 0.25f };
				settings["c60"] = ListingNumbers{ (float)kSheetRows, 2.0f, (float)kRows, 1.0f / (float)kRows };
				settings["c1"] = ListingNumbers{ 0.0f, firstSent, countSent, (float)cellMm };
				settings["c2"] = ListingNumbers{ (float)originX, (float)originZ, 0.0f, 0.0f };
				settings["vPos"] = ListingNumbers{ 0.5f, 0.5f, 0.0f, 0.0f };
				for (int i = 0; i < kAvPxMoversFeetABatch; i++)
				{
					double const aside = doorAway ? 5000.0 : 0.0;   // (a door across the way, half a place on: x from the place's middle + 500, z across it all)
					settings["c" + std::to_string(64 + 2 * i)] = ListingNumbers{ (float)(ax + 500.0), (float)(az - 600.0 + aside), (float)(ax + 500.0), (float)(az + 600.0 + aside) };
					settings["c" + std::to_string(65 + 2 * i)] = ListingNumbers{ -3000.0f, 1000.0f, 0.0f, 0.0f };
				}
				if (badFoot) { settings["c68"] = ListingNumbers{ noNumber, (float)az, (float)(ax + 500.0), (float)(az + 600.0) }; }   // (the third foot)
				bool const ran = ShaderListing_Run(movers, settings, pictures, &plain, &why) && ShaderListing_Run(movers, settings, pictures, &hard, &why, true, true);
				*plainOut = ran ? plain["oC0"] : ListingNumbers{ -9.0f, -9.0f, -9.0f, -9.0f };
				*hardOut = ran ? hard["oC0"] : ListingNumbers{ -9.0f, -9.0f, -9.0f, -9.0f };
			};
			auto const Is = [](ListingNumbers const &got, float x0, float x1, float x2, float x3) { return got[0] == x0 && got[1] == x1 && got[2] == x2 && got[3] == x3; };
			ListingNumbers p, h;

			RunAt(3.0f, 1.0f, false, false, &p, &h);
			Check(Is(p, 1.0f, 1.0f, 1.0f, 1.0f) && Is(h, 1.0f, 1.0f, 1.0f, 1.0f), "a door across the way, floor to over the water, on the first batch: every line wholly closed, both readings");
			RunAt(3.0f, 1.0f, false, true, &p, &h);
			Check(Is(p, 0.0f, 0.0f, 0.0f, 0.0f) && Is(h, 0.0f, 0.0f, 0.0f, 0.0f), "the same door 5 m to one side: nothing closed");
			RunAt(3.0f, 1.0f, true, true, &p, &h);
			Check(Is(p, 1.0f, 1.0f, 1.0f, 1.0f) && Is(h, 1.0f, 1.0f, 1.0f, 1.0f), "the doors 5 m off but the third foot with a number that is none: every line wholly closed (a bad foot shuts, never opens)");
			RunAt(0.0f, 0.0f, false, false, &p, &h);
			Check(Is(p, 0.25f, 1.0f, 0.0f, 0.0f) && Is(h, 0.25f, 1.0f, 0.0f, 0.0f), "no feet in the batch, after a batch before: its lines kept, the one that was no number closed");
			RunAt(noNumber, 0.0f, false, false, &p, &h);
			bool const countNone = Is(p, 0.25f, 1.0f, 0.0f, 0.0f) && Is(h, 0.25f, 1.0f, 0.0f, 0.0f);
			RunAt((float)kAvPxMoversFeetABatch + 1.0f, 0.0f, false, false, &p, &h);
			bool const countOver = Is(p, 0.25f, 1.0f, 0.0f, 0.0f) && Is(h, 0.25f, 1.0f, 0.0f, 0.0f);
			RunAt(-1.0f, 0.0f, false, false, &p, &h);
			bool const countUnder = Is(p, 0.25f, 1.0f, 0.0f, 0.0f) && Is(h, 0.25f, 1.0f, 0.0f, 0.0f);
			Check(countNone && countOver && countUnder, "a count of feet that is no number, one past the batch, or under nothing: no feet read, the batch before's lines kept");
			groundHere = noNumber;
			RunAt(3.0f, 1.0f, false, true, &p, &h);
			bool const groundAway = Is(p, 0.0f, 0.0f, 0.0f, 0.0f) && Is(h, 0.0f, 0.0f, 0.0f, 0.0f);
			RunAt(1.0f, 1.0f, false, false, &p, &h);
			Check(groundAway && Is(p, 1.0f, 1.0f, 1.0f, 1.0f) && Is(h, 1.0f, 1.0f, 1.0f, 1.0f), "a place whose ground is no number: a door by it closes every line, both readings; doors 5 m off close nothing");
		}

		// ---- THE WIDTHS PASS ----
		// each side's width this frame: the table's width (as the flux reads it) times what the movers leave open. +x and +z: this place's own slice; -x and
		// -z: the partner's +x and +z slice when it names this place back, else the side is closed; a slot that is no partner's keeps the table's width
		auto const TableWidth = [](float w) { double const v = (w >= -1.0e30f && w <= 1.0e30f) ? (double)w : 0.0; return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); };
		int places = 0, widthsApart = 0, widthsWrong = 0, narrowed = 0, closedUntrusted = 0, unchangedApart = 0, unchangedPlaces = 0;
		std::string firstWidth;

		for (int t = 0; haveWidths && t < 60; t++)
		{
			bool const noMovers = t % 6 == 5;   // (every sixth try: every slice nothing and a table the game makes, so every width must be the table's own, to the bit)
			std::vector<ListingNumbers> table;
			TableOf(t + 1000, !noMovers, &table);
			ListingSample const pictures = [&](int sampler, float u, float v, float out[4])
			{
				int const px = (int)floorf(u * (float)kAcross), prow = (int)floorf(v * (float)kRows);
				bool const inside = px >= 0 && px < kAcross && prow >= 0 && prow < kRows;

				out[0] = out[1] = out[2] = out[3] = 0.0f;

				for (int k = 0; k < 4 && inside; k++)
				{
					float const roll = Of(t, 20 + sampler, px, prow, k);

					if (sampler == 0) { out[k] = noMovers ? (float)((int)(4.0f * roll)) / 3.0f : (roll < 0.04f ? noNumber : (roll < 0.08f ? 1.5f : (float)((int)(4.0f * Of(t, 30, px, prow, k))) / 3.0f)); }   // the table's widths
					if (sampler == 1 || sampler == 2) { out[k] = noMovers ? 0.0f : (roll < 0.04f ? noNumber : (roll < 0.08f ? -1.0f : (roll < 0.5f ? 0.0f : floorf(64.0f * Of(t, 31, px, prow, k)) / 64.0f))); }   // the slices
					if (sampler == 3) { out[k] = table[(size_t)(prow * kAcross + px)][(size_t)k]; }
				}
			};

			for (int row = 0; row < kRows; row++)
			{
				for (int x = 0; x < kAcross; x++)
				{
					float here[4][4];
					for (int s = 0; s < 4; s++) { pictures(s, ((float)x + 0.5f) / (float)kAcross, ((float)row + 0.5f) / (float)kRows, here[s]); }
					double should[4], wrong[4];

					for (int k = 0; k < 4; k++)
					{
						float const slot = here[3][k];
						bool const partner = slot >= 0.0f;
						double share = 0.0, wrongShare = 0.0;

						if (partner && (k == 0 || k == 2))
						{
							double lines[kAvPxMoverLines] = { here[k == 0 ? 1 : 2][0], here[k == 0 ? 1 : 2][1], here[k == 0 ? 1 : 2][2], here[k == 0 ? 1 : 2][3] };
							share = AvPxMovers_Share(lines);
							wrongShare = share;
						}
						else if (partner)
						{
							int const px = (int)slot % 1024, prow = (int)slot / 1024;
							float there[4][4];
							for (int s = 0; s < 4; s++) { pictures(s, ((float)px + 0.5f) / (float)kAcross, ((float)prow + 0.5f) / (float)kRows, there[s]); }
							bool const namesBack = fabsf(there[3][k == 1 ? 0 : 2] - NameOf(x, row)) <= 0.25f;
							double lines[kAvPxMoverLines] = { there[k == 1 ? 1 : 2][0], there[k == 1 ? 1 : 2][1], there[k == 1 ? 1 : 2][2], there[k == 1 ? 1 : 2][3] };
							double mine[kAvPxMoverLines] = { here[k == 1 ? 1 : 2][0], here[k == 1 ? 1 : 2][1], here[k == 1 ? 1 : 2][2], here[k == 1 ? 1 : 2][3] };
							share = namesBack ? AvPxMovers_Share(lines) : 1.0;
							wrongShare = AvPxMovers_Share(mine);   // (the wrong rule: this place's own +x or +z slice for its -x or -z side)
							closedUntrusted += namesBack ? 0 : 1;
						}

						should[k] = TableWidth(here[0][k]) * (1.0 - share);
						wrong[k] = TableWidth(here[0][k]) * (1.0 - wrongShare);
					}

					for (int hard = 0; hard < 2; hard++)
					{
						std::map<std::string, ListingNumbers> settings, registers;
						std::string why;

						settings["c0"] = ListingNumbers{ (float)kAcross, 4.0f, 1.0f / (float)kAcross, 0.25f };
						settings["c60"] = ListingNumbers{ (float)kSheetRows, 2.0f, (float)kRows, 1.0f / (float)kRows };
						settings["c1"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };
						settings["vPos"] = ListingNumbers{ (float)x + 0.5f, (float)row + 0.5f, 0.0f, 0.0f };
						places++;

						if (!ShaderListing_Run(widths, settings, pictures, &registers, &why, hard == 1, hard == 1))
						{
							widthsApart++;
							firstWidth = firstWidth.empty() ? "a run refused: " + why : firstWidth;
							continue;
						}

						bool isApart = false, wrongDiffers = false, isNarrowed = false, sameAsTable = true;

						for (int k = 0; k < 4; k++)
						{
							float const got = registers["oC0"][(size_t)k];
							isApart = isApart || !(fabs((double)got - should[k]) <= 1e-5);
							wrongDiffers = wrongDiffers || !(fabs((double)got - wrong[k]) <= 1e-5);
							isNarrowed = isNarrowed || should[k] < TableWidth(here[0][k]);
							sameAsTable = sameAsTable && got == here[0][k];
						}

						widthsApart += isApart ? 1 : 0;
						widthsWrong += wrongDiffers ? 1 : 0;
						narrowed += isNarrowed ? 1 : 0;
						unchangedPlaces += noMovers ? 1 : 0;
						unchangedApart += (noMovers && !sameAsTable) ? 1 : 0;

						if (isApart && firstWidth.empty())
						{
							firstWidth = "try " + Num((double)t, 0) + (hard ? " (hard)" : "") + " at " + Num((double)x, 0) + " " + Num((double)row, 0) + ": the code " + Num(registers["oC0"][0], 4) + " " + Num(registers["oC0"][1], 4)
								+ " " + Num(registers["oC0"][2], 4) + " " + Num(registers["oC0"][3], 4) + ", the sums " + Num(should[0], 4) + " " + Num(should[1], 4) + " " + Num(should[2], 4) + " " + Num(should[3], 4);
						}
					}
				}
			}
		}

		Check(haveWidths && places == 4320 && widthsApart == 0 && narrowed > 1000 && closedUntrusted > 50, Num((double)places, 0) + " places, both readings, any table with falls of their own and names not named back, any slices with bad numbers: "
			"each side's width is the table's times what the movers leave open, the -x and -z sides read from the partner (" + Num((double)narrowed, 0) + " narrowed, " + Num((double)closedUntrusted, 0)
			+ " sides closed for a partner that does not name the place back)" + (firstWidth.empty() ? std::string() : "; first apart " + firstWidth));
		Check(haveWidths && unchangedPlaces == 720 && unchangedApart == 0, "where the movers close nothing, every width is the table's own, to the bit, at " + Num((double)unchangedPlaces, 0) + " places");
		Check(haveWidths && widthsWrong > 500, "and the row can fail: reading a -x or -z side from the place's own slice in place of its partner's differs from the code at " + Num((double)widthsWrong, 0) + " places");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
