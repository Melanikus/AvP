// surfaceSceneReplay.vsh.glsl: Vertex half of that comparison: draws only the polygons of the game's own list that are also in the fixed buffer, putting the rest off screen.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/surfaceSceneReplay.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the comparison could not draw only the polygons both routes share.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/surfaceSceneReplay.vsh.glsl for the effect surfaceSceneReplay (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL: its matrix is set by registers (c0 to c3), so it is a row of four here, and mul(In.Position, WorldViewProj) is
// a dot with each (THE RULES FOR A GLSL FILE, in render_gl.cpp). A corner left out goes behind the near edge, so OpenGL clips it, as Direct3D does.

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;
// Diffuse: the corner's colour, red first, 0 to 1, from the game's buffer.
in vec4 Diffuse;
// Specular: the corner's glint colour, red first, 0 to 1, from the game's buffer.
in vec4 Specular;
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;
in vec4 Normal;   // w: 2 if this polygon is in the fixed buffer. See surface_normals.cpp

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
// vViewPosition: the corner's place in the view, blended across the polygon, handed on to the pixel shader.
out vec3 vViewPosition;

uniform vec4 WorldViewProj[4];   // register(c0): the game's projection, read down its columns

// main: Vertex half of that comparison: draws only the polygons of the game's own list that are also in the fixed buffer, putting the rest off screen.
void main()
{
	vec4 placed = vec4(dot(Position, WorldViewProj[0]), dot(Position, WorldViewProj[1]), dot(Position, WorldViewProj[2]), dot(Position, WorldViewProj[3]));

	gl_Position   = FromDirect3D((Normal.w > 1.5) ? placed : vec4(0.0, 0.0, -1.0, 1.0));
	vDiffuse      = Diffuse;
	vSpecular     = Specular;
	vTexture0     = Texture0;
	vViewPosition = Position.xyz;
}
