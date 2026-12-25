// render_math.h: the matrix, vector and plane maths the renderer takes from Direct3D's helper library (D3DX), as the game's own names.
// Written 2026-12-15 for the AvP port (the Linux build: D3DX is a Windows library, and "no dependencies other than OpenGL" leaves nothing to take it from).
//
// WHAT IT GIVES. Three types and twelve functions. The types are R_MATRIX (4 by 4 floats), R_VECTOR3 (x, y, z) and R_PLANE (a, b, c, d). The functions are the
// ones the game uses, each named like the D3DX one it replaces with R_ in front of what comes after "D3DX": D3DXMatrixMultiply is R_MatrixMultiply,
// D3DXVec3Dot is R_Vec3Dot, D3DXPlaneNormalize is R_PlaneNormalize, and D3DXToRadian (a macro there) is R_ToRadian. The full list is below. The game's code
// changes only these names; every other word of a line that used D3DX stays as it was.
//
// TWO WAYS TO GET THEM, one for each way the game is built.
//   * With USE_D3D9 (the Windows build) the three types ARE D3DX's own (D3DXMATRIX, D3DXVECTOR3, D3DXPLANE), and each function is one line that calls the D3DX
//     function it is named after. So the Windows game is exactly what it was: the same library, the same numbers.
//   * Without USE_D3D9 (the Linux build) the types are plain structs with the same memory layout, and the functions are in render_math.cpp, written out in plain C++
//     with nothing but the C maths library. Nothing there is Windows', Direct3D's or X11's.
// The two give the same numbers, to the last bit: D3DX was run on Windows for 1000 inputs of each function, and ours (built with gcc on Linux) gives every one of them,
// for all twelve (tests/render_math_test.cpp reads D3DX's answers from tests/render_math/golden-d3dx9_43.txt and counts). Three of the functions (R_Vec3Normalize,
// R_PlaneNormalize, R_Vec3TransformCoord) start from the CPU's own estimate of a reciprocal, as D3DX does, and that estimate differs a little between makers of CPUs: on
// a CPU that estimates as the one that made the file they are D3DX's to the bit, and on another they are at most a few floats from it. render_math.cpp says how each
// function reaches D3DX's numbers (a sum added in another order than left to right, a quotient taken in double precision).
//
// THE LAYOUT, which every renderer's shader constants and every file of the game's own relies on, is D3D's: ROW-MAJOR, LEFT-HANDED, ROW VECTORS. A matrix is 16 floats
// in the order _11 _12 _13 _14 _21 ... _44; a point is a row (x, y, z, 1) and is carried over by multiplying it from the left, x' = x*_11 + y*_21 + z*_31 + _41;
// matrices multiply in the order the points meet them (a * b: a first, then b). The size of each type is checked below, so a compiler that padded one would stop
// the build.
//
// NOT HERE: the other D3DX, which is not maths: D3DXSave*, D3DXCompileShader* and the constant tables, D3DXIFF_* and D3DXCreateTexture*. Those belong to each renderer.
//
// What a function does with a value that has no good answer is what D3DX does, measured with D3DX itself: a vector or plane of no length normalizes to zeros, a
// point carried to w = 0 comes out as not-a-number, and a not-a-number goes through as not-a-number. A null pointer is the caller's bug that D3DX crashes on; here
// it is a no-op that answers NULL (or 0 for a number), so a mistake in the game's own code is not made into a crash.

#ifndef RENDER_MATH_H
#define RENDER_MATH_H

#ifdef USE_D3D9

#include <d3d9.h>
#include <d3dx9.h>

// The 4 by 4 matrix: D3DX's own type here, so the Windows game is what it always was
typedef D3DXMATRIX R_MATRIX;
// The plane (a, b, c, d): D3DX's own type here
typedef D3DXPLANE R_PLANE;
// The vector of three floats: D3DX's own type here
typedef D3DXVECTOR3 R_VECTOR3;

// D3DX's MatrixIdentity: the matrix that changes nothing
inline R_MATRIX *R_MatrixIdentity(R_MATRIX *out)
{
	return D3DXMatrixIdentity(out);
}

// D3DX's MatrixTranspose: rows turned into columns
inline R_MATRIX *R_MatrixTranspose(R_MATRIX *out, const R_MATRIX *in)
{
	return D3DXMatrixTranspose(out, in);
}

