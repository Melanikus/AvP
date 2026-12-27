// decal.psh.glsl: Pixel half of a decal: the texture's colour times the vertex colour.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/decal.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, decals would have no pixel shader.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/decal.psh.glsl for the effect decal (made in avpx/renderer/shared/render_start.cpp).
//
// The decals' pixel shader: the mark's picture times its corners' colour, all four numbers, as the HLSL does.

// Tex0: the decal's picture, the one the game has set for the polygon being drawn.
uniform sampler2D Tex0;

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Pixel half of a decal: the texture's colour times the vertex colour.
void main()
{
	Color = AlphaTested(texture(Tex0, vTexture0) * vDiffuse);
}
