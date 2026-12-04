// render_seam.cpp: the seam's walk through a render list, its Direct3D 9 renderer, and the renderer that draws nothing. render_seam.h
// says what the seam is for. Written 2026-12-03 for the AvP port.

#include "game_clock.h"   // the game's one clock (added 2026-12-03 for the AvP port)
#include "render_seam.h"
#include "RenderList.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "TextureManager.h"
#include "d3_func.h"
#include "logString.h"
#include "texture_relief.h"
#include <windows.h>
#include <mmsystem.h>   // timeGetTime, the wall clock the lamps flicker by
#include <string>
#include <map>
#include <utility>

bool RenderSeam_New = false;
int  RenderSeam_CompareFrame = 0;
int  RenderSeam_CompareEvery = 0;
bool RenderSeam_DropCheck = false;
bool RenderSeam_FixedTime = false;
bool RenderSeam_DropSurface = false;
bool RenderSeam_DropLight = false;
bool RenderSeam_InTheTick = false;
int  RenderSeam_TickDrawsAt = 0;
bool RenderSeam_TickDrawsCheck = false;
int  RenderSeam_RandomDrawsAt = 0;
bool RenderSeam_RoomsInTheTick = false;
int  RenderSeam_RoomsWrongFrom = 0;
bool RenderSeam_WaterInTheTick = false;
int  RenderSeam_WaterWrongFrom = 0;
bool RenderSeam_LightsInTheTick = false;
int  RenderSeam_LightsWrongFrom = 0;
bool RenderSeam_SkipDrawing = false;
bool RenderSeam_ModelsInTheTick = false;
int  RenderSeam_ModelsWrongFrom = 0;
bool RenderSeam_ParticlesInTheTick = false;
int  RenderSeam_ParticlesWrongFrom = 0;
bool RenderSeam_GunInTheTick = false;
int  RenderSeam_GunWrongFrom = 0;
bool RenderSeam_PlayerRandom = false;
int  RenderSeam_PlayerRandomWrongFrom = 0;
bool RenderSeam_FireInTheTick = false;
int  RenderSeam_FireWrongFrom = 0;
bool RenderSeam_RoomsOfEveryPlayer = false;
int  RenderSeam_RoomsOfEveryPlayerWrongFrom = 0;
int  RenderSeam_AnotherPlayerIn = -1;
int  RenderSeam_ExtraDrawingDraws = 0;
int  RenderSeam_ScreenAt = 0;
int  RenderSeam_ScreenEvery = 0;

// The level editor's own drawing modes (RenderList.cpp) and the game's record of the card's fill (d3_func.cpp)
extern bool EditorUntextured;
extern bool EditorFillUntextured;
extern bool EditorDrawPolylines;
extern RENDERSTATES CurrentRenderStates;
extern int GlobalFrameCounter;

// THE SORT KEY. Each item of a render list packs what it is into one 32-bit number. These read it exactly as RenderList.cpp's own
// getters do (its get_command, get_commandType, get_texID, get_transType, get_filterType and get_texAddressType), with the same masks
// and shifts. A command uses bits 16 to 23 for its kind and bit 5 to say it's a command; a polygon uses bits 19 to 31 for its picture,
// 11 to 18 for how see-through it is, 8 to 10 for its filtering and 6 and 7 for its wrapping. If the two ever disagreed, the compare
// would show it as pixels that differ.
static inline bool     SortKey_IsCommand(uint32_t key)   { return ((key & 32u) >> 5) != 0; }
static inline int      SortKey_Command(uint32_t key)     { return (int)((key & 16711680u) >> 16); }
static inline texID_t  SortKey_Picture(uint32_t key)     { return (texID_t)((key & 4294443008u) >> 19); }
static inline uint32_t SortKey_SeeThrough(uint32_t key)  { return (key & 522240u) >> 11; }
static inline uint32_t SortKey_Filtering(uint32_t key)   { return (key & 1792u) >> 8; }
static inline uint32_t SortKey_Wrapping(uint32_t key)    { return (key & 192u) >> 6; }

bool RenderSeam_CanDrawNow(VertexDeclaration *declarationWithHeights)
{
	return !declarationWithHeights && !EditorUntextured && !EditorFillUntextured && !EditorDrawPolylines && !CurrentRenderStates.WireFrameModeIsOn;
}

