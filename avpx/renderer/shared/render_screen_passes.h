// render_screen_passes.h: who draws the whole-screen passes (render_seam.h's Screen calls) in a game built without Direct3D 9, and the pictures
// they read. Written 2026-12-15 for the AvP port.
//
// WHY. The passes that light each pixel (light_passes.h) and the shoulder lamp ask a RenderBackend for their whole-screen drawing. With Direct3D 9
// that is RenderSeam_Direct3D9(). A game built without it is one of two programs, each with its own renderer: avp_gl draws with OpenGL
// (render_gl_screen_passes.cpp), and avp_headless draws nothing (render_null_screen_passes.cpp). The code that asks, d3d_render.cpp, is the same
// in both, so it asks through these calls, and each program answers them with its own.
//
// A TARGET here is one of the frame's pictures that are drawn into (render_gl_targets.h's GLTargetId: 0 is the screen), and its outputs 0 to 3
// are its colour pictures.

#ifndef RENDER_SCREEN_PASSES_H
#define RENDER_SCREEN_PASSES_H

#include "render_seam.h"

// The renderer for the whole-screen passes
RenderBackend &RenderSeam_ScreenPasses();

// One colour picture of a target, as the renderer above reads it (ScreenPicture, LightPassPictures). 0 for none.
void *RenderSeam_TargetPicture(int target, int output);

// A target, as the renderer above draws into it (ScreenTarget). Target 0 is the screen.
void *RenderSeam_Target(int target);

// Before a run of passes, keeps every setting of the card that the Screen calls change; after it, puts each back, draws on the target that was
// drawn on before, and leaves no stage reading a pass's picture. Direct3D 9's passes do the same with a state block. Keep says false when it
// can't, and then the passes are not drawn.
bool RenderSeam_KeepTheCard();
// RenderSeam_PutBackTheCard: puts back what RenderSeam_KeepTheCard kept.
void RenderSeam_PutBackTheCard();

// THE LIGHT TOTAL (pixel_lights.cpp's totalTexture): the target that LightPasses_DrawTotal adds every light up in, at this size. It is made the
// first time it's asked for, and made again when the size changes. 0 when it can't be made: the log says why, and it isn't tried again at that
// size. RenderSeam_ForgetTheLightTotal gives it back, at the renderer's end.
int RenderSeam_LightTotal(int width, int height);
// RenderSeam_ForgetTheLightTotal: gives the light total's picture back (see above).
void RenderSeam_ForgetTheLightTotal();

// A BLACK HOLE'S PICTURES (pixel_lights.cpp's frameNow and HoleGasPicture; added 2026-12-15 for the AvP port), for light_passes.cpp's sun pass
// and the sky's bodies, each as the renderer above reads it (ScreenPicture), 0 for none:
// - RenderSeam_FrameCopy: the frame as drawn so far, copied now into a picture of its own (Direct3D's StretchRect of the screen), at this size,
//   which must be the frame's. 0, and the log says why once, when it isn't or the copy can't be made. The same picture is copied into again on
//   the next call, so a pass reads the copy made last.
// - RenderSeam_HoleGasPicture: the gas round a black hole (hole_gas.h), made the first time it is asked for; a picture of one texel of plain
//   gas when the whole one can't be made.
// RenderSeam_ForgetThePassPictures gives both back, at the renderer's end.
void *RenderSeam_FrameCopy(unsigned int width, unsigned int height);
// RenderSeam_HoleGasPicture: the black hole's gas picture (see above).
void *RenderSeam_HoleGasPicture();
// RenderSeam_ForgetThePassPictures: gives the passes' pictures back (see above).
void RenderSeam_ForgetThePassPictures();

// THE PULSAR'S OWN PICTURE (pixel_lights.cpp's bodyPicture; added 2026-12-15 for the AvP port), for the pulsar's own lens (sun_light.cpp, THE
// PULSAR'S OWN LENS): a picture the frame's size, which the pulsar's ball is drawn into on its own, and which the lens pass reads
// (light_passes.cpp, LightPasses_LensBody).
// - RenderSeam_BodyPictureBegin: from now on the passes draw into that picture, emptied first. It is made the first time it is asked for at
//   this size, which must be the frame's. False, and the log says why once, when it isn't, or the picture can't be made or drawn into: the
//   passes then still draw where they did.
// - RenderSeam_BodyPictureEnd: the passes draw where they did before Begin again. Gives the picture, as the renderer above reads it
//   (ScreenPicture); 0 when no Begin came before it.
// RenderSeam_ForgetThePassPictures gives it back with the two above, at the renderer's end.
bool RenderSeam_BodyPictureBegin(unsigned int width, unsigned int height);
// RenderSeam_BodyPictureEnd: ends the pulsar's own picture and gives it (see above).
void *RenderSeam_BodyPictureEnd();

