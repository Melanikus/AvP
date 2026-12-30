// The test for avpx/game/weather-water/water_corner_places.h: THE PLACES A CORNER OF THE WATER'S SURFACE READS. What must hold: a corner's own place is its
// floor's place in its cell; the places beside it are found through the table of neighbours and never through a wall; across a way in a corner reads the
// place on the other sheet, because the table pairs the two; the fourth place is the one both ways round agree on; a floor that is no cell's ground takes the
// nearest place within a metre, and carries the running film unless it stands more than 450 mm over that place's ground; what two neighbouring cells blend at the line between them is the same
// from either side; and lists that are not what they say (Tao 3: a level makes them) give no places. Written 2026-12-24 for the AvP port.
// tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include <algorithm>
#include <fstream>
#include <sstream>
#include "water_corner_places.h"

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

// A small map with its lists, as the game hands them: cells of a metre from 0, 0; a place is sheet x cells + cell
struct Scene
{
	int cellsX = 0, cellsZ = 0, sheets = 0;
	std::vector<uint8_t> has;
	std::vector<float> ground;
	std::vector<int32_t> next;

	Scene(int x, int z, int s) : cellsX(x), cellsZ(z), sheets(s)
	{
		size_t const places = (size_t)x * (size_t)z * (size_t)s;

		has.assign(places, 0);
		ground.assign(places, 0.0f);
		next.assign(places * 4u, kAvPxCornerNoPlace);
	}

	int32_t Place(int sheet, int x, int z) const
	{
		return (int32_t)(sheet * cellsX * cellsZ + z * cellsX + x);
	}

	void Floor(int sheet, int x, int z, float y)
	{
		has[(size_t)Place(sheet, x, z)] = 1;
		ground[(size_t)Place(sheet, x, z)] = y;
	}

	// the two places are each other's partner: side 0 toward +x, 1 toward -x, 2 toward +z, 3 toward -z
	void Pair(int32_t a, int32_t b, int sideOfA)
	{
		next[(size_t)a * 4u + (size_t)sideOfA] = b;
		next[(size_t)b * 4u + (size_t)(sideOfA ^ 1)] = a;
	}

	// every floor of one sheet paired with the floor beside it on that sheet
	void PairSheet(int sheet)
	{
		for (int z = 0; z < cellsZ; z++)
		{
			for (int x = 0; x < cellsX; x++)
			{
				if (!has[(size_t)Place(sheet, x, z)])
				{
					continue;
				}

				if (x + 1 < cellsX && has[(size_t)Place(sheet, x + 1, z)])
				{
					Pair(Place(sheet, x, z), Place(sheet, x + 1, z), 0);
				}

				if (z + 1 < cellsZ && has[(size_t)Place(sheet, x, z + 1)])
				{
					Pair(Place(sheet, x, z), Place(sheet, x, z + 1), 2);
				}
			}
		}
	}

	AvPxCornerField Field() const
	{
		AvPxCornerField f;

		f.cellsX = cellsX;
		f.cellsZ = cellsZ;
		f.sheets = sheets;
		f.originX = 0.0;
		f.originZ = 0.0;
		f.cellSize = 1000.0;
		f.has = has.data();
		f.ground = ground.data();
		f.next = next.data();
		f.places = has.size();
		f.nexts = next.size();
		return f;
	}
};

static bool Close(float a, float b)
{
	return fabsf(a - b) < 0.0005f;
}

// What the four places blend to, each place holding the number its name is (so two readings are the same blend only if they read the same places by the same shares)
static double BlendOfNames(AvPxCornerPlaces const &p)
{
	float w[4];

	AvPxCorner_Weights(p, w);
	return (double)w[0] * p.place[0] + (double)w[1] * p.place[1] + (double)w[2] * p.place[2] + (double)w[3] * p.place[3];
}

