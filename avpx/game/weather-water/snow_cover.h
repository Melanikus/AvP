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

#endif
