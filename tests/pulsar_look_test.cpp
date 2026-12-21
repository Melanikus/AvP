// The pulsar's look, avpx/shaders/hlsl/pulsarLook.fxh, RUN on a device at the one place where its beams' sums could divide nothing by nothing:
// looking straight at the star's middle, with no beams. Written 2026-12-11 for the AvP port (a review of the game release found it).
//
// WHY IT COULD HAPPEN. PulsarLook is given the beams' size, 0 for none. A pulsar's record (layout 3 of a star system) can say its beams are
// off, and the game then sends 0 (sun_light.cpp); the level editor's Sky Map works out the look without its beams on every pixel of its
// ball (editorPulsarBall.psh). A beam is as wide, at a place, as kJetThin times the size plus kJetWidens times how far along the beam's line
// the place is, and the beam's light falls away with how far off that line the place is, over that width, squared. Looking straight at the
// star's middle, both are 0, and 0 over 0 in IEEE numbers, as some cards make it, is not a number: a step() of the size times it is still
// not a number, so the pixel's colour isn't one either.
//
// WHAT IT PROVES, each from one pixel drawn into a picture of floating-point numbers and read back:
// - a number that isn't one, handed to a shader as it is, comes back as it is (the control of the measure: the picture and the read back
//   keep a "not a number", so a light read as a number below is one);
// - straight at the star's middle WITH its beams, the light is a number, and the disc's middle is lit (the control: the call, the shader
//   and the picture all work);
// - a little off the middle with NO beams, the same (the control: no beams is fine where nothing is 0 over 0);
// - straight at the middle with NO beams: the light is a number, and the disc's middle is lit.
// It also says, without checking it, what this card makes of 0 over 0, and of 0 times that: graphics cards of shader model 3 aren't held
// to the same rules for these, so the last check can pass on one card with the beams' sums unguarded and fail on another.
//
// Needs a device: the test's own hidden window, and a picture of floating-point numbers to draw into. With none, or with no
// avpx/shaders/hlsl/pulsarLook.fxh, it fails, and says so. Run it from the top of the repository, after building the game (the compiler library comes
// from its vcpkg folder).

#include <windows.h>
#include <unknwn.h>
#include <d3d9.h>
#include <stdio.h>
#include <string.h>

#include <cmath>
#include <limits>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

// Where the build puts Microsoft's libraries, for the 32-bit game (as shoulder_lamp_sky_test.cpp loads them): D3DX loads the compiler itself,
// by name, while it's running
// (added 2026-12-21: a 64-bit program cannot load a 32-bit DLL, so the 64-bit test, built by sanitize.ps1 -Platform x64 or tests/build.ps1 -Platform x64, loads the 64-bit D3DX that the same port installs in vcpkg_installed\\x64-windows\\bin)
static char const *const LibraryFolder = sizeof(void *) == 8 ? "vcpkg_installed\\x64-windows\\bin" : "vcpkg_installed\\x86-windows\\bin";
static char const *const CompilerLibrary = "D3DCompiler_43.dll";
static char const *const D3DXLibrary = "D3DX9_43.dll";

// D3DX's answers come in buffers: this is the part of its ID3DXBuffer that's needed, in Microsoft's order
struct CompilerBuffer : public IUnknown
{
	virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
	virtual DWORD STDMETHODCALLTYPE GetBufferSize() = 0;
};

// D3DXCompileShader, the same compiler from text in memory, written out by hand because its header only exists after the game has been built
typedef HRESULT (WINAPI *CompileText)(char const *text, UINT length, void const *macros, void *includes, char const *function, char const *profile,
	DWORD flags, CompilerBuffer **code, CompilerBuffer **messages, IUnknown **constants);

