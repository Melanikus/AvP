// water_cover_area.h: WATER UNDER COVER: the cut's pieces shared out between the water's two ground meshes. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// The card's water has two sheets (water_under_cover.h): the ground under the sky, and the ground under a cover (a deck, a roof) where a cell has one. Each sheet has its
// own pictures, so the ground drawn from each must be its own mesh. The exact cut (snow_area.h) gives every floor as OPEN pieces and, asked, as COVERED pieces. This file
// shares them out, cell by cell, into two areas the ground's builder lays as it lays any (flood_snow_view.h BuildSnowGround):
// A covered piece is cut along the cells' sides first, so every part lies in one cell. A part goes to the sheet that HOLDS ITS FLOOR'S WATER, asked in this order:
//   1. SHEET 1, when its cell's second ground is on its floor: the ground under the deck, a room's floor.
//   2. SHEET 0, when its cell's ground under the sky is its floor: the strip of yard under a deck's edge in a cell whose middle is still outside, the ground under a
//      narrow beam no cell's middle falls under. Its water is the open sheet's, and it was left bare.
//   3. SHEET 1, when its cell has NO second ground and a cell beside it (the eight round it) has one on its floor: the strip of a room's floor along a wall, in a cell
//      whose middle is inside the wall. The second sheet's water is carried into that cell for it (the read picture's rings), and the readers take its level from
//      the neighbour on its floor.
//      AND WHEN ITS CELL'S SECOND GROUND IS ANOTHER FLOOR'S, UNDER IT (2026-12-23, asked about in these words, relayed: "took some marks of missing polys and
//      triangles"): a platform's edge that runs at a slant to the cells leaves a corner of the platform in every cell whose middle lies over the track bed 2 m
//      below. That cell's second ground is the bed, so the corner was neither's: a row of small three-cornered holes all along the platform's edge (112 m2 of
//      them on one level, counted from its faces). A part standing OVER its cell's ground cannot show that ground's water as its own: the readers weigh a cell by
//      how near its ground is to the place's floor and take the level and the film from the cells beside it that hold its floor; the cell's own lower water
//      reaches it only once it has risen past it, which is then true. So it is the second sheet's, counted (partsOver). The part UNDER its cell's second ground
//      (rule 5: a room's floor in the cell a sill took) stays neither's: that one would rise to the water over it.
//   4. SHEET 0, when its cell has NO ground under the sky and a cell beside it has its floor for one: the same strip, out of doors.
//   5. NEITHER, counted (partsNone): no sheet holds water for it. A room's floor in the cell a window's sill took, a third floor under the second.
// A sheet is never given a part whose cell has ANOTHER ground on that sheet (a roof's own top under the sky, a sill for the second ground). Laid there it showed that
// other ground's water as its own, metres over it: a reader of the card cannot tell it from a pit inside a pool's cell (snowPools.fxh ReadCardWaterTopWithin).
// Every open piece goes to sheet 0 as it is, BUT ONE NARROWER THAN A CELL, which is shared out by its cells exactly as a covered piece is (2026-12-23, asked about in
// these words, relayed: "91 is another of those "the abyss" things"). The cut calls a piece open when no cover's polygon lies over it. Covers do not always meet:
// along a stair's side the ceiling's polygons stop 6 to 11 mm short of the wall, and each tread has a strip that wide the cut calls open, under a crack no
// sky's line ever passes. As an open piece it went to sheet 0, where its cell's ground is the roof 5 m over it: it read the roof's water for its own and rose
// toward it, a ribbon of water standing up a wall. A piece that narrow cannot be told from that by its size, so it is asked the covered pieces' questions: its
// cell's second ground, its cell's ground under the sky, a cell beside it, or neither. A real narrow piece under the sky (a kerb's top) answers the second and
// stays in sheet 0.
// A WIDE OPEN PIECE IS THE SKY'S OWN, BUT FOR ITS PARTS IN CELLS WHOSE SECOND GROUND IS ON ITS FLOOR: THE MESHES MEET ON CELLS' SIDES (2026-12-23, asked about in
// these words, relayed, of a doorway: "mark 95 shows the step between deformable outside water and the downstream river downstrais, it looks great but
// disconnected"). A roof's line seldom runs along the cells' sides: the yard's strip between that line and the side of a cell whose middle is under the roof
// is open, and as an open piece it was the first sheet's, so the two meshes met on the roof's shadow line, up to half a cell INSIDE the second sheet's own cell.
// The readers make the two sheets one surface along the SIDES of the cells where they meet (snowPools.fxh THE JOIN OF THE WATER'S TWO SHEETS), so a mesh that
// ended inside a cell kept a step of its own. So a wide open piece is cut along the sides of the cells whose second ground is on its floor (rule 1 above, and
// only that rule), those parts go to sheet 1, and all the rest of it stays the first sheet's as it was: nothing drawn before is left bare. (That strip's cell
// already takes its rain as the roof's, so the second sheet's water is the truer one for it.) The cells looked through for this are counted for the whole
// level and bounded (kMostOpenScan); past the bound, or when the cells to cut along are more than a piece may lie in, the piece stays whole in sheet 0.
// A FLOOR NO COVER LIES OVER HAS NO PIECE IN THE CUT (the ground's builder lays such a floor whole, from its own outline). A yard's floor can end exactly at a
// roof's edge, another floor going on under the roof: nothing lies over the yard's floor, and its strip in the cell whose middle is under the roof would stay
// the first sheet's. So such a floor's own outline is taken as its one open piece for this rule; only when the rule cuts it does it become a cut floor of
// sheet 0, laid from its parts; else it is left exactly as it was (uncut, laid whole).
//
// A FLOOR THAT IS LEFT OUT WHOLE (2026-12-23, asked about in these words, relayed: "71 is an underground floating curtain filling water to the top"): the caller
// may name floors of which NOTHING is laid, open or covered. They are the backs of ceilings: a level that is all indoors has no ground under the sky, so the sky's
// line lands on the outside of its shell, the rain's water lies there and runs to where it finds a way in, and from inside the level it showed as sheets of water
// hanging in the dark beyond walls that are drawn from one side only. The water is still there in the card's field and still feeds the rooms; it is only not drawn.
//
// THE LINES WHERE THE TWO MESHES MEET. The builder brings the water's height down to nothing at a mesh's own outline (its shoulder), which is right at a floor's end
// and wrong where the ground simply goes on in the other mesh: under a deck's edge the water would dip to the floor on both sides of the shadow line. The builder already
// leaves out of the outline the edges along a tall wall's foot (flood_snow_view.h SetOutlineDistances: both ends of an edge within 2 mm of one foot). So every edge of
// sheet 1's parts is handed to BOTH areas as such a foot, tall past any wall: along them neither mesh's water comes down. Touching edges on one line are made one
// stretch within their cell first, since an edge of the mesh must lie along ONE of them and never crosses a cell's side.
// WHAT THAT COSTS, in this first version: a floor's real end under cover (a ledge inside a room, with no wall on it) is such an edge too, so the water there does not
// come down to the floor at the ledge.
//
// Pure: no game state, so a test reaches it (tests/water_cover_area_test.cpp). Every count is bounded (a level is outside input): past a cap nothing is shared out, and
// the caller keeps the water under the sky as it was.

#ifndef WATER_COVER_AREA_H
#define WATER_COVER_AREA_H

#include <math.h>
#include <stdint.h>

#include <array>
#include <unordered_map>
#include <vector>

#include "flood_snow_view.h"
#include "snow_area.h"

