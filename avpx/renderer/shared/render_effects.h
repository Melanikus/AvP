// render_effects.h: two of the frame's extra drawings, for every renderer but Direct3D 9. Written 2026-12-15 for the AvP port.
//
// These are Hudson's ribbon and other marines' lamp beams. d3d_render.cpp draws both with Direct3D 9 calls under USE_D3D9. With any other
// renderer it calls these instead, which say the same drawing with the renderer's own calls (renderer.h), so that the same one works with
// OpenGL and with the headless renderer, which draws nothing.
//
// The drawing is the same as Direct3D's: the game's own main shaders (the level's), no picture, and the card's depth test as the level left it.
// The card's settings these two change (how a polygon mixes with what is there, and whether it writes depth) are put back as they were.

#ifndef RENDER_EFFECTS_H
#define RENDER_EFFECTS_H

// Hudson on foot's ribbon (hudson_play_ribbon.h): solid, in the level's own space, so a wall hides it. Nothing is drawn when there is none.
void RenderEffects_DrawHudsonPlayRibbon();

// Other marines' lamp beams (lamp_volume.h): faint, added onto the picture. Each beam goes straight onto the screen, so where two cross they add
// up. Direct3D's own drawing adds them up in a picture of their own first, so that the most they add together is kept; a renderer that can draw into
// a picture comes to that after this one.
void RenderEffects_DrawLampBeams();

#endif
