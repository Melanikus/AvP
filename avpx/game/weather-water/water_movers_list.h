// water_movers_list.h: THE MOVERS' FACES IN THE WORLD, EACH FRAME: what the card photographs from above (water_movers.h says what it makes of them). Written
// 2026-12-29 for the AvP port.
//
// WHAT A MOVER IS (water_movers_list.cpp lists them at a level's start and places them each frame):
// - a TRACK OBJECT (a strategy block of the track object's kind): its shape at its dynamics' place, turned by its dynamics' matrix, as a still object's shape
//   is placed (alien_ways_level.cpp AddShape). Every face of the shape.
// - a MORPH DOOR (the three kinds avpx_rain_doors.h names: proximity, lift and switch doors): only its faces that move (AvPxRainDoors_MovingPolygonsOf), at
//   the shape the game draws now: its morph's frame pair and the blend between the pair's two shapes (morph.cpp GetMorphDisplay, plat_shp.cpp), at its
//   module's place, not turned.
// Each frame every face of every mover still there, in view or not (a door behind the player still holds the water), is turned into the world and handed to
// the drawing: an upright face as its FOOT (water_movers.h AvPxMovers_FootOf), any other face with an area as its corners (the TOP, which the step reads from a
// later commit).
// A mover destroyed or gone is simply not in that frame's lists.
//
// THIS HEADER holds the sums, with nothing of the game in them, so a test reaches them (tests/water_movers_list_test.cpp): a face's corners in the world, by
// the game's own placing (alien_ways_map.h AlienWays_PlaceCorner, in 64 bits); the morph's frame pair and blend now, held to its header; the morph's corner
// now, the game's blend worked in 64 bits; and what kind a face is (upright, lying, or of no area).
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): a corner number outside its shape's points, a face with fewer than three corners, a face with no end within its record
// (more corners than a record holds), or a corner that lands past the world's range, is left out: counted by its reason (the log says the counts once a
// level). A morph frame from the game or a saved game outside its header's frames is held to its ends.

#ifndef WATER_MOVERS_LIST_H
#define WATER_MOVERS_LIST_H

#include <math.h>

#include <vector>

#include "alien_ways_map.h"   // AlienWaysXYZ, AlienWaysTurn, AlienWays_PlaceCorner: a shape's point placed in the world as the game places a still object's
#include "water_movers.h"     // kAvPxMoverMostCorners, kAvPxMoversUpright: a face's most corners, and when it is upright

// A mover's face in the world: its corners, world mm (y down)
struct AvPxMoverFace
{
	int corners = 0;
	double x[kAvPxMoverMostCorners] = {}, y[kAvPxMoverMostCorners] = {}, z[kAvPxMoverMostCorners] = {};
};

// Why a face was left out (kAvPxMoverKept: it was not)
enum AvPxMoverLeftOut
{
	kAvPxMoverKept = 0,
	kAvPxMoverCornerNumberOutside,   // a corner number outside its shape's points
	kAvPxMoverTooFewCorners,         // fewer than three corners
	kAvPxMoverNoEnd,                 // no end within its record: more corners than a record holds
	kAvPxMoverPastTheWorld,          // a corner lands past the world's range (alien_ways_map.h kAlienWaysMostCoordinate)
	kAvPxMoverReasons
};

// What a face is to the water: a WALL (upright: its foot is the slice's), LYING (not upright: a top, as water_movers.h AvPxMovers_TopAt takes one, ground
// under the water from a later commit), or NONE (no area)
enum AvPxMoverFaceKind
{
	kAvPxMoverFaceUpright = 0,
	kAvPxMoverFaceLying,
	kAvPxMoverFaceNone
};

// THE MORPH'S FRAME PAIR AND ITS BLEND NOW, as the game takes them (morph.cpp GetMorphDisplay): the pair is the frame's whole 65536ths, the blend its low 16
// bits. The frame comes from the game and from a saved game: under 0 is the first pair at its first shape; a pair at or past the header's frames is the last
// pair at its second shape (wholly shut, as a door's last frame is); a header with no frames gives the first pair, unblended
inline void AvPxMovers_MorphNow(long long frame, int frames, int *pair, int *blend)
{
	*pair = 0;
	*blend = 0;

	if (frames < 1 || frame < 0)
	{
		return;
	}

	long long const whole = frame >> 16;

	if (whole >= (long long)frames)
	{
		*pair = frames - 1;
		*blend = 0xffff;
		return;
	}

	*pair = (int)whole;
	*blend = (int)(frame & 0xffff);
}

// ONE NUMBER OF A MORPH'S CORNER NOW: the game's blend of the pair's two shapes (plat_shp.cpp): the first shape's at a blend of 0, the second's whole at 0xffff
// (the game takes it whole there), else first + (second - first) x blend / 65536, rounded down as the game's shift rounds it. Worked in 64 bits: the same
// number as the game's own wherever its 32-bit sum holds (the game's comment: a difference past 32768 goes wrong there), and still the right one past it
inline long long AvPxMovers_MorphNumber(int first, int second, int blend)
{
	if (blend <= 0)
	{
		return first;
	}

	if (blend >= 0xffff)
	{
		return second;
	}

	return (long long)first + ((((long long)second - (long long)first) * (long long)blend) >> 16);
}

