// tint.psh.glsl: shaders/hlsl/tint.psh in GLSL, for the OpenGL renderer (avpx/renderer/opengl/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-19 for the AvP port.
//
// The level editor's tint pass: the selected object drawn in green over the level. Direct3D 9 does this with its fixed pipeline and a texture factor; OpenGL has none, so it is a shader of its
// own: the tint alone, or, for a filled untextured polygon, the tint times the corner's colour (the light it was given), with the tint's own alpha for the see-through mixing the pass sets.
// The colour and the flag are set by R_StraightSetTint and R_StraightTintFilled (render_gl.cpp), in registers no other shader of the game reads.

uniform vec4 Tint;     // register(c200)
uniform vec4 Filled;   // register(c201)

in vec4 vDiffuse;
in vec4 vSpecular;
in vec2 vTexture0;

out vec4 Color;

void main()
{
	Color = vec4(Filled.x > 0.5 ? Tint.rgb * vDiffuse.rgb : Tint.rgb, Tint.a);
}
