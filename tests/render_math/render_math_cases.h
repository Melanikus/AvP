// render_math_cases.h: the inputs of the render_math tests, made the same way on every machine and every compiler. Written 2026-12-15 for the AvP port.
//
// WHY ONE MAKER FOR ALL. The test of avpx/renderer/shared/render_math.cpp compares its answers with what D3DX answered for the SAME inputs. D3DX only runs on Windows, so its
// answers were written to a file once (golden-d3dx9_43.txt, by tests/render_math/d3dx_golden_tool.cpp) and the inputs are made again, number for number, wherever
// the test runs. That only works if the inputs come out the same everywhere, so they are made with whole-number arithmetic and exact float steps only (no
// library function, no rounding that depends on the compiler), and the same few lines serve the tool that writes the file and the test that reads it.
//
// WHAT AN OPERATION IS. Twelve of them, one for each function of render_math.h (the matrix of the identity has no input at all). An operation has a number of
// floats in and a number of floats out; the matrix is 16 floats in the order _11 to _44, the vector 3, the plane 4. Every case of an operation is a row of floats.

#ifndef RENDER_MATH_CASES_H
#define RENDER_MATH_CASES_H

#include <stdint.h>
#include <string.h>

// The CPU's own estimates of 1 over x and 1 over the square root of x (SSE), which D3DX starts from; render_math.cpp uses them the same way
#if (defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)) && !defined(RENDER_MATH_NO_ESTIMATES)
#include <xmmintrin.h>
#define RENDER_MATH_CASES_HAVE_ESTIMATES 1
#endif

namespace RenderMathCases
{
	enum Operation
	{
		kIdentity,
		kTranspose,
		kMultiply,
		kPerspective,
		kOrtho,
		kDot,
		kCross,
		kNormalize,
		kTransformCoord,
		kPlaneDot,
		kPlaneNormalize,
		kToRadian,
		kOperationCount
	};

	struct OperationInfo
	{
		const char *name;
		int floatsIn;
		int floatsOut;
		int cases;
	};

	// The most floats in or out of any one case (a point and a matrix: 3 + 16)
	int const kMostFloatsIn = 32;
	int const kMostFloatsOut = 16;

	inline const OperationInfo &Info(int operation)
	{
		static const OperationInfo infos[kOperationCount] =
		{
			{ "MatrixIdentity", 0, 16, 1 },
			{ "MatrixTranspose", 16, 16, 1000 },
			{ "MatrixMultiply", 32, 16, 1000 },
			{ "MatrixPerspectiveFovLH", 4, 16, 1000 },
			{ "MatrixOrthoLH", 4, 16, 1000 },
			{ "Vec3Dot", 6, 1, 1000 },
			{ "Vec3Cross", 6, 3, 1000 },
			{ "Vec3Normalize", 3, 3, 1000 },
			{ "Vec3TransformCoord", 19, 3, 1000 },
			{ "PlaneDotCoord", 7, 1, 1000 },
			{ "PlaneNormalize", 4, 4, 1000 },
			{ "ToRadian", 1, 1, 1000 }
		};

		return infos[operation];
	}

	// A small, fixed random-number maker (the xorshift of 32 bits): whole-number steps, so it is the same on every compiler
	struct Random
	{
		uint32_t state;

		explicit Random(uint32_t seed) : state(seed == 0 ? 1 : seed) {}

		uint32_t Next()
		{
			state ^= state << 13;
			state ^= state >> 17;
			state ^= state << 5;
			return state;
		}
	};

	inline float FromBits(uint32_t bits)
	{
		float value;

		memcpy(&value, &bits, sizeof(value));
		return value;
	}

	// Three kinds of number, one after the other for each place of a case, so each case mixes sizes:
	//   0: what a level holds: whole steps of 1/4096 between -2048 and 2048 (exact in a float)
	//   1: anything from 2^-30 to 2^30, with a random sign and a random fraction (every bit of the fraction used)
	//   2: between -1 and 1, in steps of 2^-23
	inline float AnyFloat(Random &random, int kind)
	{
		uint32_t const r = random.Next();

		if (kind == 0)
		{
			return (float)((int32_t)(r >> 8) - (1 << 23)) / 4096.0f;
		}

		if (kind == 1)
		{
			uint32_t const exponent = 127u - 30u + (random.Next() % 61u);
			uint32_t const sign = (r >> 31) << 31;

			return FromBits(sign | (exponent << 23) | (r & 0x7FFFFFu));
		}

		return (float)((int32_t)(r >> 8) - (1 << 23)) / 8388608.0f;
	}

