// AvPx's water shader, avpx/shaders/hlsl/water.vsh, RUN corner by corner on a device: not its sums on the processor (avpx_water_card_test does those), but what the card
// itself puts out. Written 2026-12-01 by Melanikus (Vasquez) for the AvP port, for the owner's water in the level editor: "We don't want deformable water, just
// animated smoothly", and the surface not moved by the map (Bishop's order of 12-01).
//
// HOW: the shader is compiled to the same code as the game compiles it (D3DXCompileShaderFromFile, "vs_main", vs_2_0: R_CreateVertexShader in avpx/renderer/direct3d9/d3_func.cpp), and run
// by the device's own software vertex processing (IDirect3DDevice9::ProcessVertices), which writes each corner's output where it can be read back. The view and the
// projection are set so a corner's output says its height straight away: x and z are scaled into the screen, y by 1/1024, and the viewport is 1024 pixels tall,
// so a corner at the surface's height lands on row 512 and one H units above it on row 512 + H / 2. Its picture place and its see-through come out as they are.
//
// WHAT IT PROVES, for the corners of one tile, with the game's own numbers for everything else:
// - in the game (c11 0): each corner stands where stock's two waves put it, as it always did;
// - in the level editor's flat look (c11 1, R_SetEditorWater): every corner stays at the surface's height, while its picture and its see-through are still stock's,
//   waves and all, so the picture keeps moving; a ripple (the editor's own dip, the game's AddRipple) still moves the corners within its reach, and no other;
// - a ring just born moves no corner of the game's look (each ring comes in as it spreads, since 2026-12-05) and moves the flat look's at once.
// Needs a device: the test's own hidden window, as the editor's picker test makes one (it runs on GitHub's runners too). With none it fails, and says so.

#include <windows.h>
#include <unknwn.h>
#include <d3d9.h>
#include <stdio.h>
#include <math.h>

#include <filesystem>
#include <string>
#include <vector>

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

// One corner as the device puts it out (the destination's declaration below)
struct Corner
{
	float x, y, z, rhw;
	D3DCOLOR diffuse;
	D3DCOLOR specular;
	float u, v;
};

// THE DESTINATION'S OWN LAYOUT, as an FVF: a shader below model 3 is put out by ProcessVertices into the destination buffer's FVF, with no output declaration
// (one handed in made the device's software path stop the program, measured 12-01). The same 32 bytes as Corner, in its order
static DWORD const kCornerFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1;

// The corners tried, by their place in the tile (0 to 127 each way): its four corners, its middle, and some between
static float const kPlaces[][2] = { { 0, 0 }, { 127, 0 }, { 0, 127 }, { 127, 127 }, { 64, 64 }, { 60, 64 }, { 50, 51 }, { 10, 90 }, { 100, 20 }, { 90, 110 } };
static int const kCorners = (int)(sizeof(kPlaces) / sizeof(kPlaces[0]));
static float const kSquare = 8.0f;   // the tile's squares, in world units: a corner's place is (column, row) x 8

// A ripple, as water.vsh takes it (avpx_water_card.h RipplesForArea): x, z from the tile's first corner, its radius, its amplitude
struct Ripple
{
	float x, z, radius, amplitude;
};

