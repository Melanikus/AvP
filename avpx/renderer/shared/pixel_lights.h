// Lighting each pixel from the surface pictures. Written 2026-11-04 for the AvP port.
// See pixel_lights.cpp for how it works. Include this after 3dc.h and kshape.h, which it takes LIGHTBLOCK and RENDERVERTEX from.

#ifndef PIXEL_LIGHTS_H
#define PIXEL_LIGHTS_H

// The Direct3D 9 things these functions take, named only, so a file that includes this for the game's side of it needs no Direct3D
// (Modified 2026-12-15 for the AvP port: this was #include <d3d9.h>). RECT and HRESULT come from os_header.h.
#include "os_header.h"
struct IDirect3DDevice9;
struct IDirect3DTexture9;
// LPDIRECT3DDEVICE9: Direct3D 9's name for a pointer to the device, named here only, so this header needs no DirectX header.
typedef struct IDirect3DDevice9 *LPDIRECT3DDEVICE9;

// Whether lights can be worked out from the pictures, making what's needed the first time it's asked. If this is false, no light may leave
// the game's own lighting, because nothing here would add it back.
bool PixelLights_Ready(LPDIRECT3DDEVICE9 device);

// Gives back what's held on the graphics card, which has to go whenever the device resets. It's made again when next needed.
void PixelLights_Release();

// Adds up all the lights at each pixel, once a frame, after the surface pictures are drawn and before any light reads them. lights is the
// frame's list of chosen lights, kToyLightFloats numbers each. reachesScreen says which of them reach the screen at all, and reach says which
// rectangle of it each of those can light. This changes which picture is being drawn on, so the caller sets that next. It gives back how many
// screens' worth of pixels all the lights' rectangles came to, which is what this costs.
float PixelLights_DrawTotal(LPDIRECT3DDEVICE9 device, const float *lights, int numLights, const RECT *reach, const bool *reachesScreen, IDirect3DTexture9 *depth);

// For a light baked into the walls: on every pixel the stencil has marked, adds this light's share to the mask being drawn on.
// strength is how much of its share to take, which is 1 for an ordinary shadow. Says whether the card took it.
HRESULT PixelLights_AddShareToMask(LPDIRECT3DDEVICE9 device, const float *light, float strength, IDirect3DTexture9 *depth);

// For a light added per pixel: adds its light to the picture being drawn on, wherever the mask says it isn't blocked. softWidth and
// softStaysWideTo say how soft the shadow's edge is: its width in pixels up close, and how far away it stays that wide.
void PixelLights_AddLampGlint(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, const float *lampSwingSpotPlace);

// The sun's light over the whole screen (sun_light.h; added 2026-12-05 for the AvP port): six lines of four numbers for lightSun.psh's
// registers c1 to c6, and the sun's shadow picture. Does nothing until the per-pixel lights' own pictures are there.
void PixelLights_AddSun(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, IDirect3DTexture9 *sunPicture, IDirect3DTexture9 *skyPicture, const float *waysColourPictureLines, const float *skyLook);
// A star system's other bodies on the sky (sun_light.cpp, THE STAR SYSTEM'S OTHER BODIES ON THE SKY; a proof, added 2026-12-08 for the AvP
// port): count bodies, each kSkyBodyNumbers numbers (sun_light.h) for lightSkyBody.psh's registers c1 to c7 and c17 to c20 (the sun's disc
// behind it and an eclipse's look), drawn in that order. A star
// after the second sun lights what is under the open sky: the sky picture and its sixteen numbers, c8 to c11. The second sun casts its own
// shadows: its shadow picture and sixteen numbers, c12 to c15, or no picture (second_sun.h; added 2026-12-08 for the AvP port, star system slice 5).
// ownPicture: four numbers for c16 (THE PULSAR'S OWN LENS, pixel_lights.cpp), all 0 but on the pulsar's own picture. pulsarsAt: one bit for
// each body that is one of the star system's pulsars, drawn by its own shader (lightSkyPulsar.psh), body n's bit 1 << n (0 for none). lookAfter: one bit for each body after whose
// pass the eclipse's look's pass is drawn (lightSkyEclipse.psh; sun_light.cpp, EclipseSums::LookPassAfter), body n's bit 1 << n.
// wraps and clouds (added 2026-12-14): each body's picture for s3 and its clouds' for s5, 0 for none (sun_light.cpp, THE PICTURE AND THE AIR)
// ringAt and ringNumbers (a proof, added 2026-12-29): the one bit of the planet that wears a ring (sky_ring.h), and SkyRing::kNumbers numbers for lightSkyRing.psh's c40 to c59
void PixelLights_AddSkyBodies(LPDIRECT3DDEVICE9 device, IDirect3DTexture9 *depth, const float *lines, int count, IDirect3DTexture9 *skyPicture, const float *skyNumbers,
	IDirect3DTexture9 *secondSunPicture, const float *secondSunNumbers, const float *ownPicture, unsigned int pulsarsAt, unsigned int lookAfter,
	IDirect3DTexture9 *const *wraps, IDirect3DTexture9 *const *clouds, unsigned int holesAt, const float *holeNumbers, unsigned int ringAt, const float *ringNumbers);
