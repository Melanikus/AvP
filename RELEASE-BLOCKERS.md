# What's stopping a release

The release workflow reads this file, and it won't make a release while anything is listed under the heading below. This is how "nothing
is released while we know about an open hole" gets held to by a machine, and not by somebody remembering.

**When something on the list is really done,** take its line out in the same pull request as the fix. **When nothing is left,** the only
line under the heading should be the word `Nothing.` An empty list isn't taken to mean that, because a file cut short by a mistake would
look the same.

**Plain words only.** This file is public, so it says what's in the way, and not how to use a hole that's still open. Issue #20 says the
same for people following along.

RELEASING.md says how a release is made.

## What's in the way

- The release's check for new functions refuses 16, because nothing on the game's main or the editor's main calls them yet:
  R_SetEditorPlainWhite (3dc/RenderList.cpp), PackKind (3dc/avp/avpx_data_rules.cpp), R_SunLabelFramesDrawn and
  R_SetEditorWorldTrianglesSlot (3dc/d3d_render.cpp), R_SetEditorBalls, R_SetEditorStarGlobe and R_EditorSkyMapDrawable
  (3dc/editor_sky_map.cpp), WidthKmOf and FromNode (3dc/star_system.h), and SunLight_NeverShowLabel, SunLight_SystemClockNow,
  SunLight_SystemClockHold, SunLight_SystemClockHeld, SunLight_SystemSkyNow, SunLight_SystemBodyName and SunLight_SystemPulsarNow
  (3dc/sun_light.cpp). The editor's newer code calls every one of them: its Sky Map (src/host/star_edit.cpp, sky_map_balls.cpp and the
  rest) and the pieces that came with it. That code isn't on the editor's main yet. It clears when it gets there.
