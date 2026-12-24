// underwater_view.h: UNDER THE WATER, how the screen looks when the eye is in AvPx's water or a wave crosses it. Written 2026-12-05 for the AvP port.
//
// WHAT IT DOES. AvPx's water surfaces (avpx_data.h) are drawn on the card from above and below, but nothing showed that the eye itself was in the
// water. Now, at the end of each frame, after the gun and before the HUD (d3d_render.cpp), the finished frame is copied and drawn back over the
// screen: above the water's line as it was; below it tinted the water's colour, moving a little, and fading into the water with distance. The gun
// is tinted with the world; the HUD is not. The console's UNDERWATER switches it off and on. A thin bright line where the water meets the eye is
// off unless asked for, for test runs (asked 2026-12-05: "Make it toggleable so runs on tests"): the console's UNDERWATERLINE, or the launch
// word -renderwaterline with -dev.
//
// THE TONE (asked 2026-12-05: "when we get to a part that's lit with say a green light the water looks green"). The water's colour is what of
// three is switched on, added up; lights always count. TEXTURE: the water's own picture's average colour, lit by the place's brightness.
// BEHIND: what is behind the water as lit, which is the frame itself, halved on the card down to a few pixels each way (a heavy blur) and eased
// over half a second, read at each pixel's place: green beside a green light, brown before brown walls. Those two, when both are on, are
// averaged, and TINT adds a colour on top (so a grey metal room still gives bluish water); the tint alone is the water's colour. Its hue tints
// what is seen and the colour itself is what far things fade into, over DISTANCE (how far one sees; with per-pixel lighting each pixel's own
// distance counts, with Gouraud the view is taken as 3 metres away, an even pull). A vision mode keeps its own colour. Each water carries its
// own (its AVPXWATR record, layout 6: its colour boxes, tint, tint amount and view distance, avpx_data.h; a record before layout 6 gives the
// defaults below), and the look takes those of the water it shows. The console's UNDERWATERTONE changes the ones it names, for every water,
// until the level starts again (changed 2026-12-05 for the AvP port). This look needs shader model 3 (shaders/underwaterTone); a card with model 2 only
// gets the plain look of the first days instead (shaders/underwater: the tint's colour, else stock water's blue-green), and the log says which.
//
// WHERE THE LINE IS. The nearest slice of the view (the "near plane", about 10 by 17 centimetres, 64 units in front of the eye) is where the water
// meets the eye. Along its top edge and its bottom edge, at kColumns + 1 places each, the game asks how far below the water's surface that place
// is, with AvPxWater_SeaYAt (avpx_data.h): the water as the card draws it this frame, the wind's sea or stock's two waves, the wind's sideways
// moves and every ring, at the surface's height and floor, on the drawn triangle under the place. The screen is drawn as kColumns strips side by
// side, each spreading its own four evenly, so the line takes the drawn wave's shape across the screen, tilts with it, and sweeps over a standing
// eye when a crest tall enough passes (asked 2026-12-05: "Obviously I want it to follow waves"). Its cost on the processor: a call or two a
// surface a frame while no wave can reach the slice (AvPxWater_SeaMost says how far one can), and 2 x (kColumns + 1) more while one can.
//
// THE CARD'S WATER (added 2026-12-23 for the AvP port; asked for in these words, relayed: "I want waterline and underwater shader on our new water"). The water
// the card builds up (card_material.h) has no AVPXWATR surface and is known only to the card: it is never read back, so the game can't ask how far under it a
// place is. It is the same look, with the line found another way: when no old water's line is on the screen and the card's material is water, the look's own
// shader (shaders/underwaterTone) works out for each pixel its place on the nearest slice (from the slice's four corners in the world) and the POOL'S LEVEL
// there, from the card's depth and cells pictures: the level the ground's corners rise to and the veils land on (snowPools.fxh ReadCardWaterTopWithin). Only
// pools count (the thin film is a few centimetres). Its tone is the console's (BEHIND and the TINT; it has no picture of its own). What this way can't do:
// the game never learns whether the eye is under, so the frame is copied and the look drawn every frame while the card's water is there (the shader leaves dry
// pixels as they were), the log has no in-and-out lines for it, and its line is not eased. It needs shader model 3, as the card's water does. Direct3D only.
//
// HOSTILE NUMBERS (Tao 3): every surface number comes from the level's AVPXWATR record, which the reader holds (avpx_water_card.h says how); a
// place on the slice is held inside the surface before it is asked about, and AvPxWater_SeaYAt refuses one that isn't a number.

