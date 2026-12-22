// snow_cover.h: HOW THE SNOW KNOWS WHERE THE SKY REACHES, chosen in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Two ways, side by side, so they can be compared at the same spot (asked for in these words: "Keep the old method for reference for now"):
//   the MAP (the default): the build-up's open-to-the-sky maps (a cell's 1 m flag and the 25 cm mask) say where the snow lies, read at the snow's corners and pixels;
//   the STENCIL: the level's own polygons, pushed straight down as closed shadow volumes (built once at load), mark on the card every pixel of the snow that lies
//   under one, and the snow is drawn only on the pixels left unmarked, so it ends exactly where the sky stops reaching, at any polygon. The maps then say only how
//   much snow lies there, never where.
// -dev -rendersnowcover=stencil starts with the stencil (winmain.cpp); J's SNOW STENCIL place turns it on while playing, for a look (d3d_render.cpp).

#ifndef SNOW_COVER_H
#define SNOW_COVER_H

inline bool &AvPxSnowCover_Stencil()
{
	static bool stencil = false;
	return stencil;
}

#endif
