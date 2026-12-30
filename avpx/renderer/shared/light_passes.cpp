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
#include "light_reach.h"     // LightReach_Box: a planet's ring's part of the screen (DrawSkyRingHalf)
#include "sky_ring.h"        // SkyRing::Bound (DrawSkyRingHalf)
#include "render_seam.h"     // RenderSeam_DropLight
#include "sun_light.h"       // kSunNumbers, SunSums::kSkyLookNumbers: how many numbers the sun's pass sends

#include <cstring>   // memcpy (DrawSkyRingHalf)
#include <string>

#ifndef USE_D3D9
#include "render_screen_passes.h"   // a black hole's pictures, and the ways a pass reads them (RenderSeam_FrameCopy and the rest)

texID_t SkyCloudsPicture();   // avpx/game/hud/d3d_hud.cpp: THE SKY'S CLOUDS, ours (d3d_hud.h)
#endif

bool R_EditorLaterViewBox(int box[4]);   // d3d_render.cpp (renderer.h): the level editor's ground inset, while it is drawn

#ifndef USE_D3D9
// What the passes keep to themselves with any renderer but Direct3D 9: the samplers past the five, and the copy of the frame for the bodies.
namespace
{
	// The stages the sun's pass reads past the five in light_passes.h, as pixel_lights.cpp puts them there for Direct3D 9: the sky's clouds
	// (sunPass.fxh), the copy of the frame (lightBend.fxh) and a black hole's gas (holeGas.fxh)
	const uint32_t kSamplerSunClouds = kNumSamplers;
	// kSamplerFrameNow: the copy of the frame, for a black hole's bending (lightBend.fxh).
	const uint32_t kSamplerFrameNow = kSamplerSunClouds + 1;
	// kSamplerHoleGas: a black hole's gas (holeGas.fxh).
	const uint32_t kSamplerHoleGas = kSamplerFrameNow + 1;
	// and the second sun's shadow picture, which the sky's bodies read (lightSkyBody.psh, s8), as pixel_lights.cpp puts it there
	const uint32_t kSamplerSecondSun = 8;

	// THE COPY OF THE FRAME FOR THE SKY'S BODIES (pixel_lights.cpp's frameNow and frameNowForBodies): the copy the sun's pass made for a black
	// hole, or one it made after it for a body in front of the sun or of another body; 0 for none on this frame. The bodies' pass reads it, and
	// sets it back to 0 when it is done.
	void *frameNowForBodies = 0;
	// frameNowForBodiesToldNo: the log has been told the bodies' copy could not be made (said once).
	bool frameNowForBodiesToldNo = false;
}
#endif

// The helpers every renderer's passes share.
namespace
{
	// Largest: the largest of three numbers.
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

