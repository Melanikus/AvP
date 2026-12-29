// lightOneEchoWaves.psh.glsl: The echo's first pass: adds up all the frame's sound waves once at each pixel into a picture of two numbers (strength and notes).
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightOneEchoWaves.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the echo would have to add up every wave at each of its many reads.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightOneEchoWaves.psh.glsl for the effect lightOneEchoWaves (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for where a pixel is (ScreenPlace) and how a picture is read (Picture). Besides that:
// - "distance" is GLSL's own function, so the HLSL's distance is howFar here.
// - Direct3D draws this with its alpha test off (pixel_lights.cpp, SetRectangleState), and it writes an alpha of 0, so the colour goes out as it is, with no AlphaTested.
// - Waves is an array of 36 vec4 (12 waves, three each). The loader's SendTheConstants sends ONE vec4 for a constant, so the seam body that draws this pass
//   has to send all 36 (Uniform4fv with a count of 36): to be done by the loader (SendTheConstants), which is not this file's.
//
// The game's numbers for this file's uniforms, as the loader numbers them (the names in order, with the shared file's, samplers among them):
// 0 Echo, 1 LampAim, 2 LampCone, 3 LampFall, 4 Screen, 5 Tex0, 6 Tex1, 7 Tex2, 8 ViewOnPicture, 9 Waves. Direct3D sets them by register:
// Screen c0, Echo c6, Waves c32.

#include "lightShapes.fxh"

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform vec4 Echo;         // register(c6): z how many waves (the rest is the echo pass's: see lightOneEcho.psh.glsl)
uniform vec4 Waves[36];    // register(c32): for each wave, three: its place (x y z) and one over its reach; its front, thickness and trail in mm, and its strength; its wavelength in mm, how bright its trail stays, its light's notes, and where its ripple starts (in turns)

// THE SMOOTH PASS: every wave is smoothed as a blur this wide would smooth it (in mm, one standard deviation), or over this many pixels on
// the screen where that is wider (far away)
const float kSmoothLeast = 750.0;
// kSmoothPixels: the blur where it is wider than that: this many pixels' worth of the world at the pixel's distance.
const float kSmoothPixels = 4.0;

// One wave at a point, with its sign, smoothed by a blur this wide (mm): see the HLSL file
float WaveHere(int wave, vec3 position, float blur)
{
	vec4 place = Waves[wave * 3];
	vec4 shape = Waves[wave * 3 + 1];
	vec4 more  = Waves[wave * 3 + 2];

	float fromSound  = length(position - place.xyz);
	float fade       = clamp(1.0 - fromSound * place.w, 0.0, 1.0);
	float thick      = sqrt(shape.y * shape.y + 2.0 * blur * blur);
	float apart      = (fromSound - shape.x) / max(thick, 1.0);
	float behind     = max(shape.x - fromSound, 0.0);
	float front      = exp(-apart * apart);
	float trail      = (fromSound < shape.x) ? more.y * exp(-behind / max(shape.z, 1.0)) : 0.0;
	float wavelength = max(more.x, 1.0);
	float keeps      = exp(-19.7392088 * blur * blur / (wavelength * wavelength));
	float ripple     = (1.0 - keeps) + keeps * cos(6.2831853 * ((fromSound - shape.x) / wavelength + more.w));

	return shape.w * fade * clamp(front + trail, 0.0, 1.0) * ripple;
}

// All the waves at a point, added with their signs, 0 to 1; and the notes there: each wave's light's notes, weighed by how strong that
// wave is here, and 0 where no wave is (the echo draws nothing on such a point). Each wave smoothed by a blur this wide (mm).
float WavesHere(vec3 position, float blur, out float notes)
{
	float total   = 0.0;
	float size    = 0.0;
	float weighed = 0.0;

	for (int wave = 0; wave < 12; wave++)
	{
		if (float(wave) < Echo.z)
		{
			float here = WaveHere(wave, position, blur);

			total   += here;
			size    += abs(here);
			weighed += abs(here) * Waves[wave * 3 + 2].z;
		}
	}

	notes = (size > 0.0001) ? weighed / size : 0.0;
	return clamp(abs(total), 0.0, 1.0);
}

// The wave picture's pixel: red, how strong the waves are on the surface here, 0 to 1; green, their notes. Both 0 where there's no surface.
void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place = PlaceOnPicture(screenPlace);

	if (Picture(Tex2, place).a < 0.5)
	{
		Color = vec4(0.0, 0.0, 0.0, 0.0);
		return;
	}

	// The blur: kSmoothLeast, or kSmoothPixels pixels at this distance where that is wider (a pixel spans this much of the world there)
	float howFar = Picture(Tex0, place).r;
	float pixel  = howFar * 2.0 * Screen.x * Screen.z;
	float blur   = max(kSmoothLeast, pixel * kSmoothPixels);
	float notes  = 0.0;
	float seen   = WavesHere(PositionHere(screenPlace, howFar), blur, notes);

	Color = vec4(seen, notes, 0.0, 0.0);
}
