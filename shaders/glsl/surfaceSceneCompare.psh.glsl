// surfaceSceneCompare.psh.glsl: what the scene's walls come to, written into the surface pictures so that the two ways of drawing them can be
// compared, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port. It is shaders/surfaceSceneCompare.psh (HLSL) line for line,
// and that file says what it does (CompareSceneRoutes and CompareSurfaceRoutes in 3dc/d3d_render.cpp).
//
// It writes three pictures, as the HLSL's COLOR0, COLOR1 and COLOR2. Its own alpha test comes first, as the HLSL's clip; Color0's alpha is
// always 1, so Direct3D's alpha test never drops a pixel here. surfaceScene.vsh.glsl and surfaceSceneReplay.vsh.glsl hand on what it reads.

in vec4 vDiffuse;
in vec4 vSpecular;
in vec2 vTexture0;
in vec3 vViewPosition;

out vec4 Color0;   // Distance: how far away this pixel is
out vec4 Color1;   // Normal: not compared here, so both routes write the same
out vec4 Color2;   // Colour

uniform sampler2D Tex0;

void main()
{
	vec4 colour = texture(Tex0, vTexture0) * vDiffuse + vSpecular;

	// the game's alpha test, which keeps anything above zero
	if (colour.a - 0.002 < 0.0)
	{
		discard;
	}

	Color0 = vec4(vViewPosition.z, 0.0, 0.0, 1.0);
	Color1 = vec4(0.0, 0.0, 0.0, 1.0);
	Color2 = vec4(clamp(colour.rgb, 0.0, 1.0), 1.0);
}