static int checks = 0;
static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checks++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static HMODULE LoadFromBuild(char const *name)
{
	std::string const path = std::filesystem::absolute(std::filesystem::path(LibraryFolder) / name).string();

	return LoadLibraryExA(path.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
}

// The vertex shader: a square over the whole picture, its corners already where they go on it
static char const *const kVertexText =
	"float4 vs_main(float3 place : POSITION) : POSITION\n"
	"{\n"
	"    return float4(place, 1.0f);\n"
	"}\n";

// The registers pulsarLook.fxh reads, declared before its text, as lightSkyPulsar.psh's list declares them; and Case (c8): .x the beams' size,
// .y how far off the star's middle the look is (across its face), .z the star's radius as the look counts it
static char const *const kPixelHead =
	"float4 BodyWay    : register(c1);\n"
	"float4 BodyAcross : register(c2);\n"
	"float4 BodyUp     : register(c3);\n"
	"float4 BodyColour : register(c6);\n"
	"float4 BodyAxis   : register(c7);\n"
	"float4 Case       : register(c8);\n";

// The pixel: the look Case says, where it meets the disc in times its radius, and the pulsar's look there, inside its disc, facing the eye, no
// cells on its face
static char const *const kPixelMain =
	"\nfloat4 ps_main() : COLOR0\n"
	"{\n"
	"    float3 ray        = normalize(BodyWay.xyz + BodyAcross.xyz * Case.y);\n"
	"    float  toward     = dot(ray, BodyWay.xyz);\n"
	"    float2 onDisc     = float2(dot(ray, BodyAcross.xyz), dot(ray, BodyUp.xyz)) / (toward * Case.z);\n"
	"    float  fromMiddle = length(onDisc);\n"
	"    return float4(PulsarLook(ray, toward, onDisc, fromMiddle, 1.0f, 1.0f, 0.0f, Case.x), 1.0f);\n"
	"}\n";

// The control's pixel: Case's x as it is, then 0 over 0 and 0 times 0 over 0 from Case's y, z and w, all 0 (registers, so the compiler can't
// work them out before the card does)
static char const *const kControlText =
	"float4 Case : register(c8);\n"
	"float4 ps_main() : COLOR0\n"
	"{\n"
	"    float nothing = Case.y / Case.z;\n"
	"    return float4(Case.x, nothing, Case.w * nothing, 1.0f);\n"
	"}\n";

// One corner of the square, where it goes on the picture (no more is given: the vertex shader passes it on)
struct Corner
{
	float x, y, z;
};

// One pixel drawn with the pixel shader set and these four numbers in Case, and its red, green and blue read back. False when the device
// didn't draw it or give it back
static bool DrawOne(IDirect3DDevice9 *device, IDirect3DSurface9 *target, IDirect3DSurface9 *readable, float const caseNumbers[4], float rgb[3])
{
	Corner const corners[4] = { { -1.0f, 1.0f, 0.5f }, { 1.0f, 1.0f, 0.5f }, { -1.0f, -1.0f, 0.5f }, { 1.0f, -1.0f, 0.5f } };

	bool worked = SUCCEEDED(device->SetRenderTarget(0, target));
	worked = SUCCEEDED(device->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0)) && worked;
	worked = SUCCEEDED(device->SetPixelShaderConstantF(8, caseNumbers, 1)) && worked;
	worked = SUCCEEDED(device->BeginScene()) && worked;
	worked = SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Corner))) && worked;
	worked = SUCCEEDED(device->EndScene()) && worked;
	worked = SUCCEEDED(device->GetRenderTargetData(target, readable)) && worked;

	D3DLOCKED_RECT locked = {};

	if (!worked || FAILED(readable->LockRect(&locked, NULL, D3DLOCK_READONLY)) || !locked.pBits)
	{
		return false;
	}

	float const *const pixel = (float const *)locked.pBits;

	rgb[0] = pixel[0];
	rgb[1] = pixel[1];
	rgb[2] = pixel[2];
	readable->UnlockRect();
	return true;
}

// Whether all three are numbers (not "not a number", not infinite), and the light at least `least` in each
static bool Lit(float const rgb[3], float least)
{
	return std::isfinite(rgb[0]) && std::isfinite(rgb[1]) && std::isfinite(rgb[2]) && rgb[0] >= least && rgb[1] >= least && rgb[2] >= least;
}

