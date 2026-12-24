// Which shader model a shader file needs. Written 2026-11-04 by Melanikus for the AvP port.
//
// This is on its own so that there's only one copy of the rule: the game uses it to compile its shaders (renderer/direct3d9/d3_func.cpp), the
// build bakes them with it (tools/shader_bake/shader_bake.cpp), and the shader test and tests/compile-shaders.ps1 use it to compile them the same
// way. Without it a shader could be compiled for one model in the game and another in its test, and pass the test while failing on the card.

#ifndef SHADER_MODEL_H
#define SHADER_MODEL_H

#include <string>

// The game's shaders all fit shader model 2. The ones for shadows and lighting need 3, for their length and to draw on several pictures at
// once. Those are told apart by the start of the file's name. The debug views' ("debug", Drake 2026-11-20: the normals view) need 3 for
// ddx and ddy, and both halves of a pair are given it, as a card won't join a model 2 pixel shader to a model 3 vertex shader. The look under
// AvPx's water with the water's colour from the place ("underwaterTone", added 2026-12-05 for the AvP port) needs 3 for its length; the plain
// look ("underwater") and the tone's ease ("underwaterEase") stay at 2, so a card with model 2 only still draws the plain look. The level
// editor's own ("editor", added 2026-12-08 for the AvP port: its Sky Map's balls and star globe, avpx/renderer/shared/editor_sky_map.h) need 3 for their
// length, for the depth a ball's pixel gives, and for the sky's body shaders they share. The star globe's ("starGlobe", added the same day:
// the stars and gas clouds round a system, avpx/renderer/shared/star_globe.h) needs 3 for its length and its noise volume. The flood and the snow ("floodSnow", added 2026-12-22: the rain and snow proof of concept) need 3 for the loops of their water.
// The rain ("rain", added 2026-12-23) needs 3 because its vertex shader reads the card's water, to end each drop at a pool's surface; a card with model 2 only draws no AvPx rain, and the log says so.
// The one water surface ("waterSurface", added 2026-12-24) needs 3 because its vertex shader reads the card's water at the places each corner names; a card with model 2 only draws no card water.
inline bool ShaderNeedsModel3(const std::string &fileName)
{
	return fileName.compare(0, 6, "shadow") == 0 || fileName.compare(0, 7, "surface") == 0 || fileName.compare(0, 5, "light") == 0 || fileName.compare(0, 6, "relief") == 0 ||
		fileName.compare(0, 5, "debug") == 0 || fileName.compare(0, 14, "underwaterTone") == 0 || fileName.compare(0, 6, "editor") == 0 || fileName.compare(0, 9, "starGlobe") == 0 ||
		fileName.compare(0, 4, "snow") == 0 || fileName.compare(0, 4, "rain") == 0 ||
		fileName.compare(0, 12, "waterSurface") == 0 ||
		fileName.compare(0, 9, "floodSnow") == 0;   // the flood, the snow and the bridge strips (added 2026-12-22 for the AvP port): loops and long sums
}

#endif
