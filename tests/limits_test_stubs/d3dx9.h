// A stand-in for the DirectX helper library's header, for the limits test only. Written 2026-11-04 by Melanikus for the AvP
// port.
//
// The game's graphics header (avpx/renderer/direct3d9/d3_func.h) includes the real d3dx9.h, which comes from a package the test machines
// don't install. Nothing tested here uses it. These names only have to exist, because that header declares structures that
// mention them.
//
// Modified 2026-12-15 for the AvP port: d3_func.h now takes its maths from avpx/renderer/shared/render_math.h, which on Windows is one line
// for each D3DX function it is named after. So the twelve D3DX maths names it calls are declared here too, and the three
// types have D3DX's own layout (a matrix is D3DMATRIX, _11 to _44; a vector is D3DVECTOR, x y z), which the game's code reads.
// They are declared, never defined: no test that uses this folder calls them (the limits test and the far locations test).

#ifndef limits_test_d3dx9_h
#define limits_test_d3dx9_h

#include <d3d9.h>

struct D3DXMATRIX : public D3DMATRIX {};
struct D3DXPLANE   { float a, b, c, d; };
struct D3DXVECTOR3 : public D3DVECTOR {};

struct ID3DXConstantTable;
typedef const char *D3DXHANDLE;

#define D3DX_PI ((FLOAT)3.141592654f)
#define D3DXToRadian(degree) ((degree) * (D3DX_PI / 180.0f))

D3DXMATRIX *WINAPI D3DXMatrixIdentity(D3DXMATRIX *out);
D3DXMATRIX *WINAPI D3DXMatrixTranspose(D3DXMATRIX *out, const D3DXMATRIX *in);
D3DXMATRIX *WINAPI D3DXMatrixMultiply(D3DXMATRIX *out, const D3DXMATRIX *first, const D3DXMATRIX *second);
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX *out, FLOAT fovY, FLOAT aspect, FLOAT zNear, FLOAT zFar);
D3DXMATRIX *WINAPI D3DXMatrixOrthoLH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zNear, FLOAT zFar);
FLOAT WINAPI D3DXVec3Dot(const D3DXVECTOR3 *first, const D3DXVECTOR3 *second);
D3DXVECTOR3 *WINAPI D3DXVec3Cross(D3DXVECTOR3 *out, const D3DXVECTOR3 *first, const D3DXVECTOR3 *second);
D3DXVECTOR3 *WINAPI D3DXVec3Normalize(D3DXVECTOR3 *out, const D3DXVECTOR3 *in);
D3DXVECTOR3 *WINAPI D3DXVec3TransformCoord(D3DXVECTOR3 *out, const D3DXVECTOR3 *point, const D3DXMATRIX *matrix);
FLOAT WINAPI D3DXPlaneDotCoord(const D3DXPLANE *plane, const D3DXVECTOR3 *point);
D3DXPLANE *WINAPI D3DXPlaneNormalize(D3DXPLANE *out, const D3DXPLANE *in);

#endif
