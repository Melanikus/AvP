// render_tripwire_device.h: made by tools/gen-tripwire.js from the Windows SDK 10.0.26100.0's d3d9.h (IDirect3DDevice9, 119 methods; IDirect3DTexture9, 22).
// Not written by hand: run the tool again, never edit this. Stand-ins for the card that refuse everything and count each call, for the
// tests that need one (one_pixel_picture_test.cpp): its includer defines Tripwire_Note(int call, void *where) and
// Tripwire_NoteTexture(int call, void *where) before it.

#define TRIPWIRE_CALLS 119

// TripwireCallNames: the name of each counted call, by the number Tripwire_Note is given for it
static const char *const TripwireCallNames[TRIPWIRE_CALLS] =
{
	"QueryInterface",
	"AddRef",
	"Release",
	"TestCooperativeLevel",
	"GetAvailableTextureMem",
	"EvictManagedResources",
	"GetDirect3D",
	"GetDeviceCaps",
	"GetDisplayMode",
	"GetCreationParameters",
	"SetCursorProperties",
	"SetCursorPosition",
	"ShowCursor",
	"CreateAdditionalSwapChain",
	"GetSwapChain",
	"GetNumberOfSwapChains",
	"Reset",
	"Present",
	"GetBackBuffer",
	"GetRasterStatus",
	"SetDialogBoxMode",
	"SetGammaRamp",
	"GetGammaRamp",
	"CreateTexture",
	"CreateVolumeTexture",
	"CreateCubeTexture",
	"CreateVertexBuffer",
	"CreateIndexBuffer",
	"CreateRenderTarget",
	"CreateDepthStencilSurface",
	"UpdateSurface",
	"UpdateTexture",
	"GetRenderTargetData",
	"GetFrontBufferData",
	"StretchRect",
	"ColorFill",
	"CreateOffscreenPlainSurface",
	"SetRenderTarget",
	"GetRenderTarget",
	"SetDepthStencilSurface",
	"GetDepthStencilSurface",
	"BeginScene",
	"EndScene",
	"Clear",
	"SetTransform",
	"GetTransform",
	"MultiplyTransform",
	"SetViewport",
	"GetViewport",
	"SetMaterial",
	"GetMaterial",
	"SetLight",
	"GetLight",
	"LightEnable",
	"GetLightEnable",
	"SetClipPlane",
	"GetClipPlane",
	"SetRenderState",
	"GetRenderState",
	"CreateStateBlock",
	"BeginStateBlock",
	"EndStateBlock",
	"SetClipStatus",
	"GetClipStatus",
	"GetTexture",
	"SetTexture",
	"GetTextureStageState",
	"SetTextureStageState",
	"GetSamplerState",
	"SetSamplerState",
	"ValidateDevice",
	"SetPaletteEntries",
	"GetPaletteEntries",
	"SetCurrentTexturePalette",
	"GetCurrentTexturePalette",
	"SetScissorRect",
	"GetScissorRect",
	"SetSoftwareVertexProcessing",
	"GetSoftwareVertexProcessing",
	"SetNPatchMode",
	"GetNPatchMode",
	"DrawPrimitive",
	"DrawIndexedPrimitive",
	"DrawPrimitiveUP",
	"DrawIndexedPrimitiveUP",
	"ProcessVertices",
	"CreateVertexDeclaration",
	"SetVertexDeclaration",
	"GetVertexDeclaration",
	"SetFVF",
	"GetFVF",
	"CreateVertexShader",
	"SetVertexShader",
	"GetVertexShader",
	"SetVertexShaderConstantF",
	"GetVertexShaderConstantF",
	"SetVertexShaderConstantI",
	"GetVertexShaderConstantI",
	"SetVertexShaderConstantB",
	"GetVertexShaderConstantB",
	"SetStreamSource",
	"GetStreamSource",
	"SetStreamSourceFreq",
	"GetStreamSourceFreq",
	"SetIndices",
	"GetIndices",
	"CreatePixelShader",
	"SetPixelShader",
	"GetPixelShader",
	"SetPixelShaderConstantF",
	"GetPixelShaderConstantF",
	"SetPixelShaderConstantI",
	"GetPixelShaderConstantI",
	"SetPixelShaderConstantB",
	"GetPixelShaderConstantB",
	"DrawRectPatch",
	"DrawTriPatch",
	"DeletePatch",
	"CreateQuery"
};

// TripwireDevice: a stand-in IDirect3DDevice9 whose every method is counted (Tripwire_Note) and refused
class TripwireDevice : public IDirect3DDevice9
{
public:
	// QueryInterface: counted as call 0; sets ppvObj to null; gives back E_NOINTERFACE
	STDMETHOD(QueryInterface)(REFIID riid, void** ppvObj)
	{
		Tripwire_Note(0, _ReturnAddress());
		if (ppvObj) { *ppvObj = NULL; }
		(void)riid;
		return E_NOINTERFACE;
	}

	// AddRef: counted as call 1; gives back 1
	STDMETHOD_(ULONG, AddRef)()
	{
		Tripwire_Note(1, _ReturnAddress());
		return 1;
	}

	// Release: counted as call 2; gives back 1
	STDMETHOD_(ULONG, Release)()
	{
		Tripwire_Note(2, _ReturnAddress());
		return 1;
	}

	// TestCooperativeLevel: counted as call 3; gives back D3DERR_INVALIDCALL
	STDMETHOD(TestCooperativeLevel)()
	{
		Tripwire_Note(3, _ReturnAddress());
		return D3DERR_INVALIDCALL;
	}

	// GetAvailableTextureMem: counted as call 4; gives back 0
	STDMETHOD_(UINT, GetAvailableTextureMem)()
	{
		Tripwire_Note(4, _ReturnAddress());
		return 0;
	}

	// EvictManagedResources: counted as call 5; gives back D3DERR_INVALIDCALL
	STDMETHOD(EvictManagedResources)()
	{
		Tripwire_Note(5, _ReturnAddress());
		return D3DERR_INVALIDCALL;
	}

	// GetDirect3D: counted as call 6; sets ppD3D9 to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetDirect3D)(IDirect3D9** ppD3D9)
	{
		Tripwire_Note(6, _ReturnAddress());
		if (ppD3D9) { *ppD3D9 = NULL; }
		return D3DERR_INVALIDCALL;
	}