namespace WaterCover
{
	static const float kSameGround = 600.0f;       // mm (the ground builder's own figure for "this floor is this cell's ground", MakeSnowCellFloors): a cell's second ground is on a floor when the floor's plane at the cell's middle is this near it
	static const float kFootHeight = 1.0e9f;       // mm: the height given to a line where the meshes meet, past any wall's (so it is always left out of the outline)
	static const float kOnOneLine = 0.5f;          // mm: two edges are on one line when each end of one lies this near the other's line
	static const float kTouching = 1.0f;           // mm: and they are one stretch when they overlap or lie this near end to end
	static const int kMostCellsAPiece = 4096;      // the cells one covered piece may lie in (64 m by 64 m): past it nothing is shared out
	static const int kMostEdgesACell = 512;        // the edges of sheet 1's parts of one floor in one cell, before they are made into stretches: past it nothing is shared out (a real cell under a deck has tens)
	static const long long kMostJoinTries = 1LL << 24;   // pairs of edges tried against each other while the stretches are made, for the whole level: past it nothing is shared out (the load's time is bounded, not only its memory)
	static const long long kMostOpenScan = 1LL << 24;    // cells looked at under the wide open pieces' boxes, for the whole level: past it the rest of them stay whole in sheet 0 (the load's time is bounded)

	struct Split
	{
		FloodSnow::SnowCutArea sheet0, sheet1;   // the two areas, each fitting the same floors as the cut they came from
		long long parts0 = 0, parts1 = 0;        // parts of covered pieces given to each sheet
		long long partsNone = 0;                 // and given to neither: no sheet holds water for their floor in their cell or beside it
		long long partsOver = 0;                 // of sheet 1's parts: those standing over their cell's second ground (another floor's, under them), laid from the cells beside them
		long long floorsLeftOut = 0;             // floors the caller named to be left out whole (a ceiling's back): nothing of them is laid
		long long narrowOpen = 0;                // open pieces narrower than a cell, shared out by their cells as covered pieces are (their parts are counted with those)
		long long wideOpenCut = 0;               // wide open pieces cut along the sides of cells whose second ground is on their floor
		long long openParts1 = 0;                // and their parts given to sheet 1 (the rest of each stays in sheet 0)
		long long wideOpenWhole = 0;             // wide open pieces with such cells that stayed whole in sheet 0 all the same: past the scan's bound, or too many cells for a piece
		long long uncutFloorsCut = 0;            // of the wide open pieces cut: whole floors no cover lies over (they had no piece in the cut; now cut floors of sheet 0)
		long long lines = 0;                     // the stretches where the meshes meet, handed to both areas
		size_t firstLine = 0;                    // where they start in each area's walls (the cut's own wall feet come before them, the same number in both)
		std::vector<int32_t> floor1;             // per cell: the floor its second ground lies on (the first floor a part of which went to sheet 1 by that ground), or -1.
		                                         // THE SECOND SHEET'S OWN "floor of the cell": the map's own names the floor under the SKY (the roof), and the ground's
		                                         // builder reads a corner's hold (how much may stand on its slope) from the cell's floor: built with the map's, a flat
		                                         // floor under a steep roof took the roof's hold and its film was laid flat on the floor as on a slope
	};

	// The part of convex piece p on the side of the line nx * x + nz * z = level where that sum is at least the level (keepAbove) or at most it; n of 0 when none
	inline FloodSnow::SnowPoly KeepSide(const FloodSnow::SnowPoly &p, float nx, float nz, float level, bool keepAbove)
	{
		FloodSnow::SnowPoly below = {}, above = {};

		if (FloodSnow::CutPoly(p, nx, nz, level, &below, &above))
		{
			return keepAbove ? above : below;
		}

		// the line does not cross it: it lies wholly on one side
		float all = 0.0f;

		for (int k = 0; k < p.n; k++)
		{
			all += nx * p.x[k] + nz * p.z[k] - level;
		}

		FloodSnow::SnowPoly none = {};
		return ((all >= 0.0f) == keepAbove) ? p : none;
	}

	// Whether segment b lies on segment a's line and touches or overlaps it; then a is grown to hold both
	inline bool JoinOnOneLine(float a[4], const float b[4])
	{
		const float dx = a[2] - a[0], dz = a[3] - a[1];
		const float length = sqrtf(dx * dx + dz * dz);

		if (!(length > 0.0f))
		{
			return false;
		}

		const float ux = dx / length, uz = dz / length;
		const float off0 = -uz * (b[0] - a[0]) + ux * (b[1] - a[1]), off1 = -uz * (b[2] - a[0]) + ux * (b[3] - a[1]);

		if (fabsf(off0) > kOnOneLine || fabsf(off1) > kOnOneLine)
		{
			return false;
		}

		const float t0 = ux * (b[0] - a[0]) + uz * (b[1] - a[1]), t1 = ux * (b[2] - a[0]) + uz * (b[3] - a[1]);
		const float low = t0 < t1 ? t0 : t1, high = t0 < t1 ? t1 : t0;

		if (low > length + kTouching || high < -kTouching)
		{
			return false;
		}

		const float from = low < 0.0f ? low : 0.0f, to = high > length ? high : length;
		const float ax = a[0], az = a[1];

		a[0] = ax + ux * from;
		a[1] = az + uz * from;
		a[2] = ax + ux * to;
		a[3] = az + uz * to;
		return true;
	}

