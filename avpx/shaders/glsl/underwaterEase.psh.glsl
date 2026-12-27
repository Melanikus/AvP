// underwaterEase.psh.glsl: Eases the under-water place's tone: the frame halved down to a few pixels, drawn over the last frames' by a share that follows the time, so the water's colour follows what is behind it without flicker.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/underwaterEase.psh, which says the maths and the reasons. Compared by a script: the numbers are the same except in this file only: 255x3 0.5 (counts of the same number written another way).
// Without it, the tone would flicker as the eye moves.
// Loaded by avpx/renderer/opengl/render_gl_underwater.cpp (the card layer, avpx/renderer/opengl/render_gl_card.cpp), drawn with avpx/shaders/glsl/avpx/underwater.vsh.glsl.
// Written 2026-12-15 for the AvP port.
//
// underwaterEase.psh.glsl: avpx/shaders/hlsl/underwaterEase.psh in GLSL, the place's tone eased (avpx/renderer/opengl/render_gl_underwater.cpp). The HLSL file says the same
// maths and says why: the frame, halved down to a few pixels each way, drawn over the last frames' with a share that follows the time, so the water's colour follows what is behind
// it as the eye moves without flickering.
//
// WHAT DIFFERS FROM THE HLSL, and why. Direct3D draws this with a blend by the shader's alpha (the share) over the picture being eased, and the card rounds each blended texel to its 8
// bits. That rounding is the card's own: measured 2026-12-15, the NVIDIA card and Mesa's llvmpipe round it differently, and since a share of 3% a frame moves a texel by less than a
// half step until it is 16 away from what it follows, the two stopped following at different places and read different colours at the same frame. So the sum is made here, in whole
// numbers, with its rounding stated: before + (newest - before) x share, to the nearest whole number of 255ths, a half going up. It is drawn into the other of two pictures (the
// last tone is read, the new one written), so nothing is read and written at once, and the two swap after.
//
// Tex3 is the newest picture, halved down; Tex4 the tone eased so far. Both are the card's own and the same size, read texel by texel (texelFetch), so no turning over is needed.

// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform sampler2D Tex3;   // Newest
uniform sampler2D Tex4;   // the tone eased so far
uniform vec4 Take;        // x: how much of the newest to take this frame, 0 to 1; the rest stays as it was

// main: Eases the under-water place's tone: the frame halved down to a few pixels, drawn over the last frames' by a share that follows the time, so the water's colour follows what is behind it without flicker.
void main()
{
	ivec2 here = ivec2(gl_FragCoord.xy);
	vec3 newest = round(texelFetch(Tex3, here, 0).rgb * 255.0);
	vec3 before = round(texelFetch(Tex4, here, 0).rgb * 255.0);

	Color = vec4(floor(before + (newest - before) * Take.x + 0.5) / 255.0, 1.0);
}
