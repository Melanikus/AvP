// tallText.psh.glsl: Pixel half of the menus' large text with smoke: where the font's pixel is a letter it blends in the moving cloud picture, elsewhere it draws the font as it is.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/tallText.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the large menu text would have no smoke.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/tallText.psh.glsl for the effect tallText (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// The loader puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file. Tex0 is the font's picture (stage 0), Tex1 the cloud's
// (stage 1); both come bound, with their filtering and wrap, by the loader at every draw.

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;
// vTexture1: where this corner is on the second picture, from the vertex shader, blended across the triangle.
in vec2 vTexture1;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// Tex0: Global variables.
uniform sampler2D Tex0;
// Tex1: the cloud picture blended onto the letters.
uniform sampler2D Tex1;

// main: Blends the cloud texture on to the menu text
void main()
{
	vec4 destColour;
	vec4 srcColour1 = texture(Tex0, vTexture0);   // font texture
	vec4 srcColour2 = texture(Tex1, vTexture1);   // cloud texture

	// if the colour pixel is greater than black (ie grey/white of font letter..
	if ((srcColour1.r != 0.0) && (srcColour1.g != 0.0) && (srcColour1.b != 0.0))
	{
		// blend in smoke effect
		destColour = (srcColour1 * srcColour2) * vDiffuse;
	}
	else
	{
		// not a letter, just draw the texture font (black space)
		destColour = srcColour1 * vDiffuse;
	}

	Color = AlphaTested(destColour);
}
