// surface.vsh.glsl: the corners of the surface pictures (how far, which way, what colour each pixel is), for the OpenGL 3.3 core renderer.
// Written 2026-12-15 for the AvP port. It is shaders/surface.vsh (HLSL) line for line, and that file says what it does.
//
// It hands on its own four (vViewPosition, vNormal, vTexture0, vKeep), which only surface.psh.glsl reads: this pair is always drawn
// together. A corner left out goes behind the near edge, so OpenGL clips it, as Direct3D does.

in vec4 Position;
in vec4 Diffuse;
in vec4 Specular;
in vec2 Texture0;
in vec4 Normal;   // x y z: which way this point faces, in the world. w: 1 if its polygon goes in the pictures

out vec3 vViewPosition;
out vec3 vNormal;
out vec2 vTexture0;
out vec3 vKeep;   // x: 1 if this polygon goes in the pictures. y and z: the alphas the game's own test uses

uniform vec4 WorldViewProj[4];   // register(c0): the game's projection read down its columns (surface_pictures.cpp sets the four registers itself; a matrix's place among the names would put it on the wrong number)
uniform vec4 Route;           // register(c4): x 1 if the polygons in the level's fixed buffer have been drawn from it, so they're left out here

void main()
{
	bool leftOut = Normal.w < 0.5 || (Normal.w > 1.5 && Route.x > 0.5);

	vec4 onList   = Position;   // the corner, in the space the game's list is in
	vec4 placed   = vec4(dot(onList, WorldViewProj[0]), dot(onList, WorldViewProj[1]), dot(onList, WorldViewProj[2]), dot(onList, WorldViewProj[3]));

	gl_Position   = FromDirect3D(leftOut ? vec4(0.0, 0.0, -1.0, 1.0) : placed);
	vViewPosition = Position.xyz;
	vNormal       = Normal.xyz;
	vTexture0     = Texture0;
	vKeep         = vec3(Normal.w, Diffuse.a, Specular.a);
}
