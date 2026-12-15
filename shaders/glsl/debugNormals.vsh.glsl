// debugNormals.vsh.glsl: shaders/debugNormals.vsh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written
// 2026-12-15 for the AvP port.
//
// The normals view's vertex half (the HLSL file says what the view is for): the same place on the screen as vertex.vsh gives, and the corner as the
// game gave it (in the view's space: the game has turned it already) handed on to debugNormals.psh.glsl as vPlace, which works out from how it changes
// across the polygon which way the polygon faces. vPlace has three numbers, which the loader's usual hand-on names (vTexture0 and the rest) have only
// two for, so it has a name of its own; the two files are made to be put together, and OpenGL ties them by the name.

uniform mat4 WorldViewProj;

in vec4 Position;

out vec3 vPlace;

void main()
{
	vPlace = Position.xyz;
	gl_Position = FromDirect3D(Position * WorldViewProj);
}
