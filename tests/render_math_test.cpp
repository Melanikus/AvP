// The test of avpx/renderer/shared/render_math.cpp: the matrix, vector and plane maths the renderer takes from D3DX, written as our own for the build with no Direct3D.
// Written 2026-12-15 for the AvP port (the Linux build).
//
// WHAT IT'S FOR. D3DX is Windows-only, so the Linux game cannot call it. render_math.h gives the game the same names with our own maths behind them, and the game's
// pictures must come out the same on both systems. This test says what ours does, and how far it is from D3DX's.
//
// WHAT IT CHECKS, in four parts.
//   1. What a function MEANS, by numbers a person can check: the identity, the order a product is taken in, where a translation lands, what a projection does to the
//      near and the far plane, the length of a normalized vector. These do not need D3DX.
//   2. What a function does with its OUTPUT being one of its INPUTS (the game writes R_Vec3Normalize(&v, &v) and R_MatrixMultiply(&a, &a, &b)), and with a
//      pointer that is NULL (no crash).
//   3. The LAYOUT: 64, 16 and 12 bytes, and the names of the places (_41 is m[3][0]).
//   4. The SAME INPUTS THROUGH D3DX AND THROUGH OURS. tests/render_math/golden-d3dx9_43.txt holds what D3DX answered on Windows (written by
//      tests/render_math/d3dx_golden_tool.cpp); the inputs are made again here (tests/render_math/render_math_cases.h), run through ours, and each answer is
//      counted: the same bits, or how many floats apart. Every one must be D3DX's to the bit. The one exception: three functions start from the CPU's estimate of a
//      reciprocal, as D3DX does, and a CPU of another maker estimates a little differently. The file says what the CPU that wrote it estimated; if this CPU
//      estimates the same, those three must be exact too, and if not, they may be up to kLooseApart floats away on ordinary inputs, and the test says so.
// Run it from the top of the repository: it reads tests/render_math/golden-d3dx9_43.txt from there.

#include "render_math.h"
#include "render_math_cases.h"
#include "render_math_own_ops.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace RenderMathCases;

static int checksFailed = 0;
static int checksRun = 0;

