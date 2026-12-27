// surfaceRelief.vsh.glsl: Vertex half of surfaceRelief.psh: surface.vsh with the tangent (the way the texture runs across the polygon) passed along too.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/surfaceRelief.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the relief march would not know which way the texture runs.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/surfaceRelief.vsh.glsl for the effect surfaceRelief (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL: its matrix is set by registers (c0 to c3), so it is a row of four here, and mul(In.Position, WorldViewProj) is
// a dot with each (THE RULES FOR A GLSL FILE, in render_gl.cpp), as surface.vsh.glsl does it. It hands on its own five, which only
// surfaceRelief.psh.glsl reads: this pair is always drawn together. A corner left out goes behind the near edge, so OpenGL clips it, as
// Direct3D does.

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;
// Diffuse: the corner's colour, red first, 0 to 1, from the game's buffer.
in vec4 Diffuse;
// Specular: the corner's glint colour, red first, 0 to 1, from the game's buffer.
in vec4 Specular;
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;
in vec4 Normal;    // x y z: which way this point faces, in the world. w: 1 if its polygon goes in the pictures
in vec4 Tangent;   // x y z: the way the texture's U grows, in the world. w: +1 or -1 for which way V runs, 0 if there's no tangent

// vViewPosition: the corner's place in the view, blended across the polygon, handed on to the pixel shader.
out vec3 vViewPosition;
// vNormal: x y z: which way this point faces, in the world. w: 1 if its polygon goes in the pictures (handed on to the pixel shader).
out vec3 vNormal;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
out vec3 vKeep;      // x: 1 if this polygon goes in the pictures. y and z: the alphas the game's own alpha test goes by
// vTangent: x y z: the way the texture's U grows, in the world. w: +1 or -1 for which way V runs, 0 if there's no tangent (handed on to the pixel shader).
out vec4 vTangent;

uniform vec4 WorldViewProj[4];   // register(c0): the game's projection, read down its columns
uniform vec4 Route;              // register(c4): x 1 if the polygons in the level's fixed buffer have been drawn from it, so they're left out here

// main: Vertex half of surfaceRelief.psh: surface.vsh with the tangent (the way the texture runs across the polygon) passed along too.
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
