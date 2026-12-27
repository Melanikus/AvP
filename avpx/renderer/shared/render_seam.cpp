// render_seam.cpp: the seam's walk through a render list, its Direct3D 9 renderer, and the renderer that draws nothing. render_seam.h
// says what the seam is for. Written 2026-12-03 for the AvP port. Modified 2026-12-15 for the AvP port: the renderer that draws nothing
// is back, with the headless game that calls it. Modified 2026-12-15 for the AvP port: built on Linux too; its Direct3D 9 renderer and the compare
// only with USE_D3D9. With any other renderer the seam draws only for a run with no screen, and every other list takes RenderList::Draw's own
// route, which draws through the renderer's R_ calls (-rendernew and -rendercompare are the Direct3D 9 renderer's words).

#include "render_seam.h"
#include "render_tripwire.h"
#include "RenderList.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "TextureManager.h"
#include "render_common.h"   // d3d on every system
#include "renderStates.h"    // RENDERSTATES
#ifdef USE_D3D9
#include "d3_func.h"
#endif
#include "logstring.h"
#include "texture_relief.h"
#include "platform_time.h"   // Platform_Milliseconds, the wall clock the lamps flicker by (timeGetTime on Windows)
#include <string>

bool RenderSeam_New = false;   // -rendernew: the game draws its lists through the seam (render_seam.h)
int  RenderSeam_CompareFrame = 0;   // -rendercompare=N: the frame compared; 0 for none
int  RenderSeam_CompareEvery = 0;   // -rendercompareevery=K: compared again every K frames; 0 for none
bool RenderSeam_DropCheck = false;   // -renderdropcheck: the seam leaves out every other polygon, so the compare must find a difference
bool RenderSeam_FixedTime = false;   // -renderfixedtime: the lamps flicker by the frames, not the wall clock
bool RenderSeam_DropSurface = false;   // -renderdropsurface: the seam's surface pass leaves out every other polygon
bool RenderSeam_DropLight = false;   // -renderdroplight: the seam's light total leaves out every other light
bool RenderSeam_SkipDrawing = false;   // -renderskipdrawing: the frame is not drawn (render_seam.h)
int  RenderSeam_ScreenAt = 0;   // -renderscreenat=N: the frame whose screen is saved; 0 for none
int  RenderSeam_ScreenEvery = 0;   // -renderscreenevery=K: saved again every K frames; 0 for none

// The level editor's own drawing modes (RenderList.cpp) and the game's record of the card's fill (d3_func.cpp)
extern bool EditorUntextured;
// EditorFillUntextured: the level editor's Untextured fill is on.
extern bool EditorFillUntextured;
// EditorDrawPolylines: the editor draws polygons as lines.
extern bool EditorDrawPolylines;
// CurrentRenderStates: the game's record of the card's settings.
extern RENDERSTATES CurrentRenderStates;
// GlobalFrameCounter: the game's count of frames.
extern int GlobalFrameCounter;

// THE SORT KEY. Each item of a render list packs what it is into one 32-bit number. These read it exactly as RenderList.cpp's own
// getters do (its get_command, get_commandType, get_texID, get_transType, get_filterType and get_texAddressType), with the same masks
// and shifts. A command uses bits 16 to 23 for its kind and bit 5 to say it's a command; a polygon uses bits 19 to 31 for its picture,
// 11 to 18 for how see-through it is, 8 to 10 for its filtering and 6 and 7 for its wrapping. If the two ever disagreed, the compare
// would show it as pixels that differ.
static inline bool     SortKey_IsCommand(uint32_t key)   { return ((key & 32u) >> 5) != 0; }
// SortKey_Command: a command's kind (bits 16 to 23).
static inline int      SortKey_Command(uint32_t key)     { return (int)((key & 16711680u) >> 16); }
// SortKey_Picture: a polygon's picture (bits 19 to 31).
static inline texID_t  SortKey_Picture(uint32_t key)     { return (texID_t)((key & 4294443008u) >> 19); }
// SortKey_SeeThrough: how see-through it is (bits 11 to 18).
static inline uint32_t SortKey_SeeThrough(uint32_t key)  { return (key & 522240u) >> 11; }
// SortKey_Filtering: its filtering (bits 8 to 10).
static inline uint32_t SortKey_Filtering(uint32_t key)   { return (key & 1792u) >> 8; }
// SortKey_Wrapping: its wrapping (bits 6 and 7).
static inline uint32_t SortKey_Wrapping(uint32_t key)    { return (key & 192u) >> 6; }