	// Shares the cut out (the top of this file says how). cut must be the exact cut of these floors WITH its covered pieces (snow_area.h Build, withCovered). The map: cellsX by
	// cellsZ cells of side cell (mm) from (originX, originZ); under[c] 1 where cell c has a second ground, underY[c] its height (mm, y down); open[c] 1 where cell c
	// has a ground under the sky, and floorOf[c] that ground's floor (its place in floors; any other number: not known, and no part is laid on it). False,
	// and *out left empty, when the cut is not that, the map is no map, or a cap is passed. leftOut: null, or for each floor 1 where nothing of it is to be laid
	// (A FLOOR THAT IS LEFT OUT WHOLE, at the top)
	inline bool SplitByCells(const FloodSnowFloorView *floors, int floorCount, const FloodSnow::SnowCutArea &cut, int cellsX, int cellsZ, float originX, float originZ, float cell,
	                         const uint8_t *under, const int32_t *underY, const uint8_t *open, const int32_t *floorOf, Split *out, const uint8_t *leftOut = nullptr)
	{
		*out = Split();

		if (!floors || !under || !underY || !open || !floorOf || floorCount < 1 || !FloodSnow::CutIsExact(&cut, floorCount) || cut.coveredStart.size() != (size_t)floorCount + 1
			|| (size_t)cut.coveredStart.back() != cut.covered.size() || (size_t)cut.start.back() != cut.pieces.size()
			|| cellsX < 1 || cellsZ < 1 || cellsX > kFloodSnowMostCellsAside || cellsZ > kFloodSnowMostCellsAside || !(cell >= 100.0f) || !(cell <= 10000.0f))
		{
			return false;
		}

		FloodSnow::SnowCutArea &s0 = out->sheet0, &s1 = out->sheet1;
		std::vector<FloodSnow::SnowWallFoot> lines;

		s0.start.assign((size_t)floorCount + 1, 0);
		s1.start.assign((size_t)floorCount + 1, 0);
		out->floor1.assign((size_t)cellsX * (size_t)cellsZ, -1);
		s0.cut = cut.cut;
		s1.cut.assign((size_t)floorCount, 1);   // every floor is cut in sheet 1's area: one with no part there lays nothing
		// (neither area is given the cut's cover edges: the builder takes those as rims to shape a shoulder beside, and for water a cover's line is no end of the
		// ground: with the covered parts laid it lies inside a mesh or along a stretch below)
		long long joinTries = 0, openScan = 0;
		s0.walls = cut.walls;
		s1.walls = cut.walls;

		// whether cell (cx, cz)'s ground under the sky is on floor f: the cell is open, its floor is one of the list, and that floor's plane at the cell's middle lies
		// within kSameGround of f's there (a number that is no floor of the list: not known, so no)
		auto skyIsOn = [&](const FloodSnowFloorView &f, int cx, int cz)
		{
			const size_t c = (size_t)cz * (size_t)cellsX + (size_t)cx;
			const int32_t skyFloor = floorOf[c];

			if (open[c] == 0 || skyFloor < 0 || skyFloor >= floorCount)
			{
				return false;
			}

			const float x = originX + ((float)cx + 0.5f) * cell, z = originZ + ((float)cz + 0.5f) * cell;
			return fabsf(FloodSnow::FloorPlaneY(f, x, z) - FloodSnow::FloorPlaneY(floors[skyFloor], x, z)) <= kSameGround;
		};
		static const int kBesideX[8] = { -1, 0, 1, -1, 1, -1, 0, 1 }, kBesideZ[8] = { -1, -1, -1, 0, 0, 1, 1, 1 };

		// a part, held to a piece's most corners: one with more is two (a convex piece split along a line between two of its corners is two convex pieces)
		auto keep = [](std::vector<FloodSnow::SnowPoly> *into, const FloodSnow::SnowPoly &part)
		{
			if (part.n <= SnowArea::kMostCorners)
			{
				into->push_back(part);
				return;
			}

			FloodSnow::SnowPoly first = {}, second = {};

			first.n = SnowArea::kMostCorners;

			for (int k = 0; k < first.n; k++)
			{
				first.x[k] = part.x[k];
				first.z[k] = part.z[k];
			}

			second.x[0] = part.x[0];
			second.z[0] = part.z[0];
			second.n = 1;

			for (int k = SnowArea::kMostCorners - 1; k < part.n && second.n < SnowArea::kMostCorners; k++)
			{
				second.x[second.n] = part.x[k];
				second.z[second.n] = part.z[k];
				second.n++;
			}

			into->push_back(first);
			into->push_back(second);
		};

		for (int i = 0; i < floorCount; i++)
		{
			s0.start[(size_t)i] = (int)s0.pieces.size();
			s1.start[(size_t)i] = (int)s1.pieces.size();

			if (leftOut && leftOut[i] != 0)
			{
				// marked as cut, with no piece: the builder lays a cut floor from its pieces alone, so nothing of it (an uncut floor would be laid whole)
				if ((size_t)i < s0.cut.size())
				{
					s0.cut[(size_t)i] = 1;
				}

				out->floorsLeftOut++;
				continue;
			}

			// the pieces to share out by their cells: the covered ones, the open ones narrower than a cell, and of a WIDE open one (wide) only what lies in the
			// cells cx0 to cx1 by cz0 to cz1, of which only the parts on a second ground are taken from the sky (the top of this file says why)
			struct Shared
			{
				const FloodSnow::SnowPoly *piece;
				bool wide;
				int cx0, cx1, cz0, cz1;
			};
			std::vector<Shared> toShare;
			const FloodSnowFloorView &f = floors[i];

			// a floor no cover lies over: its own outline, as its one open piece (the top of this file); a floor of more corners than a piece may have is left as it is
			FloodSnow::SnowPoly wholeFloor = {};
			const bool uncut = (size_t)i < cut.cut.size() && cut.cut[(size_t)i] == 0 && cut.start[(size_t)i] == cut.start[(size_t)i + 1] && f.corners >= 3 && f.corners <= SnowArea::kMostCorners
				&& f.corners <= kFloodSnowMostCorners;

			for (int k = 0; uncut && k < f.corners; k++)
			{
				wholeFloor.x[k] = (float)f.x[k];
				wholeFloor.z[k] = (float)f.z[k];
				wholeFloor.n = k + 1;
			}

			for (int p = cut.start[(size_t)i]; p < cut.start[(size_t)i + 1] + (uncut ? 1 : 0); p++)
			{
				const FloodSnow::SnowPoly &open = uncut ? wholeFloor : cut.pieces[(size_t)p];
				bool narrow = false, wide = false;
				int ax0 = cellsX, ax1 = -1, az0 = cellsZ, az1 = -1;   // the cells of a wide piece's box whose second ground is on its floor

				if (open.n >= 3 && open.n <= SnowArea::kMostCorners)
				{
					float lowX = open.x[0], highX = open.x[0], lowZ = open.z[0], highZ = open.z[0];

					for (int k = 1; k < open.n; k++)
					{
						lowX = fminf(lowX, open.x[k]);
						highX = fmaxf(highX, open.x[k]);
						lowZ = fminf(lowZ, open.z[k]);
						highZ = fmaxf(highZ, open.z[k]);
					}

					narrow = !uncut && (highX - lowX < cell || highZ - lowZ < cell);   // (an uncut floor is asked only the wide rule: it is the sky's own)

					const int bx0 = (int)fmaxf(0.0f, floorf((lowX - originX) / cell)), bx1 = (int)fminf((float)(cellsX - 1), floorf((highX - originX) / cell));
					const int bz0 = (int)fmaxf(0.0f, floorf((lowZ - originZ) / cell)), bz1 = (int)fminf((float)(cellsZ - 1), floorf((highZ - originZ) / cell));

					if (!narrow && bx1 >= bx0 && bz1 >= bz0 && openScan <= kMostOpenScan)
					{
						openScan += (long long)(bx1 - bx0 + 1) * (long long)(bz1 - bz0 + 1);

						for (int cz = bz0; cz <= bz1 && openScan <= kMostOpenScan; cz++)
						{
							for (int cx = bx0; cx <= bx1; cx++)
							{
								const size_t c = (size_t)cz * (size_t)cellsX + (size_t)cx;

								if (under[c] != 0 && fabsf(FloodSnow::FloorPlaneY(f, originX + ((float)cx + 0.5f) * cell, originZ + ((float)cz + 0.5f) * cell) - (float)underY[c]) <= kSameGround)
								{
									ax0 = cx < ax0 ? cx : ax0;
									ax1 = cx > ax1 ? cx : ax1;
									az0 = cz < az0 ? cz : az0;
									az1 = cz > az1 ? cz : az1;
								}
							}
						}

						wide = ax1 >= ax0 && az1 >= az0 && openScan <= kMostOpenScan && (long long)(ax1 - ax0 + 1) * (long long)(az1 - az0 + 1) <= (long long)kMostCellsAPiece;
						out->wideOpenWhole += (ax1 >= ax0 && az1 >= az0 && !wide) ? 1 : 0;
					}
				}

				if (narrow)
				{
					const Shared whole = { &open, false, 0, 0, 0, 0 };
					toShare.push_back(whole);
					out->narrowOpen++;
				}
				else if (wide)
				{
					// what lies outside those cells stays the sky's, in up to four parts; what lies in them is asked cell by cell below
					const float x0a = originX + (float)ax0 * cell, x1a = originX + (float)(ax1 + 1) * cell, z0a = originZ + (float)az0 * cell, z1a = originZ + (float)(az1 + 1) * cell;
					FloodSnow::SnowPoly middle = KeepSide(open, 1.0f, 0.0f, x0a, true);

					middle = middle.n >= 3 ? KeepSide(middle, 1.0f, 0.0f, x1a, false) : middle;

					const FloodSnow::SnowPoly none = {};
					const FloodSnow::SnowPoly outside[4] = { KeepSide(open, 1.0f, 0.0f, x0a, false), KeepSide(open, 1.0f, 0.0f, x1a, true),
						middle.n >= 3 ? KeepSide(middle, 0.0f, 1.0f, z0a, false) : none, middle.n >= 3 ? KeepSide(middle, 0.0f, 1.0f, z1a, true) : none };

					for (const FloodSnow::SnowPoly &part : outside)
					{
						if (part.n >= 3 && fabsf(SnowArea::AreaOf(part)) >= SnowArea::kLeastArea)
						{
							keep(&s0.pieces, part);
						}
					}

					const Shared inThose = { &open, true, ax0, ax1, az0, az1 };
					toShare.push_back(inThose);
					out->wideOpenCut++;

					if (uncut)
					{
						s0.cut[(size_t)i] = 1;   // from here it is laid from its parts, not whole
						out->uncutFloorsCut++;
					}
				}
				else if (!uncut)
				{
					s0.pieces.push_back(open);   // a wide open piece with no such cell, as it is (an uncut floor has no piece and gets none: laid whole)
				}
			}

			for (int p = cut.coveredStart[(size_t)i]; p < cut.coveredStart[(size_t)i + 1]; p++)
			{
				const Shared covered = { &cut.covered[(size_t)p], false, 0, 0, 0, 0 };
				toShare.push_back(covered);
			}

			std::unordered_map<size_t, std::vector<std::array<float, 4> > > edgesByCell;   // this floor's sheet 1 parts' edges, by the cell they lie in

			for (const Shared &shared : toShare)
			{
				const FloodSnow::SnowPoly &piece = *shared.piece;

				if (piece.n < 3 || piece.n > SnowArea::kMostCorners)
				{
					continue;
				}

				float lowX = piece.x[0], highX = piece.x[0], lowZ = piece.z[0], highZ = piece.z[0];

				for (int k = 1; k < piece.n; k++)
				{
					lowX = fminf(lowX, piece.x[k]);
					highX = fmaxf(highX, piece.x[k]);
					lowZ = fminf(lowZ, piece.z[k]);
					highZ = fmaxf(highZ, piece.z[k]);
				}

				// (a piece off the map lies in no cell: it stays out of both)
				const int cx0 = shared.wide ? shared.cx0 : (int)fmaxf(0.0f, floorf((lowX - originX) / cell)), cx1 = shared.wide ? shared.cx1 : (int)fminf((float)(cellsX - 1), floorf((highX - originX) / cell));
				const int cz0 = shared.wide ? shared.cz0 : (int)fmaxf(0.0f, floorf((lowZ - originZ) / cell)), cz1 = shared.wide ? shared.cz1 : (int)fminf((float)(cellsZ - 1), floorf((highZ - originZ) / cell));

				if (cx1 < cx0 || cz1 < cz0)
				{
					continue;
				}

				if ((long long)(cx1 - cx0 + 1) * (long long)(cz1 - cz0 + 1) > (long long)kMostCellsAPiece)
				{
					*out = Split();
					return false;
				}

				for (int cz = cz0; cz <= cz1; cz++)
				{
					for (int cx = cx0; cx <= cx1; cx++)
					{
						const float x0 = originX + (float)cx * cell, z0 = originZ + (float)cz * cell;
						FloodSnow::SnowPoly part = KeepSide(piece, 1.0f, 0.0f, x0, true);

						part = part.n >= 3 ? KeepSide(part, 1.0f, 0.0f, x0 + cell, false) : part;
						part = part.n >= 3 ? KeepSide(part, 0.0f, 1.0f, z0, true) : part;
						part = part.n >= 3 ? KeepSide(part, 0.0f, 1.0f, z0 + cell, false) : part;

						if (part.n < 3 || fabsf(SnowArea::AreaOf(part)) < SnowArea::kLeastArea)
						{
							continue;
						}

						const size_t c = (size_t)cz * (size_t)cellsX + (size_t)cx;
						const float middleX = x0 + 0.5f * cell, middleZ = z0 + 0.5f * cell;
						const float ownY = FloodSnow::FloorPlaneY(f, middleX, middleZ);
						const bool onSecond = under[c] != 0 && fabsf(ownY - (float)underY[c]) <= kSameGround;

						bool toSecond = onSecond;

						if (shared.wide && !onSecond)
						{
							keep(&s0.pieces, part);   // a wide open piece's part on no second ground: the sky's own, as it was
							continue;
						}

						if (!onSecond && !skyIsOn(f, cx, cz))
						{
							// neither of its cell's grounds is its floor: a sheet whose ground in this cell is another's is never its sheet; one with no ground here is,
							// when a cell beside this one has its floor for that sheet's ground
							bool besideOnSecond = false, besideUnderSky = false;

							for (int k = 0; k < 8; k++)
							{
								const int nx = cx + kBesideX[k], nz = cz + kBesideZ[k];

								if (nx < 0 || nz < 0 || nx >= cellsX || nz >= cellsZ)
								{
									continue;
								}

								const size_t n = (size_t)nz * (size_t)cellsX + (size_t)nx;
								const float besideY = FloodSnow::FloorPlaneY(f, originX + ((float)nx + 0.5f) * cell, originZ + ((float)nz + 0.5f) * cell);

								besideOnSecond = besideOnSecond || (under[n] != 0 && fabsf(besideY - (float)underY[n]) <= kSameGround);
								besideUnderSky = besideUnderSky || skyIsOn(f, nx, nz);
							}

							if (under[c] == 0 && besideOnSecond)
							{
								toSecond = true;
							}
							else if (under[c] != 0 && besideOnSecond && ownY < (float)underY[c] - kSameGround)
							{
								// its cell's second ground is another floor's and lies UNDER it (y grows down): rule 3's second half, at the top of this file
								toSecond = true;
								out->partsOver++;
							}
							else if (!(open[c] == 0 && besideUnderSky))
							{
								out->partsNone++;
								continue;
							}
						}

						if (!toSecond)
						{
							keep(&s0.pieces, part);
							out->parts0++;
							continue;
						}

						if (onSecond && out->floor1[c] < 0)
						{
							out->floor1[c] = (int32_t)i;
						}

						const size_t firstOfCell = s1.pieces.size();

						keep(&s1.pieces, part);
						out->parts1 += shared.wide ? 0 : 1;
						out->openParts1 += shared.wide ? 1 : 0;

						// this part's edges, listed for its cell (made into stretches when the floor is done)
						std::vector<std::array<float, 4> > &listed = edgesByCell[c];

						for (size_t made = firstOfCell; made < s1.pieces.size(); made++)
						{
							const FloodSnow::SnowPoly &q = s1.pieces[made];

							for (int k = 0; k < q.n; k++)
							{
								const int j = (k + 1) % q.n;
								const std::array<float, 4> edge = { q.x[k], q.z[k], q.x[j], q.z[j] };
								listed.push_back(edge);
							}
						}

						if ((int)listed.size() > kMostEdgesACell)
						{
							*out = Split();
							return false;
						}
					}
				}

				if ((int)s0.pieces.size() > SnowArea::kMostPieces || (int)s1.pieces.size() > SnowArea::kMostPieces)
				{
					*out = Split();
					return false;
				}
			}

			// THE STRETCHES: in each cell, edges on one line that touch are made one, again and again until none joins another (two stretches can come to touch only
			// once a third has grown between them)
			for (std::pair<const size_t, std::vector<std::array<float, 4> > > &inCell : edgesByCell)
			{
				std::vector<std::array<float, 4> > &edges = inCell.second;
				bool joinedOne = true;

				while (joinedOne)
				{
					joinedOne = false;

					for (size_t a = 0; a < edges.size(); a++)
					{
						for (size_t b = a + 1; b < edges.size();)
						{
							if (++joinTries > kMostJoinTries)
							{
								*out = Split();
								return false;
							}

							if (JoinOnOneLine(edges[a].data(), edges[b].data()))
							{
								edges[b] = edges.back();
								edges.pop_back();
								joinedOne = true;
							}
							else
							{
								b++;
							}
						}
					}
				}

				for (std::array<float, 4> const &e : edges)
				{
					FloodSnow::SnowWallFoot w = { e[0], e[1], e[2], e[3], i, kFootHeight };
					lines.push_back(w);
				}

				if ((int)lines.size() > SnowArea::kMostEdges)
				{
					*out = Split();
					return false;
				}
			}
		}

		s0.start[(size_t)floorCount] = (int)s0.pieces.size();
		s1.start[(size_t)floorCount] = (int)s1.pieces.size();

		out->firstLine = s0.walls.size();
		s0.walls.insert(s0.walls.end(), lines.begin(), lines.end());
		s1.walls.insert(s1.walls.end(), lines.begin(), lines.end());
		out->lines = (long long)lines.size();
		return true;
	}

