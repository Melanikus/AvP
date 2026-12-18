// d3dx_ops.h: runs one case of one operation through D3DX itself (the library the game uses on Windows). Written 2026-12-15 for the AvP port.
//
// It is in a file of its own because D3DX's types and ours (avpx/renderer/shared/render_math.h) cannot be named in one file: with Direct3D in, R_MATRIX IS D3DXMATRIX. So this
// side takes and gives plain rows of floats, and render_math_own_ops.h does the same for ours.

#ifndef D3DX_OPS_H
#define D3DX_OPS_H

namespace RenderMathCases
{
	void RunD3dx(int operation, const float *in, float *out);
}

#endif
