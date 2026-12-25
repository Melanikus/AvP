// render_math.cpp: the matrix, vector and plane maths of render_math.h, in plain C++. Written 2026-12-15 for the AvP port (the Linux build).
// render_math.cpp: the matrix, vector and plane maths of render_math.h, in plain C++, for the build with no Direct3D (the Linux build). Without it that build would have no matrices or vectors to draw with.
//
// This file is for the build with no Direct3D. With USE_D3D9 the same names are D3DX's own (render_math.h), so there is nothing here to build, and the file is empty.
//
// THE SAME NUMBERS AS D3DX, TO THE LAST BIT. D3DX was run on Windows with 3000 inputs for each function and its answers kept (tests/render_math/golden-d3dx9_43.txt);
// each formula below is the one that gave those answers exactly, found by trying the ways a sum could be added up and a quotient worked out. Where it is not the plain
// way, a comment says what D3DX does and what was measured. The short of it:
//   * a SUM of products is added in the order D3DX adds it, which is not always left to right (R_MatrixMultiply, R_Vec3TransformCoord);
//   * a DIFFERENCE or a QUOTIENT of the depth planes (zFar - zNear) is worked out in double precision and rounded once (the two projections);
//   * a 1 OVER a square root or a number (R_Vec3Normalize, R_PlaneNormalize, R_Vec3TransformCoord) is what D3DX gets from the CPU's own estimate instruction, with
//     one step of Newton's method after it. The estimate is a little different from one maker of CPUs to another, so these three give D3DX's numbers on the same
//     CPU, and are at most a few floats from them on another (tests/render_math_test.cpp checks both). With no such instruction the plain division is used.
// There is no "fused multiply and add" here: the build turns it off (-ffp-contract=off), and each line's meaning must not change if a compiler is told otherwise.
// A value with no good answer: a vector or plane of no length comes out all zeros (D3DX looks for that one), and a point carried to w = 0 comes out as
// not-a-number (D3DX does not look for it): both as D3DX answers them, measured.

#ifndef USE_D3D9

#include "render_math.h"
#include "real_numbers.h"   // NotANumberFloat: the edges' answer, made from its bits

#include <math.h>

// The CPU's own "estimate of 1 over x" and "estimate of 1 over the square root of x" (SSE: rcpss and rsqrtss) are what D3DX starts from. A build that cannot use them
// (another kind of CPU), or is told not to (-DRENDER_MATH_NO_ESTIMATES, which the test uses to try the plain way), divides instead.
#if (defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)) && !defined(RENDER_MATH_NO_ESTIMATES)
#include <xmmintrin.h>
#define RENDER_MATH_ESTIMATES 1
#endif

// The two reciprocals this file needs, worked as D3DX works them (the CPU's estimate and one step of Newton's method), kept to this file.
namespace
{
	// The pi D3DX uses (D3DX_PI), as a float; its 180 degrees to radians is this over 180, worked out in floats, as D3DXToRadian does
	float const kPi = 3.141592654f;

	// 1 / x as D3DX gets it: the CPU's estimate (good to about 12 bits), then one step of Newton's method, r' = 2r - x*r*r, which brings it to about 22
	float OneOver(float x)
	{
#ifdef RENDER_MATH_ESTIMATES
		float const r = _mm_cvtss_f32(_mm_rcp_ss(_mm_set_ss(x)));

		return (r + r) - x * r * r;
#else
		// what the estimate and the step make of a zero, so the answers at the edges are the same: not-a-number
		return (x == 0.0f) ? NotANumberFloat() : 1.0f / x;
#endif
	}

	// 1 / sqrt(x) as D3DX gets it: the CPU's estimate, then one step of Newton's method, r' = 0.5 * r * (3 - x*r*r)
	float OneOverSquareRoot(float x)
	{
#ifdef RENDER_MATH_ESTIMATES
		float const r = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x)));

		return 0.5f * r * (3.0f - x * r * r);
#else
		// what the estimate and the step make of an infinity, so the answers at the edges are the same: not-a-number
		return (x == INFINITY) ? NotANumberFloat() : 1.0f / sqrtf(x);