// D3DX's MatrixMultiply: first, then second
inline R_MATRIX *R_MatrixMultiply(R_MATRIX *out, const R_MATRIX *first, const R_MATRIX *second)
{
	return D3DXMatrixMultiply(out, first, second);
}

// D3DX's MatrixPerspectiveFovLH: a perspective view from the field of view up and down (radians), the width over the height and the near and far planes
inline R_MATRIX *R_MatrixPerspectiveFovLH(R_MATRIX *out, float fovY, float aspect, float zNear, float zFar)
{
	return D3DXMatrixPerspectiveFovLH(out, fovY, aspect, zNear, zFar);
}

// D3DX's MatrixOrthoLH: a flat view of a box of this width and height between the near and far planes
inline R_MATRIX *R_MatrixOrthoLH(R_MATRIX *out, float width, float height, float zNear, float zFar)
{
	return D3DXMatrixOrthoLH(out, width, height, zNear, zFar);
}

// D3DX's Vec3Dot: the dot product of two vectors
inline float R_Vec3Dot(const R_VECTOR3 *first, const R_VECTOR3 *second)
{
	return D3DXVec3Dot(first, second);
}

// D3DX's Vec3Cross: the cross product of two vectors
inline R_VECTOR3 *R_Vec3Cross(R_VECTOR3 *out, const R_VECTOR3 *first, const R_VECTOR3 *second)
{
	return D3DXVec3Cross(out, first, second);
}

// D3DX's Vec3Normalize: the vector made 1 long
inline R_VECTOR3 *R_Vec3Normalize(R_VECTOR3 *out, const R_VECTOR3 *in)
{
	return D3DXVec3Normalize(out, in);
}

// D3DX's Vec3TransformCoord: the point carried by the matrix and divided by the w that comes out
inline R_VECTOR3 *R_Vec3TransformCoord(R_VECTOR3 *out, const R_VECTOR3 *point, const R_MATRIX *matrix)
{
	return D3DXVec3TransformCoord(out, point, matrix);
}

// D3DX's PlaneDotCoord: how far a point is from the plane, times the length of (a, b, c)
inline float R_PlaneDotCoord(const R_PLANE *plane, const R_VECTOR3 *point)
{
	return D3DXPlaneDotCoord(plane, point);
}

// D3DX's PlaneNormalize: the plane's (a, b, c) made 1 long, with d scaled the same
inline R_PLANE *R_PlaneNormalize(R_PLANE *out, const R_PLANE *in)
{
	return D3DXPlaneNormalize(out, in);
}

// D3DX's ToRadian: degrees turned into radians
inline float R_ToRadian(float degrees)
{
	return D3DXToRadian(degrees);
}

#else   // no Direct3D: the same names, in plain C++

#include <stddef.h>

// Three floats: x, y, z, in that order
struct R_VECTOR3
{
	float x, y, z;

	// Starts with nothing set (as D3DX's does)
	R_VECTOR3() {}
	// Starts with the three numbers given
	R_VECTOR3(float newX, float newY, float newZ) : x(newX), y(newY), z(newZ) {}
};

// Four floats: a, b, c, d, in that order
struct R_PLANE
{
	float a, b, c, d;

	// Starts with nothing set
	R_PLANE() {}
	// Starts with the four numbers given
	R_PLANE(float newA, float newB, float newC, float newD) : a(newA), b(newB), c(newC), d(newD) {}
};

// The same 16 floats under two names, as D3D's own matrix type has them: by place (_11 to _44, row then column, counted from 1) or by m[row][column] (from 0).
// A struct inside a union that has no name of its own is something both gcc and Microsoft's compiler take (D3D9's header does the same).
struct R_MATRIX
{
	// The same 16 floats under two names: by place (_11 to _44) or as m[row][column]
	union
	{
		struct
		{
			float _11, _12, _13, _14;
			float _21, _22, _23, _24;
			float _31, _32, _33, _34;
			float _41, _42, _43, _44;
		};
		float m[4][4];
	};

	// Starts with nothing set
	R_MATRIX() {}
	// Starts with the sixteen numbers given, row after row
	R_MATRIX(float f11, float f12, float f13, float f14,
		float f21, float f22, float f23, float f24,
		float f31, float f32, float f33, float f34,
		float f41, float f42, float f43, float f44);

