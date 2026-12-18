// surfaceRelief.vsh.glsl: surface.vsh, with the way each polygon's texture runs across it passed along too, for the OpenGL 3.3 core renderer.
// Written 2026-12-15 for the AvP port. It is shaders/surfaceRelief.vsh (HLSL) line for line, and that file says what it does (used when relief
// pictures are on: see texture_relief.cpp).
//
// WHAT DIFFERS FROM THE HLSL: its matrix is set by registers (c0 to c3), so it is a row of four here, and mul(In.Position, WorldViewProj) is
// a dot with each (THE RULES FOR A GLSL FILE, in render_gl.cpp), as surface.vsh.glsl does it. It hands on its own five, which only
// surfaceRelief.psh.glsl reads: this pair is always drawn together. A corner left out goes behind the near edge, so OpenGL clips it, as
// Direct3D does.

in vec4 Position;
in vec4 Diffuse;
in vec4 Specular;
in vec2 Texture0;
in vec4 Normal;    // x y z: which way this point faces, in the world. w: 1 if its polygon goes in the pictures
in vec4 Tangent;   // x y z: the way the texture's U grows, in the world. w: +1 or -1 for which way V runs, 0 if there's no tangent

out vec3 vViewPosition;
out vec3 vNormal;
out vec2 vTexture0;
out vec3 vKeep;      // x: 1 if this polygon goes in the pictures. y and z: the alphas the game's own alpha test goes by
out vec4 vTangent;

uniform vec4 WorldViewProj[4];   // register(c0): the game's projection, read down its columns
uniform vec4 Route;              // register(c4): x 1 if the polygons in the level's fixed buffer have been drawn from it, so they're left out here

void main()
{
	// A polygon that isn't drawn here is put off the screen. Its fourth number is 0 if it's not in the pictures, and 2 if it's in the fixed
	// buffer: see surface_normals.cpp.
	bool leftOut = Normal.w < 0.5 || (Normal.w > 1.5 && Route.x > 0.5);

	vec4 placed = vec4(dot(Position, WorldViewProj[0]), dot(Position, WorldViewProj[1]), dot(Position, WorldViewProj[2]), dot(Position, WorldViewProj[3]));

	gl_Position   = FromDirect3D(leftOut ? vec4(0.0, 0.0, -1.0, 1.0) : placed);
	vViewPosition = Position.xyz;
	vNormal       = Normal.xyz;
	vTexture0     = Texture0;
	vKeep         = vec3(Normal.w, Diffuse.a, Specular.a);
	vTangent      = Tangent;
}
