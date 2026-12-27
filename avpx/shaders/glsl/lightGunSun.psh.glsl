// lightGunSun.psh.glsl: Lights the gun and the hands with the sun: the game's own pixel sum plus the sun's light where the gun stands in the sun, from the sun's own two pictures at the eye.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightGunSun.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the gun and the hands would not be lit by the sun.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightGunSun.psh.glsl for the effect lightGunSun (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - It doesn't take in lightShapes.fxh.glsl, as the HLSL doesn't take in lightShapes.fxh: that file's Tex0 is the surface pictures' depth, and
//   here Tex0 is the gun's own picture. So the sun's two pictures are read with sunLook.fxh.glsl's own SunLookUp, at 1 - v.
// - Names: the HLSL's Picture (c6) is PictureSizes, as in sunPass.fxh.glsl; its SunShadows (s4) and SunSky (s5) are Tex4 and Tex5.
// - The game draws the gun with its alpha test on, so the colour ends with AlphaTested, as pixel.psh.glsl does.

#include "sunLook.fxh"

in vec4 vDiffuse;    // the game's own light at the corner, as pixel.psh.glsl has it
in vec4 vSpecular;   // .rgb: the game's own shine, added as pixel.psh.glsl adds it. .a: how squarely the corner faces the sun, 0 to 1
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform sampler2D Tex0;   // register(s0): the gun's own picture
uniform sampler2D Tex4;   // SunShadows, register(s4): the sun's shadow picture
uniform sampler2D Tex5;   // SunSky, register(s5): the sky picture

// the sun's numbers, in the pass's own registers, c1 to c10, with their meanings in sunPass.fxh.glsl, all in the camera's space
uniform vec4 SunWay;         // register(c1)
uniform vec4 SunColour;      // register(c2)
uniform vec4 ToPicture[3];   // register(c3)
uniform vec4 PictureSizes;   // register(c6)
uniform vec4 ToSky[3];       // register(c7)
uniform vec4 Sky;            // register(c10)

// main: gives the gun's pixel colour: the picture times the game's own light, plus the game's own shine, plus the sun's light where the gun is in the sun.
void main()
{
	vec4 texel  = texture(Tex0, vTexture0);
	vec4 colour = texel * vDiffuse;

	// the game's own shine, as pixel.psh.glsl adds it; but not its alpha, which here is the facing, not light
	colour.rgb += vSpecular.rgb;

	if (any(greaterThan(SunColour.rgb, vec3(0.0))))
	{
		vec3 eye         = vec3(0.0, 0.0, 0.0);   // the camera's own place, in the camera's space
		vec3 noDirection = vec3(0.0, 0.0, 0.0);   // for the sky: the eye is on no surface, so it isn't lifted

		// how many of sixteen spots round the eye the sun's ray reaches, and how many have the open sky above (sunLook.fxh.glsl)
		float reached = SunReachedSpots(Tex4, ToPicture, PictureSizes, eye, SunWay.xyz, 1.0);
		float open    = SkyOpenSpots(Tex5, ToSky, Sky, eye, noDirection);

		// the pass's own sum (sunPass.fxh.glsl, SunOnTheSurface)
		float sunHere = SunColour.w * (open / 16.0) + (1.0 - SunColour.w) * vSpecular.a * (reached / 16.0);

		colour.rgb += texel.rgb * SunColour.rgb * sunHere;
	}

	Color = AlphaTested(colour);
}