// RenderSeam_CanDrawNow: whether the seam may draw this list: not with relief heights, nor in the editor's untextured, line or
// wire-frame modes (those take the old route).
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
// block), and at the end puts it back, so the old route's own record of the card is still true after it. Built only with USE_D3D9.
namespace
{
#ifdef USE_D3D9
	// Direct3D9Renderer: the seam's renderer on Direct3D 9: each request made with the card's own calls, and the card put back after a
	// list.
	class Direct3D9Renderer : public RenderBackend
	{
	public:
		// BeginList: before a list: keeps the card's whole state to put back after it, finds the most triangles one draw takes, and sets the layout, the corners and the order. With no device, or no state kept, the list is not drawn through the seam.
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

		// ClearDepth: forgets the depth of everything drawn so far (RenderBackend, render_seam.h), on Direct3D 9.
		void ClearDepth() override
		{
			if (device)
			{
				device->Clear(0, NULL, D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
			}
		}

		// SetDepthWrites: whether what's drawn next writes its depth (RenderBackend, render_seam.h), on Direct3D 9.
		void SetDepthWrites(bool on) override
		{
			if (device && !(known.depth && known.depthWrites == on))
			{
				device->SetRenderState(D3DRS_ZWRITEENABLE, on ? TRUE : FALSE);
				known.depth = true;
				known.depthWrites = on;
			}
		}

		// SetPicture: the picture on a stage (RenderBackend, render_seam.h), on Direct3D 9.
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

		// SetSeeThrough: how what's drawn next mixes with what is there (RenderBackend, render_seam.h), on Direct3D 9.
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

		// SetFiltering: how a stage's picture is filtered (RenderBackend, render_seam.h), on Direct3D 9.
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

		// SetWrapping: what a stage does past its picture's edge (RenderBackend, render_seam.h), on Direct3D 9.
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

		// DrawTriangles: draws triangles from the list (RenderBackend, render_seam.h), on Direct3D 9.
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

		// ScreenClear: empties the picture drawn into (RenderBackend, render_seam.h), on Direct3D 9.
		void ScreenClear() override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
		}

		// ScreenShader: the game's shader pair a whole-screen pass draws with (RenderBackend, render_seam.h), on Direct3D 9.
		void ScreenShader(effectID_t effect) override
		{
			if (d3d.effectSystem) d3d.effectSystem->SetActive(effect);
		}

		// ScreenConstants: registers of four numbers each, from first (RenderBackend, render_seam.h), on Direct3D 9.
		void ScreenConstants(uint32_t first, const float *values, uint32_t count) override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->SetPixelShaderConstantF(first, values, count);
		}

		// ScreenPicture: a picture read exactly, pixel for pixel, held at its edges (RenderBackend, render_seam.h), on Direct3D 9.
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

		// ScreenStopReading: samplers 0 to samplers - 1 read nothing any more (RenderBackend, render_seam.h), on Direct3D 9.
		void ScreenStopReading(uint32_t samplers) override
		{
			for (uint32_t sampler = 0; d3d.lpD3DDevice && sampler < samplers; sampler++)
			{
				d3d.lpD3DDevice->SetTexture(sampler, NULL);
			}
		}

		// ScreenState: no depth; only the pixels the stencil marked, if asked; added on top, if asked (RenderBackend, render_seam.h), on Direct3D 9.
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

