// The marine's shoulder lamp, avpx/shaders/hlsl/shoulderLamp.psh, RUN on a device over a picture that is half sky and half wall: the spot lights the wall
// and leaves the sky as it was. Written 2026-12-08 for the AvP port (AvP #403: the lamp's spot brightened the sky, and the sun's disc and the
// planets in it, which are drawn before the lamp and are no surface at all).
//
// HOW THE LAMP IS DRAWN (d3d_render.cpp DrawShoulderLamp): over the finished picture, as a square the size of the screen, three times. Twice it
// brightens what is there (TRANSLUCENCY_BRIGHTEN: what is there, plus that times what the shader puts out), once it adds (TRANSLUCENCY_GLOWING:
// what is there, plus what the shader puts out). So what the shader puts out at a pixel IS what the lamp does there: 0 does nothing. This test
// draws the shader with no blending at all, into a picture of floating-point numbers, and reads those numbers back.
//
// WHAT IT READS: the surface pictures (surface_pictures.h), as the game hands them to the shader. Stage 3 is the colour picture: each surface's
// own colour, with alpha 1 where a surface is and 0 where nothing was drawn, like the sky. Stage 4 is how far away each pixel is. The test's
// pictures are 64 x 64, the left half sky (alpha 0, as the pictures are cleared) and the right half a wall of one colour, 2 metres away.
//
// WHAT IT PROVES, with the lamp's numbers as built (shoulder_lamp.h), the spot in the middle of the screen, half on each side:
// - where the surface pictures are this frame's (the shader told so, in Middle.z = 0), the spot's brightening is 0 on every sky pixel, and more
//   than 0 on the wall under it;
// - its adding is, on the sky, exactly the cone's haze (the beam lit in the air, between him and the sky, which stays: ruled 2026-12-08),
//   and on the wall, more: the spot's glow and the wall's own colour;
// - over a real light (LAMPLOOK 1, the shader told Lamp.z = 0) it adds none of a wall's own colour, the colour picture bound only for where the
//   surfaces are;
// - with no pictures (a card that can't draw them: the shader told Middle.z = 1, the stages empty), the spot lights the sky as it always did, and
//   the wall exactly as with the pictures.
// The places under the spot come from that last run, so the test needs no copy of the spot's shape.
//
// Needs a device: the test's own hidden window, and a picture of floating-point numbers to draw into. With none, or with no avpx/shaders/hlsl/shoulderLamp.psh,
// it fails, and says so. Run it from the top of the repository, after building the game (the compiler library comes from its vcpkg folder).

#include <windows.h>
#include <unknwn.h>
#include <d3d9.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include <filesystem>
#include <string>
#include <vector>

#include "shoulder_lamp.h"

// Where the build puts Microsoft's libraries, for the 32-bit game (as shader_test.cpp loads them): D3DX loads the compiler itself, by name, while it's running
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