	// A number that is not zero, of the same sorts (a divisor, a field of view)
	inline float PositiveFloat(Random &random, float least, float most)
	{
		// 24 bits of fraction, 0 to 1 less 2^-24, and the range is stepped over linearly
		float const fraction = (float)(random.Next() >> 8) / 16777216.0f;

		return least + fraction * (most - least);
	}

	// Numbers a person would try, and a few that break a sum: put in the first cases of an operation that takes numbers of any sort
	inline float Special(int index)
	{
		static const float specials[] =
		{
			0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 2.0f, 3.0f, 64.0f, 1000000.0f, 0.000001f, 1.0e-30f, -1.0e-30f, 1.0e30f, -1.0e30f, 3.4e38f, -3.4e38f,
			1.17549435e-38f, 1.0e-39f, 7.0f, -255.0f
		};

		return specials[index % (int)(sizeof(specials) / sizeof(specials[0]))];
	}

	inline int SpecialCount()
	{
		return 20;
	}

	// The inputs of case number `which` of the operation: floatsIn numbers, the same on every machine. The first cases are fixed (the game's own numbers,
	// and the hard ones); the rest are made from the case number and the operation, so asking for case 17 always gives the same 17.
	inline void MakeInputs(int operation, int which, float *in)
	{
		int const count = Info(operation).floatsIn;
		Random random(0x9E3779B9u ^ ((uint32_t)operation * 0x85EBCA6Bu) ^ ((uint32_t)which * 0xC2B2AE35u));

		// warm the maker up, since close seeds start close
		random.Next();
		random.Next();
		random.Next();

		if (operation == kPerspective)
		{
			// the game's own call (avpx/renderer/direct3d9/d3_func.cpp): 75 degrees up and down, the screen's shape, 64 to 1,000,000; then a spread of shapes and depths
			static const float aspects[] = { 4.0f / 3.0f, 16.0f / 9.0f, 16.0f / 10.0f, 21.0f / 9.0f, 5.0f / 4.0f, 1.0f };

			if (which < 600)
			{
				float const degrees = 30.0f + (float)(which / 6) * 0.9f;   // 30 to 120 degrees in steps of 0.9

				in[0] = degrees * (3.141592654f / 180.0f);
				in[1] = aspects[which % 6];
				in[2] = 64.0f;
				in[3] = 1000000.0f;
			}
			else
			{
				in[0] = PositiveFloat(random, 0.05f, 3.0f);
				in[1] = PositiveFloat(random, 0.25f, 4.0f);
				in[2] = PositiveFloat(random, 0.001f, 1000.0f);
				in[3] = in[2] + PositiveFloat(random, 0.001f, 10000000.0f);
			}

			return;
		}

		if (operation == kOrtho)
		{
			if (which == 0)
			{
				// the game's own call: 2 across, -2 down (turned over), between 1 and 10
				in[0] = 2.0f;
				in[1] = -2.0f;
				in[2] = 1.0f;
				in[3] = 10.0f;
			}
			else
			{
				in[0] = AnyFloat(random, 0);
				in[1] = AnyFloat(random, 0);
				in[2] = PositiveFloat(random, 0.001f, 1000.0f);
				in[3] = in[2] + PositiveFloat(random, 0.001f, 100000.0f);
			}

			return;
		}

		if (operation == kToRadian)
		{
			// every whole degree from -360 to 359, then any number of degrees
			if (which < 720)
			{
				in[0] = (float)(which - 360);
			}
			else
			{
				in[0] = AnyFloat(random, which % 3);
			}

			return;
		}

		// the others: a few cases of special numbers, then a mix of the three kinds
		for (int i = 0; i < count; i++)
		{
			if (which < SpecialCount() * 2)
			{
				// case n uses special n for place 0, and walks through the specials for the other places, so a zero vector or a huge one is in
				in[i] = Special(which + i * 7);
			}
			else
			{
				in[i] = AnyFloat(random, (which + i) % 3);
			}
		}

		if (operation == kIdentity)
		{
			return;
		}

		// An identity-like case among the matrices (a matrix of the identity is the one a game uses most), and the zero vector in the vector operations
		if ((operation == kTranspose || operation == kMultiply) && which == SpecialCount() * 2)
		{
			for (int i = 0; i < 16; i++)
			{
				in[i] = (i % 5 == 0) ? 1.0f : 0.0f;
			}
		}

		if ((operation == kNormalize || operation == kCross || operation == kDot) && which == SpecialCount() * 2)
		{
			for (int i = 0; i < count; i++)
			{
				in[i] = 0.0f;
			}
		}

		if ((operation == kPlaneNormalize) && which == SpecialCount() * 2)
		{
			in[0] = in[1] = in[2] = 0.0f;
			in[3] = 5.0f;
		}

		if (operation == kTransformCoord && which == SpecialCount() * 2)
		{
			// a point carried to w = 0: the matrix's fourth column is zero
			for (int i = 0; i < 16; i++)
			{
				in[3 + i] = ((i % 4) == 3) ? 0.0f : in[3 + i];
			}
		}
	}