// THE PULSAR'S OWN LENS (pixel_lights.cpp): the pulsar's own picture, drawn on between Begin (false: not this frame) and End,
// then bent round the hole and added to the frame by PixelLights_LensBody, with lightLensBody.psh's twenty-eight numbers (c1 to c7)
bool PixelLights_BodyPictureBegin(LPDIRECT3DDEVICE9 device);
// PixelLights_BodyPictureEnd: ends the pulsar's own picture and puts back the screen drawn on before (see above).
void PixelLights_BodyPictureEnd(LPDIRECT3DDEVICE9 device);
// PixelLights_LensBody: the pulsar bent round the black hole and added to the frame (see above).
void PixelLights_LensBody(LPDIRECT3DDEVICE9 device, const float *numbers);
// THE AURORA (avpx/game/weather-water/aurora_sums.h, sun_light.cpp DrawTheAurora): its pass over the whole screen, on the sky only, added to the frame, with
// lightSkyAurora.psh's thirty-two numbers (c1 to c8)
void PixelLights_AddAurora(LPDIRECT3DDEVICE9 device, const float *numbers);
// PixelLights_AddLight: one light added per pixel onto the frame, less what its shadows block (the mask), with soft shadow edges.
void PixelLights_AddLight(LPDIRECT3DDEVICE9 device, const float *light, IDirect3DTexture9 *mask, IDirect3DTexture9 *depth, float softWidth, float softStaysWideTo);

// Sends the lamp's look (c26 and c27: LampCone and LampFall in lightShapes.fxh) to the shader that's ready, for a shader drawn outside this file that
// draws the lamp's cone too: the water lit per pixel (d3d_render.cpp). The same numbers the light shaders here are sent, from the same one place
// (added 2026-12-05 for the AvP port)
void PixelLights_SetLampLook(LPDIRECT3DDEVICE9 device);

// LightSourcesInRangeOfObject tells this which lights it left out of the object it's working on, because they're being added per pixel.
// These three are kshape.cpp's, so every renderer has them (moved there from this file 2026-12-15 for the AvP port).
void PixelLights_ForgetLeftOut();
// PixelLights_NoteLeftOut: notes a light that was left out of the game's own sum because it is added per pixel.
void PixelLights_NoteLeftOut(LIGHTBLOCK *light);

// A polygon you can see through isn't in the surface pictures, so per-pixel lights never reach it. This gives one corner of it back the
// lights its object left out, as the game would have given them. vertexNumber is the corner's place in its shape.
void PixelLights_LightSeeThroughCorner(RENDERVERTEX *corner, int vertexNumber);

// The sky alone (d3d_render.cpp DrawTheSkyBehindTheEditor; the level editor's): while a picture of what is drawn is set, the sun's side reads
// it in place of the surface pictures; 0 to set it back
void PixelLights_SkyOnly(IDirect3DTexture9 *drawn);

#endif
