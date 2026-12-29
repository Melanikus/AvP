// shadowBlur.psh.glsl: Softens the edge of a shadow by averaging the mask of blocked light round each pixel (leaving out neighbours on another surface, and less with distance) and says how much of the pixel to keep; the result is what the baked-light mask is multiplied by.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/shadowBlur.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the baked-light shadows would show the picture's square edges.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/shadowBlur.psh.glsl for the effect shadowBlur (made in avpx/renderer/shared/render_start.cpp).
//
// Softens the edge of a shadow by averaging the mask around each pixel, then says how much of the pixel to keep: all of it when nothing is
// blocked, and only the glow when everything is. A neighbour on a different surface is left out, so a shadow doesn't bleed from a wall onto
// something in front of it. A shadow further away looks smaller on the screen, so the softening shrinks with distance to match. The screen is
// multiplied by what this gives.
//
// THE PICTURES AND THE NUMBERS. The HLSL names its pictures by register: Mask (s0) and Depth (s1). The OpenGL loader binds stage N to a
// sampler called TexN, so here the mask is Tex0 and the depth Tex1. Direct3D's renderer sets Soft (c0) and Dark (c1) by register; here the
// game's numbers for them are the names' order: 0 Dark, 1 Soft.
//
// WHERE A PIXEL READS. Both pictures are the screen's size, drawn with the same view as the screen. Direct3D needs the rectangle's corners
// moved half a pixel so that each pixel reads its own middle; OpenGL puts a pixel's middle half a pixel in already, and keeps a picture drawn
// into with its first row at the bottom, where Direct3D's is at the top. So each pixel finds its own place from where it is on the screen
// (gl_FragCoord), which is right for both, and the twelve places round it go the other way up and down, so that each reaches the same
// neighbour on the screen as in Direct3D.

uniform vec4 Dark;          // x: how much of a pixel goes when all its light is blocked. What's left is the glow
uniform vec4 Soft;          // x y: one pixel, as a distance on the picture. z: how wide the softening is, in pixels, up close. w: how far
                            // away it stays that wide
uniform sampler2D Tex0;     // the mask: how much of each pixel's light is blocked, 0 to 1
uniform sampler2D Tex1;     // the depth: how far away each pixel of the level is

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// where to look around a pixel: spread evenly over a circle of radius 1 (the HLSL's, as Direct3D's screen has them: y down)
const vec2 kPlaces[12] = vec2[12](
	vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696,  0.457), vec2(-0.203,  0.621),
	vec2( 0.962, -0.195), vec2( 0.473, -0.480), vec2( 0.519,  0.767), vec2( 0.185, -0.893),
	vec2( 0.507,  0.064), vec2( 0.896,  0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));

// main: Softens the edge of a shadow by averaging the mask of blocked light round each pixel (leaving out neighbours on another surface, and less with distance) and says how much of the pixel to keep; the result is what the baked-light mask is multiplied by.
void main()
{
	vec2 own = gl_FragCoord.xy * Soft.xy;
	float here = textureLod(Tex1, own, 0.0).r;
	float wide = Soft.z * min(1.0, Soft.w / max(here, 1.0));
	float total = textureLod(Tex0, own, 0.0).r;
	float count = 1.0;

	for (int i = 0; i < 12; i++)
	{
		vec2 place = own + vec2(kPlaces[i].x, -kPlaces[i].y) * Soft.xy * wide;
		float there = textureLod(Tex1, place, 0.0).r;
		float same = clamp(1.0 - abs(there - here) / (here * 0.04 + 30.0), 0.0, 1.0);

		total += same * textureLod(Tex0, place, 0.0).r;
		count += same;
	}

	float keep = 1.0 - Dark.x * clamp(total / count, 0.0, 1.0);

	Color = AlphaTested(vec4(keep, keep, keep, 1.0));
}
