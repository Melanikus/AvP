// tallText.psh.glsl: the pixel shader of the large font of the menus (the letters with a smoke in them), for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port.
// It is shaders/tallText.psh (HLSL) line for line: where the font's picture is not black the cloud picture is blended into it, and the colour of the corner goes over both.
//
// The loader puts "#version 330 core", its helpers (FromDirect3D, AlphaTested) and "#line 1" in front of this file. Tex0 is the font's picture (stage 0), Tex1 the cloud's
// (stage 1); both come bound, with their filtering and wrap, by the loader at every draw.

in vec4 vDiffuse;
in vec2 vTexture0;
in vec2 vTexture1;

out vec4 Color;

uniform sampler2D Tex0;
uniform sampler2D Tex1;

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