static void Check(bool passed, const char *what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static bool Near(float a, float b, float tolerance)
{
	return fabsf(a - b) <= tolerance;
}

// Equal to within a few floats' worth: the point carried by w = 1 is multiplied by an estimate of 1/w, as D3DX does it, so 3 comes out as 2.9999998
static bool NearRel(float a, float b)
{
	float const scale = fabsf(b) > 1.0f ? fabsf(b) : 1.0f;

	return fabsf(a - b) <= 1.0e-6f * scale;
}

static bool Same(const R_MATRIX &a, const R_MATRIX &b)
{
	return memcmp(&a, &b, sizeof(R_MATRIX)) == 0;
}

static R_MATRIX Counting()
{
	// _11 = 1, _12 = 2 ... _44 = 16: every place has a number of its own
	return R_MATRIX(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16);
}

static R_MATRIX Translation(float x, float y, float z)
{
	R_MATRIX m;

	R_MatrixIdentity(&m);
	m._41 = x;
	m._42 = y;
	m._43 = z;
	return m;
}

static R_MATRIX Scale(float s)
{
	R_MATRIX m;

	R_MatrixIdentity(&m);
	m._11 = m._22 = m._33 = s;
	return m;
}

static void TestLayout()
{
	printf("the layout\n");

	R_MATRIX m = Counting();

	Check(sizeof(R_MATRIX) == 64 && sizeof(R_PLANE) == 16 && sizeof(R_VECTOR3) == 12, "the sizes are 64, 16 and 12 bytes");
	Check(m._11 == 1 && m._14 == 4 && m._21 == 5 && m._44 == 16 && m._32 == 10, "the places are named row then column, counted from 1");
	Check(m.m[0][0] == 1 && m.m[0][3] == 4 && m.m[1][0] == 5 && m.m[3][3] == 16 && m.m[2][1] == 10, "m[row][column] is the same place, counted from 0");
	Check(m(2, 1) == 10 && m(3, 3) == 16 && m(0, 0) == 1, "m(row, column) is the same place too");

	// a place past the matrix is the last place, never memory outside it
	R_MATRIX &mm = m;

	mm(9, 9) = 99.0f;
	Check(m._44 == 99.0f, "a row or column of 4 or more is held to the last, and never writes outside the matrix");

	float floats[16];
	R_MATRIX n = Counting();

	memcpy(floats, &n, 64);
	bool inOrder = true;

	for (int i = 0; i < 16; i++)
	{
		inOrder = inOrder && floats[i] == (float)(i + 1);
	}

	Check(inOrder, "in memory the 16 floats are _11, _12 ... _44 in that order");

	R_VECTOR3 v(1.0f, 2.0f, 3.0f);
	R_PLANE p(4.0f, 5.0f, 6.0f, 7.0f);
	float vf[3], pf[4];

	memcpy(vf, &v, 12);
	memcpy(pf, &p, 16);
	Check(vf[0] == 1 && vf[1] == 2 && vf[2] == 3 && pf[0] == 4 && pf[1] == 5 && pf[2] == 6 && pf[3] == 7, "a vector is x, y, z and a plane is a, b, c, d, in memory");
	Check(R_MATRIX(Counting()) == Counting() && !(Counting() != Counting()) && Counting() != Translation(1, 2, 3), "== and != compare every place");
}

static void TestMatrices()
{
	printf("matrices\n");

	R_MATRIX identity;
	R_MatrixIdentity(&identity);
	Check(identity._11 == 1 && identity._22 == 1 && identity._33 == 1 && identity._44 == 1 && identity._12 == 0 && identity._21 == 0 && identity._43 == 0,
		"the identity has 1 on the diagonal and 0 everywhere else");
	Check(R_MatrixIdentity(&identity) == &identity, "a function answers the matrix it was given to write");

	// transpose
	R_MATRIX counting = Counting();
	R_MATRIX turned;

	R_MatrixTranspose(&turned, &counting);
	Check(turned._12 == 5 && turned._21 == 2 && turned._14 == 13 && turned._41 == 4 && turned._11 == 1 && turned._44 == 16 && turned._23 == 10, "a transpose swaps rows and columns");

	R_MATRIX twice;

	R_MatrixTranspose(&twice, &turned);
	Check(Same(twice, counting), "turned twice, a matrix is as it was");

	R_MATRIX inPlace = Counting();

	R_MatrixTranspose(&inPlace, &inPlace);
	Check(Same(inPlace, turned), "a transpose with the answer written over its own input is the same as to another place");

	// multiply
	R_MATRIX product;

	R_MatrixMultiply(&product, &counting, &identity);
	Check(Same(product, counting), "a matrix times the identity is the matrix");
	R_MatrixMultiply(&product, &identity, &counting);
	Check(Same(product, counting), "the identity times a matrix is the matrix");

	R_MATRIX moved = Translation(1, 2, 3);
	R_MATRIX movedAgain = Translation(4, 5, 6);

	R_MatrixMultiply(&product, &moved, &movedAgain);
	Check(product._41 == 5 && product._42 == 7 && product._43 == 9 && product._11 == 1 && product._44 == 1, "two moves are one move of the two added");

	// the order: row vectors, so a * b carries a point by a first and then by b
	R_VECTOR3 point(1, 1, 1);
	R_VECTOR3 carried;
	R_MATRIX scaleThenMove;
	R_MATRIX moveThenScale;
	R_MATRIX two = Scale(2);
	R_MATRIX oneRight = Translation(1, 0, 0);

	R_MatrixMultiply(&scaleThenMove, &two, &oneRight);
	R_Vec3TransformCoord(&carried, &point, &scaleThenMove);
	Check(NearRel(carried.x, 3) && NearRel(carried.y, 2) && NearRel(carried.z, 2), "a * b carries a point by a first, then by b: scaled to 2, then moved by 1");
	R_MatrixMultiply(&moveThenScale, &oneRight, &two);
	R_Vec3TransformCoord(&carried, &point, &moveThenScale);
	Check(NearRel(carried.x, 4) && NearRel(carried.y, 2) && NearRel(carried.z, 2), "and the other way round: moved by 1, then scaled to 2");

	// the operators are the same thing
	R_MATRIX viaOperator = two * oneRight;

	Check(Same(viaOperator, scaleThenMove), "operator * is R_MatrixMultiply");

	R_MATRIX three = Scale(2);

	three *= oneRight;
	Check(Same(three, scaleThenMove), "operator *= too");

	R_MATRIX chain = two * oneRight * two;
	R_MATRIX step;

	R_MatrixMultiply(&step, &scaleThenMove, &two);
	Check(Same(chain, step), "a chain of products is taken from the left, a * b * c is (a * b) * c");

	// the answer written over either input
	R_MATRIX a = Counting();
	R_MATRIX b = Translation(7, 8, 9);
	R_MATRIX expected;

	R_MatrixMultiply(&expected, &a, &b);
	R_MatrixMultiply(&a, &a, &b);
	Check(Same(a, expected), "a product written over its first input is the same as to another place");

	R_MATRIX a2 = Counting();
	R_MATRIX b2 = Translation(7, 8, 9);

	R_MatrixMultiply(&b2, &a2, &b2);
	Check(Same(b2, expected), "and written over its second input");

	// the projection (a fov of 90 degrees up and down, as wide as high: the edges of the picture are the lines at 45 degrees)
	R_MATRIX projection;
	float const zn = 1.0f, zf = 101.0f;

	R_MatrixPerspectiveFovLH(&projection, R_ToRadian(90.0f), 1.0f, zn, zf);
	Check(Near(projection._11, 1.0f, 1e-6f) && Near(projection._22, 1.0f, 1e-6f), "a 90 degree view of a square picture stretches by 1 across and 1 up");
	Check(projection._34 == 1.0f && projection._44 == 0.0f && projection._12 == 0 && projection._13 == 0 && projection._41 == 0 && projection._42 == 0 && projection._14 == 0,
		"it puts the depth in w (the picture's shrink with distance): _34 = 1, _44 = 0");

	R_VECTOR3 nearPoint(0, 0, zn), farPoint(0, 0, zf), cornerPoint(50, -50, 50);

	R_Vec3TransformCoord(&carried, &nearPoint, &projection);
	Check(Near(carried.z, 0.0f, 1e-6f), "a point on the near plane comes out at depth 0");
	R_Vec3TransformCoord(&carried, &farPoint, &projection);
	Check(Near(carried.z, 1.0f, 1e-5f), "a point on the far plane comes out at depth 1");
	R_Vec3TransformCoord(&carried, &cornerPoint, &projection);
	Check(Near(carried.x, 1.0f, 1e-5f) && Near(carried.y, -1.0f, 1e-5f), "a point on the 45 degree line comes out at the edge of the picture: x = 1, y = -1");

	R_MATRIX wide;

	R_MatrixPerspectiveFovLH(&wide, R_ToRadian(90.0f), 2.0f, zn, zf);
	Check(Near(wide._11, 0.5f, 1e-6f) && Near(wide._22, 1.0f, 1e-6f), "a picture twice as wide as high is stretched half as much across");

	// the flat view the game's pictures are drawn in (2 across, -2 down, 1 to 10): turned over, so the bottom of the picture is the top
	R_MATRIX flat;

	R_MatrixOrthoLH(&flat, 2.0f, -2.0f, 1.0f, 10.0f);
	Check(flat._11 == 1.0f && flat._22 == -1.0f && Near(flat._33, 1.0f / 9.0f, 1e-7f) && Near(flat._43, -1.0f / 9.0f, 1e-7f) && flat._44 == 1.0f && flat._34 == 0.0f,
		"a flat view 2 across and -2 down, between 1 and 10: _11 = 1, _22 = -1, _33 = 1/9, _43 = -1/9");
	R_VECTOR3 nearFlat(0.5f, 0.5f, 1.0f), farFlat(0.5f, 0.5f, 10.0f);

	R_Vec3TransformCoord(&carried, &nearFlat, &flat);
	Check(Near(carried.x, 0.5f, 1e-6f) && Near(carried.y, -0.5f, 1e-6f) && Near(carried.z, 0.0f, 1e-6f), "it keeps the sideways places, turns the up places over, and puts the near plane at depth 0");
	R_Vec3TransformCoord(&carried, &farFlat, &flat);
	Check(Near(carried.z, 1.0f, 1e-6f), "and the far plane at depth 1");
}

static void TestVectors()
{
	printf("vectors and planes\n");

	R_VECTOR3 x(1, 0, 0), y(0, 1, 0), z(0, 0, 1), crossed;

	Check(R_Vec3Dot(&x, &y) == 0 && R_Vec3Dot(&x, &x) == 1, "the dot product of two axes is 0, and of an axis with itself is 1");
	R_VECTOR3 a(1, 2, 3), b(4, 5, 6);
	Check(R_Vec3Dot(&a, &b) == 32.0f, "(1, 2, 3) . (4, 5, 6) is 32");

	R_Vec3Cross(&crossed, &x, &y);
	Check(crossed.x == 0 && crossed.y == 0 && crossed.z == 1, "x cross y is z (the left-handed order of D3D)");
	R_Vec3Cross(&crossed, &y, &x);
	Check(crossed.x == 0 && crossed.y == 0 && crossed.z == -1, "y cross x is -z");
	R_Vec3Cross(&crossed, &y, &z);
	Check(crossed.x == 1 && crossed.y == 0 && crossed.z == 0, "y cross z is x");

	R_VECTOR3 over(1, 2, 3);

	R_Vec3Cross(&over, &over, &b);
	R_VECTOR3 expectedCross;

	R_Vec3Cross(&expectedCross, &a, &b);
	Check(over.x == expectedCross.x && over.y == expectedCross.y && over.z == expectedCross.z, "a cross product written over its first input is the same as to another place");

	R_VECTOR3 other(4, 5, 6);

	R_Vec3Cross(&other, &a, &other);
	Check(other.x == expectedCross.x && other.y == expectedCross.y && other.z == expectedCross.z, "and written over its second input");

	R_VECTOR3 v(3, 4, 0), normal;

	R_Vec3Normalize(&normal, &v);
	Check(Near(normal.x, 0.6f, 1e-7f) && Near(normal.y, 0.8f, 1e-7f) && normal.z == 0, "(3, 4, 0) normalized is (0.6, 0.8, 0)");
	R_Vec3Normalize(&v, &v);
	Check(v.x == normal.x && v.y == normal.y && v.z == normal.z, "a normalize written over its input is the same as to another place");

	R_VECTOR3 zero(0, 0, 0), zeroNormal(7, 7, 7);

	R_Vec3Normalize(&zeroNormal, &zero);
	Check(zeroNormal.x == 0 && zeroNormal.y == 0 && zeroNormal.z == 0, "a vector with no length normalizes to zeros (D3DX looks for that one)");

	R_VECTOR3 point(1, 2, 3), carried;
	R_MATRIX moved = Translation(10, 20, 30);

	R_Vec3TransformCoord(&carried, &point, &moved);
	Check(NearRel(carried.x, 11) && NearRel(carried.y, 22) && NearRel(carried.z, 33), "a point carried by a move is moved");
	R_Vec3TransformCoord(&point, &point, &moved);
	Check(point.x == carried.x && point.y == carried.y && point.z == carried.z, "carried over its own place, the answer is the same");

	R_MATRIX shrink;

	R_MatrixIdentity(&shrink);
	shrink._34 = 1.0f;
	shrink._44 = 0.0f;
	R_VECTOR3 far(2, 4, 8);

	R_Vec3TransformCoord(&carried, &far, &shrink);
	Check(NearRel(carried.x, 0.25f) && NearRel(carried.y, 0.5f) && NearRel(carried.z, 1.0f), "w is divided out: a matrix that puts the depth in w shrinks a point by it");

	R_MATRIX atInfinity;

	R_MatrixIdentity(&atInfinity);
	atInfinity._44 = 0.0f;
	R_VECTOR3 gone(1, 2, 3);

	R_Vec3TransformCoord(&carried, &gone, &atInfinity);
	Check(IsNan(carried.x) && IsNan(carried.y) && IsNan(carried.z), "a point carried to w = 0 comes out as not-a-number, as D3DX gives it (it does not look for it)");

	R_PLANE plane(0, 1, 0, -2);
	R_VECTOR3 above(5, 7, 1);

	Check(R_PlaneDotCoord(&plane, &above) == 5.0f, "a point 7 up from a plane at height 2 is 5 from it");
	R_VECTOR3 under(0, -1, 0);
	Check(R_PlaneDotCoord(&plane, &under) == -3.0f, "and 3 on the other side when under it");

	R_PLANE tilted(0, 3, 4, 10), tiltedNormal;

	R_PlaneNormalize(&tiltedNormal, &tilted);
	Check(Near(tiltedNormal.a, 0, 0) && Near(tiltedNormal.b, 0.6f, 1e-7f) && Near(tiltedNormal.c, 0.8f, 1e-7f) && Near(tiltedNormal.d, 2.0f, 1e-6f), "the plane (0, 3, 4, 10) normalized is (0, 0.6, 0.8, 2)");
	R_PlaneNormalize(&tilted, &tilted);
	Check(tilted.a == tiltedNormal.a && tilted.b == tiltedNormal.b && tilted.c == tiltedNormal.c && tilted.d == tiltedNormal.d, "a plane normalized over its input is the same as to another place");

	R_PLANE nothing(0, 0, 0, 5), nothingNormal(1, 1, 1, 1);

	R_PlaneNormalize(&nothingNormal, &nothing);
	Check(nothingNormal.a == 0 && nothingNormal.b == 0 && nothingNormal.c == 0 && nothingNormal.d == 0, "a plane with no direction normalizes to zeros, its d too");

	Check(R_ToRadian(0.0f) == 0.0f && Near(R_ToRadian(180.0f), 3.14159265f, 1e-6f) && Near(R_ToRadian(90.0f), 1.57079633f, 1e-6f) && Near(R_ToRadian(-45.0f), -0.785398163f, 1e-7f),
		"degrees to radians: 0, 180 is pi, 90 is half of it, and the sign goes with it");
}

static void TestNullPointers()
{
	printf("null pointers (a mistake in the game's own code must not become a crash)\n");

	R_MATRIX m = Counting();
	R_VECTOR3 v(1, 2, 3);
	R_PLANE p(1, 2, 3, 4);
	R_MATRIX before = m;

	Check(R_MatrixIdentity(NULL) == NULL, "R_MatrixIdentity(NULL) answers NULL");
	Check(R_MatrixTranspose(NULL, &m) == NULL && R_MatrixTranspose(&m, NULL) == NULL, "R_MatrixTranspose with a NULL answers NULL");
	Check(R_MatrixMultiply(NULL, &m, &m) == NULL && R_MatrixMultiply(&m, NULL, &m) == NULL && R_MatrixMultiply(&m, &m, NULL) == NULL, "R_MatrixMultiply with a NULL answers NULL");
	Check(Same(m, before), "and the matrix it was to write is as it was");
	Check(R_MatrixPerspectiveFovLH(NULL, 1, 1, 1, 2) == NULL && R_MatrixOrthoLH(NULL, 1, 1, 1, 2) == NULL, "the two projections answer NULL for a NULL");
	Check(R_Vec3Dot(NULL, &v) == 0.0f && R_Vec3Dot(&v, NULL) == 0.0f, "R_Vec3Dot with a NULL is 0");
	Check(R_Vec3Cross(NULL, &v, &v) == NULL && R_Vec3Cross(&v, NULL, &v) == NULL && R_Vec3Cross(&v, &v, NULL) == NULL, "R_Vec3Cross with a NULL answers NULL");
	Check(R_Vec3Normalize(NULL, &v) == NULL && R_Vec3Normalize(&v, NULL) == NULL, "R_Vec3Normalize with a NULL answers NULL");
	Check(R_Vec3TransformCoord(NULL, &v, &m) == NULL && R_Vec3TransformCoord(&v, NULL, &m) == NULL && R_Vec3TransformCoord(&v, &v, NULL) == NULL, "R_Vec3TransformCoord with a NULL answers NULL");
	Check(R_PlaneDotCoord(NULL, &v) == 0.0f && R_PlaneDotCoord(&p, NULL) == 0.0f, "R_PlaneDotCoord with a NULL is 0");
	Check(R_PlaneNormalize(NULL, &p) == NULL && R_PlaneNormalize(&p, NULL) == NULL, "R_PlaneNormalize with a NULL answers NULL");
	Check(v.x == 1 && v.y == 2 && v.z == 3 && p.a == 1 && p.d == 4, "and the vector and the plane it was to write are as they were");
}

// The three functions that start from the CPU's estimate of a reciprocal (render_math.cpp), so they follow the CPU that runs them
static bool UsesEstimate(int operation)
{
	return operation == kNormalize || operation == kTransformCoord || operation == kPlaneNormalize;
}

// How far from D3DX, in floats, those three may be on ordinary inputs when this CPU's estimates are not the golden file's CPU's: a CPU's estimate is good to about 12
// bits, one step of Newton's method takes it to about 22, so two CPUs' answers can part by a few floats, and no more than 8
static int64_t const kLooseApart = 8;

struct GoldenResult
{
	long cases;
	long sameBits;        // all of them, special inputs too, a not-a-number counting as the same only if its bits are
	long within1;
	long apart;           // more than 1 float apart
	int64_t worstOrdinary; // the most floats apart, on ordinary inputs (the special inputs are the first cases: zeros, and the largest and smallest floats)
	int worstCase;
};

static bool ReadGoldenOperation(FILE *file, int operation, GoldenResult *result)
{
	OperationInfo const &info = Info(operation);
	char line[1024];
	char name[64];
	int floatsOut = 0, cases = 0;

	// the line that opens the operation
	for (;;)
	{
		if (fgets(line, sizeof(line), file) == NULL)
		{
			return false;
		}

		if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
		{
			continue;
		}

		break;
	}

	if (sscanf(line, "operation %63s %d %d", name, &floatsOut, &cases) != 3 || strcmp(name, info.name) != 0 || floatsOut != info.floatsOut || cases != info.cases)
	{
		printf("  the golden file's line is not the operation %s with %d numbers and %d cases: %.80s\n", info.name, info.floatsOut, info.cases, line);
		return false;
	}

	result->cases = info.cases;
	result->sameBits = result->within1 = result->apart = 0;
	result->worstOrdinary = 0;
	result->worstCase = -1;

	for (int which = 0; which < info.cases; which++)
	{
		if (fgets(line, sizeof(line), file) == NULL)
		{
			printf("  the golden file ends in the middle of %s, at case %d\n", info.name, which);
			return false;
		}

		float expected[kMostFloatsOut];
		char *at = line;

		for (int i = 0; i < info.floatsOut; i++)
		{
			char *end = NULL;
			unsigned long bits = strtoul(at, &end, 16);

			if (end == at || bits > 0xFFFFFFFFul)
			{
				printf("  a number of the golden file is not a 32-bit hex word: %s case %d\n", info.name, which);
				return false;
			}

			expected[i] = FromBits((uint32_t)bits);
			at = end;
		}

		float in[kMostFloatsIn] = { 0 };
		float ours[kMostFloatsOut] = { 0 };

		MakeInputs(operation, which, in);
		RunOwn(operation, in, ours);

		bool bitsSame = true;
		int64_t caseWorst = 0;

		for (int i = 0; i < info.floatsOut; i++)
		{
			if (Bits(expected[i]) != Bits(ours[i]))
			{
				bitsSame = false;
			}

			int64_t const ulp = UlpApart(expected[i], ours[i]);

			if (ulp > caseWorst)
			{
				caseWorst = ulp;
			}
		}

		bool const special = which < SpecialCount() * 2 + 1 && operation != kPerspective && operation != kOrtho && operation != kToRadian;

		result->sameBits += bitsSame ? 1 : 0;
		result->within1 += (caseWorst <= 1) ? 1 : 0;
		result->apart += (caseWorst > 1) ? 1 : 0;

		if (!special && caseWorst > result->worstOrdinary)
		{
			result->worstOrdinary = caseWorst;
			result->worstCase = which;
		}
	}

	return true;
}

// The "estimates" line of the golden file: what the CPU that wrote it estimated (render_math_cases.h, EstimateFingerprint)
static bool ReadGoldenEstimates(FILE *file, uint32_t *bits)
{
	char line[1024];

	for (;;)
	{
		if (fgets(line, sizeof(line), file) == NULL)
		{
			return false;
		}

		if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
		{
			continue;
		}

		break;
	}

	if (strncmp(line, "estimates ", 10) != 0)
	{
		return false;
	}

	char *at = line + 10;

	for (int i = 0; i < kFingerprintSize; i++)
	{
		char *end = NULL;
		unsigned long value = strtoul(at, &end, 16);

		if (end == at || value > 0xFFFFFFFFul)
		{
			return false;
		}

		bits[i] = (uint32_t)value;
		at = end;
	}

	return true;
}

static void TestAgainstD3dx()
{
	printf("the same inputs through D3DX (tests/render_math/golden-d3dx9_43.txt) and through ours\n");

	FILE *file = fopen("tests/render_math/golden-d3dx9_43.txt", "rb");

	if (file == NULL)
	{
		Check(false, "tests/render_math/golden-d3dx9_43.txt can be opened (run the test from the top of the repository)");
		return;
	}

	uint32_t golden[kFingerprintSize];
	uint32_t here[kFingerprintSize];

	if (!ReadGoldenEstimates(file, golden))
	{
		Check(false, "the golden file starts with the line of the estimates its CPU gave");
		fclose(file);
		return;
	}

	bool const haveEstimates = EstimateFingerprint(here);
	bool const sameEstimates = haveEstimates && memcmp(golden, here, sizeof(golden)) == 0;

	if (sameEstimates)
	{
		printf("  this CPU estimates 1/x and 1/sqrt(x) as the CPU that wrote the file did: every answer must be D3DX's to the bit\n");
	}
	else
	{
		printf("  this CPU %s: the three functions that use an estimate may be up to %lld floats from D3DX's on ordinary inputs, the rest must be exact\n",
			haveEstimates ? "estimates 1/x and 1/sqrt(x) differently from the CPU that wrote the file" : "has no estimate instruction (render_math.cpp divides instead)", (long long)kLooseApart);
	}

	for (int operation = 0; operation < kOperationCount; operation++)
	{
		GoldenResult result;

		if (!ReadGoldenOperation(file, operation, &result))
		{
			Check(false, "the golden file is read to the end of every operation");
			fclose(file);
			return;
		}

		OperationInfo const &info = Info(operation);
		char what[256];

		printf("  %-24s %5d cases: same bits %5ld, within 1 float %5ld, more than 1 apart %5ld, most apart (ordinary inputs) %lld\n", info.name, info.cases, result.sameBits,
			result.within1, result.apart, (long long)result.worstOrdinary);

		if (UsesEstimate(operation) && !sameEstimates)
		{
			snprintf(what, sizeof(what), "%s is at most %lld floats from D3DX on ordinary inputs", info.name, (long long)kLooseApart);
			Check(result.worstOrdinary <= kLooseApart, what);
		}
		else
		{
			snprintf(what, sizeof(what), "%s gives D3DX's answer to the bit, in all %d cases", info.name, info.cases);
			Check(result.sameBits == result.cases, what);
		}
	}

	fclose(file);
}

int main()
{
	TestLayout();
	TestMatrices();
	TestVectors();
	TestNullPointers();
	TestAgainstD3dx();

	if (checksRun == 0)
	{
		printf("FAILED: nothing was tested\n");
		return 1;
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
