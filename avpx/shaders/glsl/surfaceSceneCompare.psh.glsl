// surfaceSceneCompare.psh.glsl: Writes the scene's walls' colour and distance into the surface pictures so the card's fixed-buffer route and the game's own route can be compared (a check).
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/surfaceSceneCompare.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the card's fixed-buffer route could not be checked against the game's own route.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/surfaceSceneCompare.psh.glsl for the effects surfaceSceneCompare, surfaceSceneReplay (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// It writes three pictures, as the HLSL's COLOR0, COLOR1 and COLOR2. Its own alpha test comes first, as the HLSL's clip; Color0's alpha is
// always 1, so Direct3D's alpha test never drops a pixel here. surfaceScene.vsh.glsl and surfaceSceneReplay.vsh.glsl hand on what it reads.

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), from the vertex shader, blended across the triangle.
in vec4 vSpecular;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;
// vViewPosition: the corner's place in the view, blended across the polygon, from the vertex shader.
in vec3 vViewPosition;

out vec4 Color0;   // Distance: how far away this pixel is
out vec4 Color1;   // Normal: not compared here, so both routes write the same
out vec4 Color2;   // Colour

// Tex0: the polygon's own picture.
uniform sampler2D Tex0;

// main: Writes the scene's walls' colour and distance into the surface pictures so the card's fixed-buffer route and the game's own route can be compared (a check).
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