	// WHAT THIS CPU ESTIMATES. The estimates D3DX starts from (and render_math.cpp, for the same numbers) are a little different from one maker of CPUs to another,
	// so the golden file says what the CPU that wrote it estimated, for a few numbers, and the test says whether this CPU estimates the same. The same:
	// every answer must be D3DX's to the bit. Different: the three functions that use an estimate may be a few floats away (render_math_test.cpp). kFingerprintSize
	// numbers are given: the estimate of 1/x and of 1/sqrt(x) for each of kFingerprintInputs, as bits.
	int const kFingerprintInputs = 12;
	int const kFingerprintSize = kFingerprintInputs * 2;

	// False when this build has no such instruction (then the numbers are all 0)
	inline bool EstimateFingerprint(uint32_t *bits)
	{
		static const float inputs[kFingerprintInputs] = { 1.0f, 2.0f, 3.0f, 5.0f, 7.0f, 0.1f, 10.0f, 100.0f, 1234.5f, 0.001f, 77777.0f, 0.7f };

		for (int i = 0; i < kFingerprintSize; i++)
		{
			bits[i] = 0;
		}

#ifdef RENDER_MATH_CASES_HAVE_ESTIMATES
		for (int i = 0; i < kFingerprintInputs; i++)
		{
			float const reciprocal = _mm_cvtss_f32(_mm_rcp_ss(_mm_set_ss(inputs[i])));
			float const reciprocalRoot = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(inputs[i])));

			memcpy(&bits[i * 2], &reciprocal, sizeof(float));
			memcpy(&bits[i * 2 + 1], &reciprocalRoot, sizeof(float));
		}

		return true;
#else
		return false;
#endif
	}

	// The distance between two floats, counted in floats between them (1 is the next float up), and whether they are the same bits.
	// Numbers that are both NaN are 0 apart. A NaN and a number are kNanApart. -0 and +0 are 0 apart (they are the same number) but not the same bits.
	int64_t const kNanApart = 4000000000LL;

	inline bool IsNan(float value)
	{
		return value != value;
	}

	inline uint32_t Bits(float value)
	{
		uint32_t bits;

		memcpy(&bits, &value, sizeof(bits));
		return bits;
	}

	inline int64_t Ordered(uint32_t bits)
	{
		return (bits & 0x80000000u) ? -(int64_t)(bits & 0x7FFFFFFFu) : (int64_t)bits;
	}

	inline int64_t UlpApart(float a, float b)
	{
		if (IsNan(a) || IsNan(b))
		{
			return (IsNan(a) && IsNan(b)) ? 0 : kNanApart;
		}

		int64_t const distance = Ordered(Bits(a)) - Ordered(Bits(b));

		return distance < 0 ? -distance : distance;
	}
}

#endif