	// GetDeviceCaps: counted as call 7; zeroes pCaps; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetDeviceCaps)(D3DCAPS9* pCaps)
	{
		Tripwire_Note(7, _ReturnAddress());
		if (pCaps) { memset(pCaps, 0, sizeof(*pCaps)); }
		return D3DERR_INVALIDCALL;
	}

	// GetDisplayMode: counted as call 8; zeroes pMode; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetDisplayMode)(UINT iSwapChain, D3DDISPLAYMODE* pMode)
	{
		Tripwire_Note(8, _ReturnAddress());
		if (pMode) { memset(pMode, 0, sizeof(*pMode)); }
		(void)iSwapChain;
		return D3DERR_INVALIDCALL;
	}

	// GetCreationParameters: counted as call 9; zeroes pParameters; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetCreationParameters)(D3DDEVICE_CREATION_PARAMETERS * pParameters)
	{
		Tripwire_Note(9, _ReturnAddress());
		if (pParameters) { memset(pParameters, 0, sizeof(*pParameters)); }
		return D3DERR_INVALIDCALL;
	}

	// SetCursorProperties: counted as call 10; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetCursorProperties)(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9* pCursorBitmap)
	{
		Tripwire_Note(10, _ReturnAddress());
		(void)XHotSpot;
		(void)YHotSpot;
		(void)pCursorBitmap;
		return D3DERR_INVALIDCALL;
	}

	// SetCursorPosition: counted as call 11; gives back nothing
	STDMETHOD_(void, SetCursorPosition)(int X, int Y, DWORD Flags)
	{
		Tripwire_Note(11, _ReturnAddress());
		(void)X;
		(void)Y;
		(void)Flags;
	}

	// ShowCursor: counted as call 12; gives back FALSE
	STDMETHOD_(BOOL, ShowCursor)(BOOL bShow)
	{
		Tripwire_Note(12, _ReturnAddress());
		(void)bShow;
		return FALSE;
	}

	// CreateAdditionalSwapChain: counted as call 13; sets pSwapChain to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateAdditionalSwapChain)(D3DPRESENT_PARAMETERS* pPresentationParameters, IDirect3DSwapChain9** pSwapChain)
	{
		Tripwire_Note(13, _ReturnAddress());
		if (pSwapChain) { *pSwapChain = NULL; }
		(void)pPresentationParameters;
		return D3DERR_INVALIDCALL;
	}

	// GetSwapChain: counted as call 14; sets pSwapChain to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetSwapChain)(UINT iSwapChain, IDirect3DSwapChain9** pSwapChain)
	{
		Tripwire_Note(14, _ReturnAddress());
		if (pSwapChain) { *pSwapChain = NULL; }
		(void)iSwapChain;
		return D3DERR_INVALIDCALL;
	}

	// GetNumberOfSwapChains: counted as call 15; gives back 0
	STDMETHOD_(UINT, GetNumberOfSwapChains)()
	{
		Tripwire_Note(15, _ReturnAddress());
		return 0;
	}

	// Reset: counted as call 16; gives back D3DERR_INVALIDCALL
	STDMETHOD(Reset)(D3DPRESENT_PARAMETERS* pPresentationParameters)
	{
		Tripwire_Note(16, _ReturnAddress());
		(void)pPresentationParameters;
		return D3DERR_INVALIDCALL;
	}

	// Present: counted as call 17; gives back D3DERR_INVALIDCALL
	STDMETHOD(Present)(CONST RECT* pSourceRect, CONST RECT* pDestRect, HWND hDestWindowOverride, CONST RGNDATA* pDirtyRegion)
	{
		Tripwire_Note(17, _ReturnAddress());
		(void)pSourceRect;
		(void)pDestRect;
		(void)hDestWindowOverride;
		(void)pDirtyRegion;
		return D3DERR_INVALIDCALL;
	}

	// GetBackBuffer: counted as call 18; sets ppBackBuffer to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetBackBuffer)(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface9** ppBackBuffer)
	{
		Tripwire_Note(18, _ReturnAddress());
		if (ppBackBuffer) { *ppBackBuffer = NULL; }
		(void)iSwapChain;
		(void)iBackBuffer;
		(void)Type;
		return D3DERR_INVALIDCALL;
	}

	// GetRasterStatus: counted as call 19; zeroes pRasterStatus; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetRasterStatus)(UINT iSwapChain, D3DRASTER_STATUS* pRasterStatus)
	{
		Tripwire_Note(19, _ReturnAddress());
		if (pRasterStatus) { memset(pRasterStatus, 0, sizeof(*pRasterStatus)); }
		(void)iSwapChain;
		return D3DERR_INVALIDCALL;
	}

	// SetDialogBoxMode: counted as call 20; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetDialogBoxMode)(BOOL bEnableDialogs)
	{
		Tripwire_Note(20, _ReturnAddress());
		(void)bEnableDialogs;
		return D3DERR_INVALIDCALL;
	}

	// SetGammaRamp: counted as call 21; gives back nothing
	STDMETHOD_(void, SetGammaRamp)(UINT iSwapChain, DWORD Flags, CONST D3DGAMMARAMP* pRamp)
	{
		Tripwire_Note(21, _ReturnAddress());
		(void)iSwapChain;
		(void)Flags;
		(void)pRamp;
	}

	// GetGammaRamp: counted as call 22; zeroes pRamp; gives back nothing
	STDMETHOD_(void, GetGammaRamp)(UINT iSwapChain, D3DGAMMARAMP* pRamp)
	{
		Tripwire_Note(22, _ReturnAddress());
		if (pRamp) { memset(pRamp, 0, sizeof(*pRamp)); }
		(void)iSwapChain;
	}

	// CreateTexture: counted as call 23; sets ppTexture to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateTexture)(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* pSharedHandle)
	{
		Tripwire_Note(23, _ReturnAddress());
		if (ppTexture) { *ppTexture = NULL; }
		(void)Width;
		(void)Height;
		(void)Levels;
		(void)Usage;
		(void)Format;
		(void)Pool;
		(void)pSharedHandle;
		return D3DERR_INVALIDCALL;
	}

	// CreateVolumeTexture: counted as call 24; sets ppVolumeTexture to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateVolumeTexture)(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE* pSharedHandle)
	{
		Tripwire_Note(24, _ReturnAddress());
		if (ppVolumeTexture) { *ppVolumeTexture = NULL; }
		(void)Width;
		(void)Height;
		(void)Depth;
		(void)Levels;
		(void)Usage;
		(void)Format;
		(void)Pool;
		(void)pSharedHandle;
		return D3DERR_INVALIDCALL;
	}

