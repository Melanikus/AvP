// The test for avpx/game/weather-water/water_corner_table.h: THE CORNER TABLE, the four cells round a place found once from the table of neighbours.
// What must hold: a quarter's number taken apart gives the quarter again, for every quarter there can be, exactly in a 32-bit number; on open ground the
// corners are the place's own sheet's; at a doorway's jamb (a room wider than its door, the yard on one sheet and the room on the other) the table names the
// cell across the way in, the diagonal by both orders and the cell found the long way round the wall's end, and a reader that blends by the table alone
// reads ONE height on every line round the jamb; a table of neighbours that names what is no partner (Tao 3: a level makes it) gives no corner; and a
// pair that names one way only is counted.
// Written 2026-12-24 for the AvP port. tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any
// check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "water_corner_table.h"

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

static std::string Num(double v, int decimals)
{
	char text[64];

	snprintf(text, sizeof(text), "%.*f", decimals, v);
	return text;
}

// A small map's table of neighbours, made by hand: every place unpaired, then pairs joined both ways
struct Field
{
	int cellsX = 0, cellsZ = 0, sheets = 0;
	std::vector<float> neighbours;   // four a place: toward +x, -x, +z, -z
	std::vector<double> level;       // a water level a place, mm (for the reader below)

	Field(int x, int z, int s) : cellsX(x), cellsZ(z), sheets(s), neighbours((size_t)x * z * s * 4u, -1.0f), level((size_t)x * z * s, 0.0) {}

	long long Place(int x, int z, int sheet) const { return (long long)sheet * cellsX * cellsZ + (long long)z * cellsX + x; }

	// (b lies toward +x of a, or toward +z of a, on whichever sheets)
	void JoinX(long long a, long long b) { neighbours[(size_t)a * 4u + 0u] = (float)b; neighbours[(size_t)b * 4u + 1u] = (float)a; }
	void JoinZ(long long a, long long b) { neighbours[(size_t)a * 4u + 2u] = (float)b; neighbours[(size_t)b * 4u + 3u] = (float)a; }
};

// THE READER BY THE TABLE ALONE (the rule worked through on numbers at a jamb before any of this was written): at the point (x, z), in cells, standing on
// the sheet given: the place's own cell by its plain share; the cell toward x and the cell toward z by theirs, one found the long way by its share times twice
// the share toward the other side; the diagonal by its share, half to each when it is two cells; what is none is left out, and the rest made to add up.
// It knows the cells only through the codes: where each lies in plan it knows itself, and the code says the sheet. longWay false: as if no code said so
static double ReadByTheTable(Field const &f, std::vector<float> const &codes, double x, double z, int sheet, bool longWay)
{
	int const cx = (int)floor(x), cz = (int)floor(z);
	double const fx = x - cx - 0.5, fz = z - cz - 0.5, s = fabs(fx), t = fabs(fz);
	int const dx = fx < 0.0 ? -1 : 1, dz = fz < 0.0 ? -1 : 1, quarter = (dx > 0 ? 1 : 0) + (dz > 0 ? 2 : 0);
	long long const place = f.Place(cx, cz, sheet);
	AvPxCornerQuarter q;
	double sum = 0.0, total = 0.0;
	auto const add = [&](int ax, int az, int onSheet, double share)
	{
		if (onSheet >= 0)
		{
			sum += share * f.level[(size_t)f.Place(ax, az, onSheet)];
			total += share;
		}
	};

	AvPxCorner_OfCode(codes[(size_t)place * 4u + (size_t)quarter], &q);
	add(cx, cz, sheet, (1.0 - s) * (1.0 - t));

	if (!q.xTheLongWay || longWay)
	{
		add(cx + dx, cz, q.towardX, s * (1.0 - t) * (q.xTheLongWay ? 2.0 * t : 1.0));
	}

	if (!q.zTheLongWay || longWay)
	{
		add(cx, cz + dz, q.towardZ, (1.0 - s) * t * (q.zTheLongWay ? 2.0 * s : 1.0));
	}

	if (q.diagonalByX >= 0 && q.diagonalByZ >= 0 && q.diagonalByX != q.diagonalByZ)
	{
		add(cx + dx, cz + dz, q.diagonalByX, 0.5 * s * t);
		add(cx + dx, cz + dz, q.diagonalByZ, 0.5 * s * t);
	}
	else
	{
		add(cx + dx, cz + dz, q.diagonalByX >= 0 ? q.diagonalByX : q.diagonalByZ, s * t);
	}

	return total > 0.0 ? sum / total : 0.0;
}

