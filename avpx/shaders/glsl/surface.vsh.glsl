// surface.vsh.glsl: Vertex half of the surface pictures: puts a polygon of the main list where the game drew it, and off screen those not written down or already drawn from the fixed buffer.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/surface.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the pictures could not be drawn.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/surface.vsh.glsl for the effect surface (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// It hands on its own four (vViewPosition, vNormal, vTexture0, vKeep), which only surface.psh.glsl reads: this pair is always drawn
// together. A corner left out goes behind the near edge, so OpenGL clips it, as Direct3D does.

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;
// Diffuse: the corner's colour, red first, 0 to 1, from the game's buffer.
in vec4 Diffuse;
// Specular: the corner's glint colour, red first, 0 to 1, from the game's buffer.
in vec4 Specular;
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;
in vec4 Normal;   // x y z: which way this point faces, in the world. w: 1 if its polygon goes in the pictures

// vViewPosition: the corner's place in the view, blended across the polygon, handed on to the pixel shader.
out vec3 vViewPosition;
// vNormal: x y z: which way this point faces, in the world. w: 1 if its polygon goes in the pictures (handed on to the pixel shader).
out vec3 vNormal;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
out vec3 vKeep;   // x: 1 if this polygon goes in the pictures. y and z: the alphas the game's own test uses

uniform vec4 WorldViewProj[4];   // register(c0): the game's projection read down its columns (surface_pictures.cpp sets the four registers itself; a matrix's place among the names would put it on the wrong number)
uniform vec4 Route;           // register(c4): x 1 if the polygons in the level's fixed buffer have been drawn from it, so they're left out here

// main: Vertex half of the surface pictures: puts a polygon of the main list where the game drew it, and off screen those not written down or already drawn from the fixed buffer.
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
