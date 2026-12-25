// underwaterHalf.psh.glsl: One halving of a picture in whole numbers, so every card gives the same answer: it takes the frame's copy down to a few pixels each way for the under-water look's tone.
// It has no HLSL twin: Direct3D halves a picture without a shader.
// Without it, the place's tone would depend on how each card halves a picture.
// Loaded by avpx/renderer/opengl/render_gl_underwater.cpp (the card layer), as a pixel shader beside underwater.vsh.glsl.
// Written 2026-12-15 for the AvP port.
//
// underwaterHalf.psh.glsl: one halving of a picture, for the place's tone (avpx/renderer/opengl/render_gl_underwater.cpp). 
//
// Direct3D halves the frame's copy down to a few pixels each way with StretchRect, each step the average of 2 by 2 texels. OpenGL's glBlitFramebuffer with a smoothing filter
// does the same sum, but each driver rounds the result to its 8 bits its own way: measured 2026-12-15 against the exact average, the NVIDIA card rounds to the nearest with a half
// going down (a step reads up to 1 less) and Mesa's llvmpipe rounds up (up to 1 more), so after five steps the tone the two read differed by about 3 of 255 and the water's colour with it.
// So the average is made here, in whole numbers: the four texels' 8-bit values are added, one is added to the sum, and the whole part of a quarter of it is kept (the average to the
// nearest whole number, a half going DOWN, which is what the NVIDIA card does, and so what Direct3D's StretchRect gives there: the same pictures read within 0.2 of 255 with it,
// and 0.6 with the whole part alone). The answer is a whole number of 255ths, so what the target keeps from it is the same on every card.
//
// Tex3 is the picture being halved, read texel by texel (texelFetch: no smoothing, no edge to wrap). Source is its size, so a picture of an odd size reads its last row and
// column twice. The pictures are the card's own (first row at the bottom), and gl_FragCoord counts from the bottom left too, so no turning over is needed: the target's texel
// (x, y) is the average of the source's texels (2x, 2y), (2x + 1, 2y), (2x, 2y + 1) and (2x + 1, 2y + 1).

// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform sampler2D Tex3;   // the picture to halve
uniform vec4 Source;      // x, y: its size in texels

// main: halves the picture: each pixel is the average of the four pixels of the source it covers, worked in whole numbers so every card gives the same answer.
void main()
{
	ivec2 here = ivec2(gl_FragCoord.xy) * 2;
	ivec2 last = ivec2(Source.xy) - ivec2(1, 1);

	vec3 sum = round(texelFetch(Tex3, min(here, last), 0).rgb * 255.0) +
	           round(texelFetch(Tex3, min(here + ivec2(1, 0), last), 0).rgb * 255.0) +
	           round(texelFetch(Tex3, min(here + ivec2(0, 1), last), 0).rgb * 255.0) +
	           round(texelFetch(Tex3, min(here + ivec2(1, 1), last), 0).rgb * 255.0);

	// the whole part of the average, as a share of 255 (it is a whole number of 255ths, so no card can round it another way); alpha is not read by anyone
	Color = vec4(floor((sum + 1.0) / 4.0) / 255.0, 1.0);
}