	// SplitBySheets: THE SAME RULES, ASKED OF ANY NUMBER OF SHEETS (1 to kMostSheetsSplit). The water's sheets are to become one a floor (water_floor_sheets.h): a cell can have a
	// ground on each, and the ground under the sky lies on several of them (the yard on one, the roof over a room on another). SplitByCells asked "is this floor the cell's ground
	// under the sky, or its second ground"; this asks it of a list of sheets. GIVEN: the same floors and cut; the sheets; has[s * cells + c] 1 where cell c has a ground on sheet s
	// and y[s * cells + c] its real y (mm; a number that is none: the ground is there but is no floor's plane, so no part lies on it); sky[c] the sheet of the cell's first face
	// under the sky, or -1 (a number outside 0 to sheets - 1 is -1); linesOf: a bit for each sheet whose lines are wanted; leftOut as in SplitByCells.
	// A PART OF A FLOOR CLIPPED TO A CELL goes, asked in this order:
	//   1. to the sheet whose ground in that cell lies on the floor's own plane (kSameGround: today's rules 1 and 2). If two sheets' grounds both do, the nearer; if they are as near, the later;
	//   2. else to the sheet of a cell beside it (the eight round it) whose ground lies on that plane, when that sheet has no ground in this cell, or has one UNDER the part and is not
	//      the cell's first face's sheet (today's rule 3 with its "partsOver", and rule 4). If several sheets do, the later (today's second sheet before the sky's);
	//   3. else to none, counted (today's rule 5).
	// A WIDE OPEN PIECE is the first face's own, but for its parts in cells where a sheet other than the cell's first face's has its ground on the piece's floor, which go to that sheet,
	// as SplitByCells has it. The rest of it stays where it lay: in each cell on the sheet of the cell's first face (sky[c]) when it has one, else on the sheet the piece's own parts
	// found their first faces on (the first part whose cell's first face lies on its floor), else on sheet 0; each counted (defaultBySky, defaultByPiece, defaultSheet0). With two sheets
	// and sky[c] 0 where the cell has a ground under the sky, that is sheet 0 as before.
	// THE LINES, a sheet at a time: for each sheet in linesOf, every edge of every part laid on it by the rules above (the edges between two parts of one sheet and a floor's real end
	// included, as SplitByCells has them), made into stretches within each cell exactly as it does and given as feet of kFootHeight. Which sheet's lines a drawing reads, and to which
	// area they are handed, is the drawing's to say: the areas' walls are the cut's own. (A wide open piece's parts outside its cells, and a floor left whole, are not parts laid by
	// cells and have no lines.) With two sheets and linesOf 2, sheet 1's lines are SplitByCells' lines, stretch for stretch (tests/water_cover_area_test.cpp holds the two together).
	static const int kMostSheetsSplit = 8;   // ours: the most sheets (water_tall.h kAvPxTallMostSheets, the tall picture's)

