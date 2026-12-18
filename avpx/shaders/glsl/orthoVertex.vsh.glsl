// orthoVertex.vsh.glsl: the flat-screen vertex shader (the menus, the HUD, the text), for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port.
// It is shaders/orthoVertex.vsh (HLSL) line for line: the corner's place carried by the 2D matrix, its colour and its place on its picture passed on, and no glint.
//
// The loader (render_gl.cpp) puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file; the names are the ones it agrees on:
// the corner's parts come in by name (Position, Diffuse, Texture0), what goes out to the pixel shader is vDiffuse, vSpecular and vTexture0, and the matrix is a uniform with
// the HLSL's own name, used as "Position * OrthographicProj" as the HLSL's mul(In.Position, OrthographicProj) was (the loader sends the matrix turned over).
// shoulderLamp.psh is paired with this shader by an effect, so the names of what goes out are the shared ones.

in vec4 Position;     // POSITION0: the place on the screen, in pixels (a corner of 3 numbers arrives with w = 1)
in vec4 Diffuse;      // COLOR0: red, green, blue, alpha, each 0 to 1
in vec2 Texture0;     // TEXCOORD0: the place on the picture

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;

uniform mat4 OrthographicProj;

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
