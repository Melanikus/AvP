// pixel.psh.glsl: The game's main pixel shader: the texture times the vertex colour plus the vertex's shine; draws the level, the aliens and the weapon, and is the pixel half of the water, waterfall and shadow-volume effects too.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/pixel.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the game would draw no polygons by the card's shaders.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/pixel.psh.glsl for the effects main, water, rain, waterfall, volume, volumeCut (made in avpx/renderer/shared/render_start.cpp).
//
// The game's own pixel shader for the level, its objects and the weapon: the picture times the corners' colour (the game's Gouraud
// lighting, blended across the triangle), with the glint (the specular colour) added on top, all four numbers, as the HLSL does.

// Tex0: Global variables.
uniform sampler2D Tex0;

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), from the vertex shader, blended across the triangle.
in vec4 vSpecular;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Fetch texture and blend with constant color, then perform specular addition
void main()
{
	vec4 colour = texture(Tex0, vTexture0) * vDiffuse;
	colour += vSpecular;
	Color = AlphaTested(colour);
}