static std::string Said(float const rgb[3])
{
	char text[120];

	snprintf(text, sizeof(text), "(%g, %g, %g)", rgb[0], rgb[1], rgb[2]);
	return text;
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // each line out at once, so a run that stops says how far it got
	puts("The pulsar's look (avpx/shaders/hlsl/pulsarLook.fxh), run on a device straight at the star's middle, with and without its beams");

	// pulsarLook.fxh's own text, as the game's shaders include it
	std::ifstream file("avpx/shaders/hlsl/pulsarLook.fxh", std::ios::binary);
	std::string const look((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	HMODULE const compilerLibrary = LoadFromBuild(CompilerLibrary);
	HMODULE const d3dx = LoadFromBuild(D3DXLibrary);
	CompileText const compile = d3dx ? (CompileText)GetProcAddress(d3dx, "D3DXCompileShader") : nullptr;

	if (look.empty() || !compilerLibrary || !compile)
	{
		printf("  FAILED  no avpx/shaders/hlsl/pulsarLook.fxh, or couldn't load %s from %s: build the game first, and run this from the top of the repository\n",
			D3DXLibrary, LibraryFolder);
		printf("%d checks, %d failed\n", checks + 1, checksFailed + 1);
		return 1;
	}

	HWND const window = CreateWindowExA(0, "STATIC", "pulsar_look_test", WS_POPUP, 0, 0, 4, 4, NULL, NULL, GetModuleHandleA(NULL), NULL);
	IDirect3D9 *const d3d = Direct3DCreate9(D3D_SDK_VERSION);
	IDirect3DDevice9 *device = nullptr;
	D3DPRESENT_PARAMETERS present = {};

	present.Windowed = TRUE;
	present.SwapEffect = D3DSWAPEFFECT_DISCARD;
	present.BackBufferFormat = D3DFMT_UNKNOWN;
	present.BackBufferWidth = 4;
	present.BackBufferHeight = 4;
	present.hDeviceWindow = window;

	if (!window || !d3d || FAILED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &present,
		&device)) || !device)
	{
		printf("  FAILED  no device to run the shader on (a window %s, Direct3D %s)\n", window ? "made" : "NOT made", d3d ? "there" : "NOT there");
		printf("%d checks, %d failed\n", checks + 1, checksFailed + 1);
		return 1;
	}

	// The shaders as the game compiles its own (no flags), for shader model 3, which the sky's and the Sky Map's pulsar shaders are drawn with
	std::string const pixelText = std::string(kPixelHead) + look + kPixelMain;
	CompilerBuffer *vertexCode = nullptr, *pixelCode = nullptr, *controlCode = nullptr, *messages = nullptr;
	IDirect3DVertexShader9 *vertexShader = nullptr;
	IDirect3DPixelShader9 *pixelShader = nullptr, *controlShader = nullptr;
	HRESULT const vertexMade = compile(kVertexText, (UINT)strlen(kVertexText), NULL, NULL, "vs_main", "vs_3_0", 0, &vertexCode, &messages, NULL);

	if (messages)
	{
		printf("    the compiler said: %s\n", (char const *)messages->GetBufferPointer());
		messages->Release();
		messages = nullptr;
	}

	HRESULT const pixelMade = compile(pixelText.c_str(), (UINT)pixelText.size(), NULL, NULL, "ps_main", "ps_3_0", 0, &pixelCode, &messages, NULL);

	if (messages)
	{
		printf("    the compiler said: %s\n", (char const *)messages->GetBufferPointer());
	}

	if (messages)
	{
		messages->Release();
		messages = nullptr;
	}

	HRESULT const controlMade = compile(kControlText, (UINT)strlen(kControlText), NULL, NULL, "ps_main", "ps_3_0", 0, &controlCode, &messages, NULL);

	if (messages)
	{
		printf("    the compiler said: %s\n", (char const *)messages->GetBufferPointer());
	}

	Check(SUCCEEDED(controlMade) && controlCode && SUCCEEDED(device->CreatePixelShader((DWORD const *)controlCode->GetBufferPointer(), &controlShader)) && controlShader,
		"the control's pixel shader compiles (shader model 3, no flags) and the device takes it");
	Check(SUCCEEDED(vertexMade) && vertexCode && SUCCEEDED(device->CreateVertexShader((DWORD const *)vertexCode->GetBufferPointer(), &vertexShader)) && vertexShader &&
		SUCCEEDED(pixelMade) && pixelCode && SUCCEEDED(device->CreatePixelShader((DWORD const *)pixelCode->GetBufferPointer(), &pixelShader)) && pixelShader,
		"avpx/shaders/hlsl/pulsarLook.fxh compiles in a shader model 3 pixel shader (no flags, as the game compiles) and the device takes it");

	// What it draws into: one float for each of red, green, blue and alpha, so a number that isn't one stays what it is; and a copy the
	// processor can read
	D3DDISPLAYMODE mode = {};
	IDirect3DTexture9 *targetTexture = nullptr;
	IDirect3DSurface9 *target = nullptr, *readable = nullptr;
	bool ready = vertexShader && pixelShader && controlShader && SUCCEEDED(d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode)) &&
		SUCCEEDED(d3d->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, mode.Format, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_A32B32G32R32F)) &&
		SUCCEEDED(device->CreateTexture(1, 1, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A32B32G32R32F, D3DPOOL_DEFAULT, &targetTexture, NULL)) && targetTexture &&
		SUCCEEDED(targetTexture->GetSurfaceLevel(0, &target)) && target &&
		SUCCEEDED(device->CreateOffscreenPlainSurface(1, 1, D3DFMT_A32B32G32R32F, D3DPOOL_SYSTEMMEM, &readable, NULL)) && readable;

	if (ready)
	{
		D3DVIEWPORT9 const view = { 0, 0, 1, 1, 0.0f, 1.0f };

		// The pulsar as the sky's pass puts it in the registers: straight ahead (BodyWay), its face across and up, white, drawn at its full
		// brightness (BodyAcross.w 1), and a beam pointing straight up its face (BodyAxis), so the beam's line on the sky runs through its middle
		float const way[4] = { 0.0f, 0.0f, 1.0f, 0.0f };
		float const across[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
		float const up[4] = { 0.0f, 1.0f, 0.0f, 0.0f };
		float const colour[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
		float const axis[4] = { 0.0f, 1.0f, 0.0f, 0.0f };

		ready = SUCCEEDED(device->SetViewport(&view)) && SUCCEEDED(device->SetVertexShader(vertexShader)) &&
			SUCCEEDED(device->SetFVF(D3DFVF_XYZ)) && SUCCEEDED(device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE)) &&
			SUCCEEDED(device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE)) && SUCCEEDED(device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE)) &&
			SUCCEEDED(device->SetPixelShaderConstantF(1, way, 1)) && SUCCEEDED(device->SetPixelShaderConstantF(2, across, 1)) &&
			SUCCEEDED(device->SetPixelShaderConstantF(3, up, 1)) && SUCCEEDED(device->SetPixelShaderConstantF(6, colour, 1)) &&
			SUCCEEDED(device->SetPixelShaderConstantF(7, axis, 1));
	}

	Check(ready, "the device draws it into a picture of floats (A32B32G32R32F), one pixel");

	if (ready)
	{
		// The control: "not a number" in, read back; then this card's 0 over 0, and 0 times it (said, not checked)
		float const notANumber = std::numeric_limits<float>::quiet_NaN();
		float const controlCase[4] = { notANumber, 0.0f, 0.0f, 0.0f };
		float control[3] = {};
		bool const controlDrawn = SUCCEEDED(device->SetPixelShader(controlShader)) && DrawOne(device, target, readable, controlCase, control);

		Check(controlDrawn && std::isnan(control[0]), "a number that isn't one, handed to a shader, comes back as it is (the measure can see one): " + Said(control));

		if (controlDrawn)
		{
			printf("  said  this card's 0 over 0 is %g, and 0 times it %g (not checked: cards of shader model 3 differ)\n", control[1], control[2]);
		}

		// The star's radius as the look counts it: a tenth, so a look a hundredth off its middle is still on its disc
		float const radius = 0.1f;
		float const withBeamsCase[4] = { 1.0f, 0.0f, radius, 0.0f };
		float const offNoBeamsCase[4] = { 0.0f, 0.01f, radius, 0.0f };
		float const middleNoBeamsCase[4] = { 0.0f, 0.0f, radius, 0.0f };
		float withBeams[3] = {}, offNoBeams[3] = {}, middleNoBeams[3] = {};
		bool const drawn = SUCCEEDED(device->SetPixelShader(pixelShader)) && DrawOne(device, target, readable, withBeamsCase, withBeams) &&
			DrawOne(device, target, readable, offNoBeamsCase, offNoBeams) && DrawOne(device, target, readable, middleNoBeamsCase, middleNoBeams);

		Check(drawn, "the shader drew three times and each pixel was read back");

		if (drawn)
		{
			// The disc's middle is lit at its colour times its brightness, 1, and the beams only add
			Check(Lit(withBeams, 0.5f), "straight at the star's middle WITH its beams, the light is a number and the disc is lit: " + Said(withBeams));
			Check(Lit(offNoBeams, 0.5f), "a little off its middle with NO beams, the light is a number and the disc is lit: " + Said(offNoBeams));
			Check(Lit(middleNoBeams, 0.5f), "straight at the star's middle with NO beams, the light is a number and the disc is lit (a beam 0 wide there made 0 over 0): " +
				Said(middleNoBeams));
		}
	}

	if (readable) readable->Release();
	if (target) target->Release();
	if (targetTexture) targetTexture->Release();
	if (controlShader) controlShader->Release();
	if (pixelShader) pixelShader->Release();
	if (vertexShader) vertexShader->Release();
	if (controlCode) controlCode->Release();
	if (pixelCode) pixelCode->Release();
	if (vertexCode) vertexCode->Release();
	if (messages) messages->Release();
	device->Release();
	d3d->Release();
	DestroyWindow(window);

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
