// light_passes.h: the per-pixel lights' whole-screen passes, asked of any renderer through the seam (render_seam.h). Written 2026-12-15 for the
// AvP port: these four passes were in pixel_lights.cpp (the seam's copies of its own passes, since 2026-12-03), and are moved here so that a
// renderer other than Direct3D 9 can draw them. pixel_lights.cpp is Direct3D 9's own file, and the only one that builds with it.
//
// WHAT THEY ARE. pixel_lights.cpp says how the lights are worked out from the surface pictures. Each pass here is one rectangle over the screen,
// or the part of it the scissor leaves, drawn with one of the game's shader pairs, reading the pictures the frame made:
//   LightPasses_DrawTotal       every light's share added up at each pixel, into the light total (once a frame, before any light reads it)
//   LightPasses_AddShareToMask  a light baked into the walls: its share added to the mask, on the pixels the stencil marked as its shadow
//   LightPasses_AddLight        a light added per pixel: its light on each pixel, as the total and the mask allow
//   LightPasses_AddLampGlint    the wet glint where the painted shoulder lamp lands
//   LightPasses_AddSun          the sun's light and shadow on each pixel, and on the sky the star itself and all round it (added 2026-12-15:
//                               pixel_lights.cpp's PixelLights_AddSun; with any renderer but Direct3D 9 its black hole too, with its copy of
//                               the frame and its pictures of the clouds and the hole's gas, modified 2026-12-15 for the AvP port)
//   LightPasses_AddSkyBodies    a star system's other bodies on the sky, and the eclipse's look (added 2026-12-15, with any renderer but
//                               Direct3D 9: pixel_lights.cpp's PixelLights_AddSkyBodies)
//   LightPasses_AddAurora       the aurora on the sky (added 2026-12-15, with any renderer but Direct3D 9: pixel_lights.cpp's PixelLights_AddAurora)
//   LightPasses_LensBody        the pulsar's own lens: its own picture bent round a black hole, and its jets (added 2026-12-15, with any renderer
//                               but Direct3D 9: pixel_lights.cpp's PixelLights_LensBody)
// Each asks the renderer given for exactly what pixel_lights.cpp's own passes ask of Direct3D 9, in the same order and with the same numbers.
//
// A PICTURE HERE is the renderer's own, as render_seam.h says: a Direct3D 9 texture (and a surface, to draw into) for that renderer, and for the
// OpenGL one what render_screen_passes.h gives for a picture of its framebuffers.

#ifndef LIGHT_PASSES_H
#define LIGHT_PASSES_H

#include "render_seam.h"   // RenderBackend; RECT

// Where each number is in a light on the list (kToyLightFloats, d3d_render.h)
enum
{
	kLightRange = 3,
	kLightRed = 4,
	kLightGreen = 5,
	kLightBlue = 6,
	kLightKind = 7,
	kLightLook = 8
};

// What a light's kind number means for one added per pixel, and the shapes in lightShapes.fxh
static const float kKindAddedPerPixel = 2.0f;

// What a light's look says: 0 is a flare, 1 is any other light, and this is the marine's shoulder lamp
static const float kLookCone = 2.0f;
// kShapeGame: lightShapes.fxh's shape for a light of the game's own kind.
static const float kShapeGame = 1.0f;
// kShapeFlare: its shape for a flare.
static const float kShapeFlare = 2.0f;
// kShapeCone: its shape for the marine's shoulder lamp, a cone.
static const float kShapeCone = 3.0f;

// Which sampler each picture goes on, as lightShapes.fxh, lightShare.psh and lightOne.psh expect. The sun's pass reads its two pictures on
// the samplers of the total and the mask, which it doesn't read (sunPass.fxh: SunPicture and SkyPicture, as pixel_lights.cpp puts them there)
enum
{
	kSamplerDepth = 0,
	kSamplerNormals = 1,
	kSamplerColours = 2,
	kSamplerTotals = 3,
	kSamplerMask = 4,
	kNumSamplers = 5,

	kSamplerSunPicture = kSamplerTotals,
	kSamplerSkyPicture = kSamplerMask
};

// The pictures the passes read and draw into, each the renderer's own. 0 for one a pass doesn't need.
struct LightPassPictures
{
	void *depth;          // how far away each pixel is
	void *normals;        // which way each pixel faces
	void *colours;        // each pixel's texture colour, with an alpha of 1 where a surface is
	void *totals;         // the light total, read by the passes after LightPasses_DrawTotal
	void *totalsTarget;   // the light total, drawn into by LightPasses_DrawTotal
	unsigned int width;   // the light total's size, which is the screen's
	unsigned int height;
};

