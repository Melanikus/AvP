// particle.psh.glsl: shaders/particle.psh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15
// for the AvP port.
//
// The particles' pixel shader: the particle's picture times its corners' colour, all four numbers, as the HLSL does.

uniform sampler2D Tex0;

in vec4 vDiffuse;
in vec2 vTexture0;

out vec4 Color;

void main()
{
	Color = AlphaTested(texture(Tex0, vTexture0) * vDiffuse);
}