	struct SheetsSplit
	{
		std::vector<FloodSnow::SnowCutArea> area;                  // one cut area a sheet, each fitting the same floors as the cut they came from. Sheet 0's keeps the cut's own flags (a floor no cover lies
		                                                           // over is laid whole there unless a rule cuts it); the others are laid from their pieces alone
		std::vector<long long> parts, partsOver, openParts;        // per sheet: parts of covered (and narrow open) pieces given to it; of those, standing over their cell's ground on it; parts of wide open pieces given to it by its ground
		std::vector<std::vector<int32_t> > floorOf;                // per sheet, per cell: the floor its ground lies on (the first floor a part of which went to that sheet by that ground), or -1
		std::vector<std::vector<FloodSnow::SnowWallFoot> > lines;  // per sheet: the stretches where its parts end (empty when the sheet is not in linesOf)
		long long partsNone = 0;                                   // parts given to no sheet
		long long floorsLeftOut = 0, narrowOpen = 0, wideOpenCut = 0, wideOpenWhole = 0, uncutFloorsCut = 0;   // as in Split
		long long uncutFloorsMoved = 0;                          // floors no cover lies over, laid whole by sheet 0 before, whose first faces are on another sheet: laid from their outline on that sheet
		long long defaultBySky = 0, defaultByPiece = 0, defaultSheet0 = 0;   // wide open parts that stayed where they lay: on their cell's first face's sheet, on the piece's own, on sheet 0
		size_t firstLine = 0;                                      // where the lines would start in a walls list of the cut's: the cut's own walls come first
	};