// Adds up all the lights at each pixel into the light total. lights is the frame's list of chosen lights (kToyLightFloats numbers each),
// reachesScreen says which reach the screen at all, and reach which rectangle each of those can light. The total is left as the picture drawn
// into, so the caller sets the next one. Gives back how many screens' worth of pixels the lights' rectangles came to.
float LightPasses_DrawTotal(RenderBackend &renderer, const LightPassPictures &pictures, const float *lights, int numLights, const RECT *reach,
	const bool *reachesScreen);

// A light baked into the walls: on every pixel the stencil has marked, adds its share to the mask being drawn into. strength is how much of its
// share to take (1 for an ordinary shadow). Gives back the renderer's answer to the rectangle (an HRESULT).
long LightPasses_AddShareToMask(RenderBackend &renderer, const LightPassPictures &pictures, const float *light, float strength);

// A light added per pixel, onto the picture being drawn into: mask says how much of each pixel it may light, softWidth and softStaysWideTo
// how its shadows' edges are softened (lightOne.psh)
void LightPasses_AddLight(RenderBackend &renderer, const LightPassPictures &pictures, void *mask, const float *light, float softWidth,
	float softStaysWideTo);

// The glint where the painted shoulder lamp lands, onto the picture being drawn into. lampSwingSpotPlace is lightLampShine.psh's four lines.
// Nothing is drawn when its shader isn't there.
void LightPasses_AddLampGlint(RenderBackend &renderer, const LightPassPictures &pictures, const float *lampSwingSpotPlace);

// The sun's light and shadow, added onto the picture being drawn into, from the surface pictures (depth, normals, colours) and the sun's two
// pictures, each the renderer's own: sunPicture along the sun's rays, skyPicture straight down (sun_light.h). waysColourPictureLines is
// SunLight_ForThisFrame's kSunNumbers numbers (c1 to c10), skyLook SunLight_SkyLook's (c11 on). Nothing is drawn when the shader isn't there.
void LightPasses_AddSun(RenderBackend &renderer, const LightPassPictures &pictures, void *sunPicture, void *skyPicture,
	const float *waysColourPictureLines, const float *skyLook);

#ifndef USE_D3D9
// A STAR SYSTEM'S OTHER BODIES ON THE SKY and THE AURORA, with any renderer but Direct3D 9 (added 2026-12-15 for the AvP port), as
// pixel_lights.cpp's PixelLights_AddSkyBodies and PixelLights_AddAurora draw them, which say what each number is. sun_light.cpp works the
// numbers out for every renderer (DrawTheSystemsBodies, DrawTheAurora). Every picture here is the renderer's own as the passes read it, but
// a planet's picture and its clouds' (wraps and clouds, one for each body), which are the game's own, MISSING_TEXTURE for none.
// secondSunPicture is 0 while the renderer makes no picture for the second sun. Direct3D 9 draws these with its own passes, so they are not
// in its program.
void LightPasses_AddSkyBodies(RenderBackend &renderer, const LightPassPictures &pictures, const float *lines, int count, void *skyPicture,
	const float *skyNumbers, void *secondSunPicture, const float *secondSunNumbers, const float *ownPicture, unsigned int pulsarsAt,
	unsigned int lookAfter, const texID_t *wraps, const texID_t *clouds, unsigned int holesAt, const float *holeNumbers, unsigned int ringAt,
	const float *ringNumbers);
// LightPasses_AddAurora: the aurora on the sky (see above).
void LightPasses_AddAurora(RenderBackend &renderer, const LightPassPictures &pictures, const float *numbers);
// THE PULSAR'S OWN LENS (added 2026-12-15 for the AvP port), as pixel_lights.cpp's PixelLights_LensBody draws it, which says what is read:
// the pulsar's own picture (render_screen_passes.h, RenderSeam_BodyPictureEnd) bent round the black hole, and its jets drawn, ADDED onto what
// is there, red, green and blue only. numbers is sun_light.cpp's PulsarLensNumbers, lightLensBody.psh's c1 to c7. Nothing is drawn without
// its shader or the picture.
void LightPasses_LensBody(RenderBackend &renderer, const LightPassPictures &pictures, const float *numbers, void *bodyPicture);
#endif

#endif   // LIGHT_PASSES_H
