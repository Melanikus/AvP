// tint.psh.glsl: The level editor's tint pass for the OpenGL renderer: draws the selected object in the tint (times the corner's colour for a filled polygon); Direct3D 9 does the same with its fixed pipeline and never loads it.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/tint.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the OpenGL renderer could not show the selection.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/tint.psh.glsl for the effect tint (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-19 for the AvP port.
//
// The level editor's tint pass: the selected object drawn in green over the level. Direct3D 9 does this with its fixed pipeline and a texture factor; OpenGL has none, so it is a shader of its
// own: the tint alone, or, for a filled untextured polygon, the tint times the corner's colour (the light it was given), with the tint's own alpha for the see-through mixing the pass sets.
// The colour and the flag are set by R_StraightSetTint and R_StraightTintFilled (render_gl.cpp), in registers no other shader of the game reads (c22 and c23: under 32, for the editor's ps_2_0 bake of the HLSL twin).

uniform vec4 Tint;     // register(c22)
uniform vec4 Filled;   // register(c23)

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), from the vertex shader, blended across the triangle.
in vec4 vSpecular;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Direct3D 9 draws this pass with its fixed pipeline (a texture factor, d3d_render.cpp's DrawTheSelectedInGreen) and never loads this file; the OpenGL renderer has no fixed pipeline, so this is the same sum as a shader: the tint alone, or for a filled polygon the tint times the corner's colour (the light it was given), with the tint's own alpha, which the see-through mixing of the pass reads.
void main()
{
	Color = vec4(Filled.x > 0.5 ? Tint.rgb * vDiffuse.rgb : Tint.rgb, Tint.a);
}