// THE WALK. The same decisions as RenderList::Draw's own loop, for the game's drawing (the editor's modes take the old route, see
// RenderSeam_CanDrawNow): which items this part of the list draws, and the stretch of see-through polygons that don't write depth (#177).
// Each decision becomes a request to the renderer, in the list's order.
void RenderList::DrawThroughSeam(RenderBackend &backend, Part part)
{
	if (!BuffersExist() || !*decl)
	{
		return;
	}

	bool depthWritesOff = false;          // the list's own commands turned depth writes off (the sky's stretch)
	bool seeThroughWithoutDepth = false;  // inside the stretch of see-through polygons drawn without writing depth
	bool stretchTurnedDepthOff = false;   // what that stretch turned off, and only that, goes back on
	bool const solidsBlend = R_SolidsBlendForTheCheats();
	uint32_t polygonsSeen = 0;            // for -renderdropcheck

	backend.BeginList(**decl, **vb, **ib);

	for (size_t i = 0; i < listIndex; i++)
	{
		RenderItem const *it = &Items[i];
		uint32_t const key = it->sortKey;

		if (SortKey_IsCommand(key))
		{
			switch (SortKey_Command(key))
			{
				case kCommandZClear:
					backend.ClearDepth();
					break;
				case kCommandZWriteEnable:
					backend.SetDepthWrites(true);
					depthWritesOff = false;
					stretchTurnedDepthOff = false;
					break;
				case kCommandZWriteDisable:
					backend.SetDepthWrites(false);
					depthWritesOff = true;
					stretchTurnedDepthOff = false;
					break;
				case kCommandSeeThroughWithoutDepth:
					seeThroughWithoutDepth = true;
					break;
				case kCommandSeeThroughWithDepth:
					seeThroughWithoutDepth = false;

					if (stretchTurnedDepthOff)
					{
						backend.SetDepthWrites(true);
						stretchTurnedDepthOff = false;
					}

					break;
			}

			continue;
		}

		uint32_t const triangles = (it->indexEnd - it->indexStart) / 3;
		bool const solid = SortKey_SeeThrough(key) == TRANSLUCENCY_OFF || depthWritesOff;

		if (!triangles || !(part == kEverything || (part == kSolid) == solid))
		{
			continue;
		}

		// In the stretch: depth writes off for a see-through polygon, back on for a solid one
		bool const wantDepthOff = !solid;

		if (seeThroughWithoutDepth && !depthWritesOff && wantDepthOff != stretchTurnedDepthOff)
		{
			stretchTurnedDepthOff = wantDepthOff;
			backend.SetDepthWrites(!wantDepthOff);
		}

		// -renderdropcheck: every other polygon is left out, so the compare has something it must find
		if (RenderSeam_DropCheck && (polygonsSeen++ & 1u))
		{
			continue;
		}

		backend.SetPicture(0, SortKey_Picture(key));
		backend.SetSeeThrough((enum TRANSLUCENCY_TYPE)SortKey_SeeThrough(key), solidsBlend);
		backend.SetFiltering(0, (enum FILTERING_MODE_ID)SortKey_Filtering(key));
		backend.SetWrapping(0, (enum TEXTURE_ADDRESS_MODE)SortKey_Wrapping(key));
		backend.DrawTriangles((**vb).GetSize(), it->indexStart, triangles);
	}

	// A stretch still open at the end of the list: depth writes go back on, for whatever's drawn next
	if (stretchTurnedDepthOff)
	{
		backend.SetDepthWrites(true);
	}

	backend.EndList();
}

