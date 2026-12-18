// sunDepth.psh.glsl: the sun's shadow picture, how far along the sun's rays each wall is, for the OpenGL 3.3 core renderer. Written 2026-12-15
// for the AvP port. It is shaders/sunDepth.psh (HLSL) line for line, and that file says why a hole in a texture casts no shadow.
//
// WHAT DIFFERS FROM THE HLSL: the HLSL's clip is a discard. Direct3D draws this picture with its alpha test off (sun_light.cpp, MakePicture), so
// the colour goes out as it is, with no AlphaTested: its alpha is always 1.

in vec2  vTexture0;
in float vAlong;   // from 0 to 1, from sunDepth.vsh.glsl. The picture is cleared to 1: no wall on that ray

out vec4 Color;

uniform sampler2D Tex0;   // register(s0): the polygon's own texture

void main()
{
	// the same line the game draws by: only an alpha of 0 is a hole
	if (texture(Tex0, vTexture0).a - 0.002 < 0.0)
	{
		discard;
	}

	Color = vec4(vAlong, 0.0, 0.0, 1.0);
}