// D3DXCompileShaderFromFile, written out by hand because its header only exists after the game has been built. It reads the file and its includes
// itself, and makes the same code as the game's own compile (tools/shader_bake checks that for every shader as the game is built)
typedef HRESULT (WINAPI *CompileFromFile)(char const *file, void const *macros, void *includes, char const *function, char const *profile,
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

// THE SCREEN: square, so the screen's width over its height (the shader's "wide") is 1, and its left half (x below kSkyEnds) is sky
int const kSide = 64;
int const kSkyEnds = kSide / 2;

// The wall's own colour in the colour picture, and how far away it is, in millimetres (as the distance picture holds it)
D3DCOLOR const kWallColour = 0xFF806040;
float const kWallDistance = 2000.0f;

// Where nothing was drawn, the distance picture holds what it was cleared to: 0xFFFFFFFF, which a picture of one float reads as 1
float const kSkyDistance = 1.0f;

// A corner of the square the size of the screen, already on the screen (no vertex shader), with its place on the screen from 0 to 1, as the
// game's corners give the shader. Half a pixel up and left, so each pixel's middle reads its own place in the pictures.
struct Corner
{
	float x, y, z, rhw;
	float u, v;
};

static DWORD const kCornerFvf = D3DFVF_XYZRHW | D3DFVF_TEX1;

// One picture the size of the screen, as the shader put it out: red, green, blue and alpha for each pixel, row by row
typedef std::vector<float> Picture;

// What one drawing of the lamp is told: Lamp (c0), Middle (c4), the spot's strength (Spot.z), and the pictures on stages 3 and 4
struct Pass
{
	float lampY;         // 0 brightens, 1 adds
	float walls;         // Lamp.z: how much of a wall's own colour the spot adds (1 alone, 0 over a real light)
	float everywhere;    // Middle.z: 1 lights everything (no pictures), 0 only where the pictures show a surface
	float spotStrength;  // Spot.z: the spot's strength, where 1 is as built; 0 leaves only the cone's haze
	IDirect3DTexture9 *colour;
	IDirect3DTexture9 *distance;
};

// The shader drawn once over the whole screen, and what it put out read back
static bool Draw(IDirect3DDevice9 *device, IDirect3DSurface9 *target, IDirect3DSurface9 *readable, Pass const &pass, Picture *out)
{
	float const wide = 1.0f;

	// The numbers the game sends (DrawShoulderLamp), with the lamp where he's looking and as built: its shoulder, its spot and its line
	float const lamp[4] = { 1.0f, pass.lampY, pass.walls, wide };
	float const swing[4] = { 0.0f, 0.0f, (float)kShoulderLampShoulderAcross * wide, (float)kShoulderLampShoulderDown };
	float spot[4];
	float beam[4];
	float const middle[4] = { (float)kShoulderLampPaintedAim * wide, (float)kShoulderLampPaintedAim, pass.everywhere, 0.0f };

	// The spot's size, edges and spill from the cone, at a 75 degree field of view (modified 2026-12-21 for the AvP port: the spot was a fixed size)
	float edges[4];
	float spill[4];

	ShoulderLamp_SpotNumbers(1.3032253728f, spot);
	ShoulderLamp_SpotEdges(1.3032253728f, edges);
	ShoulderLamp_SpillNumbers(1.3032253728f, spill);
	spot[2] = pass.spotStrength;
	ShoulderLamp_PaintedBeam(0.0f, 0.0f, wide, beam);

	Corner const corners[4] =
	{
		{ -0.5f,             -0.5f,             0.0f, 1.0f, 0.0f, 0.0f },
		{ kSide - 0.5f,      -0.5f,             0.0f, 1.0f, 1.0f, 0.0f },
		{ -0.5f,             kSide - 0.5f,      0.0f, 1.0f, 0.0f, 1.0f },
		{ kSide - 0.5f,      kSide - 0.5f,      0.0f, 1.0f, 1.0f, 1.0f }
	};

	bool worked = SUCCEEDED(device->SetRenderTarget(0, target));
	worked = SUCCEEDED(device->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0)) && worked;
	worked = SUCCEEDED(device->SetPixelShaderConstantF(0, lamp, 1)) && worked;
	worked = SUCCEEDED(device->SetPixelShaderConstantF(1, swing, 1)) && worked;
	worked = SUCCEEDED(device->SetPixelShaderConstantF(2, spot, 1)) && worked;
	worked = SUCCEEDED(device->SetPixelShaderConstantF(3, beam, 1)) && worked;
	worked = SUCCEEDED(device->SetPixelShaderConstantF(4, middle, 1)) && worked;
	worked = SUCCEEDED(device->SetPixelShaderConstantF(5, edges, 1)) && worked;
	worked = SUCCEEDED(device->SetPixelShaderConstantF(6, spill, 1)) && worked;
	worked = SUCCEEDED(device->SetTexture(3, pass.colour)) && worked;
	worked = SUCCEEDED(device->SetTexture(4, pass.distance)) && worked;
	worked = SUCCEEDED(device->BeginScene()) && worked;
	worked = SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Corner))) && worked;
	worked = SUCCEEDED(device->EndScene()) && worked;
	worked = SUCCEEDED(device->GetRenderTargetData(target, readable)) && worked;

	D3DLOCKED_RECT locked = {};

	if (!worked || FAILED(readable->LockRect(&locked, NULL, D3DLOCK_READONLY)) || !locked.pBits)
	{
		return false;
	}

	out->assign((size_t)kSide * kSide * 4, 0.0f);

	for (int y = 0; y < kSide; y++)
	{
		float const *const row = (float const *)((unsigned char const *)locked.pBits + (size_t)y * locked.Pitch);

		for (int i = 0; i < kSide * 4; i++)
		{
			(*out)[(size_t)y * kSide * 4 + i] = row[i];
		}
	}

	readable->UnlockRect();
	return true;
}