// THE SURFACE PASS (DrawOpaqueAgain's forward pass, for per-pixel lighting): every solid polygon once more, into the surface pictures
// the lights read. With relief, each polygon's relief picture on stage 1, read the same way as its texture; with heights, its depth
// map on stage 2, wrapped the same way. The same order and the same choices as DrawOpaqueAgain's own loop.
void RenderList::DrawOpaqueAgainThroughSeam(RenderBackend &backend, VertexDeclaration &declaration, bool withRelief, bool withHeight)
{
	if (!BuffersExist())
	{
		return;
	}

	backend.BeginList(declaration, **vb, **ib);

	uint32_t polygonsSeen = 0;   // for -renderdropsurface

	for (size_t i = 0; i < listIndex; i++)
	{
		RenderItem const *it = &Items[i];
		uint32_t const key = it->sortKey;
		uint32_t const triangles = (it->indexEnd - it->indexStart) / 3;

		if (SortKey_IsCommand(key) || !triangles || SortKey_SeeThrough(key) != TRANSLUCENCY_OFF)
		{
			continue;
		}

		if (RenderSeam_DropSurface && (polygonsSeen++ & 1u))
		{
			continue;
		}

		texID_t const picture = SortKey_Picture(key);
		TEXTURE_ADDRESS_MODE const wrapping = SortKey_Wrapping(key) == TEXTURE_WRAP ? TEXTURE_WRAP : TEXTURE_CLAMP;
		FILTERING_MODE_ID const filtering = SortKey_Filtering(key) == FILTERING_BILINEAR_ON ? FILTERING_BILINEAR_ON : FILTERING_BILINEAR_OFF;

		backend.SetPicture(0, picture);
		backend.SetWrapping(0, wrapping);
		backend.SetFiltering(0, filtering);

		if (withRelief)
		{
			backend.SetPicture(1, textureRelief.PictureFor(picture));
			backend.SetWrapping(1, wrapping);
			backend.SetFiltering(1, filtering);
		}

		if (withHeight)
		{
			backend.SetPicture(2, textureRelief.HeightFor(picture));
			backend.SetWrapping(2, wrapping);
		}

		backend.DrawTriangles((**vb).GetSize(), it->indexStart, triangles);
	}

	backend.EndList();
}

