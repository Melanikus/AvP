// height_fog.h: the height fog: the one switch for it, and the list of the renderer's steps for it.
//
// WHAT IT IS FOR. A thick fog on the last tenth of each module's height, covering the sky, hides that the snow really starts at the top of the
// module; a thin fog everywhere gives depth. It must be a fog that fills the air of the level, not a fade painted on the faces. This file holds the
// one switch and the list of steps, so that the launch word, the console, the frame's start, the snow, the flakes and the stream all agree on
// whether the frame is being drawn on the fog's depth buffer. READ FIRST: WHAT IT IS and HOW, below.
//
// WHAT IT IS. A fog that fills the air of the level, not one painted on the faces: how much of it lies between the eye and a pixel is summed along the real
// line from the eye to what the pixel shows, through the air's own thickness at each height (shaders/hlsl/heightFog.fxh has the sums). The air holds a thin
// fog everywhere, and a thick layer under each module's top: the last tenth of the module's height, growing thicker up to the top and solid past it, so
// looking up, the sky and the place the flakes start from are hidden in it; looking level, only the thin fog, more with distance.
// HOW (renderer/shared/height_fog_draw.cpp): while the fog is on, the frame is drawn on a depth buffer the card can read back as a picture (HeightFog_BeforeClear,
// at the frame's start); after the snow and before the rain, one pass over the whole screen reads each pixel's depth, finds the place it shows, and lays the
// fog over it (HeightFog_DrawOnCard); the flakes, drawn after it, fade into the same fog by their own distance (HeightFog_FlakeLook, snow.vsh).
// -dev -renderfog=height starts with it on (winmain.cpp); the console's HEIGHTFOG turns it on and off while playing (d3d_render.cpp HeightFogCommand). Off, nothing of it runs and the
// depth buffer is the game's own. Direct3D 9 only, for now.

#ifndef HEIGHT_FOG_H
#define HEIGHT_FOG_H

// The one switch: true when the frame is drawn with the height fog. A reference to a static that starts false; set by -dev -renderfog=height at launch
// (winmain.cpp) and toggled by the console's HEIGHTFOG (d3d_render.cpp), read by every step below.
inline bool &HeightFog_On()
{
	static bool on = false;
	return on;
}

#ifdef USE_D3D9
// At the start of every frame, before the frame's clear (d3_func.cpp R_BeginScene): the fog's readable depth buffer set as the frame's, when the fog is on;
// the game's own put back when it is off
void HeightFog_BeforeClear();

// After the snow and before the rain (d3d_render.cpp): the fog over the whole screen. skyColour: the backdrop's fill, as the card takes it (0xFFRRGGBB)
void HeightFog_DrawOnCard(int skyColour);

// For the flakes (snow.vsh c57 and c58): the ceiling and the layer at the eye (mm), the thin fog (per mm) and the layer's strength; then 1 when the fog is
// drawn this frame (0: none, and the rest is not read)
void HeightFog_FlakeLook(float look[8]);

// The snow's alpha test (snow_tint.h), before the snow: the level painted red by its distance from the eye, read from the same depth. False when it can't
bool HeightFog_PaintTheLevelByDistance();

// For a pass that reads the frame's depth as the fog does (the dusty stream's curtain, flood_snow_draw.cpp): while the frame is drawn on the fog's depth, it is
// taken off as the frame's depth buffer (a card may not read the one it draws with) and lent as a picture, 0 near to 1 far. Null when the frame isn't on it (the
// fog and the snow's alpha test are off, or the frame is drawn elsewhere), and then nothing is changed. A picture lent is given back with HeightFog_TakeDepthBack
// before anything else is drawn
struct IDirect3DTexture9;
IDirect3DTexture9 *HeightFog_LendDepth();
void HeightFog_TakeDepthBack();
#else
// Without Direct3D 9 the steps that exist here are empty, and the flake look says no fog; HeightFog_LendDepth and HeightFog_TakeDepthBack have no empty
// version here.
inline void HeightFog_BeforeClear() {}
inline void HeightFog_DrawOnCard(int) {}
inline bool HeightFog_PaintTheLevelByDistance() { return false; }

inline void HeightFog_FlakeLook(float look[8])
{
	for (int i = 0; i < 8; i++)
	{
		look[i] = 0.0f;
	}
}
#endif

#endif
