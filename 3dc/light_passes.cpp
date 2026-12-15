// light_passes.cpp: the per-pixel lights' whole-screen passes, asked of any renderer through the seam. Written 2026-12-15 for the AvP port,
// from pixel_lights.cpp's seam copies of its passes (2026-12-03). light_passes.h says what each pass is; pixel_lights.cpp says how the lights
// are worked out, and its own passes are the reference these are measured against.
//
// ONE THING THE SEAM COPIES DIDN'T HAVE. pixel_lights.cpp's SetScreenConstant gained a second number on 2026-12-08, ViewOnPicture (c200, read by
// lightShapes.fxh), and the copies were never given it: with -rendernew they left c200 as the last Direct3D pass had set it. ScreenNumbers
// below sets both, as SetScreenConstant does.

#include "3dc.h"
#include "inline.h"
#include "module.h"         // MODULE, which d3d_render.h names
#include "light_passes.h"
#include "render_common.h"   // d3d: the effects and the projection, on every system
#ifdef USE_D3D9
#include "d3_func.h"
#endif
#include "d3d_render.h"      // kToyLightFloats, kToyLightAim, kToyMostLights, LightOnListIsDark
#include "shoulder_lamp.h"   // ShoulderLamp_LightNumbers
#include "pixel_look.h"      // PixelLook_Numbers
#include "ShaderManager.h"   // kNullEffectID
#include "logstring.h"
#include "render_seam.h"     // RenderSeam_DropLight
#include "sun_light.h"       // kSunNumbers, SunSums::kSkyLookNumbers: how many numbers the sun's pass sends

#include <string>

bool R_EditorLaterViewBox(int box[4]);   // d3d_render.cpp (renderer.h): the level editor's ground inset, while it is drawn

namespace
{
	float Largest(float a, float b, float c)
	{
		float const larger = (a > b) ? a : b;
		return (larger > c) ? larger : c;
	}

