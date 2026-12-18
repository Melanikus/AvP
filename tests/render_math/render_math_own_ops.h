// render_math_own_ops.h: runs one case of one operation through OUR maths (avpx/renderer/shared/render_math.h, built without Direct3D). Written 2026-12-15 for the AvP port.
//
// A case is a row of floats in and a row of floats out (render_math_cases.h), so the same row can go through D3DX in another file and be compared. The own
// types are copied to and from the rows byte for byte: that is the test of the layout too (a struct that did not hold its numbers in the order of D3DX's would
// come out in the wrong place).
//
// This file must be read by a program that does NOT define USE_D3D9: it wants the plain structs, not D3DX's.

#ifndef RENDER_MATH_OWN_OPS_H
#define RENDER_MATH_OWN_OPS_H

#ifdef USE_D3D9
#error "render_math_own_ops.h tests our own maths: build it without USE_D3D9"
#endif

#include "render_math.h"
#include "render_math_cases.h"

#include <string.h>

namespace RenderMathCases
{
	inline void RunOwn(int operation, const float *in, float *out)
	{
		R_MATRIX matrix;
		R_MATRIX second;
		R_VECTOR3 vector;
		R_VECTOR3 vector2;
		R_PLANE plane;

		switch (operation)
		{
			case kIdentity:
				R_MatrixIdentity(&matrix);
				memcpy(out, &matrix, 64);
				break;

			case kTranspose:
				memcpy(&matrix, in, 64);
				R_MatrixTranspose(&second, &matrix);
				memcpy(out, &second, 64);
				break;

			case kMultiply:
				memcpy(&matrix, in, 64);
				memcpy(&second, in + 16, 64);
				{
					R_MATRIX product;

					R_MatrixMultiply(&product, &matrix, &second);
					memcpy(out, &product, 64);
				}
				break;

			case kPerspective:
				R_MatrixPerspectiveFovLH(&matrix, in[0], in[1], in[2], in[3]);
				memcpy(out, &matrix, 64);
				break;

			case kOrtho:
				R_MatrixOrthoLH(&matrix, in[0], in[1], in[2], in[3]);
				memcpy(out, &matrix, 64);
				break;

			case kDot:
				memcpy(&vector, in, 12);
				memcpy(&vector2, in + 3, 12);
				out[0] = R_Vec3Dot(&vector, &vector2);
				break;

			case kCross:
				memcpy(&vector, in, 12);
				memcpy(&vector2, in + 3, 12);
				{
					R_VECTOR3 crossed;

					R_Vec3Cross(&crossed, &vector, &vector2);
					memcpy(out, &crossed, 12);
				}
				break;

			case kNormalize:
				memcpy(&vector, in, 12);
				{
					R_VECTOR3 normal;

					R_Vec3Normalize(&normal, &vector);
					memcpy(out, &normal, 12);
				}
				break;

			case kTransformCoord:
				memcpy(&vector, in, 12);
				memcpy(&matrix, in + 3, 64);
				{
					R_VECTOR3 carried;

					R_Vec3TransformCoord(&carried, &vector, &matrix);
					memcpy(out, &carried, 12);
				}
				break;

			case kPlaneDot:
				memcpy(&plane, in, 16);
				memcpy(&vector, in + 4, 12);
				out[0] = R_PlaneDotCoord(&plane, &vector);
				break;

			case kPlaneNormalize:
				memcpy(&plane, in, 16);
				{
					R_PLANE normal;

					R_PlaneNormalize(&normal, &plane);
					memcpy(out, &normal, 16);
				}
				break;

			case kToRadian:
				out[0] = R_ToRadian(in[0]);
				break;
		}
	}
}

#endif
