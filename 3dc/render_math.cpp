// render_math.cpp: the matrix, vector and plane maths of render_math.h, in plain C++. Written 2026-12-15 for the AvP port (the Linux build).
//
// This file is for the build with no Direct3D. With USE_D3D9 the same names are D3DX's own (render_math.h), so there is nothing here to build, and the file is empty.
//
// Each sum is written in the order D3DX adds it, left to right, one float step at a time, because floats added in another order can differ in the last bit.
// There is no "fused multiply and add" here: the build turns it off (-ffp-contract=off), and each line's meaning must not change if a compiler is told otherwise.
// What D3DX answers for a value with no good answer (a vector of no length, a point at w = 0) was measured with D3DX itself and is kept; tests/render_math says so.

#ifndef USE_D3D9

#include "render_math.h"

#include <math.h>

namespace
{
	// The pi D3DX uses (D3DX_PI), as a float; its 180 degrees to radians is this over 180, worked out in floats, as D3DXToRadian does
	float const kPi = 3.141592654f;
}

R_MATRIX::R_MATRIX(float f11, float f12, float f13, float f14,
	float f21, float f22, float f23, float f24,
	float f31, float f32, float f33, float f34,
	float f41, float f42, float f43, float f44)
{
	_11 = f11; _12 = f12; _13 = f13; _14 = f14;
	_21 = f21; _22 = f22; _23 = f23; _24 = f24;
	_31 = f31; _32 = f32; _33 = f33; _34 = f34;
	_41 = f41; _42 = f42; _43 = f43; _44 = f44;
}

float &R_MATRIX::operator()(unsigned row, unsigned column)
{
	return m[row > 3 ? 3 : row][column > 3 ? 3 : column];
}

float R_MATRIX::operator()(unsigned row, unsigned column) const
{
	return m[row > 3 ? 3 : row][column > 3 ? 3 : column];
}

R_MATRIX R_MATRIX::operator*(const R_MATRIX &second) const
{
	R_MATRIX product;

	R_MatrixMultiply(&product, this, &second);
	return product;
}

R_MATRIX &R_MATRIX::operator*=(const R_MATRIX &second)
{
	R_MatrixMultiply(this, this, &second);
	return *this;
}

bool R_MATRIX::operator==(const R_MATRIX &other) const
{
	for (int row = 0; row < 4; row++)
	{
		for (int column = 0; column < 4; column++)
		{
			if (m[row][column] != other.m[row][column])
			{
				return false;
			}
		}
	}

	return true;
}

bool R_MATRIX::operator!=(const R_MATRIX &other) const
{
	return !(*this == other);
}

R_MATRIX *R_MatrixIdentity(R_MATRIX *out)
{
	if (out == NULL)
	{
		return NULL;
	}

	for (int row = 0; row < 4; row++)
	{
		for (int column = 0; column < 4; column++)
		{
			out->m[row][column] = (row == column) ? 1.0f : 0.0f;
		}
	}

	return out;
}

R_MATRIX *R_MatrixTranspose(R_MATRIX *out, const R_MATRIX *in)
{
	if (out == NULL || in == NULL)
	{
		return NULL;
	}

	// into a copy first: out may be in, and then the numbers would be turned over while they are still being read
	R_MATRIX turned;

	for (int row = 0; row < 4; row++)
	{
		for (int column = 0; column < 4; column++)
		{
			turned.m[row][column] = in->m[column][row];
		}
	}

	*out = turned;
	return out;
}

R_MATRIX *R_MatrixMultiply(R_MATRIX *out, const R_MATRIX *first, const R_MATRIX *second)
{
	if (out == NULL || first == NULL || second == NULL)
	{
		return NULL;
	}

	// into a copy first: out may be first or second
	R_MATRIX product;

	for (int row = 0; row < 4; row++)
	{
		for (int column = 0; column < 4; column++)
		{
			product.m[row][column] = first->m[row][0] * second->m[0][column]
				+ first->m[row][1] * second->m[1][column]
				+ first->m[row][2] * second->m[2][column]
				+ first->m[row][3] * second->m[3][column];
		}
	}

	*out = product;
	return out;
}