// The game's own source, as text (its line ends made one kind): for the rows that say the game really asks what this header gives. /FC in this test's
// settings makes __FILE__ the whole path of this file, so the repository's top is found from it
static std::string ReadSourceFile(const char *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();

	std::string text = all.str();

	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

int main()
{
	printf("An open floor, every cell paired with the cell beside it:\n");
	{
		Scene s(3, 3, 1);

		for (int z = 0; z < 3; z++)
		{
			for (int x = 0; x < 3; x++)
			{
				s.Floor(0, x, z, 100.0f);
			}
		}

		s.PairSheet(0);

		AvPxCornerPlaces p = {};
		bool found = AvPxCorner_Places(s.Field(), 1500.0, 1500.0, 100.0, 0.0, 0.0, &p);

		Check(found && p.place[0] == 4 && p.place[1] == 4 + 1 && p.place[2] == 4 + 3 && p.place[3] == 4 + 4 && Close(p.shareX, 0.0f) && Close(p.shareZ, 0.0f) && p.film,
			"at a cell's middle: its own place, and nothing of the others");

		found = AvPxCorner_Places(s.Field(), 1750.0, 1250.0, 100.0, 0.0, 0.0, &p);
		Check(found && p.place[0] == 4 && p.place[1] == 5 && p.place[2] == 1 && p.place[3] == 2 && Close(p.shareX, 0.25f) && Close(p.shareZ, 0.25f),
			"a quarter of a cell toward +x and -z: the place toward +x, the one toward -z and the one across, a quarter each way");

		float w[4];

		AvPxCorner_Weights(p, w);
		Check(Close(w[0], 0.5625f) && Close(w[1], 0.1875f) && Close(w[2], 0.1875f) && Close(w[3], 0.0625f) && Close(w[0] + w[1] + w[2] + w[3], 1.0f),
			"the four shares are the two ways' shares multiplied, and add up to one");

		AvPxCornerPlaces q = {};
		bool const left = AvPxCorner_Places(s.Field(), 1999.5, 1300.0, 100.0, 0.0, 0.0, &p);
		bool const right = AvPxCorner_Places(s.Field(), 2000.5, 1300.0, 100.0, 0.0, 0.0, &q);

		Check(left && right && p.place[0] == 4 && q.place[0] == 5 && fabs(BlendOfNames(p) - BlendOfNames(q)) < 0.01,
			"on the line between two cells: the same blend of the same places from either side");

		found = AvPxCorner_Places(s.Field(), 3000.0, 3000.0, 100.0, 0.0, 0.0, &p);
		Check(found && p.place[0] == 8 && p.place[1] == 8 && p.place[2] == 8 && p.place[3] == 8,
			"on the map's far corner: the last cell's place, and its own for every side that has none");
	}

	printf("A wall, and the way round its end:\n");
	{
		Scene s(2, 2, 1);

		s.Floor(0, 0, 0, 0.0f);
		s.Floor(0, 1, 0, 0.0f);
		s.Floor(0, 0, 1, 0.0f);
		s.Floor(0, 1, 1, 0.0f);
		// a wall between cell 0,0 and cell 1,0: no pair there; every other side paired
		s.Pair(s.Place(0, 0, 0), s.Place(0, 0, 1), 2);
		s.Pair(s.Place(0, 1, 0), s.Place(0, 1, 1), 2);
		s.Pair(s.Place(0, 0, 1), s.Place(0, 1, 1), 0);

		AvPxCornerPlaces p = {};
		bool const found = AvPxCorner_Places(s.Field(), 800.0, 800.0, 0.0, 0.0, 0.0, &p);

		Check(found && p.place[0] == 0 && p.place[1] == 0 && p.place[2] == 2 && p.place[3] == 3,
			"beside a wall: the wall's side keeps the corner's own place (nothing is read through a wall); the place across is the one reached round the wall's end");
	}

	printf("The two ways round to the fourth place:\n");
	{
		Scene s(2, 2, 2);

		s.Floor(0, 0, 0, 0.0f);
		s.Floor(0, 1, 0, 0.0f);
		s.Floor(0, 0, 1, 0.0f);
		s.Floor(0, 1, 1, 0.0f);
		s.Floor(1, 1, 1, 0.0f);
		s.Pair(s.Place(0, 0, 0), s.Place(0, 1, 0), 0);
		s.Pair(s.Place(0, 0, 0), s.Place(0, 0, 1), 2);
		// by +x then +z the first sheet's place; by +z then +x the second sheet's: the two ways disagree
		s.next[(size_t)s.Place(0, 1, 0) * 4u + 2u] = s.Place(0, 1, 1);
		s.next[(size_t)s.Place(0, 0, 1) * 4u + 0u] = s.Place(1, 1, 1);

		AvPxCornerPlaces p = {};
		bool found = AvPxCorner_Places(s.Field(), 800.0, 800.0, 0.0, 0.0, 0.0, &p);

		Check(found && p.place[1] == 1 && p.place[2] == 2 && p.place[3] == 0, "the two ways round name different places: the corner keeps its own place for the fourth");

		s.next[(size_t)s.Place(0, 0, 1) * 4u + 0u] = s.Place(0, 1, 1);
		found = AvPxCorner_Places(s.Field(), 800.0, 800.0, 0.0, 0.0, 0.0, &p);
		Check(found && p.place[3] == 3, "the two ways round name one place: that one");

		s.next[(size_t)s.Place(0, 1, 0) * 4u + 2u] = kAvPxCornerNoPlace;
		found = AvPxCorner_Places(s.Field(), 800.0, 800.0, 0.0, 0.0, 0.0, &p);
		Check(found && p.place[3] == 3, "only one way round reaches a place: that one");
	}

	printf("A way in: a yard under the sky, a room under a roof, a doorway between them:\n");
	{
		// cells 0 and 1 are the yard (sheet 0); over cells 2 and 3 the first sheet is the roof, 3 m up, and the room's floor is on the second sheet
		Scene s(4, 1, 2);

		s.Floor(0, 0, 0, 0.0f);
		s.Floor(0, 1, 0, 0.0f);
		s.Floor(0, 2, 0, -3000.0f);
		s.Floor(0, 3, 0, -3000.0f);
		s.Floor(1, 2, 0, 0.0f);
		s.Floor(1, 3, 0, 0.0f);
		s.Pair(s.Place(0, 0, 0), s.Place(0, 1, 0), 0);
		s.Pair(s.Place(0, 2, 0), s.Place(0, 3, 0), 0);
		s.Pair(s.Place(1, 2, 0), s.Place(1, 3, 0), 0);
		s.Pair(s.Place(0, 1, 0), s.Place(1, 2, 0), 0);   // the doorway: the yard's last cell and the room's first

		AvPxCornerPlaces yard = {}, room = {}, roof = {};
		bool const inYard = AvPxCorner_Places(s.Field(), 1999.0, 500.0, 0.0, 0.0, 0.0, &yard);
		bool const inRoom = AvPxCorner_Places(s.Field(), 2001.0, 500.0, 0.0, 0.0, 0.0, &room);

		Check(inYard && yard.place[0] == s.Place(0, 1, 0) && yard.place[1] == s.Place(1, 2, 0),
			"the yard's corner by the doorway reads the room's place, on the other sheet: the table pairs them");
		Check(inRoom && room.place[0] == s.Place(1, 2, 0) && room.place[1] == s.Place(0, 1, 0),
			"the room's corner by the doorway is on its floor's own place (not the roof's over it) and reads the yard's");
		Check(inYard && inRoom && fabs(BlendOfNames(yard) - BlendOfNames(room)) < 0.02, "on the doorway's line both blend the same two places by the same shares: one height");

		bool const onRoof = AvPxCorner_Places(s.Field(), 2001.0, 500.0, -3000.0, 0.0, 0.0, &roof);

		Check(onRoof && roof.place[0] == s.Place(0, 2, 0) && roof.place[1] == s.Place(0, 2, 0),
			"the roof's corner over the same spot is on the roof's place, and reads nothing of the yard 3 m under it (no pair)");
	}

	printf("A floor that is no cell's ground:\n");
	{
		Scene s(3, 1, 1);

		s.Floor(0, 0, 0, 0.0f);
		s.Floor(0, 1, 0, 0.0f);
		s.PairSheet(0);

		AvPxCornerPlaces p = {};
		bool found = AvPxCorner_Places(s.Field(), 1200.0, 500.0, -300.0, 0.0, 0.0, &p);

		Check(found && p.place[0] == 1 && p.film, "a tread 300 mm over its cell's ground: that ground's place, with the running film");

		found = AvPxCorner_Places(s.Field(), 1200.0, 500.0, -798.0, 0.0, 0.0, &p);
		Check(found && p.place[0] == 1 && !p.film, "a rail's top 798 mm over the bed: the bed's place, wet only by what stands over it (no film of its own)");

		found = AvPxCorner_Places(s.Field(), 1200.0, 500.0, 500.0, 0.0, 0.0, &p);
		Check(found && p.place[0] == 1 && p.film, "a stair's lowest tread 500 mm UNDER its cell's ground: that ground's place, and the film (the water runs down onto it)");

		found = AvPxCorner_Places(s.Field(), 1200.0, 500.0, 900.0, 0.0, 0.0, &p);
		Check(found && p.place[0] == 1 && p.film, "900 mm under it: the film still (the reach holds upward only)");

		found = AvPxCorner_Places(s.Field(), 1200.0, 500.0, -451.0, 0.0, 0.0, &p);
		Check(found && p.place[0] == 1 && !p.film, "451 mm OVER it: no film of its own");

		found = AvPxCorner_Places(s.Field(), 1200.0, 500.0, -1001.0, 0.0, 0.0, &p);
		Check(!found, "a ledge more than a metre from every place round it: no places");

		found = AvPxCorner_Places(s.Field(), 2100.0, 500.0, 0.0, 0.0, 0.0, &p);
		Check(found && p.place[0] == 1 && p.place[1] == 1 && Close(p.shareX, 0.5f) && p.film,
			"a strip of the floor in a cell with no ground of its own (along a wall): the cell beside it on its floor, and no further");

		// a sloping floor: 100 mm down for every metre toward +x; the corner is 400 mm before its cell's middle, so 40 mm higher than the ground there
		s.ground[1] = 150.0f;
		found = AvPxCorner_Places(s.Field(), 1100.0, 500.0, 110.0, 0.1, 0.0, &p);
		Check(found && p.place[0] == 1 && p.film, "a corner of a sloping floor is held against its floor's height at the cell's middle");
	}

	printf("Two floors over one cell: each corner on its own:\n");
	{
		Scene s(1, 1, 3);

		s.Floor(0, 0, 0, -6000.0f);
		s.Floor(1, 0, 0, -3000.0f);
		s.Floor(2, 0, 0, 0.0f);

		AvPxCornerPlaces p = {};

		Check(AvPxCorner_Places(s.Field(), 500.0, 500.0, -3010.0, 0.0, 0.0, &p) && p.place[0] == 1, "the middle floor's corner: the middle floor's place");
		Check(AvPxCorner_Places(s.Field(), 500.0, 500.0, -3600.0, 0.0, 0.0, &p) && p.place[0] == 1 && !p.film, "600 mm over the middle floor (the smaller y): still its place, the nearest, and no film of its own");
		Check(AvPxCorner_Places(s.Field(), 500.0, 500.0, -2400.0, 0.0, 0.0, &p) && p.place[0] == 1 && p.film, "600 mm under the middle floor: its place, with the film");
		Check(AvPxCorner_Places(s.Field(), 500.0, 500.0, -10.0, 0.0, 0.0, &p) && p.place[0] == 2, "the lowest floor's corner: the lowest floor's place");
	}

	printf("A corner on the line between two cells is in both:\n");
	{
		// a deck at y 0 in cell (0, 0) and a yard 700 mm under it (y grows down) in cell (1, 0), partners; the step's edge is the line x = 1000
		Scene s(3, 2, 1);

		s.Floor(0, 0, 0, 0.0f);
		s.Floor(0, 1, 0, 700.0f);
		s.Floor(0, 2, 0, 700.0f);
		s.Floor(0, 0, 1, 0.0f);
		s.Floor(0, 1, 1, 700.0f);
		s.Floor(0, 2, 1, 700.0f);
		s.PairSheet(0);

		AvPxCornerPlaces deck = {}, yard = {}, inside = {};

		Check(AvPxCorner_Places(s.Field(), 1000.0, 500.0, 0.0, 0.0, 0.0, &deck) && deck.place[0] == s.Place(0, 0, 0) && deck.film,
			"the deck's corner on the line owns the DECK's place (not the yard's, 700 mm under it and in reach), and carries the film");
		Check(deck.place[1] == s.Place(0, 1, 0) && Close(deck.shareX, 0.5f), "it stands half a cell from its own place's middle, toward the yard: its place toward x is the yard's");
		Check(AvPxCorner_Places(s.Field(), 1000.0, 500.0, 700.0, 0.0, 0.0, &yard) && yard.place[0] == s.Place(0, 1, 0) && yard.film && yard.place[1] == s.Place(0, 0, 0) && Close(yard.shareX, 0.5f),
			"the yard's corner at the same x and z owns the yard's place, and its place toward x is the deck's");
		Check(Close((float)BlendOfNames(deck), (float)BlendOfNames(yard)), "so the two read the same two places half and half: one blend from either side of the line");
		Check(AvPxCorner_Places(s.Field(), 999.5, 500.0, 0.0, 0.0, 0.0, &inside) && inside.place[0] == s.Place(0, 0, 0) && AvPxCorner_Places(s.Field(), 1000.5, 500.0, 0.0, 0.0, 0.0, &inside)
			&& inside.place[0] == s.Place(0, 0, 0), "half a millimetre to either side of the line is on it: the deck's corner still owns the deck's place");
		Check(AvPxCorner_Places(s.Field(), 1002.0, 500.0, 0.0, 0.0, 0.0, &inside) && inside.place[0] == s.Place(0, 1, 0), "2 mm past the line it is in the yard's cell alone, as it always was (the yard's place is in reach)");

		// on a floor that goes on flat across the line: a tie, and the cell it is counted in keeps it
		AvPxCornerPlaces flat = {}, flatBefore = {};

		Check(AvPxCorner_Places(s.Field(), 2000.0, 500.0, 700.0, 0.0, 0.0, &flat) && flat.place[0] == s.Place(0, 2, 0) && flat.place[1] == s.Place(0, 1, 0) && Close(flat.shareX, 0.5f)
			&& AvPxCorner_Places(s.Field(), 1999.5, 500.0, 700.0, 0.0, 0.0, &flatBefore) && Close((float)BlendOfNames(flat), (float)BlendOfNames(flatBefore)),
			"on a floor that goes on flat across a line the tie keeps the cell the corner is counted in, and the blend is the same from either side");

		// on a crossing of two lines, with the deck in one of the four cells only: the deck's corner still owns the deck
		AvPxCornerPlaces crossing = {};

		Check(AvPxCorner_Places(s.Field(), 1000.0, 1000.0, 0.0, 0.0, 0.0, &crossing) && (crossing.place[0] == s.Place(0, 0, 0) || crossing.place[0] == s.Place(0, 0, 1)),
			"on a crossing the corner is in all four cells: the deck's corner owns a deck's place, though it is counted in a yard's cell");

		// the same corner, asked again and again, gets the same place
		bool same = true;

		for (int again = 0; again < 8; again++)
		{
			AvPxCornerPlaces p = {};

			same = same && AvPxCorner_Places(s.Field(), 1000.0, 1000.0, 0.0, 0.0, 0.0, &p) && p.place[0] == crossing.place[0] && p.place[1] == crossing.place[1] && p.place[2] == crossing.place[2] && p.place[3] == crossing.place[3];
		}

		Check(same, "and asked eight times it is given the same four places each time");
	}

	printf("Lists that are not what they say (Tao 3):\n");
	{
		Scene s(2, 2, 1);

		for (int c = 0; c < 4; c++)
		{
			s.has[(size_t)c] = 1;
		}

		s.PairSheet(0);

		AvPxCornerPlaces p = {};
		float const none = std::numeric_limits<float>::quiet_NaN();
		double const endless = std::numeric_limits<double>::infinity();

		Check(!AvPxCorner_Places(s.Field(), (double)none, 500.0, 0.0, 0.0, 0.0, &p) && !AvPxCorner_Places(s.Field(), 500.0, 500.0, (double)none, 0.0, 0.0, &p)
			&& !AvPxCorner_Places(s.Field(), 500.0, endless, 0.0, 0.0, 0.0, &p) && !AvPxCorner_Places(s.Field(), 500.0, 500.0, 0.0, (double)none, 0.0, &p),
			"a place, a height or a slope that is no number: no places");
		Check(!AvPxCorner_Places(s.Field(), -1500.0, 500.0, 0.0, 0.0, 0.0, &p) && !AvPxCorner_Places(s.Field(), 500.0, 1.0e12, 0.0, 0.0, 0.0, &p),
			"a place far off the map: no places");

		AvPxCornerField f = s.Field();

		f.places = 3;
		Check(!AvPxCorner_Places(f, 500.0, 500.0, 0.0, 0.0, 0.0, &p), "lists shorter than the map's places: no places");
		f = s.Field();
		f.cellSize = 0.0;
		Check(!AvPxCorner_Places(f, 500.0, 500.0, 0.0, 0.0, 0.0, &p), "a cell of no size: no places");
		f = s.Field();
		f.sheets = 9;
		Check(!AvPxCorner_Places(f, 500.0, 500.0, 0.0, 0.0, 0.0, &p), "more sheets than the most: no places");
		f = s.Field();
		f.next = nullptr;
		Check(!AvPxCorner_Places(f, 500.0, 500.0, 0.0, 0.0, 0.0, &p) && !AvPxCorner_Places(s.Field(), 500.0, 500.0, 0.0, 0.0, 0.0, nullptr), "a list that is not there: no places");

		s.next[0] = 99;
		s.next[2] = -7;
		Check(AvPxCorner_Places(s.Field(), 800.0, 800.0, 0.0, 0.0, 0.0, &p) && p.place[1] == 0 && p.place[2] == 0, "a partner's name past the lists, or under nothing: the corner keeps its own place");

		s.next[0] = 3;   // the cell across, not the cell beside
		Check(AvPxCorner_Places(s.Field(), 800.0, 300.0, 0.0, 0.0, 0.0, &p) && p.place[1] == 0, "a partner that is not the cell beside: the corner keeps its own place");

		s.ground[0] = none;
		Check(AvPxCorner_Places(s.Field(), 400.0, 400.0, 0.0, 0.0, 0.0, &p) && p.place[0] != 0, "a place whose height is no number is no corner's own place");
	}

	printf("Every place of the field has ground in the mesh (the cover's count):\n");
	{
		// a floor of three cells in a row on one sheet, and a second floor under the middle one
		Scene s(3, 1, 2);

		s.Floor(0, 0, 0, 0.0f);
		s.Floor(0, 1, 0, 0.0f);
		s.Floor(0, 2, 0, 0.0f);
		s.Floor(1, 1, 0, 3000.0f);
		s.PairSheet(0);

		AvPxCornerField const f = s.Field();
		AvPxCornerCover cover;
		int32_t const none = kAvPxCornerNoPlace;

		// a mesh whose corners have every place as some corner's own (four names a corner: its own, toward x, toward z, across)
		std::vector<int32_t> all = { s.Place(0, 0, 0), s.Place(0, 1, 0), none, none,   s.Place(0, 1, 0), s.Place(0, 2, 0), none, none,
		                             s.Place(0, 2, 0), none, none, none,                s.Place(1, 1, 0), none, none, none };

		Check(AvPxCorner_Cover(f, all.data(), all.size() / 4u, nullptr, &cover) && cover.places == 4 && cover.withGround == 4 && cover.readOnly == 0 && cover.unnamed == 0 && cover.firstCount == 0,
			"every place is some corner's own: 4 places, 4 with ground in the mesh, none read only from beside, none unnamed");

		// the mesh lays nothing in the third cell: its place is only read from the second cell's corner; the floor underneath is named by no corner
		std::vector<int32_t> some = { s.Place(0, 0, 0), s.Place(0, 1, 0), none, none,   s.Place(0, 1, 0), s.Place(0, 2, 0), none, none };

		Check(AvPxCorner_Cover(f, some.data(), some.size() / 4u, nullptr, &cover) && cover.places == 4 && cover.withGround == 2 && cover.readOnly == 1 && cover.unnamed == 1,
			"a place read only from the cell beside has no ground of its own (counted apart), and a place no corner names is counted too");
		Check(cover.firstCount == 2 && cover.first[0] == s.Place(0, 2, 0) && cover.first[1] == s.Place(1, 1, 0),
			"the first places with no ground of their own are named, in the places' own order, so a run can stand on one");

		// A PLACE THE MESH LEAVES OUT BY ITS OWN RULE (a ceiling's back: its water drains away and is not drawn) is counted apart, never as a fault: the floor under
		// the middle cell is such a place here
		std::vector<uint8_t> byRule(f.places, 0);

		byRule[(size_t)s.Place(1, 1, 0)] = 1;
		Check(AvPxCorner_Cover(f, some.data(), some.size() / 4u, byRule.data(), &cover) && cover.places == 4 && cover.withGround == 2 && cover.readOnly == 1 && cover.unnamed == 0 && cover.leftOutByRule == 1
			&& cover.firstCount == 1 && cover.first[0] == s.Place(0, 2, 0),
			"a place the mesh leaves out by its own rule is counted apart: not unnamed, not among the first named");
		std::vector<int32_t> noGround;

		Check(AvPxCorner_Cover(f, some.data(), some.size() / 4u, byRule.data(), &cover, &noGround) && noGround.size() == 1 && noGround[0] == s.Place(0, 2, 0),
			"every place with no ground of its own is given back when asked (not the ones left out by rule), so the caller can say what kind of place each is");
		Check(AvPxCorner_Cover(f, nullptr, 0, nullptr, &cover, &noGround) && noGround.size() == 4 && noGround[3] == s.Place(1, 1, 0), "all of them, in the places' own order, however many (the list of the first is only the log's)");
		byRule[(size_t)s.Place(0, 0, 0)] = 1;
		Check(AvPxCorner_Cover(f, some.data(), some.size() / 4u, byRule.data(), &cover) && cover.withGround == 2 && cover.leftOutByRule == 1 && cover.drawnThoughLeftOut == 1,
			"a place said to be left out that a corner HAS as its own is counted as what it is: drawn, and the rule and the mesh disagreeing");

		// no mesh at all: every place is unnamed
		Check(AvPxCorner_Cover(f, nullptr, 0, nullptr, &cover) && cover.places == 4 && cover.withGround == 0 && cover.unnamed == 4 && cover.firstCount == 4, "with no corners every place is unnamed");

		// more places without ground than the list of the first holds: the count goes on, the list stops
		Scene wide(12, 1, 1);

		for (int x = 0; x < 12; x++)
		{
			wide.Floor(0, x, 0, 0.0f);
		}

		Check(AvPxCorner_Cover(wide.Field(), nullptr, 0, nullptr, &cover) && cover.unnamed == 12 && cover.firstCount == AvPxCornerCover::kFirst, "the list of the first stops at its own length; the count does not");

		// lists that are not what they say (Tao 3): a name past the places, or under nothing, names nothing; a field that is not whole gives no count
		std::vector<int32_t> wild = { 99, -7, s.Place(0, 0, 0), none };

		Check(AvPxCorner_Cover(f, wild.data(), 1, nullptr, &cover) && cover.withGround == 0 && cover.readOnly == 1 && cover.unnamed == 3, "a name past the lists or under nothing names no place");

		AvPxCornerField broken = f;

		broken.has = nullptr;
		Check(!AvPxCorner_Cover(broken, all.data(), all.size() / 4u, nullptr, &cover) && !AvPxCorner_Cover(f, all.data(), all.size() / 4u, nullptr, nullptr) && !AvPxCorner_Cover(f, nullptr, 3, nullptr, &cover),
			"a field that is not whole, nowhere to put the count, or corners said and not given: no count");
	}

	printf("WHICH FLOOR A PLACE'S GROUND IS: a first sheet's place asks its cell's own floor of the map's list, never a height:\n");
	{
		// three cells; the map's list says the first cell's line from the sky landed on floor 8, the second's on no floor of the list, the third's on floor 3
		int32_t const firstFloor[3] = { 8, -1, 3 };

		Check(AvPxCorner_FloorOfAPlace(0, 3, firstFloor, 77) == 8 && AvPxCorner_FloorOfAPlace(2, 3, firstFloor, 77) == 3,
			"a first sheet's place is on its cell's own first floor, whatever floor a height asking would give (a floor's plane and the place's ground are two sums, millimetres apart on a big face)");
		Check(AvPxCorner_FloorOfAPlace(1, 3, firstFloor, 77) == -1, "a first sheet's place whose cell is on no floor of the list is on none, whatever lies under it");
		Check(AvPxCorner_FloorOfAPlace(3, 3, firstFloor, 77) == 77 && AvPxCorner_FloorOfAPlace(8, 3, firstFloor, -1) == -1,
			"a later sheet's place has no floor of its own in the map's list: it takes the height asking's answer, none included");

		int32_t const wild[2] = { -9, 2000000000 };

		Check(AvPxCorner_FloorOfAPlace(0, 2, wild, 5) == -1 && AvPxCorner_FloorOfAPlace(1, 2, wild, 5) == 2000000000 && AvPxCorner_FloorOfAPlace(0, 2, nullptr, 5) == -1
			&& AvPxCorner_FloorOfAPlace(0, 0, firstFloor, 5) == -1 && AvPxCorner_FloorOfAPlace(4, 2, wild, -9) == -1,
			"no list, no cells or a number under nothing: no floor (-1 and no other), and nothing is read past the cells; a number too great is the asker's to refuse, as it refuses any floor's number");
	}

	printf("SOURCE: the game counts the cover when it makes the surface, and says it:\n");
	{
		std::string const level = ReadSourceFile("avpx/game/weather-water/avpx_rain_roofs_level.cpp");
		std::string::size_type const maker = level.find("static void MakeWaterSurface(");
		std::string::size_type const makerEnd = maker == std::string::npos ? std::string::npos : level.find("\n}\n", maker);
		std::string const made = (maker == std::string::npos || makerEnd == std::string::npos) ? std::string() : level.substr(maker, makerEnd - maker);
		std::string::size_type const own = made.find("ownPlaces[i * 4u + (size_t)k] = places.place[k];");
		std::string::size_type const backs = made.find("leftOutByRule[place] = (floorOf[place] >= 0 && AvPxBuildUp_FloorIsACeilingsBack((int)floorOf[place])) ? 1 : 0;");
		std::string::size_type const asked = made.find("AvPxCorner_Cover(field, ownPlaces.data(), surfaceCorners, leftOutByRule.data(), &cover, &withNoGround)");
		std::string::size_type const said = made.find("AvPx water surface: the field's places and the mesh: ");
		std::string::size_type const steep = made.find("(size_t)place < cells && floorOf[(size_t)place] < 0");

		Check(!made.empty() && own != std::string::npos && asked != std::string::npos && own < asked && backs != std::string::npos && backs < asked,
			"the surface's maker keeps each surface corner's places as AvPxCorner_Places gave them, and asks the cover's count of them");
		Check(steep != std::string::npos && asked < steep && steep < said,
			"and counts, of the places with no ground, the first sheet's on no floor of the map's list (too steep to lay, or no floor of the list)");
		Check(made.find("onNoFloorOfTheList") != std::string::npos && made.find("onSteepFaces") == std::string::npos && made.find("WHICH") != std::string::npos,
			"and it does not call them steep: the list holds both kinds, and the count says it cannot tell which");
		Check(made.find("AvPxCorner_FloorOfAPlace(place, cells, view.floor, ") != std::string::npos && made.find("groundY[place] - 2.0f") == std::string::npos
			&& made.find("groundY[place] - (float)kAvPxSheetsSameHeight") != std::string::npos,
			"the floor a place's ground is: a first sheet's place asks the map's own list, a later one the height by the sheets' own same-height line (no number of this count's own)");
		Check(made.find("laterWithNoFloorUnder") != std::string::npos && made.find("toldByNeither") != std::string::npos && said != std::string::npos
			&& made.find("are told by neither (0 is right)", said) != std::string::npos,
			"of the places with no ground, the later sheets' with no floor of the list at or under their ground are counted too, and what neither count tells is said, with 0 as right");
		Check(made.find("backsNamedFromALaidFloor") != std::string::npos && made.find("backsNamedFromABack") != std::string::npos && made.find("backsNamedUntold") != std::string::npos
			&& made.find("AvPxWaterSurfaceCorners.size()") != std::string::npos && made.find("t + 2u < AvPxWaterSurfaceIndices.size()") != std::string::npos && said != std::string::npos
			&& made.find("by a triangle of a back itself (0 is right)", said) != std::string::npos && made.find("by a corner of a back itself") == std::string::npos,
			"a back a corner has as its own is told by the floor under the MIDDLE of a triangle that corner belongs to (a corner on an edge two floors share has two floors under it; a triangle's middle has its own): a laid floor's, or a back's own; the lists are asked inside their lengths");
		Check(said != std::string::npos && asked < said && made.find("(0 is right for both)", said) != std::string::npos,
			"and says the count in the log, with what is right, after it is counted");
	}

	printf("A side a mover holds shut, for the drawing: what that side would blend stays on the corner's own place, as at a wall:\n");
	{
		float const oneStep = 1.0f / (float)kAvPxCornerShutSteps;
		float const none = NotANumberFloat();

		// THE PACKING the read pass writes into the read picture's fourth number and the corner reads: four sides, 6 bits each
		Check(AvPxCorner_PackShut(0.0f, 0.0f, 0.0f, 0.0f) == 0.0f, "four open sides pack to 0, which is what the read picture's fourth number holds today: a level with no mover is drawn as before");
		Check(AvPxCorner_PackShut(1.0f, 1.0f, 1.0f, 1.0f) == kAvPxCornerShutMost && AvPxCorner_PackShut(1.0f, 0.0f, 0.0f, 0.0f) == 63.0f * 262144.0f
			&& AvPxCorner_PackShut(0.0f, 1.0f, 0.0f, 0.0f) == 63.0f * 4096.0f && AvPxCorner_PackShut(0.0f, 0.0f, 1.0f, 0.0f) == 63.0f * 64.0f && AvPxCorner_PackShut(0.0f, 0.0f, 0.0f, 1.0f) == 63.0f,
			"a shut side is 63: +x times 64^3, -x times 64^2, +z times 64, -z once; all four shut is 2^24 less 1");

		float const mixed = AvPxCorner_PackShut(0.5f, 0.25f, 1.0f, 0.0f);

		Check(fabsf(AvPxCorner_ShutOfSide(mixed, 0) - 0.5f) <= oneStep && fabsf(AvPxCorner_ShutOfSide(mixed, 1) - 0.25f) <= oneStep && AvPxCorner_ShutOfSide(mixed, 2) == 1.0f
			&& AvPxCorner_ShutOfSide(mixed, 3) == 0.0f, "each side comes back on its own: half, a quarter, shut, open (within a step)");

		unsigned stepSeed = 777u;
		int apart = 0;

		for (int side = 0; side < 4; side++)
		{
			for (int s = 0; s <= kAvPxCornerShutSteps; s++)
			{
				float v[4];

				for (int k = 0; k < 4; k++)
				{
					stepSeed = stepSeed * 1664525u + 1013904223u;
					v[k] = (float)((stepSeed >> 10) % (unsigned)(kAvPxCornerShutSteps + 1)) / (float)kAvPxCornerShutSteps;
				}

				v[side] = (float)s / (float)kAvPxCornerShutSteps;

				float const packed = AvPxCorner_PackShut(v[0], v[1], v[2], v[3]);

				for (int k = 0; k < 4; k++)
				{
					apart += AvPxCorner_ShutOfSide(packed, k) == v[k] ? 0 : 1;
				}
			}
		}

		Check(apart == 0, "every step of each side, the other three at random steps, comes back exactly (" + std::to_string(apart) + " apart)");
		Check(AvPxCorner_ShutOfSide(none, 0) == 0.0f && AvPxCorner_ShutOfSide(-1.0f, 1) == 0.0f && AvPxCorner_ShutOfSide(kAvPxCornerShutMost + 1.0f, 2) == 0.0f
			&& AvPxCorner_ShutOfSide(kAvPxCornerShutMost, 4) == 0.0f && AvPxCorner_ShutOfSide(kAvPxCornerShutMost, -1) == 0.0f,
			"a packed number that is none, under 0 or past the most four sides pack, or a side that is none of the four, holds no side shut");
		Check(AvPxCorner_PackShut(none, 2.0f, -1.0f, 0.5f) == 63.0f * 4096.0f + 32.0f,
			"the writer holds each side to 0..1: a side that is none is open, one past 1 is shut, one under 0 is open, a half is 32 steps");

		// THE CORNER: a quarter cell toward +x and +z (shares 0.4 and 0.3)
		AvPxCornerPlaces p = {};
		p.shareX = 0.4f;
		p.shareZ = 0.3f;
		float plain[4], w[4], open[3];
		AvPxCornerShut const nothingShut;
		AvPxCornerShut shutPlusX, shutMinusX, halfPlusX, shutPlusZ;

		shutPlusX.sides = AvPxCorner_PackShut(1.0f, 0.0f, 0.0f, 0.0f);
		shutMinusX.sides = AvPxCorner_PackShut(0.0f, 1.0f, 0.0f, 0.0f);
		halfPlusX.sides = AvPxCorner_PackShut(0.5f, 0.0f, 0.0f, 0.0f);
		shutPlusZ.sides = AvPxCorner_PackShut(0.0f, 0.0f, 1.0f, 0.0f);
		AvPxCorner_Weights(p, plain);

		AvPxCorner_Open(nothingShut, nothingShut, nothingShut, true, true, true, true, open);
		AvPxCorner_OpenWeights(p, open, w);
		Check(open[0] == 1.0f && open[1] == 1.0f && open[2] == 1.0f && w[0] == plain[0] && w[1] == plain[1] && w[2] == plain[2] && w[3] == plain[3],
			"nothing shut: every place open, and the shares as they were, to the bit");

		AvPxCorner_Open(shutPlusX, nothingShut, nothingShut, true, true, true, true, open);
		AvPxCorner_OpenWeights(p, open, w);
		Check(open[0] == 0.0f && open[1] == 1.0f && open[2] == 0.0f && w[1] == 0.0f && w[3] == 0.0f && w[2] == plain[2] && Close(w[0], plain[0] + plain[1] + plain[3]),
			"its +x side shut: the x place and the place across weigh nothing, their shares are on its own place, and z's is as it was");

		AvPxCorner_Open(shutPlusX, nothingShut, nothingShut, false, true, true, true, open);
		Check(open[0] == 1.0f && open[2] == 1.0f, "a corner in its cell's -x half: the shut +x side is not its side");
		AvPxCorner_Open(shutMinusX, nothingShut, nothingShut, false, true, true, true, open);
		Check(open[0] == 0.0f && open[2] == 0.0f, "and its own -x side shut shuts it");

		AvPxCorner_Open(halfPlusX, nothingShut, nothingShut, true, true, true, true, open);
		AvPxCorner_OpenWeights(p, open, w);
		Check(Close(open[0], 1.0f - 32.0f / 63.0f) && Close(w[1], plain[1] * open[0]) && Close(w[0] + w[1] + w[2] + w[3], 1.0f) && w[0] > plain[0],
			"half shut: the x place keeps half its share (to a step), and the rest is on its own place");

		AvPxCorner_Open(nothingShut, shutPlusZ, nothingShut, true, true, true, true, open);
		Check(open[0] == 1.0f && open[1] == 1.0f && open[2] == 0.0f, "its own sides open but the x place's +z side shut: the place across is shut by that way");
		AvPxCorner_Open(nothingShut, shutPlusZ, nothingShut, true, true, false, true, open);
		Check(open[2] == 1.0f, "the same when the x name is no partner (the corner's own place again): that way is not one, so it shuts nothing");
		AvPxCorner_Open(nothingShut, nothingShut, shutPlusX, true, true, true, true, open);
		Check(open[0] == 1.0f && open[1] == 1.0f && open[2] == 0.0f, "and the z place's +x side shut: shut by the other way round");

		// over many corners and sides: the weights add up to one, none is under 0, and no place but its own ever weighs more than it did
		unsigned seed = 12345u;
		auto next = [&seed]() -> float
		{
			seed = seed * 1664525u + 1013904223u;
			return (float)(seed >> 8) / 16777216.0f;
		};
		int notOne = 0, under = 0, more = 0;

		for (int k = 0; k < 2000; k++)
		{
			AvPxCornerPlaces q = {};
			AvPxCornerShut s[3];

			q.shareX = 0.5f * next();
			q.shareZ = 0.5f * next();

			for (int i = 0; i < 3; i++)
			{
				s[i].sides = AvPxCorner_PackShut(next() < 0.5f ? 0.0f : next(), next() < 0.5f ? 0.0f : next(), next() < 0.5f ? 0.0f : next(), next() < 0.5f ? 0.0f : next());
			}

			AvPxCorner_Weights(q, plain);
			AvPxCorner_Open(s[0], s[1], s[2], next() < 0.5f, next() < 0.5f, next() < 0.7f, next() < 0.7f, open);
			AvPxCorner_OpenWeights(q, open, w);
			notOne += fabsf(w[0] + w[1] + w[2] + w[3] - 1.0f) <= 1.0e-5f ? 0 : 1;
			under += (w[0] < 0.0f || w[1] < 0.0f || w[2] < 0.0f || w[3] < 0.0f) ? 1 : 0;
			more += (w[1] > plain[1] || w[2] > plain[2] || w[3] > plain[3] || w[0] < plain[0]) ? 1 : 0;
		}

		Check(notOne == 0 && under == 0 && more == 0, "at 2000 corners with sides shut at random: the weights add up to one at all (" + std::to_string(notOne) + " not), none under 0 ("
			+ std::to_string(under) + "), and only the corner's own place ever gains (" + std::to_string(more) + " other)");
	}

	printf("How shut a side is, from its width now and its width with nothing moving (what the read pass packs):\n");
	{
		float const none = NotANumberFloat();

		Check(AvPxCorner_ShutOfWidths(1.0f, 1.0f) == 0.0f && AvPxCorner_ShutOfWidths(2.0f / 3.0f, 2.0f / 3.0f) == 0.0f, "a side as wide as with nothing moving: open");
		Check(AvPxCorner_ShutOfWidths(0.0f, 1.0f) == 1.0f && AvPxCorner_ShutOfWidths(0.0f, 1.0f / 3.0f) == 1.0f, "a side a mover closes whole: shut, whatever its width");
		Check(Close(AvPxCorner_ShutOfWidths(0.5f, 1.0f), 0.5f) && Close(AvPxCorner_ShutOfWidths(1.0f / 3.0f, 2.0f / 3.0f), 0.5f), "half its width closed: half shut");
		Check(AvPxCorner_ShutOfWidths(0.0f, 0.0f) == 0.0f && AvPxCorner_ShutOfWidths(1.0f, 0.0f) == 0.0f, "a side with no way at all (a wall): nothing shut, its corner names its own place there");
		Check(AvPxCorner_ShutOfWidths(none, 1.0f) == 1.0f && AvPxCorner_ShutOfWidths(0.5f, none) == 0.0f,
			"a width now that is no number is shut, as the step reads it; a width with nothing moving that is no number is no way");
		Check(AvPxCorner_ShutOfWidths(2.0f, 1.0f) == 0.0f && AvPxCorner_ShutOfWidths(-1.0f, 1.0f) == 1.0f, "a width now past 1 is held to 1, one under 0 to 0");

		float const away[4] = { 1.0f, 1.0f, 2.0f / 3.0f, 0.0f }, open[4] = { 1.0f, 1.0f, 2.0f / 3.0f, 0.0f }, doorPlusX[4] = { 0.0f, 1.0f, 2.0f / 3.0f, 0.0f };
		AvPxCornerShut const nothing = AvPxCorner_SidesShutOfWidths(open, away), door = AvPxCorner_SidesShutOfWidths(doorPlusX, away);

		Check(nothing.sides == 0.0f, "a place with every side as wide as with nothing moving packs 0: what the read picture's fourth number holds today");
		Check(AvPxCorner_ShutOfSide(door.sides, 0) == 1.0f && AvPxCorner_ShutOfSide(door.sides, 1) == 0.0f && AvPxCorner_ShutOfSide(door.sides, 2) == 0.0f
			&& AvPxCorner_ShutOfSide(door.sides, 3) == 0.0f, "a door shut across its +x side: +x shut, the other three open");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
