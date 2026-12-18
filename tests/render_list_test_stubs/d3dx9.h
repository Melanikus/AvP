// A stand-in for the DirectX helper library's header, for the render list test only. Written 2026-11-04 by Melanikus for
// the AvP port.
//
// The game's graphics header (avpx/renderer/direct3d9/d3_func.h) includes the real d3dx9.h, which comes from a package the tests don't
// install. The render lists never use anything from it. They only need these names to exist, because the same header
// declares structures that mention them, so that's all this file provides.

#ifndef render_list_test_d3dx9_h
#define render_list_test_d3dx9_h

#include <d3d9.h>

struct D3DXMATRIX  { float numbers[16]; };
struct D3DXPLANE   { float a, b, c, d; };
struct D3DXVECTOR3 { float x, y, z; };

struct ID3DXConstantTable;
typedef const char *D3DXHANDLE;

// The maths render_math.h hands on to (Modified 2026-12-15 for the AvP port: d3_func.h brings render_math.h in, through render_common.h).
// Declared only: the render lists call none of them, so nothing here is ever linked.
D3DXMATRIX *D3DXMatrixIdentity(D3DXMATRIX *out);
D3DXMATRIX *D3DXMatrixTranspose(D3DXMATRIX *out, const D3DXMATRIX *in);
D3DXMATRIX *D3DXMatrixMultiply(D3DXMATRIX *out, const D3DXMATRIX *first, const D3DXMATRIX *second);
D3DXMATRIX *D3DXMatrixPerspectiveFovLH(D3DXMATRIX *out, float fovY, float aspect, float zNear, float zFar);
D3DXMATRIX *D3DXMatrixOrthoLH(D3DXMATRIX *out, float width, float height, float zNear, float zFar);
float D3DXVec3Dot(const D3DXVECTOR3 *first, const D3DXVECTOR3 *second);
D3DXVECTOR3 *D3DXVec3Cross(D3DXVECTOR3 *out, const D3DXVECTOR3 *first, const D3DXVECTOR3 *second);
D3DXVECTOR3 *D3DXVec3Normalize(D3DXVECTOR3 *out, const D3DXVECTOR3 *in);
D3DXVECTOR3 *D3DXVec3TransformCoord(D3DXVECTOR3 *out, const D3DXVECTOR3 *point, const D3DXMATRIX *matrix);
float D3DXPlaneDotCoord(const D3DXPLANE *plane, const D3DXVECTOR3 *point);
D3DXPLANE *D3DXPlaneNormalize(D3DXPLANE *out, const D3DXPLANE *in);
#define D3DXToRadian(degree) ((degree) * (3.141592654f / 180.0f))

#endif
