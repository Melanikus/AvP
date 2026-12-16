// sun_pictures.h: the sun's two pictures, and a second sun's, drawn by a renderer other than Direct3D 9. Written 2026-12-15 for the AvP port.
//
// WHAT THEY ARE. sun_light.cpp says it at its top: the SHADOW PICTURE holds, for each spot as the sun sees the level, how far along the sun's
// ray the first wall is, and the SKY PICTURE holds the same for a look straight down, so a place under a roof can be told from one under the
// open sky. Both are drawn from the sun's own list of what casts (sun_casters.h) with shaders/sunDepth.vsh and sunDepth.psh, into one
// 32-bit float a texel, with a depth picture of their own for the card's depth test. A star system's SECOND SUN casts shadows too (ruled
// 2026-12-08: "We want both suns to cast shadows"): its picture is the shadow picture's twin, drawn along its own rays, and is made only
// when a level has one (SunPictures_MakeSecond; added 2026-12-15).
//
// WHY THIS FILE. With Direct3D 9, sun_light.cpp makes and draws both pictures with the card's own calls (HavePicture, MakePicture). With any
// other renderer it asks these instead, and each program answers with its own: avp_gl (and the Windows OpenGL program) with OpenGL
// (render_gl_sun_pictures.cpp), and avp_headless with none (render_null_sun_pictures.cpp): it draws nothing, so it has no pictures and no sun's
// pass, as a Windows run with -renderheadless has none.
//
// A PICTURE HERE comes in two forms. SunPictures_Picture gives the pointer the game hands about, as sun_light.h hands Direct3D 9's pictures
// about (IDirect3DTexture9 *, which names a type and is never one of Direct3D's with these renderers): for OpenGL it is render_gl_targets.h's
// GLTarget_PictureHandle. SunPictures_ForThePasses gives the same picture as the renderer's whole-screen passes read it (render_seam.h
// ScreenPicture, as render_screen_passes.h's RenderSeam_TargetPicture gives a target's picture): for OpenGL that is its texture.

#ifndef SUN_PICTURES_H
#define SUN_PICTURES_H

struct IDirect3DTexture9;
struct SunCasterRun;

// Which picture
enum SunPictureWhich
{
	kSunPictureShadow = 0,   // along the sun's rays
	kSunPictureSky = 1,      // straight down
	kSunPictureSecond = 2,   // along the second sun's rays (SunPictures_MakeSecond)
	kSunPictures = 3
};

// Makes both pictures, each a square this many texels a side, with their own depth: shadowSide for the shadow picture, skySide for the sky
// picture. True when both are there (made now or before, at these sides). False, and the log says why, when the renderer can't make them.
bool SunPictures_Make(int shadowSide, int skySide);

// Makes the second sun's picture, at the shadow picture's side and with a depth of its own, once SunPictures_Make has made the two: only a
// star system with a second sun asks for it. True when it is there. False, and the log says why, when the renderer can't make it; the two
// are kept. SunPictures_Make gives it back with the two, whenever it makes them again.
bool SunPictures_MakeSecond();

// Draws the sun's casters into one picture, seen along lines (SunSums::SunView's three lines, sunDepth.vsh's SunView): cleared to 1 first, no
// wall on any ray, and then each run drawn with its own texture (a solid run with none). What the card draws to, and how, is put back before
// this returns, whatever happened. False when the picture isn't made or the renderer refused the drawing.
bool SunPictures_Draw(int which, const float *lines, const SunCasterRun *runs, int count);

// The picture, as the pointer the game hands about (above). 0 when it isn't made.
IDirect3DTexture9 *SunPictures_Picture(int which);

// The same picture as the renderer's whole-screen passes read it (above). 0 when it isn't made.
void *SunPictures_ForThePasses(int which);

// Gives every picture back, and the casters' corners the renderer holds: at the renderer's end (render_gl.cpp ReleaseDirect3D, through
// SunLight_Release), and when sun_light.cpp gives up on one size to try the next
void SunPictures_Release();

#endif   // SUN_PICTURES_H
