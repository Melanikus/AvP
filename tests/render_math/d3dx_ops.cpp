// d3dx_ops.cpp: one case of one operation, through D3DX (d3dx_ops.h). Written 2026-12-15 for the AvP port. Windows only: it needs d3dx9.h and d3dx9.lib.

#include <d3d9.h>
#include <d3dx9.h>

#include "d3dx_ops.h"
#include "render_math_cases.h"

#include <string.h>

namespace RenderMathCases
{
	void RunD3dx(int operation, const float *in, float *out)
	{
		D3DXMATRIX matrix;
		D3DXMATRIX second;
		D3DXVECTOR3 vector;
		D3DXVECTOR3 vector2;
		D3DXPLANE plane;

		switch (operation)
		{
			case kIdentity:
				D3DXMatrixIdentity(&matrix);
				memcpy(out, &matrix, 64);
				break;

			case kTranspose:
				memcpy(&matrix, in, 64);
				D3DXMatrixTranspose(&second, &matrix);
				memcpy(out, &second, 64);
				break;

			case kMultiply:
				memcpy(&matrix, in, 64);
				memcpy(&second, in + 16, 64);
				{
					D3DXMATRIX product;

					D3DXMatrixMultiply(&product, &matrix, &second);
					memcpy(out, &product, 64);
				}
				break;

			case kPerspective:
				D3DXMatrixPerspectiveFovLH(&matrix, in[0], in[1], in[2], in[3]);
				memcpy(out, &matrix, 64);
				break;

			case kOrtho:
				D3DXMatrixOrthoLH(&matrix, in[0], in[1], in[2], in[3]);
				memcpy(out, &matrix, 64);
				break;

			case kDot:
				memcpy(&vector, in, 12);
				memcpy(&vector2, in + 3, 12);
				out[0] = D3DXVec3Dot(&vector, &vector2);
				break;

			case kCross:
				memcpy(&vector, in, 12);
				memcpy(&vector2, in + 3, 12);
				{
					D3DXVECTOR3 crossed;

					D3DXVec3Cross(&crossed, &vector, &vector2);
					memcpy(out, &crossed, 12);
				}
				break;

			case kNormalize:
				memcpy(&vector, in, 12);
				{
					D3DXVECTOR3 normal;

					D3DXVec3Normalize(&normal, &vector);
					memcpy(out, &normal, 12);
				}
				break;

			case kTransformCoord:
				memcpy(&vector, in, 12);
				memcpy(&matrix, in + 3, 64);
				{
					D3DXVECTOR3 carried;

					D3DXVec3TransformCoord(&carried, &vector, &matrix);
					memcpy(out, &carried, 12);
				}
				break;

			case kPlaneDot:
				memcpy(&plane, in, 16);
				memcpy(&vector, in + 4, 12);
				out[0] = D3DXPlaneDotCoord(&plane, &vector);
				break;

			case kPlaneNormalize:
				memcpy(&plane, in, 16);
				{
					D3DXPLANE normal;

					D3DXPlaneNormalize(&normal, &plane);
					memcpy(out, &normal, 16);
				}
				break;

			case kToRadian:
				out[0] = D3DXToRadian(in[0]);
				break;
		}
	}
}
