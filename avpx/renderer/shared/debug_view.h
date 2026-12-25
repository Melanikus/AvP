// debug_view.h: THE DEBUG VIEWS for the run tool's runs (hudson.cpp). Written 2026-11-20 for the AvP port.
//
// WHY: a run of the run tool needs to see the aliens in the dark, and a way to see each polygon's normals. The views are each switched on by a run's own word, OFF unless asked:
//   - normals=yes: the NORMAL LINES view (normal_lines.h; J with -dev): each polygon's normals stood up as short lines over the normally lit scene, coloured by
//     how they agree with the polygon (the lines are the debugging shaders' way of showing normals, not the normal maps view). It
//     draws only in the final view of the per-pixel lighting, and a network game has none.
//   - normalcolours=yes: the main list (the level's polygons, the aliens, the player's weapon) drawn with avpx/shaders/hlsl/debugNormals.vsh/.psh in place of the
//     main shaders, each pixel coloured by which way its polygon faces, at full brightness, so nothing is lost in the dark.
//   - wireframe=yes: everything drawn as lines, Rebellion's own WIREFRAMEMODE 3 (the console's cheat: the environment and the objects).
// RENDER ONLY: they change how a pixel looks, never what the game decides. Nothing in the AI, the movement, the timing or the level reads them, so a
// stock run (stock_flags.h) stays one. Each run writes their state in its first log line beside the stock flags, and the lane probe in its MODE line.
#pragma once

#include <string>

// Sets both views, before any level (hudson.cpp, from the run's words)
void DebugView_Set(bool normals, bool normalColours, bool wireframe);

// True when the normal-colours view was asked for
bool DebugView_NormalColours();

// "view normals=on|off normalcolours=on|off wireframe=on|off", for the log lines
std::string DebugView_Words();