R_MATRIX *R_MatrixPerspectiveFovLH(R_MATRIX *out, float fovY, float aspect, float zNear, float zFar)
{
	if (out == NULL)
	{
		return NULL;
	}

	// How much the picture is stretched up and down (the cotangent of half the field of view), and across (the same, over the aspect)
	float const yScale = 1.0f / tanf(fovY * 0.5f);
	float const xScale = yScale / aspect;
	float const depth = zFar / (zFar - zNear);

	R_MatrixIdentity(out);
	out->_11 = xScale;
	out->_22 = yScale;
	out->_33 = depth;
	out->_34 = 1.0f;
	out->_43 = -zNear * depth;
	out->_44 = 0.0f;
	return out;
}

R_MATRIX *R_MatrixOrthoLH(R_MATRIX *out, float width, float height, float zNear, float zFar)
{
	if (out == NULL)
	{
		return NULL;
	}

	R_MatrixIdentity(out);
	out->_11 = 2.0f / width;
	out->_22 = 2.0f / height;
	out->_33 = 1.0f / (zFar - zNear);
	out->_43 = zNear / (zNear - zFar);
	return out;
}

float R_Vec3Dot(const R_VECTOR3 *first, const R_VECTOR3 *second)
{
	if (first == NULL || second == NULL)
	{
		return 0.0f;
	}

	return first->x * second->x + first->y * second->y + first->z * second->z;
}

R_VECTOR3 *R_Vec3Cross(R_VECTOR3 *out, const R_VECTOR3 *first, const R_VECTOR3 *second)
{
	if (out == NULL || first == NULL || second == NULL)
	{
		return NULL;
	}

	R_VECTOR3 crossed;

	crossed.x = first->y * second->z - first->z * second->y;
	crossed.y = first->z * second->x - first->x * second->z;
	crossed.z = first->x * second->y - first->y * second->x;

	*out = crossed;
	return out;
}

R_VECTOR3 *R_Vec3Normalize(R_VECTOR3 *out, const R_VECTOR3 *in)
{
	if (out == NULL || in == NULL)
	{
		return NULL;
	}

	R_VECTOR3 const v = *in;
	float const length = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);

	if (length != 0.0f)
	{
		out->x = v.x / length;
		out->y = v.y / length;
		out->z = v.z / length;
	}
	else
	{
		out->x = 0.0f;
		out->y = 0.0f;
		out->z = 0.0f;
	}

	return out;
}

R_VECTOR3 *R_Vec3TransformCoord(R_VECTOR3 *out, const R_VECTOR3 *point, const R_MATRIX *matrix)
{
	if (out == NULL || point == NULL || matrix == NULL)
	{
		return NULL;
	}

	R_VECTOR3 const p = *point;
	float const w = matrix->_14 * p.x + matrix->_24 * p.y + matrix->_34 * p.z + matrix->_44;

	if (w != 0.0f)
	{
		float const x = matrix->_11 * p.x + matrix->_21 * p.y + matrix->_31 * p.z + matrix->_41;
		float const y = matrix->_12 * p.x + matrix->_22 * p.y + matrix->_32 * p.z + matrix->_42;
		float const z = matrix->_13 * p.x + matrix->_23 * p.y + matrix->_33 * p.z + matrix->_43;

		out->x = x / w;
		out->y = y / w;
		out->z = z / w;
	}
	else
	{
		out->x = 0.0f;
		out->y = 0.0f;
		out->z = 0.0f;
	}

	return out;
}

float R_PlaneDotCoord(const R_PLANE *plane, const R_VECTOR3 *point)
{
	if (plane == NULL || point == NULL)
	{
		return 0.0f;
	}

	return plane->a * point->x + plane->b * point->y + plane->c * point->z + plane->d;
}

R_PLANE *R_PlaneNormalize(R_PLANE *out, const R_PLANE *in)
{
	if (out == NULL || in == NULL)
	{
		return NULL;
	}

	R_PLANE const p = *in;
	float const length = sqrtf(p.a * p.a + p.b * p.b + p.c * p.c);

	if (length != 0.0f)
	{
		out->a = p.a / length;
		out->b = p.b / length;
		out->c = p.c / length;
		out->d = p.d / length;
	}
	else
	{
		out->a = 0.0f;
		out->b = 0.0f;
		out->c = 0.0f;
		out->d = 0.0f;
	}

	return out;
}

float R_ToRadian(float degrees)
{
	return degrees * (kPi / 180.0f);
}

#endif   // USE_D3D9