	// What the shaders need to turn a pixel into a place (lightShapes.fxh PositionHere): c0, and c200 to put a look back on the picture. The same
	// sums as pixel_lights.cpp's SetScreenConstant, which says why each is what it is; keep the two alike.
	void ScreenNumbers(RenderBackend &renderer, const LightPassPictures &pictures)
	{
		float screen[4] =
		{
			1.0f / (float)pictures.width, 1.0f / (float)pictures.height,
			1.0f / d3d.matProjection._11, 1.0f / d3d.matProjection._22,
		};

		int box[4];
		float view[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

		if (R_EditorLaterViewBox(box))
		{
			float const across = (float)box[2] + 2.0f * (float)box[0], down = (float)box[3] + 2.0f * (float)box[1];

			screen[0] = 1.0f / across;
			screen[1] = 1.0f / down;
			screen[2] = screen[2] * across / (float)box[2];
			screen[3] = screen[3] * down / (float)box[3];

			view[0] = across / (float)pictures.width;
			view[1] = down / (float)pictures.height;
			view[2] = (float)box[2] / across;
			view[3] = (float)box[3] / down;
		}

		renderer.ScreenConstants(0, screen, 1);
		renderer.ScreenConstants(200, view, 1);
	}

	// The lamp's look (LampCone and LampFall in lightShapes.fxh), sent to each light shader as it is made ready, so none draws with numbers left
	// from something else
	void LampLookNumbers(RenderBackend &renderer)
	{
		float look[8];

		ShoulderLamp_LightNumbers(look);
		renderer.ScreenConstants(26, look, 2);
	}

	void SayTheLightsGoThrough()
	{
		static bool said = false;

		if (!said)
		{
			said = true;
			LogString(std::string("render seam: the per-pixel lights go through the seam") +
				(RenderSeam_DropLight ? " (-renderdroplight: every other light left out of the total)" : ""));
		}
	}
}

float LightPasses_DrawTotal(RenderBackend &renderer, const LightPassPictures &pictures, const float *lights, int numLights, const RECT *reach,
	const bool *reachesScreen)
{
	if (pictures.width == 0 || pictures.height == 0)
	{
		return 0.0f;
	}

	SayTheLightsGoThrough();
	renderer.ScreenTarget(pictures.totalsTarget);
	renderer.ScreenScissorOn(false);
	renderer.ScreenClear();
	renderer.ScreenShader(d3d.lightTotalEffect);
	ScreenNumbers(renderer, pictures);
	LampLookNumbers(renderer);
	renderer.ScreenPicture(kSamplerDepth, pictures.depth);
	renderer.ScreenPicture(kSamplerNormals, pictures.normals);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	renderer.ScreenState(false, true);
	renderer.ScreenScissorOn(true);

	double pixelsAsked = 0.0;
	unsigned int lightsSeen = 0;

	for (int i = 0; i < numLights && i < kToyMostLights; i++)
	{
		float const *light = &lights[i * kToyLightFloats];

		if (LightOnListIsDark(light) || !reachesScreen[i] || reach[i].right <= reach[i].left || reach[i].bottom <= reach[i].top)
		{
			continue;
		}

		if (RenderSeam_DropLight && (lightsSeen++ & 1u))
		{
			continue;
		}

		// see lightTotal.psh for what each of these is. A light's three colours hold its colour times its brightness, so the brightest of them is its
		// brightness. For a baked light, the average of the three is what a wall's picture really holds of it.
		bool const perPixel = light[kLightKind] == kKindAddedPerPixel;
		float const constants[2 * 4] =
		{
			light[0], light[1], light[2], 1.0f / light[kLightRange],
			perPixel ? Largest(light[kLightRed], light[kLightGreen], light[kLightBlue]) : (light[kLightRed] + light[kLightGreen] + light[kLightBlue]) / 3.0f,
			perPixel ? ((light[kLightLook] == 0.0f) ? kShapeFlare : (light[kLightLook] == kLookCone) ? kShapeCone : kShapeGame) : light[kLightKind],
			perPixel ? 1.0f : 0.0f,
			0.0f,
		};

		renderer.ScreenScissorPart(reach[i]);
		renderer.ScreenConstants(1, constants, 2);

		// each lamp points its own way
		if (perPixel && light[kLightLook] == kLookCone)
		{
			renderer.ScreenConstants(25, &light[kToyLightAim], 1);
		}

		renderer.ScreenRectangle();
		pixelsAsked += (double)(reach[i].right - reach[i].left) * (double)(reach[i].bottom - reach[i].top);
	}

	renderer.ScreenScissorOn(false);
	renderer.ScreenStopReading(kNumSamplers);

	return (float)(pixelsAsked / ((double)pictures.width * (double)pictures.height));
}

long LightPasses_AddShareToMask(RenderBackend &renderer, const LightPassPictures &pictures, const float *light, float strength)
{
	// see lightShare.psh for what each of these is
	float const constants[2 * 4] =
	{
		light[0], light[1], light[2], 1.0f / light[kLightRange],
		(light[kLightRed] + light[kLightGreen] + light[kLightBlue]) / 3.0f, light[kLightKind], strength, 0.0f,
	};

	renderer.ScreenShader(d3d.lightShareEffect);
	ScreenNumbers(renderer, pictures);
	LampLookNumbers(renderer);
	renderer.ScreenConstants(1, constants, 2);
	renderer.ScreenPicture(kSamplerDepth, pictures.depth);
	renderer.ScreenPicture(kSamplerNormals, pictures.normals);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	renderer.ScreenPicture(kSamplerTotals, pictures.totals);
	renderer.ScreenState(true, true);

	long const result = renderer.ScreenRectangle();

	renderer.ScreenStopReading(kNumSamplers);
	return result;
}

void LightPasses_AddLight(RenderBackend &renderer, const LightPassPictures &pictures, void *mask, const float *light, float softWidth,
	float softStaysWideTo)
{
	// a light's three colours hold its colour times its brightness, so dividing by the brightest gives its colour alone
	float const bright = Largest(light[kLightRed], light[kLightGreen], light[kLightBlue]);
	float const perBright = (bright > 0.0f) ? 1.0f / bright : 0.0f;

	// how the light looks, for this run of the game (pixel_look.h)
	float look[4];
	PixelLook_Numbers(look);

	// see lightOne.psh for what each of these is
	float const constants[5 * 4] =
	{
		light[0], light[1], light[2], 1.0f / light[kLightRange],
		light[kLightRed] * perBright, light[kLightGreen] * perBright, light[kLightBlue] * perBright, 0.0f,
		softWidth, softStaysWideTo, 0.0f, 0.0f,
		bright, (light[kLightLook] == 0.0f) ? 0.0f : 1.0f, (light[kLightLook] == kLookCone) ? 1.0f : 0.0f, 0.0f,
		look[0], look[1], look[2], 0.0f,
	};

	renderer.ScreenShader(d3d.lightOneEffect);
	ScreenNumbers(renderer, pictures);
	LampLookNumbers(renderer);
	renderer.ScreenConstants(1, constants, 5);
	renderer.ScreenConstants(25, &light[kToyLightAim], 1);
	renderer.ScreenPicture(kSamplerDepth, pictures.depth);
	renderer.ScreenPicture(kSamplerNormals, pictures.normals);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	renderer.ScreenPicture(kSamplerTotals, pictures.totals);
	renderer.ScreenPicture(kSamplerMask, mask);
	renderer.ScreenState(false, true);
	renderer.ScreenRectangle();
	renderer.ScreenStopReading(kNumSamplers);
}

void LightPasses_AddLampGlint(RenderBackend &renderer, const LightPassPictures &pictures, const float *lampSwingSpotPlace)
{
	if (d3d.lightLampShineEffect == kNullEffectID)
	{
		return;
	}

	renderer.ScreenShader(d3d.lightLampShineEffect);
	ScreenNumbers(renderer, pictures);
	renderer.ScreenConstants(1, lampSwingSpotPlace, 4);
	renderer.ScreenPicture(kSamplerDepth, pictures.depth);
	renderer.ScreenPicture(kSamplerNormals, pictures.normals);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	renderer.ScreenScissorOn(false);
	renderer.ScreenState(false, true);
	renderer.ScreenRectangle();
	renderer.ScreenStopReading(kNumSamplers);
}

// The sun's pass (added 2026-12-15 for the AvP port), as pixel_lights.cpp's PixelLights_AddSun asks Direct3D 9 for it: the sun's shader, the
// screen's numbers, the sun's ten lines in c1 to c10 and the sky's look from c11 on, the three surface pictures and the sun's two, the scissor
// off, and added onto what is there. Not here (light_passes.h): a black hole's own shader and its copy of the frame, and the pictures of the
// clouds in a lattice and of the hole's gas, which pixel_lights.cpp puts on samplers past these five.
void LightPasses_AddSun(RenderBackend &renderer, const LightPassPictures &pictures, void *sunPicture, void *skyPicture,
	const float *waysColourPictureLines, const float *skyLook)
{
	if (d3d.lightSunEffect == kNullEffectID || !waysColourPictureLines || !skyLook)
	{
		return;
	}

	renderer.ScreenShader(d3d.lightSunEffect);
	ScreenNumbers(renderer, pictures);
	renderer.ScreenConstants(1, waysColourPictureLines, kSunNumbers / 4);
	renderer.ScreenConstants(11, skyLook, SunSums::kSkyLookNumbers / 4);
	renderer.ScreenPicture(kSamplerDepth, pictures.depth);
	renderer.ScreenPicture(kSamplerNormals, pictures.normals);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	renderer.ScreenPicture(kSamplerSunPicture, sunPicture);
	renderer.ScreenPicture(kSamplerSkyPicture, skyPicture);
	renderer.ScreenScissorOn(false);
	renderer.ScreenState(false, true);
	renderer.ScreenRectangle();
	renderer.ScreenStopReading(kNumSamplers);
}