// THE LEVEL EDITOR'S SKY (d3d_render.cpp DrawTheSkyBehindTheEditor; added 2026-12-19 for the AvP port). The editor draws its views with the
// classic lighting, so the frame has no surface pictures for the sun's pass. In their place this makes two pictures the frame's size, as
// Direct3D 9's side makes them:
// - the picture of what is DRAWN, given back: black with alpha 1 wherever the level wrote depth on this frame, black with alpha 0 on the sky.
//   The sun's pass reads it as the colours and as the normals, so the walls take no light and only the sky gets the sun and the bodies;
// - a picture of how far each pixel is, in *distance: 0 everywhere, so no air's haze is put on the walls.
// They are made the first time they are asked for and made again when the frame's size changes; the frame must be that size. 0, and the log
// says why once, when it isn't, or the pictures can't be made or drawn. RenderSeam_ForgetThePassPictures gives them back with the others.
void *RenderSeam_EditorDrawnPictures(unsigned int width, unsigned int height, void **distance);

// A PICTURE READ ANOTHER WAY than ScreenPicture's, which is point sampled and held at its edges, from the next rectangle on, until
// ScreenStopReading takes the stage off (added 2026-12-15 for the AvP port):
// - RenderSeam_ScreenPictureAs: smooth or point sampled, and repeated or held at its edges across and down (Direct3D's ADDRESSU and ADDRESSV).
//   Held across and repeated down is not one of the ways, and is read held both ways.
// - RenderSeam_ScreenGamePicture: the same, for one of the game's own pictures.
// - RenderSeam_ScreenGamePictureWithCopies: one of the game's own pictures, smooth, repeated across and held at its top and bottom, read through its
//   smaller copies, blended (Direct3D's MIPFILTER LINEAR): a sky body's picture and its clouds', round its globe, as pixel_lights.cpp reads them.
void RenderSeam_ScreenPictureAs(uint32_t stage, void *picture, bool smooth, bool repeatedAcross, bool repeatedDown);
// RenderSeam_ScreenGamePicture: one of the game's own pictures on a stage for the next rectangle, read as asked (see above).
void RenderSeam_ScreenGamePicture(uint32_t stage, texID_t picture, bool smooth, bool repeatedAcross, bool repeatedDown);
// RenderSeam_ScreenGamePictureWithCopies: the same, read through its smaller copies (see above).
void RenderSeam_ScreenGamePictureWithCopies(uint32_t stage, texID_t picture);

// The next rectangle is put IN PLACE of what is drawn there as far as its alpha says: its colour, plus what was there times one less its
// alpha (Direct3D's SRCBLEND ONE with DESTBLEND INVSRCALPHA), red, green and blue only, the alpha left as it was. A black hole hides the sky
// behind it this way. Set after ScreenState, which it changes; RenderSeam_PutBackTheCard puts it back. (Added 2026-12-15 for the AvP port.)
void RenderSeam_ScreenHides();

// The next rectangle is ADDED onto what is drawn (one and one, as ScreenState's adding), red, green and blue only, the alpha left as it was: a
// sky body's eclipse and the aurora are added this way. Set after ScreenState, which it changes; RenderSeam_PutBackTheCard puts it back.
// (Added 2026-12-15 for the AvP port.)
void RenderSeam_ScreenAddsColourOnly();

// WHAT d3d_render.cpp HOLDS FOR THESE PASSES, with any renderer but Direct3D 9:
// - the target of the surface pictures (0 how far away each pixel is, 1 which way it faces, 2 its colour), made if it can be: 0 when it can't;
// - whether the pictures in it were drawn on this frame (surfacePicturesAreFromThisFrame);
// - a shadow's soft edge, the two numbers ToyAddLight gives Direct3D 9's pass: how wide, in pixels up close, and how far away it stays that wide.
int ToyShadows_SurfacePicturesGL();
// ToyShadows_SurfacePicturesAreFromThisFrame: whether the surface pictures were drawn this frame (see above).
bool ToyShadows_SurfacePicturesAreFromThisFrame();
// ToyShadows_SoftEdge: a shadow's soft edge (see above).
void ToyShadows_SoftEdge(float *width, float *staysWideTo);

#endif   // RENDER_SCREEN_PASSES_H