#endif
	}
}

// R_MATRIX::R_MATRIX: makes a matrix from its sixteen numbers, row by row.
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

// R_MATRIX::operator(): the number at a row and a column, which can be changed.
float &R_MATRIX::operator()(unsigned row, unsigned column)
{
	return m[row > 3 ? 3 : row][column > 3 ? 3 : column];
}

// R_MATRIX::operator() const: the number at a row and a column.
float R_MATRIX::operator()(unsigned row, unsigned column) const
{
	return m[row > 3 ? 3 : row][column > 3 ? 3 : column];
}

// R_MATRIX::operator*: this matrix times another, as R_MatrixMultiply works it.
R_MATRIX R_MATRIX::operator*(const R_MATRIX &second) const
{
	R_MATRIX product;

	R_MatrixMultiply(&product, this, &second);
	return product;
}

// R_MATRIX::operator*=: this matrix times another, kept in this one.
R_MATRIX &R_MATRIX::operator*=(const R_MATRIX &second)
{
	R_MatrixMultiply(this, this, &second);
	return *this;
}

// R_MATRIX::operator==: whether all sixteen numbers are equal.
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

// R_MATRIX::operator!=: whether any of the sixteen numbers differs.
bool R_MATRIX::operator!=(const R_MATRIX &other) const
{
	return !(*this == other);
}

// R_MatrixIdentity: makes the identity matrix.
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

// R_MatrixTranspose: makes the matrix with rows and columns swapped.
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

// R_MatrixMultiply: first times second, each sum added in the order D3DX adds it.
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
			float const p0 = first->m[row][0] * second->m[0][column];
			float const p1 = first->m[row][1] * second->m[1][column];
			float const p2 = first->m[row][2] * second->m[2][column];
			float const p3 = first->m[row][3] * second->m[3][column];

			// D3DX adds the first and last rows of the product as (p0 + p1) + (p2 + p3), and the two rows between them one after the other, ((p0 + p1) + p2) + p3
			// (measured: it is the way D3DX's answers, bit for bit, come out; floats added in another order differ in the last bit)
			product.m[row][column] = (row == 0 || row == 3) ? (p0 + p1) + (p2 + p3) : ((p0 + p1) + p2) + p3;
		}
	}

	*out = product;
	return out;
}

// R_MatrixPerspectiveFovLH: a left-handed perspective projection from the field of view, the aspect and the near and far planes (the depth planes' sums in double precision, as D3DX).
R_MATRIX *R_MatrixPerspectiveFovLH(R_MATRIX *out, float fovY, float aspect, float zNear, float zFar)
{
	if (out == NULL)
	{
		return NULL;
	}

	// How much the picture is stretched up and down (the cotangent of half the field of view: the cosine over the sine, each rounded to a float first, as D3DX
	// does), and across (the same, over the aspect). The half of a float is exact, so the angle is the one given.
	double const halfAngle = (double)(fovY * 0.5f);
	float const yScale = (float)cos(halfAngle) / (float)sin(halfAngle);
	float const xScale = yScale / aspect;

	// zFar over the distance between the planes, the distance taken in double precision (D3DX does) and the quotient rounded once
	float const depth = (float)((double)zFar / ((double)zFar - (double)zNear));

	R_MatrixIdentity(out);
	out->_11 = xScale;
	out->_22 = yScale;
	out->_33 = depth;
	out->_34 = 1.0f;
	out->_43 = -zNear * depth;
	out->_44 = 0.0f;
	return out;
}

// R_MatrixOrthoLH: a left-handed orthographic projection of this width and height between the near and far planes.
R_MATRIX *R_MatrixOrthoLH(R_MATRIX *out, float width, float height, float zNear, float zFar)
{
	if (out == NULL)
	{
		return NULL;
	}

	// 1 over the distance between the planes, the distance taken in double precision (D3DX does) and the quotient rounded once; the move in depth is the near
	// plane times that rounded number
	float const depthScale = (float)(1.0 / ((double)zFar - (double)zNear));

	R_MatrixIdentity(out);
	out->_11 = 2.0f / width;
	out->_22 = 2.0f / height;
	out->_33 = depthScale;
	out->_43 = -zNear * depthScale;
	return out;
}

