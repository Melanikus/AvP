// sunDepth.psh.glsl: Writes the sun's shadow picture: how far along the sun's rays each wall is; a hole in a texture (alpha 0) casts no shadow, as the game draws nothing there.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/sunDepth.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the sun would cast no shadows.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/sunDepth.psh.glsl for the effect sunDepth (made in avpx/renderer/shared/render_start.cpp).
//
// WHAT DIFFERS FROM THE HLSL: the HLSL's clip is a discard. Direct3D draws this picture with its alpha test off (sun_light.cpp, MakePicture), so
// the colour goes out as it is, with no AlphaTested: its alpha is always 1.

// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2  vTexture0;
in float vAlong;   // from 0 to 1, from sunDepth.vsh.glsl. The picture is cleared to 1: no wall on that ray

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform sampler2D Tex0;   // register(s0): the polygon's own texture

// main: Writes the sun's shadow picture: how far along the sun's rays each wall is; a hole in a texture (alpha 0) casts no shadow, as the game draws nothing there.
void main()
{
	// the same line the game draws by: only an alpha of 0 is a hole
	if (texture(Tex0, vTexture0).a - 0.002 < 0.0)
	{
		discard;
	}

	Color = vec4(vAlong, 0.0, 0.0, 1.0);
}
