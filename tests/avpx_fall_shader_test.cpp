// AvPx's waterfall shader, avpx/shaders/hlsl/waterfall.vsh, RUN corner by corner on a device: what the card itself puts out for a waterfall's sheet, against
// what the sheet means, worked out on the processor (avpx_water_card.h SheetGridFor and SheetPicture, water_sheet_corner.h SheetCorner). Written
// 2026-12-01 by Melanikus (Dietrich) for the AvP port: the owner's three pictures of a waterfall with squares missing, and his order that alpha.0
// waits until "the waterfall is fixed and drawn on the GPU", its sheets on the card like the water (Frost draws them; this is its test).
//
// THE SHEET ON THE CARD (Frost's draw, AvPxFall_DrawOnCard): one grid of 16 x 16 corners, each corner's input its column and row (0 to 15), and one
// draw of its 15 x 15 squares, two triangles each, for every sheet. A sheet of cols x rows squares uses the corners up to column cols and row rows;
// a corner past them is folded onto its last column or row, so the squares past the sheet have no area and draw nothing. Its numbers, one float4 each:
//   c0-c2 the game's view (3 lines), c3-c6 its projection read down its columns, as water.vsh has them;
//   c7  the place:   x the lip's start along its axis (fall.from), y the top (fall.topY), z the fixed place across the lip (fall.at),
//                    w which way the lip runs (fall.along: 0, the world's x, so a corner is (along, y, at); 1, its z, so (at, y, along));
//   c8  the size:    x the lip's length (fall.to - fall.from), y the sheet's height (fall.bottomY - fall.topY), z cols, w rows;
//   c9  the picture: x, y the picture's place at corner (0, 0) (SheetPicture's, worked out on the processor), z 1 / its size across, w 1 / down;
//   c10 the colour:  (1, 1, 1, fall.alpha / 255).
//
// HOW: the shader is compiled to the same code as the game compiles it (D3DXCompileShaderFromFile, "vs_main", vs_2_0) and run by the device's own software vertex
// processing (ProcessVertices), which writes each corner's output where it can be read back (as tests/avpx_water_shader_test.cpp does). The view is
// set so one of the world's three axes goes across the screen and nothing else moves: the corner's x on the screen says where it is on that axis,
// to a hundredth of a unit, so three runs read its place in the world. Its picture place and colour come out as they are.
//
// WHAT IT PROVES, for every grid a sheet can have, 1 x 1 to 15 x 15 squares, both ways a lip can run, with a picture that repeats and one stretched once:
// - each corner of the sheet stands where SheetCorner puts it, within one unit (the processor's sums cut to whole units; the card's don't);
// - its picture place is SheetPicture's, within one unit's worth of the picture (the same cut), and its colour is the fall's, see-through and all;
// - each corner past the sheet stands exactly on the sheet's last column or row, so of the grid's 450 triangles exactly 2 x cols x rows have area
//   (the sheet's own, every one of them: the missing squares of the owner's pictures) and the rest have none.
// Needs a device: the test's own hidden window. With none, or with no avpx/shaders/hlsl/waterfall.vsh, it fails, and says so.

#include <windows.h>
#include <unknwn.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include <filesystem>
#include <string>
#include <vector>

#include "avpx_water_card.h"
#include "water_sheet_corner.h"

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

// One corner as the device puts it out: the destination buffer's own layout (an FVF: a shader below model 3 is put out into it, with no output declaration)
struct Corner
{
	float x, y, z, rhw;
	D3DCOLOR diffuse;
	D3DCOLOR specular;
	float u, v;
};

static DWORD const kCornerFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1;

int const kGridSide = 16;                         // the card's one grid: 16 x 16 corners, corner (c, r) at r * 16 + c
int const kGridCorners = kGridSide * kGridSide;
int const kGridSquares = kGridSide - 1;           // 15 x 15 squares, two triangles each: 450

// THE READING: the screen is kScreen pixels across, and the view puts kSpan units of one world axis, from a chosen place, across half of it
float const kScreen = 2048.0f;
float const kSpan = 65536.0f;

