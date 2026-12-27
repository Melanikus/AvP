// orthoVertex.vsh.glsl: Vertex half of the flat screen quads: places each corner with the orthographic projection and passes the colour and picture place on; shared with the shoulder lamp's pass.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/orthoVertex.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, 2D pictures would not be placed.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/orthoVertex.vsh.glsl for the effects ortho, shoulderLamp (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// The loader (render_gl.cpp) puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file; the names are the ones it agrees on:
// the corner's parts come in by name (Position, Diffuse, Texture0), what goes out to the pixel shader is vDiffuse, vSpecular and vTexture0, and the matrix is a uniform with
// the HLSL's own name, used as "Position * OrthographicProj" as the HLSL's mul(In.Position, OrthographicProj) was (the loader sends the matrix turned over).
// shoulderLamp.psh is paired with this shader by an effect, so the names of what goes out are the shared ones.

in vec4 Position;     // POSITION0: the place on the screen, in pixels (a corner of 3 numbers arrives with w = 1)
in vec4 Diffuse;      // COLOR0: red, green, blue, alpha, each 0 to 1
in vec2 Texture0;     // TEXCOORD0: the place on the picture

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

// OrthographicProj: Global variables.
uniform mat4 OrthographicProj;

// main: Vertex half of the flat screen quads: places each corner with the orthographic projection and passes the colour and picture place on; shared with the shoulder lamp's pass.
void main()
{
	// do orthographic projection transform
	vec4 clip = Position * OrthographicProj;

	vTexture0 = Texture0;
	vDiffuse = Diffuse;

	// no glint
	vSpecular = vec4(0.0, 0.0, 0.0, 0.0);

	gl_Position = FromDirect3D(clip);
}
