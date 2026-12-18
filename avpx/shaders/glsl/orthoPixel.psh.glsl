// orthoPixel.psh.glsl: the flat-screen pixel shader, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port.
// It is shaders/orthoPixel.psh (HLSL) line for line: the picture's colour at the place, times the corner's colour.
//
// The loader puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file. Tex0 is the picture on stage 0; it comes bound, with its
// filtering and its wrap, by the loader at every draw. AlphaTested drops a pixel whose alpha is 0, as the game sets Direct3D's alpha test.

in vec4 vDiffuse;
in vec2 vTexture0;

out vec4 Color;

uniform sampler2D Tex0;

void main()
{
	Color = AlphaTested(texture(Tex0, vTexture0) * vDiffuse);
}
