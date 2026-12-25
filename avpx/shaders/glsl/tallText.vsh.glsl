// tallText.vsh.glsl: Vertex half of the large menu text: places it with the orthographic projection and makes the cloud picture's place from the corner and the cloaking phase, so the smoke moves.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/tallText.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the smoke would not move.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/tallText.vsh.glsl for the effect tallText (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// The loader puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file. The corner's parts come in by name (Position, Diffuse,
// Texture0; the corner's second place on a picture, which the HLSL took in and wrote over, is not taken in at all), what goes out is vDiffuse, vTexture0 and vTexture1. The
// game's constants are numbered by the place of the uniform's name in the ASCII order of the names in this file: 0 CloakingPhase, 1 OrthographicProj, 2 pX.

in vec4 Position;     // POSITION0: the place on the screen, in pixels
in vec4 Diffuse;      // COLOR0
in vec2 Texture0;     // TEXCOORD0: the place on the font's picture

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
// vTexture1: where this corner is on the second picture, handed on to the pixel shader.
out vec2 vTexture1;

// CloakingPhase: the cloaking effect's phase, which moves the cloud picture over the letters.
uniform float CloakingPhase;
// OrthographicProj: Global variables.
uniform mat4 OrthographicProj;
// pX: the letters' x offset into the cloud picture.
uniform float pX;

// main: Animated cloud texture based on constant values CloakingPhase and pX
void main()
{
	// minus x to make effect move right to left (instead of left to right) and multiply by 0.005 to control speed
	float texX = (-Position.x) + pX + ((CloakingPhase / 64.0) * 0.005);

	// minus y to make effect move down to up (instead of up to down) and multiply by 0.005 to control speed
	float texY = (-Position.y) + ((CloakingPhase / 128.0) * 0.005);

	vTexture0 = Texture0;
	vTexture1 = vec2(texX, texY);
	vDiffuse = Diffuse;

	// finally do our orthographic projection
	gl_Position = FromDirect3D(Position * OrthographicProj);
}
