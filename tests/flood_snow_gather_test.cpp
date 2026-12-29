// The test for the snow cut's gather by box (avpx/game/weather-water/flood_snow_view.h SnowPiece_Box and SnowPiece_MayMeetSquare, read by BuildSnowGround): in
// the exact way a cell takes only the cut's pieces whose box may meet its square. What must hold: no piece the test leaves out would come out of ClipToSquare
// with three corners or more (200,000 pieces of 3 to 16 corners from a fixed random sequence round a square, many of them on its sides, and the misses must be
// many, or the row tests nothing); a piece that only touches the square is taken; the box reads only the corners the clip is given (the first 15); and from
// the game's text, the builder makes the boxes once, before its cells, and takes a piece only when its box may meet the very square ClipToSquare is given.
// Written 2026-12-28 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>

#include "flood_snow_view.h"

using namespace FloodSnow;

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// a file of the repository as text, its line ends without the \r (the rows that read the game's own text)
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		for (char const letter : all.str())
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	return plain;
}

static bool Before(std::string const &text, std::string const &first, std::string const &second)
{
	size_t const a = text.find(first), b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

// a fixed sequence (a 64-bit LCG): the same pieces every run
static unsigned long long seed = 0x9E3779B97F4A7C15ull;

static float Next(float low, float high)
{
	seed = seed * 6364136223846793005ull + 1442695040888963407ull;
	return low + (high - low) * (float)((seed >> 11) * (1.0 / 9007199254740992.0));
}

// what the builder hands ClipToSquare: the first 15 corners of the piece, clipped to the square; the corners it keeps
static int ClipLikeTheBuilder(SnowPoly const &piece, float x0, float z0, float size)
{
	float px[16], pz[16];
	int const n = piece.n < 15 ? piece.n : 15;

	for (int c = 0; c < n; c++)
	{
		px[c] = piece.x[c];
		pz[c] = piece.z[c];
	}

	return ClipToSquare(px, pz, n, x0, z0, size);
}

int main()
{
	printf("flood_snow_gather_test: a cell takes only the cut's pieces whose box may meet its square\n");

	float const x0 = 0.0f, z0 = 0.0f, size = 1000.0f;

	// 200,000 PIECES round the square: a corner's place is a whole quarter of a metre at times, so many lie ON its sides or a hair past them
	{
		long long wrong = 0, missed = 0, taken = 0;

		for (int k = 0; k < 200000; k++)
		{
			SnowPoly piece = {};
			float const cx = Next(-2500.0f, 3500.0f), cz = Next(-2500.0f, 3500.0f), r = Next(10.0f, 1800.0f);
			bool const onGrid = Next(0.0f, 1.0f) < 0.4f;

			piece.n = 3 + (int)Next(0.0f, 13.99f);

			for (int c = 0; c < piece.n; c++)
			{
				float x = cx + Next(-r, r), z = cz + Next(-r, r);

				if (onGrid)
				{
					x = 250.0f * (float)(int)(x / 250.0f);
					z = 250.0f * (float)(int)(z / 250.0f);
				}

				piece.x[c] = x;
				piece.z[c] = z;
			}

			float box[4];

			SnowPiece_Box(piece, box);

			bool const may = SnowPiece_MayMeetSquare(box, x0, z0, size, 0.0f);
			int const kept = ClipLikeTheBuilder(piece, x0, z0, size);

			missed += may ? 0 : 1;
			taken += may ? 1 : 0;
			wrong += (!may && kept >= 3) ? 1 : 0;
		}

		Check(wrong == 0, "of 200,000 pieces, none the test leaves out comes out of the clip with three corners (" + std::to_string(wrong) + ")");
		Check(missed > 20000 && taken > 20000, "and the row is a test: " + std::to_string(missed) + " left out, " + std::to_string(taken) + " taken");
	}

	// A PIECE THAT ONLY TOUCHES THE SQUARE is taken: the clip keeps a corner on a side, so it could come out with corners
	{
		SnowPoly touching = {};

		touching.n = 3;
		touching.x[0] = size;          touching.z[0] = 100.0f;
		touching.x[1] = size + 400.0f; touching.z[1] = 500.0f;
		touching.x[2] = size;          touching.z[2] = 900.0f;

		float box[4], hair[4];

		SnowPiece_Box(touching, box);
		memcpy(hair, box, sizeof(box));
		hair[0] += 0.01f;
		hair[1] += 0.01f;
		Check(SnowPiece_MayMeetSquare(box, x0, z0, size, 0.0f), "a piece whose box only touches the square's side is taken");
		Check(!SnowPiece_MayMeetSquare(hair, x0, z0, size, 0.0f) && SnowPiece_MayMeetSquare(hair, x0, z0, size, 1.0f),
			"a hundredth of a millimetre past the side is left out with no reach, and taken with the builder's 1 mm");
	}

	// THE BOX READS THE CORNERS THE CLIP IS GIVEN: a 16th corner far away changes nothing
	{
		SnowPoly sixteen = {};

		sixteen.n = 16;

		for (int c = 0; c < 15; c++)
		{
			sixteen.x[c] = 100.0f + (float)c;
			sixteen.z[c] = 100.0f + (float)(c % 3);
		}

		sixteen.x[15] = 90000.0f;
		sixteen.z[15] = 90000.0f;

		float box[4];

		SnowPiece_Box(sixteen, box);
		Check(box[1] == 114.0f && box[3] == 102.0f, "a 16th corner is past what the clip is given, and past the box too");

		SnowPoly none = {};
		float empty[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

		SnowPiece_Box(none, empty);
		Check(empty[0] == 0.0f && empty[1] == 0.0f && empty[2] == 0.0f && empty[3] == 0.0f, "a piece of no corner has an empty box at 0");
	}

	// FROM THE GAME'S OWN TEXT
	{
		std::string const view = ReadSourceFile("avpx/game/weather-water/flood_snow_view.h");
		size_t const builder = view.find("inline void BuildSnowGround(");
		std::string const body = builder == std::string::npos ? std::string() : view.substr(builder);

		Check(!body.empty(), "the builder is read");
		Check(Before(body, "SnowPiece_Box(cut->pieces[pi], &cutBox[pi * 4u]);", "for (int cz = 0; cz < m.cellsZ; cz++)"), "the boxes are made once, before the cells");
		Check(Before(body, "if (SnowPiece_MayMeetSquare(&cutBox[(size_t)pi * 4u], x0 - grow, z0 - grow, size + 2.0f * grow, 1.0f))", "sources.push_back(cut->pieces[(size_t)pi]);"),
			"a cell takes a cut piece only when its box may meet the cell's square, padded by 1 mm");
		Check(body.find("n = ClipToSquare(px, pz, n, x0 - grow, z0 - grow, size + 2.0f * grow);") != std::string::npos,
			"and that square is the one the pieces are clipped to");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