	inline bool SplitBySheets(const FloodSnowFloorView *floors, int floorCount, const FloodSnow::SnowCutArea &cut, int cellsX, int cellsZ, float originX, float originZ, float cell,
	                          int sheets, const uint8_t *has, const float *y, const int32_t *sky, unsigned linesOf, SheetsSplit *out, const uint8_t *leftOut = nullptr)
	{
		*out = SheetsSplit();

		if (!floors || !has || !y || !sky || floorCount < 1 || sheets < 1 || sheets > kMostSheetsSplit || !FloodSnow::CutIsExact(&cut, floorCount) || cut.coveredStart.size() != (size_t)floorCount + 1
			|| (size_t)cut.coveredStart.back() != cut.covered.size() || (size_t)cut.start.back() != cut.pieces.size()
			|| cellsX < 1 || cellsZ < 1 || cellsX > kFloodSnowMostCellsAside || cellsZ > kFloodSnowMostCellsAside || !(cell >= 100.0f) || !(cell <= 10000.0f))
		{
			return false;
		}

		const size_t cells = (size_t)cellsX * (size_t)cellsZ;

		out->area.assign((size_t)sheets, FloodSnow::SnowCutArea());
		out->parts.assign((size_t)sheets, 0);
		out->partsOver.assign((size_t)sheets, 0);
		out->openParts.assign((size_t)sheets, 0);
		out->floorOf.assign((size_t)sheets, std::vector<int32_t>(cells, -1));
		out->lines.assign((size_t)sheets, std::vector<FloodSnow::SnowWallFoot>());

		for (int s = 0; s < sheets; s++)
		{
			out->area[(size_t)s].start.assign((size_t)floorCount + 1, 0);
			out->area[(size_t)s].cut = s == 0 ? cut.cut : std::vector<uint8_t>((size_t)floorCount, 1);   // (every other sheet lays from pieces: one with no part there lays nothing)
			out->area[(size_t)s].walls = cut.walls;
		}

		long long joinTries = 0, openScan = 0;

		auto hasGround = [&](int s, size_t c) { return has[(size_t)s * cells + c] != 0; };
		auto groundY = [&](int s, size_t c) { return y[(size_t)s * cells + c]; };
		auto skyOf = [&](size_t c) { return (sky[c] >= 0 && sky[c] < sheets) ? (int)sky[c] : -1; };
		// whether a floor's plane at a place lies within kSameGround of sheet s's ground in cell c (a ground that is no number: it does not)
		auto onGround = [&](int s, size_t c, float planeY) { return hasGround(s, c) && fabsf(planeY - groundY(s, c)) <= kSameGround; };
		static const int kBesideX[8] = { -1, 0, 1, -1, 1, -1, 0, 1 }, kBesideZ[8] = { -1, -1, -1, 0, 0, 1, 1, 1 };

		auto keep = [](std::vector<FloodSnow::SnowPoly> *into, const FloodSnow::SnowPoly &part)
		{
			if (part.n <= SnowArea::kMostCorners)
			{
				into->push_back(part);
				return;
			}

			FloodSnow::SnowPoly first = {}, second = {};

			first.n = SnowArea::kMostCorners;

			for (int k = 0; k < first.n; k++)
			{
				first.x[k] = part.x[k];
				first.z[k] = part.z[k];
			}

			second.x[0] = part.x[0];
			second.z[0] = part.z[0];
			second.n = 1;

			for (int k = SnowArea::kMostCorners - 1; k < part.n && second.n < SnowArea::kMostCorners; k++)
			{
				second.x[second.n] = part.x[k];
				second.z[second.n] = part.z[k];
				second.n++;
			}

			into->push_back(first);
			into->push_back(second);
		};

		// a piece's part in cell (cx, cz): the piece cut to the cell's four sides
		auto partInCell = [&](const FloodSnow::SnowPoly &piece, int cx, int cz)
		{
			const float x0 = originX + (float)cx * cell, z0 = originZ + (float)cz * cell;
			FloodSnow::SnowPoly part = KeepSide(piece, 1.0f, 0.0f, x0, true);

			part = part.n >= 3 ? KeepSide(part, 1.0f, 0.0f, x0 + cell, false) : part;
			part = part.n >= 3 ? KeepSide(part, 0.0f, 1.0f, z0, true) : part;
			part = part.n >= 3 ? KeepSide(part, 0.0f, 1.0f, z0 + cell, false) : part;
			return part;
		};

		for (int i = 0; i < floorCount; i++)
		{
			for (int s = 0; s < sheets; s++)
			{
				out->area[(size_t)s].start[(size_t)i] = (int)out->area[(size_t)s].pieces.size();
			}

			if (leftOut && leftOut[i] != 0)
			{
				// marked as cut, with no piece: the builder lays a cut floor from its pieces alone, so nothing of it
				if ((size_t)i < out->area[0].cut.size())
				{
					out->area[0].cut[(size_t)i] = 1;
				}

				out->floorsLeftOut++;
				continue;
			}

			struct Shared
			{
				const FloodSnow::SnowPoly *piece;
				bool wide;
				int cx0, cx1, cz0, cz1;
				int own;   // a wide piece's own sheet: the first face's sheet of the first of its parts whose cell's first face lies on its floor, or -1
			};
			std::vector<Shared> toShare;
			const FloodSnowFloorView &f = floors[i];

			FloodSnow::SnowPoly wholeFloor = {};
			const bool uncut = (size_t)i < cut.cut.size() && cut.cut[(size_t)i] == 0 && cut.start[(size_t)i] == cut.start[(size_t)i + 1] && f.corners >= 3 && f.corners <= SnowArea::kMostCorners
				&& f.corners <= kFloodSnowMostCorners;

			for (int k = 0; uncut && k < f.corners; k++)
			{
				wholeFloor.x[k] = (float)f.x[k];
				wholeFloor.z[k] = (float)f.z[k];
				wholeFloor.n = k + 1;
			}

			// where a part of the open piece that is no cell's lies when no rule gives it a sheet: on sheet 0, or the piece's own (counted)
			auto defaultOfPiece = [&](int own)
			{
				if (own >= 0)
				{
					out->defaultByPiece++;
					return own;
				}

				out->defaultSheet0++;
				return 0;
			};

			for (int p = cut.start[(size_t)i]; p < cut.start[(size_t)i + 1] + (uncut ? 1 : 0); p++)
			{
				const FloodSnow::SnowPoly &open = uncut ? wholeFloor : cut.pieces[(size_t)p];
				bool narrow = false, wide = false;
				int ax0 = cellsX, ax1 = -1, az0 = cellsZ, az1 = -1;   // the cells of a wide piece's box where a sheet other than the cell's first face's has its ground on its floor
				int bx0 = 0, bx1 = -1, bz0 = 0, bz1 = -1;

				if (open.n >= 3 && open.n <= SnowArea::kMostCorners)
				{
					float lowX = open.x[0], highX = open.x[0], lowZ = open.z[0], highZ = open.z[0];

					for (int k = 1; k < open.n; k++)
					{
						lowX = fminf(lowX, open.x[k]);
						highX = fmaxf(highX, open.x[k]);
						lowZ = fminf(lowZ, open.z[k]);
						highZ = fmaxf(highZ, open.z[k]);
					}

					narrow = !uncut && (highX - lowX < cell || highZ - lowZ < cell);

					bx0 = (int)fmaxf(0.0f, floorf((lowX - originX) / cell));
					bx1 = (int)fminf((float)(cellsX - 1), floorf((highX - originX) / cell));
					bz0 = (int)fmaxf(0.0f, floorf((lowZ - originZ) / cell));
					bz1 = (int)fminf((float)(cellsZ - 1), floorf((highZ - originZ) / cell));

					if (!narrow && bx1 >= bx0 && bz1 >= bz0 && openScan <= kMostOpenScan)
					{
						openScan += (long long)(bx1 - bx0 + 1) * (long long)(bz1 - bz0 + 1);

						for (int cz = bz0; cz <= bz1 && openScan <= kMostOpenScan; cz++)
						{
							for (int cx = bx0; cx <= bx1; cx++)
							{
								const size_t c = (size_t)cz * (size_t)cellsX + (size_t)cx;
								const float planeY = FloodSnow::FloorPlaneY(f, originX + ((float)cx + 0.5f) * cell, originZ + ((float)cz + 0.5f) * cell);
								bool other = false;

								for (int s = 0; s < sheets && !other; s++)
								{
									other = s != skyOf(c) && onGround(s, c, planeY);
								}

								if (other)
								{
									ax0 = cx < ax0 ? cx : ax0;
									ax1 = cx > ax1 ? cx : ax1;
									az0 = cz < az0 ? cz : az0;
									az1 = cz > az1 ? cz : az1;
								}
							}
						}

						wide = ax1 >= ax0 && az1 >= az0 && openScan <= kMostOpenScan && (long long)(ax1 - ax0 + 1) * (long long)(az1 - az0 + 1) <= (long long)kMostCellsAPiece;
						out->wideOpenWhole += (ax1 >= ax0 && az1 >= az0 && !wide) ? 1 : 0;
					}
				}

				// THE SHEET THE PIECE LIES ON, asked only when a rule leaves a part of it as it lies: the first of its parts (in cells' order) whose cell's first face lies on its floor says it.
				// Its cells count against the same bound as the scan above
				bool ownDone = false;
				int own = -1;
				auto ownOf = [&]()
				{
					if (ownDone)
					{
						return own;
					}

					ownDone = true;

					if (narrow || bx1 < bx0 || bz1 < bz0 || (long long)(bx1 - bx0 + 1) * (long long)(bz1 - bz0 + 1) > (long long)kMostCellsAPiece || openScan > kMostOpenScan)
					{
						return own;
					}

					openScan += (long long)(bx1 - bx0 + 1) * (long long)(bz1 - bz0 + 1);

					for (int cz = bz0; cz <= bz1 && own < 0; cz++)
					{
						for (int cx = bx0; cx <= bx1 && own < 0; cx++)
						{
							const size_t c = (size_t)cz * (size_t)cellsX + (size_t)cx;
							const int first = skyOf(c);

							if (first < 0 || !onGround(first, c, FloodSnow::FloorPlaneY(f, originX + ((float)cx + 0.5f) * cell, originZ + ((float)cz + 0.5f) * cell)))
							{
								continue;
							}

							const FloodSnow::SnowPoly part = partInCell(open, cx, cz);

							if (part.n >= 3 && fabsf(SnowArea::AreaOf(part)) >= SnowArea::kLeastArea)
							{
								own = first;
							}
						}
					}

					return own;
				};

				if (narrow)
				{
					const Shared whole = { &open, false, 0, 0, 0, 0, -1 };
					toShare.push_back(whole);
					out->narrowOpen++;
				}
				else if (wide)
				{
					const float x0a = originX + (float)ax0 * cell, x1a = originX + (float)(ax1 + 1) * cell, z0a = originZ + (float)az0 * cell, z1a = originZ + (float)(az1 + 1) * cell;
					FloodSnow::SnowPoly middle = KeepSide(open, 1.0f, 0.0f, x0a, true);

					middle = middle.n >= 3 ? KeepSide(middle, 1.0f, 0.0f, x1a, false) : middle;

					const FloodSnow::SnowPoly none = {};
					const FloodSnow::SnowPoly outside[4] = { KeepSide(open, 1.0f, 0.0f, x0a, false), KeepSide(open, 1.0f, 0.0f, x1a, true),
						middle.n >= 3 ? KeepSide(middle, 0.0f, 1.0f, z0a, false) : none, middle.n >= 3 ? KeepSide(middle, 0.0f, 1.0f, z1a, true) : none };

					for (const FloodSnow::SnowPoly &part : outside)
					{
						if (part.n >= 3 && fabsf(SnowArea::AreaOf(part)) >= SnowArea::kLeastArea)
						{
							keep(&out->area[(size_t)defaultOfPiece(ownOf())].pieces, part);
						}
					}

					const Shared inThose = { &open, true, ax0, ax1, az0, az1, ownOf() };
					toShare.push_back(inThose);
					out->wideOpenCut++;

					if (uncut)
					{
						out->area[0].cut[(size_t)i] = 1;   // from here it is laid from its parts, not whole
						out->uncutFloorsCut++;
					}
				}
					else if (!uncut)
				{
					const int where = defaultOfPiece(ownOf());
					out->area[(size_t)where].pieces.push_back(open);   // an open piece with no such cell, as it is, on the sheet it lies on
				}
				else if (ownOf() > 0)
				{
					// a floor no cover lies over, whose first faces are on another sheet than 0: sheet 0's area would lay it whole there. Laid from its outline on its own sheet instead
					out->area[0].cut[(size_t)i] = 1;
					keep(&out->area[(size_t)ownOf()].pieces, open);
					out->uncutFloorsMoved++;
				}
			}

			for (int p = cut.coveredStart[(size_t)i]; p < cut.coveredStart[(size_t)i + 1]; p++)
			{
				const Shared covered = { &cut.covered[(size_t)p], false, 0, 0, 0, 0, -1 };
				toShare.push_back(covered);
			}

			// this floor's parts' edges, by sheet and by the cell they lie in
			std::vector<std::unordered_map<size_t, std::vector<std::array<float, 4> > > > edgesByCell((size_t)sheets);

			for (const Shared &shared : toShare)
			{
				const FloodSnow::SnowPoly &piece = *shared.piece;

				if (piece.n < 3 || piece.n > SnowArea::kMostCorners)
				{
					continue;
				}

				float lowX = piece.x[0], highX = piece.x[0], lowZ = piece.z[0], highZ = piece.z[0];

				for (int k = 1; k < piece.n; k++)
				{
					lowX = fminf(lowX, piece.x[k]);
					highX = fmaxf(highX, piece.x[k]);
					lowZ = fminf(lowZ, piece.z[k]);
					highZ = fmaxf(highZ, piece.z[k]);
				}

				const int cx0 = shared.wide ? shared.cx0 : (int)fmaxf(0.0f, floorf((lowX - originX) / cell)), cx1 = shared.wide ? shared.cx1 : (int)fminf((float)(cellsX - 1), floorf((highX - originX) / cell));
				const int cz0 = shared.wide ? shared.cz0 : (int)fmaxf(0.0f, floorf((lowZ - originZ) / cell)), cz1 = shared.wide ? shared.cz1 : (int)fminf((float)(cellsZ - 1), floorf((highZ - originZ) / cell));

				if (cx1 < cx0 || cz1 < cz0)
				{
					continue;
				}

				if ((long long)(cx1 - cx0 + 1) * (long long)(cz1 - cz0 + 1) > (long long)kMostCellsAPiece)
				{
					*out = SheetsSplit();
					return false;
				}

				for (int cz = cz0; cz <= cz1; cz++)
				{
					for (int cx = cx0; cx <= cx1; cx++)
					{
						const FloodSnow::SnowPoly part = partInCell(piece, cx, cz);

						if (part.n < 3 || fabsf(SnowArea::AreaOf(part)) < SnowArea::kLeastArea)
						{
							continue;
						}

						const size_t c = (size_t)cz * (size_t)cellsX + (size_t)cx;
						const float x0 = originX + (float)cx * cell, z0 = originZ + (float)cz * cell;
						const float ownY = FloodSnow::FloorPlaneY(f, x0 + 0.5f * cell, z0 + 0.5f * cell);
						const int first = skyOf(c);

						// 1. the sheet whose ground in this cell lies on the floor's plane: the nearer, and the later if as near
						int direct = -1;
						float directGap = 0.0f;

						for (int s = 0; s < sheets; s++)
						{
							if ((!shared.wide || s != first) && onGround(s, c, ownY))
							{
								const float gap = fabsf(ownY - groundY(s, c));

								if (direct < 0 || gap <= directGap)
								{
									direct = s;
									directGap = gap;
								}
							}
						}

						int sheet = -1;
						bool over = false, byDefault = false;

						if (shared.wide)
						{
							// a wide open piece's part: on a ground of another sheet than the cell's first face's, that sheet's (cut along the cells' sides for it); else it stays where it lay
							if (direct >= 0 && direct != first)
							{
								sheet = direct;
							}
							else
							{
								byDefault = true;

								if (first >= 0)
								{
									sheet = first;
									out->defaultBySky++;
								}
								else
								{
									sheet = defaultOfPiece(shared.own);   // (a wide piece's parts on the first face's ground: it is not asked, the piece's own sheet answers where there is none)
								}
							}
						}
						else if (direct >= 0)
						{
							sheet = direct;
						}
						else
						{
							// 2. a sheet with no ground here (or one under this part, but never the first face's) and a cell beside it with its ground on the plane: the later sheet first
							for (int t = sheets - 1; t >= 0 && sheet < 0; t--)
							{
								const bool coverable = !hasGround(t, c) || (t != first && ownY < groundY(t, c) - kSameGround);

								if (!coverable)
								{
									continue;
								}

								for (int k = 0; k < 8 && sheet < 0; k++)
								{
									const int nx = cx + kBesideX[k], nz = cz + kBesideZ[k];

									if (nx < 0 || nz < 0 || nx >= cellsX || nz >= cellsZ)
									{
										continue;
									}

									const size_t n = (size_t)nz * (size_t)cellsX + (size_t)nx;

									if (onGround(t, n, FloodSnow::FloorPlaneY(f, originX + ((float)nx + 0.5f) * cell, originZ + ((float)nz + 0.5f) * cell)))
									{
										sheet = t;
										over = hasGround(t, c);
									}
								}
							}

							if (sheet < 0)
							{
								out->partsNone++;
								continue;
							}
						}

						if (!byDefault && direct >= 0 && sheet == direct && out->floorOf[(size_t)sheet][c] < 0)
						{
							out->floorOf[(size_t)sheet][c] = (int32_t)i;
						}

						const size_t firstOfCell = out->area[(size_t)sheet].pieces.size();

						keep(&out->area[(size_t)sheet].pieces, part);

						if (byDefault)
						{
							// (not counted among the parts the rules gave: they stayed where they lay)
						}
						else if (shared.wide)
						{
							out->openParts[(size_t)sheet]++;
						}
						else
						{
							out->parts[(size_t)sheet]++;
							out->partsOver[(size_t)sheet] += over ? 1 : 0;
						}

						if (((linesOf >> sheet) & 1u) == 0)
						{
							continue;
						}

						// this part's edges, listed for its cell (made into stretches when the floor is done)
						std::vector<std::array<float, 4> > &listed = edgesByCell[(size_t)sheet][c];

						for (size_t made = firstOfCell; made < out->area[(size_t)sheet].pieces.size(); made++)
						{
							const FloodSnow::SnowPoly &q = out->area[(size_t)sheet].pieces[made];

							for (int k = 0; k < q.n; k++)
							{
								const int j = (k + 1) % q.n;
								const std::array<float, 4> edge = { q.x[k], q.z[k], q.x[j], q.z[j] };
								listed.push_back(edge);
							}
						}

						if ((int)listed.size() > kMostEdgesACell)
						{
							*out = SheetsSplit();
							return false;
						}
					}
				}

				for (int s = 0; s < sheets; s++)
				{
					if ((int)out->area[(size_t)s].pieces.size() > SnowArea::kMostPieces)
					{
						*out = SheetsSplit();
						return false;
					}
				}
			}

			// THE STRETCHES, a sheet at a time, as SplitByCells makes them
			for (int s = 0; s < sheets; s++)
			{
				for (std::pair<const size_t, std::vector<std::array<float, 4> > > &inCell : edgesByCell[(size_t)s])
				{
					std::vector<std::array<float, 4> > &edges = inCell.second;
					bool joinedOne = true;

					while (joinedOne)
					{
						joinedOne = false;

						for (size_t a = 0; a < edges.size(); a++)
						{
							for (size_t b = a + 1; b < edges.size();)
							{
								if (++joinTries > kMostJoinTries)
								{
									*out = SheetsSplit();
									return false;
								}

								if (JoinOnOneLine(edges[a].data(), edges[b].data()))
								{
									edges[b] = edges.back();
									edges.pop_back();
									joinedOne = true;
								}
								else
								{
									b++;
								}
							}
						}
					}

					for (std::array<float, 4> const &e : edges)
					{
						FloodSnow::SnowWallFoot w = { e[0], e[1], e[2], e[3], i, kFootHeight };
						out->lines[(size_t)s].push_back(w);
					}

					if ((int)out->lines[(size_t)s].size() > SnowArea::kMostEdges)
					{
						*out = SheetsSplit();
						return false;
					}
				}
			}
		}

		for (int s = 0; s < sheets; s++)
		{
			out->area[(size_t)s].start[(size_t)floorCount] = (int)out->area[(size_t)s].pieces.size();
		}

		out->firstLine = cut.walls.size();
		return true;
	}

