// particle.vsh.glsl: shaders/particle.vsh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15
// for the AvP port.
//
// The particles' vertex shader (d3d_render.cpp draws the game's particles with it): the game works out each corner's place relative to the eye itself, so
// only the projection is applied here; the colour and the place on the picture are handed on as they are.

uniform mat4 Projection;

in vec4 Position;
in vec4 Diffuse;
in vec2 Texture0;

out vec4 vDiffuse;
out vec2 vTexture0;

void main()
{
	vTexture0 = Texture0;
	vDiffuse = Diffuse;
	gl_Position = FromDirect3D(Position * Projection);
}
