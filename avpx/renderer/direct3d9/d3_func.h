// AvP port by Barry Duncan.
// d3_func.h: what the files that talk to Direct3D 9 themselves include: the DirectX headers, and d3d, the renderer's record with the device
// in it (D3DINFO). The rest of the game includes avpx/renderer/shared/renderer.h, which needs no DirectX header.
// Modified 2026-11-03 for the AvP port:
//   no longer includes the DirectX SDK's error-text header (our own DxErrorToString replaces it)
// Modified 2026-11-04 for the AvP port:
//   holds the shader for shadow prisms kept between frames
// Modified 2026-11-05 for the AvP port:
//   holds the shader for the shoulder lamp
// Modified 2026-11-06 for the AvP port:
//   the painted lamp's glint has a shader of its own
// Modified 2026-12-06 for the AvP port:
//   the gun and the hands with the sun on them have a shader of their own (d3d_render.cpp, THE SUN ON THE GUN)
// Modified 2026-12-15 for the AvP port:
//   R_MATRIX moved to render_math.h, with the new types R_PLANE and R_VECTOR3 beside it
// Modified 2026-12-15 for the AvP port:
//   the handle types (r_Texture, the buffers, the shaders) moved to d3d9_handles.h, so renderer.h needs no DirectX header; NO_TEXTURE,
//   MISSING_TEXTURE and the screen size's three functions moved to renderer.h
//   the corners' structs and the renderer's record (buffers, shaders, matrices) moved to render_common.h, so the drawing code builds
//   on any system; D3DInfo is that record with Direct3D 9's own parts added. R_MATRIX moved to render_math.h
#if defined(_WIN32) && defined(USE_D3D9)

#ifndef _included_d3_func_h_
#define _included_d3_func_h_

#include <d3d9.h>
#include <d3dx9.h>
#include <stdint.h>
#include "aw.h"
#include <string>
#include <vector>

// R_MATRIX, R_PLANE and R_VECTOR3, and the matrix and vector functions the renderer uses (D3DX's own types and calls here, our own on the build with no Direct3D)
#include "render_math.h"

// What the game holds for each thing this renderer makes on the card (a picture, a buffer, a shader) is named in d3d9_handles.h, without
// the DirectX headers, so that renderer.h needs none. Here, where those headers are in, the one type it writes out by hand is checked.
#include "d3d9_handles.h"
#include <type_traits>
static_assert(std::is_same<D3DXHANDLE, const char *>::value, "d3d9_handles.h keeps a shader setting's name as a const char *, as D3DXHANDLE is");

#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "ShaderManager.h"
#include "VertexDeclaration.h"
#include "TextureManager.h"

/*
  Direct3D globals
*/

// The corners' structs (D3DLVERTEX and the rest) and the renderer's record that every system shares (RenderCommon)
#include "render_common.h"

// The list of video adapters, MAX_D3D_DRIVERS and D3DDRIVERINFO, with each list's bound, are in d3_enumerate.h (D3D-ENUM-1, 2026-11-14)
#include "d3_enumerate.h"

// Direct3D 9's own parts. Everything else the renderer keeps (the buffers, shaders and matrices) is RenderCommon's (render_common.h).
typedef struct D3DInfo : public RenderCommon
{
	LPDIRECT3D9				lpD3D;
	LPDIRECT3DDEVICE9		lpD3DDevice;
	D3DVIEWPORT9			D3DViewport;
	D3DPRESENT_PARAMETERS	d3dpp;

	// enumeration
	uint32_t				NumDrivers;
	uint32_t				CurrentDriver;
	int32_t					CurrentVideoMode;
	D3DDRIVERINFO			Driver[MAX_D3D_DRIVERS];
	uint32_t				CurrentTextureFormat;
	uint32_t				NumTextureFormats;
} D3DINFO;   // the name the game uses for the record above

// d3d: the game's one Direct3D 9 record, made in d3_func.cpp: the card, its device, its shaders and every buffer the renderer keeps.
extern D3DINFO d3d;

// frustum cull test
struct Sphere_t
{
	D3DXVECTOR3 position;
	float radius;
};

#define RGB_MAKE D3DCOLOR_XRGB

#define SAFE_DELETE(p) { delete (p); (p) = 0; }
#define SAFE_RELEASE(p) { if ( (p) ) { (p)->Release(); (p) = 0; } }

#endif /* ! _included_d3_func_h_ */

#endif /* ifdef WIN32 */