	// m(row, column), counted from 0, held to the matrix: a row or column of 4 or more is taken as 3 (the last), never a place outside it
	float &operator()(unsigned row, unsigned column);
	// The number at (row, column), counted from 0; a row or column of 4 or more is taken as 3
	float operator()(unsigned row, unsigned column) const;

	// the product, a * b: a's carrying first, then b's (R_MatrixMultiply)
	R_MATRIX operator*(const R_MATRIX &second) const;
	R_MATRIX &operator*=(const R_MATRIX &second);

	bool operator==(const R_MATRIX &other) const;
	bool operator!=(const R_MATRIX &other) const;
};

// What the compiler made of them is what the D3D types are, to the byte: the shader constants and the files rely on it
static_assert(sizeof(R_VECTOR3) == 12, "R_VECTOR3 must be 3 floats and nothing else");
static_assert(sizeof(R_PLANE) == 16, "R_PLANE must be 4 floats and nothing else");
static_assert(sizeof(R_MATRIX) == 64, "R_MATRIX must be 16 floats and nothing else");
static_assert(offsetof(R_VECTOR3, z) == 8, "R_VECTOR3 is x, y, z in that order");
static_assert(offsetof(R_PLANE, d) == 12, "R_PLANE is a, b, c, d in that order");
static_assert(offsetof(R_MATRIX, _44) == 60 && offsetof(R_MATRIX, _14) == 12 && offsetof(R_MATRIX, _41) == 48 && offsetof(R_MATRIX, _22) == 20,
	"R_MATRIX is _11 to _44, a row after a row");

// Each function writes its answer to out and answers out, as the D3DX one does, so a call can be used inside another. The caller's out may be one of the inputs
// (R_Vec3Normalize(&v, &v), R_MatrixMultiply(&a, &a, &b)): every function reads what it needs before it writes.
R_MATRIX *R_MatrixIdentity(R_MATRIX *out);
// Row and column swapped, as D3DX's MatrixTranspose does
R_MATRIX *R_MatrixTranspose(R_MATRIX *out, const R_MATRIX *in);
// The product of two matrices, first then second, as D3DX's MatrixMultiply does
R_MATRIX *R_MatrixMultiply(R_MATRIX *out, const R_MATRIX *first, const R_MATRIX *second);

// fovY is the field of view up and down, in radians; aspect is the width over the height; the picture is clipped between zNear and zFar (both in front of the eye)
R_MATRIX *R_MatrixPerspectiveFovLH(R_MATRIX *out, float fovY, float aspect, float zNear, float zFar);

// a box of this width and height around the line of sight, between zNear and zFar. A negative height turns the picture over (the game's flat pictures do that).
R_MATRIX *R_MatrixOrthoLH(R_MATRIX *out, float width, float height, float zNear, float zFar);

// The dot product of two vectors
float R_Vec3Dot(const R_VECTOR3 *first, const R_VECTOR3 *second);
// The cross product of two vectors
R_VECTOR3 *R_Vec3Cross(R_VECTOR3 *out, const R_VECTOR3 *first, const R_VECTOR3 *second);
// The vector made 1 long; a vector of no length comes out as zeros
R_VECTOR3 *R_Vec3Normalize(R_VECTOR3 *out, const R_VECTOR3 *in);

// Carries the point by the matrix with its fourth number 1, then divides by the fourth number that comes out (w): the way a point reaches the screen
R_VECTOR3 *R_Vec3TransformCoord(R_VECTOR3 *out, const R_VECTOR3 *point, const R_MATRIX *matrix);

// How far the point is from the plane, times the length of (a, b, c): a*x + b*y + c*z + d. Positive on the side the plane's (a, b, c) points to.
float R_PlaneDotCoord(const R_PLANE *plane, const R_VECTOR3 *point);

// The plane's (a, b, c) made 1 long, with d scaled the same, so R_PlaneDotCoord then gives a distance
R_PLANE *R_PlaneNormalize(R_PLANE *out, const R_PLANE *in);

// Degrees to radians, with the same constant D3DX uses for pi, so the numbers are the same
float R_ToRadian(float degrees);

#endif   // USE_D3D9

#endif   // RENDER_MATH_H
