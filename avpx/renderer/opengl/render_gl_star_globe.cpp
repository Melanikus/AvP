// render_gl_star_globe.cpp: the star globe (star_globe.h) drawn with OpenGL. Written 2026-12-15 for the AvP port.
//
// star_globe.cpp draws it with Direct3D 9 and is in the Direct3D renderer's list only; this file is OpenGL's, with the same two public calls (StarGlobe_Draw, StarGlobe_LetGo), so the
// callers need nothing per renderer. What is the same on both is in star_globe_data.cpp: the faces of the globe turned into the eye's view, the numbers its pixel shader is given, the noise
// of the clouds and the kinds' colours. What is OpenGL's is here: a program of our own made from shaders/glsl/avpx/starGlobe.vsh.glsl and shaders/glsl/starGlobe.psh.glsl (the card layer,
// render_gl_card.h, says how a file of those folders is read), the noise as a volume on unit 1 (Tex1, a sampler3D), and the kinds' colours as sixteen numbers (the Direct3D pixel shader reads
// a picture of sixteen texels, a point at a time, which is the same sixteen numbers).
//
// DRAWN AS DIRECT3D 9'S IS: over whatever was drawn before, with no depth written and nothing blended, colours written and the alpha left as it was when colourOnly (the game's backdrop:
// its sky passes read an alpha of half or under as sky). The renderer's own record of the card is not in its way and none is left behind: the program, layout and pictures are bound again by
// whoever draws next, the depth writes are the game's own call and put back, and the colour writes put themselves back. Faces are not culled (the renderer culls none), which is right: the eye
// is inside the globe, and a ray from it crosses exactly one face.

#include "3dc.h"
#include "renderer.h"
#include "render_common.h"
#include "renderStates.h"
#include "logstring.h"
#include "platform_gl.h"
#include "render_gl_card.h"
#include "render_gl_surface.h"   // RenderGL_ScreenViewportSize
#include "star_globe.h"
#include "star_globe_data.h"

#include <string.h>
#include <vector>

extern float ViewMatrix[12];   // the eye's view of the level for this frame (kshape.cpp)

// What the star globe keeps for itself: its program, the globe's faces, the noise and whether the log has said why there is no globe
namespace
{
	// A corner as starGlobe.vsh.glsl reads it: its place in the eye's view
	RenderGLCard::Input const kInputs[1] = { { "Position", 3, 0 } };

	// The program that draws the globe (starGlobe.vsh.glsl with starGlobe.psh.glsl)
	RenderGLCard::Program program;
	// The globe's faces, sent again every frame because they move with the view
	RenderGLCard::Corners corners;
	// The noise the clouds are made from, a cube of bytes made once
	RenderGLCard::Volume noise;
	// Whether the noise was made or tried; a refused noise is not tried again until the card's shaders go
	bool noiseTried = false;
	// Whether the log has already said why there is no globe
	bool saidWhy = false;

	// Said once, so a run with no globe says why
	void SayOnce(const char *why)
	{
		if (!saidWhy)
		{
			saidWhy = true;
			LogString(std::string("the star globe (OpenGL): ") + why);
		}
	}

	// Makes the noise cube from the game's own bytes, once. False (and the log says why once) when OpenGL would not take it.
	bool MakeTheNoise()
	{
		if (noise.IsMade())
		{
			return true;
		}

		if (noiseTried)
		{
			return false;
		}

		noiseTried = true;

		std::vector<uint8_t> bytes(StarGlobeData::kNoiseBytes);

		StarGlobeData::NoiseBytes(bytes.data());

		if (!noise.Make((uint32_t)StarGlobeData::kNoiseTexels, bytes.data(), bytes.size()))
		{
			SayOnce("OpenGL wouldn't make the noise the clouds are made from, so no stars or clouds are drawn round the system");
			return false;
		}

		return true;
	}
}