// The most of red, green and blue at a pixel, and the most a pixel differs from the same pixel of another picture
static float Most(Picture const &picture, int x, int y)
{
	float const *const pixel = &picture[((size_t)y * kSide + x) * 4];

	return fmaxf(pixel[0], fmaxf(pixel[1], pixel[2]));
}

static float MostApart(Picture const &a, Picture const &b, int x, int y)
{
	float const *const one = &a[((size_t)y * kSide + x) * 4];
	float const *const two = &b[((size_t)y * kSide + x) * 4];

	return fmaxf(fabsf(one[0] - two[0]), fmaxf(fabsf(one[1] - two[1]), fabsf(one[2] - two[2])));
}

// A picture of one 32-bit word a pixel (the colour picture) or one float a pixel (the distance picture), the sky's on the left and the wall's on the right
static IDirect3DTexture9 *MakePicture(IDirect3DDevice9 *device, D3DFORMAT format, DWORD sky, DWORD wall)
{
	IDirect3DTexture9 *texture = nullptr;
	D3DLOCKED_RECT locked = {};

	if (FAILED(device->CreateTexture(kSide, kSide, 1, 0, format, D3DPOOL_MANAGED, &texture, NULL)) || !texture)
	{
		return nullptr;
	}

	if (FAILED(texture->LockRect(0, &locked, NULL, 0)) || !locked.pBits)
	{
		texture->Release();
		return nullptr;
	}

	for (int y = 0; y < kSide; y++)
	{
		DWORD *const row = (DWORD *)((unsigned char *)locked.pBits + (size_t)y * locked.Pitch);

		for (int x = 0; x < kSide; x++)
		{
			row[x] = x < kSkyEnds ? sky : wall;
		}
	}

	texture->UnlockRect(0);
	return texture;
}