// R_Vec3Dot: the dot product of two vectors.
float R_Vec3Dot(const R_VECTOR3 *first, const R_VECTOR3 *second)
{
	if (first == NULL || second == NULL)
	{
		return 0.0f;
	}

	return first->x * second->x + first->y * second->y + first->z * second->z;
}

// R_Vec3Cross: the cross product of two vectors.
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

// R_Vec3Normalize: a vector made one long (a vector of no length comes out all zeros, as D3DX gives).
R_VECTOR3 *R_Vec3Normalize(R_VECTOR3 *out, const R_VECTOR3 *in)
{
	if (out == NULL || in == NULL)
	{
		return NULL;
	}

	// D3DX multiplies by 1 over the square root of the sum of squares, and gives zeros for a vector of no length (which has no such number)
	R_VECTOR3 const v = *in;
	float const sumOfSquares = v.x * v.x + v.y * v.y + v.z * v.z;
	float const scale = (sumOfSquares == 0.0f) ? 0.0f : OneOverSquareRoot(sumOfSquares);

	out->x = v.x * scale;
	out->y = v.y * scale;
	out->z = v.z * scale;
	return out;
}

// R_Vec3TransformCoord: a point carried through a matrix and divided by w (a point carried to w = 0 comes out as not a number, as D3DX gives).
R_VECTOR3 *R_Vec3TransformCoord(R_VECTOR3 *out, const R_VECTOR3 *point, const R_MATRIX *matrix)
{
	if (out == NULL || point == NULL || matrix == NULL)
	{
		return NULL;
	}

	// Each sum is added as (x's + y's) + (z's + the move), as D3DX adds it; then each is multiplied by 1 over w (D3DX does not divide). A point carried to w = 0
	// has no such number and comes out as not-a-number, as it does in D3DX (which does not look for it).
	R_VECTOR3 const p = *point;
	float const w = (matrix->_14 * p.x + matrix->_24 * p.y) + (matrix->_34 * p.z + matrix->_44);
	float const x = (matrix->_11 * p.x + matrix->_21 * p.y) + (matrix->_31 * p.z + matrix->_41);
	float const y = (matrix->_12 * p.x + matrix->_22 * p.y) + (matrix->_32 * p.z + matrix->_42);
	float const z = (matrix->_13 * p.x + matrix->_23 * p.y) + (matrix->_33 * p.z + matrix->_43);
	float const scale = OneOver(w);

	out->x = x * scale;
	out->y = y * scale;
	out->z = z * scale;
	return out;
}

// R_PlaneDotCoord: the distance of a point from a plane, in the plane's own units.
float R_PlaneDotCoord(const R_PLANE *plane, const R_VECTOR3 *point)
{
	if (plane == NULL || point == NULL)
	{
		return 0.0f;
	}

	return plane->a * point->x + plane->b * point->y + plane->c * point->z + plane->d;
}

// R_PlaneNormalize: a plane with its normal made one long (a plane of no length comes out all zeros, as D3DX gives).
R_PLANE *R_PlaneNormalize(R_PLANE *out, const R_PLANE *in)
{
	if (out == NULL || in == NULL)
	{
		return NULL;
	}

	// As R_Vec3Normalize: all four numbers are multiplied by 1 over the square root of the sum of the squares of the first three, and all four are zero for a
	// plane with no direction (its d too)
	R_PLANE const p = *in;
	float const sumOfSquares = p.a * p.a + p.b * p.b + p.c * p.c;
	float const scale = (sumOfSquares == 0.0f) ? 0.0f : OneOverSquareRoot(sumOfSquares);

	out->a = p.a * scale;
	out->b = p.b * scale;
	out->c = p.c * scale;
	out->d = p.d * scale;
	return out;
}

// R_ToRadian: degrees in radians, as D3DX works it in floats.
float R_ToRadian(float degrees)
{
	return degrees * (kPi / 180.0f);
}

#endif   // USE_D3D9