// THE DIRECT3D 9 RENDERER. Written afresh: it keeps no record shared with the old route. It remembers what it has set during one list,
// so it doesn't set the same thing twice, and knows nothing at the start of a list. At the start it keeps the card's whole state (a state
// block), and at the end puts it back, so the old route's own record of the card is still true after it.
namespace
{
	class Direct3D9Renderer : public RenderBackend
	{
	public:
		void BeginList(VertexDeclaration &layout, VertexBuffer &corners, IndexBuffer &order) override
		{
			device = d3d.lpD3DDevice;
			before = 0;
			known = Known();

			if (!device)
			{
				return;
			}

			if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &before)))
			{
				before = 0;
				LogErrorString("render seam: the card's state couldn't be kept, so this list isn't drawn through the seam");
				device = 0;
				return;
			}

			// The most triangles the card takes in one draw (D3DCAPS9 MaxPrimitiveCount): a bigger draw fails and draws nothing
			D3DCAPS9 caps;
			mostTriangles = (SUCCEEDED(device->GetDeviceCaps(&caps)) && caps.MaxPrimitiveCount > 0) ? caps.MaxPrimitiveCount : 65535;

			layout.Set();
			corners.Set();
			order.Set();
		}

		void ClearDepth() override
		{
			if (device)
			{
				device->Clear(0, NULL, D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
			}
		}

		void SetDepthWrites(bool on) override
		{
			if (device && !(known.depth && known.depthWrites == on))
			{
				device->SetRenderState(D3DRS_ZWRITEENABLE, on ? TRUE : FALSE);
				known.depth = true;
				known.depthWrites = on;
			}
		}

		void SetPicture(uint32_t stage, texID_t picture) override
		{
			if (!device || stage >= kStages || (known.picture[stage] && known.pictureId[stage] == picture))
			{
				return;
			}

			device->SetTexture(stage, Tex_GetTexture(picture));
			known.picture[stage] = true;
			known.pictureId[stage] = picture;
		}

		void SetSeeThrough(enum TRANSLUCENCY_TYPE mode, bool solidsBlend) override
		{
			// How each kind mixes with what's already there: blending on or off, and the two factors
			BOOL on = TRUE;
			D3DBLEND source = D3DBLEND_ONE;
			D3DBLEND destination = D3DBLEND_ZERO;

			switch (mode)
			{
				case TRANSLUCENCY_OFF:
					if (solidsBlend)
					{
						source = D3DBLEND_INVSRCALPHA;
						destination = D3DBLEND_SRCALPHA;
					}
					else
					{
						on = FALSE;
					}
					break;
				case TRANSLUCENCY_NORMAL:          source = D3DBLEND_SRCALPHA;     destination = D3DBLEND_INVSRCALPHA; break;
				case TRANSLUCENCY_COLOUR:          source = D3DBLEND_ZERO;         destination = D3DBLEND_SRCCOLOR;    break;
				case TRANSLUCENCY_INVCOLOUR:       source = D3DBLEND_ZERO;         destination = D3DBLEND_INVSRCCOLOR; break;
				case TRANSLUCENCY_GLOWING:         source = D3DBLEND_SRCALPHA;     destination = D3DBLEND_ONE;         break;
				case TRANSLUCENCY_BRIGHTEN:        source = D3DBLEND_DESTCOLOR;    destination = D3DBLEND_ONE;         break;
				case TRANSLUCENCY_DARKENINGCOLOUR: source = D3DBLEND_INVDESTCOLOR; destination = D3DBLEND_ZERO;        break;
				default:
					// Any other kind changes nothing, as on the old route
					return;
			}

			SetBlendState(D3DRS_ALPHABLENDENABLE, (DWORD)on, known.blendOn);
			SetBlendState(D3DRS_SRCBLEND, (DWORD)source, known.blendSource);
			SetBlendState(D3DRS_DESTBLEND, (DWORD)destination, known.blendDestination);
		}

		void SetFiltering(uint32_t stage, enum FILTERING_MODE_ID filtering) override
		{
			if (!device || stage >= kStages || (known.filtering[stage] && known.filteringKind[stage] == filtering))
			{
				return;
			}

			D3DTEXTUREFILTERTYPE between;

			if (filtering == FILTERING_BILINEAR_OFF)
			{
				between = D3DTEXF_POINT;
			}
			else if (filtering == FILTERING_BILINEAR_ON)
			{
				between = D3DTEXF_LINEAR;
			}
			else
			{
				return;   // any other kind changes nothing, as on the old route
			}

			device->SetSamplerState(stage, D3DSAMP_MAGFILTER, between);
			device->SetSamplerState(stage, D3DSAMP_MINFILTER, between);
			known.filtering[stage] = true;
			known.filteringKind[stage] = filtering;
		}

		void SetWrapping(uint32_t stage, enum TEXTURE_ADDRESS_MODE wrapping) override
		{
			if (!device || stage >= kStages || (known.wrapping[stage] && known.wrappingKind[stage] == wrapping))
			{
				return;
			}

			D3DTEXTUREADDRESS past;

			if (wrapping == TEXTURE_WRAP)
			{
				past = D3DTADDRESS_WRAP;
			}
			else if (wrapping == TEXTURE_CLAMP)
			{
				past = D3DTADDRESS_CLAMP;
			}
			else
			{
				return;
			}

			device->SetSamplerState(stage, D3DSAMP_ADDRESSU, past);
			device->SetSamplerState(stage, D3DSAMP_ADDRESSV, past);
			device->SetSamplerState(stage, D3DSAMP_ADDRESSW, past);
			known.wrapping[stage] = true;
			known.wrappingKind[stage] = wrapping;
		}

		void DrawTriangles(uint32_t cornerCount, uint32_t startIndex, uint32_t triangles) override
		{
			if (!device)
			{
				return;
			}

			// In parts of at most the card's limit, three index numbers to a triangle
			while (triangles > 0)
			{
				uint32_t const now = triangles < mostTriangles ? triangles : mostTriangles;

				device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, cornerCount, startIndex, now);
				startIndex += now * 3;
				triangles -= now;
			}
		}

		// The whole-screen passes: each request is exactly the card's call the old code made at that point (pixel_lights.cpp), on the
		// device as it is now, keeping nothing
		void ScreenTarget(void *surface) override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->SetRenderTarget(0, (IDirect3DSurface9 *)surface);
		}

		void ScreenClear() override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
		}

		void ScreenShader(effectID_t effect) override
		{
			if (d3d.effectSystem) d3d.effectSystem->SetActive(effect);
		}

		void ScreenConstants(uint32_t first, const float *values, uint32_t count) override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->SetPixelShaderConstantF(first, values, count);
		}

		void ScreenPicture(uint32_t sampler, void *picture) override
		{
			IDirect3DDevice9 *const card = d3d.lpD3DDevice;

			if (!card)
			{
				return;
			}

			card->SetTexture(sampler, (IDirect3DTexture9 *)picture);
			card->SetSamplerState(sampler, D3DSAMP_MINFILTER, D3DTEXF_POINT);
			card->SetSamplerState(sampler, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
			card->SetSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
			card->SetSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
			card->SetSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		}

		void ScreenStopReading(uint32_t samplers) override
		{
			for (uint32_t sampler = 0; d3d.lpD3DDevice && sampler < samplers; sampler++)
			{
				d3d.lpD3DDevice->SetTexture(sampler, NULL);
			}
		}

		void ScreenState(bool onMarksOnly, bool adding) override
		{
			IDirect3DDevice9 *const card = d3d.lpD3DDevice;

			if (!card)
			{
				return;
			}

			card->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
			card->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
			card->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
			card->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
			card->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
			card->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, FALSE);
			card->SetRenderState(D3DRS_STENCILENABLE, onMarksOnly ? TRUE : FALSE);
			card->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
			card->SetRenderState(D3DRS_STENCILREF, 0);
			card->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			card->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			card->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			card->SetRenderState(D3DRS_ALPHABLENDENABLE, adding ? TRUE : FALSE);
			card->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
			card->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		}

		void ScreenScissorOn(bool on) override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, on ? TRUE : FALSE);
		}

		void ScreenScissorPart(const RECT &part) override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->SetScissorRect(&part);
		}

		long ScreenRectangle() override
		{
			// The whole screen, corner for corner as pixel_lights.cpp's DrawRectangle has it (its shader leaves the corners where they are)
			D3DLVERTEX const corners[4] =
			{
				{ -1.0f,  1.0f, 0.0f, 0, 0, 0.0f, 0.0f },
				{  1.0f,  1.0f, 0.0f, 0, 0, 1.0f, 0.0f },
				{ -1.0f, -1.0f, 0.0f, 0, 0, 0.0f, 1.0f },
				{  1.0f, -1.0f, 0.0f, 0, 0, 1.0f, 1.0f },
			};

			if (!d3d.lpD3DDevice || !d3d.mainDecl)
			{
				return E_FAIL;
			}

			d3d.mainDecl->Set();
			return d3d.lpD3DDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(D3DLVERTEX));
		}

		void EndList() override
		{
			if (before)
			{
				before->Apply();
				before->Release();
				before = 0;
			}

			device = 0;
		}

	private:
		static const uint32_t kStages = 8;

		// What this renderer has set during the list it's drawing. Nothing is known at a list's start.
		struct Known
		{
			bool depth = false;
			bool depthWrites = false;
			bool picture[kStages] = {};
			texID_t pictureId[kStages] = {};
			bool filtering[kStages] = {};
			FILTERING_MODE_ID filteringKind[kStages] = {};
			bool wrapping[kStages] = {};
			TEXTURE_ADDRESS_MODE wrappingKind[kStages] = {};
			// For the three blend settings: -1 until set, then the value set
			long long blendOn = -1;
			long long blendSource = -1;
			long long blendDestination = -1;
		};

		void SetBlendState(D3DRENDERSTATETYPE which, DWORD value, long long &knownValue)
		{
			if (device && knownValue != (long long)value)
			{
				device->SetRenderState(which, value);
				knownValue = (long long)value;
			}
		}

		IDirect3DDevice9 *device = 0;
		IDirect3DStateBlock9 *before = 0;
		uint32_t mostTriangles = 65535;
		Known known;
	};

	// THE RENDERER THAT DRAWS NOTHING: for a game with no screen. Every request is answered, and nothing is drawn.
	class NothingRenderer : public RenderBackend
	{
	public:
		void BeginList(VertexDeclaration &, VertexBuffer &, IndexBuffer &) override {}
		void ClearDepth() override {}
		void SetDepthWrites(bool) override {}
		void SetPicture(uint32_t, texID_t) override {}
		void SetSeeThrough(enum TRANSLUCENCY_TYPE, bool) override {}
		void SetFiltering(uint32_t, enum FILTERING_MODE_ID) override {}
		void SetWrapping(uint32_t, enum TEXTURE_ADDRESS_MODE) override {}
		void DrawTriangles(uint32_t, uint32_t, uint32_t) override {}
		void EndList() override {}
		void ScreenTarget(void *) override {}
		void ScreenClear() override {}
		void ScreenShader(effectID_t) override {}
		void ScreenConstants(uint32_t, const float *, uint32_t) override {}
		void ScreenPicture(uint32_t, void *) override {}
		void ScreenStopReading(uint32_t) override {}
		void ScreenState(bool, bool) override {}
		void ScreenScissorOn(bool) override {}
		void ScreenScissorPart(const RECT &) override {}
		long ScreenRectangle() override { return 0; }
	};
}