	// THE WATER'S SHEETS AS TODAY'S TWO GROUNDS GIVE THEM: what a map's own lists (the ground under the sky, and the second ground where there is one) make of the
	// sheets SplitBySheets asks for. Sheet 0 is the ground under the sky: it has a ground where the cell is open, at the height of its floor's plane at the cell's
	// middle (a number that is none where floorOf names no floor of the list: the ground is there, but no floor's plane lies on it); sheet 1 is the second ground
	// (under[c], at underY[c]); the first face of an open cell is sheet 0's, and a cell that is not open has none (-1). With no second ground to tell (under or
	// underY none) there is the one sheet. False, and nothing made, for lists that are none or a map that is none. When the water's sheets come from the floors
	// themselves, the drawing reads them from the same place and only what fills it changes
	struct TwoGroundSheets
	{
		int sheets = 0;
		std::vector<uint8_t> has;     // sheets * cells: 1 where the sheet has a ground in the cell
		std::vector<float> y;         // sheets * cells: that ground's y in mm (a none where it lies on no known floor)
		std::vector<int32_t> sky;     // cells: the sheet of the cell's first face, or -1
	};

	inline bool SheetsOfTwoGrounds(const FloodSnowFloorView *floors, int floorCount, int cellsX, int cellsZ, float originX, float originZ, float cell,
	                               const uint8_t *open, const int32_t *floorOf, const uint8_t *under, const int32_t *underY, TwoGroundSheets *out)
	{
		*out = TwoGroundSheets();

		if (!floors || !open || !floorOf || floorCount < 1 || cellsX < 1 || cellsZ < 1 || cellsX > kFloodSnowMostCellsAside || cellsZ > kFloodSnowMostCellsAside || !(cell >= 100.0f) || !(cell <= 10000.0f))
		{
			return false;
		}

		const size_t cells = (size_t)cellsX * (size_t)cellsZ;
		const bool second = under && underY;

		out->sheets = second ? 2 : 1;
		out->has.assign(cells * (size_t)out->sheets, 0);
		out->y.assign(cells * (size_t)out->sheets, 0.0f);
		out->sky.assign(cells, -1);

		for (size_t c = 0; c < cells; c++)
		{
			const int cx = (int)(c % (size_t)cellsX), cz = (int)(c / (size_t)cellsX);
			const bool known = floorOf[c] >= 0 && floorOf[c] < floorCount;

			out->has[c] = open[c] != 0 ? 1 : 0;
			out->y[c] = known ? FloodSnow::FloorPlaneY(floors[floorOf[c]], originX + ((float)cx + 0.5f) * cell, originZ + ((float)cz + 0.5f) * cell) : NAN;
			out->sky[c] = open[c] != 0 ? 0 : -1;

			if (second)
			{
				out->has[cells + c] = under[c] != 0 ? 1 : 0;
				out->y[cells + c] = (float)underY[c];
			}
		}

		return true;
	}
}

#endif