	// SayTheLightsGoThrough: says once in the log that the per-pixel lights go through the seam (and that every other light is left out, with
	// -renderdroplight).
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

// LightPasses_DrawTotal: see light_passes.h.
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

// LightPasses_AddShareToMask: see light_passes.h.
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

// LightPasses_AddLight: see light_passes.h.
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

// LightPasses_AddLampGlint: see light_passes.h.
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
// off, and added onto what is there.
// A STAR THAT IS A BLACK HOLE, and the rest of the sky (modified 2026-12-15 for the AvP port), with any renderer but Direct3D 9, as
// pixel_lights.cpp draws them: lightHole.psh in place of lightSun.psh; a copy of the frame for its bending (c20's last number sent as 0, the
// bending off, on a frame with no copy); the pictures of the clouds and of the hole's gas; and the hole's colour put in place of the frame as far
// as its alpha says (render_screen_passes.h, RenderSeam_ScreenHides). The clouds' picture goes on for a star too: lightSun.psh's sky reads it.
// After the pass, a copy of the frame is made for the sky's bodies when one is in front of the sun or of another body, if the hole's pass made
// none (frameNowForBodies, at the top). Direct3D 9's own pass is pixel_lights.cpp's; its copy through this seam (-rendernew) is left as it was,
// without these, so Direct3D 9's game is the same to the byte (each part for the other renderers is under #ifndef USE_D3D9).
void LightPasses_AddSun(RenderBackend &renderer, const LightPassPictures &pictures, void *sunPicture, void *skyPicture,
	const float *waysColourPictureLines, const float *skyLook)
{
	if (d3d.lightSunEffect == kNullEffectID || !waysColourPictureLines || !skyLook)
	{
		return;
	}

#ifndef USE_D3D9
	bool const hole = SunLight_IsHole() && d3d.lightHoleEffect != kNullEffectID;
	void *const frameCopy = (hole && skyLook[SunSums::kSkyLookHole + 3] > 0.0f) ? RenderSeam_FrameCopy(pictures.width, pictures.height) : 0;

	frameNowForBodies = frameCopy;
	renderer.ScreenShader(hole ? d3d.lightHoleEffect : d3d.lightSunEffect);
#else
	renderer.ScreenShader(d3d.lightSunEffect);
#endif
	ScreenNumbers(renderer, pictures);
	renderer.ScreenConstants(1, waysColourPictureLines, kSunNumbers / 4);
	renderer.ScreenConstants(11, skyLook, SunSums::kSkyLookNumbers / 4);
#ifndef USE_D3D9
	// a black hole with no copy of the frame this frame is drawn with its bending off: its line sent again with the last number 0
	if (hole && !frameCopy)
	{
		float const noBending[4] = { skyLook[SunSums::kSkyLookHole], skyLook[SunSums::kSkyLookHole + 1], skyLook[SunSums::kSkyLookHole + 2], 0.0f };

		renderer.ScreenConstants(11 + SunSums::kSkyLookHole / 4, noBending, 1);
	}
#endif
	renderer.ScreenPicture(kSamplerDepth, pictures.depth);
	renderer.ScreenPicture(kSamplerNormals, pictures.normals);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	renderer.ScreenPicture(kSamplerSunPicture, sunPicture);
	renderer.ScreenPicture(kSamplerSkyPicture, skyPicture);
#ifndef USE_D3D9
	// the sky's cloud picture, smoothed and tiled; the copy of the frame, smoothed and held at its edges; the gas, smoothed, tiled round the disc
	// and held across it (pixel_lights.cpp sets the same on the same stages)
	RenderSeam_ScreenGamePicture(kSamplerSunClouds, SkyCloudsPicture(), true, true, true);

	if (frameCopy)
	{
		RenderSeam_ScreenPictureAs(kSamplerFrameNow, frameCopy, true, false, false);
	}

	if (hole)
	{
		RenderSeam_ScreenPictureAs(kSamplerHoleGas, RenderSeam_HoleGasPicture(), true, true, false);
	}
#endif
	renderer.ScreenScissorOn(false);
	renderer.ScreenState(false, true);
#ifndef USE_D3D9
	if (hole)
	{
		RenderSeam_ScreenHides();
	}
#endif
	renderer.ScreenRectangle();
	renderer.ScreenStopReading(kNumSamplers);
#ifndef USE_D3D9
	renderer.ScreenStopReading(kSamplerHoleGas + 1);   // and the three past them

	// a body in front of the sun, or of another body, is drawn over the sky the frame held behind it: a copy for the bodies' pass, if the
	// hole's pass made none
	if (!frameNowForBodies && (SunLight_SunCovered() > 0.0f || SunLight_BodiesOverlap()))
	{
		frameNowForBodies = RenderSeam_FrameCopy(pictures.width, pictures.height);

		if (!frameNowForBodies && !frameNowForBodiesToldNo)
		{
			LogString("sun: a body in front of the sun or of another body is drawn without the sky the frame held behind it (its own dark side "
					  "over the sun, and by day a farther body through it): the frame couldn't be copied (said once)");
			frameNowForBodiesToldNo = true;
		}
	}
#endif
}

#ifndef USE_D3D9
// A STAR SYSTEM'S OTHER BODIES ON THE SKY (added 2026-12-15 for the AvP port), as pixel_lights.cpp's PixelLights_AddSkyBodies asks Direct3D 9
// for them, which says what each number and picture is: the surface pictures, the sky picture and its numbers (c8 to c11), the second sun's
// picture and numbers (c12 to c15), c16, the copy of the frame and c21, then for each body its shader, its lines (c1 to c7, c17 to c20, c28 to
// c34) and its two pictures, drawn over the screen IN PLACE of what is there as far as its alpha says (RenderSeam_ScreenHides), and the
// eclipse's look ADDED after the bodies whose bit is set (RenderSeam_ScreenAddsColourOnly). A planet's picture and its clouds' are the game's
// own (MISSING_TEXTURE for none): smoothed, repeated across and held at the poles, and read through their smaller copies, as Direct3D 9 reads
// them (RenderSeam_ScreenGamePictureWithCopies). The copy of the frame is the one the sun's pass made this frame (frameNowForBodies, at the top),
// read point by point and held at its edges as Direct3D 9 reads it here; it is let go of at the end, as Direct3D 9's is.
// A PLANET'S RING, ONE HALF OF IT (avpx/game/weather-water/sky_ring.h; a proof, added 2026-12-29 for the AvP port), as pixel_lights.cpp's DrawSkyRingHalf
// asks Direct3D 9 for it: lightSkyRing.psh over the screen on the bodies' own blend, the planet's numbers already on c1 to c7, the ring's on c40 to
// c66, c40.w saying which half (0 the far one, before the planet's own pass, 1 the near one, after it)
// (pixel_lights.cpp says the scissor's part: inside the box the ring's bound gives, the whole screen with none, nothing for a box off the screen.
// width and height: the pictures' own, which the passes are drawn over)
static void DrawSkyRingHalf(RenderBackend &renderer, const float *bodyWay, const float *ringNumbers, bool nearHalf, uint32_t width, uint32_t height)
{
	float numbers[SkyRing::kNumbers];

	memcpy(numbers, ringNumbers, sizeof(numbers));
	numbers[3] = nearHalf ? 1.0f : 0.0f;

	float centre[3] = { 0.0f, 0.0f, 0.0f }, radius = 0.0f;
	bool const bounded = SkyRing::Bound(bodyWay, ringNumbers[1], centre, &radius);
	LightReachBox box = { -1.0f, 1.0f, -1.0f, 1.0f };

	if (bounded && !LightReach_Box(centre[0], centre[1], centre[2], radius, SkyRing::kNearest, d3d.matProjection._11, d3d.matProjection._22, &box))
	{
		return;
	}

	renderer.ScreenShader(d3d.skyRingEffect);
	renderer.ScreenConstants(40, numbers, SkyRing::kNumbers / 4);

	if (bounded)
	{
		RECT part;

		part.left   = (LONG)floor((box.left + 1.0f) * 0.5f * (float)width);
		part.right  = (LONG)ceil((box.right + 1.0f) * 0.5f * (float)width);
		part.top    = (LONG)floor((1.0f - box.top) * 0.5f * (float)height);
		part.bottom = (LONG)ceil((1.0f - box.bottom) * 0.5f * (float)height);
		renderer.ScreenScissorPart(part);
		renderer.ScreenScissorOn(true);
	}

	renderer.ScreenRectangle();

	if (bounded)
	{
		renderer.ScreenScissorOn(false);
	}
}

void LightPasses_AddSkyBodies(RenderBackend &renderer, const LightPassPictures &pictures, const float *lines, int count, void *skyPicture,
	const float *skyNumbers, void *secondSunPicture, const float *secondSunNumbers, const float *ownPicture, unsigned int pulsarsAt,
	unsigned int lookAfter, const texID_t *wraps, const texID_t *clouds, unsigned int holesAt, const float *holeNumbers, unsigned int ringAt,
	const float *ringNumbers)
{
	// a planet's or a moon's picture and its clouds' on s3 and s5, which this pass reads nothing else from (pixel_lights.cpp)
	uint32_t const kSamplerBodyWrap = 3, kSamplerCloudWrap = 5;

	if (count <= 0 || !lines || !wraps || !clouds || !skyNumbers || !secondSunNumbers || !ownPicture || d3d.skyBodyEffect == kNullEffectID ||
		pictures.width == 0 || pictures.height == 0)
	{
		frameNowForBodies = 0;
		return;
	}

	renderer.ScreenShader(d3d.skyBodyEffect);
	ScreenNumbers(renderer, pictures);
	renderer.ScreenPicture(kSamplerDepth, pictures.depth);
	renderer.ScreenPicture(kSamplerNormals, pictures.normals);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	renderer.ScreenPicture(kSamplerMask, skyPicture);
	renderer.ScreenConstants(8, skyNumbers, 4);
	renderer.ScreenPicture(kSamplerSecondSun, secondSunPicture);
	renderer.ScreenConstants(12, secondSunNumbers, 4);
	renderer.ScreenConstants(16, ownPicture, 1);

	// the frame as the sun's pass left it, and c21's first number 1 when it was copied this frame
	float const frameCopy[4] = { frameNowForBodies ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };

	if (frameNowForBodies)
	{
		RenderSeam_ScreenPictureAs(kSamplerFrameNow, frameNowForBodies, false, false, false);
	}

	renderer.ScreenConstants(21, frameCopy, 1);
	renderer.ScreenScissorOn(false);
	renderer.ScreenState(false, true);
	RenderSeam_ScreenHides();

	for (int body = 0; body < count; body++)
	{
		bool const pulsar = body < 32 && (pulsarsAt & (1u << body)) != 0u;

		if (pulsar && d3d.skyPulsarEffect == kNullEffectID)
		{
			static bool pulsarShaderToldNo = false;

			if (!pulsarShaderToldNo)
			{
				pulsarShaderToldNo = true;
				LogString("sky bodies: the pulsar's shader (lightSkyPulsar.psh) couldn't be made, so the pulsar isn't drawn (said once)");
			}

			continue;
		}

		// a black hole that is not the map's sun: its own shader, with its numbers on c16; drawn as a body if that shader couldn't be made
		bool const hole = body < 32 && (holesAt & (1u << body)) != 0u && holeNumbers && d3d.skyHoleBodyEffect != kNullEffectID;

		renderer.ScreenShader(hole ? d3d.skyHoleBodyEffect : pulsar ? d3d.skyPulsarEffect : d3d.skyBodyEffect);
		renderer.ScreenConstants(16, hole ? holeNumbers : ownPicture, 1);
		renderer.ScreenConstants(1, lines + body * kSkyBodyNumbers, 7);
		renderer.ScreenConstants(17, lines + body * kSkyBodyNumbers + 7 * 4, 4);
		renderer.ScreenConstants(28, lines + body * kSkyBodyNumbers + 11 * 4, 7);
		RenderSeam_ScreenGamePictureWithCopies(kSamplerBodyWrap, wraps[body]);
		RenderSeam_ScreenGamePictureWithCopies(kSamplerCloudWrap, clouds[body]);

		// A PLANET'S RING (sky_ring.h): its far half first, so this body's own pass hides it where it is behind the ball, then the body's own shader
		// again (pixel_lights.cpp says the same). Only a planet wears one, never the pulsar or a black hole; a ring whose shader couldn't be made is not
		// drawn, said once
		bool const ringAsked = body < 32 && (ringAt & (1u << body)) != 0u && ringNumbers && !pulsar && !hole;
		bool const ringed = ringAsked && d3d.skyRingEffect != kNullEffectID;

		if (ringAsked && !ringed)
		{
			static bool ringShaderToldNo = false;

			if (!ringShaderToldNo)
			{
				ringShaderToldNo = true;
				LogString("sky bodies: the ring's shader (lightSkyRing.psh) couldn't be made, so the ring isn't drawn (said once)");
			}
		}

		if (ringed)
		{
			DrawSkyRingHalf(renderer, lines + body * kSkyBodyNumbers, ringNumbers + body * SkyRing::kNumbers, false, pictures.width, pictures.height);
			renderer.ScreenShader(d3d.skyBodyEffect);
		}

		renderer.ScreenRectangle();

		// THE ECLIPSE'S LOOK after this body, if its bit is set: added, then the bodies' own blend back for the next
		if (body < 32 && (lookAfter & (1u << body)) != 0)
		{
			if (d3d.skyEclipseEffect == kNullEffectID)
			{
				static bool eclipseShaderToldNo = false;

				if (!eclipseShaderToldNo)
				{
					eclipseShaderToldNo = true;
					LogString("sky bodies: the eclipse's shader (lightSkyEclipse.psh) couldn't be made, so the eclipse's look isn't drawn (said once)");
				}
			}
			else
			{
				renderer.ScreenShader(d3d.skyEclipseEffect);
				RenderSeam_ScreenAddsColourOnly();
				renderer.ScreenRectangle();
				RenderSeam_ScreenHides();
			}
		}

		// and the ring's near half, over the ball and any look drawn on it (above)
		if (ringed)
		{
			DrawSkyRingHalf(renderer, lines + body * kSkyBodyNumbers, ringNumbers + body * SkyRing::kNumbers, true, pictures.width, pictures.height);
		}
	}

	// every stage this pass put a picture on, up to the second sun's
	renderer.ScreenStopReading(kSamplerSecondSun + 1);
	frameNowForBodies = 0;
}

// THE AURORA (added 2026-12-15 for the AvP port), as pixel_lights.cpp's PixelLights_AddAurora asks Direct3D 9 for it: its shader, the screen's
// numbers, its eight lines in c1 to c8 and the colours' picture, ADDED onto what is there, red, green and blue only
void LightPasses_AddAurora(RenderBackend &renderer, const LightPassPictures &pictures, const float *numbers)
{
	if (!numbers || d3d.skyAuroraEffect == kNullEffectID || pictures.width == 0 || pictures.height == 0)
	{
		return;
	}

	renderer.ScreenShader(d3d.skyAuroraEffect);
	ScreenNumbers(renderer, pictures);
	renderer.ScreenConstants(1, numbers, 8);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	renderer.ScreenScissorOn(false);
	renderer.ScreenState(false, true);
	RenderSeam_ScreenAddsColourOnly();
	renderer.ScreenRectangle();
	renderer.ScreenStopReading(kNumSamplers);
}

// THE PULSAR'S OWN LENS (added 2026-12-15 for the AvP port), as pixel_lights.cpp's PixelLights_LensBody asks Direct3D 9 for it: its shader, the
// screen's numbers, c1 to c7, the colours' picture, and the pulsar's own picture on the second sun's stage (free by then: the bodies' pass
// took its picture off), smoothed and held at its edges, as it is read between its pixels where the bend moves the look; ADDED onto what is
// there, red, green and blue only
void LightPasses_LensBody(RenderBackend &renderer, const LightPassPictures &pictures, const float *numbers, void *bodyPicture)
{
	if (!numbers || !bodyPicture || d3d.lensBodyEffect == kNullEffectID || pictures.width == 0 || pictures.height == 0)
	{
		return;
	}

	renderer.ScreenShader(d3d.lensBodyEffect);
	ScreenNumbers(renderer, pictures);
	renderer.ScreenConstants(1, numbers, 7);
	renderer.ScreenPicture(kSamplerColours, pictures.colours);
	RenderSeam_ScreenPictureAs(kSamplerSecondSun, bodyPicture, true, false, false);
	renderer.ScreenScissorOn(false);
	renderer.ScreenState(false, true);
	RenderSeam_ScreenAddsColourOnly();
	renderer.ScreenRectangle();
	renderer.ScreenStopReading(kSamplerSecondSun + 1);
}
#endif   // USE_D3D9