RenderBackend &RenderSeam_Direct3D9()
{
	static Direct3D9Renderer renderer;
	return renderer;
}

RenderBackend &RenderSeam_Nothing()
{
	static NothingRenderer renderer;
	return renderer;
}

// The tick's drawing, counted: (list, place in AvPx.exe) to how many items, from the start of the level to frame -rendertickdraws=N
static std::map<std::pair<std::string, uintptr_t>, unsigned long> tickDraws;
static bool tickDrawsSaid = false;

void RenderSeam_NoteATickDraw(const char *list, void *caller)
{
	if (tickDrawsSaid || RenderSeam_TickDrawsAt <= 0)
	{
		return;
	}

	uintptr_t const start = (uintptr_t)GetModuleHandleA(NULL);
	tickDraws[std::make_pair(std::string(list ? list : "?"), (uintptr_t)caller - start)]++;
}

void RenderSeam_NoteARandomDraw(const char *ring, void *caller)
{
	if (tickDrawsSaid || RenderSeam_RandomDrawsAt <= 0 || (RenderSeam_InTheTick && !RenderSeam_TickDrawsCheck))
	{
		return;
	}

	uintptr_t const start = (uintptr_t)GetModuleHandleA(NULL);
	tickDraws[std::make_pair(std::string("random ") + ring, (uintptr_t)caller - start)]++;
}