	// CreateCubeTexture: counted as call 25; sets ppCubeTexture to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateCubeTexture)(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture9** ppCubeTexture, HANDLE* pSharedHandle)
	{
		Tripwire_Note(25, _ReturnAddress());
		if (ppCubeTexture) { *ppCubeTexture = NULL; }
		(void)EdgeLength;
		(void)Levels;
		(void)Usage;
		(void)Format;
		(void)Pool;
		(void)pSharedHandle;
		return D3DERR_INVALIDCALL;
	}

	// CreateVertexBuffer: counted as call 26; sets ppVertexBuffer to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateVertexBuffer)(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle)
	{
		Tripwire_Note(26, _ReturnAddress());
		if (ppVertexBuffer) { *ppVertexBuffer = NULL; }
		(void)Length;
		(void)Usage;
		(void)FVF;
		(void)Pool;
		(void)pSharedHandle;
		return D3DERR_INVALIDCALL;
	}

	// CreateIndexBuffer: counted as call 27; sets ppIndexBuffer to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateIndexBuffer)(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE* pSharedHandle)
	{
		Tripwire_Note(27, _ReturnAddress());
		if (ppIndexBuffer) { *ppIndexBuffer = NULL; }
		(void)Length;
		(void)Usage;
		(void)Format;
		(void)Pool;
		(void)pSharedHandle;
		return D3DERR_INVALIDCALL;
	}

	// CreateRenderTarget: counted as call 28; sets ppSurface to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateRenderTarget)(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Lockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)
	{
		Tripwire_Note(28, _ReturnAddress());
		if (ppSurface) { *ppSurface = NULL; }
		(void)Width;
		(void)Height;
		(void)Format;
		(void)MultiSample;
		(void)MultisampleQuality;
		(void)Lockable;
		(void)pSharedHandle;
		return D3DERR_INVALIDCALL;
	}

	// CreateDepthStencilSurface: counted as call 29; sets ppSurface to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateDepthStencilSurface)(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Discard, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)
	{
		Tripwire_Note(29, _ReturnAddress());
		if (ppSurface) { *ppSurface = NULL; }
		(void)Width;
		(void)Height;
		(void)Format;
		(void)MultiSample;
		(void)MultisampleQuality;
		(void)Discard;
		(void)pSharedHandle;
		return D3DERR_INVALIDCALL;
	}

	// UpdateSurface: counted as call 30; gives back D3DERR_INVALIDCALL
	STDMETHOD(UpdateSurface)(IDirect3DSurface9* pSourceSurface, CONST RECT* pSourceRect, IDirect3DSurface9* pDestinationSurface, CONST POINT* pDestPoint)
	{
		Tripwire_Note(30, _ReturnAddress());
		(void)pSourceSurface;
		(void)pSourceRect;
		(void)pDestinationSurface;
		(void)pDestPoint;
		return D3DERR_INVALIDCALL;
	}

	// UpdateTexture: counted as call 31; gives back D3DERR_INVALIDCALL
	STDMETHOD(UpdateTexture)(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture)
	{
		Tripwire_Note(31, _ReturnAddress());
		(void)pSourceTexture;
		(void)pDestinationTexture;
		return D3DERR_INVALIDCALL;
	}

	// GetRenderTargetData: counted as call 32; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetRenderTargetData)(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface)
	{
		Tripwire_Note(32, _ReturnAddress());
		(void)pRenderTarget;
		(void)pDestSurface;
		return D3DERR_INVALIDCALL;
	}

	// GetFrontBufferData: counted as call 33; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetFrontBufferData)(UINT iSwapChain, IDirect3DSurface9* pDestSurface)
	{
		Tripwire_Note(33, _ReturnAddress());
		(void)iSwapChain;
		(void)pDestSurface;
		return D3DERR_INVALIDCALL;
	}

	// StretchRect: counted as call 34; gives back D3DERR_INVALIDCALL
	STDMETHOD(StretchRect)(IDirect3DSurface9* pSourceSurface, CONST RECT* pSourceRect, IDirect3DSurface9* pDestSurface, CONST RECT* pDestRect, D3DTEXTUREFILTERTYPE Filter)
	{
		Tripwire_Note(34, _ReturnAddress());
		(void)pSourceSurface;
		(void)pSourceRect;
		(void)pDestSurface;
		(void)pDestRect;
		(void)Filter;
		return D3DERR_INVALIDCALL;
	}

	// ColorFill: counted as call 35; gives back D3DERR_INVALIDCALL
	STDMETHOD(ColorFill)(IDirect3DSurface9* pSurface, CONST RECT* pRect, D3DCOLOR color)
	{
		Tripwire_Note(35, _ReturnAddress());
		(void)pSurface;
		(void)pRect;
		(void)color;
		return D3DERR_INVALIDCALL;
	}

	// CreateOffscreenPlainSurface: counted as call 36; sets ppSurface to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateOffscreenPlainSurface)(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)
	{
		Tripwire_Note(36, _ReturnAddress());
		if (ppSurface) { *ppSurface = NULL; }
		(void)Width;
		(void)Height;
		(void)Format;
		(void)Pool;
		(void)pSharedHandle;
		return D3DERR_INVALIDCALL;
	}

	// SetRenderTarget: counted as call 37; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetRenderTarget)(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget)
	{
		Tripwire_Note(37, _ReturnAddress());
		(void)RenderTargetIndex;
		(void)pRenderTarget;
		return D3DERR_INVALIDCALL;
	}

	// GetRenderTarget: counted as call 38; sets ppRenderTarget to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetRenderTarget)(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget)
	{
		Tripwire_Note(38, _ReturnAddress());
		if (ppRenderTarget) { *ppRenderTarget = NULL; }
		(void)RenderTargetIndex;
		return D3DERR_INVALIDCALL;
	}

	// SetDepthStencilSurface: counted as call 39; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetDepthStencilSurface)(IDirect3DSurface9* pNewZStencil)
	{
		Tripwire_Note(39, _ReturnAddress());
		(void)pNewZStencil;
		return D3DERR_INVALIDCALL;
	}

	// GetDepthStencilSurface: counted as call 40; sets ppZStencilSurface to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetDepthStencilSurface)(IDirect3DSurface9** ppZStencilSurface)
	{
		Tripwire_Note(40, _ReturnAddress());
		if (ppZStencilSurface) { *ppZStencilSurface = NULL; }
		return D3DERR_INVALIDCALL;
	}

