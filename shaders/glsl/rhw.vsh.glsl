// rhw.vsh.glsl: shaders/rhw.vsh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15 for the
// AvP port.
//
// The vertex shader for corners the game has already placed on the screen ("RHW": Direct3D's pre-transformed corners, four numbers each):
// they are multiplied by the projection the game sets, and their colour and place on the picture are handed on as they are.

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