int main()
{
	printf("a quarter as one whole number\n");
	{
		// every quarter there can be: each corner none or one of eight sheets, each side found as a partner or the long way
		long long quarters = 0, wrong = 0;
		float largest = 0.0f;

		for (int x = -1; x < 8; x++)
		{
			for (int z = -1; z < 8; z++)
			{
				for (int byX = -1; byX < 8; byX++)
				{
					for (int byZ = -1; byZ < 8; byZ++)
					{
						for (int longs = 0; longs < 4; longs++)
						{
							AvPxCornerQuarter q, back;

							q.towardX = x;
							q.towardZ = z;
							q.xTheLongWay = x >= 0 && (longs & 1) != 0;
							q.zTheLongWay = z >= 0 && (longs & 2) != 0;
							q.diagonalByX = byX;
							q.diagonalByZ = byZ;

							float const code = AvPxCorner_Code(q);
							bool const read = AvPxCorner_OfCode(code, &back);

							quarters++;
							wrong += (read && code == floorf(code) && back.towardX == q.towardX && back.towardZ == q.towardZ && back.xTheLongWay == q.xTheLongWay && back.zTheLongWay == q.zTheLongWay
								&& back.diagonalByX == q.diagonalByX && back.diagonalByZ == q.diagonalByZ) ? 0 : 1;
							largest = code > largest ? code : largest;
						}
					}
				}
			}
		}

		Check(quarters == 9LL * 9 * 9 * 9 * 4 && wrong == 0, std::to_string(quarters) + " quarters (each corner none or a sheet of eight, each side a partner or the long way): the number taken apart is not the quarter in " + std::to_string(wrong));
		Check(largest == 140056.0f && largest < 262144.0f, "the largest number a quarter makes is 140,056: under 2 to the 18th, whole in a 32-bit number");

		AvPxCornerQuarter q, none;

		q.towardX = 9;
		q.towardZ = -7;
		q.xTheLongWay = q.zTheLongWay = true;
		Check(AvPxCorner_Code(q) == 0.0f, "a sheet that is none (past the eighth, under nothing) is written none, and the long way of a corner that is none is not written");
		Check(!AvPxCorner_OfCode(-1.0f, &q) && !AvPxCorner_OfCode(1.5f, &q) && !AvPxCorner_OfCode(262144.0f, &q) && !AvPxCorner_OfCode(std::numeric_limits<float>::quiet_NaN(), &q)
			&& !AvPxCorner_OfCode(std::numeric_limits<float>::infinity(), &q) && !AvPxCorner_OfCode(9.0f + 1.0f, &q) && !AvPxCorner_OfCode(16.0f, &q) && q.towardX == none.towardX && q.diagonalByZ == none.diagonalByZ
			&& !AvPxCorner_OfCode(1.0f, nullptr), "a number that is no quarter's (under 0, not whole, too large, none, endless, a ninth sheet, the long way of nothing) is read as no corners");
	}

	printf("open ground: a place's corners are its own sheet's\n");
	{
		Field f(4, 4, 1);

		for (int z = 0; z < 4; z++)
		{
			for (int x = 0; x < 4; x++)
			{
				if (x < 3) { f.JoinX(f.Place(x, z, 0), f.Place(x + 1, z, 0)); }
				if (z < 3) { f.JoinZ(f.Place(x, z, 0), f.Place(x, z + 1, 0)); }
			}
		}

		std::vector<float> codes;
		AvPxCornerCounts counts;
		bool const made = AvPxCorner_Make(4, 4, 1, f.neighbours, &codes, &counts);
		AvPxCornerQuarter q;
		int inside = 0, insideRight = 0;

		for (int quarter = 0; made && quarter < 4; quarter++)
		{
			AvPxCorner_OfCode(codes[(size_t)f.Place(1, 2, 0) * 4u + (size_t)quarter], &q);
			inside++;
			insideRight += (q.towardX == 0 && q.towardZ == 0 && q.diagonalByX == 0 && q.diagonalByZ == 0 && !q.xTheLongWay && !q.zTheLongWay) ? 1 : 0;
		}

		Check(made && codes.size() == 64u && inside == 4 && insideRight == 4, "a cell inside: every quarter's three corners on its own sheet, the diagonal one cell by both orders, nothing the long way");
		AvPxCorner_OfCode(codes[(size_t)f.Place(0, 0, 0) * 4u + 0u], &q);
		Check(made && q.towardX == -1 && q.towardZ == -1 && q.diagonalByX == -1 && q.diagonalByZ == -1, "the map's corner cell, its quarter toward the corner: no cell on either side nor across");
		AvPxCorner_OfCode(codes[(size_t)f.Place(0, 0, 0) * 4u + 1u], &q);
		Check(made && q.towardX == 0 && q.towardZ == -1 && q.diagonalByX == -1 && q.diagonalByZ == -1 && !q.zTheLongWay, "and its quarter along the edge: the cell beside it, and nothing past the map's edge (no way round an edge)");
		Check(made && counts.places == 16 && counts.acrossSheets == 0 && counts.theLongWay == 0 && counts.twoDiagonals == 0 && counts.notBeside == 0 && counts.oneWay == 0, "counted: 16 places, nothing across sheets, nothing the long way, no bad partner, every pair named both ways");
	}

	printf("a doorway's jamb: the yard on one sheet, a room wider than its door on the other\n");
	{
		// Two columns, three rows. Column 0 is the yard (the first sheet): Y2, Y in front of the wall, B in front of the door. Column 1 is the room (the second
		// sheet): R2 and R behind the wall, A behind the door. Joined: the yard's three along z, the room's three along z, and B to A through the door. Nothing
		// through the wall. The water: the yard's cells at 70.5, 70.5 and 62.7 mm (a level run's own numbers at such a jamb), the room's at 60
		Field f(2, 3, 2);
		long long const Y2 = f.Place(0, 0, 0), Y = f.Place(0, 1, 0), B = f.Place(0, 2, 0), R2 = f.Place(1, 0, 1), R = f.Place(1, 1, 1), A = f.Place(1, 2, 1);

		f.JoinZ(Y2, Y);
		f.JoinZ(Y, B);
		f.JoinZ(R2, R);
		f.JoinZ(R, A);
		f.JoinX(B, A);
		f.level[(size_t)Y2] = f.level[(size_t)Y] = 70.5;
		f.level[(size_t)B] = 62.7;
		f.level[(size_t)R2] = f.level[(size_t)R] = f.level[(size_t)A] = 60.0;

		std::vector<float> codes;
		AvPxCornerCounts counts;
		bool const made = AvPxCorner_Make(2, 3, 2, f.neighbours, &codes, &counts);
		AvPxCornerQuarter q;

		// (quarters: 0 toward -x and -z, 1 toward +x and -z, 2 toward -x and +z, 3 toward +x and +z)
		AvPxCorner_OfCode(made ? codes[(size_t)B * 4u + 1u] : -1.0f, &q);
		Check(made && q.towardX == 1 && !q.xTheLongWay && q.towardZ == 0 && q.diagonalByX == 1 && q.diagonalByZ == -1,
			"the yard's cell at the door, toward the door and the wall: the room's cell across the door (the other sheet), the yard's cell in front of the wall, and across the corner the room's cell behind the wall, found by the door's order alone");
		AvPxCorner_OfCode(made ? codes[(size_t)A * 4u + 0u] : -1.0f, &q);
		Check(made && q.towardX == 0 && q.towardZ == 1 && q.diagonalByX == 0 && q.diagonalByZ == -1,
			"the room's cell at the door, the same corner from inside: the yard's cell across the door, the room's behind the wall, and across the corner the yard's cell in front of the wall");
		AvPxCorner_OfCode(made ? codes[(size_t)Y * 4u + 3u] : -1.0f, &q);
		Check(made && q.towardX == 1 && q.xTheLongWay && q.towardZ == 0 && !q.zTheLongWay && q.diagonalByX == -1 && q.diagonalByZ == 1,
			"the yard's cell in front of the wall, toward the wall and the door: no partner through the wall, so the room's cell behind it is found THE LONG WAY (along the yard, through the door, back along the room)");
		AvPxCorner_OfCode(made ? codes[(size_t)R * 4u + 2u] : -1.0f, &q);
		Check(made && q.towardX == 0 && q.xTheLongWay && q.towardZ == 1 && q.diagonalByX == -1 && q.diagonalByZ == 0, "and the room's cell behind the wall finds the yard's in front of it the same way");
		AvPxCorner_OfCode(made ? codes[(size_t)Y * 4u + 1u] : -1.0f, &q);
		Check(made && q.towardX == -1 && !q.xTheLongWay && q.towardZ == 0 && q.diagonalByX == -1 && q.diagonalByZ == -1,
			"away from the door the wall hides everything: the same cell's quarter toward the wall's far end has no cell toward the wall and none across");
		Check(made && counts.places == 6 && counts.theLongWay == 2 && counts.notBeside == 0 && counts.oneWay == 0 && counts.acrossSheets == 6 && counts.twoDiagonals == 0, "counted: 6 places, 2 quarters with a corner the long way, 6 with a corner on the other sheet, every pair named both ways");

		// ONE HEIGHT ON EVERY LINE ROUND THE JAMB: each line read from its two sides, a millionth of a millimetre of cell apart, at 51 points along it
		struct Line
		{
			char const *name;
			double mostWith, mostWithout;
		};

		Line lines[5] = { { "the door's line", 0.0, 0.0 }, { "the yard's cell line beside the jamb", 0.0, 0.0 }, { "the room's cell line beside the jamb", 0.0, 0.0 },
			{ "the yard's cell's middle line along the wall", 0.0, 0.0 }, { "the room's cell's middle line along the wall", 0.0, 0.0 } };
		double const e = 1e-9;

		for (int k = 0; made && k <= 50; k++)
		{
			double const u = (double)k / 100.0, yardX = 0.5 + u < 1.0 - e ? 0.5 + u : 1.0 - e;

			for (int longWay = 0; longWay < 2; longWay++)
			{
				bool const lw = longWay == 1;
				double const apart[5] = {
					fabs(ReadByTheTable(f, codes, 1.0 - e, 2.5 - u, 0, lw) - ReadByTheTable(f, codes, 1.0 + e, 2.5 - u, 1, lw)),
					fabs(ReadByTheTable(f, codes, yardX, 2.0 - e, 0, lw) - ReadByTheTable(f, codes, yardX, 2.0 + e, 0, lw)),
					fabs(ReadByTheTable(f, codes, 1.5 - u, 2.0 - e, 1, lw) - ReadByTheTable(f, codes, 1.5 - u, 2.0 + e, 1, lw)),
					fabs(ReadByTheTable(f, codes, yardX, 1.5 - e, 0, lw) - ReadByTheTable(f, codes, yardX, 1.5 + e, 0, lw)),
					fabs(ReadByTheTable(f, codes, 1.5 - u, 1.5 - e, 1, lw) - ReadByTheTable(f, codes, 1.5 - u, 1.5 + e, 1, lw)) };

				for (int l = 0; l < 5; l++)
				{
					double &most = lw ? lines[l].mostWith : lines[l].mostWithout;

					most = apart[l] > most ? apart[l] : most;
				}
			}
		}

		for (Line const &line : lines)
		{
			Check(made && line.mostWith < 1e-6, std::string(line.name) + ": its two sides stand " + Num(line.mostWith, 6) + " mm apart at most (without the long way: " + Num(line.mostWithout, 3) + ")");
		}

		Check(made && lines[1].mostWithout > 0.5 && lines[2].mostWithout > 0.5 && lines[0].mostWithout < 1e-6, "and the row can tell: without the long way the two cell lines beside the jamb stand apart (the yard's " + Num(lines[1].mostWithout, 3)
			+ " mm, the room's " + Num(lines[2].mostWithout, 3) + "), the door's own line not");
	}

	printf("where sheets part round a corner, the diagonal is two cells\n");
	{
		// A place on the first sheet whose x partner's z partner is on the first sheet and whose z partner's x partner is on the second
		Field f(2, 2, 2);
		long long const P = f.Place(0, 0, 0), X = f.Place(1, 0, 0), Z = f.Place(0, 1, 0), D0 = f.Place(1, 1, 0), D1 = f.Place(1, 1, 1);

		f.JoinX(P, X);
		f.JoinZ(P, Z);
		f.JoinZ(X, D0);
		f.neighbours[(size_t)Z * 4u + 0u] = (float)D1;   // (the z partner passes its water toward +x to the second sheet's cell there)
		f.neighbours[(size_t)D1 * 4u + 1u] = (float)Z;

		std::vector<float> codes;
		AvPxCornerCounts counts;
		AvPxCornerQuarter q;
		bool const made = AvPxCorner_Make(2, 2, 2, f.neighbours, &codes, &counts);

		AvPxCorner_OfCode(made ? codes[(size_t)P * 4u + 3u] : -1.0f, &q);
		Check(made && q.towardX == 0 && q.towardZ == 0 && q.diagonalByX == 0 && q.diagonalByZ == 1 && counts.twoDiagonals == 1, "by the x partner the first sheet's cell, by the z partner the second's: both written, and counted once");
	}

	printf("a table of neighbours that is not to be trusted (Tao 3)\n");
	{
		Field f(3, 3, 2);
		long long const middle = f.Place(1, 1, 0);
		float const none = std::numeric_limits<float>::quiet_NaN();

		// the middle cell's four sides name: a cell two away, itself, a number that is none, a place past the last
		f.neighbours[(size_t)middle * 4u + 0u] = (float)f.Place(0, 1, 0);   // toward +x it names the cell toward -x
		f.neighbours[(size_t)middle * 4u + 1u] = (float)middle;
		f.neighbours[(size_t)middle * 4u + 2u] = none;
		f.neighbours[(size_t)middle * 4u + 3u] = 18.0f;                    // (two sheets of nine cells: the places are 0 to 17)

		std::vector<float> codes;
		AvPxCornerCounts counts;
		bool const made = AvPxCorner_Make(3, 3, 2, f.neighbours, &codes, &counts);
		bool allNone = made;

		for (size_t c = 0; made && c < codes.size(); c++)
		{
			allNone = allNone && codes[c] == 0.0f;
		}

		Check(made && allNone && counts.notBeside == 4 && counts.places == 0 && counts.oneWay == 0, "a partner that lies somewhere else, the place itself, a number that is none and a place past the last are no partners (counted: 4): no corner anywhere");
		f.neighbours[(size_t)middle * 4u + 0u] = (float)f.Place(2, 1, 0) + 0.5f;
		f.neighbours[(size_t)middle * 4u + 3u] = std::numeric_limits<float>::infinity();
		Check(AvPxCorner_Partner(3, 3, 2, f.neighbours, middle, 0) == -1 && AvPxCorner_Partner(3, 3, 2, f.neighbours, middle, 3) == -1 && AvPxCorner_Partner(3, 3, 2, f.neighbours, middle, 4) == -1
			&& AvPxCorner_Partner(3, 3, 2, f.neighbours, -1, 0) == -1 && AvPxCorner_Partner(3, 3, 2, f.neighbours, 18, 0) == -1, "a place and a half, an endless number, a fifth side, a place that is none: no partner");
		f.neighbours[(size_t)middle * 4u + 0u] = (float)f.Place(2, 1, 1);
		Check(AvPxCorner_Partner(3, 3, 2, f.neighbours, middle, 0) == f.Place(2, 1, 1), "and the cell beside on the OTHER sheet is one");

		// A PAIR THAT NAMES ONE WAY ONLY: the middle cell names the cell beside it on the other sheet, which names nothing back. It is followed, and counted
		f.neighbours[(size_t)middle * 4u + 1u] = f.neighbours[(size_t)middle * 4u + 2u] = f.neighbours[(size_t)middle * 4u + 3u] = -1.0f;

		std::vector<float> oneWayCodes;
		AvPxCornerCounts oneWay;
		AvPxCornerQuarter q;
		bool const madeOneWay = AvPxCorner_Make(3, 3, 2, f.neighbours, &oneWayCodes, &oneWay);

		AvPxCorner_OfCode(madeOneWay ? oneWayCodes[(size_t)middle * 4u + 1u] : -1.0f, &q);
		Check(madeOneWay && oneWay.oneWay == 1 && oneWay.notBeside == 0 && q.towardX == 1, "a partner that does not name the place back is still its corner, and is counted: 1");
		f.neighbours[(size_t)f.Place(2, 1, 1) * 4u + 1u] = (float)middle;
		Check(AvPxCorner_Make(3, 3, 2, f.neighbours, &oneWayCodes, &oneWay) && oneWay.oneWay == 0, "named back, the count is none");

		std::vector<float> kept(3u, 7.0f);

		Check(!AvPxCorner_Make(0, 3, 2, f.neighbours, &kept) && kept.empty() && !AvPxCorner_Make(3, 3, 9, f.neighbours, &kept) && !AvPxCorner_Make(513, 3, 2, f.neighbours, &kept)
			&& !AvPxCorner_Make(3, 3, 1, f.neighbours, &kept) && kept.empty() && !AvPxCorner_Make(3, 3, 2, f.neighbours, nullptr),
			"a map of no cells, of nine sheets or wider than the most, a table of neighbours of another size, nowhere to write: no table");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