	// BeginScene: counted as call 41; gives back D3DERR_INVALIDCALL
	STDMETHOD(BeginScene)()
	{
		Tripwire_Note(41, _ReturnAddress());
		return D3DERR_INVALIDCALL;
	}

	// EndScene: counted as call 42; gives back D3DERR_INVALIDCALL
	STDMETHOD(EndScene)()
	{
		Tripwire_Note(42, _ReturnAddress());
		return D3DERR_INVALIDCALL;
	}

	// Clear: counted as call 43; gives back D3DERR_INVALIDCALL
	STDMETHOD(Clear)(DWORD Count, CONST D3DRECT* pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil)
	{
		Tripwire_Note(43, _ReturnAddress());
		(void)Count;
		(void)pRects;
		(void)Flags;
		(void)Color;
		(void)Z;
		(void)Stencil;
		return D3DERR_INVALIDCALL;
	}

	// SetTransform: counted as call 44; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE State, CONST D3DMATRIX* pMatrix)
	{
		Tripwire_Note(44, _ReturnAddress());
		(void)State;
		(void)pMatrix;
		return D3DERR_INVALIDCALL;
	}

	// GetTransform: counted as call 45; zeroes pMatrix; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix)
	{
		Tripwire_Note(45, _ReturnAddress());
		if (pMatrix) { memset(pMatrix, 0, sizeof(*pMatrix)); }
		(void)State;
		return D3DERR_INVALIDCALL;
	}

	// MultiplyTransform: counted as call 46; gives back D3DERR_INVALIDCALL
	STDMETHOD(MultiplyTransform)(D3DTRANSFORMSTATETYPE unnamed0, CONST D3DMATRIX* unnamed1)
	{
		Tripwire_Note(46, _ReturnAddress());
		(void)unnamed0;
		(void)unnamed1;
		return D3DERR_INVALIDCALL;
	}

	// SetViewport: counted as call 47; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetViewport)(CONST D3DVIEWPORT9* pViewport)
	{
		Tripwire_Note(47, _ReturnAddress());
		(void)pViewport;
		return D3DERR_INVALIDCALL;
	}

	// GetViewport: counted as call 48; zeroes pViewport; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetViewport)(D3DVIEWPORT9* pViewport)
	{
		Tripwire_Note(48, _ReturnAddress());
		if (pViewport) { memset(pViewport, 0, sizeof(*pViewport)); }
		return D3DERR_INVALIDCALL;
	}

	// SetMaterial: counted as call 49; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetMaterial)(CONST D3DMATERIAL9* pMaterial)
	{
		Tripwire_Note(49, _ReturnAddress());
		(void)pMaterial;
		return D3DERR_INVALIDCALL;
	}

	// GetMaterial: counted as call 50; zeroes pMaterial; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetMaterial)(D3DMATERIAL9* pMaterial)
	{
		Tripwire_Note(50, _ReturnAddress());
		if (pMaterial) { memset(pMaterial, 0, sizeof(*pMaterial)); }
		return D3DERR_INVALIDCALL;
	}

	// SetLight: counted as call 51; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetLight)(DWORD Index, CONST D3DLIGHT9* unnamed1)
	{
		Tripwire_Note(51, _ReturnAddress());
		(void)Index;
		(void)unnamed1;
		return D3DERR_INVALIDCALL;
	}

	// GetLight: counted as call 52; zeroes unnamed1; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetLight)(DWORD Index, D3DLIGHT9* unnamed1)
	{
		Tripwire_Note(52, _ReturnAddress());
		if (unnamed1) { memset(unnamed1, 0, sizeof(*unnamed1)); }
		(void)Index;
		return D3DERR_INVALIDCALL;
	}

	// LightEnable: counted as call 53; gives back D3DERR_INVALIDCALL
	STDMETHOD(LightEnable)(DWORD Index, BOOL Enable)
	{
		Tripwire_Note(53, _ReturnAddress());
		(void)Index;
		(void)Enable;
		return D3DERR_INVALIDCALL;
	}

	// GetLightEnable: counted as call 54; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetLightEnable)(DWORD Index, BOOL* pEnable)
	{
		Tripwire_Note(54, _ReturnAddress());
		(void)Index;
		(void)pEnable;
		return D3DERR_INVALIDCALL;
	}

	// SetClipPlane: counted as call 55; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetClipPlane)(DWORD Index, CONST float* pPlane)
	{
		Tripwire_Note(55, _ReturnAddress());
		(void)Index;
		(void)pPlane;
		return D3DERR_INVALIDCALL;
	}

	// GetClipPlane: counted as call 56; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetClipPlane)(DWORD Index, float* pPlane)
	{
		Tripwire_Note(56, _ReturnAddress());
		(void)Index;
		(void)pPlane;
		return D3DERR_INVALIDCALL;
	}

	// SetRenderState: counted as call 57; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE State, DWORD Value)
	{
		Tripwire_Note(57, _ReturnAddress());
		(void)State;
		(void)Value;
		return D3DERR_INVALIDCALL;
	}

	// GetRenderState: counted as call 58; zeroes pValue; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE State, DWORD* pValue)
	{
		Tripwire_Note(58, _ReturnAddress());
		if (pValue) { *pValue = 0; }
		(void)State;
		return D3DERR_INVALIDCALL;
	}

	// CreateStateBlock: counted as call 59; sets ppSB to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateStateBlock)(D3DSTATEBLOCKTYPE Type, IDirect3DStateBlock9** ppSB)
	{
		Tripwire_Note(59, _ReturnAddress());
		if (ppSB) { *ppSB = NULL; }
		(void)Type;
		return D3DERR_INVALIDCALL;
	}

	// BeginStateBlock: counted as call 60; gives back D3DERR_INVALIDCALL
	STDMETHOD(BeginStateBlock)()
	{
		Tripwire_Note(60, _ReturnAddress());
		return D3DERR_INVALIDCALL;
	}

	// EndStateBlock: counted as call 61; sets ppSB to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(EndStateBlock)(IDirect3DStateBlock9** ppSB)
	{
		Tripwire_Note(61, _ReturnAddress());
		if (ppSB) { *ppSB = NULL; }
		return D3DERR_INVALIDCALL;
	}

