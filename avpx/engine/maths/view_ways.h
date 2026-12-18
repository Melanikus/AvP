// view_ways.h: a place or a way of the level's world into the eye's view, and a way of the view back into the world, as the game turns its
// own polygons: the view's twelve numbers (kshape.cpp ViewMatrix: three rows of a turn and a move), then up turned over. Written 2026-12-08
// for the AvP port, for the star globe (star_globe.h) and the level editor's Sky Map balls (editor_sky_map.h), which both need them.
// Nothing here reads anything but what it is given, so each sum can be checked on its own.
#pragma once

#include <math.h>

// A place of the world into the view, in doubles
inline void ViewWays_Place(float const view[12], double x, double y, double z, double out[3])
{
	out[0] = view[0] * x + view[1] * y + view[2] * z + view[3];
	out[1] = -(view[4] * x + view[5] * y + view[6] * z + view[7]);
	out[2] = view[8] * x + view[9] * y + view[10] * z + view[11];
}

// A way of the world into the view: turned only, not moved; made one unit long. False for a way of no length
inline bool ViewWays_Way(float const view[12], float const way[3], double out[3])
{
	out[0] = view[0] * way[0] + view[1] * way[1] + view[2] * way[2];
	out[1] = -(view[4] * way[0] + view[5] * way[1] + view[6] * way[2]);
	out[2] = view[8] * way[0] + view[9] * way[1] + view[10] * way[2];

	double const length = sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);

	if (!(length > 1e-9))
	{
		return false;
	}

	out[0] /= length;
	out[1] /= length;
	out[2] /= length;
	return true;
}

// The view's turn undone: the three rows that turn a way of the view back into the world's (the inverse of the view's turn, with up turned
// over), each with a fourth number 0, as a shader's registers take them. False when the view's turn has none (it squashes a way to nothing)
inline bool ViewWays_BackToWorld(float const view[12], float rows[3][4])
{
	double const m[3][3] =
	{
		{ view[0], view[1], view[2] },
		{ -view[4], -view[5], -view[6] },
		{ view[8], view[9], view[10] },
	};
	double const det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
		m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);

	if (!(fabs(det) > 1e-12))
	{
		return false;
	}

	// each number of the inverse: its cofactor over the determinant, the rows and columns swapped
	for (int row = 0; row < 3; row++)
	{
		for (int column = 0; column < 3; column++)
		{
			int const r0 = (column + 1) % 3, r1 = (column + 2) % 3, c0 = (row + 1) % 3, c1 = (row + 2) % 3;

			rows[row][column] = (float)((m[r0][c0] * m[r1][c1] - m[r0][c1] * m[r1][c0]) / det);
		}

		rows[row][3] = 0.0f;
	}

	return true;
}