// THE CORNERS OF ONE FACE IN THE WORLD: the polygon's corner numbers (read up to the negative number that ends them, never past recordCorners of them), each
// the point of that number: in points (three whole numbers each, x y z, pointCount points), or, for a morph, the blend now of that point in points and in
// pointsTo (the pair's second shape; null for no morph) by blend (AvPxMovers_MorphNumber); then turned by turn (null: not turned) and moved to place, as the game
// places a still object's corners (AlienWays_PlaceCorner, in 64 bits). Gives back why the face is left out, or kAvPxMoverKept with face filled
inline AvPxMoverLeftOut AvPxMovers_FaceInTheWorld(const int *cornerNumbers, int recordCorners, const int *points, const int *pointsTo, int blend, int pointCount,
	const AlienWaysTurn *turn, AlienWaysXYZ place, AvPxMoverFace *face)
{
	if (!cornerNumbers || !points || !face || recordCorners < 1 || pointCount < 1)
	{
		return kAvPxMoverCornerNumberOutside;
	}

	int const most = recordCorners < kAvPxMoverMostCorners + 1 ? recordCorners : kAvPxMoverMostCorners + 1;
	int count = 0;

	while (count < most && cornerNumbers[count] >= 0)
	{
		if (cornerNumbers[count] >= pointCount)
		{
			return kAvPxMoverCornerNumberOutside;
		}

		count++;
	}

	if (count == most)
	{
		return kAvPxMoverNoEnd;   // (no end within the record, or more corners than a face holds)
	}

	if (count < 3)
	{
		return kAvPxMoverTooFewCorners;
	}

	AvPxMoverFace made;

	for (int i = 0; i < count; i++)
	{
		int const *const from = points + 3 * cornerNumbers[i];
		int const *const to = pointsTo ? pointsTo + 3 * cornerNumbers[i] : from;
		// (a blend lies between its two numbers, so it is a whole number of the same size)
		AlienWaysXYZ const point = { (int)AvPxMovers_MorphNumber(from[0], to[0], blend), (int)AvPxMovers_MorphNumber(from[1], to[1], blend),
			(int)AvPxMovers_MorphNumber(from[2], to[2], blend) };
		AlienWaysXYZ placed = {};

		if (!AlienWays_PlaceCorner(point, turn, place, &placed))
		{
			return kAvPxMoverPastTheWorld;
		}

		made.x[i] = (double)placed.x;
		made.y[i] = (double)placed.y;
		made.z[i] = (double)placed.z;
	}

	made.corners = count;
	*face = made;
	return kAvPxMoverKept;
}

// WHAT A FACE IS TO THE WATER: its normal by its corners all round (Newell's way, as AvPxMovers_FootOf and AvPxMovers_TopAt work it out): UPRIGHT when the
// normal's up share is under kAvPxMoversUpright (the foot's own rule), LYING when it is that much or more (the top's own rule: which side the face shows is
// not asked, as a level's corners do not all wind one way; the drawing keeps the highest), NONE when it has no area
inline AvPxMoverFaceKind AvPxMovers_KindOf(const AvPxMoverFace &face)
{
	double nx = 0.0, ny = 0.0, nz = 0.0;

	for (int i = 0; i < face.corners; i++)
	{
		int const j = (i + 1) % face.corners;

		nx += (face.y[i] - face.y[j]) * (face.z[i] + face.z[j]);
		ny += (face.z[i] - face.z[j]) * (face.x[i] + face.x[j]);
		nz += (face.x[i] - face.x[j]) * (face.y[i] + face.y[j]);
	}

	double const length = sqrt(nx * nx + ny * ny + nz * nz);

	if (face.corners < 3 || !(length > 0.0))
	{
		return kAvPxMoverFaceNone;
	}

	return fabs(ny) < kAvPxMoversUpright * length ? kAvPxMoverFaceUpright : kAvPxMoverFaceLying;
}

// THE GAME'S HALF (water_movers_list.cpp): it reads the loaded level, so the unit test does not reach it.
//
// AT A LEVEL'S START (game.cpp, after the build-up): the last level's lists let go of, then every track object and every morph door listed, their faces
// counted, the frame's lists sized from that count (no number of movers is picked: the game's strategy blocks and the level's shapes bound it), and one
// line in the log: how many movers and faces, how many upright and lying where they stand now, how many left out and why, and where each mover is
void AvPxMovers_List();

// EACH FRAME (game.cpp, with the build-up's step): every face of every listed mover still there, at the place the game has it now, in view or not: an upright
// face's foot into AvPxMovers_Feet, a lying face's corners into AvPxMovers_Tops. Only what the frame's lists were sized for: past that a face is counted, said
// once a level, and left out. The drawing reads the lists (sent up, never read back)
void AvPxMovers_Place();
const std::vector<AvPxMoverFoot> &AvPxMovers_Feet();
const std::vector<AvPxMoverFace> &AvPxMovers_Tops();

// The lists let go of, with their memory: at a level's start (AvPxMovers_List) and for a level's end. Gives back the bytes they held
long long AvPxMovers_LetGo();

#endif
