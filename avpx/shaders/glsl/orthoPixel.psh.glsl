// orthoPixel.psh.glsl: Pixel half of the flat screen quads (menus, HUD pictures, overlays): the texture times the vertex colour.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/orthoPixel.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the game's 2D pictures (menus, the HUD's pictures, the screen's overlays) would not be drawn by the card's shaders.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/orthoPixel.psh.glsl for the effect ortho (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// The loader puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file. Tex0 is the picture on stage 0; it comes bound, with its
// filtering and its wrap, by the loader at every draw. AlphaTested drops a pixel whose alpha is 0, as the game sets Direct3D's alpha test.

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// Tex0: Global variables.
uniform sampler2D Tex0;

// main: Fetch texture and blend with constant color
void main()
{
	Color = AlphaTested(texture(Tex0, vTexture0) * vDiffuse);
}