// Says the table once, at the first list drawn on frame -rendertickdraws=N or after
static void SayTheTickDraws()
{
	int const at = RenderSeam_TickDrawsAt > 0 ? RenderSeam_TickDrawsAt : RenderSeam_RandomDrawsAt;

	if (tickDrawsSaid || at <= 0 || GlobalFrameCounter < at)
	{
		return;
	}

	tickDrawsSaid = true;

	unsigned long total = 0;

	for (auto const &kept : tickDraws)
	{
		char line[160];

		_snprintf(line, sizeof(line) - 1, "render seam: %s, %s got %lu items from AvPx.exe+%IX",
			RenderSeam_TickDrawsCheck ? "in the tick or not (-rendertickdrawscheck)" : "during the tick", kept.first.first.c_str(),
			kept.second, (size_t)kept.first.second);
		line[sizeof(line) - 1] = 0;
		LogString(line);
		total += kept.second;
	}

	LogString("render seam: during the tick, " + std::to_string(total) + " items in all from " + std::to_string(tickDraws.size()) +
		" places, up to frame " + std::to_string(GlobalFrameCounter));
}

// The sim's step after the tick (render_seam.h)
extern void AllNewModuleHandler(void);
extern void D3D_WaterInTheTick(int lift);
extern void UpdateRunTimeLights_InTheTick(bool wrong);
extern void LightBlockDeallocation(void);
extern void HModels_UpdateInTheSimStep(bool twice);
extern void Particles_UpdateInTheSimStep(bool wrong);
extern void Decals_Grow(void);
extern void Fire_UpdateInTheSimStep(bool wrong);
extern void DoObjectVisibilities(void);
extern char *ModuleCurrVisArray;
extern int ModuleArraySize;
extern void Module_MarkEveryPlayersRooms(bool on);
extern void Module_TellAnotherPlayersRoom(int index);
extern void Module_SayTheRooms(char *line, int size);