	// SetClipStatus: counted as call 62; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetClipStatus)(CONST D3DCLIPSTATUS9* pClipStatus)
	{
		Tripwire_Note(62, _ReturnAddress());
		(void)pClipStatus;
		return D3DERR_INVALIDCALL;
	}

	// GetClipStatus: counted as call 63; zeroes pClipStatus; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetClipStatus)(D3DCLIPSTATUS9* pClipStatus)
	{
		Tripwire_Note(63, _ReturnAddress());
		if (pClipStatus) { memset(pClipStatus, 0, sizeof(*pClipStatus)); }
		return D3DERR_INVALIDCALL;
	}

	// GetTexture: counted as call 64; sets ppTexture to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetTexture)(DWORD Stage, IDirect3DBaseTexture9** ppTexture)
	{
		Tripwire_Note(64, _ReturnAddress());
		if (ppTexture) { *ppTexture = NULL; }
		(void)Stage;
		return D3DERR_INVALIDCALL;
	}

	// SetTexture: counted as call 65; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetTexture)(DWORD Stage, IDirect3DBaseTexture9* pTexture)
	{
		Tripwire_Note(65, _ReturnAddress());
		(void)Stage;
		(void)pTexture;
		return D3DERR_INVALIDCALL;
	}

	// GetTextureStageState: counted as call 66; zeroes pValue; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue)
	{
		Tripwire_Note(66, _ReturnAddress());
		if (pValue) { *pValue = 0; }
		(void)Stage;
		(void)Type;
		return D3DERR_INVALIDCALL;
	}

	// SetTextureStageState: counted as call 67; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)
	{
		Tripwire_Note(67, _ReturnAddress());
		(void)Stage;
		(void)Type;
		(void)Value;
		return D3DERR_INVALIDCALL;
	}

	// GetSamplerState: counted as call 68; zeroes pValue; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetSamplerState)(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue)
	{
		Tripwire_Note(68, _ReturnAddress());
		if (pValue) { *pValue = 0; }
		(void)Sampler;
		(void)Type;
		return D3DERR_INVALIDCALL;
	}

	// SetSamplerState: counted as call 69; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetSamplerState)(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value)
	{
		Tripwire_Note(69, _ReturnAddress());
		(void)Sampler;
		(void)Type;
		(void)Value;
		return D3DERR_INVALIDCALL;
	}

	// ValidateDevice: counted as call 70; gives back D3DERR_INVALIDCALL
	STDMETHOD(ValidateDevice)(DWORD* pNumPasses)
	{
		Tripwire_Note(70, _ReturnAddress());
		(void)pNumPasses;
		return D3DERR_INVALIDCALL;
	}

	// SetPaletteEntries: counted as call 71; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetPaletteEntries)(UINT PaletteNumber, CONST PALETTEENTRY* pEntries)
	{
		Tripwire_Note(71, _ReturnAddress());
		(void)PaletteNumber;
		(void)pEntries;
		return D3DERR_INVALIDCALL;
	}

	// GetPaletteEntries: counted as call 72; zeroes pEntries; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetPaletteEntries)(UINT PaletteNumber, PALETTEENTRY* pEntries)
	{
		Tripwire_Note(72, _ReturnAddress());
		if (pEntries) { memset(pEntries, 0, sizeof(*pEntries)); }
		(void)PaletteNumber;
		return D3DERR_INVALIDCALL;
	}

	// SetCurrentTexturePalette: counted as call 73; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetCurrentTexturePalette)(UINT PaletteNumber)
	{
		Tripwire_Note(73, _ReturnAddress());
		(void)PaletteNumber;
		return D3DERR_INVALIDCALL;
	}

	// GetCurrentTexturePalette: counted as call 74; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetCurrentTexturePalette)(UINT * PaletteNumber)
	{
		Tripwire_Note(74, _ReturnAddress());
		(void)PaletteNumber;
		return D3DERR_INVALIDCALL;
	}

	// SetScissorRect: counted as call 75; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetScissorRect)(CONST RECT* pRect)
	{
		Tripwire_Note(75, _ReturnAddress());
		(void)pRect;
		return D3DERR_INVALIDCALL;
	}

	// GetScissorRect: counted as call 76; zeroes pRect; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetScissorRect)(RECT* pRect)
	{
		Tripwire_Note(76, _ReturnAddress());
		if (pRect) { memset(pRect, 0, sizeof(*pRect)); }
		return D3DERR_INVALIDCALL;
	}

	// SetSoftwareVertexProcessing: counted as call 77; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetSoftwareVertexProcessing)(BOOL bSoftware)
	{
		Tripwire_Note(77, _ReturnAddress());
		(void)bSoftware;
		return D3DERR_INVALIDCALL;
	}

	// GetSoftwareVertexProcessing: counted as call 78; gives back FALSE
	STDMETHOD_(BOOL, GetSoftwareVertexProcessing)()
	{
		Tripwire_Note(78, _ReturnAddress());
		return FALSE;
	}

	// SetNPatchMode: counted as call 79; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetNPatchMode)(float nSegments)
	{
		Tripwire_Note(79, _ReturnAddress());
		(void)nSegments;
		return D3DERR_INVALIDCALL;
	}

	// GetNPatchMode: counted as call 80; gives back 0.0f
	STDMETHOD_(float, GetNPatchMode)()
	{
		Tripwire_Note(80, _ReturnAddress());
		return 0.0f;
	}

