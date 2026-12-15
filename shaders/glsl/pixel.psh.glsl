// pixel.psh.glsl: shaders/pixel.psh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15 for
// the AvP port.
//
// The game's own pixel shader for the level, its objects and the weapon: the picture times the corners' colour (the game's Gouraud
// lighting, blended across the triangle), with the glint (the specular colour) added on top, all four numbers, as the HLSL does.

uniform sampler2D Tex0;

in vec4 vDiffuse;
in vec4 vSpecular;
in vec2 vTexture0;

out vec4 Color;

void main()
{
	vec4 colour = texture(Tex0, vTexture0) * vDiffuse;
	colour += vSpecular;
	Color = AlphaTested(colour);
}
