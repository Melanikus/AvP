// decal.vsh.glsl: shaders/decal.vsh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15 for
// the AvP port.
//
// The decals' vertex shader (the marks the game puts on its walls): a corner's place times the game's matrix, then moved a little towards the
// eye, so the mark is drawn over the wall it lies on and not mixed into it; its colour and its place on its picture handed on as they are.
// The move is made on Direct3D's depth, before FromDirect3D changes it to OpenGL's, as the HLSL makes it.

uniform mat4 WorldViewProj;

in vec4 Position;
in vec4 Diffuse;
in vec2 Texture0;

out vec4 vDiffuse;
out vec2 vTexture0;

void main()
{
	vec4 place = Position * WorldViewProj;
	place.z -= 0.5;

	vTexture0 = Texture0;
	vDiffuse = Diffuse;
	gl_Position = FromDirect3D(place);
}
