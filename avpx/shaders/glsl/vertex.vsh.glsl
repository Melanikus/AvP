// vertex.vsh.glsl: shaders/vertex.vsh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15 for
// the AvP port.
//
// The game's own vertex shader for the level, its objects and the weapon: a corner's place times the game's matrix, and its colour (the
// game's Gouraud lighting, worked out per corner), its glint (the specular colour) and its place on its picture handed on as they are.

uniform mat4 WorldViewProj;

in vec4 Position;
in vec4 Diffuse;
in vec4 Specular;
in vec2 Texture0;

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;

void main()
{
	vTexture0 = Texture0;
	vDiffuse = Diffuse;
	vSpecular = Specular;
	gl_Position = FromDirect3D(Position * WorldViewProj);
}
