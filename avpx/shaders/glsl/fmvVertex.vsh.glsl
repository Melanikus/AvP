// fmvVertex.vsh.glsl: shaders/fmvVertex.vsh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written
// 2026-12-15 for the AvP port.
//
// The films' vertex shader: the frame's rectangle times the screen's flat projection, and its place on each of the frame's three pictures
// (the brightness, Y, and the two colour planes, U and V) handed on as they are.

uniform mat4 OrthographicProj;

in vec4 Position;
in vec2 Texture0;
in vec2 Texture1;
in vec2 Texture2;

out vec2 vTexture0;
out vec2 vTexture1;
out vec2 vTexture2;

void main()
{
	vTexture0 = Texture0;
	vTexture1 = Texture1;
	vTexture2 = Texture2;
	gl_Position = FromDirect3D(Position * OrthographicProj);
}
