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

// THE SIDE SNOW'S SEAM FIX IN ITS TWO PARTS, FOR A MEASURE: -dev -rendersnowseamparts=both | noise | places | none (winmain.cpp; both when not said; ours, added
// 2026-12-23 to tell in one run which part moved the coat, and to go once that is settled). noise: the coat reads the world's noise in three ways
// (snowPools.fxh faceNoise), else the noise over the face's own coordinates as before. places: a wall's corners share their place's ground and wind
// (flood_snow_walls.h), else each face keeps its own
enum AvPxSnowSeamPart { kAvPxSnowSeamNoise = 1, kAvPxSnowSeamPlaces = 2 };

inline int &AvPxSnowSeamParts()
{
	static int parts = kAvPxSnowSeamNoise | kAvPxSnowSeamPlaces;
	return parts;
}

// THE SNOW'S BACK-FACE CULLING (asked in these words, relayed: "Can we like turn backface culling for this now?" ... "in the game not in the RGmaxB shader"): with the cut, the ground pass and the
// side snow's pass draw only the front of their triangles in the NORMAL view; the colour test views keep the back faces (green). -dev -rendersnowcull=normal | test | testflip | off (normal
// when not said; ours: test and testflip are for a measure). normal: the normal view only. test: the colour views cull too, so a run can count what is left of the green. testflip: as test
// with the OTHER D3D cull value (a wrong value drops the front's pixels at once, which a run shows). off: no culling anywhere, as before. Every other pass (balls, stream, strips) stays uncut.
enum AvPxSnowCullMode { kAvPxSnowCullOff = 0, kAvPxSnowCullNormal = 1, kAvPxSnowCullTest = 2, kAvPxSnowCullTestFlip = 3 };

inline int &AvPxSnowCull_Mode()
{
	static int mode = kAvPxSnowCullNormal;
	return mode;
}

// THE CUT'S GRID FOR A TEST: -dev -rendersnowcutsize=<mm> (winmain.cpp) sets the size of the pieces the snow's ground is cut into, 250 mm when not said. It takes 62 to 500 mm and refuses
// any other number (false, nothing changed). A finer grid makes more corners, so the mesh's caps are scaled to match, under a hard ceiling (flood_snow_view.h SetGridCell). Set before the
// level starts (the ground is made at its start); the log of the cut says the size, the corners and triangles made, the build's time and whether a cap was reached. Defined in avpx_rain_roofs_level.cpp
bool AvPxSnowCutSize_Set(long millimetres);

#endif