// Draws the star globe round the system, the same one Direct3D 9 draws. seed picks the stars and clouds; colourOnly leaves the alpha alone. False when nothing was drawn (no window, no shader, no noise, or the card refused something).
bool StarGlobe_Draw(IDirect3DDevice9 *, unsigned int seed, bool colourOnly)
{
	int width = 0, height = 0;

	if (!RenderGLCard::Ready() || !PlatformGL_Size(&width, &height) || width < 1 || height < 1)
	{
		return false;
	}

	if (!program.Make("starGlobe", "starGlobe", kInputs, 1))
	{
		SayOnce("its shader (starGlobe.vsh.glsl and starGlobe.psh.glsl) couldn't be made, so no stars or clouds are drawn round the system");
		return false;
	}

	if (!MakeTheNoise())
	{
		return false;
	}

	// how big a pixel is on the sky is worked out from the view's height: the level editor's box when the globe is drawn through one (Direct3D 9's asks the card's viewport), else the window's
	int viewWidth = 0, viewHeight = 0;

	if (!RenderGL_ScreenViewportSize(&viewWidth, &viewHeight))
	{
		viewHeight = height;
	}

	// the globe's faces and the numbers for its shader, the same ones Direct3D 9's globe is drawn from
	StarGlobeData::Drawing made;

	if (!StarGlobeData::Make(seed, ViewMatrix, d3d.matProjection._11, d3d.matProjection._22, d3d.matProjection._33, d3d.matProjection._43, (unsigned int)viewHeight, &made) || made.corners.size() < 9)
	{
		return false;
	}

	// the faces move with the view, so they are sent every frame (a buffer made again: the card layer's Make lets go of the last)
	size_t const cornerCount = made.corners.size() / 3;

	if (!corners.Make(made.corners.data(), cornerCount * 3 * sizeof(float), 3 * sizeof(float), kInputs, 1))
	{
		SayOnce("OpenGL wouldn't take the globe's faces, so no stars or clouds are drawn round the system");
		return false;
	}

	if (!program.Use())
	{
		return false;
	}

	// the game's projection, read down its columns, as Direct3D 9's draw gives it to the vertex shader's register
	R_MATRIX down;

	R_MatrixTranspose(&down, &d3d.matProjection);
	program.SetFloat4s("ProjectionDown", reinterpret_cast<const float *>(&down), 4);

	// the pixel shader's numbers: c0, c1 to c3 and c4 of the HLSL, by name; and the kinds' colours, each as a 0 to 1 colour, as the card reads a texel of eight bits a colour
	program.SetFloat4s("Globe", made.globe, 1);
	program.SetFloat4s("ToWorld", &made.toWorld[0][0], 3);
	program.SetFloat4s("Clouds", made.clouds, 1);

	uint8_t colours[StarGlobeData::kKindsAcross][3];
	float kinds[StarGlobeData::kKindsAcross][4];

	StarGlobeData::KindsColours(colours);

	for (int at = 0; at < StarGlobeData::kKindsAcross; at++)
	{
		kinds[at][0] = (float)colours[at][0] / 255.0f;
		kinds[at][1] = (float)colours[at][1] / 255.0f;
		kinds[at][2] = (float)colours[at][2] / 255.0f;
		kinds[at][3] = 1.0f;
	}

	program.SetFloat4s("Kinds", &kinds[0][0], StarGlobeData::kKindsAcross);

	// the noise, smoothed between texels and wrapped at its edges, on the unit its sampler is
	if (!noise.Bind(1))
	{
		return false;
	}

	// over whatever was there, with no depth written and nothing blended; the colours only when asked
	ChangeTranslucencyMode(TRANSLUCENCY_OFF);
	ChangeZWriteEnable(ZWRITE_DISABLED);

	bool drawn = false;

	{
		RenderGLCard::ColourWrites writes(true, true, true, !colourOnly);

		drawn = corners.DrawTriangles(0, (uint32_t)(cornerCount / 3));
	}

	ChangeZWriteEnable(ZWRITE_ENABLED);
	return drawn;
}

// Called when the card's shaders go: the program and the pictures are let go, and made again on the next drawing
void StarGlobe_LetGo()
{
	program.Release();
	corners.Release();
	noise.Release();
	noiseTried = false;
}
