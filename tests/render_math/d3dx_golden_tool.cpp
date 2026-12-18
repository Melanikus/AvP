// d3dx_golden_tool.cpp: runs the render_math tests' inputs through D3DX and through our own maths (avpx/renderer/shared/render_math.cpp), side by side. Written 2026-12-15 for the
// AvP port. Windows only (D3DX is). Build it with tests/render_math/build-d3dx-tool.sh.
//
//   d3dx_golden_tool.exe                       says, for each operation, how far apart D3DX's answers and ours are (in floats between them)
//   d3dx_golden_tool.exe --write [--note "text"]
//                                              also writes D3DX's answers to tests/render_math/golden-d3dx9_43.txt (run it from the top of the
//                                              repository), the golden file that tests/render_math_test.cpp compares ours with on every machine,
//                                              Linux too. The note goes at the top of the file (what machine and what d3dx9_43.dll). The file's name
//                                              is fixed, never taken from the command line (modified 2026-12-17 for the AvP port).
//
// Exit code 0 when it ran; it judges nothing: the numbers it prints are the finding, and tests/render_math_test.cpp holds the limits.

#include "d3dx_ops.h"
#include "render_math_cases.h"
#include "render_math_own_ops.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace RenderMathCases;

static void PrintRow(const char *label, const float *values, int count)
{
	printf("    %s", label);

	for (int i = 0; i < count; i++)
	{
		printf(" %.9g(%08x)", values[i], (unsigned)Bits(values[i]));
	}

	printf("\n");
}

int main(int argc, char **argv)
{
	// the one golden file there is, where tests/render_math_test.cpp reads it (both run from the top of the repository)
	static const char kGoldenPath[] = "tests/render_math/golden-d3dx9_43.txt";
	bool writeGolden = false;
	const char *note = "";

	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--write") == 0)
		{
			writeGolden = true;
		}
		else if (strcmp(argv[i], "--note") == 0 && i + 1 < argc)
		{
			note = argv[++i];
		}
		else
		{
			fprintf(stderr, "usage: d3dx_golden_tool [--write [--note \"text\"]]\n");
			return 2;
		}
	}

	FILE *golden = NULL;

	if (writeGolden)
	{
		golden = fopen(kGoldenPath, "wb");

		if (golden == NULL)
		{
			fprintf(stderr, "d3dx_golden_tool: can't write %s (run it from the top of the repository)\n", kGoldenPath);
			return 2;
		}

		fprintf(golden, "# golden-d3dx9_43.txt: what D3DX answered for the render_math tests' inputs, one row of 32-bit hex words (the floats' bits) for each case.\n");
		fprintf(golden, "# Written by tests/render_math/d3dx_golden_tool.cpp; the inputs are made again by tests/render_math/render_math_cases.h wherever the test runs.\n");
		fprintf(golden, "# %s\n", note);

		// what this CPU estimates, for render_math_test.cpp to say whether the CPU that runs the test estimates the same
		uint32_t fingerprint[kFingerprintSize];

		EstimateFingerprint(fingerprint);
		fprintf(golden, "estimates");

		for (int i = 0; i < kFingerprintSize; i++)
		{
			fprintf(golden, " %08x", (unsigned)fingerprint[i]);
		}

		fprintf(golden, "\n");
	}

	for (int operation = 0; operation < kOperationCount; operation++)
	{
		OperationInfo const &info = Info(operation);
		long sameBits = 0, sameNumber = 0, withinOne = 0, apart = 0;
		long specialCases = 0, specialApart = 0;   // the first cases: zeros, and the largest and smallest floats
		int64_t worst = 0;
		int worstCase = -1;
		float worstIn[kMostFloatsIn] = { 0 };
		float worstD3dx[kMostFloatsOut] = { 0 };
		float worstOwn[kMostFloatsOut] = { 0 };

		if (golden != NULL)
		{
			fprintf(golden, "operation %s %d %d\n", info.name, info.floatsOut, info.cases);
		}

		for (int which = 0; which < info.cases; which++)
		{
			float in[kMostFloatsIn] = { 0 };
			float expected[kMostFloatsOut] = { 0 };
			float ours[kMostFloatsOut] = { 0 };

			MakeInputs(operation, which, in);
			RunD3dx(operation, in, expected);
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

			if (special)
			{
				specialCases++;
				specialApart += (caseWorst > 1) ? 1 : 0;
			}

			sameBits += bitsSame ? 1 : 0;
			sameNumber += (caseWorst == 0) ? 1 : 0;
			withinOne += (caseWorst <= 1) ? 1 : 0;
			apart += (caseWorst > 1) ? 1 : 0;

			if (caseWorst > worst && !special)
			{
				worst = caseWorst;
				worstCase = which;
				memcpy(worstIn, in, sizeof(worstIn));
				memcpy(worstD3dx, expected, sizeof(worstD3dx));
				memcpy(worstOwn, ours, sizeof(worstOwn));
			}

			if (golden != NULL)
			{
				for (int i = 0; i < info.floatsOut; i++)
				{
					fprintf(golden, i == 0 ? "%08x" : " %08x", (unsigned)Bits(expected[i]));
				}

				fprintf(golden, "\n");
			}
		}

		printf("%-24s cases %5d  same bits %5ld  same number %5ld  within 1 float %5ld  more than 1 apart %5ld  most apart %lld\n", info.name, info.cases, sameBits,
			sameNumber, withinOne, apart, (long long)worst);
		printf("%-24s   of which the %ld special cases: more than 1 apart %ld; the other %ld: more than 1 apart %ld, most apart %lld\n", "", specialCases, specialApart,
			(long)info.cases - specialCases, apart - specialApart, (long long)worst);

		if (worstCase >= 0)
		{
			printf("  worst case %d:\n", worstCase);
			PrintRow("in   ", worstIn, info.floatsIn);
			PrintRow("D3DX ", worstD3dx, info.floatsOut);
			PrintRow("ours ", worstOwn, info.floatsOut);
		}
	}

	if (golden != NULL)
	{
		fclose(golden);
	}

	return 0;
}