	// DrawPrimitive: counted as call 81; gives back D3DERR_INVALIDCALL
	STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount)
	{
		Tripwire_Note(81, _ReturnAddress());
		(void)PrimitiveType;
		(void)StartVertex;
		(void)PrimitiveCount;
		return D3DERR_INVALIDCALL;
	}

	// DrawIndexedPrimitive: counted as call 82; gives back D3DERR_INVALIDCALL
	STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE unnamed0, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount)
	{
		Tripwire_Note(82, _ReturnAddress());
		(void)unnamed0;
		(void)BaseVertexIndex;
		(void)MinVertexIndex;
		(void)NumVertices;
		(void)startIndex;
		(void)primCount;
		return D3DERR_INVALIDCALL;
	}

	// DrawPrimitiveUP: counted as call 83; gives back D3DERR_INVALIDCALL
	STDMETHOD(DrawPrimitiveUP)(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, CONST void* pVertexStreamZeroData, UINT VertexStreamZeroStride)
	{
		Tripwire_Note(83, _ReturnAddress());
		(void)PrimitiveType;
		(void)PrimitiveCount;
		(void)pVertexStreamZeroData;
		(void)VertexStreamZeroStride;
		return D3DERR_INVALIDCALL;
	}

	// DrawIndexedPrimitiveUP: counted as call 84; gives back D3DERR_INVALIDCALL
	STDMETHOD(DrawIndexedPrimitiveUP)(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertices, UINT PrimitiveCount, CONST void* pIndexData, D3DFORMAT IndexDataFormat, CONST void* pVertexStreamZeroData, UINT VertexStreamZeroStride)
	{
		Tripwire_Note(84, _ReturnAddress());
		(void)PrimitiveType;
		(void)MinVertexIndex;
		(void)NumVertices;
		(void)PrimitiveCount;
		(void)pIndexData;
		(void)IndexDataFormat;
		(void)pVertexStreamZeroData;
		(void)VertexStreamZeroStride;
		return D3DERR_INVALIDCALL;
	}

	// ProcessVertices: counted as call 85; gives back D3DERR_INVALIDCALL
	STDMETHOD(ProcessVertices)(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer9* pDestBuffer, IDirect3DVertexDeclaration9* pVertexDecl, DWORD Flags)
	{
		Tripwire_Note(85, _ReturnAddress());
		(void)SrcStartIndex;
		(void)DestIndex;
		(void)VertexCount;
		(void)pDestBuffer;
		(void)pVertexDecl;
		(void)Flags;
		return D3DERR_INVALIDCALL;
	}

	// CreateVertexDeclaration: counted as call 86; sets ppDecl to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateVertexDeclaration)(CONST D3DVERTEXELEMENT9* pVertexElements, IDirect3DVertexDeclaration9** ppDecl)
	{
		Tripwire_Note(86, _ReturnAddress());
		if (ppDecl) { *ppDecl = NULL; }
		(void)pVertexElements;
		return D3DERR_INVALIDCALL;
	}

	// SetVertexDeclaration: counted as call 87; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetVertexDeclaration)(IDirect3DVertexDeclaration9* pDecl)
	{
		Tripwire_Note(87, _ReturnAddress());
		(void)pDecl;
		return D3DERR_INVALIDCALL;
	}

	// GetVertexDeclaration: counted as call 88; sets ppDecl to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetVertexDeclaration)(IDirect3DVertexDeclaration9** ppDecl)
	{
		Tripwire_Note(88, _ReturnAddress());
		if (ppDecl) { *ppDecl = NULL; }
		return D3DERR_INVALIDCALL;
	}

	// SetFVF: counted as call 89; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetFVF)(DWORD FVF)
	{
		Tripwire_Note(89, _ReturnAddress());
		(void)FVF;
		return D3DERR_INVALIDCALL;
	}

	// GetFVF: counted as call 90; zeroes pFVF; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetFVF)(DWORD* pFVF)
	{
		Tripwire_Note(90, _ReturnAddress());
		if (pFVF) { *pFVF = 0; }
		return D3DERR_INVALIDCALL;
	}

	// CreateVertexShader: counted as call 91; sets ppShader to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateVertexShader)(CONST DWORD* pFunction, IDirect3DVertexShader9** ppShader)
	{
		Tripwire_Note(91, _ReturnAddress());
		if (ppShader) { *ppShader = NULL; }
		(void)pFunction;
		return D3DERR_INVALIDCALL;
	}

	// SetVertexShader: counted as call 92; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetVertexShader)(IDirect3DVertexShader9* pShader)
	{
		Tripwire_Note(92, _ReturnAddress());
		(void)pShader;
		return D3DERR_INVALIDCALL;
	}

	// GetVertexShader: counted as call 93; sets ppShader to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetVertexShader)(IDirect3DVertexShader9** ppShader)
	{
		Tripwire_Note(93, _ReturnAddress());
		if (ppShader) { *ppShader = NULL; }
		return D3DERR_INVALIDCALL;
	}

	// SetVertexShaderConstantF: counted as call 94; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetVertexShaderConstantF)(UINT StartRegister, CONST float* pConstantData, UINT Vector4fCount)
	{
		Tripwire_Note(94, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)Vector4fCount;
		return D3DERR_INVALIDCALL;
	}

	// GetVertexShaderConstantF: counted as call 95; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetVertexShaderConstantF)(UINT StartRegister, float* pConstantData, UINT Vector4fCount)
	{
		Tripwire_Note(95, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)Vector4fCount;
		return D3DERR_INVALIDCALL;
	}

	// SetVertexShaderConstantI: counted as call 96; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetVertexShaderConstantI)(UINT StartRegister, CONST int* pConstantData, UINT Vector4iCount)
	{
		Tripwire_Note(96, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)Vector4iCount;
		return D3DERR_INVALIDCALL;
	}

	// GetVertexShaderConstantI: counted as call 97; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetVertexShaderConstantI)(UINT StartRegister, int* pConstantData, UINT Vector4iCount)
	{
		Tripwire_Note(97, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)Vector4iCount;
		return D3DERR_INVALIDCALL;
	}

	// SetVertexShaderConstantB: counted as call 98; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetVertexShaderConstantB)(UINT StartRegister, CONST BOOL* pConstantData, UINT BoolCount)
	{
		Tripwire_Note(98, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)BoolCount;
		return D3DERR_INVALIDCALL;
	}

	// GetVertexShaderConstantB: counted as call 99; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetVertexShaderConstantB)(UINT StartRegister, BOOL* pConstantData, UINT BoolCount)
	{
		Tripwire_Note(99, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)BoolCount;
		return D3DERR_INVALIDCALL;
	}

	// SetStreamSource: counted as call 100; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetStreamSource)(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride)
	{
		Tripwire_Note(100, _ReturnAddress());
		(void)StreamNumber;
		(void)pStreamData;
		(void)OffsetInBytes;
		(void)Stride;
		return D3DERR_INVALIDCALL;
	}

	// GetStreamSource: counted as call 101; sets ppStreamData to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetStreamSource)(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* pOffsetInBytes, UINT* pStride)
	{
		Tripwire_Note(101, _ReturnAddress());
		if (ppStreamData) { *ppStreamData = NULL; }
		(void)StreamNumber;
		(void)pOffsetInBytes;
		(void)pStride;
		return D3DERR_INVALIDCALL;
	}

	// SetStreamSourceFreq: counted as call 102; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetStreamSourceFreq)(UINT StreamNumber, UINT Setting)
	{
		Tripwire_Note(102, _ReturnAddress());
		(void)StreamNumber;
		(void)Setting;
		return D3DERR_INVALIDCALL;
	}

	// GetStreamSourceFreq: counted as call 103; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetStreamSourceFreq)(UINT StreamNumber, UINT* pSetting)
	{
		Tripwire_Note(103, _ReturnAddress());
		(void)StreamNumber;
		(void)pSetting;
		return D3DERR_INVALIDCALL;
	}

	// SetIndices: counted as call 104; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetIndices)(IDirect3DIndexBuffer9* pIndexData)
	{
		Tripwire_Note(104, _ReturnAddress());
		(void)pIndexData;
		return D3DERR_INVALIDCALL;
	}

	// GetIndices: counted as call 105; sets ppIndexData to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetIndices)(IDirect3DIndexBuffer9** ppIndexData)
	{
		Tripwire_Note(105, _ReturnAddress());
		if (ppIndexData) { *ppIndexData = NULL; }
		return D3DERR_INVALIDCALL;
	}

	// CreatePixelShader: counted as call 106; sets ppShader to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreatePixelShader)(CONST DWORD* pFunction, IDirect3DPixelShader9** ppShader)
	{
		Tripwire_Note(106, _ReturnAddress());
		if (ppShader) { *ppShader = NULL; }
		(void)pFunction;
		return D3DERR_INVALIDCALL;
	}

	// SetPixelShader: counted as call 107; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetPixelShader)(IDirect3DPixelShader9* pShader)
	{
		Tripwire_Note(107, _ReturnAddress());
		(void)pShader;
		return D3DERR_INVALIDCALL;
	}

	// GetPixelShader: counted as call 108; sets ppShader to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetPixelShader)(IDirect3DPixelShader9** ppShader)
	{
		Tripwire_Note(108, _ReturnAddress());
		if (ppShader) { *ppShader = NULL; }
		return D3DERR_INVALIDCALL;
	}

	// SetPixelShaderConstantF: counted as call 109; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetPixelShaderConstantF)(UINT StartRegister, CONST float* pConstantData, UINT Vector4fCount)
	{
		Tripwire_Note(109, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)Vector4fCount;
		return D3DERR_INVALIDCALL;
	}

	// GetPixelShaderConstantF: counted as call 110; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetPixelShaderConstantF)(UINT StartRegister, float* pConstantData, UINT Vector4fCount)
	{
		Tripwire_Note(110, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)Vector4fCount;
		return D3DERR_INVALIDCALL;
	}

	// SetPixelShaderConstantI: counted as call 111; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetPixelShaderConstantI)(UINT StartRegister, CONST int* pConstantData, UINT Vector4iCount)
	{
		Tripwire_Note(111, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)Vector4iCount;
		return D3DERR_INVALIDCALL;
	}

	// GetPixelShaderConstantI: counted as call 112; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetPixelShaderConstantI)(UINT StartRegister, int* pConstantData, UINT Vector4iCount)
	{
		Tripwire_Note(112, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)Vector4iCount;
		return D3DERR_INVALIDCALL;
	}

	// SetPixelShaderConstantB: counted as call 113; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetPixelShaderConstantB)(UINT StartRegister, CONST BOOL* pConstantData, UINT BoolCount)
	{
		Tripwire_Note(113, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)BoolCount;
		return D3DERR_INVALIDCALL;
	}

	// GetPixelShaderConstantB: counted as call 114; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetPixelShaderConstantB)(UINT StartRegister, BOOL* pConstantData, UINT BoolCount)
	{
		Tripwire_Note(114, _ReturnAddress());
		(void)StartRegister;
		(void)pConstantData;
		(void)BoolCount;
		return D3DERR_INVALIDCALL;
	}

	// DrawRectPatch: counted as call 115; gives back D3DERR_INVALIDCALL
	STDMETHOD(DrawRectPatch)(UINT Handle, CONST float* pNumSegs, CONST D3DRECTPATCH_INFO* pRectPatchInfo)
	{
		Tripwire_Note(115, _ReturnAddress());
		(void)Handle;
		(void)pNumSegs;
		(void)pRectPatchInfo;
		return D3DERR_INVALIDCALL;
	}

	// DrawTriPatch: counted as call 116; gives back D3DERR_INVALIDCALL
	STDMETHOD(DrawTriPatch)(UINT Handle, CONST float* pNumSegs, CONST D3DTRIPATCH_INFO* pTriPatchInfo)
	{
		Tripwire_Note(116, _ReturnAddress());
		(void)Handle;
		(void)pNumSegs;
		(void)pTriPatchInfo;
		return D3DERR_INVALIDCALL;
	}

	// DeletePatch: counted as call 117; gives back D3DERR_INVALIDCALL
	STDMETHOD(DeletePatch)(UINT Handle)
	{
		Tripwire_Note(117, _ReturnAddress());
		(void)Handle;
		return D3DERR_INVALIDCALL;
	}

	// CreateQuery: counted as call 118; sets ppQuery to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(CreateQuery)(D3DQUERYTYPE Type, IDirect3DQuery9** ppQuery)
	{
		Tripwire_Note(118, _ReturnAddress());
		if (ppQuery) { *ppQuery = NULL; }
		(void)Type;
		return D3DERR_INVALIDCALL;
	}

};

