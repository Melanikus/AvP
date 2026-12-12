// editor_sky_map.h: THE LEVEL EDITOR'S SKY MAP AS A LITTLE MODEL OF THE STAR SYSTEM: its balls and its star globe, drawn on the card
// (renderer.h, R_SetEditorBalls and R_SetEditorStarGlobe, say what the editor gives). Asked for on 2026-12-08: "I want little spheres with
// versions of the shader, background should be star field". Written 2026-12-08 for the AvP port.
//
// EDITOR ONLY. The game never calls R_SetEditorBalls or R_SetEditorStarGlobe, so with nothing set EditorSkyMap_Draw draws nothing, makes no
// shader and changes no setting of the card: every game drawing is as before.
#pragma once

// Called by each drawing of a frame (d3d_render.cpp), after the world and before the editor's own triangles and lines, with the slot of
// the editor's lines that drawing draws (renderer.h, the editor's slots of lines; -1 for none). In the drawing of slot 0, the main view's,
// it draws the star globe and then the balls; in any other, nothing
void EditorSkyMap_Draw(int linesSlot);

// Called when the card's shaders go (d3_func.cpp, ReleaseDirect3D, after the effect system is deleted): this file's two shaders and its
// picture are let go, and made again on their first use with the next card
void EditorSkyMap_LetGo();