		// ScreenScissorOn: the scissor on or off (RenderBackend, render_seam.h), on Direct3D 9.
		void ScreenScissorOn(bool on) override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, on ? TRUE : FALSE);
		}

		// ScreenScissorPart: the part of the screen the scissor leaves (RenderBackend, render_seam.h), on Direct3D 9.
		void ScreenScissorPart(const RECT &part) override
		{
			if (d3d.lpD3DDevice) d3d.lpD3DDevice->SetScissorRect(&part);
		}

		// ScreenRectangle: the rectangle itself; gives the card's answer (RenderBackend, render_seam.h), on Direct3D 9.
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

		// EndList: after a list: the card is left as it was before BeginList (RenderBackend, render_seam.h), on Direct3D 9.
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

		// SetBlendState: sets one of the card's blend settings, only when it isn't what is known to be set already.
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
#endif   // USE_D3D9

	// THE RENDERER THAT DRAWS NOTHING: for a game with no screen. Every request is answered, and nothing is drawn.
	class NothingRenderer : public RenderBackend
	{
	public:
		// BeginList: nothing (the renderer that draws nothing).
		void BeginList(VertexDeclaration &, VertexBuffer &, IndexBuffer &) override {}
		// ClearDepth: nothing (the renderer that draws nothing).
		void ClearDepth() override {}
		// SetDepthWrites: nothing (the renderer that draws nothing).
		void SetDepthWrites(bool) override {}
		// SetPicture: nothing (the renderer that draws nothing).
		void SetPicture(uint32_t, texID_t) override {}
		// SetSeeThrough: nothing (the renderer that draws nothing).
		void SetSeeThrough(enum TRANSLUCENCY_TYPE, bool) override {}
		// SetFiltering: nothing (the renderer that draws nothing).
		void SetFiltering(uint32_t, enum FILTERING_MODE_ID) override {}
		// SetWrapping: nothing (the renderer that draws nothing).
		void SetWrapping(uint32_t, enum TEXTURE_ADDRESS_MODE) override {}
		// DrawTriangles: nothing (the renderer that draws nothing).
		void DrawTriangles(uint32_t, uint32_t, uint32_t) override {}
		// EndList: nothing (the renderer that draws nothing).
		void EndList() override {}
		// ScreenTarget: nothing (the renderer that draws nothing).
		void ScreenTarget(void *) override {}
		// ScreenClear: nothing (the renderer that draws nothing).
		void ScreenClear() override {}
		// ScreenShader: nothing (the renderer that draws nothing).
		void ScreenShader(effectID_t) override {}
		// ScreenConstants: nothing (the renderer that draws nothing).
		void ScreenConstants(uint32_t, const float *, uint32_t) override {}
		// ScreenPicture: nothing (the renderer that draws nothing).
		void ScreenPicture(uint32_t, void *) override {}
		// ScreenStopReading: nothing (the renderer that draws nothing).
		void ScreenStopReading(uint32_t) override {}
		// ScreenState: nothing (the renderer that draws nothing).
		void ScreenState(bool, bool) override {}
		// ScreenScissorOn: nothing (the renderer that draws nothing).
		void ScreenScissorOn(bool) override {}
		// ScreenScissorPart: nothing (the renderer that draws nothing).
		void ScreenScissorPart(const RECT &) override {}
		// ScreenRectangle: nothing drawn; gives back 0, which is S_OK (the renderer that draws nothing).
		long ScreenRectangle() override { return 0; }
	};
}

#ifdef USE_D3D9
// RenderSeam_Direct3D9: see render_seam.h.
RenderBackend &RenderSeam_Direct3D9()
{
	static Direct3D9Renderer renderer;
	return renderer;
}
#endif   // USE_D3D9

// RenderSeam_Nothing: see render_seam.h.
RenderBackend &RenderSeam_Nothing()
{
	static NothingRenderer renderer;
	return renderer;
}

// RenderSeam_FlickerSeconds: see render_seam.h.
double RenderSeam_FlickerSeconds()
{
	return RenderSeam_FixedTime ? (double)GlobalFrameCounter * 0.016 : (double)Platform_Milliseconds() / 1000.0;
}

// Set by the compare while it draws a list the old way, so that RenderList::Draw then takes its own route
static bool drawingTheOldWayForTheCompare = false;

// RenderSeam_DrawTheOldWay: see render_seam.h.
void RenderSeam_DrawTheOldWay(RenderList &list, int part)
{
	drawingTheOldWayForTheCompare = true;
	list.Draw((RenderList::Part)part);
	drawingTheOldWayForTheCompare = false;
}

// RenderSeam_TakeTheOpaqueDraw: see render_seam.h.
bool RenderSeam_TakeTheOpaqueDraw(RenderList &list, VertexDeclaration *declaration, bool withRelief, bool withHeight, bool backwards,
	bool onlyTinted, bool onlyTextured)
{
	// A run with no screen (-renderheadless, render_tripwire.h): the surface pass too goes to the renderer that draws nothing, or nowhere
	if (Headless)
	{
		if (declaration)
		{
			list.DrawOpaqueAgainThroughSeam(RenderSeam_Nothing(), *declaration, withRelief, withHeight);
		}

		return true;
	}

#ifndef USE_D3D9
	// no seam renderer but Direct3D 9's: the pass takes its own route
	(void)withRelief;
	(void)withHeight;
	(void)backwards;
	(void)onlyTinted;
	(void)onlyTextured;
	return false;
#else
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
#endif   // USE_D3D9
}

// RenderSeam_TakeTheDraw: see render_seam.h.
bool RenderSeam_TakeTheDraw(RenderList &list, int part, VertexDeclaration *declarationWithHeights)
{
	// A run with no screen (-renderheadless, render_tripwire.h): every list goes to the renderer that draws nothing. Added 2026-12-03
	// for the AvP port.
	if (Headless)
	{
		list.DrawThroughSeam(RenderSeam_Nothing(), (RenderList::Part)part);
		return true;
	}

#ifndef USE_D3D9
	// no seam renderer but Direct3D 9's, and no compare: the list takes RenderList::Draw's own route
	(void)declarationWithHeights;
	return false;
#else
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
#endif   // USE_D3D9
}