// The shader run once over the corners: the waves' two turns (the first two of Waves, c213 on, with their count in i1: phase and phase / 2 as
// AvPxWater_DrawOnCard gives them; Reach.zw until 2026-12-05), the editor's flat look, the ripples
static bool Run(IDirect3DDevice9 *device, IDirect3DVertexBuffer9 *places, IDirect3DVertexBuffer9 *results,
	float firstWave, float secondWave, bool flat, std::vector<Ripple> const &ripples, std::vector<Corner> *out)
{
	float const worldToView[12] = { 1.0f / 2048.0f, 0, 0, 0,   0, 1.0f / 1024.0f, 0, 0,   0, 0, 1.0f / 2048.0f, 0 };
	float const projectionDown[16] = { 1, 0, 0, 0,   0, 1, 0, 0,   0, 0, 1, 0,   0, 0, 0, 1 };
	float const reachEnd = 127.0f * kSquare;
	float const tile[4] = { 0.0f, 0.0f, kSquare, 0.0f };
	float const reach[4] = { reachEnd, reachEnd, 0.0f, 0.0f };
	float const waves[2 * 4] = { 1.0f, 1.0f, 32.0f, firstWave, 1.0f, -2.0f, 16.0f, secondWave };   // stock's two, as the game sends them with no wind
	int const waveCount[4] = { 2, 0, 1, 0 };
	float const picture[4] = { 0.0f, 0.0f, 1.0f / 256.0f, 1.0f / 256.0f };
	float const colour[4] = { 1.0f, 1.0f, 1.0f, 0.0f };
	float const editor[4] = { flat ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };
	float const height[4] = { 1.0f, 800.0f, 1.0f, 0.0f };   // stock's height and the default floor, 800 below (c212; added 2026-12-04 for the AvP port,
	                                                        // the floor since 2026-12-05): nothing here sinks that far. Its shape is today's: the
	                                                        // sine itself (sharpness 1) and no eased ring edge (0), as the game gives a record
	                                                        // without layout 5's numbers (modified 2026-12-05 for the AvP port)
	int const loop[4] = { (int)ripples.size(), 0, 1, 0 };

	bool worked = SUCCEEDED(device->SetVertexShaderConstantF(0, worldToView, 3));
	worked = SUCCEEDED(device->SetVertexShaderConstantF(3, projectionDown, 4)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(7, tile, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(8, reach, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(9, picture, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(10, colour, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(11, editor, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(212, height, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(213, waves, 2)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantI(1, waveCount, 1)) && worked;

	if (!ripples.empty())
	{
		worked = SUCCEEDED(device->SetVertexShaderConstantF(12, &ripples[0].x, (UINT)ripples.size())) && worked;
	}

	worked = SUCCEEDED(device->SetVertexShaderConstantI(0, loop, 1)) && worked;
	worked = SUCCEEDED(device->SetStreamSource(0, places, 0, 2 * sizeof(float))) && worked;
	worked = SUCCEEDED(device->ProcessVertices(0, 0, kCorners, results, NULL, 0)) && worked;   // NULL: into the destination's own FVF (kCornerFvf)

	void *bytes = nullptr;

	if (!worked || FAILED(results->Lock(0, 0, &bytes, D3DLOCK_READONLY)) || !bytes)
	{
		return false;
	}

	out->assign((Corner const *)bytes, (Corner const *)bytes + kCorners);
	results->Unlock();
	return true;
}

// A corner's height above the surface, read from its row (see HOW, at the top)
static float HeightOf(Corner const &corner)
{
	return (corner.y / 512.0f - 1.0f) * 1024.0f;
}

// Stock's two waves at a corner, as water.vsh works them out (the game's circle has 4096 steps), a whole number as stock's: for comparing with the card
static float StockWaves(float firstWave, float secondWave, int c)
{
	double const step = 6.28318530718 / 4096.0;
	double const x = kPlaces[c][0] * kSquare, z = kPlaces[c][1] * kSquare;
	double const offset = 32.0 * sin((firstWave + x + z) * step) + 16.0 * sin((secondWave + x - 2.0 * z) * step);

	return (float)(offset < 0 ? ceil(offset) : floor(offset));
}

// How far a corner is from a ripple, the real distance, as water.vsh measures it since 2026-12-05 (a ring is a circle; it was the game's quick
// way, the longer side and half the shorter)
static float RippleDistance(Ripple const &ripple, int c)
{
	float const ax = kPlaces[c][0] * kSquare - ripple.x, az = kPlaces[c][1] * kSquare - ripple.z;

	return sqrtf(ax * ax + az * az);
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // each line out at once, so a run that stops says how far it got
	puts("AvPx's water shader (avpx/shaders/hlsl/water.vsh), run on a device corner by corner");

	HMODULE const compilerLibrary = LoadFromBuild(CompilerLibrary);
	HMODULE const d3dx = LoadFromBuild(D3DXLibrary);
	CompileFromFile const compile = d3dx ? (CompileFromFile)GetProcAddress(d3dx, "D3DXCompileShaderFromFileA") : nullptr;

	if (!compilerLibrary || !compile)
	{
		printf("  FAILED  couldn't load %s from %s: build the game first, or fetch it as tests.yml does, and run this from the top of the repository\n", D3DXLibrary,
			LibraryFolder);
		return 1;
	}

	HWND const window = CreateWindowExA(0, "STATIC", "avpx_water_shader_test", WS_POPUP, 0, 0, 64, 64, NULL, NULL, GetModuleHandleA(NULL), NULL);
	IDirect3D9 *const d3d = Direct3DCreate9(D3D_SDK_VERSION);
	IDirect3DDevice9 *device = nullptr;
	D3DPRESENT_PARAMETERS present = {};

	present.Windowed = TRUE;
	present.SwapEffect = D3DSWAPEFFECT_DISCARD;
	present.BackBufferFormat = D3DFMT_UNKNOWN;
	present.BackBufferWidth = 64;
	present.BackBufferHeight = 64;
	present.hDeviceWindow = window;

	if (!window || !d3d || FAILED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &present,
		&device)) || !device)
	{
		printf("  FAILED  no device to run the shader on (a window %s, Direct3D %s)\n", window ? "made" : "NOT made", d3d ? "there" : "NOT there");
		printf("%d checks, %d failed\n", checks + 1, checksFailed + 1);
		return 1;
	}

	CompilerBuffer *code = nullptr, *messages = nullptr;
	HRESULT const compiled = compile("avpx/shaders/hlsl/water.vsh", NULL, NULL, "vs_main", "vs_2_0", 0, &code, &messages, NULL);
	IDirect3DVertexShader9 *shader = nullptr;

	Check(SUCCEEDED(compiled) && code && SUCCEEDED(device->CreateVertexShader((DWORD const *)code->GetBufferPointer(), &shader)) && shader,
		"avpx/shaders/hlsl/water.vsh compiles as the game compiles it (vs_2_0) and the device takes it");

	if (messages)
	{
		printf("    the compiler said: %s\n", (char const *)messages->GetBufferPointer());
	}

	// The corners' places in the tile (water.vsh's one input), and the buffer the device writes what the shader gives out into (kCornerFvf)
	D3DVERTEXELEMENT9 const input[] = { { 0, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 }, D3DDECL_END() };
	IDirect3DVertexDeclaration9 *inputDecl = nullptr;
	IDirect3DVertexBuffer9 *places = nullptr, *results = nullptr;
	D3DVIEWPORT9 const view = { 0, 0, 1024, 1024, 0.0f, 1.0f };
	void *bytes = nullptr;

	bool ready = shader && SUCCEEDED(device->CreateVertexDeclaration(input, &inputDecl)) &&
		SUCCEEDED(device->CreateVertexBuffer(kCorners * 2 * sizeof(float), D3DUSAGE_SOFTWAREPROCESSING, 0, D3DPOOL_SYSTEMMEM, &places, NULL)) &&
		SUCCEEDED(device->CreateVertexBuffer(kCorners * sizeof(Corner), D3DUSAGE_SOFTWAREPROCESSING, kCornerFvf, D3DPOOL_SYSTEMMEM, &results, NULL)) &&
		SUCCEEDED(places->Lock(0, 0, &bytes, 0)) && bytes;

	if (ready)
	{
		memcpy(bytes, kPlaces, sizeof(kPlaces));
		places->Unlock();
		ready = SUCCEEDED(device->SetVertexDeclaration(inputDecl)) && SUCCEEDED(device->SetVertexShader(shader)) && SUCCEEDED(device->SetViewport(&view)) &&
			SUCCEEDED(device->SetRenderState(D3DRS_CLIPPING, FALSE));
	}

	Check(ready, "the device is set to run it over " + std::to_string(kCorners) + " corners of one tile");

	std::vector<Ripple> const none;
	std::vector<Ripple> const oneDip = { { 512.0f, 512.0f, 300.0f, 100.0f } };   // the editor's dip: the game's AddRipple(x, z, 100) a moment on, its radius grown to 300
	// the same dip on the game's look about a second on, grown to 2400: all of it come in (the rings' fade in, waterWaves.fxh RingGrownIn; since 2026-12-05)
	std::vector<Ripple> const grownDip = { { 512.0f, 512.0f, 2400.0f, 100.0f } };
	std::vector<Corner> game, gameLater, flatLook, flatLater, flatDipped, gameDipped;
	float const firstWave = 700.0f, secondWave = 350.0f, laterFirst = 1300.0f, laterSecond = 650.0f;   // the waves' turns at two moments (Waves' w)

	bool const ran = ready && Run(device, places, results, firstWave, secondWave, false, none, &game) &&
		Run(device, places, results, laterFirst, laterSecond, false, none, &gameLater) &&
		Run(device, places, results, firstWave, secondWave, true, none, &flatLook) &&
		Run(device, places, results, laterFirst, laterSecond, true, none, &flatLater) &&
		Run(device, places, results, firstWave, secondWave, true, oneDip, &flatDipped) &&
		Run(device, places, results, firstWave, secondWave, false, grownDip, &gameDipped);

	Check(ran, "the device ran it six times (the game's look and the editor's flat one, at two moments, and with a dip)");

	if (ran)
	{
		// THE GAME (c11 0): stock's two waves, as always. A corner of the card's may differ from these sums by one: its sine is the card's own
		bool waves = true, someUp = false;
		std::string words;

		for (int c = 0; c < kCorners; c++)
		{
			float const height = HeightOf(game[c]), stock = StockWaves(firstWave, secondWave, c);

			waves = waves && fabsf(height - stock) <= 1.01f;
			someUp = someUp || fabsf(height) >= 1.0f;
			words += (c ? ", " : "") + std::to_string((int)lroundf(height)) + "/" + std::to_string((int)stock);
		}

		Check(waves && someUp, "the game's look: each corner where stock's two waves put it (card/sums: " + words + ")");

		// THE EDITOR'S FLAT LOOK (c11 1), no ripple: every corner at the surface's height, at both moments
		bool flat = true;
		words.clear();

		for (int c = 0; c < kCorners; c++)
		{
			flat = flat && fabsf(HeightOf(flatLook[c])) < 0.05f && fabsf(HeightOf(flatLater[c])) < 0.05f;
			words += (c ? ", " : "") + std::to_string((int)lroundf(HeightOf(flatLook[c])));
		}

		Check(flat, "the editor's flat look: every corner at the surface's height, at both moments (" + words + ")");

		// ... and its picture and see-through are the game's own, waves and all, so the picture moves as the game's does
		bool samePicture = true, moved = false;

		for (int c = 0; c < kCorners; c++)
		{
			samePicture = samePicture && flatLook[c].u == game[c].u && flatLook[c].v == game[c].v && (flatLook[c].diffuse >> 24) == (game[c].diffuse >> 24);
			moved = moved || fabsf(flatLater[c].u - flatLook[c].u) > 0.0001f || fabsf(flatLater[c].v - flatLook[c].v) > 0.0001f;
		}

		Check(samePicture, "the flat look's picture and see-through: exactly the game's, corner by corner");
		Check(moved, "and its picture moves from one moment to the next (the waves still drive it)");

		// A DIP (the editor's double-click): the flat surface moves only within the ripple's reach
		bool inReachMoved = false, outsideFlat = true;
		words.clear();

		for (int c = 0; c < kCorners; c++)
		{
			float const height = HeightOf(flatDipped[c]);
			bool const inReach = RippleDistance(oneDip[0], c) < oneDip[0].radius;

			inReachMoved = inReachMoved || (inReach && fabsf(height) >= 1.0f);
			outsideFlat = outsideFlat && (inReach || fabsf(height) < 0.05f);
			words += (c ? ", " : "") + std::string(inReach ? "in " : "out ") + std::to_string((int)lroundf(height));
		}

		Check(inReachMoved && outsideFlat, "a dip on the flat look: corners within its reach move, every other stays flat (" + words + ")");

		// ... and in the game the same dip adds to the waves, as before, once it has come in: grown to 2400 (above), it moves the corners in its reach
		// by tens of units (at its amplitude, 100, a quarter of its radius out), never by a cut to a whole unit alone (modified 2026-12-05 for the AvP port;
		// at 300 it comes in at 0.6%)
		float mostMoved = 0.0f;

		for (int c = 0; c < kCorners; c++)
		{
			if (RippleDistance(grownDip[0], c) < grownDip[0].radius)
			{
				mostMoved = fmaxf(mostMoved, fabsf(HeightOf(gameDipped[c]) - HeightOf(game[c])));
			}
		}

		Check(mostMoved >= 20.0f, "and in the game's look the same dip, grown to 2400, moves its corners on top of the waves (by up to " +
		      std::to_string((int)lroundf(mostMoved)) + ")");

		// THE RINGS' FADE IN (added 2026-12-05 for the AvP port): in the game's look a ring comes in only as it spreads (waterWaves.fxh RingGrownIn),
		// none of it at its birth's 200, while the editor's flat look keeps every ring whole, so the dip a double-click makes shows there at once. A
		// ring just born: on the game's look every corner exactly where the waves alone put it; on the flat look the corners in its reach move
		std::vector<Ripple> const born = { { 512.0f, 512.0f, 200.0f, 100.0f } };
		std::vector<Corner> gameBorn, flatBorn;
		bool const ranBorn = Run(device, places, results, firstWave, secondWave, false, born, &gameBorn) &&
			Run(device, places, results, firstWave, secondWave, true, born, &flatBorn);
		bool bornUnseen = ranBorn, bornMovesFlat = false;
		words.clear();

		for (int c = 0; ranBorn && c < kCorners; c++)
		{
			bool const inReach = RippleDistance(born[0], c) < born[0].radius;

			bornUnseen = bornUnseen && fabsf(HeightOf(gameBorn[c]) - HeightOf(game[c])) < 0.05f;
			bornMovesFlat = bornMovesFlat || (inReach && fabsf(HeightOf(flatBorn[c])) >= 1.0f);
			words += (c ? ", " : "") + std::string(inReach ? "in " : "out ") + std::to_string((int)lroundf(HeightOf(flatBorn[c])));
		}

		Check(bornUnseen, "a ring just born (radius 200) on the game's look: every corner exactly where the waves alone put it (it comes in as it spreads)");
		Check(bornMovesFlat, "the same ring on the editor's flat look: the corners in its reach move at once (whole there: " + words + ")");
	}

	if (results) results->Release();
	if (places) places->Release();
	if (inputDecl) inputDecl->Release();
	if (shader) shader->Release();
	if (code) code->Release();
	if (messages) messages->Release();
	device->Release();
	d3d->Release();
	DestroyWindow(window);

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