// A waterfall as its record has it (avpx_data.h AvPxFall), only what the sheet uses
struct Fall
{
	int from, to, topY, bottomY, at, along;
	int textureRepeat, textureFrom, textureTo, textureTop, textureBottom;
	int alpha;
	double scrolled;
};

// The shader run once over the grid, with the view reading one world axis (0 x, 1 y, 2 z) from the place `origin` on it
static bool Run(IDirect3DDevice9 *device, IDirect3DVertexBuffer9 *places, IDirect3DVertexBuffer9 *results, Fall const &fall, int axis, float origin,
	std::vector<Corner> *out)
{
	int const length = fall.to - fall.from, height = fall.bottomY - fall.topY;
	AvPxWaterCard::SheetGrid const grid = AvPxWaterCard::SheetGridFor(length, height);
	double const acrossSize = fall.textureRepeat ? (double)fall.textureRepeat : (double)(fall.textureTo - fall.textureFrom);
	double const downSize = fall.textureRepeat ? (double)fall.textureRepeat : (double)(fall.textureBottom - fall.textureTop);
	float u0 = 0.0f, v0 = 0.0f;

	AvPxWaterCard::SheetPicture(fall.from, fall.topY, fall.textureRepeat, fall.textureFrom, fall.textureTo, fall.textureTop, fall.textureBottom, fall.scrolled, &u0, &v0);

	// The view: the chosen axis, less the origin, over kSpan, goes across the screen; up and depth stay where they are (y 0, depth one half)
	float worldToView[12] = { 0, 0, 0, -origin / kSpan,   0, 0, 0, 0,   0, 0, 0, 0.5f };
	worldToView[axis] = 1.0f / kSpan;

	float const projectionDown[16] = { 1, 0, 0, 0,   0, 1, 0, 0,   0, 0, 1, 0,   0, 0, 0, 1 };
	float const place[4] = { (float)fall.from, (float)fall.topY, (float)fall.at, (float)fall.along };
	float const size[4] = { (float)length, (float)height, (float)grid.cols, (float)grid.rows };
	float const picture[4] = { u0, v0, (float)(1.0 / acrossSize), (float)(1.0 / downSize) };
	float const colour[4] = { 1.0f, 1.0f, 1.0f, fall.alpha / 255.0f };

	bool worked = SUCCEEDED(device->SetVertexShaderConstantF(0, worldToView, 3));
	worked = SUCCEEDED(device->SetVertexShaderConstantF(3, projectionDown, 4)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(7, place, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(8, size, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(9, picture, 1)) && worked;
	worked = SUCCEEDED(device->SetVertexShaderConstantF(10, colour, 1)) && worked;
	worked = SUCCEEDED(device->SetStreamSource(0, places, 0, 2 * sizeof(float))) && worked;
	worked = SUCCEEDED(device->ProcessVertices(0, 0, kGridCorners, results, NULL, 0)) && worked;   // NULL: into the destination's own FVF (kCornerFvf)

	void *bytes = nullptr;

	if (!worked || FAILED(results->Lock(0, 0, &bytes, D3DLOCK_READONLY)) || !bytes)
	{
		return false;
	}

	out->assign((Corner const *)bytes, (Corner const *)bytes + kGridCorners);
	results->Unlock();
	return true;
}

// A corner's place on the axis a run read, from its x on the screen (see THE READING)
static double PlaceOnTheAxis(Corner const &corner, float origin)
{
	return ((double)corner.x / (kScreen / 2.0) - 1.0) * kSpan + origin;
}

// A sheet read back from the card, corner by corner: its place in the world, its picture place and its colour
struct ReadSheet
{
	std::vector<double> x, y, z;
	std::vector<Corner> corners;
};

static bool ReadBack(IDirect3DDevice9 *device, IDirect3DVertexBuffer9 *places, IDirect3DVertexBuffer9 *results, Fall const &fall, ReadSheet *sheet)
{
	// each axis read from a place near the sheet, so every corner is well inside the screen
	float const origins[3] = { (float)(fall.along == 0 ? fall.from : fall.at), (float)fall.topY, (float)(fall.along == 0 ? fall.at : fall.from) };
	std::vector<double> *const into[3] = { &sheet->x, &sheet->y, &sheet->z };

	for (int axis = 0; axis < 3; axis++)
	{
		std::vector<Corner> read;

		if (!Run(device, places, results, fall, axis, origins[axis], &read))
		{
			return false;
		}

		into[axis]->clear();

		for (Corner const &corner : read)
		{
			into[axis]->push_back(PlaceOnTheAxis(corner, origins[axis]));
		}

		if (axis == 0)
		{
			sheet->corners = read;
		}
	}

	return true;
}

// Twice the area of a triangle of the sheet, seen face on: along the lip and down it
static double TwiceTheArea(ReadSheet const &sheet, Fall const &fall, int a, int b, int c)
{
	std::vector<double> const &along = fall.along == 0 ? sheet.x : sheet.z;

	return fabs((along[b] - along[a]) * (sheet.y[c] - sheet.y[a]) - (along[c] - along[a]) * (sheet.y[b] - sheet.y[a]));
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);   // each line out at once, so a run that stops says how far it got
	puts("AvPx's waterfall shader (avpx/shaders/hlsl/waterfall.vsh), run on a device corner by corner");

	HMODULE const compilerLibrary = LoadFromBuild(CompilerLibrary);
	HMODULE const d3dx = LoadFromBuild(D3DXLibrary);
	CompileFromFile const compile = d3dx ? (CompileFromFile)GetProcAddress(d3dx, "D3DXCompileShaderFromFileA") : nullptr;

	if (!compilerLibrary || !compile)
	{
		printf("  FAILED  couldn't load %s from %s: build the game first, or fetch it as tests.yml does, and run this from the top of the repository\n", D3DXLibrary,
			LibraryFolder);
		return 1;
	}

	HWND const window = CreateWindowExA(0, "STATIC", "avpx_fall_shader_test", WS_POPUP, 0, 0, 64, 64, NULL, NULL, GetModuleHandleA(NULL), NULL);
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
	HRESULT const compiled = compile("avpx/shaders/hlsl/waterfall.vsh", NULL, NULL, "vs_main", "vs_2_0", 0, &code, &messages, NULL);
	IDirect3DVertexShader9 *shader = nullptr;

	Check(SUCCEEDED(compiled) && code && SUCCEEDED(device->CreateVertexShader((DWORD const *)code->GetBufferPointer(), &shader)) && shader,
		"avpx/shaders/hlsl/waterfall.vsh compiles as the game compiles it (vs_2_0) and the device takes it");

	if (messages)
	{
		printf("    the compiler said: %s\n", (char const *)messages->GetBufferPointer());
	}

	// The grid's corners (the shader's one input: column and row), and the buffer the device writes what the shader gives out into
	D3DVERTEXELEMENT9 const input[] = { { 0, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 }, D3DDECL_END() };
	IDirect3DVertexDeclaration9 *inputDecl = nullptr;
	IDirect3DVertexBuffer9 *places = nullptr, *results = nullptr;
	D3DVIEWPORT9 const view = { 0, 0, (DWORD)kScreen, 64, 0.0f, 1.0f };
	void *bytes = nullptr;

	bool ready = shader && SUCCEEDED(device->CreateVertexDeclaration(input, &inputDecl)) &&
		SUCCEEDED(device->CreateVertexBuffer(kGridCorners * 2 * sizeof(float), D3DUSAGE_SOFTWAREPROCESSING, 0, D3DPOOL_SYSTEMMEM, &places, NULL)) &&
		SUCCEEDED(device->CreateVertexBuffer(kGridCorners * sizeof(Corner), D3DUSAGE_SOFTWAREPROCESSING, kCornerFvf, D3DPOOL_SYSTEMMEM, &results, NULL)) &&
		SUCCEEDED(places->Lock(0, 0, &bytes, 0)) && bytes;

	if (ready)
	{
		float *const grid = (float *)bytes;

		for (int r = 0; r < kGridSide; r++)
		{
			for (int c = 0; c < kGridSide; c++)
			{
				grid[(r * kGridSide + c) * 2 + 0] = (float)c;
				grid[(r * kGridSide + c) * 2 + 1] = (float)r;
			}
		}

		places->Unlock();
		ready = SUCCEEDED(device->SetVertexDeclaration(inputDecl)) && SUCCEEDED(device->SetVertexShader(shader)) && SUCCEEDED(device->SetViewport(&view)) &&
			SUCCEEDED(device->SetRenderState(D3DRS_CLIPPING, FALSE));
	}

	Check(ready, "the device is set to run it over the grid's " + std::to_string(kGridCorners) + " corners");

	if (ready)
	{
		int grids = 0, ranAll = 0, placesRight = 0, picturesRight = 0, coloursRight = 0, foldsRight = 0, areasRight = 0;
		double worstPlace = 0.0, worstU = 0.0, worstV = 0.0;
		std::string placeWrong, pictureWrong, colourWrong, foldWrong, areaWrong;

		for (int rows = 1; rows <= AvPxWaterCard::kSheetMostSquares; rows++)
		{
			for (int cols = 1; cols <= AvPxWaterCard::kSheetMostSquares; cols++)
			{
				// A fall whose sheet has this grid (SheetGridFor: a square for each 2000 units begun, at most 15): the lip along the world's x or z, by
				// turns, and its picture repeating every 3000 units or stretched once over the record's own sheet, by turns, run part way down
				Fall fall = {};
				int const length = (cols - 1) * AvPxWaterCard::kSheetSquare + 1234, height = (rows - 1) * AvPxWaterCard::kSheetSquare + 777;

				fall.from = -37755;
				fall.to = fall.from + length;
				fall.topY = -16758;
				fall.bottomY = fall.topY + height;
				fall.at = 108424;
				fall.along = (cols + rows) % 2;
				fall.textureRepeat = (cols % 2) ? 3000 : 0;
				fall.textureFrom = fall.from - 500;
				fall.textureTo = fall.to + 700;
				fall.textureTop = fall.topY - 300;
				fall.textureBottom = fall.bottomY + 200;
				fall.alpha = 200;
				fall.scrolled = 777.25;

				AvPxWaterCard::SheetGrid const grid = AvPxWaterCard::SheetGridFor(length, height);
				ReadSheet sheet;
				grids++;

				if (grid.cols != cols || grid.rows != rows || !ReadBack(device, places, results, fall, &sheet))
				{
					continue;
				}

				ranAll++;

				double const acrossSize = fall.textureRepeat ? (double)fall.textureRepeat : (double)(fall.textureTo - fall.textureFrom);
				double const downSize = fall.textureRepeat ? (double)fall.textureRepeat : (double)(fall.textureBottom - fall.textureTop);
				bool place = true, picture = true, colour = true, fold = true;
				std::string const name = std::to_string(cols) + " x " + std::to_string(rows) + (fall.along ? " along z" : " along x");

				for (int r = 0; r < kGridSide; r++)
				{
					for (int c = 0; c < kGridSide; c++)
					{
						int const i = r * kGridSide + c;

						// Past the sheet: exactly on its last column or row, the same corner the card made there
						if (c > cols || r > rows)
						{
							int const same = (r < rows ? r : rows) * kGridSide + (c < cols ? c : cols);

							fold = fold && sheet.x[i] == sheet.x[same] && sheet.y[i] == sheet.y[same] && sheet.z[i] == sheet.z[same] &&
								sheet.corners[i].u == sheet.corners[same].u && sheet.corners[i].v == sheet.corners[same].v;
							continue;
						}

						// On the sheet: where the processor's sums put the corner, and its picture there
						int along = 0, y = 0;
						float u = 0.0f, v = 0.0f;

						SheetCorner(fall.from, length, fall.topY, height, grid, c, r, &along, &y);
						AvPxWaterCard::SheetPicture(along, y, fall.textureRepeat, fall.textureFrom, fall.textureTo, fall.textureTop, fall.textureBottom, fall.scrolled,
							&u, &v);

						double const wantX = fall.along == 0 ? along : fall.at, wantZ = fall.along == 0 ? fall.at : along;
						double const offPlace = fmax(fabs(sheet.x[i] - wantX), fmax(fabs(sheet.y[i] - y), fabs(sheet.z[i] - wantZ)));
						double const offU = fabs(sheet.corners[i].u - u), offV = fabs(sheet.corners[i].v - v);

						worstPlace = fmax(worstPlace, offPlace);
						worstU = fmax(worstU, offU * acrossSize);
						worstV = fmax(worstV, offV * downSize);

						// within one unit (the processor cuts to whole units, the card doesn't), and a little for the card's floats at these places
						place = place && offPlace <= 1.05;
						picture = picture && offU <= 1.05 / acrossSize && offV <= 1.05 / downSize;

						D3DCOLOR const got = sheet.corners[i].diffuse;
						colour = colour && (got & 0x00FFFFFF) == 0x00FFFFFF && abs((int)(got >> 24) - fall.alpha) <= 1;
					}
				}

				// The grid's 450 triangles, as the card draws them (AvPxFall_DrawSheet's order): exactly the sheet's own have area
				int withArea = 0, sheetsOwnWithArea = 0;

				for (int r = 0; r < kGridSquares; r++)
				{
					for (int c = 0; c < kGridSquares; c++)
					{
						int const i = r * kGridSide + c, below = i + kGridSide;
						bool const own = c < cols && r < rows;
						bool const first = TwiceTheArea(sheet, fall, i, i + 1, below) > 1.0, second = TwiceTheArea(sheet, fall, i + 1, below + 1, below) > 1.0;

						withArea += (first ? 1 : 0) + (second ? 1 : 0);
						sheetsOwnWithArea += own ? (first ? 1 : 0) + (second ? 1 : 0) : 0;
					}
				}

				bool const areas = withArea == 2 * cols * rows && sheetsOwnWithArea == 2 * cols * rows;

				placesRight += place ? 1 : 0;
				picturesRight += picture ? 1 : 0;
				coloursRight += colour ? 1 : 0;
				foldsRight += fold ? 1 : 0;
				areasRight += areas ? 1 : 0;

				// the first grid each one was wrong for, to say so
				std::string const first = " (first wrong: " + name + ")";

				placeWrong = (!place && placeWrong.empty()) ? first : placeWrong;
				pictureWrong = (!picture && pictureWrong.empty()) ? first : pictureWrong;
				colourWrong = (!colour && colourWrong.empty()) ? first : colourWrong;
				foldWrong = (!fold && foldWrong.empty()) ? first : foldWrong;

				if (!areas && areaWrong.empty())
				{
					areaWrong = " (first wrong: " + name + ", " + std::to_string(withArea) + " with area, " + std::to_string(sheetsOwnWithArea) + " of them its own, of " +
						std::to_string(2 * cols * rows) + ")";
				}
			}
		}

		char worst[160];
		snprintf(worst, sizeof(worst), "the furthest a corner was off: %.3f units; its picture, %.3f and %.3f units' worth", worstPlace, worstU, worstV);

		Check(grids == 225 && ranAll == 225, "the shader ran for every grid a sheet can have, 1 x 1 to 15 x 15 squares: " + std::to_string(ranAll) + " of " +
			std::to_string(grids));
		Check(placesRight == 225, "each corner of each sheet stands where the processor's sums put it, within a unit: " + std::to_string(placesRight) + " of 225 sheets" + placeWrong +
			"; " + worst);
		Check(picturesRight == 225, "and its picture place is the game's, within a unit's worth: " + std::to_string(picturesRight) + " of 225" + pictureWrong);
		Check(coloursRight == 225, "and its colour is the fall's, see-through and all: " + std::to_string(coloursRight) + " of 225" + colourWrong);
		Check(foldsRight == 225, "each corner past the sheet stands exactly on its last column or row: " + std::to_string(foldsRight) + " of 225" + foldWrong);
		Check(areasRight == 225, "so exactly the sheet's own 2 x cols x rows triangles have area, every one of them, and the rest none: " + std::to_string(areasRight) +
			" of 225" + areaWrong);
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