#define TRIPWIRE_TEXTURE_CALLS 22

// TripwireTextureCallNames: the name of each counted call, by the number Tripwire_NoteTexture is given for it
static const char *const TripwireTextureCallNames[TRIPWIRE_TEXTURE_CALLS] =
{
	"QueryInterface",
	"AddRef",
	"Release",
	"GetDevice",
	"SetPrivateData",
	"GetPrivateData",
	"FreePrivateData",
	"SetPriority",
	"GetPriority",
	"PreLoad",
	"GetType",
	"SetLOD",
	"GetLOD",
	"GetLevelCount",
	"SetAutoGenFilterType",
	"GetAutoGenFilterType",
	"GenerateMipSubLevels",
	"GetLevelDesc",
	"GetSurfaceLevel",
	"LockRect",
	"UnlockRect",
	"AddDirtyRect"
};

// TripwireTexture: a stand-in IDirect3DTexture9 whose every method is counted (Tripwire_NoteTexture) and refused
class TripwireTexture : public IDirect3DTexture9
{
public:
	// QueryInterface: counted as call 0; sets ppvObj to null; gives back E_NOINTERFACE
	STDMETHOD(QueryInterface)(REFIID riid, void** ppvObj)
	{
		Tripwire_NoteTexture(0, _ReturnAddress());
		if (ppvObj) { *ppvObj = NULL; }
		(void)riid;
		return E_NOINTERFACE;
	}

