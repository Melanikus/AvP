// THE SNOW'S SHADERS BY THE GAME COMPILER'S OWN CODE. Written 2026-12-24 for the AvP port (the rain and snow proof of concept).
//
// The game's shaders are compiled by Microsoft's old D3DX, and the files are checked with a newer compiler: the two can make different code of the same
// right source. And a vertex shader has no instruction that picks one of two numbers, so the compiler works both sides of every "this or that" out and
// mixes them by 0 or 1: a side that divides by nothing, or raises a number past what one holds, then spoils the result though it was "not taken".
// So here shaders are compiled BY THAT COMPILER, exactly as the game's are (the same library, the same call, the same settings), the code it made is
// written out as a listing, and the listing is RUN on numbers (tests/shader_listing_run.h):
//   - the runner itself: a number that is none, 1 over nothing, an instruction it does not know;
//   - THE GROUND'S OWN SHADERS, whole: compiled as the game compiles them and run on any settings and pictures under both readings of what a card does
//     with 1 over nothing: no try may write a number that is none under the harder one;
//   - THE FLAKES' VERTEX SHADER: the height fog's sum for a flake far over a low module's top, and a column of flakes that falls straight (no slant).
//
// Like tests/shader_test.cpp this loads D3DX once it is running, from where the build puts it, and must be run from the top of the repository.
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <windows.h>
#include <unknwn.h>
#include <stdio.h>
#include <string.h>

#include <filesystem>
#include <functional>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "shader_listing_run.h"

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
			std::map<std::string, int>::const_iterator const row = code.sizes.find(from.reg);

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
			{ "floodSnowVolume.vsh", "vs_main", "vs_3_0" }, { "floodSnowWall.vsh", "vs_main", "vs_3_0" }, { "floodSnowWater.vsh", "vs_main", "vs_3_0" } };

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

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