void RenderSeam_SimStepAfterTheTick()
{
	// The rooms in play first: the water and the lights look at the things in play, which the rooms decide
	if (RenderSeam_RoomsInTheTick)
	{
		// Whose rooms are in play, told to the rooms' handler before it runs: every player's with -renderroomsofeveryplayer (this machine's
		// player's alone again from its control's frame), and a test's other player with -renderanotherplayerin (module.h)
		bool const everyWrong = RenderSeam_RoomsOfEveryPlayerWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_RoomsOfEveryPlayerWrongFrom;

		Module_MarkEveryPlayersRooms(RenderSeam_RoomsOfEveryPlayer && !everyWrong);
		Module_TellAnotherPlayersRoom(RenderSeam_AnotherPlayerIn);

		AllNewModuleHandler();

		// Every 300 frames, which rooms are in play: two machines with the switch must say the same
		if ((RenderSeam_RoomsOfEveryPlayer || RenderSeam_AnotherPlayerIn >= 0) && GlobalFrameCounter % 300 == 0)
		{
			char line[256];

			Module_SayTheRooms(line, (int)sizeof(line));
			LogString("render seam: rooms at frame " + std::to_string(GlobalFrameCounter) + ": " + line);
		}

		// -renderroomswrong (the control): no room in view, and the things in them made far again
		if (RenderSeam_RoomsWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_RoomsWrongFrom && ModuleCurrVisArray)
		{
			for (int i = 0; i < ModuleArraySize; i++)
			{
				ModuleCurrVisArray[i] = 0;
			}

			DoObjectVisibilities();
		}
	}

	if (RenderSeam_WaterInTheTick)
	{
		bool const wrong = RenderSeam_WaterWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_WaterWrongFrom;

		D3D_WaterInTheTick(wrong ? -100000 : 0);
	}

	// The lights last: where each is follows its thing, which the rooms may just have brought into play
	if (RenderSeam_LightsInTheTick)
	{
		bool const wrong = RenderSeam_LightsWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_LightsWrongFrom;

		UpdateRunTimeLights_InTheTick(wrong);
	}

	// The models last: they move with the things in play, and the rooms decide which are in play
	if (RenderSeam_ModelsInTheTick)
	{
		bool const twice = RenderSeam_ModelsWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_ModelsWrongFrom;

		HModels_UpdateInTheSimStep(twice);
	}

	// The effects after the models, as the drawing had them: a severed part's gore spray, in the models' update, makes blood particles
	if (RenderSeam_ParticlesInTheTick)
	{
		bool const wrong = RenderSeam_ParticlesWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_ParticlesWrongFrom;

		Particles_UpdateInTheSimStep(wrong);
		Decals_Grow();
	}

	// A burning thing's fire last: the drawing made it after the effects had moved, so its new particles first move next frame
	if (RenderSeam_FireInTheTick)
	{
		bool const wrong = RenderSeam_FireWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_FireWrongFrom;

		Fire_UpdateInTheSimStep(wrong);
	}
}

// The sim's step before the tick (render_seam.h)
void RenderSeam_SimStepBeforeTheTick()
{
	// The last frame's short-lived lights (a muzzle flash, a fire's glow) go before the tick, which reads the lights there are. Nothing
	// makes or reads a light between the end of the drawn frame, where they went before, and here.
	if (RenderSeam_LightsInTheTick)
	{
		LightBlockDeallocation();
	}
}

double RenderSeam_FlickerSeconds()
{
	// The looks clock (game_clock.h), which follows the frames under -renderfixedtime
	return GameClock_LooksSeconds();
}

// Set by the compare while it draws a list the old way, so that RenderList::Draw then takes its own route
static bool drawingTheOldWayForTheCompare = false;

void RenderSeam_DrawTheOldWay(RenderList &list, int part)
{
	drawingTheOldWayForTheCompare = true;
	list.Draw((RenderList::Part)part);
	drawingTheOldWayForTheCompare = false;
}

bool RenderSeam_TakeTheOpaqueDraw(RenderList &list, VertexDeclaration *declaration, bool withRelief, bool withHeight, bool backwards,
	bool onlyTinted, bool onlyTextured)
{
	if (!RenderSeam_New || !declaration || backwards || onlyTinted || onlyTextured)
	{
		return false;
	}

	static bool said = false;

	if (!said)
	{
		said = true;
		LogString("render seam: the surface pass goes through the seam, from frame " + std::to_string(GlobalFrameCounter) +
			(withRelief ? " (with relief)" : "") + (RenderSeam_DropSurface ? " (-renderdropsurface: every other polygon left out)" : ""));
	}

	list.DrawOpaqueAgainThroughSeam(RenderSeam_Direct3D9(), *declaration, withRelief, withHeight);
	return true;
}

bool RenderSeam_TakeTheDraw(RenderList &list, int part, VertexDeclaration *declarationWithHeights)
{
	SayTheTickDraws();

	if (drawingTheOldWayForTheCompare || !RenderSeam_CanDrawNow(declarationWithHeights))
	{
		return false;
	}

	bool const askedFrame = RenderSeam_CompareFrame > 0 && GlobalFrameCounter == RenderSeam_CompareFrame;
	bool const everyKth = RenderSeam_CompareEvery > 0 && GlobalFrameCounter > 0 && GlobalFrameCounter % RenderSeam_CompareEvery == 0;

	if (askedFrame || everyKth)
	{
		RenderSeam_CompareTheList(list, part);
	}

	if (!RenderSeam_New)
	{
		return false;
	}

	list.DrawThroughSeam(RenderSeam_Direct3D9(), (RenderList::Part)part);
	return true;
}