	// AddRef: counted as call 1; gives back 1
	STDMETHOD_(ULONG, AddRef)()
	{
		Tripwire_NoteTexture(1, _ReturnAddress());
		return 1;
	}

	// Release: counted as call 2; gives back 1
	STDMETHOD_(ULONG, Release)()
	{
		Tripwire_NoteTexture(2, _ReturnAddress());
		return 1;
	}

	// GetDevice: counted as call 3; sets ppDevice to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetDevice)(IDirect3DDevice9** ppDevice)
	{
		Tripwire_NoteTexture(3, _ReturnAddress());
		if (ppDevice) { *ppDevice = NULL; }
		return D3DERR_INVALIDCALL;
	}

	// SetPrivateData: counted as call 4; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetPrivateData)(REFGUID refguid, CONST void* pData, DWORD SizeOfData, DWORD Flags)
	{
		Tripwire_NoteTexture(4, _ReturnAddress());
		(void)refguid;
		(void)pData;
		(void)SizeOfData;
		(void)Flags;
		return D3DERR_INVALIDCALL;
	}

	// GetPrivateData: counted as call 5; zeroes pSizeOfData; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetPrivateData)(REFGUID refguid, void* pData, DWORD* pSizeOfData)
	{
		Tripwire_NoteTexture(5, _ReturnAddress());
		if (pSizeOfData) { *pSizeOfData = 0; }
		(void)refguid;
		(void)pData;
		return D3DERR_INVALIDCALL;
	}

	// FreePrivateData: counted as call 6; gives back D3DERR_INVALIDCALL
	STDMETHOD(FreePrivateData)(REFGUID refguid)
	{
		Tripwire_NoteTexture(6, _ReturnAddress());
		(void)refguid;
		return D3DERR_INVALIDCALL;
	}

	// SetPriority: counted as call 7; gives back 0
	STDMETHOD_(DWORD, SetPriority)(DWORD PriorityNew)
	{
		Tripwire_NoteTexture(7, _ReturnAddress());
		(void)PriorityNew;
		return 0;
	}

	// GetPriority: counted as call 8; gives back 0
	STDMETHOD_(DWORD, GetPriority)()
	{
		Tripwire_NoteTexture(8, _ReturnAddress());
		return 0;
	}

	// PreLoad: counted as call 9; gives back nothing
	STDMETHOD_(void, PreLoad)()
	{
		Tripwire_NoteTexture(9, _ReturnAddress());
	}

	// GetType: counted as call 10; gives back D3DRTYPE_TEXTURE
	STDMETHOD_(D3DRESOURCETYPE, GetType)()
	{
		Tripwire_NoteTexture(10, _ReturnAddress());
		return D3DRTYPE_TEXTURE;
	}

	// SetLOD: counted as call 11; gives back 0
	STDMETHOD_(DWORD, SetLOD)(DWORD LODNew)
	{
		Tripwire_NoteTexture(11, _ReturnAddress());
		(void)LODNew;
		return 0;
	}

	// GetLOD: counted as call 12; gives back 0
	STDMETHOD_(DWORD, GetLOD)()
	{
		Tripwire_NoteTexture(12, _ReturnAddress());
		return 0;
	}

	// GetLevelCount: counted as call 13; gives back 0
	STDMETHOD_(DWORD, GetLevelCount)()
	{
		Tripwire_NoteTexture(13, _ReturnAddress());
		return 0;
	}

	// SetAutoGenFilterType: counted as call 14; gives back D3DERR_INVALIDCALL
	STDMETHOD(SetAutoGenFilterType)(D3DTEXTUREFILTERTYPE FilterType)
	{
		Tripwire_NoteTexture(14, _ReturnAddress());
		(void)FilterType;
		return D3DERR_INVALIDCALL;
	}

	// GetAutoGenFilterType: counted as call 15; gives back D3DTEXF_NONE
	STDMETHOD_(D3DTEXTUREFILTERTYPE, GetAutoGenFilterType)()
	{
		Tripwire_NoteTexture(15, _ReturnAddress());
		return D3DTEXF_NONE;
	}

	// GenerateMipSubLevels: counted as call 16; gives back nothing
	STDMETHOD_(void, GenerateMipSubLevels)()
	{
		Tripwire_NoteTexture(16, _ReturnAddress());
	}

	// GetLevelDesc: counted as call 17; zeroes pDesc; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetLevelDesc)(UINT Level, D3DSURFACE_DESC * pDesc)
	{
		Tripwire_NoteTexture(17, _ReturnAddress());
		if (pDesc) { memset(pDesc, 0, sizeof(*pDesc)); }
		(void)Level;
		return D3DERR_INVALIDCALL;
	}

	// GetSurfaceLevel: counted as call 18; sets ppSurfaceLevel to null; gives back D3DERR_INVALIDCALL
	STDMETHOD(GetSurfaceLevel)(UINT Level, IDirect3DSurface9** ppSurfaceLevel)
	{
		Tripwire_NoteTexture(18, _ReturnAddress());
		if (ppSurfaceLevel) { *ppSurfaceLevel = NULL; }
		(void)Level;
		return D3DERR_INVALIDCALL;
	}

	// LockRect: counted as call 19; gives back D3DERR_INVALIDCALL
	STDMETHOD(LockRect)(UINT Level, D3DLOCKED_RECT* pLockedRect, CONST RECT* pRect, DWORD Flags)
	{
		Tripwire_NoteTexture(19, _ReturnAddress());
		(void)Level;
		(void)pLockedRect;
		(void)pRect;
		(void)Flags;
		return D3DERR_INVALIDCALL;
	}

	// UnlockRect: counted as call 20; gives back D3DERR_INVALIDCALL
	STDMETHOD(UnlockRect)(UINT Level)
	{
		Tripwire_NoteTexture(20, _ReturnAddress());
		(void)Level;
		return D3DERR_INVALIDCALL;
	}

	// AddDirtyRect: counted as call 21; gives back D3DERR_INVALIDCALL
	STDMETHOD(AddDirtyRect)(CONST RECT* pDirtyRect)
	{
		Tripwire_NoteTexture(21, _ReturnAddress());
		(void)pDirtyRect;
		return D3DERR_INVALIDCALL;
	}

};
