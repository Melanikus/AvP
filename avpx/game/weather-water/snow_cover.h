// snow_cover.h: HOW THE SNOW KNOWS WHERE THE SKY REACHES, chosen in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// The ways, side by side, so they can be compared at the same spot (asked for in these words: "Keep the old method for reference for now"):
//   the MAP (the default): the build-up's open-to-the-sky maps (a cell's 1 m flag and the 25 cm mask) say where the snow lies, read at the snow's corners and pixels;
//   the CUT: at load, each floor's outline less the straight-down shadow of every polygon above it, so the snow's ground is exactly the open area, its edges
//   on the real edges of the roofs and beams; each corner carries its exact distance to the nearest edge, and the snow thins to nothing there. Nothing about
//   where comes from a picture. The maps say only how much snow lies there;
//   the STENCIL: the level's polygons, pushed straight down as closed shadow volumes, mark on the card every pixel of the snow under one, and the snow is drawn
//   only where none is (the first try at the same thing; with the cut on as well, it shows where the two disagree).
// -dev -rendersnowcover=map | cut | stencil starts with one (winmain.cpp); J's SNOW CUT place turns the cut on while playing, for a look (d3d_render.cpp).

#ifndef SNOW_COVER_H
#define SNOW_COVER_H

inline bool &AvPxSnowCover_Stencil()
{
	static bool stencil = false;
	return stencil;
}

inline bool &AvPxSnowCover_Cut()
{
	static bool cut = false;
	return cut;
}

// THE SNOW AT A WALL'S FOOT, with the cut: -dev -rendersnowwallfoot=keep | end (winmain.cpp; keep when not said), a choice to be made by look (added
// 2026-12-22 for the AvP port). keep: where a wall rises at least FloodSnow::kWallHidesSnowFrom over its floor (the wall feet found with the cut,
// snow_area.h), the snow keeps its height against it and the wall hides the sheet's end. end: the snow comes down to its floor at every end, a wall's
// foot too (flood_snow_view.h SetOutlineDistances)
inline bool &AvPxSnowWallFoot_Keep()
{
	static bool keep = true;
	return keep;
}

// HOW FAR THE GROUND'S SNOW IS DRAWN TOWARD THE EYE, a test's switch: -dev -rendersnowpull=0 | depth | old (winmain.cpp; old when not said; added 2026-12-22 for
// the AvP port). old: a thousandth of its distance (1 cm at 10 m), which drew snow lying just behind a wall through it; depth: a few of the depth buffer's own
// steps at that distance (0.4 mm at 10 m, 37 mm at 100 m); 0: none. floodSnowGround.vsh's Pull. After the runs that choose, the winner is the only way
inline int &AvPxSnowPull_Mode()
{
	static int mode = 2;   // 0 none, 1 depth, 2 old
	return mode;
}

// THE CUT'S GRID FOR A TEST: -dev -rendersnowcutsize=<mm> (winmain.cpp) sets the size of the pieces the snow's ground is cut into, 250 mm when not said. It takes 62 to 500 mm and refuses
// any other number (false, nothing changed). A finer grid makes more corners, so the mesh's caps are scaled to match, under a hard ceiling (flood_snow_view.h SetGridCell). Set before the
// level starts (the ground is made at its start); the log of the cut says the size, the corners and triangles made, the build's time and whether a cap was reached. Defined in avpx_rain_roofs_level.cpp
bool AvPxSnowCutSize_Set(long millimetres);

#endif
