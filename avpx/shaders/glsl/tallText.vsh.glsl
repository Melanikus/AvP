// tallText.vsh.glsl: the vertex shader of the large font of the menus (the letters with a smoke in them), for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port.
// It is shaders/tallText.vsh (HLSL) line for line: the cloud's place on its picture is worked out here, from where the corner is and from two numbers the game sends
// (the application does not set it: its second place on a picture is made from the corner's place, so the smoke moves as the letters do).
//
// The loader puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file. The corner's parts come in by name (Position, Diffuse,
// Texture0; the corner's second place on a picture, which the HLSL took in and wrote over, is not taken in at all), what goes out is vDiffuse, vTexture0 and vTexture1. The
// game's constants are numbered by the place of the uniform's name in the ASCII order of the names in this file: 0 CloakingPhase, 1 OrthographicProj, 2 pX.

in vec4 Position;     // POSITION0: the place on the screen, in pixels
in vec4 Diffuse;      // COLOR0
in vec2 Texture0;     // TEXCOORD0: the place on the font's picture

out vec4 vDiffuse;
out vec2 vTexture0;
out vec2 vTexture1;

uniform float CloakingPhase;
uniform mat4 OrthographicProj;
uniform float pX;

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