#pragma once

namespace UnderwaterSums
{
	// THE EASE: each corner's depth on the screen follows the water's over about kEaseSeconds, so a ring racing past the eye sweeps the line
	// across the screen over a few frames rather than flashing it for one, and the look comes and goes softly. seconds is this frame's
	inline float Eased(float shown, float now, double seconds, double easeSeconds)
	{
		double const share = easeSeconds > 0.0 ? seconds / easeSeconds : 1.0;
		return share >= 1.0 ? now : (float)(shown + (now - shown) * (share < 0.0 ? 0.0 : share));
	}
}

struct IDirect3DTexture9;

// The shaders (shaders/underwater.vsh and .psh, the plain look; underwaterTone.vsh and .psh, the look with the water's colour from the place;
// underwaterEase.psh, its tone's ease), loaded with the game's others (d3_func.cpp). Without the tone pair the plain look is drawn; without
// either, the look is left out, and the log says so once
void Underwater_LoadEffect();

// The look, drawn over the finished frame (d3d_render.cpp, after the gun, before the HUD). depthPicture: the frame's own depth picture when it was
// drawn this frame (the per-pixel lighting's; else none, and the water's murk is even); gunDrawn: the gun was drawn over a cleared depth buffer,
// so its pixels can be told from the world's
void Underwater_Draw(IDirect3DTexture9 *depthPicture, bool gunDrawn);

// The console's UNDERWATER: ON or 1, OFF or 0, or nothing to switch it. On from the start
void UnderwaterCommand(char *words);

// The bright line on the water's edge at the eye, for test runs (added 2026-12-05 for the AvP port): the console's UNDERWATERLINE, ON or 1, OFF or
// 0, or nothing to switch it. Off from the start, and on from the start with the launch word -renderwaterline (winmain.cpp)
void UnderwaterLineCommand(char *words);

// The water's colour and how far one sees in it (THE TONE, above; added 2026-12-05 for the AvP port), the console's UNDERWATERTONE: alone, it
// says them; TEXTURE, BEHIND or TINT with ON or OFF switches one; TINT R G B PERCENT sets the tint (0 to 255 each, and how much of it is added,
// 0 to 100) and switches it on; DISTANCE M, 0.5 to 100 metres. At first all three on, the tint 120 170 255 at 15, and 6 metres. What it changes
// counts over each water's own until the level starts again; alone, it says the ones in use for the water last shown, and which it set
void UnderwaterToneCommand(char *words);
void UnderwaterLine_Set(bool lineWanted);

// The look on or off, as the console's UNDERWATER sets it (added 2026-12-05 for the AvP port): the launch word -renderunderwateroff (winmain.cpp)
// sets it off from the start, for a test run's picture of the same frame without the look
void Underwater_Set(bool lookWanted);

// A level starts (game.cpp StartGame; added 2026-12-05 for the AvP port): what the console's UNDERWATERTONE said in the last one is let go, so each
// water's own tone counts again
void Underwater_LevelStarts();

// THE CARD'S WATER, FOR WHOEVER ELSE ON THE CARD MUST FIND A POOL'S LEVEL (the rain's drops end at it: d3d_render.cpp AvPxRain_DrawOnCard): the card's depth and
// cells pictures and where its map lies (its low corner's x and z and one over its size along each; its texels across and along and one over each), as the
// look under the water is handed them. False, with nothing set, when a picture is missing or is not the map's size, or the card steps more than one map
bool AvPxCardWater_MapOnCard(IDirect3DTexture9 **depth, IDirect3DTexture9 **cells, float mapPlace[4], float mapSize[4], float rows[4]);