static DWORD FloatBits(float number)
{
	DWORD bits = 0;

	memcpy(&bits, &number, sizeof(bits));
	return bits;
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // each line out at once, so a run that stops says how far it got
	puts("The shoulder lamp's shader (avpx/shaders/hlsl/shoulderLamp.psh), run on a device over a picture half sky and half wall");

	HMODULE const compilerLibrary = LoadFromBuild(CompilerLibrary);
	HMODULE const d3dx = LoadFromBuild(D3DXLibrary);
	CompileFromFile const compile = d3dx ? (CompileFromFile)GetProcAddress(d3dx, "D3DXCompileShaderFromFileA") : nullptr;

	if (!compilerLibrary || !compile)
	{
		printf("  FAILED  couldn't load %s from %s: build the game first, and run this from the top of the repository\n", D3DXLibrary, LibraryFolder);
		printf("%d checks, %d failed\n", checks + 1, checksFailed + 1);
		return 1;
	}

	HWND const window = CreateWindowExA(0, "STATIC", "shoulder_lamp_sky_test", WS_POPUP, 0, 0, kSide, kSide, NULL, NULL, GetModuleHandleA(NULL), NULL);
	IDirect3D9 *const d3d = Direct3DCreate9(D3D_SDK_VERSION);
	IDirect3DDevice9 *device = nullptr;
	D3DPRESENT_PARAMETERS present = {};

	present.Windowed = TRUE;
	present.SwapEffect = D3DSWAPEFFECT_DISCARD;
	present.BackBufferFormat = D3DFMT_UNKNOWN;
	present.BackBufferWidth = kSide;
	present.BackBufferHeight = kSide;
	present.hDeviceWindow = window;

	if (!window || !d3d || FAILED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &present,
		&device)) || !device)
	{
		printf("  FAILED  no device to run the shader on (a window %s, Direct3D %s)\n", window ? "made" : "NOT made", d3d ? "there" : "NOT there");
		printf("%d checks, %d failed\n", checks + 1, checksFailed + 1);
		return 1;
	}

	// The shader compiled to the same code as the game compiles it (R_CreatePixelShader: no flags) for shader model 2, the lowest the game draws it with
	CompilerBuffer *code = nullptr, *messages = nullptr;
	HRESULT const compiled = compile("avpx/shaders/hlsl/shoulderLamp.psh", NULL, NULL, "ps_main", "ps_2_0", 0, &code, &messages, NULL);
	IDirect3DPixelShader9 *shader = nullptr;

	Check(SUCCEEDED(compiled) && code && SUCCEEDED(device->CreatePixelShader((DWORD const *)code->GetBufferPointer(), &shader)) && shader,
		"avpx/shaders/hlsl/shoulderLamp.psh compiles as the game compiles it (ps_2_0) and the device takes it");

	if (messages)
	{
		printf("    the compiler said: %s\n", (char const *)messages->GetBufferPointer());
	}

	// What it draws into: one float for each of red, green, blue and alpha, so 0 reads as 0 and nothing is cut at 1; and a copy the processor can read
	D3DDISPLAYMODE mode = {};
	IDirect3DTexture9 *targetTexture = nullptr;
	IDirect3DSurface9 *target = nullptr, *readable = nullptr;
	IDirect3DTexture9 *const colour = MakePicture(device, D3DFMT_A8R8G8B8, 0x00000000, kWallColour);
	IDirect3DTexture9 *const blackWalls = MakePicture(device, D3DFMT_A8R8G8B8, 0x00000000, 0xFF000000);
	IDirect3DTexture9 *const distance = MakePicture(device, D3DFMT_R32F, FloatBits(kSkyDistance), FloatBits(kWallDistance));

	bool ready = shader && colour && blackWalls && distance && SUCCEEDED(d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode)) &&
		SUCCEEDED(d3d->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, mode.Format, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_A32B32G32R32F)) &&
		SUCCEEDED(device->CreateTexture(kSide, kSide, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A32B32G32R32F, D3DPOOL_DEFAULT, &targetTexture, NULL)) && targetTexture &&
		SUCCEEDED(targetTexture->GetSurfaceLevel(0, &target)) && target &&
		SUCCEEDED(device->CreateOffscreenPlainSurface(kSide, kSide, D3DFMT_A32B32G32R32F, D3DPOOL_SYSTEMMEM, &readable, NULL)) && readable;

	if (ready)
	{
		D3DVIEWPORT9 const view = { 0, 0, (DWORD)kSide, (DWORD)kSide, 0.0f, 1.0f };

		ready = SUCCEEDED(device->SetViewport(&view)) && SUCCEEDED(device->SetPixelShader(shader)) && SUCCEEDED(device->SetVertexShader(NULL)) &&
			SUCCEEDED(device->SetFVF(kCornerFvf)) && SUCCEEDED(device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE)) &&
			SUCCEEDED(device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE)) && SUCCEEDED(device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE)) &&
			SUCCEEDED(device->SetRenderState(D3DRS_LIGHTING, FALSE));

		// as DrawShoulderLamp reads them: each pixel its own, never a blend of two (a wall's colour must not run into the sky beside it)
		for (DWORD stage = 3; stage <= 4 && ready; stage++)
		{
			ready = SUCCEEDED(device->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT)) && SUCCEEDED(device->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT)) &&
				SUCCEEDED(device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE)) && SUCCEEDED(device->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP)) &&
				SUCCEEDED(device->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP));
		}
	}

	Check(ready, "the device draws it into a picture of floats (A32B32G32R32F), over a colour picture and a distance picture half sky, half wall");

	if (ready)
	{
		// THE RUNS: the game's three drawings with the pictures of this frame; the adding once more with no spot (the haze alone); the adding over a real
		// light, with the wall's colour and with a black wall; and the brightening with no pictures at all (the old look)
		Pass const brighten = { 0.0f, 1.0f, 0.0f, 1.0f, colour, distance };
		Pass const add = { 1.0f, 1.0f, 0.0f, 1.0f, colour, distance };
		Pass const hazeAlone = { 1.0f, 1.0f, 0.0f, 0.0f, colour, distance };
		Pass const overALight = { 1.0f, 0.0f, 0.0f, 1.0f, colour, nullptr };
		Pass const overALightBlack = { 1.0f, 0.0f, 0.0f, 1.0f, blackWalls, nullptr };
		Pass const noPictures = { 0.0f, 0.0f, 1.0f, 1.0f, nullptr, nullptr };
		Picture brightened, added, haze, overLight, overLightBlack, unmasked;

		bool const drawn = Draw(device, target, readable, brighten, &brightened) && Draw(device, target, readable, add, &added) &&
			Draw(device, target, readable, hazeAlone, &haze) && Draw(device, target, readable, overALight, &overLight) &&
			Draw(device, target, readable, overALightBlack, &overLightBlack) && Draw(device, target, readable, noPictures, &unmasked);

		Check(drawn, "the shader drew six times and each picture was read back");

		if (drawn)
		{
			// UNDER THE SPOT: where the spot brightens with no pictures to say what is a surface (as it always did), more than a hundredth
			int skyUnder = 0, wallUnder = 0, skyBrightened = 0, wallNotBrightened = 0, wallNotAsBefore = 0, skyNotHaze = 0, wallNoMore = 0, wallColourOverALight = 0;
			int skyHazed = 0;
			float mostOnSky = 0.0f, mostOffHaze = 0.0f, mostColourOverALight = 0.0f;

			for (int y = 0; y < kSide; y++)
			{
				for (int x = 0; x < kSide; x++)
				{
					bool const sky = x < kSkyEnds;
					bool const under = Most(unmasked, x, y) > 0.01f;

					skyUnder += (sky && under) ? 1 : 0;
					wallUnder += (!sky && under) ? 1 : 0;

					if (sky)
					{
						// the sky: brightened by nothing anywhere, and given only the cone's haze, as if there were no spot
						mostOnSky = fmaxf(mostOnSky, Most(brightened, x, y));
						skyBrightened += Most(brightened, x, y) > 0.0f ? 1 : 0;
						mostOffHaze = fmaxf(mostOffHaze, MostApart(added, haze, x, y));
						skyNotHaze += MostApart(added, haze, x, y) > 0.0001f ? 1 : 0;
						skyHazed += Most(haze, x, y) > 0.001f ? 1 : 0;
					}
					else if (under)
					{
						// the wall under the spot: brightened, exactly as with no pictures, and given more than the haze
						wallNotBrightened += Most(brightened, x, y) > 0.0f ? 0 : 1;
						wallNotAsBefore += MostApart(brightened, unmasked, x, y) > 0.0001f ? 1 : 0;
						wallNoMore += MostApart(added, haze, x, y) > 0.001f ? 0 : 1;
					}

					// over a real light, the wall's own colour adds nothing: the same as a black wall, everywhere
					mostColourOverALight = fmaxf(mostColourOverALight, MostApart(overLight, overLightBlack, x, y));
					wallColourOverALight += MostApart(overLight, overLightBlack, x, y) > 0.0001f ? 1 : 0;
				}
			}

			char numbers[200];

			Check(skyUnder > 0 && wallUnder > 0, "with no pictures the spot brightens both halves, as it always did: " + std::to_string(skyUnder) + " sky pixels and " +
				std::to_string(wallUnder) + " wall pixels under it");
			snprintf(numbers, sizeof(numbers), "%d of %d sky pixels brightened, the most by %.4f", skyBrightened, kSkyEnds * kSide, mostOnSky);
			Check(skyUnder > 0 && skyBrightened == 0, std::string("with the pictures, the spot brightens no sky pixel (#403: the sun's disc and the planets were brightened up to 4 times): ") +
				numbers);
			Check(wallUnder > 0 && wallNotBrightened == 0 && wallNotAsBefore == 0, "and brightens the wall under it, exactly as with no pictures: " +
				std::to_string(wallUnder - wallNotBrightened) + " of " + std::to_string(wallUnder) + " brightened, " + std::to_string(wallNotAsBefore) + " differ");
			snprintf(numbers, sizeof(numbers), "%d sky pixels differ from the haze alone, the most by %.5f", skyNotHaze, mostOffHaze);
			Check(skyNotHaze == 0, std::string("the adding puts only the cone's haze on the sky, the beam lit in the air, as with no spot at all: ") + numbers);
			Check(skyHazed > 0, "and the haze is there on the sky, where the cone crosses it: " + std::to_string(skyHazed) + " sky pixels");
			Check(wallUnder > 0 && wallNoMore == 0, "and more on the wall under the spot, its glow and the wall's own colour: " + std::to_string(wallUnder - wallNoMore) + " of " +
				std::to_string(wallUnder));
			snprintf(numbers, sizeof(numbers), "%d pixels differ from a black wall's, the most by %.5f", wallColourOverALight, mostColourOverALight);
			Check(wallColourOverALight == 0, std::string("over a real light (LAMPLOOK 1) the colour picture says where the surfaces are, and adds none of a wall's colour: ") + numbers);
		}
	}

	if (readable) readable->Release();
	if (target) target->Release();
	if (targetTexture) targetTexture->Release();
	if (distance) distance->Release();
	if (blackWalls) blackWalls->Release();
	if (colour) colour->Release();
	if (shader) shader->Release();
	if (code) code->Release();
	if (messages) messages->Release();
	device->Release();
	d3d->Release();
	DestroyWindow(window);

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
